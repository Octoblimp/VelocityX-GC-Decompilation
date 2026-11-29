/* Dolphin SDK OS library: rebooting into the disc's apploader (used by OSResetSystem). */

#include <dolphin/os.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSReset.h>
#include <dolphin/dvd.h>

#define OS_APPLOADER_ADDR        0x81300000
#define OS_APPLOADER_DISC_OFFSET 0x2440

/* Low-memory globals the boot code reads after the reboot. */
#define OS_RESET_CODE         (*(u32 *)0x817FFFFC)
#define OS_REBOOT_BOOL        (*(u32 *)0x817FFFF8)
#define OS_REBOOT_FLAG        (*(u8 *)0x800030E2)
#define OS_SAVED_REGION_START (*(u32 *)0x812FDFF0)
#define OS_SAVED_REGION_END   (*(u32 *)0x812FDFEC)

#define DVD_STATE_END  0
#define DVD_STATE_BUSY 1

/* The SDK declares DVDCommandBlock.state volatile; common.h does not. */
#define DVD_STATE(block) (*(volatile s32 *)&(block).state)

typedef void (*DVDCBCallback)(s32 result, DVDCommandBlock *block);

void DVDSetAutoInvalidation(BOOL autoInval);
void __DVDPrepareResetAsync(void (*callback)(void));
BOOL DVDCheckDisk(void);
BOOL DVDReadAbsAsyncForBS(DVDCommandBlock *block, void *addr, s32 length, s32 offset, DVDCBCallback callback);

/* The header in front of the apploader on the disc. */
typedef struct ApploaderHeader {
    char date[16];   /* 0x00 */
    u32 entry;       /* 0x10 */
    u32 size;        /* 0x14 */
    u32 trailerSize; /* 0x18 */
    u32 unknown;     /* 0x1C */
} ApploaderHeader;

static ApploaderHeader Header ATTRIBUTE_ALIGN(32);

static u32 SaveStart;
static u32 SaveEnd;
static BOOL Prepared;

/* Run was a C function ending in an inline `mtlr addr; blr`, so its epilogue is never reached and
   the symbol table splits it off as fn_8006D120. Both are written as asm to keep that split. */
asm void Run(register u32 addr) {
    nofralloc
    mflr r0
    stw r0, 4(r1)
    stwu r1, -24(r1)
    stw r31, 20(r1)
    mr r31, addr
    bl OSDisableInterrupts
    bl ICFlashInvalidate
    sync
    isync
    mtlr r31
    blr
}

asm void fn_8006D120(void) {
    nofralloc
    lwz r0, 28(r1)
    lwz r31, 20(r1)
    addi r1, r1, 24
    mtlr r0
    blr
}

static void Callback(void) {
    Prepared = TRUE;
}

/* Reads the apploader into memory and jumps to it, which boots the disc (or the IPL menu) again.
   Any disc error ends in a hot reset instead. */
void __OSReboot(u32 resetCode, BOOL forceMenu) {
    OSContext exceptionContext;
    DVDCommandBlock dvdCmd;
    DVDCommandBlock dvdCmd2;
    u32 numBytes;
    u32 offset;

    OSDisableInterrupts();
    OS_RESET_CODE = 0;
    OS_REBOOT_BOOL = 0;
    OS_REBOOT_FLAG = 1;
    OS_SAVED_REGION_START = SaveStart;
    OS_SAVED_REGION_END = SaveEnd;
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(&exceptionContext);
    DVDInit();
    DVDSetAutoInvalidation(TRUE);
    __DVDPrepareResetAsync(Callback);
    if (!DVDCheckDisk()) {
        __OSDoHotReset(OS_RESET_CODE);
    }
    __OSMaskInterrupts(0xFFFFFFE0);
    __OSUnmaskInterrupts(OS_INTERRUPTMASK_PI_DI);
    OSEnableInterrupts();

    while (!Prepared) {
    }
    DVDReadAbsAsyncForBS(&dvdCmd, &Header, sizeof(ApploaderHeader), OS_APPLOADER_DISC_OFFSET, NULL);
    for (;;) {
        switch (DVD_STATE(dvdCmd)) {
        case DVD_STATE_BUSY:
            break;
        case DVD_STATE_END:
            goto readApploader;
        case DVD_STATE_FATAL_ERROR:
        case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11:
            __OSDoHotReset(OS_RESET_CODE);
            break;
        default:
            break;
        }
    }

readApploader:
    offset = Header.size + 0x20;
    numBytes = OSRoundUp32B(Header.trailerSize);
    while (!Prepared) {
    }
    DVDReadAbsAsyncForBS(&dvdCmd2, (void *)OS_APPLOADER_ADDR, numBytes, offset + OS_APPLOADER_DISC_OFFSET, NULL);
    for (;;) {
        switch (DVD_STATE(dvdCmd2)) {
        case DVD_STATE_BUSY:
            break;
        case DVD_STATE_END:
            goto runApploader;
        case DVD_STATE_FATAL_ERROR:
        case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11:
            __OSDoHotReset(OS_RESET_CODE);
            break;
        default:
            break;
        }
    }

runApploader:
    ICInvalidateRange((void *)OS_APPLOADER_ADDR, numBytes);
    Run(OS_APPLOADER_ADDR);
}
