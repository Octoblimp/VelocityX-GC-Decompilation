/* Loading of data chunk files: a block of data plus a table of pointer slots to relocate after loading. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"

s32 Allocate();
void Deallocate();
void File_Close();
s32 File_Open(s32, s32, s32, s32);
u32 File_Read();

/* Compiler settings this file was built with. */
#pragma pool_data off

void UpdatePointers(u32 *offsets, u32 count, u8 *base)
{
    u32 i;

    /* Relocates a block loaded at base: adds base to each pointer slot listed by its offset. */
    for (i = 0; i < count; i++) {
        *(u32 *)(base + offsets[i]) += (u32)base;
    }
}

/* Loads a data chunk file: a header (pointer-fixup count, data size), the
   fixup offset table, then the data, which is relocated in place by
   UpdatePointers. Returns the data or NULL on failure. */
void *LoadDataChunkFile(s32 path) {
    s32 fd;
    struct {
        long numOffsets;
        u32 dataSize;
    } header;
    u32 *offsets;
    u8 *data;
    u32 count;

    fd = File_Open(0, path, 0, 0);
    if (fd == -1) {
        return 0;
    }

    header.dataSize = 0;
    header.numOffsets = 0;
    File_Read(fd, (void *)8, &header);

    data = (u8 *)Allocate(header.dataSize, 0, "");
    offsets = (u32 *)Allocate(header.numOffsets * 4, 0, "");

    if (File_Read(fd, (void *)(header.numOffsets * 4), offsets) == 0) {
        return 0;
    }
    if (File_Read(fd, (void *)header.dataSize, data) == 0) {
        return 0;
    }

    File_Close(fd);

    count = header.numOffsets;
    UpdatePointers(offsets, count, data);

    Deallocate(offsets);
    return data;
}
