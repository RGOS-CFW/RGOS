# Using the launcher

## Controls

| Button | Action |
|---|---|
| D-pad | Move; in game lists, left/right jumps 10 entries |
| A or Start | Select / play |
| B | Back |
| X | Add or remove a favorite (in game lists) |
| L / R | Adjust a value (in Settings) |
| Select + Start | Quit the running game back to the launcher |
| Menu + Start | Force-quit the running game (TrimUI) |

RetroArch's in-game menu also has a **Quit game** entry.

## Home screen

Seven buttons, three per row by default: **Games**, **Favorites**, **History**, **Cores**,
**Settings**, **Restart** and **Power off**.

- **Games**: pick a system, then a game. Systems without games are hidden. Cover art
  appears beside the list, see [COVER_ART.md](../artwork/COVER_ART.md).
- **Favorites**: games you starred with X. Kept sorted by system, then name.
- **History**: the last 30 distinct games you played, newest first.

- **Cores**: the Core Installer, see below.

Favorites and history are plain text files, `SHARE/config/favorites.txt` and
`history.txt`, with one `<rom folder>/<file name>` per line. You can edit them on a PC.

## Settings

- **General**: timezone, 12-hour clock, brightness.
- **Controller**: flip the X or Y axis of both sticks, and recalibrate the sticks.
- **Customizability**: **Color scheme** — Midnight (default), Daylight, Forest, Sunset, Violet or Mono. A or R = next, L = previous; it applies immediately.
  - **Home layout**: choose how many buttons sit in a row (2, 3 or 4; L/R or A), show or hide each home button (A) and reorder them (L = up, R = down). **Settings** can't be hidden, so you can always get back here. **Reset layout** restores the default.

- **Connectivity**: **Wi-Fi** switch, **Network** (scan with X, connect with A; secured networks ask
  for the password, 8 to 63 characters) and **Forget network**. The network is saved in
  `SHARE/config/wifi.conf`. The Wi-Fi driver is bundled for the Smart Pro; if it cannot start, the
  status line says why and `SHARE/logs/wifi.log` has details.

Settings are saved on the SHARE partition, so they survive restarts.

## Core Installer

**Cores** lists a core for every supported system with its state: *Installed*, *Ready* (a valid
package is in `SHARE/cores/install/`), *Download* (not installed, online), *Not installed* or *Bad file*
(not an aarch64 libretro core). **A** installs or downloads, **X** removes, and the first row
**Install all (download missing)** fetches everything missing.

- The cores shipped in the image (libretro buildbot packages) are installed once, the first time the
  launcher runs with SHARE mounted. A core you remove stays removed.
- Downloads use `https://buildbot.libretro.com/nightly/linux/aarch64/latest/`; put another base URL
  on the first line of `SHARE/config/cores.url` to use a mirror.
- Offline: copy an aarch64 `<core>_libretro.so` into `SHARE/cores/install/` and install it here.
- Downloads need a correct clock (*Certificate error: is the clock right?*).

## Troubleshooting

- **"SHARE partition not mounted"**: first-boot setup has not finished or the card is
  not the one RG OS was flashed to. See the device page for first-boot details.
- **A game does not appear**: check the folder name and extension against
  [SYSTEMS_AND_ROMS.md](../games/SYSTEMS_AND_ROMS.md).
- **"Core not installed: use Core Installer"**: install the system's core from **Cores**.
- **A game starts and returns immediately**: read `SHARE/logs/retroarch.log`; a missing
  BIOS or wrong ROM-set version is the usual cause.
