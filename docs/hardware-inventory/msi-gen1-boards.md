# MSI Gen1 profile inventory (2026-11-30)

This is a static, facts-only profile change. The 75 additional profiles are
**implemented, not hardware-tested**. The owner's existing MPG B850 EDGE TI WIFI
profile is hardware-confirmed by the owner and unchanged since commit `7d45222`
except for the `hardwareStatus` line added later; it is not newly qualified by
this task. No driver changed.

## Sources and completeness

- A: `SignalRGB 2.5.86 Plugins/Msi/185 Byte Motherboard Controller/MSI_185Byte_Controller_0x0DB0.js`.
  Fully read, including the newer model library, both older protocol branches,
  detection, initialization, rendering, shutdown and permission handling.
  The 2.5.84 copy was read and compared byte for byte: no differences, 77,028
  bytes each, SHA-256 `9429953662b0dd2c69cf4a7e93abe4b0e7119272ff5fda3bc13a211d869ffc4f`.
  No license found; only identity, connector, zone and LED-count facts are used.
- B root: `the local OpenRGB checkout`.
  Revision supplied by the owner: `c1274327beaa8781a1e620725ebbab9563a770a4`
  (2026-11-28). No Git command was run in that checkout after the owner's GO.
  GPL-2.0-or-later source. The relevant implementations are
  `Controllers/MSIMotherboardController/MSIMotherboard761Controller/` and the
  sibling `Controllers/MSIMysticLightController/MSIMysticLight290Controller/`.
  The detector and common definitions were also read. B is a locally adapted
  tree, not an assertion about pristine upstream at that revision.
  The sibling `MSIMotherboard185Controller.cpp` was read in full for the
  excluded old-protocol entries: its common-PID branch derives a virtual PID
  from the serial string, and its reports are 0x52/0x53, not this module's
  0x50/0x51 contract (185 controller:385-397; common header:200-244).
- Full SHA-256 of B `MSIMotherboard761Controller.cpp`:
  `cab6076ef70bcb567d84144c01c050dfc5134bafdfe3164759378b49f2ad9115`.
  Detector: `3b69222a9feab72fa7e6b397d25db45d4e11066ffea5dd2007bb9c079d763ed0`.
  Common header: `c5eeacd3fa4f4160a298b815e537c72c1639a6f99a9b8075dd20d4097d4e00b7`.
- Repository reading: `HARDWARE_SUPPORT_STRATEGY.md`,
  `../archive/OPENRGB_HARDWARE_PORT_PLAN.md`, `HARDWARE_MODULES.md`,
  `MB_800_HID_PROTOCOL.md`, the prior B850 profile, `MsiModule.cpp`,
  `HardwareDiscovery.cpp`, `DeviceProfile.cpp`, and this inventory's README.
  The old plan's estimate and unpatched probe description differ from the
  current sources; this inventory uses the current files.

The CSV records 76 exact model strings from A's 0x50/0x51 library, all with
profiles: 40 exact string matches in B, one explicit alternate spelling of the
same Carbon model, and 35 A-only models. It also lists four named old-protocol
models and three PID-only entries without profiles. The two ITX models now
retain their one shared ARGB header and EZ connector at the qualified 120 limit.
The Carbon model's two explicit identity spellings are separate selectors;
counts below count model strings, not necessarily different physical products.

The B-only `PRO X870E-S EVO WIFI (MS-7E86)` and
`PRO B850-S EVO WIFI (MS-7E97)` are outside the requested A inventory and were
not added. Board-code sharing does not establish an alias.

## Cross-source protocol comparison

Paths below are relative to the source root. `A` denotes the file above;
`B761` denotes `Controllers/MSIMotherboardController/MSIMotherboard761Controller/MSIMotherboard761Controller.cpp`.
These common comparisons apply to each exact overlapping model in the CSV;
model-specific differences and omissions are recorded in its row.

| Topic | A | B | Profile decision / existing Lighting Studio behavior |
| --- | --- | --- | --- |
| Detection and interface | VID 0x0DB0, exported PIDs 0x0076/0x0ABE/0xE777; interface 0 or 2; 761 library keyed by exact motherboard model; runtime 0x51 length probe (A:1-9, 174-210, 243-250, 1352-1364, 1839-1882) | Common VID 0x0DB0 and PID 0x0076 registrations for usage-page/usage 0x0001/0 and 0xFF00/1; DMI model prefixed with MSI; first 0x52 length selection, then 0x50/0x51 fallback (detector:32-33, 99-175, 304-305; common header:275) | Only A's explicitly named 761-library models are candidates; other PIDs and old branches are excluded. Exact model and existing manufacturer selector required. No runtime probe or interface preference added. |
| Initialization | 0x50 read, topology construction, transient 290-byte 0x50 configuration, EZLED query (A:94-124, 214-235, 1297-1332) | Constructor reads HID strings/settings then writes 290-byte configuration; local detector's 290 path is disabled (B761:244-377; detector:75-92) | No initialization copied; existing module creates without I/O and arms a direct header only on an explicit frame. |
| Packets and checksums | 18 records in 290-byte 0x50; 727-byte RGB 0x51 to 0x400+n, 0x800, combined onboard area 0x600; no extra checksum field (A:1214-1290, 1449-1491) | Same 18-record setup map and report family; 727-byte struct; same ARGB/EZ addresses; JPIPE1 sent through 0x600 (B761:160-239, 340-367, 452-512; common header:247-257) | Existing protocol retained. No combined onboard/per-LED JPIPE path enabled. Only qualified header classes are reused; unqualified JPIPE/logo zones remain omitted. |
| Read-back | Probe still sends 761; reads 0x50 config and 0x51 after frames (A:207, 1297-1325, 1473-1489) | Locally corrected 727-byte detection send; settings read requests 500 bytes (detector:155-158; B761:442-451) | Neither probe nor read-back ported. Actual attached LED counts remain unknown. |
| Topology/order | Per-model ARGB header count, optional EZ, explicit onboard zone keys; RGB byte order (A:254-1198, 1214-1233, 1374-1388, 1405-1429) | Most models share JAF plus three JARGBs; JPIPE1 added on two; one JRGB declared in metadata but absent from exposed zone sets; RGB byte order (B761:38-157, 160-180, 567-585) | Presence/zone/area contradictions are omitted. Capacity differences use the smaller qualified value, 120. No channels inferred from board-code sharing. JRGB1 metadata agrees on one header; its zone and one-color representation come from A. Lack of a B UI implementation remains an uncertainty, not a hardware absence claim. |
| Limits | Header capacity 120, host-wide limit 480 (A:35, 1374-1388) | Header capacity 240 (B761:765-776) | Keep ARGB/EZ at maxLeds 120 for all models: the smaller reference limit and existing qualified driver limit. No fixedLeds is added. Both source values remain in the CSV; capacity is not attached topology. |
| Native modes | Host Canvas/Forced output; sets Advanced before streaming; newer dictionary lists Off through GodLike (A:23-27, 1201-1212, 1256-1290) | 761 UI only Direct; SetMode does nothing (B761:402-413; RGBController_MSIMotherboard761.cpp:312-318) | Copy the existing profile's nativeModes and fixedLeds only for matching ARGB, EZ, RGB and 11-LED zone-4 IOShield classes. JRGB2 shares the single-color RGB class. No native-mode list is inferred for another JPIPE/logo class. |
| Timing | No explicit 761 per-frame delay; read after sends (A:1449-1491); older branches have separate delays | Local 5 ms idle per sent feature report; dirty configuration/frame handling (B761:30-36, 462-512, 730-750) | No timing changes. Driver and host remain as before; neither reference's timing is a hardware qualification for another board. |
| Persistence | 0x50 trailing store byte 0 (A:1259-1280) | Setup trailing 0; Update ignores save (B761:205-215, 452-458) | Existing volatile 0x50/0x51 only, no persistent-write feature added. |
| Shutdown | Sends shutdown color, or black on suspend (A:142-160) | RGB wrapper calls inherited Shutdown then deletes controller; destructor closes handle (RGBController_MSIMotherboard761.cpp:85-93; B761:382-400) | No change to existing host lifecycle. Physical shutdown/reconnect effects on added models unknown. |
| Firmware/workarounds | Warns for BIOS older than April 1, 2025 on library models; EZLED read; old 185 branches disable Gen2 (A:190-203, 214-235, 1665-1673) | Local probe-length correction, 5 ms report idle and dirty-zone workaround; firmware read stub (B761:608-611) | None copied into profiles. No firmware requirement guessed. |

B's legacy 290 controller is a disabled, board-specific 0x50-only path, not
another 0x50/0x51 catalog. Its old shifted-record comments disagree with the
repository's corrected protocol document. Its static one-color zones, 50 ms
throttle and lack of JRGB exposure must not be used to manufacture new per-LED
facts (`MSIMysticLight290Controller.cpp:15-32, 63-104, 221-258`;
`RGBController_MSIMysticLight290.cpp:15-44`; detector:75-92).

## Omissions and uncertainties

- Presence, zone and area contradictions remain omitted. A capacity ceiling of
  120 versus 240 is not such a contradiction: profiles use maxLeds 120 and keep
  both source values in the CSV. ARGB/EZ fixedLeds remains unspecified.
- The owner profile is an explicit exception to conflicting reference values.
  Its six original channels, labels, modes, limits and addresses are unchanged.
  SHA-256 of the entire file (LF line ends), pinned in `tests/modules/test_modules.cpp`:
  `6303616d2f6b2db3626633104ee6887faf4bc89eb2ccc3854d25ba07741ac9db`.
- Other IOShield 11/10 disagreements remain omitted. An added IOShield must
  have exactly 11 LEDs at zone 4 and reuse `msi.ioshield`, without fixedLeds or
  a speculative per-LED area. Other integrated components do not reuse it.
- No native-mode/fixedLeds contract is inferred for JPIPE logos, Carbon M.2 or
  the Z790 Placeholder. Although their zone indices are stated, their header
  class is not the owner's qualified IOShield or RGB header class. They remain
  omitted. JRGB2 is the same one-color RGB class as JRGB1 (one LED, fixedLeds 1).
- B's common ITX topology advertises three ARGBs and one JRGB; A explicitly
  lists only one ARGB and EZ with no JRGB. Only the shared channels are added.
- JRGB1 is backed by A's explicit one-color entry and B's one-JRGB metadata
  where applicable. B does not expose it in the 761 UI; its runtime behavior
  cannot be determined from the metadata. No B runtime qualification is claimed.
- Actual descriptors, interfaces, firmware, physical LED counts, shutdown and
  native-mode behavior for added boards were not measured. Catalog membership
  identifies a conditional protocol path, not physical qualification. Unknown
  boardModel spellings intentionally do not match. No runtime probes are added.
- The four named 0x52/0x53 models are excluded; three PID-only entries lack exact
  identity strings. Their source comments do not justify inventing a boardModel.

## Counts

| Chipset in model string | 0x50/0x51 profiles | Named other-protocol exclusions |
| --- | ---: | ---: |
| B840 | 7 | 0 |
| B850 | 29 (28 new, owner unchanged) | 0 |
| B860 | 5 | 0 |
| Z790 | 1 | 2 |
| X870 | 4 | 0 |
| X870E | 14 | 0 |
| Z890 | 16 | 0 |
| B650 | 0 | 1 |
| X670E | 0 | 1 |
| Total | 76 | 4 |

Three additional PID-only entries are excluded, not counted as identified boards.

| Board class / retained channel set | Profiles | Channels per profile |
| --- | ---: | ---: |
| 3 ARGB + EZ + JRGB1 | 60 | 5 |
| 2 ARGB + EZ + JRGB1 | 7 | 4 |
| 3 ARGB + EZ + IOShield + JRGB1 | 3 (includes owner) | 6 |
| 1 ARGB + EZ | 4 | 2 |
| 3 ARGB + EZ + JRGB1 + JRGB2 | 1 | 6 |
| 3 ARGB + JRGB1, without EZ | 1 | 4 |

Total: 364 retained channels. The following counts are omitted A channels,
counting each explicit model string separately; reasons use disjoint primary
categories, although some channels also lack a qualified native-mode contract.

| Primary omission reason | Channels | Entries affected |
| --- | ---: | --- |
| B presence/topology contradicts A | 7 | Both X870E CARBON spellings: IOShield and JPIPE3; ACE MAX: IOShield and JPIPE3; Z890 UNIFY-X: IOShield |
| IOShield 11 versus 10 LEDs | 1 | X870E EDGE TI |
| A-only IOShield has 10, module requires exactly 11 | 1 | X870E CARBON MAX |
| No qualified header class/native-mode contract | 10 | Both X870E GODLIKE variants: four logo zones each; X870E CARBON MAX and Z890 CARBON: JPIPE3 each |
| Placeholder identity/contract unknown | 1 | Z790 GODLIKE JPIPE1 |

Eight additional B-only header declarations are not imported: JARGB2/JARGB3
and JRGB1 on each of the two ITX entries, plus JARGB3 on PRO B840-P WIFI and
PRO B860-P WIFI. They are absent from A's respective layouts.

## Delivery and regression checks

The original CMake glob remains `profiles/*-*.json`, with its existing
non-recursive scope and `CONFIGURE_DEPENDS`. Previously
`if(profile MATCHES "msi-mpg")` skipped every matching MPG filename, while only
`msi-mpg-b850-edge-ti-wifi.json` was generated separately. The one-line condition
now skips only that exact absolute owner-profile path. Its separate generation
rule is unchanged. The change cannot broaden the glob, add a nested/nonmatching
file or drop another glob match; it admits the intended additional MPG profiles
and leaves other paths as before. The module test compares the exact deployed
MSI filename set and content against source, catching missing or stale files.
CMake file(GENERATE) writes native line endings; only this deployment comparison
normalizes CRLF/LF. The owner-source SHA-256 comparison remains byte-exact.

The package script already reads source JSON recursively; the installer already
replaces/copies the entire profile tree; the app already loads profiles dynamically.
The offline controller selector iterates loaded profiles with direct attachable
headers (`LightingWindow.cpp:557-563`). All 76 profiles now have such a header.
No package, installer or UI source edit is necessary.

`tests/editor/test_editor.cpp`, `tests/output/test_auxiliary.cpp` and
`tests/output/test_output_ui.cpp` are byte-identical to `7d45222`. There is no
synthetic MSI fixture. Existing tests again use the unchanged owner profile.
`tests/CMakeLists.txt` adds only source/deployment directory definitions for the
new profile-catalog test. The owner regression pins the entire original file's
SHA-256 and explicitly asserts all six channel IDs, zones, areas, limits, fixed
counts and modes. The inventory test prevents extra/missing profiles, checks
exact model selectors and qualified header-class fixed counts/native-mode lists.
It also rejects any channel simultaneously listed as retained and omitted.
The release test packages all MSI profiles and compares exact bytes.

The deliberately invalid B840 area already demonstrated a failing module test;
restoring its bytes made that test pass. Build and CTest times are reported in
the task's final message, not stored as a repository log.

`service_installer_plan`: **not run in sandbox** for completion purposes; the
prior attempt reached its HKCU fixture and was denied access. That attempt is
not a passing installer gate. The owner will run it outside the sandbox.
No workaround, skip-as-pass or elevation was used. No new hardware is qualified
by the automated tests. No scan, device open, installed-app change, network
request, commit or publication is part of this change.
