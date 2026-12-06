#!/usr/bin/env bash
#
# pkg.sh - a small package builder in the style of Rocknix / LibreELEC.
#
# Every package is a folder packages/<name>/package.mk. The file is plain bash: it sets
# variables and may define hook functions. The runner sources it, downloads and unpacks the
# source, builds the dependencies first, then runs the hooks.
#
#   PKG_NAME            name (the folder name)
#   PKG_VERSION         version, tag or commit
#   PKG_SHA256          checksum of the download (empty = not checked, the real one is printed)
#   PKG_LICENSE, PKG_SITE   informational
#   PKG_URL             what to download (a tar archive: .tar.gz .tar.bz2 .tar.xz)
#   PKG_DEPENDS_TARGET  packages that must be built first, space separated
#   PKG_TOOLCHAIN       autotools | make | manual  (what the default hooks do)
#   PKG_CONFIGURE_OPTS_TARGET   extra ./configure arguments (autotools)
#   PKG_MAKE_OPTS_TARGET        extra make arguments (autotools, make)
#
#   hooks, all optional (the defaults depend on PKG_TOOLCHAIN):
#   pre_configure_target  configure_target  make_target  makeinstall_target  post_makeinstall_target
#   They run inside the unpacked source tree.
#
#   available to package.mk:
#   PKG_BUILD       the unpacked source        PKG_DIR      the folder holding package.mk
#   PKG_DESTDIR     staging dir for `make DESTDIR=... install`
#   SYSROOT         headers + libraries of everything built so far (compile-time)
#   INSTALL_DIR     the target root filesystem (what ends up on the device)
#   TARGET_HOST     e.g. aarch64-linux-gnu     JOBS   parallel jobs
#   CC CXX AR RANLIB STRIP CFLAGS LDFLAGS PKG_CONFIG_* are already set for cross compiling.
#   pkg_stage_to_target   copy PKG_DESTDIR into SYSROOT (all of it) and INSTALL_DIR (runtime
#                         files only: no headers, .a/.la, pkg-config, man pages)
#
# Usage:   WORK=./work tools/pkg.sh build retroarch libretro-fceumm
# Env:     PKG_DIRS=dir[:dir...]   where to look for packages (default: ../packages)
#          CROSS_COMPILE=aarch64-linux-gnu-   WORK=./work   JOBS=N
#
# Sources are cached in $WORK/sources. A package is skipped when it was already built from
# the same package.mk (+ patches/files); delete $WORK/stamps to force a rebuild. Dependencies
# changing does not rebuild their dependents.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_DIRS="${PKG_DIRS:-$HERE/../packages}"
WORK="${WORK:?set WORK}"
WORK="$(mkdir -p "$WORK" && cd "$WORK" && pwd)"
CROSS_COMPILE="${CROSS_COMPILE-aarch64-linux-gnu-}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 2)}"
TARGET_HOST="${TARGET_HOST:-$("${CROSS_COMPILE}gcc" -dumpmachine)}"
SYSROOT="$WORK/sysroot"
INSTALL_DIR="$WORK/rootfs"
SRC_DIR="$WORK/sources"
BUILD_ROOT="$WORK/build"
STAMPS="$WORK/stamps"

log() { printf '\n==> [pkg] %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

pkg_find() {   # name -> folder
    local d IFS=:
    for d in $PKG_DIRS; do
        [[ -f "$d/$1/package.mk" ]] && { (cd "$d/$1" && pwd); return 0; }
    done
    return 1
}

pkg_var() {    # folder VAR -> value, read in a subshell so nothing leaks
    ( set +u; PKG_NAME=; PKG_DEPENDS_TARGET=; source "$1/package.mk"; printf '%s' "${!2:-}" )
}

# ---- helpers handed to package.mk ----------------------------------------
pkg_stage_to_target() {
    mkdir -p "$SYSROOT" "$INSTALL_DIR"
    cp -a "$PKG_DESTDIR"/. "$SYSROOT"/
    local t="$WORK/tmp-target-$PKG_NAME"
    rm -rf "$t"; mkdir -p "$t"
    cp -a "$PKG_DESTDIR"/. "$t"/
    rm -rf "$t"/usr/include "$t"/usr/lib/pkgconfig "$t"/usr/lib/cmake "$t"/usr/share/pkgconfig \
           "$t"/usr/share/man "$t"/usr/share/doc "$t"/usr/share/info "$t"/usr/share/aclocal \
           "$t"/usr/man "$t"/usr/bin/*-config
    find "$t" \( -name '*.a' -o -name '*.la' \) -delete
    cp -a "$t"/. "$INSTALL_DIR"/
    rm -rf "$t"
}

pkg_has_option() {   # ./configure --help text contains this option? (use to skip options a version lacks)
    ./configure --help 2>&1 | grep -q -- "$1"
}

# ---- default hooks -------------------------------------------------------
_default_pre_configure_target() { :; }
_default_post_makeinstall_target() { :; }

_default_configure_target() {
    [[ "$PKG_TOOLCHAIN" == autotools ]] || return 0
    [[ -x ./configure ]] || die "$PKG_NAME: no ./configure (is PKG_TOOLCHAIN right?)"
    # shellcheck disable=SC2086
    ./configure --host="$TARGET_HOST" --prefix=/usr --sysconfdir=/etc --localstatedir=/var \
        $PKG_CONFIGURE_OPTS_TARGET
}

_default_make_target() {
    case "$PKG_TOOLCHAIN" in
        autotools|make) make -j"$JOBS" $PKG_MAKE_OPTS_TARGET ;;
        *) die "$PKG_NAME: PKG_TOOLCHAIN=manual needs a make_target()" ;;
    esac
}

_default_makeinstall_target() {
    case "$PKG_TOOLCHAIN" in
        autotools) make DESTDIR="$PKG_DESTDIR" install; pkg_stage_to_target ;;
        *) die "$PKG_NAME: needs a makeinstall_target() (install into \$INSTALL_DIR)" ;;
    esac
}

# ---- fetching ------------------------------------------------------------
pkg_fetch() {   # prints the path of the downloaded archive
    local file dest got
    file="$PKG_NAME-$(basename "${PKG_URL%%\?*}")"
    dest="$SRC_DIR/$file"
    mkdir -p "$SRC_DIR"
    if [[ ! -s "$dest" ]]; then
        log "downloading $PKG_URL" >&2
        curl -fL --retry 3 --retry-delay 5 --connect-timeout 30 -o "$dest.part" "$PKG_URL" >&2 \
            || die "download failed: $PKG_URL"
        mv "$dest.part" "$dest"
    fi
    got="$(sha256sum "$dest" | cut -d' ' -f1)"
    if [[ -z "$PKG_SHA256" ]]; then
        echo "warning: $PKG_NAME has no PKG_SHA256; sha256 of what was downloaded: $got" >&2
    elif [[ "$got" != "$PKG_SHA256" ]]; then
        rm -f "$dest"
        die "$PKG_NAME: checksum mismatch (expected $PKG_SHA256, got $got)"
    fi
    printf '%s' "$dest"
}

# ---- running one package -------------------------------------------------
pkg_run() {   # name folder
    local name="$1" dir="$2"
    (
        set -euo pipefail
        PKG_NAME="$name"; PKG_VERSION=""; PKG_SHA256=""; PKG_URL=""; PKG_TOOLCHAIN="manual"
        PKG_DEPENDS_TARGET=""; PKG_CONFIGURE_OPTS_TARGET=""; PKG_MAKE_OPTS_TARGET=""
        # shellcheck disable=SC1091
        source "$dir/package.mk"
        [[ "$PKG_NAME" == "$name" ]] || die "$dir/package.mk: PKG_NAME is '$PKG_NAME', expected '$name'"
        [[ -n "$PKG_VERSION" && -n "$PKG_URL" ]] || die "$name: PKG_VERSION and PKG_URL are required"
        PKG_DIR="$dir"

        local key stamp
        key="$(find "$dir" -type f | LC_ALL=C sort | xargs cat | sha256sum | cut -c1-16)"
        stamp="$STAMPS/$name-$PKG_VERSION-$key"
        if [[ -e "$stamp" ]]; then log "$name $PKG_VERSION: already built"; exit 0; fi

        log "building $name $PKG_VERSION"
        local archive
        archive="$(pkg_fetch)"
        PKG_BUILD="$BUILD_ROOT/$name"
        PKG_DESTDIR="$WORK/stage/$name"
        rm -rf "$PKG_BUILD" "$PKG_DESTDIR"
        mkdir -p "$PKG_BUILD" "$PKG_DESTDIR" "$SYSROOT" "$INSTALL_DIR" "$STAMPS"
        tar -xf "$archive" -C "$PKG_BUILD" --strip-components=1
        local p
        for p in "$dir"/patches/*.patch; do
            [[ -e "$p" ]] || continue
            echo "patching: $(basename "$p")"
            patch -d "$PKG_BUILD" -p1 < "$p"
        done

        export CC="${CROSS_COMPILE}gcc" CXX="${CROSS_COMPILE}g++" AR="${CROSS_COMPILE}ar"
        export RANLIB="${CROSS_COMPILE}ranlib" STRIP="${CROSS_COMPILE}strip"
        # -Os + section GC: the whole rootfs has to fit in the ~3.8 MB the boot partition leaves for the ramdisk
        export CFLAGS="${TARGET_CFLAGS:--Os -pipe -ffunction-sections -fdata-sections} -I$SYSROOT/usr/include"
        export CXXFLAGS="$CFLAGS"
        export LDFLAGS="-L$SYSROOT/usr/lib -Wl,-rpath-link,$SYSROOT/usr/lib -Wl,--gc-sections"
        export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
        export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
        unset PKG_CONFIG_PATH
        export PKG_BUILD PKG_DESTDIR PKG_DIR SYSROOT INSTALL_DIR TARGET_HOST JOBS CROSS_COMPILE
        export -f pkg_stage_to_target pkg_has_option die log

        cd "$PKG_BUILD"
        local step
        for step in pre_configure_target configure_target make_target makeinstall_target post_makeinstall_target; do
            if declare -F "$step" >/dev/null; then "$step"; else "_default_$step"; fi
        done
        touch "$stamp"
    )
}

declare -A DONE=() ACTIVE=()

pkg_build() {
    local name="$1" dir dep
    [[ -n "${DONE[$name]:-}" ]] && return 0
    [[ -z "${ACTIVE[$name]:-}" ]] || die "dependency cycle at $name"
    ACTIVE[$name]=1
    dir="$(pkg_find "$name")" || die "no such package: $name (looked in $PKG_DIRS)"
    for dep in $(pkg_var "$dir" PKG_DEPENDS_TARGET); do pkg_build "$dep"; done
    pkg_run "$name" "$dir"
    unset "ACTIVE[$name]"
    DONE[$name]=1
}

main() {
    local cmd="${1:-}"
    [[ "$cmd" == build && $# -ge 2 ]] || die "usage: pkg.sh build <package>..."
    shift
    local n
    for n in "$@"; do pkg_build "$n"; done
}
main "$@"
