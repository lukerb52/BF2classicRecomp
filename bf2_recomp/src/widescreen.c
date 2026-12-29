/*
 * widescreen.c - the title's widescreen view ratio and HUD factor, for any
 * aspect ratio.
 *
 * With the console's widescreen flag set, the renderer init (sub_002C0A70)
 * stores the picture's height/width ratio, 9/16, at 0x00B6BEB8 (3/4 without
 * the flag), and the HUD transform (sub_002C8C20, every frame) stores 3/4 at
 * 0x004AC520: the factor its widescreen-aware elements are narrowed by, so
 * the television's stretch does not widen them. Everything else the title
 * derives -- the camera's field of view, its screen/world conversions, the
 * HUD layout -- is computed from 0x00B6BEB8 when used.
 *
 * Those stores call in here instead of storing constants (recomp_0038.c), so
 * the title draws for the aspect the host shows its picture at
 * (display_mode.h): 9/16 and 3/4 at 16:9, exactly as on the console; 3/7 and
 * 4/7 at 21:9; 3/4 and 1 at 4:3. When the picture's aspect changes later --
 * the setting, or the window's shape with "auto" -- the view ratio is
 * rewritten in place; the HUD factor follows on its next frame.
 */
#include "display_mode.h"
#include "recomp_types.h"

#include <stdio.h>
#include <string.h>

#define BF2_VIEW_RATIO_VA 0x00B6BEB8u   /* float: picture height / width */

static volatile int s_ratio_stored;

static uint32_t float_bits(double v)
{
    float f = (float)v;
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    return u;
}

static uint32_t view_ratio_bits(Bf2Aspect a)
{
    return float_bits((double)a.h / (double)a.w);
}

/* The renderer init's store of 9/16 (widescreen) or 3/4. */
uint32_t bf2_widescreen_view_ratio_bits(void)
{
    Bf2Aspect a = bf2_display_title_aspect();
    static int logged;
    if (!logged) {
        logged = 1;
        fprintf(stderr, "[WIDESCREEN] title renders for %u:%u (view ratio %.4f, HUD factor %.4f)\n",
                (unsigned)a.w, (unsigned)a.h, (double)a.h / (double)a.w,
                4.0 * (double)a.h / (3.0 * (double)a.w));
    }
    s_ratio_stored = 1;
    return view_ratio_bits(a);
}

/* The HUD transform's store of 3/4 for widescreen-aware elements. */
uint32_t bf2_widescreen_hud_scale_bits(void)
{
    Bf2Aspect a = bf2_display_title_aspect();
    return float_bits(4.0 * (double)a.h / (3.0 * (double)a.w));
}

static void on_title_aspect(Bf2Aspect a)
{
    static unsigned logged;
    /* Before the renderer init the title has not used the ratio, and its own
     * store will read the new aspect. */
    if (!s_ratio_stored)
        return;
    MEM32(BF2_VIEW_RATIO_VA) = view_ratio_bits(a);
    if (logged < 8) {
        logged++;
        fprintf(stderr, "[WIDESCREEN] title now renders for %u:%u\n", (unsigned)a.w, (unsigned)a.h);
    }
}

void bf2_widescreen_init(void)
{
    bf2_display_set_title_hook(on_title_aspect);
}
