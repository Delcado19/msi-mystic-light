# OpenRGB/SignalRGB motherboard controllers - port status

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Started 2026-10-29 from the 22 OpenRGB controllers with `DEVICE_TYPE_MOTHERBOARD` (master `aac7e551`). Policy:
`../HARDWARE_SUPPORT_STRATEGY.md`. OpenRGB is GPL-2.0-or-later like this project; SignalRGB plugins are used as facts only
(no license found).

## Status per controller

| Controller | Transport | Status |
|---|---|---|
| MSIMotherboard 761 path (`0DB0:0076`) | HID 0x50/0x51 | `msi.gen1`: MS-7E62 owner-confirmed, 75 more boards opt-in from the SignalRGB board table |
| MSIMotherboard 112/162/185 | HID, family picked by a 0x52 read-back probe | not ported (needs a PID-to-family table); 162-byte PIDs in CONTINUE as candidates |
| HPOmen30L | HID | ported, not tested (`../HP_OMEN_MIGRATION.md`) |
| GigabyteRGBFusion2USB | HID | ported, not tested (`../GIGABYTE_FUSION2_USB.md`) |
| AsusAuraUSB (mainboard) | HID | researched (`ASUS_AURA_USB.md`), not ported |
| ASRockPolychromeUSB | HID out/in | native modes ported, profile not shipped (no live path) |
| LenovoMotherboard | HID | ported 2026-10-29, removed 2026-12-02 (zones not addressable, OpenRGB #2999) |
| JGINYUEInternalUSB / V2 | HID | not inspected |
| MSIRGBController | custom | not inspected |
| ENE SMBus (RAM) | SMBus | our PawnIO path; registers confirmed by both sources |
| Gigabyte Fusion legacy / Fusion2 SMBus, EVGA, ASRock SMBus | SMBus | not started (needs new qualified PawnIO scope) |
| Gigabyte Super I/O | port I/O | out of scope |
| Framework Desktop | Linux EC sysfs | out of scope |

## Facts worth keeping

- MS-7E62: our decompile, OpenRGB's fallback branch and SignalRGB's `MysticLight761` class agree on 0x50 (290 bytes) +
  0x51 (727 bytes). "185 byte"/"761" names are stale labels; OpenRGB and SignalRGB both probe 0x51 with 761 bytes.
- ENE RAM: `0x8020` direct, `0x80A0` apply 1, `0x8100` colors (V2, `AUDA0-E6K5-0101`), R-B-G, save value `0xAA` only from
  an explicit save. Both references detect by scanning 16 SMBus addresses and **remapping** sticks found at 0x77; we never
  port that. Every new RAM address needs its own qualification.
- ASRock Polychrome: per-LED stream `0xE3` (54 bytes at offset 9) then `0xE4` (57 bytes at offset 5) agrees in both
  sources; SignalRGB also writes all 8 zones at once with `0xE2`. Config read-back offset is 4 in OpenRGB, 5 in SignalRGB:
  unresolved, do not port `ReadConfigTables` without hardware. The hardware may save on every update. OpenRGB writes
  RGSwap during construction (would break our "creating a driver sends nothing" rule).
- `IHidDevice` read access exists since API 3 (`getFeatureReport`, `readInputReport` with a 1 s timeout).

## Open

| Item | Status |
|---|---|
| SMBus/Super I/O tier (new PawnIO modules such as Intel I801) | approved 2026-10-29, not started |
| ASUS SMBus motherboard plugin vs OpenRGB I2C detectors | not compared |
| JGINYUE, MSIRGBController | not read |
