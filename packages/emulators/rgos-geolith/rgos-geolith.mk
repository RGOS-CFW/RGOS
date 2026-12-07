RGOS_GEOLITH_VERSION = rgos
RGOS_GEOLITH_SITE = $(RGOS_GEOLITH_SRC)
RGOS_GEOLITH_SITE_METHOD = local

# Geolith keeps its libretro makefile in libretro/ and its shared source tree
# one directory above it. Build as a generic 64-bit Unix libretro core.
define RGOS_GEOLITH_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/libretro platform=unix CC="$(TARGET_CC)" AR="$(TARGET_AR)"
endef

define RGOS_GEOLITH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/libretro/geolith_libretro.so $(TARGET_DIR)/opt/rgos/lib/geolith_libretro.so
endef

$(eval $(generic-package))
