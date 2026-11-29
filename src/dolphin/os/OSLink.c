/* Dolphin SDK OS library: the relocatable module list. */

#include <dolphin/os.h>

typedef struct OSModuleInfo OSModuleInfo;

typedef struct OSModuleQueue {
    OSModuleInfo *head;
    OSModuleInfo *tail;
} OSModuleQueue;

/* Low-memory globals the debugger reads to find the loaded modules. */
#define __OSModuleInfoList (*(OSModuleQueue *)0x800030C8)
#define __OSStringTable    (*(const char **)0x800030D0)

void __OSModuleInit(void) {
    __OSModuleInfoList.head = __OSModuleInfoList.tail = NULL;
    __OSStringTable = NULL;
}
