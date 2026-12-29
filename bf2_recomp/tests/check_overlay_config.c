#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#include "../src/overlay_config.h"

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
static int s_test_hrtf = -1;
static int s_test_occ = -1;
void xbox_apu_set_hrtf(int enabled) { s_test_hrtf = enabled; }
void gpu_world_set_occlusion_conservative(int enabled) { s_test_occ = enabled; }
void gpu_world_apply_present_config(const char *aspect, int cas, int vsync, int show_fps, int fps_limit)
{
    (void)aspect; (void)cas; (void)vsync; (void)show_fps; (void)fps_limit;
}
#ifdef _WIN32
void xbox_FramebufferWindowApplyDisplay(int mode, int client_w, int client_h)
{
    (void)mode; (void)client_w; (void)client_h;
}
#endif

int main(void)
{
    printf("--- Running Overlay Config Unit Tests ---\n");

    /* 1. Defaults verification */
    OverlayConfig cfg;
    overlay_config_defaults(&cfg);
    assert(cfg.res_scale == 2);
    assert(cfg.fullscreen == 0);
    assert(cfg.window_width == 1280);
    assert(cfg.window_height == 720);
    assert(strcmp(cfg.aspect, "16:9") == 0);
    assert(cfg.vsync == 0);
    assert(cfg.fps_limit == 0);
    assert(cfg.cas == 1);
    assert(cfg.occlusion_fast == 0);
    assert(fabsf(cfg.mouse_sens - 1.0f) < 0.001f);
    assert(fabsf(cfg.mouse_sens_x - 1.0f) < 0.001f);
    assert(fabsf(cfg.mouse_sens_y - 1.0f) < 0.001f);
    assert(fabsf(cfg.deadzone - 0.18f) < 0.001f);
    assert(cfg.mouse_smoothing == 0);
    assert(cfg.mouse_invert_y == 0);
    assert(cfg.mouse_full == 14);
    assert(cfg.show_fps == 1);
    assert(cfg.audio_volume == 100);
    assert(cfg.audio_mute == 0);
    assert(cfg.audio_hrtf == 1);
    assert(cfg.audio_buffer_count == 8);
    assert(strcmp(cfg.player_name, "Trooper") == 0);
    assert(cfg.net_port_base == 0);
    assert(cfg.binds[MKB_ACT_FIRE] == MKB_BIND_LMB);
    assert(cfg.binds[MKB_ACT_ZOOM] == MKB_BIND_RMB);
    assert(cfg.binds[MKB_ACT_SEC_FIRE] == 'Q');
    assert(cfg.binds[MKB_ACT_RELOAD] == 'R');
    assert(cfg.binds[MKB_ACT_LOCK_ON] == 'X');
    assert(cfg.binds[MKB_ACT_INTERACT] == 'E');
    printf("  [PASS] overlay_config_defaults\n");

    /* 2. Round-trip Save and Load */
    const char *test_ini = "test_overlay_config.ini";
    cfg.res_scale = 3;
    cfg.fullscreen = 1;
    cfg.window_width = 1600;
    cfg.window_height = 900;
    snprintf(cfg.aspect, sizeof(cfg.aspect), "21:9");
    cfg.vsync = 1;
    cfg.fps_limit = 144;
    cfg.cas = 0;
    cfg.occlusion_fast = 1;
    cfg.mouse_sens = 2.5f;
    cfg.mouse_sens_x = 1.25f;
    cfg.mouse_sens_y = 0.85f;
    cfg.deadzone = 0.22f;
    cfg.mouse_smoothing = 1;
    cfg.mouse_invert_y = 1;
    cfg.mouse_full = 64;
    cfg.show_fps = 0;
    cfg.audio_volume = 72;
    cfg.audio_mute = 1;
    cfg.audio_hrtf = 0;
    cfg.audio_buffer_count = 12;
    snprintf(cfg.player_name, sizeof(cfg.player_name), "CommanderCody");
    snprintf(cfg.session_name, sizeof(cfg.session_name), "Geonosis LAN");
    cfg.net_port_base = 2000;
    cfg.binds[MKB_ACT_ZOOM] = MKB_BIND_X1;
    cfg.binds[MKB_ACT_INTERACT] = 'G';

    bool saved = overlay_config_save(&cfg, test_ini);
    assert(saved);

    OverlayConfig loaded;
    overlay_config_defaults(&loaded);
    bool loaded_ok = overlay_config_load(&loaded, test_ini);
    assert(loaded_ok);

    assert(loaded.res_scale == 3);
    assert(loaded.fullscreen == 1);
    assert(loaded.window_width == 1600);
    assert(loaded.window_height == 900);
    assert(strcmp(loaded.aspect, "21:9") == 0);
    assert(loaded.vsync == 1);
    assert(loaded.fps_limit == 144);
    assert(loaded.cas == 0);
    assert(loaded.occlusion_fast == 1);
    assert(fabsf(loaded.mouse_sens - 2.5f) < 0.01f);
    assert(fabsf(loaded.mouse_sens_x - 1.25f) < 0.01f);
    assert(fabsf(loaded.mouse_sens_y - 0.85f) < 0.01f);
    assert(fabsf(loaded.deadzone - 0.22f) < 0.01f);
    assert(loaded.mouse_smoothing == 1);
    assert(loaded.mouse_invert_y == 1);
    assert(loaded.mouse_full == 64);
    assert(loaded.show_fps == 0);
    assert(loaded.audio_volume == 72);
    assert(loaded.audio_mute == 1);
    assert(loaded.audio_hrtf == 0);
    assert(loaded.audio_buffer_count == 12);
    assert(strcmp(loaded.player_name, "CommanderCody") == 0);
    assert(strcmp(loaded.session_name, "Geonosis LAN") == 0);
    assert(loaded.net_port_base == 2000);
    assert(loaded.binds[MKB_ACT_ZOOM] == MKB_BIND_X1);
    assert(loaded.binds[MKB_ACT_INTERACT] == 'G');
    assert(loaded.binds[MKB_ACT_LOCK_ON] == 'X');
    assert(loaded.binds[MKB_ACT_FIRE] == MKB_BIND_LMB);
    printf("  [PASS] overlay_config_save and overlay_config_load round-trip\n");

    /* 3. Clamping of extreme values */
    loaded.res_scale = 99;
    loaded.fullscreen = 9;
    loaded.window_width = 100;
    loaded.window_height = 9999;
    loaded.mouse_sens = -10.0f;
    loaded.deadzone = 2.5f;
    loaded.mouse_full = 500;
    loaded.audio_volume = 999;
    loaded.audio_buffer_count = 99;
    loaded.net_port_base = -500;
    overlay_config_clamp(&loaded);
    assert(loaded.res_scale == 4);
    assert(loaded.fullscreen == 2);
    assert(loaded.window_width == 320);
    assert(loaded.window_height == 4320);
    assert(loaded.mouse_sens >= 0.1f);
    assert(loaded.deadzone <= 0.9f);
    assert(loaded.mouse_full == 128);
    assert(loaded.audio_volume == 100);
    assert(loaded.audio_buffer_count == 16);
    assert(loaded.net_port_base == 0);
    printf("  [PASS] overlay_config_clamp\n");

    /* 4. Apply to runtime & environment */
    overlay_config_apply_to_runtime(&cfg);
    const char *env_res = getenv("RECOMP_RES_SCALE");
    assert(env_res && strcmp(env_res, "3") == 0);
    const char *env_aspect = getenv("RECOMP_ASPECT");
    assert(env_aspect && strcmp(env_aspect, "21:9") == 0);
    const char *env_vsync = getenv("RECOMP_PRESENT_VSYNC");
    assert(env_vsync && strcmp(env_vsync, "1") == 0);
    const char *env_vol = getenv("RECOMP_AUDIO_VOLUME");
    assert(env_vol && strcmp(env_vol, "72") == 0);
    const char *env_occ = getenv("RECOMP_OCCLUSION_MODE");
    assert(env_occ && strcmp(env_occ, "conservative") == 0);
    const char *env_hrtf = getenv("RECOMP_APU_HRTF");
    assert(env_hrtf && strcmp(env_hrtf, "0") == 0);
    assert(s_test_occ == 1 && s_test_hrtf == 0);
    const char *env_pname = getenv("RECOMP_PLAYER_NAME");
    assert(env_pname && strcmp(env_pname, "CommanderCody") == 0);
    assert(s_test_applied_binds[MKB_ACT_ZOOM] == MKB_BIND_X1);
    assert(s_test_applied_binds[MKB_ACT_INTERACT] == 'G');
    printf("  [PASS] overlay_config_apply_to_runtime\n");

    remove(test_ini);
    printf("All Overlay Config tests passed!\n");
    return 0;
}
