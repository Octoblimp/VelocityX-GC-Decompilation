#ifndef DOLPHIN_OS_OSCACHE_H
#define DOLPHIN_OS_OSCACHE_H

/* L1/L2 and locked-cache control (the SDK's OSCache.h). */

#include <dolphin/types.h>

void DCEnable(void);
void DCInvalidateRange(void *addr, u32 nBytes);
void DCFlushRange(void *addr, u32 nBytes);
void DCStoreRange(void *addr, u32 nBytes);
void DCFlushRangeNoSync(void *addr, u32 nBytes);
void DCZeroRange(void *addr, u32 nBytes);

void ICInvalidateRange(void *addr, u32 nBytes);
void ICFlashInvalidate(void);
void ICEnable(void);

#define LC_BASE_PREFIX 0xE000
#define LC_BASE        (LC_BASE_PREFIX << 16)
#define LC_MAX_DMA_BLOCKS 128
#define LC_MAX_DMA_BYTES  (LC_MAX_DMA_BLOCKS * 32)

void LCEnable(void);
void LCDisable(void);
void LCStoreBlocks(void *destAddr, void *srcAddr, u32 numBlocks);
u32 LCStoreData(void *destAddr, void *srcAddr, u32 nBytes);
void LCQueueWait(u32 len);

void __OSCacheInit(void);

#endif
