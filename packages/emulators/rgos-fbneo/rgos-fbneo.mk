RGOS_FBNEO_VERSION = rgos
RGOS_FBNEO_SITE = $(RGOS_FBNEO_SRC)
RGOS_FBNEO_SITE_METHOD = local

# the libretro Makefile lives in src/burner/libretro and uses paths relative to the repository root
define RGOS_FBNEO_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/src/burner/libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_FBNEO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/src/burner/libretro/fbneo_libretro.so $(TARGET_DIR)/opt/rgos/lib/fbneo_libretro.so
endef

$(eval $(generic-package))
