#!/bin/sh
# Removes what install.sh installed. Projects and settings stay.
set -eu
[ "$(id -u)" -ne 0 ] || { echo "Run this as the user who installed it, not as root." >&2; exit 1; }
data=${XDG_DATA_HOME:-$HOME/.local/share}
target=$data/lighting-studio
rules="/etc/udev/rules.d/60-lighting-studio.rules /etc/udev/rules.d/60-lighting-studio-ram.rules /etc/modules-load.d/lighting-studio.conf"
if [ -e "$target" ] && [ ! -f "$target/msi_mystic_light" ]; then
    echo "$target is not a Lighting Studio installation; nothing removed." >&2; exit 1
fi
rm -rf "$target"
rm -f "$data/applications/msi_mystic_light.desktop" "$data/icons/hicolor/256x256/apps/lighting-studio.png"
if [ "${1-}" != --no-udev ]; then
    removed=no
    for file in $rules; do
        if [ -e "$file" ]; then sudo rm "$file"; removed=yes; fi
    done
    [ "$removed" = no ] || sudo udevadm control --reload
fi
echo "Lighting Studio is removed. Kept: $data/Lighting Studio and ${XDG_CONFIG_HOME:-$HOME/.config}/Lighting Studio"
