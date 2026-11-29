#ifndef RADAR_BLIP_H
#define RADAR_BLIP_H

#include "common.h"

/* Radar blips (AttachThing.c): things that mark players and targets. They are drawn as
   sprites with a fill bar in the 3D views, and as icons on the HUD radar
   (InterfaceManager_DrawRadarBlips). */

#define RADAR_BLIP_HIDDEN 0x200 /* RadarBlip.flags */

typedef struct RadarBlipDef {
    u8 pad_00[2];
    u8 showBar;             /* 0x02 */
    u8 showSprite;          /* 0x03 */
    f32 spriteScale;        /* 0x04 */
    f32 spriteYOffset;      /* 0x08 */
    u8 pad_0C[8];
    u32 radarTexture;       /* 0x14 icon on the HUD radar */
    u32 spriteId;           /* 0x18 */
    u32 *radarColor;        /* 0x1C icon colour (RGBA) */
    u32 *color;             /* 0x20 blip colour (RGBA) */
} RadarBlipDef;

typedef struct RadarBlipVec { f32 x, y, z, w; } RadarBlipVec;

/* A thing of the radar blip pool. */
typedef struct RadarBlip {
    u8 pad_00[0x40];
    RadarBlipVec pos;       /* 0x40 */
    u8 pad_50[0x24];
    u32 flags;              /* 0x74 thing flags, RADAR_BLIP_HIDDEN */
    u8 pad_78[0x1C];
    void *owner;            /* 0x94: player it marks */
    u8 pad_98[0x18];
    RadarBlipDef *def;      /* 0xB0 */
    u32 unk_B4;             /* 0xB4 */
    f32 barFill;            /* 0xB8: 0..1 */
    u8 pad_BC[4];
    RadarBlipVec drawPos;   /* 0xC0 */
} RadarBlip;                /* 0xD0 */

#endif
