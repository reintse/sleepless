// Desktop preview of the sleepless screens.
//
// Draws a screen with the same code the PS4 app uses and saves it as a PPM
// image, so layout changes can be checked against the mockup without a console.
//
//   make -C tools/ui_preview
//   tools/ui_preview/preview out.ppm [down-presses]
//
// The optional number moves the selection down that many rows first.

#include "../../app/source/ui/canvas.h"
#include "../../app/source/ui/font.h"
#include "../../app/source/ui/library.h"
#include "../../app/source/ui/theme.h"

#include <stdio.h>
#include <stdlib.h>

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

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "library.ppm";
    int downs = argc > 2 ? atoi(argv[2]) : 0;
    if (sl_font_init(FONT_DIR) != 0)
    {
        fprintf(stderr, "fonts: %s\n", sl_font_error());
        return 1;
    }
    sl_canvas c;
    if (sl_canvas_init(&c, SL_SCREEN_W, SL_SCREEN_H) != 0)
        return 1;

    sl_library lib;
    sl_library_sample(&lib);
    sl_library_view view = { 0, 0 };
    for (int i = 0; i < downs; i++)
        sl_library_input(&lib, &view, SL_INPUT_DOWN);

    sl_library_draw(&c, &lib, &view);
    if (write_ppm(&c, out) != 0)
    {
        fprintf(stderr, "could not write %s\n", out);
        return 1;
    }
    printf("wrote %s\n", out);
    sl_canvas_free(&c);
    sl_font_shutdown();
    return 0;
}
