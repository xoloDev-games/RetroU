#!/usr/bin/env python3
"""Generate metadata/free configs only. --verify-remote hashes firmware in memory."""
import argparse
import hashlib
import json
from pathlib import Path
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--check', action='store_true')
parser.add_argument('--verify-remote', action='store_true')
args = parser.parse_args()
manifest = json.loads((ROOT / 'native/cores/msx-bios-catalog.json').read_text())
lines = [
    '// Machine configs from libretro/blueMSX-libretro 75de53a3, system/bluemsx/Machines.',
    '// Their upstream license remains applicable; see docs/expansion-licenses.md.',
    '// Firmware is downloaded to the user SD; no firmware bytes are embedded.',
    'const std::vector<Definition> &msxCatalog() {',
    '    static const std::vector<Definition> catalog = {',
]
for entry in manifest['entries']:
    assert '..' not in entry['target'].split('/') and not entry['target'].startswith('/')
    assert len(entry['sha256']) == 64
    if entry['embedded']:
        data = entry['embedded'].encode()
        assert entry['target'].endswith('/config.ini')
        assert hashlib.sha256(data).hexdigest() == entry['sha256']
    elif args.verify_remote:
        assert manifest['revision'] in entry['url']
        request = urllib.request.Request(entry['url'], headers={'User-Agent': 'RetroU'})
        with urllib.request.urlopen(request, timeout=30) as response:
            data = response.read(entry['max_bytes'] + 1)
        assert len(data) <= entry['max_bytes']
        assert hashlib.sha256(data).hexdigest() == entry['sha256'], entry['target']
    values = ['"msx"'] + [json.dumps(entry[key]) for key in ('label', 'target', 'url', 'sha256')]
    values += [str(entry['max_bytes']), '{}', 'true', json.dumps(entry['embedded'])]
    lines.append('        {' + ', '.join(values) + '},')
lines += ['    };', '    return catalog;', '}']
result = '\n'.join(lines) + '\n'
target = ROOT / 'native/src/msx_bios_catalog.inc'
if args.check:
    assert target.read_text() == result, 'Regenerate the MSX BIOS catalog'
else:
    target.write_text(result)
print(f"MSX: {len(manifest['entries'])} entries; metadata/free profiles only")
