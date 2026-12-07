#!/usr/bin/env bash
# Compatibility entry point; the main build script lives under scripts/.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec bash "$ROOT/scripts/build.sh" "$@"
