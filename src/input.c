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
#define BTN_DPAD_LEFT 0x222
#define BTN_DPAD_RIGHT 0x223
#endif

struct dev {
    int fd;                             /* -1 when the slot is free */
    int xmin, xmax;                     /* range of ABS_X (left stick) */
    int hl, hr;                         /* d-pad held left / right (keys or hat) */
    int sl, sr;                         /* stick held left / right */
};

static struct dev DEV[MAXDEV];
static int Q[QLEN], QH, QT;
static int LAST_DIR;                    /* -1, 0, 1: what the held direction was last update */
static unsigned REP_AT, LAST_SCAN;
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
        DEV[n].xmin = -32768;
        DEV[n].xmax = 32767;
        struct input_absinfo ai;
        if (ioctl(fd, EVIOCGABS(ABS_X), &ai) == 0 && ai.maximum > ai.minimum) {
            DEV[n].xmin = ai.minimum;
            DEV[n].xmax = ai.maximum;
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
        case BTN_TL: case BTN_TL2:
            if (ev->value == 1) push(IN_PREV);
            break;
        case BTN_TR: case BTN_TR2:
            if (ev->value == 1) push(IN_NEXT);
            break;
        /* Button mapping. Linux names buttons by position (SOUTH = bottom, EAST = right); which
         * one is labelled "A" depends on the device. If A/B feel swapped, swap them here. */
        case BTN_SOUTH: case BTN_START: case KEY_ENTER: case KEY_KPENTER: case BTN_TRIGGER:
            if (ev->value == 1) push(IN_ACCEPT);
            break;
        case BTN_EAST: case BTN_SELECT: case KEY_ESC: case KEY_BACKSPACE: case BTN_THUMB:
            if (ev->value == 1) push(IN_BACK);
            break;
        }
    } else if (ev->type == EV_ABS) {
        if (ev->code == ABS_HAT0X) {
            d->hl = ev->value < 0;
            d->hr = ev->value > 0;
        } else if (ev->code == ABS_X) {
            int mid = (d->xmin + d->xmax) / 2, span = (d->xmax - d->xmin) / 2;
            d->sl = ev->value < mid - span / 2;                   /* past half deflection */
            d->sr = ev->value > mid + span / 2;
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

    int l = 0, r = 0;
    for (int i = 0; i < MAXDEV; i++) {
        if (DEV[i].fd < 0) continue;
        l |= DEV[i].hl || DEV[i].sl;
        r |= DEV[i].hr || DEV[i].sr;
    }
    int dir = (r && !l) ? 1 : (l && !r) ? -1 : 0;
    if (dir != LAST_DIR) {
        LAST_DIR = dir;
        if (dir) { push(dir > 0 ? IN_NEXT : IN_PREV); REP_AT = ms + REPEAT_FIRST_MS; }
    } else if (dir && (int)(ms - REP_AT) >= 0) {
        push(dir > 0 ? IN_NEXT : IN_PREV);
        REP_AT = ms + REPEAT_NEXT_MS;
    }
}
