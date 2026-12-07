# Continue here - state 2026-12-07

Current state, rules and open points only. The full build diary is in git (`git log -p -- CONTINUE.md`, before the
commit "docs: CONTINUE.md rewritten" of 2026-12-07).

## State

- Branch: `master` only (owner rule 2026-12-04: no feature branches or worktrees). Last build **R81**
  (`Downloads\LightingStudio-local-r81.zip`, build ID `GS-06-R81`), pushed up to `f70c64c`.
- Build `build\r36-build.cmd`, tests `build\r36-ctest.cmd`: 24 CTest suites, all green for R81.
- Package: bump `studioBuildId` in `src/editor/LightingWindow.cpp`, then `python -I scripts/package_release.py
  --runtime build/r36/Release --archive <Downloads zip> --folder LightingStudio-rNN --no-checksum`.
- The owner runs the installed service; the editor streams every edit to it (`ServicePanel`, every 80 ms).

## Rules (owner)

- Never lie: "works/fixed" only when the owner or a test of the real behavior confirmed it.
- Delivery is a ZIP in Downloads. Push, PR or release only with the owner's OK.
- No AI attribution lines in commits or PRs. Never commit `scripts/boot_cpu_trace.ps1`.
- Colors and icons alone do not justify a build; they wait for the next major build.
- Never stop vendor suites (macros must keep working). Opening windows (measurement programs) needs the owner's OK.
- No firmware flash, no hardware writes and no trial writes to identify a controller without a GO.
- Only boards that play our effects live are in scope (2026-12-02). Untested hardware ships behind
  File > Untested hardware... with a warning and a no-liability text (2026-12-03).
- Platform-specific code goes behind interfaces (CLAUDE.md, AGENTS.md; 2026-12-07).
- After code changes: `graphify update .`.

## Open checks by the owner

| Item | Status | Evidence |
|---|---|---|
| Rotation grip always on top, also in the header band (R80) | tested (`rotationGripReachableOnTop`) | not seen in the real window |
| Images end at the canvas edge, drifting images still wrap (R80) | tested (`limitToFrameForParticles`) | not seen |
| AGON artwork 3x2.5 (R80) | tested (`productPhotosByCategory`) | not seen |
| Preview scope dims foreign LEDs (R78) | tested (`scopedPreviewDimsForeignLeds`) | not seen |
| Image import frame follows the image ratio (R78) | tested (`imageImportAndCrop`) | not seen |
| "Missing a device?" lists every USB HID device (R76) | tested (`missingDeviceAssistantReadsOnly`) | not run on real devices |
| Untested-hardware dialog | tested (`untestedHardwareNeedsOptIn`), offscreen only | not seen |
| Standby/resume, Device actions, AiO photos, darker Layout artwork, RAM at 15 frames | built | not confirmed |
| Effect changes R64-R74 (Frame shape, glow, Starfield spiral, particle spread, GPU overview) | built | not seen in the app |
| Identify on the redesigned Devices page | built | not qualified on hardware |
| Synapse running without a false conflict | not checked | |

## Hardware status

| Device | Status | Evidence |
|---|---|---|
| MSI MPG B850 EDGE TI WIFI (MS-7E62): JARGB headers, IO shield | owner-confirmed on hardware | daily use |
| Phanteks M25 fans; Glacier One 360 (8 addresses, fans mirror 1-6) | owner-confirmed on hardware | test 2026-11-26 |
| Razer Basilisk V3 (brightness 255; Synapse brightness off) | owner-confirmed on hardware | R39, R58 |
| Roccat Vulcan; USB port change keeps the setup | owner-confirmed on hardware | R58 |
| XPG RAM, 2 modules (PawnIO) | owner-confirmed (colors) | R59 |
| AJAZZ AK35I V4 over cable | owner-confirmed; no ROM fallback seen | R44, 2026-12-07 |
| AK35I V4 live RGB over 2.4 GHz dongle | not possible with firmware V1.09 (static analysis) | `docs/AJAZZ_AK35I_V4_PROTOCOL.md` |
| AK35I V4 live RGB over Bluetooth | not analysed | `docs/AJAZZ_AK35I_V4_PROTOCOL.md` |
| AOC AGON3 rear light over USB (one color, G-Menu closed) | owner-confirmed; profile still flagged untested | R78 |
| AGON3 over DDC/CI | not built (firmware effects and two colors only) | `docs/AOC_AGON_LIGHTFX_PROTOCOL.md` |
| 75 further msi.gen1 boards | built, not tested (opt-in) | R59 |
| Gigabyte Fusion2 USB, 4 boards | built, not tested (opt-in) | merged 2026-12-04 |
| HP Omen 30L | built, not tested (no opt-in flag) | |
| Gigabyte Aero 5080 GPU logo | not checked | in the owner's project |
| ASRock Polychrome | hidden (no direct path) | 2026-12-02 |
| ASUS Aura USB (profile per controller, approved in principle) | not built | needs own module, plan and GO |
| PawnIO 2.0.1 -> 2.2.0 upgrade; bundled PawnIO installer on a clean Windows | built, not tested | |
| Roccat Kone Aimo, SteelSeries Apex 3 | built, not tested | |
| AK35I V4 full key map on firmware 0109; long cable sessions | not checked | |
| GPU preview on Intel, OpenGL, Metal, Linux | not tested | RTX 5080, AMD and WARP tested |

## Not checked / unknown

| Item | Status |
|---|---|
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
| MSI 162-byte family (PIDs 1720/7B17/7B18/7B85/B926); PRO X870E-S / B850-S EVO WIFI (one source, no PID) | candidates, not checked |
| Exact Gigabyte board names in Linux `gigabyte-wmi.c` | idea, not checked |
| AiO sizes from one weak listing (GAMDIAS E2-240, Silent Loop 2 120/280, MSI 120R); Kraken 120 8+1 LEDs | guess |
| Part identities: DeepCool LE520/LE720 pump, XC7 RGB PRO block, ROG Strix LC fan, CoreLiquid pump, HAF 700 EVO front, CoolerOne Spire/Stealth | not confirmed |

## Waiting for a GO or a decision

- GPU setting without restart; fitted view including source frames; service stream without the temp-file round trip.
- Devices page rebuild (one list, one action bar, status symbols), stopping a single device, output states in the
  portable editor, one name per device.
- Status symbol colors (owner: Running #22C55E, Stopped #EF4444, Conflict #EAB308, Paused #60A5FA) and the rotate cursor:
  next major build.
- SMBus/Super-I/O boards (bus shared with RAM SPD). MSI 112/162/185 families stay out (no read-only way to tell them apart).
- CodeRabbit review of the commits after 372efed.
- Downscale the ~19 MB of hardware photos in the repo.
- More ARGB-header AiOs (ASUS TUF LC II, Gigabyte Waterforce II, Corsair Nautilus II: LED counts not found); USB AiOs need own drivers.
- Overlapping markers of the Thermaltake Riing Quad at low zoom.
- Service hint when every layer is hidden (black output).
- Installer: update check for PawnIO/app; DisplayVersion in the Apps entry. README screenshot is from R55.

## Planned

- A. More boards, only beyond doubt: the exact board in OpenRGB or SignalRGB, the protocol in both, no save/flash command.
- B. Compatibility list generated from the profiles (`docs/COMPATIBILITY.md`), to decide.
- C. Analysis assistant stages 1-3 (`docs/ANALYSIS_ASSISTANT_PLAN.md`): ship USBPcap 1.5.4.0 unchanged; never use
  `ASUSAuraMBHal.Hal` (its controller search writes to SMBus); no trial writes.
- D. Deferred by the owner: AK35I still frame on the keyboard, charge measurement, letter to AJAZZ; live JRGB; power
  warning; GitLab mirror.
- E. Linux support (later). The GPU preview needs no rewrite (QRhiWidget defaults to OpenGL off Windows; shaders carry
  GLSL and SPIR-V). Work: 55 `Q_OS_WIN` sites in 14 files and the WIN32-only CMake parts (service, WinUSB,
  PawnIO/SMBus, device and power events, vendor-suite checks). Add a Linux CI build when it starts. Never built on Linux.

## Known limits (deliberate)

- Port change is followed by the editor only; an identical, unassigned device may take over an unplugged one's setup.
- Library cache trusts same size and mtime; saving one part rereads the folder (~0.3 s at 500 files); a variant forked
  on reopen has no `baseId`.
- AK35I ACK read has no timeout (hidapi offers none; the service abandons a hung worker after 1 s).
- Module interface 1.1: an older module DLL is refused and blocks all output; the installer replaces the whole folder.
- More than ~4 CPU-rendered layers lower the service frame rate (render 8.5 ms for 1 layer, 29 ms for 4; tick 33 ms).
- Leftover folder `../msi-mystic-light-gigabyte` (no git repository; merged 2026-12-04).
- Codex jobs: `build/session-tools/small` (`run.sh`); its sandbox cannot clone over HTTPS, fetch sources first.

## Recent builds

| Build | Content |
|---|---|
| R81 | Each picture's PNG encoded once: a save for the service stream took ~350 ms with the owner's photo, now 11 ms (owner: smooth) |
| R80 | Images stop wrapping; rotation grip on top; AGON artwork smaller; switch `LIGHTING_EVENT_PROFILE=<file>` (`src/EventProfiler.h`) |
| R79 | Image gestures stay on the GPU path; preview list shows device names |
| R78 | Untested standalone devices placed after the opt-in (AGON); preview scope dims; image import frame |
| R77 | AOC AGON3 WinUSB driver |
| R75-R76 | Missing-device assistant stage 0 (reads only); AK35I: an unanswered command is never overwritten |
| R62-R74 | GPU preview (on by default since R62), particle glow, Starfield, "Limit source to its frame" |
| older | `git log`; first release `v0.1.0` (`docs/RELEASE_NOTES_0.1.0.md`) |
