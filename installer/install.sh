#!/bin/sh
# Installs Lighting Studio for the current user. Only the device access rule needs sudo; --no-udev leaves it out.
# --ram also opens the SMBus of AMD boards for RAM lighting. It is a choice of its own: the RAM's configuration chips (SPD)
# sit on the same bus, and any program of the logged-in user can then write to it.
set -eu
[ "$(id -u)" -ne 0 ] || { echo "Run this as your normal user, not as root." >&2; exit 1; }
udev=yes
ram=no
[ $# -le 1 ] || { echo "Usage: $0 [--no-udev | --ram]" >&2; exit 2; }
case "${1-}" in
    "") ;;
    --no-udev) udev=no ;;
    --ram) ram=yes ;;
    *) echo "Usage: $0 [--no-udev | --ram]" >&2; exit 2 ;;
esac
source=$(cd "$(dirname "$0")/.." && pwd)
data=${XDG_DATA_HOME:-$HOME/.local/share}
target=$data/lighting-studio
[ -x "$source/msi_mystic_light" ] || { echo "Incomplete package: msi_mystic_light is missing." >&2; exit 1; }
[ "$source" != "$target" ] || { echo "Run install.sh from an unpacked package, not from the installation." >&2; exit 1; }
if [ -e "$target" ] && [ ! -f "$target/msi_mystic_light" ]; then
    echo "$target exists and is not a Lighting Studio installation; nothing changed." >&2; exit 1
fi

# Copy first, swap second: a failed copy keeps the installed version.
mkdir -p "$data/applications" "$data/icons/hicolor/256x256/apps"
rm -rf "$target.new"
cp -R "$source" "$target.new"
rm -rf "$target"
mv "$target.new" "$target"
cp "$source/installer/lighting-studio.png" "$data/icons/hicolor/256x256/apps/lighting-studio.png"
while IFS= read -r line; do
    case $line in Exec=*) printf 'Exec="%s/msi_mystic_light"\n' "$target" ;; *) printf '%s\n' "$line" ;; esac
done < "$source/installer/msi_mystic_light.desktop" > "$data/applications/msi_mystic_light.desktop"
echo "Installed to $target"

if [ "$udev" = yes ]; then
    echo "Device access: sudo installs /etc/udev/rules.d/60-lighting-studio.rules"
    if sudo install -m 644 "$source/installer/60-lighting-studio.rules" /etc/udev/rules.d/60-lighting-studio.rules &&
        sudo udevadm control --reload && sudo udevadm trigger --subsystem-match=hidraw; then
        echo "Device access is set up."
    else
        echo "The program is installed, but without the rule it cannot open lighting devices. Run install.sh again." >&2
        exit 1
    fi
else
    echo "Without the udev rule the program cannot open lighting devices."
fi

if [ "$ram" = yes ]; then
    echo "RAM access: sudo installs /etc/udev/rules.d/60-lighting-studio-ram.rules and loads i2c-dev at every start"
    if sudo install -m 644 "$source/installer/60-lighting-studio-ram.rules" /etc/udev/rules.d/60-lighting-studio-ram.rules &&
        echo i2c-dev | sudo tee /etc/modules-load.d/lighting-studio.conf >/dev/null &&
        sudo modprobe i2c-dev && sudo udevadm control --reload && sudo udevadm trigger --subsystem-match=i2c-dev; then
        echo "RAM access is set up."
    else
        echo "The program is installed, but RAM access could not be set up." >&2
        exit 1
    fi
fi
