"""Create the Linux package (tar.gz with installer) from a Release build. It runs on the build system's
distribution release or newer; the published one is built on Ubuntu 24.04 by .github/workflows/ci.yml."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile

PROGRAM = "msi_mystic_light"
MODULES = ("msi_gen1", "peripherals", "auxiliary", "asrock_polychrome", "hp_omen", "gigabyte_fusion2", "msi_mystic185",
           "asus_aura_usb")
# Qt plugins by path below the plugin directory; a missing pattern is an error unless listed in OPTIONAL.
PLUGINS = ("platforms/libqxcb.so", "platforms/libqwayland*.so", "platforms/libqoffscreen.so", "xcbglintegrations/*.so",
           "wayland-shell-integration/libxdg-shell.so", "wayland-graphics-integration-client/libqt-plugin-wayland-egl.so",
           "wayland-decoration-client/*.so", "platforminputcontexts/*.so", "imageformats/libqgif.so",
           "imageformats/libqjpeg.so", "imageformats/libqsvg.so", "imageformats/libqwebp.so")
OPTIONAL = ("imageformats/libqwebp.so", "wayland-decoration-client/*.so", "platforminputcontexts/*.so")
# Taken from the system: the C/C++ runtime and everything that must match the graphics driver, display server or desktop.
SYSTEM = re.compile(r"(ld-linux.*|linux-vdso|lib(c|m|dl|rt|pthread|resolv|stdc\+\+|gcc_s|GL|GLX|EGL|OpenGL|GLdispatch|gbm|drm"
                    r"|X11|X11-xcb|xcb|Xau|Xdmcp|wayland-.*|udev|systemd|dbus-1|fontconfig|freetype"
                    r"|(glib|gobject|gio|gmodule|gthread)-2\.0))\.so.*")

# install.sh --ram only. One adapter, the port findRamAdapter() in src/backends/I2cDevBus.cpp uses; not every i2c device.
RAM_RULE = ('# Lighting Studio: the logged-in user may use the SMBus port the RAM sits on (AMD boards).\n'
            'SUBSYSTEM=="i2c-dev", ATTR{name}=="SMBus PIIX4 adapter port 0 at *", TAG+="uaccess"\n')


def udev_rules(profiles) -> str:
    """Access for the logged-in user to exactly the HID devices that have a profile."""
    ids = set()
    for path in profiles:
        match = json.loads(path.read_text(encoding="utf-8"))["match"]
        if match.get("transport", "hid") == "hid":
            ids.add((match["vendorId"], match["productId"]))
    lines = ["# Lighting Studio: the logged-in user may open supported lighting controllers."]
    lines += [f'KERNEL=="hidraw*", ATTRS{{idVendor}}=="{vendor:04x}", ATTRS{{idProduct}}=="{product:04x}", TAG+="uaccess"'
              for vendor, product in sorted(ids)]
    return "\n".join(lines) + "\n"


def plugin_folder(plugins: Path, libs: Path) -> str:
    """Qt's plugins look for the Qt libraries relative to themselves, so lib/ and the plugins keep Qt's own layout
    (qt.io: ../plugins, Arch: qt6/plugins). Otherwise they load the system's Qt, and no window opens."""
    return os.path.normpath(os.path.join("lib", os.path.relpath(plugins, libs))).replace(os.sep, "/") + "/"


def needed(binary) -> dict:
    """Library name -> file, all levels, as the loader resolves them."""
    found = {}
    for line in subprocess.run(["ldd", str(binary)], check=True, capture_output=True, text=True).stdout.splitlines():
        if "not found" in line:
            raise FileNotFoundError(f"{line.split()[0]}, needed by {binary}")
        if "=>" in line:
            found[line.split()[0].rsplit("/", 1)[-1]] = Path(line.split("=>")[1].split()[0])
    return found


def libraries(binaries) -> dict:
    """Library name -> file for everything the binaries need that the system does not have to provide."""
    found = {}
    for binary in binaries:
        found.update(needed(binary))
    system = {name for name in found if SYSTEM.fullmatch(name)}
    # What a system library needs comes from the system too: an older copy in lib/ would be loaded in its place.
    for name in list(system):
        system.update(needed(found[name]))
    return {name: path for name, path in found.items() if name not in system}


def license_files(bundled: dict) -> tuple:
    """(files, package list) with the license texts of the bundled libraries, from the Debian/Ubuntu package database."""
    if not shutil.which("dpkg-query"):
        print("WARNING: no license texts for lib/ (needs Debian or Ubuntu). Do not publish this package.")
        return {}, None
    files, versions = {}, set()
    for name, path in bundled.items():
        if name.startswith("libQt6"):
            continue  # LGPL-3.0, already in third_party/licenses
        real = str(path.resolve())
        # Older packages still register /lib/... although /lib is a link to /usr/lib.
        for candidate in (real, real.removeprefix("/usr")):
            owner = subprocess.run(["dpkg-query", "-S", candidate], capture_output=True, text=True)
            if owner.returncode == 0:
                owned = owner.stdout.split(": ")[0].split(",")[0]
                versions.add(subprocess.run(["dpkg-query", "-W", owned], check=True, capture_output=True, text=True).stdout)
                text = Path("/usr/share/doc", owned.split(":")[0], "copyright")
                break
        else:
            # Qt's own binaries bring their ICU; the distribution's copy has the same license.
            text = next(iter(sorted(Path("/usr/share/doc").glob("libicu*/copyright"))), None) if name.startswith("libicu") else None
        if text is None or not text.is_file():
            raise FileNotFoundError(f"License text for {name} ({path})")
        files[f"third_party/licenses/linux/{text.parent.name}.txt"] = text
    for text in Path("/usr/share/common-licenses").iterdir():  # The copyright files refer to these.
        files[f"third_party/licenses/linux/common-licenses/{text.name}"] = text
    return files, "Ubuntu/Debian packages the libraries in lib/ come from (sources: the distribution's archive):\n" + "".join(sorted(versions))


def package(root: Path, runtime: Path, plugins: Path, libs: Path, archive: Path) -> None:
    folder_in_package = plugin_folder(plugins, libs)
    files = {PROGRAM: runtime / PROGRAM}
    files.update({f"modules/lib{name}_module.so": runtime / f"modules/lib{name}_module.so" for name in MODULES})
    for pattern in PLUGINS:
        matches = sorted(plugins.glob(pattern))
        if not matches and pattern not in OPTIONAL:
            raise FileNotFoundError(plugins / pattern)
        if not matches:
            print("Not in the package (no such Qt plugin here):", pattern)
        files.update({folder_in_package + path.relative_to(plugins).as_posix(): path for path in matches})
    for path in files.values():
        if not path.is_file():
            raise FileNotFoundError(path)
    bundled = libraries(list(files.values()))
    files.update({"lib/" + name: path for name, path in bundled.items()})
    licenses, sources = license_files(bundled)
    files.update(licenses)
    for name in ("LICENSE", "THIRD_PARTY_NOTICES.md", "installer/install.sh", "installer/uninstall.sh"):
        files[name] = root / name
    files["README.txt"] = root / "installer/README-linux.txt"
    files["installer/msi_mystic_light.desktop"] = root / "installer/msi_mystic_light.desktop"
    files["installer/lighting-studio.png"] = root / "assets/branding/lighting-studio.png"
    # Source catalogs, as in package_release.py: a reused build folder can hold stale profiles.
    for folder, pattern in (("profiles", "*.json"), ("components", "*.json"), ("third_party/licenses", "*")):
        entries = [path for path in (root / folder).rglob(pattern) if path.is_file()]
        if not entries:
            raise ValueError(f"Missing release inputs: {folder}")
        files.update({path.relative_to(root).as_posix(): path for path in entries})
    generated = {"qt.conf": f"[Paths]\nPrefix=.\nPlugins={folder_in_package.rstrip('/')}\n",
                 "installer/60-lighting-studio.rules": udev_rules(sorted((root / "profiles").rglob("*.json"))),
                 "installer/60-lighting-studio-ram.rules": RAM_RULE}
    if sources:
        generated["third_party/licenses/linux/PACKAGES.txt"] = sources
    archive.parent.mkdir(parents=True, exist_ok=True)
    work = archive.with_suffix(".parts")
    work.mkdir(exist_ok=True)
    for name, text in generated.items():
        files[name] = work / Path(name).name
        files[name].write_text(text, encoding="utf-8")
    temporary = archive.with_suffix(".tmp")  # A failed write must not replace the previous package.

    def anonymous(info):
        info.uid = info.gid = 0
        info.uname = info.gname = "root"
        return info
    with tarfile.open(temporary, "w:gz", dereference=True) as output:
        for name, path in sorted(files.items()):
            output.add(path, "LightingStudio/" + name, filter=anonymous)
    temporary.replace(archive)
    for name in generated:
        files[name].unlink()
    work.rmdir()


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, default=root / "build/linux-release/Release")
    parser.add_argument("--archive", type=Path, default=root / "build/dist/LightingStudio-linux-x86_64.tar.gz")
    args = parser.parse_args()
    plugins, libs = (Path(subprocess.run(["qmake6", "-query", key], check=True, capture_output=True, text=True).stdout.strip())
                     for key in ("QT_INSTALL_PLUGINS", "QT_INSTALL_LIBS"))
    package(root, args.runtime, plugins, libs, args.archive)
    print(args.archive)
