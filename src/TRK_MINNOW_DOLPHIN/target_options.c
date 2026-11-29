/* MetroTRK: target options set by the host. */

#include <dolphin/trk.h>

static u8 bUseSerialIO;

/* Returns whether console I/O goes over the serial link. */
u8 GetUseSerialIO(void) {
    return bUseSerialIO;
}

/* Sets whether console I/O goes over the serial link. */
void SetUseSerialIO(u8 enable) {
    bUseSerialIO = enable;
}
