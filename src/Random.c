#include "RandomNumberGenerator.h"
#include "math3d.h"
#include <dolphin/os.h>

void srand(u32 seed);
int rand(void);

RandomNumberGenerator g_randomNumberGenerator;

/* Seeds rand() from the tick counter and fills the tables. */
void RandomNumberGenerator_Init(void) {
    u32 i;
    f32 axis[3] ATTRIBUTE_ALIGN(16);
    f32 quat[4] ATTRIBUTE_ALIGN(16);
    f32 rot[4][4] ATTRIBUTE_ALIGN(16);

    srand(OSGetTick());

    for (i = 0; i < RNG_NUM_ROTATIONS; i++) {
        f32 (*row)[4];

        axis[0] = (u8)rand() - 0x7F;
        axis[1] = (u8)rand() - 0x7F;
        axis[2] = (u8)rand() - 0x7F;
        GenerateQuaternion(axis, quat, 3.1415927f * rand() / 32768.0f);
        QuaternionToSubMatrix(quat, rot);

        row = &g_randomNumberGenerator.rows[i * 3];
        row[0][0] = rot[0][0];
        row[0][1] = rot[0][1];
        row[0][2] = rot[0][2];
        row[1][0] = rot[1][0];
        row[1][1] = rot[1][1];
        row[1][2] = rot[1][2];
        row[2][0] = rot[2][0];
        row[2][1] = rot[2][1];
        row[2][2] = rot[2][2];
    }

    g_randomNumberGenerator.rotationIndex = 0;
    g_randomNumberGenerator.reserved = 0;
    g_randomNumberGenerator.floatIndex = 0;

    for (i = 0; i < RNG_NUM_FLOATS; i++) {
        g_randomNumberGenerator.floats[i] = rand() / 32768.0f;
    }
}

/* A rotation about a random axis by a random angle in [0, 2*pi). */
void RandomNumberGenerator_GetRandomQuaternion(f32 *quat) {
    f32 axis[4] ATTRIBUTE_ALIGN(16);
    f32 angle = RandomAdd(0.0f, 6.2831855f);

    RandomNumberGenerator_GetRandomVector(axis);
    GenerateQuaternion(axis, quat, angle);
}

/* Copies the next random rotation into the upper 3x3 of a 4x4 matrix. */
#pragma push
#pragma opt_propagation off
void RandomNumberGenerator_GetRandomSubMatrix(f32 *matrix) {
    u32 row = g_randomNumberGenerator.rotationIndex * 3;

    matrix[0] = g_randomNumberGenerator.rows[row][0];
    matrix[1] = g_randomNumberGenerator.rows[row][1];
    matrix[2] = g_randomNumberGenerator.rows[row][2];
    row++;
    matrix[4] = g_randomNumberGenerator.rows[row][0];
    matrix[5] = g_randomNumberGenerator.rows[row][1];
    matrix[6] = g_randomNumberGenerator.rows[row][2];
    row++;
    matrix[8] = g_randomNumberGenerator.rows[row][0];
    matrix[9] = g_randomNumberGenerator.rows[row][1];
    matrix[10] = g_randomNumberGenerator.rows[row][2];

    if (++g_randomNumberGenerator.rotationIndex >= RNG_NUM_ROTATIONS) {
        g_randomNumberGenerator.rotationIndex = 0;
    }
}
#pragma pop

/* A random unit vector: any row of the rotation table. */
void RandomNumberGenerator_GetRandomVector(f32 *vec) {
    typedef struct { f32 v[4]; } Vec4;

    *(Vec4 *)vec = *(Vec4 *)g_randomNumberGenerator.rows[RandomAdd_s32(0, RNG_NUM_ROTATIONS * 3)];
}

int RandomNumberGenerator_GetRandomInteger(int min, int max) {
    return RandomAdd_s32(min, max - min);
}

/* The functions below each advance the float cursor (wrapping round the table)
   and use the random float there. */

/* min + [0, max - min) */
f32 RandomNumberGenerator_GetRandomFloat(f32 min, f32 max) {
    RandomNumberGenerator *rng = &g_randomNumberGenerator;

    if (++rng->floatIndex >= RNG_NUM_FLOATS) {
        rng->floatIndex = 0;
    }
    return rng->floats[rng->floatIndex] * (max - min) + min;
}

/* offset + [0, scale) */
f32 RandomAdd(f32 offset, f32 scale) {
    RandomNumberGenerator *rng = &g_randomNumberGenerator;

    if (++rng->floatIndex >= RNG_NUM_FLOATS) {
        rng->floatIndex = 0;
    }
    return rng->floats[rng->floatIndex] * scale + offset;
}

/* offset + [0, scale), truncated to an integer */
int RandomAdd_s32(int offset, int scale) {
    RandomNumberGenerator *rng = &g_randomNumberGenerator;

    if (++rng->floatIndex >= RNG_NUM_FLOATS) {
        rng->floatIndex = 0;
    }
    return rng->floats[rng->floatIndex] * scale + offset;
}

/* base +/- range */
f32 RandomDirVar(f32 base, f32 range) {
    RandomNumberGenerator *rng = &g_randomNumberGenerator;

    if (++rng->floatIndex >= RNG_NUM_FLOATS) {
        rng->floatIndex = 0;
    }
    base -= range;
    range *= 2.0f;
    return rng->floats[rng->floatIndex] * range + base;
}
