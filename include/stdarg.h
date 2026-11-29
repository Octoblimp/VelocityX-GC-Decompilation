#ifndef STDARG_H
#define STDARG_H

/* Minimal MSL-style <stdarg.h> for MWCC on PowerPC (va_arg is not needed yet). */

typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char *input_arg_area;
    char *reg_save_area;
} va_list[1];

#define va_start(ap, fmt) ((void)(fmt), __builtin_va_info(&(ap)))
#define va_end(ap)        ((void)0)

#endif
