// Export tab: the USB drive, what to include, which sites to export for, the
// files that will be written, and the Export button. As in the mockup the
// export itself is shown, not run; writing the files comes with real data.

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum { ID_OPT0 = 100, ID_TARGET0 = 110, ID_RUN = 120 };

static const char *const USB_ICON = "M7 11a2 2 0 0 1 2-2h6a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-6a2 2 0 0 1-2-2zM9 9V3h6v6M10.5 5.5h.01M13.5 5.5h.01";

static const struct { const char *name, *tag, *desc; } k_targets[4] = {
    { "Backloggd", "Best match", "Your games, playtime and last played dates as a CSV file" },
    { "HowLongToBeat", NULL, "Your games and hours played as a CSV file" },
    { "Playnite", NULL, "A library file with playtime that Playnite can import" },
    { "Full backup", NULL, "Everything, to restore later or move to another PS4" },
};
static const char *const k_opts[4] = {
    "Uninstalled games", "RetroArch games", "System apps", "Every play session, with start and end times",
};

typedef struct { const char *name; char what[32]; } file_row;

static int build_files(const sl_app *a, file_row *f)
{
    sl_ms all[G_COUNT];
    sl_demo_breakdown(a->profile, 365, all);
    int games = 0;
    for (int i = 0; i < G_COUNT; i++)
        if (all[i].m > 0 && (a->exp.opt[1] || i != G_SMET) && (a->exp.opt[0] || i != G_TLOU))
            games++;
    const sl_day *days = sl_demo_days(a->profile);
    int sessions = 0;
    for (int i = 0; i < SL_DAYS; i++)
        sessions += days[i].sessions;
    char g[32];
    snprintf(g, sizeof(g), "%d game%s", games, games == 1 ? "" : "s");
    static const char *const names[4] = { "backloggd.csv", "howlongtobeat.csv", "playnite.json", "backup.json" };
    int n = 0;
    for (int i = 0; i < 4; i++)
        if (a->exp.target[i])
        {
            f[n].name = names[i];
            snprintf(f[n].what, sizeof(f[n].what), "%s", i == 3 ? "everything" : g);
            n++;
        }
    if (a->exp.opt[3])
    {
        f[n].name = "sessions.csv";
        snprintf(f[n].what, sizeof(f[n].what), "%d sessions", sessions);
        n++;
    }
    return n;
}

static void draw_target(sl_app *a, sl_ui *ui, int i)
{
    sl_canvas *c = ui->c;
    float x = 606, y = 280 + 94 * i, w = 654, h = 82;
    int on = a->exp.target[i], focus = sl_ui_is_focus(ui, ID_TARGET0 + i);
    if (focus)
        sl_draw_focus(c, x - 5, y - 5, w + 10, h + 10, 22, 2);
    sl_fill_rrect(c, x, y, w, h, 18, on ? SL_C_ROW_SELECTED : SL_RGB(16, 31, 64));
    if (on)
        sl_stroke_rrect(c, x, y, w, h, 18, 2, SL_C_FOCUS);
    if (on)
    {
        sl_fill_rrect(c, 626, y + 27, 28, 28, 9, SL_C_FOCUS);
        sl_draw_icon(c, "M5 12l5 5 9-10", 632, y + 33, 16, 24, 3, SL_C_TEXT_ON_LIGHT);
    }
    else
        sl_stroke_rrect(c, 626, y + 27, 28, 28, 9, 2, SL_C_R1_BORDER);
    int nw = sl_draw_text(c, SL_FONT_SEMIBOLD, 19, 670, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, k_targets[i].name);
    if (k_targets[i].tag)
    {
        int tw = sl_text_width(SL_FONT_SEMIBOLD, 13, k_targets[i].tag) + 20;
        float tx = 670 + nw + 10;
        sl_fill_rrect(c, tx, y + 19, tw, 22, 11, SL_C_CHIP_ON_BG);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 13, tx + 10, y + 21, SL_ALIGN_LEFT, SL_C_CHIP_ON_FG, k_targets[i].tag);
    }
    sl_draw_text(c, SL_FONT_REGULAR, 15, 670, y + 45, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, k_targets[i].desc);
    sl_ui_add(ui, ID_TARGET0 + i, x, y, w, h);
}

void sl_export_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_app_page_title(c, "Export", "Save your history to a USB drive, then import it on Backloggd, HowLongToBeat or Playnite");

    // USB drive
    sl_draw_panel(c, 56, 213, 503, 193);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 83, 236, SL_ALIGN_LEFT, SL_C_TEXT, "USB drive");
    sl_fill_rrect(c, 83, 278, 449, 74, 18, SL_C_RAISED);
    sl_draw_icon(c, USB_ICON, 101, 295, 40, 24, 1.8f, SL_HEX(0x7fd6c4));
    sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 157, 292, SL_ALIGN_LEFT, SL_C_TEXT, "USB drive, 32 GB");
    sl_draw_text(c, SL_FONT_REGULAR, 15, 157, 317, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "exFAT " DOT " 27.9 GB free " DOT " ready");
    sl_draw_text(c, SL_FONT_REGULAR, 15, 83, 362, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Last export: 2 Dec 2026, 21:14");

    // Include
    sl_draw_panel(c, 56, 426, 503, 265);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 83, 449, SL_ALIGN_LEFT, SL_C_TEXT, "Include");
    char who[96];
    snprintf(who, sizeof(who), "For %s. Change this in the top right.",
             a->profile == SL_PROFILE_ALL ? "all users" : sl_profile_name(a->profile));
    sl_draw_text(c, SL_FONT_REGULAR, 15, 83, 495, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, who);
    for (int i = 0; i < 4; i++)
        sl_w_check(ui, ID_OPT0 + i, 83, 530 + 38 * i, k_opts[i], a->exp.opt[i], 17, SL_C_TEXT);

    // Export for
    sl_draw_panel(c, 579, 213, 708, 797);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 606, 236, SL_ALIGN_LEFT, SL_C_TEXT, "Export for");
    for (int i = 0; i < 4; i++)
        draw_target(a, ui, i);

    // Files
    sl_draw_panel(c, 1307, 213, 557, 797);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1334, 236, SL_ALIGN_LEFT, SL_C_TEXT, "Files");
    sl_draw_text(c, SL_FONT_MONO, 15, 1334, 280, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, "USB/sleepless/2026-12-07/");
    file_row files[5];
    int n = build_files(a, files);
    if (n == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1334, 316, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Nothing selected yet.");
    for (int i = 0; i < n; i++)
    {
        float y = 310 + 53 * i;
        sl_fill_rrect(c, 1334, y, 503, 41, 14, SL_C_RAISED);
        sl_draw_text(c, SL_FONT_MONO, 15, 1348, y + 11, SL_ALIGN_LEFT, SL_C_TEXT, files[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1823, y + 10, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, files[i].what);
    }
    if (a->exp.done)
    {
        char t[80];
        snprintf(t, sizeof(t), "Saved %d file%s. You can remove the USB drive.", n, n == 1 ? "" : "s");
        sl_fill_rrect(c, 1334, 869, 503, 46, 16, SL_C_CHIP_ON_BG);
        sl_draw_text(c, SL_FONT_REGULAR, 16, 1350, 881, SL_ALIGN_LEFT, SL_C_CHIP_ON_FG, t);
    }

    // Export button
    char label[32];
    if (n)
        snprintf(label, sizeof(label), "Export %d file%s", n, n == 1 ? "" : "s");
    else
        snprintf(label, sizeof(label), "Nothing to export");
    float bx = 1334, by = 925, bw = 503, bh = 62;
    int focus = sl_ui_is_focus(ui, ID_RUN);
    if (focus)
        sl_glow_rrect(c, bx, by, bw, bh, bh / 2, 18, SL_RGBA(76, 141, 255, 77));
    sl_fill_rrect(c, bx, by, bw, bh, bh / 2, n ? SL_C_TEXT : SL_C_RAISED);
    sl_stroke_rrect(c, bx, by, bw, bh, bh / 2, focus ? 2 : 1, focus ? SL_C_FOCUS : n ? SL_C_TEXT : SL_C_RAISED_BORDER);
    int tw = sl_text_width(SL_FONT_SEMIBOLD, 20, label);
    float gx = bx + (bw - (22 + 10 + tw)) / 2;
    if (n)
        sl_draw_glyph(c, SL_GLYPH_TRIANGLE, gx, by + 20);
    else
        gx = bx + (bw - tw) / 2 - 32;
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, gx + 32, by + 17, SL_ALIGN_LEFT, n ? SL_C_TEXT_ON_LIGHT : SL_C_TEXT_MUTED, label);
    sl_ui_add(ui, ID_RUN, bx, by, bw, bh);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE };
    static const char *const labels[] = { "Choose", "Back", "Export" };
    sl_app_hints(c, g, labels, 3);
}

int sl_export_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    if (in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && f == ID_RUN))
    {
        file_row files[5];
        if (build_files(a, files) > 0)
            a->exp.done = 1;
        return 1;
    }
    if (in != SL_IN_CROSS)
        return 0;
    if (f >= ID_OPT0 && f < ID_OPT0 + 4)
    {
        a->exp.opt[f - ID_OPT0] ^= 1;
        a->exp.done = 0;
        return 1;
    }
    if (f >= ID_TARGET0 && f < ID_TARGET0 + 4)
    {
        a->exp.target[f - ID_TARGET0] ^= 1;
        a->exp.done = 0;
        return 1;
    }
    return 0;
}
