#ifndef CUSTOM_CHAOS_ZANY_LOCAL_H
#define CUSTOM_CHAOS_ZANY_LOCAL_H

/*
 * Fork: Chaos Mode's "Zany" packs: the effects of the eighth list,
 * CHAOS_SLINKY_LINK to CHAOS_STUCK_ON_REPEAT (seven of those about chaos
 * itself are in the module). They are Brawl packs like the Wild ones
 * (wild_local.h), with a few more helpers here, inlined in the files that use
 * them:
 *   Custom_Chaos_ZanyMeta    bar.c     the bar and what comes next
 *   Custom_Chaos_ZanyBody    body.c    what becomes of Link's body
 *   Custom_Chaos_ZanyLimbs   limbs.c   his arms, his stomach, his skin
 *   Custom_Chaos_ZanyMoves   moves.c   other ways to get around
 *   Custom_Chaos_ZanyFoes    foes.c    enemies
 *   Custom_Chaos_ZanyFolk    folk.c    people
 *   Custom_Chaos_ZanyCrowd   crowd.c   crowds, cows and a skunk
 *   Custom_Chaos_ZanyGear    gear.c    Link's sword and items
 *   Custom_Chaos_ZanySky     sky.c     what comes down from above
 *   Custom_Chaos_ZanyGround  ground.c  what comes out of the ground
 *   Custom_Chaos_ZanyLens    lens.c    the camera and the picture
 *   Custom_Chaos_ZanyMemes   memes.c   memes
 *   Custom_Chaos_ZanyGames   games.c   from other games
 *   Custom_Chaos_ZanyDares   dares.c   dares and punishments
 *   Custom_Chaos_ZanyTrials  trials.c  a wheel, a court and two buttons
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "wild_local.h"
#if defined(GAME_OOT)
# include <combo/oot/form.h>
#endif

/* Up he goes (and no fall damage) */
static inline void Zany_Launch(Player* link, f32 up)
{
    link->actor.velocity.y = up;
    ChaosBase_SafeFall();
}

/* Link carried along: put there this frame, his buttons his no more. Never into a wall */
WILD_SHARED void Zany_Carry(PlayState* play, Player* link, const Vec3f* to)
{
    if (!Pack_Blocked(play, &link->actor.world.pos, to))
        link->actor.world.pos = *to;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    Brawl_BlockInput(Wild_Input(play));
    ChaosBase_SafeFall();
    Pack_Hold();
}

/* A sound from a place: only when he is near enough to hear it */
WILD_SHARED void Zany_SoundAt(PlayState* play, const Vec3f* at, u16 sfx)
{
    if (Pack_DistXZ(at, &GET_PLAYER(play)->actor.world.pos) < 480.f)
        PlaySound(sfx);
}

/* Something is between the camera and Link, or right at the camera: drawn, it would hide him */
WILD_SHARED int Zany_InTheWay(PlayState* play, const Vec3f* at, f32 size)
{
    Vec3f to;
    Vec3f d;
    f32 k;

    to = GET_PLAYER(play)->actor.world.pos;
    to.y += 30.f;
    d.x = to.x - play->view.eye.x;
    d.y = to.y - play->view.eye.y;
    d.z = to.z - play->view.eye.z;
    k = ((at->x - play->view.eye.x) * d.x + (at->y - play->view.eye.y) * d.y + (at->z - play->view.eye.z) * d.z) / (d.x * d.x + d.y * d.y + d.z * d.z + 1.f);
    k = Wild_Clamp(k, 0.f, 0.9f);
    to.x = play->view.eye.x + d.x * k;
    to.y = play->view.eye.y + d.y * k;
    to.z = play->view.eye.z + d.z * k;
    return Pack_Dist(&to, at) < size;
}

/* A fire on the ground, 54 tall at size 1: it flickers, and leans here and there. In K3_Begin(play, 1) */
WILD_SHARED void Zany_Fire(const Vec3f* at, f32 size, u32 frames, int seed)
{
    MtxF f;
    Vec3f mid;

    mid = *at;
    mid.y += 20.f * size;
    K3_Halo(&mid, 130.f * size, 0xff802070);
    K3_Glow(1);
    K3_Frame(&f, at, (s16)(Math_SinS((s16)(frames * 0x500 + seed)) * 0x380), (s16)(seed * 7 + frames * 0x380), (s16)(Math_SinS((s16)(frames * 0x3b0 + seed * 3)) * 0x380), size);
    K3_ModelR(K3M_BIG_FIRE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + 0.06f * Math_SinS((s16)(frames * 0x1100 + seed)), 1.f + 0.14f * Math_SinS((s16)(frames * 0x1900 + seed)), 1.f, 0);
    K3_Glow(0);
}

/* A place for something there's only one of: like Pack_Spot, but past Link as the camera sees him, if there's one */
WILD_SHARED int Zany_SpotSeen(PlayState* play, f32 r0, f32 r1, Vec3f* out)
{
    const Vec3f* from;
    s16 yaw;
    f32 y;

    from = &GET_PLAYER(play)->actor.world.pos;
    yaw = Wild_Yaw(&play->view.eye, from);
    for (int i = 0; i < 12; ++i)
    {
        *out = Pack_Ahead(from, (s16)(yaw + Pack_Rand(0x3000) - 0x1800), Pack_RandF(r0, r1), 0.f);
        y = Pack_FloorAt(play, out, 60.f);
        if (y < from->y - 60.f || y > from->y + 70.f || Pack_Blocked(play, from, out))
            continue;
        out->y = y;
        return 1;
    }
    return Pack_Spot(play, from, r0, r1, out);
}

/* His sword goes through this place (of something that is no actor), or an arrow of his does */
WILD_SHARED int Zany_Struck(PlayState* play, Player* link, const Vec3f* at, f32 reach)
{
    if (link->meleeWeaponState && Pack_Dist(at, &link->bodyPartsPos[BP_L_HAND]) < reach)
        return 1;
    EACH_ACTOR(a, play, ACTORCAT_ITEMACTION)
    {
        if (a->id == ACTOR_EN_ARROW && !a->parent && !(SHOT_FLAGS(a) & SHOT_MADE) && a->speed > 1.f && Pack_Dist(at, &a->world.pos) < 34.f)
            return 1;
    }
    return 0;
}

/* On fire, or frozen in a block of ice, as from an enemy's fire or ice. A Goron
 * (Tunic) doesn't burn: 0 then */
WILD_SHARED int Zany_Burn(PlayState* play, Player* link, s16 damage)
{
#if defined(GAME_OOT)
    u8 form = OotPlayerForm();
    if (form == ITEM_OOT_FORM_GORON || (form == ITEM_NONE && link->currentTunic == 1))
        return 0;
#else
    if (Player_IsGoronOrGoronTunic(link))
        return 0;
#endif
    if (damage)
        Pack_Hurt(play, link, damage, 0);
    link->isBurning = 1;
    for (int i = 0; i < PLAYER_BODYPART_MAX; ++i)
        link->flameTimers[i] = Rand_S16Offset(0, 200);
    PlaySound(SFX_IGNITE);
    return 1;
}

WILD_SHARED void Zany_Ice(PlayState* play, Player* link, s16 damage)
{
    if (damage)
        Pack_SetHealth(gSave.info.playerData.health > damage + 4 ? gSave.info.playerData.health - damage : 4);
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, 3, 0.f, 0.f, 0, 20);
}

/* A frame inside another: moved, turned and sized there */
WILD_SHARED void Zany_Sub(MtxF* out, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 scale)
{
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    Matrix_Translate(x, y, z, MTXMODE_APPLY);
    Matrix_RotateYS(ry, MTXMODE_APPLY);
    Matrix_RotateXS(rx, MTXMODE_APPLY);
    Matrix_RotateZS(rz, MTXMODE_APPLY);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Get(out);
    Matrix_Pop();
}

/* Someone or something that walks around, no actor */
typedef struct
{
    Vec3f   pos;
    s16     yaw;
    s16     step;       /* Of its feet: a full turn is two steps */
    f32     speed;      /* As it went this frame */
}
ZanyWalker;

/* A way toward `to`, along the ground, never through a wall. How far it still is */
WILD_SHARED f32 Zany_Walk(PlayState* play, ZanyWalker* w, const Vec3f* to, f32 speed, s16 turn)
{
    Vec3f next;
    f32 d;
    f32 y;

    d = Pack_DistXZ(&w->pos, to);
    Math_ScaledStepToS(&w->yaw, Wild_Yaw(&w->pos, to), turn);
    w->speed = 0.f;
    if (d < 1.f || speed <= 0.f)
        return d;
    if (speed > d)
        speed = d;
    next = Pack_Ahead(&w->pos, w->yaw, speed, 0.f);
    y = Pack_FloorAt(play, &next, 45.f);
    if (y < w->pos.y - 90.f || y > w->pos.y + 45.f || Pack_Blocked(play, &w->pos, &next))
        return d;
    next.y = w->pos.y + Wild_Clamp(y - w->pos.y, -9.f, 9.f);
    w->pos = next;
    w->speed = speed;
    w->step += (s16)(speed * 0x480);
    return d;
}

/* Where it stands, rocking from foot to foot as it goes */
static inline void Zany_WalkerFrame(MtxF* f, const ZanyWalker* w, f32 rock, f32 scale)
{
    Vec3f pos;
    f32 s;

    s = w->speed > 0.f ? Math_SinS(w->step) : 0.f;
    pos = w->pos;
    pos.y += fabsf(s) * rock * scale;
    K3_Frame(f, &pos, 0, w->yaw, (s16)(s * 0x500), scale);
}

/* The ground at `at` (its y: about where to look), and how a flat thing lies on
 * it there. 0: none near */
WILD_SHARED int Zany_Lie(PlayState* play, Vec3f* at, s16* pitch, s16* roll)
{
    Vec3f p;
    f32 y;
    f32 a;
    f32 b;

    y = Pack_FloorAt(play, at, 70.f);
    if (y < at->y - 160.f || y > at->y + 80.f)
        return 0;
    p = *at;
    p.x += 24.f;
    a = Pack_FloorAt(play, &p, 70.f) - y;
    p.x = at->x;
    p.z += 24.f;
    b = Pack_FloorAt(play, &p, 70.f) - y;
    if (fabsf(a) > 32.f || fabsf(b) > 32.f)
        a = b = 0.f;
    *pitch = (s16)(-b * 425.f);
    *roll = (s16)(a * 425.f);
    at->y = y;
    return 1;
}

/* A frame for something flat there, turned around itself */
WILD_SHARED int Zany_FlatFrame(PlayState* play, MtxF* f, const Vec3f* at, s16 yaw, f32 up, f32 scale)
{
    Vec3f pos;
    s16 pitch;
    s16 roll;

    pos = *at;
    if (!Zany_Lie(play, &pos, &pitch, &roll))
        return 0;
    pos.y += up;
    K3_Frame(f, &pos, pitch, 0, roll, scale);
    if (yaw)
    {
        Matrix_Push();
        Matrix_Put(f);
        Matrix_RotateYS(yaw, MTXMODE_APPLY);
        Matrix_Get(f);
        Matrix_Pop();
    }
    return 1;
}

/* A soft shadow on the ground, `w` across: after K3_Begin(play, 1) */
static inline void Zany_Shadow(const Vec3f* at, f32 w, u8 alpha)
{
    K3_Shadow(at, w * 1.4f, alpha);
}

#endif
