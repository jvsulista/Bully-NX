#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-runtime.sh
image="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos@sha256:57c943a13613b4f3f8417957f5e608f86132d89e6aeebf3fb19e14868a50bda5}"
docker pull --platform linux/amd64 "$image"
export TOOLCHAIN_IMAGE="$image"
export DCR_TOOLCHAIN_IMAGE="$image"
echo "Toolchain: $TOOLCHAIN_IMAGE"
# The upstream image runs with a different numeric UID than GitHub's runner.
# Grant write access only inside the disposable dependency checkouts on CI.
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then
  chmod -R a+rwX deps
fi
(cd deps/libnx32 && bash build.sh)
test -s deps/libnx32/prefix/lib/libnx.a
(cd deps/mesa32 && bash build.sh)
test -s deps/mesa32/prefix/lib/libEGL.a
test -s deps/mesa32/prefix/lib/libGLESv2.a
DCR_LIBNX32="$PWD/deps/libnx32/prefix" PORTLIBS32="$PWD/deps/mesa32/prefix" bash deps/android32/tools/check.sh
