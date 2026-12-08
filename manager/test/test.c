/* Test of Better Exploration against the real game executable, without running the game:
 * ACValhalla.exe is mapped as an image (no code of it runs except the text hook jump) and the mod's
 * start-up is checked the way the DesorusMods core does it: signatures, parts, claims and texts.
 * With -DWITH_BM, Better Movement is loaded too, after it, with the same core services.
 * Build and run: sh run_test.sh <ACValhalla.exe> [Better Movement source folder] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned char *g_testExe;
unsigned char *TestExe(void) { return g_testExe; }
#define DM_EXE() TestExe()
#include "../common/sigscan.c"
#include "../common/hook.c"
#include "../common/dmshared.c"
#define CreateThread(a, b, c, d, e, f) ((HANDLE)0)          /* no mod thread in the test */
#define DllMain BE_DllMain
#define DesorusMods_ModInit BE_ModInit
#define in_code be_in_code                             /* dmshared.c has its own */
#include "../mod/better_exploration.c"
#undef DesorusMods_ModInit
#ifdef WITH_BM
int BM_ModInit(const DMApi *api);
#endif

static int g_fail, g_ok;
static void Check(int good, const char *what, ...)
{
    char b[400]; va_list a; va_start(a, what); vsnprintf(b, sizeof b, what, a); va_end(a);
    printf("%s %s\n", good ? "ok  " : "FAIL", b);
    if (good) g_ok++; else g_fail++;
}
static int g_refusals, g_offLines;
static char g_last[900];
static void TestLog(void *ctx, const char *fmt, ...)
{
    va_list a; va_start(a, fmt); vsnprintf(g_last, sizeof g_last, fmt, a); va_end(a);
    printf("     %s: %s\n", (const char *)ctx, g_last);
    if (strstr(g_last, " off (") && !strstr(g_last, "off (not chosen)")) g_offLines++;
}
/* the core's services, as in desorusmods.c */
static int AddT(void *ctx, uint32_t first, uint32_t count, const wchar_t *const *table)
{
    char why[200]; int r = dms_add_texts(ctx, first, count, table, why, sizeof why);
    if (!r) { g_refusals++; printf("     %s: refused: %s\n", (char *)ctx, why); }
    return r;
}
static void *TakeO(void *ctx, uint32_t hash, void *get, void *set)
{
    char why[200]; void *r = dms_take_option(ctx, hash, get, set, dm_find_sigs, why, sizeof why);
    if (!r) { g_refusals++; printf("     %s: refused: %s\n", (char *)ctx, why); }
    return r;
}
static int ClaimT(void *ctx, int kind, uint64_t first, uint32_t count)
{
    char why[200]; int r = dms_claim(ctx, kind, first, count, why, sizeof why);
    if (!r) { g_refusals++; printf("     %s: refused: %s\n", (char *)ctx, why); }
    return r;
}
static const wchar_t *g_assigned;
static void FakeAssign(void *dst, const wchar_t **s) { (void)dst; g_assigned = *s; }

int main(int argc, char **argv)
{
    if (argc < 3) { printf("usage: test <ACValhalla.exe> <parts of the mod>\n"); return 2; }
    unsigned parts = strtoul(argv[2], NULL, 0);
    wchar_t w[MAX_PATH]; MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, w, MAX_PATH);
    g_testExe = (unsigned char *)LoadLibraryExW(w, NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!g_testExe) { printf("cannot map %s (%lu)\n", argv[1], GetLastError()); return 2; }

    /* the core finds the text functions before any mod starts */
    char why[200];
    Check(dms_texts_find(dm_find_sigs, why, sizeof why), "text functions found by the core");

    /* a core older than version 3 is refused */
    DMApi be = { DM_API_VERSION, dm_find_sigs, TestLog, "BetterExploration", parts, AddT, TakeO, ClaimT };
    DMApi old = be; old.version = 2;
    Check(!BE_ModInit(&old) && strstr(g_last, "version 3"), "core version 2: the mod does not start");

    /* Better Exploration */
    int on = BE_ModInit(&be), chosen = 0;
    for (int i = 0; i < NPARTS; i++) chosen += (g_parts[i].part & parts) != 0;
    int found = 0;
    for (int i = 0; i < S_COUNT; i++) found += g_off[i] != 0;
    Check(found == S_COUNT, "signatures: %d of %d found", found, S_COUNT);
    Check(on == chosen && !g_offLines && !g_refusals, "parts %u: %d of %d chosen parts on, no refusal", parts, on, chosen);
#ifdef WITH_BM
    DMApi bm = { DM_API_VERSION, dm_find_sigs, TestLog, "BetterMovement", 0xffffffffu, AddT, TakeO, ClaimT };
    Check(BM_ModInit(&bm) == 1 && !g_offLines && !g_refusals, "Better Movement after it: every part on, no refusal");
#endif

    /* claims: nobody else gets what the mod uses */
    Check(!ClaimT("Other", DM_RES_TEXT, 0x7c0de1, 1) && !ClaimT("Other", DM_RES_TEXT, 0x7c0de7, 1), "text numbers are taken");
    if (parts & P_COMPASS) Check(!ClaimT("Other", DM_RES_OPTION, 0x9fbbb5d1u, 1) && !ClaimT("Other", DM_RES_HUD, 47, 1), "Compass option and HUD element 47 are taken");
    if (parts & P_PANEL) Check(!ClaimT("Other", DM_RES_OPTION, 0xe91d393cu, 1) && !ClaimT("Other", DM_RES_HUD, 58, 1), "Territory Panel option and HUD element 58 are taken");
    if (parts & P_BEAMS) Check(!ClaimT("Other", DM_RES_HUD, 127, 1) && !ClaimT("Other", DM_RES_OBJECT, 0x1e72331ba11ULL, 1), "HUD element 127 and the Gameplay element are taken");
    if (parts & P_LEGEND) Check(!ClaimT("Other", DM_RES_OBJECT, 0x1d3cdb66b05ULL, 1) && !ClaimT("Other", DM_RES_OBJECT, 0x1d3cdb66b3aULL, 1), "legend object ids are taken");
    Check(ClaimT("Other", DM_RES_HUD, 59, 1) && !ClaimT("Other", 5, 1, 1), "free HUD element accepted, unknown kind refused");

    /* texts: one hook for every mod */
    Check(dms_texts_start(why, sizeof why), "text hook");
    g_assign = FakeAssign;
    static volatile uint32_t lang;
    g_language = &lang;
    int (*get)(void *, uint32_t, void *, int) = (void *)g_getText;
    static const int langs[14] = { 1, 2, 3, 4, 5, 6, 8, 16, 17, 18, 19, 20, 21, 22 };
    static const wchar_t *const *const tables[4] = { g_noIconsText, g_mapOnlyText, g_noBeamsText, g_travelerText };
    static const uint32_t ids[4] = { 0x7c0de1, 0x7c0de2, 0x7c0de6, 0x7c0de7 };
    int good = 0, goodBm = 0;
    for (int i = 0; i < 14; i++)
        for (int k = 0; k < 4; k++) {
            lang = langs[i]; g_assigned = NULL;
            good += get(0, ids[k], (void *)1, 0) == 1 && g_assigned == tables[k][langs[i]];
#ifdef WITH_BM
            g_assigned = NULL;
            goodBm += get(0, 0x7c0e01 + k, (void *)1, 0) == 1 && g_assigned && g_assigned[0];
#endif
        }
    Check(good == 56, "own texts: %d of 56 (14 languages x 4)", good);
#ifdef WITH_BM
    Check(goodBm == 56, "Better Movement texts with them: %d of 56", goodBm);
#else
    (void)goodBm;
#endif
    lang = 7; g_assigned = NULL; get(0, 0x7c0de1, (void *)1, 0);
    Check(g_assigned && !wcscmp(g_assigned, L"No Icons"), "language without texts: English");
    lang = 40; g_assigned = NULL; get(0, 0x7c0de7, (void *)1, 0);
    Check(g_assigned && !wcscmp(g_assigned, L"Experienced Traveler"), "language number out of range: English");

    printf("\n%d ok, %d failed\n", g_ok, g_fail);
    fflush(stdout);
    ExitProcess(g_fail != 0);
}
