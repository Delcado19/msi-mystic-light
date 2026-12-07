# SignalRGB repository research (2026-10-23)

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Source and documentation study of gitlab.com/signalrgb (16 public projects; main repo `signal-plugins`, beta
`9511979f`). Nothing installed or executed.

## Findings

- SignalRGB separates data-only components (`ProductName`, `LedCount`, `LedMapping`, `LedCoordinates`, `LedNames`,
  size, image), JavaScript device plugins (VID/PID, Validate, Initialize/Render/Shutdown, competing process names) and
  repository add-ons (`signalrgb://addon/install`). User components override bundled ones by `ProductName`.
- Our component catalog took over the idea with stable IDs; 193 SignalRGB-derived `hardware.*` component files ship in
  `components/` (`../HARDWARE_MODULES.md`).
- Upstream data is not always valid: beta `JONSBO_ZB240_DUAL.json` declares 52 LEDs with 53 mappings. An importer must
  validate counts, ranges and IDs and never truncate.
- No LICENSE file and no license metadata in the plugin repo (search result, not a legal ruling).
- The `signalrgb/msi` add-on bridges through LEDKeeper2; the direct-HID file is
  `Plugins/Msi/185 Byte Motherboard Controller/MSI_185Byte_Controller_0x0DB0.js`.

## MSI B850 in that plugin

| Item | Finding |
|---|---|
| Board topology | table-driven by board model: 3 ARGB, EZ Conn, IO Shield 11 LEDs, JRGB1 1 LED |
| Interfaces | 0 or 2 accepted |
| LED count readback | none; the logged "count" is `Cycle_Num` |
| Gen2 helpers (`detectGen2Devices`) | defined, never called for B850 |

Attached-LED discovery on B850: unknown (not tried on hardware).
