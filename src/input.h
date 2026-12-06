/* input: controller / key input through evdev (/dev/input/event*).
 * Every input device that shows up is opened (and re-scanned every couple of seconds, so
 * hot-plugged pads work). Raw events are boiled down to a few navigation events (left/right = PREV/NEXT, up/down). */
#ifndef INPUT_H
#define INPUT_H

enum { IN_NONE = 0, IN_PREV, IN_NEXT, IN_ACCEPT, IN_BACK, IN_UP, IN_DOWN };

/* Call once at start. Safe if there are no input devices yet. */
void input_init(void);

/* Read everything pending from all devices; `ms` is any monotonic millisecond clock.
 * Call once per frame. */
void input_update(unsigned ms);

/* Pop the next queued event (IN_NONE when the queue is empty). */
int input_next(void);

/* True once the "leave the game" chord has been held for a second: Select + Start, or the
 * Menu/Guide button on its own. Used while a game is running to bring the frontend back. */
int input_exit_chord(unsigned ms);

#endif
