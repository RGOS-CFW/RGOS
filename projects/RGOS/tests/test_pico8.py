from pathlib import Path
root = Path(__file__).resolve().parents[3]
launcher = (root / "distributions/RGOS/src/launcher/launcher.c").read_text()
build = (root / "scripts/build.sh").read_text()
config = (root / "projects/RGOS/buildroot/Config.in").read_text()
pkg = root / "packages/emulators/rgos-fake08"
assert '{"PICO-8", "pico8", "/lib/fake08_libretro.so", ".p8 .png"' in launcher
assert "fake08_libretro.so" in build and "FAKE08_URL=" in build
assert "RGOS_FAKE08_SRC=$FAKE08_SRC" in build
assert "submodule update --init --depth 1" in build
assert "rgos-fake08/Config.in" in config
assert (pkg / "Config.in").is_file() and (pkg / "rgos-fake08.mk").is_file()
for cfg in ("rgos_defconfig", "rgos_tsps_defconfig"):
    assert "BR2_PACKAGE_RGOS_FAKE08=y" in (root / "config/buildroot" / cfg).read_text()
for doc in (root / "distributions/RGOS/docs/devices").glob("*.md"):
    text = doc.read_text()
    if "PC Engine / TurboGrafx-16" in text:
        assert "roms/pico8/" in text
print("PICO-8 FAKE-08 integration: ok")
