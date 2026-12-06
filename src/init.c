/* init: PID 1. Brings up the display, hands the screen to the frontend and then
 * stays there forever. Also feeds the SoC watchdog (the vendor bootloader arms it;
 * if nobody feeds it the board resets ~16 s later). Never exits: if PID 1 dies the
 * kernel panics. */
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
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include "canvas.h"
#include "frontend.h"
#include "games.h"
#include "input.h"
#include "serialpad.h"

#ifdef RGOS_SELFTEST
/* host test: ./rgos_self [rot] [ms] [frames] [selected button] [1 = open it] [1 = open system] [extra args = rows down] > out.ppm
 * (set RGOS_SHARE=/some/dir to use a folder with roms/nes/ instead of the SHARE partition)
 * renders `frames` frames (default 1) 33 ms apart, ending at time `ms`, and dumps the last */
int main(int argc, char **argv)
{
    int rot = argc > 1 ? atoi(argv[1]) : 0;
    unsigned ms = argc > 2 ? (unsigned)atoi(argv[2]) : 0;
    int frames = argc > 3 ? atoi(argv[3]) : 1;
    int sel = argc > 4 ? atoi(argv[4]) : 0;
    int open = argc > 5 ? atoi(argv[5]) : 0;
    struct fbi f = {0, 1280, 720, 32, 1280 * 4, 16, 8, 8, 8, 0, 8};
    if (rot == 90 || rot == 270) { f.w = 720; f.h = 1280; f.stride = 720 * 4; }
    f.p = calloc(f.h, f.stride);
    if (frontend_init(&f, rot)) return 1;
    for (int i = 0; i < sel; i++) frontend_input(IN_NEXT);
    if (open) frontend_input(IN_ACCEPT);
    if (argc > 6 && atoi(argv[6])) frontend_input(IN_ACCEPT);       /* into the first system's ROM list */
    for (int i = 7; i < argc; i++) frontend_input(IN_DOWN);           /* ...and down it, one row per extra argument */
    for (int i = 0; i < frames; i++) frontend_frame(ms + (unsigned)(i * 33));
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

static unsigned now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

static void hold(void)
{
    for (;;) { wdt_feed(); sleep(2); }
}

/* Run a game in RetroArch and wait for it. The frontend stays asleep meanwhile, but the watchdog is
 * still fed and the exit chord (Select + Start, or Menu, held a second) asks RetroArch to quit. */
static void run_game(int sys, int rom, int tty, int fb, struct fb_var_screeninfo *v)
{
    char *const *argv = games_argv(sys, rom);
    if (!argv) return;
    games_write_diagnostics();
    pid_t pid = fork();
    if (pid < 0) return;
    if (pid == 0) {
        int lf = open(games_log_path(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        int nul = open("/dev/null", O_RDONLY);
        if (nul >= 0) dup2(nul, 0);
        if (lf >= 0) { dup2(lf, 1); dup2(lf, 2); }
        setenv("HOME", "/tmp", 1);
        setenv("LD_LIBRARY_PATH", "/usr/lib:/lib", 1);
        setenv("SDL_VIDEODRIVER", "fbcon", 1);
        setenv("SDL_FBDEV", "/dev/fb0", 1);
        setenv("SDL_NOMOUSE", "1", 1);
        execv(argv[0], argv);
        _exit(127);
    }
    unsigned last_feed = 0, term_at = 0;
    for (;;) {
        unsigned t = now_ms();
        if (t - last_feed >= 1000) { wdt_feed(); last_feed = t; }
        input_update(t);
        if (!term_at && input_exit_chord(t)) { kill(pid, SIGTERM); term_at = t ? t : 1; }
        if (term_at && t - term_at > 3000) kill(pid, SIGKILL);
        if (waitpid(pid, NULL, WNOHANG) == pid) break;
        usleep(33000);
    }
    while (input_next() != IN_NONE) {}                    /* presses made during the game are not menu input */
    if (tty >= 0) ioctl(tty, KDSETMODE, KD_GRAPHICS);     /* take the screen back */
    ioctl(fb, FBIOPUT_VSCREENINFO, v);
}

int main(void)
{
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    mount("tmpfs", "/tmp", "tmpfs", 0, "size=16m");
    wdt_feed();
    serialpad_start();                                    /* TrimUI Smart Pro: pad arrives over serial */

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

    if (frontend_init(&f, rot)) hold();
    input_init();
    ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK);

    unsigned last_feed = 0;
    for (;;) {                                            /* ~30 fps; every frame repaints the whole screen */
        unsigned t0 = now_ms();
        input_update(t0);
        for (int ev; (ev = input_next()) != IN_NONE;) {
            int act = frontend_input(ev);
            if (act == ACT_RESTART || act == ACT_POWEROFF) {
                sync();
                reboot(act == ACT_RESTART ? RB_AUTOBOOT : RB_POWER_OFF);
            } else if (act == ACT_LAUNCH) {
                int sys, rom;
                frontend_launch_target(&sys, &rom);
                run_game(sys, rom, tty, fd, &v);
                break;                                    /* drop the rest of the queue, redraw */
            }
        }
        while (waitpid(-1, NULL, WNOHANG) > 0) {}         /* PID 1 reaps strays */
        frontend_frame(t0);
        ioctl(fd, FBIOPAN_DISPLAY, &v);
        if (t0 - last_feed >= 1000) { wdt_feed(); last_feed = t0; }
        unsigned spent = now_ms() - t0;
        if (spent < 33) usleep((33 - spent) * 1000);
    }
}
#endif
