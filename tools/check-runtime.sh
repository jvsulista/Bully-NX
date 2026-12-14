#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-runtime.sh
image="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos:latest}"
docker pull "$image"
export TOOLCHAIN_IMAGE="$(docker image inspect --format '{{index .RepoDigests 0}}' "$image")"
export DCR_TOOLCHAIN_IMAGE="$TOOLCHAIN_IMAGE"
echo "Toolchain: $TOOLCHAIN_IMAGE"
(cd deps/libnx32 && bash build.sh)
(cd deps/mesa32 && bash build.sh)
DCR_LIBNX32="$PWD/deps/libnx32/prefix" PORTLIBS32="$PWD/deps/mesa32/prefix" bash deps/android32/tools/check.sh
