/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <sys/sysinfo.h>

#define _REALLY_INCLUDE_SYS__SYSTEM_PROPERTIES_H_
#include <sys/_system_properties.h>

#include "vendor_init.h"

// The build defaults are the ones for 6 GB. The heap values are from
// frameworks/native/build/phone-xhdpi-4096-dalvik-heap.mk.
static constexpr const char* k4096[][2] = {
        {"dalvik.vm.heapstartsize", "8m"},
        {"dalvik.vm.heapgrowthlimit", "192m"},
        {"dalvik.vm.heaptargetutilization", "0.6"},
        {"dalvik.vm.heapmaxfree", "16m"},
        // With 2, lmkd waits too long on 4 GB and kswapd keeps the CPUs busy.
        {"ro.lmk.swap_compression_ratio", "1"},
};

void vendor_process_bootenv() {}

// Called after the build.prop files are loaded, so these replace the defaults.
void vendor_load_properties() {
    struct sysinfo info;
    if (sysinfo(&info) != 0 || (uint64_t)info.totalram * info.mem_unit > (5ULL << 30)) {
        return;
    }

    for (const auto& [name, value] : k4096) {
        auto pi = const_cast<prop_info*>(__system_property_find(name));
        if (pi != nullptr) {
            __system_property_update(pi, value, strlen(value));
        }
    }
}
