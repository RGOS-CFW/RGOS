# TrimUI Brick (A133, TG5040 board) support

The Brick is built like the [Smart Pro](TRIMUI_SMART_PRO.md): the same Allwinner A133 boot chain
(Knulli's `knulli-a133-trimui-brick-scarab-<tag>.img.gz`), the same RG OS `/init`, launcher and RetroArch
payload, with the `tsb` launcher profile.

```
./build.sh brick                        # shortcut
DEVICE=trimui-brick ./build.sh          # same thing, explicit
```

In CI use the **Build RGOS - TrimUI Brick** workflow, or tick *TrimUI Brick* in the all-devices release workflow.
The result is `out/RG OS-trimui-brick.img.gz`. The Brick uses the same standard raw KNULLI SD-card image layout as the Smart Pro; it does not use a separate MMC-flash installation mode.

## What differs from the Smart Pro

| | Smart Pro | Brick |
|---|---|---|
| Panel | 1280x720 (portrait panel, rotated 90) | 1024x768 (4:3), native landscape, no rotation |
| Analog sticks | two | **none** |
| Pad input | two serial pad MCUs (ttyS4, ttyS3) | same pad MCUs, same decoder; only the D-pad, A/B/X/Y, L1/R1, L2/R2, Select, Start and Menu are used |

## No sticks

The launcher profile sets `DEV_HAS_STICKS 0`:

- the stick decoder is off by default (`rgos.stick=` on the kernel command line can still turn it on for testing);
- the virtual gamepad RetroArch sees has no analog axes;
- **Settings > Controller** only shows *Map controller buttons* (no *Flip X/Y axis*, no *Recalibrate sticks*);
- the first-boot button mapper asks for the 14 buttons and skips the four stick steps.

Systems that really need an analog stick (N64, PS1 analog-only titles, Dreamcast) are limited to what the D-pad
and shoulder buttons can do.

## Status

Initial integration, not yet validated on hardware. Assumptions to check on a real Brick:

- the pad MCUs answer on `ttyS4` / `ttyS3` at 19200 baud as on the Smart Pro (override with
  `rgos.padl= rgos.padr= rgos.baud=` on the kernel command line if not);
- the XR829 Wi-Fi driver is in the Knulli Brick image as on the Smart Pro (the build warns if not);
- the framebuffer reports 1024x768 (the launcher trusts the kernel geometry; `rgos.fb=` overrides it).

## Flash it

Flash the compressed image to a microSD card exactly as on the Smart Pro:

```sh
gzip -dc "out/RG OS-trimui-brick.img.gz" | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
```

Replace `/dev/sdX` with the microSD card device (verify it with `lsblk`; this overwrites the selected device). Insert the card into the Brick and power it on. This is SD-card installation, not internal eMMC flashing.
