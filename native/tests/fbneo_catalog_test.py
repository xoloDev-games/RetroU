"""Generator/diagnostic contract tests; synthetic ZIP metadata, no game data."""
from pathlib import Path
import re
import struct
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
from fbneo_platforms import platform_for

assert platform_for("HARDWARE_PREFIX_CARTRIDGE | HARDWARE_SNK_NEOGEO") == "neogeo"
assert platform_for("HARDWARE_SNK_NGPC") == "pocketcolor"
assert platform_for("HARDWARE_PREFIX_KONAMI") == "arcade"
assert platform_for("HARDWARE_NVS") == "arcade"
for hardware in ("HARDWARE_SEGA_MEGADRIVE", "HARDWARE_NES", "HARDWARE_SNES",
                 "HARDWARE_GBA", "HARDWARE_MSX", "HARDWARE_ASTROHOME", "HARDWARE_ATARI2600"):
    assert platform_for(hardware) is None

catalog = (root / "native/build/generated/fbneo_catalog.inc").read_text(encoding="utf-8")
for name in ("goldnaxe", "ikari", "tmnt", "mshex", "ngp_pacman", "sfa3max"):
    assert '{"' + name + '",' in catalog, name
assert '{"md_sonic",' not in catalog

source = (root / ".cores/fbneo/src/burn/drv/capcom/d_cps2.cpp").read_text(encoding="utf-8", errors="replace")
body = re.search(r'BurnRomInfo MshexRomDesc\[\] = \{(.*?)\n\};', source, re.S)[1]
members = [(int(m[1], 0), int(m[2], 0)) for m in re.finditer(
    r'\{\s*"[^"]+"\s*,\s*(0x[\da-fA-F]+)\s*,\s*(0x[\da-fA-F]+)\s*,([^\n]+)', body)
    if "BRF_OPT" not in m[3]]
assert len(members) == 21

def fixture(items):
    local = bytes(31 * len(items))
    central = bytearray()
    for i, (size, crc) in enumerate(items):
        record = bytearray(47)
        struct.pack_into('<I', record, 0, 0x02014b50)
        struct.pack_into('<III', record, 16, crc, 1, size)
        struct.pack_into('<H', record, 28, 1)
        struct.pack_into('<I', record, 42, i * 31)
        record[46] = ord('x')
        central += record
    end = struct.pack('<IHHHHIIH', 0x06054b50, 0, 0, len(items), len(items), len(central), len(local), 0)
    return local + central + end

fixtures = root / "native/build/fbneo-name-diagnostics"
for folder in ("cps", "pocket"):
    path = fixtures / "retrou/roms" / folder
    path.mkdir(parents=True, exist_ok=True)
    (path / "WrongName.zip").write_bytes(fixture(members))
changed = list(members); changed[0] = (changed[0][0], changed[0][1] ^ 1)
(fixtures / "retrou/roms/cps/DifferentRevision.zip").write_bytes(fixture(changed))
(fixtures / "retrou/roms/cps/Truncated.zip").write_bytes(b'PK\x03\x04')
result = subprocess.run([str(root / "native/build/library-test-native.exe"), str(fixtures), "fbneo"],
                        capture_output=True, text=True)
assert result.returncode == 1, result.stdout  # metadata never auto-loads/renames a hack
lines = result.stdout.splitlines()
assert any("WrongName.zip: el contenido corresponde a mshex.zip" in line for line in lines), lines
assert sum("el contenido corresponde" in line for line in lines) == 1, lines
assert any("DifferentRevision.zip: nombre no registrado" in line for line in lines), lines
assert any("Truncated.zip: no se pudo leer" in line for line in lines), lines
print("OK: arcade/console classification, exact-set suggestion, wrong family, changed revision and truncated ZIP")
