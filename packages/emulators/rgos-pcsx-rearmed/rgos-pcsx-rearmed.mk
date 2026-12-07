RGOS_PCSX_REARMED_VERSION = rgos
RGOS_PCSX_REARMED_SITE = $(RGOS_PCSX_REARMED_SRC)
RGOS_PCSX_REARMED_SITE_METHOD = local

# PCSX-ReARMed maintains Makefile.libretro as its supported libretro build path.
define RGOS_PCSX_REARMED_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=arm64 CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AS="$(TARGET_AS)" AR="$(TARGET_AR)" HAVE_CHD=1 WANT_ZLIB=1
endef

define RGOS_PCSX_REARMED_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/pcsx_rearmed_libretro.so $(TARGET_DIR)/opt/rgos/lib/pcsx_rearmed_libretro.so
endef

$(eval $(generic-package))
