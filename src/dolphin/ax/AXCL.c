/* Dolphin SDK AX library: builds the per-frame DSP command list. */

#include "common.h"

void __AXClInit(void);
extern s32 __AXCommandListPosition;
extern u8 *__AXClWrite;
extern u8 __AXCommandList[];
extern s32 __AXCommandListCycles;
extern s32 __AXClMode;
extern u32 __AXCompressor;
extern u8 __AXCompressorTable[];
void *__AXGetStudio(void);
void *__AXGetPBs(void);
void DCFlushRange(void *, u32);
void __AXGetAuxAInput(void **outBuffer);
void __AXGetAuxAInputDpl2(void **outBuffer);
void __AXGetAuxAOutput(void **outBuffer);
void __AXGetAuxAOutputDpl2R(void **outBuffer);
void __AXGetAuxAOutputDpl2Ls(void **outBuffer);
void __AXGetAuxAOutputDpl2Rs(void **outBuffer);
void __AXGetAuxBInput(void **outBuffer);
void __AXGetAuxBOutput(void **out);
void __AXGetAuxBForDPL2(void **outBuffer);
void __AXGetAuxBOutputDPL2(void **outBuffer);

/* Returns the DSP cycle count of the last AX command list. */
s32 __AXGetCommandListCycles(void) {
    extern s32 __AXCommandListCycles;
    return __AXCommandListCycles;
}

/* Returns the current AX command list buffer and advances to the other of the two (0x300 bytes each). */
void *__AXGetCommandListAddress(void) {
    void *cmdList;
    cmdList = __AXCommandList + (__AXCommandListPosition++ * 0x300);
    __AXCommandListPosition &= 1;
    __AXClWrite = __AXCommandList + (__AXCommandListPosition * 0x300);
    return cmdList;
}

void __AXNextFrame(u32 sbuffer, u32 buffer) {
    void *buf;
    u8 *commandList;

    commandList = __AXClWrite;
    __AXCommandListCycles = 0x1A9;
    buf = __AXGetStudio();
    *(u16 *)__AXClWrite = 0;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = (u32)buf >> 16;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = (u32)buf;
    __AXClWrite += 2;
    __AXCommandListCycles += 0x2E44;
    switch (__AXClMode) {
    case 0:
        *(u16 *)__AXClWrite = 7;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = sbuffer >> 16;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = sbuffer;
        __AXClWrite += 2;
        __AXCommandListCycles += 0x546;
        break;
    case 1:
        *(u16 *)__AXClWrite = 0x11;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = sbuffer >> 16;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = sbuffer;
        __AXClWrite += 2;
        __AXCommandListCycles += 0x5E6;
        break;
    }
    buf = __AXGetPBs();
    *(u16 *)__AXClWrite = 2;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = (u32)buf >> 16;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = (u32)buf;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = 3;
    __AXClWrite += 2;
    if ((u32)__AXClMode == 2U) {
        __AXGetAuxAInput(&buf);
        if (buf != NULL) {
            *(u16 *)__AXClWrite = 0x13;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAInputDpl2(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAOutput(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAOutputDpl2R(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAOutputDpl2Ls(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAOutputDpl2Rs(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXCommandListCycles += 0xDED;
        }
        *(u16 *)__AXClWrite = 0x10;
        __AXClWrite += 2;
        __AXGetAuxBForDPL2(&buf);
        *(u16 *)__AXClWrite = (u32)buf >> 16;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = (u32)buf;
        __AXClWrite += 2;
        __AXGetAuxBOutputDPL2(&buf);
        *(u16 *)__AXClWrite = (u32)buf >> 16;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = (u32)buf;
        __AXClWrite += 2;
        __AXCommandListCycles += 0xDED;
    } else {
        __AXGetAuxAInput(&buf);
        if (buf != NULL) {
            *(u16 *)__AXClWrite = 4;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxAOutput(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXCommandListCycles += 0xDED;
        }
        __AXGetAuxBInput(&buf);
        if (buf != NULL) {
            *(u16 *)__AXClWrite = 5;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXGetAuxBOutput(&buf);
            *(u16 *)__AXClWrite = (u32)buf >> 16;
            __AXClWrite += 2;
            *(u16 *)__AXClWrite = (u32)buf;
            __AXClWrite += 2;
            __AXCommandListCycles += 0xDED;
        }
    }
    if (__AXCompressor != 0U) {
        *(u16 *)__AXClWrite = 0x12;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = 0x8000;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = 0xA;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = (u32)__AXCompressorTable >> 16;
        __AXClWrite += 2;
        *(u16 *)__AXClWrite = (u32)__AXCompressorTable;
        __AXClWrite += 2;
        __AXCommandListCycles += 0xBB8;
    }
    *(u16 *)__AXClWrite = 0xE;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = sbuffer >> 16;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = sbuffer;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = buffer >> 16;
    __AXClWrite += 2;
    *(u16 *)__AXClWrite = buffer;
    __AXClWrite += 2;
    __AXCommandListCycles += 0x2710;
    *(u16 *)__AXClWrite = 0xF;
    __AXClWrite += 2;
    __AXCommandListCycles += 2;
    DCFlushRange(commandList, 0x300);
}

/* Resets the AX command list state: mode, position and write pointer, and enables the compressor. */
void __AXClInit(void) {
    __AXClMode = 0;
    __AXCommandListPosition = 0;
    __AXClWrite = __AXCommandList;
    __AXCompressor = 1;
}

/* Intentionally empty: SDK AX command-list quit hook has nothing to release. */
void __AXClQuit(void) {
}
