/* Trails: the fading ribbons drawn behind things. */

#include "common.h"

void Trail_Create(void);
typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;
void Gfx_End_GroupTri(s32);
extern f32 g_fDeltaTimeSec;
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);

/* The compiler settings this code was built with. */
#pragma use_lmw_stmw on

void Trail_Init(void);
/* Creates a trail by running its initialisation. */
void Trail_Create(void) {
    Trail_Init();
}

/* Clears the active flag of every trail slot (1000 entries of 24 words) and resets the trail allocator and its timer. */
void Trail_Init(void) {
    extern s32 g_TrialData[24000];
    extern s32 g_nextTrail;
    extern f32 g_trailTimer;
    s32 i;
    s32 *entry;
    for (i = 0; i < 1000; i++) {
        entry = &g_TrialData[i * 24];
        entry[20] = 0;
    }
    g_nextTrail = 0;
    g_trailTimer = 0.0f;
}

extern s32 g_TrialData[24000];
extern f32 g_trailTimer;
extern s32 g_nextTrail;
extern f32 g_trailTimer;
extern s32 g_TrialData[24000];
extern u32 g_iDeltaTimeMS;
extern s32 g_nextTrail;
extern f32 DistanceXYZ(f32 *, f32 *, f32 *);
void Trail_Heartbeat(void) {
 s32 *trailEntry;
 s32 entryIndex;
 u32 elapsedMs = g_iDeltaTimeMS;
 /* Age active trail entries and fade their alpha over the last 2 s of life. */
 for(entryIndex=0;entryIndex<1000;entryIndex++) {
 trailEntry = g_TrialData + entryIndex*24;
  if(trailEntry[20]>0) {
   trailEntry[20]-=elapsedMs;
   if(trailEntry[20]<=0) trailEntry[20]=0;
   else if(trailEntry[20]<2000) {
    u32 fadeWidth=(trailEntry[20]<<7)/2000;
    if(fadeWidth<(u32)trailEntry[3]) trailEntry[3]=fadeWidth;
   }
  }
 }
 if(g_trailTimer>0.06666667f) g_trailTimer-=0.06666667f;
 g_trailTimer+=g_fDeltaTimeSec;
}

void Trail_Render(void) {
    typedef struct TrailEntry {
        u8 vertexData[0x50];
        s32 life;           /* ms left; the alpha fades over the last 2 s */
        u8 pad54[8];
        u16 texture;
        u16 linked;
    } TrailEntry;
    extern s32 g_TrialData[24000];
    TrailEntry *entry;
    u32 i;
    u16 previous;
    u32 count;
    s32 buffer;
    count = 0;
    previous = 0xFFFF;
    buffer = 0;
    for (i = 0; i < 1000U; i++) {
        entry = (TrailEntry *)g_TrialData + i;
        if (entry->life > 0 && entry->linked != 0) {
            if (previous != entry->texture) {
                if (count != 0) {
                    Gfx_End_GroupTri(count);
                    count = 0;
                }
                buffer = Gfx_Begin_GroupQuadFlat(entry->texture, 7, 0);
                previous = entry->texture;
            }
            MemCpy32((void *)buffer, entry, 0x50);
            buffer += 0x50;
            count++;
        }
    }
    if (count != 0) Gfx_End_GroupTri(count);
}


void Trail_AddSegment(u32 *trailHandle, void *posArg, void *dirArg, f32 widthB, f32 widthA, s16 texture, CoronaColor colorArg, s32 life) {
    typedef struct TrailSeg {
        u32 color[4];
        f32 a[3];
        f32 t0;
        f32 b[3];
        f32 t1;
        f32 p0[4];
        f32 p1[4];
        s32 life;           /* ms left; the alpha fades over the last 2 s */
        u8 pad54[8];
        s16 texture;
        u16 linked;
    } TrailSeg;
    f32 dist;
    f32 *pos = (f32 *)posArg;
    f32 *dir = (f32 *)dirArg;
    u8 *color = (u8 *)&colorArg;
    u32 id = *trailHandle;
    u8 *lk;
    s32 n;
    TrailSeg *e;

    if (id < 0xFFFFFFFF) {
        if (g_trailTimer > 0.06666667f) {
            n = id;
            lk = (u8 *)g_TrialData + 0x5e;
            if (*(u16 *)(lk + id * 0x60) == 1) {
                n = 1000;
                while (n-- > 0) {
                    if ((u32)g_nextTrail == 1000) {
                        g_nextTrail = 0;
                    }
                    if (((TrailSeg *)g_TrialData)[g_nextTrail++].life == 0) {
                        n = g_nextTrail - 1;
                        break;
                    }
                }
                if (n == 0) {
                    *trailHandle = -1;
                    return;
                }
                e = (TrailSeg *)g_TrialData;
                e[n].life = life << 4;
                e[n].texture = texture;
                e[n].color[0] = color[0];
                e[n].color[1] = color[1];
                e[n].color[2] = color[2];
                e[n].color[3] = color[3];
                e[n].t0 = e[id].t1;
                MemCpy32(e[n].a, e[id].p0, 0x10);
                MemCpy32(e[n].b, e[id].p1, 0x10);
            }
            e = (TrailSeg *)&g_TrialData[n * 24];
            e->p0[0] = widthA * dir[2] + pos[0];
            e->p0[1] = pos[1];
            e->p0[2] = pos[2] - widthA * dir[0];
            e->p1[0] = pos[0] - widthB * dir[2];
            e->p1[1] = pos[1];
            e->p1[2] = widthB * dir[0] + pos[2];
            DistanceXYZ(e->a, e->p0, &dist);
            e = (TrailSeg *)g_TrialData;
            e[n].t1 = 0.5f * dist + e[n].t0;
            if (e[n].t0 >= 16.0f) {
                e[n].t0 -= 16.0f;
                e[n].t1 -= 16.0f;
            }
            *(u16 *)(lk + n * 0x60) = 1;
            *trailHandle = n;
        }
        return;
    }
    n = 1000;
    while (n-- > 0) {
        if ((u32)g_nextTrail == 1000) {
            g_nextTrail = 0;
        }
        if (((TrailSeg *)g_TrialData)[g_nextTrail++].life == 0) {
            n = g_nextTrail - 1;
            break;
        }
    }
    if (n == 0) {
        *trailHandle = -1;
        return;
    }
    e = (TrailSeg *)g_TrialData;
    e[n].linked = 0;
    e[n].life = life << 4;
    e[n].texture = texture;
    e[n].color[0] = color[0];
    e[n].color[1] = color[1];
    e[n].color[2] = color[2];
    e[n].color[3] = color[3];
    e[n].t0 = 0.0f;
    e[n].a[0] = widthA * dir[2] + pos[0];
    e[n].a[1] = pos[1];
    e[n].a[2] = pos[2] - widthA * dir[0];
    e[n].b[0] = pos[0] - widthB * dir[2];
    e[n].b[1] = pos[1];
    e[n].b[2] = widthB * dir[0] + pos[2];
    *trailHandle = n;
}
