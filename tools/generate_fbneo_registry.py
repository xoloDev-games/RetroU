#!/usr/bin/env python3
"""Restrict the upstream registry to arcade boards and Pocket for RetroU.

Keep the upstream preprocessor guards and table order. No ROM data or driver
implementation is changed. Linking burn.cpp directly prevents the all-systems
registry in the archive from pulling unrelated drivers/static constructors in.
"""
import argparse
from pathlib import Path
import re
from fbneo_platforms import platform_for


def generate(source: Path, output: Path):
    symbols, names = set(), set()
    for path in (source / "src/burn/drv").rglob("*.cpp"):
        for match in re.finditer(r'struct BurnDriver\w*\s+(\w+)\s*=\s*\{(.*?)\n\};', path.read_text(encoding="utf-8", errors="replace"), re.S):
            symbol, body = match.groups()
            hardware = re.search(r',\s*(HARDWARE_[^,]+),', body)
            if not hardware or not platform_for(hardware[1]):
                continue
            name = re.match(r'\s*"([^"]+)"', body)
            if name:
                symbols.add(symbol)
                names.add(name[1])
    assert {"BurnDrvNeoGeo", "BurnDrvNeoGeoMVS", "BurnDrvNeocdz", "BurnDrvngpc_ngp"} <= symbols
    assert len(symbols) > 7000
    original = (source / "src/dep/generated/driverlist.h").read_text(encoding="utf-8", errors="replace")
    # Some upstream source drivers are deliberately absent from its registry.
    symbols.intersection_update(re.findall(r'\bDRV\s+(\w+)\s*;', original))
    lines = []
    for line in original.splitlines():
        driver = re.match(r'\s*(?:DRV\s+|&)(\w+)\s*[,;]', line)
        if driver and driver[1] not in symbols:
            continue
        entry = re.match(r'\s*\{\s*"([^"]+)"\s*,', line)
        if entry and entry[1] not in names:
            continue
        lines.append(line)
    retained = set(re.findall(r'\sDRV\s+(\w+)\s*;', "\n" + "\n".join(lines)))
    assert symbols <= retained, f"Missing declarations: {symbols - retained}"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("// RetroU arcade/Pocket filter; generated from upstream.\n" + "\n".join(lines) + "\n", encoding="utf-8")
    print(f"FBNeo registry: {len(symbols)} drivers, including BIOS and CD/Pocket systems")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.source, args.output)
