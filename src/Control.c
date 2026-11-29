/* Control blocks. */

#include "common.h"

void *memset(void *dst, int value, unsigned long size);

/* Clears a 0x20-byte control block. */
void Control_ClearControl(void *control) {
    s32 pad[2];

    memset(control, 0, 0x20);
}
