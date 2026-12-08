/* Signature search in the game executable (DesorusMods). See sigscan.h.
 * One pass over the code section: each signature is anchored on 4 fixed bytes of its pattern;
 * a 64 K-bit filter on those 4 bytes sends only candidates to the full comparison. */
#include <windows.h>
#include <string.h>
#include "sigscan.h"

#define MAXP 128
typedef struct { uint8_t b[MAXP], m[MAXP]; int n, anchor; uint32_t key; } Pat;

static int parse(const char *s, Pat *p)
{
    p->n = 0;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        if (p->n >= MAXP) return 0;
        if (s[0] == '?' && s[1] == '?') { p->b[p->n] = 0; p->m[p->n] = 0; }
        else {
            int v = 0;
            for (int k = 0; k < 2; k++) {
                char c = s[k]; v <<= 4;
                if (c >= '0' && c <= '9') v |= c - '0';
                else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
                else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
                else return 0;
            }
            p->b[p->n] = (uint8_t)v; p->m[p->n] = 1;
        }
        p->n++; s += 2;
    }
    /* anchor: the first 4 fixed bytes in a row */
    for (int i = 0; i + 4 <= p->n; i++)
        if (p->m[i] && p->m[i + 1] && p->m[i + 2] && p->m[i + 3]) {
            p->anchor = i; memcpy(&p->key, p->b + i, 4); return 1;
        }
    return 0;
}

static int match_at(const uint8_t *q, const Pat *p)
{
    for (int i = 0; i < p->n; i++) if (p->m[i] && q[i] != p->b[i]) return 0;
    return 1;
}

typedef struct { uint8_t *base; SIZE_T size; } Range;

/* readable committed ranges of [a, b) */
static int ranges(uint8_t *a, uint8_t *b, Range *r, int max)
{
    int n = 0; MEMORY_BASIC_INFORMATION mbi;
    for (uint8_t *p = a; p < b && n < max && VirtualQuery(p, &mbi, sizeof mbi); p = (uint8_t *)mbi.BaseAddress + mbi.RegionSize) {
        uint8_t *s = (uint8_t *)mbi.BaseAddress, *e = s + mbi.RegionSize;
        if (s < a) s = a;
        if (e > b) e = b;
        DWORD pr = mbi.Protect & 0xff;
        int readable = mbi.State == MEM_COMMIT && !(mbi.Protect & PAGE_GUARD) &&
                       (pr == PAGE_READONLY || pr == PAGE_READWRITE || pr == PAGE_EXECUTE_READ ||
                        pr == PAGE_EXECUTE_READWRITE || pr == PAGE_WRITECOPY || pr == PAGE_EXECUTE_WRITECOPY);
        if (!readable || e <= s) continue;
        if (n && r[n - 1].base + r[n - 1].size == s) r[n - 1].size += e - s;
        else { r[n].base = s; r[n].size = e - s; n++; }
    }
    return n;
}

static void scan(uint8_t *a, uint8_t *b, Pat *pats, int *idx, int np, int *count, uint8_t **hit)
{
    static uint8_t filter[0x2000];   /* 64 K bits on the low 16 bits of the anchor */
    memset(filter, 0, sizeof filter);
    for (int i = 0; i < np; i++) { uint32_t k = pats[idx[i]].key & 0xffff; filter[k >> 3] |= 1 << (k & 7); }
    static Range rg[4096];
    int nr = ranges(a, b, rg, 4096);
    for (int r = 0; r < nr; r++) {
        uint8_t *s = rg[r].base, *e = rg[r].base + rg[r].size;
        for (uint8_t *q = s; q + 4 <= e; q++) {
            uint32_t v; memcpy(&v, q, 4);
            if (!(filter[(v & 0xffff) >> 3] & (1 << (v & 7)))) continue;
            for (int i = 0; i < np; i++) {
                Pat *p = &pats[idx[i]];
                if (p->key != v || q - p->anchor < s || q - p->anchor + p->n > e) continue;
                if (count[idx[i]] < 2 && match_at(q - p->anchor, p)) {
                    if (!count[idx[i]]) hit[idx[i]] = q - p->anchor;
                    count[idx[i]]++;
                }
            }
        }
    }
}

int dm_find_sigs(const Sig *sigs, int n, uint32_t *out, uint8_t *why)
{
    uint8_t *exe = DM_EXE();
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    int ns = nt->FileHeader.NumberOfSections;
    /* code: the first section with code; data: the initialized data sections that are not
     * code and not larger than 256 MB */
    uint8_t *ca = 0, *cb = 0;
    for (int i = 0; i < ns; i++)
        if (sh[i].Characteristics & IMAGE_SCN_CNT_CODE) { ca = exe + sh[i].VirtualAddress; cb = ca + sh[i].Misc.VirtualSize; break; }
    Pat *pats = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Pat) * n);
    int *count = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(int) * n * 2);
    uint8_t **hit = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(uint8_t *) * n);
    int *idx = count + n;
    if (!pats || !count || !hit || !ca) return 0;
    for (int i = 0; i < n; i++) { out[i] = 0; if (why) why[i] = 3; }
    int nc = 0;
    for (int i = 0; i < n; i++) if (parse(sigs[i].pattern, &pats[i]) && sigs[i].type != SIG_DATA) idx[nc++] = i;
    scan(ca, cb, pats, idx, nc, count, hit);
    for (int s = 0; s < ns; s++) {
        DWORD c = sh[s].Characteristics;
        if ((c & IMAGE_SCN_CNT_CODE) || !(c & IMAGE_SCN_CNT_INITIALIZED_DATA) || sh[s].Misc.VirtualSize > 0x10000000) continue;
        int nd = 0;
        for (int i = 0; i < n; i++) if (sigs[i].type == SIG_DATA && pats[i].n && count[i] < 2) idx[nd++] = i;
        if (nd) scan(exe + sh[s].VirtualAddress, exe + sh[s].VirtualAddress + sh[s].Misc.VirtualSize, pats, idx, nd, count, hit);
    }
    int found = 0;
    for (int i = 0; i < n; i++) {
        if (!pats[i].n) continue;
        if (count[i] != 1) { if (why) why[i] = count[i] ? 2 : 1; continue; }
        uint8_t *m = hit[i], *t = m;
        if (sigs[i].type == SIG_RIP || sigs[i].type == SIG_PTR) {
            int32_t d; memcpy(&d, m + sigs[i].disp, 4);
            t = m + sigs[i].len + d;
        }
        t += sigs[i].add;
        if (sigs[i].type == SIG_PTR) {
            uint64_t v = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), t, &v, 8, NULL)) { if (why) why[i] = 1; continue; }
            t = (uint8_t *)v;
            /* not relocated (image mapped as data): rebase from the preferred base */
            if (t < exe || t >= exe + nt->OptionalHeader.SizeOfImage) t = exe + (v - nt->OptionalHeader.ImageBase);
        }
        if (t < exe || t >= exe + nt->OptionalHeader.SizeOfImage) { if (why) why[i] = 1; continue; }
        out[i] = (uint32_t)(t - exe);
        if (why) why[i] = 0;
        found++;
    }
    HeapFree(GetProcessHeap(), 0, pats); HeapFree(GetProcessHeap(), 0, count); HeapFree(GetProcessHeap(), 0, hit);
    return found;
}
