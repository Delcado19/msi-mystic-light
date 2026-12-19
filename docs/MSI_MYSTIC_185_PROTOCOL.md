# MSI Mystic Light, 185-byte family (USB `1462:7Cxx`-`7Exx`)

Older MSI boards (about B460/B550 to B760/Z790). Module `msi.mystic185`, 69 profiles `profiles/mystic185-*.json`, behind
the untested-hardware opt-in with two warnings. Newer boards on `0DB0:0076` use `MB_800_HID_PROTOCOL.md`.

## Status

| Item | Status |
|---|---|
| ARGB headers 1 and 2, live per-LED colors, 120 LEDs each | built, never run on hardware |
| Third ARGB header (MS-7D31, 7D32, 7D69, 7D74, 7D91, 7E07, 7E09) | left out: the sources address it differently |
| ARGB Gen2 strips on JARGB_V2 boards | may stay dark: the Gen2-off command is not sent (see below) |
| Onboard LEDs, 12 V RGB, pipe and Corsair headers, built-in effects | not built |
| Colors after standby or after MSI Center wrote in between | not checked |

## Risk

OpenRGB states that this controller "had a bricking risk in the past" and that the issue is fixed. The exact cause is not
documented there. What we do about it: only known product IDs, a read-only check before the first write, only the two
reports below, never the save flag, no probe writes. This lowers the risk; it does not prove that there is none.

## Sources (facts only, nothing executed, no vendor code or data in the repository)

- OpenRGB `c1274327`, `MSIMotherboardController/` (`MSIMotherboard185Controller`, `...Detect.cpp`), GPL-2.0-or-later.
- SignalRGB 2.5.86, `Msi/185 Byte Motherboard Controller/MSI_185Byte_Controller.js`.
- MSI Center's Mystic Light: `LEDKeeper2.exe`, class `MSI_7B10Led` (`Init`, `CheckSupportMethod`, `Get_CurrentLedSetting`,
  `Set_SwitchToPerLEDMode`, `Set_AllBoard`, `Set_PerLed_720byte`), and its board catalog (`archive/ONLINE_DATA_CATALOG.md`).

## Which board

The USB product ID is the board's MS number (`1462:7D91` = MS-7D91). All three sources select by it, so a profile matches
vendor and product ID, usage 1/0 (OpenRGB) and the MSI baseboard manufacturer, not a model name. One profile covers every
board with that MS number; MSI's catalog lists the same ARGB header count for all of them. Names in the profiles are
OpenRGB's labels (MS-7D31 completed from MSI's catalog), not checked against SMBIOS.

Taken in: product IDs with per-LED output in OpenRGB and SignalRGB and the same ARGB header count in both and in MSI's
catalog. Left out, with the reason per board: `hardware-inventory/shared-boards.csv`.

## Read-only check

GET feature `0x52` with a 200-byte buffer must return 185 (or 186, OpenRGB's window) bytes starting with `0x52`. The
162- and 112-byte families answer shorter. Otherwise nothing is written and the output fails visibly.

## Report 0x52, 185 bytes - settings

`[0] 0x52`, records of 10 bytes (ARGB headers 11): effect, color 1, speed/brightness, color 2, flags, 0, (LED count).
Start bytes: JRGB1 1, JPIPE1 11, JPIPE2 21, JRAINBOW1 31, JRAINBOW2 42, Corsair 53, onboard 74-173, JRGB2 174. `[184]`
save flag: 1 writes flash; we always send 0.

Sent once per header, in MSI's order: read the report, subtract 4 from `[62]` (the firmware reads back one Corsair device
too many), apply MSI's limits (`[41]`/`[52]` above 200 become 100; Corsair total at most 240), then for the header: effect
`0x25`, speed/brightness `0x29`, flag bit 7, LED count 120; board flags `[78]` bit 7 and `[82]` bits 0, 4, 5 set, bits
1-3 cleared. All other bytes stay as read. The board flags make JRGB and the pipe LEDs follow the onboard zone until the
next change or restart. MSI additionally sets `[83]` bit 2 on MS-7D67 (a pipe zone); we do not.

LED count: MSI requests 240 for JRAINBOW2, but its own limit then turns that into 100; OpenRGB sends 240; SignalRGB allows
120. 120 is inside all three.

## Report 0x53, 725 bytes - colors

`[0] 0x53, [1] 0x25, [2] 0x04, [3] header 0 or 1, [4] 0, [5..] RGB per LED`, rest zero. Identical in all three sources.
Third header: OpenRGB and one SignalRGB path use area `0x05`/0, SignalRGB's newer path `0x04`/2, MSI's interface has none.

Timing (MSI): 100 ms after 0x52, 13 ms after each 0x53. With two headers that is at most about 38 frames per second.

## Never sent

`0x01 0x84` (Gen2 on/off; MSI and SignalRGB send it, OpenRGB does not; whether it persists is unknown), `0x01 0xBB` (LED
master switch), `0x01 0xD0` (reset), `0x01 0xB0` (firmware version; needed for MS-7C56, therefore left out), the empty
`0x53` probe, and any 0x52 with the save flag.
