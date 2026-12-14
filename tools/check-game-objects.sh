#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/check-runtime.sh
root="$PWD"
stage="$root/deps/game"
mkdir -p "$stage"
cp -R engine/. "$stage/"
python3 tools/prepare-port-io.py "$root/deps/android32/source/bionic_io.c" "$stage/source/bionic_io.c"
ln -sfn ../android32 "$stage/runtime"
ln -sfn ../mesa32/prefix "$stage/portlibs32"
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then chmod -R a+rwX "$stage"; fi
export DCR_LIBNX32="$root/deps/libnx32/prefix"
export DCR_TOOLCHAIN_IMAGE="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos@sha256:57c943a13613b4f3f8417957f5e608f86132d89e6aeebf3fb19e14868a50bda5}"
# Compile actual port sources, including the disabled relocation path,
# without generating a misleading playable artifact.
PORT_DIR="$stage" bash "$root/deps/android32/tools/docker_build.sh" \
  PORT_CFLAGS=-DBULLY_ENABLE_RELOCATION_BRINGUP=1 \
  build/port_game.o build/port_lifecycle.o build/bully_assets.o \
  build/bully_native.o build/bully_fenv.o build/bully_stage.o build/bully_elf_guard.o build/bully_process.o build/bully_obb.o build/bully_mode.o build/bionic_io.o build/bully_dns.o build/bully_deadline.o
