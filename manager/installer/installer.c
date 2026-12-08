/* Better Exploration - standalone form: installer, and uninstaller when built with -DUNINSTALL.
 * Run from the game folder.
 *
 * Installs version.dll (compass, territory panel and exploration beams options) and changes
 * eight entries in the game forges:
 *   DataPC_patch_01.forge          Interface options page (Compass and Territory Panel values)
 *   DataPC_patch_01.forge          options page with Exploration Beams (third value)
 *   DataPC_patch_01.forge          map legend (UIIconSettingsManager_ACK)
 *   DataPC_patch_01.forge          world map UI (legend category limit 10 -> 30)
 *   dlc_20\DataPC_20_dlc.forge     Wrath of the Druids legend icons     (only if present)
 *   DataPC_207_dlc_patch_01.forge  The Siege of Paris legend icons      (only if present)
 *   dlc_148\DataPC_148_dlc.forge   Dawn of Ragnarok legend icons        (only if present)
 *   dlc_148\DataPC_148_dlc.forge   Dawn of Ragnarok icon registry       (only if present)
 *
 * The forges are never rewritten: each modified entry is appended at the end of its file as
 * [new entry][64-byte tag "VHMODTR1"] and the entry's index record is pointed at it.
 * Tag: id u32, length u32, position i64, base i64, original index entry (20 bytes),
 *      crc32 of the entry, reserved u32, crc32 of the first 60 bytes.
 * Several mods using this scheme can be installed and removed in any order. Removing one
 * restores its original index entry, moves the mods behind it and truncates the file, so
 * with no other mods installed each forge is the original file byte for byte.
 *
 * Better Exploration includes Better Compass, Better Territory Panel, Better Compass And
 * Territory Panel and Better Map Legend, so it is never installed together with them.
 * It is not installed next to another of my mods either (Better Movement standalone, or any mod
 * in the DesorusMods manager form): to use several of them together, the manager form is used.
 * Installation is all or nothing: every file is checked before anything is changed.
 * The version.dll writes its log in the game folder (BetterExploration.log, and
 * BetterExploration_2.log for the second game process).
 * After uninstalling, the uninstaller also deletes the logs, the installer and itself.
 */
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#ifndef TITLE
#define TITLE      L"Better Exploration v1.00"
#endif
#ifndef DLL_MARKER
#define DLL_MARKER "BetterExploration version.dll"     /* string inside our version.dll */
#endif
#ifndef UNINSTALL
extern const unsigned char g_d0[], g_d0e[], g_d1[], g_d1e[], g_d2[], g_d2e[], g_d3[], g_d3e[], g_d4[], g_d4e[],
                           g_d5[], g_d5e[], g_d6[], g_d6e[], g_d7[], g_d7e[], g_dll[], g_dllEnd[];
__asm__(".section .rdata,\"dr\"\n"
        ".globl g_d0\ng_d0: .incbin \"options_page.bin\"\n.globl g_d0e\ng_d0e:\n"
        ".globl g_d1\ng_d1: .incbin \"legend.bin\"\n.globl g_d1e\ng_d1e:\n"
        ".globl g_d2\ng_d2: .incbin \"legend_ui.bin\"\n.globl g_d2e\ng_d2e:\n"
        ".globl g_d3\ng_d3: .incbin \"legend_ireland.bin\"\n.globl g_d3e\ng_d3e:\n"
        ".globl g_d4\ng_d4: .incbin \"legend_paris.bin\"\n.globl g_d4e\ng_d4e:\n"
        ".globl g_d5\ng_d5: .incbin \"legend_ragnarok.bin\"\n.globl g_d5e\ng_d5e:\n"
        ".globl g_d6\ng_d6: .incbin \"registry_ragnarok.bin\"\n.globl g_d6e\ng_d6e:\n"
        ".globl g_d7\ng_d7: .incbin \"gameplay_page.bin\"\n.globl g_d7e\ng_d7e:\n"
        ".globl g_dll\ng_dll: .incbin \"version.dll\"\n.globl g_dllEnd\ng_dllEnd:\n.text\n");
#endif

typedef struct { const wchar_t *file; uint64_t fid; uint32_t crc; int optional; uint32_t mod; } Target;
#define NT 8
static const Target T[NT] = {   /* crc = crc32 of the original entry */
    { L"DataPC_patch_01.forge",         0x1c8c79d4a51ULL, 0x0cec2a52u, 0, 45 },
    { L"DataPC_patch_01.forge",         0x1901062d366ULL, 0xe3a324c8u, 0, 46 },
    { L"DataPC_patch_01.forge",         0x4591339711ULL,  0x63b8639du, 0, 47 },
    { L"dlc_20\\DataPC_20_dlc.forge",    0x1dfa004147eULL, 0xa4ba1fe5u, 1, 46 },
    { L"DataPC_207_dlc_patch_01.forge", 0x1e27bc8a6eaULL, 0xd7d71b37u, 1, 46 },
    { L"dlc_148\\DataPC_148_dlc.forge",  0x1e8db77b4fbULL, 0x936ee368u, 1, 46 },
    { L"dlc_148\\DataPC_148_dlc.forge",  0x1dee453e5efULL, 0x8328210cu, 1, 48 },
    { L"DataPC_patch_01.forge",         0x1c8c79d086aULL, 0x37aff6bbu, 0, 49 },
};
#ifndef UNINSTALL
/* the separate mods that Better Exploration includes, and Better Movement (mod 50) */
typedef struct { uint32_t mod; const char *marker; const wchar_t *name; } Separate;
static const Separate SEP[] = {
    { 39, "BetterCompass version.dll",                  L"Better Compass" },
    { 40, "BetterTerritoryPanel version.dll",           L"Better Territory Panel" },
    { 41, "BetterCompassAndTerritoryPanel version.dll", L"Better Compass And Territory Panel" },
    { 42, NULL,                                         L"Better Map Legend" },
    { 43, NULL,                                         L"Better Map Legend" },
    { 44, NULL,                                         L"Better Map Legend" },
    { 50, "BetterMovement version.dll",                 L"Better Movement" },
};
#define NSEP 7
#endif

static void message(const wchar_t *t, UINT icon)
{
    MessageBoxW(NULL, t, TITLE, MB_OK | icon);
}

/* ---------- crc32 ---------- */
static uint32_t g_crcTable[256];
static uint32_t crc32_add(uint32_t c, const unsigned char *p, size_t n)
{
    if (!g_crcTable[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1; g_crcTable[i] = v; }
    while (n--) c = g_crcTable[(c ^ *p++) & 0xff] ^ (c >> 8);
    return c;
}
static uint32_t crc32_of(const void *p, size_t n) { return ~crc32_add(0xFFFFFFFFu, p, n); }

/* ---------- forge file ---------- */
static HANDLE g_f;
static int64_t g_size;
static int seek_to(int64_t pos) { LARGE_INTEGER p; p.QuadPart = pos; return SetFilePointerEx(g_f, p, NULL, FILE_BEGIN); }
static int read_at(int64_t pos, void *b, DWORD n) { DWORD r = 0; return seek_to(pos) && ReadFile(g_f, b, n, &r, NULL) && r == n; }
static int write_at(int64_t pos, const void *b, DWORD n) { DWORD w = 0; return seek_to(pos) && WriteFile(g_f, b, n, &w, NULL) && w == n; }
static int truncate_at(int64_t pos) { return seek_to(pos) && SetEndOfFile(g_f) && (g_size = pos, 1); }
#ifndef UNINSTALL
static uint32_t crc_range(int64_t pos, int64_t n, int *ok)
{
    static unsigned char b[1 << 20];
    uint32_t c = 0xFFFFFFFFu; *ok = 1;
    while (n > 0) { DWORD k = n > (int64_t)sizeof b ? sizeof b : (DWORD)n; if (!read_at(pos, b, k)) { *ok = 0; return 0; } c = crc32_add(c, b, k); pos += k; n -= k; }
    return ~c;
}
#endif

/* ---------- index ---------- */
static int64_t index_position(uint64_t fid)
{
    int64_t fdh;
    if (!read_at(13, &fdh, 8)) return -1;
    for (int loops = 0; fdh > 0 && fdh < g_size && loops < 1000; loops++) {
        int32_t cnt; int64_t ptr, ix, next;
        if (!read_at(fdh, &cnt, 4) || !read_at(fdh + 16, &next, 8) || !read_at(fdh + 36, &ptr, 8) || !read_at(ptr + 8, &ix, 8)) return -1;
        if (cnt < 0 || cnt > 1000000) return -1;
        unsigned char *b = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cnt * 20 + 1);
        if (!b) return -1;
        int64_t r = -1;
        if (read_at(ix, b, (DWORD)cnt * 20))
            for (int i = 0; i < cnt; i++) { uint64_t f; memcpy(&f, b + 20 * i + 8, 8); if (f == fid) { r = ix + 20LL * i; break; } }
        HeapFree(GetProcessHeap(), 0, b);
        if (r >= 0) return r;
        fdh = next;
    }
    return -1;
}

/* ---------- tags ---------- */
typedef struct { uint32_t id, len; int64_t pos, base; unsigned char idx[20]; uint32_t crc; int64_t tag; } Mod;
static Mod g_mod[64];
static int g_nMods;            /* in file order */
static int64_t g_base;

static void read_mods(void)
{
    Mod tmp[64]; int n = 0;
    int64_t end = g_size;
    while (n < 64 && end >= 64) {
        unsigned char t[64];
        if (!read_at(end - 64, t, 64) || memcmp(t, "VHMODTR1", 8)) break;
        uint32_t ch; memcpy(&ch, t + 60, 4);
        if (crc32_of(t, 60) != ch) break;
        Mod m; memcpy(&m.id, t + 8, 4); memcpy(&m.len, t + 12, 4); memcpy(&m.pos, t + 16, 8); memcpy(&m.base, t + 24, 8);
        memcpy(m.idx, t + 32, 20); memcpy(&m.crc, t + 52, 4); m.tag = end - 64;
        if (m.pos + m.len != m.tag || m.pos < m.base) break;
        tmp[n++] = m;
        end = m.pos;
    }
    g_nMods = n;
    for (int i = 0; i < n; i++) g_mod[i] = tmp[n - 1 - i];
    g_base = n ? g_mod[0].base : g_size;
}

static void make_tag(unsigned char t[64], const Mod *m)
{
    memset(t, 0, 64);
    memcpy(t, "VHMODTR1", 8); memcpy(t + 8, &m->id, 4); memcpy(t + 12, &m->len, 4);
    memcpy(t + 16, &m->pos, 8); memcpy(t + 24, &m->base, 8); memcpy(t + 32, m->idx, 20);
    memcpy(t + 52, &m->crc, 4);
    uint32_t c = crc32_of(t, 60); memcpy(t + 60, &c, 4);
}

/* removes mod k from the file, moving the mods behind it and fixing their index entries */
static int remove_mod(int k)
{
    Mod m = g_mod[k];
    uint64_t fid; memcpy(&fid, m.idx + 8, 8);
    int64_t pi = index_position(fid);
    unsigned char cur[20];
    if (pi < 0 || !read_at(pi, cur, 20)) return 0;
    int64_t points; memcpy(&points, cur, 8);
    if (points == m.pos && !write_at(pi, m.idx, 20)) return 0;    /* index entry back to the original */
    int64_t dest = m.pos;
    for (int j = k + 1; j < g_nMods; j++) {
        Mod o = g_mod[j];
        DWORD n = o.len;
        unsigned char *b = HeapAlloc(GetProcessHeap(), 0, n + 1);
        if (!b || !read_at(o.pos, b, n)) return 0;
        uint64_t ofid; memcpy(&ofid, o.idx + 8, 8);
        int64_t opi = index_position(ofid);
        o.pos = dest;
        unsigned char t[64]; make_tag(t, &o);
        if (!write_at(dest, b, n) || !write_at(dest + n, t, 64)) return 0;
        HeapFree(GetProcessHeap(), 0, b);
        if (opi >= 0) {
            unsigned char e[20];
            if (read_at(opi, e, 20)) { int64_t ap; memcpy(&ap, e, 8); if (ap == g_mod[j].pos) { memcpy(e, &dest, 8); write_at(opi, e, 20); } }
        }
        dest += n + 64;
    }
    if (!truncate_at(dest)) return 0;
    read_mods();
    return 1;
}

static int find_mod(uint32_t id) { for (int i = 0; i < g_nMods; i++) if (g_mod[i].id == id) return i; return -1; }

/* ---------- files ---------- */
static wchar_t g_dir[MAX_PATH], g_dllPath[MAX_PATH], g_prevDllPath[MAX_PATH];
static int exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void target_path(const Target *tg, wchar_t *path) { swprintf(path, MAX_PATH + 64, L"%ls%ls", g_dir, tg->file); }

/* 1 if the file contains the given string */
static int file_has(const wchar_t *path, const char *marker)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = GetFileSize(h, NULL), r = 0;
    unsigned char *b = HeapAlloc(GetProcessHeap(), 0, n + 1);
    int yes = 0;
    if (b && ReadFile(h, b, n, &r, NULL) && r == n) {
        size_t l = strlen(marker);
        for (DWORD i = 0; i + l <= n && !yes; i++) if (b[i] == marker[0] && !memcmp(b + i, marker, l)) yes = 1;
    }
    if (b) HeapFree(GetProcessHeap(), 0, b);
    CloseHandle(h);
    return yes;
}

/* opens a forge; 0 ok, 1 missing, -1 cannot open, -2 unexpected format */
static int open_forge(const Target *tg, DWORD access)
{
    wchar_t path[MAX_PATH + 64]; target_path(tg, path);
    if (!exists(path)) return 1;
    g_f = CreateFileW(path, access, access == GENERIC_READ ? FILE_SHARE_READ : 0, NULL, OPEN_EXISTING, 0, NULL);
    if (g_f == INVALID_HANDLE_VALUE) return -1;
    LARGE_INTEGER sz; GetFileSizeEx(g_f, &sz); g_size = sz.QuadPart;
    char hdr[9];
    if (!read_at(0, hdr, 9) || memcmp(hdr, "scimitar", 9)) { CloseHandle(g_f); return -2; }
    read_mods();
    return 0;
}

#ifndef UNINSTALL
enum { ST_SKIP, ST_DONE, ST_TODO };
enum { E_MISSING = -1, E_OPEN = -2, E_FORMAT = -3, E_OTHER = -4, E_ORIGINAL = -5, E_SEPARATE = -6 };
static const wchar_t *g_sepName;
/* checks one target without changing anything; returns ST_* or a negative error */
static int check_target(const Target *tg, const unsigned char *d, uint32_t n)
{
    int r = open_forge(tg, GENERIC_READ);
    if (r == 1) return tg->optional ? ST_SKIP : E_MISSING;
    if (r == -1) return E_OPEN;
    if (r == -2) return E_FORMAT;
    for (int i = 0; i < NSEP; i++)
        if (find_mod(SEP[i].mod) >= 0) { g_sepName = SEP[i].name; CloseHandle(g_f); return E_SEPARATE; }
    int k = find_mod(tg->mod), st;
    if (k >= 0) st = (g_mod[k].len == n && g_mod[k].crc == crc32_of(d, n)) ? ST_DONE : E_OTHER;
    else {
        int64_t pi = index_position(tg->fid);
        unsigned char idx[20]; int64_t opos; int32_t olen; int ok;
        st = E_ORIGINAL;
        if (pi >= 0 && read_at(pi, idx, 20)) {
            memcpy(&opos, idx, 8); memcpy(&olen, idx + 16, 4);
            if (opos > 0 && olen > 0 && opos + olen <= g_base && crc_range(opos, olen, &ok) == tg->crc && ok) st = ST_TODO;
        }
    }
    CloseHandle(g_f);
    return st;
}

/* appends one modified entry; 1 ok, 0 error (the file is left as it was) */
static int install_target(const Target *tg, const unsigned char *d, uint32_t n)
{
    if (open_forge(tg, GENERIC_READ | GENERIC_WRITE) != 0) return 0;
    int64_t pi = index_position(tg->fid);
    unsigned char idx[20];
    int good = pi >= 0 && read_at(pi, idx, 20);
    if (good) {
        Mod m; m.id = tg->mod; m.len = n; m.pos = g_size; m.base = g_base; memcpy(m.idx, idx, 20); m.crc = crc32_of(d, n);
        unsigned char tag[64]; make_tag(tag, &m);
        unsigned char entry[20]; memcpy(entry, &m.pos, 8); memcpy(entry + 8, idx + 8, 8); memcpy(entry + 16, &n, 4);
        int64_t start = g_size;
        good = write_at(start, d, n) && write_at(start + n, tag, 64) && FlushFileBuffers(g_f) && write_at(pi, entry, 20);
        if (!good) { write_at(pi, idx, 20); truncate_at(start); }
    }
    CloseHandle(g_f);
    return good;
}

static int dll_is_current(void)
{
    HANDLE h = CreateFileW(g_dllPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = GetFileSize(h, NULL), r = 0, want = (DWORD)(g_dllEnd - g_dll);
    int same = 0;
    if (n == want) {
        unsigned char *b = HeapAlloc(GetProcessHeap(), 0, n + 1);
        if (b && ReadFile(h, b, n, &r, NULL) && r == n) same = !memcmp(b, g_dll, n);
        if (b) HeapFree(GetProcessHeap(), 0, b);
    }
    CloseHandle(h);
    return same;
}
static int write_file(const wchar_t *path, const void *d, DWORD n)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; int ok = WriteFile(h, d, n, &w, NULL) && w == n;
    CloseHandle(h);
    return ok;
}
#endif

/* removes this mod's entry from one target; 1 ok (or nothing to remove), 0 error */
static int uninstall_target(const Target *tg)
{
    int r = open_forge(tg, GENERIC_READ | GENERIC_WRITE);
    if (r == 1) return 1;
    if (r != 0) return 0;
    int k = find_mod(tg->mod), ok = k < 0 || remove_mod(k);
    CloseHandle(g_f);
    return ok;
}


#ifndef UNINSTALL
/* the DesorusMods manager form: its core or a mod folder with its DLL */
static int manager_form_present(void)
{
    wchar_t p[MAX_PATH + 160], pat[MAX_PATH + 160];
    swprintf(p, MAX_PATH + 160, L"%lsplugins\\DesorusMods\\DesorusMods.asi", g_dir);
    if (exists(p)) return 1;
    swprintf(pat, MAX_PATH + 160, L"%lsplugins\\DesorusMods\\*", g_dir);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    int found = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || lstrlenW(fd.cFileName) > 64) continue;
            swprintf(p, MAX_PATH + 160, L"%lsplugins\\DesorusMods\\%ls\\%ls.dll", g_dir, fd.cFileName, fd.cFileName);
            if (exists(p)) found = 1;
        } while (!found && FindNextFileW(h, &fd));
        FindClose(h);
    }
    return found;
}
#endif

#ifdef UNINSTALL
/* after uninstalling: delete the installer and this uninstaller (with a hidden cmd once it exits) */
#ifndef INSTALLER_EXE
#define INSTALLER_EXE L"Install_BetterExploration.exe"
#endif
static void cleanup(void)
{
    static const wchar_t *const logs[] = { L"BetterExploration.log", L"BetterExploration_2.log" };
    wchar_t p[MAX_PATH + 128];
    for (int i = 0; i < 2; i++) {
        swprintf(p, MAX_PATH + 128, L"%ls%ls", g_dir, logs[i]);
        SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p);
    }
    swprintf(p, MAX_PATH + 128, L"%ls%ls", g_dir, INSTALLER_EXE);
    SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p);
    wchar_t me[MAX_PATH], cmd[2 * MAX_PATH + 128];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(cmd, 2 * MAX_PATH + 128, L"cmd.exe /c ping 127.0.0.1 -n 3 > nul & del /f /q \"%ls\"", me);
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, g_dir, NULL);      /* Explorer shows the files gone */
}
#endif
/* ====================================================================== */
int wmain(void)
{
    GetModuleFileNameW(NULL, g_dir, MAX_PATH);
    wchar_t *s = wcsrchr(g_dir, L'\\'); if (s) s[1] = 0;
    wchar_t t[MAX_PATH + 300];
    swprintf(t, MAX_PATH + 300, L"%lsACValhalla.exe", g_dir);
    if (!exists(t)) { message(L"ACValhalla.exe not found.\n\nCopy this program into the game folder and run it from there.", MB_ICONERROR); return 1; }
    swprintf(g_dllPath, MAX_PATH, L"%lsversion.dll", g_dir);
    swprintf(g_prevDllPath, MAX_PATH, L"%lsversion_previous.dll", g_dir);

#ifdef UNINSTALL
    int ok = 1;
    for (int i = 0; i < NT; i++) ok &= uninstall_target(&T[i]);
    if (!ok) { message(L"Some game files could not be restored.\n\nClose the game and run the uninstaller again.", MB_ICONERROR); return 1; }
    if (exists(g_dllPath) && file_has(g_dllPath, DLL_MARKER)) {
        SetFileAttributesW(g_dllPath, FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(g_dllPath)) { message(L"The game files were restored, but version.dll could not be deleted.\n\nClose the game and run the uninstaller again.", MB_ICONWARNING); return 1; }
        if (exists(g_prevDllPath)) MoveFileW(g_prevDllPath, g_dllPath);
    }
    message(L"Uninstalled.", MB_ICONINFORMATION);
    cleanup();
    return 0;
#else
    const unsigned char *d[NT] = { g_d0, g_d1, g_d2, g_d3, g_d4, g_d5, g_d6, g_d7 };
    uint32_t n[NT] = { (uint32_t)(g_d0e - g_d0), (uint32_t)(g_d1e - g_d1), (uint32_t)(g_d2e - g_d2), (uint32_t)(g_d3e - g_d3),
                       (uint32_t)(g_d4e - g_d4), (uint32_t)(g_d5e - g_d5), (uint32_t)(g_d6e - g_d6), (uint32_t)(g_d7e - g_d7) };
    /* 1) check everything first */
    if (manager_form_present()) {
        message(L"My mods are installed in this game folder with the DesorusMods manager.\n\n"
                L"To use Better Exploration with them, use the manager form of Better Exploration (DesorusMods_Manager.exe). Nothing was changed.", MB_ICONWARNING);
        return 1;
    }
    int dllOurs = exists(g_dllPath) && file_has(g_dllPath, DLL_MARKER);
    if (exists(g_dllPath) && !dllOurs)
        for (int i = 0; i < NSEP; i++)
            if (SEP[i].marker && file_has(g_dllPath, SEP[i].marker)) { g_sepName = SEP[i].name; goto separate; }
    int st[NT];
    for (int i = 0; i < NT; i++) {
        st[i] = check_target(&T[i], d[i], n[i]);
        if (st[i] >= 0) continue;
        switch (st[i]) {
        case E_SEPARATE: goto separate;
        case E_MISSING:
            swprintf(t, MAX_PATH + 300, L"%ls not found in the game folder.\n\nNothing was changed.", T[i].file); break;
        case E_OPEN:
            swprintf(t, MAX_PATH + 300, L"Cannot open %ls.\n\nClose the game and try again. Nothing was changed.", T[i].file); break;
        case E_FORMAT:
            swprintf(t, MAX_PATH + 300, L"%ls has an unexpected format.\n\nNothing was changed.", T[i].file); break;
        case E_OTHER:
            swprintf(t, MAX_PATH + 300, L"Another version of Better Exploration is installed.\n\nUninstall it first with its own uninstaller. Nothing was changed."); break;
        default:
            swprintf(t, MAX_PATH + 300, L"%ls is not the original file (another mod or a different game version).\n\nNothing was changed.", T[i].file); break;
        }
        message(t, MB_ICONWARNING);
        return 1;
    }
    int dllDone = dllOurs && dll_is_current();
    if (dllOurs && !dllDone) {
        message(L"Another version of Better Exploration is installed.\n\nUninstall it first with its own uninstaller. Nothing was changed.", MB_ICONWARNING);
        return 1;
    }
    if (exists(g_dllPath) && !dllOurs && exists(g_prevDllPath)) {
        message(L"There is a version.dll from another program and version_previous.dll already exists.\n\nNothing was changed.", MB_ICONWARNING);
        return 1;
    }
    /* 2) version.dll first: if the game is running this fails and nothing is changed */
    int moved = 0;
    if (!dllDone) {
        if (exists(g_dllPath) && !dllOurs) {
            if (!MoveFileW(g_dllPath, g_prevDllPath)) { message(L"The existing version.dll could not be kept aside.\n\nClose the game and try again.", MB_ICONERROR); return 1; }
            moved = 1;
        }
        SetFileAttributesW(g_dllPath, FILE_ATTRIBUTE_NORMAL);
        if (!write_file(g_dllPath, g_dll, (DWORD)(g_dllEnd - g_dll))) {
            DeleteFileW(g_dllPath);
            if (moved) MoveFileW(g_prevDllPath, g_dllPath);
            message(L"version.dll could not be written.\n\nClose the game and try again.", MB_ICONERROR);
            return 1;
        }
    }
    /* 3) the forges; on any error, undo everything */
    for (int i = 0; i < NT; i++) {
        if (st[i] != ST_TODO) continue;
        if (!install_target(&T[i], d[i], n[i])) {
            for (int j = 0; j < i; j++) if (st[j] == ST_TODO) uninstall_target(&T[j]);
            if (!dllDone) { DeleteFileW(g_dllPath); if (moved) MoveFileW(g_prevDllPath, g_dllPath); }
            swprintf(t, MAX_PATH + 300, L"Error while writing %ls.\n\nClose the game and try again. Nothing was installed.", T[i].file);
            message(t, MB_ICONERROR);
            return 1;
        }
    }
    message(L"Installed.", MB_ICONINFORMATION);
    return 0;
separate:
    if (!wcscmp(g_sepName, L"Better Movement"))
        swprintf(t, MAX_PATH + 300, L"%ls (another of my mods) is installed in its standalone form.\n\n"
                 L"To use several of my mods together, uninstall it with its own uninstaller and use the manager form "
                 L"of each mod. Nothing was changed.", g_sepName);
    else swprintf(t, MAX_PATH + 300, L"%ls is installed. Better Exploration already includes it.\n\nUninstall %ls first with its own uninstaller. Nothing was changed.", g_sepName, g_sepName);
    message(t, MB_ICONWARNING);
    return 1;
#endif
}
