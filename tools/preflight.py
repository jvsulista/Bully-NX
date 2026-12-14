#!/usr/bin/env python3
"""Read-only input validation for Bully-NX. Never executes APK code."""
import argparse
import hashlib
import json
import struct
import sys
import zipfile
from pathlib import Path

PACKAGE = "com.rockstargames.bully"
OBBS = tuple(f"{kind}.11.{PACKAGE}.obb" for kind in ("main", "patch"))

def sha256(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def elf32(data):
    result = {"errors": []}
    if len(data) < 52 or data[:6] != b"\x7fELF\x01\x01":
        result["errors"].append("not a little-endian ELF32")
        return result
    fields = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
    etype, machine, _, entry, phoff, shoff, flags, ehsize, phentsize, phnum, shentsize, shnum, _ = fields
    result.update(machine=machine, type=etype, entry=entry, flags=flags, phnum=phnum, shnum=shnum)
    errors = result["errors"]
    if machine != 40 or etype != 3: errors.append("not ARM ET_DYN")
    if ehsize != 52 or phentsize != 32 or not phnum or phoff + phnum * phentsize > len(data):
        errors.append("invalid program header table")
        return result
    segments = []
    for i in range(phnum):
        typ, off, vaddr, _, filesz, memsz, perms, align = struct.unpack_from("<8I", data, phoff + i * phentsize)
        if off + filesz > len(data): errors.append(f"segment {i}: file range exceeds ELF")
        if typ == 1:
            if filesz > memsz: errors.append(f"segment {i}: filesz exceeds memsz")
            if align > 1 and (align & (align - 1) or (vaddr - off) % align):
                errors.append(f"segment {i}: invalid alignment")
            segments.append({"offset": off, "vaddr": vaddr, "filesz": filesz, "memsz": memsz, "flags": perms})
    if not segments: errors.append("no PT_LOAD segments")
    if shnum and (shentsize != 40 or shoff + shnum * shentsize > len(data)):
        errors.append("invalid section header table; investigate before loading")
    result["loads"] = segments
    return result

def inspect_apk(path):
    with zipfile.ZipFile(path) as z:
        infos = z.infolist()
        names = [x.filename for x in infos]
        crc = z.testzip()
        libs = {}
        for name in names:
            if name.startswith("lib/") and name.endswith(".so"):
                with z.open(name) as f:
                    data = f.read(128 * 1024 * 1024 + 1)
                if len(data) > 128 * 1024 * 1024: raise ValueError("library exceeds inspection limit")
                libs[name] = elf32(data)
        return {"name": path.name, "sha256": sha256(path), "entries": len(names),
                "crc_ok": crc is None, "crc_bad_member": crc, "duplicates": len(names) != len(set(names)),
                "dex": [n for n in names if n.startswith("classes") and n.endswith(".dex")],
                "manifest_present": "AndroidManifest.xml" in names,
                "signature_verified": False, "libraries": libs}

def inspect_rars(directory):
    names = [f"{PACKAGE}.part{i}.rar" for i in range(1, 6)]
    found = {name: (directory / name).stat().st_size for name in names if (directory / name).is_file()}
    return {"volumes": found, "missing": [n for n in names if n not in found], "integrity_verified": False}

def inspect_obbs(directory):
    out = {}
    for name in OBBS:
        p = directory / name
        if not p.is_file():
            out[name] = {"present": False}
            continue
        info = {"present": True, "bytes": p.stat().st_size, "sha256": sha256(p), "zip_crc_ok": None}
        if zipfile.is_zipfile(p):
            with zipfile.ZipFile(p) as z:
                info.update(zip_crc_ok=z.testzip() is None, entries=len(z.infolist()))
        out[name] = info
    return out

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--apk", required=True, type=Path)
    p.add_argument("--rar-dir", type=Path)
    p.add_argument("--obb-dir", type=Path)
    p.add_argument("--report", type=Path)
    a = p.parse_args()
    try:
        report = {"stage": "static preflight; not execution", "apk": inspect_apk(a.apk)}
        if a.rar_dir: report["rar"] = inspect_rars(a.rar_dir)
        if a.obb_dir: report["obb"] = inspect_obbs(a.obb_dir)
        apk = report["apk"]
        engine = apk["libraries"].get("lib/armeabi-v7a/libBully.so")
        issues = []
        if not apk["crc_ok"] or apk["duplicates"]: issues.append("APK integrity failure")
        if not apk["manifest_present"] or not apk["dex"]: issues.append("APK manifest/DEX missing")
        if engine is None: issues.append("ARM32 Bully engine missing")
        elif engine["errors"]: issues.extend(engine["errors"])
        if a.rar_dir and report["rar"]["missing"]: issues.append("missing RAR volumes")
        if a.obb_dir and any(not i["present"] or i.get("zip_crc_ok") is False for i in report["obb"].values()): issues.append("OBB missing or corrupt")
        report["blocking_issues"] = issues
        data = json.dumps(report, indent=2, ensure_ascii=False)
        if a.report: a.report.write_text(data + "\n", encoding="utf-8")
        print(data)
        return 2 if issues else 0
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile, struct.error) as e:
        print(f"Preflight failed: {e}", file=sys.stderr)
        return 2

if __name__ == "__main__":
    sys.exit(main())
