# Cover art

Cover art is **not scraped, downloaded or fetched automatically**. You supply the
images yourself and the launcher shows the one that matches the selected game, beside
the ROM list.

## Where to put files

On the SHARE partition (visible as a normal drive when you plug the SD card into a PC):

```
SHARE/boxart/<system-folder>/<name>.<ext>
```

`<system-folder>` is the same folder name used under `roms/` (see
[SYSTEMS_AND_ROMS.md](../games/SYSTEMS_AND_ROMS.md)). `<name>` can be either:

- the full ROM filename: `Super Mario World.sfc.png`
- the ROM filename without its extension: `Super Mario World.png`

Example:

```
SHARE/roms/snes/Super Mario World.sfc
SHARE/boxart/snes/Super Mario World.png
```

## Supported images

PNG, JPG/JPEG, BMP, GIF (first frame) and TGA, in any pixel size and colour depth
(progressive JPEG, interlaced PNG, 8/16-bit, transparency). Extensions can be upper or
lower case. The launcher tries them in this order: png, jpg, jpeg, bmp, gif, tga.

## How it is drawn

- The image is decoded once, scaled down to fit the panel with its aspect ratio kept
  (small images are enlarged at most 4x), and cached until you select another game.
- Transparent areas are blended onto the panel's card colour.
- Images over about 40 megapixels show **Image too large**, so the device does not run
  out of RAM. Resize those first.
- A corrupt or unknown file shows **Unsupported image**; no file shows **No cover art**.

## Tips

- Cover art is only shown in the ROM list of a system, not on Favorites or History.
- Small files load fastest. Something around 400x400 pixels is plenty for the panel.
- Names must match exactly, including spaces and punctuation.
