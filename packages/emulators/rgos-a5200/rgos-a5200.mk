RGOS_A5200_VERSION = rgos
RGOS_A5200_SITE = $(RGOS_A5200_SRC)
RGOS_A5200_SITE_METHOD = local

define RGOS_A5200_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_A5200_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/a5200_libretro.so $(TARGET_DIR)/opt/rgos/lib/a5200_libretro.so
endef

$(eval $(generic-package))
