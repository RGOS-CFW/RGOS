/* device.h - per-device hardware profile for the launcher. build.sh picks one with
 *   -DRGOS_DEVICE_TSP    TrimUI Smart Pro   (Allwinner A133, TG5040)   - the default
 *   -DRGOS_DEVICE_TSPS   TrimUI Smart Pro S (Allwinner T527/A523, TG5050)
 *
 * DEV_STICK_INV is a bitmask of the stick axes that are mirrored by default (bit 0 left X, 1 left Y, 2 right X,
 * 3 right Y). The MCU reports the sticks mirrored left/right (up/down is correct), so only the two X axes are
 * flipped. rgos.stickinv= replaces it (rgos.stickinv=none turns every flip off).
 *
 * Everything here can be overridden at boot from the kernel command line (see launcher.c,
 * config_load): rgos.padl= rgos.padr= rgos.baud= rgos.pwr= rgos.tz= rgos.rot= rgos.fb=
 *
 * Provenance of the Smart Pro S values (nothing here has been run on the device yet):
 *  - pad MCUs on uart5/uart7, 9600 baud: linux-sunxi.org + the Smart Pro S mainline bring-up notes.
 *    The Allwinner BSP kernel names them ttyAS5 / ttyAS7 (the A133 BSP used ttyS3 / ttyS4).
 *    Which of the two is the left MCU is NOT confirmed. The guess follows the order in which
 *    community tools list the ports ("ttyS3/4 or ttyAS5/7": ttyS4 is left, so ttyAS7 is left).
 *  - frame format and button bits are assumed to be the same as the Smart Pro's.
 *  - the gamepad MCUs, the stick LEDs and the fan hang off one +5 V load switch on PK15
 *    (mainline bring-up notes). PK15 = bank K (index 10) * 32 + 15 = sysfs GPIO 335.
 *  - fbdev reports 1280x720 (virtual 1280x1440) but the display engine scans the same memory as a
 *    portrait 720x1280 surface with a 2880 byte pitch (Knulli issue #121), so the launcher draws
 *    into it as a portrait panel, exactly like the Smart Pro.
 */
#ifndef RGOS_DEVICE_H
#define RGOS_DEVICE_H

#include <termios.h>

#if defined(RGOS_DEVICE_RG35XXH)

#define DEV_NAME          "RG35XXH"
#define DEV_PADL          "rgosnopadl"  /* H700 controls arrive through Linux evdev, not UART MCUs */
#define DEV_PADR          "rgosnopadr"
#define DEV_PAD_BAUD      B19200
#define DEV_PAD_BAUD_ALT  0
#define DEV_PWR_GPIOS     { }
#define DEV_FB_PORTRAIT   0
#define DEV_FB_ROT        0
#define DEV_STICK_INV     0x5               /* unused for evdev axes; keeps UART override defaults consistent */
#define DEV_PAYLOAD_PART  "boot-resource"

#elif defined(RGOS_DEVICE_TSPS)

#define DEV_NAME          "TSPS"
#define DEV_PADL          "ttyAS7"
#define DEV_PADR          "ttyAS5"
#define DEV_PAD_BAUD      B9600
#define DEV_PAD_BAUD_ALT  B19200            /* tried when no valid frame shows up (see baud_probe) */
#define DEV_PWR_GPIOS     { {335, 1} }      /* PK15: side-board +5 V enable */
#define DEV_FB_PORTRAIT   1                 /* fbdev says landscape, memory/scanout is portrait */
#define DEV_FB_ROT        90
#define DEV_STICK_INV     0x5               /* LX and RX: reported mirrored left/right */
#define DEV_PAYLOAD_PART  "userdata"        /* boot-resource is Knulli's own boot data on this board: leave it alone */

#else  /* RGOS_DEVICE_TSP */

#define DEV_NAME          "TSP"
#define DEV_PADL          "ttyS4"
#define DEV_PADR          "ttyS3"
#define DEV_PAD_BAUD      B19200
#define DEV_PAD_BAUD_ALT  0                 /* 0 = no fallback */
#define DEV_PWR_GPIOS     { {110, 1}, {114, 1}, {243, -1}, {107, 1} }   /* val < 0: input */
#define DEV_FB_PORTRAIT   0                 /* fbdev already reports the portrait panel */
#define DEV_FB_ROT        90
#define DEV_STICK_INV     0x5               /* LX and RX: reported mirrored left/right */
#define DEV_PAYLOAD_PART  "boot-resource"

#endif

#endif
