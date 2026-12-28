/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <pthread.h>
#include <system/window.h>
#include <vndk/hardware_buffer.h>

/* Exported by libgpu_aux */
void* GuiExtAuxCreateBufferQueue(int width, int height, int format, int count);
void GuiExtSetDstColorSpace(ANativeWindowBuffer* dst, ANativeWindowBuffer* src);
int GuiExtAuxDoConversionIfNeedV2(void* queue, ANativeWindowBuffer* dst, ANativeWindowBuffer* src,
                                  int crop_width, int crop_height, int path);

static pthread_once_t once = PTHREAD_ONCE_INIT;
static void* queue;

/* Holds the connection to the MMS HAL, no buffer is taken from it */
static void create_queue(void) {
    queue = GuiExtAuxCreateBufferQueue(0, 0, HAL_PIXEL_FORMAT_YCrCb_420_SP, 1);
}

static ANativeWindowBuffer wrap(const AHardwareBuffer* buffer) {
    AHardwareBuffer_Desc desc;
    AHardwareBuffer_describe(buffer, &desc);
    return (ANativeWindowBuffer){
        .common.magic = ANDROID_NATIVE_BUFFER_MAGIC,
        .common.version = sizeof(ANativeWindowBuffer),
        .width = desc.width,
        .height = desc.height,
        .stride = desc.stride,
        .format = desc.format,
        .usage_deprecated = (int)desc.usage,
        .layerCount = desc.layers,
        .handle = AHardwareBuffer_getNativeHandle(buffer),
        .usage = desc.usage,
    };
}

/*
 * libGLES_mali from gold calls this when an app imports a MediaTek YUV or YV12
 * buffer into Vulkan, to convert it to the NV21 buffer dst. On an error it
 * keeps src, which apps cannot sample. gold does this through the AIDL MMS HAL,
 * libgpu_aux does the same through our HIDL one. 0 means success.
 */
int GpuAuxBlitAHardwareBuffer(AHardwareBuffer* src, AHardwareBuffer* dst) {
    pthread_once(&once, create_queue);
    if (!queue) return -1;

    ANativeWindowBuffer s = wrap(src);
    ANativeWindowBuffer d = wrap(dst);
    GuiExtSetDstColorSpace(&d, &s);
    return GuiExtAuxDoConversionIfNeedV2(queue, &d, &s, 0, 0, 1);
}
