/*
 * Fork: Chaos Mode's effect pack "Fun" (see fun_local.h): its entry points,
 * what happened this frame, and what the other files share.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "fun_local.h"

#define MAX_TRACKED     24              /* Enemies whose health is watched */
#define MAX_PARTICLES   72
#define MAX_FLOATS      10

const ChaosCore* gFunCore;
FunEvents gFunEv;

const u32 kFunColors[8] = {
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
FunTracked;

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
FunParticle;

typedef struct
{
    Vec3f   pos;
    char    text[12];
    u32     color;
    u8      life;
    u8      big;
}
FunFloat;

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
    f32         peakY;
    u8          air;

    FunTracked  tracked[MAX_TRACKED];
    u8          trackedCount;

    FunParticle particles[MAX_PARTICLES];
    FunFloat    floats[MAX_FLOATS];

    /* Drawing */
    Gfx*        dlEnd;
    u32         lastColor;
    u8          fillMode;
}
sFun;

/*
 * Helpers like the Chaos module's own (chaos_local.h), for this pack
 */
int Fun_Running(int effect)
{
    return (gChaosState.running[effect >> 5] >> (effect & 31)) & 1;
}

ChaosSlot* Fun_Slot(int effect)
{
    for (int i = 0; i < SLOTS; ++i)
    {
        ChaosSlot* s = &gChaosState.slots[i];
        if (s->state == SLOT_TIMED && s->effect == effect)
            return s;
    }
    return NULL;
}

int Fun_Rand(int n)
{
    if (n <= 1)
        return 0;
    return (int)(Rand_ZeroOne() * n) % n;
}

f32 Fun_RandF(f32 min, f32 max)
{
    return min + Rand_ZeroOne() * (max - min);
}

void Fun_End(int effect)
{
    ChaosSlot* slot;

    slot = Fun_Slot(effect);
    if (slot)
        slot->left = 1;
}

void Fun_Explode(PlayState* play, const Vec3f* pos)
{
    Actor* bomb;

    bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos->x, pos->y, pos->z, 0, 0, 0, 0);
    if (bomb)
        BOMB_TIMER(bomb) = 1;
}

Actor* Fun_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return NULL;
    if (ARROW_WINDOW(link) < 2)
        ARROW_WINDOW(link) = 2;
    return Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ARROW, pos->x, pos->y, pos->z, pitch, yaw, 0, params);
}

Actor* Fun_Enemies(PlayState* play)
{
    return play->actorCtx.actors[ACTORCAT_ENEMY].first;
}

int Fun_LiveEnemy(Actor* actor)
{
    return actor->update != NULL && actor->colChkInfo.health > 0;
}

int Fun_EnemyCount(PlayState* play)
{
    int count;

    count = 0;
    for (Actor* a = Fun_Enemies(play); a; a = a->next)
    {
        if (Fun_LiveEnemy(a))
            count++;
    }
    return count;
}

/* A person (the game's NPC actors, which include some animals) */
int Fun_Person(Actor* actor)
{
    return actor->update != NULL && actor->draw != NULL && actor->category == ACTORCAT_NPC;
}

int Fun_PeopleCount(PlayState* play)
{
    int count;

    count = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (Fun_Person(a))
            count++;
    }
    return count;
}

#define DAMAGE_SMALL    0x02        /* PLAYER_HIT_RESPONSE_KNOCKBACK_SMALL */
#define DAMAGE_LARGE    0x01        /* PLAYER_HIT_RESPONSE_KNOCKBACK_LARGE */
#define DAMAGE_SHOCK    0x04        /* PLAYER_HIT_RESPONSE_ELECTRIC_SHOCK */

/* He falls flat, unhurt (ChaosLink_Trip) */
void Fun_Trip(PlayState* play, Player* link)
{
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, DAMAGE_LARGE, 4.f, 4.f, link->actor.shape.rot.y + 0x8000, 15);
}

static void Fun_SetHealth(s16 health)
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
void Fun_Hurt(PlayState* play, Player* link, s16 damage, int zap)
{
    s16 health;
    s16 floor;

    health = gSave.info.playerData.health;
    floor = (health < 4) ? health : 4;
    health -= damage;
    if (health < floor)
        health = floor;
    Fun_SetHealth(health);
    if (!link || (link->stateFlags1 & P1_NOT_FREE))
        return;
    link->actor.colChkInfo.damage = 0;
    Player_ApplyDamage(play, link, zap ? DAMAGE_SHOCK : DAMAGE_SMALL, zap ? 0.f : 4.f, zap ? 0.f : 3.f, link->actor.shape.rot.y + 0x8000, 20);
}

void Fun_Heal(s16 amount)
{
    Fun_SetHealth(gSave.info.playerData.health + amount);
    PlaySound(SFX_HEAL);
}

/* Link's voice for his age (OoT) or form (MM) */
void Fun_Voice(Player* link, u16 sfx)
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

int Fun_Free(Player* link)
{
    return !(link->stateFlags1 & P1_NOT_FREE);
}

int Fun_Standing(Player* link)
{
    return (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER));
}

f32 Fun_Floor(PlayState* play, const Vec3f* pos)
{
    CollisionPoly* poly;
    Vec3f p;

    p = *pos;
    return BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &p);
}

/* Everything stops for a while (Hit Stop, Buffering...): the game skips the
 * updates of actors with a freeze timer */
void Fun_FreezeAll(PlayState* play, u8 frames, int link)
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
void Fun_Blast(PlayState* play, const Vec3f* pos)
{
    Vec3f p;
    Vec3f zero = { 0.f, 0.f, 0.f };

    p = *pos;
    EffectSsBomb2_SpawnLayered(play, &p, &zero, &zero, 60, 20);
    PlaySound(SFX_EXPLOSION);
}

/*
 * What happened this frame
 */
static int Fun_IsRoll(void* anim)
{
#if defined(GAME_OOT)
    return anim == (void*)0x04003030 || anim == (void*)0x04003038 || anim == (void*)0x04002a68;
#else
    return anim == (void*)0x0400dd20 || anim == (void*)0x0400dd28 || anim == (void*)0x0400d858;
#endif
}

static FunTracked* Fun_Track(Actor* a)
{
    FunTracked* t;

    for (int i = 0; i < sFun.trackedCount; ++i)
    {
        t = &sFun.tracked[i];
        if (t->actor == a && t->id == a->id)
            return t;
    }
    if (sFun.trackedCount >= MAX_TRACKED)
        return NULL;
    t = &sFun.tracked[sFun.trackedCount++];
    t->actor = a;
    t->id = a->id;
    t->health = a->colChkInfo.health;
    t->sinceHit = 255;
    return t;
}

static void Fun_Kill(Actor* a, const Vec3f* pos)
{
    if (gFunEv.kills >= FUN_HITS)
        return;
    gFunEv.killed[gFunEv.kills] = a;
    gFunEv.killPos[gFunEv.kills] = *pos;
    gFunEv.kills++;
}

static void Fun_Enemies_Watch(PlayState* play, Player* link)
{
    FunTracked* t;
    int n;

    for (int i = 0; i < sFun.trackedCount; ++i)
        sFun.tracked[i].seen = 0;

    for (Actor* a = Fun_Enemies(play); a; a = a->next)
    {
        if (!a->update)
            continue;
        t = Fun_Track(a);
        if (!t)
            continue;
        t->seen = 1;
        if (t->sinceHit < 255)
            t->sinceHit++;
        if (a->colChkInfo.health < t->health)
        {
            if (gFunEv.enemyHits < FUN_HITS)
            {
                gFunEv.hitEnemy[gFunEv.enemyHits] = a;
                gFunEv.swordHit[gFunEv.enemyHits] = link->meleeWeaponState != 0;
                gFunEv.enemyHits++;
            }
            t->sinceHit = 0;
            if (!a->colChkInfo.health)
                Fun_Kill(a, &a->world.pos);
        }
        t->health = a->colChkInfo.health;
    }

    /* Gone right after a hit: defeated too */
    n = 0;
    for (int i = 0; i < sFun.trackedCount; ++i)
    {
        t = &sFun.tracked[i];
        if (!t->seen)
        {
            if (t->sinceHit < FPS && t->health)
                Fun_Kill(NULL, &link->actor.world.pos);
            continue;
        }
        sFun.tracked[n++] = *t;
    }
    sFun.trackedCount = n;
}

static void Fun_Events(PlayState* play, Player* link)
{
    Input* input;
    void* anim;
    int ground;
    int talk;
    s16 rupees;

    memset(&gFunEv, 0, sizeof(gFunEv));
    ground = (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    gFunEv.ground = ground;
    anim = link->skelAnime.animation;
    rupees = gSave.info.playerData.rupees;
    talk = Message_GetState(&play->msgCtx) != 0;
    if (talk && !sFun.lastTalk)
        gFunEv.talked = 1;

    if (gChaosState.ctrl)
    {
        input = &play->state.input[0];
        if (link->invincibilityTimer > 0 && sFun.lastInvincibility <= 0)
        {
            gFunEv.hit = 1;
            gFunEv.hurt = sFun.lastHealth - gSave.info.playerData.health;
        }
        if (sFun.wasGround && !ground && link->actor.velocity.y > 0.f && Fun_Free(link) && !(link->stateFlags1 & P1_WATER))
            gFunEv.jumped = 1;
        if (!ground)
        {
            if (sFun.air < 255)
                sFun.air++;
            if (sFun.wasGround || link->actor.world.pos.y > sFun.peakY)
                sFun.peakY = link->actor.world.pos.y;
            gFunEv.airFrames = sFun.air;
        }
        else
        {
            if (!sFun.wasGround && sFun.air)
            {
                gFunEv.landed = 1;
                gFunEv.airFrames = sFun.air;
                gFunEv.drop = sFun.peakY - link->actor.world.pos.y;
            }
            sFun.air = 0;
        }
        if (Fun_IsRoll(anim) && !Fun_IsRoll(sFun.lastAnim))
            gFunEv.rolled = 1;
        if (link->meleeWeaponState && !sFun.lastMelee)
        {
            gFunEv.swung = 1;
            switch (link->meleeWeaponAnimation)
            {
            case PLAYER_MWA_SPIN_ATTACK_1H:
            case PLAYER_MWA_SPIN_ATTACK_2H:
            case PLAYER_MWA_BIG_SPIN_1H:
            case PLAYER_MWA_BIG_SPIN_2H:
                gFunEv.spin = 1;
                break;
#if defined(GAME_OOT)
            case PLAYER_MWA_HAMMER_FORWARD:
            case PLAYER_MWA_HAMMER_SIDE:
                gFunEv.hammer = 1;
                break;
#endif
            }
        }
        if (rupees > sFun.lastRupees)
            gFunEv.rupees = rupees - sFun.lastRupees;
        if (play->roomCtx.curRoom.num != sFun.lastRoom || sFun.newScene)
            gFunEv.room = 1;
        if (input->press.button & (B_BUTTON | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS))
            gFunEv.used = 1;
        sFun.newScene = 0;
        sFun.lastRoom = play->roomCtx.curRoom.num;
    }
    Fun_Enemies_Watch(play, link);
    if (!gChaosState.ctrl)
    {
        gFunEv.enemyHits = 0;
        gFunEv.kills = 0;
    }

    sFun.wasGround = ground;
    sFun.lastInvincibility = link->invincibilityTimer;
    sFun.lastHealth = gSave.info.playerData.health;
    sFun.lastRupees = rupees;
    sFun.lastMelee = link->meleeWeaponState;
    sFun.lastAnim = anim;
    sFun.lastTalk = talk;
}

/*
 * Confetti, stars, smoke, notes, and numbers that fly
 */
void Fun_Particle(const Vec3f* pos, const Vec3f* vel, u8 kind, u8 life, u32 rgba)
{
    FunParticle* p;
    FunParticle* oldest;

    oldest = &sFun.particles[0];
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        p = &sFun.particles[i];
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
    p->phase = Fun_Rand(256);
}

void Fun_Confetti(const Vec3f* pos, int count, f32 speed)
{
    Vec3f vel;
    s16 yaw;
    f32 up;

    for (int i = 0; i < count; ++i)
    {
        yaw = (s16)Rand_Next();
        up = Fun_RandF(0.2f, 1.f);
        vel.x = Math_SinS(yaw) * speed * (1.f - up * 0.5f);
        vel.z = Math_CosS(yaw) * speed * (1.f - up * 0.5f);
        vel.y = speed * up + 2.f;
        Fun_Particle(pos, &vel, PART_CONFETTI, 30 + Fun_Rand(20), kFunColors[Fun_Rand(7)]);
    }
}

void Fun_FloatText(const Vec3f* pos, const char* text, u32 rgba, u8 big)
{
    FunFloat* f;
    FunFloat* oldest;
    int i;

    oldest = &sFun.floats[0];
    for (i = 0; i < MAX_FLOATS; ++i)
    {
        f = &sFun.floats[i];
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

static void Fun_UpdateParticles(void)
{
    FunParticle* p;

    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        p = &sFun.particles[i];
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
        }
    }
    for (int i = 0; i < MAX_FLOATS; ++i)
    {
        if (sFun.floats[i].life)
        {
            sFun.floats[i].life--;
            sFun.floats[i].pos.y += 2.f;
        }
    }
}

static u32 Fun_Fade(u32 rgba, int life, int maxLife)
{
    u32 a;

    a = rgba & 0xff;
    if (life < 8)
        a = a * life / 8;
    return (rgba & 0xffffff00) | a;
}

static void Fun_DrawParticles(PlayState* play, Gfx** dl)
{
    FunParticle* p;
    FunFloat* f;
    f32 x;
    f32 y;
    f32 w;
    int s;
    int sx;
    int sy;

    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        p = &sFun.particles[i];
        if (!p->life || !Fun_Project(play, &p->pos, &x, &y, &w))
            continue;
        sx = (int)x;
        sy = (int)y;
        s = (int)(300.f / w);
        switch (p->kind)
        {
        case PART_CONFETTI:
            /* A little card turning over */
            if (s < 1)
                s = 1;
            if (s > 4)
                s = 4;
            Fun_Rect(dl, sx, sy, sx + s + ((p->phase & 0x40) ? s : 0), sy + s + ((p->phase & 0x40) ? 0 : s), Fun_Fade(p->color, p->life, p->maxLife));
            break;
        case PART_STAR:
            if (s < 1)
                s = 1;
            if (s > 3)
                s = 3;
            Fun_Rect(dl, sx - s * 2, sy - s / 2, sx + s * 2 + 1, sy + s / 2 + 1, Fun_Fade(p->color, p->life, p->maxLife));
            Fun_Rect(dl, sx - s / 2, sy - s * 2, sx + s / 2 + 1, sy + s * 2 + 1, Fun_Fade(p->color, p->life, p->maxLife));
            break;
        case PART_SMOKE:
            s = (int)(900.f / w * (2.f - (f32)p->life / p->maxLife));
            if (s < 2)
                s = 2;
            if (s > 24)
                s = 24;
            Fun_Circle(dl, sx, sy, s, Fun_Fade(p->color, p->life, p->maxLife));
            break;
        case PART_NOTE:
            /* A note: its head and stem */
            if (s < 2)
                s = 2;
            if (s > 4)
                s = 4;
            Fun_Circle(dl, sx, sy, s, Fun_Fade(p->color, p->life, p->maxLife));
            Fun_Rect(dl, sx + s - 1, sy - s * 4, sx + s + 1, sy, Fun_Fade(p->color, p->life, p->maxLife));
            Fun_Rect(dl, sx + s - 1, sy - s * 4, sx + s * 3, sy - s * 3, Fun_Fade(p->color, p->life, p->maxLife));
            break;
        case PART_BUBBLE:
            /* A soap bubble: its rim and a shine */
            s = (int)(1200.f / w);
            if (s < 2)
                s = 2;
            if (s > 20)
                s = 20;
            Fun_Ring(dl, sx, sy, s, 1, Fun_Fade(p->color, p->life, p->maxLife));
            Fun_Rect(dl, sx - s / 2, sy - s / 2, sx - s / 2 + 2, sy - s / 2 + 2, Fun_Fade(0xffffffe0, p->life, p->maxLife));
            break;
        }
    }

    for (int i = 0; i < MAX_FLOATS; ++i)
    {
        f = &sFun.floats[i];
        if (!f->life || !Fun_Project(play, &f->pos, &x, &y, &w))
            continue;
        if (f->big)
            Fun_TextBig(dl, (int)x - Fun_TextWidth(f->text), (int)y - 12, f->text, Fun_Fade(f->color, f->life, 30), 2);
        else
            Fun_TextCentered(dl, (int)x, (int)y - 6, f->text, Fun_Fade(f->color, f->life, 30));
    }
}

/*
 * Drawing on the screen. Everything here goes into the opaque display list's
 * buffer (as the Chaos module's list does): each command first checks there
 * is room left in it
 */
int Fun_Project(PlayState* play, const Vec3f* p, f32* x, f32* y, f32* w)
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

int Fun_Room(Gfx** dl, int commands)
{
    return sFun.dlEnd && (sFun.dlEnd - *dl) > commands + 64;
}

void Fun_Color(Gfx** dl, u32 rgba)
{
    if (sFun.fillMode && rgba == sFun.lastColor)
        return;
    gDPPipeSync((*dl)++);
    if (!sFun.fillMode)
    {
        gDPSetCombineMode((*dl)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
        sFun.fillMode = 1;
    }
    gDPSetPrimColor((*dl)++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    sFun.lastColor = rgba;
}

void Fun_Rect(Gfx** dl, int x0, int y0, int x1, int y1, u32 rgba)
{
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > SCREEN_W)
        x1 = SCREEN_W;
    if (y1 > SCREEN_H)
        y1 = SCREEN_H;
    if (x1 <= x0 || y1 <= y0 || !(rgba & 0xff) || !Fun_Room(dl, 4))
        return;
    Fun_Color(dl, rgba);
    gDPFillRectangle((*dl)++, x0, y0, x1, y1);
}

/* Filled, in bands two pixels high */
void Fun_Circle(Gfx** dl, int cx, int cy, int r, u32 rgba)
{
    int half;

    if (r < 1)
        r = 1;
    for (int dy = -r; dy < r; dy += 2)
    {
        half = (int)sqrtf((f32)(r * r - (dy + 1) * (dy + 1)));
        Fun_Rect(dl, cx - half, cy + dy, cx + half + 1, cy + dy + 2, rgba);
    }
}

void Fun_Ring(Gfx** dl, int cx, int cy, int r, int thick, u32 rgba)
{
    int outer;
    int inner;
    int ri;

    ri = r - thick;
    for (int dy = -r; dy < r; dy += 2)
    {
        outer = (int)sqrtf((f32)(r * r - (dy + 1) * (dy + 1)));
        if (ri > 0 && (dy + 1) * (dy + 1) < ri * ri)
        {
            inner = (int)sqrtf((f32)(ri * ri - (dy + 1) * (dy + 1)));
            Fun_Rect(dl, cx - outer, cy + dy, cx - inner, cy + dy + 2, rgba);
            Fun_Rect(dl, cx + inner, cy + dy, cx + outer + 1, cy + dy + 2, rgba);
        }
        else
            Fun_Rect(dl, cx - outer, cy + dy, cx + outer + 1, cy + dy + 2, rgba);
    }
}

void Fun_Box(Gfx** dl, int x0, int y0, int x1, int y1, u32 fill, u32 border)
{
    Fun_Rect(dl, x0, y0, x1, y1, fill);
    if (border & 0xff)
    {
        Fun_Rect(dl, x0, y0, x1, y0 + 1, border);
        Fun_Rect(dl, x0, y1 - 1, x1, y1, border);
        Fun_Rect(dl, x0, y0, x0 + 1, y1, border);
        Fun_Rect(dl, x1 - 1, y0, x1, y1, border);
    }
}

int Fun_TextWidth(const char* str)
{
    return (int)strlen(str) * 7;
}

/* The custom font (src/common/font.c): 8x12 characters from ' ' to '~' */
static const Gfx kFunLoadChar[] = {
    gsDPLoadTextureTile_4b(
        0x09000000,
        G_IM_FMT_IA,
        8, 12,
        0, 0,
        7, 11,
        0,
        G_TX_WRAP, G_TX_WRAP,
        G_TX_NOMASK, G_TX_NOMASK,
        G_TX_NOLOD, G_TX_NOLOD
    ),
    gsDPTileSync(),
    gsSPEndDisplayList(),
};

static void Fun_TextSetup(Gfx** dl, u32 rgba)
{
    FontCustom_Setup(dl);
    gDPSetTextureFilter((*dl)++, G_TF_POINT);
    gDPSetPrimColor((*dl)++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    sFun.fillMode = 0;
}

void Fun_Text(Gfx** dl, int x, int y, const char* str, u32 rgba)
{
    if (!(rgba & 0xff) || !Fun_Room(dl, (int)strlen(str) * 4 + 8))
        return;
    Fun_TextSetup(dl, rgba);
    FontCustom_DrawStr(dl, x, y, str);
}

void Fun_TextCentered(Gfx** dl, int cx, int y, const char* str, u32 rgba)
{
    Fun_Text(dl, cx - Fun_TextWidth(str) / 2, y, str, rgba);
}

/* Bigger letters, with a black outline */
void Fun_TextBig(Gfx** dl, int x, int y, const char* str, u32 rgba, int scale)
{
    int step;
    int cx;
    char c;

    if (!(rgba & 0xff) || !Fun_Room(dl, (int)strlen(str) * 20 + 8))
        return;
    step = 7 * scale;
    for (int pass = 0; pass < 2; ++pass)
    {
        Fun_TextSetup(dl, pass ? rgba : (rgba & 0xff));
        for (int i = 0; (c = str[i]) != 0; ++i)
        {
            if (c <= ' ' || c > '~')
                continue;
            cx = x + i * step;
            gSPSegment((*dl)++, 0x09, (char*)g.customKeep + CUSTOM_KEEP_FONT + ((c - ' ') * 0x30));
            gSPDisplayList((*dl)++, kFunLoadChar);
            for (int o = 0; o < (pass ? 1 : 4); ++o)
            {
                int ox = pass ? 0 : ((o & 1) ? 1 : -1);
                int oy = pass ? 0 : ((o & 2) ? 1 : -1);
                gSPTextureRectangle((*dl)++,
                    (cx + ox) * 4, (y + oy) * 4,
                    (cx + ox + 8 * scale) * 4, (y + oy + 12 * scale) * 4,
                    0, 0, 0, (1 << 10) / scale, (1 << 10) / scale);
            }
        }
    }
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Fun_Init(const ChaosCore* core)
{
    gFunCore = core;
    sFun.lastRoom = -1;
    sFun.newScene = 1;
}

static int Fun_CanPick(PlayState* play, int effect)
{
    return FunBody_CanPick(play, effect) && FunProps_CanPick(play, effect)
        && FunGags_CanPick(play, effect) && FunMoves_CanPick(play, effect);
}

static void Fun_Start(PlayState* play, int effect)
{
    FunBody_Start(play, effect);
    FunProps_Start(play, effect);
    FunGags_Start(play, effect);
    FunMoves_Start(play, effect);
}

static void Fun_EndEffect(PlayState* play, int effect)
{
    FunBody_End(play, effect);
    FunProps_End(play, effect);
    FunGags_End(play, effect);
    FunMoves_End(play, effect);
}

static void Fun_Update(PlayState* play, Player* link)
{
    Fun_Events(play, link);
    FunBody_Update(play, link);
    FunProps_Update(play, link);
    FunMoves_Update(play, link);
    FunGags_Update(play, link);
    if (gChaosState.ctrl)
        Fun_UpdateParticles();
}

static void Fun_Paused(PlayState* play)
{
    FunProps_Paused(play);
}

static void Fun_NewScene(void)
{
    sFun.trackedCount = 0;
    sFun.newScene = 1;
    sFun.air = 0;
    for (int i = 0; i < MAX_PARTICLES; ++i)
        sFun.particles[i].life = 0;
    for (int i = 0; i < MAX_FLOATS; ++i)
        sFun.floats[i].life = 0;
    FunBody_NewScene();
    FunProps_NewScene();
    FunGags_NewScene();
    FunMoves_NewScene();
}

static void Fun_PreDraw(PlayState* play)
{
    FunProps_PreDraw(play);
    FunMoves_PreDraw(play);
}

static void Fun_PostDraw(PlayState* play)
{
    FunMoves_PostDraw(play);
    FunProps_PostDraw(play);
}

static void Fun_DrawHud(PlayState* play, Gfx** dl)
{
    sFun.dlEnd = play->state.gfxCtx->polyOpa.end;
    sFun.fillMode = 0;
    Draw_Init2D(dl);
    Fun_DrawParticles(play, dl);
    FunProps_DrawHud(play, dl);
    FunBody_DrawHud(play, dl);
    FunMoves_DrawHud(play, dl);
    FunGags_DrawHud(play, dl);
    /* The Chaos module draws on after this */
    Draw_Init2D(dl);
    sFun.dlEnd = NULL;
}

static int Fun_WantsLink(void)
{
    return FunBody_WantsLink() || FunProps_WantsLink() || FunMoves_WantsLink();
}

static void Fun_LinkMatrix(Actor* link, PlayState* play)
{
    FunMoves_LinkMatrix(link, play);
    FunBody_LinkMatrix(link, play);
}

static void Fun_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    FunBody_Limb(play, limbIndex, dList, pos, rot);
    FunProps_Limb(play, limbIndex, dList, pos, rot);
}

static const ChaosPackApi kFunApi = {
    Fun_Init,
    Fun_CanPick,
    Fun_Start,
    Fun_EndEffect,
    Fun_Update,
    Fun_Paused,
    Fun_NewScene,
    Fun_PreDraw,
    Fun_PostDraw,
    Fun_DrawHud,
    Fun_WantsLink,
    Fun_LinkMatrix,
    Fun_Limb,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (CHAOS_PACK_FUN), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, CHAOS_PACK_FUN, (void*)&kFunApi };
