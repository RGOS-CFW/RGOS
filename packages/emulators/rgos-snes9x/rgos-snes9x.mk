RGOS_SNES9X_VERSION = rgos
RGOS_SNES9X_SITE = $(RGOS_SNES9X_SRC)
RGOS_SNES9X_SITE_METHOD = local

# Build the Snes9x libretro core only; the target uses the standard Unix port.
define RGOS_SNES9X_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_SNES9X_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/snes9x_libretro.so $(TARGET_DIR)/opt/rgos/lib/snes9x_libretro.so
endef

$(eval $(generic-package))
