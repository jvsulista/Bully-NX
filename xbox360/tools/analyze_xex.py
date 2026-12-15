#!/usr/bin/env python3
"""Read-only XEX2 header and import metadata; no proprietary output."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

def inspect(path):
    data = Path(path).read_bytes()
    def words(offset, fmt):
        if offset < 0 or offset + struct.calcsize(fmt) > len(data):
            raise ValueError("truncated XEX metadata")
        return struct.unpack_from(fmt, data, offset)
    if data[:4] != b"XEX2":
        raise ValueError("not XEX2")
    _, flags, pe, _, security, count = words(0, ">6I")
    if count > (len(data)-24)//8 or pe >= len(data):
        raise ValueError("invalid header bounds")
    headers = dict(words(24+8*i, ">II") for i in range(count))
    if len(headers) != count:
        raise ValueError("duplicate optional headers")
    media, version, baseversion, title = words(headers[0x40006], ">4I")
    off = headers[0x103ff]
    size, strings, libraries = words(off, ">III")
    end, pos = off+size, off+12+strings
    if end > len(data) or pos > end or libraries > (end-pos)//40:
        raise ValueError("invalid import bounds")
    names = data[off+12:pos].split(b"\0")
    records = []
    for _ in range(libraries):
        length, = words(pos, ">I")
        idx, entries = words(pos+36, ">HH")
        if length != 40+entries*4 or pos+length > end:
            raise ValueError("invalid import record")
        records.append({"name_index":idx, "entries":entries})
        pos += length
    if pos != end:
        raise ValueError("unexpected import padding")
    return dict(size=len(data), sha256=hashlib.sha256(data).hexdigest(),
                title_id=f"{title:08X}", media_id=f"{media:08X}",
                version_raw=version, base_version_raw=baseversion,
                image_base=headers[0x10201], entry_point=headers[0x10100],
                import_names=[n.decode("ascii") for n in names if n],
                imports=records, total_entries=sum(r["entries"] for r in records))

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("xex", type=Path)
    a = p.parse_args()
    print(json.dumps(inspect(a.xex), indent=2))
