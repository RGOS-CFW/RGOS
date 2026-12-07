RGOS_SNES9X_VERSION = rgos
RGOS_SNES9X_SITE = $(RGOS_SNES9X_SRC)
RGOS_SNES9X_SITE_METHOD = local

# The upstream Snes9x repository keeps its libretro frontend in libretro/.
define RGOS_SNES9X_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_SNES9X_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/libretro/snes9x_libretro.so $(TARGET_DIR)/opt/rgos/lib/snes9x_libretro.so
endef

$(eval $(generic-package))
