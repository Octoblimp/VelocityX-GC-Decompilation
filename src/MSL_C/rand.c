/* MSL C: srand and rand (rand.c in the original library). */

#include "common.h"

static u32 next = 1;

/* Seeds the pseudo-random number generator used by rand(). */
void srand(s32 seed) {
    next = seed;
}

/* Standard LCG (MSL rand): returns 15 random bits. */
s32 rand(void) {
    u32 seed;

    seed = (next * 0x41C64E6D) + 0x3039;
    next = seed;
    return (seed >> 0x10U) & 0x7FFF;
}
