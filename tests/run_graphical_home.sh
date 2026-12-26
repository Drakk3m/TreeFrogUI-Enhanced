#!/bin/sh
# Host packages: build-essential pkg-config libfreetype-dev libharfbuzz-dev libssl-dev
set -eu
cd "$(dirname "$0")/.."
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
ulimit -c 0
ra_sources=
ra_flags=
ra_libs=
if [ -n "${RA_V1_PICOARCH:-}" ]; then
    : "${RA_V1_RCHEEVOS:?set pinned rcheevos source path}"
    ra_sources="$RA_V1_PICOARCH/ra_v1_launch.c $RA_V1_PICOARCH/ra_v1_progress.c $RA_V1_PICOARCH/ra_v1_nes.c $RA_V1_PICOARCH/third-party/utf8proc/utf8proc.c $RA_V1_RCHEEVOS/src/rcheevos/*.c $RA_V1_RCHEEVOS/src/rc_compat.c $RA_V1_RCHEEVOS/src/rc_util.c $RA_V1_RCHEEVOS/src/rhash/md5.c"
    ra_flags="-DFROGUI_RA_V1 -DRA_V1_FRONTEND -DRA_LAB_HOST -I$RA_V1_PICOARCH -Icommon -I$RA_V1_RCHEEVOS/include -I$RA_V1_RCHEEVOS/src/rcheevos"
    ra_libs="-l:libcrypto.so.3 -lpng16 -lz"
fi
${CC:-cc} ${CPPFLAGS:-} ${CFLAGS:-} ${LDFLAGS:-} $ra_flags -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Wl,--wrap=gettimeofday -Wl,--wrap=fopen -Wl,--wrap=system -Wl,--wrap=access -Wl,--wrap=malloc \
    -Wl,--wrap=opendir -Wl,--wrap=mkdir -Wl,--wrap=unlink -Wl,--wrap=rename -Wl,--wrap=sync \
    $(pkg-config --cflags freetype2 harfbuzz) \
    -Iexternal/SheenBidi -Iexternal/SheenBidi/Headers -Iexternal/SheenBidi/Source \
    -DSB_CONFIG_UNITY tests/test_graphical_home.c navigation_model.c ra_profile.c ra_game.c game_metadata.c filelist.c theme_resource.c render.c render_theme.c font.c \
    recent_games.c theme.c theme_profile.c favorites.c banner.c backlight.c input.c \
    core_override.c ext_filter.c screenshot.c common/i18n.c \
    external/SheenBidi/Source/SheenBidi.c $(pkg-config --libs freetype2 harfbuzz) \
    $ra_sources $ra_libs -lm -ldl -lpthread -lcrypto -o "$scratch/test_graphical_home"
mkdir "$scratch/library"
"$scratch/test_graphical_home" "$scratch/library"
echo 'PASS graphical_home'
