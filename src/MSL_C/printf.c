/* MSL C: sprintf, printf and the formatter helpers (printf.c in the original library).
 * double2hex and the real __pformatter body are not decompiled yet. */

#include "common.h"
#include "stdarg.h"

extern u8 __ctype_map[];
void *__va_arg(void *, s32);
typedef struct MSLFile {
    u32 handle;
    struct {
        u32 open_mode : 2;
        u32 io_mode : 3;
        u32 buffer_mode : 2;
        u32 file_kind : 3;
        u32 file_orientation : 2;
        u32 binary_io : 1;
    } mode;
    struct {
        u8 io_state : 3;
        u8 free_buffer : 1;
        u8 eof;
        u8 error;
    } state;
    u8 pad0B[0x18 - 0xB];
    u32 position;
    u8 pad1C[0x28 - 0x1C];
    u32 buffer_len;
} MSLFile;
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
typedef struct LLFmt {
    u8 mode;
    u8 sign;
    u8 pad2;
    u8 alt;
    u8 pad4;
    u8 conv;
    u8 pad6[2];
    s32 field_width;
    s32 width;
} LLFmt;
s32 sprintf(char *, const char *, ...);
void *memcpy();
extern char __files[];
void __num2dec(Num2DecFmt *fmt, Num2Dec *num);

#pragma use_lmw_stmw on
s32 __StringWrite(void *, void *, s32);
/* Formats into dst (NUL-terminated) and returns the number of characters written. */
long sprintf(char *dst, const char *format, ...) {
    unsigned long args[3];
    unsigned long writer[3];
    long result;

    __builtin_va_info(args);
    writer[0] = (unsigned long)dst;
    writer[1] = 0xffffffff;
    writer[2] = 0;
    result = __pformatter(__StringWrite, writer, format, args);
    if (dst) {
        unsigned long count = 0xfffffffe;
        if ((unsigned long)result < 0xffffffff) count = result;
        dst[count] = 0;
    }
    return result;
}

static int __pformatter(void *, void *, const char *, void *);
int fwide(MSLFile *, int);
int __FileWrite(void *, void *, int);
/* MSL vprintf: formats to stdout (the third entry of __files) using va_list `args`; returns -1 if stdout can't be set to narrow orientation. */
int vprintf(const char *format, void *args) {
    void *stdout_file = &__files[0x50];
    if (fwide(stdout_file, -1) >= 0) {
        return -1;
    }
    return __pformatter(__FileWrite, stdout_file, format, args);
}

int printf(const char *format, ...) {
 unsigned long argument_info[3];
 void *standard_output = &__files[0x50];
 /* Format output to the standard output stream. */
 if (fwide(standard_output, -1) >= 0) return -1;
 __builtin_va_info(argument_info);
 return __pformatter(__FileWrite, standard_output, format, argument_info);
}

typedef struct StringWriteCtx {
    s32 buffer;
    u32 capacity;
    s32 pos;
} StringWriteCtx;

/* MSL string-stream write callback: appends up to count bytes from src to the buffer, truncating at its capacity. Always returns 1. */
s32 __StringWrite(void *stream, void *src, s32 count) {
    StringWriteCtx *ctx = (StringWriteCtx *)stream;
    s32 n;
    s32 pos = ctx->pos;
    u32 max = ctx->capacity;
    n = max - pos;
    if ((u32)(pos + count) <= max) {
        n = count;
    }
    memcpy((void *)(ctx->buffer + pos), src, n);
    ctx->pos += n;
    return 1;
}

/* Writes count bytes from buf to file; returns the file on a complete write, 0 on a short write. */
int __FileWrite(void *file, void *buf, int count) {
    extern unsigned int fwrite(void *, int, int, void *);
    if ((unsigned int)count == fwrite(buf, 1, count, file)) {
        return (int)file;
    }
    return 0;
}

static int __pformatter(void *WriteProc, void *WriteProcArg, const char *format_str, void *arg) {
    int n;

    n = 0;
    while (*format_str != 0) {
        if (*format_str == 0x25) {
            format_str += 1;
        }
        format_str += 1;
        n += 1;
    }
    return n;
}

static void round_decimal(u8 *, s32);
static char *long2str(s32 value, char *end, LLFmt *fmt);
char *strcpy(char *, const char *);
static char *float2str(char *buff, LLFmt *format, f64 num) {
    struct {
        s8 style;
        u8 pad9;
        s16 digits;
        s8 sign;
        u8 padD;
        s16 exp;
        u8 sig_length;
        u8 sig_text[36];
    } d;
    char *p;
    char *q;
    s32 n;
    s32 cnt;
    s32 i;
    s32 w;
    s32 v;
    s32 frac;
    s32 ipart;
    u8 sgn;

    if (format->width > 0x1FD) {
        return NULL;
    }
    d.style = 0;
    d.digits = 0x20;
    __num2dec((void *) &d.style, (void *) &d.sign);
    q = (char *)d.sig_text + d.sig_length;
    while (d.sig_length > 1 && *--q == '0') {
        d.sig_length -= 1;
        d.exp += 1;
    }
    switch (d.sig_text[0]) {
    case '0':
        d.exp = 0;
        break;
    case 'I':
        if (num < 0.0) {
            p = buff - 5;
            if (__ctype_map[format->conv] & 0x80) {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 1);
            } else {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 6);
            }
        } else {
            p = buff - 4;
            if (__ctype_map[format->conv] & 0x80) {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0xB);
            } else {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0xF);
            }
        }
        return p;
    case 'N':
        if (d.sign != 0) {
            p = buff - 5;
            if (__ctype_map[format->conv] & 0x80) {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0x13);
            } else {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0x18);
            }
        } else {
            p = buff - 4;
            if (__ctype_map[format->conv] & 0x80) {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0x1D);
            } else {
                strcpy(p, "\0-INF\0-inf\0INF\0inf\0-NAN\0-nan\0NAN\0nan" + 0x21);
            }
        }
        return p;
    }
    p = buff - 1;
    d.exp = (d.sig_length + d.exp) - 1;
    buff[-1] = 0;
    switch (format->conv) {
    case 'g':
    case 'G':
        if (d.sig_length > format->width) {
            round_decimal((u8 *)&d.sign, format->width);
        }
        if (d.exp < -4 || !(d.exp < format->width)) {
            if (format->alt != 0) {
                format->width = format->width - 1;
            } else {
                format->width = d.sig_length - 1;
            }
            if (format->conv == 'g') {
                format->conv = 'e';
            } else {
                format->conv = 'E';
            }
        } else {
            if (format->alt != 0) {
                format->width = format->width - (d.exp + 1);
            } else {
                if ((format->width = d.sig_length - (d.exp + 1)) < 0) {
                    format->width = 0;
                }
            }
            goto fixed;
        }
    case 'e':
    case 'E':
        if (d.sig_length > format->width + 1) {
            round_decimal((u8 *)&d.sign, format->width + 1);
        }
        v = d.exp;
        sgn = '+';
        if (v < 0) {
            v = -v;
            sgn = '-';
        }
        cnt = 0;
        while (v != 0 || cnt < 2) {
            cnt += 1;
            *--p = (char) ((v % 10) + '0');
            v = v / 10;
        }
        *--p = sgn;
        *--p = format->conv;
        w = format->width;
        if ((w + (p - buff)) > 0x1FD) {
            return NULL;
        }
        if (d.sig_length < w + 1) {
            i = (w + 2) - d.sig_length;
            while (--i != 0) {
                *--p = '0';
            }
        }
        n = d.sig_length;
        while (--n != 0) {
            *--p = d.sig_text[n];
        }
        if (format->width != 0 || format->alt != 0) {
            *--p = '.';
        }
        *--p = d.sig_text[0];
        if (d.sign != 0) {
            *--p = '-';
        } else if (format->sign == 1) {
            *--p = '+';
        } else if (format->sign == 2) {
            *--p = ' ';
        }
        return p;
    case 'f':
    case 'F':
    fixed:
        frac = d.sig_length - d.exp - 1;
        if (frac < 0) {
            frac = 0;
        }
        if (frac > format->width) {
            round_decimal((u8 *)&d.sign, d.sig_length - (frac - format->width));
            frac = d.sig_length - d.exp - 1;
            if (frac < 0) {
                frac = 0;
            }
        }
        ipart = d.exp + 1;
        if (ipart < 0) {
            ipart = 0;
        }
        if (ipart + frac > 0x1FD) {
            return NULL;
        }
        q = (char *)d.sig_text + d.sig_length;
        for (i = 0; i < format->width - frac; i++) {
            *--p = '0';
        }
        for (n = 0; n < frac && n < d.sig_length; n++) {
            *--p = *--q;
        }
        for (; n < frac; n++) {
            *--p = '0';
        }
        if (format->width != 0 || format->alt != 0) {
            *--p = '.';
        }
        if (ipart != 0) {
            for (i = 0; i < ipart - d.sig_length; i++) {
                *--p = '0';
            }
            for (; i < ipart; i++) {
                *--p = *--q;
            }
        } else {
            *--p = '0';
        }
        if (d.sign != 0) {
            *--p = '-';
        } else if (format->sign == 1) {
            *--p = '+';
        } else if (format->sign == 2) {
            *--p = ' ';
        }
        return p;
    }
    return p;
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

/* Rounds an MSL decimal representation to `new_length` significant digits
   using round-to-nearest-even. */
static void round_decimal(u8 *dec, s32 new_length) {
    decimal *d = (decimal *)dec;
    char c;
    u8 *p;
    s32 carry;
    u8 len;

    if (new_length < 0) {
    return_zero:
        d->exp = 0;
        d->sig.length = 1;
        d->sig.text[0] = '0';
        return;
    }
    len = d->sig.length;
    if (new_length >= len) {
        return;
    }
    p = dec + new_length;
    c = p[5] - '0';
    p += 5;
    if (c == 5) {
        char *q = (char *)dec + len;
        q += 5;
        while (--q > (char *)p && *q == '0') {
        }
        carry = (q == (char *)p) ? p[-1] & 1 : 1;
    } else {
        carry = (5 < c);
    }
    while (new_length != 0) {
        c = *--p - '0' + carry;
        if ((carry = (9 < c)) != 0 || c == 0) {
            --new_length;
        } else {
            *p = c + '0';
            break;
        }
    }
    if (carry != 0) {
        d->exp += 1;
        d->sig.length = 1;
        d->sig.text[0] = '1';
        return;
    } else if (new_length == 0) {
        goto return_zero;
    }
    d->sig.length = new_length;
}

/* printf helper: writes the digits of a 64-bit integer backwards, ending just before `end`
   (NUL-terminated), applying sign, zero padding and the 0 / 0x prefix. Returns the start
   of the text, or 0 if it would not fit. */
static char *longlong2str(s64 value, char *end, LLFmt *fmt)
{
    u64 num;
    u64 base;
    char *p;
    s32 count;
    s32 negative;
    s32 digit;

    num = value;
    *(end - 1) = 0;
    p = end - 1;
    negative = 0;
    count = 0;
    if (value == 0 && fmt->width == 0) {
        if (fmt->alt == 0 || fmt->conv != 'o') {
            return p;
        }
    }
    switch (fmt->conv) {
    case 'd':
    case 'i':
        base = 10;
        if (value < 0) {
            num = -num;
            negative = 1;
        }
        break;
    case 'o':
        fmt->sign = 0;
        base = 8;
        break;
    case 'u':
        fmt->sign = 0;
        base = 10;
        break;
    case 'x':
    case 'X':
        fmt->sign = 0;
        base = 16;
        break;
    }
    do {
        digit = num % base;
        num = num / base;
        if (digit < 10) {
            digit += '0';
        } else if (fmt->conv == 'x') {
            digit += 'a' - 10;
        } else {
            digit += 'A' - 10;
        }
        *--p = digit;
        count++;
    } while (num != 0);
    if (base == 8 && fmt->alt != 0 && *p != '0') {
        *--p = '0';
        count++;
    }
    if (fmt->mode == 2) {
        fmt->width = fmt->field_width;
        if (negative != 0 || fmt->sign != 0) {
            fmt->width--;
        }
        if (base == 16 && fmt->alt != 0) {
            fmt->width -= 2;
        }
    }
    if (fmt->width + (end - p) > 509) {
        return 0;
    }
    while (count < fmt->width) {
        *--p = '0';
        count++;
    }
    if (base == 16 && fmt->alt != 0) {
        *--p = fmt->conv;
        *--p = '0';
    }
    if (negative != 0) {
        *--p = '-';
    } else if (fmt->sign == 1) {
        *--p = '+';
    } else if (fmt->sign == 2) {
        *--p = ' ';
    }
    return p;
}

/* MSL printf helper: writes the digits of an integer backwards into a buffer ending
   at `end` (NUL-terminated), applying base, precision/zero padding, '#' prefix and
   sign according to fmt. Returns a pointer to the first character, or NULL if the
   result would be too long. */
static char *long2str(s32 value, char *end, LLFmt *fmt)
{
    char *p;
    u32 base;
    s32 digit_count;
    s32 is_negative;
    s32 digit;

    *(end - 1) = 0;
    p = end - 1;
    is_negative = 0;
    digit_count = 0;
    if (value == 0 && fmt->width == 0) {
        if (fmt->alt == 0 || fmt->conv != 'o') {
            return p;
        }
    }
    switch (fmt->conv) {
    case 'd':
    case 'i':
        base = 10;
        if (value < 0) {
            value = -value;
            is_negative = 1;
        }
        break;
    case 'o':
        fmt->sign = 0;
        base = 8;
        break;
    case 'u':
        fmt->sign = 0;
        base = 10;
        break;
    case 'x':
    case 'X':
        fmt->sign = 0;
        base = 16;
        break;
    }
    do {
        digit = (u32)value % base;
        value = (u32)value / base;
        if (digit < 10) {
            digit += '0';
        } else if (fmt->conv == 'x') {
            digit += 'a' - 10;
        } else {
            digit += 'A' - 10;
        }
        *--p = digit;
        digit_count++;
    } while ((u32)value != 0);
    if (base == 8 && fmt->alt != 0 && *p != '0') {
        *--p = '0';
        digit_count++;
    }
    if (fmt->mode == 2) {
        fmt->width = fmt->field_width;
        if (is_negative != 0 || fmt->sign != 0) {
            fmt->width--;
        }
        if (base == 16 && fmt->alt != 0) {
            fmt->width -= 2;
        }
    }
    if (fmt->width + (end - p) > 509) {
        return 0;
    }
    while (digit_count < fmt->width) {
        *--p = '0';
        digit_count++;
    }
    if (base == 16 && fmt->alt != 0) {
        *--p = fmt->conv;
        *--p = '0';
    }
    if (is_negative != 0) {
        *--p = '-';
    } else if (fmt->sign == 1) {
        *--p = '+';
    } else if (fmt->sign == 2) {
        *--p = ' ';
    }
    return p;
}

static const char *parse_format(const char *format_string, va_list *arg, LLFmt *format)
{
    LLFmt f;

    const char *s = format_string;
    int c;
    int flag_found;

    f.mode = 1;
    f.sign = 0;
    f.pad2 = 0;
    f.alt = 0;
    f.pad4 = 0;
    f.field_width = 0;
    f.width = 0;

    if ((c = *++s) == '%') {
        f.conv = c;
        *format = f;
        return s + 1;
    }

    for (;;) {
        flag_found = 1;
        switch (c) {
        case '-':
            f.mode = 0;
            break;
        case '+':
            f.sign = 1;
            break;
        case ' ':
            if (f.sign != 1) {
                f.sign = 2;
            }
            break;
        case '#':
            f.alt = 1;
            break;
        case '0':
            if (f.mode != 0) {
                f.mode = 2;
            }
            break;
        default:
            flag_found = 0;
            break;
        }
        if (flag_found) {
            c = *++s;
        } else {
            break;
        }
    }

    if (c == '*') {
        if ((f.field_width = *(int *)__va_arg(arg, 1)) < 0) {
            f.mode = 0;
            f.field_width = -f.field_width;
        }
        c = *++s;
    } else {
        while (__ctype_map[(u8)c] & 0x10) {
            f.field_width = (f.field_width * 10) + (c - '0');
            c = *++s;
        }
    }

    if (f.field_width > 0x1FD) {
        f.conv = 0xFF;
        *format = f;
        return s + 1;
    }

    if (c == '.') {
        f.pad2 = 1;
        if ((c = *++s) == '*') {
            if ((f.width = *(int *)__va_arg(arg, 1)) < 0) {
                f.pad2 = 0;
            }
            c = *++s;
        } else {
            while (__ctype_map[(u8)c] & 0x10) {
                f.width = (f.width * 10) + (c - '0');
                c = *++s;
            }
        }
    }

    flag_found = 1;
    switch (c) {
    case 'h':
        f.pad4 = 2;
        if (s[1] == 'h') {
            f.pad4 = 1;
            c = *++s;
        }
        break;
    case 'l':
        f.pad4 = 3;
        if (s[1] == 'l') {
            f.pad4 = 4;
            c = *++s;
        }
        break;
    case 'L':
        f.pad4 = 5;
        break;
    default:
        flag_found = 0;
        break;
    }

    if (flag_found) {
        c = *++s;
    }

    f.conv = c;

    switch (c) {
    case 'd':
    case 'i':
    case 'u':
    case 'o':
    case 'x':
    case 'X':
        if (f.pad4 == 5) {
            f.conv = 0xFF;
            break;
        }
        if (!f.pad2) {
            f.width = 1;
        } else if (f.mode == 2) {
            f.mode = 1;
        }
        break;
    case 'f':
    case 'F':
        if (f.pad4 == 2 || f.pad4 == 4) {
            f.conv = 0xFF;
            break;
        }
        if (!f.pad2) {
            f.width = 6;
        }
        break;
    case 'a':
    case 'A':
        if (!f.pad2) {
            f.width = 0xD;
        }
        if (f.pad4 == 2 || f.pad4 == 4 || f.pad4 == 1) {
            f.conv = 0xFF;
        }
        break;
    case 'g':
    case 'G':
        if (!f.width) {
            f.width = 1;
        }
    case 'e':
    case 'E':
        if (f.pad4 == 2 || f.pad4 == 4 || f.pad4 == 1) {
            f.conv = 0xFF;
            break;
        }
        if (!f.pad2) {
            f.width = 6;
        }
        break;
    case 'p':
        f.conv = 'x';
        f.alt = 1;
        f.pad4 = 3;
        f.width = 8;
        break;
    case 'c':
        if (f.pad4 == 3) {
            f.pad4 = 6;
        } else if (f.pad2 || f.pad4 != 0) {
            f.conv = 0xFF;
        }
        break;
    case 's':
        if (f.pad4 == 3) {
            f.pad4 = 6;
        } else if (f.pad4 != 0) {
            f.conv = 0xFF;
        }
        break;
    case 'n':
        if (f.pad4 == 5) {
            f.conv = 0xFF;
        }
        break;
    default:
        f.conv = 0xFF;
        break;
    }

    *format = f;
    return s + 1;
}
