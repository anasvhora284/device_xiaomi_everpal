#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixup_remove,
    lib_fixups,
    lib_fixups_user_type,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)


namespace_imports = [
    'device/xiaomi/everpal',
    'hardware/mediatek',
    'hardware/mediatek/libmtkperf_client',
    'hardware/xiaomi'
]

def lib_fixup_vendor_suffix(lib: str, partition: str, *args, **kwargs):
    return f'{lib}_{partition}' if partition == 'vendor' else None

def patch_bytes(ctx, file, file_path, search: bytes, replace: bytes, *args, **kwargs):
    with open(file_path, 'rb') as f:
        data = f.read()
    if data.count(replace) == 1:
        return
    assert data.count(search) == 1 and len(search) == len(replace)
    with open(file_path, 'wb') as f:
        f.write(data.replace(search, replace))

lib_fixups: lib_fixups_user_type = {
    **lib_fixups,
    (
        'libteecli',
        'vendor.xiaomi.hardware.fx.tunnel@1.0',
        'libmtkares',
        'libcares_naptr',
    ): lib_fixup_remove,
    (
        'vendor.mediatek.hardware.videotelephony-V1-ndk',
    ): lib_fixup_vendor_suffix,
}

blob_fixups: blob_fixups_user_type = {
    'system_ext/priv-app/ImsService/ImsService.apk': blob_fixup()
        .apktool_patch('blob-patches/ImsService'),
    'system_ext/lib64/libimsma.so': blob_fixup()
        .replace_needed('libsink.so', 'libsink-mtk.so'),
    'system_ext/lib64/libsink-mtk.so': blob_fixup()
        .add_needed('libaudioclient_shim.so'),
    'system_ext/lib64/libsource.so': blob_fixup()
        # Use the old buffer consumer interface from the shim
        .call(patch_bytes, b'BufferQueue17createBufferQueueE', b'BufferQueue17legacyBufferQueueE')
        .call(patch_bytes, b'10BufferItemC1Ev', b'10LegacyItemC1Ev')
        .call(patch_bytes, b'10BufferItemD1Ev', b'10LegacyItemD1Ev')
        .add_needed('libsource_shim.so'),
    ('vendor/bin/hw/android.hardware.gnss-service.mediatek', 'vendor/lib64/hw/android.hardware.gnss-impl-mediatek.so'): blob_fixup()
        .replace_needed('android.hardware.gnss-V1-ndk_platform.so', 'android.hardware.gnss-V1-ndk.so'),
    ('vendor/bin/hw/android.hardware.neuralnetworks@1.3-service-mtk-neuron', 'vendor/lib64/libnvram.so', 'vendor/lib64/libsysenv.so'): blob_fixup()
        .add_needed('libbase_shim.so'),
    ('vendor/bin/mnld', 'vendor/lib64/libaalservice.so', 'vendor/lib64/libcam.utils.sensorprovider.so'): blob_fixup()
        .replace_needed('libsensorndkbridge.so', 'android.hardware.sensors@1.0-convert-shared.so'),
    'vendor/etc/init/android.hardware.media.c2-mediatek-64b.rc': blob_fixup()
        .regex_replace('c2-mediatek', 'c2-mediatek-64b'),
    'vendor/etc/init/android.hardware.neuralnetworks@1.3-service-mtk-neuron.rc': blob_fixup()
        .regex_replace('start', 'enable'),
    'vendor/etc/seccomp_policy/android.hardware.media.c2@1.2-extended-seccomp-policy': blob_fixup()
        .add_line_if_missing('sysinfo: 1')
        .add_line_if_missing('fcntl: 1')
        .add_line_if_missing('sendto: 1')
        .add_line_if_missing('sendmsg: 1')
        .add_line_if_missing('epoll_create1: 1')
        .add_line_if_missing('epoll_ctl: 1')
        .add_line_if_missing('epoll_pwait: 1')
        .add_line_if_missing('sched_get_priority_max: 1')
        .add_line_if_missing('sched_get_priority_min: 1'),
    ('vendor/lib64/libmtk-ril.so', 'vendor/lib64/libmtkmipc-ril.so'): blob_fixup()
        .remove_needed('libmtkares.so')
        .remove_needed('libcares_naptr.so'),
    ('vendor/lib64/hw/fingerprint.fpc.default.so'): blob_fixup()
        .remove_needed('libteecli.so')
        .remove_needed('vendor.xiaomi.hardware.fx.tunnel@1.0.so'),
    'vendor/lib64/egl/libGLES_mali.so': blob_fixup()
        .add_needed('libgpu_aux_shim.so')
        .replace_needed('android.hardware.graphics.common-V5-ndk.so', 'android.hardware.graphics.common-V7-ndk.so'),
    'vendor/lib64/hw/audio.primary.mt6833.so' : blob_fixup()
        .add_needed('libstagefright_foundation-v33.so')
        .replace_needed('libalsautils.so', 'libalsautils.mt6833.so')
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so')
        # Stop ultrasound proximity while a call switches output, or it leaks the mic
        .call(patch_bytes, bytes.fromhex(
            'a8e24d39bfba0339bff200b908090836a64643b941feff902154129122fdfff042e0329183fdfff063cc209160008052e403142ae503132a'), bytes.fromhex(
            'bfba0339bff200b9a00640f9080040f9082140f900013fd61f00136b8008005428008052a8b20339e00315aa21008052fd9e04943e000014'))
        .call(patch_bytes, bytes.fromhex(
            '88e24d3988020037'), bytes.fromhex(
            '88b2433988020037'))
        .call(patch_bytes, bytes.fromhex(
            '854643b921fefff02154129142feffb0426c1291'), bytes.fromhex(
            '9fb20339e00314aa21008052ca9d0494e9ffff17'))
        # Call volume: map 0.0-1.0 to gain steps 1-11, not 1-6
        .call(patch_bytes, bytes.fromhex(
            '0090221e0009201e60b240f90800381e'), bytes.fromhex(
            '0090241e0009201e60b240f90800381e')),
    'vendor/lib64/librt_extamp_intf.so': blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),
    'vendor/lib/libvcodec_oal.so': blob_fixup()
        .clear_symbol_version('__aeabi_memcpy')
        .clear_symbol_version('__aeabi_memset')
        .clear_symbol_version('__gnu_Unwind_Find_exidx'),
    ('vendor/lib64/hw/android.hardware.camera.provider@2.6-impl-mediatek.so','vendor/lib64/libmtkcam_stdutils.so'): blob_fixup()
        .replace_needed('libutils.so', 'libutils-v32.so'),
    'vendor/lib64/hw/hwcomposer.mtk_common.so': blob_fixup()
        .add_needed('libprocessgroup_shim.so'),
    'vendor/lib64/hw/vendor.mediatek.hardware.pq@2.13-impl.so': blob_fixup()
        .replace_needed('libutils.so', 'libutils-v32.so')
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),
    ('vendor/lib64/libalLDC.so', 'vendor/lib64/libalhLDC.so'): blob_fixup()
        .clear_symbol_version('AHardwareBuffer_allocate')
        .clear_symbol_version('AHardwareBuffer_describe')
        .clear_symbol_version('AHardwareBuffer_lock')
        .clear_symbol_version('AHardwareBuffer_release')
        .clear_symbol_version('AHardwareBuffer_unlock'),
    ('vendor/lib64/libcodec2_fsr.so', 'vendor/lib64/libgpud.so'): blob_fixup()
        .replace_needed('android.hardware.graphics.common-V5-ndk.so', 'android.hardware.graphics.common-V7-ndk.so'),
    ('vendor/lib64/libcodec2_mtk_vdec.so', 'vendor/lib64/libcodec2_mtk_venc.so'): blob_fixup()
        .add_needed('libdpframework_shim.so'),
    'vendor/lib64/libmnl-v30.so' : blob_fixup()
        .add_needed('libcutils.so'),
    ('vendor/lib64/libcodec2_mtk_vdec.so', 'vendor/lib64/libcodec2_mtk_venc.so'): blob_fixup()
        .replace_needed('libformatter.so', 'libformatter-v31.so'),
    ('vendor/lib64/libteei_daemon_vfs.so', 'vendor/lib64/libSQLiteModule_VER_ALL.so', 'vendor/lib64/lib3a.flash.so',
     'vendor/lib64/lib3a.ae.stat.so', 'vendor/lib64/lib3a.sensors.color.so', 'vendor/lib64/lib3a.sensors.flicker.so',
     'vendor/lib64/libaaa_ltm.so'): blob_fixup()
        .add_needed('liblog.so'),
   'vendor/bin/mnld': blob_fixup()
        .replace_needed('libmnl.so', 'libmnl-v30.so'),
    ('vendor/lib64/libwvhidl.so', 'vendor/lib64/mediadrm/libwvdrmengine.so'): blob_fixup()
        .replace_needed('libprotobuf-cpp-lite-3.9.1.so', 'libprotobuf-cpp-full-3.9.1.so'),
}  # fmt: skip

module = ExtractUtilsModule(
    'everpal',
    'xiaomi',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
)

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()
