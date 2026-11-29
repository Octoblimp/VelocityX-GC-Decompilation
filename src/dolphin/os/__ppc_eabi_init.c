/* Dolphin SDK runtime start-up hooks: C++ static constructors and process exit. */

#include <dolphin/os.h>
#include <dolphin/base/PPCArch.h>

typedef void (*voidfunctionptr)(void);
extern voidfunctionptr _ctors[]; /* NULL-terminated, from the linker */

static void __init_cpp(void);

void __init_user(void) {
    __init_cpp();
}

static void __init_cpp(void) {
    voidfunctionptr *constructor;
    voidfunctionptr ctor;

    for (constructor = _ctors; (ctor = *constructor) != NULL; constructor++) {
        ctor();
    }
}

void _ExitProcess(void) {
    PPCHalt();
}
