# Motherboard source inventory

> Status: written by Codex (2026-12-01), merged 2026-12-04 without maintainer review. Verify every claim against its source before building on it.

Snapshot: 2026-12-01. Documents only. Existing implementations are not hardware-tested, except MS-7E62
(owner-confirmed). This inventory does not qualify hardware.

## Sources and interpretation

OpenRGB: owner-specified revision `c1274327` (2026-11-28), local source bytes;
no Git command was run in that checkout. SignalRGB 2.5.86: `Plugins/` local
source bytes, read as text only. No plugin was imported or executed. Source
hashes and extraction counts are in `motherboards-source-audit.json`.
The revision is supplied provenance, not an independently verified Git identity.
The older inventory README and port plan describe different snapshots and their
counts must not be added to this inventory.

`motherboards-all.csv` distinguishes controller registrations, exact table
strings, partial DMI selectors and chip-reported model names. A registration
is not a physical board count. Unknown manufacturer/model identity cannot
authorize a profile. USB IDs, marketing names and chip strings alone do not
establish SMBIOS equality. Generic layouts are retained as explicitly marked
non-board records so their source accounting remains visible.

Unknown means not established by this analysis. It never means zero, absent,
volatile or safe. `other: none` means no matched entry in the other inventory
source; it is not proof of no support through a dynamic or generic controller.
Capacity is distinct from physically attached LED count. No profiles are written.

## Safety and selection policy

The owner's 2026-11-30 decision includes every motherboard in either source.
It does not waive exact board identity, conflict resolution or transport safety.
For conflicting capacities, select the smaller capacity only after matching the
same channel. Presence, zone, address, color order and report-layout disagreements
disable the affected channel. Unknown comparison also leaves the channel disabled.
No reference initialization, discovery write, save, calibration or flash command
is approved by this document. No hardware was opened or written.

The local API already exposes feature/input reads (`src/hid/IHidDevice.h`).
`src/modules/IDriverModule.h` prohibits reports during driver creation;
`src/discovery/HardwareDiscovery.cpp` reads OS board identity and matches HID
descriptors. A query that writes a register selector is a hardware write even
when its purpose is a read. Such queries cannot be silently moved into discovery.

New work must suppress unchanged frames, return false on failed transfers and
discard uncertain cached state. Use `IDriver::framePending()` for postponed
frames instead of waiting in the frame path. Linux transport qualification is
separate from the existence of Linux-compilable protocol code. No build or test
was run for this analysis.

## Existing implementation coverage

These are static source findings; the tests below were read, not run.

| Module | Current boundary | Remaining gap |
| --- | --- | --- |
| `msi.gen1` | `modules/msi-gen1/MsiModule.cpp`: only `0DB0:0076`, explicit board model, 18 setup records, at most 120 samples/channel; direct areas `0400..0402`, `0800`; IOShield whole-zone average at setup index 4 | Not the 112/162/185 protocols. More profiles still require exact SMBIOS identity and reconciled channel facts. Native/ARGB writes are not deduplicated inside this driver; failed-write invalidation is narrower than the new task contract. |
| `asrock.polychrome-usb` | `modules/asrock-polychrome/AsrockPolychromeModule.cpp`: `26CE:01A2`, zones 0..7, native modes only, unchanged native state suppressed, input ACK drained | Direct output returns false. Automatic persistence conflicts with the owner's prohibition. Failed native writes leave the previous cached state. Existing generic profile lacks board selectors. |
| `hp.omen30l` | `modules/hp-omen/HpOmenModule.cpp`: `103C:84FD`, zones 1..7, one shared color each, powered-on bank only | No frame deduplication in module; generic profile lacks board selectors; exact board identity Unknown. |
| `lenovo.motherboard` | `modules/lenovo-motherboard/LenovoMotherboardModule.cpp`: `17EF:C955`, CpuFan `12`, RearFan `11`, native modes only | No direct output or module deduplication; generic profile lacks board selectors; exact board identity Unknown. |
| `lighting.auxiliary` | Two fixed eight-LED RAM endpoints (`71`, `73`) and one GPU endpoint only | Not a motherboard SMBus broker. `AuxiliaryModule.cpp` explicitly rejects other identities. |
| `lighting.peripherals` | Selected keyboard/mouse protocols only | No motherboard support. |

`tests/modules/test_modules.cpp`, `test_asrock_polychrome.cpp`,
`test_hp_omen.cpp` and `test_lenovo_motherboard.cpp` contain fake-transport
checks. They cannot establish physical output, flash behavior or Linux runtime
support. Existing generic profiles and all other profiles were left unchanged.
The newer task contract is stricter than those existing generic profiles.

### Current source versus historical documents

`Controllers/MSIMotherboardController/MSIMotherboardControllerDetect.cpp:74`
performs a `0x50` feature GET before the `0x52` length query. The 290-byte
branch is explicitly disabled with `false &&` at line 85. The fallback at line
160 sends `sizeof(FeaturePacket_PerLED_761)`, rather than the older plan's
hardcoded 761-byte send. It is still a discovery WRITE and remains prohibited.
The plan's statement that this current checkout sends a hardcoded 761-byte
fallback is therefore outdated. Do not repair our protocol from that description.

The local 761 implementation also states SignalRGB derivation in its header and
contains an initialization table identified as copied from that source
(`MSIMotherboard761Controller.cpp:5`, `:200`). Its GPL header does not by itself
resolve that provenance concern: independent facts-only reconstruction is the
safe work boundary. No reference protocol logic is copied in this inventory.

## SMBus and SuperIO write surface

Addresses below are 7-bit I2C device addresses unless explicitly called I/O
ports. Registers and offsets are hexadecimal. Listed writes describe source
behavior, not approved commands. Selection/probe writes are included separately
from color writes. USB report offsets must not be interpreted as SMBus registers.

| Family | Device address / I/O port | Written register surface and evidence |
| --- | --- | --- |
| ASRock ASR RGB (firmware major 1) | `6A` | LED select `31`; mode `30`; mode-indexed color/speed block commands `11..15`, `17`, `18` (Off `10` emits no color/speed block) (the exact command depends on active mode). `Controllers/ASRockSMBusController/ASRockASRRGBSMBusController/ASRockASRRGBSMBusController.cpp:75`, `:87`, `:96`, `:104`, `:122`; corresponding header `:26`. |
| ASRock Polychrome V1 (firmware major 2) | `6A` | Zone `31`, mode `30`, set-all `32`, zone size `33`, ARGB order `35`; mode-indexed blocks `11..15`, `17..20` (Off `10` emits no color/speed block). `Controllers/ASRockSMBusController/ASRockPolychromeV1SMBusController/ASRockPolychromeV1SMBusController.cpp:141`, `:185`, `:205`, `:235`, `:255`, `:264`, `:273`, `:296`, `:302`, `:308`; header `:27`. Config writes in construction must not be ported to construction/discovery. |
| ASRock Polychrome V2 (firmware major 3) | `6A` | LED select `31`, RGB `34`, mode `30`, count `32`, mode-indexed speed commands `12..15`, `17..1E` (Off `10` and Static `11` do not issue speed writes). `Controllers/ASRockSMBusController/ASRockPolychromeV2SMBusController/ASRockPolychromeV2SMBusController.cpp:113`, `:119`, `:132`, `:138`, `:154`. Register `35` is defined but a definition alone does not establish a write. |
| ENE / ASUS Aura | OpenRGB motherboard candidates `40`, `4E`, `4F`; SignalRGB candidates `39`, `40`, `4E`, `4F` | Register selection uses SMBus command `00` (word), then data command `01` or block command `03`; reads use `81`. Internal writes: direct flag `8020`, mode `8021`, speed `8022`, direction `8023`, apply `80A0`; color buffers at `8000` / `8010` or `8100` / `8160`, exact span from read-back LED count and firmware. Save writes `AA` to `80A0` and is prohibited. `Controllers/ENESMBusController/ENESMBusController.h:27`; `ENESMBusInterface/ENESMBusInterface_i2c_smbus.cpp:42`; SignalRGB 2.5.86: `Plugins/Asus/Motherboard Controllers/AsusSMBusMotherboardController.js:82`. |
| ENE shared RAM detector (boundary, not additional motherboard rows) | `70..77`, `4F`, `66..67`, `39..3D`; remapping starts at `77` | Slot `80F8` and new I2C address `80F9` are written during RAM remapping. Never include these in motherboard discovery. `Controllers/ENESMBusController/ENESMBusControllerDetect.cpp:39`, `:149`; `ENESMBusController.h:48`. |
| EVGA ACX30 | `28` | Unlock/lock `0E` (`E5`, `E9`, `E0`); RGB `09..0B`; mode `0C`; mode side effects `21`, `22`; speed `19`. `Controllers/EVGASMBusController/EVGAACX30SMBusController.cpp:73` onward and header `:24`. Detector also issues quick-write before reading `01`. Normal updates automatically save: `RGBController_EVGAACX30SMBus.cpp:22`. |
| Gigabyte Fusion legacy | `28` | Bank `F0` selects 0/1; bank 0 enable `02=09`, mode `03`, `13`, timers `06..09`, `16..19`; bank 1 RGB `00..02`, `08..0A`, side effects `03=01`, `0B=01`. `Controllers/GigabyteRGBFusionController/GigabyteRGBFusionController.cpp:31`, `:140` onward; header `:22`. Constructor writes enable. Detector quick-write then reads `F2=C4`. |
| Gigabyte Fusion2 SMBus | `68` | Ten 16-byte slots written in pairs using 32-byte blocks to SMBus command registers `20`, `22`, `24`, `26`, `28`; apply word `01FF` at `17`. These are block command selectors, not a contiguous byte-addressed `20..BF` memory claim. `Controllers/GigabyteRGBFusion2SMBusController/GigabyteRGBFusion2SMBusController.cpp:63`, `:74`, `:85`; header `:43`. Block writes overwrite the paired slot's cached state; source explicitly says read-back is unavailable. Detector quick-writes `68`. |
| MSI RGB SuperIO | Index ports `2E`, `4E`, data at index+1; not I2C | Enter configuration, select LDN at `07`; LDN `09` modifies `2C`; RGB LDN `12`: enable `E0`, config `E4`, `FF`, `FD`, colors `F0..FB`. `Controllers/MSIRGBController/MSIRGBController.cpp:27`, `:34`, `:39`, `:48`, `:54`, `:66`, `:70`, `:104`; header `:20`; detector `:86`. Reads of ID `20..21` require entering configuration mode. |
| Gigabyte SuperIO | Index ports `2E`, `4E`, data at index+1; not I2C | `superio_enter` followed by indexed reads at `87`, `01`, `55`, `55` (index selection itself writes); select `07=00`, exit `02=01`; mode writes `B0..B2`, `C0..C2`; RGB `B3..B5`, `C3..C5`. `Controllers/GigabyteSuperIORGBController/GigabyteSuperIORGBController.cpp:17`, `:60`, `:69`, `:82`, `:109`; header `:19`; detector `:35`. No I2C address applies. |

### Bus sharing and source-stated damage

The motherboard detector files do not provide a per-board electrical bus map.
Sharing an address range is not evidence that two chips are on the same
physical bus, and a chipset filter is not isolation from other bus clients.

| Family | SPD on same physical bus | VRM | Sensors | Clock generator | Source-stated damage / consequence |
| --- | --- | --- | --- | --- | --- |
| ASRock ASR / V1 / V2 | Unknown | Unknown | Unknown | Unknown | Unknown physical damage mechanism in these files; quick-write and configuration writes are present. |
| ENE / ASUS Aura motherboard | Unknown per board; common ENE implementation also accesses RAM controllers | Unknown | Unknown | Unknown | SignalRGB 2.5.86: `Plugins/Asus/Motherboard Controllers/AsusSMBusMotherboardController.js:1` warns that SMBus modifications can destroy devices; `:82` records removal of `66` because writes caused a black screen with VGA. Specific damaged component and permanence: Unknown. |
| EVGA ACX30 | Unknown | Unknown | Unknown | Unknown | Automatic save on each update is explicitly documented (`RGBController_EVGAACX30SMBus.cpp:22`); flash technology/endurance and wrong-address damage: Unknown. |
| Gigabyte legacy | Unknown | Unknown | Unknown | Unknown | Specific damage from a wrong write: Unknown in the family sources. Constructor enables control and changes bank state. |
| Gigabyte Fusion2 SMBus | Unknown | Unknown | Unknown | Unknown | Source warns not to enable on a USB board (`GigabyteRGBFusion2SMBusControllerDetect.cpp:28`); paired-slot overwrites are explicitly documented (`GigabyteRGBFusion2SMBusController.cpp:63`). Physical damage: Unknown. |
| MSI RGB SuperIO | Not an I2C transport; underlying platform sharing Unknown | Unknown | Unknown | Unknown | Initialization step at `2C` is explicitly described as poorly documented (`MSIRGBController.cpp:23`). Specific wrong-write damage: Unknown. |
| Gigabyte SuperIO | Not an I2C transport; underlying platform sharing Unknown | Unknown | Unknown | Unknown | Specific wrong-write damage: Unknown in these family sources. |

Inference, not a source-proven board failure: a wrong address, logical device or
bank can target a different function; this is why broker allowlists, exclusive
transactions and per-board qualification are required. No claim is made that
these exact lighting writes damage SPD, VRMs, sensors or clock generators.

## Completeness accounting

The count unit is a source entry, not a physical board. OpenRGB has **18
motherboard-relevant registered detector callbacks**, **156 registration macro
occurrences** (including conditional occurrences), **667 literal table entries**,
and one additional disabled controller branch with no independent registration.
The selection includes the shared NZXT motherboard registrations even though
that RGBController calls itself LEDSTRIP. Synthetic DebugController is excluded.
SignalRGB has **15 motherboard plugin files**: **14 HID plugins** with **134
USB endpoint declarations**, plus **one SMBus Scan detector**. Their literal
named/model entries total **159**, including one exported marketing model name.
There are no statically enumerated SMBIOS board names behind the generic SMBus
scan. Those detectors are represented by Unknown-model rows, not omitted.

The 18 OpenRGB source-family work packages include one without a live detector
(MSIMysticLight290); the registered callbacks are counted independently. ASUS
contributes two motherboard callbacks in its shared family. A file count,
callback count, registration count and model-table count must not be conflated.

| Accounting step | Rows |
| --- | ---: |
| OpenRGB registration occurrences | 156 |
| OpenRGB literal table entries | 667 |
| SignalRGB USB endpoints plus SMBus scan | 135 |
| SignalRGB named/model entries | 159 |
| Expand one ASRock SMBus detector to three firmware-selected lighting controllers | +2 |
| Preserve disabled MSI290 controller branch | +1 |
| Pair MSI761 names where detector explicitly prepends `MSI ` to the DMI model | -40 |
| Consolidate repeated Gigabyte model/device_num layout declarations, retaining every source reference | -16 |
| **Final CSV records** | **1064** |

`source records` records entry provenance; the two source citation columns may
also contain comparison candidates. Do not count those candidate citations as
additional source entries. There are 1120 provenance contributions in 1064
rows: 40 paired MSI contributions and 16 consolidated Gigabyte declarations
explain the difference. PID-only registration occurrences remain independent
source records because a shared endpoint does not prove a shared physical board.

### Per-source work package reconciliation

The last column counts final rows carrying the package's original provenance.
A paired MSI row contributes to both sources. These columns therefore do not
sum to the final CSV row count.

| Source | Package / plugin relative path | Registrations / scan | Named/table entries | Final rows carrying provenance |
| --- | --- | ---: | ---: | ---: |
| OpenRGB | `ASRockPolychromeUSBController` | 2 | 0 | 2 |
| OpenRGB | `ASRockSMBusController` | 1 | 0 | 3 |
| OpenRGB | `AsusAuraUSBController` | 9 | 0 | 9 |
| OpenRGB | `ENESMBusController` | 1 | 0 | 1 |
| OpenRGB | `EVGASMBusController` | 1 | 0 | 1 |
| OpenRGB | `FrameworkDesktopController` | 1 | 0 | 1 |
| OpenRGB | `GigabyteRGBFusion2SMBusController` | 1 | 21 | 22 |
| OpenRGB | `GigabyteRGBFusion2USBController` | 5 | 552 | 541 |
| OpenRGB | `GigabyteRGBFusionController` | 1 | 0 | 1 |
| OpenRGB | `GigabyteSuperIORGBController` | 1 | 2 | 3 |
| OpenRGB | `HPOmen30LController` | 1 | 0 | 1 |
| OpenRGB | `JGINYUEInternalUSBController` | 1 | 0 | 1 |
| OpenRGB | `JGINYUEInternalUSBV2Controller` | 2 | 0 | 2 |
| OpenRGB | `LenovoMotherboardController` | 1 | 0 | 1 |
| OpenRGB | `MSIMotherboardController` | 124 | 42 | 167 |
| OpenRGB | `MSIMysticLightController` | 0 | 0 | 0 |
| OpenRGB | `MSIRGBController` | 1 | 50 | 51 |
| OpenRGB | `NZXTHue2Controller` | 3 | 0 | 3 |
| SignalRGB | `AsRock/Asrock_Motherboard_Controller.js` | 1 | 5 | 6 |
| SignalRGB | `Asus/ARGB Controllers/Asus_Motherboard_ARGB_Controller.js` | 4 | 0 | 4 |
| SignalRGB | `Asus/ASUS_Multidevice_Controller.js` | 0 | 0 | 0 |
| SignalRGB | `Asus/Motherboard Controllers/AsusSMBusMotherboardController.js` | 1 | 0 | 1 |
| SignalRGB | `Asus/Motherboard Controllers/Asus_Motherboard_Controller.js` | 3 | 16 | 19 |
| SignalRGB | `Asus/Motherboard Controllers/Asus_Motherboard_Controller_X870E.js` | 2 | 10 | 12 |
| SignalRGB | `GigaByte/Gigabyte_Motherboard_Controller.js` | 2 | 16 | 18 |
| SignalRGB | `GigaByte/Gigabyte_Motherboard_Controller_0x5711.js` | 1 | 2 | 3 |
| SignalRGB | `Msi/162 Byte Motherboard Controller/MSI_Motherboard_Controller_0x1720.js` | 1 | 0 | 1 |
| SignalRGB | `Msi/162 Byte Motherboard Controller/MSI_Motherboard_Controller_0x7B17.js` | 1 | 0 | 1 |
| SignalRGB | `Msi/162 Byte Motherboard Controller/MSI_Motherboard_Controller_0x7B18.js` | 1 | 0 | 1 |
| SignalRGB | `Msi/162 Byte Motherboard Controller/MSI_Motherboard_Controller_0x7B85.js` | 1 | 1 | 2 |
| SignalRGB | `Msi/162 Byte Motherboard Controller/MSI_Motherboard_Controller_0xB926.js` | 1 | 0 | 1 |
| SignalRGB | `Msi/185 Byte Motherboard Controller/MSI_185Byte_Controller.js` | 104 | 20 | 124 |
| SignalRGB | `Msi/185 Byte Motherboard Controller/MSI_185Byte_Controller_0x0DB0.js` | 3 | 80 | 83 |
| SignalRGB | `Nzxt/NZXT_Motherboard.js` | 9 | 9 | 18 |

The excluded ASUS multidevice file contributes zero: its two USB registrations
control laptop keyboards, not desktop motherboard lighting. Its laptop model
library is not a motherboard inventory. The parser seed had included it; the
final CSV excludes it. The disabled MSI290 branch is carried at the shared MSI
detector location, so that package contributes one more row than its registrations
plus table entries. Its own implementation folder has zero independent detector
registrations. Three Gigabyte layout objects are declared but absent from the
active pointer list; they remain explicitly blocked source-declaration records:
`b560m_ds3h_v2_device` (`GigabyteFusion2USB_Devices.cpp:2410`),
`x570s_ud_device` (`:4006`), `b860m_eagle_5711_device` (`:6268`).

The 552 Gigabyte USB table objects include six generic/non-board layouts. They
are not six extra motherboards. Six MSI custom udev rules are permissions rules,
not extra detector registrations or board-model records. Conditional JGINYUE V2
Windows/Linux registration occurrences remain two records for one callback.
MSI's disabled registration guard is retained and documented; it is not counted
as live, hardware-tested support.


## Counts by vendor

"Named" below excludes Unknown-model registrations and explicit generic layouts.
It includes partial DMI selectors and source layout variants; it is not a count
of verified retail boards. The CSV's entry kind and identity evidence distinguish
those cases.

| Vendor | CSV rows | Named/source-selector rows | Unknown-model registrations/branches | Generic/non-board layouts |
| --- | ---: | ---: | ---: | ---: |
| ASRock | 11 | 5 | 6 | 0 |
| ASUS | 46 | 26 | 20 | 0 |
| EVGA | 1 | 0 | 1 | 0 |
| Framework | 1 | 0 | 1 | 0 |
| Gigabyte | 588 | 571 | 11 | 6 |
| HP | 1 | 0 | 1 | 0 |
| JGINYUE | 3 | 0 | 3 | 0 |
| Lenovo | 1 | 0 | 1 | 0 |
| MSI | 391 | 153 | 238 | 0 |
| NZXT | 21 | 9 | 12 | 0 |

## Counts by controller family

Gigabyte `device_num` is the source's controller number, **not an MCU type**.
Different layout IDs for the same model/controller are retained in the same CSV
record. Chip model strings are not automatically SMBIOS strings.

| Family | CSV rows | Named/source-selector rows |
| --- | ---: | ---: |
| `ASRockASRRGBSMBusController` | 1 | 0 |
| `ASRockPolychromeUSBController` | 8 | 5 |
| `ASRockPolychromeV1SMBusController` | 1 | 0 |
| `ASRockPolychromeV2SMBusController` | 1 | 0 |
| `AsusAuraAddressableController` | 8 | 0 |
| `AsusAuraUSBController` | 36 | 26 |
| `ENESMBusController` | 2 | 0 |
| `EVGASMBusController` | 1 | 0 |
| `FrameworkDesktopController` | 1 | 0 |
| `GigabyteRGBFusion2SMBusController` | 22 | 21 |
| `GigabyteRGBFusion2USBController` | 26 | 18 |
| `GigabyteRGBFusion2USBController device_num=0` | 520 | 517 |
| `GigabyteRGBFusion2USBController device_num=1` | 16 | 13 |
| `GigabyteRGBFusionController` | 1 | 0 |
| `GigabyteSuperIORGBController` | 3 | 2 |
| `HPOmen30LController` | 1 | 0 |
| `JGINYUEInternalUSBController` | 1 | 0 |
| `JGINYUEInternalUSBV2Controller` | 2 | 0 |
| `LenovoMotherboardController` | 1 | 0 |
| `MSI MysticLight` | 8 | 8 |
| `MSI MysticLight185V2` | 2 | 2 |
| `MSI MysticLight185V3` | 14 | 14 |
| `MSIMotherboard162Controller` | 1 | 1 |
| `MSIMotherboard761Controller` | 78 | 78 |
| `MSIMotherboardController` | 236 | 0 |
| `MSIMysticLight290Controller` | 1 | 0 |
| `MSIRGBController` | 51 | 50 |
| `NZXTHue2Controller` | 21 | 9 |

## Additional concrete comparison findings

- ASRock count/config framing: OpenRGB `Controllers/ASRockPolychromeUSBController/ASRockPolychromeUSBController.cpp:511` reads counts at byte 4 and `:553` reads the header comparison byte at 4. SignalRGB 2.5.86: `Plugins/AsRock/Asrock_Motherboard_Controller.js:401` reads counts at byte 5 and `:410` the comparison byte at 5. All dependent channels remain omitted. A host report-ID convention difference is an unverified explanation.
- NZXT `2005`: OpenRGB `Controllers/NZXTHue2Controller/NZXTHue2Devices.cpp:124` declares two RGB channel descriptors, while SignalRGB 2.5.86: `Plugins/Nzxt/NZXT_Motherboard.js:81` declares three NZXT headers. `200B` and `201B` also differ in how the sources represent RGB/NZXT/ARGB header kinds. Omit channels without established correspondence; this is a presence/kind issue, not permission to reduce a channel count and enable an arbitrary subset.
- MSI paired board records retain both counts and supported-zone declarations. OpenRGB's table can report a JRGB header while leaving it out of supported_zones; the SignalRGB model table exposes it. That is unresolved presence evidence, so JRGB stays omitted. For the paired B850 Edge TI record, OpenRGB pipe1=10 and SignalRGB JPIPE1=11 give a conservative capacity of 10; this does not qualify its per-LED report/address.
- An unsupported-save annotation means no supported save operation in that source. It does not prove that the firmware never persists ordinary updates. HP and Lenovo persistence therefore remain Unknown in this inventory.

## Work order by source coverage and effort

Effort below is a dependency classification, not a measured engineering estimate.
A numerical boards/hour ratio would be invented. No new board is ready for an
exact-match profile until its full SMBIOS manufacturer/model and controller
identity are established. The adoption decision itself is already made.

| Order | Work package | Source coverage opportunity | Effort / reason for order | Gate before implementation |
| --- | --- | --- | --- | --- |
| 1 | MSI761 / existing `msi.gen1` subset | 42 OpenRGB names; 76 SignalRGB names; 40 explicit DMI-prefix pairs, yielding 78 source-name/controller records | Existing report family makes a constrained profile extension the smallest protocol effort; not all 78 records fit the existing module's PID/zone guards | Exact SMBIOS identity; only `0DB0:0076` accepted today; omit JRGB/JPIPE/EZ/ARGB channels whose presence, area or report interpretation disagrees |
| 2 | Gigabyte Fusion2 USB | 552 layout declarations, 536 consolidated model/device_num records; six generic layouts and three unlisted declarations are not deployable boards | Largest table reuse opportunity behind one new protocol work package; firmware/layout/controller reads and multiple chip generations increase effort | Exact SMBIOS mapping to chip strings, separate controller device_num, safe read-back, no persistent-on-exit or calibration writes, compare 18 SignalRGB board entries |
| 3 | ASUS Aura USB motherboard and addressable | Nine OpenRGB endpoint registrations; nine matching SignalRGB USB endpoint declarations; 26 board override entries across two mainboard plugins | Two related protocol surfaces with dynamic topology; no existing module | Request/response phase separated from discovery, firmware/channel read-back, omit mismatched overrides and disable commit/shutdown persistence |
| 4 | NZXT motherboard subset | Three OpenRGB motherboard registrations, nine SignalRGB PID/model entries | Shared Hue2 protocol and small explicit PID table; OpenRGB labels this LEDSTRIP, so category-only selection misses it | Actual per-board SMBIOS identity, channel list, RGB color order, per-PID protocol generation and persistence; no generic controller profile |
| 5 | Remaining MSI112/162/185 | 124 shared OpenRGB registration occurrences; five dedicated SignalRGB162 plugins plus shared 185-family libraries | Different packets, read-length/firmware selection and model overrides; existing `msi.gen1` cannot substitute for them | Bounded read-only family selection, exclude disabled/unqualified registrations, omit unsafe SET fallback and all save flags |
| 6 | HP / Lenovo existing native zones | One registration each; exact retail/SMBIOS board strings Unknown | Existing implementations reduce protocol work, but not identity collection or qualification | Replace generic matching only in a separately authorized implementation task; retain current profiles unchanged here; deduplication and cache invalidation need work |
| 7 | JGINYUE V1 / V2 | One V1 registration; two conditional V2 occurrences for one endpoint | Small registration count; V2 also requires paired USB CDC transport, not just another HID packet encoder | Exact board identity, response validation, deterministic HID/CDC pairing, Linux transport; never pick the first serial port |
| 8 | Gigabyte Fusion2 SMBus | 21 exact DMI whitelist strings; one board-specific layout, remaining topology generic/Unknown | Useful explicit model list but needs broker and paired-slot state ownership | Fixed board/bus/address qualification, no quick-write detection, preserve paired slots; omit generic channels |
| 9 | MSI / Gigabyte SuperIO | 50 partial MSI DMI selectors and two Gigabyte DMI substrings | New transport plus broader shared configuration surface; partial strings are not deployable exact models | Owner transport decision and chip/LDN/port allowlist; no configuration-mode entry at discovery |
| 10 | ENE, ASRock SMBus, EVGA, Gigabyte legacy, Framework EC | Generic detectors with no enumerable exact board list | No defensible finite board count; firmware discovery, new transports or persistence blockers dominate | Owner decisions below; unknown hardware never matched by a generic profile |

ASRock USB is **blocked**, outside the streaming work order: five SignalRGB board
names and two OpenRGB PIDs do not resolve automatic save-on-update or config
response framing. EVGA's normal update autosave is also a hard blocker under the
current no-flash rule. More source names do not override these restrictions.


## Owner decisions and evidence still needed

These are implementation gates, not permission requests for this documents-only
task. ?Adopt all motherboards? is recorded; no second adoption decision is needed.
The no-flash rule remains in force. A decision cannot turn an Unknown into a
verified value; source evidence or an independently authorized owner capture is
still required.

| Decision / missing evidence | Affected work | Concrete risk in one line |
| --- | --- | --- |
| Widen SMBus broker beyond the two qualified RAM endpoints; specify OS backends, chipset IDs, bus/port and per-board fixed addresses | ASRock `6A`, ASUS/ENE `40/4E/4F` (additional `39` omitted), EVGA/Gigabyte legacy `28`, Gigabyte Fusion2 `68` | A wrong bus/address can target a different chip; physical SPD/VRM/sensor/clock sharing and resulting damage are Unknown per board. |
| Define bus ownership and complete-transaction serialization across lighting, monitoring and existing RAM access | All SMBus families | Register selection, bank changes or paired-slot writes can interleave and change a different operation's target/state. |
| Define an explicit post-selection read-back phase; do not broaden passive discovery to run reference probes | ASUS USB, ASRock USB/SMBus, ENE, NZXT, JGINYUE, MSI family selection | A read request may include writes, quick-write probes, remapping or mode changes before the user selects an exact board. |
| Add SuperIO transport with exact chips, ports and logical devices; separately qualify Linux/Windows access | NCT6795/NCT6797 MSI; ITE8620/ITE8688 Gigabyte | Wrong LDN/bank/register touches an unqualified shared platform function; concrete damaged component is Unknown in these source files. |
| Determine an independently proven volatile path, or leave automatic-save families blocked | ASRock USB and EVGA ACX30; NZXT native 2024+ requires per-model review | Repeated updates can persist state; flash endurance and whether wear is incurred by each frame are Unknown. |
| Keep all optional save/persist/calibration/shutdown-persist operations excluded from future ports | Gigabyte Fusion2 USB, ASUS mainboard, MSI and ENE save-capable implementations | Ordinary lifecycle/UI paths can reach persistent writes even if the frame encoder itself has no flash command. |
| Obtain exact boardManufacturer + boardModel strings; never substitute vendor branding or PID comments | All Unknown identity rows; 50 MSI SuperIO codes; two Gigabyte substring selectors; chip-reported Gigabyte names; NZXT marketing names | A broad profile can activate on an unsupported board sharing the USB controller or partial name. |
| Reconcile ASRock response byte 4 versus byte 5 using a device-owner capture outside this task | `26CE:01A2`, extension `01A6` not assumed equivalent | Misparsed channel sizes/order can address the wrong zone; config and direct channels remain omitted. |
| Reconcile firmware/board overrides and direct/zone topology before enabling disputed channels | MSI761/JPIPE/JRGB/JAF, ASUS override tables, Gigabyte layout variants | Similar names can select incompatible presence, area, color order or packet layouts; all affected channels remain omitted. |
| Determine exact PID, firmware and family for shared MSI registrations with a safe GET response | MSI112/162/185/290, `0DB0:0076` shared controller | An incorrect family/report can brick the lighting controller according to both reference warnings. |
| Add a paired CDC backend and exact endpoint association | JGINYUE V2 | Selecting the first matching serial port can send lighting data to another physical device. |
| Decide whether/how to expose Linux-only EC transport within the profile identity contract | Framework Desktop | `/dev/cros_ec` also exists on laptops/Chromebooks; a product-name prefix does not establish exact board identity. |
| Resolve license provenance before reusing local OpenRGB761 initializer logic | Local OpenRGB MSI761 implementation | A GPL file header does not establish permission for an initializer the file itself attributes to unlicensed SignalRGB code. |

No capture, probe or hardware experiment was performed or approved here.
The conservative choice for every unresolved channel is omission. No generic
profile was created and no existing profile was changed.


## License and reproduction notes

The CSV records the license of the originating file, not just a project-level
license. In particular, OpenRGB
`Controllers/GigabyteRGBFusion2USBController/GigabyteFusion2USB_Devices.cpp`
and its `.h` declare **GPL-2.0-only**; do not relabel their facts-derived future
protocol/table port as GPL-2.0-or-later. Other cited OpenRGB files generally
carry GPL-2.0-or-later; inspect the specific file before copying logic.
SignalRGB 2.5.86 files have no supplied reuse license: this inventory records
names, identifiers, zones, counts and report facts only. It contains no plugin
implementation, comments or executable plugin structure.

The pre-existing, untracked `scripts/inventory_motherboards.py` was read and
used only as a **seed extractor**; it imports no plugins and executes no plugin
code. It was left unchanged to respect the documents-only boundary. Running it
alone overwrites the CSV with the earlier, uncorrected 1097-row extraction: it
is **not** a reproducer for this corrected 1064-row document. The corrections,
source-entry provenance, hashes and accounting are saved in the documents.
A future reproducible final extractor must incorporate those corrections in a
separately authorized script change. Do not silently regenerate this final CSV
using the seed parser.

The source manifest was produced by full-file text reads, not by executing C++
preprocessing or JavaScript. It records all 478 installed JavaScript files and
two TypeScript files. The independent DeviceType scan found exactly the 15
motherboard plugins listed in the reconciliation table. OpenRGB selection
starts from every real DEVICE_TYPE_MOTHERBOARD source and includes the NZXT
shared motherboard endpoints explicitly. Numeric/model extraction and targeted
protocol reading support this inventory; they do not prove every runtime branch,
all dynamically discoverable boards, or every possible conflict. Unknown fields
remain deliberate qualification work. No finite physical board total can be
inferred for an open-ended DMI/firmware detector.

Mandatory project inputs read for the analysis: `docs/HARDWARE_SUPPORT_STRATEGY.md`,
`docs/archive/OPENRGB_HARDWARE_PORT_PLAN.md`, `docs/HARDWARE_MODULES.md`,
`src/modules/IDriverModule.h`, `src/hid/IHidDevice.h`,
`src/discovery/HardwareDiscovery.cpp`, the six `modules/` implementations and
metadata, profiles and module tests. Existing handoff/inventory documents were
consulted as historical context, not substituted for the current source bytes.
Source manifests establish files processed, not a claim of exhaustive manual
line-by-line semantic review. Referenced remote projects/URLs were not fetched
because the owner prohibited network access.

## Validation boundary

Validation for this task is document accounting only: CSV shape, source-origin
references, source hashes and counts, duplicate handling, and absence of local
user paths. No application, vendor plugin, device scan, device handle, build,
CTest suite, service or third-party process was started. There are therefore no
CTest start/end times to report. No compile/Linux runtime claim follows from
these documents. Existing implementation status remains **implemented, not
hardware-tested**.


Document checks completed: 1064 CSV rows, 24 columns (all 18 requested columns
present), 1120 provenance contributions with existing files and in-range line
anchors, and zero local user paths in the three new documents. CSV SHA-256 is
recorded in `motherboards-source-audit.json`. These checks validate accounting
and traceability, not completeness of every dynamic runtime capability or the
correctness of every unresolved protocol interpretation. No source, test,
profile, build file or existing parser was changed in this task.
