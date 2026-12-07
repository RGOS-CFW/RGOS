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

Six buttons in two rows: **Games**, **Favorites**, **History**, **Settings**,
**Restart** and **Power off**.

- **Games**: pick a system, then a game. Systems without games are hidden. Cover art
  appears beside the list, see [COVER_ART.md](../artwork/COVER_ART.md).
- **Favorites**: games you starred with X. Kept sorted by system, then name.
- **History**: the last 30 distinct games you played, newest first.

Favorites and history are plain text files, `SHARE/config/favorites.txt` and
`history.txt`, with one `<rom folder>/<file name>` per line. You can edit them on a PC.

## Settings

- **General**: brightness, 12-hour clock, timezone.
- **Controller**: flip the X or Y axis of both sticks, and recalibrate the sticks.
- **Customizability**: **Color scheme** — Midnight (default), Daylight, Forest, Sunset, Violet or Mono. A or R = next, L = previous; it applies immediately.
  - **Home layout**: choose how many buttons sit in a row (2, 3 or 4; L/R or A), show or hide each home button (A) and reorder them (L = up, R = down). **Settings** can't be hidden, so you can always get back here. **Reset layout** restores the default.

Settings are saved on the SHARE partition, so they survive restarts.

## Troubleshooting

- **"SHARE partition not mounted"**: first-boot setup has not finished or the card is
  not the one RG OS was flashed to. See the device page for first-boot details.
- **A game does not appear**: check the folder name and extension against
  [SYSTEMS_AND_ROMS.md](../games/SYSTEMS_AND_ROMS.md).
- **A game starts and returns immediately**: read `SHARE/logs/retroarch.log`; a missing
  BIOS or wrong ROM-set version is the usual cause.
