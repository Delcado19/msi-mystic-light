# Lighting editor

Reference for the editor's behavior. Current state and open checks: `CONTINUE.md`. History: `git log -p -- docs/LIGHTING_EDITOR.md`.

## Status

| Item | Status |
|---|---|
| Editor, effects, Layout, Component Editor | in daily use by the owner |
| Identify flash on real fans | owner-confirmed (2026-11-15); from the redesigned Devices page 2026-12-19 |
| Live drag output, MSI configuration-first packet order | owner-confirmed (2026-10-25, R28) |
| GPU preview: RTX 5080, AMD, WARP | tested (picture tests) |
| GPU preview: Intel, OpenGL (Linux included), Metal | not tested |
| Physical color calibration, Photoshop blend parity | not claimed |
| Particle glow on real fans | simulated only |

## Workspaces

- **Devices**: which hardware sits on which connector; discovery, attaching, output state. First launch opens it.
- **Layout**: where parts sit (position, scale, rotation, grid). The only entry to edit a placed part's LEDs is
  **Edit LEDs** in the Layout inspector.
- **Effects**: what lights (layers, masks, motion).
- The menu bar is the same everywhere; entries that do not apply are disabled, not hidden. Settings: **File > Settings...**.
  It stays inside the window even where the desktop offers a global menu (KDE); not yet confirmed on Linux.
- Reopening restores the project (or recovery copy) and the last workspace tab (`window/workspace`).
- Layout and Effects share camera and zoom and keep their selections. Workspace changes never stop output.
- Window narrower than 1180 logical pixels collapses the inspector once. **Panels** / View hide Navigator (Ctrl+Shift+L)
  and Inspector (Ctrl+Shift+P); F6/Shift+F6 cycle focus. Window state version 6: older dock layouts reset once.
- Layout has a fullscreen button (Escape returns); Effects has none.
- `--editor` skips the startup process-conflict dialog. Linux has no conflict check, so no dialog appears there.

## Canvas basics

- Wheel zooms, middle drag / Space+drag / Hand (H) pans. Fit, Zoom in/out and a minimap (only when content exceeds the
  view) exist. Dragging hardware near an edge auto-scrolls (up to 720 px/s).
- Effects keeps a fixed 640x400 raster. Layout grows to include every LED; the effect image is stretched over the
  Layout bounds, and preview, sampling and output share that mapping (moving a part beyond the edge shifts what the
  others sample).
- **Snap to grid** (Align / Snap menu): on by default, spacing 10 (1..100), Ctrl+Shift+G toggles, Alt bypasses. Rotation
  snaps to 15 degrees. Also there: Canvas grid, Color stop step, Smart guides. The grid is never drawn into output.
- **Labels** (eye in the canvas header): off by default; hold L to show them temporarily.
- **Preview scope**: shows one output; other outputs' housings, outlines and LEDs dim, without numbers. Output is unchanged.
- **View > Show separate hardware preview** (Effects, off by default): a second pane with the whole layout, software
  rendering only (no device readback).

## Layers and masks

- **New layer** = transparent paint layer. **New group** = container without its own source; one level only, no nested
  groups. Children compose first, then the group's mask, opacity and blend mode apply.
- New library effects go into the selected group (or beside a selected child); otherwise they become a root layer.
- Top row = top layer. Eye toggles visibility (Space in the list). Drag, Move up/down or Ctrl+PgUp/PgDn reorder.
- Opacity 0..100 % (stored inverted as `transparency`). Blend: Normal, Multiply, Screen, Overlay.
- Masks: white reveals, black hides, gray is partial. Brush (size, hardness, opacity) or black-to-white gradient. Fill,
  invert, bypass, grayscale preview. **Hide**/**Reveal** select Pencil at 0/100 %; Eraser always hides.
- Erasing or drawing on a procedural or image source edits its mask or creates a paint layer; it never flattens the source.
- Masks stay in canvas coordinates unless **Follow effect movement** is on (then geometry and motion move the mask).

## Tools

Move (V), Pencil (B), Line (I), Rectangle (U), Ellipse (O), Gradient (G), Fill (F), Eraser (E), Crop (C), Hand (H).

- Move: drag inside the frame moves; corner grips keep the opposite corner and the aspect ratio (Shift free, Alt about
  the center); the round grip rotates and is always drawn on top, also in the header band. Frames may reach beyond the
  canvas. Arrow keys move 1 unit, Shift+arrows 10.
- Pencil, Eraser, Line, outlined shapes: size 1..320 px. A stroke is one undo step; Escape discards a draft.
- Gradient: a new drag creates a gradient object; existing endpoints edit it.
- Fill floods connected pixels; on a procedural source it fills a new paint layer.
- Gestures do not toggle playback; Escape, tab switch or history change cancel an unfinished gesture.
- Color picker: pipette samples anywhere on the desktop (one overlay per screen).

## Sources

| Group | Sources |
|---|---|
| Basic | Static Color, Linear/Radial/Conical Gradient, Stripes, Waves, Image, Paint |
| Shapes | Circle, Ring, Star, Heart, Triangle, Hexagon, Diamond, Cross, Moon |
| Patterns | Gradient Pinwheel, Spiral, Visor, Sine Wave, DNA, Pixel Fill, Checkerboard, Kaleidoscope, Plasma, Ripples, Radar |
| Organic and noise | Voronoi, Fireplace, Lava Lamp, Lightning |
| Particles | Rain, Orbit, Fireflies, Burst, Starfield, Fireworks |
| Other | Chase (along connector addresses), Multizone (template with four regions) |

Aurora still loads but is not offered for new layers. These are our own implementations, not SignalRGB imports
(`EFFECT_BACKLOG.md`).

![Native pattern examples](images/native-patterns.png)

- Gradients: 2..16 movable stops, interpolated premultiplied. Moving gradients loop back to the first color.
- Pattern rate: -600..600 cycles/min in the UI (stored -10..10 per second); 0 freezes, negative reverses. Repetitions 1..64.
- Chase: color, speed (addresses/s), length, direction; needs a configured software connector. Motion offers only
  intensity and color animation for it.
- **Limit source to its frame** (Source tab, under Blend mode, off by default, `advanced.clipToFrame`): gradients,
  patterns and particles draw only inside their frame. Images are always cut to their frame (row checked and greyed).
  Shapes, Static Color, Paint and Chase do not offer it.
- Particles without the limit cover the whole canvas: Rain and Fireflies flow and wrap; Orbit, Burst, Starfield, Fireworks
  and Lightning spread from the frame center over a round 755 px field. New particle frames are 120x120.
- **Glow** (0..60, slider 0..40; Rain, Orbit, Fireflies, Burst, Starfield): soft lights with a tail, exact palette colors.
  New sources start at 16; projects saved before keep 0.
- Starfield **Spiral** (-360..360 degrees): stars turn on their way out.

![Additional effects](images/extended-effects.png)

### Parameter ranges in the UI

Stored ranges can be larger; older values outside the UI range stay unchanged.

| Parameter | UI range |
|---|---|
| Particle count, speed | 1..200, 0..200 (Fireworks: count 1..400, speed 0..120; Lightning: bolts 1..12) |
| Particle radius | 1..20 |
| Drift X/Y | -500..500 px/s |
| Zoom, horizontal/vertical distortion | 0..50 |
| Spin, hue rotation | -90..90 (stored -360..360 degrees/s) |
| Pulse, breathe, palette rate | 0..60 cycles/min |
| Trails | 0..1 s (stored 0..2 s) |
| Band width, amplitude, grid cells, Voronoi sites, flame detail | 1..25 %, 0..40 %, 2..32, 4..24, 1..16 |

## Motion and color

- Spin, Pulse, Breathe, Drift, Zoom, Warp (horizontal and vertical distortion), Trails, Color cycles, Hue rotation;
  0 disables each. Modulation happens before masks, opacity and blending.
- Distortion samples with clamped edges (it does not wrap).
- Drift wraps sources around the 640x400 canvas; angle gradients (Pinwheel, Spiral, Conical) wrap their center (issue #8).
  Images without drift stop at the canvas edge; drifting images wrap (owner 2026-12-07).
- **Apply motion to all visible layers** copies the selected layer's animation in one undo step; locked objects keep theirs.
- Color editor: SV square, hue strip, HSV/Hex/RGB, recent swatches, live preview; Apply = one undo step, Cancel restores.
- Numbers show whole display units; an approximation mark shows a stored value between steps. Right-click a slider
  number or Alt+R resets it.

## Images

- Import PNG, JPEG, WebP, GIF, BMP (first frame only). Pixels are embedded losslessly.
- A new import gets a frame in the image's aspect ratio, as large as fits 640x400, centered. Older projects keep theirs.
- Fit whole image / Fill and crop differ only after a free (Shift) resize.
- Crop (C): drag a rectangle, Enter or double-click applies, Escape cancels; Reset image crop restores the whole image.
- Limits: 16 MiB file, 4096 px per side, 16M decoded pixels in total.
- Each picture's PNG is encoded once and cached (R81), so the service stream does not re-encode photos.

## Preview and playback

- One button: green Play / red Stop. Stop holds the frame; it does not stop devices. Time and playback never dirty the
  project.
- Timer: 33 ms (about 30 fps), 16 ms while a mouse button is down. A minimized window beside the installed service
  skips rendering; the portable editor keeps rendering because its frames drive the hardware.
- **Draw the preview with the graphics card** (File > Settings, on by default, applies after a restart): Qt RHI (Direct3D
  11 on Windows, OpenGL elsewhere). Shapes, particles and images come from the processor as layer pictures; everything
  else is computed on the card. LED colors always come from the processor. Falls back to the processor while a mask is
  edited, for one channel, the separate hardware preview, no usable device, or more than 64 steps, 16 masks or 16 pictures.
- **Show performance in the status bar** (off by default): fps, ms per frame, CPU (100 % = one core), GPU on/off.
- Measurement switch: environment variable `LIGHTING_EVENT_PROFILE=<file>` appends the busiest main-thread events once a
  second (`src/EventProfiler.h`).

## Devices

- Layout (owner 2026-12-08): the left column holds the title row (**Scan hardware**, **Missing a device?**, **Component
  Editor**), the action bar for the selection, a notice about unknown hardware when there is any, the list, and below it the output footer for everything (**Resume all
  output**, **Stop all output**, **Resolve conflicts...** with the service; the status line in both modes). The right
  column shows only the chosen connector: its name with **Connector settings...** beside it, details and preview.
- One list (device > connector > component) with one action bar: **Attach component...**, **Pause selected**, **Resume selected** (enabled only
  for a choice with an output; a component row stands for its connector), **Identify**, **More**
  (component entries, Rename device..., Try again, Assign to another device..., Remove device from project, Import previous hardware
  layout...). A device row acts on all its connectors that have an output. The state column shows the output state with
  a drawn symbol (Running green, Stopped red, Conflict yellow, Paused blue, Connecting an Ice Cyan dot; other states
  text only); a device whose connectors differ shows "Mixed". **Resume selected** and **Resume all output** show
  **Connecting** at once; the dot pulses (1.2 s, all rows in step, still when the desktop turns UI effects off) until
  the first report that differs, or 10 s, then a status bar note. Errors and hints are the state's tooltip. Same list with the service and portable.
- Each device has one name everywhere: **More > Rename device...** sets your own (max. 64 characters, empty restores
  the product name, undoable, saved in the project as `deviceNames`); otherwise the profile name, " #n" among
  identical devices (ordered by endpoint). The name moves with **Assign to another device...**.
- Boards list their connectors as printed (`JARGB_V2_1`, `5 V ARGB`). JRGB1 (12 V) is disabled: no test hardware.
- **Attach component...**: header, remaining address count, search with type and manufacturer filters, My components
  before Built-in, **New component...** / **+ Create "<text>"** quick form.
- **Identify** (action bar) or right-click **Flash component (identify)** (Layout): the part lights white for 2 s, other
  software chains go dark; shared addresses light too. Not saved, no undo entry.
- **Connector settings...**: chain order, **Starts at LED** per device, **One after another** / **Splitter cable** /
  **Custom**. Overlapping devices share outputs; the higher one supplies the colors (`= #1` chips on the canvas).
  Fixed devices get **Device settings** (output mode and clock only).
- Discovery reads descriptors and board identity without opening HID. Hotplug rescans 1.5 s after the last
  `WM_DEVICECHANGE`. One missing plus one new device of the same kind: the setup moves over (undoable).
- Absent devices: hidden on Layout/Effects by default (File > Settings > Disconnected devices: Dim), listed in Devices.
  Unplugged devices (state **Not connected**) sit in the closed branch **Not connected (n)** at the end of the list;
  it stays open once opened. **More > Assign to another device...** (same product) and **Remove device from project**
  work only for them; after 30 days (service) one prompt offers removal.
- **Missing a device?**: lists the board, USB devices (also without HID), graphics cards and, on Windows, memory; tells
  whether a profile exists, is untested or needs a Settings opt-in, else which models OpenRGB lists under the same ID (a
  hint, not proof), else that it is unknown. **Save report...** writes JSON without paths, serial numbers, user or computer
  name. Reads only; no hardware writes (`ANALYSIS_ASSISTANT_PLAN.md`).
- Notice above the list: after a scan it names connected lighting hardware without a usable profile. **Check...** opens the
  assistant with the first one selected, **Hide** silences it for good (`devices/hiddenUnknownHardware`).
- **File > Untested hardware...**: profiles with `"untested": true` stay undetected until enabled here; enabling asks two
  Yes/No/Cancel boxes (No default): `⚠️ WARNING` with the risk and no-liability text, then `⚠️ SECOND WARNING` about
  permanent damage. Setting `devices/untestedEnabled`.
  A device the project already uses stays detected. Untested boards never get the automatic I/O shield assignment;
  untested standalone devices are placed and receive data after the next scan. The service is not gated.
- Old app settings (`%APPDATA%/MsiMysticLightApp/settings.json`) can restore connector chains (not effects) in a new
  session, through the same gate.

## Layout

- Select a part: frame with corner grips (resize about the opposite corner) and a round rotate grip. Header groups move
  as a whole by their label. One undo step per gesture.
- X/Y, scale 1..10000 % and rotation -360..360 in the inspector. Component units are 20 canvas px.
- Photos and drawings are shown at 40 % brightness, one fifth saturation (Devices and Attach keep full color).
- Dragging a part streams its new sample positions to the output before release; Escape restores.

## Component Editor

Opened from Devices (library) or Layout > **Edit LEDs** (one placement; **Apply** stores a variant in the project).
Always full window; **Back** asks Save/Discard/Cancel for unsaved edits.

- List: My components, Device copies (`instance.*` / `restored.*`), Built-in (view only; **Make a copy**).
- Canvas: click adds an LED, drag moves, box select, right-click deletes. Snaps while dragging: to
  other LEDs in line (Smart guides), otherwise to a quarter unit (Alt ignores both).
  Numbers are addresses; each ring is one chain; **Shared links** (legend switch) shows shared addresses.
- Housing frame (`housing: [x, y, w, h]`) for all parts except strips and cables: LEDs stay inside unless Alt; top-left
  handle moves, bottom-right scales proportionally. Background: dimmed owner photo. Strips are built from fixed tiles.
- Shapes: Matrix (Rows/Columns, zigzag wiring), Strip, Ring, Frame, L-Shape, U-Shape. The part's own LED count rearranges
  the existing LEDs and keeps wiring; another count replaces them.
  With two or more LEDs selected, only those are arranged, within the place and size they have.
- Wiring presets, **Assign** (one shared address; field shows "mixed" for different addresses).
- Layers (`layers`): LEDs at the same position on different display layers (PgUp/PgDn, Ctrl+PgUp/PgDn moves). Layout and
  Effects ignore layers.
- Tool rail: Edit (V), Wire (W), Duplicate (D), Mirror (M/Shift+M), Rotate 90 (R), Delete, grid (G), path (P), Help (?).
- Fixed connectors and devices with protocol slots (keyboards): count and wire order locked.
- Own components: one JSON per part in the folder from File > Settings > My components (`components/userFolder`),
  named `<name> - <8 hex>.json`, watched. **Add from file...**, **Show in folder**, **Remove copies...**.
  `custom-components.json` of older builds is split into the folder once.
- Vendor parts (IDs `hardware.*`, 193 from SignalRGB metadata, geometry only) and AiO coolers (one part per size) ship in
  `components/`. Unchecked wiring: `"verification": "unverified"` ("LED layout not verified" in Attach).
- Cap: 256 definitions from projects and the user folder (built-ins not counted).

## Project files

- `.lighting.json`, atomic save (QSaveFile). Load validates everything before replacing the document.
- Schema: 25 with component references; 26 with Chase; 27 with particle glow; 28 with a Starfield spiral. Older editors
  or services reject newer files.
- Saving never writes the component folder: unchanged library parts are referenced, everything else is embedded.
  The service receives the definitions with the project.
- Limits: 640x400 canvas, 64 layers, 256 placements, 40 undo steps, 32 MiB project.
- Autosave 2 s after the first edit to a separate recovery file; startup offers recovery. Single-instance lock.
- Open/Save start in `Documents/Lighting Studio`.

## Output

- Configured, detected hardware receives the canvas automatically; Stop output / Resume output in Devices. Stop disables
  retries until Resume or the next launch. Starting animated output resumes a paused preview.
- MSI: shared-zone configuration (0x50) is sent before per-address colors (0x51).
- Sampling: each LED reads the containing raster pixel; outside the canvas = black. Analytic sources are evaluated only
  at LED points for the service.
- Details: [output session](OUTPUT_SESSION.md), [Windows service](WINDOWS_SERVICE.md).

## Hardware notes

- Phanteks M25: 12 points on 6 addresses, cable at 6 o'clock. JARGB2 layout: [JARGB2 topology](JARGB2_TOPOLOGY_TEST.md).
- Phanteks NV5 MKII strip: 16 addresses (17 stays dark). D30-120: 30 physical LEDs, 15 addresses.
- Vulcan: 105 keys plus 39 reserved slots (`nonPhysicalSlots`) in a 144-slot buffer.
- XPG RAM: 8 LEDs, 0.9 units apart; Windows: PawnIO, needs administrator rights (the service has them); Linux: `install.sh --ram`,
  not tested on hardware.
- I/O shield: whole-board shared color (0x50), no per-LED control. RTX 5080 AERO OC: NVAPI.
