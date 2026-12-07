#!/usr/bin/env bash
#
# build.sh - build a minimal bootable SD card image for Allwinner handhelds
# (default: TrimUI Smart Pro, A133) that boots straight into a tiny launcher:
# four rounded square buttons (Games, Settings, Restart, Power off) navigated
# with the serial gamepad (and the debug UART console).
#
# What is taken from Knulli (official release image, binary blobs):
#   * boot0 + boot_package (U-Boot + device tree)   -> everything before partition 1
#   * the GPT partition table
#   * boot.img  (Android boot image: BSP kernel + device-specific DTB)
#   * env.img   (U-Boot environment)
#
# What is ours:
#   * a small static /init (PID 1: mounts, SoC watchdog, first-boot job) plus the static
#     rgos-launcher frontend (draws the launcher on /dev/fb0, reads the serial pad, starts games),
#     packed as a gzip cpio and used as the boot.img ramdisk
#   * a rewritten kernel command line (panic=0, rdinit=/init)
#   * first-boot setup in /init (share.c): on the SD card it booted from it shrinks Knulli's
#     unused boot-resource/userdata partitions to 64 MiB each and creates an empty exFAT
#     partition "SHARE" in all the space behind them (runs once; see share.c for the safety checks)
#   * a FAT32 boot partition (partition 1) holding the repacked boot.img as BOOT.IMG, and
#     Knulli's U-Boot environment patched so boot_normal loads it with fatload instead of
#     reading the raw partition (BOOT_FS=raw keeps the old raw layout)
#
#   * RetroArch + the fceumm NES, Atari 2600 (stella2014) and Atari 5200 (a5200) and Atari 7800 (prosystem) cores plus the Game Boy / Game Boy Color core (gambatte), the Game Boy Advance core (mgba) and the Capcom CPS1/CPS2/CPS3 arcade cores (fbalpha2012_cps1/2/3) and FinalBurn Neo (fbneo), built from source and packed into a payload together with
#     the few glibc libraries they need (/bin/retroarch, /lib/fceumm_libretro.so, /etc/retroarch.cfg).
#     RetroArch gets a tiny extra video driver ("rgos", writes straight to /dev/fb0). The serial
#     pad is mirrored into a uinput gamepad while a game runs. Games menu: pick a system, then a
#     game from /share/roms/<system>/ on the SHARE partition (NES: roms/nes). Select+Start quits.
#     The payload is far too big for Knulli's 15 MiB boot partition (the kernel alone is
#     ~11.9 MB), so it is NOT in boot.img. It is stored raw at the start of Knulli's old
#     boot-resource area (the 128 MiB that first-boot setup keeps as the shrunk boot-resource +
#     userdata partitions) and /init unpacks it into RAM the first time a game is started.
#
# Knulli's own ramdisk and rootfs are never used or written to the image.
#
# RG OS userland = Buildroot. All target software (the /init launcher, RetroArch with the rgos
# fb driver, the fceumm core, the glibc runtime) is cross-built by Buildroot (BR2_EXTERNAL tree
# "RGOS", generated below) with a pinned Bootlin aarch64 glibc toolchain. The kernel is still
# Knulli's vendor BSP kernel (Allwinner A133 needs the vendor tree, it is not in mainline/Buildroot).
#
# Devices: trimui-smart-pro (A133), trimui-smart-pro-s (A523/TG5050, dedicated Cortex-A55 profile), anbernic-rg35xx-h (H700), anbernic-rg34xx-sp (H700, 720x480 clamshell); Knulli lists it
#          as an early release, see distributions/RGOS/docs/TRIMUI_SMART_PRO_S.md), plus the other A133/H700 names below.
#          DEVICE=trimui-smart-pro-s ./build.sh
#         DEVICE=anbernic-rg35xx-h ./build.sh
#         DEVICE=anbernic-rg34xx-sp ./build.sh
#
# Usage:   ./build.sh
# Needs:   curl git make python3 gzip + Buildroot's host requirements (needs internet, not root;
#          Debian/Ubuntu: apt install build-essential patch perl rsync wget cpio unzip bc file xz-utils)
# Env:     DEVICE=trimui-smart-pro  Knulli device name (see Knulli release assets); the launcher's
#                                   hardware profile (distributions/RGOS/src/common/device.h) follows from it
#          KNULLI_SOC=a133          SoC name in the asset name (auto from DEVICE)
#          KNULLI_TAG=20260511      Knulli release tag
#          KNULLI_CODENAME=scarab   Knulli release codename used in the asset name
#          KNULLI_IMG_URL=...       full URL of a Knulli .img.gz (overrides the above)
#          KNULLI_ENV=1             copy Knulli's U-Boot env partition (0 = skip; needs BOOT_FS=raw)
#          BOOT_FS=raw              boot partition format: raw = bare Android boot image (default),
#                                   fat = FAT32 with BOOT.IMG (U-Boot env is patched to fatload it)
#          BOOT_MMC=0               U-Boot mmc device the SD card is (fatload mmc <dev>:<part>)
#          RA_REF=<sha>             RetroArch git commit/tag to build (default: pinned commit)
#          FCEUMM_REF=master        libretro-fceumm git ref
#          PROSYSTEM_REF=master     prosystem-libretro (Atari 7800) git ref
#          A5200_REF=master         libretro a5200 (Atari 5200) git ref
#          GAMBATTE_REF=master      gambatte-libretro (Game Boy + Game Boy Color) git ref
#          HANDY_REF=master         Handy libretro (Atari Lynx) git ref
#          MGBA_REF=master          mgba libretro (Game Boy Advance) git ref
#          GENESIS_PLUS_GX_REF=master Genesis Plus GX libretro (Game Gear, Master System and Genesis) git ref
#          SNES9X_REF=master       Snes9x libretro (Super Nintendo) git ref
#          STELLA_REF=master        stella2014-libretro (Atari 2600) git ref
#          CPS1_REF/CPS2_REF/CPS3_REF=master  fbalpha2012_cps1/2/3 (Capcom CP System I/II/III) git refs
#          FBNEO_REF=master         FinalBurn Neo (arcade, ROMs in roms/fbneo) git ref
#          BUILDROOT_VERSION=2025.02  Buildroot release to build the userland with
#          BUILDROOT_SHA256=...     optional sha256 of the Buildroot tarball (checked when set)
#          BR2_DL_DIR=...           Buildroot download cache (default $WORK/dl)
#          CMDLINE="..."            kernel command line (merged with Knulli's unless CMDLINE_MERGE=0).
#                                   Device guesses can be fixed here without code changes, e.g. append
#                                   rgos.padl=ttyAS5 rgos.padr=ttyAS7 rgos.baud=9600 rgos.pwr=335 rgos.rot=270 rgos.fb=native
#          KMODS_DIR=...            directory with kernel modules (*.ko, *.ko.gz, *.ko.xz, modules.dep) to put into the
#                                   ramdisk in addition to what Knulli's ramdisks contain; get one with tools/grab_kmods.sh.
#                                   Needed on the Smart Pro S when its display driver is a module in Knulli's root fs.
#          WORK=./work OUT=./out
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

DEVICE="${DEVICE:-trimui-smart-pro}"
# Knulli asset names are knulli-<soc>-<device>-<codename>-<tag>.img.gz
if [[ -z "${KNULLI_SOC:-}" ]]; then
    case "$DEVICE" in
        trimui-smart-pro-s) KNULLI_SOC=t527 ;;     # Allwinner A523/T527 (sun55iw3), kernel 5.15
        anbernic-rg35xx-h|anbernic-rg34xx-sp) KNULLI_SOC=h700 ;;
        trimui-smart-pro|trimui-brick|powkiddy-v90s|powkiddy-v20) KNULLI_SOC=a133 ;;
        *) KNULLI_SOC=h700 ;;
    esac
fi
KNULLI_TAG="${KNULLI_TAG:-20260511}"
KNULLI_CODENAME="${KNULLI_CODENAME:-scarab}"
# Knulli's Anbernic assets omit the vendor prefix used by our RGOS DEVICE id.
case "$DEVICE" in
    anbernic-rg35xx-h) KNULLI_DEVICE=rg35xx-h ;;
    anbernic-rg34xx-sp) KNULLI_DEVICE=rg34xx-sp ;;
    *) KNULLI_DEVICE="$DEVICE" ;;
esac
KNULLI_DEVICE="${KNULLI_DEVICE:-$DEVICE}"
KNULLI_IMG_URL="${KNULLI_IMG_URL:-https://github.com/knulli-cfw/knulli-linux/releases/download/${KNULLI_TAG}/knulli-${KNULLI_SOC}-${KNULLI_DEVICE}-${KNULLI_CODENAME}-${KNULLI_TAG}.img.gz}"
KNULLI_ENV="${KNULLI_ENV:-1}"
BOOT_FS="${BOOT_FS:-raw}"
BOOT_MMC="${BOOT_MMC:-0}"
BUILDROOT_VERSION="${BUILDROOT_VERSION:-2025.02}"
BUILDROOT_URL="${BUILDROOT_URL:-https://buildroot.org/downloads/buildroot-${BUILDROOT_VERSION}.tar.xz}"
BUILDROOT_SHA256="${BUILDROOT_SHA256:-}"
RA_REF="${RA_REF:-22338939d3c1ba5db24d30a2a9c531f21130c1a9}"
RA_URL="${RA_URL:-https://github.com/libretro/RetroArch.git}"
FCEUMM_REF="${FCEUMM_REF:-master}"
FCEUMM_URL="${FCEUMM_URL:-https://github.com/libretro/libretro-fceumm.git}"
PROSYSTEM_REF="${PROSYSTEM_REF:-master}"
PROSYSTEM_URL="${PROSYSTEM_URL:-https://github.com/libretro/prosystem-libretro.git}"
A5200_REF="${A5200_REF:-master}"
A5200_URL="${A5200_URL:-https://github.com/libretro/a5200.git}"
STELLA_REF="${STELLA_REF:-master}"
STELLA_URL="${STELLA_URL:-https://github.com/libretro/stella2014-libretro.git}"
GAMBATTE_REF="${GAMBATTE_REF:-master}"
GAMBATTE_URL="${GAMBATTE_URL:-https://github.com/libretro/gambatte-libretro.git}"
HANDY_REF="${HANDY_REF:-master}"
HANDY_URL="${HANDY_URL:-https://github.com/libretro/libretro-handy.git}"
MGBA_REF="${MGBA_REF:-master}"
MGBA_URL="${MGBA_URL:-https://github.com/libretro/mgba.git}"
GENESIS_PLUS_GX_REF="${GENESIS_PLUS_GX_REF:-master}"
GENESIS_PLUS_GX_URL="${GENESIS_PLUS_GX_URL:-https://github.com/ekeeke/Genesis-Plus-GX.git}"
SNES9X_REF="${SNES9X_REF:-master}"
SNES9X_URL="${SNES9X_URL:-https://github.com/snes9xgit/snes9x.git}"
# Capcom CP System arcade cores (FBA 2012 based: one small core per board, ROM sets are FBA 0.2.97.29 era)
CPS1_REF="${CPS1_REF:-master}"
CPS1_URL="${CPS1_URL:-https://github.com/libretro/fbalpha2012_cps1.git}"
CPS2_REF="${CPS2_REF:-master}"
CPS2_URL="${CPS2_URL:-https://github.com/libretro/fbalpha2012_cps2.git}"
CPS3_REF="${CPS3_REF:-master}"
CPS3_URL="${CPS3_URL:-https://github.com/libretro/fbalpha2012_cps3.git}"
FBNEO_REF="${FBNEO_REF:-master}"
FBNEO_URL="${FBNEO_URL:-https://github.com/libretro/FBNeo.git}"
MAME_REF="${MAME_REF:-master}"
MAME_URL="${MAME_URL:-https://github.com/libretro/mame.git}"
MAME2003PLUS_REF="${MAME2003PLUS_REF:-master}"
MAME2003PLUS_URL="${MAME2003PLUS_URL:-https://github.com/libretro/mame2003-plus-libretro.git}"
GEOLITH_REF="${GEOLITH_REF:-master}"
GEOLITH_URL="${GEOLITH_URL:-https://github.com/libretro/geolith-libretro.git}"
MEDNAFEN_NGP_REF="${MEDNAFEN_NGP_REF:-master}"
MEDNAFEN_NGP_URL="${MEDNAFEN_NGP_URL:-https://github.com/libretro/beetle-ngp-libretro.git}"
MEDNAFEN_WSWAN_REF="${MEDNAFEN_WSWAN_REF:-master}"
MEDNAFEN_WSWAN_URL="${MEDNAFEN_WSWAN_URL:-https://github.com/libretro/beetle-wswan-libretro.git}"
MEDNAFEN_PCE_FAST_REF="${MEDNAFEN_PCE_FAST_REF:-master}"
MEDNAFEN_PCE_FAST_URL="${MEDNAFEN_PCE_FAST_URL:-https://github.com/libretro/beetle-pce-fast-libretro.git}"
FAKE08_REF="${FAKE08_REF:-master}"
FAKE08_URL="${FAKE08_URL:-https://github.com/jtothebell/fake-08.git}"
PCSX_REARMED_REF="${PCSX_REARMED_REF:-master}"
PCSX_REARMED_URL="${PCSX_REARMED_URL:-https://github.com/libretro/pcsx_rearmed.git}"
# Launcher hardware profile (distributions/RGOS/src/common/device.h) and the name the kernel gives the debug UART:
# the A523 BSP calls its UARTs ttyAS<n>, the A133 BSP ttyS<n>.
case "$DEVICE" in
    trimui-smart-pro-s)
        RGOS_DEVICE=tsps; CON_TTY=ttyAS0; PROFILE_MARK=rgosnopadl; PAYLOAD_PART=userdata
        BUILDROOT_DEFCONFIG=rgos_tsps_defconfig
        ;;
    anbernic-rg35xx-h)
        RGOS_DEVICE=rg35xxh; CON_TTY=ttyS0; PROFILE_MARK=rgosnopadl; PAYLOAD_PART=boot-resource
        BUILDROOT_DEFCONFIG=rgos_defconfig
        ;;
    anbernic-rg34xx-sp)
        RGOS_DEVICE=rg34xxsp; CON_TTY=ttyS0; PROFILE_MARK=rgosnopadl; PAYLOAD_PART=boot-resource
        BUILDROOT_DEFCONFIG=rgos_defconfig
        ;;
    *)
        RGOS_DEVICE=tsp; CON_TTY=ttyS0; PROFILE_MARK=ttyS4; PAYLOAD_PART=boot-resource
        BUILDROOT_DEFCONFIG=rgos_defconfig
        ;;
esac
RGOS_DEFS="-DRGOS_DEVICE_$(printf '%s' "$RGOS_DEVICE" | tr 'a-z' 'A-Z')"
# console=tty0 last => /dev/console is the handheld's screen; the UART is the other console.
CMDLINE="${CMDLINE:-console=${CON_TTY},115200 console=tty0 loglevel=4 panic=0 rdinit=/init}"
# 1 = keep Knulli's hardware-specific kernel args (minus root/init/console/panic)
CMDLINE_MERGE="${CMDLINE_MERGE:-1}"
WORK="${WORK:-$ROOT/work}"
OUT="${OUT:-$ROOT/out}"

TOOLS="$ROOT/tools"          # our build scripts (in the repo)
GEN="$WORK/gen"              # generated sources (upcase.h)
KNULLI_DIR="$WORK/knulli"    # downloaded, untrusted data
RD_FILE="$WORK/ramdisk.cpio.gz"
PAYLOAD_FILE="$WORK/payload.bin"   # RetroArch + core + libs, stored raw on the SD card (not in boot.img)
ROOTFS="$WORK/rootfs"        # payload tree (RetroArch, core, libs, config) picked out of Buildroot's target/
BR_SRC="$WORK/buildroot"     # Buildroot source tree
BR_OUT="$WORK/br-out"        # Buildroot output (target/, build/, host/)
EXT="$WORK/br2-external"     # generated BR2_EXTERNAL tree (defconfig + rgos-* packages)
RA_SRC="$WORK/retroarch-src"
FCEUMM_SRC="$WORK/fceumm-src"
STELLA_SRC="$WORK/stella2014-src"
A5200_SRC="$WORK/a5200-src"
PROSYSTEM_SRC="$WORK/prosystem-src"
GAMBATTE_SRC="$WORK/gambatte-src"
HANDY_SRC="$WORK/handy-src"
MGBA_SRC="$WORK/mgba-src"
GENESIS_PLUS_GX_SRC="$WORK/genesis-plus-gx-src"
SNES9X_SRC="$WORK/snes9x-src"
CPS1_SRC="$WORK/cps1-src"
CPS2_SRC="$WORK/cps2-src"
CPS3_SRC="$WORK/cps3-src"
FBNEO_SRC="$WORK/fbneo-src"
MAME_SRC="$WORK/mame-src"
MAME2003PLUS_SRC="$WORK/mame2003plus-src"
GEOLITH_SRC="$WORK/geolith-src"
MEDNAFEN_NGP_SRC="$WORK/mednafen-ngp-src"
MEDNAFEN_WSWAN_SRC="$WORK/mednafen-wswan-src"
MEDNAFEN_PCE_FAST_SRC="$WORK/mednafen-pce-fast-src"
FAKE08_SRC="$WORK/fake08-src"
PCSX_REARMED_SRC="$WORK/pcsx-rearmed-src"

log() { printf '\n==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

check_deps() {
    [[ "$BOOT_FS" == fat || "$BOOT_FS" == raw ]] || die "BOOT_FS must be fat or raw (got '$BOOT_FS')"
    [[ "$BOOT_MMC" =~ ^[0-9]+$ ]] || die "BOOT_MMC must be a number (got '$BOOT_MMC')"
    local missing=() c
    for c in curl git make python3 gzip sha256sum tar xz gcc g++ patch perl rsync wget cpio unzip bc file readelf od; do
        command -v "$c" >/dev/null 2>&1 || missing+=("$c")
    done
    ((${#missing[@]} == 0)) || die "missing tools: ${missing[*]}"
}

# ---------------------------------------------------------------------------
# sources, generated from here-docs so build.sh stays self-contained
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
fetch_sources() {
    log "Fetching RetroArch ($RA_REF) and the cores (NES fceumm $FCEUMM_REF, Atari 2600 stella2014 $STELLA_REF, Atari 5200 a5200 $A5200_REF, Atari 7800 prosystem $PROSYSTEM_REF, Game Boy/Color gambatte $GAMBATTE_REF, Atari Lynx Handy $HANDY_REF, GBA mgba $MGBA_REF, Game Gear + Master System + Genesis Genesis Plus GX $GENESIS_PLUS_GX_REF, Super Nintendo Snes9x $SNES9X_REF, Capcom CPS1/2/3 fbalpha2012 $CPS1_REF/$CPS2_REF/$CPS3_REF, FinalBurn Neo $FBNEO_REF, MAME $MAME_REF, MAME 2003-Plus $MAME2003PLUS_REF, Neo Geo Geolith $GEOLITH_REF, Neo Geo Pocket/Color Beetle NeoPop $MEDNAFEN_NGP_REF, PC Engine Beetle PCE Fast $MEDNAFEN_PCE_FAST_REF, PICO-8 FAKE-08 $FAKE08_REF, Sony PlayStation PCSX-ReARMed $PCSX_REARMED_REF)"
    rm -rf "$RA_SRC" "$FCEUMM_SRC" "$STELLA_SRC" "$A5200_SRC" "$PROSYSTEM_SRC" "$GAMBATTE_SRC" "$HANDY_SRC" "$MGBA_SRC" "$GENESIS_PLUS_GX_SRC" "$SNES9X_SRC" "$CPS1_SRC" "$CPS2_SRC" "$CPS3_SRC" "$FBNEO_SRC" "$MAME_SRC" "$MAME2003PLUS_SRC" "$GEOLITH_SRC" "$MEDNAFEN_NGP_SRC" "$MEDNAFEN_WSWAN_SRC" "$MEDNAFEN_PCE_FAST_SRC" "$FAKE08_SRC" "$PCSX_REARMED_SRC"
    mkdir -p "$RA_SRC" "$FCEUMM_SRC" "$STELLA_SRC" "$A5200_SRC" "$PROSYSTEM_SRC" "$GAMBATTE_SRC" "$HANDY_SRC" "$MGBA_SRC" "$GENESIS_PLUS_GX_SRC" "$SNES9X_SRC" "$CPS1_SRC" "$CPS2_SRC" "$CPS3_SRC" "$FBNEO_SRC" "$MAME_SRC" "$MAME2003PLUS_SRC" "$GEOLITH_SRC" "$MEDNAFEN_NGP_SRC" "$MEDNAFEN_WSWAN_SRC" "$MEDNAFEN_PCE_FAST_SRC" "$FAKE08_SRC" "$PCSX_REARMED_SRC"
    git -C "$RA_SRC" init -q
    git -C "$RA_SRC" fetch -q --depth 1 "$RA_URL" "$RA_REF"
    git -C "$RA_SRC" checkout -q FETCH_HEAD
    cp "$ROOT/distributions/RGOS/src/retroarch/rgos_gfx.c" "$RA_SRC/gfx/drivers/rgos_gfx.c"
    python3 -I "$ROOT/distributions/RGOS/src/retroarch/patch_retroarch.py" "$RA_SRC"
    git -C "$FCEUMM_SRC" init -q
    git -C "$FCEUMM_SRC" fetch -q --depth 1 "$FCEUMM_URL" "$FCEUMM_REF"
    git -C "$FCEUMM_SRC" checkout -q FETCH_HEAD
    # -O2: the core is CPU bound on the A53 (-Os made the NES run in slow motion)
    sed -i -e 's/-O[23]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,-no-undefined/-Wl,-no-undefined -Wl,--gc-sections/' "$FCEUMM_SRC/Makefile.libretro"
    git -C "$STELLA_SRC" init -q
    git -C "$STELLA_SRC" fetch -q --depth 1 "$STELLA_URL" "$STELLA_REF"
    git -C "$STELLA_SRC" checkout -q FETCH_HEAD
    # same reasoning as fceumm: -O2 and drop unused sections (no-op where the Makefile has no such flags)
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,-no-undefined/-Wl,-no-undefined -Wl,--gc-sections/' "$STELLA_SRC/Makefile"
    git -C "$A5200_SRC" init -q
    git -C "$A5200_SRC" fetch -q --depth 1 "$A5200_URL" "$A5200_REF"
    git -C "$A5200_SRC" checkout -q FETCH_HEAD
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,-no-undefined/-Wl,-no-undefined -Wl,--gc-sections/' "$A5200_SRC/Makefile"
    git -C "$PROSYSTEM_SRC" init -q
    git -C "$PROSYSTEM_SRC" fetch -q --depth 1 "$PROSYSTEM_URL" "$PROSYSTEM_REF"
    git -C "$PROSYSTEM_SRC" checkout -q FETCH_HEAD
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,-no-undefined/-Wl,-no-undefined -Wl,--gc-sections/' "$PROSYSTEM_SRC/Makefile"
    # Game Boy + Game Boy Color: one gambatte core (Makefile in the repo root). Its Makefile spells the flag
    # --no-undefined, so accept both spellings; -O2 / section GC as for the other cores.
    git -C "$GAMBATTE_SRC" init -q
    git -C "$GAMBATTE_SRC" fetch -q --depth 1 "$GAMBATTE_URL" "$GAMBATTE_REF"
    git -C "$GAMBATTE_SRC" checkout -q FETCH_HEAD
    [[ -f "$GAMBATTE_SRC/Makefile" ]] || die "no Makefile in the gambatte source ($GAMBATTE_URL)"
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,--\?no-undefined/& -Wl,--gc-sections/' "$GAMBATTE_SRC/Makefile"
    # Atari Lynx: Handy libretro core.
    git -C "$HANDY_SRC" init -q
    git -C "$HANDY_SRC" fetch -q --depth 1 "$HANDY_URL" "$HANDY_REF"
    git -C "$HANDY_SRC" checkout -q FETCH_HEAD
    [[ -f "$HANDY_SRC/Makefile" ]] || die "no Makefile in the Handy source ($HANDY_URL)"
    # Game Boy Advance: mGBA (Makefile.libretro in the repo root); the GBA is the heaviest core here, so keep -O2
    git -C "$MGBA_SRC" init -q
    git -C "$MGBA_SRC" fetch -q --depth 1 "$MGBA_URL" "$MGBA_REF"
    git -C "$MGBA_SRC" checkout -q FETCH_HEAD
    # libretro/mgba master is now upstream mGBA's CMake tree (no Makefile.libretro); the core is built with
    # -DBUILD_LIBRETRO=ON by the rgos-mgba Buildroot package, so only sanity-check the tree here.
    [[ -f "$MGBA_SRC/CMakeLists.txt" ]] || { ls -A "$MGBA_SRC" >&2; die "no CMakeLists.txt in the mgba source ($MGBA_URL @ $MGBA_REF)"; }
    grep -q BUILD_LIBRETRO "$MGBA_SRC/CMakeLists.txt" || die "mgba source has no BUILD_LIBRETRO option ($MGBA_URL @ $MGBA_REF)"
    # Game Gear + Master System + Sega Genesis share one Genesis Plus GX libretro core.
    git -C "$GENESIS_PLUS_GX_SRC" init -q
    git -C "$GENESIS_PLUS_GX_SRC" fetch -q --depth 1 "$GENESIS_PLUS_GX_URL" "$GENESIS_PLUS_GX_REF"
    git -C "$GENESIS_PLUS_GX_SRC" checkout -q FETCH_HEAD
    [[ -f "$GENESIS_PLUS_GX_SRC/Makefile.libretro" ]] || die "no Makefile.libretro in Genesis Plus GX source ($GENESIS_PLUS_GX_URL @ $GENESIS_PLUS_GX_REF)"
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,--\?no-undefined/& -Wl,--gc-sections/' "$GENESIS_PLUS_GX_SRC/Makefile.libretro"
    # Super Nintendo: build the Snes9x libretro core alongside the other standalone cores.
    git -C "$SNES9X_SRC" init -q
    git -C "$SNES9X_SRC" fetch -q --depth 1 "$SNES9X_URL" "$SNES9X_REF"
    git -C "$SNES9X_SRC" checkout -q FETCH_HEAD
    [[ -f "$SNES9X_SRC/libretro/Makefile" ]] || die "no libretro/Makefile in Snes9x source ($SNES9X_URL @ $SNES9X_REF)"
    sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
           -e 's/-Wl,--\?no-undefined/& -Wl,--gc-sections/' "$SNES9X_SRC/libretro/Makefile"
    # Capcom CPS1/2/3: the fbalpha2012 repos keep the sources in svn-current/trunk (makefile.libretro).
    # CPSn_SRC ends up pointing at the directory that holds makefile.libretro, wherever the repo puts it.
    local n url ref dir mk
    for n in 1 2 3; do
        url="CPS${n}_URL"; ref="CPS${n}_REF"; dir="CPS${n}_SRC"
        git -C "${!dir}" init -q
        git -C "${!dir}" fetch -q --depth 1 "${!url}" "${!ref}"
        git -C "${!dir}" checkout -q FETCH_HEAD
        mk="$(find "${!dir}" -name makefile.libretro -not -path '*/.git/*' | head -n1)"
        [[ -n "$mk" ]] || die "no makefile.libretro found in the CPS$n core source (${!url})"
        printf -v "$dir" '%s' "$(dirname "$mk")"
        sed -i -e 's/-O[3s]\b/-O2 -ffunction-sections -fdata-sections/g' \
               -e 's/-Wl,-no-undefined/-Wl,-no-undefined -Wl,--gc-sections/' "$mk"
    done
    # FinalBurn Neo: one repository, the libretro Makefile is src/burner/libretro/Makefile (paths relative to the repo root)
    git -C "$FBNEO_SRC" init -q
    git -C "$FBNEO_SRC" fetch -q --depth 1 "$FBNEO_URL" "$FBNEO_REF"
    git -C "$FBNEO_SRC" checkout -q FETCH_HEAD
    [[ -f "$FBNEO_SRC/src/burner/libretro/Makefile" ]] || die "no src/burner/libretro/Makefile in the FBNeo source ($FBNEO_URL)"
    # Current MAME libretro core (64-bit target); this is intentionally separate from the
    # lighter MAME 2003-Plus core because their ROM compatibility and performance differ.
    git -C "$MAME_SRC" init -q
    git -C "$MAME_SRC" fetch -q --depth 1 "$MAME_URL" "$MAME_REF"
    git -C "$MAME_SRC" checkout -q FETCH_HEAD
    [[ -f "$MAME_SRC/Makefile.libretro" ]] || die "no Makefile.libretro in MAME source ($MAME_URL @ $MAME_REF)"
    git -C "$MAME2003PLUS_SRC" init -q
    git -C "$MAME2003PLUS_SRC" fetch -q --depth 1 "$MAME2003PLUS_URL" "$MAME2003PLUS_REF"
    git -C "$MAME2003PLUS_SRC" checkout -q FETCH_HEAD
    [[ -f "$MAME2003PLUS_SRC/Makefile" ]] || die "no Makefile in MAME 2003-Plus source ($MAME2003PLUS_URL @ $MAME2003PLUS_REF)"
    git -C "$GEOLITH_SRC" init -q
    git -C "$GEOLITH_SRC" fetch -q --depth 1 "$GEOLITH_URL" "$GEOLITH_REF"
    git -C "$GEOLITH_SRC" checkout -q FETCH_HEAD
    [[ -f "$GEOLITH_SRC/libretro/Makefile" ]] || die "no libretro/Makefile in Geolith source ($GEOLITH_URL @ $GEOLITH_REF)"
    git -C "$MEDNAFEN_NGP_SRC" init -q
    git -C "$MEDNAFEN_NGP_SRC" fetch -q --depth 1 "$MEDNAFEN_NGP_URL" "$MEDNAFEN_NGP_REF"
    git -C "$MEDNAFEN_NGP_SRC" checkout -q FETCH_HEAD
    [[ -f "$MEDNAFEN_NGP_SRC/Makefile" ]] || die "no Makefile in Beetle NeoPop source ($MEDNAFEN_NGP_URL @ $MEDNAFEN_NGP_REF)"
    git -C "$MEDNAFEN_WSWAN_SRC" init -q
    git -C "$MEDNAFEN_WSWAN_SRC" fetch -q --depth 1 "$MEDNAFEN_WSWAN_URL" "$MEDNAFEN_WSWAN_REF"
    git -C "$MEDNAFEN_WSWAN_SRC" checkout -q FETCH_HEAD
    [[ -f "$MEDNAFEN_WSWAN_SRC/Makefile" ]] || die "no Makefile in Beetle WonderSwan source ($MEDNAFEN_WSWAN_URL @ $MEDNAFEN_WSWAN_REF)"
    git -C "$MEDNAFEN_PCE_FAST_SRC" init -q
    git -C "$MEDNAFEN_PCE_FAST_SRC" fetch -q --depth 1 "$MEDNAFEN_PCE_FAST_URL" "$MEDNAFEN_PCE_FAST_REF"
    git -C "$MEDNAFEN_PCE_FAST_SRC" checkout -q FETCH_HEAD
    [[ -f "$MEDNAFEN_PCE_FAST_SRC/Makefile" ]] || die "no Makefile in Beetle PCE Fast source ($MEDNAFEN_PCE_FAST_URL @ $MEDNAFEN_PCE_FAST_REF)"
    git -C "$FAKE08_SRC" init -q
    git -C "$FAKE08_SRC" fetch -q --depth 1 "$FAKE08_URL" "$FAKE08_REF"
    git -C "$FAKE08_SRC" checkout -q FETCH_HEAD
    # FAKE-08 keeps its Lua VM in the z8lua git submodule; fetch it explicitly.
    git -C "$FAKE08_SRC" submodule update --init --depth 1
    [[ -f "$FAKE08_SRC/platform/libretro/Makefile" ]] || die "no platform/libretro/Makefile in FAKE-08 source ($FAKE08_URL @ $FAKE08_REF)"
    git -C "$PCSX_REARMED_SRC" init -q
    git -C "$PCSX_REARMED_SRC" fetch -q --depth 1 "$PCSX_REARMED_URL" "$PCSX_REARMED_REF"
    git -C "$PCSX_REARMED_SRC" checkout -q FETCH_HEAD
    [[ -f "$PCSX_REARMED_SRC/Makefile.libretro" ]] || die "no Makefile.libretro in PCSX-ReARMed source ($PCSX_REARMED_URL @ $PCSX_REARMED_REF)"
    mkdir -p "$GEN"
    python3 -I "$TOOLS/gen_upcase.py" "$GEN/upcase.h"
}

# Buildroot external tree: defconfig + three small packages. Sources are handed in from build.sh
# (RGOS_SRC, RGOS_GEN, RGOS_RA_SRC, RGOS_FCEUMM_SRC) so the pinned, patched trees above are what gets built.
write_buildroot_external() {
    log "Copying the Buildroot external tree"
    rm -rf "$EXT"
    cp -r "$ROOT/projects/RGOS/buildroot" "$EXT"
    mkdir -p "$EXT/configs"
    cp "$ROOT/config/buildroot/$BUILDROOT_DEFCONFIG" "$EXT/configs/rgos_defconfig"
    mkdir -p "$EXT/package"
    cp -r "$ROOT/packages/rgos" "$EXT/package/rgos-pkg"
    cp -r "$ROOT/packages/emulators" "$EXT/package/emulators-lr"
    # Buildroot may not propagate command-line make variables into package recipes.
    # Generate a profile header in the external tree and force-include it at compile time.
    # RGOS_DEFS is a compiler flag (-DNAME), while this file needs a bare macro name.
    # Use a real newline so the generated header is valid C preprocessing input.
    printf '#define %s 1\n' "${RGOS_DEFS#-D}" > "$EXT/device_profile.h"
}

build_buildroot() {
    log "Building the RG OS userland with Buildroot $BUILDROOT_VERSION ($BUILDROOT_DEFCONFIG)"
    local tb="$WORK/dl/buildroot-${BUILDROOT_VERSION}.tar.xz"
    mkdir -p "$WORK/dl"
    [[ -s "$tb" ]] || curl -fL --retry 3 -o "$tb" "$BUILDROOT_URL"
    if [[ -n "$BUILDROOT_SHA256" ]]; then
        echo "$BUILDROOT_SHA256  $tb" | sha256sum -c - || die "Buildroot tarball checksum mismatch"
    fi
    rm -rf "$BR_SRC" "$BR_OUT"
    mkdir -p "$BR_SRC"
    tar -xf "$tb" -C "$BR_SRC" --strip-components=1
    export BR2_DL_DIR="${BR2_DL_DIR:-$WORK/dl}"
    local args=(-C "$BR_SRC" "O=$BR_OUT" "BR2_EXTERNAL=$EXT"
                "RGOS_SRC=$ROOT/distributions/RGOS/src" "RGOS_GEN=$GEN" "RGOS_RA_SRC=$RA_SRC" "RGOS_FCEUMM_SRC=$FCEUMM_SRC" "RGOS_STELLA2014_SRC=$STELLA_SRC" "RGOS_A5200_SRC=$A5200_SRC" "RGOS_PROSYSTEM_SRC=$PROSYSTEM_SRC" "RGOS_GAMBATTE_SRC=$GAMBATTE_SRC" "RGOS_HANDY_SRC=$HANDY_SRC" "RGOS_MGBA_SRC=$MGBA_SRC" "RGOS_GENESIS_PLUS_GX_SRC=$GENESIS_PLUS_GX_SRC" "RGOS_SNES9X_SRC=$SNES9X_SRC"
                "RGOS_FBA_CPS1_SRC=$CPS1_SRC" "RGOS_FBA_CPS2_SRC=$CPS2_SRC" "RGOS_FBA_CPS3_SRC=$CPS3_SRC" "RGOS_FBNEO_SRC=$FBNEO_SRC" "RGOS_MAME_SRC=$MAME_SRC" "RGOS_MAME2003PLUS_SRC=$MAME2003PLUS_SRC" "RGOS_GEOLITH_SRC=$GEOLITH_SRC" "RGOS_MEDNAFEN_NGP_SRC=$MEDNAFEN_NGP_SRC" "RGOS_MEDNAFEN_WSWAN_SRC=$MEDNAFEN_WSWAN_SRC" "RGOS_MEDNAFEN_PCE_FAST_SRC=$MEDNAFEN_PCE_FAST_SRC" "RGOS_FAKE08_SRC=$FAKE08_SRC" "RGOS_PCSX_REARMED_SRC=$PCSX_REARMED_SRC"
                "RGOS_DEFS=$RGOS_DEFS")
    make "${args[@]}" rgos_defconfig
    make "${args[@]}"
    local f
    for f in opt/rgos/init opt/rgos/bin/rgos-launcher opt/rgos/bin/retroarch opt/rgos/lib/fceumm_libretro.so opt/rgos/lib/stella2014_libretro.so opt/rgos/lib/a5200_libretro.so opt/rgos/lib/prosystem_libretro.so opt/rgos/lib/gambatte_libretro.so opt/rgos/lib/handy_libretro.so opt/rgos/lib/mgba_libretro.so opt/rgos/lib/genesis_plus_gx_libretro.so opt/rgos/lib/snes9x_libretro.so opt/rgos/lib/fbalpha2012_cps1_libretro.so opt/rgos/lib/fbalpha2012_cps2_libretro.so opt/rgos/lib/fbalpha2012_cps3_libretro.so opt/rgos/lib/fbneo_libretro.so opt/rgos/lib/mame_libretro.so opt/rgos/lib/mame2003_plus_libretro.so opt/rgos/lib/geolith_libretro.so opt/rgos/lib/mednafen_ngp_libretro.so opt/rgos/lib/mednafen_wswan_libretro.so opt/rgos/lib/mednafen_pce_fast_libretro.so opt/rgos/lib/fake08_libretro.so opt/rgos/lib/pcsx_rearmed_libretro.so opt/rgos/etc/retroarch.cfg; do
        [[ -f "$BR_OUT/target/$f" ]] || die "Buildroot did not produce target/$f"
    done
    # the launcher must carry this device's profile: a silent fallback to another one would use the wrong
    # UART/baud/GPIOs and would only show up on the handheld
    grep -aq "$PROFILE_MARK" "$BR_OUT/target/opt/rgos/bin/rgos-launcher" ||
        die "rgos-launcher was not built with the $RGOS_DEVICE profile ($RGOS_DEFS did not reach the compiler)"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/bin/retroarch" || die "RetroArch was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/fceumm_libretro.so" || die "fceumm core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/stella2014_libretro.so" || die "stella2014 core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/a5200_libretro.so" || die "a5200 core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/prosystem_libretro.so" || die "prosystem core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/gambatte_libretro.so" || die "gambatte core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/handy_libretro.so" || die "Handy Atari Lynx core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mgba_libretro.so" || die "mgba core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/genesis_plus_gx_libretro.so" || die "Genesis Plus GX core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/snes9x_libretro.so" || die "Snes9x core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mame_libretro.so" || die "MAME core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mame2003_plus_libretro.so" || die "MAME 2003-Plus core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/geolith_libretro.so" || die "Geolith Neo Geo core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mednafen_ngp_libretro.so" || die "Beetle NeoPop core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mednafen_wswan_libretro.so" || die "Beetle WonderSwan core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/mednafen_pce_fast_libretro.so" || die "Beetle PCE Fast core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/fake08_libretro.so" || die "FAKE-08 core was not built for aarch64"
    file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/pcsx_rearmed_libretro.so" || die "PCSX-ReARMed core was not built for aarch64"
    for f in fbalpha2012_cps1 fbalpha2012_cps2 fbalpha2012_cps3 fbneo; do
        file_is_aarch64 "$BR_OUT/target/opt/rgos/lib/${f}_libretro.so" || die "$f core was not built for aarch64"
    done
}

file_is_aarch64() {   # ELF e_machine at offset 18 = 0xB7 (183) for AArch64
    [[ "$(od -An -tx1 -j18 -N1 "$1" | tr -d ' \n')" == b7 ]]
}

stage_rootfs() {
    log "Staging the payload from Buildroot's target tree"
    local T="$BR_OUT/target"
    rm -rf "$ROOTFS"
    mkdir -p "$ROOTFS/bin" "$ROOTFS/lib" "$ROOTFS/etc"
    cp "$T/opt/rgos/bin/retroarch" "$ROOTFS/bin/retroarch"
    cp "$T/opt/rgos/lib/fceumm_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/stella2014_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/a5200_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/prosystem_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/gambatte_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/handy_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/mgba_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/genesis_plus_gx_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/snes9x_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/fbalpha2012_cps1_libretro.so" "$T/opt/rgos/lib/fbalpha2012_cps2_libretro.so" "$T/opt/rgos/lib/fbalpha2012_cps3_libretro.so" "$T/opt/rgos/lib/fbneo_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/lib/mame_libretro.so" "$T/opt/rgos/lib/mame2003_plus_libretro.so" "$T/opt/rgos/lib/geolith_libretro.so" "$T/opt/rgos/lib/mednafen_ngp_libretro.so" "$T/opt/rgos/lib/mednafen_wswan_libretro.so" "$T/opt/rgos/lib/mednafen_pce_fast_libretro.so" "$T/opt/rgos/lib/fake08_libretro.so" "$T/opt/rgos/lib/pcsx_rearmed_libretro.so" "$ROOTFS/lib/"
    cp "$T/opt/rgos/etc/retroarch.cfg" "$ROOTFS/etc/retroarch.cfg"
    if [[ "$RGOS_DEVICE" == rg35xxh || "$RGOS_DEVICE" == rg34xxsp ]]; then
        # The Anbernic H700 devices use Nintendo-labelled face buttons: A right, B bottom,
        # X top, Y left. Do not apply this override to either TrimUI target.
        cp "$ROOT/distributions/RGOS/src/retroarch/retroarch-rg35xxh.cfg" "$ROOTFS/etc/retroarch.cfg"
    fi
    # shared libraries: everything the binaries need (glibc only), plus the dynamic loader
    local need lib path
    need="$(readelf -d "$ROOTFS/bin/retroarch" "$ROOTFS/lib/fceumm_libretro.so" "$ROOTFS/lib/stella2014_libretro.so" "$ROOTFS/lib/a5200_libretro.so" "$ROOTFS/lib/prosystem_libretro.so" "$ROOTFS/lib/gambatte_libretro.so" "$ROOTFS/lib/mgba_libretro.so" "$ROOTFS/lib/genesis_plus_gx_libretro.so" "$ROOTFS/lib/snes9x_libretro.so" \
            "$ROOTFS/lib/fbalpha2012_cps1_libretro.so" "$ROOTFS/lib/fbalpha2012_cps2_libretro.so" "$ROOTFS/lib/fbalpha2012_cps3_libretro.so" "$ROOTFS/lib/fbneo_libretro.so" "$ROOTFS/lib/mame_libretro.so" "$ROOTFS/lib/mame2003_plus_libretro.so" "$ROOTFS/lib/geolith_libretro.so" "$ROOTFS/lib/mednafen_ngp_libretro.so" "$ROOTFS/lib/mednafen_wswan_libretro.so" "$ROOTFS/lib/mednafen_pce_fast_libretro.so" "$ROOTFS/lib/fake08_libretro.so" "$ROOTFS/lib/pcsx_rearmed_libretro.so" |
            sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' | sort -u)"
    need="$need"$'\n'"ld-linux-aarch64.so.1"$'\n'"libgcc_s.so.1"
    # stage each library and (recursively) the libraries it needs
    local -a queue=() seen=()
    local sub s dup
    # shellcheck disable=SC2206
    queue=($need)
    while ((${#queue[@]} > 0)); do
        lib="${queue[0]}"; queue=("${queue[@]:1}")
        dup=0; for s in "${seen[@]:-}"; do [[ "$s" == "$lib" ]] && dup=1; done
        ((dup)) && continue
        seen+=("$lib")
        path="$(find -L "$T/lib" "$T/usr/lib" "$T/lib64" -maxdepth 1 -name "$lib" 2>/dev/null | head -n1 || true)"
        if [[ -n "$path" ]]; then
            cp -L "$path" "$ROOTFS/lib/$lib"
            sub="$(readelf -d "$path" 2>/dev/null | sed -n 's/.*Shared library: \[\(.*\)\]/\1/p' || true)"
            # shellcheck disable=SC2206
            [[ -z "$sub" ]] || queue+=($sub)
        elif [[ "$lib" != libgcc_s.so.1 ]]; then
            die "runtime library $lib not found in Buildroot's target tree"
        fi
    done
    ls -l "$ROOTFS/bin" "$ROOTFS/lib"
}

build_ramdisk() {
    log "Packing the ramdisk (/init + rgos-launcher, both built by Buildroot)"
    local rdx="$WORK/ramdisk-extra"
    rm -rf "$rdx"
    mkdir -p "$rdx/bin"
    cp "$BR_OUT/target/opt/rgos/bin/rgos-launcher" "$rdx/bin/rgos-launcher"
    # Knulli's own kernel modules (display, input, ...): /init loads whatever is in /lib/modules
    local kargs=()
    if [[ -n "${KMODS_DIR:-}" ]]; then
        local d
        for d in $KMODS_DIR; do kargs+=(--extra-dir "$d"); done    # space separated list allowed
    fi
    python3 -I "$TOOLS/knulli_tool.py" kmods --knulli-dir "$KNULLI_DIR" --output "$rdx" "${kargs[@]}"
    cp "$BR_OUT/target/opt/rgos/init" "$WORK/init"
    if [[ "$RGOS_DEVICE" == tsps || "$RGOS_DEVICE" == rg35xxh || "$RGOS_DEVICE" == rg34xxsp ]]; then RD_MAX="${RD_MAX:-48000000}"; else RD_MAX="${RD_MAX:-3850000}"; fi   # S: boot partition is sized to fit
    python3 -I "$TOOLS/knulli_tool.py" cpio --init "$WORK/init" --extra "$rdx" --output "$RD_FILE"
    if (( $(stat -c %s "$RD_FILE") > RD_MAX )) && [[ -d "$rdx/lib/modules" ]]; then
        # the Smart Pro's boot partition is only 15 MiB: Knulli's modules must not push the boot.img out of it
        echo "warning: ramdisk with Knulli's kernel modules is $(stat -c %s "$RD_FILE") B (> $RD_MAX B); building without them" >&2
        echo "         (raise RD_MAX if the boot partition has room, or keep only the modules you need)" >&2
        rm -rf "$WORK/modules-skipped"; mv "$rdx/lib/modules" "$WORK/modules-skipped"
        python3 -I "$TOOLS/knulli_tool.py" cpio --init "$WORK/init" --extra "$rdx" --output "$RD_FILE"
    fi
    log "Size report (ramdisk must be <= ~3.8 MB for a 15 MiB boot partition)"
    ls -l "$RD_FILE" | awk '{printf "%10d  %s\n", $5, $NF}'
    if (( $(stat -c %s "$RD_FILE") > RD_MAX )); then
        echo "warning: ramdisk is larger than $RD_MAX B; the final boot.img will probably not fit partition 1" >&2
    fi
}

build_payload() {
    log "Packing the RetroArch payload (goes behind the boot partition, not into boot.img)"
    python3 -I "$TOOLS/knulli_tool.py" payload --extra "$ROOTFS" --output "$PAYLOAD_FILE"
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
    local img="$OUT/RG OS-${DEVICE}.img"
    python3 -I "$TOOLS/knulli_tool.py" assemble \
        --knulli-dir "$KNULLI_DIR" --boot "$OUT/boot.img" --output "$img" \
        --boot-fs "$BOOT_FS" --mmc-dev "$BOOT_MMC" --payload "$PAYLOAD_FILE" \
        --payload-part "$PAYLOAD_PART" --ramdisk "$RD_FILE" \
        --compact "$([[ $RGOS_DEVICE == tsps ]] && echo 1 || echo 0)"
    gzip -f -6 "$img"
    (cd "$OUT" && sha256sum -- *.img.gz boot.img > SHA256SUMS)
    log "Done. Artifacts in $OUT:"
    ls -lh "$OUT"
    echo
    echo "Flash with: gzip -dc $OUT/RG OS-${DEVICE}.img.gz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress"
}

device_notice() {
    log "Device $DEVICE: launcher profile '$RGOS_DEVICE', Knulli SoC '$KNULLI_SOC', console $CON_TTY"
    if [[ "$RGOS_DEVICE" == rg35xxh ]]; then
        cat >&2 <<'EOT'
note: RG35XX H support uses the KNULLI H700 kernel/boot chain and Linux evdev input. It is an
      initial integration and must be validated on the target hardware (including the panel revision).
EOT
    elif [[ "$RGOS_DEVICE" == rg34xxsp ]]; then
        cat >&2 <<'EOT'
note: RG34XX-SP support uses the KNULLI H700 kernel/boot chain (knulli-h700-rg34xx-sp asset) and Linux
      evdev input; closing the lid (SW_LID) suspends like the power key. It is an initial integration
      and must be validated on the target hardware; see distributions/RGOS/docs/devices/ANBERNIC_RG34XX_SP.md.
EOT
    elif [[ "$RGOS_DEVICE" == tsps ]]; then
        cat >&2 <<'EOT'
note: the Smart Pro S is built as a separate A523/Cortex-A55 target. The launcher prefers kernel evdev input,
      trusts the reported framebuffer geometry, and does not drive an unverified GPIO. The KNULLI vendor kernel
      and device tree are retained for the boot path. This build still requires validation on a real device;
      see distributions/RGOS/docs/TRIMUI_SMART_PRO_S.md for diagnostics and optional UART overrides.
EOT
    fi
}

main() {
    check_deps
    device_notice
    fetch_sources
    # Validate and stage the vendor boot image before the expensive Buildroot compile.
    # A missing release asset should fail early instead of wasting the full build.
    fetch_knulli
    write_buildroot_external
    build_buildroot
    stage_rootfs
    build_ramdisk
    build_payload
    assemble_image
}

main "$@"
