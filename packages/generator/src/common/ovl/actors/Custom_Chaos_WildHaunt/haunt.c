/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h): more
 * of the world around him, less friendly. Poltergeist, Eyes Everywhere, Fault
 * Line, Dust Devils, Lightning Rod, Spotlight Hog and Running Out of Air.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define HAUNTS          5               /* Poltergeist: things in the air at once */
#define HAUNT_RISE      26
#define HAUNT_SPEED     15.f
#define EYES            30
#define EYE_FAR         620.f
#define CRACKS          26              /* Fault Line: pieces of 30 */
#define CRACK_LONG      28.f
#define CRACK_SPEED     5.7f            /* A little slower than he runs */
#define DEVILS          3
#define DEVIL_GRAB      46.f
#define HELD            30              /* Frames he goes round in it */
#define CAUGHT          5               /* Enemies and pots in the air at once */
#define TRAIL           (FPS + 4)       /* Lightning Rod: where he was */
#define STRIKES         3
#define STRIKE_EVERY    15
#define STRIKE_REACH    44.f
#define SPOT            88.f            /* Spotlight Hog */
#define AIR             (13 * FPS)
#define BUBBLES         4
#define SFX_WIND        SFX_LOOP(0x2857)    /* NA_SE_EV_WIND_TRAP */
#define SFX_RUMBLE      SFX_LOOP(0x2898)    /* NA_SE_EV_EARTHQUAKE */

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u8      kind;               /* 0: none, 1: a pot, 2: a crate, 3: a rock */
    u8      age;
    s16     spin;
}
HauntThing;

typedef struct
{
    Vec3f   pos;
    Vec3f   out;                /* The way it faces */
    u8      open;               /* 0: none; up to 12, then it is open */
    u8      closing;
    u8      blink;
}
HauntEye;

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    u8      left;
}
HauntCrack;

typedef struct
{
    Vec3f   pos;
    Vec3f   to;
}
HauntDevil;

typedef struct
{
    Actor*  actor;
    u8      cat;
    u8      devil;
    u8      age;
}
HauntCaught;

typedef struct
{
    Vec3f   pos;
    u8      age;                /* 0: none; the first 8 frames it is only a spark on the ground */
}
HauntStrike;

static struct
{
    u16         frames;
    /* Poltergeist */
    HauntThing  things[HAUNTS];
    u8          thingWait;
    /* Eyes Everywhere */
    HauntEye    eyes[EYES];
    /* Fault Line */
    HauntCrack  cracks[CRACKS];
    u8          crackAt;
    Vec3f       crackHead;
    s16         crackYaw;
    f32         crackGone;      /* How far since the last piece */
    u8          crackWait;
    /* Dust Devils */
    HauntDevil  devils[DEVILS];
    u8          devilsSet;
    u8          inDevil;        /* Frames he is in one still */
    u8          whichDevil;
    u8          devilFree;      /* Frames until one can take him again */
    HauntCaught held[CAUGHT];
    /* Lightning Rod */
    Vec3f       trail[TRAIL];
    u16         trailAt;
    HauntStrike strikes[STRIKES];
    /* Spotlight Hog */
    Vec3f       spot;
    Vec3f       spotTo;
    u8          spotSet;
    u8          shade;          /* Frames outside it */
    /* Running Out of Air */
    u16         air;
    Vec3f       bubbles[BUBBLES];
    u8          bubbleOn[BUBBLES];  /* 0: none; its age, to 255 */
    u8          gasp;
}
sHaunt;

static int Haunt_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Poltergeist
 */
static void Haunt_ThingBreaks(HauntThing* t)
{
    static const u32 kColors[3][2] = { { 0xc87840ff, 0x8c4820ff }, { 0xb08048ff, 0x705028ff }, { 0x908878ff, 0x605850ff } };

    PlaySound(t->kind == 1 ? NA_SE_EV_POT_BROKEN : t->kind == 2 ? NA_SE_EV_WOODBOX_BREAK : NA_SE_EV_ROCK_BROKEN);
    Wild_Shards(&t->pos, 12, 5.f, kColors[t->kind - 1][0], kColors[t->kind - 1][1]);
    t->kind = 0;
}

static void Haunt_Things(PlayState* play, Player* link)
{
    HauntThing* t;
    Vec3f to;
    Vec3f body;
    f32 d;
    int fresh;

    if (!gChaosState.ctrl)
        return;
    if (sHaunt.thingWait)
        sHaunt.thingWait--;
    fresh = !sHaunt.thingWait;
    body = link->bodyPartsPos[BP_WAIST];
    for (int i = 0; i < HAUNTS; ++i)
    {
        t = &sHaunt.things[i];
        if (!t->kind)
        {
            if (!fresh || !Wild_Spot(play, &link->actor.world.pos, 150.f, 320.f, &t->pos))
                continue;
            fresh = 0;
            sHaunt.thingWait = FPS + Pack_Rand(FPS / 2);
            t->kind = 1 + Pack_Rand(3);
            t->age = 0;
            t->spin = (s16)Pack_Rand(0x10000);
            t->pos.y -= 26.f;
            PlaySound(NA_SE_EV_DIG_UP);
            PlaySound(Pack_Rand(2) ? NA_SE_EN_PO_LAUGH : NA_SE_EN_PO_CRY);
            continue;
        }
        t->age++;
        if (t->age <= HAUNT_RISE)
        {
            /* Up, trembling, then it takes aim */
            t->pos.y += t->age < 16 ? 5.4f : Math_SinS((s16)(t->age * 0x5000)) * 1.5f;
            t->spin += 0x200;
            if (t->age < HAUNT_RISE)
                continue;
            to = body;
            d = Wild_Dist(&t->pos, &to);
            if (d < 1.f)
                d = 1.f;
            t->vel.x = (to.x - t->pos.x) * HAUNT_SPEED / d;
            t->vel.y = (to.y - t->pos.y) * HAUNT_SPEED / d;
            t->vel.z = (to.z - t->pos.z) * HAUNT_SPEED / d;
            PlaySound(SFX_SWING);
            continue;
        }
        t->spin += 0xe00;
        to.x = t->pos.x + t->vel.x;
        to.y = t->pos.y + t->vel.y;
        to.z = t->pos.z + t->vel.z;
        t->vel.y -= 0.12f;
        if (t->age > 100 || Brawl_FloorAt(play, &to, 24.f) > to.y - 4.f || Brawl_Blocked(play, &(Vec3f){ t->pos.x, t->pos.y - 20.f, t->pos.z }, &(Vec3f){ to.x, to.y - 20.f, to.z }))
        {
            Haunt_ThingBreaks(t);
            continue;
        }
        t->pos = to;
        d = Wild_Dist(&t->pos, &body);
        /* Out of the air with the sword, or on the shield */
        if (d < 66.f && link->meleeWeaponState)
        {
            Brawl_HitMark(play, HITMARK_WHITE, &t->pos);
            Haunt_ThingBreaks(t);
            continue;
        }
        if (d > 30.f)
            continue;
        if (link->stateFlags1 & P1_SHIELDING)
            PlaySound(NA_SE_IT_SHIELD_BOUND);
        else if (link->invincibilityTimer == 0)
        {
            Pack_Hurt(play, link, HALF_HEART, 0);
            PlaySound(NA_SE_PL_BODY_HIT);
        }
        Haunt_ThingBreaks(t);
    }
}

static void Haunt_DrawThings(PlayState* play)
{
    HauntThing* t;
    MtxF f;

    for (int i = 0; i < HAUNTS; ++i)
    {
        t = &sHaunt.things[i];
        if (!t->kind)
            continue;
        K3_Begin(play, 1);
        K3_Halo(&t->pos, 86.f, 0xa060ff50);
        K3_Begin(play, 0);
        K3_Frame(&f, &t->pos, t->age > HAUNT_RISE ? t->spin : (s16)(Math_SinS(t->spin * 3) * 0x600), t->spin, 0, 1.f);
        if (t->kind == 1)
            K3_ModelR(K3M_CLAY_POT, &f, 0.f, -14.f, 0.f, 0, 0, 0, 0.95f, 0.95f, 0.95f, 0);
        else if (t->kind == 2)
            K3_ModelR(K3M_CRATE, &f, 0.f, -13.f, 0.f, 0, 0, 0, 2.6f, 2.6f, 2.6f, 0);
        else
            K3_ModelR(K3M_BOULDER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.3f, 1.3f, 1.3f, 0);
    }
}

/*
 * Eyes Everywhere
 */
/* A place on a wall or the floor for one, from somewhere in the air near him */
static int Haunt_EyeSpot(PlayState* play, Player* link, HauntEye* e)
{
    CollisionPoly* poly;
    Vec3f from;
    Vec3f to;
    Vec3f hit;
    s32 bgId;
    s16 yaw;
    f32 pitch;

    from = link->actor.world.pos;
    from.y += 60.f;
    yaw = (s16)Pack_Rand(0x10000);
    /* Mostly level (walls), some down (the floor) */
    pitch = Pack_Rand(3) ? Pack_RandF(-0.12f, 0.4f) : Pack_RandF(-1.f, -0.2f);
    to = Wild_Ahead(&from, yaw, EYE_FAR - 40.f, pitch * (EYE_FAR - 40.f));
    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, 1, 1, 1, 1, &bgId) || !poly)
        return 0;
    if (Wild_Dist(&hit, &from) < 70.f)
        return 0;
    for (int i = 0; i < EYES; ++i)
    {
        if (sHaunt.eyes[i].open && Wild_Dist(&sHaunt.eyes[i].pos, &hit) < 46.f)
            return 0;
    }
    e->out.x = poly->normal.x / 32767.f;
    e->out.y = poly->normal.y / 32767.f;
    e->out.z = poly->normal.z / 32767.f;
    e->pos.x = hit.x + e->out.x * 1.5f;
    e->pos.y = hit.y + e->out.y * 1.5f;
    e->pos.z = hit.z + e->out.z * 1.5f;
    return 1;
}

static void Haunt_Eyes(PlayState* play, Player* link)
{
    HauntEye* e;
    int tries;

    tries = 3;
    for (int i = 0; i < EYES; ++i)
    {
        e = &sHaunt.eyes[i];
        if (!e->open)
        {
            if (!gChaosState.ctrl || !tries)
                continue;
            tries--;
            if (!Haunt_EyeSpot(play, link, e))
                continue;
            e->open = 1;
            e->closing = 0;
            e->blink = Pack_Rand(120);
            if (Pack_Rand(5) == 0)
                PlaySound(SFX_SKIP);
            continue;
        }
        if (e->closing)
        {
            e->open--;
            continue;
        }
        if (e->open < 12)
            e->open++;
        if (++e->blink > 150)
            e->blink = 0;
        if (Wild_Dist(&e->pos, &link->actor.world.pos) > EYE_FAR + 60.f || Wild_Dist(&e->pos, &link->actor.world.pos) < 34.f)
            e->closing = 1;
    }
}

static void Haunt_DrawEyes(PlayState* play, Player* link)
{
    HauntEye* e;
    MtxF f;
    Vec3f to;
    Vec3f side;
    f32 d;
    f32 k;
    f32 x;
    f32 y;
    f32 size;
    s16 yaw;

    K3_Begin(play, 0);
    for (int i = 0; i < EYES; ++i)
    {
        e = &sHaunt.eyes[i];
        if (!e->open || Brawl_Outside(play, &e->pos, 40.f))
            continue;
        yaw = Wild_Way(e->out.x, e->out.z);
        if (e->out.x * e->out.x + e->out.z * e->out.z < 0.05f)
            yaw = Wild_Yaw(&e->pos, &link->actor.world.pos) + 0x8000;     /* On the floor: upright for him */
        d = sqrtf(e->out.x * e->out.x + e->out.z * e->out.z);
        k = e->open / 12.f;
        if (e->blink > 144)
            k *= 0.25f;
        size = 0.8f + (i & 3) * 0.22f;
        K3_Frame(&f, &e->pos, Wild_Way(-e->out.y, d), yaw, 0, size);
        K3_ModelR(K3M_WALL_EYE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, k, 1.f, 0);
        if (k < 0.5f)
            continue;
        /* The iris goes where he is, as far as the lids let it */
        to = link->actor.focus.pos;
        to.x -= e->pos.x;
        to.y -= e->pos.y;
        to.z -= e->pos.z;
        d = sqrtf(to.x * to.x + to.y * to.y + to.z * to.z);
        if (d < 1.f)
            continue;
        side.x = Math_CosS(yaw);
        side.y = 0.f;
        side.z = -Math_SinS(yaw);
        x = (to.x * side.x + to.z * side.z) / d;
        /* up = out x side */
        y = ((e->out.y * side.z) * to.x + (e->out.z * side.x - e->out.x * side.z) * to.y + (-e->out.y * side.x) * to.z) / d;
        K3_ModelR(K3M_EYE_IRIS, &f, x * 7.4f, y * 3.4f, 5.4f - fabsf(x) * 1.6f, (s16)(-y * 0x1400), (s16)(x * 0x1c00), 0, 1.1f, 1.1f, 1.1f, 0);
    }
}

/*
 * Fault Line
 */
static void Haunt_CrackPiece(PlayState* play, const Vec3f* at, s16 yaw)
{
    HauntCrack* c;

    c = &sHaunt.cracks[sHaunt.crackAt];
    sHaunt.crackAt = (sHaunt.crackAt + 1) % CRACKS;
    c->pos = *at;
    c->yaw = yaw;
    c->left = 90;
    Pack_Burst(at, PART_SMOKE, 2, 3.f, 0xc0b0a0c0);
    PlaySound(NA_SE_EV_ROCK_BROKEN);
}

static void Haunt_Fault(PlayState* play, Player* link)
{
    Vec3f to;
    f32 d;
    f32 y;

    for (int i = 0; i < CRACKS; ++i)
    {
        if (sHaunt.cracks[i].left)
            sHaunt.cracks[i].left--;
    }
    if (!gChaosState.ctrl)
        return;
    if (sHaunt.crackWait)
    {
        if (--sHaunt.crackWait || !Wild_Spot(play, &link->actor.world.pos, 280.f, 460.f, &sHaunt.crackHead))
        {
            if (!sHaunt.crackWait)
                sHaunt.crackWait = 5;
            return;
        }
        sHaunt.crackYaw = Wild_Yaw(&sHaunt.crackHead, &link->actor.world.pos);
        sHaunt.crackGone = 0.f;
        PlaySound(SFX_EXPLOSION);
        Brawl_Quake(play, 5, 12);
        Haunt_CrackPiece(play, &sHaunt.crackHead, sHaunt.crackYaw);
        return;
    }
    PlaySound(SFX_RUMBLE);
    if (sHaunt.frames % 8 == 0)
        Brawl_Quake(play, 1, 8);
    Math_ScaledStepToS(&sHaunt.crackYaw, Wild_Yaw(&sHaunt.crackHead, &link->actor.world.pos), 0x240);
    to = Wild_Ahead(&sHaunt.crackHead, sHaunt.crackYaw, CRACK_SPEED, 0.f);
    y = Brawl_FloorAt(play, &to, 60.f);
    if (y < sHaunt.crackHead.y - 70.f || Brawl_Blocked(play, &sHaunt.crackHead, &to))
    {
        /* No ground left there: it comes from somewhere else */
        sHaunt.crackWait = FPS;
        return;
    }
    to.y = y;
    sHaunt.crackHead = to;
    sHaunt.crackGone += CRACK_SPEED;
    if (sHaunt.crackGone >= CRACK_LONG)
    {
        sHaunt.crackGone -= CRACK_LONG;
        Haunt_CrackPiece(play, &to, sHaunt.crackYaw + (s16)Pack_RandF(-0x500, 0x500));
    }
    d = Wild_DistXZ(&to, &link->actor.world.pos);
    if (d > 1000.f)
        sHaunt.crackWait = FPS;
    if (d > 26.f || !gPackEv.ground || fabsf(link->actor.world.pos.y - y) > 30.f)
        return;
    /* Up he goes, on a jet of it */
    sHaunt.crackWait = 3 * FPS;
    Pack_Hurt(play, link, ONE_HEART, 0);
    ChaosBase_Fling(sHaunt.crackYaw, 5.f, 16);
    link->actor.velocity.y = 21.f;
    ChaosBase_SafeFall();
    Pack_Voice(link, VOICE_FALL);
    PlaySound(SFX_EXPLOSION);
    PlaySound(SFX_IGNITE);
    Brawl_Quake(play, 10, 14);
    for (int i = 0; i < 5; ++i)
    {
        to = link->actor.world.pos;
        to.y += i * 22.f;
        Pack_Burst(&to, PART_FLAME, 8, 4.f + i, i & 1 ? 0xffd040ff : 0xff6018ff);
    }
}

static void Haunt_DrawFault(PlayState* play)
{
    HauntCrack* c;
    MtxF f;
    f32 k;

    for (int xlu = 0; xlu < 2; ++xlu)
    {
        K3_Begin(play, xlu);
        for (int i = 0; i < CRACKS; ++i)
        {
            c = &sHaunt.cracks[i];
            if (!c->left || Brawl_Outside(play, &c->pos, 50.f))
                continue;
            /* Torn open, then closed again */
            k = c->left > 84 ? (91 - c->left) / 7.f : c->left < 20 ? c->left / 20.f : 1.f;
            K3_Frame(&f, &c->pos, 0, c->yaw, 0, 1.f);
            if (!xlu)
            {
                K3_ModelR(K3M_CRACK, &f, 0.f, (k - 1.f) * 5.f, 0.f, 0, 0, 0, 0.5f + 0.5f * k, k, 1.f, 0);
                K3_ModelR(K3M_CRACK_GLOW, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, 1.f, 1.f, (sHaunt.frames + i * 3) & 4 ? 0xff7018ff : 0xf05810ff);
            }
            else if (i & 1)
                K3_Halo(&c->pos, 66.f * k, 0xff601050);
        }
    }
}

/*
 * Dust Devils
 */
static void Haunt_Throw(PlayState* play, HauntCaught* h)
{
    Actor* a;

    a = h->actor;
    h->actor = NULL;
    if (h->cat == ACTORCAT_ENEMY)
    {
        Brawl_Knock(a, (s16)Pack_Rand(0x10000), 160.f);
        a->velocity.y = 6.f;
    }
    Wild_Hit(play, a);
}

static void Haunt_Devils(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    HauntDevil* v;
    HauntCaught* h;
    HauntCaught* free;
    Vec3f to;
    f32 y;
    s16 a;
    int known;

    if (!sHaunt.devilsSet)
    {
        for (int i = 0; i < DEVILS; ++i)
        {
            v = &sHaunt.devils[i];
            v->pos = v->to = Wild_Ahead(&link->actor.world.pos, (s16)(i * 0x5555 + 0x2000), 240.f, 0.f);
            if (Wild_Spot(play, &link->actor.world.pos, 180.f, 420.f, &to))
                v->pos = v->to = to;
        }
        memset(sHaunt.held, 0, sizeof(sHaunt.held));
        sHaunt.inDevil = 0;
        sHaunt.devilsSet = 1;
    }
    if (!gChaosState.ctrl)
        return;
    if (sHaunt.devilFree)
        sHaunt.devilFree--;
    known = 0;
    for (int i = 0; i < DEVILS; ++i)
    {
        v = &sHaunt.devils[i];
        if (Wild_DistXZ(&v->pos, &v->to) < 20.f || Pack_Rand(90) == 0)
        {
            /* Anywhere, now and then where he is */
            if (Pack_Rand(3) == 0)
                v->to = link->actor.world.pos;
            else if (!Wild_Spot(play, &link->actor.world.pos, 60.f, 450.f, &v->to))
                v->to = link->actor.world.pos;
        }
        a = Wild_Yaw(&v->pos, &v->to) + (s16)(Math_SinS((s16)(sHaunt.frames * 0x300 + i * 0x5555)) * 0x2000);
        to = Wild_Ahead(&v->pos, a, 5.f, 0.f);
        y = Brawl_FloorAt(play, &to, 90.f);
        if (y > v->pos.y - 140.f && !Brawl_Blocked(play, &v->pos, &to))
        {
            v->pos.x = to.x;
            v->pos.z = to.z;
            v->pos.y += Wild_Clamp(y - v->pos.y, -7.f, 7.f);
        }
        else
            v->to = v->pos;
        if (Wild_DistXZ(&v->pos, &link->actor.world.pos) < 350.f)
            known = 1;
        if (sHaunt.frames % 5 == i)
        {
            to = Wild_Ahead(&v->pos, (s16)Pack_Rand(0x10000), 16.f, 4.f);
            Pack_Burst(&to, PART_SMOKE, 1, 4.f, 0xc8b898b0);
        }
        /* What it picks up */
        for (int c = 0; c < 2; ++c)
        {
            EACH_ACTOR(e, play, kCats[c])
            {
                if (!e->draw || (c ? !Wild_IsPot(e) || e == link->heldActor : !Pack_LiveEnemy(e)) || Wild_DistXZ(&e->world.pos, &v->pos) > DEVIL_GRAB || fabsf(e->world.pos.y - v->pos.y) > 60.f)
                    continue;
                free = NULL;
                for (int k = 0; k < CAUGHT; ++k)
                {
                    h = &sHaunt.held[k];
                    if (h->actor == e)
                    {
                        free = NULL;
                        break;
                    }
                    if (!h->actor && !free)
                        free = h;
                }
                if (!free)
                    continue;
                free->actor = e;
                free->cat = kCats[c];
                free->devil = i;
                free->age = 0;
                PlaySound(NA_SE_EN_AWA_BOUND);
                break;
            }
        }
        if (!sHaunt.inDevil && !sHaunt.devilFree && Wild_DistXZ(&v->pos, &link->actor.world.pos) < DEVIL_GRAB - 8.f && fabsf(link->actor.world.pos.y - v->pos.y) < 90.f && Pack_Free(link))
        {
            sHaunt.inDevil = HELD;
            sHaunt.whichDevil = i;
            Pack_Voice(link, VOICE_FALL);
            PlaySound(SFX_SWING);
        }
    }
    if (known)
        PlaySound(SFX_WIND);
    for (int k = 0; k < CAUGHT; ++k)
    {
        h = &sHaunt.held[k];
        if (!h->actor)
            continue;
        if (!Brawl_ActorOk(play, h->actor, h->cat))
        {
            h->actor = NULL;
            continue;
        }
        v = &sHaunt.devils[h->devil];
        if (++h->age > HELD + 10)
        {
            Haunt_Throw(play, h);
            continue;
        }
        a = (s16)(h->age * 0x1700 + k * 0x3000);
        h->actor->world.pos = Wild_Ahead(&v->pos, a, 14.f + h->age * 0.7f, h->age * 2.4f);
        h->actor->velocity.y = 0.f;
        h->actor->shape.rot.y = a + 0x4000;
        Brawl_Hold(h->actor);
    }
    if (!sHaunt.inDevil)
        return;
    /* Round and round, up, and out */
    v = &sHaunt.devils[sHaunt.whichDevil];
    sHaunt.inDevil--;
    a = (s16)(sHaunt.inDevil * -0x1a00);
    y = (HELD - sHaunt.inDevil) * 3.1f;
    to = Wild_Ahead(&v->pos, a, 12.f + y * 0.24f, y);
    if (!Brawl_Blocked(play, &link->actor.world.pos, &to))
        link->actor.world.pos = to;
    link->actor.velocity.y = 0.f;
    LINK_SPEED(link) = 0.f;
    Brawl_Turn(link, a + 0x4000);
    Brawl_BlockInput(Wild_Input(play));
    ChaosBase_SafeFall();
    if (sHaunt.inDevil)
        return;
    sHaunt.devilFree = 3 * FPS;
    ChaosBase_Fling(a + 0x4000, 14.f, 14);
    link->actor.velocity.y = 8.f;
    PlaySound(SFX_SWING);
    Pack_Voice(link, VOICE_DAMAGE);
}

static void Haunt_DrawDevils(PlayState* play)
{
    MtxF f;
    f32 k;

    K3_Begin(play, 1);
    for (int i = 0; i < DEVILS; ++i)
    {
        if (Brawl_Outside(play, &sHaunt.devils[i].pos, 140.f))
            continue;
        k = 1.f + 0.08f * Math_SinS((s16)(sHaunt.frames * 0x900 + i * 0x4000));
        /* Two, one in the other, turning at their own speed */
        K3_Frame(&f, &sHaunt.devils[i].pos, 0, (s16)(sHaunt.frames * -0x1900), 0, 0.95f);
        K3_ModelR(K3M_TWISTER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.7f, k, 0.7f, 0xe0d4b8a0);
        K3_Frame(&f, &sHaunt.devils[i].pos, 0, (s16)(sHaunt.frames * -0x1100 + 0x4000), 0, 1.05f);
        K3_ModelR(K3M_TWISTER, &f, 0.f, 0.f, 0.f, 0, 0, 0, k, 1.f, k, 0xc8b89078);
    }
}

/*
 * Lightning Rod
 */
static void Haunt_Rod(PlayState* play, Player* link)
{
    HauntStrike* s;
    HauntStrike* free;
    Vec3f pos;

    free = NULL;
    for (int i = 0; i < STRIKES; ++i)
    {
        s = &sHaunt.strikes[i];
        if (!s->age)
        {
            free = s;
            continue;
        }
        if (++s->age > 18)
        {
            s->age = 0;
            continue;
        }
        if (s->age != 8)
            continue;
        PlaySound(NA_SE_EV_LIGHTNING);
        ChaosBase_Flash(2);
        Brawl_Quake(play, 4, 6);
        Pack_Burst(&s->pos, PART_STAR, 12, 6.f, 0xc0e0ffff);
        Pack_Burst(&s->pos, PART_SMOKE, 5, 3.f, 0x808080c0);
        if (Wild_Dist(&s->pos, &link->actor.world.pos) < STRIKE_REACH && link->invincibilityTimer == 0)
            Pack_Hurt(play, link, ONE_HEART, 1);
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a) && Wild_Dist(&a->world.pos, &s->pos) < STRIKE_REACH + 8.f)
                Wild_Hit(play, a);
        }
    }
    if (!gChaosState.ctrl)
        return;
    sHaunt.trail[sHaunt.trailAt % TRAIL] = link->actor.world.pos;
    sHaunt.trailAt++;
    if (sHaunt.trailAt <= TRAIL || sHaunt.trailAt % STRIKE_EVERY || !free)
        return;
    /* Where he was a second before it lands (its spark shows for the last 8 frames of it) */
    pos = sHaunt.trail[(sHaunt.trailAt - (FPS - 8)) % TRAIL];
    pos.y = Brawl_FloorAt(play, &pos, 40.f);
    if (pos.y < link->actor.world.pos.y - 500.f)
        pos.y = link->actor.world.pos.y;
    free->pos = pos;
    free->age = 1;
}

static void Haunt_DrawRod(PlayState* play)
{
    HauntStrike* s;
    Vec3f a;
    Vec3f b;
    f32 out;
    u32 h;

    K3_Begin(play, 1);
    for (int i = 0; i < STRIKES; ++i)
    {
        s = &sHaunt.strikes[i];
        if (!s->age)
            continue;
        if (s->age < 8)
        {
            /* The hair on the ground stands up */
            K3_Halo(&s->pos, 30.f + s->age * 6.f, 0x90c0ff70);
            K3_Glow(1);
            for (int k = 0; k < 3; ++k)
            {
                a = Wild_Ahead(&s->pos, (s16)(k * 0x5555 + sHaunt.frames * 0x1300), 16.f, 2.f);
                b = Wild_Ahead(&s->pos, (s16)(k * 0x5555 + sHaunt.frames * 0x1300 + 0x1800), 9.f, 12.f + Pack_RandF(0.f, 10.f));
                K3_Beam(&a, &b, 1.2f, 0xc0e0ffff);
            }
            continue;
        }
        if (s->age > 13)
            continue;
        K3_Halo(&s->pos, 190.f, 0xa0c8ff90);
        K3_Glow(1);
        a = s->pos;
        h = Wild_Hash(i, sHaunt.frames / 2, 5);
        for (int k = 0; k < 9; ++k)
        {
            out = k == 8 ? 0.f : 1.f;
            b.x = s->pos.x + (((h >> k) & 31) - 15.f) * 2.6f * out;
            b.y = s->pos.y + (k + 1) * 78.f;
            b.z = s->pos.z + (((h >> (k + 5)) & 31) - 15.f) * 2.6f * out;
            K3_Beam(&a, &b, 11.f, 0x70a8ff70);
            K3_Beam(&a, &b, 4.f, 0xf0f8ffff);
            if (k % 3 == 1)
            {
                /* A branch */
                Vec3f c = { b.x + (((h >> (k + 2)) & 31) - 15.f) * 5.f, b.y - 40.f, b.z + (((h >> (k + 7)) & 31) - 15.f) * 5.f };
                K3_Beam(&b, &c, 2.6f, 0xc0dcffd0);
            }
            a = b;
        }
    }
}

/*
 * Spotlight Hog
 */
static void Haunt_Spot(PlayState* play, Player* link)
{
    Vec3f to;
    f32 y;
    s16 health;

    if (!sHaunt.spotSet)
    {
        sHaunt.spot = sHaunt.spotTo = link->actor.world.pos;
        sHaunt.spotSet = 1;
        sHaunt.shade = 0;
    }
    if (!gChaosState.ctrl)
        return;
    if (Wild_DistXZ(&sHaunt.spot, &link->actor.world.pos) > 900.f)
    {
        sHaunt.spotSet = 0;
        return;
    }
    if (Wild_DistXZ(&sHaunt.spot, &sHaunt.spotTo) < 12.f)
    {
        if (!Wild_Spot(play, &sHaunt.spot, 90.f, 330.f, &sHaunt.spotTo))
            sHaunt.spotTo = sHaunt.spot;
    }
    else
    {
        to = Wild_Ahead(&sHaunt.spot, Wild_Yaw(&sHaunt.spot, &sHaunt.spotTo), 3.8f, 0.f);
        y = Brawl_FloorAt(play, &to, 70.f);
        if (y > sHaunt.spot.y - 90.f && !Brawl_Blocked(play, &sHaunt.spot, &to))
        {
            sHaunt.spot.x = to.x;
            sHaunt.spot.z = to.z;
            sHaunt.spot.y += Wild_Clamp(y - sHaunt.spot.y, -6.f, 6.f);
        }
        else
            sHaunt.spotTo = sHaunt.spot;
    }
    if (Wild_DistXZ(&sHaunt.spot, &link->actor.world.pos) < SPOT)
    {
        sHaunt.shade = 0;
        return;
    }
    if (++sHaunt.shade < FPS)
        return;
    sHaunt.shade = 0;
    health = gSave.info.playerData.health - ONE_HEART;
    Pack_SetHealth(health < QUARTER_HEART ? QUARTER_HEART : health);
    PlaySound(NA_SE_PL_DAMAGE);
    Pack_Voice(link, VOICE_DAMAGE);
    to = link->actor.focus.pos;
    to.y += 20.f;
    Pack_FloatText(&to, "BOO!", 0xff8080ff, 1);
    Pack_Burst(&link->actor.focus.pos, PART_HEART, 4, 3.f, 0xff4060ff);
}

static void Haunt_DrawSpot(PlayState* play)
{
    MtxF f;
    Vec3f lamp;
    Vec3f pos;

    pos = sHaunt.spot;
    pos.y += 1.5f;
    Pack_SignAt(&pos, SIGN_LIGHT, SPOT * 2.1f, (s16)(sHaunt.frames * 0x80), 0xfff0c0ff, 0xfff8dcb0);
    /* The cone, and the lamp it comes from */
    lamp = Wild_Ahead(&sHaunt.spot, Brawl_CamYaw(play) + 0x7000, 120.f, 420.f);
    K3_Begin(play, 1);
    K3_Halo(&lamp, 130.f, 0xfff4c890);
    K3_Frame(&f, &sHaunt.spot, (s16)(0x4000 + Math_Vec3f_Pitch(&sHaunt.spot, &lamp)), Wild_Yaw(&sHaunt.spot, &lamp), 0, 1.f);
    K3_ModelR(K3M_LIGHT_CONE, &f, 0.f, 0.f, 0.f, 0, 0, 0, SPOT * 0.02f, Wild_Dist(&sHaunt.spot, &lamp) * 0.01f, SPOT * 0.02f, 0xfff4c830);
}

static void Haunt_DrawShade(PlayState* play, Gfx** dl)
{
    Vec3f edge;
    f32 x;
    f32 y;
    f32 x2;
    f32 y2;
    f32 w;
    f32 r;

    if (!Pack_Project(play, &sHaunt.spot, &x, &y, &w))
    {
        Art_Fill(dl, 0, 0, 320, 240, 0x04041478);
        return;
    }
    edge = Wild_Ahead(&sHaunt.spot, Brawl_CamYaw(play) + 0x4000, SPOT, 0.f);
    r = 60.f;
    if (Pack_Project(play, &edge, &x2, &y2, &w))
        r = fabsf(x2 - x);
    r = Wild_Clamp(r, 14.f, 260.f);
    Art_Spot(dl, x, y - r * 0.1f, r * 1.12f, r * 0.8f, 0x04041478);
}

/*
 * Running Out of Air
 */
static void Haunt_Air(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 health;

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < BUBBLES; ++i)
    {
        if (!sHaunt.bubbleOn[i])
        {
            if (Pack_Rand(FPS) || !Wild_Spot(play, &link->actor.world.pos, 170.f, 480.f, &sHaunt.bubbles[i]))
                continue;
            sHaunt.bubbleOn[i] = 1;
            continue;
        }
        if (sHaunt.bubbleOn[i] < 255)
            sHaunt.bubbleOn[i]++;
        pos = sHaunt.bubbles[i];
        pos.y += 26.f;
        if (Wild_DistXZ(&pos, &link->actor.world.pos) > 800.f)
        {
            sHaunt.bubbleOn[i] = 0;
            continue;
        }
        if (Wild_DistXZ(&pos, &link->actor.world.pos) > 34.f || fabsf(pos.y - 26.f - link->actor.world.pos.y) > 70.f)
            continue;
        sHaunt.bubbleOn[i] = 0;
        sHaunt.air = AIR;
        PlaySound(NA_SE_EN_AWA_BREAK);
        PlaySound(SFX_HEAL);
        Pack_Burst(&pos, PART_BUBBLE, 14, 4.f, 0xc0f0ffff);
        Pack_FloatText(&pos, "Aah!", 0xc0f0ffff, 1);
    }
    if (sHaunt.air)
    {
        sHaunt.air--;
        if (sHaunt.air < 4 * FPS && sHaunt.air % FPS == 0)
            PlaySound(SFX_TICK);
        /* Little ones out of his mouth */
        if (sHaunt.frames % 24 == 0)
        {
            pos.x = pos.z = 0.f;
            pos.y = 1.6f;
            Pack_Particle(&link->actor.focus.pos, &pos, PART_BUBBLE, 20, 0xc0f0ffc0);
        }
        return;
    }
    if (++sHaunt.gasp < FPS)
        return;
    sHaunt.gasp = 0;
    health = gSave.info.playerData.health - HALF_HEART;
    Pack_SetHealth(health < QUARTER_HEART ? QUARTER_HEART : health);
    Pack_Voice(link, VOICE_GROAN);
    PlaySound(NA_SE_PL_DAMAGE);
    Pack_Burst(&link->actor.focus.pos, PART_BUBBLE, 6, 3.f, 0x90b0d0ff);
}

static void Haunt_DrawAir(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 k;

    K3_Begin(play, 1);
    for (int i = 0; i < BUBBLES; ++i)
    {
        if (!sHaunt.bubbleOn[i])
            continue;
        k = sHaunt.bubbleOn[i] < 12 ? sHaunt.bubbleOn[i] / 12.f : 1.f;
        pos = sHaunt.bubbles[i];
        pos.y += 28.f + 4.f * Math_SinS((s16)(sHaunt.frames * 0x500 + i * 0x3000));
        K3_Halo(&pos, 74.f * k, 0x80d8ff50);
        K3_Frame(&f, &pos, 0, Brawl_CamYaw(play) + 0x8000, 0, k);
        K3_ModelR(K3M_AIR_BUBBLE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + 0.06f * Math_SinS((s16)(sHaunt.frames * 0xb00)), 1.f - 0.06f * Math_SinS((s16)(sHaunt.frames * 0xb00)), 1.f, 0xb0e8ff70);
    }
}

static void Haunt_DrawMeter(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 k;

    pos = link->actor.focus.pos;
    pos.y += 26.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    k = (f32)sHaunt.air / AIR;
    Art_Bar(dl, (int)x - 30, (int)y - 8, 60, 8, k, k > 0.33f ? 0x60c8ffff : (sHaunt.frames & 4) ? 0xff4040ff : 0xffb0a0ff);
    Art_Circle(dl, x - 36.f, y - 4.f, 6.f, 0xb0e8ffd0);
    Art_Circle(dl, x - 38.f, y - 6.f, 2.f, 0xffffffff);
}

/*
 * The hooks
 */
static void Haunt_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_POLTERGEIST:
        memset(sHaunt.things, 0, sizeof(sHaunt.things));
        sHaunt.thingWait = FPS / 2;
        break;
    case CHAOS_EYES_EVERYWHERE:
        memset(sHaunt.eyes, 0, sizeof(sHaunt.eyes));
        break;
    case CHAOS_FAULT_LINE:
        memset(sHaunt.cracks, 0, sizeof(sHaunt.cracks));
        sHaunt.crackWait = FPS;
        break;
    case CHAOS_DUST_DEVILS:
        sHaunt.devilsSet = 0;
        sHaunt.devilFree = FPS;
        break;
    case CHAOS_LIGHTNING_ROD:
        memset(sHaunt.strikes, 0, sizeof(sHaunt.strikes));
        sHaunt.trailAt = 0;
        break;
    case CHAOS_SPOTLIGHT_HOG:
        sHaunt.spotSet = 0;
        break;
    case CHAOS_RUNNING_OUT_OF_AIR:
        sHaunt.air = AIR;
        sHaunt.gasp = 0;
        memset(sHaunt.bubbleOn, 0, sizeof(sHaunt.bubbleOn));
        break;
    }
}

static void Haunt_End(PlayState* play, int effect)
{
    if (effect == CHAOS_DUST_DEVILS)
        sHaunt.inDevil = 0;
}

static void Haunt_NewScene(void)
{
    memset(sHaunt.things, 0, sizeof(sHaunt.things));
    memset(sHaunt.eyes, 0, sizeof(sHaunt.eyes));
    memset(sHaunt.cracks, 0, sizeof(sHaunt.cracks));
    memset(sHaunt.held, 0, sizeof(sHaunt.held));
    memset(sHaunt.strikes, 0, sizeof(sHaunt.strikes));
    memset(sHaunt.bubbleOn, 0, sizeof(sHaunt.bubbleOn));
    sHaunt.crackWait = 2 * FPS;
    sHaunt.devilsSet = sHaunt.inDevil = sHaunt.spotSet = 0;
    sHaunt.trailAt = 0;
}

static void Haunt_Update(PlayState* play, Player* link)
{
    sHaunt.frames++;
    if (Haunt_On(CHAOS_POLTERGEIST))
        Haunt_Things(play, link);
    if (Haunt_On(CHAOS_EYES_EVERYWHERE))
        Haunt_Eyes(play, link);
    if (Haunt_On(CHAOS_FAULT_LINE))
        Haunt_Fault(play, link);
    if (Haunt_On(CHAOS_DUST_DEVILS))
        Haunt_Devils(play, link);
    if (Haunt_On(CHAOS_LIGHTNING_ROD))
        Haunt_Rod(play, link);
    if (Haunt_On(CHAOS_SPOTLIGHT_HOG))
        Haunt_Spot(play, link);
    if (Haunt_On(CHAOS_RUNNING_OUT_OF_AIR))
        Haunt_Air(play, link);
}

static void Haunt_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Haunt_On(CHAOS_POLTERGEIST))
        Haunt_DrawThings(play);
    if (Haunt_On(CHAOS_EYES_EVERYWHERE))
        Haunt_DrawEyes(play, link);
    if (Haunt_On(CHAOS_FAULT_LINE))
        Haunt_DrawFault(play);
    if (Haunt_On(CHAOS_DUST_DEVILS) && sHaunt.devilsSet)
        Haunt_DrawDevils(play);
    if (Haunt_On(CHAOS_LIGHTNING_ROD))
        Haunt_DrawRod(play);
    if (Haunt_On(CHAOS_SPOTLIGHT_HOG) && sHaunt.spotSet)
        Haunt_DrawSpot(play);
    if (Haunt_On(CHAOS_RUNNING_OUT_OF_AIR))
        Haunt_DrawAir(play);
}

static void Haunt_DrawUnder(PlayState* play, Gfx** dl)
{
    if (Haunt_On(CHAOS_SPOTLIGHT_HOG) && sHaunt.spotSet)
        Haunt_DrawShade(play, dl);
}

static void Haunt_DrawHud(PlayState* play, Gfx** dl)
{
    if (Haunt_On(CHAOS_RUNNING_OUT_OF_AIR) && GET_PLAYER(play))
        Haunt_DrawMeter(play, GET_PLAYER(play), dl);
}

const ChaosPart kWildHaunt = {
    .start      = Haunt_Start,
    .end        = Haunt_End,
    .update     = Haunt_Update,
    .newScene   = Haunt_NewScene,
    .drawWorld  = Haunt_DrawWorld,
    .drawUnder  = Haunt_DrawUnder,
    .drawHud    = Haunt_DrawHud,
};
