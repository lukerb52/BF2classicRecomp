/* Display mode: aspect parsing, internal sizes, viewports, live settings and
 * the title's widescreen values (display_mode.c, widescreen.c). */
#undef NDEBUG
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "display_mode.h"

#ifdef _WIN32
#  define SETENV(k, v) _putenv_s((k), (v))
#else
#  define SETENV(k, v) setenv((k), (v), 1)
#endif

/* widescreen.c, linked in with the title's memory faked as one word. */
ptrdiff_t g_xbox_mem_offset;
static uint32_t s_view_ratio_word;
extern uint32_t bf2_widescreen_view_ratio_bits(void);
extern uint32_t bf2_widescreen_hud_scale_bits(void);
extern void bf2_widescreen_init(void);

static void check_aspect(const char *text, uint32_t w, uint32_t h)
{
    Bf2Aspect a = bf2_aspect_parse(text);
    if (a.w != w || a.h != h) {
        fprintf(stderr, "parse \"%s\": %u:%u, want %u:%u\n", text ? text : "(null)",
                (unsigned)a.w, (unsigned)a.h, (unsigned)w, (unsigned)h);
        assert(0);
    }
}

static void check_size(int res, uint32_t aw, uint32_t ah, uint32_t vw, uint32_t vh,
                       uint32_t max_dim, uint32_t w, uint32_t h)
{
    Bf2Aspect a = {aw, ah};
    uint32_t gw = 0, gh = 0;
    bf2_render_size(res, a, vw, vh, max_dim, &gw, &gh);
    if (gw != w || gh != h) {
        fprintf(stderr, "render_size(res %d, %u:%u, view %ux%u): %ux%u, want %ux%u\n",
                res, (unsigned)aw, (unsigned)ah, vw, vh, gw, gh, w, h);
        assert(0);
    }
}

static void check_view(uint32_t aw, uint32_t ah, uint32_t ww, uint32_t wh,
                       int32_t x, int32_t y, int32_t w, int32_t h)
{
    Bf2Aspect a = {aw, ah};
    int32_t gx, gy, gw, gh;
    bf2_fit_viewport(a, ww, wh, &gx, &gy, &gw, &gh);
    if (gx != x || gy != y || gw != w || gh != h) {
        fprintf(stderr, "fit(%u:%u in %ux%u): %d,%d %dx%d, want %d,%d %dx%d\n",
                (unsigned)aw, (unsigned)ah, ww, wh, gx, gy, gw, gh, x, y, w, h);
        assert(0);
    }
}

static uint32_t s_win_w, s_win_h;
static void window_source(uint32_t *w, uint32_t *h)
{
    *w = s_win_w;
    *h = s_win_h;
}

static float word_float(uint32_t u)
{
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

int main(void)
{
    printf("--- Running Display Mode Unit Tests ---\n");

    /* Parsing: ratios as written, older names, and auto for the rest. */
    check_aspect("16:9", 16, 9);
    check_aspect("16/10", 16, 10);
    check_aspect("21:9", 21, 9);
    check_aspect(" 32:9 ", 32, 9);
    check_aspect("4:3", 4, 3);
    check_aspect("3440x1440", 3440, 1440);
    check_aspect("widescreen", 16, 9);
    check_aspect("Ultrawide", 21, 9);
    check_aspect("auto", 0, 0);
    check_aspect("stretch", 0, 0);
    check_aspect("fill", 0, 0);
    check_aspect("", 0, 0);
    check_aspect(NULL, 0, 0);
    check_aspect("16:", 0, 0);
    check_aspect("0:9", 0, 0);
    check_aspect("16:9x", 0, 0);
    printf("  [PASS] aspect parsing\n");

    /* Resolution against the window, reduced, kept within 4:3 .. 4:1. */
    {
        Bf2Aspect a = bf2_aspect_resolve(bf2_aspect_parse("auto"), 1920, 1080);
        assert(a.w == 16 && a.h == 9);
        a = bf2_aspect_resolve(bf2_aspect_parse("auto"), 2560, 1080);
        assert(a.w == 64 && a.h == 27);
        a = bf2_aspect_resolve(bf2_aspect_parse("auto"), 1280, 1024);
        assert(a.w == 4 && a.h == 3);
        a = bf2_aspect_resolve(bf2_aspect_parse("auto"), 0, 0);
        assert(a.w == 16 && a.h == 9);
        a = bf2_aspect_resolve(bf2_aspect_parse("21:9"), 1920, 1080);
        assert(a.w == 7 && a.h == 3);
        a = bf2_aspect_resolve(bf2_aspect_parse("10:1"), 0, 0);
        assert(a.w == 4 && a.h == 1);
        char buf[24];
        bf2_aspect_format(bf2_aspect_parse("21:9"), buf, sizeof buf);
        assert(!strcmp(buf, "21:9"));
        bf2_aspect_format(bf2_aspect_parse("stretch"), buf, sizeof buf);
        assert(!strcmp(buf, "auto"));
    }
    printf("  [PASS] aspect resolution\n");

    /* Internal sizes: the console's frame at 1x, 640s x 360s widened or
     * heightened to the aspect above, the window's pixels at native. */
    check_size(1, 16, 9, 0, 0, 0, 640, 480);
    check_size(1, 21, 9, 0, 0, 0, 640, 480);
    check_size(2, 16, 9, 0, 0, 0, 1280, 720);
    check_size(3, 16, 9, 0, 0, 0, 1920, 1080);
    check_size(4, 16, 9, 0, 0, 0, 2560, 1440);
    check_size(5, 16, 9, 0, 0, 0, 3200, 1800);
    check_size(6, 16, 9, 0, 0, 0, 3840, 2160);
    check_size(8, 16, 9, 0, 0, 0, 5120, 2880);
    check_size(2, 4, 3, 0, 0, 0, 1280, 960);
    check_size(4, 4, 3, 0, 0, 0, 2560, 1920);
    check_size(3, 16, 10, 0, 0, 0, 1920, 1200);
    check_size(4, 16, 10, 0, 0, 0, 2560, 1600);
    check_size(6, 16, 10, 0, 0, 0, 3840, 2400);
    check_size(3, 21, 9, 0, 0, 0, 2520, 1080);
    check_size(4, 21, 9, 0, 0, 0, 3360, 1440);
    check_size(4, 32, 9, 0, 0, 0, 5120, 1440);
    check_size(8, 32, 9, 0, 0, 0, 10240, 2880);
    check_size(8, 32, 9, 0, 0, 8192, 8192, 2304);   /* the driver's limit, aspect kept */
    check_size(0, 16, 9, 3840, 2160, 0, 3840, 2160);
    check_size(0, 43, 18, 3440, 1440, 0, 3440, 1440);
    check_size(0, 16, 9, 0, 0, 0, 1280, 720);        /* window unknown: 2x */
    check_size(0, 16, 9, 320, 180, 0, 853, 480);     /* never below the guest's 640x480 */
    check_size(0, 16, 9, 640, 360, 0, 853, 480);
    check_size(0, 4, 3, 800, 600, 0, 800, 600);
    check_size(9, 16, 9, 0, 0, 0, 5120, 2880);       /* clamped to 8x */
    assert(bf2_res_scale_clamp(-3) == 0 && bf2_res_scale_clamp(12) == 8);
    printf("  [PASS] internal render sizes\n");

    /* Viewports: letterboxed or pillarboxed, the whole window when close. */
    check_view(16, 9, 1920, 1200, 0, 60, 1920, 1080);
    check_view(4, 3, 1920, 1080, 240, 0, 1440, 1080);
    check_view(21, 9, 1920, 1080, 0, 128, 1920, 823);
    check_view(16, 9, 1366, 768, 0, 0, 1366, 768);
    check_view(0, 0, 2560, 1080, 0, 0, 2560, 1080);
    check_view(16, 9, 0, 0, 0, 0, 0, 0);
    printf("  [PASS] viewports\n");

    /* Settings from the environment, then live changes. */
    SETENV("RECOMP_RES_SCALE", "6");
    SETENV("RECOMP_ASPECT", "21:9");
    assert(bf2_display_res_scale() == 6);
    {
        Bf2Aspect a = bf2_display_aspect_setting();
        assert(a.w == 21 && a.h == 9);
        uint32_t gen = bf2_display_generation();
        bf2_display_set(6, "21:9");
        assert(bf2_display_generation() == gen);        /* nothing changed */
        bf2_display_set(0, "auto");
        assert(bf2_display_generation() == gen + 1);
        assert(bf2_display_res_scale() == 0);
        assert(bf2_aspect_is_auto(bf2_display_aspect_setting()));

        Bf2DisplayMode m;
        bf2_display_mode(2560, 1080, 0, &m);
        assert(m.aspect.w == 64 && m.aspect.h == 27);
        assert(m.view_x == 0 && m.view_w == 2560 && m.view_h == 1080);
        assert(m.render_w == 2560 && m.render_h == 1080);
        bf2_display_set(6, "16:9");
        bf2_display_mode(2560, 1080, 0, &m);
        assert(m.view_x == 320 && m.view_w == 1920 && m.view_h == 1080);
        assert(m.render_w == 3840 && m.render_h == 2160);
    }
    printf("  [PASS] settings and modes\n");

    /* The title's values: from the window before the renderer publishes,
     * the published aspect after; 16:9 is the console's own pair. */
    g_xbox_mem_offset = (ptrdiff_t)(uintptr_t)&s_view_ratio_word - (ptrdiff_t)0x00B6BEB8;
    bf2_widescreen_init();
    bf2_display_set(2, "auto");
    s_win_w = 1920;
    s_win_h = 1080;
    bf2_display_set_window_source(window_source);
    assert(bf2_widescreen_view_ratio_bits() == 0x3F100000u);   /* 9/16 */
    assert(bf2_widescreen_hud_scale_bits() == 0x3F400000u);    /* 3/4 */
    s_win_w = 1024;
    s_win_h = 768;
    assert(bf2_widescreen_view_ratio_bits() == 0x3F400000u);   /* 3/4 */
    assert(bf2_widescreen_hud_scale_bits() == 0x3F800000u);    /* 1 */
    {
        Bf2DisplayMode m;
        bf2_display_set(2, "21:9");
        bf2_display_mode(1920, 1080, 0, &m);
        s_view_ratio_word = 0;
        bf2_display_publish(&m);
        /* The renderer init has stored once above, so the ratio is live. */
        assert(word_float(s_view_ratio_word) > 0.4285f && word_float(s_view_ratio_word) < 0.4286f);
        assert(word_float(bf2_widescreen_hud_scale_bits()) > 0.5714f &&
               word_float(bf2_widescreen_hud_scale_bits()) < 0.5715f);
        s_win_w = 800;      /* published wins over the window source now */
        assert(bf2_widescreen_view_ratio_bits() == s_view_ratio_word);
        s_view_ratio_word = 0;
        bf2_display_publish(&m);                 /* same aspect: left alone */
        assert(s_view_ratio_word == 0);
        Bf2DisplayMode cur;
        assert(bf2_display_current(&cur) && cur.render_w == m.render_w);
    }
    printf("  [PASS] title widescreen values\n");

    printf("All Display Mode tests passed!\n");
    return 0;
}
