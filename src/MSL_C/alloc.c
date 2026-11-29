/* MSL C: the pooled heap behind malloc and free (alloc.c in the original library).
 * Requests up to 0x44 bytes come from fixed-size cell pools; larger ones from variable-size
 * blocks obtained with __sys_alloc. */

#include "common.h"

typedef struct MemBlock {
    struct MemBlock *prev;
    struct MemBlock *next;
    u32 largestFreeSize;
    u32 unkC;
    u32 unk10;
} MemBlock;

typedef struct FixPoolEntry {
    MemBlock *first;
    MemBlock *cur;
} FixPoolEntry;

void *memset(void *, s32, u32);
void __sys_free(s32 block);
static void FixBlock_construct(MemBlock *, MemBlock *, MemBlock *, s32, void *, u32);
static void *soft_allocate_from_var_pools(void **, u32, u32 *);
static void Block_link(MemBlock *, void *);
void deallocate_from_fixed_pools(); /* free passes only two of its three arguments */

/* Cell sizes of the fixed-size pools. */
extern u32 fix_pool_sizes[6];

/* Pool list heads; set up on the first malloc or free. */
u8 malloc_heap_state[56];
u8 malloc_initialized;

static inline void __pool_free(u8 *pools, void *ptr) {
    MemBlock *block;
    MemBlock *next;
    s32 ok;
    u32 size;
    u32 hdr;

    if (ptr == NULL) {
        return;
    }
    hdr = *(u32 *)((u8 *)ptr - 4);
    size = (hdr & 1) ? (*(u32 *)((u8 *)ptr - 8) & ~7) - 8 : *(u32 *)(hdr + 8);
    if (size <= 0x44) {
        deallocate_from_fixed_pools(pools, ptr);
        return;
    }
    block = (MemBlock *)(*(u32 *)((u8 *)ptr - 4) & ~1);
    Block_link(block, (u8 *)ptr - 8);
    ok = 0;
    if (!(block->unk10 & 2) && ((block->unk10 & ~7) == ((block->unkC & ~7) - 0x18))) {
        ok = 1;
    }
    if (ok != 0) {
        next = block->next;
        if (next == block) {
            next = NULL;
        }
        if (*(MemBlock **)pools == block) {
            *(MemBlock **)pools = next;
        }
        if (next != NULL) {
            next->prev = block->prev;
            next->prev->next = next;
        }
        block->next = NULL;
        block->prev = NULL;
        __sys_free((s32)block);
    }
}

void free(void *ptr) {
    u32 size;
    s32 ok;
    MemBlock *next;
    MemBlock **pools;

    if (!malloc_initialized) {
        memset(malloc_heap_state, 0, 0x34);
        malloc_initialized = 1;
    }
    pools = (MemBlock **)malloc_heap_state;
    if (ptr != NULL) {
        if ((*(u32 *)((u8 *)ptr - 4) & 1) == 0) {
            size = *(u32 *)(*(u32 *)((u8 *)ptr - 4) + 8);
        } else {
            size = (*(u32 *)((u8 *)ptr - 8) & ~7) - 8;
        }
        if (size <= 0x44) {
            deallocate_from_fixed_pools(pools, ptr);
            return;
        }
        {
            u8 *oldPtr = (u8 *)ptr;
            ptr = (void *)(*(u32 *)(oldPtr - 4) & ~1);
            Block_link(ptr, oldPtr - 8);
        }
        ok = 0;
        if (!(((MemBlock *)ptr)->unk10 & 2) && ((((MemBlock *)ptr)->unk10 & ~7) == ((((MemBlock *)ptr)->unkC & ~7) - 0x18))) {
            ok = 1;
        }
        if (ok != 0) {
            next = ((MemBlock *)ptr)->next;
            if (next == (MemBlock *)ptr) {
                next = NULL;
            }
            if (*pools == (MemBlock *)ptr) {
                *pools = next;
            }
            if (next != NULL) {
                next->prev = ((MemBlock *)ptr)->prev;
                next->prev->next = next;
            }
            ((MemBlock *)ptr)->next = NULL;
            ((MemBlock *)ptr)->prev = NULL;
            __sys_free((s32)ptr);
        }
    }
}
void *allocate_from_fixed_pools(u8 *, u32);
void *allocate_from_var_pools(u8 *, u32);
/* MSL malloc: lazily initializes the heap state, then allocates from the fixed-size pools (small) or variable-size pools (large). */
s32 malloc(u32 size) {
    void *heap;

    if (malloc_initialized == 0) {
        memset(malloc_heap_state, 0, 0x34);
        malloc_initialized = 1;
    }
    heap = malloc_heap_state;
    if (size == 0U) {
        return 0;
    }
    if (size > -0x31U) {
        return 0;
    }
    if (size <= 0x44U) {
        return (s32) allocate_from_fixed_pools(heap, size);
    }
    return (s32) allocate_from_var_pools(heap, size);
}

static inline void deallocate_from_var_pools(u8 *pools, void *ptr) {
    MemBlock *block;
    MemBlock *next;
    s32 ok;

    block = (MemBlock *)(*(u32 *)((u8 *)ptr - 4) & ~1);
    Block_link(block, (u8 *)ptr - 8);
    ok = 0;
    if (!(block->unk10 & 2) && ((block->unk10 & ~7) == ((block->unkC & ~7) - 0x18))) {
        ok = 1;
    }
    if (ok != 0) {
        next = block->next;
        if (next == block) {
            next = NULL;
        }
        if (*(MemBlock **)pools == block) {
            *(MemBlock **)pools = next;
        }
        if (next != NULL) {
            next->prev = block->prev;
            next->prev->next = next;
        }
        block->next = NULL;
        block->prev = NULL;
        __sys_free((s32)block);
    }
}

/* Returns a fixed-size allocation to its pool: pushes the chunk on its page's
   free list, reorders the page in the pool's list, and releases the page back
   to the parent allocator once all its chunks are free. */
void deallocate_from_fixed_pools(u8 *pools, void *ptr, u32 size) {
    u32 poolIdx;
    u32 *chunk;
    MemBlock *page;
    FixPoolEntry *pool;
    MemBlock *parent;
    MemBlock *next;
    s32 isEmpty;
    poolIdx = 0;
    while (size > fix_pool_sizes[poolIdx]) poolIdx++;
    chunk = (u32 *)((u8 *)ptr - 4);
    page = (MemBlock *)chunk[0];
    pool = (FixPoolEntry *)(pools + 4 + poolIdx * 8);
    if (page->unkC == 0 && pool->cur != page) {
        if (pool->first == page) {
            pool->cur = pool->cur->prev;
            pool->first = pool->first->prev;
        } else {
            page->prev->next = page->next;
            page->next->prev = page->prev;
            page->next = pool->cur;
            page->prev = page->next->prev;
            page->prev->next = page;
            page->next->prev = page;
            pool->cur = page;
        }
    }
    chunk[1] = page->unkC;
    page->unkC = (u32)chunk;
    if (--page->unk10 == 0) {
        if (pool->cur == page) pool->cur = page->next;
        if (pool->first == page) pool->first = page->prev;
        page->prev->next = page->next;
        page->next->prev = page->prev;
        if (pool->cur == page) pool->cur = NULL;
        if (pool->first == page) pool->first = NULL;
        parent = (MemBlock *)(((u32 *)page)[-1] & ~1);
        Block_link(parent, (u8 *)page - 8);
        isEmpty = 0;
        if (!(parent->unk10 & 2) && ((parent->unk10 & ~7) == ((parent->unkC & ~7) - 0x18))) isEmpty = 1;
        if (isEmpty != 0) {
            next = parent->next;
            if (next == parent) next = NULL;
            if (*(MemBlock **)pools == parent) *(MemBlock **)pools = next;
            if (next != NULL) { next->prev = parent->prev; next->prev->next = next; }
            parent->next = NULL;
            parent->prev = NULL;
            __sys_free((s32)parent);
        }
    }
}

#pragma use_lmw_stmw on
/* Allocates one fixed-size cell of at least `request_size` bytes: picks the
   smallest size class, takes a cell from that class's current block, and
   builds a new block from the variable pools when none has free cells. */
void *allocate_from_fixed_pools(u8 *heap, u32 request_size) {
    s32 class_idx;
    FixPoolEntry *entry;
    MemBlock *blk;
    u8 *pool;
    u32 count;
    u32 maxcount;
    u32 avail;
    u32 word;
    u32 size;
    MemBlock *freeblock;
    pool = heap;
    class_idx = 0;
    while (request_size > fix_pool_sizes[class_idx]) class_idx++;
    entry = (FixPoolEntry *)(pool + class_idx * 8 + 4);
    if (entry->cur == NULL || entry->cur->unkC == 0) {
        count = 0xFEC / (fix_pool_sizes[class_idx] + 4);
        if (count > 0x100) count = 0x100;
        maxcount = count;
        while (count >= 0xA) {
            blk = (MemBlock *)soft_allocate_from_var_pools((void **)pool, count * (fix_pool_sizes[class_idx] + 4) + 0x14, &avail);
            if (blk != NULL) break;
            if (avail > 0x14) count = (avail - 0x14) / (fix_pool_sizes[class_idx] + 4);
            else count = 0;
        }
        if (blk == NULL && count < maxcount) {
            blk = (MemBlock *)allocate_from_var_pools(pool, maxcount * (fix_pool_sizes[class_idx] + 4) + 0x14);
            if (blk == NULL) return NULL;
        }
        word = *(u32 *)((u8 *)blk - 4);
        if ((word & 1) == 0) size = ((MemBlock *)word)->largestFreeSize;
        else size = ((*(u32 *)((u8 *)blk - 8)) & ~7) - 8;
        if (entry->cur == NULL) {
            entry->cur = blk;
            entry->first = blk;
        }
        FixBlock_construct(blk, entry->first, entry->cur, class_idx, (u8 *)blk + 0x14, size - 0x14);
        entry->cur = blk;
    }
    freeblock = (MemBlock *)entry->cur->unkC;
    entry->cur->unkC = (u32)freeblock->next;
    entry->cur->unk10++;
    if (entry->cur->unkC == 0) {
        entry->cur = entry->cur->next;
        entry->first = entry->first->next;
    }
    return (u8 *)freeblock + 4;
}
static void FixBlock_construct(MemBlock *ths, MemBlock *prevBlock, MemBlock *nextBlock, s32 index, void *chunk, u32 chunk_size)
{
    u32 size = fix_pool_sizes[index];
    u32 stride;
    u32 count;
    u32 i;
    char *node = (char *)chunk;
    char *next;
    ths->prev = prevBlock;
    ths->next = nextBlock;
    stride = size + 4;
    i = 0;
    count = chunk_size / stride;
    prevBlock->next = ths;
    nextBlock->prev = ths;
    ths->largestFreeSize = size;
    for (; i < count - 1; i++) {
        next = node + stride;
        *(void **)node = ths;
        *(char **)(node + 4) = next;
        node = next;
    }
    *(void **)node = ths;
    *(void **)(node + 4) = 0;
    ths->unkC = (u32)chunk;
    ths->unk10 = 0;
}

u32 *Block_subBlock(u8 *, u32);
static void *soft_allocate_from_var_pools(void **poolHead, u32 size, u32 *largestAvailable) {
    // Searches the circular variable-size pool list for a block and returns its payload.
    MemBlock *pool;
    u8 *allocatedBlock;

    size = (size + 0xF) & ~7;
    if (size < 0x50) {
        size = 0x50;
    }
    *largestAvailable = 0;
    pool = (MemBlock *)*poolHead;
    if (pool == NULL) {
        return NULL;
    }
    do {
        if (size <= pool->largestFreeSize) {
            allocatedBlock = (u8 *)Block_subBlock((u8 *)pool, size);
            if (allocatedBlock != NULL) {
                *poolHead = pool;
                goto found;
            }
        }
        if (pool->largestFreeSize > 8 && *largestAvailable < pool->largestFreeSize - 8) {
            *largestAvailable = pool->largestFreeSize - 8;
        }
        pool = pool->next;
    } while (pool != (MemBlock *)*poolHead);
    return NULL;
found:
    return allocatedBlock + 8;
}

static inline void SubBlock_clear_flag(u32 *ths, s32 mask)
{
    *ths &= mask;
}

#pragma push
#pragma opt_propagation off
#pragma dont_inline on
/* Merges the free block that follows block into block, unlinking the absorbed block from the free list at head. */
static void SubBlock_merge_next(u32 *block, u32 *head)
{
  u32 nextHeader;
  u32 mergedSize;
  u32 size;
  u32 *afterNext;
  u32 *next;
  size = (*block) & (~7);
  next = (u32 *) (((u8 *) block) + size);
  nextHeader = next[0];
  if (nextHeader & 2)
  {
    return;
  }
  mergedSize = size + (nextHeader & (~7));
  *block &= 7;
  *block |= mergedSize & (~7);
  if (!((*block) & 2))
  {
    *((u32 *) ((((u8 *) block) + mergedSize) - 4)) = mergedSize;
  }
  afterNext = (u32 *) (((u8 *) block) + mergedSize);
  if (!((*block) & 2))
  {
    char m = -5;
    *afterNext &= m;
  }
  else
  {
    *afterNext |= 4;
  }
  if ((*head) == ((u32) next))
  {
    *head = ((u32 *) (*head))[3];
  }
  if ((*head) == ((u32) next))
  {
    *head = 0;
  }
  ((u32 *) next[3])[2] = next[2];
    ((u32 *) next[2])[3] = next[3];
  }
#pragma pop
static inline void SubBlock_set_free(MemBlock *ths)
{
    u32 size = *(u32 *)ths;

    {
        char m = -3;
        *(u32 *)ths = size & m;
    }
    size &= ~7;
    {
        char m = -5;
        *(u32 *)((u8 *)ths + size) &= m;
    }
    *(u32 *)((u8 *)ths + size - 4) = size;
}

static inline MemBlock *SubBlock_merge_prev(MemBlock *ths, MemBlock **start)
{
    u32 prevsz;
    MemBlock *p;
    u32 size;

    if (!(*(u32 *)ths & 4)) {
        prevsz = ((u32 *)ths)[-1];
        if (prevsz & 2) {
            return ths;
        }
        p = (MemBlock *)((u8 *)ths - prevsz);
        *(u32 *)p &= 7;
        *(u32 *)p |= (prevsz + (*(u32 *)ths & ~7)) & ~7;
        if (!(*(u32 *)p & 2)) {
            size = prevsz + (*(u32 *)ths & ~7);
            *(u32 *)((u8 *)p + size - 4) = size;
        }
        if (*start == ths) {
            *start = (MemBlock *)(*start)->unkC;
        }
                  ((MemBlock *)ths->unkC)->largestFreeSize = ths->largestFreeSize;
                  ((MemBlock *)((MemBlock *)ths->unkC)->largestFreeSize)->unkC = ths->unkC;
        return p;
    }
    return ths;
}

#pragma push
#pragma opt_propagation off
/* MSL allocator: inserts a freed sub-block into the circular free list of its parent block, merging with neighbours and updating the block's largest-free-size. */
static void Block_link(MemBlock *block, void *subBlock)
{
    MemBlock *sb = (MemBlock *)subBlock;
    MemBlock **freeList;

    SubBlock_set_free(sb);
    freeList = (MemBlock **)((u8 *)block + (block->unkC & ~7) - 4);
    if (*freeList != NULL) {
                  sb->largestFreeSize = (*freeList)->largestFreeSize;
                  ((MemBlock *)sb->largestFreeSize)->unkC = (u32)sb;
        sb->unkC = (u32)*freeList;
                  (*freeList)->largestFreeSize = (u32)sb;
        *freeList = sb;
        *freeList = SubBlock_merge_prev(*freeList, freeList);
        SubBlock_merge_next((u32 *)*freeList, (u32 *)freeList);
    } else {
        *freeList = sb;
                  sb->largestFreeSize = (u32)sb;
        sb->unkC = (u32)sb;
    }
          if (block->largestFreeSize < (*(u32 *)*freeList & ~7)) {
                  block->largestFreeSize = *(u32 *)*freeList & ~7;
    }
}
#pragma pop
