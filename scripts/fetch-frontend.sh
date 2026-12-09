#!/usr/bin/env bash
# fetch-frontend.sh <dest> - put the RG OS frontend (launcher) sources into <dest>.
#
#   FRONTEND_DIR=/path/to/rgos-frontend   use a local checkout (symlinked) instead of cloning
#   FRONTEND_URL=...                      repo to clone (default https://github.com/RGOS-CFW/rgos-frontend.git)
#   FRONTEND_REF=main                     branch, tag or commit to build
#   FULL_REBUILD=1                        discard the previous <dest> instead of updating it in place
#
# <dest> is updated in place by content: files that did not change keep their mtime, so a cached
# Buildroot build only recompiles what the frontend actually changed.
set -euo pipefail
DEST="${1:?usage: fetch-frontend.sh <dest>}"
FRONTEND_URL="${FRONTEND_URL:-https://github.com/RGOS-CFW/rgos-frontend.git}"
FRONTEND_REF="${FRONTEND_REF:-main}"
mkdir -p "$(dirname "$DEST")"
if [[ -n "${FRONTEND_DIR:-}" ]]; then
    rm -rf "$DEST"
    [[ -f "$FRONTEND_DIR/launcher.c" ]] || { echo "error: $FRONTEND_DIR/launcher.c not found" >&2; exit 1; }
    ln -s "$(cd "$FRONTEND_DIR" && pwd)" "$DEST"
    echo "frontend: using local $FRONTEND_DIR"
    exit 0
fi
# a leftover symlink (earlier FRONTEND_DIR run) or a forced rebuild starts from nothing
if [[ -L "$DEST" || "${FULL_REBUILD:-0}" == 1 ]]; then rm -rf "$DEST"; fi
STAGE="$DEST.stage"
rm -rf "$STAGE"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE" "$DEST"
git -C "$STAGE" init -q
git -C "$STAGE" remote add origin "$FRONTEND_URL"
git -C "$STAGE" fetch -q --depth 1 origin "$FRONTEND_REF"
git -C "$STAGE" checkout -q FETCH_HEAD
rsync -rlpc --delete --exclude .git "$STAGE/" "$DEST/"
echo "frontend: $FRONTEND_URL @ $(git -C "$STAGE" rev-parse --short HEAD)"
