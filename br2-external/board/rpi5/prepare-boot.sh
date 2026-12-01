#!/bin/sh
set -eu

board_dir=$(dirname "$0")
boot_dir="$1/rpi-firmware"
config="$boot_dir/config.txt"

mkdir -p "$boot_dir/overlays"
"$HOST_DIR/bin/dtc" -@ -I dts -O dtb \
    -o "$boot_dir/overlays/ajax-sensor-hub.dtbo" \
    "$board_dir/sensor-hub.dtso"

if ! grep -qxF 'dtoverlay=sensor-hub' "$config"; then
	printf '\n[all]\ndtoverlay=sensor-hub\n' >> "$config"
fi
