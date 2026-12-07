# MSI Mystic Light (vendor software) - architecture

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Research note on MSI's Mystic Light / MSI Center, not on Lighting Studio. Static analysis only (ILSpy, .NET 4.8,
2026-10-17); decompiled sources are not part of this repository. Lighting Studio's own structure: `../HARDWARE_MODULES.md`,
`../WINDOWS_SERVICE.md`, `../OUTPUT_SESSION.md`.

## Result

| Finding | Status |
|---|---|
| Real color changes go through `MSI_LED` driver classes writing raw USB HID reports | confirmed (code) |
| `MLModule.dll` network servers (TCP 26820, UDP 26822/26823) | dead code, no call site; nothing listening (netstat) |
| HID 7-byte password `HID_Basic.init` | dead code; hidapi writes work without it |
| `StartProcessByUserUAC` in the service | dead code, no call site |
| `SyncData.DataBase` decrypts `Mystic Light Online Data.dat` (MSI zone catalog) | live; see `ONLINE_DATA_CATALOG.md` |
| `C_Encrypt` AES with MD5-derived IV from the key | weak crypto (fact, no impact on us) |

## Components

| File | Role |
|---|---|
| `Mystic_Light_Service.exe` | LocalSystem service; starts `LEDKeeper2.exe` and `muachost.exe` in the user session via Task Scheduler (S4U); custom commands 201-204 |
| `LEDKeeper2.exe` (LEDKeeper2 process) | device driver tree (`MSI_LED`, ~80 classes incl. third-party RAM); SignalRGB bridge (UDP 61337, `NETWORK_PROTOCOL.md`) |
| `MysticLight_AllDevice.dll` | standalone driver SDK, partly a copy of `MSI_LED` |
| `MLModule.dll` | managed despite the name; dead network servers; `CLEDParser` |
| `SyncData.dll` | profile data model, `C_Encrypt` |
| `Lib\MsiHid_GameSync.dll` | native generic HID access |
| `API_Mystic Light.dll` | MSI Center plugin, loaded in-process by `MSI.CentralServer.exe` |

800-series mainboard protocol: `../MB_800_HID_PROTOCOL.md`.
