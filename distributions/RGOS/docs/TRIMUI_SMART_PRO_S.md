# TrimUI Smart Pro S (TG5050) support

```
DEVICE=trimui-smart-pro-s ./build.sh        # or the "trimui-smart-pro-s" choice of the CI workflow
```

This takes the boot files from Knulli's `knulli-t527-trimui-smart-pro-s-scarab-20260511.img.gz`
(U-Boot, GPT, vendor 5.15 kernel + DTB) exactly like the Smart Pro build does, and puts RG OS's own
ramdisk on top. **It has not been run on a real Smart Pro S.** Knulli ships this device as an
*early release* (Scarab changelog: "initial alpha support"), and the Smart Pro S is a different SoC
(Allwinner A523/T527, not the A133), so the parts of the launcher that talk to hardware are
best guesses built from public sources. This page lists every guess, how it fails, and how to fix it.

## What changed in the code

| Area | Change |
|---|---|
| `build.sh`, CI | new device `trimui-smart-pro-s` → SoC token `t527`; kernel console `ttyAS0` (the A523 BSP names UARTs `ttyAS<n>`); the launcher is compiled with `-DRGOS_DEVICE_TSPS`, and the build fails if that define did not reach the compiler |
| `distributions/RGOS/src/common/device.h` | per-device hardware profile (pad ports, baud, power GPIOs, framebuffer mode) |
| `distributions/RGOS/src/launcher/launcher.c` | profile-driven pad ports/baud/GPIOs; baud fallback; display geometry probe; `rgos.*` kernel cmdline overrides; one extra diagnostics line |
| `distributions/RGOS/src/retroarch/rgos_gfx.c` | takes the panel geometry from the launcher (`RGOS_FB`); rotation 180/270 added |

The Smart Pro (A133) profile is the default and behaves exactly as before; the tests check that.

## How the S card boots (same chain as the Smart Pro, built from Knulli's own parts)

The card keeps Knulli's boot0/U-Boot area, GPT and U-Boot environment byte for byte, and Knulli's kernel + DTB
(`boot` partition, repacked with RG OS's ramdisk, as on the Smart Pro). Two things differ because the S table has
more partitions: RG OS's ramdisk is also written into Knulli's separate `ramdisk` partition, in the container format
found there (gzip/cpio raw, uImage with a rebuilt header), and the RetroArch payload lives at the start of `userdata`
instead of `boot-resource`, which is Knulli's own boot data on this board and is left untouched. The build log prints
Knulli's U-Boot boot entries and the ramdisk partition format it found.

## Black screen: reading the boot log without a UART

The S build stores a snapshot of what the kernel and `/init` can see (`/dev`, `/sys/class/graphics`, `/sys/class/drm`,
loaded modules, processes, the kernel log, the first-boot SHARE job's output, and the launcher's own progress markers)
as plain text at the start of the card's `boot-resource` partition, 12 s, 25 s and 90 s after boot. Boot the card, wait about 2 minutes, power off, put the card in a PC and run

```
python3 tools/read_log.py \\.\PhysicalDrive2     (Windows, as administrator; the number is the card in Disk Management)
sudo python3 tools/read_log.py /dev/sdX          (Linux)
```

Kernel modules: the build copies every `*.ko` from Knulli's boot.img ramdisk and `ramdisk` partition into the
RG OS ramdisk (`/lib/modules`, `knulli_tool.py kmods`), and `/init` loads them all at boot (`modules.load` order,
then retrying for dependencies). The result is in the log under "module loading (init)". The build log line
`kernel modules : none found` means Knulli keeps its modules in its root file system instead, which this does not read.

**Quick test whether `/init` is alive at all:** about 30 s after power-on the first-boot job creates the exFAT
`SHARE` partition in the free space behind `userdata`, whether or not the screen works. If the card then shows a
`SHARE` partition of the card's full size in Disk Management, the kernel and `/init` ran and the problem is only the
display (read the log, see `fb0` / "launcher progress" / "module loading"). If `SHARE` did not appear, the boot chain
stopped before `/init` (U-Boot, ramdisk partition, kernel), and the log will not exist either; then the build log's
`U-Boot env: boot related entries` lines are what is needed.

**Display driver as a module (the likely cause of a grey screen).** If the build log says `kernel modules : none found`
(or the ramdisk partition on the card is only a few MiB), the RG OS ramdisk has no display driver. Knulli keeps its
modules in the squashfs root file system on its big first partition, which this build does not carry. Fetch them once
from a Knulli S card or image and hand them to the build:

```
sudo tools/grab_kmods.sh knulli-t527-trimui-smart-pro-s-scarab-20260511.img ./kmods     # or /dev/sdX of a Knulli card
KMODS_DIR=./kmods DEVICE=trimui-smart-pro-s ./build.sh
```

In the GitHub workflow this happens by itself: choose `trimui-smart-pro-s` as the device (the default is the A133
Smart Pro) and leave `kmods` on `yes`. The \"Grab Knulli kernel modules\" step downloads Knulli's S image, runs
`grab_kmods.sh` with `DEBUG=1` on it and hands the result to the build; the modules are also uploaded as the
`knulli-kmods-trimui-smart-pro-s` artifact. The step is allowed to fail (the build then warns and goes on without
modules), so read its log if the ramdisk is still small.

`KMODS_DIR` accepts a directory tree (`*.ko`, `*.ko.gz`, `*.ko.xz`, `modules.dep`); the modules are flattened into the
ramdisk and loaded by `/init` in dependency order. They must come from the same kernel build as the kernel in
`boot.img` (they do when taken from the same Knulli release). The ramdisk becomes tens of MiB, so the S build lets
the `boot` and `ramdisk` partitions grow past Knulli's sizes (they are found by GPT name). `grab_kmods.sh` has not
been run against a real Knulli S image; if it finds nothing, run it with `DEBUG=1`.

The launcher waits up to two minutes for `/dev/fb0` before giving up. A black screen with the backlight on and no
`fb0` in the log means the display driver is not up in this kernel (typically a module that Knulli's own
root file system loads).

## Guesses, in order of how much they can hurt

| # | Guess | Source / confidence | If wrong you see | Fix (rebuild with `CMDLINE=` — see below) |
|---|---|---|---|---|
| 1 | Pad MCUs are `ttyAS5` / `ttyAS7` (BSP names of uart5/uart7) | linux-sunxi page + community input-daemon docs. **High** | Diagnostics shows no `ttyAS5/7` | — |
| 2 | **Left MCU = `ttyAS7`, right = `ttyAS5`** | Inferred from how tools list the ports (`ttyS3/4` ↔ `ttyAS5/7`). **Low–medium** | Face buttons move the cursor (X up, Y left, A right, B down); D-pad right/down act as A/B | `rgos.padl=ttyAS5 rgos.padr=ttyAS7` |
| 3 | +5 V side-board rail (feeds the pad MCUs) is **PK15 = sysfs GPIO 335** | Mainline bring-up notes say PK15; 335 = 10·32+15 is the usual Allwinner numbering. **Medium–low**, and GPIO sysfs may be absent in the 5.15 kernel | Both pad ports show `RX 0` | `rgos.pwr=<gpio>[,<gpio>:0|1|in...]`; `rgos.pwr=` (empty) if the kernel already powers it |
| 4 | Pad baud is 9600 | One bring-up source. **Medium-high**; the launcher also tries 19200 on its own after 200 bytes without a valid frame | Self-corrects; the diagnostics line shows the result | `rgos.baud=<rate>` pins it |
| 5 | Frame format is the Smart Pro's (`FF … FE`, 8 bytes, buttons in byte 2, same bit map) | Assumed, **unverified** | Ports show `RX n` with changing bytes, but nothing reacts (the diagnostics screen prints the last 8 bytes per port) | Code: `PAD_*` and the `*_MAP` tables in `launcher.c` |
| 7 | **Stick bytes**: each MCU frame carries its stick as `xH xL yH yL` (bytes 3-6), 16-bit big-endian, centre learned at boot | Layout assumed, **unverified** on both devices | Menu cursor drifts or ignores the stick; sticks stuck at an extreme in a game; diagnostics `STICK` line shows `C`/`H` values that look wrong | `rgos.stick=be16\|le16\|hi8\|lo8\|off`, `rgos.stickinv=lx,ly,rx,ry` (any subset) |
| 6 | Display: fbdev says 1280×720 (virtual 1440) but the panel scans the same memory as portrait 720×1280, 2880 B/row (Knulli issue #121) → draw as a portrait panel, rotate 90° in software like on the Smart Pro | One user report with a DRM state dump. **Medium** | Sheared/garbled picture; or upside-down | upside-down: `rgos.rot=270`; fbdev actually fine: `rgos.fb=native` |

Pinning flags (all optional, all space separated, appended to `CMDLINE`):
`rgos.padl=` `rgos.padr=` `rgos.baud=` `rgos.pwr=` `rgos.rot=0|90|180|270` `rgos.fb=portrait|native` `rgos.stick=` `rgos.stickinv=`
and `rgos.tz=<POSIX TZ string>`, the default zone for the clock in the top left (UTC if unset), e.g.
`rgos.tz=AST4ADT,M3.2.0,M11.1.0` (Halifax; DST rules included, no tzdata needed). The zone can also be
chosen on the device in **Settings → General → Timezone**; that choice is saved on SHARE and wins over
`rgos.tz`. The clock shows `--:--` until the system time has been set.
The SHARE partition is created by first-boot setup on the S as well (see below), so the zone sticks.
Overrides in effect are announced on the diagnostics line.

```
DEVICE=trimui-smart-pro-s \
CMDLINE="console=ttyAS0,115200 console=tty0 loglevel=4 panic=0 rdinit=/init rgos.padl=ttyAS5 rgos.padr=ttyAS7" \
./build.sh
```

## First boot checklist

1. Wait ~20 s. A black screen means the framebuffer never appeared — use the UART (below).
2. Open **Games**. The bottom of the screen shows, from top to bottom:
   `TSPS FB 720x1280 S2880 R90 PORTRAIT PAD L:ttyAS7 R:ttyAS5 PWR 1` · the open serial ports with
   their role letter (`L` left pad, `R` right pad, `C` console, `M` monitor only) · per-port byte counts
   and the last 8 bytes · the evdev devices.
3. Press buttons and watch the counts: `RX` growing on `ttyAS5`/`ttyAS7` means the power rail (guess 3)
   and baud (guess 4) are fine; frames that start with `FF` and end with `FE` mean the format (guess 5) is.
4. The debug UART header is 115200 8N1 (PB9 TX / PB10 RX per linux-sunxi). The launcher prints its serial-port
   status there (`[RG OS] ttyAS5/R rx=…`) about once a second and accepts keys typed on it as a fallback.

## Things that fail at build or first boot, and why

* **`build.sh` stops in the `fetch` step** (exit code 2): the S image's partition layout or boot-image header
  differs from the A133's. The S table is `boot-resource` (5 GiB), `env`, `boot`, `ramdisk`, `userdata`, so the tool
  picks the partitions named `boot` and `env` (not "the first two") and reads them in disk order; the stream is
  ~5.4 GiB long, so the fetch step takes a while (it is only read, never stored). The assembled image is compacted:
  the partitions are laid back to back with RG OS-sized partitions (names, types and order kept, new primary +
  backup GPT), so the S image is ~100 MB like the Smart Pro's instead of ~5.4 GB.
  It still refuses AOSP v1–v4 boot headers, and `projects/RGOS/tests/test_knulli_tool.py` checks both layouts on synthetic images.
  The printed partition table is what is needed to adapt it further.
* **`no 'boot-resource' partition`**: the RetroArch payload is parked in that partition; the S table may name it differently.
* **Games screen says `SHARE PARTITION NOT MOUNTED`**: first-boot setup (`share.c`) only touches a GPT it knows:
  Knulli's A133 layout (boot, env, env-redund, boot-resource, userdata) or the S layout the build writes
  (boot-resource, env, boot, ramdisk, userdata). On the S nothing is moved; `SHARE` takes the free space behind
  `userdata`. Any other table is skipped on purpose; the reason is in the boot log under "first-boot SHARE job".
* **Restart / Power off**: use `reboot()` / power-off through the PMIC. Mainline notes say a warm reset can hang the
  SPL on this board; the vendor kernel path is untested here.

## Tests (host only, no hardware)

```
projects/RGOS/tests/run.sh
```

* device profile logic for both devices: cmdline parsing and validation, port/role mapping, GPIO list parsing,
  display geometry (the S's "landscape fbdev, portrait memory" case, the fit check, overrides);
* baud fallback on a real pty (stays put under 200 bytes, swaps, locks after the first valid frame, never touches monitor ports);
* `rgos_gfx.c` against stub headers: every rotation (0/90/180/270), the S's portrait surface, bad `RGOS_FB` values,
  compared pixel-for-pixel with the launcher's own rotation mapping, and no writes outside the scanned page;
* the original input self-test.

They prove the logic, not the hardware assumptions in the table above.

## Sources

Knulli Scarab release/changelog and issue #121 (`knulli-cfw/knulli-linux`); linux-sunxi.org *TrimUI Smart Pro S*;
`MidG971/trimui_smart_pro_s` (mainline bring-up notes); community `trimui_inputd` replacements (port names).

## Analog sticks (both devices)

The left MCU's stick is the left stick, the right MCU's the right stick (joydev axes 0/1 and 2/3 of the
"RGOS Pad" uinput device; `retroarch.cfg` binds them). In RetroArch the left stick also acts as the D-pad
(`input_player1_analog_dpad_mode = 1`) because the NES and Atari cores have no analog input; the right stick
stays analog. In the launcher menus either stick moves the cursor like the D-pad.

The frame format is not documented, so the stick values are calibrated at run time: **leave both sticks
untouched for the first seconds after power-on** (the first 8 frames are averaged as the centre), the range
grows with the largest deflection seen, and there is a 12.5 % dead zone. The diagnostics line
`STICK BE16  L x,y (C cx,cy H hx,hy)  R ...` shows the scaled position (-32767..32767), the centre and the half
range of each axis. If the centre looks wrong (e.g. `C 0,0` or a huge `H`), try another layout with `rgos.stick=`;
the two X axes are flipped by default (the MCU reports left/right mirrored; up/down is correct). If an axis is
now the wrong way round, set `rgos.stickinv=` to the axes that should be flipped (for example `lx,rx,ly,ry`, or `none` for no
flips); the diagnostics `STICK` line shows the active flips as `INV XY XY`.
Signed stick values are not handled by the default layouts.
