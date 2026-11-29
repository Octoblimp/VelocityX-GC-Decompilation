/* Dolphin SDK AX library: the DSP/CPU profiling ring buffer. */

#include "common.h"
#include <dolphin/os.h>
#include <dolphin/ax.h>

static AXPROFILE *__AXProfile;          /* ring of __AXMaxProfiles entries (AXInitProfile) */
static u32 __AXMaxProfiles;
static u32 __AXCurrentProfile;
static u32 __AXProfileInitialized;

/* Returns the current profile slot and advances the ring index; NULL if profiling is off. */
AXPROFILE *__AXGetCurrentProfile(void) {
    if (__AXProfileInitialized != 0) {
        AXPROFILE *profile = &__AXProfile[__AXCurrentProfile];
        __AXCurrentProfile++;
        __AXCurrentProfile %= __AXMaxProfiles;
        return profile;
    }
    return NULL;
}
