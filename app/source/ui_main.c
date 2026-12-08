// The sleepless window on the PS4: SDL2 for the screen and the controller,
// our own software canvas (ui/canvas.c) for drawing.
//
// Every screen draws into a 1920 x 1080 canvas; when something changed it is
// converted into the SDL window surface and shown. Nothing is drawn while the
// screen stays the same, so the app costs almost nothing when left open.

#include "ui_main.h"
#include "ui/canvas.h"
#include "ui/font.h"
#include "ui/library.h"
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
    case PAD_UP:       *out = SL_INPUT_UP; return 1;
    case PAD_DOWN:     *out = SL_INPUT_DOWN; return 1;
    case PAD_LEFT:     *out = SL_INPUT_LEFT; return 1;
    case PAD_RIGHT:    *out = SL_INPUT_RIGHT; return 1;
    case PAD_CROSS:    *out = SL_INPUT_CROSS; return 1;
    case PAD_CIRCLE:   *out = SL_INPUT_CIRCLE; return 1;
    case PAD_TRIANGLE: *out = SL_INPUT_TRIANGLE; return 1;
    case PAD_SQUARE:   *out = SL_INPUT_SQUARE; return 1;
    case PAD_L1:       *out = SL_INPUT_L1; return 1;
    case PAD_R1:       *out = SL_INPUT_R1; return 1;
    default:           return 0;
    }
}

static void update_clock(sl_library *lib)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t)
        snprintf(lib->clock, sizeof(lib->clock), "%02d:%02d", t->tm_hour, t->tm_min);
}

int sl_ui_run(void)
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

    sl_canvas canvas;
    if (sl_canvas_init(&canvas, SL_SCREEN_W, SL_SCREEN_H) != 0)
    {
        SDL_Quit();
        return -5;
    }

    // Example data until the tracker's log is read (next step).
    sl_library lib;
    sl_library_sample(&lib);
    sl_library_view view = { 0, 0 };

    int dirty = 1;
    int held = -1;              // d-pad button being held, for auto-repeat
    Uint32 next_repeat = 0;
    Uint32 next_clock = 0;

    for (;;)
    {
        SDL_Event ev;
        while (SDL_PollEvent(&ev))
        {
            sl_input in;
            if (ev.type == SDL_JOYBUTTONDOWN && map_button(ev.jbutton.button, &in))
            {
                dirty |= sl_library_input(&lib, &view, in);
                if (ev.jbutton.button == PAD_UP || ev.jbutton.button == PAD_DOWN)
                {
                    held = ev.jbutton.button;
                    next_repeat = SDL_GetTicks() + 400;
                }
            }
            else if (ev.type == SDL_JOYBUTTONUP && ev.jbutton.button == held)
                held = -1;
        }

        Uint32 now = SDL_GetTicks();
        if (held >= 0 && (Sint32)(now - next_repeat) >= 0)
        {
            sl_input in;
            if (map_button(held, &in))
                dirty |= sl_library_input(&lib, &view, in);
            next_repeat = now + 90;
        }
        if ((Sint32)(now - next_clock) >= 0)
        {
            char before[8];
            snprintf(before, sizeof(before), "%s", lib.clock);
            update_clock(&lib);
            dirty |= SDL_strcmp(before, lib.clock) != 0;
            next_clock = now + 1000;
        }

        if (dirty)
        {
            sl_library_draw(&canvas, &lib, &view);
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
