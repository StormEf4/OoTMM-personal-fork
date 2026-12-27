#ifndef CUSTOM_CHAOS_ZANY_IMP_H
#define CUSTOM_CHAOS_ZANY_IMP_H

/*
 * Fork: an enemy of chaos's own, for the "Zany" packs that need one where
 * the game has none (zany_local.h): an imp 30 tall with a club. No actor, so
 * it needs nothing of the area's memory; Link's sword and arrows hit it.
 */
#include "zany_local.h"

#define IMP_REACH       34.f
#define IMP_WAIT        (FPS * 3 / 2)

typedef struct
{
    ZanyWalker  w;
    f32         up;             /* Over the ground, and how fast it rises */
    f32         rise;
    u32         color;
    f32         size;
    u8          on;
    u8          hp;
    u8          hurt;           /* Frames since it was hit, counted down */
    u8          wait;           /* Before it strikes again */
    u8          swing;          /* Its club comes down */
}
ZanyImp;

static const u32 kImpColors[4] = { 0xd84838ff, 0x58a848ff, 0x5868d8ff, 0xd89030ff };

static inline void Imp_Set(ZanyImp* m, const Vec3f* pos, s16 yaw, f32 size, u8 hp)
{
    memset(m, 0, sizeof(*m));
    m->w.pos = *pos;
    m->w.yaw = yaw;
    m->size = size;
    m->hp = hp;
    m->on = 1;
    m->wait = FPS / 2;
    m->color = kImpColors[Pack_Rand(4)];
}

/* Its middle */
static inline Vec3f Imp_Mid(const ZanyImp* m)
{
    Vec3f p;

    p = m->w.pos;
    p.y += m->up + 16.f * m->size;
    return p;
}

/* In the air: up and down again. 1: it has just landed */
static inline int Imp_Fall(ZanyImp* m)
{
    if (m->up <= 0.f && m->rise <= 0.f)
        return 0;
    m->rise -= 1.2f;
    m->up += m->rise;
    if (m->up > 0.f)
        return 0;
    m->up = m->rise = 0.f;
    return 1;
}

static inline void Imp_Out(ZanyImp* m)
{
    Vec3f p;

    p = Imp_Mid(m);
    Pack_Burst(&p, PART_SMOKE, 10, 4.f, 0x604080d0);
    Pack_Burst(&p, PART_FLAME, 6, 3.f, m->color);
    m->on = 0;
    PlaySound(NA_SE_EN_EXTINCT);
}

/* After Link with it, and its club on his head. 0: it is no more */
WILD_SHARED int Imp_Update(PlayState* play, Player* link, ZanyImp* m, f32 speed)
{
    Vec3f mid;
    Vec3f to;
    f32 d;

    if (!m->on)
        return 0;
    Imp_Fall(m);
    if (m->wait)
        m->wait--;
    if (m->hurt)
        m->hurt--;
    if (m->swing)
    {
        m->swing--;
        if (m->swing == 5 && Wild_Dist(&m->w.pos, &link->actor.world.pos) < (IMP_REACH + 12.f) * m->size + 8.f)
        {
            Pack_Hurt(play, link, m->size > 2.f ? 2 * ONE_HEART : HALF_HEART, 0);
            ChaosBase_Fling(m->w.yaw, m->size > 2.f ? 14.f : 7.f, 8);
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 7, 4.f, 0xffe060ff);
            PlaySound(SFX_HAMMER);
        }
        return 1;
    }
    mid = Imp_Mid(m);
    if (!m->hurt && Zany_Struck(play, link, &mid, 34.f + 20.f * m->size))
    {
        m->hurt = 14;
        m->wait = FPS;
        PlaySound(SFX_STRIKE);
        Brawl_HitMark(play, HITMARK_WHITE, &mid);
        if (m->hp <= 1)
        {
            Imp_Out(m);
            return 0;
        }
        m->hp--;
        m->rise = 5.f;
    }
    if (m->hurt)
    {
        to = Wild_Ahead(&m->w.pos, Wild_Yaw(&link->actor.world.pos, &m->w.pos), 4.f, 0.f);
        if (!Brawl_Blocked(play, &m->w.pos, &to))
            m->w.pos = to;
        m->w.speed = 0.f;
        return 1;
    }
    d = Zany_Walk(play, &m->w, &link->actor.world.pos, Wild_DistXZ(&m->w.pos, &link->actor.world.pos) < IMP_REACH * m->size ? 0.f : speed, 0x900);
    if (d < IMP_REACH * m->size + 4.f && !m->wait && gChaosState.ctrl && fabsf(link->actor.world.pos.y - m->w.pos.y) < 40.f * m->size)
    {
        m->swing = 10;
        m->wait = IMP_WAIT;
        PlaySound(SFX_SWING);
    }
    return 1;
}

/* An imp in a frame of its own: its feet at the origin, facing +z. Arms: 0 down, -0x4000 straight ahead, -0x8000 up */
static inline void Imp_Pose(const MtxF* f, s16 legs, s16 left, s16 right, u32 color, int club)
{
    K3_Model(K3M_IMP_BODY, f, color);
    K3_ModelR(K3M_IMP_LEG, f, 3.3f, 9.f, 0.f, legs, 0, 0, 1.f, 1.f, 1.f, color);
    K3_ModelR(K3M_IMP_LEG, f, -3.3f, 9.f, 0.f, -legs, 0, 0, 1.f, 1.f, 1.f, color);
    K3_ModelR(K3M_IMP_ARM, f, 5.8f, 18.f, 0.f, left, 0, 0x500, 1.f, 1.f, 1.f, color);
    K3_ModelR(club ? K3M_IMP_CLUB : K3M_IMP_ARM, f, -5.8f, 18.f, 0.f, right, 0, -0x500, 1.f, 1.f, 1.f, color);
}

static inline void Imp_Draw(PlayState* play, const ZanyImp* m)
{
    MtxF f;
    Vec3f pos;
    s16 step;
    s16 arm;

    if (!m->on || Brawl_Outside(play, &m->w.pos, 60.f * m->size))
        return;
    pos = m->w.pos;
    pos.y += m->up;
    step = m->w.speed > 0.f ? Math_SinS(m->w.step) * 0x2000 : 0;
    arm = m->swing ? (m->swing > 5 ? -0x9000 : -0x2800) : -0x4800;
    K3_Frame(&f, &pos, m->hurt ? -0x1400 : m->swing && m->swing <= 5 ? 0x1000 : 0, m->w.yaw, step / 6, m->size);
    Imp_Pose(&f, step, m->up > 0.f || m->hurt ? -0x7000 : -step, arm, m->hurt & 2 ? 0xffffffff : m->color, 1);
}

#endif
