# Missing-hardware assistant

Entry: Devices > **Missing a device?** (primary action while no controller is found), or **Check...** in the notice that
appears by itself (below). Result for the user is a report
they send us; we build and test the driver.

## Status

| Stage | Status |
|---|---|
| 0 Check (board/BIOS, HID list, report descriptor of the chosen device, classification, JSON report) | built 2026-12-06 (R76); tests `missingDeviceAssistantReadsOnly`, `reportDescriptor`; owner-confirmed on real devices (2026-12-19) |
| 0 Check, extension: unasked notice, OpenRGB names for unknown IDs, devices without HID | built 2026-12-27; tests `missingDeviceAssistantReadsOnly`, `device_inventory` (Windows), `linux_system` (Linux), `test_known_hardware.py`; on the owner's PC the USB list equals Windows' own (2026-12-27; the AGON monitor was not connected by USB); the notice was not yet seen on a real unknown device |
| 1 Tools (USBPcap install with consent) | not built |
| 2 Recording (static green/red/blue, off, brightness, optional area and music/screen mode) | not built |
| 3 Report as ZIP, prefilled GitHub issue | not built |
| 4 Zone test with a finished driver, after explicit consent | not built |

## Stage 0 as built

**What is listed.** The board, every HID device, and from `src/platform/DeviceInventory*.cpp` every USB device (hubs and the
parts of a composite device are left out), every graphics card and, on Windows, the memory modules.

| System | Source | Not available |
|---|---|---|
| Windows | SetupAPI (present devices), SMBIOS table via `GetSystemFirmwareTable`, BIOS registry key | - |
| Linux | `/sys/bus/usb/devices`, `/sys/bus/pci/devices`, `/sys/class/dmi/id` | memory modules (that table is readable by root only); graphics card names |

These are lists the system already has: no device is opened, nothing is sent, no SMBus access. Never copied: serial numbers,
instance IDs, device paths, the Windows friendly name (a user can put a personal name there). Reading takes about 7 ms on the
owner's PC. The report descriptor is still read only for the device the user picks.

**Answers.** Supported, untested profile, Settings opt-in, Windows Dynamic Lighting, and:
- *OpenRGB lists the same ID as ...*: from `assets/reference/known-hardware.json` (1146 USB IDs, 895 graphics cards by all four PCI
  IDs), built by `scripts/known_hardware.py`. All names of a shared ID are shown. It is a hint: an ID does not prove the
  model, and an entry does not mean that we can support the device (live effects, protocol, risk are separate questions).
- *Not reached*: a graphics card has a profile, but the last scan did not find its lighting (always so on Linux).
- Graphics cards and memory count as supported only if the last scan found them. Memory has no usable ID, so one supported
  module makes all of them "supported"; otherwise the answer is unknown.

**Unasked notice.** After every scan (start, **Scan hardware**, hotplug) a line on Devices names all connected hardware that no
usable profile covers and that either has an untested or opt-in profile or is in the reference list. **Check...** opens the
assistant with the first one selected, **Hide** silences the named devices for good (setting `devices/hiddenUnknownHardware`; the
assistant still lists them). The status bar says it when a device newly appears. Other unknown devices (webcam, drive) and memory
never cause a notice. With the installed service the first scan starts when the service has answered.
Limit: on Linux only HID devices trigger the automatic rescan; any other USB device appears after the next scan.

**Left out of the reference list:** Realtek RTL9201/9209/9210/9220. These bridge chips sit in many SSD enclosures; OpenRGB asks each
one whether it has lighting, so the ID alone would produce false notices (seen with the owner's enclosure).

## Rules (owner 2026-12-03/04)

- The assistant never sends anything to hardware, not even a replay. Driving through an SDK is not allowed; read-only SDK
  calls are.
- Collect everything non-invasive first: Windows data, USB descriptors, vendor files already on disk, documentation.
- Instructions use basic functions every vendor app has (one static color, off, brightness); no internal zone IDs.
- Unchanged signed USBPcap 1.5.4.0 installer ships with Lighting Studio. Plan approved; each stage needs its own GO.
- The large color swatch on recording pages is allowed; all other controls keep the app's color scheme.

## Per-vendor sources (vendor packages unpacked, nothing executed)

| Vendor | Source | Status |
|---|---|---|
| MSI | SDK `MLAPI_GetDeviceInfo`, `GetLedInfo`, `GetLedName` | documented; needs the MSI app |
| Gigabyte | `rgbcfg.xml` (221 boards, 304 layouts, 1558 named zones) | file read only; never load `monocled.dll` (exports `SaveToBios`, `MCU_Rw`); license unknown |
| ASUS | MB HAL COM `ASUSAuraMBHal.Hal` | not usable: its controller search writes to SMBus (Ghidra, 2026-12-06); `GetManualLedCount` is a hardware access |
| ASRock | `Model.xml` per board (keyed by an unknown hash) | file read only; Polychrome flashes controller firmware and ships PawnIO 2.0.1 |
| Razer | Chroma/Wyvrn SDK | category grids only, no use for boards |
| Others | - | not researched |

## Open

| Item | Status |
|---|---|
| License of Gigabyte `rgbcfg.xml`, ASRock `Model.xml` | not found; never copy into the repo |
| Our installer upgrading Polychrome's PawnIO 2.0.1 | not tested (owner: no downgrade test) |
| Capture size cap per step; GitHub issue template | not defined |

## Design (stages 1-4, proposal)

Mode: Operate. The visitor wants one task done: "make Lighting Studio see my hardware".

- **Beginner:** their board or controller does not light up in Lighting Studio. They do not know what a protocol,
  a capture or VID/PID is, may be nervous about drivers, and decide within seconds whether this is worth it.
  They need: what this does, how long it takes, that it is safe, and that they can stop at any time.
- **Power user:** knows Wireshark, wants to see the raw data, check what is recorded and keep a copy.
  They need the details on demand, not a separate expert mode.

Entry point (built; the notice above the list was added 2026-12-27 as a second way in): a **"Missing a device?"** button beside **Scan hardware** in the
Devices title row. In the existing empty state ("No compatible controller detected") the same button is the primary action.

#### Outcome and proof

The user leaves with a saved report folder/ZIP and, if they want, a prefilled GitHub issue opened in the browser
that they submit themselves. Lighting Studio never uploads anything.

The report contains only what the user saw listed before saving:

| Source | How it is read | Vendor-neutral |
|---|---|---|
| Board maker and model, BIOS version | Windows SMBIOS/WMI | yes |
| USB devices, graphics cards, memory: IDs and names; HID report descriptor | system lists; the system already read the descriptor | yes |
| Match against known hardware | our profiles, then the OpenRGB list as reference | yes |
| Windows Dynamic Lighting (HID LampArray) support | Windows API | yes |
| Capture of the selected device per step | USBPcap, filtered to that device | yes |
| User answers ("did everything turn green?") | assistant pages | yes |
| Vendor app files already on disk | read as files | per vendor, see below |
| Read-only vendor SDK calls | only functions proven read-only | per vendor, see below |
| Documentation | optional link or file the user adds (manual, product page) | yes |

What a capture can and cannot prove:

- With "everything one colour" the capture shows packet format, colour byte order, checksum, command sequence and the
  number of channel blocks. It does **not** show which block belongs to which header. That mapping comes from the
  vendor files/SDK above, from a per-area step if the vendor app offers one, or finally from the stage-4 zone test.
- A static colour proves nothing about **live effects**. Only a vendor mode that streams (music or screen sync)
  shows whether the board accepts per-frame colours. Without it the report leaves "live effects" open, and per the
  live-effects-only rule we cannot promise support.
- Boards whose lighting sits on SMBus, not USB, produce an empty capture. The assistant says so plainly and still
  saves the report.

### 3. Direction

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

### 4. Flow

#### Stage 0: Check (reads only, no tools)

1. Intro page: what the assistant does, about 10 minutes, may need one restart, nothing is sent to your hardware,
   nothing leaves your PC unless you send it. Buttons: Start / Not now.
2. Pick the missing hardware (built, see "Stage 0 as built").
3. Shortcuts that end the assistant early:
   - device has a profile under Untested hardware → offer to open that dialog;
   - device speaks Windows Dynamic Lighting → say it can be supported without a capture, add it to the report;
   - device or board is known to run built-in effects only → say so honestly; no report needed.

#### Stage 1: Tools

- One card per tool: what it is, why it is needed, risk, whether a restart follows. USBPcap card states the open
  Windows 11 BSOD report (desowin/usbpcap#146) and the reboot.
- Separate consent per tool, then a run test with a plain result ("USBPcap is ready").
- After a restart the assistant resumes on the same page.
- Never install vendor software. Work only with what is installed. Warn once: "Some vendor apps update the firmware
  of your lighting controller when they start. That is the vendor app's behaviour, not Lighting Studio's."

#### Stage 2: Recording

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

#### Stage 3: Report

- Plain summary: what was found, what is still unknown (zone mapping, live effects), what happens next.
- Optional: add documentation (manual or product page link, or a file).
- File list with sizes before saving; the user can remove items. Save as ZIP or open the folder.
- "Open GitHub issue" opens the browser with title and text prefilled; the user attaches the ZIP.
- Offer to uninstall USBPcap.

#### Stage 4: Zone test (later, with a finished driver)

Not part of the assistant run. When we ship a driver built from the report, it arrives as an untested profile.
Only if the non-invasive sources left the mapping open, the profile offers a zone test after explicit consent:
"Channel 1 is now white. Where do you see it?" with the same picture choice. Uses the existing Untested hardware
warning and consent.

### 5. States and ranges

- No vendor app installed → stage 2 skipped, report from reads only.
- SMBus board → capture empty, explained, report saved.
- Several candidate devices → user picks; each run records one device.
- Tool declined → continue without capture.
- Restart mid-flow → resume.
- Cancel at any page → nothing kept unless saved.
- Capture too large → cap per step (size to define), noted in the report.

### 6. Privacy and safety

- Capture filtered to the selected device; the warning "don't type while recording" stays visible on recording
  pages. USBPcapCMD's device filter (source 1.5.4.0, checked 2026-12-04) isolates by USB address per root hub, in
  the kernel (`USBPcapDriver/USBPcapURB.c:428`): a keyboard with its own address is not captured. Limits: invalid or
  not-yet-assigned addresses pass the filter (`USBPcapHelperFunctions.c:998`), and a re-plugged device that reuses
  the selected address is captured. Command: `USBPcapCMD.exe -d <root hub> --devices <address> -o <file>`; never
  `-A`, `--capture-from-new-devices` (off by default, `cmd.c:1406`) or `--devices 0`.
- No writes, no replay, no loading of vendor DLLs that mix reads and writes, no vendor-software installs.
- The report shows every file before saving; nothing is uploaded by Lighting Studio.
