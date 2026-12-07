# Lighting editor

Canvas picking and marquee selection in Effects are scoped to the active layer in
the Navigator. Covering objects in other layers cannot steal that selection; use
the Navigator to switch layers. Labels (eye icon) sits in the canvas header, beside
fullscreen in Layout and at the right edge in Effects with the component overlay on.
Both buttons share the saved preference; holding L reveals captions temporarily.
The single preview transport button shows green Play while stopped and red Stop
while running. Stop holds the current frame/time; device output remains separate.


Switch workspaces with **Devices**, **Layout**, and **Effects** at the top.
The Layout fullscreen button stays in the canvas header when scrollbars appear.
Fullscreen keeps playback/status in a compact top row and gives the remaining
height to the canvas; Escape returns to the editor.


Installed Windows mode delegates rendering/output to an automatic service; the
editor stays unelevated and closing it retains playback. Portable mode retains
the direct output lifecycle described below. See [Windows service operation,
security and validation limits](WINDOWS_SERVICE.md).

## Visual workspace

The first launch opens **Devices**. Reopening an existing session restores the
project or recovery copy through the normal session flow and returns to the workspace tab that
was open when the editor closed (`window/workspace` in the editor settings). **Layout** arranges
components, and **Effects** opens layer authoring. **Devices** handles discovery,
attachment, wiring and output status. **View > Show effect behind components** controls
the effect background in Layout. **View > Show components over effect** controls
the device overlay in Effects. These settings leave the current workspace and output
alone. **View > Show separate hardware preview** is available in Effects and starts
off. The panel lets you compare the full component layout with a zoomed-in effect
or a mask preview. It shows software rendering, with no physical device readback.

The navigator and inspector follow the active target. Shift-click and marquee select multiple items. Right-click offers applicable edit actions; overlapping objects are available under Select object. Align uses selection bounds, and distribution spaces centers. Smart guides are separate from grid snapping; Alt bypasses both. View provides Lock/Unlock selection.

**New layer** creates a transparent paint layer with its own pixels. **New group**
creates a source-free container for multiple editable effects. A selected group
receives new library effects; selecting one of its children adds a sibling.
Selecting a standalone source creates a separate root layer. This rule is the
same for gradients, shapes and particles. Existing source parents with children
retain their group behavior; saved documents are not reparented.

The plus button opens a searchable effect library with flat category headings,
including shapes, particles, patterns, scenes and image import. Type to filter;
Down focuses the results and Enter adds the selected effect. An empty search
result adds nothing. Group and source types are named in the Navigator.

The left toolbar contains Move (V), Pencil (B), Line (I), Rectangle (U), Ellipse (O),
Gradient (G, create a new object; existing grips edit), Fill (F), Eraser (E), and Crop (C). Shapes support filled/outlined drawing.
Tool-option slots retain their positions and height when tools change; irrelevant color, stroke and fill controls are disabled. A stroke or shape
commits one pixel edit on release; Escape discards the draft. Fill floods connected
pixels of the same color while preserving antialiased coverage, and erasing removes source alpha. On a procedural/image source, Eraser selects
the existing mask and hides coverage instead of flattening the source. Drawing on a procedural
source creates a separate paint layer instead of flattening the source.

G creates a new gradient object along the drag, preserving the selected source. Existing endpoints edit that gradient with G or V. Choose Solid fill or Gradient fill in Source to change a shape's fill without changing its geometry. Its inspector offers draggable color points, Add/Remove for the selected stop,
RGB sliders, a color picker and an optional exact hex value. Stop drags are one undo
step, and Add samples the existing gradient at the insertion position.

Click a layer's mask thumbnail (or the Mask inspector tab), then use the same drawing
tools on coverage. Mask Pencil honors hardness and opacity; Eraser hides coverage.
The Gradient tool draws black-to-white mask coverage. White reveals, black hides,
and gray supports smooth partial transparency. Pixel brushes and mask strokes remain
independent of procedural source parameters.

Preview starts playing automatically and can be stopped. Geometry and mask editing preserve running playback; stopping holds the current frame. Escape cancels a pending gesture. Preview time never changes the saved document. It does
not change hardware assignments. Configured hardware receives the current composition automatically. The effect, motion and mask inspectors expose the
current task; numeric transforms and additional motion parameters are disclosures.
Particle sources expose Count, Speed and Radius in Source. Seed is an integer field
with Randomize; transformations remain in Motion.
Palette rate alone controls palette cycling: zero disables it; a positive rate starts
cycling and playback, including painted sources. Hue rotation is independent;
opening the Color animation section does not enable either animation. Its fields
and palette actions align with the other Motion sections without an extra inset.
Drag color animation points to set their positions, including newly added colors. Positions control transition timing and support snapping, undo and save/load. The closing transition back to the first color retains its reserved loop segment.
Apply motion to all visible layers copies the selected layer animation in one undo
step; locked objects and objects in a locked group keep theirs. Subsequent parameter edits affect only the selected layer. No decorative animation delays tools or shortcuts.

Devices: Stopped/Connecting/Running/Faulted is a read-only status in the bottom status bar, separate from Preview: playing/paused. Use Hardware to configure outputs. Its tooltip
includes the current output status/reason; the Hardware status follows actual state.
Changing workspace does not stop output; use Stop output. Output starts automatically for configured, detected hardware; there is no report
approval checkbox. Stop output disables retries until Resume or the next app launch. Starting an animated output resumes
a paused preview so devices receive moving frames, including a moving Chase, patterns with a rate and
vertical distortion (2026-11-30). Static output does not force
playback. See [output](OUTPUT_SESSION.md).

Launch `build/ninja/Release/msi_mystic_light.exe --editor` to skip the startup process-conflict dialog.
Normal startup runs the existing process-conflict dialog first. Configured
hardware connects automatically after startup. Layout and Effects preserve their
selections and share camera position and zoom.

## Devices, Layout and Wiring

Select a connector in **Devices** and choose **Add component**. Search the
product cards, select a quantity, and check the remaining address count before
confirming. Without detected hardware, choose a supported controller for offline
planning. Planned connectors use an offline identity. Move components to the
detected connector when the hardware becomes available.

The connector row shows connection state and address capacity. Select a component
to preview its light points or use **Identify**. Identify temporarily overlays
the component's addresses in the preview and on active software output. Other
addresses continue playing. Shared addresses highlight every light point they
drive. Use **Component actions** to duplicate, remove, or move a component.
A duplicate uses its own addresses on the same connector. These project changes
can be undone.

Select an attached component and choose **Edit LEDs** in Layout (the single entry point
since 2026-11-26) to open its **Place LEDs** and **Wire LEDs** views.
Built-in outputs with fixed wiring offer LED positioning. The connector's
**Connector settings...** button in Devices opens the chain order for all attached
components; on fixed devices it holds the device playback clock.

**Layout** holds the spatial placement, rotation and grid. Open **Connector settings...** for a
connector to review its data order, shared colors and address capacity before
applying changes. Drag to reorder or use **Move up** and **Move down**. Drag a
component to another connector in Devices or use **Move to connector** from
Component actions. **Share colors with** assigns the same starting address as
the selected source. Earlier chain items supply overlapping colors.

The Phanteks M25 model has twelve light points across six addresses. The cable
exit is at 6 o'clock. The first pair is near 5 and 7 o'clock, the second near
4 and 8 o'clock, and the sixth near 1 and 11 o'clock. For the observed JARGB2
layout, assign four M25 instances and the strip to start at address 1. See
[JARGB2 topology](JARGB2_TOPOLOGY_TEST.md) for the observations.

Vendor products (`hardware.*`) are shipped files in `components/` since 2026-11-28.
They were converted once from the SignalRGB 2.5.86 component metadata (geometry,
mapping and LED count only; no scripts, effects, drivers or artwork) by the app's
former import, so positions, layers and IDs are unchanged and placed parts keep
resolving. The app no longer reads a local SignalRGB installation. All-in-one coolers are type
**AiO**, one part per radiator size (2026-11-30); the size in the name picks the photo with one, two or three fans, and
a cooler without a size shows the drawing. Coolers from vendor data carry the LEDs of the pump only, so their radiator
fans are attached as separate parts. Corsair Nautilus RS ARGB and NZXT Kraken Core RGB include their fans. New parts
whose wiring nobody checked are marked `"verification": "unverified"`; the Attach dialog then says "LED layout not
verified". The four
"Generic ARGB Fan" profiles were dropped in favour of the built-in generic fans.

The 256-definition cap counts only definitions that a project or the user's folder
brings in, not the shipped built-ins (schema 7 introduced it as "256 definitions per
document"; it became app-wide when the library moved out of projects). A placement's own LED arrangement
counts too: an edit that would add the 257th definition is refused; replacing a variant is net zero.

Each accepted quantity is one validated undo transaction. Header capacity and fixed
counts are checked in the picker and by the document. Wiring reorders a
mixed physical chain and edits native mode/channel clocks. Cancel changes nothing.

Header groups and their individual components appear in the layout tree. Select a
header to drag or nudge its complete chain; select a child to move one component.
Dashed group boundaries remain visible. Drag the visible header label to move the
whole group, even if an individual component was selected. Drag the selected frame corners to resize
and its round handle to rotate the complete selection, with one undo step.
Dashed frames follow component/group geometry; model descriptions sit below the
frame and remain reachable when scrolling. Component model labels use a smaller
font at a fixed lower-left anchor; no collision relocation or leader lines.
Labels (eye icon in the canvas header, also in View) controls persistent visibility
in Components and Layers composites and defaults off. Hold L, including fullscreen,
to reveal labels until release. Text/numeric input keeps L; Line uses I. Text-field
focus, tab changes and window deactivation clear temporary reveal. Selection never
expands the label.
Full model names remain available in tooltips and the inspector. Hidden labels
are not click targets; navigation reserves the same footprint in both states so
revealing them never moves the camera. Controller group captions remain visible.
The rotation grip follows the selected
component's angle (the first member for a group). Strip artwork uses each model's
physical LED positions/count with an SVG housing and one SVG module per LED; a strip bent into another
shape is drawn from the Component Editor's tiles along its LEDs (owner report 2026-12-01). Lit case, PSU
shroud, GPU holder and light tower parts with three or more LEDs are strips in any shape, parts of the
category Other only while straight.
Strimer cables use a separate multi-wire SVG and preserve rows on new imports. They have their own
category **Strimers** (owner decision 2026-11-29; were Cables), and Add LED continues their row like a strip.
Preview LED circles fit the closest physical LED spacing and housing size, so
dense strips/fans and single-zone devices keep visible artwork. This changes
only preview marker sizes, never LED positions, mapping or output sampling. Glacier One
products appear as AiO, including legacy imports whose lit zone was called pump.
Model labels are cached per document revision and SVG housings per display
resolution, avoiding repeated name normalization/vector rendering during playback.
The live effect raster stays visible behind the geometry; only placements are edited.
Arrow keys move one unit, Shift+arrows ten. Removing a component removes it from
its chain too; removing the last member removes an empty software assignment and
its explicit layer targets atomically. Wire indices stay in the component geometry editor to keep the normal layout uncluttered. Wheel
zooms; explicit Zoom in/out and Fit controls also exist; middle drag pans. Effects and masks are authored exclusively in Effects.

Discovery reads descriptors and OS board identity without opening HID. Refresh
headers repeats discovery and deduplicates profile/endpoint/header matches. Saved
chains stay listed as offline groups in Devices when their controller is absent.
On the Layout and Effects canvases, components of an absent controller are hidden
by default; *File > Settings... > Disconnected devices* switches to Dim (per-user
setting `editor/disconnectedDevices`, not stored in the project). Hidden or dimmed
components cannot be picked on the canvas and show no hover name (owner report 2026-11-29); they keep
layout, effects and output data,
and the Devices list can still select and remove them. Presence uses the exact
profile and endpoint path of the last scan. Once a scan has run, plugging or unplugging
any device (Windows `WM_DEVICECHANGE`) rescans once 1.5 s after the last notification,
so an unplugged keyboard leaves the canvas and comes back when reconnected (owner
report 2026-11-28). A device on another USB port has another path. If exactly one device of a kind is missing and
exactly one of that kind is new, the scan moves its setup there and says so in the status bar (2026-11-30, undoable);
otherwise it asks for *Device actions > Assign to another device...*. This happens in the editor, not in the service
alone. Without
any scan result (offline planning, discovery off) every component shows. Merely
selecting or attaching components never starts output. A running output session
monitors endpoint presence independently of these rescans.

Selection on the Layout canvas (2026-11-30): a white-on-dark frame 6 screen pixels around the housing that turns
with the part, white corner grips (resize about the opposite corner) and a round grip (rotate), each with its own
cursor. The housing itself always moves the part, also where a small part's grips overlap it. Header tabs and chips
keep their screen size at every zoom; a header group shows corner marks and its full frame on hover or selection.

With the installed service, unplugged devices sit in a closed **Not connected** section of the output list, grey and
without an error; the status pill counts them in words. *Device actions* offers **Try again** for a failing device or
one in use, and for an absent one **Assign to another device...** (same product only; replaces what discovery set up
there) and **Remove from project**; both can be undone. Nothing is removed automatically; after 30 days one line
offers it once (per-user setting `notConnected/<hash>`).

## Layers and masks

New layer is an ordinary transparent paint source; New group is a container without
its own source. Both have an independent white grayscale mask. Children first
compose within their parent; the parent mask, opacity and blend mode then apply
to that combined result. This lets several effects share a cutout or opacity
without editing every child. A root source instead blends independently with the
layers below. There is one level of ownership; nested groups and cross-layer
parameter modulation are not implemented. A group does not make one effect
control another effect's speed or color.

Canvas drawing keeps the active group as its destination after an empty click
clears the object selection. The library uses the selected group or selected
child's parent. Select the destination in the Navigator before adding a source.
Existing projects retain IDs, hierarchy, masks and rendered appearance.
The top panel row is the top composited layer. Rename by editing the name,
toggle visibility, drag to reorder, duplicate or delete. Effect/mask thumbnails
select the target. Drawing tools operate on the selected source or mask.
Changing effect types preserves ID, mask, geometry, settings and embedded pixels.

Opacity has its own slider: 0% invisible, 100% fully visible. The saved project
continues to store the inverse `transparency` value for compatibility.
Blend modes are Normal, Multiply, Screen and Overlay against the layers below.
RGBA is preserved, including a lone Multiply layer over transparent pixels.
Mask coverage multiplies source alpha and inverse transparency before blending.
Qt's encoded-color raster composition is used; Photoshop pixel parity and
calibrated LED appearance are not claimed.

Mask white reveals, black hides and gray creates soft partial transparency.
Choose brush or gradient. Brush diameter, hardness, opacity and gray level are
editable. A gradient runs black-to-white along the drag. Fill white/black,
invert, bypass and grayscale preview are available. Escape or switching tabs
cancels an unfinished gesture. Each completed gesture is one undo step.

The Mask inspector names the target and distinguishes an effect mask from the
combined layer mask. **Apply mask to output** controls the result; **Preview
grayscale (editor only)** changes only the editing view. Bypassed masks remain
editable and show that their changes are saved without affecting output.
**Paint visibility %** sets coverage. **Hide** selects Pencil at 0% and
**Reveal** selects Pencil at 100%. The matching preset is selected while Pencil
is active. Intermediate values leave both presets clear. Eraser always hides.
The toolbar shows Size for brush tools, Width for lines and shapes, and
**Fill shape** for rectangles and ellipses. Whole-target
Reveal/Hide and Invert actions are separate, undoable operations. White reveals
existing source coverage, not new source pixels. A parent mask can still hide an
effect even when its own mask is white.

Masks default to canvas coordinates. **Follow effect movement** makes geometry edits
move/rotate/scale the mask, and animation follows drift/spin/zoom/warp. Geometry
edits resample the linked mask; undo restores the prior pixels. Spatial motion
is evaluated from original stored pixels during preview. Mask strokes edit stored mask pixels while the live composition retains linked projection and animation. No mask data is discarded.

Gradient and pattern sources fill the whole canvas by default, so rotation never exposes edges.
**Limit source to its frame** (Source tab, a row directly under Blend mode, off by default, saved as
`advanced.clipToFrame`) draws the source only inside its frame. Since 2026-12-02 (owner, after an Impeccable
critique) it also applies to particles (Rain, Orbit, Fireflies, Burst, Starfield, Fireworks, Lightning); the frame's
wrapped copies count as inside, as for gradients. Particles (owner 2026-12-02, build R74): a new particle source gets
a small 120 x 120 frame whose corners and rotation handle are easy to grab. Without the option the effect covers the
whole canvas and the frame size is ignored: Rain and Fireflies flow over the canvas in its own coordinates and wrap
seamlessly at its edges (the frame's rotation only turns the fall direction of Rain; Fireflies drift about 40 pixels
around homes all over the canvas); Orbit, Burst, Starfield, Fireworks and Lightning spread out from the frame's center
on a round 755 x 755 field (the canvas diagonal), drawn once, so a turned frame leaves no empty corners and Orbit is a
circle. Spread Starfield draws far stars brighter (opacity min(1, 1.15 - 0.7 depth) instead of 1.05 - depth; variant C
of four compared by the owner), because the canvas looked sparse. With the option the effect is drawn at frame size,
as before, and cut to the frame. Shapes (their outline is the frame), Static Color, Paint and Chase do not
offer it. Images are always cut to their frame: for them the row stays visible, checked and greyed out, so the
inspector card does not move (owner 2026-12-02, after CodeRabbit found that the option changed nothing for images). A limited glowing source is drawn by the processor, not by the light pass on the graphics card. Legacy
projects without the setting load with the option off.

## Effects and direct tools

Available sources: Static Color; Linear, Radial and Conical Gradient; Stripes;
Waves; Circle, Ring, Star, Heart, Triangle, Hexagon, Diamond, Cross, Moon (a crescent measured in a photo:
half a circle and half an ellipse, lit on the left, in the middle of its frame; 2026-12-01);
Image; Particle Rain, Particle Orbit, Fireflies and Particle Burst;
Gradient Pinwheel, Spiral, Visor, Sine Wave, DNA, Pixel Fill, Voronoi, Fireplace,
Radar, Fireworks, Plasma and Ripples. Multizone is a four-source editor template.

The procedural patterns are in the searchable effect library and the Edit menu. Their creation follows the same selected-group/sibling rule as all other effect sources. Existing projects retain their hierarchy; manual Navigator reordering can group sources deliberately. Patterns share movable
palette stops, masks, blending and geometry. Pattern
rate uses plain displayed numbers: zero freezes, negative reverses. Hover explains the underlying timing. Repetitions controls
pinwheel segments, spiral turns and wave frequency. Band width and wave amplitude
use a percentage scale without suffixes; Pixel Fill offers a 2..32 square grid with Rows, Snake or Spiral
fill order. Visor/waves/fill use the last palette color as their background.
Pixel Fill starts empty, fills one cell at a time with a soft leading transition,
and restarts each loop. Sine Wave and DNA close the palette back to its first
color instead of jumping at each wave period. Pixel Fill's spiral visits the outer perimeter clockwise and then
proceeds inward. These are independent native implementations of the core
patterns, not imports or complete replicas of SignalRGB effects. See the
[effect backlog](EFFECT_BACKLOG.md) for completed and deferred candidates.

![Native pattern examples](images/native-patterns.png)

Additional sources: Voronoi exposes a seeded site count and Euclidean/Manhattan/
Chebyshev metric. Fireplace uses seeded coherent flame noise with detail and
height controls. Radar starts circular and combines a sweep/trail with rings and
a crosshair. Fireworks is in Particles and uses the existing count, seed, speed,
size and two-color controls for staggered launches and fading ballistic bursts.

Multizone adds a root layer with four named regions in one undo step. Select a
region in Navigator to change its source, colors or controls. Linked masks keep
the initial regions separate and follow intentional geometry edits. The preset
uses five of the document's 64 layer/object slots and fails atomically when there
is insufficient room. The initial split is fixed at the canvas midpoint; further
changes use the existing geometry and mask editor.

![Additional effects](images/extended-effects.png)
![Multizone editor](images/multizone-editor.png)


Effect sliders use practical ranges and omit unit suffixes and range rows.
Repetitions has a slider and numeric field spanning 1..64 for every applicable
effect. All native pattern rates, including Ripples, span -600..600 cycles/min
(the stored range remains -10..10 cycles/sec). Zero freezes; negative reverses.
These UI limits now match existing renderer/persistence validation, so no project
schema migration is needed.
Band width is 1..25; amplitude 0..40; grids 2..32. Motion rotation/hue controls
use -90..90; pulse/breathe/palette rates 0..60; particle count 1..200, movement
0..60 (Fireworks 0..36) and radius 1..20. Voronoi uses 4..24 sites;
flame detail uses 1..16 and height 10..200. Older project values beyond a practical range remain
visible and unchanged; dragging a slider chooses within the practical range.
Practical-range adjustments preserve the stored validation limits. The additional
procedural parameters use schema 22.


Gradients use 2..16 movable color stops, interpolated in premultiplied space
to avoid transparent-stop halos. Stripes alternate colors and Waves interpolate
sinusoidally; repetitions are editable. Conical gradients start along positive
X and progress clockwise, with a seam. Stationary linear/radial gradients clamp; travelling gradients close their palette
back to the first color and advance in gradient-local coordinates. They never tile
a finite canvas raster, which would introduce a hard rectangular seam. Patterns
repeat. Shapes use antialiased fixed templates (five-point star, fixed ring
thickness and fixed moon cutout).

Select Move, then drag inside the selected source's yellow frame to
move it. Dragging one of the four corner grips keeps the opposite corner fixed and the aspect
ratio unchanged; hold Shift to change width and height freely, Alt to resize about the center
(both together combine). The modifier is read while dragging. The external circular grip
rotates. Frames and grips of a source larger than the canvas reach beyond it (owner request
2026-12-01); zoom out when a corner lies outside the window. Direct gestures pause/reset the preview clock before editing. Numeric
center, width, height and rotation provide keyboard-accessible alternatives.
Positive rotation is clockwise. Static Color covers the canvas and has no
spatial handles. Effect geometry does not move Layout components. Escape/tab
switch/history changes cancel unfinished transforms; undo restores committed
transforms. Gradient geometry controls its interpolation domain, while shapes
and images are transparent outside their geometry.

## Images and crop

Import image creates a new Image layer from PNG, JPEG, WebP, GIF or BMP. JPEG
orientation is applied. Animated GIF/WebP inputs import their first frame only;
image animation/video decoding is not part of the authoring feature set.
Decoded pixels are embedded losslessly, so source removal does not affect a
project. An empty Image layer is transparent. A new import gets a frame in the
image's aspect ratio, as large as fits the 640 x 400 canvas, centered (owner
2026-12-03; before, the frame was the whole canvas and the picture sat
letterboxed in it). Projects saved earlier keep their frames.

Fit whole image preserves aspect ratio with transparent margins. Fill and crop
preserves aspect ratio and clips opposite edges equally. Both look the same
until the frame is resized freely (Shift on a corner). Enable Crop image in
the left toolbar with an editable image selected. Drag a pending rectangle over
the visible image; move it or resize its corners. Enter or double-click applies
one undoable crop; Escape discards the pending frame. Crop is disabled for other
sources, masks and locked images. The normalized left/top/width/height
fields provide precise crop coordinates. Reset image crop restores the whole
source. All crop operations retain original pixels, and undo restores previous
selections. Select Move to leave the crop tool and restore transform grips.

The Color Picker button uses a pipette icon and samples a pixel anywhere on the
desktop, including other applications. Click accepts; Escape or right-click
cancels. Each monitor gets its own correctly positioned capture overlay. This
is a color-sampling action inside the color dialog, not a canvas drawing tool.
The hand moves the view rather than its contents: H selects it, Space temporarily
pans, and the middle mouse button pans from another tool. Cursors distinguish
crosshair drawing/crop, open/closed hand panning and resize handles; paint tools
show their brush footprint.

## Motion and color

Every layer exposes applicable animation parameters:

- Spin: -360..360 degrees/second; procedural hue rotation uses the same range.
- Pulse: 0..10 Hz, cosine alpha modulation, initially fully visible.
- Breathe: 0..10 Hz, smooth exponential alpha modulation, initially fully visible.
- Drift X/Y: -500..500 pixels/second; content can move off the canvas.
- Zoom: 0..90 percent sinusoidal size amplitude at 1 Hz around the source center.
- Warp: 0..100 pixels of horizontal sine displacement, 100-pixel wavelength,
  travelling at one cycle/second; pixels outside the canvas are clipped.
- Trails: 0..2 seconds, six decreasing-opacity historical samples plus the
  current source. Samples before time zero are skipped. Fixed temporal samples
  make seeking reproducible and bound rendering cost.
- Color cycles: 2..16 comma-separated QColor colors (`#RRGGBB` or `#AARRGGBB`),
  with 0..10 full cycles/second; the last color interpolates back to the first.
  They animate the primary procedural color, then hue rotation is applied.

Zero disables each modifier. Image hue rotation is supported per pixel;
achromatic pixels remain achromatic. Procedural color cycles are disabled for
images. Spin is disabled for full-canvas Static Color. Pulse and breathe
multiply each other when both enabled. All modulation happens before masks,
transparency and layer blending. Source trails use the current mask projection.

The preview transport uses green Play and red Stop. Enter a time or start playback. Stop
retains time; enter zero to reset. The 0..86400-second range stops at its end.
Elapsed wall time controls playback, so dropped frames do not accumulate drift.
The timer targets about 30 fps and shares each composed frame between canvases;
actual speed depends on source count, image grading, warp and trail samples.
Time and playback do not dirty the document or add undo entries. Motion is
explicitly started, with no automatic UI decoration or motion on shortcuts.

## Seeded particles and performance

Four patterns share count (1..400), seed (0..1000000), speed (0..500) and radius
(1..40 pixels), plus primary/secondary colors, geometry and all motion/mask/layer
controls. Rain wraps downward; Orbit uses seeded radii/angular velocities;
Fireflies use smooth intersecting sine paths; Burst repeats radial expansion.
The speed value advances normalized path phase by speed/200 cycles per second.
The seed and absolute time determine every frame, independently of playback
history. Changing a seed changes the pattern. Particles have no hardware I/O.

**Glow** (0..60 canvas pixels, slider to 40; Rain, Orbit, Fireflies, Burst and Starfield) turns each particle
into a soft light with a tail: lights add up, the palette runs along a particle's life or path, and an LED
brightens and fades instead of being hit for one or two frames (owner request 2026-12-01). Each light keeps the exact palette color, its core is not whitened (owner 2026-12-02). Glow 1 stays close to the hard dots: the core is about as wide as a hard dot (half the particle radius as its bell width), the tail grows with the glow up to 8, and Burst picks each particle's color at random like the hard dots (one cohort shares its age, so colors along the life turned it one color). Measured with three
simulated 16-LED fans for a minute at 30 frames, default values: an LED was lit 0.7 to 2.5 % of the time without
and 36 to 92 % with glow. New sources start with 16 and their own palette; sources saved before keep 0, the hard
dots. Fireworks and Lightning draw their own glow. The LEDs are computed from the formula alone (500 LEDs 0.1 ms
instead of 0.7 to 1.1 ms). The GPU preview adds the lights up on the graphics card (one quad per particle into a
1280x800 half-float texture per glowing layer); the processor only places them (0.02 ms a frame, with trails 0.13).
A never-shown 1700x1000 Effects canvas at 30 frames took 1.0 % of a core with glow, 1.5 % with trails and 1.3 % with
five glowing layers, against 4 to 8 % for hard dots; without the GPU preview 68 to 160 %. Simulated only, no fan was watched.

The test suite logs the mean composed frame time for a 400-particle layer with
seven trail samples. This is a local performance measurement, not a 30 fps
promise for 64 simultaneously animated layers. Playback skips stale time steps
rather than queueing old frames. See CONTINUE.md for the latest measured result.

### Preview on the graphics card

Settings > Preview > "Draw the preview with the graphics card" (on by default, a change needs a restart) draws the Effects and Layout
canvases through Qt (Direct3D 11, Metal or OpenGL; any vendor). Colors, gradients, patterns, warp, masks, blending, groups
and trails are computed there. Shapes, particles and images are drawn by the processor one layer at a time (640x400), once for picture and LED colors, and
warped, masked and blended on the card. The picture is very similar to the processor's, not identical; LED colors always
come from the processor. A drag, turn or resize stays on the card with its uncommitted state (owner 2026-12-07: dragging an image cost about two
cores; measured 198 -> 119-143 % of a core, the rest is the per-move redraw of components and handles). The processor draws the whole frame while a mask is edited, one channel or the separate
hardware preview is shown, when no graphics device is usable, or with more than 64 steps, 16 masks or 16 layer pictures (a trailing
shape or particle layer needs seven). Settings > "Show performance in the status bar" shows frames per second, time per
frame, processor load (100 % = one core) and whether the GPU preview is on; off by default.
Measurement switch (2026-12-07): started with the environment variable `LIGHTING_EVENT_PROFILE=<file>`, the editor
times every event its main thread handles and once a second appends the busiest ones to that file (top level adds up to
the busy time; nested deliveries such as one widget's paint happen inside them). Without the variable nothing is recorded.

## Effects library and custom effects

**Add effect** opens effect categories. Typing in the search field shows matching
entries. Hover over an effect or highlight it with the keyboard to start its
animated preview beside the menu. Use the Source tab for color and source controls, Motion
for animation, and Mask for visibility. The mask thumbnail follows the selected
layer or group. **Hide** and **Reveal** select the visibility brush. While
painting, the canvas shows the resulting composition unless **Mask only** is on.

**Save as custom effect** stores the selected layer or group in
`%LOCALAPPDATA%/Lighting Studio/Editor/Custom effects`. The library retains child layers,
motion, blend modes and PNG masks/images. **Custom effects** inserts a copy with
new layer IDs. Choose the target connectors in the destination project.

**Chase** moves a color band along the logical addresses of each selected
software connector. Use Source to set color, speed in addresses per second,
length in addresses and direction. Points sharing an address always show the
same color in preview and software output. Chase needs a configured software
connector to preview its address order. Its band color follows the palette loop, hue rotation and the
intensity modes (pulse, breathe) like any other effect (owner decision 2026-11-29). Motion therefore shows only
Intensity modulation and Color animation for Chase; rotation, drift, size change, distortion, trails and the
canvas handles are hidden, saved values are kept (owner decision 2026-11-30). Arrow keys and
group drags leave a Chase where it is. Apply motion to all visible
objects copies only intensity and color animation when Chase is the source or the target.

## Project files and boundaries

Current `.lighting.json` files use schema 25 for component references and
schema 26 when a Chase source is present, 27 when a source has particle glow, 28 with a Starfield spiral (an older
editor or service rejects that file instead of showing hard dots). Project files store placement IDs,
component references, transforms, wiring and effects including PNG masks and
images. Opening earlier layouts migrates embedded component definitions into the
user library. Identical definitions are reused. ID collisions preserve both
versions and resolve the opened project to its original geometry. Opening a
project never rewrites its source file. If a component is missing, the Open
dialog lists its ID and offers to import its definition.

Copy a project and export its custom components when moving it to another user
profile or computer. The internal playback bundle carries the definitions used
by the project so the service can resume independently of the editor's library.

### Shared output positions

Some headers drive several components from the same addresses, for example fans
mirrored on one ARGB header (measured case: `docs/JARGB2_TOPOLOGY_TEST.md`).
In Hardware, select the header and open **Header settings** with Output mode
**Software canvas**. The dialog asks how the devices are plugged in:
**One after another** (each device gets its own LEDs, the default) or
**Splitter cable** (all devices start at LED 1 and show the same colors).
Every device row also has its own **Starts at LED** field with - and + buttons;
**Auto** means directly after the device above. Changing a single row turns the
choice into **Custom**. Next to each row the dialog states the result in plain
words, for example "LED 1-6: decides the shared colors" or
"Same colors as #2", and below the list how many LEDs of the connector are used.

Devices whose LEDs overlap share those outputs: the device higher in the list
supplies the colors, because the hardware can show only one color per LED.
Layout shows the same: devices on a shared header display their LED numbers
(same number = same color); on the canvas the supplying device carries its number (**#1**) and the others a
chip **= #1** or, for a partial overlap, **1-6 = #1**. Pointing at a chip shows the full sentence.
Moving a device that only repeats colors therefore does not change its colors.
LEDs that no device covers are sent as black. The used range, not the sum of the
devices, must fit the connector capacity.

QSaveFile replaces files atomically. Load parses/validates the entire candidate
before replacing the document/history. Unknown component IDs, unsupported effect
types, corrupt rasters, invalid crop/colors or out-of-range values preserve the
live document. Invalid typed UI values are reported in the status bar and
restored, without exceptions escaping Qt event handlers.

Limits: fixed 640x400 canvas, 64 layers, 256 placements, 40 undo steps, 32 MiB
project read/write, 16 MiB image input, 4096 pixels per image side, and total
16 * 1024 * 1024 decoded image pixels (including images retained after effect
type conversion). Dimensions and accumulated pixels are checked before decode.
An oversized save is rejected before replacing its destination. Undo snapshots
share raster storage until edited. Save/Discard/Cancel protects unsaved changes.
Schema 7 embeds document-owned component definitions, so changing the installed
catalog cannot change a saved layout. Older schemas still resolve geometry from
the catalog loaded at startup. Viewports/time/selection are session context.

The accepted image/shape/gradient/motion/color/particle authoring increment is
implemented. Component geometry creation/edit/import, placement transforms and
component sampling, staged channel assignments and native-mode settings are also
implemented. Separate future work includes per-layer channel targets, reconnect
handling, scheduling, hardware output, autosave and automatic session restoration. Keyframes, multistop gradient
editing and animated image playback are not claimed by this increment.

## Verification

Qt tests exercise composition, soft masks, independent copies, layer operations,
separate view contexts, persistence/migrations, malformed input rejection,
image codecs, deterministic animation/particles, linked masks, canvas move/
resize/rotate/crop, gesture cancellation, UI validation and undo. Native Windows
checks complement offscreen tests, which may lack sandbox fonts. Screenshots
are written to the build's editor-artifacts directory.

## Component sampling

`LightingDocument::sampleComponents(frame)` accepts one canvas-sized composed frame
and returns RGB values keyed by placement UUID, in each component's local wire
order. Repeated instances remain independent. Layout drawing and sampling share
`componentPoints`: catalog coordinates use 20 canvas pixels per unit plus the
placement origin. Sampling uses the containing pixel (floor for nonnegative
coordinates); positions outside the canvas produce black. Premultiplied channels
composite transparent effects onto black before discarding alpha.

This is an offline backend contract, not channel assignment or device output.
Callers can reuse a single rendered frame for all components. Channel offsets,
calibration, scheduling and hardware transmission remain separate work.

## Layout transforms

Select a component in Layout to edit its X/Y position, independent X/Y scale
(1..10000 percent) and rotation (-360..360 degrees). Scaling happens in catalog
coordinates, followed by rotation around the placement origin and translation.
Drawing, hit testing and LED sampling use this same transform. Each numeric edit
is undoable; dragging and arrow keys retain the current scale/rotation.
Schema 6 stores these transforms. Schemas 1..5 load with 100 percent scale and
zero rotation; transform fields under older versions are rejected rather than
silently lost. Layout transforms never modify effect-layer geometry or masks.

## Component authoring and import

**Devices > Component Editor** opens a full-window editor (it replaced the former
"Custom components" dialog and Component Lab on 2026-11-25). **Back** returns to the
workspace; leaving with unsaved edits asks Save / Discard / Cancel, also when switching
workspaces or closing the window.

- **Component list** (left): *My components*, *Device copies* (per-placement copies
  named `instance.*` / `restored.*`, collapsed, labelled with their user or "unused")
  and *Built-in* (view only: fields, shapes, wiring and canvas edits are disabled;
  **Make a copy** stores an editable copy and opens it). A dot marks
  definitions the open layout uses.
- **Canvas**: click empty grid = add LED, drag LED = move the selection, drag empty
  grid = box select, Shift adds to the selection, right-click LED = delete, middle-drag
  or Space+drag = pan, wheel = zoom at the cursor. Moves snap to a quarter component
  unit when the Layout's snap switch is on (the dot grid shows that spacing); hold Alt
  to ignore it. Numbers are LED addresses. Each ring is one chain in the accent colour
  with a dark halo and an arrow after its first LED; nothing joins two rings
  (owner critique 2026-11-28). Without shared addresses the chain follows the
  addresses; with them, the stored order starts a new ring where the address does not
  continue (Glacier: three fans 1-6, the pump 1-8). A layer change or an edge longer
  than 2.5x the median also ends a chain. Pale dotted **shared links** join the first
  and last LED of each ring to the same address on the nearest ring; the
  **Shared links** switch in the legend under the canvas hides them and is remembered.
  A hovered or selected LED always shows lines to all of its partners. The Wire tool
  keeps its coloured runs and dashed jump arrows.
- **Housing frame** (Option A, 2026-11-26): each part except strips and cables has a housing frame
  (dashed), stored as the optional `housing` array `[x, y, width, height]` in component units. Parts
  saved before get it from their LED-derived frame on first open (written with the next save). LEDs
  stay inside it when moved or added; hold Alt to place them freely. The top-left handle moves the
  frame, the bottom-right handle scales it proportionally, so the artwork never stretches. The
  background is the dimmed front-view photo (40 %, half desaturated, fitted into the frame) where one
  matches the category, keyboards included (photos are cropped to their visible part). LED strips are
  built from fixed square tiles (owner idea 2026-11-27): a connector, one tile of `kStripTile` (0.4
  component units) per LED, rotated along the strip, and plain band where two LEDs are more than a tile
  apart; tiles never scale. The tiles are the owner's `led_strip_tile_fv`, `led_strip_band_fv` and
  `led_strip_connector_fv` (256 px, loaded uncropped, outer 2 px skipped so tiles meet without a seam).
  The Strip shape places LEDs one tile apart, and adding an LED to a strip continues it by one tile
  after its highest address along the last segment, wherever the click was. Cables use the cable photo: connectors keep their proportions, only
  the sleeve between them stretches to the cable length. Layout, Devices and the hardware picker draw parts into the same frame.
- **Align**: the toolbar's **Align / Snap** menu aligns or distributes the selected LEDs while the
  Component Editor is open (one undo step "Align LEDs"; at least two LEDs to align, three to
  distribute). Snapping is the same switch as in the Layout. Play/Stop is hidden here: the editor has
  no effect preview. LED tooltips show the LED number only; the status line shows the cursor grid.
- **Tool rail**: Edit (V), Wire order (W), Duplicate (D), Mirror (M / Shift+M),
  Rotate 90° (R), Delete (Del), grid (G), wire path (P), zoom (+ / - / 0), Help (?).
  Ctrl+Z / Ctrl+Y undo and redo every finished gesture; Ctrl+A selects all.
- **Properties** (right): Device (name, manufacturer, category, ID), Shape
  (Matrix, Strip, Ring, Frame, L-Shape, U-Shape; Frame goes once around a square, clockwise from the top left, and
  replaced Fan, which placed the LEDs like Ring (owner request 2026-12-01; the Category field makes a part a fan); the LEDs field opens at the part's own
  count, which arranges the existing LEDs and keeps their wiring; another count replaces
  all LEDs; the highlighted button is the part's current shape, none when its LEDs follow no
  shape; **Rows** and **Columns** (slider and number) appear for Matrix only and follow each
  other from the LED count: any column count is allowed, the last row may be shorter, and Rows
  stops only at counts that exist; one slider drag is one undo step (owner decision 2026-11-30);
  the matrix is wired zigzag, row 1
  left to right, row 2 back (owner request 2026-11-29, for Strimers)),
  Wiring (presets: rows, serpentine rows, columns, clockwise; **Assign** gives the
  selected LEDs one shared address), Layers (move the selection to a layer; the highest
  value creates a new one), Danger zone (Clear all LEDs, Delete component).
- **Layers** (2026-11-25): LEDs that sit behind each other, such as the front and back
  ring of a ThermalTake SWAFAN, keep identical positions so effects light them alike,
  but get separate display layers. The box below the tool rail shows *active/count*
  (layer 1 is the front); ▲ / PgUp goes one layer back, ▼ / PgDn to the front, the
  layer icon shows all layers with the inactive ones dimmed and locked (the Wire tool
  can still click them). Ctrl+PgUp / Ctrl+PgDn move the selection one layer back or
  front. Layers are stored as the optional `layers` array of a definition and only
  written when an LED is on a layer above 1; empty layers are dropped on save. The
  shipped vendor files keep the layers the former SignalRGB import gave them: the n-th
  LED on an already used coordinate sits on layer n (SWAFAN, ARCTIC Freezer 36, MSI
  CoreLiquid block, Vertagear SL5000). Layout and Effects ignore layers.
- **Save** overwrites the selected library entry in place (it no longer forks
  `<id>.<hash>` variants); the open layout's copy updates in the same undoable edit.
- **Delete** removes a library entry after confirmation. It is refused while the open
  layout uses the entry; other saved layouts that still reference it report it as
  missing when opened. Built-in entries cannot be deleted.

**Layout > Edit LEDs** opens the page, always in the full window, for the
selected placement; **Apply** stores a variant for that placement only. The variant lives
in the project file (its `components` array) and names its product in `baseId`; the
component folder keeps one file per product (owner decision 2026-11-28). Saving a
project never writes the folder: a definition the folder holds unchanged is referenced,
everything else a placement uses is embedded. An arrangement edited back to the
product's points the placement at the product again and drops the variant. Projects of
earlier builds that reference `instance.*` / `restored.*` files in the folder open
unchanged; the copy gets a `baseId` (same LED count and mapping, same maker or name)
and the project is marked unsaved, so the next save embeds it (also when the folder copy already has a
`baseId`). A copy saved as a new product never keeps a `baseId`. Without a folder, a project embeds all
its own components, placed or not, and never the unchanged shipped ones once that would pass 256
entries. **Remove copies…** in
the Component Editor bar lists the folder's placement copies by file name and deletes
them after confirmation; a copy the open, unsaved project still needs is not offered.
The folder is read through a cache keyed by every file's name, size and modification
time (500 files: ~135 ms uncached, ~26 ms cached; built-ins load in ~60 ms, so they
are not lazily indexed). The Attach dialog with 212 built-ins and 500 library parts opened
in ~0.9 s; it now takes ~60 ms on later openings (2026-11-29): product names compile their
expressions once, and the ~23 decoded photos are kept instead of being evicted from Qt's
10 MB pixmap cache. Saving one part into a 500-file folder still rereads the folder
(~0.3 s); not changed, since typical folders are small. On fixed
connectors and for devices with protocol slots (e.g. keyboards) the LED count and wire
order are locked: only moving, mirroring and rotating remain.

Schema 2 component definitions store the number of addresses separately from the
number of light points. Schema 1 definitions retain their one-to-one mappings.
Own components are files: one JSON file per component in a folder the user chooses (plan
2026-11-27). The folder is asked for at the first save of an own component (suggested:
`Documents/Lighting Studio/Components`, an existing folder can be picked) and stored in QSettings
`components/userFolder`; **File > Settings > My components** changes it and offers to move the component files
(only files that read as a component; projects and other JSON in the folder stay). The new folder is stored
before the old files are removed, so an interruption leaves duplicates, never a missing library.
Open and the first Save of a project start in `Documents/Lighting Studio`, created on first use
(owner 2026-11-29; before, the user's home folder).
The folder is read on demand and watched, so files copied into it appear without a restart; unreadable
files, files with a built-in ID and duplicate IDs are skipped and named in the status bar. Files are
named `<name> - <tag>.json` (the tag is 8 hex digits of the ID's SHA-256, so equal names do not collide)
and follow a rename of the part; the library finds them by the ID inside, never by file name. Files of
earlier builds, named after their ID, get the readable name once at startup (owner request 2026-11-28);
skipped files keep their names. Saving shows
`"<name>" saved to <folder>`, a failure `Could not save "<name>": <reason>` and keeps the draft.
**Add from file…** checks a file and copies it into the folder (an existing ID asks Replace / Save as
copy; built-ins always become a copy); **Show in folder** opens Explorer on the component's file.
Earlier builds kept own components in `%LOCALAPPDATA%/Lighting Studio/Editor/custom-components.json`;
when that file exists and no folder is set, startup asks for the folder (choosing the first folder in
Settings does the same), splits the file into it and
keeps it as `custom-components.migrated.json`. Projects that use own components reference them by ID;
the service gets the definitions with the project (playback definitions).

## Attach component

**Devices** lists each board with its connectors under it, named as printed on the board
(`JARGB_V2_1`) with their kind (`5 V ARGB`, `12 V RGB`). JRGB1 is listed but disabled
(`12 V RGB · not supported yet`: no 12 V hardware to test). **Attach component…** opens one dialog:

- Header row: the header (dropdown) left, `NNN addresses remaining` right; with a selection it shows
  `114 → 102 addresses remaining`, or `… · exceeds by N` (Attach disabled). Counts are addresses only.
- Search: type and manufacturer are separate criteria next to the search field; both catalogs are
  searched. The lens and clear icon are centred in the field at any scaling (owner report 2026-11-29: the
  studio button style made them taller than the field). The list shows **My components** first, then **Built-in**, each sorted by manufacturer and
  name. The selection row shows the component name left and its addresses right.
- The **New component…** button (bottom left) or **+ Create "<text>"** (the first row while searching)
  opens a quick
  form: type (Fans, Strips, Ring, RAM, Other), manufacturer, name, addresses. **Create & attach** saves
  it to the component folder and attaches it; **Open in editor…** opens the Component Editor with a
  banner, where **Save & attach** saves it and brings the dialog back with the new component selected.

## Missing a device?

**Devices > Missing a device?** (the primary action while no controller is found) opens a three-step
assistant: intro, pick the missing hardware (`My motherboard lighting` or any USB input device Windows lists,
names from Windows without placeholders such as "(Standard system devices)"; no usage-page filter, because the
Razer Basilisk V3 lights over the standard consumer page), result. The result says whether a profile already
supports it, is untested (button to Untested hardware), needs the Settings opt-in (button to Settings),
uses Windows Dynamic Lighting, or is unknown. **Save report…** writes one JSON file; Details shows it first
and each item can be unticked. It contains no device path, serial number, user or computer name.

The assistant sends nothing to hardware: it gets the Windows board/BIOS values and the HID list from
`main.cpp`, and reads the report descriptor only of the device the user picked. Plan and later stages:
`docs/ANALYSIS_ASSISTANT_PLAN.md`.

## Untested hardware

A device profile with `"untested": true` was never checked on real hardware (75 MSI boards; the owner's
MPG B850 EDGE TI WIFI is the confirmed one). **File > Untested hardware...** lists them like the Attach dialog:
type and manufacturer filters, a model search, rows grouped by manufacturer showing `model · category`
(`Motherboards` when the profile names a board model, `Controllers` when it matches on manufacturer and
USB ID only). Each row has a check box.

**Save** asks for confirmation only when it enables a device that was off: a warning box titled
`⚠️ WARNING` lists the newly enabled devices, states the risk and that the authors accept no liability,
and offers Yes / No / Cancel (No is the default; Esc cancels). Turning a device off needs no
confirmation. The choice is a per-user setting (`devices/untestedEnabled`, profile IDs) and takes effect
at the next hardware scan (Save rescans when a scan has run).

The gate is in the editor's hardware scan: an untested device that is not enabled is not detected, so
nothing can be attached to it. Exception: a device the project already uses (a non-offline assignment
with that profile) stays detected, so an existing setup keeps working and its saved project still opens.
The installed service is unaffected: it reads no per-user setting and drives only what a project assigns.
An enabled untested board never gets the automatic I/O shield assignment that tested boards get (Z890 Carbon and
Z890 Edge TI have one): enabling alone sends nothing until the user attaches parts. Restoring the old app's
settings goes through the same gate. All profiles stay loaded, so offline planning still lists them; planning
sends nothing.
`tests/docs/test_msi_gen1_inventory.py` fails when a profile without the flag appears that is not on its
short allowlist.

## Staged channel configuration

In Layout, scan supported devices, explicitly choose a profile/endpoint and one
of its channels, then **Configure channel**. The dialog selects **Native firmware**
or **Software canvas**, plus an ordered component chain. Append existing Layout
instances and reorder them by dragging or the Up/Down buttons. Each instance may
belong to only one channel; repeated products require separate Layout instances.
A software channel needs Direct Mode support and a nonempty chain. All chains
respect maximum capacity and any fixed LED count. Native channels may omit
geometry. Unassign a component before deleting it; invalid geometry changes that
would exceed an assigned channel's capacity are rejected without altering undo.

Native settings include a profile-supported mode, 1..4 opaque RGB colors,
brightness 0..5, speed 0..2 and direction, matching the current driver contract.
Native settings are disabled in Software mode and retained when switching back.
Selecting a candidate alone changes nothing. Accepted assignments and loaded
projects automatically update connected hardware, including configured firmware modes.
The assignments list can edit saved entries even when the endpoint is absent;
remove an assignment to release its component instances. Accepted changes and
removal participate in undo/redo and project dirty state.

Schema 8 stores assignment UUIDs, exact endpoint paths, profile/channel IDs,
explicit modes, native parameters and placement UUIDs in physical chain order.
Device profiles must still be installed and valid; unavailable profiles reject
load atomically. Schemas 1..7 migrate with no assignments. Assignment fields under
older schema numbers are rejected. At most 256 assignments are allowed, one per
endpoint/channel; one endpoint cannot use conflicting profiles. Stored endpoint
paths identify intended targets, not verified connections or permission to write.

`sampleChannels(frame, seconds)` returns software channel samples in physical wire
order. Default channels share the supplied composition; scoped layers or custom
clocks render a channel-specific composition before sampling. The overload
`sampleChannels(seconds)` uses the same channel/address rules with point atlases
for service output; analytic effects and linked masks evaluate only sampled pixels,
while QPainter sources retain their raster fallback. Both paths sample the same
containing raster pixel and preserve premultiplied RGB over black.

## Channel targets and clocks (schema 9)

Each layer targets all software channels, or an explicit list of assignment UUIDs.
An empty explicit list targets none. Removing a channel or converting it to Native
removes its UUID without broadening a layer to all channels. Unknown/duplicate
UUIDs are rejected. Each software channel has rate 0..10 and offset 0..86400 seconds;
local time is clamped to 0..86400. Rate zero holds the offset frame. The preview
selector shows all layers or the selected channel's composition and local clock.
Geometry/mask authoring retains the chosen channel preview.
Schema 9 stores layer targets and channel clocks; schemas 1..8 migrate to all
channels and rate 1/offset 0. New fields under older schema numbers are rejected.

## Session and output

Dirty projects are atomically autosaved on a two-second window from the first edit without
marking undo history clean. Startup offers recovery and restores the last project,
window and docks. Recovered documents remain unsaved. A single-instance lock
protects the session. Since GS-06-R38 there is no tray icon: closing the window keeps the
unsaved-project prompt and ends the process. Beside the installed service a minimized window skips
the 60 fps preview render (the service plays the lights itself) and repaints once on restore;
the portable editor keeps rendering because its frames drive the hardware.

Continuous changes no longer restart the recovery countdown. Timing still depends
on the GUI event loop; this is not a hard real-time guarantee. Failed writes show
an error, keep the document dirty and retry on the next edit. Saving/undoing back
to the clean state cancels the timer and removes the separate recovery file.

Configured hardware receives the canvas automatically. Effect/mask edits and undo
update software channels live; topology changes reconnect using validated endpoint
identities. Hardware provides Stop output and Resume output. See
[output session](OUTPUT_SESSION.md). Physical calibration remains unqualified.

## Colors, paint sources and gradient stops (schema 11)

Every color editor provides a picker and optional #RRGGBB value; invalid or
incomplete hex input leaves the color unchanged. Palettes use a color strip with
selection, RGB sliders and Add/Remove instead of per-color numeric rows. Gradient
strips also support dragging stop positions. Palette limits remain 2..16 colors for
gradients/cycles and 1..4 opaque colors for firmware.

Schema 11 adds gradientPositions and the Paint source type. Paint pixels are embedded
losslessly at canvas resolution, under the shared image budget. A null Paint image is
transparent. Schema 10 gradients keep evenly spaced colors when positions are absent;
schemas 1..9 retain their original two-color gradients. New fields under older schema
numbers are rejected rather than silently discarded. Schema 11 is not writable by
older application versions; keep a backup when editing shared projects.

Effect geometry and absolute-time drift wrap horizontally and vertically across
the 640x400 canvas. Intersecting neighboring source copies are drawn before
clipping, so partial shapes/particles reappear at the opposite edge. An image without drift
ends at the canvas edge instead (owner 2026-12-07: wrapping suits effects, not photos); a drifting image still wraps.
Linked masks use periodic inverse sampling with bilinear coverage; fixed masks
stay in canvas coordinates. Wave distortion wraps its rows too. This is source
behavior shared by preview and software output, not a canvas-only visual trick.
Angle-based gradients (Gradient Pinwheel, Spiral, Conical) wrap their moving center the same way
(issue #8: before, the center left the canvas and only an edge gradient remained). Linear and radial
gradients keep their unwrapped offset because they tile while travelling.

## Restored hardware and drawing workflow (2026-10-23)

The hardware preview hides when no components are configured, returning that space
to the effect canvas.

The Hardware workspace owns the component library and the actual OutputPanel;
there is no permanent bottom output area in Layout/Effects and no detached output
window. The current effect remains the Layout background so sampling is visible.
The Gradient tool leaves an arrow with two draggable endpoints. Radial/conical
sources retain their type and use the center as the starting handle. Fill targets
connected paint pixels, matching transparent coverage and tolerating small edge
color differences; visited pixels keep similar replacement colors from looping.
On solid procedural shapes, Fill changes the source color directly. Other procedural
patterns and images use their source raster to find a connected region and place
the result on a new transparent paint layer; the original source stays editable. It no longer fills a blank new layer indiscriminately.
The foreground picker remains available while drawing over a gradient source.

The peripheral module restores the original pure protocol encoders for Kone Aimo,
Basilisk V3, Apex 3 and Vulcan 100/120. Discovery adds dedicated keyboard/mouse
geometry automatically, never fan/strip models. It does not open HID. Apex uses
output reports with brightness 100; Kone and Basilisk use feature reports. Vulcan
uses a uniquely matched control/LED pair of the same PID, requiring review of both
exact paths before opening either. Multiple identical Vulcans fail with an explicit
pairing error rather than choosing the first interface. API 2 metadata prevents
old hosts from loading the new output-report module; API 1 transport slots remain
unchanged for old feature-only modules. No reconnect or automatic output is added.

On a new session without a loaded project/assignments, the original settings file
at `%APPDATA%/MsiMysticLightApp/settings.json` can restore the active profile's
supported component chains and native commands. The import binds to fresh exact
endpoint discovery, preserves wire permutations, rescales the original 1100x700
sampling footprint to 640x400, validates atomically, and never modifies the source.
Existing assignments are kept; ambiguous/unavailable endpoints are reported.
The Hardware import action also supports explicit recovery into an existing setup.
**This is hardware/layout recovery, not an old custom-effect recipe converter.**
The import status explicitly asks for an effect before starting software output.
Old recipes remain available in their original file.

Reference: [Paint.NET gradient control nubs](https://mail.getpaint.net/doc/latest/GradientTool.html)
and [move/resize controls](https://mail.getpaint.net/doc/latest/MoveTools.html).

## Shape gradient fills (schema 12)

Schema 12 stores optional normalized shape-local gradient endpoints in gradientFill.
The shape kind, transform and mask remain independent. Older schema numbers reject
this field; schemas 1 through 11 without it still load. Solid Fill clears the gradient
fill on that shape. Moving an arrow endpoint never resizes the underlying shape.

The hardware preview shows the live composition beneath sampled LEDs and its current
clock. It is software feedback, not device readback. The same timed composition and
component sampling feed OutputSession. A recording-transport regression verifies
animated painted red/blue frames through the real MSI serializer for both JARGB1 and
JARGB2. Physical illumination must be observed on real hardware; a Stopped status sends nothing.

## Gradient travel and blend verification (2026-10-24)

Travelling linear/radial gradients evaluate the moving coordinates directly. Palette
stops reserve one final segment returning from the last color to the first, like the
original CustomGradientEffect paletteAt. A diagonal arrow retains its direction
throughout travel. Stationary gradients retain their endpoint-clamped appearance.
Tests cover horizontal pixel continuity across the complete diagonal canvas at
0, 0.25, 1 and 144.87 seconds, perpendicular-axis invariance and travel direction.

Blend verification now uses asymmetric RGB foreground/background values, 50%
transparency, a half-gray mask and the actual inspector selector. Normal, Multiply,
Screen and Overlay match their expected formulas. An isolated bottom layer has no
backdrop to blend with; the tooltip explains this. No compositor replacement was
needed. Live animated output is also tested through the UI timer, scheduler and
real MSI serializer for both JARGB1/JARGB2 from a paused start. A recording transport
confirms changing reports; actual device behavior remains a separate observation.

### Per-device LED arrangement

Select an individual component and choose **Edit LEDs** in Layout. Under **Place LEDs** the **Shapes and transforms**
menu offers Line, Circle, Ellipse, Rectangle, Matrix, L-Shape, and U-Shape.
Mirror commands reflect the selected points, or all visible points when no points
are selected. These operations preserve LED addresses. You can
drag individual numbered LEDs to refine their positions, use the wheel to zoom,
and **Fit LEDs** to frame the result. **Reset arrangement** restores the geometry
from when the dialog opened. Cancel discards changes.

Changes apply to the selected instance via a component variant in one undo step.
The **Wire LEDs** tab edits address order and groups points that share an address.
For a device with fixed wiring, its LED count and physical address order stay
locked, and sampling uses the new positions with the original wire mapping.

### Live layout movement and output selection

Layout retains the animated effect canvas behind the hardware. Dragging a component
samples its temporary position immediately, including during resize/rotation;
actual output receives those samples before mouse release. Escape restores original
sampling positions; release commits one undo step. Clicking a member of a selected
group selects that member. Drag the group label to move the complete chain.

Hardware keeps its component/header inventory on the left. The right side is a
flat **Endpoint / Profile / State** table, one row per endpoint/profile pair,
including saved offline endpoints and explicit NVAPI profile targets not yet
detected. HID paths and PCI endpoints remain technical identities;
there is no duplicate header tree. Full endpoint paths are available in tooltips.
Selecting a component/header on the left scopes Stop/Resume to its channel and
names it in the button. Clicking an endpoint row scopes the actions to that
endpoint's configured channels.

Select a channel to stop/resume only its submissions; select the controller to act
on its configured channels. Running channels disable Resume. Unconfigured channels
have both actions disabled. Paused channels hold their last applied device state;
firmware-native animations can continue independently. A currently executing report
may finish when Stop is pressed. Other channels keep their controller connection.
The endpoint table expands to use available space rather than a fixed 100-pixel box.

### Restored integrated lighting

IOShield uses the original Canvas-to-`0x50` shared-color fallback, without claiming
per-LED control. The qualified RTX 5080 AERO OC uses NVAPI. Detected devices are
added to Hardware/Layout even for older embedded catalogs. Qualified ENE RAM
uses the installed official PawnIO 2.x driver directly, approved by the user on
2026-10-24. Run the app as administrator and use Hardware > Refresh. Discovery
verifies firmware and eight LEDs at 0x71/0x73; detected modules receive their own
Hardware/Layout placements. No OpenRGB process or network helper is used.

### RAM component geometry correction

Component coordinates use 20 canvas pixels per unit. The XPG eight-LED line uses
0.9 units per LED (126 pixels total at 100% scale). Loading a project repairs the
exact initially shipped 18-unit spacing; custom arrangements and placement
transforms are preserved. This changes spatial sampling only, never wire order.

### Physical LEDs and reserved protocol slots

Optional component `nonPhysicalSlots` lists reserved wire indices. They remain in
fixed-length reports and the coordinate table, but are excluded from visual LEDs
and shape arrangement. Vulcan has 105 physical keys and 39 reserved slots in its
144-slot buffer; Esc (wire 0 at 0,0) remains physical. Old embedded Vulcan definitions
receive the same explicit slot list on load, including instance geometry.
The geometry editor uses a constant screen size for LED circles and centered wire
numbers. Fit/zoom changes their positions on screen without shrinking the markers
or changing sampling coordinates. This also handles near-equal axis coordinates
in circular fan arrangements.

LED arrangement opens in a larger window with 32-pixel markers and 12-pixel
semibold white wire labels on dark blue. Markers retain their screen size when
fitting the device; reduced outer padding gives the geometry more room.

The toolbar hides the numeric preview-time field; Play/Pause still drives the
shared animation/output clock. Move/resize/rotation freezes the current frame and
uses that frame's animated transform for hit testing, rather than jumping to time
zero. Creating a shape or particle clears crop mode so the new layer is immediately
movable, even after cropping an image.

### Canvas playback, fullscreen and growing Layout

The second toolbar row has one icon-only preview button: green Play / red Stop. Stop freezes
the shared animation time; it does not turn off LEDs. Permanent Preview and
Devices chips show playback and actual output state separately. The internal
seconds field stays hidden. Use Hardware to stop/resume device output.

The top-right Layout canvas button opens that same live canvas in a fullscreen window.
Effects stays in the workspace so its tools, layers and properties remain available.
The fullscreen view has the same green Play / red Stop preview control. Escape or the canvas button
returns it to its original workspace without losing document edits.

Only Layout expands: its bounds include the initial 640x400 area and all physical
LED positions plus their marker margin, including negative coordinates. Bounds are
derived from placements on every draft/committed move, scale or rotation; undo and
project reload therefore restore them without a new file schema. Effects retain
the separate 640x400 raster. The composite effect image stretches across the Layout
world bounds; preview, component/channel sampling and real output share exactly
the same world-to-raster mapping. Expanding the bounds consequently changes other
components' sampled locations too. This does not allocate a larger effect image.

The bottom-right minimap shows the effect image, hardware locations in Layout and
the visible viewport. Click or drag inside it to navigate; wheel zoom and middle
mouse panning remain available. Fit canvas includes the expanded Layout bounds.

Horizontal and vertical canvas scrollbars appear as needed when the world exceeds
the visible area at the current zoom. They share the same pan position with the
minimap and middle-mouse navigation, including negative Layout coordinates and
transient hardware moves. The minimap sits above/left of any visible scrollbars
in the lower-right corner. Fit canvas hides scrollbars when everything fits.

Boundary validation: zoom ignores non-finite/non-positive factors; transformed
component coordinates and draft placements are validated before sampling. Finite
coordinates must leave arithmetic headroom for world spans and navigation zoom.
Scrollbar camera and thumb positions are synchronized at both endpoints; camera
clamping waits for the current drag/pan/minimap gesture to finish.
### Identify flash (2026-11-15)

Right-click one component in Layout (its chain must be a software channel) and choose
"Flash component (identify)". For 2 seconds its outputs show white and every other software
chain goes dark. Shared outputs light with it, so one fan on a splitter lights its siblings too.
The flash is transient: no undo entry, no revision change, not saved. Hardware receives it only
while output runs; otherwise only the Layout preview shows it. With the installed service the
editor sends an `identify` command and the service flashes and expires it on its own (the
component must already be synchronized to the service). Native channels cannot be flashed
per component and are left unchanged. Unit-tested at document level (serial and shared chains);
confirmed by the owner on the real fans (2026-11-15); shared-output siblings and native channels as described above.

## Snap to grid

The Preview toolbar provides a persistent Snap to grid toggle (default enabled)
and 1–100 px world spacing. Ctrl+Shift+G works across fullscreen and LED dialogs;
Alt temporarily bypasses snapping during a gesture. The LED dialog shares the
same toggle/spacing; component units are converted through the Layout scale
(20 px per component unit), independently of the dialog's presentation scale.

Layout component/group drags use one placement anchor and one translation for
the entire selection. Effects snap their base centers; drawing, gradient and crop
endpoints and resize pointers use world grid points. Uniform Layout resizing
preserves proportions, and rotation uses 15-degree increments. Selected LED
markers retain their offsets while their shared anchor snaps. Palette stops use
percentage increments and keep existing stop-order constraints. Freehand pencil,
eraser, fill, camera panning/scrolling and numeric fields retain continuous input.

The grid is an editing overlay only: preview frames and hardware output do not
contain it. Grid changes cancel an in-progress canvas gesture. Project files and
saved geometry are never resnapped merely by opening them or enabling the grid.
Each completed canvas gesture remains one undo step. Layer-list ordering, window
splitters and other non-spatial controls do not use a coordinate grid.

## Workspace navigation and catalog identity

The protected canvas viewport starts 48 logical pixels below the top and has
16-pixel side/bottom gutters. Painting, both scrollbar ranges and all camera
endpoints use that same area. Group labels participate in navigation bounds.
Scrollbars and the lower-right minimap appear only when content exceeds this area,
including after zooming. Effects keeps its fixed raster; Layout grows from item
bounds. Fullscreen retains playback controls and reserves the monitor's taskbar
insets, even on Windows systems where the taskbar stays above a fullscreen dialog.

Dragging Layout hardware near any viewport edge scrolls continuously, including
with a stationary pointer. Speed ramps across a 48-pixel edge zone, up to 720 screen
pixels/second. `LightingCanvas::setAutoScrollSpeed` accepts 0..4000 (0 disables it);
invalid/non-finite values leave the previous speed intact. Escape, hiding the
canvas and releasing the drag stop scrolling. Resizing a Layout selection keeps
the opposite corner fixed; scaling remains uniform. Undo restores the whole gesture.

Hardware product cards support manufacturer and category filters. Optional
`manufacturer` and `category` component fields survive saving and LED edits;
older catalogs infer identity, with Generic as the fallback. Custom definitions
start as Generic. Existing M25/Glacier names display the Phanteks prefix. Instance
numbers describe current chain order, not a suffix baked into a product definition.
Reverse fan variants are omitted from new selection without deleting saved devices.
New ordinary strip geometry is straight; Strimer cables retain their imported rows.
D30 selection uses a circular fan footprint with
its existing address count/permutation; only the exact old narrow D30 template
is migrated on load. Custom geometry remains intact. This is a visual arrangement,
not a newly measured physical LED map.

Open, Save and Save as are available next to the current filename. Save writes
the current file; Save as adopts the chosen path only after an atomic successful
write. Cancelling or failing a save does not redirect subsequent saves.

Animation preview uses a precise 16 ms UI timer and elapsed wall time. Hardware
workers retain their existing 33 ms minimum wait plus transport time; physical
smoothness is not proven by the faster UI refresh or simulated output tests.

### Addressable LEDs and NV5 MKII evidence

The LED editor maps logical sample positions to physical wire addresses. Serial
ARGB chains require correct component order/count; parallel splitters repeat the
same addresses. Multiple physical LED chips can share one address. The user's
observed gradients confirm separate addresses within fans, but do not establish
whether different fans share or extend address ranges. No wiring remap is made.

The official NV5 MKII product page does not specify a count for the built-in strip:
https://phanteks.com/product/nv5-mk2-black/
The hardware picker offers **Phanteks NV5 MKII / internal LED strip** with 16
addresses: position 16 is the owner-confirmed last visible position and 17 stays
dark (see [JARGB2_TOPOLOGY_TEST.md](JARGB2_TOPOLOGY_TEST.md)). This is an output
boundary, not a count of physical LED packages.
Phanteks lists 30 physical LEDs for D30-120, whereas the installed component
metadata uses 15 addresses. These quantities must not be treated as interchangeable:
https://phanteks.com/product/d30-120-black/

### MSI board configuration versus spatial pixel frames

User hardware report (2026-10-25): spatial gradients are visible within fan LEDs
in Layout, and work on keyboards/mouse, while physical ARGB fans change as whole
color groups. A read-only audit of the saved layout produces distinct per-LED RGB
values. Do not explain this observation as lack of addressable fan LEDs.

The restored IOShield Canvas fallback uses whole-board 0x50 Steady configuration;
ARGB uses 0x51 per-address colors. Saved assignment order previously sent ARGB
first and the IOShield configuration last. The original studio iterated its sorted
channel map with IOShield before JARGB. OutputSession now stably places MSI native
and shared-zone configuration before MSI per-address pixel channels, independent
of saved inventory order. This prevents a late whole-board update from being the
last operation after the spatial frame. Other driver modules keep their ordering.

This is a packet-order correction, not a physically verified firmware-reset claim.
Initial Advanced arming still happens in the driver on its first channel write.
A running-frame regression fails on the old late-0x50 order and asserts six distinct
RGB triplets on JARGB1/2/3, count, area and volatile Store flag after correction.
A separate full-pipeline fixture checks two shifted gradients against literal RGB
bytes through renderer, sampling, mapping and the actual MSI module serializer.
No physical device is opened by these tests. Real fan behavior needs confirmation
with the corrected build; user geometry, counts, mapping and project are untouched.

## Layer visibility, brush size and Delete

Layer visibility uses an eye / crossed-out eye. Click the eye or press Space with
the layer list focused to toggle it; visibility remains undoable. Source/mask
thumbnails do not prevent Space from reaching the layer's visibility state.
Stroke size in the tool-options row has a linked slider and numeric field, shared
by Pencil, Eraser, Line and outlined shapes (1..320 pixels).

Delete removes the selected effect layer (including its shape, paint or image)
from the Effects canvas/list, or selected components/group from Layout or the
Hardware inventory. A group is removed in one undo step. Removing the last
component also clears its software output assignment and layer target references.
Delete inside a text/numeric editor keeps normal text-editing behavior; empty
selections and key autorepeat do not remove additional objects. The same canvas
handler works in fullscreen. Component definitions remain in the catalog.

Erasing procedural layers edits their mask, preserving editable geometry. Entering
the mask tab preserves playback and selects Pencil; Play preview remains available,
and property refreshes never disable or repeatedly stop it. A drawing gesture pauses playback,
then resumes it only if it was running before the gesture, including mask gestures.
Empty/no-op gestures also finish the playback pause. Undo/redo does not require
creating a new shape to re-enable playback.

Physical confirmation (2026-10-25): the user reports the MSI configuration-first
build is much better and now addresses individual fan LEDs. This supersedes the
previous outstanding confirmation for that output-order fix; it does not qualify
unrelated hardware/color behavior.

### Scrollbar contrast and Effects preview divider

Horizontal and vertical scrollbars share the same dark rail and light handle,
including explicit page-region styling (no native dithered fallback). Hover and
pressed handles brighten consistently in both orientations. The shared style also
covers inventory/property scroll areas and scroll-area corners.

Effects has no fullscreen action. Its canvas and live hardware preview use a
highlighted 18px divider with a two-headed up/down arrow at the right edge, a
vertical resize cursor and a tooltip. Drag the line or arrow to redistribute the
space. Drag to either extreme to collapse one preview; drag the visible divider
back to restore it. Tools/layers stay in place. Layout keeps its existing fullscreen behavior.

Save As uses a floppy disk with a pencil, distinct from the plain Save icon. Its
tooltip names the action and Ctrl+Shift+S shortcut.

### Shared effect and hardware canvas extent

The hardware layout bounds determine the displayed extent and aspect ratio in
Effects and the Live Hardware view. Live Hardware always shows the complete layout, retaining the original world-to-raster sampling.
Moving components beyond any edge, returning them
inside the base area, and undo/redo update both views. Each pane fits independently
because its available screen area differs. Stored layers, brush coordinates and
masks retain their canonical 640 x 400 raster; the Effects view applies the same
world projection used by hardware sampling, including inverse pointer mapping.
Scrollbars and wheel anchoring use that projection too. This is a display change,
not a project migration or a change to component definitions or output packets.

### Mask playback, navigation and cosmetic hardware variants

Entering Mask preserves playback and selects Pencil, so the circle cursor paints
coverage immediately. Black hides, white reveals; Stroke controls brush diameter.
The composite keeps its animated time while inspecting masks. Drawing gestures
still pause temporarily for stable editing and resume the previous playback state.
The minimap reserves both scrollbar gutters to retain its position when a second
bar appears. It remains hidden when navigation is unnecessary.

Hardware display names omit Black/White housing color. The picker merges entries
only when the normalized model, LED geometry, mapping and other metadata match.
Saved component IDs, geometry and mappings are unchanged. The 193 shipped vendor
definitions are geometry only; they are not a bundled SignalRGB driver or
comprehensive device support.

### Detailed hardware artwork

Hardware selection, Layout, Live Hardware and the individual LED editor share
embedded original fine-line technical SVG drawings. Fans and fan frames have no
drawing of their own; they always show the fan photo.
Layout artwork follows component scale and rotation; reserved/nonphysical slots
do not enlarge the housing. This presentation does not change LED sampling,
physical indices, custom positions, component definitions or project schemas.
The LED editor retains draggable circles and centered wire numbers above the
non-interactive artwork. Pickers retain each category's intended icon proportions.

Owner front-view photos (`assets/hardware/photos/*_fv.png`) replace the drawing where a
category has one: fans, strips, cables, RAM, graphics cards, keyboards, mice, AiO
(120/240/360 by name), motherboards (`mainboard_fv`; the MSI I/O shield part keeps
`io_shield_rgb_fv`), cases (`pc_case_fv`) and water blocks (`cpu_waterblock_fv`,
`gpu_waterblock_fv` when the name says GPU) CPU air coolers (`cpu_cooler_fv`), RAM accessories (the RAM photo) and fan frames (the
fan photo) and light panels (`wall_panel_fv`) and SSD heatsinks (`ssd_cooler_fv`) and chair lighting kits (`gaming_chair_fv`) and pumps (`water_pump_fv`; 2026-11-28) and monitors (`monitor_rgb_fv`, owner photo 2026-12-07 for the AOC AGON3 rear ring). Only strip-like categories
(fans, case lighting, PSU shrouds, GPU holders, light towers, other)
draw a straight row of LEDs as a strip; a water block or case never does (owner report
2026-11-28: the Corsair GPU water block was drawn as a strip).
The Layout canvas shows the same photos and drawings at 40 % brightness and one fifth of their saturation, opaque (owner
2026-11-30: their own rainbow outshone the sampled LEDs); Devices and Attach keep the original. A part without its own
housing frame grows to the photo's aspect around its LEDs, as in Devices, so a case that lights only
a narrow front strip shows the whole case. LED strips keep their tiled drawing. A light panel with a single
address (the Nanoleaf Panel profile drives a whole set as one color) keeps a minimum of 6x6 grid units,
like a one-zone graphics card keeps 6x2.8; the size is an estimate, not a product dimension.

Artwork origins are recorded in assets/hardware/sources.json and
THIRD_PARTY_NOTICES.md. The third-party fan drawing and the Help > Artwork credits
entry were removed on 2026-11-29 (owner decision).
Qt SVG renders the compiled local resources; no runtime network or icon font is
required. Portable deployments include Qt6Svg.dll.

### Artwork alignment and custom device geometry

Artwork classification is separate from hardware identity. A fan-named custom
instance whose three or more physical LEDs are collinear is drawn as a straight
strip, without changing its model, mapping or coordinates. Coincident points are
not sufficient to infer a strip. Legacy mouse geometry with a baked quarter-turn
gets the corresponding contour orientation before its placement transform.

Per-key keyboards draw their real LED/key positions instead of a second generic
key grid. Zone keyboards have a full-height chassis, a physical key-layout drawing
and separate zone markers. The keyboard vector is based on the shipped Vulcan ISO
geometry; it is a schematic, not an exact Apex product image. Key markers rotate
with their component. Artwork, hit areas, selection handles, dashed group outlines
and navigation include the same housing bounds. Group frames and enabled component labels are painted after housings. Component
labels stay at the same lower-left anchor; tooltips carry the full name.

Single-zone graphics cards retain a recognizable card-sized visual housing; the
logo address stays at its original sampling point. A saved nonzero placement
rotation applies equally to chassis and keys. Use the existing Rotation field
to set 0 degrees when a keyboard should align with the canvas grid.

### Model labels, fullsize keyboards and zero-angle defaults

Fullsize keyboards now share the same registered Vulcan-derived SVG. Per-key
colored markers follow its key geometry; zone keyboards retain their real zone
markers rather than pretending to expose individual key control. The same source
is used regardless of per-key or zonal lighting.

Each Layout component has one optional small model label at a fixed lower-left anchor, including
when unselected. AIMO casing is normalized. Instance numbers appear only when
multiple placements have the same normalized manufacturer/model name, even if
custom geometry gives them different definition IDs. Numbers are stable in layout
placement order and are not chain positions or LED addresses. The list, properties
and canvas use the same model-name function. Controller header captions remain
for real component chains; dedicated peripherals do not have a duplicate caption.
Dedicated detected devices appear directly in the device tree, while their exact
output endpoint/profile assignments remain intact.

New placements already default to zero rotation. The field is now named Rotation.
Saved angles are retained unless explicitly edited. An explicitly requested change
to the user's Basilisk layout was handled separately with a private backup: its
existing rotation was absorbed into its local LED geometry, leaving world sampling
positions unchanged and exposing Rotation=0 with the wheel pointing upward. This
is not an automatic load migration and does not reset later user edits.

### Fixed-device settings versus attachable headers

Profiles whose channel address specifies componentId describe a built-in device
or lighting zone. Their settings dialog is titled Device settings and offers no
Append/Remove/Up/Down controls, instance picker or drag-reorder list. Device output
mode and playback-clock settings remain editable. Accepting preserves the exact
original component assignment even if hidden widgets have been changed.
The same rule is enforced by assignment validation: fixed-device channels cannot
contain more than one component, even when several smaller strips would satisfy
the total LED count. Empty native-mode assignments retain their existing support.
Attachable motherboard/controller headers retain full component-chain editing.

### Gaming workspace and responsive panels

The Ice revision (GS-06) of the native Qt Gaming-Pro-Studio theme
uses deep navy surfaces, a darkened panorama from the supplied branding in
the navigation/history header, and ice-blue/cyan focus/selection. Both adjacent header
bars paint the same window-relative panorama so resizing keeps the artwork aligned.
Inspector sections have clipped-corner navy headings with a short cyan top rule;
their original accessible names remain in sentence case. The workplane has a quiet
dot texture, drawn only as editor chrome, never into effect or device frames.
Theme roles are shared by the controls, rather than styled per parameter.
Compact panel spacing and short input/tab chrome keep the canvas central. System fonts
and local vector icons remain in use; no web fonts, decorative motion or new UI
dependencies are required. Hover, focus, checked and disabled states remain
distinct. Output errors retain text as well as a warning color.

The menu bar remains separate. Devices, Layout, and Effects share the branding
row with the logo. File and history commands, playback, Preview scope, zoom, and
Panels share the command row below. Narrower windows use the toolbar overflow menu.
View > Navigator and Inspector (also under Panels) close/reopen the side panels;
Ctrl+Shift+L and Ctrl+Shift+P are keyboard alternatives. F6/Shift+F6 cycle focus
through the visible Navigator, active canvas and Inspector; hidden panels are
skipped and Hardware disables editor panel navigation. Tools exposes the same
context-gated drawing tools and creation menus as the tool rail. View > Canvas
retains Fit/Zoom access; Preview provides playback and output-scope alternatives
when toolbar controls overflow. Preview playback remains separate from device output. Entering a window narrower
than 1180 logical pixels collapses the inspector once. Explicit choices remain
usable while compact and survive workspace switches. Returning to wide mode
restores the intended inspector state. Reset workspace restores both panels.
Hardware always hides studio docks and shows an actionable offline message when
no supported controller is detected. Output state remains visible in every tab.

The optional Live Hardware panel in Effects shows the complete layout.
The splitter still supports resizing/collapsing either pane. With no components
the complete preview panel, including its controls, disappears. This preview does not change component coordinates, effect layers, channel clocks or LED sampling.

Source / Motion / Mask tabs and an explicit Editing caption identify the active
task. Default layer names do not repeat an identical effect subtitle; custom names
retain their effect type. Move up/down buttons and Ctrl+PageUp/PageDown reorder the
selected layer using the same bottom-to-top compositing order as drag reordering.
Each valid move is one undo step; boundary actions and actions outside Effects
are disabled. Space still toggles visibility; Delete and text editing retain their
existing scope.

## Integer controls, live color and identity (2026-10-26)

The GUI audit implementation uses graphite/cyan chrome and the owner-selected
compact LS mark and wordmark in the application toolbar. Since GS-03, a darkened
panoramic crop also appears behind the navigation/history row; the full uncropped
banner stays in About, and its screens are conceptual artwork. The previous
vector branding proposals are superseded. Panels recovery is in the shared command row.
Labels lives in both editor canvas headers when components are visible.

New layer creates a paint source; New group creates a container. The searchable library adds generators, shapes, particles and images using the selected-group/sibling rule. Source holds particle type/settings and
primary/secondary colors. Drawing toolbar colors are brush state. Motion groups
rotation, intensity modulation, advanced transformations and color animation.
Pulse/Breathe/Combined preserves legacy simultaneous intensity settings.

The model still stores physical floating-point units. Numeric presentation uses
whole degrees/s, px/s, percent, source pixels for crop, milliseconds for trails and
channel offsets, and cycles/min for pulse, breathe and palette/particle rates.
Channel clock speed uses percent (100% normal). An approximation mark indicates
a saved value between integer display steps; simply focusing, refreshing or saving
does not round it. Hover shows the precise display-unit value. Right-click a slider
number for Reset/Zero, or press Alt+R while it has focus to reset its default.

Stop snapping controls palette snapping independently from the pixel grid.
A value of 1 means 100 positions across the color bar. It applies only while
Snap to grid is enabled; hold Alt to bypass it. Native speed/brightness retain actual firmware level indices: physical
ordering is not inferred from UI names.

Shared nonmodal color editing uses a saturation/value square, hue strip, integer
HSV, Hex, optional RGB and original/project/recent swatches. Edits preview live.
Apply commits one undoable color session; Cancel, Escape or dismissal restores
the previous state without touching the undo/redo branch. Autosave records the
pre-preview state until the color session is accepted. The optional screen
eyedropper uses one temporary capture window per screen, preserving each screen's DPI and the editor geometry. Only accepted colors enter recent history.

Reduce UI motion disables optional mouse-triggered picker fade/chevron rotation.
Keyboard navigation, sliders, painting and transform handles stay immediate.
Lighting playback is independent of this preference.


## Layer objects and interaction (2026-10-27)

New group creates an empty transparent container. Objects within it remain
individually selectable and editable. Layer targets, visibility, opacity, blend
and mask govern the composed output. Shape gradients edit fills, preserving shape
geometry. Click selects; shape drags create objects; G drags create gradients and existing grips edit them.
Raster brush dots and bucket fills retain their painting behavior. Escape cancels
transient creations without adding history. Space-drag temporarily pans.

The channel preview remains selected while editing. Per-frame composition caching
shares equivalent channel rasters across preview and output sampling. Output badges
count active, paused, failed and stopped channels; clicking opens Hardware, whose
selected-device details name affected channels. Focus devices has been removed.
Zoom/Fit use icons; compact LS branding belongs to the main toolbar, not Hardware.
The screen eyedropper samples directly from temporary per-screen capture overlays;
no window spans the virtual desktop or changes the Inspector layout.

Hue track regression: the rainbow track stays visible across the entire range,
including hue 359 near red. The picker overrides inherited slider fill colors;
its numeric HSV fields use plain values, matching the effect controls. Live
preview, cancellation and undo semantics are unchanged.

![Hue spectrum retained at 359](images/hue-picker.png)


## Authoring controls follow-up

Toolbar source menus create sources. The inspector deliberately omits source
replacement. Menus now
separate Gradients and patterns, Organic and noise, Shapes, Particles and Scenes.
Plasma blends animated sine fields; Ripples moves closed palette rings outward
(positive speed) or inward (negative). Both support deterministic seeking and masks.
Projects save as schema 22; older applications cannot read these new source IDs.

**Stop snapping** only controls dragging palette points: 1 means one percent
of the bar, not an effect parameter. It applies with Snap to grid enabled; Alt
bypasses it. Hex edits survive preview refreshes and Return commits valid #RRGGBB.

Voronoi cell motion speed is cycles per minute, now -30..30. Zero freezes sites.
Euclidean measures straight-line distance, Manhattan adds axis distances (diamond
cells), Chebyshev takes the largest axis distance (square cells). These rules choose
the nearest site, changing cell boundaries, not physical LED spacing.
Radar sweep speed is revolutions per minute: positive clockwise, negative
counterclockwise, zero still. Labels and tooltips explain these source-specific rates.
Fireplace detail ranges 1..16 (texture density); height ranges 10..200 relative to
source height. Enlarged flames remain clipped within a softly faded source footprint.
The palette's final color no longer paints the outside of Fireplace's rectangle.

Use **Hand (H)** and left-drag to pan either canvas. Space + left-drag and middle-drag
remain available from other tools. Dragging the effects workspace margin also pans.
Effect grips and gradient guide lines use smaller screen-space strokes and handles;
hit targets stay large enough to grab. Pan changes the camera without project edits.


## Precision tools and editor polish

Snapping is configured once under **Align / Snap**: Snap to grid, Canvas grid,
Color stop step, and Smart guides. Palette editors no longer contain snapping
settings. Color step is a percentage of the color bar, only applied to drag
snapping while the grid toggle is active; Alt bypasses it. Ctrl+Left/Right moves
the selected palette point by that step; Ctrl+Alt+arrows moves by 0.1 percent.
Plain arrows change the selected point. These preferences do not rewrite projects.

Pan is an outline hand icon in the exclusive tool rail; H selects it. Its checked
state matches the active tool, stroke/color controls disappear, and the minimap
still navigates. Space temporarily pans from other tools and clears on focus loss.
The startup camera fits before any screen-anchor transfer; visible mode switches
preserve the screen anchor even if the inspector changes width.

Source descriptions and core pattern controls precede compositing and palettes.
Opacity now has an editable number next to the slider. Menus follow File, Edit,
View, Help; Panels contains panel visibility and workspace reset. The navigator
has more label space. Procedural sources use transform grips in Move; explicit
Gradient mode remains available without always drawing a misleading arrow.

Additional sources: Lava Lamp (blob count/seed), Checkerboard (grid size), and
Kaleidoscope (symmetry repetitions). Lava Lamp lives in Organic and noise;
Checkerboard/Kaleidoscope in Gradients and patterns. These types require schema 19.
Aurora remains loadable as a legacy wave source but is omitted from new-source menus.

Panel preferences are persisted separately from Qt dock geometry. Hiding panels
for Hardware or compact mode does not overwrite the editing preference. Legacy
sessions without explicit preferences use their saved Qt dock visibility.


## Distinct source capabilities and particle authoring

Source creation lives in the tool rail and Edit > Add layer. The inspector no
longer offers Change selected effect or a source replacement selector. Adding a
source does not replace or reinterpret the selected source.

Particle sources expose a labelled **Particle colors** palette with 2..16 editable
stops. Stop colors/positions, hex input, undo and save/load use the existing palette
contract. Legacy files without particle palette data retain their original primary/
secondary colors. Color animation and hue motion also operate on particle palettes.
Burst emits short, staggered cohorts with individual velocities, gravity, fading
and size evolution. Its default sprites are circular particles, not connected rays;
optional temporal trails remain available as an explicit choice.

Aurora is retained for existing project loading and rendering but removed from
new-source menus: its noisy sine ribbon did not add a distinct authoring capability.
New candidates must add behavior that existing sources and motion/compositing cannot
reasonably recreate; palette changes, shape swaps and presets alone do not qualify.

Two sources pass that gate. **Lightning** creates seeded, branching discharges with
per-flash geometry and an explicit flash lifetime; Organic and noise contains it.
Bolt count (1..12), flash rate, width, seed and palette are editable. **Starfield**
projects moving stars through depth, creating perspective acceleration and size
changes rather than a translated 2D particle field; it lives in Particles. Count,
speed, size, seed and palette remain normal particle controls. **Spiral** (-360..360
degrees, Starfield only, schema 28) turns each star on its way out: with 90, a star that
starts at 20 degrees leaves the side of its frame at 110 degrees, also towards a corner: the turn
follows the square distance max(|x|,|y|) to the frame side, not the round one (CodeRabbit 2026-12-02); beyond the
frame the turn eases out to at most one more spiral (owner 2026-12-02). Object rotation still turns the whole
field. Stars are not cut at their frame: like glowing stars they fly past it and fade out
between 1.6 and 2.4 half frames, and only stars inside the frame wrap around the canvas
(a turned frame had cut big stars into wedges). Both are independent root sources. Neither imports upstream scripts or requires new dependencies.

Schema 20 adds their IDs. Schemas 1..19 remain readable; files assigning the new
IDs to older schemas reject atomically. Existing Aurora IDs remain readable.
New regression captures are distinctive-particles.png (three times per source)
and particle-burst-editor.png in the native editor artifacts directory. Physical
hardware output is not established by raster/UI tests.

### Independent wave distortion

Horizontal distortion and Vertical distortion displace their respective axes; zero
disables either axis independently. Both use bilinear sampling and extend boundary
pixels instead of wrapping the opposite canvas edge. Linked masks use the same
displacement. Schema 21 stores vertical amplitude; older projects default it to zero.
Studio numeric fields share one compact, font-aware width (64 logical pixels at
the standard font), not an individual width derived from each range or value.
Changing selections or values does not move the number column. Exact legacy
values and their approximation marks remain preserved; full precision stays in
the tooltip. Horizontal and vertical motion expose -500..500 scene units per
second; existing saved speeds retain their meaning (100 is not rescaled).

## Artwork, continuous gestures and spatial controls (GS-06)

GS-06-R2 removes the tall artwork toolbar. The owner-approved 3840 x 2160
aurora photo fills the window behind dark translucent chrome. It scales
proportionally with centered scenery cropping; the compact logo remains a
separate navigation element. The outer editor workplane reveals the scenery; document checkerboard and
mask pixels remain opaque. Standalone and preview-only workplanes remain opaque. About retains a complete-image fit of the original branding.
See [background and mask validation](HEADER_MASK_CLARITY.md) for current proof
and remaining limits.

Effect gestures no longer toggle Play/Stop. The gesture's transform reference time
is captured at press while live rendering advances normally; pointer movement
therefore does not rebase on every timer tick. Explicit Stop is retained on release
and cancellation. Mask editing follows the same playback contract. In Layers,
selection tint spans the row with one marker at its left; Source/Mask cells retain
keyboard focus feedback without repeated cyan selection seams.

| Source | Control | Display range |
| --- | --- | --- |
| Plasma / Kaleidoscope | Spatial frequency | 25..400 percent; 100 preserves original frequency |
| Plasma / Kaleidoscope | Color contrast | 25..300 percent; 100 preserves original contrast |
| Plasma / Kaleidoscope | Pattern distortion | 0..100 percent; zero preserves original shape |
| Kaleidoscope | Repetitions | 1..64 symmetric sectors |
| DNA | Wave width | 25..400 percent of the original horizontal turn spacing |
| DNA | Wave amplitude | 0..45 percent of source height |
| Visor | Band width | 1..50 percent of source width |

Schema 22 adds four metadata-backed spatial values with neutral defaults. Old files
remain readable; their original formulas remain when the new controls are neutral.
Older applications reject newly saved schema-22 files rather than discard settings.
The visual character of Lightning/Fireworks is intentionally updated even for old
saved sources; source geometry, palette and saved count/rate remain intact. New
Fireworks sources default to 320 sparks, with a supported UI maximum of 400.

### Startup compatibility hotfix (2026-10-30)

Window-state version 5 rejects older Qt dock/toolbar layouts because the recorded
pre-artwork arrangement can crash before the first window appears. Geometry,
explicit panel visibility and project/recovery data still restore independently.
The old dock/toolbar arrangement resets once; new arrangements persist normally.
The recorded-state fixture excludes all project and hardware data.

### Image-editor crop and visible preview scope (2026-11-13)

Select an imported image and activate Crop. Drag a rectangle, drag inside it to
move it, or drag its corner handles to resize. Mouse release leaves a pending
frame; Enter, keypad Enter or a double-click applies it. Escape cancels.
Selection changes, focus loss and leaving Crop discard the pending frame.
Applying creates one undo entry, retains the source image, composes with an
existing crop, and adjusts center/extent so the selected pixels stay in place
at the captured transform time, including rotation. The new center becomes the
subsequent animation pivot; animated rotation/zoom need not follow the old pivot.
Saved crops retain their existing renderer/schema interpretation. Zero-area or
invalid selections do not create an edit.

Preview scope affects the canvases and separate hardware preview only. Other
channels' housings fade and their displayed LED markers darken directly, even
over an equally colored raster; their outlines fade like the housing and they show
no LED numbers (owner report 2026-12-03: full white rings and numbers kept other
outputs visible). Dimmed disconnected devices look the same. Canonical output frames, sampled channel values
and the undo history do not change. Global effects can legitimately look identical
on multiple channels; scope does not retarget layers or stop output.
