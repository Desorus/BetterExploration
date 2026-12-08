/*
 * DesorusMods manager: activates and deactivates my mods for Assassin's Creed Valhalla.
 * Run from the game folder (DesorusMods_Manager.exe). Every package of my mods brings this same
 * manager with its own mod inside; a newer manager simply replaces the older one (same name).
 * The mod of the package is given to the compiler: -DPKG_NAME="<Mod>" (see build.sh).
 *
 * Files it handles (nothing else in the game folder is touched):
 *   winmm.dll                                      Ultimate ASI Loader by ThirteenAG (MIT license)
 *   plugins\DesorusMods\DesorusMods.asi            the core: it loads the active mods
 *   plugins\DesorusMods\UltimateASILoader_LICENSE.txt
 *   plugins\DesorusMods\<Mod>\                     an active mod: <Mod>.dll, <Mod>.forgedata,
 *                                                  <Mod>.manifest, README.txt, and its logs and options
 *   plugins\DesorusMods\Library\<Mod>\             the library: a copy of every mod this manager has
 *                                                  seen (the same files without logs), so a mod can
 *                                                  be activated again at any time
 * The game files are never changed: the core applies the game data changes in memory.
 *
 * A mod may have parts, declared in its manifest, one line each, in the order of the window:
 *   part=<bit>|<name>|<description>
 * The chosen parts (their bits) are written in the header of <Mod>.forgedata, in the active copy and
 * in the library one, so they are kept when the mod is updated or activated again.
 *
 * When it opens:
 *   - it refuses to work if the standalone form of one of my mods is installed (version.dll or
 *     game data appended to the forges by its installer);
 *   - the mod of this package goes into the library (or replaces an older version there);
 *   - an active mod that is not in the library is copied into the library;
 *   - if the core in the game folder is older than the one of this manager, it is replaced.
 * The window lists the mods of the library: a ticked box is an active mod. The player ticks and
 * unticks them and presses "Apply changes"; the line next to the button lists the changes.
 * Under a mod with parts there is a box per part and "All parts". Unticking every part unticks
 * the mod.
 * When no mod is active, the core, the license and the loader (only if it is mine) are removed:
 * the game runs as the original one, and the library and the manager stay.
 * "Uninstall everything" deletes all of it, the library and the manager too: the game folder goes
 * back to its original state.
 */
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#define TITLE      L"DesorusMods Manager"
#ifndef PKG_NAME
#error "build with -DPKG_NAME=\"<Mod>\" (the mod of the package)"
#endif
#define PKG        L"" PKG_NAME                        /* the mod of this package */
#define ROOT       L"plugins\\DesorusMods"
#define LIB        ROOT L"\\Library"
#define CORE_REL   ROOT L"\\DesorusMods.asi"
#define LICENSE_REL ROOT L"\\UltimateASILoader_LICENSE.txt"

extern const unsigned char g_loader[], g_loaderEnd[], g_license[], g_licenseEnd[], g_core[], g_coreEnd[],
                           g_modDll[], g_modDllEnd[], g_modData[], g_modDataEnd[], g_readme[], g_readmeEnd[],
                           g_manifest[], g_manifestEnd[];
__asm__(".section .rdata,\"dr\"\n"
        ".globl g_loader\ng_loader: .incbin \"winmm.dll\"\n.globl g_loaderEnd\ng_loaderEnd:\n"
        ".globl g_license\ng_license: .incbin \"UltimateASILoader_LICENSE.txt\"\n.globl g_licenseEnd\ng_licenseEnd:\n"
        ".globl g_core\ng_core: .incbin \"DesorusMods.asi\"\n.globl g_coreEnd\ng_coreEnd:\n"
        ".globl g_modDll\ng_modDll: .incbin \"" PKG_NAME ".dll\"\n.globl g_modDllEnd\ng_modDllEnd:\n"
        ".globl g_modData\ng_modData: .incbin \"" PKG_NAME ".forgedata\"\n.globl g_modDataEnd\ng_modDataEnd:\n"
        ".globl g_readme\ng_readme: .incbin \"README.txt\"\n.globl g_readmeEnd\ng_readmeEnd:\n"
        ".globl g_manifest\ng_manifest: .incbin \"" PKG_NAME ".manifest\"\n.globl g_manifestEnd\ng_manifestEnd:\n.text\n");

/* my mods: the marker in their standalone version.dll, the
 * ids of the game data their standalone installer appends to DataPC_patch_01.forge */
typedef struct { const wchar_t *name, *title; const char *marker; uint32_t first, last; } Known;
static const Known KNOWN[] = {
    { L"BetterExploration", L"Better Exploration", "BetterExploration version.dll", 45, 49 },
    { L"BetterMovement",    L"Better Movement",    "BetterMovement version.dll",    50, 50 },
    { NULL, L"Better Compass",                     "BetterCompass version.dll",                  39, 39 },
    { NULL, L"Better Territory Panel",             "BetterTerritoryPanel version.dll",           40, 40 },
    { NULL, L"Better Compass And Territory Panel", "BetterCompassAndTerritoryPanel version.dll", 41, 41 },
    { NULL, L"Better Map Legend",                  NULL,                                         42, 44 },
};
#define NKNOWN ((int)(sizeof KNOWN / sizeof KNOWN[0]))
static wchar_t g_dir[MAX_PATH];
static HWND g_wnd;

static void message(const wchar_t *t, UINT icon) { MessageBoxW(g_wnd, t, TITLE, MB_OK | icon); }
static void path(wchar_t *p, const wchar_t *fmt, ...)
{
    wchar_t rel[MAX_PATH + 160];
    va_list a; va_start(a, fmt); vswprintf(rel, MAX_PATH + 160, fmt, a); va_end(a);
    swprintf(p, MAX_PATH + 320, L"%ls%ls", g_dir, rel);
}
static int exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }

/* whole file into memory (NULL if missing); *n = size; a 0 is added at the end */
static unsigned char *load(const wchar_t *p, DWORD *n)
{
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD s = GetFileSize(h, NULL), r = 0;
    unsigned char *b = s < 0x20000000 ? HeapAlloc(GetProcessHeap(), 0, s + 2) : NULL;
    if (b && !(ReadFile(h, b, s, &r, NULL) && r == s)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(h);
    if (b) { b[s] = 0; b[s + 1] = 0; *n = s; }
    return b;
}
static void unload(void *b) { if (b) HeapFree(GetProcessHeap(), 0, b); }
static int same_as(const wchar_t *p, const unsigned char *d, const unsigned char *e)
{
    DWORD n; unsigned char *b = load(p, &n); int r = b && n == (DWORD)(e - d) && !memcmp(b, d, n);
    unload(b);
    return r;
}
static int has_text(const wchar_t *p, const char *s)
{
    DWORD n; unsigned char *b = load(p, &n); int r = 0; size_t l = strlen(s);
    if (b) for (DWORD i = 0; i + l <= n && !r; i++) if (b[i] == (unsigned char)s[0] && !memcmp(b + i, s, l)) r = 1;
    unload(b);
    return r;
}
/* core version written inside the core ("DesorusMods core version NNNN"); 0 if none */
static int core_version_of(const unsigned char *b, DWORD n)
{
    static const char k[] = "DesorusMods core version ";
    for (DWORD i = 0; i + sizeof k + 3 <= n; i++)
        if (b[i] == 'D' && !memcmp(b + i, k, sizeof k - 1)) return atoi((const char *)b + i + sizeof k - 1);
    return 0;
}
static int write_file(const wchar_t *p, const unsigned char *d, const unsigned char *e)
{
    SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = (DWORD)(e - d), w = 0; int ok = WriteFile(h, d, n, &w, NULL) && w == n;
    CloseHandle(h);
    if (!ok) DeleteFileW(p);
    return ok;
}
static int copy_file(const wchar_t *from, const wchar_t *to)
{
    DWORD n; unsigned char *b = load(from, &n);
    if (!b) return 0;
    int ok = same_as(to, b, b + n) || write_file(to, b, b + n);
    unload(b);
    return ok;
}
static int del(const wchar_t *p) { SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); return DeleteFileW(p) || !exists(p); }
/* deletes a folder with its files and subfolders; 0 if something is left */
static int remove_tree(const wchar_t *dir)
{
    wchar_t pat[MAX_PATH + 340], f[MAX_PATH + 340];
    swprintf(pat, MAX_PATH + 340, L"%ls\\*", dir);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd); int ok = 1;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            swprintf(f, MAX_PATH + 340, L"%ls\\%ls", dir, fd.cFileName);
            ok &= (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? remove_tree(f) : del(f);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
    return ok && !exists(dir);
}

/* ---------- versions and manifests ---------- */
/* "1.2.3" -> comparable number (each part up to 999) */
static uint64_t version_number(const wchar_t *v)
{
    uint64_t r = 0; int parts = 0;
    while (*v && parts < 4) {
        unsigned k = 0;
        while (*v >= L'0' && *v <= L'9') k = k * 10 + (*v++ - L'0');
        r = r * 1000 + (k > 999 ? 999 : k); parts++;
        if (*v != L'.') break;
        v++;
    }
    while (parts++ < 4) r *= 1000;
    return r;
}
/* value of "key=" in a manifest (UTF-8 lines) */
static int manifest_get(const char *m, const char *key, wchar_t *out, int n)
{
    size_t l = strlen(key);
    out[0] = 0;
    for (const char *s = m; s && *s; s = strchr(s, '\n') ? strchr(s, '\n') + 1 : NULL) {
        if (strncmp(s, key, l) || s[l] != '=') continue;
        const char *v = s + l + 1, *e = v;
        while (*e && *e != '\r' && *e != '\n') e++;
        int k = MultiByteToWideChar(CP_UTF8, 0, v, (int)(e - v), out, n - 1);
        out[k > 0 ? k : 0] = 0;
        return 1;
    }
    return 0;
}
/* ---------- mods ---------- */
#define MAX_MODS 32
#define MAX_PARTS 8
typedef struct { unsigned bit; wchar_t name[48], desc[400]; HWND box; } PartInfo;
typedef struct {
    wchar_t name[64], title[80], version[24], activeVersion[24], desc[700];
    int active;
    HWND box, allParts;
    int nParts;
    PartInfo part[MAX_PARTS];
    unsigned chosen;                /* parts in the active copy, or the ones last used (library) */
} ModInfo;
static ModInfo g_mods[MAX_MODS];
static int g_nMods;

static const Known *known(const wchar_t *name)
{
    for (int i = 0; i < NKNOWN; i++) if (KNOWN[i].name && !_wcsicmp(KNOWN[i].name, name)) return &KNOWN[i];
    return NULL;
}
/* title, version and description of the mod in folder 'dir' (plugins\DesorusMods\<Mod> or the library) */
static void describe_folder(const wchar_t *rel, const wchar_t *name, wchar_t *title, wchar_t *ver, wchar_t *desc)
{
    wchar_t p[MAX_PATH + 320]; DWORD n;
    path(p, L"%ls\\%ls\\%ls.manifest", rel, name, name);
    char *m = (char *)load(p, &n);
    const Known *k = known(name);
    lstrcpynW(title, k ? k->title : name, 80);
    ver[0] = 0;
    if (desc) desc[0] = 0;
    if (m) {
        wchar_t t[80];
        if (manifest_get(m, "title", t, 80) && t[0]) lstrcpynW(title, t, 80);
        manifest_get(m, "version", ver, 24);
        if (desc) manifest_get(m, "description", desc, 700);
        unload(m);
    }
    if (desc && !desc[0]) lstrcpynW(desc, L"Another of my mods.", 700);
}
/* the parts declared in a manifest (part=<bit>|<name>|<description>) */
static int read_parts(const char *man, PartInfo *out)
{
    int n = 0;
    for (const char *s = man; s && *s && n < MAX_PARTS; s = strchr(s, '\n') ? strchr(s, '\n') + 1 : NULL) {
        if (strncmp(s, "part=", 5)) continue;
        const char *e = s;
        while (*e && *e != '\r' && *e != '\n') e++;
        wchar_t line[480];
        int k = MultiByteToWideChar(CP_UTF8, 0, s + 5, (int)(e - s - 5), line, 479);
        line[k > 0 ? k : 0] = 0;
        wchar_t *name = wcschr(line, L'|'), *text = name ? wcschr(name + 1, L'|') : NULL;
        if (!text) continue;
        *name++ = 0; *text++ = 0;
        PartInfo *p = &out[n];
        memset(p, 0, sizeof *p);
        p->bit = (unsigned)wcstoul(line, NULL, 10);
        lstrcpynW(p->name, name, 48);
        lstrcpynW(p->desc, text, 400);
        if (p->bit) n++;
    }
    return n;
}
static unsigned all_parts(const ModInfo *m)
{
    unsigned a = 0;
    for (int k = 0; k < m->nParts; k++) a |= m->part[k].bit;
    return a;
}
/* the parts written in <Mod>.forgedata of a folder; 0 if there is no valid file */
static unsigned parts_of(const wchar_t *rel, const wchar_t *name)
{
    wchar_t p[MAX_PATH + 320]; DWORD n; unsigned r = 0;
    path(p, L"%ls\\%ls\\%ls.forgedata", rel, name, name);
    unsigned char *b = load(p, &n);
    if (b && n >= 16 && !memcmp(b, "DMFD", 4)) memcpy(&r, b + 12, 4);
    unload(b);
    return r;
}
/* writes the chosen parts into <Mod>.forgedata of a folder */
static int set_parts(const wchar_t *rel, const wchar_t *name, unsigned parts)
{
    wchar_t p[MAX_PATH + 320]; DWORD n;
    path(p, L"%ls\\%ls\\%ls.forgedata", rel, name, name);
    unsigned char *b = load(p, &n);
    int ok = b && n >= 16 && !memcmp(b, "DMFD", 4);
    if (ok && memcmp(b + 12, &parts, 4)) { memcpy(b + 12, &parts, 4); ok = write_file(p, b, b + n); }
    unload(b);
    return ok;
}
static int is_mod_folder(const wchar_t *rel, const wchar_t *name)
{
    wchar_t p[MAX_PATH + 320];
    path(p, L"%ls\\%ls\\%ls.dll", rel, name, name);
    return exists(p);
}
static void find_mods(void)
{
    g_nMods = 0;
    wchar_t pat[MAX_PATH + 320]; path(pat, L"%ls\\*", LIB);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || lstrlenW(fd.cFileName) >= 64 || g_nMods >= MAX_MODS) continue;
        if (!is_mod_folder(LIB, fd.cFileName)) continue;
        ModInfo *m = &g_mods[g_nMods++];
        memset(m, 0, sizeof *m);
        lstrcpyW(m->name, fd.cFileName);
        describe_folder(LIB, m->name, m->title, m->version, m->desc);
        m->active = is_mod_folder(ROOT, m->name);
        if (m->active) { wchar_t t[80]; describe_folder(ROOT, m->name, t, m->activeVersion, NULL); }
        wchar_t p[MAX_PATH + 320]; DWORD n;
        path(p, L"%ls\\%ls\\%ls.manifest", LIB, m->name, m->name);
        char *man = (char *)load(p, &n);
        m->nParts = read_parts(man, m->part);
        unload(man);
        m->chosen = parts_of(m->active ? ROOT : LIB, m->name) & all_parts(m);
        if (!m->chosen) m->chosen = all_parts(m);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
/* the active copy is not the library one */
static int needs_update(const ModInfo *m)
{
    wchar_t a[MAX_PATH + 320], b[MAX_PATH + 320]; DWORD n;
    path(a, L"%ls\\%ls\\%ls.dll", ROOT, m->name, m->name);
    path(b, L"%ls\\%ls\\%ls.dll", LIB, m->name, m->name);
    unsigned char *d = load(b, &n);
    int r = d && !same_as(a, d, d + n);
    unload(d);
    return r;
}

/* ---------- when it opens ---------- */
/* the standalone form of one of my mods: its version.dll, or its game data appended to the forge */
static const wchar_t *standalone_present(void)
{
    wchar_t p[MAX_PATH + 320];
    path(p, L"version.dll");
    if (exists(p))
        for (int i = 0; i < NKNOWN; i++) if (KNOWN[i].marker && has_text(p, KNOWN[i].marker)) return KNOWN[i].title;
    path(p, L"DataPC_patch_01.forge");
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    const wchar_t *found = NULL;
    if (h != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz; GetFileSizeEx(h, &sz);
        for (int64_t end = sz.QuadPart, k = 0; end >= 64 && k < 64 && !found; k++) {
            unsigned char t[64]; DWORD r = 0; LARGE_INTEGER q; q.QuadPart = end - 64;
            if (!SetFilePointerEx(h, q, NULL, FILE_BEGIN) || !ReadFile(h, t, 64, &r, NULL) || r != 64 || memcmp(t, "VHMODTR1", 8)) break;
            uint32_t id; int64_t pos; memcpy(&id, t + 8, 4); memcpy(&pos, t + 16, 8);
            for (int i = 0; i < NKNOWN; i++) if (id >= KNOWN[i].first && id <= KNOWN[i].last) found = KNOWN[i].title;
            if (pos <= 0 || pos >= end) break;
            end = pos;
        }
        CloseHandle(h);
    }
    return found;
}
/* the mod of this package into the library; older active mods into the library; newer core.
 * Returns 1 if the mod of this package was not in the library before (then it starts ticked). */
static int prepare(void)
{
    wchar_t p[MAX_PATH + 320], q[MAX_PATH + 320];
    int fresh = !is_mod_folder(LIB, PKG);
    /* the package */
    wchar_t libVer[24] = L"", t[80], pkgVer[24] = L"";
    manifest_get((const char *)g_manifest, "version", pkgVer, 24);
    if (is_mod_folder(LIB, PKG)) describe_folder(LIB, PKG, t, libVer, NULL);
    if (!is_mod_folder(LIB, PKG) || version_number(libVer) < version_number(pkgVer)) {
        /* the parts the player chose stay: the active ones, or the ones of the older copy */
        unsigned keep = parts_of(is_mod_folder(ROOT, PKG) ? ROOT : LIB, PKG);
        path(p, L"plugins"); CreateDirectoryW(p, NULL);
        path(p, L"%ls", ROOT); CreateDirectoryW(p, NULL);
        path(p, L"%ls", LIB); CreateDirectoryW(p, NULL);
        path(p, L"%ls\\%ls", LIB, PKG); CreateDirectoryW(p, NULL);
        path(p, L"%ls\\%ls\\%ls.dll", LIB, PKG, PKG); write_file(p, g_modDll, g_modDllEnd);
        path(p, L"%ls\\%ls\\%ls.forgedata", LIB, PKG, PKG); write_file(p, g_modData, g_modDataEnd);
        path(p, L"%ls\\%ls\\README.txt", LIB, PKG); write_file(p, g_readme, g_readmeEnd);
        path(p, L"%ls\\%ls\\%ls.manifest", LIB, PKG, PKG); write_file(p, g_manifest, g_manifestEnd);
        PartInfo parts[MAX_PARTS];
        if (keep && read_parts((const char *)g_manifest, parts)) set_parts(LIB, PKG, keep);
    }
    /* active mods without a library copy */
    wchar_t pat[MAX_PATH + 320]; path(pat, L"%ls\\*", ROOT);
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || lstrlenW(fd.cFileName) >= 64) continue;
            if (!_wcsicmp(fd.cFileName, L"Library") || !is_mod_folder(ROOT, fd.cFileName)) continue;
            if (is_mod_folder(LIB, fd.cFileName)) continue;
            path(p, L"%ls", LIB); CreateDirectoryW(p, NULL);
            path(p, L"%ls\\%ls", LIB, fd.cFileName); CreateDirectoryW(p, NULL);
            static const wchar_t *const ext[4] = { L"%ls.dll", L"%ls.forgedata", L"%ls.manifest", L"README.txt" };
            for (int k = 0; k < 4; k++) {
                wchar_t f[80]; swprintf(f, 80, ext[k], fd.cFileName);
                path(p, L"%ls\\%ls\\%ls", ROOT, fd.cFileName, f);
                path(q, L"%ls\\%ls\\%ls", LIB, fd.cFileName, f);
                if (exists(p)) copy_file(p, q);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    /* a newer core for the active mods */
    path(p, L"%ls", CORE_REL);
    DWORD n; unsigned char *b = load(p, &n);
    if (b && core_version_of(b, n) < core_version_of(g_core, (DWORD)(g_coreEnd - g_core))) write_file(p, g_core, g_coreEnd);
    unload(b);
    return fresh;
}

/* ---------- applying the changes ---------- */
static int ticked(HWND h) { return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED; }
static void tick(HWND h, int on) { SendMessageW(h, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
static void add_line(wchar_t *t, size_t n, const wchar_t *what, const wchar_t *list)
{
    if (!list[0]) return;
    wchar_t line[600]; swprintf(line, 600, L"%ls: %ls.\n", what, list);
    wcsncat(t, line, n - wcslen(t) - 1);
}
static unsigned ticked_parts(const ModInfo *m)
{
    unsigned a = 0;
    for (int k = 0; k < m->nParts; k++) if (ticked(m->part[k].box)) a |= m->part[k].bit;
    return a;
}
static void add_name(wchar_t *list, const wchar_t *name)
{
    if (list[0]) wcsncat(list, L", ", 500 - wcslen(list) - 1);
    wcsncat(list, name, 500 - wcslen(list) - 1);
}
/* writes the list of changes; returns the number of changes */
static int pending(wchar_t *t, size_t n)
{
    wchar_t on[500] = L"", off[500] = L"", upd[500] = L"", partOn[500] = L"", partOff[500] = L"";
    int count = 0;
    for (int i = 0; i < g_nMods; i++) {
        ModInfo *m = &g_mods[i];
        int want = ticked(m->box);
        if (want && !m->active) { add_name(on, m->title); count++; }
        else if (!want && m->active) { add_name(off, m->title); count++; }
        else if (want && needs_update(m)) {
            wchar_t s[120]; swprintf(s, 120, L"%ls to v%ls", m->title, m->version);
            add_name(upd, s); count++;
        }
        if (!want || !m->active) continue;
        unsigned now = ticked_parts(m);
        for (int k = 0; k < m->nParts; k++) {
            unsigned b = m->part[k].bit;
            if ((now & b) && !(m->chosen & b)) { add_name(partOn, m->part[k].name); count++; }
            else if (!(now & b) && (m->chosen & b)) { add_name(partOff, m->part[k].name); count++; }
        }
    }
    t[0] = 0;
    add_line(t, n, L"Will activate", on);
    add_line(t, n, L"Will deactivate", off);
    add_line(t, n, L"Will update", upd);
    add_line(t, n, L"Will add", partOn);
    add_line(t, n, L"Will remove", partOff);
    if (!count) wcsncat(t, L"No changes.", n - wcslen(t) - 1);
    return count;
}
/* winmm.dll (only if there is none), the license and the core (only if newer) */
static int write_base(void)
{
    wchar_t p[MAX_PATH + 320]; int ok = 1;
    path(p, L"plugins"); CreateDirectoryW(p, NULL);
    path(p, L"%ls", ROOT); CreateDirectoryW(p, NULL);
    path(p, L"winmm.dll");
    if (!exists(p)) ok &= write_file(p, g_loader, g_loaderEnd);
    path(p, L"%ls", LICENSE_REL);
    if (!same_as(p, g_license, g_licenseEnd)) ok &= write_file(p, g_license, g_licenseEnd);
    path(p, L"%ls", CORE_REL);
    DWORD n; unsigned char *b = load(p, &n);
    int have = b ? core_version_of(b, n) : 0;
    unload(b);
    if (have < core_version_of(g_core, (DWORD)(g_coreEnd - g_core))) ok &= write_file(p, g_core, g_coreEnd);
    return ok;
}
/* the core, the license and the loader (only if it is mine) */
static int remove_base(void)
{
    wchar_t p[MAX_PATH + 320]; int ok = 1;
    path(p, L"%ls", CORE_REL); ok &= del(p);
    path(p, L"%ls", LICENSE_REL); ok &= del(p);
    path(p, L"winmm.dll");
    if (exists(p) && same_as(p, g_loader, g_loaderEnd)) ok &= del(p);
    return ok;
}
/* the library copy of a mod becomes the active one (its logs and options stay) */
static int activate(const ModInfo *m)
{
    wchar_t p[MAX_PATH + 320], q[MAX_PATH + 320];
    path(p, L"%ls\\%ls", ROOT, m->name); CreateDirectoryW(p, NULL);
    static const wchar_t *const ext[4] = { L"%ls.dll", L"%ls.forgedata", L"%ls.manifest", L"README.txt" };
    int ok = 1;
    for (int k = 0; k < 4; k++) {
        wchar_t f[80]; swprintf(f, 80, ext[k], m->name);
        path(p, L"%ls\\%ls\\%ls", LIB, m->name, f);
        path(q, L"%ls\\%ls\\%ls", ROOT, m->name, f);
        if (exists(p)) ok &= copy_file(p, q);
        else if (exists(q)) ok &= del(q);
    }
    if (m->nParts) {                                /* the chosen parts, in both copies */
        unsigned parts = ticked_parts(m);
        ok &= set_parts(LIB, m->name, parts);
        ok &= set_parts(ROOT, m->name, parts);
    }
    return ok;
}
static void notify_explorer(void)
{
    wchar_t p[MAX_PATH + 320];
    path(p, L"%ls", ROOT); SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, p, NULL);
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, g_dir, NULL);
}
static int apply(void)
{
    wchar_t t[1600], p[MAX_PATH + 320];
    if (!pending(t, 1600)) return 0;
    int left = 0, ok = 1;
    for (int i = 0; i < g_nMods; i++) if (ticked(g_mods[i].box)) left = 1;
    path(p, L"winmm.dll");
    if (left && exists(p) && !same_as(p, g_loader, g_loaderEnd)) {
        message(L"There is a winmm.dll from another program in the game folder.\n\nNothing was changed.", MB_ICONWARNING);
        return 0;
    }
    if (left) ok &= write_base();
    for (int i = 0; i < g_nMods; i++) {
        ModInfo *m = &g_mods[i];
        int want = ticked(m->box);
        if (!want && m->active) { path(p, L"%ls\\%ls", ROOT, m->name); ok &= remove_tree(p); }
        else if (want && (!m->active || needs_update(m) || (m->nParts && ticked_parts(m) != m->chosen))) ok &= activate(m);
    }
    if (!left) ok &= remove_base();
    notify_explorer();
    if (!ok) { message(L"Some files could not be written or deleted.\n\nClose the game and try again.", MB_ICONERROR); return 1; }
    message(L"Done.", MB_ICONINFORMATION);
    return 1;
}
static void self_delete(void)
{
    wchar_t me[MAX_PATH], cmd[2 * MAX_PATH + 128];
    GetModuleFileNameW(NULL, me, MAX_PATH);
    swprintf(cmd, 2 * MAX_PATH + 128, L"cmd.exe /c ping 127.0.0.1 -n 3 > nul & del /f /q \"%ls\"", me);
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
static const wchar_t g_everythingText[] =
    L"Returns the game folder to its original state, as it was before my mods: deletes all my mods (active or not), "
    L"the mod library, the DesorusMods core, the loader (winmm.dll, only if it is mine), their logs and settings, "
    L"and this manager. The manager never changes the game files, so nothing else is needed.";
/* 1 = done (the window closes) */
static int uninstall_everything(void)
{
    if (MessageBoxW(g_wnd, L"This uninstalls all my mods and the mod library, the DesorusMods core, the loader (only if it is mine) and this manager.\n\n"
                           L"The game folder goes back to its original state. Continue?", TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
    wchar_t p[MAX_PATH + 320];
    int ok = 1;
    path(p, L"%ls", ROOT);
    ok &= remove_tree(p);                           /* active mods, library, core, license */
    path(p, L"plugins"); RemoveDirectoryW(p);       /* only if it is empty */
    path(p, L"winmm.dll");
    if (exists(p) && same_as(p, g_loader, g_loaderEnd)) ok &= del(p);
    notify_explorer();
    if (!ok) { message(L"Some files could not be deleted.\n\nClose the game and try again.", MB_ICONERROR); return 0; }
    message(L"Uninstalled.", MB_ICONINFORMATION);
    self_delete();
    return 1;
}

/* ---------- window ---------- */
enum { ID_APPLY = 100, ID_ALL, ID_EVERYTHING, ID_MOD = 200, ID_ALLPARTS = 300, ID_PART = 400 };
static HFONT g_font;
static HWND g_all, g_desc, g_pending, g_button, g_everything, g_shown;

/* the parts follow the box of their mod, and "All parts" follows the parts */
static void refresh(void)
{
    for (int i = 0; i < g_nMods; i++) {
        ModInfo *m = &g_mods[i];
        if (!m->nParts) continue;
        int mod = ticked(m->box);
        unsigned now = ticked_parts(m);
        for (int k = 0; k < m->nParts; k++) EnableWindow(m->part[k].box, mod);
        EnableWindow(m->allParts, mod);
        SendMessageW(m->allParts, BM_SETCHECK, now == all_parts(m) ? BST_CHECKED : now ? BST_INDETERMINATE : BST_UNCHECKED, 0);
    }
    int on = 1, off = 1;
    for (int i = 0; i < g_nMods; i++) { if (ticked(g_mods[i].box)) off = 0; else on = 0; }
    SendMessageW(g_all, BM_SETCHECK, !g_nMods ? BST_UNCHECKED : on ? BST_CHECKED : off ? BST_UNCHECKED : BST_INDETERMINATE, 0);
    wchar_t t[1600];
    int n = pending(t, 1600);
    SetWindowTextW(g_pending, t);
    SetWindowTextW(g_button, n ? L"Apply changes" : L"No changes");
    EnableWindow(g_button, n != 0);
}
static void describe(HWND h)
{
    if (!h || h == g_shown) return;
    const wchar_t *s = NULL;
    if (h == g_all) s = L"Ticks or unticks every mod.";
    else if (h == g_everything) s = g_everythingText;
    for (int i = 0; i < g_nMods && !s; i++) {
        if (h == g_mods[i].box) s = g_mods[i].desc;
        else if (g_mods[i].nParts && h == g_mods[i].allParts) s = L"Ticks or unticks every part of this mod.";
        for (int k = 0; k < g_mods[i].nParts && !s; k++) if (h == g_mods[i].part[k].box) s = g_mods[i].part[k].desc;
    }
    if (!s) return;
    g_shown = h;
    SetWindowTextW(g_desc, s);
}
static HWND control(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int cx, int cy, int id)
{
    HWND h = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, g_wnd, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)g_font, TRUE);
    return h;
}
#define WIDTH 480
static BOOL CALLBACK destroy_child(HWND h, LPARAM l) { (void)l; DestroyWindow(h); return TRUE; }
/* creates every control from the state of the game folder (also after a change) */
static void build(int fresh)
{
    EnumChildWindows(g_wnd, destroy_child, 0);
    g_shown = NULL;
    find_mods();
    HINSTANCE inst = GetModuleHandleW(NULL);
    HWND pic = control(L"STATIC", NULL, SS_ICON, 16, 14, 48, 48, 0);
    SendMessageW(pic, STM_SETICON, (WPARAM)LoadImageW(inst, L"ICON", IMAGE_ICON, 48, 48, 0), 0);
    control(L"STATIC", L"My mods for Assassin's Creed Valhalla.\nTick a mod to activate it and untick it to deactivate it. Press the button to apply the changes.",
            0, 78, 14, WIDTH - 94, 50, 0);
    int y = 76;
    g_all = control(L"BUTTON", L"All mods", BS_3STATE | BS_NOTIFY | WS_TABSTOP, 16, y, 200, 22, ID_ALL); y += 28;
    for (int i = 0; i < g_nMods; i++, y += 26) {
        ModInfo *m = &g_mods[i];
        wchar_t label[200];
        if (m->active && needs_update(m))
            swprintf(label, 200, L"%ls v%ls (active: %ls%ls)", m->title, m->version, m->activeVersion[0] ? L"v" : L"another version", m->activeVersion);
        else swprintf(label, 200, L"%ls%ls%ls (%ls)", m->title, m->version[0] ? L" v" : L"", m->version, m->active ? L"active" : L"not active");
        m->box = control(L"BUTTON", label, BS_AUTOCHECKBOX | BS_NOTIFY | WS_TABSTOP, 32, y, WIDTH - 48, 22, ID_MOD + i);
        tick(m->box, m->active || (fresh && !_wcsicmp(m->name, PKG)));
        if (!m->nParts) continue;
        y += 24;
        m->allParts = control(L"BUTTON", L"All parts", BS_3STATE | BS_NOTIFY | WS_TABSTOP, 52, y, 200, 22, ID_ALLPARTS + i);
        for (int k = 0; k < m->nParts; k++) {
            y += 24;
            m->part[k].box = control(L"BUTTON", m->part[k].name, BS_AUTOCHECKBOX | BS_NOTIFY | WS_TABSTOP, 52, y, WIDTH - 68, 22,
                                     ID_PART + i * MAX_PARTS + k);
            tick(m->part[k].box, (m->chosen & m->part[k].bit) != 0);
        }
    }
    y += 6;
    control(L"BUTTON", L"Description", BS_GROUPBOX, 16, y, WIDTH - 32, 128, 0);
    g_desc = control(L"STATIC", L"Move the mouse over a mod or a button to see what it does.", 0, 28, y + 22, WIDTH - 56, 98, 0);
    y += 140;
    g_pending = control(L"STATIC", L"", 0, 16, y, WIDTH - 180, 82, 0);
    g_button = control(L"BUTTON", L"", BS_DEFPUSHBUTTON | BS_NOTIFY | WS_TABSTOP, WIDTH - 156, y, 140, 30, ID_APPLY);
    y += 90;
    g_everything = control(L"BUTTON", L"Uninstall everything", BS_PUSHBUTTON | BS_NOTIFY | WS_TABSTOP, 16, y, 160, 28, ID_EVERYTHING);
    y += 42;
    RECT r = { 0, 0, WIDTH, y };
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    SetWindowPos(g_wnd, NULL, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
    refresh();
}
/* ticking a mod with no part ticked ticks all its parts */
static void tick_mod(ModInfo *m, int on)
{
    tick(m->box, on);
    if (on && m->nParts && !ticked_parts(m))
        for (int k = 0; k < m->nParts; k++) tick(m->part[k].box, 1);
}
static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_SETCURSOR:                              /* the mouse is over a control: show what it does */
        describe((HWND)wp);
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == BN_SETFOCUS) { describe((HWND)lp); return 0; }
        if (code != BN_CLICKED && code != BN_DBLCLK) break;
        if (id == ID_APPLY) { if (apply()) build(0); return 0; }
        if (id == ID_EVERYTHING) { if (uninstall_everything()) DestroyWindow(w); return 0; }
        if (id == ID_ALL) { int on = !ticked(g_all); for (int i = 0; i < g_nMods; i++) tick_mod(&g_mods[i], on); }
        else if (id >= ID_MOD && id < ID_MOD + g_nMods) tick_mod(&g_mods[id - ID_MOD], ticked((HWND)lp));
        else if (id >= ID_ALLPARTS && id < ID_ALLPARTS + g_nMods) {
            ModInfo *m = &g_mods[id - ID_ALLPARTS];
            int on = ticked_parts(m) != all_parts(m);
            for (int k = 0; k < m->nParts; k++) tick(m->part[k].box, on);
            if (!on) tick(m->box, 0);
        } else if (id >= ID_PART && id < ID_PART + g_nMods * MAX_PARTS) {
            ModInfo *m = &g_mods[(id - ID_PART) / MAX_PARTS];
            if (!ticked_parts(m)) tick(m->box, 0);
        }
        refresh();
        return 0;
    }
    case WM_CLOSE: DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)cmd;
    GetModuleFileNameW(NULL, g_dir, MAX_PATH);
    wchar_t *s = wcsrchr(g_dir, L'\\'); if (s) s[1] = 0;
    wchar_t p[MAX_PATH + 320];
    path(p, L"ACValhalla.exe");
    if (!exists(p)) { message(L"ACValhalla.exe not found.\n\nCopy this program into the game folder and run it from there.", MB_ICONERROR); return 1; }
    const wchar_t *alone = standalone_present();
    if (alone) {
        wchar_t t[600];
        swprintf(t, 600, L"The standalone form of %ls (version.dll) is installed.\n\nUninstall it first with its own uninstaller. Nothing was changed.", alone);
        message(t, MB_ICONWARNING);
        return 1;
    }
    int fresh = prepare();
    NONCLIENTMETRICSW ncm = { sizeof ncm };
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = wndproc; wc.hInstance = inst; wc.lpszClassName = L"DesorusModsManager";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hIcon = LoadImageW(inst, L"ICON", IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = LoadImageW(inst, L"ICON", IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    RegisterClassExW(&wc);
    g_wnd = CreateWindowW(wc.lpszClassName, TITLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                          CW_USEDEFAULT, CW_USEDEFAULT, WIDTH, 300, NULL, NULL, inst, NULL);
    build(fresh);
    ShowWindow(g_wnd, show);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        if (!IsDialogMessageW(g_wnd, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
