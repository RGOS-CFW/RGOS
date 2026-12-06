# SDL 1.2 with the framebuffer (fbcon) video driver: what RetroArch's "sdl_dingux" video
# driver draws through on a plain /dev/fb0 (no GPU, no X, no DRM needed).
PKG_NAME="sdl12"
PKG_VERSION="1.2.15"
PKG_SHA256="d6d316a793e5e348155f0dd93b979798933fb98aa1edebcc108829d6474aad00"
PKG_LICENSE="LGPL-2.1-or-later"
PKG_SITE="https://www.libsdl.org"
PKG_URL="https://www.libsdl.org/release/SDL-${PKG_VERSION}.tar.gz"
PKG_TOOLCHAIN="autotools"
PKG_CONFIGURE_OPTS_TARGET="--enable-shared --disable-static \
  --enable-video-fbcon --disable-video-x11 --disable-video-opengl --disable-video-directfb \
  --disable-video-svga --disable-video-ps3 --disable-video-dummy \
  --disable-oss --disable-alsa --disable-esd --disable-pulseaudio --disable-arts --disable-nas \
  --disable-cdrom --disable-input-tslib --disable-assembly --disable-rpath"

pre_configure_target() {
    # SDL 1.2.15 ships a config.sub from 2009 that has never heard of aarch64.
    local f d
    for f in config.sub config.guess; do
        for d in /usr/share/misc /usr/share/automake-*; do
            if [[ -f "$d/$f" ]]; then cp "$d/$f" "build-scripts/$f"; break; fi
        done
    done
}
