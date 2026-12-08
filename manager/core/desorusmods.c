/*
 * DesorusMods core for Assassin's Creed Valhalla (PC).
 * Loaded by the Ultimate ASI Loader (ThirteenAG) as DesorusMods.asi, from
 *   plugins\DesorusMods\DesorusMods.asi  (layout A)  or  plugins\DesorusMods.asi  (layout B).
 *
 * What it does when the game starts:
 *  1. Finds our mods: every folder plugins\DesorusMods\<Mod>\ with <Mod>.dll.
 *  2. Virtual forge: each mod may bring <Mod>.forgedata, a list of changed entries of the game
 *     forges. The forge files are never changed: when the game reads a forge, the core makes it
 *     see the changed entries. Each entry is used only if the game's original entry is exactly
 *     the expected one (CRC32); otherwise it is skipped and the log says so.
 *  3. Loads each <Mod>.dll and calls its DesorusMods_ModInit() with the core's services
 *     (signature search, the mod's log and the shared resources, see dmapi.h).
 *  4. Shared resources: the core is the only owner of what several mods may need. It keeps a
 *     list of what each mod uses (text numbers, options of the game, ids of new game objects,
 *     HUD elements used as storage, changed game data entries) and refuses anything already used by another mod. After all
 *     the mods are loaded, it hooks the game function that gets texts, once, for every mod
 *     (over an existing hook of an older mod, if there is one).
 * Each mod has its own log in its folder (<Mod>.log, or <Mod>_2.log for the second game process).
 * Folders without <Mod>.dll (for example the manager's Library) are not mods.
 *
 * Virtual forge: the changed entries are placed after the end of the real file (1 MB aligned,
 * with at least 1 MB of gap). The index record of each changed entry is replaced, in the bytes
 * the game reads, by one that points to that place. Reads there are served from memory, and the
 * file size the game asks for includes them. Hooks in ntdll: NtCreateFile, NtOpenFile,
 * NtReadFile, NtQueryInformationFile, NtClose.
 */
#include <windows.h>
#include <winternl.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "sigscan.h"
#include "dmapi.h"
#include "dmlog.h"
#include "dmshared.h"

#define CORE_VERSION 3                      /* the manager keeps the newest core */
__attribute__((used)) static const char g_coreId[] = "DesorusMods core version 0003";

typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;

/* ---------- crc32 ---------- */
static u32 g_crcT[256];
static u32 crc_add(u32 c, const u8 *p, size_t n)
{
    if (!g_crcT[1]) for (u32 i = 0; i < 256; i++) { u32 v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1; g_crcT[i] = v; }
    while (n--) c = g_crcT[(c ^ *p++) & 0xff] ^ (c >> 8);
    return c;
}

/* ====================================================================== mods */
#define MAX_MODS 32
typedef struct { wchar_t name[64]; char name8[64]; wchar_t dir[MAX_PATH + 64]; DMLog log; unsigned parts; int texts; } Mod;
static Mod g_mods[MAX_MODS];
static int g_nMods;
static wchar_t g_gameDir[MAX_PATH], g_root[MAX_PATH + 64];

static void mod_log(void *ctx, const char *fmt, ...)
{
    char b[900]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    dm_log(&((Mod *)ctx)->log, "%s", b);
}

/* ---------- shared resources (API version 2) ---------- */
static int api_add_texts(void *ctx, uint32_t first, uint32_t count, const wchar_t *const *table)
{
    Mod *m = ctx; char why[200];
    int r = dms_add_texts(m->name8, first, count, table, why, sizeof why);
    if (r) m->texts = 1;
    else dm_log(&m->log, "Core: texts %x-%x refused: %s", first, first + count - 1, why);
    return r;
}
static void *api_take_option(void *ctx, uint32_t hash, void *get, void *set)
{
    Mod *m = ctx; char why[200];
    void *r = dms_take_option(m->name8, hash, get, set, dm_find_sigs, why, sizeof why);
    if (!r) dm_log(&m->log, "Core: option refused: %s", why);
    return r;
}
static int api_claim(void *ctx, int kind, uint64_t first, uint32_t count)
{
    Mod *m = ctx; char why[200];
    int r = dms_claim(m->name8, kind, first, count, why, sizeof why);
    if (!r) dm_log(&m->log, "Core: refused: %s", why);
    return r;
}

/* ====================================================================== virtual forge */
#define MAX_FORGES 16
#define MAX_ENTRIES 32
typedef struct {
    u64 fid; u32 size; const u8 *data; int mod;
    u64 recOff; u8 rec[20]; u64 voff;
} VEntry;
typedef struct {
    wchar_t rel[96];        /* path inside the game folder */
    const wchar_t *file;    /* file name, compared with the names the game opens */
    u64 realSize, vstart, vend;
    int n; VEntry e[MAX_ENTRIES];
} VForge;
static VForge g_forges[MAX_FORGES];
static int g_nForges;

/* .forgedata: "DMFD", u32 version (2), u32 count, u32 parts (bits of the parts the player chose
 * in the manager), then per entry: wchar path[96] (inside the game folder), u64 fid,
 * u32 crc32 of the original entry, u32 optional (1 = skip if the file is missing),
 * u32 needs (parts that must be chosen), u32 excludes (parts that must not be chosen),
 * u32 size, u32 crc32 of the data, data. Entries for parts not chosen are not used. */
typedef struct { wchar_t path[96]; u64 fid; u32 origCrc, optional, needs, excludes, size, crc; } FDEntry;

static int read_at(HANDLE h, u64 pos, void *b, DWORD n)
{
    OVERLAPPED o = { 0 }; o.Offset = (DWORD)pos; o.OffsetHigh = (DWORD)(pos >> 32);
    DWORD r = 0; return ReadFile(h, b, n, &r, &o) && r == n;
}

/* finds the index record of fid; returns its file position or 0 */
static u64 find_record(HANDLE h, u64 size, u64 fid, u8 rec[20])
{
    int64_t fdh;
    if (!read_at(h, 13, &fdh, 8)) return 0;
    for (int loops = 0; fdh > 0 && (u64)fdh < size && loops < 1000; loops++) {
        int32_t cnt; int64_t ptr, ix, next;
        if (!read_at(h, fdh, &cnt, 4) || !read_at(h, fdh + 16, &next, 8) || !read_at(h, fdh + 36, &ptr, 8) || !read_at(h, ptr + 8, &ix, 8)) return 0;
        if (cnt < 0 || cnt > 1000000) return 0;
        u8 *b = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)cnt * 20 + 1);
        if (!b) return 0;
        u64 r = 0;
        if (read_at(h, ix, b, (DWORD)cnt * 20))
            for (int i = 0; i < cnt; i++) { u64 f; memcpy(&f, b + 20 * i + 8, 8); if (f == fid) { r = ix + 20ULL * i; memcpy(rec, b + 20 * i, 20); break; } }
        HeapFree(GetProcessHeap(), 0, b);
        if (r) return r;
        fdh = next;
    }
    return 0;
}

static VForge *forge_for(const wchar_t *rel)
{
    for (int i = 0; i < g_nForges; i++) if (!_wcsicmp(g_forges[i].rel, rel)) return &g_forges[i];
    if (g_nForges >= MAX_FORGES) return NULL;
    VForge *f = &g_forges[g_nForges++];
    memset(f, 0, sizeof *f);
    lstrcpynW(f->rel, rel, 96);
    const wchar_t *s = wcsrchr(f->rel, L'\\');
    f->file = s ? s + 1 : f->rel;
    return f;
}

/* reads <Mod>.forgedata and adds its entries; returns the number of entries added */
static int load_forgedata(int mi)
{
    Mod *m = &g_mods[mi];
    wchar_t p[MAX_PATH + 160];
    swprintf(p, MAX_PATH + 160, L"%ls\\%ls.forgedata", m->dir, m->name);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER sz; GetFileSizeEx(h, &sz);
    u8 *d = sz.QuadPart > 12 && sz.QuadPart < 0x10000000 ? HeapAlloc(GetProcessHeap(), 0, (SIZE_T)sz.QuadPart) : NULL;
    DWORD r = 0;
    int ok = d && ReadFile(h, d, (DWORD)sz.QuadPart, &r, NULL) && r == sz.QuadPart;
    CloseHandle(h);
    if (!ok || memcmp(d, "DMFD", 4) || *(u32 *)(d + 4) != 2) { dm_log(&m->log, "Game data: %ls.forgedata is not valid", m->name); return 0; }
    u32 cnt = *(u32 *)(d + 8);
    m->parts = *(u32 *)(d + 12);
    dm_log(&m->log, "Parts chosen: %08x", m->parts);
    u64 pos = 16; int added = 0;
    for (u32 i = 0; i < cnt; i++) {
        if (pos + sizeof(FDEntry) > (u64)sz.QuadPart) break;
        FDEntry fe; memcpy(&fe, d + pos, sizeof fe); pos += sizeof fe;
        if (pos + fe.size > (u64)sz.QuadPart) break;
        const u8 *data = d + pos; pos += fe.size;
        if ((m->parts & fe.needs) != fe.needs || (m->parts & fe.excludes)) continue;     /* part not chosen */
        fe.path[95] = 0;
        char name[200]; WideCharToMultiByte(CP_UTF8, 0, fe.path, -1, name, sizeof name, NULL, NULL);
        if (~crc_add(0xFFFFFFFFu, data, fe.size) != fe.crc) { dm_log(&m->log, "Game data: entry %llx of %s is damaged, skipped", (unsigned long long)fe.fid, name); continue; }
        wchar_t full[MAX_PATH + 128];
        swprintf(full, MAX_PATH + 128, L"%ls%ls", g_gameDir, fe.path);
        HANDLE fh = CreateFileW(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (fh == INVALID_HANDLE_VALUE) {
            dm_log(&m->log, "Game data: %s not found, entry %llx %s", name, (unsigned long long)fe.fid, fe.optional ? "skipped (expansion not installed)" : "skipped");
            continue;
        }
        LARGE_INTEGER fs; GetFileSizeEx(fh, &fs);
        VForge *f = forge_for(fe.path);
        u8 rec[20]; u64 ro = f ? find_record(fh, fs.QuadPart, fe.fid, rec) : 0;
        int good = 0;
        if (ro) {
            int64_t opos; int32_t olen; memcpy(&opos, rec, 8); memcpy(&olen, rec + 16, 4);
            if (opos > 0 && olen > 0 && (u64)(opos + olen) <= (u64)fs.QuadPart) {
                u8 *b = HeapAlloc(GetProcessHeap(), 0, olen);
                if (b && read_at(fh, opos, b, olen)) good = ~crc_add(0xFFFFFFFFu, b, olen) == fe.origCrc;
                if (b) HeapFree(GetProcessHeap(), 0, b);
            }
        }
        CloseHandle(fh);
        if (!good) { dm_log(&m->log, "Game data: entry %llx of %s is not the original one (another mod or another game version), skipped", (unsigned long long)fe.fid, name); continue; }
        int dup = -1;
        for (int k = 0; k < f->n; k++) if (f->e[k].fid == fe.fid) dup = f->e[k].mod;
        if (dup >= 0) { dm_log(&m->log, "Game data: entry %llx of %s is already changed by %s, skipped", (unsigned long long)fe.fid, name, g_mods[dup].name8); continue; }
        if (f->n >= MAX_ENTRIES) { dm_log(&m->log, "Game data: too many changed entries in %s, entry %llx skipped", name, (unsigned long long)fe.fid); continue; }
        VEntry *e = &f->e[f->n++];
        e->fid = fe.fid; e->size = fe.size; e->data = data; e->mod = mi; e->recOff = ro; memcpy(e->rec, rec, 20);
        f->realSize = fs.QuadPart;
        dm_log(&m->log, "Game data: entry %llx of %s ready", (unsigned long long)fe.fid, name);
        added++;
    }
    return added;
}

static void layout_forges(void)
{
    for (int i = 0; i < g_nForges; i++) {
        VForge *f = &g_forges[i];
        f->vstart = ((f->realSize + 0xfffff) & ~0xfffffULL) + 0x100000;
        u64 p = f->vstart;
        for (int k = 0; k < f->n; k++) {
            VEntry *e = &f->e[k];
            e->voff = p;
            memcpy(e->rec, &p, 8);                  /* offset */
            memcpy(e->rec + 16, &e->size, 4);       /* size; the fid stays */
            p = (p + e->size + 0xfff) & ~0xfffULL;
        }
        f->vend = p;
    }
}

/* ---------- ntdll hooks ---------- */
typedef NTSTATUS (NTAPI *NtCreateFile_t)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);
typedef NTSTATUS (NTAPI *NtOpenFile_t)(PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, ULONG, ULONG);
typedef NTSTATUS (NTAPI *NtReadFile_t)(HANDLE, HANDLE, PVOID, PVOID, PIO_STATUS_BLOCK, PVOID, ULONG, PLARGE_INTEGER, PULONG);
typedef NTSTATUS (NTAPI *NtQIF_t)(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, ULONG);
typedef NTSTATUS (NTAPI *NtSIF_t)(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, ULONG);
typedef NTSTATUS (NTAPI *NtClose_t)(HANDLE);
typedef NTSTATUS (NTAPI *NtSetEvent_t)(HANDLE, PLONG);
typedef NTSTATUS (NTAPI *NtWait_t)(HANDLE, BOOLEAN, PLARGE_INTEGER);
static NtCreateFile_t o_create; static NtOpenFile_t o_open; static NtReadFile_t o_read;
static NtQIF_t o_qif; static NtClose_t o_close; static NtSIF_t p_sif; static NtSetEvent_t p_setEvent; static NtWait_t p_wait;

#define STATUS_PENDING_      0x00000103
#define STATUS_END_OF_FILE_  ((NTSTATUS)0xC0000011)

#define MAX_HANDLES 256
static struct { HANDLE h; int forge; int sync; } g_h[MAX_HANDLES];
static SRWLOCK g_lock = SRWLOCK_INIT;

static void handle_add(HANDLE h, int forge, int sync)
{
    AcquireSRWLockExclusive(&g_lock);
    for (int i = 0; i < MAX_HANDLES; i++) if (!g_h[i].h) { g_h[i].h = h; g_h[i].forge = forge; g_h[i].sync = sync; break; }
    ReleaseSRWLockExclusive(&g_lock);
}
static int handle_find(HANDLE h, int *sync)
{
    int r = -1;
    AcquireSRWLockShared(&g_lock);
    for (int i = 0; i < MAX_HANDLES; i++) if (g_h[i].h == h) { r = g_h[i].forge; *sync = g_h[i].sync; break; }
    ReleaseSRWLockShared(&g_lock);
    return r;
}
static void handle_remove(HANDLE h)
{
    AcquireSRWLockExclusive(&g_lock);
    for (int i = 0; i < MAX_HANDLES; i++) if (g_h[i].h == h) g_h[i].h = 0;
    ReleaseSRWLockExclusive(&g_lock);
}

/* forge index of the file the game opens, by its file name; -1 if not one of ours */
static int forge_of(POBJECT_ATTRIBUTES oa)
{
    if (!oa || !oa->ObjectName || !oa->ObjectName->Buffer) return -1;
    const wchar_t *s = oa->ObjectName->Buffer; int n = oa->ObjectName->Length / 2;
    int k = n; while (k > 0 && s[k - 1] != L'\\' && s[k - 1] != L'/') k--;
    for (int i = 0; i < g_nForges; i++) {
        if (!g_forges[i].n) continue;
        const wchar_t *f = g_forges[i].file; int l = lstrlenW(f);
        if (n - k == l && CompareStringOrdinal(s + k, l, f, l, TRUE) == CSTR_EQUAL) return i;
    }
    return -1;
}

static NTSTATUS NTAPI H_create(PHANDLE fh, ACCESS_MASK am, POBJECT_ATTRIBUTES oa, PIO_STATUS_BLOCK io, PLARGE_INTEGER as,
                               ULONG fa, ULONG sa, ULONG cd, ULONG co, PVOID ea, ULONG el)
{
    NTSTATUS st = o_create(fh, am, oa, io, as, fa, sa, cd, co, ea, el);
    if (st >= 0 && fh) { int f = forge_of(oa); if (f >= 0) handle_add(*fh, f, (co & 0x30) != 0); }
    return st;
}
static NTSTATUS NTAPI H_open(PHANDLE fh, ACCESS_MASK am, POBJECT_ATTRIBUTES oa, PIO_STATUS_BLOCK io, ULONG sa, ULONG oo)
{
    NTSTATUS st = o_open(fh, am, oa, io, sa, oo);
    if (st >= 0 && fh) { int f = forge_of(oa); if (f >= 0) handle_add(*fh, f, (oo & 0x30) != 0); }
    return st;
}
static NTSTATUS NTAPI H_close(HANDLE h)
{
    handle_remove(h);
    return o_close(h);
}

/* copies into buf what the game should see at [off, off+len) beyond the real end */
static void fill_virtual(const VForge *f, u64 off, u8 *buf, u64 len)
{
    memset(buf, 0, (size_t)len);
    for (int k = 0; k < f->n; k++) {
        const VEntry *e = &f->e[k];
        u64 a = off > e->voff ? off : e->voff, b = off + len < e->voff + e->size ? off + len : e->voff + e->size;
        if (a < b) memcpy(buf + (a - off), e->data + (a - e->voff), (size_t)(b - a));
    }
}
/* replaces the index records of the changed entries in the bytes read from [off, off+len) */
static void patch_records(const VForge *f, u64 off, u8 *buf, u64 len)
{
    for (int k = 0; k < f->n; k++) {
        const VEntry *e = &f->e[k];
        u64 a = off > e->recOff ? off : e->recOff, b = off + len < e->recOff + 20 ? off + len : e->recOff + 20;
        if (a < b) memcpy(buf + (a - off), e->rec + (a - e->recOff), (size_t)(b - a));
    }
}
static int needs_patch(const VForge *f, u64 off, u64 len)
{
    if (off + len > f->realSize) return 1;
    for (int k = 0; k < f->n; k++) if (off < f->e[k].recOff + 20 && f->e[k].recOff < off + len) return 1;
    return 0;
}
static u64 file_pos(HANDLE h)
{
    IO_STATUS_BLOCK io; LARGE_INTEGER p = { 0 };
    return o_qif(h, &io, &p, sizeof p, 14) >= 0 ? (u64)p.QuadPart : (u64)-1;
}
static void set_pos(HANDLE h, u64 pos)
{
    IO_STATUS_BLOCK io; LARGE_INTEGER p; p.QuadPart = (LONGLONG)pos;
    if (p_sif) p_sif(h, &io, &p, sizeof p, 14);
}

static NTSTATUS NTAPI H_read(HANDLE h, HANDLE ev, PVOID apc, PVOID ctx, PIO_STATUS_BLOCK io, PVOID buf, ULONG len, PLARGE_INTEGER bo, PULONG key)
{
    int sync = 0, fi = handle_find(h, &sync);
    if (fi < 0) return o_read(h, ev, apc, ctx, io, buf, len, bo, key);
    const VForge *f = &g_forges[fi];
    u64 off;
    if (bo && !(bo->HighPart == -1 && (bo->LowPart == 0xfffffffe || bo->LowPart == 0xffffffff))) off = (u64)bo->QuadPart;
    else if (sync) { off = file_pos(h); if (off == (u64)-1) return o_read(h, ev, apc, ctx, io, buf, len, bo, key); }
    else return o_read(h, ev, apc, ctx, io, buf, len, bo, key);

    if (off >= f->realSize) {                       /* entirely after the real end: from memory */
        u64 n = off < f->vend ? f->vend - off : 0;
        if (n > len) n = len;
        if (!n) { io->Status = STATUS_END_OF_FILE_; io->Information = 0; return STATUS_END_OF_FILE_; }
        fill_virtual(f, off, buf, n);
        io->Status = 0; io->Information = (ULONG_PTR)n;
        if (sync) set_pos(h, off + n);
        if (ev && p_setEvent) p_setEvent(ev, NULL);
        return 0;
    }
    NTSTATUS st = o_read(h, ev, apc, ctx, io, buf, len, bo, key);
    if (!needs_patch(f, off, len)) return st;
    if (st == STATUS_PENDING_) {                    /* wait for the data, then signal again */
        if (p_wait) p_wait(ev ? ev : h, FALSE, NULL);
        if (ev && p_setEvent) p_setEvent(ev, NULL);
    } else if (st < 0) return st;
    if ((NTSTATUS)io->Status < 0 && io->Status != STATUS_END_OF_FILE_) return st;
    u64 got = io->Status == STATUS_END_OF_FILE_ ? 0 : io->Information;
    patch_records(f, off, buf, got);
    if (off + got >= f->realSize && off + len > f->realSize) {   /* the read reached the real end */
        u64 want = off + len < f->vend ? off + len : f->vend;
        if (want > f->realSize) {
            fill_virtual(f, f->realSize, (u8 *)buf + (f->realSize - off), want - f->realSize);
            io->Status = 0; io->Information = (ULONG_PTR)(want - off);
            if (sync) set_pos(h, want);
            if (st == STATUS_END_OF_FILE_) st = 0;
        }
    }
    return st;
}

static NTSTATUS NTAPI H_qif(HANDLE h, PIO_STATUS_BLOCK io, PVOID info, ULONG len, ULONG cls)
{
    NTSTATUS st = o_qif(h, io, info, len, cls);
    int sync, fi;
    if (st < 0 || !info || (cls != 5 && cls != 18 && cls != 34) || (fi = handle_find(h, &sync)) < 0) return st;
    int64_t end = (int64_t)g_forges[fi].vend, alloc = (end + 0xfff) & ~0xfffLL;
    u8 *p = info;
    if (cls == 5 && len >= 16) { memcpy(p, &alloc, 8); memcpy(p + 8, &end, 8); }
    else if (cls == 18 && len >= 0x38) { memcpy(p + 0x28, &alloc, 8); memcpy(p + 0x30, &end, 8); }
    else if (cls == 34 && len >= 48) { memcpy(p + 32, &alloc, 8); memcpy(p + 40, &end, 8); }
    return st;
}

/* writes 16 bytes at once (lock cmpxchg16b) */
static int cas16(volatile void *p, u64 oldlo, u64 oldhi, u64 newlo, u64 newhi)
{
    unsigned char ok;
    __asm__ volatile("lock cmpxchg16b %1\n\tsetz %0"
                     : "=q"(ok), "+m"(*(volatile unsigned __int128 *)p), "+a"(oldlo), "+d"(oldhi)
                     : "b"(newlo), "c"(newhi) : "memory", "cc");
    return ok;
}

/* replaces an ntdll system call stub (mov r10,rcx; mov eax,n; test byte [7FFE0308h],1)
 * with a jump to the detour; returns a trampoline that runs the original stub */
static void *hook_stub(const char *name, void *detour)
{
    u8 *p = (u8 *)GetProcAddress(GetModuleHandleA("ntdll.dll"), name);
    static const u8 head[3] = { 0x4C, 0x8B, 0xD1 }, test[8] = { 0xF6, 0x04, 0x25, 0x08, 0x03, 0xFE, 0x7F, 0x01 };
    if (!p || memcmp(p, head, 3) || p[3] != 0xB8 || memcmp(p + 8, test, 8) || ((ULONG_PTR)p & 15)) return NULL;
    u8 *t = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return NULL;
    memcpy(t, p, 16);                                       /* the stub up to the jne */
    t[16] = 0xFF; t[17] = 0x25; memset(t + 18, 0, 4);       /* jmp [rip]: back to stub+16 */
    u64 back = (u64)p + 16; memcpy(t + 22, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), t, 64);
    u64 now[2], neu[2];
    memcpy(now, p, 16);
    u8 nb[16]; memcpy(nb, p, 16);
    nb[0] = 0xFF; nb[1] = 0x25; memset(nb + 2, 0, 4); u64 d = (u64)detour; memcpy(nb + 6, &d, 8);
    memcpy(neu, nb, 16);
    DWORD old;
    if (!VirtualProtect(p, 16, PAGE_EXECUTE_READWRITE, &old)) return NULL;
    cas16(p, now[0], now[1], neu[0], neu[1]);
    VirtualProtect(p, 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 16);
    return memcmp(p, nb, 16) ? NULL : t;
}

static int start_virtual_forge(void)
{
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    p_sif = (NtSIF_t)GetProcAddress(nt, "NtSetInformationFile");
    p_setEvent = (NtSetEvent_t)GetProcAddress(nt, "NtSetEvent");
    p_wait = (NtWait_t)GetProcAddress(nt, "NtWaitForSingleObject");
    /* the hooks are made from the bottom up: close and query before the ones that add handles */
    o_close = hook_stub("NtClose", (void *)H_close);
    o_qif = o_close ? hook_stub("NtQueryInformationFile", (void *)H_qif) : NULL;
    o_read = o_qif ? hook_stub("NtReadFile", (void *)H_read) : NULL;
    o_open = o_read ? hook_stub("NtOpenFile", (void *)H_open) : NULL;
    o_create = o_open ? hook_stub("NtCreateFile", (void *)H_create) : NULL;
    return o_create != NULL;
}

/* ====================================================================== start */
static void core_start(HMODULE self)
{
    wchar_t me[MAX_PATH], *s;
    GetModuleFileNameW(NULL, g_gameDir, MAX_PATH);
    if (!(s = wcsrchr(g_gameDir, L'\\'))) return;
    s[1] = 0;
    GetModuleFileNameW(self, me, MAX_PATH);
    if (!(s = wcsrchr(me, L'\\'))) return;
    *s = 0;
    const wchar_t *parent = wcsrchr(me, L'\\');
    if (parent && !_wcsicmp(parent + 1, L"DesorusMods")) lstrcpynW(g_root, me, MAX_PATH + 64);      /* layout A */
    else swprintf(g_root, MAX_PATH + 64, L"%ls\\DesorusMods", me);                                 /* layout B */
    const char *layout = parent && !_wcsicmp(parent + 1, L"DesorusMods") ? "A" : "B";

    /* 1) our mods */
    wchar_t pat[MAX_PATH + 80]; swprintf(pat, MAX_PATH + 80, L"%ls\\*", g_root);
    WIN32_FIND_DATAW fd; HANDLE fh = FindFirstFileW(pat, &fd);
    if (fh != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.' || g_nMods >= MAX_MODS) continue;
            if (lstrlenW(fd.cFileName) >= 64) continue;
            Mod *m = &g_mods[g_nMods];
            lstrcpynW(m->name, fd.cFileName, 64);
            WideCharToMultiByte(CP_UTF8, 0, m->name, -1, m->name8, sizeof m->name8, NULL, NULL);
            swprintf(m->dir, MAX_PATH + 64, L"%ls\\%ls", g_root, m->name);
            wchar_t dll[MAX_PATH + 160]; swprintf(dll, MAX_PATH + 160, L"%ls\\%ls.dll", m->dir, m->name);
            if (GetFileAttributesW(dll) == INVALID_FILE_ATTRIBUTES) continue;
            dm_log_open(&m->log, m->dir, m->name);
            m->parts = 0xffffffffu;                         /* all, unless the .forgedata says otherwise */
            dm_log(&m->log, "DesorusMods core %04d (layout %s)", CORE_VERSION, layout);
            dm_log_game(&m->log);
            g_nMods++;
        } while (FindNextFileW(fh, &fd));
        FindClose(fh);
    }
    if (!g_nMods) return;

    /* 2) virtual forge */
    int entries = 0;
    for (int i = 0; i < g_nMods; i++) entries += load_forgedata(i);
    if (entries) {
        layout_forges();
        int ok = start_virtual_forge();
        for (int i = 0; i < g_nMods; i++)
            dm_log(&g_mods[i].log, ok ? "Game data: virtual forge on" : "Game data: virtual forge off (ntdll is not as expected), no game data changed");
        if (!ok) for (int i = 0; i < g_nForges; i++) g_forges[i].n = 0;
    }

    /* 3) the mods' code; the text functions of the game are found first, before a mod of an
     *    older version hooks one of them itself */
    char why[200];
    int textsFound = dms_texts_find(dm_find_sigs, why, sizeof why);
    for (int i = 0; i < g_nMods; i++) {
        Mod *m = &g_mods[i];
        wchar_t dll[MAX_PATH + 160]; swprintf(dll, MAX_PATH + 160, L"%ls\\%ls.dll", m->dir, m->name);
        HMODULE h = LoadLibraryW(dll);
        DM_ModInitFn init = h ? (DM_ModInitFn)GetProcAddress(h, "DesorusMods_ModInit") : NULL;
        if (!init) { dm_log(&m->log, "%ls.dll could not be loaded", m->name); continue; }
        static DMApi api[MAX_MODS];
        api[i].version = DM_API_VERSION; api[i].find_sigs = dm_find_sigs; api[i].log = mod_log; api[i].log_ctx = m;
        api[i].parts = m->parts;
        api[i].add_texts = api_add_texts; api[i].take_option = api_take_option; api[i].claim = api_claim;
        init(&api[i]);
    }

    /* 4) the texts of every mod, with one hook */
    if (dms_text_ranges()) {
        int on = textsFound && dms_texts_start(why, sizeof why);
        for (int i = 0; i < g_nMods; i++)
            if (g_mods[i].texts) dm_log(&g_mods[i].log, on ? "Core: new game texts on" : "Core: new game texts off (%s)", why);
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    const wchar_t *name = wcsrchr(exe, L'\\');
    if (!name || _wcsnicmp(name + 1, L"ACValhalla", 10) != 0) return TRUE;
    core_start(inst);
    return TRUE;
}
