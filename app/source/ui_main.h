#ifndef SL_UI_MAIN_H
#define SL_UI_MAIN_H

// Opens the sleepless window and runs it until the app is closed with the PS
// button. Returns only if the window could not be set up (negative value).
// version is shown in Settings, About.
int sl_ui_run(const char *version);

#endif
