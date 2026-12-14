#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# First gate: the actual upstream import generator must succeed. This is not
# the diagnostic executable. No fallback import table or fake-success stubs.
bash tools/fetch-runtime.sh
python3 deps/android32/tools/gen_imports.py --port engine --check
echo "BLOCKED: guest lifecycle, OBB validation and hardware qualification incomplete" >&2
exit 2
# Linking/publishing is deliberately not enabled while these gates are open.
