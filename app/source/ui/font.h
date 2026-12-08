// Text drawing with FreeType.
//
// On the PS4 FreeType comes from the system (libSceFreeType, loaded with
// sceSysmoduleLoadModule(0x009A) before sl_font_init); on the desktop preview
// it is the normal libfreetype. Text is UTF-8.

#ifndef SL_UI_FONT_H
#define SL_UI_FONT_H

#include "canvas.h"

// The typefaces in app/assets/fonts. Weights follow the mockup's CSS.
typedef enum
{
    SL_FONT_LIGHT,      // Source Sans 3, weight 300
    SL_FONT_REGULAR,    // Source Sans 3, weight 400
    SL_FONT_SEMIBOLD,   // Source Sans 3, weight 600
    SL_FONT_BOLD,       // Source Sans 3, weight 700
    SL_FONT_LOGO,       // mononoki Bold, the "sleepless" wordmark
    SL_FONT_MONO,       // mononoki Regular, file names
    SL_FONT_COUNT
} sl_font_id;

typedef enum { SL_ALIGN_LEFT, SL_ALIGN_CENTER, SL_ALIGN_RIGHT } sl_align;

// Loads every font from dir (for example "/app0/assets/fonts"). Returns 0 on
// success, or -1 and leaves a message in sl_font_error().
int  sl_font_init(const char *dir);
void sl_font_shutdown(void);
const char *sl_font_error(void);

// Width in pixels of text at size px (the CSS font-size).
int sl_text_width(sl_font_id font, int px, const char *text);

// Draws text whose CSS line box starts at y (the top of the text as laid out
// in the mockup, with line-height: normal). x is the left edge, centre or right
// edge depending on align. letter_spacing is extra pixels after each glyph.
// Returns the width drawn.
int sl_draw_text(sl_canvas *c, sl_font_id font, int px, float x, float y, sl_align align,
                 uint32_t color, const char *text);
int sl_draw_text_ls(sl_canvas *c, sl_font_id font, int px, float x, float y, sl_align align,
                    float letter_spacing, uint32_t color, const char *text);

// Height of the CSS line box (line-height: normal) for this font and size.
int sl_line_height(sl_font_id font, int px);

// Like sl_draw_text, but cuts the text with "…" so it fits max_width.
int sl_draw_text_fit(sl_canvas *c, sl_font_id font, int px, float x, float y,
                     int max_width, uint32_t color, const char *text);

// Draws text broken into lines at spaces so each fits max_width, line_h apart.
// Returns the number of lines.
int sl_draw_text_wrap(sl_canvas *c, sl_font_id font, int px, float x, float y,
                      int max_width, int line_h, uint32_t color, const char *text);

#endif
