/*
 * Fork: Chaos Mode, weapons: arrows and seeds, explosions, ammo, and what
 * happens when an enemy is hit.
 *
 * Shots: an arrow or seed in flight is an EnArrow with no parent (while it is
 * on the bow, the player is its parent). Each one is followed from the frame
 * it is shot: it has landed when it is gone, stopped, or much slower (it hit
 * an enemy and bounced off). This runs before the actors' update, so what is
 * seen is where they were at the end of the last frame.
 *
 * Arrows this module shoots itself (Rapid Fire's extra arrows, Flamethrower,
 * Ignite, Smart Bomb) are kept in a list: they never make bursts or recoil
 * of their own.
 *
 * Hits: each enemy's health is kept from frame to frame. Less health is a
 * hit, none left is a kill.
 *
 * Pack BasicWorld (see Custom_Chaos_Basic/basic_local.h).
 */
#include "../Custom_Chaos_Basic/basic_local.h"
#include <combo/effect.h>

#define MAX_SHOTS       12
#define MAX_OURS        16
#define MAX_FOES        48
#define MAX_CUCCOS      4
#define MAX_GOLD        24

#define BOOM_COOLDOWN   (3 * FPS / 2)   /* Explosive Combat: one explosion per enemy every 1.5 seconds */
#define RELOAD_FRAMES   (3 * FPS / 2)   /* One Bullet: the next one is ready 1.5 seconds after a shot */
#define FORCE_RANGE     400.f
#define STRIKE_MARKS    4               /* Airstrike: explosions marked on the ground ahead */
#define AIM_TURN        0x0c00          /* Auto-Aim: how fast an arrow turns, each frame */
#define AIMBOT_TURN     0x0300

#define DROP_GREEN      0x00
#define DROP_BLUE       0x01

#if defined(GAME_OOT)
# define ARROW_NUT          10
# define AMMO_SLOTS         4
#else
# define ARROW_NUT          8
# define AMMO_SLOTS         3
#endif

typedef struct
{
    Actor*  actor;
    Vec3f   pos;            /* Where it was last seen */
    f32     speed;          /* Its speed when shot */
    u8      frames;
    u8      ours;
}
CombatShot;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      health;
    u8      cooldown;
    u8      seen;
}
CombatFoe;

typedef struct
{
    Actor*  actor;
    Vec3f   vel;
    u8      left;
}
CombatCucco;

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

/* Midas Touch: an enemy turned gold */
typedef struct
{
    Actor*          actor;
    s16             id;
}
CombatGold;

/* An enemy drawn as metal this frame: gold, or Iron Enemies' iron */
typedef struct
{
    Actor*          actor;
    ActorDrawFunc   draw;           /* Its own, while it is drawn with Combat_MetalDraw */
    u8              gold;
}
CombatMetal;

static struct
{
    CombatShot  shots[MAX_SHOTS];
    u8          shotCount;
    Actor*      ours[MAX_OURS];
    u8          oursIndex;

    CombatFoe   foes[MAX_FOES];
    u8          foeCount;

    /* Rapid Fire: the ammo it can't go below */
    u8          ammoKeep[AMMO_SLOTS];
    /* One Bullet: the ammo held back, and the reload */
    u8          reserve[AMMO_SLOTS];
    u8          reserveOn;
    u8          reload[AMMO_SLOTS];

    /* Flamethrower: the sword was swinging last frame */
    u8          swinging;

    /* Rainbow Sword: the trails' own colors */
    u8          blureSaved;
    u8          blureColors[3][24];

    /* Airstrike: explosions left, frames to the next, where, and the ground
     * under the next few (how many of them are looked up) */
    u8          strikeLeft;
    u8          strikeWait;
    u8          strikeSeen;
    s16         strikeYaw;
    Vec3f       strikePos;
    f32         strikeFloor[STRIKE_MARKS];

    CombatCucco cuccos[MAX_CUCCOS];

    CombatGold  gold[MAX_GOLD];
    u8          goldCount;
    CombatMetal metal[MAX_GOLD];
    u8          metalCount;

    /* Auto-Aim: the enemy the next shot goes for */
    Vec3f       aimPos;
    u8          aimOn;
}
sCombat;

/* Gold: a gold glare and gold light; iron: a cold one */
static Lights1 sCombatGoldLights = gdSPDefLights1(0x70, 0x50, 0x08, 0xff, 0xd0, 0x40, 0x28, 0x50, 0x28);
static Lights1 sCombatIronLights = gdSPDefLights1(0x30, 0x36, 0x44, 0xe8, 0xf0, 0xff, 0x28, 0x50, 0x28);

/* What shows them (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_EXPLOSIVE_COMBAT,   SIGN_AIR + ART_FLAME,       6,  { 0, 8, 0 },    0,          0xff8030e0 },
    { CHAOS_EXPLOSIVE_KILLS,    SIGN_AIR + ART_FLAME,       6,  { 0, 8, 0 },    0,          0xff8030e0 },
    { CHAOS_FLAMETHROWER,       SIGN_AIR + ART_FLAME,       9,  { 0, 12, 0 },   0,          0xffa040ff },
    { CHAOS_MIDAS_TOUCH,        SIGN_AIR + ART_SPARK,       9,  { 0, 5, 0 },    0,          0xffe060ff },
    { CHAOS_MIDAS_TOUCH,        SIGN_GLOW,                  46, { 0 },          0x402800ff, 0xffd04878 },
    { CHAOS_USE_THE_FORCE,      SIGN_AIR + ART_SPARK,       7,  { 0, 3, 0 },    0,          0x80c0ffff },
    { CHAOS_AIMBOT_ENEMIES,     SIGN_ENEMIES | SIGN_GLOW,   0,  { 0 },          0x400000ff, 0xff403090 },
};

static const u8 kAmmoSlots[AMMO_SLOTS] = {
    ITS_NATIVE_BOMBS,
    ITS_NATIVE_BOMBCHU,
    ITS_NATIVE_BOW,
#if defined(GAME_OOT)
    ITS_OOT_SLINGSHOT,
#endif
};

/*
 * Helpers
 */
static int Combat_Exists(PlayState* play, Actor* actor, int cat)
{
    for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
    {
        if (a == actor)
            return a->update != NULL;
    }
    return 0;
}

static int Combat_Ours(Actor* actor)
{
    for (int i = 0; i < MAX_OURS; ++i)
    {
        if (sCombat.ours[i] == actor)
            return 1;
    }
    return 0;
}

static Actor* Combat_Shoot(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params)
{
    Actor* arrow;

    arrow = ChaosFx_Arrow(play, pos, pitch, yaw, params);
    if (arrow)
    {
        sCombat.ours[sCombat.oursIndex] = arrow;
        sCombat.oursIndex = (sCombat.oursIndex + 1) % MAX_OURS;
    }
    return arrow;
}

/* An arrow from `from` to the actor's middle */
static void Combat_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
{
    Vec3f from;
    Vec3f to;
    s16 yaw;
    s16 pitch;

    to = target->focus.pos;
    yaw = target->yawTowardsPlayer;
    from.x = to.x + back * Math_SinS(yaw);
    from.y = to.y + 10.f;
    from.z = to.z + back * Math_CosS(yaw);
    pitch = Math_Vec3f_Pitch(&from, &to);
    Combat_Shoot(play, &from, -pitch, Math_Vec3f_Yaw(&from, &to), params);
}

static u8 Combat_AmmoMax(int i)
{
    switch (kAmmoSlots[i])
    {
    case ITS_NATIVE_BOMBS:
        return kMaxBombs[gSave.info.inventory.upgrades.bombBag];
    case ITS_NATIVE_BOMBCHU:
        return gMaxBombchu;
    case ITS_NATIVE_BOW:
        return kMaxArrows[gSave.info.inventory.upgrades.quiver];
    default:
        return kMaxSeeds[gSave.info.inventory.upgrades.bulletBag];
    }
}

static u8* Combat_Ammo(int i)
{
    if (gSave.info.inventory.items[kAmmoSlots[i]] == ITEM_NONE)
        return NULL;
    return (u8*)&gSave.info.inventory.ammo[kAmmoSlots[i]];
}

static int Combat_HasAmmo(void)
{
    u8* ammo;

    for (int i = 0; i < AMMO_SLOTS; ++i)
    {
        ammo = Combat_Ammo(i);
        if (ammo && *ammo > 1)
            return 1;
    }
    return 0;
}

static int Combat_HasShots(void)
{
#if defined(GAME_OOT)
    return gSave.info.inventory.items[ITS_NATIVE_BOW] != ITEM_NONE || gSave.info.inventory.items[ITS_OOT_SLINGSHOT] != ITEM_NONE;
#else
    return gSave.info.inventory.items[ITS_NATIVE_BOW] != ITEM_NONE;
#endif
}

/*
 * One Bullet: one of each at a time. What is held back comes back whenever
 * the player doesn't have control (the game could save) and when it ends
 */
static void Combat_ReserveRestore(void)
{
    u8* ammo;
    u16 total;

    if (!sCombat.reserveOn)
        return;
    for (int i = 0; i < AMMO_SLOTS; ++i)
    {
        ammo = Combat_Ammo(i);
        if (ammo)
        {
            total = *ammo + sCombat.reserve[i];
            if (total > Combat_AmmoMax(i))
                total = Combat_AmmoMax(i);
            *ammo = (u8)total;
        }
        sCombat.reserve[i] = 0;
    }
    sCombat.reserveOn = 0;
}

static void Combat_ReserveApply(void)
{
    u8* ammo;

    sCombat.reserveOn = 1;
    for (int i = 0; i < AMMO_SLOTS; ++i)
    {
        ammo = Combat_Ammo(i);
        if (!ammo)
            continue;
        if (*ammo > 1)
        {
            /* More picked up: held back too */
            sCombat.reserve[i] += *ammo - 1;
            *ammo = 1;
        }
        else if (*ammo == 0 && sCombat.reserve[i])
        {
            /* Shot: the next one after a reload */
            if (++sCombat.reload[i] >= RELOAD_FRAMES)
            {
                sCombat.reserve[i]--;
                *ammo = 1;
                sCombat.reload[i] = 0;
            }
        }
    }
}

/* Rapid Fire: ammo never goes down */
static void Combat_KeepAmmo(void)
{
    u8* ammo;

    for (int i = 0; i < AMMO_SLOTS; ++i)
    {
        ammo = Combat_Ammo(i);
        if (!ammo)
            continue;
        if (*ammo < sCombat.ammoKeep[i])
            *ammo = sCombat.ammoKeep[i];
        else
            sCombat.ammoKeep[i] = *ammo;
    }
}

/*
 * Shots
 */
static void Combat_Landed(PlayState* play, const Vec3f* pos)
{
    if (ChaosFx_Running(CHAOS_EXPLOSIVE_ARROWS))
        ChaosFx_Explode(play, pos);
}

static Actor* Combat_NearestEnemy(PlayState* play, const Vec3f* pos, s16 yaw, f32 range)
{
    Actor* best;
    f32 bestDist;
    f32 d;
    s16 diff;

    best = NULL;
    bestDist = range;
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a))
            continue;
        diff = Math_Vec3f_Yaw(pos, &a->focus.pos) - yaw;
        if (diff > 0x3000 || diff < -0x3000)
            continue;
        d = Math_Vec3f_DistXYZ(pos, &a->focus.pos);
        if (d < bestDist)
        {
            bestDist = d;
            best = a;
        }
    }
    return best;
}

/* Auto-Aim: the arrow turns toward the closest enemy ahead of it */
static void Combat_Steer(PlayState* play, Actor* arrow)
{
    Actor* target;
    s16 yaw;
    s16 diff;
    f32 dist;
    f32 frames;

    target = Combat_NearestEnemy(play, &arrow->world.pos, arrow->world.rot.y, 1500.f);
    if (!target)
        return;
    yaw = Math_Vec3f_Yaw(&arrow->world.pos, &target->focus.pos);
    diff = yaw - arrow->world.rot.y;
    if (diff > AIM_TURN)
        diff = AIM_TURN;
    if (diff < -AIM_TURN)
        diff = -AIM_TURN;
    arrow->world.rot.y += diff;
    arrow->shape.rot.y = arrow->world.rot.y;

    /* Up or down to the enemy's height by the time it gets there */
    dist = Math_Vec3f_DistXZ(&arrow->world.pos, &target->focus.pos);
    frames = (arrow->speed > 1.f) ? dist / arrow->speed : 1.f;
    if (frames < 1.f)
        frames = 1.f;
    arrow->velocity.y = (target->focus.pos.y - arrow->world.pos.y) / frames - arrow->gravity;
}

static void Combat_CuccoShot(PlayState* play, Actor* arrow)
{
    CombatCucco* c;
    Actor* niw;

    for (int i = 0; i < MAX_CUCCOS; ++i)
    {
        c = &sCombat.cuccos[i];
        if (c->left)
            continue;
        niw = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_NIW, arrow->world.pos.x, arrow->world.pos.y, arrow->world.pos.z, 0, arrow->world.rot.y, 0, 0);
        if (!niw)
            return;
        c->actor = niw;
        c->vel.x = 25.f * Math_SinS(arrow->world.rot.y);
        c->vel.y = 4.f;
        c->vel.z = 25.f * Math_CosS(arrow->world.rot.y);
        c->left = 15;
        Actor_Kill(arrow);
        PlaySound(0x2812);  /* NA_SE_EV_CHICKEN_CRY_A */
        return;
    }
}

/* Cucco Cannon: the cuccos fly the arrow's way for a while, then they are cuccos */
static void Combat_UpdateCuccos(PlayState* play)
{
    CombatCucco* c;
    CollisionPoly* poly;
    Vec3f to;
    Vec3f hit;
    s32 bgId;

    for (int i = 0; i < MAX_CUCCOS; ++i)
    {
        c = &sCombat.cuccos[i];
        if (!c->left)
            continue;
        if (!Combat_Exists(play, c->actor, c->actor->category))
        {
            c->left = 0;
            continue;
        }
        c->left--;
        to.x = c->actor->world.pos.x + c->vel.x;
        to.y = c->actor->world.pos.y + c->vel.y;
        to.z = c->actor->world.pos.z + c->vel.z;
        if (BgCheck_EntityLineTest1(&play->colCtx, &c->actor->world.pos, &to, &hit, &poly, 1, 1, 1, 1, &bgId))
        {
            c->left = 0;
            continue;
        }
        c->actor->world.pos = to;
        c->actor->velocity.y = 0.f;
        c->vel.y -= 0.4f;
    }
}

static void Combat_NewShot(PlayState* play, Player* link, Actor* arrow)
{
    s16 params;

    params = arrow->params;

    if (ChaosFx_Running(CHAOS_CUCCO_CANNON) && params != ARROW_NUT)
    {
        Combat_CuccoShot(play, arrow);
        return;
    }
    if (ChaosFx_Running(CHAOS_RAPID_FIRE) && (params <= ARROW_PLAIN || params == ARROW_SEEDS))
    {
        /* Two more, a little to each side */
        Combat_Shoot(play, &arrow->world.pos, arrow->world.rot.x, arrow->world.rot.y + 0x400, params);
        Combat_Shoot(play, &arrow->world.pos, arrow->world.rot.x, arrow->world.rot.y - 0x400, params);
    }
    if (ChaosFx_Running(CHAOS_HEAVY_RECOIL) && params != ARROW_NUT)
    {
        ChaosLink_Fling(arrow->world.rot.y + 0x8000, 9.f, 8);
        Pack_Burst(&arrow->world.pos, PART_SMOKE, 8, 4.f, 0xe0d8c8e0);
        PlaySound(SFX_EXPLOSION);
    }
}

static int Combat_ShotEffects(void)
{
    return ChaosFx_Running(CHAOS_EXPLOSIVE_ARROWS) || ChaosFx_Running(CHAOS_RAPID_FIRE) || ChaosFx_Running(CHAOS_AUTO_AIM)
        || ChaosFx_Running(CHAOS_HEAVY_RECOIL) || ChaosFx_Running(CHAOS_CUCCO_CANNON);
}

static void Combat_UpdateShots(PlayState* play, Player* link)
{
    CombatShot* s;
    Actor* a;
    int n;
    int known;
    int landed;

    /* The ones followed: landed? */
    n = 0;
    for (int i = 0; i < sCombat.shotCount; ++i)
    {
        s = &sCombat.shots[i];
        a = s->actor;
        if (!Combat_Exists(play, a, ACTORCAT_ITEMACTION) || a->id != ACTOR_EN_ARROW)
            landed = 1;
        else if (a->speed < s->speed * 0.6f || (s->frames && a->world.pos.x == s->pos.x && a->world.pos.y == s->pos.y && a->world.pos.z == s->pos.z))
        {
            landed = 1;
            s->pos = a->world.pos;
        }
        else
            landed = 0;
        if (landed)
        {
            Combat_Landed(play, &s->pos);
            continue;
        }
        s->pos = a->world.pos;
        if (s->frames < 255)
            s->frames++;
        if (ChaosFx_Running(CHAOS_AUTO_AIM))
            Combat_Steer(play, a);
        if (ChaosFx_Running(CHAOS_EXPLOSIVE_ARROWS) || ChaosFx_Running(CHAOS_AUTO_AIM))
        {
            /* A burning fuse behind it, or a guiding light */
            Vec3f still = { 0.f, 0.f, 0.f };

            Pack_Particle(&a->world.pos, &still, ChaosFx_Running(CHAOS_EXPLOSIVE_ARROWS) ? PART_FLAME : PART_STAR, 9,
                ChaosFx_Running(CHAOS_EXPLOSIVE_ARROWS) ? 0xff9030ff : 0x70e0ffff);
        }
        sCombat.shots[n++] = *s;
    }
    sCombat.shotCount = n;

    /* New ones: off the bow (no parent), already flying */
    for (a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_ARROW || a->parent || !a->update || a->speed <= 0.f)
            continue;
        known = 0;
        for (int i = 0; i < sCombat.shotCount; ++i)
        {
            if (sCombat.shots[i].actor == a)
            {
                known = 1;
                break;
            }
        }
        if (known || sCombat.shotCount >= MAX_SHOTS)
            continue;
        s = &sCombat.shots[sCombat.shotCount++];
        s->actor = a;
        s->pos = a->world.pos;
        s->speed = a->speed;
        s->frames = 0;
        s->ours = Combat_Ours(a);
        if (!s->ours)
            Combat_NewShot(play, link, a);
    }
}

/*
 * Enemies' projectiles (Aimbot Enemies): Deku Scrubs' nuts and Octoroks' rocks
 */
static void Combat_Aimbot(PlayState* play, Player* link)
{
    s16 diff;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (!a->update || !(a->id == ACTOR_EN_NUTSBALL || (a->id == ACTOR_EN_OKUTA && a->params == 0x10)))
            continue;
        diff = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos) - a->world.rot.y;
        if (diff > AIMBOT_TURN)
            diff = AIMBOT_TURN;
        if (diff < -AIMBOT_TURN)
            diff = -AIMBOT_TURN;
        a->world.rot.y += diff;
    }
}

/*
 * Hits on enemies
 */
static void Combat_MetalDraw(Actor* actor, PlayState* play)
{
    CombatMetal* m;

    for (int i = 0; i < sCombat.metalCount; ++i)
    {
        m = &sCombat.metal[i];
        if (m->actor != actor)
            continue;
        if (m->gold)
            K3_Tint(play, 255, 200, 40, 1500, &sCombatGoldLights);
        else
            K3_Tint(play, 150, 162, 184, 1700, &sCombatIronLights);
        m->draw(actor, play);
        K3_TintEnd(play);
        return;
    }
}

/* Midas Touch: an enemy Link hits stays gold while the effect lasts */
static int Combat_Gilded(Actor* a)
{
    for (int i = 0; i < sCombat.goldCount; ++i)
    {
        if (sCombat.gold[i].actor == a && sCombat.gold[i].id == a->id)
            return 1;
    }
    return 0;
}

static void Combat_Gild(Actor* a)
{
    CombatGold* g;

    if (Combat_Gilded(a) || sCombat.goldCount >= MAX_GOLD)
        return;
    g = &sCombat.gold[sCombat.goldCount++];
    g->actor = a;
    g->id = a->id;
}

static void Combat_Midas(PlayState* play, Actor* a)
{
    static Color_RGBA8 kGold = { 255, 220, 60, 255 };
    static Color_RGBA8 kGoldEnv = { 255, 160, 0, 255 };
    Vec3f vel;
    Vec3f accel = { 0.f, -0.1f, 0.f };

    for (int i = 0; i < 6; ++i)
    {
        vel.x = ChaosFx_RandF(-3.f, 3.f);
        vel.y = ChaosFx_RandF(1.f, 4.f);
        vel.z = ChaosFx_RandF(-3.f, 3.f);
        EffectSsKiraKira_SpawnDispersed(play, &a->focus.pos, &vel, &accel, &kGold, &kGoldEnv, 2000, 16);
    }
    Combat_Gild(a);
    Item_DropCollectible(play, &a->world.pos, ChaosFx_Rand(3) ? DROP_GREEN : DROP_BLUE);
    PlaySound(0x4803);  /* NA_SE_SY_GET_RUPY */
}

static void Combat_Hit(PlayState* play, CombatFoe* f, Actor* a, int killed)
{
    if (ChaosFx_Running(CHAOS_MIDAS_TOUCH))
        Combat_Midas(play, a);
    if (killed && ChaosFx_Running(CHAOS_EXPLOSIVE_KILLS))
    {
        ChaosFx_Explode(play, &a->world.pos);
        f->cooldown = BOOM_COOLDOWN;
    }
    else if (ChaosFx_Running(CHAOS_EXPLOSIVE_COMBAT) && !f->cooldown)
    {
        ChaosFx_Explode(play, &a->focus.pos);
        f->cooldown = BOOM_COOLDOWN;
    }
}

static void Combat_UpdateFoes(PlayState* play)
{
    CombatFoe* f;
    int found;
    int n;

    for (int i = 0; i < sCombat.foeCount; ++i)
        sCombat.foes[i].seen = 0;

    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!a->update)
            continue;
        found = 0;
        for (int i = 0; i < sCombat.foeCount; ++i)
        {
            f = &sCombat.foes[i];
            if (f->actor != a || f->id != a->id)
                continue;
            found = 1;
            f->seen = 1;
            if (f->cooldown)
                f->cooldown--;
            if (a->colChkInfo.health < f->health && gChaosState.ctrl)
                Combat_Hit(play, f, a, a->colChkInfo.health == 0);
            f->health = a->colChkInfo.health;
            break;
        }
        if (!found && sCombat.foeCount < MAX_FOES)
        {
            f = &sCombat.foes[sCombat.foeCount++];
            f->actor = a;
            f->id = a->id;
            f->health = a->colChkInfo.health;
            f->cooldown = 0;
            f->seen = 1;
        }
    }

    n = 0;
    for (int i = 0; i < sCombat.foeCount; ++i)
    {
        if (sCombat.foes[i].seen)
            sCombat.foes[n++] = sCombat.foes[i];
    }
    sCombat.foeCount = n;
}

static int Combat_FoeEffects(void)
{
    return ChaosFx_Running(CHAOS_EXPLOSIVE_COMBAT) || ChaosFx_Running(CHAOS_EXPLOSIVE_KILLS) || ChaosFx_Running(CHAOS_MIDAS_TOUCH);
}

/*
 * The sword
 */
static s8 Combat_SwordState(Player* link)
{
    return link->meleeWeaponState;
}

/* Flamethrower: each new swing shoots three burning arrows ahead */
static void Combat_Flame(PlayState* play, Player* link)
{
    Vec3f pos;
    s8 state;

    state = Combat_SwordState(link);
    if (state && !sCombat.swinging)
    {
        pos = link->actor.world.pos;
        pos.y += 35.f;
        for (int i = -1; i <= 1; ++i)
            Combat_Shoot(play, &pos, 0, link->actor.shape.rot.y + i * 0x600, ARROW_LIT);
        /* A breath of fire ahead */
        for (int i = 0; i < 12; ++i)
        {
            s16 yaw = link->actor.shape.rot.y + (s16)ChaosFx_RandF(-0x1000, 0x1000);
            f32 speed = ChaosFx_RandF(3.f, 9.f);
            Vec3f vel;

            vel.x = speed * Math_SinS(yaw);
            vel.y = ChaosFx_RandF(-0.5f, 1.5f);
            vel.z = speed * Math_CosS(yaw);
            Pack_Particle(&pos, &vel, PART_FLAME, 10 + ChaosFx_Rand(8), (i & 1) ? 0xffb040ff : 0xff6020ff);
        }
    }
    sCombat.swinging = (state != 0);
}

/* The colors of a sword trail (EffectBlure, same layout in both games) */
typedef struct
{
    u8          unk_000[0x18E];
    u8          p1StartColor[16];   /* 0x18E: p1/p2 start, p1/p2 end */
    u8          unk_19E[4];
    Color_RGBA8 altPrimColor;       /* 0x1A2 */
    Color_RGBA8 altEnvColor;        /* 0x1A6 */
}
ChaosBlure;

static ChaosBlure* Combat_Blure(Player* link, int i)
{
#if defined(GAME_OOT)
    return (i == 0) ? Effect_GetByIndex(link->meleeWeaponEffectIndex) : NULL;
#else
    /* The third is the Goron's tire marks, not a trail */
    return (i < 2) ? Effect_GetByIndex(link->meleeWeaponEffectIndex[i]) : NULL;
#endif
}

static void Combat_RainbowRestore(Player* link)
{
    ChaosBlure* b;

    if (!sCombat.blureSaved || !link)
        return;
    for (int i = 0; i < 3; ++i)
    {
        b = Combat_Blure(link, i);
        if (b)
        {
            memcpy(b->p1StartColor, sCombat.blureColors[i], 16);
            memcpy(&b->altPrimColor, sCombat.blureColors[i] + 16, 8);
        }
    }
    sCombat.blureSaved = 0;
}

static void Combat_Rainbow(Player* link)
{
    ChaosBlure* b;
    s16 hue;
    u8 c[3];

    hue = (s16)(gChaosState.ticks * 0x800);
    for (int i = 0; i < 3; ++i)
        c[i] = (u8)(127.f + Math_SinS(hue + i * 0x5555) * 127.f);
    for (int i = 0; i < 3; ++i)
    {
        b = Combat_Blure(link, i);
        if (!b)
            continue;
        if (!sCombat.blureSaved)
        {
            memcpy(sCombat.blureColors[i], b->p1StartColor, 16);
            memcpy(sCombat.blureColors[i] + 16, &b->altPrimColor, 8);
        }
        for (int k = 0; k < 4; ++k)
        {
            u8* color = b->p1StartColor + k * 4;
            color[0] = c[(k + 0) % 3];
            color[1] = c[(k + 1) % 3];
            color[2] = c[(k + 2) % 3];
        }
        b->altPrimColor.r = b->altEnvColor.r = c[0];
        b->altPrimColor.g = b->altEnvColor.g = c[1];
        b->altPrimColor.b = b->altEnvColor.b = c[2];
    }
    sCombat.blureSaved = 1;
}

/*
 * Use the Force: R held pushes the enemies ahead away
 */
static void Combat_Force(PlayState* play, Player* link)
{
    s16 yaw;
    s16 diff;
    f32 d;
    f32 push;

    if (!(play->state.input[0].cur.button & R_TRIG))
        return;
    /* A wave of it, the way he faces */
    Pack_Sign(NULL, SIGN_ARROWS, 95.f, link->actor.shape.rot.y, 0x3070ffff, 0xc0e8ffd0);
    Pack_Sign(NULL, SIGN_WAVE, 60.f, 0, 0x082048ff, 0x80c0ffd0);
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a))
            continue;
        d = a->xzDistToPlayer;
        yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
        diff = yaw - link->actor.shape.rot.y;
        if (d > FORCE_RANGE || diff > 0x2000 || diff < -0x2000)
            continue;
        push = 9.f * (1.f - d / FORCE_RANGE) + 2.f;
        Pack_Sign(a, SIGN_GLOW, 60.f, 0, 0x082048ff, 0x80c0ffc0);
        a->world.pos.x += push * Math_SinS(yaw);
        a->world.pos.z += push * Math_CosS(yaw);
    }
}

/*
 * Airstrike: a line of explosions toward Link and past him
 */
static void Combat_Airstrike(PlayState* play)
{
    CollisionPoly* poly;
    Vec3f probe;
    Vec3f mark;
    s32 bgId;
    f32 floor;

    if (!sCombat.strikeLeft)
        return;
    /* Where the next ones hit, marked on the ground. Finding the ground is
     * most of the work: each mark's once, then one of them a frame (it could
     * be something that moves) */
    probe = sCombat.strikePos;
    for (int i = 0; i < STRIKE_MARKS && i < sCombat.strikeLeft; ++i)
    {
        mark = probe;
        if (i >= sCombat.strikeSeen || i == sCombat.strikeWait % STRIKE_MARKS)
        {
            mark.y += 150.f;
            sCombat.strikeFloor[i] = Pack_Floor(play, &mark);
        }
        mark.y = sCombat.strikeFloor[i];
        if (mark.y > -30000.f)
            Pack_SignAt(&mark, SIGN_WAVE, -46.f, i * -0x2000, 0x500000ff, 0xff4028f0);
        probe.x += 70.f * Math_SinS(sCombat.strikeYaw);
        probe.z += 70.f * Math_CosS(sCombat.strikeYaw);
    }
    sCombat.strikeSeen = STRIKE_MARKS;
    if (sCombat.strikeWait)
    {
        sCombat.strikeWait--;
        return;
    }
    probe = sCombat.strikePos;
    probe.y += 150.f;
    floor = BgCheck_EntityRaycastDown4(&play->colCtx, &poly, &bgId, NULL, &probe);
    if (floor > -30000.f)
    {
        probe.y = floor;
        ChaosFx_Explode(play, &probe);
    }
    sCombat.strikePos.x += 70.f * Math_SinS(sCombat.strikeYaw);
    sCombat.strikePos.z += 70.f * Math_CosS(sCombat.strikeYaw);
    sCombat.strikeLeft--;
    sCombat.strikeWait = 5;
    /* The next one is the first now */
    for (int i = 1; i < STRIKE_MARKS; ++i)
        sCombat.strikeFloor[i - 1] = sCombat.strikeFloor[i];
    sCombat.strikeSeen = STRIKE_MARKS - 1;
}

/*
 * The hooks
 */
static int BasicCombat_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_EXPLOSIVE_ARROWS:
    case CHAOS_AUTO_AIM:
    case CHAOS_RAPID_FIRE:
    case CHAOS_HEAVY_RECOIL:
        return Combat_HasShots();
    case CHAOS_CUCCO_CANNON:
    {
        int slot = Object_GetSlot(&play->objectCtx, OBJECT_NIW);
        return Combat_HasShots() && slot >= 0 && Object_IsLoaded(&play->objectCtx, slot);
    }
    case CHAOS_ONE_BULLET:
        return Combat_HasAmmo();
    case CHAOS_IGNITE:
    case CHAOS_SMART_BOMB:
    case CHAOS_USE_THE_FORCE:
    case CHAOS_EXPLOSIVE_COMBAT:
    case CHAOS_EXPLOSIVE_KILLS:
    case CHAOS_MIDAS_TOUCH:
        return ChaosFx_EnemyCount(play) > 0;
    }
    return 1;
}

static void BasicCombat_Start(PlayState* play, int effect)
{
    u8* ammo;

    switch (effect)
    {
    case CHAOS_RAPID_FIRE:
        for (int i = 0; i < AMMO_SLOTS; ++i)
        {
            ammo = Combat_Ammo(i);
            sCombat.ammoKeep[i] = ammo ? *ammo : 0;
        }
        break;
    case CHAOS_ONE_BULLET:
        for (int i = 0; i < AMMO_SLOTS; ++i)
        {
            sCombat.reserve[i] = 0;
            sCombat.reload[i] = 0;
        }
        break;
    case CHAOS_FLAMETHROWER:
        sCombat.swinging = 1;
        break;
    }
}

static void BasicCombat_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ONE_BULLET:
        Combat_ReserveRestore();
        break;
    case CHAOS_RAINBOW_SWORD:
        Combat_RainbowRestore(GET_PLAYER(play));
        break;
    case CHAOS_MIDAS_TOUCH:
        sCombat.goldCount = 0;
        break;
    }
}

static int BasicCombat_Fire(PlayState* play, Player* link, int effect)
{
    int count;
    s16 yaw;

    switch (effect)
    {
    case CHAOS_IGNITE:
    case CHAOS_SMART_BOMB:
        /* A burning or light arrow into each enemy near Link, from just in front of it */
        count = 0;
        for (Actor* a = ChaosFx_Enemies(play); a && count < 8; a = a->next)
        {
            if (!ChaosFx_LiveEnemy(a) || a->xzDistToPlayer > 600.f)
                continue;
            if (effect == CHAOS_SMART_BOMB && a->colChkInfo.health > 6)
                continue;
            Combat_ShootAt(play, a, 90.f, (effect == CHAOS_IGNITE) ? ARROW_LIT : ARROW_LIGHT);
            count++;
        }
        PlaySound(SFX_DEKU_NUT);
        return 1;
    case CHAOS_AIRSTRIKE:
        /* From 400 units away, a random way, through where Link stands */
        yaw = (s16)Rand_Next();
        sCombat.strikePos.x = link->actor.world.pos.x - 400.f * Math_SinS(yaw);
        sCombat.strikePos.y = link->actor.world.pos.y;
        sCombat.strikePos.z = link->actor.world.pos.z - 400.f * Math_CosS(yaw);
        sCombat.strikeYaw = yaw;
        sCombat.strikeLeft = 11;
        sCombat.strikeWait = FPS;
        sCombat.strikeSeen = 0;
        PlaySound(SFX_ALARM);
        return 1;
    }
    return -1;
}

static void BasicCombat_Update(PlayState* play, Player* link)
{
    if (Combat_FoeEffects())
        Combat_UpdateFoes(play);
    else
        sCombat.foeCount = 0;

    if (!gChaosState.ctrl)
    {
        Combat_ReserveRestore();
        return;
    }

    if (Combat_ShotEffects())
        Combat_UpdateShots(play, link);
    else
        sCombat.shotCount = 0;
    Combat_UpdateCuccos(play);
    Combat_Airstrike(play);

    if (ChaosFx_Running(CHAOS_RAPID_FIRE))
        Combat_KeepAmmo();
    if (ChaosFx_Running(CHAOS_ONE_BULLET))
        Combat_ReserveApply();
    if (ChaosFx_Running(CHAOS_FLAMETHROWER))
        Combat_Flame(play, link);
    if (ChaosFx_Running(CHAOS_RAINBOW_SWORD))
        Combat_Rainbow(link);
    if (ChaosFx_Running(CHAOS_USE_THE_FORCE))
        Combat_Force(play, link);
    if (ChaosFx_Running(CHAOS_AIMBOT_ENEMIES))
        Combat_Aimbot(play, link);
    sCombat.aimOn = 0;
    if (ChaosFx_Running(CHAOS_AUTO_AIM))
    {
        Actor* target = Combat_NearestEnemy(play, &link->actor.focus.pos, link->actor.shape.rot.y, 1500.f);

        if (target)
        {
            sCombat.aimPos = target->focus.pos;
            sCombat.aimOn = 1;
        }
    }
    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
}

/* Still putting something back (One Bullet's ammo, the sword's trails), or
 * an Airstrike or a Cucco Cannon shot on its way */
static int BasicCombat_Busy(void)
{
    if (sCombat.reserveOn || sCombat.strikeLeft || sCombat.blureSaved)
        return 1;
    for (int i = 0; i < MAX_CUCCOS; ++i)
    {
        if (sCombat.cuccos[i].left)
            return 1;
    }
    return 0;
}

static void BasicCombat_Paused(PlayState* play)
{
    Combat_ReserveRestore();
}

static void BasicCombat_NewScene(void)
{
    sCombat.shotCount = 0;
    sCombat.foeCount = 0;
    sCombat.strikeLeft = 0;
    sCombat.blureSaved = 0;
    sCombat.goldCount = 0;
    for (int i = 0; i < MAX_OURS; ++i)
        sCombat.ours[i] = NULL;
    for (int i = 0; i < MAX_CUCCOS; ++i)
        sCombat.cuccos[i].left = 0;
}

/* Gold or iron, for the picture only: put back by BasicCombat_PostDraw */
static void BasicCombat_PreDraw(PlayState* play)
{
    CombatMetal* m;
    int iron;
    int gold;

    iron = ChaosFx_Running(CHAOS_IRON_ENEMIES);
    if (!sCombat.goldCount && !iron)
        return;
    for (Actor* a = ChaosFx_Enemies(play); a && sCombat.metalCount < MAX_GOLD; a = a->next)
    {
        if (!a->update || !a->draw)
            continue;
        gold = Combat_Gilded(a);
        if (!gold && !iron)
            continue;
        m = &sCombat.metal[sCombat.metalCount++];
        m->actor = a;
        m->gold = gold;
        m->draw = (ActorDrawFunc)a->draw;
        a->draw = (void*)Combat_MetalDraw;
    }
}

static void BasicCombat_PostDraw(PlayState* play)
{
    for (int i = 0; i < sCombat.metalCount; ++i)
        sCombat.metal[i].actor->draw = (void*)sCombat.metal[i].draw;
    sCombat.metalCount = 0;
}

/* Auto-Aim: corners closing on the enemy the next shot goes for */
static void BasicCombat_DrawHud(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    f32 r;
    f32 sx;
    f32 sy;

    if (!sCombat.aimOn || !ChaosFx_Running(CHAOS_AUTO_AIM) || !gChaosState.ctrl || !Pack_Project(play, &sCombat.aimPos, &x, &y, &w))
        return;
    r = 13.f + 2.f * Math_SinS((s16)(gChaosState.ticks * 0xa00));
    Art_Glow(dl, x, y, r + 8.f, 0xff301050);
    Art_Ring(dl, x, y, r - 3.f, 1.f, 0xff806090);
    /* (Dark first, then the red on it) */
    for (int i = 0; i < 8; ++i)
    {
        sx = (i & 1) ? 1.f : -1.f;
        sy = (i & 2) ? 1.f : -1.f;
        Art_Line(dl, x + sx * r, y + sy * r, x + sx * (r - 6.f), y + sy * r, (i < 4) ? 3.6f : 2.f, (i < 4) ? 0x200000a0 : 0xff4030ff);
        Art_Line(dl, x + sx * r, y + sy * r, x + sx * r, y + sy * (r - 6.f), (i < 4) ? 3.6f : 2.f, (i < 4) ? 0x200000a0 : 0xff4030ff);
    }
    Art_Badge(dl, ART_BALL, x, y, 2.6f, 0xff5040ff);
}

const ChaosPart kBasicCombat = {
    .canPick  = BasicCombat_CanPick,
    .start    = BasicCombat_Start,
    .fire     = BasicCombat_Fire,
    .busy     = BasicCombat_Busy,
    .end      = BasicCombat_End,
    .update   = BasicCombat_Update,
    .paused   = BasicCombat_Paused,
    .newScene = BasicCombat_NewScene,
    .preDraw  = BasicCombat_PreDraw,
    .postDraw = BasicCombat_PostDraw,
    .drawHud  = BasicCombat_DrawHud,
};
