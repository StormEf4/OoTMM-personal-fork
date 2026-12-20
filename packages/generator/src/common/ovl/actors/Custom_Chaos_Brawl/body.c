/*
 * Fork: Chaos Mode's effect pack "Brawl" (see brawl_local.h): Link's body.
 * Gigachad, Muscle Link, Puppet Strings, Cucco Head, Anime Run, Sweaty Link
 * and Clown Shoes.
 *
 * Link's limbs are drawn through the Chaos module's limb hook while one of
 * these is on (wantsLink): a limb drawn bigger gets a matrix of its own
 * (Brawl_ScaleLimb), so the limbs below it, and where his sword and shield
 * hit, stay as they were.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"

#define CLUCK_MIN       (3 * FPS)
#define CLUCK_MAX       (6 * FPS)
#define TRIP_MIN        (5 * FPS)
#define TRIP_MAX        (9 * FPS)
#define SWEAT_NEAR      300.f
#define STRING_HEIGHT   220.f
#define ANIME_SPEED     4.f
#define ANIME_LEAN      0.3f

/* Anime Run: arms straight back (the shoulders' rotations; forearms and hands straight) */
static const Vec3s kAnimeShoulder[2] = {
    { (s16)0xf779, (s16)0xf90b, (s16)0xab29 },     /* LIMB_L_SHOULDER */
    { (s16)0x0810, (s16)0x06f5, (s16)0xab29 },     /* LIMB_R_SHOULDER */
};

static struct
{
    u16     frames;         /* Frames since the first of these began */
    /* Cucco Head */
    u16     cluckLeft;
    /* Puppet Strings */
    Vec3s   jitter[LIMB_MAX];
    /* Anime Run */
    u8      running;
    /* Clown Shoes */
    u16     tripLeft;
    u8      foot;
}
sBody;

static int Body_Visible(Player* link)
{
    return !(link->stateFlags1 & P1_FIRST_PERSON) && link->actor.draw != NULL;
}

/* Pending hits on enemies, multiplied */
static void Body_HitHarder(PlayState* play, int times)
{
    u16 damage;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
            continue;
        damage = a->colChkInfo.damage * times;
        a->colChkInfo.damage = (damage > 255) ? 255 : (u8)damage;
    }
}

/*
 * Gigachad: black and white, broad, slow, and he hits twice as hard
 */
static void Body_Gigachad(PlayState* play, Player* link)
{
    Body_HitHarder(play, 2);
    if (gChaosState.ctrl && (sBody.frames & 1))
        Brawl_Hold(&link->actor);
}

/*
 * Muscle Link: his sword hits send enemies flying
 */
static void Body_Muscle(PlayState* play, Player* link)
{
    Actor* a;

    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (a && gPackEv.swordHit[i])
        {
            Brawl_Knock(a, Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos), 260.f);
            Brawl_Quake(play, 3, 6);
        }
    }
}

/*
 * Puppet Strings: he moves in jerks, his limbs twitching
 */
static void Body_Puppet(PlayState* play, Player* link)
{
    if (gChaosState.ctrl && (sBody.frames & 7) < 4)
        Brawl_Hold(&link->actor);
    if (sBody.frames & 3)
        return;
    for (int i = 0; i < LIMB_MAX; ++i)
    {
        sBody.jitter[i].x = (s16)Pack_Rand(0x1000) - 0x800;
        sBody.jitter[i].y = (s16)Pack_Rand(0x1000) - 0x800;
        sBody.jitter[i].z = (s16)Pack_Rand(0x1000) - 0x800;
    }
}

static void Body_DrawPuppet(PlayState* play, Gfx** dl, Player* link)
{
    static const u8 kParts[5] = { BP_HEAD, BP_L_HAND, BP_R_HAND, BP_L_FOOT, BP_R_FOOT };
    static const s8 kBarX[5] = { 0, -1, 1, -1, 1 };
    Vec3f top;
    f32 tx;
    f32 ty;
    f32 tw;
    f32 x;
    f32 y;
    f32 w;
    int half;
    int bx;

    top = link->actor.world.pos;
    top.y += STRING_HEIGHT;
    if (!Pack_Project(play, &top, &tx, &ty, &tw) || tw < 10.f)
        return;
    half = Brawl_Pixels(30.f, tw);
    if (half < 6)
        half = 6;
    if (half > 60)
        half = 60;
    for (int i = 0; i < 5; ++i)
    {
        if (!Pack_Project(play, &link->bodyPartsPos[kParts[i]], &x, &y, &w))
            continue;
        bx = (int)tx + kBarX[i] * (i < 3 ? half : half / 2);
        Brawl_Line(dl, bx, (int)ty, (int)x, (int)y, 1, 0xe8e8e0c0);
    }
    /* The wooden cross he hangs from */
    Brawl_Line(dl, (int)tx - half - 4, (int)ty, (int)tx + half + 4, (int)ty, 4, 0x8a5a2aff);
    Brawl_Line(dl, (int)tx, (int)ty - half / 2, (int)tx, (int)ty + half / 2, 4, 0x6a4020ff);
}

/*
 * Cucco Head: the head of a cucco where his was, and its clucks
 */
static void Body_Cucco(PlayState* play, Player* link)
{
    if (sBody.cluckLeft)
    {
        sBody.cluckLeft--;
        return;
    }
    sBody.cluckLeft = CLUCK_MIN + Pack_Rand(CLUCK_MAX - CLUCK_MIN);
    PlaySound(NA_SE_EV_CHICKEN_CRY_M);
}

static void Body_DrawCucco(PlayState* play, Gfx** dl, Player* link)
{
    Vec3f head;
    f32 x;
    f32 y;
    f32 w;
    s16 rel;
    int r;

    head = link->bodyPartsPos[BP_HEAD];
    head.y += 3.f;
    if (!Pack_Project(play, &head, &x, &y, &w) || w < 10.f)
        return;
    r = Brawl_Pixels(7.f, w);
    if (r < 3)
        r = 3;
    /* He faces right on the screen when his way is to the camera's right */
    rel = link->actor.shape.rot.y - Brawl_CamYaw(play);
    Brawl_Cucco(dl, (int)x, (int)y + r / 2, r, (Math_SinS(rel) < 0.f) ? 1 : -1, 0x000000ff);
}

/*
 * Anime Run: leaning forward, arms back, a little faster
 */
static void Body_Anime(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel = { 0.f, 0.5f, 0.f };

    sBody.running = gChaosState.ctrl && Pack_Standing(link) && Pack_Free(link) && LINK_SPEED(link) > ANIME_SPEED
        && !link->heldActor && !(link->stateFlags1 & (P1_SHIELDING | P1_CARRYING | P1_FIRST_PERSON));
    if (!sBody.running)
        return;
    Brawl_Push(link, LINK_YAW(link), LINK_SPEED(link) * 0.18f);
    if (!(sBody.frames & 3))
    {
        pos = link->bodyPartsPos[(sBody.frames & 4) ? BP_L_FOOT : BP_R_FOOT];
        Pack_Particle(&pos, &vel, PART_SMOKE, 12, 0xd0c0a0a0);
    }
}

/*
 * Sweaty Link
 */
static void Body_Sweat(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;
    s16 yaw;
    int every;

    if (!Body_Visible(link))
        return;
    every = Brawl_NearestEnemy(play, &link->actor.world.pos, SWEAT_NEAR) ? 2 : 6;
    if (sBody.frames % every)
        return;
    pos = link->bodyPartsPos[BP_HEAD];
    pos.y += Pack_RandF(0.f, 6.f);
    yaw = (s16)Pack_Rand(0x10000);
    vel.x = Math_SinS(yaw) * Pack_RandF(1.5f, 2.5f);
    vel.y = Pack_RandF(-1.5f, -0.5f);
    vel.z = Math_CosS(yaw) * Pack_RandF(1.5f, 2.5f);
    Pack_Particle(&pos, &vel, PART_DROP, 12, 0xa0d8ffff);
}

/*
 * Clown Shoes: huge boots, dust at every step, and a trip now and then
 */
static void Body_Clown(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;
    Vec3f text;
    int running;

    running = gChaosState.ctrl && Pack_Standing(link) && LINK_SPEED(link) > 3.f;
    if (!running)
        return;
    if (!(sBody.frames % 5))
    {
        sBody.foot ^= 1;
        pos = link->bodyPartsPos[sBody.foot ? BP_L_FOOT : BP_R_FOOT];
        vel.x = Pack_RandF(-0.5f, 0.5f);
        vel.y = 0.6f;
        vel.z = Pack_RandF(-0.5f, 0.5f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 14, 0xd8c8a8b0);
    }
    if (sBody.tripLeft)
    {
        sBody.tripLeft--;
        return;
    }
    if (!Pack_Free(link))
        return;
    sBody.tripLeft = TRIP_MIN + Pack_Rand(TRIP_MAX - TRIP_MIN);
    text = link->bodyPartsPos[BP_HEAD];
    text.y += 20.f;
    Pack_FloatText(&text, "HONK!", 0xffe040ff, 1);
    PlaySound(SFX_THUD);
    Pack_Trip(play, link);
}

/*
 * The hooks
 */
static int Body_Any(void)
{
    return Pack_Running(CHAOS_GIGACHAD) || Pack_Running(CHAOS_MUSCLE_LINK) || Pack_Running(CHAOS_PUPPET_STRINGS)
        || Pack_Running(CHAOS_CUCCO_HEAD) || Pack_Running(CHAOS_ANIME_RUN) || Pack_Running(CHAOS_SWEATY_LINK)
        || Pack_Running(CHAOS_CLOWN_SHOES);
}

static void Body_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CUCCO_HEAD:
        sBody.cluckLeft = FPS / 2;
        break;
    case CHAOS_PUPPET_STRINGS:
        for (int i = 0; i < LIMB_MAX; ++i)
            sBody.jitter[i].x = sBody.jitter[i].y = sBody.jitter[i].z = 0;
        break;
    case CHAOS_ANIME_RUN:
        sBody.running = 0;
        break;
    case CHAOS_CLOWN_SHOES:
        sBody.tripLeft = TRIP_MIN + Pack_Rand(TRIP_MAX - TRIP_MIN);
        break;
    }
}

static void Body_End(PlayState* play, int effect)
{
    if (effect == CHAOS_ANIME_RUN)
        sBody.running = 0;
}

static void Body_Update(PlayState* play, Player* link)
{
    if (!link || !Body_Any())
        return;
    sBody.frames++;
    if (Pack_Running(CHAOS_GIGACHAD))
        Body_Gigachad(play, link);
    if (Pack_Running(CHAOS_MUSCLE_LINK) && gChaosState.ctrl)
        Body_Muscle(play, link);
    if (Pack_Running(CHAOS_PUPPET_STRINGS))
        Body_Puppet(play, link);
    if (Pack_Running(CHAOS_CUCCO_HEAD) && gChaosState.ctrl)
        Body_Cucco(play, link);
    if (Pack_Running(CHAOS_ANIME_RUN))
        Body_Anime(play, link);
    if (Pack_Running(CHAOS_SWEATY_LINK) && gChaosState.ctrl)
        Body_Sweat(play, link);
    if (Pack_Running(CHAOS_CLOWN_SHOES))
        Body_Clown(play, link);
}

static void Body_PreDraw(PlayState* play)
{
    if (Pack_Running(CHAOS_GIGACHAD))
        Brawl_Mono(255, 255, 255, 255);
}

static void Body_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link || !Body_Visible(link))
        return;
    if (Pack_Running(CHAOS_PUPPET_STRINGS))
        Body_DrawPuppet(play, dl, link);
    if (Pack_Running(CHAOS_CUCCO_HEAD))
        Body_DrawCucco(play, dl, link);
}

static int Body_WantsLink(void)
{
    return Pack_Running(CHAOS_GIGACHAD) || Pack_Running(CHAOS_MUSCLE_LINK) || Pack_Running(CHAOS_PUPPET_STRINGS)
        || Pack_Running(CHAOS_CUCCO_HEAD) || Pack_Running(CHAOS_ANIME_RUN) || Pack_Running(CHAOS_CLOWN_SHOES);
}

static void Body_LinkMatrix(Actor* link, PlayState* play)
{
    if (Pack_Running(CHAOS_ANIME_RUN) && sBody.running)
        Matrix_RotateX(ANIME_LEAN, MTXMODE_APPLY);
}

static void Body_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    /* First the pose... */
    if (Pack_Running(CHAOS_ANIME_RUN) && sBody.running)
    {
        switch (limbIndex)
        {
        case LIMB_L_SHOULDER:
            *rot = kAnimeShoulder[0];
            break;
        case LIMB_R_SHOULDER:
            *rot = kAnimeShoulder[1];
            break;
        case LIMB_L_FOREARM:
        case LIMB_L_HAND:
        case LIMB_R_FOREARM:
        case LIMB_R_HAND:
            rot->x = rot->y = rot->z = 0;
            break;
        }
    }
    if (Pack_Running(CHAOS_PUPPET_STRINGS) && limbIndex != LIMB_ROOT)
    {
        rot->x += sBody.jitter[limbIndex].x;
        rot->y += sBody.jitter[limbIndex].y;
        rot->z += sBody.jitter[limbIndex].z;
    }

    /* ...then what is drawn */
    if (Pack_Running(CHAOS_CUCCO_HEAD) && (limbIndex == LIMB_HEAD || limbIndex == LIMB_HAT))
    {
        *dList = NULL;
        return;
    }
    switch (limbIndex)
    {
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.15f, 2.2f, 2.2f);
        else if (Pack_Running(CHAOS_GIGACHAD))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.1f, 2.f, 2.f);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.1f, 1.8f, 1.8f);
        break;
    case LIMB_TORSO:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.5f, 1.5f, 1.5f);
        else if (Pack_Running(CHAOS_GIGACHAD))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.35f, 1.35f, 1.35f);
        break;
    case LIMB_HEAD:
        if (Pack_Running(CHAOS_GIGACHAD))
            Brawl_ScaleLimb(play, dList, pos, rot, 1.05f, 1.3f, 1.35f);
        break;
    case LIMB_R_FOOT:
    case LIMB_L_FOOT:
        if (Pack_Running(CHAOS_CLOWN_SHOES))
            Brawl_ScaleLimb(play, dList, pos, rot, 2.5f, 2.f, 2.5f);
        break;
    }
}

const BrawlPart kBrawlBody = {
    NULL,
    Body_Start,
    Body_End,
    Body_Update,
    NULL,
    Body_PreDraw,
    Body_DrawHud,
    Body_WantsLink,
    Body_LinkMatrix,
    Body_Limb,
};
