// sleepless's own files in /data/sleepless:
//   edits.txt      changes made in the app (hidden games, statuses, deleted
//                  history). sessions.log itself is never rewritten, because
//                  the tracker keeps adding to it; deletions are applied when
//                  it is read.
//   titles.txt     names of every title seen, so uninstalled games keep them
//   content_ids.txt  each title's content id (its region), kept the same way
//   settings.txt   the Settings tab
// plus backups and exports on a USB drive.

#ifndef SL_UI_STORE_H
#define SL_UI_STORE_H

#include <stdint.h>
#include "data.h"

// Edits
void sl_store_load_edits(void);
int  sl_store_session_deleted(const char *title, uint32_t user, long start);
int  sl_store_game_hidden(const char *title);
int  sl_store_game_status(const char *title);        // -1 when not set
int  sl_store_game_kind(const char *title);          // sl_kind chosen by the user, -1 when not set
int  sl_store_set_kind(const char *title, int kind);
int  sl_store_hidden_count(void);
int  sl_store_set_hidden(const char *title, int hidden);
int  sl_store_unhide_all(void);
int  sl_store_set_status(const char *title, int status);
int  sl_store_delete_session(const char *title, uint32_t user, long start);
// user 0: every user
int  sl_store_delete_game(const char *title, uint32_t user);
int  sl_store_delete_all(void);
// Merged duplicates: FROM's sessions, trophies and play counts count as INTO's.
// NULL when the title is not merged. into "" undoes a merge.
const char *sl_store_merged_into(const char *title);
int  sl_store_set_merge(const char *from, const char *into);
// The merges in effect. Returns how many.
int  sl_store_merges(char from[][32], char into[][32], int max);

// Title names
int  sl_store_title_name(const char *title, char *out, int n);
int  sl_store_content_id(const char *title, char *out, int n);
// Saves names and content ids of installed titles.
void sl_store_remember_titles(const sl_data *d);

// Settings: one "key=value" per line.
int  sl_store_setting(const char *key, int fallback);
void sl_store_settings_begin(void);
void sl_store_settings_put(const char *key, int value);
int  sl_store_settings_end(void);                    // 0 when saved

// Forgets what was read, after files were replaced (restore).
void sl_store_forget(void);

// "/data/sleepless" under the console root.
const char *sl_store_dir(void);
// Latest export or backup time, 0 when none.
long sl_store_last_export(void);
void sl_store_note_export(long when);
// Latest USB backup (by hand or automatic), 0 when none.
long sl_store_last_backup(void);
void sl_store_note_backup(long when);

#endif
