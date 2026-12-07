NARC_MGBA_VERSION = narc
NARC_MGBA_SITE = $(NARC_MGBA_SRC)
NARC_MGBA_SITE_METHOD = local
NARC_MGBA_DEPENDENCIES = zlib

# upstream mGBA builds its libretro core through CMake; everything except the core is switched off
NARC_MGBA_CONF_OPTS = \
	-DCMAKE_BUILD_TYPE=Release \
	-DBUILD_LIBRETRO=ON \
	-DBUILD_QT=OFF \
	-DBUILD_SDL=OFF \
	-DBUILD_GL=OFF \
	-DBUILD_GLES2=OFF \
	-DBUILD_GLES3=OFF \
	-DBUILD_SHARED=ON \
	-DBUILD_STATIC=OFF \
	-DBUILD_TEST=OFF \
	-DBUILD_EXAMPLE=OFF \
	-DENABLE_SCRIPTING=OFF \
	-DUSE_DISCORD_RPC=OFF \
	-DUSE_FFMPEG=OFF \
	-DUSE_EPOXY=OFF \
	-DCMAKE_C_FLAGS="$(TARGET_CFLAGS) -O2 -ffunction-sections -fdata-sections" \
	-DCMAKE_SHARED_LINKER_FLAGS="$(TARGET_LDFLAGS) -Wl,--gc-sections -lz" \
	-DCMAKE_MODULE_LINKER_FLAGS="$(TARGET_LDFLAGS) -Wl,--gc-sections -lz"

# Link the libretro module against Buildroot zlib explicitly. Without this, the
# core builds with an unresolved crc32 symbol and RetroArch cannot dlopen it.
# Build only the libretro target; the default all target also builds unused libraries.
define NARC_MGBA_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(BR2_CMAKE) --build $(NARC_MGBA_BUILDDIR) --target mgba_libretro -j$(PARALLEL_JOBS)
endef

# the core is only needed as a plain file, so skip the cmake install step and pick the .so out of the build dir
define NARC_MGBA_INSTALL_TARGET_CMDS
	so="$$(find $(@D) -name mgba_libretro.so | head -n1)"; \
	test -n "$$so" || { echo "mgba_libretro.so not found in $(@D)" >&2; exit 1; }; \
	$(INSTALL) -D -m 0755 "$$so" $(TARGET_DIR)/opt/narc/lib/mgba_libretro.so
endef

$(eval $(cmake-package))
