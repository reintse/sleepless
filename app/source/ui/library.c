// The Library screen, laid out as in the mockup's "Library (TV, 1080p)" frame.

#include "library.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <stdio.h>
#include <string.h>

// Game list geometry
#define LIST_X        56
#define LIST_Y        549
#define LIST_W        882
#define LIST_H        461
#define ROW_X         71
#define ROW_W         852
#define ROW_H         62
#define ROW_PITCH     68
#define ROWS_TOP      622
#define ROWS_CLIP_TOP 616
#define ROWS_CLIP_BOT 996
#define ROWS_VISIBLE  5         // rows that fit whole; the sixth peeks out to show there is more

// Details geometry
#define DET_X         958
#define DET_W         906

// ---------------------------------------------------------------------------

static void place_badge(sl_place p, const char **text, uint32_t *bg, uint32_t *fg)
{
    switch (p)
    {
    case SL_PLACE_EXTERNAL:    *text = "External";    *bg = SL_C_BADGE_EXT_BG; *fg = SL_C_BADGE_EXT_FG; break;
    case SL_PLACE_UNINSTALLED: *text = "Uninstalled"; *bg = SL_C_BADGE_UNI_BG; *fg = SL_C_BADGE_UNI_FG; break;
    case SL_PLACE_RETROARCH:   *text = "RetroArch";   *bg = SL_C_BADGE_RA_BG;  *fg = SL_C_BADGE_RA_FG;  break;
    default:                   *text = "Internal";    *bg = SL_C_BADGE_INT_BG; *fg = SL_C_BADGE_INT_FG; break;
    }
}

static void draw_header(sl_canvas *c, const sl_library *lib)
{
    sl_draw_text(c, SL_FONT_LIGHT, 46, SL_MARGIN_X, 104, SL_ALIGN_LEFT, SL_C_TEXT, lib->console_name);
    char line[96];
    snprintf(line, sizeof(line), "%s \xC2\xB7 tracked since %s", lib->user_name, lib->tracked_since);
    sl_draw_text(c, SL_FONT_REGULAR, 16, SL_MARGIN_X, 171, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, line);

    char v[32];
    sl_format_minutes(v, sizeof(v), lib->total_minutes);
    sl_draw_tile(c, 56, 213, 440, "Total playtime", NULL, v, 0, 0);
    sl_format_minutes(v, sizeof(v), lib->last14_minutes);
    sl_draw_tile(c, 512, 213, 440, "Playtime, last 14 days", "Details", v, 0, 0);
    snprintf(v, sizeof(v), "%d", lib->total_sessions);
    sl_draw_tile(c, 968, 213, 440, "Total sessions", "Switch", v, 3, 0);
    snprintf(v, sizeof(v), "%d day%s", lib->streak_days, lib->streak_days == 1 ? "" : "s");
    sl_draw_tile(c, 1424, 213, 440, "Current streak", "Switch", v, 2, 0);
}

static const uint32_t k_cal_colors[5] = { SL_C_CAL_0, SL_C_CAL_1, SL_C_CAL_2, SL_C_CAL_3, SL_C_CAL_4 };

static void draw_calendar(sl_canvas *c, const sl_library *lib)
{
    sl_draw_panel(c, 56, 341, 1808, 188);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, 83, 370, SL_ALIGN_LEFT, SL_C_TEXT, "Play calendar");

    // Selected day
    sl_fill_rrect(c, 83, 408, 230, 65, 16, SL_C_RAISED);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 97, 418, SL_ALIGN_LEFT, SL_C_TEXT, lib->today_label);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 97, 442, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, lib->today_summary);

    // Legend
    int w = sl_draw_text(c, SL_FONT_REGULAR, 13, 83, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Less");
    int x = 83 + w + 5;
    for (int i = 0; i < 5; i++, x += 19)
        sl_fill_rrect(c, x, 485, 14, 14, 4, k_cal_colors[i]);
    sl_draw_text(c, SL_FONT_REGULAR, 13, x, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "More");

    // Grid: one column per week, Monday at the top.
    for (int i = 0; i < SL_CAL_DAYS; i++)
    {
        int level = lib->calendar[i];
        if (level < 0)
            continue;
        if (level > 4)
            level = 4;
        int cx = 345 + (i / 7) * 22, cy = 360 + (i % 7) * 22;
        sl_fill_rrect(c, cx, cy, 18, 18, 5, k_cal_colors[level]);
        if (i == lib->today)
            sl_stroke_rrect(c, cx - 2, cy - 2, 22, 22, 7, 2, SL_C_TEXT_BRIGHT);
    }
}

static void draw_toolbar(sl_canvas *c)
{
    // Storage filter
    sl_fill_rrect(c, 77, 566, 189, 42, 21, SL_C_RAISED);
    sl_stroke_rrect(c, 77, 566, 189, 42, 21, 1, SL_C_RAISED_BORDER);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 94, 577, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Storage");
    sl_draw_text(c, SL_FONT_SEMIBOLD, 16, 153, 576, SL_ALIGN_LEFT, SL_C_TEXT, "All");
    sl_draw_chevron(c, 241, 587, SL_C_TEXT);

    // Sort
    sl_fill_rrect(c, 278, 566, 150, 42, 21, SL_C_RAISED);
    sl_stroke_rrect(c, 278, 566, 150, 42, 21, 1, SL_C_RAISED_BORDER);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 295, 577, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Sort");
    sl_draw_text(c, SL_FONT_SEMIBOLD, 16, 333, 576, SL_ALIGN_LEFT, SL_C_TEXT, "Playtime");
    sl_draw_chevron(c, 403, 587, SL_C_TEXT);

    // Hide system apps (checked)
    sl_fill_rrect(c, 440, 578, 18, 18, 3, SL_C_CHECKBOX);
    sl_point tick[3] = { {444.5f, 587.0f}, {447.8f, 590.5f}, {453.5f, 582.5f} };
    sl_stroke_path(c, tick, 3, 2.2f, SL_RGB(255, 255, 255));
    sl_draw_text(c, SL_FONT_REGULAR, 15, 466, 577, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, "Hide system apps");

    // R1 Graph chip
    sl_fill_rrect(c, 817, 569, 100, 36, 18, SL_C_RAISED);
    sl_stroke_rrect(c, 817, 569, 100, 36, 18, 1, SL_C_RAISED_BORDER);
    sl_fill_rrect(c, 826.5f, 578.5f, 29, 19, 6.5f, SL_C_HINT_DISC);
    sl_stroke_rrect(c, 826.5f, 578.5f, 29, 19, 6.5f, 1, SL_C_R1_BORDER);
    sl_draw_text(c, SL_FONT_BOLD, 11, 841, 580, SL_ALIGN_CENTER, SL_C_TEXT_SOFT, "R1");
    sl_draw_text(c, SL_FONT_REGULAR, 15, 864, 577, SL_ALIGN_LEFT, SL_C_TEXT, "Graph");
}

static void draw_row(sl_canvas *c, const sl_game *g, int y, int selected)
{
    if (selected)
    {
        sl_glow_rrect(c, ROW_X, y, ROW_W, ROW_H, SL_RADIUS_ROW, 18, SL_C_FOCUS_GLOW);
        sl_fill_rrect(c, ROW_X, y, ROW_W, ROW_H, SL_RADIUS_ROW, SL_C_ROW_SELECTED);
        sl_stroke_rrect(c, ROW_X, y, ROW_W, ROW_H, SL_RADIUS_ROW, 2, SL_C_FOCUS);
    }
    sl_draw_game_icon(c, ROW_X + 20, y + 9, 44, SL_RADIUS_ICON, 16, g->tint, g->title_id, g->initials);

    const char *badge;
    uint32_t bg, fg;
    place_badge(g->place, &badge, &bg, &fg);
    int bw = sl_draw_badge_right(c, ROW_X + 696, y + 17, 28, 14, bg, fg, badge);

    char t[32];
    if (g->minutes > 0)
        sl_format_minutes(t, sizeof(t), g->minutes);
    else
        snprintf(t, sizeof(t), "Not played");
    sl_draw_text(c, SL_FONT_LIGHT, 22, ROW_X + 832, y + 15, SL_ALIGN_RIGHT, SL_C_TEXT, t);

    int text_w = ROW_X + 696 - bw - 16 - (ROW_X + 78);
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, ROW_X + 78, y + 8, text_w, SL_C_TEXT, g->name);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 14, ROW_X + 78, y + 34, text_w, SL_C_TEXT_MUTED, g->subtitle);
}

static void draw_list(sl_canvas *c, const sl_library *lib, const sl_library_view *view)
{
    sl_draw_panel(c, LIST_X, LIST_Y, LIST_W, LIST_H);
    draw_toolbar(c);

    // Rows scroll inside this box; it also trims the selected row's glow, as in the mockup.
    sl_canvas_clip(c, ROW_X - 4, ROWS_CLIP_TOP, ROW_W + 8, ROWS_CLIP_BOT - ROWS_CLIP_TOP);
    for (int i = view->scroll; i < lib->game_count; i++)
    {
        int y = ROWS_TOP + (i - view->scroll) * ROW_PITCH;
        if (y >= ROWS_CLIP_BOT)
            break;
        draw_row(c, &lib->games[i], y, i == view->selected);
    }
    sl_canvas_unclip(c);
}

static void draw_details(sl_canvas *c, const sl_game *g)
{
    sl_draw_panel(c, DET_X, LIST_Y, DET_W, LIST_H);
    if (!g)
        return;
    const int x = DET_X + 27;
    sl_draw_game_icon(c, x, 568, 64, 16, 22, g->tint, g->title_id, g->initials);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 28, x + 80, 580, 600, SL_C_TEXT, g->name);

    const char *badge;
    uint32_t bg, fg;
    place_badge(g->place, &badge, &bg, &fg);
    sl_draw_badge_right(c, DET_X + DET_W - 27, 586, 28, 14, bg, fg, badge);

    char sessions[16];
    snprintf(sessions, sizeof(sessions), "%d", g->sessions);
    const char *labels[8] = { "Title ID", "Version", "Size", "Sessions",
                              "First played", "Last played", "Add-ons", "Saves" };
    const char *values[8] = { g->title_id, g->version, g->size, sessions,
                              g->first_played, g->last_played, g->addons, g->saves };
    for (int i = 0; i < 8; i++)
    {
        int cx = x + (i % 4) * 217, cy = 644 + (i / 4) * 50;
        sl_draw_text(c, SL_FONT_REGULAR, 15, cx, cy, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, labels[i]);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 15, cx, cy + 21, 201, SL_C_TEXT, values[i][0] ? values[i] : "None");
    }

    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 748, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Patches, cheats and mods");
    int chip_x = x;
    if (g->mod_count == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 14, x, 787, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, "None found");
    for (int i = 0; i < g->mod_count; i++)
    {
        char t[80];
        snprintf(t, sizeof(t), "%s \xC2\xB7 %s", g->mods[i].text, g->mods[i].on ? "on" : "off");
        int w = sl_text_width(SL_FONT_REGULAR, 14, t) + 28;
        if (chip_x + w > DET_X + DET_W - 27)
            break;
        sl_fill_rrect(c, chip_x, 781, w, 32, 16, g->mods[i].on ? SL_C_CHIP_ON_BG : SL_C_CHIP_OFF_BG);
        sl_draw_text(c, SL_FONT_REGULAR, 14, chip_x + 14, 787, SL_ALIGN_LEFT,
                     g->mods[i].on ? SL_C_CHIP_ON_FG : SL_C_CHIP_OFF_FG, t);
        chip_x += w + 8;
    }

    char tl[64];
    if (g->trophies_total > 0)
        snprintf(tl, sizeof(tl), "Trophies: %d of %d \xC2\xB7 latest", g->trophies_unlocked, g->trophies_total);
    else
        snprintf(tl, sizeof(tl), "Trophies: none on this console");
    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 825, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, tl);
    for (int i = 0; i < g->trophy_count; i++)
    {
        int ty = 858 + i * 41;
        sl_fill_rrect(c, x, ty, 852, 35, 14, SL_C_RAISED);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, x + 16, ty + 7, 600, SL_C_TEXT, g->trophies[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 15, x + 836, ty + 7, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, g->trophies[i].when);
    }
}

void sl_library_draw(sl_canvas *c, const sl_library *lib, const sl_library_view *view)
{
    sl_draw_background(c);
    sl_draw_top_bar(c, SL_TAB_LIBRARY, lib->user_name, lib->clock);
    draw_header(c, lib);
    draw_calendar(c, lib);
    draw_list(c, lib, view);
    const sl_game *g = (view->selected >= 0 && view->selected < lib->game_count) ? &lib->games[view->selected] : NULL;
    draw_details(c, g);

    static const sl_hint hints[] = {
        { SL_HINT_CROSS, "Select" }, { SL_HINT_CIRCLE, "Back" }, { SL_HINT_TRIANGLE, "Game options" },
    };
    sl_draw_hints(c, hints, 3);
}

int sl_library_input(const sl_library *lib, sl_library_view *view, sl_input input)
{
    int old_sel = view->selected, old_scroll = view->scroll;
    if (input == SL_INPUT_UP && view->selected > 0)
        view->selected--;
    else if (input == SL_INPUT_DOWN && view->selected + 1 < lib->game_count)
        view->selected++;

    // Keep the selected row among the whole visible rows.
    if (view->selected < view->scroll)
        view->scroll = view->selected;
    if (view->selected >= view->scroll + ROWS_VISIBLE)
        view->scroll = view->selected - ROWS_VISIBLE + 1;
    return view->selected != old_sel || view->scroll != old_scroll;
}
