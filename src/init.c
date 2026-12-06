/* init: draws "RG OS" on the framebuffer and stays there forever.
 * Also feeds the SoC watchdog (the vendor bootloader arms it; if nobody feeds
 * it the board resets ~16 s later). Never exits: if PID 1 dies the kernel panics. */
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <linux/watchdog.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

/* 5x7 glyphs */
static const char *const R_[7] = {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"};
static const char *const G_[7] = {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."};
static const char *const O_[7] = {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."};
static const char *const S_[7] = {".####", "#....", "#....", ".###.", "....#", "....#", "####."};
static const char *const SP[7] = {".....", ".....", ".....", ".....", ".....", ".....", "....."};
#define NCH 5
static const char *const *const TEXT[NCH] = {R_, G_, SP, O_, S_};   /* R G _ O S */

struct fbi {
    unsigned char *p;
    int w, h, bpp, stride;
    int ro, rl, go, gl, bo, bl;          /* colour channel offset / length */
};

static struct fbi *CV;
static int ROT;

static uint32_t pack(int r, int g, int b)
{
    uint32_t c = ((uint32_t)(r >> (8 - CV->rl)) << CV->ro) |
                 ((uint32_t)(g >> (8 - CV->gl)) << CV->go) |
                 ((uint32_t)(b >> (8 - CV->bl)) << CV->bo);
    if (CV->bpp == 32) {      /* alpha/padding bits fully on: the display engine treats alpha 0 as transparent */
        uint32_t m = (((1u << CV->rl) - 1) << CV->ro) | (((1u << CV->gl) - 1) << CV->go) |
                     (((1u << CV->bl) - 1) << CV->bo);
        c |= ~m;
    }
    return c;
}

static void put(int px, int py, uint32_t c)
{
    if (px < 0 || py < 0 || px >= CV->w || py >= CV->h) return;
    unsigned char *q = CV->p + (size_t)py * CV->stride + (size_t)px * (CV->bpp / 8);
    for (int i = 0; i < CV->bpp / 8; i++) q[i] = (c >> (8 * i)) & 0xFF;
}

/* logical (rotated) coordinates -> physical pixel */
static void lput(int x, int y, uint32_t c)
{
    switch (ROT) {
    case 90:  put(CV->w - 1 - y, x, c); break;
    case 180: put(CV->w - 1 - x, CV->h - 1 - y, c); break;
    case 270: put(y, CV->h - 1 - x, c); break;
    default:  put(x, y, c);
    }
}

static void render(struct fbi *f, int rot)
{
    CV = f;
    ROT = rot;
    uint32_t black = pack(0, 0, 0), white = pack(255, 255, 255);
    for (int y = 0; y < f->h; y++)
        for (int x = 0; x < f->w; x++) put(x, y, black);

    int lw = (rot == 90 || rot == 270) ? f->h : f->w;
    int lh = (rot == 90 || rot == 270) ? f->w : f->h;
    int cols = NCH * 5 + (NCH - 1), rows = 7;             /* NCH glyphs, 1 column gap */
    int s = lw * 6 / 10 / cols;
    if (lh * 6 / 10 / rows < s) s = lh * 6 / 10 / rows;
    if (s < 1) s = 1;
    int ox = (lw - cols * s) / 2, oy = (lh - rows * s) / 2;
    for (int c = 0; c < NCH; c++)
        for (int r = 0; r < rows; r++)
            for (int k = 0; k < 5; k++)
                if (TEXT[c][r][k] == '#')
                    for (int dy = 0; dy < s; dy++)
                        for (int dx = 0; dx < s; dx++)
                            lput(ox + (c * 6 + k) * s + dx, oy + r * s + dy, white);
}

#ifdef RGOS_SELFTEST
/* host test: ./rgos_self [rot] > out.ppm */
int main(int argc, char **argv)
{
    int rot = argc > 1 ? atoi(argv[1]) : 0;
    struct fbi f = {0, 1280, 720, 32, 1280 * 4, 16, 8, 8, 8, 0, 8};
    if (rot == 90 || rot == 270) { f.w = 720; f.h = 1280; f.stride = 720 * 4; }
    f.p = calloc(f.h, f.stride);
    render(&f, rot);
    printf("P6\n%d %d\n255\n", f.w, f.h);
    for (int y = 0; y < f.h; y++)
        for (int x = 0; x < f.w; x++) {
            unsigned char *q = f.p + (size_t)y * f.stride + x * 4;
            putchar(q[2]); putchar(q[1]); putchar(q[0]);
        }
    return 0;
}
#else
static int wdt_fd = -1;

static void wdt_feed(void)
{
    static const char *const nodes[] = {"/dev/watchdog", "/dev/watchdog0", "/dev/watchdog1", 0};
    if (wdt_fd < 0) {
        for (int i = 0; nodes[i] && wdt_fd < 0; i++) wdt_fd = open(nodes[i], O_WRONLY);
        if (wdt_fd >= 0) { int t = 16; ioctl(wdt_fd, WDIOC_SETTIMEOUT, &t); }
    }
    if (wdt_fd >= 0 && ioctl(wdt_fd, WDIOC_KEEPALIVE, 0) < 0) {
        ssize_t r = write(wdt_fd, "w", 1);
        (void)r;
    }
}

static void hold(void)
{
    for (;;) { wdt_feed(); sleep(2); }
}

int main(void)
{
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    wdt_feed();

    int fd = -1;
    for (int i = 0; i < 100 && fd < 0; i++) {             /* wait up to ~20 s for the display */
        fd = open("/dev/fb0", O_RDWR);
        if (fd < 0) { wdt_feed(); usleep(200000); }
    }
    if (fd < 0) hold();

    int tty = open("/dev/tty0", O_RDWR);                  /* stop the text console drawing over us */
    if (tty >= 0) ioctl(tty, KDSETMODE, KD_GRAPHICS);

    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo x;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &x)) hold();
    size_t len = (size_t)x.line_length * v.yres_virtual;
    unsigned char *m = mmap(0, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED) hold();

    struct fbi f = {m + (size_t)v.yoffset * x.line_length, v.xres, v.yres, v.bits_per_pixel,
                    x.line_length, v.red.offset, v.red.length, v.green.offset, v.green.length,
                    v.blue.offset, v.blue.length};
    if (!f.rl || !f.gl || !f.bl) {                        /* driver did not say: assume common layouts */
        if (f.bpp == 16) { f.ro = 11; f.rl = 5; f.go = 5; f.gl = 6; f.bo = 0; f.bl = 5; }
        else             { f.ro = 16; f.rl = 8; f.go = 8; f.gl = 8; f.bo = 0; f.bl = 8; }
    }
    int rot = v.yres > v.xres ? 90 : 0;                   /* portrait panel held in landscape */

    for (;;) {                                            /* redraw now and then in case anything scribbles */
        render(&f, rot);
        ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK);
        ioctl(fd, FBIOPAN_DISPLAY, &v);
        for (int i = 0; i < 5; i++) { wdt_feed(); sleep(1); }
    }
}
#endif
