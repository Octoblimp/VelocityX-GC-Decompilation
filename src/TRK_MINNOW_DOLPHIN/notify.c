/* MetroTRK: telling the host that the target has stopped. */

#include <dolphin/trk.h>

#define TRK_NOTIFY_STOPPED 0x90

/* Sends a "stopped" (0x90) or exception notification, with the matching stop or exception
   details, to the host and waits for its reply. */
s32 TRKDoNotifyStopped(u8 notifyCode) {
    s32 replyID, bufID;
    void *bufAddr; /* a TRKBuffer *, but typed void * (that changes register allocation) */
    s32 err;
    s32 result;
    TRKBuffer *buf;
    u32 pos;

    result = TRKGetFreeBuffer(&bufID, (TRKBuffer **)&bufAddr);
    if (result == 0) {
        buf = (TRKBuffer *)bufAddr;
        pos = buf->position;
        if (pos >= TRK_MSG_BUFFER_SIZE) {
            err = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = notifyCode;
            err = 0;
            buf->length++;
        }
        if (err == 0) {
            if (notifyCode == TRK_NOTIFY_STOPPED) {
                TRKTargetAddStopInfo((TRKBuffer *)bufAddr);
            } else {
                TRKTargetAddExceptionInfo((TRKBuffer *)bufAddr);
            }
        }
        result = TRKRequestSend((TRKBuffer *)bufAddr, &replyID, 2, 3, 1);
        if (result == 0) {
            TRKReleaseBuffer(replyID);
        }
        TRKReleaseBuffer(bufID);
    }
    return result;
}
