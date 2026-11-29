/* The level's AI route graph (NavHolder) and its A* path search. */
#ifndef NAV_H
#define NAV_H

#include "common.h"

/* NavPoint.searchFlags */
enum NavSearchFlags {
    NAV_SEARCH_USABLE = 1, /* open to routes this search (NavHolder_ResetNodes rolls it) */
    NAV_SEARCH_OPEN = 2,   /* on the open list */
    NAV_SEARCH_CLOSED = 4  /* on the closed list */
};

/* A point of the route graph (0x60 bytes each, NavHolder_GetNavPoint). */
typedef struct NavPoint {
    f32 position[4];          /* 0x00 */
    u32 numLinks;             /* 0x10 */
    f32 *linkCosts;           /* 0x14: cost of each link */
    s32 *links;               /* 0x18: nav point index of each link, -0x8000 = none */
    u32 numBackLinks;         /* 0x1C */
    s32 *backLinks;           /* 0x20 */
    f32 radius;               /* 0x24: counts as reached within this distance */
    s32 index;                /* 0x28 */
    f32 hopDistance;          /* 0x2C: how far the next hop is */
    u8 pad_30[5];
    u8 chance;                /* 0x35: % chance it is usable for a route */
    u8 pad_36;
    u8 searchFlags;           /* 0x37: enum NavSearchFlags */
    struct NavPoint *pathNext; /* 0x38: next point on the found path */
    struct NavPoint *listNext; /* 0x3C: open/closed list link */
    f32 cost;                 /* 0x40: path cost from where the search started */
    f32 estimate;             /* 0x44: straight-line distance to the search's goal */
    f32 total;                /* 0x48: cost + estimate */
    s32 skipTo;               /* 0x4C: index of the point to use instead when skip is set */
    u8 enabled;               /* 0x50 */
    u8 skip;                  /* 0x51: 1 = not a target of its own (see skipTo) */
    u8 pad_52[0xE];
} NavPoint;

#endif
