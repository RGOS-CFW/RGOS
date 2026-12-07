NARC_LAUNCHER_VERSION = 1
NARC_LAUNCHER_SITE = $(NARC_SRC)/launcher
NARC_LAUNCHER_SITE_METHOD = local

define NARC_LAUNCHER_BUILD_CMDS
	$(TARGET_CC) -static -O2 -Wall $(NARC_DEFS) -I$(NARC_SRC)/common -o $(@D)/narc-launcher $(@D)/launcher.c -lm
endef

define NARC_LAUNCHER_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/narc-launcher $(TARGET_DIR)/opt/narc/bin/narc-launcher
endef

$(eval $(generic-package))
