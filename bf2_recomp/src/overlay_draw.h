#ifndef OVERLAY_DRAW_H
#define OVERLAY_DRAW_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pack 8-bit R,G,B,A channels into little-endian RGBA8 (0xAABBGGRR in memory) */
#define OVERLAY_RGBA(r, g, b, a) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

typedef struct {
    float x, y;
    float u, v;
    uint32_t color; /* RGBA8 (0xAABBGGRR in memory on x86 little endian) */
} OverlayVertex;

typedef struct {
    OverlayVertex *vertices;
    uint32_t count;
    uint32_t capacity;
} OverlayBatch;

/* Initialize batch with capacity for initial_quads */
void overlay_batch_init(OverlayBatch *batch, uint32_t initial_quads);

/* Reset vertex count to 0 without freeing memory */
void overlay_batch_clear(OverlayBatch *batch);

/* Free allocated vertex array */
void overlay_batch_free(OverlayBatch *batch);

/* Reserve capacity for additional quads */
void overlay_batch_reserve(OverlayBatch *batch, uint32_t additional_quads);

/* Draw solid colored filled rectangle */
void overlay_draw_rect(OverlayBatch *batch, float x, float y, float w, float h, uint32_t color);

/* Draw vertically shaded gradient rectangle (top_col -> bot_col) */
void overlay_draw_rect_grad_v(OverlayBatch *batch, float x, float y, float w, float h, uint32_t top_col, uint32_t bot_col);

/* Draw horizontally shaded gradient rectangle (left_col -> right_col) */
void overlay_draw_rect_grad_h(OverlayBatch *batch, float x, float y, float w, float h, uint32_t left_col, uint32_t right_col);

/* Draw rectangle outline */
void overlay_draw_rect_outline(OverlayBatch *batch, float x, float y, float w, float h, float thickness, uint32_t color);

/* Draw tactical corner brackets around a rectangle */
void overlay_draw_corner_brackets(OverlayBatch *batch, float x, float y, float w, float h, float arm, float thick, uint32_t color);

/* Draw formatted text string using embedded 8x12 font atlas */
void overlay_draw_text(OverlayBatch *batch, float x, float y, float scale, const char *text, uint32_t color);

/* Draw text with a 1px drop shadow for high contrast over gradients */
void overlay_draw_text_shadow(OverlayBatch *batch, float x, float y, float scale, const char *text, uint32_t color, uint32_t shadow_color);

/* Measure pixel width of the longest line of text */
float overlay_measure_text(float scale, const char *text);

/* Draw a sleek sliding pill toggle switch */
void overlay_draw_toggle_pill(OverlayBatch *batch, float x, float y, float w, float h, bool on, uint32_t on_col, uint32_t off_col, uint32_t knob_col);

/* Draw a frame-time sparkline bar chart with a reference target line */
void overlay_draw_sparkline(OverlayBatch *batch, float x, float y, float w, float h,
                            const float *samples, int count, float min_v, float max_v, float ref_v,
                            uint32_t bar_good, uint32_t bar_warn, uint32_t bar_bad, uint32_t ref_col);

/* Draw arbitrary colored triangle using solid white atlas texel */
void overlay_draw_tri(OverlayBatch *batch, float x0, float y0, float x1, float y1, float x2, float y2,
                      uint32_t c0, uint32_t c1, uint32_t c2);

/* Draw custom Star Wars Holo-HUD pointer cursor with exact hotspot at (x, y) */
void overlay_draw_cursor(OverlayBatch *batch, float x, float y, bool pressed, bool overlay_active);

/* Generates 128x128 8-bit luminance texture atlas */
void overlay_font_build_atlas(uint8_t *atlas_out, uint32_t width, uint32_t height);

#ifdef __cplusplus
}
#endif

#endif /* OVERLAY_DRAW_H */
