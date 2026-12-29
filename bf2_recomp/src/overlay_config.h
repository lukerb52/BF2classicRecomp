#ifndef OVERLAY_CONFIG_H
#define OVERLAY_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include "mkb_binds.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int   res_scale;        /* 1..4 (640x480 to 2560x1920) */
    int   fullscreen;       /* 0 = Windowed, 1 = Borderless Fullscreen, 2 = Maximized */
    int   window_width;     /* 320..7680 */
    int   window_height;    /* 240..4320 */
    char  aspect[16];       /* "16:9", "4:3", "21:9", "32:9" */
    int   vsync;            /* 0 or 1 */
    int   fps_limit;        /* 0, 30, 60, 90, 120, 144, 240 */
    int   cas;              /* 0 or 1 (Contrast Adaptive Sharpening) */
    int   occlusion_fast;   /* 0 = exact GPU occlusion, 1 = conservative fast 60 FPS */
    float mouse_sens;       /* 0.1 .. 10.0 */
    float mouse_sens_x;     /* 0.1 .. 10.0 */
    float mouse_sens_y;     /* 0.1 .. 10.0 */
    float deadzone;         /* 0.0 .. 0.9 */
    int   mouse_smoothing;  /* 0 or 1 */
    int   mouse_invert_y;   /* 0 or 1 */
    int   mouse_full;       /* 8 .. 128 */
    int   show_fps;         /* 0 or 1 */
    int   audio_volume;     /* 0 .. 100 (software APU volume percentage) */
    int   audio_mute;       /* 0 or 1 */
    int   audio_hrtf;       /* 0 or 1 (3D spatial HRTF processing) */
    int   audio_buffer_count; /* 2 .. 16 (host audio buffer depth) */
    char  player_name[32];  /* Network profile callsign */
    char  session_name[32]; /* Hosted LAN/System Link match title */
    int   net_port_base;    /* 0 .. 30000 (multi-instance loopback offset) */
    int   binds[MKB_ACT_COUNT]; /* Customizable gameplay key/mouse binds */
} OverlayConfig;

/* Resolves the canonical bf2_recomp.ini path (matches main.c boot loader). */
void overlay_config_default_path(char *out, size_t cap);

/* Initializes cfg with standard recompilation defaults */
void overlay_config_defaults(OverlayConfig *cfg);

/* Clamps all fields to safe, valid ranges */
void overlay_config_clamp(OverlayConfig *cfg);

/* Loads configuration from ini_path. Returns true if file was read. */
bool overlay_config_load(OverlayConfig *cfg, const char *ini_path);

/* Atomically saves configuration to ini_path using a temporary file. */
bool overlay_config_save(const OverlayConfig *cfg, const char *ini_path);

/* Applies configuration to active environment variables and runtime globals */
void overlay_config_apply_to_runtime(const OverlayConfig *cfg);

#ifdef __cplusplus
}
#endif

#endif /* OVERLAY_CONFIG_H */
