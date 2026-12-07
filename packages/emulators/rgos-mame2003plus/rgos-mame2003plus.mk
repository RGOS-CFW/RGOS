RGOS_MAME2003PLUS_VERSION = rgos
RGOS_MAME2003PLUS_SITE = $(RGOS_MAME2003PLUS_SRC)
RGOS_MAME2003PLUS_SITE_METHOD = local

define RGOS_MAME2003PLUS_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_MAME2003PLUS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mame2003_plus_libretro.so $(TARGET_DIR)/opt/rgos/lib/mame2003_plus_libretro.so
endef

$(eval $(generic-package))
