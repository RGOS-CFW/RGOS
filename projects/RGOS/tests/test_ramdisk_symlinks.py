#!/usr/bin/env python3
"""Regression test: BusyBox applet symlinks must not duplicate the executable in initramfs."""
import gzip
import importlib.util
import os
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
TOOL = os.path.join(ROOT, "tools", "knulli_tool.py")
spec = importlib.util.spec_from_file_location("knulli_tool", TOOL)
kt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(kt)

with tempfile.TemporaryDirectory() as d:
    os.makedirs(os.path.join(d, "bin"))
    with open(os.path.join(d, "bin", "busybox"), "wb") as f:
        f.write(b"B" * 900_000)
    for applet in ("sh", "sed", "head", "mount", "tar", "sha256sum", "find", "sort",
                   "dd", "sync", "umount", "reboot", "mkdir", "rm", "mv", "basename", "cp"):
        os.symlink("busybox", os.path.join(d, "bin", applet))

    entries = kt.collect_extra(d, set())
    links = [e for e in entries if e[0].startswith("bin/") and e[0] != "bin/busybox"]
    assert len(links) == 17
    assert all((e[1] & 0o170000) == 0o120000 for e in links)
    assert sum(len(e[4]) for e in entries) < 901_000
    assert len(gzip.compress(kt.newc_pack(entries), 9)) < 100_000

print("ok: initramfs preserves BusyBox applet symlinks without duplicating BusyBox")
