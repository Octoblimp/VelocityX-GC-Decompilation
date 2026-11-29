/* MetroTRK: mutexes. The nub is single-threaded, so these do nothing. */

#include <dolphin/trk.h>

/* Nothing to unlock; always succeeds. */
s32 TRKReleaseMutex(void *mutex) {
    return 0;
}

/* Nothing to lock; always succeeds. */
s32 TRKAcquireMutex(void *mutex) {
    return 0;
}

/* Nothing to set up; always succeeds. */
s32 TRKInitializeMutex(void *mutex) {
    return 0;
}
