#!/usr/bin/env bash
# grab_kmods.sh - copy the kernel modules out of a Knulli card/image so that RG OS can load the display driver.
#
#   sudo tools/grab_kmods.sh <knulli.img | /dev/sdX> <output dir>
#   KMODS_DIR=<output dir> DEVICE=trimui-smart-pro-s ./build.sh
#
# Knulli's root file system is a squashfs file on its big first FAT/ext partition. On the Smart Pro S the
# display stack is probably built as modules that live there, not in the ramdisk, so RG OS needs its own copy.
# Linux only; needs: losetup, mount, find, and `unsquashfs` (apt install squashfs-tools).
# NOT RUN AGAINST A REAL KNULLI S IMAGE: the paths are found with `find`, not assumed. If it reports nothing, run
# it with DEBUG=1 and paste the output.
set -euo pipefail
src="${1:?usage: $0 <knulli.img|/dev/sdX> <output dir>}"; out="${2:?usage: $0 <knulli.img|/dev/sdX> <output dir>}"
[[ $EUID -eq 0 ]] || { echo "run as root (needs losetup/mount)" >&2; exit 1; }
command -v unsquashfs >/dev/null || { echo "need unsquashfs (apt install squashfs-tools)" >&2; exit 1; }
t="$(mktemp -d)"; dev="$src"; loop=""
cleanup() { mountpoint -q "$t/p" 2>/dev/null && umount "$t/p"; [[ -n "$loop" ]] && losetup -d "$loop" || true; rm -rf "$t"; }
trap cleanup EXIT
if [[ -f "$src" ]]; then loop="$(losetup -fP --show "$src")"; dev="$loop"; fi
mkdir -p "$t/p" "$out"
found=0
for part in "${dev}"p[0-9]* "${dev}"[0-9]*; do
    [[ -b "$part" ]] || continue
    mount -o ro "$part" "$t/p" 2>/dev/null || continue
    [[ -n "${DEBUG:-}" ]] && { echo "== $part"; ls "$t/p" | head -20; }
    # 1) modules lying around in plain files
    if mods="$(find "$t/p" -type d -path '*lib/modules/*' -name 'kernel' 2>/dev/null | head -1)" && [[ -n "$mods" ]]; then
        cp -r "$(dirname "$mods")/." "$out/"; found=1
    fi
    # 2) modules inside a squashfs (Batocera/Knulli: boot/batocera)
    while IFS= read -r sq; do
        [[ -n "${DEBUG:-}" ]] && echo "squashfs candidate: $sq"
        if unsquashfs -n -d "$t/sq" -e lib/modules "$sq" >/dev/null 2>&1 || unsquashfs -n -d "$t/sq" "$sq" 'lib/modules' >/dev/null 2>&1; then
            ver="$(ls "$t/sq/lib/modules" 2>/dev/null | head -1)"
            [[ -n "$ver" ]] && { cp -r "$t/sq/lib/modules/$ver/." "$out/"; found=1; }
            rm -rf "$t/sq"
            # firmware for the Wi-Fi / Bluetooth chips (the driver loads fine but finds no radio without it)
            if unsquashfs -n -d "$t/fw" "$sq" lib/firmware >/dev/null 2>&1 && [[ -d "$t/fw/lib/firmware" ]]; then
                mkdir -p "$out/firmware"
                if [[ -n "${FW_ALL:-}" ]]; then cp -r "$t/fw/lib/firmware/." "$out/firmware/"
                else
                    for f in "$t/fw/lib/firmware"/*; do
                        case "$(basename "$f")" in
                            rtlwifi|rtw88|rtw89|rtl_bt|rtl_nic|brcm|cypress|ath*|mediatek|mrvl|aic8800*|aic*|xr*|uwe*|*regulatory*|*.bin|*.hcd|*.txt|*.ini|*.cfg) cp -r "$f" "$out/firmware/" ;;
                        esac
                    done
                fi
                echo "firmware: $(find "$out/firmware" -type f | wc -l) files (FW_ALL=1 copies everything)"
            fi
            rm -rf "$t/fw"
        fi
    done < <(find "$t/p" -maxdepth 3 -type f \( -name 'batocera' -o -name '*.squashfs' -o -name 'rootfs*' \) -size +1M 2>/dev/null)
    umount "$t/p"
    (( found )) && break
done
(( found )) || { echo "no kernel modules found; run again with DEBUG=1 and paste the output" >&2; exit 2; }
n="$(find "$out" -name '*.ko*' | wc -l)"
echo "copied $n modules to $out (modules.dep: $([[ -f "$out/modules.dep" ]] && echo yes || echo no))"
echo "now: KMODS_DIR=$out DEVICE=trimui-smart-pro-s ./build.sh"
