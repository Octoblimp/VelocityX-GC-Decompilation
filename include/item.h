/* Pick-up items: their definitions and where a level places them. */
#ifndef ITEM_H
#define ITEM_H

#include "common.h"

/* ItemDef.type */
enum ItemType {
    ITEM_TYPE_WILD_CARD = 3, /* goes into the collector's wild card rack */
    ITEM_TYPE_HELD = 7 /* a car carries it: giving it again takes it off whoever holds it */
};

/* An item's definition (a DataPack script). */
typedef struct ItemDef {
    u8 type;          /* 0x00: enum ItemType */
    u8 pad_01;
    u16 value;        /* 0x02: score points, or the slave group it starts */
    u8 pad_04[8];
    f32 radius;       /* 0x0C: bounding radius of the thing */
    f32 spawnHeight;  /* 0x10: spawned this far above its placement */
    u8 pad_14[4];
    f32 spinMin;      /* 0x18: spin rate range (random) */
    f32 spinMax;      /* 0x1C */
    u32 pickupMessage; /* 0x20: text shown when it is picked up */
    u32 pickupEffect; /* 0x24: effect thing spawned where it is picked up, 0 = none */
    u32 spawnEffect;  /* 0x28: event sequence played where it spawns, 0 = none */
    u8 pad_2C[4];
    struct WildCardInfo *wildCard; /* 0x30: wild card items: the weapon it gives */
    u8 pad_34[4];
    u8 sharedSlaves[1]; /* 0x38: start of the shared slave list */
} ItemDef;

/* An item placed in a world quadrant (0x40 bytes; FileStreaming_HeartBeatItems respawns them). */
typedef struct ItemPlacement {
    f32 position[4];       /* 0x00 */
    u8 pad_10[4];
    s32 linked;            /* 0x14: the item thing keeps a second link back (ItemThing.owner) */
    s32 respawnTimer;      /* 0x18: ms */
    ItemDef *def;          /* 0x1C */
    f32 drawDistance;      /* 0x20: used when hasDrawDistance */
    struct ItemThing *thing; /* 0x24: the item spawned for it */
    u32 actionMode;        /* 0x28: enum ItemActionMode last applied by ActionItemChangeMode */
    u8 pad_2C[4];
    u16 wildCard;          /* 0x30: key in WorldInfo.wildCardPack, WILDCARD_NONE for none */
    u8 pad_32[2];
    u8 hasDrawDistance;    /* 0x34 */
    u8 spawnFlag;          /* 0x35: passed on to the item thing */
    u8 randomMin;          /* 0x36: range of a random wild card */
    u8 randomMax;          /* 0x37 */
    s8 spawned;            /* 0x38 */
    u8 roundStartMode;     /* 0x39: actionMode saved at the round start (GameRules_ResetEntity) */
    u8 pad_3A[6];
} ItemPlacement;

/* Modes accepted by ActionItemChangeMode. */
enum ItemActionMode {
    ITEM_ACTION_RELEASE = 0,
    ITEM_ACTION_ENABLE = 1,
    ITEM_ACTION_TOGGLE = 2
};

typedef struct ItemActionTarget {
    u32 pad_00;
    ItemPlacement *placement; /* 0x04 */
} ItemActionTarget;

typedef struct ItemActionList {
    u32 mode;   /* 0x00: enum ItemActionMode */
    u32 count;  /* 0x04 */
    ItemActionTarget target[1]; /* 0x08 */
} ItemActionList;

/* The thing an item spawns as. */
/* Whoever carries an item: only the thing it belongs to is read. */
typedef struct ItemHolder {
    u8 pad_00[0x2C];
    struct PhysicalObject *thing; /* 0x2C */
} ItemHolder;

typedef struct ItemThing {
    f32 velocity[4];           /* 0x00 */
    f32 orientation[12];       /* 0x10: rotation rows */
    f32 position[4];           /* 0x40 */
    f32 quaternion[4];         /* 0x50 */
    u8 pad_60[0x10];
    f32 radius;                /* 0x70 */
    u32 flags;                 /* 0x74 */
    u8 pad_78[8];
    s16 gridCell;              /* 0x80: nonzero while it is in the grid */
    u8 parentNode;             /* 0x82: node of the holder it is attached to */
    u8 slaveFlags;             /* 0x83 */
    void *gridObject;          /* 0x84 */
    u8 pad_88[4];
    void **vtable;             /* 0x8C: [11] = get hull data */
    ItemPlacement *placement;  /* 0x90 */
    ItemHolder *holder;        /* 0x94: the car carrying it */
    u8 pad_98[0x18];
    f32 spinAxis[4];           /* 0xB0 */
    ItemDef *def;              /* 0xC0 */
    f32 spinRate;              /* 0xC4: 0 = not spinning */
    f32 drawDistance;          /* 0xC8: 0 = always drawn */
    s16 holdTimer;             /* 0xCC: ms until the holder is dropped */
    s16 amount;                /* 0xCE: ammo a wild card gives */
    ItemPlacement *owner;      /* 0xD0 */
    union {
        s32 navPoint;          /* 0xD4: nearest nav point (Item_GetNearestNavPoint) */
        void *hullData;        /*       held items: the holder's hull data */
    };
    u32 linkActive;            /* 0xD8 */
    s32 linkTimer;             /* 0xDC: ms */
    u8 spawnFlag;              /* 0xE0: ItemThingParams.spawnFlag */
    u8 pad_E1[7];
    f32 pickupRadiusSq;        /* 0xE8 */
    s32 unk_EC;                /* 0xEC: cleared by Item_Init */
} ItemThing;

/* One of the twelve entries in a car's held-item rack. */
typedef struct WildCardSlot {
    u8 pad_00[0x30];
    ItemDef *def;       /* 0x30 */
    u8 pad_34[0xC8];
} WildCardSlot;

#endif
