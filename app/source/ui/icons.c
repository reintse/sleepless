// Game covers: the icon0.png each game installs, drawn with rounded corners.
//
// Covers are read the first time a game is drawn, shrunk to 128x128 and kept
// in memory. A game without one (RetroArch games, some uninstalled games)
// keeps its coloured initials.

#include "icons.h"
#include "platform.h"
#include "store.h"

#include <sys/stat.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "../third_party/stb_image.h"

#define COVER 128          // stored size
#define MAX_FILE (4 << 20) // icon files are well under this

typedef struct
{
    char id[32];
    int state;             // 1 loaded, -1 none found
    uint32_t *px;          // COVER * COVER, 0xFFRRGGBB
} cover;

static cover *g_covers;
static int g_cover_n, g_cover_cap;

void sl_icons_forget(void)
{
    for (int i = 0; i < g_cover_n; i++)
        free(g_covers[i].px);
    g_cover_n = 0;
}

static unsigned char *read_file(const char *p, int *len)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return NULL;
    unsigned char *buf = NULL;
    if (fseek(f, 0, SEEK_END) == 0)
    {
        long n = ftell(f);
        if (n > 0 && n <= MAX_FILE && fseek(f, 0, SEEK_SET) == 0)
        {
            buf = malloc((size_t)n);
            if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n)
            {
                free(buf);
                buf = NULL;
            }
            *len = (int)n;
        }
    }
    fclose(f);
    return buf;
}

// Decodes and shrinks one image to COVER x COVER (area average), on black
// where it is transparent.
static uint32_t *load_cover(const char *p)
{
    int len = 0;
    unsigned char *file = read_file(p, &len);
    if (!file)
        return NULL;
    int w = 0, h = 0, comp = 0;
    unsigned char *img = stbi_load_from_memory(file, len, &w, &h, &comp, 4);
    free(file);
    if (!img)
        return NULL;
    uint32_t *out = NULL;
    if (w >= 8 && h >= 8 && w <= 4096 && h <= 4096)
        out = malloc(sizeof(uint32_t) * COVER * COVER);
    if (out)
    {
        // Centre square of the image.
        int side = w < h ? w : h, ox = (w - side) / 2, oy = (h - side) / 2;
        for (int y = 0; y < COVER; y++)
        {
            int y0 = oy + y * side / COVER, y1 = oy + (y + 1) * side / COVER;
            if (y1 <= y0)
                y1 = y0 + 1;
            for (int x = 0; x < COVER; x++)
            {
                int x0 = ox + x * side / COVER, x1 = ox + (x + 1) * side / COVER;
                if (x1 <= x0)
                    x1 = x0 + 1;
                unsigned r = 0, g = 0, b = 0, n = 0;
                for (int sy = y0; sy < y1; sy++)
                    for (int sx = x0; sx < x1; sx++)
                    {
                        const unsigned char *s = img + ((size_t)sy * (size_t)w + (size_t)sx) * 4;
                        r += s[0] * s[3] / 255;
                        g += s[1] * s[3] / 255;
                        b += s[2] * s[3] / 255;
                        n++;
                    }
                out[y * COVER + x] = 0xFF000000u | ((r / n) << 16) | ((g / n) << 8) | (b / n);
            }
        }
    }
    stbi_image_free(img);
    return out;
}

// Covers are also kept in /data/sleepless/covers/<id>.cov (the shrunk
// pixels after an 8-byte header), so a game keeps its cover after it is
// uninstalled and covers load without decoding.
static const char k_magic[8] = { 'S', 'L', 'C', 'V', '1', 0, (char)COVER, 0 };

static void cache_path(char *out, size_t n, const char *id)
{
    snprintf(out, n, "%s/covers/%s.cov", sl_store_dir(), id);
}

static uint32_t *load_cached(const char *id)
{
    char p[400];
    cache_path(p, sizeof(p), id);
    FILE *f = fopen(p, "rb");
    if (!f)
        return NULL;
    char head[8];
    uint32_t *px = NULL;
    if (fread(head, 1, 8, f) == 8 && memcmp(head, k_magic, 8) == 0)
    {
        px = malloc(sizeof(uint32_t) * COVER * COVER);
        if (px && fread(px, sizeof(uint32_t), COVER * COVER, f) != COVER * COVER)
        {
            free(px);
            px = NULL;
        }
    }
    fclose(f);
    return px;
}

static void save_cached(const char *id, const uint32_t *px)
{
    char dir[360], p[400], tmp[410];
    snprintf(dir, sizeof(dir), "%s/covers", sl_store_dir());
    mkdir(sl_store_dir(), 0777);
    mkdir(dir, 0777);
    cache_path(p, sizeof(p), id);
    snprintf(tmp, sizeof(tmp), "%s.new", p);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return;
    int ok = fwrite(k_magic, 1, 8, f) == 8 && fwrite(px, sizeof(uint32_t), COVER * COVER, f) == COVER * COVER;
    ok &= fclose(f) == 0;
    if (ok)
        rename(tmp, p);
    else
        remove(tmp);
}

static int cached(const char *id)
{
    char p[400];
    struct stat st;
    cache_path(p, sizeof(p), id);
    return stat(p, &st) == 0 && st.st_size == 8 + (off_t)sizeof(uint32_t) * COVER * COVER;
}

// The installed icon of a game, or NULL.
static uint32_t *load_installed(const sl_game *g)
{
    char p[400];
    const char *root = sl_plat_root();
    const char *const places[] = {
        "%s/user/appmeta/%s/icon0.png",
        "%s/user/appmeta/external/%s/icon0.png",
        "%s/system_data/priv/appmeta/%s/icon0.png",
        "%s/system_data/priv/appmeta/external/%s/icon0.png",
    };
    uint32_t *px = NULL;
    for (size_t k = 0; k < sizeof(places) / sizeof(places[0]) && !px; k++)
    {
        snprintf(p, sizeof(p), places[k], root, g->id);
        px = load_cover(p);
    }
    return px;
}

void sl_icons_cache_installed(const sl_data *d)
{
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (g->where == W_UNINSTALLED || g->where == W_RETROARCH || g->where == W_SYSTEM || cached(g->id))
            continue;
        uint32_t *px = load_installed(g);
        if (px)
        {
            save_cached(g->id, px);
            free(px);
        }
    }
}

static const uint32_t *cover_of(const sl_game *g)
{
    for (int i = 0; i < g_cover_n; i++)
        if (strcmp(g_covers[i].id, g->id) == 0)
            return g_covers[i].state == 1 ? g_covers[i].px : NULL;
    if (g_cover_n == g_cover_cap)
    {
        int cap = g_cover_cap ? g_cover_cap * 2 : 64;
        cover *n = realloc(g_covers, sizeof(cover) * (size_t)cap);
        if (!n)
            return NULL;
        g_covers = n;
        g_cover_cap = cap;
    }
    cover *c = &g_covers[g_cover_n++];
    memset(c, 0, sizeof(*c));
    snprintf(c->id, sizeof(c->id), "%s", g->id);
    c->state = -1;
    if (g->where == W_RETROARCH)
        return NULL;

    // Installed icon first (it may have changed with an update), then the
    // saved copy, then the trophy set's icon for games that are gone.
    if (g->where != W_UNINSTALLED)
    {
        c->px = load_installed(g);
        if (c->px && g->where != W_SYSTEM && !cached(g->id))
            save_cached(g->id, c->px);
    }
    if (!c->px)
        c->px = load_cached(g->id);
    if (!c->px && g->npcomm[0])
    {
        char p[400];
        snprintf(p, sizeof(p), "%s/user/trophy/conf/%s/ICON0.PNG", sl_plat_root(), g->npcomm);
        c->px = load_cover(p);
    }
    if (c->px)
        c->state = 1;
    return c->px;
}

int sl_icon_available(const sl_game *g)
{
    return cover_of(g) != NULL;
}

// Coverage (0..255) of a pixel centre inside a rounded square.
static int inside(float px, float py, float size, float r)
{
    float cx = px < r ? r : px > size - r ? size - r : px;
    float cy = py < r ? r : py > size - r ? size - r : py;
    float dx = px - cx, dy = py - cy;
    if (dx == 0 && dy == 0)
        return 255;
    float d = sqrtf(dx * dx + dy * dy) - r;     // > 0 outside
    float a = 0.5f - d;
    if (a <= 0)
        return 0;
    return a >= 1 ? 255 : (int)(a * 255);
}

int sl_draw_cover(sl_canvas *c, const sl_game *g, float x, float y, float size, float radius)
{
    const uint32_t *px = cover_of(g);
    if (!px)
        return 0;
    int ix = (int)(x + 0.5f), iy = (int)(y + 0.5f), n = (int)(size + 0.5f);
    if (n < 1)
        return 1;
    for (int ty = 0; ty < n; ty++)
    {
        int py = iy + ty;
        if (py < c->clip_y0 || py >= c->clip_y1)
            continue;
        int y0 = ty * COVER / n, y1 = (ty + 1) * COVER / n;
        if (y1 <= y0)
            y1 = y0 + 1;
        for (int tx = 0; tx < n; tx++)
        {
            int qx = ix + tx;
            if (qx < c->clip_x0 || qx >= c->clip_x1)
                continue;
            int cov = inside(tx + 0.5f, ty + 0.5f, (float)n, radius);
            if (!cov)
                continue;
            int x0 = tx * COVER / n, x1 = (tx + 1) * COVER / n;
            if (x1 <= x0)
                x1 = x0 + 1;
            unsigned r = 0, gg = 0, b = 0, k = 0;
            for (int sy = y0; sy < y1; sy++)
                for (int sx = x0; sx < x1; sx++)
                {
                    uint32_t v = px[sy * COVER + sx];
                    r += (v >> 16) & 255;
                    gg += (v >> 8) & 255;
                    b += v & 255;
                    k++;
                }
            uint32_t col = 0xFF000000u | ((r / k) << 16) | ((gg / k) << 8) | (b / k);
            if (cov == 255)
                c->px[py * c->w + qx] = col;
            else
                sl_blend_pixel(c, qx, py, col, cov);
        }
    }
    return 1;
}
