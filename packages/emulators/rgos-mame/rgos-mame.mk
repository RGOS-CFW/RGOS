RGOS_MAME_VERSION = rgos
RGOS_MAME_SITE = $(RGOS_MAME_SRC)
RGOS_MAME_SITE_METHOD = local

# Current MAME uses its dedicated libretro makefile and is cross-compiled for AArch64.
# MAME builds its own host tools (genie, ...) with the makefile's CC/CXX/AR. Passing the
# cross compiler as CC/CXX/AR makes genie an aarch64 binary that the x86 build host cannot run
# ("genie: Syntax error: Unterminated quoted string"). So the target toolchain goes in through
# OVERRIDE_*/CROSS_BUILD=1, which MAME applies only to the target, and CC/CXX/AR stay the host's.
# LIBRETRO_CPU= stops Makefile.libretro from guessing x86_64 from the host.
define RGOS_MAME_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro \
		PTR64=1 LIBRETRO_CPU= PLATFORM=arm64 ARCHITECTURE= NOASM=1 FORCE_DRC_C_BACKEND=1 USE_QTDEBUG=0 \
		CROSS_BUILD=1 \
		OVERRIDE_CC="$(TARGET_CC)" OVERRIDE_CXX="$(TARGET_CXX)" \
		OVERRIDE_LD="$(TARGET_LD)" OVERRIDE_AR="$(TARGET_AR)"
endef

define RGOS_MAME_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/mame_libretro.so $(TARGET_DIR)/opt/rgos/lib/mame_libretro.so
endef

$(eval $(generic-package))
