#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p deps
while read -r name url sha; do
  [[ "$name" =~ ^[a-zA-Z0-9_-]+$ && "$sha" =~ ^[a-f0-9]{40}$ ]]
  if [[ ! -d "deps/$name/.git" ]]; then
    git init "deps/$name"
    git -C "deps/$name" remote add origin "$url"
  fi
  test "$(git -C "deps/$name" remote get-url origin)" = "$url"
  git -C "deps/$name" fetch --depth=1 origin "$sha"
  git -C "deps/$name" checkout --detach "$sha"
  test "$(git -C "deps/$name" rev-parse HEAD)" = "$sha"
done < deps.lock
