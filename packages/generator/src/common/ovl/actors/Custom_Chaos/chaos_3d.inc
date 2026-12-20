/*
 * Fork: Chaos Mode, simple 3D things in the world (see chaos_3d.h). Not
 * built on its own: the files that draw these include it once (the Chaos
 * module's crowd.c, and the main file of each pack that draws them).
 *
 * The shapes' shading is baked into their vertices (light from above and a
 * little from the front); they are drawn unlit, in the scene's fog.
 *
 * K3_SOME (to keep the Chaos module, always loaded, and the biggest packs
 * small): only the shapes asked for (K3_WITH_POT...), and none of the
 * helpers built from the others (K3_Beam, K3_Cucco, K3_LimbFrame; K3_At
 * alone with K3_WITH_AT).
 */
#include "chaos_3d.h"

#if !defined(K3_SOME)
# define K3_WITH_CUBE
# define K3_WITH_BALL
# define K3_WITH_STAR
# define K3_WITH_CONE
# define K3_WITH_CYL
# define K3_WITH_POT
# define K3_WITH_HELPERS
#endif

#if defined(K3_WITH_CUBE)

/* A box 100 units wide around its middle, each face its own shade */
static const Vtx k3CubeVtx[24] = {
    { { { -50, 50, -50 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { 50, 50, -50 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { 50, 50, 50 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { -50, 50, 50 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { -50, -50, -50 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
    { { { -50, -50, 50 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
    { { { 50, -50, 50 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
    { { { 50, -50, -50 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
    { { { -50, -50, 50 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { -50, 50, 50 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 50, 50, 50 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 50, -50, 50 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { -50, -50, -50 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { 50, -50, -50 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { 50, 50, -50 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { -50, 50, -50 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { 50, -50, -50 }, 0, { 0, 0 }, { 177, 177, 177, 255 } } },
    { { { 50, -50, 50 }, 0, { 0, 0 }, { 177, 177, 177, 255 } } },
    { { { 50, 50, 50 }, 0, { 0, 0 }, { 177, 177, 177, 255 } } },
    { { { 50, 50, -50 }, 0, { 0, 0 }, { 177, 177, 177, 255 } } },
    { { { -50, -50, -50 }, 0, { 0, 0 }, { 153, 153, 153, 255 } } },
    { { { -50, 50, -50 }, 0, { 0, 0 }, { 153, 153, 153, 255 } } },
    { { { -50, 50, 50 }, 0, { 0, 0 }, { 153, 153, 153, 255 } } },
    { { { -50, -50, 50 }, 0, { 0, 0 }, { 153, 153, 153, 255 } } },
};
static const u8 k3CubeTris[12][3] = {
    { 0, 1, 2 },
    { 0, 2, 3 },
    { 4, 5, 6 },
    { 4, 6, 7 },
    { 8, 9, 10 },
    { 8, 10, 11 },
    { 12, 13, 14 },
    { 12, 14, 15 },
    { 16, 17, 18 },
    { 16, 18, 19 },
    { 20, 21, 22 },
    { 20, 22, 23 },
};

#endif

#if defined(K3_WITH_BALL)
/* A ball 100 units across */
static const Vtx k3BallVtx[26] = {
    { { { 0, 50, 0 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { 0, 35, 35 }, 0, { 0, 0 }, { 239, 239, 239, 255 } } },
    { { { 25, 35, 25 }, 0, { 0, 0 }, { 239, 239, 239, 255 } } },
    { { { 35, 35, 0 }, 0, { 0, 0 }, { 227, 227, 227, 255 } } },
    { { { 25, 35, -25 }, 0, { 0, 0 }, { 209, 209, 209, 255 } } },
    { { { 0, 35, -35 }, 0, { 0, 0 }, { 197, 197, 197, 255 } } },
    { { { -25, 35, -25 }, 0, { 0, 0 }, { 197, 197, 197, 255 } } },
    { { { -35, 35, 0 }, 0, { 0, 0 }, { 210, 210, 210, 255 } } },
    { { { -25, 35, 25 }, 0, { 0, 0 }, { 227, 227, 227, 255 } } },
    { { { 0, 0, 50 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 35, 0, 35 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 50, 0, 0 }, 0, { 0, 0 }, { 177, 177, 177, 255 } } },
    { { { 35, 0, -35 }, 0, { 0, 0 }, { 152, 152, 152, 255 } } },
    { { { 0, 0, -50 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { -35, 0, -35 }, 0, { 0, 0 }, { 135, 135, 135, 255 } } },
    { { { -50, 0, 0 }, 0, { 0, 0 }, { 153, 153, 153, 255 } } },
    { { { -35, 0, 35 }, 0, { 0, 0 }, { 178, 178, 178, 255 } } },
    { { { 0, -35, 35 }, 0, { 0, 0 }, { 133, 133, 133, 255 } } },
    { { { 25, -35, 25 }, 0, { 0, 0 }, { 133, 133, 133, 255 } } },
    { { { 35, -35, 0 }, 0, { 0, 0 }, { 120, 120, 120, 255 } } },
    { { { 25, -35, -25 }, 0, { 0, 0 }, { 103, 103, 103, 255 } } },
    { { { 0, -35, -35 }, 0, { 0, 0 }, { 91, 91, 91, 255 } } },
    { { { -25, -35, -25 }, 0, { 0, 0 }, { 91, 91, 91, 255 } } },
    { { { -35, -35, 0 }, 0, { 0, 0 }, { 103, 103, 103, 255 } } },
    { { { -25, -35, 25 }, 0, { 0, 0 }, { 121, 121, 121, 255 } } },
    { { { 0, -50, 0 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
};
static const u8 k3BallTris[48][3] = {
    { 0, 1, 2 },
    { 0, 2, 3 },
    { 0, 3, 4 },
    { 0, 4, 5 },
    { 0, 5, 6 },
    { 0, 6, 7 },
    { 0, 7, 8 },
    { 0, 8, 1 },
    { 1, 9, 10 },
    { 1, 10, 2 },
    { 2, 10, 11 },
    { 2, 11, 3 },
    { 3, 11, 12 },
    { 3, 12, 4 },
    { 4, 12, 13 },
    { 4, 13, 5 },
    { 5, 13, 14 },
    { 5, 14, 6 },
    { 6, 14, 15 },
    { 6, 15, 7 },
    { 7, 15, 16 },
    { 7, 16, 8 },
    { 8, 16, 9 },
    { 8, 9, 1 },
    { 9, 17, 18 },
    { 9, 18, 10 },
    { 10, 18, 19 },
    { 10, 19, 11 },
    { 11, 19, 20 },
    { 11, 20, 12 },
    { 12, 20, 21 },
    { 12, 21, 13 },
    { 13, 21, 22 },
    { 13, 22, 14 },
    { 14, 22, 23 },
    { 14, 23, 15 },
    { 15, 23, 24 },
    { 15, 24, 16 },
    { 16, 24, 17 },
    { 16, 17, 9 },
    { 25, 18, 17 },
    { 25, 19, 18 },
    { 25, 20, 19 },
    { 25, 21, 20 },
    { 25, 22, 21 },
    { 25, 23, 22 },
    { 25, 24, 23 },
    { 25, 17, 24 },
};

#endif

#if defined(K3_WITH_STAR)
/* A five-pointed star 100 units across, facing +z, puffed out front and back */
static const Vtx k3StarVtx[12] = {
    { { { 0, 0, 15 }, 0, { 0, 0 }, { 218, 218, 218, 255 } } },
    { { { 0, 0, -15 }, 0, { 0, 0 }, { 158, 158, 158, 255 } } },
    { { { 0, 50, 0 }, 0, { 0, 0 }, { 224, 224, 224, 255 } } },
    { { { -12, 17, 0 }, 0, { 0, 0 }, { 209, 209, 209, 255 } } },
    { { { -48, 15, 0 }, 0, { 0, 0 }, { 179, 179, 179, 255 } } },
    { { { -20, -6, 0 }, 0, { 0, 0 }, { 147, 147, 147, 255 } } },
    { { { -29, -40, 0 }, 0, { 0, 0 }, { 124, 124, 124, 255 } } },
    { { { 0, -21, 0 }, 0, { 0, 0 }, { 118, 118, 118, 255 } } },
    { { { 29, -40, 0 }, 0, { 0, 0 }, { 133, 133, 133, 255 } } },
    { { { 20, -6, 0 }, 0, { 0, 0 }, { 163, 163, 163, 255 } } },
    { { { 48, 15, 0 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 12, 17, 0 }, 0, { 0, 0 }, { 218, 218, 218, 255 } } },
};
static const u8 k3StarTris[20][3] = {
    { 0, 2, 3 },
    { 1, 3, 2 },
    { 0, 3, 4 },
    { 1, 4, 3 },
    { 0, 4, 5 },
    { 1, 5, 4 },
    { 0, 5, 6 },
    { 1, 6, 5 },
    { 0, 6, 7 },
    { 1, 7, 6 },
    { 0, 7, 8 },
    { 1, 8, 7 },
    { 0, 8, 9 },
    { 1, 9, 8 },
    { 0, 9, 10 },
    { 1, 10, 9 },
    { 0, 10, 11 },
    { 1, 11, 10 },
    { 0, 11, 2 },
    { 1, 2, 11 },
};

#endif

#if defined(K3_WITH_CONE)
/* A cone 100 units tall and wide, its point up (+y) */
static const Vtx k3ConeVtx[8] = {
    { { { 0, 50, 0 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { 0, -50, 50 }, 0, { 0, 0 }, { 223, 223, 223, 255 } } },
    { { { 43, -50, 25 }, 0, { 0, 0 }, { 219, 219, 219, 255 } } },
    { { { 43, -50, -25 }, 0, { 0, 0 }, { 195, 195, 195, 255 } } },
    { { { 0, -50, -50 }, 0, { 0, 0 }, { 175, 175, 175, 255 } } },
    { { { -43, -50, -25 }, 0, { 0, 0 }, { 178, 178, 178, 255 } } },
    { { { -43, -50, 25 }, 0, { 0, 0 }, { 202, 202, 202, 255 } } },
    { { { 0, -50, 0 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
};
static const u8 k3ConeTris[12][3] = {
    { 0, 1, 2 },
    { 7, 2, 1 },
    { 0, 2, 3 },
    { 7, 3, 2 },
    { 0, 3, 4 },
    { 7, 4, 3 },
    { 0, 4, 5 },
    { 7, 5, 4 },
    { 0, 5, 6 },
    { 7, 6, 5 },
    { 0, 6, 1 },
    { 7, 1, 6 },
};

#endif

#if defined(K3_WITH_CYL)
/* A cylinder 100 units tall and wide, standing on its end (+y up) */
static const Vtx k3CylVtx[18] = {
    { { { 0, 50, 50 }, 0, { 0, 0 }, { 214, 214, 214, 255 } } },
    { { { 35, 50, 35 }, 0, { 0, 0 }, { 213, 213, 213, 255 } } },
    { { { 50, 50, 0 }, 0, { 0, 0 }, { 196, 196, 196, 255 } } },
    { { { 35, 50, -35 }, 0, { 0, 0 }, { 171, 171, 171, 255 } } },
    { { { 0, 50, -50 }, 0, { 0, 0 }, { 154, 154, 154, 255 } } },
    { { { -35, 50, -35 }, 0, { 0, 0 }, { 154, 154, 154, 255 } } },
    { { { -50, 50, 0 }, 0, { 0, 0 }, { 172, 172, 172, 255 } } },
    { { { -35, 50, 35 }, 0, { 0, 0 }, { 196, 196, 196, 255 } } },
    { { { 0, -50, 50 }, 0, { 0, 0 }, { 176, 176, 176, 255 } } },
    { { { 35, -50, 35 }, 0, { 0, 0 }, { 176, 176, 176, 255 } } },
    { { { 50, -50, 0 }, 0, { 0, 0 }, { 158, 158, 158, 255 } } },
    { { { 35, -50, -35 }, 0, { 0, 0 }, { 134, 134, 134, 255 } } },
    { { { 0, -50, -50 }, 0, { 0, 0 }, { 116, 116, 116, 255 } } },
    { { { -35, -50, -35 }, 0, { 0, 0 }, { 117, 117, 117, 255 } } },
    { { { -50, -50, 0 }, 0, { 0, 0 }, { 134, 134, 134, 255 } } },
    { { { -35, -50, 35 }, 0, { 0, 0 }, { 159, 159, 159, 255 } } },
    { { { 0, 50, 0 }, 0, { 0, 0 }, { 240, 240, 240, 255 } } },
    { { { 0, -50, 0 }, 0, { 0, 0 }, { 90, 90, 90, 255 } } },
};
static const u8 k3CylTris[32][3] = {
    { 0, 8, 9 },
    { 0, 9, 1 },
    { 16, 0, 1 },
    { 17, 9, 8 },
    { 1, 9, 10 },
    { 1, 10, 2 },
    { 16, 1, 2 },
    { 17, 10, 9 },
    { 2, 10, 11 },
    { 2, 11, 3 },
    { 16, 2, 3 },
    { 17, 11, 10 },
    { 3, 11, 12 },
    { 3, 12, 4 },
    { 16, 3, 4 },
    { 17, 12, 11 },
    { 4, 12, 13 },
    { 4, 13, 5 },
    { 16, 4, 5 },
    { 17, 13, 12 },
    { 5, 13, 14 },
    { 5, 14, 6 },
    { 16, 5, 6 },
    { 17, 14, 13 },
    { 6, 14, 15 },
    { 6, 15, 7 },
    { 16, 6, 7 },
    { 17, 15, 14 },
    { 7, 15, 8 },
    { 7, 8, 0 },
    { 16, 7, 0 },
    { 17, 8, 15 },
};

#endif

#if defined(K3_WITH_POT)
/* A pot 100 units tall, its bottom at -50 and its open neck at +50 */
static const Vtx k3PotVtx[32] = {
    { { { 0, -50, 30 }, 0, { 0, 0 }, { 159, 159, 159, 255 } } },
    { { { 21, -50, 21 }, 0, { 0, 0 }, { 159, 159, 159, 255 } } },
    { { { 30, -50, 0 }, 0, { 0, 0 }, { 145, 145, 145, 255 } } },
    { { { 21, -50, -21 }, 0, { 0, 0 }, { 125, 125, 125, 255 } } },
    { { { 0, -50, -30 }, 0, { 0, 0 }, { 111, 111, 111, 255 } } },
    { { { -21, -50, -21 }, 0, { 0, 0 }, { 111, 111, 111, 255 } } },
    { { { -30, -50, 0 }, 0, { 0, 0 }, { 125, 125, 125, 255 } } },
    { { { -21, -50, 21 }, 0, { 0, 0 }, { 145, 145, 145, 255 } } },
    { { { 0, -5, 50 }, 0, { 0, 0 }, { 196, 196, 196, 255 } } },
    { { { 35, -5, 35 }, 0, { 0, 0 }, { 196, 196, 196, 255 } } },
    { { { 50, -5, 0 }, 0, { 0, 0 }, { 182, 182, 182, 255 } } },
    { { { 35, -5, -35 }, 0, { 0, 0 }, { 162, 162, 162, 255 } } },
    { { { 0, -5, -50 }, 0, { 0, 0 }, { 148, 148, 148, 255 } } },
    { { { -35, -5, -35 }, 0, { 0, 0 }, { 149, 149, 149, 255 } } },
    { { { -50, -5, 0 }, 0, { 0, 0 }, { 163, 163, 163, 255 } } },
    { { { -35, -5, 35 }, 0, { 0, 0 }, { 183, 183, 183, 255 } } },
    { { { 0, 32, 22 }, 0, { 0, 0 }, { 226, 226, 226, 255 } } },
    { { { 16, 32, 16 }, 0, { 0, 0 }, { 226, 226, 226, 255 } } },
    { { { 22, 32, 0 }, 0, { 0, 0 }, { 212, 212, 212, 255 } } },
    { { { 16, 32, -16 }, 0, { 0, 0 }, { 192, 192, 192, 255 } } },
    { { { 0, 32, -22 }, 0, { 0, 0 }, { 178, 178, 178, 255 } } },
    { { { -16, 32, -16 }, 0, { 0, 0 }, { 179, 179, 179, 255 } } },
    { { { -22, 32, 0 }, 0, { 0, 0 }, { 193, 193, 193, 255 } } },
    { { { -16, 32, 16 }, 0, { 0, 0 }, { 213, 213, 213, 255 } } },
    { { { 0, 50, 29 }, 0, { 0, 0 }, { 226, 226, 226, 255 } } },
    { { { 21, 50, 21 }, 0, { 0, 0 }, { 226, 226, 226, 255 } } },
    { { { 29, 50, 0 }, 0, { 0, 0 }, { 212, 212, 212, 255 } } },
    { { { 21, 50, -21 }, 0, { 0, 0 }, { 192, 192, 192, 255 } } },
    { { { 0, 50, -29 }, 0, { 0, 0 }, { 178, 178, 178, 255 } } },
    { { { -21, 50, -21 }, 0, { 0, 0 }, { 179, 179, 179, 255 } } },
    { { { -29, 50, 0 }, 0, { 0, 0 }, { 193, 193, 193, 255 } } },
    { { { -21, 50, 21 }, 0, { 0, 0 }, { 213, 213, 213, 255 } } },
};
static const u8 k3PotTris[54][3] = {
    { 0, 8, 9 },
    { 0, 9, 1 },
    { 1, 9, 10 },
    { 1, 10, 2 },
    { 2, 10, 11 },
    { 2, 11, 3 },
    { 3, 11, 12 },
    { 3, 12, 4 },
    { 4, 12, 13 },
    { 4, 13, 5 },
    { 5, 13, 14 },
    { 5, 14, 6 },
    { 6, 14, 15 },
    { 6, 15, 7 },
    { 7, 15, 8 },
    { 7, 8, 0 },
    { 8, 16, 17 },
    { 8, 17, 9 },
    { 9, 17, 18 },
    { 9, 18, 10 },
    { 10, 18, 19 },
    { 10, 19, 11 },
    { 11, 19, 20 },
    { 11, 20, 12 },
    { 12, 20, 21 },
    { 12, 21, 13 },
    { 13, 21, 22 },
    { 13, 22, 14 },
    { 14, 22, 23 },
    { 14, 23, 15 },
    { 15, 23, 16 },
    { 15, 16, 8 },
    { 16, 24, 25 },
    { 16, 25, 17 },
    { 17, 25, 26 },
    { 17, 26, 18 },
    { 18, 26, 27 },
    { 18, 27, 19 },
    { 19, 27, 28 },
    { 19, 28, 20 },
    { 20, 28, 29 },
    { 20, 29, 21 },
    { 21, 29, 30 },
    { 21, 30, 22 },
    { 22, 30, 31 },
    { 22, 31, 23 },
    { 23, 31, 24 },
    { 23, 24, 16 },
    { 0, 2, 1 },
    { 0, 3, 2 },
    { 0, 4, 3 },
    { 0, 5, 4 },
    { 0, 6, 5 },
    { 0, 7, 6 },
};
#endif

typedef struct
{
    const Vtx*  vtx;
    const u8*   tris;
    u8          vtxCount;
    u8          triCount;
}
K3ShapeDef;

#define K3_DEF(n)   { k3##n##Vtx, &k3##n##Tris[0][0], ARRAY_COUNT(k3##n##Vtx), ARRAY_COUNT(k3##n##Tris) }

static const K3ShapeDef kK3Shapes[K3_SHAPES] = {
#if defined(K3_WITH_CUBE)
    [K3_CUBE] = K3_DEF(Cube),
#endif
#if defined(K3_WITH_BALL)
    [K3_BALL] = K3_DEF(Ball),
#endif
#if defined(K3_WITH_STAR)
    [K3_STAR] = K3_DEF(Star),
#endif
#if defined(K3_WITH_CONE)
    [K3_CONE] = K3_DEF(Cone),
#endif
#if defined(K3_WITH_CYL)
    [K3_CYL] = K3_DEF(Cyl),
#endif
#if defined(K3_WITH_POT)
    [K3_POT] = K3_DEF(Pot),
#endif
};

static GraphicsContext* sK3Gfx;
static Gfx**            sK3Dl;

void K3_Begin(PlayState* play, int xlu)
{
    Gfx* dl;

    sK3Gfx = play->state.gfxCtx;
    if (xlu)
    {
        Gfx_SetupDL25_Xlu(sK3Gfx);
        sK3Dl = &sK3Gfx->polyXlu.append;
    }
    else
    {
        Gfx_SetupDL25_Opa(sK3Gfx);
        sK3Dl = &sK3Gfx->polyOpa.append;
    }
    dl = *sK3Dl;
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | G_FOG);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    /* The color times the shading; its alpha alone (the shade's alpha is the fog) */
    gDPSetCombineLERP(dl++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    *sK3Dl = dl;
}

void K3_Glow(int on)
{
    Gfx* dl;

    dl = *sK3Dl;
    gDPPipeSync(dl++);
    if (on)
    {
        gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    else
    {
        gDPSetCombineLERP(dl++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    *sK3Dl = dl;
}

void K3_Shape(int shape, u32 rgba)
{
    const K3ShapeDef* s;
    const u8* t;
    Gfx* dl;
    int i;

    s = &kK3Shapes[shape];
    t = s->tris;
    dl = *sK3Dl;
    gSPMatrix(dl++, Matrix_Finalize(sK3Gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    gSPVertex(dl++, s->vtx, s->vtxCount, 0);
    for (i = 0; i + 1 < s->triCount; i += 2)
    {
        gSP2Triangles(dl++, t[0], t[1], t[2], 0, t[3], t[4], t[5], 0);
        t += 6;
    }
    if (i < s->triCount)
    {
        gSP1Triangle(dl++, t[0], t[1], t[2], 0);
    }
    *sK3Dl = dl;
}

void K3_Frame(MtxF* out, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale)
{
    Vec3s rot;

    rot.x = pitch;
    rot.y = yaw;
    rot.z = roll;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(pos->x, pos->y, pos->z, &rot);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Get(out);
    Matrix_Pop();
}

#if defined(K3_WITH_HELPERS)
void K3_LimbFrame(MtxF* out, Vec3f* pos, Vec3s* rot)
{
    Matrix_Push();
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Get(out);
    Matrix_Pop();
}

#endif

void K3_PartR(int shape, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 w, f32 h, f32 d, u32 rgba)
{
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    Matrix_Translate(x, y, z, MTXMODE_APPLY);
    if (rx || ry || rz)
        Matrix_RotateZYX(rx, ry, rz, MTXMODE_APPLY);
    Matrix_Scale(w * 0.01f, h * 0.01f, d * 0.01f, MTXMODE_APPLY);
    K3_Shape(shape, rgba);
    Matrix_Pop();
}

void K3_Part(int shape, const MtxF* f, f32 x, f32 y, f32 z, f32 w, f32 h, f32 d, u32 rgba)
{
    K3_PartR(shape, f, x, y, z, 0, 0, 0, w, h, d, rgba);
}

#if defined(K3_WITH_HELPERS)
void K3_Beam(const Vec3f* a, const Vec3f* b, f32 thick, u32 rgba)
{
    Vec3s rot;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 len;

    dx = b->x - a->x;
    dy = b->y - a->y;
    dz = b->z - a->z;
    len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.5f)
        return;
    rot.x = Math_Vec3f_Pitch((Vec3f*)a, (Vec3f*)b);
    rot.y = Math_Vec3f_Yaw((Vec3f*)a, (Vec3f*)b);
    rot.z = 0;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(a->x + dx * 0.5f, a->y + dy * 0.5f, a->z + dz * 0.5f, &rot);
    Matrix_Scale(thick * 0.01f, thick * 0.01f, len * 0.01f, MTXMODE_APPLY);
    K3_Shape(K3_CUBE, rgba);
    Matrix_Pop();
}

#endif

#if defined(K3_WITH_HELPERS) || defined(K3_WITH_AT)
void K3_At(int shape, const Vec3f* pos, f32 size, u32 rgba)
{
    Matrix_Push();
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_Scale(size * 0.01f, size * 0.01f, size * 0.01f, MTXMODE_APPLY);
    K3_Shape(shape, rgba);
    Matrix_Pop();
}
#endif

#if defined(K3_WITH_HELPERS)
void K3_Cucco(const MtxF* f, s16 flap, u32 body)
{
    /* Legs, then the body, head, comb, wattle, beak, eyes, tail and wings */
    K3_Part(K3_CUBE, f, -3.5f, 3.f, 0.f, 1.5f, 6.f, 1.5f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, 3.5f, 3.f, 0.f, 1.5f, 6.f, 1.5f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, -3.5f, 0.5f, 1.5f, 3.f, 1.f, 5.f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, 3.5f, 0.5f, 1.5f, 3.f, 1.f, 5.f, 0xf0a020ff);
    K3_Part(K3_BALL, f, 0.f, 13.f, -1.f, 16.f, 14.f, 20.f, body);
    K3_Part(K3_BALL, f, 0.f, 22.f, 7.f, 10.f, 11.f, 10.f, body);
    K3_Part(K3_CUBE, f, 0.f, 28.5f, 7.f, 2.5f, 4.f, 7.f, 0xe02020ff);
    K3_Part(K3_BALL, f, 0.f, 17.5f, 11.5f, 3.f, 4.f, 3.f, 0xe02020ff);
    K3_PartR(K3_CONE, f, 0.f, 21.f, 13.f, 0x4000, 0, 0, 3.5f, 5.f, 3.f, 0xf8c030ff);
    K3_Part(K3_CUBE, f, -4.2f, 23.5f, 10.f, 1.5f, 2.f, 1.5f, 0x101010ff);
    K3_Part(K3_CUBE, f, 4.2f, 23.5f, 10.f, 1.5f, 2.f, 1.5f, 0x101010ff);
    K3_PartR(K3_CONE, f, 0.f, 18.f, -11.f, -0x1800, 0, 0, 7.f, 10.f, 4.f, body);
    K3_PartR(K3_BALL, f, -8.f, 14.f, -1.f, 0, 0, flap, 4.f, 10.f, 14.f, body);
    K3_PartR(K3_BALL, f, 8.f, 14.f, -1.f, 0, 0, -flap, 4.f, 10.f, 14.f, body);
}

#endif

void K3_Tint(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights)
{
    GraphicsContext* gfx;
    Gfx** lists[2];
    Gfx* dl;

    gfx = play->state.gfxCtx;
    lists[0] = &gfx->polyOpa.append;
    lists[1] = &gfx->polyXlu.append;
    for (int i = 0; i < 2; ++i)
    {
        dl = *lists[i];
        gDPPipeSync(dl++);
        gDPSetFogColor(dl++, r, g, b, 255);
        gSPFogPosition(dl++, 0, far);
        if (lights)
        {
            gSPSetLights1(dl++, (*lights));
        }
        *lists[i] = dl;
    }
}

void K3_TintEnd(PlayState* play)
{
    GraphicsContext* gfx;
    LightContext* l;
    Gfx** lists[2];
    Gfx* dl;

    gfx = play->state.gfxCtx;
    l = &play->lightCtx;
    lists[0] = &gfx->polyOpa.append;
    lists[1] = &gfx->polyXlu.append;
    for (int i = 0; i < 2; ++i)
    {
        /* The scene's fog back, as Play_SetFog puts it */
        dl = *lists[i];
        gDPPipeSync(dl++);
        gDPSetFogColor(dl++, l->fogColor[0], l->fogColor[1], l->fogColor[2], 0);
        if (l->fogNear >= 1000)
        {
            gSPFogFactor(dl++, 0, 0);
        }
        else if (l->fogNear >= 997)
        {
            gSPFogFactor(dl++, 0x7fff, 0x8100);
        }
        else if (l->fogNear < 0)
        {
            gSPFogFactor(dl++, 0, 255);
        }
        else
        {
            gSPFogPosition(dl++, l->fogNear, 1000);
        }
        *lists[i] = dl;
    }
}
