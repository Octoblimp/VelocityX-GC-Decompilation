/* MSL C: fseek and ftell (FILE_POS.c in the original library). */

#include "common.h"

typedef struct MSLFile {
    u32 handle;
    struct {
        u32 open_mode : 2;
        u32 io_mode : 3;
        u32 buffer_mode : 2;
        u32 file_kind : 3;
        u32 file_orientation : 2;
        u32 binary_io : 1;
    } mode;
    struct {
        u8 io_state : 3;
        u8 free_buffer : 1;
        u8 eof;
        u8 error;
    } state;
    u8 pad0B[0x18 - 0xB];
    u32 position;
    u8 *buffer;
    u32 buffer_size;
    u8 *buffer_ptr;
    u32 buffer_len;
    u8 pad2C[0x34 - 0x2C];
    u32 buffer_pos;
    s32 (*position_proc)(u32, u32 *, s32, u32);
    u8 pad3C[0x44 - 0x3C];
    s32 (*close_proc)(u32);
    u32 ref;
} MSLFile;

s32 __flush_buffer(u8 *p, s32 *bytes_flushed);

s32 _fseek();
/* Standard C fseek: repositions the stream (locking wrapper around _fseek). */
int fseek(MSLFile *stream, u32 offset, s32 whence) {
    return _fseek(stream, offset, whence);
}

/* MSL fseek: repositions the stream. whence is 0 (SEEK_SET), 1 (SEEK_CUR) or 2 (SEEK_END);
   flushes pending writes, then reuses the read buffer if the target is inside it,
   otherwise calls the file's position_proc. Returns 0, or -1 with errno = 0x28 on error. */
s32 _fseek(MSLFile *file, u32 offset, s32 whence) {
    extern s32 errno;
    u32 io_state;
    u32 kind;
    s32 cur_pos;

    if (file->mode.file_kind != 1 || file->state.error != 0) {
        errno = 0x28;
        return -1;
    }
    if (file->state.io_state == 1) {
        if (__flush_buffer((u8 *)file, NULL) != 0) {
            file->state.error = 1;
            file->buffer_len = 0;
            errno = 0x28;
            return -1;
        }
    }
    if (whence == 1) {
        /* SEEK_CUR: convert to an absolute offset (inlined ftell) */
        whence = 0;
        kind = file->mode.file_kind;
        if (!(kind == 1 || kind == 2) || file->state.error != 0) {
            errno = 0x28;
            cur_pos = -1;
        } else {
            io_state = file->state.io_state;
            if (io_state == 0) {
                cur_pos = file->position;
            } else {
                cur_pos = file->buffer_pos + (file->buffer_ptr - file->buffer);
                if (io_state >= 3) {
                    cur_pos -= io_state - 2;
                }
            }
        }
        offset += cur_pos;
    }
    if (whence != 2 && file->mode.io_mode != 3 &&
        (file->state.io_state == 2 || file->state.io_state == 3)) {
        if (offset >= file->position || offset < file->buffer_pos) {
            file->state.io_state = 0;
        } else {
            file->buffer_ptr = file->buffer + (offset - file->buffer_pos);
            file->buffer_len = file->position - offset;
            file->state.io_state = 2;
        }
    } else {
        file->state.io_state = 0;
    }
    if (file->state.io_state == 0) {
        if (file->position_proc != NULL &&
            file->position_proc(file->handle, &offset, whence, file->ref) != 0) {
            file->state.error = 1;
            file->buffer_len = 0;
            errno = 0x28;
            return -1;
        }
        file->state.eof = 0;
        file->position = offset;
        file->buffer_len = 0;
    }
    return 0;
}

/* MSL ftell: returns the current stream position, or -1 (errno 0x28) if the stream isn't a valid open file. */
s32 ftell(void *stream) {
    extern s32 errno;
    MSLFile *file = (MSLFile *)stream;
    s32 pos;
    u32 ioState;
    u32 fileKind;

    fileKind = file->mode.file_kind;
    if (!((fileKind == 1) || (fileKind == 2)) || (file->state.error != 0)) {
        errno = 0x28;
        return -1;
    }
    ioState = file->state.io_state;
    if (ioState == 0) {
        return file->position;
    }
    pos = file->buffer_pos + (file->buffer_ptr - file->buffer);
    if (ioState >= 3U) {
        return pos - (ioState - 2);
    }
    return pos;
}
