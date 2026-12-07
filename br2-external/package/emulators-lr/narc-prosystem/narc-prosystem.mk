NARC_PROSYSTEM_VERSION = narc
NARC_PROSYSTEM_SITE = $(NARC_PROSYSTEM_SRC)
NARC_PROSYSTEM_SITE_METHOD = local

define NARC_PROSYSTEM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_PROSYSTEM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/prosystem_libretro.so $(TARGET_DIR)/opt/narc/lib/prosystem_libretro.so
endef

$(eval $(generic-package))
