NARC_FCEUMM_VERSION = narc
NARC_FCEUMM_SITE = $(NARC_FCEUMM_SRC)
NARC_FCEUMM_SITE_METHOD = local

define NARC_FCEUMM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=unix CC="$(TARGET_CC)"
endef

define NARC_FCEUMM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/fceumm_libretro.so $(TARGET_DIR)/opt/narc/lib/fceumm_libretro.so
endef

$(eval $(generic-package))
