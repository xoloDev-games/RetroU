"""Independent ZIP reader verifies the stored cartridge created by the C++ adapter."""
from pathlib import Path
import zipfile, zlib
root = Path(__file__).resolve().parents[2] / 'native/build/fbneo-content-fixtures'
source = (root / 'synthetic.ngc').read_bytes()
assert len(source) == 2097152 and zlib.crc32(source) == 0x356f0849
with zipfile.ZipFile(root / 'sonic.zip') as archive:
    assert archive.testzip() is None
    assert archive.namelist() == ['cartridge.ngp']
    entry = archive.infolist()[0]
    assert entry.compress_type == zipfile.ZIP_STORED and entry.CRC == 0x356f0849
    assert archive.read(entry) == source
assert not (root / 'sonic.zip.tmp').exists()
print('OK: independent ZIP CRC, member contents and unmodified raw Pocket source')
