/* MSL C: memcmp, memchr, __memrchr and memmove (mem.c in the original library). The
 * __copy_longs helpers memmove calls are in mem_funcs.c. */

#include "common.h"

/* MSL memcmp: compares n bytes of two buffers; returns -1, 0 or 1. */
s32 memcmp(const void *lhs, const void *rhs, u32 n) {
    const u8 *p = (const u8 *)lhs - 1;
    const u8 *q = (const u8 *)rhs - 1;
    n++;
    while (--n != 0) {
        if (*++p != *++q) {
            if (*p < *q) return -1;
            return 1;
        }
    }
    return 0;
}

/* Scans the n bytes at src backwards for byte c; returns a pointer to the last match, or NULL. */
void *__memrchr(const void *src, s32 c, u32 n) {
    u8 ch = c;
    u8 *p = (u8 *)src + n;
    u32 remaining = n + 1;
    while (--remaining != 0) {
        p--;
        if (*p == ch) {
            return p;
        }
    }
    return NULL;
}

/* Standard C memchr: returns a pointer to the first byte equal to `c` in the first `n` bytes of `src`, or NULL. */
void *memchr(const void *src, s32 c, u32 n) {
    u8 target = c;
    u8 *cur = (u8 *)src - 1;
    u32 remaining = n + 1;
    while (--remaining != 0) {
        cur++;
        if (*cur == target) {
            return cur;
        }
    }
    return NULL;
}

void __copy_longs_unaligned(void *dst, const void *src, u32 n);
void __copy_longs_rev_unaligned(void *dst, const void *src, unsigned int n);
void __copy_longs_aligned(void *dst, const void *src, unsigned int n);
void __copy_longs_rev_aligned(void *dst, const void *src, unsigned int n);
/* MSL memmove: copies n bytes, choosing forward or backward direction so overlapping regions are safe; large copies go word-wise. */
void *memmove(void *dst, const void *src, unsigned int n) {
    u8 *s;
    u8 *d;
    int copyBackward = ((u32)src < (u32)dst);
    if (n >= 0x20) {
        if (((u32)dst ^ (u32)src) & 3) {
            if (!copyBackward) {
                __copy_longs_unaligned(dst, src, n);
            } else {
                __copy_longs_rev_unaligned(dst, src, n);
            }
        } else {
            if (!copyBackward) {
                __copy_longs_aligned(dst, src, n);
            } else {
                __copy_longs_rev_aligned(dst, src, n);
            }
        }
        return dst;
    }
    if (!copyBackward) {
        for (s = (u8 *)src - 1, d = (u8 *)dst - 1, n++; --n;) {
            *++d = *++s;
        }
    } else {
        for (s = (u8 *)src + n, d = (u8 *)dst + n, n++; --n;) {
            *--d = *--s;
        }
    }
    return dst;
}
