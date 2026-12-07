RGOS_MEDNAFEN_PCE_FAST_VERSION = rgos
RGOS_MEDNAFEN_PCE_FAST_SITE = $(RGOS_MEDNAFEN_PCE_FAST_SRC)
RGOS_MEDNAFEN_PCE_FAST_SITE_METHOD = local

# Beetle PCE Fast builds as a standalone Unix libretro core.
define RGOS_MEDNAFEN_PCE_FAST_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_MEDNAFEN_PCE_FAST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mednafen_pce_fast_libretro.so $(TARGET_DIR)/opt/rgos/lib/mednafen_pce_fast_libretro.so
endef

$(eval $(generic-package))
