/* The thing manager: the pools of every thing in a level, their per-tick movement and
   collision, ray and box queries against them, and target lookups. */

#include "common.h"
#include "physical_object.h"
#include "player.h"
#include "projectile.h"
#include "collision.h"
#include "world.h"

u8 FloatsEqual(f32, f32, f32);
/* .rodata image of a local vector initialiser, copied where it is used; an initialised local moves the copy (codegen differs) */
extern u8 lbl_800CD254[];
/* ground contact: allowed sink depth (0.2, raised to 0.3 after the first push-out) and push-out speed (10.0) */
extern f32 g_groundSinkTolerance, g_groundPushSpeed;
extern u8 g_thingManager[];
/* The pools of things in g_thingManager, in memory order: the base offset, the size of one
   slot and the number of slots of each. The pool index is the ThingKind. */
#define POOL_PROJECTILE_BASE 0x0
#define POOL_PROJECTILE_STRIDE 0x160
#define POOL_PROJECTILE_COUNT 140
#define POOL_EVENT_SEQ_BASE 0xC080
#define POOL_EVENT_SEQ_STRIDE 0x100
#define POOL_EVENT_SEQ_COUNT 192
#define POOL_EMITTER_BASE 0x18080
#define POOL_EMITTER_STRIDE 0xD0
#define POOL_EMITTER_COUNT 160
#define POOL_DESTRUCTIBLE_BASE 0x20280
#define POOL_DESTRUCTIBLE_STRIDE 0xF0
#define POOL_DESTRUCTIBLE_COUNT 500
#define POOL_ITEM_BASE 0x3D740
#define POOL_ITEM_STRIDE 0xF0
#define POOL_ITEM_COUNT 96
#define POOL_ATTACH_BASE 0x43140
#define POOL_ATTACH_STRIDE 0x160
#define POOL_ATTACH_COUNT 192
#define POOL_DEBRIS_BASE 0x53940
#define POOL_DEBRIS_STRIDE 0x100
#define POOL_DEBRIS_COUNT 128
#define POOL_CREATURE_BASE 0x5B940
#define POOL_CREATURE_STRIDE 0x1D0
#define POOL_CREATURE_COUNT 1
#define POOL_WILD_CARD_RACK_BASE 0x5BB10
#define POOL_WILD_CARD_RACK_STRIDE 0x480
#define POOL_WILD_CARD_RACK_COUNT 16
#define POOL_CAR_BASE 0x60310
#define POOL_CAR_STRIDE 0x5A0
#define POOL_CAR_COUNT 8
#define POOL_PHYSICAL_OBJECT_BASE 0x63010
#define POOL_PHYSICAL_OBJECT_STRIDE 0x140
#define POOL_PHYSICAL_OBJECT_COUNT 100
#define POOL_LOOKER_BASE 0x6AD10
#define POOL_LOOKER_STRIDE 0xD0
#define POOL_LOOKER_COUNT 1
#define POOL_TRACER_BASE 0x6ADE0
#define POOL_TRACER_STRIDE 0x110
#define POOL_TRACER_COUNT 32
#define POOL_POD_BASE 0x6CFE0
#define POOL_POD_STRIDE 0x120
#define POOL_POD_COUNT 1
#define POOL_DRONE_BASE 0x6D100
#define POOL_DRONE_STRIDE 0x1F0
#define POOL_DRONE_COUNT 1
#define POOL_MOTION_BASE 0x6D2F0
#define POOL_MOTION_STRIDE 0xF0
#define POOL_MOTION_COUNT 56
#define POOL_SOUND_SEQ_BASE 0x70770
#define POOL_SOUND_SEQ_STRIDE 0xE0
#define POOL_SOUND_SEQ_COUNT 128
#define POOL_RADAR_BLIP_BASE 0x77770
#define POOL_RADAR_BLIP_STRIDE 0xD0
#define POOL_RADAR_BLIP_COUNT 64
/* Slot i of a pool, e.g. POOL_SLOT(POOL_ITEM, i). */
#define POOL_SLOT(pool, i) ((PhysicalObject *)(g_thingManager + pool##_BASE + (i) * pool##_STRIDE))

/* Pushes a thing onto the free list of its kind. */
static inline void Daryl_InsertSlot(PhysicalObject * const p)
{
    void **head = (void **)(g_thingManager + THING_MANAGER_FREE_LISTS + p->managerIndex * 4);
    p->listNext = *head;
    p->listPrev = 0;
    if (p->listNext)
        p->listNext->listPrev = p;
    *head = p;
}
/* The list heads at the end of g_thingManager: the active things and one free list per ThingKind. */
typedef struct ThingManagerLists {
    u8 pools[THING_MANAGER_ACTIVE_LIST];
    PhysicalObject *active;                     /* THING_MANAGER_ACTIVE_LIST */
    PhysicalObject *freeLists[THING_KIND_COUNT]; /* THING_MANAGER_FREE_LISTS */
} ThingManagerLists;
void ThingManagerList_ReleaseAndRemoveAll(void *);
void ThingManager_DARYL_Create(void);
void XformVecOrientation(void *, void *, void *);
void InverseXformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
s32 ThingManager_GetActiveCars(u32 *, s32);
void ThingManager_Invalidate();
extern u8 g_destructibleVTable[];
extern u8 g_physicalObjectVTable[];
extern u8 g_droneVTable[];
s8 Player_IsHuman(void *);
extern u8 g_zeroVector[];
void *ThingManager_DARYL_CreateSlave();
void ThingManagerList_TriggerSlaves();
typedef struct Vec4Copy {
    u32 a;
    u32 b;
    u32 c;
    u32 d;
} __attribute__((aligned(16))) Vec4Copy;
void PSVECNormalize(f32 *, f32 *);
void ThingManagerList_ReleaseSlavesBySlaveType(void *, u8);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract();
extern f32 kMinTargetDistSq;
/* 0.0f: MoveThings_DARYL_SUBTICK allocates its float registers differently with the literal (other uses are inline) */
extern f32 lbl_803C857C;
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
void Thing_Release();
void XformVec(void *, void *, void *);
extern u32 g_pNoRayCollideThing;
f32 PSVECSquareDistance(f32 *a, f32 *b);
f32 Distance_Plane(void *, void *);
extern u8 g_attachVTable[];
void MultiplyMatrix(void *, void *, void *);
void Thing_DrawSlaves(void *);
extern u8 g_carAVTable[];
void ThingManagerList_Remove(void *, void *);
extern f32 g_fDeltaTimeSec;
int GetAllTargets(u8 **out);
extern u8 g_creatureVTable[];
s8 ThingManagerList_Get(void **listHead, void *thing);
extern u8 g_zeroVector[32];
u32 ThingManagerList_GetByType(void *, s32);
typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;
extern u8 g_itemVTable[72];
void Thing_DrawSharedSlaves(void *, void *);
s32 ViewManager_GetViewFormat(void);
u32 Grid_GetObjects(void *, void *, s32, void *, s32);
extern void QuaternionMult(void *, void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
extern u8 g_bFreezeWorld;
void *ThingManager_DARYL_CreateThing(s32, void *);
s32 ThingManager_GetActiveSoundSequences(void **, s32);
void ThingManager_DARYL_Destroy(void);
void Dprintf(void *, ...);
extern u8 g_cameraManager[1616];
extern u8 g_destructibleVTable[68];
void *memset(void *, int, unsigned long);
extern u8 g_soundSeqVTable[];
void ThingManagerList_Append(void **, void *);
void ThingManagerList_EmancipateSlaves();
void ThingManagerList_ReleaseAll();
void Thing_MoveSlaves(void *);
void SoundSource_Stop(s32 sourceIndex);
extern u8 g_cameraManager[];
s8 Timer_Interrupt300();
extern void *g_pSourcePlayer;
f32 CarA_GetImpactMultiplier(void *car, void *hit, f32 direction);
s32 RayHitsTerrain_Aux3();
s8 RayHitsTerrain(void *from, void *to, f32 *t, void *outHit);
s32 OBoxHitsTerrain(s32 box, void *dirArg, f32 *time, s32 hitInfo);
s32 OBoxHitsTerrainZeroTimeEdgesOnly(s32 box, s32 other, void *unused);
void CollisionPairCache_Heartbeat(void);
f32 OBoxHitsOBox(u8 *boxA, u8 *velA, u8 *boxB, u8 *velB, u8 *hit, f32 maxT);
s32 OBoxHitsOBoxZeroTime(u8 *a, u8 *b, u8 *hit);
void CollisionTriCache_Heartbeat(void);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
s32 EventSeq_Invalidate(u8 *obj, u32 rangeStart, u32 rangeEnd);
s32 Projectile_Invalidate(u8 *projectile, u32 rangeStart, u32 rangeEnd);
int Thing_TestThingCollision(void *self, void *other, f32 *tMax, void *hitOut);
void Thing_GetDynamicMinMax(void *, f32 *, f32 *, f32);
void Thing_GetStaticRotationalMinMax(void *thing, void *outMin, void *outMax);
void Thing_DynamicGridMove(void *thing, f32 dt);
void Thing_StaticGridMove(void *thing);
void Thing_RotationalGridMove(void *selfArg);
int Thing_HitsTerrain(void *thing, f32 *time, void *hit);

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on
#pragma dont_inline on

/* Pushes a thing onto the front of a doubly linked thing list whose head pointer is *listHead. */
void ThingManagerList_Append(void **listHead, void *thingPtr) {
    PhysicalObject *thing = thingPtr;
    PhysicalObject *next;

    thing->listNext = *listHead;
    thing->listPrev = NULL;
    next = thing->listNext;
    if (next != NULL) {
        next->listPrev = thing;
    }
    *listHead = thing;
}

/* Unlinks a thing from a doubly linked thing list whose head pointer is *listHead. */
void ThingManagerList_Remove(void *listHead, void *thingPtr) {
    PhysicalObject *thing = thingPtr;
    PhysicalObject *prev = thing->listPrev;
    PhysicalObject *next;
    if (prev == NULL) {
        *(PhysicalObject **)listHead = thing->listNext;
    } else {
        prev->listNext = thing->listNext;
    }
    next = thing->listNext;
    if (next != NULL) {
        next->listPrev = thing->listPrev;
        thing->listNext = NULL;
    }
    thing->listPrev = NULL;
}

/* Walks the list of things and returns the first one whose type matches, or 0. */
u32 ThingManagerList_GetByType(void *list, s32 type) {
    PhysicalObject *cur = *(PhysicalObject **)list;
    while (cur != NULL) {
        if ((s32)cur->managerIndex == type) {
            return (u32)cur;
        }
        cur = cur->listNext;
    }
    return 0;
}

/* Returns 1 if `thing` is in the linked list whose head pointer is at *listHead, else 0. */
s8 ThingManagerList_Get(void **listHead, void *thing) {
    PhysicalObject *node = *listHead;
    while (node != NULL) {
        if (thing == node) {
            return 1;
        }
        node = node->listNext;
    }
    return 0;
}

/* Releases every slave in the doubly-linked list whose slaveGroup matches `type`,
   unlinking it from the list, updating its active/released flags, and pushing it
   onto its ThingManager free-list bucket. */
void ThingManagerList_ReleaseSlavesBySlaveType(void *listp, u8 type) {
    PhysicalObject **list = (PhysicalObject **)listp;
    PhysicalObject *thing = *list;
    PhysicalObject *next;
    while (thing != NULL) {
        next = thing->listNext;
        if (thing->slaveGroup == type) {
            ((void (*)(PhysicalObject *))thing->vtable[1])(thing);
            if (thing->listPrev == NULL) *list = thing->listNext;
            else thing->listPrev->listNext = thing->listNext;
            if (thing->listNext != NULL) {
                thing->listNext->listPrev = thing->listPrev;
                thing->listNext = NULL;
            }
            thing->listPrev = NULL;
            thing->flags &= ~THING_FLAG_DISABLED;
            thing->flags |= THING_FLAG_FREE;
            {
                PhysicalObject **head = (PhysicalObject **)(g_thingManager + thing->managerIndex * 4 + THING_MANAGER_FREE_LISTS);
                PhysicalObject *first;
                thing->listNext = *head;
                thing->listPrev = NULL;
                first = thing->listNext;
                if (first != NULL) first->listPrev = thing;
                *head = thing;
            }
        }
        thing = next;
    }
}

/* Removes all disabled/released things from the doubly-linked list, releases
 * their attached slaves, and returns each thing to its manager free list. */
void ThingManagerList_RemoveReleasedThings(void *listPtr) {
    PhysicalObject **list = (PhysicalObject **)listPtr;
    PhysicalObject *thing = *list;
    PhysicalObject *next;

    while (thing != NULL) {
        next = thing->listNext;
        if (thing->flags & THING_FLAG_DISABLED) {
            ThingManagerList_ReleaseAndRemoveAll(&thing->slaves);
            if (thing->listPrev == NULL) {
                *list = thing->listNext;
            } else {
                thing->listPrev->listNext = thing->listNext;
            }
            if (thing->listNext != NULL) {
                thing->listNext->listPrev = thing->listPrev;
                thing->listNext = NULL;
            }
            thing->listPrev = NULL;
            {
                PhysicalObject **freeHead = (PhysicalObject **)(g_thingManager + thing->managerIndex * 4 + THING_MANAGER_FREE_LISTS);
                PhysicalObject *first;
                thing->listNext = *freeHead;
                thing->listPrev = NULL;
                first = thing->listNext;
                if (first != NULL) {
                    first->listPrev = thing;
                }
                *freeHead = thing;
            }
            thing->flags &= ~THING_FLAG_DISABLED;
            thing->flags |= THING_FLAG_FREE;
        }
        thing = next;
    }
}

/* Releases every thing in a list, then moves each thing flagged for release (0x200000)
 * out of the list and onto the manager's free list for its type, clearing the flag and
 * setting THING_FLAG_FREE. Things own slave lists, which are processed recursively
 * (unrolled three levels deep, the deepest level calling back into this function). */
void ThingManagerList_ReleaseAndRemoveAll(void *listArg) {
    PhysicalObject **list = (PhysicalObject **)listArg;
    PhysicalObject *next;
    PhysicalObject *thing;
    PhysicalObject **childList;
    PhysicalObject *childNext;
    PhysicalObject *child;
    PhysicalObject **grandList;
    PhysicalObject *grandNext;
    PhysicalObject *grand;

    ThingManagerList_ReleaseAll(list);
    thing = *list;
    while (thing != NULL) {
        next = thing->listNext;
        if (thing->flags & THING_FLAG_DISABLED) {
            childList = &thing->slaves;
            ThingManagerList_ReleaseAll(childList);
            child = *childList;
            while (child != NULL) {
                childNext = child->listNext;
                if (child->flags & THING_FLAG_DISABLED) {
                    grandList = &child->slaves;
                    ThingManagerList_ReleaseAll(grandList);
                    grand = *grandList;
                    while (grand != NULL) {
                        grandNext = grand->listNext;
                        if (grand->flags & THING_FLAG_DISABLED) {
                            ThingManagerList_ReleaseAndRemoveAll(&grand->slaves);
                            ThingManagerList_Remove(grandList, grand);
                            ThingManagerList_Append((void **)(g_thingManager + grand->managerIndex * 4 + THING_MANAGER_FREE_LISTS), grand);
                            grand->flags &= ~THING_FLAG_DISABLED;
                            grand->flags |= THING_FLAG_FREE;
                        }
                        grand = grandNext;
                    }
                    if (child->listPrev == NULL) *childList = child->listNext;
                    else child->listPrev->listNext = child->listNext;
                    if (child->listNext != NULL) {
                        child->listNext->listPrev = child->listPrev;
                        child->listNext = 0;
                    }
                    child->listPrev = 0;
                    {
                        PhysicalObject **head = (PhysicalObject **)(g_thingManager + child->managerIndex * 4 + THING_MANAGER_FREE_LISTS);
                        PhysicalObject *first;
                        child->listNext = *head;
                        child->listPrev = 0;
                        first = child->listNext;
                        if (first != NULL) first->listPrev = child;
                        *head = child;
                    }
                    child->flags &= ~THING_FLAG_DISABLED;
                    child->flags |= THING_FLAG_FREE;
                }
                child = childNext;
            }
            if (thing->listPrev == NULL) *list = thing->listNext;
            else thing->listPrev->listNext = thing->listNext;
            if (thing->listNext != NULL) {
                thing->listNext->listPrev = thing->listPrev;
                thing->listNext = 0;
            }
            thing->listPrev = 0;
            {
                PhysicalObject **head = (PhysicalObject **)(g_thingManager + thing->managerIndex * 4 + THING_MANAGER_FREE_LISTS);
                PhysicalObject *first;
                thing->listNext = *head;
                thing->listPrev = 0;
                first = thing->listNext;
                if (first != NULL) first->listPrev = thing;
                *head = thing;
            }
            thing->flags &= ~THING_FLAG_DISABLED;
            thing->flags |= THING_FLAG_FREE;
        }
        thing = next;
    }
}

/* Walks the thing list and calls each thing's release function (vtable slot 1). */
void ThingManagerList_ReleaseAll(void **list) {
    ListedThing *thing = *list;
    while (thing != NULL) {
        ListedThing *next = thing->next;
        ((void (*)(void *))thing->vtable[1])(thing);
        thing = next;
    }
}

s32 Thing_AddToGrid(void *thing, void *grid);
/* Slave group of the slaves that are let go into the world when their master breaks. */
#define SLAVE_GROUP_EMANCIPATE 0xEF
/* Detaches every slave thing (group SLAVE_GROUP_EMANCIPATE) from the given list, transforms its matrix by parent_mat, and moves it to the head of the global thing list. */
void ThingManagerList_EmancipateSlaves(void *parent_mat, void **list) {
    Struct64 world_mat __attribute__((aligned(16)));
    PhysicalObject *thing;
    PhysicalObject *next;

    thing = *(PhysicalObject **)list;
    while (thing != NULL) {
        next = thing->listNext;
        if (thing->slaveGroup == SLAVE_GROUP_EMANCIPATE) {
            if (thing->listPrev == NULL) {
                *list = thing->listNext;
            } else {
                thing->listPrev->listNext = thing->listNext;
            }
            if (thing->listNext != NULL) {
                thing->listNext->listPrev = thing->listPrev;
                thing->listNext = NULL;
            }
            thing->listPrev = NULL;
            MultiplyMatrix(thing->orientation, parent_mat, &world_mat);
            *(Struct64 *)thing->orientation = world_mat; /* orientation and position */
            thing->listNext = *(PhysicalObject **)(g_thingManager + THING_MANAGER_ACTIVE_LIST);
            thing->listPrev = NULL;
            if (thing->listNext != NULL) {
                thing->listNext->listPrev = thing;
            }
            *(PhysicalObject **)(g_thingManager + THING_MANAGER_ACTIVE_LIST) = thing;
            if (thing->shapeType != 0 && thing->vtable == (void **)g_itemVTable) {
                Thing_AddToGrid(thing, (void *)3);
                thing->flags &= ~THING_FLAG_FROZEN;
            }
        }
        thing = next;
    }
}

typedef struct SlaveParamsA { Vec4Words a; Vec4Words b; Vec4Words c; Vec4Words d; void *info; void *player; f32 f; } __attribute__((aligned(16))) SlaveParamsA;
typedef struct SlaveParamsB { Vec4Words a; Vec4Words b; Vec4Words c; void *info; void *player; f32 f; } __attribute__((aligned(16))) SlaveParamsB;
typedef struct SlaveParamsC { Vec4Words a; Vec4Words b; Vec4Words c; void *info; s32 n; void *player; f32 f; } __attribute__((aligned(16))) SlaveParamsC;
typedef struct SlaveParamsD { Vec4Words a; void *info; u8 flag; } __attribute__((aligned(16))) SlaveParamsD;
typedef struct SlaveParamsE { Vec4Words a; } __attribute__((aligned(16))) SlaveParamsE;
typedef struct SlaveParamsF { void *info; u8 pad4[0xc]; Vec4Words pos; s32 n; void *player; } __attribute__((aligned(16))) SlaveParamsF;
typedef struct SlaveParamsG { Vec4Words x; Vec4Words a; Vec4Words b; void *info; s32 n; } __attribute__((aligned(16))) SlaveParamsG;
typedef struct SlaveParamsH { void *info; u8 pad4[0xc]; Vec4Words a; } __attribute__((aligned(16))) SlaveParamsH;
/* One entry of a slave spawn table (0x20 bytes): what to create, where, and its parameters. */
typedef struct TriggerEnt {
    Vec4Words pos; /* 0x00 */
    u8 type;       /* 0x10: what to spawn; TRIGGER_SHARED for a shared slave list */
    u8 pad11;
    u16 id;        /* 0x12: stored in the slave's slaveFlag */
    u8 pad14[4];
    void *info;    /* 0x18: the kind's creation data */
    u8 pad1C;
    u8 sharedHolderIndex; /* 0x1D: entries[0] of a shared table: its g_aSharedSlaveHolder slot */
    u8 pad1E[2];
} TriggerEnt;

/* A spawn table: `count` entries (also a model's draw list, see ThingModel.sharedDrawList). */
typedef struct SlaveSpawnTable {
    u32 count;
    TriggerEnt *entries;
} SlaveSpawnTable;

/* The data of a TRIGGER_SHARED entry: one slave list shared by every thing using it. */
typedef struct SharedSlaveInfo {
    u32 active;            /* 0x00: its slave list has been created */
    SlaveSpawnTable table; /* 0x04 */
} SharedSlaveInfo;

/* TriggerEnt.type: what a spawn entry creates. */
enum TriggerType {
    TRIGGER_EFFECT = 1,             /* an event sequence */
    TRIGGER_EMITTER = 2,
    TRIGGER_SOUND = 3,
    TRIGGER_WILD_CARD_RACK = 4,
    TRIGGER_ATTACH = 5,
    TRIGGER_ATTACH_SINGLE_VIEW = 6, /* skipped when info's first byte is set and the screen is split */
    TRIGGER_TRACER = 7,
    TRIGGER_MOTION = 8,
    TRIGGER_RADAR_BLIP = 9,
    TRIGGER_SHARED = 10,            /* a slave list shared by every user of the table */
    TRIGGER_RELEASE = 0x63          /* releases the slaves with a matching id */
};

/* One shared-slave holder: the table it was built from and its slave list. */
typedef struct SharedSlaveEntry {
    SharedSlaveInfo *table;
    PhysicalObject *slaves;
} SharedSlaveEntry;
#define SHARED_SLAVE_HOLDER_COUNT 0x40
extern SharedSlaveEntry g_aSharedSlaveHolder[SHARED_SLAVE_HOLDER_COUNT];
void ThingManagerList_InitAllSlavesNow(PhysicalObject **list, SlaveSpawnTable *table, u32 group);

static inline void SharedSlaveHolder_ReleaseList(PhysicalObject **list) {
    PhysicalObject *p = *list;
    while (p != NULL) {
        PhysicalObject *next = p->listNext;
        ((void (*)(PhysicalObject *))p->vtable[THING_VT_RELEASE])(p);
        p = next;
    }
    ThingManagerList_RemoveReleasedThings(list);
}
#pragma push
#pragma dont_inline off
/* Releases the slave list of every in-use entry in the shared slave holder table and marks it free. */
void SharedSlaveHolder_Release(void) {
    u32 i;
    for (i = 0; i < SHARED_SLAVE_HOLDER_COUNT; i++) {
        if (g_aSharedSlaveHolder[i].table != NULL) {
            SharedSlaveHolder_ReleaseList(&g_aSharedSlaveHolder[i].slaves);
            g_aSharedSlaveHolder[i].table = NULL;
        }
    }
}

/* Returns the index of the shared-slave holder for `table`, creating it
   (and initialising its slave list) in the first free slot if absent;
   SHARED_SLAVE_HOLDER_COUNT if full. */
s32 SharedSlaveHolder_Get(SharedSlaveInfo *table) {
    s32 i;

    for (i = 0; i < SHARED_SLAVE_HOLDER_COUNT; i++) {
        if (g_aSharedSlaveHolder[i].table == table) {
            return i;
        }
    }
    for (i = 0; i < SHARED_SLAVE_HOLDER_COUNT; i++) {
        if (g_aSharedSlaveHolder[i].table == NULL) {
            SharedSlaveEntry *entry = &g_aSharedSlaveHolder[i];
            entry->table = table;
            ThingManagerList_InitAllSlavesNow(&entry->slaves, &table->table, 0xFF);
            return i;
        }
    }
    return SHARED_SLAVE_HOLDER_COUNT;
}

/* For each shared entry in the model's draw list whose list exists, moves every shared slave
   into the parent's frame, draws it, then puts its rotation and position back. */
void Thing_DrawSharedSlaves(void *parentArg, void *drawListArg) {
    PhysicalObject *parent = parentArg;
    SlaveSpawnTable *drawList = drawListArg;
    u32 i;
    TriggerEnt *entry;
    PhysicalObject *slave;
    SharedSlaveInfo *info;
    Vec4Words savedRot __attribute__((aligned(16)));
    Vec4Words savedPos __attribute__((aligned(16)));

    for (i = 0; i < drawList->count; i++) {
        entry = drawList->entries + i;
        if (entry->type == TRIGGER_SHARED) {
            info = entry->info;
            slave = g_aSharedSlaveHolder[info->table.entries->sharedHolderIndex].slaves;
            if (info->active != 0) {
                for (; slave != NULL; slave = slave->listNext) {
                    savedRot = *(Vec4Words *)slave->quaternion;
                    savedPos = *(Vec4Words *)slave->position;
                    QuaternionMult(parent->quaternion, &savedRot, slave->quaternion);
                    XformVec(parent->orientation, &savedPos, slave->position);
                    ((void (*)(PhysicalObject *))slave->vtable[THING_VT_DRAW])(slave);
                    *(Vec4Words *)slave->quaternion = savedRot;
                    *(Vec4Words *)slave->position = savedPos;
                }
            }
        }
    }
}

void ThingManagerList_TriggerSlaves(PhysicalObject **list, TriggerEnt *ent, void *pos, void *rot, void *vel, u32 flag)
{
    PhysicalObject *slave = NULL;

    switch (ent->type) {
    case TRIGGER_EFFECT: {
        SlaveParamsA params;
        params.info = ent->info;
        params.c = *(Vec4Words *)vel;
        params.player = g_pSourcePlayer;
        params.d = *(Vec4Words *)g_zeroVector;
        if (params.info != NULL && *(u32 *)params.info != 0) {
            params.player = g_pSourcePlayer;
            params.f = 0.0f;
            params.a = *(Vec4Words *)pos;
            params.b = *(Vec4Words *)rot;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_EVENT_SEQ, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_EMITTER: {
        SlaveParamsB params;
        if (ent->info != NULL) {
            params.info = ent->info;
            params.f = 0.0f;
            params.c = *(Vec4Words *)vel;
            params.player = g_pSourcePlayer;
            params.a = *(Vec4Words *)pos;
            *(f32 *)&params.a.w[3] = kMinTargetDistSq;
            params.b = *(Vec4Words *)rot;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_EMITTER, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_SOUND: {
        SlaveParamsD params;
        void *info = ent->info;
        if (info != NULL && info != NULL) {
            params.a = *(Vec4Words *)pos;
            params.info = info;
            params.flag = 1;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_SOUND_SEQ, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_WILD_CARD_RACK: {
        SlaveParamsE params;
        params.a = ent->pos;
        *(f32 *)&params.a.w[3] = kMinTargetDistSq;
        slave = ThingManager_DARYL_CreateSlave(THING_KIND_WILD_CARD_RACK, &params, (u8)ent->id);
        break;
    }
    case TRIGGER_ATTACH: {
        SlaveParamsF params;
        if (ent->info != NULL) {
            params.info = ent->info;
            params.pos = ent->pos;
            params.n = 1;
            params.player = g_pSourcePlayer;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_ATTACH, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_ATTACH_SINGLE_VIEW: {
        SlaveParamsF params;
        if ((u32)ViewManager_GetViewFormat() > 1 && *(u8 *)ent->info != 0) {
            break;
        }
        if (ent->info != NULL) {
            params.info = ent->info;
            params.player = g_pSourcePlayer;
            params.pos = ent->pos;
            params.n = 0;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_ATTACH, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_TRACER: {
        SlaveParamsC params;
        if (ent->info != NULL) {
            params.info = ent->info;
            params.f = 0.0f;
            params.n = 0x14;
            params.c = *(Vec4Words *)vel;
            params.player = g_pSourcePlayer;
            params.a = *(Vec4Words *)pos;
            *(f32 *)&params.a.w[3] = kMinTargetDistSq;
            params.b = *(Vec4Words *)rot;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_TRACER, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_MOTION: {
        SlaveParamsG params;
        void *info = ent->info;
        if (info != NULL) {
            params.a = *(Vec4Words *)pos;
            params.b = *(Vec4Words *)rot;
            params.info = info;
            params.n = 0;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_MOTION, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_RADAR_BLIP: {
        SlaveParamsH params;
        void *info = ent->info;
        if (info != NULL) {
            params.a = *(Vec4Words *)pos;
            params.info = info;
            slave = ThingManager_DARYL_CreateSlave(THING_KIND_RADAR_BLIP, &params, (u8)ent->id);
        }
        break;
    }
    case TRIGGER_SHARED: {
        SharedSlaveInfo *shared = ent->info;
        if (shared != NULL && shared->active == 0) {
            shared->active = 1;
            shared->table.entries->sharedHolderIndex = SharedSlaveHolder_Get(shared);
        }
        break;
    }
    case TRIGGER_RELEASE: {
        u8 id = ent->id;
        PhysicalObject *t;
        for (t = *list; t != NULL; t = t->listNext) {
            if (t->slaveFlag == id && t->slaveGroup == (u8)flag) {
                ((void (*)(PhysicalObject *))t->vtable[THING_VT_RELEASE])(t);
            }
        }
        break;
    }
    }
    if (slave != NULL) {
        slave->slaveGroup = flag;
        slave->listNext = *list;
        slave->listPrev = NULL;
        if (slave->listNext != NULL) {
            slave->listNext->listPrev = slave;
        }
        *list = slave;
    }
}
#pragma pop
extern u8 lbl_800CD230[]; /* {0, 0, 0, 1} initialiser image, copied word by word */
/* Initialises every slave in `list` of the given group (moving it to its manager's list head), then triggers all slaves from the spawn table. */
void ThingManagerList_InitAllSlavesNow(PhysicalObject **list, SlaveSpawnTable *table, u32 group)
{
  PhysicalObject *next;
  PhysicalObject *thing = *list;
  u32 off;
  u32 i;
  while (thing != NULL) {
    next = thing->listNext;
    if (thing->slaveGroup == (u8)group) {
      void **vt = thing->vtable;
      PhysicalObject *nextLinked;
      PhysicalObject *prevLinked;
      ((void (*)(void *))vt[1])(thing);
      if (thing->listPrev == NULL) *list = thing->listNext;
      else thing->listPrev->listNext = thing->listNext;
      nextLinked = thing->listNext;
      if (nextLinked != NULL) {
        prevLinked = thing->listPrev;
        nextLinked->listPrev = prevLinked;
        thing->listNext = 0;
      }
      thing->listPrev = 0;
      thing->flags &= ~0x200000;
      thing->flags |= 0x1000;
      {
        PhysicalObject **head;
        PhysicalObject *nextLinked;
        head = (PhysicalObject **)(g_thingManager + thing->managerIndex * 4 + THING_MANAGER_FREE_LISTS);
        thing->listNext = *head;
        thing->listPrev = 0;
        nextLinked = thing->listNext;
        if (nextLinked != NULL) nextLinked->listPrev = thing;
        *head = thing;
      }
    }
    thing = next;
  }
  /* each entry spawns at its own position with the identity rotation */
  for (i = 0, off = 0; i < table->count; i++) {
    u32 v[4];
    v[0] = ((u32 *)lbl_800CD230)[0];
    v[1] = ((u32 *)lbl_800CD230)[1];
    v[2] = ((u32 *)lbl_800CD230)[2];
    v[3] = ((u32 *)lbl_800CD230)[3];
    ThingManagerList_TriggerSlaves(list, (TriggerEnt *)((u8 *)table->entries + off), (u8 *)table->entries + off, v, g_zeroVector, group);
    off += sizeof(TriggerEnt);
  }
}

extern u8 g_projectileVTable[];
#pragma push
extern u8 g_eventSeqVTable[];
extern u8 g_emitterVTable[];
extern u8 g_itemVTable[];
extern u8 g_debrisVTable[];
extern u8 g_wildCardRackVTable[];
extern u8 g_lookerVTable[];
extern u8 g_tracerVTable[];
extern u8 g_podVTable[];
extern u8 g_motionVTable[];
extern u8 g_radarBlipVTable[];
#pragma push
#pragma dont_inline off
void ThingManager_DARYL_CreateMain(void)
{
 u32 i;
 PhysicalObject *p;
 void **head;
 for (i = 0; i < THING_KIND_COUNT; i++) *(void **)(g_thingManager + THING_MANAGER_FREE_LISTS + i * 4) = 0;
 *(void **)(g_thingManager + THING_MANAGER_ACTIVE_LIST) = 0;
for (i = 0; i < POOL_PROJECTILE_COUNT; i++) {
POOL_SLOT(POOL_PROJECTILE, i)->vtable = (void **)g_projectileVTable;
p=POOL_SLOT(POOL_PROJECTILE, i);
((Projectile *)POOL_SLOT(POOL_PROJECTILE, i))->lensFlare = -1;
POOL_SLOT(POOL_PROJECTILE, i)->slaves = 0;
POOL_SLOT(POOL_PROJECTILE, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_PROJECTILE, i)->listPrev = 0;
POOL_SLOT(POOL_PROJECTILE, i)->listNext = 0;
POOL_SLOT(POOL_PROJECTILE, i)->managerIndex = THING_KIND_PROJECTILE;
Daryl_InsertSlot(p);

}
{ u32 i;
for (i = 0; i < POOL_EVENT_SEQ_COUNT; i++) {
POOL_SLOT(POOL_EVENT_SEQ, i)->vtable = (void **)g_eventSeqVTable;
p=POOL_SLOT(POOL_EVENT_SEQ, i);
POOL_SLOT(POOL_EVENT_SEQ, i)->slaves = 0;
POOL_SLOT(POOL_EVENT_SEQ, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_EVENT_SEQ, i)->listPrev = 0;
POOL_SLOT(POOL_EVENT_SEQ, i)->listNext = 0;
POOL_SLOT(POOL_EVENT_SEQ, i)->managerIndex = THING_KIND_EVENT_SEQ;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_EMITTER_COUNT; i++) {
POOL_SLOT(POOL_EMITTER, i)->vtable = (void **)g_emitterVTable;
p=POOL_SLOT(POOL_EMITTER, i);
POOL_SLOT(POOL_EMITTER, i)->slaves = 0;
POOL_SLOT(POOL_EMITTER, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_EMITTER, i)->listPrev = 0;
POOL_SLOT(POOL_EMITTER, i)->listNext = 0;
POOL_SLOT(POOL_EMITTER, i)->managerIndex = THING_KIND_EMITTER;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_DESTRUCTIBLE_COUNT; i++) {
POOL_SLOT(POOL_DESTRUCTIBLE, i)->vtable = (void **)g_destructibleVTable;
p=POOL_SLOT(POOL_DESTRUCTIBLE, i);
POOL_SLOT(POOL_DESTRUCTIBLE, i)->slaves = 0;
POOL_SLOT(POOL_DESTRUCTIBLE, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_DESTRUCTIBLE, i)->listPrev = 0;
POOL_SLOT(POOL_DESTRUCTIBLE, i)->listNext = 0;
POOL_SLOT(POOL_DESTRUCTIBLE, i)->managerIndex = THING_KIND_DESTRUCTIBLE;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_ITEM_COUNT; i++) {
POOL_SLOT(POOL_ITEM, i)->vtable = (void **)g_itemVTable;
p=POOL_SLOT(POOL_ITEM, i);
POOL_SLOT(POOL_ITEM, i)->slaves = 0;
POOL_SLOT(POOL_ITEM, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_ITEM, i)->listPrev = 0;
POOL_SLOT(POOL_ITEM, i)->listNext = 0;
POOL_SLOT(POOL_ITEM, i)->managerIndex = THING_KIND_ITEM;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_ATTACH_COUNT; i++) {
POOL_SLOT(POOL_ATTACH, i)->vtable = (void **)g_attachVTable;
p=POOL_SLOT(POOL_ATTACH, i);
POOL_SLOT(POOL_ATTACH, i)->slaves = 0;
POOL_SLOT(POOL_ATTACH, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_ATTACH, i)->listPrev = 0;
POOL_SLOT(POOL_ATTACH, i)->listNext = 0;
POOL_SLOT(POOL_ATTACH, i)->managerIndex = THING_KIND_ATTACH;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_DEBRIS_COUNT; i++) {
POOL_SLOT(POOL_DEBRIS, i)->vtable = (void **)g_debrisVTable;
p=POOL_SLOT(POOL_DEBRIS, i);
POOL_SLOT(POOL_DEBRIS, i)->slaves = 0;
POOL_SLOT(POOL_DEBRIS, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_DEBRIS, i)->listPrev = 0;
POOL_SLOT(POOL_DEBRIS, i)->listNext = 0;
POOL_SLOT(POOL_DEBRIS, i)->managerIndex = THING_KIND_DEBRIS;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_CREATURE_COUNT; i++) {
POOL_SLOT(POOL_CREATURE, i)->vtable = (void **)g_creatureVTable;
p=POOL_SLOT(POOL_CREATURE, i);
POOL_SLOT(POOL_CREATURE, i)->slaves = 0;
POOL_SLOT(POOL_CREATURE, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_CREATURE, i)->listPrev = 0;
POOL_SLOT(POOL_CREATURE, i)->listNext = 0;
POOL_SLOT(POOL_CREATURE, i)->managerIndex = THING_KIND_CREATURE;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_WILD_CARD_RACK_COUNT; i++) {
POOL_SLOT(POOL_WILD_CARD_RACK, i)->vtable = (void **)g_wildCardRackVTable;
p=POOL_SLOT(POOL_WILD_CARD_RACK, i);
POOL_SLOT(POOL_WILD_CARD_RACK, i)->slaves = 0;
POOL_SLOT(POOL_WILD_CARD_RACK, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_WILD_CARD_RACK, i)->listPrev = 0;
POOL_SLOT(POOL_WILD_CARD_RACK, i)->listNext = 0;
POOL_SLOT(POOL_WILD_CARD_RACK, i)->managerIndex = THING_KIND_WILD_CARD_RACK;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_CAR_COUNT; i++) {
POOL_SLOT(POOL_CAR, i)->vtable = (void **)g_carAVTable;
p=POOL_SLOT(POOL_CAR, i);
POOL_SLOT(POOL_CAR, i)->slaves = 0;
POOL_SLOT(POOL_CAR, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_CAR, i)->listPrev = 0;
POOL_SLOT(POOL_CAR, i)->listNext = 0;
POOL_SLOT(POOL_CAR, i)->managerIndex = THING_KIND_CAR;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_PHYSICAL_OBJECT_COUNT; i++) {
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->vtable = (void **)g_physicalObjectVTable;
p=POOL_SLOT(POOL_PHYSICAL_OBJECT, i);
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->slaves = 0;
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->listPrev = 0;
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->listNext = 0;
POOL_SLOT(POOL_PHYSICAL_OBJECT, i)->managerIndex = THING_KIND_PHYSICAL_OBJECT;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_LOOKER_COUNT; i++) {
POOL_SLOT(POOL_LOOKER, i)->vtable = (void **)g_lookerVTable;
p=POOL_SLOT(POOL_LOOKER, i);
POOL_SLOT(POOL_LOOKER, i)->slaves = 0;
POOL_SLOT(POOL_LOOKER, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_LOOKER, i)->listPrev = 0;
POOL_SLOT(POOL_LOOKER, i)->listNext = 0;
POOL_SLOT(POOL_LOOKER, i)->managerIndex = THING_KIND_LOOKER;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_TRACER_COUNT; i++) {
POOL_SLOT(POOL_TRACER, i)->vtable = (void **)g_tracerVTable;
p=POOL_SLOT(POOL_TRACER, i);
POOL_SLOT(POOL_TRACER, i)->slaves = 0;
POOL_SLOT(POOL_TRACER, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_TRACER, i)->listPrev = 0;
POOL_SLOT(POOL_TRACER, i)->listNext = 0;
POOL_SLOT(POOL_TRACER, i)->managerIndex = THING_KIND_TRACER;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_POD_COUNT; i++) {
POOL_SLOT(POOL_POD, i)->vtable = (void **)g_podVTable;
p=POOL_SLOT(POOL_POD, i);
POOL_SLOT(POOL_POD, i)->slaves = 0;
POOL_SLOT(POOL_POD, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_POD, i)->listPrev = 0;
POOL_SLOT(POOL_POD, i)->listNext = 0;
POOL_SLOT(POOL_POD, i)->managerIndex = THING_KIND_POD;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_DRONE_COUNT; i++) {
POOL_SLOT(POOL_DRONE, i)->vtable = (void **)g_droneVTable;
p=POOL_SLOT(POOL_DRONE, i);
POOL_SLOT(POOL_DRONE, i)->slaves = 0;
POOL_SLOT(POOL_DRONE, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_DRONE, i)->listPrev = 0;
POOL_SLOT(POOL_DRONE, i)->listNext = 0;
POOL_SLOT(POOL_DRONE, i)->managerIndex = THING_KIND_DRONE;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_MOTION_COUNT; i++) {
POOL_SLOT(POOL_MOTION, i)->vtable = (void **)g_motionVTable;
p=POOL_SLOT(POOL_MOTION, i);
POOL_SLOT(POOL_MOTION, i)->slaves = 0;
POOL_SLOT(POOL_MOTION, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_MOTION, i)->listPrev = 0;
POOL_SLOT(POOL_MOTION, i)->listNext = 0;
POOL_SLOT(POOL_MOTION, i)->managerIndex = THING_KIND_MOTION;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_SOUND_SEQ_COUNT; i++) {
POOL_SLOT(POOL_SOUND_SEQ, i)->vtable = (void **)g_soundSeqVTable;
p=POOL_SLOT(POOL_SOUND_SEQ, i);
POOL_SLOT(POOL_SOUND_SEQ, i)->slaves = 0;
POOL_SLOT(POOL_SOUND_SEQ, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_SOUND_SEQ, i)->listPrev = 0;
POOL_SLOT(POOL_SOUND_SEQ, i)->listNext = 0;
POOL_SLOT(POOL_SOUND_SEQ, i)->managerIndex = THING_KIND_SOUND_SEQ;
Daryl_InsertSlot(p);

}
for (i = 0; i < POOL_RADAR_BLIP_COUNT; i++) {
POOL_SLOT(POOL_RADAR_BLIP, i)->vtable = (void **)g_radarBlipVTable;
p=POOL_SLOT(POOL_RADAR_BLIP, i);
POOL_SLOT(POOL_RADAR_BLIP, i)->slaves = 0;
POOL_SLOT(POOL_RADAR_BLIP, i)->flags |= THING_FLAG_FREE;
POOL_SLOT(POOL_RADAR_BLIP, i)->listPrev = 0;
POOL_SLOT(POOL_RADAR_BLIP, i)->listNext = 0;
POOL_SLOT(POOL_RADAR_BLIP, i)->managerIndex = THING_KIND_RADAR_BLIP;
Daryl_InsertSlot(p);

}
}
}
#pragma pop
void OBoxHolder_Init(void);
void OConvexHullHolder_Init(void);
void ThingManager_DARYL_CreateMain(void);
void CollisionPairCache_Clear(void);
void CollisionTriCache_Clear(void);
/* Creates the thing manager: initializes collision holders and caches and clears the shared slave holders. */
void ThingManager_DARYL_Create(void) {
    OBoxHolder_Init();
    OConvexHullHolder_Init();
    ThingManager_DARYL_CreateMain();
    CollisionPairCache_Clear();
    CollisionTriCache_Clear();
    memset(g_aSharedSlaveHolder, 0, sizeof(g_aSharedSlaveHolder));
}

/* Calls every active thing's destroy method (vtable slot 1), then empties the active list and the per-type lists. */
void ThingManager_DARYL_Destroy(void) {
    PhysicalObject *thing;
    s32 i;
    u8 *base;
    u32 *p;

    for (thing = ((ThingManagerLists *)g_thingManager)->active; thing != NULL; thing = thing->listNext) {
        ((void (*)(PhysicalObject *))thing->vtable[THING_VT_RELEASE])(thing);
    }
    ((ThingManagerLists *)g_thingManager)->active = NULL;
    base = g_thingManager;
    for (i = 0; i < 3; i++, base += 0x18) {
        ((ThingManagerLists *)base)->freeLists[0] = NULL;
        ((ThingManagerLists *)base)->freeLists[1] = NULL;
        ((ThingManagerLists *)base)->freeLists[2] = NULL;
        ((ThingManagerLists *)base)->freeLists[3] = NULL;
        ((ThingManagerLists *)base)->freeLists[4] = NULL;
        ((ThingManagerLists *)base)->freeLists[5] = NULL;
    }
}

void ThingManager_DARYL_Release(void);
void MatrixCache_Init(void);
/* Initializes the DARYL thing manager: releases any existing state, then resets the matrix cache. */
void ThingManager_DARYL_Init(void) {
    ThingManager_DARYL_Release();
    MatrixCache_Init();
}

void SharedSlaveHolder_Release(void);
/* Releases the shared slaves and the thing list (twice, as the original does), then recreates the main thing. */
void ThingManager_DARYL_Release(void) {
    extern u8 g_thingManager[];
    u8 *thingList;
    SharedSlaveHolder_Release();
    thingList = g_thingManager + THING_MANAGER_ACTIVE_LIST;
    ThingManagerList_ReleaseAndRemoveAll(thingList);
    ThingManagerList_ReleaseAndRemoveAll(thingList);
    ThingManager_DARYL_CreateMain();
}

void ThingManagerList_RemoveReleasedThings(void *);
/* Sound sequences with this flag keep playing while the world is frozen. */
#define SOUND_SEQ_FLAG_PLAYS_FROZEN 0x00100000
/* Updates the looker object, then moves every sound sequence that plays while frozen, and finally purges released things. */
void ThingManager_MoveLookerOnly(void) {
    extern u8 g_thingManager[];
    u8 *thingList;
    ListedThing *thing;

    {
        void (**lookerVtable)(void *, void *) = (void (**)(void *, void *))POOL_SLOT(POOL_LOOKER, 0)->vtable;
        lookerVtable[THING_VT_PRE_MOVE]((u8 *)g_thingManager + POOL_LOOKER_BASE, POOL_SLOT(POOL_LOOKER, 0)->vtable);
    }

    thingList = (u8 *)g_thingManager + THING_MANAGER_ACTIVE_LIST;
    for (thing = *(ListedThing **)thingList; thing != 0; thing = thing->next) {
        void **thingVtable = thing->vtable;
        if (thingVtable == (void **)g_soundSeqVTable && (thing->flags & SOUND_SEQ_FLAG_PLAYS_FROZEN)) {
            ((void (*)(void *))thingVtable[THING_VT_MOVE])(thing);
        }
    }
    ThingManagerList_RemoveReleasedThings(thingList);
}

void ThingManager_MoveThings_DARYL_SUBTICK(void);
/* Per-frame thing update: while the world is frozen only the looker moves, otherwise all things step. */
void ThingManager_DARYL_Heartbeat(void) {
    extern u8 g_bFreezeWorld;
    if ((s8) g_bFreezeWorld != 0) {
        ThingManager_MoveLookerOnly();
        return;
    }
    ThingManager_MoveThings_DARYL_SUBTICK();
}

/* What ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ, ...) makes an effect from
   (as in CarA_HW.c and Creature.c). */
typedef struct EffectParams {
    Vec4Words position;         /* 0x00 */
    Vec4Words quaternion;       /* 0x10 */
    Vec4Words velocity;         /* 0x20 */
    Vec4Words angularVelocity;  /* 0x30 */
    u32 id;                     /* 0x40: the effect */
    s32 owner;                  /* 0x44: EventSeqParams layout */
    f32 timeScale;              /* 0x48 */
    f32 unk4C;
} EffectParams;

/* The surface a thing is made of (bounce, grip). */
#define THING_SURFACE(t) (((Surface *(*)(PhysicalObject *))(t)->vtable[THING_VT_GET_SURFACE_SCRIPT])(t))

/* A collision found in a sub-tick (and the pairs already pushed apart, g_aCI). */
typedef struct SubHit {
    f32 pos[4];             /* 0x00: contact point */
    f32 normal[4];          /* 0x10: points from other to thing */
    PhysicalObject *thing;  /* 0x20 */
    PhysicalObject *other;  /* 0x24: NULL for the terrain */
    Surface *material;      /* 0x28: the terrain surface hit */
    u8 pad2C[0x14];
    u8 type;                /* 0x40: SUBHIT_* */
    u8 pad41[0xF];
} SubHit;
/* SubHit.type: an overlap at time 0 (pushed apart instead of bounced), and the
   terrain's "resting on" contact. */
#define SUBHIT_OVERLAP 255
#define SUBHIT_GROUND 254
#define MAX_CI_PAIRS 8
/* Pushes apart only things slower than this (squared). */
#define MAX_PUSH_SPEED_SQ 40000.0f
/* Things that never move by themselves; two of them never collide. */
#define THING_IMMOVABLE (THING_FLAG_ANCHORED | THING_FLAG_FROZEN | THING_FLAG_STATIC)
/* Things that are not pushed or bounced by a hit (the other thing takes it all). */
#define THING_UNMOVED_BY_HITS (THING_FLAG_ANCHORED | THING_FLAG_FROZEN)
#define THING_TAKES_NO_PUSH (THING_FLAG_ANCHORED | THING_FLAG_RESTING | THING_FLAG_FROZEN)

extern SubHit g_aCI[MAX_CI_PAIRS];

static inline u32 CI_HasPair(PhysicalObject *thing, PhysicalObject *other) {
    u32 k;
    for (k = 0; k < MAX_CI_PAIRS; k++) {
        if ((g_aCI[k].thing == thing && g_aCI[k].other == other) ||
            (g_aCI[k].other == thing && g_aCI[k].thing == other)) {
            return 1;
        }
    }
    return 0;
}

static inline void SharedSlaveHolder_MoveDirect(void) {
    u32 i;
    for (i = 0; i < SHARED_SLAVE_HOLDER_COUNT; i++) {
        if (g_aSharedSlaveHolder[i].table != NULL) {
            PhysicalObject *thing = g_aSharedSlaveHolder[i].slaves;
            while (thing != NULL) {
                PhysicalObject *next = thing->listNext;
                ((void (*)(PhysicalObject *))thing->vtable[THING_VT_MOVE])(thing);
                if (Timer_Interrupt300()) {
                    /* renormalize the quaternion now and then */
                    f32 inv = 1.0f / Sqrt(
                        thing->quaternion[3] * thing->quaternion[3] +
                        (thing->quaternion[2] * thing->quaternion[2] +
                        (thing->quaternion[0] * thing->quaternion[0] +
                         thing->quaternion[1] * thing->quaternion[1])));
                    thing->quaternion[0] *= inv;
                    thing->quaternion[1] *= inv;
                    thing->quaternion[2] *= inv;
                    thing->quaternion[3] *= inv;
                }
                thing = next;
            }
        }
    }
}

/* Advances the frame counter, then lets every active thing with a grid cell
   update its rotational grid placement. The counter and the list head are
   volatile: the scheduler keeps the head load behind the counter store. */
static inline void ThingManagerList_RotationalGridMoveAll(volatile u32 *list) {
    extern volatile u32 g_frameCounter;
    PhysicalObject *thing;
    g_frameCounter++;
    for (thing = (PhysicalObject *)*list; thing; thing = thing->listNext) {
        if (thing->gridObject && !(thing->flags & (THING_FLAG_DISABLED | THING_FLAG_FROZEN)))
            Thing_RotationalGridMove(thing);
    }
}

#pragma push
#pragma dont_inline off
/* Sub-stepped physics for all things: advances moving things in slices up to the earliest terrain or
   thing collision, resolves each hit with an impulse (plus damage for car-vs-car), then finalises motion. */
void ThingManager_MoveThings_DARYL_SUBTICK(void)
{
    extern f32 lbl_803C85A4; /* 1.0e-5f: kept with 0.0f for the register allocation */
    f32 savedTime;
    u32 k;
    u32 *activeList;
    PhysicalObject *car;
    s32 i;
    s32 j;
    PhysicalObject *thing;
    u32 flags;
    PhysicalObject *moving[512];
    PhysicalObject **list;
    SubHit hit, ray;
    PhysicalObject *source, *other, *otherSource;
    s32 num;
    void *objects[1024]; /* (cell entry, thing) pairs */
    f32 time, dot, amount, dotOther, pushA, pushB;
    f32 cDot, cDotOther, invMass, invMassOther, restitution, restitutionOther, impulse, impact, impactOther;
    Surface *material;
    Struct64 tensor __attribute__((aligned(16))), orientation __attribute__((aligned(16))), diagonal __attribute__((aligned(16))), tempMatrix __attribute__((aligned(16)));
    f32 push[4] __attribute__((aligned(16))), min[4] __attribute__((aligned(16))), max[4] __attribute__((aligned(16))), angular[4] __attribute__((aligned(16))), angularOther[4] __attribute__((aligned(16))), negative[4] __attribute__((aligned(16))), arm[4] __attribute__((aligned(16))), cross[4] __attribute__((aligned(16))), world[4] __attribute__((aligned(16))), inertia[4] __attribute__((aligned(16))), local[4] __attribute__((aligned(16))), scaled[4] __attribute__((aligned(16))), armOther[4] __attribute__((aligned(16))), crossOther[4] __attribute__((aligned(16))), momentOther[4] __attribute__((aligned(16))), inertiaOther[4] __attribute__((aligned(16))), sum[4] __attribute__((aligned(16))), contact[4] __attribute__((aligned(16))), contactOther[4] __attribute__((aligned(16)));
    f32 epsilon, stopTime;
    f32 elapsed, remaining;
    f32 blend, change, limit;
    s32 damage, damageOther;
    s32 filter;
    u32 stalls=0, steps=0;
    s32 count = 0;
    f32 *normal;
    elapsed = lbl_803C857C;
    MemClr32(g_aCI, sizeof(g_aCI));
    CollisionPairCache_Heartbeat();
    CollisionTriCache_Heartbeat();
    activeList = (u32 *)(g_thingManager + THING_MANAGER_ACTIVE_LIST);
    car = (PhysicalObject *)*activeList;
    while (car != 0) {
        flags = car->flags;
        if ((flags & (THING_FLAG_DISABLED | THING_FLAG_NO_PRE_MOVE | THING_FLAG_FROZEN)) == 0) {
            ((void (*)(PhysicalObject *))car->vtable[THING_VT_PRE_MOVE])(car);
        }
        car->flags &= ~(THING_FLAG_PUSHED | THING_FLAG_SUBSTEP_DONE | THING_FLAG_RESTING | THING_FLAG_STUCK);
        if (car->shapeType != 0 && ((flags = car->flags) & THING_FLAG_DYNAMIC) != 0 && (flags & THING_FLAG_DISABLED) == 0) {
            moving[count++] = car;
            if (car->gridObject != 0 && (flags & THING_FLAG_FROZEN) == 0) {
                Thing_DynamicGridMove(car, g_fDeltaTimeSec);
            }
        }
        car = car->listNext;
    }
    normal = hit.normal;
    list = moving;
    stopTime = lbl_803C857C;
    epsilon = lbl_803C85A4;
    do {
    remaining = g_fDeltaTimeSec - elapsed;
    time = remaining;
    hit.thing = 0;
    hit.other = 0;
    hit.material = 0;
    for (i = 0; i < count; i++) {
        thing = list[i];
        savedTime = time;
        source = (PhysicalObject *)Thing_GetSource(thing);
        thing->flags |= THING_FLAG_SUBSTEP_DONE;
        flags = thing->flags;
        if ((flags & THING_FLAG_STUCK) || (flags & THING_FLAG_DISABLED)) continue;
        hit.type = 0;
        if (time != lbl_803C857C && !(flags & (THING_FLAG_DISABLED | THING_FLAG_NO_TERRAIN | THING_FLAG_FROZEN | THING_FLAG_NO_COLLIDE | THING_FLAG_STATIC)) &&
            (s8)Thing_HitsTerrain(thing, &time, &hit)) {
            if (hit.type == SUBHIT_OVERLAP) {
                if (PSVECDotProduct(thing, normal) < 0.0f) {
                    amount = 0.0f;
                    dot = PSVECDotProduct(thing, normal);
                    if (dot <= 15.5f) amount = -(dot - 15.5f);
                    thing->flags |= THING_FLAG_PUSHED | THING_FLAG_RESTING;
                    PSVECScale(normal, amount, push);
                    if (PSVECSquareMag(thing->separationVelocity) < MAX_PUSH_SPEED_SQ) {
                        thing->velocity[0] += push[0];
                        thing->velocity[1] += push[1];
                        thing->velocity[2] += push[2];
                        thing->separationVelocity[0] += push[0];
                        thing->separationVelocity[1] += push[1];
                        thing->separationVelocity[2] += push[2];
                    }
                }
                time = savedTime;
            } else if (hit.type == SUBHIT_GROUND) {
                dot = Distance_Plane(normal, hit.pos);
                if (dot < -g_groundSinkTolerance) {
                    f32 rayTime = 1.5f;
                    ray.type = 0;
                    g_groundSinkTolerance = 0.3f;
                    if ((s8)RayHitsTerrain(thing->position, hit.pos, &rayTime, &ray)) {
                    if (PSVECSquareMag(thing->separationVelocity) < MAX_PUSH_SPEED_SQ) {
                        thing->velocity[0] += ray.normal[0] * g_groundPushSpeed;
                        thing->velocity[1] += ray.normal[1] * g_groundPushSpeed;
                        thing->velocity[2] += ray.normal[2] * g_groundPushSpeed;
                        thing->separationVelocity[0] += ray.normal[0] * g_groundPushSpeed;
                        thing->separationVelocity[1] += ray.normal[1] * g_groundPushSpeed;
                        thing->separationVelocity[2] += ray.normal[2] * g_groundPushSpeed;
                    }
                    hit.type = SUBHIT_OVERLAP;
                    } else {
                    if (PSVECSquareMag(thing->separationVelocity) < MAX_PUSH_SPEED_SQ) {
                        thing->velocity[0] += normal[0] * g_groundPushSpeed;
                        thing->velocity[1] += normal[1] * g_groundPushSpeed;
                        thing->velocity[2] += normal[2] * g_groundPushSpeed;
                        thing->separationVelocity[0] += normal[0] * g_groundPushSpeed;
                        thing->separationVelocity[1] += normal[1] * g_groundPushSpeed;
                        thing->separationVelocity[2] += normal[2] * g_groundPushSpeed;
                    }
                    hit.type = SUBHIT_OVERLAP;
                    }
                    thing->flags |= THING_FLAG_PUSHED | THING_FLAG_TRANSLATED;
                    time = savedTime;
                } else {
                    thing->position[0] += normal[0] * g_groundSinkTolerance;
                    thing->position[1] += normal[1] * g_groundSinkTolerance;
                    thing->position[2] += normal[2] * g_groundSinkTolerance;
                    thing->flags |= THING_FLAG_TRANSLATED;
                    hit.type = 0;
                }
                hit.thing = thing;
                hit.other = 0;
            } else {
                hit.thing = thing;
                hit.other = 0;
            }
        }
        flags = thing->flags;
        if (flags & (THING_FLAG_NO_THING_COLLIDE | THING_FLAG_NO_COLLIDE)) continue;
        if (!(time > lbl_803C857C)) continue;
        filter = 4;
        if (flags & THING_IMMOVABLE) filter = 0;
        Thing_GetDynamicMinMax(thing,min,max,remaining);
        num = Grid_GetObjects(min,max,filter|3,objects,512);
        hit.type = 0;
        for (j=0;j<num;j++) {
            u32 otherFlags, thingFlags;
            other = objects[j*2+1];
            savedTime = time;
            otherSource = (PhysicalObject *)Thing_GetSource(other);
            otherFlags = other->flags;
            if (otherFlags & THING_FLAG_SUBSTEP_DONE) continue;
            if (source && source==other) continue;
            if (otherSource && otherSource==thing) continue;
            if (!(otherFlags & (THING_FLAG_SOLID | THING_FLAG_DYNAMIC)) ||
                (otherFlags & (THING_FLAG_DISABLED | THING_FLAG_STUCK | THING_FLAG_NO_COLLIDE))) continue;
            thingFlags = thing->flags;
            if ((thingFlags & THING_IMMOVABLE) && (otherFlags & THING_IMMOVABLE)) continue;
            if ((otherFlags & THING_FLAG_FROZEN) && (thingFlags & THING_FLAG_FROZEN)) continue;
            if (CI_HasPair(thing, other)) continue;
            if ((s8)Thing_TestThingCollision(thing,other,&time,&hit)) {
                if (hit.type == SUBHIT_OVERLAP &&
                    THING_SURFACE(thing)->bounce > 0.0f &&
                    THING_SURFACE(other)->bounce > 0.0f &&
                    thing->hitPoints>0 && other->hitPoints>0) {
                    pushA = 0.0f;
                    pushB = 0.0f;
                    dot = PSVECDotProduct(thing,normal);
                    dotOther = PSVECDotProduct(other,normal);
                    dot -= 5.5f;
                    if (dot <= 0.0f) pushA = -dot;
                    dotOther += 5.5f;
                    if (dotOther >= 0.0f) pushB = dotOther;
                    thing->flags |= THING_FLAG_PUSHED;
                    other->flags |= THING_FLAG_PUSHED;
                    if (thing->flags & THING_TAKES_NO_PUSH) {
                        pushB += pushA;
                        thing->flags &= ~THING_FLAG_PUSHED;
                        pushA = 0.0f;
                    } else if (other->flags & THING_TAKES_NO_PUSH) {
                        pushA += pushB;
                        other->flags &= ~THING_FLAG_PUSHED;
                        pushB = 0.0f;
                    }
                    if (PSVECSquareMag(thing->separationVelocity) < MAX_PUSH_SPEED_SQ) {
                        thing->velocity[0] += normal[0]*pushA;
                        thing->velocity[1] += normal[1]*pushA;
                        thing->velocity[2] += normal[2]*pushA;
                        thing->separationVelocity[0] += normal[0]*pushA;
                        thing->separationVelocity[1] += normal[1]*pushA;
                        thing->separationVelocity[2] += normal[2]*pushA;
                    }
                    if (PSVECSquareMag(other->separationVelocity) < MAX_PUSH_SPEED_SQ) {
                        other->velocity[0] -= normal[0]*pushB;
                        other->velocity[1] -= normal[1]*pushB;
                        other->velocity[2] -= normal[2]*pushB;
                        other->separationVelocity[0] -= normal[0]*pushB;
                        other->separationVelocity[1] -= normal[1]*pushB;
                        other->separationVelocity[2] -= normal[2]*pushB;
                    }
                    for (k = 0; k < MAX_CI_PAIRS; k++) {
                        if (!g_aCI[k].thing) {
                            g_aCI[k].thing = thing;
                            g_aCI[k].other = other;
                            goto restore_time;
                        }
                    }
                    Dprintf("out of CI slots\n");
                restore_time:
                    time = savedTime;
                } else {
                    hit.thing=thing;
                    hit.other=other;
                    hit.material=0;
                }
            }
        }
    }

    if (time <= stopTime) {
        stalls++;
        time=stopTime;
        if (stalls>10) {
            if (!(hit.thing->flags & THING_UNMOVED_BY_HITS)) {
                hit.thing->velocity[0]=stopTime;
                hit.thing->velocity[1]=stopTime;
                hit.thing->velocity[2]=stopTime;
                hit.thing->flags |= THING_FLAG_STUCK;
            }
            if (hit.other && !(hit.other->flags & THING_UNMOVED_BY_HITS)) {
                hit.other->velocity[0]=0.0f;
                hit.other->velocity[1]=0.0f;
                hit.other->velocity[2]=0.0f;
                hit.other->flags |= THING_FLAG_STUCK;
            }
        }
    } else {
        stalls=0;
        for(i=0;i<count;i++) {
            thing=list[i];
            if (!(thing->flags & THING_FLAG_FROZEN)) {
                thing->position[0] += thing->velocity[0]*time;
                thing->position[1] += thing->velocity[1]*time;
                thing->position[2] += thing->velocity[2]*time;
                thing->flags |= THING_FLAG_TRANSLATED;
            }
        }
    }
    if (hit.thing) {
        cDot=PSVECDotProduct(normal,hit.thing);
        cDotOther=0.0f;
        invMass=0.0f;
        invMassOther=0.0f;
        material=THING_SURFACE(hit.thing);
        restitution=material->bounce;
        damage = hit.thing->impactDamage;
        damageOther = 0;
        restitutionOther=1.0f;
        *(Vec4Words *)angularOther = *(Vec4Words *)lbl_800CD254;
        if (!hit.other && hit.thing->vtable == (void **)g_carAVTable &&
            PSVECDotProduct(&hit.thing->orientation[4],normal) < 0.5f) {
            restitution *= CarA_GetImpactMultiplier(hit.thing,&hit,1.0f);
            if (hit.thing->orientation[5]<0.0f) {
                blend = (hit.material->grip * 0.6f) *
                        THING_SURFACE(hit.thing)->grip;
                negative[0]=-hit.thing->velocity[0];
                negative[1]=-hit.thing->velocity[1];
                negative[2]=-hit.thing->velocity[2];
                if (blend>1.0f) blend=1.0f;
                {
                    f32 mag = PSVECSquareMag(negative);
                    if (mag) PSVECNormalize(negative,negative);
                }
                normal[0]=(1.0f-blend)*normal[0]+blend*negative[0];
                normal[1]=(1.0f-blend)*normal[1]+blend*negative[1];
                normal[2]=(1.0f-blend)*normal[2]+blend*negative[2];
                {
                    f32 mag = PSVECSquareMag(normal);
                    if (mag) PSVECNormalize(normal,normal);
                }
            }
        }
        if (!(hit.thing->flags & THING_UNMOVED_BY_HITS) || hit.thing->hitPoints==0)
            invMass=1.0f / ((f32 (*)(PhysicalObject *))hit.thing->vtable[THING_VT_GET_MASS])(hit.thing);
        if (hit.thing->vtable == (void **)g_carAVTable &&
            (!hit.other || (hit.other->hitPoints!=0 && (hit.other->flags & THING_FLAG_FROZEN) &&
             THING_SURFACE(hit.other)->bounce>0.0f))) {
            thing = hit.thing;
            limit=((PlayerCar *)thing)->config->camera->maxHitSpeed *
                (0.7f * CarA_GetImpactMultiplier(thing,&hit,1.0f)+0.3f);
            if (cDot>limit) {
                change=limit-cDot; cDot=limit;
                hit.thing->velocity[0]+=normal[0]*change;
                hit.thing->velocity[1]+=normal[1]*change;
                hit.thing->velocity[2]+=normal[2]*change;
            } else if (cDot < -limit) {
                change=-limit-cDot; cDot=-limit;
                hit.thing->velocity[0]+=normal[0]*change;
                hit.thing->velocity[1]+=normal[1]*change;
                hit.thing->velocity[2]+=normal[2]*change;
            }
        }
        PSVECSubtract(hit.pos,hit.thing->position,arm);
        PSVECCrossProduct(arm,normal,cross);
        ((void (*)(PhysicalObject *, f32 *))hit.thing->vtable[THING_VT_GET_INVERSE_LOCAL_INERTIA_TENSOR])(hit.thing,inertia);
        InverseXformVecOrientation(hit.thing->orientation,cross,local);
        scaled[0]=inertia[0]*local[0];
        scaled[1]=inertia[1]*local[1];
        scaled[2]=inertia[2]*local[2];
        XformVecOrientation(hit.thing->orientation,scaled,world);
        PSVECCrossProduct(world,arm,angular);
        if (hit.other) {
            cDotOther=PSVECDotProduct(normal,hit.other);
            material=THING_SURFACE(hit.other);
            restitutionOther=material->bounce;
            if (!(hit.other->flags & THING_UNMOVED_BY_HITS) || hit.other->hitPoints==0)
                invMassOther=1.0f / ((f32 (*)(PhysicalObject *))hit.other->vtable[THING_VT_GET_MASS])(hit.other);
            if ((s32)hit.other->managerIndex==THING_KIND_CAR) {
                restitutionOther *= CarA_GetImpactMultiplier(hit.other,&hit,-1.0f);
                if ((s32)hit.thing->managerIndex==THING_KIND_CAR) {
                    WorldInfo *info = g_worldData[0]->info;
                    f32 diff;
                    f32 low = info->crashSpeedMin;
                    f32 speed = cDotOther-cDot;
                    u32 n = info->numCrashEffects;
                    f32 high = info->crashSpeedMax;
                    if (speed > low) {
                        diff = high-low;
                        if (diff && n) {
                            u32 index = (u32)(n*((speed-low)/diff));
                            u32 type;
                            if (index>n) index=n;
                            type = info->crashEffects[index-1];
                            if (type) {
                                EffectParams params;
                                params.id = type;
                                params.position = *(Vec4Words *)hit.pos;
                                params.velocity = *(Vec4Words *)g_zeroVector;
                                params.owner = 0;
                                params.timeScale = 0.0f;
                                params.unk4C = 0.0f;
                                params.angularVelocity = *(Vec4Words *)g_zeroVector;
                                params.quaternion = *(Vec4Words *)g_zeroVector;
                                ThingManager_DARYL_CreateThing(THING_KIND_EVENT_SEQ,&params);
                            }
                        }
                    }
                }
            }
            if ((s32)hit.other->managerIndex==THING_KIND_CAR && (hit.thing->flags & THING_FLAG_FROZEN) &&
                hit.thing->hitPoints!=0 && restitution>0.0f) {
                f32 d;
                f32 lim=((PlayerCar *)hit.other)->config->camera->maxHitSpeed;
                if (cDotOther>lim) {
                    d=lim-cDotOther; cDotOther=lim;
                    hit.other->velocity[0]+=normal[0]*d;
                    hit.other->velocity[1]+=normal[1]*d;
                    hit.other->velocity[2]+=normal[2]*d;
                } else if (cDotOther < -lim) {
                    d=-lim-cDotOther; cDotOther=-lim;
                    hit.other->velocity[0]+=normal[0]*d;
                    hit.other->velocity[1]+=normal[1]*d;
                    hit.other->velocity[2]+=normal[2]*d;
                }
            }
            PSVECSubtract(hit.pos,hit.other->position,armOther);
            orientation=*(Struct64 *)hit.other->orientation;
            diagonal=g_identity;
            ((void (*)(PhysicalObject *, f32 *))hit.other->vtable[THING_VT_GET_INVERSE_LOCAL_INERTIA_TENSOR])(hit.other,inertiaOther);
            TransposeSubMatrix(&orientation);
            ((f32 *)&diagonal)[0]=inertiaOther[0];
            ((f32 *)&diagonal)[5]=inertiaOther[1];
            ((f32 *)&diagonal)[10]=inertiaOther[2];
            MultiplySubMatrix(&diagonal,hit.other->orientation,&tempMatrix);
            MultiplySubMatrix(&orientation,&tempMatrix,&tensor);
            PSVECCrossProduct(armOther,normal,crossOther);
            XformVecOrientation(&tensor,crossOther,momentOther);
            PSVECCrossProduct(momentOther,armOther,angularOther);
            damageOther = hit.other->impactDamage;
        } else {
            material=hit.material;
            if (material) restitutionOther=material->bounce;
        }
        impulse=(cDot-cDotOther)*-(1.0f+_fabs(restitution*restitutionOther));
        PSVECAdd(angular,angularOther,sum);
        amount=PSVECDotProduct(sum,normal);
        impulse/= (invMass+invMassOther)*PSVECDotProduct(normal,normal)+amount;
        if (restitutionOther < 0.0f) impact = 0.0f; else impact = impulse;
        if (restitution < 0.0f) impactOther = 0.0f; else impactOther = -impulse;

        if (hit.other &&
            hit.thing->vtable == (void **)g_carAVTable &&
            hit.other->vtable == (void **)g_carAVTable) {
            PlayerCar *c1 = (PlayerCar *)hit.thing;
            material = (Surface *)c1->config->stats->box;
            contact[0] = hit.pos[0]-c1->position[0];
            contact[1] = hit.pos[1]-c1->position[1];
            contact[2] = hit.pos[2]-c1->position[2];
            if (FloatsEqual(PSVECDotProduct(c1->forward,contact)-c1->centerOfMass[2],material->bounce,0.3f)) {
                damage = (s32)(-impulse * c1->config->camera->ramDamage * PSVECDotProduct(&hit.thing->orientation[8],normal));
                otherSource = hit.thing->player;
                if (otherSource && !(s8)Player_IsHuman(otherSource))
                    damage = (s32)(damage * ((Player *)hit.thing->player)->aiConfig[7]);
            }
            thing = hit.other;
            material = (Surface *)((PlayerCar *)thing)->config->stats->box;
            contactOther[0] = hit.pos[0]-thing->position[0];
            contactOther[1] = hit.pos[1]-thing->position[1];
            contactOther[2] = hit.pos[2]-thing->position[2];
            if (FloatsEqual(PSVECDotProduct(((PlayerCar *)thing)->forward,contactOther)-((PlayerCar *)thing)->centerOfMass[2],material->bounce,0.3f)) {
                damageOther = (s32)(impulse * ((PlayerCar *)thing)->config->camera->ramDamage * PSVECDotProduct(&hit.other->orientation[8],normal));
                otherSource = hit.other->player;
                if (otherSource && !(s8)Player_IsHuman(otherSource))
                    damageOther = (s32)(damageOther * ((Player *)hit.other->player)->aiConfig[7]);
            }
        }
        ((void (*)(PhysicalObject *, SubHit *, s32, f32))hit.thing->vtable[THING_VT_DYNAMIC_COLLIDE_IMPACT])(hit.thing,&hit,damageOther,impact);
        Thing_DynamicGridMove(hit.thing,remaining);
        if (hit.other) {
            ((void (*)(PhysicalObject *, SubHit *, s32, f32))hit.other->vtable[THING_VT_DYNAMIC_COLLIDE_IMPACT])(hit.other,&hit,damage,impactOther);
            Thing_DynamicGridMove(hit.other,remaining);
        }
    }
    for(i=0;i<count;i++) {
        thing=list[i];
        ((void (*)(PhysicalObject *, f32))thing->vtable[THING_VT_DYNAMIC_ROTATION])(thing,time);
        thing->flags &= ~THING_FLAG_SUBSTEP_DONE;
    }
    if (time < epsilon && steps>100) elapsed=g_fDeltaTimeSec;
    elapsed+=time;
    steps++;
    } while (elapsed<g_fDeltaTimeSec);
    ThingManagerList_RotationalGridMoveAll(activeList);
    for (thing=(PhysicalObject *)*activeList; thing; thing=thing->listNext) {
        if (!(thing->flags & THING_FLAG_PUSHED)) {
            thing->velocity[0] -= thing->separationVelocity[0];
            thing->velocity[1] -= thing->separationVelocity[1];
            thing->velocity[2] -= thing->separationVelocity[2];
            thing->separationVelocity[0]=0.0f;
            thing->separationVelocity[1]=0.0f;
            thing->separationVelocity[2]=0.0f;
        }
        if (thing->vtable == (void **)g_carAVTable) {
            thing->velocity[0] -= g_fDeltaTimeSec * (((PlayerCar *)thing)->sideHop * thing->orientation[0]);
            thing->velocity[1] -= g_fDeltaTimeSec * (((PlayerCar *)thing)->sideHop * thing->orientation[1]);
            thing->velocity[2] -= g_fDeltaTimeSec * (((PlayerCar *)thing)->sideHop * thing->orientation[2]);
        }
        if (!(thing->flags & THING_FLAG_DISABLED)) {
            ((void (*)(PhysicalObject *))thing->vtable[THING_VT_MOVE])(thing);
            if (!(thing->flags & THING_FLAG_FROZEN) && thing->gridObject) Thing_StaticGridMove(thing);
            Thing_MoveSlaves(thing);
        }
    }
    SharedSlaveHolder_MoveDirect();
    ThingManagerList_RemoveReleasedThings(activeList);
}

s32 Gfx_FrustrumCullSphereTestAllWindows(void *, f32);
/* Walks the active thing list and, for each thing that is not flagged hidden and passes the
 * frustum sphere test, draws it and its slaves (which must not ray-collide with it). */
void ThingManager_DARYL_Render(void) {
    PhysicalObject *thing;
    for (thing = ((ThingManagerLists *)g_thingManager)->active; thing != NULL; thing = thing->listNext) {
        if (!(thing->flags & (THING_FLAG_DISABLED | THING_FLAG_RELEASED)) &&
            Gfx_FrustrumCullSphereTestAllWindows(thing->position, thing->radius) != 0) {
            ((void (*)(PhysicalObject *))thing->vtable[THING_VT_DRAW])(thing);
            g_pNoRayCollideThing = (u32)thing;
            Thing_DrawSlaves(thing);
        }
    }
    g_pNoRayCollideThing = 0;
}

/* Takes a free thing of the given type off its free list, puts it at the head of the active list and runs its init callback with params. Returns the thing, or 0 if its free list is empty. */
void *ThingManager_DARYL_CreateThing(s32 type, void *params) {
    u8 *base = (u8 *)g_thingManager + 0x80000;
    u8 *slot = base + type * 4;
    PhysicalObject *thing = *(PhysicalObject **)(slot - 0x548C);
    if (thing == 0) {
        thing = 0;
    } else {
        *(PhysicalObject **)(slot - 0x548C) = thing->listNext;
        if (*(PhysicalObject **)(slot - 0x548C) != 0) (*(PhysicalObject **)(slot - 0x548C))->listPrev = 0;
        thing->listNext = 0;
    }
    if (thing != 0) {
        PhysicalObject **head = (PhysicalObject **)((u8 *)g_thingManager + THING_MANAGER_ACTIVE_LIST);
        thing->listNext = *head;
        thing->listPrev = 0;
        if (thing->listNext != 0) thing->listNext->listPrev = thing;
        *head = thing;
        ((void (*)(PhysicalObject *, void *))thing->vtable[THING_VT_INIT])(thing, params);
        return thing;
    }
    return 0;
}

/* Takes the first free slave thing of the given type from its free list, runs its
   init callback with initData, sets its slave flag and marks it as slave-created
   (THING_FLAG_SLAVE). Returns NULL when the free list is empty. */
void *ThingManager_DARYL_CreateSlave(s32 type, void *initData, s32 slaveFlag)
{
    u8 *base = (u8 *)g_thingManager + 0x80000;
    u8 *m = base + type * 4;
    PhysicalObject *thing = *(PhysicalObject **)(m - 0x548c);
    if (thing == NULL) {
        thing = NULL;
    } else {
        *(PhysicalObject **)(m - 0x548c) = thing->listNext;
        if (*(PhysicalObject **)(m - 0x548c) != NULL) {
            (*(PhysicalObject **)(m - 0x548c))->listPrev = NULL;
        }
        thing->listNext = NULL;
    }
    if (thing != NULL) {
        ((void (*)(void *, void *))thing->vtable[0])(thing, initData);
        thing->slaveFlag = slaveFlag;
        thing->flags |= THING_FLAG_SLAVE;
        return thing;
    }
    return NULL;
}


/* Tests the oriented box `box` against every solid, collidable thing near `self`
   (found via the grid); returns 1 on the first hit, filling in `result`. */
s32 OBox_CollideAllThingsZeroTime(s32 box, void *self, s32 result) {
    u32 i;
    PhysicalObject *other;
    CollisionInfo *res = (CollisionInfo *)result;
    PhysicalObject *me = self;
    f32 lo[3] __attribute__((aligned(16)));
    f32 hi[3] __attribute__((aligned(16)));
    u32 list[0x100][2];
    u32 n;
    f32 r;
    f32 d;
    Thing_GetStaticRotationalMinMax(me, lo, hi);
    n = Grid_GetObjects(lo, hi, 5, list, 0x100);
    for (i = 0; i < n; i++) {
        other = (PhysicalObject *)list[i][1];
        if ((other->flags & THING_FLAG_NO_COLLIDE) == 0 && other->shapeType != THING_SHAPE_POINT && other != me) {
            d = PSVECSquareDistance(me->position, other->position);
            if ((other->radius + me->radius) * (other->radius + me->radius) > d) {
                r = kMinTargetDistSq;
                if (other->shapeType == THING_SHAPE_BOX) {
                    u8 *(*getOBox)(void *) = (u8 *(*)(void *))other->vtable[THING_VT_GET_ORIENTED_COLLISION];
                    u8 *obb = getOBox(other);
                    if ((s8)OBoxHitsOBoxZeroTime((u8 *)box, obb, (u8 *)res) != 0) {
                        if (res != 0) {
                            res->objectA = (u32)me;
                            res->objectB = (u32)other;
                        }
                        r = 0.0f;
                    } else {
                        r = kMinTargetDistSq;
                    }
                }
                if (r < kMinTargetDistSq) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

s8 SegmentVsSphere(f32 *, void *, f32 *, f32);
extern u32 g_pNoRayCollideThing;
/* Casts a ray segment (origin + dir * *maxT) against nearby grid objects; on a closer hit writes the new distance to *maxT and returns 1. */
s32 RayHitsObjects_Aux(f32 *origin, f32 *dir, f32 *maxT, s32 flags) {
    struct {
        u32 layer;  /* GridKey (Grid_GetObjects) */
        PhysicalObject *obj;
    } hits[512];
    f32 boxMin[4] __attribute__((aligned(16)));
    f32 boxMax[4] __attribute__((aligned(16)));
    f32 end[4] __attribute__((aligned(16)));
    f32 bestT;
    u32 count;
    s32 i;
    PhysicalObject *obj;

    bestT = *maxT;
    *(Vec4Words *)boxMax = *(Vec4Words *)origin;
    end[0] = dir[0] * bestT + origin[0];
    end[1] = dir[1] * bestT + origin[1];
    end[2] = dir[2] * bestT + origin[2];
    *(Vec4Words *)boxMin = *(Vec4Words *)end;
    if (origin[0] < boxMin[0]) boxMin[0] = origin[0];
    if (origin[1] < boxMin[1]) boxMin[1] = origin[1];
    if (origin[2] < boxMin[2]) boxMin[2] = origin[2];
    if (end[0] > boxMax[0]) boxMax[0] = end[0];
    if (end[1] > boxMax[1]) boxMax[1] = end[1];
    if (end[2] > boxMax[2]) boxMax[2] = end[2];

    count = Grid_GetObjects(boxMin, boxMax, 5, hits, 0x200);
    for (i = 0; i < count; i++) {
        obj = hits[i].obj;
        if (!(obj->flags & THING_FLAG_NO_COLLIDE) && (u32)obj != g_pNoRayCollideThing &&
            SegmentVsSphere(obj->position, origin, end, obj->radius) != 0) {
            void **vtable = obj->vtable;
            f32 hitT = ((f32 (*)(void *, f32 *, f32 *, s32, f32))vtable[THING_VT_COLLIDE_WITH_RAY])(obj, origin, dir, flags, bestT);
            if (hitT < *maxT) {
                bestT = hitT;
            }
        }
    }
    if (bestT < *maxT) {
        *maxT = bestT;
        return 1;
    }
    return 0;
}

/* Returns 1 if the ray hits the terrain or any solid object; 0 if no world is loaded or nothing is hit. */
s32 RayHitsTerrainAndObjects(void *origin, void *dir, void *maxT, s32 flags) {
    s32 terrainHit;
    if (g_worldData[0] == NULL || g_worldData[0]->bounds == NULL) {
        return 0;
    }
    terrainHit = RayHitsTerrain_Aux3((s32)origin, dir, (s32)maxT, flags);
    if ((s8)RayHitsObjects_Aux((f32 *)origin, (f32 *)dir, (f32 *)maxT, flags) != 0) {
        return 1;
    }
    return terrainHit;
}

/* Returns 1 if the thing's oriented box overlaps terrain or any nearby solid object at zero movement time. */
s8 OBoxHitsTerrainAndObjectsZeroTime(s32 box, PhysicalObject *thing, void *terrainArg) {
    struct {
        u32 layer;  /* GridKey (Grid_GetObjects) */
        PhysicalObject *obj;
    } hits[96];
    f32 hi[4];
    f32 lo[4];
    f32 minDist;
    f32 dist;
    PhysicalObject *other;
    u32 count;
    u32 i;
    s32 result;
    void **entry;

    minDist = kMinTargetDistSq;
    if (!(thing->flags & THING_FLAG_NO_TERRAIN) && (s8)OBoxHitsTerrain(box, g_zeroVector, &minDist, (s32)terrainArg) != 0) {
        return 1;
    }
    if (thing->flags & THING_FLAG_NO_THING_COLLIDE) {
        result = 0;
    } else {
        Thing_GetStaticRotationalMinMax((u8 *)thing, lo, hi);
        count = Grid_GetObjects(lo, hi, 5, hits, 0x60);
        entry = (void **)hits;
        for (i = 0; i < count; entry += 2, i++) {
            other = (PhysicalObject *)entry[1];
            if (!(other->flags & THING_FLAG_NO_COLLIDE) && other->shapeType != THING_SHAPE_POINT && other != thing &&
                (other->radius + thing->radius) * (other->radius + thing->radius) >
                    PSVECSquareDistance(thing->position, other->position)) {
                if (other->shapeType == THING_SHAPE_BOX) {
                    void **vt = other->vtable;
                    dist = OBoxHitsOBox((u8 *)box, g_zeroVector,
                                        ((u8 *(*)(PhysicalObject *))vt[THING_VT_GET_ORIENTED_COLLISION])(other), g_zeroVector, 0, kMinTargetDistSq);
                }
                if (dist < kMinTargetDistSq) {
                    result = 1;
                    goto done;
                }
            }
        }
        result = 0;
    }
done:
    return result;
}

/* Zero-time box collision test: terrain edges first (unless the thing ignores terrain), then all other things. Returns 1 on a hit. */
s8 OBoxHitsTerrainAndObjectsZeroTimeEdgesOnly(s32 box, PhysicalObject *thing, void *terrainArg) {
    if (!(thing->flags & THING_FLAG_NO_TERRAIN) && (s8)OBoxHitsTerrainZeroTimeEdgesOnly(box, (s32)terrainArg, terrainArg) != 0) {
        return 1;
    }
    return OBox_CollideAllThingsZeroTime(box, thing, (s32)terrainArg);
}

typedef struct RayTargetInfo {
    char pad_00[0x11];
    u8 category;
    char pad_12[6];
    s32 extraFlags;
} RayTargetInfo;

typedef struct RayTargetBody {
    char pad_00[0x10];
    RayTargetInfo *info;
} RayTargetBody;

typedef struct RayTargetVTable {
    char pad_00[0x38];
    f32 (*intersectRay)(void *obj, f32 *origin, f32 *dir, f32 *tmp, f32 maxT);
} RayTargetVTable;

typedef struct RayTargetObject {
    char pad_00[0x40];
    f32 center[4];
    char pad_50[0x20];
    f32 radius;
    u32 flags;
    char pad_78[0x14];
    RayTargetVTable *vtable;
    char pad_90[0x30];
    RayTargetBody *body;
} RayTargetObject;

/* Sweeps the ray origin->target through nearby grid objects; shrinks *maxT to the nearest hit distance. */
s32 RayHitsObjects_GetObject(f32 *origin, f32 *target, f32 *maxT, s8 a, s8 b) {
    struct {
        u32 layer;  /* GridKey (Grid_GetObjects) */
        RayTargetObject *obj;
    } hits[256];
    f32 tmp[20] __attribute__((aligned(16)));
    f32 end[4] __attribute__((aligned(16)));
    f32 dir[4] __attribute__((aligned(16)));
    f32 bmin[4] __attribute__((aligned(16)));
    f32 bmax[4] __attribute__((aligned(16)));
    f32 t;
    u32 count;
    s32 i;
    RayTargetObject *obj;
#define INFO (obj->body->info)

    t = *maxT;
    dir[0] = target[0] - origin[0];
    dir[1] = target[1] - origin[1];
    dir[2] = target[2] - origin[2];
    end[0] = dir[0] * t + origin[0];
    end[1] = dir[1] * t + origin[1];
    end[2] = dir[2] * t + origin[2];
    *(Vec4Words *)bmin = *(Vec4Words *)target;
    *(Vec4Words *)bmax = *(Vec4Words *)origin;
    if (origin[0] < bmin[0]) bmin[0] = origin[0];
    if (origin[1] < bmin[1]) bmin[1] = origin[1];
    if (origin[2] < bmin[2]) bmin[2] = origin[2];
    if (target[0] > bmax[0]) bmax[0] = target[0];
    if (target[1] > bmax[1]) bmax[1] = target[1];
    if (target[2] > bmax[2]) bmax[2] = target[2];

    count = Grid_GetObjects(bmin, bmax, 4, hits, 0x100);
    for (i = 0; i < count; i++) {
        obj = hits[i].obj;
        if (!(obj->flags & 2)
            && ((a == 1 && INFO->category == 0 && INFO->extraFlags == 0)
                || (b == 1 && (INFO->category == 1 || INFO->extraFlags != 0)))
            && SegmentVsSphere(obj->center, origin, end, obj->radius) != 0) {
            RayTargetVTable *vt = obj->vtable;
            f32 r = vt->intersectRay(obj, origin, dir, tmp, t);
            if (r < *maxT) {
                t = r;
            }
        }
    }
    if (t < *maxT) {
        *maxT = t;
        return 0;
    }
    return 0;
}

/* Collects the car slots in g_thingManager that are not free or disabled into list (up to 8). Returns how many were found. */
s32 ThingManager_GetActiveCars(u32 *list, s32 max) {
    s32 n = 0;
    s32 i;
    for (i = 0; i < THING_MANAGER_MAX_CARS; i++) {
        u8 *car = g_thingManager + i * THING_MANAGER_CAR_STRIDE + THING_MANAGER_CARS_OFFSET;
        if (!(((struct PhysicalObject *)car)->flags & THING_FLAG_INACTIVE_MASK)) {
            list[n++] = (u32)car;
        }
    }
    return n;
}

/* Collects the item slots in g_thingManager whose flags have neither THING_FLAG_FREE nor THING_FLAG_DISABLED set into list. Returns how many were found. */
s32 ThingManager_GetActiveItems(PhysicalObject **list) {
    s32 count = 0;
    s32 i;
    for (i = 0; i < THING_MANAGER_MAX_ITEMS; i++) {
        PhysicalObject *item = (PhysicalObject *)(g_thingManager + THING_MANAGER_ITEMS_OFFSET + i * THING_MANAGER_ITEM_STRIDE);
        if (!(item->flags & THING_FLAG_INACTIVE_MASK)) {
            list[count++] = item;
        }
    }
    return count;
}

s32 ThingManager_GetActiveSoundSequences(void **sequenceList, s32 unused) {
    s32 sequenceCount = 0;
    s32 i;
    /* Collect sound sequences that are neither free nor disabled. */
    for (i = 0; i < POOL_SOUND_SEQ_COUNT; i++) {
        PhysicalObject *sequence = (PhysicalObject *)(g_thingManager + i * POOL_SOUND_SEQ_STRIDE + POOL_SOUND_SEQ_BASE);
        if (!(sequence->flags & THING_FLAG_INACTIVE_MASK)) {
            sequenceList[sequenceCount++] = sequence;
        }
    }
    return sequenceCount;
}

/* Fills out with up to 8 active car slots (the targets for AI and cameras). Returns how many were found. */
int GetAllTargets(u8 **out) {
    return ThingManager_GetActiveCars((u32 *)out, THING_MANAGER_MAX_CARS);
}

static inline s32 ThingManager_GetActiveDestructibles(u32 *list) {
    s32 n = 0;
    s32 i;
    for (i = 0; i < POOL_DESTRUCTIBLE_COUNT; i++) {
        u8 *t = g_thingManager + i * POOL_DESTRUCTIBLE_STRIDE + POOL_DESTRUCTIBLE_BASE;
        if (!(((PhysicalObject *)t)->flags & THING_FLAG_INACTIVE_MASK)) {
            list[n++] = (u32)t;
        }
    }
    return n;
}

extern f32 kMinTargetDistSq;
extern f32 lbl_803C857C;
extern f32 kTargetConeDotMin;
/* Returns the first candidate thing (cars, two special things, destructibles) that is
   at least 1 unit away from origin and within the cone (dot > 0.8) around dir;
   falls back to the looker if none is found. */
/* Returns the first thing of list[0..count) that is at least 1 unit from origin and inside the cone around dir. */
#define RETURN_FIRST_IN_CONE(list)                                                              {                                                                                               u32 i;                                                                                      void **pp = list;                                                                           f32 minDistSq = kMinTargetDistSq;                                                           for (i = 0; i < count; pp++, i++) {                                                             Vec4Copy dirNorm, delta;                                                                    PSVECSubtract((s32)((PhysicalObject *)*pp)->position, origin, &delta);                      dirNorm = delta;                                                                            if (PSVECSquareMag((f32 *)&delta) < minDistSq)                                                  continue;                                                                               if (PSVECSquareMag((f32 *)&dirNorm))                                                            PSVECNormalize((f32 *)&dirNorm, (f32 *)&dirNorm);                                       if (PSVECDotProduct(dir, &dirNorm) > kTargetConeDotMin)                                         return list[i];                                                                     }                                                                                       }
void *FindHost(s32 origin, void *dir) {
    u8 *base = g_thingManager;
    void *cars[8];
    void *single[8];
    void *destructibles[POOL_DESTRUCTIBLE_COUNT];
    u32 count;

    count = ThingManager_GetActiveCars((u32 *)cars, THING_MANAGER_MAX_CARS);
    {
        /* RETURN_FIRST_IN_CONE(cars), with its locals the other way round */
        void **pp = cars;
        u32 i;
        f32 minDistSq = kMinTargetDistSq;
        for (i = 0; i < count; pp++, i++) {
            Vec4Copy dirNorm, delta;
            PSVECSubtract((s32)((PhysicalObject *)*pp)->position, origin, &delta);
            dirNorm = delta;
            if (PSVECSquareMag((f32 *)&delta) < minDistSq)
                continue;
            if (PSVECSquareMag((f32 *)&dirNorm))
                PSVECNormalize((f32 *)&dirNorm, (f32 *)&dirNorm);
            if (PSVECDotProduct(dir, &dirNorm) > kTargetConeDotMin)
                return cars[i];
        }
    }
    {
        u8 *p = base + POOL_DRONE_BASE;
        count = 0;
        if (!(((PhysicalObject *)p)->flags & THING_FLAG_INACTIVE_MASK)) {
            single[0] = p;
            count = 1;
        }
    }
    RETURN_FIRST_IN_CONE(single)
    {
        void *other[1];
        {
            u8 *p = base + POOL_CREATURE_BASE;
            count = 0;
            if (!(((PhysicalObject *)p)->flags & THING_FLAG_INACTIVE_MASK)) {
                other[0] = p;
                count = 1;
            }
        }
        RETURN_FIRST_IN_CONE(other)
    }
    count = ThingManager_GetActiveDestructibles((u32 *)destructibles);
    RETURN_FIRST_IN_CONE(destructibles)
    /* nothing in the cone: the looker */
    return g_thingManager + POOL_LOOKER_BASE;
}
#pragma pop
s32 Emitter_Invalidate(u32 *self, u32 rangeStart, u32 rangeEnd);
s32 Destructible_Invalidate(u32 *self, u32 rangeStart, u32 rangeEnd);
s32 Item_Invalidate(u32 *item, u32 rangeStart, u32 rangeEnd);
s32 Tracer_Invalidate(u32 *thing, u32 rangeStart, u32 rangeEnd);
s32 Pod_Invalidate(u32 *pod, u32 lo, u32 hi);
s32 Motion_Invalidate(u32 *motion, u32 first, u32 end);
s32 SoundSeq_Invalidate(u32 *seq, u32 rangeStart, u32 rangeEnd);
s32 CarA_Invalidate(void *car, u32 rangeStart, u32 rangeEnd);
s32 Creature_Invalidate(void *creatureArg, u32 lo, u32 hi);
s32 AttachThing_Invalidate(s32 *thing, u32 rangeStart, u32 rangeEnd);
/* Walks every thing pool in the thing manager and invalidates each live thing against the given range, then purges released things. */
/* Releases every live thing of a pool that `inRange` says depends on an id in the range. */
#define INVALIDATE_POOL(pool, inRange)                                                         for (i = 0; i < pool##_COUNT; i++) {                                                           obj = (u8 *)POOL_SLOT(pool, i);                                                            if (!(((PhysicalObject *)obj)->flags & THING_FLAG_FREE) && (s8)inRange((void *)obj, a0, a1)) {             ((void (*)(void *))((PhysicalObject *)obj)->vtable[THING_VT_RELEASE])(obj);            }                                                                                      }
/* A sound sequence's playing sound sources, -1 for none. */
typedef struct SoundSeqThing {
    u8 pad_00[0xD0];
    s32 sources[4]; /* 0xD0 */
} SoundSeqThing;
void ThingManager_Invalidate(u32 a0, u32 a1) {
    u8 *obj;
    u32 i;
    u8 *seq;
    u32 j;

    if (*(u32 *)(g_thingManager + THING_MANAGER_ACTIVE_LIST) != 0) {
        INVALIDATE_POOL(POOL_PROJECTILE, Projectile_Invalidate)
        INVALIDATE_POOL(POOL_EVENT_SEQ, EventSeq_Invalidate)
        INVALIDATE_POOL(POOL_EMITTER, Emitter_Invalidate)
        INVALIDATE_POOL(POOL_DESTRUCTIBLE, Destructible_Invalidate)
        INVALIDATE_POOL(POOL_ITEM, Item_Invalidate)
        INVALIDATE_POOL(POOL_ATTACH, AttachThing_Invalidate)
        INVALIDATE_POOL(POOL_CREATURE, Creature_Invalidate)
        INVALIDATE_POOL(POOL_WILD_CARD_RACK, WildCardRack_Invalidate)
        INVALIDATE_POOL(POOL_CAR, CarA_Invalidate)
        INVALIDATE_POOL(POOL_PHYSICAL_OBJECT, Destructible_Invalidate)
        INVALIDATE_POOL(POOL_TRACER, Tracer_Invalidate)
        INVALIDATE_POOL(POOL_POD, Pod_Invalidate)
        INVALIDATE_POOL(POOL_DRONE, Destructible_Invalidate)
        INVALIDATE_POOL(POOL_MOTION, Motion_Invalidate)
        for (i = 0; i < POOL_SOUND_SEQ_COUNT; i++) {
            seq = (u8 *)POOL_SLOT(POOL_SOUND_SEQ, i);
            if (!(((PhysicalObject *)seq)->flags & THING_FLAG_FREE) && (s8)SoundSeq_Invalidate((void *)seq, a0, a1)) {
                for (j = 0; j < 4; j++) {
                    if (((SoundSeqThing *)seq)->sources[j] >= 0) {
                        SoundSource_Stop(((SoundSeqThing *)seq)->sources[j]);
                    }
                    ((SoundSeqThing *)seq)->sources[j] = -1;
                }
                Thing_Release(seq);
            }
        }
        ThingManagerList_RemoveReleasedThings(g_thingManager + THING_MANAGER_ACTIVE_LIST);
    }
}

/* Trigger condition over a list of vehicle placements. Layout of args: [count, VehiclePlacement*[count], type, amount, lastHealth[count]].
   Type 0x2A: true if a vehicle lost more than `amount` health since the last check (stores current health).
   Type 0x2B: true if a vehicle's health fell below max health / amount. */
s32 TriggerVehicleDamage(u32 *args) {
    u32 count = args[0];
    VehiclePlacement **placements = (VehiclePlacement **)(args + 1);
    s32 *lastHealth = &((s32 *)args)[count + 3];
    u32 type = args[count + 1];
    s32 amount = args[count + 2];
    s8 triggered = 0;
    u32 i;

    for (i = 0; i < count; i++) {
        PlayerCar *car = (PlayerCar *)(*placements)->car;
        if (type == 0x2A) {
            s32 health = car->health;
            if (health < *lastHealth - amount) {
                triggered = 1;
            }
            *lastHealth = health;
        }
        if (type == 0x2B) {
            if (car->health < car->config->stats->maxHealth / amount) {
                triggered = 1;
            }
        }
        placements++;
        lastHealth++;
    }
    return triggered;
}

/* The player the first camera follows (g_cameraManager starts with its cameras). */
#define FIRST_CAMERA_PLAYER (*(Player **)g_cameraManager)

/* Trigger condition: true if the first camera's player's car is in the gear stored in the trigger. */
s32 TriggerPlayerVehicleGear(void *trigger) {
    struct GearTrigger {
        u8 pad_00[4];
        u32 gear;
    } *self = trigger;
    PlayerCar *car;
    Player *player = FIRST_CAMERA_PLAYER;

    car = player->car;
    if (car != 0 && car->gear == self->gear) {
        return 1;
    }
    return 0;
}

typedef struct InAirTrigger {
    u32 unk_0;
    s32 minAirTime;     /* airTime needed to trigger */
    u32 isAirborne;     /* latched state */
} InAirTrigger;

/* Fires when the player's car becomes airborne for at least minAirTime, and again when it lands. */
s32 TriggerPlayerVehicleInAir(InAirTrigger *trigger) {
    Player *player = FIRST_CAMERA_PLAYER;
    PlayerCar *car = player ? player->car : NULL;
    u32 airborne = trigger->isAirborne;

    if (airborne == 0 && car != NULL && car->airTime >= trigger->minAirTime) {
        trigger->isAirborne = 1;
        return 1;
    }
    if (airborne != 0 && car != NULL && car->airTime == 0) {
        trigger->isAirborne = 0;
        return 1;
    }
    return 0;
}
