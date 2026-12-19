# Hardware support strategy

Owner policy (2026-10-30, extended 2026-12-02/03). Inventory and candidates: `hardware-inventory/README.md`.

## Rules

- Own driver modules. OpenRGB and SignalRGB are references, never required apps or servers; an OpenRGB SDK bridge needs
  a separate decision (`archive/OPENRGB_SDK_CLIENT_RESEARCH.md`).
- One module per protocol family; profiles hold identity and parameters, components hold geometry. No DLL per product,
  no monolith. Platform-specific transports behind interfaces (`CLAUDE.md`).
- Only devices that play our effects live (2026-12-02). Built-in-effects-only hardware is out of scope.
- A new board needs the exact board in OpenRGB or SignalRGB and the protocol (commands, packet layout, color order) in
  both, no save/flash command (2026-12-03). Exception with a GO (2026-12-19): ASUS Aura USB by controller ID.
  ASRock Polychrome USB also goes by its controller ID, as ASRock's own software does.
  Boards nobody here can test ship behind the untested-hardware opt-in with two warnings and no-liability text.
- The maker's official software is first-hand (owner 2026-12-19): it ranks above OpenRGB and SignalRGB and decides when
  they differ. This covers what the software states; what we infer from compiled code, and links taken from another
  source (board name to ID), are marked as such. It does not replace a hardware test.
- Never a trial write to identify a controller family (OpenRGB/SignalRGB do that for unknown MSI controllers and warn it
  can brick them). The MSI 185-byte family is told apart by its product ID and one read (`MSI_MYSTIC_185_PROTOCOL.md`).
  ASUS Aura USB answers only to a request: five known product IDs, after the opt-in (`ASUS_AURA_USB_PROTOCOL.md`).
  ASRock Polychrome USB likewise: one product ID (`ASROCK_POLYCHROME_USB_PROTOCOL.md`).
- SMBus/Super-I/O boards: candidates only; building them needs a GO (bus shared with RAM SPD).
- For a model in both references: compare detection, init, packets, checksums, read-back, topology, color order, limits,
  timing, persistence and shutdown; record which behavior we use and why. One source only: say so.
- Check licenses before reuse; no vendor binaries or decompiled code in the repository.
- Status words stay separate: implemented, capture-validated, owner-confirmed on hardware, unsupported. A protocol test or
  an upstream entry is never proof of physical operation.
- Unknown commands are never replayed. Firmware updates, resets and persistent writes are not discovery steps.

## Vendor software as a source

Installed suites (Roccat Swarm, Razer Synapse, SteelSeries GG, AOC G-Menu, MSI Center) may be analysed statically; they are
not launched for inventory without the owner's OK. Lighting Studio coexists with them (`VENDOR_SUITE_COEXISTENCE.md`).

## Recorded owner wishes, not started

| Item | Status |
|---|---|
| Device settings beyond lighting (DPI, buttons, macros, polling, key repeat, onboard profiles) per product | research scope recorded, not started |
| THX Spatial Audio keeps working | not investigated; no audio stack changes without a GO |
