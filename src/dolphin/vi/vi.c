/* Dolphin SDK VI library: the video interface (retrace interrupt, framebuffer and timing registers). */

#include "common.h"

volatile u16 __VIRegs[59] : 0xCC002000;
static inline int __cntlzd(u64 x) {
    u32 hi = (u32)(x >> 32);
    u32 lo = (u32)(x & 0xFFFFFFFF);
    int n = __cntlzw(hi);
    if (n < 32) {
        return n;
    }
    return __cntlzw(lo) + 32;
}
void OSRestoreInterrupts();
/* One entry of the timing table: vertical/horizontal sync and blanking for a TV mode. */
typedef struct VITimingInfo {
    /* 0x00 */ u8 equ;
    /* 0x02 */ u16 acv;          /* active video lines per field */
    /* 0x04 */ u16 prbOdd;
    /* 0x06 */ u16 prbEven;
    /* 0x08 */ u16 psbOdd;
    /* 0x0A */ u16 psbEven;
    /* 0x0C */ u8 bs1;
    /* 0x0D */ u8 bs2;
    /* 0x0E */ u8 bs3;
    /* 0x0F */ u8 bs4;
    /* 0x10 */ u16 be1;
    /* 0x12 */ u16 be2;
    /* 0x14 */ u16 be3;
    /* 0x16 */ u16 be4;
    /* 0x18 */ u16 numHalfLines;  /* half lines per field */
    /* 0x1A */ u16 hlw;           /* half line width */
    /* 0x1C */ u8 hsy;
    /* 0x1D */ u8 hcs;
    /* 0x1E */ u8 hce;
    /* 0x1F */ u8 hbe640;
    /* 0x20 */ u16 hbs640;
    /* 0x22 */ u8 hbeCCIR656;
    /* 0x24 */ u16 hbsCCIR656;
} VITimingInfo;
extern VITimingInfo *CurrTiming;

/* Display position / framebuffer state (the SDK's HorVer). */
typedef struct VIPositionInfo {
    /* 0x00 */ u16 dispPosX;
    /* 0x02 */ u16 dispPosY;
    /* 0x04 */ u16 dispSizeX;
    /* 0x06 */ u16 dispSizeY;
    /* 0x08 */ u16 adjDispPosX;
    /* 0x0A */ u16 adjDispPosY;
    /* 0x0C */ u16 adjDispSizeY;
    /* 0x0E */ u16 adjPanPosY;
    /* 0x10 */ u16 adjPanSizeY;
    /* 0x12 */ u16 fbSizeX;
    /* 0x14 */ u16 fbSizeY;
    /* 0x16 */ u16 panPosX;
    /* 0x18 */ u16 panPosY;
    /* 0x1A */ u16 panSizeX;
    /* 0x1C */ u16 panSizeY;
    /* 0x20 */ u32 xfbMode;
    /* 0x24 */ u32 nonInter;
    /* 0x28 */ u32 tv;
    /* 0x2C */ u8 wordPerLine;
    /* 0x2D */ u8 std;
    /* 0x2E */ u8 wpl;
    /* 0x30 */ u32 bufAddr;
    /* 0x34 */ u32 tfbb;
    /* 0x38 */ u32 bfbb;
    /* 0x3C */ u8 xof;
    /* 0x40 */ s32 black;
    /* 0x44 */ s32 threeD;
    /* 0x48 */ u32 rbufAddr;
    /* 0x4C */ u32 rtfbb;
    /* 0x50 */ u32 rbfbb;
    /* 0x54 */ VITimingInfo *timing;
} VIPositionInfo;
extern VIPositionInfo HorVer;

/* regs, shdwRegs and HorVer are adjacent .bss statics; the compiled code reaches all three
 * through the address of regs, so functions that do so view them as this one block. */
typedef struct VIStatics {
    /* 0x000 */ u16 regs[60];
    /* 0x078 */ u16 shdwRegs[60];
    /* 0x0F0 */ VIPositionInfo HorVer;
} VIStatics;
extern s32 CurrTvMode_803C73AC;
void SIRefreshSamplingRate(void);
void OSClearContext(void *);
void OSSetCurrentContext(void *);
extern s32 PostCB;
extern VITimingInfo timing[];
static s32 getCurrentFieldEvenOdd(void);
void OSWakeupThread(void *);
extern s32 retraceCount;
extern u8 retraceQueue[8];
void OSSleepThread(void *);
BOOL OSDisableInterrupts(void);
void __OSSetInterruptHandler(s32, void *);
void __OSUnmaskInterrupts(u32);

extern u16 regs[60];
extern u64 shdwChanged;
extern u32 shdwChangeMode;
/* Unused here (__VIRetraceHandler spells it out), but kept: dropping it renumbers the
 * compiler's @-labels in the object. */
static inline BOOL VISetRegs(void) {
    int regIndex;
    if (!(shdwChangeMode == 1 && (u32) getCurrentFieldEvenOdd() == 0)) {
        while (shdwChanged) {
            regIndex = __cntlzd(shdwChanged);
            __VIRegs[regIndex] = ((VIStatics *)regs)->shdwRegs[regIndex];
            shdwChanged &= ~((u64) 1 << (63 - regIndex));
        }
        shdwChangeMode = 0;
        CurrTiming = ((VIStatics *)regs)->HorVer.timing;
        CurrTvMode_803C73AC = ((VIStatics *)regs)->HorVer.tv;
        return TRUE;
    }
    return FALSE;
}
static void __VIRetraceHandler(void *interrupt, void *context) {
    extern u32 flushFlag;
    extern void (*PreCB)(s32);
    u8 exceptionContext[0x2C8];
    u16 reg;
    u32 inter = 0;
    BOOL ret;
    int regIndex;
    u64 bit;
    u32 hi, lo;
    int value;
    u8 *r = (u8 *)regs;

    reg = __VIRegs[24];
    if (reg & 0x8000) {
        __VIRegs[24] = reg & ~0x8000;
        inter |= 1;
    }
    reg = __VIRegs[26];
    if (reg & 0x8000) {
        __VIRegs[26] = reg & ~0x8000;
        inter |= 2;
    }
    reg = __VIRegs[28];
    if (reg & 0x8000) {
        __VIRegs[28] = reg & ~0x8000;
        inter |= 4;
    }
    reg = __VIRegs[30];
    if (reg & 0x8000) {
        __VIRegs[30] = reg & ~0x8000;
        inter |= 8;
    }
    if ((inter & 4) || (inter & 8)) {
        OSSetCurrentContext(context);
        return;
    }
    retraceCount++;
    OSClearContext(exceptionContext);
    OSSetCurrentContext(exceptionContext);
    if (PreCB) {
        PreCB(retraceCount);
    }
    if (flushFlag) {
        if (!(shdwChangeMode == 1 && (u32) getCurrentFieldEvenOdd() == 0)) {
            while (shdwChanged) {
                bit = shdwChanged;
                hi = (u32)(bit >> 32);
                lo = (u32)(bit & 0xFFFFFFFF);
                value = __cntlzw(hi);
                if (value < 32) {
                    regIndex = value;
                } else {
                    regIndex = __cntlzw(lo) + 32;
                }
                /* byte cursor kept: shdwRegs through the struct view computes the address differently */
                __VIRegs[regIndex] = ((u16 *)(r + 0x78))[regIndex];
                shdwChanged &= ~((u64) 1 << (63 - regIndex));
            }
            shdwChangeMode = 0;
            CurrTiming = ((VIStatics *)r)->HorVer.timing;
            CurrTvMode_803C73AC = ((VIStatics *)r)->HorVer.tv;
            ret = TRUE;
        } else {
            ret = FALSE;
        }
        if (ret) {
            flushFlag = 0;
            SIRefreshSamplingRate();
        }
    }
    if ((u32) PostCB != 0) {
        OSClearContext(exceptionContext);
        ((void (*)(s32)) PostCB)(retraceCount);
    }
    OSWakeupThread(retraceQueue);
    OSClearContext(exceptionContext);
    OSSetCurrentContext(context);
}

/* Installs the VI post-retrace callback (interrupt-safe) and returns the previous one. */
s32 VISetPostRetraceCallback(s32 callback) {
    BOOL interruptState;
    s32 oldCallback;

    oldCallback = PostCB;
    interruptState = OSDisableInterrupts();
    PostCB = callback;
    OSRestoreInterrupts(interruptState);
    return oldCallback;
}

static void *getTiming(s32 mode) {
    VITimingInfo *t;
    void *ret;
    t = timing;
    switch (mode) {
    case 0:
        ret = t;
        break;
    case 1:
        ret = t + 1;
        break;
    case 4:
        ret = t + 2;
        break;
    case 5:
        ret = t + 3;
        break;
    case 20:
        ret = t;
        break;
    case 21:
        ret = t + 1;
        break;
    case 8:
        ret = t + 4;
        break;
    case 9:
        ret = t + 5;
        break;
    case 2:
        ret = t + 6;
        break;
    case 3:
        ret = t + 7;
        break;
    case 16:
        ret = t + 2;
        break;
    case 17:
        ret = t + 3;
        break;
    default:
        ret = NULL;
        break;
    }
    return ret;
}
void __VIInit(u32 mode) {
    volatile u32 i;
    u32 pad[4];
    u32 tv;
    VITimingInfo *t;
    u32 nonInter;
    s32 h;

    tv = mode >> 2;
    *(u32 *)0x800000CC = tv;
    nonInter = mode & 2;
    t = getTiming(mode);
    __VIRegs[1] = 2;
    i = 0;
    if (i < 1000) {
        do {
            i += 8;
        } while (i < 1000);
    }
    __VIRegs[1] = 0;
    __VIRegs[3] = t->hlw;
    __VIRegs[2] = (t->hce) | (t->hcs << 8);
    __VIRegs[5] = t->hsy | (t->hbe640 << 7);
    __VIRegs[4] = (t->hbs640 * 2) & 0xFFFE;
    __VIRegs[0] = t->equ;
    __VIRegs[7] = t->prbOdd + (t->acv * 2) - 2;
    __VIRegs[6] = t->psbOdd + 2;
    __VIRegs[9] = t->prbEven + (t->acv * 2) - 2;
    __VIRegs[8] = t->psbEven + 2;
    __VIRegs[11] = t->bs1 | (t->be1 << 5);
    __VIRegs[10] = t->bs3 | (t->be3 << 5);
    __VIRegs[13] = t->bs2 | (t->be2 << 5);
    __VIRegs[12] = t->bs4 | (t->be4 << 5);
    __VIRegs[36] = 0x2828;
    __VIRegs[27] = 1;
    __VIRegs[26] = 0x1001;
    h = t->numHalfLines;
    __VIRegs[25] = t->hlw + 1;
    __VIRegs[24] = (h / 2 + 1) | 0x1000;
    if ((s32)mode != 2 && (s32)mode != 3) {
        __VIRegs[1] = ((nonInter << 2) | 1) | (tv << 8);
        __VIRegs[54] = 0;
    } else {
        __VIRegs[1] = (tv << 8) | 5;
        __VIRegs[54] = 1;
    }
}

void VIInit(void) {
    extern s32 encoderType;
    /* low words of the u64 changed / shdwChanged (VIInit clears the halves in this order) */
    extern s32 lbl_803C7394;
    extern s32 lbl_803C73A4;
    extern s32 changed;
    extern u32 changeMode;
    extern u32 shdwChangeMode;
    extern u32 flushFlag;
    extern s16 displayOffsetH;
    extern s16 displayOffsetV;
    extern void (*PreCB)(s32);
    extern void __VIInit(u32);
    extern u8 *__OSLockSram(void);
    extern void __OSUnlockSram(s32);
    extern void *getTiming(s32);
    u16 *t = (u16 *)timing;
    u32 tv = 0;
    u16 dspCfg;
    VIStatics *vi = (VIStatics *)regs;
    s32 div;
    u8 *sram;

    encoderType = 1;
    if (!(__VIRegs[1] & 1)) {
        __VIInit(0);
    }
    retraceCount = 0;
    lbl_803C7394 = 0;
    changed = 0;
    lbl_803C73A4 = 0;
    *(s32 *)&shdwChanged = 0;
    changeMode = 0;
    shdwChangeMode = 0;
    flushFlag = 0;
    __VIRegs[0x27] = t[0x98] | ((t[0x99] & 0x3F) << 10);
    __VIRegs[0x26] = (t[0x99] >> 6) | (t[0x9A] << 4);
    __VIRegs[0x29] = t[0x9B] | ((t[0x9C] & 0x3F) << 10);
    __VIRegs[0x28] = (t[0x9C] >> 6) | (t[0x9D] << 4);
    __VIRegs[0x2B] = t[0x9E] | ((t[0x9F] & 0x3F) << 10);
    __VIRegs[0x2A] = (t[0x9F] >> 6) | (t[0xA0] << 4);
    __VIRegs[0x2D] = t[0xA1] | (t[0xA2] << 8);
    __VIRegs[0x2C] = t[0xA3] | (t[0xA4] << 8);
    __VIRegs[0x2F] = t[0xA5] | (t[0xA6] << 8);
    __VIRegs[0x2E] = t[0xA7] | (t[0xA8] << 8);
    __VIRegs[0x31] = t[0xA9] | (t[0xAA] << 8);
    __VIRegs[0x30] = t[0xAB] | (t[0xAC] << 8);
    __VIRegs[0x33] = t[0xAD] | (t[0xAE] << 8);
    __VIRegs[0x32] = t[0xAF] | (t[0xB0] << 8);
    __VIRegs[0x38] = 0x280;
    sram = __OSLockSram();
    displayOffsetH = (s8)sram[0x10];
    displayOffsetV = 0;
    __OSUnlockSram(0);
    dspCfg = __VIRegs[1];
    vi->HorVer.nonInter = (dspCfg >> 2) & 1;
    vi->HorVer.tv = (dspCfg >> 8) & 3;
    if (vi->HorVer.tv != 3) {
        tv = vi->HorVer.tv;
    }
    vi->HorVer.timing = getTiming(tv * 4 + vi->HorVer.nonInter);
    vi->regs[1] = dspCfg;
    CurrTiming = vi->HorVer.timing;
    CurrTvMode_803C73AC = vi->HorVer.tv;
    vi->HorVer.dispSizeX = 0x280;
    vi->HorVer.dispSizeY = (CurrTiming->acv * 2) & 0xFFFE;
    vi->HorVer.dispPosX = (s16)((0x2D0 - vi->HorVer.dispSizeX) / 2);
    vi->HorVer.dispPosY = 0;
    {
        s32 max = 0x2D0 - vi->HorVer.dispSizeX;
        s32 val = *(s16 *)&vi->HorVer.dispPosX + displayOffsetH;
        if (val > max) {
            val = max;
        } else if (val < 0) {
            val = 0;
        }
        vi->HorVer.adjDispPosX = val;
    }
    div = (vi->HorVer.xfbMode == 0) ? 2 : 1;
    {
        s32 low = vi->HorVer.dispPosY & 1;
        s32 val = *(s16 *)&vi->HorVer.dispPosY + displayOffsetV;
        if (val <= low) {
            val = low;
        }
        vi->HorVer.adjDispPosY = val;
        {
            s32 tmax = (s16)CurrTiming->acv * 2 - low;
            s32 sum = *(s16 *)&vi->HorVer.dispPosY + (*(s16 *)&vi->HorVer.dispSizeY + displayOffsetV);
            s32 over = (sum - tmax > 0) ? sum - tmax : 0;
            s32 under = *(s16 *)&vi->HorVer.dispPosY + displayOffsetV - low;
            if (under >= 0) under = 0;
            vi->HorVer.adjDispSizeY = vi->HorVer.dispSizeY + under - over;
            under = *(s16 *)&vi->HorVer.dispPosY + displayOffsetV - low;
            if (under >= 0) under = 0;
            vi->HorVer.adjPanPosY = vi->HorVer.panPosY - under / div;
            over = (sum - tmax > 0) ? sum - tmax : 0;
            under = *(s16 *)&vi->HorVer.dispPosY + displayOffsetV - low;
            if (under >= 0) under = 0;
            vi->HorVer.adjPanSizeY = vi->HorVer.panSizeY + under / div - over / div;
        }
    }
    vi->HorVer.fbSizeX = 0x280;
    vi->HorVer.fbSizeY = (CurrTiming->acv * 2) & 0xFFFE;
    vi->HorVer.panPosX = 0;
    vi->HorVer.panPosY = 0;
    vi->HorVer.panSizeX = 0x280;
    vi->HorVer.panSizeY = (CurrTiming->acv * 2) & 0xFFFE;
    vi->HorVer.xfbMode = 0;
    vi->HorVer.wordPerLine = 0x28;
    vi->HorVer.std = 0x28;
    vi->HorVer.wpl = 0x28;
    vi->HorVer.xof = 0;
    vi->HorVer.black = 1;
    vi->HorVer.threeD = 0;
    OSInitThreadQueue(retraceQueue);
    __VIRegs[0x18] &= 0x7FFF;
    __VIRegs[0x1A] &= 0x7FFF;
    PreCB = 0;
    PostCB = 0;
    __OSSetInterruptHandler(0x18, __VIRetraceHandler);
    __OSUnmaskInterrupts(0x80);
}

/* Blocks the calling thread until the next vertical retrace occurs. */
void VIWaitForRetrace(void) {
    s32 intrEnabled;
    u32 startCount;

    intrEnabled = OSDisableInterrupts();
    startCount = retraceCount;
    do {
        OSSleepThread(&retraceQueue);
    } while (startCount == (u32) retraceCount);
    OSRestoreInterrupts(intrEnabled);
}

/* Computes the top/bottom field framebuffer addresses (and the right-eye pair in 3D mode)
 * from the pan position and writes them to the shadow registers. */
static void setFbbRegs(VIPositionInfo *hv, u32 *tfbb, u32 *bfbb, u32 *rtfbb, u32 *rbfbb) {
    extern u64 changed;
    u32 bytesPerLine, addr, swap;
    u32 shift;

    bytesPerLine = hv->wordPerLine << 5;
    addr = hv->bufAddr + (((hv->panPosX * 2) & 0xffffffe0) + bytesPerLine * hv->adjPanPosY);
    *tfbb = addr;
    if ((s32)hv->xfbMode != 0) *bfbb = *tfbb; else *bfbb = *tfbb + bytesPerLine;
    if (hv->adjDispPosY % 2 == 1) { swap = *tfbb; *tfbb = *bfbb; *bfbb = swap; }
    *tfbb &= 0x3fffffff; *bfbb &= 0x3fffffff;
    if (hv->threeD != 0) {
        bytesPerLine = hv->wordPerLine << 5;
        addr = hv->rbufAddr + (((hv->panPosX * 2) & 0xffffffe0) + bytesPerLine * hv->adjPanPosY);
        *rtfbb = addr;
        if ((s32)hv->xfbMode != 0) *rbfbb = *rtfbb; else *rbfbb = *rtfbb + bytesPerLine;
        if (hv->adjDispPosY % 2 == 1) { swap = *rtfbb; *rtfbb = *rbfbb; *rbfbb = swap; }
        *rtfbb &= 0x3fffffff; *rbfbb &= 0x3fffffff;
    }
    /* addresses at or above 16MB are programmed in 32-byte units */
    if (*tfbb < 0x1000000 && *bfbb < 0x1000000 && *rtfbb < 0x1000000 && *rbfbb < 0x1000000) shift = 0; else shift = 1;
    if (shift) { *tfbb >>= 5; *bfbb >>= 5; *rtfbb >>= 5; *rbfbb >>= 5; }
    regs[15] = *tfbb; changed |= 0x10000;
    regs[14] = (shift << 12) | ((*tfbb >> 16) | (hv->xof << 8)); changed |= 0x20000;
    regs[19] = *bfbb; changed |= 0x1000;
    regs[18] = *bfbb >> 16; changed |= 0x2000;
    if (hv->threeD != 0) {
        regs[17] = *rtfbb; changed |= 0x4000;
        regs[16] = *rtfbb >> 16; changed |= 0x8000;
        regs[21] = *rbfbb; changed |= 0x400;
        regs[20] = *rbfbb >> 16; changed |= 0x800;
    }
}

static void setVerticalRegs(u16 dispPosY, u16 dispSizeY, u8 equ, u16 acv, u16 prbOdd, u16 prbEven, u16 psbOdd, u16 psbEven, s32 black)
{
    extern volatile u64 changed;
    u16 *r = (u16 *)regs;
    u16 actualPrbOdd, actualPrbEven, actualPsbOdd, actualPsbEven, actualAcv, c, d;
    if (equ >= 10) { c = 1; d = 2; } else { c = 2; d = 1; }
    if (dispPosY % 2 == 0) {
        actualPrbOdd = prbOdd + d * dispPosY;
        actualPsbOdd = psbOdd + d * ((c * acv - dispSizeY) - dispPosY);
        actualPrbEven = prbEven + d * dispPosY;
        actualPsbEven = psbEven + d * ((c * acv - dispSizeY) - dispPosY);
    } else {
        actualPrbOdd = prbEven + d * dispPosY;
        actualPsbOdd = psbEven + d * ((c * acv - dispSizeY) - dispPosY);
        actualPrbEven = prbOdd + d * dispPosY;
        actualPsbEven = psbOdd + d * ((c * acv - dispSizeY) - dispPosY);
    }
    actualAcv = dispSizeY / c;
    if (black) {
        actualPrbOdd += 2 * actualAcv - 2;
        actualPrbEven += 2 * actualAcv - 2;
        actualPsbOdd += 2;
        actualPsbEven += 2;
        actualAcv = 0;
    }
    r[0] = (u16)((equ << 0) | (actualAcv << 4));
    changed |= (u64)1 << (63 - 0);
    r[7] = actualPrbOdd;
    changed |= (u64)1 << (63 - 7);
    r[6] = actualPsbOdd;
    changed |= (u64)1 << (63 - 6);
    r[9] = actualPrbEven;
    changed |= (u64)1 << (63 - 9);
    r[8] = actualPsbEven;
    changed |= (u64)1 << (63 - 8);
}

void VIFlush(void) {
    extern u32 shdwChangeMode;
    extern u32 changeMode;
    extern u64 shdwChanged;
    extern u64 changed;
    extern u16 shdwRegs[60];
    extern u32 flushFlag;
    s32 enabled;
    s32 bit;
    u64 val;

    enabled = OSDisableInterrupts();
    shdwChangeMode |= changeMode;
    changeMode = 0;
    shdwChanged |= changed;
    while ((val = changed) != 0) {
        bit = __cntlzw((u32)(val >> 32));
        if (bit < 32) {
        } else {
            bit = __cntlzw((u32)(val & 0xFFFFFFFF)) + 32;
        }
        shdwRegs[bit] = regs[bit];
        changed &= ~((u64)1 << (63 - bit));
    }
    flushFlag = 1;
    OSRestoreInterrupts(enabled);
}

extern s32 FBSet;

/* Sets the next XFB to display and updates the framebuffer registers. */
void VISetNextFrameBuffer(s32 fb) {
    VIStatics *vi = (VIStatics *)regs;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    vi->HorVer.bufAddr = fb;
    FBSet = 1;
    setFbbRegs(&vi->HorVer, &vi->HorVer.tfbb, &vi->HorVer.bfbb, &vi->HorVer.rtfbb, &vi->HorVer.rbfbb);
    OSRestoreInterrupts(enabled);
}

/* Enables or disables forced black output and reprograms the vertical timing registers to apply it. */
void VISetBlack(s32 black) {
    VIStatics *vi = (VIStatics *)regs;
    BOOL enable;
    VITimingInfo *t;

    enable = OSDisableInterrupts();
    vi->HorVer.black = black;
    t = vi->HorVer.timing;
    setVerticalRegs(vi->HorVer.adjDispPosY, vi->HorVer.dispSizeY, t->equ, t->acv, t->prbOdd, t->prbEven, t->psbOdd, t->psbEven, vi->HorVer.black);
    OSRestoreInterrupts(enable);
}

static inline u32 getCurrentHalfLine(void) {
    u32 hcount;
    u32 vcount0;
    u32 vcount;

    vcount = __VIRegs[22] & 0x7FF;
    do {
        vcount0 = vcount;
        hcount = __VIRegs[23] & 0x7FF;
        vcount = __VIRegs[22] & 0x7FF;
    } while (vcount0 != vcount);

    return ((vcount - 1) << 1) + ((hcount - 1) / CurrTiming->hlw);
}

/* Returns 1 if the video beam is in the first field (half line below the
   timing's halfLinesPerField), else 0. */
static s32 getCurrentFieldEvenOdd(void) {
    return (getCurrentHalfLine() < CurrTiming->numHalfLines) ? 1 : 0;
}
/* Returns the field the display will show next: the current field flipped, and flipped again
 * when the HorVer block's flag at +0xA is set (the same flag getCurrentFieldEvenOdd reads). */
s32 VIGetNextField(void) {
    s32 nextField;
    BOOL interrupts;

    interrupts = OSDisableInterrupts();
    nextField = getCurrentFieldEvenOdd();
    OSRestoreInterrupts(interrupts);
    return nextField ^ 1 ^ (HorVer.adjDispPosY & 1);
}

/* Returns the video interface's current scan line, wrapping the half-line count at the timing's per-field limit. */
u32 VIGetCurrentLine(void) {
    u32 halfLine;
    VITimingInfo *timing;
    BOOL interruptsWereEnabled;

    timing = CurrTiming;
    interruptsWereEnabled = OSDisableInterrupts();
    halfLine = getCurrentHalfLine();
    OSRestoreInterrupts(interruptsWereEnabled);
    if (halfLine >= timing->numHalfLines) {
        halfLine -= timing->numHalfLines;
    }
    return halfLine >> 1;
}

/* Returns the TV format (NTSC=0, PAL=1, MPAL/other=2) for the current VI mode; DEBUG/EURGB variants map onto their base format. */
s32 VIGetTvFormat(void) {
    s32 format;
    OSDisableInterrupts();
    switch (CurrTvMode_803C73AC) {
    case 3:
    case 0:
        format = 0;
        break;
    case 4:
    case 1:
        format = 1;
        break;
    case 5:
    case 2:
        format = CurrTvMode_803C73AC;
        break;
    }
    OSRestoreInterrupts();
    return format;
}
