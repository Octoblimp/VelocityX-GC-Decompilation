#ifndef THING_PARAMS_H
#define THING_PARAMS_H

#include "common.h"

/* Creation parameters for ThingManager_DARYL_CreateThing / CreateSlave, by thing kind. */

/* A 16-byte vector moved as four words (struct copies compile to lwz/stw). */
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;

/* THING_KIND_ITEM */
typedef struct ItemThingParams {
    f32 rot[4];             /* 0x00 quaternion */
    Vec4Words pos;          /* 0x10 */
    f32 vel[4];             /* 0x20 */
    struct ItemDef *def;    /* 0x30 */
    f32 drawDistance;       /* 0x34 0 = always drawn */
    u8 spawnFlag;           /* 0x38 ItemPlacement.spawnFlag */
} ItemThingParams;

/* THING_KIND_EVENT_SEQ */
typedef struct EventSeqParams {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10 quaternion */
    f32 velocity[4];        /* 0x20 */
    f32 zero[4];            /* 0x30 */
    u8 *type;               /* 0x40 the sequence */
    u32 owner;              /* 0x44 */
    f32 timeScale;          /* 0x48: see EventSeq.timeScale */
    f32 unk4c;
} EventSeqParams;           /* 0x50 */

/* THING_KIND_EMITTER */
typedef struct EmitterParams {
    f32 position[4];        /* 0x00 */
    f32 rotation[4];        /* 0x10 quaternion */
    f32 velocity[4];        /* 0x20 */
    u8 *type;               /* 0x30 the emitter */
    u32 owner;              /* 0x34 */
    f32 range;              /* 0x38: 0 = the type's default range */
} EmitterParams;            /* 0x3C */

#endif
