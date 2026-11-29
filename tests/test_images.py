import hashlib
import importlib.util
from pathlib import Path
import struct
import pytest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("inspect_images", ROOT / "tools/inspect_images.py")
images = importlib.util.module_from_spec(spec)
spec.loader.exec_module(images)

def entry(offset, size):
    return struct.pack("<HBBII16sI", 0x50AA, 0, 0x10, offset, size, b"ota_0", 0)

def test_partition_bounds_overlap_and_md5():
    body = entry(0x10000, 0x100000)
    table = body + b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(body).digest()
    rows, md5 = images.partitions(table)
    assert md5 and rows[0]["size"] == 0x100000
    with pytest.raises(ValueError, match="MD5"):
        images.partitions(table[:-1] + b"X")
    with pytest.raises(ValueError, match="outside"):
        images.partitions(entry(0x10000, 0x400000))
    with pytest.raises(ValueError, match="Overlapping"):
        images.partitions(entry(0x10000, 0x200000) + entry(0x20000, 0x10000))
    with pytest.raises(ValueError, match="Misaligned"):
        images.partitions(entry(0x11000, 0x10000))

def test_factory_must_match_checked_application(tmp_path):
    data = entry(0x10000, 0x1e0000)
    data += struct.pack('<HBBII16sI', 0x50AA, 0, 0x11, 0x1f0000, 0x1e0000, b'ota_1', 0)
    table = data + b'\xeb\xeb' + b'\xff' * 14 + hashlib.md5(data).digest()
    table_dir = tmp_path / 'partition_table'
    table_dir.mkdir()
    (table_dir / 'partition-table.bin').write_bytes(table)
    app = bytearray(32)
    app[0] = 0xE9
    app[3] = 0x20
    (tmp_path / 'firmware.ota.bin').write_bytes(app)
    factory = bytearray(0x10020)
    factory[0x8000:0x8000+len(table)] = table
    factory[0x10000:] = app
    path = tmp_path / 'firmware.factory.bin'
    path.write_bytes(factory)
    assert images.inspect_build(tmp_path)['application_bytes'] == 32
    factory[-1] ^= 1
    path.write_bytes(factory)
    with pytest.raises(ValueError, match='differs'):
        images.inspect_build(tmp_path)
