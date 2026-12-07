# Continue here - state 2026-12-01

Only current state and open points. Finished work lives in the git history (this file was cut down
on 2026-11-19; earlier entries are in `git log -p -- CONTINUE.md`). Read "Start here" first; the build
sections below it are history.

## State 2026-12-04 (supersedes branch and worktree notes below)

- One branch: everything is on `master` (owner, 2026-12-04: no more feature branches). `feat/gpu-preview`, PR #10's
  branch and the asus/inventory/gigabyte worktrees are merged and removed; the old V1 lines live on as tags
  `archive/worktree-lighting-studio` and `archive/worktree-v1-skeleton`. CI on master green (run 47351668674).
- Gigabyte Fusion2 (4 boards) merged behind the untested-hardware opt-in; 24/24 suites green; never on hardware.
- Codex board analyses merged as unreviewed docs. Missing-hardware issue form added; USBPcap filter checked (plan §6).
- Codex jobs: `build/session-tools/small` (run.sh <worktree|main> <job>, queue2.sh). Codex sandbox cannot clone over
  HTTPS (schannel SEC_E_NO_CREDENTIALS): fetch sources first, then run the job offline.
- 2026-12-06: AK35I V4 firmware teardown finished (static): opcode 0b is RAM-only but has no free colours; the ~2 s
  FF phases are explained by a SET overwriting an unhandled 04 02. Driver now re-reads a 00 answer instead of
  sending a new SET (test `unansweredCommandIsNeverOverwritten`). Owner wired test 2026-12-07 (R80/R81 era): no
  noticeable fallback to the ROM colour scheme while on the cable. Duration and 2.4 GHz/Bluetooth not covered.
- 2026-12-06: static ASUS HAL analysis done (Ghidra only, nothing executed): its controller search writes to SMBus,
  so the assistant never uses `ASUSAuraMBHal.Hal` (`docs/ANALYSIS_ASSISTANT_PLAN.md` section 2). Owner GO for
  analysis-assistant stage 0 (reads only, no tools): built locally (Devices > "Missing a device?", tests
  `missingDeviceAssistantReadsOnly`, `reportDescriptor`; 24/24 CTest), delivered as
  `Downloads\LightingStudio-local-r75.zip` (GS-06-R75, also holds the AJAZZ fix 8d988a4); owner screenshot showed the usage-page filter
  hid the Razer Basilisk V3 -> R76 `Downloads\LightingStudio-local-r76.zip` lists every USB HID device,
  not run on real devices.
- 2026-12-06: AOC AGON3 Light FX (05F6:AC37) statically analysed from G-Menu: ENE controller on WinUSB MI_00,
  one colour, 10-byte frame to register 0xE9E0 (`docs/AOC_AGON_LIGHTFX_PROTOCOL.md`). R77 adds an untested WinUSB
  driver (`Downloads\LightingStudio-local-r77.zip`); the first send happens only when the owner enables it in Untested
  hardware with G-Menu closed. Not run on the monitor. Decompiles are local only in `build/research/gmenu-ene/`.
  Owner USB capture: G-Menu sends only "leave software mode", colour goes over DDC/CI (`SupUsbDDC:false`); the DDC
  interface is firmware effects + two colours, no per-LED control (doc section "Display-cable path"). R78
  (`Downloads\LightingStudio-local-r78.zip`): untested standalone devices are placed after the opt-in (R77 could not
  place the AGON at all). Owner R78 test 2026-12-07: colour changes on the monitor over USB (one colour for the ring, G-Menu closed); it first stayed absent because Windows had dropped the monitor's USB link until replugged. In no ZIP (cosmetic, waits for the next major build): category Monitors with the owner's photo `monitor_rgb_fv`, 3x2.5 housing (was 12x10, owner: too large for one LED), LED in the ring centre. After R78, in no ZIP: the opt-in warning, README and
  HARDWARE_MODULES say that untested standalone devices receive data once detected (boards still only after attaching). OpenRGB #5046 (AG276QZD) has no solution either.
- PawnIO 2.0.1 -> 2.2.0 upgrade stays marked untested (owner).
- 2026-12-07 (in no ZIP, owner GO): preview list shows navigator names (97e4e4f, pushed). Image drag/turn was sluggish
  (owner, 830x1200 image + Lava Lamp): gestures left the GPU path and the canvas also rendered a full processor picture
  per paint. Now gestures stay on the GPU (LED colors from the uncommitted state); measured with `build/gpu-measure/drag.cpp`
  in a window (10 fans, RTX 5080): 198 -> 119-143 % of a core, noisy. Remaining: ~15 ms per paint for the foreground
  (component photos, LED rings, handles), redrawn on every mouse move; not changed. R79 (`Downloads\LightingStudio-local-r79.zip`):
  owner: drag/turn still very jerky; a grip that moves below the frame is confusing. After R79, in no ZIP: the rotation grip
  always stays on top; the fitted Effects view leaves 85 px above the canvas and grips in the header band are drawn and take
  clicks (test `rotationGripReachableOnTop`, red without the fit margin; the header-band click part was not run red).
  Pushed (0456595). Measured with the owner's project (`drag.cpp <project>`, copy, window 2500x1330, no hardware output):
  GPU drag/turn 43-45 fps, 145 % of a core, main thread 73 %, 11.5-12.3 ms drawing per frame (CPU path 46 fps,
  210 %). The owner's image fills the full canvas height (267x400) but Effects fit uses layoutBounds (358 high), so the
  fitted grip sits at y=13 in the header band (turning there works, -30 degrees measured). Owner video IMG_7619 (preview
  and all devices stopped, GPU on): readout 11-14 fps, 10-11 ms, CPU 83-114 % while dragging, so live output is not the
  cause. Measured with play stopped (NOPLAY=1): GPU path exactly 30.0 fps at 15-18 ms, CPU path 45-52 fps. Guess, not
  checked: the GPU surface presentation waits on vsync (twice per frame). Owner video IMG_7621 (snapping, GPU, preview
  and output off): 14-26 fps at 7.5-8.8 ms, CPU 94-138 %, once 53 fps; so most of each ~50 ms frame is outside the canvas
  drawing and only in the real app (harness: 46-52 fps). Owner GO: measurement switch `LIGHTING_EVENT_PROFILE=<file>`
  (src/EventProfiler.h, per-second busiest event deliveries). Harness run with it: GPU on gives 2 UpdateRequests per
  mouse move (58/s, ~6 ms each outside paint); canvas paint alone 17-18 ms per frame. Owner decision: images do not
  wrap at the canvas edge (drifting images still do). R80 (`Downloads\LightingStudio-local-r80.zip`) carries both plus
  the grip and AGON size changes (pushed da541de). Owner R80 profile (Desktop\drag-profile.txt, GPU on at t=89 s):
  an unnamed QTimer took ~1000 ms per 1.3 s while dragging, GPU on or off: ServicePanel streams the edited project to
  the installed service every 80 ms by saving it on the main thread, and every save re-encoded the 832x1248 photo as
  PNG (335-385 ms per save measured with the owner's project). Fix 1 (owner GO): PNG bytes cached per picture by
  QImage::cacheKey(); save of the owner's project 335 ms -> 11 ms after the first (test savedPicturesFollowPixelEdits,
  red with a wrong key). R81 (`Downloads\LightingStudio-local-r81.zip`), not seen in the real app. Open: at t=97 s the
  profile showed no QRhiWidget paint although GPU was on (CPU drawing?); the file round trip of the stream remains.

## Next session - state 2026-12-01 00:25

1. Unpushed, push needs the owner's OK: `653fc81` (R61), `042a25d` and this commit. Pushed: `bd4936c` (R60). PR #10 title
   and text describe R58. The owner runs R61.
2. GPU preview (owner GO for stage 1, own branch, not started): (1) GPU surface in the Effects canvas, two patterns, CPU
   fallback, switch in Settings; (2) LED points on the GPU, static layer for labels, frames, photos and numbers, Layout
   canvas; (3) all patterns, masks, blend modes, warp, trails, each compared with the CPU image; (4) shapes, particles,
   images, then default. Measured reasons under R61. Prototype: `build/gpu-prototype` (ignored by git), run only with the
   owner's OK because it opens windows. Qt Shader Tools 6.8.3 installed; Vulkan headers missing. The row threads of R60 cost
   more CPU than they save; remove them with the CPU fallback. No ZIP before a stage is measurably better.
   Stage 1 also gets a performance readout (owner, 2026-12-01): small gray text beside the preview status in the status
   bar, e.g. `30 fps, 6.1 ms, CPU 93 %, GPU off` (frames drawn, time per frame, editor process CPU with 100 % = one core,
   drawing path); switch in Settings, off by default, updated once a second, never an overlay on the canvas.
   Stage 1 built on `feat/gpu-preview` (local): Pinwheel and Lava Lamp, several layers, warp, screen resolution, very
   similar instead of identical (owner, 2026-12-01). Pictures compared without a window on RTX 5080, AMD Radeon (Ryzen 9950X)
   and WARP. Window, canvas 1813x883 at 125 %, 30 frames, Lava Lamp + Pinwheel with warp, 10 fans, Codex running (09:33):
   without components CPU 162 %, GPU 3 % of a core; with components 178 and 104 %. Repeated shorter: 159 and 6 %. Wheel,
   click and drag behave the same. The 104 % are the CPU painting components and labels: stage 2.
   Not done: owner's check, Intel, painted masks and blend modes, CI run, clean-folder ZIP, removing the row threads.
   `previewRunsAtThirtyFrames` is flaky while Codex runs: full runs failed 1 of 3 with the old code, 4 of 5 with the GPU core, then 1 of 1 passed.
   Lava Lamp with drift leaves the canvas (old code too, like issue #8). Measurement program: `build/gpu-measure` (ignored).
   Stage 2 built and measured in a window (2026-12-01 10:55-11:00, Codex idle, processor cycles, 30 frames, canvas 1813x883,
   10 fans): Effects with components 191 -> 3.8 % of a core, Layout 185 -> 2.6 %, without components 167 -> 2.0 %; with Plasma
   (picture still from the CPU and its row threads) 207 -> 132 and 212 -> 130 %. Single runs, test project. Pictures differ
   by more than 8/255 on at most 0.5 % of the pixels; click, drag, wheel equal. Still CPU: gestures, mask editing, one channel,
   separate hardware preview. Next: stage 3 (other patterns, masks, blend modes), then the row threads go.
   `previewRunsAtThirtyFrames` without Codex: 12 of 12 full runs red, old (423a6c5) and new both 35.3 frames while dragging;
   cause unknown, not the GPU work. Test unchanged.
   Stage 3 built (cbba631, 67f484b): Static Color, all gradients and patterns, masks, blend modes, groups, trails; 168 picture
   cases pass on RTX 5080, AMD Radeon and WARP. Window 2026-12-01 12:0x, same test project: Plasma + Pinwheel Effects 198 -> 4.9 %,
   Layout 204 -> 5.1 %; three layers with masks, Screen/Overlay and trails 345 % at 8.6 fps -> 6.0 % at 30.2 fps; on
   QT_D3D_ADAPTER_INDEX=1 (AMD) 3.5-4.3 %. With a Star (picture from the CPU) 198 -> 120 %. Single runs.
   Row threads: the earlier claim that they cost more CPU than they save is NOT confirmed. Picture alone, 3 rounds, twice: Plasma
   28 ms / 26-27 ms processor without, 4.5 / 17 with; Star+Plasma+Pinwheel 40 / 39 without, 8.3 / 29 with. In the window without
   them 15.5 fps at 121 % instead of 30.3 at 198 (CPU), 26.5 at 87 instead of 30.3 at 120 (GPU). Why one thread is that much
   slower is unknown; identical settings (helpers 3 and -1) differ by about 10 %. Owner 2026-12-01: keep them.
   Stage 4 built, not run in a window: shapes, particles, images, Paint (and the two gradient cases refused before) come as a
   picture of that layer from the processor into 16 texture slots; warp, intensity, image hue, masks, blending on the GPU. No
   formulas for them, because they cost little (picture 640x400, no window, default settings): shapes 0.04-0.09 ms, image 0.13,
   particles 0.3-0.4, Fireworks 4.9; corner cases 400 particles of size 20: 9-14 ms, Fireworks 36. The LED colors draw the
   same layer a second time (until the next paragraph). 284 picture cases pass on WARP, RTX 5080 and AMD. Still
   untested: Intel, CI, the owner's project.
   Window 2026-12-01 14:30 (owner GO), same test project, first run: Star+Plasma+Pinwheel Effects 196 -> 7 % of a core, but
   Star+Heart+Rain+Plasma 185 -> 66, Fireworks+Plasma 15 fps at 115 %, Image with hue+Plasma 98 %. Cause, old code: a source as
   large as the canvas was drawn in nine wrapped tiles because of the particle radius, images too; and LED colors drew it again.
   Fixed: particles outside a tile are skipped, no margin for other sources, one shared picture per frame (SharedSources), warp,
   hue and intensity of these sources only at the LED points (image hue 10 -> 0.1 ms, the service gains too). 1824 cases
   (19 sources, 24 settings, 4 times, picture and 401 points) byte-identical to before. Second run, all 30.3 fps: 6.6, 11.2, 41.7
   (Fireworks, CPU only 18 fps), 8.1 %, Layout 4.3 %; AMD 6.2, 12.2, 41.3, 8.3 %. The CPU path varies between 196 and 256 % with
   old and new code. Pictures differ by more than 8/255 on at most 1.4 % of the pixels.
   R62: on by default. ZIP `Downloads\LightingStudio-local-r62.zip` (SHA-256 c9a42592...6b54; CRC, executables and modules equal
   the build, build ID). The GPU preview ran with only the DLLs of the ZIP (measurement program, clean folder). Owner 15:27: runs
   (DNA in the canvas, readout 31 fps, 0.8 ms, CPU 6 %, GPU on). After R62, not packaged: readout left of "Preview: ...", Settings
   last in the File menu (owner request). R62 drew the overview (zoomed in, lower right) once a second: owner saw a slide
   show. R63: a second small GpuSurface draws it with every frame, no processor picture; +0.3 % of a core, compared with the CPU
   overview in windows never shown (at most 0.9 % of the pixels off by more than 24), not seen on a screen. Owner's R62 canvas on
   the left monitor (60 Hz): 30.3 visible changes a second, gaps 16-50 ms, at most 70; sampling at 60 Hz. The red
   `previewRunsAtThirtyFrames` was Windows' coarse timer for processes without a visible window; the test opts out (7626291).
   ZIP `Downloads\LightingStudio-local-r63.zip` (GS-06-R63).
   `previewRunsAtThirtyFrames` red again (23/24), green twice in other runs of the day.
3. Codex 2026-12-01 13:50 (owner): small targeted jobs with Ponytail and TokenEconomizer, `build/session-tools/small` (run.sh,
   queue.sh). First job 0.53 M tokens instead of 6-19 M. Gigabyte module finished and committed in its worktree (56f6845), 24/24
   tests; Codex had inverted the color order to satisfy two wrong test rows, corrected here against OpenRGB SetStripColors. cx_q3,
   q4, q6 are covered by OTHER_BOARD_VENDORS.md (q5 is complete); ASUS has no qualified board (SMBIOS manufacturer Unknown).
   Before: queue ran one by one 08:30-10:08, stopped at the usage limit (again from 13:30). Finished, unreviewed:
   inventory (cd47270), ASUS (8af47cd). Cut off: other vendors (9914d55, cx_q5). Not started: cx_q4, cx_q3, cx_q6. Prompts and
   scripts: `build/session-tools` (also the Gigabyte brief `cx_giga*.md`). Continuing needs the owner's OK. Then: finish the
   Gigabyte module (tests exist, uncommitted in its worktree), ASUS, the rest; every result is reviewed here.
4. Owner checks open: standby, Device actions, AiO photos, Synapse without a false conflict, darker Layout artwork, RAM at
   15 frames, keyboard by cable (AK35I dropouts), scroll wheel (fine so far).
5. Owner decisions open: one Devices list with one action bar (status symbols go with it), stopping a single device, output
   states in the portable editor, SMBus and Super I/O boards after the analysis, CodeRabbit review of newer commits.
6. Worktrees perf and boards removed 2026-12-01 (owner OK); their branches and the worktrees asus, gigabyte, inventory stay.

## Start here - state 2026-11-30

Branch `feat/lighting-studio-ux-redesign`, PR #10 (draft). GitHub
holds the branch up to `bd4936c`; later commits are local. PR title and text describe R58;
all CodeRabbit threads are closed. Working tree clean except the owner's untracked
`scripts/boot_cpu_trace.ps1` (never commit it). Build: `build\r36-build.cmd`; tests: `build\r36-ctest.cmd` (23 tests,
all green for R61). Last ZIP: `Downloads\LightingStudio-local-r74.zip` (GS-06-R74): particles cover the whole canvas without "Limit source to its frame" (Rain/Fireflies flow and wrap, the others spread on a round 755 field from the frame center), new particle frames are 120 x 120, spread Starfield has brighter far stars (owner chose variant C). Measured with glow 16 on the 48-LED ring test: spread Orbit and Fireflies still jump about 50 times in 300 frames (Rain/Starfield 0, Burst 18); not yet shown to the owner. R73: CodeRabbit fixes: images are always cut to their frame, so their option row is checked and greyed out (owner); the Starfield spiral reaches its full turn at the frame side also towards a corner; the light pass rebuilds its targets after a failed resize. R72: "Limit source to its frame" for particles and images too, as a row under Blend mode, general tooltip (owner choices after the Impeccable critique `.impeccable/critique/2026-12-02T15-55-27Z__src-editor-lightingwindow-cpp.md`); limited glow is drawn by the processor. R71: Starfield Spiral parameter (schema 28, owner design 2026-12-02: start 20 deg + spiral 90 = exit 110 deg at the frame side) and hard stars no longer cut at a turned frame edge (owner video); comparison sheet `Downloads\starfield-spiral-vergleich.png`, not seen in the app. R70: glow 0 -> 1 without a jump (core 0.5 of the radius, tail grows to glow 8, Burst colors random; owner "viel besser" on a rendered sheet, not seen in the app). R69: glow cores keep the exact palette color (red stars were pink, owner 2026-12-02). Open: glow default 16 blurs 200 particles into one area; no LED flicker test below glow 16. R65: shape Frame replaces Fan (same points as Ring), owner request. R64: a reshaped strip (NV5, category PSU shrouds) showed the generic SVG symbol, bent Strips a stretched SVG; both use the strip tiles now (`bentStripsStayStrips`; not seen in the owner\'s editor).
The installer deletes the modules folder before copying, so module interface 1.1 cannot meet an old DLL.

Done 2026-11-28 (details in the sections below and in `git log`):
- Vendor catalog: 193 SignalRGB-derived profiles shipped as `components/*.json`, owner-verified categories,
  no run-time SignalRGB read, 256 cap counts only project/library definitions.
- Component Editor: one wiring chain per ring, "Shared links" switch in the legend, "New component…"
  button in the Attach dialog, Material Symbols tool icons (Apache-2.0, THIRD_PARTY_NOTICES).
- Hotplug: WM_DEVICECHANGE rescans hardware, unplugged devices leave the canvas.
- One library file per product (plan `docs/superpowers/plans/2026-11-28-one-file-per-hardware.md`):
  placement variants live in the project (`baseId`), "Remove copies…", cached component folder.
- Owner photos: every one of the 212 built-ins shows a photo (`assets/hardware/photos/*_fv.png`);
  EZDIY-FAB ATX Connector is a Cable; only strip-like categories draw a row of LEDs as a strip.
- AK35I V4 keyboard research (`docs/AJAZZ_AK35I_V4_PROTOCOL.md`): no live RGB over 2.4 GHz/BT; the last
  USB frame is not kept after unplugging; built-in effects never animate the stored per-key table; the
  table survives effect switches; flash write budget for the table (explicit action only, well below
  one write per day). Hardware reference from FCC photos (V3 MAX, not V4).
- Global rule added for all projects (`~/.claude/CLAUDE.md` and `~/.codex/AGENTS.md`, Rule Zero 9):
  read and analyse every supplied source completely.

Owner-confirmed on R50 (2026-11-29): project opened, saved and "Remove copies…" done; the component folder
is empty and every placed part comes from the shipped catalog. Keyboard unplug/replug: live output resumes
by itself.

Owner-confirmed (2026-11-30): photos in the Layout canvas, Gradient Pinwheel with a speed (issue #8), search
lens at 125 %, Attach dialog speed on its first opening all work. Defects the owner found in R53 are fixed in
"After R53"; more may follow.

Artwork cleanup after R51 (owner decision 2026-11-29, commit 9091118, packaged in R52): third-party fan drawing,
its CC BY notice and Help > Artwork credits removed; unused ice banner removed; metadata chunks (C2PA,
tIME) stripped from the tracked PNGs, pixel data unchanged. Older commits still hold the originals.
Material Symbols tool icons stay (Apache-2.0 notice required).

Board scope rule (owner 2026-12-02): only boards that can play our effects live are supported; boards with only
built-in effects are out of scope (vendor software covers them). Done the same day: `lenovo.motherboard` removed
(native only, USB zones not addressable per OpenRGB #2999); ASRock Polychrome profile moved to
`modules/asrock-polychrome/` and no longer shipped until a Direct path exists (owner: "vorerst ausblenden"); HP Omen
30L kept (one live color per zone counts as live). Flash-persistence research for ASRock/EVGA/Lenovo: OpenRGB
`Commit()` (0x12) exists but is never called and SignalRGB streams ASRock without a save command, so plain ASRock
writes are probably volatile (inference, unproven); EVGA ACX30 "saves with each update" stays the original author's
unrefuted claim. Applies to the Codex board inventory too: native-only families are out of scope, not deferred.

Next session (owner 2026-12-02, "für morgen"):
A. Add support for other boards, but only where it is beyond doubt (live-capable, see the scope rule above). Proposed
   criteria to confirm with the owner first: exact SMBIOS manufacturer + board model from a source; OpenRGB and
   SignalRGB agree on channels, LED counts, color order and packet layout; no save/flash/calibration command needed;
   HID only (no SMBus/SuperIO broker). First candidates to check: the four Gigabyte Fusion2 USB boards in
   `../msi-mystic-light-gigabyte` (`56f6845`, module built, not merged, not hardware-tested) and more MSI boards for
   the existing `msi.gen1` module (inventory work order 1). Read the Codex inventory in `../msi-mystic-light-inventory`
   against the criteria; ASUS stays out (no exact SMBIOS manufacturer string, conflicting overrides).
   Owner decisions 2026-12-03 on the criteria: (1) the exact board in OpenRGB OR SignalRGB, the protocol (commands, packet
   layout, color order) in both - the four Gigabyte boards qualify (SignalRGB has no entry for these boards, only the shared
   Fusion2 protocol, `docs/GIGABYTE_FUSION2_USB.md:59`); (2) boards nobody here can test ship as opt-in with a clearly
   visible warning (like the AJAZZ setting), plus a warning and a disclaimer of any liability in the docs (GPL-2.0 already
   excludes warranty); (3) SMBus/Super-I/O boards are collected as candidates too, building them needs a separate GO (bus
   shared with the RAM SPD). Checked for the owner: discovery only lists USB devices; board headers are never assigned
   automatically (only peripherals and the IO shield, `LightingWindow.cpp:2061`); once the user attaches a part and output
   runs, the service writes without a further question.
   Inventory check against these criteria (started 2026-12-03, owner GO): `../msi-mystic-light-inventory/docs/
   OTHER_BOARD_VENDORS.md` read completely (378 lines). Its findings per family: exact SMBIOS manufacturer is Unknown for
   almost every family; Gigabyte Fusion2 USB uses the literal `Gigabyte Technology Co., Ltd.` (OpenRGB Gigabyte SMBus/
   Super-I/O detectors) - the four Gigabyte boards stay the HID candidates. Gigabyte Fusion2 SMBus (IT8295, address 68) has
   an exact DMI manufacturer and a 21-board whitelist, but the protocol is OpenRGB only (SignalRGB none) and zones are one
   shared color each: fails criterion 1. MSI 162-byte family (PIDs 1720/7B17/7B18/7B85/B926) has dedicated SignalRGB plugins
   and OpenRGB tables, but its direct output is per zone, the HID SMBIOS manufacturer is Unknown, and presence/address
   conflicts must be reconciled per board: candidate to check. Out by the doc's own verdicts: EVGA (saves on every update),
   ASRock USB (automatic save claim, layout conflicts), Lenovo (automatic-save flags), JGINYUE, NZXT, Acer, Dell, Framework,
   Biostar/Colorful/Intel; ENE/ASRock SMBus/Gigabyte legacy and Super-I/O need a broker change.
   MOTHERBOARD_COVERAGE.md read completely (405 lines): work order 1 is the MSI761 subset of the existing `msi.gen1`
   (40 explicit OpenRGB/SignalRGB name pairs, 78 records); 76 MSI profiles already ship (R59, not hardware-tested), so it
   is open how many of the 78 are still missing. Stopped before the rest: OTHER_BOARD_VENDOR_MODELS.md (1.18 MB) and
   motherboards-all.csv (2.1 MB) are far too large to read whole (the estimate of 60-100k tokens was wrong); waiting for
   the owner on a script filter per candidate family.
   Owner 2026-12-03: identity evidence may come from any source, not only lighting code. Found: Linux kernel
   `drivers/hwmon/asus-ec-sensors.c` (torvalds/master, fetched 2026-12-03) matches ASUS boards with
   DMI_EXACT_MATCH(DMI_BOARD_VENDOR, "ASUSTeK COMPUTER INC.") plus DMI_EXACT_MATCH(DMI_BOARD_NAME, ...) for 62 exact board
   names (Linux board_vendor/board_name = Windows BaseBoard Manufacturer/Product, per OpenRGB dmiinfo). dmidecode dumps
   on openbenchmarking.org show the same vendor string (e.g. ROG STRIX Z490-F GAMING). Next: compare these names with the
   ASUS override names of OpenRGB/SignalRGB; look for the same kind of source for ASRock and NZXT.
   Compared by script (CSV columns only, not read whole): ASUS has 46 rows; the named ones are 16 OVERRIDE boards (special
   layouts), not a list of supported boards - Aura USB works per controller PID (0B05:18F3/1939/19AF/1AA6/1BED and the
   ARGB 1867/1872/18A3/18A5) with the topology read from the firmware (EC B0). Only ROG CROSSHAIR VIII HERO is in both the
   overrides and the kernel list. So ASUS needs an owner decision: match manufacturer `ASUSTeK COMPUTER INC.` + controller
   PID + firmware read-back, without an exact board list. MSI761: 76 of the 78 inventory records are already shipped
   profiles; the 2 others (PRO X870E-S EVO WIFI, PRO B850-S EVO WIFI) have one source and no PID. ASRock and NZXT are
   blocked by protocol issues (automatic save, channel disputes), not by identity, so no identity search was done for them.
   Owner 2026-12-03: ASUS middle way approved in principle (not built): a profile per controller, not per board - exact
   manufacturer `ASUSTeK COMPUTER INC.` + controller VID/PID, no board model; the channel list is read from the firmware
   once, only after the user switched the controller on (opt-in), never during discovery; disputed channels omitted; no
   save/commit/shutdown-bank writes. Our matcher already treats boardManufacturer/boardModel as optional
   (`DeviceProfile.cpp:130`); the exact-board rule was policy, not code.
   Owner decisions 2026-12-03 (not built): (a) fixed rule: never a trial write to find out a controller's family or
   format (OpenRGB/SignalRGB send SET 51/727 or SET 53/725 to unknown MSI controllers; both warn it can brick the lighting
   controller); families that cannot be told apart by reads alone stay out (MSI 112/162/185 for now). (b) The 75 MSI
   msi.gen1 profiles not tested on hardware move behind the same opt-in with warning as new boards; the owner's MS-7E62
   stays enabled without opt-in. Our msi.gen1 sends 0x50 (290 bytes, save off) and 0x51 (727) only to an exactly matched
   board while output runs (`modules/msi-gen1/MsiModule.cpp:68-95`).
   Idea not yet checked: the kernel's `drivers/platform/x86/gigabyte-wmi.c` may list exact Gigabyte board names.
   BUILT 2026-12-03 (local, in no ZIP), decision (b): profiles carry `"untested": true` (75 msi.gen1, not the owner's
   MS-7E62); File > Untested hardware... (same layout as Attach: type, manufacturer, search, grouped rows `model ·
   category`, check boxes) stores `devices/untestedEnabled`; newly enabled rows need a `⚠️ WARNING` Yes/No/Cancel box
   (No default) with risk and no-liability text. Gate: the editor's hardware scan drops an untested, not-enabled device
   unless the project already uses that profile (all profiles stay loaded: unloading them made saved projects fail to
   open, `assignmentProfile` throws). Service unchanged (always loads all, drives only assigned channels). README and
   LIGHTING_EDITOR warnings. Tests: `untestedHardwareNeedsOptIn`, `test_new_profiles_are_untested_unless_listed`
   (allowlist; the Gigabyte worktree profiles need the flag at merge). No automatic IOShield assignment for untested
   boards (Z890 Carbon / Edge TI would otherwise get output right after enabling); the legacy settings import uses the
   same gate. 23/23 CTest. Seen as offscreen grabs only (list, check boxes, warning body; not the title bar); not seen by
   the owner in the real window.
   ASUS controller profiles: NOT built - needs a new ASUS Aura USB protocol module (none exists; service allowlist has
   5 modules); own plan and GO first.
C. PawnIO installer bundled (owner GO 2026-12-03, local, in no ZIP): the unchanged signed official PawnIO 2.2.0
   installer ships as `third_party/pawnio/PawnIO_setup.exe` (SHA-256 `1f519a22...3032`, same pin as before); the
   service installer's download and its `-PawnIOSetup` parameter were removed. Package test and installer plan test
   guard it. Not run on a clean Windows (PawnIO install path itself unchanged). Checked the same day: 2.2.0 is still
   the latest installer; PawnIO.Modules 0.2.12 ships a byte-identical `SmbusPIIX4.bin`.
D. Analysis assistant ("board not detected", stages 0-3), planning only, nothing built. Decided: ship the unchanged
   signed USBPcap 1.5.4.0 installer (SHA-256 `87a7edf9...cb622`, same version Wireshark 4.6 installs; driver GPLv2 ->
   ship source of tag 1.5.4.0, USBPcapCMD BSD-2-Clause); reboot after install; warning must mention the open BSOD
   report desowin/usbpcap#146 (Windows 11 25H2, unconfirmed). Intel boards would need PawnIO `SmbusI801.bin`, Radeon
   GPU RGB goes through AMD ADL I2C (OpenRGB `i2c_smbus_amdadl`), not PawnIO `RadeonSMU` (power/clock mailbox, never
   use). OpenRGB's ASRock/EVGA/Gigabyte SMBus detectors probe with `write_quick` - a trial write, not allowed here.
   Research done 2026-12-03 (OpenRGB captures, vendor SDKs, MSI/Gigabyte/ASUS/ASRock packages unpacked, nothing
   executed). Plan with the owner's decisions (report not driver, basic-function instructions, no writes or replay,
   read-only SDK calls allowed, zone test only by a finished driver after consent): `docs/ANALYSIS_ASSISTANT_PLAN.md`.
B. A separate compatibility list (new doc, e.g. `docs/COMPATIBILITY.md`): manufacturer, board model, driver status
   (e.g. hardware-confirmed / built, not hardware-tested / hidden). Generate it from the profiles rather than by
   hand, so it cannot drift (to decide with the owner).
C. Linux support (owner 2026-12-07: planned, later; no inventory yet). The GPU preview needs no rewrite: QRhiWidget
   defaults to OpenGL off Windows, Vulkan is one setApi call, shaders already carry GLSL 150/310 es and SPIR-V (Qt 6.8
   docs). Windows stays on Direct3D 11. The real work is elsewhere: 55 `Q_OS_WIN` sites and the WIN32-only CMake parts
   (service, WinUSB, PawnIO/SMBus, device discovery and events, vendor-suite coexistence). Never built on Linux.
   Owner rule 2026-12-07 (also in CLAUDE.md): no monolithic Windows block that breaks one or both systems on every
   update. New OS-specific code goes into its own file behind an interface (service host, bus access, device/power
   events, conflict checks), CMake picks the file; driver logic stays platform-neutral above a transport layer.
   Existing sites (14 files, 55 `Q_OS_WIN`; most in DeviceConflicts, ConflictProcesses, service/main, PawnIoRam) move
   when touched with a small change; no rewrite before Linux starts. A Linux CI build would catch breakage early.

Open, in the owner's priority order:
000. CodeRabbit CLI 2026-12-03 over 6d2a9db..f1453db (3 findings): fixed, in R78: spread Rain with a turned frame lost its
   wrapped side copies (tile culling used the rotation the field does not have); a spread Firefly crossing an edge drew a
   canvas-long glow streak (head and tail wrapped apart). Test `flowingParticlesWrapCleanly`, both parts red before. In R78.
   Refuted: "upgrade leaves the Lenovo DLL and its service.json entry" - the installer deletes `modules` and rewrites
   `service.json` with the five modules. GPU picture tests ran on WARP only (GPU_TEST_HARDWARE not set).
00. Owner report 2026-12-03, fixed, in R78 (not yet seen by the owner): with one output chosen in the preview scope, the other outputs'
   artwork dimmed but their LEDs kept a full white outline and a bright number. Now the outline fades to the artwork's
   .18 and dimmed LEDs show no number (also dimmed disconnected devices). Test `scopedPreviewDimsForeignLeds` (red
   before, green after), 23/23 CTest; not seen in the real window.
0. Owner report 2026-12-02 on R73 (screenshot, not yet investigated): an imported image gets a frame the size of the
   whole canvas, not of the image. With "Fit whole image" the picture sits letterboxed inside that canvas-sized frame,
   so "Images always stay inside their frame" (R73, option row checked and greyed out) says nothing useful: the
   frame should follow the image dimensions. Owner: "Limit source to its frame" is meant to keep effects inside their
   bounding frame. Cause in code: `LightingDocument::importImage` sets `extent = canvasSize()`.
   Owner decisions 2026-12-03 (question round, not built): a new import gets a frame in the image's aspect ratio, as large
   as fits into 640x400, centered; corner resize stays as it is (keeps the frame's ratio, Shift free, Alt from the
   center); "Fit whole image / Fill and crop" stays (matters only after a free Shift resize); saved projects keep their
   canvas-sized image frames unchanged (no schema change). Crop already shrinks the frame to the cut.
   Built 2026-12-03, in R78 (not yet seen by the owner): `importImage` fits the frame to the image (each side at least 1); tests in
   `imageImportAndCrop` (landscape, portrait, 1x1, 4096x1), 23/23 CTest; not seen in the real window.
1. CodeRabbit findings on PR #10: worked through 2026-11-30, see "After R53" for what is not fixed or deferred. Many
   threads were closed on 2026-11-30 (all 31). Not yet reviewed by CodeRabbit: the commits after 1d347cc
   (automatic reviews are off, fewer than 10 stars; each run needs a comment or the CLI, owner decision).
   All 31 open threads checked against the code 2026-11-30: 28 done (by reading code and commits, not each with
   its own test; the lost saved tab on restore and the Attach dialog's held definition were fixed then, not packaged), closed without a code change: synchronous playback.json write (measured, not worth it)
   and the StudioWidgets icon on Qt 6.2 (minimum raised to Qt 6.8, owner decision). The CodeRabbit review
   of 372efed (26 findings) was worked through in R57; its 8 threads are closed. Commits after 372efed: no review.
   DESIGN.md restored from the dangling commit 2cc8393 (its branch is gone) and updated for colors, tab order and
   canvas; the other sections and the sidecar .impeccable/design.json were not.
2. Keyboard dongle/Bluetooth topics are DEFERRED by the owner (2026-11-29): "save a still frame to the keyboard"
   (opcode 14), charge measurement, VBUS-blocking adapter test, letter to AJAZZ. No new capture needed: the
   vendor software's "loading" after a colour change matches the documented 22-packet table write (~0.5 s).
3. PR #10 description updated and issue #8 closed on 2026-11-30 (owner request).
4. Done 2026-11-29 (local commits after d2dc46f): Layout canvas shows photos; one-LED light panels keep a
   minimum size; CodeRabbit #1/#2 (suite proposal never stops a suite); 256 cap on new variants; the two
   CodeRabbit Majors behind "#24" checked with tests: both already fixed by the folder library and the
   one-file-per-product change; Attach dialog ~0.9 s -> ~60 ms (later openings).
5. Deferred: other board vendors/driver overview; MSI profiles for ~40 boards of the 0DB0:0076 family;
   maxLeds 120 vs 240 (hardware test); live JRGB; power warning; GitLab mirror question; saving one part
   into a 500-file folder rereads it (~0.3 s; the owner's folder is empty); a project-held variant
   forked on reopen (undo of a library edit) has no baseId.
6. OpenRGB + Effects/VisualMap plugins (sibling folder `../OpenRGB`): updated to upstream on 2026-11-28,
   pushed to the owner's GitLab forks; backup branches `backup/master-before-update-2026-11-28`; not compiled.

## Build GS-06-R61 - 2026-11-30 - preview at 30 frames, GPU prototype

23/23 CTest. Not checked in the real app. Preview asks for at most 30 frames a second, 60 while a mouse button is down.
R60 measured on the owner's PC (22:56-23:01): service 38-41 % of one core (RAM 27-28 %), editor 229-247 % in Layout or
Effects (a mistake: more frames on more threads) and 14-22 % on Devices.
GPU prototype outside the repository (Plasma + Pinwheel, 640x400, QRhi, with readback, game running): D3D11 2.5 ms median
and 15.6 ms p95, D3D12 8.4 / 16.8, OpenGL 7.8 / 16.2, WARP on the CPU 1.1 / 1.5 ms; images equal within 1/255. Readback
is unsuitable, so the GPU has to show the frame itself. Qt Shader Tools 6.8.3 installed in C:/Qt (47 new files); Vulkan
headers are missing. Planned: shader frame, LED points from the point path, static overlay, CPU fallback. Stage 1 (owner
GO 23:12): Effects canvas with two patterns, measured before the rest is built.

R61 on the owner's PC (00:09-00:13): service 38-40 %, editor 147 % on average (R59 114-129 %): the row threads cost more
CPU than they save. They go when the GPU preview comes; on one thread about 93 % is computed, not measured.
Window prototype, canvas 1865x1166 at 30 frames, RTX 5080, no game (00:20): CPU picture with a moving overlay 25.8 % of a
core (picture not computed), GPU frame alone 1.3 %, with a static overlay 2.1 %, with an overlay repainted every frame
26.8 %. So the LED points have to be drawn by the GPU and labels, frames and photos only on a change. Readback without
the game: D3D11 0.74 ms, p95 1.07. A first run of the window test was wrong (busy wait), its 94-98 % do not count.

## Build GS-06-R60 - 2026-11-30 - editor preview, RAM at 15 frames

23/23 CTest. Not checked in the real app. R59 measured on the owner's PC (22:05): service 125 % -> 54 % of one core
(rendering 65 -> 1.5 %, RAM 2 x 21 %, GPU thread 9-10 %, threads matched by pattern); colors confirmed by the owner. The
open editor used 114-129 % of one core.
Editor, byte-identical output (digest of pointsMatchRaster unchanged against 7d45222): on Devices only LED colors are
computed when the service owns output (25 -> about 3 ms per frame); rows on up to four threads; warp from sine tables;
an all-white mask at full opacity is skipped. Owner project, canvas 1865x1166: 25 -> 6 ms rendering, painting 10-14 ms
unchanged (spread over many small items). CPU time per frame 23 -> 17 ms; more frames per second can raise the load.
RAM: at most 15 frames per second on average, the last frame is never lost (owner decision).
Tried and dropped: palette table and polynomial atan2/sin saved only 17 % and change colors. Owner's demo folder
(7363 files): list, shader names and samples read, nothing started; the material is GPU work. Next: GPU preview through
Qt RHI, needs the Qt Shader Tools package (not installed), and Fireworks (33 ms, QPainter).

## Build GS-06-R59 - 2026-11-30 - LED-point rendering, RAM transfers, MSI boards

23/23 CTest (before the build ID and a line-ending fix in test_modules). Not checked on hardware.
Service computes only the sampled LED pixels (implemented by Codex, reviewed and finished here): 2788 raster cases stay
byte-identical, point output equals frame sampling. 308 LEDs: Pinwheel 9.5 -> 0.07 ms, Plasma 17.5 -> 0.07, 16 mixed
layers 252 -> 0.6 ms. QPainter sources keep their raster; Fireworks still 33 ms. Measured before on R58: the service used
125 % of one core, 65 % of it rendering, 2 x 24 % kernel time (the two RAM modules, inferred).
RAM: direct mode once a second, only changed LEDs. The owner's project changes 98-99 % of the RAM LEDs per frame, so
about 20 % less is expected. A lower RAM frame rate would halve the rest: owner decision.
75 MSI boards for msi.gen1 (`docs/hardware-inventory/msi-gen1-boards.*`), not hardware-tested.

## Boards: owner decision 2026-11-30, take over every board OpenRGB and SignalRGB provide

Codex does the bulk in worktrees; it hit its usage limit at 20:14 and can continue from 2026-12-01 00:45. State:
- `../msi-mystic-light-gigabyte` (`feat/gigabyte-fusion2`): research note done, tests written, module not finished.
- `../msi-mystic-light-asus` (`feat/asus-aura-usb`): research note only. SMBIOS manufacturer string still without evidence.
- `../msi-mystic-light-inventory` (`docs/motherboard-inventory`): script started, no inventory yet.
- `../msi-mystic-light-perf`, `../msi-mystic-light-boards`: merged here, can be removed.
Then: the MSI 0x52/0x53 and 112/162/185 families, full ASRock and Gigabyte tables, JGINYUE. SMBus and Super I/O need an
owner decision (same bus as SPD). SignalRGB: facts only, no license. Run at most two Codex jobs at once.

## Decided, not built - 2026-11-30

No build for colors or a few symbols (owner, 18:32): small changes wait for the next major feature or major fix.
Waiting for that build: status symbols with colors, symbol colored only, text stays light, drawn as own icons (font
characters may turn into emojis). Owner's table: play Running #22C55E, square Stopped #EF4444, warning Conflict #EAB308,
pause Paused #60A5FA. Red means Stopped (owner: traffic signs). Proposed by Claude, not confirmed: Conflict replaces
"In use"; Not responding warning #EAB308; Connecting and Not connected #8B949E; the red error dot of the status pill
turns yellow, so that red has one meaning.
Also waiting: rotate cursor, its arrow head at the bottom is not clear enough (owner, low priority); Layout artwork at 40 %
brightness instead of 60 %, now with the LED strip (built, editor and output_ui suites green, not packaged; owner 18:55). Measured in the owner's R58 screenshot: keyboard, fan and mouse photos have 0.54-0.64 of the photo's
brightness, so the 60 % are applied; the strip was not dimmed.
CodeRabbit (CLI, base 423a6c5, 14 findings): 7 fixed (Starfield fade, layer picture budget, number texture, failed GPU start, tooltip, two test points), 7 not:
4 checked and wrong (readout name is set; stale picture and output frames are covered; 720 point/picture cases equal), schema 27 intended, Frame/Matrix with four LEDs
identical, stops of the two base colors would change old projects. R68 (`Downloads\LightingStudio-local-r68.zip`, not pushed): glow drawn by the GPU (`light.vert/.frag`, `GpuComposer::drawLights`), picture tests 304/304
on WARP, RTX 5080 and AMD, at most 2 of 255 off; other devices (Intel, OpenGL, Metal) untested. The R67 hardware runs had been WARP by mistake
(GPU_TEST_HARDWARE=1 missing); repeated on the cards, 304/304. R67 (`Downloads\LightingStudio-local-r67.zip`): particle glow (schema 27, parameter `particleGlow`, `glowImage` in EffectRenderer.cpp), 1824 cases of the
older sources byte-identical; not seen on real fans; Fireworks and Lightning unchanged. R66 (`Downloads\LightingStudio-local-r66.zip`): effect frames and handles are drawn beyond the canvas (owner request). Moon has the form of a real moon photo (terminator half an ellipse) in the middle of its frame (owner 2026-12-01).
Undecided: Devices page rebuild (one list, one action bar), one name per device, recognizable disabled menu entries,
stopping a single device, output states in the portable editor's Devices list.

## Build GS-06-R58 - 2026-11-30 - Pause from the Devices list

R57 installed by the owner 17:14, all outputs Running; Pause still did nothing there. R57 followed `layoutComponents`, the
hidden Layout list; the Devices page shows `hardwareComponents`, and the R57 test clicked the hidden one. Now the visible
list drives the selection (a connector without an output clears it) and shows Running / Paused / Stopped itself (owner
decision 2026-11-30: halted = Paused, stopped = Stopped). Replayed with the owner's project, all profiles, the editor
window and a simulated host: one click left, Pause selected, both lists say Paused. Owner-confirmed
on R58 (18:44): Pause with Roccat and Razer, unplug/replug, Vulcan moved to another USB port keeps its setup and shows the
canvas colors, diagonal corner cursor, wheel fine so far. Not explained: the R57 screenshot with the output row selected
and Running; the service saw no pause 17:22-17:39.
Design critique of the Devices page (14/40) in `.impeccable/critique`; the rebuild (one list, one action bar) is undecided.

## Build GS-06-R57 - 2026-11-30 - CodeRabbit review of 372efed, Pause selected

23/23 CTest. ZIP: CRC, every program file identical to the build, build ID. Not checked in the real app or on hardware.
Fixed, each with a test that failed before: AiO photo (lost backslash; `/we4129` now makes that a build error), finished
worker reaped by the one-second check, device numbers in "Assign to another device", reassign without a source, rotate
grip radius, Strimers category, chips of unnumbered parts (full name), locked objects in Apply motion, Remove copies
reads the files, save refuses more than 256 own definitions, folder move refuses IDs already defined there and keeps
sources in use, sustained writer must be active in the last second, connection preparation on the scan worker.
Pause selected (owner: the mouse lighting kept running): the service panel ignored a choice made in the Devices list and
its hint vanished within a second; the hint was fixed, the selection only in R58. That this was the owner's case is inferred, not proven.
Without a test of their own: the worker's identity check reads Windows' list instead of enumerating HID devices; copies
checked before the folder switch; rename before deleting a source; grips computed once per paint; capture-end time.
Test robustness: eight CodeRabbit points. Not changed: presence list on the service thread (0.22 ms median, 1.3 ms max).

## After R56 - 2026-11-30 (pushed, packaged in R57)

First retry of a failing device after 1 s instead of 5 s (then 5 s, 15 s, 1 min, 5 min; owner decision, AK35I dropouts).
Dropouts recorded on R55: 15:41:49, 15:54:55 and 16:02:56, each back after 5-7 s; reason unknown. The owner switched
the keyboard back to wireless at 16:29 (reported Not connected as designed); it needs R57 or newer and a cable to find the reason.
Qt minimum raised to 6.8. The full CTest series last ran for R56; afterwards only test_service and a build.
Wheel: Basilisk output resumed at 15:15:35, no failure reported up to 16:30.

## Build GS-06-R56 - 2026-11-30 - corner cursor, AK35I fault reason, CodeRabbit leftovers

23/23 CTest. ZIP checked like R55. Not checked in the real app. Fixed, each with a test that failed before unless noted:
diagonal cursor on wide parts (owner report); Move tool grabs a particle effect anywhere in its frame, after everything
visible there (a selection rectangle can no longer start inside it); saved workspace kept on restore; Attach offers the
definition the project holds; portable editor leaves unplugged HID devices alone; AK35I error names command and answer;
LEDKeeper2 is shown with "switch Mystic Light off in MSI Center"; `DeviceConflictMonitor::blocked` has a test. Without
an own test: Chase no longer renders a discarded channel raster, renumbering uses a binary search, test dialogs are
closed, photo fixtures must exist.
Measured (game running): QSaveFile 16 KB 1.4 ms, 2 MB 2.7 ms, 8 MB 6.4 ms median (max 9.3), so playback.json stays
synchronous. Render per frame: 1 layer 8.5 ms, 2: 22, 4: 29, 8: 62, 16: 124 ms (mixed effects); the service ticks every
33 ms, so more than about four such layers lower the frame rate. Not changed.
Deliberately left: port change without the editor (the service would rewrite the project beside an open editor), Vulcan
interrupt writes, occasional writers, RAM/GPU writers (no known detection), AK35I read timeout (hidapi offers none; the
service already abandons a hung worker after 1 s), library cache on same size and mtime, Qt 6.2 icon, the editor test
crash of 2026-11-27 (not reproduced).

## Build GS-06-R55 - 2026-11-30 - unreachable devices, canvas review, Basilisk unchanged frames

23/23 CTest. ZIP checked: 307 files, CRC, build id, both executables and all six modules equal the tested build. Not
checked in the real app or on hardware before delivery. Owner on R55 (2026-11-30): plugging and unplugging works, the new frames are better.
Read-only check at 15:15 with the Vulcan unplugged: state Not connected, no scan bursts in 6 s.

Owner GO for the concept (four states, docs/WINDOWS_SERVICE.md) and the canvas review. Built: service states and
targeted retries, Not connected section, Device actions, port change keeps the setup, Basilisk skips unchanged frames,
Layout selection/labels/photos; the status pill is red only with errors. Custom mode stays paired with every changed Basilisk frame, because OpenRGB uses it to
apply the frame; an animated effect therefore still sends about as many reports as before.

Scroll wheel experiment (owner GO): the Basilisk output is paused in the running R53 service since 13:55:59
(`channels` command, stored in playback.json). The continuous rescan is not
the cause of the failure at 13:30 (it was not running from 13:30:53 on; the minutes before were not measured). Paused
until 15:15:35, then resumed on the owner's request; collisions unchanged (239). Owner: the wheel was fine
for the whole pause (80 min). Points at our mouse reports, not proven: earlier failures were 20 min to over an hour apart. R55 is no proven fix for the wheel. After installing R55, check that
the Basilisk still reports Paused (it is stored in playback.json).

Known limits: port change is followed by the editor only, and an identical device that is plugged in but not in the
project could take over an unplugged one's setup; the 30 days start when the editor first sees the device missing;
"Try again" on In use can repeat a verdict up to a minute old; reassign offers the same product only; the portable
editor still retries every two seconds; `DeviceConflictMonitor::blocked` has no test of its own. Open: why "Pause
selected" showed no effect to the owner (the same service command works); all-layers-hidden notice.

## Owner report on R53 - 2026-11-30 (open)

"Stop all output": all lights went out, the mouse scroll wheel stopped working; "Resume all output" and "Resume
selected" brought no light back. Read-only check of the running R53 service at 10:40: output enabled, playing, all nine
connected channels Running, no error (AK35I and Vulcan offline). Both layers (Lava Lamp, Gradient Pinwheel) are hidden
in the running project, so black frames are sent; the saved Untitled.lighting.json has both visible. The code changes
visibility only through the eye / Show-hide; when and how it happened is unknown. The service reports no hint that
nothing is visible (possible improvement, not built). Scroll wheel: no device removal logged since 06:27 and the mouse
is present; our driver sends only colour, custom-mode and brightness reports and nothing on stop. Cause unknown.

## Build GS-06-R54 - 2026-11-30 - R53 findings, review minors, AiO catalog

Everything in "After R53" below. 23/23 CTest. ZIP checked: 307 files, CRC, build id, 258 components (72 AiO), both
executables and all six modules use interface 1.1. Not checked in the real app yet.

## After R53 - 2026-11-30 - owner findings on R53, review minors, AiO catalog (packaged in R54)

Correction: R53 claimed Chase follows hue rotation and pulse/breathe. Only the renderer did; the Inspector kept the
controls disabled (guards from a46159c, and a test that still required them). Fixed, with these owner decisions:
- Chase shows only Intensity modulation and Color animation; rotation, drift, size, distortion, trails and the canvas
  frame/handles are hidden. Apply motion copies only intensity/color from or to Chase.
- Component Editor: shape buttons show the current shape (read from the LEDs); Rows/Columns are sliders with fields,
  shown for Matrix only; Rows stops at counts that exist; one drag is one undo step.
- Starting output from a paused preview now also starts playback for Chase, patterns and vertical distortion (they
  were missing from OutputPanel's list, so devices stayed on the first frame). Test fails without the fix.
- Arrow keys and group drags no longer move a Chase (no visible effect, but an undo step).
23/23 CTest, offscreen renders checked; not checked in the real app or on hardware.

Open review minors fixed the same day (owner GO; each test failed before its fix, not checked in the real app):
- Frame-clipped Pinwheel/Spiral/Conical continue without a seam at the opposite canvas edge.
- Proportional corner resize passes through zero at the pinned corner instead of jumping by the full width.
- Identical devices in the service list are numbered "#1", "#2" by endpoint.
- A component folder that is removed and recreated (also its parents) is watched again.
- A Chase that cannot be seen (transparent, hidden group, other channel) no longer recomposes every channel.
- A finished write burst no longer counts as a competing effect stream (policy tested, trace not).
- AK35I V4: a frame postponed by a busy answer is sent again (`IDriver::framePending`, module interface 1.1).
  Affects portable mode only (editor-direct output): the installed service sends frames every 33 ms, so it
  recovered by itself. A cable check in installed mode passes with or without this fix. Not checked on the keyboard.
- `libraryCacheSeesExternalChanges` no longer depends on timing.
Not fixed: library cache on same size and mtime (rare; needs reading every file), StudioWidgets icon (Qt 6.2 only).
Deferred: AK35I ACK read without timeout (shutdown can wait), synchronous playback.json write in the service.
Module interface 1.1: a module DLL of an older build in the modules folder is refused and then blocks all output; the
installer replaces the whole folder. Unpacking a portable ZIP over an old folder is safe too (same six file names).
Glacier One: LED points and a housing frame match the 360 photo (owner report; same addresses, placed parts follow).
AiO catalog check 2026-11-30 (before the change below): SignalRGB's 26 "AIO" component entries have 6-20 LEDs (pump lighting, inferred)
and no fans; we show 14 of them (plus EK-Nucleus) as AiO with the 240 photo unless the name has 120/360. Missing from its
list: be quiet! Light Loop AIO (16), Lian Li Galahad II AIO (20, shared addresses). Correction 2026-11-30: these makers sell
both kinds. USB or hub (own driver needed): Corsair iCUE LINK, NZXT Kraken 2023/Elite, ASUS Ryuo/Ryujin. 5 V ARGB header
(works with our header output), maker data: Corsair Nautilus RS ARGB (pump 8, fans 8 each), NZXT Kraken Core RGB 2025
(cap 19, fans 8 each, mirrored output), NZXT Kraken 120 (9, adapter), ASUS TUF LC II ARGB, Gigabyte Waterforce II
(LED counts not published). OpenRGB lists only USB devices and has no list of ARGB header parts. Numbers are wire addresses: some entries have
7 at the top left, and a part attached behind one M25 (6 addresses) starts at 7.
AiO catalog, second attempt (owner order 2026-11-30): naming coolers "... Pump" (217fef0, pushed, in no ZIP) was wrong and
is undone. Every cooler is type AiO, one part per real size with the photo of its fan count (71 new or changed files,
built from maker pages and shop/press listings); also nine entries that were filed under Pumps before (Antec Vortex, ML240 Illusion/
Mirror/RGB, DeepCool Castle EX/LS/LE/LT, Gamdias Chione, MSI CoreLiquid). Only the Corsair XD5 is a pump; XC7 and the
Corsair GPU block are water blocks. Old IDs stay (the 240 mm version, Gamdias 120, PL360 360). Vendor-data coolers light
only the pump; LED counts are assumed equal across sizes. NZXT Kraken Core: cap output mirrors, fans share the cap's
addresses from 1 and are assumed chained (19 or 24 addresses). Corsair Nautilus: fans then pump assumed chained (24 or
32). If fans are really mirrored, all LEDs still light. Two-header wiring of these coolers has no part. Sizes resting on one weak listing: GAMDIAS
E2-240, Silent Loop 2 120/280, MSI 120R. Galahad II: SignalRGB repeats 4 addresses and omits 4; rebuilt as 12 outer + 8
inner, counterclockwise from the top (inferred). Kraken 120: 8 + 1 inferred from the Kraken X3 in OpenRGB. The former
import skipped files over 128 KB (Light Loop; be quiet! Light Wings LX is still missing), more than 120 LEDs and
"Reverse" fans.
Open: which other AiOs with ARGB plugs to add (ASUS TUF LC II, Gigabyte Waterforce II, MSI, Thermalright, DeepCool,
Cooler Master, Corsair Nautilus II: LED counts not found or not researched); USB AiOs need own drivers and test hardware.
Checks with the owner: keyboard by cable (installed mode: regression check only); Synapse running without a false conflict.

## Build GS-06-R53 - 2026-11-29 - CodeRabbit PR #10 fixes, Chase effects, Strimers, matrix rows/columns

R52 plus 524462a..b004f29: CodeRabbit majors (component folder move keeps sources until the switch is saved,
library-free saves embed definitions, bundled ID conflicts rejected) and minors; Chase follows palette loop,
hue rotation and pulse/breathe; Strimers are their own category (EZDIY-FAB ATX Connector stays a Cable);
Matrix shape has Rows/Columns that follow each other from the LED count, last row may be shorter, zigzag
wiring. 23/23 CTest. ZIP checked: 261 files, build id present. Not checked in the real app yet.
Open CodeRabbit minors at that time (see "After R53"): wrapped gradient origin, resize diagonal, folder-watch restore, cache invalidation on
same size/mtime, ServicePanel identical outputs, DeviceConflicts burst, document recomposition, StudioWidgets icon.

## Build GS-06-R52 - 2026-11-29 - artwork cleanup

R51 plus 9091118: third-party fan drawing, its notice and Help > Artwork credits removed; ice banner removed;
PNG metadata stripped. 23/23 CTest. ZIP checked: build id present, no C2PA/ComfyUI/Delapouite strings in the
exe, no CC BY license file. Not checked in the real app yet.

## Build GS-06-R51 - 2026-11-29 - photos everywhere, Pinwheel fix, faster Attach dialog

R50 plus: owner photos for every built-in part, also on the Layout canvas (d407307); one-LED light panels keep a
readable size (d2dc46f); moving Gradient Pinwheel/Spiral/Conical wrap their center (5b12231, issue #8); 256 cap
on new placement variants (30a8ac4); Attach dialog ~0.9 s -> ~60 ms on later openings (cecc60b); CodeRabbit
#1/#2 doc fix and two guard tests. 23/23 CTest. Not checked in the real app yet.

## Build GS-06-R50 - 2026-11-28 - catalog, wiring overlay, icons, hotplug, one file per product

Everything after R49 below, packaged as LightingStudio-local-r50.zip: shipped vendor catalog with verified
categories, wiring chains with the "Shared links" legend switch, "New component…" button, Material Symbols
icons, hotplug rescan, placement arrangements in the project with "Remove copies…", cached component folder.
Not checked in the real app before packaging.

## After R49 - 2026-11-28 - one library file per product (packaged in R50)

Plan `docs/superpowers/plans/2026-11-28-one-file-per-hardware.md`, Tasks 1-5:
- d41f7cf: placement variants live in the project file; saving never writes the component folder.
- 5a1e265: variants carry `baseId`; an arrangement edited back points at the product again.
- ee75778: projects of earlier builds adopt library-held `instance.*`/`restored.*` copies; "Remove copies…"
  deletes them from the folder after confirmation.
- 0220900: the folder read is cached (500 files 135 ms -> 26 ms); lazy built-in index deferred (~60 ms).
- Owner step after installing: open the project, save it, then Component Editor > Remove copies… (the two
  ADATA copies and the Razer copy).
- Not done: writeComponentFile rescans the folder per write; the Attach dialog takes ~0.8 s with ~700 products.

## After R49 - 2026-11-28 - vendor profiles shipped, verified categories (local, not packaged)

- 837703e: the 193 SignalRGB-derived `hardware.*` profiles are shipped files in `components/` (written
  once by the app's former import; IDs and geometry unchanged). No run-time VortxEngine scan. The four
  "Generic ARGB Fan" profiles are dropped. The 256-definition cap counts only project/library
  definitions (`LightingDocument::definitionLimitReached`).
- Next commit: categories, names and makers from the owner-checked list (ChatGPT-verified CSV plus owner
  corrections). New categories: Cases, Case lighting, PSU shrouds, Cables, CPU coolers, Water blocks,
  Reservoirs, GPU holders, Chairs, Light panels, Light towers, RAM accessories, Power adapters, Fan
  frames, SSD heatsinks. The type filter lists the categories present. Strimers are Cables.
- Unconfirmed by makers: LED counts of Enermax SquA (18), Corsair LT100 (27), Asiahorse Matrix 360
  (32), OEM Prism 5 Pro (17), PowerColor 7800 XT Red Devil (20), and the identity of the DeepCool
  LE520/LE720 pump (16), the XC7 RGB PRO block (16), the ROG Strix LC fan, the MSI CoreLiquid pump
  block, the HAF 700 EVO front panel and the CoolerOne Spire and Stealth coolers.
- Open (owner GO needed): one library file per hardware with per-placement arrangements in the project
  (variant 2) plus a lazily loaded catalog index; Component Editor wiring lines with a "Shared links"
  toggle in the legend; New component button; search icon.

## Build GS-06-R49 - 2026-11-28 - CodeRabbit rounds and readable component file names

R48 plus the CodeRabbit PR #10 Major and Minor fixes (83f582b, a46159c, 09e38c1, c5d77c1) and
readable component file names (a270e71): "<name> - <tag>.json", files of earlier builds are renamed
once at startup. 23/23 CTest; one unexplained SEGFAULT of lighting_editor in 1 of 3 full runs on
2026-11-27 (not reproduced since). Deferred CodeRabbit findings: #1, #2, #24; test-only #2/#3 of the
09e38c1 round declined by the owner. Not checked in the real window by me; the owner checks R49.

## Build GS-06-R48 - 2026-11-27 (local, not pushed) - attach flow and component library

Plan `docs/superpowers/plans/2026-11-27-attach-flow-and-component-library.md`, Tasks 1-10, all
23/23 CTest after each task. Devices grouped by board with printed labels (JARGB_V2_1, 5 V ARGB);
JRGB1 disabled. Own components: one JSON per component in a user folder (asked at first save, or at
startup when custom-components.json exists; Settings > My components; watched). Built-ins are files
only (`verification` field). New Attach component dialog (addresses only, remaining count, segmented
search, My components / Built-in, quick-create, Open in editor > Save & attach). LED strips from the
owner's fixed tiles. Component Editor: Align via Align / Snap, no coordinate tooltips, Play/Stop
hidden, AK35I keys on the Vulcan grid. Found and fixed: saving a part made with "New" failed
("Missing component string: id"). Not checked in the real window by me; the owner checks R48.
Open: maxLeds 120 vs manual 240 (needs GO for a hardware test), motherboard photo (owner supplies
`motherboard_rgb_fv.png`), cable clip stretching (owner verdict), live JRGB, power warning, push.

## Whole-app critique - 2026-11-26 (impeccable critique, 19/40 "Poor"; NOTHING BUILT YET)

Report: `.impeccable/critique/2026-11-26T11-50-28Z__src-editor-lightingwindow-cpp.md`. P1: no unified
workspace model; disabled controls look enabled; jargon for beginners (endpoint/profile/path/mask);
conflict dialog pushes termination instead of coexistence. P2: banner ~25% height, photo behind data,
hints in three places. Owner decisions: workspace model first; slim header (small logo, calm opaque data
surfaces, big image only at start/empty views); scope = everything incl. P2, step by step.
Order: shape (workspace model) -> harden (disabled style, Component Editor items below, conflict
dialog) -> clarify (jargon) -> quieter (header/background) -> polish; verify with real-window screenshots.

## Build GS-06-R45 - 2026-11-26 night (local) - Option A housing frame

- Delivered as `Downloads/LightingStudio-local-r45.zip` (top folder `LightingStudio-r45`). 23/23 CTest.
- ComponentDefinition/Draft `housing` (JSON `housing: [x,y,w,h]`, validated); hardwareBodyBounds returns
  it for fixed-housing categories (not strips/cables), so Layout, Devices, picker and layout bounds follow.
- Component Editor: dashed frame, move handle (top-left) and proportional scale handle (bottom-right);
  moved/added LEDs are clamped to the frame unless Alt; parts get their frame on first open (not dirty).
  Fit includes the frame except for keyboards (dense key pitch).
- Photos: the ten owner-provided `_fv` front views replace the old placeholders
  (`assets/hardware/photos/*_rgb_fv.png`); editor background draws them dimmed (40 %, half desaturated,
  aspect kept); cables use `pc_light_cable_fv` (connectors fixed, sleeve stretched; added R47). 2026-11-27 (R46): keyboards use the photo too; strips are stitched
  from the strip photo per LED (head, one LED cell per LED, end cap); photos are cropped to their
  non-transparent part on load and cached under a 512x512 pixel budget instead of a 512 px side cap.
  R46 delivered as `Downloads/LightingStudio-local-r46.zip` (top folder `LightingStudio-r46`), 23/23 CTest.
  R47 delivered as `Downloads/LightingStudio-local-r47.zip` (cable photo), 23/23 CTest.
- shortcut: Apply on fixed connectors (arrangement-only instances) stores positions/layers only, so a
  housing edit there is dropped; extend setComponentGeometry if that matters.
- Not checked in the real window by me.

## Builds GS-06-R43 / R44 - 2026-11-26 night (local, not pushed) - AJAZZ AK35I V4 keyboard

- Delivered as `Downloads/LightingStudio-local-r43.zip` / `-r44.zip` (top folder `LightingStudio-rNN`,
  no .sha256 for local builds: `package_release.py --folder LightingStudio-rNN --no-checksum`).
- R43: Edit > Settings opt-in "AJAZZ AK35I V4 keyboard (experimental, I own this exact model)" (D1);
  editor loads `profiles/experimental` only then, the service always (inert until assigned). Phase B on
  hardware: START ACK, Esc/F1/F2 correct; owner confirmed output through Lighting Studio over USB.
- R44: busy ACKs (status 00/FF, phases up to ~2 s) skip a frame instead of faulting the output; before,
  each one blacked the keys for ~3 s (reconnect). Owner after installing R44: "sieht alles fluide aus".
- Keyboard decision (owner 2026-11-26): Lighting Studio drives the AK35I V4 over the CABLE only.
  Wireless was investigated and closed: the dongle has only built-in effects, a persistent per-key table
  (flash wear when streamed) and music levels; Bluetooth FEE1 ignores the dongle format and the vendor
  software has no Bluetooth mode. Owner rejects built-in effects ("alle Mist"), so no dongle module is
  built. Details: docs/AJAZZ_AK35I_V4_PROTOCOL.md. Still open: full key map check on firmware 0109.

## Build GS-06-R42 - 2026-11-26 evening (local, not pushed) - clarify + quieter/polish part 1

- Delivered as `Downloads/LightingStudio-local-r42.zip` + `.zip.sha256` (SHA-256 `14b1d978d5cede38ccf34e31f34753ea5553c266d155486d0f5dc3237bdb52c8`). 23/23 CTest.
  Offscreen screenshot checked (Layout); real window not run by me.
- Clarify: output status once (pill + tooltip; Devices `hardwareStatus` no longer repeats it; no
  "Service connected" in the tooltip); service output table "Output / Device / State" with device names,
  USB path and profile ID in tooltips; Devices column "LEDs"; one-line mask explanation; Address/Assign
  explanation in the Component Editor.
- Polish: labelled Play/Stop button; "Remove selected component" uses the new @danger style; preview
  scope wider; Layout hint shortened.
- Quieter: header logo 56 px instead of 140; window photo under a near-opaque overlay (alpha 205);
  start screen (QSplashScreen, large banner, only while startup runs, after the conflict dialog),
  switch in Edit > Settings ("Show the start screen", editor/showSplash, default on).
- Help > Keyboard shortcuts: grouped two-column table dialog (keys checked against the code).
- Glacier: built-in product "Phanteks Glacier One 360M25 G2 AIO" (8 addresses, three 6-point fan rings +
  8-point pump ring, 3 o'clock, counterclockwise). Add hardware hides instance.*/restored.* copies.
  The owner's placed Glacier still uses the old 12-LED copy: replace it via Devices to use the new one.
- Still open: Option A housing frame + dimmed `_fv` photos; overlapping "same as" badge.

## Build GS-06-R41c - 2026-11-26 evening (local, not pushed) - owner review of R41b

- Delivered as `Downloads/LightingStudio-local-r41c.zip` + `.zip.sha256` (SHA-256 `025593d4f454af583428bae7771357465bbb351b22ffea631c795f1cb864113d`). 23/23 CTest.
- Edit > Undo/Redo and the toolbar buttons use a QUndoGroup: the Component Editor's draft stack while
  the editor page is shown, the project otherwise. Before, Undo after a shape did nothing for the draft
  and undid a hidden project edit instead.
- Read-only line edits (component ID) use the disabled colors.

## Build GS-06-R41b - 2026-11-26 evening (local, not pushed) - fixes from the owner's R41 review

- Delivered as `Downloads/LightingStudio-local-r41b.zip` + `.zip.sha256`
  (SHA-256 `6258f92300be7301010cdeaf7e19d65a52a590723c7d1194d5a45a038427e29e`), 58 files. 23/23 CTest.
  Not run in the real window by me; owner to check.
- Canvas toolbar (Panels, preview scope, fit, zoom, Align/Snap) is greyed, not hidden, in Devices and
  the Component Editor; history and the play button stay active.
- Built-in components are view-only (fields, shapes, wiring, mirror/rotate, layer move, canvas edits
  disabled; edits are ignored); the button reads "Make a copy" and opens the editable copy.
- The Shape "LEDs" field opens at the part's own count; the same count arranges the existing LEDs
  (withReshaped, wiring kept), another count replaces them. Section renamed "SHAPE".
- Component grid: snapping and dots use a quarter unit (ComponentCanvas::gridStep); the Layout snap
  switch still applies, its spacing no longer does.
- Not addressed here: truncated Layout hint line, overlapping "same as" badge, Glacier AiO component.

## Build GS-06-R41 - 2026-11-26 afternoon (local, not pushed) - workspace model + harden

- Delivered as `Downloads/LightingStudio-local-r41.zip` + `.zip.sha256`
  (SHA-256 `105991cef70e96fafacd5334825c37da3508c021b2bdd16c6e901e45ead3e19b`, repackaged after review fixes), 58 files. 23/23 CTest.
  Checked by offscreen screenshots only; real window, installer and hardware not run.
- Workspace model: Component Editor always full window (workspaceIndex(), docks/tools/canvas menus
  restored on any exit); Edit LEDs only in Layout; "Connector settings..." for every connector
  (DEVIATION from the brief: fixed devices keep it enabled because the dialog holds their playback
  clock); Component Editor button beside the Devices title; Custom effects at the top of Effects;
  canvas menus disabled, not hidden, in Devices and the editor.
- Harden: @disabled style for buttons/inputs/labels with a pixel test; opaque help overlay;
  reshape of count-locked parts (withReshaped); address field follows selection ("mixed");
  properties column 400 px without sideways scrolling, ID as read-only field; conflict dialog with
  one row per program, coexistence-first text and Check again as primary; permanent status-bar
  notice for service-wide errors (no protocol change).
- Review fixes before delivery: typing an address keeps the selection (step-to-highlight dropped);
  notice is a permanent status-bar widget; no area highlighted while the editor is open; reshape fits
  the template to the part's centre and extent; split preview disabled (not hidden) outside Effects.
- Owner real-window review of R41 (2026-11-26 evening, screenshots), recorded, not fixed:
  1. "Nothing is greyed out": R41 disabled only menu entries; the canvas toolbar (Panels, preview scope,
     fit, zoom, Align/Snap) still hides in Devices (by code, LightingWindow editorCommands). Identify and
     Component actions are disabled in Devices but read as empty, not as greyed. Owner expected built-in
     catalog components to be greyed (read-only); today they load editable with "Save as copy".
  2. LED count shown nowhere correctly: the Shapes "LEDs" field is the count for a NEW shape and keeps a
     stale value (1, left over from a 1-LED part) when an unlocked part opens; only locked parts sync it.
  3. L-Shape "does not work": consequence of 2 - on the unlocked NV5 strip (16 LEDs) it replaced all
     LEDs with a 1-LED L. Section title "ADD SHAPES" hides that it replaces. Other shapes: same path.
  4. Component grid too coarse: dots on whole component units (20 Layout px) while snapping uses the
     Layout grid (10 px = 0.5 unit) and the strip's LEDs sit closer still; dots match neither.
  Also seen: Layout hint line truncated ("...Shift adds to selection;..."); "LEDs 1-6 same as ..." badge
  overlaps the fans; Glacier still 1-12 on JARGB3 (new AiO component pending, see Glacier finding).
- Owner finding on R41 (2026-11-26, recorded only, not fixed): output status is shown three times.
  The status pill tooltip repeats "Output: N active / ..." twice (setOutputState builds it from
  "Output: "+state plus the action tooltip, which already starts with the same line for any state
  other than Running/Stopped) and adds "Service connected..." again; the Devices label `hardwareStatus`
  shows the same "Output: ..." line, and "Service connected..." also sits under the output buttons.
  Fix in R42/R43 (owner 2026-11-26: "redundant"): remove the Devices `hardwareStatus` "Output: ..." line
  (the status pill shows it in every area); pill tooltip without the repeated line and without
  "Service connected..."; Devices keeps only what exists nowhere else (per-output list).
- Owner finding 2026-11-26 (recorded only): Phanteks Glacier One is a 360 AiO with three fans
  (phanteks.com product "Glacier One 360M25 G2 AIO"). In Add hardware it appears twice and as a 240:
  (1) both entries are the owner's library copies in custom-components.json, an `instance.728d8fc1...`
  device copy and a `restored.b7ec5bb2...` legacy-import copy, both "Glacier One M25 Gen2 / pump",
  12 LEDs; the picker lists device copies as products. (2) HardwareArtwork maps category AiO to
  `aio_240_rgb` regardless of size. (3) Name lacks "360"; display rewrites "/ pump" to "/ AiO".
  Owner 2026-11-26: three 120 mm fans plus a fan on the pump cap. phanteks.com lists "LED Number 12"
  for the M25G2-120 D-RGB fan (product/m25g2-120-black-d-rgb/); no zone count (owner assumes 6 zones of
  2 LEDs, unconfirmed) and no pump-cap LED count. D-RGB runs over one Linq6 cable. Unknown, needs a
  hardware test: are the daisy-chained fans separate addresses (36) or mirrored (12), and what the cap
  adds - set a higher LED count on that output, light single addresses and watch.
  Hardware test 2026-11-26 (owner watched, one address lit white at a time via the service pipe, all
  other outputs black; project restored and verified identical afterwards): the whole AiO is on JARGB3
  and uses 8 addresses. The three radiator fans mirror addresses 1-6 (one spot per address, no split
  half-ring like the single M25 fans; not individually addressable). The pump-cap fan ring uses 1-8.
  Both rings start at 3 o'clock and run counterclockwise (seen: fans 1=3h 4=12h 6=10h; pump 1=3h 4=~10h
  6=~8h 7=6h 8=4h; 9-12 dark). Owner decision: place the points evenly over 360 degrees (fans 60, pump
  45 degrees per address), address 1 at 3 o'clock. Model: one AiO component with 8 addresses = three
  6-point fan rings (addresses 0-5) plus one 8-point pump ring (0-7); replaces the 12-LED "pump" ring.
  Method note: probe LEDs must stay inside the 640x400 layout (positions are x20 world units), or the
  layout-bounds mapping moves them off the test image and old effect layers show through.
  Proposed: picker hides or merges identical device copies; AiO artwork by size from name/LED data;
  rename to "Glacier One 360M25 G2 AIO".
- Owner finding 2026-11-26 (recorded only): Help > Keyboard shortcuts is a cramped QMessageBox of plain
  lines (keys and actions mixed, no spacing, info icon). Proposed for R43 polish: same two-column
  key/action table as the Component Editor help, grouped (View, Tools, Selection, Panels), with spacing.
- Owner decisions 2026-11-26 for R43 (recorded, not built):
  - Splash screen with the large banner (`assets/branding/lighting-studio-banner.png`) and a status
    line, shown only while startup runs (no artificial delay), no animation beyond a <200 ms fade
    (none with reduced motion), QSplashScreen. Can be switched off in settings. Header keeps a small logo.
  - Component artwork "Option A": the component defines a housing frame (position + size, aspect
    locked to the artwork) stored in the component definition (new field; existing components get it
    from their current LED bounds on first open). LEDs move inside the frame; the housing never
    stretches. Strict by default: LEDs stop at the frame edge, Alt drags freely (like Alt ignores the
    grid). LED strips: the housing grows in length with the strip. The housing can be moved and
    scaled proportionally as its own object. Cause today: drawHardwareComponentArtwork fits the art to
    hardwareBodyBounds() of the LED positions.
  - Real product photos as housing art where a straight (front/top) view exists, otherwise the SVG;
    shown dimmed in the editor (start ~40% opacity, slightly desaturated; tune in the real window),
    scaled once and cached. Current photos are generic per category and partly in perspective (RAM),
    so they only fit where the view is straight.
- Next: R42 clarify (jargon: endpoint table, profile ID, path, mask text), then R43 quieter + polish.
  Owner tests: R40 wake-up, R41 look and feel.

## Workspace model brief - confirmed by owner 2026-11-26 (impeccable shape)

- Devices = which hardware on which connector. Component library button at the top of Devices. Per connector
  "Connector order..." (was "Wiring"/"Device settings"); disabled with a hint for fixed wiring. No
  "Edit component" button in Devices any more.
- Layout = where parts sit. The single LED-editing entry is "Edit LEDs" in the Layout inspector.
- Effects = what lights. "Custom effects" library moves from the navigator foot to the top next to Add effect.
- Menu bar identical in all areas; inapplicable entries DISABLED, not hidden (replaces owner decision of
  2026-11-18 to hide them).
- Component Editor always full window (Navigator, Inspector, left tool rail hidden; restored on Back).
- Untouched: effect engine, service, drivers, project format. No new look here (that is quieter/R43).
- Builds: R41 = workspace model + harden; R42 = clarify; R43 = quieter + polish. Stop after each build.

## Component Editor UX defects - owner review of R40, 2026-11-26 (NOTHING BUILT YET)

Owner: "noch nichts machen, festhalten". Owner verdict: serious UX defects. Findings, code-checked:

1. Fixed-connector parts (e.g. RAM): Add Shapes, LEDs field, wiring presets, Address/Assign and Danger
   zone are disabled on purpose (`countLocked` in `ComponentEditorPage::showDraft`), but the stylesheet
   has no disabled look, so they look active and do nothing. Whether Name/Manufacturer/Category/Layers
   also failed for the owner is unverified (code does not disable them).
   Owner wants: LEDs field shows the fixed count and is locked; shape buttons stay usable and RESHAPE the
   existing LEDs (LED i -> slot i of the shape, wire order kept).
2. Address/Assign is unexplained in the UI. Owner understood correctly: normal fan = 1:1. Needed for
   shared addresses (double-ring fan) or a data order differing from the drawing. Bug (code-checked):
   `address_` never follows the selection, it keeps the last typed value (initially 1).
   Owner decision: NO "Advanced" section, the field stays visible. Agreed behaviour: one LED selected ->
   field shows its address; several with the same address -> that address; different addresses -> empty
   field with grey placeholder text "mixed" (owner-confirmed wording),
   Assign gives all the typed address; nothing selected -> empty and disabled. Add a short
   explanation (tooltip or one line).
3. Devices "Edit component" and Layout "Edit LEDs" call the same lambda (`editDeviceLeds`,
   LightingWindow.cpp) under two names. Owner: "Murks". Proposal (not decided): Devices = component
   library only (Component Editor button: new/import/export); Layout = the single entry to edit LEDs of a
   placed part; drop the Devices duplicate.
4. The editor inherits dock visibility from the tab it was opened from (Devices: docks hidden, Layout:
   Navigator/Inspector/left tool rail shown and useless there). Owner: "totaler Murks". Agreed: the editor
   always takes the full window, restore docks on Back.
5. Help overlay (`componentHelpOverlay`) has no opaque background: unreadable over the canvas. Make it
   opaque, dim the canvas behind it.
6. Properties column showed a horizontal scrollbar; the Navigator cannot be narrowed below 220 px
   (`sidebarDock->setMinimumWidth(220)`). Owner: the scrollbars showed missing space; item 4 (editor takes
   the full window) fixes it. Navigator min width stays 220 px (owner, 2026-11-26).
7. App-wide: add a visible disabled style for controls that stay disabled.
8. Verification must include screenshots of the real window, not only enabled-flag tests (the old tests
   passed while the UI was unusable).

Open owner decision: item 3 (where the single entry lives; proposal: Layout).

## Build GS-06-R40 - 2026-11-26 (local, not pushed)

- Owner confirmed R39 on hardware: Synapse brightness OFF + Lighting Studio -> mouse shows our colours,
  no hiccup, buttons work, no conflict dialog.
- Resume capture: mouse ready 09:24:04, Synapse sent a few reports at 09:24:05/09:24:30, we wrote
  nothing until 09:25:14. Cause: the service guard (`DeviceConflictMonitor::blocked`) caught Synapse's
  resume burst in its 5 s capture, blocked the endpoint and rechecks only once a minute.
- Fix (owner choice, no extra load): `sustainedWriter()` - a writer blocks only with >= 2 reports/s in
  the capture; applies to the service guard and the editor dialog (both use `findWriters`). Unit test in
  `deviceConflictPolicy`; `findWriters` itself is ETW-bound and not tested offline.
- Delivered as `Downloads/LightingStudio-local-r40.zip` + `.zip.sha256`
  (SHA-256 `3cd33baf4283d598222379ca12995706b038121fa48787f442fccd66c9f2ccbd`), 58 files. 23/23 CTest.
  Not run: installer, resume test on hardware.
- Known gap unchanged: the capture sees only HID SET_REPORT control transfers; suites writing via
  interrupt OUT (hid_write), SMBus or bulk are not detected at all.

## Build GS-06-R39 - 2026-11-26 morning (local, not pushed)

- USB captures (Wireshark/USBPcap on `\\.\USBPcap3`, Basilisk = device 3, 40 s each; files in the
  session scratchpad, not kept): with Synapse 4 lighting "Static", Synapse sends one plain 0x0F/0x03
  colour frame every 5.0 s and never reads the device -> the 5 s hiccup. With Synapse brightness OFF,
  Synapse sent nothing in 40 s; the mouse stayed dark because the device brightness is 0.
- Fix: Basilisk driver sends brightness 255 (0x0F/0x04, NO_SAVE, LED_ID_ZERO, as OpenRGB) on the
  first frame and once a second after that. Intended setup: Synapse keeps running with brightness OFF
  (macros/remaps stay), Lighting Studio drives the colours. Test in `test_peripherals` (reports).
- Delivered as `Downloads/LightingStudio-local-r39.zip` + `.zip.sha256`
  (SHA-256 `33edf5dad2ba1a3c039f32e173794c3a5c7a8a5c3f5a45e3b505fc7753c7421c`), 58 files, includes the
  status-row fix 0131fd0. 23/23 CTest. Not run: installer, real mouse with the new command.
- Unmeasured: whether Synapse sets brightness 0 again on its start, profile switch or resume (the
  1 s refresh would mask it). Our driver still sends the custom-mode report with every frame (26/s);
  unnecessary but harmless, left as is.
- Next: owner installs R39, Synapse brightness OFF + Ignore in the conflict dialog; check the mouse
  shows our effect without hiccup and buttons/macros work; then rethink the conflict dialog for
  suites (suggest "brightness off" instead of terminate).

## After R38 - 2026-11-25 night (local, not built into a ZIP, not pushed)

- Owner ran R38. Component Editor status row jumped on mouse move: the "grid x, y" label grew,
  squeezed the word-wrapped hint onto two lines and the canvas moved. Fixed: grid/zoom labels reserve
  their widest text (`ComponentEditorPage.cpp`, test in `componentEditorInstanceMode`, fails without
  the fix). 23/23 CTest. Not checked by the owner in the real app.
- Razer (owner observation, R38): Synapse 4 (`RazerAppEngine.exe` app-4.0.896, ~10 processes +
  `RzEngineMon.exe`) writes lighting to Basilisk V3 `VID_1532&PID_0099&MI_03`; mouse flickers while
  both run, also after closing the Synapse window (processes stay). "Terminate all" restores our
  output but kills the mouse button functions. Synapse offers no separate lighting module (Chroma app
  not installed). Unmeasured: whether Synapse writes continuously or only on events.
- MSI: owner can uninstall the Mystic Light module in MSI Center separately (keeps the rest).
- Options discussed for Razer, nothing decided or built: (a) save the button mapping to the
  Basilisk's onboard memory in Synapse, then run without Synapse (whether onboard keeps all of the
  owner's functions, e.g. macros, is unverified); (b) "leave device to the suite" from
  `docs/VENDOR_SUITE_COEXISTENCE.md`; (c) Chroma SDK path (unresearched). Open owner questions are in
  that doc.

## Build GS-06-R38 - 2026-11-25 late evening (local, not pushed)

- Cause of the fan noise, measured (boot CPU trace + cdb stack samples): the logon-started tray editor
  (`--background`) rendered its preview every 16 ms on the GUI thread, one core at 100% for the whole
  session. The service itself used ~0.8% of one core for the same lights.
- Fix `db48ec5`: no tray icon, no `--background`, no `Lighting Studio Editor` logon task (the installer
  removes an existing one); closing the window ends the editor. Beside the service a minimized window
  skips the preview render (`setRenderWhenMinimized(false)`, test `minimizedPreviewIdle`).
- Delivered as `Downloads/LightingStudio-local-r38.zip` + `.zip.sha256`
  (SHA-256 `dfed3fa6726996c4ac59842c84fb0342a778178494f1f636a2f5ebed27fc15e8`), 58 files (R37 + the AJAZZ
  component and experimental profile from phase A). 23/23 CTest. Not run: installer, real window, LED output.
- Owner state at that time: service `playback.json` had `enabled=false` since 19:38 (cause unknown), so
  Lighting Studio did not drive the lights; SignalRGB did. Owner wants Lighting Studio to own the lights;
  SignalRGB stays installed only as a code reference and must not autostart.
- Still unmeasured: CPU of the editor with its window visible (one frame seems to take >= 16 ms).
- Boot trace script `scripts/boot_cpu_trace.ps1` (untracked) and its CSVs in
  `%ProgramData%\LightingStudioBootTrace` are kept for a re-measurement; its scheduled task is gone.

## After R37 - 2026-11-25 evening (local, NOT built into a ZIP, not pushed)

State: branch `feat/lighting-studio-ux-redesign`, all local commits unpushed (PR #10 is the draft).
23/23 CTest green in `build/r36` (build: `build\r36-build.cmd`, tests: `build\r36-ctest.cmd`,
single test slots: `build\r37-slot.cmd <exe> -o <file> <slot>`).

- Fixed after the owner's R37 screenshots, offscreen-tested only:
  - Component Editor: the wire path is computed over all layers; edges are drawn only between
    visible LEDs (R37 showed a false dashed 12 -> 25 jump on SWAFAN layer 1).
  - Devices preview: the product photo keeps its aspect ratio (frame grows to the photo ratio instead of
    stretching the photo into the LED bounds). Old behavior since `ae0a68d`, not an R36 regression.
    No automated test; check in the real window.
- Not changed, explained to the owner: ThermalTake Riing Quad v2 has two close rings in the SignalRGB
  data (one grid unit apart, not identical), so 24 px markers overlap until zoomed in. Possible
  follow-up: smaller markers or labels at low zoom; owner has not decided.
- AJAZZ AK35I V4 phase A (`docs/superpowers/plans/2026-11-25-ajazz-ak35i-v4-phase-a.md`):
  Tasks 1-4 done offline (`78bb4a0` encoder vs captures, `bc2e34f` scripted fake HID, `f768d32`
  driver branch + profile `profiles/experimental/ajazz-ak35i-v4.json` + 105-key component,
  `acf2a46` dry-run ACKs for the output review gate). Peripherals module is now API 3.
  The experimental profile is NOT loaded by editor or service (both read `profiles/*.json`
  non-recursively; checked by reading code, not by a test). No hardware I/O has happened.

Next steps, in order:
1. Owner checks in a new build: Devices preview proportions, SWAFAN layer 1 without the false jump,
   layer box / path colors. Then bump to R38 and package (`scripts/package_release.py --runtime
   build/r36/Release`).
2. AJAZZ Task 5 needs explicit owner confirmation of D1 (Settings checkbox "AJAZZ AK35I V4
   (experimental, I own this exact model)", default off, loads the experimental profile). Open
   question before coding: how the service reads editor settings; stop and report if it does not.
3. AJAZZ Task 6: docs (`docs/AJAZZ_AK35I_V4_PROTOCOL.md` status, `docs/HARDWARE_MODULES.md` API 3).
4. Phase B (hardware, with the owner, step by step): START only, then Esc red / F1 green / F2 blue at
   low brightness; verify the 65-byte GET length on Windows hidapi (driver requires exactly 65).
5. Push to PR #10 only after owner approval.

## Build GS-06-R37 - 2026-11-25

- Delivered as `Downloads/LightingStudio-local-r37.zip` with its `.zip.sha256` sidecar
  (SHA-256 `14c44547918478e98dfa76866abf6fe8077f88e72ac43dead1bc5a4b7f3ad421`). R36 plus display-only
  LED layers in the Component Editor (plan `docs/superpowers/plans/2026-11-25-component-led-layers.md`):
  layer box below the tool rail, LAYERS section, PgUp/PgDn and Ctrl+PgUp/PgDn, colored wiring runs
  with dashed jump arrows, SignalRGB import puts LEDs on identical coordinates on separate layers
  (SWAFAN, Freezer 36, CoreLiquid block, Vertagear SL5000). Positions and effects are unchanged. Wiring
  across layers: switch layers with PgUp/PgDn while the Wire tool keeps the pending order (status hint).
- Checks: 22/22 CTest with the R37 ID, same 56-file list as R36, `GS-06-R37` marker inside the ZIP.
  Not run: real window (colors on the dark canvas, layer box placement), installer, physical output.
- Unverified: whether projects that already embed a SWAFAN definition pick up the import layers or keep
  their embedded copy without layers until the component is placed again or edited.
- Next: AJAZZ AK35I V4 phase A (`docs/superpowers/plans/2026-11-25-ajazz-ak35i-v4-phase-a.md`),
  D1 = Settings checkbox: assumed; the owner said "go" after this assumption was stated, confirm before task 5.

## Build GS-06-R36 - 2026-11-25

- Delivered as `Downloads/LightingStudio-local-r36.zip` with its `.zip.sha256` sidecar
  (SHA-256 `b2515c30adb04f1fa536732c8f963896f43ec7fff4fac7627f54b966d555e871`). R35 plus: Devices
  preview renders at the panel size, preview and output endpoint list share the spare height (1:2)
  instead of a trailing spacer, Component Editor shape buttons have icons.
- Built in a fresh `build/r36` tree: the old trees still point at the pre-move paths
  (`Software_Projects/msi-mystic-light`, `Software_Projects/OpenRGB`). `build/r36-build.cmd` uses
  `Lighting-Projects/OpenRGB/OpenRGB/dependencies/hidapi-win`.
- Checks: 22/22 CTest with the R36 ID, same 56-file list as R35, `GS-06-R36` marker in the editor.
  Not run: the new layout in a real window, packaged editor, installer, physical output.

## Build GS-06-R35 - 2026-11-25

- Delivered as `Downloads/LightingStudio-local-r35.zip` with its `.zip.sha256` sidecar
  (SHA-256 `1d905f73c768904a532b9e023658e98f0646244baf1c2d5081c021a068e79083`). Contains R34 plus the
  full-window Component Editor, the Phanteks NV5 MKII internal strip (16 addresses) and GUI tests
  that start without the ctest environment.
- Checks: 22/22 CTest before the build-ID bump, ZIP CRC, same 56-file list as the R34 delivery
  (three JSON files differ only in line endings), `GS-06-R35` marker in the editor. Not run: packaged
  editor, installer, physical output; the Component Editor was only exercised offscreen.

## Build GS-06-R34 - 2026-11-24

- Delivered as `Downloads/LightingStudio-local-r34.zip` with its `.zip.sha256` sidecar
  (SHA-256 `afc145f4c3761a80c4ee849412f10eb74d6c27a9da039946f4236314280ce3b4`). Contains R33 plus the
  photo decode fix, last-workspace-tab restore and anchored effect corner resize (Shift/Alt).
- Checks: 21/21 CTest (installer-plan test excluded), ZIP CRC, same 56-file manifest as R33,
  `GS-06-R34` marker in the editor, SHA-256 of the Downloads copy. Not run: packaged editor,
  installer (not even `-WhatIf`), physical output.

## After R34 - 2026-11-24 (local, not packaged)

- Panels: minimizing no longer records both docks as hidden (`7f6860a`).
- *Edit > Settings...* with "Disconnected devices: Hide (default) / Dim". Components whose
  controller the last scan did not find are hidden on Layout/Effects and not pickable; Devices
  still lists them. Offscreen test only. Open: no automatic rescan on hotplug (manual "Scan
  hardware" or restart); a peripheral on another USB port gets a new placement and the old
  one stays hidden in the project.

## Redesign follow-up - 2026-11-22

- The approved redesign plan (Codex, 2026-11-21) and its implementation status as of 2026-11-24
  are in `docs/UX_REDESIGN_PLAN.md`. Visual rules are in `DESIGN.md` on `docs/impeccable-product-design`.

- Local Windows build GS-06-R33 was delivered as
  `Downloads/LightingStudio-local-r33.zip` with its `.zip.sha256` sidecar.
  Extract it and run `LightingStudio/installer/Install.cmd` to install.
  The package includes the editor, service, installer, uninstaller, runtime
  dependencies, profiles, and component definitions.
- Package checks passed for ZIP integrity, the R32 file manifest, the R33 build
  marker, the SHA-256 of the copy in Downloads, packaged editor `--inspect`,
  and installer `-WhatIf`. The R33 installer was only run in dry-run mode.
- All 21 regular CTest suites passed. The installer-plan test hit a restricted
  HKCU test key and was excluded from the final run.
- Devices actions keep their position when switching from a connector to a component.
  Layout and Devices open the same LED editor for attachable components. Wiring
  shows an address path without the component artwork. The Effects mask inspector
  shows the active brush preset, and source frame clipping lives under Source.
- Native Windows tests exercised these paths on test fixtures. The reported
  fullscreen edge offset was not reproduced in the 2560 x 1440 test fixture.
  Physical LED output and broader Component Lab feature parity remain open.
- 2026-11-25: Custom components dialog and Component Lab replaced by the full-window Component
  Editor (Devices > Component Editor; plan docs/superpowers/plans/2026-11-25-component-editor.md).
  Offscreen tests only; not yet checked by the owner in the real app.
- Review 2026-11-22 (Claude): Codex's tree committed as-is (ae0a68d, local, unpushed). Fix: the
  Devices thumbnail decoded a full-size hardware photo on every preview frame; photos are now
  decoded once, scaled to 512 px and kept in `QPixmapCache`. 22/22 CTest green; not run on the rig.
- The hardware photos add ~19 MB to the repo and the exe (1254-2368 px PNGs, shown at most 176 px).
  Downscaling the source files is recommended before pushing (public repo); not done, owner decision.
- Vendor suites (macros/key remapping) vs. conflict stop: concept in
  `docs/VENDOR_SUITE_COEXISTENCE.md`, waiting for owner answers; nothing built.

## Branching and releases

Single maintainer, so no `dev` branch. Every feature gets its own branch and reaches `master`
through a PR once CI and review pass. A hardware-tested `master` state gets a tag and GitHub
release (`vX.Y.Z`, last: `v0.1.0`); "stable" means the latest release, not `master`.

## Current state

- `master`: PRs #1-#4 and #6 merged.
- PR #5 (`chore/build-r26`, package GS-06-R29, `Downloads/LightingStudio-local-r29.zip`) is open:
  file dialogs start in the home folder; saved projects always end in `.lighting.json` (a
  replace prompt guards a suffixed name that exists); the uninstaller asks only about PawnIO,
  always removes the editor registry settings and never touches `%LOCALAPPDATA%\Lighting Studio`,
  however it is started; a highlighted box names that folder at the end (owner decision
  2026-11-19, replacing the backup copy and the scheduled-task backup as the signed-in user).
- Owner-confirmed on hardware: smooth color playback (R26), live drag, keyboard replug, lighting
  after wake, `.lighting.json` suffix on a typed `test.json` (R28). The uninstall tests of
  2026-11-19 (elevated console, unelevated, Settings > Apps with the scheduled-task backup) covered
  the replaced backup behavior; the new behavior is untested.
- Kept branches: `feat/hardware-photos` (10 transparent device photos for placement, keep),
  `docs/impeccable-product-design`. Worktrees `.claude/worktrees/lighting-studio` and
  `v1-skeleton` still exist; whether they are needed is unknown.

## Open tests

- R28 editor: replace prompt when the suffixed name already exists.
- R29 uninstall via Settings > Apps and via `Uninstall.cmd`: same box naming the kept folder, editor
  registry key `HKCU\Software\Lighting Studio` gone.
- Event-driven presence check: service log at rest.
- LEDKeeper2 stop dialog flow; service pipe access list under other Windows accounts.
- JARGB2: not every intermediate strip position was qualified individually.

## Open work

- Docs, stage 2 (after the usage reset): verify the living references against the code
  (`LIGHTING_EDITOR.md`, `HARDWARE_MODULES.md`, `WINDOWS_SERVICE.md`, `ARCHITECTURE.md`,
  `OUTPUT_SESSION.md`, `NETWORK_PROTOCOL.md`, rest of `MB_800_HID_PROTOCOL.md`) and decide on the
  research files, `hardware-inventory/`, `HP_OMEN_MIGRATION.md`, `HEADER_MASK_CLARITY.md`.
- README screenshot: placeholder until a current screenshot exists.
- Redesign branch: Devices starts with connector setup and offline planning. Layout and Effects
  are direct workspaces. Custom components and Custom effects are stored per user.
  Projects reference components, and service playback carries the required definitions.
  Identify still needs physical qualification for this build; the Phanteks M25 fans are tested on
  hardware (owner, 2026-11-29).
- Conflict detection gaps: interrupt-transfer writes (Vulcan), occasional writers, RAM/GPU; the
  periodic guard skips driven endpoints; hung discovery scan; portable mode keeps its name list;
  OutputPanel joins workers like the old service did. Vendor suites needed for macros (MSI
  Center, Razer, SteelSeries, Roccat, G-Menu) must not be stopped; for MSI Center the dialog
  should suggest switching Mystic Light off (not built). Whether `SignalRgbLauncher.exe`
  restarts a terminated `SignalRgb.exe` is unknown.
- Installer: PawnIO/app update check (not started); DisplayVersion in the Apps entry.
- Projects with the previous six-point M25 geometry keep their existing definition on migration.
  New attachments use the twelve-point model. Use the Component Editor to prepare a replacement
  variant for an existing layout if desired.
- Editor: Move tool does not grab a particle effect (falls back to marquee selection). Effect corner
  resize (2026-11-24) pins the opposite corner and keeps the aspect ratio; Shift frees the aspect,
  Alt scales about the center (offscreen test only, not tried by the owner). Frame clipping is opt-in
  (`clipToFrame`, branch `fix/effect-bounds-resize`, not HW/UI-tested).
- Performance with several simultaneous effects is suspected to drop sharply; not measured.
  Every gradient/pattern source evaluates all canvas pixels per frame.
- IO Shield LED count on MS-7E62 unverified (see `docs/MB_800_HID_PROTOCOL.md`).
