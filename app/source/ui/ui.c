// Focus handling and shared controls. See ui.h.

#include "ui.h"
#include "font.h"
#include "theme.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Focus

void sl_ui_reset_hits(sl_ui *ui) { ui->nhits = 0; }

void sl_ui_add(sl_ui *ui, int id, float x, float y, float w, float h)
{
    if (ui->nhits >= SL_UI_MAX_HITS)
        return;
    sl_hit *h0 = &ui->hits[ui->nhits++];
    h0->id = id;
    h0->x = x;
    h0->y = y;
    h0->w = w;
    h0->h = h;
}

const sl_hit *sl_ui_hit(const sl_ui *ui, int id)
{
    for (int i = 0; i < ui->nhits; i++)
        if (ui->hits[i].id == id)
            return &ui->hits[i];
    return NULL;
}

int sl_ui_has(const sl_ui *ui, int id) { return sl_ui_hit(ui, id) != NULL; }

void sl_ui_settle(sl_ui *ui, int fallback)
{
    if (sl_ui_has(ui, ui->focus))
        return;
    if (sl_ui_has(ui, fallback))
        ui->focus = fallback;
    else if (ui->nhits > 0)
        ui->focus = ui->hits[0].id;
}

int sl_ui_move(sl_ui *ui, sl_input dir)
{
    const sl_hit *cur = sl_ui_hit(ui, ui->focus);
    if (!cur)
    {
        if (ui->nhits == 0)
            return 0;
        ui->focus = ui->hits[0].id;
        return 1;
    }
    float ccx = cur->x + cur->w / 2, ccy = cur->y + cur->h / 2;
    int best = -1;
    float best_score = 1e30f;
    for (int i = 0; i < ui->nhits; i++)
    {
        const sl_hit *h = &ui->hits[i];
        if (h->id == cur->id)
            continue;
        float hcx = h->x + h->w / 2, hcy = h->y + h->h / 2;
        float gap, cross;   // distance along the direction, and sideways offset
        if (dir == SL_IN_DOWN || dir == SL_IN_UP)
        {
            if (dir == SL_IN_DOWN ? hcy <= ccy + 1 : hcy >= ccy - 1)
                continue;
            gap = dir == SL_IN_DOWN ? h->y - (cur->y + cur->h) : cur->y - (h->y + h->h);
            // Overlapping columns count as straight ahead.
            float ov = fminf(cur->x + cur->w, h->x + h->w) - fmaxf(cur->x, h->x);
            cross = ov > 0 ? 0 : fabsf(hcx - ccx);
        }
        else
        {
            if (dir == SL_IN_RIGHT ? hcx <= ccx + 1 : hcx >= ccx - 1)
                continue;
            gap = dir == SL_IN_RIGHT ? h->x - (cur->x + cur->w) : cur->x - (h->x + h->w);
            float ov = fminf(cur->y + cur->h, h->y + h->h) - fmaxf(cur->y, h->y);
            cross = ov > 0 ? 0 : fabsf(hcy - ccy);
        }
        if (gap < -8)   // mostly behind us
            gap = fabsf(gap) * 4;
        float score = (gap > 0 ? gap : 0) + cross * 3;
        if (score < best_score)
        {
            best_score = score;
            best = i;
        }
    }
    if (best < 0)
        return 0;
    ui->focus = ui->hits[best].id;
    return 1;
}

// ---------------------------------------------------------------------------
// Drawing helpers

void sl_draw_focus(sl_canvas *c, float x, float y, float w, float h, float r, float t)
{
    // One look for the controller highlight everywhere: a strong glow and a
    // thick near-white ring. Selected items use a dim border instead, so the
    // highlight is never confused with them.
    (void)t;
    sl_glow_rrect(c, x, y, w, h, r, 22, SL_RGBA(90, 155, 255, 150));
    sl_stroke_rrect(c, x, y, w, h, r, 3, SL_C_FOCUS_RING);
}

void sl_draw_focus_around(sl_canvas *c, float x, float y, float w, float h, float r)
{
    sl_draw_focus(c, x - 4, y - 4, w + 8, h + 8, r + 4, 3);
}

void sl_draw_bar(sl_canvas *c, float x, float y, float w, float h, float r, float f,
                 uint32_t track, uint32_t fill)
{
    sl_fill_rrect(c, x, y, w, h, r, track);
    if (f > 1)
        f = 1;
    if (f > 0)
        sl_fill_rrect(c, x, y, w * f, h, r, fill);
}

void sl_draw_dim(sl_canvas *c, uint32_t color)
{
    sl_fill_rect(c, 0, 0, c->w, c->h, color);
}

void sl_draw_shadow(sl_canvas *c, float x, float y, float w, float h, float r, float dy, float blur, uint32_t color)
{
    // A glow whose centre is pushed down, plus the area under the box itself.
    sl_fill_rrect(c, x, y + dy, w, h, r, sl_fade(color, 0.5f));
    sl_glow_rrect(c, x, y + dy, w, h, r, blur, color);
}

void sl_draw_glyph(sl_canvas *c, sl_glyph g, float x, float y)
{
    if (g == SL_GLYPH_NONE)
        return;
    if (g == SL_GLYPH_R1)
    {
        sl_fill_rrect(c, x + 0.5f, y + 1.5f, 29, 19, 6.5f, SL_C_HINT_DISC);
        sl_stroke_rrect(c, x + 0.5f, y + 1.5f, 29, 19, 6.5f, 1, SL_C_R1_BORDER);
        sl_draw_text(c, SL_FONT_BOLD, 11, x + 15, y + 4, SL_ALIGN_CENTER, SL_C_TEXT_SOFT, "R1");
        return;
    }
    if (g == SL_GLYPH_OPTIONS)
    {
        // The OPTIONS button: a small pill with three lines, as on the controller.
        sl_fill_rrect(c, x + 0.5f, y + 1.5f, 29, 19, 9.5f, SL_C_HINT_DISC);
        sl_stroke_rrect(c, x + 0.5f, y + 1.5f, 29, 19, 9.5f, 1, SL_C_R1_BORDER);
        sl_draw_icon(c, "M5 7.5h12M5 11h12M5 14.5h12", x + 4, y, 22, 22, 1.6f, SL_C_TEXT_SOFT);
        return;
    }
    sl_fill_circle(c, x + 11, y + 11, 10, SL_C_HINT_DISC);
    switch (g)
    {
    case SL_GLYPH_CROSS:
        sl_draw_icon(c, "M7 7l8 8M15 7l-8 8", x, y, 22, 22, 2, SL_C_HINT_CROSS);
        break;
    case SL_GLYPH_CIRCLE:
        sl_stroke_circle(c, x + 11, y + 11, 5, 2, SL_C_HINT_CIRCLE);
        break;
    case SL_GLYPH_TRIANGLE:
        sl_draw_icon(c, "M11 6l5.5 9h-11z", x, y, 22, 22, 2, SL_C_HINT_TRIANGLE);
        break;
    case SL_GLYPH_SQUARE:
        sl_stroke_rrect(c, x + 5.5f, y + 5.5f, 11, 11, 0, 2, SL_HEX(0xd99ac8));
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// SVG path icons: M L H V C S A Z (and lower-case forms), flattened to lines.

#define MAX_PTS 512

typedef struct
{
    sl_canvas *c;
    float ox, oy, k, stroke;
    uint32_t color;
    sl_point pts[MAX_PTS];
    int n;
} path_out;

static void flush(path_out *o)
{
    if (o->n >= 2)
        sl_stroke_path(o->c, o->pts, o->n, o->stroke, o->color);
    else if (o->n == 1)   // a dot, like the "h.01" eyes of the USB icon
        sl_fill_circle(o->c, o->pts[0].x, o->pts[0].y, o->stroke * 0.5f, o->color);
    o->n = 0;
}

static void emit(path_out *o, float x, float y)
{
    if (o->n < MAX_PTS)
    {
        o->pts[o->n].x = o->ox + x * o->k;
        o->pts[o->n].y = o->oy + y * o->k;
        o->n++;
    }
}

static void cubic(path_out *o, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3)
{
    for (int i = 1; i <= 12; i++)
    {
        float t = i / 12.0f, u = 1 - t;
        emit(o, u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3,
                u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3);
    }
}

// SVG arc from (x0, y0) to (x, y), per the SVG spec's endpoint-to-centre conversion.
static void arc(path_out *o, float x0, float y0, float rx, float ry, float rot, int large, int sweep, float x, float y)
{
    if (rx == 0 || ry == 0)
    {
        emit(o, x, y);
        return;
    }
    rx = fabsf(rx);
    ry = fabsf(ry);
    float phi = rot * (float)M_PI / 180.0f, cp = cosf(phi), sp = sinf(phi);
    float dx = (x0 - x) / 2, dy = (y0 - y) / 2;
    float x1 = cp * dx + sp * dy, y1 = -sp * dx + cp * dy;
    float lam = (x1 * x1) / (rx * rx) + (y1 * y1) / (ry * ry);
    if (lam > 1)
    {
        rx *= sqrtf(lam);
        ry *= sqrtf(lam);
    }
    float num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    float den = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    float co = den > 0 ? sqrtf(fmaxf(0, num / den)) : 0;
    if (large == sweep)
        co = -co;
    float cxp = co * rx * y1 / ry, cyp = -co * ry * x1 / rx;
    float cx = cp * cxp - sp * cyp + (x0 + x) / 2, cy = sp * cxp + cp * cyp + (y0 + y) / 2;
    float a1 = atan2f((y1 - cyp) / ry, (x1 - cxp) / rx);
    float a2 = atan2f((-y1 - cyp) / ry, (-x1 - cxp) / rx);
    float da = a2 - a1;
    if (sweep && da < 0)
        da += 2 * (float)M_PI;
    if (!sweep && da > 0)
        da -= 2 * (float)M_PI;
    int steps = 4 + (int)(fabsf(da) * 6);
    for (int i = 1; i <= steps; i++)
    {
        float a = a1 + da * i / steps;
        float ex = rx * cosf(a), ey = ry * sinf(a);
        emit(o, cp * ex - sp * ey + cx, sp * ex + cp * ey + cy);
    }
}

static int read_num(const char **s, float *v)
{
    const char *p = *s;
    while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\t')
        p++;
    char *end;
    float f = strtof(p, &end);
    if (end == p)
        return 0;
    *v = f;
    *s = end;
    return 1;
}

static int read_flag(const char **s, int *v)
{
    const char *p = *s;
    while (*p == ' ' || *p == ',')
        p++;
    if (*p != '0' && *p != '1')
        return 0;
    *v = *p - '0';
    *s = p + 1;
    return 1;
}

void sl_draw_icon(sl_canvas *c, const char *path, float x, float y, float size, float view,
                  float stroke, uint32_t color)
{
    path_out o;
    o.c = c;
    o.ox = x;
    o.oy = y;
    o.k = size / view;
    o.stroke = stroke * o.k;
    o.color = color;
    o.n = 0;
    float cx = 0, cy = 0, sx = 0, sy = 0, lcx = 0, lcy = 0;   // current, subpath start, last control
    char cmd = 0;
    const char *p = path;
    for (;;)
    {
        while (*p == ' ' || *p == ',')
            p++;
        if (!*p)
            break;
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))
            cmd = *p++;
        int rel = cmd >= 'a';
        float bx = rel ? cx : 0, by = rel ? cy : 0;
        float a[7];
        switch (cmd | 0x20)
        {
        case 'm':
            if (!read_num(&p, &a[0]) || !read_num(&p, &a[1])) goto done;
            flush(&o);
            cx = sx = bx + a[0];
            cy = sy = by + a[1];
            emit(&o, cx, cy);
            cmd = rel ? 'l' : 'L';   // further pairs are lines
            break;
        case 'l':
            if (!read_num(&p, &a[0]) || !read_num(&p, &a[1])) goto done;
            cx = bx + a[0];
            cy = by + a[1];
            emit(&o, cx, cy);
            break;
        case 'h':
            if (!read_num(&p, &a[0])) goto done;
            cx = bx + a[0];
            emit(&o, cx, cy);
            break;
        case 'v':
            if (!read_num(&p, &a[0])) goto done;
            cy = (rel ? cy : 0) + a[0];
            emit(&o, cx, cy);
            break;
        case 'c':
            for (int i = 0; i < 6; i++)
                if (!read_num(&p, &a[i])) goto done;
            cubic(&o, cx, cy, bx + a[0], by + a[1], bx + a[2], by + a[3], bx + a[4], by + a[5]);
            lcx = bx + a[2];
            lcy = by + a[3];
            cx = bx + a[4];
            cy = by + a[5];
            break;
        case 's':
            for (int i = 0; i < 4; i++)
                if (!read_num(&p, &a[i])) goto done;
            cubic(&o, cx, cy, 2 * cx - lcx, 2 * cy - lcy, bx + a[0], by + a[1], bx + a[2], by + a[3]);
            lcx = bx + a[0];
            lcy = by + a[1];
            cx = bx + a[2];
            cy = by + a[3];
            break;
        case 'a':
        {
            int large, sweep;
            if (!read_num(&p, &a[0]) || !read_num(&p, &a[1]) || !read_num(&p, &a[2]) ||
                !read_flag(&p, &large) || !read_flag(&p, &sweep) || !read_num(&p, &a[5]) || !read_num(&p, &a[6]))
                goto done;
            arc(&o, cx, cy, a[0], a[1], a[2], large, sweep, bx + a[5], by + a[6]);
            cx = bx + a[5];
            cy = by + a[6];
            break;
        }
        case 'z':
            emit(&o, sx, sy);
            cx = sx;
            cy = sy;
            flush(&o);
            emit(&o, cx, cy);
            cmd = 0;
            while (*p == ' ')
                p++;
            if (*p && !((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')))
                goto done;
            break;
        default:
            goto done;
        }
        if ((cmd | 0x20) != 'c' && (cmd | 0x20) != 's')
        {
            lcx = cx;
            lcy = cy;
        }
    }
done:
    flush(&o);
}

// ---------------------------------------------------------------------------
// Controls

int sl_w_chip(sl_ui *ui, int id, float x, float y, float w, float h, sl_glyph g, const char *text, int font_px)
{
    sl_canvas *c = ui->c;
    int gw = g == SL_GLYPH_NONE ? 0 : g == SL_GLYPH_R1 ? 30 : 22;
    int tw = sl_text_width(SL_FONT_REGULAR, font_px, text);
    if (w <= 0)
        w = 9 + gw + (gw ? 8 : 9) + tw + 15;
    int focus = sl_ui_is_focus(ui, id);
    sl_fill_rrect(c, x, y, w, h, h / 2, SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, h / 2, 1, SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, x, y, w, h, h / 2);
    float gx = x + (g == SL_GLYPH_R1 ? 9 : 18);
    sl_draw_glyph(c, g, gx, y + (h - 22) / 2);
    int lh = sl_line_height(SL_FONT_REGULAR, font_px);
    float tx = gw ? gx + gw + 8 : x + (w - tw) / 2;
    sl_draw_text(c, SL_FONT_REGULAR, font_px, tx, y + (h - lh) / 2, SL_ALIGN_LEFT, SL_C_TEXT, text);
    sl_ui_add(ui, id, x, y, w, h);
    return (int)w;
}

int sl_w_pill(sl_ui *ui, int id, float x, float y, const char *text, int on)
{
    sl_canvas *c = ui->c;
    sl_font_id f = on ? SL_FONT_SEMIBOLD : SL_FONT_REGULAR;
    int w = sl_text_width(f, 16, text) + 42, h = 40;
    int focus = sl_ui_is_focus(ui, id);
    sl_fill_rrect(c, x, y, w, h, 20, on ? SL_C_TAB_ACTIVE_BG : SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, 20, 1, on ? SL_C_TAB_ACTIVE_BG : SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, x, y, w, h, 20);
    sl_draw_text(c, f, 16, x + 21, y + 9, SL_ALIGN_LEFT, on ? SL_C_TEXT_ON_LIGHT : SL_C_TEXT_SOFT, text);
    sl_ui_add(ui, id, x, y, w, h);
    return w;
}

void sl_w_select(sl_ui *ui, int id, float x, float y, float w, float h, const char *label, const char *value)
{
    sl_canvas *c = ui->c;
    int focus = sl_ui_is_focus(ui, id);
    sl_fill_rrect(c, x, y, w, h, h / 2, SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, h / 2, 1, SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, x, y, w, h, h / 2);
    float tx = x + 17;
    if (label && *label)
    {
        int lw = sl_draw_text(c, SL_FONT_REGULAR, 15, tx, y + (h - 21) / 2, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, label);
        tx += lw + 12;
    }
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 16, tx, y + (h - 22) / 2, (int)(x + w - 30 - tx), SL_C_TEXT, value);
    sl_point pts[3] = { { x + w - 29.5f, y + h / 2 - 2.2f }, { x + w - 25, y + h / 2 + 2.3f }, { x + w - 20.5f, y + h / 2 - 2.2f } };
    sl_stroke_path(c, pts, 3, 1.8f, SL_C_TEXT);
    sl_ui_add(ui, id, x, y, w, h);
}

void sl_w_check(sl_ui *ui, int id, float x, float y, const char *label, int on, int font_px, uint32_t label_color)
{
    sl_canvas *c = ui->c;
    int focus = sl_ui_is_focus(ui, id);
    int lh = sl_line_height(SL_FONT_REGULAR, font_px);
    float by = y + (lh - 18) / 2.0f;
    if (on)
    {
        sl_fill_rrect(c, x, by, 18, 18, 3, SL_C_CHECKBOX);
        sl_point tick[3] = { { x + 4.5f, by + 9.0f }, { x + 7.8f, by + 12.5f }, { x + 13.5f, by + 4.5f } };
        sl_stroke_path(c, tick, 3, 2.2f, SL_RGB(255, 255, 255));
    }
    else
    {
        sl_fill_rrect(c, x, by, 18, 18, 3, SL_RGB(255, 255, 255));
        sl_stroke_rrect(c, x, by, 18, 18, 3, 1, SL_RGB(118, 118, 118));
    }
    int tw = sl_draw_text(c, SL_FONT_REGULAR, font_px, x + 26, y, SL_ALIGN_LEFT, focus ? SL_C_TEXT_BRIGHT : label_color, label);
    if (focus)
        sl_draw_focus(c, x - 8, y - 5, 26 + tw + 16, lh + 10, 10, 2);
    sl_ui_add(ui, id, x - 8, y - 5, 26 + tw + 16, lh + 10);
}

void sl_w_toggle(sl_ui *ui, int id, float x, float y, int on)
{
    sl_canvas *c = ui->c;
    if (sl_ui_is_focus(ui, id))
        sl_draw_focus(c, x - 4, y - 4, 72, 44, 22, 2);
    sl_fill_rrect(c, x, y, 64, 36, 18, on ? SL_C_CHECKBOX : SL_RGB(42, 54, 84));
    sl_fill_circle(c, x + (on ? 32 : 4) + 14, y + 18, 14, SL_C_TEXT_BRIGHT);
    sl_ui_add(ui, id, x, y, 64, 36);
}
