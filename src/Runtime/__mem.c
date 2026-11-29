/* PowerPC EABI runtime: the memset/memcpy used before the C library is up. They live in
   .init so that __start can call them while copying and clearing the data sections. */

#include "common.h"

#pragma section code_type ".init"

void __fill_mem(void *dst, int val, u32 n);

void *memset(void *dst, int val, u32 n) {
    __fill_mem(dst, val, n);
    return dst;
}

/* Fills n bytes at dst with the byte val: a byte at a time up to word alignment, then
   eight words a time, then the remaining words and bytes. */
void __fill_mem(void *dst, int val, u32 n) {
    u8 *cpd = (u8 *)dst - 1;
    u32 v = (u8)val;
    u32 i;
    u32 *lpd;

    if (n >= 32) {
        i = (~(u32)cpd) & 3; /* bytes to the next word boundary */
        if (i) {
            n -= i;
            do {
                *++cpd = v;
            } while (--i);
        }

        if (v) {
            v |= v << 24 | v << 16 | v << 8;
        }

        lpd = (u32 *)(cpd + 1) - 1;
        i = n >> 5;
        if (i) {
            do {
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
                *++lpd = v;
            } while (--i);
        }

        i = (n & 31) >> 2;
        if (i) {
            do {
                *++lpd = v;
            } while (--i);
        }

        cpd = (u8 *)(lpd + 1) - 1;
        n &= 3;
    }

    if (n) {
        do {
            *++cpd = v;
        } while (--n);
    }
}

/* Copies n bytes from src to dst; works for overlapping ranges in either direction. */
void *memcpy(void *dst, const void *src, u32 n) {
    const u8 *s;
    u8 *d;

    if ((u32)src >= (u32)dst) {
        s = (const u8 *)src - 1;
        d = (u8 *)dst - 1;
        n++;
        while (--n) {
            *++d = *++s;
        }
    } else {
        s = (const u8 *)src + n;
        d = (u8 *)dst + n;
        n++;
        while (--n) {
            *--d = *--s;
        }
    }
    return dst;
}
