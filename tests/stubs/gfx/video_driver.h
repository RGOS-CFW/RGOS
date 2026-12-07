/* test stub: just enough of RetroArch's video driver API for rgos_gfx.c to compile */
#include <stdbool.h>
#include <stdint.h>
typedef struct { unsigned rgb32; } video_info_t;
typedef struct { int unused; } video_frame_info_t;
enum rarch_shader_type { RARCH_SHADER_NONE };
#define VIDEO_SCALE_W(d) ((d) & 0xffff)
#define VIDEO_SCALE_H(d) ((d) >> 16)
typedef struct { void *m[26]; } video_poke_interface_t;
typedef struct {
   void *init, *frame, *set_nonblock_state, *alive, *focus, *suppress_screensaver, *has_windowed,
        *set_shader, *free;
   const char *ident;
   void *set_viewport, *set_rotation, *viewport_info, *read_viewport, *get_poke_interface,
        *wrap_type_to_enum, *shader_load_begin, *shader_load_step;
} video_driver_t;
