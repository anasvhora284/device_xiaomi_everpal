/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Replaces the stock libgoodixhwfingerprint, which only publishes the HIDL
 * IGoodixFingerprintDaemon(Ext) services for the Goodix factory test apps.
 * Regular fingerprint use goes through the AIDL IFingerprint service instead.
 *
 * libgf_hal calls the test callback without a null check, so set both.
 */

struct gf_fingerprint_device {
    void* notify;                      // 0x00, set by set_notify() in the HAL
    void (*test_notify)(const void*);  // 0x08
    void* reserved;                    // 0x10
    void (*dump_notify)(const void*);  // 0x18
};

static_assert(sizeof(gf_fingerprint_device) == 0x20);

static void ignore(const void*) {}

// The HAL passes a null device when the sensor is missing or failed to open.
void registerServices(gf_fingerprint_device* dev) {
    if (dev == nullptr) return;
    dev->test_notify = ignore;
    dev->dump_notify = ignore;
}
