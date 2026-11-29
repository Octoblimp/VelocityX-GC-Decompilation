/* MSL C: fflush and fclose (file_io.c in the original library). */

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

void free(void *ptr);
s32 __flush_buffer(u8 *p, s32 *bytes_flushed);
s32 __flush_all(void);
s32 ftell(void *);
#pragma inline_depth(0)
/* MSL fflush: flushes the stream's write buffer (or all streams if stream is NULL); returns 0 on success, -1 on error. */
s32 fflush(void *stream) {
    MSLFile *file = (MSLFile *)stream;
    s32 pos;

    if (file == NULL) {
        return __flush_all();
    }
    if (file->state.error || file->mode.file_kind == 0) {
        return -1;
    }
    if (file->mode.io_mode == 1) {
        return 0;
    }
    if (file->state.io_state >= 3) {
        file->state.io_state = 2;
    }
    if (file->state.io_state == 2) {
        file->buffer_len = 0;
    }
    if (file->state.io_state != 1) {
        file->state.io_state = 0;
        return 0;
    }
    pos = (file->mode.file_kind != 1) ? 0 : ftell(file);
    if (__flush_buffer((u8 *)file, NULL) != 0) {
        file->state.error = 1;
        file->buffer_len = 0;
        return -1;
    }
    file->state.io_state = 0;
    file->position = pos;
    file->buffer_len = 0;
    return 0;
}
/* MSL fclose: flushes and closes the stream, frees its buffer if allocated; returns 0 on success, nonzero on failure. */
s32 fclose(u8 *stream)
{
    MSLFile *file = (MSLFile *)stream;
    s32 flush_result;
    s32 close_result;
    s32 failed;

    if (file == NULL) {
        return -1;
    }
    if (!file->mode.file_kind) {
        return 0;
    }
    flush_result = fflush(file);
    close_result = file->close_proc(file->handle);
    file->mode.file_kind = 0;
    file->handle = 0;
    if (file->state.free_buffer) {
        free(file->buffer);
    }
    failed = 0;
    if ((flush_result != 0) || (close_result != 0)) {
        failed = 1;
    }
    return (-failed | failed) >> 31;
}
