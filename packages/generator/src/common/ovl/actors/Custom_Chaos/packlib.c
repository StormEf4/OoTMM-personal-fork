/*
 * Fork: Chaos Mode's pack library (chaos_lib.h): the helpers every effect
 * pack uses, once, in the Chaos module. Module and packs call them by name.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_lib.h"
#include "chaos_reader.h"

#define HUD_ALPHAS      9
#define MAX_TRACKED     24              /* Enemies whose health is watched */
#define MAX_PARTICLES   72
#define MAX_FLOATS      10

PackEvents gPackEv;

const u32 kPackColors[8] = {
    0xff4050ff, 0xffd030ff, 0x40e060ff, 0x40a0ffff,
    0xff60e0ff, 0xff9020ff, 0xa060ffff, 0xffffffff,
};

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      health;
    u8      seen;
    u8      sinceHit;       /* Frames since it was last hurt (255: long ago) */
}
PackTracked;

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u32     color;
    u8      kind;
    u8      life;
    u8      maxLife;
    u8      phase;
}
PackParticle;

typedef struct
{
    Vec3f   pos;
    char    text[24];
    u32     color;
    u8      life;
    u8      big;
}
PackFloat;

static struct
{
    /* Link, last frame */
    u8          wasGround;
    s8          lastInvincibility;
    s16         lastHealth;
    s16         lastRupees;
    s8          lastMagic;
    u8          healing;        /* Frames since his health last went up, counting down */
    u8          filling;        /* The same for his magic */
    s8          lastMelee;
    void*       lastAnim;
    s8          lastRoom;
    u8          lastTalk;
    u8          newScene;
    u8          primed;         /* A frame was seen while a pack is loaded: the "last frame" values are real */
    f32         peakY;
    u8          air;

    PackTracked  tracked[MAX_TRACKED];
    u8          trackedCount;

#if defined(GAME_MM)
    PackParticle* particles;    /* In the game's memory, as ours is short (Pack_Flying) */
    u8            place;        /* gChaosInfo.places when they got it */
#else
    PackParticle particles[MAX_PARTICLES];
#endif
    PackFloat    floats[MAX_FLOATS];
    u8           flying;        /* There are particles (Pack_Flying), */
    u8           floating;      /* and there are words, still in the air */

    /* Drawing */
    u16         hudAlpha[HUD_ALPHAS];   /* The game's HUD, as it was before Pack_HideHud */
    u8          hudHidden;
    u8          fullScreen;             /* Pack_FullScreen */
}
sPack;

/*
 * Helpers like the Chaos module's own (chaos_local.h), for the packs
 */
ChaosSlot* Pack_Slot(int effect)
{
    for (int i = 0; i < ALL_SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED && s->effect == effect)
            return s;
    }
    return NULL;
}

int Pack_Rand(int n)
{
    if (n <= 1)
        return 0;
    return (int)(Rand_ZeroOne() * n) % n;
}

f32 Pack_RandF(f32 min, f32 max)
{
    return min + Rand_ZeroOne() * (max - min);
}

void Pack_End(int effect)
{
    ChaosSlot* slot;

    slot = Pack_Slot(effect);
    if (slot)
    {
        slot->left = 1;
        slot->marks |= MARK_DONE;
    }
}

void Pack_Tone(u16 sfx, int semitones)
{
    /* The game reads it for as long as the sound lasts: here, which never leaves memory */
    static f32 sTones[25];

    if (sTones[0] == 0.f)
    {
        sTones[0] = 0.5f;
        for (int i = 1; i < 25; ++i)
            sTones[i] = sTones[i - 1] * 1.0594631f;
    }
#if defined(GAME_OOT)
    Audio_PlaySfxGeneral(sfx, &gSfxDefaultPos, 4, &sTones[semitones + 12], &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
#else
    AudioSfx_PlaySfx(sfx, &gSfxDefaultPos, 4, &sTones[semitones + 12], &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
#endif
}

void Pack_Explode(PlayState* play, const Vec3f* pos)
{
    Actor* bomb;

    bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos->x, pos->y, pos->z, 0, 0, 0, 0);
    if (bomb)
        BOMB_TIMER(bomb) = 1;
}

Actor* Pack_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params)
{
    Player* link;
    Actor* a;

    link = GET_PLAYER(play);
    if (!link)
        return NULL;
    if (ARROW_WINDOW(link) < 2)
        ARROW_WINDOW(link) = 2;
    a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ARROW, pos->x, pos->y, pos->z, pitch, yaw, 0, params);
    if (a)
        SHOT_FLAGS(a) = SHOT_MADE;
    return a;
}

Actor* Pack_Enemies(PlayState* play)
{
    return play->actorCtx.actors[ACTORCAT_ENEMY].first;
}

int Pack_LiveEnemy(Actor* actor)
{
    return actor->update != NULL && actor->colChkInfo.health > 0;
}

int Pack_EnemyCount(PlayState* play)
{
    int count;

    count = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a))
            count++;
    }
    return count;
}

/* A person (the game's NPC actors, which include some animals) */
int Pack_Person(Actor* actor)
{
    return actor->update != NULL && actor->draw != NULL && actor->category == ACTORCAT_NPC;
}

int Pack_PeopleCount(PlayState* play)
{
    int count;

    count = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (Pack_Person(a))
            count++;
    }
    return count;
}

#define DAMAGE_SMALL    0x02        /* PLAYER_HIT_RESPONSE_KNOCKBACK_SMALL */
#define DAMAGE_LARGE    0x01        /* PLAYER_HIT_RESPONSE_KNOCKBACK_LARGE */
#define DAMAGE_SHOCK    0x04        /* PLAYER_HIT_RESPONSE_ELECTRIC_SHOCK */

/* He falls flat, unhurt (ChaosLink_Trip) */
void Pack_Trip(PlayState* play, Player* link)
{
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, DAMAGE_LARGE, 4.f, 4.f, link->actor.shape.rot.y + 0x8000, 15);
}

void Pack_SetHealth(s16 health)
{
    if (health < 0)
        health = 0;
    if (health > gSave.info.playerData.healthCapacity)
        health = gSave.info.playerData.healthCapacity;
    gSave.info.playerData.health = health;
    if (health > sPack.lastHealth)
        sPack.lastHealth = health;  /* Not a heart he found (gPackEv.heart) */
    gChaosState.health = health;
}

/* Damage from a gag: never down to 0 (the game decides when Link dies), and
 * not doubled by Double Damage. zap: an electric shock, else a small knockback */
void Pack_Hurt(PlayState* play, Player* link, s16 damage, int zap)
{
    s16 health;
    s16 floor;

    health = gSave.info.playerData.health;
    floor = (health < 4) ? health : 4;
    health -= damage;
    if (health < floor)
        health = floor;
    Pack_SetHealth(health);
    if (!link || (link->stateFlags1 & P1_NOT_FREE))
        return;
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, zap ? DAMAGE_SHOCK : DAMAGE_SMALL, zap ? 0.f : 4.f, zap ? 0.f : 3.f, link->actor.shape.rot.y + 0x8000, 20);
}

/* Rupees added at once, not counted as rupees he got (gPackEv.rupees) */
void Pack_AddRupees(s16 n)
{
    s16 rupees;
    s16 max;

    rupees = gSave.info.playerData.rupees + n;
    max = (s16)gMaxRupees[gSave.info.inventory.upgrades.wallet];
    if (rupees > max)
        rupees = max;
    if (rupees < 0)
        rupees = 0;
    gSave.info.playerData.rupees = rupees;
    sPack.lastRupees = rupees;
}

void Pack_Heal(s16 amount)
{
    Pack_SetHealth(gSave.info.playerData.health + amount);
    PlaySound(SFX_HEAL);
}

/* Link's voice for his age (OoT) or form (MM) */
void Pack_Voice(Player* link, u16 sfx)
{
#if defined(GAME_OOT)
    if (gSave.age == AGE_CHILD)
        sfx += 0x20;
#else
    static const u8 kVoice[] = { 0, 6, 5, 4, 1 };   /* Fierce Deity, Goron, Zora, Deku, human */

    if (link->transformation < ARRAY_COUNT(kVoice))
        sfx += kVoice[link->transformation] * 0x20;
#endif
    Player_PlaySfx(link, sfx);
}

/*
 * Link in the hands of an effect: carried off, tied up, or asked something
 * while everything stands still. It says so in each frame that it has him
 * (Pack_Hold), and for those of every other file he isn't free (Pack_Free), so
 * what would grab him too waits for its turn. Those of the same file are kept
 * apart in claims.c (G_CARRY_...), or see to it themselves
 */
#define HOLD_FRAMES     3               /* Its own word holds this long: every effect has run once by then */

const ChaosPart* gPackPart;             /* Whose update, canPick or fire this is (NULL: none of those) */
static const ChaosPart* sHolder;
static u8 sHeld;

void Pack_Hold(void)
{
    if (!gPackPart || (sHeld && sHolder != gPackPart))
        return;
    sHolder = gPackPart;
    sHeld = HOLD_FRAMES;
}

int Pack_Taken(void)
{
    return sHeld && gPackPart && sHolder != gPackPart;
}

int Pack_Free(Player* link)
{
    return !(link->stateFlags1 & P1_NOT_FREE) && !Pack_Taken();
}

int Pack_Standing(Player* link)
{
    return (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) && !Pack_Taken();
}

f32 Pack_Floor(PlayState* play, const Vec3f* pos)
{
    CollisionPoly* poly;
    Vec3f p;

    p = *pos;
    return BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &p);
}

/* Everything stops for a while (Hit Stop, Buffering...): the game skips the
 * updates of actors with a freeze timer */
void Pack_FreezeAll(PlayState* play, u8 frames, int link)
{
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        if (cat == ACTORCAT_PLAYER && !link)
            continue;
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->update && a->freezeTimer < frames)
                a->freezeTimer = frames;
        }
    }
}

/* The look and sound of an explosion, without its blast */
void Pack_Blast(PlayState* play, const Vec3f* pos)
{
    Vec3f p;
    Vec3f zero = { 0.f, 0.f, 0.f };

    p = *pos;
    EffectSsBomb2_SpawnLayered(play, &p, &zero, &zero, 60, 20);
    PlaySound(SFX_EXPLOSION);
}

/* Pushes: every effect's push on Link this frame adds up into one, set on
 * the player's own pushed speed (the one water currents and conveyor floors
 * use), which his update adds to his movement and then lets fade. Set, not
 * added to: what is left of last frame's push fades by itself */
static f32 sPushX;
static f32 sPushZ;

void Pack_Push(f32 x, f32 z)
{
    sPushX += x;
    sPushZ += z;
}

void PackLib_ApplyPush(Player* link)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;
    f32 d;

    d = sqrtf(sPushX * sPushX + sPushZ * sPushZ);
    if (link && d > 0.01f)
    {
        dir.x = sPushX;
        dir.y = 0.f;
        dir.z = sPushZ;
        link->pushedSpeed = d;
        link->pushedYaw = Math_Vec3f_Yaw(&origin, &dir);
    }
    sPushX = 0.f;
    sPushZ = 0.f;
}

/*
 * What happened this frame
 */
static int Pack_IsRoll(void* anim)
{
#if defined(GAME_OOT)
    return anim == (void*)0x04003030 || anim == (void*)0x04003038 || anim == (void*)0x04002a68;
#else
    return anim == (void*)0x0400dd20 || anim == (void*)0x0400dd28 || anim == (void*)0x0400d858;
#endif
}

static PackTracked* Pack_Track(Actor* a)
{
    PackTracked* t;

    for (int i = 0; i < sPack.trackedCount; ++i)
    {
        t = &sPack.tracked[i];
        if (t->actor == a && t->id == a->id)
            return t;
    }
    if (sPack.trackedCount >= MAX_TRACKED)
        return NULL;
    t = &sPack.tracked[sPack.trackedCount++];
    t->actor = a;
    t->id = a->id;
    t->health = a->colChkInfo.health;
    t->sinceHit = 255;
    return t;
}

static void Pack_Kill(Actor* a, const Vec3f* pos)
{
    if (gPackEv.kills >= PACK_HITS)
        return;
    gPackEv.killed[gPackEv.kills] = a;
    gPackEv.killPos[gPackEv.kills] = *pos;
    gPackEv.kills++;
}

static void Pack_Enemies_Watch(PlayState* play, Player* link)
{
    PackTracked* t;
    int n;

    for (int i = 0; i < sPack.trackedCount; ++i)
        sPack.tracked[i].seen = 0;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update)
            continue;
        t = Pack_Track(a);
        if (!t)
            continue;
        t->seen = 1;
        if (t->sinceHit < 255)
            t->sinceHit++;
        if (a->colChkInfo.health < t->health)
        {
            if (gPackEv.enemyHits < PACK_HITS)
            {
                gPackEv.hitEnemy[gPackEv.enemyHits] = a;
                gPackEv.swordHit[gPackEv.enemyHits] = link->meleeWeaponState != 0;
                gPackEv.hitDamage[gPackEv.enemyHits] = t->health - a->colChkInfo.health;
                gPackEv.enemyHits++;
            }
            t->sinceHit = 0;
            if (!a->colChkInfo.health)
                Pack_Kill(a, &a->world.pos);
        }
        t->health = a->colChkInfo.health;
    }

    /* Gone right after a hit: defeated too */
    n = 0;
    for (int i = 0; i < sPack.trackedCount; ++i)
    {
        t = &sPack.tracked[i];
        if (!t->seen)
        {
            if (t->sinceHit < FPS && t->health)
                Pack_Kill(NULL, &link->actor.world.pos);
            continue;
        }
        sPack.tracked[n++] = *t;
    }
    sPack.trackedCount = n;
}

static void Pack_Events(PlayState* play, Player* link)
{
    Input* input;
    void* anim;
    int ground;
    int talk;
    s16 rupees;

    memset(&gPackEv, 0, sizeof(gPackEv));
    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    gPackEv.ground = ground;
    anim = link->skelAnime.animation;
    rupees = gSave.info.playerData.rupees;
    talk = Message_GetState(&play->msgCtx) != 0;
    if (talk && !sPack.lastTalk)
        gPackEv.talked = 1;

    if (gChaosState.ctrl)
    {
        input = &play->state.input[0];
        if (link->invincibilityTimer > 0 && sPack.lastInvincibility <= 0)
        {
            gPackEv.hit = 1;
            gPackEv.hurt = sPack.lastHealth - gSave.info.playerData.health;
        }
        if (sPack.wasGround && !ground && link->actor.velocity.y > 0.f && Pack_Free(link) && !(link->stateFlags1 & P1_WATER))
            gPackEv.jumped = 1;
        if (!ground)
        {
            if (sPack.air < 255)
                sPack.air++;
            if (sPack.wasGround || link->actor.world.pos.y > sPack.peakY)
                sPack.peakY = link->actor.world.pos.y;
            gPackEv.airFrames = sPack.air;
        }
        else
        {
            if (!sPack.wasGround && sPack.air)
            {
                gPackEv.landed = 1;
                gPackEv.airFrames = sPack.air;
                gPackEv.drop = sPack.peakY - link->actor.world.pos.y;
            }
            sPack.air = 0;
        }
        if (Pack_IsRoll(anim) && !Pack_IsRoll(sPack.lastAnim))
            gPackEv.rolled = 1;
        if (link->meleeWeaponState && !sPack.lastMelee)
        {
            gPackEv.swung = 1;
            switch (link->meleeWeaponAnimation)
            {
            case PLAYER_MWA_SPIN_ATTACK_1H:
            case PLAYER_MWA_SPIN_ATTACK_2H:
            case PLAYER_MWA_BIG_SPIN_1H:
            case PLAYER_MWA_BIG_SPIN_2H:
                gPackEv.spin = 1;
                break;
#if defined(GAME_OOT)
            case PLAYER_MWA_HAMMER_FORWARD:
            case PLAYER_MWA_HAMMER_SIDE:
                gPackEv.hammer = 1;
                break;
#endif
            }
        }
        if (rupees > sPack.lastRupees)
            gPackEv.rupees = rupees - sPack.lastRupees;
        /* Hearts and magic fill up a little each frame: only the first one counts */
        if (gSave.info.playerData.health > sPack.lastHealth)
        {
            gPackEv.heart = !sPack.healing;
            sPack.healing = 3;
        }
        else if (sPack.healing)
            sPack.healing--;
        if (gSave.info.playerData.magic > sPack.lastMagic)
        {
            gPackEv.magic = !sPack.filling;
            sPack.filling = 3;
        }
        else if (sPack.filling)
            sPack.filling--;
        if (play->roomCtx.curRoom.num != sPack.lastRoom || sPack.newScene)
            gPackEv.room = 1;
        if (input->press.button & (B_BUTTON | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS))
            gPackEv.used = 1;
        sPack.newScene = 0;
        sPack.lastRoom = play->roomCtx.curRoom.num;
    }
    Pack_Enemies_Watch(play, link);
    if (!gChaosState.ctrl)
    {
        gPackEv.enemyHits = 0;
        gPackEv.kills = 0;
    }

    /*
     * A pack that just loaded has nothing to compare with yet (its rupees,
     * room, health... of the last frame are zero): no events on its first
     * frame, or Get Out would end at once as if Link had left the room, and
     * every rupee he has would count as rupees he just got
     */
    if (!sPack.primed)
    {
        memset(&gPackEv, 0, sizeof(gPackEv));
        gPackEv.ground = ground;
        sPack.primed = 1;
        sPack.newScene = 0;
        sPack.lastRoom = play->roomCtx.curRoom.num;
    }

    sPack.wasGround = ground;
    sPack.lastInvincibility = link->invincibilityTimer;
    sPack.lastHealth = gSave.info.playerData.health;
    sPack.lastRupees = rupees;
    sPack.lastMagic = gSave.info.playerData.magic;
    sPack.lastMelee = link->meleeWeaponState;
    sPack.lastAnim = anim;
    sPack.lastTalk = talk;
}

/*
 * Confetti, stars, smoke, notes, and numbers that fly
 */

/* There are particles. Majora's Mask's memory starts over with each place, and what flew in the last one is gone */
static int Pack_Flying(void)
{
#if defined(GAME_MM)
    if (sPack.particles && sPack.place != gChaosInfo.places)
    {
        sPack.particles = NULL;
        sPack.flying = 0;
    }
#endif
    return sPack.flying;
}

void Pack_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba)
{
    PackParticle* p;
    PackParticle* oldest;

#if defined(GAME_MM)
    Pack_Flying();
    if (!sPack.particles)
    {
        sPack.particles = GameMemory_Get(MAX_PARTICLES * sizeof(PackParticle), GAME_RESERVE_LEAST);
        if (!sPack.particles)
            return;
        memset(sPack.particles, 0, MAX_PARTICLES * sizeof(PackParticle));
        sPack.place = gChaosInfo.places;
    }
#endif
    oldest = &sPack.particles[0];
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        p = &sPack.particles[i];
        if (!p->life)
        {
            oldest = p;
            break;
        }
        if (p->life < oldest->life)
            oldest = p;
    }
    sPack.flying = 1;
    p = oldest;
    p->pos = *pos;
    p->vel = *vel;
    p->kind = kind;
    p->life = p->maxLife = life;
    p->color = rgba;
    p->phase = Pack_Rand(256);
}

void Pack_Confetti(const Vec3f* pos, int count, f32 speed)
{
    Vec3f vel;
    s16 yaw;
    f32 up;

    for (int i = 0; i < count; ++i)
    {
        yaw = (s16)Rand_Next();
        up = Pack_RandF(0.2f, 1.f);
        vel.x = Math_SinS(yaw) * speed * (1.f - up * 0.5f);
        vel.z = Math_CosS(yaw) * speed * (1.f - up * 0.5f);
        vel.y = speed * up + 2.f;
        Pack_Particle(pos, &vel, PART_CONFETTI, 30 + Pack_Rand(20), kPackColors[Pack_Rand(7)]);
    }
}

void Pack_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big)
{
    PackFloat* f;
    PackFloat* oldest;
    int i;

    oldest = &sPack.floats[0];
    for (int n = 0; n < MAX_FLOATS; ++n)
    {
        f = &sPack.floats[n];
        if (f->life > 14)
        {
            /* The same word from about there, moments ago: that one again, no pile of them */
            for (i = 0; i < (int)sizeof(f->text) - 1 && text[i] && f->text[i] == text[i]; ++i)
                ;
            if (f->text[i] == (i < (int)sizeof(f->text) - 1 ? text[i] : 0) && Math_Vec3f_DistXYZ(&f->pos, (Vec3f*)pos) < 90.f)
            {
                oldest = f;
                break;
            }
        }
        if (f->life < oldest->life)
            oldest = f;
    }
    sPack.floating = 1;
    f = oldest;
    f->pos = *pos;
    for (i = 0; i < (int)sizeof(f->text) - 1 && text[i]; ++i)
        f->text[i] = text[i];
    f->text[i] = 0;
    f->color = rgba;
    f->life = 30;
    f->big = big;
}

/* How far from `at` toward `to` nothing is in the way, his middle and both his
 * sides: past a corner that would hide half of him, the camera comes closer */
static f32 Pack_Clear(PlayState* play, const Vec3f* at, const Vec3f* to, f32 want)
{
    CollisionPoly* poly;
    Vec3f from;
    Vec3f hit;
    s32 bgId;
    s16 yaw;
    f32 best;
    f32 d;

    best = want;
    yaw = Math_Vec3f_Yaw((Vec3f*)at, (Vec3f*)to);
    for (int side = -1; side <= 1; ++side)
    {
        from.x = at->x + side * 13.f * Math_CosS(yaw);
        from.y = at->y;
        from.z = at->z - side * 13.f * Math_SinS(yaw);
        if (!BgCheck_EntityLineTest1(&play->colCtx, &from, (Vec3f*)to, &hit, &poly, 1, 1, 1, 1, &bgId))
            continue;
        d = Math_Vec3f_DistXYZ(&from, &hit);
        if (d < best)
            best = d;
    }
    return best;
}

/*
 * A camera at `eye` looking at `at`, brought in front of the walls between
 * them, never into one. With `swing`, when a wall leaves it too close, it
 * goes around to a side with more room (for a cut: a camera that stays
 * would jump from side to side)
 */
void Pack_Camera(PlayState* play, const Vec3f* at, Vec3f* eye, int swing)
{
    static const s16 kTurns[] = { 0, 0x1800, -0x1800, 0x3000, -0x3000, 0x5000, -0x5000, (s16)0x8000 };
    Vec3f from;
    Vec3f to;
    Vec3f out;
    f32 want;
    f32 best;
    f32 r;
    f32 d;
    f32 k;
    s16 yaw;

    from = *at;
    out = *eye;
    want = Math_Vec3f_DistXYZ(&from, eye);
    if (want < 1.f)
        return;
    r = Math_Vec3f_DistXZ(&from, eye);
    yaw = Math_Vec3f_Yaw(&from, eye);
    best = -1.f;
    for (int i = 0; i < (swing ? (int)ARRAY_COUNT(kTurns) : 1); ++i)
    {
        to.x = from.x + r * Math_SinS(yaw + kTurns[i]);
        to.y = eye->y;
        to.z = from.z + r * Math_CosS(yaw + kTurns[i]);
        d = Pack_Clear(play, &from, &to, want);
        k = (d >= want) ? 1.f : (d > 25.f) ? (d - 12.f) / want : d * 0.5f / want;
        if (d > best)
        {
            best = d;
            out.x = from.x + (to.x - from.x) * k;
            out.y = from.y + (to.y - from.y) * k;
            out.z = from.z + (to.z - from.z) * k;
        }
        if (d >= want * 0.7f)
            break;
    }
    *eye = out;
}

/* `count` particles from one place, all around and more up than down */
void Pack_Burst(const Vec3f* pos, int kind, int count, f32 speed, u32 rgba)
{
    Vec3f vel;
    s16 yaw;
    f32 up;

    for (int i = 0; i < count; ++i)
    {
        yaw = (s16)(i * 0x10000 / count + Pack_Rand(0x1800));
        up = Pack_RandF(-0.1f, 0.9f);
        vel.x = Math_SinS(yaw) * speed * (1.f - up * 0.5f);
        vel.z = Math_CosS(yaw) * speed * (1.f - up * 0.5f);
        vel.y = speed * up;
        Pack_Particle(pos, &vel, kind, 12 + Pack_Rand(8), rgba);
    }
}

/* What an effect just did to Link, over his head */
void Pack_Note(PlayState* play, const char* text, u32 rgba)
{
    Vec3f pos;

    pos = GET_PLAYER(play)->actor.focus.pos;
    pos.y += 12.f;
    Pack_FloatText(&pos, text, rgba, 0);
}

static void Pack_UpdateParticles(void)
{
    PackParticle* p;
    PackFloat* f;
    int left;

    left = Pack_Flying();
    sPack.flying = 0;
    for (int i = 0; left && i < MAX_PARTICLES; ++i)
    {
        p = &sPack.particles[i];
        if (!p->life)
            continue;
        if (--p->life)
            sPack.flying = 1;
        p->phase += 23;
        p->pos.x += p->vel.x;
        p->pos.y += p->vel.y;
        p->pos.z += p->vel.z;
        switch (p->kind)
        {
        case PART_CONFETTI:
            /* Falls slowly, fluttering */
            p->vel.x *= 0.92f;
            p->vel.z *= 0.92f;
            p->vel.y -= 0.35f;
            if (p->vel.y < -1.6f)
                p->vel.y = -1.6f;
            p->pos.x += Math_SinS(p->phase << 8) * 0.8f;
            break;
        case PART_SMOKE:
        case PART_NOTE:
            p->vel.x *= 0.9f;
            p->vel.z *= 0.9f;
            break;
        case PART_BUBBLE:
            p->pos.x += Math_SinS(p->phase << 7) * 0.6f;
            break;
        case PART_STAR:
            p->vel.y -= 0.2f;
            break;
        case PART_RUPEE:
        case PART_DROP:
            p->vel.y -= 0.6f;
            break;
        case PART_HEART:
            p->vel.x *= 0.94f;
            p->vel.z *= 0.94f;
            break;
        case PART_FLAME:
            p->pos.x += Math_SinS(p->phase << 8) * 0.4f;
            break;
        }
    }
    left = sPack.floating;
    sPack.floating = 0;
    for (int i = 0; left && i < MAX_FLOATS; ++i)
    {
        f = &sPack.floats[i];
        if (!f->life)
            continue;
        if (--f->life)
            sPack.floating = 1;
        /* Up quickly, then slower and slower */
        f->pos.y += f->life * 0.1f;
    }
}

static u32 Pack_Fade(u32 rgba, int life, int maxLife)
{
    u32 a;

    a = rgba & 0xff;
    if (life < 8)
        a = a * life / 8;
    return (rgba & 0xffffff00) | a;
}

/*
 * The particles, in the world: soft textures facing the camera (art.c), and
 * confetti, little cards turning over as they fall. Drawn after Link (base.c,
 * Base_LinkDraw), with the scene's camera, depth and fog
 */
static const Vtx kPartQuad[4] = {
    { { { -50, -50, 0 }, 0, { 0, 32 << 5 }, { 255, 255, 255, 255 } } },
    { { { 50, -50, 0 }, 0, { 32 << 5, 32 << 5 }, { 255, 255, 255, 255 } } },
    { { { 50, 50, 0 }, 0, { 32 << 5, 0 }, { 255, 255, 255, 255 } } },
    { { { -50, 50, 0 }, 0, { 0, 0 }, { 255, 255, 255, 255 } } },
};

/* The bright heart of a flame, low in it */
static const Vtx kPartHeart[4] = {
    { { { -30, -46, 0 }, 0, { 0, 32 << 5 }, { 255, 255, 255, 255 } } },
    { { { 30, -46, 0 }, 0, { 32 << 5, 32 << 5 }, { 255, 255, 255, 255 } } },
    { { { 30, 16, 0 }, 0, { 32 << 5, 0 }, { 255, 255, 255, 255 } } },
    { { { -30, 16, 0 }, 0, { 0, 0 }, { 255, 255, 255, 255 } } },
};

/* The texture of each kind (PART_*), 0xff: none (a card of its color) */
static const u8 kPartTex[] = {
    0xff, ART_SPARK, ART_SMOKE, ART_NOTE, ART_BUBBLE, ART_FLAME, ART_GLOW,
    ART_TEXTURES + ART_HEART, ART_TEXTURES + ART_RUPEE,
};

int PackLib_WorldBusy(void)
{
    return Pack_Flying() || Signs_Busy();
}

/* Something still in the air, or a word over Link: the kit runs on until it
 * is gone, though no pack is loaded (the module's own effects have some) */
int PackLib_Flying(void)
{
    return Pack_Flying() || sPack.floating;
}

void PackLib_DrawWorld(PlayState* play)
{
    static const Vec3f kStill = { 0.f, 0.f, 0.f };
    Vec3f way;
    Vec3f at;
    GraphicsContext* gfx;
    PackParticle* p;
    Gfx* dl;
    f32 t;
    f32 sx;
    f32 sy;
    const u8* tex;
    u32 kinds;
    u32 c;

    Signs_DrawWorld(play);
    if (!Pack_Flying())
        return;
    kinds = 0;
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        if (sPack.particles[i].life)
            kinds |= 1 << sPack.particles[i].kind;
    }
    gfx = play->state.gfxCtx;
    Gfx_SetupDL25_Xlu(gfx);
    dl = gfx->polyXlu.append;
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode(dl++, G_ZBUFFER | G_FOG | G_SHADE);
    gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);

    /* Kind by kind: one texture load each */
    for (int kind = 0; kind < PART_KINDS; ++kind)
    {
        if (!(kinds & (1 << kind)))
            continue;
        tex = NULL;
        gDPPipeSync(dl++);
        if (kind >= PART_HEART)
        {
            /* (A badge: the last kinds are) */
            Gfx* g;

            g = Art_BadgeTiles(dl, kPartTex[kind] - ART_TEXTURES);
            if (!g)
                continue;
            dl = g;
            gSPTexture(dl++, BADGE_SCALE, BADGE_SCALE, 0, G_TX_RENDERTILE, G_ON);
        }
        else if (kPartTex[kind] != 0xff && (tex = Art_Texture(kPartTex[kind])) == NULL)
            continue;
        if (kind == PART_STAR || kind == PART_FLAME)
        {
            gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
        }
        else
        {
            gDPSetRenderMode(dl++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
        }
        if (kind >= PART_HEART)
        {
            /* Its picture times the color, its shine on it */
            gDPSetCombineLERP(dl++, TEXEL0, 0, PRIMITIVE, TEXEL1, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        }
        else if (tex)
        {
            gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_I, 32, 32, 0,
                G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPPipeSync(dl++);
            gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        }
        else
        {
            gDPPipeSync(dl++);
            gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        }
        for (int i = 0; i < MAX_PARTICLES; ++i)
        {
            p = &sPack.particles[i];
            if (!p->life || p->kind != kind)
                continue;
            t = (f32)p->life / p->maxLife;      /* 1 when new, down to 0 */
            c = Pack_Fade(p->color, p->life, p->maxLife);
            at = p->pos;
            sx = sy = 0.1f;
            if (kind == PART_SMOKE)
            {
                /* Mostly low, and the ground isn't to cut it off in a line */
                sx = (0.3f + 0.015f * (i * 3 % 5)) + 0.45f * (1.f - t);
                sy = sx *= K3_OffGround(&play->view.eye, &at, sx * 100.f);
            }
            Matrix_Translate(at.x, at.y, at.z, MTXMODE_NEW);
            switch (kind)
            {
            case PART_CONFETTI:
                /* Turning over as it flutters down */
                Matrix_RotateZYX(p->phase << 8, p->phase << 7, (p->phase << 6) + i * 0x900, MTXMODE_APPLY);
                sx = 0.07f;
                sy = 0.045f;
                /* Its back a little darker */
                if ((p->phase & 0x80))
                    c = Art_Shade(c, -0.3f);
                break;
            case PART_STAR:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(p->phase * 0.05f, MTXMODE_APPLY);
                sx = sy = 0.22f * (0.4f + 0.6f * t);
                break;
            case PART_SMOKE:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(i * 1.3f + p->phase * 0.01f, MTXMODE_APPLY);
                /* Some lighter, some darker: a cloud of them has a shape */
                c = Art_Shade(c, 0.07f * (i * 5 % 7 - 3));
                break;
            case PART_NOTE:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(Math_SinS(p->phase << 8) * 0.3f, MTXMODE_APPLY);
                sx = sy = 0.2f;
                break;
            case PART_BUBBLE:
                /* Big and small ones, swelling a little and wobbling */
                Matrix_ReplaceRotation(&play->billboardMtxF);
                sx = (0.11f + 0.022f * (i * 5 % 7)) * (1.1f - 0.3f * t);
                sy = sx * (1.f + 0.07f * Math_SinS((p->phase << 10) + i * 0x2100));
                sx *= 1.f - 0.07f * Math_SinS((p->phase << 10) + i * 0x2100);
                break;
            case PART_FLAME:
                /* No two alike; it leans as it flickers, and dies down to embers */
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(Math_SinS((p->phase << 9) + i * 0x2b00) * 0.22f, MTXMODE_APPLY);
                sx = (0.11f + 0.018f * (i * 5 % 7)) * (0.35f + 0.65f * t);
                sy = sx * (1.35f + 0.25f * Math_SinS((p->phase << 10) + i * 0x1900));
                c = Art_Shade(c, -0.55f * (1.f - t) * (1.f - t));
                break;
            case PART_DROP:
                /* Drawn out along its way as the camera sees it, the faster the longer and thinner */
                Matrix_ReplaceRotation(&play->billboardMtxF);
                way.x = -(p->vel.x * play->billboardMtxF.xx + p->vel.y * play->billboardMtxF.yx + p->vel.z * play->billboardMtxF.zx);
                way.y = 0.f;
                way.z = p->vel.x * play->billboardMtxF.xy + p->vel.y * play->billboardMtxF.yy + p->vel.z * play->billboardMtxF.zy;
                Matrix_RotateZS(Math_Vec3f_Yaw((Vec3f*)&kStill, &way), MTXMODE_APPLY);
                t = sqrtf(way.x * way.x + way.z * way.z);
                if (t > 14.f)
                    t = 14.f;
                sx = 0.055f - 0.0015f * t;
                sy = 0.06f + 0.011f * t;
                break;
            case PART_HEART:
            case PART_RUPEE:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(Math_SinS(p->phase << 8) * 0.25f, MTXMODE_APPLY);
                sx = sy = 0.09f;
                break;
            }
            Matrix_Scale(sx, sy, sx, MTXMODE_APPLY);
            gSPMatrix(dl++, Matrix_Finalize(gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            gDPSetPrimColor(dl++, 0, 0, c >> 24, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
            gSPVertex(dl++, kPartQuad, 4, 0);
            gSP2Triangles(dl++, 0, 1, 2, 0, 0, 2, 3, 0);
            if (kind == PART_FLAME)
            {
                c = Art_Shade(c, 0.6f * t);
                gDPPipeSync(dl++);
                gDPSetPrimColor(dl++, 0, 0, c >> 24, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
                gSPVertex(dl++, kPartHeart, 4, 0);
                gSP2Triangles(dl++, 0, 1, 2, 0, 0, 2, 3, 0);
            }
        }
    }
    gfx->polyXlu.append = dl;
}

/* Where the names of the running effects are, and how far each line goes */
static struct
{
    s16 y;
    s16 end;
}
sNames[LIST_LINES];

void PackLib_NameAt(int line, int y, int end)
{
    if (line < LIST_LINES)
    {
        sNames[line].y = y;
        sNames[line].end = end;
    }
}

/* The panel that says what to press: the floating words stay clear of it too. It is there while it is asked for in every frame */
static struct
{
    s16 y;
    s16 x;
    s16 end;
    u8  left;
}
sPrompt;

void Pack_PromptAt(f32* x, f32* y, f32 half)
{
#if defined(GAME_MM)
    /* The clock is where it would be, and right over that is Link: beside him, over the map */
    if (*y > 120.f)
    {
        *x = 312.f - half;
        *y = 142.f;
    }
#endif
    sPrompt.y = *y - 9.f;
    sPrompt.x = *x - half;
    sPrompt.end = *x + half;
    sPrompt.left = 2;
}

/* Numbers and words that fly up, on the screen */
void PackLib_DrawFloats(PlayState* play, Gfx** dl)
{
    PackFloat* f;
    f32 x;
    f32 y;
    f32 w;
    f32 size;
    f32 pop;
    struct { s16 x, end, top, y; } put[MAX_FLOATS];
    int n;

    n = 0;
    for (int i = 0; sPack.floating && i < MAX_FLOATS; ++i)
    {
        f = &sPack.floats[i];
        if (!f->life || !Pack_Project(play, &f->pos, &x, &y, &w))
            continue;
        /* Popping in a little bigger, then settling */
        pop = f->life > 26 ? 1.f + (f->life - 26) * 0.12f : 1.f;
        size = (f->big ? 24.f : 14.f) * pop;
        /* Never up behind the bar, the hearts, the buttons and the names */
        if (y - size < 78.f)
            y = 78.f + size;
        w = Art_TextWidth(f->text, size);
        x -= w * 0.5f;
        /* Beside the names, or below them: not behind. The same for a prompt */
        for (int j = 0; j <= LIST_LINES; ++j)
        {
            f32 top = j < LIST_LINES ? sNames[j].y : sPrompt.y;
            f32 end = j < LIST_LINES ? sNames[j].end : sPrompt.end;
            f32 high = j < LIST_LINES ? 19.f : 27.f;

            if ((j == LIST_LINES && (!sPrompt.left || x + w < sPrompt.x)) || x > end + 3.f || y < top || y - size > top + high)
                continue;
            if (end + w < SCREEN_W - 8.f)
                x = end + 3.f;
            else
                y = top + high + 2.f + size;
        }
        /* Nor over each other */
        for (int j = 0; j < n; ++j)
        {
            if (x < put[j].end && x + w > put[j].x && y > put[j].top && y - size < put[j].y)
                y = put[j].y + size;
        }
        put[n].x = x;
        put[n].end = x + w;
        put[n].top = y - size;
        put[n++].y = y;
        /* On a soft shade, the big ones in a light of their color */
        Art_GlowWide(dl, x + w * 0.5f, y - size * 0.58f, w * 0.62f + 6.f, size * 0.8f, Pack_Fade(f->big ? (f->color & 0xffffff00) | 0x68 : 0x00000060, f->life, 30));
        Art_Text(dl, x, y - size, f->text, Pack_Fade(f->color, f->life, 30), size, ART_TITLE);
    }
    if (sPrompt.left)
        sPrompt.left--;
}

/*
 * Drawing on the screen: everything goes into the opaque display list's
 * buffer (as the Chaos module's list does), each piece only if there is room
 * left in it. The look itself is art.c's
 */
int Pack_Project(PlayState* play, const Vec3f* p, f32* x, f32* y, f32* w)
{
    MtxF* m;
    f32 ww;

    m = &play->viewProjectionMtxF;
    ww = m->ww + p->x * m->wx + p->y * m->wy + p->z * m->wz;
    if (ww < 1.f)
        return 0;
    *x = 160.f + (m->xw + p->x * m->xx + p->y * m->xy + p->z * m->xz) / ww * 160.f;
    *y = 120.f - (m->yw + p->x * m->yx + p->y * m->yy + p->z * m->yz) / ww * 120.f;
    *w = ww;
    return *x > -80.f && *x < SCREEN_W + 80.f && *y > -80.f && *y < SCREEN_H + 80.f;
}

void Pack_Color(Gfx** dl, u32 rgba)
{
    gDPPipeSync((*dl)++);
    gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor((*dl)++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    Art_Begin();
}

void Pack_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba)
{
    Art_Fill(dl, x0, y0, x1, y1, rgba);
}

int Pack_TextWidth(const char* str)
{
    return (int)(Art_TextWidth(str, TEXT_SIZE) + 0.5f);
}

void Pack_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba)
{
    Art_Text(dl, cx - Art_TextWidth(str, TEXT_SIZE) * 0.5f, y, str, rgba, TEXT_SIZE, ART_SHADOW);
}

/* Bigger letters (scale 1 to 3): a dark rim, and a shine */
void Pack_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale)
{
    Art_Text(dl, x, y, str, rgba, TEXT_SIZE * scale, ART_TITLE);
}

/*
 * No HUD of the game's in this frame (from an effect's preDraw). Its alphas
 * are put back after the drawing: the game only raises them when its HUD
 * changes, so set to 0 for good it would stay hidden after the effect
 */
static u16* Pack_HudAlpha(PlayState* play, int i)
{
    InterfaceContext* ifc;

    ifc = &play->interfaceCtx;
    switch (i)
    {
    case 0: return (u16*)&ifc->aAlpha;
    case 1: return (u16*)&ifc->bAlpha;
    case 2: return (u16*)&ifc->cLeftAlpha;
    case 3: return (u16*)&ifc->cDownAlpha;
    case 4: return (u16*)&ifc->cRightAlpha;
    case 5: return (u16*)&ifc->healthAlpha;
    case 6: return (u16*)&ifc->magicAlpha;
    case 7: return (u16*)&ifc->minimapAlpha;
    default: return (u16*)&ifc->startAlpha;
    }
}

void Pack_HideHud(PlayState* play)
{
    u16* alpha;

    for (int i = 0; i < HUD_ALPHAS; ++i)
    {
        alpha = Pack_HudAlpha(play, i);
        if (!sPack.hudHidden)
            sPack.hudAlpha[i] = *alpha;
        *alpha = 0;
    }
    sPack.hudHidden = 1;
    gChaosInfo.hudHidden = 1;
}

void Pack_FullScreen(PlayState* play)
{
    if (play)
        Pack_HideHud(play);
    sPack.fullScreen = 1;
    gChaosInfo.hudHidden = 1;
}

/*
 * Called by the Chaos module (chaos.c)
 */
int PackLib_FullScreen(void)
{
    return sPack.fullScreen;
}

void PackLib_ShowHud(PlayState* play)
{
    sPack.fullScreen = 0;
    if (!sPack.hudHidden)
        return;
    for (int i = 0; i < HUD_ALPHAS; ++i)
        *Pack_HudAlpha(play, i) = sPack.hudAlpha[i];
    sPack.hudHidden = 0;
}

int Pack_Rolling(Player* link)
{
    return Pack_IsRoll(link->skelAnime.animation);
}

void PackLib_Update(PlayState* play, Player* link)
{
    Pack_Events(play, link);
    Signs_Begin(play, link);
    if (gChaosState.ctrl)
    {
        Pack_UpdateParticles();
        if (sHeld)
            sHeld--;
    }
}

/* No pack loaded: nothing to watch, and the next pack starts afresh */
void PackLib_Idle(void)
{
    if (!sPack.primed)
        return;
    sPack.primed = 0;
    PackLib_NewScene();
    sPack.newScene = 0;
}

void PackLib_NewScene(void)
{
    Signs_NewScene();
    sPack.trackedCount = 0;
    sPack.newScene = 1;
    sPack.air = 0;
    /* (Only when some fly: in Majora's Mask there may be no memory for them yet) */
    for (int i = 0; Pack_Flying() && i < MAX_PARTICLES; ++i)
        sPack.particles[i].life = 0;
    for (int i = 0; i < MAX_FLOATS; ++i)
        sPack.floats[i].life = 0;
    sPack.flying = sPack.floating = 0;
}

void PackLib_HudSetup(PlayState* play, Gfx** dl)
{
    Art_Open(play->state.gfxCtx->polyOpa.end);
    Draw_Init2D(dl);
}

void PackLib_HudEnd(Gfx** dl)
{
    /* What is drawn after this expects the 2D setup */
    Draw_Init2D(dl);
    Art_Open(NULL);
}

/*
 * Moving about, and where things are. (These were in every pack of the sixth
 * to the ninth list: here they take less room, in the ROM and in memory)
 */
int Pack_ActorOk(PlayState* play, Actor* a, int cat)
{
    if (!a)
        return 0;
    for (Actor* e = play->actorCtx.actors[cat].first; e; e = e->next)
    {
        if (e == a)
            return e->update != NULL;
    }
    return 0;
}

int Pack_EnemyOk(PlayState* play, Actor* a)
{
    return Pack_ActorOk(play, a, ACTORCAT_ENEMY);
}

s16 Pack_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
}

void Pack_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

void Pack_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

void Pack_Number(char* buf, int n)
{
    char digits[10];
    int d;
    int i;

    i = 0;
    if (n < 0)
    {
        buf[i++] = '-';
        n = -n;
    }
    d = 0;
    do
    {
        digits[d++] = '0' + n % 10;
        n /= 10;
    }
    while (n && d < 9);
    while (d)
        buf[i++] = digits[--d];
    buf[i] = 0;
}

f32 Pack_FloorAt(PlayState* play, const Vec3f* pos, f32 up)
{
    Vec3f p;

    p = *pos;
    p.y += up;
    return Pack_Floor(play, &p);
}

int Pack_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to)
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
    return BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &poly, 1, 0, 1, 1, &bgId);
}

void Pack_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed)
{
    Vec3f next;
    f32 d;
    f32 y;

    d = Math_Vec3f_DistXZ(&a->world.pos, (Vec3f*)to);
    if (d < 1.f)
        return;
    if (speed > d)
        speed = d;
    next = a->world.pos;
    next.x += (to->x - a->world.pos.x) * speed / d;
    next.z += (to->z - a->world.pos.z) * speed / d;
    y = Pack_FloorAt(play, &next, 40.f);
    if (y < a->world.pos.y - 60.f || y > a->world.pos.y + 40.f)
        return;
    if (Pack_Blocked(play, &a->world.pos, &next))
        return;
    a->world.pos.x = next.x;
    a->world.pos.z = next.z;
    if (a->gravity == 0.f)
        a->world.pos.y = y + (a->world.pos.y - y > 0.f ? a->world.pos.y - y : 0.f);
}

int Pack_Outside(PlayState* play, const Vec3f* pos, f32 margin)
{
    f32 x;
    f32 y;
    f32 w;

    if (!Pack_Project(play, pos, &x, &y, &w))
        return 1;
    return x < -margin || x > SCREEN_W + margin || y < -margin || y > SCREEN_H + margin;
}

Vec3f Pack_Ahead(const Vec3f* from, s16 yaw, f32 d, f32 up)
{
    Vec3f p;

    p.x = from->x + Math_SinS(yaw) * d;
    p.y = from->y + up;
    p.z = from->z + Math_CosS(yaw) * d;
    return p;
}

f32 Pack_DistXZ(const Vec3f* a, const Vec3f* b)
{
    f32 x;
    f32 z;

    x = a->x - b->x;
    z = a->z - b->z;
    return sqrtf(x * x + z * z);
}

f32 Pack_Dist(const Vec3f* a, const Vec3f* b)
{
    f32 x;
    f32 y;
    f32 z;

    x = a->x - b->x;
    y = a->y - b->y;
    z = a->z - b->z;
    return sqrtf(x * x + y * y + z * z);
}

/* An enemy behind a wall or down a pit can't be reached, and where all of them have to be defeated the door stays shut */
Vec3f Pack_Place(PlayState* play, const Vec3f* from, s16 yaw, f32 d)
{
    Vec3f p;
    f32 y;
    f32 low;

    /* (In the air or the water, the ground can be anywhere below) */
    low = (GET_PLAYER(play)->actor.bgCheckFlags & BGCHECKFLAG_GROUND) ? 120.f : 2000.f;
    for (; d > 15.f; d *= 0.6f)
    {
        p = Pack_Ahead(from, yaw, d, 0.f);
        y = Pack_FloorAt(play, &p, 50.f);
        if (y < from->y - low || y > from->y + 70.f || Pack_Blocked(play, from, &p))
            continue;
        if (y > from->y - 120.f)
            p.y = y;
        return p;
    }
    return *from;
}

void Pack_Rise(PlayState* play, Vec3f* pos, f32 up)
{
    CollisionPoly* poly;
    Vec3f a;
    Vec3f b;
    Vec3f hit;
    s32 bgId;

    a = b = *pos;
    a.y += 10.f;
    b.y += up + 50.f;
    if (BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &poly, 0, 0, 1, 1, &bgId))
        up = hit.y - 50.f - pos->y;
    if (up > 0.f)
        pos->y += up;
}

void Pack_Land(PlayState* play, Actor* a)
{
    f32 y;

    y = Pack_FloorAt(play, &a->world.pos, 30.f);
    if (y > a->world.pos.y - 1500.f)
        a->world.pos.y = y;
}

int Pack_Spot(PlayState* play, const Vec3f* around, f32 r0, f32 r1, Vec3f* out)
{
    s16 yaw;
    f32 y;

    for (int i = 0; i < 10; ++i)
    {
        yaw = (s16)Pack_Rand(0x10000);
        *out = Pack_Ahead(around, yaw, Pack_RandF(r0, r1), 0.f);
        y = Pack_FloorAt(play, out, 60.f);
        if (y < around->y - 120.f || y > around->y + 70.f || Pack_Blocked(play, around, out))
            continue;
        out->y = y;
        return 1;
    }
    return 0;
}
