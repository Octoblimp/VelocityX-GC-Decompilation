/* Item: pick-up items placed on the track. */

#include "common.h"
#include "thing_params.h"
#include "physical_object.h"
#include "item.h"
#include "player.h"

extern s8 VectorHitsTerrain(void *);
extern void AccumulateVector(void *, void *, void *, f32);
s32 Thing_Init();
typedef struct { f32 x, y, z, w; } TSRVec4;
typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
f32 RandomAdd(f32, f32);
extern u8 g_zeroVector[];
void Thing_InitAllSlavesNow();
f32 PSVECDotProduct(void *, void *);
extern u32 g_iDeltaTimeMS;
void Thing_Release();
extern u32 g_pNoRayCollideThing;
extern f32 g_fDeltaTimeSec;
extern u8 g_zeroVector[32];
void Item_Release(void *);
extern void *g_itemVTable[];
void QuaternionToSubMatrix(void *, void *);
void Thing_DrawSharedSlaves(void *, void *);
f32 Gfx_GetMinCameraDistSquared(void *);
extern void GenerateQuaternion(void *, void *, f32);
extern void QuaternionMult(void *, void *, void *);
s32 NavHolder_FindIndexOfNearestNavPoint();
typedef struct ForceFeedbackVec4 {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} ForceFeedbackVec4;
s32 Thing_AddToGrid(void *, void *);
void GenerateQuaternionXYZ(f32 *, f32 *);
f32 GenerateSpinAngleFromQuaternion(f32 *, f32 *, f32 *);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);


/* Initializes a pick-up item thing from its creation params: position, orientation, bounding radius, random spin, slaves, nearest nav point, and adds it to the grid. */
#define ITEM ((ItemThing *)self)
#define PARAMS ((ItemThingParams *)params)
s32 Item_Init(u8 *self, u8 *params) {
    f32 euler[3];
    f32 quat[4] __attribute__((aligned(16)));
    struct WildCardInfo *wildCard;
    f32 spin;

    Thing_Init(self, params);
    ITEM->navPoint = -1;
    ITEM->owner = 0;
    ITEM->gridCell = 2;
    ITEM->radius = PARAMS->def->radius;
    ITEM->pickupRadiusSq = ITEM->radius * ITEM->radius;
    /* byte address: the field form makes the compiler keep &position in a register for the nav lookup */
    *(TSRVec4 *)(self + 0x40) = *(TSRVec4 *)&PARAMS->pos;
    ITEM->position[3] = 1.0f;
    *(TSRVec4 *)ITEM->velocity = *(TSRVec4 *)PARAMS->vel;
    *(TSRVec4 *)ITEM->quaternion = *(TSRVec4 *)PARAMS->rot;
    ITEM->unk_EC = 0;
    QuaternionToSubMatrix(ITEM->quaternion, ITEM->orientation);
    ITEM->drawDistance = PARAMS->drawDistance;
    ITEM->spawnFlag = PARAMS->spawnFlag;
    if (ITEM->drawDistance == 0.0f) {
        ITEM->drawDistance = 5.0e2f;
    }
    ITEM->linkActive = 0;
    ITEM->flags |= 0x1000000;
    ITEM->def = PARAMS->def;
    wildCard = ITEM->def->wildCard;
    if (wildCard != NULL) {
        ITEM->amount = wildCard->type;
    }
    euler[0] = 0.0f;
    spin = RandomAdd(PARAMS->def->spinMin, PARAMS->def->spinMax);
    euler[1] = 0.017453292f * spin;
    euler[2] = 0.0f;
    GenerateQuaternionXYZ(euler, quat);
    GenerateSpinAngleFromQuaternion(quat, ITEM->spinAxis, &ITEM->spinRate);
    ITEM->holdTimer = 1000;
    Thing_InitAllSlavesNow(self, ITEM->def->sharedSlaves, 0xff);
    ITEM->flags |= 8;
    ITEM->navPoint = NavHolder_FindIndexOfNearestNavPoint(ITEM->position, -1);
    Thing_AddToGrid(self, (void *)3);
    return 1;
}
#undef ITEM
#undef PARAMS

/* Releases an item: if it still owns a linked object, detaches it, then releases the base thing. */
void Item_Release(void *thing) {
    ItemThing *item = (ItemThing *)thing;
    if (item->vtable == (void **)g_itemVTable) {
        ItemPlacement *placement = item->placement;
        if (placement != NULL) { if (placement->thing != NULL) {
            item->placement = NULL;
            placement->thing = NULL;
        }
    }
    }
    Thing_Release(thing);
}
/* Pre-move hook for items: nothing to do, always reports success (1). */
s32 Item_PreMove(void) {
    return 1;
}

/* Per-frame update of a pick-up item: gravity and bouncing off terrain/objects
 * until it comes to rest, then counts down its hold and link timers, spins it,
 * and refreshes the hull data of a held item from its holder. */
s8 Item_Move(ItemThing *self) {
    struct { Vec4Words pos; f32 normal[4]; u32 type, col; u32 pad[8]; } hitInfo __attribute__((aligned(16)));
    Vec4Words spinQuat;
    Vec4Words newQuat;
    f32 dt;
    u8 hit;
    PhysicalObject *holderThing;
    void **vt;
    s8 r;

    if (!(self->flags & 8)) {
        hit = 0;
        dt = g_fDeltaTimeSec;
        self->velocity[1] = -130.0f * dt + self->velocity[1];
        r = VectorHitsTerrain(self->position);
        if (r) {
            *(Vec4Words *)self->velocity = *(Vec4Words *)g_zeroVector;
            self->flags |= 1;
            self->flags |= 8;
            return r;
        }
        hitInfo.col = 0;
        hitInfo.type = 0;
        if (self->holder != NULL) {
            g_pNoRayCollideThing = (u32)self->holder->thing;
        }
        if (RayHitsTerrainAndObjects(self->position, self, &dt, &hitInfo)) {
            f32 d;
            f32 push;
            hit = 1;
            d = 2.0f * PSVECDotProduct(self->velocity, hitInfo.normal);
            push = 0.001f;
            self->velocity[0] -= d * hitInfo.normal[0];
            self->velocity[1] -= d * hitInfo.normal[1];
            self->velocity[2] -= d * hitInfo.normal[2];
            self->position[0] += hitInfo.normal[0] * push;
            self->position[1] += hitInfo.normal[1] * push;
            self->position[2] += hitInfo.normal[2] * push;
        }
        g_pNoRayCollideThing = 0;
        if (hit) {
            self->velocity[0] *= 0.5f;
            self->velocity[1] *= 0.5f;
            self->velocity[2] *= 0.5f;
            if (hitInfo.normal[1] > 0.7f) {
                f32 xx = self->velocity[0] * self->velocity[0];
                f32 yy = self->velocity[1] * self->velocity[1];
                f32 zz = self->velocity[2] * self->velocity[2];
                if (zz + (xx + yy) < 1.0f) {
                    self->velocity[2] = 0.0f;
                    self->velocity[1] = 0.0f;
                    self->velocity[0] = 0.0f;
                    self->flags |= 1;
                    self->flags |= 8;
                }
            }
        }
        AccumulateVector(self->velocity, self->position, self->position, dt);
    }
    if (self->holdTimer > 0) {
        self->holdTimer -= (u16)g_iDeltaTimeMS;
        if (self->holdTimer < 0) {
            self->holder = NULL;
        }
    }
    if (self->linkActive != 0) {
        self->linkTimer -= g_iDeltaTimeMS;
        if (self->linkTimer < 0) {
            self->linkActive = 0;
        }
    }
    if (self->spinRate) {
        GenerateQuaternion(self->spinAxis, &spinQuat, 10.0f * (self->spinRate * g_fDeltaTimeSec));
        QuaternionMult(self->quaternion, &spinQuat, &newQuat);
        *(Vec4Words *)self->quaternion = newQuat;
    }
    if (self->def->type == ITEM_TYPE_HELD) {
        if (self->holder != NULL) {
            holderThing = self->holder->thing;
            if (holderThing != NULL) {
                vt = holderThing->vtable;
                self->hullData = ((void *(*)(void *))vt[11])(holderThing);
            }
        }
    }
    return 1;
}

/* Draws an item's shared slaves unless it is beyond its draw distance (0 = unlimited); refreshes its matrix from the quaternion when flagged. */
void Item_Draw(ItemThing *item) {
    f32 unlimited = 0.0f; /* a variable, not a literal: keeps the original register order */
    if (item->drawDistance == unlimited || !(Gfx_GetMinCameraDistSquared(item->position) > item->drawDistance * item->drawDistance)) {
        if (item->flags & 8) {
            QuaternionToSubMatrix(item->quaternion, item->orientation);
        }
        Thing_DrawSharedSlaves(item, item->def->sharedSlaves);
    }
}

/* Returns the item's nearest navigation point. */
s32 Item_GetNearestNavPoint(void *item) {
    return ((ItemThing *)item)->navPoint;
}

/* Returns 1 if the item's definition lies in the address range [rangeStart, rangeEnd) (memory being unloaded), else 0. */
s32 Item_Invalidate(void *item, u32 rangeStart, u32 rangeEnd) {
    u32 val = (u32)((ItemThing *)item)->def;
    if (val >= rangeStart && val < rangeEnd) {
        return 1;
    }
    return 0;
}

/* One slot of the lens flare pool (g_pFlare, 0x40 slots of 0x30 bytes). id is 0 when free. */
typedef struct LensFlareEntry {
    u32 id;
    s32 lensParam;
    u32 unk8;
    u32 unkC;
    ForceFeedbackVec4 pos;
    s8 lensFlags; /* nonzero when the light is visible (last ray test missed) */
    u8 pad[15];
} LensFlareEntry;

/* One sprite layer of a lens flare definition. */
typedef struct LensFlareLayer {
    CoronaColor color;
    f32 size;
    f32 offset; /* position along the line from screen centre through the light */
    u32 texture;
    u8 mode;
} LensFlareLayer;

/* Full-screen overlay tint of a lens flare definition. */
typedef struct LensFlareOverlay {
    CoronaColor color;
    u8 mode;
    u8 pad5[3];
    f32 intensity;
} LensFlareOverlay;

/* Static description of a lens flare type; slots in the pool point at one. */
typedef struct LensFlareDef {
    u32 layerCount;
    LensFlareLayer *layers;
    u8 testOcclusion;
    u8 hasOverlay;
    f32 fadeStart;
    f32 fadeEnd;
    LensFlareOverlay *overlay;
} LensFlareDef;

void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Item method table (Thing vtable layout). */
void *g_itemVTable[18] = {
    Item_Init, Item_Release, Item_PreMove, Item_Move, Item_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Item_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};
