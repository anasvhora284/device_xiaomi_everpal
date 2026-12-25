#!/system/bin/sh
#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# Eng builds only. Keeps the logs of the last three boots on /metadata, which
# recovery can read even if Android hangs before /data is mounted:
#   adb pull /metadata/bootlog

D=/metadata/bootlog
mkdir -p $D && cd $D || exit 1
rm -rf boot2
[ -d boot1 ] && mv boot1 boot2
[ -d boot0 ] && mv boot0 boot1
# /metadata has 32 MB and vold and OTAs need it: always leave 8 MB
[ "$(stat -f -c %a .)" -lt 4096 ] && rm -rf boot1 boot2
[ "$(stat -f -c %a .)" -lt 4096 ] && exit 1
mkdir -p boot0 && cd boot0 || exit 1

# What the kernel kept from the boot before this one
for f in /proc/last_kmsg /sys/fs/pstore/*; do
    [ -r "$f" ] && head -c 1000000 "$f" | gzip > "prev_${f##*/}.gz"
done

# The first part of the boot, and the newest part
logcat -b all -v threadtime -v uid 2>&1 | head -c 1500000 > log_head.txt &
logcat -b all -v threadtime -v uid -f $PWD/log_tail.txt -r 512 -n 2 &
TAIL=$!

snapshot() {
    {
        echo "== uptime"; cat /proc/uptime; cat /sys/devices/system/cpu/online
        echo "== threads"; ps -AT -o PID,TID,PPID,USER,STAT,WCHAN:24,PCY,NAME,CMD
        echo "== blocked threads"
        ps -AT -o PID,TID,STAT | while read p t s; do
            case $s in D*) echo "-- $p/$t $(cat /proc/$p/task/$t/comm)"; cat /proc/$p/task/$t/stack;; esac
        done
        echo "== properties"; getprop
        echo "== memory"; cat /proc/meminfo /proc/pressure/* /proc/swaps
        echo "== mounts"; mount; df -h
        echo "== services"; timeout 10 service list; timeout 10 lshal -itrpc
        if [ "$(getprop sys.boot_completed)" != 1 ]; then
            for n in surfaceflinger system_server zygote64 vold apexd servicemanager hwservicemanager \
                    android.hardware.graphics.composer@2.3-service; do
                for p in $(pidof $n); do echo "== stack of $n"; timeout 15 debuggerd -b $p; done
            done
        fi
        echo "== kernel log"; dmesg
    } 2>&1 | head -c 4000000 | gzip > "$1"
}

n=0
for t in 10 15 20 30 45 60 120 180; do
    sleep $t
    n=$((n + 1))
    snapshot snap$n.txt.gz
    [ "$(getprop sys.boot_completed)" = 1 ] && break
    # Normally done by "on boot", which a boot that hangs earlier never reaches
    [ $n -ge 3 ] && [ "$(getprop init.svc.adbd)" != running ] && setprop sys.usb.config adb
done

# From here on logcatd writes everything to /data/misc/logd
sleep 60
kill $TAIL
sync
