# OpenRGB SDK client - research (2026-10-29)

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Source study of OpenRGB master `aac7e551` (GPL-2.0-or-later); nothing installed, started or connected. The 2026-10-29
idea "on Linux, become an OpenRGB SDK client" was replaced on 2026-10-30 by the owner policy of own driver modules
(`../HARDWARE_SUPPORT_STRATEGY.md`); an SDK bridge needs a separate decision. Linux plan: CONTINUE item E.

## Status

| Item | Status |
|---|---|
| SDK client module | not built, no decision |
| Handshake and packet sequence below | read from source, never run |
| Launch OpenRGB vs. connect only to a running instance | open (recommendation: connect only) |

## Protocol facts (`NetworkProtocol.h`)

- TCP 6742, bind 127.0.0.1, max packet 8 MiB. Header `"ORGB"`, dev_id, pkt_id, pkt_size (uint32 each), then payload.
- Protocol version 6 (additive); negotiated as min(client, server), no reply within 1 s = version 0.
- Handshake: REQUEST_PROTOCOL_VERSION 40, SET_CLIENT_NAME 50, SET_CLIENT_HOSTNAME 54, SET_CLIENT_FLAGS 52 (v6+),
  REQUEST_CONTROLLER_COUNT 0, REQUEST_CONTROLLER_DATA 1 per device.
- Output: UPDATELEDS 1050, UPDATEZONELEDS 1051, UPDATESINGLELED 1052. Native modes 1100-1103 (SAVEMODE persists).
  Hotplug DEVICE_LIST_UPDATED 100, rescan 140.
- Controller data: identity, device_type, zones (type, LED count/min/max, matrix map, segments, per-zone modes), modes
  with flags and bounds, LEDs by name only. **No LED geometry**: positions stay in our component definitions.
- Own client against the wire protocol copies no OpenRGB code (like the Home Assistant integration); license not
  formally reviewed.

## Side findings

- SignalRGB's native layer is hidapi plus libusb, loaded dynamically (Ghidra on `SignalRgb.exe`, 2026-10-29); its
  device knowledge lives in the JS plugins, its kernel driver is caller-gated (`RAM_ACCESS_RESEARCH.md`).
- OpenRGB upstream still probes the 727-byte MSI 0x51 report with 761 bytes (GitLab #4935/#5429).
