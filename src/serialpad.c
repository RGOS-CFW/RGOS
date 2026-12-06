/* serialpad: TrimUI Smart Pro controller over serial -> uinput.
 *
 *   left half  : /dev/ttyS4 (or ttyAS7)   shoulder L1/L2, d-pad, Menu, left stick
 *   right half : /dev/ttyS3 (or ttyAS5)   shoulder R1/R2, A B X Y, Select, Start, right stick
 *   19200 8N1, frames of 8 bytes:  FF ?? BTN XH XL YH YL FE   (stick values big-endian int16, about +-900)
 *   The MCUs are powered through GPIO 110, 114 and 107 (output, high); 243 is an input.
 *
 * Both ports are served one after the other from a single poll() loop, and the byte stream is
 * re-synchronised on every frame (a byte lost or glued on must not shift all later frames). */
#include "serialpad.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <termios.h>
#include <unistd.h>

#define FRAME_LEN 8
#define MAGIC_START 0xFF
#define MAGIC_END 0xFE
#define CAL_FRAMES 50                   /* frames averaged at start-up to find the stick centre */
#define RAW_MAX 900
#define AXIS_MAX 32760
#define DEADZONE (AXIS_MAX / 10)
#define PAD_NAME "TRIMUI Player1"

#ifndef BTN_SOUTH
#define BTN_SOUTH 0x130
#define BTN_EAST 0x131
#define BTN_NORTH 0x133
#define BTN_WEST 0x134
#endif

struct port {
    const char *paths[3];               /* candidate device nodes */
    int right;                          /* 0 = left half, 1 = right half */
    int fd;
    unsigned char buf[64];
    int n;
    unsigned char old;                  /* last button byte */
    int cal_n;
    long sum_x, sum_y;
    int off_x, off_y;
    int last_x, last_y;                 /* last stick values sent */
    unsigned reopen_at;                 /* seconds counter: next time to try opening */
};

static struct port PORT[2] = {
    {{"/dev/ttyS4", "/dev/ttyAS7", 0}, 0, -1},
    {{"/dev/ttyS3", "/dev/ttyAS5", 0}, 1, -1},
};

static int UFD = -1;                    /* uinput */
static struct input_event OUT[32];
static int NOUT;

static void put_file(const char *path, const char *s)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) return;
    ssize_t r = write(fd, s, strlen(s));
    (void)r;
    close(fd);
}

static void power_pad(void)
{
    static const struct { int n; const char *dir; } pins[] = {
        {110, "out"}, {114, "out"}, {107, "out"}, {243, "in"},
    };
    char p[96], num[8];
    for (unsigned i = 0; i < sizeof pins / sizeof pins[0]; i++) {
        snprintf(num, sizeof num, "%d", pins[i].n);
        put_file("/sys/class/gpio/export", num);                  /* EBUSY when already exported: fine */
        snprintf(p, sizeof p, "/sys/class/gpio/gpio%d/direction", pins[i].n);
        put_file(p, pins[i].dir);
        if (pins[i].dir[0] == 'o') {
            snprintf(p, sizeof p, "/sys/class/gpio/gpio%d/value", pins[i].n);
            put_file(p, "1");
        }
    }
    usleep(100 * 1000);                                           /* let the MCUs come up */
}

static int open_serial(struct port *pt)
{
    for (int i = 0; pt->paths[i]; i++) {
        int fd = open(pt->paths[i], O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd < 0) continue;
        struct termios t;
        if (tcgetattr(fd, &t) < 0) { close(fd); continue; }
        cfmakeraw(&t);
        cfsetispeed(&t, B19200);
        cfsetospeed(&t, B19200);
        t.c_cflag = (t.c_cflag & ~(CSIZE | PARENB | CSTOPB | CRTSCTS)) | CS8 | CLOCAL | CREAD;
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        tcflush(fd, TCIOFLUSH);
        if (tcsetattr(fd, TCSANOW, &t) < 0) { close(fd); continue; }
        pt->fd = fd;
        pt->n = 0;
        pt->cal_n = 0;
        pt->sum_x = pt->sum_y = 0;
        pt->off_x = pt->off_y = 0;
        pt->last_x = pt->last_y = 0;
        pt->old = 0;
        return 0;
    }
    return -1;
}

static int make_uinput(void)
{
    static const char *const nodes[] = {"/dev/uinput", "/dev/input/uinput", 0};
    int fd = -1;
    for (int i = 0; nodes[i] && fd < 0; i++) fd = open(nodes[i], O_WRONLY | O_NONBLOCK);
    if (fd < 0) {                                                 /* devtmpfs did not make the node */
        mknod("/dev/uinput", S_IFCHR | 0600, makedev(10, 223));
        fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    }
    if (fd < 0) return -1;

    static const int keys[] = {                                   /* by label: A = BTN_SOUTH ... */
        BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_TL, BTN_TR, BTN_TL2, BTN_TR2,
        BTN_SELECT, BTN_START, BTN_MODE,
    };
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++) ioctl(fd, UI_SET_KEYBIT, keys[i]);
    ioctl(fd, UI_SET_EVBIT, EV_ABS);
    static const int axes[] = {ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_HAT0X, ABS_HAT0Y};
    for (unsigned i = 0; i < sizeof axes / sizeof axes[0]; i++) ioctl(fd, UI_SET_ABSBIT, axes[i]);

    struct uinput_user_dev u;                                     /* legacy setup: works on every kernel */
    memset(&u, 0, sizeof u);
    snprintf(u.name, UINPUT_MAX_NAME_SIZE, "%s", PAD_NAME);
    u.id.bustype = BUS_USB;
    u.id.vendor = 0x1;
    u.id.product = 0x1;
    u.id.version = 1;
    for (int a = ABS_X; a <= ABS_RY; a++) { u.absmin[a] = -AXIS_MAX; u.absmax[a] = AXIS_MAX; }
    u.absmin[ABS_HAT0X] = u.absmin[ABS_HAT0Y] = -1;
    u.absmax[ABS_HAT0X] = u.absmax[ABS_HAT0Y] = 1;
    if (write(fd, &u, sizeof u) != (ssize_t)sizeof u || ioctl(fd, UI_DEV_CREATE) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void ev(int type, int code, int value)
{
    if (NOUT >= (int)(sizeof OUT / sizeof OUT[0]) - 1) return;
    memset(&OUT[NOUT], 0, sizeof OUT[NOUT]);
    OUT[NOUT].type = (uint16_t)type;
    OUT[NOUT].code = (uint16_t)code;
    OUT[NOUT].value = value;
    NOUT++;
}

static void flush_events(void)
{
    if (!NOUT) return;
    ev(EV_SYN, SYN_REPORT, 0);
    ssize_t r = write(UFD, OUT, (size_t)NOUT * sizeof OUT[0]);
    (void)r;
    NOUT = 0;
}

static void key_changes(unsigned char now, unsigned char old, const int *codes)
{
    for (int b = 0; b < 8; b++) {
        if (!codes[b]) continue;
        if ((now ^ old) & (1 << b)) ev(EV_KEY, codes[b], !!(now & (1 << b)));
    }
}

/* raw stick value (relative to the centre) -> uinput range */
static int scale(int raw)
{
    if (raw < -RAW_MAX) raw = -RAW_MAX;
    if (raw > RAW_MAX) raw = RAW_MAX;
    return raw * AXIS_MAX / RAW_MAX;
}

static void frame(struct port *pt, const unsigned char *f)
{
    unsigned char b = f[2];
    int rx = (int16_t)((f[3] << 8) | f[4]);
    int ry = (int16_t)((f[5] << 8) | f[6]);

    if (pt->cal_n < CAL_FRAMES) {                                 /* find the centre; sticks at rest for ~50 frames */
        pt->sum_x += rx;
        pt->sum_y += ry;
        if (++pt->cal_n == CAL_FRAMES) {
            pt->off_x = (int)(pt->sum_x / CAL_FRAMES);
            pt->off_y = (int)(pt->sum_y / CAL_FRAMES);
        }
    }

    if (pt->right) {
        static const int codes[8] = {BTN_TR, BTN_TR2, BTN_NORTH, BTN_WEST, BTN_SOUTH, BTN_EAST, BTN_SELECT, BTN_START};
        key_changes(b, pt->old, codes);
    } else {
        static const int codes[8] = {BTN_TL, BTN_TL2, 0, 0, 0, 0, 0, BTN_MODE};
        key_changes(b, pt->old, codes);
        int hx = ((b >> 4) & 1) - ((b >> 3) & 1);                 /* right - left */
        int hy = ((b >> 5) & 1) - ((b >> 2) & 1);                 /* down - up */
        int ohx = ((pt->old >> 4) & 1) - ((pt->old >> 3) & 1);
        int ohy = ((pt->old >> 5) & 1) - ((pt->old >> 2) & 1);
        if (hx != ohx) ev(EV_ABS, ABS_HAT0X, hx);
        if (hy != ohy) ev(EV_ABS, ABS_HAT0Y, hy);
    }
    pt->old = b;

    if (pt->cal_n >= CAL_FRAMES) {
        int ax = scale(-(rx - pt->off_x)), ay = scale(-(ry - pt->off_y));
        long long mag = (long long)ax * ax + (long long)ay * ay;
        if (mag <= (long long)DEADZONE * DEADZONE) ax = ay = 0;
        if (ax != pt->last_x) ev(EV_ABS, pt->right ? ABS_RX : ABS_X, ax);
        if (ay != pt->last_y) ev(EV_ABS, pt->right ? ABS_RY : ABS_Y, ay);
        pt->last_x = ax;
        pt->last_y = ay;
    }
}

static void drain(struct port *pt)
{
    ssize_t r = read(pt->fd, pt->buf + pt->n, sizeof pt->buf - (size_t)pt->n);
    if (r < 0) {
        if (errno == EAGAIN || errno == EINTR) return;
        close(pt->fd);                                            /* port went away: reopen later */
        pt->fd = -1;
        return;
    }
    pt->n += (int)r;
    int i = 0;
    while (pt->n - i >= FRAME_LEN) {
        const unsigned char *f = pt->buf + i;
        if (f[0] == MAGIC_START && f[7] == MAGIC_END) { frame(pt, f); i += FRAME_LEN; }
        else i++;                                                 /* out of step: slide one byte */
    }
    if (i) { memmove(pt->buf, pt->buf + i, (size_t)(pt->n - i)); pt->n -= i; }
}

static void run(void)
{
    power_pad();
    unsigned tick = 0;
    for (;;) {
        if (UFD < 0) UFD = make_uinput();
        for (int i = 0; i < 2; i++)
            if (PORT[i].fd < 0 && tick >= PORT[i].reopen_at) {
                if (open_serial(&PORT[i]) < 0) PORT[i].reopen_at = tick + 1;
            }
        struct pollfd p[2];
        int np = 0, who[2];
        for (int i = 0; i < 2; i++)
            if (PORT[i].fd >= 0) { p[np].fd = PORT[i].fd; p[np].events = POLLIN; p[np].revents = 0; who[np++] = i; }
        if (!np || UFD < 0) { sleep(1); tick++; continue; }
        int rc = poll(p, (nfds_t)np, 1000);
        if (rc <= 0) { tick++; continue; }
        for (int k = 0; k < np; k++)                              /* left, then right: one after the other */
            if (p[k].revents & (POLLIN | POLLERR | POLLHUP)) drain(&PORT[who[k]]);
        flush_events();
        tick++;
    }
}

void serialpad_start(void)
{
    pid_t pid = fork();
    if (pid == 0) { run(); _exit(0); }
}
