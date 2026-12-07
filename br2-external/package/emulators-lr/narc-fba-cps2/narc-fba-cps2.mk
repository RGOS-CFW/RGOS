NARC_FBA_CPS2_VERSION = narc
NARC_FBA_CPS2_SITE = $(NARC_FBA_CPS2_SRC)
NARC_FBA_CPS2_SITE_METHOD = local

define NARC_FBA_CPS2_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f makefile.libretro platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)"
endef

define NARC_FBA_CPS2_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/fbalpha2012_cps2_libretro.so $(TARGET_DIR)/opt/narc/lib/fbalpha2012_cps2_libretro.so
endef

$(eval $(generic-package))
