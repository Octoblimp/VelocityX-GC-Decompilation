/* C++ runtime: global operator new and operator delete (New.cp in the original runtime). */

#include "common.h"
#include "new.h"

int malloc(int size); /* the real one returns void *; this declaration is what matches */
void __unexpected(void *exceptionInfo);

/* operator delete(void *) throw(): frees the block. The else branch stands in for the
 * exception-specification check the compiler wraps around the body. */
void __dl__FPv(void *ptr) {
    char buf[24];

    if (ptr) {
        free(ptr);
    } else {
        __alloca(4);
        __unexpected(buf);
    }
}

#pragma exceptions on

/* operator new(unsigned long): allocates size bytes (0 becomes 4) with malloc. On failure it
 * calls the new handler and retries, or throws std::bad_alloc if no handler is set. */
void *__nw__FUl(unsigned int size) {
    void *ptr;
    int allocSize;

    allocSize = size;
    if (allocSize == 0) {
        allocSize = 4;
    }
retry:
    ptr = (void *)malloc(allocSize);
    if (ptr == NULL) {
        if (__new_handler__3std == NULL) {
            __throw_bad_alloc__3stdFv();
        } else {
            __new_handler__3std();
            goto retry;
        }
    }
    return ptr;
}
