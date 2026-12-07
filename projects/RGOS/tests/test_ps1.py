from pathlib import Path
root = Path(__file__).resolve().parents[3]
launcher = (root / "distributions/RGOS/src/launcher/launcher.c").read_text()
build = (root / "scripts/build.sh").read_text()
config = (root / "projects/RGOS/buildroot/Config.in").read_text()
pkg = root / "packages/emulators/rgos-pcsx-rearmed"
assert '{"PlayStation", "psx", "/lib/pcsx_rearmed_libretro.so"' in launcher
assert "PCSX_REARMED_URL=" in build and "Makefile.libretro" in build
assert "RGOS_PCSX_REARMED_SRC=$PCSX_REARMED_SRC" in build
assert "pcsx_rearmed_libretro.so" in build
assert "platform=arm64" in (pkg / "rgos-pcsx-rearmed.mk").read_text()
assert "rgos-pcsx-rearmed/Config.in" in config
assert (pkg / "Config.in").is_file() and (pkg / "rgos-pcsx-rearmed.mk").is_file()
for cfg in ("rgos_defconfig", "rgos_tsps_defconfig"):
    assert "BR2_PACKAGE_RGOS_PCSX_REARMED=y" in (root / "config/buildroot" / cfg).read_text()
for doc in (root / "distributions/RGOS/docs/devices").glob("*.md"):
    text = doc.read_text()
    if "PICO-8 (FAKE-08)" in text:
        assert "roms/psx/" in text
print("PlayStation PCSX-ReARMed integration: ok")
