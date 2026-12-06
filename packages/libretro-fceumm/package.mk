# FCEUmm: the NES / Famicom libretro core.
PKG_NAME="libretro-fceumm"
# No release tags upstream. "master" is whatever is current when the source is first downloaded:
# put a commit hash here (and a PKG_SHA256) for a reproducible build.
PKG_VERSION="master"
PKG_SHA256=""
PKG_LICENSE="GPL-2.0-only"
PKG_SITE="https://github.com/libretro/libretro-fceumm"
PKG_URL="https://github.com/libretro/libretro-fceumm/archive/refs/heads/${PKG_VERSION}.tar.gz"
PKG_TOOLCHAIN="manual"

make_target() {
    make -f Makefile.libretro -j"$JOBS" platform=unix CC="$CC" CXX="$CXX" AR="$AR"
}

makeinstall_target() {
    install -Dm644 fceumm_libretro.so "$INSTALL_DIR/usr/lib/libretro/fceumm_libretro.so"
}
