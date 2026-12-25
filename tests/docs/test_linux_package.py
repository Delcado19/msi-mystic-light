import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("linux_release", ROOT / "scripts/package_linux.py")
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)


class LinuxPackageTest(unittest.TestCase):
    def test_modules_match_the_windows_package(self):
        source = (ROOT / "scripts/package_release.py").read_text(encoding="utf-8")
        self.assertEqual(set(release.MODULES), set(re.findall(r'"modules/([a-z0-9_]+)_module\.dll"', source)))

    def test_udev_rules_cover_exactly_the_hid_profiles(self):
        rules = release.udev_rules(sorted((ROOT / "profiles").rglob("*.json")))
        self.assertIn('ATTRS{idVendor}=="1e7d", ATTRS{idProduct}=="2e27"', rules)  # Roccat Kone
        self.assertNotIn('"05f6"', rules)  # AGON monitor: WinUSB, no hidraw device
        self.assertNotIn('"10de"', rules)  # graphics card
        self.assertEqual(rules.count("KERNEL=="), rules.count('TAG+="uaccess"'))

    def test_ram_rule_opens_the_adapter_the_program_uses(self):
        name = re.search(r'ATTR\{name\}=="([^"*]+)\*"', release.RAM_RULE).group(1)
        self.assertIn(f'startsWith("{name}")', (ROOT / "src/backends/I2cDevBus.cpp").read_text(encoding="utf-8"))

    def test_plugins_keep_their_place_relative_to_the_qt_libraries(self):
        self.assertEqual(release.plugin_folder(Path("/opt/Qt/gcc_64/plugins"), Path("/opt/Qt/gcc_64/lib")), "plugins/")
        self.assertEqual(release.plugin_folder(Path("/usr/lib/qt6/plugins"), Path("/usr/lib")), "lib/qt6/plugins/")

    @unittest.skipUnless(os.name == "posix" and os.getuid() != 0, "POSIX user installer")
    def test_install_update_and_uninstall(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder) / "my home"
            source = Path(folder) / "LightingStudio"
            (source / "installer").mkdir(parents=True)
            for name in ("install.sh", "uninstall.sh", "msi_mystic_light.desktop"):
                shutil.copy(ROOT / "installer" / name, source / "installer" / name)
            (source / "installer/lighting-studio.png").write_bytes(b"icon")
            (source / "msi_mystic_light").write_text("#!/bin/sh\n")
            (source / "msi_mystic_light").chmod(0o755)
            data = home / ".local/share"
            own = data / "Lighting Studio/Editor/recovery.lighting.json"
            own.parent.mkdir(parents=True)
            own.write_text("project")
            env = {"HOME": str(home), "PATH": os.environ["PATH"]}

            def run(script):
                return subprocess.run(["sh", str(script), "--no-udev"], env=env, capture_output=True, text=True)
            target = data / "lighting-studio"
            target.mkdir()
            (target / "foreign").write_text("not ours")
            self.assertNotEqual(run(source / "installer/install.sh").returncode, 0)
            self.assertTrue((target / "foreign").exists())
            shutil.rmtree(target)
            self.assertEqual(run(source / "installer/install.sh").returncode, 0)
            (target / "stale").write_text("from the old version")
            self.assertEqual(run(source / "installer/install.sh").returncode, 0)
            self.assertFalse((target / "stale").exists())
            entry = data / "applications/msi_mystic_light.desktop"
            self.assertIn(f'Exec="{target}/msi_mystic_light"\n', entry.read_text())
            self.assertEqual(run(target / "installer/uninstall.sh").returncode, 0)
            self.assertFalse(target.exists() or entry.exists())
            self.assertEqual(own.read_text(), "project")
