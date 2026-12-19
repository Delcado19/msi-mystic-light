# Windows service

The installed `LightingStudio` service (LocalSystem, automatic) plays the saved project without the editor. The editor
runs unelevated and only while its window is open.

## Status

| Item | Status |
|---|---|
| Service output after boot, daily use | owner-confirmed |
| Hotplug: unplug/replug, Not connected section | owner-confirmed (R55, R58) |
| Conflict trace names SignalRGB as writer | verified on the owner's PC (2026-11-16) |
| Synapse with brightness off: no conflict dialog | owner-confirmed (R39/R40) |
| Standby/resume | owner-confirmed (2026-12-19) |
| One-UAC-prompt install on a clean Windows; bundled PawnIO install there | not tested |
| Uninstaller with the current behavior (box naming the kept folder) | not tested on a real installation |
| UAC stop of an elevated process (`--stop-process`) | fake tests only |
| Pre-login NVAPI, sustained frame rate under SYSTEM | not checked |

## Install, update, remove

- Extract the ZIP, run `installer/Install.cmd` (one elevation). Installs to `%ProgramFiles%/Lighting Studio`, creates the
  service and a Start-menu shortcut. `-WhatIf` validates inputs first. Close the editor before updating; user projects
  and playback data are kept. The Microsoft Visual C++ x64 runtime is a prerequisite.
- No tray editor and no logon task since R38 (a hidden tray editor kept a core busy); an update removes the old
  `Lighting Studio Editor` task.
- PawnIO missing: the bundled official 2.2.0 installer (`third_party/pawnio/PawnIO_setup.exe`, SHA-256
  `1f519a22e47187f70a1379a48ca604981c4fcf694f4e65b734aaa74a9fba3032`) runs `-install -silent`. Offline, no download.
- The installer replaces the whole `modules` folder. The eight module DLLs (`msi_gen1`, `peripherals`, `auxiliary`,
  `asrock_polychrome`, `hp_omen`, `gigabyte_fusion2`, `msi_mystic185`, `asus_aura_usb`, each `_module.dll`) are hashed in the protected
  `service.json` and verified before loading; unknown DLLs fail closed.
- Remove via Settings > Apps or `installer/Uninstall.cmd`: service, files, `%ProgramData%/LightingStudio`, Apps entry and
  the editor registry settings (`HKCU/Software/Lighting Studio/Editor`). `%LOCALAPPDATA%/Lighting Studio` and projects are
  never deleted; a box names the kept folder. The only question: also remove PawnIO (`-RemovePawnIO`; shared with
  OpenRGB, Fan Control and others). Refuses to start while any editor copy runs.
- Portable editor: detects a registered service and routes to it (no second writer). Without the service, RAM output
  needs an administrator process.

## Playback

- The editor streams the project (coalesced, every 80 ms during edits) to the service, which validates it and saves
  `%ProgramData%/LightingStudio/playback.json` atomically, with the used `componentDefinitions`. The service keeps its
  own animation clock (wraps after one day). Editor and service must be the same build for schemas 25-28.
- No project = no writes. Closing the editor keeps the last project running. Reopening the editor restores the
  service snapshot unnamed and never rewrites a user file.
- Pause selected / Resume selected in the Devices action bar (per channel) and Stop all output / Resume all output persist in `playback.json`.
  Stops keep the last colors. Suspend releases sessions; resume reopens and re-verifies them.
- Scan hardware runs through the service without UAC. Header fans and strips still need type, count and order from the
  user; they cannot be detected electrically.

## Device states and retries

| State | Service behavior |
|---|---|
| Running / Connecting / Paused / Stopped | normal |
| Not connected | Windows does not list the HID interface; waits for an arrival event, then continues |
| Not responding | listed but failing: retried alone after 1 s, 5 s, 15 s, 1 min, then every 5 min; resets after 1 min stable output, any HID change, resume or Scan hardware |
| Conflict | another program writes to it; checked once a minute; the error names the program |

- Presence reads Windows' HID path list (no device opened), at most once a second (median 0.22 ms).
- A full scan runs at start, after resume, on HID arrival, Scan hardware, Resume all output, after a conflict stop.
  It runs on a worker; the pipe keeps answering. A scan over 12 s is abandoned (editor request timeout 15 s).
- A hung driver call: the worker is set aside after 1 s, its endpoint shows Not responding and is not reopened until the
  call returns. RAM and GPU endpoints have no plug events and are retried as Not responding.

## Conflict detection

- Per device, never by program name. A configured HID endpoint the service does not hold is probed with an exclusive
  open; if busy, a 5 s USB trace (USB-UCX, USBHUB3; at most once a minute) looks for HID SET_REPORTs from other processes.
- Blocks only a sustained writer: at least 2 reports/s in all but one second, the last one in the final second.
  Opening or reading a device does not count (MSI Center's `CC_Engine_x64.exe` only reads).
- Matched to the physical USB device; a reused PID created after the last write is no proof.
- Not detected: interrupt-transfer writes (SignalRGB on the Vulcan), occasional writers (LEDKeeper2 on "Apply"), SMBus
  (RAM), GPU, bulk. Event layouts are undocumented (seen on Windows 11 build 26300); a trace without device events is
  reported as unavailable and blocks nothing.
- The editor's conflict dialog shows on every normal start (`--editor` skips it) and via **Resolve conflicts...** in
  Devices. Rows: writer, its devices, related processes of the same install folder (launcher first). The text recommends
  keeping the program and switching its lighting off, then **Check again** (LEDKeeper2 row: "switch Mystic Light off in
  MSI Center"); Stop is still offered for every row (suite detection not built, `VENDOR_SUITE_COEXISTENCE.md`).
- Stops only on an explicit request: the editor asks the window to close, then the service stops the process (or its
  service); higher-rights relatives go through UAC (`lighting_service_host.exe --stop-process <pid> <started>`; exit 0
  stopped, 1 failed, 2 bad arguments, 3 identity changed, 4 refused). Outputs reopen 1.5 s later. Start types,
  autostart entries and tasks are never changed. The portable editor still uses a name list and offers
  **Stop SignalRGB service (administrator)** via `sc.exe`.

## Security boundary

- Named pipe: owner SID checked before parsing, network logons rejected, 32 MiB cap, timeouts, limited concurrency.
  Clients verify the server PID and path through SCM.
- Commands: status/snapshot, project, scan, playback, output enable, channel pause, identify, retry, conflict list and
  stop request. A stop names PID and creation time and is honored only for a process the last detection listed that
  runs as the owner unelevated, was seen writing, or is a known lighting program.
- Renderer, document parser and modules run inside LocalSystem: part of the privileged attack surface. No separate
  low-privilege renderer; no full security audit.

## Diagnostics

- Startup failures: SCM and `%ProgramData%/LightingStudio/service-error.log`. `Get-Service LightingStudio`,
  `sc.exe qc LightingStudio`.
- Tests (`windows_service_contract`, `service_installer_plan`) use fake transports and a `--simulate` child host that
  refuses SYSTEM and hardware. They do not prove colors, SYSTEM device access, ACLs, reboot/resume or frame rate.
