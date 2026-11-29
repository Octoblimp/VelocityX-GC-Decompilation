#ifndef RANDOMNUMBERGENERATOR_H
#define RANDOMNUMBERGENERATOR_H

#include "common.h"

#define RNG_NUM_ROTATIONS 0x100
#define RNG_NUM_FLOATS    0x400

/* Precomputed random numbers, filled once by RandomNumberGenerator_Init. */
typedef struct RandomNumberGenerator {
    f32 rows[RNG_NUM_ROTATIONS * 3][4];     /* 0x0000 random 3x3 rotations, 3 rows each (padded to 4) */
    u32 rotationIndex;                      /* 0x3000 */
    u32 reserved;                           /* 0x3004 */
    u32 floatIndex;                         /* 0x3008 */
    f32 floats[RNG_NUM_FLOATS];             /* 0x300C random floats in [0, 1) */
} RandomNumberGenerator;

extern RandomNumberGenerator g_randomNumberGenerator;

void RandomNumberGenerator_Init(void);
void RandomNumberGenerator_GetRandomQuaternion(f32 *quat);
void RandomNumberGenerator_GetRandomSubMatrix(f32 *matrix);
void RandomNumberGenerator_GetRandomVector(f32 *vec);
int RandomNumberGenerator_GetRandomInteger(int min, int max);
f32 RandomNumberGenerator_GetRandomFloat(f32 min, f32 max);
f32 RandomAdd(f32 offset, f32 scale);
int RandomAdd_s32(int offset, int scale);
f32 RandomDirVar(f32 base, f32 range);

#endif
