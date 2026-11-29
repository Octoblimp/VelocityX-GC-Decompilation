#ifndef THING_H
#define THING_H

#include "common.h"

typedef struct Vec4 {
    f32 x, y, z, w;
} Vec4;

/* The start that every kind of thing (game object) shares. */
typedef struct Thing {
    f32 velocity[4];      /* 0x00 */
    f32 axes[3][4];       /* 0x10 orientation, one axis per row */
    f32 position[4];      /* 0x40 */
    u8 pad50[0x24];
    u32 flags;            /* 0x74 */
    s32 health;           /* 0x78 */
    u8 pad7C[0x10];
    void *vtable;         /* 0x8C */
    void *placement;      /* 0x90 the level object it was made for */
    struct Player *player; /* 0x94 the player it belongs to */
    u32 lightIndex;       /* 0x98 slot in the light cache, see LightManager */
    u8 pad9C[8];
    struct Thing *nextSlave; /* 0xA4 next thing in the carrier's slave list */
    u8 padA8[8];
    u32 id;               /* 0xB0 */
} Thing;

#endif
