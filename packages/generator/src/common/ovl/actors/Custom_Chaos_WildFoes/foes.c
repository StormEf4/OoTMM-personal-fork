/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * enemies. Cage Match, Slime Trails, Everyone Is Link, Reinforcements,
 * Time-Bomb Enemies, Vengeful Ghosts, Rolling Enemies and Honorable Duel.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define MAX_FOES        20
#define RING            175.f           /* Cage Match: from its middle to the ropes */
#define RISE            20
#define SLIMES          26              /* Slime Trails: puddles at once, */
#define SLIME_LIFE      (9 * FPS)       /* and how long each stays */
#define SLIME_STEP      38.f
#define LINKS           7               /* Everyone Is Link: copies of him at once */
#define POSES           12              /* ...and the steps of his walk they know */
#define IDLES           16              /* ...and of how he stands: there and back again */
#define JOINTS          24
#define HELP_EVERY      (10 * FPS)      /* Reinforcements */
#define CHUTES          3
#define GHOSTS          4               /* Vengeful Ghosts */
#define GHOST_LIFE      (10 * FPS)
#define DUEL_RING       215.f           /* Honorable Duel */

/* What is known of an enemy: by the actor and its kind (another may take its place in memory) */
typedef struct
{
    Actor*  actor;
    s16     id;
    u8      seen;
    /* Slime Trails */
    Vec3f   last;
    /* Everyone Is Link */
    Vec3f   was;
    u8      step;
    u8      moved;
    /* Time-Bomb Enemies */
    u16     fuse;
    /* Rolling Enemies */
    u8      rolling;            /* Frames left of a roll... */
    u8      aim;                /* ...or of getting ready */
    s16     yaw;
    s16     spin;
    /* Honorable Duel */
    s16     place;
}
WildFoe;

typedef struct
{
    Vec3f   pos;
    u16     life;
    u8      size;
}
WildSlime;

typedef struct
{
    Actor*  actor;
    s16     id;
    u16     life;
    u8      bite;
    Vec3f   pos;
}
WildGhost;

static struct
{
    u16         frames;
    WildFoe     foes[MAX_FOES];
    WildSwaps   swaps;
    /* Cage Match */
    Actor*      rival;
    s16         rivalId;
    Vec3f       ring;
    u8          up;             /* The ropes, 0 to RISE */
    u8          boing[4];       /* Each side's, after someone ran into it */
    /* Slime Trails */
    WildSlime   slime[SLIMES];
    u8          slimeAt;
    /* Everyone Is Link */
    Vec3s       walk[POSES][JOINTS];
    Vec3s       idle[IDLES][JOINTS];
    u8          walkCount;
    u8          idleCount;
    u8          idleOver;       /* He walked on before they had seen it all */
    Actor*      links[LINKS];
    u8          linkCount;
    /* Reinforcements */
    u16         help;
    Actor*      chutes[CHUTES];
    /* Vengeful Ghosts */
    WildGhost   ghosts[GHOSTS];
    /* Honorable Duel */
    Actor*      chosen;
    s16         chosenId;
    Vec3f       duel;
}
sFoe;

static int Foe_On(int effect)
{
    return Pack_Running(effect);
}

static WildFoe* Foe_Info(Actor* a)
{
    WildFoe* f;
    WildFoe* room;

    room = NULL;
    for (int i = 0; i < MAX_FOES; ++i)
    {
        f = &sFoe.foes[i];
        if (f->actor == a && f->id == a->id)
        {
            f->seen = 2;
            return f;
        }
        if (!f->actor && !room)
            room = f;
    }
    if (!room)
        return NULL;
    memset(room, 0, sizeof(*room));
    room->actor = a;
    room->id = a->id;
    room->seen = 2;
    room->last = room->was = a->world.pos;
    room->fuse = 8 * FPS + Pack_Rand(12 * FPS);
    room->aim = FPS / 2 + Pack_Rand(FPS);
    room->place = (s16)Pack_Rand(0x10000);
    return room;
}

/* Those not asked for since the last frame are gone */
static void Foe_Forget(void)
{
    for (int i = 0; i < MAX_FOES; ++i)
    {
        if (sFoe.foes[i].actor && !--sFoe.foes[i].seen)
            sFoe.foes[i].actor = NULL;
    }
}

static int Foe_Is(PlayState* play, Actor* a, s16 id)
{
    return a && Pack_EnemyOk(play, a) && a->id == id && Pack_LiveEnemy(a);
}

/*
 * Cage Match
 */
static void Foe_Cage(PlayState* play, Player* link)
{
    Vec3f* p;
    Vec3f to;
    f32 d;
    f32 x;
    f32 z;
    int side;

    if (!sFoe.rival)
    {
        /* Who it is against: the nearest one, ropes around both */
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        sFoe.rival = Brawl_NearestEnemy(play, &link->actor.world.pos, 900.f);
        if (!sFoe.rival)
            return;
        sFoe.rivalId = sFoe.rival->id;
        d = Pack_DistXZ(&sFoe.rival->world.pos, &link->actor.world.pos);
        sFoe.ring = Pack_Ahead(&link->actor.world.pos, Wild_Yaw(&link->actor.world.pos, &sFoe.rival->world.pos), Wild_Clamp(d * 0.5f, 0.f, RING - 60.f), 0.f);
        if (d > RING * 1.5f)
        {
            /* It is brought in */
            to = Pack_Ahead(&sFoe.ring, Wild_Yaw(&link->actor.world.pos, &sFoe.rival->world.pos), RING - 70.f, 0.f);
            to.y = Pack_FloorAt(play, &to, 60.f);
            if (to.y > sFoe.ring.y - 100.f)
            {
                Pack_Burst(&sFoe.rival->world.pos, PART_SMOKE, 8, 3.f, 0xffffffc0);
                sFoe.rival->world.pos = sFoe.rival->prevPos = to;
                Pack_Burst(&to, PART_SMOKE, 8, 3.f, 0xffffffc0);
            }
        }
        sFoe.up = 0;
        PlaySound(SFX_BELL);
        Brawl_Banner("FIGHT!", 0xffd040ff, 40);
        return;
    }
    if (!Foe_Is(play, sFoe.rival, sFoe.rivalId))
    {
        sFoe.rival = NULL;
        PlaySound(SFX_BELL);
        PlaySound(SFX_ITEM);
        Brawl_Banner("WINNER!", 0x80ff80ff, 50);
        to = link->actor.world.pos;
        to.y += 60.f;
        Pack_Confetti(&to, 40, 7.f);
        Pack_End(CHAOS_CAGE_MATCH);
        return;
    }
    if (sFoe.up < RISE)
        sFoe.up++;
    for (int i = 0; i < 4; ++i)
    {
        if (sFoe.boing[i])
            sFoe.boing[i]--;
    }
    if (!gChaosState.ctrl)
        return;
    /* The ropes give, then throw them back */
    for (int who = 0; who < 2; ++who)
    {
        p = who ? &sFoe.rival->world.pos : &link->actor.world.pos;
        x = p->x - sFoe.ring.x;
        z = p->z - sFoe.ring.z;
        side = fabsf(x) > fabsf(z) ? (x > 0.f ? 1 : 3) : (z > 0.f ? 0 : 2);
        d = (side & 1 ? fabsf(x) : fabsf(z)) - (RING - 16.f);
        if (d <= 0.f)
            continue;
        if (who || d > 60.f)
        {
            p->x = sFoe.ring.x + Wild_Clamp(x, 16.f - RING, RING - 16.f);
            p->z = sFoe.ring.z + Wild_Clamp(z, 16.f - RING, RING - 16.f);
            if (!who)
                link->actor.prevPos = *p;
        }
        else
            ChaosBase_Fling((s16)(side * 0x4000 + 0x8000), 9.f, 6);
        if (!sFoe.boing[side])
        {
            sFoe.boing[side] = 14;
            PlaySound(SFX_BOUND);
        }
    }
}

static void Foe_DrawCage(PlayState* play)
{
    static const u32 kRopes[3] = { 0xe03030ff, 0xf4f4f0ff, 0x3058d0ff };
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f c;
    f32 k;
    f32 give;
    f32 h;
    s16 yaw;

    k = Wild_Clamp((f32)sFoe.up / RISE, 0.02f, 1.f);
    K3_Begin(play, 0);
    for (int i = 0; i < 4; ++i)
    {
        /* This side: its post, and the ropes to the next one's */
        yaw = (s16)(i * 0x4000);
        a = Pack_Ahead(&sFoe.ring, (s16)(yaw - 0x2000), RING * 1.414f, 0.f);
        b = Pack_Ahead(&sFoe.ring, (s16)(yaw + 0x2000), RING * 1.414f, 0.f);
        K3_Frame(&f, &a, 0, (s16)(yaw - 0x2000), 0, 1.f);
        if (Pack_DistXZ(&a, &play->view.eye) > 40.f)
            K3_ModelR(K3M_RING_POST, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, k, 1.f, 0);
        /* Not over the whole picture, where the camera stands between them */
        c = play->view.eye;
        if (c.y < sFoe.ring.y + 80.f && fabsf((c.x - sFoe.ring.x) * Math_SinS(yaw) + (c.z - sFoe.ring.z) * Math_CosS(yaw) - RING) < 36.f)
            continue;
        /* Three ropes, sagging a little, bulging out where they were hit */
        give = sFoe.boing[i] * 2.2f * Math_CosS((s16)(sFoe.boing[i] * 0x2800));
        for (int r = 0; r < 3; ++r)
        {
            h = (16.f + r * 17.f) * k;
            c = Pack_Ahead(&sFoe.ring, yaw, RING + give, h - 2.f);
            a.y = b.y = sFoe.ring.y + h;
            K3_Beam(&a, &c, 2.4f, kRopes[r]);
            K3_Beam(&c, &b, 2.4f, kRopes[r]);
        }
    }
}

/*
 * Slime Trails
 */
static void Foe_Slime(PlayState* play, Player* link)
{
    WildFoe* f;
    WildSlime* s;
    Vec3f pos;
    int in;

    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (f = Foe_Info(a)) == NULL)
            continue;
        if (Pack_DistXZ(&a->world.pos, &f->last) < SLIME_STEP)
            continue;
        f->last = a->world.pos;
        pos = a->world.pos;
        pos.y = Pack_FloorAt(play, &pos, 30.f);
        if (pos.y < a->world.pos.y - 130.f)
            continue;
        s = &sFoe.slime[sFoe.slimeAt];
        sFoe.slimeAt = (sFoe.slimeAt + 1) % SLIMES;
        s->pos = pos;
        s->life = SLIME_LIFE;
        s->size = 8 + Pack_Rand(5);
        if (Pack_Rand(4) == 0)
            PlaySound(NA_SE_EN_AWA_BOUND);
    }
    in = 0;
    for (int i = 0; i < SLIMES; ++i)
    {
        s = &sFoe.slime[i];
        if (!s->life)
            continue;
        s->life--;
        if (Pack_DistXZ(&s->pos, &link->actor.world.pos) < s->size * 2.6f && fabsf(s->pos.y - link->actor.world.pos.y) < 12.f)
            in = 1;
    }
    if (!in || !gChaosState.ctrl || !Pack_Standing(link))
        return;
    if (LINK_SPEED(link) > 1.3f)
        LINK_SPEED(link) = 1.3f;
    Pack_Sign(NULL, SIGN_LIQUID, 26.f, 0, 0x204000ff, 0xa0ff40b0);
    if (sFoe.frames % 11 == 0)
    {
        PlaySound(NA_SE_EV_FROG_JUMP);
        pos = link->actor.world.pos;
        Pack_Burst(&pos, PART_BUBBLE, 3, 1.5f, 0xb0ff50ff);
    }
}

static void Foe_DrawSlime(PlayState* play)
{
    WildSlime* s;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < SLIMES; ++i)
    {
        s = &sFoe.slime[i];
        if (!s->life || Pack_Outside(play, &s->pos, 30.f))
            continue;
        k = s->life < FPS ? (f32)s->life / FPS : 1.f;
        if (SLIME_LIFE - s->life < 6)
            k = (SLIME_LIFE - s->life) / 6.f;
        K3_Frame(&f, &s->pos, 0, (s16)(i * 0x3700), 0, k * s->size * 0.085f);
        K3_Model(K3M_PUDDLE, &f, 0x90f038ff);
    }
}

/*
 * Everyone Is Link: their own drawings go on unseen, and he is drawn in
 * their places, walking as he was seen to walk, or standing as he stood
 */
static void Foe_Links(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    WildFoe* f;
    int n;
    f32 d;
    f32 far;

    n = link->skelAnime.limbCount;
    if (n > JOINTS)
        n = JOINTS;
    if (link->skelAnime.jointTable && Pack_Standing(link) && !link->meleeWeaponState && !link->heldActor)
    {
        if (LINK_SPEED(link) > 3.f)
        {
            if (sFoe.walkCount < POSES && (sFoe.frames & 1))
                memcpy(sFoe.walk[sFoe.walkCount++], link->skelAnime.jointTable, n * sizeof(Vec3s));
        }
        else
        {
            if (sFoe.walkCount < POSES)
                sFoe.walkCount = 0;         /* Only a walk in one piece */
        }
        if (LINK_SPEED(link) >= 0.1f)
            sFoe.idleOver = 1;
        else if (sFoe.idleCount < IDLES)
        {
            if (sFoe.idleOver)
                sFoe.idleCount = 0;
            sFoe.idleOver = 0;
            if (sFoe.frames & 1)
                memcpy(sFoe.idle[sFoe.idleCount++], link->skelAnime.jointTable, n * sizeof(Vec3s));
        }
    }
    /* The nearest of them */
    sFoe.linkCount = 0;
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a)))
                continue;
            f = Foe_Info(a);
            if (f)
            {
                f->moved = Pack_DistXZ(&f->was, &a->world.pos) > 0.6f;
                f->was = a->world.pos;
                if (f->moved)
                    f->step++;
            }
            if (sFoe.linkCount < LINKS)
            {
                sFoe.links[sFoe.linkCount++] = a;
                continue;
            }
            /* In the place of the farthest */
            n = -1;
            far = Pack_DistXZ(&a->world.pos, &link->actor.world.pos);
            for (int i = 0; i < LINKS; ++i)
            {
                d = Pack_DistXZ(&sFoe.links[i]->world.pos, &link->actor.world.pos);
                if (d > far)
                {
                    far = d;
                    n = i;
                }
            }
            if (n >= 0)
                sFoe.links[n] = a;
        }
    }
}

static void Foe_LinkDraw(Actor* actor, PlayState* play)
{
    Wild_DrawHidden(&sFoe.swaps, actor, play);
}

static void Foe_DrawLinks(PlayState* play, Player* link)
{
    WildFoe* f;
    Actor* a;
    Vec3s* joints;
    Vec3f pos;
    f32 floor;
    int turn;
    int n;

    turn = sFoe.idleCount > 1 ? (sFoe.idleCount - 1) * 2 : 1;
    for (int i = 0; i < sFoe.linkCount; ++i)
    {
        a = sFoe.links[i];
        if (!a->update || !a->draw)
            continue;
        f = Foe_Info(a);
        /* Not all of them at the same time */
        n = (sFoe.frames / 2 + i * 7) % turn;
        joints = sFoe.idleCount ? sFoe.idle[n < sFoe.idleCount ? n : turn - n] : NULL;
        if (f && f->moved && sFoe.walkCount == POSES)
            joints = sFoe.walk[(f->step / 2) % POSES];
        pos = a->world.pos;
        floor = Pack_FloorAt(play, &pos, 40.f);
        if (floor > pos.y - 60.f)
            pos.y = floor;
        if (Pack_Outside(play, &pos, 90.f))
            continue;
        Wild_DrawLink(play, &pos, 0, a->shape.rot.y, 0, link->actor.scale.x * 100.f, NULL, 0, joints, NULL, NULL);
    }
}

/*
 * Reinforcements
 */
static void Foe_Help(PlayState* play, Player* link)
{
    Actor* a;
    Actor* model;
    Vec3f pos;
    f32 floor;
    int n;

    for (int i = 0; i < CHUTES; ++i)
    {
        a = sFoe.chutes[i];
        if (!a)
            continue;
        if (!Pack_EnemyOk(play, a) || !Pack_LiveEnemy(a))
        {
            sFoe.chutes[i] = NULL;
            continue;
        }
        /* Down it floats, swinging */
        floor = Pack_FloorAt(play, &a->world.pos, 10.f);
        a->world.pos.y -= 4.f;
        a->world.pos.x += Math_CosS((s16)(sFoe.frames * 0x500 + i * 0x3000)) * 1.6f;
        a->velocity.y = 0.f;
        a->prevPos = a->world.pos;
        Brawl_Hold(a);
        if (a->world.pos.y > floor + 4.f)
            continue;
        a->world.pos.y = floor;
        a->freezeTimer = 0;
        sFoe.chutes[i] = NULL;
        PlaySound(SFX_THUD);
        Pack_Burst(&a->world.pos, PART_SMOKE, 8, 3.f, 0xd8d0c0c0);
    }
    if (!gChaosState.ctrl)
        return;
    if (sFoe.help)
    {
        sFoe.help--;
        return;
    }
    sFoe.help = FPS;                        /* Again soon, if there is none to copy or no place */
    if (Pack_EnemyCount(play) >= 8)
        return;
    model = NULL;
    n = 0;
    EACH_ACTOR(e, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(e) && Wild_CanCopy(e) && Pack_Rand(++n) == 0)
            model = e;
    }
    if (!model || !Pack_Spot(play, &link->actor.world.pos, 120.f, 260.f, &pos))
        return;
    for (int i = 0; i < CHUTES; ++i)
    {
        if (sFoe.chutes[i])
            continue;
        Pack_Rise(play, &pos, 330.f);
        a = Wild_Copy(play, model, &pos, Wild_Yaw(&pos, &link->actor.world.pos));
        if (!a)
            return;
        sFoe.chutes[i] = a;
        sFoe.help = HELP_EVERY;
        PlaySound(NA_SE_EN_BUBLE_WING);
        PlaySound(SFX_FOUND);
        return;
    }
}

static void Foe_DrawChutes(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    Actor* a;

    K3_Begin(play, 0);
    for (int i = 0; i < CHUTES; ++i)
    {
        a = sFoe.chutes[i];
        if (!a || !a->update)
            continue;
        pos = a->world.pos;
        pos.y += Wild_Middle(a) * 1.5f;
        K3_Frame(&f, &pos, 0, a->shape.rot.y, (s16)(Math_SinS((s16)(sFoe.frames * 0x500 + i * 0x3000)) * 0x700), 1.f);
        K3_Model(K3M_PARACHUTE, &f, 0);
    }
}

/*
 * Time-Bomb Enemies
 */
static void Foe_Bombs(PlayState* play, Player* link)
{
    WildFoe* f;
    Vec3f pos;

    if (!gChaosState.ctrl)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (f = Foe_Info(a)) == NULL || !f->fuse)
            continue;
        f->fuse--;
        if (f->fuse && f->fuse <= 5 * FPS && f->fuse % (f->fuse < 2 * FPS ? 5 : FPS) == 0 && Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 700.f)
            PlaySound(SFX_TICK);
        if (f->fuse)
            continue;
        pos = a->world.pos;
        pos.y += Wild_Middle(a);
        Pack_Explode(play, &pos);
        Brawl_Defeat(play, a, ARROW_PLAIN);
    }
    for (int i = 0; i < gPackEv.kills; ++i)
    {
        if (gPackEv.killed[i])
        {
            Pack_FloatText(&gPackEv.killPos[i], "Defused!", 0x80ff80ff, 1);
            PlaySound(SFX_DECIDE);
        }
    }
}

static void Foe_DrawFuses(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    WildFoe* w;

    K3_Begin(play, 0);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (w = Foe_Info(a)) == NULL || !w->fuse || Pack_Outside(play, &a->focus.pos, 30.f))
            continue;
        /* A bomb tied on its head, red and swelling at the end */
        pos = a->focus.pos;
        pos.y += 14.f;
        K3_Frame(&f, &pos, 0, a->shape.rot.y, 0, 0.55f + (w->fuse < 2 * FPS && (w->fuse & 4) ? 0.18f : 0.f));
        K3_Bomb(&f, w->fuse < 2 * FPS && (w->fuse & 4));
    }
}

static void Foe_HudFuses(PlayState* play, Gfx** dl)
{
    WildFoe* w;
    Vec3f pos;
    char buf[8];
    f32 x;
    f32 y;
    f32 d;
    f32 size;

    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (w = Foe_Info(a)) == NULL || !w->fuse)
            continue;
        pos = a->focus.pos;
        pos.y += 26.f;
        if (!Pack_Project(play, &pos, &x, &y, &d) || d > 1500.f)
            continue;
        size = Wild_Clamp(6500.f / d, 9.f, 26.f);
        Pack_Number(buf, w->fuse / FPS + 1);
        /* A bomb beside it, its fuse's spark */
        if (size >= 12.f)
        {
            d = x - Art_TextWidth(buf, size) * 0.5f - size * 0.62f;
            Art_Badge(dl, ART_BOMB, d, y - size * 0.6f, size * 0.62f, 0x4458b0ff);
            Art_Icon(dl, ART_SPARK, d + size * 0.3f, y - size * 1.12f, size * ((gChaosState.ticks & 2) ? 0.4f : 0.28f), 0xffe080ff);
        }
        Art_Text(dl, x - Art_TextWidth(buf, size) * 0.5f, y - size, buf, w->fuse < 5 * FPS ? 0xff4030ff : 0xffe060ff, size, ART_TITLE);
    }
}

/*
 * Vengeful Ghosts: one more of its kind, never let to do anything itself
 * (so nothing it could hit or be hit with is there), carried to him
 */
static Lights1 sGhostLights = gdSPDefLights1(0x40, 0x60, 0x58, 0x80, 0xf0, 0xc8, 0x28, 0x50, 0x28);

static void Foe_GhostOut(WildGhost* g, int gone)
{
    Pack_Burst(&g->pos, PART_SMOKE, 10, 3.f, 0x90ffd0b0);
    if (g->actor && !gone)
        Actor_Kill(g->actor);
    g->actor = NULL;
    g->life = 0;
}

static void Foe_Ghosts(PlayState* play, Player* link)
{
    WildGhost* g;
    Actor* killed;
    Vec3f at;
    f32 d;
    f32 step;

    for (int i = 0; i < gPackEv.kills; ++i)
    {
        killed = gPackEv.killed[i];
        if (!killed || !Wild_CanCopy(killed))
            continue;
        for (int n = 0; n < GHOSTS; ++n)
        {
            g = &sFoe.ghosts[n];
            if (g->life)
                continue;
            g->pos = gPackEv.killPos[i];
            g->actor = Wild_Copy(play, killed, &g->pos, killed->shape.rot.y);
            if (!g->actor)
                break;
            g->id = g->actor->id;
            g->life = GHOST_LIFE;
            g->bite = 0;
            g->actor->colChkInfo.health = 0;            /* No enemy to anyone */
            g->actor->flags &= ~1;                      /* Can't be targeted */
            Pack_FloatText(&g->pos, "BOO!", 0x90ffd0ff, 1);
            PlaySound(NA_SE_EN_PO_LAUGH);
            break;
        }
    }
    for (int n = 0; n < GHOSTS; ++n)
    {
        g = &sFoe.ghosts[n];
        if (!g->life)
            continue;
        if (!Pack_EnemyOk(play, g->actor) || g->actor->id != g->id)
        {
            Foe_GhostOut(g, 1);
            continue;
        }
        g->actor->freezeTimer = 10;
        g->actor->colChkInfo.health = 0;
        if (gChaosState.ctrl)
        {
            g->life--;
            if (g->bite)
                g->bite--;
            at = link->actor.world.pos;
            at.y += 8.f;
            d = Pack_Dist(&g->pos, &at);
            step = g->bite ? -3.f : GHOST_LIFE - g->life < 14 ? 0.f : 4.6f;
            if (d > 1.f)
            {
                g->pos.x += (at.x - g->pos.x) / d * step;
                g->pos.y += (at.y - g->pos.y) / d * step;
                g->pos.z += (at.z - g->pos.z) / d * step;
            }
            else
                g->pos.y += 0.5f;
            if (d < 26.f && !g->bite && link->invincibilityTimer == 0)
            {
                g->bite = FPS;
                Pack_Hurt(play, link, HALF_HEART, 0);
                PlaySound(NA_SE_EN_PO_CRY);
            }
            g->actor->shape.rot.y = Wild_Yaw(&g->pos, &at);
        }
        g->actor->world.pos = g->pos;
        g->actor->world.pos.y += Math_SinS((s16)(sFoe.frames * 0x600 + n * 0x4000)) * 5.f;
        g->actor->prevPos = g->actor->world.pos;
        if (sFoe.frames % 5 == 0)
        {
            at.x = at.z = 0.f;
            at.y = 0.4f;
            Pack_Particle(&g->pos, &at, PART_SMOKE, 14, 0x90ffd060);
        }
        if (!g->life)
            Foe_GhostOut(g, 0);
    }
}

static void Foe_GhostDraw(Actor* actor, PlayState* play)
{
    K3_Tint(play, 0x70, 0xff, 0xc8, 900, &sGhostLights);
    Wild_OwnDraw(&sFoe.swaps, actor, play);
    K3_TintEnd(play);
}

/*
 * Rolling Enemies
 */
static void Foe_Roll(PlayState* play, Player* link)
{
    CollisionPoly* poly;
    WildFoe* f;
    Vec3f from;
    Vec3f to;
    Vec3f hit;
    f32 floor;
    s32 bgId;
    s16 wall;

    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || (f = Foe_Info(a)) == NULL)
            continue;
        if (!gChaosState.ctrl || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 900.f)
            continue;
        Brawl_Hold(a);
        if (!f->rolling)
        {
            /* Curling up, turning to him */
            f->yaw = Wild_Yaw(&a->world.pos, &link->actor.world.pos);
            Math_ScaledStepToS(&a->shape.rot.y, f->yaw, 0xa00);
            f->spin += f->aim < 14 ? 0x1000 : 0;
            if (f->aim)
                f->aim--;
            else
            {
                f->rolling = 2 * FPS + Pack_Rand(FPS);
                PlaySound(NA_SE_EV_STONE_ROLLING);
            }
            continue;
        }
        if (!--f->rolling)
        {
            f->aim = FPS + Pack_Rand(FPS);
            f->spin = 0;
            continue;
        }
        a->shape.rot.y = f->yaw;
        f->spin += 0x1800;
        from = a->world.pos;
        from.y += 18.f;
        to = Pack_Ahead(&from, f->yaw, 30.f, 0.f);
        if (BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, 1, 0, 0, 1, &bgId))
        {
            /* Off the wall it comes back */
            wall = Wild_Way(poly->normal.x, poly->normal.z);
            f->yaw = (s16)(2 * wall - f->yaw + 0x8000);
            if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 500.f)
                PlaySound(SFX_THUD);
            Pack_Burst(&hit, PART_STAR, 4, 3.f, 0xffe080ff);
            continue;
        }
        to = Pack_Ahead(&a->world.pos, f->yaw, 10.5f, 0.f);
        floor = Pack_FloorAt(play, &to, 45.f);
        if (floor < a->world.pos.y - 90.f)
        {
            f->yaw += 0x8000;               /* Not off a ledge */
            continue;
        }
        a->world.pos.x = to.x;
        a->world.pos.z = to.z;
        a->world.pos.y += Wild_Clamp(floor - a->world.pos.y, -9.f, 45.f);
        a->prevPos = a->world.pos;
        if (sFoe.frames % 4 == 0)
            Pack_Particle(&a->world.pos, &(Vec3f){ 0.f, 1.f, 0.f }, PART_SMOKE, 10, 0xc8c0b090);
        if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) < 32.f && fabsf(a->world.pos.y - link->actor.world.pos.y) < 45.f && link->invincibilityTimer == 0)
        {
            if (link->stateFlags1 & P1_SHIELDING)
            {
                PlaySound(NA_SE_IT_SHIELD_BOUND);
                f->yaw += 0x8000;
                continue;
            }
            Pack_Hurt(play, link, HALF_HEART, 0);
            ChaosBase_Fling(f->yaw, 12.f, 8);
            Pack_FloatText(&link->actor.focus.pos, "STRIKE!", 0xffe060ff, 1);
            PlaySound(SFX_THUD);
        }
    }
}

static void Foe_RollDraw(Actor* actor, PlayState* play)
{
    WildFoe* f;
    f32 h;
    f32 s;

    f = Foe_Info(actor);
    s = actor->scale.y > 0.0001f ? actor->scale.y : 0.01f;
    h = Wild_Middle(actor) / s;
    if (f && (f->rolling || f->aim < 14))
    {
        Matrix_Translate(0.f, h * 0.9f, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(f->spin, MTXMODE_APPLY);
        Matrix_Scale(1.05f, 0.72f, 0.92f, MTXMODE_APPLY);
        Matrix_Translate(0.f, -h, 0.f, MTXMODE_APPLY);
    }
    Wild_OwnDraw(&sFoe.swaps, actor, play);
}

/*
 * Honorable Duel
 */
static void Foe_Duel(PlayState* play, Player* link)
{
    WildFoe* f;
    Vec3f to;
    int n;
    int i;

    if (!gChaosState.ctrl)
        return;
    if (!Foe_Is(play, sFoe.chosen, sFoe.chosenId))
    {
        n = sFoe.chosen != NULL;
        sFoe.chosen = Brawl_NearestEnemy(play, &link->actor.world.pos, 1400.f);
        if (!sFoe.chosen)
            return;
        sFoe.chosenId = sFoe.chosen->id;
        sFoe.duel = link->actor.world.pos;
        PlaySound(SFX_BELL);
        Pack_FloatText(&sFoe.chosen->focus.pos, n ? "I'm next!" : "En garde!", 0xffe080ff, 1);
        return;
    }
    /* The ring follows him, slowly */
    if (Pack_DistXZ(&sFoe.duel, &link->actor.world.pos) > 90.f)
    {
        sFoe.duel.x += (link->actor.world.pos.x - sFoe.duel.x) * 0.05f;
        sFoe.duel.z += (link->actor.world.pos.z - sFoe.duel.z) * 0.05f;
    }
    sFoe.duel.y = link->actor.world.pos.y;
    Pack_SignAt(&sFoe.duel, SIGN_WAVE, DUEL_RING, 0xc000, 0x40300010, 0xffe08060);
    i = 0;
    n = Pack_EnemyCount(play) - 1;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || a == sFoe.chosen || !a->draw || (f = Foe_Info(a)) == NULL)
            continue;
        if (Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 1400.f)
            continue;
        /* To its place in the ring, and there it stands and cheers */
        to = Pack_Ahead(&sFoe.duel, (s16)(i * 0x10000 / (n > 0 ? n : 1) + 0x1000), DUEL_RING, 0.f);
        i++;
        if (Pack_DistXZ(&to, &a->world.pos) > 14.f)
            Pack_StepToward(play, a, &to, 6.f);
        Math_ScaledStepToS(&a->shape.rot.y, Wild_Yaw(&a->world.pos, &sFoe.duel), 0x900);
        a->world.rot.y = a->shape.rot.y;
        if (a->freezeTimer < 2)
            a->freezeTimer = 2;
        a->colChkInfo.damage = 0;               /* It isn't its turn */
        a->colChkInfo.damageEffect = 0;
        if (Pack_Rand(5 * FPS) == 0)
            Pack_FloatText(&a->focus.pos, (sFoe.frames & 1) ? "Boo!" : "Get him!", 0xffffffff, 0);
    }
}

/*
 * The hooks
 */
static int Foe_Copyable(PlayState* play)
{
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_CanCopy(a))
            return 1;
    }
    return 0;
}

static int Foe_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CAGE_MATCH:
        return Pack_Standing(GET_PLAYER(play)) && Brawl_NearestEnemy(play, &GET_PLAYER(play)->actor.world.pos, 900.f) != NULL;
    case CHAOS_SLIME_TRAILS:
    case CHAOS_TIME_BOMB_ENEMIES:
    case CHAOS_ROLLING_ENEMIES:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_HONORABLE_DUEL:
        return Pack_EnemyCount(play) > 1;
    case CHAOS_REINFORCEMENTS:
    case CHAOS_VENGEFUL_GHOSTS:
        return Foe_Copyable(play);
    case CHAOS_EVERYONE_IS_LINK:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    }
    return 1;
}

static void Foe_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CAGE_MATCH:
        sFoe.rival = NULL;
        break;
    case CHAOS_SLIME_TRAILS:
        for (int i = 0; i < SLIMES; ++i)
            sFoe.slime[i].life = 0;
        break;
    case CHAOS_EVERYONE_IS_LINK:
        sFoe.walkCount = sFoe.idleCount = sFoe.linkCount = 0;
        break;
    case CHAOS_REINFORCEMENTS:
        sFoe.help = FPS;
        break;
    case CHAOS_TIME_BOMB_ENEMIES:
        for (int i = 0; i < MAX_FOES; ++i)
            sFoe.foes[i].fuse = 8 * FPS + Pack_Rand(12 * FPS);
        break;
    case CHAOS_HONORABLE_DUEL:
        sFoe.chosen = NULL;
        break;
    }
}

static void Foe_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_REINFORCEMENTS:
        /* Those in the air drop */
        for (int i = 0; i < CHUTES; ++i)
        {
            if (sFoe.chutes[i] && Pack_EnemyOk(play, sFoe.chutes[i]))
                sFoe.chutes[i]->freezeTimer = 0;
            sFoe.chutes[i] = NULL;
        }
        break;
    case CHAOS_VENGEFUL_GHOSTS:
        for (int i = 0; i < GHOSTS; ++i)
        {
            if (sFoe.ghosts[i].life)
                Foe_GhostOut(&sFoe.ghosts[i], !Pack_EnemyOk(play, sFoe.ghosts[i].actor));
        }
        break;
    }
}

static void Foe_NewScene(void)
{
    memset(sFoe.foes, 0, sizeof(sFoe.foes));
    memset(sFoe.slime, 0, sizeof(sFoe.slime));
    memset(sFoe.ghosts, 0, sizeof(sFoe.ghosts));
    memset(sFoe.chutes, 0, sizeof(sFoe.chutes));
    sFoe.rival = sFoe.chosen = NULL;
    sFoe.linkCount = 0;
    sFoe.up = 0;
}

static void Foe_Update(PlayState* play, Player* link)
{
    sFoe.frames++;
    sFoe.linkCount = 0;
    Foe_Forget();
    if (Foe_On(CHAOS_CAGE_MATCH))
        Foe_Cage(play, link);
    if (Foe_On(CHAOS_SLIME_TRAILS))
        Foe_Slime(play, link);
    if (Foe_On(CHAOS_EVERYONE_IS_LINK))
        Foe_Links(play, link);
    if (Foe_On(CHAOS_REINFORCEMENTS))
        Foe_Help(play, link);
    if (Foe_On(CHAOS_TIME_BOMB_ENEMIES))
        Foe_Bombs(play, link);
    if (Foe_On(CHAOS_VENGEFUL_GHOSTS))
        Foe_Ghosts(play, link);
    if (Foe_On(CHAOS_ROLLING_ENEMIES))
        Foe_Roll(play, link);
    if (Foe_On(CHAOS_HONORABLE_DUEL))
        Foe_Duel(play, link);
}

static void Foe_PreDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (Foe_On(CHAOS_EVERYONE_IS_LINK) && Wild_CanDrawLink(link) && Wild_Visible(link))
    {
        for (int i = 0; i < sFoe.linkCount; ++i)
            Wild_Swap(&sFoe.swaps, sFoe.links[i], Foe_LinkDraw);
    }
    if (Foe_On(CHAOS_VENGEFUL_GHOSTS))
    {
        for (int i = 0; i < GHOSTS; ++i)
        {
            if (sFoe.ghosts[i].life && Pack_EnemyOk(play, sFoe.ghosts[i].actor))
                Wild_Swap(&sFoe.swaps, sFoe.ghosts[i].actor, Foe_GhostDraw);
        }
    }
    if (Foe_On(CHAOS_ROLLING_ENEMIES))
    {
        EACH_ACTOR(a, play, ACTORCAT_ENEMY)
        {
            if (Pack_LiveEnemy(a))
                Wild_Swap(&sFoe.swaps, a, Foe_RollDraw);
        }
    }
}

static void Foe_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sFoe.swaps);
}

static void Foe_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Foe_On(CHAOS_CAGE_MATCH) && sFoe.rival)
        Foe_DrawCage(play);
    if (Foe_On(CHAOS_SLIME_TRAILS))
        Foe_DrawSlime(play);
    if (Foe_On(CHAOS_REINFORCEMENTS))
        Foe_DrawChutes(play);
    if (Foe_On(CHAOS_TIME_BOMB_ENEMIES))
        Foe_DrawFuses(play);
    if (Foe_On(CHAOS_EVERYONE_IS_LINK) && Wild_Visible(link))
        Foe_DrawLinks(play, link);
}

static void Foe_DrawHud(PlayState* play, Gfx** dl)
{
    if (Foe_On(CHAOS_TIME_BOMB_ENEMIES))
        Foe_HudFuses(play, dl);
}

const ChaosPart kWildFoes = {
    .canPick    = Foe_CanPick,
    .start      = Foe_Start,
    .end        = Foe_End,
    .update     = Foe_Update,
    .newScene   = Foe_NewScene,
    .preDraw    = Foe_PreDraw,
    .postDraw   = Foe_PostDraw,
    .drawWorld  = Foe_DrawWorld,
    .drawHud    = Foe_DrawHud,
};
