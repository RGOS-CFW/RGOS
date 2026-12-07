RGOS_PROSYSTEM_VERSION = rgos
RGOS_PROSYSTEM_SITE = $(RGOS_PROSYSTEM_SRC)
RGOS_PROSYSTEM_SITE_METHOD = local

define RGOS_PROSYSTEM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_PROSYSTEM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/prosystem_libretro.so $(TARGET_DIR)/opt/rgos/lib/prosystem_libretro.so
endef

$(eval $(generic-package))
