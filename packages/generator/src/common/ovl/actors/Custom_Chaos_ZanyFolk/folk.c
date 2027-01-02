/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * people of their own. Mime Attack, Strict Grandma, Loudmouth, Special Delivery,
 * Pushy Salesman and Mistaken Identity. (Crowds and animals: crowd.c.)
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_imp.h"
#include "../Custom_Chaos_Brawl/zany_folk.h"

#define WALLS           4
#define WALL_HALF       62.f
#define WALL_LIFE       (12 * FPS)
#define WATCHED         24              /* Strict Grandma: pots she keeps an eye on */
#define SHOUT_EVERY     (4 * FPS)
#define SHOUT_FRAMES    (3 * FPS)
#define PARCELS         4
#define BEES            6
#define SALE_EVERY      (5 * FPS)
#define SALE_FRAMES     (8 * FPS)
#define SALE_PRICE      50
#define CREDITORS       3
#define DEBT            20
#define DEBT_FRAMES     (4 * FPS)

static struct
{
    u16         frames;
    /* Mime Attack */
    ZanyWalker  mime;
    struct
    {
        Vec3f   mid;
        s16     yaw;            /* It stands across this way */
        u16     life;
        u8      bump;
    }
    walls[WALLS];
    u8          mimeWait;
    u8          mimeAct;        /* Frames it presses against the air */
    /* Strict Grandma */
    ZanyWalker  gran;
    Actor*      watched[WATCHED];
    u8          watchCount;
    u8          granAct;        /* 0: strolling, 1: coming, 2+: the slipper */
    u8          granSay;
    u8          granRest;
    u8          granWord;
    /* Loudmouth */
    ZanyWalker  loud;
    ZanyImp     loudImps[3];
    u16         shout;
    u8          shouting;
    u8          loudHurt;
    /* Special Delivery */
    ZanyWalker  post;
    u8          postAct;        /* 0: away, 1: coming, 2: handing over, 3: leaving */
    u16         postTime;
    struct
    {
        Vec3f   pos;
        s16     yaw;
        u8      on;             /* 1: closed, 2: a lit bomb */
        u8      time;
        f32     up;
        f32     rise;
    }
    parcels[PARCELS];
    Vec3f       bees[BEES];
    u16         beeTime;
    u8          beeSting;
    ZanyImp     postImp;
    /* Pushy Salesman */
    Vec3f       salePos;
    s16         saleYaw;
    u16         saleWait;
    u16         saleTime;
    u8          saleOn;
    u8          saleOffer;
    u8          saleYesLeft;
    u8          salePick;       /* 0: left, 1: right */
    u8          saleSwap;       /* Frames until the answers trade places once more */
    u8          saleStick;
    u8          rock;           /* Frames of the rock on his head */
    /* Mistaken Identity */
    struct
    {
        ZanyWalker  w;
        Actor*      actor;      /* Someone of the area, or NULL */
        s16         id;
        Vec3f       home;
        u8          on;         /* 1: coming, 2: asking, 3: punching, 4: leaving */
        u16         time;
        u8          look;
    }
    owed[CREDITORS];
    u8          oweWait;
}
sFolk;

static const u32 kShirts[4] = { 0xc84838ff, 0x3878b8ff, 0x589840ff, 0xa87830ff };

static int Folk_On(int effect)
{
    return Pack_Running(effect);
}

static void Folk_Strike(PlayState* play, Player* link, s16 damage, s16 yaw, f32 speed)
{
    if (damage)
        Pack_Hurt(play, link, damage, 0);
    ChaosBase_Fling(yaw, speed, 8);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
}

/* "-12 rupees" over his head */
static void Folk_Paid(PlayState* play, int n)
{
    char buf[20];

    buf[0] = '-';
    Pack_Number(buf + 1, n);
    Brawl_Cat(buf, " rupees");
    Pack_AddRupees(-n);
    Pack_Note(play, buf, 0x60ff80ff);
    PlaySound(SFX_RUPEE_COUNT);
}

/*
 * Mime Attack
 */
static void Folk_Mime(PlayState* play, Player* link)
{
    Vec3f to;
    f32 side;
    f32 deep;
    f32 was;
    int n;

    if (gChaosState.ctrl)
    {
        /* It keeps ahead of him, and turns to look */
        if (sFolk.mimeAct)
        {
            sFolk.mimeAct--;
            sFolk.mime.speed = 0.f;
            Math_ScaledStepToS(&sFolk.mime.yaw, Wild_Yaw(&sFolk.mime.pos, &link->actor.world.pos), 0x1000);
        }
        else
        {
            to = Pack_Ahead(&link->actor.world.pos, LINK_YAW(link) + 0x1000, 95.f, 0.f);
            if (Pack_DistXZ(&sFolk.mime.pos, &to) > 24.f)
                Zany_Walk(play, &sFolk.mime, &to, Pack_DistXZ(&sFolk.mime.pos, &to) > 200.f ? 11.f : 6.2f, 0xc00);
            else
            {
                sFolk.mime.speed = 0.f;
                Math_ScaledStepToS(&sFolk.mime.yaw, Wild_Yaw(&sFolk.mime.pos, &link->actor.world.pos), 0x1000);
            }
        }
        if (Pack_DistXZ(&sFolk.mime.pos, &link->actor.world.pos) > 600.f && Pack_Spot(play, &link->actor.world.pos, 60.f, 110.f, &to))
            sFolk.mime.pos = to;
        if (sFolk.mimeWait)
            sFolk.mimeWait--;
        else if (Pack_Standing(link))
        {
            for (n = 0; n < WALLS - 1 && sFolk.walls[n].life; ++n)
                ;
            /* The first one in his way, then left, right, behind */
            sFolk.walls[n].yaw = (LINK_SPEED(link) > 1.f ? LINK_YAW(link) : link->actor.shape.rot.y) + (n == 1 ? 0x4000 : n == 2 ? -0x4000 : n == 3 ? 0x8000 : 0);
            sFolk.walls[n].mid = Pack_Ahead(&link->actor.world.pos, sFolk.walls[n].yaw, 46.f, 0.f);
            sFolk.walls[n].life = WALL_LIFE;
            sFolk.walls[n].bump = 0;
            sFolk.mimeWait = 2 * FPS + Pack_Rand(FPS);
            sFolk.mimeAct = 34;
            to = Pack_Ahead(&link->actor.world.pos, sFolk.walls[n].yaw, 64.f, 0.f);
            to.y = Pack_FloorAt(play, &to, 40.f);
            if (fabsf(to.y - link->actor.world.pos.y) < 50.f)
                sFolk.mime.pos = to;
            Pack_Burst(&to, PART_SMOKE, 6, 3.f, 0xffffffa0);
            PlaySound(SFX_BOX);
        }
    }
    /* What nobody sees, he can't pass */
    for (int i = 0; i < WALLS; ++i)
    {
        if (!sFolk.walls[i].life)
            continue;
        sFolk.walls[i].life--;
        if (sFolk.walls[i].bump)
            sFolk.walls[i].bump--;
        to.x = link->actor.world.pos.x - sFolk.walls[i].mid.x;
        to.z = link->actor.world.pos.z - sFolk.walls[i].mid.z;
        deep = to.x * Math_SinS(sFolk.walls[i].yaw) + to.z * Math_CosS(sFolk.walls[i].yaw);
        side = to.x * Math_CosS(sFolk.walls[i].yaw) - to.z * Math_SinS(sFolk.walls[i].yaw);
        was = (link->actor.prevPos.x - sFolk.walls[i].mid.x) * Math_SinS(sFolk.walls[i].yaw) + (link->actor.prevPos.z - sFolk.walls[i].mid.z) * Math_CosS(sFolk.walls[i].yaw);
        if (fabsf(side) > WALL_HALF || fabsf(link->actor.world.pos.y - sFolk.walls[i].mid.y) > 90.f || fabsf(deep) > 40.f)
            continue;
        deep = was < 0.f ? deep + 14.f : deep - 14.f;
        if (was < 0.f ? deep <= 0.f : deep >= 0.f)
            continue;
        link->actor.world.pos.x -= Math_SinS(sFolk.walls[i].yaw) * deep;
        link->actor.world.pos.z -= Math_CosS(sFolk.walls[i].yaw) * deep;
        if (LINK_SPEED(link) > 3.f && !sFolk.walls[i].bump)
        {
            sFolk.walls[i].bump = 16;
            PlaySound(SFX_THUD);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_STAR, 5, 3.f, 0xffffffff);
        }
        LINK_SPEED(link) = Wild_Clamp(LINK_SPEED(link), 0.f, 1.f);
    }
}

static const FolkLook kMime = { K3M_FOLK_MIME, 0xf8f8f8ff, 0x202028ff, 0xffffffff };

static void Folk_DrawMime(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    s16 press;

    K3_Begin(play, 0);
    if (!Pack_Outside(play, &sFolk.mime.pos, 60.f))
    {
        if (sFolk.mimeAct)
        {
            /* Both hands flat on it, one after the other */
            press = (s16)(Math_SinS((s16)(sFolk.mimeAct * 0x1400)) * 0xc00);
            K3_Frame(&f, &sFolk.mime.pos, 0x200, sFolk.mime.yaw, 0, 1.f);
            Folk_Pose(&f, &kMime, 0, -0x4c00 + press, -0x4c00 - press);
        }
        else
            Folk_Walk(&f, &sFolk.mime, &kMime, 1.f);
    }
    for (int i = 0; i < WALLS; ++i)
    {
        if (!sFolk.walls[i].life)
            continue;
        for (int s = -1; s <= 1; s += 2)
        {
            press = (s16)(sFolk.frames * 0x220 + i * 0x3000 + s * 0x2000);
            pos = sFolk.walls[i].mid;
            pos.x += Math_CosS(sFolk.walls[i].yaw) * (s * 24.f + 13.f * Math_SinS(press));
            pos.z -= Math_SinS(sFolk.walls[i].yaw) * (s * 24.f + 13.f * Math_SinS(press));
            pos.y += 34.f + 9.f * Math_SinS((s16)(press * 2)) + (sFolk.walls[i].bump ? Math_SinS((s16)(sFolk.walls[i].bump * 0x4000)) * 3.f : 0.f);
            K3_Frame(&f, &pos, 0, sFolk.walls[i].yaw + 0x8000, (s16)(Math_SinS(press) * 0x600), sFolk.walls[i].life < 10 ? sFolk.walls[i].life * 0.15f : 1.5f);
            K3_ModelR(K3M_MIME_GLOVE, &f, 0.f, 0.f, 0.f, 0, 0, 0, -s * 1.f, 1.f, 1.f, 0);
        }
    }
}

/*
 * Strict Grandma
 */
static const char* const kGranWords[] = { "NO SWORDS IN THE HOUSE!", "WHO BROKE THAT?!", "STAND UP STRAIGHT!", "WHERE ARE YOUR MANNERS?!" };

static void Folk_Watch(PlayState* play, Player* link)
{
    sFolk.watchCount = 0;
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (sFolk.watchCount < WATCHED && a->update && (a->id == ACTOR_OBJ_TSUBO || a->id == ACTOR_EN_KUSA) && Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 220.f)
            sFolk.watched[sFolk.watchCount++] = a;
    }
}

/* One of those he was near is gone */
static int Folk_Broke(PlayState* play)
{
    for (int i = 0; i < sFolk.watchCount; ++i)
        if (!Pack_ActorOk(play, sFolk.watched[i], ACTORCAT_PROP))
            return 1;
    return 0;
}

static void Folk_Gran(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    int fault;

    if (sFolk.granSay)
        sFolk.granSay--;
    if (sFolk.granRest)
        sFolk.granRest--;
    if (!gChaosState.ctrl)
        return;
    fault = 0;
    if (Folk_Broke(play) && !gPackEv.room)
        fault = 2;
    else if (gPackEv.swung)
        fault = 1;
    Folk_Watch(play, link);
    d = Pack_DistXZ(&sFolk.gran.pos, &link->actor.world.pos);
    if (d > 700.f && Pack_Spot(play, &link->actor.world.pos, 70.f, 130.f, &to))
        sFolk.gran.pos = to;
    if (fault && !sFolk.granAct && !sFolk.granRest)
    {
        sFolk.granAct = 1;
        sFolk.granWord = fault - 1;
        sFolk.granSay = 2 * FPS;
        PlaySound(SFX_TARGET);
        PlaySound(NA_SE_SY_WARNING_COUNT_E);
    }
    if (!sFolk.granAct)
    {
        /* Never far behind, shaking her head */
        Zany_Walk(play, &sFolk.gran, &link->actor.world.pos, d > 300.f ? 9.f : d > 62.f ? 4.4f : 0.f, 0x800);
        return;
    }
    if (sFolk.granAct == 1)
    {
        /* Nobody is as fast as an angry grandma */
        if (Zany_Walk(play, &sFolk.gran, &link->actor.world.pos, d > 26.f ? 15.f : 0.f, 0x2000) < 30.f || ++sFolk.granRest > 70)
        {
            sFolk.granAct = 2;
            sFolk.granRest = 0;
            PlaySound(SFX_SWING);
        }
        return;
    }
    sFolk.gran.speed = 0.f;
    if (++sFolk.granAct == 6 && d < 60.f)
    {
        Folk_Strike(play, link, HALF_HEART, sFolk.gran.yaw, 7.f);
        PlaySound(NA_SE_IT_SHIELD_BOUND);
        Pack_Voice(link, VOICE_DAMAGE);
        Pack_FloatText(&link->bodyPartsPos[BP_HEAD], "SMACK!", 0xffb0c0ff, 1);
    }
    if (sFolk.granAct < 20)
        return;
    sFolk.granAct = 0;
    sFolk.granRest = FPS;
}

static const FolkLook kGran = { K3M_FOLK_GRAN, 0x9870b0ff, 0, FOLK_SKIN };

static void Folk_DrawGran(PlayState* play)
{
    MtxF f;
    MtxF g;
    s16 arm;

    if (Pack_Outside(play, &sFolk.gran.pos, 50.f))
        return;
    K3_Begin(play, 0);
    Zany_WalkerFrame(&f, &sFolk.gran, 5.f, 0.66f);
    arm = sFolk.granAct >= 6 ? -0x2c00 : sFolk.granAct ? -0x9800 : (s16)(-0x3000 + Math_SinS((s16)(sFolk.frames * 0x600)) * 0x500);
    Folk_Pose(&f, &kGran, 0, sFolk.granAct ? -0x5000 : -0x1000, arm);
    /* Her slipper, in that hand */
    Zany_Sub(&g, &f, -7.6f, 30.f, 0.f, arm, 0, -0x600, 1.f);
    K3_ModelR(K3M_SLIPPER, &g, 0.f, -13.f, 1.f, 0, 0, 0, 1.5f, 1.5f, 1.5f, 0);
}

/*
 * Loudmouth
 */
static void Folk_Loud(PlayState* play, Player* link)
{
    Vec3f mid;
    Vec3f to;
    f32 d;

    for (int i = 0; i < 3; ++i)
        Imp_Update(play, link, &sFolk.loudImps[i], sFolk.shouting ? 6.f : 4.f);
    if (sFolk.shouting)
    {
        sFolk.shouting--;
        /* And they come */
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (!Pack_LiveEnemy(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 70.f)
                continue;
            Pack_StepToward(play, a, &link->actor.world.pos, 6.5f);
            a->shape.rot.y = Wild_Yaw(&a->world.pos, &link->actor.world.pos);
        }
        if (sFolk.shouting > SHOUT_FRAMES - FPS)
            Pack_SignAt(&sFolk.loud.pos, SIGN_WAVE, 130.f, (s16)(sFolk.frames * 0x1800), 0x80200060, 0xffd040d0);
    }
    if (!gChaosState.ctrl)
        return;
    mid = sFolk.loud.pos;
    mid.y += 24.f;
    d = Pack_DistXZ(&sFolk.loud.pos, &link->actor.world.pos);
    if (d > 700.f && Pack_Spot(play, &link->actor.world.pos, 70.f, 130.f, &to))
        sFolk.loud.pos = to;
    if (sFolk.loudHurt)
    {
        /* Sees stars, keeps quiet for a while */
        sFolk.loudHurt--;
        sFolk.loud.speed = 0.f;
        if (sFolk.loudHurt % 6 == 0)
        {
            mid.y += 26.f;
            Pack_Burst(&mid, PART_STAR, 1, 2.f, 0xffe060ff);
        }
        return;
    }
    if (Zany_Struck(play, link, &mid, 52.f))
    {
        sFolk.loudHurt = 5 * FPS;
        sFolk.shout = SHOUT_EVERY;
        PlaySound(SFX_STRIKE);
        PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        Pack_FloatText(&mid, "Ow! Okay, okay!", 0xffffffff, 1);
        return;
    }
    Zany_Walk(play, &sFolk.loud, &link->actor.world.pos, sFolk.shouting > SHOUT_FRAMES - FPS || d < 74.f ? 0.f : d > 260.f ? 10.f : 5.4f, 0x900);
    if (sFolk.shout)
    {
        sFolk.shout--;
        return;
    }
    sFolk.shout = SHOUT_EVERY;
    sFolk.shouting = SHOUT_FRAMES;
    PlaySound(NA_SE_SY_WARNING_COUNT_E);
    PlaySound(SFX_FOUND);
    Pack_Quake(play, 2, 8);
    if (Pack_EnemyCount(play) >= 3)
        return;
    /* Nobody around to hear it? Someone always does */
    for (int i = 0; i < 3; ++i)
    {
        if (sFolk.loudImps[i].on || !Pack_Spot(play, &link->actor.world.pos, 200.f, 330.f, &to))
            continue;
        Imp_Set(&sFolk.loudImps[i], &to, Wild_Yaw(&to, &link->actor.world.pos), 1.15f, 2);
        Pack_Burst(&to, PART_SMOKE, 8, 3.f, 0xf0f0f0c0);
        break;
    }
}

static const FolkLook kLoud = { K3M_FOLK_KID, 0xf0a030ff, 0x3860a0ff, FOLK_SKIN };

static void Folk_DrawLoud(PlayState* play)
{
    MtxF f;
    MtxF g;
    s16 s;
    int yell;

    K3_Begin(play, 0);
    for (int i = 0; i < 3; ++i)
        Imp_Draw(play, &sFolk.loudImps[i]);
    if (Pack_Outside(play, &sFolk.loud.pos, 60.f))
        return;
    yell = sFolk.shouting > SHOUT_FRAMES - FPS;
    s = sFolk.loud.speed > 0.f ? (s16)(Math_SinS(sFolk.loud.step) * 0x2000) : 0;
    Zany_WalkerFrame(&f, &sFolk.loud, 3.f, 0.85f);
    Folk_Pose(&f, &kLoud, s, sFolk.loudHurt ? -0x7000 : yell ? -0x2000 : -s, sFolk.loudHurt ? -0x7000 : yell ? -0x6400 : -0x3000);
    if (yell)
    {
        /* The megaphone at its mouth */
        K3_ModelR(K3M_MEGAPHONE, &f, 0.f, 39.f, 9.f, -0x400, 0, 0, 1.f + 0.08f * (sFolk.frames & 1), 1.f, 1.f, 0);
        return;
    }
    Zany_Sub(&g, &f, -7.6f, 30.f, 0.f, sFolk.loudHurt ? -0x7000 : -0x3000, 0, -0x600, 1.f);
    K3_ModelR(K3M_MEGAPHONE, &g, 0.f, -14.f, 0.f, 0x2000, 0, 0, 0.8f, 0.8f, 0.8f, 0);
}

/*
 * Special Delivery
 */
static void Folk_Unpack(PlayState* play, Player* link, int i)
{
    Vec3f at;

    at = sFolk.parcels[i].pos;
    at.y += 12.f;
    sFolk.parcels[i].on = 0;
    Pack_Burst(&at, PART_SMOKE, 6, 3.f, 0xd8c098c0);
    PlaySound(NA_SE_EV_WOODBOX_BREAK);
    switch (Pack_Rand(4))
    {
    case 0:
        Pack_AddRupees(20 + Pack_Rand(4) * 10);
        Pack_Burst(&at, PART_RUPEE, 14, 7.f, 0x60ff80ff);
        Pack_FloatText(&at, "RUPEES!", 0x60ff80ff, 1);
        PlaySound(SFX_FIVE);
        break;
    case 1:
        sFolk.parcels[i].on = 2;
        sFolk.parcels[i].time = FPS + FPS / 2;
        Pack_FloatText(&at, "uh oh", 0xff6040ff, 1);
        PlaySound(SFX_LAUGH);
        break;
    case 2:
        for (int k = 0; k < BEES; ++k)
        {
            sFolk.bees[k] = at;
            sFolk.bees[k].x += (k - 2) * 5.f;
        }
        sFolk.beeTime = 7 * FPS;
        sFolk.beeSting = FPS;
        Pack_FloatText(&at, "BEES!", 0xffd040ff, 1);
        PlaySound(SFX_FOUND);
        break;
    default:
        at.y -= 12.f;
        Imp_Set(&sFolk.postImp, &at, Wild_Yaw(&at, &link->actor.world.pos), 1.15f, 2);
        sFolk.postImp.up = 8.f;
        sFolk.postImp.rise = 10.f;
        PlaySound(SFX_LAUGH);
        break;
    }
}

static void Folk_Post(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    int k;

    Imp_Update(play, link, &sFolk.postImp, 4.8f);
    if (sFolk.postTime)
        sFolk.postTime--;
    switch (sFolk.postAct)
    {
    case 0:
        if (sFolk.postTime || !gChaosState.ctrl || !Pack_Standing(link))
            break;
        if (!Zany_SpotSeen(play, 210.f, 320.f, &sFolk.post.pos))
        {
            sFolk.postTime = FPS / 2;
            break;
        }
        sFolk.post.yaw = Wild_Yaw(&sFolk.post.pos, &link->actor.world.pos);
        sFolk.postAct = 1;
        sFolk.postTime = 8 * FPS;
        PlaySound(SFX_BELL);
        break;
    case 1:
        d = Zany_Walk(play, &sFolk.post, &link->actor.world.pos, 9.5f, 0x1000);
        if (sFolk.frames % 8 == 0)
            PlaySound(NA_SE_PL_WALK_CONCRETE);
        if (d > 44.f)
        {
            if (!sFolk.postTime)
                sFolk.postAct = 3;
            break;
        }
        sFolk.postAct = 2;
        sFolk.postTime = 22;
        for (k = 0; k < PARCELS - 1 && sFolk.parcels[k].on; ++k)
            ;
        to = Pack_Ahead(&sFolk.post.pos, sFolk.post.yaw, 20.f, 0.f);
        to.y = Pack_FloorAt(play, &to, 40.f);
        sFolk.parcels[k].pos = to;
        sFolk.parcels[k].yaw = sFolk.post.yaw;
        sFolk.parcels[k].on = 1;
        sFolk.parcels[k].time = 0;
        sFolk.parcels[k].up = 22.f;
        sFolk.parcels[k].rise = 3.f;
        to.y += 60.f;
        Pack_FloatText(&to, "Special delivery!", 0xa0d0ffff, 1);
        PlaySound(SFX_ITEM);
        break;
    case 2:
        sFolk.post.speed = 0.f;
        if (!sFolk.postTime)
        {
            sFolk.postAct = 3;
            sFolk.postTime = 2 * FPS;
        }
        break;
    case 3:
        to = Pack_Ahead(&sFolk.post.pos, Wild_Yaw(&link->actor.world.pos, &sFolk.post.pos), 200.f, 0.f);
        Zany_Walk(play, &sFolk.post, &to, 11.f, 0x1400);
        if (sFolk.postTime)
            break;
        Pack_Burst(&sFolk.post.pos, PART_SMOKE, 8, 3.f, 0xf0f0f0c0);
        sFolk.postAct = 0;
        sFolk.postTime = 2 * FPS;
        break;
    }
    for (int i = 0; i < PARCELS; ++i)
    {
        if (!sFolk.parcels[i].on)
            continue;
        to = sFolk.parcels[i].pos;
        if (sFolk.parcels[i].on == 2)
        {
            if (sFolk.parcels[i].time % 3 == 0)
                PlaySound(SFX_FUSE);
            if (--sFolk.parcels[i].time)
                continue;
            sFolk.parcels[i].on = 0;
            to.y += 10.f;
            Pack_Explode(play, &to);
            continue;
        }
        if (sFolk.parcels[i].up > 0.f || sFolk.parcels[i].rise > 0.f)
        {
            sFolk.parcels[i].rise -= 1.2f;
            sFolk.parcels[i].up += sFolk.parcels[i].rise;
            if (sFolk.parcels[i].up <= 0.f)
            {
                sFolk.parcels[i].up = 0.f;
                sFolk.parcels[i].rise = sFolk.parcels[i].rise < -4.f ? sFolk.parcels[i].rise * -0.4f : 0.f;
                PlaySound(NA_SE_EV_WOODPLATE_BOUND);
            }
        }
        if (sFolk.parcels[i].time < 250)
            sFolk.parcels[i].time++;
        to.y += 10.f;
        /* Stepped on, hit, or too long in coming */
        if (gChaosState.ctrl && sFolk.parcels[i].time > 14 && (Pack_Dist(&link->actor.world.pos, &sFolk.parcels[i].pos) < 26.f || Zany_Struck(play, link, &to, 44.f) || sFolk.parcels[i].time >= 9 * FPS))
            Folk_Unpack(play, link, i);
    }
    if (!sFolk.beeTime)
        return;
    sFolk.beeTime--;
    if (sFolk.beeSting)
        sFolk.beeSting--;
    if (sFolk.frames % 4 == 0)
        PlaySound(NA_SE_EN_PIHAT_FLY);
    for (int k = 0; k < BEES; ++k)
    {
        to = link->bodyPartsPos[BP_HEAD];
        to.x += 16.f * Math_SinS((s16)(sFolk.frames * 0x900 + k * 0x2aaa));
        to.y += 8.f * Math_SinS((s16)(sFolk.frames * 0xd00 + k * 0x1700));
        to.z += 16.f * Math_CosS((s16)(sFolk.frames * 0x900 + k * 0x2aaa));
        d = Pack_Dist(&sFolk.bees[k], &to);
        if (d > 1.f)
        {
            d = Wild_Clamp(5.2f / d, 0.f, 0.5f);
            sFolk.bees[k].x += (to.x - sFolk.bees[k].x) * d;
            sFolk.bees[k].y += (to.y - sFolk.bees[k].y) * d;
            sFolk.bees[k].z += (to.z - sFolk.bees[k].z) * d;
        }
        if (gChaosState.ctrl && !sFolk.beeSting && Pack_Dist(&sFolk.bees[k], &link->bodyPartsPos[BP_HEAD]) < 22.f)
        {
            sFolk.beeSting = FPS;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
        }
    }
}

static const FolkLook kPost = { K3M_FOLK_POST, 0x3058b0ff, 0x203878ff, FOLK_SKIN };

static void Folk_DrawPost(PlayState* play)
{
    MtxF f;
    MtxF g;
    s16 s;

    K3_Begin(play, 0);
    Imp_Draw(play, &sFolk.postImp);
    if (sFolk.postAct && !Pack_Outside(play, &sFolk.post.pos, 60.f))
    {
        s = sFolk.post.speed > 0.f ? (s16)(Math_SinS(sFolk.post.step) * 0x2c00) : 0;
        Zany_WalkerFrame(&f, &sFolk.post, 4.f, 1.f);
        if (sFolk.postAct == 1)
        {
            Folk_Pose(&f, &kPost, s, -0x3c00, -0x3c00);
            Zany_Sub(&g, &f, 0.f, 22.f, 15.f, 0, 0, 0, 1.f);
            K3_Model(K3M_PARCEL, &g, 0);
        }
        else
            Folk_Pose(&f, &kPost, s, -s, sFolk.postAct == 2 ? (s16)(-0x7400 + Math_SinS((s16)(sFolk.frames * 0x1800)) * 0x800) : s);
    }
    for (int i = 0; i < PARCELS; ++i)
    {
        if (!sFolk.parcels[i].on || Pack_Outside(play, &sFolk.parcels[i].pos, 40.f))
            continue;
        K3_Frame(&f, &sFolk.parcels[i].pos, 0, sFolk.parcels[i].yaw, 0, 1.f);
        if (sFolk.parcels[i].on == 2)
        {
            f.yw += 10.f;
            K3_Bomb(&f, sFolk.parcels[i].time & 4);
            continue;
        }
        f.yw += sFolk.parcels[i].up;
        K3_Model(K3M_PARCEL, &f, 0);
    }
    if (!sFolk.beeTime)
        return;
    for (int k = 0; k < BEES; ++k)
    {
        s = (s16)(sFolk.frames * 0x900 + k * 0x2aaa);
        K3_Frame(&f, &sFolk.bees[k], 0, (s16)(s + 0x4000), 0, 0.5f);
        K3_Model(K3M_BEE, &f, 0);
        for (int w = -1; w <= 1; w += 2)
            K3_ModelR(K3M_BEE_WING, &f, w * 3.f, 6.f, 0.f, 0, 0, (s16)(w * (sFolk.frames & 1 ? 0x1000 : -0x600)), w * 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Pushy Salesman
 */
static const char* const kOffers[] = {
    "A rock! Only 50 Rupees!", "A smaller rock! 50 Rupees!", "Half a rock! 50 Rupees!",
    "A used rock! 50 Rupees!", "A picture of a rock! 50 Rupees!", "The smell of a rock! 50!",
};

static void Folk_Sold(PlayState* play, Player* link, int yes)
{
    int n;

    if (!yes)
    {
        PlaySound(SFX_CANCEL);
        if (sFolk.saleOffer < ARRAY_COUNT(kOffers) - 1)
            sFolk.saleOffer++;
    }
    else
    {
        n = gSave.info.playerData.rupees < SALE_PRICE ? gSave.info.playerData.rupees : SALE_PRICE;
        if (n < SALE_PRICE)
            Pack_Hurt(play, link, ONE_HEART, 0);        /* The rest he takes in kind */
        Folk_Paid(play, n);
        sFolk.rock = 3 * FPS;
        PlaySound(SFX_LAUGH);
    }
    Pack_FloatText(&sFolk.salePos, yes ? "Pleasure!" : "I'll be back!", 0xffe080ff, 1);
    Pack_Burst(&sFolk.salePos, PART_SMOKE, 12, 4.f, 0xf0f0f0d0);
    sFolk.saleOn = 0;
    sFolk.saleWait = SALE_EVERY;
}

static void Folk_Sale(PlayState* play, Player* link)
{
    Input* input;
    int stick;

    if (sFolk.rock)
        sFolk.rock--;
    if (!gChaosState.ctrl)
        return;
    if (!sFolk.saleOn)
    {
        if (sFolk.saleWait)
        {
            sFolk.saleWait--;
            return;
        }
        if (!Pack_Standing(link) || !Pack_Free(link))
            return;
        /* Out of thin air, right in his way */
        sFolk.salePos = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 48.f, 0.f);
        sFolk.salePos.y = Pack_FloorAt(play, &sFolk.salePos, 40.f);
        if (fabsf(sFolk.salePos.y - link->actor.world.pos.y) > 40.f || Pack_Blocked(play, &link->actor.world.pos, &sFolk.salePos))
        {
            sFolk.salePos = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -40.f, 0.f);
            sFolk.salePos.y = link->actor.world.pos.y;
        }
        sFolk.saleYaw = Wild_Yaw(&sFolk.salePos, &link->actor.world.pos);
        sFolk.saleOn = 1;
        sFolk.saleTime = SALE_FRAMES;
        sFolk.saleYesLeft = Pack_Rand(2);
        sFolk.salePick = Pack_Rand(2);
        sFolk.saleSwap = Pack_Rand(3) ? 0 : 14 + Pack_Rand(30);
        sFolk.saleStick = 1;
        Pack_Burst(&sFolk.salePos, PART_SMOKE, 14, 5.f, 0xf0f0f0e0);
        PlaySound(SFX_BOX);
        PlaySound(SFX_BELL);
        return;
    }
    input = Wild_Input(play);
    stick = input->cur.stick_x < -35 ? 1 : input->cur.stick_x > 35 ? 2 : 0;
    if (stick && !sFolk.saleStick && sFolk.salePick != stick - 1)
    {
        sFolk.salePick = stick - 1;
        PlaySound(SFX_CURSOR);
    }
    sFolk.saleStick = stick != 0;
    if (sFolk.saleSwap && !--sFolk.saleSwap)
    {
        sFolk.saleYesLeft ^= 1;
        PlaySound(SFX_SKIP);
    }
    sFolk.saleTime--;
    if ((input->press.button & A_BUTTON) && sFolk.saleTime < SALE_FRAMES - 10)
        Folk_Sold(play, link, sFolk.salePick == (sFolk.saleYesLeft ? 0 : 1));
    else if (!sFolk.saleTime)
    {
        /* Saying nothing is saying yes */
        Pack_Note(play, "I'll take that as a yes!", 0xffe080ff);
        Folk_Sold(play, link, 1);
    }
    /* Nobody else gets a word in */
    Wild_Safe(link);
    Brawl_BlockInput(input);
    Pack_Hold();
    LINK_SPEED(link) = 0.f;
}

static const FolkLook kSale = { K3M_FOLK_SALE, 0xc89038ff, 0x704820ff, FOLK_SKIN };

static void Folk_DrawSale(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    s16 wave;

    K3_Begin(play, 0);
    if (sFolk.saleOn && !Pack_Outside(play, &sFolk.salePos, 60.f))
    {
        pos = sFolk.salePos;
        pos.y += fabsf(Math_SinS((s16)(sFolk.frames * 0xa00))) * 2.5f;
        wave = (s16)(Math_SinS((s16)(sFolk.frames * 0x900)) * 0x900);
        K3_Frame(&f, &pos, 0, sFolk.saleYaw, wave / 6, 1.05f);
        Folk_Pose(&f, &kSale, 0, -0x4400, -0x6000 + wave);
        /* The rock, held out */
        K3_ModelR(K3M_BOULDER, &f, 7.6f, 33.f, 17.f, 0, (s16)(sFolk.frames * 0x200), 0, 0.42f - sFolk.saleOffer * 0.045f, 0.42f - sFolk.saleOffer * 0.045f, 0.42f - sFolk.saleOffer * 0.045f, 0);
    }
    if (sFolk.rock)
    {
        /* His new rock: it lands on his head and stays there a while */
        pos = link->bodyPartsPos[BP_HEAD];
        pos.y += 12.f + (sFolk.rock > 3 * FPS - 10 ? (sFolk.rock - 3 * FPS + 10) * 7.f : 0.f);
        K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, 0, sFolk.rock < 8 ? sFolk.rock * 0.06f : 0.5f);
        K3_Model(K3M_BOULDER, &f, 0);
    }
}

static void Folk_HudSale(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;

    if (!sFolk.saleOn)
        return;
    pos = sFolk.salePos;
    pos.y += 60.f;
    Folk_Say(play, dl, &pos, kOffers[sFolk.saleOffer], 0xfff8e0f4, 0x603810ff);
    y = LOW(178.f);
    Art_Board(dl, ART_WOOD, 74.f, y, 246.f, y + 40.f, 0x8c5c28f0, 0x402408f0, 0xffd878ff);
    for (int i = 0; i < 2; ++i)
    {
        x = i ? 164.f : 84.f;
        Art_Panel(dl, x, y + 7.f, x + 72.f, y + 27.f, i == sFolk.salePick ? 0xf0b030ff : 0x705030c0, i == sFolk.salePick ? 0xb07010ff : 0x503820c0, i == sFolk.salePick ? 0xffffffff : 0x907050c0);
        Art_Text(dl, x + 36.f - Art_TextWidth((i == 0) == sFolk.saleYesLeft ? "YES" : "NO", 14.f) * 0.5f, y + 10.f, (i == 0) == sFolk.saleYesLeft ? "YES" : "NO", 0xffffffff, 14.f, ART_SHADOW);
    }
    Art_Bar(dl, 84.f, y + 30.5f, 236.f, y + 36.f, (f32)sFolk.saleTime / SALE_FRAMES, 0xffd060ff);
}

/*
 * Mistaken Identity
 */
static void Folk_Creditors(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    f32 d;
    int n;
    int asked;

    if (sFolk.oweWait)
        sFolk.oweWait--;
    asked = 0;
    for (n = 0; n < CREDITORS; ++n)
        asked |= sFolk.owed[n].on == 2 || sFolk.owed[n].on == 3;
    for (n = 0; n < CREDITORS; ++n)
    {
        if (!sFolk.owed[n].on)
        {
            if (sFolk.oweWait || !gChaosState.ctrl)
                continue;
            sFolk.oweWait = 3 * FPS;
            sFolk.owed[n].actor = NULL;
            /* Someone who lives here, or someone who followed him */
            EACH_ACTOR(a, play, ACTORCAT_NPC)
            {
                int known = 0;

                for (int k = 0; k < CREDITORS; ++k)
                    known |= sFolk.owed[k].on && sFolk.owed[k].actor == a;
                if (known || !Pack_Person(a) || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 380.f || Pack_Rand(3) == 0)
                    continue;
                sFolk.owed[n].actor = a;
                sFolk.owed[n].id = a->id;
                sFolk.owed[n].home = a->world.pos;
                sFolk.owed[n].w.pos = a->world.pos;
                break;
            }
            if (!sFolk.owed[n].actor)
            {
                if (!Pack_Spot(play, &link->actor.world.pos, 170.f, 270.f, &sFolk.owed[n].w.pos))
                    continue;
                Pack_Burst(&sFolk.owed[n].w.pos, PART_SMOKE, 8, 3.f, 0xf0f0f0c0);
            }
            sFolk.owed[n].w.yaw = Wild_Yaw(&sFolk.owed[n].w.pos, &link->actor.world.pos);
            sFolk.owed[n].on = 1;
            sFolk.owed[n].time = 0;
            sFolk.owed[n].look = Pack_Rand(4);
            continue;
        }
        if (sFolk.owed[n].actor && (!Pack_ActorOk(play, sFolk.owed[n].actor, ACTORCAT_NPC) || sFolk.owed[n].actor->id != sFolk.owed[n].id))
        {
            sFolk.owed[n].on = 0;
            continue;
        }
        sFolk.owed[n].time++;
        d = Pack_DistXZ(&sFolk.owed[n].w.pos, &link->actor.world.pos);
        switch (sFolk.owed[n].on)
        {
        case 1:
            if (!gChaosState.ctrl)
                break;
            /* One at a time, the others wait their turn */
            Zany_Walk(play, &sFolk.owed[n].w, &link->actor.world.pos, d > (asked ? 110.f : 46.f) ? d > 260.f ? 9.f : 5.8f : 0.f, 0xa00);
            if (asked || d > 50.f)
                break;
            asked = 1;
            sFolk.owed[n].on = 2;
            sFolk.owed[n].time = 0;
            PlaySound(SFX_TARGET);
            break;
        case 2:
            if (!gChaosState.ctrl)
                break;
            Zany_Walk(play, &sFolk.owed[n].w, &link->actor.world.pos, d > 44.f ? 6.4f : 0.f, 0x1000);
            input = Wild_Input(play);
            if (d < 120.f && (input->press.button & A_BUTTON) && gSave.info.playerData.rupees >= DEBT)
            {
                input->press.button &= ~A_BUTTON;
                Folk_Paid(play, DEBT);
                sFolk.owed[n].on = 4;
                sFolk.owed[n].time = 0;
                to = sFolk.owed[n].w.pos;
                to.y += 60.f;
                Pack_FloatText(&to, "Finally!", 0xa0ffa0ff, 1);
                break;
            }
            if (sFolk.owed[n].time < DEBT_FRAMES)
                break;
            sFolk.owed[n].on = 3;
            sFolk.owed[n].time = 0;
            break;
        case 3:
            if (sFolk.owed[n].time < 8 && d > 34.f)
                Zany_Walk(play, &sFolk.owed[n].w, &link->actor.world.pos, 14.f, 0x2000);
            if (sFolk.owed[n].time == 8)
                PlaySound(SFX_SWING);
            if (sFolk.owed[n].time == 10 && d < 64.f)
            {
                Folk_Strike(play, link, HALF_HEART, sFolk.owed[n].w.yaw, 11.f);
                PlaySound(SFX_HAMMER);
                Pack_Voice(link, VOICE_DAMAGE);
                Pack_FloatText(&link->bodyPartsPos[BP_HEAD], "POW!", 0xff6040ff, 1);
            }
            if (sFolk.owed[n].time < 24)
                break;
            sFolk.owed[n].on = 4;
            sFolk.owed[n].time = 0;
            break;
        case 4:
            to = sFolk.owed[n].actor ? sFolk.owed[n].home : Pack_Ahead(&sFolk.owed[n].w.pos, Wild_Yaw(&link->actor.world.pos, &sFolk.owed[n].w.pos), 200.f, 0.f);
            d = Zany_Walk(play, &sFolk.owed[n].w, &to, 6.f, 0xc00);
            if (sFolk.owed[n].time < 3 * FPS && d > 8.f)
                break;
            if (!sFolk.owed[n].actor)
                Pack_Burst(&sFolk.owed[n].w.pos, PART_SMOKE, 8, 3.f, 0xf0f0f0c0);
            sFolk.owed[n].on = 0;
            sFolk.oweWait = 2 * FPS;
            break;
        }
        if (!sFolk.owed[n].actor)
            continue;
        sFolk.owed[n].actor->world.pos = sFolk.owed[n].on ? sFolk.owed[n].w.pos : sFolk.owed[n].home;
        sFolk.owed[n].actor->shape.rot.y = sFolk.owed[n].w.yaw;
    }
}

static void Folk_DrawCreditors(PlayState* play)
{
    FolkLook look;
    MtxF f;
    s16 s;
    int punch;

    K3_Begin(play, 0);
    for (int n = 0; n < CREDITORS; ++n)
    {
        if (!sFolk.owed[n].on || Pack_Outside(play, &sFolk.owed[n].w.pos, 60.f))
            continue;
        punch = sFolk.owed[n].on == 3 && sFolk.owed[n].time >= 8;
        if (sFolk.owed[n].actor)
        {
            /* Those who live here keep their looks: only the fist is new */
            if (!punch)
                continue;
            K3_Frame(&f, &sFolk.owed[n].w.pos, 0, sFolk.owed[n].w.yaw, 0, 1.f);
            K3_ModelR(K3M_FOLK_ARM, &f, -7.f, 28.f, 0.f, -0x4000, 0, 0, 1.2f, 1.6f, 1.2f, kShirts[sFolk.owed[n].look] | 0xff);
            K3_ModelR(K3M_FOLK_HAND, &f, -7.f, 28.f, 21.f, -0x4000, 0, 0, 1.6f, 1.6f, 1.6f, FOLK_SKIN);
            continue;
        }
        look.body = K3M_FOLK_MAN;
        look.shirt = kShirts[sFolk.owed[n].look] | 0xff;
        look.trousers = 0x504038ff;
        look.hands = FOLK_SKIN;
        s = sFolk.owed[n].w.speed > 0.f ? (s16)(Math_SinS(sFolk.owed[n].w.step) * 0x2000) : 0;
        Zany_WalkerFrame(&f, &sFolk.owed[n].w, 3.f, 1.05f);
        if (sFolk.owed[n].on == 2)
            /* A hand held out, the other a fist */
            Folk_Pose(&f, &look, s, -0x3c00, (s16)(-0x6800 + Math_SinS((s16)(sFolk.frames * 0x1000)) * 0x600));
        else if (sFolk.owed[n].on == 3)
            Folk_Pose(&f, &look, s, -0x1000, punch ? -0x4000 : 0x2000);
        else
            Folk_Pose(&f, &look, s, -s, s);
    }
}

static void Folk_HudCreditors(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    int broke;

    for (int n = 0; n < CREDITORS; ++n)
    {
        if (sFolk.owed[n].on != 2)
            continue;
        pos = sFolk.owed[n].w.pos;
        pos.y += 62.f;
        broke = gSave.info.playerData.rupees < DEBT;
        Folk_Say(play, dl, &pos, broke ? "Broke?! Put 'em up!" : "Where are my 20 Rupees?!", 0xfff0e8f4, 0x801810ff);
        if (broke)
            continue;
        Art_Board(dl, ART_WEAVE, 106.f, LOW(195.f), 214.f, LOW(219.f), 0x702828f0, 0x280c0cf0, 0xffc090ff);
        Art_Text(dl, 113.f, LOW(200.f), ART_A " Pay 20", 0xffffffff, 14.f, ART_SHADOW);
        Art_Badge(dl, ART_RUPEE, 203.f, LOW(207.f), 8.f, 0x40e060ff);
    }
}

/*
 * The hooks
 */
/* Someone who follows him begins a little way off */
static void Folk_Enter(PlayState* play, Player* link, ZanyWalker* w)
{
    memset(w, 0, sizeof(*w));
    if (!Pack_Spot(play, &link->actor.world.pos, 80.f, 150.f, &w->pos))
        w->pos = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -50.f, 0.f);
    w->yaw = Wild_Yaw(&w->pos, &link->actor.world.pos);
    Pack_Burst(&w->pos, PART_SMOKE, 10, 4.f, 0xf0f0f0d0);
}

static void Folk_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_MIME_ATTACK:
        Folk_Enter(play, link, &sFolk.mime);
        memset(sFolk.walls, 0, sizeof(sFolk.walls));
        sFolk.mimeWait = 2 * FPS;
        sFolk.mimeAct = 0;
        break;
    case CHAOS_STRICT_GRANDMA:
        Folk_Enter(play, link, &sFolk.gran);
        sFolk.granAct = sFolk.granRest = sFolk.watchCount = 0;
        sFolk.granWord = 2 + Pack_Rand(2);
        sFolk.granSay = 2 * FPS;
        break;
    case CHAOS_LOUDMOUTH:
        Folk_Enter(play, link, &sFolk.loud);
        memset(sFolk.loudImps, 0, sizeof(sFolk.loudImps));
        sFolk.shouting = sFolk.loudHurt = 0;
        sFolk.shout = 2 * FPS;
        break;
    case CHAOS_SPECIAL_DELIVERY:
        memset(sFolk.parcels, 0, sizeof(sFolk.parcels));
        sFolk.postImp.on = 0;
        sFolk.postAct = 0;
        sFolk.postTime = sFolk.beeTime = 0;
        break;
    case CHAOS_PUSHY_SALESMAN:
        sFolk.saleOn = sFolk.saleOffer = sFolk.rock = 0;
        sFolk.saleWait = FPS;
        break;
    case CHAOS_MISTAKEN_IDENTITY:
        memset(sFolk.owed, 0, sizeof(sFolk.owed));
        sFolk.oweWait = 0;
        break;
    }
}

static void Folk_End(PlayState* play, int effect)
{
    if (effect == CHAOS_MISTAKEN_IDENTITY)
    {
        for (int n = 0; n < CREDITORS; ++n)
            if (sFolk.owed[n].on && sFolk.owed[n].actor && Pack_ActorOk(play, sFolk.owed[n].actor, ACTORCAT_NPC))
                sFolk.owed[n].actor->world.pos = sFolk.owed[n].home;
    }
}

static void Folk_NewScene(void)
{
    Player* link;

    /* Whoever lives there stays there; whoever follows him comes along */
    sFolk.watchCount = 0;
    memset(sFolk.walls, 0, sizeof(sFolk.walls));
    memset(sFolk.loudImps, 0, sizeof(sFolk.loudImps));
    memset(sFolk.parcels, 0, sizeof(sFolk.parcels));
    memset(sFolk.owed, 0, sizeof(sFolk.owed));
    sFolk.postImp.on = sFolk.postAct = sFolk.saleOn = 0;
    sFolk.postTime = FPS;
    sFolk.beeTime = 0;
    sFolk.saleWait = 2 * FPS;
    link = GET_PLAYER(gPlay);
    if (!link)
        return;
    sFolk.mime.pos = sFolk.gran.pos = sFolk.loud.pos = link->actor.world.pos;
}

static void Folk_Update(PlayState* play, Player* link)
{
    sFolk.frames++;
    if (Folk_On(CHAOS_MIME_ATTACK))
        Folk_Mime(play, link);
    if (Folk_On(CHAOS_STRICT_GRANDMA))
        Folk_Gran(play, link);
    if (Folk_On(CHAOS_LOUDMOUTH))
        Folk_Loud(play, link);
    if (Folk_On(CHAOS_SPECIAL_DELIVERY))
        Folk_Post(play, link);
    if (Folk_On(CHAOS_PUSHY_SALESMAN))
        Folk_Sale(play, link);
    if (Folk_On(CHAOS_MISTAKEN_IDENTITY))
        Folk_Creditors(play, link);
}

static void Folk_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Folk_On(CHAOS_MIME_ATTACK))
        Folk_DrawMime(play);
    if (Folk_On(CHAOS_STRICT_GRANDMA))
        Folk_DrawGran(play);
    if (Folk_On(CHAOS_LOUDMOUTH))
        Folk_DrawLoud(play);
    if (Folk_On(CHAOS_SPECIAL_DELIVERY))
        Folk_DrawPost(play);
    if (Folk_On(CHAOS_PUSHY_SALESMAN))
        Folk_DrawSale(play, link);
    if (Folk_On(CHAOS_MISTAKEN_IDENTITY))
        Folk_DrawCreditors(play);
}

static void Folk_DrawHud(PlayState* play, Gfx** dl)
{
    Vec3f pos;

    if (!gChaosState.ctrl)
        return;
    if (Folk_On(CHAOS_STRICT_GRANDMA) && sFolk.granSay)
    {
        pos = sFolk.gran.pos;
        pos.y += 42.f;
        Folk_Say(play, dl, &pos, kGranWords[sFolk.granWord], 0xfff0f8f4, 0x702048ff);
    }
    if (Folk_On(CHAOS_LOUDMOUTH) && sFolk.shouting > SHOUT_FRAMES - FPS - FPS / 2)
    {
        pos = sFolk.loud.pos;
        pos.y += 54.f;
        Folk_Say(play, dl, &pos, "HE'S OVER HERE!", 0xfff0a0f8, 0xa02010ff);
    }
    if (Folk_On(CHAOS_PUSHY_SALESMAN))
        Folk_HudSale(play, dl);
    if (Folk_On(CHAOS_MISTAKEN_IDENTITY))
        Folk_HudCreditors(play, dl);
}

const ChaosPart kZanyFolk = {
    .start      = Folk_Start,
    .end        = Folk_End,
    .update     = Folk_Update,
    .newScene   = Folk_NewScene,
    .drawWorld  = Folk_DrawWorld,
    .drawHud    = Folk_DrawHud,
};
