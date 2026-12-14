#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/check-runtime.sh
root="$PWD"
stage="$root/deps/diagnostic"
mkdir -p "$stage"
cp -R diagnostic/. "$stage/"
cp engine/source/bully_assets.{c,h} engine/source/bully_native.c engine/source/bully_fenv.c engine/source/bully_stage.{c,h} "$stage/source/"
ln -sfn ../android32 "$stage/runtime"
ln -sfn ../mesa32/prefix "$stage/portlibs32"
if [[ "${GITHUB_ACTIONS:-}" == true ]]; then
  chmod -R a+rwX "$stage"
fi
export DCR_LIBNX32="$root/deps/libnx32/prefix"
export DCR_TOOLCHAIN_IMAGE="${TOOLCHAIN_IMAGE:-ghcr.io/vita2hos/devcontainer/vita2hos@sha256:57c943a13613b4f3f8417957f5e608f86132d89e6aeebf3fb19e14868a50bda5}"
PORT_DIR="$stage" bash "$root/deps/android32/tools/docker_build.sh" nro
mkdir -p dist
cp "$stage/Bully-NX-Diagnostic.nro" dist/
python3 -c 'import pathlib,struct; p=pathlib.Path("dist/Bully-NX-Diagnostic.nro"); b=p.read_bytes(); assert b[16:20]==b"NRO0" and 0<struct.unpack_from("<I",b,24)[0]<=len(b); print("NRO header validated",len(b))'
sha256sum dist/Bully-NX-Diagnostic.nro > dist/SHA256SUMS
