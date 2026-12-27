# Continue here - state 2026-12-27

Current state, rules and open points only. The full build diary is in git (`git log -p -- CONTINUE.md`, before the
commit "docs: CONTINUE.md rewritten" of 2026-12-07).

## State

- Branch: `master` only (owner rule 2026-12-04: no feature branches or worktrees). Current build ID `GS-06-R89` (2026-12-27), packages
  for Windows and Linux from the CI run of its commit. The last locally built package is R86 (2026-12-20).
- CI (`.github/workflows/ci.yml`) builds and tests both systems on every push and offers both packages as artifacts.
- R85 and R86 ship the board support of 2026-12-19 for the first time (455 Gigabyte profiles, `msi.mystic185`,
  `asus.aura-usb`, `asrock.polychrome-usb`; see "Next"), untested on hardware. Bump the build ID before the next package.
- Build `build\r36-build.cmd`, tests `build\r36-ctest.cmd`: 27 CTest suites (Linux: 26).
- Package: bump `studioBuildId` in `src/editor/LightingWindow.cpp`, then `python -I scripts/package_release.py
  --runtime build/r36/Release --archive <Downloads zip> --folder LightingStudio-rNN --no-checksum`.
- R88 on Windows (owner, 2026-12-26): works, RAM included, so the PawnIO code moved to `src/backends/PawnIoBus.cpp` in
  R87 is confirmed on real RAM. The test suites do not touch real RAM.
- New in R89 (since R88): **Missing a device?** also lists USB devices without HID, graphics cards and (Windows) memory, and names the
  models OpenRGB lists under an unknown ID; Devices shows a notice about such hardware by itself, with **Check...** and
  **Hide** (`docs/ANALYSIS_ASSISTANT_PLAN.md`, "Stage 0 as built"). Built and tested; not yet seen by the owner, and
  not yet tried with a real unknown device. To check: no notice on the owner's PC (none expected, checked against its IDs).
- New in R88 (since R87), Linux only: hidapi calls are locked against each other; replugged devices and standby are
  noticed. Built and tested in CI, not on hardware.
- New in R87 (since R86): component names and file names follow one scheme (`docs/HARDWARE_MODULES.md`, "Component
  schema"), IDs unchanged; older projects that embed a renamed part use the shipped one instead of making a copy.
- The owner runs the installed service; the editor streams every edit to it (`ServicePanel`, every 80 ms).

## Next

1. Planned A: 455 more Gigabyte Fusion2 profiles built 2026-12-19, 459 in total (source SignalRGB or, first-hand, Gigabyte
   Control Center; opt-in, never run on hardware; in R85/R86). Third/fourth
   ARGB header built on 131 IT5711 boards, 10 boards with two controllers included. Open: TRX40 AORUS
   XTREME, Z490 AORUS XTREME and its WATERFORCE version (two controllers), and others that Gigabyte's table does not list.
2. Boards common to both sources (owner request 2026-12-19): `docs/hardware-inventory/shared-boards.csv`. Built with
   the owner's GO: `msi.mystic185`, 69 older MSI product IDs (`docs/MSI_MYSTIC_185_PROTOCOL.md`), opt-in with two
   warnings, never run on hardware, in R85/R86. Also with a GO: `asus.aura-usb`, every ASUS board with one of
   five Aura USB controllers (`docs/ASUS_AURA_USB_PROTOCOL.md`), ARGB headers only, same limits. It switches only
   the channel ASUS's own lookup names, otherwise all channels. Open there: Gen2-off command (persistence unknown).
   `asrock.polychrome-usb`, every ASRock board with `26CE:01A2` (`docs/ASROCK_POLYCHROME_USB_PROTOCOL.md`), opt-in, never
   run on hardware, in R85/R86; a frame covers the whole board, so unassigned zones go dark. Not built there:
   older ASRock boards on SMBus (B450, X570, Z390) and the Deskmini strip `26CE:01A6`.
3. Then the owner picks from "Waiting for a GO or a decision".

## Rules (owner)

- Never lie: "works/fixed" only when the owner or a test of the real behavior confirmed it.
- Delivery is a ZIP in Downloads. Push, PR or release only with the owner's OK.
- No AI attribution lines in commits or PRs. Never commit `scripts/boot_cpu_trace.ps1`.
- Colors and icons alone do not justify a build; they wait for the next major build.
- Never stop vendor suites (macros must keep working). Opening windows (measurement programs) needs the owner's OK.
- No firmware flash, no hardware writes and no trial writes to identify a controller without a GO.
- Only boards that play our effects live are in scope (2026-12-02). Untested hardware ships behind
  File > Untested hardware... with two separate warnings and a no-liability text (2026-12-03, second warning 2026-12-19).
  Exception (2026-12-19): the untested Roccat variants Vulcan `3098` and Kone `2E2C` stay without the warning.
- Official vendor software is first-hand: it outranks OpenRGB and SignalRGB (2026-12-19). It is analysed statically
  only; no vendor file, data, key or decompiled code goes into the repository.
- Platform-specific code goes behind interfaces (CLAUDE.md, AGENTS.md; 2026-12-07).
- After code changes: `graphify update .`.

## Open checks by the owner

None open. Last confirmations:

| Item | Status | Evidence |
|---|---|---|
| Devices page R82-R84: one list, action bar for the selection, output footer under the list, status symbols, Connecting pulse on Resume, Not connected branch, Rename device | owner-confirmed | seen in the real window on R84, 2026-12-15 |
| Rotation grip on top, images end at the canvas edge, AGON artwork (R80); scoped preview dimming, image import frame (R78); effect changes R64-R74; Identify on the Devices page; "Missing a device?" on real devices (R76); standby/resume; untested-hardware dialog; AiO photos, darker Layout artwork, RAM at 15 frames; Synapse running without a false conflict | owner-confirmed | 2026-12-19 |

## Hardware status

Per device profile, generated from `hardwareStatus` in `profiles/**/*.json` (`python scripts/hardware_status.py`;
change the profile, never this table):

<!-- hardware-status:begin (generated by scripts/hardware_status.py from profiles; do not edit) -->
| Device | Driver | Status | Evidence |
|---|---|---|---|
| ADATA XPG RAM / module 1 (`xpg-ram-71`) | `lighting.auxiliary` | owner-confirmed | colors, R59; works in R88 |
| ADATA XPG RAM / module 2 (`xpg-ram-73`) | `lighting.auxiliary` | owner-confirmed | colors, R59; works in R88 |
| Gigabyte RTX 5080 AERO OC (`gigabyte-aero-5080`) | `lighting.auxiliary` | owner-confirmed | lights correctly with our output, 2026-12-19 |
| AOC AGON3 AG276QZD2 / rear light (`aoc-agon3-ag276qzd2`, opt-in) | `lighting.auxiliary` | owner-confirmed | one color over USB with G-Menu closed, R78; opt-in kept |
| RazerBasiliskV3 (`basilisk-0099`) | `lighting.peripherals` | owner-confirmed | R39, R58 |
| RoccatVulcan (`vulcan-307a`) | `lighting.peripherals` | owner-confirmed | dynamic effects seen 2026-12-07 on the installed build (PID 307A); also R58 |
| SteelSeriesApex3 (`apex3-161a`) | `lighting.peripherals` | owner-confirmed | keyboard red seen 2026-10-20 (V1 build); brightness fix since then not verified on hardware |
| RoccatKone (`kone-2e27`) | `lighting.peripherals` | owner-confirmed | live canvas seen 2026-12-07 on the installed build (after a reboot with the mouse plugged in) |
| AJAZZ AK35I V4 (`ajazz-ak35i-v4`) | `lighting.peripherals` | owner-confirmed | over the cable, R44 and 2026-12-07 |
| MSI MPG B850 EDGE TI WIFI (MS-7E62) (`msi-mpg-b850-edge-ti-wifi`) | `msi.gen1` | owner-confirmed | JARGB headers and IO shield, daily use |
| ASRock motherboards with Polychrome USB controller 01A2 (`asrock-polychrome-01a2`, opt-in) | `asrock.polychrome-usb` | not-tested | opt-in |
| 5 profiles, e.g. ASUS motherboards with Aura USB controller 18F3 (`asus-aura-18f3`, opt-in) | `asus.aura-usb` | not-tested | opt-in |
| 459 profiles, e.g. Gigabyte A520 AORUS ELITE (`gigabyte-a520-aorus-elite`, opt-in) | `gigabyte.fusion2-usb` | not-tested | opt-in |
| HP Omen 30L (hardware unverified) (`hp-omen-30l`, opt-in) | `hp.omen30l` | not-tested | opt-in; no owner of the PC |
| RoccatKone (`kone-2e2c`) | `lighting.peripherals` | not-tested |  |
| RoccatVulcan (`vulcan-3098`) | `lighting.peripherals` | not-tested | other Vulcan PID; owner has 307A |
| 75 profiles, e.g. MSI B840 GAMING PLUS WIFI (MS-7E57) (`msi-b840-gaming-plus-wifi`, opt-in) | `msi.gen1` | not-tested | opt-in, same protocol as MS-7E62 |
| 69 profiles, e.g. MSI MS-7C71 boards, e.g. MEG Z490 ACE (`mystic185-7c71`, opt-in) | `msi.mystic185` | not-tested | opt-in |
<!-- hardware-status:end -->

Other hardware checks (no profile of their own):

| Item | Status | Evidence |
|---|---|---|
| Phanteks M25 fans; Glacier One 360 (8 addresses, fans mirror 1-6) | owner-confirmed on hardware | test 2026-11-26 |
| Roccat Vulcan: USB port change keeps the setup | owner-confirmed | R58 |
| AK35I V4: no ROM fallback over the cable | owner-confirmed | 2026-12-07 |
| AK35I V4 live RGB over 2.4 GHz dongle | not possible with firmware V1.09 (static analysis) | `docs/AJAZZ_AK35I_V4_PROTOCOL.md` |
| AK35I V4 live RGB over Bluetooth | not analysed | `docs/AJAZZ_AK35I_V4_PROTOCOL.md` |
| AK35I V4 full key map on firmware 0109; long cable sessions | not checked | |
| AGON3 over DDC/CI | not built (firmware effects and two colors only) | `docs/AOC_AGON_LIGHTFX_PROTOCOL.md` |
| `asrock.polychrome-usb`: any real board, live frames not saved by the controller (inferred), red/green order, colors after standby or next to ASRock's software | not tested | `docs/ASROCK_POLYCHROME_USB_PROTOCOL.md` |
| `asus.aura-usb`: any real board, channel lookup (no real answers known), onboard LEDs stay lit, Gen2 strips, colors after standby or next to Armoury Crate | not tested |  |
| PawnIO 2.0.1 -> 2.2.0 upgrade; bundled PawnIO installer on a clean Windows | built, not tested | |
| GPU preview on Intel, OpenGL, Metal, Linux | not tested | RTX 5080, AMD and WARP tested |

## Not checked / unknown

| Item | Status |
|---|---|
| Desktop (MS-7E62) could not be switched on after a CachyOS live session, 2026-12-25 between about 18:05 and 18:57 (the PC's clock, and so its logs and commits, ran one hour slow until the evening: 17:05 to 17:57 there) | cause unknown. Reported by the owner: Linux shut down normally, then no reaction to the power button; it started again after mains off, power button held for 30 s and about 30 min of waiting. At the next Windows start the Hello PIN was unusable (`HelloForBusiness` 7002, 0xD0000225); no TPM warning or error logged. Owner: the RAM test was the session directly before the failure; earlier sessions with JARGB only caused no problem. Logs: Windows started normally at about 17:57, before the owner reported the RAM test as successful, and shut down at about 18:05; so there was probably one more Linux session after that report. Whether both used RAM access is not known. Review of our Linux code and of kernel 6.18's `i2c-piix4.c` (2026-12-26): no write outside 0x71/0x73, no save command, and ending our program cannot cut a transfer short. Not known: whether the kernel also signals the chipset's microcontroller (IMC) for each color block (`notify_imc`, bit 7 of register 0x40 at PCI 00:14.3; read-only check `sudo setpci -s 00:14.3 40.b`). Also not checked: the powered USB hub feeding the PC while it is off. The owner keeps RAM access on Linux enabled; recommended: no further RAM test there on this PC. In any later Linux session save `journalctl -k` before shutting down |
| PC powered off when the Kone (2E27) was plugged in, 2026-12-07 16:48 | cause unknown. Vulcan unplugged 16:48:32, Kone into the same port; power-off began ~2 s later (winlogon/SYSTEM, code 0x500ff = power-button pattern), no crash. Power button not touched, Swarm not installed. The Kone has a HID System Control collection; whether it or our first write after hotplug sent the power usage is not known. A reboot with the Kone plugged in was fine. Not reproduced 2026-12-07: one swap with output stopped and one with output running, PC stayed on both times; a pressed mouse button at the first plug-in is the remaining guess |
| Basilisk scroll-wheel failures (2026-11-30) | cause unknown; none during an 80 min pause of our output |
| Both layers hidden in the running R53 project | cause unknown |
| Synapse sets brightness 0 again on start, profile switch or resume | not measured (our 1 s refresh would mask it) |
| maxLeds 120 vs manual 240 per header | not checked (hardware test needs a GO) |
| IO shield LED count on MS-7E62 | not checked |
| JARGB2: every intermediate strip position | not checked individually |
| Conflict detection of interrupt-OUT, SMBus, bulk and occasional writers | not detected |
| SignalRgbLauncher restarts a killed SignalRgb.exe | not checked |
| LED counts of Enermax SquA, Corsair LT100, Asiahorse Matrix 360, OEM Prism 5 Pro, PowerColor 7800 XT Red Devil | not confirmed by makers |
| AiO fans chained vs mirrored (NZXT Kraken Core, Corsair Nautilus); Galahad II layout | guess |
| GPU preview: 2 window updates per mouse move, 30 fps while dragging | measured in a test harness, not fixed |
| `previewRunsAtThirtyFrames` | flaky under load |
| Service test `failingDeviceIsRetriedAlone` | intermittent in CI: failed twice (run 47831921661 and 2026-12-19) with "The device was not found by the last check" instead of the driver's error; seen locally once on 2026-12-20 with three test groups running side by side, passed alone right after; not fixed |
| Editor test SEGFAULT of 2026-11-27 | not reproduced |
| GPU preview setting | applies only after a restart; live switch not built |
| Fitted Effects view: a full-canvas-height image has its grip in the header band (it works there) | fit to source frames not built |
| Spread Orbit/Fireflies with glow 16 jump ~50 times in 300 frames; glow 16 blurs 200 particles into one area | measured, not shown to the owner |
| LED flicker below glow 16 | not checked |
| Lava Lamp with drift leaves the canvas (noted 2026-12-01) | not checked since |
| Foreground drawing (~15 ms per paint) redone on every mouse move | measured, not changed |
| Projects that embed an older SWAFAN definition get the import layers | not checked |
| Every drag action has a keyboard alternative; tooltips and disabled-action reasons reviewed systematically | not checked (UX redesign acceptance) |
| Old open tests: R28 replace prompt, R29 uninstall box, service log at rest, LEDKeeper2 stop flow, pipe access under other accounts | not checked |
| `msi.mystic185`: any real board, Gen2 strips, colors after standby or next to MSI Center | not tested |
| MSI 162-byte family (PIDs 1720/7B17/7B18/7B85/B926); PRO X870E-S / B850-S EVO WIFI (one source, no PID) | candidates, not checked |
| Exact Gigabyte board names in Linux `gigabyte-wmi.c` | idea, not checked |
| AiO sizes from one weak listing (GAMDIAS E2-240, Silent Loop 2 120/280, MSI 120R); Kraken 120 8+1 LEDs | guess |
| Part identities: DeepCool LE520/LE720 pump, XC7 RGB PRO block, ROG Strix LC fan, CoreLiquid pump, HAF 700 EVO front, CoolerOne Spire/Stealth | not confirmed |

## Waiting for a GO or a decision

- GPU setting without restart; fitted view including source frames; service stream without the temp-file round trip.
- SMBus/Super-I/O boards, older ASRock boards included (bus shared with RAM SPD). MSI 112/162 families stay out (no live
  per-LED output).
- CodeRabbit review of the commits after 372efed.
- Downscale the ~19 MB of hardware photos in the repo.
- More ARGB-header AiOs (ASUS TUF LC II, Gigabyte Waterforce II, Corsair Nautilus II: LED counts not found); USB AiOs need own drivers.
- Overlapping markers of the Thermaltake Riing Quad at low zoom.
- Service hint when every layer is hidden (black output).
- Installer: update check for PawnIO/app; DisplayVersion in the Apps entry. README screenshot is from R55.

## Planned

- A. More boards, only beyond doubt: the exact board in OpenRGB or SignalRGB, the protocol in both, no save/flash command.
- B. Compatibility list generated from the profiles (`docs/COMPATIBILITY.md`), to decide.
- C. Analysis assistant stages 1-3 (stage 0 is built and was extended 2026-12-27; `docs/ANALYSIS_ASSISTANT_PLAN.md`): ship USBPcap 1.5.4.0 unchanged; never use
  `ASUSAuraMBHal.Hal` (its controller search writes to SMBus); no trial writes.
- D. Deferred by the owner: AK35I still frame on the keyboard, charge measurement, letter to AJAZZ; live JRGB; power
  warning; GitLab mirror.
- E. Linux support (experimental). The GPU preview needs no rewrite (QRhiWidget defaults to OpenGL off Windows; shaders carry
  GLSL and SPIR-V). Work: 49 `Q_OS_WIN` sites in 13 files and the WIN32-only CMake parts (service, WinUSB,
  device and power events, vendor-suite checks). State 2026-12-25:
  the CI job `linux` (Ubuntu 24.04, Qt 6.8.3) passes its CTest suites, builds the tar.gz
  (`scripts/package_linux.py`: Qt and license texts inside, `install.sh` per user with a udev rule through sudo,
  `uninstall.sh`), installs and removes it, and opens the window in an Arch container. That package also opened its window on
  CachyOS (ThinkPad T570, Wayland and XWayland). The Windows job passes with the same changes. First hardware
  test (owner, CachyOS live system, 2026-12-25): fans, strips and AiO on JARGB, I/O shield, Razer mouse and keyboard
  worked; RAM did not (no Linux SMBus access then). Desktop KDE, keyboard AK35I. Not recorded: whether access came from
  the udev rule or from root. Second test (owner, 2026-12-25): RAM over `i2c-dev` (`install.sh --ram`) works, the menu bar
  is there, no conflict dialog at start. Not recorded: whether the RAM test followed a cold boot (modules at 0x71/0x73).
  GPU: not detected and shows a color of its own. Cause: `AeroBackend` loads the Windows library `nvapi64`; there is no
  Linux path. Possible path, not built: `i2c-dev` on NVIDIA's kernel adapter. Its driver passes plain I2C transfers
  (`nv-i2c.c`), and OpenRGB lists this card (2C02, 1458:4179, address 0x75) with the same handshake. Inferred, to check
  on the PC: NVAPI port 1 is "NVIDIA i2c adapter 1".
  Review 2026-12-26, built and passing its CTest suites in CI, not tested on hardware: hidapi calls are locked (two threads could free its error
  text twice and crash the program), and the program notices replugged HID devices and the end of standby
  (`src/platform/SystemEventsLinux.cpp`, a check every 2 s; a replug also repeats the RAM identity check). Known limit:
  `/dev/hidrawN` numbers change between starts, so a saved device can be reported as found at another USB port.
  Missing a device? on Linux lists no memory modules and no graphics card names (built 2026-12-27, tested in CI only).
  Not there: service, GPU, AGON, conflict check, WebP import
  (not needed on Linux, owner 2026-12-23). `release.yml` does not build the Linux package.

## Known limits (deliberate)

- Port change is followed by the editor only; an identical, unassigned device may take over an unplugged one's setup.
- Library cache trusts same size and mtime for other programs' changes; saving one part rereads the folder (~0.3 s at 500 files); a variant forked
  on reopen has no `baseId`.
- AK35I ACK read has no timeout (hidapi offers none; the service abandons a hung worker after 1 s).
- Module interface 1.1: an older module DLL is refused and blocks all output; the installer replaces the whole folder.
- More than ~4 CPU-rendered layers lower the service frame rate (render 8.5 ms for 1 layer, 29 ms for 4; tick 33 ms).
- Codex jobs: `build/session-tools/small` (`run.sh`); its sandbox cannot clone over HTTPS, fetch sources first.

## Recent builds

| Build | Content |
|---|---|
| R89 | Notice about connected lighting hardware without a usable profile; **Missing a device?** names OpenRGB models for unknown IDs and lists USB devices without HID, graphics cards and (Windows) memory |
| R88 | Linux: hidapi calls locked, replug and standby noticed, no `hidapi-libusb` fallback; Windows: no functional change intended |
| R87 | One naming scheme for shipped parts; Linux: first package after the owner's hardware test (menu bar in the window, no empty conflict dialog, RAM over i2c-dev); shorter RAM hint on Windows |
| R86 | Component Editor: SHAPE arranges only the selected LEDs when two or more are selected |
| R85 | Component Editor: the drawn strip follows the LED addresses, LEDs snap to other LEDs while dragging; boards of 2026-12-19 (Gigabyte, MSI 185, ASUS, ASRock), HP Omen 30L opt-in |
| R84 | Devices page layout: hardware actions in the title row, output buttons as the list's footer, Connector settings beside the connector name |
| R83 | Devices page: Connecting at once on Resume (pulsing dot), Pause/Resume selected, Not connected branch, connector details no longer clipped |
| R82 | Devices page: one list with one action bar (Pause, Resume, Identify, More) in service and portable mode, drawn status symbols, Conflict, Rename device, clearer rotate cursor |
| R81 | Each picture's PNG encoded once: a save for the service stream took ~350 ms with the owner's photo, now 11 ms (owner: smooth) |
| R80 | Images stop wrapping; rotation grip on top; AGON artwork smaller; switch `LIGHTING_EVENT_PROFILE=<file>` (`src/EventProfiler.h`) |
| R79 | Image gestures stay on the GPU path; preview list shows device names |
| R78 | Untested standalone devices placed after the opt-in (AGON); preview scope dims; image import frame |
| R77 | AOC AGON3 WinUSB driver |
| R75-R76 | Missing-device assistant stage 0 (reads only); AK35I: an unanswered command is never overwritten |
| R62-R74 | GPU preview (on by default since R62), particle glow, Starfield, "Limit source to its frame" |
| older | `git log`; first release `v0.1.0` (`docs/RELEASE_NOTES_0.1.0.md`) |
