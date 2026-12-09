// Desktop preview of the sleepless interface.
//
// Runs the same interface code as the PS4 app, presses the controller buttons
// given on the command line, and saves the screen as a PPM image. That lets
// layout and navigation be checked without a console.
//
//   make -C tools/ui_preview
//   tools/ui_preview/preview out.ppm [button ...]
//
// Buttons: up down left right x o tri sq l1 r1 l2 r2 options.
// "wait" waits a second for background work (the gowithme.club sync).
//
// With SL_ROOT set to a folder laid out like the console (user/home/...,
// system_data/priv/mms/app.db, data/GoldHEN/..., data/sleepless/...), the
// preview reads those files the way the PS4 does; otherwise it shows example
// data. SL_LOG=1 prints what was read.
// For example "r2 r2" opens the Trophies tab, "down down x" presses what is
// two steps below the starting focus.

#include "../../app/source/ui/app.h"
#include "../../app/source/ui/canvas.h"
#include "../../app/source/ui/font.h"
#include "../../app/source/ui/theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int write_ppm(const sl_canvas *c, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    fprintf(f, "P6\n%d %d\n255\n", c->w, c->h);
    for (int i = 0; i < c->w * c->h; i++)
    {
        unsigned char rgb[3] = { (unsigned char)(c->px[i] >> 16), (unsigned char)(c->px[i] >> 8), (unsigned char)c->px[i] };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}

static int parse(const char *s, sl_input *out)
{
    static const struct { const char *name; sl_input in; } k[] = {
        { "up", SL_IN_UP }, { "down", SL_IN_DOWN }, { "left", SL_IN_LEFT }, { "right", SL_IN_RIGHT },
        { "x", SL_IN_CROSS }, { "o", SL_IN_CIRCLE }, { "tri", SL_IN_TRIANGLE }, { "sq", SL_IN_SQUARE },
        { "l1", SL_IN_L1 }, { "r1", SL_IN_R1 }, { "l2", SL_IN_L2 }, { "r2", SL_IN_R2 }, { "options", SL_IN_OPTIONS },
    };
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++)
        if (strcmp(s, k[i].name) == 0)
        {
            *out = k[i].in;
            return 1;
        }
    return 0;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "sleepless.ppm";
    if (sl_font_init(FONT_DIR) != 0)
    {
        fprintf(stderr, "fonts: %s\n", sl_font_error());
        return 1;
    }
    sl_canvas c;
    if (sl_canvas_init(&c, SL_SCREEN_W, SL_SCREEN_H) != 0)
        return 1;
    if (getenv("SL_ROOT"))
        sl_data_set_root(getenv("SL_ROOT"));
    static sl_app app;
    static sl_ui ui;
    sl_app_init(&app, "1.02 (preview)");
    sl_app_started(&app);
    if (getenv("SL_LOG"))
        fputs(sl_data_get()->load_log, stderr);
    ui.c = &c;
    sl_app_draw(&app, &ui);
    for (int i = 2; i < argc; i++)
    {
        sl_input in;
        if (strcmp(argv[i], "wait") == 0)
        {
            sleep(1);
            sl_app_tick(&app);
            sl_app_draw(&app, &ui);
            continue;
        }
        if (!parse(argv[i], &in))
        {
            fprintf(stderr, "unknown button %s\n", argv[i]);
            return 1;
        }
        sl_app_input(&app, &ui, in);
        sl_app_draw(&app, &ui);
    }
    if (write_ppm(&c, out) != 0)
    {
        fprintf(stderr, "could not write %s\n", out);
        return 1;
    }
    printf("wrote %s (focus %d)\n", out, ui.focus);
    sl_canvas_free(&c);
    sl_font_shutdown();
    return 0;
}
