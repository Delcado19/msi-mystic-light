"""Build assets/reference/known-hardware.json: USB and graphics card IDs that OpenRGB lists, for "Missing a device?".

Input: docs/hardware-inventory/openrgb-registrations.csv and pci_ids.h of the pinned OpenRGB tree (graphics cards are
registered there by constant name). Names and IDs only, no OpenRGB code. An ID never proves the model.
"""
import argparse
import csv
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
INVENTORY = ROOT / "docs/hardware-inventory"
OUTPUT = ROOT / "assets/reference/known-hardware.json"


# Bridge chips of SSD enclosures. OpenRGB asks each enclosure whether it has lighting; most have none, so the ID says nothing.
SKIPPED_FAMILIES = {"RealtekBridgeController", "RealtekARGBController"}


def label(row):
    # Five Gigabyte entries have no literal model; the family still says what it is.
    return row["model"].strip() or re.sub(r"Controllers?$", "", row["family"])


def pci_id(row, constants):
    """vendor:device/subvendor:subdevice, or None when a constant is not defined."""
    values = []
    for token in row["arguments"].split(" | ")[2:6]:
        if token in constants:
            values.append(constants[token])
        elif re.fullmatch(r"0x[0-9A-Fa-f]+", token):
            values.append(int(token, 16))
        else:
            return None
    return "{:04X}:{:04X}/{:04X}:{:04X}".format(*values) if len(values) == 4 else None


def build(rows, constants, revision):
    usb, pci, unresolved = {}, {}, []
    for row in rows:
        if row["family"] in SKIPPED_FAMILIES:
            continue
        if row["usb_id"]:
            target, key = usb, row["usb_id"]
        elif row["macro"] == "REGISTER_I2C_PCI_DETECTOR":
            target, key = pci, pci_id(row, constants)
            if key is None:
                unresolved.append(row["model"])
                continue
        else:
            continue
        names = target.setdefault(key, [])
        if label(row).casefold() not in (name.casefold() for name in names):
            names.append(label(row))
    return {"source": "OpenRGB " + revision, "usb": dict(sorted(usb.items())), "pci": dict(sorted(pci.items()))}, unresolved


def registrations():
    with (INVENTORY / "openrgb-registrations.csv").open(encoding="utf-8", newline="") as file:
        return list(csv.DictReader(file))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--openrgb", type=Path, default=ROOT / "build/research/openrgb")
    args = parser.parse_args()
    revision = json.loads((INVENTORY / "hardware-inventory.json").read_text(encoding="utf-8"))["sources"]["openrgb"]
    # The revision of the inventory, not the checkout's HEAD: both inputs must describe the same tree.
    header = subprocess.run(["git", "-C", str(args.openrgb), "show", revision + ":pci_ids/pci_ids.h"],
                            check=True, capture_output=True).stdout.decode("utf-8", errors="replace")
    constants = {match[1]: int(match[2], 16) for match in re.finditer(r"#define\s+(\w+)\s+(0x[0-9A-Fa-f]+)", header)}
    data, unresolved = build(registrations(), constants, revision)
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(json.dumps(data, ensure_ascii=False, indent=0) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(data['usb'])} USB IDs, {len(data['pci'])} graphics cards; not resolved: {unresolved}")


if __name__ == "__main__":
    main()
