"""Keep the documentation from rotting silently (owner request 2026-12-07).

Fails when a doc link points nowhere, a current doc is missing from the README index, an archived doc lacks its
"not authoritative" marker, or HARDWARE_MODULES.md and the shipped modules disagree about which modules exist.
"""
import json
import re
import subprocess
import sys
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
ARCHIVE_MARKER = "**Archived research.**"
MODULE_ID = re.compile(r"`([a-z0-9]+\.[a-z0-9.-]+)`")


def tracked_markdown():
    names = subprocess.check_output(["git", "ls-files", "*.md"], cwd=ROOT, text=True).split()
    # Vendored third-party trees keep their own docs.
    return [ROOT / n for n in names if not n.startswith("third_party/")]


class DocsConsistencyTest(unittest.TestCase):
    def test_relative_links_resolve(self):
        broken = []
        for doc in tracked_markdown():
            text = doc.read_text(encoding="utf-8")
            for target in re.findall(r"\]\(([^)\s#]+)", text):
                if not target.startswith(("http://", "https://", "mailto:")) and not (doc.parent / target).exists():
                    broken.append(f"{doc.relative_to(ROOT)} -> {target}")
            # Backticked doc names are resolved against the file's folder, the repo root and docs/. A path whose first
            # folder exists nowhere here names a sibling repository (e.g. OpenRGBResearch/...) and is skipped.
            for name in re.findall(r"`((?:[\w.-]+/)*[A-Z][A-Z0-9_-]+\.md)`", text):
                first = name.split("/")[0]
                if "/" in name and first not in ("..", ".") and not any(
                        (base / first).exists() for base in (doc.parent, ROOT, ROOT / "docs")):
                    continue
                if not any((base / name).exists() for base in (doc.parent, ROOT, ROOT / "docs")):
                    broken.append(f"{doc.relative_to(ROOT)} -> `{name}`")
        # CONTINUE.md plan B names a file that would only be created by that plan.
        broken = [b for b in broken if b != "CONTINUE.md -> `docs/COMPATIBILITY.md`"]
        self.assertEqual(broken, [])

    def test_every_current_doc_is_indexed_in_readme(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        missing = [p.name for p in sorted((ROOT / "docs").glob("*.md")) if f"docs/{p.name}" not in readme]
        self.assertEqual(missing, [])

    def test_archived_docs_carry_the_marker(self):
        unmarked = [p.name for p in sorted((ROOT / "docs/archive").glob("*.md"))
                    if ARCHIVE_MARKER not in "\n".join(p.read_text(encoding="utf-8").splitlines()[:6])]
        self.assertEqual(unmarked, [])

    def test_module_table_matches_shipped_modules(self):
        shipped = {json.loads(p.read_text(encoding="utf-8"))["id"] for p in (ROOT / "modules").glob("*/module.json")}
        text = (ROOT / "docs/HARDWARE_MODULES.md").read_text(encoding="utf-8")
        section = text.split("## Modules", 1)[1].split("\n## ", 1)[0]
        table = {MODULE_ID.search(line).group(1) for line in section.splitlines()
                 if line.startswith("| `") and MODULE_ID.search(line)}
        self.assertEqual(table, shipped)

    def test_device_status_tables_are_generated_from_profiles(self):
        # README and CONTINUE device tables come from profiles/*.json hardwareStatus (scripts/hardware_status.py).
        self.assertEqual(subprocess.call([sys.executable, str(ROOT / "scripts/hardware_status.py"), "--check"],
                                         cwd=ROOT), 0)

    def test_profile_driver_ids_are_documented(self):
        text = (ROOT / "docs/HARDWARE_MODULES.md").read_text(encoding="utf-8")
        ids = {json.loads(p.read_text(encoding="utf-8")).get("driverId") for p in (ROOT / "profiles").rglob("*.json")}
        self.assertEqual({i for i in ids if i and f"`{i}`" not in text}, set())


if __name__ == "__main__":
    unittest.main()
