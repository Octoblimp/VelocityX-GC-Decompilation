/* MetroTRK: sending a framed message to the host. */

#include <dolphin/trk.h>

#define TRK_FRAME_FLAG 0x7E   /* starts and ends each frame */
#define TRK_FRAME_ESCAPE 0x7D /* escapes a flag/escape byte inside a frame */

#pragma optimization_level 2

/* Sends a message buffer as one HDLC-style frame: payload bytes (escaped) followed by an
   inverted checksum byte, between two flag bytes. Returns 0 or the UART error. */
s32 TRKMessageSend(TRKBuffer *msg) {
    u32 i;
    u8 crc = 0;
    s32 err;
    u8 c;

    for (i = 0; i < msg->length; i++) {
        crc = crc + msg->data[i];
    }
    crc = crc ^ 0xff;

    err = WriteUART1(TRK_FRAME_FLAG);
    if (err == 0) {
        for (i = 0; i < msg->length; i++) {
            c = msg->data[i];
            if (c == TRK_FRAME_FLAG || c == TRK_FRAME_ESCAPE) {
                err = WriteUART1(TRK_FRAME_ESCAPE);
                c ^= 0x20;
                if (err != 0) break;
            }
            err = WriteUART1(c);
            if (err != 0) break;
        }
    }
    if (err == 0) {
        u8 d = crc;
        if (d == TRK_FRAME_FLAG || d == TRK_FRAME_ESCAPE) {
            err = WriteUART1(TRK_FRAME_ESCAPE);
            d ^= 0x20;
            if (err != 0) goto end;
        }
        err = WriteUART1(d);
    }
end:
    if (err == 0) {
        err = WriteUART1(TRK_FRAME_FLAG);
    }
    if (err == 0) {
        err = WriteUARTFlush();
    }
    return err;
}
