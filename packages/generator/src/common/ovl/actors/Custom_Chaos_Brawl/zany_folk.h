#ifndef CUSTOM_CHAOS_ZANY_FOLK_H
#define CUSTOM_CHAOS_ZANY_FOLK_H

/*
 * Fork: people of chaos's own for the "Zany" packs (zany_local.h): a body
 * with a head for each of them, and arms, hands and legs that they share.
 * No actors, so they need nothing of the area's memory. 48 tall, feet at the
 * origin, facing +z.
 */
#include "zany_local.h"

typedef struct
{
    u16     body;
    u32     shirt;      /* The body's color, for those that have one to give, and their sleeves' */
    u32     trousers;   /* 0: no legs to see */
    u32     hands;
}
FolkLook;

#define FOLK_SKIN       0xf0c090ff

/* Arms: 0 down, -0x4000 straight ahead, -0x8000 up */
WILD_SHARED void Folk_Pose(const MtxF* f, const FolkLook* look, s16 legs, s16 left, s16 right)
{
    MtxF g;

    K3_Model(look->body, f, look->shirt);
    if (look->trousers)
    {
        K3_ModelR(K3M_FOLK_LEG, f, 4.f, 17.f, 0.f, legs, 0, 0, 1.f, 1.f, 1.f, look->trousers);
        K3_ModelR(K3M_FOLK_LEG, f, -4.f, 17.f, 0.f, -legs, 0, 0, 1.f, 1.f, 1.f, look->trousers);
    }
    Zany_Sub(&g, f, 7.6f, 30.f, 0.f, left, 0, 0x600, 1.f);
    K3_Model(K3M_FOLK_ARM, &g, look->shirt);
    K3_ModelR(K3M_FOLK_HAND, &g, 0.f, -13.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, look->hands);
    Zany_Sub(&g, f, -7.6f, 30.f, 0.f, right, 0, -0x600, 1.f);
    K3_Model(K3M_FOLK_ARM, &g, look->shirt);
    K3_ModelR(K3M_FOLK_HAND, &g, 0.f, -13.f, 0.f, 0, 0, 0, -1.f, 1.f, 1.f, look->hands);
}

/* As it walks: arms and legs in turn */
static inline void Folk_Walk(MtxF* f, const ZanyWalker* w, const FolkLook* look, f32 scale)
{
    s16 s;

    s = w->speed > 0.f ? (s16)(Math_SinS(w->step) * (w->speed > 6.f ? 0x2c00 : 0x1c00)) : 0;
    Zany_WalkerFrame(f, w, 3.f, scale);
    Folk_Pose(f, look, s, -s, s);
}

/* What someone says, over their head, but below the first name of the list at the left */
WILD_SHARED void Folk_Say(PlayState* play, Gfx** dl, const Vec3f* at, const char* text, u32 fill, u32 ink)
{
    f32 x;
    f32 y;
    f32 w;

    if (!Pack_Project(play, at, &x, &y, &w))
        return;
    Art_Bubble(dl, Wild_Clamp(x, 70.f, 250.f), Wild_Clamp(y, 106.f, LOW(190.f)), text, fill, ink);
}

#endif
