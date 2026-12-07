#!/usr/bin/env python3
"""Static integration checks for Sega Master System via Genesis Plus GX."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
config = (ROOT / "packages/emulators/rgos-genesis-plus-gx/Config.in").read_text()
build = (ROOT / "scripts/build.sh").read_text()
docs = (ROOT / "distributions/RGOS/docs/devices/TRIMUI_SMART_PRO.md").read_text()
assert '{"Sega Master System", "mastersystem", "/lib/genesis_plus_gx_libretro.so", ".sms .bin .zip", "1.3333"}' in launcher
assert 'Game Gear, Master System and Sega Genesis' in config
assert 'Master System' in build and 'genesis_plus_gx_libretro.so' in build
assert 'roms/mastersystem/' in docs
assert 'all three run on the same Genesis Plus GX core' in docs
print("Sega Master System / Genesis Plus GX integration: ok")
