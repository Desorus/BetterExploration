/* Shared game resources of my mods (DesorusMods): one owner for each of them.
 * Used by the DesorusMods core (manager form) and by a standalone version.dll.
 *  - Texts: one hook on the game function that gets a text by its number; each mod adds its own
 *    numbers with their translations.
 *  - Options: the yes/no options of the game's option table that have no row in the menus can
 *    store a mod's own setting; each one has one owner.
 *  - Claims: a list of what each mod uses (text numbers, options, ids of new game objects, HUD
 *    elements used as storage), so that two mods never use the same thing.
 * 'owner' is the name of the mod (for the log); 'why' gets the reason when something is refused. */
#ifndef DM_SHARED_H
#define DM_SHARED_H
#include <stdint.h>
#include <wchar.h>
#include "sigscan.h"

int   dms_claim(const char *owner, int kind, uint64_t first, uint32_t count, char *why, int nwhy);
int   dms_add_texts(const char *owner, uint32_t first, uint32_t count, const wchar_t *const *table, char *why, int nwhy);
void *dms_take_option(const char *owner, uint32_t hash, void *get, void *set, DM_FindSigsFn find, char *why, int nwhy);
/* texts: find the game functions (before any mod changes them), then hook (after the mods
 * have added their texts). 1 = done */
int   dms_texts_find(DM_FindSigsFn find, char *why, int nwhy);
int   dms_texts_start(char *why, int nwhy);
int   dms_text_ranges(void);            /* number of text ranges added */
#endif
