#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# OPPO camera. Only used when its files were extracted to vendor/oplus/camera.
PRODUCT_PACKAGES += \
    com.oplus.camera.libraries.xml \
    hiddenapi-com.oplus.camera.xml \
    init.oplus_camera.rc \
    init.oplus_camera.vendor.rc \
    oplus_camera_uw \
    privapp-permissions-com.oplus.camera.xml

$(call inherit-product, vendor/oplus/camera/camera-vendor.mk)
