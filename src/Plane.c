#include "Plane.h"
#include "math3d.h"

static const f32 kNegOne_f32;

/* Builds the plane through point with the given normal, normalised so that
   (a, b, c) has unit length. */
void Create_Plane(f32 *plane, f32 *normal, f32 *point) {
    f32 length;
    f32 inv;

    plane[0] = normal[0];
    plane[1] = normal[1];
    plane[2] = normal[2];
    plane[3] = kNegOne_f32 * (normal[0] * point[0] + normal[1] * point[1] + normal[2] * point[2]);

    length = Sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
    if (length != 1.0f && length != 0.0f) {
        inv = 1.0f / length;
        plane[0] *= inv;
        plane[1] *= inv;
        plane[2] *= inv;
        plane[3] *= inv;
    }
}

/* Same as Create_Plane for a normal that is already unit length. */
void Create_Plane3(f32 *plane, f32 *normal, f32 *point) {
    plane[0] = normal[0];
    plane[1] = normal[1];
    plane[2] = normal[2];
    plane[3] = kNegOne_f32 * (normal[0] * point[0] + normal[1] * point[1] + normal[2] * point[2]);
}

/* Flips the plane to face the other way. */
void Reverse_Plane(f32 *plane) {
    plane[0] *= kNegOne_f32;
    plane[1] *= kNegOne_f32;
    plane[2] *= kNegOne_f32;
    plane[3] *= kNegOne_f32;
}

/* Signed distance from point to the plane; positive on the side the normal points to. */
f32 Distance_Plane(f32 *plane, f32 *point) {
    return plane[0] * point[0] + plane[1] * point[1] + plane[2] * point[2] + plane[3];
}

/* The original has -1.0f after the 1.0f and 0.0f literals in .sdata2. No plain C
   declaration puts it there (a const defined after its uses goes to .sdata), so
   it is placed explicitly. */
__declspec(section ".sdata2") static const f32 kNegOne_f32 = -1.0f;
