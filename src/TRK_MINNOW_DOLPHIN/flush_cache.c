/* MetroTRK: writing back and invalidating the caches over a range. */

#include <dolphin/trk.h>

/* Flushes the data cache and invalidates the instruction cache for [addr, addr + len). */
void TRK_flush_cache(u32 addr, u32 len) {
    u32 p = addr & 0xFFFFFFF1;
    s32 n = len + (addr - p);
    do {
        __dcbst((void *)p, 0);
        __dcbf((void *)p, 0);
        __sync();
        __icbi((void *)p, 0);
        p += 8;
        n -= 8;
    } while (n >= 0);
    __isync();
}
