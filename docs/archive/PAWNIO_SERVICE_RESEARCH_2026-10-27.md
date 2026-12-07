# PawnIO in the service - research (2026-10-27)

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Static research (sources, installed driver, Ghidra on `PawnIO.sys`). Result built: the LocalSystem service owns the
PawnIO handles (`../WINDOWS_SERVICE.md`); a separate PawnIO-only broker was not built.

## Facts

- Driver ACL `D:P(A;;GA;;;SY)(A;;GA;;;BA)`: SYSTEM and Administrators only; LocalService has no access. IOCTLs use
  FILE_ANY_ACCESS, so a handle must never be passed to a client; no generic execute API over IPC.
- The driver verifies every module against built-in keys (`BCryptVerifySignature`) before running it; a modified module
  is refused. Custom modules need upstream acceptance and signing.
- Installed driver 2.2.0 (DriverStore `pawnio.inf_amd64_a72a2f969b8b7496`, SHA-256
  `fca6e7d58b0cf38dbb913a2b9e532f48629145d395f454b16a9f58e97b8d3940`), signed by Microsoft WHCP, demand-start root device.
- `SmbusPIIX4.bin` pinned at 0.2.11 (SHA-256 `91f9b4b1c39e3d399ce48477a89d8f6bd3e58a2241064a4daec3a1513dff56e5`); a
  generic SMBus transport, so our code keeps the narrow ENE checks (PCI 1022:790b, port 0, 0x71/0x73, eight LEDs) and
  never touches SPD or flash.
- We hold `Global\Access_SMBUS.HTP.Method` for whole operations and restore the port selection; programs ignoring the
  mutex are not coordinated.
- License: installer redistribution is allowed; the unchanged official 2.2.0 installer ships since 2026-12-03.
  Driver and library are never shipped on their own.

## Open

| Item | Status |
|---|---|
| Sleep mode ShortBusy/AlwaysSleep instead of AlwaysBusy (RAM costs 2 x 24 % of a core in busy waits) | not measured |
| Batching ENE writes in a signed module | would need upstream work |
| Mutex across sessions under SYSTEM; cold boot and resume reachability | works in daily use; not tested systematically |
| `runtimeAvailable` checks the library ABI, not driver reachability | known limit |

Sources: PawnIO `9d529658`, PawnIO.Modules `24425a52` (github.com/namazso), https://pawnio.eu/.
