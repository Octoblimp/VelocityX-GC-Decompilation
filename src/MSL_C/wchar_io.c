/* MSL C: fwide (wchar_io.c in the original library). */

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
    u8 pad1C[0x28 - 0x1C];
    u32 buffer_len;
} MSLFile;

/* Sets or queries a stream's orientation: mode > 0 makes it wide (2), mode < 0 makes it
   byte-oriented (1), 0 only queries. Returns > 0 if wide, < 0 if byte, 0 if unset. */
int fwide(MSLFile *file, int mode) {
    if (file == 0 || file->mode.file_kind == 0) {
        return 0;
    }
    switch (file->mode.file_orientation) {
    case 0:
        if (mode > 0) {
            file->mode.file_orientation = 2;
        } else if (mode < 0) {
            file->mode.file_orientation = 1;
        }
        return mode;
    case 2:
        return 1;
    case 1:
        return -1;
    }
    /* unreachable for valid orientations; the original returns the stream pointer here */
    return (int)file;
}
