#!/usr/bin/env python3
"""Static regression checks for the independent TrimUI Smart Pro S target."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
script = (ROOT / "scripts/build.sh").read_text()
base = (ROOT / "config/buildroot/rgos_defconfig").read_text()
tsps = (ROOT / "config/buildroot/rgos_tsps_defconfig").read_text()
device = (ROOT / "distributions/RGOS/src/common/device.h").read_text()
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
docs = (ROOT / "distributions/RGOS/docs/devices/TRIMUI_SMART_PRO_S.md").read_text()
workflow = (ROOT / ".github/workflows/build-trimui-smart-pro-s.yml").read_text()
assert "BUILDROOT_DEFCONFIG=rgos_tsps_defconfig" in script
assert 'cp "$ROOT/config/buildroot/$BUILDROOT_DEFCONFIG"' in script
assert "BR2_cortex_a53=y" in base and "BR2_cortex_a55=y" in tsps
assert 'BR2_TARGET_OPTIMIZATION="-mcpu=cortex-a55"' in tsps
assert '#define DEV_PADL          "rgosnopadl"' in device
assert '#define DEV_PWR_GPIOS     { }' in device
assert '#define DEV_FB_PORTRAIT   0' in device
assert launcher.count('#if defined(RGOS_EVDEV_PAD)') >= 4
assert 'define RGOS_EVDEV_PAD 1' in device
assert "rgos.padl=ttyAS7 rgos.padr=ttyAS5" in docs
assert "DEVICE: trimui-smart-pro-s" in workflow
assert "BUILDROOT_DEFCONFIG" in script
print("TrimUI Smart Pro S independent target: ok")
