/* narc_gfx.c - RetroArch software video driver for the NARC image: draws straight into /dev/fb0.
 *
 * The TrimUI Smart Pro panel is a portrait fbdev panel held in landscape (same rotation rule as
 * the launcher: yres > xres => rotate 90). The frame is scaled (nearest neighbour) to the full
 * panel height, keeping the aspect ratio. NARC_ASPECT (float, set by the launcher per system)
 * overrides the aspect ratio, e.g. 1.3333 for the NES (8:7 pixels).
 *
 * NARC_FB ("WxH:STRIDE:ROT", also set by the launcher) says how the panel really scans the
 * framebuffer memory, which on the Smart Pro S differs from what fbdev reports (portrait
 * 720x1280, 2880 byte pitch, although fbdev says 1280x720). ROT is 0, 90, 180 or 270. Without it
 * the geometry fbdev reports is used. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

#include <retro_miscellaneous.h>

#include "../../config.h"
#include "../../driver.h"
#include "../../configuration.h"
#include "../../verbosity.h"
#include "../video_driver.h"

typedef struct
{
   int fd;
   unsigned char *fb;                    /* start of the visible page */
   unsigned char *bb;                    /* cached back buffer: frames are built here, then copied to fb */
   size_t fb_len;
   struct fb_var_screeninfo var;
   int w, h, bpp, stride;                /* physical */
   int ro, rl, go, gl, bo, bl;
   int rot;                              /* 0, 90, 180 or 270 */
   int lw, lh;                           /* logical (landscape) size */
   float aspect;
   uint32_t *conv;                       /* source frame converted to panel pixels */
   size_t conv_cap;
   int *xmap, *ymap;                     /* destination -> source index tables */
   int map_w, map_h, map_sw, map_sh;
   int rgb32;
   int quiet;                             /* launcher is playing the quit effect: leave the panel alone */
   long long next;                        /* frame pacing, ns */
} narc_t;

static uint32_t narc_pack(const narc_t *g, int r, int gg, int b)
{
   uint32_t c = ((uint32_t)(r >> (8 - g->rl)) << g->ro)
              | ((uint32_t)(gg >> (8 - g->gl)) << g->go)
              | ((uint32_t)(b >> (8 - g->bl)) << g->bo);
   if (g->bpp == 32)                     /* alpha/padding bits on: alpha 0 would be transparent */
   {
      uint32_t m = (((1u << g->rl) - 1) << g->ro) | (((1u << g->gl) - 1) << g->go)
                 | (((1u << g->bl) - 1) << g->bo);
      c |= ~m;
   }
   return c;
}

static void narc_put_px(const narc_t *g, unsigned char *row, int x, uint32_t v)
{
   if (g->bpp == 16)
      ((uint16_t*)row)[x] = (uint16_t)v;
   else
      ((uint32_t*)row)[x] = v;
}

static void narc_clear(narc_t *g)
{
   uint32_t black = narc_pack(g, 0, 0, 0);
   int y, x;
   for (y = 0; y < g->h; y++)
   {
      unsigned char *row = g->bb + (size_t)y * g->stride;
      for (x = 0; x < g->w; x++)
         narc_put_px(g, row, x, black);
   }
   memcpy(g->fb, g->bb, (size_t)g->h * g->stride);
}

static void *narc_init(const video_info_t *video)
{
   struct fb_fix_screeninfo fix;
   const char *env;
   narc_t *g = (narc_t*)calloc(1, sizeof(*g));
   if (!g)
      return NULL;
   g->rgb32 = video ? (int)video->rgb32 : 0;

   g->fd = open("/dev/fb0", O_RDWR);
   if (g->fd < 0)
      g->fd = open("/dev/graphics/fb0", O_RDWR);
   if (g->fd < 0 || ioctl(g->fd, FBIOGET_VSCREENINFO, &g->var)
         || ioctl(g->fd, FBIOGET_FSCREENINFO, &fix))
   {
      RARCH_ERR("[NarcOS] cannot open /dev/fb0\n");
      goto fail;
   }
   g->fb_len = (size_t)fix.line_length * g->var.yres_virtual;
   {
      void *m = mmap(0, g->fb_len, PROT_READ | PROT_WRITE, MAP_SHARED, g->fd, 0);
      if (m == MAP_FAILED)
         goto fail;
      g->fb = (unsigned char*)m + (size_t)g->var.yoffset * fix.line_length;
   }
   g->w      = (int)g->var.xres;
   g->h      = (int)g->var.yres;
   g->bpp    = (int)g->var.bits_per_pixel;
   g->stride = (int)fix.line_length;
   g->ro = g->var.red.offset;   g->rl = g->var.red.length;
   g->go = g->var.green.offset; g->gl = g->var.green.length;
   g->bo = g->var.blue.offset;  g->bl = g->var.blue.length;
   if (!g->rl || !g->gl || !g->bl)
   {
      if (g->bpp == 16) { g->ro = 11; g->rl = 5; g->go = 5; g->gl = 6; g->bo = 0; g->bl = 5; }
      else              { g->ro = 16; g->rl = 8; g->go = 8; g->gl = 8; g->bo = 0; g->bl = 8; }
   }
   if (g->bpp != 16 && g->bpp != 32)
   {
      RARCH_ERR("[NarcOS] unsupported framebuffer depth %d\n", g->bpp);
      goto fail;
   }
   g->rot = g->h > g->w ? 90 : 0;
   env    = getenv("NARC_FB");
   if (env)
   {
      int ew, eh, es, er;
      size_t used = (size_t)g->var.yoffset * fix.line_length;
      if (sscanf(env, "%dx%d:%d:%d", &ew, &eh, &es, &er) == 4
            && ew > 0 && eh > 0 && es >= ew * (g->bpp / 8)
            && (er == 0 || er == 90 || er == 180 || er == 270)
            && used + (size_t)es * (size_t)eh <= g->fb_len)
      {
         g->w = ew; g->h = eh; g->stride = es; g->rot = er;
      }
      else
         RARCH_ERR("[NarcOS] ignoring NARC_FB=%s (does not fit the framebuffer)\n", env);
   }
   g->bb = (unsigned char*)calloc(1, (size_t)g->h * g->stride);
   if (!g->bb)
      goto fail;
   g->lw  = (g->rot == 90 || g->rot == 270) ? g->h : g->w;
   g->lh  = (g->rot == 90 || g->rot == 270) ? g->w : g->h;
   env = getenv("NARC_ASPECT");
   g->aspect = env ? (float)atof(env) : 0.0f;
   narc_clear(g);
   return g;

fail:
   if (g->fd >= 0)
      close(g->fd);
   free(g);
   return NULL;
}

static bool narc_frame(void *data, const void *frame,
      unsigned dims, uint64_t frame_count,
      unsigned pitch, const char *msg, video_frame_info_t *video_info)
{
   narc_t *g       = (narc_t*)data;
   unsigned sw     = VIDEO_SCALE_W(dims);
   unsigned sh     = VIDEO_SCALE_H(dims);
   int dw, dh, dx0, dy0, x, y;
   (void)frame_count; (void)msg; (void)video_info;

   if (!g || !frame || !sw || !sh)
      return true;

   /* The launcher creates this file the moment the quit combo is pressed and plays its effect over the last frame
    * while RetroArch is still shutting down. Keep pacing, but stop drawing over the effect. */
   if (!g->quiet && access("/tmp/narc-quitfx", F_OK) == 0)
      g->quiet = 1;
   if (g->quiet)
      goto pace;

   /* source -> panel pixel format. 32-bit sources are XRGB8888, 16-bit are RGB565 */
   if ((size_t)sw * sh > g->conv_cap)
   {
      uint32_t *t = (uint32_t*)realloc(g->conv, (size_t)sw * sh * sizeof(uint32_t));
      if (!t)
         return true;
      g->conv     = t;
      g->conv_cap = (size_t)sw * sh;
   }
   if (g->rgb32)
   {
      for (y = 0; y < (int)sh; y++)
      {
         const uint32_t *s = (const uint32_t*)((const unsigned char*)frame + (size_t)y * pitch);
         for (x = 0; x < (int)sw; x++)
            g->conv[(size_t)y * sw + x] = narc_pack(g, (s[x] >> 16) & 255, (s[x] >> 8) & 255, s[x] & 255);
      }
   }
   else
   {
      for (y = 0; y < (int)sh; y++)
      {
         const uint16_t *s = (const uint16_t*)((const unsigned char*)frame + (size_t)y * pitch);
         for (x = 0; x < (int)sw; x++)
         {
            unsigned p = s[x];
            int r = (int)((p >> 11) & 31), gg = (int)((p >> 5) & 63), b = (int)(p & 31);
            g->conv[(size_t)y * sw + x] = narc_pack(g, (r << 3) | (r >> 2), (gg << 2) | (gg >> 4), (b << 3) | (b >> 2));
         }
      }
   }

   {
      float asp = g->aspect > 0.1f ? g->aspect : (float)sw / (float)sh;
      dh = g->lh;
      dw = (int)((float)dh * asp + 0.5f);
      if (dw > g->lw)
      {
         dw = g->lw;
         dh = (int)((float)dw / asp + 0.5f);
      }
      dx0 = (g->lw - dw) / 2;
      dy0 = (g->lh - dh) / 2;
   }

   if (g->map_w != dw || g->map_h != dh || g->map_sw != (int)sw || g->map_sh != (int)sh)
   {
      free(g->xmap); free(g->ymap);
      g->xmap = (int*)malloc(sizeof(int) * (size_t)dw);
      g->ymap = (int*)malloc(sizeof(int) * (size_t)dh);
      if (!g->xmap || !g->ymap)
         return true;
      for (x = 0; x < dw; x++) g->xmap[x] = (int)((long)x * sw / dw);
      for (y = 0; y < dh; y++) g->ymap[y] = (int)((long)y * sh / dh) * (int)sw;
      g->map_w = dw; g->map_h = dh; g->map_sw = (int)sw; g->map_sh = (int)sh;
      narc_clear(g);                     /* borders */
   }

   {
      /* Build rows in the cached back buffer (identical neighbouring rows are plain memcpy),
       * then push each finished row to the uncached panel memory with one sequential memcpy. */
      const int bp = g->bpp / 8;
      if (g->rot == 90 || g->rot == 270)
      {
         /* 90:  logical (x, y) -> physical (w - 1 - y, x)
          * 270: logical (x, y) -> physical (y, h - 1 - x)
          * either way one physical row per logical column */
         const int r270 = (g->rot == 270);
         int prev_sx = -1;
         unsigned char *prev = NULL;
         for (x = 0; x < dw; x++)
         {
            size_t off = r270
               ? (size_t)(g->h - 1 - (dx0 + x)) * g->stride + (size_t)dy0 * bp
               : (size_t)(dx0 + x) * g->stride + (size_t)(g->w - dy0 - dh) * bp;
            unsigned char *d = g->bb + off;
            int sx = g->xmap[x];
            if (sx == prev_sx)
               memcpy(d, prev, (size_t)dh * bp);
            else
            {
               if (bp == 4)
               {
                  uint32_t *o = (uint32_t*)d;
                  for (y = 0; y < dh; y++)
                     o[r270 ? y : dh - 1 - y] = g->conv[g->ymap[y] + sx];
               }
               else
               {
                  uint16_t *o = (uint16_t*)d;
                  for (y = 0; y < dh; y++)
                     o[r270 ? y : dh - 1 - y] = (uint16_t)g->conv[g->ymap[y] + sx];
               }
               prev = d;
               prev_sx = sx;
            }
            memcpy(g->fb + off, d, (size_t)dh * bp);
         }
      }
      else
      {
         /* 0:   logical (x, y) -> physical (x, y)
          * 180: logical (x, y) -> physical (w - 1 - x, h - 1 - y) */
         const int r180 = (g->rot == 180);
         int prev_sy = -1;
         unsigned char *prev = NULL;
         for (y = 0; y < dh; y++)
         {
            size_t off = r180
               ? (size_t)(g->h - 1 - (dy0 + y)) * g->stride + (size_t)(g->w - dx0 - dw) * bp
               : (size_t)(dy0 + y) * g->stride + (size_t)dx0 * bp;
            unsigned char *d = g->bb + off;
            int sy = g->ymap[y];
            if (sy == prev_sy)
               memcpy(d, prev, (size_t)dw * bp);
            else
            {
               const uint32_t *src = g->conv + sy;
               if (bp == 4)
               {
                  uint32_t *o = (uint32_t*)d;
                  for (x = 0; x < dw; x++)
                     o[r180 ? dw - 1 - x : x] = src[g->xmap[x]];
               }
               else
               {
                  uint16_t *o = (uint16_t*)d;
                  for (x = 0; x < dw; x++)
                     o[r180 ? dw - 1 - x : x] = (uint16_t)src[g->xmap[x]];
               }
               prev = d;
               prev_sy = sy;
            }
            memcpy(g->fb + off, d, (size_t)dw * bp);
         }
      }
   }
   ioctl(g->fd, FBIOPAN_DISPLAY, &g->var);
pace:
   {                                     /* safety pacing at ~60 Hz in case audio does not block */
      struct timespec ts;
      long long t;
      clock_gettime(CLOCK_MONOTONIC, &ts);
      t = ts.tv_sec * 1000000000LL + ts.tv_nsec;
      if (!g->next || t - g->next > 100000000LL)
         g->next = t;
      g->next += 16639000LL;
      if (g->next > t)
      {
         ts.tv_sec  = (time_t)(g->next / 1000000000LL);
         ts.tv_nsec = (long)(g->next % 1000000000LL);
         clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
      }
   }
   return true;
}

static void narc_set_nonblock_state(void *a, bool b, bool c, unsigned d) { }
static bool narc_alive(void *data) { return true; }
static bool narc_focus(void *data) { return true; }
static bool narc_suppress_screensaver(void *data, bool enable) { return false; }
static bool narc_has_windowed(void *data) { return false; }

static void narc_free(void *data)
{
   narc_t *g = (narc_t*)data;
   if (!g)
      return;
   /* The last frame is deliberately left on the panel: when a game quits, the launcher grabs it and plays the
    * static / CRT switch-off effect over it, so clearing here would leave it nothing to play on. */
   close(g->fd);
   free(g->bb); free(g->conv); free(g->xmap); free(g->ymap);
   free(g);
}

static bool narc_set_shader(void *data, enum rarch_shader_type type, const char *path) { return false; }
static void narc_set_rotation(void *data, unsigned rotation) { }
static void narc_set_viewport(void *data, unsigned dims, bool force_full, bool allow_rotate) { }

static const video_poke_interface_t narc_poke_interface = {
   NULL, /* get_flags */
   NULL, /* load_texture */
   NULL, /* unload_texture */
   NULL, /* set_video_mode */
   NULL, /* get_refresh_rate */
   NULL, /* set_filtering */
   NULL, /* get_video_output_size */
   NULL, /* get_video_output_prev */
   NULL, /* get_video_output_next */
   NULL, /* get_current_framebuffer */
   NULL, /* get_proc_address */
   NULL, /* set_aspect_ratio */
   NULL, /* apply_state_changes */
   NULL, /* set_texture_frame */
   NULL, /* set_texture_enable */
   NULL, /* set_osd_msg */
   NULL, /* show_mouse */
   NULL, /* grab_mouse_toggle */
   NULL, /* get_current_shader */
   NULL, /* get_current_software_framebuffer */
   NULL, /* get_hw_render_interface */
   NULL, /* set_hdr_menu_nits */
   NULL, /* set_hdr_paper_white_nits */
   NULL, /* set_hdr_expand_gamut */
   NULL, /* set_hdr_scanlines */
   NULL  /* set_hdr_subpixel_layout */
};

static void narc_get_poke_interface(void *data, const video_poke_interface_t **iface)
{
   (void)data;
   *iface = &narc_poke_interface;
}

video_driver_t video_narc = {
   narc_init,
   narc_frame,
   narc_set_nonblock_state,
   narc_alive,
   narc_focus,
   narc_suppress_screensaver,
   narc_has_windowed,
   narc_set_shader,
   narc_free,
   "narc",
   narc_set_viewport,
   narc_set_rotation,
   NULL, /* viewport_info */
   NULL, /* read_viewport */
#ifdef HAVE_OVERLAY
   NULL, /* get_overlay_interface */
#endif
   narc_get_poke_interface,
   NULL, /* wrap_type_to_enum */
   NULL, /* shader_load_begin */
   NULL, /* shader_load_step */
#ifdef HAVE_GFX_WIDGETS
   NULL  /* gfx_widgets_enabled */
#endif
};
