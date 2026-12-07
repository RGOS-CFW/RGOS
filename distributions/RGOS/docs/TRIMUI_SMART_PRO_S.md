# RG OS — TrimUI Smart Pro S (TG5050 / Allwinner A523)

The Smart Pro S is a separate RG OS target. It is **not** the TrimUI Smart Pro (TG5040 / A133), and it does not use the Smart Pro's Buildroot CPU profile or its default hardware assumptions.

## Target architecture

- SoC: Allwinner A523, ARM64 Cortex-A55 CPU cluster.
- Display: 1280×720 class panel; the launcher now trusts the framebuffer geometry and stride reported by the active kernel. It does not force a portrait framebuffer layout.
- Input: Linux evdev gamepad devices are supported and forwarded to a stable RG OS virtual gamepad. The legacy `ttyAS` MCU path remains available as a fallback.
- Kernel/boot chain: this target continues to use the matching KNULLI vendor bootloader, kernel and DTB. The mainline A523 work is not selected as the default boot path because its current public status reports that the display pipeline binds but still does not produce a usable image on hardware.
- Userland: a dedicated Buildroot defconfig targets Cortex-A55 (`rgos_tsps_defconfig`). The Smart Pro's A133/Cortex-A53 configuration is not used for this device.

## Build

```sh
DEVICE=trimui-smart-pro-s ./build.sh
```

The GitHub Actions workflow is `.github/workflows/build-trimui-smart-pro-s.yml`. It is independent of the Smart Pro and RG35XX H workflows.

## Input behavior

The launcher scans `/dev/input/event*`, identifies gamepad-capable devices, and forwards their Linux key/axis events to the RG OS uinput device. This is the default input path. To use the legacy UART MCU parser on a kernel that exposes the controllers only as serial streams, explicitly add `rgos.padl=ttyAS7 rgos.padr=ttyAS5` to the kernel command line. The UART ports are not opened by default, avoiding competition with a kernel input driver.

No GPIO is driven by default. The former PK15/GPIO 335 setting was an unverified board-level assumption and is no longer enabled automatically. If the serial controller path is needed and the controller rail is not already enabled by the kernel, collect hardware diagnostics first and then set an explicit `rgos.pwr=` override only after the correct GPIO has been confirmed.

Optional kernel-command-line overrides remain supported:

- `rgos.padl=ttyAS7` and `rgos.padr=ttyAS5` — serial controller endpoints.
- `rgos.baud=9600` — serial baud rate.
- `rgos.pwr=` — explicitly disable GPIO handling; a non-empty value is only for a confirmed board pinout.
- `rgos.fb=native` — use the kernel-reported framebuffer geometry.
- `rgos.fb=portrait` — force the legacy portrait-memory interpretation only if a device boot log proves it is required.
- `rgos.rot=0|90|180|270` — set display rotation.
- `rgos.tz=<POSIX TZ>` — initial timezone; the saved SHARE setting takes precedence.

## Image layout and storage

The Smart Pro S workflow uses the KNULLI Smart Pro S image as the source of the board-specific boot chain. RG OS keeps the device's GPT identities and writes its boot image and payload to the Smart Pro S-specific partitions (`userdata` for the RetroArch payload). The image assembler validates partition bounds and reads the GPT by partition name rather than relying on the Smart Pro's A133 partition numbers.

The first boot creates the exFAT `SHARE` partition in free card space. ROMs and user data are stored under `/share`, for example `/share/roms/nes` and `/share/saves`.

## Diagnostics and validation

The Smart Pro S boot log collector remains enabled for this target. It records kernel command line, framebuffer and DRM nodes, loaded modules, process list, kernel log, first-boot SHARE output and launcher progress to the reserved diagnostic area. Use:

```sh
python3 tools/read_log.py /dev/sdX       # Linux
python3 tools/read_log.py \\.\PhysicalDrive2  # Windows, elevated terminal
```

A successful cross-build or image assembly is not proof of hardware compatibility. The firmware still needs to be boot-tested on a real Smart Pro S. In particular, verify:

1. the kernel reaches `/init` and creates `SHARE`;
2. `/dev/fb0` is present and its reported `xres`, `yres`, `line_length` and virtual size match the actual panel memory layout;
3. the controller appears as an evdev gamepad or the UART diagnostic counters receive valid frames;
4. all kernel modules and firmware required by the vendor kernel are available at boot;
5. sleep, reboot and power-off behavior work correctly.

Do not use the Smart Pro's `device.h` profile or its A133 Buildroot defconfig as a substitute for this target.

Neo Geo (Geolith): place cartridge images in `roms/neogeo/` (`.neo`) or Neo Geo CD images (`.cue` / `.chd`) in the same folder. Geolith requires BIOS archives in `bios/`: `aes.zip` for AES, `neogeo.zip` for MVS, and `neocd.zip` plus `neocdz.zip` for Neo Geo CD. The core supports Neo Geo AES/MVS/CD/CDZ.

PC Engine / TurboGrafx-16 (Beetle PCE Fast): place HuCard ROMs in `roms/pce/` (`.pce`). CD games can use `.cue`, `.ccd`, `.chd`, `.iso`, `.img`, or `.bin`; keep cue sheets and their referenced tracks together. CD-ROM2 games require the Super CD-ROM2 BIOS `syscard3.pce` in `/share/bios/`. The core supports PC Engine and TurboGrafx-16 CD-ROM2, but not SuperGrafx.
PICO-8 (FAKE-08): place `.p8` text carts and `.png` cartridge images (including `.p8.png`) in `roms/pico8/`. No BIOS is required; FAKE-08 is a compatibility reimplementation and is not fully compatible with the official PICO-8 runtime.
PlayStation (PCSX-ReARMed): place disc images in `roms/psx/` (`.cue`, `.chd`, `.pbp`, `.iso`, `.bin`, `.img`, `.mdf`, `.toc`, `.cbn`, `.ccd`, `.m3u`, or `.exe`). For multi-track games, use the `.cue` file and keep all referenced tracks beside it. Place a PlayStation BIOS such as `scph5501.bin` in `/share/bios/`; the core can fall back to an HLE BIOS if none is present, but compatibility may be reduced.
Neo Geo Pocket: place ROMs in `roms/ngp/`. Neo Geo Pocket Color: place ROMs in `roms/ngpc/`. Both use the Beetle NeoPop (`mednafen_ngp`) core, accept `.ngp`, `.ngc`, `.zip`, and `.7z` files, and do not require a BIOS.
