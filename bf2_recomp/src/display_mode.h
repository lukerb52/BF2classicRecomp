/*
 * display_mode.h - the shape and size of the picture the title renders.
 *
 * The title draws into a 640x480 surface. With the console's widescreen flag
 * set it renders that surface anamorphically for a 16:9 television: the
 * projection and the widescreen-aware HUD are narrowed, and the set stretches
 * the picture back out. Here that stretch is folded into the surface itself,
 * so nothing is stretched after rendering:
 *
 *   - the title is told the aspect it is drawing for -- the chosen ratio, or
 *     the window's own shape with "auto" -- and widescreen.c turns that into
 *     the view ratio and HUD factor the title stores;
 *   - the renderer gives the title's 640x480 surface a host size of that same
 *     shape, so every host pixel is square;
 *   - the presenter shows it at that shape, centred in the window, and 1:1 at
 *     the "native" resolution.
 *
 * Resolution (res_scale): 0 is native (the size the picture occupies in the
 * window, never fewer columns or rows than 640x480), 1 the console's own
 * 640x480, and 2..8 at least 640s x 360s pixels,
 * widened or heightened to the aspect -- 3840x2160 at 6x for 16:9,
 * 2560x1600 at 4x for 16:10, 3360x1440 at 4x for 21:9, 2560x1920 at 4x for 4:3.
 *
 * Shared by both renderers, the settings overlay and the title patch. The
 * settings are atomics, so the overlay can change them from its own thread;
 * the renderer adopts them between frames.
 */
#ifndef BF2_DISPLAY_MODE_H
#define BF2_DISPLAY_MODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BF2_GUEST_WIDTH    = 640,
    BF2_GUEST_HEIGHT   = 480,
    BF2_RES_NATIVE     = 0,     /* the window's own pixels */
    BF2_RES_ORIGINAL   = 1,     /* the console's 640x480 */
    BF2_RES_SCALE_MAX  = 8,     /* 5120x2880 at 16:9 */
    BF2_RENDER_DIM_MAX = 16384  /* D3D11's texture limit; GL asks the driver */
};

/* An aspect ratio as width:height in lowest terms. {0, 0} is "auto". */
typedef struct {
    uint32_t w, h;
} Bf2Aspect;

/* "auto", "16:9", "16:10", "21:9", "32:9", "4:3", any "W:H", "W/H" or "WxH",
 * and the older names ("widescreen", "ultrawide", ...). NULL, empty, unknown
 * text and "stretch" (which now means filling the window undistorted) all
 * give auto. */
Bf2Aspect bf2_aspect_parse(const char *text);
int       bf2_aspect_is_auto(Bf2Aspect a);
/* The aspect the picture has: the chosen one, or the window's for auto (16:9
 * while the window size is unknown). Kept within 4:3 .. 4:1. */
Bf2Aspect bf2_aspect_resolve(Bf2Aspect chosen, uint32_t win_w, uint32_t win_h);
/* Canonical text for a setting, e.g. "auto" or "21:9" (buffer >= 24 bytes). */
void      bf2_aspect_format(Bf2Aspect a, char *out, unsigned cap);

int  bf2_res_scale_clamp(int res_scale);
/* Host size of the title's 640x480 surface. view_w x view_h is the size of
 * the picture in the window (native only); max_dim the largest texture side. */
void bf2_render_size(int res_scale, Bf2Aspect aspect, uint32_t view_w, uint32_t view_h,
                     uint32_t max_dim, uint32_t *out_w, uint32_t *out_h);
/* The largest rectangle of the aspect centred in the window. Within half a
 * percent of the window's own shape it is the whole window. */
void bf2_fit_viewport(Bf2Aspect aspect, uint32_t win_w, uint32_t win_h,
                      int32_t *x, int32_t *y, int32_t *w, int32_t *h);

typedef struct {
    Bf2Aspect aspect;                       /* the picture's shape */
    uint32_t  render_w, render_h;           /* host size of the 640x480 surface */
    int32_t   view_x, view_y, view_w, view_h; /* where it shows in the window */
    uint32_t  win_w, win_h;
    int       res_scale;
} Bf2DisplayMode;

/* Settings. Seeded from RECOMP_RES_SCALE and RECOMP_ASPECT on first use. */
void      bf2_display_set(int res_scale, const char *aspect);
int       bf2_display_res_scale(void);
Bf2Aspect bf2_display_aspect_setting(void);
/* Bumped by every bf2_display_set: a renderer applies a settings change at
 * once, and waits for a window that is being resized to settle. */
uint32_t  bf2_display_generation(void);

/* The mode the current settings ask for in a window of win_w x win_h. */
void bf2_display_mode(uint32_t win_w, uint32_t win_h, uint32_t max_dim, Bf2DisplayMode *out);

/* The renderer's mode in use, published whenever it changes. Read on the
 * render thread (the overlay draws there). */
void bf2_display_publish(const Bf2DisplayMode *mode);
int  bf2_display_current(Bf2DisplayMode *out);

/* The aspect the title is drawing for: the published one, or until the
 * renderer has published, the settings against the window source's size.
 * Any thread. */
Bf2Aspect bf2_display_title_aspect(void);
void bf2_display_set_window_source(void (*query)(uint32_t *w, uint32_t *h));
/* Called on the publishing thread when the published aspect changes. */
void bf2_display_set_title_hook(void (*hook)(Bf2Aspect aspect));

#ifdef __cplusplus
}
#endif

#endif /* BF2_DISPLAY_MODE_H */
