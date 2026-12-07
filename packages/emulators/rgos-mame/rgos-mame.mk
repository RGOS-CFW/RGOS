RGOS_MAME_VERSION = rgos
RGOS_MAME_SITE = $(RGOS_MAME_SRC)
RGOS_MAME_SITE_METHOD = local

# Current MAME uses its dedicated libretro makefile. PTR64 selects the AArch64 build.
define RGOS_MAME_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro PTR64=1 CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_MAME_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mame_libretro.so $(TARGET_DIR)/opt/rgos/lib/mame_libretro.so
endef

$(eval $(generic-package))
