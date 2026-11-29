/* Dolphin SDK GX library: initialization and the default texture region callbacks. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>


s32 GXGetTexObjFmt(void *);
static void *__GXDefaultTexRegionCallback(void *t_obj) {
    s32 type = GXGetTexObjFmt(t_obj);
    /* byte cursor kept (a GXData * cursor changes the code): 0x2C8/0x2CC nextTexRgn/nextTexRgnCI, 0x208/0x288 TexRegions/TexRegionsCI */
    u8 *p;
    if (type != 8 && type != 9 && type != 10) {
        u32 cnt;
        u32 idx;
        p = gx;
        cnt = *(u32 *)(p + 0x2C8);
        idx = cnt & 7;
        *(u32 *)(p + 0x2C8) = cnt + 1;
        return p + (0x208 + (idx << 4));
    } else {
        u32 cnt;
        u32 idx;
        p = gx;
        cnt = *(u32 *)(p + 0x2CC);
        idx = cnt & 3;
        *(u32 *)(p + 0x2CC) = cnt + 1;
        return p + (0x288 + (idx << 4));
    }
}

static void *__GXDefaultTlutRegionCallback(u32 idx) {
    if (idx < 0x14) {
        return __GXData->TlutRegions[idx];
    } else {
        return 0;
    }
}
