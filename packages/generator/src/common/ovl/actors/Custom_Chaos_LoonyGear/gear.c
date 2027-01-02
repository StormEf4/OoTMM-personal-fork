/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * Link's sword, bombs and shield. Vacuum Cleaner, Egg Bombs, Power Chord,
 * Reactive Shield, Get Over Here and Gravity Gun.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_taken.h"
#include "../Custom_Chaos/chaos_gear.h"

/* Vacuum Cleaner */
#define BAG             6
#define SUCK_REACH      260.f
#define BURST_FRAMES    (FPS * 5 / 4)
/* Egg Bombs */
#define EGGS            4
#define CHICKS          8
#define HATCH_FRAMES    (FPS * 3 / 2)
#define CHICK_FUSE      (5 * FPS)
/* Power Chord */
#define CHORD_REACH     210.f
#define CHORD_WAIT      13
#define THROWS          6
/* Reactive Shield */
#define BOOM_WAIT       (FPS * 3 / 4)
/* Get Over Here */
enum { SPEAR_HELD, SPEAR_OUT, SPEAR_BACK, SPEAR_DRAG, SPEAR_PULL };
#define SPEAR_REACH     400.f
#define SPEAR_SPEED     30.f
#define UPPER_FRAMES    12
/* Gravity Gun */
#define GRAB_REACH      380.f
#define SHOT_SPEED      27.f
#define SHOT_FRAMES     26
#define HELD            6               /* Things it has moved, to be put back when it is over */

static struct
{
    u16         frames;
    MtxF        hand;
    MtxF        chest;
    u8          handSet;
    u8          chestSet;
    /* Vacuum Cleaner */
    LoonyTaken  bag[BAG];
    u8          suck;
    u8          full;                   /* Things in it, its own drops too */
    u8          burst;
    /* Egg Bombs */
    struct
    {
        Actor*  actor;
        u8      age;
        u8      seen;
    }
    eggs[EGGS];
    WildSwaps   swaps;
    struct
    {
        ZanyWalker  w;
        u8          on;
        u8          fuse;
        u8          kicked;
        f32         up;
        f32         rise;
        s16         way;
    }
    chicks[CHICKS];
    /* Power Chord */
    u8          chord;                  /* Frames since it was struck, counted down */
    u8          riff;
    WildGlide   slide;
    /* Reactive Shield */
    u8          boom;
    WildGlide   back;
    /* Get Over Here */
    u8          spear;
    u8          spearLeft;
    Vec3f       tip;
    s16         spearYaw;
    Actor*      caught;
    u8          upper;
    /* Gravity Gun */
    LoonyTaken  held[HELD];
    s8          grip;                   /* Which of them it holds, -1: none */
    s8          shot;                   /* ...and which flies */
    u8          shotLeft;
    s16         shotYaw;
    f32         shotRise;
    f32         grabbed;                /* How near it is: 0 where it was, 1 at the muzzle */
    Vec3f       grabFrom;
    u8          click;
}
sGear;

static int Gear_On(int effect)
{
    return Pack_Running(effect);
}

/* What he has in his left hand instead of the sword */
static int Gear_InHand(void)
{
    return Gear_On(CHAOS_VACUUM_CLEANER) || Gear_On(CHAOS_POWER_CHORD) || Gear_On(CHAOS_GET_OVER_HERE) || Gear_On(CHAOS_GRAVITY_GUN);
}

/* His B, taken from him: 1: pressed now */
static int Gear_B(PlayState* play, Player* link)
{
    Input* input;
    int pressed;

    input = Wild_Input(play);
    pressed = (input->press.button & B_BUTTON) && Pack_Free(link) && !(link->stateFlags1 & P1_FIRST_PERSON);
    Pack_Release(input, B_BUTTON);
    return pressed;
}

/* Where his left hand is, and a place ahead of him at its height */
static Vec3f Gear_Muzzle(Player* link, f32 ahead)
{
    return Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, ahead, GROWN ? 38.f : 25.f);
}

static int Gear_Ahead(Player* link, const Vec3f* at, f32 reach, f32 wide)
{
    f32 d;

    d = Pack_Dist(&link->actor.world.pos, at);
    return d < reach && (d < 30.f || Math_CosS((s16)(Wild_Yaw(&link->actor.world.pos, at) - link->actor.shape.rot.y)) > wide);
}

/* Off he goes, away from something */
static void Gear_Recoil(Player* link, WildGlide* v, s16 yaw, f32 speed)
{
    v->x = Math_SinS(yaw) * speed;
    v->z = Math_CosS(yaw) * speed;
    LINK_SPEED(link) = 0.f;
}

/*
 * Vacuum Cleaner
 */
static void Gear_BagOpen(PlayState* play, Player* link, int bang)
{
    Vec3f at;
    int n;

    n = 0;
    for (int i = 0; i < BAG; ++i)
    {
        LoonyTaken* t = &sGear.bag[i];

        if (!Taken_Ok(play, t))
        {
            t->actor = NULL;
            continue;
        }
        if (!bang)
        {
            Taken_Back(play, t);
            continue;
        }
        /* All around him, wherever there's ground */
        at = Pack_Ahead(&link->actor.world.pos, (s16)(n++ * 0x2aab), 75.f, 0.f);
        at.y = Pack_FloorAt(play, &at, 60.f);
        if (at.y < link->actor.world.pos.y - 60.f || Pack_Blocked(play, &link->actor.world.pos, &at))
            at = link->actor.world.pos;
        t->actor->world.pos = at;
        Pack_Burst(&at, PART_SMOKE, 3, 3.f, 0xb0a898c0);
        Taken_Free(play, t);
    }
}

static void Gear_Vacuum(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP, ACTORCAT_MISC };
    Input* input;
    Vec3f mouth;
    f32 d;
    f32 speed;
    int i;

    sGear.suck = 0;
    Taken_Keep(play, sGear.bag, BAG);
    if (!gChaosState.ctrl)
        return;
    input = Wild_Input(play);
    if (sGear.burst)
    {
        Pack_Release(input, B_BUTTON);
        sGear.burst--;
        if (sGear.frames % 3 == 0)
            Pack_Tone(NA_SE_EN_AWA_BOUND, 9 - sGear.burst / 3);
        if (sGear.burst)
            return;
        Gear_BagOpen(play, link, 1);
        sGear.full = 0;
        Pack_Blast(play, &link->bodyPartsPos[BP_WAIST]);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 20, 8.f, 0xb0a898d0);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 14, 7.f, 0xc8c0b0ff);
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        ChaosBase_Fling(link->actor.shape.rot.y, 11.f, 9);
        Zany_Launch(link, 7.f);
        Pack_Note(play, "KABOOF!", 0xffc060ff);
        Pack_Voice(link, VOICE_FALL);
        return;
    }
    sGear.suck = (input->cur.button & B_BUTTON) && Pack_Free(link) && !(link->stateFlags1 & P1_FIRST_PERSON);
    Pack_Release(input, B_BUTTON);
    if (!sGear.suck)
        return;
    if (sGear.frames % 5 == 0)
        PlaySound(SFX_LOOP(NA_SE_EV_WIND_TRAP));
    mouth = Gear_Muzzle(link, 32.f);
    if (sGear.frames & 1)
    {
        /* Dust on its way in */
        Vec3f far = Pack_Ahead(&mouth, (s16)(link->actor.shape.rot.y + Pack_Rand(0x2000) - 0x1000), 90.f, Pack_RandF(-18.f, 26.f));
        Vec3f vel = { (mouth.x - far.x) / 9.f, (mouth.y - far.y) / 9.f, (mouth.z - far.z) / 9.f };

        Pack_Particle(&far, &vel, PART_SMOKE, 9, 0xe0d8c890);
    }
    for (int c = 0; c < 3; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) || Wild_Middle(a) > 28.f : c == 1 ? !Taken_Loose(link, a, LOOSE_SMALL) : a->id != ACTOR_EN_ITEM00 || !a->update || !a->draw)
                continue;
            if (Taken_Is(sGear.bag, BAG, a) || !Gear_Ahead(link, &a->world.pos, SUCK_REACH, 0.8f))
                continue;
            d = Pack_Dist(&a->world.pos, &mouth);
            if (d < 26.f)
            {
                i = Taken_Add(sGear.bag, BAG, a);
                if (i < 0)
                    continue;
                sGear.bag[i].away = 1;
                PlaySound(SFX_POP);
                Pack_Tone(NA_SE_EN_AWA_BOUND, sGear.full * 2 - 4);
                if (++sGear.full < BAG)
                    return;
                sGear.burst = BURST_FRAMES;
                sGear.suck = 0;
                Pack_Note(play, "It's full!", 0xff9060ff);
                Pack_Voice(link, VOICE_SURPRISE);
                return;
            }
            /* The nearer, the faster */
            speed = Wild_Clamp(2400.f / (d + 60.f), 5.f, 20.f);
            if (c == 0)
                Brawl_Hold(a);
            a->world.pos.x += (mouth.x - a->world.pos.x) / d * speed;
            a->world.pos.y += (mouth.y - a->world.pos.y) / d * speed * (d < 90.f ? 1.f : 0.3f);
            a->world.pos.z += (mouth.z - a->world.pos.z) / d * speed;
            a->shape.rot.y += 0xc00;
            if (c)
                a->freezeTimer = 2;
        }
    }
}

static void Gear_DrawVacuum(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f back;
    Vec3f hand;
    Vec3f mid;
    f32 k;
    f32 swell;

    k = THICK;
    back = link->bodyPartsPos[BP_WAIST];
    back.y += 4.f * k;
    swell = 1.f + 0.11f * sGear.full + (sGear.burst ? 0.12f * Math_SinS((s16)(sGear.burst * 0x3000)) + 0.4f * (1.f - (f32)sGear.burst / BURST_FRAMES) : sGear.suck ? Pack_RandF(-0.02f, 0.02f) : 0.f);
    K3_Begin(play, 0);
    K3_Frame(&f, &back, 0, link->actor.shape.rot.y, 0, k);
    K3_ModelR(K3M_VACUUM, &f, 0.f, 0.f, 0.f, 0, 0, 0, swell, 1.f + (swell - 1.f) * 0.4f, swell, sGear.burst & 2 ? 0xff6040ff : 0x4878d8ff);
    /* The hose around his side, and the pipe in his hand */
    hand = link->bodyPartsPos[BP_L_HAND];
    back = Pack_Ahead(&back, link->actor.shape.rot.y, -9.f * k, 8.f * k);
    mid = Pack_Ahead(&back, (s16)(link->actor.shape.rot.y + 0x4000), 15.f * k, -2.f * k);
    K3_Beam(&back, &mid, 3.f * k, 0x303038ff);
    K3_Beam(&mid, &hand, 3.f * k, 0x303038ff);
    if (sGear.handSet)
        K3_ModelR(K3M_VAC_NOZZLE, &sGear.hand, 300.f * k, 300.f * k, 0.f, 0, 0, 0, 100.f * k, 100.f * k, 100.f * k, 0);
}

/*
 * Egg Bombs
 */
static void Gear_Hatch(PlayState* play, const Vec3f* at)
{
    int n;

    n = 0;
    for (int i = 0; i < CHICKS && n < 2; ++i)
    {
        if (sGear.chicks[i].on)
            continue;
        memset(&sGear.chicks[i], 0, sizeof(sGear.chicks[i]));
        sGear.chicks[i].on = 1;
        sGear.chicks[i].fuse = CHICK_FUSE + n * 14;
        sGear.chicks[i].w.pos = *at;
        sGear.chicks[i].w.yaw = (s16)Pack_Rand(0x10000);
        sGear.chicks[i].way = sGear.chicks[i].w.yaw;
        sGear.chicks[i].kicked = 8;
        sGear.chicks[i].up = 1.f;
        sGear.chicks[i].rise = 6.f;
        n++;
    }
    Pack_Burst(at, PART_CONFETTI, 12, 5.f, 0xfff4d8ff);
    Zany_SoundAt(play, at, NA_SE_EV_POT_BROKEN);
    Pack_Tone(SFX_POP, 10);
}

static void Gear_Eggs(PlayState* play, Player* link)
{
    Vec3f mid;
    Vec3f to;
    f32 floor;
    int at;

    for (int i = 0; i < EGGS; ++i)
        sGear.eggs[i].seen = 0;
    EACH_ACTOR(a, play, ACTORCAT_EXPLOSIVE)
    {
        if (a->id != ACTOR_EN_BOM || a->params != 0 || !a->update || BOMB_TIMER(a) < 3)
            continue;
        at = -1;
        for (int i = 0; i < EGGS; ++i)
        {
            if (sGear.eggs[i].actor == a)
            {
                at = i;
                break;
            }
            if (!sGear.eggs[i].actor)
                at = i;
        }
        if (at < 0)
            continue;
        if (sGear.eggs[at].actor != a)
        {
            sGear.eggs[at].actor = a;
            sGear.eggs[at].age = 0;
        }
        sGear.eggs[at].seen = 1;
        BOMB_TIMER(a) = 60;
        if (++sGear.eggs[at].age < HATCH_FRAMES)
            continue;
        to = a->world.pos;
        if (link->heldActor == a)
        {
            /* In his hands: it still has to be let go of by the game */
            if (Pack_Free(link))
                Brawl_Press(Wild_Input(play), A_BUTTON);
            if (sGear.eggs[at].age < HATCH_FRAMES + FPS)
                continue;
            BOMB_TIMER(a) = 2;
            sGear.eggs[at].actor = NULL;
            continue;
        }
        Gear_Hatch(play, &to);
        Actor_Kill(a);
        sGear.eggs[at].actor = NULL;
        sGear.eggs[at].seen = 0;
        break;
    }
    for (int i = 0; i < EGGS; ++i)
    {
        if (!sGear.eggs[i].seen)
            sGear.eggs[i].actor = NULL;
    }
    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < CHICKS; ++i)
    {
        __typeof__(sGear.chicks[0])* c = &sGear.chicks[i];

        if (!c->on)
            continue;
        c->fuse--;
        mid = c->w.pos;
        mid.y += 6.f + c->up;
        if (c->fuse % (c->fuse < FPS ? 3 : 8) == 0)
            Pack_Tone(SFX_TICK, c->fuse < FPS ? 7 : 2);
        if (sGear.frames % 11 == i)
            Pack_Tone(SFX_POP, 12);
        if (c->fuse == 0)
        {
            c->on = 0;
            Pack_Explode(play, &mid);
            continue;
        }
        if (!c->kicked && link->meleeWeaponState && Pack_Dist(&mid, &link->bodyPartsPos[BP_L_HAND]) < 44.f)
        {
            /* Batted away */
            c->kicked = FPS;
            c->rise = 9.f;
            c->up = 1.f;
            c->way = Wild_Yaw(&link->actor.world.pos, &c->w.pos);
            if (c->fuse > FPS)
                c->fuse = FPS;
            PlaySound(SFX_STRIKE);
        }
        if (c->up > 0.f)
        {
            c->rise -= 1.1f;
            c->up += c->rise;
            if (c->up < 0.f)
                c->up = c->rise = 0.f;
        }
        if (c->kicked)
        {
            c->kicked--;
            to = Pack_Ahead(&c->w.pos, c->way, c->fuse <= FPS ? 10.f : 3.f, 0.f);
            floor = Pack_FloorAt(play, &to, 50.f);
            if (floor > c->w.pos.y - 200.f && !Pack_Blocked(play, &c->w.pos, &to))
            {
                to.y = floor;
                c->w.pos = to;
            }
            continue;
        }
        /* Mama! */
        Zany_Walk(play, &c->w, &link->actor.world.pos, Pack_DistXZ(&c->w.pos, &link->actor.world.pos) < 20.f ? 0.f : 6.8f, 0x1000);
    }
}

static void Gear_DrawEggs(PlayState* play)
{
    MtxF f;
    Vec3f at;
    f32 k;
    s16 shake;

    K3_Begin(play, 0);
    for (int i = 0; i < EGGS; ++i)
    {
        const Actor* a = sGear.eggs[i].actor;

        if (!a)
            continue;
        /* It rocks, more and more */
        k = Wild_Clamp((f32)sGear.eggs[i].age / HATCH_FRAMES, 0.f, 1.f);
        shake = (s16)(Math_SinS((s16)(sGear.frames * 0x2400)) * 0x1400 * k * k);
        at = a->world.pos;
        at.y += 9.f;
        K3_Frame(&f, &at, shake / 2, a->shape.rot.y, shake, 1.f + 0.08f * k);
        K3_Model(K3M_BOMB_EGG, &f, k > 0.7f && (sGear.frames & 2) ? 0xff9070ff : 0xfff0d0ff);
    }
    for (int i = 0; i < CHICKS; ++i)
    {
        const __typeof__(sGear.chicks[0])* c = &sGear.chicks[i];

        if (!c->on)
            continue;
        at = c->w.pos;
        at.y += c->up + (c->w.speed > 0.f ? 2.f * fabsf(Math_SinS((s16)(c->w.step * 2))) : 0.f);
        k = c->fuse < FPS ? 1.f + 0.25f * (c->fuse & 1) : 1.f;
        K3_Frame(&f, &at, c->kicked ? (s16)(c->kicked * 0x1800) : 0, c->w.yaw, (s16)(Math_SinS(c->w.step) * 0x700), 1.25f * k);
        K3_Model(K3M_CHICK, &f, 0);
    }
}

/*
 * Power Chord
 */
static void Gear_Chord(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP };
    static const s8 kRiff[] = { 0, 3, 5, 0, 7, 5, 3, -2 };
    Vec3f front;
    Vec3f to;
    s16 yaw;
    int tone;

    Wild_Glide(link, &sGear.slide, 0.88f, 0.5f);
    if (!gChaosState.ctrl)
        return;
    if (sGear.chord)
        sGear.chord--;
    tone = kRiff[(sGear.riff + 7) % 8];
    /* Root, fifth and octave, a frame after each other */
    if (sGear.chord == CHORD_WAIT - 1)
        Pack_Tone(SFX_CURSOR, tone - 5);
    else if (sGear.chord == CHORD_WAIT - 2)
        Pack_Tone(SFX_CURSOR, tone + 2);
    else if (sGear.chord == CHORD_WAIT - 3)
        Pack_Tone(SFX_CURSOR, tone + 5 > 12 ? 12 : tone + 5);
    if (!Gear_B(play, link) || sGear.chord)
        return;
    sGear.chord = CHORD_WAIT;
    sGear.riff = (sGear.riff + 1) % 8;
    yaw = link->actor.shape.rot.y;
    front = Gear_Muzzle(link, 40.f);
    PlaySound(NA_SE_IT_HAMMER_HIT);
    Pack_Tone(SFX_CURSOR, kRiff[(sGear.riff + 7) % 8] - 12);
    Pack_Burst(&front, PART_STAR, 5, 7.f, kPackColors[Pack_Rand(8)]);
    Pack_Quake(play, 3, 6);
    Gear_Recoil(link, &sGear.slide, (s16)(yaw + 0x8000), 11.f);
    for (int c = 0; c < 3; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) : c == 1 ? !Pack_Person(a) : !Wild_IsPot(a))
                continue;
            if (!Gear_Ahead(link, &a->world.pos, CHORD_REACH, 0.55f))
                continue;
            if (c == 1)
            {
                to = Pack_Ahead(&a->world.pos, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 40.f, 0.f);
                Pack_StepToward(play, a, &to, 26.f);
                continue;
            }
            Wild_Hit(play, a);
            if (c == 0)
                Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 170.f);
        }
    }
}

static void Gear_DrawChord(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    Vec3f arc[9];
    f32 r;
    int age;

    K3_Begin(play, 0);
    if (sGear.chestSet && Wild_Visible(link))
        Loony_OnChest(K3M_GUITAR, &sGear.chest, 130.f, 620.f, -2200.f, 0.9f, 0.9f, 0.9f, 0);
    if (!sGear.chord)
        return;
    /* What he plays, seen: three bows of sound going out in front of him */
    age = CHORD_WAIT - sGear.chord;
    K3_Begin(play, 1);
    for (int i = 0; i < 3; ++i)
    {
        r = 40.f + age * 17.f - i * 26.f;
        if (r < 30.f)
            continue;
        for (int k = 0; k < 9; ++k)
            arc[k] = Pack_Ahead(&link->actor.world.pos, (s16)(link->actor.shape.rot.y + (k - 4) * 0x780), r, 24.f + 9.f * Math_SinS((s16)(k * 0x4000 + sGear.frames * 0x2000)));
        K3_Ribbon(arc, 9, 16.f, 16.f, (i == 0 ? 0xff406000 : i == 1 ? 0xffc04000 : 0x60c0ff00) | (u32)(0xf0 * (1.f - (f32)age / (CHORD_WAIT + 1))));
    }
    at = Gear_Muzzle(link, 20.f);
    K3_Halo(&at, 90.f - 4.f * age, 0xff80a090);
    /* Notes ride on them, hopping and turning */
    K3_Begin(play, 0);
    for (int i = 0; i < 5; ++i)
    {
        at = Pack_Ahead(&link->actor.world.pos, (s16)(link->actor.shape.rot.y + (i - 2) * 0xc00), 34.f + age * (13.f + (i & 1) * 3.f), 24.f + fabsf(Math_SinS((s16)(age * 0x1500 + i * 0x3000))) * 16.f);
        r = Wild_Clamp(age < 4 ? age / 4.f : (CHORD_WAIT - age) / 5.f, 0.f, 1.f) * 1.5f;
        K3_Frame(&f, &at, 0, (s16)(sGear.frames * 0x900 + i * 0x3300), (s16)(Math_SinS((s16)(age * 0x1500 + i * 0x3000)) * 0xc00), r);
        K3_Model((i + sGear.riff) & 1 ? K3M_MUSIC_NOTE : K3M_MUSIC_NOTES, &f, kPackColors[(sGear.riff + i * 3) % 8]);
    }
}

/*
 * Reactive Shield
 */
static void Gear_Shield(PlayState* play, Player* link)
{
    Vec3f front;
    s16 yaw;
    int hit;

    Wild_Glide(link, &sGear.back, 0.86f, 0.5f);
    if (sGear.boom)
        sGear.boom--;
    if (!gChaosState.ctrl || sGear.boom || !(link->stateFlags1 & P1_SHIELDING))
        return;
    /* A blow it stopped, or somebody right at it */
    hit = (link->shieldQuad.base.acFlags & AC_BOUNCED) != 0;
#if defined(GAME_MM)
    hit |= (link->shieldCylinder.base.acFlags & AC_BOUNCED) != 0;
#endif
    yaw = link->actor.shape.rot.y;
    front = Gear_Muzzle(link, 22.f);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!hit && Pack_LiveEnemy(a) && Gear_Ahead(link, &a->world.pos, 52.f, 0.4f))
            hit = 1;
    }
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (!hit && Wild_IsPot(a) && Gear_Ahead(link, &a->world.pos, 40.f, 0.6f))
            hit = 1;
    }
    if (!hit)
        return;
    sGear.boom = BOOM_WAIT;
    Pack_Blast(play, &front);
    Pack_Burst(&front, PART_FLAME, 10, 7.f, 0xffa030ff);
    Pack_Burst(&front, PART_CONFETTI, 10, 8.f, 0x606878ff);
    Pack_Note(play, "KA-BLAM!", 0xffb040ff);
    Pack_Voice(link, VOICE_FALL);
    Pack_Quake(play, 6, 10);
    Gear_Recoil(link, &sGear.back, (s16)(yaw + 0x8000), 19.f);
    Zany_Launch(link, 6.f);
    Wild_Safe(link);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !Gear_Ahead(link, &a->world.pos, 150.f, 0.f))
            continue;
        Wild_Hit(play, a);
        Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 200.f);
    }
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (Wild_IsPot(a) && Gear_Ahead(link, &a->world.pos, 90.f, 0.f))
            Wild_Hit(play, a);
    }
}

/* Slabs of explosive all over its front, a light on each */
static void Gear_DrawSlabs(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f at;
    f32 k;
    int lit;

    if (!(link->stateFlags1 & P1_SHIELDING) || (link->stateFlags1 & P1_FIRST_PERSON) || sGear.boom > BOOM_WAIT / 3)
        return;
    k = THICK;
    at = Pack_Ahead(&link->bodyPartsPos[BP_R_HAND], link->actor.shape.rot.y, 5.f * k, 2.f * k);
    lit = sGear.frames / 5 % 2;
    K3_Begin(play, 0);
    K3_Frame(&f, &at, 0, link->actor.shape.rot.y, 0, k);
    for (int i = 0; i < 6; ++i)
    {
        K3_Part(K3_CUBE, &f, (i % 2 ? 4.2f : -4.2f), (i / 2 - 1) * 6.f, 0.f, 7.4f, 5.2f, 3.f, 0x68704cff);
        K3_Part(K3_CUBE, &f, (i % 2 ? 4.2f : -4.2f), (i / 2 - 1) * 6.f, 1.2f, 7.6f, 1.2f, 1.4f, 0x282820ff);
        K3_Part(K3_BALL, &f, (i % 2 ? 6.6f : -6.6f), (i / 2 - 1) * 6.f + 1.6f, 1.6f, 1.6f, 1.6f, 1.6f, lit ^ (i & 1) ? 0xff3020ff : 0x601008ff);
    }
}

/*
 * Get Over Here
 */
static void Gear_Spear(PlayState* play, Player* link)
{
    Vec3f hand;
    Vec3f to;
    f32 d;

    hand = Gear_Muzzle(link, 14.f);
    if (sGear.upper)
        sGear.upper--;
    if (!gChaosState.ctrl || !Pack_Free(link))
    {
        sGear.spear = SPEAR_HELD;
        sGear.caught = NULL;
        return;
    }
    if (Gear_B(play, link) && sGear.spear == SPEAR_HELD && !sGear.upper)
    {
        sGear.spear = SPEAR_OUT;
        sGear.spearLeft = 40;
        sGear.spearYaw = link->actor.shape.rot.y;
        sGear.tip = hand;
        sGear.caught = NULL;
        PlaySound(NA_SE_IT_SWORD_SWING_HARD);
        Pack_Voice(link, VOICE_LINK);
    }
    if (sGear.spear == SPEAR_HELD)
        return;
    if (sGear.caught && !Pack_EnemyOk(play, sGear.caught))
    {
        sGear.caught = NULL;
        sGear.spear = SPEAR_BACK;
    }
    /* He stands there and holds on */
    if (sGear.spear != SPEAR_PULL)
        LINK_SPEED(link) *= 0.5f;
    PlaySound(SFX_LOOP(NA_SE_IT_HOOKSHOT_CHAIN));
    switch (sGear.spear)
    {
    case SPEAR_OUT:
        to = Pack_Ahead(&sGear.tip, sGear.spearYaw, SPEAR_SPEED, 0.f);
        d = Pack_DistXZ(&hand, &to);
        if (d > SPEAR_REACH || !--sGear.spearLeft || Pack_Blocked(play, &sGear.tip, &to))
        {
            sGear.spear = SPEAR_BACK;
            PlaySound(NA_SE_IT_HOOKSHOT_REFLECT);
            break;
        }
        sGear.tip = to;
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            Vec3f mid;

            if (!Pack_LiveEnemy(a))
                continue;
            mid = Pack_Ahead(&a->world.pos, 0, 0.f, Wild_Middle(a));
            if (Pack_DistXZ(&mid, &to) > 32.f || fabsf(mid.y - to.y) > 55.f)
                continue;
            sGear.caught = a;
            sGear.spear = Wild_Middle(a) > 33.f ? SPEAR_PULL : SPEAR_DRAG;
            sGear.spearLeft = 40;
            PlaySound(NA_SE_IT_HOOKSHOT_STICK_OBJ);
            Pack_Burst(&mid, PART_STAR, 5, 4.f, 0xffe060ff);
            Pack_Note(play, sGear.spear == SPEAR_DRAG ? "GET OVER HERE!" : "GETTING OVER THERE!", 0xffd040ff);
            Pack_Voice(link, VOICE_SURPRISE);
            break;
        }
        break;
    case SPEAR_BACK:
        d = Pack_Dist(&sGear.tip, &hand);
        if (d < SPEAR_SPEED)
        {
            sGear.spear = SPEAR_HELD;
            break;
        }
        sGear.tip.x += (hand.x - sGear.tip.x) / d * SPEAR_SPEED;
        sGear.tip.y += (hand.y - sGear.tip.y) / d * SPEAR_SPEED;
        sGear.tip.z += (hand.z - sGear.tip.z) / d * SPEAR_SPEED;
        break;
    case SPEAR_DRAG:
        /* In it comes, and up it goes */
        Brawl_Hold(sGear.caught);
        Pack_StepToward(play, sGear.caught, &link->actor.world.pos, 19.f);
        sGear.tip = Pack_Ahead(&sGear.caught->world.pos, 0, 0.f, Wild_Middle(sGear.caught));
        d = Pack_DistXZ(&sGear.caught->world.pos, &link->actor.world.pos);
        Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &sGear.caught->world.pos));
        if (d > 48.f && --sGear.spearLeft)
            break;
        sGear.upper = UPPER_FRAMES;
        sGear.spear = SPEAR_HELD;
        Zany_Launch(link, 6.f);
        Wild_Hit(play, sGear.caught);
        Brawl_Knock(sGear.caught, link->actor.shape.rot.y, 150.f);
        sGear.caught->velocity.y = 11.f;
        Pack_Burst(&sGear.tip, PART_STAR, 12, 7.f, 0xffd040ff);
        PlaySound(SFX_HAMMER);
        PlaySound(SFX_EXPLOSION);
        Pack_Voice(link, VOICE_LINK);
        Pack_Quake(play, 5, 8);
        sGear.caught = NULL;
        break;
    case SPEAR_PULL:
        /* Too big: it's him who comes */
        sGear.tip = Pack_Ahead(&sGear.caught->world.pos, 0, 0.f, Wild_Middle(sGear.caught));
        d = Pack_DistXZ(&sGear.caught->world.pos, &link->actor.world.pos);
        Brawl_BlockInput(Wild_Input(play));
        Pack_Hold();
        LINK_SPEED(link) = 0.f;
        ChaosBase_SafeFall();
        Brawl_Turn(link, Wild_Yaw(&link->actor.world.pos, &sGear.caught->world.pos));
        Brawl_Push(link, link->actor.shape.rot.y, 18.f);
        if (link->actor.world.pos.y < sGear.caught->world.pos.y + 14.f)
            link->actor.velocity.y = 3.f;
        if (d > 58.f && --sGear.spearLeft)
            break;
        sGear.spear = SPEAR_HELD;
        sGear.caught = NULL;
        break;
    }
}

static void Gear_DrawSpear(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hand;
    Vec3f p;
    f32 d;
    int links;
    s16 pitch;

    if (!Wild_Visible(link))
        return;
    K3_Begin(play, 0);
    hand = link->bodyPartsPos[BP_L_HAND];
    if (sGear.spear == SPEAR_HELD)
    {
        if (sGear.handSet)
            K3_ModelR(K3M_SPEAR_HEAD, &sGear.hand, 700.f, 350.f, 0.f, 0, 0x4000, 0, 90.f, 90.f, 90.f, 0);
        return;
    }
    d = Pack_Dist(&hand, &sGear.tip);
    pitch = (s16)(-(sGear.tip.y - hand.y) / (d + 1.f) * 0x2900);
    K3_Frame(&f, &sGear.tip, pitch, Wild_Yaw(&hand, &sGear.tip), 0, 1.2f);
    K3_Model(K3M_SPEAR_HEAD, &f, 0);
    links = (int)(d / 22.f) + 1;
    if (links > 18)
        links = 18;
    K3_Beam(&hand, &sGear.tip, 1.1f, 0x9098a8ff);
    for (int i = 1; i < links; ++i)
    {
        p.x = hand.x + (sGear.tip.x - hand.x) * i / links;
        p.y = hand.y + (sGear.tip.y - hand.y) * i / links;
        p.z = hand.z + (sGear.tip.z - hand.z) * i / links;
        K3_Frame(&f, &p, pitch, Wild_Yaw(&hand, &sGear.tip), (s16)(i * 0x4000), 1.5f);
        K3_Model(K3M_CHAIN_LINK, &f, 0);
    }
}

/*
 * Gravity Gun
 */
static Actor* Gear_Target(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_PROP, ACTORCAT_EXPLOSIVE, ACTORCAT_BG };
    Actor* best;
    f32 bestD;
    f32 d;

    best = NULL;
    bestD = GRAB_REACH;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (c == 0 ? !Pack_LiveEnemy(a) || Wild_Middle(a) > 40.f : c == 1 ? !Pack_Person(a) : c == 3 ? a->id != ACTOR_EN_BOM || !a->update : !Taken_Loose(link, a, LOOSE_ALL))
                continue;
            if (Taken_Is(sGear.held, HELD, a) || !Gear_Ahead(link, &a->world.pos, GRAB_REACH, 0.86f))
                continue;
            d = Pack_Dist(&a->world.pos, &link->actor.world.pos);
            if (d < bestD)
            {
                bestD = d;
                best = a;
            }
        }
    }
    return best;
}

/* It lands, or hits something */
static void Gear_ShotEnds(PlayState* play, Actor* hit)
{
    LoonyTaken* t;
    Actor* a;
    f32 y;

    t = &sGear.held[sGear.shot];
    sGear.shot = -1;
    if (!Taken_Ok(play, t))
    {
        t->actor = NULL;
        return;
    }
    a = t->actor;
    y = Pack_FloorAt(play, &a->world.pos, 60.f);
    if (y > a->world.pos.y - 300.f)
        a->world.pos.y = y;
    else
        a->world.pos = t->home;
    Pack_Burst(&a->world.pos, PART_SMOKE, 8, 5.f, 0xd8c8a0c0);
    Pack_Burst(&a->world.pos, PART_STAR, 5, 5.f, 0xffc060ff);
    PlaySound(SFX_THUD);
    Pack_Quake(play, 3, 6);
    if (hit)
    {
        Wild_Hit(play, hit);
        Brawl_Knock(hit, sGear.shotYaw, 150.f);
    }
    if (a->id == ACTOR_EN_BOM)
        BOMB_TIMER(a) = 2;
    /* A person walks back when it's over; the rest stays where it fell */
    if (t->cat == ACTORCAT_NPC)
    {
        a->freezeTimer = 0;
        return;
    }
    if (t->cat == ACTORCAT_ENEMY || a->id == ACTOR_OBJ_TSUBO)
        Wild_Hit(play, a);
    Taken_Free(play, t);
}

static void Gear_Gravity(PlayState* play, Player* link)
{
    LoonyTaken* t;
    Actor* a;
    Vec3f to;
    Vec3f next;
    int press;
    int slot;

    if (sGear.click)
        sGear.click--;
    press = gChaosState.ctrl ? Gear_B(play, link) : 0;
    if (sGear.shot >= 0)
    {
        t = &sGear.held[sGear.shot];
        if (!Taken_Ok(play, t))
        {
            t->actor = NULL;
            sGear.shot = -1;
        }
        else
        {
            a = t->actor;
            a->freezeTimer = 3;
            sGear.shotRise -= 0.45f;
            next = Pack_Ahead(&a->world.pos, sGear.shotYaw, SHOT_SPEED, sGear.shotRise);
            a->shape.rot.y += 0x1800;
            if (Pack_Blocked(play, &a->world.pos, &next) || next.y < Pack_FloorAt(play, &a->world.pos, 40.f))
                Gear_ShotEnds(play, NULL);
            else
            {
                a->world.pos = next;
                Pack_Burst(&next, PART_SMOKE, 1, 1.f, 0xffb06080);
                EACH_ACTOR(e, play, ACTORCAT_ENEMY)
                {
                    if (e == a || !Pack_LiveEnemy(e) || Pack_Dist(&e->world.pos, &next) > 46.f)
                        continue;
                    Gear_ShotEnds(play, e);
                    break;
                }
                if (sGear.shot >= 0 && !--sGear.shotLeft)
                    Gear_ShotEnds(play, NULL);
            }
        }
    }
    if (sGear.grip >= 0)
    {
        t = &sGear.held[sGear.grip];
        if (!Taken_Ok(play, t))
        {
            t->actor = NULL;
            sGear.grip = -1;
            return;
        }
        a = t->actor;
        a->freezeTimer = 3;
        if (a->id == ACTOR_EN_BOM && BOMB_TIMER(a) < 12)
            BOMB_TIMER(a) = 12;
        sGear.grabbed += (1.f - sGear.grabbed) * 0.3f;
        to = Gear_Muzzle(link, 62.f);
        to.y += 3.f * Math_SinS((s16)(sGear.frames * 0x500)) - Wild_Middle(a) * 0.5f;
        a->world.pos.x = sGear.grabFrom.x + (to.x - sGear.grabFrom.x) * sGear.grabbed;
        a->world.pos.y = sGear.grabFrom.y + (to.y - sGear.grabFrom.y) * sGear.grabbed;
        a->world.pos.z = sGear.grabFrom.z + (to.z - sGear.grabFrom.z) * sGear.grabbed;
        a->shape.rot.y += 0x200;
        if (sGear.frames % 6 == 0)
            PlaySound(SFX_LOOP(0x3984));
        if (!press || sGear.shot >= 0)
            return;
        sGear.shot = sGear.grip;
        sGear.grip = -1;
        sGear.shotLeft = SHOT_FRAMES;
        sGear.shotYaw = link->actor.shape.rot.y;
        sGear.shotRise = 3.f;
        sGear.click = 8;
        a->world.pos = to;
        PlaySound(SFX_EXPLOSION);
        PlaySound(NA_SE_IT_HAMMER_HIT);
        Pack_Quake(play, 3, 5);
        Pack_Push(Math_SinS(sGear.shotYaw + 0x8000) * 14.f, Math_CosS(sGear.shotYaw + 0x8000) * 14.f);
        return;
    }
    if (!press)
        return;
    a = Gear_Target(play, link);
    slot = -1;
    if (a)
        slot = Taken_Add(sGear.held, HELD, a);
    if (slot < 0)
    {
        /* Click */
        sGear.click = 5;
        PlaySound(SFX_CANCEL);
        return;
    }
    sGear.grip = slot;
    sGear.grabbed = 0.f;
    sGear.grabFrom = a->world.pos;
    PlaySound(NA_SE_IT_HOOKSHOT_STICK_OBJ);
    PlaySound(SFX_FOUND);
}

static void Gear_DrawGravity(PlayState* play, Player* link)
{
    Vec3f muzzle;
    Vec3f at;
    f32 k;

    if (!Wild_Visible(link))
        return;
    k = 100.f * THICK * 0.85f;
    K3_Begin(play, 0);
    if (sGear.handSet)
        K3_ModelR(K3M_GRAVITY_GUN, &sGear.hand, 100.f, 300.f, 0.f, 0, 0, 0, k * (sGear.click ? 0.88f : 1.f), k, k, sGear.grip >= 0 ? 0xffa030ff : 0x60c8ffff);
    if (sGear.grip < 0 || !sGear.held[sGear.grip].actor)
        return;
    muzzle = link->bodyPartsPos[BP_L_HAND];
    muzzle = Pack_Ahead(&muzzle, link->actor.shape.rot.y, 22.f * THICK, 2.f);
    at = sGear.held[sGear.grip].actor->world.pos;
    at.y += Wild_Middle(sGear.held[sGear.grip].actor);
    K3_Begin(play, 1);
    for (int i = 0; i < 2; ++i)
        K3_Bolt(&muzzle, &at, 9.f, i ? 0xffc060e0 : 0xff8020c0, sGear.frames / 2 * 2 + i);
    K3_Halo(&at, 90.f, 0xff902060);
    K3_Halo(&muzzle, 34.f, 0xffb040b0);
}

/*
 * The hooks
 */
static int Gear_CanPick(PlayState* play, int effect)
{
    if (!Loony_OwnBody(play))
        return 0;
    if (effect == CHAOS_EGG_BOMBS)
        return gSave.info.inventory.items[ITS_NATIVE_BOMBS] != ITEM_NONE;
    if (effect == CHAOS_REACTIVE_SHIELD)
        return GET_PLAYER(play)->currentShield > 0;
    return 1;
}

static void Gear_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_VACUUM_CLEANER:
        memset(sGear.bag, 0, sizeof(sGear.bag));
        sGear.full = sGear.burst = sGear.suck = 0;
        break;
    case CHAOS_EGG_BOMBS:
        memset(sGear.eggs, 0, sizeof(sGear.eggs));
        memset(sGear.chicks, 0, sizeof(sGear.chicks));
        break;
    case CHAOS_POWER_CHORD:
        sGear.chord = sGear.riff = 0;
        sGear.slide.x = sGear.slide.z = 0.f;
        break;
    case CHAOS_REACTIVE_SHIELD:
        sGear.boom = 0;
        sGear.back.x = sGear.back.z = 0.f;
        break;
    case CHAOS_GET_OVER_HERE:
        sGear.spear = SPEAR_HELD;
        sGear.upper = 0;
        sGear.caught = NULL;
        break;
    case CHAOS_GRAVITY_GUN:
        memset(sGear.held, 0, sizeof(sGear.held));
        sGear.grip = sGear.shot = -1;
        sGear.click = 0;
        break;
    }
}

static void Gear_End(PlayState* play, int effect)
{
    Vec3f mid;

    switch (effect)
    {
    case CHAOS_VACUUM_CLEANER:
        Gear_BagOpen(play, GET_PLAYER(play), 0);
        sGear.suck = 0;
        break;
    case CHAOS_EGG_BOMBS:
        for (int i = 0; i < CHICKS; ++i)
        {
            if (!sGear.chicks[i].on)
                continue;
            mid = sGear.chicks[i].w.pos;
            Pack_Burst(&mid, PART_SMOKE, 5, 3.f, 0xffe060c0);
            sGear.chicks[i].on = 0;
        }
        memset(sGear.eggs, 0, sizeof(sGear.eggs));
        break;
    case CHAOS_GET_OVER_HERE:
        sGear.spear = SPEAR_HELD;
        sGear.caught = NULL;
        break;
    case CHAOS_GRAVITY_GUN:
        for (int i = 0; i < HELD; ++i)
            Taken_Back(play, &sGear.held[i]);
        sGear.grip = sGear.shot = -1;
        break;
    }
}

static void Gear_NewScene(void)
{
    memset(sGear.bag, 0, sizeof(sGear.bag));
    memset(sGear.eggs, 0, sizeof(sGear.eggs));
    memset(sGear.chicks, 0, sizeof(sGear.chicks));
    memset(sGear.held, 0, sizeof(sGear.held));
    sGear.full = sGear.burst = sGear.suck = sGear.spear = sGear.handSet = sGear.chestSet = 0;
    sGear.grip = sGear.shot = -1;
    sGear.caught = NULL;
    sGear.slide.x = sGear.slide.z = sGear.back.x = sGear.back.z = 0.f;
}

static void Gear_Update(PlayState* play, Player* link)
{
    sGear.frames++;
    if (Gear_On(CHAOS_VACUUM_CLEANER))
        Gear_Vacuum(play, link);
    if (Gear_On(CHAOS_EGG_BOMBS))
        Gear_Eggs(play, link);
    if (Gear_On(CHAOS_POWER_CHORD))
        Gear_Chord(play, link);
    if (Gear_On(CHAOS_REACTIVE_SHIELD))
        Gear_Shield(play, link);
    if (Gear_On(CHAOS_GET_OVER_HERE))
        Gear_Spear(play, link);
    if (Gear_On(CHAOS_GRAVITY_GUN))
        Gear_Gravity(play, link);
}

/* The bombs' own picture is not drawn: the eggs are, after Link */
static void Gear_PreDraw(PlayState* play)
{
    sGear.swaps.count = 0;
    if (!Gear_On(CHAOS_EGG_BOMBS))
        return;
    for (int i = 0; i < EGGS; ++i)
    {
        if (sGear.eggs[i].actor && Pack_ActorOk(play, sGear.eggs[i].actor, ACTORCAT_EXPLOSIVE))
            Wild_Swap(&sGear.swaps, sGear.eggs[i].actor, Wild_NoDraw);
    }
}

static void Gear_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sGear.swaps);
}

static void Gear_LinkMatrix(Actor* link, PlayState* play)
{
    sGear.handSet = sGear.chestSet = 0;
}

static void Gear_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;
    int aim;
    s16 wave;

    link = GET_PLAYER(play);
    aim = (Gear_On(CHAOS_VACUUM_CLEANER) && sGear.suck) || (Gear_On(CHAOS_GRAVITY_GUN) && (sGear.grip >= 0 || sGear.shot >= 0 || sGear.click)) || (Gear_On(CHAOS_GET_OVER_HERE) && sGear.spear != SPEAR_HELD);
    if (Gear_On(CHAOS_POWER_CHORD))
    {
        /* His right hand up the neck, his left one at the strings, all the way round for a chord */
        if (limb == LIMB_UPPER)
        {
            if (sGear.chord)
                rot->y += (s16)(sGear.chord * 0x140);
            K3_LimbFrame(&sGear.chest, pos, rot);
            sGear.chestSet = 1;
        }
        wave = sGear.chord > 4 ? (s16)((CHORD_WAIT - sGear.chord) * 0x1c00) : 0;
        if (limb == LIMB_L_SHOULDER)
            Loony_Rot(rot, 0, 0x200, (s16)(0x7000 + wave));
        else if (limb == LIMB_L_FOREARM)
            Loony_Rot(rot, 0, wave ? 0 : 0x1000, wave ? 0 : -0x3400);
        else if (limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, 0x1c00, 0x6000);
        else if (limb == LIMB_R_FOREARM)
            Loony_Rot(rot, 0, -0x600, -0x3000);
        else if (limb == LIMB_HEAD && sGear.chord)
            rot->z += (s16)(Math_SinS((s16)(sGear.chord * 0x2000)) * 0x1000);
    }
    else if (aim)
    {
        /* Both hands on it */
        if (limb == LIMB_L_SHOULDER)
            Loony_Rot(rot, 0, 0x500, 0x4c00);
        else if (limb == LIMB_L_FOREARM)
            Loony_Rot(rot, 0, 0, -0x700);
        else if (limb == LIMB_R_SHOULDER && !Gear_On(CHAOS_GET_OVER_HERE))
            Loony_Rot(rot, 0, -0x1600, 0x4c00);
        else if (limb == LIMB_R_FOREARM && !Gear_On(CHAOS_GET_OVER_HERE))
            Loony_Rot(rot, 0, -0x600, -0x700);
    }
    if (Gear_On(CHAOS_GET_OVER_HERE) && sGear.upper && limb == LIMB_R_SHOULDER)
        Loony_Rot(rot, 0, 0x300, 0);
    if (limb == LIMB_L_HAND && Gear_InHand())
    {
        K3_LimbFrame(&sGear.hand, pos, rot);
        sGear.handSet = 1;
        if (*dList)
            Gear_EmptyHand(link, dList);
    }
}

static void Gear_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Gear_On(CHAOS_VACUUM_CLEANER) && Wild_Visible(link))
        Gear_DrawVacuum(play, link);
    if (Gear_On(CHAOS_EGG_BOMBS))
        Gear_DrawEggs(play);
    if (Gear_On(CHAOS_REACTIVE_SHIELD))
        Gear_DrawSlabs(play, link);
    if (Gear_On(CHAOS_GET_OVER_HERE))
        Gear_DrawSpear(play, link);
    if (Gear_On(CHAOS_GRAVITY_GUN))
        Gear_DrawGravity(play, link);
    if (Gear_On(CHAOS_POWER_CHORD))
        Gear_DrawChord(play, link);
}

const ChaosPart kLoonyGear = {
    .canPick    = Gear_CanPick,
    .start      = Gear_Start,
    .end        = Gear_End,
    .update     = Gear_Update,
    .newScene   = Gear_NewScene,
    .preDraw    = Gear_PreDraw,
    .postDraw   = Gear_PostDraw,
    .linkMatrix = Gear_LinkMatrix,
    .limb       = Gear_Limb,
    .drawWorld  = Gear_DrawWorld,
};
