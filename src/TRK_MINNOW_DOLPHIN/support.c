/* MetroTRK: file-support requests the target sends to the host, and the request/reply exchange. */

#include <dolphin/trk.h>

#define TRK_CMD_OPEN_FILE 0xD2
#define TRK_CMD_CLOSE_FILE 0xD3
#define TRK_CMD_POSITION_FILE 0xD4
#define TRK_REQUEST_POLL_LIMIT 0x4C4B3EC

unsigned long strlen(const char *s);

#pragma use_lmw_stmw on
#pragma optimization_level 2

/* Sends a "position file" (seek) request to the host and reads back the I/O result
   and the new offset (-1 on failure). */
s32 HandlePositionFileSupportRequest(s32 file, s32 *offset, u8 origin, u8 *io_result) {
    s32 replyID;
    s32 bufID;
    void *sendBuf; /* a TRKBuffer *, but typed void * (that changes register allocation) */
    s32 err;
    TRKBuffer *replyBuf;
    s32 appendErr;
    TRKBuffer *buf;
    u32 pos;

    err = TRKGetFreeBuffer(&bufID, (TRKBuffer **)&sendBuf);
    if (err == 0) {
        buf = (TRKBuffer *)sendBuf;
        pos = buf->position;
        if (pos >= TRK_MSG_BUFFER_SIZE) {
            appendErr = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = TRK_CMD_POSITION_FILE;
            appendErr = 0;
            buf->length++;
        }
        err = appendErr;
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui32((TRKBuffer *)sendBuf, file);
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui32((TRKBuffer *)sendBuf, *offset);
    }
    if (err == 0) {
        buf = (TRKBuffer *)sendBuf;
        pos = buf->position;
        if (pos >= TRK_MSG_BUFFER_SIZE) {
            appendErr = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = origin;
            appendErr = 0;
            buf->length++;
        }
        err = appendErr;
    }
    if (err == 0) {
        *io_result = 0;
        err = TRKRequestSend((TRKBuffer *)sendBuf, &replyID, 3, 3, 0);
        if (err == 0) {
            replyBuf = TRKGetBuffer(replyID);
            TRKSetBufferPosition(replyBuf, 2);
        }
        if (err == 0) {
            err = TRKReadBuffer1_ui8(replyBuf, io_result);
        }
        if (err == 0) {
            err = TRKReadBuffer1_ui32(replyBuf, (u8 *)offset);
        } else {
            *offset = -1;
        }
        TRKReleaseBuffer(replyID);
    }
    TRKReleaseBuffer(bufID);
    return err;
}

/* Sends a "close file" request to the host and reads back the I/O result. */
s32 HandleCloseFileSupportRequest(s32 fileHandle, u8 *ioResult) {
    s32 replyID;
    s32 bufID;
    void *reqBuf;
    s32 err;
    TRKBuffer *replyBuf;
    s32 appendErr;
    TRKBuffer *buf;
    u32 pos;

    err = TRKGetFreeBuffer(&bufID, (TRKBuffer **)&reqBuf);
    if (err == 0) {
        buf = (TRKBuffer *)reqBuf;
        pos = buf->position;
        if (pos >= TRK_MSG_BUFFER_SIZE) {
            appendErr = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = TRK_CMD_CLOSE_FILE;
            appendErr = 0;
            buf->length++;
        }
        err = appendErr;
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui32((TRKBuffer *)reqBuf, fileHandle);
    }
    if (err == 0) {
        *ioResult = 0;
        err = TRKRequestSend((TRKBuffer *)reqBuf, &replyID, 3, 3, 0);
        if (err == 0) {
            replyBuf = TRKGetBuffer(replyID);
            TRKSetBufferPosition(replyBuf, 2);
        }
        if (err == 0) {
            err = TRKReadBuffer1_ui8(replyBuf, ioResult);
        }
        TRKReleaseBuffer(replyID);
    }
    TRKReleaseBuffer(bufID);
    return err;
}

/* Sends an "open file" request (mode byte and path) to the host and reads back the
   I/O result and the file handle. */
s32 HandleOpenFileSupportRequest(const char *path, u8 mode, s32 *fileHandle, u8 *ioResult) {
    s32 replyID;
    s32 bufID;
    void *reqBuf;
    s32 err;
    TRKBuffer *replyBuf;

    *fileHandle = 0;
    err = TRKGetFreeBuffer(&bufID, (TRKBuffer **)&reqBuf);
    if (err == 0) {
        s32 status;
        TRKBuffer *buf = (TRKBuffer *)reqBuf;
        if (buf->position >= TRK_MSG_BUFFER_SIZE) {
            status = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = TRK_CMD_OPEN_FILE;
            status = 0;
            buf->length++;
        }
        err = status;
    }
    if (err == 0) {
        s32 status;
        TRKBuffer *buf = (TRKBuffer *)reqBuf;
        if (buf->position >= TRK_MSG_BUFFER_SIZE) {
            status = TRK_ERR_BUFFER_FULL;
        } else {
            buf->data[buf->position++] = mode;
            status = 0;
            buf->length++;
        }
        err = status;
    }
    if (err == 0) {
        err = TRKAppendBuffer1_ui16((TRKBuffer *)reqBuf, strlen(path) + 1);
    }
    if (err == 0) {
        err = TRKAppendBuffer_ui8((TRKBuffer *)reqBuf, (u8 *)path, strlen(path) + 1);
    }
    if (err == 0) {
        *ioResult = 0;
        err = TRKRequestSend((TRKBuffer *)reqBuf, &replyID, 7, 3, 0);
        if (err == 0) {
            replyBuf = TRKGetBuffer(replyID);
            TRKSetBufferPosition(replyBuf, 2);
        }
        if (err == 0) {
            err = TRKReadBuffer1_ui8(replyBuf, ioResult);
        }
        if (err == 0) {
            err = TRKReadBuffer1_ui32(replyBuf, (u8 *)fileHandle);
        }
        TRKReleaseBuffer(replyID);
    }
    TRKReleaseBuffer(bufID);
    return err;
}

/* Sends a message to the host and waits for its ACK (command 0x80, error 0), handing any
   other incoming command to the event queue meanwhile. Tries retries + 1 times; on success
   *reply is the reply buffer id, otherwise the result is TRK_ERR_NO_REPLY. */
s32 TRKRequestSend(TRKBuffer *msg, s32 *reply, s32 minLength, s32 retries, s32 timeout) {
    s32 err = 0;
    TRKBuffer *buf;
    u32 pollCount;
    s32 attemptsLeft = retries + 1;
    s32 bad = 1;
    s32 id;
    u8 command;
    u8 errcode;

    *reply = -1;

    while (attemptsLeft != 0 && *reply == -1 && err == 0) {
        err = TRKMessageSend(msg);
        if (err == 0) {
            if (timeout) {
                pollCount = 0;
            }
            do {
                do {
                    *reply = TRKTestForPacket();
                    id = *reply;
                } while (id == -1 && (!timeout || ++pollCount < TRK_REQUEST_POLL_LIMIT));
                if (id == -1) {
                    break;
                }
                bad = 0;
                buf = TRKGetBuffer(id);
                TRKSetBufferPosition(buf, 0);
                err = TRKReadBuffer1_ui8(buf, &command);
                if (err != 0 || command >= TRK_ACK) {
                    break;
                }
                TRKProcessInput(*reply);
                *reply = -1;
            } while (1);

            if (*reply != -1) {
                if (buf->length < (u32)minLength) {
                    bad = 1;
                }
                if (err == 0 && bad == 0) {
                    err = TRKReadBuffer1_ui8(buf, &errcode);
                }
                if (err == 0 && bad == 0 && (command != TRK_ACK || errcode != 0)) {
                    bad = 1;
                }
                if (err != 0 || bad != 0) {
                    TRKReleaseBuffer(*reply);
                    *reply = -1;
                }
            }
        }
        attemptsLeft--;
    }
    if (*reply == -1) {
        err = TRK_ERR_NO_REPLY;
    }
    return err;
}
