/* Log files of our mods (DesorusMods). One file per game process (the game starts two):
 * <Mod>.log, or <Mod>_2.log if the first one is in use. Rewritten on every start, at most
 * 64 KB each. Paths with the Windows user name are never written. */
#ifndef DM_LOG_H
#define DM_LOG_H
#include <windows.h>
#define DM_LOG_MAX 65536
typedef struct { HANDLE h; DWORD size; CRITICAL_SECTION cs; int cs_ok; } DMLog;
int  dm_log_open(DMLog *l, const wchar_t *dir, const wchar_t *base);   /* creates dir if needed */
void dm_log(DMLog *l, const char *fmt, ...);
void dm_log_game(DMLog *l);         /* game executable, its size and the store */
int  dm_make_dirs(const wchar_t *dir);
#endif
