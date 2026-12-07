# RAM access on Windows - research (2026-10-24)

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Decision (owner 2026-10-24): direct PawnIO (installed PawnIOLib plus the signed AMD SMBus module), no OpenRGB and no
helper process. Built and owner-confirmed on the XPG modules (`../HARDWARE_MODULES.md`). The alternatives below were
examined statically and rejected; nothing was installed, invoked or written.

| Candidate | Finding | Verdict |
|---|---|---|
| SignalRGB `SignalRgbDriver.sys` (SignalIO) | create dispatch admits only `SignalRgb.exe`/`SignalRgbService.exe` after a signature check; IOCTLs bound to the opening process | not usable by third parties |
| MSI `SB_SMBUS_SDK.dll`, `SMBus_Engine.dll`, `MSIEneHal.dll` | PE32 x86, would need a 32-bit helper; init/reset side effects | rejected |
| MSI `NTIOLib_X64.sys` (`\Device\NTIOLib_MysticLight`) | SYSTEM/Admin ACL, no caller check; exposes raw port/PCI/MSR | rejected (vendor driver, too broad) |
| ENE `EneIo64.sys` | signed, not running, no proven call chain | rejected |
| AMD chipset INF (`1022:790B`) | identification only, no SMBus service | not a transport |
| OpenRGB | uses PawnIO itself; same ENE protocol (`0x8020` direct, `0x8100` colors) as SignalRGB's `ENE_RAM.js` | protocol reference only |
| WinRing0 and similar | known vulnerable drivers | never |

- MSI board, I/O shield and peripherals stay on HID; the RTX 5080 on NVAPI.
- SignPath (free OSS signing) could sign our EXE/DLLs later; it is not a kernel-driver path. Not applied.
