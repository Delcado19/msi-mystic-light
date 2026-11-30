"""Tie the shipping profile set to the reviewed facts-only inventory, without vendor software."""
import csv
import json
import re
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


class MsiGen1InventoryTest(unittest.TestCase):
    def test_inventory_and_profiles_stay_in_sync(self):
        with (ROOT / "docs/hardware-inventory/msi-gen1-boards.csv").open(encoding="utf-8", newline="") as source:
            rows = list(csv.DictReader(source))
        self.assertEqual(len(rows), 83)  # 76 new-protocol models, 4 old-protocol models, 3 PID-only entries.
        implemented = [row for row in rows if row["profile file"]]
        self.assertEqual(len(implemented), 76)
        self.assertEqual({row["profile file"] for row in implemented},
                         {p.relative_to(ROOT).as_posix() for p in (ROOT / "profiles").glob("msi-*.json")})
        for row in implemented:
            with self.subTest(model=row["boardModel string"]):
                profile = json.loads((ROOT / row["profile file"]).read_text(encoding="utf-8"))
                self.assertEqual(profile["match"]["boardModel"], row["boardModel string"])
                if profile["id"] == "msi.mpg-b850-edge-ti-wifi":
                    self.assertEqual(row["status"], "existing, owner hardware-confirmed; unchanged from 7d45222")
                else:
                    self.assertEqual(row["status"], "implemented, not hardware-tested")
                signature = "; ".join(
                    f"{c['id']} zone={c['address']['zone']} maxLeds={c['maxLeds']} direct={str(c['direct']).lower()}"
                    + (" area=" + str(c['address']['area']) if "area" in c["address"] else "")
                    for c in profile["channels"])
                self.assertEqual(signature, row["retained channels"])
                included = {c["id"] for c in profile["channels"]}
                for omitted in re.findall(r"\b(?:JARGB\d+|JRGB\d+|JPIPE\d+|EZConnector|IOShield)\b",
                                          row["omitted channels"]):
                    self.assertNotIn(omitted, included, "An omitted channel must not also be shipped")
                owner = json.loads((ROOT / "profiles/msi-mpg-b850-edge-ti-wifi.json").read_text())
                classes = {c["id"]: c for c in owner["channels"]}
                classes["JRGB2"] = classes["JRGB1"]
                for channel in profile["channels"]:
                    # Reuse fixed counts and native modes only for qualified header classes.
                    self.assertIn(channel["id"], classes)
                    template = classes[channel["id"]]
                    self.assertEqual(channel.get("fixedLeds"), template.get("fixedLeds"))
                    self.assertEqual(channel["nativeModes"], template["nativeModes"])
                    self.assertEqual(channel["maxLeds"], template["maxLeds"])
        for row in rows:
            if not row["profile file"]:
                self.assertTrue(row["status"].startswith("not implemented:"))
                self.assertNotEqual(row["omitted channels"], "none")
