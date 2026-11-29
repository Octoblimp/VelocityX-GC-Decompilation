#ifndef LIGHTMANAGER_H
#define LIGHTMANAGER_H

#include "common.h"
#include "thing.h"
#include "world.h"

#define LIGHT_DIRECTIONAL 1
#define LIGHT_AMBIENT     2
#define LIGHT_COLORSEQ    3 /* colour taken from a vertex colour sequence */

typedef struct Light {
    f32 direction[4];   /* 0x00 directional lights */
    u8 color[3];        /* 0x10 */
    u8 pad13;
    u32 colorSeq;       /* 0x14 LIGHT_COLORSEQ: index into the world's sequences, then the
                           sequence's light index once initialised */
    u8 type;            /* 0x18 LIGHT_* */
    s8 subtract;        /* 0x19 takes its colour away instead of adding it */
} Light;

/* A volume from the world's object table; light volumes carry a light. */
typedef WorldVolume LightVolume;


void LightManager_Initialize(void);
void LightManager_LightThing(Thing *thing);

#endif
