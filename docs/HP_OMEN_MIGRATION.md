# HP Omen 30L module

First independent module (2026-10-30). Status: built and tested with fake transports; never run on an HP Omen.
Behind the untested-hardware opt-in with two warnings (owner decision 2026-12-19).

## Sources

- OpenRGB `Controllers/HPOmen30LController/`, commit `aac7e5511439e020ddae88e78bd400c71b8d4a9c` (GPL-2.0-or-later, as
  our module).
- SignalRGB plugins (beta `9511979f`): no Omen 25/30 or PID 84FD implementation found. One source only.

## Protocol used

- HID `103C:84FD`, exact descriptor match, API 2 output reports of 58 bytes; no feature writes.
- Seven zones, one color each: logo, bar, front fan, CPU cooler, bottom/middle/top fans (IDs 1..7).
- Canvas: Direct 04, ARGB slots (stride 4), intensity 100. Native: Static 01 (RGB stride 3, one color), Off 05,
  Breathing 06, Color cycle 07, Blinking 08, Wave 09, Radial 0A (1..6 colors, one packet per color).
- Brightness 0..5 -> 0..100 in steps of 20; speed 0..2 -> 1..3. Powered-on bank 1 only.
- No save, reset or firmware command. A failed palette write stops further packets.

## Not checked

| Item | Status |
|---|---|
| Populated zones, color order, native modes, brightness/speed on a real Omen | not tested (needs an owner of the PC) |
| Persistence after disconnect | not checked |
| Linux build and permissions | not checked |
