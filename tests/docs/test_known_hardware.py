import importlib.util
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("known_hardware", ROOT / "scripts/known_hardware.py")
known = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(known)


class KnownHardwareTest(unittest.TestCase):
    def test_shipped_list_matches_the_inventory(self):
        data = json.loads(known.OUTPUT.read_text(encoding="utf-8"))
        # CI has no OpenRGB tree: the USB part is rebuilt completely, graphics cards are checked by name and format.
        rebuilt, _ = known.build(known.registrations(), {}, data["source"].split()[1])
        self.assertEqual(rebuilt["usb"], data["usb"])
        self.assertEqual(rebuilt["source"], data["source"])
        names = {known.label(row) for row in known.registrations() if row["macro"] == "REGISTER_I2C_PCI_DETECTOR"}
        for key, models in data["pci"].items():
            self.assertRegex(key, r"^[0-9A-F]{4}:[0-9A-F]{4}/[0-9A-F]{4}:[0-9A-F]{4}$")
            self.assertLessEqual(set(models), names)
        self.assertEqual(data["pci"]["10DE:2C02/1458:4179"], ["Gigabyte GeForce RTX 5080 Aero OC"])  # the owner's card

    def test_shared_ids_keep_every_name_and_unknown_constants_are_reported(self):
        row = {"family": "XController", "macro": "REGISTER_HID_DETECTOR", "model": "A", "usb_id": "0001:0002", "arguments": ""}
        bridge = {**row, "family": "RealtekBridgeController", "usb_id": "0BDA:9210"}
        card = {"family": "G", "macro": "REGISTER_I2C_PCI_DETECTOR", "model": "Card", "usb_id": "",
                "arguments": '"Card" | Detect | VEN | DEV | SUB | 0x12 | 0x71'}
        rows = [row, {**row, "model": "B"}, {**row, "model": "a"}, {**row, "model": "", "usb_id": "0001:0003"}, card, bridge]
        data, unresolved = known.build(rows, {"VEN": 1, "DEV": 2, "SUB": 3}, "r")
        self.assertEqual(data["usb"], {"0001:0002": ["A", "B"], "0001:0003": ["X"]})
        self.assertEqual(data["pci"], {"0001:0002/0003:0012": ["Card"]})
        self.assertEqual(unresolved, [])
        self.assertEqual(known.build([card], {}, "r")[1], ["Card"])


if __name__ == "__main__":
    unittest.main()
