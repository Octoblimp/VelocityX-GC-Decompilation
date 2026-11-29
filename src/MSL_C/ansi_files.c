/* MSL C: the standard FILE table and the flush/close-all helpers (ansi_files.c in the original
 * library). */

#include "common.h"

void free(void *ptr);

typedef s32 (*__io_proc)(u32 handle, u8 *buffer, u32 *count, void *idle_proc);
typedef s32 (*__close_proc)(u32 handle);

s32 __read_console(u32 handle, u8 *buffer, u32 *count, void *idle_proc);
s32 __write_console(u32 handle, u8 *buffer, u32 *count, void *idle_proc);
s32 __close_console(u32 handle);

/* MSL FILE (0x50 bytes). */
typedef struct _FILE {
    u32 handle;
    struct {
        u32 open_mode : 2;
        u32 io_mode : 3;     /* 1 read, 2 write */
        u32 buffer_mode : 2; /* 0 full, 1 line, 2 none */
        u32 file_kind : 3;   /* 2 console */
        u32 file_orientation : 2;
        u32 binary_io : 1;
    } mode;
    struct {
        u32 io_state : 3;
        u32 free_buffer : 1;
        u8 eof;
        u8 error;
    } state;
    u8 is_dynamically_allocated;
    char char_buffer;
    char char_buffer_overflow;
    char ungetc_buffer[2];
    u16 ungetwc_buffer[2];
    u32 position;
    u8 *buffer;
    u32 buffer_size;
    u8 *buffer_ptr;
    u32 buffer_len;
    u32 buffer_alignment;
    u32 saved_buffer_len;
    u32 buffer_pos;
    void *position_proc;
    __io_proc read_proc;
    __io_proc write_proc;
    __close_proc close_proc;
    void *idle_proc;
    struct _FILE *next_file_struct;
} FILE;

#define console_buff_size 256

static u8 stdin_buff[console_buff_size];
static u8 stdout_buff[console_buff_size];
static u8 stderr_buff[console_buff_size];

/* stdin, stdout, stderr and one spare entry, chained through next_file_struct. */
FILE __files[4] = {
    {0, {0, 1, 1, 2, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, {0, 0}, {0, 0}, 0, stdin_buff, console_buff_size,
     stdin_buff, 0, 0, 0, 0, NULL, __read_console, __write_console, __close_console, NULL, &__files[1]},
    {1, {0, 2, 1, 2, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, {0, 0}, {0, 0}, 0, stdout_buff, console_buff_size,
     stdout_buff, 0, 0, 0, 0, NULL, __read_console, __write_console, __close_console, NULL, &__files[2]},
    {2, {0, 2, 0, 2, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, {0, 0}, {0, 0}, 0, stderr_buff, console_buff_size,
     stderr_buff, 0, 0, 0, 0, NULL, __read_console, __write_console, __close_console, NULL, &__files[3]},
};

s32 fflush(void *);
/* MSL FILE list node: only the fields used by __flush_all. */
typedef struct FileNode {
    u8 pad_00[4];
    u16 stateBits;          /* bits 6-8: buffer/IO state; nonzero means it may need flushing */
    u8 pad_06[0x46];
    struct FileNode *next;
} FileNode;
/* MSL: flushes every open FILE in the __files list; returns -1 if any flush failed, else 0. */
s32 __flush_all(void) {
    s32 result = 0;
    FileNode *file = (FileNode *)__files;
    while (file != NULL) {
        if (((file->stateBits >> 6U) & 7) && (fflush(file) != 0)) {
            result = -1;
        }
        file = file->next;
    }
    return result;
}

/* MSL: closes every open FILE in the __files list and frees dynamically allocated ones. */
void __close_all(void) {
    s32 fclose(u8 *);
    u8 *file = (u8 *)__files;
    while (file != 0) {
        u8 *closing;
        if ((*(u16 *)(file + 4) >> 6) & 7) {
            fclose(file);
        }
        closing = file;
        file = *(u8 **)(file + 0x4C);
        if (closing[0xC] != 0) {
            free(closing);
        } else {
            ((volatile struct { u16 a : 7; u16 mode : 3; u16 b : 6; } *)(closing + 4))->mode = 3;
            if (file != 0 && file[0xC] != 0) {
                *(void **)(closing + 0x4C) = 0;
            }
        }
    }
}
