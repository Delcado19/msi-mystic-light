# ASUS Aura USB motherboards

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

> Status: written by Codex (2026-12-01), merged 2026-12-04 without maintainer review. Verify every claim against its source before building on it.

| Item | Status |
|---|---|
| ASUS Aura USB module or profile | not built |
| Addressable (0B05:1867/1872/18A3/18A5), mainboard (18F3/1939/19AF), newer mainboard (1AA6/1BED) | needs read-back; no profile |
| Flash/save/commit (EC 3F 55), shutdown bank, calibration writes | never implement |
| Armoury Crate MB HAL COM calls | not usable (controller search writes to SMBus; `../ANALYSIS_ASSISTANT_PLAN.md`) |

## Analysis status and correction of the aborted record

Analysis continued on 2026-12-01. This is source analysis only. ASUS support is
**not implemented in this worktree**: the module/profile inventory contains no
ASUS module or profile. The required implementation status label for any future
port is **"implemented, not hardware-tested"**; it is not a claim about this
analysis. No build, test, vendor script, application, device open, device read or
device write was performed. No profiles, source, tests or build files changed.

The earlier text in this file incorrectly described a port, synthetic tests and
future validation results as existing work. Those statements are withdrawn.
Its useful protocol findings are retained and corrected below against the actual
source line numbers. There is no special permission to omit boardModel in the
current task: both SMBIOS manufacturer and model evidence are mandatory.

## Sources, notation and scope

OpenRGB revision `c1274327` dated 2026-11-28 is the owner-supplied source pin;
no Git command was run in that checkout. `O/` below expands to the OpenRGB-relative
`Controllers/AsusAuraUSBController/AsusAuraUSBController/` directory.
The complete 11 files in that directory were read, including all headers,
detector, common controller, addressable/mainboard controllers and RGB wrappers.
This corrects the earlier claim of ten files.

SignalRGB 2.5.86 files (facts only; no code, comments or structure reused):

| Alias | Source path |
| --- | --- |
| S-A | Plugins/Asus/ARGB Controllers/Asus_Motherboard_ARGB_Controller.js |
| S-M | Plugins/Asus/Motherboard Controllers/Asus_Motherboard_Controller.js |
| S-X | Plugins/Asus/Motherboard Controllers/Asus_Motherboard_Controller_X870E.js |
| S-D | Plugins/Asus/Motherboard Controllers/AsusSMBusMotherboardController.js |

S-A, S-M and S-X are the USB comparison sources. S-D is used only for the
manufacturer comparison, not as evidence of USB reports or USB board support.
Documentation/image URLs embedded in these files were not fetched (no network).
Terminal `0B05:1889`, LC III `0B05:1B29`, GPU, monitor, handheld and other
peripheral families are excluded. Shared directory placement does not add them
to the motherboard scope. No SignalRGB execution or runtime import is proposed.

Repository baseline: HARDWARE_SUPPORT_STRATEGY.md, OPENRGB_HARDWARE_PORT_PLAN.md,
HARDWARE_MODULES.md, IDriverModule.h, IHidDevice.h, HardwareDiscovery.cpp,
existing module implementations/metadata, their tests and profiles. The old port
plan uses an older OpenRGB revision and describes Aura as unread; this analysis
supersedes that research status only, without modifying that plan's other ports.

Evidence labels: **Fact** means visible source behavior, **Inference** means a
conclusion from that behavior, and **Unknown** means no sufficient evidence.
None of these sources proves Lighting Studio physical output or flash endurance.

## Controller-family identity

All IDs below are hexadecimal. VID is `0B05` for all three rows.

| Family | PID set | OpenRGB identity evidence | SignalRGB endpoint evidence | Exact board-to-PID pairing |
| --- | --- | --- | --- | --- |
| Aura addressable | 1867, 1872, 18A3, 18A5 | O/AsusAuraUSBControllerDetect.cpp:26-29,146-149; no interface/usage filter | S-A:3-5,227-229: interface 0 OR 2; usage/page Unknown | Unknown; no named model table in either USB addressable implementation |
| Aura mainboard | 18F3, 1939, 19AF | O/AsusAuraUSBControllerDetect.cpp:30-32,151-153; only 19AF pins usage page FF72, usage 00A1; interface Unknown | S-M:2-4,36-38: interface 2; usage/page Unknown | Named models below belong to this plugin's PID set, not to an individually proven PID |
| Aura mainboard newer | 1AA6, 1BED | O/AsusAuraUSBControllerDetect.cpp:33-34,154-155; interface/usage Unknown | S-X:2-4,37-39: interface 2; usage/page Unknown | Named models below belong to this plugin's PID set, not to an individually proven PID |

OpenRGB routes both mainboard PID sets through the same protocol class. The
newer split is SignalRGB's parser/Polymo variant, not a proven new USB transport.
The intersection of known selectors is interface 2 for mainboards, plus
FF72:00A1 for 19AF. OpenRGB's lack of a filter does not contradict a SignalRGB
filter and does not prove that every interface is safe.

O/AsusAuraUSBControllerDetect.cpp:78-80,99-101 constructs display names using DMI board Product;
it does not whitelist motherboards or compare manufacturer. S-M:85-86 and
S-X:86-87 obtain system-info model strings and compare exact override keys at
S-M:478-483 / S-X:548-553. USB PID support must not become a generic profile for
unknown motherboards. No profile is written by this task.

## SMBIOS manufacturer evidence

**Fact:** S-D:60-61 obtains motherboard information; S-D:72 compares its
manufacturer using substring `ASUSTeK`. That is evidence for an expected
manufacturer token, not equality to a full raw SMBIOS manufacturer value.
**Unknown:** the complete manufacturer spelling for every USB motherboard here.
Do not expand the token into a company-name suffix from recollection, and do
not put the substring into an equality-matched boardManufacturer selector.

OpenRGB `dmiinfo/dmiinfo.cpp:29-33` reads Win32_BaseBoard Product and Manufacturer;
`:71-75` reads Linux board_name and board_vendor; `:104-107` returns manufacturer
without a vendor-name alias conversion. Lighting Studio's
`src/discovery/HardwareDiscovery.cpp:5-18` reads BIOS registry baseboard fields
on Windows and sysfs board fields on Linux. Missing fields are not USB-derived.

A search across OpenRGB controller C++/header files for ASUSTeK and DMI
manufacturer access found no ASUS equality spelling. In particular,
`Controllers/ENESMBusController/ENESMBusControllerDetect.cpp:24` defines ASUS,
but `:233` gates by PCI subsystem vendor rather than comparing that string to
DMI. It cannot establish the host's raw SMBIOS manufacturer. A separate search
of the installed SignalRGB plugin tree found the S-D substring comparison above.

**Decision for every family:** no board profile until the full manufacturer
and exact model/PID association have source evidence or a separately authorized
owner-supplied identity record. Do not query local hardware in this task.

## Exact board strings and identification limits

The owner decision of 2026-11-30 includes every motherboard supplied by either
source. The inventory below therefore retains single-source boards rather than
dropping them. A named override is source evidence of an expected model string;
it is not a capture of that board's SMBIOS or a proven association to one PID.
OpenRGB has no exact USB board-name table: **other: none** for every row below.
Do not infer board support from chipset-generation descriptions.

Counts are SignalRGB facts, not approved profiles. Tuple `M/A/R` means the
plugin's onboard color-slot count / ARGB-channel count / 12 V RGB-header count.
M is not necessarily the same quantity as OpenRGB's total fixed-channel count.
S-M and S-X are independently scoped to the PID sets above; overlapping strings
do not prove that the board has every PID in both sets.

| Exact model key | S-M source and M/A/R | S-X source and M/A/R | Conservative disposition |
| --- | --- | --- | --- |
| ROG CROSSHAIR VIII HERO | :120, 8/2/2 | none | Retain single-source model; identity/PID Unknown |
| Asus ROG MAXIMUS Z690 EXTREME | :121, 7/3/1 | :121, 7/3/1 | Retain exact alias; no invented prefix removal |
| ROG MAXIMUS Z690 EXTREME | :122, 7/3/1 | :122, 7/3/1 | Retain exact key |
| Asus ROG MAXIMUS Z690 EXTREME GLACIAL | :123, 7/4/1 | :123, 7/4/1 | Both disable automatic Polymo classification for this override; O has no board-specific mapping |
| ROG MAXIMUS Z690 EXTREME GLACIAL | :124, 7/4/1 | :124, 7/4/1 | Same as prefixed alias; four generic headers are not presumed |
| TUF GAMING X570-PRO (WI-FI) | :125, 3/1/2 | :125, 3/1/2 | Retain exact key |
| PRIME Z790-A WIFI | :126, 4/3/1 | :126, 4/3/1 | Retain exact key |
| ROG STRIX B650-A GAMING WIFI | :127, 3/3/1 | :127, 3/3/1 | Retain exact key |
| ROG STRIX B650E-F GAMING WIFI | :128, 3/3/1 | :128, 3/3/1 | Retain exact key |
| ROG MAXIMUS Z790 APEX ENCORE | :129, 2/3/1 | :129, 3/2/1 | Onboard 2 vs 3 is capacity-only if slot addresses agree: smaller 2. ARGB presence 3 vs 2 differs: omit disputed channel, do not reduce it as a capacity |
| ROG STRIX B760-F GAMING WIFI | :130, 2/3/1 | none | Retain single-source model; identity/PID Unknown |
| ROG STRIX Z890-E GAMING WIFI | :131, 3/3/1 | none | Retain single-source model; identity/PID Unknown |
| TUF GAMING Z890-PLUS WIFI | :132, 1/3/0 | none | Retain single-source model; identity/PID Unknown |
| ROG STRIX Z890-A GAMING WIFI | :133, 2/3/0 | none | Retain single-source model; identity/PID Unknown |
| PRIME Z890-P WIFI | :134, 0/3/1 | none | No onboard channel implied by zero |
| ROG STRIX B850-F GAMING WIFI | :135, 2/3/2 | none | Retain single-source model; identity/PID Unknown |
| ROG CROSSHAIR X870E DARK HERO | none | :134, 1/3/0 | Exact override plus direct-map facts S-X:131-134; OpenRGB does not distinguish its panel |

Additional exact names appear only in source annotations, not active model
comparisons. They must be recorded with this weaker identification status:

| Exact annotation string | Location | Identification / count evidence |
| --- | --- | --- |
| ROG STRIX Z690 GAMING WIFI | S-M:104; S-X:105 | Associated with firmware AULA3-AR32-0207 in annotation, not an exact model gate; 3/3/1 stated |
| TUF GAMING B550-PLUS WIFI II | S-M:106; S-X:107 | Firmware AULA3-AR42-0207 annotation; 3/2/2 stated |
| TUF GAMING X570-PLUS | S-M:107; S-X:108 | Firmware AULA3-6K75-0207 annotation; 3/1/2 stated |
| Asus TUF GAMING Z790-PLUS WIFI D4 | S-M:115; S-X:116 | Inactive override associated with AULA3-AR32-0214; not an active support key |
| Z790 Apex | S-M:114; S-X:115 | Incomplete marketing name in annotation; exact SMBIOS model Unknown |

For all five rows: OpenRGB exact-model evidence **other: none**. No full model
string is reconstructed from the incomplete Z790 Apex name. S-X's generic Hero
panel layout label is not an exact SMBIOS model key.

Firmware overrides shared by S-M:112-114 and S-X:113-115 are
AULA3-AR32-0207 (3/3/1), AULA3-AR32-0213 (2/3/1) and
AULA3-AR32-0218 (5/3/1). A controller firmware is not a motherboard identity;
multiple models can share it. S-M:480 / S-X:550 match firmware OR board model.
Their override precedence cannot replace a required exact board selector.

## Common transport, reads and direct-frame format

**Fact:** O/AsusAuraUSBController.cpp:70-145,148-212 uses 65-byte HID output
reports (`hid_write`), including report ID EC at byte 0. No leading zero is
prepended and this is not feature SET. Unused bytes are zeroed. Reads use
`hid_read` with a 65-byte buffer. The source does not establish that every
firmware actually returns exactly 65 bytes; require full required fields and
validated lengths rather than trusting uninitialized bytes. No checksum is
constructed. Physical HID descriptor report sizes remain Unknown.

| Operation | Report layout (zero-based bytes) | Reply / evidence |
| --- | --- | --- |
| Firmware query | [0]=EC, [1]=82; remaining bytes zero | Reply [1]=02, [2..17] 16-byte firmware field; O/AsusAuraUSBController.cpp:117-145; S-M:543-567; S-X:623-647 |
| Configuration query | [0]=EC, [1]=B0; remaining bytes zero | Reply [1]=30, [4..63] 60-byte configuration table; O/AsusAuraUSBController.cpp:70-115; S-M:450-472; S-X:520-542; S-A:182-194 |
| Direct data and volatile apply | [0]=EC, [1]=40, [2]=direct channel OR flags, [3]=LED offset low byte, [4]=LED count, [5..64]=up to 20 RGB triples | No frame ACK/read in inspected sources; O/AsusAuraUSBController.cpp:148-212; S-A:140-160; S-M:420-447; S-X:490-517 |

Direct byte 2 flags: `80` applies the buffered colors; `10` extends offsets above
255 in OpenRGB. OpenRGB increments offsets by the actual chunk count and sets
apply on the final nonempty data chunk. At a 120-LED conservative cap, extended
offsets are unnecessary: six reports per full channel, offsets 0,20,40,60,80,100.
These report counts are arithmetic from the format, not a measured throughput.
Zero LEDs produce no OpenRGB data report; never invent a dummy LED to force output.

Wire color order is RGB in OpenRGB direct packets (:188-195). S-M:25-27,63-70,
343-345,369-371,385-397 and S-X:26-28,64-71,418-420,444-446,460-472 expose
six selectable component permutations with RGB default. That is not evidence
for a particular board requiring another order. S-A uses inline color data;
no per-board permutation table is supplied. Board-specific physical ordering
is Unknown. If actual source evidence gives different orders for an exact channel,
omit that channel rather than guessing or offering automatic correction writes.

OpenRGB gets firmware and config in its base constructor (:18-26), before the
subclass interprets topology. That lifecycle must not be copied. Future
Lighting Studio work must leave load, enumeration, discovery and construction
without outgoing reports, including query reports. Defer any query to an explicit
output/read-back session after identity selection. Existing API 3 can represent
output requests and interrupt input replies; feature GET is not the Aura read
transport. No read is authorized by this analysis task.

OpenRGB ignores read/write return values and has a `delete this` error path on
bad config (:109-114). These are not safe error-handling precedents. A future
port must reject incomplete/mismatched replies, bound firmware string parsing
to the 16-byte field, return false on failed writes, and invalidate topology,
mode and color caches after uncertainty. A successful OS write is not a device
ACK, physical light proof or proof that flash was untouched.

S-M:581-592 / S-X:661-672 drain input before requests, using 10 ms reads in a
loop. OpenRGB has no drain or timeout here. Unsolicited/stale reply handling and
maximum drain duration are Unknown; a future implementation needs bounded
reads and an explicit failure, never an unbounded drain copied from either
source. No read-back of direct RGB buffer contents is shown in these USB files.

## Addressable family: topology, initialization and verdict

Applies to 0B05:1867/1872/18A3/18A5. Exact boards and complete manufacturer
remain Unknown as described above; **other: none** for named USB board models.

**Fact:** O/AsusAuraAddressableController.cpp:15-24 creates one device entry per
config table byte 02 (raw reply byte 06), assigning direct channels 0..N-1.
The entry's stored effect-channel value is 1, but SetMode forwards its caller's
channel directly (:39-55); do not infer a required +1 offset from that unused
stored field. The `num_leds=1` entry is not an attached strip count.
O/RGBController_AsusAuraUSB.cpp:235-255 gives user-sized headers a maximum of
500 and initially zero LEDs. S-A:27-33 lists five possible channel definitions,
but :192 uses a fixed **two** channels instead of the config result.
This is a presence conflict, not a 500-versus-120 capacity conflict.

The conservative capacity is 120 per retained ARGB channel (S-A:28-32 versus
O/RGBController_AsusAuraUSB.h:19). Attached chain lengths come from user
configuration, not detection. Printed motherboard connector labels, their
physical ordering and a per-board count are Unknown. When config count is two,
the count itself agrees; another count does not authorize assuming two headers
exist at the same addresses.

Addressable mode output is 65 bytes: EC 3B, byte 2 effect channel, byte 3 zero,
byte 4 mode, bytes 5..7 RGB, remainder zero
(O/AsusAuraAddressableController.cpp:58-96). Direct mode is FF.
OpenRGB sends firmware/config queries on construction and modes on the first
color update (O/RGBController_AsusAuraUSB.cpp:311-366). S-A:50-66 requests
config and arms channel indices 0 through channelCount inclusive; the extra
mode address is not demonstrated to be a real header. Do not copy that extra
write. Its model naming waits for system info separately (S-A:207-225).

**Report-transaction conflict:** OpenRGB sets 80 on its last nonempty data
report; S-A:111-121,140-160 sends data with no apply then an additional empty
EC 40 (80 OR channel) report. Byte fields agree but the apply transaction
differs. Under the owner's strict layout rule, omit affected addressable output
until the difference has independent evidence. Do not silently select one.
Native modes are the common OpenRGB modes listed below; SignalRGB supplies
software Canvas/Forced output and FF arming, not a native-mode list.

**Persistence:** no addressable save implementation is present in the inspected
class; the RGB wrapper marks save unavailable (O/RGBController_AsusAuraUSB.cpp:18).
S-A:109 mentions commit only in inactive text; it supplies no executable save
command. No evidence that addressable data requires a persistent commit was
found. Implicit firmware persistence remains Unknown; this is not a power-cycle
result. Do not borrow the Terminal protocol to fill this gap.

**Verdict: needs read-back.** Required evidence: exact board identity and PID,
config channel presence, and resolution of separate versus final-chunk apply.
No device access is performed here. Until that evidence exists, **do not
implement affected output channels**. Estimated software effort after evidence:
small serializer, medium lifecycle/identity/error-handling integration; physical
qualification effort Unknown. Hardware risk is unquantified: wrong mode/channel
writes could affect unrelated lights, and implicit NVRAM behavior is Unknown.

## Mainboard family: topology, initialization and verdict

Applies to 0B05:18F3/1939/19AF. Identity selectors and model names are above.
This section also describes OpenRGB's behavior for 1AA6/1BED; the next section
records why the newer SignalRGB parser cannot be treated identically.

### Topology sources and address mapping

OpenRGB O/AsusAuraMainboardController.cpp:17-24 reads table bytes 1B (total
fixed-channel slots), 1D (12 V header slots), and 02 (addressable headers).
These correspond to raw config reply bytes 31,33,6 respectively. When total
fixed slots are less than 12 V slots, OpenRGB resets the latter to zero; that
is an upstream fallback, not proof that the headers are absent.

If total fixed slots are nonzero, OpenRGB creates a fixed device on direct
channel 4 (:29-45). Its LED count includes RGB headers. The wrapper names the
zone Aura Mainboard and labels the last num_headers entries RGB Header 1,2,...
(O/RGBController_AsusAuraUSB.cpp:225-231,273-292). Each 12 V header is one shared
RGB color slot, not per-LED addressable output. ARGB direct channels are 0..N-1
(:48-55); their attached chain lengths are user configuration, initially zero,
with OpenRGB cap 500 versus SignalRGB 120: choose **120**.

Normal OpenRGB effect addresses: fixed zone 0, headers 1..N when fixed zone
exists. With no fixed zone, headers start at 0. For firmware beginning
AULA3-AR32, headers instead start at 0 and the fixed effect address becomes N
(O/AsusAuraMainboardController.cpp:31-45). SignalRGB S-M:169-184 and
S-X:168-183 arm fixed address 0 and header addresses starting at 1 without
this firmware distinction. **Omit channels with disputed effect addresses**;
correct direct addresses alone do not make mode arming safe. In particular,
AR32 is not an eligible ordinary-map firmware, and zero fixed slots cannot be
used to assume SignalRGB's +1 offset is right.

S-M:98-102 reads raw bytes 6,31,33; its default interpretation subtracts byte
33 from byte 31 for onboard slots (:510-514), then appends 12 V colors to direct
channel 4 (:310-322). This ordinarily matches OpenRGB's total fixed stream.
However when byte 33 is 3, S-M uses onboard byte31-1 and one RGB header
(:497-508), whereas OpenRGB retains three header slots (unless its underflow
guard triggers). This changes the slot-to-physical-zone mapping: **omit the
fixed stream and disputed 12 V channels**, not simply choose the smaller count.
Override-derived counts are listed separately in the model inventory and are
not replaced by guessed defaults when the source table disagrees.

S-M:487-495 interprets four reported direct channels as a Polymo panel plus
three ARGB headers. Its panel uses 19 slots on direct channel 0
(:226-262); header data is shifted to direct channels 1..3 (:400-403).
O/AsusAuraMainboardController.cpp:51-55 calls every reported channel a header. Presence and address
interpretations differ: omit the panel and channels whose header interpretation
is disputed. A generic four-header profile is prohibited. Do not blanket-delete
single-source board entries: retain their source facts with unresolved mapping.

### Initialization, modes, reads and streaming

The OpenRGB constructor issues common queries and then Gen1 selection
(O/AsusAuraMainboardController.cpp:57,64-86). First RGB update arms active modes
through O/RGBController_AsusAuraUSB.cpp:311-366. S-M:149-190 reads firmware/config, builds
topology, selects Gen1 and arms direct mode. A future module must move all I/O
to explicit operations, validate identity and config before a mode write, and
arm only retained channels; never initialize omitted channels for convenience.

Gen1 selection is a zero-padded 65-byte report EC 52 53 00 01. Mainboard direct
arming uses EC 35, byte2 effect address, byte3 zero, byte4 powered-on bank 0,
byte5 FF; see O/AsusAuraMainboardController.cpp:149-177 and S-M:409-417.
Colors use the common EC 40 frames. OpenRGB and S-M both apply on the final
nonempty chunk, use RGB default and at most 20 LED triples. No per-frame read,
commit, delay or sleep appears in those direct paths. Required initialization
reads are firmware and config, not an attached-LED scan. Gen2 automatic chain
identification is not established by these sources.

Native modes and effect-color packets are described below. They are separable
from direct RGB frames but exact channel addressing still needs resolution.
SignalRGB Canvas and Forced are host software color sources, not motherboard
native effects.

**Verdict: needs read-back.** A common direct serializer could be implemented
now as offline protocol work; complete board output cannot be selected safely
until identity, firmware and table-derived topology are evidenced. Ordinary
non-AR32 header maps with agreeing counts are candidates after that gate.
Onboard/12 V output is omitted wherever topology or color-slot meaning differs.
All save/shutdown-bank paths are **do not implement** under the current task's
safety policy, even where upstream supports them.

Estimated effort: small packet encoding, medium bounded query/lifecycle/cache
work and exact profile review, high for unresolved firmware mapping. These are
relative engineering estimates, not measured durations. Hardware risk: wrong
zone arming or Gen1 selection can alter the board's lighting state; flash
endurance, implicit configuration persistence and power-cycle behavior Unknown.

## Newer mainboard family: topology, differences and verdict

Applies to 0B05:1AA6/1BED. Reports, firmware/config queries, Gen1 selection,
mode and save commands are the same OpenRGB family as above. SignalRGB S-X is
a separate factual comparison, with interface 2 and 120-LED ARGB cap. Exact
model keys are inventoried above; full SMBIOS manufacturer and individual
model/PID pairings remain Unknown.

S-X:567-584 treats raw byte 31 as onboard count, not total including RGB
headers, and generally uses max(byte33-1,0) RGB headers. If byte33 is 3 it uses
one header. Thus its fixed-channel stream (:385-397) can have a different
length and zone boundary than OpenRGB, which uses raw byte31 as the complete
fixed stream. Omit ambiguous fixed/onboard/12 V output; capacity minimization
is insufficient when the retained indices may address different zones.
S-M:497-514 is a third interpretation and cannot be substituted into S-X.

S-X:557-565 still interprets raw count 4 as three headers plus a panel;
S-X:336 nevertheless puts its 25-slot panel on direct channel **3** and
S-X:453-475 sends headers on 0..N-1. Compare S-M's 19-slot panel on channel
**0** and headers shifted by one. Different PID sets mean the two panel
layouts must remain variant-specific, never one combined generic layout.
For both, OpenRGB has no panel-aware mapping: disputed channel omitted.

The exact ROG CROSSHAIR X870E DARK HERO override is S-X:134; its stated map
at :131-134 is ARGB 0,1,2 (120 each), panel 3 (25), mainboard 4 (one), no 12 V.
The generic config count can be five (total direct channels), unlike an ARGB
header count. That fact does not prove header channels 3 and 4 exist.
S-X:224-275,315-336 distinguishes a 25-slot panel stream and alternate subsets
of 15 or 10 lit slots; no panel geometry or implementation is copied here.
These are SignalRGB-only facts; OpenRGB exact-board counterpart **other: none**.
Under strict conflict handling, raw-count/OpenRGB header interpretations of
panel 3 and fixed stream 4 must not be used as substitute board evidence.
The three explicitly stated ARGB channels remain recorded as candidates;
board/PID/manufacturer and arming differences still block profiles.

**Verdict: needs read-back.** Newer firmware's raw table must be tied to exact
identity and validated channel interpretation before output. **Do not implement**
disputed Polymo, fixed and 12 V channels on a generic map. A separate owner
decision would be needed only to relax the exclusion policy or broaden evidence
requirements; this analysis assumes neither. The decision to include all boards
already exists and does not need to be asked again.

Estimated effort: medium for identity-gated shared ARGB path; high for native
panel/fixed-zone reconciliation. Hardware risk: channel aliasing, wrong native
mode address and switching Gen2 state; persistence and electrical/current limits
Unknown. Source inspection is not Linux compilation or hardware qualification.

## Native modes and all persistence-related operations

The common OpenRGB enum is O/AsusAuraUSBController.h:20-43. The exported mode
list is O/RGBController_AsusAuraUSB.cpp:39-185, shared by both variants.
No speed, direction or brightness field is exposed in these mode reports.
Do not invent parameter ranges from another Aura family.

| Mode value (hex) | OpenRGB native mode | Exported by USB wrapper |
| --- | --- | --- |
| 00 | Off | yes |
| 01 | Static, one RGB color | yes |
| 02 | Breathing, one RGB color | yes |
| 03 | Flashing, one RGB color | yes |
| 04 | Spectrum Cycle | yes |
| 05 | Rainbow | yes |
| 06 | Spectrum Cycle Breathing | yes |
| 07 | Chase Fade, one RGB color | yes |
| 08 | Spectrum Cycle Chase Fade | yes |
| 09 | Chase, one RGB color | yes |
| 0A | Spectrum Cycle Chase | yes |
| 0B | Spectrum Cycle Wave | yes |
| 0C | Chase Rainbow Pulse | yes |
| 0D | Random Flicker | yes |
| 0E | Music | enum only; do not claim a working exported native mode |
| 10 | Gentle Transition | yes |
| 11 | Wave Propagation | yes |
| 12 | Wave Propagation Pause | yes |
| 13 | Red Pulse | yes |
| FF | Direct per-LED control | yes; software colors, not an autonomous effect |

SignalRGB S-A:17-23, S-M:20-29 and S-X:21-30 provide Canvas/Forced choices,
shutdown colors and, on mainboard variants, color-order settings. These are
software settings; the USB plugins arm native FF only. Other native modes are
**OpenRGB-only; other: none** in these SignalRGB USB files. Their presence does
not override mode-channel conflicts or permit persistence.

All outgoing command types found in the complete in-scope USB controllers and
plugins are accounted for here. Reports are 65 bytes including EC, unused bytes
zero in OpenRGB. No separate calibration or LED-count programming command was
found in these USB sources; that is a bounded source finding, not a claim about
all ASUS firmware commands.

| Command / bank | Source, fields and call path | Persistent status / separable from frames | Port decision |
| --- | --- | --- | --- |
| EC 3B | Addressable: channel at 2, zero at 3, mode at 4, RGB at 5..7; O/AsusAuraAddressableController.cpp:58-96 | No explicit save bit shown; implicit persistence Unknown; separate mode report from EC40 | Only evidenced retained channel and explicit output; currently blocked as above |
| EC 35, powered-on bank 0 | Mainboard: channel at 2, zero at 3, bank at 4, mode at 5; O/AsusAuraMainboardController.cpp:149-177 | Direct FF returns before effect-color handling (:123-129); SendCommit not called | Candidate live arming after identity/map evidence |
| EC 36, powered-on bank 0 | Mainboard color: 16-bit slot mask high at 2/low at 3, bank at 4, RGB at 5+3*start; O/AsusAuraMainboardController.cpp:131-147,180-221 | Native effect color, not a frame-apply/flash-commit command; no commit call; implicit persistence Unknown | Omit from initial direct-only scope; no need to send it for FF |
| EC 35 / EC 36, shutdown bank 1 | Same fields with byte4=1; O/AsusAuraMainboardController.cpp:172,208; O/RGBController_AsusAuraMainboard.cpp:46-69 selects fixed zones | Programs separate shutdown state before explicit save; frame data does not require it | **Do not implement**, including shutdown callbacks |
| EC 3F 55 | O/AsusAuraMainboardController.cpp:224-247; command enum O/AsusAuraMainboardController.h:23; caller O/RGBController_AsusAuraMainboard.cpp:72-77 updates live mode, shutdown effect, then commit | Explicit manual-save operation; separable from EC40; no flash technology/endurance evidence | **Do not implement**; no builder, exported method, reconnect or cleanup path |
| EC 40 with flag 80 | O/AsusAuraUSBController.cpp:162-174,180-185,201; S-A:153-159; S-M:436-446; S-X:506-516 | Live buffer apply, distinct opcode from EC3F; required by upstream frames; implicit hardware persistence not tested | Retain only for agreed direct transaction; never rename this as permission for persistent commit |
| EC 52 53 00 01 | O/AsusAuraMainboardController.cpp:64-86; S-M:169; S-X:168 | Gen1 selection used as initialization, not called save; separable from frames but whether safely optional or persistent is Unknown | Never discovery/creation; defer to explicit output and keep Unknown visible; no alternative Gen2/config writes |
| EC 82 / EC B0 | Common firmware/config requests described above | Requests cause outgoing reports even though intended as reads; no save flag shown | Explicit read-back/output session only; never passive discovery |

Addressable wrapper save metadata is unavailable (O/RGBController_AsusAuraUSB.cpp:18).
O/RGBController_AsusAuraMainboard.cpp:32-43 adds manual save to non-direct modes. Normal
DeviceUpdateMode and SendDirect do not call SendCommit. S-A's inactive commit
mention (:109) does not establish a command or runtime call; S-M/S-X contain no
EC3F save call. Their Shutdown functions (S-A:130-138, S-M:193-207,
S-X:192-206) send ordinary direct colors. They do not prove saved power-off
settings or justify adding a shutdown-bank write in Lighting Studio.

**Inference:** explicit flash/save operations can be excluded while retaining
the upstream direct transaction. **Unknown:** whether firmware internally
persists Gen1 selection, mode selection or another live command without EC3F.
Do not claim zero flash wear merely from static call separation. No save command
or device experiment was executed to answer this.

## Timing, host fit and Linux boundary

| Family | Source timing/read behavior | Conservative future behavior |
| --- | --- | --- |
| Addressable | S-A:207-225 attempts motherboard info up to ten times with 500 ms pauses; up to 5 seconds of requested pauses, unrelated to RGB pacing. Config query/read :182-194. No sleep in direct data/apply functions. OpenRGB common reads block without an explicit timeout in these files | No WMI polling in frame path; use host identity. No resend of unchanged successful frames. Resolve transaction conflict first |
| Mainboard | Firmware/config once at init; input-drain reads use 10 ms parameter S-M:581-592; direct loop :420-447 has no sleeps or frame ACK | Bound initialization reads. Do not copy indefinite drain. Frame path sends changed colors only; no invented pause or refresh timer |
| Mainboard newer | S-X:661-672 drain behavior, :490-517 direct chunking; no explicit RGB pacing sleep | Same constraints; no inferred timing requirement from panel size |

Minimum inter-report interval, maximum safe FPS, watchdog/keepalive requirement,
first-frame latency, firmware busy response, direct-buffer retention and suspend
behavior are **Unknown for all families**. The report arithmetic gives six
writes for 120 LEDs per retained header, not a measured safe update rate.
Nothing here proves 30/60 FPS or the absence of a hardware watchdog.

Future integration should use one shared protocol-family module with explicit
variant metadata rather than one DLL per board. `IHidDevice` API 3 has the
needed output-report and input-report methods. `IDriverModule::create` forbids
I/O and `IDriver::framePending()` can retain an accepted deferred frame without
sleeping; no Aura busy ACK is currently evidenced, so do not invent one. A
failed write returns false and invalidates caches; deduplication becomes valid
only after the whole changed frame was written successfully. Reconnect starts
with untrusted topology/mode/color state. Do not assume existing unrelated
modules already satisfy every new safety requirement.

The host's profile matching supports exact trimmed, case-insensitive board
manufacturer/model selectors and retains USB usage/interface metadata. This
fits future strict motherboard profiles, once identity evidence exists. Use
Unknown rather than profile capacity as attached LED discovery. Native-mode and
per-LED source behavior do not establish which physical LEDs are attached.

The HID protocol itself does not require Windows-only vendor APIs. A future
module must remain portable C++ and use host-owned HID transport, not WMI,
SignalRGB runtime modules, vendor services or SMBus scans. Linux board identity
already has a host sysfs path. **Linux compilation, permissions, endpoint
selection and runtime behavior have not been tested**: analysis-only prohibits
builds and tests in this task.

## License and attribution record

Every file listed below declares **GPL-2.0-or-later** in its own header.
No file in this in-scope USB family declares GPL-2.0-only. This finding does not
relicense other OpenRGB controllers; preserve GPL-2.0-only wherever another
source actually specifies it.

| OpenRGB file under O/ | License evidence |
| --- | --- |
| AsusAuraUSBController.cpp | :9 |
| AsusAuraUSBController.h | :9 |
| AsusAuraAddressableController.cpp | :9 |
| AsusAuraAddressableController.h | :9 |
| AsusAuraMainboardController.cpp | :9 |
| AsusAuraMainboardController.h | :9 |
| AsusAuraUSBControllerDetect.cpp | :7 |
| RGBController_AsusAuraUSB.cpp | :9 |
| RGBController_AsusAuraUSB.h | :9 |
| RGBController_AsusAuraMainboard.cpp | :9 |
| RGBController_AsusAuraMainboard.h | :9 |

A future port derived from OpenRGB protocol logic must carry an attribution
header following `src/protocol/RazerBasiliskProtocol.cpp:1-11`: SPDX identifier,
OpenRGB origin and exact original files/functions, source pin, derivative-work
statement and description of local changes. Keep notices/source obligations in
sync when implementation is authorized. No protocol source was ported here.

SignalRGB 2.5.86 is supplied as **no license / facts only**. All four files
were inspected as text; no plugin was executed or copied. Names, IDs, numeric
counts, report fields and detection comparison facts are recorded in original
prose/tables. No proprietary algorithm, code, comments, data structure or panel
geometry is reproduced as implementation. Presence of public-readable files
would not establish redistribution permission.

## Consolidated exclusions, Unknowns and implementation verdict

| Evidence conflict / gap | Both sides | Result under owner policy |
| --- | --- | --- |
| ARGB capacity | O/RGBController_AsusAuraUSB.h:19 = 500; S-A:28-32, S-M:78, S-X:79 = 120 | Smaller 120; never an attached-count claim |
| Addressable presence | O/AsusAuraAddressableController.cpp:21 uses config; S-A:192 uses two | Retain only proven agreeing channels; Unknown profile topology cannot emit |
| Addressable apply | O/AsusAuraUSBController.cpp:162-185 applies last nonempty data; S-A:111-121,153-159 applies separately | Omit affected output until resolved |
| AR32 effect address | O/AsusAuraMainboardController.cpp:31-45 shifts address origin; S-M:171-184 / S-X:170-183 do not | Omit disputed mode-armed channels |
| Four-channel Polymo presence | O/AsusAuraMainboardController.cpp:51-55 generic headers; S-M:487-495 / S-X:557-565 panel classification | Omit disputed panel/header channels; do not infer four headers |
| Polymo variant address/count | S-M:226-262,400-403 = 19 on 0, headers shifted; S-X:224,336,475 = 25 on 3, headers unshifted | Keep PID variants separate; no merged mapping |
| Fixed stream / 12 V zones | O/AsusAuraMainboardController.cpp:17-24,38; S-M:497-514; S-X:567-584 | Omit ambiguous onboard/12 V stream, not just its highest slots |
| APEX ENCORE counts | S-M:129 = 2/3/1; S-X:129 = 3/2/1 | Conditional smaller onboard capacity 2, omit disputed third ARGB channel; identities/addresses still need evidence |
| Physical color order | O direct RGB; S-M:25-27 / S-X:26-28 offer permutations without per-board proof | RGB is source default only; omit any explicitly conflicting exact-channel ordering |
| Manufacturer | S-D:72 contains ASUSTeK token; no full USB-board manufacturer equality evidence | Unknown complete string; no generic/equality-guessed profile |
| Board/PID association | OpenRGB VID/PID-family detectors; SignalRGB model override tables scoped to PID lists | Do not multiply every model by every PID as if observed |

Remaining Unknowns for every family: actual descriptor report sizes; complete
SMBIOS manufacturer per model; exact individual PID pairing; printed connector
labels; attached ARGB counts; current/electrical limits; any board-specific
permutation; input timing and unsolicited messages; direct-mode acknowledgements;
minimum write spacing/max safe FPS; flash implementation and endurance; Gen1 and
mode persistence; behavior after power loss, sleep and reconnect; physical output
and Linux runtime. Firmware-dependent counts and panel descriptors remain
Unknown wherever sources disagree. No speculative command is used to fill them.

| Family / feature | Clear verdict | What changes that verdict |
| --- | --- | --- |
| Addressable boards, all four PIDs | **needs read-back**; no output channels/profile now | Exact identity, agreeing presence, and evidence resolving apply transactions |
| Mainboard boards, 18F3/1939/19AF | **needs read-back**; ordinary-map ARGB is the lowest-effort candidate | Exact identity/PID, bounded firmware/config evidence and agreeing mode/direct channel mapping |
| Newer mainboards, 1AA6/1BED | **needs read-back**; retain single-source board records | Exact identity/PID and firmware-specific header/panel/fixed-stream interpretation |
| Common offline report encoding | **implement now**, as a later authorized implementation task only | No hardware writes required for encoding tests; this task remains documentation only |
| Any flash/save/commit, shutdown-bank or calibration-write path | **do not implement** | Prohibited by current safety scope; not needed by explicit upstream direct frames |
| Unknown-board generic profiles, guessed manufacturer, inferred board/PID products | **do not implement** | Only exact evidence can qualify a future profile |
| Relax strict channel conflict rules, infer persistence safety, or expand to Terminal | **needs owner decision** if ever requested | No such change is proposed or required to finish this analysis |

Future implementation acceptance, not tests run here: no I/O on load/discovery/
construction; identity rejection without writes; bounded and validated replies;
full-frame failure at every chunk invalidates caches and returns false; identical
successful frames emit nothing; changed final static frames are not lost behind
throttling; retained peer-channel state remains correct; forbidden opcodes/banks
are unreachable; Linux compilation without compiler warnings. Hardware-owner
qualification remains separate and would need explicit authorization. Status
must then read **"implemented, not hardware-tested"** until physical evidence
supports a stronger statement.

## Read and change record

Read completely: the three required hardware documents; the driver/HID
interfaces and HardwareDiscovery.cpp; all six production modules and their
metadata; all existing profiles including the experimental profile; module
registry/MSI, ASRock, Lenovo and HP module tests and test plugins; auxiliary and
peripheral module-output tests; MSI and AJAZZ protocol tests; the existing ASUS
report; repository CLAUDE.md and CONTINUE.md and the user project guide.
OpenRGB: all 11 O/ files, dmiinfo.cpp/.h and ENESMBusControllerDetect.cpp.
SignalRGB: all four S-A/S-M/S-X/S-D files. Search-only matches in unrelated
controllers/plugins were not treated as full-file protocol analysis or added
hardware scope. Embedded external URLs were not read because network use is
prohibited. The manufacturer search covers OpenRGB controller C++/headers and
the installed SignalRGB plugin tree, not proprietary host binaries.

Only this document was written. No build or test was run; source-line comparison is the only validation.
