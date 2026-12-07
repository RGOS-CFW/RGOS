from pathlib import Path

root = Path(__file__).resolve().parents[3]
launcher = (root / "distributions/RGOS/src/launcher/launcher.c").read_text()
build = (root / "scripts/build.sh").read_text()
config = (root / "projects/RGOS/buildroot/Config.in").read_text()
pkg = root / "packages/emulators/rgos-mednafen-ngp"
assert '{"Neo Geo Pocket", "ngp", "/lib/mednafen_ngp_libretro.so"' in launcher
assert '{"Neo Geo Pocket Color", "ngpc", "/lib/mednafen_ngp_libretro.so"' in launcher
assert "mednafen_ngp_libretro.so" in build and "MEDNAFEN_NGP_URL=" in build
assert "rgos-mednafen-ngp/Config.in" in config
assert (pkg / "Config.in").is_file() and (pkg / "rgos-mednafen-ngp.mk").is_file()
for cfg in ("rgos_defconfig", "rgos_tsps_defconfig"):
    assert "BR2_PACKAGE_RGOS_MEDNAFEN_NGP=y" in (root / "config/buildroot" / cfg).read_text()
for doc in ("ANBERNIC_RG35XX_H.md", "ANBERNIC_RG34XX_SP.md", "TRIMUI_SMART_PRO.md", "TRIMUI_SMART_PRO_S.md"):
    text = (root / "distributions/RGOS/docs/devices" / doc).read_text()
    assert "roms/ngp/" in text and "roms/ngpc/" in text
print("Neo Geo Pocket / Color Beetle NeoPop integration: ok")
