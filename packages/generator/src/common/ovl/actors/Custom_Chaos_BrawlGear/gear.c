/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): Link's items.
 * Mega Arrows, Sticky Bombs, Homing Bombchus, Boomerang Throws, Heavy Sword,
 * Mystery Arrows, Item Cooldown, Loot Boxes, Pay to Win, DLC Items and Triple
 * Bombs.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/brawl_local.h"

#define MAX_SHOTS       6
#define MAX_STICKY      6
#define MAX_CHUS        4
#define MAX_RETURNS     3
#define MAX_SEEN        16
#define SHOT_HITS       6
#define BOLT_SPEED      30.f
#define BOLT_LENGTH     120.f
#define COOLDOWN        (10 * FPS)
#define REEL_TIME       (3 * FPS / 2)
#define REEL_SHOW       FPS
#define DLC_PRICE       50
#define HEAVY_SLOW      14

enum
{
    SHOT_NONE,
    SHOT_BOLT,      /* Mega Arrows: through every enemy in its way */
    SHOT_BOMB,
    SHOT_CUCCO,
};

enum
{
    STICK_FREE,
    STICK_ENEMY,
    STICK_WALL,
    STICK_LINK,
};

typedef struct
{
    Vec3f   pos;
    Vec3f   dir;
    f32     speed;
    u8      kind;
    u8      life;
    Actor*  hit[SHOT_HITS];
    u8      hitCount;
}
GearShot;

typedef struct
{
    Actor*  bomb;
    Actor*  target;
    Vec3f   off;
    u8      kind;
    u8      age;
    u8      away;           /* It has been away from Link: now it can stick to him */
}
GearSticky;

typedef struct
{
    Actor*  chu;
    Actor*  target;
    u8      life;
}
GearChu;

typedef struct
{
    Actor*  actor;
    u8      cat;
    u8      frames;
    u8      back;
    f32     gravity;
}
GearReturn;

static const u16 kCButtons[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
static const s16 kCx[3] = { 240, 262, 284 };
static const s16 kCy[3] = { 31, 47, 31 };
static const char* const kCNames[3] = { ART_CLEFT, ART_CDOWN, ART_CRIGHT };

static const char* const kRarity[3] = { "Common", "Rare", "Legendary" };
static const u32 kRarityColor[3] = { 0xc0c0c0ff, 0x4080ffff, 0xffc020ff };
static const s16 kRarityRupees[3] = { 1, 20, 200 };

static struct
{
    GearShot    shots[MAX_SHOTS];
    GearSticky  sticky[MAX_STICKY];
    GearChu     chus[MAX_CHUS];
    /* Boomerang Throws */
    GearReturn  returns[MAX_RETURNS];
    Actor*      lastHeld;
    u8          lastHeldCat;
    Actor*      thrown;
    u8          thrownCat;
    u8          thrownWait;
    /* Heavy Sword */
    u8          slowLeft;
    /* Item Cooldown */
    u16         cool[3];
    /* Loot Boxes */
    u8          boxes;
    u8          reelLeft;
    u8          reelShow;
    u8          rarity;
    /* Pay to Win */
    u8          coinLeft;
    /* DLC Items */
    u8          dlc[3];
    u8          prompt;
    u16         replay;
    /* Triple Bombs */
    Actor*      seen[MAX_SEEN];
    u8          seenNext;
}
sGear;

static Input* Gear_Input(PlayState* play)
{
    return &play->state.input[0];
}

static int Gear_Seen(Actor* a)
{
    for (int i = 0; i < MAX_SEEN; ++i)
    {
        if (sGear.seen[i] == a)
            return 1;
    }
    return 0;
}

static void Gear_See(Actor* a)
{
    if (!a)
        return;
    sGear.seen[sGear.seenNext] = a;
    sGear.seenNext = (sGear.seenNext + 1) % MAX_SEEN;
}

/* How far a point is from a segment */
static f32 Gear_SegDist(const Vec3f* p, const Vec3f* a, const Vec3f* b)
{
    Vec3f ab;
    Vec3f ap;
    Vec3f q;
    f32 t;
    f32 len;

    ab.x = b->x - a->x;
    ab.y = b->y - a->y;
    ab.z = b->z - a->z;
    ap.x = p->x - a->x;
    ap.y = p->y - a->y;
    ap.z = p->z - a->z;
    len = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
    t = (len > 0.f) ? (ap.x * ab.x + ap.y * ab.y + ap.z * ab.z) / len : 0.f;
    if (t < 0.f)
        t = 0.f;
    if (t > 1.f)
        t = 1.f;
    q.x = a->x + ab.x * t;
    q.y = a->y + ab.y * t;
    q.z = a->z + ab.z * t;
    return Math_Vec3f_DistXYZ((Vec3f*)p, &q);
}

/*
 * Mega Arrows and Mystery Arrows: what Link shoots becomes something else
 */
static GearShot* Gear_NewShot(void)
{
    for (int i = 0; i < MAX_SHOTS; ++i)
    {
        if (!sGear.shots[i].kind)
            return &sGear.shots[i];
    }
    return NULL;
}

static void Gear_Shoot(Actor* arrow, u8 kind, f32 speed, u8 life)
{
    GearShot* s;
    f32 c;

    s = Gear_NewShot();
    if (!s)
        return;
    s->kind = kind;
    s->pos = arrow->world.pos;
    c = Math_CosS(arrow->world.rot.x);
    s->dir.x = c * Math_SinS(arrow->world.rot.y);
    s->dir.y = Math_SinS(arrow->world.rot.x);
    s->dir.z = c * Math_CosS(arrow->world.rot.y);
    s->speed = speed;
    s->life = life;
    s->hitCount = 0;
}

static int Gear_LinkArrow(Actor* a)
{
    if (a->id != ACTOR_EN_ARROW || a->parent || !a->update || a->speed <= 0.f || Brawl_IsMine(a))
        return 0;
    return (a->params >= 0 && a->params <= 5) || a->params == ARROW_SEEDS;
}

static void Gear_Arrows(PlayState* play, Player* link)
{
    Actor* next;
    int kind;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = next)
    {
        next = a->next;
        if (!Gear_LinkArrow(a))
            continue;
        if (Pack_Running(CHAOS_MEGA_ARROWS))
        {
            Gear_Shoot(a, SHOT_BOLT, BOLT_SPEED, 30);
            PlaySound(SFX_HAMMER);
            Actor_Kill(a);
            continue;
        }
        /* Mystery Arrows */
        kind = Pack_Rand(5);
        if (kind < 3)
            Brawl_Arrow(play, &a->world.pos, a->world.rot.x, a->world.rot.y, kind == 0 ? ARROW_FIRE : (kind == 1 ? ARROW_ICE : ARROW_LIGHT));
        else
            Gear_Shoot(a, kind == 3 ? SHOT_BOMB : SHOT_CUCCO, kind == 3 ? 22.f : 18.f, 40);
        Pack_FloatText(&a->world.pos, "?", 0xffffffff, 1);
        Actor_Kill(a);
    }
}

static int Gear_ShotHit(GearShot* s, Actor* a)
{
    for (int i = 0; i < s->hitCount; ++i)
    {
        if (s->hit[i] == a)
            return 1;
    }
    return 0;
}

static void Gear_ShotEnd(PlayState* play, GearShot* s)
{
    Vec3f still = { 0.f, 0.f, 0.f };

    if (s->kind == SHOT_BOMB)
        Pack_Explode(play, &s->pos);
    else if (s->kind == SHOT_CUCCO)
    {
        Pack_Particle(&s->pos, &still, PART_SMOKE, 16, 0xffffffc0);
        Pack_Confetti(&s->pos, 6, 3.f);
        PlaySound(NA_SE_EV_CHICKEN_CRY_M);
    }
    else
        Pack_Particle(&s->pos, &still, PART_SMOKE, 12, 0xfff0a0c0);
    s->kind = SHOT_NONE;
}

static void Gear_Shots(PlayState* play, Player* link)
{
    GearShot* s;
    Vec3f next;

    for (int i = 0; i < MAX_SHOTS; ++i)
    {
        s = &sGear.shots[i];
        if (!s->kind)
            continue;
        if (!s->life--)
        {
            Gear_ShotEnd(play, s);
            continue;
        }
        if (s->kind == SHOT_BOMB)
            s->dir.y -= 0.02f;
        next.x = s->pos.x + s->dir.x * s->speed;
        next.y = s->pos.y + s->dir.y * s->speed;
        next.z = s->pos.z + s->dir.z * s->speed;
        /* Enemies along the way */
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || Gear_ShotHit(s, a) || Gear_SegDist(&a->focus.pos, &s->pos, &next) > 45.f)
                continue;
            if (s->kind == SHOT_BOMB)
            {
                s->pos = a->focus.pos;
                Gear_ShotEnd(play, s);
                break;
            }
            Brawl_HitMark(play, HITMARK_WHITE, &a->focus.pos);
            Brawl_ShootAt(play, a, 35.f, 2);
            if (s->hitCount < SHOT_HITS)
                s->hit[s->hitCount++] = a;
            if (s->kind == SHOT_CUCCO)
            {
                s->pos = a->focus.pos;
                Gear_ShotEnd(play, s);
                break;
            }
        }
        if (!s->kind)
            continue;
        /* A wall (or the floor) stops it */
        if (Pack_Blocked(play, &s->pos, &next) || next.y < Pack_FloorAt(play, &next, 10.f))
        {
            Gear_ShotEnd(play, s);
            continue;
        }
        s->pos = next;
    }
}

/* The shots in 3D: a bolt of light, a bomb with its fuse, a cucco */
static void Gear_DrawShots(PlayState* play)
{
    GearShot* s;
    MtxF frame;
    Vec3f tail;
    Vec3f trail[2];
    Vec3f spark;
    Vec3f ahead;
    s16 pitch;
    s16 yaw;

    for (int pass = 0; pass < 2; ++pass)
    {
        K3_Begin(play, pass);
        for (int i = 0; i < MAX_SHOTS; ++i)
        {
            s = &sGear.shots[i];
            if (!s->kind)
                continue;
            ahead.x = s->pos.x + s->dir.x;
            ahead.y = s->pos.y + s->dir.y;
            ahead.z = s->pos.z + s->dir.z;
            pitch = Math_Vec3f_Pitch(&s->pos, &ahead);
            yaw = Math_Vec3f_Yaw(&s->pos, &ahead);
            if (s->kind == SHOT_BOLT)
            {
                tail.x = s->pos.x - s->dir.x * BOLT_LENGTH;
                tail.y = s->pos.y - s->dir.y * BOLT_LENGTH;
                tail.z = s->pos.z - s->dir.z * BOLT_LENGTH;
                if (pass)
                {
                    trail[0] = tail;
                    trail[1] = s->pos;
                    K3_Ribbon(trail, 2, 4.f, 20.f, 0xffd840d0);
                    K3_Halo(&s->pos, 44.f, 0xffe060c0);
                }
                else
                {
                    K3_Glow(1);
                    K3_Frame(&frame, &s->pos, pitch, yaw, (s16)(gChaosState.ticks * 0x2000), 1.f);
                    K3_Part(K3_BALL, &frame, 0.f, 0.f, 2.f, 5.f, 5.f, 16.f, 0xfff8c0ff);
                }
                continue;
            }
            if (pass)
            {
                if (s->kind == SHOT_BOMB)
                {
                    spark = s->pos;
                    spark.y += 12.f;
                    K3_Halo(&spark, 26.f, (gChaosState.ticks & 2) ? 0xff8020e0 : 0xffe070e0);
                }
                continue;
            }
            K3_Glow(0);
            if (s->kind == SHOT_BOMB)
            {
                /* Tumbling over as it flies */
                K3_Frame(&frame, &s->pos, (s16)(s->life * 0x1800), yaw, 0, 1.f);
                K3_ModelR(K3M_BOMB, &frame, 0.f, 0.f, 0.f, 0, 0, 0, 0.8f, 0.8f, 0.8f, 0x2c3670ff);
            }
            else
            {
                K3_Frame(&frame, &s->pos, pitch, yaw, 0, 0.8f);
                K3_Cucco(&frame, (s16)(Math_SinS((s16)(gChaosState.ticks * 0x3800)) * 0x2800), 0xffffffff);
            }
        }
    }
}

/*
 * Sticky Bombs
 */
static GearSticky* Gear_StickyFind(Actor* bomb)
{
    for (int i = 0; i < MAX_STICKY; ++i)
    {
        if (sGear.sticky[i].bomb == bomb)
            return &sGear.sticky[i];
    }
    return NULL;
}

static void Gear_Stick(GearSticky* s, u8 kind, Actor* target)
{
    s->kind = kind;
    s->target = target;
    if (target)
        Math_Vec3f_Diff(&s->bomb->world.pos, &target->world.pos, &s->off);
    else
        s->off = s->bomb->world.pos;
    PlaySound(SFX_THUD);
    Pack_FloatText(&s->bomb->world.pos, "STUCK", 0xffffffff, 0);
}

static void Gear_Sticky(PlayState* play, Player* link)
{
    GearSticky* s;
    Actor* bomb;
    f32 d;

    /* Link's new bombs */
    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_BOM || a->params != 0 || !a->update || Gear_StickyFind(a))
            continue;
        s = Gear_StickyFind(NULL);
        if (!s)
            break;
        memset(s, 0, sizeof(*s));
        s->bomb = a;
    }
    for (int i = 0; i < MAX_STICKY; ++i)
    {
        s = &sGear.sticky[i];
        bomb = s->bomb;
        if (!bomb)
            continue;
        if (!Pack_ActorOk(play, bomb, ACTORCAT_EXPLOSIVE))
        {
            s->bomb = NULL;
            continue;
        }
        switch (s->kind)
        {
        case STICK_FREE:
            if (bomb == link->heldActor)
            {
                s->age = 0;
                continue;
            }
            if (s->age < 255)
                s->age++;
            d = Math_Vec3f_DistXYZ(&bomb->world.pos, &link->actor.world.pos);
            if (d > 60.f)
                s->away = 1;
            for (Actor* a = Pack_Enemies(play); a; a = a->next)
            {
                if (Pack_LiveEnemy(a) && Math_Vec3f_DistXYZ(&bomb->world.pos, &a->focus.pos) < 40.f)
                {
                    Gear_Stick(s, STICK_ENEMY, a);
                    break;
                }
            }
            if (s->kind == STICK_FREE && (bomb->bgCheckFlags & BGCHECKFLAG_WALL))
                Gear_Stick(s, STICK_WALL, NULL);
            else if (s->kind == STICK_FREE && s->away && s->age > 10 && Math_Vec3f_DistXYZ(&bomb->world.pos, &link->actor.focus.pos) < 35.f)
                Gear_Stick(s, STICK_LINK, &link->actor);
            break;
        case STICK_ENEMY:
            if (!Pack_EnemyOk(play, s->target))
            {
                s->kind = STICK_WALL;
                s->off = bomb->world.pos;
                break;
            }
            /* Fallthrough */
        case STICK_LINK:
            if (s->kind != STICK_WALL)
            {
                bomb->world.pos.x = s->target->world.pos.x + s->off.x;
                bomb->world.pos.y = s->target->world.pos.y + s->off.y;
                bomb->world.pos.z = s->target->world.pos.z + s->off.z;
            }
            /* Fallthrough */
        default:
            if (s->kind == STICK_WALL)
                bomb->world.pos = s->off;
            bomb->velocity.x = bomb->velocity.y = bomb->velocity.z = 0.f;
            bomb->speed = 0.f;
            bomb->gravity = 0.f;
            break;
        }
    }
}

/*
 * Homing Bombchus: straight at the nearest enemy, through anything
 */
static void Gear_Chus(PlayState* play, Player* link)
{
    GearChu* c;
    Vec3f to;
    f32 d;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_BOM_CHU || !a->update)
            continue;
        c = NULL;
        for (int i = 0; i < MAX_CHUS; ++i)
        {
            if (sGear.chus[i].chu == a)
            {
                c = &sGear.chus[i];
                break;
            }
        }
        if (c)
            continue;
        for (int i = 0; i < MAX_CHUS; ++i)
        {
            if (!sGear.chus[i].chu)
            {
                sGear.chus[i].chu = a;
                sGear.chus[i].target = NULL;
                sGear.chus[i].life = 6 * FPS;
                break;
            }
        }
    }
    for (int i = 0; i < MAX_CHUS; ++i)
    {
        c = &sGear.chus[i];
        if (!c->chu)
            continue;
        if (!Pack_ActorOk(play, c->chu, ACTORCAT_EXPLOSIVE))
        {
            c->chu = NULL;
            continue;
        }
        if (!c->target || !Pack_EnemyOk(play, c->target) || !Pack_LiveEnemy(c->target))
            c->target = Brawl_NearestEnemy(play, &c->chu->world.pos, 1500.f);
        if (!c->target)
            continue;
        Brawl_Hold(c->chu);
        to = c->target->focus.pos;
        d = Math_Vec3f_DistXYZ(&c->chu->world.pos, &to);
        if (d < 30.f || !--c->life)
        {
            Pack_Explode(play, &c->chu->world.pos);
            Actor_Kill(c->chu);
            c->chu = NULL;
            continue;
        }
        c->chu->world.pos.x += (to.x - c->chu->world.pos.x) * 11.f / d;
        c->chu->world.pos.y += (to.y - c->chu->world.pos.y) * 11.f / d;
        c->chu->world.pos.z += (to.z - c->chu->world.pos.z) * 11.f / d;
        c->chu->shape.rot.y = c->chu->world.rot.y = Math_Vec3f_Yaw(&c->chu->world.pos, &to);
        if ((c->life & 3) == 0)
            Pack_Particle(&c->chu->world.pos, &c->chu->velocity, PART_SMOKE, 10, 0xc0c0c0a0);
    }
}

/*
 * Boomerang Throws: what Link throws comes back to him
 */
static void Gear_Throws(PlayState* play, Player* link)
{
    GearReturn* r;
    Vec3f to;
    f32 d;

    /* Something left his hands: thrown, if it flies */
    if (sGear.lastHeld && link->heldActor != sGear.lastHeld)
    {
        sGear.thrown = sGear.lastHeld;
        sGear.thrownCat = sGear.lastHeldCat;
        sGear.thrownWait = 3;
    }
    sGear.lastHeld = link->heldActor;
    if (sGear.lastHeld)
        sGear.lastHeldCat = sGear.lastHeld->category;
    if (sGear.thrown)
    {
        if (!Pack_ActorOk(play, sGear.thrown, sGear.thrownCat) || !sGear.thrownWait--)
            sGear.thrown = NULL;
        else if (sGear.thrown->speed > 2.f || sGear.thrown->velocity.y > 2.f)
        {
            for (int i = 0; i < MAX_RETURNS; ++i)
            {
                r = &sGear.returns[i];
                if (r->actor)
                    continue;
                r->actor = sGear.thrown;
                r->cat = sGear.thrownCat;
                r->frames = 12;
                r->back = 0;
                r->gravity = sGear.thrown->gravity;
                break;
            }
            sGear.thrown = NULL;
        }
    }
    for (int i = 0; i < MAX_RETURNS; ++i)
    {
        r = &sGear.returns[i];
        if (!r->actor)
            continue;
        if (!Pack_ActorOk(play, r->actor, r->cat) || r->actor == link->heldActor)
        {
            r->actor = NULL;
            continue;
        }
        if (!r->back)
        {
            if (!--r->frames)
            {
                r->back = 1;
                r->frames = 2 * FPS;
            }
            continue;
        }
        to = link->actor.focus.pos;
        d = Math_Vec3f_DistXYZ(&r->actor->world.pos, &to);
        r->actor->velocity.x = r->actor->velocity.y = r->actor->velocity.z = 0.f;
        r->actor->speed = 0.f;
        if (d < 35.f || !--r->frames)
        {
            /* Back: it drops at his feet */
            r->actor->gravity = r->gravity;
            r->actor->velocity.y = 2.f;
            r->actor = NULL;
            continue;
        }
        r->actor->gravity = 0.f;
        r->actor->world.pos.x += (to.x - r->actor->world.pos.x) * 14.f / d;
        r->actor->world.pos.y += (to.y - r->actor->world.pos.y) * 14.f / d;
        r->actor->world.pos.z += (to.z - r->actor->world.pos.z) * 14.f / d;
        r->actor->shape.rot.y += 0x1800;
    }
}

/*
 * Heavy Sword: half as fast, three times the damage, and enemies fly
 */
static void Gear_Heavy(PlayState* play, Player* link)
{
    Actor* a;
    u16 damage;

    if (gChaosState.ctrl && gPackEv.swung)
        sGear.slowLeft = HEAVY_SLOW;
    if (sGear.slowLeft || link->meleeWeaponState)
    {
        for (a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
                continue;
            damage = a->colChkInfo.damage * 3;
            a->colChkInfo.damage = (damage > 255) ? 255 : (u8)damage;
        }
    }
    if (sGear.slowLeft)
    {
        sGear.slowLeft--;
        if (sGear.slowLeft & 1)
            Brawl_Hold(&link->actor);
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        a = gPackEv.hitEnemy[i];
        if (a && gPackEv.swordHit[i])
            Brawl_Knock(a, Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos), 250.f);
    }
}

/*
 * Item Cooldown
 */
static void Gear_Cooldown(PlayState* play, Player* link)
{
    Input* input;

    input = Gear_Input(play);
    for (int c = 0; c < 3; ++c)
    {
        if (sGear.cool[c])
            sGear.cool[c]--;
        if (!(input->press.button & kCButtons[c]))
            continue;
        if (sGear.cool[c])
        {
            input->press.button &= ~kCButtons[c];
            PlaySound(NA_SE_SY_ERROR);
        }
        else if (gChaosState.ctrl && Brawl_CItem(c + 1) != ITEM_NONE)
            sGear.cool[c] = COOLDOWN;
    }
}

static void Gear_DrawCooldown(PlayState* play, Gfx** dl)
{
    char buf[4];

    for (int c = 0; c < 3; ++c)
    {
        if (!sGear.cool[c])
            continue;
        Art_Circle(dl, kCx[c], kCy[c], 12, 0x080c18c0);
        Art_Ring(dl, kCx[c], kCy[c], 12, 1.4f, 0x406080c0);
        /* A light going around while it waits */
        for (int i = 0; i < 5; ++i)
        {
            s16 a = (s16)(0x8000 - gChaosState.ticks * 0x600 + i * 0x500);

            Art_Circle(dl, kCx[c] + Math_SinS(a) * 11.f, kCy[c] + Math_CosS(a) * 11.f, 1.f + i * 0.3f, 0x80d0ff00 | (60 + i * 48));
        }
        Pack_Number(buf, (sGear.cool[c] + FPS - 1) / FPS);
        Art_Text(dl, kCx[c] - Art_TextWidth(buf, 16.f) * 0.5f, kCy[c] - 8, buf, 0xffffffff, 16.f, ART_OUTLINE);
    }
}

/*
 * Loot Boxes: every rupee is a roll
 */
static void Gear_Loot(PlayState* play, Player* link)
{
    int roll;
    Vec3f pos;

    if (gPackEv.rupees > 0)
    {
        Pack_AddRupees(-gPackEv.rupees);
        if (sGear.boxes < 9)
            sGear.boxes++;
    }
    if (sGear.reelShow)
    {
        sGear.reelShow--;
        return;
    }
    if (sGear.reelLeft)
    {
        if (--sGear.reelLeft)
        {
            if ((sGear.reelLeft % 3) == 0)
                PlaySound(SFX_CURSOR);
            return;
        }
        roll = Pack_Rand(100);
        sGear.rarity = (roll < 70) ? 0 : (roll < 95 ? 1 : 2);
        Pack_AddRupees(kRarityRupees[sGear.rarity]);
        sGear.reelShow = REEL_SHOW;
        PlaySound(sGear.rarity == 2 ? SFX_ITEM : NA_SE_SY_GET_RUPY);
        if (sGear.rarity == 2)
        {
            pos = link->actor.focus.pos;
            Pack_Confetti(&pos, 20, 5.f);
        }
        return;
    }
    if (sGear.boxes)
    {
        sGear.boxes--;
        sGear.reelLeft = REEL_TIME;
        PlaySound(SFX_BOX);
    }
}

static void Gear_DrawLoot(PlayState* play, Gfx** dl)
{
    char buf[24];
    f32 k;
    f32 x;
    u32 color;
    int r;

    if (!sGear.reelLeft && !sGear.reelShow)
        return;
    r = sGear.reelLeft ? 0 : sGear.rarity;
    color = kRarityColor[r];
    if (!sGear.reelLeft)
    {
        /* Won: light of its color bursts out from behind the box */
        k = (REEL_SHOW - sGear.reelShow) / 8.f;
        k = k > 1.f ? 1.f : k;
        Art_Glow(dl, 160, 170, 50 + k * 70, (color & 0xffffff00) | 0xb0);
        for (int i = 0; i < 10; ++i)
        {
            s16 a = (s16)(i * 0x199a + gChaosState.ticks * 0xc0);

            Art_Icon(dl, ART_SPARK, 160 + Math_SinS(a) * 84.f * k, 170 + Math_CosS(a) * 34.f * k, 6 + r * 2, (color & 0xffffff00) | 0xe0);
        }
    }
    /* A chest's lid: wood, gold bands, studs */
    Art_Board(dl, ART_WOOD, 92, 142, 228, 198, 0x7850a8ff, 0x28143cff, 0xffe088ff);
    for (int i = 0; i < 2; ++i)
    {
        Art_Gradient(dl, i ? 212 : 100, 144, i ? 218 : 106, 196, 0xffe890ff, 0xa06818ff);
        Art_Screw(dl, i ? 215 : 103, 149, 1.8f);
        Art_Screw(dl, i ? 215 : 103, 194, 1.8f);
    }
    Art_Center(dl, 143, "LOOT BOX", 0xffe090ff, 14.f, ART_TITLE);
    Art_Panel(dl, 98, 160, 222, 192, 0x0c0818ff, 0x241838ff, 0x000000ff);
    if (sGear.reelLeft)
    {
        /* The rarities roll by, slower and slower */
        k = (sGear.reelLeft > 15) ? sGear.reelLeft * 0.5f : 7.5f - (15 - sGear.reelLeft) * 0.2f;
        for (int i = -1; i <= 1; ++i)
        {
            int n = (int)k + i;

            x = 160.f + (i + 1.f - (k - (int)k)) * 62.f - 62.f;
            if (x < 128.f || x > 192.f)
                continue;
            r = (n + 3) % 3;
            Art_Panel(dl, x - 28, 163, x + 28, 189, Art_Shade(kRarityColor[r], -0.3f), Art_Shade(kRarityColor[r], -0.65f), kRarityColor[r]);
            Art_Text(dl, x - Art_TextWidth(kRarity[r], 11.f) * 0.5f, 170, kRarity[r], 0xffffffff, 11.f, ART_OUTLINE);
        }
        /* The drum's shade, the pointers */
        Art_Gradient(dl, 98, 161, 222, 169, 0x000000b0, 0x00000000);
        Art_Gradient(dl, 98, 183, 222, 191, 0x00000000, 0x000000b0);
        Art_Triangle(dl, 160, 168, 5, -8, 0xffe060ff);
        Art_Triangle(dl, 160, 184, 5, 8, 0xffe060ff);
        return;
    }
    Art_Center(dl, 159, kRarity[r], color, 17.f, ART_TITLE);
    Brawl_Copy(buf, "+");
    Pack_Number(buf + 1, kRarityRupees[r]);
    x = Art_TextWidth(buf, 14.f) * 0.5f;
    Art_Badge(dl, ART_RUPEE, 160 - x - 3, 184, 7, 0x40e070ff);
    Art_Text(dl, 160 - x + 6, 176, buf, 0xffffffff, 14.f, ART_SHADOW);
    if (sGear.boxes)
    {
        Brawl_Copy(buf, "x");
        Pack_Number(buf + 1, sGear.boxes);
        Art_Badge(dl, ART_BALL, 224, 145, 10, 0xf02838ff);
        Art_Text(dl, 224 - Art_TextWidth(buf, 11.f) * 0.5f, 139, buf, 0xffffffff, 11.f, 0);
    }
}

/*
 * Pay to Win: a rupee a swing
 */
static void Gear_PayToWin(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;

    input = Gear_Input(play);
    if (sGear.coinLeft)
        sGear.coinLeft--;
    if (!gChaosState.ctrl)
        return;
    if (gPackEv.swung && gSave.info.playerData.rupees > 0)
    {
        Pack_AddRupees(-1);
        pos = link->bodyPartsPos[BP_R_HAND];
        Pack_FloatText(&pos, "-1", 0xff6060ff, 0);
        PlaySound(SFX_RUPEE_COUNT);
    }
    if (gSave.info.playerData.rupees == 0 && Brawl_SwordOnB())
    {
        if (input->press.button & B_BUTTON)
        {
            sGear.coinLeft = FPS;
            PlaySound(NA_SE_SY_ERROR);
        }
        Pack_Release(input, B_BUTTON);
    }
}

static void Gear_DrawPay(PlayState* play, Gfx** dl)
{
    f32 y;
    f32 turn;

    if (!sGear.coinLeft)
        return;
    /* The slot, a coin spinning its way in */
    y = 96.f + 6.f * Math_SinS((s16)(gChaosState.ticks * 0x900));
    turn = Math_CosS((s16)(gChaosState.ticks * 0x1200));
    turn = turn < 0.f ? -turn : turn;
    Art_Glow(dl, 160, y, 34, 0xffc02090);
    Art_BadgeWide(dl, ART_COIN, 161.5f, y, 2.f + 14.f * turn, 16, 0x986010ff);
    Art_BadgeWide(dl, ART_COIN, 160, y, 1.f + 14.f * turn, 16, 0xffd848ff);
    if (turn > 0.3f)
        Art_BadgeWide(dl, ART_STAR, 160, y, 8.f * turn, 8, 0xffb020ff);
    if (gChaosState.ticks & 8)
        Art_Center(dl, 118, "INSERT COIN", 0xffe040ff, 26.f, ART_TITLE);
    else
        Art_Center(dl, 118, "INSERT COIN", 0xff8828ff, 26.f, ART_TITLE);
}

/*
 * DLC Items: some C buttons ask to be bought, every time
 */
static void Gear_DlcStart(void)
{
    int list[3];
    int n;

    n = 0;
    for (int c = 0; c < 3; ++c)
    {
        sGear.dlc[c] = 0;
        if (Brawl_CItem(c + 1) != ITEM_NONE)
            list[n++] = c;
    }
    if (!n)
        return;
    sGear.dlc[list[Pack_Rand(n)]] = 1;
    if (n > 1 && Pack_Rand(2))
        sGear.dlc[list[Pack_Rand(n)]] = 1;
    sGear.prompt = 0;
    sGear.replay = 0;
}

static void Gear_Dlc(PlayState* play, Player* link)
{
    Input* input;
    u16 press;

    input = Gear_Input(play);
    if (sGear.replay)
    {
        /* Bought: as if the button was pressed again */
        Brawl_Press(input, sGear.replay);
        sGear.replay = 0;
        return;
    }
    if (sGear.prompt)
    {
        press = input->press.button;
        if (press & A_BUTTON)
        {
            if (gSave.info.playerData.rupees >= DLC_PRICE)
            {
                Pack_AddRupees(-DLC_PRICE);
                sGear.replay = kCButtons[sGear.prompt - 1];
                PlaySound(SFX_RUPEE_COUNT);
            }
            else
            {
                Brawl_Banner("Not enough rupees!", 0xff6060ff, 30);
                PlaySound(NA_SE_SY_ERROR);
            }
            sGear.prompt = 0;
        }
        else if (press & B_BUTTON)
        {
            sGear.prompt = 0;
            PlaySound(SFX_CANCEL);
        }
        Brawl_Stop(play, input);
        return;
    }
    if (!gChaosState.ctrl || Pack_Taken())
        return;
    for (int c = 0; c < 3; ++c)
    {
        if (!sGear.dlc[c] || !(input->press.button & kCButtons[c]) || Brawl_CItem(c + 1) == ITEM_NONE)
            continue;
        input->press.button &= ~kCButtons[c];
        sGear.prompt = c + 1;
        PlaySound(SFX_POP);
        Brawl_Stop(play, input);
        return;
    }
}

static void Gear_DrawDlc(PlayState* play, Gfx** dl)
{
    char buf[40];

    for (int c = 0; c < 3; ++c)
    {
        if (!sGear.dlc[c])
            continue;
        Art_Circle(dl, kCx[c], kCy[c], 12, 0x00000090);
        Art_Badge(dl, ART_LOCK, kCx[c], kCy[c], 10, 0xffc83cff);
    }
    if (!sGear.prompt)
        return;
    /* The store's window */
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0x00000090);
    Art_Panel(dl, 40, 66, 280, 172, 0x283850ff, 0x101828ff, 0x60c8ffff);
    Art_Gradient(dl, 43, 69, 277, 90, 0x40a8f0ff, 0x1860b0ff);
    Art_Center(dl, 70, "DLC REQUIRED", 0xffffffff, 17.f, ART_OUTLINE);
    Art_Glow(dl, 76, 118, 40, 0xffd04070);
    Art_Badge(dl, ART_LOCK, 76, 118, 25, 0xffc83cff);
    Brawl_Copy(buf, "Unlock ");
    Brawl_Cat(buf, kCNames[sGear.prompt - 1]);
    Brawl_Cat(buf, " item");
    Art_Text(dl, 108, 98, buf, 0xffffffff, 14.f, ART_SHADOW);
    Art_Badge(dl, ART_RUPEE, 114, 126, 9, 0xff5040ff);
    Art_Text(dl, 127, 116, "50", 0xffe060ff, 20.f, ART_TITLE);
    /* A red tag */
    Art_Panel(dl, 160, 117, 252, 135, 0xff6850ff, 0xb01818ff, 0xffd0c0ff);
    Art_Mark(dl, 206, 126, "ONLY TODAY!", 0xffffffff, 13.f, ART_SHADOW);
    Art_Panel(dl, 62, 145, 154, 165, 0x50c860ff, 0x188030ff, 0xffffffa0);
    Art_Text(dl, 84, 147, ART_A " Buy", 0xffffffff, 15.f, ART_SHADOW);
    Art_Panel(dl, 166, 145, 258, 165, 0x687080ff, 0x343840ff, 0xffffffa0);
    Art_Text(dl, 180, 147, ART_B " Cancel", 0xffffffff, 15.f, ART_SHADOW);
}

/*
 * Triple Bombs
 */
static void Gear_Triple(PlayState* play, Player* link)
{
    Actor* made;
    Vec3f pos;
    s16 yaw;
    int bomb;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (!a->update || Gear_Seen(a) || Brawl_IsMine(a))
            continue;
        bomb = (a->id == ACTOR_EN_BOM && a->params == 0);
        if (!bomb && a->id != ACTOR_EN_BOM_CHU)
            continue;
        Gear_See(a);
        /* Only what Link just took out: a bomb in his hands, a Bombchu at his feet */
        if (bomb ? (a != link->heldActor) : (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > 60.f))
            continue;
        for (int k = -1; k <= 1; k += 2)
        {
            if (bomb)
            {
                yaw = link->actor.shape.rot.y + 0x4000 * k;
                pos = link->actor.world.pos;
                pos.x += Math_SinS(yaw) * 35.f;
                pos.z += Math_CosS(yaw) * 35.f;
                pos.y += 5.f;
                made = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos.x, pos.y, pos.z, 0, 0, 0, 0);
                if (made)
                    BOMB_TIMER(made) = BOMB_TIMER(a);
            }
            else
            {
                pos = a->world.pos;
                made = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM_CHU, pos.x, pos.y, pos.z, 0, a->shape.rot.y + 0x1800 * k, 0, 0);
            }
            Brawl_Mine(made);
            Gear_See(made);
        }
        PlaySound(SFX_SKIP);
    }
}

/*
 * The hooks
 */
static int Gear_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ITEM_COOLDOWN:
    case CHAOS_DLC_ITEMS:
        return Brawl_CItem(1) != ITEM_NONE || Brawl_CItem(2) != ITEM_NONE || Brawl_CItem(3) != ITEM_NONE;
    case CHAOS_PAY_TO_WIN:
        return Brawl_SwordOnB();
    }
    return 1;
}

static void Gear_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_STICKY_BOMBS:
        for (int i = 0; i < MAX_STICKY; ++i)
            sGear.sticky[i].bomb = NULL;
        break;
    case CHAOS_HOMING_BOMBCHUS:
        for (int i = 0; i < MAX_CHUS; ++i)
            sGear.chus[i].chu = NULL;
        break;
    case CHAOS_BOOMERANG_THROWS:
        sGear.lastHeld = NULL;
        sGear.thrown = NULL;
        for (int i = 0; i < MAX_RETURNS; ++i)
            sGear.returns[i].actor = NULL;
        break;
    case CHAOS_HEAVY_SWORD:
        sGear.slowLeft = 0;
        break;
    case CHAOS_ITEM_COOLDOWN:
        sGear.cool[0] = sGear.cool[1] = sGear.cool[2] = 0;
        break;
    case CHAOS_LOOT_BOXES:
        sGear.boxes = 0;
        sGear.reelLeft = 0;
        sGear.reelShow = 0;
        break;
    case CHAOS_PAY_TO_WIN:
        sGear.coinLeft = 0;
        break;
    case CHAOS_DLC_ITEMS:
        Gear_DlcStart();
        break;
    case CHAOS_TRIPLE_BOMBS:
        /* The bombs already out are not new */
        for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
            Gear_See(a);
        break;
    }
}

static void Gear_End(PlayState* play, int effect)
{
    GearReturn* r;

    switch (effect)
    {
    case CHAOS_BOOMERANG_THROWS:
        for (int i = 0; i < MAX_RETURNS; ++i)
        {
            r = &sGear.returns[i];
            if (r->actor && Pack_ActorOk(play, r->actor, r->cat))
                r->actor->gravity = r->gravity;
            r->actor = NULL;
        }
        break;
    case CHAOS_LOOT_BOXES:
        /* The boxes still unopened pay what they held */
        if (sGear.reelLeft)
            sGear.boxes++;
        while (sGear.boxes)
        {
            sGear.boxes--;
            Pack_AddRupees(1);
        }
        sGear.reelLeft = 0;
        sGear.reelShow = 0;
        break;
    case CHAOS_DLC_ITEMS:
        sGear.prompt = 0;
        sGear.replay = 0;
        sGear.dlc[0] = sGear.dlc[1] = sGear.dlc[2] = 0;
        break;
    case CHAOS_ITEM_COOLDOWN:
        sGear.cool[0] = sGear.cool[1] = sGear.cool[2] = 0;
        break;
    }
}

static void Gear_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_MEGA_ARROWS) || Pack_Running(CHAOS_MYSTERY_ARROWS))
        Gear_Arrows(play, link);
    Gear_Shots(play, link);
    if (Pack_Running(CHAOS_TRIPLE_BOMBS))
        Gear_Triple(play, link);
    if (Pack_Running(CHAOS_STICKY_BOMBS))
        Gear_Sticky(play, link);
    if (Pack_Running(CHAOS_HOMING_BOMBCHUS))
        Gear_Chus(play, link);
    if (Pack_Running(CHAOS_BOOMERANG_THROWS))
        Gear_Throws(play, link);
    if (Pack_Running(CHAOS_HEAVY_SWORD))
        Gear_Heavy(play, link);
    if (Pack_Running(CHAOS_DLC_ITEMS))
        Gear_Dlc(play, link);
    if (Pack_Running(CHAOS_ITEM_COOLDOWN))
        Gear_Cooldown(play, link);
    if (Pack_Running(CHAOS_LOOT_BOXES))
        Gear_Loot(play, link);
    if (Pack_Running(CHAOS_PAY_TO_WIN))
        Gear_PayToWin(play, link);
}

static void Gear_NewScene(void)
{
    for (int i = 0; i < MAX_SHOTS; ++i)
        sGear.shots[i].kind = SHOT_NONE;
    for (int i = 0; i < MAX_STICKY; ++i)
        sGear.sticky[i].bomb = NULL;
    for (int i = 0; i < MAX_CHUS; ++i)
        sGear.chus[i].chu = NULL;
    for (int i = 0; i < MAX_RETURNS; ++i)
        sGear.returns[i].actor = NULL;
    for (int i = 0; i < MAX_SEEN; ++i)
        sGear.seen[i] = NULL;
    sGear.lastHeld = NULL;
    sGear.thrown = NULL;
    sGear.prompt = 0;
    sGear.replay = 0;
}

/* Shots still flying (they outlast the effect) are drawn in the world */
static int Gear_WantsLink(void)
{
    for (int i = 0; i < MAX_SHOTS; ++i)
    {
        if (sGear.shots[i].kind)
            return 1;
    }
    return 0;
}

static void Gear_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_ITEM_COOLDOWN))
        Gear_DrawCooldown(play, dl);
    if (Pack_Running(CHAOS_LOOT_BOXES))
        Gear_DrawLoot(play, dl);
    if (Pack_Running(CHAOS_PAY_TO_WIN))
        Gear_DrawPay(play, dl);
    if (Pack_Running(CHAOS_DLC_ITEMS))
        Gear_DrawDlc(play, dl);
}

const ChaosPart kBrawlGear = {
    .canPick   = Gear_CanPick,
    .start     = Gear_Start,
    .end       = Gear_End,
    .update    = Gear_Update,
    .newScene  = Gear_NewScene,
    .drawHud   = Gear_DrawHud,
    .wantsLink = Gear_WantsLink,
    .drawWorld = Gear_DrawShots,
};
