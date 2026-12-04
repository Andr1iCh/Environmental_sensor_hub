#!/bin/sh
set -eu

target_dir=$1
fstab="$target_dir/etc/fstab"
entry="/dev/mmcblk0p3 /data ext4 nosuid,nodev,noexec,nofail 0 0"

install -d -m 0755 "$target_dir/data"

if ! grep -Fxq "$entry" "$fstab"; then
	printf '%s\n' "$entry" >> "$fstab"
fi