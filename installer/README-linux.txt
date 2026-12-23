LIGHTING STUDIO - LINUX PACKAGE (EXPERIMENTAL)

Never tested with RGB hardware on Linux. It runs on the distribution release it
was built on, or a newer one (x86_64). Qt is included.

Install:    installer/install.sh      (as your normal user, no root shell)
Remove:     ~/.local/share/lighting-studio/installer/uninstall.sh
Portable:   ./msi_mystic_light        (devices need the udev rule, see below)

install.sh copies the program to ~/.local/share/lighting-studio, adds a menu
entry and asks for sudo once: the udev rule 60-lighting-studio.rules lets the
logged-in user open the supported USB lighting controllers.

Not available on Linux yet:
- the background service: lighting runs only while the program is open
- RAM and graphics card lighting, and the AOC AGON monitor
- the check for other RGB programs; close OpenRGB and the like yourself
