#!/usr/bin/env python3
r"""Print the RG OS boot log that the Smart Pro S build stores on the card (distributions/RGOS/src/init/bootlog.c).

    python3 tools/read_log.py \\.\PhysicalDrive2        (Windows, run as administrator; see Disk Management)
    sudo python3 tools/read_log.py /dev/sdX             (Linux)
    python3 tools/read_log.py RG OS-trimui-smart-pro-s.img

The log sits at the start of the 'boot-resource' partition. Boot the card, wait ~2 minutes, power off, then run this."""
import struct, sys

SECTOR = 512


def find_log(f):
    f.seek(SECTOR)
    hdr = f.read(SECTOR)
    if hdr[:8] != b"EFI PART":
        sys.exit("no GPT on this device (wrong drive?)")
    elba, nent, esz = struct.unpack_from("<QII", hdr, 72)
    f.seek(elba * SECTOR)
    ents = f.read(nent * esz)
    for i in range(nent):
        e = ents[i * esz:(i + 1) * esz]
        if not any(e[:16]):
            continue
        name = e[56:128].decode("utf-16-le", "replace").split("\0")[0]
        if name == "boot-resource":
            return struct.unpack_from("<Q", e, 32)[0] * SECTOR
    sys.exit("no 'boot-resource' partition found")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        off = find_log(f)
        f.seek(off)
        head = f.read(SECTOR)
        if head[:8] != b"RGOSLOG1":
            sys.exit("no RG OS log yet: boot this card on the Smart Pro S, wait ~2 minutes, power off, try again")
        n = int(head.split(b"len=")[1].split(b"\n")[0])
        f.seek(off + SECTOR)
        sys.stdout.write(f.read(n).decode("utf-8", "replace"))


if __name__ == "__main__":
    main()
