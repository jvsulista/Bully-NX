#!/usr/bin/env python3
"""Stream OBBs, compare exact sizes/CRC32 with the supplied archive metadata."""
import argparse
import json
import hashlib
import sys
import zlib
from pathlib import Path
EXPECTED = {
    "main.11.com.rockstargames.bully.obb": (1783419053, 0xd7dcc82c),
    "patch.11.com.rockstargames.bully.obb": (1163184843, 0x577b8fe2),
}
def check(path, expected_size, expected_crc):
    h = hashlib.sha256()
    crc = size = 0
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
            crc = zlib.crc32(block, crc)
            size += len(block)
    return {"bytes": size, "crc32": f"{crc:08x}", "sha256": h.hexdigest(),
            "matches_archive": size == expected_size and crc == expected_crc}
def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    a = p.parse_args()
    result = {}
    for name, (size, crc) in EXPECTED.items():
        path = a.directory / name
        try:
            result[name] = check(path, size, crc)
        except OSError as e:
            result[name] = {"matches_archive": False, "error": str(e)}
    print(json.dumps(result, indent=2))
    return 0 if all(x["matches_archive"] for x in result.values()) else 2
if __name__ == "__main__":
    sys.exit(main())
