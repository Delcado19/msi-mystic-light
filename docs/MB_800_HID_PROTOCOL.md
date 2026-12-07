# MSI 800-series mainboard LED protocol (USB `0DB0:0076`)

From MSI's decompiled `MSI_800sLed.cs` (LEDKeeper2 / `MysticLight_AllDevice.dll`), checked against captures and on the
owner's MPG B850 EDGE TI WIFI (MS-7E62). Driver: `msi.gen1` (`HARDWARE_MODULES.md`).

## Status

| Item | Status |
|---|---|
| 0x50 record layout, 0x51 per-LED report, arming via Advanced (9) | owner-confirmed on MS-7E62 |
| Zone indices of MS-7E62 | confirmed by MSI's catalog (`archive/ONLINE_DATA_CATALOG.md`) |
| IO shield (JPIPE1) per-LED | not tried (needs a GO); treated as one color |
| IO shield LED count (SignalRGB says 11) | not checked |
| Gen2 detection (0x90+port) on these headers | not investigated; LED discovery reports Unknown |
| maxLeds 120 vs manual 240 | not checked |

## Report 0x50 ("Gen1"), 290 bytes - zone configuration

`[0] 0x50`, `[1..288]` 18 records of 16 bytes, `[289]` Store (1 = write to board NVRAM, 0 = session). We always send 0.

| Record byte | Field |
|---|---|
| 0 | LightingMode: Off 0, Wave 1, Steady 2, Flame 3, Breathing 4, ColorRing 5, Lightning 6, Recreation 7, Meteor 8, Advanced 9, GodLike 10 |
| 1-12 | Color_1..Color_4 (RGB) |
| 13 | Option1: bits 0-1 ColorCount |
| 14 | Option2: bit 7 SelectAll, bit 6 Direction, bit 5 ColorSelection (0 rainbow, 1 user), bits 4-2 Brightness 0-5, bits 1-0 Speed 0-2 |
| 15 | Cycle_Num (default 30) |

Records (`Enum_LedArea`): JARGB1-3, JAF, JPIPE1-5, JRGB1-2, Onboard1-6, SelectAll. MS-7E62: JARGB_V2_1/2/3 = 0/1/2,
EZ Conn 3, IO COVER 4, JRGB1 9, SELECT ALL 11. There is no separate header before record 0 (an earlier capture reading
was off by 13 bytes). The 0xB5/0x35 toggle seen in captures is only the SelectAll bit.

## Report 0x51 ("Gen1_Adv"), 727 bytes - per-LED colors

`[0] 0x51, [1] 0x09, [2..3] area (big endian), [4..5] 0, [6] LED count, [7..] RGB per LED`.
Areas: JRGB1 512, JRGB2 513, JPIPE1-5 768-772, JARGB1-3 1024-1026, SelectAll 1536, OnBoard1-6 1792-1797, JAF 2048.

- A header shows 0x51 colors only after a 0x50 report set it to Advanced (9). Transient; resent every frame.
- SignalRGB's plugin for `0DB0` uses the same layout. MS-7E62 per that plugin: JARGB1-3 and EZ Conn up to 120 LEDs,
  JPIPE1 "IO Shield", JRGB1 one non-addressable LED; other MS-7E62 SKUs omit the IO shield.

## Gen2 (0x90+port detect, 0xB0+port 761 bytes)

Up to 6 strips x 180 LEDs per port. MSI's software, its SDK and SignalRGB never use Gen2 for `0DB0` (only for `1462`).
This does not prove the headers lack Gen2 detection.

## Notes

- MSI Center looks "softer" because it uses the firmware animation modes; there is no host-side smoothing. Our per-LED
  stream achieves the same granularity.
- OpenRGB findings fixed in the owner's local fork (not upstreamed): its 290-byte template had Store = 1 (an NVRAM write
  per frame), and the detection probe sent 761 bytes for the 727-byte report.
