/* MetroTRK: dispatching host commands to their handlers. */

#include <dolphin/trk.h>

#define TRK_DISPATCH_TABLE_SIZE 0x20

extern u32 gTRKDispatchTableSize[];
extern s32 (*gTRKDispatchTable[34])(TRKBuffer *);

#pragma optimization_level 2

#pragma push
#pragma opt_common_subs off
/* Calls the handler for the command byte at the start of the message. Returns 0x500 for an unknown command. */
s32 TRKDispatchMessage(TRKBuffer *buf) {
    s32 error;
    u8 command;

    error = TRK_ERR_DISPATCH;
    TRKSetBufferPosition(buf, 0);
    TRKReadBuffer1_ui8(buf, &command);
    command &= 0xFF;
    if ((u32)command < gTRKDispatchTableSize[0]) {
        error = gTRKDispatchTable[command](buf);
    }
    return error;
}
#pragma pop

/* Initializes the TRK dispatcher: records the dispatch table size. */
int TRKInitializeDispatcher(void) {
    u32 *tableSize = (u32 *)gTRKDispatchTableSize;
    tableSize[0] = TRK_DISPATCH_TABLE_SIZE;
    return 0;
}
