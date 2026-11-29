#ifndef MATH3D_H
#define MATH3D_H

#include "common.h"

/* Declarations from bgmath_NGC.c; add the rest as that file gets cleaned up. */

f32 Sqrt(f32 x);
void GenerateQuaternion(void *axis, void *quat, f32 angle);
void QuaternionToSubMatrix(void *quat, void *matrix);
void CopyVector(u32 *dst, u32 *src);
f32 Distance_Plane(f32 *plane, f32 *point);                  /* 4-component dot product */
void Distance_Plane_4(f32 *coeffs, f32 *basis, f32 *result); /* four of them */
f32 MagnitudeVector(f32 *v);
void XformVec(f32 *xform, f32 *in, f32 *out);                   /* by a BasisMatrix */
void InverseXformVec(f32 *xform, f32 *in, f32 *out);
void XformVecOrientation(f32 *xform, f32 *in, f32 *out);        /* rotation only */
void InverseXformVecOrientation(f32 *xform, f32 *in, f32 *out);
void QuaternionMult(f32 *a, f32 *b, f32 *out);                  /* out = a * b */

#endif
