/* Signatures of the game code shared by all my mods (DesorusMods) (made by gen_sigs.py from the game 1.8.0).
 * Each one must match exactly once; otherwise the part that needs it is turned off. */
enum {
    DS_GET_TEXT,
    DS_ASSIGN_TEXT,
    DS_TEXT_LANGUAGE,
    DS_COUNT
};
static const Sig g_dmSigs[DS_COUNT] = {
    { "GET_TEXT", 0, 0, 0, 0x0, "44 88 4C 24 20 53 48 83 EC 50 48 89 74 24 48" },
    { "ASSIGN_TEXT", 0, 0, 0, 0x0, "40 53 48 83 EC 20 48 8B D9 48 3B D1 74 69" },
    { "TEXT_LANGUAGE", 0, 0, 0, 0x0, "8B 05 ?? ?? ?? ?? C3 CC CC CC CC CC CC CC CC CC 40 55 56" },
};
