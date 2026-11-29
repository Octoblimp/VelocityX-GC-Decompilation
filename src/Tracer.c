#include "Tracer.h"
#include "TimeHandler.h"
#include "gfx.h"
#include "thing.h"

s32 Thing_Init(void *thing, s32 flags);
void Thing_Release(void *thing);
void AccumulateVector(f32 *dir, f32 *start, f32 *out, f32 distance); /* out = start + dir * distance */
void PSVECScale(f32 *src, f32 scale, f32 *dst);

static Tracer tracers[TRACER_MAX];

static inline s32 Tracer_FindFree(void) {
    Tracer *t = tracers;
    s32 i;

    for (i = 0; i < TRACER_MAX; i++) {
        if (t->active == 0) {
            break;
        }
        t++;
    }
    return i;
}

s32 Tracer_Init(TracerThing *thing, TracerParams *params) {
    TracerInfo *info;

    Thing_Init(thing, 0);
    thing->info = params->info;
    *(Vec4 *)thing->position = *(Vec4 *)params->position;
    thing->tracerIndex = Tracer_FindFree();
    Tracer_ClearTracer(thing->tracerIndex);
    tracers[thing->tracerIndex].active = 1;
    info = thing->info;
    if (info->numTextures != 0) {
        tracers[thing->tracerIndex].texture = info->textures[0];
    } else {
        tracers[thing->tracerIndex].texture = 0xFFFF;
    }
    tracers[thing->tracerIndex].blendMode = thing->info->blendMode;
    tracers[thing->tracerIndex].uStep = -1.0f * thing->info->length / (TRACER_MAX_NODES - 1);
    tracers[thing->tracerIndex].ageMs = 0;
    tracers[thing->tracerIndex].frameTimeMs = 0;
    tracers[thing->tracerIndex].u = 0.0f;
    return 1;
}

/* Adds a 0-255 step to a colour channel, clamped. */
#define FADE_CHANNEL(c, step)       \
    channel = (c) + (step);         \
    if (channel < 0) {              \
        channel = 0;                \
    } else if (channel > 0xFF) {    \
        channel = 0xFF;             \
    }                               \
    (c) = channel;

s32 Tracer_Move(TracerThing *thing) {
    ColorKeyState colorNew;
    ColorKeyState colorOld;
    s32 i;
    TracerNode *node;
    s32 channel;

    /* age the existing nodes */
    node = tracers[thing->tracerIndex].tail;
    for (i = 0; i < tracers[thing->tracerIndex].numNodes; i++) {
        node->edgeA[0] += node->velA[0];
        node->edgeA[1] += node->velA[1];
        node->edgeA[2] += node->velA[2];
        node->edgeB[0] += node->velB[0];
        node->edgeB[1] += node->velB[1];
        node->edgeB[2] += node->velB[2];
        node->u += tracers[thing->tracerIndex].uStep;
        FADE_CHANNEL(node->color[0], tracers[thing->tracerIndex].colorStep[0])
        FADE_CHANNEL(node->color[1], tracers[thing->tracerIndex].colorStep[1])
        FADE_CHANNEL(node->color[2], tracers[thing->tracerIndex].colorStep[2])
        FADE_CHANNEL(node->color[3], tracers[thing->tracerIndex].colorStep[3])
        node = node->next;
    }

    /* the new node spans the thing's chosen axis, and narrows from widthStart to
       widthEnd as it ages */
    switch (thing->info->axis) {
    case 0:
        AccumulateVector(thing->axes[0], thing->position, tracers[thing->tracerIndex].head->edgeA,
                         thing->info->widthStart);
        AccumulateVector(thing->axes[0], thing->position, tracers[thing->tracerIndex].head->edgeB,
                         -thing->info->widthStart);
        PSVECScale(thing->axes[0], -(thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velA);
        PSVECScale(thing->axes[0], (thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velB);
        break;
    case 1:
        AccumulateVector(thing->axes[1], thing->position, tracers[thing->tracerIndex].head->edgeA,
                         thing->info->widthStart);
        AccumulateVector(thing->axes[1], thing->position, tracers[thing->tracerIndex].head->edgeB,
                         -thing->info->widthStart);
        PSVECScale(thing->axes[1], -(thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velA);
        PSVECScale(thing->axes[1], (thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velB);
        break;
    case 2:
        AccumulateVector(thing->axes[2], thing->position, tracers[thing->tracerIndex].head->edgeA,
                         thing->info->widthStart);
        AccumulateVector(thing->axes[2], thing->position, tracers[thing->tracerIndex].head->edgeB,
                         -thing->info->widthStart);
        PSVECScale(thing->axes[2], -(thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velA);
        PSVECScale(thing->axes[2], (thing->info->widthStart - thing->info->widthEnd) / (TRACER_MAX_NODES - 1),
                   tracers[thing->tracerIndex].head->velB);
        break;
    }
    tracers[thing->tracerIndex].head->u = tracers[thing->tracerIndex].u;
    tracers[thing->tracerIndex].u += g_fDeltaTimeSec * thing->info->uSpeed;

    colorNew.reset = 1;
    colorOld.reset = 1;
    ExtractColorKey(&thing->info->colorsNew, &colorNew, tracers[thing->tracerIndex].ageMs);
    ExtractColorKey(&thing->info->colorsOld, &colorOld, tracers[thing->tracerIndex].ageMs);
    tracers[thing->tracerIndex].ageMs += g_iDeltaTimeMS[0];

    if (tracers[thing->tracerIndex].texture != 0xFFFF) {
        tracers[thing->tracerIndex].frameTimeMs += g_iDeltaTimeMS[0];
        tracers[thing->tracerIndex].frame = tracers[thing->tracerIndex].frameTimeMs >> 4;
        if (tracers[thing->tracerIndex].frame >= thing->info->numTextures) {
            tracers[thing->tracerIndex].frameTimeMs = 0;
            tracers[thing->tracerIndex].frame = 0;
        }
        tracers[thing->tracerIndex].texture = thing->info->textures[tracers[thing->tracerIndex].frame];
    }

    /* new nodes start at colorNew and fade to colorOld over the length of the ribbon */
    tracers[thing->tracerIndex].head->color[0] = colorNew.color[0];
    tracers[thing->tracerIndex].head->color[1] = colorNew.color[1];
    tracers[thing->tracerIndex].head->color[2] = colorNew.color[2];
    tracers[thing->tracerIndex].head->color[3] = colorNew.color[3];
    tracers[thing->tracerIndex].colorStep[0] = -(colorNew.color[0] - colorOld.color[0]) / TRACER_MAX_NODES;
    tracers[thing->tracerIndex].colorStep[1] = -(colorNew.color[1] - colorOld.color[1]) / TRACER_MAX_NODES;
    tracers[thing->tracerIndex].colorStep[2] = -(colorNew.color[2] - colorOld.color[2]) / TRACER_MAX_NODES;
    tracers[thing->tracerIndex].colorStep[3] = -(colorNew.color[3] - colorOld.color[3]) / TRACER_MAX_NODES;

    tracers[thing->tracerIndex].head = tracers[thing->tracerIndex].head->next;
    if (tracers[thing->tracerIndex].head == tracers[thing->tracerIndex].tail) {
        tracers[thing->tracerIndex].tail = tracers[thing->tracerIndex].tail->next;
    }
    if (tracers[thing->tracerIndex].numNodes < TRACER_MAX_NODES) {
        tracers[thing->tracerIndex].numNodes++;
    }
    return 1;
}

void Tracer_Release(TracerThing *thing) {
    tracers[thing->tracerIndex].active = 0;
    thing->info = NULL;
    Thing_Release(thing);
}

/* Empties a tracer and links its nodes into a ring. */
void Tracer_ClearTracer(s32 index) {
    TracerNode *node;
    Tracer *tracer;
    s32 i;
    s32 batch;

    tracer = &tracers[index];
    tracer->tail = tracer->nodes;
    tracer->head = tracer->tail;
    tracer->numNodes = 0;
    tracer->active = 0;
    tracer->texture = 0xFFFF;

    /* nodes 0-13, seven at a time (the compiler would not unroll this the same way) */
#define INIT_NODE(k)                                        node[k].next = &tracer->nodes[i + (k) + 1];             node[k].edgeA[3] = 1.0f;                                node[k].edgeB[3] = 1.0f;                                node[k].u = 1.0f;

    i = batch = 0;
    node = tracer->nodes;
    for (; batch < 2; batch++) {
        INIT_NODE(0)
        INIT_NODE(1)
        INIT_NODE(2)
        INIT_NODE(3)
        INIT_NODE(4)
        INIT_NODE(5)
        INIT_NODE(6)
        i += 7;
        node += 7;
    }
#undef INIT_NODE
    tracers[index].nodes[TRACER_MAX_NODES - 1].next = tracer->nodes;
}

/* Draws the ribbon: two triangles between each node and the next. */
void Tracer_Render(TracerThing *thing) {
    TracerNode *node;
    GfxShadedTri *tri;
    f32 zero;
    s32 index;
    u16 *numNodes;
    s32 i;
    s32 numTris;

    index = thing->tracerIndex;
    if (tracers[index].active && tracers[index].numNodes > 1) {
        node = tracers[index].tail;
        numTris = 0;
        tri = Gfx_Begin_GroupTriShaded(tracers[index].texture, tracers[index].blendMode, 0);
        zero = 0.0f;
        numNodes = &tracers[index].numNodes;
        /* when the ring is full, the head node has not been written yet */
        for (i = 0; i < (*numNodes == TRACER_MAX_NODES ? *numNodes - 2 : *numNodes - 1); i++) {
            tri[0].color[0][0] = node->color[0];
            tri[0].color[0][1] = node->color[1];
            tri[0].color[0][2] = node->color[2];
            tri[0].color[0][3] = node->color[3];
            tri[0].pos0[0] = node->edgeA[0];
            tri[0].pos0[1] = node->edgeA[1];
            tri[0].pos0[2] = node->edgeA[2];
            tri[0].s0 = zero;
            tri[0].t0 = node->u;
            tri[0].color[1][0] = node->color[0];
            tri[0].color[1][1] = node->color[1];
            tri[0].color[1][2] = node->color[2];
            tri[0].color[1][3] = node->color[3];
            tri[0].pos1[0] = node->edgeB[0];
            tri[0].pos1[1] = node->edgeB[1];
            tri[0].pos1[2] = node->edgeB[2];
            tri[0].st1[0] = thing->info->vScale;
            tri[0].st1[1] = node->u;
            tri[0].color[2][0] = node->next->color[0];
            tri[0].color[2][1] = node->next->color[1];
            tri[0].color[2][2] = node->next->color[2];
            tri[0].color[2][3] = node->next->color[3];
            tri[0].pos2[0] = node->next->edgeB[0];
            tri[0].pos2[1] = node->next->edgeB[1];
            tri[0].pos2[2] = node->next->edgeB[2];
            tri[0].st2[0] = thing->info->vScale;
            tri[0].st2[1] = node->next->u;

            tri[1].color[0][0] = node->next->color[0];
            tri[1].color[0][1] = node->next->color[1];
            tri[1].color[0][2] = node->next->color[2];
            tri[1].color[0][3] = node->next->color[3];
            tri[1].pos0[0] = node->next->edgeA[0];
            tri[1].pos0[1] = node->next->edgeA[1];
            tri[1].pos0[2] = node->next->edgeA[2];
            tri[1].s0 = zero;
            tri[1].t0 = node->next->u;
            tri[1].color[2][0] = node->next->color[0];
            tri[1].color[2][1] = node->next->color[1];
            tri[1].color[2][2] = node->next->color[2];
            tri[1].color[2][3] = node->next->color[3];
            numTris += 2;
            tri[1].pos2[0] = node->next->edgeB[0];
            tri[1].pos2[1] = node->next->edgeB[1];
            tri[1].pos2[2] = node->next->edgeB[2];
            tri[1].st2[0] = thing->info->vScale;
            tri[1].st2[1] = node->next->u;
            tri[1].color[1][0] = node->color[0];
            tri[1].color[1][1] = node->color[1];
            tri[1].color[1][2] = node->color[2];
            tri[1].color[1][3] = node->color[3];
            tri[1].pos1[0] = node->edgeA[0];
            tri[1].pos1[1] = node->edgeA[1];
            tri[1].pos1[2] = node->edgeA[2];
            tri[1].st1[0] = zero;
            tri[1].st1[1] = node->u;
            tri += 2;
            node = node->next;
        }
        Gfx_End_GroupTri(numTris);
    }
}

void Thing_PreMove();
void Thing_GetMass();
void Thing_DynamicCollideImpact();
void Thing_GetCameraOrientationInfo();
void Thing_GetInterfaceInfo();
void Thing_SlaveTransform();
void Thing_GetSurfaceScript();
void Thing_GetNearestNavPoint();
void Thing_GetInverseLocalInertiaTensor();
void Thing_DynamicRotation();
void Thing_CollideWithRay();
void Thing_GetTargetPos();
void Thing_GetOrientedCollision();
/* The tracer's class table (THING_VT_* slots). */
void *g_tracerVTable[18] = {
    Tracer_Init, Tracer_Release, Thing_PreMove, Tracer_Move, Tracer_Render, Thing_GetMass,
    Thing_DynamicCollideImpact, Thing_GetCameraOrientationInfo, Thing_GetInterfaceInfo,
    Thing_SlaveTransform, Thing_GetSurfaceScript, Thing_GetNearestNavPoint,
    Thing_GetInverseLocalInertiaTensor, Thing_DynamicRotation, Thing_CollideWithRay,
    Thing_GetTargetPos, Thing_GetOrientedCollision, 0
};

/* True when the thing's id lies in [rangeStart, rangeEnd). */
s32 Tracer_Invalidate(Thing *thing, u32 rangeStart, u32 rangeEnd) {
    u32 id = thing->id;

    if (id >= rangeStart && id < rangeEnd) {
        return 1;
    }
    return 0;
}
