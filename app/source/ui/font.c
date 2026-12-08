// Text drawing with FreeType. See font.h.
//
// Each (font, size) pair gets its own FreeType face and a cache of rendered
// glyphs, so a frame only rasterises glyphs it has never drawn before.

#include "font.h"

#ifdef __PS4__
// OpenOrbis declares the system FreeType's functions in its own header.
#include <proto-include.h>
#else
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *k_files[SL_FONT_COUNT] = {
    "SourceSans3-Light.ttf",
    "SourceSans3-Regular.ttf",
    "SourceSans3-Semibold.ttf",
    "SourceSans3-Bold.ttf",
    "mononoki-Bold.ttf",
    "mononoki-Regular.ttf",
};

typedef struct
{
    uint8_t loaded;
    int16_t left, top;          // bitmap offset from the pen position and baseline
    uint16_t w, h;
    float advance;              // pixels, unhinted (as a browser lays text out)
    uint8_t *bitmap;            // w * h coverage values
} glyph;

typedef struct
{
    sl_font_id font;
    int px;
    FT_Face face;
    int ascent, line_height;    // CSS line box: rounded ascent + rounded descent
    glyph *pages[256];          // glyphs by code point: page = cp >> 8 (Basic Multilingual Plane)
} sized_face;

#define MAX_SIZES 64

static FT_Library    g_ft;
static int           g_ft_ready;
static unsigned char *g_data[SL_FONT_COUNT];
static long          g_size[SL_FONT_COUNT];
static sized_face    g_sizes[MAX_SIZES];
static int           g_nsizes;
static char          g_error[600];

const char *sl_font_error(void) { return g_error; }

static unsigned char *read_file(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = (unsigned char *)malloc(n > 0 ? (size_t)n : 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n)
    {
        free(buf);
        buf = NULL;
    }
    fclose(f);
    *len = n;
    return buf;
}

int sl_font_init(const char *dir)
{
    if (FT_Init_FreeType(&g_ft) != 0)
    {
        snprintf(g_error, sizeof(g_error), "FreeType did not start");
        return -1;
    }
    g_ft_ready = 1;
    for (int i = 0; i < SL_FONT_COUNT; i++)
    {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, k_files[i]);
        g_data[i] = read_file(path, &g_size[i]);
        if (!g_data[i])
        {
            snprintf(g_error, sizeof(g_error), "could not read %s", path);
            return -1;
        }
    }
    return 0;
}

void sl_font_shutdown(void)
{
    for (int i = 0; i < g_nsizes; i++)
    {
        for (int p = 0; p < 256; p++)
        {
            glyph *page = g_sizes[i].pages[p];
            if (!page)
                continue;
            for (int k = 0; k < 256; k++)
                free(page[k].bitmap);
            free(page);
        }
        FT_Done_Face(g_sizes[i].face);
    }
    g_nsizes = 0;
    for (int i = 0; i < SL_FONT_COUNT; i++)
    {
        free(g_data[i]);
        g_data[i] = NULL;
    }
    if (g_ft_ready)
        FT_Done_FreeType(g_ft);
    g_ft_ready = 0;
}

static sized_face *get_size(sl_font_id font, int px)
{
    for (int i = 0; i < g_nsizes; i++)
        if (g_sizes[i].font == font && g_sizes[i].px == px)
            return &g_sizes[i];
    if (g_nsizes == MAX_SIZES || !g_data[font])
        return NULL;
    sized_face *s = &g_sizes[g_nsizes];
    memset(s, 0, sizeof(*s));
    if (FT_New_Memory_Face(g_ft, g_data[font], g_size[font], 0, &s->face) != 0)
        return NULL;
    FT_Set_Pixel_Sizes(s->face, 0, (FT_UInt)px);
    float upm = (float)s->face->units_per_EM;
    int asc  = (int)lroundf((float)s->face->ascender * px / upm);
    int desc = (int)lroundf((float)-s->face->descender * px / upm);
    int gap  = (int)lroundf((float)(s->face->height - s->face->ascender + s->face->descender) * px / upm);
    if (gap < 0)
        gap = 0;
    s->ascent = asc + gap / 2;
    s->line_height = asc + desc + gap;
    s->font = font;
    s->px = px;
    g_nsizes++;
    return s;
}

static const glyph *get_glyph(sized_face *s, uint32_t cp)
{
    if (cp > 0xFFFF)
        cp = '?';
    glyph **page = &s->pages[cp >> 8];
    if (!*page)
    {
        *page = (glyph *)calloc(256, sizeof(glyph));
        if (!*page)
            return NULL;
    }
    glyph *g = &(*page)[cp & 0xFF];
    if (g->loaded)
        return g;
    g->loaded = 1;
    FT_UInt index = FT_Get_Char_Index(s->face, cp);
    if (FT_Load_Glyph(s->face, index, FT_LOAD_TARGET_LIGHT) != 0)
        return g;
    FT_GlyphSlot slot = s->face->glyph;
    g->advance = (float)slot->linearHoriAdvance / 65536.0f;
    if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0)
        return g;
    FT_Bitmap *bm = &slot->bitmap;
    g->left = (int16_t)slot->bitmap_left;
    g->top = (int16_t)slot->bitmap_top;
    g->w = (uint16_t)bm->width;
    g->h = (uint16_t)bm->rows;
    if (g->w && g->h)
    {
        g->bitmap = (uint8_t *)malloc((size_t)g->w * g->h);
        if (g->bitmap)
            for (int y = 0; y < g->h; y++)
                memcpy(&g->bitmap[(size_t)y * g->w], bm->buffer + (ptrdiff_t)y * bm->pitch, g->w);
    }
    return g;
}

// Reads one UTF-8 code point and advances *s. Bad bytes come back as '?'.
static uint32_t next_cp(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    uint32_t cp;
    int extra;
    if (p[0] < 0x80)      { cp = p[0]; extra = 0; }
    else if ((p[0] & 0xE0) == 0xC0) { cp = p[0] & 0x1F; extra = 1; }
    else if ((p[0] & 0xF0) == 0xE0) { cp = p[0] & 0x0F; extra = 2; }
    else if ((p[0] & 0xF8) == 0xF0) { cp = p[0] & 0x07; extra = 3; }
    else { *s += 1; return '?'; }
    for (int i = 1; i <= extra; i++)
    {
        if ((p[i] & 0xC0) != 0x80)
        {
            *s += i;
            return '?';
        }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    *s += 1 + extra;
    return cp;
}

static float measure(sized_face *s, const char *text, float ls)
{
    float w = 0;
    while (*text)
    {
        const glyph *g = get_glyph(s, next_cp(&text));
        if (g)
            w += g->advance + ls;
    }
    return w;
}

int sl_text_width(sl_font_id font, int px, const char *text)
{
    sized_face *s = get_size(font, px);
    return s ? (int)lroundf(measure(s, text, 0)) : 0;
}

int sl_line_height(sl_font_id font, int px)
{
    sized_face *s = get_size(font, px);
    return s ? s->line_height : px;
}

static void draw_glyph(sl_canvas *c, const glyph *g, int x, int baseline, uint32_t color)
{
    if (!g->bitmap)
        return;
    int gx = x + g->left, gy = baseline - g->top;
    int x0 = gx < c->clip_x0 ? c->clip_x0 : gx;
    int y0 = gy < c->clip_y0 ? c->clip_y0 : gy;
    int x1 = gx + g->w > c->clip_x1 ? c->clip_x1 : gx + g->w;
    int y1 = gy + g->h > c->clip_y1 ? c->clip_y1 : gy + g->h;
    for (int y = y0; y < y1; y++)
    {
        const uint8_t *src = &g->bitmap[(size_t)(y - gy) * g->w];
        for (int x2 = x0; x2 < x1; x2++)
        {
            uint8_t cov = src[x2 - gx];
            if (cov)
                sl_blend_pixel(c, x2, y, color, cov);
        }
    }
}

int sl_draw_text_ls(sl_canvas *c, sl_font_id font, int px, float x, float y, sl_align align,
                    float letter_spacing, uint32_t color, const char *text)
{
    sized_face *s = get_size(font, px);
    if (!s || !text)
        return 0;
    float width = measure(s, text, letter_spacing);
    float pen = x;
    if (align == SL_ALIGN_CENTER)
        pen = x - width * 0.5f;
    else if (align == SL_ALIGN_RIGHT)
        pen = x - width;
    int baseline = (int)lroundf(y) + s->ascent;
    while (*text)
    {
        const glyph *g = get_glyph(s, next_cp(&text));
        if (!g)
            continue;
        draw_glyph(c, g, (int)lroundf(pen), baseline, color);
        pen += g->advance + letter_spacing;
    }
    return (int)lroundf(width);
}

int sl_draw_text(sl_canvas *c, sl_font_id font, int px, float x, float y, sl_align align,
                 uint32_t color, const char *text)
{
    return sl_draw_text_ls(c, font, px, x, y, align, 0, color, text);
}

int sl_draw_text_fit(sl_canvas *c, sl_font_id font, int px, float x, float y,
                     int max_width, uint32_t color, const char *text)
{
    if (sl_text_width(font, px, text) <= max_width)
        return sl_draw_text(c, font, px, x, y, SL_ALIGN_LEFT, color, text);
    char buf[256];
    size_t n = strlen(text);
    if (n > sizeof(buf) - 4)
        n = sizeof(buf) - 4;
    // Drop characters from the end (whole UTF-8 sequences) until it fits with "…".
    while (n > 0)
    {
        n--;
        while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80)
            n--;
        memcpy(buf, text, n);
        memcpy(buf + n, "\xE2\x80\xA6", 4);
        if (sl_text_width(font, px, buf) <= max_width)
            break;
    }
    return sl_draw_text(c, font, px, x, y, SL_ALIGN_LEFT, color, buf);
}

int sl_draw_text_wrap(sl_canvas *c, sl_font_id font, int px, float x, float y,
                      int max_width, int line_h, uint32_t color, const char *text)
{
    char line[512];
    int lines = 0;
    const char *p = text;
    while (*p)
    {
        // Take as many words as fit; always at least one.
        size_t best = 0, n = 0;
        for (;;)
        {
            const char *sp = strchr(p + n + (n ? 1 : 0), ' ');
            size_t end = sp ? (size_t)(sp - p) : strlen(p);
            if (end >= sizeof(line))
                end = sizeof(line) - 1;
            memcpy(line, p, end);
            line[end] = 0;
            if (best && sl_text_width(font, px, line) > max_width)
                break;
            best = end;
            if (!sp || end == sizeof(line) - 1)
                break;
            n = end;
        }
        memcpy(line, p, best);
        line[best] = 0;
        if (c)
            sl_draw_text(c, font, px, x, y + lines * line_h, SL_ALIGN_LEFT, color, line);
        lines++;
        p += best;
        while (*p == ' ')
            p++;
    }
    return lines;
}
