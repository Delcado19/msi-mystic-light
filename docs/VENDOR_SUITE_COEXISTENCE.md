# Vendor suite coexistence

Goal (owner 2026-11-16): suites that also own macros, key remapping or DPI (Razer Synapse, SteelSeries GG, Roccat Swarm,
Logitech G Hub, MSI Center, G-Menu) must keep running; Lighting Studio drives the lights. No executable name list as the
trigger.

## Status

| Item | Status |
|---|---|
| Conflict dialog recommends switching the suite's lighting off and **Check again** before any stop | built (R41) |
| LEDKeeper2 row: "switch Mystic Light off in MSI Center" | built (R56) |
| Only a sustained writer (>= 2 reports/s) counts as a conflict (`sustainedWriter`) | built (R40), owner-confirmed with Synapse |
| Basilisk: our driver sets brightness 255 so Synapse can stay with brightness off | built (R39), owner-confirmed |
| Classify a writer as suite (it also wrote to devices/interfaces we do not drive, or to a peripheral) | not built |
| "Leave this device to <program>" (exclude the endpoint from our output) | not built |
| Drive devices through vendor SDKs (Chroma, iCUE, LED SDK, GameSense) | not researched |

## Measured

- Razer Synapse 4 (USBPcap, 2026-11-26): lighting "Static" sends one colour frame (0x0F/0x03) every 5.0 s; brightness
  OFF sends nothing but leaves device brightness 0. On resume it sends a short burst (no longer blocks since R40).
- MSI Center: with Mystic Light off, LEDKeeper2 sent no writes for 90 s (2026-11-16); the module can be uninstalled
  separately.
- Pattern for other suites: switch the suite's lighting off, check it stays silent, restore any brightness/mode it leaves.

## Unknown

| Item | Status |
|---|---|
| Synapse resetting brightness 0 on start, profile switch or resume | not measured |
| Suites writing via interrupt OUT, SMBus or bulk | not detected by our capture (Linux: no conflict check at all) |
| Aqua Computer, ARCTIC, ASUS Armoury Crate, be quiet!, Cooler Master, Corsair iCUE, DeepCool, EK, Fractal, HYTE, InWin, Lian Li, NZXT CAM, Phanteks NexLinq, Thermaltake; board suites (ASRock, Biostar, Colorful, ECS, EVGA, Gigabyte, Maxsun) | not measured |

## Open owner questions

1. Default for a suite conflict: leave the device to the suite, or ask every time?
2. Should "leave device to the suite" persist per device?
3. Are vendor SDKs in scope?
