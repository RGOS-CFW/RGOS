NARC_INIT_VERSION = 1
NARC_INIT_SITE = $(NARC_SRC)/init
NARC_INIT_SITE_METHOD = local

define NARC_INIT_BUILD_CMDS
	$(TARGET_CC) -static -O2 -Wall $(NARC_DEFS) -I$(NARC_SRC)/common -I$(NARC_GEN) -o $(@D)/narc-init $(@D)/init.c $(@D)/share.c $(@D)/bootlog.c
endef

define NARC_INIT_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/narc-init $(TARGET_DIR)/opt/narc/init
endef

$(eval $(generic-package))
