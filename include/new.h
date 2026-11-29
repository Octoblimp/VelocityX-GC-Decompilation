/* C++ runtime support (operator new/delete, std::exception, std::bad_alloc, terminate handlers).
 * These are C++ in the original runtime; here they are C with the CodeWarrior-mangled names. */
#ifndef NEW_H
#define NEW_H

#include "common.h"

/* operator delete(void *) and its allocator */
void __dl__FPv(void *ptr);
void free(void *ptr);

/* std::new_handler and std::__throw_bad_alloc() */
extern void (*__new_handler__3std)(void);
extern char __throws_bad_alloc__3std;
void __throw_bad_alloc__3stdFv(void);

/* vtables: { RTTI, 0, destructor, what } */
extern void *__vt__Q23std9exception[4];
extern void *__vt__Q23std9bad_alloc[4];

void *__dt__Q23std9exceptionFv(void **self, s16 deleteFlag);
void *__dt__Q23std9bad_allocFv(void **self, s16 deleteFlag);

/* std::terminate / std::unexpected and their current handlers */
extern void (*thandler__3std)(void);
extern void (*uhandler__3std)(void);
void terminate__3stdFv(void);
void unexpected__3stdFv(void);

/* Throws an exception object: type name string, object, destructor. */
void __throw(char *typeName, void *object, void *destructor);

#endif
