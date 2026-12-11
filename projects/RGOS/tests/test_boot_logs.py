#!/usr/bin/env python3
"""Static regression checks for persistent boot diagnostics."""
from pathlib import Path
root = Path(__file__).resolve().parents[3]
bootlog = (root / "distributions/RGOS/src/init/bootlog.c").read_text()
init = (root / "distributions/RGOS/src/init/init.c").read_text()
checks = {
    "finds the SHARE partition": 'PARTNAME=SHARE' in bootlog,
    "mounts SHARE for diagnostics": '"/mnt/rgos-share"' in bootlog and '"exfat"' in bootlog,
    "checks the actual mountpoint before writing logs": 'mounted_at("/mnt/rgos-share")' in bootlog,
    "creates all documented log files on first mount": all(x in bootlog for x in ('"boot.log"', '"dmesg.log"', '"rgos.log"', '"retroarch.log"', '"wifi.log"')) and 'provision_logs();' in bootlog,
    "writes boot snapshots to SHARE/logs": '"/mnt/rgos-share/logs/boot.log"' in bootlog,
    "writes kernel dmesg snapshots": '"/mnt/rgos-share/logs/dmesg.log"' in bootlog and 'klogctl(3' in bootlog,
    "exports init and launcher logs": all(x in bootlog for x in ('share.log', 'launcher-progress.log', 'wifi.log', 'retroarch.log', 'modload.log', 'updater.log')),
    "starts diagnostics on all device profiles": 'bootlog_run();' in init and '#ifdef RGOS_DEVICE_TSPS\n    if (fork() == 0)' not in init,
}
for label, ok in checks.items():
    print(('ok' if ok else 'FAIL') + ': ' + label)
if not all(checks.values()):
    raise SystemExit(1)
