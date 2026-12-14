#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/fetch-runtime.sh
python3 deps/android32/tools/gen_imports.py --port engine --check
