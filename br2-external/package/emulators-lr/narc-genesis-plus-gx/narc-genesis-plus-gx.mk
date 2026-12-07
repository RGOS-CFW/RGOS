NARC_GENESIS_PLUS_GX_VERSION = narc
NARC_GENESIS_PLUS_GX_SITE = $(NARC_GENESIS_PLUS_GX_SRC)
NARC_GENESIS_PLUS_GX_SITE_METHOD = local

# Genesis Plus GX is built from its libretro makefile; this core is shared by
# Game Gear and any future Genesis Plus GX-backed systems.
define NARC_GENESIS_PLUS_GX_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define NARC_GENESIS_PLUS_GX_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/genesis_plus_gx_libretro.so $(TARGET_DIR)/opt/narc/lib/genesis_plus_gx_libretro.so
endef

$(eval $(generic-package))
