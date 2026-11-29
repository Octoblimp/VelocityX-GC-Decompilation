/* C++ runtime: catch-clause type matching and std::terminate / std::unexpected
 * (NMWException.cp in the original runtime). */

#include "common.h"
#include "new.h"

void abort(void);
static void dthandler__3stdFv(void);
static void duhandler__3stdFv(void);

/* Current terminate / unexpected handlers (set_terminate and set_unexpected are not linked). */
void (*thandler__3std)(void) = dthandler__3stdFv;
void (*uhandler__3std)(void) = duhandler__3stdFv;

/* Decides whether a thrown type matches a catch clause. Both are mangled type strings;
 * the thrown one may be a "!name!!base!!" list. Sets *offset to the base-class offset.
 * NONMATCHING: control flow does not match yet. */
s32 __throw_catch_compare(char *throwType, char *catchType, s32 *offset) {
    char *q;
    s32 n;
    char c;

    *offset = 0;
    q = catchType;
    if (q == NULL) {
        return 1; /* catch (...) */
    }
    if (*catchType == 'P') {
        if (*++q == 'C') q++;
        if (*q == 'V') q++;
        if (*q == 'v') {
            /* catch (void *) takes any pointer */
            c = *throwType;
            if (c == 'P' || c == '*') return 1;
        }
    }
    q = catchType;
    switch (*throwType) {
    case '*':
    case '!':
        if (*throwType++ != *q++) return 0;
        do {
            c = *q++;
            if (*throwType != c) break;
            throwType++;
            if (c == '!') {
                n = 0;
                do {
                    n = n * 10 + *throwType++ - '0';
                } while (*throwType != '!');
                *offset = n;
                return 1;
            }
        } while (1);
        throwType++;
        while (*throwType++ != '!') {}
        if (*throwType == 0) return 0;
        q = catchType + 1;
        goto loop;
    }
    c = *throwType;
    if (c == 'P' || c == 'R') {
        if (c != *q) return 0;
        throwType++;
        if (*++q == 'C') {
            if (*throwType == 'C') { throwType++; q++; }
        }
        if (*throwType == 'C') return 0;
        if (*q == 'V') {
            if (*throwType == 'V') { throwType++; q++; }
        }
        if (*throwType == 'V') return 0;
    }
    for (;;) {
        if (*throwType == 0) return 1;
        throwType++; q++;
        if (*throwType != *q) return 0;
    }
loop:
    return 0;
}

#pragma exceptions on

/* std::unexpected(): calls the installed unexpected handler. */
void unexpected__3stdFv(void) {
    uhandler__3std();
}

/* std::terminate(): calls the installed terminate handler. */
void terminate__3stdFv(void) {
    thandler__3std();
}

/* Default unexpected handler: terminates. */
static void duhandler__3stdFv(void) {
    thandler__3std();
}

/* Default terminate handler: aborts. */
static void dthandler__3stdFv(void) {
    abort();
}
