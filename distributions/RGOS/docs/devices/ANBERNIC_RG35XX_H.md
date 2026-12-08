# Anbernic RG35XX H (Allwinner H700) — initial RG OS target

Build with the dedicated KNULLI H700 image as the boot/kernel source:

```sh
DEVICE=anbernic-rg35xx-h ./build.sh
```

The GitHub Actions **Build RGOS image** workflow also offers `anbernic-rg35xx-h`.
The expected base asset for the default release settings is
`knulli-h700-rg35xx-h-scarab-20260511.img.gz`. The Knulli asset uses
`rg35xx-h` (without the `anbernic-` vendor prefix), while RGOS keeps the
`anbernic-rg35xx-h` device identifier for its own build configuration.

## Hardware profile

- SoC: Allwinner H700, 64-bit ARM Cortex-A53
- Panel: 3.5-inch 640×480 IPS (panel revision / DTB compatibility is inherited from KNULLI)
- Face-button layout: Nintendo-labelled mapping (A=right, B=bottom, X=top, Y=left). The RG35XX H build installs its own RetroArch input profile; TrimUI profiles are unchanged.
- Input: Linux evdev gamepad devices. While a game runs, the launcher translates their events into
  its fixed virtual uinput controller (A/B/X/Y, L/R, L2/R2, Select, Start, D-pad from the hat or from
  `BTN_DPAD_*`/arrow keys, and both sticks scaled to a common range), so the button indices in
  `retroarch-rg35xxh.cfg` do not depend on the kernel driver's codes. Stick clicks and MODE are not
  forwarded. `logs/rgos.log` lists the buttons and axes the pad reports at every game start
  (`input: pad event...`) and notes any button that is not mapped (`input: ... is not mapped`).
- UART pad MCU and TrimUI power GPIO handling are disabled for this target.
- Display is treated as native landscape framebuffer geometry; no TrimUI rotation is applied.

The build workflow also attempts to extract the matching KNULLI kernel modules from its root
filesystem and place them in the RG OS initramfs. This is needed for drivers that are modules rather
than built into the vendor kernel. The RG35XX H has Wi-Fi, Bluetooth, HDMI output and a dual microSD
arrangement. Their support is provided only to the extent exposed by the selected KNULLI
kernel/modules and this minimal RG OS userspace; this target does not yet provide dedicated RG OS
configuration screens or validation for those features.

## Important validation status

This is an initial software integration, not a claim of verified full hardware support. It has
not been boot-tested on a physical RG35XX H. In particular, confirm the correct KNULLI release
asset, partition layout and `SHARE` first-boot behavior, panel revision/DTB, audio, suspend/resume,
charging/battery reporting, Wi-Fi, Bluetooth, HDMI, and all controller buttons/analogue axes on
the actual unit before treating an image as release-ready. Do not flash an image built from this
branch to a card containing data you need to keep.

Official hardware specifications: https://anbernic.com/products/rg35xx-h
KNULLI device/kernel information: https://knulli.org/devices/anbernic/rg35xx-h/
KNULLI H700 firmware layout background: https://knulli.org/guides/firmware-extraction/h700-firmware-extract/

Neo Geo (Geolith): place cartridge images in `roms/neogeo/` (`.neo`) or Neo Geo CD images (`.cue` / `.chd`) in the same folder. Geolith requires BIOS archives in `bios/`: `aes.zip` for AES, `neogeo.zip` for MVS, and `neocd.zip` plus `neocdz.zip` for Neo Geo CD. The core supports Neo Geo AES/MVS/CD/CDZ.

PC Engine / TurboGrafx-16 (Beetle PCE Fast): place HuCard ROMs in `roms/pce/` (`.pce`). CD games can use `.cue`, `.ccd`, `.chd`, `.iso`, `.img`, or `.bin`; keep cue sheets and their referenced tracks together. CD-ROM2 games require the Super CD-ROM2 BIOS `syscard3.pce` in `/share/bios/`. The core supports PC Engine and TurboGrafx-16 CD-ROM2, but not SuperGrafx.
PICO-8 (FAKE-08): place `.p8` text carts and `.png` cartridge images (including `.p8.png`) in `roms/pico8/`. No BIOS is required; FAKE-08 is a compatibility reimplementation and is not fully compatible with the official PICO-8 runtime.
PlayStation (PCSX-ReARMed): place disc images in `roms/psx/` (`.cue`, `.chd`, `.pbp`, `.iso`, `.bin`, `.img`, `.mdf`, `.toc`, `.cbn`, `.ccd`, `.m3u`, or `.exe`). For multi-track games, use the `.cue` file and keep all referenced tracks beside it. Place a PlayStation BIOS such as `scph5501.bin` in `/share/bios/`; the core can fall back to an HLE BIOS if none is present, but compatibility may be reduced.
Neo Geo Pocket: place ROMs in `roms/ngp/`. Neo Geo Pocket Color: place ROMs in `roms/ngpc/`. Both use the Beetle NeoPop (`mednafen_ngp`) core, accept `.ngp`, `.ngc`, `.zip`, and `.7z` files, and do not require a BIOS.
