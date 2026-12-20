#!/usr/bin/env python3
"""Prepare only the freely redistributable C-BIOS machines, never vendor BIOS."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / ".cores/bluemsx/system/bluemsx"
OUTPUT = ROOT / "dist/msx-free-system"


def collect_files():
    files = {}
    for machine in ("MSX - C-BIOS", "MSX2 - C-BIOS", "MSX2+ - C-BIOS"):
        directory = SOURCE / "Machines" / machine
        license_text = (directory / "cbios.txt").read_text(encoding="utf-8")
        assert "Redistribution and use in source and binary forms" in license_text
        for path in sorted(directory.iterdir()):
            assert path.name == "config.ini" or path.name == "cbios.txt" or path.name.startswith("cbios_")
            files[f"retrou/config/msx/system/Machines/{machine}/{path.name}"] = path.read_bytes()
    for name in ("msxcaswavdb.xml", "msxromdb.xml", "msxsysromdb.xml"):
        files[f"retrou/config/msx/system/Databases/{name}"] = (SOURCE / "Databases" / name).read_bytes()
    files["licenses/blueMSX.txt"] = (ROOT / ".cores/bluemsx/license.txt").read_bytes()
    files["licenses/blueMSX-components.txt"] = (ROOT / "licenses/blueMSX-components.txt").read_bytes()
    files["licenses/C-BIOS.txt"] = (SOURCE / "Machines/MSX - C-BIOS/cbios.txt").read_bytes()
    return files


def main():
    files = collect_files()
    manifest = {name: hashlib.sha256(data).hexdigest() for name, data in files.items()}
    files["SHA256.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, data in sorted(files.items()):
        path = OUTPUT / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    print(f"{OUTPUT}: {len(files)} files; included by package_release.py")


if __name__ == "__main__":
    main()
