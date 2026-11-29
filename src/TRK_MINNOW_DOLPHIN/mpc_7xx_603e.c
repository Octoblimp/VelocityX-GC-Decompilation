/* MetroTRK: PowerPC 7xx (Gekko) specifics. */

#include <dolphin/trk.h>

/* Nothing to save on this CPU. */
void TRKSaveExtended1Block(void) {
}

/* Nothing to restore on this CPU. */
void TRKRestoreExtended1Block(void) {
}

/* The CPU minor type: 0x54 (PowerPC 750). */
s32 TRKTargetCPUMinorType(void) {
    return 0x54;
}
