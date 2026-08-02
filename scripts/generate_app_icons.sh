#!/bin/sh
set -eu

project_root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
source_svg="$project_root/assets/app-icon/app-icon.svg"
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT HUP INT TERM

qlmanage -t -s 1024 -o "$work_dir" "$source_svg" >/dev/null 2>&1
master_png="$work_dir/app-icon.svg.png"

iconset="$work_dir/AppIcon.iconset"
mkdir -p "$iconset"
for entry in \
    icon_16x16.png:16 \
    icon_16x16@2x.png:32 \
    icon_32x32.png:32 \
    icon_32x32@2x.png:64 \
    icon_128x128.png:128 \
    icon_128x128@2x.png:256 \
    icon_256x256.png:256 \
    icon_256x256@2x.png:512 \
    icon_512x512.png:512 \
    icon_512x512@2x.png:1024
do
    name=${entry%%:*}
    size=${entry##*:}
    sips -z "$size" "$size" "$master_png" \
        --out "$iconset/$name" >/dev/null
done
iconutil -c icns "$iconset" \
    -o "$project_root/platform/macos/resources/AppIcon.icns"

ico_pngs=""
for size in 16 20 24 32 40 48 64 256
do
    output="$work_dir/app-icon-$size.png"
    sips -z "$size" "$size" "$master_png" --out "$output" >/dev/null
    ico_pngs="$ico_pngs $output"
done
# The paths are generated above and contain no whitespace.
# shellcheck disable=SC2086
python3 "$project_root/scripts/pngs_to_ico.py" \
    --out "$project_root/platform/windows/resources/AppIcon.ico" \
    $ico_pngs

cp "$master_png" "$project_root/assets/app-icon/app-icon-1024.png"
