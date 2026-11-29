#ifndef PARTICLE_H
#define PARTICLE_H

#include "common.h"
#include "colorkey.h"

/* Particle manager types (ParticleManager.c). g_particleManager stays a byte array
   in the units; ParticleManager describes its layout. */

/* Motion and look of a GX (3D quad) particle; ParticleDef.macro. */
typedef struct ParticleMacro {
    u8 rotationMode;      /* 0x00 0 copy the spawn rotation, 1 random, 2 identity */
    u8 collision;         /* 0x01 0 none, 1 die on hit (spawning the follow-up), 2 bounce, 3 stick; bit 2: no motion */
    u8 spinAxisMode;      /* 0x02 0 random, 1 x, 2 y, 3 z */
    u8 animated;          /* 0x03 nonzero: step through frames every frameTime ms */
    f32 spin;             /* 0x04 spin speed (RandomAdd with spinRandom) */
    f32 spinRandom;       /* 0x08 */
    f32 sizeScale;        /* 0x0C */
    f32 sizeScaleRandom;  /* 0x10 */
    s32 frameTime;        /* 0x14 */
    u32 sound;            /* 0x18 played on a hard bounce */
    u8 pad_1C[4];
    s32 frameCount;       /* 0x20 */
    u32 *frames;          /* 0x24 texture per frame */
    ScaleKeyList scaleKeys; /* 0x28 */
} ParticleMacro;

/* Look of a sprite (billboard) particle; ParticleDef.sprite. */
typedef struct ParticleSpriteParams {
    u8 blendMode;         /* 0x00 copied to the billboard */
    u8 animated;          /* 0x01 */
    u8 pad_02[2];
    f32 rotation;         /* 0x04 (RandomDirVar with rotationRandom) */
    f32 rotationRandom;   /* 0x08 */
    f32 spin;             /* 0x0C */
    f32 spinRandom;       /* 0x10 */
    f32 sizeScale;        /* 0x14 */
    f32 sizeScaleRandom;  /* 0x18 */
    s32 frameTime;        /* 0x1C ms per frame */
    u32 frameCount;       /* 0x20 */
    u32 *frameTextures;   /* 0x24 texture id per frame */
    F32KeyAnim scaleKeys; /* 0x28 */
} ParticleSpriteParams;

/* An emitter's particle definition (CreateParticle). */
typedef struct ParticleDef {
    u8 type;              /* 0x00 0 GX particle, 1 sprite, 2 line, 3 none */
    u8 pad_01[2];
    u8 priority;          /* 0x03 lower is kept longer when many particles spawn */
    union {
        ParticleMacro *macro;          /* 0x04 type 0 */
        ParticleSpriteParams *sprite;  /* 0x04 type 1 */
    } u;
    s32 life;             /* 0x08 ms (RandomAdd_s32 with lifeRandom) */
    s32 lifeRandom;       /* 0x0C */
    u8 pad_10[4];
    ColorKeyList colorKeys; /* 0x14 */
    u32 spawnCount;       /* 0x1C */
    u32 *spawnTypes;      /* 0x20 thing spawned when the particle dies */
} ParticleDef;

/* ParticleGX.flags / ParticleSprite.flags */
#define PARTICLE_COLLIDE 0x01
#define PARTICLE_BOUNCE  0x02
#define PARTICLE_STOPPED 0x04
#define PARTICLE_DEAD    0x08

typedef struct ParticleGX {
    f32 pos[4];           /* 0x00 */
    f32 vel[4];           /* 0x10 */
    f32 acc[4];           /* 0x20 */
    f32 rotation[4];      /* 0x30 quaternion */
    f32 spinAxis[4];      /* 0x40 */
    ColorKeyState colorKey; /* 0x50 */
    ScaleKeyState scaleKey; /* 0x80 */
    f32 bounce;           /* 0xB0 velocity kept on a bounce */
    u8 flags;             /* 0xB4 PARTICLE_* */
    u8 pad_B5;
    u8 hasColor;          /* 0xB6 0 when the colour keys are plain white */
    u8 frame;             /* 0xB7 */
    f32 timeScale;        /* 0xB8 */
    ParticleDef *def;     /* 0xBC */
    u32 texture;          /* 0xC0 */
    f32 size;             /* 0xC4 */
    f32 spin;             /* 0xC8 */
    s32 lifeTime;         /* 0xCC ms left */
    f32 keyScale;         /* 0xD0 key time per ms of life */
    s32 frameTimer;       /* 0xD4 */
    f32 sizeScale;        /* 0xD8 */
    s32 stepTimer;        /* 0xDC ms until the next macro step */
    f32 nextPos[4];       /* 0xE0 position at the next macro step */
    f32 step[4];          /* 0xF0 per-ms displacement towards nextPos */
} ParticleGX;

typedef struct ParticleSprite {
    f32 pos[4];           /* 0x00 */
    f32 vel[4];           /* 0x10 */
    f32 acc[4];           /* 0x20 */
    ColorKeyState colorKey; /* 0x30 colorKey.color is the packed RGBA */
    F32KeyState scaleKey; /* 0x60 */
    u8 pad_74[0xC];
    f32 rotation;         /* 0x80 degrees */
    f32 spin;             /* 0x84 degrees per second */
    s32 lifeTime;         /* 0x88 */
    f32 sizeScale;        /* 0x8C */
    ParticleDef *def;     /* 0x90 */
    u8 flags;             /* 0x94 PARTICLE_* */
    u8 blendMode;         /* 0x95 */
    u8 hasColor;          /* 0x96 */
    u8 frame;             /* 0x97 */
    f32 timeScale;        /* 0x98 */
    f32 keyScale;         /* 0x9C */
    s32 frameTimer;       /* 0xA0 */
    u8 pad_A4[0xC];
} ParticleSprite;

#define PARTICLE_GX_PER_GROUP 0x280
#define PARTICLE_GX_GROUPS    3
#define PARTICLE_SPRITES      0x200

/* A ring buffer of GX particles; group 0 holds colliding particles. */
typedef struct ParticleGroupGX {
    ParticleGX particles[PARTICLE_GX_PER_GROUP]; /* 0x00000 */
    s32 cursor;           /* 0x28000 next slot */
    s32 count;            /* 0x28004 */
    u8 pad[8];
} ParticleGroupGX;

/* Layout of g_particleManager. */
typedef struct ParticleManager {
    ParticleGroupGX groups[PARTICLE_GX_GROUPS];    /* 0x00000 */
    ParticleSprite sprites[PARTICLE_SPRITES];      /* 0x78030 */
    u32 spriteCursor;                              /* 0x8E030 */
} ParticleManager;

#endif
