#!/bin/sh
base=/mnt/sdcard/roms/ports/.ra-kernel-stock
"$base/ra-seal-diag"
seal_exit=$?
printf '\nOriginal seal exit: %s\n\n' "$seal_exit"
"$base/stock-probe"
probe_exit=$?
printf 'Supplementary probe exit: %s\n' "$probe_exit"
if [ -r /proc/config.gz ] && command -v zcat >/dev/null 2>&1 && command -v grep >/dev/null 2>&1; then
    zcat /proc/config.gz 2>/dev/null | grep -E '^(CONFIG_(TMPFS|SHMEM|SECCOMP|SECCOMP_FILTER)=|# CONFIG_(TMPFS|SHMEM|SECCOMP|SECCOMP_FILTER) is not set)' || :
fi
exit "$seal_exit"
