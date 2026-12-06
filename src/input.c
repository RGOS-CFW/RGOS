/* input: evdev reader. Accepts d-pad (as hat axis, as BTN_DPAD_* or as arrow keys), the left
 * stick, the shoulder buttons and the usual face / start / enter buttons, so it works whatever
 * way the device's driver reports its pad. Holding left/right auto-repeats. */
#include "input.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define MAXDEV 32
#define QLEN 16
#define REPEAT_FIRST_MS 380
#define REPEAT_NEXT_MS 130
#define RESCAN_MS 2000

#ifndef BTN_DPAD_LEFT
#define BTN_DPAD_UP 0x220
#define BTN_DPAD_DOWN 0x221
#define BTN_DPAD_LEFT 0x222
#define BTN_DPAD_RIGHT 0x223
#endif

struct dev {
    int fd;                             /* -1 when the slot is free */
    int xmin, xmax;                     /* range of ABS_X (left stick) */
    int ymin, ymax;                     /* range of ABS_Y */
    int hl, hr, hu, hd;                 /* d-pad held left / right / up / down (keys or hat) */
    int sl, sr, su, sd;                 /* stick held left / right / up / down */
    int bsel, bstart, bmode;            /* Select, Start, Menu/Guide held */
};

static struct dev DEV[MAXDEV];
static int Q[QLEN], QH, QT;
static int LAST_DIR[2];                 /* per axis (0 = horizontal, 1 = vertical): -1, 0, 1 as of the last update */
static unsigned REP_AT[2], LAST_SCAN, CHORD_SINCE;
static int CHORD_ON;
static int SCANNED;

static void push(int ev)
{
    int n = (QT + 1) % QLEN;
    if (n == QH) return;                /* full: drop */
    Q[QT] = ev;
    QT = n;
}

int input_next(void)
{
    if (QH == QT) return IN_NONE;
    int ev = Q[QH];
    QH = (QH + 1) % QLEN;
    return ev;
}

void input_init(void)
{
    for (int i = 0; i < MAXDEV; i++) DEV[i].fd = -1;
}

static void scan(void)
{
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        int n;
        if (sscanf(e->d_name, "event%d", &n) != 1 || n < 0 || n >= MAXDEV) continue;
        if (DEV[n].fd >= 0) continue;
        char path[300];
        snprintf(path, sizeof path, "/dev/input/%s", e->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        unsigned long types = 0;
        ioctl(fd, EVIOCGBIT(0, sizeof types), &types);
        if (!(types & ((1ul << EV_KEY) | (1ul << EV_ABS)))) { close(fd); continue; }
        memset(&DEV[n], 0, sizeof DEV[n]);
        DEV[n].fd = fd;
        DEV[n].xmin = DEV[n].ymin = -32768;
        DEV[n].xmax = DEV[n].ymax = 32767;
        struct input_absinfo ai;
        if (ioctl(fd, EVIOCGABS(ABS_X), &ai) == 0 && ai.maximum > ai.minimum) {
            DEV[n].xmin = ai.minimum;
            DEV[n].xmax = ai.maximum;
        }
        if (ioctl(fd, EVIOCGABS(ABS_Y), &ai) == 0 && ai.maximum > ai.minimum) {
            DEV[n].ymin = ai.minimum;
            DEV[n].ymax = ai.maximum;
        }
    }
    closedir(d);
}

static void handle(struct dev *d, const struct input_event *ev)
{
    if (ev->type == EV_KEY) {
        int down = ev->value != 0;
        switch (ev->code) {
        case KEY_LEFT:  case BTN_DPAD_LEFT:  d->hl = down; break;
        case KEY_RIGHT: case BTN_DPAD_RIGHT: d->hr = down; break;
        case KEY_UP:    case BTN_DPAD_UP:    d->hu = down; break;
        case KEY_DOWN:  case BTN_DPAD_DOWN:  d->hd = down; break;
        case BTN_SELECT: d->bsel = down; break;
        case BTN_START:  d->bstart = down; if (ev->value == 1) push(IN_ACCEPT); break;
        case BTN_MODE:   d->bmode = down; break;
        case BTN_TL: case BTN_TL2:
            if (ev->value == 1) push(IN_PREV);
            break;
        case BTN_TR: case BTN_TR2:
            if (ev->value == 1) push(IN_NEXT);
            break;
        /* Button mapping. Linux names buttons by position (SOUTH = bottom, EAST = right); which
         * one is labelled "A" depends on the device. If A/B feel swapped, swap them here. */
        case BTN_SOUTH: case KEY_ENTER: case KEY_KPENTER: case BTN_TRIGGER:
            if (ev->value == 1) push(IN_ACCEPT);
            break;
        case BTN_EAST: case KEY_ESC: case KEY_BACKSPACE: case BTN_THUMB:
            if (ev->value == 1) push(IN_BACK);
            break;
        }
    } else if (ev->type == EV_ABS) {
        if (ev->code == ABS_HAT0X) {
            d->hl = ev->value < 0;
            d->hr = ev->value > 0;
        } else if (ev->code == ABS_HAT0Y) {
            d->hu = ev->value < 0;
            d->hd = ev->value > 0;
        } else if (ev->code == ABS_X) {
            int mid = (d->xmin + d->xmax) / 2, span = (d->xmax - d->xmin) / 2;
            d->sl = ev->value < mid - span / 2;                   /* past half deflection */
            d->sr = ev->value > mid + span / 2;
        } else if (ev->code == ABS_Y) {
            int mid = (d->ymin + d->ymax) / 2, span = (d->ymax - d->ymin) / 2;
            d->su = ev->value < mid - span / 2;
            d->sd = ev->value > mid + span / 2;
        }
    }
}

void input_update(unsigned ms)
{
    if (!SCANNED || ms - LAST_SCAN >= RESCAN_MS) { scan(); LAST_SCAN = ms; SCANNED = 1; }

    for (int i = 0; i < MAXDEV; i++) {
        struct dev *d = &DEV[i];
        if (d->fd < 0) continue;
        struct input_event ev[32];
        for (;;) {
            ssize_t n = read(d->fd, ev, sizeof ev);
            if (n < 0) {
                if (errno == EAGAIN || errno == EINTR) break;
                close(d->fd);                                     /* unplugged */
                d->fd = -1;
                break;
            }
            if (n == 0) break;
            for (size_t k = 0; k < (size_t)n / sizeof ev[0]; k++) handle(d, &ev[k]);
            if ((size_t)n < sizeof ev) break;
        }
    }

    int h[4] = {0, 0, 0, 0};                                      /* left, right, up, down held anywhere */
    int sel = 0, start = 0, mode = 0;
    for (int i = 0; i < MAXDEV; i++) {
        if (DEV[i].fd < 0) continue;
        h[0] |= DEV[i].hl || DEV[i].sl;
        h[1] |= DEV[i].hr || DEV[i].sr;
        h[2] |= DEV[i].hu || DEV[i].su;
        h[3] |= DEV[i].hd || DEV[i].sd;
        sel |= DEV[i].bsel;
        start |= DEV[i].bstart;
        mode |= DEV[i].bmode;
    }
    for (int axis = 0; axis < 2; axis++) {
        int lo = h[axis * 2], hi = h[axis * 2 + 1];
        int dir = (hi && !lo) ? 1 : (lo && !hi) ? -1 : 0;
        int ev_neg = axis ? IN_UP : IN_PREV, ev_pos = axis ? IN_DOWN : IN_NEXT;
        if (dir != LAST_DIR[axis]) {
            LAST_DIR[axis] = dir;
            if (dir) { push(dir > 0 ? ev_pos : ev_neg); REP_AT[axis] = ms + REPEAT_FIRST_MS; }
        } else if (dir && (int)(ms - REP_AT[axis]) >= 0) {
            push(dir > 0 ? ev_pos : ev_neg);
            REP_AT[axis] = ms + REPEAT_NEXT_MS;
        }
    }

    int chord = mode || (sel && start);
    if (chord && !CHORD_ON) CHORD_SINCE = ms;
    CHORD_ON = chord;
}

int input_exit_chord(unsigned ms)
{
    return CHORD_ON && ms - CHORD_SINCE >= 1000;
}
