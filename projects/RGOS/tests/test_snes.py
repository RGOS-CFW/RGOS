#!/usr/bin/env python3
"""Static integration checks for Super Nintendo support via Snes9x."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
package = (ROOT / "packages/emulators/rgos-snes9x/rgos-snes9x.mk").read_text()
config = (ROOT / "packages/emulators/rgos-snes9x/Config.in").read_text()
external = (ROOT / "projects/RGOS/buildroot/Config.in").read_text()
build = (ROOT / "scripts/build.sh").read_text()

assert '{"Super Nintendo", "snes", "/lib/snes9x_libretro.so", ".sfc .smc .swc .fig .bs .zip", "1.3333"}' in launcher
assert "Snes9x libretro core" in config
assert "$(MAKE) -C $(@D)/libretro" in package and "$(@D)/libretro/snes9x_libretro.so" in package
assert "rgos-snes9x/Config.in" in external
assert "SNES9X_URL" in build and "SNES9X_SRC" in build
assert "https://github.com/snes9xgit/snes9x.git" in build
assert "libretro/Makefile" in build
assert "snes9x_libretro.so" in build
for defconfig in ("rgos_defconfig", "rgos_tsps_defconfig"):
    text = (ROOT / "config/buildroot" / defconfig).read_text()
    assert "BR2_PACKAGE_RGOS_SNES9X=y" in text
print("Super Nintendo / Snes9x integration: ok")
