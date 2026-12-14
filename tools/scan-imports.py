#!/usr/bin/env python3
"""Regenerate the local external symbol cache with GNU readelf, no code execution."""
import argparse
import pathlib
import subprocess
import tempfile
import zipfile

def scan(apk):
    und, exports = {}, set()
    with zipfile.ZipFile(apk) as z, tempfile.TemporaryDirectory() as temp:
        for n in z.namelist():
            if not (n.startswith("lib/armeabi-v7a/") and n.endswith(".so")):
                continue
            p = pathlib.Path(temp) / pathlib.PurePosixPath(n).name
            p.write_bytes(z.read(n))
            result = subprocess.run(["readelf", "--wide", "--dyn-syms", str(p)],
                                    text=True, capture_output=True, check=True)
            if result.stderr:
                print(result.stderr.strip(), file=__import__("sys").stderr)
            for line in result.stdout.splitlines():
                a = line.split()
                if len(a) < 8 or not a[0].rstrip(":").isdigit():
                    continue
                bind, ndx, name = a[4], a[6], a[7].split("@", 1)[0]
                if ndx == "UND":
                    und[name] = und.get(name, True) and bind == "WEAK"
                elif bind in ("GLOBAL", "WEAK", "UNIQUE") and a[5] in ("DEFAULT", "PROTECTED"):
                    exports.add(name)
    return {n: w for n, w in und.items() if n not in exports}

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("apk", type=pathlib.Path)
    p.add_argument("--out", required=True, type=pathlib.Path)
    a = p.parse_args()
    needed = scan(a.apk)
    if not needed:
        p.error("no native imports found")
    a.out.write_text("# readelf --wide --dyn-syms: undefined external names, 1=weak\n" +
                     "".join(f"{n} {int(needed[n])}\n" for n in sorted(needed)), encoding="utf-8")
    print(f"{len(needed)} imports, {sum(needed.values())} weak")
