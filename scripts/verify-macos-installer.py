#!/usr/bin/env python3
"""Inspect an installer and extracted payloads without installing system files."""
import plistlib
import subprocess
import sys
import tempfile
from pathlib import Path
import xml.etree.ElementTree as ET


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True).stdout


def flatten(choices):
    for choice in choices:
        yield choice
        yield from flatten(choice.get("childItems", []))


def verify(package):
    with tempfile.TemporaryDirectory(prefix="GrooveStack-installer-check-") as work:
        root = Path(work) / "expanded"
        run("/usr/sbin/pkgutil", "--expand-full", str(package), str(root))
        choices = plistlib.loads(run("/usr/sbin/installer", "-showChoicesXML", "-pkg", str(package), "-target", "/").encode())
        formats = {c["choiceIdentifier"]: c for c in flatten(choices) if c["choiceIdentifier"] in {"au", "vst3"}}
        assert set(formats) == {"au", "vst3"}, "Both installer choices must be present"
        assert all(c["choiceIsSelected"] and c["choiceIsEnabled"] for c in formats.values()), "Both formats must be enabled and selected"
        assert len(list(root.glob("*.pkg"))) == 2, "Only AU and VST3 component packages expected"
        for fmt, bundle, location in [
            ("AU", "GrooveStack.component", "/Library/Audio/Plug-Ins/Components"),
            ("VST3", "GrooveStack.vst3", "/Library/Audio/Plug-Ins/VST3"),
        ]:
            component = root / f"GrooveStack-{fmt}.pkg"
            info = ET.parse(component / "PackageInfo").getroot()
            assert info.attrib["install-location"] == location, "Incorrect install location"
            assert info.attrib["identifier"] == f"audio.groovestack.installer.{fmt.lower()}"
            assert info.attrib["relocatable"] == "false", "Plugin destination must remain fixed"
            assert len(info.findall("upgrade-bundle/bundle")) == 1, "Upgrade metadata missing"
            assert not info.findall("relocate/bundle"), "Bundle relocation must be disabled"
            payload = component / "Payload"
            assert {p.name for p in payload.iterdir()} == {bundle}, "Unexpected payload files"
            plugin = payload / bundle
            with open(plugin / "Contents/Info.plist", "rb") as handle:
                metadata = plistlib.load(handle)
            assert metadata["CFBundleVersion"] == info.attrib["version"], "Bundle/receipt version mismatch"
            run("/usr/bin/lipo", str(plugin / "Contents/MacOS/GrooveStack"), "-verify_arch", "x86_64", "arm64")
            run("/usr/bin/codesign", "--verify", "--strict", str(plugin))
            print(f"PASS: {fmt} version {info.attrib['version']}, fixed destination, upgrade metadata, Universal 2 and valid bundle signature")
        assert list(root.glob("Resources/**/Welcome.html")), "Welcome resource missing"
        assert list(root.glob("Resources/**/Dependency-Licences.txt")), "Dependency notices missing"
        print("PASS: both formats selected by default; installer resources present")
        print("Verification completed without installing system files")


if __name__ == "__main__":
    if sys.platform != "darwin" or len(sys.argv) != 2:
        raise SystemExit("Usage (macOS): python3 scripts/verify-macos-installer.py INSTALLER.pkg")
    verify(Path(sys.argv[1]).resolve(strict=True))
