#ifndef GFX_H
#define GFX_H

#include "common.h"
#include <dolphin/gx.h>
#include "render.h" /* BillboardSprite, Gfx2DQuad, GfxShadedTri */

GfxShadedTri *Gfx_Begin_GroupTriShaded(u16 texture, u16 blendMode, u8 flags);
void Gfx_End_GroupTri(s32 numTris);

void Gfx_SetAmbientColor(GXColor color);
void Gfx_SetParallelLight(GXColor color, f32 *direction); /* direction NULL: keep the current one */

void Gfx_GetCameraPosition(f32 *pos);
void Gfx_TransformVector(f32 *point, f32 *screen); /* world point to screen x, y and depth */
void Gfx_Add2DSprite(f32 *screen, u16 texture, GXColor color, f32 size, u8 kind, f32 rotation);

#endif
