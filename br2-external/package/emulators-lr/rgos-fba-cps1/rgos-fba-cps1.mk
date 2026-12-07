RGOS_FBA_CPS1_VERSION = rgos
RGOS_FBA_CPS1_SITE = $(RGOS_FBA_CPS1_SRC)
RGOS_FBA_CPS1_SITE_METHOD = local

define RGOS_FBA_CPS1_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define RGOS_FBA_CPS1_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/fbalpha2012_cps1_libretro.so $(TARGET_DIR)/opt/rgos/lib/fbalpha2012_cps1_libretro.so
endef

$(eval $(generic-package))
