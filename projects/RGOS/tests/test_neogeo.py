from pathlib import Path

root = Path(__file__).resolve().parents[3]
launcher = (root / 'distributions/RGOS/src/launcher/launcher.c').read_text()
build = (root / 'scripts/build.sh').read_text()
config = (root / 'projects/RGOS/buildroot/Config.in').read_text()
package = root / 'packages/emulators/rgos-geolith'

assert '{"Neo Geo", "neogeo", "/lib/geolith_libretro.so", ".neo .cue .chd"' in launcher
assert 'rgos-geolith/Config.in' in config
assert (package / 'Config.in').is_file()
assert (package / 'rgos-geolith.mk').is_file()
assert 'GEOLITH_URL=' in build and 'GEOLITH_SRC=' in build
assert 'geolith_libretro.so' in build
for cfg in ('rgos_defconfig', 'rgos_tsps_defconfig'):
    assert 'BR2_PACKAGE_RGOS_GEOLITH=y' in (root / 'config/buildroot' / cfg).read_text()
for doc in ('ANBERNIC_RG35XX_H.md', 'ANBERNIC_RG34XX_SP.md', 'TRIMUI_SMART_PRO.md', 'TRIMUI_SMART_PRO_S.md'):
    assert 'Neo Geo (Geolith)' in (root / 'distributions/RGOS/docs/devices' / doc).read_text()
print('Neo Geo Geolith integration: ok')
