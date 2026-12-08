/* Hooks in the game code (DesorusMods). Every function checks the bytes it changes first and
 * changes nothing if they are not the expected ones. */
#ifndef DM_HOOK_H
#define DM_HOOK_H
#include <stdint.h>

/* executable memory within 2 GB below the address (for 5-byte jumps and rip-relative data) */
void *dm_alloc_near(const void *near_to, unsigned size);

/* 5-byte jump at a function start (8-byte aligned), written at once. If the function already
 * starts with a jump (E9, another program or mod), it is chained: the original code runs that
 * jump. Otherwise the first 5 bytes must be 'first' (one instruction without relative address).
 * *cont gets the address that runs the original function; it is set before the jump is written.
 * Returns 1 = done, 2 = done over an existing jump, 0 = not done. */
int dm_hook5(void *at, const uint8_t first[5], void *detour, void **cont);

/* 14-byte jump at a function start whose first len bytes (14 or more, no relative addresses) are
 * 'expect'. *orig gets the address that runs the original function; it is set before the jump is
 * written. Returns 1 = done, 0 = not done. */
int dm_hook_entry(void *at, int len, const uint8_t *expect, void *detour, void **orig);

/* an instruction that reads a constant relative to rip: rel32 at 'disp', instruction length 'len'.
 * Makes it read 'to' instead (within 2 GB). 1 = done. */
int dm_redirect(uint8_t *ins, int disp, int len, const void *to);

/* the address a rip-relative operand points to */
static inline uint8_t *dm_rip_target(const uint8_t *ins, int disp, int len)
{
    int32_t d; __builtin_memcpy(&d, ins + disp, 4);
    return (uint8_t *)ins + len + d;
}

/* reads memory without crashing; 1 = read */
int dm_read(const void *p, void *out, unsigned n);
#endif
