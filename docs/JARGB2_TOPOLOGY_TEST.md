# JARGB2 topology (MS-7E62) - hardware tests 2026-11-13/14

Owner setup: four Phanteks M25 fans (three side fans linked, one bottom fan) and the Phanteks NV5 MKII internal case
strip on JARGB2. Tests sent single colored positions (727-byte 0x51 frames, area 0x0401, 120 positions) and the owner
watched. They describe visible response, not the hidden wiring.

## Result

| Component | Output positions (one-based) |
|---|---|
| Each of the four fans | 1..6 (all four mirror the same six addresses) |
| Case strip | 1..16 (16 is the last visible LED; 17 stays dark) |

- Each fan address lights two LEDs mirrored about the vertical axis (12 points, 6 addresses, cable at 6 o'clock).
- 16 output slots in total: 1..6 shared by all five parts, 7..16 strip only.
- Splitter, pass-through or controller mirroring cannot be told apart from these tests.
- In the editor: Connector settings > Splitter cable or **Starts at LED** per device; for overlapping addresses the
  part higher in the chain supplies the color (schema 23+). The NV5 strip is a 16-address product.

## Not checked

| Item | Status |
|---|---|
| Positions 7..15 one by one | not tested singly |
| Physical LED package count of the strip | not counted |
| Why JARGB2 dropped from Advanced (9) to mode 0 after sleep (fixed then by a 0x50 report with byte 17 = 9, Store 0) | cause unknown |
