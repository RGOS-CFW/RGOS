NARC_RETROARCH_VERSION = narc
NARC_RETROARCH_SITE = $(NARC_RA_SRC)
NARC_RETROARCH_SITE_METHOD = local
NARC_RETROARCH_ENV = CFLAGS="-O2 -mcpu=cortex-a53 -ffunction-sections -fdata-sections" CXXFLAGS="-O2 -mcpu=cortex-a53 -ffunction-sections -fdata-sections" LDFLAGS="-Wl,--gc-sections"

# no GL/X11/ALSA/udev/SDL/network: only libc is needed, video is our fb driver
define NARC_RETROARCH_CONFIGURE_CMDS
	cd $(@D) && $(TARGET_CONFIGURE_OPTS) $(NARC_RETROARCH_ENV) CROSS_COMPILE=$(TARGET_CROSS) PKG_CONF_PATH=none \
		./configure --disable-menu --disable-networking --disable-opengl --disable-opengl_core \
		--disable-opengl1 --disable-vulkan --disable-egl --disable-x11 --disable-wayland \
		--disable-udev --disable-alsa --disable-pulse --disable-oss --disable-sdl --disable-sdl2 \
		--disable-ffmpeg --disable-qt --disable-freetype --disable-kms --disable-discord \
		--disable-pipewire --disable-jack --disable-v4l2 --disable-cdrom
endef

define NARC_RETROARCH_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(NARC_RETROARCH_ENV) $(MAKE) -C $(@D) OPTIMIZE_FLAG=-O2
endef

define NARC_RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/opt/narc/bin/retroarch
	$(INSTALL) -D -m 0644 $(NARC_SRC)/retroarch/retroarch.cfg $(TARGET_DIR)/opt/narc/etc/retroarch.cfg
endef

$(eval $(generic-package))
