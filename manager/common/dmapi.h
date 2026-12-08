/* Interface between the DesorusMods core and each mod DLL.
 * The core loads plugins\DesorusMods\<Mod>\<Mod>.dll and calls its exported
 * DesorusMods_ModInit(api) once, while the game starts.
 * Version 2 adds the shared services: the core is the only owner of the game code that several
 * mods may need (the texts of the game, the option table) and keeps a list of what each mod
 * uses, so that two mods never use the same thing. A mod checks api->version before using them. */
#ifndef DM_API_H
#define DM_API_H
#include <wchar.h>
#include "sigscan.h"
#define DM_API_VERSION 3
#define DM_LANGS 23             /* language numbers of the game: 1 English ... 22 Arabic */

/* kinds of shared resources (claim) */
/* DM_RES_HUD (version 3): numbers of HUD elements that a mod uses to store a value in the game
 * settings */
enum { DM_RES_TEXT = 1, DM_RES_OPTION = 2, DM_RES_OBJECT = 3, DM_RES_HUD = 4 };

typedef struct DMApi {
    unsigned version;                               /* DM_API_VERSION or later */
    DM_FindSigsFn find_sigs;                        /* signature search of the core */
    void (*log)(void *ctx, const char *fmt, ...);   /* writes a line to the mod's log */
    void *log_ctx;                                  /* the mod: pass it to every function */
    unsigned parts;                                 /* parts of the mod the player chose (bits), all if not set */
    /* ---- version 2 ---- */
    /* new game texts: ids first..first+count-1; table[lang * count + i] is text i in language
     * lang (0..DM_LANGS-1); a NULL row uses English (1). The core serves them to the game.
     * 1 = registered, 0 = refused (ids used by another mod; the log says which). */
    int (*add_texts)(void *ctx, uint32_t first, uint32_t count, const wchar_t *const *table);
    /* takes a yes/no option of the game's option table by its name hash: its read and write
     * functions become get (unsigned char get(void *obj)) and set (void set(void *obj, unsigned char v)).
     * Returns the game function that tells the game an option changed (call it as
     * notify((char *)obj + 8, hash) after a change), or NULL if refused (used by another mod
     * or the game code is not as expected; the log says why). */
    void *(*take_option)(void *ctx, uint32_t hash, void *get, void *set);
    /* any other shared resource (for example the ids of new game objects): 1 = it is the mod's,
     * 0 = refused (another mod has some of it; the log says which) */
    int (*claim)(void *ctx, int kind, uint64_t first, uint32_t count);
} DMApi;
typedef int (*DM_ModInitFn)(const DMApi *api);
#endif
