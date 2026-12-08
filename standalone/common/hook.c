/* Hooks in the game code (DesorusMods). See hook.h. */
#include <windows.h>
#include <string.h>
#include "hook.h"

int dm_read(const void *p, void *out, unsigned n)
{
    SIZE_T got = 0;
    if ((uintptr_t)p < 0x10000 || (uintptr_t)p > 0x7ffffffeffffULL) return 0;
    return ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}

void *dm_alloc_near(const void *near_to, unsigned size)
{
    uintptr_t t = (uintptr_t)near_to;
    for (uintptr_t a = (t & ~0xFFFFULL) - 0x10000; a > t - 0x70000000 && a > 0x10000; a -= 0x10000) {
        void *p = VirtualAlloc((void *)a, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (p) return p;
    }
    return NULL;
}

static void jmp_abs(uint8_t *at, const void *to)
{
    at[0] = 0xFF; at[1] = 0x25; memset(at + 2, 0, 4);
    uint64_t d = (uint64_t)(uintptr_t)to; memcpy(at + 6, &d, 8);
}

int dm_hook5(void *at, const uint8_t first[5], void *detour, void **cont)
{
    uint8_t *t = at;
    if ((uintptr_t)t & 7) return 0;
    LONG64 old8 = *(volatile LONG64 *)t;
    uint8_t cur[8]; memcpy(cur, &old8, 8);
    int chained = cur[0] == 0xE9;
    if (!chained && memcmp(cur, first, 5)) return 0;
    uint8_t *st = dm_alloc_near(t, 64);                 /* st: jump to the detour; st+16: the original */
    if (!st) return 0;
    jmp_abs(st, detour);
    uint8_t *tr = st + 16;
    if (chained) { int32_t rel; memcpy(&rel, cur + 1, 4); jmp_abs(tr, t + 5 + rel); }
    else { memcpy(tr, cur, 5); jmp_abs(tr + 5, t + 5); }
    int64_t r = (int64_t)(st - (t + 5));
    if (r > INT32_MAX || r < INT32_MIN) { VirtualFree(st, 0, MEM_RELEASE); return 0; }
    uint8_t nb[8]; memcpy(nb, cur, 8); nb[0] = 0xE9; int32_t r32 = (int32_t)r; memcpy(nb + 1, &r32, 4);
    LONG64 new8; memcpy(&new8, nb, 8);
    FlushInstructionCache(GetCurrentProcess(), st, 64);
    *cont = tr;
    DWORD prot;
    if (!VirtualProtect(t, 8, PAGE_EXECUTE_READWRITE, &prot)) return 0;
    int done = InterlockedCompareExchange64((volatile LONG64 *)t, new8, old8) == old8;
    VirtualProtect(t, 8, prot, &prot);
    FlushInstructionCache(GetCurrentProcess(), t, 8);
    return done ? 1 + chained : 0;
}

int dm_hook_entry(void *at, int len, const uint8_t *expect, void *detour, void **orig)
{
    uint8_t *t = at;
    if (len < 14 || len > 40 || memcmp(t, expect, len)) return 0;
    uint8_t *tr = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return 0;
    memcpy(tr, t, len);
    jmp_abs(tr + len, t + len);
    FlushInstructionCache(GetCurrentProcess(), tr, 64);
    *orig = tr;                                          /* before the jump can be taken */
    DWORD old;
    if (!VirtualProtect(t, len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    uint8_t j[40];
    jmp_abs(j, detour);
    memset(j + 14, 0x90, len - 14);
    memcpy(t, j, len);
    VirtualProtect(t, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, len);
    return 1;
}

int dm_redirect(uint8_t *ins, int disp, int len, const void *to)
{
    int64_t r = (int64_t)((const uint8_t *)to - (ins + len));
    DWORD old;
    if (r > INT32_MAX || r < INT32_MIN || !VirtualProtect(ins + disp, 4, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(volatile int32_t *)(ins + disp) = (int32_t)r;
    VirtualProtect(ins + disp, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), ins, len);
    return 1;
}
