#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
PYTHON_BIN="${PYTHON:-}"
if [ -z "$PYTHON_BIN" ]; then
    if command -v python3 >/dev/null 2>&1; then
        PYTHON_BIN="python3"
    elif command -v python >/dev/null 2>&1; then
        PYTHON_BIN="python"
    else
        PYTHON_BIN="/c/Users/Lenovo/AppData/Local/Programs/Python/Python311/python.exe"
    fi
fi
exec "$PYTHON_BIN" scripts/gen-deps.py "$@"
