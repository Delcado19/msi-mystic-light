# ASRock Polychrome USB (USB `26CE:01A2`)

Module `asrock.polychrome-usb`, profile `profiles/asrock-polychrome-01a2.json`, behind the untested-hardware opt-in with
two warnings.

## Status

| Item | Status |
|---|---|
| Live colors on 12 V headers, ARGB headers and onboard zones | built, never run on hardware |
| Live frames are not saved by the controller | inferred, not proven (see "Saving") |
| Older ASRock boards (SMBus, e.g. B450, X570, Z390), Deskmini strip `26CE:01A6` | not built |
| Built-in effects, color-order swap, LED count changes | not built |
| Colors after standby or next to ASRock's software | not checked |

## Sources (facts only, nothing executed, no vendor code or data in the repository)

- ASRock PolychromeRGB 2.0.223, main program, class `TAsrUSBLedCtrl`: static analysis, first-hand.
- OpenRGB `c1274327`, `ASRockPolychromeUSBController/`, GPL-2.0-or-later.
- SignalRGB 2.5.84, `AsRock/Asrock_Motherboard_Controller.js`.

All three select by the USB ID and ask the controller for its zones, so one profile covers every ASRock board with it.

## Reports

65-byte output reports, byte 0 the unused report ID, unused bytes 0. Input replies have no report ID in our transport.

| Report | Meaning |
|---|---|
| `14 00 02` -> `[4..11]` | LED count of zones 0-7 |
| `14 00 01` -> `[4]` | bit mask of the zones the board has |
| `10 00 FF E3 00 00 lo hi` + 18 colors from byte 9 | start of a frame; `lo hi` = sum of all eight counts |
| `10 00 FF E4` + 19 colors from byte 5 | continuation |

Zones: 0/1 12 V headers, 2/3 ARGB headers, 4 chipset, 5 I/O cover, 6 PCB, 7 audio or third ARGB header.

A frame carries the active zones back to back; inactive zones take no place but count in the sum. **Every frame covers the
whole board: zones without assigned parts go dark.** ASRock's software waits 50 ms after each frame (at most 20 per second)
and does not read a reply; the driver does the same. The two questions are asked once, before the first frame.

## Differences between the sources

| Point | ASRock (used) | OpenRGB | SignalRGB |
|---|---|---|---|
| Color order | red, green, blue | green, red, blue, or red first with swap on | red, green, blue by default |
| Bytes 7-8 of `E3` | total LED count | `FF 00` | fixed `2F 01` (a comment names the total count) |
| Byte 64 | 0 | `65` | 0 (a comment calls it arbitrary) |
| Active zone with a reported count of 30 | used | treated as missing | treated as missing |
| USB interface | not checked | not checked | 0 only; the profile does not check it, so several HID collections would all match |

Red first is inferred from ASRock's Razer Chroma path, which takes the low byte of the received color as red. A per-zone
swap bit in the controller (`14 00 03` reads it, `15 00 03` writes it) exchanges red and green. The driver leaves it as the
user or ASRock's software set it. Red and green exchanged on a header is therefore corrected in ASRock's software.

## Saving

`12` saves to the controller and is never sent. Why live frames are very likely not saved by themselves (inference):

- ASRock streams its software-rendered effect this way, frame after frame, without `12`.
- Its program sends `12` at only four other places. The one before standby runs only on the board named `B550M-P`, which
  would be pointless if frames were saved anyway.

OpenRGB's remark "saves with each update" belongs to the built-in modes, which the driver does not use.
