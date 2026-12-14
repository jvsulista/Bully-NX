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
ln -sfn ../android32 "$stage/runtime"
ln -sfn ../mesa32/prefix "$stage/portlibs32"
python3 "$root/deps/android32/tools/gen_imports.py" --port "$stage"
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then chmod -R a+rwX "$stage"; fi
export DCR_LIBNX32="$root/deps/libnx32/prefix"
export DCR_TOOLCHAIN_IMAGE="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos@sha256:57c943a13613b4f3f8417957f5e608f86132d89e6aeebf3fb19e14868a50bda5}"
# Full production ELF link, not a playable release. The startup test code is linked but never executed by CI.
PORT_DIR="$stage" bash "$root/deps/android32/tools/docker_build.sh" \
  PORT_CFLAGS="-DBULLY_ENABLE_RELOCATION_BRINGUP=1 -DBULLY_ENABLE_NATIVE_STARTUP_TEST=1" Bully-NX.elf
test -s "$stage/Bully-NX.elf"
file "$stage/Bully-NX.elf"
