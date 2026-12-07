NARC_STELLA2014_VERSION = narc
NARC_STELLA2014_SITE = $(NARC_STELLA2014_SRC)
NARC_STELLA2014_SITE_METHOD = local

define NARC_STELLA2014_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_STELLA2014_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/stella2014_libretro.so $(TARGET_DIR)/opt/narc/lib/stella2014_libretro.so
endef

$(eval $(generic-package))
