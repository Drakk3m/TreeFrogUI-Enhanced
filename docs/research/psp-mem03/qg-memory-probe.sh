# Temporary, single-launch capture. Never clear or change the kernel ring.
qg_probe_kernel() {
    {
        if command -v dmesg >/dev/null 2>&1; then
            dmesg
            printf '\n[dmesg exit=%s]\n' "$?"
        elif command -v busybox >/dev/null 2>&1; then
            busybox dmesg
            printf '\n[busybox dmesg exit=%s]\n' "$?"
        else
            printf '%s\n' 'dmesg unavailable'
        fi
    } 2>&1 | tail -n 400
}
qg_probe_memory() {
    printf '\n[uptime / memory]\n'
    if [ -r /proc/uptime ]; then cat /proc/uptime; fi
    if [ -r /proc/meminfo ]; then cat /proc/meminfo; else echo 'meminfo unavailable'; fi
    if [ -r /proc/vmstat ]; then
        grep -E '^(oom_kill|pgmajfault|allocstall|compact_fail|pswpin|pswpout)([ _]|$)' /proc/vmstat
    fi
}
qg_probe_before() {
    {
        printf 'launcher_pid=%s frontend=%s\ncore=%s\nrom=%s\n' "$$" "$BIN" "$CORE_PATH" "$ROM_PATH"
        qg_probe_memory
        printf '\n[swap devices and kernel capabilities]\n'
        if [ -r /proc/swaps ]; then cat /proc/swaps; fi
        for qg_knob in /proc/sys/vm/swappiness /sys/module/zswap/parameters/enabled /sys/block/zram*/disksize; do
            if [ -r "$qg_knob" ]; then printf '%s=' "$qg_knob"; cat "$qg_knob"; fi
        done
    } > "$QG_REPORT/before-memory.txt" 2>&1
    qg_probe_allocator before
    qg_probe_kernel > "$QG_REPORT/before-kernel.txt"
}
qg_probe_sample() {
    qg_sample_pid=$1
    qg_samples=0
    while [ "$qg_samples" -lt 360 ] && [ -r "/proc/$qg_sample_pid/status" ]; do
        qg_probe_memory
        printf '[game PID=%s]\n' "$qg_sample_pid"
        grep -E '^(Name|State|VmPeak|VmHWM|VmSize|VmRSS|RssAnon|VmSwap|Threads):' "/proc/$qg_sample_pid/status"
        if [ -r "/proc/$qg_sample_pid/oom_score" ]; then
            printf 'oom_score='; cat "/proc/$qg_sample_pid/oom_score"
        fi
        case "$qg_samples" in
            1|2|4|8) qg_probe_mappings "$qg_sample_pid" "$qg_samples" ;;
        esac
        if [ -r "/proc/$qg_sample_pid/stat" ]; then
            printf '[proc stat: minflt majflt utime stime rss among full fields]\n'
            cat "/proc/$qg_sample_pid/stat"
        fi
        if [ -r "/proc/$qg_sample_pid/io" ]; then
            printf '[proc io]\n'
            cat "/proc/$qg_sample_pid/io"
        fi
        if [ -r /proc/diskstats ]; then
            printf '[mmc diskstats]\n'
            grep -E '[[:space:]]mmcblk[0-9]+[[:space:]]' /proc/diskstats
        fi
        qg_samples=$((qg_samples + 1))
        sleep 2
    done
}
qg_probe_after() {
    {
        printf 'game_pid=%s exit=%s launcher_stop_attempted=%s\n' "$1" "$2" "$3"
        qg_probe_memory
    } > "$QG_REPORT/after-memory.txt" 2>&1
    qg_probe_kernel > "$QG_REPORT/after-kernel.txt"
    qg_probe_allocator after
    [ "$QG_GAME_LOG" = "$QG_REPORT/game.log" ] || cp "$QG_GAME_LOG" "$QG_REPORT/game.log" 2>/dev/null || :
    sync
}

qg_probe_prelaunch() {
    {
        echo '[before targeted file cache reclaim]'
        qg_probe_memory
        echo '[mounts and ram-backed file inventory]'
        cat /proc/mounts
        du -skx /tmp /tmp/cubegm /run /dev/shm 2>&1
        echo '[largest slab caches by object bytes]'
        if [ -r /proc/slabinfo ]; then
            awk 'NR>2 {print $3*$4, $1}' /proc/slabinfo | sort -nr | head -n 12
        fi
        echo '[resident processes]'
        for qg_status in /proc/[0-9]*/status; do
            grep -E '^(Name|Pid|VmRSS|VmLck|VmSwap):' "$qg_status" | tr '\n' ' '
            printf '\n'
        done
        echo '[targeted clean file cache]'
        if [ -x /mnt/sdcard/cubegm/qg-cache-reclaim ]; then
            /mnt/sdcard/cubegm/qg-cache-reclaim "$FROGUI_CORE" /mnt/sdcard/cubegm/UI_Res.cpd /mnt/sdcard/cubegm/resource.cpd
        else
            echo 'Reclaim helper not executable'
        fi
        qg_probe_memory
    } > "$QG_REPORT/prelaunch-reclaim.txt" 2>&1
}

qg_probe_allocator() {
    {
        for qg_node in buddyinfo zoneinfo vmstat slabinfo; do
            printf '\n[/proc/%s]\n' "$qg_node"
            if [ -r "/proc/$qg_node" ]; then cat "/proc/$qg_node"; else echo 'unavailable'; fi
        done
        printf '\n[memory compression nodes]\n'
        for qg_node in /sys/class/zram-control /sys/block/zram* /sys/module/zswap /sys/module/zram; do
            if [ -e "$qg_node" ]; then ls -ld "$qg_node"; fi
        done
    } > "$QG_REPORT/$1-allocator.txt" 2>&1
}

qg_probe_mappings() {
    {
        printf 'PID=%s sample=%s\n' "$1" "$2"
        readlink "/proc/$1/cwd"
        for qg_fd in "/proc/$1"/fd/*; do
            qg_target=$(readlink "$qg_fd" 2>/dev/null) || continue
            case "$qg_target" in
                *ppsspp_ram*) printf '%s %s\n' "$qg_fd" "$qg_target" ;;
            esac
        done
        if [ -r "/proc/$1/maps" ]; then cat "/proc/$1/maps"; else echo 'maps unavailable'; fi
    } > "$QG_REPORT/maps-$2.txt" 2>&1
    if [ -r "/proc/$1/smaps" ]; then
        cat "/proc/$1/smaps" > "$QG_REPORT/smaps-$2.txt" 2>&1
    else
        printf '%s\n' 'smaps unavailable' > "$QG_REPORT/smaps-$2.txt"
    fi
}
