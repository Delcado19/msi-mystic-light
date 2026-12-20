# AJAZZ AK35I V4 — native RGB integration specification

Research date: 2026-11-25. Target: Lighting Studio on Windows 11, native USB HID. Implementation handoff for Claude Code. This is a research specification, not a declaration of shipping hardware support.

## Status

| Item | Status |
|---|---|
| Live per-key RGB over the cable (04 20 transaction), opt-in in File > Settings | owner-confirmed (2026-11-26) |
| Busy ACKs (status 00/FF up to ~2 s) skipped instead of faulting | built; re-read remedy not yet tested by the owner |
| Live colors over 2.4 GHz | not possible with firmware V1.09 (static, 2026-12-06): opcode `0b` gives only bar graphs in fixed schemes |
| Live colors over Bluetooth | not analysed (BLE path) |
| Native effects, persistent per-key table, readback | not built |
| Telling V4 apart from AK820 / V3 MAX on the shared PID | not possible from START |
| Firmware flash or trial commands | never |

## 1. Scope and evidence

Primary goal: expose the 105 independently addressable keyboard LEDs to Lighting Studio's existing software-rendered canvas/effect pipeline, using the manufacturer's real-time RGB transaction (04 20). Secondary goal: native firmware effects, persistent per-key colors, optional readback. TFT, key remapping, macros, firmware update and wireless configuration are separate research, not required for RGB MVP.

Evidence labels: VERIFIED = actual AK35I V4 response or source configuration directly inspected; CAPTURED = observed vendor-driver packet exchange on this device, not a new implementation hardware test; INFERRED = interpretation requiring validation; REFERENCE = another model, never sufficient for V4 support; PROPOSED = implementation decision. A successful START handshake proves protocol family access, not full compatibility. Do not silently promote inferred fields or another model's capability to verified.

This is the proprietary (non-QMK) ISO keyboard, sold as AK35I V4 / AK35I V4 Tri-Mode. Vendor installer mislabels it AK45I V4; do not infer hardware identity from installer name. Owner tested wired USB and 2.4 GHz typing after update. Vendor firmware changed USB bcdDevice 0102 to 0109; the owner recovered the wireless pairing after update. No further flash is necessary or authorized. RGB capture fixtures were acquired before the firmware update unless independently proven otherwise; repeat RGB validation on 0109. OpenKey USB handshake was obtained after update. (Status 2026-11-25; wired output was hardware-tested on 2026-11-26, see Phase B below.)

Implementation status (2026-11-26): Phase A done offline. Encoder and ACK check
(`src/protocol/AjazzAk35iV4Protocol.*`, test `ajazz_ak35i_v4_protocol`), scripted fake HID, driver branch in
`lighting.peripherals` (API 3), profile `profiles/experimental/ajazz-ak35i-v4.json`, 105-key component,
dry-run review gate. Model selection (D1): File > Settings "AJAZZ AK35I V4 keyboard (experimental, I own
this exact model)", default off, takes effect after a restart; the editor loads the experimental profile
only then. The service always loads it (it runs as LocalSystem and cannot read the editor setting) and
drives only channels a project assigns (test `experimentalProfileInactiveByDefault`).

Phase B hardware test 2026-11-26 (owner present, wired USB, firmware 0109, one step at a time, hidapi
x64 from a probe script): exactly one FF13:0001 collection (interface 3). START `04 18` -> 65-byte GET
`04 18 00 01` + zeros (65-byte GET verified on Windows hidapi; the reply carries no model identity, so
START cannot tell V4 from AK820 / V3 MAX). One Direct RGB frame (header `04 20 .. 08`, eight chunks,
`04 02`): both ACKs as documented; owner confirmed Esc red, F1 green, F2 blue (~25 %), other keys dark.
Output through Lighting Studio works (owner, wired). Stress test (probe script, service channel paused):
a full transaction takes ~36 ms (about 27 frames/s at most); the keyboard periodically answers ACKs with
status 00 (re-reading after a few ms often clears it) or FF for up to ~2 s, then recovers by itself. The
driver skips busy frames instead of failing them (fault only after 150 in a row); before, each busy
answer faulted the output and the reconnect left the keys black for ~3 s. Since 2026-11-30 the output session
keeps a skipped frame and sends it again until it is applied or a newer one replaces it (last frame with the
preview stopped; test `busyKeyboardKeepsLastFrame`, not yet checked on the keyboard). Owner report 2026-11-30 (R55,
wired): short dropouts to the keyboard's own scheme. The service showed Not responding "Software frame write failed" at
15:41:49 and Running again at 15:41:54, the retry's 5 s. Whether the keyboard stayed busy for 150 frames or gave another
answer is unknown; since R56 the error names the command and the answer bytes. A failed transaction is still not replayed.
Not yet tested: full key map on 0109. The 2.4 GHz dongle and Bluetooth were investigated on 2026-11-26
(next paragraph): no volatile per-key path over either.

Wireless findings 2026-11-26 (owner present; raw captures stay local because they contain keystrokes):
- Bluetooth: the keyboard pairs as BLE HID "AK35i BT-1", 0C45:FEFE rev 0138, with only standard
  collections (keyboard, consumer, system, mouse). No vendor collection (FF13/FF68/FFFF), so the wired
  path cannot work over Bluetooth. A vendor GATT service FEE0 exists; whether it accepts lighting is
  unknown (would need a BLE capture of software that changes lighting over Bluetooth).
  BLE test 2026-11-26 (WinRT via bleak's winrt packages, keyboard already connected): FEE0 holds one
  characteristic FEE1 (read, write, write-without-response; no notify), read value empty. Controlled
  test: keyboard set to static red over the dongle, switched to Bluetooth (stayed red), then the byte-exact
  dongle "static green" packet written to FEE1 with response: write accepted, nothing readable, keyboard
  STAYED RED. That one static colour packet had no effect in that state; no working Bluetooth lighting path is known (a wider claim is not proven). The vendor PC software has no Bluetooth
  mode at all (`config.xml` lists USB and 2.4G only), so there is no reference to capture. Lighting
  control over Bluetooth is unsupported; no further blind writes.
- Keyboard firmware analysis (2026-11-26, for interoperability, nothing copied): the vendor updater
  embeds the SN32F290 image unencrypted (RCDATA 4000, 256 KiB, Cortex-M vector table SP 0x20003188, reset
  0x144ED; RCDATA 4011 is a ZIP with the same image as Intel HEX). Ghidra 12.1.3, ARM Cortex, vector table
  seeded. The wireless command dispatcher (frames with header 0x81 and a byte-sum over 0x21 bytes) handles
  opcodes 02, 03, 05 (mode/colour), 07, 09, 0b (music), 0c (clock, key byte 0x5a), 0d, 0f, 10, 12, 14,
  1f, 20 (battery), 7f and 0x80-0x8f (TFT image data to external SPI flash at 0x6f0000). Opcode 14 (per-key
  table) erases the internal flash page on every 1 KiB boundary and writes the table to flash: streaming
  it would wear the flash. Opcode 0b (music) sets a 22 x 6 cell grid live without flash writes as 22 column
  heights (bars filled from the bottom, not free cells), coloured by two firmware schemes selected by one byte
  each (no RGB; resolved 2026-12-06, see "Music renderer resolved" below). No other live per-key
  colour path exists in the wireless dispatcher; per-key real-time RGB is a USB-only feature of this
  firmware. Conclusion: the Lighting Studio canvas cannot be shown on this keyboard over 2.4 GHz or
  Bluetooth without flash wear; at most a coarse on/off bar grid through opcode 0b.
  Source re-checked 2026-12-04: official download "AJAZZ_AK35I V4_ ... (988974).rar" (German package) ->
  Inno installer (unpacked with innoextract 1.9, not run) -> `app/firmware/...HFD80CP100_AK35i BT-$_V1.09_20260112_0x3E67.exe`;
  RCDATA 4000 = SN32F290 image, build time 2026/01/12 18:20, VID/PID resources 0C45/8009, SP 0x20003188, reset 0x144ED
  (same vector table as the 26.11 analysis), SHA-256 afe96707...684f2d59. The general package (987274&...) ships only
  GK8350/GK8360 images (other boards). Local copy for analysis only, never committed: build/ajazz-fw/.
- 2.4 GHz dongle 0C45:FEFE rev 0138: vendor collections FF60:0061 (MI_03), FF59:0061 (MI_04), FFFF:0001.
  USBPcap capture of the vendor software: 32-byte interrupt OUT reports on EP 0x05 (FF60), each answered
  on EP 0x85; byte 31 = sum of bytes 0..30 mod 256 (165/165 packets). Commands seen:
  `05 10 00 <mode> R G B .. 06 <speed?> .. aa 55` mode + one color for all keys; mode 0x80 = per-key, then
  `14 1c <seq 0..19>` + 7 records [id r g b] from byte 3 (140 slots, absent LEDs id 0) and commit
  `14 10 14 .. aa 55`; `0b 1c ..` music-mode levels every 30 ms (no colors); `20 01` battery (reply byte 3 =
  percent, polled every 15 s); `0c 10 .. 1a 0b 1a 14 08 33` clock sync (yy mm dd hh mm ss); `02 00` info.
- Replayed by us through the dongle: whole keyboard green (one packet) and one per-key table (Esc/F1/F2
  green, rest dark), both confirmed by the owner. The per-key table SURVIVED a keyboard power cycle, so it
  is stored persistently (flash or battery-backed; not distinguished). A per-key update takes 22 packets
  at ~25 ms (~0.5 s). Do not stream effects this way: continuous persistent writes risk flash wear.
- Built-in effects over the dongle (second capture, owner clicked Lighting Mode top to bottom, toggling
  "Colorful" in each): `05 10 00 <mode> R G B 00 00 00 00 <colorful 0/1> <brightness> <speed> <dir?> ..
  aa 55 .. <sum>`. Modes: 01 Static, 02 SingleOn, 03 SingleOff, 04 Glittering, 05 Fluttering, 06 Colourful,
  07 Breath, 08 Spectrum, 09 Outward, 0a Scrolling, 0b Rolling, 0c Rotating, 0d Explode, 0e Launch,
  0f Ripples, 10 Flowing, 11 Pulsating, 12 Tilt, 13 Shuttle; LED Off = mode 00 with all fields zero;
  80 = per-key table. Default brightness byte 06 (UI "6"); speed byte 03-06 per mode (UI "4" = 04); byte 14
  is 00/01/03 depending on mode (direction or variant, INFERRED). The vendor software sends each change
  once; the keyboard animates by itself. Whether mode writes are persistent was not tested.
- The vendor software has no live per-key mode (Lighting Mode, User Lighting = persistent table, Music
  Rhythm = levels only, owner screenshots 2026-11-26), and no command to upload pre-computed LED
  animations is known (`04 72` uploads to the TFT screen, not to the key LEDs). Live custom effects are
  therefore wired-only.
- Static analysis of the vendor `DeviceDriver.exe` (Beta 1.0.0.2, Ghidra 12.1.3 headless, 2026-11-26; for
  interoperability, no code copied): `config.xml` lists USB = 0C45:8009 MI_00 and 2.4G = 0C45:FEFE MI_03
  (FF60) only. Every live per-key path (music, custom-light preview, a third live page) builds `04 20` +
  key table + `04 02` and sends it only when the connection mode is USB; in 2.4G mode the music path sends
  `0b 1c` levels instead, and the other live paths have no 2.4G branch. Dongle sends found (one sender
  that appends the byte-sum checksum): `05 10` mode, `05 10 .. 80` + `14 1c`/`14 18`/`14 10` per-key table,
  `0b 1c` levels, `0c 10` clock, `09 1c` table writes, `7f 03`, `03`/`0d`, `1f`, `05 01` settings (exact
  meaning of the last ones not traced). No non-persistent per-key colour command for 2.4G exists in this
  software. FF59:0061 (MI_04, 64-byte in/out) is not referenced by `DeviceDriver.exe`; one START (`04 18`)
  written to it returned `0f 01 01 11` (meaning unknown), so it is not the wired protocol. Its purpose is
  unknown (pairing/firmware suspected, not proven); do not probe it further. A screen-capture routine
  (`ScreenLight`, 480x270 every 33 ms into a colour grid) exists but has no visible UI entry; where its
  output goes was not traced.

Owner research review 2026-11-28 (owner files: engineering brief, German research report, FCC RF exposure
report SSP24100166-3E, FCC internal photos of FCC ID 2AY3H-AK35IV3; kept local). The brief did not inspect
this repository; its "highest priority" test (music sync over the dongle) was already done here with a
negative result (levels, no colours), and its open wireless questions are answered by the firmware
analysis above.
- FCC model scope: main model AK35I V3 MAX; AK35I V4 is one of eight listed series models. Everything below
  is REFERENCE (V3 MAX sample, hardware V1.0), not verified on the owner's V4. FCC report: DC 3.7 V battery,
  8000 mAh, USB 5 V charging, BLE and 2.4 GHz RF, PCB antenna, 2402-2480 MHz. The V4 is advertised with
  10,000 mAh, so its packs differ.
- Main MCU (reference sample, INFERRED for the V4): the USB daughterboard is printed "SG8961-HFD80CP100-TYPE_C", the same HFD80CP100 that
  fpb/ajazz-ak820-pro documents for the AK820 Pro (described there as an SN32F299 clone); this matches the
  SN32F29x image in the vendor updater. Main PCB "SG-00283 Ver:02 / SG98I-RGB-HFD", dated 2024-08-15, with
  a separate radio module (QFN, crystal, PCB antenna), a Puya SPI flash (U6), an SOIC-8 U11 that looks like
  an 8563-type RTC (INFERRED from the photo) and BAT/CAP/NUM indicator LEDs. Display "N14-2413THBIG09-C08",
  1.14 inch TFT.
- Batteries (REFERENCE): two Li-ion packs type 606090 (6 x 60 x 90 mm), 4000 mAh, 3.7 V, 14.8 Wh, charge
  limit 4.2 V, maker Shenzhen Hengchuang Energy, produced 2024-07/08, each with its own protection board and
  a small plug. One pack has three wires (red +, black -, yellow, most likely an NTC), the other two. Packs
  appear replaceable without soldering; confirm type, size, plug and pinout on the V4 before ordering.
- USB-C and two slide switches sit on the daughterboard, joined to the main PCB by a ribbon cable.
- Charger IC: near the ribbon connector on the main PCB (inductor, tantalum capacitors); not legible on
  any photo. Whether it stops below 100 % or bypasses the battery on USB is unknown. The owner suspects no
  charge limit; keeping the cable plugged in for live RGB holds the battery at full charge.
- OpenRGB MR !3397 (Corsair K70 Core RGB TKL Wireless through the Slipstream receiver): fixes host-side
  addressing (control flag 0x08 vs. data), separate TX/RX buffers, endpoint re-open after sleep and
  keepalive/re-init after wake. Not merged in upstream OpenRGB as of 2026-11-28 (no 2B00/2B02 in the
  CorsairPeripheralV2 detector; generic Slipstream support exists). Not transferable to this keyboard:
  Corsair firmware has a volatile software mode over RF, the AK35I V4 wireless dispatcher has none (see the
  firmware analysis above). The sleep, re-open and keepalive lessons apply to our wired driver.
- Custom firmware is the only theoretical route to live wireless RGB (same MCU as the AK820 Pro, which has
  a QMK port). Rough limit: 32-byte RF frames, the vendor's per-key table needs 22 packets in ~0.5 s and
  music packets arrive every 30 ms (a host timer, not a measured RF limit); a 105-key frame needs about 15 packets, so about 2 frames/s
  (estimate, not measured), plus the risk of an unrecoverable keyboard (bootloader and recovery unknown).
  Not pursued.
- Flash write budget for the per-key table (opcode 14), Codex review 2026-11-28: the V4's internal flash
  endurance and the pages touched per table write are unknown. As a planning value, assume 10,000 erase cycles:
  one automatic write per minute would reach that in about a week of continuous use. Any Lighting Studio feature
  that writes the table must do so only on an explicit owner action, skip unchanged tables, and stay well below
  one write per day on average. Never stream animation frames through this path. Whether the mode command
  (opcode 05) also writes flash is untested.
- Owner test 2026-11-28 (wired live output from Lighting Studio, then Stop, then cable unplugged): the keys went
  dark; after switching to the dongle the keyboard showed its stored lighting (uniform built-in mode), not the
  last USB frame. The volatile USB frame is NOT kept on battery, so there is no flash-free static colour over RF.
- Owner test 2026-11-28 (vendor software over the dongle): a User Lighting per-key table, then Lighting Mode
  Breath: Breath lights every key in its own effect colour; the stored per-key colours are not used. Follow-up
  the same day (Esc red, Space green, numpad Enter blue; effects with Colorful off and a magenta colour,
  reactive effects triggered by key presses): every effect tried replaced the whole keyboard's lighting; none
  animated the stored per-key colours. Built-in effects and the per-key table are separate colour sources,
  so "own colours plus built-in motion over RF" is not available on this firmware. Switching back to User
  Lighting afterwards showed the stored pattern again: built-in effects do not erase the per-key table.
  Whether the vendor software re-sent the table on that switch or only the mode command (`05 .. 80`) was not
  captured.

## 2. Identity, transport, exact matching

| Property | Wired | Receiver |
|---|---|---|
| VID:PID | 0C45:8009 | 0C45:FEFE |
| Product | USB KEYBOARD | 2.4G Dongle (some API reports blank) |
| OpenKey | sonix-feature, VERIFIED handshake | no matching adapter, LOW confidence |
| RGB support | live per-key, hardware-tested | static per-key table (persistent) and built-in effects only; no live RGB |

VID/PID is shared by other AJAZZ keyboards including AK820 MAX PLUS and AK35I V3 MAX. Do NOT automatically assign V4 from this alone. Select explicit user-approved model/profile, validate exact path and descriptor before writing, and reject ambiguous physical instances. An identical descriptor fingerprint is not proof of exact model. Product name and bcdDevice are supplementary, not unique. OpenKey does not expose bcdDevice on WebHID.

Observed WebHID collections (lengths exclude report-ID byte):

| Usage page:usage | Input | Output | Feature | Role |
|---|---:|---:|---:|---|
| FF13:0001 | ID0 64 | ID0 64 | ID0 64 | configuration, RGB |
| FF68:0061 | ID0 64 | ID0 4096 | none | bulk TFT data |
| 000C:0001 | ID3 2 | none | none | consumer control |
| FFFF:0001 | ID5 3 | none | none | unknown |

Fingerprint: `0C45:8009#000C:0001[i3:2|o|f] FF13:0001[i0:64|o0:64|f0:64] FF68:0061[i0:64|o0:4096|f] FFFF:0001[i5:3|o|f]`.

Native control interface observed as MI_03; WebHID collection enumeration indices are not Windows interface numbers. Select FF13:0001 by descriptors and exact path, not generic open(VID, PID), not keyboard input, not consumer control. RGB does not need to open FF68. In particular do not GET_FEATURE on TFT collection (V3 reference warns of firmware failure). On Windows hidapi feature buffers use **65 bytes**, byte 0 = report ID 0, bytes 1..64 = payload. All offsets in this document are zero-based **payload** offsets, NOT native buffer offsets. Check actual return length and report ID; do not silently accept truncated reads. Verify IHidDevice semantics in current code before writing wrapper. Do not use interrupt output instead of feature SET simply because sizes match.

Discovery must be descriptor-only; no feature reads/writes in --scan, --inspect, constructors, acceptsProfile, or routine hotplug enumeration. Explicit probe only with consent and exact profile. No generic fallback to 0C45:FEFE. Bluetooth input works independently of configuration; no claim of Bluetooth RGB support.

## 3. Protocol primitives

All control packets below are 64 payload bytes, zero padded unless specified. Feature SET and GET through FF13. Command prefix 04, opcode at byte 1. Typical command acknowledgment echoes 04/opcode and byte 3 = 01. Some replies contain additional nonzero bytes, particularly 04 02: validate prefix/status, not entire zero-padded reply. Do not assume transport success means firmware success. Data reports need not start 04. Never parse a data packet by opcode heuristics; use transaction state.

| Opcode | Purpose | Evidence |
|---|---|---|
| 04 18 | START | VERIFIED via OpenKey |
| 04 13 | prepare global lighting; byte 8 = 1 | CAPTURED |
| 04 20 | real-time RGB; byte 8 = 8 | CAPTURED |
| 04 23 | persistent color table; byte 8 = 9 | CAPTURED |
| 04 02 | transaction completion/status | CAPTURED; exact semantics INFERRED |
| 04 F0 | end of persistent transaction | CAPTURED; persistence semantics INFERRED |
| 04 F5 | read per-key table; byte 8 = 9 | CAPTURED |
| 04 28 | clock-related command | research only |
| 04 72 | TFT upload | research only |

START request: 04 18 + 62 zero bytes. Response: 04 18 00 01 + 60 zero bytes. OpenKey 0.2.0 on Windows: passive GET all zero at t=9ms (2.3ms call); START SET t=47ms (2.0ms); GET ACK t=87ms (2.0ms). These are call durations, not sustainable frame rate. The vendor XML cmd_delaytime=35. Captured persistent transactions use ~35–40ms intervals; real-time path is much faster (see fixtures). Timing is empirical, not a guarantee. Use bounded waits, monotonic clock, no busy loop; start conservatively and tune only after hardware testing.

## 4. Direct RGB (MVP)

The manufacturer's music mode repeatedly submits frames with the following structure. See companion fixture JSON, two consecutive transactions. **Use all eight data reports, even though report 8 is entirely zero.** Each data report holds 16 four-byte records [LED ID, R, G, B]. Concatenate 105 records in manufacturer XML order (not numeric ID order, not USB usage order, not row/column sorted), then 23 zero records (92 bytes), total 512 bytes. LED IDs sparse, up to 123; no dummy records between valid LEDs. Record channels are interpreted RGB from other color captures; confirm physical RGB and single-key mapping on 0109. Global brightness adjustment should initially scale software colors exactly once in the existing renderer, not write persistent brightness per frame.

Transaction:
1. SET header 04 20 00 00 00 00 00 00 08; pad to 64.
2. GET ack 04 20 00 01 ... 08 at offset 8.
3. SET each of eight consecutive 64-byte color chunks in order; no intermediate GET in captured sequence.
4. SET 04 02 + zeros.
5. GET ack 04 02 00 01 ...; only then regard frame as sent.

In the first fixture, header->ACK ~8.36ms, first data immediately after ACK, data SETs spaced ~4–6ms, last data->04 02 ~9ms, final ACK ~8.69ms later, total ~57.36ms. Next frame begins immediately afterward (observed approximate ~15–17 frames/s, not a tested upper bound). START may be needed for initial arming, but not per frame in consecutive capture; verify initial entry and any exit conditions from full capture before hardware enablement. Do not add 04 F0 or a persistent custom-table write per frame. Do not infer that volatile behavior is guaranteed merely because OpenKey labels it SAFE_VOLATILE for a different device; verify state after disconnect, mode switch and power cycle. Do not transmit a frame on connection construction.

Pacing: use existing output worker and latest-frame replacement, not a separate queue, timer or GUI blocking path. A frame transaction is indivisible relative to other operations on the same physical device. Start at ~10–15 fps maximum, with measured per-command timing, do not catch up missed frames. A worker that waits 33ms after completing a ~57ms transaction is naturally slower than 15fps; do not rewrite the global scheduler for this device. Optimize only after timing measurements. On STOP no implicit black frame, reset or persistent restore; follow repository output semantics. A partially failed transaction is not replayed blindly; fault the endpoint, close handle, revalidate and rearm only on explicit/current host retry policy. Never automatically fall back to persistent 04 23.

## 5. Persistent global lighting (secondary, explicit action)

Captured sequence from 03-brightness.pcapng:
START SET/GET, 04 13 with byte8=01 SET/GET, raw lighting payload SET, 04 02 SET/GET, 04 F0 SET. Optional subsequent 04 F5 readback. No additional ACK for raw payload or F0 in this fixture. Preserve this distinction. Use captured conservative timings; do not use the fast frame timings here.

Raw lighting payload:
| Payload offset | Meaning |
|---:|---|
| 0 | effect code, 00 off, 01 static, 02..13 hex (2..19 decimal) other effects; 80 custom |
| 1..3 | R,G,B |
| 4..7 | zeros observed |
| 8 | color/multicolor flag candidate; verify per effect |
| 9 | brightness 1..6 from XML and captures; 0 behavior unknown |
| 10 | speed 1..6 from XML; 0 present in custom payload |
| 11 | direction candidate, not verified |
| 12..13 | zeros observed |
| 14..15 | AA 55 |
| 16..63 | zero |

Example static blue brightness2 speed3: 01 00 00 FF 00 00 00 00 00 02 03 00 00 00 AA 55, remaining 48 bytes zero. Device returns 04 02 00 01 04 02 ... in that capture. Custom mode at 80: 80 00 00 00 00 00 00 00 00 06 00 00 00 00 AA 55, remaining zero. XML default mode 11, default brightness6, speed3. Do not expose native modes whose names and parameter semantics have not been verified against V4 UI. Use explicit opt-in for persistent settings, no effect write during discovery. Off behavior and restore defaults must be separately validated; do not equate stop playback with off.

## 6. Persistent per-key table and readback (secondary)

Different layout from 04 20! The table uses numeric slot index, 0..127, eight reports with 16 slots each, then ninth report containing zeros and AA 55 at payload offsets 62,63. For occupied LED ID i, record at absolute byte offset 4*i is [i,R,G,B]; holes and slot0 all zero in captured WRITE. Do not fill absent LED slots with synthetic IDs. The ninth report is not optional. Highest occupied ID 123. Captured Esc red table first records: 00 00 00 00 01 FF 00 00 02 00 00 00 ... . The XML ordered layout and the numeric table must be separate encoders backed by the same mapping.

Captured sequence in 05-per-key-rgb.pcapng: first global transaction selects mode 80 and ends F0; then START SET/GET; 04 23 SET/GET (byte8=09); eight table reports plus ninth tail; 04 02 SET/GET (response prefix 04 02 00 01 8B 1B); F0 SET. ~0.9s including mode selection. No implicit persistent write in a software-rendered frame.

Readback (03-brightness.pcapng): 04 F5 SET with byte8=09; GET ACK echoes F5, byte3=01, byte8=09; then nine sequential GETs (first ~10ms after ACK, later ~5ms apart). In READ data, even unused numeric slots may contain their slot ID (e.g. 0E 00 00 00); ignore unoccupied IDs using map. Last read contains slots 128..143, not a write-tail sentinel. Validate actual complete data length and ID ordering; do not assume the read tail matches write tail. Captured readback blue intensity 0x5F despite global RGB FF with brightness 2; this suggests scaling/state differences, not a confirmed scaling formula. F5 is not a backup of all device settings. Use readback for validation, never automatic full-state restore.

## 7. LED layout

105 physical LED records extracted from rgb-keyboard.xml. Full map in companion fixture. Source key_index and light_index should not be presumed equivalent for other profiles. The manufacturer XML uses US legends for some physical ISO-DE positions; translate display labels independently from wire IDs. HID usage 0x1D is physical Z position under US layout, labeled Y on DE keyboard; never derive mapping from localized character. ISO extra key usage 0x64 ID111, ISO Enter ID85, Esc ID1, space ID94, Backspace ID103. One LED per physical key. Knob/TFT are not additional LEDs. Preserve rect coordinates from XML for visual component geometry (not calibrated millimeters). 105 entries must be unique; assert no duplicate LED IDs, exact count and correct range. Normalize center positions for canvas or follow current component conventions. Enter rectangle is approximate; do not change LED ID to improve visual layout.

## 8. Integration into existing Lighting Studio

Repository inspected on master: src/hid/HidApiDevice.h, src/modules/IDriverModule.h, docs/OUTPUT_SESSION.md, module listing, CLAUDE.md. Read current files again before coding; docs can drift. Follow CLAUDE.md graphify workflow (query when graph available; update after code changes), project instructions and existing tests.

Relevant paths:
- src/hid/HidApiDevice.{h,cpp}, IHidDevice: existing exact path open, sendFeatureReport/getFeatureReport; no need for new USB library or kernel driver.
- src/modules/IDriverModule.h: IDriver::pushColors(channel, QVector<RgbColor>), setNativeMode, discoverLeds; acceptsProfile and create must not perform I/O.
- src/modules/ModuleRegistry.*, src/output/OutputSession.*, docs/OUTPUT_SESSION.md: typed frame validation, profile/identity, worker lifecycle, cache behavior.
- modules/peripherals/PeripheralModule.cpp, module.json, src/protocol/RoccatVulcanProtocol.*, profiles/vulcan-*.json, components/hardware.keyboard.Roccat Vulcan 100_120 Aimo.2b8d3549.json: existing keyboard integration precedent; inspect exact current conventions, do not assume Roccat protocol.
- docs/HARDWARE_MODULES.md, HARDWARE_SUPPORT_STRATEGY.md, LIGHTING_EDITOR.md, WINDOWS_SERVICE.md, root CMakeLists and test targets: check profile schema, packaging, service discovery, component mapping and tests.

Proposed surgical design: dedicated AJAZZ protocol encoder/transaction implementation inside the existing peripheral module if compatible with its structure (otherwise justify a small separate module). Add exact V4 profile and keyboard component/105-LED channel. Keep HID framing and semantic packet generation separate so recording transports can test native 65-byte buffers. IDriver pushColors validates exact count/channel, maps colors through ordered IDs, emits transaction, returns false on invalid reply/short transfer. No extra background thread, no web browser dependency, no vendor DLL, no PawnIO requirement, no flashing. Use existing endpoint identity, conflict guard and worker scheduling. Ensure service and portable modes both use correct path; service must not probe or write a newly recognized ambiguous device automatically. If native effects are not implemented yet, advertise software-only rather than fake native support. Existing session stage validation must reject unsupported modes. If existing IHidDevice bool return loses short-write information, inspect implementation and adjust narrowly only if required with regression tests. No repository-wide refactoring.

Device ownership: close AJAZZ DeviceDriver, OpenKey session, other RGB controllers before test; use existing conflict resolution, no process termination without user choice. The device may have several paths; use FF13 only for MVP, pair via physical container only when required for later TFT. Handle unplug, sleep/resume, hotplug with host lifecycle, not permanent stale path. No multi-device broadcasting based on VID/PID. On invalid count/identity, no writes. On partial transaction, fault rather than send speculative recovery commands. Use existing automatic retry/Stop policy, avoid retries that bypass user opt-in or repeat persistent writes.

## 9. Tests and acceptance gates

Phase A (offline only): add actual recording fake-HID test against fixture bytes. Test constructor/discovery zero traffic, profile reject wrong usages/PID/ambiguous model, exactly 105 colors, all-zero and captured nonzero frame, ordering, chunk size and zero padding, report-ID prefix, exact header/ACK/completion order. Check native buffers length65. Reject short GET, wrong opcode, bad status, wrong count, wrong channel, disconnect, I/O failure at each step; no remaining sends after failure. Test successive frames and latest-frame replacement. No sleeping in unit tests; inject pacing seam only if necessary. Compare fixture fields independently, avoid expected values derived by the encoder under test. Run current CMake/CTest tests and packaging checks where feasible. Graphify update as project requires.

Phase B (owner-approved hardware test): exact wired profile, no other software; inspect-only enumeration first; then one START; verify ACK. Send low-brightness single frame with known pattern (e.g. Esc red, F1 green, F2 blue; all other keys dim/off only after consent); verify physical color channels, mapping and no typing disruption. Next test ISO extra key, Enter, space, arrows, numpad and sparse/high IDs. Measure full transaction times and start/stop/resume, no cumulative delay; test disconnect/reconnect and ordinary typing. Compare 0109 captures to pre-update fixtures. Confirm effects survive or revert as expected on Stop, USB unplug and power cycle; do not claim volatile until tested. Test service and portable output, multiple active Lighting Studio devices. Keep model experimental until these pass. Document actual results and any failed ACKs without logging keystrokes.

Phase C: only after direct RGB works, consider 04 F5 read-only retrieval, native global static and persistent custom mode; persistent writes require separate consent. No TFT, macro, remap, bootloader, firmware erase or factory reset in this implementation. No 2.4 GHz support until a new native capture and descriptor inspection prove appropriate protocol and report IDs. Do not apply AK820 receiver ping blindly.

Definition of done (MVP): existing editor can assign 105 physical keyboard LEDs to software RGB; correct model selected explicitly; correct color/position on hardware; worker output stays responsive and bounded; tests pass; no unrelated code changes; docs record measured device results and limitations. Before hardware approval, only offline protocol implementation and tests can be declared done.

## 10. Other functions (reference only)

Vendor XML: screen width240 height135, RGB565 little endian observed, 64800 bytes/frame, gif_headlength256, gif_maxframes135, gif_count1. TFT command 04 72 with block count at offsets8–9 LE, data chunks4096 on FF68, ACK input 01 5A 02 observed. Header first byte frame count, following delay bytes, FF padding; delay 2ms/unit inferred from V3 and matching 05 for 10ms GIF frame; slot field and last block/padding still need validation. Clock-related 00 01 5A date/time packet observed; do not implement from this incomplete description. Generic OpenKey profile advertises 128x128 and 255 frames; wrong for V4, never use it for uploads.

OpenKey manifest labels many other functions WRITE_ONLY (keymap, Fn, macros, global effects, sleep, locks); UI mirrors last write, not hardware state. Readback only documented for per-key colors on AK820, not a complete backup. No firmware/bootloader/erase commands in OpenKey adapter. Battery via receiver: `20 01`, reply byte 3 = percent, polled every 15 s by the vendor software (CAPTURED on the V4 dongle 2026-11-26). QMK/VIA FF60:0061 collection absent; normal browser key tester not proof of VIA. Declared USB interval 1ms in generic AK820 profile is not measured V4 polling or RGB rate.

## 11. Provenance and open items

Primary local source files (owner retains originals; not committed to public repository): rgb-keyboard.xml, config.xml, 03-brightness.pcapng, 04-effects.pcapng, 05-per-key-rgb.pcapng, 06-music-mode(1).pcapng, 07-tft-static.pcapng, 07-tft.pcapng, fwupdate(3).pcapng. Original manufacturer binaries and Procmon logs are not needed for RGB MVP and must not be published. Raw USB captures may contain input or unrelated devices; only selected RGB feature payloads and derived layout facts are included in companion fixtures. OpenKey USB diagnostic text and trace supplied by owner: version0.2.0, Windows, FF13/FF68, START ACK. Earlier receiver trace empty, support bundle 0C45:FEFE only consumer/system input collections. Packet numbers in fixtures refer to original capture numbering; timing relative to first packet. No claim that payloads were captured on new Lighting Studio implementation.

External references (read for comparison, not license-free copy):
- https://github.com/BakulBd/OpenKey — sonix-feature adapter, fixtures/device-info/ak820-max-plus-start-handshake-hw.json, fixtures/rgb/ak820-max-plus-read-per-key-hw.json, docs/reverse-engineering/official-driver-analysis.md; exact references from manifest. AK820 MAX PLUS fw1.07 hardware read/handshake verified; writes experimental.
- https://github.com/dantje/ajazz-ak35i-v3-max — V3 MAX protocol reference, PROTOCOL.md if present; compare offsets, table lengths, TFT timing; do not assume identical.
- https://github.com/Aiacos/ajazz-control-center — native C++ HID approach, other models; compare transport conventions and clock/status.
- Verify current source and license before importing any external code. Prefer independent implementation from owner captures; record provenance/required notices. No need to fork any project for Lighting Studio MVP.

Open items: exact model discrimination across shared PID; initial Direct RGB arming/exit and minimum delays; V1.09 parity; physical channel order, intensity scaling, all 105 positions; native effect names and flag semantics; readback behavior on V4 after flash; wireless control descriptors; TFT details. The fixtures are sufficient to build a candidate offline encoder, not to bypass hardware acceptance.

## Deep firmware teardown 2026-12-04 (static only, nothing sent to hardware)

Goal: a live-colour path over 2.4 GHz / Bluetooth that never writes the flash. Result 2026-12-06: no free per-key
colours over 2.4 GHz (see "Music renderer resolved"); Bluetooth not analysed. All artifacts are local-only under `build/` (git-ignored), not committed.

### Artifacts (build/, local only)
- `build/ajazz-fw/SN32F290_V1.09_20260112.bin` — firmware image V1.09 (SHA-256 afe96707...684f2d59), from the
  German driver package `(988974).rar` -> Inno installer (innoextract 1.9, not run) -> `app/firmware/...V1.09...exe`
  RCDATA 4000. `..._hex.zip` is the same image as Intel HEX. `updater_..._DO_NOT_RUN.exe.bin` is the updater (never run).
- `build/research/ak35i-ghidra/decomp_v109.c` — Ghidra 12.1.3 headless decompile, 386 functions (script
  `build/research/ghidra-scripts/FirmwareDump.java`, project `build/research/ak35i-ghidra`).
- `build/research/ajazz-app/decomp_devicedriver.c` — decompile of the vendor app `DeviceDriver.exe` Beta 1.0.0.2,
  5655 functions (script `DumpAll.java`). Not yet analysed.
- `dat_values_v109.txt` — every DAT_ literal-pool pointer resolved to its u32. `switch_targets.txt` — see below.
- `f1_findings.md`, `f2_findings.md`, `w1_findings.md` — Codex analysis rounds (reviewed here; "Unknown" means the
  decompile does not show it, not that it is absent).

### Key findings (OBSERVED unless marked)
- Dropout mechanism (f1/f2): RGB transaction state lives in struct RGBTX at RAM 0x200000b8. `FUN_00001be8` only
  accepts colour data when state==2 and the active byte !=0. A 2000-count timeout in `FUN_000048ec` resets exactly
  that state; a separate countdown clears the RGB enable. SysTick reload = 23999 (`0x00007F64`); core clock in Hz
  unknown, so the timeout in seconds is Unknown. Root cause of the dropout: INFERRED 2026-12-06, see
  "RGBTX state machine resolved" below.
- Our driver sends the 8 colour chunks without checking the firmware accepted the 04 20 header
  (`modules/peripherals/PeripheralModule.cpp:69`); a positive header ACK does not prove the colour stream was armed.
- Flash-safe wireless candidate (w1): radio music opcode `0b` (2.4 GHz, frame header 0x81, byte-sum check) writes
  only RAM in its dispatcher (verified: no flash call in C:L7140-L7166) — 22 independent column heights 0..6, two
  region colour selectors `c[3]`/`c[4]`, supersedable RAM timeout (30 ticks), no flash save at expiry. The renderer
  at 0x68a8 was resolved 2026-12-06 (section below): RAM only, but no free colours. No BLE vendor-command input path
  was found (only 2.4 GHz).
- DO-NOT-USE per frame (immediate flash writes or resets): opcodes 03,05,07,09,0d,10,12,14 (flash), and
  0f,1f,7f,80-8f,ab,ff (reset / SPI upload / unknown). Per-key `14` writes flash on every frame — not usable for live RGB.

### Jump tables resolved (the recurring blocker)
Ghidra could not recover 31 switch jump tables; all route through `__ARM_common_switch8 @ 0x000147ee`. Layout decoded
and self-verified (28/28 valid, all targets even in-window Thumb, none at empty memory), in `switch_targets.txt`:
  count = byte[site+4]; offset table at site+5; target = ((site+5) + offset*2) & ~1.
Resolved case counts incl. the two that matter: music renderer `0x68c6` (FUN_000068a8) = 12 schemes (targets
0x68d8..0x6a16); RGBTX state dispatch `0x48ac` (FUN_000048a4) = 7 states (0x48ba..0x48e6). Script to feed these back
into Ghidra for a clean re-decompile: `build/research/ghidra-scripts/SwitchFix.java` (run 2026-12-06 read-only,
18 functions, `switchfix_v109.c`; the decompiler still gives up at 0x68c6, "Too many branches", so the renderer
was read from the listing instead: `ListRange.java` -> `build/research/ak35i-ghidra/list_68a8.txt`).

### Music renderer resolved 2026-12-06 (static, from the Thumb listing 0x68a8..0x6c1e)
Correction: the table holds 13 entries (count byte 12 = clamp, selectors >= 12 use entry 12), not 12 schemes.
`FUN_000068a8(sel, x, y, dim)`: LED index = ROM byte[0x1514e + x*8 + (5-y)] (132 cells -> 107 distinct indices,
max 124); it writes one byte into each of three 126-byte RAM planes at 0x200021e9 / +0x7e / +0xfc. Plane order
R/G/B is INFERRED (scheme 1 then reads as the usual red/yellow/green level meter). Schemes (sel -> colour):
0 black; 1 by row: red / yellow / green; 2 and 3 fixed per-row colour sequences (red, yellow, green, cyan, blue,
magenta in two orders); 4 copies a RAM colour buffer (0x20001ed1, 0x20001f4f) owned by a firmware effect; 5 one
colour from ROM table 0x15461 indexed by three running counters at 0x200001b0 (cycling hue); 6 white; 7 red;
8 orange (ff,80,00); 9 yellow; 10 blue; 11 green; >= 12 writes nothing. If `dim` is set every channel is
scaled by byte 0x20001557 (= `c[5]`) / 100 through the runtime divide at 0x1464c (shift-subtract udiv pattern).
Caller 0x6be6: for each of 22 columns x 6 rows, row < height -> scheme `c[3]`, undimmed; otherwise scheme `c[4]`
dimmed by `c[5]` percent (correction: the w1 note had the dim flag on the bar region). The periodic redraw
0x6a54 (listing through 0x6c90, `list_6c40.txt`) runs every third tick only while byte 0x200000e8 == 2 (switch
position) and 0x200000bb != 0 (RGBTX+3, the same live flag `04 20` sets; see RGBTX section); it also writes only RAM and ends by copying the three planes into 16-bit output buffers at
0x20001878 / 0x2000199e / 0x20001ac4 (every store target is 0x2000xxxx; ROM is only read).
Verdict: the whole `0b` path writes RAM only (no flash call, no store outside RAM). Not tested on hardware. It
cannot show free per-key colours: per frame it gives 22 bar heights in one of 12 fixed schemes plus a dimmed
background scheme. The Lighting Studio canvas cannot be mirrored over 2.4 GHz with this firmware; at best a
two-colour bar graph (e.g. a coarse level or progress display).

### RGBTX state machine resolved 2026-12-06 (static; listings `list_48a4.txt`, `list_40ac.txt`)
OBSERVED: struct RGBTX at 0x200000b8: +1 state, +3 live flag, +6 flags, +0xc chunk count, +0xe timeout counter.
Event byte 0x2000003c: bit0 = a SET report arrived (set by the USB path 0x1be8), bit1 = a GET was served (0x1efc).
Both directions use ONE 64-byte buffer (0x200012f0+0x14): a GET returns that buffer, byte 3 = status.
Main loop 0x48a4 dispatches on +1 (table count 7): 0 -> 0x4590 command; 1 -> 0x4358 per-key table read (F5);
2 -> 0x41c8 (with +3 == 0: persistent table write, erases/writes flash; with +3 != 0, live: nothing);
3 -> 0x40c2 completion; 4 -> 0x40ac; 5 -> 0x4026 (TFT/SPI data); 6 -> 0x3ed0 (clock 'Z'); >= 7 nothing.
- 0x4590, phase 1 (bit0): byte0 must be 04 and the opcode accepted by 0x4430, then status 01 and +6 |= 0x11,
  otherwise status FF and +6 = 0. Phase 2 runs only on a later main-loop pass after bit1 (host read the ACK) with
  +6 bit 0x10: for `04 20` it sets state 2, +0xc = count, +3 = 1, unless byte 0x20000155 is 00 or 1D (then the
  frame is silently not armed although the header got 01).
- In state 2 with +3 != 0 the USB path itself applies each SET as 16 [LED,R,G,B] records into the output
  buffers 0x20001878 / 0x2000199e / 0x20001ac4, with no content check; at count 0 it sets state 3.
- 0x40c2 (state 3): a SET of `04 02` gets status 01, checksum in bytes 4..7 and +6 bit 0x10; ANY other SET gets
  status FF and leaves the state at 3. State 3 ends only when bit1 and +6 bit 0x10 are both seen.
- 0x48ec timeout: +0xe counts every call (every second scheduler pass); above 2000 it clears the buffer, the
  event byte, the state and +9. Nothing in state 2 (live) or state 3 resets +0xe; 0x4590 and 0x41c8 do.
INFERRED dropout mechanism (matches the hardware symptom "status 00 or FF for up to ~2 s, then recovers"):
1. Status 00 = the GET came before the main loop handled the SET (the buffer still holds the host's zero byte).
   Our driver re-reads 4 x 2 ms, then calls the frame busy and starts the next one with `04 20`.
2. If that `04 20` overwrites a `04 02` the main loop has not handled yet, state 3 never sees `04 02`: every
   following SET gets FF, and only the 2000-count timeout returns to state 0. With SysTick reload 23999 and a
   48 MHz core (core clock NOT verified) one call per 1 ms gives 2 s, the observed length.
3. A chunk SET that arrives after the header ACK but before phase 2 ran (state still 0) is parsed as a command:
   FF, and that frame is lost (one frame, no hang).
Host-side remedy built 2026-12-06 (owner GO; not yet tested on the keyboard): a SET whose answer still reads 00
after 4 reads is remembered; the next frame only re-reads that answer and sends nothing while it stays 00. A late
01 for `04 20` continues with the data chunks, a late 01 for `04 02` or `04 18` lets the next frame start, FF
starts a fresh frame (`modules/peripherals/PeripheralModule.cpp`, test `unansweredCommandIsNeverOverwritten`).
Not built: sending `04 02` on an FF header answer to close a hanging state 3, and a pause between header ACK and
first chunk.
Checked: `04 02` in state 0 is harmless (0x4430 returns 0 for 02 with no side effect -> status FF, no flash
call). Note 0x4430 erases flash in phase 1 for 11, 13, 17, 23 and 27 (0x138e4) - never send those.
Bootloader entry (OBSERVED 2026-12-06): FUN_00001b42 compares report bytes 0..7 with `AA 42 89 5A FF 71 62 CC`
(the "hfd" reboot of the GPL-3.0 tool github.com/SonixQMK/SonixFlasherC, read in full, no code taken); on a match
it disables interrupts and jumps to the ROM bootloader (0x1FFF0301; ISP identity 0C45:7140 per that tool). Never
send it. Our reports cannot form it: commands start with 04, data chunks with an LED ID <= 0x7B. The tool's
"sonix" reboot word 5AA555AA does not occur in V1.09. The tool also lists SN32F29X as 256 KB in 256 pages, which
matches the 1 KiB page erases seen above; it has no clock information.
Third-party hardware confirmation (github.com/Weeabo-Inc/sonix-rs, MIT, README/PROTOCOL/vendor.rs/isp.rs read,
no code taken): on an AULA S98Pro (SN32F290, 0C45:800A, FF13 command interface) exactly this word, sent as a
feature report, made the keyboard stop typing and answer as bootloader; `07 AA 55 00` brought it back. The same
project saw every unknown payload echoed with payload byte 3 set to FF, and occasionally 00 when the read beat
the firmware - the shared SET/GET buffer and the 00 = "not handled yet" state described above.
Rest of sonix-rs and the SN32F290 User Manual V1.8 read completely (2026-12-06); nothing contradicts this
document. Two additions. (1) The last word of the V1.09 image (0x3FFFC) is `55 55 AA AA`, the same word
sonix-rs records for the AULA S98Pro stock image; that keyboard's ISP check reported security word 0x5A5A (CS1,
manual 21.8.1: no SWD or writer read-out). Our keyboard's level is unknown and is not queried: reading it needs
the bootloader. (2) Manual 21.1/24.2: flash program and erase stall the CPU (page erase 1-2 ms, word program
10-20 us). The Direct RGB path (18/20/data/02) writes no flash, so this cannot explain the 2 s busy phases.
Overlap with the music path: 0x6a54 is gated on 0x200000bb = RGBTX+3 (the live flag set by `04 20`) and on
0x200000e8 == 2, and it writes the same output buffers as the USB live path. 0x200000e8 is the debounced
position of a three-way hardware switch read from GPIO (0/1/2, code at decomp L2690-L2820). The owner reads the
switch from behind as BT, USB, RF (2026-12-06). INFERRED mapping 0 = USB (middle position, neither pin active),
1 = BT, 2 = RF: the music opcode `0b` arrives from the 2.4 GHz dongle and its redraw needs value 2, and values 1
and 2 select codes 0x31 / 0x30 while 0 selects 0x11 (FUN_00005102 / 000050f4 / 000050e6). So the music redraw
does not run in wired use and is not the wired dropout cause.

### Dropout to the keyboard's own scheme resolved 2026-12-06 (static)
OBSERVED: the built-in effect renderer FUN_0000b12a writes the same output buffers (0x20001878 / 0x2000199e /
0x20001ac4) only while the live flag 0x200000bb (RGBTX+3) is 0. The flag is set by phase 2 of `04 20` (or by
radio `0b`). A countdown at 0x200000bd (RGBTX+5) is set to 50 by phase 1 of every accepted `04 20` (0x4430;
30 by radio `0b`); it drops by one every 200 SysTick ticks (0xbd6 raises a flag every 4 ticks, FUN_00000662
counts 50 of them, decomp L418-L476) and at 0 clears the live flag. Other clears: config reload FUN_0000b076
(boot, L4009, L9592 after an idle counter) and the factory reset FUN_0000dec8 (which also sets mode 0x1D).
Timing: SysTick vector 0x7f75 calls 0xbd6 every tick (OBSERVED). Reload 23999 at 48 MHz gives 0.5 ms; clock
registers are set in FUN_000145fa (PLLCTRL 0x8002, CLKCFG 4), but their MHz value needs the SN32F29x manual
(not available). 48 MHz is INFERRED because only it makes the 2000-call timeout (4000 ticks) last the observed
~2 s. Sonix product guide 2025 (owner-supplied PDF, 37 pages read; a catalogue, no register descriptions) lists
SN32F297/298/299 as 256 KB flash, 32 KB RAM, system clock 32 kHz-48 MHz, internal 12 MHz RC + PLL; the Keil
device page for SN32F298F says Cortex-M0, 48 MHz. Without the PLL (12 MHz) the hang would last ~8 s, so the
PLL at the 48 MHz maximum is the only reading that fits.
RESOLVED 2026-12-06 from the SN32F290 User Manual V1.8 (owner-supplied PDF; sections 2.2 SysTick and 3.2-3.3
clock/SYS0 registers read): PLLCTRL 0x8002 = PLLEN, source IHRC 12 MHz, PSEL 0 (P = 2), MSEL 010 (M = 8) ->
VCO 96 MHz, PLL out 48 MHz (the manual's recommended setting); CLKCFG 4 = PLL as system clock; AHBCP 0 = /1.
FUN_00007f64 sets SYSTICK_CTRL 7 (core clock) and LOAD 0x5DBF = 23999 -> one tick = 24000 / 48 MHz = 0.5 ms.
So, OBSERVED from the image plus the manual: state-3 hang timeout 4000 ticks = 2.0 s; live countdown
50 x 200 ticks = 5.0 s (4.9-5.0 s depending on the phase of the 200-tick grid). Then: state-3 hang ends after ~2 s, and the keys fall back to the own scheme ~5 s (10,000 ticks) after
the last accepted `04 20`.
INFERRED cause of the owner's dropout (R55, 2026-11-30): the service streams every 33 ms even for a still
picture (ServiceRuntime::tick), so the countdown only expires when output stops for ~5 s. That happens when the
driver faults (e.g. 150 busy frames) and the service waits its 5 s retry: the log showed Not responding at
15:41:49 and Running at 15:41:54. Repeated state-3 hangs (each ~2 s, re-triggered by the overwrite now fixed)
can add up to 150 busy frames.
`0x20000155` = byte 1 of the settings struct at 0x20000154 = the current lighting mode (0 = LED off; 0x1D set
by the factory reset FUN_0000dec8). In mode 0 or 0x1D a `04 20` gets 01 but is never armed (no live colours).
`+9` (0x200000c1) is cleared by the timeout, by `04 F0` (0x4430) and in state 3 when +7 is 0 (+7 = 1 only after
the persistent-table write 0x4120). A writer of a non-zero value was not found; it does not touch the live flag.

### Next (needs a session, not started)
1. Owner hardware test of the re-read remedy (wired): do the ~2 s FF phases and the own-scheme dropouts still occur?
2. Analyse `decomp_devicedriver.c`: which 2.4 GHz/BT commands the vendor app actually sends (ground truth).
3. Still blocked: BLE input path, exact timeout in seconds (core clock).
Never flash, never send trial commands to the keyboard.
