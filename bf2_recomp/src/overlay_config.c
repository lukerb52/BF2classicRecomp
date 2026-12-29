#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#  define _POSIX_C_SOURCE 200809L
#endif
#include "overlay_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#  include <windows.h>
#  define OVERLAY_SETENV(k, v) _putenv_s((k), (v))
static bool overlay_atomic_replace(const char *tmp_path, const char *ini_path)
{
    return MoveFileExA(tmp_path, ini_path, MOVEFILE_REPLACE_EXISTING) != 0;
}
#else
#  include <limits.h>
#  ifndef MAX_PATH
#    define MAX_PATH PATH_MAX
#  endif
#  define OVERLAY_SETENV(k, v) setenv((k), (v), 1)
static bool overlay_atomic_replace(const char *tmp_path, const char *ini_path)
{
    return rename(tmp_path, ini_path) == 0;
}
#endif

extern void mkb_apply_live_config(double sens, double sens_x, double sens_y, double dz, int smooth, int invert_y, long full);
extern void mkb_apply_bindings(const int binds[MKB_ACT_COUNT]);
extern void xbox_apu_set_volume(int percent);
extern void xbox_apu_set_muted(int muted);
extern void xbox_apu_set_hrtf(int enabled);
extern void gpu_world_set_occlusion_conservative(int enabled);
extern void gpu_world_apply_present_config(const char *aspect, int cas, int vsync, int show_fps, int fps_limit);
#ifdef _WIN32
extern void xbox_FramebufferWindowApplyDisplay(int mode, int client_w, int client_h);
#endif

static bool file_exists_readable(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    fclose(f);
    return true;
}

void overlay_config_default_path(char *out, size_t cap)
{
    if (!out || cap == 0)
        return;

    if (file_exists_readable("bf2_recomp.ini")) {
        snprintf(out, cap, "%s", "bf2_recomp.ini");
        return;
    }

#ifdef _WIN32
    {
        char exe_path[MAX_PATH];
        DWORD n = GetModuleFileNameA(NULL, exe_path, (DWORD)sizeof(exe_path));
        if (n > 0 && n < sizeof(exe_path)) {
            char *slash = strrchr(exe_path, '\\');
            if (slash) {
                char candidate[MAX_PATH];
                char xbe_candidate[MAX_PATH];
                size_t dir_len = (size_t)(slash - exe_path);
                if (dir_len + 1 + strlen("bf2_recomp.ini") + 1 <= sizeof(candidate)) {
                    memcpy(candidate, exe_path, dir_len);
                    snprintf(candidate + dir_len, sizeof(candidate) - dir_len, "\\bf2_recomp.ini");
                    if (file_exists_readable(candidate)) {
                        snprintf(out, cap, "%s", candidate);
                        return;
                    }
                    if (dir_len + 1 + strlen("default.xbe") + 1 <= sizeof(xbe_candidate)) {
                        memcpy(xbe_candidate, exe_path, dir_len);
                        snprintf(xbe_candidate + dir_len, sizeof(xbe_candidate) - dir_len, "\\default.xbe");
                        if (file_exists_readable(xbe_candidate)) {
                            snprintf(out, cap, "%s", candidate);
                            return;
                        }
                    }
                }
            }
        }
    }
#endif

    snprintf(out, cap, "%s", "bf2_recomp.ini");
}

void overlay_config_defaults(OverlayConfig *cfg)
{
    if (!cfg) return;
    cfg->res_scale = 2;
    cfg->fullscreen = 0;
    cfg->window_width = 1280;
    cfg->window_height = 720;
    strncpy(cfg->aspect, "16:9", sizeof(cfg->aspect) - 1);
    cfg->aspect[sizeof(cfg->aspect) - 1] = '\0';
    cfg->vsync = 0;
    cfg->fps_limit = 0;
    cfg->cas = 1;
    cfg->occlusion_fast = 0;
    cfg->mouse_sens = 1.0f;
    cfg->mouse_sens_x = 1.0f;
    cfg->mouse_sens_y = 1.0f;
    cfg->deadzone = 0.18f;
    cfg->mouse_smoothing = 0;
    cfg->mouse_invert_y = 0;
    cfg->mouse_full = 14;
    cfg->show_fps = 1;
    cfg->audio_volume = 100;
    cfg->audio_mute = 0;
    cfg->audio_hrtf = 1;
    cfg->audio_buffer_count = 8;
    strncpy(cfg->player_name, "Trooper", sizeof(cfg->player_name) - 1);
    cfg->player_name[sizeof(cfg->player_name) - 1] = '\0';
    strncpy(cfg->session_name, "SWBF2 Recomp Match", sizeof(cfg->session_name) - 1);
    cfg->session_name[sizeof(cfg->session_name) - 1] = '\0';
    cfg->net_port_base = 0;
    mkb_bindings_defaults(cfg->binds);
}

static float clamp_f(float val, float min_v, float max_v)
{
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

static int clamp_i(int val, int min_v, int max_v)
{
    if (val < min_v) return min_v;
    if (val > max_v) return max_v;
    return val;
}

void overlay_config_clamp(OverlayConfig *cfg)
{
    if (!cfg) return;
    cfg->res_scale = clamp_i(cfg->res_scale, 1, 4);
    cfg->fullscreen = clamp_i(cfg->fullscreen, 0, 2);
    cfg->window_width = clamp_i(cfg->window_width, 320, 7680);
    cfg->window_height = clamp_i(cfg->window_height, 240, 4320);
    cfg->vsync = cfg->vsync ? 1 : 0;
    cfg->fps_limit = clamp_i(cfg->fps_limit, 0, 360);
    cfg->cas = cfg->cas ? 1 : 0;
    cfg->occlusion_fast = cfg->occlusion_fast ? 1 : 0;
    cfg->mouse_sens = clamp_f(cfg->mouse_sens, 0.1f, 10.0f);
    cfg->mouse_sens_x = clamp_f(cfg->mouse_sens_x, 0.1f, 10.0f);
    cfg->mouse_sens_y = clamp_f(cfg->mouse_sens_y, 0.1f, 10.0f);
    cfg->deadzone = clamp_f(cfg->deadzone, 0.0f, 0.9f);
    cfg->mouse_smoothing = cfg->mouse_smoothing ? 1 : 0;
    cfg->mouse_invert_y = cfg->mouse_invert_y ? 1 : 0;
    cfg->mouse_full = clamp_i(cfg->mouse_full, 4, 128);
    cfg->show_fps = cfg->show_fps ? 1 : 0;
    cfg->audio_volume = clamp_i(cfg->audio_volume, 0, 100);
    cfg->audio_mute = cfg->audio_mute ? 1 : 0;
    cfg->audio_hrtf = cfg->audio_hrtf ? 1 : 0;
    cfg->audio_buffer_count = clamp_i(cfg->audio_buffer_count, 2, 16);
    cfg->net_port_base = clamp_i(cfg->net_port_base, 0, 30000);
    if (!cfg->player_name[0]) {
        strncpy(cfg->player_name, "Trooper", sizeof(cfg->player_name) - 1);
        cfg->player_name[sizeof(cfg->player_name) - 1] = '\0';
    }
    if (!cfg->session_name[0]) {
        strncpy(cfg->session_name, "SWBF2 Recomp Match", sizeof(cfg->session_name) - 1);
        cfg->session_name[sizeof(cfg->session_name) - 1] = '\0';
    }
}

static char *trim_whitespace(char *str)
{
    char *end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return str;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
    return str;
}

bool overlay_config_load(OverlayConfig *cfg, const char *ini_path)
{
    if (!cfg || !ini_path) return false;
    FILE *f = fopen(ini_path, "r");
    if (!f) return false;

    char line[256];
    char current_section[64] = "";

    while (fgets(line, sizeof(line), f)) {
        char *p = trim_whitespace(line);
        if (*p == ';' || *p == '#' || *p == '\0') continue;

        if (*p == '[' && strchr(p, ']')) {
            char *close = strchr(p, ']');
            *close = '\0';
            strncpy(current_section, p + 1, sizeof(current_section) - 1);
            current_section[sizeof(current_section) - 1] = '\0';
            continue;
        }

        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim_whitespace(p);
        char *val = trim_whitespace(eq + 1);

        if (!strcmp(key, "aspect")) {
            strncpy(cfg->aspect, val, sizeof(cfg->aspect) - 1);
            cfg->aspect[sizeof(cfg->aspect) - 1] = '\0';
        } else if (!strcmp(key, "res_scale")) {
            cfg->res_scale = atoi(val);
        } else if (!strcmp(key, "fullscreen")) {
            cfg->fullscreen = atoi(val);
        } else if (!strcmp(key, "window_width")) {
            cfg->window_width = atoi(val);
        } else if (!strcmp(key, "window_height")) {
            cfg->window_height = atoi(val);
        } else if (!strcmp(key, "vsync")) {
            cfg->vsync = atoi(val);
        } else if (!strcmp(key, "fps_limit")) {
            cfg->fps_limit = atoi(val);
        } else if (!strcmp(key, "cas")) {
            cfg->cas = atoi(val);
        } else if (!strcmp(key, "occlusion_mode")) {
            cfg->occlusion_fast = (!strcmp(val, "conservative") || !strcmp(val, "1")) ? 1 : 0;
        } else if (!strcmp(key, "show_fps")) {
            cfg->show_fps = atoi(val);
        } else if (!strcmp(key, "mouse_sens")) {
            cfg->mouse_sens = (float)atof(val);
        } else if (!strcmp(key, "mouse_sens_x")) {
            cfg->mouse_sens_x = (float)atof(val);
        } else if (!strcmp(key, "mouse_sens_y")) {
            cfg->mouse_sens_y = (float)atof(val);
        } else if (!strcmp(key, "deadzone")) {
            cfg->deadzone = (float)atof(val);
        } else if (!strcmp(key, "mouse_smoothing")) {
            cfg->mouse_smoothing = atoi(val);
        } else if (!strcmp(key, "mouse_invert_y")) {
            cfg->mouse_invert_y = atoi(val);
        } else if (!strcmp(key, "mouse_full")) {
            cfg->mouse_full = atoi(val);
        } else if (!strcmp(key, "volume") || !strcmp(key, "audio_volume")) {
            cfg->audio_volume = atoi(val);
        } else if (!strcmp(key, "mute") || !strcmp(key, "audio_mute")) {
            cfg->audio_mute = atoi(val);
        } else if (!strcmp(key, "audio_hrtf")) {
            cfg->audio_hrtf = (atoi(val) != 0) ? 1 : 0;
        } else if (!strcmp(key, "audio_buffer_count")) {
            cfg->audio_buffer_count = atoi(val);
        } else if (!strcmp(key, "player_name")) {
            strncpy(cfg->player_name, val, sizeof(cfg->player_name) - 1);
            cfg->player_name[sizeof(cfg->player_name) - 1] = '\0';
        } else if (!strcmp(key, "session_name")) {
            strncpy(cfg->session_name, val, sizeof(cfg->session_name) - 1);
            cfg->session_name[sizeof(cfg->session_name) - 1] = '\0';
        } else if (!strcmp(key, "net_port_base")) {
            cfg->net_port_base = atoi(val);
        } else {
            for (int bi = 0; bi < MKB_ACT_COUNT; bi++) {
                if (!strcmp(key, mkb_bind_ini_key((MkbAction)bi))) {
                    int code = mkb_bind_code_from_name(val);
                    if (code > 0)
                        cfg->binds[bi] = code;
                    break;
                }
            }
        }
    }

    fclose(f);
    overlay_config_clamp(cfg);
    return true;
}

bool overlay_config_save(const OverlayConfig *cfg, const char *ini_path)
{
    if (!cfg || !ini_path) return false;

    char tmp_path[MAX_PATH];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", ini_path);

    FILE *fin = fopen(ini_path, "r");
    FILE *fout = fopen(tmp_path, "w");
    if (!fout) {
        if (fin) fclose(fin);
        return false;
    }

    if (!fin) {
        /* Write fresh INI if original does not exist */
        fprintf(fout, "; Star Wars: Battlefront II - Recompilation Settings\n\n");
        fprintf(fout, "[Graphics]\n");
        fprintf(fout, "aspect=%s\n", cfg->aspect);
        fprintf(fout, "res_scale=%d\n", cfg->res_scale);
        fprintf(fout, "fullscreen=%d\n", cfg->fullscreen);
        fprintf(fout, "window_width=%d\n", cfg->window_width);
        fprintf(fout, "window_height=%d\n", cfg->window_height);
        fprintf(fout, "vsync=%d\n", cfg->vsync);
        fprintf(fout, "fps_limit=%d\n", cfg->fps_limit);
        fprintf(fout, "cas=%d\n", cfg->cas);
        fprintf(fout, "occlusion_mode=%s\n", cfg->occlusion_fast ? "conservative" : "exact");
        fprintf(fout, "show_fps=%d\n\n", cfg->show_fps);
        fprintf(fout, "[Controls]\n");
        fprintf(fout, "mouse_input=1\n");
        fprintf(fout, "mouse_sens=%.2f\n", cfg->mouse_sens);
        fprintf(fout, "mouse_sens_x=%.2f\n", cfg->mouse_sens_x);
        fprintf(fout, "mouse_sens_y=%.2f\n", cfg->mouse_sens_y);
        fprintf(fout, "deadzone=%.2f\n", cfg->deadzone);
        fprintf(fout, "mouse_smoothing=%d\n", cfg->mouse_smoothing);
        fprintf(fout, "mouse_invert_y=%d\n", cfg->mouse_invert_y);
        fprintf(fout, "mouse_full=%d\n\n", cfg->mouse_full);
        fprintf(fout, "[Audio]\n");
        fprintf(fout, "volume=%d\n", cfg->audio_volume);
        fprintf(fout, "mute=%d\n", cfg->audio_mute);
        fprintf(fout, "audio_hrtf=%d\n", cfg->audio_hrtf);
        fprintf(fout, "audio_buffer_count=%d\n\n", cfg->audio_buffer_count);
        fprintf(fout, "[Network]\n");
        fprintf(fout, "player_name=%s\n", cfg->player_name);
        fprintf(fout, "session_name=%s\n", cfg->session_name);
        fprintf(fout, "net_port_base=%d\n\n", cfg->net_port_base);
        fprintf(fout, "[Keybinds]\n");
        for (int bi = 0; bi < MKB_ACT_COUNT; bi++) {
            fprintf(fout, "%s=%s\n", mkb_bind_ini_key((MkbAction)bi), mkb_bind_code_name(cfg->binds[bi]));
        }
        fclose(fout);
        return overlay_atomic_replace(tmp_path, ini_path);
    }

    /* Preserve existing file comments and structure while updating values */
    char line[512];
    char current_section[64] = "";
    bool seen_graphics = false, seen_controls = false, seen_audio = false, seen_network = false, seen_keybinds = false;
    bool wrote_aspect = false, wrote_res_scale = false, wrote_vsync = false;
    bool wrote_fullscreen = false, wrote_win_w = false, wrote_win_h = false;
    bool wrote_fps_limit = false, wrote_cas = false, wrote_occ = false, wrote_show_fps = false;
    bool wrote_sens = false, wrote_sens_x = false, wrote_sens_y = false;
    bool wrote_deadzone = false, wrote_smoothing = false, wrote_invert_y = false, wrote_full = false;
    bool wrote_volume = false, wrote_mute = false, wrote_hrtf = false, wrote_buf_count = false;
    bool wrote_player_name = false, wrote_session_name = false, wrote_net_port_base = false;
    bool wrote_binds[MKB_ACT_COUNT];
    memset(wrote_binds, 0, sizeof(wrote_binds));

    #define FLUSH_SECTION_KEYS() do { \
        if (!strcmp(current_section, "Graphics")) { \
            if (!wrote_aspect) { fprintf(fout, "aspect=%s\n", cfg->aspect); wrote_aspect = true; } \
            if (!wrote_res_scale) { fprintf(fout, "res_scale=%d\n", cfg->res_scale); wrote_res_scale = true; } \
            if (!wrote_fullscreen) { fprintf(fout, "fullscreen=%d\n", cfg->fullscreen); wrote_fullscreen = true; } \
            if (!wrote_win_w) { fprintf(fout, "window_width=%d\n", cfg->window_width); wrote_win_w = true; } \
            if (!wrote_win_h) { fprintf(fout, "window_height=%d\n", cfg->window_height); wrote_win_h = true; } \
            if (!wrote_vsync) { fprintf(fout, "vsync=%d\n", cfg->vsync); wrote_vsync = true; } \
            if (!wrote_fps_limit) { fprintf(fout, "fps_limit=%d\n", cfg->fps_limit); wrote_fps_limit = true; } \
            if (!wrote_cas) { fprintf(fout, "cas=%d\n", cfg->cas); wrote_cas = true; } \
            if (!wrote_occ) { fprintf(fout, "occlusion_mode=%s\n", cfg->occlusion_fast ? "conservative" : "exact"); wrote_occ = true; } \
            if (!wrote_show_fps) { fprintf(fout, "show_fps=%d\n", cfg->show_fps); wrote_show_fps = true; } \
        } else if (!strcmp(current_section, "Controls")) { \
            if (!wrote_sens) { fprintf(fout, "mouse_sens=%.2f\n", cfg->mouse_sens); wrote_sens = true; } \
            if (!wrote_sens_x) { fprintf(fout, "mouse_sens_x=%.2f\n", cfg->mouse_sens_x); wrote_sens_x = true; } \
            if (!wrote_sens_y) { fprintf(fout, "mouse_sens_y=%.2f\n", cfg->mouse_sens_y); wrote_sens_y = true; } \
            if (!wrote_deadzone) { fprintf(fout, "deadzone=%.2f\n", cfg->deadzone); wrote_deadzone = true; } \
            if (!wrote_smoothing) { fprintf(fout, "mouse_smoothing=%d\n", cfg->mouse_smoothing); wrote_smoothing = true; } \
            if (!wrote_invert_y) { fprintf(fout, "mouse_invert_y=%d\n", cfg->mouse_invert_y); wrote_invert_y = true; } \
            if (!wrote_full) { fprintf(fout, "mouse_full=%d\n", cfg->mouse_full); wrote_full = true; } \
        } else if (!strcmp(current_section, "Audio")) { \
            if (!wrote_volume) { fprintf(fout, "volume=%d\n", cfg->audio_volume); wrote_volume = true; } \
            if (!wrote_mute) { fprintf(fout, "mute=%d\n", cfg->audio_mute); wrote_mute = true; } \
            if (!wrote_hrtf) { fprintf(fout, "audio_hrtf=%d\n", cfg->audio_hrtf); wrote_hrtf = true; } \
            if (!wrote_buf_count) { fprintf(fout, "audio_buffer_count=%d\n", cfg->audio_buffer_count); wrote_buf_count = true; } \
        } else if (!strcmp(current_section, "Network")) { \
            if (!wrote_player_name) { fprintf(fout, "player_name=%s\n", cfg->player_name); wrote_player_name = true; } \
            if (!wrote_session_name) { fprintf(fout, "session_name=%s\n", cfg->session_name); wrote_session_name = true; } \
            if (!wrote_net_port_base) { fprintf(fout, "net_port_base=%d\n", cfg->net_port_base); wrote_net_port_base = true; } \
        } else if (!strcmp(current_section, "Keybinds")) { \
            for (int _bi = 0; _bi < MKB_ACT_COUNT; _bi++) { \
                if (!wrote_binds[_bi]) { \
                    fprintf(fout, "%s=%s\n", mkb_bind_ini_key((MkbAction)_bi), mkb_bind_code_name(cfg->binds[_bi])); \
                    wrote_binds[_bi] = true; \
                } \
            } \
        } \
    } while (0)

    while (fgets(line, sizeof(line), fin)) {
        char trimmed[512];
        strncpy(trimmed, line, sizeof(trimmed) - 1);
        trimmed[sizeof(trimmed) - 1] = '\0';
        char *p = trim_whitespace(trimmed);

        if (*p == '[' && strchr(p, ']')) {
            FLUSH_SECTION_KEYS();
            char *close = strchr(p, ']');
            *close = '\0';
            strncpy(current_section, p + 1, sizeof(current_section) - 1);
            current_section[sizeof(current_section) - 1] = '\0';
            if (!strcmp(current_section, "Graphics")) seen_graphics = true;
            if (!strcmp(current_section, "Controls")) seen_controls = true;
            if (!strcmp(current_section, "Audio"))    seen_audio = true;
            if (!strcmp(current_section, "Network"))  seen_network = true;
            if (!strcmp(current_section, "Keybinds")) seen_keybinds = true;
            fputs(line, fout);
            continue;
        }

        if (*p == ';' || *p == '#' || *p == '\0') {
            fputs(line, fout);
            continue;
        }

        char *eq = strchr(p, '=');
        if (!eq) {
            fputs(line, fout);
            continue;
        }

        *eq = '\0';
        char *key = trim_whitespace(p);

        if (!strcmp(key, "aspect")) {
            fprintf(fout, "aspect=%s\n", cfg->aspect);
            wrote_aspect = true;
        } else if (!strcmp(key, "res_scale")) {
            fprintf(fout, "res_scale=%d\n", cfg->res_scale);
            wrote_res_scale = true;
        } else if (!strcmp(key, "fullscreen")) {
            fprintf(fout, "fullscreen=%d\n", cfg->fullscreen);
            wrote_fullscreen = true;
        } else if (!strcmp(key, "window_width")) {
            fprintf(fout, "window_width=%d\n", cfg->window_width);
            wrote_win_w = true;
        } else if (!strcmp(key, "window_height")) {
            fprintf(fout, "window_height=%d\n", cfg->window_height);
            wrote_win_h = true;
        } else if (!strcmp(key, "vsync")) {
            fprintf(fout, "vsync=%d\n", cfg->vsync);
            wrote_vsync = true;
        } else if (!strcmp(key, "fps_limit")) {
            fprintf(fout, "fps_limit=%d\n", cfg->fps_limit);
            wrote_fps_limit = true;
        } else if (!strcmp(key, "cas")) {
            fprintf(fout, "cas=%d\n", cfg->cas);
            wrote_cas = true;
        } else if (!strcmp(key, "occlusion_mode")) {
            fprintf(fout, "occlusion_mode=%s\n", cfg->occlusion_fast ? "conservative" : "exact");
            wrote_occ = true;
        } else if (!strcmp(key, "show_fps")) {
            fprintf(fout, "show_fps=%d\n", cfg->show_fps);
            wrote_show_fps = true;
        } else if (!strcmp(key, "mouse_sens")) {
            fprintf(fout, "mouse_sens=%.2f\n", cfg->mouse_sens);
            wrote_sens = true;
        } else if (!strcmp(key, "mouse_sens_x")) {
            fprintf(fout, "mouse_sens_x=%.2f\n", cfg->mouse_sens_x);
            wrote_sens_x = true;
        } else if (!strcmp(key, "mouse_sens_y")) {
            fprintf(fout, "mouse_sens_y=%.2f\n", cfg->mouse_sens_y);
            wrote_sens_y = true;
        } else if (!strcmp(key, "deadzone")) {
            fprintf(fout, "deadzone=%.2f\n", cfg->deadzone);
            wrote_deadzone = true;
        } else if (!strcmp(key, "mouse_smoothing")) {
            fprintf(fout, "mouse_smoothing=%d\n", cfg->mouse_smoothing);
            wrote_smoothing = true;
        } else if (!strcmp(key, "mouse_invert_y")) {
            fprintf(fout, "mouse_invert_y=%d\n", cfg->mouse_invert_y);
            wrote_invert_y = true;
        } else if (!strcmp(key, "mouse_full")) {
            fprintf(fout, "mouse_full=%d\n", cfg->mouse_full);
            wrote_full = true;
        } else if (!strcmp(key, "volume") || !strcmp(key, "audio_volume")) {
            fprintf(fout, "volume=%d\n", cfg->audio_volume);
            wrote_volume = true;
        } else if (!strcmp(key, "mute") || !strcmp(key, "audio_mute")) {
            fprintf(fout, "mute=%d\n", cfg->audio_mute);
            wrote_mute = true;
        } else if (!strcmp(key, "audio_hrtf")) {
            fprintf(fout, "audio_hrtf=%d\n", cfg->audio_hrtf);
            wrote_hrtf = true;
        } else if (!strcmp(key, "audio_buffer_count")) {
            fprintf(fout, "audio_buffer_count=%d\n", cfg->audio_buffer_count);
            wrote_buf_count = true;
        } else if (!strcmp(key, "player_name")) {
            fprintf(fout, "player_name=%s\n", cfg->player_name);
            wrote_player_name = true;
        } else if (!strcmp(key, "session_name")) {
            fprintf(fout, "session_name=%s\n", cfg->session_name);
            wrote_session_name = true;
        } else if (!strcmp(key, "net_port_base")) {
            fprintf(fout, "net_port_base=%d\n", cfg->net_port_base);
            wrote_net_port_base = true;
        } else {
            bool matched_bind = false;
            for (int bi = 0; bi < MKB_ACT_COUNT; bi++) {
                if (!strcmp(key, mkb_bind_ini_key((MkbAction)bi))) {
                    fprintf(fout, "%s=%s\n", mkb_bind_ini_key((MkbAction)bi), mkb_bind_code_name(cfg->binds[bi]));
                    wrote_binds[bi] = true;
                    matched_bind = true;
                    break;
                }
            }
            if (!matched_bind)
                fputs(line, fout);
        }
    }

    FLUSH_SECTION_KEYS();

    if (!seen_graphics) {
        fprintf(fout, "\n[Graphics]\n");
        strncpy(current_section, "Graphics", sizeof(current_section) - 1);
        FLUSH_SECTION_KEYS();
    }
    if (!seen_controls) {
        fprintf(fout, "\n[Controls]\n");
        strncpy(current_section, "Controls", sizeof(current_section) - 1);
        FLUSH_SECTION_KEYS();
    }
    if (!seen_audio) {
        fprintf(fout, "\n[Audio]\n");
        strncpy(current_section, "Audio", sizeof(current_section) - 1);
        FLUSH_SECTION_KEYS();
    }
    if (!seen_network) {
        fprintf(fout, "\n[Network]\n");
        strncpy(current_section, "Network", sizeof(current_section) - 1);
        FLUSH_SECTION_KEYS();
    }
    if (!seen_keybinds) {
        fprintf(fout, "\n[Keybinds]\n");
        strncpy(current_section, "Keybinds", sizeof(current_section) - 1);
        FLUSH_SECTION_KEYS();
    }
    #undef FLUSH_SECTION_KEYS

    fclose(fin);
    fclose(fout);

    return overlay_atomic_replace(tmp_path, ini_path);
}

void overlay_config_apply_to_runtime(const OverlayConfig *cfg)
{
    if (!cfg) return;

    char buf[64];
    snprintf(buf, sizeof(buf), "%d", cfg->res_scale);
    OVERLAY_SETENV("RECOMP_RES_SCALE", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->fullscreen);
    OVERLAY_SETENV("RECOMP_FULLSCREEN", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->window_width);
    OVERLAY_SETENV("RECOMP_WINDOW_WIDTH", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->window_height);
    OVERLAY_SETENV("RECOMP_WINDOW_HEIGHT", buf);

#ifdef _WIN32
    xbox_FramebufferWindowApplyDisplay(cfg->fullscreen, cfg->window_width, cfg->window_height);
#endif

    OVERLAY_SETENV("RECOMP_ASPECT", cfg->aspect);

    snprintf(buf, sizeof(buf), "%d", cfg->vsync);
    OVERLAY_SETENV("RECOMP_PRESENT_VSYNC", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->fps_limit);
    OVERLAY_SETENV("RECOMP_FPS_LIMIT", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->cas);
    OVERLAY_SETENV("RECOMP_CAS", buf);

    OVERLAY_SETENV("RECOMP_OCCLUSION_MODE", cfg->occlusion_fast ? "conservative" : "exact");
    gpu_world_set_occlusion_conservative(cfg->occlusion_fast);
    gpu_world_apply_present_config(cfg->aspect, cfg->cas, cfg->vsync, cfg->show_fps, cfg->fps_limit);

    snprintf(buf, sizeof(buf), "%d", cfg->show_fps);
    OVERLAY_SETENV("RECOMP_SHOW_FPS", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->audio_volume);
    OVERLAY_SETENV("RECOMP_AUDIO_VOLUME", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->audio_mute);
    OVERLAY_SETENV("RECOMP_AUDIO_MUTE", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->audio_hrtf);
    OVERLAY_SETENV("RECOMP_APU_HRTF", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->audio_buffer_count);
    OVERLAY_SETENV("RECOMP_AUDIO_BUF_COUNT", buf);

    OVERLAY_SETENV("RECOMP_PLAYER_NAME", cfg->player_name);
    OVERLAY_SETENV("RECOMP_SESSION_NAME", cfg->session_name);

    snprintf(buf, sizeof(buf), "%d", cfg->net_port_base);
    OVERLAY_SETENV("RECOMP_NET_PORT_BASE", buf);

    xbox_apu_set_volume(cfg->audio_volume);
    xbox_apu_set_muted(cfg->audio_mute);
    xbox_apu_set_hrtf(cfg->audio_hrtf);

    snprintf(buf, sizeof(buf), "%.2f", cfg->mouse_sens);
    OVERLAY_SETENV("RECOMP_MKB_SENS", buf);

    snprintf(buf, sizeof(buf), "%.2f", cfg->mouse_sens_x);
    OVERLAY_SETENV("RECOMP_MKB_SENS_X", buf);

    snprintf(buf, sizeof(buf), "%.2f", cfg->mouse_sens_y);
    OVERLAY_SETENV("RECOMP_MKB_SENS_Y", buf);

    snprintf(buf, sizeof(buf), "%.2f", cfg->deadzone);
    OVERLAY_SETENV("RECOMP_MKB_DZ", buf);
    OVERLAY_SETENV("RECOMP_MKB_DEADZONE", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->mouse_smoothing);
    OVERLAY_SETENV("RECOMP_MKB_SMOOTH", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->mouse_invert_y);
    OVERLAY_SETENV("RECOMP_MKB_INVERT_Y", buf);

    snprintf(buf, sizeof(buf), "%d", cfg->mouse_full);
    OVERLAY_SETENV("RECOMP_MKB_FULL", buf);

    /* Update live input tuning and keybindings in mkb_input engine */
    mkb_apply_live_config((double)cfg->mouse_sens, (double)cfg->mouse_sens_x, (double)cfg->mouse_sens_y,
                          (double)cfg->deadzone, cfg->mouse_smoothing, cfg->mouse_invert_y, (long)cfg->mouse_full);
    mkb_apply_bindings(cfg->binds);
}
