/*
 * Fork: Chaos Mode's "Meme" packs (see meme_local.h): what comes from
 * other games. Mario Kart's blue shell and banana peels, Mario's Bullet Bill,
 * Katamari, Mortal Kombat's FINISH HIM!, Smash's damage percent, Sonic's spin
 * dash, Metal Gear's cardboard box, Pokemon's wild encounters, Dark Souls'
 * invasions and Untitled Goose Game's honk (here a cucco's).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "meme_local.h"

#if defined(GAME_OOT)
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.status[slot].segment)
#else
# define OBJ_SEGMENT(play, slot)    ((play)->objectCtx.slots[slot].segment)
#endif

#define MAX_PEELS       10
#define SLIP_TIME       24
#define BILL_EVERY      (5 * FPS)
#define BILL_LIFE       70
#define BILL_SPEED      16.f
#define MAX_STUCK       12
#define FINISH_WAIT     (6 * FPS)
#define FATALITY_TEAR   (2 * FPS)
#define FATALITY_SPLIT  (3 * FPS / 2)   /* Its two halves fly apart, then it is beaten */
#define FATALITY_TIME   (FATALITY_TEAR + FATALITY_SPLIT + 2 * FPS)
#define MAX_SPLATS      8
#define BOX_STILL       FPS
#define ENCOUNTER_FLASH 30
#define DARK_SPEED      3.2f
#define DARK_HITS       3
#define BANNER_TIME     (5 * FPS / 2)

/* Blue Shell's steps */
#define SHELL_FLY       80
#define SHELL_HOVER     (SHELL_FLY + 12)
#define SHELL_DROP      (SHELL_HOVER + 6)

typedef struct
{
    Vec3f   pos;
    u8      on;
}
GamePeel;

typedef struct
{
    Actor*  actor;
    s16     id;
    s16     angle;
    u8      cat;
}
GameStuck;

typedef struct
{
    Vec3f   pos;
    u8      life;
    u8      size;
}
GameSplat;

/* Banners */
enum
{
    BANNER_NONE,
    BANNER_INVADED,
    BANNER_DEFEATED,
    BANNER_WON,
    BANNER_LEFT,
    BANNER_ENCOUNTER,
    BANNER_HONK,
    BANNER_CAUGHT,
    BANNER_DROPPED,
};

static struct
{
    /* Blue Shell */
    u8          shellStep;
    Vec3f       shellPos;
    /* Banana Peels */
    GamePeel    peels[MAX_PEELS];
    u8          peelWait;
    u8          slipLeft;
    /* Bullet Bill */
    u8          billLeft;
    u8          billWait;
    u8          billHit;
    Vec3f       billPos;
    s16         billYaw;
    /* Katamari */
    GameStuck   stuck[MAX_STUCK];
    u8          stuckCount;
    s16         spin;
    /* FINISH HIM! */
    u8          finishStep;     /* 0: waiting, 1: FINISH HIM!, 2: the finishing move */
    u16         finishTime;
    Actor*      finishActor;
    s16         finishId;
    Vec3f       finishSaved;
    Vec3f       finishScale;
    u8          finishMoved;
    void*       finishDraw;     /* Its own draw, while it is drawn in two halves */
    u8          flawless;
    GameSplat   splats[MAX_SPLATS];
    /* Smash Percent */
    u16         percent;
    u8          percentShake;
    /* Spin Dash */
    u8          rev;
    u8          dashLeft;
    Actor*      dashHit[4];
    /* Cardboard Box */
    u8          still;
    u8          boxed;
    /* Wild Encounter */
    u8          grassSteps;
    u8          encounterFlash;
    u8          encounterWait;
    const char* encounterName;
    /* Invasion */
    u8          darkOn;
    Vec3f       darkPos;
    s16         darkYaw;
    u8          darkHits;
    u8          darkHurtWait;
    u8          darkHitWait;
    u8          darkFlash;
    /* Honk */
    u8          honkButton;     /* 0: none, else the C button (1 left, 2 down, 3 right) */
    Vec3f       cuccoPos;
    s16         cuccoYaw;
    u8          cuccoSet;
    u8          cuccoCry;
    /* Banners */
    u8          banner;
    u8          bannerLeft;
}
sGame;

static void Game_Banner(u8 banner)
{
    sGame.banner = banner;
    sGame.bannerLeft = BANNER_TIME;
}

/* A point on the floor near pos (pos.y if there is none) */
static void Game_OnFloor(PlayState* play, Vec3f* pos, f32 up)
{
    f32 floor;

    floor = Meme_FloorAt(play, pos, up);
    if (floor > BGCHECK_Y_MIN + 1.f)
        pos->y = floor;
}

static int Game_HasFloor(PlayState* play, Vec3f* pos, f32 near)
{
    f32 floor;

    floor = Meme_FloorAt(play, pos, 50.f);
    if (floor < BGCHECK_Y_MIN + 1.f || fabsf(floor - pos->y) > near)
        return 0;
    pos->y = floor;
    return 1;
}

static int Game_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to)
{
    CollisionPoly* poly;
    Vec3f a;
    Vec3f b;
    Vec3f hit;
    s32 bgId;

    a = *from;
    b = *to;
    a.y += 20.f;
    b.y += 20.f;
    return BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &poly, 1, 0, 0, 1, &bgId);
}

/*
 * Blue Shell
 */
static void Game_Shell(PlayState* play, Player* link)
{
    Vec3f target;
    Vec3f d;
    f32 dist;
    f32 speed;

    if (!sGame.shellStep)
        return;
    sGame.shellStep++;
    target = link->actor.world.pos;
    target.y += 70.f;
    if (sGame.shellStep < SHELL_FLY)
    {
        if ((sGame.shellStep % 10) == 1)
            PlaySound(SFX_ALARM);
        d.x = target.x - sGame.shellPos.x;
        d.y = target.y - sGame.shellPos.y;
        d.z = target.z - sGame.shellPos.z;
        dist = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        speed = 6.f + sGame.shellStep * 0.25f;
        if (dist < speed || dist < 25.f)
            sGame.shellStep = SHELL_FLY;
        else
        {
            sGame.shellPos.x += d.x / dist * speed + Math_SinS((s16)(sGame.shellStep * 0x1400)) * 6.f;
            sGame.shellPos.y += d.y / dist * speed;
            sGame.shellPos.z += d.z / dist * speed + Math_CosS((s16)(sGame.shellStep * 0x1400)) * 6.f;
            return;
        }
    }
    if (sGame.shellStep < SHELL_HOVER)
    {
        /* Over his head, spinning */
        sGame.shellPos = target;
        sGame.shellPos.y += 10.f;
        return;
    }
    if (sGame.shellStep < SHELL_DROP)
    {
        sGame.shellPos = target;
        sGame.shellPos.y -= (sGame.shellStep - SHELL_HOVER) * 10.f;
        return;
    }
    Pack_Explode(play, &link->actor.world.pos);
    Meme_Quake(play, 6, 15);
    sGame.shellStep = 0;
}

/* A blue spiked shell with white wings, spinning as it flies */
static void Game_DrawShell(PlayState* play)
{
    MtxF f;
    s16 flap;
    s16 a;

    K3_Frame(&f, &sGame.shellPos, 0, (s16)(gChaosState.ticks * 0x1800), 0, 1.2f);
    flap = (s16)(Math_SinS((s16)(gChaosState.ticks * 0x3000)) * 0x2000);
    K3_Part(K3_BALL, &f, 0.f, 2.f, 0.f, 26.f, 20.f, 26.f, 0x1848d8ff);
    K3_Part(K3_CYL, &f, 0.f, -3.f, 0.f, 29.f, 4.f, 29.f, 0xf4f4ffff);
    K3_Part(K3_BALL, &f, 0.f, -5.f, 0.f, 25.f, 7.f, 25.f, 0xf0e8c0ff);
    K3_Part(K3_CONE, &f, 0.f, 13.f, 0.f, 5.f, 6.f, 5.f, 0xffffffff);
    for (int k = 0; k < 5; ++k)
    {
        a = (s16)(k * 0x3333);
        K3_PartR(K3_CONE, &f, Math_SinS(a) * 8.f, 9.f, Math_CosS(a) * 8.f, (s16)(Math_CosS(a) * 0x1c00), 0, (s16)(-Math_SinS(a) * 0x1c00),
            4.5f, 6.f, 4.5f, 0xffffffff);
    }
    K3_PartR(K3_BALL, &f, -15.f, 4.f, 0.f, 0, 0, flap, 13.f, 3.f, 8.f, 0xffffffff);
    K3_PartR(K3_BALL, &f, 15.f, 4.f, 0.f, 0, 0, (s16)-flap, 13.f, 3.f, 8.f, 0xffffffff);
}

/*
 * Banana Peels
 */
static int Game_AddPeel(PlayState* play, Vec3f* pos)
{
    for (int i = 0; i < MAX_PEELS; ++i)
    {
        if (sGame.peels[i].on)
            continue;
        if (!Game_HasFloor(play, pos, 80.f))
            return 0;
        sGame.peels[i].pos = *pos;
        sGame.peels[i].on = 1;
        return 1;
    }
    return 0;
}

static void Game_Scatter(PlayState* play, Player* link, int count)
{
    Vec3f pos;
    s16 angle;
    f32 d;

    for (int i = 0; i < count; ++i)
    {
        angle = (s16)Rand_Next();
        d = Pack_RandF(60.f, 300.f);
        pos = link->actor.world.pos;
        pos.x += Math_SinS(angle) * d;
        pos.z += Math_CosS(angle) * d;
        Game_AddPeel(play, &pos);
    }
}

static void Game_Peels(PlayState* play, Player* link, Input* input)
{
    GamePeel* p;
    Vec3f pos;
    s16 yaw;

    if (sGame.slipLeft)
    {
        sGame.slipLeft--;
        Meme_BlockInput(input);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    if (++sGame.peelWait >= 5 * FPS)
    {
        /* Another one, a little ahead of him */
        sGame.peelWait = 0;
        yaw = link->actor.shape.rot.y + (s16)Pack_Rand(0x4000) - 0x2000;
        pos = link->actor.world.pos;
        pos.x += Math_SinS(yaw) * Pack_RandF(100.f, 170.f);
        pos.z += Math_CosS(yaw) * Pack_RandF(100.f, 170.f);
        Game_AddPeel(play, &pos);
    }
    if (!Pack_Standing(link))
        return;
    for (int i = 0; i < MAX_PEELS; ++i)
    {
        p = &sGame.peels[i];
        if (!p->on || Math_Vec3f_DistXZ(&p->pos, &link->actor.world.pos) > 20.f || fabsf(p->pos.y - link->actor.world.pos.y) > 25.f)
            continue;
        p->on = 0;
        sGame.slipLeft = SLIP_TIME;
        ChaosLink_Fling(link->actor.shape.rot.y, 9.f, SLIP_TIME - 4);
        Actor_PlaySfx(&link->actor, NA_SE_PL_SLIP);
        Pack_Voice(link, VOICE_SURPRISE);
        break;
    }
}

/* Banana peels lying on the floor: three yellow strips around a middle */
static void Game_DrawPeels(PlayState* play)
{
    GamePeel* p;
    MtxF f;
    s16 a;

    for (int i = 0; i < MAX_PEELS; ++i)
    {
        p = &sGame.peels[i];
        if (!p->on)
            continue;
        K3_Frame(&f, &p->pos, 0, (s16)(i * 0x3a00), 0, 1.f);
        K3_Part(K3_BALL, &f, 0.f, 2.5f, 0.f, 6.f, 5.f, 6.f, 0xf0d830ff);
        K3_Part(K3_CUBE, &f, 0.f, 5.5f, 0.f, 1.5f, 2.5f, 1.5f, 0x604010ff);
        for (int k = 0; k < 3; ++k)
        {
            a = (s16)(k * 0x5555);
            K3_PartR(K3_BALL, &f, Math_SinS(a) * 5.f, 1.f, Math_CosS(a) * 5.f, 0x0600, a, 0, 4.f, 1.5f, 10.f, 0xe8c828ff);
            K3_Part(K3_CUBE, &f, Math_SinS(a) * 9.5f, 0.6f, Math_CosS(a) * 9.5f, 1.5f, 1.f, 1.5f, 0x7a5a20ff);
        }
    }
}

/*
 * Bullet Bill
 */
static void Game_Bill(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 yaw;
    s16 health;

    if (sGame.billLeft)
    {
        sGame.billLeft--;
        sGame.billPos.x += Math_SinS(sGame.billYaw) * BILL_SPEED;
        sGame.billPos.z += Math_CosS(sGame.billYaw) * BILL_SPEED;
        if ((sGame.billLeft & 3) == 0)
        {
            pos.x = 0.f;
            pos.y = 0.5f;
            pos.z = 0.f;
            Pack_Particle(&sGame.billPos, &pos, PART_SMOKE, 16, 0xa0a0a0a0);
        }
        if (!sGame.billHit && Math_Vec3f_DistXZ(&sGame.billPos, &link->actor.world.pos) < 32.f
            && fabsf(sGame.billPos.y - (link->actor.world.pos.y + 30.f)) < 50.f && gChaosState.ctrl)
        {
            /* Hit: knocked flat */
            sGame.billHit = 1;
            health = gSave.info.playerData.health - HALF_HEART;
            if (health < QUARTER_HEART)
                health = (gSave.info.playerData.health < QUARTER_HEART) ? gSave.info.playerData.health : QUARTER_HEART;
            Pack_SetHealth(health);
            Pack_Blast(play, &sGame.billPos);
            ChaosLink_Fling(sGame.billYaw, 10.f, 10);
            if (Pack_Free(link))
                Pack_Trip(play, link);
            Pack_Voice(link, VOICE_DAMAGE);
        }
        return;
    }
    if (!gChaosState.ctrl || ++sGame.billWait < BILL_EVERY)
        return;
    sGame.billWait = 0;
    /* From far off on one side, across where he is */
    yaw = (s16)Rand_Next();
    sGame.billYaw = yaw;
    sGame.billPos = link->actor.world.pos;
    sGame.billPos.x -= Math_SinS(yaw) * 520.f;
    sGame.billPos.z -= Math_CosS(yaw) * 520.f;
    sGame.billPos.y += 30.f;
    sGame.billLeft = BILL_LIFE;
    sGame.billHit = 0;
    PlaySound(SFX_EXPLOSION);
}

/* A Bullet Bill: a black bullet with a round nose, a dark back plate and
 * fins, angry white eyes and white gloves */
static void Game_DrawBill(PlayState* play)
{
    MtxF f;

    K3_Frame(&f, &sGame.billPos, 0, sGame.billYaw, 0, 1.f);
    K3_PartR(K3_CYL, &f, 0.f, 0.f, -2.f, 0x4000, 0, 0, 30.f, 34.f, 30.f, 0x1a1a1aff);
    K3_Part(K3_BALL, &f, 0.f, 0.f, 15.f, 30.f, 30.f, 26.f, 0x1a1a1aff);
    K3_PartR(K3_CYL, &f, 0.f, 0.f, -20.f, 0x4000, 0, 0, 33.f, 4.f, 33.f, 0x484848ff);
    K3_Part(K3_CUBE, &f, 0.f, 13.f, -15.f, 2.f, 10.f, 9.f, 0x303030ff);
    K3_Part(K3_CUBE, &f, 0.f, -13.f, -15.f, 2.f, 10.f, 9.f, 0x303030ff);
    K3_Part(K3_CUBE, &f, 13.f, 0.f, -15.f, 10.f, 2.f, 9.f, 0x303030ff);
    K3_Part(K3_CUBE, &f, -13.f, 0.f, -15.f, 10.f, 2.f, 9.f, 0x303030ff);
    for (int side = -1; side <= 1; side += 2)
    {
        K3_PartR(K3_BALL, &f, side * 9.f, 5.f, 18.f, 0, (s16)(side * 0x1800), 0, 6.f, 9.f, 4.f, 0xffffffff);
        K3_Part(K3_CUBE, &f, side * 9.5f, 4.f, 20.5f, 2.5f, 4.f, 1.f, 0x000000ff);
        K3_PartR(K3_CUBE, &f, side * 8.5f, 10.5f, 18.5f, 0, 0, (s16)(side * -0x0c00), 8.f, 1.5f, 2.f, 0xffffffff);
        K3_Part(K3_BALL, &f, side * 16.f, -4.f, 2.f, 6.f, 6.f, 6.f, 0xffffffff);
    }
}

/*
 * Katamari
 */
static int Game_Stuck(Actor* a)
{
    for (int i = 0; i < sGame.stuckCount; ++i)
    {
        if (sGame.stuck[i].actor == a)
            return 1;
    }
    return 0;
}

static int Game_Sticky(Actor* a, Player* link)
{
    if (!a->update || !a->draw || (Actor*)link->heldActor == a || Game_Stuck(a))
        return 0;
    switch (a->category)
    {
    case ACTORCAT_ENEMY:
        return Pack_LiveEnemy(a) && a->colChkInfo.health <= 4;
    case ACTORCAT_EXPLOSIVE:
        return a->id == ACTOR_EN_BOM;
    case ACTORCAT_PROP:
        return a->id == ACTOR_OBJ_TSUBO || a->id == ACTOR_EN_KUSA || a->id == ACTOR_EN_ISHI;
    }
    return 0;
}

static int Game_StuckOk(PlayState* play, GameStuck* s)
{
    for (Actor* a = play->actorCtx.actors[s->cat].first; a; a = a->next)
    {
        if (a == s->actor)
            return a->update != NULL && a->id == s->id;
    }
    return 0;
}

static void Game_Katamari(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_EXPLOSIVE, ACTORCAT_PROP };
    GameStuck* s;
    f32 r;
    int n;

    /* What he rolls into */
    if (gChaosState.ctrl)
    {
        for (int c = 0; c < (int)ARRAY_COUNT(kCats) && sGame.stuckCount < MAX_STUCK; ++c)
        {
            for (Actor* a = play->actorCtx.actors[kCats[c]].first; a && sGame.stuckCount < MAX_STUCK; a = a->next)
            {
                if (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > 45.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 60.f)
                    continue;
                if (!Game_Sticky(a, link))
                    continue;
                s = &sGame.stuck[sGame.stuckCount];
                s->actor = a;
                s->id = a->id;
                s->angle = (s16)(sGame.stuckCount * 0x3b00);
                s->cat = kCats[c];
                sGame.stuckCount++;
                Actor_PlaySfx(&link->actor, SFX_THUD);
            }
        }
    }
    /* Around him they go */
    sGame.spin += 0x500;
    n = 0;
    for (int i = 0; i < sGame.stuckCount; ++i)
    {
        s = &sGame.stuck[i];
        if (!Game_StuckOk(play, s))
            continue;
        r = 32.f + (n % 4) * 9.f;
        s->actor->world.pos.x = link->actor.world.pos.x + Math_SinS(s->angle + sGame.spin) * r;
        s->actor->world.pos.z = link->actor.world.pos.z + Math_CosS(s->angle + sGame.spin) * r;
        s->actor->world.pos.y = link->actor.world.pos.y + 12.f + (n % 3) * 18.f;
        s->actor->prevPos = s->actor->world.pos;
        s->actor->velocity.y = 0.f;
        if (s->actor->freezeTimer < 2)
            s->actor->freezeTimer = 2;
        sGame.stuck[n++] = *s;
    }
    sGame.stuckCount = n;
}

static void Game_Unstick(PlayState* play)
{
    for (int i = 0; i < sGame.stuckCount; ++i)
    {
        if (Game_StuckOk(play, &sGame.stuck[i]))
            sGame.stuck[i].actor->freezeTimer = 0;
    }
    sGame.stuckCount = 0;
}

/*
 * FINISH HIM!
 */
static int Game_FinishOk(PlayState* play)
{
    return Meme_EnemyOk(play, sGame.finishActor) && sGame.finishActor->id == sGame.finishId;
}

static void Game_Gore(PlayState* play, const Vec3f* at, int count)
{
    Vec3f pos;
    Vec3f vel;

    for (int i = 0; i < count; ++i)
    {
        pos = *at;
        pos.y += Pack_RandF(0.f, 30.f);
        vel.x = Pack_RandF(-5.f, 5.f);
        vel.y = Pack_RandF(1.f, 7.f);
        vel.z = Pack_RandF(-5.f, 5.f);
        Pack_Particle(&pos, &vel, (i % 3) ? PART_CONFETTI : PART_SMOKE, 25 + Pack_Rand(20), (i & 1) ? 0xb00000ff : 0x700000e0);
    }
}

static void Game_Splat(PlayState* play, const Vec3f* at)
{
    GameSplat* s;

    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        s = &sGame.splats[i];
        if (s->life)
            continue;
        s->pos = *at;
        s->pos.x += Pack_RandF(-40.f, 40.f);
        s->pos.z += Pack_RandF(-40.f, 40.f);
        Game_OnFloor(play, &s->pos, 30.f);
        s->life = 200;
        s->size = 10 + Pack_Rand(14);
        return;
    }
}

static void Game_Finish(PlayState* play, Player* link, Input* input)
{
    Actor* a;
    int t;

    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        if (sGame.splats[i].life)
            sGame.splats[i].life--;
    }
    if (sGame.finishStep == 0)
    {
        if (!Pack_Running(CHAOS_FINISH_HIM) || !gChaosState.ctrl)
            return;
        for (int i = 0; i < gPackEv.enemyHits; ++i)
        {
            a = gPackEv.hitEnemy[i];
            if (!Meme_EnemyOk(play, a) || a->colChkInfo.health == 0 || a->colChkInfo.health > 2)
                continue;
            sGame.finishActor = a;
            sGame.finishId = a->id;
            sGame.finishStep = 1;
            sGame.finishTime = 0;
            sGame.flawless = 1;
            PlaySound(SFX_FOUND);
            return;
        }
        return;
    }
    sGame.finishTime++;
    if (sGame.finishStep == 1)
    {
        if (!Game_FinishOk(play) || sGame.finishTime > FINISH_WAIT)
        {
            sGame.finishStep = 0;
            return;
        }
        if (gPackEv.hit)
            sGame.flawless = 0;
        /* Time slows: everything but Link every other frame */
        if (gChaosState.ticks & 1)
            Pack_FreezeAll(play, 1, 0);
        if (gPackEv.swung && Math_Vec3f_DistXYZ(&link->actor.world.pos, &sGame.finishActor->world.pos) < 120.f)
        {
            sGame.finishStep = 2;
            sGame.finishTime = 0;
            PlaySound(SFX_HAMMER);
        }
        return;
    }
    /* The finishing move: everything holds still until it is torn in two */
    t = sGame.finishTime;
    if (t < FATALITY_TEAR + FATALITY_SPLIT)
    {
        Pack_FreezeAll(play, 2, 1);
        Meme_BlockInput(input);
    }
    if (Game_FinishOk(play) && t < FATALITY_TEAR)
    {
        if ((t % 4) == 0)
        {
            Actor_PlaySfx(sGame.finishActor, (t % 8) ? SFX_STRIKE : NA_SE_IT_SWORD_IMPACT);
            Game_Gore(play, &sGame.finishActor->world.pos, 3);
        }
        if ((t % 10) == 0)
            Pack_Voice(link, VOICE_ATTACK);
    }
    if (t == FATALITY_TEAR && Game_FinishOk(play))
    {
        /* Torn in two */
        Game_Gore(play, &sGame.finishActor->world.pos, 30);
        for (int i = 0; i < 5; ++i)
            Game_Splat(play, &sGame.finishActor->world.pos);
        ChaosScreen_Flash(3);
        Meme_Quake(play, 7, 15);
        PlaySound(SFX_EXPLOSION);
    }
    else if (t > FATALITY_TEAR && t < FATALITY_TEAR + FATALITY_SPLIT && Game_FinishOk(play) && !(t & 1))
    {
        /* Blood from where it split */
        Game_Gore(play, &sGame.finishActor->world.pos, 2);
    }
    else if (t == FATALITY_TEAR + FATALITY_SPLIT && Game_FinishOk(play))
    {
        /* Then it is beaten (out of sight: its halves are what was seen) */
        sGame.finishActor->freezeTimer = 0;
        Meme_Defeat(play, sGame.finishActor, ARROW_PLAIN);
    }
    if (t >= FATALITY_TIME)
    {
        sGame.finishStep = 0;
        sGame.finishActor = NULL;
    }
}

/* How the two halves have moved: apart (units), down (units), turned out (binang) */
static void Game_SplitAmount(f32* apart, f32* drop, s16* turn)
{
    f32 t;

    t = (f32)(sGame.finishTime - FATALITY_TEAR);
    *apart = 3.f + t * 2.2f;
    *drop = t * t * 0.04f;
    *turn = (t * 0x280 > 0x3000) ? 0x3000 : (s16)(t * 0x280);
}

/* The camera's yaw, and its right on the ground */
static s16 Game_CamRight(PlayState* play, Vec3f* right)
{
    s16 yaw;

    yaw = Math_Vec3f_Yaw(&play->view.eye, &play->view.at);
    right->x = -Math_CosS(yaw);
    right->y = 0.f;
    right->z = Math_SinS(yaw);
    return yaw;
}

static void Game_Scissor(PlayState* play, int x0, int x1)
{
    Viewport* vp;

    vp = &play->view.viewport;
    if (x0 < vp->leftX)
        x0 = vp->leftX;
    if (x1 > vp->rightX)
        x1 = vp->rightX;
    if (x1 < x0)
        x1 = x0;
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetScissor(POLY_OPA_DISP++, G_SC_NON_INTERLACE, x0, vp->topY, x1, vp->bottomY);
    gDPPipeSync(POLY_XLU_DISP++);
    gDPSetScissor(POLY_XLU_DISP++, G_SC_NON_INTERLACE, x0, vp->topY, x1, vp->bottomY);
    CLOSE_DISPS();
}

/* Where each half's middle is (side -1: the one on the camera's left) */
static void Game_HalfPos(PlayState* play, Actor* a, int side, Vec3f* out)
{
    Vec3f right;
    f32 apart;
    f32 drop;
    s16 turn;

    Game_CamRight(play, &right);
    Game_SplitAmount(&apart, &drop, &turn);
    *out = a->world.pos;
    out->y += (a->colChkInfo.cylHeight ? a->colChkInfo.cylHeight : 40.f) * 0.5f - drop;
    out->x += right.x * apart * side;
    out->z += right.z * apart * side;
}

/* FINISH HIM!'s split: the enemy drawn twice, each copy cut at the middle
 * of the picture (a scissor) and moved and turned away from the other */
static void Game_SplitDraw(Actor* a, PlayState* play)
{
    Viewport* vp;
    MtxF m;
    Vec3f mid;
    Vec3f half;
    f32 apart;
    f32 drop;
    f32 x;
    f32 y;
    f32 w;
    f32 yawRad;
    s16 turn;

    if (!sGame.finishDraw)
        return;
    Matrix_Get(&m);
    Game_SplitAmount(&apart, &drop, &turn);
    yawRad = Game_CamRight(play, &mid) * (M_PI / 0x8000);
    mid = a->world.pos;
    mid.y += (a->colChkInfo.cylHeight ? a->colChkInfo.cylHeight : 40.f) * 0.5f;
    for (int side = -1; side <= 1; side += 2)
    {
        Game_HalfPos(play, a, side, &half);
        if (!Pack_Project(play, &half, &x, &y, &w))
            continue;
        if (side < 0)
            Game_Scissor(play, 0, (int)x);
        else
            Game_Scissor(play, (int)x, SCREEN_W);
        Matrix_Translate(half.x, half.y, half.z, MTXMODE_NEW);
        Matrix_RotateY(yawRad, MTXMODE_APPLY);
        Matrix_RotateZ(side * turn * (M_PI / 0x8000), MTXMODE_APPLY);
        Matrix_RotateY(-yawRad, MTXMODE_APPLY);
        Matrix_Translate(-mid.x, -mid.y, -mid.z, MTXMODE_APPLY);
        Matrix_Mult(&m, MTXMODE_APPLY);
        ((ActorFunc)sGame.finishDraw)(a, play);
    }
    vp = &play->view.viewport;
    Game_Scissor(play, vp->leftX, vp->rightX);
    Matrix_Put(&m);
}

/* Shaking as it is torn into, then in two halves, then gone */
static void Game_FinishPreDraw(PlayState* play)
{
    Actor* a;
    f32 s;

    sGame.finishMoved = 0;
    if (sGame.finishStep != 2 || !Game_FinishOk(play))
        return;
    a = sGame.finishActor;
    sGame.finishSaved = a->world.pos;
    sGame.finishScale = a->scale;
    sGame.finishDraw = a->draw;
    sGame.finishMoved = 1;
    if (sGame.finishTime >= FATALITY_TEAR + FATALITY_SPLIT)
    {
        a->scale.x = a->scale.y = a->scale.z = 0.f;
        return;
    }
    if (sGame.finishTime >= FATALITY_TEAR)
    {
        if (a->draw)
            a->draw = (void*)Game_SplitDraw;
        return;
    }
    a->world.pos.x += Pack_RandF(-4.f, 4.f);
    a->world.pos.y += Pack_RandF(0.f, 6.f);
    a->world.pos.z += Pack_RandF(-4.f, 4.f);
    s = 1.f + Pack_RandF(-0.25f, 0.35f);
    a->scale.x *= s;
    a->scale.y *= 2.f - s;
}

static void Game_FinishPostDraw(void)
{
    if (!sGame.finishMoved)
        return;
    sGame.finishActor->world.pos = sGame.finishSaved;
    sGame.finishActor->scale = sGame.finishScale;
    if (sGame.finishActor->draw == (void*)Game_SplitDraw)
        sGame.finishActor->draw = sGame.finishDraw;
    sGame.finishMoved = 0;
}

/* Where it split, red inside, on each half; and the blood on the floor */
static void Game_DrawFinishWorld(PlayState* play)
{
    GameSplat* sp;
    MtxF f;
    Vec3f half;
    Vec3f right;
    f32 apart;
    f32 drop;
    f32 h;
    f32 r;
    s16 turn;
    s16 yaw;

    K3_Begin(play, 0);
    if (sGame.finishStep == 2 && sGame.finishTime >= FATALITY_TEAR && sGame.finishTime < FATALITY_TEAR + FATALITY_SPLIT
        && Game_FinishOk(play))
    {
        Actor* a = sGame.finishActor;

        h = a->colChkInfo.cylHeight ? a->colChkInfo.cylHeight : 40.f;
        r = a->colChkInfo.cylRadius ? a->colChkInfo.cylRadius : 20.f;
        yaw = Game_CamRight(play, &right);
        Game_SplitAmount(&apart, &drop, &turn);
        for (int side = -1; side <= 1; side += 2)
        {
            Game_HalfPos(play, a, side, &half);
            K3_Frame(&f, &half, 0, yaw, (s16)(side * turn), 1.f);
            K3_Part(K3_BALL, &f, 0.f, 0.f, 0.f, 2.f, h * 0.85f, r * 1.4f, 0x780808ff);
            K3_Part(K3_BALL, &f, side * -0.6f, 0.f, 0.f, 2.f, h * 0.55f, r * 0.9f, 0xc02020ff);
        }
    }
    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        sp = &sGame.splats[i];
        if (!sp->life)
            continue;
        K3_Frame(&f, &sp->pos, 0, (s16)(i * 0x2345), 0, 1.f);
        K3_Part(K3_BALL, &f, 0.f, 0.4f, 0.f, sp->size * 2.f, 0.8f, sp->size * 1.4f, 0x6a0606ff);
        K3_Part(K3_BALL, &f, sp->size * 0.4f, 0.5f, sp->size * 0.3f, sp->size * 0.8f, 0.8f, sp->size * 0.6f, 0x6a0606ff);
    }
}

/* Dripping red letters over a dark band */
static void Game_GoreText(Gfx** dl, f32 y, const char* text, f32 size, u32 color)
{
    f32 w;
    f32 x;
    f32 len;

    w = Art_TextWidth(text, size);
    x = (SCREEN_W - w) * 0.5f;
    Art_Gradient(dl, 0, y - 12, SCREEN_W, y + size * 0.5f, 0x20000000, 0x100000c0);
    Art_Gradient(dl, 0, y + size * 0.5f, SCREEN_W, y + size + 16, 0x100000c0, 0x20000000);
    Art_Text(dl, x, y, text, color, size, ART_TITLE);
    for (int i = 0; i < 8; ++i)
    {
        len = ((gChaosState.ticks + i * 37) % 80) * 0.25f;
        x = (SCREEN_W - w) * 0.5f + w * (0.06f + 0.125f * i);
        Art_Gradient(dl, x, y + size * 0.78f, x + 1.8f, y + size * 0.78f + len, 0xc01010ff, 0x700404ff);
        Art_Circle(dl, x + 0.9f, y + size * 0.78f + len, 1.8f, 0x900808ff);
    }
}

static void Game_DrawFinish(PlayState* play, Gfx** dl)
{
    f32 k;

    if (sGame.finishStep == 1)
    {
        Art_Vignette(dl, 0.5f, 0x30000000 | (int)(190 + 50 * Math_SinS((s16)(gChaosState.ticks * 0x1000))));
        k = 42.f + 2.f * Math_SinS((s16)(gChaosState.ticks * 0x1000));
        Game_GoreText(dl, 82 - k * 0.5f, "FINISH HIM!", k, (gChaosState.ticks & 4) ? 0xff3018ff : 0xffc828ff);
    }
    else if (sGame.finishStep == 2)
    {
        Art_Vignette(dl, 0.6f, 0x400000e0);
        if (sGame.finishTime < FATALITY_TEAR)
            Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, ((sGame.finishTime & 3) == 0) ? 0xff000060 : 0x40000030);
        else
        {
            Game_GoreText(dl, 62, "FATALITY", 46.f, 0xd81818ff);
            if (sGame.flawless && sGame.finishTime > FATALITY_TEAR + FPS)
                Art_Center(dl, 122, "FLAWLESS VICTORY", 0xffd850ff, 24.f, ART_TITLE);
        }
    }
}

/*
 * Smash Percent
 */
static void Game_Smash(PlayState* play, Player* link)
{
    Actor* foe;
    s16 health;
    s16 hurt;
    s16 yaw;
    f32 speed;
    f32 up;
    u8 frames;

    if (sGame.percentShake)
        sGame.percentShake--;
    health = gSave.info.playerData.health;
    if (!gChaosState.ctrl || health <= 0 || health >= gChaosState.health)
        return;
    hurt = gChaosState.health - health;
    Pack_SetHealth(gChaosState.health);
    sGame.percent += (hurt / QUARTER_HEART + 1) * 7 + Pack_Rand(6);
    if (sGame.percent > 999)
        sGame.percent = 999;
    sGame.percentShake = 10;

    /* Away from whoever hit him (the nearest enemy), the further the higher it is */
    foe = Meme_NearestEnemy(play, &link->actor.world.pos, 300.f);
    yaw = foe ? Math_Vec3f_Yaw(&foe->world.pos, &link->actor.world.pos) : link->actor.shape.rot.y + 0x8000;
    speed = 3.f + sGame.percent / 10.f;
    if (speed > 40.f)
        speed = 40.f;
    frames = (u8)(8 + ((sGame.percent / 12 > 32) ? 32 : sGame.percent / 12));
    up = 4.f + sGame.percent / 20.f;
    if (up > 20.f)
        up = 20.f;
    ChaosLink_Fling(yaw, speed, frames);
    link->actor.velocity.y = up;
    ChaosLink_SafeFall();
    if (sGame.percent >= 100)
    {
        ChaosScreen_Flash(2);
        PlaySound(SFX_HAMMER);
        Meme_Quake(play, 4, 10);
    }
}

static void Game_DrawSmash(Gfx** dl)
{
    char buf[8];
    f32 x;
    f32 y;
    f32 k;
    u32 color;

    Meme_Number(buf, sGame.percent);
    /* White, through yellow and orange, to a deep red */
    if (sGame.percent < 50)
        color = 0xffffffff;
    else if (sGame.percent < 100)
        color = 0xffe060ff;
    else if (sGame.percent < 150)
        color = 0xff9030ff;
    else
        color = 0xe02818ff;
    x = 160;
    y = 134;
    if (sGame.percentShake)
    {
        x += (sGame.percentShake & 2) ? 3 : -3;
        y += (sGame.percentShake & 1) ? 2 : -2;
    }
    /* The player's plate: a slanted green card, the Triforce faint behind the number */
    for (int i = 0; i < 7; ++i)
        Art_Gradient(dl, 113 - i * 2, 138 + i * 5, 213 - i * 2, 143 + i * 5, Art_Shade(0x30a040ff, -0.08f * i), Art_Shade(0x30a040ff, -0.08f * (i + 1)));
    for (int i = 0; i < 3; ++i)
        Art_Triangle(dl, 124 + (i == 0 ? 0 : i == 1 ? -8 : 8), i ? 157 : 143, 8, 14, 0xffe070a0);
    k = sGame.percentShake ? 40.f : 34.f;
    k += (sGame.percent > 100) ? 4.f : 0.f;
    Art_Text(dl, x + 10 - Art_TextWidth(buf, k) * 0.5f, y + 20 - k * 0.5f, buf, color, k, ART_TITLE);
    Art_Text(dl, x + 12 + Art_TextWidth(buf, k) * 0.5f, y + 16, "%", color, 18.f, ART_TITLE);
    Art_Text(dl, 140, 162, "LINK", 0xffffffff, 11.f, ART_SHADOW);
}

/*
 * Spin Dash
 */
static void Game_SpinDash(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;
    Vec3f vel;

    if (sGame.dashLeft)
    {
        sGame.dashLeft--;
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > a->colChkInfo.cylRadius + 30.f)
                continue;
            if (a == sGame.dashHit[0] || a == sGame.dashHit[1] || a == sGame.dashHit[2] || a == sGame.dashHit[3])
                continue;
            for (int i = 0; i < 4; ++i)
            {
                if (!sGame.dashHit[i])
                {
                    sGame.dashHit[i] = a;
                    break;
                }
            }
            Meme_ShootAt(play, a, 30.f, ARROW_PLAIN);
            Actor_PlaySfx(a, SFX_STRIKE);
        }
        return;
    }
    if (!gChaosState.ctrl || !Pack_Standing(link))
    {
        sGame.rev = 0;
        return;
    }
    if (input->cur.button & R_TRIG)
    {
        if (input->press.button & A_BUTTON)
        {
            Meme_Release(input, A_BUTTON);
            if (sGame.rev < 6)
                sGame.rev++;
            Actor_PlaySfx(&link->actor, NA_SE_IT_BOMBCHU_MOVE);
            for (int i = 0; i < 4; ++i)
            {
                pos = link->actor.world.pos;
                vel.x = Pack_RandF(-2.f, 2.f);
                vel.y = Pack_RandF(0.5f, 2.f);
                vel.z = Pack_RandF(-2.f, 2.f);
                Pack_Particle(&pos, &vel, PART_SMOKE, 15, 0xc0b090b0);
            }
        }
        return;
    }
    if (sGame.rev)
    {
        /* Let go: off he goes */
        sGame.dashLeft = 20 + sGame.rev * 2;
        ChaosLink_Fling(link->actor.shape.rot.y, 8.f + sGame.rev * 3.f, sGame.dashLeft);
        for (int i = 0; i < 4; ++i)
            sGame.dashHit[i] = NULL;
        sGame.rev = 0;
        Actor_PlaySfx(&link->actor, NA_SE_IT_ROLLING_CUT);
    }
}

/*
 * Cardboard Box
 */
static void Game_Box(PlayState* play, Player* link, Input* input)
{
    if (!gChaosState.ctrl)
        return;
    if (Pack_Standing(link) && Meme_StickAmount(input) < 8.f && LINK_SPEED(link) < 0.5f && !(input->cur.button & (A_BUTTON | B_BUTTON)))
    {
        if (sGame.still < 255)
            sGame.still++;
    }
    else
    {
        if (sGame.boxed)
        {
            /* "!" */
            PlaySound(SFX_FOUND);
            for (Actor* a = Pack_Enemies(play); a; a = a->next)
            {
                if (Pack_LiveEnemy(a) && a->draw && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < 600.f)
                    Pack_FloatText(&a->focus.pos, "!", 0xff3030ff, 1);
            }
        }
        sGame.still = 0;
    }
    sGame.boxed = (sGame.still >= BOX_STILL);
    if (!sGame.boxed)
        return;
    if (sGame.still == BOX_STILL)
        Actor_PlaySfx(&link->actor, SFX_THUD);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) > 600.f)
            continue;
        Meme_Hold(a);
        if ((gChaosState.ticks % (2 * FPS)) == 0 && a->draw)
            Pack_FloatText(&a->focus.pos, "?", 0xffffffff, 1);
    }
}

/* A 3D cardboard box over Link: its flaps, its tape and a red label */
static void Game_DrawBox(PlayState* play)
{
    Player* link;
    MtxF f;

    link = GET_PLAYER(play);
    if (!link)
        return;
    K3_Frame(&f, &link->actor.world.pos, 0, link->actor.shape.rot.y, 0, 1.f);
    K3_Part(K3_CUBE, &f, 0.f, 22.f, 0.f, 44.f, 44.f, 44.f, 0xb48a52ff);
    K3_PartR(K3_CUBE, &f, -13.f, 44.5f, 0.f, 0, 0, 0x0300, 18.f, 1.f, 44.f, 0xc8a066ff);
    K3_PartR(K3_CUBE, &f, 13.f, 44.5f, 0.f, 0, 0, -0x0300, 18.f, 1.f, 44.f, 0xc8a066ff);
    K3_Part(K3_CUBE, &f, 0.f, 22.f, 0.f, 7.f, 45.f, 45.f, 0xd8c090ff);
    K3_Part(K3_CUBE, &f, 0.f, 16.f, 22.3f, 20.f, 8.f, 0.6f, 0xb02018ff);
    K3_Part(K3_CUBE, &f, 0.f, 16.f, 22.6f, 16.f, 2.f, 0.4f, 0xf0e0d0ff);
}

/*
 * Wild Encounter
 */
static const char* Game_Name(s16 id)
{
    switch (id)
    {
    case ACTOR_EN_FIREFLY:  return "KEESE";
    case ACTOR_EN_SKB:      return "STALCHILD";
    case ACTOR_EN_WF:       return "WOLFOS";
    case ACTOR_EN_TITE:     return "TEKTITE";
    case ACTOR_EN_BB:       return "BUBBLE";
    case ACTOR_EN_RD:       return "REDEAD";
    case ACTOR_EN_DEKUBABA: return "DEKU BABA";
    case ACTOR_EN_ST:       return "SKULLTULA";
    case ACTOR_EN_RR:       return "LIKE LIKE";
    case ACTOR_EN_SB:       return "SHELL BLADE";
    case ACTOR_EN_CROW:     return "GUAY";
#if defined(GAME_OOT)
    case ACTOR_EN_DODOJR:   return "BABY DODONGO";
#else
    case ACTOR_EN_SLIME:    return "CHUCHU";
    case ACTOR_EN_BAT:      return "BAD BAT";
    case ACTOR_EN_MKK:      return "BOE";
#endif
    }
    return "ENEMY";
}

static int Game_OnGrass(PlayState* play, Player* link)
{
    u32 floor;

    floor = Meme_Floor(play, link);
    if (floor == SURFACE_GRASS || floor == SURFACE_TALL_GRASS)
        return 1;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id == ACTOR_EN_KUSA && a->update && Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) < 40.f)
            return 1;
    }
    return 0;
}

static void Game_Encounter(PlayState* play, Player* link)
{
    Actor* model;
    Actor* bomb;
    Vec3f pos;
    s16 yaw;

    if (sGame.encounterFlash)
    {
        Pack_FreezeAll(play, 2, 1);
        if (--sGame.encounterFlash)
            return;
        /* A wild one appears in front of him */
        yaw = link->actor.shape.rot.y;
        pos = link->actor.world.pos;
        pos.x += Math_SinS(yaw) * 90.f;
        pos.z += Math_CosS(yaw) * 90.f;
        Game_OnFloor(play, &pos, 40.f);
        pos.y += 10.f;
        model = Meme_Clonable(play, &link->actor.world.pos);
        if (model && Meme_Clone(play, model, &pos, 1.f))
            sGame.encounterName = Game_Name(model->id);
        else
        {
            bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos.x, pos.y, pos.z, 0, 0, 0, 0);
            if (bomb)
                BOMB_TIMER(bomb) = 60;
            sGame.encounterName = "BOMB";
        }
        Game_Banner(BANNER_ENCOUNTER);
        sGame.encounterWait = 5 * FPS;
        return;
    }
    if (sGame.encounterWait)
    {
        sGame.encounterWait--;
        return;
    }
    if (!gChaosState.ctrl || !Pack_Standing(link) || LINK_SPEED(link) < 2.f || !Game_OnGrass(play, link))
        return;
    if (++sGame.grassSteps < 30)
        return;
    sGame.grassSteps = 0;
    if (Pack_Rand(4))
        return;
    sGame.encounterFlash = ENCOUNTER_FLASH;
    PlaySound(SFX_FOUND);
}

static void Game_DrawEncounter(Gfx** dl)
{
    f32 w;
    int t;

    t = ENCOUNTER_FLASH - sGame.encounterFlash;
    /* Flashes, then black bars with bright tips closing in from both sides */
    if (t < 12)
    {
        w = Math_SinS((s16)(t * 0x1555));
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, (t & 4 ? 0x00000000 : 0xffffff00) | (int)(220 * (w < 0.f ? -w : w)));
        return;
    }
    for (int i = 0; i < 12; ++i)
    {
        w = (t - 12 - (i % 3) * 0.7f) * (SCREEN_W + 24) / (ENCOUNTER_FLASH - 14);
        if (w <= 0.f)
            continue;
        if (i & 1)
        {
            Art_Fill(dl, SCREEN_W - w, i * 20, SCREEN_W, i * 20 + 20, 0x000000ff);
            Art_Fill(dl, SCREEN_W - w - 3, i * 20, SCREEN_W - w, i * 20 + 20, 0xffffffff);
        }
        else
        {
            Art_Fill(dl, 0, i * 20, w, i * 20 + 20, 0x000000ff);
            Art_Fill(dl, w, i * 20, w + 3, i * 20 + 20, 0xffffffff);
        }
    }
}

/*
 * Invasion: a dark copy of Link (in his form, in Majora's Mask)
 */
static void Game_DarkStart(PlayState* play, Player* link)
{
    s16 yaw;

    yaw = link->actor.shape.rot.y + 0x8000;
    sGame.darkPos = link->actor.world.pos;
    sGame.darkPos.x += Math_SinS(yaw) * 250.f;
    sGame.darkPos.z += Math_CosS(yaw) * 250.f;
    if (!Game_HasFloor(play, &sGame.darkPos, 120.f) || Game_Blocked(play, &link->actor.world.pos, &sGame.darkPos))
        sGame.darkPos = link->actor.world.pos;
    sGame.darkOn = 1;
    sGame.darkHits = 0;
    sGame.darkHurtWait = FPS;
    sGame.darkHitWait = 0;
    Game_Banner(BANNER_INVADED);
    PlaySound(SFX_GHOST);
}

static void Game_Dark(PlayState* play, Player* link)
{
    Vec3f next;
    f32 d;
    s16 toLink;
    s16 diff;

    if (!sGame.darkOn || !gChaosState.ctrl)
        return;
    if (sGame.darkHurtWait)
        sGame.darkHurtWait--;
    if (sGame.darkHitWait)
        sGame.darkHitWait--;
    if (sGame.darkFlash)
        sGame.darkFlash--;
    toLink = Math_Vec3f_Yaw(&sGame.darkPos, &link->actor.world.pos);
    sGame.darkYaw = toLink;
    d = Math_Vec3f_DistXZ(&sGame.darkPos, &link->actor.world.pos);
    if (d > 34.f)
    {
        next = sGame.darkPos;
        next.x += Math_SinS(toLink) * DARK_SPEED;
        next.z += Math_CosS(toLink) * DARK_SPEED;
        if (Game_HasFloor(play, &next, 60.f))
            sGame.darkPos = next;
        else if (d > 600.f)
        {
            /* Lost: back behind him */
            sGame.darkPos = link->actor.world.pos;
            sGame.darkPos.x -= Math_SinS(link->actor.shape.rot.y) * 150.f;
            sGame.darkPos.z -= Math_CosS(link->actor.shape.rot.y) * 150.f;
            Game_OnFloor(play, &sGame.darkPos, 80.f);
        }
    }
    /* His sword against the copy */
    diff = Math_Vec3f_Yaw(&link->actor.world.pos, &sGame.darkPos) - link->actor.shape.rot.y;
    if (gPackEv.swung && d < 80.f && ABS(diff) < 0x3000 && !sGame.darkHitWait)
    {
        sGame.darkHitWait = 12;
        sGame.darkFlash = 6;
        sGame.darkHits++;
        PlaySound(SFX_STRIKE);
        sGame.darkPos.x += Math_SinS(link->actor.shape.rot.y) * 50.f;
        sGame.darkPos.z += Math_CosS(link->actor.shape.rot.y) * 50.f;
        Game_OnFloor(play, &sGame.darkPos, 60.f);
        if (sGame.darkHits >= DARK_HITS)
        {
            next = sGame.darkPos;
            next.y += 30.f;
            Pack_Confetti(&next, 20, 5.f);
            Pack_AddRupees(20);
            PlaySound(SFX_ITEM);
            sGame.darkOn = 0;
            Game_Banner(BANNER_DEFEATED);
            Pack_End(CHAOS_INVASION);
            return;
        }
    }
    /* The copy's touch */
    if (d < 36.f && fabsf(sGame.darkPos.y - link->actor.world.pos.y) < 50.f && !sGame.darkHurtWait)
    {
        sGame.darkHurtWait = 30;
        Pack_Hurt(play, link, HALF_HEART, 0);
        PlaySound(SFX_LAUGH);
        if (gSave.info.playerData.health <= HALF_HEART)
        {
            sGame.darkOn = 0;
            Game_Banner(BANNER_WON);
            Pack_End(CHAOS_INVASION);
        }
    }
}

/* The lights Link was given (the last ones set before now), set again
 * after the copy is drawn with its own */
static void Game_RelightAfter(Gfx** disp, Gfx* start, Gfx* now)
{
    Gfx* from;
    int n;

    from = NULL;
    for (Gfx* g = now - 1; g >= start && g >= now - 400; --g)
    {
        if ((g->words.w0 >> 24) == G_MOVEWORD && ((g->words.w0 >> 16) & 0xff) == G_MW_NUMLIGHT)
        {
            from = g;
            break;
        }
    }
    if (!from)
        return;
    n = 0;
    *(*disp)++ = *from++;
    while (from < now && (from->words.w0 >> 24) == G_MOVEMEM && n < 8)
    {
        *(*disp)++ = *from++;
        n++;
    }
}

static Lights1 sDarkLights = gdSPDefLights1(0x08, 0x08, 0x10, 0x30, 0x20, 0x40, 0x49, 0x49, 0x49);
static Lights1 sDarkFlash = gdSPDefLights1(0x80, 0x80, 0x80, 0xff, 0xff, 0xff, 0x49, 0x49, 0x49);

/* Link's skeleton in his pose, drawn again at the copy's place with dark
 * lights. Drawn right after Link (drawWorld), so whatever his model needs
 * (his object, eyes, the segments his draw set) is still set. */
static void Game_DrawDark(PlayState* play)
{
    Player* link;
    Gfx* opa;
    Gfx* xlu;
    Lights1* lights;

    link = GET_PLAYER(play);
    if (!link || !link->actor.draw || !link->skelAnime.skeleton || !link->skelAnime.jointTable || link->actor.objectSlot < 0)
        return;
    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    gSPSegment(POLY_OPA_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    gSPSegment(POLY_XLU_DISP++, 0x06, OBJ_SEGMENT(play, link->actor.objectSlot));
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    lights = sGame.darkFlash ? &sDarkFlash : &sDarkLights;
    gSPSetLights1(POLY_OPA_DISP++, (*lights));
    gSPSetLights1(POLY_XLU_DISP++, (*lights));
    gDPSetEnvColor(POLY_OPA_DISP++, 0x10, 0x10, 0x18, 0xff);
    Matrix_Push();
    Matrix_Translate(sGame.darkPos.x, sGame.darkPos.y, sGame.darkPos.z, MTXMODE_NEW);
    Matrix_RotateYS(sGame.darkYaw, MTXMODE_APPLY);
    Matrix_Scale(link->actor.scale.x, link->actor.scale.y, link->actor.scale.z, MTXMODE_APPLY);
    CLOSE_DISPS();
    SkelAnime_DrawFlexOpa(play, link->skelAnime.skeleton, link->skelAnime.jointTable, link->skelAnime.dListCount, NULL, NULL, NULL);
    Matrix_Pop();
    OPEN_DISPS(play->state.gfxCtx);
    /* Link's own lights again, as they were set for him */
    Game_RelightAfter(&POLY_OPA_DISP, play->state.gfxCtx->polyOpa.ptr, opa);
    Game_RelightAfter(&POLY_XLU_DISP, play->state.gfxCtx->polyXlu.ptr, xlu);
    CLOSE_DISPS();
}

/*
 * Honk
 */
static const u16 kCButtons[4] = { 0, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };

static u8 Game_CItem(int button)
{
#if defined(GAME_OOT)
    return gSave.info.equips.buttonItems[button];
#else
    return gSave.info.itemEquips.buttonItems[0][button];   /* The C buttons are the human's in every form */
#endif
}

static void Game_CuccoPlace(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 yaw;

    for (int i = 0; i < 6; ++i)
    {
        yaw = (s16)Rand_Next();
        pos = link->actor.world.pos;
        pos.x += Math_SinS(yaw) * 220.f;
        pos.z += Math_CosS(yaw) * 220.f;
        if (Game_HasFloor(play, &pos, 100.f) && !Game_Blocked(play, &link->actor.world.pos, &pos))
        {
            sGame.cuccoPos = pos;
            sGame.cuccoSet = 1;
            return;
        }
    }
    sGame.cuccoPos = link->actor.world.pos;
    sGame.cuccoPos.x += Math_SinS(link->actor.shape.rot.y) * 80.f;
    sGame.cuccoPos.z += Math_CosS(link->actor.shape.rot.y) * 80.f;
    sGame.cuccoSet = 1;
}

static void Game_Honk(PlayState* play, Player* link, Input* input)
{
    Vec3f next;
    f32 d;
    f32 speed;
    s16 away;

    if (!sGame.honkButton)
        return;
    Meme_Release(input, kCButtons[sGame.honkButton]);
    if (!gChaosState.ctrl)
        return;
    if (!sGame.cuccoSet)
        Game_CuccoPlace(play, link);
    if (++sGame.cuccoCry >= 2 * FPS + 10)
    {
        sGame.cuccoCry = 0;
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
    }
    d = Math_Vec3f_DistXZ(&sGame.cuccoPos, &link->actor.world.pos);
    if (d < 30.f && fabsf(sGame.cuccoPos.y - link->actor.world.pos.y) < 50.f)
    {
        Game_Banner(BANNER_CAUGHT);
        PlaySound(SFX_ITEM);
        Pack_End(CHAOS_HONK);
        return;
    }
    /* Away from him when he's close, zigzagging; else pecking around */
    if (d < 260.f)
    {
        away = Math_Vec3f_Yaw(&link->actor.world.pos, &sGame.cuccoPos);
        sGame.cuccoYaw = away + (s16)(Math_SinS((s16)(gChaosState.ticks * 0x900)) * 0x2800);
        speed = 4.4f;
    }
    else
    {
        if ((gChaosState.ticks % 30) == 0)
            sGame.cuccoYaw += (s16)(Pack_Rand(0x8000) - 0x4000);
        speed = 1.2f;
    }
    next = sGame.cuccoPos;
    next.x += Math_SinS(sGame.cuccoYaw) * speed;
    next.z += Math_CosS(sGame.cuccoYaw) * speed;
    if (Game_HasFloor(play, &next, 40.f) && !Game_Blocked(play, &sGame.cuccoPos, &next))
        sGame.cuccoPos = next;
    else
        sGame.cuccoYaw += 0x5000 + Pack_Rand(0x4000);
}

/* The thief: a 3D cucco with the stolen item (a little gold box) in its
 * beak, flapping as it runs */
static void Game_DrawCucco3D(PlayState* play)
{
    MtxF f;
    s16 flap;

    K3_Frame(&f, &sGame.cuccoPos, 0, sGame.cuccoYaw, 0, 1.f);
    flap = (s16)(Math_SinS((s16)(gChaosState.ticks * 0x3400)) * 0x1c00);
    K3_Cucco(&f, flap, 0xfff8f0ff);
    K3_PartR(K3_CUBE, &f, 0.f, 20.f, 17.f, 0, (s16)(gChaosState.ticks * 0x400), 0, 5.f, 5.f, 5.f, 0xe0b040ff);
}

static void Game_DrawCucco(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;

    /* Its HONK, over it */
    pos = sGame.cuccoPos;
    pos.y += 40.f;
    if ((gChaosState.ticks % 40) < 14 && Pack_Project(play, &pos, &x, &y, &w))
        Art_Bubble(dl, x, y, "HONK!", 0xfffff0f0, 0xd03010ff);
}

/*
 * Every frame
 */
static void Game_Update(PlayState* play, Player* link)
{
    Input* input;

    input = &play->state.input[0];
    if (sGame.bannerLeft)
        sGame.bannerLeft--;
    if (!link)
        return;
    Game_Shell(play, link);
    if (Pack_Running(CHAOS_BANANA_PEELS) || sGame.slipLeft)
        Game_Peels(play, link, input);
    if (Pack_Running(CHAOS_BULLET_BILL) || sGame.billLeft)
        Game_Bill(play, link);
    if (Pack_Running(CHAOS_KATAMARI))
        Game_Katamari(play, link);
    Game_Finish(play, link, input);
    if (Pack_Running(CHAOS_SMASH_PERCENT))
        Game_Smash(play, link);
    if (Pack_Running(CHAOS_SPIN_DASH) || sGame.dashLeft)
        Game_SpinDash(play, link, input);
    if (Pack_Running(CHAOS_CARDBOARD_BOX))
        Game_Box(play, link, input);
    if (Pack_Running(CHAOS_WILD_ENCOUNTER) || sGame.encounterFlash)
        Game_Encounter(play, link);
    if (Pack_Running(CHAOS_INVASION))
        Game_Dark(play, link);
    if (Pack_Running(CHAOS_HONK))
        Game_Honk(play, link, input);
}

static void Game_PreDraw(PlayState* play)
{
    InterfaceContext* ifc;

    Game_FinishPreDraw(play);
    if (sGame.honkButton && Pack_Running(CHAOS_HONK))
    {
        /* The stolen button grayed out */
        ifc = &play->interfaceCtx;
        if (sGame.honkButton == 1 && ifc->cLeftAlpha > 70)
            ifc->cLeftAlpha = 70;
        if (sGame.honkButton == 2 && ifc->cDownAlpha > 70)
            ifc->cDownAlpha = 70;
        if (sGame.honkButton == 3 && ifc->cRightAlpha > 70)
            ifc->cRightAlpha = 70;
    }
}

static void Game_PostDraw(PlayState* play)
{
    Game_FinishPostDraw();
}

static void Game_DrawBanner(Gfx** dl)
{
    static const struct { const char* text; u32 color; } kBanners[] = {
        [BANNER_INVADED] = { "Dark Link has invaded!", 0xe84040ff },
        [BANNER_DEFEATED] = { "INVADER DEFEATED", 0xffd060ff },
        [BANNER_WON] = { "Dark Link has won. He leaves.", 0xe84040ff },
        [BANNER_LEFT] = { "Dark Link returned to his world", 0xd0d0d0ff },
        [BANNER_HONK] = { "HONK! A cucco took your item!", 0xffffffff },
        [BANNER_CAUGHT] = { "Got it back!", 0x80ff80ff },
        [BANNER_DROPPED] = { "The cucco dropped your item.", 0xffffffff },
    };
    char buf[40];

    if (sGame.banner == BANNER_ENCOUNTER)
    {
        Meme_Copy(buf, "A wild ");
        Meme_Cat(buf, sGame.encounterName);
        Meme_Cat(buf, " appeared!");
        Art_Banner(dl, buf, 0xffffffff, sGame.bannerLeft);
    }
    else if (sGame.banner < ARRAY_COUNT(kBanners) && kBanners[sGame.banner].text)
        Art_Banner(dl, kBanners[sGame.banner].text, kBanners[sGame.banner].color, sGame.bannerLeft);
}

static void Game_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_HONK) && sGame.cuccoSet)
        Game_DrawCucco(play, dl);
    Game_DrawFinish(play, dl);
    if (Pack_Running(CHAOS_SMASH_PERCENT))
        Game_DrawSmash(dl);
    if (sGame.encounterFlash)
        Game_DrawEncounter(dl);
    if (sGame.bannerLeft)
        Game_DrawBanner(dl);
}

static int Game_Splats(void)
{
    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        if (sGame.splats[i].life)
            return 1;
    }
    return 0;
}

static int Game_WantsLink(void)
{
    return sGame.slipLeft || sGame.dashLeft || sGame.rev || (Pack_Running(CHAOS_CARDBOARD_BOX) && sGame.boxed)
        || sGame.finishStep == 2 || (Pack_Running(CHAOS_INVASION) && sGame.darkOn)
        || Pack_Running(CHAOS_BANANA_PEELS) || (Pack_Running(CHAOS_HONK) && sGame.cuccoSet) || sGame.shellStep
        || sGame.billLeft || Game_Splats();
}

/* The shell, the peels, the Bullet Bill, the cucco, the box, FINISH HIM!'s
 * halves and blood, and Dark Link: in the world (chaos_3d.h) */
static void Game_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_INVASION) && sGame.darkOn)
        Game_DrawDark(play);
    K3_Begin(play, 0);
    if (Pack_Running(CHAOS_BANANA_PEELS))
        Game_DrawPeels(play);
    if (Pack_Running(CHAOS_HONK) && sGame.cuccoSet)
        Game_DrawCucco3D(play);
    if (sGame.shellStep)
        Game_DrawShell(play);
    if (sGame.billLeft)
        Game_DrawBill(play);
    if (Pack_Running(CHAOS_CARDBOARD_BOX) && sGame.boxed)
        Game_DrawBox(play);
    Game_DrawFinishWorld(play);
}

static void Game_LinkMatrix(Actor* link, PlayState* play)
{
    if (sGame.slipLeft)
        Matrix_RotateY((f32)sGame.slipLeft * 0.7f, MTXMODE_APPLY);
    if (sGame.dashLeft || sGame.rev)
    {
        /* A ball */
        Matrix_Translate(0.f, 1800.f, 0.f, MTXMODE_APPLY);
        Matrix_RotateX((f32)gChaosState.ticks * (sGame.dashLeft ? 1.1f : 0.25f * sGame.rev), MTXMODE_APPLY);
        Matrix_Scale(0.7f, 0.7f, 0.7f, MTXMODE_APPLY);
        Matrix_Translate(0.f, -1800.f, 0.f, MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_CARDBOARD_BOX) && sGame.boxed)
        Matrix_Scale(0.001f, 0.001f, 0.001f, MTXMODE_APPLY);
    if (sGame.finishStep == 2)
    {
        Matrix_RotateY((f32)sGame.finishTime * 0.9f, MTXMODE_APPLY);
        Meme_LinkLights(play, (sGame.finishTime & 2) ? 0xff4040ff : 0xa01010ff);
    }
}

/*
 * The hooks
 */
static int Game_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_BLUE_SHELL:
        return link && Pack_Standing(link) && !sGame.shellStep;
    case CHAOS_FINISH_HIM:
    case CHAOS_CARDBOARD_BOX:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_HONK:
        for (int i = 1; i <= 3; ++i)
        {
            if (Game_CItem(i) != ITEM_NONE)
                return 1;
        }
        return 0;
    }
    return 1;
}

static void Game_Start(PlayState* play, int effect)
{
    Player* link;
    int n;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_BANANA_PEELS:
        for (int i = 0; i < MAX_PEELS; ++i)
            sGame.peels[i].on = 0;
        sGame.peelWait = 0;
        if (link)
            Game_Scatter(play, link, 7);
        break;
    case CHAOS_BULLET_BILL:
        sGame.billWait = BILL_EVERY - FPS;
        break;
    case CHAOS_KATAMARI:
        sGame.stuckCount = 0;
        break;
    case CHAOS_FINISH_HIM:
        sGame.finishStep = 0;
        break;
    case CHAOS_SMASH_PERCENT:
        sGame.percent = 0;
        sGame.percentShake = 0;
        break;
    case CHAOS_SPIN_DASH:
        sGame.rev = 0;
        sGame.dashLeft = 0;
        break;
    case CHAOS_CARDBOARD_BOX:
        sGame.still = 0;
        sGame.boxed = 0;
        break;
    case CHAOS_WILD_ENCOUNTER:
        sGame.grassSteps = 0;
        sGame.encounterWait = 0;
        break;
    case CHAOS_INVASION:
        if (link)
            Game_DarkStart(play, link);
        break;
    case CHAOS_HONK:
        n = 0;
        for (int i = 1; i <= 3; ++i)
        {
            if (Game_CItem(i) != ITEM_NONE)
                n++;
        }
        sGame.honkButton = 0;
        if (n)
        {
            n = Pack_Rand(n);
            for (int i = 1; i <= 3; ++i)
            {
                if (Game_CItem(i) != ITEM_NONE && n-- == 0)
                    sGame.honkButton = i;
            }
        }
        sGame.cuccoSet = 0;
        sGame.cuccoCry = 0;
        Game_Banner(BANNER_HONK);
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
        break;
    }
}

static void Game_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_KATAMARI:
        Game_Unstick(play);
        break;
    case CHAOS_INVASION:
        if (sGame.darkOn)
            Game_Banner(BANNER_LEFT);
        sGame.darkOn = 0;
        break;
    case CHAOS_HONK:
        if (sGame.honkButton && sGame.banner != BANNER_CAUGHT)
            Game_Banner(BANNER_DROPPED);
        sGame.honkButton = 0;
        break;
    case CHAOS_CARDBOARD_BOX:
        sGame.boxed = 0;
        break;
    case CHAOS_FINISH_HIM:
        if (sGame.finishStep == 1)
            sGame.finishStep = 0;
        break;
    }
}

static int Game_Fire(PlayState* play, Player* link, int effect)
{
    s16 yaw;

    if (effect != CHAOS_BLUE_SHELL)
        return -1;
    if (!Pack_Standing(link) || sGame.shellStep)
        return 0;
    /* From far behind and above */
    yaw = link->actor.shape.rot.y + 0x8000;
    sGame.shellPos = link->actor.world.pos;
    sGame.shellPos.x += Math_SinS(yaw) * 600.f;
    sGame.shellPos.z += Math_CosS(yaw) * 600.f;
    sGame.shellPos.y += 250.f;
    sGame.shellStep = 1;
    return 1;
}

static void Game_NewScene(void)
{
    sGame.shellStep = 0;
    for (int i = 0; i < MAX_PEELS; ++i)
        sGame.peels[i].on = 0;
    sGame.slipLeft = 0;
    sGame.billLeft = 0;
    sGame.stuckCount = 0;
    sGame.finishStep = 0;
    sGame.finishMoved = 0;
    for (int i = 0; i < MAX_SPLATS; ++i)
        sGame.splats[i].life = 0;
    sGame.dashLeft = 0;
    sGame.rev = 0;
    sGame.still = 0;
    sGame.boxed = 0;
    sGame.encounterFlash = 0;
    sGame.cuccoSet = 0;
    if (sGame.darkOn)
        sGame.darkHurtWait = FPS;
}

static int Game_Busy(void)
{
    return sGame.shellStep || sGame.finishStep || sGame.bannerLeft || sGame.billLeft || sGame.encounterFlash;
}

const MemePart kMemeGames = {
    Game_CanPick,
    Game_Start,
    Game_End,
    Game_Fire,
    Game_Update,
    Game_NewScene,
    Game_PreDraw,
    Game_PostDraw,
    Game_DrawHud,
    Game_WantsLink,
    Game_LinkMatrix,
    Game_Busy,
    Game_DrawWorld,
};
