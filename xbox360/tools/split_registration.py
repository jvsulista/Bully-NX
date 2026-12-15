#!/usr/bin/env python3
"""Split a large ReXGlue registration TU without changing any calls or order.
Run locally; the generated parts contain guest code and must not be committed.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path

def split(source: Path, chunk_size: int = 2048):
    source = source.resolve()
    if chunk_size < 1:
        raise ValueError("chunk size must be positive")
    project = source.stem.removesuffix("_register")
    if source.name != project + "_register.cpp" or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", project):
        raise ValueError("unexpected source name")
    signature = f"void {project}_RegisterFunctions(rex::runtime::IModuleRegistrar* registrar) {{"
    original = source.read_text()
    prefix, rest = original.split(signature, 1)
    body, end = rest.rsplit("}", 1)
    if end.strip():
        raise ValueError("unexpected registration epilogue")
    for line in prefix.splitlines():
        if line.strip() and not line.startswith("//") and line not in (
            f'#include "{project}_init.h"', "#include <rex/system/function_dispatcher.h>"
        ):
            raise ValueError("unexpected registration preamble")
    if f'#include "{project}_init.h"' not in prefix or "#include <rex/system/function_dispatcher.h>" not in prefix:
        raise ValueError("missing expected includes")
    calls = [line.strip() for line in body.splitlines() if line.strip()]
    pattern = re.compile(r"registrar->SetFunction\((0x[0-9A-Fa-f]+), ([A-Za-z_][A-Za-z0-9_]*)\);")
    matches = [pattern.fullmatch(line) for line in calls]
    if not calls or any(match is None for match in matches):
        raise ValueError("unexpected registration body")
    if len({int(match.group(1), 16) for match in matches}) != len(calls):
        raise ValueError("duplicate registered addresses")
    output = source.parent / "registration_parts"
    output.mkdir(exist_ok=True)
    names, paths, reassembled = [], [], []
    headers = f'#include "../{project}_init.h"\n#include <rex/system/function_dispatcher.h>\n'
    for i in range(0, len(calls), chunk_size):
        name = f"{project}_RegisterPart_{i//chunk_size:02}"
        names.append(name)
        chunk = calls[i:i+chunk_size]
        reassembled.extend(chunk)
        dest = output / (name + ".cpp")
        dest.write_text(headers + f"void {name}(rex::runtime::IModuleRegistrar* registrar) {{\n  " +
                        "\n  ".join(chunk) + "\n}\n")
        paths.append(dest)
    if reassembled != calls:
        raise RuntimeError("call sequence changed")
    dispatcher = output / (project + "_register_dispatch.cpp")
    dispatcher.write_text(headers + "\n".join(
        f"void {name}(rex::runtime::IModuleRegistrar*);" for name in names) +
        "\n" + signature + "\n  " + "\n  ".join(f"{name}(registrar);" for name in names) + "\n}\n")
    paths.append(dispatcher)
    cmake = output / "registration-sources.cmake"
    cmake.write_text(
        'list(REMOVE_ITEM REXGLUE_ENTRYPOINT_GENERATED_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../' + source.name + '")\n'
        'set(_registration_original "${CMAKE_CURRENT_LIST_DIR}/../' + source.name + '")\n'
        'cmake_path(NORMAL_PATH _registration_original)\n'
        'list(REMOVE_ITEM REXGLUE_ENTRYPOINT_GENERATED_SOURCES "${_registration_original}")\n'
        'list(APPEND REXGLUE_ENTRYPOINT_GENERATED_SOURCES\n' +
        ''.join('    "${CMAKE_CURRENT_LIST_DIR}/' + path.name + '"\n' for path in paths) +
        ')\n')
    result = {"original_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
              "calls": len(calls), "chunks": len(names), "translation_units": len(paths),
              "sources": [path.name for path in paths], "order_preserved": True}
    (output / "registration-report.json").write_text(json.dumps(result, indent=2)+"\n")
    return result

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--chunk-size", type=int, default=2048)
    args = parser.parse_args()
    print(json.dumps(split(args.source, args.chunk_size), indent=2))
