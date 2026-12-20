#!/usr/bin/env python3
"""Extract names/platform/players from the exact FBNeo driver revision we build.

This contains no ROM data. FBNeo remains responsible for CRC/size validation.
"""
import argparse
import ast
import json
from pathlib import Path
import re
from fbneo_platforms import platform_for

def generate(source, output):
    games = {}
    pocket_roms = []
    identities = []
    for group in (source / "src/burn/drv").iterdir():
        paths = group.glob("*.cpp") if group.is_dir() else [group] if group.suffix == ".cpp" else []
        for path in paths:
            text = path.read_text(encoding="utf-8", errors="replace")
            descriptions = dict(re.findall(r'BurnRomInfo\s+(\w+)RomDesc\[\]\s*=\s*\{(.*?)\n\};', text, re.S))
            for match in re.finditer(r"struct BurnDriver\w*\s+\w+\s*=\s*\{(.*?)\n\};", text, re.S):
                body = match[1]
                hardware = re.search(r"\b(BDF_[^,]+),\s*(\d+)\s*,\s*(HARDWARE_[^,]+)", body)
                if not hardware or not 1 <= int(hardware[2]) <= 8:
                    continue
                hw = hardware[3]
                platform = platform_for(hw)
                if not platform:
                    continue
                fields = re.split(r',(?=(?:[^"\\]*(?:\\.[^"\\]*)*"[^"\\]*(?:\\.[^"\\]*)*")*[^"\\]*(?:\\.[^"\\]*)*$)', body)
                if len(fields) < 6:
                    continue
                try:
                    name = ast.literal_eval(fields[0].strip())
                    title = ast.literal_eval(fields[5].strip()).split("\0")[0]
                except (SyntaxError, ValueError, AttributeError):
                    continue
                games[name] = (title, platform, 1 if platform in ("pocket", "pocketcolor") else int(hardware[2]))
                rom_info = re.search(r"\b(\w+)RomInfo\b", body)
                description = descriptions.get(rom_info[1], "") if rom_info else ""
                members = set()
                for row in re.finditer(r'\{\s*"[^"\n]+"\s*,\s*(0x[0-9a-fA-F]+|\d+)\s*,\s*(0x[0-9a-fA-F]+|\d+)\s*,([^\n]+)', description):
                    size, crc = int(row[1], 0), int(row[2], 0)
                    if size and crc and "BRF_OPT" not in row[3]: members.add((size, crc))
                if members:
                    signature = 14695981039346656037
                    for size, crc in sorted(members):
                        for value in (size, crc):
                            for shift in range(0, 32, 8):
                                signature = ((signature ^ ((value >> shift) & 255)) * 1099511628211) & ((1 << 64) - 1)
                    identities.append((signature, len(members), name))
                if platform in ("pocket", "pocketcolor"):
                    rom_info = re.search(r"\b(\w+)RomInfo\b", body)
                    desc = re.search(r"BurnRomInfo\s+" + re.escape(rom_info[1]) + r"RomDesc\[\]\s*=\s*\{(.*?)\n\};", text, re.S) if rom_info else None
                    if not desc:
                        raise SystemExit(f"Missing Pocket ROM description: {name}")
                    carts = re.findall(r'\{\s*"[^"\n]+"\s*,\s*(0x[0-9a-fA-F]+|\d+)\s*,\s*(0x[0-9a-fA-F]+|\d+)\s*,[^\n]*BRF_PRG[^\n]*\}', desc[1])
                    if len(carts) != 1:
                        raise SystemExit(f"Expected single Pocket cartridge: {name}")
                    size, crc = (int(value, 0) for value in carts[0])
                    pocket_roms.append((size, crc, name))
    if len(games) < 7000:
        raise SystemExit(f"Incomplete FBNeo catalog: {len(games)} drivers")
    platforms = {game[1] for game in games.values()}
    if not {"cps1", "cps2", "cps3", "neogeo", "pocket", "pocketcolor"} <= platforms:
        raise SystemExit(f"Missing FBNeo systems: {platforms}")
    output.parent.mkdir(parents=True, exist_ok=True)
    lines = ["// Generated from the pinned FBNeo sources. No ROM data.",
             "struct FbnCatalogEntry { const char *name, *title, *platform; int players; };",
             "static const FbnCatalogEntry kFbnCatalog[] = {"]
    for name, (title, platform, players) in sorted(games.items()):
        lines.append("    {" + ", ".join((json.dumps(name, ensure_ascii=False), json.dumps(title, ensure_ascii=False), json.dumps(platform), str(players))) + "},")
    lines += ["};", "struct FbnPocketRom { unsigned size, crc; const char *driver; };", "static const FbnPocketRom kFbnPocketRoms[] = {"]
    for size, crc, name in sorted(pocket_roms):
        lines.append(f'    {{{size}u, 0x{crc:08x}u, {json.dumps(name)}}},')
    lines += ["};", "struct FbnSetIdentity { unsigned long long signature; unsigned count; const char *driver; };",
              "static const FbnSetIdentity kFbnSetIdentities[] = {"]
    for signature, count, name in sorted(identities):
        lines.append(f'    {{0x{signature:016x}ull, {count}u, {json.dumps(name)}}},')
    output.write_text("\n".join(lines + ["};", ""]), encoding="utf-8")
    print(f"FBNeo catalog: {len(games)} drivers")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.source, args.output)
