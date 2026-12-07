/* narc.h - constants shared by /init (narc-init) and the launcher (narc-launcher). */
#ifndef NARC_H
#define NARC_H

#define NARC_LAUNCHER   "/bin/narc-launcher"   /* started and restarted by /init */
#define NARC_QUITFX     "/tmp/narc-quitfx"     /* created by the launcher while it plays the quit effect: the RetroArch video
                                                * driver (narc_gfx.c, which hardcodes this path) stops drawing once it exists */
#define NARC_SHARE_BUSY "/tmp/share-busy"      /* exists while the first-boot SHARE job runs */

/* The launcher exits with one of these to ask /init for a reboot / power off. Any other
 * exit makes /init start the launcher again. */
#define NARC_EXIT_REBOOT   10
#define NARC_EXIT_POWEROFF 11

#endif
