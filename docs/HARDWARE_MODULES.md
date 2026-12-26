# Hardware modules

Driver plugins, device profiles and component definitions. Per-device test status: the generated table in `README.md` and `CONTINUE.md` (source: `hardwareStatus` in each profile).

## Modules

| Module ID | DLL | Devices | Notes |
|---|---|---|---|
| `msi.gen1` | `msi_gen1_module.dll` | MSI 800-series boards (MS-7E62 + 75 opt-in) | 75 profiles opt-in |
| `lighting.peripherals` (API 3) | `peripherals_module.dll` | Roccat Vulcan 100/120, Kone Aimo; Razer Basilisk V3; SteelSeries Apex 3; AJAZZ AK35I V4 (experimental setting) | |
| `lighting.auxiliary` | `auxiliary_module.dll` | MSI I/O shield, RTX 5080 AERO OC (NVAPI), XPG RAM (PawnIO; Linux i2c-dev), AOC AGON3 (WinUSB) | AGON3: one color over USB (R78) |
| `gigabyte.fusion2-usb` | `gigabyte_fusion2_module.dll` | 459 Gigabyte Fusion2 USB board profiles (opt-in) | `GIGABYTE_FUSION2_USB.md` |
| `asus.aura-usb` | `asus_aura_usb_module.dll` | ASUS boards with five Aura USB controllers, ARGB headers (opt-in) | `ASUS_AURA_USB_PROTOCOL.md` |
| `msi.mystic185` | `msi_mystic185_module.dll` | Older MSI boards, 69 USB product IDs (opt-in) | `MSI_MYSTIC_185_PROTOCOL.md` |
| `hp.omen30l` | `hp_omen_module.dll` | HP Omen 30L, HID `103C:84FD`, 7 single-color zones (opt-in) | `HP_OMEN_MIGRATION.md` |
| `asrock.polychrome-usb` | `asrock_polychrome_module.dll` | ASRock boards with Polychrome USB `26CE:01A2`, headers and onboard zones (opt-in) | `ASROCK_POLYCHROME_USB_PROTOCOL.md` |

Scope (owner 2026-12-02): only devices that play our effects live. `lenovo.motherboard` was removed (USB zones not
addressable, OpenRGB #2999). Loading modules, validating profiles and creating drivers never opens or writes a device.

## Responsibilities

- Host: inventory, conflict handling, exact device/interface and profile selection, transport ownership.
- Profile (`profiles/*.json`): identity selectors, channels, capacities, protocol addresses. Capacity is not an attached
  LED count.
- Driver plugin: validates its profile fields; turns native settings or RGB samples into reports. Effects and UI use only
  `IDriver` and `RgbColor`.
- Component definition (`components/*.json`, user folder): attached product and LED geometry, no protocol.

## Writing a module

1. Implement `IDriverModule` and `IDriver` (`src/modules/IDriverModule.h`); export with `Q_PLUGIN_METADATA` /
   `Q_INTERFACES` like `modules/msi-gen1/MsiModule.cpp`.
2. Metadata: unique `id`, `apiVersion` 1 (feature reports), 2 (output reports) or 3 (read-back: `getFeatureReport`,
   `readInputReport`), nonempty `version`. Interface IID `org.msi-mystic-light.DriverModule/1.1`; 1.0 modules are
   refused. 1.1 added `IDriver::framePending()` (true while a busy device has not applied the last frame).
3. Validate addresses without touching devices; use only the host-supplied `IHidDevice`.
4. Add profiles, a CMake MODULE target, fake-transport tests, the DLL to the installer/service allowlist
   (`installer/Install-LightingStudio.ps1`, `src/service/main.cpp`, `scripts/package_release.py`).
5. New untested profiles carry `"untested": true` (`tests/docs/test_msi_gen1_inventory.py` enforces it).

Not a C ABI and not a sandbox: a module runs with host rights (LocalSystem in the service). Build with the same Qt,
MSVC and SDK. No remote module installation.

## Profile schema 1

- Required: `schemaVersion: 1`, `id`, `driverId`, `name`, `match`, nonempty `channels`. Max 1 MiB.
- `match`: `vendorId`, `productId` (1..65535); optional `usagePage`, `usage`, `interfaceNumber`, `boardManufacturer`,
  `boardModel`, `transport` (`hid` default, `nvapi`, `pawnio` = the RAM bus on both systems, `winusb`), `endpoint`. Unknown selectors are rejected.
  Strings match trimmed and case-insensitive; a missing identity field never matches. Board fields are optional (the
  ASUS profiles name only the manufacturer).
- Channel: unique `id`, `maxLeds` (1..65535), `direct`, `nativeModes`, `address`; optional `fixedLeds`, `label`
  (printed name), `kind` (`argb-5v`, `rgb-12v`). An address with `componentId` marks a built-in device: exactly one
  placement, fixed in the channel editor.
- Optional `untested: true`: hidden until enabled in File > Untested hardware.
- `hardwareStatus` (docs only, ignored by the app): `{"status": "owner-confirmed" | "unknown" | "not-tested",
  "evidence": "..."}`. The single source of device test status: edit it here, then run
  `python scripts/hardware_status.py` to regenerate the README and CONTINUE tables (the docs test checks them).

## Component schema

- `schemaVersion`, `id`, `name`, `ledCount`, `mapping` (permutation of wire indices), `positions` (product units, 20 canvas
  px each). Optional: `manufacturer`, `category`, `housing`, `layers`, `nonPhysicalSlots`, `baseId`, `verification`
  (`verified`, `manufacturer`, `unverified`; missing = unverified). Schema 2 stores addresses separately from points.
- Built-ins ship in `components/`, 193 products of them (IDs `hardware.*`) derived from SignalRGB; a user file with a
  built-in ID is skipped. File name: `hardware.<kind>.<name>.<8 hex>.json` (first 8 hex digits of the ID's SHA-256, as for
  user files; characters Windows forbids become `_`). Projects and profiles refer to the `id`, so it never changes; name
  and file name may. Two files with the same ID stop the catalog from loading: unpack a package into a new folder.
- Names: maker, model, size; a product type only where the model is unclear without it (`Corsair QL Fan`), sizes as
  `120` or `(240 mm)`, variants and LED counts in parentheses. Checked by `tests/docs/test_component_files.py`.
- `channelMapping` chains products in wire order; rejects unknown IDs, overflow of `maxLeds` and wrong `fixedLeds` totals.

## Discovery

- `--scan`: OS board identity (Windows registry `BaseBoardManufacturer`/`BaseBoardProduct`; Linux
  `/sys/class/dmi/id/board_vendor`, `board_name`), HID endpoints, every matching profile/endpoint pair. Opens nothing.
  RAM is skipped in `--scan`.
- Hardware without a usable profile: `src/platform/DeviceInventory*.cpp` reads the system's lists of USB devices, graphics cards
  and (Windows) memory for **Missing a device?** and the notice on Devices (`ANALYSIS_ASSISTANT_PLAN.md`). Opens nothing.
- All candidates are kept; no automatic first match. Board headers are never assigned automatically (only peripherals
  and the I/O shield of tested boards).

## Device notes

### MSI gen1

- 18-zone profiles, at most 120 LEDs per channel (manual: 240, not checked). Direct mode only for the documented
  ARGB/EZ zones. Headers are armed via transient 0x50 before 0x51. Unconfigured zones start Off. Nothing is saved to
  board NVRAM. Protocol: `MB_800_HID_PROTOCOL.md`.
- I/O shield: whole-zone 0x50 Steady, average of up to 11 samples, sent on change (max 30 Hz).
- `discoverLeds()` returns Unknown without I/O for MSI.

### NVAPI GPU

`nvapi://10de:2c02/1458:4179` = one RTX 5080 AERO OC (PCI `2C0210DE`, subsystem `41791458`). Opening verifies the
lighting signature over NVAPI I2C V3; output is volatile 64-byte `0x16` RGB on port 1 / address 0x75. Flash save `0x13`
is never sent. Several matching GPUs are rejected. Windows only: there is no Linux path yet.

### XPG RAM (PawnIO, Linux i2c-dev)

- AMD `1022:790b` SMBus, bus 0, ENE `AUDA0-E6K5-0101` at 0x71 and 0x73, 8 LEDs each, R-B-G order. Official PawnIO 2.x
  plus the signed `SmbusPIIX4` module (source and license in `third_party/pawnio/`).
- Direct mode: `0x8020 = 1`, apply `0x80A0 = 1`, colors to `0x8100`. Flash save `0xAA` is never sent. The first frame is
  read back (register and 24 bytes); a mismatch faults the endpoint.
- Afterwards only changed LEDs are written; mode and apply repeat once a second. 15 frames per second on average
  (owner 2026-11-30). Each transfer busy-waits in the kernel (two modules: 2 x 24 % of a core on R58).
- One shared SMBus mutex per frame. Other RAM models are not qualified.
- Linux (owner-confirmed 2026-12-25): the same protocol over the kernel's `i2c-piix4` and `i2c-dev`, port 0 only
  (`src/backends/I2cDevBus.cpp`; Windows: `PawnIoBus.cpp`). `install.sh --ram` sets up access, separately because the
  SPD chips share the bus. A lock on the device file keeps our own scans and writes apart; other RGB programs do not
  take it. Modules not at 0x71/0x73 (OpenRGB finds unassigned ones at 0x77 and remaps them) stay dark; we never remap.

### AOC AGON3 rear light (WinUSB)

`winusb://05f6:ac37`, ENE "Light FX" controller on MI_00 (`AOC_AGON_LIGHTFX_PROTOCOL.md`). Opening takes the interface
exclusively (fails while G-Menu runs), enters software mode (five writes, 100 ms apart), then sends one color as a
10-byte frame to register 0xE9E0, at most 10 times a second. Closing leaves software mode. Not done (unlike G-Menu):
`Ec_Init` trim load, re-entering software mode before every frame. G-Menu itself uses DDC/CI for colors.

## Startup conflict dialog (portable editor)

Lists known lighting writers by executable name, PID, path and reason. **Terminate** / **Terminate all** first ask the
windows to close, then end the verified process after 1.2 s (PID and creation time checked again). LEDKeeper2 and
service-owned helpers must be stopped by hand; `SignalRgbService.exe` is stopped through SCM (query/stop rights only,
30 s). **Ignore** continues, **Cancel** exits. Nothing changes start types or autostart. The installed editor uses the
service's per-device detection instead (`WINDOWS_SERVICE.md`).
