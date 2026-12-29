/*
 * mkb_input.c -- mouse + keyboard as a virtual Xbox gamepad.
 *
 * A hidden window on its own thread registers for Raw Input with
 * RIDEV_INPUTSINK, so mouse deltas and key presses arrive whether or
 * not the game's own window is the one with focus, and no matter which
 * window the runtime happens to present through (the GDI debug window,
 * the FMV window, a D3D11 swap chain -- the input layer should not
 * have to care).
 *
 * The poll side drains the accumulated deltas and turns them into a
 * stick deflection that is proportional to the movement since the last
 * poll: the title integrates deflection over its own frame, so the
 * total rotation comes out proportional to total mouse travel at any
 * frame rate, which is the property mouse aim has to keep.
 *
 * Small movements get a floor of RECOMP_MKB_DZ of full throw, because
 * every console title applies its own dead zone to the stick, and a
 * mouse correction smaller than it would be silently eaten.
 */

/* Raw input needs a modern _WIN32_WINNT; the toolkit's platform header
 * includes windows.h first, so these have to land before anything else. */
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WINVER
#define WINVER 0x0601
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#endif

#include "mkb_input.h"
#include "keyboard.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef _WIN32
#include <limits.h>
#include <strings.h>
#include <time.h>
#endif

extern bool overlay_is_open(void);

static mkb_menu_query_fn s_menu_query = NULL;

void mkb_set_menu_query(mkb_menu_query_fn fn)
{
    s_menu_query = fn;
}

int mkb_is_in_menu(void)
{
    return s_menu_query ? (s_menu_query() != 0) : 0;
}

static double mkb_now_sec(void)
{
#ifdef _WIN32
    static LARGE_INTEGER s_freq = {0};
    LARGE_INTEGER now;
    if (s_freq.QuadPart == 0)
        QueryPerformanceFrequency(&s_freq);
    QueryPerformanceCounter(&now);
    return s_freq.QuadPart > 0 ? (double)now.QuadPart / (double)s_freq.QuadPart : 0.0;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

/* ---- configuration ----------------------------------------------------- */

typedef struct {
    double sens;        /* multiplier on the aim deflection          */
    double sens_x;      /* horizontal sensitivity multiplier         */
    double sens_y;      /* vertical sensitivity multiplier           */
    double dz;          /* assumed game deadzone, 0..1               */
    double acc;         /* aim acceleration exponent, 1 = linear     */
    long   full;        /* mouse counts for full throw, per poll     */
    int    smooth;      /* mouse smoothing filter: 0 = raw, 1 = smooth */
    int    invert_y;    /* invert the vertical aim axis              */
    int    swap_sticks; /* mouse aims with the left stick instead    */
} MkbConfig;

static MkbConfig s_cfg = { 1.0, 1.0, 1.0, 0.18, 1.0, 14, 0, 0, 0 };
static int s_binds[MKB_ACT_COUNT];
static int s_binds_inited = 0;

static void mkb_ensure_binds_init(void)
{
    if (!s_binds_inited) {
        mkb_bindings_defaults(s_binds);
        s_binds_inited = 1;
    }
}

void mkb_apply_bindings(const int binds[MKB_ACT_COUNT])
{
    int i;
    if (!binds)
        return;
    mkb_ensure_binds_init();
    for (i = 0; i < MKB_ACT_COUNT; i++) {
        if (binds[i] > 0)
            s_binds[i] = binds[i];
    }
}

static volatile unsigned char s_vk_down[256];

static int mkb_bind_is_down(int code, LONG btn)
{
    if (code <= 0)
        return 0;
    switch (code) {
    case MKB_BIND_LMB: return (btn & 0x01) != 0;
    case MKB_BIND_RMB: return (btn & 0x02) != 0;
    case MKB_BIND_MMB: return (btn & 0x04) != 0;
    case MKB_BIND_X1:  return (btn & 0x08) != 0;
    case MKB_BIND_X2:  return (btn & 0x10) != 0;
    default:
        return ((unsigned)code < 256 && s_vk_down[code]) != 0;
    }
}

void mkb_apply_live_config(double sens, double sens_x, double sens_y, double dz, int smooth, int invert_y, long full)
{
    if (sens > 0.0 && sens < 100.0) s_cfg.sens = sens;
    if (sens_x > 0.0 && sens_x < 100.0) s_cfg.sens_x = sens_x;
    if (sens_y > 0.0 && sens_y < 100.0) s_cfg.sens_y = sens_y;
    if (dz >= 0.0 && dz < 0.9) s_cfg.dz = dz;
    s_cfg.smooth = smooth != 0;
    s_cfg.invert_y = invert_y != 0;
    if (full > 0 && full < 10000) s_cfg.full = full;
}

/* One "key=value" line; returns 1 when the key was recognised. */
static int mkb_apply_kv(const char *key, const char *val)
{
    double d;
    long   l;

    if (!strcmp(key, "sens")) {
        d = strtod(val, NULL); if (d > 0.0 && d < 100.0) s_cfg.sens = d;
    } else if (!strcmp(key, "sens_x")) {
        d = strtod(val, NULL); if (d > 0.0 && d < 100.0) s_cfg.sens_x = d;
    } else if (!strcmp(key, "sens_y")) {
        d = strtod(val, NULL); if (d > 0.0 && d < 100.0) s_cfg.sens_y = d;
    } else if (!strcmp(key, "smooth") || !strcmp(key, "mouse_smoothing")) {
        s_cfg.smooth = atoi(val) != 0;
    } else if (!strcmp(key, "dz") || !strcmp(key, "deadzone")) {
        d = strtod(val, NULL); if (d >= 0.0 && d < 0.9) s_cfg.dz = d;
    } else if (!strcmp(key, "acc")) {
        d = strtod(val, NULL); if (d > 0.0 && d < 10.0) s_cfg.acc = d;
    } else if (!strcmp(key, "full") || !strcmp(key, "mouse_full")) {
        l = strtol(val, NULL, 0); if (l > 0 && l < 10000) s_cfg.full = l;
    } else if (!strcmp(key, "invert_y") || !strcmp(key, "mouse_invert_y")) {
        s_cfg.invert_y = atoi(val) != 0;
    } else if (!strcmp(key, "swap_sticks")) {
        s_cfg.swap_sticks = atoi(val) != 0;
    } else {
        return 0;
    }
    return 1;
}

static void mkb_load_config(void)
{
    static const char *kv[] = {
        "RECOMP_MKB_SENS",      "sens",
        "RECOMP_MKB_SENS_X",    "sens_x",
        "RECOMP_MKB_SENS_Y",    "sens_y",
        "RECOMP_MKB_SMOOTH",    "smooth",
        "RECOMP_MKB_DZ",        "dz",
        "RECOMP_MKB_DEADZONE",  "dz",
        "RECOMP_MKB_ACC",       "acc",
        "RECOMP_MKB_FULL",      "full",
        "RECOMP_MKB_INVERT_Y",  "invert_y",
        "RECOMP_MKB_SWAP_STICKS", "swap_sticks",
        NULL
    };
#ifdef _WIN32
    char path[MAX_PATH];
#else
    char path[4096];
#endif
    const char *ini;
    FILE *f;
    int i;

    for (i = 0; kv[i]; i += 2) {
        const char *v = getenv(kv[i]);
        if (v && *v)
            mkb_apply_kv(kv[i + 1], v);
    }

    ini = getenv("RECOMP_MKB_INI");
    if (ini && *ini) {
        snprintf(path, sizeof path, "%s", ini);
    } else {
#ifdef _WIN32
        DWORD n = GetModuleFileNameA(NULL, path, sizeof path - 12);
        if (!n || n >= sizeof path - 12)
            return;
        snprintf(path + n, 12, "\\..\\mkb.ini");   /* beside the .exe */
#else
        snprintf(path, sizeof path, "mkb.ini");
#endif
    }
    f = fopen(path, "r");
    if (!f)
        return;
    {
        char line[128];
        while (fgets(line, sizeof line, f)) {
            char *eq = strchr(line, '=');
            char *k, *v;
            if (!eq) continue;
            *eq = 0;
            k = line; v = eq + 1;
            while (*k == ' ' || *k == '\t') k++;
            while (*v == ' ' || *v == '\t') v++;
            k[strcspn(k, " \t\r\n")] = 0;
            v[strcspn(v, " \t\r\n")] = 0;
            if (*k && *v)
                mkb_apply_kv(k, v);
        }
    }
    fclose(f);
}

/* ---- raw input thread -------------------------------------------------- */

/* Accumulators, written by the input thread and drained by the poll.
 * InterlockedExchange is the whole protocol: the input thread adds
 * with InterlockedAdd, the poll takes everything with Exchange(0). */
#ifdef _WIN32
#  define MKB_ATOMIC_ADD(p, v)      InterlockedAdd((p), (v))
#  define MKB_ATOMIC_OR(p, v)       InterlockedOr((p), (v))
#  define MKB_ATOMIC_AND(p, v)      InterlockedAnd((p), (v))
#  define MKB_ATOMIC_XCHG(p, v)     InterlockedExchange((p), (v))
#  define MKB_ATOMIC_LOAD(p)        InterlockedCompareExchange((p), 0, 0)
#  define MKB_ATOMIC_CAS(p, ex, nv) (InterlockedCompareExchange((p), (nv), (ex)) == (ex))
typedef volatile LONG mkb_atomic_t;
#else
#  define MKB_ATOMIC_ADD(p, v)      __atomic_add_fetch((p), (v), __ATOMIC_SEQ_CST)
#  define MKB_ATOMIC_OR(p, v)       __atomic_or_fetch((p), (v), __ATOMIC_SEQ_CST)
#  define MKB_ATOMIC_AND(p, v)      __atomic_and_fetch((p), (v), __ATOMIC_SEQ_CST)
#  define MKB_ATOMIC_XCHG(p, v)     __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#  define MKB_ATOMIC_LOAD(p)        __atomic_load_n((p), __ATOMIC_SEQ_CST)
#  define MKB_ATOMIC_CAS(p, ex, nv) __sync_bool_compare_and_swap((p), (ex), (nv))
typedef volatile long mkb_atomic_t;
#endif

static mkb_atomic_t s_dx, s_dy;
static mkb_atomic_t s_wheel;        /* wheel steps since last poll   */
static mkb_atomic_t s_mouse_btn;    /* 1 L, 2 R, 4 M, 8 X1, 16 X2    */
static volatile unsigned char s_vk_down[256];

static mkb_atomic_t s_active = 1;   /* F9 toggles this               */
static mkb_atomic_t s_thread_up;
static mkb_atomic_t s_has_focus = 1;
static mkb_atomic_t s_direct_aim = 0;

static double s_direct_rem_dx = 0.0;
static double s_direct_rem_dy = 0.0;
static double s_direct_filt_yaw = 0.0;
static double s_direct_filt_pitch = 0.0;

void mkb_set_direct_aim(int enabled)
{
    MKB_ATOMIC_XCHG(&s_direct_aim, enabled ? 1 : 0);
}

int mkb_is_direct_aim(void)
{
    return MKB_ATOMIC_LOAD(&s_direct_aim) != 0;
}

static void mkb_direct_reset_state(void)
{
    s_direct_rem_dx = 0.0;
    s_direct_rem_dy = 0.0;
    s_direct_filt_yaw = 0.0;
    s_direct_filt_pitch = 0.0;
}

static int game_is_foreground(void);

void mkb_feed_mouse_delta(int dx, int dy)
{
    if (dx) MKB_ATOMIC_ADD(&s_dx, dx);
    if (dy) MKB_ATOMIC_ADD(&s_dy, dy);
}

void mkb_feed_mouse_button(int btn_mask, int down)
{
    if (!btn_mask)
        return;
    if (down) MKB_ATOMIC_OR(&s_mouse_btn, btn_mask);
    else      MKB_ATOMIC_AND(&s_mouse_btn, ~btn_mask);
}

void mkb_feed_wheel(int delta)
{
    if (delta) MKB_ATOMIC_ADD(&s_wheel, delta);
}

void mkb_toggle_active(void)
{
    long now = !MKB_ATOMIC_LOAD(&s_active);
    MKB_ATOMIC_XCHG(&s_active, now);
    fprintf(stderr, "  [MKB] %s\n", now ? "captured" : "released (F9)");
    fflush(stderr);
}

void mkb_feed_key(int xbox_vk, int down)
{
    if (xbox_vk == XBOX_VK_F9) {
        if (down && !s_vk_down[XBOX_VK_F9]
            && MKB_ATOMIC_LOAD(&s_has_focus) != 0 && game_is_foreground())
            mkb_toggle_active();
    }
    if (xbox_vk > 0 && xbox_vk < 256)
        s_vk_down[xbox_vk] = down ? 1 : 0;
}

void mkb_keys_clear(void)
{
    memset((void *)s_vk_down, 0, sizeof s_vk_down);
    MKB_ATOMIC_XCHG(&s_dx, 0);
    MKB_ATOMIC_XCHG(&s_dy, 0);
    MKB_ATOMIC_XCHG(&s_wheel, 0);
    MKB_ATOMIC_XCHG(&s_mouse_btn, 0);
    mkb_direct_reset_state();
}

void mkb_feed_focus(int focused)
{
    MKB_ATOMIC_XCHG(&s_has_focus, focused ? 1 : 0);
    if (!focused)
        mkb_keys_clear();
}

int mkb_is_active(void)
{
    return mkb_enabled() && MKB_ATOMIC_LOAD(&s_active) != 0;
}

int mkb_wants_relative_mouse(void)
{
    return mkb_is_active()
        && MKB_ATOMIC_LOAD(&s_has_focus) != 0
        && !overlay_is_open()
        && !mkb_is_in_menu();
}

int mkb_wants_custom_cursor(void)
{
    return mkb_is_active()
        && MKB_ATOMIC_LOAD(&s_has_focus) != 0
        && (overlay_is_open() || mkb_is_in_menu());
}

#ifdef _WIN32
/* F9 is read on the input thread, so the toggle works even while the
 * game is stalled on the poll side. */
#define MKB_TOGGLE_VK  VK_F9

static void mkb_handle_raw(HRAWINPUT h)
{
    BYTE buf[sizeof(RAWINPUT) + 64];
    UINT size = sizeof buf;
    RAWINPUT *ri = (RAWINPUT *)buf;

    if (GetRawInputData(h, RID_INPUT, buf, &size, sizeof(RAWINPUTHEADER))
            == (UINT)-1)
        return;

    if (ri->header.dwType == RIM_TYPEMOUSE) {
        const RAWMOUSE *m = &ri->data.mouse;

        if (!(m->usFlags & MOUSE_MOVE_ABSOLUTE))
            mkb_feed_mouse_delta((int)m->lLastX, (int)m->lLastY);
        if (m->usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN)
            mkb_feed_mouse_button(1, 1);
        if (m->usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP)
            mkb_feed_mouse_button(1, 0);
        if (m->usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN)
            mkb_feed_mouse_button(2, 1);
        if (m->usButtonFlags & RI_MOUSE_RIGHT_BUTTON_UP)
            mkb_feed_mouse_button(2, 0);
        if (m->usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN)
            mkb_feed_mouse_button(4, 1);
        if (m->usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_UP)
            mkb_feed_mouse_button(4, 0);
        if (m->usButtonFlags & RI_MOUSE_BUTTON_4_DOWN)
            mkb_feed_mouse_button(8, 1);
        if (m->usButtonFlags & RI_MOUSE_BUTTON_4_UP)
            mkb_feed_mouse_button(8, 0);
        if (m->usButtonFlags & RI_MOUSE_BUTTON_5_DOWN)
            mkb_feed_mouse_button(16, 1);
        if (m->usButtonFlags & RI_MOUSE_BUTTON_5_UP)
            mkb_feed_mouse_button(16, 0);
        if (m->usButtonFlags & RI_MOUSE_WHEEL) {
            SHORT d = (SHORT)m->usButtonData;
            mkb_feed_wheel((int)(d / WHEEL_DELTA));
        }
    } else if (ri->header.dwType == RIM_TYPEKEYBOARD) {
        const RAWKEYBOARD *k = &ri->data.keyboard;
        UINT vk = k->VKey;
        int down;
        if (vk == 255)
            return;
        down = !(k->Flags & RI_KEY_BREAK);
        if (vk == VK_SHIFT) {
            UINT side = MapVirtualKeyA(k->MakeCode, MAPVK_VSC_TO_VK_EX);
            if (side != VK_LSHIFT && side != VK_RSHIFT)
                side = VK_LSHIFT;
            mkb_feed_key((int)side, down);
            mkb_feed_key(VK_SHIFT, down);
        } else if (vk == VK_CONTROL) {
            UINT side = (k->Flags & RI_KEY_E0) ? VK_RCONTROL : VK_LCONTROL;
            mkb_feed_key((int)side, down);
            mkb_feed_key(VK_CONTROL, down);
        } else if (vk == VK_MENU) {
            UINT side = (k->Flags & RI_KEY_E0) ? VK_RMENU : VK_LMENU;
            mkb_feed_key((int)side, down);
            mkb_feed_key(VK_MENU, down);
        } else {
            mkb_feed_key((int)vk, down);
        }
    }
}

static LRESULT CALLBACK mkb_wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INPUT) {
        mkb_handle_raw((HRAWINPUT)l);
        return 0;
    }
    if (m == WM_CLOSE || m == WM_DESTROY)
        return 0;
    return DefWindowProcA(h, m, w, l);
}

static DWORD WINAPI mkb_thread(LPVOID unused)
{
    WNDCLASSA wc;
    HWND hwnd;
    RAWINPUTDEVICE rid[2];
    MSG msg;

    (void)unused;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc   = mkb_wndproc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.lpszClassName = "XboxRecompMKB";
    RegisterClassA(&wc);
    /* Not visible: it exists to own the WM_INPUT delivery, nothing else. */
    hwnd = CreateWindowExA(0, "XboxRecompMKB", "mkb", WS_OVERLAPPED,
                           0, 0, 0, 0, NULL, NULL,
                           GetModuleHandleA(NULL), NULL);
    if (!hwnd) {
        fprintf(stderr, "  [MKB] window creation failed (%lu)\n",
                (unsigned long)GetLastError());
        return 0;
    }

    memset(rid, 0, sizeof rid);
    rid[0].usUsagePage = 0x01;  rid[0].usUsage = 0x02;  /* mouse     */
    rid[1].usUsagePage = 0x01;  rid[1].usUsage = 0x06;  /* keyboard  */
    rid[0].dwFlags = RIDEV_INPUTSINK;   /* deliver without focus */
    rid[1].dwFlags = RIDEV_INPUTSINK;
    rid[0].hwndTarget = hwnd;
    rid[1].hwndTarget = hwnd;
    if (!RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE))) {
        fprintf(stderr, "  [MKB] RegisterRawInputDevices failed (%lu)\n",
                (unsigned long)GetLastError());
        return 0;
    }

    MKB_ATOMIC_XCHG(&s_thread_up, 1);
    fprintf(stderr, "  [MKB] mouse+keyboard captured (F9 releases; "
            "sens=%.2f dz=%.2f full=%ld direct=%d)\n",
            s_cfg.sens, s_cfg.dz, s_cfg.full, (int)MKB_ATOMIC_LOAD(&s_direct_aim));
    fflush(stderr);

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    MKB_ATOMIC_XCHG(&s_thread_up, 0);
    return 0;
}
#endif /* _WIN32 */

/* ---- poll side --------------------------------------------------------- */

int mkb_enabled(void)
{
    static int on = -1;
    if (on < 0) {
        /* Opt-in, like RECOMP_KEYBOARD: a keyboard silently acting as
         * player 1 is surprising when a real pad is what you meant to use.
         * RECOMP_MKB=1 turns the layer on. */
        const char *v = getenv("RECOMP_MKB");
        on = v && *v && *v != '0';
        if (on) {
            mkb_load_config();
#ifdef _WIN32
            if (MKB_ATOMIC_LOAD(&s_thread_up) == 0) {
                static mkb_atomic_t started = 0;
                if (MKB_ATOMIC_CAS(&started, 0, 1))
                    CloseHandle(CreateThread(NULL, 0, mkb_thread,
                                             NULL, 0, NULL));
            }
#else
            MKB_ATOMIC_XCHG(&s_thread_up, 1);
            fprintf(stderr, "  [MKB] mouse+keyboard SDL2 capture active (F9 releases; "
                    "sens=%.2f dz=%.2f full=%ld)\n",
                    s_cfg.sens, s_cfg.dz, s_cfg.full);
            fflush(stderr);
#endif
        }
    }
    return on;
}

#ifdef _WIN32
/* The recompiled game's process is the foreground one. Raw input with
 * INPUTSINK keeps arriving while the user is in another app, and the
 * mouse must go on behaving normally there. */
static int game_is_foreground(void)
{
    DWORD pid = 0;
    HWND fg = GetForegroundWindow();
    if (!fg)
        return 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}
#else
static int game_is_foreground(void)
{
    return MKB_ATOMIC_LOAD(&s_has_focus) != 0;
}
#endif

/* Radial deadzone compensation: an input radius in [0..1] comes out as
 * [dz..1], so the smallest mouse correction still clears the title's
 * own deadzone, and the response stays linear above it.
 *
 * Sensitivity scales the input deflection BEFORE deadzone mapping so low
 * sensitivity still clears the deadzone floor without dropping micro-moves,
 * and high sensitivity never inflates the deadzone itself. Direction is
 * normalized by the unclamped vector length so diagonals stay isotropic. */
void mkb_aim_compute(double ax, double ay, double sens, double dz, double acc,
                     SHORT *out_x, SHORT *out_y)
{
    double dir_r, r, curve, len, fx, fy;
    long vx, vy;

    ax *= sens;
    ay *= sens;
    dir_r = sqrt(ax * ax + ay * ay);
    if (dir_r <= 0.00001) {
        *out_x = 0;
        *out_y = 0;
        return;
    }
    r = dir_r > 1.0 ? 1.0 : dir_r;
    curve = (acc == 1.0) ? r : pow(r, acc);
    len = dz + (1.0 - dz) * curve;
    if (len > 1.0) len = 1.0;

    fx = (ax / dir_r) * len;
    fy = (ay / dir_r) * len;

    vx = (long)(fx * 32767.0);
    vy = (long)(fy * 32767.0);
    *out_x = (SHORT)(vx > 32767 ? 32767 : vx < -32768 ? -32768 : vx);
    *out_y = (SHORT)(vy > 32767 ? 32767 : vy < -32768 ? -32768 : vy);
}

#define MKB_DIRECT_BASE_GAIN 0.000045
#define MKB_DIRECT_MAX_AXIS  15.95
#define MKB_DIRECT_MAX_REM   10000.0

static double mkb_clamp_d(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void mkb_direct_aim_compute(double dx, double dy, double dt_sec,
                            double sens, double sens_x, double sens_y,
                            int invert_y, long full,
                            float *out_yaw, float *out_pitch,
                            double *io_rem_dx, double *io_rem_dy)
{
    double rem_x = io_rem_dx ? *io_rem_dx : 0.0;
    double rem_y = io_rem_dy ? *io_rem_dy : 0.0;
    double total_dx = dx + rem_x;
    double total_dy = dy + rem_y;
    double dt_eff, full_scale, gain_x, gain_y, sign_y;
    double raw_yaw, raw_pitch, clamped_yaw, clamped_pitch;

    if (!out_yaw || !out_pitch)
        return;

    if (dt_sec <= 0.00025) {
        *out_yaw = 0.0f;
        *out_pitch = 0.0f;
        if (io_rem_dx) *io_rem_dx = mkb_clamp_d(total_dx, -MKB_DIRECT_MAX_REM, MKB_DIRECT_MAX_REM);
        if (io_rem_dy) *io_rem_dy = mkb_clamp_d(total_dy, -MKB_DIRECT_MAX_REM, MKB_DIRECT_MAX_REM);
        return;
    }

    dt_eff = dt_sec > 0.1 ? 0.1 : dt_sec;
    full_scale = (full > 0) ? (14.0 / (double)full) : 1.0;
    gain_x = MKB_DIRECT_BASE_GAIN * full_scale * sens * sens_x;
    gain_y = MKB_DIRECT_BASE_GAIN * full_scale * sens * sens_y;
    sign_y = invert_y ? 1.0 : -1.0;

    raw_yaw = (total_dx * gain_x) / dt_eff;
    raw_pitch = (total_dy * sign_y * gain_y) / dt_eff;

    clamped_yaw = mkb_clamp_d(raw_yaw, -MKB_DIRECT_MAX_AXIS, MKB_DIRECT_MAX_AXIS);
    clamped_pitch = mkb_clamp_d(raw_pitch, -MKB_DIRECT_MAX_AXIS, MKB_DIRECT_MAX_AXIS);

    if (io_rem_dx) {
        if (raw_yaw != clamped_yaw && gain_x > 1e-12)
            *io_rem_dx = mkb_clamp_d(((raw_yaw - clamped_yaw) * dt_eff) / gain_x,
                                     -MKB_DIRECT_MAX_REM, MKB_DIRECT_MAX_REM);
        else
            *io_rem_dx = 0.0;
    }
    if (io_rem_dy) {
        if (raw_pitch != clamped_pitch && gain_y > 1e-12)
            *io_rem_dy = mkb_clamp_d(((raw_pitch - clamped_pitch) * dt_eff) / (sign_y * gain_y),
                                     -MKB_DIRECT_MAX_REM, MKB_DIRECT_MAX_REM);
        else
            *io_rem_dy = 0.0;
    }

    *out_yaw = (float)clamped_yaw;
    *out_pitch = (float)clamped_pitch;
}

int mkb_consume_direct_aim(double dt_sec, float *out_yaw, float *out_pitch)
{
    LONG dx, dy;
    float yaw = 0.0f, pitch = 0.0f;

    if (out_yaw) *out_yaw = 0.0f;
    if (out_pitch) *out_pitch = 0.0f;

    if (!mkb_is_direct_aim() || !mkb_enabled()
        || !MKB_ATOMIC_LOAD(&s_thread_up)
        || !MKB_ATOMIC_LOAD(&s_active)
        || !game_is_foreground()
        || overlay_is_open()
        || mkb_is_in_menu()) {
        mkb_direct_reset_state();
        if (mkb_is_direct_aim()) {
            MKB_ATOMIC_XCHG(&s_dx, 0);
            MKB_ATOMIC_XCHG(&s_dy, 0);
        }
        return 0;
    }

    if (dt_sec <= 0.00025)
        return 1;

    dx = MKB_ATOMIC_XCHG(&s_dx, 0);
    dy = MKB_ATOMIC_XCHG(&s_dy, 0);

    mkb_direct_aim_compute((double)dx, (double)dy, dt_sec,
                           s_cfg.sens, s_cfg.sens_x, s_cfg.sens_y,
                           s_cfg.invert_y, s_cfg.full,
                           &yaw, &pitch,
                           &s_direct_rem_dx, &s_direct_rem_dy);

    if (s_cfg.smooth) {
        double alpha = 0.65;
        s_direct_filt_yaw = s_direct_filt_yaw * (1.0 - alpha) + (double)yaw * alpha;
        s_direct_filt_pitch = s_direct_filt_pitch * (1.0 - alpha) + (double)pitch * alpha;
        if (fabs(s_direct_filt_yaw) < 1e-4) s_direct_filt_yaw = 0.0;
        if (fabs(s_direct_filt_pitch) < 1e-4) s_direct_filt_pitch = 0.0;
        yaw = (float)s_direct_filt_yaw;
        pitch = (float)s_direct_filt_pitch;
    } else {
        s_direct_filt_yaw = 0.0;
        s_direct_filt_pitch = 0.0;
    }

    if (out_yaw) *out_yaw = yaw;
    if (out_pitch) *out_pitch = pitch;
    return 1;
}

#define MK_VK(k)  ((unsigned)(k) < 256 && s_vk_down[(k)])

int mkb_merge(DWORD dwPort, XBOX_INPUT_STATE *pState)
{
    SHORT aim_x = 0, aim_y = 0, mov_x = 0, mov_y = 0;
    WORD b = 0;
    BYTE analog[8];
    LONG dx = 0, dy = 0, wheel, btn;
    int any = 0, i, in_menu, direct;
    double now;
    static DWORD packet;
    static int s_last_in_menu = -1;
    static int s_debug_on = -1;
    static int s_wheel_dir = 0;
    static double s_wheel_until_sec = 0.0;
    static double s_filt_ax = 0.0, s_filt_ay = 0.0;
    static int s_had_movement = 0;
    static struct { double t; int dx, dy; } s_aim_hist[64];
    static int s_aim_head = 0, s_aim_count = 0;
    mkb_ensure_binds_init();

    if (!pState || dwPort != 0 || !mkb_enabled())
        return 0;
    if (!MKB_ATOMIC_LOAD(&s_thread_up))
        return 0;

    if (!MKB_ATOMIC_LOAD(&s_active))
        return 0;

    /* Foreground gate: while the user is elsewhere the mouse belongs to
     * whoever has it, and the game should read a pad at rest. */
    if (!game_is_foreground()) {
        MKB_ATOMIC_XCHG(&s_dx, 0);
        MKB_ATOMIC_XCHG(&s_dy, 0);
        MKB_ATOMIC_XCHG(&s_wheel, 0);
        MKB_ATOMIC_XCHG(&s_mouse_btn, 0);
        s_filt_ax = 0.0;
        s_filt_ay = 0.0;
        s_aim_count = 0;
        mkb_direct_reset_state();
        return 0;
    }

    /* Overlay gate: when in-game overlay menu is active, free cursor and mute input */
    if (overlay_is_open()) {
        MKB_ATOMIC_XCHG(&s_dx, 0);
        MKB_ATOMIC_XCHG(&s_dy, 0);
        MKB_ATOMIC_XCHG(&s_wheel, 0);
        MKB_ATOMIC_XCHG(&s_mouse_btn, 0);
        s_filt_ax = 0.0;
        s_filt_ay = 0.0;
        s_aim_count = 0;
        mkb_direct_reset_state();
        return 0;
    }

    in_menu = mkb_is_in_menu();
    direct = mkb_is_direct_aim();
    if (s_debug_on < 0) {
        const char *dbg = getenv("RECOMP_MKB_DEBUG");
        s_debug_on = (dbg && *dbg && *dbg != '0');
    }
    if (s_debug_on && in_menu != s_last_in_menu) {
        fprintf(stderr, "  [MKB] mode -> %s\n", in_menu ? "MENU" : "GAMEPLAY");
        fflush(stderr);
    }
    s_last_in_menu = in_menu;

    now   = mkb_now_sec();
    if (in_menu || !direct) {
        dx = MKB_ATOMIC_XCHG(&s_dx, 0);
        dy = MKB_ATOMIC_XCHG(&s_dy, 0);
    }
    wheel = MKB_ATOMIC_XCHG(&s_wheel, 0);
    btn   = MKB_ATOMIC_LOAD(&s_mouse_btn);

    if (wheel != 0) {
        s_wheel_dir = (wheel > 0) ? 1 : -1;
        s_wheel_until_sec = now + 0.055;
    }

    memset(analog, 0, sizeof analog);

    /* ---- keyboard: WASD movement ---- */
    {
        int mx = 0, my = 0;
        if (MK_VK('W')) my += 1;
        if (MK_VK('S')) my -= 1;
        if (MK_VK('A')) mx -= 1;
        if (MK_VK('D')) mx += 1;
        if (mx && my) {
            mov_x = (SHORT)(mx > 0 ? 23170 : -23170);
            mov_y = (SHORT)(my > 0 ? 23170 : -23170);
        } else if (mx) {
            mov_x = (SHORT)(mx > 0 ? 32767 : -32768);
        } else if (my) {
            mov_y = (SHORT)(my > 0 ? 32767 : -32768);
        }
    }

    if (in_menu) {
        /* Menu mode: raw deltas stay discarded while the custom cursor moves
         * in client coordinates. Mouse clicks act as native Accept/Back. */
        dx = 0;
        dy = 0;
        aim_x = 0;
        aim_y = 0;
        s_aim_count = 0;
        s_filt_ax = 0.0;
        s_filt_ay = 0.0;
        mkb_direct_reset_state();

        if (btn & 0x01) analog[XBOX_BUTTON_A]        = 255;  /* Left Click: Accept/Select */
        if (btn & 0x02) analog[XBOX_BUTTON_B]        = 255;  /* Right Click: Back/Cancel  */
        if (btn & 0x04) analog[XBOX_BUTTON_Y]        = 255;  /* Middle Click              */
        if (btn & 0x08) analog[XBOX_BUTTON_LTRIGGER] = 255;  /* Mouse 4: Prev tab/page    */
        if (btn & 0x10) analog[XBOX_BUTTON_RTRIGGER] = 255;  /* Mouse 5: Next tab/page    */

        if (now < s_wheel_until_sec) {
            if (s_wheel_dir > 0)      b |= XBOX_GAMEPAD_DPAD_UP;
            else if (s_wheel_dir < 0) b |= XBOX_GAMEPAD_DPAD_DOWN;
        }
        if (MK_VK(XBOX_VK_ESCAPE)) analog[XBOX_BUTTON_B] = 255; /* Esc = Back/Unpause */
        if (MK_VK(XBOX_VK_RETURN)) b |= XBOX_GAMEPAD_START;     /* Enter = Start      */
        if (MK_VK(XBOX_VK_SPACE))  analog[XBOX_BUTTON_A] = 255;
        if (MK_VK('Z'))            analog[XBOX_BUTTON_A] = 255;
        if (MK_VK(XBOX_VK_BACK))   analog[XBOX_BUTTON_B] = 255;
        if (MK_VK('X'))            analog[XBOX_BUTTON_B] = 255;
    } else {
        if (direct) {
            /* Direct mouse look drains raw deltas inside BF2's simulation tick
             * (sub_0025A530 -> bf2_mkb_apply_direct_look). Keep virtual stick at zero. */
            aim_x = 0;
            aim_y = 0;
            s_aim_count = 0;
            s_filt_ax = 0.0;
            s_filt_ay = 0.0;
        } else {
            /* Gameplay mode: 18 ms sliding-window velocity integrator so the 4 ms
             * OHCI poll always delivers smooth, continuous deflection without
             * dropping mouse motion between game frames. */
            int sum_dx = 0, sum_dy = 0, k, kept = 0;

            if (dx || dy) {
                if (s_aim_count == 64) {
                    /* Overwrite oldest entry */
                    s_aim_hist[s_aim_head].t  = now;
                    s_aim_hist[s_aim_head].dx = (int)dx;
                    s_aim_hist[s_aim_head].dy = (int)dy;
                    s_aim_head = (s_aim_head + 1) & 63;
                } else {
                    int slot = (s_aim_head + s_aim_count) & 63;
                    s_aim_hist[slot].t  = now;
                    s_aim_hist[slot].dx = (int)dx;
                    s_aim_hist[slot].dy = (int)dy;
                    s_aim_count++;
                }
            }

            for (k = 0; k < s_aim_count; k++) {
                int idx = (s_aim_head + k) & 63;
                if ((now - s_aim_hist[idx].t) <= 0.018) {
                    sum_dx += s_aim_hist[idx].dx;
                    sum_dy += s_aim_hist[idx].dy;
                    if (kept != k) {
                        int dst = (s_aim_head + kept) & 63;
                        s_aim_hist[dst] = s_aim_hist[idx];
                    }
                    kept++;
                }
            }
            s_aim_count = kept;

            if (sum_dx || sum_dy) {
                double ax = ((double)sum_dx / (double)s_cfg.full) * s_cfg.sens_x;
                double ay = -((double)sum_dy / (double)s_cfg.full) * s_cfg.sens_y;
                if (s_cfg.invert_y) ay = -ay;
                if (s_cfg.smooth) {
                    double alpha = 0.65;
                    s_filt_ax = s_filt_ax * (1.0 - alpha) + ax * alpha;
                    s_filt_ay = s_filt_ay * (1.0 - alpha) + ay * alpha;
                    ax = s_filt_ax;
                    ay = s_filt_ay;
                }
                mkb_aim_compute(ax, ay, s_cfg.sens, s_cfg.dz, s_cfg.acc, &aim_x, &aim_y);
            } else {
                s_filt_ax = 0.0;
                s_filt_ay = 0.0;
                aim_x = 0;
                aim_y = 0;
            }
        }

        /* Rebindable Battlefront II Xbox controls:
         *   RTrigger = Primary Fire (default LMB)
         *   RThumb   = Zoom / ADS (default RMB)
         *   LTrigger = Secondary Fire / Grenade (default Q, alt G / Mouse4)
         *   A        = Jump (default SPACE)
         *   LThumb   = Sprint (default LSHIFT)
         *   B        = Crouch / Roll (default LCTRL, alt C / LALT)
         *   X        = Reload (default R)
         *   Y        = Enter Vehicle / Interact (default E)
         *   White    = Switch Primary Weapon (default 1, alt 2 / Wheel Up)
         *   Black    = Switch Secondary Weapon (default F, alt 3 / 4 / Mouse5 / Wheel Down)
         *   Back     = Scoreboard / Map (default TAB, alt M) */
        if (mkb_bind_is_down(s_binds[MKB_ACT_FIRE], btn))
            analog[XBOX_BUTTON_RTRIGGER] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_ZOOM], btn))
            b |= XBOX_GAMEPAD_RIGHT_THUMB;
        if (mkb_bind_is_down(s_binds[MKB_ACT_SEC_FIRE], btn) || MK_VK('G') || (btn & 0x08))
            analog[XBOX_BUTTON_LTRIGGER] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_JUMP], btn))
            analog[XBOX_BUTTON_A] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_SPRINT], btn))
            b |= XBOX_GAMEPAD_LEFT_THUMB;
        if (mkb_bind_is_down(s_binds[MKB_ACT_CROUCH], btn) || MK_VK('C') || MK_VK(XBOX_VK_LMENU))
            analog[XBOX_BUTTON_B] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_RELOAD], btn) ||
            mkb_bind_is_down(s_binds[MKB_ACT_LOCK_ON], btn))
            analog[XBOX_BUTTON_X] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_INTERACT], btn))
            analog[XBOX_BUTTON_Y] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_SWITCH_PRIMARY], btn) || MK_VK('2') ||
            (now < s_wheel_until_sec && s_wheel_dir > 0))
            analog[XBOX_BUTTON_WHITE] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_SWITCH_SECONDARY], btn) || MK_VK('3') || MK_VK('4') ||
            (btn & 0x10) || (now < s_wheel_until_sec && s_wheel_dir < 0))
            analog[XBOX_BUTTON_BLACK] = 255;
        if (mkb_bind_is_down(s_binds[MKB_ACT_SCOREBOARD], btn) || MK_VK('M'))
            b |= XBOX_GAMEPAD_BACK;

        if (MK_VK(XBOX_VK_RETURN)) b |= XBOX_GAMEPAD_START;
        if (MK_VK(XBOX_VK_ESCAPE)) b |= XBOX_GAMEPAD_START;
    }

    /* ---- common navigation keys ---- */
    if (MK_VK('T'))              b |= XBOX_GAMEPAD_DPAD_UP;
    if (MK_VK(XBOX_VK_UP))       b |= XBOX_GAMEPAD_DPAD_UP;
    if (MK_VK(XBOX_VK_DOWN))     b |= XBOX_GAMEPAD_DPAD_DOWN;
    if (MK_VK(XBOX_VK_LEFT))     b |= XBOX_GAMEPAD_DPAD_LEFT;
    if (MK_VK(XBOX_VK_RIGHT))    b |= XBOX_GAMEPAD_DPAD_RIGHT;

    /* ---- merge on top of whatever the host pad produced ---- */
    if (b)        { pState->Gamepad.wButtons |= b; any = 1; }
    for (i = 0; i < 8; i++) {
        if (analog[i]) {
            if (analog[i] > pState->Gamepad.bAnalogButtons[i])
                pState->Gamepad.bAnalogButtons[i] = analog[i];
            any = 1;
        }
    }
    if (aim_x || aim_y) {
        if (s_cfg.swap_sticks) {
            pState->Gamepad.sThumbLX = aim_x;
            pState->Gamepad.sThumbLY = aim_y;
        } else {
            pState->Gamepad.sThumbRX = aim_x;
            pState->Gamepad.sThumbRY = aim_y;
        }
        any = 1;
    }
    if (mov_x || mov_y) {
        if (s_cfg.swap_sticks) {
            pState->Gamepad.sThumbRX = mov_x;
            pState->Gamepad.sThumbRY = mov_y;
        } else {
            pState->Gamepad.sThumbLX = mov_x;
            pState->Gamepad.sThumbLY = mov_y;
        }
        any = 1;
    }

    /* Edge detection: a title polling for changes ignores a state whose
     * packet number did not move. When motion stops, bump packet once more
     * so the title sees the sticks return to center. */
    if (any || s_had_movement) {
        pState->dwPacketNumber = ++packet;
        s_had_movement = (aim_x != 0 || aim_y != 0 || mov_x != 0 || mov_y != 0);
    }
    return any;
}
