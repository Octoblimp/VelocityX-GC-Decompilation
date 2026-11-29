/* MSL C: decimal conversion of doubles for printf (ansi_fp.c in the original library). */

#include "common.h"

typedef struct Num2DecFmt {
    u8 pad0[2];
    s16 prec;
} Num2DecFmt;

typedef struct Num2Dec {
    u8 pad0[2];
    s16 exp;
    u8 len;
    u8 digits[1];
} Num2Dec;

typedef struct Decimal {
    u8 pad[0x2a];
} Decimal;

/* Digit strings for the powers of two in __two_exp. */
extern s8 __two_exp_digits[];

static void __num2dec_internal(); /* called with a Num2Dec, defined below */
static inline s32 __fpclassifyd(f64 x) {
    switch (*(s32 *)&x & 0x7FF00000) {
    case 0x7FF00000:
        if ((*(s32 *)&x & 0xFFFFF) || (*((s32 *)&x + 1) != 0)) return 1;
        return 2;
    case 0:
        if ((*(s32 *)&x & 0xFFFFF) || (*((s32 *)&x + 1) != 0)) return 5;
        return 3;
    default:
        return 4;
    }
}
struct Decimal;
static void __two_exp(struct Decimal *x, s16 n);
static void __ull2dec();
static s32 __count_trailing_zerol(u32 x);
s64 __cvt_dbl_usll(f64);
static inline s32 __mantissa_trailing_zeros(f64 m) {
    if (((u32 *)&m)[1] != 0) {
        return __count_trailing_zerol(((u32 *)&m)[1]);
    }
    return __count_trailing_zerol(((u32 *)&m)[0] | 0x100000) + 32;
}
f64 frexp(f64 x, s32 *e);
f64 modf(f64 x, f64 *iptr);
f64 ldexp(f64, s32);
static void __str2dec(u8 *, s8 *, s16);
static void __timesdec(void *, void *, void *);


void __num2dec(Num2DecFmt *fmt, f64 x, Num2Dec *num) {
    s32 prec;
    s32 r;
    s32 i;
    u8 *d;
    u8 *p;
    u8 *end;

    __num2dec_internal(num, x);
    if (num->digits[0] > 9) {
        return;
    }
    prec = fmt->prec;
    if (prec > 36) {
        prec = 36;
    }
    if ((s16)prec > 0 && prec < num->len) {
        d = (u8 *)num + prec;
        if (d[5] > 5) {
            r = 1;
        } else if (d[5] < 5) {
            r = -1;
        } else {
            p = d + 6;
            end = (u8 *)num + num->len + 5;
            for (; p < end; p++) {
                if (*p != 0) {
                    r = 1;
                    goto done;
                }
            }
            if (d[4] & 1) {
                r = 1;
            } else {
                r = -1;
            }
        }
done:
        num->len = prec;
        if (r >= 0) {
            p = num->digits + prec - 1;
            for (;;) {
                if (*p < 9) {
                    *p += 1;
                    break;
                } else if (p == num->digits) {
                    *p = 1;
                    num->exp++;
                    break;
                } else {
                    *p = 0;
                    p--;
                }
            }
        }
    }
    for (; num->len < prec; ) {
        num->digits[num->len] = 0;
        num->len++;
    }
    num->exp -= num->len - 1;
    for (i = 0; i < num->len; i++) {
        num->digits[i] += '0';
    }
}

static void __num2dec_internal(Num2Dec *d, f64 x) {
    s32 exp;
    Decimal num, pow2;
    f64 ip;
    s16 n;
    s8 sign = (*(u32 *)&x) >> 31;
    f64 m;
    if (x == 0.0) {
        *(s8 *)d = sign; d->exp = 0; d->len = 1; d->digits[0] = 0;
        return;
    }
    if (__fpclassifyd(x) <= 2) {
        *(s8 *)d = sign; d->exp = 0; d->len = 1;
        d->digits[0] = (__fpclassifyd(x) == 1) ? 'N' : 'I';
        return;
    }
    if (sign) x = -x;
    m = frexp(x, &exp);
    n = 53 - __mantissa_trailing_zeros(m);
    exp -= n;
    __two_exp(&pow2, exp);
    modf(ldexp(m, n), &ip);
    __ull2dec((u8 *)&num, __cvt_dbl_usll(ip));
    __timesdec(d, &num, &pow2);
    *(s8 *)d = sign;
}

/* Computes 2^n as a Decimal: small exponents come from a table of decimal
   digit strings, others by recursive squaring (x = 2^(n/2) squared, times 2 or 1/2 if odd). */
static void __two_exp(struct Decimal *result, s16 n) {
 Decimal square;
 Decimal prev;
 switch(n) {
case -64: __str2dec((u8 *)result,__two_exp_digits+37,-20); break;
case -53: __str2dec((u8 *)result,__two_exp_digits+83,-16); break;
case -32: __str2dec((u8 *)result,__two_exp_digits+122,-10); break;
case -16: __str2dec((u8 *)result,__two_exp_digits+146,-5); break;
case -8: __str2dec((u8 *)result,__two_exp_digits+159,-3); break;
case -7: __str2dec((u8 *)result,__two_exp_digits+166,-3); break;
case -6: __str2dec((u8 *)result,__two_exp_digits+172,-2); break;
case -5: __str2dec((u8 *)result,__two_exp_digits+178,-2); break;
case -4: __str2dec((u8 *)result,__two_exp_digits+183,-2); break;
case -3: __str2dec((u8 *)result,__two_exp_digits+187,-1); break;
case -2: __str2dec((u8 *)result,__two_exp_digits+191,-1); break;
case -1: __str2dec((u8 *)result,__two_exp_digits+194,-1); break;
case 0: __str2dec((u8 *)result,__two_exp_digits+196,0); break;
case 1: __str2dec((u8 *)result,__two_exp_digits+198,0); break;
case 2: __str2dec((u8 *)result,__two_exp_digits+200,0); break;
case 3: __str2dec((u8 *)result,__two_exp_digits+202,0); break;
case 4: __str2dec((u8 *)result,__two_exp_digits+204,1); break;
case 5: __str2dec((u8 *)result,__two_exp_digits+207,1); break;
case 6: __str2dec((u8 *)result,__two_exp_digits+210,1); break;
case 7: __str2dec((u8 *)result,__two_exp_digits+213,2); break;
case 8: __str2dec((u8 *)result,__two_exp_digits+217,2); break;
default:
 __two_exp(&square,n/2);
 __timesdec(result,&square,&square);
 if(n&1) { prev=*result;
  if(0<n) { Decimal two; __str2dec((u8 *)&two,__two_exp_digits+0xc6,0); __timesdec(result,&prev,&two); }
  else { Decimal half; __str2dec((u8 *)&half,__two_exp_digits+0xc2,-1); __timesdec(result,&prev,&half); }
 } break;
 }
}

/* MSL floating-point decimal representation (sign, exponent, and digit string). */
typedef struct decimal {
    char sgn;
    char unused;
    s16 exp;
    struct {
        u8 length;
        u8 text[36];
        u8 unused;
    } sig;
} decimal;

// Parses a NUL-terminated digit string into an MSL decimal record (sign, exponent, digits),
// then rounds the last kept digit half-to-even on the first dropped digit.
static void __str2dec(u8 *dec, s8 *str, s16 exponent) {
    decimal *d;
    s8 *src;
    s8 *scan;
    u8 *digits;
    s32 n;
    s32 ndigits;
    u8 digit;
    s8 ch;

    d = (decimal *)dec;
    src = str;
    d->exp = exponent;
    d->sgn = 0;
    n = 0;
    while (n < 0x24 && *src != 0) {
        d->sig.text[n++] = *src++ - 0x30;
    }
    d->sig.length = n;
    ch = *src;
    if (ch == 0) {
        return;
    }
    if (ch < 5) {
        return;
    }
    scan = src + 1;
    while (*scan != 0) {
        if (*scan != '0') {
            goto round;
        }
        scan++;
    }
    if (!(d->sig.text[n - 1] & 1)) {
        return;
    }
round:
    ndigits = d->sig.length;
    digits = d->sig.text;
    scan = (s8 *)digits + ndigits - 1;
    while (1) {
        digit = *scan;
        if (digit < 9) {
            *scan = digit + 1;
            return;
        }
        if (scan == (s8 *)digits) {
            *scan = 1;
            d->exp = d->exp + 1;
            return;
        }
        *scan = 0;
        scan--;
    }
}

static void __timesdec(void *out, void *a, void *b) {
    u8 *o=out,*x=a,*y=b;
    u8 tmp[0x48];
    u32 carry=0;
    s32 n=x[4]+y[4]-1, start, yr, count, i, j;
    u8 *p=tmp+n+1,*limit=p;
    o[0]=0;
    while(n>0) {
        yr=y[4]-1;
        start=n-yr-1;
        if(start<0) { start=0; yr=n-1; }
        count=yr+1;
        i=x[4]-start;
        if(count>i) count=i;
        if(count>0) {
            u8 *px=x+start+5,*py=y+yr+5;
            do {
                carry+=*px++ * *py--;
            } while(--count);
        }
        n--;
        *--p=(u8)(carry%10);
        carry/=10;
    }
    *(s16*)(o+2)=*(s16*)(x+2)+*(s16*)(y+2);
    if(carry) { *--p=(u8)carry; ++*(s16*)(o+2); }
    i=0;
    while(i<36 && p<limit) { o[i+5]=*p++; ++i; }
    o[4]=i;
    if(p<limit && *p>=5) {
        if(*p==5) {
            u8 *q=p+1;
            while(q<limit && *q==0) ++q;
            if(q==limit && !(p[-1]&1)) return;
        }
        j=i-1;
        do {
            if(o[j+5]<9) { ++o[j+5]; break; }
            o[j+5]=0;
            if(j==0) { o[5]=1; ++*(s16*)(o+2); break; }
            --j;
        } while(1);
    }
}

/* Convert an unsigned 64-bit integer to an MSL decimal representation. */
static void __ull2dec(decimal *result, u64 value) {
    result->sgn = 0;
    if (value == 0) {
        result->exp = 0;
        result->sig.length = 1;
        result->sig.text[0] = 0;
        return;
    }
    result->sig.length = 0;
    for (; value != 0; value /= 10) {
        result->sig.text[result->sig.length++] = value % 10;
    }
    {
        u8 *left = result->sig.text;
        u8 *right = result->sig.text + result->sig.length;
        while (left < --right) {
            u8 tmp = *left;
            *left = *right;
            *right = tmp;
            left++;
        }
    }
    result->exp = result->sig.length - 1;
}

/* Counts trailing zero bits of a 32-bit value by binary search (MSL runtime). */
static s32 __count_trailing_zerol(u32 value)
{
    s32 bitsLeft = 0x20;
    s32 count = 0;
    s32 half = 0x10;
    s32 shift = 0x10;
    u32 mask = 0xFFFF;
    u32 x = value;

    while (bitsLeft != 0) {
        if (!(x & mask)) {
            count += shift;
            x = x >> shift;
            bitsLeft -= shift;
        } else if (mask == 1) {
            break;
        }
        if (half > 1) {
            s32 sign = (u32)half >> 31;
            half = (sign + half) >> 1;
        }
        if (mask > 1) {
            mask = mask >> half;
            shift -= half;
        }
    }
    return count;
}
