/* MetroTRK: polling the serial link for incoming packets. */

#include <dolphin/trk.h>

/* State of the receive framing state machine. */
typedef struct TRKFramingState {
    s32 bufID;       /* 0x00: buffer being filled, -1 when none */
    TRKBuffer *buf;  /* 0x04 */
    u8 state;        /* 0x08 */
    s32 escape;      /* 0x0C */
    u8 fcs;          /* 0x10: running checksum */
} TRKFramingState;

extern TRKFramingState gTRKFramingState;

/* TRK debugger stub: nothing to tear down for the serial handler; returns 0. */
s32 TRKTerminateSerialHandler(void) {
    return 0;
}

/* Resets the serial framing state machine to its initial state. */
s32 TRKInitializeSerialHandler(void) {
    *(s32 *)&gTRKFramingState = -1;
    gTRKFramingState.state = 0;
    gTRKFramingState.escape = 0;
    return 0;
}

/* Posts a request event carrying bufferId to the event queue and resets the framing state. */
void TRKProcessInput(s32 bufferId) {
    s32 event[3];
    s32 *framingState = (s32 *)&gTRKFramingState;
    TRKConstructEvent(event, TRK_EVENT_REQUEST);
    *framingState = -1;
    event[2] = bufferId;
    TRKPostEvent(event);
}

/* Polls for an incoming debugger packet; posts a request event for command packets (< 0x80), releases the buffer otherwise. */
void TRKGetInput(void) {
    u8 event[8];
    u8 command;
    TRKBuffer *buffer;
    s32 bufferId;
    bufferId = TRKTestForPacket();
    if (bufferId != -1) {
        buffer = TRKGetBuffer(bufferId);
        TRKSetBufferPosition(buffer, 0);
        TRKReadBuffer1_ui8(buffer, &command);
        if (command < TRK_ACK) {
            TRKConstructEvent(event, TRK_EVENT_REQUEST);
            *(s32 *)(event + 8) = bufferId;
            *(s32 *)&gTRKFramingState = -1;
            TRKPostEvent(event);
        } else {
            TRKReleaseBuffer(bufferId);
        }
    }
}
