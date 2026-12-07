# TrimUI Smart Pro (A133, TG5040) support

The Smart Pro is RG OS's default device. It uses the same build as the Smart Pro S
(see [TRIMUI_SMART_PRO_S.md](TRIMUI_SMART_PRO_S.md)), with the `tsp` launcher profile.

```
./build.sh                              # DEVICE defaults to trimui-smart-pro
DEVICE=trimui-smart-pro ./build.sh      # same thing, explicit
```

In CI, pick `trimui-smart-pro` in the **Build RGOS image** workflow (it is the default choice).
The result is `out/RG OS-trimui-smart-pro.img.gz`.

## What the image is

RG OS does not ship its own kernel. The build takes the boot files from Knulli's official
Smart Pro image (`knulli-a133-trimui-smart-pro-scarab-<tag>.img.gz`) and puts RG OS on top:

| Part | Where it comes from |
|---|---|
| boot0 + boot_package (U-Boot, device tree), GPT | Knulli image, copied unchanged |
| `boot.img`: vendor BSP kernel + DTB | Knulli image; RG OS replaces the ramdisk and the kernel command line |
| U-Boot environment | Knulli image (`BOOT_FS=raw`, default) or patched to `fatload` (`BOOT_FS=fat`) |
| `/init`, launcher | built by Buildroot (static aarch64), packed as the `boot.img` ramdisk |
| RetroArch + NES (fceumm) and Atari 2600 (stella2014) and Atari 5200 (a5200) and Atari 7800 (prosystem) and Game Boy / Game Boy Color (gambatte) and Game Boy Advance (mgba) and Capcom CPS1/CPS2/CPS3 (fbalpha2012_cps1/2/3) and FinalBurn Neo (fbneo) cores | built by Buildroot, stored raw at the start of the old `boot-resource` partition |

Knulli's own ramdisk and root file system are never used or written. The Knulli release
(`KNULLI_TAG`) and codename (`KNULLI_CODENAME`) can be changed with environment variables or
the workflow inputs.

## Flash it

```
gzip -dc out/RG OS-trimui-smart-pro.img.gz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
```

Replace `/dev/sdX` with the SD card (check with `lsblk`; `dd` overwrites whatever you point it
at). Put the card in the Smart Pro and power on.

## First boot

1. A RG OS splash shows for about 5 seconds, then the home screen: **Games**, **Settings**,
   **Restart**, **Power off**. A clock is shown in the top left.
2. On the first boot only, `/init` creates an empty exFAT partition named **SHARE** in the space
   behind the shrunk Knulli partitions (`boot-resource` and `userdata` are cut to 64 MiB each).
   This only happens on an SD card whose partition table is exactly Knulli's A133 layout (`boot`,
   `env`, `env-redund`, `boot-resource`, `userdata`); anything else is left alone. If a valid
   exFAT volume of the right size already exists (card re-flashed), it is kept, so your files
   survive re-flashing.
3. Put ROMs on the SHARE partition (mount the card on a PC): `roms/nes/` for NES
   (`.nes .fds .unf .unif .zip`) and `roms/atari2600/` for the Atari 2600 (`.a26 .bin .zip`) and `roms/atari5200/` for the Atari 5200
   (`.a52 .bin .car .zip`; the 5200 needs its BIOS file `5200.rom` in the SHARE partition's `bios/` folder)
   and `roms/atari7800/` for the Atari 7800 (`.a78 .bin .zip`; an optional `7800 BIOS (U).rom` in `bios/` is used if present)
   and `roms/gb/` for the Game Boy (`.gb .dmg .zip`) and `roms/gbc/` for the Game Boy Color (`.gbc .zip`; both run on the gambatte core and need no
   BIOS, though `gb_bios.bin` / `gbc_bios.bin` in `bios/` are used if present)
   and `roms/gba/` for the Game Boy Advance (`.gba .agb .zip`; mGBA runs without a BIOS, but a real `gba_bios.bin` in `bios/` improves compatibility
   for the few games that depend on it) and `roms/gamegear/` for Sega Game Gear (`.gg .bin .zip`), `roms/mastersystem/` for Sega Master System (`.sms .bin .zip`) and `roms/genesis/` for Sega Genesis / Mega Drive (`.md .mdx .gen .smd .bin .zip`; all three run on the same Genesis Plus GX core). Saves, states, BIOS and screenshots live in `saves/`,
   `states/`, `bios/` and `screenshots/` on the same partition.
4. **Games → NES →** pick a game. The first game start unpacks RetroArch into RAM, so it takes a
   moment.

If the Games screen says `SHARE PARTITION NOT MOUNTED`, the first-boot job may still be running
(give it a minute and open Games again) or was skipped because the card's partition table is not
Knulli's A133 layout.

## Controls

| Action | Launcher | In a game |
|---|---|---|
| Move | D-pad left/right (home), up/down (lists) | game controls |
| Select | **A** or **START** | |
| Settings | **Settings → General → Timezone** (up/down, left/right = 10 at a time, **A** sets) | |
| Back | **B** | |
| Page through ROM list | D-pad left/right (10 at a time) | |
| In-game menu (Resume / Restart game / Quit game) | | short press and release of **MENU** |
| Quit to launcher | | **SELECT + START** |
| Force quit | | **MENU + START** |

The debug UART also works as a keyboard: `a`/`d` or arrows = left/right, Enter or Space = A,
`b`, `q` or Backspace = B.

## Hardware profile (`distributions/RGOS/src/common/device.h`)

| Item | Value |
|---|---|
| Left pad MCU | `ttyS4` |
| Right pad MCU | `ttyS3` |
| Pad baud | 19200, 8N1 (no fallback) |
| Pad power GPIOs | 110, 114, 107 driven high; 243 set as input |
| Display | fbdev already reports the portrait panel; drawn rotated 90° in software |
| Debug UART | `ttyS0`, 115200 8N1 |

Each pad MCU streams 8-byte frames `FF ?? BTN xH xL yH yL FE`.

* Left MCU: bit 2 UP, bit 3 LEFT, bit 4 RIGHT, bit 5 DOWN, bit 0 L1, bit 1 L2, bit 7 MENU.
* Right MCU: bit 4 A, bit 5 B, bit 2 X, bit 3 Y, bit 6 SELECT, bit 7 START, bit 0 R1, bit 1 R2.

While a game runs, the pad state is mirrored into a uinput gamepad so RetroArch sees an
ordinary controller (RetroArch config: `distributions/RGOS/src/retroarch/retroarch.cfg`).

## Kernel command line overrides

Every hardware value above can be changed without touching the code, by appending to `CMDLINE`
when you build (space separated, all optional):

| Flag | Effect |
|---|---|
| `rgos.padl=` / `rgos.padr=` | serial device (node name only, e.g. `ttyS4`) of the left / right pad |
| `rgos.baud=` | pin the pad baud rate (also disables any fallback) |
| `rgos.pwr=` | GPIOs to set before the pads open, e.g. `110,114,243:in,107`; an empty value touches no GPIO |
| `rgos.rot=0\|90\|180\|270` | display rotation |
| `rgos.fb=portrait\|native` | how to treat the framebuffer geometry |
| `rgos.tz=` | default POSIX time zone for the clock, e.g. `AST4ADT,M3.2.0,M11.1.0` (default UTC); a zone chosen in Settings overrides it |

```
CMDLINE="console=ttyS0,115200 console=tty0 loglevel=4 panic=0 rdinit=/init rgos.tz=AST4ADT,M3.2.0,M11.1.0" ./build.sh
```

Overrides in effect are announced on the diagnostics line on the Games screens
(`CMDLINE OVERRIDES ACTIVE`).

## Clock and timezone

The top-left clock shows 24 h local time from the system clock. If the system time has never
been set (anything before 2026-01-01), it shows `--:--` instead of a wrong time.

Set the timezone on the handheld: **Settings → General → Timezone**, pick a zone and press **A**.
The list covers common zones from Hawaii to New Zealand (with daylight saving where it applies);
the clock changes immediately. The choice is stored on the SHARE partition in
`config/rgos.cfg` (`tz=<POSIX TZ string>`), so it survives reboots and re-flashing. If SHARE is not
mounted the zone still applies, but only until the next reboot, and the screen says so.

Zone precedence: the saved choice, else `rgos.tz=` on the kernel command line, else UTC. A custom
zone not in the list can be set by editing `config/rgos.cfg` or via `rgos.tz`; the General page
then shows `TIMEZONE: CUSTOM`.

## Favorites and history

The home menu has two extra buttons next to Games: **Favorites** (star) and **History** (clock).

- On a game list (Games, then a system), the right pad's **X** adds the highlighted game to your
  favorites, or removes it again. Favorites are marked with `*` in the list.
- **Favorites** lists them (sorted by system, then name). **A** starts a game, **X** removes it.
- **History** lists the last 30 distinct games you started, newest first. **A** starts a game,
  **X** adds it to / removes it from favorites.
- Both lists live on the SHARE partition as `config/favorites.txt` and `config/history.txt`, one
  `<rom folder>/<file name>` per line. Games whose file is gone are dropped when a list is opened.
- On the debug UART console, `f` or `x` does what X does.

## Battery indicator

The top right of every screen except the splash shows a battery icon with the charge percentage.
It reads the first `Battery` supply in `/sys/class/power_supply/` (`capacity`, `status`) every
5 seconds and is simply not drawn when the board has none. The icon turns red at 15 % or less, and
green with a bolt while charging or full.

## Diagnostics

The on-screen diagnostics block is disabled by default (build the launcher with `-DRGOS_DIAG` to
show it). When enabled, the screens print it at the bottom: device profile and framebuffer
geometry, the open serial ports with their role (`L` left pad, `R` right pad, `C` console, `M`
monitor only), per-port byte counts with the last 8 bytes, and the evdev input devices. The
launcher also logs its serial status about once a second on the debug UART.

## Troubleshooting

* **Black screen**: the framebuffer never appeared; use the debug UART header (115200 8N1).
* **Buttons do nothing, `RX 0` on both pad ports**: the pad MCUs are not powered; check
  `rgos.pwr`.
* **Buttons do nothing, `RX` grows**: wrong baud or frame format; look at the last 8 bytes on the
  diagnostics line (valid frames start with `FF` and end with `FE`).
* **Left and right pad swapped** (face buttons move the cursor): `rgos.padl=ttyS3 rgos.padr=ttyS4`.
* **Picture sheared or upside down**: try `rgos.rot=270`, or `rgos.fb=native`.
* **`build.sh` stops in the `fetch` step**: the Knulli release or codename does not match an
  existing asset; check `KNULLI_TAG` / `KNULLI_CODENAME` against Knulli's releases page.
* **Games screen says `NO PAYLOAD ON SD CARD` / `PAYLOAD PARTITION NOT FOUND`**: the card was not
  written with this image's partition table (the payload is read from the `boot-resource`
  partition by name).

## Tests (host only, no hardware)

```
projects/RGOS/tests/run.sh
```

Runs the device-profile tests for both devices (command-line parsing, port mapping, GPIO list
parsing, display geometry, baud fallback, clock), the input self-test, the RetroArch video
driver tests. `projects/RGOS/tests/test_knulli_tool.py` (the Knulli image fetch/assemble tool) is run
separately with `python3 projects/RGOS/tests/test_knulli_tool.py`. They check the logic, not the hardware
values in the table above.

## Analog sticks

Both sticks are supported (left MCU = left stick, right MCU = right stick). They move the menu cursor, and in
games the left stick doubles as the D-pad while the right stick is a plain analog axis. Leave the sticks
untouched for the first seconds after power-on: the resting position is measured then. The byte layout of the
stick values in the MCU frame is assumed (`xH xL yH yL`, 16-bit big-endian) and unverified; the diagnostics
screen shows a `STICK` line, and `rgos.stick=be16|le16|hi8|lo8|off` / `rgos.stickinv=lx,ly,rx,ry` on the kernel
command line change the layout or flip axes (see `TRIMUI_SMART_PRO_S.md`).

## Logs

Once the SHARE partition is mounted (the first time you open Games), the launcher writes two plain-text
logs to `logs/` on SHARE, readable on a PC:

- `rgos.log`: launcher events. Every game start (system, ROM, core), why a start failed (payload
  missing or bad, core or `/bin/retroarch` missing, fork error, no `/dev/uinput`), and how each game
  ended: exit code (126 = exec failed, 127 = library or symbol missing), the signal if it crashed, or
  "killed by the launcher", plus how long it ran.
- `retroarch.log`: everything RetroArch and the core print (RetroArch runs with `--verbose`), with one
  `===== retroarch start ... =====` section per start and a matching end line.

Each log is rotated to `*.old` at 1 MiB. Before SHARE is mounted, the same events go to RAM only
(`/tmp/launcher.log`, `/tmp/retroarch.log`). The Smart Pro S bring-up log (`tools/read_log.py`) includes
`/tmp/launcher.log`. After a failed start or crash the launcher calls `sync()`, so the logs reach the card.

Neo Geo (Geolith): place cartridge images in `roms/neogeo/` (`.neo`) or Neo Geo CD images (`.cue` / `.chd`) in the same folder. Geolith requires BIOS archives in `bios/`: `aes.zip` for AES, `neogeo.zip` for MVS, and `neocd.zip` plus `neocdz.zip` for Neo Geo CD. The core supports Neo Geo AES/MVS/CD/CDZ.

PC Engine / TurboGrafx-16 (Beetle PCE Fast): place HuCard ROMs in `roms/pce/` (`.pce`). CD games can use `.cue`, `.ccd`, `.chd`, `.iso`, `.img`, or `.bin`; keep cue sheets and their referenced tracks together. CD-ROM2 games require the Super CD-ROM2 BIOS `syscard3.pce` in `/share/bios/`. The core supports PC Engine and TurboGrafx-16 CD-ROM2, but not SuperGrafx.
PICO-8 (FAKE-08): place `.p8` text carts and `.png` cartridge images (including `.p8.png`) in `roms/pico8/`. No BIOS is required; FAKE-08 is a compatibility reimplementation and is not fully compatible with the official PICO-8 runtime.
PlayStation (PCSX-ReARMed): place disc images in `roms/psx/` (`.cue`, `.chd`, `.pbp`, `.iso`, `.bin`, `.img`, `.mdf`, `.toc`, `.cbn`, `.ccd`, `.m3u`, or `.exe`). For multi-track games, use the `.cue` file and keep all referenced tracks beside it. Place a PlayStation BIOS such as `scph5501.bin` in `/share/bios/`; the core can fall back to an HLE BIOS if none is present, but compatibility may be reduced.
Neo Geo Pocket: place ROMs in `roms/ngp/`. Neo Geo Pocket Color: place ROMs in `roms/ngpc/`. Both use the Beetle NeoPop (`mednafen_ngp`) core, accept `.ngp`, `.ngc`, `.zip`, and `.7z` files, and do not require a BIOS.
