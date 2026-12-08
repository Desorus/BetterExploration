/* Shared game resources of my mods (DesorusMods). See dmshared.h. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "dmapi.h"
#include "dmshared.h"
#include "hook.h"
#include "dmsigs.h"

static uint8_t *code_lo, *code_hi;                       /* code section of the game */
static void find_code(void)
{
    if (code_lo) return;
    uint8_t *exe = DM_EXE();
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (sh[i].Characteristics & IMAGE_SCN_CNT_CODE) {
            code_lo = exe + sh[i].VirtualAddress; code_hi = code_lo + sh[i].Misc.VirtualSize; return;
        }
}
static int in_code(uint64_t a) { find_code(); return a >= (uint64_t)(uintptr_t)code_lo && a < (uint64_t)(uintptr_t)code_hi; }

/* ---------------- claims ---------------- */
#define MAX_CLAIMS 128
static struct { int kind; uint64_t first; uint32_t count; char owner[48]; } g_claims[MAX_CLAIMS];
static int g_nClaims;
static const char *const g_kindName[] = { "", "text numbers", "option", "game object ids", "HUD element" };

int dms_claim(const char *owner, int kind, uint64_t first, uint32_t count, char *why, int nwhy)
{
    if (kind < DM_RES_TEXT || kind > DM_RES_HUD || !count) { snprintf(why, nwhy, "invalid claim"); return 0; }
    for (int i = 0; i < g_nClaims; i++) {
        if (g_claims[i].kind != kind || first >= g_claims[i].first + g_claims[i].count || g_claims[i].first >= first + count) continue;
        if (!strcmp(g_claims[i].owner, owner)) continue;
        snprintf(why, nwhy, "%s %llx-%llx already used by %s", g_kindName[kind], (unsigned long long)first,
                 (unsigned long long)(first + count - 1), g_claims[i].owner);
        return 0;
    }
    if (g_nClaims >= MAX_CLAIMS) { snprintf(why, nwhy, "too many claims"); return 0; }
    g_claims[g_nClaims].kind = kind; g_claims[g_nClaims].first = first; g_claims[g_nClaims].count = count;
    lstrcpynA(g_claims[g_nClaims].owner, owner, sizeof g_claims[0].owner);
    g_nClaims++;
    return 1;
}

/* ---------------- texts ---------------- */
#define MAX_RANGES 32
static struct { uint32_t first, count; const wchar_t *const *table; } g_ranges[MAX_RANGES];
static volatile LONG g_nRanges;
static uint8_t *g_getText;
static void (*g_assign)(void *dst, const wchar_t **s);
static volatile uint32_t *g_language;

int dms_add_texts(const char *owner, uint32_t first, uint32_t count, const wchar_t *const *table, char *why, int nwhy)
{
    if (!table || !count || !table[1 * count]) { snprintf(why, nwhy, "no English texts"); return 0; }
    if (g_nRanges >= MAX_RANGES) { snprintf(why, nwhy, "too many text ranges"); return 0; }
    if (!dms_claim(owner, DM_RES_TEXT, first, count, why, nwhy)) return 0;
    g_ranges[g_nRanges].first = first; g_ranges[g_nRanges].count = count; g_ranges[g_nRanges].table = table;
    InterlockedIncrement(&g_nRanges);
    return 1;
}
int dms_text_ranges(void) { return g_nRanges; }

/* called by the hook: 1 = the number is one of ours and the text was written */
__attribute__((used)) static int OwnText(uint32_t id, void *dst)
{
    for (int i = 0; i < g_nRanges; i++) {
        uint32_t k = id - g_ranges[i].first;
        if (k >= g_ranges[i].count) continue;
        uint32_t n = g_ranges[i].count, lang = g_language ? *g_language : 1;
        if (lang >= DM_LANGS || !g_ranges[i].table[lang * n]) lang = 1;
        const wchar_t *s = g_ranges[i].table[lang * n + k];
        if (!s) s = g_ranges[i].table[n + k];
        if (!s) return 0;
        g_assign(dst, &s);
        return 1;
    }
    return 0;
}

int dms_texts_find(DM_FindSigsFn find, char *why, int nwhy)
{
    uint32_t at[DS_COUNT]; uint8_t w[DS_COUNT];
    find(g_dmSigs, DS_COUNT, at, w);
    for (int i = 0; i < DS_COUNT; i++)
        if (!at[i]) { snprintf(why, nwhy, "signature %s %s", g_dmSigs[i].name, w[i] == 2 ? "found more than once" : "not found"); return 0; }
    uint8_t *exe = DM_EXE(), *lg = exe + at[DS_TEXT_LANGUAGE];
    g_getText = exe + at[DS_GET_TEXT];
    g_assign = (void *)(exe + at[DS_ASSIGN_TEXT]);
    g_language = (volatile uint32_t *)dm_rip_target(lg, 2, 6);
    return 1;
}

int dms_texts_start(char *why, int nwhy)
{
    static const uint8_t first[5] = { 0x44, 0x88, 0x4C, 0x24, 0x20 };      /* mov [rsp+20h], r9b */
    if (!g_getText) { snprintf(why, nwhy, "game text functions not found"); return 0; }
    uint8_t *c = dm_alloc_near(g_getText, 128);
    if (!c) { snprintf(why, nwhy, "no memory"); return 0; }
    /* if OwnText(edx = number, r8 = destination) writes it, return 1; otherwise run the game function */
    static const uint8_t head[] = { 0x51, 0x52, 0x41,0x50, 0x41,0x51, 0x48,0x83,0xEC,0x28,     /* push rcx..r9; sub rsp,28h */
                                    0x89,0xD1, 0x4C,0x89,0xC2, 0x48,0xB8 };                    /* mov ecx,edx; mov rdx,r8; mov rax, */
    static const uint8_t tail[] = { 0xFF,0xD0, 0x48,0x83,0xC4,0x28, 0x41,0x59, 0x41,0x58, 0x5A, 0x59,
                                    0x85,0xC0, 0x74,0x06, 0xB8,0x01,0x00,0x00,0x00, 0xC3,
                                    0xFF,0x25,0x00,0x00,0x00,0x00 };                           /* jmp [next 8 bytes] */
    uint64_t fn = (uint64_t)(uintptr_t)OwnText;
    memcpy(c, head, sizeof head);
    memcpy(c + sizeof head, &fn, 8);
    memcpy(c + sizeof head + 8, tail, sizeof tail);
    void **cont = (void **)(c + sizeof head + 8 + sizeof tail);
    FlushInstructionCache(GetCurrentProcess(), c, 128);
    if (!dm_hook5(g_getText, first, c, cont)) { snprintf(why, nwhy, "game code is not as expected"); return 0; }
    return 1;
}

/* ---------------- options ---------------- */
/* option table entry: +0 0x1c, +4 hash of the name, +0xe type (0 = yes/no), +0x18 read, read, write, write */
void *dms_take_option(const char *owner, uint32_t hash, void *get, void *set, DM_FindSigsFn find, char *why, int nwhy)
{
    char pat[40];
    snprintf(pat, sizeof pat, "1C 00 00 00 %02X %02X %02X %02X", hash & 0xff, (hash >> 8) & 0xff, (hash >> 16) & 0xff, hash >> 24);
    Sig s = { "option", SIG_DATA, 0, 0, 0, pat };
    uint32_t off = 0; uint8_t w = 0;
    if (find(&s, 1, &off, &w) != 1) { snprintf(why, nwhy, "option %08x %s in the game", hash, w == 2 ? "found more than once" : "not found"); return NULL; }
    uint8_t *e = DM_EXE() + off, type = 0xff;
    uint64_t fn[4];
    if (!dm_read(e + 0xe, &type, 1) || !dm_read(e + 0x18, fn, 32) || type != 0 || fn[0] != fn[1] || fn[2] != fn[3]) {
        snprintf(why, nwhy, "option %08x: game code is not as expected", hash); return NULL;
    }
    if (!in_code(fn[0]) || !in_code(fn[2])) { snprintf(why, nwhy, "option %08x is already changed by another mod or program", hash); return NULL; }
    /* the game's write function ends with: mov edx, hash; ... jmp notify */
    uint8_t b[0x80]; void *notify = NULL;
    if (dm_read((void *)(uintptr_t)fn[2], b, sizeof b))
        for (int i = 0; i + 5 <= (int)sizeof b && !notify; i++) {
            uint32_t v; memcpy(&v, b + i + 1, 4);
            if (b[i] != 0xBA || v != hash) continue;
            for (int j = i + 5; j + 5 <= (int)sizeof b && j < i + 21; j++)
                if (b[j] == 0xE9) { notify = dm_rip_target((uint8_t *)(uintptr_t)fn[2] + j, 1, 5); break; }
        }
    if (!notify || !in_code((uint64_t)(uintptr_t)notify)) { snprintf(why, nwhy, "option %08x: game code is not as expected", hash); return NULL; }
    if (!dms_claim(owner, DM_RES_OPTION, hash, 1, why, nwhy)) return NULL;
    DWORD old;
    if (!VirtualProtect(e, 0x38, PAGE_READWRITE, &old)) { snprintf(why, nwhy, "option %08x cannot be changed", hash); return NULL; }
    uint64_t *f = (uint64_t *)(e + 0x18);
    f[0] = f[1] = (uint64_t)(uintptr_t)get;
    f[2] = f[3] = (uint64_t)(uintptr_t)set;
    VirtualProtect(e, 0x38, old, &old);
    return notify;
}
