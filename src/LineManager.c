/* Line: the line manager for line-strip effects. */

#include "common.h"
#include "colorkey.h"

extern void AccumulateVector(void *, void *, void *, f32);
f32 RandomAdd(f32, f32);
extern u8 g_zeroVector[];
s32 RandomAdd_s32(s32, s32);
void ExtractF32Key(u8 *, u8 *, f32);
void PSVECNormalize(f32 *, f32 *);
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
extern f32 g_fDeltaTimeMS;
extern u8 g_zeroVector[32];
f32 PSVECSquareMag(f32 *a);
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;
extern u8 g_bFreezeWorld;
void *ThingManager_DARYL_CreateThing(s32, void *);
typedef struct Pair {
    u32 a;
    u32 b;
} Pair;
typedef struct LineKeySet {
    u8 blendMode;       /* 0x00: GdlFXLine.blendMode */
    u8 alignToVelocity; /* 0x01: direction follows the velocity each frame */
    u8 normalizeDir;    /* 0x02: ...renormalised */
    u8 pad03;
    f32 min;            /* 0x04: random length scale */
    f32 range;          /* 0x08 */
    u32 count;          /* 0x0C: length keys (F32KeyAnim, keys at 0x10) */
    void *lengthKeys;   /* 0x10 */
    ColorKeyList colors; /* 0x14 */
} LineKeySet;
typedef struct LineNode {
    u8 pad_00[0x4];
    LineKeySet *keys;
    s32 lifeMin;
    s32 lifeRange;
    u8 pad_10[4];
    ColorKeyList colors;        /* 0x14 */
    u32 count;
    LineKeySet **table;
} LineNode;
typedef struct LineSpawnParams {
    u32 pos[4];
    f32 zeroF[3];       /* 0x10: identity rotation quaternion */
    f32 rotationW;      /* 0x1C */
    u32 vel[4];         /* 0x20 */
    u32 zeroV[4];       /* 0x30 */
    LineKeySet *keys;   /* 0x40: EventSeqParams.type */
    u32 owner;          /* 0x44 */
    f32 timeScale;      /* 0x48 */
    f32 unk4C;          /* 0x4C: EventSeqParams.unk4c */
} LineSpawnParams;      /* the EventSeqParams layout (thing_params.h) */
typedef struct LineSlot {
    Pair head[4];
    u32 velocity[4];            /* 0x20 */
    u32 direction[4];           /* 0x30 */
    u32 acceleration[4];        /* 0x40 */
    LineNode *emitter;          /* 0x50: NULL = free slot */
    ColorKeyState emitterColor; /* 0x54: the emitter's colour keys */
    ColorKeyState lineColor;    /* 0x84: the key set's colour keys */
    F32KeyState length;         /* 0xB4: the length keys */
    u8 padC8[0xC];
    f32 life;                   /* 0xD4: ms left */
    f32 lengthScale;            /* 0xD8 */
    f32 keyRate;                /* 0xDC: key time per ms, scaled to the random lifetime */
    u8 blendMode;               /* 0xE0 */
    u8 animateLength;           /* 0xE1: more than one length key */
    u8 updateEnd;               /* 0xE2: end point recomputed every frame */
    u8 padE3[0xD];
} LineSlot;
typedef struct Gfx3DLine {
    Pair head[4];
    u32 c0;         /* 0x20: GdlFXLine layout */
    u32 c1;         /* 0x24 */
    u8 blendMode;   /* 0x28 */
} Gfx3DLine;
#define LINE_MAX_SLOTS 0x80
LineSlot g_lineManager[LINE_MAX_SLOTS];
typedef struct LineVec16 { u32 w[4]; } LineVec16;
void *Gfx_Add3DLineFX(void);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

/* Clears the emitter pointer of all 128 line slots, marking them free. */
void LineManager_Init(void) {
    u32 i;
    for (i = 0; i < 128; i++) {
        g_lineManager[i].emitter = 0;
    }
}

/* Spawn a line in the first free slot of the line manager: randomises its lifetime and speed from the emitter definition, sets its start point, direction and colour keys. */
void LineManager_Add(u8 *emitterData, u8 *pos, u8 *vel, u8 *accel) {
    LineNode *emitter = (LineNode *)emitterData;
    s32 i;
    LineKeySet *keys;
    f32 mag;
    s32 life;

    for (i = 0; i < LINE_MAX_SLOTS; i++) {
        if (g_lineManager[i].emitter == NULL) {
            keys = emitter->keys;
            g_lineManager[i].life = (f32)RandomAdd_s32(emitter->lifeMin, emitter->lifeRange);
            g_lineManager[i].keyRate = 1.0f;
            life = emitter->lifeMin;
            if (life != 0 && emitter->lifeRange != 0) {
                g_lineManager[i].keyRate = 1.0f / (g_lineManager[i].life / (f32)emitter->lifeMin);
            }
            *(LineVec16 *)g_lineManager[i].head = *(LineVec16 *)pos;
            *(LineVec16 *)g_lineManager[i].velocity = *(LineVec16 *)vel;
            *(LineVec16 *)g_lineManager[i].direction = *(LineVec16 *)vel;
            mag = PSVECSquareMag((f32 *)g_lineManager[i].direction);
            if (mag) {
                PSVECNormalize((f32 *)g_lineManager[i].direction, (f32 *)g_lineManager[i].direction);
            }
            /* acceleration by byte offset: the field form reuses the slot pointer and changes the code */
            *(LineVec16 *)((u8 *)g_lineManager + i * 0xf0 + 0x40) = *(LineVec16 *)accel;
            g_lineManager[i].emitter = emitter;
            g_lineManager[i].blendMode = keys->blendMode;
            g_lineManager[i].emitterColor.reset = 1;
            g_lineManager[i].lineColor.reset = 1;
            *((u8 *)g_lineManager + i * 0xf0 + 0xC4) = 1; /* length.reset: as a field it renumbers the unit's literal labels */
            g_lineManager[i].updateEnd = 0;
            g_lineManager[i].animateLength = 0;
            g_lineManager[i].lengthScale = RandomAdd(keys->min, keys->range);
            if (keys->count > 1) {
                g_lineManager[i].animateLength = 1;
                g_lineManager[i].updateEnd = 1;
            } else {
                ExtractF32Key((u8 *)keys + 0xC, (u8 *)&g_lineManager[i].length, 0.0f);
                g_lineManager[i].length.out *= g_lineManager[i].lengthScale;
                PSVECScale((f32 *)g_lineManager[i].direction, g_lineManager[i].length.out, (f32 *)&g_lineManager[i].head[2]);
                PSVECAdd(&g_lineManager[i], &g_lineManager[i].head[2], &g_lineManager[i].head[2]);
            }
            if (keys->normalizeDir != 0 || keys->alignToVelocity != 0) {
                g_lineManager[i].updateEnd = 1;
            }
            return;
        }
    }
}
/* Per-frame update of the line/trail effect pool: ages each active line,
 * integrates its position/velocity and color keys, and when its lifetime
 * runs out spawns a follow-up thing chosen at random from its key table. */
void LineManager_Heartbeat(void) {
    f32 moveDelta[4] __attribute__((aligned(16)));
    LineSpawnParams spawn __attribute__((aligned(16)));
    LineSlot *line;
    u32 i;
    LineKeySet *keys;
    f32 dt;
    s32 keyIdx;
    f32 sqMag;

    if ((s8)g_bFreezeWorld == 0) {
        for (i = 0; i < LINE_MAX_SLOTS; i++) {
            line = &g_lineManager[i];
            if (line->emitter != NULL) {
                dt = g_fDeltaTimeMS;
                keys = line->emitter->keys;
                if (line->life < dt) {
                    if (line->emitter->count != 0) {
                        keyIdx = RandomAdd_s32(0, line->emitter->count);
                        keys = line->emitter->table[keyIdx];
                        if (keys != NULL) {
                            spawn.keys = keys;
                            spawn.pos[0] = line->head[0].a;
                            spawn.pos[1] = line->head[0].b;
                            spawn.pos[2] = line->head[1].a;
                            spawn.pos[3] = line->head[1].b;
                            spawn.vel[0] = line->velocity[0];
                            spawn.vel[1] = line->velocity[1];
                            spawn.vel[2] = line->velocity[2];
                            spawn.vel[3] = line->velocity[3];
                            spawn.rotationW = 1.0f;
                            spawn.zeroF[0] = 0.0f;
                            spawn.zeroF[1] = 0.0f;
                            spawn.zeroF[2] = 0.0f;
                            spawn.owner = 0;
                            spawn.timeScale = 0.0f;
                            spawn.unk4C = 0.0f;
                            *(Vec4Words *)spawn.zeroV = *(Vec4Words *)g_zeroVector;
                            ((void *(*)(s32, void *))ThingManager_DARYL_CreateThing)(1, &spawn);
                        }
                    }
                    line->emitter = NULL;
                } else {
                    line->life = line->life - dt;
                    PSVECScale((f32 *)line->velocity, dt, moveDelta);
                    AccumulateVector((f32 *)line->acceleration, (f32 *)line->velocity, (f32 *)line->velocity, dt);
                    PSVECAdd(moveDelta, line, line);
                    ExtractColorKey(&line->emitter->colors, &line->emitterColor, dt * line->keyRate);
                    ExtractColorKey(&keys->colors, &line->lineColor, dt * line->keyRate);
                    if (line->updateEnd != 0) {
                        if (keys->alignToVelocity != 0) {
                            *(Vec4Words *)line->direction = *(Vec4Words *)line->velocity;
                            if (keys->normalizeDir != 0) {
                                f32 zero = 0.0f; /* a variable, not a literal: keeps the original register order */
                                sqMag = PSVECSquareMag((f32 *)line->direction);
                                if (sqMag != zero) {
                                    PSVECNormalize((f32 *)line->direction, (f32 *)line->direction);
                                }
                            }
                        }
                        if (line->animateLength != 0) {
                            ExtractF32Key((u8 *)&keys->count, (u8 *)&line->length, dt * line->keyRate);
                            line->length.out = line->length.out * line->lengthScale;
                        }
                        PSVECScale((f32 *)line->direction, line->length.out, (f32 *)&line->head[2]);
                        PSVECAdd(line, &line->head[2], &line->head[2]);
                    }
                    PSVECAdd(moveDelta, &line->head[2], &line->head[2]);
                }
            }
        }
    }
}

void LineManager_Render(void) {
    LineSlot *line;
    Gfx3DLine *out;
    u32 i;

    /* Copies each live line in g_lineManager (emitter = its emitter node) into a new display-list line effect. */
    for (i = 0; i < LINE_MAX_SLOTS; i++) {
        line = &g_lineManager[i];
        if (line->emitter != 0) {
            out = (Gfx3DLine *)Gfx_Add3DLineFX();
            out->head[0] = line->head[0];
            out->head[1] = line->head[1];
            out->head[2] = line->head[2];
            out->head[3] = line->head[3];
            out->c0 = *(u32 *)line->lineColor.color;
            out->c1 = *(u32 *)line->emitterColor.color;
            out->blendMode = line->blendMode;
        }
    }
}
