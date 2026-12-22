/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): Link's body.
 * Gigachad, Muscle Link, Puppet Strings, Cucco Head, Anime Run, Sweaty Link
 * and Clown Shoes.
 *
 * Link's limbs are drawn through the Chaos module's limb hook while one of
 * these is on (wantsLink): a limb drawn bigger has its own matrix scaled,
 * the one the game draws it with and keeps for the skin around its joints
 * (Body_Scale), and the scale is taken off again before its children, so
 * the limbs below it, and where his sword and shield hit, stay as they
 * were. (Drawing the limb with a matrix of its own doesn't work: Link's
 * skinned limbs load the game's matrices themselves, so it came out its
 * usual size.) The cucco's head, Gigachad's jaw and the puppet's
 * strings and cross are 3D things in the world (chaos_3d.h): the first two
 * in his head's own frame, kept from its limb hook.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/brawl_local.h"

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
    u8      peck;           /* Frames of its peck, after a cluck */
    /* Puppet Strings */
    Vec3s   jitter[LIMB_MAX];
    /* Anime Run */
    u8      running;
    /* Clown Shoes */
    u16     tripLeft;
    u8      foot;
    /* His head's frame, as last drawn (Cucco Head, Gigachad's jaw) */
    MtxF    head;
    u8      headSet;
    /* Each limb's own scale in this drawing (x 0: none) */
    Vec3f   scaled[LIMB_MAX];
}
sBody;

/* The limb each limb hangs from, whose scale is taken off before it (the hat
 * keeps the head's: it grows with it) */
static const u8 kLimbParent[LIMB_MAX] = {
    0, 0, LIMB_ROOT, LIMB_WAIST,
    LIMB_LOWER, LIMB_R_THIGH, LIMB_R_SHIN,
    LIMB_LOWER, LIMB_L_THIGH, LIMB_L_SHIN,
    LIMB_WAIST, LIMB_UPPER, 0, LIMB_UPPER,
    LIMB_UPPER, LIMB_L_SHOULDER, LIMB_L_FOREARM,
    LIMB_UPPER, LIMB_R_SHOULDER, LIMB_R_FOREARM,
    LIMB_UPPER, LIMB_UPPER,
};

/* Drawn bigger: the limb's matrix itself, then nothing more for the game to do */
static void Body_Scale(int limbIndex, Vec3f* pos, Vec3s* rot, f32 x, f32 y, f32 z)
{
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Scale(x, y, z, MTXMODE_APPLY);
    pos->x = pos->y = pos->z = 0.f;
    rot->x = rot->y = rot->z = 0;
    sBody.scaled[limbIndex].x = x;
    sBody.scaled[limbIndex].y = y;
    sBody.scaled[limbIndex].z = z;
}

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

/* The wooden cross he hangs from, high above him and turned his way, and
 * the strings down to his head, hands and feet */
static void Body_DrawPuppet(PlayState* play, Player* link)
{
    static const u8 kParts[5] = { BP_HEAD, BP_L_HAND, BP_R_HAND, BP_L_FOOT, BP_R_FOOT };
    /* Where each string is tied on the cross (x across, z along his way) */
    static const s8 kTieX[5] = { 0, 30, -30, 14, -14 };
    static const s8 kTieZ[5] = { 10, 0, 0, -22, -22 };
    MtxF cross;
    Vec3f top;
    Vec3f tie;
    s16 yaw;
    s16 tilt;
    f32 c;
    f32 sn;

    yaw = link->actor.shape.rot.y;
    top = link->actor.world.pos;
    top.y += STRING_HEIGHT;
    /* It jerks along with him */
    tilt = (s16)(Math_SinS((s16)(sBody.frames * 0x0c00)) * 0x300);
    K3_Frame(&cross, &top, tilt, yaw, -tilt, 1.f);
    K3_Begin(play, 0);
    K3_Part(K3_CUBE, &cross, 0.f, 0.f, 0.f, 76.f, 4.f, 4.f, 0x8a5a2aff);
    K3_Part(K3_CUBE, &cross, 0.f, 0.f, -8.f, 4.f, 4.f, 52.f, 0x6a4020ff);
    K3_Part(K3_CUBE, &cross, 0.f, 0.f, -22.f, 34.f, 3.5f, 3.5f, 0x7a4c24ff);
    K3_Part(K3_CUBE, &cross, 0.f, 4.f, 0.f, 6.f, 4.f, 6.f, 0x5a3818ff);
    c = Math_CosS(yaw);
    sn = Math_SinS(yaw);
    for (int i = 0; i < 5; ++i)
    {
        tie.x = top.x + kTieX[i] * c + kTieZ[i] * sn;
        tie.y = top.y - 2.f;
        tie.z = top.z - kTieX[i] * sn + kTieZ[i] * c;
        K3_Beam(&tie, &link->bodyPartsPos[kParts[i]], 0.6f, 0xe8e8e0ff);
    }
}

/*
 * Cucco Head: the head of a cucco where his was, and its clucks
 */
static void Body_Cucco(PlayState* play, Player* link)
{
    if (sBody.peck)
        sBody.peck--;
    if (sBody.cluckLeft)
    {
        sBody.cluckLeft--;
        return;
    }
    sBody.cluckLeft = CLUCK_MIN + Pack_Rand(CLUCK_MAX - CLUCK_MIN);
    sBody.peck = 10;
    PlaySound(NA_SE_EV_CHICKEN_CRY_M);
}

/* A cucco's head where his was, feathers down to his neck (in his head's
 * frame, Pack_HeadFrame: +x forward, -y up) */
static void Body_DrawCucco(PlayState* play, const MtxF* h)
{
    s16 peck;

    /* Its beak bobs down when it clucks */
    peck = (sBody.peck & 2) ? 0x900 : 0;
    K3_Begin(play, 0);
    K3_Part(K3_BALL, h, 300.f, -600.f, 0.f, 1280.f, 1280.f, 1160.f, 0xffffffff);
    K3_Part(K3_BALL, h, 180.f, -60.f, 0.f, 1050.f, 640.f, 1000.f, 0xf0f0ecff);
    /* Its comb, three lobes */
    for (int i = 0; i < 3; ++i)
        K3_Part(K3_BALL, h, 560.f - i * 270.f, i == 1 ? -1330.f : -1240.f, 0.f, 330.f, 460.f, 170.f, 0xe02828ff);
    K3_PartR(K3_CONE, h, 1040.f, -560.f, 0.f, 0, 0, (s16)(-0x4000 + peck), 420.f, 560.f, 380.f, 0xf8b828ff);
    for (int e = -1; e <= 1; e += 2)
    {
        /* Its wattles, and its beady eyes */
        K3_Part(K3_BALL, h, 860.f, -230.f, e * 90.f, 200.f, 400.f, 170.f, 0xe02828ff);
        K3_Part(K3_BALL, h, 740.f, -760.f, e * 390.f, 170.f, 210.f, 150.f, 0x14100cff);
        K3_Part(K3_BALL, h, 815.f, -815.f, e * 410.f, 55.f, 60.f, 55.f, 0xffffffff);
    }
}

/* Gigachad: a big square jaw under his nose, its chin out in front with a
 * cleft (in his head's frame, Pack_HeadFrame: +x forward, -y up) */
static void Body_DrawJaw(PlayState* play, const MtxF* h)
{
    K3_Begin(play, 0);
    K3_Part(K3_CUBE, h, 500.f, 55.f, 0.f, 640.f, 230.f, 680.f, 0xf0c8a0ff);
    K3_Part(K3_CUBE, h, 830.f, 90.f, 0.f, 150.f, 190.f, 380.f, 0xf0c8a0ff);
    K3_Part(K3_CUBE, h, 906.f, 95.f, 0.f, 10.f, 130.f, 30.f, 0x9a6048ff);
    K3_Part(K3_CUBE, h, 822.f, -25.f, 0.f, 12.f, 22.f, 230.f, 0x8a4038ff);
    for (int e = -1; e <= 1; e += 2)
        K3_PartR(K3_CUBE, h, 700.f, 90.f, e * 270.f, 0, (s16)(e * 0x1000), 0, 260.f, 170.f, 160.f, 0xe8bc94ff);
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

static void Body_DrawWorld(PlayState* play)
{
    Player* link;
    int head;

    head = sBody.headSet;
    sBody.headSet = 0;
    link = GET_PLAYER(play);
    if (!link || !Body_Visible(link))
        return;
    if (Pack_Running(CHAOS_PUPPET_STRINGS))
        Body_DrawPuppet(play, link);
    if (!head)
        return;
    if (Pack_Running(CHAOS_CUCCO_HEAD))
        Body_DrawCucco(play, &sBody.head);
    else if (Pack_Running(CHAOS_GIGACHAD))
        Body_DrawJaw(play, &sBody.head);
}

static int Body_WantsLink(void)
{
    return Pack_Running(CHAOS_GIGACHAD) || Pack_Running(CHAOS_MUSCLE_LINK) || Pack_Running(CHAOS_PUPPET_STRINGS)
        || Pack_Running(CHAOS_CUCCO_HEAD) || Pack_Running(CHAOS_ANIME_RUN) || Pack_Running(CHAOS_CLOWN_SHOES);
}

static void Body_LinkMatrix(Actor* link, PlayState* play)
{
    for (int i = 0; i < LIMB_MAX; ++i)
        sBody.scaled[i].x = 0.f;
    if (Pack_Running(CHAOS_ANIME_RUN) && sBody.running)
        Matrix_RotateX(ANIME_LEAN, MTXMODE_APPLY);
}

static void Body_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    const Vec3f* up;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;

    /* Where the limb above it was drawn bigger, this one hangs as it was */
    sBody.scaled[limbIndex].x = 0.f;
    up = &sBody.scaled[kLimbParent[limbIndex]];
    if (kLimbParent[limbIndex] && up->x != 0.f)
        Matrix_Scale(1.f / up->x, 1.f / up->y, 1.f / up->z, MTXMODE_APPLY);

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

    /* His head's frame, for what goes on it (Body_DrawWorld) */
    if (limbIndex == LIMB_HEAD && (Pack_Running(CHAOS_CUCCO_HEAD) || Pack_Running(CHAOS_GIGACHAD)) && GET_PLAYER(play))
        sBody.headSet = Pack_HeadFrame(GET_PLAYER(play), &sBody.head, pos, rot);

    /* ...then what is drawn */
    if (Pack_Running(CHAOS_CUCCO_HEAD) && sBody.headSet && (limbIndex == LIMB_HEAD || limbIndex == LIMB_HAT))
    {
        *dList = NULL;
        return;
    }
    switch (limbIndex)
    {
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Body_Scale(limbIndex, pos, rot, 1.15f, 2.2f, 2.2f);
        else if (Pack_Running(CHAOS_GIGACHAD))
            Body_Scale(limbIndex, pos, rot, 1.1f, 2.f, 2.f);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Body_Scale(limbIndex, pos, rot, 1.1f, 1.8f, 1.8f);
        break;
    case LIMB_TORSO:
        if (Pack_Running(CHAOS_MUSCLE_LINK))
            Body_Scale(limbIndex, pos, rot, 1.5f, 1.5f, 1.5f);
        else if (Pack_Running(CHAOS_GIGACHAD))
            Body_Scale(limbIndex, pos, rot, 1.35f, 1.35f, 1.35f);
        break;
    case LIMB_HEAD:
        if (Pack_Running(CHAOS_GIGACHAD))
            Body_Scale(limbIndex, pos, rot, 1.05f, 1.1f, 1.2f);
        break;
    case LIMB_R_FOOT:
    case LIMB_L_FOOT:
        if (Pack_Running(CHAOS_CLOWN_SHOES))
            Body_Scale(limbIndex, pos, rot, 3.2f, 2.2f, 3.2f);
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
    NULL,
    Body_WantsLink,
    Body_LinkMatrix,
    Body_Limb,
    Body_DrawWorld,
};
