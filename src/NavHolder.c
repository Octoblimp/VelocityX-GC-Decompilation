/* Nav: navigation points, links and path finding. */
/* String literals are read-only (pooled in .sdata2/.rodata), as in the original build. */
#pragma readonly_strings on

#include "common.h"
#include "nav.h"

void NavHolder_Release(void);
s32 NavHolder_GetNavPoint(s32);
void PSVECAdd(void *, void *, void *);
f32 PSVECSquareDistance(f32 *a, f32 *b);
s32 NavHolder_FindIndexOfNearestNavPoint();
extern u32 Allocate(s32, s32, void *);
void Deallocate(void *);
void *NavHolder_FindPath(s32, s32);
void NavHolder_FillPointerArrayPath(void *node, void **out, u32 capacity);
u32 Gfx_GetCameraPositions(f32 (*pos)[4]);
s32 Grid_AddObject(void *layer, void *object, f32 *boundsMin, f32 *boundsMax);

/* Compiler settings these functions were built with. */
#pragma use_lmw_stmw on


typedef struct NavHolderT { u32 *nav; s32 *objs; } NavHolderT;
static NavHolderT gs_NavHolder = {0, 0};
/* .sbss comes out in reverse definition order. */
static void *gs_pOpenListHead;
static void *gs_pClosedListHead;
static s8 gs_useMainRouteOnly;

/* Takes the level's route graph `nav` (nav[0] = points, nav[1] = point count) and creates one
 * grid object per nav point, stored in gs_NavHolder.objs. */
void NavHolder_Init(u32 *nav) {
    u32 i;
    gs_NavHolder.nav = nav;
    gs_NavHolder.objs = 0;
    if (nav[1] != 0) {
        gs_NavHolder.objs = (s32 *)(u32)Allocate(nav[1] * 4, 0, "");
    }
    for (i = 0; i < gs_NavHolder.nav[1]; i++) {
        f32 *p = (f32 *)(gs_NavHolder.nav[0] + i * 0x60);
        gs_NavHolder.objs[i] = Grid_AddObject((void *)5, (void *)i, p, p);
    }
}

/* Frees the nav holder's object array and clears its pointers. */
void NavHolder_Release(void) {
    Deallocate(gs_NavHolder.objs);
    gs_NavHolder.nav = 0;
    gs_NavHolder.objs = 0;
}

static s32 gs_aLinksDepth3[64];
static s32 NavHolder_FindIndexOfNearestNavLink(void *, u8 *, f32 *, u8);
/* Visits a nav point at most once per search (tracked in gs_aLinksDepth3); if it is closer to pos than *bestDistSq, updates *bestDistSq and returns its index, then recurses through the points linked from it (up to depth 3). Returns -1 if nothing nearer was found. */
static s32 NavHolder_IsNavLinkNearer(void *pos, NavPoint *point, f32 *bestDistSq, u8 depth)
{
    s32 i;
    f32 distSq;
    s32 recursed;
    s32 nearestIndex;

    nearestIndex = -1;
    if (point->enabled == 0) {
        return -1;
    }
    for (i = 0; i < 64; i++) {
        if (point->index == gs_aLinksDepth3[i]) {
            return -1;
        }
        if (gs_aLinksDepth3[i] == -0x8000) {
            break;
        }
    }
    gs_aLinksDepth3[i] = point->index;
    gs_aLinksDepth3[i + 1] = -0x8000;
    distSq = PSVECSquareDistance((f32 *)pos, (f32 *)point);
    if (*bestDistSq > distSq) {
        *bestDistSq = distSq;
        nearestIndex = point->index;
    }
    if (depth < 3) {
        recursed = NavHolder_FindIndexOfNearestNavLink(pos, (u8 *)point, bestDistSq, depth + 1);
        if (recursed != -1) {
            nearestIndex = recursed;
        }
    }
    return nearestIndex;
}

/* Scans both nav-link ID lists of a nav node and returns the last index reported as nearer by NavHolder_IsNavLinkNearer, or -1. */
/* node stays a byte pointer: NavPoint field access (typed or cast) renumbers the unit's literal labels */
static s32 NavHolder_FindIndexOfNearestNavLink(void *holder, u8 *node, f32 *pos, u8 flag) {
    s32 result;
    u32 i;
    s32 idx;

    result = -1;
    for (i = 0; i < *(u32 *)(node + 0x10); i++) {
        if ((*(s32 **)(node + 0x18))[i] != -0x8000) {
            idx = NavHolder_IsNavLinkNearer(holder, (NavPoint *)NavHolder_GetNavPoint((*(s32 **)(node + 0x18))[i]), pos, flag);
            if (idx != -1) {
                result = idx;
            }
        }
    }
    for (i = 0; i < *(u32 *)(node + 0x1c); i++) {
        if ((*(s32 **)(node + 0x20))[i] != -0x8000) {
            idx = NavHolder_IsNavLinkNearer(holder, (NavPoint *)NavHolder_GetNavPoint((*(s32 **)(node + 0x20))[i]), pos, flag);
            if (idx != -1) {
                result = idx;
            }
        }
    }
    return result;
}

s32 NavHolder_GetTotalNavPoints(void);
u32 Grid_GetNearestObjects();
/* Returns the index of the nearest usable nav point to pos: refines from startIndex if it is within 500 units, else searches the grid, else all points. */
s32 NavHolder_FindIndexOfNearestNavPoint(void *pos, s32 startIndex) {
    NavPoint *p; u32 j; u32 count; s32 *objects; u32 i; NavPoint *point; s32 result; f32 dist;
    s32 nearest[128] __attribute__((aligned(16)));
    f32 max[4] __attribute__((aligned(16)));
    f32 min[4] __attribute__((aligned(16)));
    dist = 250000.0f; result = -1;
    if (startIndex != -1) dist = PSVECSquareDistance(pos, (void *)NavHolder_GetNavPoint(startIndex));
    if (dist < 250000.0f) {
        gs_aLinksDepth3[0] = startIndex; gs_aLinksDepth3[1] = -0x8000;
        result = NavHolder_FindIndexOfNearestNavLink(pos, (u8 *)NavHolder_GetNavPoint(startIndex), &dist, 1);
        if (result == -1) result = startIndex;
    } else {
        max[0] = max[1] = max[2] = -50.0f; min[0] = min[1] = min[2] = 50.0f;
        PSVECAdd(pos, max, max); PSVECAdd(pos, min, min);
        count = Grid_GetNearestObjects(max, min, 0x20, nearest, 0x40, 0, 0);
        if (count == 0) return -1;
        objects = nearest; i = 0; dist = 1e10f;
        while (i < count) {
            point = (NavPoint *)NavHolder_GetNavPoint(objects[1]);
            if (point->enabled != 0 && (point->numLinks != 0 || point->numBackLinks != 0)) {
                f32 d = PSVECSquareDistance(pos, (void *)point);
                if (dist > d) { dist = d; result = point->index; }
            }
            objects += 2; i++;
        }
        if (1e10f == dist) {
            for (j = 0; j < NavHolder_GetTotalNavPoints(); j++) {
                p = (NavPoint *)NavHolder_GetNavPoint(j);
                if (p->enabled != 0 && (p->numLinks != 0 || p->numBackLinks != 0)) {
                    f32 d = PSVECSquareDistance(pos, (void *)p);
                    if (dist > d) { dist = d; result = p->index; }
                }
            }
        }
    }
    return result;
}

/* Returns 1 if nav point `from` is the same as, or has a back link to, nav point `to`; 0 otherwise. */
s32 NavHolder_IsLinked(s32 from, s32 to) {
    u8 i;
    s32 off;
    if (from < 0 || to < 0) {
        return 0;
    }
    if (from == to) {
        return 1;
    }
    off = from * sizeof(NavPoint);
    for (i = 0; i < ((NavPoint *)((u8 *)gs_NavHolder.nav[0] + off))->numBackLinks; i++) {
        if (to == ((NavPoint *)((u8 *)gs_NavHolder.nav[0] + off))->backLinks[i]) {
            return 1;
        }
    }
    return 0;
}

/* Walks the linked list from `node`, storing each node in `out`, and NULL-terminates if there is room. */
void NavHolder_FillPointerArrayPath(void *node, void **out, u32 capacity) {
    void **p = out;
    u32 i = 0;
    while (node != NULL && i < capacity) {
        *p++ = node;
        i++;
        node = ((NavPoint *)node)->pathNext;
    }
    if (i < capacity) {
        out[i] = NULL;
    }
}

/* Makes navigation use only the main route from now on. */
void NavHolder_UseMainRouteOnly(void) {
    gs_useMainRouteOnly = 1;
}

u32 RandomNumberGenerator_GetRandomInteger(u32, u32);
static inline void NavHolder_ResetNodes(void) {
    extern void *gs_pClosedListHead;
    extern void *gs_pOpenListHead;
    u32 *nav;
    NavPoint *node;
    u32 i;
    u32 chance;

    nav = gs_NavHolder.nav;
    chance = 1;
    if (nav != NULL) {
        gs_pOpenListHead = NULL;
        gs_pClosedListHead = NULL;
        if (gs_useMainRouteOnly) {
            chance = 100;
            gs_useMainRouteOnly = 0;
        }
        for (i = 0; i < nav[1]; i++) {
            u32 r = RandomNumberGenerator_GetRandomInteger(chance, 100);
            node = (NavPoint *)nav[0] + i;
            if (node->enabled != 0 && node->chance >= r) {
                node->searchFlags |= NAV_SEARCH_USABLE;
            } else {
                node->searchFlags &= ~NAV_SEARCH_USABLE;
            }
            ((NavPoint *)nav[0])[i].searchFlags &= ~(NAV_SEARCH_OPEN | NAV_SEARCH_CLOSED);
            ((NavPoint *)nav[0])[i].pathNext = NULL;
        }
    }
}

extern f32 __float_huge[];
extern f32 __float_nan[];
/* Unlinks and returns the open-list point with the lowest total, or NULL if the list is empty. */
static inline NavPoint *NavOpenList_PopBest(void) {
    NavPoint *next;
    NavPoint *head = gs_pOpenListHead;
    NavPoint *prev = NULL;
    NavPoint *scan;
    NavPoint *node;
    f32 cur;
    f32 best;
    if (head == NULL) {
        return NULL;
    }
    best = head->total;
    scan = head;
    node = head;
    while ((next = scan->listNext) != NULL) {
        cur = next->total;
        if (cur < best) {
            best = cur;
            prev = scan;
            node = next;
        }
        scan = next;
    }
    if (prev == NULL) {
        gs_pOpenListHead = head->listNext;
    } else {
        prev->listNext = node->listNext;
    }
    node->searchFlags &= ~NAV_SEARCH_OPEN;
    return node;
}
/* Newton-Raphson square root (the frsqrte estimate refined four times). */
static inline f64 NavSqrt(f32 x) {
    f64 res;
    f64 d0 = 0.0;
    if (x > d0) {
        f64 y = __frsqrte(x);
        f64 three_halfs = 3.0;
        f64 half = 0.5;
        y = half * y * -(x * (y * y) - three_halfs);
        y = half * y * -(x * (y * y) - three_halfs);
        y = half * y * -(x * (y * y) - three_halfs);
        y = half * y * -(x * (y * y) - three_halfs);
        res = x * y;
    } else if (d0 == x) {
        res = d0;
    } else if (x != d0) {
        res = *(f32 *)__float_nan;
    } else {
        res = *(f32 *)__float_huge;
    }
    return res;
}
/* Straight-line distance from a point to the goal: the A* estimate. Always inlined into
 * NavHolder_CreatePath; the linker strips this copy (its literals are pooled first). */
static f32 NavHolder_Estimate(NavPoint *goal, NavPoint *point) {
    return NavSqrt(PSVECSquareDistance(goal->position, point->position));
}
/* A* search of the route graph from `start` until `goal` comes off the open list. Every point
 * reached keeps pathNext pointing back the way it came, so on success the pathNext chain from
 * goal leads to start (NavHolder_FindPath passes the trip's origin as goal). Returns 1 if
 * goal was reached, 0 if the open list ran out. */
static s32 NavHolder_CreatePath(NavPoint *goal, NavPoint *start) {
    f32 cost;
    NavPoint *node;
    NavPoint *scan;
    NavPoint *link;
    s32 i;

    start->cost = 0.0f;
    start->estimate = NavHolder_Estimate(goal, start);
    start->total = start->cost + start->estimate;
    start->listNext = gs_pOpenListHead;
    gs_pOpenListHead = start;
    start->searchFlags |= NAV_SEARCH_OPEN;
    for (;;) {
        node = NavOpenList_PopBest();
        if (node == goal) {
            return 1;
        }
        if (node == NULL) {
            return 0;
        }
        i = 0;
        while ((u8)i < node->numLinks) {
            link = (NavPoint *)NavHolder_GetNavPoint(node->links[(u8)i]);
            if (link != goal && !(s8)(link->searchFlags & NAV_SEARCH_USABLE)) {
                /* not usable this time: close it straight away */
                if (!(s8)(link->searchFlags & NAV_SEARCH_CLOSED)) {
                    link->listNext = gs_pClosedListHead;
                    gs_pClosedListHead = link;
                    link->searchFlags |= NAV_SEARCH_CLOSED;
                }
            } else {
                cost = node->cost + node->linkCosts[(u8)i];
                if (!(link->searchFlags & (NAV_SEARCH_OPEN | NAV_SEARCH_CLOSED))) {
                    link->cost = cost;
                    link->estimate = NavHolder_Estimate(goal, link);
                    link->total = cost + link->estimate;
                    link->pathNext = node;
                    link->listNext = gs_pOpenListHead;
                    gs_pOpenListHead = link;
                    link->searchFlags |= NAV_SEARCH_OPEN;
                } else if (link->cost > cost) {
                    /* cheaper way in: reopen it if it was closed (the original unlinks it
                     * from the closed list by walking pathNext, not listNext) */
                    link->cost = cost;
                    link->total = cost + link->estimate;
                    link->pathNext = node;
                    if ((s8)(link->searchFlags & NAV_SEARCH_CLOSED)) {
                        scan = gs_pClosedListHead;
                        if (link == scan) {
                            gs_pClosedListHead = scan->listNext;
                        } else {
                            while (scan->pathNext != NULL) {
                                if (scan->pathNext == link) {
                                    scan->pathNext = link->pathNext;
                                    break;
                                }
                                scan = scan->pathNext;
                            }
                        }
                        link->searchFlags &= ~NAV_SEARCH_CLOSED;
                        link->listNext = gs_pOpenListHead;
                        gs_pOpenListHead = link;
                        link->searchFlags |= NAV_SEARCH_OPEN;
                    }
                }
            }
            i += 1;
        }
        node->listNext = gs_pClosedListHead;
        gs_pClosedListHead = node;
        node->searchFlags |= NAV_SEARCH_CLOSED;
    }
}

/* Finds a path between two nav points by index; returns the start point, or NULL if indices are invalid or no path exists. */
void *NavHolder_FindPath(s32 startIdx, s32 endIdx) {
    if (startIdx == -1 || endIdx == -1) {
        return NULL;
    }
    NavHolder_ResetNodes();
    if ((s8)NavHolder_CreatePath((NavPoint *)((u8 *)gs_NavHolder.nav[0] + startIdx * 0x60), (NavPoint *)((u8 *)gs_NavHolder.nav[0] + endIdx * 0x60))) {
        return (u8 *)gs_NavHolder.nav[0] + startIdx * 0x60;
    }
    return NULL;
}

/* Returns the number of nav points in the loaded nav data. */
s32 NavHolder_GetTotalNavPoints(void) {
    return gs_NavHolder.nav[1];
}

/* Returns the address of nav point `index` (0x60 bytes each) in the current nav data, or 0 if there is none or the index is out of range. */
s32 NavHolder_GetNavPoint(s32 index) {
    s32 *nav = (s32 *)gs_NavHolder.nav;
    s32 point;

    point = 0;
    if (nav != NULL && index < nav[1]) {
        point = nav[0] + index * 0x60;
    }
    return point;
}

/* Returns the first waypoint entry (word 2) of the current nav data. */
s32 NavHolder_GetFirstWayPoint(void) {
    return ((s32 *)gs_NavHolder.nav)[2];
}

extern u8 g_particleManager[441008];
