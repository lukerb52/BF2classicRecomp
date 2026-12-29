/*
 * display_mode.c - aspect, internal resolution and viewport (display_mode.h).
 */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif
#include "display_mode.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
static uint32_t atomic_ld(volatile uint32_t *p)
{
    return (uint32_t)InterlockedCompareExchange((volatile LONG *)p, 0, 0);
}
static void atomic_st(volatile uint32_t *p, uint32_t v)
{
    InterlockedExchange((volatile LONG *)p, (LONG)v);
}
static uint32_t atomic_xchg(volatile uint32_t *p, uint32_t v)
{
    return (uint32_t)InterlockedExchange((volatile LONG *)p, (LONG)v);
}
static void atomic_inc(volatile uint32_t *p)
{
    InterlockedIncrement((volatile LONG *)p);
}
#else
static uint32_t atomic_ld(volatile uint32_t *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void atomic_st(volatile uint32_t *p, uint32_t v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }
static uint32_t atomic_xchg(volatile uint32_t *p, uint32_t v)
{
    return __atomic_exchange_n(p, v, __ATOMIC_ACQ_REL);
}
static void atomic_inc(volatile uint32_t *p) { __atomic_add_fetch(p, 1u, __ATOMIC_ACQ_REL); }
#endif

/* ── Aspect ratios ───────────────────────────────────────────────────── */

static uint32_t gcd_u32(uint32_t a, uint32_t b)
{
    while (b) {
        uint32_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static Bf2Aspect reduced(uint32_t w, uint32_t h)
{
    Bf2Aspect a = {w, h};
    uint32_t g = gcd_u32(w, h);
    if (g > 1) {
        a.w /= g;
        a.h /= g;
    }
    return a;
}

/* Either side fits 16 bits, so a ratio packs into one atomic word. */
static Bf2Aspect from_ratio(double w, double h)
{
    Bf2Aspect a = {0, 0};
    double r;
    if (!(w > 0.0) || !(h > 0.0) || !isfinite(w) || !isfinite(h))
        return a;
    if (w == floor(w) && h == floor(h) && w <= 65535.0 && h <= 65535.0) {
        a.w = (uint32_t)w;
        a.h = (uint32_t)h;
        return a;
    }
    r = w / h;
    if (r > 64.0 || r < 1.0 / 64.0)
        return a;
    return reduced((uint32_t)(r * 1000.0 + 0.5), 1000u);
}

static uint32_t pack(Bf2Aspect a)
{
    if (a.w > 0xFFFFu || a.h > 0xFFFFu)
        a = from_ratio((double)a.w, (double)a.h);
    if (a.w > 0xFFFFu || a.h > 0xFFFFu)
        return 0;
    return (a.w << 16) | a.h;
}

static Bf2Aspect unpack(uint32_t v)
{
    Bf2Aspect a = {v >> 16, v & 0xFFFFu};
    if (!a.w || !a.h)
        a.w = a.h = 0;
    return a;
}

int bf2_aspect_is_auto(Bf2Aspect a)
{
    return !a.w || !a.h;
}

static void lowercase_trimmed(const char *text, char *buf, size_t cap)
{
    size_t n = 0;
    while (*text == ' ' || *text == '\t')
        text++;
    for (; text[n] && n + 1 < cap; n++)
        buf[n] = (char)tolower((unsigned char)text[n]);
    buf[n] = 0;
    while (n && (buf[n - 1] == ' ' || buf[n - 1] == '\t' ||
                 buf[n - 1] == '\r' || buf[n - 1] == '\n'))
        buf[--n] = 0;
}

Bf2Aspect bf2_aspect_parse(const char *text)
{
    Bf2Aspect a = {0, 0};
    char buf[32], *end;
    const char *second;
    double w, h;

    if (!text)
        return a;
    lowercase_trimmed(text, buf, sizeof buf);
    if (!strcmp(buf, "widescreen"))
        return reduced(16, 9);
    if (!strcmp(buf, "ultrawide"))
        return (Bf2Aspect){21, 9};
    if (!strcmp(buf, "superultrawide"))
        return (Bf2Aspect){32, 9};
    /* "auto", "stretch", "fill", "native" and anything unreadable: the
     * window's own shape. "stretch" used to stretch a 16:9 picture over the
     * window; drawing for the window's shape fills it without distortion. */
    if (!isdigit((unsigned char)buf[0]))
        return a;
    w = strtod(buf, &end);
    if (end == buf || (*end != ':' && *end != '/' && *end != 'x'))
        return a;
    second = end + 1;
    h = strtod(second, &end);
    if (end == second || *end)
        return a;
    return from_ratio(w, h);
}

Bf2Aspect bf2_aspect_resolve(Bf2Aspect chosen, uint32_t win_w, uint32_t win_h)
{
    Bf2Aspect a = chosen;
    if (bf2_aspect_is_auto(a)) {
        if (win_w && win_h) {
            a.w = win_w;
            a.h = win_h;
        } else {
            a.w = 16;
            a.h = 9;
        }
    }
    /* Narrower than the console's 4:3 is letterboxed at 4:3; wider than
     * 4:1 the title's frustum and HUD factors stop making sense. */
    if ((uint64_t)a.w * 3u < (uint64_t)a.h * 4u) {
        a.w = 4;
        a.h = 3;
    } else if ((uint64_t)a.w > (uint64_t)a.h * 4u) {
        a.w = 4;
        a.h = 1;
    }
    a = reduced(a.w, a.h);
    if (a.w > 0xFFFFu || a.h > 0xFFFFu)
        a = from_ratio((double)a.w, (double)a.h);
    return a;
}

void bf2_aspect_format(Bf2Aspect a, char *out, unsigned cap)
{
    if (!out || !cap)
        return;
    if (bf2_aspect_is_auto(a))
        snprintf(out, cap, "auto");
    else
        snprintf(out, cap, "%u:%u", (unsigned)a.w, (unsigned)a.h);
}

/* ── Sizes ───────────────────────────────────────────────────────────── */

int bf2_res_scale_clamp(int res_scale)
{
    if (res_scale < BF2_RES_NATIVE)
        return BF2_RES_NATIVE;
    if (res_scale > BF2_RES_SCALE_MAX)
        return BF2_RES_SCALE_MAX;
    return res_scale;
}

void bf2_render_size(int res_scale, Bf2Aspect aspect, uint32_t view_w, uint32_t view_h,
                     uint32_t max_dim, uint32_t *out_w, uint32_t *out_h)
{
    Bf2Aspect a = bf2_aspect_resolve(aspect, view_w, view_h);
    double r = (double)a.w / (double)a.h;
    double w, h;
    int s = bf2_res_scale_clamp(res_scale);

    if (!max_dim || max_dim > BF2_RENDER_DIM_MAX)
        max_dim = BF2_RENDER_DIM_MAX;
    if (s == BF2_RES_NATIVE && view_w && view_h) {
        /* The picture's own pixels, but never fewer columns or rows than the
         * title's 640x480 surface has: a small window must not throw away
         * detail the console frame holds. */
        double k;
        w = (double)view_w;
        h = (double)view_h;
        k = fmax((double)BF2_GUEST_WIDTH / w, (double)BF2_GUEST_HEIGHT / h);
        if (k > 1.0) {
            w = floor(w * k + 0.5);
            h = floor(h * k + 0.5);
        }
    } else if (s == BF2_RES_ORIGINAL) {
        w = BF2_GUEST_WIDTH;
        h = BF2_GUEST_HEIGHT;
    } else {
        if (s == BF2_RES_NATIVE)
            s = 2;                      /* window not known yet */
        w = fmax(640.0 * s, floor(360.0 * s * r + 0.5));
        h = fmax(360.0 * s, floor(640.0 * s / r + 0.5));
    }
    if (w > (double)max_dim || h > (double)max_dim) {
        double k = (double)max_dim / fmax(w, h);
        w = floor(w * k);
        h = floor(h * k);
    }
    if (w < 1.0) w = 1.0;
    if (h < 1.0) h = 1.0;
    if (out_w) *out_w = (uint32_t)w;
    if (out_h) *out_h = (uint32_t)h;
}

void bf2_fit_viewport(Bf2Aspect aspect, uint32_t win_w, uint32_t win_h,
                      int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    int32_t vx = 0, vy = 0, vw = (int32_t)win_w, vh = (int32_t)win_h;
    if (win_w && win_h) {
        Bf2Aspect a = bf2_aspect_resolve(aspect, win_w, win_h);
        double target = (double)a.w / (double)a.h;
        double have = (double)win_w / (double)win_h;
        if (fabs(have - target) > target * 0.005) {
            if (have > target) {
                vw = (int32_t)floor((double)win_h * target + 0.5);
                vx = ((int32_t)win_w - vw) / 2;
            } else {
                vh = (int32_t)floor((double)win_w / target + 0.5);
                vy = ((int32_t)win_h - vh) / 2;
            }
        }
        if (vw < 1) vw = 1;
        if (vh < 1) vh = 1;
    }
    if (x) *x = vx;
    if (y) *y = vy;
    if (w) *w = vw;
    if (h) *h = vh;
}

/* ── Settings ────────────────────────────────────────────────────────── */

static volatile uint32_t s_loaded;
static volatile uint32_t s_res_scale = 2;
static volatile uint32_t s_aspect_setting;   /* packed; 0 = auto */
static volatile uint32_t s_generation;

static int parse_res_scale(const char *text)
{
    char buf[16], *end;
    long v;
    if (!text || !*text)
        return 2;
    lowercase_trimmed(text, buf, sizeof buf);
    if (!strcmp(buf, "native") || !strcmp(buf, "auto") || !strcmp(buf, "window"))
        return BF2_RES_NATIVE;
    v = strtol(buf, &end, 10);
    if (end == buf)
        return 2;
    return bf2_res_scale_clamp(v < -1000 ? -1000 : v > 1000 ? 1000 : (int)v);
}

static void load_settings(void)
{
    if (atomic_ld(&s_loaded))
        return;
    /* Two first callers read the same variables and store the same values. */
    atomic_st(&s_res_scale, (uint32_t)parse_res_scale(getenv("RECOMP_RES_SCALE")));
    atomic_st(&s_aspect_setting, pack(bf2_aspect_parse(getenv("RECOMP_ASPECT"))));
    atomic_st(&s_loaded, 1u);
}

void bf2_display_set(int res_scale, const char *aspect)
{
    uint32_t rs = (uint32_t)bf2_res_scale_clamp(res_scale);
    uint32_t as = pack(bf2_aspect_parse(aspect));
    uint32_t old_rs, old_as;
    load_settings();
    old_rs = atomic_xchg(&s_res_scale, rs);
    old_as = atomic_xchg(&s_aspect_setting, as);
    if (old_rs != rs || old_as != as)
        atomic_inc(&s_generation);
}

int bf2_display_res_scale(void)
{
    load_settings();
    return (int)atomic_ld(&s_res_scale);
}

Bf2Aspect bf2_display_aspect_setting(void)
{
    load_settings();
    return unpack(atomic_ld(&s_aspect_setting));
}

uint32_t bf2_display_generation(void)
{
    return atomic_ld(&s_generation);
}

void bf2_display_mode(uint32_t win_w, uint32_t win_h, uint32_t max_dim, Bf2DisplayMode *out)
{
    Bf2DisplayMode m;
    if (!out)
        return;
    memset(&m, 0, sizeof m);
    m.res_scale = bf2_display_res_scale();
    m.win_w = win_w;
    m.win_h = win_h;
    m.aspect = bf2_aspect_resolve(bf2_display_aspect_setting(), win_w, win_h);
    bf2_fit_viewport(m.aspect, win_w, win_h, &m.view_x, &m.view_y, &m.view_w, &m.view_h);
    bf2_render_size(m.res_scale, m.aspect, (uint32_t)m.view_w, (uint32_t)m.view_h,
                    max_dim, &m.render_w, &m.render_h);
    *out = m;
}

/* ── What is in use ──────────────────────────────────────────────────── */

static Bf2DisplayMode s_current;            /* the render thread's */
static volatile uint32_t s_have_current;
static volatile uint32_t s_title_aspect;    /* packed; 0 until published */
static void (*volatile s_title_hook)(Bf2Aspect aspect);
static void (*volatile s_window_query)(uint32_t *w, uint32_t *h);

void bf2_display_publish(const Bf2DisplayMode *mode)
{
    uint32_t packed, prev;
    void (*hook)(Bf2Aspect);
    if (!mode)
        return;
    s_current = *mode;
    atomic_st(&s_have_current, 1u);
    packed = pack(mode->aspect);
    prev = atomic_xchg(&s_title_aspect, packed);
    hook = s_title_hook;
    if (prev != packed && hook)
        hook(mode->aspect);
}

int bf2_display_current(Bf2DisplayMode *out)
{
    if (!atomic_ld(&s_have_current))
        return 0;
    if (out)
        *out = s_current;
    return 1;
}

Bf2Aspect bf2_display_title_aspect(void)
{
    uint32_t packed = atomic_ld(&s_title_aspect);
    uint32_t w = 0, h = 0;
    void (*query)(uint32_t *, uint32_t *);
    if (packed)
        return unpack(packed);
    query = s_window_query;
    if (query)
        query(&w, &h);
    return bf2_aspect_resolve(bf2_display_aspect_setting(), w, h);
}

void bf2_display_set_window_source(void (*query)(uint32_t *w, uint32_t *h))
{
    s_window_query = query;
}

void bf2_display_set_title_hook(void (*hook)(Bf2Aspect aspect))
{
    s_title_hook = hook;
}
