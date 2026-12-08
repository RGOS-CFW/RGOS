RGOS_LAUNCHER_VERSION = 1
RGOS_LAUNCHER_SITE = $(RGOS_FRONTEND_SRC)
RGOS_LAUNCHER_SITE_METHOD = local

define RGOS_LAUNCHER_BUILD_CMDS
	$(TARGET_CC) -static -O2 -Wall -include $(BR2_EXTERNAL_RGOS_PATH)/device_profile.h -I$(RGOS_SRC)/common -o $(@D)/rgos-launcher $(@D)/launcher.c -lm
endef

define RGOS_LAUNCHER_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/rgos-launcher $(TARGET_DIR)/opt/rgos/bin/rgos-launcher
endef

$(eval $(generic-package))
