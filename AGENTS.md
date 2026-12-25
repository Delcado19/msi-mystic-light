# Agent instructions

Read `CONTINUE.md` first: it holds the current state and the open points. Then read `CLAUDE.md`: its rules apply to
every agent, including the graphify workflow (`graphify query` before reading code, `graphify update .` after code
changes). The platform rule below is repeated from it; keep both files in sync when a rule changes.

## Platform-specific code (owner rule 2026-12-07)

Linux support is experimental and growing (CONTINUE.md, planned item E). Keep Windows from becoming one block Linux cannot be added to,
and that breaks one or both systems on every update:

- New operating-system-specific code goes into its own file behind an interface (one interface per concern: service
  host, bus access such as SMBus/USB, device and power events, vendor-suite conflict checks). CMake picks the platform
  file; shared files never gain new `#ifdef Q_OS_WIN` blocks.
- Driver logic stays platform-neutral: a driver says what to send; the transport below it (PawnIO, WinUSB, i2c-dev, later
  libusb) decides how.
- When you touch an existing `#ifdef Q_OS_WIN` site, move it behind such an interface if the change is small; otherwise
  leave it and say so. Do not rewrite untouched hardware paths just for this (they need hardware tests again).
