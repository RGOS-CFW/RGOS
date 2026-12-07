#!/usr/bin/env python3
"""Static integration checks for Sega Genesis support via Genesis Plus GX."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
launcher = (ROOT / "src/launcher/launcher.c").read_text()
package = (ROOT / "br2-external/package/emulators-lr/rgos-genesis-plus-gx/rgos-genesis-plus-gx.mk").read_text()
config = (ROOT / "br2-external/package/emulators-lr/rgos-genesis-plus-gx/Config.in").read_text()
build = (ROOT / "build.sh").read_text()
docs = (ROOT / "docs/TRIMUI_SMART_PRO.md").read_text()
assert '{"Sega Genesis", "genesis", "/lib/genesis_plus_gx_libretro.so", ".md .mdx .gen .smd .bin .zip", "1.3333"}' in launcher
assert 'Game Gear, Master System and Sega Genesis' in config
assert 'Genesis Plus GX' in package and 'genesis_plus_gx_libretro.so' in package
assert 'Genesis Plus GX' in build and 'genesis_plus_gx_libretro.so' in build
assert 'roms/genesis/' in docs
assert 'same Genesis Plus GX core' in docs
print("Sega Genesis / Genesis Plus GX integration: ok")
