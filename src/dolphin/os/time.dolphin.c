/* MSL C time support for Dolphin: __get_time() for time(). */

#include <dolphin/os.h>

#define TIMER_CLOCK (*(u32 *)0x800000F8 >> 2) /* bus clock / 4 */

/* Subtracting this (mod 2^32) adds the 3155673600 seconds from 1 Jan 1900 (the C library epoch)
   to 1 Jan 2000 (the time base epoch). */
#define EPOCH_2000_FROM_1900 0x43E83E00

u64 __div2i(OSTime a, u64 b);

/* Returns the current time in seconds. */
s32 __get_time(void) {
    u32 timerClock = TIMER_CLOCK;
    return (s32)__div2i(OSGetTime(), timerClock) - EPOCH_2000_FROM_1900;
}
