#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/check-runtime.sh
root="$PWD"
stage="$root/deps/game"
mkdir -p "$stage"
cp -R engine/. "$stage/"
python3 tools/prepare-port-io.py "$root/deps/android32/source/bionic_io.c" "$stage/source/bionic_io.c"
python3 tools/prepare-port-jni.py "$root/deps/android32/source/jni_core.c" "$stage/source/jni_core.c"
python3 tools/prepare-port-log.py "$root/deps/android32/source/util.c" "$stage/source/util.c"
ln -sfn ../android32 "$stage/runtime"
ln -sfn ../mesa32/prefix "$stage/portlibs32"
python3 "$root/deps/android32/tools/gen_imports.py" --port "$stage"
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then chmod -R a+rwX "$stage"; fi
export DCR_LIBNX32="$root/deps/libnx32/prefix"
export DCR_TOOLCHAIN_IMAGE="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos@sha256:57c943a13613b4f3f8417957f5e608f86132d89e6aeebf3fb19e14868a50bda5}"
# Build the actual ARM32 startup qualification NRO, not a playable release.
PORT_DIR="$stage" bash "$root/deps/android32/tools/docker_build.sh" \
  PORT_CFLAGS="-DBULLY_ENABLE_RELOCATION_BRINGUP=1 -DBULLY_ENABLE_NATIVE_STARTUP_TEST=1" nro
test -s "$stage/Bully-NX.elf"
file "$stage/Bully-NX.elf"
test -s "$stage/Bully-NX.nro"
python3 - "$stage/Bully-NX.nro" <<'PY'
import pathlib,struct,sys
p=pathlib.Path(sys.argv[1])
with p.open("rb") as f:
    h=f.read(0x80)
assert len(h)==0x80 and h[0x10:0x14]==b'NRO0', "Invalid NRO header"
size=struct.unpack_from("<I",h,0x18)[0]
assert 0x80<=size<=p.stat().st_size, "Invalid NRO size"
for off in (0x20,0x28,0x30):
    start,length=struct.unpack_from("<II",h,off)
    assert start+length<=size, "Segment outside NRO image"
print(f"NRO header verified: {p.stat().st_size} bytes")
PY
mkdir -p dist/switch/Bully-NX/obb
cp "$stage/Bully-NX.nro" dist/switch/Bully-NX/Bully-NX.nro
cp docs/TESTE-SWITCH.md dist/LEIA-ME.md
(cd dist && sha256sum switch/Bully-NX/Bully-NX.nro > SHA256SUMS.txt)
