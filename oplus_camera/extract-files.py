#!/usr/bin/env -S PYTHONPATH=../../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# Usage: ./extract-files.py <folder with the unpacked camera module>

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)

FRONT_NIGHT_TAG = 'com.oplus.feature.front.supernight.support'

NIGHT_ENTRY = (
    '  {\n'
    '    "VendorTag": "com.oplus.feature.suppernight.support",\n'
    '    "Type": "Byte",\n'
    '    "Count": "1",\n'
    '    "Value": "1"\n'
    '  },\n'
)


# The unit config offers night mode on the front camera, but the app only opens
# it with this tag. Without it, choosing Night there freezes the preview.
def enable_front_night(ctx, file, file_path, *args, **kwargs):
    with open(file_path, 'r', newline='', encoding='utf-8') as f:
        data = f.read()

    if FRONT_NIGHT_TAG in data:
        return

    assert data.count(NIGHT_ENTRY) == 1, file_path
    front_entry = NIGHT_ENTRY.replace(
        'com.oplus.feature.suppernight.support', FRONT_NIGHT_TAG
    )
    with open(file_path, 'w', newline='', encoding='utf-8') as f:
        f.write(data.replace(NIGHT_ENTRY, NIGHT_ENTRY + front_entry))


blob_fixups: blob_fixups_user_type = {
    (
        'odm/etc/camera/config/oplus_camera_config',
        'odm/etc/camera/config_uw/oplus_camera_config',
    ): blob_fixup()
        .call(enable_front_night),
}  # fmt: skip

module = ExtractUtilsModule(
    'camera',
    'oplus',
    device_rel_path='device/xiaomi/everpal/oplus_camera',
    blob_fixups=blob_fixups,
)

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()
