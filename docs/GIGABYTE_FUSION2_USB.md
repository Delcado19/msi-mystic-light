# Gigabyte RGB Fusion 2 USB

Module `gigabyte.fusion2-usb` built and merged (2026-12-04), shipped behind the untested-hardware opt-in.

| Item | Status |
|---|---|
| 459 board/controller pairs (`profiles/gigabyte-*.json`), ARGB direct, 120 LEDs per channel | built, never run on hardware |
| Boards with two controllers (10): headers on controller number 0, number 1 refused with a message | built 2026-12-19, never run on hardware |
| Third ARGB header (131 IT5711 boards) and fourth (6 of them), commands 62/63 | built 2026-12-19, never run on hardware |
| Color order follows OpenRGB `SetStripColors` (its lookup labels BRG/GBR are swapped) | tested in software only |
| Interface number; whether firmware capacity covers 120 LEDs; analog brightness | unknown |
| Native modes, onboard/12 V zones, Gen2 count discovery, persistence | excluded (owner) |

## Sources and scope

Read-only local sources, without executing plugins or opening devices:

- OpenRGB `Controllers/GigabyteRGBFusion2USBController/`, owner-pinned
  revision `c1274327` (2026-11-28). Revision supplied by the owner; Git was
  not run in that checkout. All seven files were inspected, including the
  complete device/layout table. Below, O denotes this directory.
- SignalRGB 2.5.86 `Plugins/GigaByte/Gigabyte_Motherboard_Controller.js`
  (S) and `Gigabyte_Motherboard_Controller_0x5711.js` (S11), read completely.
  Facts only: no code, comments, structure or assets are reused.
- Repository policy, module interface, HID interface, discovery implementation,
  Lenovo/ASRock/HP/MSI modules, tests and profiles.

OpenRGB controller logic is GPL-2.0-or-later (jackun, megadjc); its device
table is GPL-2.0-only (chrism, megadjc). The 16 profiles in the
two tables below are written by hand from the cited facts; the other 443 (names, product IDs,
zones, labels) are generated from that device table (`THIRD_PARTY_NOTICES.md`). SignalRGB has no established redistribution license.

## Identity and topology

O/GigabyteRGBFusion2USBControllerDetect.cpp:23-52 registers `048D:8297`,
`048D:8950`, `048D:5702`, `048D:5711`, `0414:A100`, usage page `FF89`,
usage `CC`. Its unused interface constant is 0; the PU registrations do
not restrict interface. S:37-39 accepts interfaces -1/0/1, usage CC;
S11:35-37 requires interface 1, usage CC. Interface qualification is Unknown;
do not infer an interface selector from the unused OpenRGB constant.

O/GigabyteFusion2USB_Devices.h:25-76 defines zone indexes 0..10:

| Kind | Effect zone | Direct command | Disable-effect mask | Calibration slot |
| --- | --- | --- | --- | --- |
| D_LED1 | 5 (8950 uses 2) | 58 | 01 | 0 |
| D_LED2 | 6 (8950 uses 3) | 59 | 02 | 1 |
| D_LED3, IT5711 | 7 | 62 | 08 | 2 |
| D_LED4, IT5711 | 8 | 63 | 10 | 3 |
| Onboard1, IT5711 | 9 | 64 | 20 | 4 |
| Onboard2, IT5711 | 10 | 65 | 40 | 5 |

Other onboard/12V zones use effect commands 20..27; IT5711 additionally
90..92. Capacity is not an attached LED count. OpenRGB defines 1024 for
the older D_LED zones and 256 for ARGB_V2 zones; S:52-53 and S11:45-46
limit external channels to 120 LEDs (240/360 total). These are different
application limits; physical limits above the smaller bound are unqualified.

Selected initial profiles (ARGB only; no generic fallback):

| PID | Exact boardModel | Source layout | Exposed zones | Source capacity |
| --- | --- | --- | --- | --- |
| 8297 | X570 GAMING X | O/Devices.cpp:1073-1103 | D_LED1, D_LED2 (5,6) | 1024 each |
| 5702 | H610M D3H DDR4 | O/Devices.cpp:1587-1615 | ARGB_V2_1, ARGB_V2_2 (5,6) | 256 each |
| 5711 | B860I AORUS PRO ICE | O/Devices.cpp:5504-5529 | ARGB_V2_1, ARGB_V2_2 (5,6) | 256 each |
| 8950 | H810M H | O/Devices.cpp:840-876 | ARGB_V2_1, ARGB_V2_2 (2,3) | 256 each |

These four exact boards have no board-specific entry in S/S11. Shared
transport facts are compared below.

Boards stated by both sources with the exact model and the same ARGB commands
(2026-12-19). Both compare the baseboard product name from WMI (O/Controller.cpp:81,
`dmiinfo/dmiinfo.cpp:29`; S and S11 `SetMotherboardName`), the same string our
discovery reads. OpenRGB gives the PID only in its layout comments; a wrong PID
means the board is never matched. Line = O/Devices.cpp:

| PID | Exact boardModel | Line | Exposed zones |
| --- | --- | --- | --- |
| 5702 | B550 AORUS ELITE | 5086 | 5, 6 |
| 5702 | B550 AORUS PRO | 5126 | 5, 6 |
| 5702 | B550M AORUS PRO | 4834 | 5, 6 |
| 5702 | B550I AORUS PRO AX | 4398 | 5 (one header in both) |
| 5702 | B760M AORUS ELITE AX | 4087 | 5, 6 |
| 5702 | Z690 AORUS MASTER | 5384 | 5, 6 |
| 8297 | X570 AORUS ELITE | 1323 | 5, 6 |
| 8297 | X570 AORUS ELITE WIFI | 1331 | 5, 6 |
| 8297 | X570 AORUS PRO WIFI | 1347 | 5, 6 |
| 8297 | X570 AORUS ULTRA | 1355 | 5, 6 |
| 5711 | X870E AORUS PRO ICE | 6721 | 5, 6, 7 |
| 5711 | Z890 GAMING X WIFI7 | 7052 | 5, 6, 7 |

### Boards from Gigabyte's own software (first-hand source, owner decision 2026-12-19)

Gigabyte Control Center 26.11.19.01 (`rgbcfg.xml` and `RgbMotherboard.dll`, static analysis) decides where OpenRGB or
SignalRGB differ.
Its board table has no names, only a chipset number and an LED ID. OpenRGB's `layout_id` is the same LED ID next to the
board name; with the chipset from the name it leads to Gigabyte's layout and its ARGB headers. 443 profiles were added
this way; the profiles are the board list. Gigabyte's code also uses the four product IDs, FF89/CC and commands 58/59.

Conditions per board name and product ID: every OpenRGB entry has the same number of ARGB headers as every layout
Gigabyte could load (normal, Windows 11 Dynamic Lighting, overrides by board name), header numbers agree where Gigabyte
states them, and all entries agree with each other. B840M H and B650E AORUS STEALTH ICE have
two headers by Gigabyte's table, three in OpenRGB; two are built. X570 AORUS
MASTER and X570 AORUS XTREME show two headers there, but both share command 58; command 59 is the IO cover. One channel
is built.
Decisive check of all 459 profiles (2026-12-19): Gigabyte's zone map (`divsmap.xml` inside `RgbMotherboard.dll`, keyed by
chipset number, LED ID bits 20..23 and bits 27 up) names zone, controller number and, for most boards, LED type 4 (strip header). Every
built header is there on controller 0 with the built zone; no header there is missing in a profile.
39 of the 461 entries carry no LED type; there only the zone numbers match. Limits: the pair name/LED ID comes from
OpenRGB alone, and OpenRGB may have taken its layouts from Gigabyte's table, so the two may not be independent.

Headers 3 and 4 (2026-12-19): built on the 131 IT5711 boards where OpenRGB and every layout Gigabyte could load have
the same header numbers. Gigabyte's `MCU_8297` uses the same commands 62/63, direct-mode bits 08/10 and CC61
calibration at offsets 4 and 8 as OpenRGB (offsets inferred from the default alignment of its `CMD0x61_TABLE`, no
packing in the DLL metadata). SignalRGB uses 62 and mask 0B for three headers (S11:76-112,297). Both tables call them ARGB_V2_3 and ARGB_V2_4.

Two controllers with the same USB IDs: Z790 AORUS MASTER, MASTER X, XTREME and XTREME X, Z690 AORUS XTREME and its
WATERFORCE version, Z590 AORUS XTREME WATERFORCE, X670E AORUS XTREME, X870E AORUS XTREME X3D AI TOP, Z890 AORUS XTREME
AI TOP. OpenRGB lists all ARGB headers on device_num 0. Gigabyte's zone map states controller 0 for every header of these
ten boards, and its `Collection_8297` numbers the controllers by the same CC60 byte. Discovery shows both as "#1" and "#2" and does not ask them, because
that would be a write; the driver reads the number at first output and refuses number 1 before any switch. Header labels
of these ten follow Gigabyte where it names them.

Left out:

- same name and controller with different headers: A620M DS3H/H/S2H/GAMING X (AX), B650M DS3H/K/GAMING X AX (5702 only);
- B650M D2HP: one or two headers in Gigabyte's table, depending on the chipset number, which we do not read;
- LED ID not in Gigabyte's table for that chipset: among others most Z390, Z490 and TRX40 boards, with them the
  two-controller boards TRX40 AORUS XTREME, Z490 AORUS XTREME and its WATERFORCE version.

B760I AORUS PRO (DDR4) has one header in OpenRGB and Gigabyte's table, two in SignalRGB; one is built.
Named in SignalRGB but spelled differently in OpenRGB, left out: X570S I AORUS PRO AX, Z390 AORUS PRO-CF, Z390 AORUS MASTER-CF.

Profiles must require a manufacturer
and exact board model. The manufacturer selector is
`Gigabyte Technology Co., Ltd.` (owner decision, source-checked):
`Controllers/GigabyteSuperIORGBController/GigabyteSuperIORGBControllerDetect.cpp:35-39`
compares `DMIInfo::getManufacturer()` with this literal, and
`Controllers/GigabyteRGBFusion2SMBusController/GigabyteRGBFusion2SMBusControllerDetect.cpp:26,122`
uses the same literal in its DMI comparison. The legacy
`GigabyteRGBFusionControllerDetect.cpp:22` defines the same string, but uses
it for logging; its actual gate is PCI subsystem vendor, not DMI.
`dmiinfo/dmiinfo.cpp:32-33,85-86,125-128` proves that getManufacturer returns
Win32_BaseBoard.Manufacturer on Windows and board_vendor on Linux, rather
than system or USB manufacturer. These five additional source files were
read completely. No live DMI query was performed.
Discovery reads OS board identity without HID I/O
(repository `src/discovery/HardwareDiscovery.cpp`). Profiles pin FF89/CC,
omit interfaceNumber, and retain every matching endpoint as a candidate;
the existing explicit endpoint selection resolves multiple matches.

## Approved implementation boundary

Owner continuation decision: only the boards with a profile, ARGB headers only,
software/direct output, **120 LEDs per channel** (the smaller source bound;
this limit does not constitute hardware qualification). No native modes,
onboard/12 V output, count configuration, effect-record resets, beat,
LampArray, persistence or calibration changes. Never send CC34, CC31,
CC47 (either value), CC5E or CC33. No commit/apply or destructor writes.

On each channel's first explicit pushColors, request CC60 + feature GET;
IT5711 also requests CC61 + feature GET. Require complete 64-byte responses
with report ID CC and primary controller device_num 0 (the selected layouts).
Decode only the selected header's calibration, headers 1 and 2 from CC60,
headers 3 and 4 from CC61; unused calibration slots may legitimately be zero
and are not used. Short responses,
wrong report IDs, and zero/invalid selected calibration fail closed.

Then add only that header's bit to the session's CC32 mask. Keep previously
requested peer bits across failed writes, while invalidating all calibration,
applied-mask and color caches. Retrying reloads calibration, rearms and resends
the entire requested channel. A changed CC32 starts a device-wide 50 ms
settling deadline: return true with framePending() and send colors only on a
later push after the deadline. The existing OutputSession retains the latest
frame and retries even if no replacement arrives. No sleep/busy wait in the
driver. Unchanged successful frames require no I/O; no periodic refresh.

Without CC34 the driver leaves firmware-configured strip capacity untouched.
Whether a particular board's existing configuration covers all 120 LEDs is
Unknown; this implementation must not promise otherwise. Unknown firmware
state left by other software (including beat/LampArray/persistence) is not
changed by this narrow driver.

Boards outside the profiles are not driven. Same model strings can have different layouts, device_num
or USB generations (e.g. A620M DS3H and B650M DS3H). Multi-controller boards
are qualified by CC60 device_num at first output; never select the first endpoint blindly.
IT5711 onboard LED10/11 counts depend on firmware ID/revision and layout ID
(O/RGBController.cpp:29-182). They are not determined by PID alone.
0414:A100 is named GC-USB, one D_LED zone/index 0, 1024 capacity
(O/Devices.cpp:811-838); it is not a documented motherboard identity.
No A100 motherboard profile is justified. Hybrid IT8950/Super-I/O boards
(O/Devices.cpp:901-1000) do not expose their Super-I/O zones over this USB path.

## Reports, initialization and reads

All controller writes are 64-byte HID **feature** reports including report
ID CC at byte 0 (O/Controller.cpp:807-830). No checksum or interrupt output
transport is used. CC60 request followed by a 64-byte GET(CC) returns:
product byte 1, device_num 2, strip detection 3, firmware LE32 at 4,
capacity nibbles 8..10, capability flags 11, description 12..39,
spare calibration 40..43, DLED1 calibration 44..47, DLED2 48..51,
mainboard calibration 52..55, chip ID 56..59, spare 60..63
(O/Controller.h:321-337; Controller.cpp:107-197).
IT5711 additionally requests CC61 and GET(CC): calibration slots 2..5
at offsets 4,8,12,16 (O/Controller.h:342-350). Missing/short/invalid
calibration must fail closed; an OFF value (zero) is not an RGB permutation.

OpenRGB constructor: CC60/read (and IT5711 CC61/read); disable LampArray
via CC48=0 only if capability bit 1; reset effect records 20..27 (also
90..92 for 5711); fast apply CC28 FF [07 for 5711, else 00]; CC31=0
disables beat (O/Controller.cpp:81-103,835-851). Setup subsequently sets
counts and disables built-in strip effects (O/RGBController.cpp:1392-1394).
Our create/load/discover do none of this. The approved narrow initialization
above replaces, rather than ports, OpenRGB's global reset/configuration sequence.

Counts: CC34 bytes 2,3,4 pack two capacity enums each, low nibble first:
0 <=32, 1 <=64, 2 <=256, 3 <=512, 4 <=1024
(O/Controller.cpp:35-77,420-468). This is configured capacity, not discovery.
Read-backed Gen2 scan uses CC3C/3E, CC3D/3F, CC38/3A, CC39/3B per
slot with a 700 ms wait; response byte 1 has up to 15 segments followed
by LE16 counts (O/Controller.cpp:892-981). It also changes count configuration
and persistence. Gen2 discovery is excluded; discoverLeds stays Unknown
with no reads or writes.

## Colors and native effects

Direct reports: CC, header command, LE16 **byte** offset at 2..3,
byte count at 4, up to 19 RGB triplets at 5..61, remaining bytes zero.
Offsets increment by 57. No commit is needed for strip colors in the
zone-update path (O/Controller.h:173-224; Controller.cpp:627-713;
O/RGBController.cpp:1613-1635). Partial failure requires resending the full
channel, not resuming at an unconfirmed chunk.

Calibration LE32 stores B index in low byte, G index next, R index next,
reserved byte zero. Valid orders: BGR=00020100, BRG=00020001,
GRB=00010002, GBR=00010200, RGB=00000102, RBG=00000201 (hex).
The index is the payload position of that component (SetStripColors writes
`buffer[offset + bo_r] = red`). The labels BRG and GBR above are OpenRGB's lookup
labels; DecodeCalibrationBuffer and SetStripColors treat these two the other way
round. This module follows SetStripColors; not tested on hardware.
Never rewrite calibration for streaming. Preserve the hardware values and
permute the direct payload only (O/Controller.cpp:24-32,199-228,627-713).

Native effect record (O/Controller.h:240-311): byte 1 is 20+zone for
zones 0..7, 90+(zone-8) for 8..10; LE32 zone mask at 2, reserved zone1
at 6, byte 10 reserved, effect at 11, max/min brightness 12/13,
color0/color1 LE32 at 14/18, four LE16 periods at 22/24/26/28,
four effect parameters 30..33, remaining zero. Color0 uses RGBToBGRColor,
independent of the direct-payload permutation. Apply CC28 carries the
changed-zone LE32 mask at 2. A100 uses all-zone effect selection.

OpenRGB effects: static=1, pulse=2, blinking=3, cycle=4, wave=6,
random=8, wave1..4=9..12, double-flash=15 (encoded as type3, param1=1,
param2=2). Timings are in O/Controller.cpp:716-793. Speed raw 0 fastest,
9 slowest; breathing brightness capped at 100 in O/RGBController.cpp:444.
Wave modes require an entire-device sequence and cannot be advertised as
independent channel modes (O/RGBController.cpp:1411-1435). Beat is disabled,
not an exposed mode. Native modes are research only and are not implemented.

CC32 is a device-wide disable-effect mask; preserve peer-channel bits when
changing one channel. OpenRGB waits **50 ms after a changed CC32**, not
after every strip packet (O/Controller.cpp:474-535). No busy wait or periodic
refresh is documented. Unchanged payloads and native states require no I/O.

## Persistence: separate from live updates

Every explicit persistence/calibration command in the controller:

- CC5E 00: `SaveLightingStateToFlash` (O/Controller.cpp:551-554).
- CC47 01: enable lighting persistence; CC47 00 disables it
  (O/Controller.cpp:543-546). Guarded by CC60 capability bit 0.
- CC33: full calibration write. `SetCalibration` then resets, waits 20 ms,
  calls CC5E and waits another 20 ms (O/Controller.cpp:307-418).
- `DeviceSaveMode` enables persistence, waits 20 ms, saves CC5E
  (O/RGBController.cpp:1737-1742). Destructor invokes this only for the
  opted-in persist-on-exit option and a manually savable mode
  (O/RGBController.cpp:609-626,971-972).
- CC34 changes capacity configuration; the source does not establish its
  independent nonvolatile lifetime. It is not explicitly a flash-save command.

Live direct/effect paths do not call CC5E or SetCalibration. Thus the source
separates live updates from explicit flash saves. Firmware-internal behavior
and flash endurance remain Unknown, not hardware-verified. No save API,
calibration override or destructor save is ported. Neither value of CC47,
nor CC5E, CC33 or CC34, is emitted by the approved implementation.

## Differences and unresolved questions

| Topic | OpenRGB evidence | SignalRGB evidence | Decision / Unknown |
| --- | --- | --- | --- |
| IDs | Detect.cpp:48-52, five pairs | S:4-5 two PIDs; S11:4-5 5711 | No motherboard plugin entry for 8950/A100 in these files |
| Interface | PU detection, no restriction | S:37-39 -1/0/1; S11:35-37 only 1 | No invented interface selector |
| Calibration | Controller.cpp:151-197,627-713 reads device order | S:26-28,554-561; S11:26-28,258-265 user-selected BGR/RGB/GRB defaults | Read actual direct calibration; do not assume defaults |
| LED limit | Devices.cpp:21-155 1024/256 | S:52-53; S11:45-46 120 each | Larger physical configurations unqualified |
| IT5711 topology | Devices.cpp:6641-6654,6713-6725 LED_C + LED10/11 | S11:101-116 91/24/92 for X870E AORUS PRO ICE | Onboard counts firmware dependent; profile has ARGB headers only |
| Z890 GAMING X WIFI7 | Devices.cpp:7010-7054 game-on 20, chipset22, LED_C24, IO91 | S11:118-132 similar whole-zone selectors | Independent LED10 per-LED count unresolved; profile has ARGB headers only |
| B550M AORUS PRO | Devices.cpp:4810-4855 LED_CPU zone2 | S:160-172 exposes PCIe23, omits CPU22 | Onboard zones conflict; profile has ARGB headers only |
| B760I AORUS PRO | Devices.cpp:4289-4341 single shared D_LED | S:189-218 exposes two independent ARGB commands | Topology conflict, no profile |
| Z790 AORUS MASTER | Devices.cpp:3423-3430,5183-5200 device0 headers, device1 IO | S:655-716 description IT5702-Z790MA selects 12 LEDs at58 | Headers on device_num 0 only; S treats the Z790MA controller as IO panel only, without headers; inferred: that is device_num 1, which the driver refuses |
| Brightness | RGBController.cpp:421-438 max255; pulse max100 | S:673, S11:422 fixed5A | Effective analog brightness range Unknown; no analog output in initial scope |
| Commit | Controller.cpp:798-805 changed-zone mask | S:685-690 FF; S11:433-435 FF07 after every zone | Native modes excluded; direct needs no commit |
| Initialization | Controller.cpp:81-103 reset/beat/LampArray | S:347-380 no reset; S11:192-208 resets 20..27,90..92 | Only calibration reads and channel-specific CC32; other initialization excluded by owner |
| Persistence | Explicit CC47/5E/33 paths above | Neither complete motherboard plugin emits these saves | No SignalRGB evidence of implicit save during normal frames; firmware internals Unknown |

No hardware support claim, physical test, firmware capture, network request,
vendor-software execution or device command was performed for this research.
