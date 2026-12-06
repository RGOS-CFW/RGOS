/* serialpad: the TrimUI Smart Pro's buttons, d-pad and analog sticks are not evdev devices. The two
 * controller halves are MCUs on UARTs that stream 8-byte frames. This reads them and publishes one
 * uinput gamepad ("TRIMUI Player1"), which the frontend (input.c) and RetroArch then see like any
 * other pad. */
#ifndef SERIALPAD_H
#define SERIALPAD_H

/* Fork a background process that powers the pad MCUs, reads both serial ports and feeds uinput.
 * Returns at once; the child retries forever, so ports / uinput showing up late is fine. */
void serialpad_start(void);

#endif
