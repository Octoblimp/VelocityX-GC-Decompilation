#ifndef PLANE_H
#define PLANE_H

#include "common.h"

/* A plane is four floats (a, b, c, d): the points p on it satisfy a*x + b*y + c*z + d = 0. */

void Create_Plane(f32 *plane, f32 *normal, f32 *point);
void Create_Plane3(f32 *plane, f32 *normal, f32 *point);
void Reverse_Plane(f32 *plane);
f32 Distance_Plane(f32 *plane, f32 *point);

#endif
