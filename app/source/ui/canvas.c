// Software canvas with anti-aliased shapes. See canvas.h.
//
// Shapes are drawn with signed distance functions: for every pixel near an
// edge we work out how far its centre is from the shape's outline and turn
// that into a coverage between 0 and 1. That gives smooth edges on rounded
// boxes, circles and strokes without a GPU.

#include "canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int   mini(int a, int b) { return a < b ? a : b; }
static inline int   maxi(int a, int b) { return a > b ? a : b; }

uint32_t sl_fade(uint32_t color, float a)
{
    uint32_t alpha = (uint32_t)((float)(color >> 24) * clampf(a, 0.0f, 1.0f) + 0.5f);
    return (alpha << 24) | (color & 0x00FFFFFFu);
}

int sl_canvas_init(sl_canvas *c, int w, int h)
{
    c->px = (uint32_t *)malloc((size_t)w * (size_t)h * 4);
    if (!c->px)
        return -1;
    c->w = w;
    c->h = h;
    sl_canvas_unclip(c);
    return 0;
}

void sl_canvas_free(sl_canvas *c)
{
    free(c->px);
    c->px = NULL;
}

void sl_canvas_unclip(sl_canvas *c)
{
    c->clip_x0 = 0;
    c->clip_y0 = 0;
    c->clip_x1 = c->w;
    c->clip_y1 = c->h;
}

void sl_canvas_clip(sl_canvas *c, int x, int y, int w, int h)
{
    c->clip_x0 = maxi(c->clip_x0, x);
    c->clip_y0 = maxi(c->clip_y0, y);
    c->clip_x1 = mini(c->clip_x1, x + w);
    c->clip_y1 = mini(c->clip_y1, y + h);
}

void sl_clear(sl_canvas *c, uint32_t color)
{
    size_t n = (size_t)c->w * (size_t)c->h;
    for (size_t i = 0; i < n; i++)
        c->px[i] = color | 0xFF000000u;
}

// Blend color over the pixel. alpha is 0..255 and already includes coverage.
static inline void blend_at(uint32_t *dst, uint32_t color, uint32_t alpha)
{
    if (alpha == 0)
        return;
    if (alpha >= 255)
    {
        *dst = color | 0xFF000000u;
        return;
    }
    uint32_t d = *dst;
    uint32_t inv = 255 - alpha;
    uint32_t rb = (((color & 0xFF00FFu) * alpha + (d & 0xFF00FFu) * inv + 0x800080u) >> 8) & 0xFF00FFu;
    uint32_t g  = (((color & 0x00FF00u) * alpha + (d & 0x00FF00u) * inv + 0x008000u) >> 8) & 0x00FF00u;
    *dst = 0xFF000000u | rb | g;
}

void sl_blend_pixel(sl_canvas *c, int x, int y, uint32_t color, int coverage)
{
    if (x < c->clip_x0 || y < c->clip_y0 || x >= c->clip_x1 || y >= c->clip_y1)
        return;
    uint32_t a = ((color >> 24) * (uint32_t)coverage + 127) / 255;
    blend_at(&c->px[(size_t)y * c->w + x], color, a);
}

static void fill_span(sl_canvas *c, int y, int x0, int x1, uint32_t color)
{
    if (y < c->clip_y0 || y >= c->clip_y1)
        return;
    x0 = maxi(x0, c->clip_x0);
    x1 = mini(x1, c->clip_x1);
    uint32_t *row = &c->px[(size_t)y * c->w];
    uint32_t a = color >> 24;
    for (int x = x0; x < x1; x++)
        blend_at(&row[x], color, a);
}

void sl_fill_rect(sl_canvas *c, int x, int y, int w, int h, uint32_t color)
{
    for (int yy = maxi(y, c->clip_y0); yy < mini(y + h, c->clip_y1); yy++)
        fill_span(c, yy, x, x + w, color);
}

// Signed distance from (px, py) to a rounded box: negative inside.
static inline float sd_rrect(float px, float py, float cx, float cy, float hw, float hh, float r)
{
    float qx = fabsf(px - cx) - (hw - r);
    float qy = fabsf(py - cy) - (hh - r);
    float ox = qx > 0 ? qx : 0;
    float oy = qy > 0 ? qy : 0;
    float inside = qx > qy ? qx : qy;
    if (inside > 0)
        inside = 0;
    return sqrtf(ox * ox + oy * oy) + inside - r;
}

static inline float cover(float d) { return clampf(0.5f - d, 0.0f, 1.0f); }

void sl_fill_rrect(sl_canvas *c, float x, float y, float w, float h, float r, uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;
    r = clampf(r, 0.0f, fminf(w, h) * 0.5f);
    float cx = x + w * 0.5f, cy = y + h * 0.5f, hw = w * 0.5f, hh = h * 0.5f;
    int y0 = maxi((int)floorf(y), c->clip_y0), y1 = mini((int)ceilf(y + h), c->clip_y1);
    int x0 = maxi((int)floorf(x), c->clip_x0), x1 = mini((int)ceilf(x + w), c->clip_x1);
    uint32_t a = color >> 24;

    for (int py = y0; py < y1; py++)
    {
        float fy = py + 0.5f;
        uint32_t *row = &c->px[(size_t)py * c->w];
        // Rows away from the corners and the top/bottom edge: only the left and
        // right ends need anti-aliasing, the inside is a solid span.
        if (fy - 0.5f >= y + r && fy + 0.5f <= y + h - r)
        {
            int solid0 = (int)ceilf(x), solid1 = (int)floorf(x + w);
            for (int px = x0; px < x1; px++)
            {
                if (px >= solid0 && px < solid1)
                {
                    int end = mini(solid1, x1);
                    for (; px < end; px++)
                        blend_at(&row[px], color, a);
                    px--;
                    continue;
                }
                float cov = cover(sd_rrect(px + 0.5f, fy, cx, cy, hw, hh, r));
                blend_at(&row[px], color, (uint32_t)(a * cov + 0.5f));
            }
            continue;
        }
        for (int px = x0; px < x1; px++)
        {
            float cov = cover(sd_rrect(px + 0.5f, fy, cx, cy, hw, hh, r));
            if (cov > 0)
                blend_at(&row[px], color, (uint32_t)(a * cov + 0.5f));
        }
    }
}

void sl_stroke_rrect(sl_canvas *c, float x, float y, float w, float h, float r, float t, uint32_t color)
{
    if (w <= 0 || h <= 0 || t <= 0)
        return;
    r = clampf(r, 0.0f, fminf(w, h) * 0.5f);
    float cx = x + w * 0.5f, cy = y + h * 0.5f, hw = w * 0.5f, hh = h * 0.5f;
    float ir = r - t > 0 ? r - t : 0;
    int y0 = maxi((int)floorf(y), c->clip_y0), y1 = mini((int)ceilf(y + h), c->clip_y1);
    int x0 = maxi((int)floorf(x), c->clip_x0), x1 = mini((int)ceilf(x + w), c->clip_x1);
    uint32_t a = color >> 24;
    int skip0 = (int)ceilf(x + t + r), skip1 = (int)floorf(x + w - t - r);

    for (int py = y0; py < y1; py++)
    {
        float fy = py + 0.5f;
        uint32_t *row = &c->px[(size_t)py * c->w];
        int middle = fy - 0.5f >= y + t + r && fy + 0.5f <= y + h - t - r;
        for (int px = x0; px < x1; px++)
        {
            if (middle && px >= skip0 && px < skip1)
            {
                px = skip1 - 1;   // the inside of the border is untouched
                continue;
            }
            float fx = px + 0.5f;
            float outer = cover(sd_rrect(fx, fy, cx, cy, hw, hh, r));
            if (outer <= 0)
                continue;
            float inner = cover(sd_rrect(fx, fy, cx, cy, hw - t, hh - t, ir));
            float cov = outer - inner;
            if (cov > 0)
                blend_at(&row[px], color, (uint32_t)(a * cov + 0.5f));
        }
    }
}

void sl_glow_rrect(sl_canvas *c, float x, float y, float w, float h, float r, float blur, uint32_t color)
{
    // A Gaussian blur of the box seen from outside it: about half strength at
    // the edge, fading to nothing at `blur` pixels away (CSS uses sigma = blur / 2).
    float sigma = blur * 0.5f;
    r = clampf(r, 0.0f, fminf(w, h) * 0.5f);
    float cx = x + w * 0.5f, cy = y + h * 0.5f, hw = w * 0.5f, hh = h * 0.5f;
    int y0 = maxi((int)floorf(y - blur), c->clip_y0), y1 = mini((int)ceilf(y + h + blur), c->clip_y1);
    int x0 = maxi((int)floorf(x - blur), c->clip_x0), x1 = mini((int)ceilf(x + w + blur), c->clip_x1);
    uint32_t a = color >> 24;
    for (int py = y0; py < y1; py++)
    {
        uint32_t *row = &c->px[(size_t)py * c->w];
        for (int px = x0; px < x1; px++)
        {
            float d = sd_rrect(px + 0.5f, py + 0.5f, cx, cy, hw, hh, r);
            if (d <= 0)
                continue;   // the box itself is drawn over this part
            float k = d / sigma;
            float g = 0.5f * expf(-0.5f * k * k * 1.6f);
            blend_at(&row[px], color, (uint32_t)(a * g + 0.5f));
        }
    }
}

void sl_fill_circle(sl_canvas *c, float cx, float cy, float radius, uint32_t color)
{
    sl_fill_rrect(c, cx - radius, cy - radius, radius * 2, radius * 2, radius, color);
}

void sl_stroke_circle(sl_canvas *c, float cx, float cy, float radius, float t, uint32_t color)
{
    // Centred on the radius, like an SVG stroke.
    float ro = radius + t * 0.5f;
    sl_stroke_rrect(c, cx - ro, cy - ro, ro * 2, ro * 2, ro, t, color);
}

// ---------------------------------------------------------------------------
// Strokes along paths. Coverage of each segment (a capsule) goes into an 8-bit
// mask with max(), then the mask is blended once, so joints are not darker.

static float dist_to_segment(float px, float py, sl_point a, sl_point b)
{
    float vx = b.x - a.x, vy = b.y - a.y;
    float wx = px - a.x, wy = py - a.y;
    float len2 = vx * vx + vy * vy;
    float t = len2 > 0 ? clampf((wx * vx + wy * vy) / len2, 0.0f, 1.0f) : 0.0f;
    float dx = wx - vx * t, dy = wy - vy * t;
    return sqrtf(dx * dx + dy * dy);
}

void sl_stroke_path(sl_canvas *c, const sl_point *pts, int n, float width, uint32_t color)
{
    if (n < 2)
        return;
    float hw = width * 0.5f;
    float minx = pts[0].x, maxx = pts[0].x, miny = pts[0].y, maxy = pts[0].y;
    for (int i = 1; i < n; i++)
    {
        minx = fminf(minx, pts[i].x); maxx = fmaxf(maxx, pts[i].x);
        miny = fminf(miny, pts[i].y); maxy = fmaxf(maxy, pts[i].y);
    }
    int bx0 = maxi((int)floorf(minx - hw - 1), c->clip_x0);
    int by0 = maxi((int)floorf(miny - hw - 1), c->clip_y0);
    int bx1 = mini((int)ceilf(maxx + hw + 1), c->clip_x1);
    int by1 = mini((int)ceilf(maxy + hw + 1), c->clip_y1);
    if (bx1 <= bx0 || by1 <= by0)
        return;
    int mw = bx1 - bx0, mh = by1 - by0;
    uint8_t *mask = (uint8_t *)calloc((size_t)mw * (size_t)mh, 1);
    if (!mask)
        return;

    for (int i = 0; i + 1 < n; i++)
    {
        sl_point a = pts[i], b = pts[i + 1];
        int sx0 = maxi((int)floorf(fminf(a.x, b.x) - hw - 1), bx0);
        int sx1 = mini((int)ceilf(fmaxf(a.x, b.x) + hw + 1), bx1);
        int sy0 = maxi((int)floorf(fminf(a.y, b.y) - hw - 1), by0);
        int sy1 = mini((int)ceilf(fmaxf(a.y, b.y) + hw + 1), by1);
        for (int py = sy0; py < sy1; py++)
            for (int px = sx0; px < sx1; px++)
            {
                float cov = clampf(hw + 0.5f - dist_to_segment(px + 0.5f, py + 0.5f, a, b), 0.0f, 1.0f);
                uint8_t v = (uint8_t)(cov * 255.0f + 0.5f);
                uint8_t *m = &mask[(size_t)(py - by0) * mw + (px - bx0)];
                if (v > *m)
                    *m = v;
            }
    }

    uint32_t a = color >> 24;
    for (int py = by0; py < by1; py++)
    {
        uint32_t *row = &c->px[(size_t)py * c->w];
        const uint8_t *m = &mask[(size_t)(py - by0) * mw];
        for (int px = bx0; px < bx1; px++)
            if (m[px - bx0])
                blend_at(&row[px], color, (a * m[px - bx0] + 127) / 255);
    }
    free(mask);
}

void sl_stroke_bezier(sl_canvas *c, sl_point p0, sl_point p1, sl_point p2, sl_point p3, float width, uint32_t color)
{
    enum { STEPS = 96 };
    sl_point pts[STEPS + 1];
    for (int i = 0; i <= STEPS; i++)
    {
        float t = (float)i / STEPS, u = 1.0f - t;
        float b0 = u * u * u, b1 = 3 * u * u * t, b2 = 3 * u * t * t, b3 = t * t * t;
        pts[i].x = b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x;
        pts[i].y = b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y;
    }
    sl_stroke_path(c, pts, STEPS + 1, width, color);
}

// Which segment an angle (0 at the top, growing clockwise, 0..1 turns) is in.
static int ring_seg(float t, const float *ends, int n)
{
    for (int i = 0; i < n; i++)
        if (t < ends[i])
            return i;
    return -1;
}

void sl_fill_ring(sl_canvas *c, float cx, float cy, float r0, float r1, int n,
                  const float *frac, const uint32_t *colors)
{
    if (n <= 0 || n > 32)
        return;
    float ends[32], sum = 0;
    for (int i = 0; i < n; i++)
    {
        sum += frac[i];
        ends[i] = sum;
    }
    const float turn = 6.28318530718f;
    int x0 = maxi((int)floorf(cx - r1 - 1), c->clip_x0), x1 = mini((int)ceilf(cx + r1 + 1), c->clip_x1);
    int y0 = maxi((int)floorf(cy - r1 - 1), c->clip_y0), y1 = mini((int)ceilf(cy + r1 + 1), c->clip_y1);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
        {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
            if (d > r1 + 1 || d < r0 - 1)
                continue;
            float t = atan2f(dx, -dy) / turn;
            if (t < 0)
                t += 1;
            int s = ring_seg(t, ends, n);
            // Distance in pixels to the nearest segment boundary.
            float near = 1e9f;
            for (int i = 0; i < n; i++)
            {
                float e = fabsf(t - ends[i]);
                if (e > 0.5f) e = 1 - e;
                if (e * turn * d < near) near = e * turn * d;
            }
            if (s >= 0 && near > 1.5f && d > r0 + 1 && d < r1 - 1)
            {
                sl_blend_pixel(c, x, y, colors[s], 255);
                continue;
            }
            // Edge pixel: 4 x 4 samples.
            float rs = 0, gs = 0, bs = 0;
            int cnt = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++)
                {
                    float px = x + (sx + 0.5f) / 4 - cx, py = y + (sy + 0.5f) / 4 - cy;
                    float dd = sqrtf(px * px + py * py);
                    if (dd < r0 || dd > r1)
                        continue;
                    float tt = atan2f(px, -py) / turn;
                    if (tt < 0)
                        tt += 1;
                    int k = ring_seg(tt, ends, n);
                    if (k < 0)
                        continue;
                    rs += (colors[k] >> 16) & 255;
                    gs += (colors[k] >> 8) & 255;
                    bs += colors[k] & 255;
                    cnt++;
                }
            if (cnt)
                sl_blend_pixel(c, x, y, SL_RGB((int)(rs / cnt + 0.5f), (int)(gs / cnt + 0.5f), (int)(bs / cnt + 0.5f)),
                               cnt * 255 / 16);
        }
}
