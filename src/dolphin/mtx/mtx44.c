/* Dolphin SDK MTX library: 4x4 projection matrices. */

#include <dolphin/mtx.h>

/* Compiler state this code was built with (left over from the earlier SDK files in its link group). */
#pragma optimization_level 1

typedef f32 Mtx44[4][4];

#define MTXDegToRad(deg) ((deg) * 0.017453292f)

float tanf(float x);

/* 2.0f, 0.0f and -1.0f in .sdata2 (C_MTXOrtho reads them as symbols). */
/* 2.0f, 0.0f, -1.0f: as literals the code is identical but the .sdata2 order (score) drops */
extern const f32 lbl_803C87E4;
extern const f32 lbl_803C87E8;
extern const f32 lbl_803C87EC;

void C_MTXPerspective(Mtx44 m, f32 fovY, f32 aspect, f32 n, f32 f) {
    f32 angle;
    f32 cot;
    f32 tmp;

    angle = fovY * 0.5f;
    angle = MTXDegToRad(angle);
    cot = 1.0f / tanf(angle);
    m[0][0] = cot / aspect;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = cot;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    tmp = 1.0f / (f - n);
    m[2][2] = -n * tmp;
    m[2][3] = -(f * n) * tmp;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = -1.0f;
    m[3][3] = 0.0f;
}

void C_MTXOrtho(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    f32 *out = (f32 *)m;
    f32 tmp = 1.0f / (r - l);
    f32 tmp2 = 1.0f / (t - b);
    f32 tmp3;

    out[0] = lbl_803C87E4 * tmp;
    out[1] = lbl_803C87E8;
    out[2] = lbl_803C87E8;
    out[3] = tmp * -(r + l);
    out[4] = lbl_803C87E8;
    out[5] = lbl_803C87E4 * tmp2;
    out[6] = lbl_803C87E8;
    out[7] = tmp2 * -(t + b);
    out[8] = lbl_803C87E8;
    out[9] = lbl_803C87E8;
    tmp3 = 1.0f / (f - n);
    out[10] = lbl_803C87EC * tmp3;
    out[11] = -f * tmp3;
    out[12] = lbl_803C87E8;
    out[13] = lbl_803C87E8;
    out[14] = lbl_803C87E8;
    out[15] = 1.0f;
}
