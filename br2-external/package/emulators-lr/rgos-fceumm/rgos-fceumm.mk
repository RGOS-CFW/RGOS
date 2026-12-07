RGOS_FCEUMM_VERSION = rgos
RGOS_FCEUMM_SITE = $(RGOS_FCEUMM_SRC)
RGOS_FCEUMM_SITE_METHOD = local

define RGOS_FCEUMM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=unix CC="$(TARGET_CC)"
endef

define RGOS_FCEUMM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/fceumm_libretro.so $(TARGET_DIR)/opt/rgos/lib/fceumm_libretro.so
endef

$(eval $(generic-package))
