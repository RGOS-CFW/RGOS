#!/usr/bin/env python3
"""Static integration checks for Game Gear / Sega Genesis / Genesis Plus GX support."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
config = (ROOT / "projects/RGOS/buildroot/Config.in").read_text()
defconfig = (ROOT / "config/buildroot/rgos_defconfig").read_text()
build = (ROOT / "scripts/build.sh").read_text()
docs = (ROOT / "distributions/RGOS/docs/devices/TRIMUI_SMART_PRO.md").read_text()
assert '{"Game Gear", "gamegear", "/lib/genesis_plus_gx_libretro.so", ".gg .bin .zip", "1.1111"}' in launcher
assert 'rgos-genesis-plus-gx/Config.in' in config
assert 'BR2_PACKAGE_RGOS_GENESIS_PLUS_GX=y' in defconfig
assert 'GENESIS_PLUS_GX_SRC="$WORK/genesis-plus-gx-src"' in build
assert '"$GENESIS_PLUS_GX_SRC"' in next(line for line in build.splitlines() if line.startswith("    mkdir -p"))
assert 'genesis_plus_gx_libretro.so' in build
assert 'roms/gamegear/' in docs
print("Game Gear / Genesis Plus GX integration: ok")
