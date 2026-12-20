"""Generate the RetroU64 index from a pinned Project64 source ZIP."""

import argparse
import hashlib
import json
import re
from collections import defaultdict
from pathlib import Path, PurePosixPath
from zipfile import ZipFile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("revision")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if not re.fullmatch("[a-f0-9]{40}", args.revision):
        parser.error("Expected a full Git commit SHA")
    matches = defaultdict(set)
    hashes = {}
    with ZipFile(args.archive) as archive:
        for name in archive.namelist():
            parts = PurePosixPath(name).parts
            if len(parts) != 4 or parts[1:3] != ("Config", "Cheats") or not name.endswith(".cht"):
                continue
            if not parts[0].lower().endswith("-" + args.revision):
                parser.error("Archive root does not match the selected revision")
            data = archive.read(name)
            filename = parts[-1]
            hashes[filename] = hashlib.sha256(data).hexdigest()
            for crc in re.findall(rb"^\[([0-9A-Fa-f]{8}-[0-9A-Fa-f]{8}-C:[0-9A-Fa-f]{1,2})\]", data, re.M):
                first, second, country = crc.decode("ascii").upper().split("-")
                matches[f"{first}-{second}-C:{int(country[2:], 16):02X}"].add(filename)
    if not matches:
        parser.error("No Project64 cheat sections found")
    rows = []
    for identity, files in sorted(matches.items()):
        if len(files) == 1:
            filename = next(iter(files))
            fields = (identity, filename, hashes[filename])
            rows.append("    {" + ", ".join(json.dumps(field, ensure_ascii=False) for field in fields) + "},\n")
    header = (
        "#pragma once\n\n"
        f"// Source index: Project64 Config/Cheats at {args.revision}.\n"
        "// File contents are fetched on demand. Ambiguous headers are omitted.\n"
        f'inline constexpr char kN64CheatRevision[] = "{args.revision}";\n'
        "inline constexpr struct N64CheatSource { const char *id, *file, *sha256; } kN64CheatSources[] = {\n"
    )
    args.output.write_bytes((header + "".join(rows) + "};\n").encode("utf-8"))


if __name__ == "__main__":
    main()
