"""Static motherboard source index. Never imports, evaluates or runs reference code.

Unknown is deliberate: a source label is not an SMBIOS identity, a capacity is
not a detected LED count, and a registration is not a physical motherboard.
Only files below --output are written. No Git, network or device API is used.
"""
import argparse
import csv
import hashlib
import json
from collections import Counter
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
OPENRGB = ROOT.parent / "OpenRGB/OpenRGB"
SIGNAL = Path.home() / "AppData/Local/VortxEngine/app-2.5.86/Signal-x64/Plugins"
TOKEN = re.compile(r'''/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|`(?:\\.|[^`\\])*`''', re.S)
STRING = re.compile(r'''"((?:\\.|[^"\\])*)"|'((?:\\.|[^'\\])*)' ''', re.X)
FIELDS = ["vendor", "boardModel", "transport", "VID", "PID", "usage page", "usage", "interface",
          "controller family", "OpenRGB file:line", "SignalRGB file:line", "zones/headers with addresses",
          "LED counts per source", "reads needed for discovery", "writes to flash possible in normal use",
          "conflicts", "implementable now", "license of the source file", "entry kind", "identity evidence",
          "registration label", "status"]


def clean(text):
    # Preserve offsets, strings and line numbers; comments cannot create entries.
    return TOKEN.sub(lambda m: re.sub(r"[^\n]", " ", m[0]) if m[0].startswith(("//", "/*")) else m[0], text)


def line(text, offset):
    return text.count("\n", 0, offset) + 1


def split(text):
    """Split comma-separated data with nested delimiters and quoted commas."""
    result, start, depth, pos = [], 0, 0, 0
    while pos < len(text):
        quoted = TOKEN.match(text, pos)
        if quoted:
            pos = quoted.end()
            continue
        char = text[pos]
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
        elif char == "," and depth == 0:
            result.append(text[start:pos].strip())
            start = pos + 1
        pos += 1
    result.append(text[start:].strip())
    return [item for item in result if item]


def end_group(text, start):
    closing = {"{": "}", "[": "]", "(": ")"}
    stack, pos = [], start
    while pos < len(text):
        quoted = TOKEN.match(text, pos)
        if quoted:
            pos = quoted.end()
            continue
        char = text[pos]
        if char in closing:
            stack.append(closing[char])
        elif stack and char == stack[-1]:
            stack.pop()
            if not stack:
                return pos + 1
        pos += 1
    raise ValueError(f"Unterminated group at offset {start}")


def number(token, definitions):
    token = token.strip()
    if re.fullmatch(r"(?:0[xX][0-9a-fA-F]+|\d+)[uUlL]*", token):
        return int(re.sub(r"[uUlL]+$", "", token), 16 if token.lower().startswith("0x") else 10)
    values = definitions.get(token, set())
    return next(iter(values)) if len(values) == 1 else None


def hx(value):
    return f"0x{value:04X}" if value is not None else "Unknown"


def defs(text):
    result = {}
    for m in re.finditer(r"(?:#define\s+|\b)([A-Z][A-Z0-9_]+)\s*(?:=\s*|\s+)(0x[\da-fA-F]+|\d+)\b", clean(text)):
        result.setdefault(m[1], set()).add(number(m[2], {}))
    return result


def license_of(text):
    match = re.search(r"SPDX-License-Identifier:\s*([\w.+-]+)", text)
    return match[1] if match else "Unknown (no file SPDX identifier)"


def export(text, name):
    match = re.search(r"export\s+function\s+" + name + r"\s*\([^)]*\)\s*\{\s*return\s+([^;\n}]+)", clean(text))
    return match[1].strip() if match else "Unknown"


def boardlike(value):
    return bool(re.search(r"(?:\b[ABHXZQW]\d{2,3}|\bTRX\d|\bWRX\d|\bN[57] |\bROG |\bPRIME |\bPROART |\bTUF |\bMEG |\bMPG |\bMAG |\(MS-)", value, re.I))


def facts(fragment):
    """Export scalar hardware metadata only, never source code or comments."""
    values = []
    for m in re.finditer(r'''(?:["']([^"'\n]+)["']|\b([A-Za-z_$][\w$]*|0x[\da-fA-F]+))\s*:\s*(0x[\da-fA-F]+|\d+|true|false|"[^"\n]*"|'[^'\n]*')''', clean(fragment)):
        key, value = m[1] or m[2], m[3]
        if re.search(r"led|zone|header|channel|count|name|address|connector|port|mcu|model|rgb|pipe|corsair|^0x", key, re.I):
            values.append(f"{key}={value.strip(chr(34) + chr(39))}")
    return "; ".join(values) or "Unknown (runtime/configuration-derived)"


def row(vendor, family, source, ref, model="Unknown [controller registration; no board string]", kind="controller registration"):
    result = {key: "Unknown" for key in FIELDS}
    result.update({"vendor": vendor, "boardModel": model, "controller family": family,
                   "OpenRGB file:line": "other: none", "SignalRGB file:line": "other: none",
                   "entry kind": kind, "registration label": "none", "identity evidence": "Unknown; no profile authorized",
                   "conflicts": "Unknown; compare exact identity before enabling any channel",
                   "implementable now": "blocked: exact SMBIOS manufacturer/model and protocol qualification required",
                   "writes to flash possible in normal use": "unknown; no proof of volatile-only normal path",
                   "status": "inventory only; existing implementations: implemented, not hardware-tested"})
    result[source + " file:line"] = ref
    if source == "SignalRGB":
        result["license of the source file"] = "No license found/supplied; facts only; no code reuse"
    return result


def family_vendor(family):
    for prefix, vendor in (("ASRock", "ASRock"), ("Asus", "ASUS"), ("ENE", "ASUS / ENE"),
                           ("MSI", "MSI"), ("Gigabyte", "Gigabyte"), ("JGINYUE", "JGINYUE"),
                           ("HP", "HP"), ("Lenovo", "Lenovo"), ("Framework", "Framework"),
                           ("EVGA", "EVGA"), ("NZXT", "NZXT")):
        if family.startswith(prefix):
            return vendor
    return "Unknown"


def transport(text, family):
    if "SuperIO" in family or family == "MSIRGBController":
        return "SuperIO"
    if "SMBus" in family:
        return "SMBus"
    methods = []
    if re.search(r"hid_send_feature_report|device\.send_report", text):
        methods.append("HID feature")
    if re.search(r"hid_write\s*\(|device\.write\s*\(", text):
        methods.append("HID output")
    return " / ".join(methods) or "other"


def registration_entries(path, text):
    source = clean(text)
    for m in re.finditer(r"\b(REGISTER_[A-Z0-9_]*DETECTOR[A-Z0-9_]*)\s*\(", source):
        start = m.end() - 1
        end = end_group(source, start)
        yield m[1], split(source[start + 1:end - 1]), line(text, m.start())


def read_tree(root, suffixes):
    return {p.relative_to(root).as_posix(): p.read_text(encoding="utf-8-sig")
            for p in sorted(root.rglob("*")) if p.is_file() and p.suffix.lower() in suffixes}


def build(openrgb, signal):
    org = read_tree(openrgb / "Controllers", {".cpp", ".h"})
    sig = read_tree(signal, {".js", ".ts", ".json"})
    families = {p.split("/")[0] for p, t in org.items() if "DEVICE_TYPE_MOTHERBOARD" in clean(t)} - {"DebugController"}
    families.add("NZXTHue2Controller")  # Motherboard registrations use LEDSTRIP in this shared family.
    rows, audit, manifests = [], [], []
    by_family = {f: {p: t for p, t in org.items() if p.startswith(f + "/")} for f in families}
    for family, files in sorted(by_family.items()):
        combined = "\n".join(files.values())
        definitions = defs(combined)
        regs = []
        for path, text in files.items():
            for macro, args, lineno in registration_entries(path, text):
                # Mixed families: only the motherboard detector callbacks/registrations.
                if family == "AsusAuraUSBController" and ("/AsusAuraUSBController/" not in "/" + path or not any(x in args[1] for x in ("Motherboards", "Addressable"))):
                    continue
                if family == "ENESMBusController" and "Motherboard" not in args[1]:
                    continue
                if family == "NZXTHue2Controller" and "MOTHERBOARD" not in " ".join(args).upper():
                    continue
                if family == "ASRockSMBusController" and "GPUSMBus" in path:
                    continue
                ref = f"Controllers/{path}:{lineno}"
                r = row(family_vendor(family), family, "OpenRGB", ref)
                r["transport"] = transport(combined, family)
                r["registration label"] = args[0].strip('"')
                r["license of the source file"] = license_of(text)
                r["identity evidence"] = "Unknown SMBIOS model; registration label is not a board selector"
                if "HID" in macro:
                    r["VID"], r["PID"] = (hx(number(arg, definitions)) for arg in args[2:4])
                    r["entry kind"] = "PID-only registration (no SMBIOS board string)"
                    suffix = macro.split("DETECTOR", 1)[1].lstrip("_")
                    selectors = {"I": "interface", "P": "usage page", "U": "usage"}
                    for letter, arg in zip(suffix, args[4:]):
                        if letter in selectors:
                            value = number(arg, definitions)
                            r[selectors[letter]] = str(value) if letter == "I" and value is not None else hx(value)
                before = clean(text)[:text.find("REGISTER_", max(0, text.find(ref.rsplit(":", 1)[-1]))) ] if False else clean(text)[:sum(len(x) + 1 for x in text.splitlines()[:lineno - 1])]
                if "#ifdef ENABLE_UNTESTED_MYSTIC_LIGHT" in before and before.rfind("#ifdef ENABLE_UNTESTED_MYSTIC_LIGHT") > before.rfind("#endif"):
                    r["conflicts"] = "Disabled by ENABLE_UNTESTED_MYSTIC_LIGHT guard; source warns of historical controller bricking"
                regs.append(r)
        rows.extend(regs)
        audit.append({"source": "OpenRGB", "unit": family, "registrations": len(regs), "board_entries": 0, "rows_before_merge": len(regs)})

        # Explicit DMI tables. Preserve MSI's source-added vendor prefix and
        # partial SuperIO selectors rather than inventing full SMBIOS strings.
        for path, text in files.items():
            source = clean(text)
            for m in re.finditer(r"\b(board_names|compatible_devices)\s*\[\s*\]\s*=\s*\{", source):
                start = m.end() - 1
                fragment = source[start:end_group(source, start)]
                for s in STRING.finditer(fragment):
                    model = s[1] if s[1] is not None else s[2]
                    r = row(family_vendor(family), family, "OpenRGB", f"Controllers/{path}:{line(text, start + s.start())}", model, "named table entry")
                    r["transport"] = transport(combined, family)
                    r["license of the source file"] = license_of(text)
                    r["identity evidence"] = "DMI substring selector; full SMBIOS model Unknown" if m[1] == "compatible_devices" else "Source compares MSI-prefixed DMI model; raw SMBIOS value is source string without leading MSI space; manufacturer Unknown"
                    rows.append(r)
                    audit[-1]["board_entries"] += 1
                    audit[-1]["rows_before_merge"] += 1

        # Gigabyte's layout records are chip-reported model names, not DMI.
        for path, text in files.items():
            if not path.endswith("GigabyteFusion2USB_Devices.cpp"):
                continue
            source = clean(text)
            objects = {}
            for m in re.finditer(r"\b(gb_fusion2_device|gb_fusion2_layout|gb_fusion2_zone)\s+(\w+)\s*=\s*\{", source):
                start = m.end() - 1
                objects[m[2]] = (m[1], split(source[start + 1:end_group(source, start) - 1]), line(text, m.start()))
            for name, (kind, values, lineno) in objects.items():
                if kind != "gb_fusion2_device":
                    continue
                model = values[3].strip('"')
                r = row("Gigabyte", family, "OpenRGB", f"Controllers/{path}:{lineno}", model,
                        "generic layout (not a board)" if model.startswith("GENERIC") or model == "GC-USB" else "chip model table entry")
                r["transport"] = "HID feature"
                r["controller family"] = family + " MCU" + values[2]
                r["license of the source file"] = license_of(text)
                r["identity evidence"] = "Chip-reported model string; SMBIOS equivalence Unknown; layout ID " + values[1]
                zones = []
                layout = objects[values[0].lstrip("&")][1]
                for item in layout:
                    if item == "nullptr":
                        continue
                    _, z, zl = objects[item.lstrip("&")]
                    zones.append(f"{z[3].strip(chr(34))}: index {z[0]}={hx(number(z[0], definitions))}; min {z[1]}={number(z[1], definitions)}; max {z[2]}={number(z[2], definitions)} (Controllers/{path}:{zl})")
                r["zones/headers with addresses"] = " | ".join(zones)
                r["LED counts per source"] = "OpenRGB: per-zone min/max in zones column (capacity, not attached count); SignalRGB: Unknown"
                rows.append(r)
                audit[-1]["board_entries"] += 1
                audit[-1]["rows_before_merge"] += 1

    # SignalRGB: select actual motherboard DeviceType exports, plus its mixed
    # ASUS library (board facts only). Never import a plugin or copy its logic.
    for path, text in sorted(sig.items()):
        if not path.endswith((".js", ".ts")):
            continue
        if export(text, "DeviceType").strip('"\'').lower() != "motherboard" and path != "Asus/ASUS_Multidevice_Controller.js":
            continue
        source = clean(text)
        vendor = {"Msi": "MSI", "Asus": "ASUS", "AsRock": "ASRock", "GigaByte": "Gigabyte", "Nzxt": "NZXT"}.get(path.split("/")[0], path.split("/")[0])
        family = {"MSI": "MSIMotherboardController", "ASUS": "AsusAuraUSBController", "ASRock": "ASRockPolychromeUSBController", "Gigabyte": "GigabyteRGBFusion2USBController", "NZXT": "NZXTHue2Controller"}.get(vendor, "Unknown")
        if export(text, "Type").strip('"\'').upper() == "SMBUS":
            family = "ENESMBusController"
        vid = number(export(text, "VendorId"), {})
        pexpr = export(text, "ProductId")
        pids = [number(x, {}) for x in split(pexpr[1:-1])] if pexpr.startswith("[") else [number(pexpr, {})]
        # Explicit scalar PID maps: one registration per numeric key; duplicates
        # in separate tables are counted as table facts, not extra USB endpoints.
        if "Object.keys" in pexpr:
            map_name = re.search(r"\.([A-Za-z]+)\)", pexpr)[1]
            pids = []
            for m in re.finditer(r"(?:this\.)?" + map_name + r"\s*=\s*\{", source):
                start = m.end() - 1
                fragment = source[start:end_group(source, start)]
                pids.extend(int(x, 16) for x in re.findall(r"(?m)^\s*(0x[\da-fA-F]+)\s*:", fragment))
            pids = sorted(set(pids)) or [None]
        count = {"source": "SignalRGB", "unit": path, "registrations": len(pids), "board_entries": 0, "rows_before_merge": 0}

        def signal_row(model, offset, fragment, kind, pid=None):
            r = row(vendor, family, "SignalRGB", f"Plugins/{path}:{line(text, offset)}", model, kind)
            r["transport"] = "SMBus" if family == "ENESMBusController" else transport(text, family)
            r["VID"] = hx(vid)
            r["PID"] = hx(pid) if pid is not None else " | ".join(hx(p) for p in pids)
            r["registration label"] = export(text, "Name").strip('"\'')
            r["zones/headers with addresses"] = "SignalRGB metadata: " + facts(fragment)
            r["LED counts per source"] = "OpenRGB: Unknown; SignalRGB: " + facts(fragment)
            for field, regex in (("interface", r"endpoint\.interface\s*===?\s*(-?\d+)"), ("usage page", r"endpoint\.usagePage\s*===?\s*(0x[\da-fA-F]+|\d+)"), ("usage", r"endpoint\.usage\s*===?\s*(0x[\da-fA-F]+|\d+)")):
                values = re.findall(regex, source)
                if values:
                    r[field] = " | ".join(dict.fromkeys(values))
            r["identity evidence"] = "Source board-model key; SMBIOS manufacturer exact string Unknown"
            return r

        for pid in pids:
            r = signal_row("Unknown [PID-only registration; no board string]", 0, "", "PID-only registration (no SMBIOS board string)", pid)
            if pid is None:
                r["entry kind"] = "SMBus detector (no USB registration)" if family == "ENESMBusController" else "unresolved registration"
            rows.append(r)
            count["rows_before_merge"] += 1

        # Named object keys are exact strings; numeric keys remain PID-only.
        for m in re.finditer(r'''(?:"([^"\n]+)"|'([^'\n]+)')\s*:\s*\{''', source):
            model = m[1] or m[2]
            if not boardlike(model):
                continue
            start = m.end() - 1
            fragment = source[start:end_group(source, start)]
            rows.append(signal_row(model, m.start(), fragment, "named board table entry"))
            count["board_entries"] += 1
            count["rows_before_merge"] += 1
        # NZXT PID-to-name facts are scalar values, not named object keys.
        if vendor == "NZXT":
            for m in re.finditer(r'''(0x[\da-fA-F]+)\s*:\s*["'](N[57] [^"'\n]+)["']''', source):
                rows.append(signal_row(m[2], m.start(), "", "PID marketing model (SMBIOS Unknown)", int(m[1], 16)))
                count["board_entries"] += 1
                count["rows_before_merge"] += 1
        # Numeric MSI Library entries contain per-PID counts but no exact board
        # model. Attach those facts to their PID registration instead of guessing
        # a model from a comment.
        for m in re.finditer(r"(?m)^\s*(0x[\da-fA-F]+)\s*:\s*\{", source):
            pid = int(m[1], 16)
            if pid not in pids:
                continue
            start = m.end() - 1
            fragment = source[start:end_group(source, start)]
            for r in rows:
                if r["SignalRGB file:line"] == f"Plugins/{path}:1" and r["PID"] == hx(pid):
                    r["SignalRGB file:line"] += f" | Plugins/{path}:{line(text, m.start())}"
                    r["zones/headers with addresses"] = "SignalRGB metadata: " + facts(fragment)
                    r["LED counts per source"] = "OpenRGB: Unknown; SignalRGB: " + facts(fragment)
        audit.append(count)

    # No fuzzy identity merging: two equal display names with different source
    # identity semantics must not silently become one qualified board.
    for r in rows:
        if r["transport"] == "SMBus":
            r["implementable now"] = "needs SMBus broker"
            r["reads needed for discovery"] = "Chip identity/firmware and topology; reference detection also writes register selectors/probes; do not port discovery writes"
        elif r["transport"] == "SuperIO":
            r["implementable now"] = "needs SuperIO"
            r["reads needed for discovery"] = "DMI plus SuperIO chip ID via configuration-port writes; prohibited during discovery"
        elif r["transport"].startswith("HID"):
            r["reads needed for discovery"] = "Unknown; inspect family read-back and initialization before port; no discovery writes permitted"
        if r["controller family"].startswith("MSIMotherboard"):
            r["reads needed for discovery"] = "OpenRGB: feature 0x50, 0x52; fallback 0x51 send is a WRITE and must be omitted; SignalRGB: protocol/config reads; exact family not implied by PID"
        if r["vendor"] == "ASRock" and "USB" in r["controller family"]:
            r["writes to flash possible in normal use"] = "yes; OpenRGB RGBController_ASRockPolychromeUSB.cpp SaveMode documentation: saves with each update; volatile streaming persistence Unknown"
            r["implementable now"] = "blocked: flash-on-update and config response offset conflict; omit affected channels"
    for source_name, files in (("OpenRGB", org), ("SignalRGB", sig)):
        for path, text in sorted(files.items()):
            manifests.append({"source": source_name, "file": ("Controllers/" if source_name == "OpenRGB" else "Plugins/") + path,
                              "lines": len(text.splitlines()), "sha256_utf8_lf": hashlib.sha256(text.encode("utf-8")).hexdigest()})
    return rows, audit, manifests


def write(output, rows, audit, manifests):
    output.mkdir(parents=True, exist_ok=True)
    with (output / "motherboards-all.csv").open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, FIELDS)
        writer.writeheader()
        writer.writerows(rows)
    (output / "motherboards-source-audit.json").write_text(json.dumps({"sources": audit, "files": manifests}, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"rows": len(rows), "vendors": dict(Counter(r["vendor"] for r in rows)),
                      "families": dict(Counter(r["controller family"] for r in rows)), "source_units": audit}, indent=2))


def self_check():
    assert split('"a,b", fn(1,2), {3,4}') == ['"a,b"', 'fn(1,2)', '{3,4}']
    assert end_group('{"}": {"x":1}} rest', 0) == 14
    assert clean('// fake\n"// real"') == '       \n"// real"'
    assert number("AMBIGUOUS", {"AMBIGUOUS": {1, 2}}) is None
    assert list(registration_entries("", '// REGISTER_HID_DETECTOR("fake", f, 1, 2);')) == []


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--openrgb", type=Path, default=OPENRGB)
    parser.add_argument("--signalrgb", type=Path, default=SIGNAL)
    parser.add_argument("--output", type=Path, default=ROOT / "docs/hardware-inventory")
    args = parser.parse_args()
    self_check()
    write(args.output, *build(args.openrgb, args.signalrgb))
