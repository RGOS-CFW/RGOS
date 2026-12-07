RGOS_GAMBATTE_VERSION = rgos
RGOS_GAMBATTE_SITE = $(RGOS_GAMBATTE_SRC)
RGOS_GAMBATTE_SITE_METHOD = local

# one core serves both the Game Boy and the Game Boy Color (the launcher lists them as two systems)
define RGOS_GAMBATTE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_GAMBATTE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/gambatte_libretro.so $(TARGET_DIR)/opt/rgos/lib/gambatte_libretro.so
endef

$(eval $(generic-package))
