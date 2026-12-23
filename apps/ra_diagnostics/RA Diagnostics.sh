#!/bin/sh
card=/mnt/sdcard
base=$card/roms/ports/.ra-kernel-stock
reports=$card/RA-diagnostics-reports
while read -r device mount type flags rest; do
    [ "$mount" = "$card" ] || continue
    case ",$flags," in
        *,rw,*)
            if mkdir -p "$reports" && [ ! -L "$reports" ] && [ ! -L "$reports/startup.log" ]; then
                printf 'Ports launcher entered; starting PicoArch diagnostic core\n' > "$reports/startup.log"
                sync
            fi
            ;;
    esac
    break
done < /proc/mounts
# Use the existing PicoArch hardware presenter and controller mapping.
exec "$card/cubegm/picoarch" "$base/stock-app" "$base/run.sh"
