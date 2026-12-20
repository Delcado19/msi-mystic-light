"""Shipped component files: one naming scheme for names and file names (owner request 2026-12-20)."""
import hashlib
import json
from pathlib import Path
import re
import unittest

COMPONENTS = Path(__file__).resolve().parents[2] / "components"


class ComponentFilesTest(unittest.TestCase):
    def test_names_and_file_names(self):
        ids, names = set(), set()
        files = sorted(COMPONENTS.glob("*.json"))
        self.assertTrue(files)
        for path in files:
            with self.subTest(path.name):
                part = json.loads(path.read_text(encoding="utf-8"))
                name = part["name"]
                tag = hashlib.sha256(part["id"].encode()).hexdigest()[:8]
                safe = re.sub(r'[<>:"/\\|?*]', "_", name)
                self.assertRegex(path.name, r"^hardware\.[a-z]+(-[a-z]+)*\." + re.escape(f"{safe}.{tag}.json") + "$")
                # No " / " or " - " separators, "120mm", "Led" or "addresses"; a maker is named once.
                self.assertNotRegex(name, r" [/-] |\d(mm|MM)\b|\d MM\b|\bLed\b|addresses|\b(\w+) (\w+ )?\1\b")
                self.assertNotIn(part["id"], ids)
                self.assertNotIn(name.casefold(), names)
                ids.add(part["id"])
                names.add(name.casefold())


if __name__ == "__main__":
    unittest.main()
