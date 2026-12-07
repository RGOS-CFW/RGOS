NARC_A5200_VERSION = narc
NARC_A5200_SITE = $(NARC_A5200_SRC)
NARC_A5200_SITE_METHOD = local

define NARC_A5200_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_A5200_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/a5200_libretro.so $(TARGET_DIR)/opt/narc/lib/a5200_libretro.so
endef

$(eval $(generic-package))
