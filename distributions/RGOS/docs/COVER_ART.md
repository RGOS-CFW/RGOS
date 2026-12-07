# RGOS local game cover art

Cover art is **not scraped, downloaded, or fetched automatically**. Add your own
artwork to the SHARE partition:

`/share/boxart/<system-folder>/<exact-rom-filename>.bmp`

For example, for `Super Mario World.sfc` in the `snes` ROM folder:

`/share/boxart/snes/Super Mario World.sfc.bmp`

The launcher displays the selected game's artwork beside the ROM list. Artwork
must be an uncompressed Windows BMP (24-bit or 32-bit); other image formats are
not currently supported. If no matching file exists, the panel displays
"No cover art". The filename must match the ROM filename exactly, including its
extension, with `.bmp` appended.
