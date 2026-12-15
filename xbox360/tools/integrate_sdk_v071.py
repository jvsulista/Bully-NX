#!/usr/bin/env python3
"""Reproduce the V0.71 SDK candidate in a fresh pinned SDK checkout.
Fail closed on ambiguous anchors. No original game data is needed here.
"""
import argparse
from pathlib import Path
from patch_exception_slots import apply as exception_slots
from patch_v067_performance import apply as performance67
from patch_v070_performance import apply as performance70

def exact_diff(root, patch):
    # The historical patches are exact context patches: ignore stale line
    # numbers/counts, but every entire old hunk must occur exactly once.
    files, target, old, new = {}, None, [], []
    def flush():
        nonlocal old, new
        if not old:
            if new:
                raise ValueError("context-free insertion not allowed")
            return
        before, after = "\n".join(old), "\n".join(new)
        source = files[target]
        if source.count(before) != 1:
            raise ValueError(f"{patch.name}: ambiguous or absent hunk in {target}: {before[:80]}")
        files[target] = source.replace(before, after, 1)
        old, new = [], []
    for line in patch.read_text().splitlines():
        if line.startswith("--- a/"):
            flush()
            target = (root / line[6:]).resolve()
            if not target.is_relative_to(root.resolve()):
                raise ValueError("path outside SDK")
            if target not in files:
                files[target] = target.read_text()
        elif line.startswith("+++ b/"):
            if target != (root / line[6:]).resolve():
                raise ValueError("unexpected target rename")
        elif line.startswith("@@"):
            flush()
        elif line.startswith(" "):
            old.append(line[1:])
            new.append(line[1:])
        elif line.startswith("-"):
            old.append(line[1:])
        elif line.startswith("+"):
            new.append(line[1:])
        elif line:
            raise ValueError(f"unexpected patch syntax: {line}")
    flush()
    for path, content in files.items():
        path.write_text(content)
    print("Applied", patch.name, "to", len(files), "files")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("sdk", type=Path)
    a = p.parse_args()
    sdk = a.sdk.resolve()
    marker = sdk / ".bully-v071-candidate"
    if marker.exists():
        p.error("use a fresh SDK checkout")
    patches = Path(__file__).resolve().parents[1] / "patches"
    exception_slots(sdk / "src/core/exception_handler_switch.cpp")
    performance67(sdk)
    exact_diff(sdk, patches / "v068-r32f-read-ahead.patch")
    exact_diff(sdk, patches / "v069-tiles-performance.patch")
    performance70(sdk)
    exact_diff(sdk, patches / "v071-direct-depth-msaa.patch")
    marker.write_text("V0.67–V0.71 integrated candidate; pinned SDK 678f3ff\n")
    print("All SDK patches applied. Full rebuild of RenderDk consumers required.")

if __name__ == "__main__":
    main()
