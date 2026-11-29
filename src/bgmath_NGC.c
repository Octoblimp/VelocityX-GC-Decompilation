#include "common.h"
#include "math3d.h"

/* Vector, matrix and quaternion helpers shared by the whole game. Vectors are f32[4] (x, y, z, w),
   matrices are row-major 4x4 f32 with the translation in the last row, quaternions are (x, y, z, w). */

#define DEGREES_PER_CIRCLE  360.0f
#define RADIANS_PER_DEGREE  0.017453292f
#define DEGREES_PER_RADIAN  57.29578f

/* MSL and the SDK's paired-single vector functions. */
f64 sin(f64 x);
f64 cos(f64 x);
f64 acos(f64 x);
f64 atan2(f64 y, f64 x);
void *memcpy(void *dst, const void *src, u32 n);
extern f32 __float_nan[];
extern f32 __float_huge[];

f32 PSVECMag(f32 *v);
f32 PSVECDotProduct(f32 *a, f32 *b);
void PSVECSubtract(f32 *a, f32 *b, f32 *a_b);
void PSVECCrossProduct(f32 *a, f32 *b, f32 *axb);
f32 PSVECSquareDistance(f32 *a, f32 *b);

/* A vector copied as four words rather than four floats. */
typedef struct Vec4Words {
    u32 w[4];
} Vec4Words;

/* Constant vectors, set up by Init_Math3D. */
f32 g_identity[16];
f32 g_zeroVector[4];        /* the origin, (0, 0, 0, 1) */
f32 g_iBasis[4];
f32 g_jBasis[4];
f32 g_kBasis[4];

/* Returns the length of a vector, skipping the square root for the zero vector. */
f32 MagnitudeVector(f32 *v) {
    f32 zero = 0.0f;

    if (v[0] != zero || v[1] != zero || v[2] != zero) {
        return PSVECMag(v);
    }
    return 0.0f;
}

void CopyVector(u32 *dst, u32 *src) {
    *(Vec4Words *)dst = *(Vec4Words *)src;
}

void CopyMatrix(f32 *dst, f32 *src) {
    memcpy(dst, src, sizeof(f32[16]));
}

static inline void SetIdentityMatrix(f32 *m) {
    m[0] = 1.0f;  m[1] = 0.0f;  m[2] = 0.0f;  m[3] = 0.0f;
    m[4] = 0.0f;  m[5] = 1.0f;  m[6] = 0.0f;  m[7] = 0.0f;
    m[8] = 0.0f;  m[9] = 0.0f;  m[10] = 1.0f; m[11] = 0.0f;
    m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

static inline void SetVector4(f32 *v, f32 x, f32 y, f32 z, f32 w) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
    v[3] = w;
}

void Init_Math3D(void) {
    f32 *i = g_iBasis;
    f32 *j = g_jBasis;
    f32 *k = g_kBasis;

    SetIdentityMatrix(g_identity);
    SetVector4(g_zeroVector, 0.0f, 0.0f, 0.0f, 1.0f);
    g_iBasis[0] = 1.0f; g_jBasis[0] = 0.0f; g_kBasis[0] = 0.0f;
    j[1] = 1.0f; k[1] = 0.0f; i[1] = 0.0f;
    k[2] = 1.0f; i[2] = 0.0f; j[2] = 0.0f;
    k[3] = 1.0f; i[3] = 1.0f; k[3] = 1.0f;  /* k's w is set twice and j's never, so j's stays 0 */
}

/* Sine and cosine of an angle in degrees, wrapped into [0, 360) first. */
void SinCos(f32 *outSin, f32 *outCos, f32 degrees) {
    f32 lo;
    f32 circle;

    circle = DEGREES_PER_CIRCLE;
    lo = 0.0f;
    while (degrees < lo) {
        degrees = degrees + circle;
    }
    while (degrees >= DEGREES_PER_CIRCLE) {
        degrees = degrees - DEGREES_PER_CIRCLE;
    }
    {
        f32 radians = RADIANS_PER_DEGREE * degrees;
        *outSin = sin(radians);
        *outCos = cos(radians);
    }
}

/* The same for an angle in radians, wrapped through degrees. */
void SinCosRad(f32 *outSin, f32 *outCos, f32 radians) {
    f32 angle;
    f32 lo;
    f32 circle;

    angle = DEGREES_PER_RADIAN * radians;
    circle = DEGREES_PER_CIRCLE;
    lo = 0.0f;
    while (angle < lo) {
        angle = angle + circle;
    }
    while (angle >= DEGREES_PER_CIRCLE) {
        angle = angle - DEGREES_PER_CIRCLE;
    }
    angle = RADIANS_PER_DEGREE * angle;
    *outSin = sin(angle);
    *outCos = cos(angle);
}

f32 ArcTan(f32 y, f32 x) {
    return atan2(y, x);
}

/* Square root from the reciprocal square root estimate, refined by four Newton steps. */
f32 Sqrt(f32 x) {
    f64 zero = 0.0;
    f64 root;

    if (x > zero) {
        f64 guess = __frsqrte(x);
        f64 three = 3.0;
        f64 half = 0.5;
        guess = half * guess * -(x * (guess * guess) - three);
        guess = half * guess * -(x * (guess * guess) - three);
        guess = half * guess * -(x * (guess * guess) - three);
        guess = half * guess * -(x * (guess * guess) - three);
        root = x * guess;
    } else if (zero == x) {
        root = zero;
    } else if (x != zero) {
        root = *__float_nan;
    } else {
        root = *__float_huge;
    }
    return root;
}

f32 _fabs(f32 x) {
    f64 result = __fabs(x);

    return result;
}

/* out = position + velocity * dt */
void AccumulateVector(f32 *velocity, f32 *position, f32 *out, f32 dt) {
    out[0] = velocity[0] * dt + position[0];
    out[1] = velocity[1] * dt + position[1];
    out[2] = velocity[2] * dt + position[2];
}

/* Removes from v its component along the unit vector dir. Returns that component. */
f32 ProjectVectorTangential(f32 *v, f32 *dir, f32 *out) {
    f32 along = PSVECDotProduct(v, dir);
    f32 scale = -along;

    out[0] = dir[0] * scale + v[0];
    out[1] = dir[1] * scale + v[1];
    out[2] = dir[2] * scale + v[2];
    return along;
}

/* Distance between the points a and b, into *dist (the Sqrt above, written in place). */
void DistanceXYZ(f32 *a, f32 *b, f32 *dist) {
    f32 dx = a[0] - b[0];
    f32 dy = a[1] - b[1];
    f32 dz = a[2] - b[2];
    f32 sq = dx * dx + dy * dy + dz * dz;
    f64 zero = 0.0;
    f64 root = sq;

    if (sq > zero) {
        f64 guess = __frsqrte(root);
        guess = 0.5 * guess * -(sq * (guess * guess) - 3.0);
        guess = 0.5 * guess * -(sq * (guess * guess) - 3.0);
        guess = 0.5 * guess * -(sq * (guess * guess) - 3.0);
        guess = 0.5 * guess * -(sq * (guess * guess) - 3.0);
        root = sq * guess;
    } else if (zero == sq) {
        root = zero;
    } else if (sq != zero) {
        root = *__float_nan;
    } else {
        root = *__float_huge;
    }
    *dist = root;
}

/* Compares the distance between a and b with radius: 1 if farther, -1 if nearer, 0 if equal. */
s32 CompareDistances(f32 *a, f32 *b, f32 radius) {
    f32 distSq;
    f32 dz;
    f32 dx;
    f32 dy;
    f32 radiusSq;

    radiusSq = radius * radius;
    dy = a[1] - b[1];
    dx = a[0] - b[0];
    dz = a[2] - b[2];
    distSq = dz * dz + (dx * dx + dy * dy);
    if (distSq > radiusSq) {
        return 1;
    }
    if (distSq < radiusSq) {
        return -1;
    }
    return 0;
}

/* out = v * m, for a point (w = 1). */
void XformVec(f32 *m, f32 *v, f32 *out) {
    f32 x = v[0];
    f32 y = v[1];
    f32 z = v[2];
    f32 ox = m[12] + (m[8] * z + (m[0] * x + m[4] * y));
    f32 oy = m[13] + (m[9] * z + (m[1] * x + m[5] * y));
    f32 oz = m[14] + (m[10] * z + (m[2] * x + m[6] * y));

    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
}

/* The same as XformVec. */
void XformVec4x4(f32 *m, f32 *v, f32 *out) {
    f32 x = v[0];
    f32 y = v[1];
    f32 z = v[2];
    f32 ox = m[12] + (m[8] * z + (m[0] * x + m[4] * y));
    f32 oy = m[13] + (m[9] * z + (m[1] * x + m[5] * y));
    f32 oz = m[14] + (m[10] * z + (m[2] * x + m[6] * y));

    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
}

/* Inverse of XformVec for a rigid matrix: takes off the translation, then rotates by the transpose. */
void InverseXformVec(f32 *m, f32 *v, f32 *out) {
    f32 x = v[0] - m[12];
    f32 y = v[1] - m[13];
    f32 z = v[2] - m[14];
    f32 ox = m[2] * z + (m[0] * x + m[1] * y);
    f32 oy = m[6] * z + (m[4] * x + m[5] * y);
    f32 oz = m[10] * z + (m[8] * x + m[9] * y);

    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
}

/* out = v * m, for a direction: rotation only. */
void XformVecOrientation(f32 *m, f32 *v, f32 *out) {
    f32 x = v[0];
    f32 y = v[1];
    f32 z = v[2];
    f32 ox = m[8] * z + (m[0] * x + m[4] * y);
    f32 oy = m[9] * z + (m[1] * x + m[5] * y);
    f32 oz = m[10] * z + (m[2] * x + m[6] * y);

    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
}

void InverseXformVecOrientation(f32 *m, f32 *v, f32 *out) {
    f32 x = v[0];
    f32 y = v[1];
    f32 z = v[2];
    f32 ox = m[2] * z + (m[0] * x + m[1] * y);
    f32 oy = m[6] * z + (m[4] * x + m[5] * y);
    f32 oz = m[10] * z + (m[8] * x + m[9] * y);

    out[0] = ox;
    out[1] = oy;
    out[2] = oz;
}

/* out = a * b over the top three rows; out's last row gets whatever was on the stack. */
void MultiplySubMatrix(f32 *a, f32 *b, f32 *out) {
    f32 result[16];

    result[0] = b[0] * a[0] + b[4] * a[1] + b[8] * a[2];
    result[1] = b[1] * a[0] + b[5] * a[1] + b[9] * a[2];
    result[2] = b[2] * a[0] + b[6] * a[1] + b[10] * a[2];
    result[3] = b[3] * a[0] + b[7] * a[1] + b[11] * a[2];
    result[4] = b[0] * a[4] + b[4] * a[5] + b[8] * a[6];
    result[5] = b[1] * a[4] + b[5] * a[5] + b[9] * a[6];
    result[6] = b[2] * a[4] + b[6] * a[5] + b[10] * a[6];
    result[7] = b[3] * a[4] + b[7] * a[5] + b[11] * a[6];
    result[8] = b[0] * a[8] + b[4] * a[9] + b[8] * a[10];
    result[9] = b[1] * a[8] + b[5] * a[9] + b[9] * a[10];
    result[10] = b[2] * a[8] + b[6] * a[9] + b[10] * a[10];
    result[11] = b[3] * a[8] + b[7] * a[9] + b[11] * a[10];
    memcpy(out, result, sizeof(result));
}

/* out = a * b for affine matrices: the last column is set to (0, 0, 0, 1). */
void MultiplyMatrix(f32 *a, f32 *b, f32 *out) {
    f32 zero = 0.0f;

    out[0] = b[8] * a[2] + (b[0] * a[0] + b[4] * a[1]);
    out[1] = b[9] * a[2] + (b[1] * a[0] + b[5] * a[1]);
    out[2] = b[10] * a[2] + (b[2] * a[0] + b[6] * a[1]);
    out[3] = zero;
    out[4] = b[8] * a[6] + (b[0] * a[4] + b[4] * a[5]);
    out[5] = b[9] * a[6] + (b[1] * a[4] + b[5] * a[5]);
    out[6] = b[10] * a[6] + (b[2] * a[4] + b[6] * a[5]);
    out[7] = zero;
    out[8] = b[8] * a[10] + (b[0] * a[8] + b[4] * a[9]);
    out[9] = b[9] * a[10] + (b[1] * a[8] + b[5] * a[9]);
    out[10] = b[10] * a[10] + (b[2] * a[8] + b[6] * a[9]);
    out[11] = zero;
    out[12] = b[12] + (b[8] * a[14] + (b[0] * a[12] + b[4] * a[13]));
    out[13] = b[13] + (b[9] * a[14] + (b[1] * a[12] + b[5] * a[13]));
    out[14] = b[14] + (b[10] * a[14] + (b[2] * a[12] + b[6] * a[13]));
    out[15] = 1.0f;
}

/* Builds a rotation matrix from angles in radians: roll about Z first, then pitch about X,
   then yaw about Y. The translation row is cleared. */
void SetOrientation(f32 *m, f32 yaw, f32 pitch, f32 roll) {
    f32 c;
    f32 s;
    f32 t;

    m[9] = 0.0f;
    m[8] = 0.0f;
    m[6] = 0.0f;
    m[4] = 0.0f;
    m[2] = 0.0f;
    m[1] = 0.0f;
    m[0] = m[5] = m[10] = 1.0f;
    m[11] = 0.0f;
    m[7] = 0.0f;
    m[3] = 0.0f;
    m[15] = 1.0f;
    if (0.0f != roll) {
        c = cos(roll);
        s = sin(roll);
        t = m[0];
        m[0] = c * t - s * m[1];
        m[1] = c * m[1] + s * t;
        t = m[4];
        m[4] = c * t - s * m[5];
        m[5] = c * m[5] + s * t;
        t = m[8];
        m[8] = c * t - s * m[9];
        m[9] = c * m[9] + s * t;
    }
    if (0.0f != pitch) {
        c = cos(pitch);
        s = sin(pitch);
        t = m[1];
        m[1] = c * t - s * m[2];
        m[2] = c * m[2] + s * t;
        t = m[5];
        m[5] = c * t - s * m[6];
        m[6] = c * m[6] + s * t;
        t = m[9];
        m[9] = c * t - s * m[10];
        m[10] = c * m[10] + s * t;
    }
    if (0.0f != yaw) {
        c = cos(yaw);
        s = sin(yaw);
        t = m[0];
        m[0] = c * t + s * m[2];
        m[2] = -s * t + c * m[2];
        t = m[4];
        m[4] = c * t + s * m[6];
        m[6] = -s * t + c * m[6];
        t = m[8];
        m[8] = c * t + s * m[10];
        m[10] = -s * t + c * m[10];
    }
}

/* Transposes the 3x3 rotation part in place. */
void TransposeSubMatrix(f32 *m) {
    f32 t;

    t = m[1];
    m[1] = m[4];
    m[4] = t;
    t = m[2];
    m[2] = m[8];
    m[8] = t;
    t = m[6];
    m[6] = m[9];
    m[9] = t;
}

/* Nonzero if a and b are less than epsilon apart. */
u32 FloatsEqual(f32 a, f32 b, f32 epsilon) {
    f32 diff = a - b;
    f32 minusOne = -1.0f;

    if (diff < 0.0f) {
        diff = diff * minusOne;
    }
    return diff < epsilon;
}

/* The quaternion for a turn of angle radians about the unit vector axis. */
void GenerateQuaternion(void *axisArg, void *quatArg, f32 angle) {
    f32 *axis = axisArg;
    f32 *quat = quatArg;
    f32 zero;
    f32 half = 0.5f;
    f32 sinHalf;
    f32 halfAngle;

    zero = 0.0f;
    if (angle != zero) {
        halfAngle = angle * half;
        quat[3] = cos(halfAngle);
        sinHalf = sin(halfAngle);
        quat[0] = axis[0] * sinHalf;
        quat[1] = axis[1] * sinHalf;
        quat[2] = axis[2] * sinHalf;
    } else {
        quat[3] = 1.0f;
        quat[2] = zero;
        quat[1] = zero;
        quat[0] = zero;
    }
}

/* The inverse of GenerateQuaternion: splits quat into a unit axis and an angle in radians.
   With no rotation the axis is X. */
void GenerateSpinAngleFromQuaternion(f32 *quat, f32 *axis, f32 *angle) {
    f32 sinHalf;
    f32 zero;

    *angle = acos(quat[3]);
    sinHalf = sin(*angle);
    zero = 0.0f;
    if (zero == sinHalf) {
        axis[0] = 1.0f;
        axis[1] = zero;
        axis[2] = zero;
        return;
    }
    axis[0] = quat[0] / sinHalf;
    axis[1] = quat[1] / sinHalf;
    axis[2] = quat[2] / sinHalf;
    *angle *= 2.0f;
}

/* out = a * b */
void QuaternionMult(f32 *a, f32 *b, f32 *out) {
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    out[0] = a[0] * b[3] + (a[3] * b[0] + (a[1] * b[2] - a[2] * b[1]));
    out[1] = a[1] * b[3] + (a[3] * b[1] + (a[2] * b[0] - a[0] * b[2]));
    out[2] = a[2] * b[3] + (a[3] * b[2] + (a[0] * b[1] - a[1] * b[0]));
}

/* QuaternionMult and GenerateQuaternion as inlines for GenerateQuaternionXYZ. Calling the real
   functions there does not match: they are built with dont_inline on, so they stay calls. */
static inline void QuaternionMultInline(f32 *a, f32 *b, f32 *out) {
    out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    out[0] = a[0] * b[3] + (a[3] * b[0] + (a[1] * b[2] - a[2] * b[1]));
    out[1] = a[1] * b[3] + (a[3] * b[1] + (a[2] * b[0] - a[0] * b[2]));
    out[2] = a[2] * b[3] + (a[3] * b[2] + (a[0] * b[1] - a[1] * b[0]));
}

static inline void AxisAngleQuaternion(f32 *q, f32 x, f32 y, f32 z, f32 angle) {  /* (x, y, z) a unit axis */
    f32 zero;
    f32 half = 0.5f;
    f32 s;
    f32 halfAngle;

    zero = 0.0f;
    if (angle != zero) {
        halfAngle = angle * half;
        q[3] = cos(halfAngle);
        s = sin(halfAngle);
        q[0] = x * s;
        q[1] = y * s;
        q[2] = z * s;
    } else {
        q[3] = 1.0f;
        q[2] = zero;
        q[1] = zero;
        q[0] = zero;
    }
}

/* The quaternion for Euler angles in radians: the turn about Z, then X, then Y. */
void GenerateQuaternionXYZ(f32 *euler, f32 *out) {
    f32 acc[4] = {0.0f, 0.0f, 0.0f, 1.0f};  /* no rotation */
    f32 q[4];

    AxisAngleQuaternion(q, 0.0f, 0.0f, 1.0f, euler[2]);
    QuaternionMultInline(q, acc, out);
    memcpy(acc, out, sizeof(acc));
    AxisAngleQuaternion(q, 1.0f, 0.0f, 0.0f, euler[0]);
    QuaternionMultInline(q, acc, out);
    memcpy(acc, out, sizeof(acc));
    AxisAngleQuaternion(q, 0.0f, 1.0f, 0.0f, euler[1]);
    QuaternionMultInline(q, acc, out);
}

/* The rotation matrix for a quaternion, which need not be unit length. */
void QuaternionToSubMatrix(void *quatArg, void *matrixArg) {
    f32 *q = quatArg;
    f32 *m = matrixArg;
    f32 ww;
    f32 xx;
    f32 yy;
    f32 zz;
    f32 s;

    xx = q[0] * q[0];
    yy = q[1] * q[1];
    zz = q[2] * q[2];
    ww = q[3] * q[3];
    s = 1.0f / (ww + (zz + (xx + yy)));
    m[0] = s * (ww + xx - yy - zz);
    m[5] = s * (yy + (ww - xx) - zz);
    m[10] = s * (zz + (ww - xx - yy));
    s *= 2.0f;
    m[1] = s * (q[0] * q[1] + q[3] * q[2]);
    m[2] = s * (q[0] * q[2] - q[3] * q[1]);
    m[4] = s * (q[0] * q[1] - q[3] * q[2]);
    m[6] = s * (q[1] * q[2] + q[3] * q[0]);
    m[8] = s * (q[0] * q[2] + q[3] * q[1]);
    m[9] = s * (q[1] * q[2] - q[3] * q[0]);
    m[11] = 0.0f;
    m[7] = 0.0f;
    m[3] = 0.0f;
    m[15] = 1.0f;
}

/* The quaternion for the rotation part of a matrix. Near a half turn, where w goes to 0, the
   axis is taken unscaled with a tiny w. */
void SubMatrixToQuaternion(f32 *m, f32 *q) {
    f32 cosAngle = 0.5f * (m[10] + (m[0] + m[5]) - 1.0f);

    if (cosAngle <= -0.99999f) {
        q[3] = 1e-13f;
        q[0] = m[6] - m[9];
        q[1] = m[8] - m[2];
        q[2] = m[1] - m[4];
    } else {
        f32 wSq = 0.5f * (1.0f + cosAngle);
        f64 zero = 0.0;
        f64 w;
        f32 scale;

        /* w = sqrt(wSq), the Sqrt above written in place */
        if (wSq > zero) {
            f64 three = 3.0;
            f64 half = 0.5;
            w = __frsqrte(wSq);
            w = half * w * -(wSq * (w * w) - three);
            w = half * w * -(wSq * (w * w) - three);
            w = half * w * -(wSq * (w * w) - three);
            w = half * w * -(wSq * (w * w) - three);
            w = wSq * w;
        } else if (zero == wSq) {
            w = zero;
        } else if (wSq != zero) {
            w = *__float_nan;
        } else {
            w = *__float_huge;
        }
        q[3] = w;
        scale = 1.0f / (4.0f * q[3]);
        q[0] = scale * (m[6] - m[9]);
        q[1] = scale * (m[8] - m[2]);
        q[2] = scale * (m[1] - m[4]);
    }
}

/* Replaces v by its component along the unit vector dir. */
void GetComponentOfVector(f32 *dir, f32 *v) {
    f32 along = PSVECDotProduct(dir, v);

    v[0] = along * dir[0];
    v[1] = along * dir[1];
    v[2] = along * dir[2];
}

/* Removes from v its component along the unit vector normal. */
void ProjectVectorToNormal(f32 *normal, f32 *v) {
    f32 scale = -PSVECDotProduct(normal, v);

    v[0] = scale * normal[0] + v[0];
    v[1] = scale * normal[1] + v[1];
    v[2] = scale * normal[2] + v[2];
}

/* The cosine of the angle at b between a and c: 1 or -1 when the three points are on a line. */
f32 LinearPointTest(f32 *a, f32 *b, f32 *c) {
    f32 toA[3] __attribute__((aligned(16)));
    f32 toC[3] __attribute__((aligned(16)));
    f32 dot;
    f32 lenA;
    f32 lenC;
    f32 zero = 0.0f;

    PSVECSubtract(a, b, toA);
    PSVECSubtract(c, b, toC);
    dot = PSVECDotProduct(toA, toC);
    /* MagnitudeVector, written in place */
    if (toA[0] != (lenA = zero) || toA[1] != lenA || toA[2] != lenA) {
        lenA = PSVECMag(toA);
    }
    if (toC[0] != zero || toC[1] != zero || toC[2] != zero) {
        lenC = PSVECMag(toC);
    } else {
        lenC = zero;
    }
    return dot / (lenA * lenC);
}

/* Nonzero if the segment from a to b touches the sphere: either end inside it, or the
   nearest point of the line between the ends and inside it. */
s8 SegmentVsSphere(f32 *center, f32 *a, f32 *b, f32 radius) {
    f32 dir[3] __attribute__((aligned(16)));
    f32 aToCenter[3] __attribute__((aligned(16)));
    f32 backDir[3] __attribute__((aligned(16)));
    f32 bToCenter[3] __attribute__((aligned(16)));
    f32 cross[3] __attribute__((aligned(16)));
    f32 radiusSq = radius * radius;

    PSVECSubtract(center, a, aToCenter);
    if (aToCenter[0] * aToCenter[0] + aToCenter[1] * aToCenter[1] + aToCenter[2] * aToCenter[2] < radiusSq) {
        return 1;
    }
    if (PSVECSquareDistance(center, b) < radiusSq) {
        return 1;
    }

    /* the center must be level with the segment, not beyond either end */
    PSVECSubtract(b, a, dir);
    if (PSVECDotProduct(dir, aToCenter) < 0.0f) {
        return 0;
    }
    backDir[0] = -dir[0];
    backDir[1] = -dir[1];
    backDir[2] = -dir[2];
    PSVECSubtract(center, b, bToCenter);
    if (PSVECDotProduct(backDir, bToCenter) < 0.0f) {
        return 0;
    }

    /* distance from the line squared = |dir x aToCenter|^2 / |dir|^2 */
    PSVECCrossProduct(dir, aToCenter, cross);
    if (cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2] <
        radiusSq * (dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2])) {
        return 1;
    }
    return 0;
}

/* Grows the bounds [min, max] to take in point. */
void MinMaxVec(f32 *min, f32 *max, f32 *point) {
    if (min[0] > point[0]) min[0] = point[0];
    if (min[1] > point[1]) min[1] = point[1];
    if (min[2] > point[2]) min[2] = point[2];
    if (min[3] > point[3]) min[3] = point[3];
    if (max[0] < point[0]) max[0] = point[0];
    if (max[1] < point[1]) max[1] = point[1];
    if (max[2] < point[2]) max[2] = point[2];
    if (max[3] < point[3]) max[3] = point[3];
}

/* The original called Distance_Plane with no prototype in scope, so it took the result as an
   int and converted that to float. The cast keeps that. */
typedef s32 (*IntDistancePlane)(f32 *plane, f32 *point);

/* Four Distance_Plane results, for the four planes (f32[4] each) in planes. */
void Distance_Plane_4(f32 *planes, f32 *point, f32 *out) {
    out[0] = ((IntDistancePlane)Distance_Plane)(planes, point);
    out[1] = ((IntDistancePlane)Distance_Plane)(planes + 4, point);
    out[2] = ((IntDistancePlane)Distance_Plane)(planes + 8, point);
    out[3] = ((IntDistancePlane)Distance_Plane)(planes + 12, point);
}

/* Scales row i of m by scale[i]. */
void ScaleMatrix(f32 *m, f32 *scale) {
    m[0] *= scale[0];
    m[1] *= scale[0];
    m[2] *= scale[0];
    m[3] *= scale[0];
    m[4] *= scale[1];
    m[5] *= scale[1];
    m[6] *= scale[1];
    m[7] *= scale[1];
    m[8] *= scale[2];
    m[9] *= scale[2];
    m[10] *= scale[2];
    m[11] *= scale[2];
    m[12] *= scale[3];
    m[13] *= scale[3];
    m[14] *= scale[3];
    m[15] *= scale[3];
}
