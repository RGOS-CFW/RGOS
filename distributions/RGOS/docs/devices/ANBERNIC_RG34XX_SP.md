# Anbernic RG34XX-SP (Allwinner H700) — initial RG OS target

Build with the dedicated KNULLI H700 image as the boot/kernel source:

```sh
DEVICE=anbernic-rg34xx-sp ./build.sh
```

The GitHub Actions **Build RGOS - Anbernic RG34XX-SP** workflow (`build-anbernic-rg34xx-sp.yml`)
and the all-devices release workflow also offer `anbernic-rg34xx-sp`.
The expected base asset for the default release settings is
`knulli-h700-rg34xx-sp-scarab-20260511.img.gz`. The Knulli asset uses
`rg34xx-sp` (without the `anbernic-` vendor prefix), while RGOS keeps the
`anbernic-rg34xx-sp` device identifier for its own build configuration.
Use the RG34XX-SP asset, not the plain RG34XX one: only the SP image carries the SP's device tree
(lid switch, SP power wiring).

## Hardware profile

- SoC: Allwinner H700, 64-bit ARM Cortex-A53 (same SoC family as the RG35XX H, so the same
  Buildroot defconfig and cores are used)
- Panel: 3.4-inch 720×480 IPS, clamshell (panel/DTB compatibility is inherited from KNULLI)
- Controls: D-pad, A/B/X/Y, L1/R1/L2/R2, Start/Select/Menu and two analogue sticks, all read through
  Linux evdev. The launcher forwards the standard Linux key and absolute-axis events into its virtual
  uinput controller while a game is running; axis ranges are copied from the detected hardware device.
- Face-button layout: Nintendo-labelled mapping (A=right, B=bottom, X=top, Y=left), the same RetroArch
  input profile as the RG35XX H. TrimUI profiles are unchanged.
- Lid: the hall-sensor lid switch (`SW_LID`) is handled by the launcher. Closing the lid suspends the
  system exactly like a power-button press (the game is stopped, the backlight is blanked and restored
  on resume). It is never forwarded to games. Resume is by the power button; whether opening the lid
  also wakes the unit depends on the wake source the KNULLI kernel configures for the switch.
- UART pad MCU and TrimUI power GPIO handling are disabled for this target.
- Display is treated as native landscape framebuffer geometry; no TrimUI rotation is applied. If the
  picture is wrongly rotated on your unit, `CMDLINE` can add `rgos.rot=` / `rgos.fb=` overrides.

The build workflow also attempts to extract the matching KNULLI kernel modules from its root
filesystem and place them in the RG OS initramfs. Wi-Fi, Bluetooth and HDMI output are provided only
to the extent exposed by the selected KNULLI kernel/modules and this minimal RG OS userspace; this
target does not yet provide dedicated RG OS configuration screens or validation for those features.

## Important validation status

This is an initial software integration, not a claim of verified full hardware support. It has
not been boot-tested on a physical RG34XX-SP. In particular, confirm the correct KNULLI release
asset, partition layout and `SHARE` first-boot behavior, panel/DTB, audio, lid close/open behavior,
suspend/resume, charging/battery reporting, Wi-Fi, Bluetooth, HDMI, and all controller buttons and
both analogue sticks on the actual unit before treating an image as release-ready. Do not flash an
image built from this branch to a card containing data you need to keep.

Official hardware specifications: https://anbernic.com/products/rg34xx-sp
KNULLI device/kernel information: https://knulli.org/devices/anbernic/rg34xx-sp/

Neo Geo (Geolith): place cartridge images in `roms/neogeo/` (`.neo`) or Neo Geo CD images (`.cue` / `.chd`) in the same folder. Geolith requires BIOS archives in `bios/`: `aes.zip` for AES, `neogeo.zip` for MVS, and `neocd.zip` plus `neocdz.zip` for Neo Geo CD. The core supports Neo Geo AES/MVS/CD/CDZ.

PC Engine / TurboGrafx-16 (Beetle PCE Fast): place HuCard ROMs in `roms/pce/` (`.pce`). CD games can use `.cue`, `.ccd`, `.chd`, `.iso`, `.img`, or `.bin`; keep cue sheets and their referenced tracks together. CD-ROM2 games require the Super CD-ROM2 BIOS `syscard3.pce` in `/share/bios/`. The core supports PC Engine and TurboGrafx-16 CD-ROM2, but not SuperGrafx.
PICO-8 (FAKE-08): place `.p8` text carts and `.png` cartridge images (including `.p8.png`) in `roms/pico8/`. No BIOS is required; FAKE-08 is a compatibility reimplementation and is not fully compatible with the official PICO-8 runtime.
PlayStation (PCSX-ReARMed): place disc images in `roms/psx/` (`.cue`, `.chd`, `.pbp`, `.iso`, `.bin`, `.img`, `.mdf`, `.toc`, `.cbn`, `.ccd`, `.m3u`, or `.exe`). For multi-track games, use the `.cue` file and keep all referenced tracks beside it. Place a PlayStation BIOS such as `scph5501.bin` in `/share/bios/`; the core can fall back to an HLE BIOS if none is present, but compatibility may be reduced.
Neo Geo Pocket: place ROMs in `roms/ngp/`. Neo Geo Pocket Color: place ROMs in `roms/ngpc/`. Both use the Beetle NeoPop (`mednafen_ngp`) core, accept `.ngp`, `.ngc`, `.zip`, and `.7z` files, and do not require a BIOS.
