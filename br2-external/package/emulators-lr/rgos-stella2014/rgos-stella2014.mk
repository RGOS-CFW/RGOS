RGOS_STELLA2014_VERSION = rgos
RGOS_STELLA2014_SITE = $(RGOS_STELLA2014_SRC)
RGOS_STELLA2014_SITE_METHOD = local

define RGOS_STELLA2014_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_STELLA2014_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/stella2014_libretro.so $(TARGET_DIR)/opt/rgos/lib/stella2014_libretro.so
endef

$(eval $(generic-package))
