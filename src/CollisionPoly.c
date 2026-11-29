/* Collision: rays and oriented boxes against terrain cells and BSPs, and the
   OBox / convex hull pools. */

#include "common.h"
#include "world.h"
#include "oriented_box.h"
#include "physical_object.h"
#include "collision.h"

#pragma use_lmw_stmw on

typedef struct Struct64 {
    f64 d[8];
} Struct64;
typedef struct Struct16 {
    u32 d[4];
} Struct16;
typedef struct Vec4Words {
    s32 w[4];
} Vec4Words;


typedef struct BspSegment {
    u8 pad_00[0x20];
    u32 visitStamp;         /* 0x20 */
    u32 surface;            /* 0x24: index into WorldCollisionGrid.surfaces */
    u8 pad_28[8];
} BspSegment;

typedef struct BspCell {
    u8 pad_00[0x30];
    TerrainBspNode *planeNodes; /* 0x30 */
    u8 pad_34[8];
    u32 planeCount;
    u32 segmentCount;
    u16 *segmentIndices;
} BspCell;

typedef struct WorldSegments {
    u8 pad_00[0x54];
    BspSegment *segments;
} WorldSegments;

/* What g_worldData points at: the collision grid holder and the current sweep stamp. */
typedef struct WorldRef {
    WorldSegments **world;
    u32 visitStamp;
} WorldRef;

extern u8 g_zeroVector[32];

void Create_Plane(void *, void *, void *);
s32 RayHitsTerrain_Aux3();
u8 FloatsEqual(f32, f32, f32);
void XformVecOrientation(void *, void *, void *);
f32 _fabs(f32);
void Create_Plane3(void *, void *, void *);
void PSVECNormalize(f32 *, f32 *);
f32 PSVECDotProduct(void *, void *);
void PSVECSubtract(s32, s32, void *);
f32 PSVECCrossProduct();
void PSVECAdd(void *, void *, void *);
void PSVECScale(f32 *, f32, f32 *);
void XformVec(void *, void *, void *);
f32 Distance_Plane(void *, void *);
f32 PSVECSquareMag(f32 *a);
f32 Sqrt();

#pragma dont_inline on

typedef struct Vec4Local {
    f32 x, y, z, w;
} Vec4Local;

extern f32 kBoundsInitMin;
extern f32 kBoundsInitMax;
extern f32 g_cellBoundsEpsilon;
extern f32 g_floatOne;

void BuildOOB(s32, void *, void *);
s8 OBoxHitsCell(OrientedBox *, void *, s32, f32 *, s32);
s8 OBoxHitsCellZeroTimeEdgesOnly(OrientedBox *box, u8 *cells, u8 *other);
s32 OBoxHitsBSPZeroTimeEdgesOnly(void *box, BspCell *cell, void *hitInfo);
f32 OBoxHitsSegment(u8 *, f32 *, u8 *, u8 *, f32);
u32 RayHitsBSP(u8 *, f32 *, u8 *, f32 *, f64 *);
u32 RayHitsBSP2();
s8 OBoxHitsSegmentZeroTime(void *, void *, void *);
void AccumulateVector(f32 *, f32 *, f32 *, f32);

/* Tests a ray (origin, dir, length len) against a convex polygon. Returns len if
   the ray misses the polygon, otherwise the distance along the ray to the plane. */

f32 RayHitsPoly(void *origin, void *dir, void *polyArg, f32 len) {
    CollisionPoly *poly = (CollisionPoly *)polyArg;
    u8 edge[16] __attribute__((aligned(16)));
    u8 cross[16] __attribute__((aligned(16)));
    f32 endDist;
    f32 planeDist;
    f32 dirDotNormal;
    f32 originSide;
    f32 vertSide;
    f32 prevSide;
    unsigned long prevIdx;
    s32 i;

    dirDotNormal = PSVECDotProduct(poly, dir);
    if (dirDotNormal >= 0.0f) {
        return len;
    }
    planeDist = Distance_Plane(poly, origin);
    if (planeDist < 0.0f) {
        return len;
    }
    endDist = dirDotNormal * len + planeDist;
    if (endDist > 0.0f) {
        return len;
    }
    prevIdx = poly->vertCount - 1;
    for (i = 0; i < poly->vertCount; i++) {
        PSVECSubtract((s32)&poly->verts[i], (s32)&poly->verts[prevIdx], edge);
        PSVECCrossProduct(dir, edge, cross);
        originSide = PSVECDotProduct(cross, origin);
        vertSide = PSVECDotProduct(cross, &poly->verts[i]);
        prevSide = PSVECDotProduct(cross, &poly->verts[(u32)poly->verts[i].prevIndex]);
        if ((vertSide - originSide) * (prevSide - originSide) > 0.0f) {
            return len;
        }
        prevIdx = i;
    }
    if (planeDist && len && planeDist != endDist) {
        return len * (planeDist / (planeDist - endDist));
    }
    return 0.0f;
}

/* The axis loops below step a byte pointer 4 bytes per axis, so these read box->axes[a] and
   box->halfExtent[a] for the current axis. */
#define AXIS_DIR(p) (*(f32 **)((p) + (u32)&((OrientedBox *)0)->axes))
#define AXIS_HALF(p) (((OrientedBox *)(p))->halfExtent[0])

/* Swept separating-axis test of an oriented box moving by `vel` against a polygon (box axes, poly normal, edge x axis cross products); returns time of impact (or maxT on miss) and fills `out` with contact point/normal. */
f32 OOBHitsPoly(OrientedBox *box, CollisionPoly *poly, f32 *vel, RayHit *out, f32 maxT)
{
    SweptAxisInfo info __attribute__((aligned(16)));
    f32 edge[4], n[4]; Vec4Words A, B; f32 D[4]; Vec4Words C; f32 E[4], plane[4], pn[4]; Vec4Words corner; f32 F[4];
    f32 negD=-poly->plane[3], pa,pb,d1,d2,d3,d4,s;
    u8 maxV; s32 e,prev;
    u8 type; s32 boxCorner; u8 axisIdx,edgeE,edgeV; s32 i3; u32 j2; s32 k3; u8 minV; u8 polyVert;
    s32 i1; u8 minI,maxI; u32 off1,j1; u8 *axp1;
    info.tEnter=0.0f; info.tExit=maxT;
    type=0; axisIdx=0; polyVert=0x63; edgeE=0x63;
    /* the box axes (axp1 steps one axis slot at a time) */
    for(i1=0,axp1=(u8 *)box;i1<3;i1++,axp1+=4){
        minI=0; maxI=0;
        info.movingMin=info.movingMax=PSVECDotProduct(AXIS_DIR(axp1),poly->verts);
        for(j1=1,off1=sizeof(CollisionVert);j1<poly->vertCount;off1+=sizeof(CollisionVert),j1++){
            d1=PSVECDotProduct(AXIS_DIR(axp1),(u8 *)poly->verts+off1);
            if(d1<info.movingMin){info.movingMin=d1;minI=j1;}else if(d1>info.movingMax){info.movingMax=d1;maxI=j1;}
        }
        info.speed=-PSVECDotProduct(AXIS_DIR(axp1),vel);
        d1=PSVECDotProduct(AXIS_DIR(axp1),box);
        info.fixedMax=d1+AXIS_HALF(axp1); info.fixedMin=d1-AXIS_HALF(axp1);
        switch((u8)Collision_ProcessDividingAxis(&info)){case SWEPT_MISS:return maxT;case SWEPT_FROM_ABOVE:polyVert=minI;axisIdx=i1+3;type=1;break;case SWEPT_FROM_BELOW:polyVert=maxI;axisIdx=i1;type=1;break;}
    }
    /* the polygon plane (axp1 reused as a corner cursor) */
    boxCorner=0; info.fixedMin=info.fixedMax=PSVECDotProduct(poly->plane,box->corners[0]);
    for(j2=1,axp1=(u8 *)box->corners;j2<8;j2++,axp1+=sizeof(box->corners[0])){d1=PSVECDotProduct(poly->plane,((f32 (*)[4])axp1)[1]);if(d1<info.fixedMin){info.fixedMin=d1;boxCorner=(u8)j2;}else if(d1>info.fixedMax)info.fixedMax=d1;}
    info.speed=-PSVECDotProduct(poly->plane,vel);info.movingMin=negD;info.movingMax=negD;
    switch((u8)Collision_ProcessDividingAxis(&info)){case SWEPT_MISS:return maxT;case SWEPT_FROM_ABOVE:type=2;break;case SWEPT_FROM_BELOW:type=2;break;}
    /* each polygon edge crossed with each box axis */
    for(e=0,prev=poly->vertCount-1;e<(s32)poly->vertCount;e++,prev=e-1){
        PSVECSubtract((s32)poly->verts[e].pos,(s32)poly->verts[prev].pos,edge);
        for(i3=0;i3<3;i3++){
            u8 maxI3=0, minI3=0;
            PSVECCrossProduct(box->axes[i3],edge,n);info.fixedMin=info.fixedMax=PSVECDotProduct(n,box->corners[0]);
            for(k3=1;k3<8;k3++){d1=PSVECDotProduct(n,box->corners[k3]);if(d1<info.fixedMin){info.fixedMin=d1;minI3=k3;}else if(d1>info.fixedMax){maxI3=k3;info.fixedMax=d1;}}
            pa=PSVECDotProduct(n,poly->verts[e].pos);pb=PSVECDotProduct(n,poly->verts[(u32)poly->verts[e].prevIndex].pos);
            if(pa>pb){info.movingMin=pb;maxV=e;info.movingMax=pa;minV=poly->verts[e].prevIndex;}else{info.movingMin=pa;minV=e;info.movingMax=pb;maxV=poly->verts[e].prevIndex;}
            info.speed=-PSVECDotProduct(n,vel);
            switch((u8)Collision_ProcessDividingAxis(&info)){case SWEPT_MISS:return maxT;case SWEPT_FROM_ABOVE:edgeV=minV;edgeE=e;axisIdx=i3;boxCorner=maxI3;type=3;break;case SWEPT_FROM_BELOW:edgeV=maxV;edgeE=e;axisIdx=i3;boxCorner=minI3;type=3;break;}
        }
    }
    if(out!=NULL&&info.tEnter<maxT){
        out->contact=type;out->surfaceId=(**(WorldCollisionGrid ***)g_worldData)->surfaces[poly->surface];box->lastPoly=poly;
        switch(type){
        case CONTACT_FACE_A:*(Vec4Words*)out->point=((Vec4Words*)poly->verts)[polyVert];*(Vec4Words*)out->normal=*(Vec4Words*)box->axes[axisIdx%3];if(axisIdx>=3){out->normal[0]*=-1.0f;out->normal[1]*=-1.0f;out->normal[2]*=-1.0f;}CollisionTriCache_Set((u32)box,(u32)poly,out->point,out->normal);break;
        case CONTACT_FACE_B:*(Vec4Words*)out->point=((Vec4Words *)box->corners)[boxCorner];out->point[0]=vel[0]*info.tEnter+out->point[0];out->point[1]=vel[1]*info.tEnter+out->point[1];out->point[2]=vel[2]*info.tEnter+out->point[2];*(Vec4Words*)out->normal=*(Vec4Words*)poly->plane;CollisionTriCache_Set((u32)box,(u32)poly,out->point,out->normal);break;
        case CONTACT_EDGE:{
            A=((Vec4Words*)poly->verts)[edgeE];prev=poly->vertCount-1;B=((Vec4Words*)poly->verts)[(edgeE+prev)%poly->vertCount];PSVECCrossProduct(box->axes[axisIdx],vel,pn);Create_Plane(plane,pn,box->corners[boxCorner]);C=((Vec4Words*)poly->verts)[edgeV];PSVECSubtract((s32)&B,(s32)&A,D);PSVECAdd(&C,D,E);d1=Distance_Plane(plane,&C);d2=Distance_Plane(plane,E);corner=((Vec4Words *)box->corners)[boxCorner];F[0]=*(f32*)&corner.w[0]+box->axes[axisIdx][0];F[1]=*(f32*)&corner.w[1]+box->axes[axisIdx][1];F[2]=*(f32*)&corner.w[2]+box->axes[axisIdx][2];d3=Distance_Plane(poly->plane,&corner);d4=Distance_Plane(poly->plane,F);
            /* the edges are coplanar: use the box corner */
            if(FloatsEqual(d3,0.0f,0.1f)&&FloatsEqual(d4,0.0f,0.1f)){*(Vec4Words*)out->point=((Vec4Words *)box->corners)[boxCorner];out->point[0]=vel[0]*info.tEnter+out->point[0];out->point[1]=vel[1]*info.tEnter+out->point[1];out->point[2]=vel[2]*info.tEnter+out->point[2];*(Vec4Words*)out->normal=*(Vec4Words*)poly->plane;CollisionTriCache_Set((u32)box,(u32)poly,out->point,out->normal);break;}
            d2=d1-d2;if(FloatsEqual(d2,0.0f,1e-5f)){*(Vec4Words*)out->point=((Vec4Words*)poly->verts)[edgeV];out->normal[0]=-vel[0];out->normal[1]=-vel[1];out->normal[2]=-vel[2];s=PSVECSquareMag(out->normal);if(s)PSVECNormalize(out->normal,out->normal);}else{s=d1/d2;out->point[0]=D[0]*s+*(f32*)&C.w[0];out->point[1]=D[1]*s+*(f32*)&C.w[1];out->point[2]=D[2]*s+*(f32*)&C.w[2];PSVECCrossProduct(box->axes[axisIdx],D,out->normal);s=PSVECSquareMag(out->normal);if(s)PSVECNormalize(out->normal,out->normal);if(PSVECDotProduct(out->normal,vel)>0.0f){out->normal[0]*=-1.0f;out->normal[1]*=-1.0f;out->normal[2]*=-1.0f;}}CollisionTriCache_Set((u32)box,(u32)poly,out->point,out->normal);break;
        }
        default:out->contact=CONTACT_RESTING;if((s8)CollisionTriCache_Get((u32)box,(u32)poly,out->point,out->normal)==0){*(Vec4Words*)out->point=*(Vec4Words*)poly->verts;*(Vec4Words*)out->normal=*(Vec4Words*)poly->plane;}break;
        }
    }return info.tEnter;
}


/* Separating-axis test of an oriented box against a terrain polygon: the box axes, the polygon plane,
   then each polygon edge crossed with each box axis. On overlap, fills `out` (if given) with the
   contact point and normal of the shallowest axis and returns 1. */
s32 OBoxHitsPolyZeroTime(OrientedBox *box, CollisionPoly *poly, RayHit *out) {
    f32 edge[4] __attribute__((aligned(16)));
    f32 en[4];
    Vec4Words c;
    f32 m[4];
    f32 d[4];
    f32 n[4];
    f32 plane[4];
    f32 tmp[4];
    s32 e;
    u8 type;
    s32 feature;
    u8 axisIdx;
    u8 edgeIdx;
    s8 flip;
    s32 a3;
    register u8 maxI3;
    u8 minI3;
    s32 a;
    u8 *axp;
    u32 j;
    u8 minI, maxI;
    u32 j2;
    f32 (*p2)[4];
    u8 minI2;
    s32 prev;
    u32 count;
    u8 *ax;
    f32 best = -99999.9f;
    f32 negD = -poly->plane[3];
    f32 mx, mn, v, pen, inv, pa, pb, lo, hi, dist;

    type = 0;
    axisIdx = 0;
    edgeIdx = 0;
    for (a = 0, axp = (u8 *)box; a < 3; a++, axp += 4) {
        minI = 0;
        maxI = 0;
        mx = PSVECDotProduct(AXIS_DIR(axp), poly->verts[0].pos);
        mn = mx;
        for (j = 1; j < poly->vertCount; j++) {
            v = PSVECDotProduct(AXIS_DIR(axp), poly->verts[j].pos);
            if (v < mn) {
                mn = v;
                minI = j;
            } else if (v > mx) {
                mx = v;
                maxI = j;
            }
        }
        v = PSVECDotProduct(AXIS_DIR(axp), box->center);
        lo = v - AXIS_HALF(axp);
        hi = v + AXIS_HALF(axp);
        if (mx < lo || hi < mn) {
            return 0;
        }
        if (mn < hi) {
            pen = mn - hi;
            if (pen > best) {
                best = pen;
                feature = minI;
                axisIdx = a;
                type = 1;
                flip = 0;
            }
        }
        if (lo < mx) {
            pen = lo - mx;
            if (pen > best) {
                best = pen;
                feature = maxI;
                axisIdx = a;
                type = 1;
                flip = 1;
            }
        }
    }

    minI2 = 0;
    mx = PSVECDotProduct(poly->plane, box->corners[0]);
    mn = mx;
    for (j2 = 1, p2 = box->corners; j2 < 8; j2++, p2++) {
        v = PSVECDotProduct(poly->plane, p2[1]);
        if (v < mn) {
            mn = v;
            minI2 = j2;
        } else if (v > mx) {
            mx = v;
        }
    }
    if (negD < mn || mx < negD) {
        return 0;
    }
    if (negD < mx) {
        pen = negD - mx;
        if (pen > best) {
            best = pen;
            feature = minI2;
            type = 2;
        }
    }
    if (mn < negD) {
        pen = mn - negD;
        if (pen > best) {
            best = pen;
            feature = minI2;
            type = 2;
        }
    }

    for (e = 0, prev = poly->vertCount - 1; e < (s32)poly->vertCount; prev = e++) {
        PSVECSubtract((s32)poly->verts[e].pos, (s32)poly->verts[prev].pos, edge);
        for (a3 = 0; a3 < 3; a3++) {
            s32 j3;
            maxI3 = 0;
            minI3 = 0;
            PSVECCrossProduct(box->axes[a3], edge, en);
            if (PSVECSquareMag(en) < 0.0001f) {
                continue;
            }
            inv = 1.0f / Sqrt();
            en[0] *= inv;
            en[1] *= inv;
            en[2] *= inv;
            mx = PSVECDotProduct(en, box->corners[0]);
            mn = mx;
            for (j3 = 1; j3 < 8; j3++) {
                v = PSVECDotProduct(en, box->corners[j3]);
                if (v < mn) {
                    mn = v;
                    minI3 = j3;
                } else if (v > mx) {
                    maxI3 = j3;
                    mx = v;
                }
            }
            pa = PSVECDotProduct(en, poly->verts[e].pos);
            pb = PSVECDotProduct(en, poly->verts[(u32)poly->verts[e].prevIndex].pos);
            if (pa > pb) {
                lo = pb;
                hi = pa;
            } else {
                lo = pa;
                hi = pb;
            }
            if (hi < mn || mx < lo) {
                return 0;
            }
            if (lo < mx) {
                pen = lo - mx;
                if (pen > best) {
                    best = pen;
                    axisIdx = a3;
                    edgeIdx = e;
                    feature = maxI3;
                    type = 3;
                }
            }
            if (mn < hi) {
                pen = mn - hi;
                if (pen > best) {
                    best = pen;
                    axisIdx = a3;
                    edgeIdx = e;
                    feature = minI3;
                    type = 3;
                }
            }
        }
    }

    if (out != NULL && best < 0.0f) {
        switch (type) {
        case 1:
            *(Vec4Words *)out->point = *(Vec4Words *)poly->verts[feature].pos;
            *(Vec4Words *)out->normal = *(Vec4Words *)box->axes[axisIdx];
            if (flip) {
                out->normal[0] *= -1.0f;
                out->normal[1] *= -1.0f;
                out->normal[2] *= -1.0f;
            }
            break;
        case 2:
            *(Vec4Words *)out->point = ((Vec4Words *)box->corners)[feature];
            *(Vec4Words *)out->normal = *(Vec4Words *)poly->plane;
            break;
        case 3:
            count = poly->vertCount;
            c = ((Vec4Words *)box->corners)[feature];
            PSVECSubtract((s32)poly->verts[edgeIdx].pos, (s32)poly->verts[(edgeIdx - 1 + count) % count].pos, d);
            ax = (u8 *)box + axisIdx * 4;
            PSVECCrossProduct(d, AXIS_DIR(ax), n);
            PSVECCrossProduct(d, n, m);
            Create_Plane(plane, m, poly->verts[edgeIdx].pos);
            dist = Distance_Plane(plane, &c);
            dist = -dist / PSVECDotProduct(plane, AXIS_DIR(ax));
            *(f32 *)&c.w[0] += AXIS_DIR(ax)[0] * dist;
            *(f32 *)&c.w[1] += AXIS_DIR(ax)[1] * dist;
            *(f32 *)&c.w[2] += AXIS_DIR(ax)[2] * dist;
            *(Vec4Words *)out->point = c;
            *(Vec4Words *)out->normal = *(Vec4Words *)n;
            dist = PSVECSquareMag(out->normal);
            if (dist) {
                PSVECNormalize(out->normal, out->normal);
            }
            PSVECSubtract((s32)box->center, (s32)out->point, tmp);
            if (PSVECDotProduct(tmp, out->normal) < 0.0f) {
                out->normal[0] *= -1.0f;
                out->normal[1] *= -1.0f;
                out->normal[2] *= -1.0f;
            }
            break;
        }
    }
    return 1;
}
