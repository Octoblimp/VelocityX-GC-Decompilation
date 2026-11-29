/* Dolphin SDK GX library: stubs for features that are no-ops on this hardware. */

#include "common.h"

/* Intentionally empty: SDK GX fog range adjustment is a no-op here. */
void __GXSetRange(f32 nearz, f32 fogEndZ) {
}
