/* Host test for distributions/RGOS/src/retroarch/rgos_gfx.c: renders a frame into a fake framebuffer for every
 * rotation and compares each pixel with the launcher's logical->physical mapping (lput).
 *   build: see projects/RGOS/tests/run.sh */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

typedef struct { unsigned rgb32; } video_info_t;
typedef struct { int unused; } video_frame_info_t;
typedef struct { void *m[26]; } video_poke_interface_t;
typedef struct { void *init, *frame, *set_nonblock_state, *alive, *focus, *suppress_screensaver, *has_windowed,
   *set_shader, *free; const char *ident; void *set_viewport, *set_rotation, *viewport_info, *read_viewport,
   *get_poke_interface, *wrap_type_to_enum, *shader_load_begin, *shader_load_step; } video_driver_t;
extern video_driver_t video_rgos;
typedef void *(*init_fn)(const video_info_t *);
typedef int (*frame_fn)(void *, const void *, unsigned, uint64_t, unsigned, const char *, video_frame_info_t *);
typedef void (*free_fn)(void *);

/* ---- the fake framebuffer, reached through the linker's --wrap ---- */
static struct { int xres, yres, yvirt, line; } sc;
static unsigned char *fbmem;
int __wrap_open(const char *path, int flags, ...) { return !strcmp(path, "/dev/fb0") ? 3 : -1; }
int __wrap_close(int fd) { return 0; }
void *__wrap_mmap(void *a, size_t len, int prot, int fl, int fd, off_t off) { return fbmem; }
int __wrap_ioctl(int fd, unsigned long req, ...)
{
    va_list ap; va_start(ap, req); void *arg = va_arg(ap, void *); va_end(ap);
    if (req == FBIOGET_VSCREENINFO) {
        struct fb_var_screeninfo *v = arg; memset(v, 0, sizeof *v);
        v->xres = sc.xres; v->yres = sc.yres; v->xres_virtual = sc.xres; v->yres_virtual = sc.yvirt;
        v->bits_per_pixel = 32; v->red.offset = 16; v->red.length = 8; v->green.offset = 8; v->green.length = 8;
        v->blue.offset = 0; v->blue.length = 8;
        return 0;
    }
    if (req == FBIOGET_FSCREENINFO) { struct fb_fix_screeninfo *f = arg; memset(f, 0, sizeof *f); f->line_length = sc.line; return 0; }
    return 0;   /* FBIOPAN_DISPLAY etc. */
}

static int bad;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }

#define SW 4
#define SH 3
static uint32_t src[SW * SH];

/* expected physical pixel for logical (x,y): same formulas as launcher.c lput() */
static void phys(int rot, int w, int h, int x, int y, int *px, int *py)
{
    switch (rot) {
    case 90:  *px = w - 1 - y; *py = x; break;
    case 180: *px = w - 1 - x; *py = h - 1 - y; break;
    case 270: *px = y; *py = h - 1 - x; break;
    default:  *px = x; *py = y;
    }
}

/* render one frame and compare with the reference. w,h,stride = the geometry the panel scans. */
static void run(const char *name, int xres, int yres, int yvirt, int line, const char *gfb, int w, int h, int stride, int rot)
{
    sc.xres = xres; sc.yres = yres; sc.yvirt = yvirt; sc.line = line;
    size_t len = (size_t)line * yvirt;
    free(fbmem); fbmem = malloc(len); memset(fbmem, 0xAB, len);
    if (gfb) setenv("RGOS_FB", gfb, 1); else unsetenv("RGOS_FB");
    setenv("RGOS_ASPECT", "1.3333", 1);                 /* 4:3 content: pillarboxed, tests dx0/dy0 too */
    video_info_t vi = {1};
    void *g = ((init_fn)video_rgos.init)(&vi);
    if (!g) { check(0, name); return; }
    ((frame_fn)video_rgos.frame)(g, src, SW | (SH << 16), 0, SW * 4, NULL, NULL);

    int lw = (rot == 90 || rot == 270) ? h : w, lh = (rot == 90 || rot == 270) ? w : h;
    int dh = lh, dw = (int)(dh * 1.3333f + 0.5f);
    if (dw > lw) { dw = lw; dh = (int)(dw / 1.3333f + 0.5f); }
    int dx0 = (lw - dw) / 2, dy0 = (lh - dh) / 2, errs = 0, borders = 0;
    for (int y = 0; y < lh; y++)
        for (int x = 0; x < lw; x++) {
            uint32_t want = 0xFF000000;                 /* border: black with alpha/padding bits on */
            if (x >= dx0 && x < dx0 + dw && y >= dy0 && y < dy0 + dh) {
                int sx = (int)((long)(x - dx0) * SW / dw), sy = (int)((long)(y - dy0) * SH / dh);
                want = 0xFF000000 | (src[sy * SW + sx] & 0xFFFFFF);
            } else borders++;
            int px, py; phys(rot, w, h, x, y, &px, &py);
            uint32_t got; memcpy(&got, fbmem + (size_t)py * stride + (size_t)px * 4, 4);
            if (got != want && errs++ < 3) printf("   mismatch logical (%d,%d) -> phys (%d,%d): got %08x want %08x\n", x, y, px, py, got, want);
        }
    /* nothing outside the scanned area (rows beyond the first page) may be touched */
    size_t page = (size_t)stride * h; int clobber = 0;
    for (size_t i = page; i < len; i++) if (fbmem[i] != 0xAB) { clobber = 1; break; }
    char buf[160]; snprintf(buf, sizeof buf, "%s (rot %d, %d borders px)", name, rot, borders);
    check(errs == 0 && !clobber, buf);
    ((free_fn)video_rgos.free)(g);
}

int main(void)
{
    for (int i = 0; i < SW * SH; i++) src[i] = 0x010203 * (i + 1) + 0x101010;   /* distinct colours */

    /* the Smart Pro: fbdev already reports the portrait panel, no RGOS_FB -> rotate 90 as before */
    run("TSP legacy path: fbdev 720x1280, no RGOS_FB", 720, 1280, 2560, 2880, NULL, 720, 1280, 2880, 90);
    run("TSP via RGOS_FB=720x1280:2880:90", 720, 1280, 2560, 2880, "720x1280:2880:90", 720, 1280, 2880, 90);

    /* the Smart Pro S: fbdev says 1280x720 / virtual 1440 / line 5120, panel scans portrait memory */
    run("TSPS portrait surface, rot 90", 1280, 720, 1440, 5120, "720x1280:2880:90", 720, 1280, 2880, 90);
    run("TSPS portrait surface, rot 270", 1280, 720, 1440, 5120, "720x1280:2880:270", 720, 1280, 2880, 270);

    /* landscape surfaces: rows-first path with and without the 180 flip */
    run("landscape, rot 0", 1280, 720, 1440, 5120, "1280x720:5120:0", 1280, 720, 5120, 0);
    run("landscape, rot 180", 1280, 720, 1440, 5120, "1280x720:5120:180", 1280, 720, 5120, 180);

    /* without RGOS_FB the reported geometry is used (landscape, rot 0) */
    run("no RGOS_FB, landscape fbdev", 1280, 720, 1440, 5120, NULL, 1280, 720, 5120, 0);

    /* a RGOS_FB that does not fit the mapping, or is malformed, is ignored */
    run("RGOS_FB page larger than the mapping -> ignored", 1280, 720, 720, 5120, "720x1300:2880:90", 1280, 720, 5120, 0);
    run("RGOS_FB exactly fills a single-page mapping -> accepted", 1280, 720, 720, 5120, "720x1280:2880:90", 720, 1280, 2880, 90);
    run("RGOS_FB too big (2nd) -> ignored", 1280, 720, 720, 5120, "1300x1300:5200:0", 1280, 720, 5120, 0);
    run("RGOS_FB malformed -> ignored", 1280, 720, 1440, 5120, "garbage", 1280, 720, 5120, 0);
    run("RGOS_FB bad rotation -> ignored", 1280, 720, 1440, 5120, "720x1280:2880:45", 1280, 720, 5120, 0);

    printf("%s\n", bad ? "FAILED" : "all passed");
    return bad != 0;
}
