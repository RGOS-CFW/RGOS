#!/usr/bin/env bash
#
# build.sh - orchestrates the build of a minimal bootable SD card image for Allwinner handhelds
# (default: TrimUI Smart Pro, A133) that boots straight into the RG OS frontend and stays there.
#
# What is taken from Knulli (official release image, binary blobs):
#   * boot0 + boot_package (U-Boot + device tree)   -> everything before partition 1
#   * the GPT partition table
#   * boot.img  (Android boot image: BSP kernel + device-specific DTB)
#   * env.img   (U-Boot environment)
#
# What is ours:
#   * src/: a single static /init (C) made of three parts, packed as a gzip cpio and used
#     as the boot.img ramdisk:
#       init.c      PID 1: mounts, finds /dev/fb0, runs the ~30 fps frame loop, feeds the watchdog
#       canvas.c    framebuffer drawing layer (pixel formats, panel rotation)
#       frontend.c  the frontend: animated hell-themed background (simulated flames + particle embers)
#       launcher.c  the four menu buttons (Games, Settings, Restart, Power Off), drawn procedurally,
#                   plus the pulsing selection highlight
#       menu.c      the empty Games / Settings screens (panel + title)
#       input.c     controller input via evdev (d-pad / stick / shoulders / A, B, Start)
#       font.c      5x7 pixel font used for the button labels
#   * a rewritten kernel command line (panic=0, rdinit=/init)
#   * tools/knulli_tool.py: image fetching, boot.img repacking, cpio packing
#     and final assembly
#
#   * packages/: Rocknix-style package recipes (package.mk), built from source by tools/pkg.sh with
#     the cross compiler: RetroArch, the NES core (FCEUmm) and their libraries (SDL 1.2, ALSA).
#     They are staged into $WORK/rootfs together with the glibc runtime and overlay/, and that
#     rootfs is packed into the same ramdisk as /init. NES games are read from roms/nes on the
#     SHARE partition and started by the frontend.
#   * the SHARE partition (the one named SHARE in Knulli's partition table) is formatted FAT32.
#
# Knulli's own ramdisk and rootfs are never used or written to the image.
#
# Usage:   ./build.sh
# Needs:   curl python3 gzip make patch pkg-config bzip2 + an aarch64 cross compiler
#          (Debian/Ubuntu: apt install gcc-aarch64-linux-gnu libc6-dev-arm64-cross make patch
#           pkg-config bzip2 autotools-dev dosfstools mtools)
# Env:     DEVICE=trimui-smart-pro  Knulli device name (see Knulli release assets)
#          KNULLI_SOC=a133          SoC name in the asset name (auto from DEVICE)
#          KNULLI_TAG=20260511      Knulli release tag
#          KNULLI_CODENAME=scarab   Knulli release codename used in the asset name
#          KNULLI_IMG_URL=...       full URL of a Knulli .img.gz (overrides the above)
#          KNULLI_ENV=1             copy Knulli's U-Boot env partition (0 = skip)
#          CROSS_COMPILE=aarch64-linux-gnu-
#          CMDLINE="..."            kernel command line (merged with Knulli's unless CMDLINE_MERGE=0)
#          PACKAGES="libretro-fceumm retroarch"   packages to build (their dependencies come along);
#                                                 PACKAGES="" builds the frontend only, no emulator
#          SHARE_MIB=256            size of the FAT32 filesystem written to the SHARE partition (0 = leave it)
#          WORK=./work OUT=./out
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

DEVICE="${DEVICE:-trimui-smart-pro}"
# Knulli asset names are knulli-<soc>-<device>-<codename>-<tag>.img.gz
if [[ -z "${KNULLI_SOC:-}" ]]; then
    case "$DEVICE" in
        trimui-smart-pro|trimui-brick|powkiddy-v90s|powkiddy-v20) KNULLI_SOC=a133 ;;
        *) KNULLI_SOC=h700 ;;
    esac
fi
KNULLI_TAG="${KNULLI_TAG:-20260511}"
KNULLI_CODENAME="${KNULLI_CODENAME:-scarab}"
KNULLI_IMG_URL="${KNULLI_IMG_URL:-https://github.com/knulli-cfw/knulli-linux/releases/download/${KNULLI_TAG}/knulli-${KNULLI_SOC}-${DEVICE}-${KNULLI_CODENAME}-${KNULLI_TAG}.img.gz}"
KNULLI_ENV="${KNULLI_ENV:-1}"
CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}"
# console=tty0 last => /dev/console is the handheld's screen; ttyS0 is the UART.
CMDLINE="${CMDLINE:-console=ttyS0,115200 console=tty0 loglevel=4 panic=0 rdinit=/init}"
# 1 = keep Knulli's hardware-specific kernel args (minus root/init/console/panic)
CMDLINE_MERGE="${CMDLINE_MERGE:-1}"
WORK="${WORK:-$ROOT/work}"
OUT="${OUT:-$ROOT/out}"

SRC="$ROOT/src"              # C sources (our /init)
TOOLS="$ROOT/tools"          # helper scripts (trusted)
KNULLI_DIR="$WORK/knulli"    # downloaded, untrusted data
RD_FILE="$WORK/ramdisk.cpio.gz"
ROOTFS="$WORK/rootfs"        # staged by tools/pkg.sh + stage_rootfs
PACKAGES="${PACKAGES-libretro-fceumm retroarch}"
SHARE_MIB="${SHARE_MIB:-256}"

log() { printf '\n==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

check_deps() {
    local missing=() c
    local pk=()
    [[ -n "$PACKAGES" ]] && pk=(make patch pkg-config bzip2 tar "${CROSS_COMPILE}readelf")
    for c in curl python3 gzip sha256sum "${CROSS_COMPILE}gcc" "${pk[@]}"; do
        command -v "$c" >/dev/null 2>&1 || missing+=("$c")
    done
    ((${#missing[@]} == 0)) || die "missing tools: ${missing[*]}"
}

# ---------------------------------------------------------------------------
is_elf() { [[ "$(LC_ALL=C head -c4 "$1" 2>/dev/null | od -An -tx1 | tr -d ' \n')" == 7f454c46 ]]; }

build_packages() {
    [[ -n "$PACKAGES" ]] || { log "PACKAGES is empty: building the frontend without an emulator"; return 0; }
    log "Building packages: $PACKAGES"
    # shellcheck disable=SC2086
    WORK="$WORK" CROSS_COMPILE="$CROSS_COMPILE" PKG_DIRS="$ROOT/packages" \
        bash "$TOOLS/pkg.sh" build $PACKAGES
}

# glibc runtime for the dynamically linked packages (our own /init is static), overlay/, strip.
stage_rootfs() {
    [[ -n "$PACKAGES" ]] || return 0
    log "Staging the root filesystem in $ROOTFS"
    local lib path dir found
    mkdir -p "$ROOTFS/lib" "$ROOTFS/usr/lib"
    for lib in ld-linux-aarch64.so.1 libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 \
               libutil.so.1 libgcc_s.so.1; do
        path="$("${CROSS_COMPILE}gcc" -print-file-name="$lib")"
        if [[ "$path" != /* || ! -e "$path" ]]; then          # gcc prints the bare name when it finds nothing
            path=""
            for dir in "/usr/${CROSS_COMPILE%-}/lib" "/usr/lib/${CROSS_COMPILE%-}"; do
                [[ -e "$dir/$lib" ]] && { path="$dir/$lib"; break; }
            done
        fi
        if [[ -z "$path" ]]; then echo "warning: $lib not found in the cross toolchain" >&2; continue; fi
        cp -L "$path" "$ROOTFS/lib/$lib"
    done
    [[ -d "$ROOT/overlay" ]] && cp -a "$ROOT/overlay"/. "$ROOTFS"/
    find "$ROOTFS" -name .keep -delete

    local f
    while IFS= read -r -d '' f; do                            # strip every ELF file
        if is_elf "$f"; then "${CROSS_COMPILE}strip" --strip-unneeded -R .comment -R .note -R .note.gnu.build-id "$f" 2>/dev/null || true; fi
    done < <(find "$ROOTFS" -type f -print0)

    # Every shared library an ELF file needs must be in the rootfs, or it fails at runtime.
    local missing=0 needed
    while IFS= read -r -d '' f; do
        is_elf "$f" || continue
        while read -r needed; do
            [[ -e "$ROOTFS/lib/$needed" || -e "$ROOTFS/usr/lib/$needed" ]] && continue
            echo "missing library: $needed (needed by ${f#"$ROOTFS"})" >&2
            missing=1
        done < <("${CROSS_COMPILE}readelf" -d "$f" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
    done < <(find "$ROOTFS" -type f -print0)
    if ((missing)) && [[ "${SKIP_NEEDED_CHECK:-0}" != 1 ]]; then
        die "libraries missing from the rootfs (see above; SKIP_NEEDED_CHECK=1 to ignore)"
    fi
    du -sh "$ROOTFS" | sed 's/^/rootfs size: /'
    echo "largest files in the rootfs (the ramdisk must stay under ~3.8 MB gzipped):"
    find "$ROOTFS" -type f -size +100k -exec ls -l {} + | awk '{print "  " $5 "\t" $9}' | sort -rn | head -15
}

build_ramdisk() {
    log "Compiling /init and packing the ramdisk"
    mkdir -p "$WORK"
    "${CROSS_COMPILE}gcc" -static -Os -Wall -o "$WORK/init" "$SRC"/*.c
    "${CROSS_COMPILE}strip" "$WORK/init" 2>/dev/null || true
    local rf=()
    [[ -n "$PACKAGES" && -d "$ROOTFS" ]] && rf=(--rootfs "$ROOTFS")
    python3 -I "$TOOLS/knulli_tool.py" cpio --init "$WORK/init" "${rf[@]}" --output "$RD_FILE"
}

fetch_knulli() {
    log "Fetching boot files from Knulli image: $KNULLI_IMG_URL"
    rm -rf "$KNULLI_DIR"
    local try rc
    for try in 1 2 3; do
        rc=0
        python3 -I "$TOOLS/knulli_tool.py" fetch --url "$KNULLI_IMG_URL" \
            --outdir "$KNULLI_DIR" --env "$KNULLI_ENV" || rc=$?
        ((rc == 0)) && return 0
        # Exit code 2 = image layout not understood: deterministic, don't retry.
        if ((rc == 2)); then
            die "Knulli image layout not understood (see diagnostics above)"
        fi
        echo "fetch attempt $try failed (rc=$rc)" >&2
        sleep $((try * 5))
    done
    die "could not extract boot files from the Knulli image (is DEVICE/KNULLI_TAG right?)"
}

assemble_image() {
    log "Repacking boot.img and assembling SD card image"
    mkdir -p "$OUT"
    python3 -I "$TOOLS/knulli_tool.py" repack \
        --input "$KNULLI_DIR/boot.img" \
        --ramdisk "$RD_FILE" \
        --cmdline "$CMDLINE" --merge-cmdline "$CMDLINE_MERGE" \
        --output "$OUT/boot.img"
    local img="$OUT/rgos-${DEVICE}.img"
    python3 -I "$TOOLS/knulli_tool.py" assemble \
        --knulli-dir "$KNULLI_DIR" --boot "$OUT/boot.img" --output "$img" --share-mib "$SHARE_MIB"
    gzip -f -6 "$img"
    (cd "$OUT" && sha256sum -- *.img.gz boot.img > SHA256SUMS)
    log "Done. Artifacts in $OUT:"
    ls -lh "$OUT"
    echo
    echo "Flash with: gzip -dc $OUT/rgos-${DEVICE}.img.gz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress"
}

main() {
    check_deps
    build_packages
    stage_rootfs
    build_ramdisk
    fetch_knulli
    assemble_image
}

main "$@"
