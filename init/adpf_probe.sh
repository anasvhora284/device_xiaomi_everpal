#!/vendor/bin/sh
# ADPF needs sched_setattr() with SCHED_FLAG_UTIL_CLAMP. Without it the power HAL
# accepts hint sessions that do nothing and logs a warning per thread per report.
# uclampset makes that exact syscall and only runs setprop if it succeeds.
exec /vendor/bin/uclampset -M 1024 /vendor/bin/setprop vendor.powerhal.config powerhint_adpf.json
