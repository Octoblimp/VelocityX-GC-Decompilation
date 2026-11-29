#include <dolphin/card.h>
#include <dolphin/dvd.h>
#include <dolphin/os.h>
#include <dolphin/pad.h>
#include <dolphin/vi.h>

/* GameCube platform layer: entry point, video and thread setup.
   The memory and video setup follows the SDK's DEMOInit.c. */

/* This file was built with read-only string literals and with register save/restore
   done by lmw/stmw. */
#pragma readonly_strings on
#pragma use_lmw_stmw on

#define THREAD_STACK_SIZE 0x5000

s8 Main_Init(void);
s8 Main_Loop(void);
void Main_Shutdown(void);
void Main_Shutdown_NGC(void);
void InitMem(void);
void InitRenderMode(GXRenderModeObj *mode);
void InitVI(void);
s32 Gfx_CreateView(s32 parent, s32 width, s32 height, s32 bpp, s32 x, s32 y);
void srand(u32 seed);
s32 time(s32 *t);

extern OSTime g_resetTicks; /* when the game started, for telling early resets */
extern s32 m_cd_drive_status;
extern s8 g_bBlockReset;
extern GXRenderModeObj *rmode;
extern GXRenderModeObj rmodeobj;
extern u32 g_frameBuffer1;
extern u32 g_frameBuffer2;
extern u32 g_currentBuffer;

s32 g_viewID = -1;
s32 m_reset;    /* the reset button was pressed */
static u32 m_ilpreset; /* reset to the IPL menu rather than restart the game */
s32 shithack;
u8 NGC_Thread_On;
static OSThread Thread;
static u8 ThreadStack[THREAD_STACK_SIZE];

void Dprintf(const char *fmt, ...);

s32 main(void) {
    s32 running = 1;
    OSTime now;

    g_resetTicks = 0;
    shithack = 0;
    OSInit();
    OSInitFastCast();
    DVDInit();
    VIInit();
    PADInit();
    CARDInit();
    InitRenderMode(rmode);
    InitMem();
    srand(time(NULL));
    if (Main_Init() == 0) {
        return 0;
    }
    Dprintf("Main Init\n");
    m_ilpreset = 0;
    m_reset = 0;
    /* backdated so that a reset in the first moments counts as early */
    g_resetTicks = OSGetTime() - OS_TIMER_CLOCK * 10;
    while (running) {
        m_cd_drive_status = DVDGetDriveStatus();
        if (Main_Loop() == 0) {
            running = 0;
        }
        if (m_reset && !g_bBlockReset && !OSGetResetButtonState()) {
            VISetBlack(TRUE);
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            VIFlush();
            VIWaitForRetrace();
            now = OSGetTime() - g_resetTicks;
            if (now / OS_TIMER_CLOCK < 8) {
                OSResetSystem(OS_RESET_HOTRESET, 0, FALSE);
            }
            if (m_ilpreset == 0) {
                OSResetSystem(OS_RESET_RESTART, 0, FALSE);
            } else {
                OSResetSystem(OS_RESET_HOTRESET, 0, TRUE);
            }
        }
        shithack = 1;
    }
    Dprintf("Main Shutdown\n");
    Main_Shutdown();
    Main_Shutdown_NGC();
    return 1;
}

/* Resets to the IPL menu at the end of the frame. */
void ForceIPLReset(void) {
    m_ilpreset = 1;
    m_reset = 1;
}

s32 Init_Display(void) {
    g_viewID = Gfx_CreateView(0, 640, 480, 16, 0, 0);
    return g_viewID >= 0;
}

void Main_Shutdown_NGC(void) {
}

s32 RunThread(void *(*func)(void *)) {
    BOOL enabled;

    OSCreateThread(&Thread, func, NULL, ThreadStack + THREAD_STACK_SIZE, THREAD_STACK_SIZE, 16,
                   OS_THREAD_ATTR_DETACH);
    enabled = OSDisableInterrupts();
    OSResumeThread(&Thread);
    OSRestoreInterrupts(enabled);
    NGC_Thread_On = 1;
    return 1;
}

s8 isInThread(void) {
    return &Thread == OSGetCurrentThread();
}

void EndThread(void) {
    u8 exitValue[8];

    OSExitThread(exitValue);
    NGC_Thread_On = 0;
}

void TextureManager_ReleaseCache(void) {
}

/* Puts the two frame buffers at the bottom of the arena and makes a heap of the rest. */
void InitMem(void) {
    void *arenaLo;
    void *arenaHi;
    u32 fbSize;

    arenaLo = OSGetArenaLo();
    arenaHi = OSGetArenaHi();

    fbSize = VIPadFrameBufferWidth(rmode->fbWidth) * rmode->xfbHeight * (u32)VI_DISPLAY_PIX_SZ;
    g_frameBuffer1 = OSRoundUp32B((u32)arenaLo);
    g_frameBuffer2 = OSRoundUp32B(g_frameBuffer1 + fbSize);
    g_currentBuffer = g_frameBuffer2;

    arenaLo = (void *)OSRoundUp32B(g_frameBuffer2 + fbSize);
    OSSetArenaLo(arenaLo);

    arenaLo = OSGetArenaLo();
    arenaHi = OSGetArenaHi();
    arenaLo = OSInitAlloc(arenaLo, arenaHi, 1);
    OSSetArenaLo(arenaLo);

    arenaLo = (void *)OSRoundUp32B(arenaLo);
    arenaHi = (void *)OSRoundDown32B(arenaHi);

    OSSetCurrentHeap(OSCreateHeap(arenaLo, arenaHi));
    OSSetArenaLo(arenaLo = arenaHi);
}

void InitRenderMode(GXRenderModeObj *mode) {
    if (mode != NULL) {
        rmode = mode;
    } else {
        switch (VIGetTvFormat()) {
        case VI_NTSC:
            rmode = &GXNtsc480IntDf;
            break;
        case VI_PAL:
            rmode = &GXPal528IntDf;
            break;
        case VI_MPAL:
            rmode = &GXMpal480IntDf;
            break;
        default:
            OSPanic("Main_NGC.c", 366, "DEMOInit: invalid TV format\n"); /* OSHalt */
            break;
        }
        GXAdjustForOverscan(rmode, &rmodeobj, 0, 16);
        rmode = &rmodeobj;
    }
    VIConfigure(rmode);
    InitVI();
}

void InitVI(void) {
    VISetNextFrameBuffer((void *)g_frameBuffer1);
    g_currentBuffer = g_frameBuffer2;
    VIFlush();
    VIWaitForRetrace();
    if (rmode->viTVmode & 1) { /* non-interlaced */
        VIWaitForRetrace();
    }
}

void GetSystemDate(s32 *year, s32 *month, s32 *day, s32 *hour, s32 *minute) {
    OSCalendarTime date;

    OSTicksToCalendarTime(OSGetTime(), &date);
    *year = date.year;
    *month = date.mon + 1;
    *day = date.mday;
    *hour = date.hour;
    *minute = date.min;
}
