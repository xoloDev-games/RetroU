#!/usr/bin/env python3
"""Isolate defined strong symbols in a static core; leave external runtime ABI alone."""
import argparse, hashlib, json, subprocess
from pathlib import Path

def isolate(source, output, prefix, nm, objcopy, ranlib):
    symbols = set()
    listing = subprocess.check_output([nm, "-g", "--defined-only", "-P", str(source)], text=True)
    for line in listing.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[1] in {"T", "D", "B", "R", "S", "G", "C"}:
            symbols.add(fields[0])
    if "retro_init" not in symbols or "retro_load_game" not in symbols:
        raise RuntimeError("Not a Libretro static core")
    output.parent.mkdir(parents=True, exist_ok=True)
    mapping = output.with_suffix(".symbols")
    mapping.write_text("".join(f"{name} {prefix}{name}\n" for name in sorted(symbols)), encoding="utf-8")
    subprocess.run([objcopy, "--redefine-syms=" + str(mapping), str(source), str(output)], check=True)
    subprocess.run([ranlib, str(output)], check=True)
    result = subprocess.check_output([nm, "-g", "--defined-only", "-P", str(output)], text=True)
    if any(line.split()[:1] == ["retro_init"] for line in result.splitlines()):
        raise RuntimeError("Unisolated API")
    output.with_suffix(".json").write_text(json.dumps({"source":str(source),"prefix":prefix,"symbols":len(symbols),
        "sha256":hashlib.sha256(output.read_bytes()).hexdigest()}, indent=2)+"\n", encoding="utf-8")

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path); p.add_argument("output", type=Path); p.add_argument("prefix")
    for name in ("nm", "objcopy", "ranlib"): p.add_argument("--"+name, required=True)
    a=p.parse_args(); isolate(a.source,a.output,a.prefix,a.nm,a.objcopy,a.ranlib)
