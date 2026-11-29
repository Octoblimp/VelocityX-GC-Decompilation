/* Basic types for this decompilation (CodeWarrior conventions). Agents add structs and prototypes here or in
 * new headers next to it. */
#ifndef COMMON_H
#define COMMON_H

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed long s32;
typedef unsigned long u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#ifndef NULL
#define NULL ((void*)0)
#endif


/* AI difficulty values and the script action record used to replace them. */
typedef enum GameDifficulty {
    GAME_DIFFICULTY_EASY = 0,
    GAME_DIFFICULTY_MEDIUM = 1,
    GAME_DIFFICULTY_HARD = 2,
    GAME_DIFFICULTY_VERY_HARD = 3
} GameDifficulty;

typedef struct AIScriptSwapAction {
    u32 scriptByDifficulty[4]; /* 0x00 */
    u32 targetCount;            /* 0x10 */
    u32 targetEntries[1];       /* 0x14 */
} AIScriptSwapAction;

typedef struct AIScriptSwapTarget {
    u8 pad_00[0x28];
    struct AIScriptCarAI *carAI; /* 0x28 */
    u8 pad_2C[0x14];
    u32 assignedScripts[4];     /* 0x40 */
} AIScriptSwapTarget;

typedef struct AIScriptCarAI {
    u8 pad_00[0x94];
    struct AIScriptCarAI *aiState; /* 0x94 */
    u8 pad_98[0x38];
    u32 *activeScript;          /* 0xD0 */
} AIScriptCarAI;

/* What machine drafts (m2c) use for what they can't tell yet: autopilot tries them as they are. */
#ifndef M2C_DEFINES
#define M2C_DEFINES
typedef s32 M2C_UNK;
typedef s8 M2C_UNK8;
typedef s16 M2C_UNK16;
typedef s32 M2C_UNK32;
#define M2C_FIELD(expr, type_ptr, offset) (*(type_ptr)((s8 *)(expr) + (offset)))
#define M2C_BITWISE(type, expr) ((type)(expr))
#define M2C_ERROR(desc) (0)
#define M2C_CARRY 0
#define M2C_OVERFLOW(a) (0)
#endif

/* A renderable geometry node with distance-based levels of detail. */
typedef struct LodGeometry {
    char pad_00[2];
    u16 lodCount;        /* 0x02 */
    u16 hidden;          /* 0x04: nonzero skips rendering */
    char pad_06[2];
    u8 *lods;            /* 0x08: lodCount entries of 0x18 bytes */
    f32 *lodDistances;   /* 0x0C: switch distances per LOD */
    char boxMin[0x0C];   /* 0x10 */
    f32 boundScale;      /* 0x1C */
    char boxMax[0x0C];   /* 0x20 */
    f32 radius;          /* 0x2C: bounding sphere radius */
    f32 center[3];       /* 0x30: bounding sphere centre */
} LodGeometry;

/* The boot ROM's launch signature (OSBootInfo at offset 0x20). */
typedef enum BootSignature {
    BOOT_SIGNATURE_JTAG = 0xE5207C22,
    BOOT_SIGNATURE_BOOTROM = 0x0D15EA5E
} BootSignature;

/* PAD protocol spec version values. */
#define BOOT_INFO_ADDRESS ((void *)0x80000000)

typedef enum DVDInitConstant {
    DVD_INTERRUPT = 0x15,
    OS_INTERRUPT_DI = 0x400,
    DI_INIT_CONTROL = 0x2A
} DVDInitConstant;

#define BOOT_INFO_ADDRESS ((void *)0x80000000)

typedef enum PADSpec {
    PAD_SPEC_0 = 0,
    PAD_SPEC_1 = 1,
    PAD_SPEC_2 = 2,
    PAD_SPEC_3 = 3,
    PAD_SPEC_4 = 4
} PADSpec;

/* Dolphin SDK CARD segment size, EXI transfer directions, and command bytes. */
#define CARD_SEG_SIZE         0x200
#define EXI_READ              0
#define EXI_WRITE             1
#define CARD_CMD_READ         0x52
#define CARD_CMD_SECTOR_ERASE 0xF1
#define CARD_CMD_PAGE_PROGRAM 0xF2
#define CARD_CMD_CHIP_ERASE   0xF4

typedef void (*CARDCallback)(s32 chan, s32 result);

/* Dolphin SDK SI steering wheel constants and per-channel control block (0x28 bytes). */
#define SI_TYPE_MASK                0xFFFF0000
#define SI_GC_STEERING              0x08000000
#define SI_STEERING_ERR_NO_STEERING -1
#define SI_STEERING_ERR_TRANSFER    -2

typedef struct SISteeringControl {
    u8 output[3];               /* 0x00 */
    u8 input[8];                /* 0x03 */
    u8 pad_0B;                  /* 0x0B */
    u32 outputBytes;            /* 0x0C */
    u32 inputBytes;             /* 0x10 */
    void (*callback)(s32, s32); /* 0x14 */
    s32 ret;                    /* 0x18 */
    u8 threadQueue[8];          /* 0x1C */
    void (*proc)(s32);          /* 0x24 */
} SISteeringControl;

/* Dolphin SDK DVD command block (0x30 bytes) and file handle (0x3C bytes). */
#define DVD_STATE_END           0
#define DVD_STATE_FATAL_ERROR  -1
#define DVD_STATE_CANCELED      10
#define DVD_RESULT_FATAL_ERROR -1
#define DVD_RESULT_CANCELED    -3

/* Disc ID (0x20 bytes), the first bytes of the disc and of low memory. */
typedef struct DVDDiskID {
    char gameName[4];  /* 0x00 */
    char company[2];   /* 0x04 */
    u8 diskNumber;     /* 0x06 */
    u8 gameVersion;    /* 0x07 */
    u8 streaming;      /* 0x08 */
    u8 streamingBufSize;
    u8 padding[22];
} DVDDiskID;

/* Low-memory boot information at 0x80000000 (the SDK's OSBootInfo). */
typedef struct OSBootInfo {
    DVDDiskID DVDDiskID;  /* 0x00 */
    u32 magic;            /* 0x20 */
    u32 version;          /* 0x24 */
    u32 memorySize;       /* 0x28 */
    u32 consoleType;      /* 0x2C */
    void *arenaLo;        /* 0x30 */
    void *arenaHi;        /* 0x34 */
    void *FSTLocation;    /* 0x38 */
    u32 FSTMaxLength;     /* 0x3C */
} OSBootInfo;

/* Disc boot block 2 (read from disc offset 0x420): where the FST is and where it goes in memory. */
typedef struct DVDBB2 {
    u32 bootFilePosition; /* 0x00 */
    s32 FSTPosition;      /* 0x04 */
    s32 FSTLength;        /* 0x08 */
    u32 FSTMaxLength;     /* 0x0C */
    void *FSTAddress;     /* 0x10: where the FST is loaded in memory */
    u32 userPosition;     /* 0x14 */
    u32 userLength;       /* 0x18 */
    u32 padding0;         /* 0x1C */
} DVDBB2;

typedef struct DVDCommandBlock {
    struct DVDCommandBlock *next; /* 0x00 */
    struct DVDCommandBlock *prev; /* 0x04 */
    u32 command;                  /* 0x08 */
    s32 state;                    /* 0x0C */
    u32 offset;                   /* 0x10 */
    u32 length;                   /* 0x14 */
    void *addr;                   /* 0x18 */
    u32 currTransferSize;         /* 0x1C */
    u32 transferredSize;          /* 0x20 */
    void *id;                     /* 0x24 */
    void (*callback)(s32, struct DVDCommandBlock *); /* 0x28 */
    void *userData;               /* 0x2C */
} DVDCommandBlock;

typedef struct DVDFileInfo {
    DVDCommandBlock cb;           /* 0x00 */
    u32 startAddr;                /* 0x30 */
    u32 length;                   /* 0x34 */
    void (*callback)(s32, struct DVDFileInfo *); /* 0x38 */
} DVDFileInfo;

/* Process table entry (0x28 bytes) and manager singleton. */
typedef struct SoundSequence {
    u8 pad_00[0x74];
    u32 flags;
    u8 pad_78[0x50];
    struct SoundSequence *queuedSequence;
    u8 pad_CC[4];
    s32 soundHandles[4];
} SoundSequence;

/* Node of the thing manager's active list. */
typedef struct ListedThing {
    u8 pad_00[0x74];
    u32 flags;                /* 0x74 */
    u8 pad_78[0x14];
    void **vtable;            /* 0x8C */
    u8 pad_90[0x14];
    struct ListedThing *next; /* 0xA4 */
} ListedThing;

/* Looker object: only its vtable is used. */
typedef struct LookerObject {
    void (**vtable)(void *, void *);
} LookerObject;

typedef struct ProcessEntry {
    void (*init)(void);           /* 0x00 */
    void (*heartbeat)(void);      /* 0x04 */
    void (*render)(void);         /* 0x08 */
    u32 flags;                    /* 0x0C: bit 0 = active when paused */
    s32 unk_10;                   /* 0x10 */
    s32 unk_14;                   /* 0x14 */
    char name[0x10];              /* 0x18 */
} ProcessEntry;

#define PROCESS_MAX 27 /* g_processManager is 0x444 bytes */
typedef struct ProcessManager {
    u32 count;                    /* 0x00 */
    char pad_04[8];               /* 0x04 */
    ProcessEntry entries[PROCESS_MAX]; /* 0x0C */
} ProcessManager;

/* Volume grid used to map world positions to cell indices. */
typedef struct VolHolder {
    f32 originX;                  /* 0x00 */
    f32 originY;                  /* 0x04 */
    f32 originZ;                  /* 0x08 */
    u8 pad_0C[8];
    void *cells;                  /* 0x10 */
    s32 *cellIndices;             /* 0x14 */
    u8 pad_18[8];
    f32 cellWidth;                /* 0x20 */
    f32 cellHeight;               /* 0x24 */
    f32 cellDepth;                /* 0x28 */
    s32 cellCountX;               /* 0x2C */
    s32 cellCountY;               /* 0x30 */
    s32 cellCountZ;               /* 0x34 */
} VolHolder;

/* Collision grid metadata referenced by terrain collision routines. */
typedef struct WorldCollisionCell {
    u8 pad_00[0x18];
    u32 lastCollisionFrame;       /* 0x18 */
} WorldCollisionCell;

/* A vertex of a CollisionPoly's ring. */
typedef struct CollisionVert {
    f32 pos[3];
    f32 prevIndex;                /* index of the previous vertex in the ring, stored as float */
} CollisionVert;

/* Convex terrain polygon (0x20 bytes, in WorldCollisionGrid.polys). */
typedef struct CollisionPoly {
    f32 plane[4];                 /* 0x00: normal, then minus the distance */
    CollisionVert *verts;         /* 0x10 */
    u32 vertCount;                /* 0x14 */
    u32 lastCollisionFrame;       /* 0x18: tested once per sweep */
    u32 surface;                  /* 0x1C: index into WorldCollisionGrid.surfaces */
} CollisionPoly;

typedef struct WorldCollisionGrid {
    f32 origin[3];                /* 0x00: world position of cell (0,0,0) */
    u8 pad_0C[0x14];
    WorldCollisionCell *emptyCell; /* 0x20: cells are 0x50 bytes; this one is returned outside the grid */
    u8 pad_24[4];
    f32 cellSize[3];              /* 0x28 */
    s32 cellCountX;               /* 0x34 */
    s32 cellCountY;               /* 0x38 */
    s32 cellCountZ;               /* 0x3C */
    s32 *cellIndex;               /* 0x40: cell number for each grid position */
    u8 pad_44[8];
    CollisionPoly *polys;         /* 0x4C */
    u8 pad_50[4];
    u8 *segments;                 /* 0x54: BSP edge segments, 0x30 bytes each */
    u32 isBsp;                    /* 0x58 */
    u32 *surfaces;                /* 0x5C: surface id of each polygon / BSP node */
    u32 currentFrame;             /* 0x60 */
} WorldCollisionGrid;

#define WORLD_CELL_SIZE 0x50          /* bytes per collision grid cell */

/* Terrain BSP plane node (0x20 bytes, BspCell.planeNodes). */
typedef struct TerrainBspNode {
    f32 plane[4];                 /* 0x00 */
    u32 surface;                  /* 0x10: index into WorldCollisionGrid.surfaces */
    u16 front;                    /* 0x14: child in front of the plane, TERRAIN_BSP_NO_CHILD = empty space */
    u16 back;                     /* 0x16: child behind the plane, TERRAIN_BSP_NO_CHILD = solid */
    u8 pad_18[8];
} TerrainBspNode;

#define TERRAIN_BSP_NO_CHILD 0xFFFF

typedef struct EXIQueueItem {
    void (*callback)(s32, void *);
    void *context;
} EXIQueueItem;

typedef struct EXIChannel {
    u8 pad_00[0x0C];
    volatile u32 state;           /* 0x0C */
    u8 pad_10[0x08];
    u32 dev;                      /* 0x18 */
    u8 pad_1C[0x08];
    s32 queuedCallbacks;           /* 0x24 */
    EXIQueueItem queue[3];        /* 0x28 */
} EXIChannel;

typedef struct OBoxZeroTime {
    u8 pad_00[0xB0];
    f32 velocityX;                /* 0xB0 */
    f32 velocityY;                /* 0xB4 */
    f32 velocityZ;                /* 0xB8 */
    u8 pad_BC[4];
    f32 angularX;                 /* 0xC0 */
    f32 angularY;                 /* 0xC4 */
    f32 angularZ;                 /* 0xC8 */
} OBoxZeroTime;

typedef struct CollisionCellList {
    u8 pad_00[0x38];
    u32 *cellIndices;             /* 0x38 */
    u32 count;                    /* 0x3C */
} CollisionCellList;

typedef struct BspCollisionCellList {
    u8 pad_00[0x3C];
    u32 zeroTimeCandidateCount;   /* 0x3C */
    u16 *zeroTimeEdgeIndices;     /* 0x40 */
} BspCollisionCellList;

typedef struct BspCollisionEdge {
    u8 pad_00[0x20];
    u32 lastCollisionFrame;       /* 0x20 */
} BspCollisionEdge;

/* Matrix cache: 96 small, 128 medium and 4 large slots, each a matrix and the owner that holds it. */
typedef struct MatrixCacheSlot {
    void *owner;
    s32 matrix;
} MatrixCacheSlot;

typedef struct MatrixCachePool {
    MatrixCacheSlot small[96];
    MatrixCacheSlot medium[128];
    MatrixCacheSlot large[4];
} MatrixCachePool;

typedef struct WorldData {
    WorldCollisionGrid *grid;     /* 0x00 */
    u32 collisionFrame;           /* 0x04 */
} WorldData;

/* Debug stats font setup block, pointed to from the game data at 0xC8. */
typedef struct DebugFontInfo {
    u32 fontId;     /* 0x00, passed to Gfx_FontManager_AddFont as u16 */
    u8 pad_04[5];
    u8 fontWidth;
    u8 fontHeight;
    u8 fontFlags;
    u8 pad_0C[0x1C];
    f32 fontSpacing;
} DebugFontInfo;

/* MetroTRK UART receive state (gWritePos). Offset 0 is the outgoing write
   count used by WriteUART1/WriteUARTFlush; the rest is the incoming buffer
   filled by the DBComm query/read callbacks and drained by TRKReadUARTPoll. */
typedef struct TRKUartState {
    s32 writeCount;               /* 0x00 */
    s32 readPos;                  /* 0x04 */
    s32 readLen;                  /* 0x08 */
    u8 pad_0C[4];                 /* 0x0C */
    u8 readBuf[0x110A];           /* 0x10 */
} TRKUartState;

typedef struct InterfaceDataPack {
    s32 handle;              /* 0x00 */
    u8 pad_04[2];
    u16 action;               /* 0x06 */
} InterfaceDataPack;

typedef struct GameScriptData {
    u8 pad_00[0x3C];
    void *controllerConfigPresent;
    u8 pad_40[4];
    void *controllerConfigTable;
} GameScriptData;

#endif
