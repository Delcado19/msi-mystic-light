# `Mystic Light Online Data.dat` - MSI's board zone catalog

> **Archived research.** Historical; not maintained and not authoritative. Current state: `../../CONTINUE.md`,
> `../HARDWARE_MODULES.md`. Do not build on a claim here without checking the code and the source.

Research note (static, read-only). `MLModule.dll` `CLEDParser.GetListData()` loads this file through `SyncData.DataBase`
as MSI's own per-board zone catalog, with a hard-coded fallback when it is missing. The decrypted catalog is MSI content
and is not committed.

## Decryption

File: `C:\Program Files (x86)\MSI\MSI Center\Mystic Light\Mystic Light Online Data.dat`. Format `"!!MSI!!" +
Base64(AES-256-CBC)`; key = SHA-256 of `"DD94FFF"` (`232345599` in hex), IV = MD5 of the same string, PKCS7.

```bash
KEY=$(printf "DD94FFF" | openssl dgst -sha256 -binary | xxd -p -c 256)
IV=$(printf "DD94FFF" | openssl dgst -md5 -binary | xxd -p -c 256)
tail -c +8 "Mystic Light Online Data.dat" | base64 -d > data.bin
openssl enc -d -aes-256-cbc -K "$KEY" -iv "$IV" -in data.bin -out data.txt
```

## Content

About 2000 lines; only `[SyncData]` is used: one line per board variant,
`M01|<ModelID>|<ModelID>|<ZoneName>,<Index>,...|...`.

MS-7E62 (six variants `MS-7E62_1..6`), confirmed by this first-party data and matching the capture-based table in
`OpenRGBResearch/msi-b850/PROTOCOL_NOTES.md`:

| Zone | Index |
|---|---|
| JARGB_V2_1 / _2 / _3 | 0 / 1 / 2 |
| EZ Conn | 3 |
| IO COVER | 4 |
| JRGB1 | 9 |
| SELECT ALL | 11 (generic `Onboard1` slot, relabelled) |

- 262 boards in total. 135 use the same zone names as MS-7E62, which points to the same 0x50/0x51 Gen1 protocol (sampled
  MS-7E70 and MS-7E82: identical zone parameters, only the present zones differ). The other 127 (e.g. MS-7D14,
  `JRAINBOW1`) belong to the older 0x52 112/162/185-byte generation.
- Boards share USB `0DB0:0076`; they are told apart by the DMI board name, not the PID.

JARGB_V2-family model IDs (135):

```
MS-7D33, MS-7D40, MS-7D46, MS-7D67, MS-7D68, MS-7D69, MS-7D70, MS-7D71,
MS-7D73, MS-7D74, MS-7D75, MS-7D76, MS-7D77, MS-7D78, MS-7D79, MS-7D80,
MS-7D85, MS-7D86, MS-7D87, MS-7D89, MS-7D90, MS-7D91, MS-7D93, MS-7D94,
MS-7D96, MS-7D97, MS-7D98, MS-7D99, MS-7E00, MS-7E01, MS-7E03, MS-7E06,
MS-7E07, MS-7E09, MS-7E10, MS-7E11, MS-7E12, MS-7E13, MS-7E14, MS-7E16,
MS-7E17, MS-7E18, MS-7E19, MS-7E20, MS-7E21, MS-7E22, MS-7E23, MS-7E24,
MS-7E25, MS-7E26, MS-7E27, MS-7E28, MS-7E29, MS-7E30, MS-7E31, MS-7E32,
MS-7E33, MS-7E34, MS-7E36, MS-7E37, MS-7E39, MS-7E40, MS-7E41, MS-7E42,
MS-7E43, MS-7E45, MS-7E46, MS-7E47, MS-7E48, MS-7E49, MS-7E50, MS-7E51,
MS-7E53, MS-7E54, MS-7E56, MS-7E57, MS-7E58, MS-7E59, MS-7E61, MS-7E62,
MS-7E63, MS-7E64, MS-7E65, MS-7E66, MS-7E67, MS-7E68, MS-7E69, MS-7E70,
MS-7E71, MS-7E72, MS-7E73, MS-7E74, MS-7E75, MS-7E76, MS-7E77, MS-7E78,
MS-7E79, MS-7E80, MS-7E81, MS-7E82, MS-7E83, MS-7E84, MS-7E85, MS-7E86,
MS-7E87, MS-7E88, MS-7E89, MS-7E90, MS-7E91, MS-7E92, MS-7E93, MS-7E95,
MS-7E96, MS-7E97, MS-7E98, MS-7F01, MS-7F02, MS-7F04, MS-7F05, MS-7F06,
MS-7F07, MS-7F08, MS-7F09, MS-7F10, MS-7F12, MS-7F14, MS-7F15, MS-7F16,
MS-7F17, MS-7F18, MS-7F20, MS-7F21, MS-7F22, MS-7F23
```
