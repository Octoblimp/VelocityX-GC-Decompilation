/* ShowStats: frame timing statistics and the time bars. */

#include "common.h"

extern s32 Gfx_FontManager_AddFont(u16, u8, f32, f32, f32);
void ShowStats_Create(void);
void ShowStats_Release(void);
/* One frame's phase timings, filled by Release_Performance_Get/Diff. */
typedef struct TimeBar { u32 times[4]; } TimeBar;
void Performance_Start(void);
void ShowStats(void);
void Render_TimeBars(u32 *times);
void Release_Performance_Get(TimeBar *);
typedef struct TimeBarVertex {
    f32 pos[6];
    u8 rgba[4];
    u32 pad;
} TimeBarVertex;
typedef struct TimeBarRect {
    TimeBarVertex v[4];
    u16 texture;    /* 0x80: Gfx2DQuad layout (render.h) */
    u8 mode;        /* 0x82: blend mode, 0 = opaque */
} TimeBarRect;
void *memcpy();
void *World_GetGameData(void);
void *Gfx_Add2DRectangle(void);
void Gfx_BeginScene();
void Gfx_EndScene();
void Gfx_FlipBuffers();
void ShowStats_StartFrame();
void ShowStats_BeginScene();
void ShowStats_EndScene();
void *memset(void *, int, unsigned long);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
void Gfx_FontManager_ReleaseFont(s32);

/* .sbss comes out in reverse definition order. */
TimeBar *g_pActiveTimeBar;
s32 g_timeBarOn;
u32 g_debugDataFlag;
s32 debugFont;
u32 g_bDrawTimeBars;
/* Double-buffered: one frame is timed while the previous one is drawn. The DOL
   gives this unit 0x28 bytes of .bss (its only .bss object, and an 8-byte object
   would have gone to .sbss), so the two trailing words, unused by any surviving
   code, belong to this object. */
struct {
    TimeBar bar[2];
    u32 unk20[2];
} g_timeBar;

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on

void ShowStats_Init(void);
/* Creates the stats display by running its initialiser. */
void ShowStats_Create(void) {
    u32 pad[2]; /* stack padding needed to match the original frame */
    ShowStats_Init();
}

/* Sets up the debug stats font from the game data's font block and clears the time bars. */
void ShowStats_Init(void) {
    extern void Gfx_SetDebugFont(void);
    extern void *memset(void *, int, u32);
    DebugFontInfo *fontInfo;
    if (World_GetGameData() != NULL) {
        fontInfo = *(DebugFontInfo **)((u8 *)World_GetGameData() + 0xC8);
        g_debugDataFlag = 1;
        memset(g_timeBar.bar, 0, sizeof(g_timeBar.bar));
        g_timeBarOn = 0;
        if (fontInfo != NULL) {
            f32 width = fontInfo->fontWidth;
            f32 height = fontInfo->fontHeight;
            debugFont = Gfx_FontManager_AddFont((u16)fontInfo->fontId, fontInfo->fontFlags, width, height, fontInfo->fontSpacing);
            Gfx_SetDebugFont();
        }
    }
}

/* Releases the font used by the on-screen debug stats. */
void ShowStats_Release(void) {
    u32 pad[2];
    Gfx_FontManager_ReleaseFont(debugFont);
}

/* Flips to the other time bar buffer and starts timing a new frame. */
void ShowStats_StartFrame(void) {
    s32 nextBar = !g_timeBarOn;
    g_pActiveTimeBar = g_timeBar.bar + nextBar;
    g_timeBarOn = nextBar;
    Performance_Start();
    Release_Performance_Get(g_pActiveTimeBar);
}

/* Samples the performance counters for the finished frame, then begins the next scene. */
void ShowStats_BeginScene(void) {
    Release_Performance_Diff(g_pActiveTimeBar);
    Release_Performance_Get((TimeBar *)((u8 *)g_pActiveTimeBar + 4));
    Gfx_BeginScene();
}

/* Ends the frame: draws time bars if enabled, records per-phase performance timings, flips buffers and shows stats. */
void ShowStats_EndScene(void) {
    extern s32 g_TripleBufferSleepQTime;
    TimeBar *previousFrameBars = g_timeBar.bar + !g_timeBarOn;
    if (g_debugDataFlag != 0 && g_bDrawTimeBars != 0) {
        Render_TimeBars((u32 *)previousFrameBars);
    }
    Release_Performance_Diff((u8 *)g_pActiveTimeBar + 4);
    Release_Performance_Get((TimeBar *)((u8 *)g_pActiveTimeBar + 8));
    Gfx_EndScene();
    Release_Performance_Diff((u8 *)g_pActiveTimeBar + 8);
    ((s32 *)g_pActiveTimeBar)[3] = g_TripleBufferSleepQTime;
    Gfx_FlipBuffers();
    ShowStats();
    Performance_End();
}

/* Debug statistics display: stripped from the release build, so empty. */
void ShowStats(void) {
}

#pragma opt_propagation off
/* Draws the stacked time bar: four coloured segments whose widths are times[i] / 60
   (green, orange, blue, cyan), a white frame bar, and four tick marks. */
void Render_TimeBars(u32 *times)
{
  TimeBarVertex v[4];
  TimeBarRect *rect;
  f32 x;
  f32 x2;
  u32 i;
  f32 y;
  f32 left;
  v[0].pos[0] = (v[3].pos[0] = 50.0f);
  x = 50.0f + ((f32) (times[0] / 60));
  y = 23.0f;
  v[0].pos[1] = (v[1].pos[1] = y);
  v[2].pos[1] = (v[3].pos[1] = 15.0f + y);
  v[2].pos[2] = (v[3].pos[2] = 0.0f);
  v[1].pos[0] = (v[2].pos[0] = x);
  v[0].pos[2] = (v[1].pos[2] = 0.0f);
  v[0].pos[3] = (v[1].pos[3] = (v[2].pos[3] = (v[3].pos[3] = 1.0f)));
  v[0].pos[4] = (v[0].pos[5] = 0.0f);
  v[2].pos[4] = (v[2].pos[5] = (v[1].pos[4] = (v[3].pos[5] = 1.0f)));
  v[3].pos[4] = (v[1].pos[5] = 0.0f);
  v[0].rgba[0] = 0;
  v[0].rgba[2] = 0;
  v[0].rgba[1] = 0xFF;
  v[1].rgba[0] = 0;
  v[1].rgba[2] = 0;
  v[1].rgba[1] = 0xFF;
  v[2].rgba[0] = 0;
  v[2].rgba[2] = 0;
  v[2].rgba[1] = 0;
  v[3].rgba[0] = 0;
  v[3].rgba[2] = 0;
  v[3].rgba[1] = 0;
  v[0].rgba[3] = (v[1].rgba[3] = (v[2].rgba[3] = (v[3].rgba[3] = 0xFF)));
  rect = Gfx_Add2DRectangle();
  memcpy(rect, v, 0x80);
  rect->mode = 0;
  rect->texture = 0;
  v[0].pos[0] = (v[3].pos[0] = x);
  x = x + ((f32) (times[1] / 60));
  v[1].pos[0] = (v[2].pos[0] = x);
  v[0].rgba[0] = 0xFF;
  v[0].rgba[2] = 0;
  v[0].rgba[1] = 0x80;
  v[1].rgba[0] = 0xFF;
  v[1].rgba[2] = 0;
  v[1].rgba[1] = 0x80;
  v[2].rgba[0] = 0;
  v[2].rgba[2] = 0;
  v[2].rgba[1] = 0;
  v[3].rgba[0] = 0;
  v[3].rgba[2] = 0;
  v[3].rgba[1] = 0;
  rect = Gfx_Add2DRectangle();
  memcpy(rect, v, 0x80);
  rect->mode = 0;
  rect->texture = 0;
  v[0].pos[0] = (v[3].pos[0] = x);
  x2 = x + ((f32) (times[2] / 60));
  v[1].pos[0] = (v[2].pos[0] = x2);
  v[0].rgba[0] = 0;
  v[0].rgba[2] = 0xFF;
  v[0].rgba[1] = 0;
  v[1].rgba[0] = 0;
  v[1].rgba[2] = 0xFF;
  v[1].rgba[1] = 0;
  v[2].rgba[0] = 0;
  v[2].rgba[2] = 0;
  v[2].rgba[1] = 0;
  v[3].rgba[0] = 0;
  v[3].rgba[2] = 0;
  v[3].rgba[1] = 0;
  rect = Gfx_Add2DRectangle();
  memcpy(rect, v, 0x80);
  rect->mode = 0;
  rect->texture = 0;
  left = 50.0f;
  y = 40.0f;
  v[0].pos[0] = (v[3].pos[0] = left);
  v[0].pos[1] = (v[1].pos[1] = y);
  v[2].pos[1] = (v[3].pos[1] = 15.0f + y);
  v[1].pos[0] = (v[2].pos[0] = left + ((f32) (times[3] / 60)));
  v[0].rgba[0] = 0;
  v[0].rgba[1] = 0xFF;
  v[0].rgba[2] = 0xFF;
  v[1].rgba[0] = 0;
  v[1].rgba[1] = 0xFF;
  v[1].rgba[2] = 0xFF;
  v[2].rgba[0] = 0;
  v[2].rgba[1] = 0;
  v[2].rgba[2] = 0;
  v[3].rgba[0] = 0;
  v[3].rgba[1] = 0;
  v[3].rgba[2] = 0;
  rect = Gfx_Add2DRectangle();
  memcpy(rect, v, 0x80);
  rect->mode = 0;
  rect->texture = 0;
  left = 50.0f;
  v[0].pos[0] = (v[3].pos[0] = left);
  v[0].pos[1] = (v[1].pos[1] = 23.0f);
  v[2].pos[1] = (v[3].pos[1] = 55.0f);
  v[1].pos[0] = (v[2].pos[0] = 1.0f + left);
  v[0].rgba[0] = 0xFF;
  v[0].rgba[1] = 0xFF;
  v[0].rgba[2] = 0xFF;
  v[1].rgba[0] = 0xFF;
  v[1].rgba[1] = 0xFF;
  v[1].rgba[2] = 0xFF;
  v[2].rgba[0] = 0xFF;
  v[2].rgba[1] = 0xFF;
  v[2].rgba[2] = 0xFF;
  v[3].rgba[0] = 0xFF;
  v[3].rgba[1] = 0xFF;
  v[3].rgba[2] = 0xFF;
  rect = Gfx_Add2DRectangle();
  memcpy(rect, v, 0x80);
  rect->mode = 0;
  rect->texture = 0;
  for (i = 0; i < 4; i++)
  {
    x2 = 50.0f + (16666.666f / ((f32) (0xF0 >> i)));
    v[0].pos[0] = (v[3].pos[0] = x2);
    v[1].pos[0] = (v[2].pos[0] = 2.0f + x2);
    rect = Gfx_Add2DRectangle();
    memcpy(rect, v, 0x80);
    rect->mode = 0;
    rect->texture = 0;
  }

}
