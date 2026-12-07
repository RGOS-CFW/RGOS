#!/usr/bin/env python3
"""Static regression checks for the Anbernic RG34XX-SP target."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
script = (ROOT / "scripts/build.sh").read_text()
device = (ROOT / "distributions/RGOS/src/common/device.h").read_text()
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
workflow = (ROOT / ".github/workflows/build-anbernic-rg34xx-sp.yml").read_text()
release = (ROOT / ".github/workflows/release-all-devices.yml").read_text()
doc = (ROOT / "distributions/RGOS/docs/devices/ANBERNIC_RG34XX_SP.md").read_text()
assert "anbernic-rg34xx-sp) KNULLI_DEVICE=rg34xx-sp" in script
assert "RGOS_DEVICE=rg34xxsp" in script and "anbernic-rg35xx-h|anbernic-rg34xx-sp) KNULLI_SOC=h700" in script
assert '"$RGOS_DEVICE" == rg35xxh || "$RGOS_DEVICE" == rg34xxsp' in script
assert "RGOS_DEVICE_RG34XXSP" in device and '#define DEV_NAME          "RG34XXSP"' in device
assert "EV_SW" in launcher and "SW_LID" in launcher and "suspend_requested = 1" in launcher
assert "DEVICE: anbernic-rg34xx-sp" in workflow and "knulli-${soc}-rg34xx-sp-" in workflow
assert "device_anbernic_rg34xx_sp" in release and '"knulli_asset_device":"rg34xx-sp"' in release
assert "knulli-h700-rg34xx-sp-scarab-20260511.img.gz" in doc
print("Anbernic RG34XX-SP target: ok")
