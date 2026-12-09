// The sleepless window on the PS4: SDL2 for the screen and the controller,
// our own software canvas (ui/canvas.c) for drawing.
//
// Every screen draws into a 1920 x 1080 canvas; when something changed it is
// converted into the SDL window surface and shown. Nothing is drawn while the
// screen stays the same, so the app costs almost nothing when left open.

#include "ui_main.h"
#include "ui/app.h"
#include "ui/canvas.h"
#include "ui/font.h"
#include "ui/platform.h"
#include "ui/theme.h"

#include <stdio.h>
#include <time.h>
#include <SDL2/SDL.h>
#include <orbis/Sysmodule.h>

#define SYSMODULE_FREETYPE 0x009A

// Controller buttons as SDL's PS4 joystick reports them (OpenOrbis SDL2 sample).
enum
{
    PAD_CROSS = 0, PAD_CIRCLE = 1, PAD_SQUARE = 2, PAD_TRIANGLE = 3,
    PAD_L1 = 4, PAD_R1 = 5, PAD_OPTIONS = 9,
    PAD_UP = 13, PAD_DOWN = 14, PAD_LEFT = 15, PAD_RIGHT = 16,
    PAD_TOUCH_PAD = 17, PAD_L2 = 18, PAD_R2 = 19,
};

// Fonts ship in the package. After GoldHEN grants full file access the app
// sees the real root, where /app0 is not mounted, so try both places.
static const char *k_font_dirs[] = {
    "/app0/assets/fonts",
    "/mnt/sandbox/pfsmnt/SLPL00001-app0/assets/fonts",
};

static int map_button(int button, sl_input *out)
{
    switch (button)
    {
    case PAD_UP:       *out = SL_IN_UP; return 1;
    case PAD_DOWN:     *out = SL_IN_DOWN; return 1;
    case PAD_LEFT:     *out = SL_IN_LEFT; return 1;
    case PAD_RIGHT:    *out = SL_IN_RIGHT; return 1;
    case PAD_CROSS:    *out = SL_IN_CROSS; return 1;
    case PAD_CIRCLE:   *out = SL_IN_CIRCLE; return 1;
    case PAD_TRIANGLE: *out = SL_IN_TRIANGLE; return 1;
    case PAD_SQUARE:   *out = SL_IN_SQUARE; return 1;
    case PAD_L1:       *out = SL_IN_L1; return 1;
    case PAD_R1:       *out = SL_IN_R1; return 1;
    case PAD_L2:       *out = SL_IN_L2; return 1;
    case PAD_R2:       *out = SL_IN_R2; return 1;
    case PAD_OPTIONS:  *out = SL_IN_OPTIONS; return 1;
    default:           return 0;
    }
}

static int is_direction(sl_input in) { return in <= SL_IN_RIGHT; }

// Handles one button. Screens register what can take focus while drawing, so
// redraw the canvas straight away when something changed; the next button
// then moves from the screen as it now is. Returns 1 if it changed.
static int feed(sl_app *app, sl_ui *ui, sl_input in)
{
    if (!sl_app_input(app, ui, in))
        return 0;
    sl_app_draw(app, ui);
    return 1;
}

// Reads the clock; returns 1 if the minute changed.
static int update_clock(sl_app *app)
{
    time_t now = time(NULL);
    struct tm tm;
    struct tm *t = sl_plat_local_tm((long)now, &tm);   // the console's time zone
    if (!t || (t->tm_hour == app->hour && t->tm_min == app->minute))
        return 0;
    app->hour = t->tm_hour;
    app->minute = t->tm_min;
    return 1;
}

int sl_ui_run(const char *version)
{
    if (sceSysmoduleLoadModule(SYSMODULE_FREETYPE) < 0)
        return -1;
    int fonts_ok = -1;
    for (size_t i = 0; i < sizeof(k_font_dirs) / sizeof(k_font_dirs[0]) && fonts_ok != 0; i++)
    {
        sl_font_shutdown();
        fonts_ok = sl_font_init(k_font_dirs[i]);
    }
    if (fonts_ok != 0)
        return -2;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0)
        return -3;
    SDL_Window *window = SDL_CreateWindow("sleepless", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                          SL_SCREEN_W, SL_SCREEN_H, 0);
    SDL_Surface *surface = window ? SDL_GetWindowSurface(window) : NULL;
    if (!surface)
    {
        SDL_Quit();
        return -4;
    }
    if (SDL_NumJoysticks() > 0)
        SDL_JoystickOpen(0);

    static sl_canvas canvas;
    if (sl_canvas_init(&canvas, SL_SCREEN_W, SL_SCREEN_H) != 0)
    {
        SDL_Quit();
        return -5;
    }

    // Reads the console (users, games, sessions, trophies...) on first use.
    static sl_app app;
    static sl_ui ui;
    sl_app_init(&app, version);
    sl_app_started(&app);
    ui.c = &canvas;
    ui.focus = ID_TAB0 + app.tab;
    update_clock(&app);
    sl_app_draw(&app, &ui);

    int dirty = 1;
    int held = -1;              // direction being held (d-pad or left stick), for auto-repeat
    Uint32 next_repeat = 0;
    Uint32 next_clock = 0;
    Uint32 next_tick = 0;
    int stick_x = 0, stick_y = 0;

    for (;;)
    {
        SDL_Event ev;
        while (SDL_PollEvent(&ev))
        {
            sl_input in;
            if (ev.type == SDL_JOYBUTTONDOWN && map_button(ev.jbutton.button, &in))
            {
                dirty |= feed(&app, &ui, in);
                if (is_direction(in))
                {
                    held = in;
                    next_repeat = SDL_GetTicks() + 400;
                }
            }
            else if (ev.type == SDL_JOYBUTTONUP && map_button(ev.jbutton.button, &in) && (int)in == held)
                held = -1;
            else if (ev.type == SDL_JOYAXISMOTION && ev.jaxis.axis <= 1)
            {
                // Left stick works like the d-pad.
                int v = ev.jaxis.value, dir = v > 20000 ? 1 : v < -20000 ? -1 : 0;
                int *last = ev.jaxis.axis == 0 ? &stick_x : &stick_y;
                if (dir != *last)
                {
                    *last = dir;
                    if (dir)
                    {
                        in = ev.jaxis.axis == 0 ? (dir > 0 ? SL_IN_RIGHT : SL_IN_LEFT)
                                                : (dir > 0 ? SL_IN_DOWN : SL_IN_UP);
                        dirty |= feed(&app, &ui, in);
                        held = in;
                        next_repeat = SDL_GetTicks() + 400;
                    }
                    else
                        held = -1;
                }
            }
        }

        Uint32 now = SDL_GetTicks();
        if (held >= 0 && (Sint32)(now - next_repeat) >= 0)
        {
            dirty |= feed(&app, &ui, (sl_input)held);
            next_repeat = now + 110;
        }
        // Background work (gowithme.club) that changed what the screen shows.
        if ((Sint32)(now - next_tick) >= 0)
        {
            if (sl_app_tick(&app))
            {
                sl_app_draw(&app, &ui);
                dirty = 1;
            }
            next_tick = now + 250;
        }
        if ((Sint32)(now - next_clock) >= 0)
        {
            if (update_clock(&app))
            {
                sl_app_draw(&app, &ui);
                dirty = 1;
            }
            next_clock = now + 1000;
        }

        if (dirty)
        {
            SDL_LockSurface(surface);
            SDL_ConvertPixels(SL_SCREEN_W, SL_SCREEN_H, SDL_PIXELFORMAT_ARGB8888, canvas.px, SL_SCREEN_W * 4,
                              surface->format->format, surface->pixels, surface->pitch);
            SDL_UnlockSurface(surface);
            SDL_UpdateWindowSurface(window);
            dirty = 0;
        }
        SDL_Delay(16);
    }
    return 0;
}
