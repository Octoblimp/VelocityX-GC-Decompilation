#include "common.h"
#include "physical_object.h"
#include "creature.h"
#include "player.h"
#include "trigger.h"

#pragma use_lmw_stmw on

typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

typedef struct Struct64 {
    f64 d[8];
} Struct64;
extern Struct64 g_identity;

extern u8 g_creatureVTable[];
extern u8 g_thingManager[];
f64 atan2(f64, f64);
s32 Thing_Init();
void Thing_Release();
s32 Thing_AddToGrid(void *, void *);
void ThingManagerList_Append(void **, void *);
void ThingManagerList_Remove(void *, void *);
void PSVECNormalize(f32 *, f32 *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECSquareMag(f32 *a);
void XformVec(void *, void *, void *);
void SinCosRad(f32 *, f32 *, f32);
void MotionState_Init();
void MotionState_Release(void *);
void MotionState_Draw(void *);
void MotionState_BuildMatricesWorld(void *outMatrices, void *parentMatrix, void *motionState, f32 blend);
extern void Creature_MotionStateInit(void *, s32, s32, s32);
void Trigger_CreatureDroppedOff(u32 targetId, u32 creature);

/* Pods: the carriers that DD Rescue creatures are delivered to. A pod follows its anchor
   on a path motion; when told to drop off, it releases the rescued creatures it carries
   and credits the player. */

/* What a pod is made from (its spawn descriptor's def). */
typedef struct PodDef {
    f32 target[4];              /* 0x00: where released creatures run to (pod space) */
    f32 exit[4];                /* 0x10: where they are released */
    f32 anchor[4];              /* 0x20: where the pod's motion is placed */
    u8 pad30[0xC];
    CreatureMotionDef *motion;  /* 0x3C */
} PodDef;

typedef struct PodSpawn {
    Vec4Words position;         /* 0x00 */
    u8 pad10[0x10];
    PodDef *def;                /* 0x20 */
} PodSpawn;

/* Pod.flags */
#define POD_FLAG_LOOP     0x10      /* the path motion loops ... */
#define POD_FLAG_HOLD     0x20      /* ... unless it is holding (cleared by each drop-off) */
#define POD_FLAG_DROP_OFF 0x100000  /* release the carried creatures this frame */

#define MOTION_FINISHED   2         /* CreatureMotion.playState */

typedef struct Pod {
    f32 velocity[4];            /* 0x000 */
    f32 orientation[3][4];      /* 0x010 */
    f32 position[4];            /* 0x040 */
    f32 quaternion[4];          /* 0x050 */
    u8 pad060[0x14];
    u32 flags;                  /* 0x074: POD_FLAG_* */
    u8 pad078[0x10];
    Creature *creatures;        /* 0x088: the creatures it carries (its slave list) */
    void **vtable;              /* 0x08C */
    u8 pad090[4];
    Player *player;             /* 0x094: who gets the credit */
    u8 pad098[0x18];
    union {
        CreatureMotion motion;  /* 0x0B0: a pod uses the first 0x40 bytes of the motion state */
        struct {
            u8 motionState[0x40];
            f32 exitPos[4];     /* 0x0F0: world space, from PodDef.exit */
            f32 targetPos[4];   /* 0x100: world space, from PodDef.target */
            PodDef *def;        /* 0x110 */
            u32 hiddenParts;    /* 0x114: bit per motion part: draw its CREATURE_PART_ALT form */
            u32 numCreatures;   /* 0x118 */
        };
    };
} Pod;                          /* 0x120 */

/* Delivering a creature: it runs off toward the pod's target, scaled into view. */
#define RELEASE_RUN_SPEED   15.0f
#define RELEASE_JUMP_SPEED  10.0f

/* Initializes a Pod thing from its spawn descriptor: copies the position vector, binds its model data and resets its motion state. */
s32 Pod_Init(Pod *self, PodSpawn *desc) {
    CreatureMotion *motionState;

    Thing_Init(self, 0);
    motionState = &self->motion;
    self->def = desc->def;
    self->hiddenParts = 0;
    self->numCreatures = 0;
    *(Vec4Words *)self->position = desc->position;
    self->motion.def = self->def->motion;
    self->motion.blend = 0.0f;
    MotionState_Init(motionState, 0);
    MotionState_BuildMatricesWorld(self->quaternion, self->position, motionState, 1.0f);
    return 1;
}

#pragma push
/* Releases a pod: first its embedded motion state, then the base Thing. */
void Pod_Release(Pod *pod) {
    MotionState_Release(&pod->motion);
    Thing_Release(pod);
}

#pragma push
#pragma optimization_level 2
/* Per-frame update of a pod: follows its anchor and loops its path motion. On a drop-off,
   each carried creature that was rescued (spawned in a volume) is released to the world at
   the pod's exit, sent running toward its target, and credited to the pod's player. */
s32 Pod_Move(Pod *self) {
    u8 *creatureVTable;
    u8 *activeList;
    Creature *creature;
    Creature *nextCreature;
    u32 flags;
    Vec4Words anchorXf __attribute__((aligned(16)));
    Vec4Words dir __attribute__((aligned(16)));
    XformVec(self->orientation, self->def->exit, self->exitPos);
    XformVec(self->orientation, self->def->target, self->targetPos);
    XformVec(self->orientation, self->def->anchor, &anchorXf);
    MotionState_BuildMatricesWorld(self->quaternion, &anchorXf, &self->motion, 1.0f);
    MotionState_Heartbeat(&self->motion, &g_identity, self);
    flags = self->flags;
    if ((flags & POD_FLAG_LOOP) && !(flags & POD_FLAG_HOLD) && self->motion.playState == MOTION_FINISHED) {
        CreatureMoveDef *path = self->motion.moveDef;
        if (self->motion.time == path->landing->landingTime) {
            self->motion.playState = 0;
            self->motion.time = *self->motion.moveDef->startTime;
        } else {
            self->motion.time = path->hold->landingTime;
        }
    }
    if (self->flags & POD_FLAG_DROP_OFF) {
        activeList = g_thingManager + THING_MANAGER_ACTIVE_LIST;
        creatureVTable = g_creatureVTable;
        for (creature = self->creatures; creature != NULL; creature = nextCreature) {
            nextCreature = creature->nextSlave;
            if (creature->vtable == (void *)creatureVTable && creature->controls->spawnVolume != 0) {
                creature->scale = 1.0f;
                ThingManagerList_Remove(&self->creatures, creature);
                *(Vec4Words *)creature->position = *(Vec4Words *)self->exitPos;
                ThingManagerList_Append((void **)activeList, creature);
                Thing_AddToGrid(creature, (void *)THING_KIND_DEBRIS);
                creature->stepTimeLeft = -1;
                *(Vec4Words *)creature->stepTarget = *(Vec4Words *)creature->position;
                creature->stepTarget[1] = creature->stepTarget[1] - 1.0f;
                /* face the target: heading from the flattened direction */
                PSVECSubtract((s32)self->targetPos, (s32)self->position, creature);
                creature->velocity[1] = 0.0f;
                { f32 mag = PSVECSquareMag(creature->velocity); if (mag) PSVECNormalize(creature->velocity, creature->velocity); }
                dir = *(Vec4Words *)creature->velocity;
                creature->heading = (f32)atan2(((f32 *)&dir)[0], ((f32 *)&dir)[2]);
                SinCosRad(&creature->quaternion[1], &creature->quaternion[3], 0.5f * creature->heading);
                { f32 zero, one; zero = 0.0f; one = 1.0f;
                creature->quaternion[0] = zero;
                creature->quaternion[2] = zero;
                {
                    /* the rotation matrix of the yaw-only quaternion */
                    f32 c = creature->quaternion[3];
                    f32 s = creature->quaternion[1];
                    f32 c2 = c * c;
                    f32 s2 = s * s;
                    f32 k = one / (s2 + c2);
                    f32 b = k, a = k * (c2 - s2);
                    b *= 2.0f;
                    creature->orientation[0][0] = a;
                    creature->orientation[1][1] = one;
                    creature->orientation[2][2] = a;
                    creature->orientation[0][1] = zero;
                    creature->orientation[0][2] = b * (creature->quaternion[3] * creature->quaternion[1]);
                    creature->orientation[1][0] = zero;
                    creature->orientation[1][2] = zero;
                    creature->orientation[2][0] = b * (creature->quaternion[3] * creature->quaternion[1]);
                }
                creature->orientation[2][1] = zero;
                creature->orientation[2][3] = zero;
                creature->orientation[1][3] = zero;
                creature->orientation[0][3] = zero;
                creature->position[3] = one;
                MotionState_BuildMatricesWorld(creature->quaternion, creature->position, &creature->motion, one); }
                creature->turnSpeed = 0.0f;
                { f32 scale = RELEASE_RUN_SPEED;
                creature->velocity[0] = creature->velocity[0] * scale;
                creature->velocity[1] = RELEASE_JUMP_SPEED;
                creature->velocity[2] = creature->velocity[2] * scale; }
                creature->flags &= ~CREATURE_FLAG_MOTION_LOCKED;
                Creature_MotionStateInit(creature, CREATURE_MOTION_ACTION2, 0, 0);
                creature->flags = (creature->flags & 0xFFFFFFFF) | THING_FLAG_NO_THING_COLLIDE;
                self->player->primaryScore += creature->type->value->score;
                self->player->interfaceDirty = 1;
                {
                    /* kinds below CREATURE_KIND_COUNTED count down what is left to rescue
                       (Player.creatureCounts[type] by byte offset: indexing it changes the code) */
                    u32 type = creature->type->kind;
                    if (type < CREATURE_KIND_COUNTED) {
                        u32 cnt;
                        Player *pl;
                        u32 off;
                        off = (u8)type * 2 + PLAYER_CREATURE_COUNTS;
                        pl = self->player;
                        cnt = *(u16 *)((u8 *)pl + off);
                        if (cnt != 0) *(u16 *)((u8 *)pl + off) = cnt - 1;
                    } else {
                        u32 off = (u8)type * 2 + PLAYER_CREATURE_COUNTS;
                        Player *pl = self->player;
                        *(u16 *)((u8 *)pl + off) = *(u16 *)((u8 *)pl + off) + 1;
                    }
                }
                self->player->creaturesChanged = 1;
                {
                    PlayerCar *car = self->player->car;
                    car->health += creature->type->value->carHealth;
                }
                Trigger_CreatureDroppedOff((u32)self->player->car, (u32)creature);
                { CreatureTile *tile = creature->tile; if (tile != NULL) tile->available = 0; }
                { u32 count = self->numCreatures; if (count != 0) self->numCreatures = count - 1; }
                self->flags &= ~POD_FLAG_HOLD;
            }
        }
        self->flags &= ~POD_FLAG_DROP_OFF;
    }
    return 1;
}
#pragma pop
/* Draws a pod: updates its motion state, then draws each part of its motion at its
   skeleton node (the alternative form of a part whose hiddenParts bit is set). */
void Pod_Draw(Pod *pod) {
    extern void MotionState_Draw2(void *, void *, void *);
    extern void Gfx_DrawGeometry();
    Struct64 matrix __attribute__((aligned(16)));
    u32 offset;
    void *translation;
    CreatureMotionParts *partList;
    u32 index;
    u32 maskBit;
    CreatureMotionPart *part;
    CreatureMotionPart *part2;
    void *matrices = pod->motion.nodeMatrices;
    void *geometry;

    if (matrices != NULL) {
        MotionState_Draw(&pod->motion);
    } else {
        MotionState_Draw2(&pod->motion, pod->orientation, matrices);
    }
    partList = pod->motion.def->parts;
    if (partList != NULL) {
        translation = &matrix.d[6];
        index = 0;
        offset = 0;
        for (; index < partList->count; index++) {
            part = (CreatureMotionPart *)((u8 *)partList->parts + offset);
            geometry = part->geometry;
            maskBit = pod->hiddenParts & (1 << index);
            if ((maskBit == 0 || (part->flags & CREATURE_PART_ALT)) && (maskBit != 0 || !(part->flags & CREATURE_PART_ALT))) {
                matrix = *(Struct64 *)pod->motion.nodeMatrices[part->node];
                part2 = (CreatureMotionPart *)((u8 *)partList->parts + offset);
                if (part2->hasOffset != 0) {
                    XformVec(&matrix, part2->offset, translation);
                }
                Gfx_DrawGeometry(geometry, &matrix);
            }
            offset += sizeof(CreatureMotionPart);
        }
    }
}

#pragma pop
/* Returns 1 if the pod's def lies in [lo, hi) (memory being released). */
s32 Pod_Invalidate(Pod *pod, u32 lo, u32 hi) {
    u32 value;

    value = (u32)pod->def;
    if ((value >= lo) && (value < hi)) {
        return 1;
    }
    return 0;
}

void Thing_PreMove();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Pod method table (Thing vtable layout). */
void *g_podVTable[17] = {
    Pod_Init, Pod_Release, Thing_PreMove, Pod_Move, Pod_Draw, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision
};
