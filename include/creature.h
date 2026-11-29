#ifndef CREATURE_H
#define CREATURE_H

#include "common.h"

/* Creatures: the small animals of DD Rescue that wander the tracks (Creature.c) and are carried
   off by pods (CarA_AR.c). */

/* Creature.flags */
#define CREATURE_FLAG_NO_PHYSICS    0x04 /* skip the collision movement of the macro step */
#define CREATURE_FLAG_MOTION_LOCKED 0x10 /* a one-shot motion is playing and can't be interrupted */
#define CREATURE_FLAG_DEATH_MOTION  0x20 /* the death motion is playing */
#define CREATURE_FLAG_DRAWN         0x4000 /* drawn this frame; cleared by each micro step */

/* Creature.motionState */
enum CreatureMotionState {
    CREATURE_MOTION_IDLE = 0,
    CREATURE_MOTION_WALK = 1,
    CREATURE_MOTION_RUN = 2,
    CREATURE_MOTION_FALL = 4,
    CREATURE_MOTION_BACK = 5,
    CREATURE_MOTION_SIDE = 6,
    CREATURE_MOTION_JUMP = 7,
    CREATURE_MOTION_8 = 8,
    CREATURE_MOTION_ATTACK = 9,
    CREATURE_MOTION_10 = 10,
    CREATURE_MOTION_11 = 11,
    CREATURE_MOTION_ACTION1 = 14,
    CREATURE_MOTION_ACTION2 = 15
};

/* One 0x20-byte node of a creature's skeleton. */
typedef struct AnimNode {
    u8 pad00[0x1F];
    u8 gibFlags;                /* 0x1F: 1 = already gibbed, 2 = blown off by AnimNodes_BlowBranch */
} AnimNode;

typedef struct CreatureSkeleton {
    u32 nodeCount;              /* 0x00 */
    u8 pad04[0xC];
    AnimNode *nodes;            /* 0x10: the rest-pose nodes */
} CreatureSkeleton;

/* One drawn part of a motion (CreatureMotionParts). */
typedef struct CreatureMotionPart {
    u8 flags;                   /* 0x00: CREATURE_PART_* */
    u8 hasOffset;               /* 0x01 */
    u8 pad02[2];
    u16 node;                   /* 0x04: the skeleton node it is drawn at */
    u8 pad06[2];
    void *geometry;             /* 0x08 */
    f32 *offset;                /* 0x0C: from the node, with hasOffset */
    u8 pad10[0xC];
} CreatureMotionPart;           /* 0x1C */
#define CREATURE_PART_ALT 0x01  /* drawn instead of the normal part when its hidden-parts bit is set */

typedef struct CreatureMotionParts {
    u32 count;
    CreatureMotionPart *parts;
} CreatureMotionParts;

typedef struct CreatureMotionDef {
    u8 pad00[0x14];
    CreatureSkeleton *skeleton; /* 0x14 */
    u8 pad18[0x20];
    CreatureMotionParts *parts; /* 0x38: NULL for none */
} CreatureMotionDef;

/* One 0x60-byte entry of a creature type's motion table; def is NULL when the motion is missing. */
typedef struct CreatureMotionEntry {
    CreatureMotionDef *def;     /* 0x00 */
    f32 pushSide;               /* 0x04: the push the motion gives (scaled by the move speed) */
    f32 pushForward;            /* 0x08 */
    f32 pushUp;                 /* 0x0C: impulse pushes only, unscaled */
    f32 pushStart;              /* 0x10: motion time window of the push */
    f32 pushEnd;                /* 0x14 */
    u8 pad18;
    u8 pushImpulse;             /* 0x19: 0 = sets the velocity during the window, else one push at pushStart */
    u8 pad1A[0x46];
} CreatureMotionEntry;

/* What a gibbed skeleton node turns into. */
typedef struct GibEntry {
    u8 noGib;                   /* 0x00: the node vanishes without spawning a gib */
    u8 hasOffset;               /* 0x01: the gib starts at offset, relative to the node */
    u8 pad02[2];
    u16 node;                   /* 0x04 */
    u8 pad06[2];
    u32 gibId;                  /* 0x08: the gib thing */
    f32 *offset;                /* 0x0C */
    struct Vec4Words *slavePosition; /* 0x10: NULL for the origin */
    u32 effectId;               /* 0x14: an effect thing spawned with the gib, 0 for none */
    u32 slaveId;                /* 0x18: a slave attached to the gib, 0 for none */
} GibEntry;

typedef struct GibTable {
    u32 count;                  /* 0x00 */
    GibEntry *entries;          /* 0x04 */
} GibTable;

/* A creature's type (thing data). */
#define CREATURE_KIND_COUNTED 7 /* kinds below this count down what is left to rescue, others count up */

/* What delivering a creature is worth (CreatureType.value). */
typedef struct CreatureValue {
    s32 carHealth;              /* 0x00: given to the delivering car */
    u8 pad04[8];
    s32 score;                  /* 0x0C: added to the player's primary score */
} CreatureValue;

typedef struct CreatureType {
    u8 pad00[4];
    u32 hitPoints;              /* 0x04 */
    u8 pad08[0xC];
    u32 motionCount;            /* 0x14 */
    CreatureMotionEntry *motions; /* 0x18: indexed by the CreatureMotionState's table index */
    u8 pad1C[0x10];
    u32 deathMotionCount;       /* 0x2C */
    CreatureMotionEntry *deathMotions; /* 0x30 */
    u8 pad34[0x20];
    CreatureValue *value;       /* 0x54 */
    u8 kind;                    /* 0x58: index of Player.creatureCounts it counts in */
    u8 pad59[0x17];
    GibTable *gibTable;         /* 0x70: NULL if it can't be gibbed */
} CreatureType;

typedef struct CreatureLandingDef {
    u8 pad00[4];
    f32 landingTime;            /* 0x04: a landing (or state 10) motion can't be interrupted before this */
} CreatureLandingDef;

typedef struct CreatureMoveDef {
    u8 pad00[0x18];
    f32 speed;                  /* 0x18 */
    u8 pad1C[4];
    f32 *startTime;             /* 0x20: where a looping motion (a pod's) starts again */
    CreatureLandingDef *hold;   /* 0x24: a pod's motion waits at hold->landingTime */
    CreatureLandingDef *landing; /* 0x28 */
} CreatureMoveDef;

/* The (AI) controller of a creature. */
typedef struct CreatureControls {
    s8 stickX;                  /* 0x00 */
    s8 stickY;                  /* 0x01 */
    u8 pad02[2];
    f32 heading;                /* 0x04: wanted heading (with CREATURE_CONTROL_STEER) */
    f32 speedScale;             /* 0x08: scales the motion's speed (with CREATURE_CONTROL_STEER) */
    u8 pad0C[8];
    u8 sprint;                  /* 0x14 */
    u8 pad15[5];
    u8 buttonB;                 /* 0x1A: attack */
    u8 buttonA;                 /* 0x1B: jump */
    u8 pad1C[0x16];
    u8 queuedAction;            /* 0x32: CREATURE_ACTION_*, 0 for none */
    u8 pad33[0x39];
    u32 flags;                  /* 0x6C: CREATURE_CONTROL_* */
    u8 pad70[0x68];
    void *spawnVolume;          /* 0xD8: AI creatures: the volume it was spawned in, NULL if a tile */
} CreatureControls;

#define CREATURE_CONTROL_STEER 0x100 /* turn straight to heading, scale speed by speedScale */

/* A creature placed in a level (World.creatureTiles, World_GetTileCreature). */
typedef struct CreatureTile {
    f32 position[4];            /* 0x00 */
    u8 pad10[4];
    f32 angle;                  /* 0x14 */
    struct CreatureDef *def;    /* 0x18 */
    struct CreatureThing *creature; /* 0x1C: the creature spawned from it, NULL if none */
    u32 available;              /* 0x20: nonzero while it can be spawned */
    u32 aiScripts[4];           /* 0x24: AI script per difficulty, 0 for the def's own */
    u8 pad34[0xC];
} CreatureTile;                 /* 0x40 */

/* A slave thing a motion attaches when its time comes (MotionState_InitSlavesTimed). */
typedef struct MotionSlaveDesc {
    u8 pad00[0x14];
    f32 triggerTime;            /* 0x14: ms into the motion */
    u8 pad18[8];
} MotionSlaveDesc;              /* 0x20 */

typedef struct MotionSlaveList {
    u32 count;
    MotionSlaveDesc *items;
} MotionSlaveList;

/* The motion state embedded in a creature (see MotionState_Init). */
typedef struct CreatureMotion {
    CreatureMotionDef *def;     /* 0x00 */
    u8 pad04[0xC];
    f32 (*nodeMatrices)[16];    /* 0x10: one world matrix per skeleton node */
    void *slaves;               /* 0x14: head of the list of slave things it attached */
    CreatureMoveDef *moveDef;   /* 0x18 */
    u8 playState;               /* 0x1C: 2 = finished */
    u8 restart;                 /* 0x1D */
    u8 pad1E[2];
    f32 time;                   /* 0x20 */
    f32 blend;                  /* 0x24 */
    f32 prevTime;               /* 0x28: time before the last heartbeat */
    f32 curTime;                /* 0x2C: time after it */
    u32 finished;               /* 0x30: nonzero once a one-shot motion has played */
    u8 pad34[4];
    CreatureMoveDef *blendFromMove; /* 0x38: the move being blended out */
    u8 pad3C[8];
    f32 blendLength;            /* 0x44 */
    u32 index;                  /* 0x48: index into the motion table, CREATURE_NO_MOTION while changing */
    CreatureMotionEntry *entry; /* 0x4C */
    u8 pad50[4];
    f32 groundNormal[4];        /* 0x54 */
} CreatureMotion;               /* 0x64 */

typedef struct Creature {
    f32 velocity[4];            /* 0x000 */
    f32 orientation[3][4];      /* 0x010 */
    f32 position[4];            /* 0x040 */
    f32 quaternion[4];          /* 0x050 */
    u8 pad060[0x10];
    f32 radius;                 /* 0x070 */
    u32 flags;                  /* 0x074: CREATURE_FLAG_* */
    s32 hitPoints;              /* 0x078: < 0 once dead */
    u8 pad07C[4];
    s16 shapeType;              /* 0x080 */
    u8 pad082[0xA];
    void **vtable;              /* 0x08C: g_creatureVTable */
    CreatureTile *tile;         /* 0x090 */
    CreatureControls *controls; /* 0x094: its AI (the player) */
    u8 pad098[0xC];
    struct Creature *nextSlave; /* 0x0A4: next in its carrier's slave list */
    u8 pad0A8[8];
    f32 heading;                /* 0x0B0 */
    f32 turnSpeed;              /* 0x0B4: heading change per second */
    CreatureType *type;         /* 0x0B8 */
    u8 pad0BC[3];
    s8 onGround;                /* 0x0BF */
    f32 speed;                  /* 0x0C0 */
    s32 motionState;            /* 0x0C4: enum CreatureMotionState */
    f32 blendSpeed;             /* 0x0C8: motion blend per second */
    CreatureMotion motion;      /* 0x0CC */
    f32 groundOffset;           /* 0x130: lift off the ground along its normal */
    u8 pad134[0x5C];
    f32 stepTarget[4];          /* 0x190: where the current physics step ends */
    f32 stepVelocity[4];        /* 0x1A0: per second, toward stepTarget */
    s32 stepTimeLeft;           /* 0x1B0: ms until the next physics step */
    s32 deadTime;               /* 0x1B4: ms since it died */
    u32 aiState;                /* 0x1B8 */
    f32 mass;                   /* 0x1BC */
    f32 scale;                  /* 0x1C0: grows in to 1.0; frozen until then */
    u8 pad1C4[4];
    u32 gibbedNodes;            /* 0x1C8: bit per skeleton node already gibbed */
    u32 deathMotion;            /* 0x1CC: index into the death motion table */
} Creature;

#endif
