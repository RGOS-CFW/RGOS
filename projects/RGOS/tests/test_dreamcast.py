from pathlib import Path

root = Path(__file__).resolve().parents[3]
launcher = (root / "work/rgos-frontend/launcher.c").read_text()
assert '{"Sega Dreamcast", "dreamcast", "flycast_libretro.so"' in launcher
assert '{"flycast_libretro.so", "Flycast (Sega Dreamcast)"}' in launcher
assert "| Sega Dreamcast | `dreamcast` | Flycast |" in (root / "distributions/RGOS/docs/games/SYSTEMS_AND_ROMS.md").read_text()
print("Dreamcast Flycast integration: ok")
