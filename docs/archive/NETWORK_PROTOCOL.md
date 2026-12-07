# MSI Mystic Light (vendor software) - local network interfaces

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Research note on MSI's software, not on Lighting Studio (which opens no network port). Static decompilation
(`ilspycmd`) plus a `netstat` check on 2026-10-17.

## Result

Raw HID is the only way to drive the hardware. MSI's own network layer is either dead or not an RGB channel.

| Interface | Status |
|---|---|
| TCP 26820 HTTP "Web API" (`MLModule CWebAPI`, no authentication) | dead code: `StartHostServer()` has no call site, port closed, registry key never created |
| UDP 26822 mobile pairing (`CBaseServer`, plaintext session IDs) | dead code; 26822 is used by `MSI.TerminalServer` over TCP for module download/process control, not RGB |
| UDP 26823 party sync (`CSyncServer`) | dead code |
| UDP 61337 SignalRGB bridge (`LEDKeeper2 RGBControlClass`) | live code, started only at `LEDKeeper2.exe` start when registry `LED\SignalRGB_Switch=ON`; not observed listening |
| GUI to backend (`API_Mystic Light.dll`, `IPlugin_SDK.Transfer_Command`) | in-process call inside `MSI.CentralServer.exe`, no network |

## Details

- The SignalRGB bridge forwards per-LED packets to `MSI_800sLed.Gen1_Adv_ApplyArea_Byte` for JARGB1-3, JAF and SelectAll:
  the 0x51 / 727-byte per-LED report (`../MB_800_HID_PROTOCOL.md`). So MSI's own software uses that report.
- The dead servers would have opened a `netsh advfirewall` rule on start.
- `MSI.TerminalServer` protocol (26822/TCP): one short connection per call, framed
  `[0x10][SourceID][DestID][payload]`; commands such as `DownloadModule`, `ProcessWatcher_Start/Stop`.

## Not checked

| Item | Status |
|---|---|
| Port 61337 after setting `SignalRGB_Switch=ON` and restarting `LEDKeeper2.exe` | not tested |
| IPC path of the `"SignalRGB_On"` / `"MSIMLSDK_On"` commands | not traced |
