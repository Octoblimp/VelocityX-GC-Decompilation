/* MetroTRK: the message buffer pool and big-endian read/append helpers. */

#include <dolphin/trk.h>

extern TRKBuffer gTRKMsgBufs[TRK_MSG_BUFFER_COUNT];

#pragma use_lmw_stmw on
#pragma optimization_level 2
#pragma opt_propagation off

/* Reads count 32-bit words from a TRK message buffer into dst, swapping the
   bytes when the host is little-endian. Returns 0 or an error code. */
s32 TRKReadBuffer_ui32(TRKBuffer *buf, u32 *dst, s32 count) {
    u8 tmp[4];
    s32 *bigEndian = &gTRKBigEndian;
    s32 err;
    u8 *p;
    u32 len;
    u32 avail;
    u32 *d = dst;
    s32 i = 0;
    s32 ret = 0;

    while (ret == 0 && i < count) {
        if (*bigEndian != 0) {
            p = (u8 *)d;
        } else {
            p = tmp;
        }
        len = 4;
        err = 0;
        avail = buf->length - buf->position;
        if (len > avail) {
            err = TRK_ERR_BUFFER_EMPTY;
            len = avail;
        }
        TRK_memcpy(p, (u8 *)buf + buf->position + 0x10, len);
        buf->position += len;
        if (*bigEndian == 0 && err == 0) {
            ((u8 *)d)[0] = p[3];
            ((u8 *)d)[1] = p[2];
            ((u8 *)d)[2] = p[1];
            ((u8 *)d)[3] = p[0];
        }
        ret = err;
        d++;
        i++;
    }
    return ret;
}

/* Reads n bytes from the TRK message buffer into dst, one byte at a time, advancing the read
 * position. Returns 0x302 (buffer overrun) if the buffer runs out, otherwise 0. */
s32 TRKReadBuffer_ui8(TRKBuffer *buf, u8 *dst, s32 n) {
    s32 err;
    u32 len;
    s32 i;
    s32 ret;
    u32 avail;
    u32 pos;

    i = 0;
    ret = 0;
    while (ret == 0 && i < n) {
        err = 0;
        pos = buf->position;
        len = 1;
        avail = buf->length - pos;
        if (len > avail) {
            err = TRK_ERR_BUFFER_EMPTY;
            len = avail;
        }
        TRK_memcpy(dst + i, &buf->data[pos], len);
        buf->position += len;
        ret = err;
        i++;
    }
    return ret;
}

/* Reads a big-endian u64 from the buffer's read position into value. */
s32 TRKReadBuffer1_ui64(TRKBuffer *buf, u8 *value) {
    u8 tmp[8];
    u8 *dst;

    if (gTRKBigEndian != 0) {
        dst = value;
    } else {
        dst = tmp;
    }
    {
        u32 len = 8;
        u32 avail = buf->length - buf->position;
        s32 ret = 0;
        if (len > avail) {
            ret = TRK_ERR_BUFFER_EMPTY;
            len = avail;
        }
        TRK_memcpy(dst, (u8 *)buf + buf->position + 0x10, len);
        buf->position += len;
        if (gTRKBigEndian == 0 && ret == 0) {
            value[0] = dst[7];
            value[1] = dst[6];
            value[2] = dst[5];
            value[3] = dst[4];
            value[4] = dst[3];
            value[5] = dst[2];
            value[6] = dst[1];
            value[7] = dst[0];
        }
        return ret;
    }
}

/* Reads a big-endian u32 from the buffer's read position into value (byte-swapped on little-endian hosts),
   advancing the position. Returns 0x302 if the buffer ran out before 4 bytes. */
s32 TRKReadBuffer1_ui32(TRKBuffer *buf, u8 *value) {
    u8 tmp[4];
    s32 ret;
    u32 len;
    u8 *dst;
    u32 avail;

    if (gTRKBigEndian != 0) {
        dst = value;
    } else {
        dst = tmp;
    }
    len = 4;
    ret = 0;
    avail = buf->length - buf->position;
    if (len > avail) {
        ret = TRK_ERR_BUFFER_EMPTY;
        len = avail;
    }
    TRK_memcpy(dst, (u8 *)buf + buf->position + 0x10, len);
    buf->position += len;
    if (gTRKBigEndian == 0 && ret == 0) {
        value[0] = dst[3];
        value[1] = dst[2];
        value[2] = dst[1];
        value[3] = dst[0];
    }
    return ret;
}

/* Reads a big-endian u16 from the buffer's read position into dst. Returns 0x302 if the
 * message ends before two bytes could be read. */
s32 TRKReadBuffer1_ui16(TRKBuffer *buf, u8 *dst) {
    u8 tmp[2];
    s32 ret;
    u32 len;
    u8 *p;
    u32 pos;
    u32 avail;

    if (gTRKBigEndian != 0) {
        p = dst;
    } else {
        p = tmp;
    }
    pos = buf->position;
    len = 2;
    ret = 0;
    avail = buf->length - pos;
    if (len > avail) {
        ret = TRK_ERR_BUFFER_EMPTY;
        len = avail;
    }
    TRK_memcpy(p, buf->data + pos, len);
    buf->position += len;
    if (gTRKBigEndian == 0 && ret == 0) {
        dst[0] = p[1];
        dst[1] = p[0];
    }
    return ret;
}

/* Reads one byte from a TRK message buffer into *data; returns 0x302 if the buffer is exhausted. */
s32 TRKReadBuffer1_ui8(TRKBuffer *buf, u8 *data) {
    s32 result = 0;
    u32 len = 1;
    u32 avail = buf->length - buf->position;
    if (len > avail) {
        result = TRK_ERR_BUFFER_EMPTY;
        len = avail;
    }
    TRK_memcpy(data, buf->data + buf->position, len);
    buf->position += len;
    return result;
}

/* Appends count 32-bit values to the TRK message buffer, byte-swapping each one to big-endian
 * when the target is little-endian. Stops at the first append error. */
s32 TRKAppendBuffer_ui32(TRKBuffer *buffer, s32 *values, s32 count) {
    s32 *values_ = values;
    s32 *bigEndian = &gTRKBigEndian;
    s32 i = 0;
    s32 result = 0;
    u8 temp[4];
    s32 data;
    u8 *bytes;

    while (result == 0 && i < count) {
        data = *values_;
        if (*bigEndian != 0) {
            bytes = (u8 *)&data;
        } else {
            bytes = temp;
            bytes[0] = ((u8 *)&data)[3];
            bytes[1] = ((u8 *)&data)[2];
            bytes[2] = ((u8 *)&data)[1];
            bytes[3] = ((u8 *)&data)[0];
        }
        result = TRKAppendBuffer(buffer, bytes, 4);
        i++;
        values_++;
    }
    return result;
}

/* Appends length bytes one at a time; returns 0x301 once the buffer is full. */
s32 TRKAppendBuffer_ui8(TRKBuffer *buffer, u8 *src, s32 length) {
    s32 count = 0;
    s32 result = 0;
    while (result == 0 && count < length) {
        u32 offset = buffer->position;
        u8 byte = *src;
        s32 err;
        if (offset >= TRK_MSG_BUFFER_SIZE) {
            err = TRK_ERR_BUFFER_FULL;
        } else {
            u32 idx = offset + 0x10;
            buffer->position = offset + 1;
            ((u8 *)buffer)[idx] = byte;
            buffer->length += 1;
            err = 0;
        }
        result = err;
        count++;
        src++;
    }
    return result;
}

/* Appends a 64-bit value to the TRK message buffer in big-endian byte order. */
s32 TRKAppendBuffer1_ui64(TRKBuffer *buffer, s64 value) {
    u8 swapped[8];
    u8 *bytes;
    if (gTRKBigEndian != 0) {
        bytes = (u8 *)&value;
    } else {
        bytes = swapped;
        bytes[0] = ((u8 *)&value)[7];
        bytes[1] = ((u8 *)&value)[6];
        bytes[2] = ((u8 *)&value)[5];
        bytes[3] = ((u8 *)&value)[4];
        bytes[4] = ((u8 *)&value)[3];
        bytes[5] = ((u8 *)&value)[2];
        bytes[6] = ((u8 *)&value)[1];
        bytes[7] = ((u8 *)&value)[0];
    }
    return TRKAppendBuffer(buffer, bytes, 8);
}

/* Appends a 32-bit value to a TRK message buffer in big-endian byte order. */
s32 TRKAppendBuffer1_ui32(TRKBuffer *buffer, s32 value) {
    u8 swapped[4];
    s32 valueCopy;
    u8 *bytes;

    valueCopy = value;
    if (gTRKBigEndian != 0) {
        bytes = (u8 *) &valueCopy;
    } else {
        bytes = swapped;
        swapped[0] = *((u8 *)&valueCopy + 3);
        swapped[1] = *((u8 *)&valueCopy + 2);
        swapped[2] = *((u8 *)&valueCopy + 1);
        swapped[3] = *((u8 *)&valueCopy + 0);
    }
    return TRKAppendBuffer(buffer, bytes, 4);
}

/* Appends a 16-bit value to a TRK message buffer in big-endian byte order. */
s32 TRKAppendBuffer1_ui16(TRKBuffer *buffer, u16 value) {
    u8 swapped[2];
    u16 valueCopy;
    u8 *bytes;

    valueCopy = value;
    if (gTRKBigEndian != 0) {
        bytes = (u8 *) &valueCopy;
    } else {
        bytes = swapped;
        swapped[0] = *((u8 *)&valueCopy + 1);
        swapped[1] = *((u8 *)&valueCopy + 0);
    }
    return TRKAppendBuffer(buffer, bytes, 2);
}

/* Copies up to size bytes from the buffer's read position into dst; returns 0x302 if fewer bytes remained. */
s32 TRKReadBuffer(TRKBuffer *buf, void *dst, u32 size) {
    s32 err = 0;
    u32 count = size;
    s32 pos;
    u32 remaining;

    if (count == 0) {
        return 0;
    }
    pos = buf->position;
    remaining = buf->length - pos;
    if (count > remaining) {
        err = TRK_ERR_BUFFER_EMPTY;
        count = remaining;
    }
    TRK_memcpy(dst, &buf->data[pos], count);
    buf->position += count;
    return err;
}

/* Appends length bytes to a TRK message buffer, truncating (and returning 0x301) if it would overflow the data area. */
s32 TRKAppendBuffer(TRKBuffer *buf, u8 *src, s32 length) {
    s32 err = 0;
    u32 n = length;
    s32 pos;
    if (n == 0) {
        return 0;
    }
    pos = buf->position;
    if (TRK_MSG_BUFFER_SIZE - pos < n) {
        err = TRK_ERR_BUFFER_FULL;
        n = TRK_MSG_BUFFER_SIZE - pos;
    }
    if (n == 1) {
        *(buf->data + pos) = *src;
    } else {
        TRK_memcpy(buf->data + pos, src, n);
    }
    buf->position += n;
    buf->length = buf->position;
    return err;
}

/* Sets the read/write position of a TRK message buffer, growing its length if needed. Returns 0x301 if out of range. */
s32 TRKSetBufferPosition(TRKBuffer *buffer, s32 newPosition) {
    s32 error;

    error = 0;
    if ((u32)newPosition > TRK_MSG_BUFFER_SIZE) {
        error = TRK_ERR_BUFFER_FULL;
    } else {
        buffer->position = newPosition;
        if ((u32)newPosition > buffer->length) {
            buffer->length = newPosition;
        }
    }
    return error;
}

/* Empties a TRK message buffer (length and position = 0); clears its data too unless keepData is nonzero. */
void TRKResetBuffer(TRKBuffer *buffer, u8 keepData) {
    volatile u32 pad[2]; /* stack frame filler */
    buffer->length = 0;
    buffer->position = 0;
    if (keepData == 0) {
        TRK_memset(buffer->data, 0, TRK_MSG_BUFFER_SIZE);
    }
}

/* Marks a message buffer (index 0..2) as free again. */
void TRKReleaseBuffer(s32 index) {
    TRKBuffer *buf;
    u32 scratch[2];
    if (index != -1 && index >= 0 && index < TRK_MSG_BUFFER_COUNT) {
        buf = &gTRKMsgBufs[index];
        TRKAcquireMutex(buf);
        buf->inUse = 0;
        TRKReleaseMutex(buf);
    }
}

/* Returns message buffer number bufId, or NULL if out of range. */
TRKBuffer *TRKGetBuffer(s32 bufId) {
    TRKBuffer *buffer;

    buffer = NULL;
    if ((bufId >= 0) && (bufId < TRK_MSG_BUFFER_COUNT)) {
        buffer = &gTRKMsgBufs[bufId];
    }
    return buffer;
}

/* Finds the first message buffer that is not in use, marks it in use and returns it
   through *buffer and its index through *bufferID. Returns 0, or 0x300 if all are busy. */
s32 TRKGetFreeBuffer(s32 *bufferID, TRKBuffer **buffer) {
    TRKBuffer *buf;
    s32 err = TRK_ERR_NO_BUFFER;
    s32 i;

    *buffer = NULL;
    for (i = 0; i < TRK_MSG_BUFFER_COUNT; i++) {
        buf = NULL;
        if (i >= 0 && i < TRK_MSG_BUFFER_COUNT) {
            buf = &gTRKMsgBufs[i];
        }
        TRKAcquireMutex(buf);
        if (buf->inUse == 0) {
            buf->length = 0;
            err = 0;
            buf->position = 0;
            buf->inUse = 1;
            *buffer = buf;
            *bufferID = i;
            i = TRK_MSG_BUFFER_COUNT;
        }
        TRKReleaseMutex(buf);
    }
    if (err == TRK_ERR_NO_BUFFER) {
        usr_puts_serial("ERROR : No buffer available\n");
    }
    return err;
}

#pragma push
#pragma optimization_level 4
/* Creates each message buffer's mutex and clears its in-use flag. */
s32 TRKInitializeMessageBuffers(void) {
    u32 zero = 0;
    s32 i;

    for (i = 0; i < TRK_MSG_BUFFER_COUNT; i++) {
        TRKBuffer *buffer = &gTRKMsgBufs[i];
        TRKInitializeMutex(buffer);
        TRKAcquireMutex(buffer);
        buffer->inUse = zero;
        TRKReleaseMutex(buffer);
    }

    return 0;
}
#pragma pop
