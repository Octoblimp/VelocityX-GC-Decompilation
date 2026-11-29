/* MSL C (fdlibm): atan (s_atan.c in the original library). */

#include "common.h"

/* atanhi[4], atanlo[4] and aT[11] laid out consecutively; the code reaches all three through one base. */
static const f64 atanhi[] = {
    /* atanhi */
    4.63647609000806093515e-01, /* atan(0.5)hi 0x3FDDAC67, 0x0561BB4F */
    7.85398163397448278999e-01, /* atan(1.0)hi 0x3FE921FB, 0x54442D18 */
    9.82793723247329054082e-01, /* atan(1.5)hi 0x3FEF730B, 0xD281F69B */
    1.57079632679489655800e+00, /* atan(inf)hi 0x3FF921FB, 0x54442D18 */
    /* atanlo */
    2.26987774529616870924e-17, /* atan(0.5)lo 0x3C7A2B7F, 0x222F65E2 */
    3.06161699786838301793e-17, /* atan(1.0)lo 0x3C81A626, 0x33145C07 */
    1.39033110312309984516e-17, /* atan(1.5)lo 0x3C700788, 0x7AF0CBBD */
    6.12323399573676603587e-17, /* atan(inf)lo 0x3C91A626, 0x33145C07 */
    /* aT */
    3.33333333333329318027e-01,  /* 0x3FD55555, 0x5555550D */
    -1.99999999998764832476e-01, /* 0xBFC99999, 0x9998EBC4 */
    1.42857142725034663711e-01,  /* 0x3FC24924, 0x920083FF */
    -1.11111104054623557880e-01, /* 0xBFBC71C6, 0xFE231671 */
    9.09088713343650656196e-02,  /* 0x3FB745CD, 0xC54C206E */
    -7.69187620504482999495e-02, /* 0xBFB3B0F2, 0xAF749A6D */
    6.66107313738753120669e-02,  /* 0x3FB10D66, 0xA0D03D51 */
    -5.83357013379057348645e-02, /* 0xBFADDE2D, 0x52DEFD9A */
    4.97687799461593236017e-02,  /* 0x3FA97B4B, 0x24760DEB */
    -3.65315727442169155270e-02, /* 0xBFA2B444, 0x2C6A6C2F */
    1.62858201153657823623e-02,  /* 0x3F90AD3A, 0xE322DA11 */
};

static const f64 one = 1.0, huge = 1.0e300;
/* fdlibm atan(): argument reduction to [0, 7/16] using atan(x) = atan(c) + atan((x-c)/(1+cx)),
   then an odd polynomial. `tbl` holds atanhi[4], atanlo[4], aT[11] consecutively. */
f64 atan(f64 x) {
    f64 w, s1, s2, z;
    s32 ix, hx, id;
    const f64 *tbl = atanhi;

    hx = *(s32 *)&x;
    ix = hx & 0x7fffffff;
    if (ix >= 0x44100000) {
        /* |x| >= 2^66: NaN, or +-pi/2 */
        if (ix > 0x7ff00000 || (ix == 0x7ff00000 && *((s32 *)&x + 1) != 0)) {
            return x + x;
        }
        if (hx > 0) {
            return tbl[3] + tbl[7];
        } else {
            return -tbl[3] - tbl[7];
        }
    } else {
        f64 absX = x;
        if (ix < 0x3fdc0000) {
            /* |x| < 7/16 */
            if (ix < 0x3e200000) {
                /* |x| < 2^-29: atan(x) ~ x */
                if (huge + absX > one) {
                    return absX;
                }
            }
            id = -1;
        } else {
            absX = __fabs(absX);
            x = absX;
            if (ix < 0x3ff30000) {
                if (ix < 0x3fe60000) {
                    id = 0;
                    x = (2.0 * absX - one) / (2.0 + absX);
                } else {
                    id = 1;
                    x = (absX - one) / (one + absX);
                }
            } else {
                if (ix < 0x40038000) {
                    id = 2;
                    x = (absX - 1.5) / (one + 1.5 * absX);
                } else {
                    id = 3;
                    x = -1.0 / absX;
                }
            }
        }
    }
    z = x * x;
    w = z * z;
    s1 = z * (tbl[8] + w * (tbl[10] + w * (tbl[12] + w * (tbl[14] + w * (tbl[16] + w * tbl[18])))));
    s2 = w * (tbl[9] + w * (tbl[11] + w * (tbl[13] + w * (tbl[15] + w * tbl[17]))));
    if (id < 0) {
        return x - x * (s1 + s2);
    } else {
        const f64 *entry = &tbl[id];
        z = entry[0] - ((x * (s1 + s2) - entry[4]) - x);
        return (hx < 0) ? -z : z;
    }
}
