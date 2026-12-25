# Third-party runtime components

Qt is dynamically linked and remains replaceable. The WebP image format plugin
is unmodified Qt ImageFormats v6.8.3 (commit
3b6b1fb96041f1bc85a8f42593bef2ee7bcdca6c), built with its bundled libwebp.
Qt plugin copyright: Copyright (C) 2016, 2019 The Qt Company Ltd.
Qt code is used under LGPL-3.0-only; license texts and libwebp copyright/patent
notices are included in third_party/licenses and copied beside the application.

Corresponding Qt ImageFormats source (including plugin and bundled libwebp):
https://code.qt.io/cgit/qt/qtimageformats.git/tree/?id=3b6b1fb96041f1bc85a8f42593bef2ee7bcdca6c

Build/replacement instructions: tools/build-webp.ps1 and README.md. The image
plugin can be replaced in the application's imageformats directory; the
application does not enforce signatures or checksums on replacement plugins.
Qt Core/Gui/Widgets, JPEG/GIF and the Windows platform plugin are supplied by
the user's matching dynamically linked Qt SDK, under Qt's respective licenses.
HIDAPI is separately supplied by the configured HIDAPI installation; see README.
Research references do not add runtime code or change these licenses.

The Linux package (`scripts/package_linux.py`) also copies the Qt, HIDAPI and dependent libraries of the build system into
`lib/`. Built on Ubuntu (CI), it carries their license texts and a package list with versions in
`third_party/licenses/linux`. On other distributions the script cannot collect them and warns: do not publish that package.

193 products in `components/` (IDs `hardware.*`) were converted once on
2026-11-28 from the component metadata of a local SignalRGB 2.5.86 installation.
They contain only product name, maker, LED count, LED positions and address
mapping, with categories and names checked by the owner. The application no
longer reads a SignalRGB installation. No SignalRGB application code, scripts,
effects, images or binaries are distributed or executed. Product names identify
compatible hardware; no affiliation is implied.

Tool icons in `assets/icons/` are Material Symbols (Outlined) by Google,
licensed under the Apache License 2.0 (`third_party/licenses/MaterialSymbols-Apache-2.0.txt`),
copied unmodified as SVG (play and stop in the filled style) and tinted at run time.
The `shape-*` icons are our own.

Restored peripheral protocol encoders retain their GPL-2.0-or-later headers and
OpenRGB provenance from the original Lighting Studio source worktree. They cover
Roccat Kone/Vulcan, Razer Basilisk V3 and SteelSeries Apex 3. The Vulcan ISO geometry
also derives from OpenRGB's RoccatVulcan120AimoLayouts, as documented in the original
RoccatVulcanDriver. See LICENSE and the detailed source-header attribution.

The restored AeroBackend derives from the original Lighting Studio
GigabyteAeroDriver, with GPL-2.0-or-later provenance to OpenRGB's
GigabyteRGBFusion2BlackwellGPUController and i2c_smbus_nvapi. The NVIDIA
NVAPI driver is not bundled. Source headers retain their attribution.
No OpenRGB executable or RAM helper is distributed; for PawnIO see below.

The ASRock Polychrome USB motherboard module (`modules/asrock-polychrome`,
`src/protocol/AsrockPolychromeProtocol.*`) is a from-scratch reimplementation
of the live color reports in OpenRGB's GPL-2.0-or-later
ASRockPolychromeUSBController, written by reading OpenRGB's source (not copied
from it), compared with SignalRGB's plugin and ASRock's own software; see
docs/ASROCK_POLYCHROME_USB_PROTOCOL.md. No ASRock file or data is included.
Source comments retain provenance.

On Windows, RAM support directly calls the installed official PawnIOLib ABI; on
Linux it uses the kernel's i2c-dev interface, and the Linux package contains no
PawnIO file. ENE register
encoding and AMD SMBus transfer layout follow OpenRGB's GPL-2.0-or-later
ENESMBusController/ENESMBusInterface and i2c_smbus_pawnio references; source
comments retain provenance. The unchanged signed SmbusPIIX4.bin is from
namazso/PawnIO.Modules 0.2.11 (Steve-Tech and upstream contributors), under
LGPL-2.1-or-later. Its corresponding source archive and license are included
under third_party/pawnio and third_party/licenses. See third_party/pawnio/README.md.
The official PawnIO binaries are proprietary; upstream allows redistributing the
installer ("redistribution of installer is allowed",
https://github.com/namazso/PawnIO.Modules/wiki/Using-PawnIO-Modules). The package
ships the unchanged, signed official PawnIO 2.2.0 installer as
third_party/pawnio/PawnIO_setup.exe (from https://pawnio.eu, (c) namazso). The
portable app never runs it. The explicitly invoked optional service installer
verifies its pinned SHA-256 and invokes it from the already elevated installation
process when PawnIO is absent. No driver, library or modified binary is extracted
or distributed separately.

## Hardware artwork

Technical hardware SVGs are original Lighting Studio drawings under
GPL-2.0-or-later. All runtime SVGs are compiled into the application; no remote
images are fetched. Qt SVG is dynamically linked under the same LGPL-3.0 terms
as the other Qt runtime libraries and is replaceable as Qt6Svg.dll.

Keyboard schematic key positions follow the shipped Vulcan ISO component geometry,
whose OpenRGB-derived mapping provenance is described above. Fullsize models share this registered SVG; per-key colored markers continue to
use the saved LED positions, while zone devices retain their real zone markers.

## HP Omen 30L protocol module

modules/hp-omen/HpOmenModule.cpp adapts OpenRGB HPOmen30LController and
RGBController_HPOmen30L, revision aac7e5511439e020ddae88e78bd400c71b8d4a9c,
under GPL-2.0-or-later. The adapted module retains that SPDX license.
See docs/HP_OMEN_MIGRATION.md for provenance, behavior and qualification limits.

## Gigabyte Fusion2 USB module

modules/gigabyte-fusion2 and src/protocol/GigabyteFusion2Protocol.* adapt
OpenRGB GigabyteRGBFusion2USBController, revision c1274327, by jackun and megadjc,
under GPL-2.0-or-later. The adapted module and protocol retain that SPDX license.
See docs/GIGABYTE_FUSION2_USB.md for provenance, behavior and qualification limits.

Board names, product IDs, ARGB header zones and header labels in 443 of the
profiles/gigabyte-*.json files, and the third header in two more, are generated
from GigabyteFusion2USB_Devices.cpp of the same revision, by chrism and megadjc, under GPL-2.0-only, and compared with
Gigabyte's own software; some header labels follow the latter. No Gigabyte file or data table is included.

## ASUS Aura USB module

modules/asus-aura-usb and src/protocol/AsusAuraUsbProtocol.* adapt OpenRGB
AsusAuraUSBController, revision c1274327, by Martin Hartl (inlart), under
GPL-2.0-or-later. The adapted module and protocol retain that SPDX license.
See docs/ASUS_AURA_USB_PROTOCOL.md for provenance, behavior and qualification limits.

## MSI Mystic Light 185-byte module

modules/msi-mystic185 and src/protocol/MsiMystic185Protocol.* adapt OpenRGB
MSIMotherboard185Controller, revision c1274327, by T-bond and Adam Honse (direct
mode after Aleksandr Garashchenko's mystic-why), under GPL-2.0-or-later. The
adapted module and protocol retain that SPDX license.
See docs/MSI_MYSTIC_185_PROTOCOL.md for provenance, behavior and qualification limits.
