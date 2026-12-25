LIGHTING STUDIO - LINUX PACKAGE (EXPERIMENTAL)

Tested once with RGB hardware on Linux. It runs on the distribution release it
was built on, or a newer one (x86_64). Qt is included.

Install:    installer/install.sh      (as your normal user, no root shell)
Remove:     ~/.local/share/lighting-studio/installer/uninstall.sh
Portable:   ./msi_mystic_light        (devices need the udev rule, see below)

install.sh copies the program to ~/.local/share/lighting-studio, adds a menu
entry and asks for sudo once: the udev rule 60-lighting-studio.rules lets the
logged-in user open the supported USB lighting controllers.

RAM lighting (ADATA XPG on AMD boards, never tested on Linux):
installer/install.sh --ram      also loads i2c-dev and opens the SMBus for you.
The RAM's configuration chips (SPD) sit on the same bus; with this option any
program you run can write to it. Lighting Studio writes only to the lighting
controllers at 0x71 and 0x73. Close OpenRGB first.

Not available on Linux yet:
- the background service: lighting runs only while the program is open
- graphics card lighting, and the AOC AGON monitor
- the check for other RGB programs; close OpenRGB and the like yourself
