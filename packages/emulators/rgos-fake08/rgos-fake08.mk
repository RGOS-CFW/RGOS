RGOS_FAKE08_VERSION = rgos
RGOS_FAKE08_SITE = $(RGOS_FAKE08_SRC)
RGOS_FAKE08_SITE_METHOD = local

# FAKE-08 keeps its libretro target in platform/libretro. The Makefile
# uses CXX for both C and C++ compilation and builds fake08_libretro.so.
define RGOS_FAKE08_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D)/platform/libretro platform=unix CC="$(TARGET_CXX)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)"
endef

define RGOS_FAKE08_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/platform/libretro/fake08_libretro.so $(TARGET_DIR)/opt/rgos/lib/fake08_libretro.so
endef

$(eval $(generic-package))
