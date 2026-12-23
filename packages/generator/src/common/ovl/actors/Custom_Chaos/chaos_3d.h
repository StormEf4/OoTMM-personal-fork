#ifndef CUSTOM_CHAOS_3D_H
#define CUSTOM_CHAOS_3D_H

/*
 * Fork: Chaos Mode, simple 3D things in the world (chaos_3d.inc): boxes,
 * balls, stars, cones, cylinders and pots, put together into what an effect
 * adds to the world (the Creeper, the Smash Ball, cuccos, Laser Grid's
 * beams...). They are drawn with the scene's camera, depth and fog, so walls
 * hide them, unlike what is drawn on the screen.
 *
 * A shape is 100 units wide, lit by the scene's own lights (the sun, the
 * room's light, torches near Link) times the color it is drawn with; a
 * detailed one (rounded edges) when it is big on the screen. Drawn from an effect
 * pack's drawWorld (right after Link is drawn) or an actor's draw:
 * K3_Begin first, then the parts. A frame (MtxF) is where a thing is and how
 * it is turned and sized (K3_Frame), or a limb of Link's (his head...); its
 * parts are placed in it.
 *
 * What deserves better than shapes has a model (chaos_models.h, sculpted by
 * scripts/chaos-models.py): one smooth mesh with textures and polished metal,
 * K3_Model instead of the parts. It is in memory only while it is drawn.
 *
 * Their code is in the Chaos module, once (k3.c, which includes
 * chaos_3d.inc): a pack calls them through gPackCore->lib (chaos_pack.h).
 */
#include "chaos_models.h"

enum
{
    K3_CUBE,
    K3_BALL,
    K3_STAR,        /* Five points, flat, facing +z */
    K3_SHAPES,
};

/* Colors are 0xRRGGBBAA; an alpha under 255 needs K3_Begin(play, 1) */
void K3_Begin(PlayState* play, int xlu);        /* Before drawing: the opaque list (0) or the see-through one (1) */
void K3_Glow(int on);                           /* The color alone, no shading: beams, sparks (until K3_Begin) */
void K3_Shape(int shape, u32 rgba);             /* One shape at the current matrix */
void K3_Frame(MtxF* out, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale);
void K3_LimbFrame(MtxF* out, Vec3f* pos, Vec3s* rot);  /* In a limb hook of Link's: the limb's own frame */
/* A part: its middle at (x, y, z) in the frame, w by h by d units (along x, y, z) */
void K3_Part(int shape, const MtxF* f, f32 x, f32 y, f32 z, f32 w, f32 h, f32 d, u32 rgba);
/* The same, turned (Matrix_RotateZYX's order) around its middle */
void K3_PartR(int shape, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 w, f32 h, f32 d, u32 rgba);
void K3_Beam(const Vec3f* a, const Vec3f* b, f32 thick, u32 rgba);     /* A box from a to b */
void K3_At(int shape, const Vec3f* pos, f32 size, u32 rgba);           /* Upright, its middle at pos */
/* A soft light facing the camera, `size` across, around what is at pos, in the see-through list (after K3_Begin(play, 1)); K3_Glow's colors after it */
void K3_Halo(const Vec3f* pos, f32 size, u32 rgba);
/* A model (K3M_...), its own origin at the frame's; rgba: the color it leaves open (see its comment) */
void K3_Model(int model, const MtxF* f, u32 rgba);
/* The same, placed, turned and sized (1: as it is; a size under 0: mirrored) in the frame */
void K3_ModelR(int model, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 sx, f32 sy, f32 sz, u32 rgba);
void K3_ModelsFree(u32 unused);     /* The module: gives back the memory of the models not drawn for as many frames */
void K3_Bomb(const MtxF* f, int hot);              /* A lit bomb 20 units wide, its middle at the frame's; hot: red, about to blow */
void K3_Cucco(const MtxF* f, s16 flap, u32 body);   /* A cucco 30 units tall, its feet at the frame's middle, facing +z */

/* What is drawn next (an actor's draw) is tinted toward a color, as the
 * game's damage flash does it: far from about 1200 (strong) to 4500 (light) */
void K3_Tint(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights);
void K3_TintEnd(PlayState* play);

#endif
