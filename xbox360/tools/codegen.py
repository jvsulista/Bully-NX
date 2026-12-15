#!/usr/bin/env python3
"""Local-only codegen for a hash-pinned game, no upload."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tomllib
from analyze_xex import inspect

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game", type=Path, required=True)
    p.add_argument("--project", type=Path, required=True)
    p.add_argument("--rexglue", default="rexglue")
    p.add_argument("--profile", type=Path, default=Path(__file__).resolve().parents[1]/"config/profile.toml")
    a = p.parse_args()
    game, out = a.game.resolve(), a.project.resolve()
    xexes = [f for f in game.iterdir() if f.is_file() and f.name.casefold()=="default.xex"]
    if len(xexes)!=1:
        p.error("expected one Default.xex")
    expected = tomllib.loads(a.profile.read_text())["game"]
    actual = inspect(xexes[0])
    for key in ("sha256","size","title_id","media_id","image_base","entry_point"):
        if actual[key]!=expected[key]:
            p.error("profile mismatch: "+key)
    exe = shutil.which(a.rexglue)
    if not exe:
        p.error("ReXGlue host CLI unavailable")
    if out.exists() or out in game.parents or game in out.parents:
        p.error("use a new project directory outside game_root")
    out.mkdir(parents=True)
    exe = str(Path(exe).resolve())
    def run(args, log):
        with (out/log).open("wb") as f:
            subprocess.run([exe,*args],cwd=out,stdout=f,stderr=subprocess.STDOUT,check=True)
    run(["init","--project-name",expected["project"],"--xex-path",str(xexes[0]),
         "--game-root",str(game),"--project-root",str(out)],"init.log")
    manifests = list(out.glob("*_manifest.toml"))
    if len(manifests)!=1:
        raise RuntimeError("unexpected generated manifest layout")
    # ReXGlue init normalizes the filename to lower case; Linux is case sensitive.
    manifest = manifests[0]
    original = manifest.read_text()
    entry = tomllib.loads(original)["entrypoint"]["file_path"]
    if (out/entry).resolve() != xexes[0].resolve():
        import os, json
        exact = os.path.relpath(xexes[0], out)
        if original.count("file_path = "+json.dumps(entry)) != 1:
            raise RuntimeError("unexpected entrypoint syntax")
        manifest.write_text(original.replace("file_path = "+json.dumps(entry), "file_path = "+json.dumps(exact)))
    # Import only hints belonging to this exact hash-pinned profile.
    hints = a.profile.resolve().parent / "functions.toml"
    if hints.is_file():
        shutil.copyfile(hints, out / "functions.toml")
        raw = manifest.read_text()
        if raw.count("includes = []") != 1:
            raise RuntimeError("unexpected manifest include layout")
        manifest.write_text(raw.replace("includes = []", 'includes = ["functions.toml"]'))
    run(["codegen",str(manifest)],"codegen.log")
    units = list((out/"generated").rglob("*.cpp"))
    if not units:
        raise RuntimeError("no generated C++ files")
    print("Generated units:",len(units),"; not a linked or playable build")

if __name__=="__main__":
    main()
