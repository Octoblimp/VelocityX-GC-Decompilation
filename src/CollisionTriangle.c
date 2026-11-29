#include "common.h"
#include "TimeHandler.h"
#include "collision.h"

/* A small cache of recent collision results between pairs of objects, so a contact found one
   frame can be reused the next; plus the swept-interval slab test used by the box collider. */

#define TRI_CACHE_SIZE    4
#define TRI_CACHE_MAX_AGE 1000  /* ms unused before a slot is freed */
#define TRI_CACHE_UNUSED  99999

typedef struct CachedVec {
    s32 w[4];
} CachedVec;

/* One slot of the cache. A slot is in use while idA is nonzero. */
typedef struct CollisionTriPair {
    CachedVec point;    /* 0x00 */
    CachedVec normal;   /* 0x10 */
    u32 idB;            /* 0x20 */
    u32 idA;            /* 0x24 */
    u32 ageMs;          /* 0x28 */
    u8 pad2C[4];
} CollisionTriPair;     /* 0x30 */

CollisionTriPair g_aCollisionTriPairCache[TRI_CACHE_SIZE];

void *memset(void *dst, int value, unsigned long size);
f32 _fabs(f32 x);

/* Empties the cache. */
void CollisionTriCache_Clear(void) {
    u32 i;

    for (i = 0; i < TRI_CACHE_SIZE; i++) {
        g_aCollisionTriPairCache[i].idA = 0;
        g_aCollisionTriPairCache[i].idB = 0;
        g_aCollisionTriPairCache[i].ageMs = TRI_CACHE_UNUSED;
    }
}

/* Ages the slots in use by the frame time, and frees the ones that have gone unused too long. */
void CollisionTriCache_Heartbeat(void) {
    s32 i;
    u32 deltaMs = g_iDeltaTimeMS[0];

    for (i = 0; i < TRI_CACHE_SIZE; i++) {
        if (g_aCollisionTriPairCache[i].idA != 0) {
            g_aCollisionTriPairCache[i].ageMs += deltaMs;
        }
        if (g_aCollisionTriPairCache[i].ageMs > TRI_CACHE_MAX_AGE) {
            g_aCollisionTriPairCache[i].idA = 0;
            g_aCollisionTriPairCache[i].idB = 0;
            g_aCollisionTriPairCache[i].ageMs = TRI_CACHE_UNUSED;
        }
    }
}

/* Looks up the pair (idA, idB). When found, copies out its point and normal, marks it as just
   used and returns 1; otherwise returns 0. */
s32 CollisionTriCache_Get(u32 idA, u32 idB, f32 *point, f32 *normal) {
    s32 i;

    for (i = 0; i < TRI_CACHE_SIZE; i++) {
        if (idA == g_aCollisionTriPairCache[i].idA && idB == g_aCollisionTriPairCache[i].idB) {
            CollisionTriPair *entry = &g_aCollisionTriPairCache[i];
            *(CachedVec *)point = entry->point;
            *(CachedVec *)normal = entry->normal;
            entry->ageMs = 0;
            return 1;
        }
    }
    return 0;
}

/* Stores the point and normal for the pair (idA, idB): in its own slot if it has one, else in
   the first free slot, else in the slot unused the longest. */
void CollisionTriCache_Set(u32 idA, u32 idB, f32 *point, f32 *normal) {
    CollisionTriPair *pair;
    CollisionTriPair *entry;
    s32 i;
    u32 oldestAge;
    s32 slot;
    u32 zero;

    pair = g_aCollisionTriPairCache;
    oldestAge = 0;
    slot = 0;
    zero = 0;
    entry = pair;
    for (i = 0; i < TRI_CACHE_SIZE; entry++, i++) {
        if (idA == entry->idA && idB == entry->idB) {
            g_aCollisionTriPairCache[i].ageMs = zero;
            g_aCollisionTriPairCache[i].normal = *(CachedVec *)normal;
            g_aCollisionTriPairCache[i].point = *(CachedVec *)point;
            return;
        }
    }
    for (i = 0; i < TRI_CACHE_SIZE; i++, pair++) {
        if (pair->idA == 0) {
            slot = i;
            break;
        }
        if (pair->ageMs > oldestAge) {
            oldestAge = pair->ageMs;
            slot = i;
        }
    }
    g_aCollisionTriPairCache[slot].ageMs = zero;
    g_aCollisionTriPairCache[slot].normal = *(CachedVec *)normal;
    g_aCollisionTriPairCache[slot].point = *(CachedVec *)point;
    g_aCollisionTriPairCache[slot].idA = idA;
    g_aCollisionTriPairCache[slot].idB = idB;
}

/* Narrows [tEnter, tExit] to the times the intervals overlap along this axis. Returns a SWEPT_*. */
s32 Collision_ProcessDividingAxis(SweptAxisInfo *info) {
    s32 result = SWEPT_OVERLAP;
    f32 t;
    f32 t2;

    if (_fabs(info->speed) < 1e-9f) {
        /* not moving along this axis */
        if (info->movingMax < info->fixedMin || info->fixedMax < info->movingMin) {
            return SWEPT_MISS;
        }
        return SWEPT_OVERLAP;
    }
    if (info->movingMin > info->fixedMax) {
        /* above the fixed interval */
        if (info->speed > 0.0f) {
            return SWEPT_MISS;
        }
        t = (info->fixedMax - info->movingMin) / info->speed;
        if (t > info->tExit) {
            return SWEPT_MISS;
        }
        t2 = (info->fixedMin - info->movingMax) / info->speed;
        if (t > info->tEnter) {
            result = SWEPT_FROM_ABOVE;
            info->tEnter = t;
        }
        if (t2 < info->tExit) {
            info->tExit = t2;
        }
    } else if (info->movingMax < info->fixedMin) {
        /* below it */
        if (info->speed <= 0.0f) {
            return SWEPT_MISS;
        }
        t2 = (info->fixedMin - info->movingMax) / info->speed;
        t = (info->fixedMax - info->movingMin) / info->speed;
        if (t2 > info->tEnter) {
            result = SWEPT_FROM_BELOW;
            info->tEnter = t2;
        }
        if (t < info->tExit) {
            info->tExit = t;
        }
    } else {
        /* already overlapping: only the exit time can change */
        f32 speed = info->speed;
        if (speed > 0.0f) {
            t = (info->fixedMax - info->movingMin) / speed;
            if (t < info->tExit) {
                info->tExit = t;
            }
        } else {
            t = (info->fixedMin - info->movingMax) / speed;
            if (t < info->tExit) {
                info->tExit = t;
            }
        }
    }
    if (info->tExit < info->tEnter) {
        return SWEPT_MISS;
    }
    return result;
}

