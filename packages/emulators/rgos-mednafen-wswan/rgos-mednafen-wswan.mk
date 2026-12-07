RGOS_MEDNAFEN_WSWAN_VERSION = rgos
RGOS_MEDNAFEN_WSWAN_SITE = $(RGOS_MEDNAFEN_WSWAN_SRC)
RGOS_MEDNAFEN_WSWAN_SITE_METHOD = local

# Beetle WonderSwan provides one core for both monochrome and Color systems.
define RGOS_MEDNAFEN_WSWAN_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_MEDNAFEN_WSWAN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mednafen_wswan_libretro.so $(TARGET_DIR)/opt/rgos/lib/mednafen_wswan_libretro.so
endef

$(eval $(generic-package))
