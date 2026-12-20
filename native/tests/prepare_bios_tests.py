"""Use the already pinned/released Mbed TLS sources for host tests. No network."""
import hashlib
from pathlib import Path
import tarfile
import zipfile
import zlib

root = Path(__file__).resolve().parents[2]
archive = root / "native/build/release-dependencies/mbedtls-2.28.8.tar.gz"
assert hashlib.sha256(archive.read_bytes()).hexdigest() == "4fef7de0d8d542510d726d643350acb3cdb9dc76ad45611b59c9aa08372b4213"
destination = root / "native/build/bios-test-deps"
with tarfile.open(archive) as source:
    for member in source:
        if not member.isfile():
            continue
        prefix = "mbedtls-2.28.8/"
        if not member.name.startswith(prefix):
            continue
        name = member.name[len(prefix):]
        if not (name.startswith("include/") or name.startswith("library/") and name.endswith((".h", "sha256.c", "platform_util.c"))):
            continue
        target = (destination / name).resolve()
        assert target.is_relative_to(destination.resolve())
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(source.extractfile(member).read())
print("Pinned Mbed TLS host headers and SHA-256 sources ready")
fixtures = destination / "fixtures"
fixtures.mkdir(exist_ok=True)
mono, color = b"RetroU synthetic mono fixture", b"RetroU synthetic color fixture"
for name, members, method in (
    ("complete.zip", [("mono.bin", mono), ("color.bin", color)], zipfile.ZIP_DEFLATED),
    ("repacked.zip", [("different-name.ngp", color), ("different-name.bin", mono)], zipfile.ZIP_STORED),
    ("color-only.zip", [("color.bin", color)], zipfile.ZIP_STORED),
):
    with zipfile.ZipFile(fixtures / name, "w", compression=method) as output:
        for name, data in members:
            entry = zipfile.ZipInfo(name, (2026, 12, 2, 0, 0, 0))
            entry.compress_type = method
            output.writestr(entry, data)
corrupt = bytearray((fixtures / "repacked.zip").read_bytes())
with zipfile.ZipFile(fixtures / "repacked.zip") as archive:
    entry = archive.infolist()[0]
    offset = entry.header_offset + 30 + len(entry.filename.encode())
corrupt[offset] ^= 1
(fixtures / "corrupt.zip").write_bytes(corrupt)
header = f'''#pragma once
constexpr unsigned kMonoSize = {len(mono)}, kColorSize = {len(color)};
constexpr unsigned kMonoCrc = 0x{zlib.crc32(mono):08x}, kColorCrc = 0x{zlib.crc32(color):08x};
constexpr const char *kGoodSha = "{hashlib.sha256((fixtures / 'complete.zip').read_bytes()).hexdigest()}";
constexpr const char *kBadSha = "{hashlib.sha256(corrupt).hexdigest()}";
'''
(destination / "bios_fixtures.h").write_text(header, encoding="utf8")
