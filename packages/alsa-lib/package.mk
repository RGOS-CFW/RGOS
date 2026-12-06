# ALSA userspace library: RetroArch's audio output.
PKG_NAME="alsa-lib"
PKG_VERSION="1.2.11"
PKG_SHA256=""
PKG_LICENSE="LGPL-2.1-or-later"
PKG_SITE="https://www.alsa-project.org"
PKG_URL="https://www.alsa-project.org/files/pub/lib/${PKG_NAME}-${PKG_VERSION}.tar.bz2"
PKG_TOOLCHAIN="autotools"
PKG_CONFIGURE_OPTS_TARGET="--enable-shared --disable-static --disable-python --disable-topology \
  --disable-alisp --disable-old-symbols --disable-aload --without-debug"
