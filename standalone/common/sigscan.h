/* Signature search in the game executable (DesorusMods).
 * A signature is a byte pattern with ?? wildcards (relative addresses), searched in the code
 * section of the game. It must match exactly once; zero or several matches = not found. */
#ifndef DM_SIGSCAN_H
#define DM_SIGSCAN_H
#include <stdint.h>

/* the game executable in memory (a test program can map it elsewhere and set this) */
#ifndef DM_EXE
#define DM_EXE() ((uint8_t *)GetModuleHandleA(NULL))
#endif

enum {
    SIG_CODE = 0,       /* address = match + add */
    SIG_RIP  = 1,       /* address = target of the relative operand at match+disp (instruction ends at match+len) + add */
    SIG_DATA = 2,       /* pattern searched in the data sections of the game; address = match + add */
    SIG_PTR  = 3        /* address = 64-bit pointer stored at (target of the relative operand) + add */
};
typedef struct {
    const char *name;
    int type, disp, len;
    uint32_t add;
    const char *pattern;
} Sig;

/* Resolves n signatures into out[] (offsets from the start of the executable; 0 = not found,
 * with the reason in why[] if not NULL: 0 found, 1 no match, 2 several matches, 3 bad pattern).
 * Returns the number found. */
typedef int (*DM_FindSigsFn)(const Sig *sigs, int n, uint32_t *out, uint8_t *why);
int dm_find_sigs(const Sig *sigs, int n, uint32_t *out, uint8_t *why);
#endif
