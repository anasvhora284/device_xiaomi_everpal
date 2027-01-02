#!/vendor/bin/sh
# Some phones have no working ultra-wide sensor, the HAL then reports back_ultra=none.
info=$(/vendor/bin/getprop persist.vendor.camera.mi.module.info)
uw=${info#*back_ultra=}
[ "$uw" = "$info" ] && exit 0
uw=${uw%%;*}
if [ -n "$uw" ] && [ "$uw" != none ]; then
    /vendor/bin/setprop vendor.camera.oplus_uw 1
fi
exit 0
