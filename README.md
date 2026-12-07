# Lighting Studio

![CI](https://github.com/Delcado19/msi-mystic-light/actions/workflows/ci.yml/badge.svg)

A standalone Windows app for configuring and driving RGB lighting across motherboards and
peripherals, independent of MSI's own Mystic Light software. It combines a component/layout
editor, a layered effects editor and a background Windows service into one tool, and ships
with its own reverse-engineered hardware drivers rather than wrapping an existing RGB SDK.

![Effects workspace with two layers, two fans and a strip](docs/images/workspace-effects.png)

*Effects workspace, GS-06-R55 (rendered by the test suite with a sample layout).*

## Features

- **Components & Layout** — arrange physical devices and LED headers spatially; a searchable
  picker supplies product categories and LED mappings; per-device LED arrangement can be
  edited independently of wire order.
- **Effects editor** — layered paint, shapes, gradients, masks, blend modes and undo/redo;
  native procedural patterns (Plasma, Kaleidoscope, Fireworks, Voronoi, DNA, and more — see
  [the effect backlog](docs/EFFECT_BACKLOG.md)) with no dependency on SignalRGB or any other
  third-party lighting app.
- **Hardware workspace** — a flat endpoint/profile/state overview with per-channel
  Stop/Resume, automatic reconnection and read-only `--scan`/`--inspect` discovery.
- **Background service** — hardware output keeps running without the editor open; see
  [service installation and limits](docs/WINDOWS_SERVICE.md).
- **Snap-to-grid, autosave/recovery, and a portable project format.**

## Supported hardware

The app loads hardware support as independent driver plugins and JSON device profiles
(see [`docs/HARDWARE_MODULES.md`](docs/HARDWARE_MODULES.md) for the module contract and how
to add a device). No vendor RGB application is required for any of these:

| Module | Devices | Hardware-confirmed? |
| --- | --- | --- |
| `msi.gen1` | MSI MPG B850 EDGE TI WIFI (MS-7E62) JARGB headers | Yes |
| `msi.gen1` | 75 further MSI boards of the same protocol family, only after opt-in (see below) | No |
| `gigabyte.fusion2-usb` | 4 Gigabyte Fusion2 USB boards, only after opt-in | No |
| auxiliary backends | MSI I/O shield, Gigabyte AERO OC (NVAPI), ADATA XPG RAM (via PawnIO) | Yes |
| auxiliary backends | AOC AGON3 AG276QZD2 rear light (WinUSB, one color; close G-Menu), only after opt-in | Yes (owner, R78) |
| `lighting.peripherals` | Roccat Vulcan 100/120 Aimo, Razer Basilisk V3 | Yes |
| `lighting.peripherals` | AJAZZ AK35I V4 over the cable (File > Settings, experimental) | Yes |
| `lighting.peripherals` | Roccat Kone Aimo, SteelSeries Apex 3 | No |
| `hp.omen30l` | HP Omen 30L | No |
| `asrock.polychrome-usb` | ASRock Polychrome USB (profile not shipped; see below) | No |

Lighting Studio only supports devices that can play its effects live. Boards that only offer
a fixed set of built-in effects are out of scope: their vendor software already covers that
(owner decision 2026-12-02). The Lenovo motherboard module was removed for this reason; the
ASRock Polychrome module stays in the source tree, but its profile is no longer shipped until a
live (Direct) output path exists.

"Hardware-confirmed" means the owner has observed real output on that device; everything else
is implemented and covered by software tests only.

### ⚠️ Untested hardware

Profiles marked `"untested": true` were derived from other projects' data and never checked on
real hardware. Lighting Studio does not detect such a device until you enable it in
**File > Untested hardware...** and confirm a warning. An untested board receives data only once
you attach parts to it and output runs. An untested standalone device (mouse, keyboard, monitor) has
no parts to attach: after the next hardware scan it is placed like a tested one and receives data.

**Use untested profiles at your own risk.** Wrong data can disturb the lighting or, in the worst
case, damage the lighting controller. The software is provided without warranty (see
[LICENSE](LICENSE), GPL-2.0-or-later, sections 11 and 12), and the authors accept no liability for
any damage. The current per-device test status is kept in [`CONTINUE.md`](CONTINUE.md) ("Hardware status").

## Getting started

Extract a Release build and run **`Install.cmd`** under `installer/` for automatic playback
(a Windows service owns hardware output; the editor runs unelevated). Or run
**`msi_mystic_light.exe`** from the extracted folder for a portable run with no installation.
In a source checkout, `Start-Lighting.cmd` starts the Release build in `build\r10` (see
"Building from source"); without that build it starts the installed editor, and without either it
stops with a hint.

Useful command-line flags on `msi_mystic_light.exe`:

- `--scan` — read-only hardware/profile discovery, no device is opened.
- `--inspect` — validate local module/component catalogs without starting the UI.
- `--component-dir` / `--module-dir` — point at an alternate local catalog.
- `--editor` — skip the startup "competing RGB process" dialog; output still starts automatically.

The binaries are currently unsigned (no SignPath or code-signing claim).

## Building from source

Requires an x64 Visual Studio developer prompt, CMake, Ninja, a Qt 6.8+ installation with the Shader Tools module
(Widgets, Svg, Network, Test; see `CMakeLists.txt`), and hidapi.

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build build
ctest --test-dir build --output-on-failure
```

`Start-Lighting.cmd` looks for the build in `build\r10`; use `-B build/r10` instead of `-B build`
(and `--test-dir build/r10`) when you want to start it that way.

If hidapi isn't on CMake's search path, add `-Dhidapi_ROOT=C:/path/to/hidapi-sdk` (the directory
must contain `include/hidapi.h` and `lib/hidapi.lib`), or install it via vcpkg and pass
`-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake`.

The build also needs matching Release and Debug WebP image-format plugins
(`qwebp(d).dll`). If your Qt install already includes the ImageFormats addon, nothing further
is needed; otherwise run `tools/build-webp.ps1` once to build them from the pinned Qt
ImageFormats source — see [third-party notices](THIRD_PARTY_NOTICES.md) for details. RAM
lighting additionally needs the official [PawnIO](https://pawnio.eu) 2.x runtime; the service
installer installs the bundled official PawnIO 2.2.0 installer when it is missing, the portable app
needs it installed separately. See `third_party/pawnio/README.md`.

`.github/workflows/ci.yml` builds the project and runs the full hardware-free CTest suite on
every push; see [`CONTINUE.md`](CONTINUE.md) for current implementation status and the
hardware-qualification log, which stays separate from automated CI.

Use `python scripts/package_release.py --runtime <release-directory> --archive <zip-path>`
to package the Windows build. The ZIP includes the portable editor, Windows
service, installer, uninstaller, and the Qt and hidapi DLLs; the Microsoft Visual C++ x64 runtime is a
prerequisite and is not in the ZIP. The script writes a `.zip.sha256` sidecar unless `--no-checksum` is given
(local test builds: `Downloads\LightingStudio-local-r<revision>.zip`, `--folder LightingStudio-r<revision> --no-checksum`).
See the [release notes](docs/RELEASE_NOTES_0.1.0.md) for the public release format.

## Documentation

Current state and open checks: [`CONTINUE.md`](CONTINUE.md). Every file in `docs/` is listed here
(`tests/docs/test_docs_consistency.py` enforces it).

**Editor, output and service**
- [`docs/LIGHTING_EDITOR.md`](docs/LIGHTING_EDITOR.md) — editor controls, navigation and identity.
- [`docs/OUTPUT_SESSION.md`](docs/OUTPUT_SESSION.md) / [`docs/WINDOWS_SERVICE.md`](docs/WINDOWS_SERVICE.md) — output scheduling and the background service.
- [`docs/EFFECT_BACKLOG.md`](docs/EFFECT_BACKLOG.md) — implemented and planned effects.
- [`docs/VENDOR_SUITE_COEXISTENCE.md`](docs/VENDOR_SUITE_COEXISTENCE.md) — running next to vendor suites.
- [`docs/ANALYSIS_ASSISTANT_PLAN.md`](docs/ANALYSIS_ASSISTANT_PLAN.md) — missing-hardware assistant.
- [`docs/RELEASE_NOTES_0.1.0.md`](docs/RELEASE_NOTES_0.1.0.md) — release notes.

**Hardware**
- [`docs/HARDWARE_MODULES.md`](docs/HARDWARE_MODULES.md) — driver modules, profile schema, per-module status.
- [`docs/HARDWARE_SUPPORT_STRATEGY.md`](docs/HARDWARE_SUPPORT_STRATEGY.md) — policy for adding new hardware.
- Protocols of built drivers: [`MB_800_HID_PROTOCOL`](docs/MB_800_HID_PROTOCOL.md) (MSI boards),
  [`JARGB2_TOPOLOGY_TEST`](docs/JARGB2_TOPOLOGY_TEST.md), [`AJAZZ_AK35I_V4_PROTOCOL`](docs/AJAZZ_AK35I_V4_PROTOCOL.md),
  [`AOC_AGON_LIGHTFX_PROTOCOL`](docs/AOC_AGON_LIGHTFX_PROTOCOL.md), [`GIGABYTE_FUSION2_USB`](docs/GIGABYTE_FUSION2_USB.md),
  [`HP_OMEN_MIGRATION`](docs/HP_OMEN_MIGRATION.md).
- [`docs/hardware-inventory/README.md`](docs/hardware-inventory/README.md) — generated OpenRGB/SignalRGB inventory (reference data).

**Archive** — [`docs/archive/`](docs/archive/): finished research (MSI vendor software, RAM/PawnIO access, OpenRGB and
SignalRGB studies, other board vendors, ASUS Aura). Historical, not maintained; never a source of current state.

## Related repos

Part of a local repo cluster under `Software_Projects/Lighting-Projects/`:

- `../OpenRGB/OpenRGB` — our own OpenRGB fork with `MSIMysticLight290Controller`.
- `../OpenRGB/OpenRGBResearch` — raw packet captures and analysis scripts.

## License

Original project code is licensed under GPL-2.0-or-later; see [LICENSE](LICENSE). Qt and other
bundled components remain under their own licenses; see
[third-party notices](THIRD_PARTY_NOTICES.md). Research documents describe vendor behavior in
our own words and do not relicense or include vendor software.
