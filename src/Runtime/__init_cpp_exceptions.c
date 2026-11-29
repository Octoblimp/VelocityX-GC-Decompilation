/* C++ runtime: registers the program's exception tables at startup and removes them at exit
 * (__init_cpp_exceptions.cpp in the original runtime). */

#include "common.h"

/* Exception-table index the linker builds (extab/extabindex ranges). */
extern char _eti_init_info[];

void __destroy_global_chain(void);
s32 __register_fragment(void *info, char *toc);
void __unregister_fragment(s32 fragmentID);

/* Handle from __register_fragment; -2 while nothing is registered. */
static s32 fragmentID = -2;

/* Returns r2, the small-data base (TOC) the exception handler needs. */
static asm char *GetR2__Fv(void) {
    nofralloc
    mr r3, r2
    blr
}

void __fini_cpp_exceptions(void) {
    if (fragmentID != -2) {
        __unregister_fragment(fragmentID);
        fragmentID = -2;
    }
}

void __init_cpp_exceptions(void) {
    char *toc;

    if (fragmentID == -2) {
        toc = GetR2__Fv();
        fragmentID = __register_fragment(_eti_init_info, toc);
    }
}

/* Run first by the startup code (.ctors) and at exit (.dtors). The global destructor chain
 * is also listed here so it runs before the exception tables go away. */
__declspec(section ".ctors") static void *const __init_cpp_exceptions_reference = __init_cpp_exceptions;
__declspec(section ".dtors") static void *const __destroy_global_chain_reference = __destroy_global_chain;
__declspec(section ".dtors") static void *const __fini_cpp_exceptions_reference = __fini_cpp_exceptions;
