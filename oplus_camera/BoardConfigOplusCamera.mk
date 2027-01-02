#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

TARGET_SYSTEM_EXT_PROP += $(DEVICE_PATH)/oplus_camera/configs/system_ext.prop
BOARD_SEPOLICY_DIRS += $(DEVICE_PATH)/oplus_camera/sepolicy/vendor
SYSTEM_EXT_PRIVATE_SEPOLICY_DIRS += $(DEVICE_PATH)/oplus_camera/sepolicy/private
