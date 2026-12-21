/*
 * Fork: Chaos Mode's effect pack "Plus" (see plus_local.h): what comes from
 * other games. Minecraft's creepers and hunger (sky.c), cartoon crates, the
 * Wallmasters' shadow, Dark Souls' death screen, stamina and dodge rolls,
 * Mario's fall damage, jumps, stomps, stars and lightning, and Thick Skin
 * (the other damage effect beside Dodge Master).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Plus/plus_local.h"

#define SFX_THUNDER     0x282e          /* NA_SE_EV_LIGHTNING */
#define CRATE_FALL      15
#define CRATE_SQUASH    (FPS + 10)
#define CRATE_SPRING    8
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
    s16             boltX[3];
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
    PlaySound(SFX_FUSE);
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
            Pack_Particle(&pos, &vel, PART_SMOKE, 18, 0x9a6a3ac0);
        }
    }
    if (sArc.crateStep >= CRATE_FALL + CRATE_SQUASH + CRATE_SPRING)
        sArc.crateStep = 0;
}

/*
 * Shadow Hand
 */
static void Arcade_Shadow(PlayState* play, Player* link, Input* input)
{
    if (sArc.grabbed)
        return;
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
    ChaosScreen_Flash(6);
    PlaySound(SFX_THUNDER);
    sArc.boltLeft = 10;
    for (int i = 0; i < 3; ++i)
        sArc.boltX[i] = 40 + Pack_Rand(SCREEN_W - 80);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a))
            Plus_Stun(a, 3 * FPS, COLOR_GRAY, 0);
    }
}

static void Arcade_Update(PlayState* play, Player* link)
{
    Input* input;
    u8* wait;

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

static void Arcade_DrawCrate(Gfx** dl, int x, int y, int half)
{
    Pack_Box(dl, x - half, y - half, x + half, y + half, 0xa8743cff, 0x4a2a10ff);
    Pack_Rect(dl, x - half + 2, y - 1, x + half - 2, y + 1, 0x5a3a1aff);
    Pack_Rect(dl, x - 1, y - half + 2, x + 1, y + half - 2, 0x5a3a1aff);
    Pack_Rect(dl, x - half + 2, y - half + 2, x + half - 2, y - half + 4, 0xc8944cff);
}

static void Arcade_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    int half;
    int top;
    int a;
    int t;

    link = GET_PLAYER(play);
    if (!link)
        return;

    /* Falling Crate: from the top of the screen onto his head */
    if (sArc.crateStep && sArc.crateStep < CRATE_FALL + CRATE_SQUASH)
    {
        pos = link->actor.world.pos;
        pos.y += (sArc.crateStep < CRATE_FALL) ? 75.f : 20.f;
        if (Pack_Project(play, &pos, &x, &y, &w))
        {
            half = Plus_Pixels(18.f, w);
            if (half < 4)
                half = 4;
            if (half > 60)
                half = 60;
            top = (int)y - half;
            if (sArc.crateStep < CRATE_FALL)
                top = -2 * half + (top + 2 * half) * sArc.crateStep / CRATE_FALL;
            Arcade_DrawCrate(dl, (int)x, top + half, half);
        }
    }

    /* Shadow Hand: the shadow under him, darker and wider */
    if (Pack_Running(CHAOS_SHADOW_HAND) && sArc.shadow > 10)
    {
        pos = link->actor.world.pos;
        if (Pack_Project(play, &pos, &x, &y, &w))
        {
            half = Plus_Pixels(10.f + 40.f * sArc.shadow / SHADOW_GRAB, w);
            if (half > 120)
                half = 120;
            a = 0x40 + 0x90 * sArc.shadow / SHADOW_GRAB;
            Plus_Ellipse(dl, (int)x, (int)y, half, half / 3 + 1, 0x10001000 | (u32)a);
            if (sArc.shadow > SHADOW_GRAB / 2)
            {
                /* Fingers */
                for (int i = -2; i <= 2; ++i)
                    Pack_Rect(dl, (int)x + i * half / 3 - 1, (int)y - half / 3 - half / 4, (int)x + i * half / 3 + 2, (int)y, 0x100010c0);
            }
        }
    }

    /* Lightning Bolt: three jagged bolts from the top */
    if (sArc.boltLeft)
    {
        for (int i = 0; i < 3; ++i)
        {
            x = sArc.boltX[i];
            for (int s = 0; s < 10; ++s)
            {
                t = s * 20;
                x += ((s + i) & 1) ? 10.f : -8.f;
                Pack_Rect(dl, (int)x - 2, t, (int)x + 2, t + 21, 0xffffa0ff);
            }
        }
    }

    /* Stamina Bar */
    if (Pack_Running(CHAOS_STAMINA_BAR))
    {
        Pack_Box(dl, 26, 58, 130, 66, 0x00000080, 0x000000ff);
        if (sArc.restLeft)
            Pack_Rect(dl, 27, 59, 129, 65, (gChaosState.ticks & 4) ? 0xe03020ff : 0x801010ff);
        else
            Pack_Rect(dl, 27, 59, 27 + 102 * sArc.stamina / STAMINA_MAX, 65, 0x40c040ff);
    }

    /* YOU DIED */
    if (Pack_Running(CHAOS_YOU_DIED) && sArc.diedLeft)
    {
        t = DIED_TIME - sArc.diedLeft;
        a = (t < 20) ? t * 12 : (sArc.diedLeft < 15) ? sArc.diedLeft * 16 : 240;
        if (a > 240)
            a = 240;
        Pack_Rect(dl, 0, 92, SCREEN_W, 148, (u32)(a * 3 / 4));
        Plus_BigCentered(dl, 102, "YOU DIED", 0xb01010ff & (0xffffff00 | (u32)a), 3);
    }

    /* Dodge Master: the window still open */
    if (Pack_Running(CHAOS_DODGE_MASTER) && sArc.wasRolling)
        Plus_TextCentered(dl, 200, "i-frames", 0x80ff80c0);

}

static int Arcade_WantsLink(void)
{
    return sArc.crateStep >= CRATE_FALL || Pack_Running(CHAOS_STAR_POWER);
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

const PlusPart kPlusArcade = {
    Arcade_CanPick,
    Arcade_Start,
    Arcade_End,
    Arcade_Fire,
    Arcade_Update,
    Arcade_NewScene,
    Arcade_PreDraw,
    Arcade_PostDraw,
    Arcade_DrawHud,
    Arcade_WantsLink,
    Arcade_LinkMatrix,
    Arcade_Busy,
};
