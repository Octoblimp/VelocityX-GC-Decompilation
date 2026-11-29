/* AttachThing / AttachGeometry: sprites, coronas and geometry carried on another thing
   (slaves), animated by colour and scale keys. RadarBlip: markers over players in the 3D views. */

#include "common.h"
#include "colorkey.h"
#include "gfx.h"
#include "physical_object.h"
#include "RandomNumberGenerator.h"
#include "GameSettings.h"
#include "radar_blip.h"

#define DEG_TO_RAD 0.017453292f

#define ATTACH_KEYS_STATIC  0x4000      /* no key track has more than one key: skip Move */
#define ATTACH_OCCLUDED     0x20        /* corona hidden behind something */
#define ATTACH_HIDDEN       0x10

#define ATTACH_DRAW_BILLBOARD   0       /* AttachDef.drawType */
#define ATTACH_DRAW_CORONA      1
#define ATTACH_KIND_DIRECTIONAL 1       /* AttachDef.kind: only seen from in front */

#define CORONA_RAYTEST_MS   100

typedef struct Vec4Words { s32 w[4]; } Vec4Words;
typedef struct { f32 x, y, z, w; } __attribute__((aligned(16))) AlignedVec4;

/* Output of ExtractScaleKey. */

typedef struct AttachRange {
    u8 pad_00[0x10];
    f32 min;                    /* 0x10 */
    f32 max;                    /* 0x14 */
} AttachRange;

typedef struct AttachCone {
    f32 axis[4];                /* 0x00 */
    f32 angleDeg;               /* 0x10 */
} AttachCone;

/* What an attachment is made from (script data). */
typedef struct AttachDef {
    u8 drawType;                /* 0x00 ATTACH_DRAW_* */
    u8 flareType;               /* 0x01 */
    u8 kind;                    /* 0x02 ATTACH_KIND_* */
    u8 pad_03[5];
    u32 texture;                /* 0x08 (AttachGeometry: the geometry) */
    ColorKeyList scaleBKeys;    /* 0x0C */
    ColorKeyList scaleAKeys;    /* 0x14 */
    ColorKeyList colorKeys;     /* 0x1C (AttachGeometry: count != 0 = tint with the colour) */
    f32 *fadeRange;             /* 0x24 corona: near, far */
    AttachCone *cone;           /* 0x28 */
    AttachRange *startRange;    /* 0x2C (AttachGeometry: the spin axis) */
} AttachDef;

typedef struct AttachDesc {
    AttachDef *def;             /* 0x00 */
    u8 pad_04[0xC];
    Vec4Words position;         /* 0x10 */
    u32 useGeometry;            /* 0x20 */
    u32 param;                  /* 0x24 */
} AttachDesc;

typedef struct AttachThing {
    f32 direction[3];           /* 0x00 */
    u8 pad_0C[0x34];
    Vec4Words position;         /* 0x40 */
    f32 rotation[4];            /* 0x50 quaternion */
    u8 pad_60[0x14];
    u32 flags;                  /* 0x74 */
    u8 pad_78[0x14];
    u8 *vtable;                 /* 0x8C */
    u8 pad_90[4];
    u32 param;                  /* 0x94 */
    u8 pad_98[0x18];
    f32 coneCos;                /* 0xB0 */
    AttachDef *def;             /* 0xB4 */
    s32 life;                   /* 0xB8 corona: ms to the next visibility ray test */
    f32 scale;                  /* 0xBC corona: intensity */
    f32 startValue;             /* 0xC0 AttachGeometry: spin rate, degrees per second */
    u8 pad_C4[0xC];
    ScaleKeyState scaleA;       /* 0xD0 [0] = sprite size */
    ScaleKeyState scaleB;       /* 0x100 [0] = flare scale */
    ColorKeyState color;        /* 0x130 */
} AttachThing;


typedef struct CoronaColor { u8 r, g, b, a; } CoronaColor;

extern void *g_attachVTable[];
extern void *g_attachGeometryVTable[];
extern s32 g_iDeltaTimeMS;
extern f32 g_fDeltaTimeMS;
extern f32 g_fDeltaTimeSec;

s32 Thing_Init();
void Thing_Release();
s32 ViewManager_GetViewFormat(void);
s8 RayHitsTerrainAndObjects(void *, void *, void *, void *);
void ExtractScaleKey(void *keys, void *state, f32 dt);
void Gfx_SetWorldMatrix(s32);
void Gfx_AddCorona(f32 *, u16, CoronaColor, f32, f32, u8);
void *Gfx_AddBillBoardSprite(u16);
void Gfx_SetBaseColor(void *);
void Gfx_EnableState(s32);
void Gfx_DisableState(s32);
void Gfx_DrawGeometry_QuaternionScalePos(void *, void *, void *, void *);
void PSVECSubtract(void *, void *, void *);
void PSVECNormalize(void *, void *);
f32 PSVECSquareMag(void *);
f32 PSVECDotProduct(void *, void *);
void XformVec(void *, void *, void *);
void XformVecOrientation(void *, void *, void *);
void GenerateQuaternion(void *, void *, f32);
void QuaternionMult(void *, void *, void *);
f64 cos(f64);

s32 AttachThing_Init(AttachThing *self, AttachDesc *desc) {
    AttachRange *range;
    AttachDef *def;

    Thing_Init(self);
    self->param = desc->param;
    self->position = desc->position;
    self->def = desc->def;
    self->scaleB.reset = 1;
    self->scaleA.reset = 1;
    self->color.reset = 1;
    range = self->def->startRange;
    if (range != 0) {
        self->startValue = RandomAdd(range->min, range->max);
    }
    def = self->def;
    if (def->colorKeys.count <= 1 && def->scaleAKeys.count <= 1 && def->scaleBKeys.count <= 1) {
        self->flags |= ATTACH_KEYS_STATIC;
    }
    def = self->def;
    if (def->kind == ATTACH_KIND_DIRECTIONAL) {
        self->coneCos = cos(DEG_TO_RAD * def->cone->angleDeg);
    }
    ExtractColorKey(&self->def->colorKeys, &self->color, 0.0f);
    ExtractScaleKey(&self->def->scaleAKeys, &self->scaleA, 0.0f);
    ExtractScaleKey(&self->def->scaleBKeys, &self->scaleB, 0.0f);
    self->flags |= 0x400000;
    self->flags |= 2;
    self->life = 100;
    self->scale = 1.0f;
    self->direction[0] = 0.0f;
    self->direction[1] = 0.0f;
    self->direction[2] = 1.0f;
    if (desc->useGeometry != 0) {
        self->vtable = (u8 *)g_attachGeometryVTable;
    } else {
        self->vtable = (u8 *)g_attachVTable;
    }
    return 1;
}

s32 AttachThing_Move(AttachThing *self) {
    AttachDef *def;
    if (!(self->flags & ATTACH_KEYS_STATIC)) {
        def = self->def;
        ExtractColorKey(&def->colorKeys, &self->color, g_fDeltaTimeMS);
        def = self->def;
        ExtractScaleKey(&def->scaleAKeys, &self->scaleA, g_fDeltaTimeMS);
        def = self->def;
        ExtractScaleKey(&def->scaleBKeys, &self->scaleB, g_fDeltaTimeMS);
    }
    return 1;
}

/* Draws the corona glow: hidden beyond its far range, ray-tested against the camera every
   CORONA_RAYTEST_MS, and faded out between the near and the far range. */
void AttachThing_DrawCorona(AttachThing *thing) {
    AlignedVec4 viewPos;
    AlignedVec4 camPos;
    AlignedVec4 toCamDir;
    f32 hitDist;
    CoronaColor color;
    f32 far, near, z, scale;
    f32 *range;

    if ((u32)ViewManager_GetViewFormat() > 1) {
        Thing_Release(thing);
        return;
    }
    range = thing->def->fadeRange;
    far = range[1];
    near = range[0];
    Gfx_TransformVector((f32 *)&thing->position, &viewPos.x);
    z = viewPos.w;
    if (z < 0.0f) return;
    if (z > far) return;
    thing->life = thing->life - g_iDeltaTimeMS;
    if (thing->life < 0) {
        hitDist = 1.0f;
        Gfx_GetCameraPosition(&camPos.x);
        PSVECSubtract(&thing->position, &camPos, &toCamDir);
        thing->life = CORONA_RAYTEST_MS;
        if (RayHitsTerrainAndObjects(&camPos, &toCamDir, &hitDist, 0)) {
            thing->flags |= ATTACH_OCCLUDED;
            return;
        }
        thing->flags &= ~ATTACH_OCCLUDED;
    }
    if (thing->flags & ATTACH_OCCLUDED) return;
    if (z > near) {
        scale = thing->scale * (1.0f - (z - near) / (far - near));
    } else {
        scale = thing->scale;
    }
    color.r = thing->color.color[0] * scale;
    color.g = thing->color.color[1] * scale;
    color.b = thing->color.color[2] * scale;
    color.a = thing->color.color[3];
    Gfx_AddCorona(&viewPos.x, thing->def->texture, color,
                  thing->scaleA.scale[0], thing->scaleB.scale[0], thing->def->flareType);
}

void AttachThing_Draw(AttachThing *thing) {
    BillboardSprite *spr;
    AttachDef *def;

    if (!(thing->flags & ATTACH_HIDDEN)) {
        Gfx_SetWorldMatrix(0);
        def = thing->def;
        switch (def->drawType) {
        case ATTACH_DRAW_BILLBOARD:
            spr = Gfx_AddBillBoardSprite((u16)def->texture);
            spr->blendMode = thing->def->flareType;
            spr->rgba = *(s32 *)thing->color.color;
            spr->rotation = thing->scaleB.scale[0];
            spr->size = thing->scaleA.scale[0];
            spr->pos[0] = ((f32 *)&thing->position)[0];
            spr->pos[1] = ((f32 *)&thing->position)[1];
            spr->pos[2] = ((f32 *)&thing->position)[2];
            break;
        case ATTACH_DRAW_CORONA:
            AttachThing_DrawCorona(thing);
            break;
        }
    }
}

/* Draws the geometry, tinted with the key colour when the def has colour keys. */
void AttachGeometry_Draw(AttachThing *obj) {
    u32 pad[2];
    u32 color;
    AttachDef *def;
    void *geometry;

    def = obj->def;
    geometry = (void *)def->texture;
    if (def->colorKeys.count != 0) {
        color = *(u32 *)obj->color.color;
        Gfx_SetBaseColor(&color);
        Gfx_EnableState(0x10);
    }
    obj->scaleA.scale[3] = 1.0f;
    Gfx_DrawGeometry_QuaternionScalePos(geometry, obj->rotation, obj->scaleA.scale, &obj->position);
    Gfx_DisableState(0x10);
}

/* Animates the keys and spins the geometry around its axis. */
s32 AttachGeometry_Move(AttachThing *self) {
    f32 axisAngle[4];
    register f32 spinScale;
    Vec4Words rotated;

    ExtractColorKey(&self->def->colorKeys, &self->color, g_fDeltaTimeMS);
    ExtractScaleKey(&self->def->scaleAKeys, &self->scaleA, g_fDeltaTimeMS);
    spinScale = DEG_TO_RAD * self->startValue;
    GenerateQuaternion(self->def->startRange, axisAngle, spinScale * g_fDeltaTimeSec);
    QuaternionMult(axisAngle, self->rotation, &rotated);
    *(Vec4Words *)self->rotation = rotated;
    return 1;
}

/* Moves a slave with its parent's transform; a directional one is hidden when the camera
   is outside its cone and otherwise gets how directly it faces the camera. */
void AttachThing_SlaveTransform(PhysicalObject *thing, void *transform) {
    typedef struct { u32 a, b, c, d; } V4;
    V4 position;
    AlignedVec4 cameraPosition;
    AlignedVec4 viewDirection;
    AlignedVec4 localAxis;
    f32 viewDot;
    f32 viewLimit;
    f32 distanceSquared;
    AttachDef *def;

    position = *(V4 *)thing->position;
    XformVec(transform, &position, thing->position);
    def = thing->attachData;
    if (def->kind == ATTACH_KIND_DIRECTIONAL) {
        thing->flags &= ~ATTACH_HIDDEN;
        Gfx_GetCameraPosition(&cameraPosition.x);
        PSVECSubtract(thing->position, &cameraPosition, &viewDirection);
        distanceSquared = PSVECSquareMag(&viewDirection);
        if (distanceSquared) {
            PSVECNormalize(&viewDirection, &viewDirection);
        }
        XformVecOrientation(transform, ((AttachDef *)thing->attachData)->cone, &localAxis);
        viewDot = -PSVECDotProduct(&localAxis, &viewDirection);
        viewLimit = thing->attachViewDotLimit;
        if (viewDot < viewLimit) {
            thing->flags |= ATTACH_HIDDEN;
            return;
        }
        thing->attachViewDot = (viewDot - viewLimit) / (1.0f - viewLimit);
    }
}

/* 1 if the thing's def lies in [rangeStart, rangeEnd), i.e. in data being unloaded. */
s32 AttachThing_Invalidate(AttachThing *thing, u32 rangeStart, u32 rangeEnd) {
    u32 value;

    value = (u32)thing->def;
    if (value >= rangeStart) {
        if (value < rangeEnd) {
            return 1;
        }
    }
    return 0;
}

/* ---- RadarBlip ---- */

#define MAX_VIEWS           5
#define STATE_GAMEPLAY      5
#define BAR_WIDTH           24.0f

typedef struct { f32 x, y, z, w; } RBPos;
typedef struct { f32 x, y, z, w; } __attribute__((aligned(16))) RBVec4;

typedef struct RadarBlipInit {
    RadarBlipDef *def;      /* 0x00 */
    u8 pad_04[0xC];
    RadarBlipVec pos;       /* 0x10 */
} RadarBlipInit;


extern s32 g_pauseState;
extern u8 g_CurrentViews;   /* bit per active view */

s8 Player_IsHuman(void *);
s32 StateManager_CurrState(void);
void Gfx_SetRenderWindow(s32);
s8 isInWindow(void *);
Gfx2DQuad *Gfx_Add2DRectangleRenderWindow(void);

s32 RadarBlip_Init(RadarBlip *blip, RadarBlipInit *init) {
    Thing_Init(blip, 0);
    blip->pos = init->pos;
    blip->def = init->def;
    blip->unk_B4 = 0;
    blip->barFill = 1.0f;
    if (blip->def->showSprite == 0) {
        blip->flags |= RADAR_BLIP_HIDDEN;
    }
    return 1;
}

s32 RadarBlip_Move(RadarBlip *blip) {
    blip->drawPos = blip->pos;
    return 1;
}

/* Projects the blip into every active view, then queues its sprite (faded with distance)
   and its fill bar. With one view, only blips of human players show during gameplay. */
void RadarBlip_Draw(RadarBlip *blip) {
    Gfx2DQuad *quad;
    f32 barSize;
    u32 singleView = 0;
    u32 view;
    RBPos worldPos __attribute__((aligned(16)));
    RBVec4 screenPos;
    RBVec4 spritePos;
    RBVec4 boxPos;
    GXColor color;

    worldPos = *(RBPos *)&blip->pos;
    if (g_CurrentViews == 1 && !((blip->owner == NULL || (!Player_IsHuman(blip->owner) &&
                                 !GameSettings_GetCodeVariable(0x198, 0))) && StateManager_CurrState() == STATE_GAMEPLAY)) {
        return;
    }
    if (g_CurrentViews == 1) {
        singleView = 1;
        worldPos.y += 6.0f;
    } else {
        worldPos.y += 3.0f;
    }
    for (view = 0; view < (singleView ? 1 : MAX_VIEWS); view++) {
        if (!(g_CurrentViews & (1 << view))) continue;
        Gfx_SetRenderWindow(view);
        Gfx_SetWorldMatrix(0);
        Gfx_TransformVector(&worldPos.x, &screenPos.x);
        if (!(screenPos.w > 10.0f)) continue;
        color = *(GXColor *)blip->def->color;
        if (!isInWindow(&screenPos)) continue;
        if (screenPos.w < 250.0f) {
            f32 t = (screenPos.w - 50.0f) / 200.0f;
            color.a = t * color.a;
        }
        spritePos = screenPos;
        spritePos.y -= blip->def->spriteYOffset;
        if (blip->def->showSprite && screenPos.w > 50.0f) {
            Gfx_Add2DSprite(&spritePos.x, blip->def->spriteId, color, blip->def->spriteScale, 5, 3.1415927f);
        }
        boxPos = screenPos;
        boxPos.y -= 12.0f;
        boxPos.x -= 12.0f;
        if (!blip->def->showBar || (u32)g_pauseState != 0) continue;
        barSize = BAR_WIDTH * blip->barFill;
        if (barSize > BAR_WIDTH) {
            barSize = BAR_WIDTH;
        } else if (barSize < 1.0f) {
            barSize = 0.0f;
        }
        {
        /* the filled part, green with the blip's alpha */
        GXColor fill = {0x00, 0xFF, 0x00, 0x00};
        fill.a = color.a;
        quad = Gfx_Add2DRectangleRenderWindow();
        quad->vtx[0].x = boxPos.x + barSize; quad->vtx[0].y = boxPos.y - 6.0f; quad->vtx[0].z = boxPos.z;
        quad->vtx[1].x = boxPos.x; quad->vtx[1].y = boxPos.y - 6.0f; quad->vtx[1].z = boxPos.z;
        quad->vtx[3].x = boxPos.x + barSize; quad->vtx[3].y = boxPos.y - 11.0f; quad->vtx[3].z = boxPos.z;
        quad->vtx[2].x = boxPos.x; quad->vtx[2].y = boxPos.y - 11.0f; quad->vtx[2].z = boxPos.z;
        quad->vtx[0].v = 0.0f; quad->vtx[0].u = 0.0f;
        quad->vtx[3].v = 1.0f; quad->vtx[1].u = 1.0f;
        quad->vtx[2].v = 1.0f; quad->vtx[2].u = 1.0f;
        quad->vtx[1].v = 0.0f; quad->vtx[3].u = 0.0f;
        quad->vtx[3].color.rgba = fill;
        quad->vtx[2].color.rgba = quad->vtx[3].color.rgba;
        quad->vtx[1].color.rgba = quad->vtx[2].color.rgba;
        quad->vtx[0].color.rgba = quad->vtx[1].color.rgba;
        quad->mode = 0;
        quad->texture = 0xFFFF; /* untextured */
        }
        {
        /* the empty rest of the bar, opaque red */
        GXColor empty = {0xFF, 0x00, 0x00, 0xFF};
        quad = Gfx_Add2DRectangleRenderWindow();
        {
            f32 w = BAR_WIDTH;
            quad->vtx[0].x = boxPos.x + barSize; quad->vtx[0].y = boxPos.y - 6.0f; quad->vtx[0].z = boxPos.z;
            quad->vtx[1].x = boxPos.x + w; quad->vtx[1].y = boxPos.y - 6.0f; quad->vtx[1].z = boxPos.z;
            quad->vtx[3].x = boxPos.x + barSize; quad->vtx[3].y = boxPos.y - 11.0f; quad->vtx[3].z = boxPos.z;
            quad->vtx[2].x = boxPos.x + w; quad->vtx[2].y = boxPos.y - 11.0f; quad->vtx[2].z = boxPos.z;
        }
        quad->vtx[0].v = 0.0f; quad->vtx[0].u = 0.0f;
        quad->vtx[3].v = 1.0f; quad->vtx[1].u = 1.0f;
        quad->vtx[2].v = 1.0f; quad->vtx[2].u = 1.0f;
        quad->vtx[1].v = 0.0f; quad->vtx[3].u = 0.0f;
        quad->vtx[3].color.rgba = empty;
        quad->vtx[2].color.rgba = quad->vtx[3].color.rgba;
        quad->vtx[1].color.rgba = quad->vtx[2].color.rgba;
        quad->vtx[0].color.rgba = quad->vtx[1].color.rgba;
        quad->mode = 0;
        quad->texture = 0xFFFF; /* untextured */
        }
    }
}

void Thing_PreMove();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransformQuaternionOnly();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* Thing method tables (Thing vtable layout). */
void *g_attachVTable[17] = {
    AttachThing_Init, Thing_Release, Thing_PreMove, AttachThing_Move, AttachThing_Draw,
    Thing_GetMass, Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, AttachThing_SlaveTransform, Thing_GetSurfaceScript,
    Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation,
    Thing_CollideWithRay, Thing_GetTargetPos, Thing_GetOrientedCollision
};

void *g_attachGeometryVTable[17] = {
    AttachThing_Init, Thing_Release, Thing_PreMove, AttachGeometry_Move, AttachGeometry_Draw,
    Thing_GetMass, Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransformQuaternionOnly, Thing_GetSurfaceScript,
    Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation,
    Thing_CollideWithRay, Thing_GetTargetPos, Thing_GetOrientedCollision
};

void *g_radarBlipVTable[17] = {
    RadarBlip_Init, Thing_Release, Thing_PreMove, RadarBlip_Move, RadarBlip_Draw,
    Thing_GetMass, Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo,
    Thing_GetInterfaceInfo, Thing_SlaveTransformQuaternionOnly, Thing_GetSurfaceScript,
    Thing_GetNearestNavPoint, Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation,
    Thing_CollideWithRay, Thing_GetTargetPos, Thing_GetOrientedCollision
};
