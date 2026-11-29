/* MSL C: FILE buffer flushing and setup (buffer_io.c in the original library). */

#include "common.h"

/* FILE, with only the fields these functions use named. */
typedef struct FlushFile {
    unsigned long handle;
    unsigned char pad04[0x14];
    unsigned long position;
    unsigned char *buffer;
    unsigned long buffer_size;
    unsigned char *buffer_ptr;
    unsigned long buffer_len;
    unsigned long buffer_alignment;
    unsigned long pad30;
    unsigned long buffer_pos;
    unsigned char pad38[8];
    int (*write_proc)(unsigned long, unsigned char *, unsigned long *, void *);
    unsigned long pad44;
    void *ref;
} FlushFile;


s32 __flush_buffer(u8 *p, s32 *bytes_flushed) {
    FlushFile *file = (FlushFile *)p;
    unsigned long pending = file->buffer_ptr - file->buffer;
    int status;

    /* Write out any buffered bytes, then reset the buffer for the next chunk of data. */
    if (pending != 0) {
        file->buffer_len = pending;
        status = file->write_proc(file->handle, file->buffer, &file->buffer_len, file->ref);
        if (bytes_flushed != 0) {
            *bytes_flushed = file->buffer_len;
        }
        if (status != 0) {
            return status;
        }
        file->position += file->buffer_len;
    }
    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size;
    file->buffer_len -= file->position & file->buffer_alignment;
    file->buffer_pos = file->position;
    return 0;
}

/* Resets a FILE's buffer for a fresh fill: pointer to start, length aligned to the file position. */
void __prep_buffer(void *filePtr)
{
    FlushFile *file = (FlushFile *)filePtr;
    file->buffer_ptr = file->buffer;
    file->buffer_len = file->buffer_size;
    file->buffer_len = file->buffer_len - (file->position & file->buffer_alignment);
    file->buffer_pos = file->position;
}
