"""Read-only ESP32 partition and image checks; never accesses a serial port."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

FLASH_SIZE = 4 * 1024 * 1024
ENTRY = struct.Struct("<HBBII16sI")

def partitions(data):
    if len(data) < 32:
        raise ValueError("Partition table is truncated")
    rows = []
    checksum_seen = False
    for pos in range(0, min(len(data), 0x1000), 32):
        row = data[pos:pos+32]
        if row[:2] == b"\xeb\xeb":
            if len(row) != 32 or row[16:] != hashlib.md5(data[:pos]).digest():
                raise ValueError("Partition table MD5 mismatch")
            checksum_seen = True
            break
        if row == b"\xff" * 32:
            break
        if len(row) != 32 or row[:2] != b"\xaa\x50":
            raise ValueError("Invalid partition entry")
        _, typ, subtype, offset, size, label, flags = ENTRY.unpack(row)
        if not size or offset < 0x9000 or offset + size > FLASH_SIZE:
            raise ValueError("Partition outside 4 MiB flash")
        if typ == 0 and offset % 0x10000:
            raise ValueError("Misaligned application partition")
        rows.append(dict(label=label.rstrip(b"\x00").decode("ascii"), type=typ, subtype=subtype, offset=offset, size=size, flags=flags))
    if not rows:
        raise ValueError("No partitions found")
    previous = 0
    for row in sorted(rows, key=lambda item: item["offset"]):
        if row["offset"] < previous:
            raise ValueError("Overlapping partitions")
        previous = row["offset"] + row["size"]
    return rows, checksum_seen

def inspect_build(directory):
    directory = Path(directory)
    table = (directory / "partition_table/partition-table.bin").read_bytes()
    rows, has_md5 = partitions(table)
    if not has_md5:
        raise ValueError("Build partition table is missing its MD5")
    apps = [r for r in rows if r["type"] == 0]
    if [r["subtype"] for r in apps] != [0x10, 0x11] or len(apps) != 2:
        raise ValueError("Expected two OTA slots")
    ota = (directory / "firmware.ota.bin").read_bytes()
    factory = (directory / "firmware.factory.bin").read_bytes()
    if len(ota) < 24 or ota[0] != 0xE9 or struct.unpack_from("<H", ota, 12)[0] != 0:
        raise ValueError("Expected an ESP32 application image")
    if ota[3] >> 4 != 2:
        raise ValueError("Application flash header is not 4 MiB")
    if len(ota) > min(r["size"] for r in apps):
        raise ValueError("Application does not fit both slots")
    if len(factory) > FLASH_SIZE or factory[0x8000:0x8000+len(table)] != table:
        raise ValueError("Factory image has a different partition table")
    if factory[apps[0]["offset"]:apps[0]["offset"]+len(ota)] != ota:
        raise ValueError("Factory application differs from OTA image")
    return {
        "partitions": rows,
        "application_bytes": len(ota),
        "slot_bytes": apps[0]["size"],
        "free_bytes": min(r["size"] for r in apps) - len(ota),
        "factory_bytes": len(factory),
        "ota_sha256": hashlib.sha256(ota).hexdigest(),
        "factory_sha256": hashlib.sha256(factory).hexdigest(),
    }

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--build", type=Path)
    group.add_argument("--backup", type=Path)
    args = parser.parse_args()
    if args.build:
        result = inspect_build(args.build)
    else:
        data = args.backup.read_bytes()
        if len(data) != FLASH_SIZE:
            parser.error("Expected a 4 MiB full backup")
        rows, has_md5 = partitions(data[0x8000:0x9000])
        result = {"partitions": rows, "table_md5_present": has_md5}
    print(json.dumps(result, indent=2, ensure_ascii=False))

if __name__ == "__main__":
    main()
