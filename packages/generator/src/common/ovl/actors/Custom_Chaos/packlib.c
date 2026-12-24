/*
 * Fork: Chaos Mode's pack library (chaos_lib.h): the helpers every effect
 * pack uses, once, in the Chaos module. The module calls them by name; a
 * pack calls them through gPackCore->lib (kChaosPackLib, at the end).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_lib.h"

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

    PackParticle particles[MAX_PARTICLES];
    PackFloat    floats[MAX_FLOATS];

    /* Drawing */
    Gfx*        dlEnd;
    u16         hudAlpha[HUD_ALPHAS];   /* The game's HUD, as it was before Pack_HideHud */
    u8          hudHidden;
    u8          fullScreen;             /* Pack_FullScreen */
}
sPack;

/*
 * Helpers like the Chaos module's own (chaos_local.h), for the packs
 */
int Pack_Running(int effect)
{
    return (gChaosState.running[effect >> 5] >> (effect & 31)) & 1;
}

ChaosSlot* Pack_Slot(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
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
        slot->left = 1;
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

    link = GET_PLAYER(play);
    if (!link)
        return NULL;
    if (ARROW_WINDOW(link) < 2)
        ARROW_WINDOW(link) = 2;
    return Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ARROW, pos->x, pos->y, pos->z, pitch, yaw, 0, params);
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

int Pack_Free(Player* link)
{
    return !(link->stateFlags1 & P1_NOT_FREE);
}

int Pack_Standing(Player* link)
{
    return (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER));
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
    sPack.lastMelee = link->meleeWeaponState;
    sPack.lastAnim = anim;
    sPack.lastTalk = talk;
}

/*
 * Confetti, stars, smoke, notes, and numbers that fly
 */
void Pack_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba)
{
    PackParticle* p;
    PackParticle* oldest;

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
    for (i = 0; i < MAX_FLOATS; ++i)
    {
        f = &sPack.floats[i];
        if (!f->life)
        {
            oldest = f;
            break;
        }
        if (f->life < oldest->life)
            oldest = f;
    }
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

    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        p = &sPack.particles[i];
        if (!p->life)
            continue;
        p->life--;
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
    for (int i = 0; i < MAX_FLOATS; ++i)
    {
        if (sPack.floats[i].life)
        {
            sPack.floats[i].life--;
            sPack.floats[i].pos.y += 2.f;
        }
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

/* The texture of each kind (PART_*), 0xff: none (a card of its color) */
static const u8 kPartTex[] = {
    0xff, ART_SPARK, ART_SMOKE, ART_NOTE, ART_BUBBLE, ART_FLAME, ART_GLOW,
    ART_TEXTURES + ART_HEART, ART_TEXTURES + ART_RUPEE,
};

int PackLib_WorldBusy(void)
{
    if (Signs_Busy())
        return 1;
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        if (sPack.particles[i].life)
            return 1;
    }
    return 0;
}

/* Something still in the air, or a word over Link: the kit runs on until it
 * is gone, though no pack is loaded (the module's own effects have some) */
int PackLib_Flying(void)
{
    for (int i = 0; i < MAX_FLOATS; ++i)
    {
        if (sPack.floats[i].life)
            return 1;
    }
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        if (sPack.particles[i].life)
            return 1;
    }
    return 0;
}

void PackLib_DrawWorld(PlayState* play)
{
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
    kinds = 0;
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        if (sPack.particles[i].life)
            kinds |= 1 << sPack.particles[i].kind;
    }
    if (!kinds)
        return;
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
        if (kPartTex[kind] != 0xff && (tex = Art_Texture(kPartTex[kind])) == NULL)
            continue;
        gDPPipeSync(dl++);
        if (kind == PART_STAR || kind == PART_FLAME)
        {
            gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
        }
        else
        {
            gDPSetRenderMode(dl++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
        }
        if (tex && kind >= PART_HEART)
        {
            /* A badge: its picture times the color */
            gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_IA, 32, 32, 0,
                G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPPipeSync(dl++);
            gDPSetCombineLERP(dl++, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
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
            Matrix_Translate(p->pos.x, p->pos.y, p->pos.z, MTXMODE_NEW);
            sx = sy = 0.1f;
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
                sx = sy = 0.32f + 0.45f * (1.f - t);
                break;
            case PART_NOTE:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                Matrix_RotateZF(Math_SinS(p->phase << 8) * 0.3f, MTXMODE_APPLY);
                sx = sy = 0.2f;
                break;
            case PART_BUBBLE:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                sx = sy = 0.24f;
                break;
            case PART_FLAME:
                Matrix_ReplaceRotation(&play->billboardMtxF);
                sx = 0.22f * (0.5f + 0.5f * t) * ((p->phase & 0x20) ? 1.08f : 0.94f);
                sy = sx * 1.25f;
                break;
            case PART_DROP:
                /* A streak along its fall */
                Matrix_ReplaceRotation(&play->billboardMtxF);
                sx = 0.035f;
                sy = 0.2f;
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
        }
    }
    gfx->polyXlu.append = dl;
}

/* Numbers and words that fly up, on the screen */
static void Pack_DrawFloats(PlayState* play, Gfx** dl)
{
    PackFloat* f;
    f32 x;
    f32 y;
    f32 w;
    f32 size;
    f32 pop;

    for (int i = 0; i < MAX_FLOATS; ++i)
    {
        f = &sPack.floats[i];
        if (!f->life || !Pack_Project(play, &f->pos, &x, &y, &w))
            continue;
        /* Popping in a little bigger, then settling */
        pop = f->life > 26 ? 1.f + (f->life - 26) * 0.12f : 1.f;
        size = (f->big ? 24.f : 14.f) * pop;
        Art_Text(dl, x - Art_TextWidth(f->text, size) * 0.5f, y - size, f->text, Pack_Fade(f->color, f->life, 30), size, ART_TITLE);
    }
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

int Pack_Room(Gfx** dl, int commands)
{
    return sPack.dlEnd && (sPack.dlEnd - *dl) > commands + 64;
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

void Pack_Circle(Gfx** dl, int cx, int cy, int r, u32 rgba)
{
    Art_Circle(dl, cx, cy, r < 1 ? 1 : r, rgba);
}

void Pack_Ring(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba)
{
    Art_Ring(dl, cx, cy, r, thick, rgba);
}

/* A panel: rounded, shaded from a lighter top to a deeper bottom, its rim */
void Pack_Box(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border)
{
    Art_Panel(dl, x0, y0, x1, y1, Art_Shade(fill, 0.18f), Art_Shade(fill, -0.3f), border);
}

int Pack_TextWidth(const char* str)
{
    return (int)(Art_TextWidth(str, TEXT_SIZE) + 0.5f);
}

void Pack_Text(Gfx** dl, int x, int y, const char* str, u32 rgba)
{
    Art_Text(dl, x, y, str, rgba, TEXT_SIZE, ART_SHADOW);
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
        Pack_UpdateParticles();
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
    for (int i = 0; i < MAX_PARTICLES; ++i)
        sPack.particles[i].life = 0;
    for (int i = 0; i < MAX_FLOATS; ++i)
        sPack.floats[i].life = 0;
}

void PackLib_HudSetup(PlayState* play, Gfx** dl)
{
    sPack.dlEnd = play->state.gfxCtx->polyOpa.end;
    Art_Begin();
    Draw_Init2D(dl);
}

void PackLib_HudBegin(PlayState* play, Gfx** dl)
{
    PackLib_HudSetup(play, dl);
    Signs_DrawHud(play, dl);
    Pack_DrawFloats(play, dl);
}

void PackLib_HudEnd(Gfx** dl)
{
    /* The Chaos module draws on after this */
    Draw_Init2D(dl);
    sPack.dlEnd = NULL;
}

const ChaosPackLib kChaosPackLib = {
    &gPackEv,
    kPackColors,
    Pack_Running,
    Pack_Slot,
    Pack_Rand,
    Pack_RandF,
    Pack_End,
    Pack_Explode,
    Pack_Arrow,
    Pack_Enemies,
    Pack_LiveEnemy,
    Pack_EnemyCount,
    Pack_PeopleCount,
    Pack_Person,
    Pack_Trip,
    Pack_Hurt,
    Pack_Heal,
    Pack_SetHealth,
    Pack_AddRupees,
    Pack_Voice,
    Pack_Standing,
    Pack_Free,
    Pack_Floor,
    Pack_FreezeAll,
    Pack_Blast,
    Pack_Project,
    Pack_Room,
    Pack_Color,
    Pack_Rect,
    Pack_Circle,
    Pack_Ring,
    Pack_Text,
    Pack_TextBig,
    Pack_TextCentered,
    Pack_Box,
    Pack_TextWidth,
    Pack_Particle,
    Pack_Confetti,
    Pack_FloatText,
    Pack_Rolling,
    PackLib_HudSetup,
    PackLib_HudEnd,
    K3_Begin,
    K3_Glow,
    K3_Shape,
    K3_Frame,
    K3_LimbFrame,
    K3_Part,
    K3_PartR,
    K3_Beam,
    K3_At,
    K3_Cucco,
    K3_Tint,
    K3_TintEnd,
    Pack_Push,
    Art_Shade,
    Art_Fill,
    Art_Gradient,
    Art_Circle,
    Art_Ring,
    Art_Glow,
    Art_Icon,
    Art_Panel,
    Art_Bar,
    Art_Picture,
    Art_Text,
    Art_TextWidth,
    Art_Texture,
    Art_Vignette,
    Art_Badge,
    Art_Oval,
    Art_Spot,
    Art_Pieces,
    Art_Line,
    Art_Triangle,
    Pack_HideHud,
    Art_Center,
    Art_Bubble,
    Art_Banner,
    K3_Bomb,
    Art_Glyph,
    Art_Flow,
    K3_Halo,
    K3_Model,
    K3_ModelR,
    Pack_FullScreen,
    Pack_Sign,
    Pack_SignAir,
    Pack_SignButtons,
    Pack_SignTable,
    Pack_SignAt,
    Pack_SignEnemies,
    Pack_Burst,
    Pack_Camera,
    Pack_Note,
    Pack_Mono,
};
