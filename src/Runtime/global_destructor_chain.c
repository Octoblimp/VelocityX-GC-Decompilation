/* PowerPC EABI runtime: the chain of static-object destructors that runs at exit. */

#include "common.h"
#include "global_destructor_chain.h"

/* Head of the chain; constructors of static objects push themselves onto it. */
DestructorChain *__global_destructor_chain;

/* Runs and unlinks every registered global destructor. */
void __destroy_global_chain(void) {
    DestructorChain *chain;

    while ((chain = __global_destructor_chain) != NULL) {
        __global_destructor_chain = chain->next;
        chain->destructor(chain->object, -1);
    }
}

/* Called from exit() through the .dtors table. */
__declspec(section ".dtors") static void *const __destroy_global_chain_reference = __destroy_global_chain;
