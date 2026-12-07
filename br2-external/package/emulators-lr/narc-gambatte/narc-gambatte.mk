NARC_GAMBATTE_VERSION = narc
NARC_GAMBATTE_SITE = $(NARC_GAMBATTE_SRC)
NARC_GAMBATTE_SITE_METHOD = local

# one core serves both the Game Boy and the Game Boy Color (the launcher lists them as two systems)
define NARC_GAMBATTE_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_GAMBATTE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/gambatte_libretro.so $(TARGET_DIR)/opt/narc/lib/gambatte_libretro.so
endef

$(eval $(generic-package))
