#!/bin/sh
set -eu

board_dir=$(dirname "$0")
boot_dir="$1/rpi-firmware"
config="$boot_dir/config.txt"

mkdir -p "$boot_dir/overlays"
"$HOST_DIR/bin/dtc" -@ -I dts -O dtb \
    -o "$boot_dir/overlays/sensor-hub.dtbo" \
    "$board_dir/sensor-hub.dtso"

if ! grep -qxF 'dtoverlay=sensor-hub' "$config"; then
	printf '\n[all]\ndtoverlay=sensor-hub\n' >> "$config"
fi

install -m 0644 "$1/Image" "$boot_dir/Image"
install -D -m 0644 "$board_dir/extlinux.conf" "$boot_dir/extlinux/extlinux.conf"