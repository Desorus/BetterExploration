/*
 * Better Exploration for Assassin's Creed Valhalla (PC) - game code part.
 * Built as version.dll (standalone form, -DSTANDALONE) or as BetterExploration.dll, loaded by
 * the DesorusMods core (manager form). The game data changes (options pages, map legend) are
 * applied by the installer (standalone form) or by the core in memory (manager form).
 *
 * Settings > Interface:
 * Compass: No / Yes / No Icons. With "No Icons":
 *  - the compass accepts no new icons (its per-frame icon limit is set to 0);
 *  - icons already on the compass are removed at once: for 10 compass updates the
 *    compass layer of every icon is set to minimum distance and "not shown", then
 *    its original values are restored. This is only done when the option changes with a
 *    save loaded and the compass running (never at the start of the game nor while a save
 *    loads, because new icons copy the layers). Copies made in that short time get the
 *    original values of the layer they were copied from;
 *  - markers still on the compass (icons with their own widget) are removed with the
 *    game's own function and remembered; when the option goes back to "Yes" they are
 *    registered again with the game's own function.
 *
 * Territory Panel: No / Yes / Map Only.
 *  - Yes: same as the original game.
 *  - Map Only: hidden on the HUD (HUD element 83), still shown on the world map. This is what
 *    "No" did in the original game.
 *  - No: hidden on the HUD and on the world map. The third value is kept in HUD element 58
 *    (ChallengeUpdate, not used by the game): hidden = "No".
 *  - World map: when the cursor moves over a region, the game creates the territory data and
 *    stores it at +0x530 of the world map panel (property 0xf6ebd503). With "No" that data is
 *    released and the empty handle is stored instead, so the panel is not shown.
 *  - The raven's "R Hide/Show panel" prompt reads the option through the UI binding system
 *    (a known return address) as a Yes/No value: that read gets 1 with "Yes" and 0 with
 *    "No" and "Map Only". The menu reads it through another path and gets the three values.
 *
 * Settings > Gameplay: Exploration Beams: No / Limited / All (see below).
 * World map: completed marks of Wealth, Mysteries, Artifacts and Muspel embers stay visible
 * when their legend element is disabled (see below).
 *
 * The new labels follow the game's text language. They are served by the shared text hook (the
 * DesorusMods core, or dmshared.c in the standalone form). What the mod uses (options, HUD elements
 * that store values, ids of new game objects, text numbers) is claimed, so that no other of my mods
 * uses the same thing.
 *
 * The game code is found by signatures (sigs.h: byte patterns with wildcards for relative
 * addresses, each one must match exactly once). Every place is also checked against the
 * expected bytes before anything is changed. If a signature is missing or the bytes do not
 * match, that part stays disabled and the log says why.
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

/* ---------- game executable: signatures (see sigs.h) ---------- */
#include "sigscan.h"
#include "dmapi.h"
#include "sigs.h"
#ifdef STANDALONE
#include "dmshared.h"
#endif
static uint32_t g_off[S_COUNT];         /* offsets from the start of the executable; 0 = not found */
#define O_READ_BIT47         g_off[S_READ_BIT47]
#define O_WRITE_COMPASS      g_off[S_WRITE_COMPASS]
#define O_COMPASS_LOAD       g_off[S_COMPASS_LOAD]
#define O_VISIBLE_LOOP       g_off[S_VISIBLE_LOOP]
#define O_LEAVING_LOOP       g_off[S_LEAVING_LOOP]
#define O_AFTER_VISIBLE_LOOP g_off[S_AFTER_VISIBLE_LOOP]
#define O_HIDE_WIDGET        g_off[S_HIDE_WIDGET]
#define O_NOTIFY_CHANGE      g_off[S_NOTIFY_CHANGE]
#define O_LAYER_CTOR         g_off[S_LAYER_CTOR]
#define O_LAYER_CLASS        g_off[S_LAYER_CLASS]      /* also the game's empty handle */
#define O_EMPTY_HANDLE       g_off[S_LAYER_CLASS]
#define O_HUD_SETTINGS       g_off[S_HUD_SETTINGS]     /* global pointer; +0x168 = mask of hidden HUD elements */
#define O_SETTINGS           g_off[S_HUD_SETTINGS]     /* same global: game settings (+0x146 = Exploration Beams) */
#define O_MARKER_CLASS       g_off[S_MARKER_CLASS]
#define O_REMOVE_MARKER      g_off[S_REMOVE_MARKER]
#define O_ADD_MARKER         g_off[S_ADD_MARKER]
#define O_RELEASE_HANDLE     g_off[S_RELEASE_HANDLE]
#define O_READ_BIT58         g_off[S_READ_BIT58]
#define O_WRITE_BIT58        g_off[S_WRITE_BIT58]
#define O_MAP_TERRITORY      g_off[S_MAP_TERRITORY]
#define O_BINDING_READ       g_off[S_BINDING_READ]
#define O_MAP_EMPTY_LEA      g_off[S_MAP_EMPTY_LEA]
#define O_MAP_NOTIFY         g_off[S_MAP_NOTIFY]
#define O_MAP_RELEASE_CALL   g_off[S_MAP_RELEASE_CALL]
#define O_RAVEN_CHECK        g_off[S_RAVEN_CHECK]
#define O_RAVEN_CHECK2       g_off[S_RAVEN_CHECK2]
#define O_DEST_IMAGE         g_off[S_DEST_IMAGE]
#define O_BEAM_CALLER        g_off[S_BEAM_CALLER]
#define O_EMPTY_IMAGE        g_off[S_EMPTY_IMAGE]
#define O_LEGEND_FILTER      g_off[S_LEGEND_FILTER]
#define O_EXPLORATION_STATE  g_off[S_EXPLORATION_STATE]
#define O_COMPASS_OPTION     g_off[S_COMPASS_OPTION]
#define O_PANEL_OPTION       g_off[S_PANEL_OPTION]
#define O_BEAMS_OPTION       g_off[S_BEAMS_OPTION]
#define TEXT_ID_NO_ICONS     0x7c0de1
#define TEXT_ID_MAP_ONLY     0x7c0de2

/* exploration beams option: No / Limited / All (byte +0x146 of the settings: 2 / 0 / 1) */
#define BEAMS_BYTE           0x146
#define TEXT_ID_NO_BEAMS     0x7c0de6
#define CAPTAIN_ICON_ID      0x1d1fb185775ULL   /* UIIcon_NPC_Captain */
#define MUSPEL_ICON_ID       0x1ee9e2bae79ULL   /* UIIcon_Exploration_EXP3_Muspel_Ember_0_Master (type 7) */
#define TEXT_ID_TRAVELER     0x7c0de7   /* legend element: Experienced Traveler (NPC_Intel) */

#define MODULE_MAGIC 0x3f860a9241f00000ULL /* 30.0f, 1.0472f right before the icon limit */

/* compass layer of an icon in memory (64 bytes) */
#define LAYER_MAX_DIST   0x0c   /* 400 / 300 in the data (500 by default) */
#define LAYER_FADE_DIST  0x14   /* 300 */
#define LAYER_MAX_DIST2  0x2c   /* maximum distance squared */
#define LAYER_SHOW       0x3c
#define MIN_DIST         0.01f

typedef unsigned char u8;
typedef uint32_t u32;
typedef uint64_t u64;

static u8 *g_exe;      /* executable base */
static u8 *g_exeEnd;   /* end of the image */
/* identifies this DLL to the installer and uninstaller */
#define MOD_VERSION "1.00"
#ifdef STANDALONE
#define MOD_ID "BetterExploration version.dll"
#else
#define MOD_ID "BetterExploration DesorusMods mod"
#endif
__attribute__((used)) static const char g_modId[] = MOD_ID;

/* ---------- log ----------
 * Startup lines and events seen by the main thread. The game threads only count (counters
 * below); the main thread writes what changed. At most LOG_LIMIT bytes per game start. */
typedef void (*LogFn)(void *ctx, const char *fmt, ...);
static LogFn g_logFn;
static void *g_logCtx;
static CRITICAL_SECTION g_logCs;
static LONG g_logBytes;
#define LOG_LIMIT 65536
static void L(const char *fmt, ...)
{
    if (!g_logFn || g_logBytes > LOG_LIMIT) return;
    char b[700];
    va_list a; va_start(a, fmt); int n = vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (n < 0) return;
    if (n > (int)sizeof b - 1) n = sizeof b - 1;
    EnterCriticalSection(&g_logCs);
    if (g_logBytes + n + 10 > LOG_LIMIT) {
        g_logFn(g_logCtx, "Log limit reached (64 KB): nothing more is written");
        g_logBytes = LOG_LIMIT + 1;
    } else {
        g_logFn(g_logCtx, "%s", b);
        g_logBytes += n + 10;
    }
    LeaveCriticalSection(&g_logCs);
}

/* counters written by game threads, reported by the main thread */
static volatile LONG c_widgetHidden, c_widgetShown;          /* compass icons with their own widget */
static volatile LONG c_markerRemoved, c_markerBack, c_markerDropped, c_markerOutOfRange;
static volatile LONG c_markerSkipped, c_queueFull, c_savedFull;
static volatile LONG c_moduleZero;                           /* new compass modules started with limit 0 */
static volatile LONG c_beamsRestored, c_mapPanelHidden;

/* sets of distinct objects seen by the game threads (lock free, cleared every minute by the
 * main thread): how many different beams were hidden and completed marks were kept */
#define SEEN_SLOTS 4096
typedef struct { volatile LONG64 slot[SEEN_SLOTS]; volatile LONG n; } Seen;
static Seen g_seenBeams, g_seenMarks;
static void seen_add(Seen *s, const void *obj)
{
    LONG64 p = (LONG64)(u64)obj;
    if (!p) return;
    u32 h = (u32)((u64)p >> 4) * 0x9E3779B1u;
    for (int k = 0; k < 32; k++, h++) {
        h &= SEEN_SLOTS - 1;
        LONG64 v = s->slot[h];
        if (v == p) return;
        if (!v) {
            v = InterlockedCompareExchange64(&s->slot[h], p, 0);
            if (!v) { InterlockedIncrement(&s->n); return; }
            if (v == p) return;
        }
    }
}
static LONG seen_take(Seen *s)
{
    LONG n = s->n;
    memset((void *)s->slot, 0, sizeof s->slot);
    s->n = 0;
    return n;
}
static volatile LONG c_promptShown = -1;                     /* raven's Hide/Show panel prompt: 1 offered, 0 not */

/* ---------- safe memory access ---------- */
static BOOL mem_read(const void *p, void *dst, SIZE_T n)
{
    SIZE_T r = 0;
    return ReadProcessMemory(GetCurrentProcess(), p, dst, n, &r) && r == n;
}
static BOOL mem_write(void *p, const void *src, SIZE_T n)
{
    SIZE_T r = 0;
    return WriteProcessMemory(GetCurrentProcess(), p, src, n, &r) && r == n;
}

static u8 *g_codeEnd;   /* end of the code section */
static int in_code(u64 p) { return p >= (u64)g_exe + 0x1000 && p < (u64)g_codeEnd; }

/* executable memory close to the game image (for 32-bit jumps) */
static void *alloc_near(SIZE_T size)
{
    SYSTEM_INFO si; MEMORY_BASIC_INFORMATION mbi;
    GetSystemInfo(&si);
    u64 gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    u64 p = ((u64)g_exeEnd + gran - 1) & ~(gran - 1);
    while (p < (u64)g_exe + 0x70000000ULL) {
        if (!VirtualQuery((void *)p, &mbi, sizeof mbi)) return NULL;
        if (mbi.State == MEM_FREE) {
            void *r = VirtualAlloc((void *)p, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (r) return r;
            p += gran;
        } else {
            p = ((u64)mbi.BaseAddress + mbi.RegionSize + gran - 1) & ~(gran - 1);
        }
    }
    return NULL;
}

static BOOL write_jump(u8 *at, void *target, int len)
{
    DWORD old;
    if (!VirtualProtect(at, len, PAGE_EXECUTE_READWRITE, &old)) return FALSE;
    at[0] = 0xE9;
    *(int32_t *)(at + 1) = (int32_t)((u8 *)target - at - 5);
    for (int i = 5; i < len; i++) at[i] = 0x90;
    VirtualProtect(at, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, len);
    return TRUE;
}

/* small code emitter */
typedef struct { u8 *p; } Code;
static void emit(Code *c, const char *hex)
{
    while (*hex) {
        if (*hex == ' ') { hex++; continue; }
        unsigned v; sscanf(hex, "%2x", &v); *c->p++ = (u8)v; hex += 2;
    }
}
static void emit64(Code *c, u64 v) { memcpy(c->p, &v, 8); c->p += 8; }
static void emit_jmp_abs(Code *c, u64 a) { emit(c, "FF 25 00 00 00 00"); emit64(c, a); }

/* ======================================================================
 *  Shared state
 * ====================================================================== */
static CRITICAL_SECTION g_cs;

/* Compass Module and its copies: address, location of the icon limit and its original value */
#define MAX_MODULES 16
static int   g_nModules;
static u8   *g_modAddr[MAX_MODULES];
static u8   *g_modLimit[MAX_MODULES];
static u32   g_modOrig[MAX_MODULES];
static u8   *g_modDumped[MAX_MODULES];
static u64   g_modClass;

/* compass layers of the icons */
#define MAX_LAYERS 0x10000
#define HASH_SLOTS 0x20000
static u8 *volatile g_layer[MAX_LAYERS];
static volatile LONG g_nLayers;
static int  g_slot[HASH_SLOTS];
static int  g_nHashed;
static u8   g_showSaved[MAX_LAYERS];      /* original "show" value saved */
static u8   g_showValue[MAX_LAYERS];
static u8    g_distSaved[MAX_LAYERS];     /* 1 = saved, 2 = saved and squared distance changed too */
static float g_origMax[MAX_LAYERS], g_origFade[MAX_LAYERS], g_origMax2[MAX_LAYERS];
static int g_layerMark = -1;              /* layers from this index on were created while the layers were changed */
static int g_layersChanged, g_layersRestored, g_copiesRepaired, g_copiesNotRepaired;

/* hidden widgets */
#define WIDGET_SLOTS 0x2000
static volatile u64 g_widget[WIDGET_SLOTS];
static volatile LONG g_seenA9[2];
static int g_normalA9 = -1;
static volatile u8 g_mode;      /* 0 = Yes or No, 1 = No Icons */
static int g_applied = -1;

/* three-value option */
static int g_flag478;
static u8 (*f_readOrig)(void *);
static u32 (*f_readBit47)(void *);
static void (*f_writeCompass)(void *, u32);
static void (*f_writeOrig)(void *, u32);

/* ======================================================================
 *  Three-value option: 0 = No, 1 = Yes, 2 = No Icons
 * ====================================================================== */
static u32 ReadCompass(void *a)
{
    if (!g_flag478 && !(f_readOrig(a) & 1)) return 1;
    return ((~f_readBit47(a)) & 1) * 2;
}
static void WriteCompass(void *a, u32 v)
{
    g_flag478 = 0;
    if (v > 2) { f_writeCompass(a, 1); f_writeOrig(a, 1); return; }
    f_writeCompass(a, v != 2);
    f_writeOrig(a, v != 1);
}

/* ======================================================================
 *  "No Icons" label
 * ====================================================================== */
/* indexed by the game's language id; NULL = language not shipped with the game (English is used) */
static const wchar_t *const g_noIconsText[23] = {
    L"No Icons",                                    /* 0: none -> English */
    L"No Icons",                                    /* 1: English */
    L"Sans ic\u00f4nes",                            /* 2: French */
    L"Senza icone",                                 /* 3: Italian */
    L"Ohne Symbole",                                /* 4: German */
    L"Sin iconos",                                  /* 5: Spanish (Spain) */
    L"Sin \u00edconos",                             /* 6: Spanish (Latin America) */
    NULL,                                           /* 7: Portuguese */
    L"Sem \u00edcones",                             /* 8: Portuguese (Brazil) */
    NULL,                                           /* 9: Czech */
    NULL,                                           /* 10: Hungarian */
    NULL,                                           /* 11: Dutch */
    NULL,                                           /* 12: Danish */
    NULL,                                           /* 13: Norwegian */
    NULL,                                           /* 14: Swedish */
    NULL,                                           /* 15: Finnish */
    L"Bez ikon",                                    /* 16: Polish */
    L"\u0411\u0435\u0437 \u0437\u043d\u0430\u0447\u043a\u043e\u0432", /* 17: Russian */
    L"\u30a2\u30a4\u30b3\u30f3\u306a\u3057",        /* 18: Japanese */
    L"\uc544\uc774\ucf58 \uc5c6\uc74c",             /* 19: Korean */
    L"\u7121\u5716\u793a",                          /* 20: Chinese (Traditional) */
    L"\u65e0\u56fe\u6807",                          /* 21: Chinese (Simplified) */
    L"\u0628\u062f\u0648\u0646 \u0623\u064a\u0642\u0648\u0646\u0627\u062a", /* 22: Arabic */
};
/* ======================================================================
 *  "Map Only" label
 * ====================================================================== */
/* indexed by the game's language id; NULL = language not shipped with the game (English is used) */
static const wchar_t *const g_mapOnlyText[23] = {
    L"Map Only",                                    /* 0: none -> English */
    L"Map Only",                                    /* 1: English */
    L"Carte uniquement",                            /* 2: French */
    L"Solo mappa",                                  /* 3: Italian */
    L"Nur Karte",                                   /* 4: German */
    L"Solo en el mapa",                             /* 5: Spanish (Spain) */
    L"Solo en el mapa",                             /* 6: Spanish (Latin America) */
    NULL,                                           /* 7: Portuguese */
    L"Somente no mapa",                             /* 8: Portuguese (Brazil) */
    NULL, NULL, NULL, NULL, NULL, NULL, NULL,       /* 9-15 */
    L"Tylko na mapie",                              /* 16: Polish */
    L"\u0422\u043e\u043b\u044c\u043a\u043e \u043d\u0430 \u043a\u0430\u0440\u0442\u0435", /* 17: Russian */
    L"\u30de\u30c3\u30d7\u306e\u307f",            /* 18: Japanese */
    L"\uc9c0\ub3c4\uc5d0\uc11c\ub9cc",            /* 19: Korean */
    L"\u50c5\u9650\u5730\u5716",                    /* 20: Chinese (Traditional) */
    L"\u4ec5\u9650\u5730\u56fe",                    /* 21: Chinese (Simplified) */
    L"\u0627\u0644\u062e\u0631\u064a\u0637\u0629 \u0641\u0642\u0637", /* 22: Arabic */
};
/* ======================================================================
 *  Territory Panel three-value option: 1 = No, 0 = Yes, 2 = Map Only
 * ====================================================================== */
static u8 (*f_panelRead)(void *);
static void (*f_panelWrite)(void *, u32);
static u8 (*f_readBit58)(void *);
static void (*f_writeBit58)(void *, u32);
static u32 ReadPanel(void *a)
{
    if (f_panelRead(a) & 1) return 0;                 /* visible on the HUD: Yes */
    return (f_readBit58(a) & 1) ? 2 : 1;              /* element 58 visible: Map Only; hidden: No */
}
/* reads through the UI binding system (the raven's R prompt) get Yes/No: 1 = shown on the HUD */
__attribute__((noinline)) static u32 ReadPanelOpt(void *a)
{
    u32 v = ReadPanel(a);
    void *fr[2];
    if (RtlCaptureStackBackTrace(1, 2, fr, NULL) == 2 && (u8 *)fr[1] == g_exe + O_BINDING_READ) {
        v = (v == 0);
        c_promptShown = (LONG)v;
    }
    return v;
}
static void WritePanel(void *a, u32 v)
{
    if (v > 2) v = 0;
    f_writeBit58(a, v != 1);
    f_panelWrite(a, v == 0);
}

/* ======================================================================
 *  Compass Module
 * ====================================================================== */
static void register_module(u8 *mod, u8 *limit, u32 orig)
{
    for (int i = 0; i < g_nModules; i++)
        if (g_modAddr[i] == mod) {
            if (limit) { g_modLimit[i] = limit; g_modOrig[i] = orig; }
            return;
        }
    int i = g_nModules;
    if (g_nModules == MAX_MODULES) {      /* full: drop the first one without a limit (or the first) */
        int drop = 0;
        for (int j = 0; j < MAX_MODULES; j++) if (!g_modLimit[j]) { drop = j; break; }
        memmove(&g_modAddr[drop],  &g_modAddr[drop + 1],  (MAX_MODULES - 1 - drop) * sizeof(u8 *));
        memmove(&g_modLimit[drop], &g_modLimit[drop + 1], (MAX_MODULES - 1 - drop) * sizeof(u8 *));
        memmove(&g_modOrig[drop],  &g_modOrig[drop + 1],  (MAX_MODULES - 1 - drop) * sizeof(u32));
        i = MAX_MODULES - 1;
    } else g_nModules++;
    g_modAddr[i] = mod; g_modLimit[i] = limit; g_modOrig[i] = orig;
}

/* finds the icon limit (25) inside module i */
static int find_limit(int i)
{
    static u8 b[0x600];
    u8 *mod = g_modAddr[i];
    if (!mem_read(mod, b, sizeof b)) return 0;
    for (int off = 0; off <= 0x5f4; off += 4) {
        u64 q; u32 v;
        memcpy(&q, b + off, 8);
        memcpy(&v, b + off + 8, 4);
        if (q == MODULE_MAGIC && v <= 1000) {
            g_modLimit[i] = mod + off + 8;
            g_modOrig[i] = v ? v : 25;
            return 1;
        }
    }
    for (int k = 0; k < MAX_MODULES; k++) if (g_modDumped[k] == mod) return 0;
    for (int k = 0; k < MAX_MODULES; k++) if (!g_modDumped[k]) { g_modDumped[k] = mod; break; }
    return 0;
}

static int option_no_icons(void)
{
    u8 *p; u64 m;
    if (!O_HUD_SETTINGS || !mem_read(g_exe + O_HUD_SETTINGS, &p, 8) || !p) return 0;
    if (!mem_read(p + 0x168, &m, 8)) return 0;
    return (int)((m >> 47) & 1);
}

/* before the module is loaded */
static void ModuleBefore(u8 *mod)
{
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < g_nModules; i++)
        if (g_modAddr[i] == mod) { LeaveCriticalSection(&g_cs); return; }
    register_module(mod, NULL, 0);
    LeaveCriticalSection(&g_cs);
}

/* after the module is loaded */
static void ModuleAfter(u8 *mod)
{
    u64 cls;
    if (mem_read(mod, &cls, 8) && cls >= (u64)g_exe && cls < (u64)g_exeEnd) g_modClass = cls;
    if (!option_no_icons()) return;
    EnterCriticalSection(&g_cs);
    for (int i = 0; i < g_nModules; i++) {
        if (g_modAddr[i] != mod) continue;
        if (!g_modLimit[i]) find_limit(i);
        if (!g_modLimit[i]) continue;
        u32 zero = 0;
        mem_write(g_modLimit[i], &zero, 4);
        InterlockedIncrement(&c_moduleZero);
    }
    LeaveCriticalSection(&g_cs);
}

/* ======================================================================
 *  Compass layers of the icons
 * ====================================================================== */
static int is_layer(const u8 *b)
{
    u32 v[11]; memcpy(v, b, 44);
    return v[6] == 0x41a00000 && v[2] == 0x3f800000 && v[7] == 0x3f333333 && v[10] == 0x3dcccccd &&
           b[0x3c] < 2 && b[0x3d] < 2 && b[0x3e] < 2 && b[0x3f] < 2;
}

/* called from the layer constructor (before it is filled) */
static void LayerCreated(u8 *layer)
{
    LONG i = InterlockedIncrement(&g_nLayers) - 1;
    if (i < MAX_LAYERS) g_layer[i] = layer;
    else InterlockedDecrement(&g_nLayers);
}

static u8 g_scanBuf[0x100000];
static void scan_layers(void)
{
    MEMORY_BASIC_INFORMATION mbi, own;
    u64 cls = (u64)g_exe + O_LAYER_CLASS;
    VirtualQuery(__builtin_frame_address(0), &own, sizeof own);           /* own stack region */
    for (u8 *p = (u8 *)0x10000; VirtualQuery(p, &mbi, sizeof mbi); p = (u8 *)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || mbi.Type != MEM_PRIVATE || mbi.Protect != PAGE_READWRITE ||
            mbi.AllocationBase == own.AllocationBase || !mbi.RegionSize) continue;
        for (SIZE_T off = 0; off < mbi.RegionSize; off += 0x100000) {
            u8 *base = (u8 *)mbi.BaseAddress + off;
            SIZE_T n = mbi.RegionSize - off, r = 0;
            if (n > 0x100000) n = 0x100000;
            if (!ReadProcessMemory(GetCurrentProcess(), base, g_scanBuf, n, &r) || r < 0x40) continue;
            for (SIZE_T k = 0; k + 0x40 <= r; k += 8) {
                if (*(u64 *)(g_scanBuf + k) != cls || !is_layer(g_scanBuf + k)) continue;
                u8 *addr = base + k;
                u32 h = (u32)((u64)addr >> 3) * 0x9E3779B1u;
                int known = 0;
                for (;; h++) {
                    h &= HASH_SLOTS - 1;
                    if (!g_slot[h]) break;
                    if (g_layer[g_slot[h] - 1] == addr) { known = 1; break; }
                }
                if (known || g_nHashed >= MAX_LAYERS) continue;
                LONG i = InterlockedIncrement(&g_nLayers) - 1;
                if (i >= MAX_LAYERS) { InterlockedDecrement(&g_nLayers); continue; }
                g_layer[i] = addr;
                g_slot[h] = i + 1;
                g_nHashed++;
            }
        }
    }
}

/* Layers created while the layers are changed can be copies of a changed layer (the game creates
 * new icons by copying existing layers). Before restoring, every such copy that still has the
 * changed values gets the original values of the identical changed layer it was copied from. */
static u8 g_layerBytes[MAX_LAYERS][0x40];
static void repair_copies(void)
{
    u64 cls = (u64)g_exe + O_LAYER_CLASS;
    int n = g_nLayers; if (n > MAX_LAYERS) n = MAX_LAYERS;
    if (g_layerMark < 0 || g_layerMark >= n) return;
    static int saved[MAX_LAYERS]; int ns = 0;
    for (int i = 0; i < n; i++)                         /* current bytes of every changed layer */
        if ((g_showSaved[i] || g_distSaved[i]) && g_layer[i] && mem_read(g_layer[i], g_layerBytes[i], 0x40)) saved[ns++] = i;
    for (int j = g_layerMark; j < n; j++) {
        if (!g_layer[j] || g_showSaved[j] || g_distSaved[j]) continue;
        u8 b[0x40]; float mx;
        if (!mem_read(g_layer[j], b, 0x40) || *(u64 *)b != cls || !is_layer(b)) continue;
        memcpy(&mx, b + LAYER_MAX_DIST, 4);
        if (mx != MIN_DIST) continue;                   /* not a copy of a changed layer */
        int from = -1;
        for (int k = 0; k < ns && from < 0; k++)
            if (g_layer[saved[k]] != g_layer[j] && !memcmp(g_layerBytes[saved[k]] + 8, b + 8, 0x38)) from = saved[k];
        if (from < 0) { g_copiesNotRepaired++; continue; }
        if (g_showSaved[from] && b[LAYER_SHOW] == 0) mem_write(g_layer[j] + LAYER_SHOW, &g_showValue[from], 1);
        if (g_distSaved[from]) {
            mem_write(g_layer[j] + LAYER_MAX_DIST, &g_origMax[from], 4);
            mem_write(g_layer[j] + LAYER_FADE_DIST, &g_origFade[from], 4);
            if (g_distSaved[from] == 2) mem_write(g_layer[j] + LAYER_MAX_DIST2, &g_origMax2[from], 4);
        }
        g_copiesRepaired++;
    }
}

/* applies (on = 1) or restores (on = 0) every live layer */
static void apply_layers(int on)
{
    u64 cls = (u64)g_exe + O_LAYER_CLASS;
    if (!on) repair_copies();
    int n = g_nLayers; if (n > MAX_LAYERS) n = MAX_LAYERS;
    u8 b[0x40];
    for (int i = 0; i < n; i++) {
        u8 *addr = g_layer[i];
        if (!addr) continue;
        if (!mem_read(addr, b, 0x40) || *(u64 *)b != cls || !is_layer(b)) {
            g_showSaved[i] = 0; g_distSaved[i] = 0;
            continue;
        }
        int wasSaved = g_showSaved[i] || g_distSaved[i];
        /* --- "show on compass" --- */
        if (!on) {
            if (g_showSaved[i] || g_distSaved[i]) g_layersRestored++;
            if (g_showSaved[i]) {
                if (b[LAYER_SHOW] == 0) mem_write(addr + LAYER_SHOW, &g_showValue[i], 1);
                g_showSaved[i] = 0;
            }
        } else if (b[LAYER_SHOW]) {
            if (!g_showSaved[i]) { g_showValue[i] = b[LAYER_SHOW]; g_showSaved[i] = 1; }
            u8 zero = 0;
            mem_write(addr + LAYER_SHOW, &zero, 1);
        }
        /* --- distance --- */
        float mx, fd, m2;
        memcpy(&mx, b + LAYER_MAX_DIST, 4); memcpy(&fd, b + LAYER_FADE_DIST, 4); memcpy(&m2, b + LAYER_MAX_DIST2, 4);
        if (on) {
            if (!g_distSaved[i] && mx != MIN_DIST && mx >= 0.0f) {   /* 0 = unlimited: included */
                g_origMax[i] = mx; g_origFade[i] = fd; g_origMax2[i] = m2;
                float sq = mx * mx, diff = m2 - sq;
                if (diff < 0) diff = -diff;
                g_distSaved[i] = (diff <= sq * 0.01f) ? 2 : 1;
            }
            if (g_distSaved[i] && mx != MIN_DIST) {
                float nm = MIN_DIST, nf = 0.0f, n2 = MIN_DIST * MIN_DIST;
                mem_write(addr + LAYER_MAX_DIST, &nm, 4);
                mem_write(addr + LAYER_FADE_DIST, &nf, 4);
                if (g_distSaved[i] == 2) mem_write(addr + LAYER_MAX_DIST2, &n2, 4);
            }
        } else if (g_distSaved[i]) {
            if (mx == MIN_DIST) {
                mem_write(addr + LAYER_MAX_DIST, &g_origMax[i], 4);
                mem_write(addr + LAYER_FADE_DIST, &g_origFade[i], 4);
                if (g_distSaved[i] == 2) mem_write(addr + LAYER_MAX_DIST2, &g_origMax2[i], 4);
            }
            g_distSaved[i] = 0;
        }
        if (on && !wasSaved && (g_showSaved[i] || g_distSaved[i])) g_layersChanged++;
    }
}

/* ======================================================================
 *  Compass widgets (hooks in the "visible" and "leaving" marker loops)
 * ====================================================================== */
static void set_a9(u8 *widget, u8 v)
{
    u8 cur;
    if (!mem_read(widget + 0xa9, &cur, 1) || cur == v) return;
    widget[0xa9] = v;
    ((void (*)(void *, u32))(g_exe + O_NOTIFY_CHANGE))(widget + 0x10, 0xeecfefb1);
}

static void queue_for_removal(u8 *obj);
static u32 MarkerCommon(u8 *obj, u32 result, int canRemove)
{
    u8 *p, *widget; int32_t n; u8 a9;
    if (canRemove && result) queue_for_removal(obj);
    if (!mem_read(obj + 0x10, &p, 8) || !p) return result;
    if (!mem_read(p + 8, &n, 4) || n >= 0) return result;
    if (!mem_read(p, &widget, 8) || !widget) return result;
    if (!mem_read(widget + 0xa9, &a9, 1) || a9 >= 2) return result;
    void (*hide)(void *, u32) = (void (*)(void *, u32))(g_exe + O_HIDE_WIDGET);
    u32 h = (u32)((u64)widget >> 4) * 0x9E3779B1u;
    if (!g_mode) {
        for (int k = WIDGET_SLOTS; k; k--, h++) {
            h &= WIDGET_SLOTS - 1;
            if (g_widget[h] == (u64)widget) {
                g_widget[h] = 1;               /* deleted slot */
                if (g_normalA9 >= 0) set_a9(widget, (u8)g_normalA9);
                hide(widget, 0);
                InterlockedIncrement(&c_widgetShown);
                return result;
            }
            if (!g_widget[h]) break;
        }
        InterlockedIncrement(&g_seenA9[a9]);
        if (g_seenA9[0] + g_seenA9[1] > 50) g_normalA9 = g_seenA9[0] <= g_seenA9[1];
    } else {
        /* the normal value is learnt from widgets not changed by the mod, also with "No Icons"
         * (the player can switch to "No Icons" before enough widgets were seen) */
        if (g_normalA9 < 0) {
            int ours = 0;
            for (int k = WIDGET_SLOTS, hh = h; k; k--, hh++) {
                hh &= WIDGET_SLOTS - 1;
                if (g_widget[hh] == (u64)widget) { ours = 1; break; }
                if (!g_widget[hh]) break;
            }
            if (!ours) {
                InterlockedIncrement(&g_seenA9[a9]);
                if (g_seenA9[0] + g_seenA9[1] > 50) g_normalA9 = g_seenA9[0] <= g_seenA9[1];
            }
        }
        u32 normal = g_normalA9 >= 0 ? (u32)g_normalA9 : 1;
        if (a9 == normal) {
            set_a9(widget, (u8)(normal ^ 1));
            hide(widget, 1);
            InterlockedIncrement(&c_widgetHidden);
            for (int k = WIDGET_SLOTS; k; k--, h++) {
                h &= WIDGET_SLOTS - 1;
                if (g_widget[h] == (u64)widget) break;
                if (!g_widget[h]) { g_widget[h] = (u64)widget; break; }
            }
        }
    }
    return result;
}

/* ======================================================================
 *  Removing and re-adding compass markers
 *  With "No Icons", regular markers still on the compass are removed with the game's own
 *  function. It is called from the game's marker loop, right after the loop has finished
 *  (exe+3268b49), so nothing is removed while the game is iterating the markers.
 *  Removed markers are remembered (object handle, with an extra reference so it is not
 *  freed) and registered again with the game's own function when the option goes back
 *  to "Yes". Without this, a removed marker would not return until the save is reloaded.
 * ====================================================================== */
#define MAX_PENDING 64
static u8 *g_pending[MAX_PENDING];
static int g_nPending;
static volatile u8 g_removeEnabled;
static volatile LONG g_updatesNoIcons;

#define MAX_SAVED 128
static u8 *g_savedHandle[MAX_SAVED];
static u32 g_savedId[MAX_SAVED];
static u8 *g_savedManager;
static int g_nSaved;
static CRITICAL_SECTION g_savedCs;
static volatile DWORD g_ownThread;          /* thread that is removing a marker for the mod */
static u8 *volatile g_curManager;           /* compass manager of the last update (a new one = a save was loaded) */
static volatile LONG g_updatesAll;          /* compass updates (any option) */

static void queue_for_removal(u8 *obj)
{
    if (!g_mode || !g_removeEnabled) return;
    u64 cls = 0;
    if (!mem_read(obj, &cls, 8) || cls != (u64)g_exe + O_MARKER_CLASS) return;
    for (int i = 0; i < g_nPending; i++) if (g_pending[i] == obj) return;
    if (g_nPending < MAX_PENDING) g_pending[g_nPending++] = obj;
    else InterlockedIncrement(&c_queueFull);
}

static void release_saved(void)
{
    for (int i = 0; i < g_nSaved; i++) ((void (*)(void *))(g_exe + O_RELEASE_HANDLE))(g_savedHandle[i]);
    g_nSaved = 0;
}

/* The game removes a marker (for example it is now too far away). If the mod has it in its list,
 * it is dropped: back on "Yes" only the markers the game still wants are registered again. */
static u64 (*f_removeOrig)(void *, void *, void *, void *);
__attribute__((noinline)) static u64 RemoveMarker(void *manager, void *key, void *c, void *d)
{
    u32 id;
    if (g_nSaved && GetCurrentThreadId() != g_ownThread && key && mem_read((u8 *)key + 8, &id, 4)) {
        EnterCriticalSection(&g_savedCs);
        for (int i = 0; i < g_nSaved; i++)
            if (g_savedId[i] == id && g_savedManager == manager) {
                ((void (*)(void *))(g_exe + O_RELEASE_HANDLE))(g_savedHandle[i]);
                g_nSaved--;
                g_savedHandle[i] = g_savedHandle[g_nSaved]; g_savedId[i] = g_savedId[g_nSaved];
                InterlockedIncrement(&c_markerOutOfRange);
                break;
            }
        LeaveCriticalSection(&g_savedCs);
    }
    return f_removeOrig(manager, key, c, d);
}

/* called by the game after the visible-marker loop; returns 1 if the marker held in r12 was removed */
static u32 AfterVisibleLoop(u8 *manager, u8 *r12)
{
    u32 removedR12 = 0;
    int n = g_nPending;
    g_nPending = 0;
    g_curManager = manager;
    InterlockedIncrement(&g_updatesAll);
    if (!g_mode) {
        if (g_nSaved) {
            EnterCriticalSection(&g_savedCs);
            if (g_savedManager == manager) {
                for (int i = 0; i < g_nSaved; i++) {
                    u8 key[16]; memset(key, 0, sizeof key);
                    memcpy(key + 8, &g_savedHandle[i], 8);
                    ((void (*)(void *, void *))(g_exe + O_ADD_MARKER))(manager, key);
                }
                InterlockedExchangeAdd(&c_markerBack, g_nSaved);
            } else InterlockedExchangeAdd(&c_markerDropped, g_nSaved);
            release_saved();
            LeaveCriticalSection(&g_savedCs);
        }
        return 0;
    }
    InterlockedIncrement(&g_updatesNoIcons);
    if (!g_removeEnabled) return 0;
    EnterCriticalSection(&g_savedCs);
    if (g_nSaved && g_savedManager != manager) { InterlockedExchangeAdd(&c_markerDropped, g_nSaved); release_saved(); }
    for (int i = 0; i < n; i++) {
        u8 *m = g_pending[i];
        u64 cls = 0, mgr = 0;
        u8 *handle = NULL;
        if (!mem_read(m, &cls, 8) || cls != (u64)g_exe + O_MARKER_CLASS || !mem_read(m + 8, &mgr, 8) || mgr != (u64)manager ||
            !mem_read(m + 0x20, &handle, 8) || !handle || handle == g_exe + O_EMPTY_HANDLE) { InterlockedIncrement(&c_markerSkipped); continue; }
        if (g_nSaved >= MAX_SAVED) { InterlockedIncrement(&c_savedFull); continue; }
        u32 tmp = 0;
        u32 *pid = ((u32 *(*)(void *, u32 *))(*(u64 *)(cls + 0x68)))(m, &tmp);
        if (!pid) { InterlockedIncrement(&c_markerSkipped); continue; }
        InterlockedIncrement64((volatile LONG64 *)(handle + 8));        /* our own reference */
        g_savedId[g_nSaved] = *pid;
        g_savedHandle[g_nSaved++] = handle; g_savedManager = manager;
        u8 key[16]; memset(key, 0, sizeof key);
        memcpy(key + 8, pid, 4);
        g_ownThread = GetCurrentThreadId();
        ((void (*)(void *, void *))(g_exe + O_REMOVE_MARKER))(manager, key);
        g_ownThread = 0;
        InterlockedIncrement(&c_markerRemoved);
        if (m == r12) removedR12 = 1;
    }
    LeaveCriticalSection(&g_savedCs);
    return removedR12;
}

static int hook_after_visible_loop(void)
{
    static const u8 orig[12] = { 0x44,0x8b,0xbd,0xb8,0x01,0x00,0x00, 0xbe,0xff,0x7f,0x00,0x00 };
    u8 *at = g_exe + O_AFTER_VISIBLE_LOOP, cur[12];
    if (!mem_read(at, cur, 12) || memcmp(cur, orig, 12)) return 0;
    u8 *m = alloc_near(0x200);
    if (!m) return 0;
    Code c = { m };
    /* save volatile registers and flags, align the stack */
    emit(&c, "50 51 52 41 50 41 51 41 52 41 53 9C 55 48 89 E5 48 83 E4 F0");
    emit(&c, "48 83 EC 60 F3 0F 7F 04 24 F3 0F 7F 4C 24 10 F3 0F 7F 54 24 20 F3 0F 7F 5C 24 30 F3 0F 7F 64 24 40 F3 0F 7F 6C 24 50"); /* xmm0-5 */
    emit(&c, "48 83 EC 20");
    emit(&c, "4C 89 E9 4C 89 E2 48 B8"); emit64(&c, (u64)AfterVisibleLoop);   /* rcx = r13 (manager), rdx = r12 */
    emit(&c, "FF D0 84 C0 74 03 45 31 E4");                                  /* marker in r12 removed: r12 = 0 */
    emit(&c, "48 83 C4 20 F3 0F 6F 04 24 F3 0F 6F 4C 24 10 F3 0F 6F 54 24 20 F3 0F 6F 5C 24 30 F3 0F 6F 64 24 40 F3 0F 6F 6C 24 50");
    emit(&c, "48 89 EC 5D 9D 41 5B 41 5A 41 59 41 58 5A 59 58");
    memcpy(c.p, orig, 12); c.p += 12;                                         /* original instructions */
    emit_jmp_abs(&c, (u64)at + 12);
    return write_jump(at, m, 12);
}

/* visible loop: may queue markers for removal; leaving loop: widget handling only */
static u32 MarkerVisible(u8 *obj, u32 result) { return MarkerCommon(obj, result, 1); }
static u32 MarkerLeaving(u8 *obj, u32 result) { return MarkerCommon(obj, result, 0); }

/* hooks "mov rax,[rX]; mov rcx,rX; call [rax+70h]; test al,al" (11 bytes) */
static int hook_marker_loop(u32 off, const u8 orig[11], u8 movRcx, void *fn)
{
    u8 *at = g_exe + off, cur[11];
    if (!mem_read(at, cur, 11) || memcmp(cur, orig, 11)) return 0;
    u8 *m = alloc_near(0x100);
    if (!m) return 0;
    Code c = { m };
    memcpy(c.p, orig, 9); c.p += 9;                 /* original call */
    emit(&c, "4C 89"); *c.p++ = movRcx;             /* mov rcx, rX */
    emit(&c, "0F B6 D0 48 83 EC 30 48 B8"); emit64(&c, (u64)fn);
    emit(&c, "FF D0 48 83 C4 30 84 C0");
    emit_jmp_abs(&c, (u64)at + 11);
    return write_jump(at, m, 11);
}

/* ======================================================================
 *  Main thread
 * ====================================================================== */
static int beams_no(void);
static u8 (*f_beamsRead)(void *);

/* looks for copies of the Compass Module in memory; returns how many were found (new ones in *added) */
static DWORD g_scanMs;                     /* time of the last memory scan */
static int scan_module_copies(int *added)
{
    int found = 0; *added = 0;
    ULONGLONG t0 = GetTickCount64();
    if (!g_modClass) return 0;
    MEMORY_BASIC_INFORMATION mbi, own;
    VirtualQuery(__builtin_frame_address(0), &own, sizeof own);           /* own stack region */
    for (u8 *p = (u8 *)0x10000; VirtualQuery(p, &mbi, sizeof mbi); p = (u8 *)mbi.BaseAddress + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || mbi.Type != MEM_PRIVATE || mbi.Protect != PAGE_READWRITE ||
            mbi.AllocationBase == own.AllocationBase || !mbi.RegionSize) continue;
        for (SIZE_T off = 0; off < mbi.RegionSize; off += 0xffe00) {
            u8 *base = (u8 *)mbi.BaseAddress + off;
            SIZE_T n = mbi.RegionSize - off, r = 0;
            if (n > 0x100000) n = 0x100000;
            if (!ReadProcessMemory(GetCurrentProcess(), base, g_scanBuf, n, &r) || r < 0x190) continue;
            for (SIZE_T k = 0; k + 0x190 <= r; k += 8) {
                u64 *q = (u64 *)(g_scanBuf + k);
                if (q[0] != g_modClass || q[0x30] != MODULE_MAGIC) continue;
                u32 v = (u32)q[0x31];
                if (v != 25 && v != 0) continue;
                u8 *mod = base + k;
                found++;
                EnterCriticalSection(&g_cs);
                int known = 0;
                for (int i = 0; i < g_nModules; i++) if (g_modAddr[i] == mod) known = 1;
                if (!known) { register_module(mod, mod + 0x188, 25); (*added)++; }
                LeaveCriticalSection(&g_cs);
            }
        }
    }
    g_scanMs = (DWORD)(GetTickCount64() - t0);
    return found;
}

/* option values, from the game settings (mask of hidden HUD elements and the beams byte) */
static const char *compass_name(u64 m)
{
    if ((m >> 14) & 1) return "No";                     /* element 14 hidden: no compass */
    return ((m >> 47) & 1) ? "No Icons" : "Yes";
}
static const char *panel_name(u64 m1, u64 m2)
{
    if (!((m2 >> (83 - 64)) & 1)) return "Yes";         /* element 83 visible: on the HUD */
    return ((m1 >> 58) & 1) ? "No" : "Map Only";
}
static const char *beams_name(u8 v) { return v == 0 ? "Limited" : v == 1 ? "Full" : v == 2 ? "Off" : "?"; }

/* reports what the game threads counted since the last report */
typedef struct { volatile LONG *c; LONG last; const char *what; } Count;
static void report(Count *c, int n, const char *title)
{
    char line[600]; int len = 0, any = 0;
    len = snprintf(line, sizeof line, "%s:", title);
    for (int i = 0; i < n; i++) {
        LONG v = *c[i].c, d = v - c[i].last;
        if (!d) continue;
        c[i].last = v;
        len += snprintf(line + len, sizeof line - len, "%s %s %ld", any ? "," : "", c[i].what, d);
        any = 1;
        if (len >= (int)sizeof line - 80) break;
    }
    if (any) L("%s", line);
}

/* which expansions are installed (their folders in the game folder) */
static void report_expansions(void)
{
    static const struct { const wchar_t *dir; const char *name; } x[3] = {
        { L"dlc_20", "Wrath of the Druids" }, { L"dlc_207", "The Siege of Paris" }, { L"dlc_148", "Dawn of Ragnarok" } };
    wchar_t p[MAX_PATH + 32];
    GetModuleFileNameW(NULL, p, MAX_PATH);
    wchar_t *e = wcsrchr(p, L'\\');
    if (!e) return;
    const char *st[3];
    for (int i = 0; i < 3; i++) {
        lstrcpyW(e + 1, x[i].dir);
        DWORD a = GetFileAttributesW(p);
        st[i] = (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) ? "found" : "not found";
    }
    L("Expansions: %s %s, %s %s, %s %s", x[0].name, st[0], x[1].name, st[1], x[2].name, st[2]);
}
static void (*g_startReport)(void);

static DWORD WINAPI MainThread(LPVOID x)
{
    (void)x;
    int prev = -1;
    int phase = 0;
    DWORD tApplied = 0;
    u64 lastS = 0, lastM1 = 0, lastM2 = 0; u8 lastBeams = 0xff; int haveOptions = 0;
    u8 *lastManager = NULL; int saves = 0;
    int normalLogged = 0;
    DWORD tCleanup = 0; int cleanupStep = 3;        /* repeated cleanup after "No Icons" or a new save */
    LONG lastUpdates = 0; int layersPending = 0; u8 *layersFor = NULL; DWORD layersScanMs = 0;
    DWORD tFast = GetTickCount(), tSlow = GetTickCount();
    LONG lastPrompt = -1, lastRestored = 0;
    Count fast[] = {
        { &c_widgetHidden, 0, "icons hidden" }, { &c_widgetShown, 0, "icons shown again" },
        { &c_markerRemoved, 0, "markers removed" }, { &c_markerBack, 0, "markers back" },
        { &c_markerOutOfRange, 0, "removed markers dropped (out of range)" },
        { &c_markerDropped, 0, "removed markers dropped (new compass)" },
        { &c_markerSkipped, 0, "markers not removed (not as expected)" },
        { &c_queueFull, 0, "markers not removed (queue full)" }, { &c_savedFull, 0, "markers not removed (list full)" },
        { &c_moduleZero, 0, "new compass modules started without icons" },
    };
    LONG lastMapPanel = 0;
    report_expansions();
    if (g_startReport) g_startReport();
    for (;;) {
        Sleep(150);
        if (f_beamsRead) beams_no();                /* Exploration Beams: back to "No" as soon as the settings are loaded */
        int op = option_no_icons();

        /* --- options: log the values when the settings appear and when they change --- */
        u64 sp = 0, m1 = 0, m2 = 0; u8 bv = 0xff;
        if (O_HUD_SETTINGS && mem_read(g_exe + O_HUD_SETTINGS, &sp, 8) && sp) {
            mem_read((u8 *)sp + 0x168, &m1, 8); mem_read((u8 *)sp + 0x170, &m2, 8); mem_read((u8 *)sp + BEAMS_BYTE, &bv, 1);
            if (!haveOptions || sp != lastS) {
                L("Game settings ready: Compass %s, Territory Panel %s, Exploration Beams %s",
                  compass_name(m1), panel_name(m1, m2), beams_name(bv));
                haveOptions = 1;
            } else {
                if (strcmp(compass_name(m1), compass_name(lastM1)))
                    L("Option Compass: %s -> %s", compass_name(lastM1), compass_name(m1));
                if (strcmp(panel_name(m1, m2), panel_name(lastM1, lastM2)))
                    L("Option Territory Panel: %s -> %s", panel_name(lastM1, lastM2), panel_name(m1, m2));
                if (bv != lastBeams && !(bv == 2 && c_beamsRestored != lastRestored))
                    L("Option Exploration Beams: %s -> %s", beams_name(lastBeams), beams_name(bv));
            }
            lastS = sp; lastM1 = m1; lastM2 = m2; lastBeams = bv;
        }
        if (c_beamsRestored != lastRestored) {
            L("Exploration Beams: Off restored after the game loaded its settings");
            lastRestored = c_beamsRestored;
        }
        if (c_promptShown != lastPrompt && c_promptShown >= 0) {
            L("Territory Panel: raven's Hide/Show panel prompt %s", c_promptShown ? "offered" : "not offered");
            lastPrompt = c_promptShown;
        }

        /* --- a new compass manager: a save was loaded --- */
        u8 *mgr = g_curManager;
        if (mgr && mgr != lastManager) {
            saves++;
            L("Compass: new compass (save loaded, %d this session)%s", saves, op ? ": No Icons cleanup" : "");
            if (op) { tCleanup = GetTickCount(); cleanupStep = 0; }
            if (layersPending && layersFor != mgr) layersPending = 0;   /* the old icons are gone */
            lastManager = mgr;
        }

        int changed = (prev != -1 && prev != op);
        prev = op;
        g_mode = (u8)op;

        /* switching to "No Icons": icon limit to 0 (below), remove live markers (remembering
         * them) and change the layers of the icons already on the compass (see below). Back on
         * "Yes", remembered markers are registered again (in AfterVisibleLoop). */
        /* the compass is running when its updates go on (not in the main menu nor while loading) */
        LONG upd = g_updatesAll;
        int running = upd != lastUpdates;
        lastUpdates = upd;

        /* The layers are only changed with the compass running and a save loaded, for 10 compass
         * updates (a fraction of a second). Never at the start of the game nor while a save is
         * loading: the game creates icons by copying the layers, and the icon limit 0 already
         * keeps new icons out of the compass. */
        if (g_applied != op) {
            if (op) {
                g_updatesNoIcons = 0; g_removeEnabled = 1;
                layersFor = mgr;                    /* with a save loaded: layers now, or when the compass runs again */
                layersPending = mgr != NULL;
                phase = 0;
                tCleanup = GetTickCount(); cleanupStep = 0;
            } else {
                if (phase == 1) { apply_layers(0); phase = 0; }
                g_removeEnabled = 0; layersPending = 0;
                cleanupStep = 3;
            }
            g_applied = op;
        }
        if (op && layersPending && running && mgr && phase == 0) {
            layersPending = 0;
            if (layersFor == mgr) {             /* same save as when the option changed */
                g_layersChanged = g_layersRestored = g_copiesRepaired = g_copiesNotRepaired = 0;
                ULONGLONG t0 = GetTickCount64();
                scan_layers();
                layersScanMs = (DWORD)(GetTickCount64() - t0);
                g_layerMark = g_nLayers;
                g_updatesNoIcons = 0;
                apply_layers(1);
                phase = 1; tApplied = GetTickCount();
            }
        }
        if (phase == 1 && (g_updatesNoIcons >= 10 || GetTickCount() - tApplied > 1000)) {
            apply_layers(0);
            g_layerMark = -1;
            phase = 0;
            L("Compass layers: %d changed for %ld compass updates, %d restored, %d copies repaired, %d copies not repaired, memory search %lu ms",
              g_layersChanged, (long)g_updatesNoIcons, g_layersRestored, g_copiesRepaired, g_copiesNotRepaired, (unsigned long)layersScanMs);
        }

        /* --- "No Icons": the cleanup is repeated 3 times (at once, after 1.5 s and after 4 s), so
         * copies of the compass and icons that were missed the first time (for example while the
         * game is still loading) are also handled --- */
        static const DWORD at[3] = { 0, 1500, 4000 };
        if (op && cleanupStep < 3 && GetTickCount() - tCleanup >= at[cleanupStep]) {
            int added = 0, found = scan_module_copies(&added);
            L("Compass No Icons cleanup %d of 3: %d compass modules found (%d new), memory search %lu ms",
              cleanupStep + 1, found, added, (unsigned long)g_scanMs);
            cleanupStep++;
        }
        if (changed && !op && g_modClass) {         /* back to "Yes": copies too, to restore their limit */
            int added = 0;
            scan_module_copies(&added);
        }

        /* icon limit of the Compass Module and its copies */
        EnterCriticalSection(&g_cs);
        for (int i = 0; i < g_nModules; i++) {
            if (!g_modLimit[i] && !find_limit(i)) continue;
            u8 b[12]; u64 q; u32 v;
            if (!mem_read(g_modLimit[i] - 8, b, 12)) { g_modLimit[i] = 0; continue; }
            memcpy(&q, b, 8); memcpy(&v, b + 8, 4);
            if (q != MODULE_MAGIC) { g_modLimit[i] = 0; continue; }
            u32 want = op ? 0 : g_modOrig[i];
            if (v == want) continue;
            if (v != (op ? g_modOrig[i] : 0)) { g_modLimit[i] = 0; continue; }   /* not our value */
            mem_write(g_modLimit[i], &want, 4);
        }
        LeaveCriticalSection(&g_cs);


        /* --- reports --- */
        if (!normalLogged && g_normalA9 >= 0) {
            L("Compass: normal widget value %d (%ld and %ld seen)", g_normalA9, (long)g_seenA9[0], (long)g_seenA9[1]);
            normalLogged = 1;
        }
        if (GetTickCount() - tFast >= 2000) { report(fast, sizeof fast / sizeof fast[0], "Compass"); tFast = GetTickCount(); }
        if (GetTickCount() - tSlow >= 60000) {          /* last minute: distinct beams and marks */
            LONG beams = seen_take(&g_seenBeams), marks = seen_take(&g_seenMarks), mp = c_mapPanelHidden - lastMapPanel;
            lastMapPanel += mp;
            if (beams || marks || mp)
                L("Last minute: %ld Exploration Beams hidden, %ld completed marks kept on the world map, Territory Panel hidden on the world map %ld times",
                  (long)beams, (long)marks, (long)mp);
            tSlow = GetTickCount();
        }
    }
    return 0;
}

/* ======================================================================
 *  Exploration Beams: No / Limited / All
 *  With "No" (value 2), destinations of categories 4-7 (Mysteries, Wealth, Artifacts,
 *  Chests) get no beam from viewpoints nor in the raven view. Everything else is unchanged.
 * ====================================================================== */
/* The game only keeps Limited / All between sessions, so "No" is also kept in bit 127 of the mask
 * of hidden HUD elements (the game saves the whole mask; no HUD element has that number). */
#define BEAMS_STORE          127
static void (*f_beamsWrite)(void *, u32);
static void *(*f_hudObject)(void);
static void (*f_hudWrite)(void *, u32, u32);       /* object, element, visible */
static int beams_stored(u64 s)
{
    u64 m = 0;
    return mem_read((u8 *)s + 0x170, &m, 8) && ((m >> (BEAMS_STORE - 64)) & 1);
}
static int beams_no(void)
{
    u64 s = 0; u8 v = 0;
    if (!mem_read(g_exe + O_SETTINGS, &s, 8) || !s || !mem_read((u8 *)s + BEAMS_BYTE, &v, 1)) return 0;
    if (v == 2) return 1;
    if (!beams_stored(s)) return 0;
    v = 2; mem_write((u8 *)s + BEAMS_BYTE, &v, 1);  /* after loading: back to "No" */
    InterlockedIncrement(&c_beamsRestored);
    return 1;
}
static u32 ReadBeams(void *a)
{
    if (!beams_no()) return f_beamsRead(a) & 0xff;
    u64 s = 0;                                      /* "No" with the stored bit lost (HUD preset applied): store it again */
    if (mem_read(g_exe + O_SETTINGS, &s, 8) && s && !beams_stored(s)) f_hudWrite(f_hudObject(), BEAMS_STORE, 0);
    return 2;
}
static void WriteBeams(void *a, u32 v)
{
    if (v > 2) v = 1;
    if (v == 2) { f_beamsWrite(a, 2); f_hudWrite(f_hudObject(), BEAMS_STORE, 0); }
    else        { f_hudWrite(f_hudObject(), BEAMS_STORE, 1); f_beamsWrite(a, v); }
}
static int hidden_category(void *dest)
{
    /* same as the game: icon handle at +0x90 ({pointer, flags}), category at +0x1f8 of the icon */
    u64 h = 0, p = 0, fl = 0; u32 c = 0;
    if (!dest || !mem_read((u8 *)dest + 0x90, &h, 8) || !h || !mem_read((void *)h, &p, 8) || !mem_read((u8 *)h + 8, &fl, 8)) return 0;
    if (!((fl >> 31) & 1) || !p || !mem_read((u8 *)p + 0x1f8, &c, 4)) return 0;
    return c >= 4 && c <= 7;
}
/* id of the object behind a game handle ({pointer, flags, id}) */
static u64 handle_id(u64 h)
{
    u64 id = 0;
    if (!h || !mem_read((u8 *)h + 0x10, &id, 8)) return 0;
    return id;
}
/* the captain's icon (UIIcon_NPC_Captain): enemies that carry an undiscovered wealth show it.
 * Icons on destinations are runtime copies: UIIconSettings.Original (+0x318) links to the game's icon. */
static int captain_icon(void *dest)
{
    u64 h = 0, p = 0, fl = 0, oh = 0;
    if (!dest || !mem_read((u8 *)dest + 0x90, &h, 8) || !h) return 0;
    if (handle_id(h) == CAPTAIN_ICON_ID) return 1;
    if (!mem_read((void *)h, &p, 8) || !mem_read((u8 *)h + 8, &fl, 8)) return 0;
    if (!((fl >> 31) & 1) || !p || !mem_read((u8 *)p + 0x318, &oh, 8)) return 0;
    return handle_id(oh) == CAPTAIN_ICON_ID;
}
/* destinations whose beam is hidden with "No" */
static int hidden_beam(void *dest) { return hidden_category(dest) || captain_icon(dest); }
static u64 (*f_ravenOrig)(void *, void *, void *, void *);   /* common check (filter, destination) */
static void *(*f_imageOrig)(void *, void *, void *, void *);
static u64 (*f_markerOrig)(void *, void *, void *, void *);
/* every raven filter (with or without the Exploration Beams condition) calls this check */
__attribute__((noinline)) static u64 RavenFilter(void *a, void *dest, void *c, void *d)
{
    if (beams_no() && hidden_beam(dest)) { seen_add(&g_seenBeams, dest); return 0; }
    return f_ravenOrig(a, dest, c, d);
}
/* the filter used for destinations carried by characters does not call the common check */
__attribute__((noinline)) static u64 RavenFilter2(void *a, void *dest, void *c, void *d)
{
    if (beams_no() && hidden_beam(dest)) { seen_add(&g_seenBeams, dest); return 0; }
    return f_markerOrig(a, dest, c, d);
}
__attribute__((noinline)) static void *DestImage(void *dest, void *b, void *c, void *d)
{
    if ((u8 *)__builtin_return_address(0) == g_exe + O_BEAM_CALLER && beams_no() && hidden_beam(dest)) {
        seen_add(&g_seenBeams, dest);
        return g_exe + O_EMPTY_IMAGE;
    }
    return f_imageOrig(dest, b, c, d);
}

/* indexed by the game's language id; NULL = language not shipped with the game (English is used) */
static const wchar_t *const g_noBeamsText[23] = {
    L"No Exploration Beams will be displayed in the raven\u2019s view or from a Viewpoint.",  /* 0: none -> English */
    L"No Exploration Beams will be displayed in the raven\u2019s view or from a Viewpoint.",  /* 1: English */
    L"Aucun faisceau d\u2019exploration connu et d\u00e9couvert ne sera affich\u00e9 ni en vue du corbeau ni depuis un point de vue.",  /* 2: French */
    L"I punti di osservazione e la vista del corvo non mostrano alcun indicatore luminoso di esplorazione.",  /* 3: Italian */
    L"Es werden keine Erkundungsstrahlen aus Rabensicht oder von einem Aussichtspunkt aus angezeigt.",  /* 4: German */
    L"No aparecer\u00e1 ning\u00fan haz de exploraci\u00f3n ni en la vista del cuervo ni desde las atalayas.",  /* 5: Spanish (Spain) */
    L"Ning\u00fan rayo de exploraci\u00f3n se muestra en la vista de cuervo ni desde una atalaya.",  /* 6: Spanish (Latin America) */
    NULL,  /* 7: Portuguese */
    L"Nenhum Ponto de Explora\u00e7\u00e3o aparecer\u00e1 nem na vis\u00e3o do corvo nem em um Ponto de Observa\u00e7\u00e3o.",  /* 8: Portuguese (Brazil) */
    NULL,  /* 9: Czech */
    NULL,  /* 10: Hungarian */
    NULL,  /* 11: Dutch */
    NULL,  /* 12: Danish */
    NULL,  /* 13: Norwegian */
    NULL,  /* 14: Swedish */
    NULL,  /* 15: Finnish */
    L"W punktach widokowych i z lotu kruka nie b\u0119d\u0105 widoczne \u017cadne promienie eksploracji.",  /* 16: Polish */
    L"\u041b\u0443\u0447\u0430\u043c\u0438 \u0438\u0441\u0441\u043b\u0435\u0434\u043e\u0432\u0430\u043d\u0438\u044f \u0432 \u0442\u043e\u0447\u043a\u0438 \u043e\u0431\u0437\u043e\u0440\u0430 \u0438\u043b\u0438 \u0432 \u0440\u0435\u0436\u0438\u043c\u0435 \u00ab\u0417\u0440\u0435\u043d\u0438\u0435 \u0432\u043e\u0440\u043e\u043d\u0430\u00bb \u043d\u0435 \u0431\u0443\u0434\u0443\u0442 \u043f\u043e\u0434\u0441\u0432\u0435\u0447\u0435\u043d\u044b \u043d\u0438\u043a\u0430\u043a\u0438\u0435 \u0442\u043e\u0447\u043a\u0438 \u043d\u0430\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u044f.",  /* 17: Russian */
    L"\u63a2\u7d22\u30d3\u30fc\u30e0\u306f\u30ab\u30e9\u30b9\u306e\u8996\u70b9\u307e\u305f\u306f\u30d3\u30e5\u30fc\u30dd\u30a4\u30f3\u30c8\u304b\u3089\u4e00\u5207\u8868\u793a\u3055\u308c\u306a\u3044",  /* 18: Japanese */
    L"\uc5b4\ub5a4 \ud0d0\ud5d8 \ube5b\uae30\ub465\ub3c4 \uae4c\ub9c8\uadc0\uc758 \ub208 \ub610\ub294 \ubdf0\ud3ec\uc778\ud2b8\uc5d0\uc11c \ud45c\uc2dc\ub418\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4.",  /* 19: Korean */
    L"\u4efb\u4f55\u63a2\u7d22\u5149\u675f\u90fd\u4e0d\u6703\u5728\u6e21\u9d09\u6216\u4fef\u77b0\u9ede\u7684\u8996\u89d2\u4e2d\u986f\u793a\u51fa\u4f86\u3002",  /* 20: Chinese (Traditional) */
    L"\u4ece\u4fef\u77b0\u70b9\u6216\u901a\u8fc7\u6e21\u9e26\u5e0c\u5b81\u89c2\u5bdf\u56db\u5468\u65f6\uff0c\u6240\u6709\u76ee\u7684\u5730\u90fd\u4e0d\u4f1a\u6709\u63a2\u7d22\u5149\u67f1\u3002",  /* 21: Chinese (Simplified) */
    L"\u0644\u0646 \u062a\u0638\u0647\u0631 \u0623\u064a \u0645\u0646 \u0623\u0634\u0639\u0629 \u0627\u0644\u0627\u0633\u062a\u0643\u0634\u0627\u0641 \u0641\u064a \u0645\u0646\u0638\u0648\u0631 \u0639\u064a\u0646 \u0627\u0644\u063a\u0631\u0627\u0628 \u0623\u0648 \u0639\u0628\u0631 \u0625\u0637\u0644\u0627\u0644\u0629 \u0646\u0642\u0637\u0629 \u0627\u0644\u0625\u0634\u0631\u0627\u0641.",  /* 22: Arabic */
};
/* Experienced Traveler (legend element for UIIcon_NPC_Intel): the game's own name for this NPC
 * (dialogue speaker name, text 0x2dfb47), written like the other legend entries of each language */
static const wchar_t *const g_travelerText[23] = {
    L"Experienced Traveler",                                   /* 0: none -> English */
    L"Experienced Traveler",                                   /* 1: English */
    L"Voyageur exp\u00e9riment\u00e9",                         /* 2: French */
    L"Viaggiatore esperto",                                    /* 3: Italian */
    L"Erfahrener Reisender",                                   /* 4: German */
    L"Viajero experimentado",                                  /* 5: Spanish (Spain) */
    L"Viajante experto",                                       /* 6: Spanish (Latin America) */
    NULL,                                                      /* 7: Portuguese */
    L"Viajante experiente",                                    /* 8: Portuguese (Brazil) */
    NULL, NULL, NULL, NULL, NULL, NULL, NULL,                  /* 9-15 */
    L"Do\u015bwiadczony podr\u00f3\u017cnik",                 /* 16: Polish */
    L"\u0411\u044b\u0432\u0430\u043b\u044b\u0439 \u043f\u0443\u0442\u0435\u0448\u0435\u0441\u0442\u0432\u0435\u043d\u043d\u0438\u043a", /* 17: Russian */
    L"\u719f\u7df4\u306e\u65c5\u4eba",                      /* 18: Japanese */
    L"\ub178\ub828\ud55c \uc5ec\ud589\uac00",              /* 19: Korean */
    L"\u8cc7\u6df1\u65c5\u4eba",                             /* 20: Chinese (Traditional) */
    L"\u8001\u7ec3\u65c5\u8005",                             /* 21: Chinese (Simplified) */
    L"\u0645\u0633\u0627\u0641\u0631 \u062e\u0628\u064a\u0631", /* 22: Arabic */
};
#ifdef STANDALONE
/* ======================================================================
 *  Exports forwarded to the system DLL (standalone form: version.dll)
 * ====================================================================== */
static const char *g_exportName[18] = {
    "GetFileVersionInfoA","GetFileVersionInfoByHandle","GetFileVersionInfoExA","GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA","GetFileVersionInfoSizeExA","GetFileVersionInfoSizeExW","GetFileVersionInfoSizeW",
    "GetFileVersionInfoW","VerFindFileA","VerFindFileW","VerInstallFileA","VerInstallFileW",
    "VerLanguageNameA","VerLanguageNameW","VerQueryValueA","VerQueryValueW","DirectInput8Create" };
static FARPROC g_real[18];
FARPROC ResolveReal(unsigned i)
{
    if (i >= 18) return NULL;
    if (g_real[i]) return g_real[i];
    char path[MAX_PATH + 32];
    UINT n = GetSystemDirectoryA(path, MAX_PATH);
    if (n == 0 || n >= 0xf0) return NULL;
    lstrcatA(path, i == 17 ? "\\dinput8.dll" : "\\version.dll");
    HMODULE m = LoadLibraryA(path);
    if (!m) return NULL;
    return g_real[i] = GetProcAddress(m, g_exportName[i]);
}
#endif

/* ======================================================================
 *  Setup (when the DLL is loaded)
 * ====================================================================== */
static int setup_option(void)
{
    u8 *f = g_exe + O_COMPASS_OPTION;
    u32 hdr[2]; u8 b0e; u64 fn[4];
    if (!mem_read(f, hdr, 8) || !mem_read(f + 0xe, &b0e, 1) || !mem_read(f + 0x18, fn, 32)) return 0;
    if (hdr[0] != 0x1c || hdr[1] != 0x9fbbb5d1 || b0e != 0 ||
        !in_code(fn[0]) || fn[1] != fn[0] || !in_code(fn[2]) || fn[3] != fn[2])
        return 0;
    f_writeOrig    = (void *)fn[2];
    f_readBit47    = (void *)(g_exe + O_READ_BIT47);
    f_writeCompass = (void *)(g_exe + O_WRITE_COMPASS);
    f_readOrig     = (void *)fn[0];
    DWORD v;
    if (!VirtualProtect(f, 0x38, PAGE_READWRITE, &v)) return 0;
    f[0xe] = 7;
    ((u64 *)(f + 0x18))[0] = (u64)ReadCompass;
    ((u64 *)(f + 0x18))[1] = (u64)ReadCompass;
    ((u64 *)(f + 0x18))[2] = (u64)WriteCompass;
    ((u64 *)(f + 0x18))[3] = (u64)WriteCompass;
    VirtualProtect(f, 0x38, v, &v);
    return 1;
}

/* Exploration Beams: the option becomes a 3-value option. The game's getter and setter read and
 * write the whole byte; ours also keep "No" in the stored bit */
static int setup_beams_option(void)
{
    u8 *f = g_exe + O_BEAMS_OPTION;
    u32 hdr[2]; u8 b0e; u64 fn[4];
    if (!mem_read(f, hdr, 8) || !mem_read(f + 0xe, &b0e, 1) || !mem_read(f + 0x18, fn, 32)) return 0;
    if (hdr[0] != 0x1c || hdr[1] != 0x8d0fb63f || b0e != 0 ||
        !in_code(fn[0]) || fn[1] != fn[0] || !in_code(fn[2]) || fn[3] != fn[2])
        return 0;
    /* the getter jumps to: mov rax,[settings]; movzx eax,byte [rax+146h] */
    u8 b[11];
    if (!mem_read((void *)fn[0], b, 5) || b[0] != 0xE9) return 0;
    u8 *get = (u8 *)fn[0] + 5 + *(int32_t *)(b + 1);
    if (!mem_read(get, b, 11) || b[0] != 0x48 || b[1] != 0x8B || b[2] != 0x05 ||
        get + 7 + *(int32_t *)(b + 3) != g_exe + O_SETTINGS || memcmp(b + 7, "\x0F\xB6\x80\x46", 4)) return 0;
    /* the game's own functions for the mask of hidden HUD elements, taken from the read and
     * write functions of element 58: call object; mov edx,3Ah; ...; jmp read / call write */
    u8 r[0x1a], w[0x3c];
    if (!mem_read(g_exe + O_READ_BIT58, r, sizeof r) || r[4] != 0xE8 || r[9] != 0xBA || r[10] != 0x3a || r[0x15] != 0xE9) return 0;
    if (!mem_read(g_exe + O_WRITE_BIT58, w, sizeof w) || memcmp(w + 0x2b, "\x44\x0F\xB6\xC3\xBA\x3A\x00\x00\x00\x48\x8B\xC8\xE8", 13)) return 0;
    u8 *obj = g_exe + O_READ_BIT58 + 9 + *(int32_t *)(r + 5);
    u8 *wr  = g_exe + O_WRITE_BIT58 + 0x3c + *(int32_t *)(w + 0x38);
    if (!in_code((u64)obj) || !in_code((u64)wr) || !mem_read(wr, b, 6) || memcmp(b, "\x40\x55\x48\x83\xEC\x40", 6)) return 0;
    f_beamsRead  = (void *)fn[0];
    f_beamsWrite = (void *)fn[2];
    f_hudObject  = (void *)obj;
    f_hudWrite   = (void *)wr;
    DWORD v;
    if (!VirtualProtect(f, 0x38, PAGE_READWRITE, &v)) return 0;
    f[0xe] = 7;
    ((u64 *)(f + 0x18))[0] = (u64)ReadBeams;
    ((u64 *)(f + 0x18))[1] = (u64)ReadBeams;
    ((u64 *)(f + 0x18))[2] = (u64)WriteBeams;
    ((u64 *)(f + 0x18))[3] = (u64)WriteBeams;
    VirtualProtect(f, 0x38, v, &v);
    return 1;
}

/* function entry hook: the first `copy` bytes (whole instructions, no relative addresses) are
 * copied to a trampoline */
static void *hook_entry(u32 rva, const u8 *orig, int n, int copy, void *detour)
{
    u8 *at = g_exe + rva, b[16];
    if (!mem_read(at, b, n) || memcmp(b, orig, n)) return NULL;
    u8 *m = alloc_near(0x40);
    if (!m) return NULL;
    Code c = { m };
    memcpy(c.p, at, copy); c.p += copy;
    emit_jmp_abs(&c, (u64)at + copy);
    u8 *j = c.p;
    emit_jmp_abs(&c, (u64)detour);
    if (!write_jump(at, j, 5)) return NULL;
    return m;
}

static int setup_beams_filters(void)
{
    static const u8 raven[11] = { 0x40,0x53, 0x48,0x83,0xEC,0x20, 0x48,0x89,0x74,0x24,0x30 };   /* push rbx; sub rsp,20h */
    static const u8 image[13] = { 0x48,0x89,0x74,0x24,0x18, 0x57, 0x48,0x83,0xEC,0x20, 0x48,0x8B,0x81 };
    u8 b[5];                                                            /* call image, at the beam caller */
    if (!mem_read(g_exe + O_BEAM_CALLER - 5, b, 5) || b[0] != 0xE8 || O_BEAM_CALLER + *(int32_t *)(b + 1) != O_DEST_IMAGE) return 0;
    if (!mem_read(g_exe + O_EMPTY_IMAGE, b, 1)) return 0;
    f_ravenOrig = hook_entry(O_RAVEN_CHECK, raven, 11, 6, (void *)RavenFilter);
    f_imageOrig = hook_entry(O_DEST_IMAGE, image, 13, 5, (void *)DestImage);
    static const u8 raven2[10] = { 0x40,0x53, 0x48,0x83,0xEC,0x20, 0x48,0x8B,0xD9, 0xE8 };   /* ...; call base check */
    f_markerOrig = hook_entry(O_RAVEN_CHECK2, raven2, 10, 6, (void *)RavenFilter2);
    return f_ravenOrig && f_imageOrig && f_markerOrig;
}

/* ======================================================================
 *  Completed marks on the world map
 *  When a legend element is disabled, the world map still shows the completed mark (X) of
 *  Wealth, Mysteries and Artifacts (exploration types 5, 4, 6) and Muspel embers. Only on
 *  the world map, only completed ones, only icons that have the game's completed image.
 * ====================================================================== */
static u64 (*f_legendOrig)(void *, void *, void *, void *);
static u32 (*f_explorationState)(void *);
/* object behind a game handle struct pointer ({pointer, flags}; valid if bit 31 of flags) */
static u64 handle_obj(u64 h)
{
    u64 p = 0, fl = 0;
    if (!h || !mem_read((void *)h, &p, 8) || !mem_read((u8 *)h + 8, &fl, 8)) return 0;
    return ((fl >> 31) & 1) ? p : 0;
}
static int keep_completed(void *mapIcon)
{
    u64 h = 0, dest, icon, ih = 0, oh = 0, ch = 0; u32 et = 0, ts = 0;
    if (!mapIcon || !mem_read((u8 *)mapIcon + 8, &h, 8) || !(dest = handle_obj(h))) return 0;
    if (!mem_read((u8 *)dest + 0x90, &ih, 8) || !(icon = handle_obj(ih))) return 0;
    if (!mem_read((u8 *)icon + 0x1f8, &et, 4) || !mem_read((u8 *)icon + 0x1fc, &ts, 4)) return 0;
    mem_read((u8 *)icon + 0x318, &oh, 8);
    u64 id = handle_id(ih), orig = handle_id(oh);
    int muspel = id == MUSPEL_ICON_ID || orig == MUSPEL_ICON_ID;
    if (ts != 2 || !((et >= 4 && et <= 6) || muspel)) return 0;
    if (!mem_read((u8 *)icon + 0xf8, &ch, 8)) return 0;
    int hasImage = handle_obj(ch) != 0;
    u32 st = f_explorationState((void *)dest);
    int keep = st == 7 && hasImage;
    return keep;
}
__attribute__((noinline)) static u64 LegendFilter(void *mapIcon, void *list, void *c, void *d)
{
    if (keep_completed(mapIcon)) {
        seen_add(&g_seenMarks, mapIcon);
        u64 empty[2] = { 0, 0 };            /* empty list: the game leaves the icon visible */
        return f_legendOrig(mapIcon, empty, c, d);
    }
    return f_legendOrig(mapIcon, list, c, d);
}
static int setup_completed_marks(void)
{
    static const u8 filter[10] = { 0x40,0x53, 0x48,0x83,0xEC,0x20, 0x4C,0x8B,0x41,0x18 };
    static const u8 state[10] = { 0x48,0x89,0x5C,0x24,0x10, 0x57, 0x48,0x83,0xEC,0x20 };
    u8 b[10];
    if (!mem_read(g_exe + O_EXPLORATION_STATE, b, 10) || memcmp(b, state, 10)) return 0;
    f_explorationState = (void *)(g_exe + O_EXPLORATION_STATE);
    f_legendOrig = hook_entry(O_LEGEND_FILTER, filter, 10, 6, (void *)LegendFilter);
    return f_legendOrig != NULL;
}

static int setup_module(void)
{
    u8 *at = g_exe + O_COMPASS_LOAD, b[5];
    if (!mem_read(at, b, 5) || b[0] != 0xE9) return 0;
    u64 target = (u64)at + 5 + *(int32_t *)(b + 1);
    u8 *m = alloc_near(0x1000);
    if (!m) return 0;
    Code c = { m };
    emit(&c, "53 48 83 EC 50 48 89 CB 48 89 54 24 28 4C 89 44 24 30 4C 89 4C 24 38 48 B8"); emit64(&c, (u64)ModuleBefore);
    emit(&c, "FF D0 48 89 D9 48 8B 54 24 28 4C 8B 44 24 30 4C 8B 4C 24 38 48 B8"); emit64(&c, target);
    emit(&c, "FF D0 48 89 44 24 40 48 89 D9 48 B8"); emit64(&c, (u64)ModuleAfter);
    emit(&c, "FF D0 48 8B 44 24 40 48 83 C4 50 5B C3");
    return write_jump(at, m, 5);
}

static int setup_markers(void)
{
    static const u8 vis[11] = { 0x49,0x8b,0x07,0x49,0x8b,0xcf,0xff,0x50,0x70,0x84,0xc0 };
    static const u8 lea[11] = { 0x49,0x8b,0x06,0x49,0x8b,0xce,0xff,0x50,0x70,0x84,0xc0 };
    int a = hook_marker_loop(O_VISIBLE_LOOP, vis, 0xf9, (void *)MarkerVisible);
    int b = hook_marker_loop(O_LEAVING_LOOP, lea, 0xf1, (void *)MarkerLeaving);
    int c = hook_after_visible_loop();
    static const u8 rm[10] = { 0x48,0x89,0x5C,0x24,0x08, 0x48,0x89,0x6C,0x24,0x10 };
    f_removeOrig = hook_entry(O_REMOVE_MARKER, rm, 10, 5, (void *)RemoveMarker);
    return a && b && c && f_removeOrig;
}

static int setup_layers(void)
{
    u8 *at = g_exe + O_LAYER_CTOR, b[7];                                /* lea rax,[class] */
    if (!mem_read(at, b, 7) || b[0] != 0x48 || b[1] != 0x8d || b[2] != 0x05 || at + 7 + *(int32_t *)(b + 3) != g_exe + O_LAYER_CLASS) return 0;
    u8 *m = alloc_near(0x100);
    if (!m) return 0;
    Code c = { m };
    emit(&c, "51 52 41 50 41 51 48 83 EC 28 48 B8"); emit64(&c, (u64)LayerCreated);
    emit(&c, "FF D0 48 83 C4 28 41 59 41 58 5A 59 48 B8"); emit64(&c, (u64)g_exe + O_LAYER_CLASS);
    emit_jmp_abs(&c, (u64)at + 7);
    return write_jump(at, m, 7);
}

static int setup_panel_option(void)
{
    u8 *f = g_exe + O_PANEL_OPTION;
    u32 hdr[2]; u8 b0e; u64 fn[4];
    if (!mem_read(f, hdr, 8) || !mem_read(f + 0xe, &b0e, 1) || !mem_read(f + 0x18, fn, 32)) return 0;
    if (hdr[0] != 0x1c || hdr[1] != 0xe91d393c || b0e != 0 ||
        !in_code(fn[0]) || fn[1] != fn[0] || !in_code(fn[2]) || fn[3] != fn[2])
        return 0;
    static const u8 r58[4] = { 0x48,0x83,0xEC,0x28 };              /* sub rsp,28h; call settings */
    static const u8 w58[5] = { 0x48,0x89,0x5C,0x24,0x08 };
    u8 b[9];
    if (!mem_read(g_exe + O_READ_BIT58, b, 9) || memcmp(b, r58, 4) || b[4] != 0xE8) return 0;
    if (!mem_read(g_exe + O_WRITE_BIT58, b, 5) || memcmp(b, w58, 5)) return 0;
    u32 id58 = 0, id58w = 0;
    if (!mem_read(g_exe + O_READ_BIT58 + 0xa, &id58, 4) || id58 != 0x3a ||
        !mem_read(g_exe + O_WRITE_BIT58 + 0x16, &id58w, 4) || id58w != 0x3a) return 0;
    u8 bind[11];                                                    /* call; mov rbx,[rsp+38h] */
    if (!mem_read(g_exe + O_BINDING_READ - 5, bind, 11) || bind[0] != 0xE8 ||
        memcmp(bind + 5, "\x48\x8B\x5C\x24\x38\x48", 6)) return 0;
    f_panelRead  = (void *)fn[0];
    f_panelWrite = (void *)fn[2];
    f_readBit58  = (void *)(g_exe + O_READ_BIT58);
    f_writeBit58 = (void *)(g_exe + O_WRITE_BIT58);
    DWORD v;
    if (!VirtualProtect(f, 0x38, PAGE_READWRITE, &v)) return 0;
    f[0xe] = 7;                                                     /* 3-value option */
    ((u64 *)(f + 0x18))[0] = (u64)ReadPanelOpt;
    ((u64 *)(f + 0x18))[1] = (u64)ReadPanelOpt;
    ((u64 *)(f + 0x18))[2] = (u64)WritePanel;
    ((u64 *)(f + 0x18))[3] = (u64)WritePanel;
    VirtualProtect(f, 0x38, v, &v);
    return 1;
}

/* world map: with "No" (element 58 hidden) the new territory is released and the empty handle
 * (rbp in that function) is stored instead */
static int setup_map_panel(void)
{
    static const u8 orig[12] = { 0x48,0x8B,0xD8, 0x48,0x3B,0x87,0x30,0x05,0x00,0x00, 0x74,0x2D };
    static const u8 rbpEmpty[3] = { 0x48,0x8D,0x2D };               /* lea rbp,[empty handle] */
    static const u8 note[5] = { 0xBA,0x03,0xD5,0xEB,0xF6 };         /* mov edx,0xf6ebd503 */
    u8 *at = g_exe + O_MAP_TERRITORY, b[12];
    if (!mem_read(at, b, 12) || memcmp(b, orig, 12)) return 0;
    if (!mem_read(g_exe + O_MAP_EMPTY_LEA, b, 7) || memcmp(b, rbpEmpty, 3) ||
        O_MAP_EMPTY_LEA + 7 + *(int32_t *)(b + 3) != O_EMPTY_HANDLE) return 0;
    if (!mem_read(g_exe + O_MAP_NOTIFY, b, 5) || memcmp(b, note, 5)) return 0;
    if (!mem_read(g_exe + O_MAP_RELEASE_CALL, b, 5) || b[0] != 0xE8 || O_MAP_RELEASE_CALL + 5 + *(int32_t *)(b + 1) != O_RELEASE_HANDLE) return 0;
    u8 *m = alloc_near(0x100);
    if (!m) return 0;
    Code c = { m };
    emit(&c, "51 48 B9"); emit64(&c, (u64)g_exe + O_HUD_SETTINGS);  /* push rcx; mov rcx,&settings */
    emit(&c, "48 8B 09 48 85 C9 74 35");                             /* mov rcx,[rcx]; test; jz L1 */
    emit(&c, "48 0F BA A1 68 01 00 00 3A 73 2A");                    /* bt [rcx+168h],58; jnc L1 */
    emit(&c, "59");                                                  /* pop rcx */
    emit(&c, "48 89 C1 48 83 EC 20 48 B8"); emit64(&c, (u64)g_exe + O_RELEASE_HANDLE);
    emit(&c, "FF D0 48 83 C4 20");                                   /* release the new territory */
    emit(&c, "48 B8"); emit64(&c, (u64)&c_mapPanelHidden); emit(&c, "F0 FF 00");   /* lock inc [counter] */
    emit(&c, "48 89 E8 EB 01");                                      /* mov rax,rbp (empty); jmp L2 */
    emit(&c, "59");                                                  /* L1: pop rcx */
    emit(&c, "48 8B D8 48 3B 87 30 05 00 00");                       /* L2: original code */
    emit_jmp_abs(&c, (u64)at + 10);                                  /* back to the je in the game */
    return write_jump(at, m, 10);
}

/* ======================================================================
 *  Shared resources: from the core (manager form) or from dmshared.c (standalone form)
 * ====================================================================== */
#ifndef STANDALONE
static const DMApi *g_api;
#endif
static int Claim(int kind, u64 first, u32 count)
{
#ifdef STANDALONE
    char why[200];
    int r = dms_claim("BetterExploration", kind, first, count, why, sizeof why);
    if (!r) L("Refused: %s", why);
    return r;
#else
    return g_api->claim(g_api->log_ctx, kind, first, count);       /* the core logs a refusal */
#endif
}
/* the new texts, two ranges of two numbers: table[language * 2 + i]; an empty row = English */
static const wchar_t *g_optionTexts[DM_LANGS * 2];                 /* "No Icons", "Map Only" */
static const wchar_t *g_otherTexts[DM_LANGS * 2];                  /* "Off" beams description, Experienced Traveler */
static int setup_texts(void)
{
    for (int i = 0; i < DM_LANGS; i++) {
        g_optionTexts[i * 2] = g_noIconsText[i];  g_optionTexts[i * 2 + 1] = g_mapOnlyText[i];
        g_otherTexts[i * 2]  = g_noBeamsText[i];  g_otherTexts[i * 2 + 1]  = g_travelerText[i];
    }
#ifdef STANDALONE
    char why[200];
    int r = dms_add_texts("BetterExploration", TEXT_ID_NO_ICONS, 2, g_optionTexts, why, sizeof why) &&
            dms_add_texts("BetterExploration", TEXT_ID_NO_BEAMS, 2, g_otherTexts, why, sizeof why) &&
            dms_texts_find(dm_find_sigs, why, sizeof why) && dms_texts_start(why, sizeof why);
    if (!r) L("New game texts: %s", why);
    return r;
#else
    int a = g_api->add_texts(g_api->log_ctx, TEXT_ID_NO_ICONS, 2, g_optionTexts);
    int b = g_api->add_texts(g_api->log_ctx, TEXT_ID_NO_BEAMS, 2, g_otherTexts);
    return a && b;
#endif
}

/* ======================================================================
 *  Start: find the game code, then set up every part
 * ====================================================================== */
/* parts the player can choose in the manager (all in the standalone form) */
#define P_COMPASS 1
#define P_PANEL   2
#define P_LEGEND  4
#define P_BEAMS   8
#define P_ANY     0xffffffffu
typedef struct { const char *name; int (*setup)(void); unsigned part; int need[10]; } Part;
#define END -1
static int setup_map_panel_if_panel(void);
static int g_panelOk;
static const Part g_parts[] = {
    { "Compass option",          setup_option,          P_COMPASS, { S_COMPASS_OPTION, S_READ_BIT47, S_WRITE_COMPASS, END } },
    { "Option texts",            setup_texts,           P_ANY, { END } },
    { "Territory Panel option",  setup_panel_option,    P_PANEL, { S_PANEL_OPTION, S_READ_BIT58, S_WRITE_BIT58, S_BINDING_READ, END } },
    { "Territory Panel on map",  setup_map_panel_if_panel, P_PANEL, { S_MAP_TERRITORY, S_MAP_EMPTY_LEA, S_MAP_NOTIFY, S_MAP_RELEASE_CALL,
                                                          S_RELEASE_HANDLE, S_HUD_SETTINGS, S_LAYER_CLASS, END } },
    { "Compass module",          setup_module,          P_COMPASS, { S_COMPASS_LOAD, END } },
    { "Compass markers",         setup_markers,         P_COMPASS, { S_VISIBLE_LOOP, S_LEAVING_LOOP, S_AFTER_VISIBLE_LOOP, S_HIDE_WIDGET,
                                                          S_NOTIFY_CHANGE, S_MARKER_CLASS, S_REMOVE_MARKER, S_ADD_MARKER,
                                                          S_RELEASE_HANDLE, END } },
    { "Compass layers",          setup_layers,          P_COMPASS, { S_LAYER_CTOR, S_LAYER_CLASS, END } },
    { "Exploration Beams option", setup_beams_option,   P_BEAMS, { S_BEAMS_OPTION, S_HUD_SETTINGS, S_READ_BIT58, S_WRITE_BIT58, END } },
    { "Exploration Beams filters", setup_beams_filters, P_BEAMS, { S_RAVEN_CHECK, S_RAVEN_CHECK2, S_DEST_IMAGE, S_BEAM_CALLER,
                                                          S_EMPTY_IMAGE, S_HUD_SETTINGS, END } },
    { "Completed marks on map",  setup_completed_marks, P_LEGEND, { S_LEGEND_FILTER, S_EXPLORATION_STATE, END } },
};
#define NPARTS ((int)(sizeof g_parts / sizeof g_parts[0]))
static int setup_map_panel_if_panel(void) { return g_panelOk ? setup_map_panel() : 0; }

/* claims what each chosen part uses; returns the parts that must stay off */
static unsigned claim_resources(unsigned parts)
{
    unsigned off = 0;
    /* Compass: its option and HUD element 47 */
    if ((parts & P_COMPASS) && !(Claim(DM_RES_OPTION, 0x9fbbb5d1u, 1) && Claim(DM_RES_HUD, 47, 1))) off |= P_COMPASS;
    /* Territory Panel: its option and HUD element 58 */
    if ((parts & P_PANEL) && !(Claim(DM_RES_OPTION, 0xe91d393cu, 1) && Claim(DM_RES_HUD, 58, 1))) off |= P_PANEL;
    /* Legend: three new categories and the Experienced Traveler element */
    if ((parts & P_LEGEND) && !(Claim(DM_RES_OBJECT, 0x1d3cdb66b03ULL, 3) && Claim(DM_RES_OBJECT, 0x1d3cdb66b3aULL, 1))) off |= P_LEGEND;
    /* Exploration Beams: its option, HUD element 127 and the new element of the Gameplay page */
    if ((parts & P_BEAMS) && !(Claim(DM_RES_OPTION, 0x8d0fb63fu, 1) && Claim(DM_RES_HUD, BEAMS_STORE, 1) &&
                               Claim(DM_RES_OBJECT, 0x1e72331ba11ULL, 1))) off |= P_BEAMS;
    return off;
}

static int be_start(DM_FindSigsFn find, LogFn log, void *ctx, unsigned parts)
{
    g_exe = DM_EXE();
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(g_exe + ((IMAGE_DOS_HEADER *)g_exe)->e_lfanew);
    g_exeEnd = g_exe + nt->OptionalHeader.SizeOfImage;
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    g_codeEnd = g_exe;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (sh[i].Characteristics & IMAGE_SCN_CNT_CODE) { g_codeEnd = g_exe + sh[i].VirtualAddress + sh[i].Misc.VirtualSize; break; }

    InitializeCriticalSection(&g_logCs);
    InitializeCriticalSection(&g_savedCs);
    g_logFn = log; g_logCtx = ctx;
    static uint8_t why[S_COUNT];
    int found = find(g_sigs, S_COUNT, g_off, why);
    L("Better Exploration %s: %d of %d signatures found", MOD_VERSION, found, S_COUNT);
    for (int i = 0; i < S_COUNT; i++)
        if (why[i]) L("  signature %s: %s", g_sigs[i].name, why[i] == 1 ? "not found" : why[i] == 2 ? "found more than once" : "invalid");

    InitializeCriticalSection(&g_cs);
    int ok = 0;
    unsigned refused = claim_resources(parts);
    for (int i = 0; i < NPARTS; i++) {
        const Part *pt = &g_parts[i];
        if (!(pt->part & parts)) { L("%-26s off (not chosen)", pt->name); continue; }
        if (pt->part != P_ANY && (pt->part & refused)) { L("%-26s off (used by another mod)", pt->name); continue; }
        int missing = -1;
        for (int k = 0; pt->need[k] != END; k++) if (!g_off[pt->need[k]]) { missing = pt->need[k]; break; }
        int r = 0;
        if (missing < 0) r = pt->setup();
        if (pt->setup == setup_panel_option) g_panelOk = r;
        if (r) ok++;
        if (missing >= 0) L("%-26s off (signature %s missing)", pt->name, g_sigs[missing].name);
        else L("%-26s %s", pt->name, r ? "on" : "off (game code is not as expected)");
    }
    L("%d of %d parts on", ok, NPARTS);
    CreateThread(NULL, 0, MainThread, NULL, 0, NULL);
    return ok;
}

#ifdef STANDALONE
/* ---------- standalone form: this file is the game's version.dll ---------- */
#include "dmlog.h"
static DMLog g_log;

/* the changed game data that the installer added to each forge (64-byte "VHMODTR1" tags) */
static void report_forge(const wchar_t *rel, const char *label)
{
    static const struct { u32 crc; const char *name; } known[] = {
        { 0x0e067724, "Interface options page" }, { 0xf917c28b, "map legend" }, { 0xe67a6059, "world map interface" },
        { 0x2b9972b8, "legend of Wrath of the Druids" }, { 0xe7b11475, "legend of The Siege of Paris" },
        { 0xb1307774, "legend of Dawn of Ragnarok" }, { 0x3c76fda3, "icons of Dawn of Ragnarok" },
        { 0x47547f11, "Gameplay options page" } };
    wchar_t p[MAX_PATH + 64];
    GetModuleFileNameW(NULL, p, MAX_PATH);
    wchar_t *e = wcsrchr(p, L'\\');
    if (!e) return;
    lstrcpyW(e + 1, rel);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { L("Game data: %s not found", label); return; }
    LARGE_INTEGER sz; GetFileSizeEx(h, &sz);
    int64_t end = sz.QuadPart; int n = 0;
    char line[600]; int len = snprintf(line, sizeof line, "Game data: %s:", label);
    for (int k = 0; k < 16 && end >= 64; k++) {
        u8 t[64]; DWORD r = 0; LARGE_INTEGER at; at.QuadPart = end - 64;
        if (!SetFilePointerEx(h, at, NULL, FILE_BEGIN) || !ReadFile(h, t, 64, &r, NULL) || r != 64 || memcmp(t, "VHMODTR1", 8)) break;
        u32 elen, crc; int64_t pos; u64 fid;
        memcpy(&elen, t + 12, 4); memcpy(&pos, t + 16, 8); memcpy(&fid, t + 40, 8); memcpy(&crc, t + 52, 4);
        if (pos + elen != end - 64) break;
        const char *nm = NULL;
        for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++) if (known[i].crc == crc) nm = known[i].name;
        if (nm) len += snprintf(line + len, sizeof line - len, "%s %s (%llx)", n ? "," : "", nm, (unsigned long long)fid);
        else    len += snprintf(line + len, sizeof line - len, "%s other changed entry %llx (crc %08x)", n ? "," : "", (unsigned long long)fid, crc);
        n++; end = pos;
        if (len > (int)sizeof line - 120) break;
    }
    CloseHandle(h);
    if (!n) snprintf(line + len, sizeof line - len, " no changed entries (the mod data is not installed)");
    L("%s", line);
}
static void standalone_report(void)
{
    report_forge(L"DataPC_patch_01.forge", "DataPC_patch_01.forge");
    report_forge(L"dlc_20\\DataPC_20_dlc.forge", "dlc_20\\DataPC_20_dlc.forge");
    report_forge(L"DataPC_207_dlc_patch_01.forge", "DataPC_207_dlc_patch_01.forge");
    report_forge(L"dlc_148\\DataPC_148_dlc.forge", "dlc_148\\DataPC_148_dlc.forge");
}
static void standalone_log(void *ctx, const char *fmt, ...)
{
    (void)ctx;
    char b[900]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    dm_log(&g_log, "%s", b);
}
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    wchar_t *name = wcsrchr(exe, L'\\');
    if (!name || _wcsnicmp(name + 1, L"ACValhalla", 10) != 0) return TRUE;
    name[0] = 0;                                    /* the game folder */
    dm_log_open(&g_log, exe, L"BetterExploration");
    dm_log(&g_log, "Better Exploration %s (standalone version.dll)", MOD_VERSION);
    dm_log_game(&g_log);
    g_startReport = standalone_report;
    be_start(dm_find_sigs, standalone_log, NULL, P_ANY);
    return TRUE;
}
#else
/* ---------- with the DesorusMods core ---------- */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(inst);
    return TRUE;
}
__declspec(dllexport) int DesorusMods_ModInit(const DMApi *api)
{
    if (!api || !api->find_sigs || !api->log) return 0;
    if (api->version < 3) { api->log(api->log_ctx, "Better Exploration %s needs the DesorusMods core version 3 or later", MOD_VERSION); return 0; }
    g_api = api;
    return be_start(api->find_sigs, api->log, api->log_ctx, api->parts);
}
#endif
