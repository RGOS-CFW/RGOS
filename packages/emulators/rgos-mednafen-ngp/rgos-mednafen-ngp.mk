RGOS_MEDNAFEN_NGP_VERSION = rgos
RGOS_MEDNAFEN_NGP_SITE = $(RGOS_MEDNAFEN_NGP_SRC)
RGOS_MEDNAFEN_NGP_SITE_METHOD = local

# Beetle NeoPop builds as a standalone libretro core with the Unix platform target.
define RGOS_MEDNAFEN_NGP_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_MEDNAFEN_NGP_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mednafen_ngp_libretro.so $(TARGET_DIR)/opt/rgos/lib/mednafen_ngp_libretro.so
endef

$(eval $(generic-package))
