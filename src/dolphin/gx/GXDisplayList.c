/* Dolphin SDK GX library: display list calls. */

#include "common.h"
#include <dolphin/gx/GXPriv.h>

/* State block fields used by GXCallDisplayList. */

/* Flushes pending GX state, then writes a "call display list" command (opcode 0x40, address, byte count) to the GX FIFO. */
void GXCallDisplayList(void *list, u32 nbytes)
{
  if (__GXData->dirtyState != 0)
  {
    __GXSetDirtyState();
  }
  if (*(u32 *)&__GXData->vNumNot == 0) /* vNumNot and bpSentNot both clear */
  {
    __GXSendFlushPrim();
  }
  GXWGFifo.u8 = 0x40;
  GXWGFifo.u32 = (u32)list;
  GXWGFifo.u32 = nbytes;
}
