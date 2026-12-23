/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * MediaTek video daemon: userspace half of the VCU driver (/dev/vcu), built on
 * the vendor's libvpudv3a_vcodec, which does the actual codec work.
 */

#include <android/log.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <unistd.h>

#define LOG_TAG "VPUD"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define DIE(msg)                             \
    do {                                     \
        LOGE("%s: %s", msg, strerror(errno)); \
        exit(EXIT_FAILURE);                  \
    } while (0)

/* Kernel ABI */
struct share_obj {
    int32_t id;
    uint32_t len;
    uint8_t share_buf[64];
};

#define VCU_SET_OBJECT _IOW('v', 0, struct share_obj)
#define VCU_GET_OBJECT _IOWR('v', 10, struct share_obj)

/* mmap offsets of the driver's shared memory */
#define VCU_SHMEM_ALLOC 0x80000000
#define VCU_SHMEM_COMMIT 0x88000000

#define IPI_VCU_INIT 0

struct vcu_init {
    uint32_t signaled;
    char fw_ver[16];
    uint32_t dec_capability;
    uint32_t enc_capability;
};
_Static_assert(sizeof(struct vcu_init) == 28, "init message layout");

#define FW_VERSION "0.2.14"
#define VCODEC_LIB "libvpudv3a_vcodec.so"

/* Vendor library ABI */
extern struct {
    int fd;
    uint32_t set_object_cmd;
} g_ctx_s;

void apps_init(void);
void apps_exit(void); /* blocks until the service threads have exited */
int create_rt_thread(pthread_t* thread, void* (*fn)(void*), void* arg);
int drv_getchipname(void);
void ipi_handler(struct share_obj* obj);
int ipi_id_from_inst_id(int inst);
void md32_ipi_init(void);
int md32_ipi_send(int id, void* buf, unsigned int len);

static const int handled_signals[] = {SIGABRT, SIGSEGV, SIGTERM};
static struct sigaction old_actions[NSIG];

/*
 * The library keeps the instance structures it shares with the kernel in its
 * own .data/.bss. Move that segment onto the driver's shared memory, in place.
 */
static void remap_library_data(int fd) {
    uintptr_t start = 0, end = 0;
    char line[512];

    FILE* maps = fopen("/proc/self/maps", "re");
    if (maps == NULL) DIE("open /proc/self/maps");

    while (fgets(line, sizeof(line), maps) != NULL) {
        if (strstr(line, " rw-p ") != NULL && strstr(line, VCODEC_LIB) != NULL) {
            if (sscanf(line, "%" SCNxPTR "-%" SCNxPTR, &start, &end) != 2) start = end = 0;
            break;
        }
    }
    fclose(maps);

    /* g_ctx_s is in that segment; anything else means we picked the wrong one */
    if ((uintptr_t)&g_ctx_s < start || (uintptr_t)&g_ctx_s >= end) {
        LOGE("data segment of " VCODEC_LIB " not found");
        exit(EXIT_FAILURE);
    }

    size_t len = end - start;
    void* shmem = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, VCU_SHMEM_ALLOC);
    if (shmem == MAP_FAILED) DIE("map shared memory");
    memcpy(shmem, (void*)start, len);
    if (munmap(shmem, len) != 0) DIE("unmap shared memory");

    if (mmap((void*)start, len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd,
             VCU_SHMEM_COMMIT) == MAP_FAILED) {
        DIE("remap library data");
    }
    LOGI("remapped %zu bytes of " VCODEC_LIB, len);
}

/* Failures of the underlying ioctl are not reported by the library for this id. */
static void send_init(const struct vcu_init* msg) {
    struct vcu_init copy = *msg; /* the library writes the reply back */

    md32_ipi_send(IPI_VCU_INIT, &copy, sizeof(copy));
}

static void on_signal(int sig) {
    static const struct vcu_init gone = {.signaled = 0, .fw_ver = FW_VERSION};
    struct share_obj obj = {.len = sizeof(obj.share_buf), .share_buf = "SIGTERM"};

    LOGI("signal %d", sig);

    /* The library's service threads exit on this message. */
    for (int inst = 0; inst < 2; inst++) {
        obj.id = ipi_id_from_inst_id(inst);
        ipi_handler(&obj);
    }
    usleep(50000);
    send_init(&gone);
    sigaction(sig, &old_actions[sig], NULL);
}

/* One per codec direction: fetch messages from the kernel and dispatch them. */
static void* receiver(void* arg) {
    int id = ipi_id_from_inst_id((int)(intptr_t)arg);

    prctl(PR_SET_NAME, "receiver");
    for (;;) {
        struct share_obj obj = {.id = id};

        if (ioctl(g_ctx_s.fd, VCU_GET_OBJECT, &obj) != 0) {
            LOGE("ipi %d get: %s", id, strerror(errno));
            usleep(1000);
            continue;
        }
        ipi_handler(&obj);
    }
    return NULL;
}

int main(void) {
    static const struct vcu_init ready = {
            .signaled = 1,
            .fw_ver = FW_VERSION,
            .dec_capability = 0x10,
    };

    int fd = open("/dev/vcu", O_RDWR | O_CLOEXEC);
    if (fd < 0) fd = open("/dev/vpu", O_RDWR | O_CLOEXEC);
    if (fd < 0) DIE("open /dev/vcu and /dev/vpu");

    remap_library_data(fd);

    drv_getchipname();
    g_ctx_s.fd = fd;
    g_ctx_s.set_object_cmd = VCU_SET_OBJECT;
    md32_ipi_init();

    struct sigaction sa = {.sa_handler = on_signal};
    sigemptyset(&sa.sa_mask);
    for (size_t i = 0; i < sizeof(handled_signals) / sizeof(handled_signals[0]); i++) {
        int sig = handled_signals[i];
        if (sigaction(sig, &sa, &old_actions[sig]) != 0) DIE("sigaction");
    }

    for (int inst = 0; inst < 2; inst++) {
        pthread_t thread;
        if (create_rt_thread(&thread, receiver, (void*)(intptr_t)inst) != 0) {
            LOGE("cannot create receiver %d", inst);
            return EXIT_FAILURE;
        }
    }

    apps_init();
    send_init(&ready);
    apps_exit();

    /* The receivers may still sit in the kernel; leaving main ends them. */
    return EXIT_SUCCESS;
}
