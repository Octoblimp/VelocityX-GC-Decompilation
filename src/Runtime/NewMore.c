/* C++ runtime: std::exception, std::bad_alloc and std::__throw_bad_alloc (NewMore.cp in the original runtime).
 * The class data the C++ compiler generated (type names, RTTI records, vtables) is written out by hand. */

#include "common.h"
#include "new.h"

/* RTTI record: the class name and, for derived classes, its list of base classes. */
typedef struct TypeInfo {
    const char *name;
    void *bases;
} TypeInfo;

const char *what__Q23std9bad_allocCFv(void);
const char *what__Q23std9exceptionCFv(void);

/* Type list a thrown bad_alloc can be caught as: bad_alloc itself or its base, exception. */
const char str_bad_alloc_typeinfo_names[] = "!std::exception!!std::bad_alloc!!";
static const char sBadAllocTypeName[] = "std::bad_alloc";
static const char sExceptionTypeName[] = "std::exception";
const char str_bad_alloc[] = "bad_alloc";
const char str_exception[] = "exception";

static TypeInfo sExceptionTypeInfo;
static TypeInfo sBadAllocTypeInfo;

/* bad_alloc's base classes: exception at offset 0. */
static void *sBadAllocBases[3] = { &sExceptionTypeInfo, 0, 0 };
void *__vt__Q23std9bad_alloc[4] = { &sBadAllocTypeInfo, 0, (void *)__dt__Q23std9bad_allocFv, (void *)what__Q23std9bad_allocCFv };
void *__vt__Q23std9exception[4] = { &sExceptionTypeInfo, 0, (void *)__dt__Q23std9exceptionFv, (void *)what__Q23std9exceptionCFv };

/* Nonzero: a failed operator new throws bad_alloc. */
char __throws_bad_alloc__3std = 1;
static TypeInfo sExceptionTypeInfo = { sExceptionTypeName, NULL };
static TypeInfo sBadAllocTypeInfo = { sBadAllocTypeName, sBadAllocBases };

/* Called by operator new when an allocation fails (see set_new_handler). */
void (*__new_handler__3std)(void);

#pragma exceptions on

/* std::__throw_bad_alloc(): throws a std::bad_alloc object unless that is disabled. */
void __throw_bad_alloc__3stdFv(void) {
    void **exceptionObj;

    if (__throws_bad_alloc__3std != 0) {
        /* the inlined constructors set the vtable twice: base first, then derived */
        exceptionObj = (void **)__vt__Q23std9exception;
        exceptionObj = (void **)__vt__Q23std9bad_alloc;
        __throw((char *)str_bad_alloc_typeinfo_names, &exceptionObj, (void *)__dt__Q23std9bad_allocFv);
    }
}

/* std::bad_alloc::~bad_alloc(): resets the vtable to bad_alloc then exception, and frees
 * the object when deleteFlag > 0. */
void *__dt__Q23std9bad_allocFv(void **self, s16 deleteFlag) {
    if (self != NULL) {
        *self = __vt__Q23std9bad_alloc;
        if (self != NULL) {
            *self = __vt__Q23std9exception;
        }
        if (deleteFlag > 0) {
            __dl__FPv(self);
        }
    }
    return self;
}

/* std::exception::~exception() */
void *__dt__Q23std9exceptionFv(void **self, s16 deleteFlag) {
    if (self != NULL) {
        *self = __vt__Q23std9exception;
        if (deleteFlag > 0) {
            __dl__FPv(self);
        }
    }
    return self;
}

/* std::bad_alloc::what() const */
const char *what__Q23std9bad_allocCFv(void) {
    return str_bad_alloc;
}

/* std::exception::what() const */
const char *what__Q23std9exceptionCFv(void) {
    return str_exception;
}
