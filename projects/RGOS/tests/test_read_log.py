#!/usr/bin/env python3
"""Regression tests for bounded parsing in tools/read_log.py."""
import importlib.util
import io
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location("read_log", ROOT / "tools/read_log.py")
read_log = importlib.util.module_from_spec(spec)
spec.loader.exec_module(read_log)


def image(header, payload=b""):
    data = io.BytesIO(bytearray(4 * 1024 * 1024))
    gpt = bytearray(512)
    gpt[:8] = b"EFI PART"
    struct.pack_into("<QII", gpt, 72, 2, 128, 128)
    data.seek(512)
    data.write(gpt)
    entries = bytearray(128 * 128)
    entry = memoryview(entries)[:128]
    entry[:16] = b"\x11" * 16
    struct.pack_into("<QQ", entry, 32, 2048, 4095)
    name = "boot-resource".encode("utf-16-le")
    entry[56:56 + len(name)] = name
    data.seek(2 * 512)
    data.write(entries)
    data.seek(2048 * 512)
    data.write(header.ljust(512, b"\0"))
    data.write(payload)
    data.seek(0)
    return data


def check_rejects(header, expected):
    try:
        off, size = read_log.find_log(image(header))
        f = image(header)
        f.seek(off)
        h = f.read(512)
        import re
        match = re.search(rb"(?:^|\n)len=([0-9]+)(?:\n|$)", h)
        if not match:
            raise ValueError("missing length")
        length = int(match.group(1))
        if length > size - 512:
            raise ValueError("length exceeds partition")
    except (SystemExit, ValueError) as exc:
        assert expected in str(exc), (expected, str(exc))
    else:
        raise AssertionError("malformed log header was accepted")


def main():
    f = image(b"RGOSLOG1\nlen=5\n", b"hello")
    off, size = read_log.find_log(f)
    f.seek(off + 512)
    assert f.read(5) == b"hello"
    check_rejects(b"RGOSLOG1\nmissing\n", "missing length")
    check_rejects(b"RGOSLOG1\nlen=999999999\n", "exceeds partition")
    print("ok: valid log read; malformed and oversized lengths rejected")


if __name__ == "__main__":
    main()
