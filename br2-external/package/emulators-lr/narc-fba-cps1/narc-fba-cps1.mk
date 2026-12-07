NARC_FBA_CPS1_VERSION = narc
NARC_FBA_CPS1_SITE = $(NARC_FBA_CPS1_SRC)
NARC_FBA_CPS1_SITE_METHOD = local

define NARC_FBA_CPS1_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_FBA_CPS1_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/fbalpha2012_cps1_libretro.so $(TARGET_DIR)/opt/narc/lib/fbalpha2012_cps1_libretro.so
endef

$(eval $(generic-package))
