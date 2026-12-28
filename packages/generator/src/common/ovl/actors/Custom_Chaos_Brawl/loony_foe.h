#ifndef CUSTOM_CHAOS_LOONY_FOE_H
#define CUSTOM_CHAOS_LOONY_FOE_H

/*
 * Fork: whoever plays an enemy's part in a "Loony" effect: the game's own
 * enemies of the area, or two imps of chaos's own (zany_imp.h) where it has
 * none, so that the effect works everywhere. One LoonyFoe each; what the
 * effect keeps of it is in its state, time, wait, n and turn.
 */
#include "loony_local.h"
#include "zany_imp.h"

#define FOES            6
#define IMPS_AGAIN      (5 * FPS)       /* Before beaten imps are followed by others */

typedef struct
{
    Actor*  actor;      /* NULL: an imp */
    ZanyImp imp;
    u8      on;
    u8      state;      /* 0: on its own */
    u8      time;
    u8      n;
    u8      hurt;       /* Link hit it this frame */
    u8      moved;      /* Its shape is turned or sized by us: Foe_Up gives it back */
    u16     wait;
    s16     turn;
    s16     spin;
    Vec3s   rot;
    Vec3f   scale;
    Vec3f   from;
    Vec3f   to;
}
LoonyFoe;

typedef struct
{
    LoonyFoe    foe[FOES];
    u8          again;
}
LoonyFoes;

static inline Vec3f* Foe_Pos(LoonyFoe* f)
{
    return f->actor ? &f->actor->world.pos : &f->imp.w.pos;
}

static inline s16* Foe_Yaw(LoonyFoe* f)
{
    return f->actor ? &f->actor->shape.rot.y : &f->imp.w.yaw;
}

/* To its middle, from its feet */
static inline f32 Foe_Mid(const LoonyFoe* f)
{
    return f->actor ? Wild_Middle(f->actor) : 15.f * f->imp.size;
}

/* From its feet to over its head */
static inline f32 Foe_Top(const LoonyFoe* f)
{
    return f->actor ? Wild_Clamp((f->actor->focus.pos.y - f->actor->world.pos.y) * 1.25f, 24.f, 110.f) : 34.f * f->imp.size;
}

/* It does nothing of its own this frame */
static inline void Foe_Hold(LoonyFoe* f)
{
    if (f->actor)
        Brawl_Hold(f->actor);
    f->imp.w.speed = 0.f;
}

static inline void Foe_Turn(LoonyFoe* f, s16 yaw, s16 step)
{
    Math_ScaledStepToS(Foe_Yaw(f), yaw, step);
    if (f->actor)
        f->actor->world.rot.y = f->actor->shape.rot.y;
}

/* A way toward a place, on top of what it does itself */
WILD_SHARED void Foe_Walk(PlayState* play, LoonyFoe* f, const Vec3f* to, f32 speed)
{
    if (!f->actor)
    {
        Zany_Walk(play, &f->imp.w, to, speed, 0x1000);
        return;
    }
    Brawl_StepToward(play, f->actor, to, speed);
    Foe_Turn(f, Wild_Yaw(&f->actor->world.pos, to), 0xc00);
}

/* Before its shape is turned or sized (world, not just drawn): how it was */
WILD_SHARED void Foe_Take(LoonyFoe* f)
{
    if (f->moved)
        return;
    f->moved = 1;
    if (!f->actor)
        return;
    f->rot = f->actor->shape.rot;
    f->scale = f->actor->scale;
}

WILD_SHARED void Foe_Up(LoonyFoe* f)
{
    if (!f->moved)
        return;
    f->moved = 0;
    if (!f->actor)
        return;
    f->actor->shape.rot.x = f->rot.x;
    f->actor->shape.rot.z = f->rot.z;
    f->actor->scale = f->scale;
}

static inline int Foe_Near(Player* link, const Vec3f* pos, f32 range)
{
    return Wild_DistXZ(pos, &link->actor.world.pos) < range && fabsf(pos->y - link->actor.world.pos.y) < 250.f;
}

/* Who is there, every frame. `imps`: as many of chaos's own while the area has no enemies */
WILD_SHARED void Foes_Sync(PlayState* play, Player* link, LoonyFoes* foes, int imps, f32 size)
{
    LoonyFoe* f;
    LoonyFoe* spare;
    Vec3f at;
    Vec3f mid;
    int count;

    count = 0;
    for (f = foes->foe; f < foes->foe + FOES; ++f)
    {
        f->hurt = 0;
        if (f->on && f->actor)
        {
            f->on = Brawl_EnemyOk(play, f->actor) && (f->state || Foe_Near(link, &f->actor->world.pos, 900.f));
            for (int i = 0; f->on && i < gPackEv.enemyHits && i < PACK_HITS; ++i)
                f->hurt |= gPackEv.hitEnemy[i] == f->actor;
        }
        else if (f->on)
        {
            f->on = f->imp.on;
            if (f->on && f->imp.hurt)
                f->imp.hurt--;
            mid = Imp_Mid(&f->imp);
            if (f->on && !f->imp.hurt && Zany_Struck(play, link, &mid, 34.f + 20.f * f->imp.size))
            {
                f->hurt = 1;
                f->imp.hurt = 14;
                PlaySound(SFX_STRIKE);
                Brawl_HitMark(play, HITMARK_WHITE, &mid);
                if (--f->imp.hp == 0)
                {
                    Imp_Out(&f->imp);
                    f->on = 0;
                }
            }
        }
        if (f->wait)
            f->wait--;
        count += f->on;
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || !Foe_Near(link, &a->world.pos, 640.f))
            continue;
        spare = NULL;
        for (f = foes->foe; f < foes->foe + FOES; ++f)
        {
            if (f->on && f->actor == a)
                break;
            if (!f->on)
                spare = f;
        }
        if (f < foes->foe + FOES || !spare)
            continue;
        memset(spare, 0, sizeof(*spare));
        spare->actor = a;
        spare->on = 1;
        spare->wait = FPS / 2 + Pack_Rand(2 * FPS);
        count++;
    }
    if (count)
    {
        foes->again = IMPS_AGAIN;
        return;
    }
    if (foes->again)
    {
        foes->again--;
        return;
    }
    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < imps && i < FOES; ++i)
    {
        f = &foes->foe[i];
        if (!Zany_SpotSeen(play, 130.f, 230.f, &at))
            continue;
        memset(f, 0, sizeof(*f));
        Imp_Set(&f->imp, &at, Wild_Yaw(&at, &link->actor.world.pos), size, 3);
        f->on = 1;
        f->wait = FPS + Pack_Rand(FPS);
        at.y += 16.f * size;
        Pack_Burst(&at, PART_SMOKE, 10, 4.f, 0x604080d0);
    }
}

/* The effect is over: every enemy its own again */
WILD_SHARED void Foes_Over(PlayState* play, LoonyFoes* foes)
{
    f32 floor;

    for (LoonyFoe* f = foes->foe; f < foes->foe + FOES; ++f)
    {
        if (!f->on)
            continue;
        if (!f->actor)
        {
            Imp_Out(&f->imp);
            f->on = 0;
            continue;
        }
        if (!Brawl_EnemyOk(play, f->actor))
            continue;
        if (f->moved)
        {
            floor = Brawl_FloorAt(play, &f->actor->world.pos, 60.f);
            if (f->state && f->actor->world.pos.y > floor)
                f->actor->world.pos.y = floor < f->actor->home.pos.y - 200.f ? f->actor->home.pos.y : floor;
        }
        Foe_Up(f);
        f->on = 0;
    }
    foes->again = 0;
}

#define EACH_FOE(f, foes)   for (LoonyFoe* f = (foes)->foe; f < (foes)->foe + FOES; ++f) if (f->on)

/* The imps among them: arms as given, or as they go if both are 0; pitch: leaning forward */
WILD_SHARED void Foe_DrawImp(PlayState* play, const LoonyFoe* f, s16 pitch, s16 left, s16 right, int club)
{
    const ZanyImp* m;
    MtxF at;
    Vec3f pos;
    s16 step;

    m = &f->imp;
    if (f->actor || Brawl_Outside(play, &m->w.pos, 90.f * m->size))
        return;
    pos = m->w.pos;
    pos.y += m->up;
    step = m->w.speed > 0.f ? Math_SinS(m->w.step) * 0x2000 : 0;
    if (!left && !right)
    {
        left = -step;
        right = club ? -0x4800 : step;
    }
    K3_Frame(&at, &pos, pitch, m->w.yaw, step / 6, m->size);
    Imp_Pose(&at, step, left, right, m->hurt & 2 ? 0xffffffff : m->color, club);
}

#endif
