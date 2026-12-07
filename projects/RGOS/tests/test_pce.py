from pathlib import Path
root = Path(__file__).resolve().parents[3]
launcher = (root / "distributions/RGOS/src/launcher/launcher.c").read_text()
build = (root / "scripts/build.sh").read_text()
config = (root / "projects/RGOS/buildroot/Config.in").read_text()
pkg = root / "packages/emulators/rgos-mednafen-pce-fast"
assert '{"PC Engine", "pce", "/lib/mednafen_pce_fast_libretro.so"' in launcher
assert "mednafen_pce_fast_libretro.so" in build and "MEDNAFEN_PCE_FAST_URL=" in build
assert "rgos-mednafen-pce-fast/Config.in" in config
assert (pkg / "Config.in").is_file() and (pkg / "rgos-mednafen-pce-fast.mk").is_file()
for cfg in ("rgos_defconfig", "rgos_tsps_defconfig"):
    assert "BR2_PACKAGE_RGOS_MEDNAFEN_PCE_FAST=y" in (root / "config/buildroot" / cfg).read_text()
for doc in (root / "distributions/RGOS/docs/devices").glob("*.md"):
    text = doc.read_text()
    if "Neo Geo Pocket:" in text:
        assert "roms/pce/" in text
print("PC Engine Beetle PCE Fast integration: ok")
