/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): what comes from
 * other games. Minecraft's creepers and hunger (sky.c), cartoon crates, the
 * Wallmasters' shadow, Dark Souls' death screen, stamina and dodge rolls,
 * Mario's fall damage, jumps, stomps, stars and lightning, and Thick Skin
 * (the other damage effect beside Dodge Master).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"

#define BOLTS           4               /* As many are drawn, at most, */
#define BOLT_TIME       14              /* for so long */
#define SFX_THUNDER     0x282e          /* NA_SE_EV_LIGHTNING */
#define CRATE_FALL      15
#define CRATE_SQUASH    (FPS + 10)
#define CRATE_SPRING    8
#define CRATE_PIECES    26              /* Its boards fly and lie this long */
#define SHADOW_GRAB     (4 * FPS)       /* Shadow Hand: standing still this long */
#define DIED_TIME       (FPS * 5 / 2)
#define STAMINA_MAX     1000
#define STAMINA_REST    (2 * FPS)       /* Out of breath this long */
#define STAR_COOLDOWN   10

#if defined(GAME_OOT)
# define A_DO_ACTION(play)  ((play)->interfaceCtx.unk_1ee)
#else
# define A_DO_ACTION(play)  ((play)->interfaceCtx.aButtonDoAction)
#endif

typedef struct
{
    Actor*  actor;
    Vec3f   scale;
}
ArcadeScaled;

#define MAX_SCALED      24

static struct
{
    /* Falling Crate */
    u8              crateStep;      /* 0: none, then frames into it */
    Vec3f           cratePos;       /* Where it landed */
    /* Shadow Hand */
    u16             shadow;         /* Frames he has stood still */
    u8              grabbed;
    /* YOU DIED */
    u8              diedLeft;
    /* Stamina Bar */
    s16             stamina;
    u8              restLeft;
    /* Dodge Master */
    u8              wasRolling;
    u8              dodgedLeft;
    /* Glass Ankles, Goomba Stomp */
    u8              stompWait;
    /* Star Power */
    u8              starSound;
    /* Lightning Bolt */
    u8              boltLeft;
    u8              boltCount;
    Vec3f           boltAt[BOLTS];
    ArcadeScaled    scaled[MAX_SCALED];
    u8              scaledCount;
}
sArc;

/*
 * Helpers
 */
static void Arcade_BlockInput(Input* input)
{
    Plus_SetStick(input, 0, 0);
    Plus_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS);
    Pack_Hold();
}

/*
 * Sneaky Bomb: hiss
 */
static int Arcade_SneakyBomb(PlayState* play, Player* link)
{
    Actor* bomb;
    Vec3f pos;
    f32 floor;
    s16 yaw;

    if (!Pack_Standing(link))
        return 0;
    yaw = link->actor.shape.rot.y + 0x8000;
    pos = link->actor.world.pos;
    pos.x += Math_SinS(yaw) * 35.f;
    pos.z += Math_CosS(yaw) * 35.f;
    pos.y += 40.f;
    floor = Pack_Floor(play, &pos);
    if (floor < link->actor.world.pos.y - 40.f || floor > link->actor.world.pos.y + 30.f)
        pos = link->actor.world.pos;
    else
        pos.y = floor;
    bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos.x, pos.y, pos.z, 0, 0, 0, 0);
    if (!bomb)
        return 0;
    BOMB_TIMER(bomb) = 45;
    /* It hisses by itself */
    PlaySound(SFX_BOUND);
    return 1;
}

/*
 * Falling Crate
 */
static void Arcade_Crate(PlayState* play, Player* link, Input* input)
{
    Vec3f pos;
    Vec3f vel;

    if (!sArc.crateStep)
        return;
    sArc.crateStep++;
    if (sArc.crateStep < CRATE_FALL + CRATE_SQUASH)
        Arcade_BlockInput(input);
    if (sArc.crateStep == CRATE_FALL)
    {
        Actor_PlaySfx(&link->actor, SFX_WOOD);
        PlaySound(SFX_THUD);
        Pack_Voice(link, VOICE_SURPRISE);
        LINK_SPEED(link) = 0.f;
        Plus_Quake(play, 4, 8);
        pos = link->actor.world.pos;
        pos.y += 4.f;
        Pack_Burst(&pos, PART_SMOKE, 9, 4.f, 0xd8c8a0b0);
        sArc.cratePos = link->actor.world.pos;
    }
    if (sArc.crateStep == CRATE_FALL + CRATE_SQUASH)
    {
        /* The crate breaks apart, and he springs back up */
        PlaySound(SFX_WOOD);
        for (int i = 0; i < 8; ++i)
        {
            pos = link->actor.world.pos;
            pos.y += 20.f;
            vel.x = Pack_RandF(-3.f, 3.f);
            vel.y = Pack_RandF(1.f, 4.f);
            vel.z = Pack_RandF(-3.f, 3.f);
            Pack_Particle(&pos, &vel, PART_SMOKE, 18, 0xc8a878a0);
        }
    }
    if (sArc.crateStep >= CRATE_FALL + CRATE_SQUASH + CRATE_PIECES)
        sArc.crateStep = 0;
}

/*
 * Shadow Hand
 */
static void Arcade_Shadow(PlayState* play, Player* link, Input* input)
{
    f32 k;
    f32 closed;

    if (sArc.grabbed)
        return;
    if (sArc.shadow > 10)
    {
        /* Under him, wider and darker, then closing on him */
        k = (f32)sArc.shadow / SHADOW_GRAB;
        closed = (k > 0.55f) ? (k - 0.55f) * (1.f / 0.45f) : 0.f;
        Pack_Sign(NULL, SIGN_HAND, 26.f + 40.f * k - 12.f * closed, (s16)(link->actor.shape.rot.y + Math_SinS(gChaosState.ticks * 0x300) * 0x300),
            (u32)(closed * 255.f), 0x06000c00 | (u32)(70.f + 170.f * k));
    }
    if (Pack_Standing(link) && Plus_StickAmount(input) < 12.f)
    {
        sArc.shadow++;
        if (sArc.shadow > SHADOW_GRAB - 2 * FPS && (sArc.shadow % 20) == 0)
            PlaySound(SFX_TICK);
    }
    else if (sArc.shadow > 6)
        sArc.shadow -= 6;
    else
        sArc.shadow = 0;
    if (sArc.shadow < SHADOW_GRAB)
        return;

    /* Grabbed: back where he came in */
    sArc.grabbed = 1;
    sArc.shadow = 0;
    PlaySound(SFX_LAUGH);
    Pack_Voice(link, VOICE_FALL);
    Plus_VoidOut(play);
}

/*
 * Stamina Bar
 */
static void Arcade_Stamina(PlayState* play, Player* link, Input* input)
{
    int used;

    if (sArc.restLeft)
    {
        /* Out of breath */
        sArc.restLeft--;
        Arcade_BlockInput(input);
        if ((sArc.restLeft % 20) == 0)
            Pack_Voice(link, VOICE_GROAN);
        if (!sArc.restLeft)
            sArc.stamina = STAMINA_MAX / 4;
        return;
    }
    used = 0;
    if (Pack_Standing(link) && Plus_StickAmount(input) > 45.f && LINK_SPEED(link) > 3.f)
    {
        sArc.stamina -= 4;
        used = 1;
    }
    if (gPackEv.rolled)
    {
        sArc.stamina -= 160;
        used = 1;
    }
    if (gPackEv.swung)
    {
        sArc.stamina -= 120;
        used = 1;
    }
    if (gPackEv.jumped)
    {
        sArc.stamina -= 100;
        used = 1;
    }
    if (!used)
        sArc.stamina += 7;
    if (sArc.stamina > STAMINA_MAX)
        sArc.stamina = STAMINA_MAX;
    if (sArc.stamina > 0)
        return;
    sArc.stamina = 0;
    sArc.restLeft = STAMINA_REST;
    PlaySound(SFX_CANCEL);
}

/*
 * Damage: Dodge Master and Thick Skin
 */
static void Arcade_Damage(PlayState* play, Player* link)
{
    s16 health;
    s16 hurt;
    s16 floor;
    Vec3f pos;

    health = gSave.info.playerData.health;
    if (health <= 0 || health >= gChaosState.health)
        return;
    hurt = gChaosState.health - health;
    if (Pack_Running(CHAOS_THICK_SKIN))
    {
        Pack_SetHealth(health + hurt / 2);
        Pack_Note(play, "-50%", 0xffd090ff);
        PlaySound(SFX_THUD);
        return;
    }
    if (!Pack_Running(CHAOS_DODGE_MASTER))
        return;
    if (sArc.wasRolling)
    {
        /* Rolled through it */
        Pack_SetHealth(gChaosState.health);
        if (!sArc.dodgedLeft)
        {
            pos = link->actor.world.pos;
            pos.y += 60.f;
            Pack_FloatText(&pos, "DODGED!", 0x80ff80ff, 1);
            PlaySound(SFX_SKIP);
        }
        sArc.dodgedLeft = FPS;
        return;
    }
    /* Twice the hit, never down to 0 */
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= hurt;
    if (health < floor)
        health = floor;
    Pack_SetHealth(health);
}

/*
 * Glass Ankles
 */
static void Arcade_Ankles(PlayState* play, Player* link)
{
    s16 damage;
    Vec3f pos;

    if (!gPackEv.landed || gPackEv.drop < 50.f || gPackEv.drop > 300.f || (link->stateFlags1 & P1_WATER))
        return;
    damage = QUARTER_HEART + (s16)((gPackEv.drop - 50.f) / 25.f) * QUARTER_HEART;
    if (damage > 3 * QUARTER_HEART)
        damage = 3 * QUARTER_HEART;
    Pack_Hurt(play, link, damage, 0);
    pos = link->actor.world.pos;
    pos.y += 50.f;
    Pack_FloatText(&pos, "*crack*", 0xffe0c0ff, 0);
}

/*
 * Jump Button: a platformer's hop
 */
static void Arcade_Jump(PlayState* play, Player* link, Input* input)
{
    if (!(input->press.button & A_BUTTON) || A_DO_ACTION(play) != DO_ACTION_NONE)
        return;
    if (!Pack_Standing(link) || (link->stateFlags1 & (P1_Z_TARGET | P1_SHIELDING | P1_CARRYING | P1_CHARGING)))
        return;
    link->actor.velocity.y = 9.f;
    Actor_PlaySfx(&link->actor, SFX_SKIP);
}

/*
 * Goomba Stomp and Star Power: what he touches
 */
static int Arcade_Ready(Actor* a)
{
    u8* wait;

    wait = Plus_ActorByte(a, BYTE_STAR, 1);
    if (!wait || *wait)
        return 0;
    *wait = STAR_COOLDOWN;
    return 1;
}

static void Arcade_Stomp(PlayState* play, Player* link)
{
    f32 top;
    Vec3f pos;

    if (sArc.stompWait)
    {
        sArc.stompWait--;
        return;
    }
    if ((link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || link->actor.velocity.y > -1.f || !Pack_Free(link))
        return;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > a->colChkInfo.cylRadius + 20.f)
            continue;
        top = a->focus.pos.y + 25.f;
        if (link->actor.world.pos.y < a->world.pos.y + 10.f || link->actor.world.pos.y > top)
            continue;
        if (!Arcade_Ready(a))
            continue;
        Plus_Defeat(play, a, ARROW_PLAIN);
        link->actor.velocity.y = 10.f;
        ChaosLink_SafeFall();
        Actor_PlaySfx(&link->actor, SFX_PLAYER_BOUND);
        PlaySound(SFX_THUD);
        pos = a->focus.pos;
        pos.y += 20.f;
        Pack_FloatText(&pos, "STOMP!", 0xffffffff, 1);
        sArc.stompWait = 8;
        return;
    }
}

static void Arcade_Star(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;

    link->invincibilityTimer = -5;
    if (Pack_Standing(link) && LINK_SPEED(link) > 2.f)
        ChaosLink_Fling(LINK_YAW(link), 5.f, 2);
    if (!sArc.starSound)
    {
        PlaySound(SFX_STAR);
        sArc.starSound = FPS;
    }
    else
        sArc.starSound--;

    pos = link->actor.world.pos;
    pos.x += Pack_RandF(-15.f, 15.f);
    pos.y += Pack_RandF(5.f, 55.f);
    pos.z += Pack_RandF(-15.f, 15.f);
    vel.x = 0.f;
    vel.y = 0.8f;
    vel.z = 0.f;
    Pack_Particle(&pos, &vel, PART_STAR, 12, kPackColors[gChaosState.ticks & 7]);

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > a->colChkInfo.cylRadius + 25.f)
            continue;
        if (fabsf(a->world.pos.y - link->actor.world.pos.y) > 70.f)
            continue;
        if (!Arcade_Ready(a))
            continue;
        Plus_Defeat(play, a, ARROW_LIGHT);
        Actor_PlaySfx(a, SFX_STRIKE);
    }
}

/*
 * Lightning Bolt
 */
static void Arcade_Bolt(PlayState* play)
{
    Player* link;
    Vec3f* at;
    f32 floor;
    s16 yaw;

    ChaosScreen_Flash(6);
    PlaySound(SFX_THUNDER);
    sArc.boltLeft = BOLT_TIME;
    sArc.boltCount = 0;
    link = GET_PLAYER(play);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a))
            continue;
        Plus_Stun(a, 3 * FPS, COLOR_GRAY, 0);
        /* It strikes them, those near enough to see */
        if (sArc.boltCount < BOLTS && a->xzDistToPlayer < 1200.f)
            sArc.boltAt[sArc.boltCount++] = a->world.pos;
    }
    /* Nobody there: it comes down around him anyway */
    for (int i = 0; link && sArc.boltCount < 3; ++i)
    {
        at = &sArc.boltAt[sArc.boltCount++];
        yaw = link->actor.shape.rot.y + (s16)((i - 1) * 0x1c00 + Pack_Rand(0x0800));
        *at = link->actor.world.pos;
        at->x += Math_SinS(yaw) * (170.f + i * 60.f);
        at->z += Math_CosS(yaw) * (170.f + i * 60.f);
        floor = Pack_Floor(play, at);
        if (floor > at->y - 300.f)
            at->y = floor;
    }
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_THICK_SKIN, SIGN_GLOW, 48, { 0 }, 0x201408ff, 0xd8a868a0 },
    { CHAOS_THICK_SKIN, SIGN_STONES, 34, { 0 }, 0x6c5038ff, 0xa88458ff },
    { CHAOS_DODGE_MASTER, SIGN_STREAKS, 1, { 0 }, 0x20c060ff, 0xb0ffc8b0 },
    { CHAOS_GLASS_ANKLES, SIGN_AIR + ART_SPARK, 7, { 0, 2, 0 }, 0, 0xc8f0ffe0 },
};

static void Arcade_Update(PlayState* play, Player* link)
{
    Input* input;
    u8* wait;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    if (!gChaosState.ctrl)
        return;
    input = &play->state.input[0];

    /* Star Power and Goomba Stomp: the waits before an enemy can be hit again */
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        wait = Plus_ActorByte(a, BYTE_STAR, 0);
        if (wait && *wait)
            (*wait)--;
    }

    if (Pack_Running(CHAOS_DODGE_MASTER) || Pack_Running(CHAOS_THICK_SKIN))
        Arcade_Damage(play, link);
    sArc.wasRolling = Pack_Rolling(link);
    if (sArc.dodgedLeft)
        sArc.dodgedLeft--;

    Arcade_Crate(play, link, input);
    if (Pack_Running(CHAOS_SHADOW_HAND))
        Arcade_Shadow(play, link, input);
    if (Pack_Running(CHAOS_YOU_DIED))
    {
        if (gPackEv.hit)
        {
            sArc.diedLeft = DIED_TIME;
            PlaySound(SFX_GHOST);
        }
        else if (sArc.diedLeft)
            sArc.diedLeft--;
    }
    if (Pack_Running(CHAOS_STAMINA_BAR))
        Arcade_Stamina(play, link, input);
    if (Pack_Running(CHAOS_GLASS_ANKLES))
        Arcade_Ankles(play, link);
    if (Pack_Running(CHAOS_JUMP_BUTTON))
        Arcade_Jump(play, link, input);
    if (Pack_Running(CHAOS_GOOMBA_STOMP))
        Arcade_Stomp(play, link);
    if (Pack_Running(CHAOS_STAR_POWER))
        Arcade_Star(play, link);
    if (sArc.boltLeft)
        sArc.boltLeft--;
}

/*
 * Drawing
 */
static ArcadeScaled* Arcade_Save(Actor* a)
{
    ArcadeScaled* s;

    if (sArc.scaledCount >= MAX_SCALED)
        return NULL;
    s = &sArc.scaled[sArc.scaledCount++];
    s->actor = a;
    s->scale = a->scale;
    return s;
}

/* Lightning Bolt: every enemy drawn small */
static void Arcade_PreDraw(PlayState* play)
{
    sArc.scaledCount = 0;
    if (!Pack_Running(CHAOS_LIGHTNING_BOLT))
        return;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update || !a->draw || !Arcade_Save(a))
            continue;
        a->scale.x *= 0.4f;
        a->scale.y *= 0.4f;
        a->scale.z *= 0.4f;
    }
}

static void Arcade_PostDraw(PlayState* play)
{
    for (int i = sArc.scaledCount - 1; i >= 0; --i)
        sArc.scaled[i].actor->scale = sArc.scaled[i].scale;
    sArc.scaledCount = 0;
}

/* Lightning Bolt: one after another out of the sky, each flickering a moment and lighting the ground up */
static void Arcade_WorldBolts(PlayState* play)
{
    Vec3f top;
    int age;
    u32 a;
    u32 seed;

    K3_Begin(play, 1);
    for (int i = 0; i < sArc.boltCount; ++i)
    {
        age = BOLT_TIME - sArc.boltLeft - i * 2;
        if (age < 0 || age > 6)
            continue;
        a = age < 2 ? 0xff : 0xff - (age - 1) * 0x2c;
        seed = i * 977 + age / 2 * 131 + 7;
        top = sArc.boltAt[i];
        top.x += (f32)(seed & 0xff) - 128.f;
        top.y += 760.f;
        K3_Pool(&sArc.boltAt[i], 230.f, 0xc0b0ff00 | (a / 2));
        K3_LowHalo(&sArc.boltAt[i], 170.f, 0xb8a8ff00 | (a * 2 / 3));
        K3_Bolt(&top, &sArc.boltAt[i], 28.f, 0xa090ff00 | a, seed);
    }
}

/* The crate on its way down, then on what is left of him, then its boards */
static void Arcade_DrawWorld(PlayState* play)
{
    Player* link;
    MtxF f;
    Vec3f pos;
    f32 t;
    f32 up;
    f32 out;
    s16 yaw;
    s16 turn;

    link = GET_PLAYER(play);
    if (sArc.boltLeft)
        Arcade_WorldBolts(play);
    if (!sArc.crateStep || !link)
        return;
    if (sArc.crateStep < CRATE_FALL)
    {
        t = (f32)sArc.crateStep / CRATE_FALL;
        pos = link->actor.world.pos;
        K3_Begin(play, 1);
        K3_Shadow(&pos, 24.f + 40.f * t, (u8)(40 + 140 * t));
        pos.y += 40.f + 380.f * (1.f - t * t);
        K3_Begin(play, 0);
        turn = (s16)((1.f - t) * 0x2800);
        K3_Frame(&f, &pos, turn, link->actor.shape.rot.y + 0x0c00 + turn, turn >> 1, 3.9f);
        K3_Model(K3M_CRATE, &f, 0);
        return;
    }
    K3_Begin(play, 0);
    if (sArc.crateStep < CRATE_FALL + CRATE_SQUASH)
    {
        /* It rocks as it lands, and jolts when he pushes from below */
        t = sArc.crateStep - CRATE_FALL;
        pos = link->actor.world.pos;
        pos.y += 6.f;
        turn = 0;
        if (t < 10.f)
            turn = (s16)(Math_SinS((s16)(t * 0x3800)) * (10.f - t) * 0x90);
        else if (t > CRATE_SQUASH - 10)
        {
            turn = (s16)(Math_SinS((s16)(t * 0x5000)) * 0x380);
            pos.y += fabsf(Math_SinS((s16)(t * 0x2800))) * 4.f;
        }
        K3_Frame(&f, &pos, turn, link->actor.shape.rot.y + 0x0c00, turn >> 1, 3.9f);
        K3_Model(K3M_CRATE, &f, 0);
        return;
    }
    t = sArc.crateStep - CRATE_FALL - CRATE_SQUASH;
    for (int i = 0; i < 10; ++i)
    {
        yaw = (s16)(i * 0x1999 + (i & 3) * 0x600);
        out = 8.f + t * (3.6f + (i % 3) * 1.1f);
        up = 22.f + (i & 1) * 12.f + (7.f + (i % 4) * 1.6f) * t - 1.1f * t * t;
        turn = (s16)(t * (0x0b00 + i * 0x130));
        if (up < 1.5f)
        {
            /* On the ground: flat */
            up = 1.5f;
            turn = 0x4000;
        }
        pos = sArc.cratePos;
        pos.x += Math_SinS(yaw) * out;
        pos.y += up;
        pos.z += Math_CosS(yaw) * out;
        K3_Frame(&f, &pos, turn, yaw + i * 0x2300, 0, (t > CRATE_PIECES - 6) ? 1.7f * (CRATE_PIECES - t) / 6.f : 1.7f);
        K3_Model(K3M_PLANK, &f, 0);
    }
}

static void Arcade_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    f32 w;
    f32 k;
    u32 color;
    int a;
    int t;

    link = GET_PLAYER(play);
    if (!link)
        return;

    /* Lightning Bolt: the whole sky lit up (the bolts: Arcade_WorldBolts) */
    if (sArc.boltLeft)
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, (gChaosState.ticks & 1) ? 0xd0d0ff38 : 0x8080ff18);

    /* Stamina Bar */
    if (Pack_Running(CHAOS_STAMINA_BAR))
    {
        if (sArc.restLeft)
        {
            k = 1.f;
            color = (gChaosState.ticks & 4) ? 0xf04030ff : 0x801010ff;
        }
        else
        {
            k = (f32)sArc.stamina / STAMINA_MAX;
            color = (k > 0.3f) ? 0x50d050ff : 0xf0b030ff;
        }
        Art_Panel(dl, 112, 57, 208, 73, 0x283040d0, 0x101420d0, 0x90a0b8c0);
        Art_Bar(dl, 126, 60, 204, 70, k, color);
        /* Notches; a lightning bolt over its end */
        for (int i = 1; i < 4; ++i)
            Art_Fill(dl, 126 + i * 19.5f, 61, 127 + i * 19.5f, 69, 0x00000060);
        Art_Glow(dl, 119, 65, 13, (color & 0xffffff00) | 0x80);
        Art_Badge(dl, ART_BOLT, 119, 65, 11, (color == 0x50d050ff) ? 0xffe040ff : color);
    }

    /* YOU DIED */
    if (Pack_Running(CHAOS_YOU_DIED) && sArc.diedLeft)
    {
        t = DIED_TIME - sArc.diedLeft;
        a = (t < 20) ? t * 12 : (sArc.diedLeft < 15) ? sArc.diedLeft * 16 : 240;
        if (a > 240)
            a = 240;
        /* A dark band fading out above and below, the words growing slowly */
        Art_Gradient(dl, 0, 76, SCREEN_W, 96, 0x00000000, (u32)(a * 7 / 8));
        Art_Fill(dl, 0, 96, SCREEN_W, 144, (u32)(a * 7 / 8));
        Art_Gradient(dl, 0, 144, SCREEN_W, 164, (u32)(a * 7 / 8), 0x00000000);
        w = 40.f + t * 0.08f;
        Art_Text(dl, 160 - Art_TextWidth("YOU DIED", w) * 0.5f, 120 - w * 0.5f, "YOU DIED", 0x98100c00 | (u32)a, w, ART_SHADOW);
    }

    /* Dodge Master: the window still open */
    if (Pack_Running(CHAOS_DODGE_MASTER) && sArc.wasRolling)
        Art_Center(dl, 196, "i-frames", 0x90ff90e0, 16.f, ART_TITLE);

}

static int Arcade_WantsLink(void)
{
    return sArc.crateStep || sArc.boltLeft || Pack_Running(CHAOS_STAR_POWER);
}

static void Arcade_LinkMatrix(Actor* link, PlayState* play)
{
    int t;
    f32 y;

    if (sArc.crateStep >= CRATE_FALL)
    {
        t = sArc.crateStep - CRATE_FALL;
        if (t < CRATE_SQUASH)
            y = 0.15f;
        else if (t >= CRATE_SQUASH + CRATE_SPRING)
            y = 1.f;
        else
            y = 1.f + Math_SinS((s16)((t - CRATE_SQUASH) * 0x2000)) * 0.35f;
        Matrix_Scale(1.f + (1.f - y) * 0.5f, y, 1.f + (1.f - y) * 0.5f, MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_STAR_POWER))
        Plus_LinkLights(play, kPackColors[(gChaosState.ticks >> 1) & 7]);
}

/*
 * The hooks
 */
static int Arcade_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SNEAKY_BOMB:
    case CHAOS_FALLING_CRATE:
    case CHAOS_SHADOW_HAND:
        return link && Pack_Standing(link);
    case CHAOS_GOOMBA_STOMP:
    case CHAOS_STAR_POWER:
    case CHAOS_LIGHTNING_BOLT:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Arcade_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SHADOW_HAND:
        sArc.shadow = 0;
        sArc.grabbed = 0;
        break;
    case CHAOS_YOU_DIED:
        sArc.diedLeft = 0;
        break;
    case CHAOS_STAMINA_BAR:
        sArc.stamina = STAMINA_MAX;
        sArc.restLeft = 0;
        break;
    case CHAOS_STAR_POWER:
        sArc.starSound = 0;
        break;
    case CHAOS_LIGHTNING_BOLT:
        Arcade_Bolt(play);
        break;
    }
}

static void Arcade_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SHADOW_HAND:
        sArc.shadow = 0;
        break;
    case CHAOS_YOU_DIED:
        sArc.diedLeft = 0;
        break;
    case CHAOS_STAMINA_BAR:
        sArc.restLeft = 0;
        break;
    case CHAOS_STAR_POWER:
        if (link && link->invincibilityTimer < 0)
            link->invincibilityTimer = 0;
        break;
    }
}

static int Arcade_Fire(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_SNEAKY_BOMB:
        return Arcade_SneakyBomb(play, link);
    case CHAOS_FALLING_CRATE:
        if (!Pack_Standing(link) || sArc.crateStep)
            return 0;
        sArc.crateStep = 1;
        return 1;
    }
    return -1;
}

static void Arcade_NewScene(void)
{
    sArc.crateStep = 0;
    sArc.shadow = 0;
    sArc.grabbed = 0;
    sArc.diedLeft = 0;
    sArc.restLeft = 0;
    sArc.boltLeft = 0;
    sArc.scaledCount = 0;
}

static int Arcade_Busy(void)
{
    return sArc.crateStep != 0;
}

const ChaosPart kPlusArcade = {
    .canPick    = Arcade_CanPick,
    .start      = Arcade_Start,
    .fire       = Arcade_Fire,
    .busy       = Arcade_Busy,
    .end        = Arcade_End,
    .update     = Arcade_Update,
    .newScene   = Arcade_NewScene,
    .preDraw    = Arcade_PreDraw,
    .postDraw   = Arcade_PostDraw,
    .drawHud    = Arcade_DrawHud,
    .wantsLink  = Arcade_WantsLink,
    .linkMatrix = Arcade_LinkMatrix,
    .drawWorld  = Arcade_DrawWorld,
};
