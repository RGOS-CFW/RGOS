/* input: controller / key input through evdev (/dev/input/event*).
 * Every input device that shows up is opened (and re-scanned every couple of seconds, so
 * hot-plugged pads work). Raw events are boiled down to four navigation events. */
#ifndef INPUT_H
#define INPUT_H

enum { IN_NONE = 0, IN_PREV, IN_NEXT, IN_ACCEPT, IN_BACK };

/* Call once at start. Safe if there are no input devices yet. */
void input_init(void);

/* Read everything pending from all devices; `ms` is any monotonic millisecond clock.
 * Call once per frame. */
void input_update(unsigned ms);

/* Pop the next queued event (IN_NONE when the queue is empty). */
int input_next(void);

#endif
