#!/usr/bin/env python3
"""Regression checks for SHARE update-folder provisioning."""
from pathlib import Path
root = Path(__file__).resolve().parents[3]
updater = (root / "distributions/RGOS/src/init/rgos-update.sh.in").read_text()
checks = {
    "creates SHARE/update after mounting SHARE": 'mkdir -p /mnt/share/update' in updater and updater.index('mkdir -p /mnt/share/update') > updater.index('mount "$share_part" /mnt/share'),
    "searches for tar archives in the created folder": "find /mnt/share/update -maxdepth 1 -type f -name '*.tar'" in updater,
    "reports and exits cleanly if folder creation fails": 'Could not create SHARE/update' in updater,
    "moves successfully applied archives into update/applied": 'mkdir -p /mnt/share/update/applied' in updater and 'mv "$archive"' in updater,
}
for label, ok in checks.items():
    print(('ok' if ok else 'FAIL') + ': ' + label)
if not all(checks.values()):
    raise SystemExit(1)
