# PawnIO AMD SMBus module

The user approved direct PawnIO integration on 2026-10-24. No OpenRGB process,
network helper, MSI driver or custom unsigned driver is used for RAM.

`SmbusPIIX4.bin` is the unchanged, signed AMD SMBus module from upstream
PawnIO.Modules release 0.2.11:
https://github.com/namazso/PawnIO.Modules/releases/tag/0.2.11

SHA-256: `91f9b4b1c39e3d399ce48477a89d8f6bd3e58a2241064a4daec3a1513dff56e5`
Size: 42,404 bytes. The host checks both before loading. PawnIO verifies the
upstream signature. This module is not rebuilt or modified by this project.

`source-0.2.11.zip` contains the corresponding upstream source, includes and
license obtained from GitHub's source archive endpoint for the release tag.
The module source is LGPL-2.1-or-later; see the included source copyright
headers and `../licenses/PawnIO-Modules-LGPL-2.1.txt`.

`PawnIO_setup.exe` is the unchanged, signed official PawnIO 2.2.0 installer from
https://github.com/namazso/PawnIO.Setup/releases/tag/2.2.0 (linked from https://pawnio.eu).
SHA-256: `1f519a22e47187f70a1379a48ca604981c4fcf694f4e65b734aaa74a9fba3032`
Size: 3,410,960 bytes. Authenticode signer: namazso.eu (GLOBALTRUST 2015 CODESIGNING 1),
verified valid on 2026-12-03. The official binaries are proprietary; upstream states
"redistribution of installer is allowed" and recommends pointing users to pawnio.eu
(https://github.com/namazso/PawnIO.Modules/wiki/Using-PawnIO-Modules). It is shipped so
the service installer works offline (owner decision 2026-12-03); the driver and library
are never extracted or shipped on their own.

The app loads the installed `Program Files/PawnIO/PawnIOLib.dll` directly. The optional
installer/Install-LightingStudio.ps1 runs the bundled installer only when PawnIO is
absent, after checking its pinned SHA-256, and installs Lighting Studio's own service.
Portable mode never runs it; install PawnIO 2.x from https://pawnio.eu there.
No unsigned module fallback or PawnIO device ACL change is performed. See
docs/WINDOWS_SERVICE.md for the service boundary. Installing PawnIO requires Windows elevation. Runtime
driver/mutex access must also be permitted by the current security policy. The
official installed driver grants access to SYSTEM/administrators. Installed
service mode keeps RAM access inside SYSTEM and the editor unelevated; portable
direct mode needs an administrator process. The app does not elevate itself or
change the driver ACL.

The RAM host adapter is currently qualified only for AMD SMBus PCI 1022:790b,
primary port 0, addresses 0x71/0x73, exact ENE AUDA0-E6K5-0101 firmware and eight
LEDs. Profile VID/PID identify the PCI bus controller, not fabricated USB RAM.
GUI discovery selects registers to read identity/configuration. It does not
change colors, remap addresses, write SPD, save flash, or sweep other addresses.
`--scan` remains passive and skips active RAM probing. `--probe-ram` is an
explicit identity-only diagnostic (no colors) and exits without opening the UI.

SMBus operations hold `Global\Access_SMBUS.HTP.Method` across a full ENE read or
frame. The primary bus selection is restored afterwards, even on transfer errors.
The lock wait is bounded to 250 ms; module transfer timeouts are upstream-owned.
Programs that ignore the shared mutex can still conflict; use the existing
startup conflict dialog to choose which software may control RGB hardware.

## Updating the dependency

The runtime is loaded from the official installed location on each application
start; updating that installation takes effect after restarting Lighting Studio.
The current ABI guard accepts major version 2 and verifies required entry points.
It is a compatibility check, not an online latest-version check.

The SMBus module is separately pinned to 0.2.11, its size and SHA-256. Checked 2026-12-03:
PawnIO 2.2.0 is still the latest installer, and PawnIO.Modules 0.2.12 ships a byte-identical
`SmbusPIIX4.bin`, so no update is needed. A new installer version means replacing
`PawnIO_setup.exe` and its SHA-256 in this file, the installer script and docs/WINDOWS_SERVICE.md. Check
https://github.com/namazso/PawnIO.Modules/releases/latest and https://pawnio.eu for
upstream updates before qualifying a new application release. New modules require
an explicit source/license, ABI and protocol review, updating the pinned binary,
source archive and integrity check together, followed by Release/Debug and RAM
regression checks. Physical output must be requalified separately. No automatic
download, installation, driver replacement or online update checker is implemented.
