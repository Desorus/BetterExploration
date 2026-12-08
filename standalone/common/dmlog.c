/* Log files of our mods (DesorusMods). See dmlog.h. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "dmlog.h"

int dm_make_dirs(const wchar_t *dir)
{
    wchar_t p[MAX_PATH + 64];
    lstrcpynW(p, dir, MAX_PATH + 64);
    for (wchar_t *s = p + 3; *s; s++)
        if (*s == L'\\') { *s = 0; CreateDirectoryW(p, NULL); *s = L'\\'; }
    CreateDirectoryW(p, NULL);
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

int dm_log_open(DMLog *l, const wchar_t *dir, const wchar_t *base)
{
    l->h = INVALID_HANDLE_VALUE;
    l->size = 0;
    if (!l->cs_ok) { InitializeCriticalSection(&l->cs); l->cs_ok = 1; }
    if (!dm_make_dirs(dir)) return 0;
    for (int k = 1; k <= 2 && l->h == INVALID_HANDLE_VALUE; k++) {
        wchar_t p[MAX_PATH + 128];
        if (k == 1) swprintf(p, MAX_PATH + 128, L"%ls\\%ls.log", dir, base);
        else        swprintf(p, MAX_PATH + 128, L"%ls\\%ls_2.log", dir, base);
        /* kept open while the game runs; other processes may read it but not write it */
        l->h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    return l->h != INVALID_HANDLE_VALUE;
}

void dm_log(DMLog *l, const char *fmt, ...)
{
    if (!l || l->h == INVALID_HANDLE_VALUE || !l->cs_ok) return;
    char b[1024];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = snprintf(b, sizeof b, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt);
    int m = vsnprintf(b + n, sizeof b - n - 2, fmt, a);
    va_end(a);
    if (m < 0) m = 0;
    n += m; if (n > (int)sizeof b - 3) n = sizeof b - 3;
    b[n++] = '\r'; b[n++] = '\n';
    EnterCriticalSection(&l->cs);
    DWORD w = 0;
    if (l->size + n + 64 <= DM_LOG_MAX) {
        WriteFile(l->h, b, n, &w, NULL);
        l->size += n;
    } else if (l->size < DM_LOG_MAX) {             /* the last line says why the log stops */
        static const char full[] = "Log limit reached (64 KB): no more lines are written.\r\n";
        WriteFile(l->h, full, sizeof full - 1, &w, NULL);
        l->size = DM_LOG_MAX;
    }
    FlushFileBuffers(l->h);
    LeaveCriticalSection(&l->cs);
}

void dm_log_game(DMLog *l)
{
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH);
    const wchar_t *name = wcsrchr(exe, L'\\'); name = name ? name + 1 : exe;
    LARGE_INTEGER sz = { 0 };
    HANDLE h = CreateFileW(exe, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { GetFileSizeEx(h, &sz); CloseHandle(h); }
    const wchar_t *cmd = GetCommandLineW();
    const char *store = !_wcsicmp(name, L"ACValhalla_Plus.exe") ? "Ubisoft+" :
                        (cmd && wcsstr(cmd, L"-uplay_steam_mode")) ? "Steam" : "Ubisoft Connect or other";
    char n8[MAX_PATH]; WideCharToMultiByte(CP_UTF8, 0, name, -1, n8, sizeof n8, NULL, NULL);
    dm_log(l, "Game: %s, %lld bytes, store: %s, process %lu", n8, (long long)sz.QuadPart, store, GetCurrentProcessId());
}
