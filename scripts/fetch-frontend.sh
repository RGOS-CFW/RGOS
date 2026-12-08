#!/usr/bin/env bash
# fetch-frontend.sh <dest> - put the RG OS frontend (launcher) sources into <dest>.
#
#   FRONTEND_DIR=/path/to/rgos-frontend   use a local checkout (symlinked) instead of cloning
#   FRONTEND_URL=...                      repo to clone (default https://github.com/RGOS-CFW/rgos-frontend.git)
#   FRONTEND_REF=main                     branch, tag or commit to build
set -euo pipefail
DEST="${1:?usage: fetch-frontend.sh <dest>}"
FRONTEND_URL="${FRONTEND_URL:-https://github.com/RGOS-CFW/rgos-frontend.git}"
FRONTEND_REF="${FRONTEND_REF:-main}"
rm -rf "$DEST"
mkdir -p "$(dirname "$DEST")"
if [[ -n "${FRONTEND_DIR:-}" ]]; then
    [[ -f "$FRONTEND_DIR/launcher.c" ]] || { echo "error: $FRONTEND_DIR/launcher.c not found" >&2; exit 1; }
    ln -s "$(cd "$FRONTEND_DIR" && pwd)" "$DEST"
    echo "frontend: using local $FRONTEND_DIR"
    exit 0
fi
mkdir -p "$DEST"
git -C "$DEST" init -q
git -C "$DEST" remote add origin "$FRONTEND_URL"
git -C "$DEST" fetch -q --depth 1 origin "$FRONTEND_REF"
git -C "$DEST" checkout -q FETCH_HEAD
echo "frontend: $FRONTEND_URL @ $(git -C "$DEST" rev-parse --short HEAD)"
