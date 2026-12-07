RGOS_HANDY_VERSION = rgos
RGOS_HANDY_SITE = $(RGOS_HANDY_SRC)
RGOS_HANDY_SITE_METHOD = local

define RGOS_HANDY_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_HANDY_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/handy_libretro.so $(TARGET_DIR)/opt/rgos/lib/handy_libretro.so
endef

$(eval $(generic-package))
