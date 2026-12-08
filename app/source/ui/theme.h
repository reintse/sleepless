// Colours and sizes taken from the UI mockup ("PS4 Playtime Tracker – UI
// mockup.html"), measured on its 1920 x 1080 TV frames. Names follow what the
// colour is used for, not the CSS.

#ifndef SL_UI_THEME_H
#define SL_UI_THEME_H

#include "canvas.h"

#define SL_SCREEN_W 1920
#define SL_SCREEN_H 1080

// Page
#define SL_C_BG             SL_RGB(7, 16, 39)       // #071027 page background
#define SL_C_CURVE_1        SL_RGBA(42, 79, 154, 89)    // #2a4f9a at .35, background wave
#define SL_C_CURVE_2        SL_RGBA(42, 79, 154, 56)    // #2a4f9a at .22
#define SL_C_CURVE_3        SL_RGBA(61, 108, 192, 36)   // #3d6cc0 at .14

// Surfaces
#define SL_C_PANEL          SL_RGB(13, 26, 54)      // tiles, sections, user pill
#define SL_C_PANEL_BORDER   SL_RGB(26, 43, 82)
#define SL_C_RAISED         SL_RGB(19, 36, 74)      // dropdowns, chips, trophy rows, calendar day box
#define SL_C_RAISED_BORDER  SL_RGB(35, 57, 106)
#define SL_C_ROW_SELECTED   SL_RGB(22, 41, 90)
#define SL_C_FOCUS          SL_RGB(156, 196, 255)   // focus ring, links, active dots
#define SL_C_FOCUS_RING     SL_RGB(240, 246, 255)   // controller highlight, brighter than any "selected" look
#define SL_C_SELECTED_EDGE  SL_RGB(45, 74, 133)     // border of a selected item that is not highlighted
#define SL_C_FOCUS_GLOW     SL_RGBA(76, 141, 255, 89)   // rgba(76,141,255,.35)
#define SL_C_DOT_IDLE       SL_RGB(45, 74, 133)
#define SL_C_AVATAR         SL_RGB(45, 91, 176)
#define SL_C_TAB_ACTIVE_BG  SL_RGB(213, 222, 236)
#define SL_C_CHECKBOX       SL_RGB(76, 141, 255)

// Text
#define SL_C_TEXT           SL_RGB(213, 222, 236)   // main text
#define SL_C_TEXT_BRIGHT    SL_RGB(230, 237, 248)
#define SL_C_TEXT_SOFT      SL_RGB(183, 195, 216)   // tabs, hints, secondary lines
#define SL_C_TEXT_MUTED     SL_RGB(141, 155, 179)   // labels
#define SL_C_TEXT_ON_LIGHT  SL_RGB(7, 16, 39)
#define SL_C_LINK           SL_RGB(156, 196, 255)

// Play calendar, least to most play
#define SL_C_CAL_0          SL_RGB(18, 32, 63)
#define SL_C_CAL_1          SL_RGB(24, 58, 115)
#define SL_C_CAL_2          SL_RGB(36, 89, 168)
#define SL_C_CAL_3          SL_RGB(61, 127, 224)
#define SL_C_CAL_4          SL_RGB(156, 196, 255)

// Logo bars
#define SL_C_LOGO_DIM       SL_HEX(0x2d5bb0)
#define SL_C_LOGO_BRIGHT    SL_HEX(0x4c8dff)

// Controller hint glyphs
#define SL_C_HINT_DISC      SL_HEX(0x13244a)
#define SL_C_HINT_CROSS     SL_HEX(0x7aa7e8)
#define SL_C_HINT_CIRCLE    SL_HEX(0xe08a8a)
#define SL_C_HINT_TRIANGLE  SL_HEX(0x6cc7a8)
#define SL_C_R1_BORDER      SL_HEX(0x3a5694)

// Badges: background and text colour per storage place
#define SL_C_BADGE_INT_BG   SL_RGB(26, 47, 92)
#define SL_C_BADGE_INT_FG   SL_RGB(169, 199, 239)
#define SL_C_BADGE_EXT_BG   SL_RGB(15, 58, 68)
#define SL_C_BADGE_EXT_FG   SL_RGB(134, 220, 208)
#define SL_C_BADGE_UNI_BG   SL_RGB(61, 44, 20)
#define SL_C_BADGE_UNI_FG   SL_RGB(240, 194, 126)
#define SL_C_BADGE_RA_BG    SL_RGB(46, 35, 80)
#define SL_C_BADGE_RA_FG    SL_RGB(205, 182, 255)

// Patch / cheat chips
#define SL_C_CHIP_ON_BG     SL_RGB(15, 58, 58)
#define SL_C_CHIP_ON_FG     SL_RGB(159, 230, 215)
#define SL_C_CHIP_OFF_BG    SL_RGB(26, 35, 55)
#define SL_C_CHIP_OFF_FG    SL_RGB(169, 180, 198)

// Layout
#define SL_MARGIN_X         56      // left and right page margin
#define SL_RADIUS_PANEL     24
#define SL_RADIUS_ROW       18
#define SL_RADIUS_ICON      12
#define SL_RADIUS_PILL      999

#endif
