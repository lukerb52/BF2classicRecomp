#define CINTERFACE
#define COBJMACROS
#include "overlay_menu.h"
#include "overlay_draw.h"
#include "overlay_config.h"
#include "xnet_hle.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <d3dcompiler.h>
#else
#include "gpu_shader_jit_gl.h"
extern void xbox_FramebufferWindowLockOverlay(void);
extern void xbox_FramebufferWindowUnlockOverlay(void);
#endif

extern void xbox_InputKeysClear(void);
extern int mkb_wants_custom_cursor(void);
#ifdef _WIN32
extern int xbox_FramebufferWindowGetMode(void);
#endif
extern void gpu_world_get_telemetry(double *out_fps, double *out_frame_ms,
                                    uint32_t *out_res_scale, uint32_t *out_draws_in_frame,
                                    uint64_t *out_total_draws);
extern void gpu_world_get_frame_history(float *out_ms, int max_count, int *out_count);
extern void gpu_world_get_adapter_name(char *out, size_t cap);

/* Star Wars Tactical Holo-HUD Palette (true RGBA8 little-endian) */
#define COL_BACKDROP      OVERLAY_RGBA(4, 7, 14, 175)
#define COL_PANEL_TOP     OVERLAY_RGBA(12, 20, 36, 245)
#define COL_PANEL_BOT     OVERLAY_RGBA(7, 11, 19, 248)
#define COL_HEADER_L      OVERLAY_RGBA(15, 32, 58, 255)
#define COL_HEADER_R      OVERLAY_RGBA(10, 18, 34, 255)
#define COL_CARD_BG       OVERLAY_RGBA(14, 22, 38, 232)
#define COL_CARD_HDR      OVERLAY_RGBA(19, 31, 52, 255)
#define COL_ROW_ALT       OVERLAY_RGBA(17, 26, 46, 130)
#define COL_ROW_SEL_L     OVERLAY_RGBA(14, 116, 144, 110)
#define COL_ROW_SEL_R     OVERLAY_RGBA(56, 189, 248, 35)
#define COL_ROW_HOVER     OVERLAY_RGBA(30, 41, 59, 145)
#define COL_CTRL_BG       OVERLAY_RGBA(15, 23, 42, 240)
#define COL_CTRL_CAP      OVERLAY_RGBA(30, 41, 59, 255)
#define COL_CTRL_CAP_HOV  OVERLAY_RGBA(56, 189, 248, 200)
#define COL_CYAN          OVERLAY_RGBA(56, 189, 248, 255)
#define COL_CYAN_BRIGHT   OVERLAY_RGBA(125, 211, 252, 255)
#define COL_CYAN_DARK     OVERLAY_RGBA(2, 132, 199, 255)
#define COL_CYAN_DIM      OVERLAY_RGBA(14, 116, 144, 190)
#define COL_EMERALD       OVERLAY_RGBA(16, 185, 129, 255)
#define COL_EMERALD_BG    OVERLAY_RGBA(6, 78, 59, 180)
#define COL_AMBER         OVERLAY_RGBA(245, 158, 11, 255)
#define COL_CRIMSON       OVERLAY_RGBA(239, 68, 68, 255)
#define COL_TEXT_HI       OVERLAY_RGBA(241, 245, 249, 255)
#define COL_TEXT_MID      OVERLAY_RGBA(203, 213, 225, 255)
#define COL_TEXT_DIM      OVERLAY_RGBA(148, 163, 184, 255)
#define COL_TEXT_DARK     OVERLAY_RGBA(7, 11, 19, 255)
#define COL_BORDER        OVERLAY_RGBA(51, 65, 85, 220)
#define COL_BORDER_SOFT   OVERLAY_RGBA(30, 41, 59, 200)
#define COL_SHADOW        OVERLAY_RGBA(0, 0, 0, 185)
#define COL_TRACK         OVERLAY_RGBA(22, 33, 52, 255)
#define COL_PILL_OFF      OVERLAY_RGBA(51, 65, 85, 255)

/* Modal layout constants (centered on viewport; preserves click hit-boxes on 1280x720) */
#define MODAL_W           740.0f
#define MODAL_H           480.0f
#define TAB_W             133.0f
#define TAB_H             30.0f
#define TAB_STEP          141.0f
#define CTRL_X_OFF        360.0f
#define CTRL_W_PAD        386.0f
#define OVERLAY_MAX_QUADS 8192

typedef enum {
    TAB_DISPLAY = 0,
    TAB_CONTROLS = 1,
    TAB_KEYBINDS = 2,
    TAB_TELEMETRY = 3,
    TAB_NETWORK = 4,
    TAB_COUNT
} OverlayTab;

static int s_dragging_tab = -1;
static int s_boot_audio_bufs = -1;

static struct {
#ifdef _WIN32
    ID3D11Device             *device;
    ID3D11DeviceContext      *context;
    ID3D11VertexShader       *vs;
    ID3D11PixelShader        *ps;
    ID3D11InputLayout        *layout;
    ID3D11Buffer             *vb;
    ID3D11Buffer             *cb_screen;
    ID3D11Texture2D          *atlas_tex;
    ID3D11ShaderResourceView *atlas_srv;
    ID3D11SamplerState       *sampler;
    ID3D11BlendState         *blend_state;
#else
    GLuint                    gl_program;
    GLuint                    gl_vao;
    GLuint                    gl_vbo;
    GLuint                    gl_atlas;
    GLint                     gl_screen_dim;
#endif

    bool                      is_open;
    OverlayTab                active_tab;
    int                       selected_row;
    OverlayConfig             config;

    int                       mouse_x;
    int                       mouse_y;
    bool                      mouse_down;
    bool                      mouse_in_window;
    int                       dragging_slider; /* -1 for none */
    int                       capturing_bind;  /* -1 for none, else MkbAction */

    char                      status_msg[80];
    uint32_t                  status_timer;
    uint32_t                  status_col;

    uint32_t                  screen_w;
    uint32_t                  screen_h;
    uint32_t                  last_cb_w;
    uint32_t                  last_cb_h;

    OverlayBatch              batch;
} s_overlay = {0};

#ifdef _WIN32
/* HLSL for 2D UI presentation */
static const char s_overlay_hlsl[] =
    "cbuffer ScreenParams : register(b0) {\n"
    "    float2 g_screen_dim;\n"
    "    float2 g_pad;\n"
    "};\n"
    "struct VSInput {\n"
    "    float2 pos : POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "struct PSInput {\n"
    "    float4 pos : SV_Position;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "PSInput vs_main(VSInput input) {\n"
    "    PSInput output;\n"
    "    output.pos = float4(input.pos.x / (g_screen_dim.x * 0.5) - 1.0,\n"
    "                        1.0 - input.pos.y / (g_screen_dim.y * 0.5),\n"
    "                        0.0, 1.0);\n"
    "    output.uv  = input.uv;\n"
    "    output.col = input.col;\n"
    "    return output;\n"
    "}\n"
    "Texture2D g_atlas : register(t0);\n"
    "SamplerState g_sampler : register(s0);\n"
    "float4 ps_main(PSInput input) : SV_Target {\n"
    "    float a = g_atlas.Sample(g_sampler, input.uv).r;\n"
    "    return input.col * float4(1.0, 1.0, 1.0, a);\n"
    "}\n";
#endif

bool overlay_is_open(void)
{
#ifdef _WIN32
    return s_overlay.is_open;
#else
    return __atomic_load_n(&s_overlay.is_open, __ATOMIC_RELAXED);
#endif
}

bool overlay_hud_visible(void)
{
    return !overlay_is_open() && s_overlay.config.show_fps != 0;
}

bool overlay_cursor_visible(void)
{
    return mkb_wants_custom_cursor() != 0 && s_overlay.mouse_in_window;
}

static const struct { int w, h; const char *label; } s_win_sizes[] = {
    {  640,  480, "640x480 (4:3)" },
    {  800,  450, "800x450" },
    {  960,  540, "960x540 (qHD)" },
    { 1024,  576, "1024x576" },
    { 1280,  720, "1280x720 (HD)" },
    { 1366,  768, "1366x768" },
    { 1600,  900, "1600x900 (HD+)" },
    { 1920, 1080, "1920x1080 (FHD)" },
};
#define NUM_WIN_SIZES ((int)(sizeof(s_win_sizes) / sizeof(s_win_sizes[0])))

static void sync_config_from_env(OverlayConfig *cfg)
{
    const char *e;
    if (!cfg) return;
    if ((e = getenv("RECOMP_FULLSCREEN")) != NULL && *e) cfg->fullscreen = atoi(e);
    if ((e = getenv("RECOMP_WINDOW_WIDTH")) != NULL && *e) cfg->window_width = atoi(e);
    if ((e = getenv("RECOMP_WINDOW_HEIGHT")) != NULL && *e) cfg->window_height = atoi(e);
    if ((e = getenv("RECOMP_OCCLUSION_MODE")) != NULL && *e)
        cfg->occlusion_fast = (!strcmp(e, "conservative") || !strcmp(e, "1")) ? 1 : 0;
    if ((e = getenv("RECOMP_SHOW_FPS")) != NULL && *e) cfg->show_fps = (e[0] != '0');
    if ((e = getenv("RECOMP_AUDIO_VOLUME")) != NULL && *e) cfg->audio_volume = atoi(e);
    if ((e = getenv("RECOMP_AUDIO_MUTE")) != NULL && *e) cfg->audio_mute = (atoi(e) != 0);
    if ((e = getenv("RECOMP_APU_HRTF")) != NULL && *e) cfg->audio_hrtf = (e[0] != '0');
    if ((e = getenv("RECOMP_AUDIO_BUF_COUNT")) != NULL && *e) cfg->audio_buffer_count = atoi(e);
    if ((e = getenv("RECOMP_PLAYER_NAME")) != NULL && *e) {
        strncpy(cfg->player_name, e, sizeof(cfg->player_name) - 1);
        cfg->player_name[sizeof(cfg->player_name) - 1] = '\0';
    }
    if ((e = getenv("RECOMP_SESSION_NAME")) != NULL && *e) {
        strncpy(cfg->session_name, e, sizeof(cfg->session_name) - 1);
        cfg->session_name[sizeof(cfg->session_name) - 1] = '\0';
    }
    if ((e = getenv("RECOMP_NET_PORT_BASE")) != NULL && *e) cfg->net_port_base = atoi(e);
    overlay_config_clamp(cfg);
    if (s_boot_audio_bufs < 0)
        s_boot_audio_bufs = cfg->audio_buffer_count;
}

static const char *overlay_ini_path(void)
{
    static char s_ini_path[512];
    static bool s_inited = false;
    if (!s_inited) {
        overlay_config_default_path(s_ini_path, sizeof(s_ini_path));
        s_inited = true;
    }
    return s_ini_path;
}

void overlay_set_open(bool open)
{
    if (overlay_is_open() != open) {
#ifdef _WIN32
        s_overlay.is_open = open;
#else
        __atomic_store_n(&s_overlay.is_open, open, __ATOMIC_RELAXED);
#endif
        if (open) {
            xbox_InputKeysClear();
            overlay_config_load(&s_overlay.config, overlay_ini_path());
            sync_config_from_env(&s_overlay.config);
#ifdef _WIN32
            s_overlay.config.fullscreen = xbox_FramebufferWindowGetMode();
#endif
            s_overlay.dragging_slider = -1;
            s_dragging_tab = -1;
            s_overlay.capturing_bind = -1;
            s_overlay.status_msg[0] = '\0';
            s_overlay.status_timer = 0;
        } else {
            s_overlay.capturing_bind = -1;
            overlay_config_save(&s_overlay.config, overlay_ini_path());
            overlay_config_apply_to_runtime(&s_overlay.config);
        }
    }
}

void overlay_toggle(void)
{
    overlay_set_open(!overlay_is_open());
}

OverlayConfig *overlay_get_config(void)
{
    return &s_overlay.config;
}

static void load_overlay_config(void)
{
    overlay_config_defaults(&s_overlay.config);
    overlay_config_load(&s_overlay.config, overlay_ini_path());
    sync_config_from_env(&s_overlay.config);
    s_overlay.mouse_in_window = true;
    s_overlay.mouse_x = 640;
    s_overlay.mouse_y = 360;
    s_overlay.capturing_bind = -1;
}

#ifdef _WIN32
bool overlay_init(ID3D11Device *device, ID3D11DeviceContext *context)
{
    if (!device || !context) return false;
    overlay_shutdown();

    s_overlay.device = device;
    s_overlay.context = context;
    s_overlay.last_cb_w = 0;
    s_overlay.last_cb_h = 0;
    load_overlay_config();

    /* 1. Compile Shaders */
    ID3DBlob *vs_blob = NULL, *ps_blob = NULL;
    HRESULT hr = D3DCompile(s_overlay_hlsl, sizeof(s_overlay_hlsl) - 1,
                            "overlay_shaders", NULL, NULL,
                            "vs_main", "vs_5_0", 0, 0, &vs_blob, NULL);
    if (FAILED(hr) || !vs_blob) return false;

    hr = D3DCompile(s_overlay_hlsl, sizeof(s_overlay_hlsl) - 1,
                    "overlay_shaders", NULL, NULL,
                    "ps_main", "ps_5_0", 0, 0, &ps_blob, NULL);
    if (FAILED(hr) || !ps_blob) {
        ID3D10Blob_Release(vs_blob);
        return false;
    }

    hr = ID3D11Device_CreateVertexShader(device, ID3D10Blob_GetBufferPointer(vs_blob),
                                         ID3D10Blob_GetBufferSize(vs_blob), NULL, &s_overlay.vs);
    hr = ID3D11Device_CreatePixelShader(device, ID3D10Blob_GetBufferPointer(ps_blob),
                                        ID3D10Blob_GetBufferSize(ps_blob), NULL, &s_overlay.ps);

    /* 2. Input Layout */
    D3D11_INPUT_ELEMENT_DESC layout_desc[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,   0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,   0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    ID3D11Device_CreateInputLayout(device, layout_desc, 3,
                                  ID3D10Blob_GetBufferPointer(vs_blob),
                                  ID3D10Blob_GetBufferSize(vs_blob),
                                  &s_overlay.layout);
    ID3D10Blob_Release(vs_blob);
    ID3D10Blob_Release(ps_blob);

    /* 3. Screen Constant Buffer */
    D3D11_BUFFER_DESC cbd = {0};
    cbd.ByteWidth = 16;
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Device_CreateBuffer(device, &cbd, NULL, &s_overlay.cb_screen);

    /* 4. Dynamic Vertex Buffer (8192 quads = 49152 vertices) */
    D3D11_BUFFER_DESC vbd = {0};
    vbd.ByteWidth = OVERLAY_MAX_QUADS * 6 * sizeof(OverlayVertex);
    vbd.Usage = D3D11_USAGE_DYNAMIC;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Device_CreateBuffer(device, &vbd, NULL, &s_overlay.vb);

    /* 5. Font Atlas Texture & SRV (128x128 R8_UNORM) */
    uint8_t atlas_raw[128 * 128];
    overlay_font_build_atlas(atlas_raw, 128, 128);

    D3D11_TEXTURE2D_DESC td = {0};
    td.Width = 128;
    td.Height = 128;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA srd = {0};
    srd.pSysMem = atlas_raw;
    srd.SysMemPitch = 128;
    ID3D11Device_CreateTexture2D(device, &td, &srd, &s_overlay.atlas_tex);
    if (s_overlay.atlas_tex) {
        ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)s_overlay.atlas_tex,
                                             NULL, &s_overlay.atlas_srv);
    }

    /* 6. Sampler (Point / Clamp) */
    D3D11_SAMPLER_DESC smpd = {0};
    smpd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    smpd.AddressU = smpd.AddressV = smpd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    smpd.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11Device_CreateSamplerState(device, &smpd, &s_overlay.sampler);

    /* 7. Alpha Blend State */
    D3D11_BLEND_DESC bld = {0};
    bld.RenderTarget[0].BlendEnable = TRUE;
    bld.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bld.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bld.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    bld.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bld.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11Device_CreateBlendState(device, &bld, &s_overlay.blend_state);

    overlay_batch_init(&s_overlay.batch, 2048);
    return true;
}

void overlay_shutdown(void)
{
    overlay_batch_free(&s_overlay.batch);
    if (s_overlay.blend_state) { ID3D11BlendState_Release(s_overlay.blend_state); s_overlay.blend_state = NULL; }
    if (s_overlay.sampler)     { ID3D11SamplerState_Release(s_overlay.sampler); s_overlay.sampler = NULL; }
    if (s_overlay.atlas_srv)   { ID3D11ShaderResourceView_Release(s_overlay.atlas_srv); s_overlay.atlas_srv = NULL; }
    if (s_overlay.atlas_tex)   { ID3D11Texture2D_Release(s_overlay.atlas_tex); s_overlay.atlas_tex = NULL; }
    if (s_overlay.cb_screen)   { ID3D11Buffer_Release(s_overlay.cb_screen); s_overlay.cb_screen = NULL; }
    if (s_overlay.vb)          { ID3D11Buffer_Release(s_overlay.vb); s_overlay.vb = NULL; }
    if (s_overlay.layout)      { ID3D11InputLayout_Release(s_overlay.layout); s_overlay.layout = NULL; }
    if (s_overlay.ps)          { ID3D11PixelShader_Release(s_overlay.ps); s_overlay.ps = NULL; }
    if (s_overlay.vs)          { ID3D11VertexShader_Release(s_overlay.vs); s_overlay.vs = NULL; }
    s_overlay.last_cb_w = 0;
    s_overlay.last_cb_h = 0;
}
#endif

void overlay_next_tab(void)
{
    s_overlay.active_tab = (OverlayTab)((s_overlay.active_tab + 1) % TAB_COUNT);
    s_overlay.selected_row = 0;
    s_overlay.capturing_bind = -1;
}

void overlay_prev_tab(void)
{
    s_overlay.active_tab = (OverlayTab)((s_overlay.active_tab + TAB_COUNT - 1) % TAB_COUNT);
    s_overlay.selected_row = 0;
    s_overlay.capturing_bind = -1;
}

static int tab_max_rows(OverlayTab tab)
{
    switch (tab) {
        case TAB_DISPLAY:   return 9;
        case TAB_CONTROLS:  return 7;
        case TAB_KEYBINDS:  return MKB_ACT_COUNT;
        case TAB_TELEMETRY: return 4;
        case TAB_NETWORK:   return 1;
        default:            return 1;
    }
}

void overlay_navigate(int delta_row)
{
    int max_rows = tab_max_rows(s_overlay.active_tab);
    s_overlay.selected_row += delta_row;
    if (s_overlay.selected_row < 0) s_overlay.selected_row = max_rows - 1;
    if (s_overlay.selected_row >= max_rows) s_overlay.selected_row = 0;
}

void overlay_adjust_value(int delta)
{
    OverlayConfig *c = &s_overlay.config;
    if (s_overlay.active_tab == TAB_DISPLAY) {
        switch (s_overlay.selected_row) {
            case 0: c->res_scale = (c->res_scale + delta); break;
            case 1: c->fullscreen = (c->fullscreen + delta + 3) % 3; break;
            case 2: {
                int idx = 4; /* default 1280x720 */
                for (int i = 0; i < NUM_WIN_SIZES; i++) {
                    if (c->window_width == s_win_sizes[i].w && c->window_height == s_win_sizes[i].h) {
                        idx = i;
                        break;
                    }
                }
                idx = (idx + delta + NUM_WIN_SIZES) % NUM_WIN_SIZES;
                c->window_width = s_win_sizes[idx].w;
                c->window_height = s_win_sizes[idx].h;
                c->fullscreen = 0;
                break;
            }
            case 3: {
                static const char *aspects[] = { "16:9", "4:3", "16:10", "21:9", "32:9", "stretch" };
                int idx = 0;
                for (int i = 0; i < 6; i++) {
                    if (!strcmp(c->aspect, aspects[i])) { idx = i; break; }
                }
                idx = (idx + delta + 6) % 6;
                strncpy(c->aspect, aspects[idx], sizeof(c->aspect) - 1);
                c->aspect[sizeof(c->aspect) - 1] = '\0';
                break;
            }
            case 4: c->vsync = !c->vsync; break;
            case 5: {
                static const int limits[] = { 0, 30, 60, 90, 120, 144, 240 };
                int idx = 0;
                for (int i = 0; i < 7; i++) {
                    if (c->fps_limit == limits[i]) { idx = i; break; }
                }
                idx = (idx + delta + 7) % 7;
                c->fps_limit = limits[idx];
                break;
            }
            case 6: c->cas = !c->cas; break;
            case 7: c->occlusion_fast = !c->occlusion_fast; break;
            case 8: c->show_fps = !c->show_fps; break;
        }
    } else if (s_overlay.active_tab == TAB_CONTROLS) {
        switch (s_overlay.selected_row) {
            case 0: c->mouse_sens += (float)delta * 0.1f; break;
            case 1: c->mouse_sens_x += (float)delta * 0.1f; break;
            case 2: c->mouse_sens_y += (float)delta * 0.1f; break;
            case 3: c->deadzone += (float)delta * 0.02f; break;
            case 4: c->mouse_smoothing = !c->mouse_smoothing; break;
            case 5: c->mouse_invert_y = !c->mouse_invert_y; break;
            case 6: c->mouse_full += delta * 4; break;
        }
    } else if (s_overlay.active_tab == TAB_TELEMETRY) {
        switch (s_overlay.selected_row) {
            case 0: c->audio_volume += delta * 5; break;
            case 1: c->audio_mute = !c->audio_mute; break;
            case 2: c->audio_hrtf = !c->audio_hrtf; break;
            case 3: {
                static const int depths[] = { 4, 8, 12, 16 };
                int idx = 1;
                for (int i = 0; i < 4; i++) {
                    if (c->audio_buffer_count <= depths[i]) { idx = i; break; }
                }
                idx = (idx + delta + 4) % 4;
                c->audio_buffer_count = depths[idx];
                break;
            }
        }
    } else if (s_overlay.active_tab == TAB_NETWORK) {
        if (s_overlay.selected_row == 0) {
            static const int offsets[] = { 0, 1000, 2000, 3000 };
            int idx = 0;
            for (int i = 0; i < 4; i++) {
                if (c->net_port_base == offsets[i]) { idx = i; break; }
            }
            idx = (idx + delta + 4) % 4;
            c->net_port_base = offsets[idx];
        }
    }
    overlay_config_clamp(c);
    overlay_config_apply_to_runtime(c);
}

extern void mkb_apply_bindings(const int binds[MKB_ACT_COUNT]);

bool overlay_is_capturing_bind(void)
{
    return overlay_is_open() && s_overlay.capturing_bind >= 0;
}

bool overlay_on_bind_input(int code)
{
    int act = s_overlay.capturing_bind;
    if (act < 0 || act >= MKB_ACT_COUNT)
        return false;

    if (code == 0) {
        s_overlay.capturing_bind = -1;
        snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Rebind cancelled");
        s_overlay.status_col = COL_AMBER;
        s_overlay.status_timer = 120;
        return true;
    }

    const char *name = mkb_bind_code_name(code);
    if (!strcmp(name, "UNBOUND")) {
        snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Key not supported - try another or ESC");
        s_overlay.status_col = COL_AMBER;
        s_overlay.status_timer = 150;
        return true;
    }

    s_overlay.config.binds[act] = code;
    s_overlay.capturing_bind = -1;
    mkb_apply_bindings(s_overlay.config.binds);
    snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Bound %s -> %s",
             mkb_bind_action_label((MkbAction)act), name);
    s_overlay.status_col = COL_EMERALD;
    s_overlay.status_timer = 150;
    return true;
}

void overlay_activate(void)
{
    if (s_overlay.active_tab == TAB_KEYBINDS) {
        s_overlay.capturing_bind = s_overlay.selected_row;
        snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg),
                 "Press a key or mouse button for %s (ESC cancels)",
                 mkb_bind_action_label((MkbAction)s_overlay.selected_row));
        s_overlay.status_col = COL_CYAN_BRIGHT;
        s_overlay.status_timer = 300;
        return;
    }
    overlay_adjust_value(1);
}

void overlay_set_mouse_pos(int mouse_x, int mouse_y)
{
    s_overlay.mouse_x = mouse_x;
    s_overlay.mouse_y = mouse_y;
}

void overlay_set_mouse_in_window(bool in_window)
{
    s_overlay.mouse_in_window = in_window;
}

void overlay_set_mouse_button(bool down)
{
    s_overlay.mouse_down = down;
}

static bool point_in_rect(int px, int py, float rx, float ry, float rw, float rh)
{
    return (px >= rx && px <= rx + rw && py >= ry && py <= ry + rh);
}

void overlay_on_mouse_click(int mouse_x, int mouse_y, bool down)
{
    s_overlay.mouse_x = mouse_x;
    s_overlay.mouse_y = mouse_y;
    s_overlay.mouse_down = down;

    if (!down) {
        s_overlay.dragging_slider = -1;
        s_dragging_tab = -1;
        return;
    }

    float sw = s_overlay.screen_w ? (float)s_overlay.screen_w : 1280.0f;
    float sh = s_overlay.screen_h ? (float)s_overlay.screen_h : 720.0f;
    float mw = MODAL_W;
    float mh = MODAL_H;
    float mx = (sw - mw) * 0.5f;
    float my = (sh - mh) * 0.5f;

    /* Close button [X] at top-right */
    if (point_in_rect(mouse_x, mouse_y, mx + mw - 38.0f, my + 8.0f, 28.0f, 26.0f)) {
        overlay_set_open(false);
        return;
    }

    /* Tab buttons */
    float tab_y = my + 50.0f;
    for (int t = 0; t < TAB_COUNT; t++) {
        if (point_in_rect(mouse_x, mouse_y, mx + 20.0f + (float)t * TAB_STEP, tab_y, TAB_W, TAB_H)) {
            s_overlay.active_tab = (OverlayTab)t;
            s_overlay.selected_row = 0;
            s_overlay.capturing_bind = -1;
            return;
        }
    }

    /* Footer buttons (aligned to preserve widget tests on 1280x720) */
    float btn_y = my + mh - 60.0f;
    float btn_h = 34.0f;
    float save_btn_x = mx + 20.0f;
    if (point_in_rect(mouse_x, mouse_y, save_btn_x, btn_y, 210.0f, btn_h)) {
        if (overlay_config_save(&s_overlay.config, overlay_ini_path())) {
            snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Settings saved to bf2_recomp.ini");
            s_overlay.status_col = COL_EMERALD;
            s_overlay.status_timer = 150;
        } else {
            snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Failed to save bf2_recomp.ini");
            s_overlay.status_col = COL_CRIMSON;
            s_overlay.status_timer = 150;
        }
        overlay_config_apply_to_runtime(&s_overlay.config);
        return;
    }

    float reset_btn_x = mx + 242.0f;
    if (point_in_rect(mouse_x, mouse_y, reset_btn_x, btn_y, 165.0f, btn_h)) {
        overlay_config_defaults(&s_overlay.config);
        overlay_config_apply_to_runtime(&s_overlay.config);
        snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg), "Defaults restored (click Apply & Save to keep)");
        s_overlay.status_col = COL_AMBER;
        s_overlay.status_timer = 180;
        return;
    }

    float close_btn_x = mx + mw - 165.0f;
    if (point_in_rect(mouse_x, mouse_y, close_btn_x, btn_y, 145.0f, btn_h)) {
        overlay_set_open(false);
        return;
    }

    /* Row clicking & slider drag detection */
    float content_y = my + 88.0f;
    float row_h = (s_overlay.active_tab == TAB_CONTROLS) ? 38.0f
                : (s_overlay.active_tab == TAB_KEYBINDS) ? 26.0f : 32.0f;
    int max_rows = tab_max_rows(s_overlay.active_tab);
    float control_x = mx + CTRL_X_OFF;
    float control_w = mw - CTRL_W_PAD;

    for (int r = 0; r < max_rows; r++) {
        float ry = content_y + (float)r * row_h;
        if (point_in_rect(mouse_x, mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 3.0f)) {
            s_overlay.selected_row = r;

            if (s_overlay.active_tab == TAB_KEYBINDS) {
                s_overlay.capturing_bind = r;
                snprintf(s_overlay.status_msg, sizeof(s_overlay.status_msg),
                         "Press a key or mouse button for %s (ESC cancels)",
                         mkb_bind_action_label((MkbAction)r));
                s_overlay.status_col = COL_CYAN_BRIGHT;
                s_overlay.status_timer = 300;
                break;
            }

            if (point_in_rect(mouse_x, mouse_y, control_x, ry, control_w, row_h - 3.0f)) {
                if (s_overlay.active_tab == TAB_DISPLAY) {
                    if (r == 4 || r == 6 || r == 7 || r == 8) {
                        overlay_adjust_value(1);
                    } else {
                        overlay_adjust_value(mouse_x < control_x + control_w * 0.5f ? -1 : 1);
                    }
                } else if (s_overlay.active_tab == TAB_CONTROLS) {
                    if (r == 4 || r == 5) {
                        overlay_adjust_value(1);
                    } else {
                        float track_w = control_w - 64.0f;
                        float ratio = ((float)mouse_x - control_x) / track_w;
                        if (ratio < 0.0f) ratio = 0.0f;
                        if (ratio > 1.0f) ratio = 1.0f;
                        OverlayConfig *c = &s_overlay.config;
                        if (r == 0) c->mouse_sens = 0.1f + ratio * (5.0f - 0.1f);
                        if (r == 1) c->mouse_sens_x = 0.1f + ratio * (5.0f - 0.1f);
                        if (r == 2) c->mouse_sens_y = 0.1f + ratio * (5.0f - 0.1f);
                        if (r == 3) c->deadzone = ratio * 0.5f;
                        if (r == 6) c->mouse_full = 4 + (int)(ratio * (128 - 4));
                        overlay_config_clamp(c);
                        overlay_config_apply_to_runtime(c);
                        s_overlay.dragging_slider = r;
                        s_dragging_tab = TAB_CONTROLS;
                    }
                } else if (s_overlay.active_tab == TAB_TELEMETRY) {
                    if (r == 0) {
                        float track_w = control_w - 64.0f;
                        float ratio = ((float)mouse_x - control_x) / track_w;
                        if (ratio < 0.0f) ratio = 0.0f;
                        if (ratio > 1.0f) ratio = 1.0f;
                        s_overlay.config.audio_volume = (int)(ratio * 100.0f + 0.5f);
                        overlay_config_clamp(&s_overlay.config);
                        overlay_config_apply_to_runtime(&s_overlay.config);
                        s_overlay.dragging_slider = r;
                        s_dragging_tab = TAB_TELEMETRY;
                    } else if (r == 1 || r == 2) {
                        overlay_adjust_value(1);
                    } else {
                        overlay_adjust_value(mouse_x < control_x + control_w * 0.5f ? -1 : 1);
                    }
                } else if (s_overlay.active_tab == TAB_NETWORK) {
                    overlay_adjust_value(mouse_x < control_x + control_w * 0.5f ? -1 : 1);
                }
            }
            break;
        }
    }
}

static uint32_t fps_status_color(double fps)
{
    if (fps >= 55.0) return COL_EMERALD;
    if (fps >= 35.0) return COL_AMBER;
    return COL_CRIMSON;
}

static void draw_stepper_control(OverlayBatch *b, float x, float y, float w, float h,
                                 const char *val_text, uint32_t val_col, int mx, int my)
{
    float cap_w = 24.0f;
    float cy = y + 3.0f;
    float ch = h - 6.0f;
    bool hov_l = point_in_rect(mx, my, x, cy, cap_w, ch);
    bool hov_r = point_in_rect(mx, my, x + w - cap_w, cy, cap_w, ch);

    overlay_draw_rect(b, x, cy, w, ch, COL_CTRL_BG);
    overlay_draw_rect_outline(b, x, cy, w, ch, 1.0f, COL_BORDER);

    overlay_draw_rect(b, x + 1.0f, cy + 1.0f, cap_w - 1.0f, ch - 2.0f, hov_l ? COL_CTRL_CAP_HOV : COL_CTRL_CAP);
    overlay_draw_text(b, x + 9.0f, cy + (ch - 12.0f) * 0.5f + 1.0f, 1.0f, "<", hov_l ? COL_TEXT_DARK : COL_TEXT_HI);

    overlay_draw_rect(b, x + w - cap_w, cy + 1.0f, cap_w - 1.0f, ch - 2.0f, hov_r ? COL_CTRL_CAP_HOV : COL_CTRL_CAP);
    overlay_draw_text(b, x + w - cap_w + 8.0f, cy + (ch - 12.0f) * 0.5f + 1.0f, 1.0f, ">", hov_r ? COL_TEXT_DARK : COL_TEXT_HI);

    float tw = overlay_measure_text(1.0f, val_text);
    float inner_w = w - 2.0f * cap_w;
    float tx = x + cap_w + (inner_w - tw) * 0.5f;
    if (tx < x + cap_w + 4.0f) tx = x + cap_w + 4.0f;
    overlay_draw_text_shadow(b, tx, cy + (ch - 12.0f) * 0.5f + 1.0f, 1.0f, val_text, val_col, COL_SHADOW);
}

static void draw_slider_control(OverlayBatch *b, float x, float y, float w, float h,
                                float ratio, const char *badge_text, uint32_t fill_col)
{
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    float track_w = w - 64.0f;
    float track_h = 8.0f;
    float track_y = y + (h - track_h) * 0.5f;

    overlay_draw_rect(b, x, track_y, track_w, track_h, COL_TRACK);
    if (ratio > 0.005f) {
        overlay_draw_rect_grad_h(b, x, track_y, track_w * ratio, track_h, COL_CYAN_DARK, fill_col);
    }
    overlay_draw_rect_outline(b, x, track_y, track_w, track_h, 1.0f, COL_BORDER);

    float knob_x = x + track_w * ratio - 4.0f;
    overlay_draw_rect(b, knob_x, track_y - 4.0f, 8.0f, track_h + 8.0f, COL_TEXT_HI);
    overlay_draw_rect_outline(b, knob_x, track_y - 4.0f, 8.0f, track_h + 8.0f, 1.0f, fill_col);

    /* Value badge */
    float bx = x + track_w + 8.0f;
    float bw = 56.0f;
    float bh = h - 8.0f;
    float by = y + 4.0f;
    overlay_draw_rect(b, bx, by, bw, bh, COL_CTRL_BG);
    overlay_draw_rect_outline(b, bx, by, bw, bh, 1.0f, COL_BORDER);
    float tw = overlay_measure_text(1.0f, badge_text);
    overlay_draw_text(b, bx + (bw - tw) * 0.5f, by + (bh - 12.0f) * 0.5f + 1.0f, 1.0f, badge_text, fill_col);
}

static void draw_row_bg(OverlayBatch *b, float mx, float mw, float ry, float row_h,
                        int r, bool selected, bool hovered)
{
    float rx = mx + 20.0f;
    float rw = mw - 40.0f;
    float rh = row_h - 3.0f;
    if (selected) {
        overlay_draw_rect_grad_h(b, rx, ry, rw, rh, COL_ROW_SEL_L, COL_ROW_SEL_R);
        overlay_draw_rect(b, rx, ry, 3.0f, rh, COL_CYAN);
        overlay_draw_rect_outline(b, rx, ry, rw, rh, 1.0f, COL_CYAN_DIM);
    } else if (hovered) {
        overlay_draw_rect(b, rx, ry, rw, rh, COL_ROW_HOVER);
        overlay_draw_rect_outline(b, rx, ry, rw, rh, 1.0f, COL_BORDER);
    } else if (r & 1) {
        overlay_draw_rect(b, rx, ry, rw, rh, COL_ROW_ALT);
    }
}

static void draw_card_frame(OverlayBatch *b, float x, float y, float w, float h, const char *title)
{
    overlay_draw_rect(b, x, y, w, h, COL_CARD_BG);
    overlay_draw_rect(b, x, y, w, 22.0f, COL_CARD_HDR);
    overlay_draw_rect(b, x, y, 3.0f, 22.0f, COL_CYAN);
    overlay_draw_rect_outline(b, x, y, w, h, 1.0f, COL_BORDER);
    overlay_draw_text_shadow(b, x + 10.0f, y + 5.0f, 1.0f, title, COL_CYAN_BRIGHT, COL_SHADOW);
}

static const OverlayBatch *build_overlay_batch(uint32_t screen_w, uint32_t screen_h)
{
    const bool is_open = overlay_is_open();
    bool show_hud = overlay_hud_visible();
    bool show_cursor = overlay_cursor_visible();
    if ((!is_open && !show_hud && !show_cursor) || screen_w == 0 || screen_h == 0)
        return NULL;

    s_overlay.screen_w = screen_w;
    s_overlay.screen_h = screen_h;

    OverlayBatch *b = &s_overlay.batch;
    overlay_batch_clear(b);

    double live_fps = 0.0, live_ms = 0.0;
    uint32_t boot_res_scale = 2, draws_in_frame = 0;
    uint64_t total_draws = 0;
    XNetHleStatus net_status = {0};

    if (is_open || show_hud) {
        gpu_world_get_telemetry(&live_fps, &live_ms, &boot_res_scale, &draws_in_frame, &total_draws);
        if (s_overlay.active_tab == TAB_NETWORK || (is_open ? 1 : xnet_hle_has_active_sockets()))
            xnet_hle_get_status(&net_status);
    }

    /* Mini In-Game Tactical Pill HUD (when overlay is closed) */
    if (!is_open) {
        if (show_hud) {
            char hud[140];
            const char *up = s_overlay.config.cas ? "CAS" : "LIN";
            if (net_status.active_sockets > 0) {
                snprintf(hud, sizeof(hud), "%.1f FPS  %.1fms  |  %ux %s  |  %s P:%u  |  F1",
                         live_fps, live_ms, boot_res_scale, up,
                         net_status.connect_target[0] ? "JOIN" : "LAN",
                         net_status.peer_count);
            } else {
                snprintf(hud, sizeof(hud), "%.1f FPS  %.1fms  |  %ux %s%s  |  F1 Menu",
                         live_fps, live_ms, boot_res_scale, up,
                         s_overlay.config.audio_mute ? "  MUTED" : "");
            }
            float pw = overlay_measure_text(1.0f, hud) + 22.0f;
            uint32_t accent = fps_status_color(live_fps);
            overlay_draw_rect_grad_h(b, 14.0f, 14.0f, pw, 24.0f,
                                     OVERLAY_RGBA(7, 13, 24, 215), OVERLAY_RGBA(12, 20, 36, 195));
            overlay_draw_rect(b, 14.0f, 14.0f, 3.0f, 24.0f, accent);
            overlay_draw_rect_outline(b, 14.0f, 14.0f, pw, 24.0f, 1.0f, OVERLAY_RGBA(56, 189, 248, 100));
            overlay_draw_text_shadow(b, 24.0f, 20.0f, 1.0f, hud, COL_TEXT_HI, COL_SHADOW);
        }
        if (show_cursor) {
            overlay_draw_cursor(b, (float)s_overlay.mouse_x, (float)s_overlay.mouse_y,
                                s_overlay.mouse_down, false);
        }
        return b;
    }

    float mw = MODAL_W;
    float mh = MODAL_H;
    float mx = ((float)screen_w - mw) * 0.5f;
    float my = ((float)screen_h - mh) * 0.5f;
    float control_x = mx + CTRL_X_OFF;
    float control_w = mw - CTRL_W_PAD;

    /* Handle continuous slider drag */
    if (s_overlay.mouse_down && s_overlay.dragging_slider >= 0 && s_overlay.active_tab == (OverlayTab)s_dragging_tab) {
        float track_w = control_w - 64.0f;
        float ratio = ((float)s_overlay.mouse_x - control_x) / track_w;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        OverlayConfig *c = &s_overlay.config;
        int r = s_overlay.dragging_slider;
        if (s_overlay.active_tab == TAB_CONTROLS) {
            if (r == 0) c->mouse_sens = 0.1f + ratio * (5.0f - 0.1f);
            if (r == 1) c->mouse_sens_x = 0.1f + ratio * (5.0f - 0.1f);
            if (r == 2) c->mouse_sens_y = 0.1f + ratio * (5.0f - 0.1f);
            if (r == 3) c->deadzone = ratio * 0.5f;
            if (r == 6) c->mouse_full = 4 + (int)(ratio * (128 - 4));
        } else if (s_overlay.active_tab == TAB_TELEMETRY && r == 0) {
            c->audio_volume = (int)(ratio * 100.0f + 0.5f);
        }
        overlay_config_clamp(c);
        overlay_config_apply_to_runtime(c);
    }

    /* 1. Translucent Space Backdrop */
    overlay_draw_rect(b, 0.0f, 0.0f, (float)screen_w, (float)screen_h, COL_BACKDROP);

    /* 2. Drop Shadow & Main Tactical Frame */
    overlay_draw_rect(b, mx + 6.0f, my + 8.0f, mw, mh, OVERLAY_RGBA(0, 0, 0, 125));
    overlay_draw_rect_grad_v(b, mx, my, mw, mh, COL_PANEL_TOP, COL_PANEL_BOT);
    overlay_draw_rect_outline(b, mx, my, mw, mh, 1.0f, COL_BORDER);
    overlay_draw_corner_brackets(b, mx - 2.0f, my - 2.0f, mw + 4.0f, mh + 4.0f, 16.0f, 2.0f, COL_CYAN);

    /* 3. Header Banner */
    overlay_draw_rect_grad_h(b, mx + 1.0f, my + 1.0f, mw - 2.0f, 42.0f, COL_HEADER_L, COL_HEADER_R);
    overlay_draw_rect(b, mx + 1.0f, my + 1.0f, 4.0f, 42.0f, COL_CYAN);
    overlay_draw_rect(b, mx + 1.0f, my + 43.0f, mw - 2.0f, 1.0f, COL_CYAN_DIM);

    overlay_draw_text_shadow(b, mx + 16.0f, my + 9.0f, 1.25f, "STAR WARS: BATTLEFRONT II", COL_TEXT_HI, COL_SHADOW);
    overlay_draw_text(b, mx + 16.0f, my + 27.0f, 0.85f, "TACTICAL SYSTEM HUD  //  RECOMP v0.1.2", COL_CYAN_BRIGHT);

    /* Live FPS Pill inside Header */
    {
        char fps_pill[32];
        snprintf(fps_pill, sizeof(fps_pill), "%.0f FPS  %.1fms", live_fps, live_ms);
        uint32_t fcol = fps_status_color(live_fps);
        float fpw = overlay_measure_text(1.0f, fps_pill) + 18.0f;
        float fpx = mx + mw - 48.0f - fpw;
        overlay_draw_rect(b, fpx, my + 10.0f, fpw, 22.0f, COL_CTRL_BG);
        overlay_draw_rect(b, fpx, my + 10.0f, 3.0f, 22.0f, fcol);
        overlay_draw_rect_outline(b, fpx, my + 10.0f, fpw, 22.0f, 1.0f, fcol);
        overlay_draw_text(b, fpx + 10.0f, my + 15.0f, 1.0f, fps_pill, fcol);
    }

    /* Close [X] Button */
    bool hov_x = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + mw - 38.0f, my + 8.0f, 28.0f, 26.0f);
    overlay_draw_rect(b, mx + mw - 38.0f, my + 8.0f, 28.0f, 26.0f, hov_x ? COL_CRIMSON : COL_CTRL_CAP);
    overlay_draw_rect_outline(b, mx + mw - 38.0f, my + 8.0f, 28.0f, 26.0f, 1.0f, hov_x ? COL_CRIMSON : COL_BORDER);
    overlay_draw_text(b, mx + mw - 28.0f, my + 15.0f, 1.0f, "X", COL_TEXT_HI);

    /* 4. Navigation Tab Strip */
    float tab_y = my + 50.0f;
    const char *tabs[TAB_COUNT] = { "DISPLAY", "CONTROLS", "KEYBINDS", "AUDIO & SYS", "NETWORK" };
    for (int t = 0; t < TAB_COUNT; t++) {
        float tx = mx + 20.0f + (float)t * TAB_STEP;
        bool active = (s_overlay.active_tab == (OverlayTab)t);
        bool hover = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, tx, tab_y, TAB_W, TAB_H);
        if (active) {
            overlay_draw_rect_grad_v(b, tx, tab_y, TAB_W, TAB_H,
                                     OVERLAY_RGBA(14, 116, 144, 150), OVERLAY_RGBA(15, 23, 42, 230));
            overlay_draw_rect(b, tx, tab_y + TAB_H - 3.0f, TAB_W, 3.0f, COL_CYAN);
            overlay_draw_rect_outline(b, tx, tab_y, TAB_W, TAB_H, 1.0f, COL_CYAN_DIM);
        } else {
            overlay_draw_rect(b, tx, tab_y, TAB_W, TAB_H, hover ? COL_ROW_HOVER : COL_CTRL_BG);
            overlay_draw_rect_outline(b, tx, tab_y, TAB_W, TAB_H, 1.0f, COL_BORDER_SOFT);
        }
        float tw = overlay_measure_text(1.0f, tabs[t]);
        overlay_draw_text_shadow(b, tx + (TAB_W - tw) * 0.5f, tab_y + 9.0f, 1.0f,
                                 tabs[t], active ? COL_CYAN_BRIGHT : (hover ? COL_TEXT_HI : COL_TEXT_DIM), COL_SHADOW);
    }

    /* 5. Content Region */
    float content_y = my + 88.0f;
    OverlayConfig *c = &s_overlay.config;

    if (s_overlay.active_tab == TAB_DISPLAY) {
        float row_h = 32.0f;
        const char *labels[9] = {
            "Internal 3D Resolution",
            "Display Mode",
            "Window Size",
            "Aspect Ratio",
            "Vertical Sync (VSync)",
            "Target FPS Cap",
            "FidelityFX Sharpness (CAS)",
            "Occlusion Culling",
            "FPS & Telemetry HUD"
        };
        for (int r = 0; r < 9; r++) {
            float ry = content_y + (float)r * row_h;
            bool sel = (s_overlay.selected_row == r);
            bool hov = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 3.0f);
            draw_row_bg(b, mx, mw, ry, row_h, r, sel, hov);
            overlay_draw_text_shadow(b, mx + 32.0f, ry + 9.0f, 1.0f, labels[r],
                                     sel ? COL_TEXT_HI : COL_TEXT_MID, COL_SHADOW);

            if (r == 4 || r == 6 || r == 8) {
                bool on = (r == 4) ? (c->vsync != 0) : (r == 6) ? (c->cas != 0) : (c->show_fps != 0);
                const char *tag = on ? "ENABLED" : "DISABLED";
                uint32_t tc = on ? COL_EMERALD : COL_TEXT_DIM;
                overlay_draw_text(b, control_x, ry + 9.0f, 1.0f, tag, tc);
                overlay_draw_toggle_pill(b, control_x + control_w - 50.0f, ry + 5.0f, 46.0f, 19.0f,
                                         on, COL_EMERALD, COL_PILL_OFF, COL_TEXT_HI);
            } else {
                char vbuf[64];
                uint32_t vcol = COL_CYAN_BRIGHT;
                if (r == 0) {
                    int is_169 = (strcmp(c->aspect, "16:9") == 0 ||
                                  strcmp(c->aspect, "widescreen") == 0 ||
                                  strcmp(c->aspect, "16/9") == 0);
                    const char *rlabel = c->res_scale == 1 ? "640x480" :
                                         c->res_scale == 2 ? (is_169 ? "1280x720 HD" : "1280x960") :
                                         c->res_scale == 3 ? (is_169 ? "1920x1080 FHD" : "1920x1440") :
                                         (is_169 ? "2560x1440 QHD" : "2560x1920");
                    snprintf(vbuf, sizeof(vbuf), "%dx (%s)%s", c->res_scale, rlabel,
                             (c->res_scale != (int)boot_res_scale) ? " [RESTART]" : "");
                    if (c->res_scale != (int)boot_res_scale) vcol = COL_AMBER;
                } else if (r == 1) {
                    snprintf(vbuf, sizeof(vbuf), "%s",
                             c->fullscreen == 1 ? "Borderless Fullscreen" :
                             c->fullscreen == 2 ? "Maximized" : "Windowed");
                } else if (r == 2) {
                    const char *wl = NULL;
                    for (int i = 0; i < NUM_WIN_SIZES; i++) {
                        if (c->window_width == s_win_sizes[i].w && c->window_height == s_win_sizes[i].h) {
                            wl = s_win_sizes[i].label;
                            break;
                        }
                    }
                    if (wl) snprintf(vbuf, sizeof(vbuf), "%s", wl);
                    else snprintf(vbuf, sizeof(vbuf), "%dx%d", c->window_width, c->window_height);
                } else if (r == 3) {
                    snprintf(vbuf, sizeof(vbuf), "%s", c->aspect);
                } else if (r == 5) {
                    if (c->fps_limit == 0) snprintf(vbuf, sizeof(vbuf), "UNCAPPED");
                    else snprintf(vbuf, sizeof(vbuf), "%d FPS", c->fps_limit);
                } else { /* r == 7: Occlusion Culling */
                    if (c->occlusion_fast) {
                        snprintf(vbuf, sizeof(vbuf), "Fast (60 FPS)");
                        vcol = COL_EMERALD;
                    } else {
                        snprintf(vbuf, sizeof(vbuf), "Exact (GPU)");
                        vcol = COL_CYAN_BRIGHT;
                    }
                }
                draw_stepper_control(b, control_x, ry, control_w, row_h - 3.0f, vbuf, vcol,
                                     s_overlay.mouse_x, s_overlay.mouse_y);
            }
        }
    } else if (s_overlay.active_tab == TAB_CONTROLS) {
        float row_h = 38.0f;
        struct { const char *label; float val; float min_v; float max_v; int is_toggle; } rows[7] = {
            { "Mouse Sensitivity",        c->mouse_sens,              0.1f,   5.0f, 0 },
            { "Horizontal Sensitivity X", c->mouse_sens_x,            0.1f,   5.0f, 0 },
            { "Vertical Sensitivity Y",   c->mouse_sens_y,            0.1f,   5.0f, 0 },
            { "Stick Deadzone Comp",      c->deadzone,                0.0f,   0.5f, 0 },
            { "EMA Input Smoothing",      (float)c->mouse_smoothing,  0.0f,   1.0f, 1 },
            { "Invert Vertical Aim Axis", (float)c->mouse_invert_y,   0.0f,   1.0f, 1 },
            { "Aim Saturation (Full)",    (float)c->mouse_full,       4.0f, 128.0f, 0 },
        };
        for (int r = 0; r < 7; r++) {
            float ry = content_y + (float)r * row_h;
            bool sel = (s_overlay.selected_row == r);
            bool hov = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 3.0f);
            draw_row_bg(b, mx, mw, ry, row_h, r, sel, hov);
            overlay_draw_text_shadow(b, mx + 32.0f, ry + 12.0f, 1.0f, rows[r].label,
                                     sel ? COL_TEXT_HI : COL_TEXT_MID, COL_SHADOW);
            if (rows[r].is_toggle) {
                bool on = rows[r].val > 0.5f;
                overlay_draw_text(b, control_x, ry + 12.0f, 1.0f, on ? "ENABLED" : "DISABLED",
                                  on ? COL_EMERALD : COL_TEXT_DIM);
                overlay_draw_toggle_pill(b, control_x + control_w - 50.0f, ry + 8.0f, 46.0f, 19.0f,
                                         on, COL_EMERALD, COL_PILL_OFF, COL_TEXT_HI);
            } else {
                float ratio = (rows[r].val - rows[r].min_v) / (rows[r].max_v - rows[r].min_v);
                char vstr[16];
                if (r == 6) snprintf(vstr, sizeof(vstr), "%d", (int)rows[r].val);
                else snprintf(vstr, sizeof(vstr), "%.2f", rows[r].val);
                draw_slider_control(b, control_x, ry, control_w, row_h - 3.0f, ratio, vstr, COL_CYAN);
            }
        }
    } else if (s_overlay.active_tab == TAB_KEYBINDS) {
        float row_h = 26.0f;
        for (int r = 0; r < MKB_ACT_COUNT; r++) {
            float ry = content_y + (float)r * row_h;
            bool sel = (s_overlay.selected_row == r);
            bool hov = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 2.0f);
            bool cap = (s_overlay.capturing_bind == r);
            draw_row_bg(b, mx, mw, ry, row_h, r, sel || cap, hov);
            overlay_draw_text_shadow(b, mx + 32.0f, ry + 6.0f, 1.0f,
                                     mkb_bind_action_label((MkbAction)r),
                                     (sel || cap) ? COL_TEXT_HI : COL_TEXT_MID, COL_SHADOW);

            float bx = control_x;
            float bw = 220.0f;
            float bh = row_h - 6.0f;
            const char *txt = cap ? "[ PRESS KEY / MOUSE ]" : mkb_bind_code_name(c->binds[r]);
            uint32_t bg = cap ? OVERLAY_RGBA(120, 53, 15, 220) : (hov ? COL_ROW_HOVER : COL_CTRL_BG);
            uint32_t bd = cap ? COL_AMBER : (sel ? COL_CYAN : COL_BORDER);
            uint32_t tc = cap ? COL_AMBER : COL_CYAN_BRIGHT;
            overlay_draw_rect(b, bx, ry + 2.0f, bw, bh, bg);
            overlay_draw_rect_outline(b, bx, ry + 2.0f, bw, bh, 1.0f, bd);
            float tw = overlay_measure_text(1.0f, txt);
            overlay_draw_text_shadow(b, bx + (bw - tw) * 0.5f, ry + 6.0f, 1.0f, txt, tc, COL_SHADOW);
        }
    } else if (s_overlay.active_tab == TAB_TELEMETRY) {
        float row_h = 32.0f;
        const char *labels[4] = {
            "Master Game Volume",
            "Mute Game Audio",
            "3D Spatial Audio (HRTF)",
            "Audio Buffer Depth"
        };
        for (int r = 0; r < 4; r++) {
            float ry = content_y + (float)r * row_h;
            bool sel = (s_overlay.selected_row == r);
            bool hov = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 3.0f);
            draw_row_bg(b, mx, mw, ry, row_h, r, sel, hov);
            overlay_draw_text_shadow(b, mx + 32.0f, ry + 9.0f, 1.0f, labels[r],
                                     sel ? COL_TEXT_HI : COL_TEXT_MID, COL_SHADOW);
            if (r == 0) {
                char vs[16];
                snprintf(vs, sizeof(vs), "%d%%", c->audio_volume);
                draw_slider_control(b, control_x, ry, control_w, row_h - 3.0f,
                                    (float)c->audio_volume / 100.0f, vs,
                                    c->audio_mute ? COL_TEXT_DIM : COL_CYAN);
            } else if (r == 1) {
                bool muted = c->audio_mute != 0;
                overlay_draw_text(b, control_x, ry + 9.0f, 1.0f, muted ? "MUTED" : "ACTIVE",
                                  muted ? COL_CRIMSON : COL_EMERALD);
                overlay_draw_toggle_pill(b, control_x + control_w - 50.0f, ry + 5.0f, 46.0f, 19.0f,
                                         muted, COL_CRIMSON, COL_EMERALD_BG, COL_TEXT_HI);
            } else if (r == 2) {
                bool hrtf = c->audio_hrtf != 0;
                overlay_draw_text(b, control_x, ry + 9.0f, 1.0f, hrtf ? "ENABLED" : "OFF (FAST)",
                                  hrtf ? COL_EMERALD : COL_AMBER);
                overlay_draw_toggle_pill(b, control_x + control_w - 50.0f, ry + 5.0f, 46.0f, 19.0f,
                                         hrtf, COL_EMERALD, COL_PILL_OFF, COL_TEXT_HI);
            } else {
                char dbuf[40];
                bool dirty = (s_boot_audio_bufs >= 0 && c->audio_buffer_count != s_boot_audio_bufs);
                snprintf(dbuf, sizeof(dbuf), "%d buffers%s", c->audio_buffer_count, dirty ? " [RESTART]" : "");
                draw_stepper_control(b, control_x, ry, control_w, row_h - 3.0f, dbuf,
                                     dirty ? COL_AMBER : COL_CYAN_BRIGHT, s_overlay.mouse_x, s_overlay.mouse_y);
            }
        }

        /* Lower Telemetry Deck: 2 Side-by-Side Tactical Cards */
        float deck_y = content_y + 138.0f;
        float deck_h = 160.0f;
        float lw = 344.0f;
        float rw = mw - 40.0f - lw - 12.0f;
        float lx = mx + 20.0f;
        float rx = lx + lw + 12.0f;

        draw_card_frame(b, lx, deck_y, lw, deck_h, "FRAME-TIME GRAPH (LINE = 60 FPS)");
        float hist[64];
        int hist_n = 0;
        gpu_world_get_frame_history(hist, 64, &hist_n);
        overlay_draw_sparkline(b, lx + 10.0f, deck_y + 32.0f, lw - 20.0f, 82.0f,
                               hist, hist_n, 0.0f, 50.0f, 16.67f,
                               COL_EMERALD, COL_AMBER, COL_CRIMSON, COL_CYAN_BRIGHT);
        char g1[64], g2[64];
        snprintf(g1, sizeof(g1), "FPS: %.1f   FRAME: %.2f ms", live_fps, live_ms);
        snprintf(g2, sizeof(g2), "DRAWS/FRAME: %u   SAMPLES: %d", draws_in_frame, hist_n);
        overlay_draw_text(b, lx + 10.0f, deck_y + 122.0f, 1.0f, g1, fps_status_color(live_fps));
        overlay_draw_text(b, lx + 10.0f, deck_y + 140.0f, 1.0f, g2, COL_TEXT_DIM);

        draw_card_frame(b, rx, deck_y, rw, deck_h, "SYSTEM DIAGNOSTICS");
        char adapter[128] = {0};
        gpu_world_get_adapter_name(adapter, sizeof(adapter));
        if (strlen(adapter) > 30) { adapter[27] = '.'; adapter[28] = '.'; adapter[29] = '.'; adapter[30] = '\0'; }
        char d1[64], d2[64], d3[64], d4[64], d5[64];
#ifdef _WIN32
        const char *api = "D3D11 + HLSL JIT";
#else
        const char *api = "OpenGL 4.3 + GLSL";
#endif
        snprintf(d1, sizeof(d1), "GPU:  %s", adapter[0] ? adapter : "Hardware GPU");
        snprintf(d2, sizeof(d2), "API:  %s", api);
        int is_169 = (strcmp(c->aspect, "16:9") == 0 ||
                      strcmp(c->aspect, "widescreen") == 0 ||
                      strcmp(c->aspect, "16/9") == 0);
        uint32_t int_w = 640u * boot_res_scale;
        uint32_t int_h = (boot_res_scale >= 2u && is_169) ? (int_w * 9u) / 16u : (480u * boot_res_scale);
        snprintf(d3, sizeof(d3), "INT:  %ux (%ux%u)", boot_res_scale, int_w, int_h);
        snprintf(d4, sizeof(d4), "OUT:  %ux%u  |  %s", screen_w, screen_h, c->cas ? "CAS ON" : "LINEAR");
        snprintf(d5, sizeof(d5), "CULL: %s  |  APU: %d%% %s",
                 c->occlusion_fast ? "FAST" : "EXACT",
                 c->audio_volume, c->audio_hrtf ? "HRTF" : "DRY");
        overlay_draw_text(b, rx + 10.0f, deck_y + 34.0f, 1.0f, d1, COL_CYAN_BRIGHT);
        overlay_draw_text(b, rx + 10.0f, deck_y + 56.0f, 1.0f, d2, COL_TEXT_MID);
        overlay_draw_text(b, rx + 10.0f, deck_y + 78.0f, 1.0f, d3, COL_TEXT_MID);
        overlay_draw_text(b, rx + 10.0f, deck_y + 100.0f, 1.0f, d4, COL_TEXT_MID);
        overlay_draw_text(b, rx + 10.0f, deck_y + 122.0f, 1.0f, d5, c->occlusion_fast ? COL_EMERALD : COL_TEXT_HI);
    } else {
        /* TAB_NETWORK */
        float row_h = 34.0f;
        float ry = content_y;
        bool sel = (s_overlay.selected_row == 0);
        bool hov = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, mx + 20.0f, ry, mw - 40.0f, row_h - 3.0f);
        draw_row_bg(b, mx, mw, ry, row_h, 0, sel, hov);
        overlay_draw_text_shadow(b, mx + 32.0f, ry + 10.0f, 1.0f,
                                 "Multi-Instance Port Offset [RESTART]", sel ? COL_TEXT_HI : COL_TEXT_MID, COL_SHADOW);
        char port_str[32];
        snprintf(port_str, sizeof(port_str), "+%d %s", c->net_port_base, c->net_port_base == 0 ? "(STD)" : "(ALT)");
        draw_stepper_control(b, control_x, ry, control_w, row_h - 3.0f, port_str, COL_CYAN_BRIGHT,
                             s_overlay.mouse_x, s_overlay.mouse_y);

        float deck_y = content_y + 46.0f;
        float deck_h = 224.0f;
        float lw = 344.0f;
        float rw = mw - 40.0f - lw - 12.0f;
        float lx = mx + 20.0f;
        float rx = lx + lw + 12.0f;

        draw_card_frame(b, lx, deck_y, lw, deck_h, "PROFILE & ADDRESSING");
        char p1[64], p2[64], p3[64], p4[64], p5[80];
        snprintf(p1, sizeof(p1), "CALLSIGN:  %s", c->player_name);
        snprintf(p2, sizeof(p2), "SESSION:   %s", c->session_name);
        snprintf(p3, sizeof(p3), "LAN IPv4:  %s", net_status.local_ip_str[0] ? net_status.local_ip_str : "0.0.0.0");
        snprintf(p4, sizeof(p4), "XNADDR:    %s", net_status.virtual_ip_str[0] ? net_status.virtual_ip_str : "127.0.0.1");
        snprintf(p5, sizeof(p5), "TARGET:    %s", net_status.connect_target[0] ? net_status.connect_target : "System Link Broadcast");
        overlay_draw_text(b, lx + 12.0f, deck_y + 38.0f, 1.0f, p1, COL_CYAN_BRIGHT);
        overlay_draw_text(b, lx + 12.0f, deck_y + 66.0f, 1.0f, p2, COL_TEXT_HI);
        overlay_draw_text(b, lx + 12.0f, deck_y + 94.0f, 1.0f, p3, COL_TEXT_MID);
        overlay_draw_text(b, lx + 12.0f, deck_y + 122.0f, 1.0f, p4, COL_TEXT_MID);
        overlay_draw_text(b, lx + 12.0f, deck_y + 150.0f, 1.0f, p5, COL_TEXT_DIM);

        draw_card_frame(b, rx, deck_y, rw, deck_h, "XNET HLE LINK STATUS");
        char s1[64], s2[64], s3[64], s4[64], s5[64];
        snprintf(s1, sizeof(s1), "ENGINE:    %s", net_status.initialized ? "ONLINE" : "STANDBY");
        snprintf(s2, sizeof(s2), "GAME UDP:  %u  |  DISC: %u",
                 net_status.bound_game_port ? net_status.bound_game_port : (uint16_t)(1000u + net_status.port_offset),
                 net_status.bound_disc_port ? net_status.bound_disc_port : (uint16_t)(1001u + net_status.port_offset));
        snprintf(s3, sizeof(s3), "BEACON:    UDP %u", (uint16_t)(3658u + net_status.port_offset));
        snprintf(s4, sizeof(s4), "SOCKETS:   %u  |  PEERS: %u  |  K:%u",
                 net_status.active_sockets, net_status.peer_count, net_status.registered_keys);
        snprintf(s5, sizeof(s5), "TX/RX:     %llu / %llu pkts",
                 (unsigned long long)net_status.packets_sent, (unsigned long long)net_status.packets_recv);
        overlay_draw_text(b, rx + 12.0f, deck_y + 38.0f, 1.0f, s1,
                          net_status.initialized ? COL_EMERALD : COL_TEXT_DIM);
        overlay_draw_text(b, rx + 12.0f, deck_y + 66.0f, 1.0f, s2, COL_TEXT_HI);
        overlay_draw_text(b, rx + 12.0f, deck_y + 94.0f, 1.0f, s3, COL_TEXT_MID);
        overlay_draw_text(b, rx + 12.0f, deck_y + 122.0f, 1.0f, s4, COL_TEXT_MID);
        overlay_draw_text(b, rx + 12.0f, deck_y + 150.0f, 1.0f, s5, COL_CYAN_BRIGHT);
        overlay_draw_text(b, rx + 12.0f, deck_y + 188.0f, 0.9f,
                          "Launch with /connect IP for Direct Join", COL_TEXT_DIM);
    }

    /* 6. Status Toast */
    if (s_overlay.status_timer > 0) {
        s_overlay.status_timer--;
        float ty = my + mh - 86.0f;
        float tw = overlay_measure_text(1.0f, s_overlay.status_msg) + 24.0f;
        overlay_draw_rect(b, mx + 20.0f, ty, tw, 20.0f, COL_CTRL_BG);
        overlay_draw_rect(b, mx + 20.0f, ty, 3.0f, 20.0f, s_overlay.status_col);
        overlay_draw_text(b, mx + 30.0f, ty + 4.0f, 1.0f, s_overlay.status_msg, s_overlay.status_col);
    }

    /* 7. Footer Buttons */
    float btn_y = my + mh - 60.0f;
    float btn_h = 34.0f;

    float save_x = mx + 20.0f;
    bool hov_save = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, save_x, btn_y, 210.0f, btn_h);
    overlay_draw_rect_grad_h(b, save_x, btn_y, 210.0f, btn_h,
                             hov_save ? COL_CYAN_BRIGHT : COL_CYAN, hov_save ? COL_CYAN : COL_CYAN_DARK);
    overlay_draw_rect_outline(b, save_x, btn_y, 210.0f, btn_h, 1.0f, COL_CYAN_BRIGHT);
    overlay_draw_text(b, save_x + 36.0f, btn_y + 11.0f, 1.0f, "APPLY & SAVE INI", COL_TEXT_DARK);

    float reset_x = mx + 242.0f;
    bool hov_reset = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, reset_x, btn_y, 165.0f, btn_h);
    overlay_draw_rect(b, reset_x, btn_y, 165.0f, btn_h, hov_reset ? COL_ROW_HOVER : COL_CTRL_BG);
    overlay_draw_rect_outline(b, reset_x, btn_y, 165.0f, btn_h, 1.0f, hov_reset ? COL_AMBER : COL_BORDER);
    overlay_draw_text(b, reset_x + 26.0f, btn_y + 11.0f, 1.0f, "RESET DEFAULTS", hov_reset ? COL_AMBER : COL_TEXT_HI);

    float close_x = mx + mw - 165.0f;
    bool hov_close = point_in_rect(s_overlay.mouse_x, s_overlay.mouse_y, close_x, btn_y, 145.0f, btn_h);
    overlay_draw_rect(b, close_x, btn_y, 145.0f, btn_h, hov_close ? COL_ROW_HOVER : COL_CTRL_BG);
    overlay_draw_rect_outline(b, close_x, btn_y, 145.0f, btn_h, 1.0f, hov_close ? COL_CYAN : COL_BORDER);
    overlay_draw_text(b, close_x + 28.0f, btn_y + 11.0f, 1.0f, "CLOSE (ESC)", COL_TEXT_HI);

    /* 8. Bottom Hotkey Bar */
    overlay_draw_rect(b, mx + 1.0f, my + mh - 20.0f, mw - 2.0f, 19.0f, OVERLAY_RGBA(5, 8, 15, 220));
    const char *keys = "F1/HOME: Menu  |  F9: Mouse Lock  |  F11: Fullscreen  |  F12: Shot  |  Arrows: Tune";
    float kw = overlay_measure_text(0.85f, keys);
    overlay_draw_text(b, mx + (mw - kw) * 0.5f, my + mh - 15.0f, 0.85f, keys, COL_TEXT_DIM);

    /* 9. Custom Holo-HUD Cursor (top-most) */
    if (show_cursor) {
        overlay_draw_cursor(b, (float)s_overlay.mouse_x, (float)s_overlay.mouse_y,
                            s_overlay.mouse_down, true);
    }

    return b;
}

#ifdef _WIN32
void overlay_render(ID3D11RenderTargetView *backbuffer_rtv, uint32_t screen_w, uint32_t screen_h)
{
    if (!backbuffer_rtv || !s_overlay.device || !s_overlay.context)
        return;
    const OverlayBatch *b = build_overlay_batch(screen_w, screen_h);
    if (!b || b->count == 0) return;
    UINT max_verts = OVERLAY_MAX_QUADS * 6;
    UINT vert_count = b->count > max_verts ? max_verts : b->count;

    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr = ID3D11DeviceContext_Map(s_overlay.context, (ID3D11Resource *)s_overlay.vb,
                                         0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr)) {
        memcpy(mapped.pData, b->vertices, vert_count * sizeof(OverlayVertex));
        ID3D11DeviceContext_Unmap(s_overlay.context, (ID3D11Resource *)s_overlay.vb, 0);
    } else {
        return;
    }

    if (screen_w != s_overlay.last_cb_w || screen_h != s_overlay.last_cb_h) {
        hr = ID3D11DeviceContext_Map(s_overlay.context, (ID3D11Resource *)s_overlay.cb_screen,
                                     0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
        if (SUCCEEDED(hr)) {
            float dim[4] = { (float)screen_w, (float)screen_h, 0.0f, 0.0f };
            memcpy(mapped.pData, dim, sizeof(dim));
            ID3D11DeviceContext_Unmap(s_overlay.context, (ID3D11Resource *)s_overlay.cb_screen, 0);
            s_overlay.last_cb_w = screen_w;
            s_overlay.last_cb_h = screen_h;
        }
    }

    ID3D11DeviceContext_OMSetRenderTargets(s_overlay.context, 1, &backbuffer_rtv, NULL);

    D3D11_VIEWPORT vp = {0};
    vp.Width = (float)screen_w;
    vp.Height = (float)screen_h;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(s_overlay.context, 1, &vp);

    UINT stride = sizeof(OverlayVertex);
    UINT offset = 0;
    ID3D11DeviceContext_IASetInputLayout(s_overlay.context, s_overlay.layout);
    ID3D11DeviceContext_IASetVertexBuffers(s_overlay.context, 0, 1, &s_overlay.vb, &stride, &offset);
    ID3D11DeviceContext_IASetPrimitiveTopology(s_overlay.context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    ID3D11DeviceContext_VSSetShader(s_overlay.context, s_overlay.vs, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(s_overlay.context, 0, 1, &s_overlay.cb_screen);

    ID3D11DeviceContext_PSSetShader(s_overlay.context, s_overlay.ps, NULL, 0);
    ID3D11DeviceContext_PSSetShaderResources(s_overlay.context, 0, 1, &s_overlay.atlas_srv);
    ID3D11DeviceContext_PSSetSamplers(s_overlay.context, 0, 1, &s_overlay.sampler);

    const float blend_factor[4] = { 0, 0, 0, 0 };
    ID3D11DeviceContext_OMSetBlendState(s_overlay.context, s_overlay.blend_state, blend_factor, 0xFFFFFFFF);
    ID3D11DeviceContext_OMSetDepthStencilState(s_overlay.context, NULL, 0);

    ID3D11DeviceContext_Draw(s_overlay.context, vert_count, 0);
}
#else
bool overlay_init_gl(void)
{
    static const char vertex[] =
        "#version 430 core\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(location = 1) in vec2 uv;\n"
        "layout(location = 2) in vec4 color;\n"
        "uniform vec2 screen_dim;\n"
        "out vec2 atlas_uv;\n"
        "out vec4 vertex_color;\n"
        "void main() {\n"
        "    vec2 ndc = pos * 2.0 / screen_dim - 1.0;\n"
        "    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
        "    atlas_uv = uv;\n"
        "    vertex_color = color;\n"
        "}\n";
    static const char fragment[] =
        "#version 430 core\n"
        "layout(binding = 0) uniform sampler2D atlas;\n"
        "in vec2 atlas_uv;\n"
        "in vec4 vertex_color;\n"
        "layout(location = 0) out vec4 frag_color;\n"
        "void main() {\n"
        "    frag_color = vertex_color * vec4(1.0, 1.0, 1.0, texture(atlas, atlas_uv).r);\n"
        "}\n";
    GLuint vs = gpu_gl_compile_shader(GL_VERTEX_SHADER, vertex, "overlay vertex");
    GLuint fs = gpu_gl_compile_shader(GL_FRAGMENT_SHADER, fragment, "overlay fragment");
    GLuint program = vs && fs ? gpu_gl_link_shaders(vs, fs, "overlay") : 0;
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    if (!program)
        return false;

    s_overlay.gl_program = program;
    s_overlay.gl_screen_dim = glGetUniformLocation(program, "screen_dim");
    glGenVertexArrays(1, &s_overlay.gl_vao);
    glGenBuffers(1, &s_overlay.gl_vbo);
    glBindVertexArray(s_overlay.gl_vao);
    glBindBuffer(GL_ARRAY_BUFFER, s_overlay.gl_vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex),
                          (const void *)offsetof(OverlayVertex, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex),
                          (const void *)offsetof(OverlayVertex, u));
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(OverlayVertex),
                          (const void *)offsetof(OverlayVertex, color));

    uint8_t atlas[128 * 128];
    overlay_font_build_atlas(atlas, 128, 128);
    glGenTextures(1, &s_overlay.gl_atlas);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_overlay.gl_atlas);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 128, 128, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    xbox_FramebufferWindowLockOverlay();
    load_overlay_config();
    overlay_batch_init(&s_overlay.batch, 2048);
    xbox_FramebufferWindowUnlockOverlay();
    return true;
}

void overlay_render_gl(uint32_t screen_w, uint32_t screen_h)
{
    if (!s_overlay.gl_program)
        return;

    xbox_FramebufferWindowLockOverlay();
    const OverlayBatch *b = build_overlay_batch(screen_w, screen_h);
    if (b && b->count) {
        glBindBuffer(GL_ARRAY_BUFFER, s_overlay.gl_vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)b->count * sizeof(OverlayVertex),
                     b->vertices, GL_STREAM_DRAW);
    }
    uint32_t count = b ? b->count : 0;
    xbox_FramebufferWindowUnlockOverlay();
    if (!count)
        return;

    glUseProgram(s_overlay.gl_program);
    glUniform2f(s_overlay.gl_screen_dim, (float)screen_w, (float)screen_h);
    glBindVertexArray(s_overlay.gl_vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_overlay.gl_atlas);
    glBindSampler(0, 0);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)count);
}
#endif
