#include "common.h"
#include "TimeHandler.h"
#include "math3d.h"
#include "RandomNumberGenerator.h"

/* Creatures: the small animals that wander the tracks. They pick a motion from their (AI)
   controls, step their physics at a rate that drops with camera distance, and can be blown
   apart into gibs. */

/* This file was built with register save/restore done by lmw/stmw, with no inlining
   (except where turned back on below). */
#pragma use_lmw_stmw on
#pragma dont_inline on
#pragma inline_depth(1)

#define DEG_TO_RAD 0.017453292f


/* CreatureControls.queuedAction */
#define CREATURE_ACTION_GIBB    3
#define CREATURE_ACTION_ACTION1 17
#define CREATURE_ACTION_ACTION2 18

#define CREATURE_STICK_DEADZONE 32
#define CREATURE_NO_MOTION      0xFFFF
#define CREATURE_DEAD_TIME_MS   20000   /* a dead creature is removed after this long */
#define CREATURE_FAR_DIST       900.0f  /* beyond this the physics steps at its slowest */

/* A word-wise copy of a 4-float vector (moved with lwz/stw, not lfs/stfs). */
typedef struct Vec4Words {
    u32 x, y, z, w;
} Vec4Words;
#define VEC4_F(v) ((f32 *)&(v))

#include "creature.h"


/* Where a creature is spawned. */
typedef struct CreatureSpawnInfo {
    Vec4Words position;         /* 0x00 */
    f32 heading;                /* 0x10 */
    CreatureType *type;         /* 0x14 */
} CreatureSpawnInfo;

/* What ThingManager_DARYL_CreateThing(6, ...) makes a gib from. */
typedef struct GibParams {
    u32 position[4];            /* 0x00 */
    u32 quaternion[4];          /* 0x10 */
    u32 spin[4];                /* 0x20: axis, and the speed in radians in w */
    u32 velocity[4];            /* 0x30 */
    f32 gravity;                /* 0x40 */
    u32 id;                     /* 0x44 */
    u32 lifetime;               /* 0x48: ms */
    u32 pad4C;
    u32 flags;                  /* 0x50 */
    u32 pad54[3];
} GibParams;

/* What ThingManager_DARYL_CreateThing(1, ...) makes an effect from. */
typedef struct EffectParams {
    u32 position[4];            /* 0x00 */
    u32 quaternion[4];          /* 0x10 */
    u32 velocity[4];            /* 0x20 */
    u32 angularVelocity[4];     /* 0x30 */
    u32 id;                     /* 0x40 */
    s32 owner;                  /* 0x44: EventSeqParams layout */
    f32 timeScale;              /* 0x48 */
    f32 unk4C;
} EffectParams;

/* What ThingManager_DARYL_CreateSlave makes a slave from. */
typedef struct GibSlaveParams {
    Vec4Words position;         /* 0x00 */
    f32 quaternion[4];          /* 0x10 */
    u32 velocity[4];            /* 0x20 */
    u32 id;                     /* 0x30 */
    u32 flags;                  /* 0x34 */
    f32 range;                  /* 0x38: EmitterParams layout */
    u32 pad3C;
} GibSlaveParams;

extern u8 g_zeroVector[];

void *memcpy(void *dst, const void *src, u32 size);
s32 Thing_Init(void *thing, s32 params);
void Thing_Release(void *thing);
s32 Thing_AddToGrid(void *thing, s32 grid);
void *ThingManager_DARYL_CreateThing(s32 kind, void *params);
void *ThingManager_DARYL_CreateSlave(s32 type, void *initData, s32 slaveFlag);
void ThingManagerList_Append(void **list, void *thing);
/* (state, blend, def): the def argument is only passed by Creature_MotionStateInitDeath. */
void MotionState_Init();
void MotionState_Release(void *state);
void MotionState_BuildMatricesWorld(void *quat, void *pos, void *state, f32 scale);
s32 AnimNodes_BlowBranch(AnimNode *node);
void SubMatrixToQuaternion(void *matrix, void *quat);
f32 Gfx_GetMinCameraDistSquared(void *pos);

void Creature_MicroStep(void *creature, f32 dt);
void Creature_MacroStep(u8 *creature, f32 dt);
void Creature_Draw(void *creature);
s32 Thing_PreMove(void);
void Thing_DynamicCollideImpact(void);
void Thing_DynamicRotation(void);
void Thing_GetCameraOrientationInfo(u8 *thing, u32 index, u8 *info);
void Thing_GetInterfaceInfo(u8 *thing, u8 *info);
void Thing_SlaveTransform(void *thing, void *parentMatrix);
void *Thing_GetSurfaceScript(void);
void Thing_GetInverseLocalInertiaTensor(void *thing, f32 *outTensor);
s32 Thing_GetNearestNavPoint(void);
void Thing_CollideWithRay(void);
s32 Thing_GetOrientedCollision(void);

/* Where other things aim at a creature: 4 units above its feet. */
void Creature_GetTargetPos(Creature *creature, f32 *outPos) {
    outPos[0] = creature->position[0];
    outPos[1] = 4.0f + creature->position[1];
    outPos[2] = creature->position[2];
    outPos[3] = 1.0f;
}

f32 Creature_GetMass(Creature *creature) {
    return creature->mass;
}

/* Starts the death motion chosen in deathMotion (the default motion if it is missing), once. */
void Creature_MotionStateInitDeath(Creature *creature) {
    CreatureMotion *motion = &creature->motion;
    s32 state = CREATURE_NO_MOTION;
    u32 index = creature->deathMotion;
    CreatureMotionEntry *entry;
    CreatureType *type;
    CreatureMotionEntry *table;

    if (creature->deadTime == 0) {
        type = creature->type;
        table = type->deathMotions;
        if (table != NULL) {
            entry = &table[index];
            if (index >= type->deathMotionCount || entry->def == NULL) {
                entry = type->motions;
                state = CREATURE_MOTION_IDLE;
                index = 0;
            }
            creature->motion.def = entry->def;
            MotionState_Init(motion, 0, table);
            creature->motionState = state;
            creature->motion.index = index;
            creature->motion.entry = entry;
            creature->flags |= CREATURE_FLAG_DEATH_MOTION;
            if (creature->tile != NULL) creature->tile->creature = NULL;
            creature->deathMotion = 0;
        }
    }
}

s32 Creature_Init(Creature *creature, CreatureSpawnInfo *info);
void Creature_Release(Creature *creature);
s32 Creature_Move(Creature *creature);

void *g_creatureVTable[17] = {
    Creature_Init,
    Creature_Release,
    Thing_PreMove,
    Creature_Move,
    Creature_Draw,
    Creature_GetMass,
    Thing_DynamicCollideImpact,
    Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo,
    Thing_SlaveTransform,
    Thing_GetSurfaceScript,
    Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor,
    Thing_DynamicRotation,
    Thing_CollideWithRay,
    Creature_GetTargetPos,
    Thing_GetOrientedCollision,
};

/* Switches a creature to motion `state`: looks up its motion, locks the one-shot ones and
   restarts the motion. With keepIfSame, a state that is already playing goes on; keepTime
   keeps the motion time of the previous state. Nothing changes while a locked motion plays. */
void Creature_MotionStateInit(Creature *creature, s32 state, u8 keepIfSame, u8 keepTime) {
    f32 time = creature->motion.time;
    CreatureMotion *motion = &creature->motion;
    u32 index = 0;
    CreatureMotionEntry *entry;
    CreatureType *type;
    CreatureMotionEntry *table;

    if (keepIfSame != 0 && state == creature->motionState && creature->motion.playState != 2) {
        creature->motion.restart = 0;
        return;
    }
    if (creature->flags & CREATURE_FLAG_MOTION_LOCKED) {
        return;
    }
    creature->flags &= ~CREATURE_FLAG_DEATH_MOTION;
    switch (state) {
    case CREATURE_MOTION_IDLE:
        index = 0;
        break;
    case CREATURE_MOTION_WALK:
        index = 1;
        break;
    case CREATURE_MOTION_RUN:
        index = 2;
        break;
    case CREATURE_MOTION_FALL:
        index = 5;
        break;
    case CREATURE_MOTION_BACK:
        index = 6;
        break;
    case CREATURE_MOTION_SIDE:
        index = 7;
        break;
    case CREATURE_MOTION_JUMP:
        index = 8;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    case CREATURE_MOTION_8:
        index = 9;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    case CREATURE_MOTION_ATTACK:
        index = 10;
        break;
    case CREATURE_MOTION_10:
        index = 16;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    case CREATURE_MOTION_11:
        index = 22;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    case CREATURE_MOTION_ACTION1:
        index = 14;
        creature->turnSpeed = 0.0f;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    case CREATURE_MOTION_ACTION2:
        index = 15;
        creature->flags |= CREATURE_FLAG_MOTION_LOCKED;
        break;
    }
    type = creature->type;
    table = type->motions;
    entry = &table[index];
    if (index >= type->motionCount || entry->def == NULL) {
        entry = table;
        state = CREATURE_MOTION_IDLE;
        index = 0;
    }
    creature->motion.def = entry->def;
    if (keepIfSame == 0) {
        motion->blend = 0.0f;
        creature->motion.index = CREATURE_NO_MOTION;
    }
    MotionState_Init(motion, (s8)keepIfSame);
    creature->motionState = state;
    creature->motion.index = index;
    creature->motion.entry = entry;
    if (keepTime != 0) {
        creature->motion.time = time;
    }
}

#pragma push
#pragma opt_propagation off
s32 Creature_Init(Creature *self, CreatureSpawnInfo *info) {
    Creature *creature = self; /* the copy decides the register order */

    Thing_Init(creature, 0);
    creature->type = info->type;
    *(Vec4Words *)creature->position = info->position;
    *(Vec4Words *)creature->stepTarget = *(Vec4Words *)creature->position;
    creature->mass = RandomAdd(0.002f, 0.001f);
    creature->aiState = 0;
    creature->gibbedNodes = 0;
    QuaternionToSubMatrix(creature->quaternion, creature->orientation);
    creature->shapeType = 0;
    creature->radius = 11.0f;
    creature->heading = info->heading;
    creature->turnSpeed = 0.0f;
    creature->speed = 0.0f;
    creature->deadTime = 0;
    creature->hitPoints = creature->type->hitPoints;
    Creature_MotionStateInit(creature, CREATURE_MOTION_IDLE, 0, 0);
    creature->onGround = 0;
    creature->groundOffset = 0.03f;
    creature->stepTimeLeft = -1;
    creature->scale = 1.0f;
    Thing_AddToGrid(creature, 6);
    MotionState_BuildMatricesWorld(creature->quaternion, creature->position, &creature->motion, 1.0f);
    return 1;
}
#pragma pop

/* Used by Creature_MacroStep (it lives in this unit's .sdata2). */
const f32 lbl_803C7ED4 = 10.0f;

void Creature_Release(Creature *creature) {
    MotionState_Release(&creature->motion);
    Thing_Release(creature);
}

#pragma push
#pragma dont_inline off

static inline u32 GibTable_FindEntry(GibTable *table, u32 node) {
    u32 j;
    for (j = 0; j < table->count; j++) {
        if (table->entries[j].node == node) return j;
    }
    return -1;
}

static inline Vec4Words GibEntry_GetSlavePosition(GibEntry *entry) {
    if (entry->slavePosition) return *entry->slavePosition;
    return *(Vec4Words *)g_zeroVector;
}

/* Blows random branches off the skeleton until at least minNodes nodes are counted (the
   nodes gibbed before count too), then turns every blown-off node into a flying gib, with
   its effect and slave if its gib entry has them. */
void Creature_PartialGibb(Creature *self, s32 minNodes, s32 unused) {
    Vec4Words position;
    Vec4Words velocity;
    Vec4Words random;
    Vec4Words quat;
    GibParams gib;
    EffectParams effect;
    GibSlaveParams slave;
    AnimNode nodes[64] __attribute__((aligned(16)));
    CreatureSkeleton *skeleton;
    GibTable *table;
    u32 total;
    u32 i;
    u32 index;
    u32 effectId;
    u8 *thing;
    u8 *child;
    f32 speed;
    AnimNode *node;

    total = 0;
    skeleton = self->motion.def->skeleton;
    table = self->type->gibTable;
    if (table == 0) return;
    memcpy(nodes, skeleton->nodes, skeleton->nodeCount << 5);
    for (i = 0; i < skeleton->nodeCount; i++) {
        nodes[i].gibFlags = 0;
        if (self->gibbedNodes & (1 << i)) {
            nodes[i].gibFlags |= 1;
        }
        total++;
    }
    do {
        node = nodes + RandomAdd_s32(2, skeleton->nodeCount - 2);
        total += AnimNodes_BlowBranch(node);
    } while (total < (u32)minNodes);
    for (i = 0; i < skeleton->nodeCount; i++) {
        if (!(nodes[i].gibFlags & 2)) continue;
        index = GibTable_FindEntry(table, i);
        if (index == -1) continue;
        if (table->entries[index].hasOffset) {
            XformVec(self->motion.nodeMatrices[i], table->entries[index].offset, VEC4_F(position));
        } else {
            position = *(Vec4Words *)&self->motion.nodeMatrices[i][12];
        }
        if (table->entries[index].noGib) continue;

        /* fly off in a random direction, on top of the creature's own velocity */
        speed = RandomNumberGenerator_GetRandomFloat(3.0f, 20.0f);
        RandomNumberGenerator_GetRandomVector(VEC4_F(random));
        velocity = *(Vec4Words *)self->velocity;
        VEC4_F(velocity)[0] += VEC4_F(random)[0] * speed;
        VEC4_F(velocity)[1] += VEC4_F(random)[1] * speed;
        VEC4_F(velocity)[2] += VEC4_F(random)[2] * speed;
        SubMatrixToQuaternion(self->motion.nodeMatrices[i], &quat);
        self->gibbedNodes |= 1 << i;
        effectId = table->entries[index].effectId;
        gib.lifetime = 3000;
        gib.gravity = -50.0f;
        *(Vec4Words *)gib.velocity = velocity;
        *(Vec4Words *)gib.position = position;
        gib.id = table->entries[index].gibId;
        *(Vec4Words *)gib.quaternion = quat;
        gib.flags = 1;
        if (effectId) {
            effect.id = effectId;
            *(Vec4Words *)effect.position = position;
            *(Vec4Words *)effect.quaternion = quat;
            *(Vec4Words *)effect.velocity = velocity;
            effect.owner = 0;
            effect.timeScale = 0.0f;
            effect.unk4C = 0.0f;
            *(Vec4Words *)effect.angularVelocity = *(Vec4Words *)g_zeroVector;
            ThingManager_DARYL_CreateThing(1, &effect);
        }
        RandomNumberGenerator_GetRandomVector((f32 *)gib.spin);
        *(f32 *)&gib.spin[3] = DEG_TO_RAD * RandomAdd(100.0f, 1260.0f);
        thing = ThingManager_DARYL_CreateThing(6, &gib);
        if (!thing || !table->entries[index].slaveId) continue;

        slave.range = 0.0f;
        slave.quaternion[3] = 1.0f;
        slave.quaternion[0] = 0.0f;
        slave.quaternion[1] = 0.0f;
        slave.quaternion[2] = 0.0f;
        slave.position = GibEntry_GetSlavePosition(&table->entries[index]);
        slave.id = table->entries[index].slaveId;
        slave.flags = 0;
        *(Vec4Words *)slave.velocity = *(Vec4Words *)g_zeroVector;
        child = ThingManager_DARYL_CreateSlave(2, &slave, 255);
        if (child) {
            child[0x83] = 255;
            ThingManagerList_Append((void **)(thing + 0x88), child);
        }
    }
}
#pragma pop

/* Picks the creature's motion from its controls: on the ground, jump or attack, else move
   by the stick (unless it is still landing), then runs any queued action; in the air, falls. */
void Creature_InterpretControls(Creature *creature) {
    s32 state;
    CreatureControls *controls;

    state = creature->motionState;
    if (creature->hitPoints >= 0) {
        if (creature->onGround != 0) {
            if ((state != CREATURE_MOTION_FALL && state != CREATURE_MOTION_10) ||
                !(creature->motion.time < creature->motion.moveDef->landing->landingTime)) {
                controls = creature->controls;
                if (controls->buttonA) {
                    Creature_MotionStateInit(creature, CREATURE_MOTION_JUMP, 1, 0);
                } else if (controls->buttonB) {
                    Creature_MotionStateInit(creature, CREATURE_MOTION_ATTACK, 1, 0);
                } else if (controls->stickY > CREATURE_STICK_DEADZONE) {
                    if (controls->sprint) {
                        Creature_MotionStateInit(creature, CREATURE_MOTION_RUN, 1, 1);
                    } else {
                        Creature_MotionStateInit(creature, CREATURE_MOTION_WALK, 1, 1);
                    }
                } else if (controls->stickY < -CREATURE_STICK_DEADZONE) {
                    Creature_MotionStateInit(creature, CREATURE_MOTION_BACK, 1, 1);
                } else if (controls->stickX > CREATURE_STICK_DEADZONE) {
                    Creature_MotionStateInit(creature, CREATURE_MOTION_SIDE, 1, 1);
                } else {
                    Creature_MotionStateInit(creature, CREATURE_MOTION_IDLE, 1, 1);
                }
            }
            switch (creature->controls->queuedAction) {
            case CREATURE_ACTION_ACTION1:
                Creature_MotionStateInit(creature, CREATURE_MOTION_ACTION1, 0, 0);
                break;
            case CREATURE_ACTION_ACTION2:
                Creature_MotionStateInit(creature, CREATURE_MOTION_ACTION2, 0, 0);
                break;
            case CREATURE_ACTION_GIBB:
                Creature_PartialGibb(creature, 2, 0);
                break;
            }
            creature->controls->queuedAction = 0;
            creature->blendSpeed = 2.0f;
            return;
        }
        /* a jump goes on in the air */
        if (state != CREATURE_MOTION_JUMP && (state >= CREATURE_MOTION_JUMP || state != CREATURE_MOTION_FALL)) {
            Creature_MotionStateInit(creature, CREATURE_MOTION_FALL, 1, 0);
        }
        creature->blendSpeed = 5.0f;
    }
}

/* Per-frame update. The physics (macro step) runs every 500 ms or so for a creature far from
   every camera, and down to every frame close up; between steps a micro step moves it towards
   where the step ends. A dead creature is released after CREATURE_DEAD_TIME_MS.
   Returns 0 if the creature was released. */
s32 Creature_Move(Creature *creature) {
    f32 stepTime;
    f32 dist;
    f32 microTime;
    s32 timeLeft;

    if (creature->scale < 1.0f) return 1;
    if (creature->stepTimeLeft <= 0) {
        *(Vec4Words *)creature->position = *(Vec4Words *)creature->stepTarget;
        stepTime = 500.0f;
        dist = Sqrt(Gfx_GetMinCameraDistSquared(creature->position));
        if (dist > CREATURE_FAR_DIST) {
            creature->stepTimeLeft = RandomAdd_s32(500, 50);
        } else {
            stepTime = RandomAdd(0.0f, 50.0f) + (dist - 60.0f) / 840.0f * stepTime;
            creature->stepTimeLeft = (s32)stepTime;
        }
        if (creature->stepTimeLeft < g_iDeltaTimeMS[0]) {
            creature->stepTimeLeft = g_iDeltaTimeMS[0];
            stepTime = g_fDeltaTimeMS;
        }
        Creature_MacroStep((u8 *)creature, 0.001f * stepTime);
    }
    timeLeft = creature->stepTimeLeft;
    microTime = g_fDeltaTimeMS;
    if (timeLeft < g_iDeltaTimeMS[0]) microTime = (f32)timeLeft;
    Creature_MicroStep(creature, 0.001f * microTime);
    creature->stepTimeLeft -= g_iDeltaTimeMS[0];
    if (creature->hitPoints < 0) {
        creature->deadTime += g_iDeltaTimeMS[0];
        if (creature->motion.playState == 2) creature->flags &= ~CREATURE_FLAG_DEATH_MOTION;
        if (creature->deadTime > CREATURE_DEAD_TIME_MS) {
            MotionState_Release(&creature->motion);
            Thing_Release(creature);
            return 0;
        }
    }
    return 1;
}

u8 FloatsEqual(f32, f32, f32);
void Motion_HeartbeatB2();
void Thing_PassiveTargeting();
extern u8 lbl_800CC850[]; /* {0, -10.5, 0, 0} probe-direction initialiser image */
/* Creature_MacroStep keeps its creature as a byte pointer (as passed to the collision code). */
#define CR ((Creature *)self)
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
void SinCosRad(f32 *, f32 *, f32);
f32 PSVECDotProduct(void *, void *);
void Motion_BlendHeartbeat_FPS(void *p, f32 speed, u8 arg, f32 unused);
void *memset(void *, int, u32);
f32 GetDampFactor(u8 rate, u32 elapsed);

void Creature_MicroStep(void *creatureArg, f32 dt) {
    typedef struct { u32 a, b, c, d; } Vec4;
    typedef struct { u32 a, b, c, d; } __attribute__((aligned(16))) Vec4A;
    Creature *creature = creatureArg;
    Vec4A integratedPosition;
    u32 node;
    u32 *nodeCount;

    /* Integrate the creature position and move its skeleton's node matrices along. */
    AccumulateVector(creature->stepVelocity, creature->position, (f32 *)&integratedPosition, dt);
    *(Vec4 *)creature->position = *(Vec4 *)&integratedPosition;
    nodeCount = &creature->motion.def->skeleton->nodeCount;
    for (node = 0; node < *nodeCount; node++) {
        creature->motion.nodeMatrices[node][12] += creature->stepVelocity[0] * dt;
        creature->motion.nodeMatrices[node][13] += creature->stepVelocity[1] * dt;
        creature->motion.nodeMatrices[node][14] += creature->stepVelocity[2] * dt;
    }
    creature->flags &= ~CREATURE_FLAG_DRAWN;
}

void Creature_MacroStep(u8 *self, f32 stepDt)
{
    typedef struct { u32 a, b, c, d; } V4;
    typedef struct { f32 v[4]; } __attribute__((aligned(16))) VA;
    typedef struct { VA pos; VA normal; u8 rest[0x30]; } __attribute__((aligned(16))) HitInfo;
    HitInfo info;
    VA stepPos;
    VA probeStart;
    VA probeDir;
    f32 rayTime;
    f32 probeLen;
    f32 dt = g_fDeltaTimeSec;
    f32 elapsed;
    f32 step;
    f32 a;
    f32 d;
    f32 t;
    s32 hit;
    u32 i;

    if (CR->scale < 1.0f) {
        return;
    }
    TimeHandler_SetTimeElapsedSec_f32(stepDt);
    Creature_InterpretControls((Creature *)self);
    if (CR->motion.moveDef != NULL && CR->motion.entry->pushImpulse == 0 && CR->motion.time >= CR->motion.entry->pushStart && CR->motion.time < CR->motion.entry->pushEnd) {
        a = CR->motion.moveDef->speed;
        d = CR->motion.entry->pushSide;
        t = CR->motion.entry->pushForward;
        if (CR->controls != NULL && (CR->controls->flags & CREATURE_CONTROL_STEER)) {
            a *= CR->controls->speedScale;
        }
        CR->velocity[0] = a * (d * CR->orientation[0][0] + t * CR->orientation[2][0]);
        CR->velocity[2] = a * (d * CR->orientation[0][2] + t * CR->orientation[2][2]);
    }
    CR->velocity[1] += -6.0e1f * g_fDeltaTimeSec;
    if (!(CR->flags & CREATURE_FLAG_NO_PHYSICS)) {
        elapsed = 0.0f;
        i = 0;
        *(V4 *)&stepPos = *(V4 *)CR->position;
        CR->onGround = 0;
        do {
            rayTime = g_fDeltaTimeSec - elapsed;
            hit = RayHitsTerrainAndObjects(&stepPos, self, &rayTime, &info);
            stepPos.v[0] = CR->velocity[0] * rayTime + stepPos.v[0];
            stepPos.v[1] = CR->velocity[1] * rayTime + stepPos.v[1];
            stepPos.v[2] = CR->velocity[2] * rayTime + stepPos.v[2];
            if (hit) {
                d = PSVECDotProduct(&info.normal, self);
                CR->velocity[0] = -d * info.normal.v[0] + CR->velocity[0];
                CR->velocity[1] = -d * info.normal.v[1] + CR->velocity[1];
                CR->velocity[2] = -d * info.normal.v[2] + CR->velocity[2];
                stepPos.v[0] = info.normal.v[0] * CR->groundOffset + stepPos.v[0];
                stepPos.v[1] = info.normal.v[1] * CR->groundOffset + stepPos.v[1];
                stepPos.v[2] = info.normal.v[2] * CR->groundOffset + stepPos.v[2];
                if (info.normal.v[1] > 0.3f) {
                    CR->onGround = 1;
                    *(V4 *)CR->motion.groundNormal = *(V4 *)&info.normal;
                }
            }
            elapsed += rayTime;
            if (i++ > 6) {
                elapsed = g_fDeltaTimeSec;
            }
        } while (elapsed < g_fDeltaTimeSec);
        CR->stepVelocity[0] = 1000.0f * (stepPos.v[0] - CR->position[0]) / (f32)CR->stepTimeLeft;
        CR->stepVelocity[1] = 1000.0f * (stepPos.v[1] - CR->position[1]) / (f32)CR->stepTimeLeft;
        CR->stepVelocity[2] = 1000.0f * (stepPos.v[2] - CR->position[2]) / (f32)CR->stepTimeLeft;
        *(V4 *)CR->stepTarget = *(V4 *)&stepPos;
        if (CR->onGround == 0) {
            *(V4 *)&probeStart = *(V4 *)CR->position;
            probeLen = 1.0f;
            *(V4 *)&probeDir = *(V4 *)lbl_800CC850;
            probeStart.v[1] += lbl_803C7ED4;
            CR->onGround = RayHitsTerrainAndObjects(&probeStart, &probeDir, &probeLen, &info);
            if (CR->onGround) {
                *(V4 *)CR->motion.groundNormal = *(V4 *)&info.normal;
            }
        }
    }
    if (!(CR->controls->flags & CREATURE_CONTROL_STEER)) {
        if (!(CR->flags & CREATURE_FLAG_MOTION_LOCKED) && CR->hitPoints > 0) {
            s32 c = (s8)(u8)CR->controls->stickX;
            if (c > CREATURE_STICK_DEADZONE) {
                CR->turnSpeed -= 0.3f * g_fDeltaTimeSec * (f32)(c - CREATURE_STICK_DEADZONE);
            } else if (c < -CREATURE_STICK_DEADZONE) {
                CR->turnSpeed -= 0.3f * g_fDeltaTimeSec * (f32)(c + CREATURE_STICK_DEADZONE);
            }
        }
        if (CR->turnSpeed > 5.0f) {
            CR->turnSpeed = 5.0f;
        } else if (CR->turnSpeed < -5.0f) {
            CR->turnSpeed = -5.0f;
        }
        if (CR->onGround) {
            CR->turnSpeed *= GetDampFactor(8, g_iDeltaTimeMS[0]);
        }
        CR->heading += CR->turnSpeed * g_fDeltaTimeSec;
    } else if (!(CR->flags & CREATURE_FLAG_MOTION_LOCKED) && CR->hitPoints > 0) {
        elapsed = CR->controls->heading - CR->heading;
        step = lbl_803C7ED4 * g_fDeltaTimeSec;
        while (elapsed > 3.1415927f) {
            elapsed -= 6.2831855f;
        }
        while (elapsed < -3.1415927f) {
            elapsed += 6.2831855f;
        }
        if (FloatsEqual(elapsed, 0.0f, step)) {
            CR->heading = CR->controls->heading;
        } else if (elapsed > 0.0f) {
            CR->heading += step;
        } else {
            CR->heading -= step;
        }
    }
    /* The three calls below keep byte offsets (quaternion[1]/[3], &motion.moveDef, quaternion,
       position, &motion): field addresses get hoisted into a register and change the allocation. */
    SinCosRad((f32 *)(self + 0x54), (f32 *)(self + 0x5c), 0.5f * CR->heading);
    CR->quaternion[0] = 0.0f;
    CR->quaternion[2] = 0.0f;
    {
        f32 zz = CR->quaternion[3] * CR->quaternion[3];
        f32 xx = CR->quaternion[1] * CR->quaternion[1];
        f32 inv = 1.0f / (xx + zz);
        f32 m00 = inv * (zz - xx);
        inv *= 2.0f;
        CR->orientation[0][0] = m00;
        CR->orientation[1][1] = 1.0f;
        CR->orientation[2][2] = m00;
        CR->orientation[0][1] = 0.0f;
        CR->orientation[0][2] = inv * (CR->quaternion[3] * CR->quaternion[1]);
        CR->orientation[1][0] = 0.0f;
        CR->orientation[1][2] = 0.0f;
        CR->orientation[2][0] = inv * (CR->quaternion[3] * CR->quaternion[1]);
        CR->orientation[2][1] = 0.0f;
        CR->orientation[2][3] = 0.0f;
        CR->orientation[1][3] = 0.0f;
        CR->orientation[0][3] = 0.0f;
        CR->position[3] = 1.0f;
    }
    if (!(CR->scale < 1.0f)) {
        f32 w;
        f32 wa;
        f32 wb;
        CR->motion.blend += CR->blendSpeed * g_fDeltaTimeSec;
        if (CR->motion.blend > 1.0f) {
            CR->motion.blend = 1.0f;
        }
        wa = 0.0f;
        wb = wa;
        w = CR->motion.blend / (CR->motion.blend + CR->motion.blendLength);
        if (CR->motion.moveDef != NULL) {
            wa = CR->motion.moveDef->speed;
        }
        if (CR->motion.blendFromMove != NULL) {
            wb = CR->motion.blendFromMove->speed;
        }
        wb = w * (wa - wb) + wb;
        if (CR->controls != NULL && (CR->controls->flags & CREATURE_CONTROL_STEER)) {
            wb *= CR->controls->speedScale;
        }
        Motion_BlendHeartbeat_FPS(self + 0xe4, wb, 2, wa);
        if (CR->motion.finished != 0) {
            CR->flags &= ~CREATURE_FLAG_MOTION_LOCKED;
        }
        CR->motion.blend = 0.0f;
        Motion_HeartbeatB2(&CR->motion, self);
    }
    if (CR->motion.entry->pushImpulse != 0) {
        if (CR->motion.prevTime < CR->motion.entry->pushStart && CR->motion.curTime > CR->motion.entry->pushStart) {
            f32 s = CR->motion.moveDef->speed;
            f32 p = CR->motion.entry->pushSide;
            f32 q = CR->motion.entry->pushForward;
            if (CR->controls != NULL && (CR->controls->flags & CREATURE_CONTROL_STEER)) {
                s *= CR->controls->speedScale;
            }
            CR->velocity[0] += s * (p * CR->orientation[0][0] + q * CR->orientation[2][0]);
            CR->velocity[1] += CR->motion.entry->pushUp;
            CR->velocity[2] += s * (p * CR->orientation[0][2] + q * CR->orientation[2][2]);
        }
        if (CR->onGround) {
            if (CR->motion.curTime > CR->motion.entry->pushEnd) {
                CR->velocity[0] = 0.0f;
                CR->velocity[2] = 0.0f;
            }
        } else {
            CR->motion.restart = 0;
        }
    }
    MotionState_BuildMatricesWorld(self + 0x50, self + 0x40, self + 0xcc, 1.0f);
    if (CR->gibbedNodes != 0) {
        u32 o;
        u32 j;
        u32 *cnt = &CR->motion.def->skeleton->nodeCount;
        for (j = 0, o = 0; j < *cnt; o += 0x40, j++) {
            if (CR->gibbedNodes & (1 << j)) {
                memset((u8 *)CR->motion.nodeMatrices + o, 0, 0x30);
            }
        }
    }
    Thing_PassiveTargeting(self);
    TimeHandler_SetTimeElapsedSec_f32(dt);
}

u32 ThingManagerList_GetByType(void *, s32);
void WildCardRack_Add(u32, void *, s16);
void Item_Release(void *);
void MotionState_Draw(void *self);

/* Draws the creature's motion state once it has started to grow in, and flags it as drawn. */
void Creature_Draw(void *creatureArg) {
    Creature *creature = (Creature *)creatureArg;
    if (creature->scale > 0.0f) {
        MotionState_Draw(&creature->motion);
    }
    creature->flags |= CREATURE_FLAG_DRAWN;
}

/* Item definition: first byte is the item kind. */
typedef struct ItemDef {
    u8 kind;    /* 0x00: 3 = wild card */
} ItemDef;

/* Per-item state block pointed to by a pickup item (a counter reset on pickup). */
typedef struct ItemPickupState {
    u8 pad_00[0x14];
    s32 amount;     /* 0x14 */
    s32 current;    /* 0x18 */
} ItemPickupState;

/* Item thing as seen by a pickup: only the fields used when picked up. */
typedef struct PickupItem {
    u8 pad_00[0xC0];
    ItemDef *def;               /* 0xC0 */
    u8 pad_C4[0xA];
    s16 wildCardAmount;         /* 0xCE */
    ItemPickupState *state;     /* 0xD0 */
} PickupItem;

/* Handles a creature picking up an item: wild cards go to the owner's wild card rack and the item is released. */
s32 Creature_ProcessItemPickup(void *creature, PickupItem *item) {
    u32 rackList;
    ItemPickupState *state;

    switch (item->def->kind) {
    case 0:
        break;
    case 1:
        break;
    case 2:
        break;
    case 3:
        rackList = ThingManagerList_GetByType((u8 *)creature + 0xE0, 8);
        if (rackList != 0) {
            WildCardRack_Add(rackList, item->def, item->wildCardAmount);
            Item_Release(item);
            state = item->state;
            if (state != NULL) {
                state->current = state->amount;
            }
            return 1;
        }
        break;
    case 4:
        break;
    }
    return 0;
}

/* Returns 1 if the creature's type data lies in [lo, hi) (memory being unloaded), else 0. */
s32 Creature_Invalidate(void *creatureArg, u32 lo, u32 hi) {
    Creature *creature = creatureArg;
    u32 addr;

    addr = (u32)creature->type;
    if (addr >= lo && addr < hi) {
        return 1;
    }
    return 0;
}
