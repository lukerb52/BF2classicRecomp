#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#include "../src/overlay_menu.h"
#include "../src/xnet_hle.h"

#ifndef _WIN32
void xbox_FramebufferWindowLockOverlay(void) {}
void xbox_FramebufferWindowUnlockOverlay(void) {}
#endif

void xbox_InputKeysClear(void) {}
static int s_test_wants_custom_cursor = 0;
int mkb_wants_custom_cursor(void) { return s_test_wants_custom_cursor; }
void mkb_apply_live_config(double sens, double sens_x, double sens_y, double dz, int smooth, int invert_y, long full)
{
    (void)sens; (void)sens_x; (void)sens_y; (void)dz; (void)smooth; (void)invert_y; (void)full;
}
static int s_test_applied_binds[MKB_ACT_COUNT];
void mkb_apply_bindings(const int binds[MKB_ACT_COUNT])
{
    if (binds) memcpy(s_test_applied_binds, binds, sizeof(s_test_applied_binds));
}
void xbox_apu_set_volume(int percent) { (void)percent; }
void xbox_apu_set_muted(int muted) { (void)muted; }
void xbox_apu_set_hrtf(int enabled) { (void)enabled; }
void gpu_world_set_occlusion_conservative(int enabled) { (void)enabled; }
void gpu_world_apply_present_config(const char *aspect, int cas, int vsync, int show_fps, int fps_limit)
{
    (void)aspect; (void)cas; (void)vsync; (void)show_fps; (void)fps_limit;
}
int xnet_hle_has_active_sockets(void) { return 0; }
void gpu_world_get_frame_history(float *out_ms, int max_count, int *out_count)
{
    (void)out_ms; (void)max_count;
    if (out_count) *out_count = 0;
}
void gpu_world_get_adapter_name(char *out, size_t cap)
{
    if (out && cap) { strncpy(out, "Test GPU", cap - 1); out[cap - 1] = '\0'; }
}
#ifdef _WIN32
void xbox_FramebufferWindowApplyDisplay(int mode, int client_w, int client_h)
{
    (void)mode; (void)client_w; (void)client_h;
}
int xbox_FramebufferWindowGetMode(void) { return 0; }
#endif
void gpu_world_get_telemetry(double *fps, double *ms, uint32_t *rs, uint32_t *d, uint64_t *tot)
{
    if (fps) *fps = 60.0;
    if (ms) *ms = 16.6;
    if (rs) *rs = 2;
    if (d) *d = 100;
    if (tot) *tot = 1000;
}
void xnet_hle_get_status(XNetHleStatus *out)
{
    if (out) memset(out, 0, sizeof(*out));
}

int main(void)
{
    printf("--- Running Overlay Widgets & Navigation State Machine Unit Tests ---\n");

    /* 1. Initial State & Toggle */
    assert(!overlay_is_open());
    overlay_toggle();
    assert(overlay_is_open());
    printf("  [PASS] overlay_toggle\n");

    /* 2. Tab Navigation (Display -> Controls -> Keybinds -> Audio/Sys -> Network -> Display) */
    overlay_next_tab(); // Display -> Controls
    overlay_next_tab(); // Controls -> Keybinds
    overlay_next_tab(); // Keybinds -> Telemetry
    overlay_next_tab(); // Telemetry -> Network
    overlay_next_tab(); // Network -> Display
    overlay_prev_tab(); // Display -> Network
    overlay_next_tab(); // Network -> Display
    printf("  [PASS] overlay tab switching\n");

    /* 3. Row Navigation & Value Adjustment */
    OverlayConfig *cfg = overlay_get_config();
    assert(cfg != NULL);

    // In Display Tab, Row 0 is Resolution Scale (1..4)
    cfg->res_scale = 2;
    overlay_adjust_value(1);
    assert(cfg->res_scale == 3);
    overlay_adjust_value(-1);
    assert(cfg->res_scale == 2);
    // Row 1 is Display Mode (0=Windowed, 1=Borderless Fullscreen, 2=Maximized)
    overlay_navigate(1);
    cfg->fullscreen = 0;
    overlay_adjust_value(1);
    assert(cfg->fullscreen == 1);
    overlay_adjust_value(1);
    assert(cfg->fullscreen == 2);
    // Row 2 is Window Size preset (sets fullscreen back to 0)
    overlay_navigate(1);
    cfg->window_width = 1280;
    cfg->window_height = 720;
    overlay_adjust_value(1);
    assert(cfg->window_width == 1366 && cfg->window_height == 768 && cfg->fullscreen == 0);
    overlay_adjust_value(-1);
    assert(cfg->window_width == 1280 && cfg->window_height == 720);
    // Navigate to Row 7: Occlusion Culling (Exact / Fast 60 FPS)
    overlay_navigate(5);
    cfg->occlusion_fast = 0;
    overlay_adjust_value(1);
    assert(cfg->occlusion_fast == 1);
    overlay_adjust_value(1);
    assert(cfg->occlusion_fast == 0);
    printf("  [PASS] overlay_adjust_value on Display tab\n");

    // Switch to Controls Tab
    overlay_next_tab();
    // Row 0 is Mouse Sensitivity (0.1..5.0)
    cfg->mouse_sens = 1.5f;
    overlay_adjust_value(1); // +0.1f
    assert(fabsf(cfg->mouse_sens - 1.6f) < 0.01f);
    overlay_adjust_value(-2); // -0.2f
    assert(fabsf(cfg->mouse_sens - 1.4f) < 0.01f);
    printf("  [PASS] overlay_adjust_value on Controls tab\n");

    // Switch to Keybinds Tab and test live rebind + ESC cancel
    overlay_next_tab();
    assert(!overlay_is_capturing_bind());
    overlay_navigate(1); // Row 1 = MKB_ACT_ZOOM
    overlay_activate();
    assert(overlay_is_capturing_bind());
    assert(overlay_on_bind_input(MKB_BIND_X2));
    assert(!overlay_is_capturing_bind());
    assert(cfg->binds[MKB_ACT_ZOOM] == MKB_BIND_X2);
    assert(s_test_applied_binds[MKB_ACT_ZOOM] == MKB_BIND_X2);
    // Cancel rebind with 0 (ESC)
    overlay_activate();
    assert(overlay_is_capturing_bind());
    assert(overlay_on_bind_input(0));
    assert(!overlay_is_capturing_bind());
    assert(cfg->binds[MKB_ACT_ZOOM] == MKB_BIND_X2);
    printf("  [PASS] overlay keybinds capture, live rebind, and ESC cancel\n");

    // Switch to Audio / Sys Tab: Row 0 volume, Row 1 mute, Row 2 HRTF, Row 3 buffer depth
    overlay_next_tab();
    cfg->audio_volume = 80;
    overlay_adjust_value(-1); // -5%
    assert(cfg->audio_volume == 75);
    overlay_navigate(1);
    cfg->audio_mute = 0;
    overlay_adjust_value(1);
    assert(cfg->audio_mute == 1);
    overlay_navigate(1);
    cfg->audio_hrtf = 1;
    overlay_adjust_value(1);
    assert(cfg->audio_hrtf == 0);
    overlay_navigate(1);
    cfg->audio_buffer_count = 8;
    overlay_adjust_value(1);
    assert(cfg->audio_buffer_count == 12);
    printf("  [PASS] overlay_adjust_value on Audio/Sys tab\n");

    // Switch to Network Tab: Row 0 loopback port offset
    overlay_next_tab();
    cfg->net_port_base = 0;
    overlay_adjust_value(1);
    assert(cfg->net_port_base == 1000);
    printf("  [PASS] overlay_adjust_value on Network tab\n");

    /* 4. Mouse click hit-testing & Reset Defaults button */
    overlay_on_mouse_click(300 + 250, 140 + 440 - 30, true); // Click [ RESET DEFAULTS ]
    overlay_on_mouse_click(300 + 250, 140 + 440 - 30, false);
    assert(cfg->audio_volume == 100 && cfg->net_port_base == 0);
    // Click on Tab 0 (Display) at (mx + 50, my + 45) -> (300 + 50, 140 + 45) = (350, 185)
    overlay_on_mouse_click(350, 185, true);
    overlay_on_mouse_click(350, 185, false);

    // Click [CLOSE (ESC)] button at (mx + mw - 80, my + mh - 30) = (300 + 680 - 80, 140 + 440 - 30) = (900, 550)
    overlay_on_mouse_click(900, 550, true);
    overlay_on_mouse_click(900, 550, false);
    assert(!overlay_is_open());
    printf("  [PASS] overlay_on_mouse_click close\n");

    /* 5. Custom cursor visibility gating */
    s_test_wants_custom_cursor = 0;
    overlay_set_mouse_in_window(true);
    assert(!overlay_cursor_visible());
    s_test_wants_custom_cursor = 1;
    assert(overlay_cursor_visible());
    overlay_set_mouse_in_window(false);
    assert(!overlay_cursor_visible());
    overlay_set_mouse_in_window(true);
    overlay_set_mouse_button(true);
    overlay_set_mouse_button(false);
    assert(overlay_cursor_visible());
    printf("  [PASS] overlay_cursor_visible & mouse state helpers\n");

    printf("All Overlay Widgets & Navigation tests passed!\n");
    return 0;
}
