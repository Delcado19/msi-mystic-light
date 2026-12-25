# Output path

How a project becomes device reports. Installed mode: the service does this (`WINDOWS_SERVICE.md`); portable mode: the
editor's `OutputPanel` does it directly.

## Status

| Item | Status |
|---|---|
| Point rendering equals raster sampling (`pointsMatchRaster`, `pointOutputMatchesFrameSampling`) | tested (software) |
| MSI 0x51 bytes, native caching, faults, reconnect, scheduler pacing | tested with recording fake HID and the real MSI module |
| Physical colors, USB timing, hung OS drivers, unplug detection | not tested by these suites; observed only in owner use |

## Pipeline

1. `prepareOutput(document, seconds)` (service) or `prepareOutput(document, frame, seconds)` (editor) builds one
   `OutputFrame` per endpoint/profile: channel sampling, clocks, layer targets, wire mapping, shared addresses, Identify
   overlay and transient (dragged) placements. It never opens a device.
2. The service path evaluates analytic sources (Static Color, gradients, patterns) only at LED pixels: an LED at (x,y)
   reads pixel (int(x), int(y)) at its center. Shapes, particles, Image and Paint still render a raster per layer.
3. `OutputSession` (one per endpoint, single-threaded, synchronous) validates a whole frame before any write (`stage`),
   then `flush()` sends software colors and native settings only when changed. A failed write discards the rest, closes
   the driver and transport and sets `Faulted`; reconnect starts with fresh caches. Stop sends no off/restore report.
4. `OutputScheduler` owns a session on one worker thread: one pending frame (newest wins), 33 ms between iterations, no
   catch-up bursts, run generations reject stale submissions. States: Stopped, Starting, Running, Stopping, Faulted.
   Stop is nonblocking; an in-flight OS call may finish.

## Behavior

- Configured, detected endpoints connect automatically after the project loads; offline endpoints are skipped.
  `--scan` and `--inspect` never write.
- Edits, masks, undo and dragging stream live; topology or native-mode changes rebuild the affected workers.
- Pause selected / Resume selected (Devices action bar) withholds commands for chosen channels; the controller stays open and other channels keep
  running. Paused native firmware animations keep animating. Pauses are session-local in the portable editor.
- Portable editor: a faulted endpoint is retried every 2 s; global Stop output disables retries until Resume or the next
  launch. Service retry intervals: `WINDOWS_SERVICE.md`.
- Presence: checked on Windows HID arrival/removal (debounced 500 ms), reading the HID path list without opening devices.
  RAM and GPU endpoints have no presence check; a failed write faults them.
- MSI: shared-zone configuration (0x50, all 18 zones, volatile) is sent before per-address colors (0x51). Unassigned
  zones are not read back or preserved.
- Layout sampling maps the 640x400 raster onto `layoutBounds` (all LED positions), shared by preview and output.

## Transports

| Endpoint | Transport |
|---|---|
| MSI boards, peripherals, Gigabyte Fusion2, HP Omen | hidapi |
| I/O shield | MSI 0x50 shared color |
| RTX 5080 AERO OC | NVAPI (handshake when the worker opens it) |
| XPG RAM | PawnIO, on Linux i2c-dev (ENE identity verified on discovery and again on open) |
| AOC AGON3 | WinUSB |
