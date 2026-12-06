#!/usr/bin/env python3
"""Helpers for build.sh: stream the interesting head of a Knulli image,
repack its Android boot.img with a new ramdisk/cmdline, assemble the result."""
import argparse
import gzip
import hashlib
import json
import os
import struct
import sys
import urllib.request

SECTOR = 512
MIB = 1 << 20
HDR_FMT = "<8s9II16s512s32s1024s"   # Android boot header v0 (+dt_size at offset 40)
HDR_SIZE = struct.calcsize(HDR_FMT)  # 1632


def die(msg, code=1):
    sys.stdout.flush()
    print(f"error: {msg}", file=sys.stderr, flush=True)
    sys.exit(code)


def dump_head(head):
    """Diagnostics printed when the partition table cannot be understood."""
    print("--- diagnostics: first sectors of the Knulli image ---", flush=True)
    print(f"sector0 signature (510..512): {head[510:512].hex()}", flush=True)
    for i in range(4):
        print(f"  mbr entry {i + 1}: {head[446 + 16 * i:462 + 16 * i].hex()}", flush=True)
    print(f"sector1 first 16 bytes: {head[SECTOR:SECTOR + 16]!r}", flush=True)
    if head[SECTOR:SECTOR + 8] == b"EFI PART":
        print(f"gpt header: {head[SECTOR:SECTOR + 92].hex()}", flush=True)
        el, n, es = gpt_info(head)
        print(f"gpt entries_lba={el} num={n} esize={es} head_len={len(head)}", flush=True)
        for i in range(min(n, 8)):
            o = el * SECTOR + i * es
            print(f"  gpt entry {i + 1}: {head[o:o + 128].hex()}", flush=True)
    print("hexdump of first 128 bytes:", flush=True)
    print(head[:128].hex(" ", 16), flush=True)


def pad(n, page):
    return (n + page - 1) // page * page


class Stream:
    """Sequential reader over a gzip stream (never needs the whole image)."""

    def __init__(self, raw):
        self.f = gzip.GzipFile(fileobj=raw)
        self.pos = 0

    def read(self, n):
        buf = bytearray()
        while len(buf) < n:
            chunk = self.f.read(min(n - len(buf), MIB))
            if not chunk:
                die("Knulli image stream ended early")
            buf += chunk
        self.pos += n
        return bytes(buf)

    def skip(self, n):
        while n > 0:
            chunk = self.f.read(min(n, MIB))
            if not chunk:
                die("Knulli image stream ended early")
            n -= len(chunk)
            self.pos += len(chunk)


def gpt_info(head):
    hdr = head[SECTOR:2 * SECTOR]
    entries_lba, = struct.unpack_from("<Q", hdr, 72)
    n, esize = struct.unpack_from("<II", hdr, 80)
    return entries_lba, n, esize


def gpt_bytes_needed(head):
    """Bytes of the image needed to hold the whole primary GPT entry array."""
    if head[SECTOR:SECTOR + 8] != b"EFI PART":
        return 0
    entries_lba, n, esize = gpt_info(head)
    if esize < 128 or esize > 1024 or n > 1024:
        return 0
    return entries_lba * SECTOR + n * esize


def _parse_gpt(head):
    parts = []
    entries_lba, n, esize = gpt_info(head)
    print(f"GPT header: entries_lba={entries_lba} num_entries={n} entry_size={esize}", flush=True)
    if esize < 128 or esize > 1024:
        return parts
    base = entries_lba * SECTOR
    for i in range(n):
        off = base + i * esize
        # Allwinner boot0 lives at 8 KiB; if the entry array sits in front of
        # it, it overlays the unused tail, so never read entries from there.
        if base < 8192 and off + esize > 8192:
            break
        if off + esize > len(head):
            break
        e = head[off:off + esize]
        if e[:16] == bytes(16):
            continue
        first, last = struct.unpack_from("<QQ", e, 32)
        if first > last:
            continue
        name = e[56:128].decode("utf-16-le", "ignore").split("\0")[0]
        parts.append({"index": i + 1, "name": name, "start": first, "end": last})
    return parts


def _parse_mbr(head):
    parts = []
    for i in range(4):
        e = head[446 + 16 * i:462 + 16 * i]
        ptype = e[4]
        start, size = struct.unpack_from("<II", e, 8)
        # Raw partitions (boot.img, U-Boot env) are often written with type
        # 0x00, so only the size decides whether an entry is in use. 0xEE is
        # the GPT protective entry, never a real partition.
        if size and start and ptype != 0xEE:
            parts.append({"index": i + 1, "name": f"mbr-type-{ptype:02x}",
                          "start": start, "end": start + size - 1})
    return parts


def parse_partitions(head):
    """Return partitions as [{'index','name','start','end'}] (LBA), GPT then MBR."""
    parts = []
    if head[SECTOR:SECTOR + 8] == b"EFI PART":
        parts = _parse_gpt(head)
    if not parts and head[510:512] == b"\x55\xaa":
        parts = _parse_mbr(head)
    if not parts:
        dump_head(head)
        die("no usable GPT or MBR partitions found at start of Knulli image", 2)
    return sorted(parts, key=lambda p: p["start"])


def parse_bootimg(b):
    if b[:8] != b"ANDROID!":
        die("not an Android boot image (missing ANDROID! magic)", 2)
    (ksz, kaddr, rsz, raddr, ssz, saddr, taddr, page, dtsz,
     osver, name, cmdline, _id, extra) = struct.unpack_from(HDR_FMT, b, 0)[1:]
    # Offset 40 is header_version in AOSP and dt_size in the legacy/Allwinner
    # layout. 0 is valid for both (v0 header, no DT section: the DTB comes from
    # U-Boot's boot_package), so only 1..4 means a real AOSP v1-v4 header,
    # which has a different layout this tool does not handle.
    if 1 <= dtsz <= 4:
        die(f"boot.img header looks like AOSP v{dtsz}, which this tool does not support", 2)
    if page < 2048 or page & (page - 1):
        die(f"implausible boot.img page size {page}", 2)
    off = page
    sections = []
    for size in (ksz, rsz, ssz, dtsz):
        sections.append(b[off:off + size])
        if len(sections[-1]) != size:
            die("boot.img is truncated", 2)
        off += pad(size, page)
    return {
        "kernel": sections[0], "ramdisk": sections[1], "second": sections[2], "dt": sections[3],
        "kaddr": kaddr, "raddr": raddr, "saddr": saddr, "taddr": taddr, "page": page,
        "osver": osver, "name": name, "extra": extra,
        "cmdline": cmdline.split(b"\0")[0].decode("ascii", "replace"),
        "total": off,
    }


def bootimg_total_size(first_page_bytes):
    """Size in bytes of a boot.img given at least its first 2 KiB."""
    if first_page_bytes[:8] != b"ANDROID!":
        die("partition 1 does not start with an Android boot image", 2)
    f = struct.unpack_from(HDR_FMT, first_page_bytes, 0)
    ksz, rsz, ssz, page, dtsz = f[1], f[3], f[5], f[8], f[9]
    return page + sum(pad(x, page) for x in (ksz, rsz, ssz, dtsz))


DROP_PREFIXES = ("root=", "rootfstype=", "rootflags=", "rootwait", "init=", "rdinit=",
                 "panic=", "console=", "loglevel=", "ro", "rw", "quiet", "splash",
                 "initrd=", "androidboot.selinux", "earlycon")


def merge_cmdline(knulli, ours):
    """Keep the vendor kernel's hardware tokens (cma=, clk_ignore_unused, ...),
    drop anything that points at Knulli's rootfs/console, then append ours."""
    kept = [t for t in knulli.split() if not t.startswith(DROP_PREFIXES) and t not in ("ro", "rw")]
    return " ".join(kept + ours.split())


def build_bootimg(info, ramdisk, cmdline):
    cmd = cmdline.encode("ascii")
    if len(cmd) > 511:
        die("kernel cmdline longer than 511 bytes")
    sha = hashlib.sha1()
    for blob in (info["kernel"], ramdisk, info["second"], info["dt"]):
        sha.update(blob)
        sha.update(struct.pack("<I", len(blob)))
    img_id = sha.digest().ljust(32, b"\0")
    hdr = struct.pack(
        HDR_FMT, b"ANDROID!",
        len(info["kernel"]), info["kaddr"], len(ramdisk), info["raddr"],
        len(info["second"]), info["saddr"], info["taddr"], info["page"], len(info["dt"]),
        info["osver"], info["name"], cmd.ljust(512, b"\0"), img_id, info["extra"])
    page = info["page"]
    out = bytearray(hdr.ljust(page, b"\0"))
    for blob in (info["kernel"], ramdisk, info["second"], info["dt"]):
        out += blob.ljust(pad(len(blob), page), b"\0")
    return bytes(out)


def cmd_fetch(a):
    os.makedirs(a.outdir, exist_ok=True)
    max_bytes = int(a.max_gib * (1 << 30))
    req = urllib.request.Request(a.url, headers={"User-Agent": "rgos-build"})
    with urllib.request.urlopen(req, timeout=60) as resp:
        s = Stream(resp)
        head = s.read(MIB)
        need = gpt_bytes_needed(head)
        if need > len(head):
            if need > 64 * MIB:
                die(f"GPT entry array at implausible offset {need}", 2)
            head += s.read(pad(need, SECTOR) - len(head))
        parts = parse_partitions(head)
        print("Knulli partition table:")
        for p in parts:
            print(f"  #{p['index']} {p['name']!r:20} start={p['start'] * SECTOR:>12} "
                  f"size={(p['end'] - p['start'] + 1) * SECTOR:>12}")
        if len(parts) < 2:
            dump_head(head)
            die("expected at least 2 partitions (boot + env) in the Knulli image", 2)
        p1, p2 = parts[0], parts[1]
        p1_off, p1_size = p1["start"] * SECTOR, (p1["end"] - p1["start"] + 1) * SECTOR
        p2_off, p2_size = p2["start"] * SECTOR, (p2["end"] - p2["start"] + 1) * SECTOR
        if p1_off < len(head) or p1_off > max_bytes:
            die(f"unexpected partition 1 offset {p1_off} (already read {len(head)})", 2)

        # Everything before partition 1: boot0, boot_package, GPT.
        head += s.read(p1_off - len(head))
        first = s.read(4096)
        total = bootimg_total_size(first)
        boot = first + s.read(max(0, total - 4096))
        boot = boot[:total]
        info = parse_bootimg(boot)
        print(f"Knulli boot.img: {len(boot)} bytes, page {info['page']}, "
              f"ramdisk {len(info['ramdisk'])}, dtb {len(info['dt'])}")
        print(f"Knulli cmdline : {info['cmdline']}")

        env = b""
        if a.env:
            consumed = p1_off + len(boot)
            if p2_off + min(p2_size, 64 * MIB) > max_bytes or p2_off < consumed:
                print("note: env partition too far away / overlapping; skipping env copy")
            else:
                s.skip(p2_off - consumed)
                env = s.read(min(p2_size, 64 * MIB))

    with open(os.path.join(a.outdir, "head.bin"), "wb") as f:
        f.write(head[:p1_off])
    with open(os.path.join(a.outdir, "boot.img"), "wb") as f:
        f.write(boot)
    if env:
        with open(os.path.join(a.outdir, "env.img"), "wb") as f:
            f.write(env)
    with open(os.path.join(a.outdir, "layout.json"), "w") as f:
        json.dump({"p1_offset": p1_off, "p1_size": p1_size,
                   "p2_offset": p2_off, "p2_size": p2_size, "env": bool(env),
                   "partitions": [{"name": p["name"], "start": p["start"], "end": p["end"]} for p in parts]}, f)


def cmd_repack(a):
    with open(a.input, "rb") as f:
        info = parse_bootimg(f.read())
    with open(a.ramdisk, "rb") as f:
        ramdisk = f.read()
    cmdline = merge_cmdline(info["cmdline"], a.cmdline) if a.merge_cmdline else a.cmdline
    print(f"Knulli cmdline : {info['cmdline']}")
    print(f"Final cmdline  : {cmdline}")
    new = build_bootimg(info, ramdisk, cmdline)
    # Round-trip check: kernel + dtb untouched, ramdisk/cmdline as requested.
    chk = parse_bootimg(new)
    assert chk["kernel"] == info["kernel"] and chk["dt"] == info["dt"], "kernel/dtb changed"
    assert chk["ramdisk"] == ramdisk and chk["cmdline"] == cmdline, "ramdisk/cmdline mismatch"
    assert chk["total"] == len(new), "size mismatch"
    with open(a.output, "wb") as f:
        f.write(new)
    print(f"boot.img repacked: {len(new)} bytes, ramdisk {len(ramdisk)}")


def add_share_partition(head, mib):
    """Make sure the primary GPT has a partition named SHARE. Knulli's table has none (boot, env,
    env-redund, boot-resource, userdata), so the last partition (userdata) is renamed SHARE. When the
    one before it is the huge boot-resource partition (it is never written to the image, so it is
    just empty space), that is cut down to 16 MiB and SHARE slides down behind it, which keeps the
    image small. GPT entry array and header CRCs are recomputed. Returns (head, partition) or
    (head, None) with a warning."""
    import zlib
    if head[SECTOR:SECTOR + 8] != b"EFI PART":
        print("warning: Knulli image has no GPT; cannot create the SHARE partition.", flush=True)
        return head, None
    parts = parse_partitions(head)
    for p in parts:
        if p["name"].upper() == "SHARE":
            return head, p
    if len(parts) < 3:
        print("warning: Knulli's partition table is too small to take a SHARE partition from.", flush=True)
        return head, None
    entries_lba, n, esize = gpt_info(head)
    base = entries_lba * SECTOR
    if base + n * esize > len(head) or esize < 128:
        print("warning: GPT entry array is not fully inside the saved head; no SHARE partition.", flush=True)
        return head, None
    hdr = bytearray(head[SECTOR:2 * SECTOR])
    hsize, = struct.unpack_from("<I", hdr, 12)
    first_usable, last_usable = struct.unpack_from("<QQ", hdr, 40)

    ordered = sorted(parts, key=lambda p: p["start"])
    target = ordered[-1]
    prev = ordered[-2]
    start, end = target["start"], target["end"]
    new_prev_end = None
    if prev["name"] == "boot-resource" and (prev["end"] - prev["start"] + 1) * SECTOR > 64 * MIB:
        new_prev_end = prev["start"] + 16 * MIB // SECTOR - 1
        start = new_prev_end + 1
        end = last_usable                                     # the room the shrink freed may be used
    want = mib * MIB // SECTOR
    end = min(end, start + want - 1)
    if end <= start:
        print("warning: no room for a SHARE partition.", flush=True)
        return head, None

    buf = bytearray(head)
    def put_entry(idx, first=None, last=None, name=None):
        o = base + (idx - 1) * esize
        if first is not None:
            struct.pack_into("<Q", buf, o + 32, first)
        if last is not None:
            struct.pack_into("<Q", buf, o + 40, last)
        if name is not None:
            buf[o + 56:o + 128] = name.encode("utf-16-le").ljust(72, b"\0")[:72]
    if new_prev_end is not None:
        put_entry(prev["index"], last=new_prev_end)
    put_entry(target["index"], first=start, last=end, name="SHARE")

    struct.pack_into("<I", hdr, 88, zlib.crc32(bytes(buf[base:base + n * esize])) & 0xFFFFFFFF)
    struct.pack_into("<I", hdr, 16, 0)
    struct.pack_into("<I", hdr, 16, zlib.crc32(bytes(hdr[:hsize])) & 0xFFFFFFFF)
    buf[SECTOR:SECTOR + len(hdr)] = hdr
    print(f"GPT: partition #{target['index']} ('{target['name']}') is now SHARE, "
          f"LBA {start}-{end} ({(end - start + 1) * SECTOR // MIB} MiB)"
          + (f"; #{prev['index']} ('{prev['name']}') cut to 16 MiB" if new_prev_end is not None else ""),
          flush=True)
    return bytes(buf), {"index": target["index"], "name": "SHARE", "start": start, "end": end}


def make_share(part, mib):
    """Build a FAT32 filesystem for the SHARE partition. Returns (byte offset, image bytes) or None
    (with a warning) if it cannot be done."""
    import shutil
    import subprocess
    import tempfile
    if not part:
        return None
    for tool in ("mkfs.vfat", "mmd"):
        if not shutil.which(tool, path=os.environ.get("PATH", "") + ":/sbin:/usr/sbin"):
            print(f"warning: {tool} not found (apt install dosfstools mtools): "
                  "SHARE partition left unformatted.", flush=True)
            return None
    size = min((part["end"] - part["start"] + 1) * SECTOR, mib * MIB)
    size -= size % SECTOR
    with tempfile.TemporaryDirectory() as td:
        img = os.path.join(td, "share.img")
        with open(img, "wb") as f:
            f.truncate(size)
        mkfs = shutil.which("mkfs.vfat", path=os.environ.get("PATH", "") + ":/sbin:/usr/sbin")
        subprocess.run([mkfs, "-F", "32", "-n", "SHARE", img], check=True,
                       stdout=subprocess.DEVNULL)
        subprocess.run(["mmd", "-i", img, "::roms", "::roms/nes", "::saves", "::states", "::bios"],
                       check=True)
        with open(img, "rb") as f:
            data = f.read()
    print(f"SHARE: FAT32, {size // MIB} MiB at sector {part['start']} "
          f"(partition is {(part['end'] - part['start'] + 1) * SECTOR // MIB} MiB)", flush=True)
    return part["start"] * SECTOR, data


def cmd_assemble(a):
    with open(os.path.join(a.knulli_dir, "layout.json")) as f:
        lay = json.load(f)
    with open(os.path.join(a.knulli_dir, "head.bin"), "rb") as f:
        head = f.read()
    with open(a.boot, "rb") as f:
        boot = f.read()
    if len(head) != lay["p1_offset"]:
        die("head.bin size does not match partition 1 offset")
    share_part = None
    if a.share_mib:
        head, share_part = add_share_partition(head, a.share_mib)
        if share_part is None:
            die("could not create the SHARE partition (see warning above); "
                "SHARE_MIB=0 builds an image without one")
    if len(boot) > lay["p1_size"]:
        die(f"boot.img ({len(boot)} B) does not fit partition 1 ({lay['p1_size']} B)")
    with open(a.output, "wb") as out:
        out.write(head)
        out.write(boot)
        env_path = os.path.join(a.knulli_dir, "env.img")
        if lay["env"] and os.path.exists(env_path):
            out.seek(lay["p2_offset"])
            with open(env_path, "rb") as f:
                out.write(f.read())
        end = out.tell()
        share = make_share(share_part, a.share_mib) if share_part else None
        if share:
            off, data = share
            if off < end:
                die(f"SHARE partition at {off} overlaps the data written so far ({end})")
            out.seek(off)
            out.write(data)
            end = out.tell()
        out.truncate(pad(end, SECTOR))
    print(f"image written: {a.output} ({os.path.getsize(a.output)} bytes)")


def newc(ino, name, mode, rmaj, rmin, data):
    nm = name.encode() + b"\0"
    out = b"070701" + b"".join(b"%08X" % v for v in (
        ino, mode, 0, 0, 1, 0, len(data), 0, 0, rmaj, rmin, len(nm), 0))
    return out + nm + b"\0" * (-(110 + len(nm)) % 4) + data + b"\0" * (-len(data) % 4)


def rootfs_entries(root):
    """Walk a staged root filesystem: (name, mode, data) for dirs, files and symlinks."""
    root = os.path.abspath(root)
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        rel = os.path.relpath(dirpath, root)
        for name in dirnames + sorted(filenames):
            full = os.path.join(dirpath, name)
            arc = name if rel == "." else os.path.join(rel, name)
            st = os.lstat(full)
            if os.path.islink(full):
                yield arc, 0o120777, os.readlink(full).encode()
            elif os.path.isdir(full):
                yield arc, 0o040000 | (st.st_mode & 0o7777), b""
            elif os.path.isfile(full):
                with open(full, "rb") as f:
                    yield arc, 0o100000 | (st.st_mode & 0o7777), f.read()


def cmd_cpio(a):
    """Pack /init, the bare directory skeleton and (optionally) a staged rootfs into a gzip'd newc cpio."""
    with open(a.init, "rb") as f:
        init = f.read()
    ents = [  # name, mode, rdev major, rdev minor, data
        ("dev", 0o040755, 0, 0, b""),
        ("proc", 0o040755, 0, 0, b""),
        ("sys", 0o040755, 0, 0, b""),
        ("tmp", 0o041777, 0, 0, b""),                  # tmpfs is mounted over it
        ("share", 0o040755, 0, 0, b""),                # the SHARE partition is mounted here
        ("dev/console", 0o020600, 5, 1, b""),   # kernel opens this before init runs
    ]
    seen = {e[0] for e in ents}
    if a.rootfs:
        for name, mode, data in rootfs_entries(a.rootfs):
            if name in seen or name == "init":
                continue
            seen.add(name)
            ents.append((name, mode, 0, 0, data))
    ents.append(("init", 0o100755, 0, 0, init))
    out = bytearray()
    for ino, (name, mode, rmaj, rmin, data) in enumerate(ents, 1):
        out += newc(ino, name, mode, rmaj, rmin, data)
    out += newc(0, "TRAILER!!!", 0, 0, 0, b"")
    with open(a.output, "wb") as f:
        f.write(gzip.compress(bytes(out), 9, mtime=0))
    print(f"ramdisk written: {a.output} ({os.path.getsize(a.output)} bytes, {len(ents)} entries)")


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    f = sub.add_parser("fetch")
    f.add_argument("--url", required=True)
    f.add_argument("--outdir", required=True)
    f.add_argument("--env", type=int, default=1)
    f.add_argument("--max-gib", type=float, default=8.0)
    f.set_defaults(fn=cmd_fetch)
    r = sub.add_parser("repack")
    r.add_argument("--input", required=True)
    r.add_argument("--ramdisk", required=True)
    r.add_argument("--cmdline", required=True)
    r.add_argument("--output", required=True)
    r.add_argument("--merge-cmdline", type=int, default=0)
    r.set_defaults(fn=cmd_repack)
    m = sub.add_parser("assemble")
    m.add_argument("--knulli-dir", required=True)
    m.add_argument("--boot", required=True)
    m.add_argument("--output", required=True)
    m.add_argument("--share-mib", type=int, default=0,
                   help="format the SHARE partition as FAT32, this many MiB (0 = leave it alone)")
    m.set_defaults(fn=cmd_assemble)
    c = sub.add_parser("cpio")
    c.add_argument("--init", required=True)
    c.add_argument("--rootfs", help="staged root filesystem to include (libraries, RetroArch, cores)")
    c.add_argument("--output", required=True)
    c.set_defaults(fn=cmd_cpio)
    a = ap.parse_args()
    a.fn(a)


if __name__ == "__main__":
    main()
