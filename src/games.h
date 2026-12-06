/* games: finds the ROMs on the SHARE partition and knows how to start them in RetroArch.
 *
 *   <share>/roms/<system dir>/<rom files>      e.g.  /share/roms/nes/Super Mario Bros.nes
 *
 * Each system is one row of SYSTEMS in games.c (name shown in the menu, ROM folder, libretro
 * core, file extensions). Adding a system there is all it takes. */
#ifndef GAMES_H
#define GAMES_H

#define RETROARCH_BIN "/usr/bin/retroarch"
#define RETROARCH_CFG "/etc/retroarch.cfg"
#define CORE_DIR "/usr/lib/libretro"

/* Mount the SHARE partition (if not already) and rescan every system's ROM folder.
 * Cheap enough to call each time the Games menu opens. */
void games_refresh(void);

/* NULL when the share is mounted, otherwise a short reason ("SHARE NOT FOUND", ...). */
const char *games_problem(void);

int games_system_count(void);
const char *games_system_name(int s);
int games_count(int s);                    /* ROMs found for system s */
const char *games_title(int s, int i);     /* display title: no extension, no (USA) / [!] tags */

/* The command line that starts ROM i of system s: argv for execv(), NULL-terminated.
 * Valid until the next games_* call. */
char *const *games_argv(int s, int i);

/* Where RetroArch's output goes (on the share when it is mounted, so it can be read from a PC). */
const char *games_log_path(void);

/* Write input device info (rgos-input.txt) to the share, for debugging / controller profiles. */
void games_write_diagnostics(void);

#endif
