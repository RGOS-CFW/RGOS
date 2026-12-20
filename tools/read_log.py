#!/usr/bin/env python3
r"""Print the RG OS boot log that the Smart Pro S build stores on the card (distributions/RGOS/src/init/bootlog.c).

    python3 tools/read_log.py \\\\.\\PhysicalDrive2        (Windows, run as administrator; see Disk Management)
    sudo python3 tools/read_log.py /dev/sdX             (Linux)
    python3 tools/read_log.py RG OS-trimui-smart-pro-s.img

The log sits at the start of the 'boot-resource' partition. Boot the card, wait ~2 minutes, power off, then run this."""
import re
import struct
import sys

SECTOR = 512
MAX_GPT_ENTRIES = 4096
MAX_ENTRY_SIZE = 4096


def find_log(f):
    f.seek(0, 2)
    image_size = f.tell()
    if image_size < 2 * SECTOR:
        sys.exit("image is too small to contain a GPT header")
    f.seek(SECTOR)
    hdr = f.read(SECTOR)
    if hdr[:8] != b"EFI PART":
        sys.exit("no GPT on this device (wrong drive?)")
    elba, nent, esz = struct.unpack_from("<QII", hdr, 72)
    if not nent or nent > MAX_GPT_ENTRIES or esz < 128 or esz > MAX_ENTRY_SIZE:
        sys.exit("invalid GPT partition-entry dimensions")
    entries_size = nent * esz
    entries_off = elba * SECTOR
    if entries_off > image_size or entries_size > image_size - entries_off:
        sys.exit("GPT partition-entry array extends beyond the image")
    f.seek(entries_off)
    ents = f.read(entries_size)
    if len(ents) != entries_size:
        sys.exit("truncated GPT partition-entry array")
    for i in range(nent):
        e = ents[i * esz:(i + 1) * esz]
        if not any(e[:16]):
            continue
        name = e[56:128].decode("utf-16-le", "replace").split("\0")[0]
        if name == "boot-resource":
            first, last = struct.unpack_from("<QQ", e, 32)
            if first > last or last >= image_size // SECTOR:
                sys.exit("invalid boot-resource partition bounds")
            return first * SECTOR, (last - first + 1) * SECTOR
    sys.exit("no 'boot-resource' partition found")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        off, partition_size = find_log(f)
        f.seek(off)
        head = f.read(SECTOR)
        if head[:8] != b"RGOSLOG1":
            sys.exit("no RG OS log yet: boot this card on the Smart Pro S, wait ~2 minutes, power off, try again")
        match = re.search(rb"(?:^|\n)len=([0-9]+)(?:\n|$)", head)
        if not match:
            sys.exit("invalid RG OS log header: missing length")
        n = int(match.group(1))
        if n > partition_size - SECTOR:
            sys.exit("invalid RG OS log header: log length exceeds boot-resource partition")
        f.seek(off + SECTOR)
        data = f.read(n)
        if len(data) != n:
            sys.exit("truncated RG OS log payload")
        sys.stdout.write(data.decode("utf-8", "replace"))


if __name__ == "__main__":
    main()
