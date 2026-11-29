/* Dolphin SDK OS library: installs the system call vector (used by OSResetSystem's PPCSync path). */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>

void *memcpy();

#define OS_SYSTEM_CALL_VECTOR 0x80000C00
#define OS_SYSTEM_CALL_SIZE   0x100

/* The SDK writes this vector in asm (the code between the Start/End labels); here it is an empty
   stub and the labels come from the linker. */
static void SystemCallVector(void) {
}

extern u8 __OSSystemCallVectorStart[];
extern u8 __OSSystemCallVectorEnd[];

/* Copies the system call handler to its exception vector and makes it visible to instruction fetch. */
void __OSInitSystemCall(void) {
    u32 addr = OS_SYSTEM_CALL_VECTOR;
    memcpy((void *)addr, __OSSystemCallVectorStart, __OSSystemCallVectorEnd - __OSSystemCallVectorStart);
    DCFlushRangeNoSync((void *)addr, OS_SYSTEM_CALL_SIZE);
    __sync();
    ICInvalidateRange((void *)addr, OS_SYSTEM_CALL_SIZE);
}
