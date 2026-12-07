# AOC AGON3 AG276QZD2 "Light FX" - protocol notes

Static analysis of G-Menu (2026-12-06), no vendor code copied. Driver: `src/backends/AgonLightFx.*`, profile
`aoc-agon3-ag276qzd2` (untested flag, opt-in).

| Item | Status |
|---|---|
| Our USB path (software mode, 10-byte frames to 0xE9E0) changes the rear light's color | owner-confirmed (R78, one color, G-Menu closed) |
| Per-LED color | not available on any path found |
| G-Menu itself sets colors over DDC/CI, not USB | proven by the owner's USB capture |
| Leaving out `Ec_Init` (trim load) is harmless; achievable frame rate; long runs | not checked |

Labels: **PROVEN** = read in the decompiled vendor code or in Windows; **INFERRED** = derived, not checked.

## Sources read

- `C:\G-Menu` (owner's install): Electron front end, .NET back end in `resources\bin` (vendor "Zeasn").
- `Zeasn.USB.ENE.Lib.dll` (.NET, obfuscated), decompiled with ilspycmd. Opaque predicates resolved from the
  module constants (85 of 100 automatically; the 3 left on the Type1 enter/leave path evaluated by hand). Read fully: `ENEWrapper`, `EcDEV`, `EcInitParam`,
  `ECBUS`, `light`, `TMain_ParameterSet`, `MNTLightEffect`, `AOCENE_05F6_Type`, `CUSBENE6K7750`, and in the
  light class: enter/leave software mode, the mode dispatcher, the three 10-byte frame builders, the two
  "Default"-only colour/effect writers, the tick writer, the write wrapper. Only summarised (assignments and
  writes): the brightness/speed writers and the per-mode fallbacks. Not read: the CS:GO game-state path (it
  writes only to PID 0xAC42).
- `resources\bin\lib\ENE\EneEc.dll` (the copy the .NET code imports; `resources\bin\EneEc.dll` differs and is
  not used), decompiled with Ghidra 12.1.3 headless. Read: the exported `Ec_*` functions, the WinUSB register
  read/write, the device-descriptor read, `Ec_Init` and its three helpers (one level deep).
- Windows (read-only): `Get-PnpDevice`, registry `Device Parameters` of `USB\VID_05F6&PID_AC37&MI_00`.

## Device and transport

- PROVEN: the monitor is USB 05F6:AC37 with two interfaces. MI_00 "AGON3 AG276QZD2 Light FX Device" runs on
  WinUSB, device interface GUID `{6987B675-8CBC-4BD3-A557-C627CEA223DC}`; MI_01 is a plain HID interface.
- PROVEN: `EneEc.dll` opens WinUSB devices by two built-in interface GUIDs; the first is exactly the monitor's.
  The controller is an ENE embedded controller ("6K7750" family); the API is register read/write.
- PROVEN: G-Menu sorts ENE devices into three types: VID 0CF2 PID 7750 = "Default"; VID 05F6 with chip ID 0x7736
  = "Type_7736"; any other VID 05F6 chip = "Type1". 0xAC37 is also in G-Menu's Type1 PID list. INFERRED: our
  monitor is Type1 (its chip ID was not read).

## Register access over WinUSB (PROVEN, EneEc.dll)

| Operation | bmRequestType | bRequest | wValue | wIndex | Data |
|---|---|---|---|---|---|
| write registers | 0x40 (vendor, host to device) | 0x80 | register >> 16 | register & 0xFFFF | the bytes, max 4096 per transfer |
| read registers | 0xC0 (vendor, device to host) | 0x81 | register >> 16 | register & 0xFFFF | the bytes |

VID/PID are read with the standard GET_DESCRIPTOR (device, 18 bytes).

## Type1 sequence used by G-Menu (PROVEN, .NET)

Every write is followed by a 100 ms sleep in G-Menu (`Thread.Sleep(100)` in its write wrapper). INFERRED: this is
G-Menu's choice; whether the controller needs it is unknown.

1. **Enter software mode** (before every frame): register 0x0023 <- 0x00, then 0xE021 <- 0x10, 0xE031 <- 0x10,
   0xE02F <- 0x01, 0xE03F <- 0x01 (one byte each).
2. **Frame**: 10 bytes to register 0xE9E0:
   `[0] mode, [1] rainbow (0/1), [2] brightness (clamped to 3), [3] speed, [4] R, [5] G, [6] B,
   [7..8] Windows GetTickCount low 16 bits (little endian), [9] 0x8E`.
   Mode 0 = full light (static), 1 = breathing, 11 = blink; the dispatcher always takes this path (its
   "software mode" check returns a constant true).
3. **Tick** (G-Menu timer): 2 bytes GetTickCount low 16 bits to register 0xE9E7.
4. **Leave software mode**: 0xE021 <- 0x00, 0xE031 <- 0x00, 0xE02F <- 0x01, 0xE03F <- 0x01, then 0x0023 <- 0x04
   (order corrected 2026-12-06 after resolving the remaining opaque predicates).

Model name: 1 length byte at 0xE9F0, the ASCII name from 0xE9F1. Firmware version: 5 bytes from 0xB500, version
= byte 4. (Type_7736 uses 0x2000_07F0/0x2000_07F1 and 0x2000_0700 instead.)

## What this means for Lighting Studio (INFERRED)

- The rear light has several individually coloured LEDs: the owner's video of G-Menu's demo mode (2026-12-06,
  9 frames) shows a moving multi-colour gradient along the frame. That gradient is INFERRED to run in the monitor's
  firmware (G-Menu's built-in effects such as gradient shift). The software path found here carries one colour for
  the whole frame; no per-LED data was found in any Type1 path that was read, so R77 colours all LEDs alike.
- Live output would mean repeating the 10-byte frame (mode 0, colour from the canvas). The achievable rate is
  unknown: G-Menu sleeps 100 ms per write and re-enters software mode before every frame.
- Open before any send: whether `Ec_Init` changes the controller. For some chip families it runs "EcLoadTrimData",
  which writes; which branch the monitor's chip takes was not traced. Our own driver would skip `Ec_Init` and send
  only the app-level writes above; whether the monitor accepts that is unknown until tested.
- G-Menu opens the interface exclusively (CreateFile share mode 0) and keeps it open while it runs; it was
  running on the owner's PC on 2026-12-06. Lighting Studio does the same, so only one of them can drive the light.
- Our driver deviates from G-Menu: software mode is entered once on open, not before every frame; no `Ec_Init`; no
  separate 0xE9E7 tick (the frame carries the tick); 10 frames/s. The owner's R78 test showed the color changes this way.

## USB capture 2026-12-06 (owner, USBPcap on all root hubs, G-Menu running)

Owner actions in G-Menu: static red, green, blue, then demo mode, then breathing in orange. Monitor on hub 3,
address 5. PROVEN from the capture: the only traffic to the monitor were control transfers on endpoint 0; no HID
or bulk data. Seven times (19.4 s to 66.4 s) G-Menu sent exactly the *leave software mode* sequence (0xE021 <- 0,
0xE031 <- 0, 0xE02F <- 1, 0xE03F <- 1, 0x0023 <- 4, about 110 ms apart), once a 2-byte tick to 0xE9E7, and never a
frame to 0xE9E0. So for these actions the colour does **not** travel over USB.

INFERRED: G-Menu hands the light to the monitor's own controller and sets colour and effect over the display
cable (DDC/CI); `Zeasn.Monitor.Lib.dll` names "LightFX" and "ResetToLightFX". G-Menu does not use the software-mode
path, but the monitor accepts it (owner test R78).

## Display-cable path (static, 2026-12-06)

Sources read: G-Menu front end (`resources\app.asar`, extracted locally to `build/research/gmenu-asar/`) and the
decompiled `Zeasn.Equipment.Base.Lib` (`AOCOper`: GetLightFX, SetLEDColor, SetLightFX, SetLEDIntensity,
SetLightFXMode, SetSetPattern) and `Zeasn.Equipment.Entity.Lib` (`LightFXInfo` and its enums). Not resolved: the
encrypted attribute names in `LightFXInfo`, i.e. the DDC/CI VCP codes behind them.

- PROVEN: G-Menu's model list marks AG276QZD2 `SupUsbDDC:false`, so its monitor settings go over the display cable.
- PROVEN: the whole host interface for the rear light is: an effect from a firmware list (`LightFXMode_*`, e.g.
  Static, Gradient Shift, Breathing, Rainbow, Wave, Flashing, Demo, Audio, CS), a pattern (red, green, blue, rainbow
  or user defined), the user-defined colours as one foreground and one background RGB, an LED intensity
  (off/low/medium/strong) and a light-FX level (off/low/medium/strong). There is no per-LED colour anywhere.
- INFERRED: the multi-colour gradients (demo video) are computed by the monitor's firmware; a host can choose the
  effect and at most two colours, not individual LEDs. Live per-LED output is not offered by G-Menu on either path.
