/* Dolphin SDK OS library: first-fit heaps carved out of the arena. */

#include <dolphin/os.h>

volatile OSHeapHandle __OSCurrHeap = -1;

/* Every block starts with a 32-byte header; the free and allocated lists are doubly linked. */
typedef struct Cell {
    struct Cell *prev; /* 0x00 */
    struct Cell *next; /* 0x04 */
    s32 size;          /* 0x08: including the header */
} Cell;

typedef struct HeapDesc {
    s32 size;        /* 0x00: < 0 while the slot is unused */
    Cell *free;      /* 0x04: sorted by address */
    Cell *allocated; /* 0x08 */
} HeapDesc;

#define HEADERSIZE   32u
#define MINOBJSIZE   64u

static HeapDesc *HeapArray;
static s32 NumHeaps;
static u32 ArenaStart;
static u32 ArenaEnd;

/* Pushes a cell onto the front of a list; returns the new head. */
static inline Cell *DLAddFront(Cell *list, Cell *cell) {
    cell->next = list;
    cell->prev = NULL;
    if (list) {
        list->prev = cell;
    }
    return cell;
}

/* Unlinks a cell from a list; returns the new head. */
static inline Cell *DLExtract(Cell *list, Cell *cell) {
    if (cell->next) {
        cell->next->prev = cell->prev;
    }
    if (cell->prev == NULL) {
        return cell->next;
    }
    cell->prev->next = cell->next;
    return list;
}

/* Inserts a free cell into the address-ordered list, merging it with the neighbouring free cells.
   Returns the new head of the list. */
static Cell *DLInsert(Cell *list, Cell *cell) {
    Cell *prev;
    Cell *next;

    for (next = list, prev = NULL; next; prev = next, next = next->next) {
        if (cell <= next) {
            break;
        }
    }

    cell->next = next;
    cell->prev = prev;
    if (next) {
        next->prev = cell;
        if ((char *)cell + cell->size == (char *)next) {
            cell->size += next->size;
            cell->next = next = next->next;
            if (next) {
                next->prev = cell;
            }
        }
    }
    if (prev) {
        prev->next = cell;
        if ((char *)prev + prev->size == (char *)cell) {
            prev->size += cell->size;
            prev->next = next;
            if (next) {
                next->prev = prev;
            }
        }
        return list;
    }
    return cell;
}

/* First fit: takes the whole cell if the rest would be too small for a block, else splits it. */
void *OSAllocFromHeap(OSHeapHandle heap, u32 size) {
    HeapDesc *hd;
    Cell *cell;
    Cell *newCell;
    s32 leftoverSize;

    hd = &HeapArray[heap];
    size += HEADERSIZE;
    size = OSRoundUp32B(size);
    for (cell = hd->free; cell != NULL; cell = cell->next) {
        if ((s32)size <= cell->size) {
            break;
        }
    }
    if (cell == NULL) {
        return NULL;
    }
    leftoverSize = cell->size - (s32)size;
    if (leftoverSize < MINOBJSIZE) {
        hd->free = DLExtract(hd->free, cell);
    } else {
        cell->size = (s32)size;
        newCell = (Cell *)((char *)cell + size);
        newCell->size = leftoverSize;
        newCell->prev = cell->prev;
        newCell->next = cell->next;
        if (newCell->next != NULL) {
            newCell->next->prev = newCell;
        }
        if (newCell->prev != NULL) {
            newCell->prev->next = newCell;
        } else {
            hd->free = newCell;
        }
    }
    hd->allocated = DLAddFront(hd->allocated, cell);
    return (char *)cell + HEADERSIZE;
}

void OSFreeToHeap(OSHeapHandle heap, void *ptr) {
    HeapDesc *hd;
    Cell *cell;

    cell = (Cell *)((char *)ptr - HEADERSIZE);
    hd = &HeapArray[heap];
    hd->allocated = DLExtract(hd->allocated, cell);
    hd->free = DLInsert(hd->free, cell);
}

OSHeapHandle OSSetCurrentHeap(OSHeapHandle heap) {
    OSHeapHandle prev = __OSCurrHeap;
    __OSCurrHeap = heap;
    return prev;
}

/* Puts the heap descriptors at the start of the arena and returns the aligned start of what is left. */
void *OSInitAlloc(void *arenaStart, void *arenaEnd, int maxHeaps) {
    u32 arraySize = maxHeaps * sizeof(HeapDesc);
    s32 i;
    HeapDesc *hd;

    HeapArray = (HeapDesc *)arenaStart;
    NumHeaps = maxHeaps;

    for (i = 0; i < NumHeaps; i++) {
        hd = &HeapArray[i];
        hd->size = -1;
        hd->free = hd->allocated = NULL;
    }

    __OSCurrHeap = -1;

    arenaStart = (void *)((u8 *)HeapArray + arraySize);
    arenaStart = (void *)OSRoundUp32B(arenaStart);
    ArenaStart = (u32)arenaStart;

    ArenaEnd = OSRoundDown32B(arenaEnd);

    return arenaStart;
}

/* Makes [start, end) one free cell of the first unused heap slot; returns the slot, or -1. */
OSHeapHandle OSCreateHeap(void *start, void *end) {
    OSHeapHandle heap;
    HeapDesc *hd;
    Cell *cell;

    start = (void *)OSRoundUp32B(start);
    end = (void *)OSRoundDown32B(end);
    for (heap = 0; heap < NumHeaps; heap++) {
        hd = &HeapArray[heap];
        if (hd->size < 0) {
            hd->size = (u32)end - (u32)start;
            cell = (Cell *)start;
            cell->prev = NULL;
            cell->next = NULL;
            cell->size = hd->size;
            hd->free = cell;
            hd->allocated = NULL;
            return heap;
        }
    }
    return -1;
}
