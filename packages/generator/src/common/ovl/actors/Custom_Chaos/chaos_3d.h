#ifndef CUSTOM_CHAOS_3D_H
#define CUSTOM_CHAOS_3D_H

/*
 * Fork: Chaos Mode, simple 3D things in the world (chaos_3d.inc): boxes,
 * balls, stars, cones, cylinders and pots, put together into what an effect
 * adds to the world (the Creeper, the Smash Ball, cuccos, Laser Grid's
 * beams...). They are drawn with the scene's camera, depth and fog, so walls
 * hide them, unlike what is drawn on the screen.
 *
 * A shape is 100 units wide; its shading (lighter on top and in front) is in
 * its vertices, times the color it is drawn with. Drawn from an effect
 * pack's drawWorld (right after Link is drawn) or an actor's draw:
 * K3_Begin first, then the parts. A frame (MtxF) is where a thing is and how
 * it is turned and sized (K3_Frame), or a limb of Link's (his head...); its
 * parts are placed in it.
 *
 * Each pack that draws these includes chaos_3d.inc once, in its main file,
 * so these names are its own (PACK_NAME in front, as for chaos_pack.h).
 */
#if defined(PACK_NAME)
# define K3_Begin       PACK_SYM(PACK_NAME, K3Begin)
# define K3_Glow        PACK_SYM(PACK_NAME, K3Glow)
# define K3_Shape       PACK_SYM(PACK_NAME, K3Shape)
# define K3_Frame       PACK_SYM(PACK_NAME, K3Frame)
# define K3_Part        PACK_SYM(PACK_NAME, K3Part)
# define K3_PartR       PACK_SYM(PACK_NAME, K3PartR)
# define K3_Beam        PACK_SYM(PACK_NAME, K3Beam)
# define K3_At          PACK_SYM(PACK_NAME, K3At)
# define K3_Cucco       PACK_SYM(PACK_NAME, K3Cucco)
# define K3_Tint        PACK_SYM(PACK_NAME, K3Tint)
# define K3_TintEnd     PACK_SYM(PACK_NAME, K3TintEnd)
# define K3_LimbFrame   PACK_SYM(PACK_NAME, K3LimbFrame)
#endif

enum
{
    K3_CUBE,
    K3_BALL,
    K3_STAR,        /* Five points, flat, facing +z */
    K3_CONE,        /* Its point up (+y) */
    K3_CYL,         /* Standing on its end (+y up) */
    K3_POT,         /* Its bottom at -50, its open neck at +50 */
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
void K3_Cucco(const MtxF* f, s16 flap, u32 body);   /* A cucco 30 units tall, its feet at the frame's middle, facing +z */

/* What is drawn next (an actor's draw) is tinted toward a color, as the
 * game's damage flash does it: far from about 1200 (strong) to 4500 (light) */
void K3_Tint(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights);
void K3_TintEnd(PlayState* play);

#endif
