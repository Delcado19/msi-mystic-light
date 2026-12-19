# ASUS Aura USB, motherboard controllers (USB `0B05:18F3/1939/19AF/1AA6/1BED`)

Module `asus.aura-usb`, five profiles `profiles/asus-aura-*.json`, behind the untested-hardware opt-in with two warnings.

## Status

| Item | Status |
|---|---|
| ARGB headers 1-3, live per-LED colors, 120 LEDs each | built, never run on hardware |
| Boards reporting 4 or more ARGB channels (Polymo panel: e.g. X870E Hero/Dark Hero, Z690 Extreme Glacial) | refused: the sources number the headers differently |
| ARGB Gen2 strips | may stay dark: a header reporting a Gen2 strip is refused, Gen2-off is not sent (see below) |
| Onboard LEDs, 12 V RGB, Polymo panel, built-in effects | not built; they should keep their effect unless the channel lookup fails (see "Effect channel"), not run on hardware |
| Separate ARGB controllers `1867/1872/18A3/18A5`, SMBus boards | not built |
| Colors after standby or next to Armoury Crate | not checked |
| Whether interface 2 has more than one HID collection on `18F3/1939/1AA6/1BED` (all would match) | not checked |
| A strip assigned to a header the board does not have, or too many LEDs on a type 5 header | output of the whole controller stops with an error |

## Sources (facts only, nothing executed, no vendor code or data in the repository)

- OpenRGB `c1274327`, `AsusAuraUSBController/`, GPL-2.0-or-later; configuration tables real boards reported in OpenRGB
  issues 1962 (ROG STRIX X570-F, firmware `AULA3-6K75-0207`) and 5172 (ROG STRIX X670E-E, `AULA3-AR32-0309`).
- SignalRGB 2.5.86, `Asus/Motherboard Controllers/Asus_Motherboard_Controller.js` and `..._X870E.js`.
- ASUS Armoury Crate 1.6.2.4, motherboard component `Aac3572MbHal_x64.exe` (AacMbHal 1.6.1.9), static analysis.

## Which board

All three sources select by these five product IDs and ask the controller what is connected; ASUS's component has no list
of board names. So one profile covers every ASUS board with that controller. A profile matches product ID, interface 2
(SignalRGB), for `19AF` also usage FF72/A1 (OpenRGB), and the ASUS baseboard manufacturer.

SignalRGB corrects the reported LED counts for about 20 boards or firmwares by name. These entries set onboard, 12 V and
ARGB counts together. They are not applied here, also not the ARGB part (for example TUF GAMING X570-PRO: 1; ROG MAXIMUS
Z790 APEX ENCORE: 3 in one plugin, 2 in the other); the driver sees no board name and follows the controller's answer.

## Reports

65-byte output and input reports, byte 0 `EC`, unused bytes 0. The controller has no read-only identification: the
configuration request itself is a write. It is sent only after the opt-in, when colors are first output.

| Report | Meaning | Sources |
|---|---|---|
| `EC B0` -> `EC 30 ...` | configuration | all |
| `EC 31 slot` -> `EC 31 slot ...` | owner of a slot: `[3]` `10` onboard, `20 + header` ARGB; `[4..5]` 0 = unused; `[22]` Gen2 sub-strip | ASUS |
| `EC 32 group` -> `EC 32 group ...` | `[4..5]` bit mask of the slots in a group | ASUS |
| `EC 35 ch 00 00 FF` | effect channel `ch` to live colors, not saved | all |
| `EC 40 (header + 80 on the last part) start count RGB...` | live colors, 20 LEDs per report | all |

Configuration reply: `[6]` number of ARGB channels; from `[7]` six bytes per header: present, type, LED count (high, low),
two unused here. The record layout is inferred from ASUS's compiled component and fits both published tables; no source
text states it. `[32]` is the number of slots, `[33]` the number of groups. Byte `[36 + header]` counts Gen2 sub-strips and
must be 0 for a plain strip (ASUS checks this in its newer code path only). ASUS drives types 0 and 5 as plain
strips, 2 as Gen2; the others are built-in LEDs. The driver writes only to present headers of type 0 or 5.

### Effect channel

OpenRGB puts the ARGB headers after the onboard channel, on `AULA3-AR32` firmware before it; SignalRGB always after it.
ASUS's component asks the controller at every start, for every firmware (compiled code read by us, first-hand source): the
first slot owned by `20 + header`, then the group whose mask contains that slot. The group number is the effect channel.
Unused slots are not part of `[32]`, empty groups before the first used one not part of `[33]`. With the two published configurations this would give both numberings
OpenRGB uses; real answers to `EC 31`/`EC 32` are not published, so that is an inference.

The driver does the same and switches only the channel of a header that gets colors. It uses the rules of ASUS's newer code
path (`EC 83` version `16` or higher) for every firmware; the older path does not skip unused slots or empty groups and does
not check `[22]`. ASUS sends to channel 0 when a header is not found; this driver does not. If the lookup gives no answer or does
not contain the header, it switches all channels 0..number of headers, as SignalRGB does on all five IDs. Then onboard LEDs,
12 V headers and unused ARGB headers also leave their effect and may go dark until the next restart or effect.

## Never sent

`EC 52 53 00 01` (Gen2 off; OpenRGB and SignalRGB send it, not found in ASUS's component, persistence unknown;
firmware that stays in Gen2 mode may ignore the live colors),
`EC 3F 55` (commit), `EC 35`/`36` with the shutdown flag, firmware requests `EC 82`/`83`.
