// Software canvas: a 32-bit framebuffer with anti-aliased shapes.
//
// Every screen draws into one of these. On the PS4 it is copied into the SDL
// window surface; the desktop preview writes it to an image instead. Colours
// are 0xAARRGGBB; the alpha byte is the colour's opacity (0xFF is opaque).

#ifndef SL_UI_CANVAS_H
#define SL_UI_CANVAS_H

#include <stdint.h>

typedef struct
{
    uint32_t *px;      // w * h pixels, row after row, 0xFFRRGGBB
    int w, h;
    int clip_x0, clip_y0, clip_x1, clip_y1;   // drawing is limited to [x0, x1) x [y0, y1)
} sl_canvas;

typedef struct { float x, y; } sl_point;

#define SL_RGB(r, g, b)       (0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define SL_RGBA(r, g, b, a)   (((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define SL_HEX(hex)           (0xFF000000u | (uint32_t)(hex))
// Same colour with its opacity multiplied by a (0.0 to 1.0).
uint32_t sl_fade(uint32_t color, float a);

int  sl_canvas_init(sl_canvas *c, int w, int h);     // 0 on success
void sl_canvas_free(sl_canvas *c);
void sl_canvas_clip(sl_canvas *c, int x, int y, int w, int h);   // intersect with current clip
void sl_canvas_unclip(sl_canvas *c);                             // whole canvas again

void sl_clear(sl_canvas *c, uint32_t color);
void sl_blend_pixel(sl_canvas *c, int x, int y, uint32_t color, int coverage);  // coverage 0..255

// Rectangles. r is the corner radius in pixels; r >= h/2 gives a pill.
void sl_fill_rect(sl_canvas *c, int x, int y, int w, int h, uint32_t color);
void sl_fill_rrect(sl_canvas *c, float x, float y, float w, float h, float r, uint32_t color);
// Border of width t drawn inside the box (like CSS border with box-sizing: border-box).
void sl_stroke_rrect(sl_canvas *c, float x, float y, float w, float h, float r, float t, uint32_t color);
// Soft glow around a box (CSS box-shadow: 0 0 blur color).
void sl_glow_rrect(sl_canvas *c, float x, float y, float w, float h, float r, float blur, uint32_t color);

// Ring (or pie when r0 is 0) split into n segments, clockwise from the top.
// frac[i] is each segment's share of the full turn; together at most 1.
void sl_fill_ring(sl_canvas *c, float cx, float cy, float r0, float r1, int n,
                  const float *frac, const uint32_t *colors);

void sl_fill_circle(sl_canvas *c, float cx, float cy, float radius, uint32_t color);
void sl_stroke_circle(sl_canvas *c, float cx, float cy, float radius, float t, uint32_t color);

// Open polyline with round caps and joins, drawn once (no double blending at joints).
void sl_stroke_path(sl_canvas *c, const sl_point *pts, int n, float width, uint32_t color);
// Cubic Bezier from p0 to p3, flattened and stroked.
void sl_stroke_bezier(sl_canvas *c, sl_point p0, sl_point p1, sl_point p2, sl_point p3, float width, uint32_t color);

#endif
