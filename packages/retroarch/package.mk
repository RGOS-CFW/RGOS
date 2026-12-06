# RetroArch: the libretro frontend that runs the cores. Built small: no X11 / Wayland / GL / udev /
# network. Video goes out through SDL 1.2's framebuffer driver (RetroArch's plain "sdl" video driver), audio through ALSA.
PKG_NAME="retroarch"
PKG_VERSION="1.19.1"
PKG_SHA256=""
PKG_LICENSE="GPL-3.0-or-later"
PKG_SITE="https://www.retroarch.com"
PKG_URL="https://github.com/libretro/RetroArch/archive/refs/tags/v${PKG_VERSION}.tar.gz"
PKG_DEPENDS_TARGET="alsa-lib sdl12"
PKG_TOOLCHAIN="manual"

# RetroArch's ./configure is its own script and rejects options it does not know. The option list
# differs between versions, so every option is only passed if this version's --help mentions it.
configure_target() {
    local opts=("--prefix=/usr") o
    for o in x11 wayland udev opengl opengles opengles3 egl kms vulkan sdl2 pulse oss jack roar \
             v4l2 qt ffmpeg networking discord cheevos materialui ozone xmb freetype dbus systemd \
             python mpv; do
        pkg_has_option "--disable-$o" && opts+=("--disable-$o")
    done
    # Features a bare NES player never uses: each one is code the ramdisk has to carry. Only passed
    # if this version knows the option (default-off options show up as --enable-* in --help).
    for o in 7zip chd cdrom flac builtinflac ibxm imageviewer audiomixer microphone accessibility \
             langextra translate; do
        if pkg_has_option "--disable-$o" || pkg_has_option "--enable-$o"; then opts+=("--disable-$o"); fi
    done
    for o in alsa sdl rgui threads; do
        pkg_has_option "--enable-$o" && opts+=("--enable-$o")
    done
    echo "configure options: ${opts[*]}"
    CROSS_COMPILE="$CROSS_COMPILE" PKG_CONF_PATH=pkg-config ./configure "${opts[@]}"
}

make_target() {
    make -j"$JOBS" V=1
}

makeinstall_target() {
    install -Dm755 retroarch "$INSTALL_DIR/usr/bin/retroarch"
}
