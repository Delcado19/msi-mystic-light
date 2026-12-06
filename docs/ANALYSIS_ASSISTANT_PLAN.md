# Missing-hardware assistant: plan

Status: stage 0 "Check" built 2026-12-06 (owner GO), stages 1-3 not built; see "Build status" at the end. Shaped
with the Impeccable `shape` playbook from the view of a beginner and a power user. Owner decisions are dated;
everything else is a proposal.

## Owner decisions (2026-12-03)

- Result for the user is a **report**, not a driver. The user sends it to us; we build and test the driver.
- Instructions use only **basic functions every vendor app has** (one static colour for everything, off, brightness).
  The assistant never names internal zone ids such as `D_LED1`.
- The assistant **never sends anything** to hardware, not even an unchanged replay of captured packets.
- **Collect everything non-invasive**: Windows data, USB descriptors, files the installed vendor software already
  keeps on disk, read-only vendor SDK calls, documentation. Read-only SDK calls are allowed; driving through an SDK
  is not.
- Only when those sources are exhausted may a **finished driver** run a **zone test**, and only after the user's
  explicit consent (stage 4).
- The unchanged signed USBPcap 1.5.4.0 installer ships with Lighting Studio (see `CONTINUE.md`, item D).

## Owner decisions (2026-12-04)

- The plan is approved as written. Building still needs a separate GO.
- The large colour swatch on the recording pages is allowed: it is content, like the lighting on the canvas.
  All controls of the assistant keep the app's colour scheme (`DESIGN.md`).

## 1. Job and audience

Mode: Operate. The visitor wants one task done: "make Lighting Studio see my hardware".

- **Beginner:** their board or controller does not light up in Lighting Studio. They do not know what a protocol,
  a capture or VID/PID is, may be nervous about drivers, and decide within seconds whether this is worth it.
  They need: what this does, how long it takes, that it is safe, and that they can stop at any time.
- **Power user:** knows Wireshark, wants to see the raw data, check what is recorded and keep a copy.
  They need the details on demand, not a separate expert mode.

Entry point (one, per Product Principle 4): a **"Missing a device?"** button at the end of the device list in
Devices. In the existing empty state ("No compatible controller detected") the same button is the primary action.

## 2. Outcome and proof

The user leaves with a saved report folder/ZIP and, if they want, a prefilled GitHub issue opened in the browser
that they submit themselves. Lighting Studio never uploads anything.

The report contains only what the user saw listed before saving:

| Source | How it is read | Vendor-neutral |
|---|---|---|
| Board maker and model, BIOS version | Windows SMBIOS/WMI | yes |
| USB devices: VID/PID, names, HID report descriptor | Windows device APIs; Windows already read the descriptor | yes |
| Match against known controller families | our own list plus OpenRGB VID/PID lists as reference | yes |
| Windows Dynamic Lighting (HID LampArray) support | Windows API | yes |
| Capture of the selected device per step | USBPcap, filtered to that device | yes |
| User answers ("did everything turn green?") | assistant pages | yes |
| Vendor app files already on disk | read as files | per vendor, see below |
| Read-only vendor SDK calls | only functions proven read-only | per vendor, see below |
| Documentation | optional link or file the user adds (manual, product page) | yes |

Per-vendor extra sources found in the vendor packages (2026-12-03, packages unpacked, nothing executed):

| Vendor | What exists | Status |
|---|---|---|
| MSI | SDK `MLAPI_GetDeviceInfo`, `GetLedInfo`, `GetLedName`: LED counts, zone names | documented; needs the MSI app installed |
| Gigabyte | `rgbcfg.xml` in the Control Center folder: 221 boards by LED id, 304 layouts, 1558 zones with names and positions | file read only. Do **not** load `monocled.dll`: it also exports `dllexp_SaveToBios`, `dllexp_MCU_Rw`. License of the files not found. |
| ASUS | MB HAL COM server `ASUSAuraMBHal.Hal` with `Enumerate`, `GetManualLedCount`; zone names in the binary ("Back IO", "PCH LOGO", "ARGB HEADER") | **Not usable (static analysis 2026-12-06, see below).** The HAL installs `AsIO3.sys` with port and MSR writes. |
| ASRock | `Model.xml` per board in the Polychrome folder: channel names ("RGB LED Header", "Chipset Heatsink", "Addressable", "I/O Armor"), keyed by a hash of unknown input | file read only. Polychrome **flashes controller firmware** (`WriteFW.bat`: `AsrISP /AUTO /FORCE`); it also ships PawnIO 2.0.1. |
| Razer | Chroma/Wyvrn SDKs give category grids only | no use for boards |
| Others (Biostar, NZXT, EVGA, ...) | not researched | vendor-neutral path only |

ASUS HAL, static analysis 2026-12-06 (AacMBSetup 1.6.1.9 from Armoury Crate: WiX bundle -> `AacSetup.msi` ->
`Aac3572MbHal_x64.exe` + `Aac3572MbHal.tlb`; Ghidra 12.1.3 headless, nothing executed or called):

- Type library interfaces: `IAsusAacLedDeviceHal::Enumerate`, `IAacLedDevice::GetCapability/SetEffect/Synchronize`,
  `IAacMotherboard` effect/speed/direction getters and setters, `IAacLedDeviceVariedLedCount::Get/SetManualLedCount`,
  `Get/SetBiosOnOff`, `IAacLedDeviceReset::Reset`.
- Device creation (`MyAacLedDeviceHal::CreateLedDevice`, FUN_140035be0) searches the SMBus controller
  (`FindControllerAddress` -> `GetMasterControllerAddress`) at a fixed list of two addresses. Its register "read"
  (`Ec3572` vtable slot 1, FUN_140027520) is an SMBus **write word** (command 0, data `reg | 0x8000`) followed by a
  read byte from command 0x81; on AMD the write goes through SB SMBus port I/O at 0xB20 (`gs::AmdSbSmbus` slot 3,
  host control 0x0C = word data). PROVEN: the controller search sends write transactions to fixed addresses - a
  trial write. INFERRED, caller not traced (FUN_140035be0 is only reached through a pointer): that `Enumerate` or
  the COM object setup runs this search.
- `GetManualLedCount` (ADDR_STRIP_Aura50) takes `Global\asusaurausb` and calls into the USB controller object;
  it is a hardware access, not a cached value. Not proven read-only.
- Decision consequence: the assistant does not create or query `ASUSAuraMBHal.Hal`. ASUS boards use the
  vendor-neutral path (SMBIOS, USB descriptors, capture of the Aura USB controller).

What a capture can and cannot prove:

- With "everything one colour" the capture shows packet format, colour byte order, checksum, command sequence and the
  number of channel blocks. It does **not** show which block belongs to which header. That mapping comes from the
  vendor files/SDK above, from a per-area step if the vendor app offers one, or finally from the stage-4 zone test.
- A static colour proves nothing about **live effects**. Only a vendor mode that streams (music or screen sync)
  shows whether the board accepts per-frame colours. Without it the report leaves "live effects" open, and per the
  live-effects-only rule we cannot promise support.
- Boards whose lighting sits on SMBus, not USB, produce an empty capture. The assistant says so plainly and still
  saves the report.

## 3. Direction

Inside the established world (`DESIGN.md`, "Control Desk in the Ice"); no new visual language. Same construction
as the Untested hardware dialog: translucent dark panel, one Ice Cyan primary action, 1px rule lines, no shadows.

Structure: one modal assistant window, one task per page, a left rail with the four stages, "Step 3 of 8" above
the page title. Primary button **Next** is enabled only when the page's task is done or explicitly skipped.
**Back** and **Cancel** are always available; Cancel keeps nothing unless the user chooses to save what exists.

Focal moment: the recording pages. The requested colour is shown as a large swatch (content, like the user's
lighting on the canvas; the chrome stays monochrome), beside a live indicator "Data from your device: seen /
not yet". This is the one place the beginner needs reassurance that something is happening.

Power-user layer: every page has a collapsed **Details** section (device path, VID/PID, interface, report ids,
packets per step, the bytes that changed since the previous step, raw SDK values, capture file path). Beginners
never have to open it.

## 4. Flow

### Stage 0: Check (reads only, no tools)

1. Intro page: what the assistant does, about 10 minutes, may need one restart, nothing is sent to your hardware,
   nothing leaves your PC unless you send it. Buttons: Start / Not now.
2. Pick the missing hardware: list of USB devices that are lighting candidates, plus "My motherboard lighting".
   Device names come from Windows; known families are labelled.
3. Shortcuts that end the assistant early:
   - device has a profile under Untested hardware → offer to open that dialog;
   - device speaks Windows Dynamic Lighting → say it can be supported without a capture, add it to the report;
   - device or board is known to run built-in effects only → say so honestly; no report needed.

### Stage 1: Tools

- One card per tool: what it is, why it is needed, risk, whether a restart follows. USBPcap card states the open
  Windows 11 BSOD report (desowin/usbpcap#146) and the reboot.
- Separate consent per tool, then a run test with a plain result ("USBPcap is ready").
- After a restart the assistant resumes on the same page.
- Never install vendor software. Work only with what is installed. Warn once: "Some vendor apps update the firmware
  of your lighting controller when they start. That is the vendor app's behaviour, not Lighting Studio's."

### Stage 2: Recording

Before the first step: "Close other RGB apps except your board maker's app. Don't type while recording."
The assistant names the vendor app by the board maker (Mystic Light / MSI Center, RGB Fusion / Control Center,
Aura Sync / Armoury Crate, Polychrome) with "or your RGB app" as fallback.

Steps (each: one instruction, a hint about naming, Skip if the app cannot do it):

1. Start recording, then open the vendor app.
2. "Set all lighting to one static colour: **green**." Hint: "Often called Static, Steady or Fixed. If your app
   has Sync or All devices, turn it on." Then: "Did everything in your PC turn green?" Yes / Some parts did not /
   Nothing changed. "Some parts did not" opens a picture choice (board, fans, strip, RAM, cooler, GPU) of what
   stayed; those parts likely sit on another controller.
3. Red, then blue.
4. Optional mixed colour for apps that accept RGB numbers (R 16, G 32, B 48), to locate byte order.
5. Lighting off.
6. Half brightness, if the app has a brightness control.
7. Optional: "Can your app set one area on its own? Set one area to red and type its name exactly as your app shows
   it." This records the vendor's own on-screen label.
8. Optional: "Does your app have a mode that follows music or the screen? Turn it on for 10 seconds." Explains it
   decides whether live effects are possible.

If no data was seen after a step: "We did not see anything yet. Did you press Apply in your app?" with Retry /
Skip.

### Stage 3: Report

- Plain summary: what was found, what is still unknown (zone mapping, live effects), what happens next.
- Optional: add documentation (manual or product page link, or a file).
- File list with sizes before saving; the user can remove items. Save as ZIP or open the folder.
- "Open GitHub issue" opens the browser with title and text prefilled; the user attaches the ZIP.
- Offer to uninstall USBPcap.

### Stage 4: Zone test (later, with a finished driver)

Not part of the assistant run. When we ship a driver built from the report, it arrives as an untested profile.
Only if the non-invasive sources left the mapping open, the profile offers a zone test after explicit consent:
"Channel 1 is now white. Where do you see it?" with the same picture choice. Uses the existing Untested hardware
warning and consent.

## 5. States and ranges

- No vendor app installed → stage 2 skipped, report from reads only.
- SMBus board → capture empty, explained, report saved.
- Several candidate devices → user picks; each run records one device.
- Tool declined → continue without capture.
- Restart mid-flow → resume.
- Cancel at any page → nothing kept unless saved.
- Capture too large → cap per step (size to define), noted in the report.

## 6. Privacy and safety

- Capture filtered to the selected device; the warning "don't type while recording" stays visible on recording
  pages. USBPcapCMD's device filter (source 1.5.4.0, checked 2026-12-04) isolates by USB address per root hub, in
  the kernel (`USBPcapDriver/USBPcapURB.c:428`): a keyboard with its own address is not captured. Limits: invalid or
  not-yet-assigned addresses pass the filter (`USBPcapHelperFunctions.c:998`), and a re-plugged device that reuses
  the selected address is captured. Command: `USBPcapCMD.exe -d <root hub> --devices <address> -o <file>`; never
  `-A`, `--capture-from-new-devices` (off by default, `cmd.c:1406`) or `--devices 0`.
- No writes, no replay, no loading of vendor DLLs that mix reads and writes, no vendor-software installs.
- The report shows every file before saving; nothing is uploaded by Lighting Studio.

## 7. Constraints and open points

- Qt 6 Widgets, Windows only; UI text in English like the rest of the app.
- Reuse: `UntestedHardwareDialog` patterns, `studioToolIcon`, theme roles from `StudioTheme.h`, hardware photos in
  `assets/hardware/photos/` for the picture choice.
- Low system load: capture runs only while the assistant is open.
- Open:
  - ASUS COM calls: closed 2026-12-06, none is usable (enumeration writes to SMBus; see section 2);
  - license of Gigabyte `rgbcfg.xml` and ASRock `Model.xml` (read from the user's install only; never copy into
    the repo until clarified);
  - input of ASRock's model hash and the bytes after the family id in Gigabyte's LED id;
  - our installer upgrading a PawnIO 2.0.1 that Polychrome installed: untested. Owner decision 2026-12-06: stays
    marked untested; no driver downgrade on a real system to test it (the owner's PC already runs 2.2.0);
  - GitHub issue template content.
- Skipped on purpose: importing an existing capture file, building a driver locally, any automatic upload.

## 8. Build status

Stage 0 "Check", built 2026-12-06 (`src/editor/MissingDeviceAssistant.{h,cpp}`, entry: Devices > "Missing a device?",
primary while no controller is found). Tests `missingDeviceAssistantReadsOnly` (editor) and `reportDescriptor`
(hid_backend). Not seen by the owner; not run against the owner's real devices.

- Reads only: `main.cpp` supplies the Windows board/BIOS registry values and the HID enumeration; the dialog holds no
  `IHidDevice`. The report descriptor is read for the chosen device only. PROVEN from the hidapi 0.14.0 Windows source (hid.c):
  `hid_get_report_descriptor` calls only `HidD_GetPreparsedData` and sends no report. INFERRED: the rebuild helper
  (`hidapi_descriptor_reconstruct.c`, not read) does no device I/O.
- Classification uses the editor's own rule (`LightingWindow::profileDetectable`): already supported, untested
  profile (button to Untested hardware), Settings opt-in (AJAZZ AK35I V4; button to Settings, the text says a restart is needed), Windows Dynamic
  Lighting (usage page 0x59), unknown.
- Report: one JSON file through a save dialog, shown in Details first; the user can untick items. It holds no device
  path, serial number, user or computer name.
- R76 (owner report 2026-12-06): the pick list shows every USB HID device; the first filter (vendor pages
  0xFF00+ and 0x59) hid the owner's Razer Basilisk V3, which OpenRGB drives over consumer page 0x0C. Windows
  placeholders in parentheses are dropped from names. Descriptors are read for every collection of the chosen device.
- Deviations from the plan, on purpose for this stage: no ZIP (one file until captures exist), no prefilled GitHub
  issue, no OpenRGB VID/PID labels (license check first), no "built-in effects only" shortcut (no data source in the
  repository yet). The stage rail shows Tools and Recording as "coming later".
