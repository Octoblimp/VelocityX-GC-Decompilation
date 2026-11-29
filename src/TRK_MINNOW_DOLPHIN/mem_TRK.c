/* MetroTRK: memory fill. */

#include <dolphin/trk.h>

#pragma optimization_level 2

/* Sets n bytes at dst to val, a word at a time once dst is aligned. */
static void TRK_fill_mem(void *dst, int val, u32 n) {
    u32 i;
    u8 *cpd;
    u32 *lpd;
    u32 v;

    val = (u8)val;
    cpd = (u8 *)dst - 1;
    v = val;
    if (n >= 32) {
        i = (~(u32)cpd) & 3;
        if (i) {
            n -= i;
            do {
                *++cpd = val;
            } while (--i);
        }
        if (v)
            v |= v << 24 | v << 16 | v << 8;
        lpd = (u32 *)(cpd - 3);
        val = n >> 5;
        if (val) {
            do {
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
            } while (--val);
        }
        val = (n & 31) >> 2;
        if (val) {
            do {
                *++lpd = v;
            } while (--val);
        }
        cpd = (u8 *)lpd + 3;
        n &= 3;
    }
    if (n) {
        do {
            *++cpd = v;
        } while (--n);
    }
}
