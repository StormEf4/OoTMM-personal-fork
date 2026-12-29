/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * from other games. Disappearing Tiles, Piranha Pots, Cloud Rider, Don't
 * Disturb Her, Pong and Fruit Slicer.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include "../Custom_Chaos_Brawl/zany_imp.h"

/* Disappearing Tiles */
#define TILES           7               /* Rows and columns of them around him */
#define TILE_SIZE       1.24f
#define TILE_X          61.f            /* From one to the next */
#define TILE_Z          71.f
#define TILE_SHAKES     FPS
#define TILE_DROPS      9
#define TILE_BACK       (9 * FPS)
#define TILE_FALLS      26              /* He falls through */
/* Piranha Pots */
#define PLANTS          7
#define FIREBALLS       4
#define SNAP_FRAMES     14
#define STEM            46.f
#define CUT_BACK        (7 * FPS)
/* Cloud Rider */
#define SPINIES         4
#define RIDER_UP        98.f
/* Don't Disturb Her */
enum { HER_AWAY, HER_SITS, HER_RISES, HER_RUNS, HER_LEAVES };
#define HER_HITS        3               /* Of his sword */
/* Pong */
enum { PONG_WAIT, PONG_PLAY, PONG_OUT };
#define COURT_LONG      250.f           /* From its middle to a paddle */
#define COURT_WIDE      135.f
#define PADDLE_WIDE     50.f            /* Half of one */
/* Fruit Slicer */
#define FRUITS          5
#define HALVES          8
#define SPLATS          6
enum { FRUIT_MELON, FRUIT_CITRUS, FRUIT_APPLE, FRUIT_BOMB };

typedef struct
{
    s16     x;
    s16     z;
    u8      set;
    u8      there;
    u8      state;          /* 0: whole; frames since he stepped on it; 0xff: gone */
    u8      back;           /* Frames to there again, in halves of ten */
    Vec3f   at;
    s16     pitch;
    s16     roll;
}
LoonyTile;

typedef struct
{
    Actor*  pot;
    s16     id;
    u8      up;             /* Out of its pot: 0 to 20 */
    u8      snap;           /* It bites, counted down */
    u8      spit;
    u8      cut;            /* Its head is off: frames, by the ten */
    u8      wait;
    s16     yaw;
    Vec3f   head;
    Vec3f   to;
}
LoonyPlant;

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     yaw;
    u16     left;           /* 0: none */
    u8      state;          /* A spiny: in the air (0) or on its feet. A fruit: its kind */
}
LoonyThrown;

static struct
{
    u16         frames;
    /* Disappearing Tiles */
    LoonyTile   tile[TILES * TILES];
    LoonyTile*  under;              /* The one he stands on */
    u8          falls;              /* Frames since he fell through */
    Vec3f       fallAt;
    /* Piranha Pots */
    LoonyPlant  plant[PLANTS];
    u8          calm;           /* No plant spits for this long: one at a time, and never while he burns */
    LoonyThrown fire[FIREBALLS];
    /* Cloud Rider */
    Vec3f       cloud;
    s16         cloudYaw;
    u8          cloudOn;
    u8          cloudHurt;
    u16         cloudWait;
    u8          throws;
    ZanyImp     rider;              /* Falling, without his cloud */
    LoonyThrown spiny[SPINIES];
    u8          pricked;
    /* Don't Disturb Her */
    u8          her;
    u8          herHits;
    u8          herHurt;
    u8          claws;
    u16         herTime;
    f32         anger;
    ZanyWalker  she;
    int         pots;
    /* Pong */
    u8          pong;
    u8          pongTime;
    u8          score[2];
    u8          scored;
    Vec3f       court;
    s16         courtYaw;           /* Along it, to the right as we see it */
    f32         ballX;
    f32         ballZ;
    f32         ballVx;
    f32         ballVz;
    f32         paddle[2];
    s16         ballSpin;
    u8          eyeSet;
    WildView    view;
    Vec3f       eye;
    /* Fruit Slicer */
    LoonyThrown fruit[FRUITS];
    LoonyBit    half[HALVES];
    u8          fruitWait;
    u8          sliced;
    struct { u8 x; u8 y; u8 left; u8 r; u32 rgba; } splat[SPLATS];
}
sGames;

static int Games_On(int effect)
{
    return Pack_Running(effect);
}

static int Games_Busy(Player* link)
{
    return sGames.falls || sGames.pong == PONG_PLAY || !Pack_Free(link);
}

/*
 * Disappearing Tiles
 */
static void Games_Tiles(PlayState* play, Player* link)
{
    LoonyTile* t;
    LoonyTile* best;
    f32 near;
    f32 d;
    int cx;
    int cz;
    int x;
    int z;
    int looked;

    cx = Wild_Cell(link->actor.world.pos.x + TILE_X * 0.5f, TILE_X);
    cz = Wild_Cell(link->actor.world.pos.z + TILE_Z * 0.5f, TILE_Z);
    looked = 0;
    best = NULL;
    near = 60.f;
    for (int i = 0; i < TILES * TILES; ++i)
    {
        x = cx + i % TILES - TILES / 2;
        z = cz + i / TILES - TILES / 2;
        t = &sGames.tile[((x % TILES + TILES) % TILES) + TILES * ((z % TILES + TILES) % TILES)];
        if (!t->set || t->x != x || t->z != z)
        {
            if (++looked > 9)
                continue;
            memset(t, 0, sizeof(*t));
            t->set = 1;
            t->x = x;
            t->z = z;
            t->at.x = x * TILE_X;
            t->at.y = link->actor.world.pos.y;
            t->at.z = z * TILE_Z + (x & 1 ? TILE_Z * 0.5f : 0.f);
            t->there = Zany_Lie(play, &t->at, &t->pitch, &t->roll) && fabsf(t->at.y - link->actor.world.pos.y) < 150.f;
        }
        if (!t->there)
            continue;
        if (gChaosState.ctrl && t->state == 0xff)
        {
            if (sGames.frames % 10 == 0 && --t->back == 0)
                t->state = 0;
        }
        else if (gChaosState.ctrl && t->state && ++t->state > TILE_SHAKES + TILE_DROPS)
        {
            t->state = 0xff;
            t->back = TILE_BACK / 10;
        }
        d = Pack_DistXZ(&t->at, &link->actor.world.pos);
        if (d < near)
        {
            near = d;
            best = t;
        }
    }
    if (!gChaosState.ctrl)
        return;
    if (sGames.falls)
    {
        sGames.falls++;
        Zany_Carry(play, link, &sGames.fallAt);
        Wild_Safe(link);
        if (sGames.falls < TILE_FALLS)
            return;
        /* And back in: all of them whole again */
        sGames.falls = 0;
        for (int i = 0; i < TILES * TILES; ++i)
            sGames.tile[i].state = 0;
        Pack_Hurt(play, link, ONE_HEART, 0);
        Zany_Launch(link, 11.f);
        Pack_Burst(&sGames.fallAt, PART_CONFETTI, 12, 7.f, 0xff70c0ff);
        PlaySound(SFX_BOUND);
        return;
    }
    if (!best || !gPackEv.ground || !Pack_Free(link) || fabsf(best->at.y - link->actor.world.pos.y) > 40.f)
        return;
    if (best->state >= TILE_SHAKES + 3)
    {
        sGames.falls = 1;
        sGames.fallAt = link->actor.world.pos;
        Pack_Voice(link, VOICE_FALL);
        Pack_Note(play, "ELIMINATED!", 0xff70c0ff);
        PlaySound(SFX_CANCEL);
        return;
    }
    if (best == sGames.under && best->state)
    {
        if (best->state % 5 == 0)
            Pack_Tone(NA_SE_EV_WOOD_BOUND, best->state / 3);
        return;
    }
    sGames.under = best;
    if (best->state)
        return;
    best->state = 1;
    Pack_Tone(SFX_CURSOR, (best->x + best->z * 2) % 8);
}

static void Games_DrawTiles(PlayState* play)
{
    static const u32 kColors[] = { 0xff78b8ff, 0x60c8f0ff, 0xffd060ff, 0x80e088ff, 0xb890f0ff };
    const LoonyTile* t;
    MtxF f;
    f32 k;
    f32 drop;
    s16 rock;
    u32 rgba;

    K3_Begin(play, 0);
    for (int i = 0; i < TILES * TILES; ++i)
    {
        t = &sGames.tile[i];
        if (!t->set || !t->there || Pack_Outside(play, &t->at, 60.f))
            continue;
        K3_Frame(&f, &t->at, t->pitch, 0, t->roll, TILE_SIZE);
        if (t->state > TILE_SHAKES)
        {
            /* Nothing below: six sides out of three boxes */
            for (int k3 = 0; k3 < 3; ++k3)
                K3_PartR(K3_CUBE, &f, 0.f, k3 * 0.02f, 0.f, 0, (s16)(k3 * 0x2aab), 0, 30.f, 2.f, 52.f, 0x140c28ff);
            for (int k3 = 0; k3 < 3; ++k3)
                K3_PartR(K3_CUBE, &f, 0.f, 0.5f + k3 * 0.02f, 0.f, 0, (s16)(k3 * 0x2aab), 0, 21.f, 2.f, 36.f, 0x04020aff);
        }
        if (t->state == 0xff)
            continue;
        k = 1.f;
        drop = t->state ? 0.f : 1.2f;           /* They give a little under his feet */
        rock = 0;
        rgba = kColors[Wild_Hash(t->x, t->z, 832) % 5];
        if (t->state)
        {
            rock = (s16)(Math_SinS((s16)(t->state * 0x5200)) * 0x240);
            rgba = Art_Shade(rgba, t->state & 4 ? 0.55f : 0.2f);
        }
        if (t->state > TILE_SHAKES)
        {
            k = 1.f - (f32)(t->state - TILE_SHAKES) / (TILE_DROPS + 1);
            drop = 0.6f;
        }
        K3_ModelR(K3M_HEX_TILE, &f, 0.f, 0.8f + drop, 0.f, rock, (s16)((1.f - k) * 0x3000), (s16)(rock / 2), k * 0.97f, 1.f, k * 0.97f, rgba);
    }
}

/*
 * Piranha Pots
 */
static int Games_PlantOk(PlayState* play, const LoonyPlant* p)
{
    return p->pot && Pack_ActorOk(play, p->pot, ACTORCAT_PROP) && p->pot->id == p->id && p->pot->draw && Wild_IsPot(p->pot);
}

static void Games_Spit(PlayState* play, Player* link, const Vec3f* from)
{
    Vec3f to;
    f32 d;

    for (int i = 0; i < FIREBALLS; ++i)
    {
        if (sGames.fire[i].left)
            continue;
        to = link->actor.world.pos;
        to.y += TALL * 0.5f;
        d = Pack_Dist(from, &to) + 1.f;
        sGames.fire[i].pos = *from;
        sGames.fire[i].vel.x = (to.x - from->x) * 7.5f / d;
        sGames.fire[i].vel.y = (to.y - from->y) * 7.5f / d;
        sGames.fire[i].vel.z = (to.z - from->z) * 7.5f / d;
        sGames.fire[i].left = 4 * FPS;
        Zany_SoundAt(play, from, SFX_IGNITE);
        return;
    }
}

static void Games_Plants(PlayState* play, Player* link)
{
    LoonyPlant* p;
    LoonyPlant* spare;
    LoonyThrown* b;
    Vec3f mid;
    Vec3f rest;
    f32 d;
    f32 k;

    if (sGames.frames % 15 == 0)
    {
        EACH_ACTOR(a, play, ACTORCAT_PROP)
        {
            if (!Wild_IsPot(a) || !a->draw || Pack_DistXZ(&a->world.pos, &link->actor.world.pos) > 560.f)
                continue;
            spare = NULL;
            for (p = sGames.plant; p < sGames.plant + PLANTS; ++p)
            {
                if (p->pot == a)
                    break;
                if (!p->pot)
                    spare = p;
            }
            if (p < sGames.plant + PLANTS || !spare)
                continue;
            memset(spare, 0, sizeof(*spare));
            spare->pot = a;
            spare->id = a->id;
            spare->head = a->world.pos;
            spare->spit = 2 * FPS + Pack_Rand(2 * FPS);
        }
    }
    mid = link->actor.world.pos;
    mid.y += TALL * 0.55f;
    if (sGames.calm)
        sGames.calm--;
    for (p = sGames.plant; p < sGames.plant + PLANTS; ++p)
    {
        if (!p->pot)
            continue;
        if (!Games_PlantOk(play, p) || Pack_DistXZ(&p->pot->world.pos, &link->actor.world.pos) > 700.f)
        {
            if (p->up > 5)
                Pack_Burst(&p->head, PART_SMOKE, 8, 4.f, 0xc040a0d0);
            p->pot = NULL;
            continue;
        }
        if (!gChaosState.ctrl)
            continue;
        if (p->cut)
        {
            p->up = 0;
            if (sGames.frames % 10 == 0)
                p->cut--;
            continue;
        }
        if (p->up < 20)
        {
            if (p->up++ == 0)
                Zany_SoundAt(play, &p->pot->world.pos, NA_SE_EV_DIG_UP);
        }
        if (p->wait)
            p->wait--;
        if (p->spit)
            p->spit--;
        d = Pack_DistXZ(&p->pot->world.pos, &link->actor.world.pos);
        Math_ScaledStepToS(&p->yaw, Wild_Yaw(&p->pot->world.pos, &link->actor.world.pos), 0xa00);
        /* Swaying over its pot, drawn back a little before it bites */
        k = p->snap > 9 ? -10.f : 6.f;
        rest = Pack_Ahead(&p->pot->world.pos, p->yaw, k + 5.f * Math_SinS((s16)(sGames.frames * 0x500 + p->pot->world.pos.x)), 14.f + (STEM - 6.f) * p->up / 20.f);
        rest = Pack_Ahead(&rest, (s16)(p->yaw + 0x4000), 8.f * Math_SinS((s16)(sGames.frames * 0x3a0 + p->pot->world.pos.z)), 0.f);
        if (p->snap && p->snap <= 9)
            rest = p->to;
        p->head.x += (rest.x - p->head.x) * (p->snap ? 0.6f : 0.25f);
        p->head.y += (rest.y - p->head.y) * (p->snap ? 0.6f : 0.25f);
        p->head.z += (rest.z - p->head.z) * (p->snap ? 0.6f : 0.25f);
        if (p->up < 20)
            continue;
        if (Zany_Struck(play, link, &p->head, 40.f))
        {
            p->cut = CUT_BACK / 10;
            Brawl_HitMark(play, HITMARK_WHITE, &p->head);
            PlaySound(SFX_STRIKE);
            Pack_Burst(&p->head, PART_CONFETTI, 12, 7.f, 0xd03098ff);
            Pack_Burst(&p->head, PART_SMOKE, 6, 3.f, 0x60a040c0);
            continue;
        }
        if (p->snap)
        {
            if (--p->snap == 9)
            {
                /* As far as its stem lets it */
                p->to = Pack_Ahead(&p->pot->world.pos, p->yaw, d < 78.f ? d : 78.f, TALL * 0.55f);
                Zany_SoundAt(play, &p->head, NA_SE_EN_DODO_J_EAT);
            }
            if (p->snap == 6 && Pack_Dist(&p->head, &mid) < 34.f && !Games_Busy(link))
            {
                Pack_Hurt(play, link, HALF_HEART, 0);
                ChaosBase_Fling(p->yaw, 9.f, 8);
                Pack_Voice(link, VOICE_DAMAGE);
                Pack_Burst(&mid, PART_STAR, 6, 5.f, 0xffe060ff);
            }
            continue;
        }
        if (d < 84.f && !p->wait)
        {
            p->snap = SNAP_FRAMES;
            p->wait = 26;
        }
        else if (d >= 84.f && d < 420.f && !p->spit && !sGames.calm)
        {
            sGames.calm = 2 * FPS;
            Games_Spit(play, link, &p->head);
            p->spit = 3 * FPS + Pack_Rand(3 * FPS);
        }
    }
    for (b = sGames.fire; b < sGames.fire + FIREBALLS; ++b)
    {
        if (!b->left || !gChaosState.ctrl)
            continue;
        b->left--;
        rest = b->pos;
        b->pos.x += b->vel.x;
        b->pos.y += b->vel.y;
        b->pos.z += b->vel.z;
        if (sGames.frames % 3 == 0)
            Pack_Burst(&b->pos, PART_FLAME, 1, 1.f, 0xff8030ff);
        if (Zany_Struck(play, link, &b->pos, 24.f) || ((link->stateFlags1 & P1_SHIELDING) && Pack_Dist(&b->pos, &mid) < 30.f))
        {
            Pack_Burst(&b->pos, PART_FLAME, 6, 4.f, 0xffa040ff);
            PlaySound(SFX_STRIKE);
            b->left = 0;
        }
        else if (Pack_Dist(&b->pos, &mid) < 24.f && !Games_Busy(link))
        {
            Zany_Burn(play, link, QUARTER_HEART);
            sGames.calm = 6 * FPS;
            b->left = 0;
        }
        else if (Pack_Blocked(play, &rest, &b->pos) || b->pos.y < Pack_FloorAt(play, &b->pos, 30.f))
        {
            Pack_Burst(&b->pos, PART_SMOKE, 5, 3.f, 0x504848c0);
            b->left = 0;
        }
    }
}

static void Games_DrawPlants(PlayState* play)
{
    const LoonyPlant* p;
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f foot;
    f32 k;
    f32 size;
    s16 open;
    s16 pitch;

    K3_Begin(play, 0);
    for (p = sGames.plant; p < sGames.plant + PLANTS; ++p)
    {
        if (!p->pot || p->up < 2 || Pack_Outside(play, &p->pot->world.pos, 100.f))
            continue;
        size = p->up / 20.f;
        foot = p->pot->world.pos;
        foot.y += 16.f;
        /* Its stem: up out of the pot, then over to its head */
        a = foot;
        for (int i = 1; i <= 4; ++i)
        {
            k = i / 4.f;
            b.x = foot.x + (p->head.x - foot.x) * k * k;
            b.y = foot.y + (p->head.y - foot.y) * (1.f - (1.f - k) * (1.f - k)) + 10.f * size * Math_SinS((s16)(k * 0x7fff));
            b.z = foot.z + (p->head.z - foot.z) * k * k;
            K3_Beam(&a, &b, 5.f * size, i & 1 ? 0x409838ff : 0x58b848ff);
            a = b;
        }
        K3_Frame(&f, &foot, 0, p->yaw, 0, size);
        for (int s = -1; s <= 1; s += 2)
            K3_ModelR(K3M_DEAD_LEAF, &f, s * 11.f, 7.f + 1.5f * Math_SinS((s16)(sGames.frames * 0x600)), 0.f, 0x1000, (s16)(s * 0x4000), (s16)(s * 0x600), 2.6f, 2.6f, 2.6f, 0x48a840ff);
        /* Its mouth, wide as it goes for him */
        open = (s16)(0x900 + 0x600 * Math_SinS((s16)(sGames.frames * 0x900)));
        if (p->snap > 9)
            open = 0x2600;
        else if (p->snap > 6)
            open = 0x1c00;
        else if (p->snap)
            open = 0x80;
        else if (p->spit < 8)
            open = 0x2000;
        pitch = p->snap && p->snap <= 9 ? 0x800 : -0x500;
        K3_Frame(&f, &p->head, pitch, p->yaw, 0, size * 1.1f);
        K3_ModelR(K3M_PIRANHA_TOP, &f, 0.f, 0.f, -10.f, (s16)-open, 0, 0, 1.f, 1.f, 1.f, 0);
        K3_ModelR(K3M_PIRANHA_JAW, &f, 0.f, 0.f, -10.f, (s16)(open * 0.7f), 0, 0, 1.f, 1.f, 1.f, 0);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < FIREBALLS; ++i)
    {
        if (sGames.fire[i].left)
        {
            K3_Halo(&sGames.fire[i].pos, 70.f, 0xff702090);
            K3_Halo(&sGames.fire[i].pos, 34.f, 0xffe080ff);
        }
    }
}

/*
 * Cloud Rider
 */
static void Games_Spinies(PlayState* play, Player* link)
{
    LoonyThrown* s;
    Vec3f mid;
    Vec3f to;
    f32 floor;

    if (sGames.pricked)
        sGames.pricked--;
    for (s = sGames.spiny; s < sGames.spiny + SPINIES; ++s)
    {
        if (!s->left)
            continue;
        s->left--;
        mid = s->pos;
        mid.y += 9.f;
        if (!s->left || Zany_Struck(play, link, &mid, 32.f))
        {
            Pack_Burst(&mid, PART_SMOKE, 8, 4.f, 0xc0b0e0d0);
            if (s->left)
            {
                PlaySound(SFX_STRIKE);
                Pack_Burst(&mid, PART_CONFETTI, 6, 6.f, 0x7048d0ff);
            }
            s->left = 0;
            continue;
        }
        if (!s->state)
        {
            s->vel.y -= 1.1f;
            s->pos.x += s->vel.x;
            s->pos.y += s->vel.y;
            s->pos.z += s->vel.z;
            floor = Pack_FloorAt(play, &s->pos, 40.f);
            if (s->vel.y < 0.f && s->pos.y <= floor + 1.f)
            {
                s->pos.y = floor;
                s->state = 1;
                s->yaw = Wild_Yaw(&s->pos, &link->actor.world.pos);
                Zany_SoundAt(play, &s->pos, SFX_THUD);
            }
            else if (s->pos.y < link->actor.world.pos.y - 300.f)
                s->left = 0;
        }
        else
        {
            /* On its way, not very fast */
            Math_ScaledStepToS(&s->yaw, Wild_Yaw(&s->pos, &link->actor.world.pos), 0x180);
            to = Pack_Ahead(&s->pos, s->yaw, 1.9f, 0.f);
            to.y = Pack_FloorAt(play, &to, 30.f);
            if (to.y > s->pos.y - 50.f && !Pack_Blocked(play, &s->pos, &to))
                s->pos = to;
        }
        if (sGames.pricked || Games_Busy(link) || Pack_DistXZ(&s->pos, &link->actor.world.pos) > 21.f || link->actor.world.pos.y > s->pos.y + 20.f || s->pos.y > link->actor.world.pos.y + TALL)
            continue;
        sGames.pricked = FPS * 3 / 2;
        Pack_Hurt(play, link, HALF_HEART, 0);
        ChaosBase_Fling(Wild_Yaw(&s->pos, &link->actor.world.pos), 9.f, 7);
        Zany_Launch(link, 6.f);
        Pack_Voice(link, VOICE_DAMAGE);
        Pack_Note(play, "OUCH!", 0xff8060ff);
    }
}

static void Games_Rider(PlayState* play, Player* link)
{
    LoonyThrown* s;
    Vec3f to;
    Vec3f low;
    f32 up;

    if (!gChaosState.ctrl)
        return;
    Games_Spinies(play, link);
    if (sGames.rider.on)
    {
        if (Imp_Fall(&sGames.rider))
        {
            Zany_SoundAt(play, &sGames.rider.w.pos, SFX_THUD);
            Pack_Burst(&sGames.rider.w.pos, PART_SMOKE, 8, 5.f, 0xc8b898d0);
        }
        /* And off he runs, on foot */
        to = Pack_Ahead(&sGames.rider.w.pos, Wild_Yaw(&link->actor.world.pos, &sGames.rider.w.pos), 100.f, 0.f);
        if (sGames.rider.up <= 0.f)
            Zany_Walk(play, &sGames.rider.w, &to, 6.f, 0x1000);
        if (sGames.cloudWait < 8 * FPS)
            Imp_Out(&sGames.rider);
    }
    if (!sGames.cloudOn)
    {
        if (sGames.cloudWait)
            sGames.cloudWait--;
        else
        {
            sGames.cloudOn = 1;
            sGames.throws = 3 * FPS;
            sGames.cloud = Pack_Ahead(&link->actor.world.pos, (s16)(Wild_Yaw(&play->view.eye, &link->actor.world.pos) + 0x1800), 260.f, 330.f);
            Pack_Tone(SFX_LAUGH, 8);
        }
        return;
    }
    /* Here and there over him */
    up = RIDER_UP;
    to = link->actor.world.pos;
    low = to;
    low.y += 30.f;
    to.x += 96.f * Math_SinS((s16)(sGames.frames * 0x160)) * Math_CosS(Pack_CamYaw(play));
    to.z += -96.f * Math_SinS((s16)(sGames.frames * 0x160)) * Math_SinS(Pack_CamYaw(play));
    to = Pack_Ahead(&to, Pack_CamYaw(play), 128.f, up + 10.f * Math_SinS((s16)(sGames.frames * 0x400)));
    if (Pack_Blocked(play, &low, &to))
        to = Pack_Ahead(&link->actor.world.pos, 0, 0.f, 96.f);
    sGames.cloud.x += (to.x - sGames.cloud.x) * 0.07f;
    sGames.cloud.y += (to.y - sGames.cloud.y) * 0.09f;
    sGames.cloud.z += (to.z - sGames.cloud.z) * 0.07f;
    Math_ScaledStepToS(&sGames.cloudYaw, Wild_Yaw(&sGames.cloud, &play->view.eye), 0x600);
    low = sGames.cloud;
    low.y += 24.f;
    if (Zany_Struck(play, link, &sGames.cloud, 40.f) || Zany_Struck(play, link, &low, 40.f))
    {
        Brawl_HitMark(play, HITMARK_WHITE, &low);
        PlaySound(SFX_STRIKE);
        Pack_Burst(&sGames.cloud, PART_SMOKE, 24, 7.f, 0xffffffe0);
        Pack_FloatText(&low, "WAAAH!", 0xffe070ff, 1);
        to = sGames.cloud;
        to.y = Pack_FloorAt(play, &to, 30.f);
        if (to.y > sGames.cloud.y - 400.f)
        {
            Imp_Set(&sGames.rider, &to, sGames.cloudYaw, 1.f, 1);
            sGames.rider.color = 0xe8b040ff;
            sGames.rider.up = sGames.cloud.y - to.y;
            sGames.rider.rise = 3.f;
        }
        sGames.cloudOn = 0;
        sGames.cloudWait = 12 * FPS;
        return;
    }
    if (sGames.throws)
        sGames.throws--;
    if (sGames.throws || Pack_DistXZ(&sGames.cloud, &link->actor.world.pos) > 170.f)
        return;
    for (s = sGames.spiny; s < sGames.spiny + SPINIES; ++s)
    {
        if (s->left)
            continue;
        s->pos = sGames.cloud;
        s->pos.y += 16.f;
        s->vel.x = (link->actor.world.pos.x - s->pos.x) / 22.f;
        s->vel.z = (link->actor.world.pos.z - s->pos.z) / 22.f;
        s->vel.y = 5.f;
        s->state = 0;
        s->left = 11 * FPS;
        break;
    }
    sGames.throws = FPS * 5 / 2 + Pack_Rand(FPS);
    PlaySound(SFX_SWING);
}

static void Games_DrawRider(PlayState* play)
{
    const LoonyThrown* s;
    MtxF f;
    Vec3f pos;
    int raise;

    K3_Begin(play, 0);
    for (s = sGames.spiny; s < sGames.spiny + SPINIES; ++s)
    {
        if (!s->left)
            continue;
        pos = s->pos;
        if (s->state)
            K3_Frame(&f, &pos, 0, s->yaw, (s16)(Math_SinS((s16)(sGames.frames * 0x1800)) * 0x300), 1.2f);
        else
            K3_Frame(&f, &pos, (s16)(s->left * 0x1800), (s16)(s->left * 0x900), 0, 1.1f);
        K3_Model(K3M_SPINY, &f, 0);
    }
    if (sGames.rider.on)
        Imp_Draw(play, &sGames.rider);
    if (!sGames.cloudOn || Pack_Outside(play, &sGames.cloud, 130.f))
        return;
    K3_Frame(&f, &sGames.cloud, 0, sGames.cloudYaw, (s16)(Math_SinS((s16)(sGames.frames * 0x380)) * 0x300), 1.f);
    K3_Model(K3M_THUNDERCLOUD, &f, 0xffffffff);
    /* It smiles */
    for (int side = -1; side <= 1; side += 2)
    {
        K3_Part(K3_BALL, &f, side * 9.f, 3.f, 20.5f, 5.f, 10.f, 5.f, 0x181828ff);
        K3_Part(K3_BALL, &f, side * 9.f + 1.f, 5.4f, 23.f, 1.8f, 2.6f, 1.4f, 0xffffffff);
        K3_Part(K3_BALL, &f, side * 18.f, -3.f, 18.f, 8.f, 5.f, 4.f, 0xff98a8ff);
    }
    for (int i = -3; i <= 3; ++i)
        K3_Part(K3_BALL, &f, i * 2.4f, -5.f + i * i * 0.45f, 23.f - i * i * 0.25f, 3.2f, 2.8f, 2.8f, 0x181828ff);
    /* Him in it, to his waist: a spiny over his head before he throws it */
    raise = sGames.throws < 22;
    K3_ModelR(K3M_IMP_BODY, &f, 0.f, 5.f, -4.f, raise ? -0x500 : 0, 0, 0, 1.05f, 1.05f, 1.05f, 0xe8b040ff);
    for (int side = -1; side <= 1; side += 2)
        K3_ModelR(K3M_IMP_ARM, &f, side * 6.f, 24.f, -4.f, raise ? (s16)-0x7800 : (s16)(-0x2000 + Math_SinS((s16)(sGames.frames * 0x500)) * 0x600), 0, (s16)(side * 0x500), 1.05f, 1.05f, 1.05f, 0xe8b040ff);
    if (raise)
        K3_ModelR(K3M_SPINY, &f, 0.f, 42.f, -4.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
}

/*
 * Don't Disturb Her
 */
static void Games_Her(PlayState* play, Player* link)
{
    Vec3f mid;
    Vec3f to;
    f32 d;
    f32 add;
    int pots;

    if (!gChaosState.ctrl)
        return;
    pots = Pack_PotsBroken();
    sGames.herTime++;
    if (sGames.herHurt)
        sGames.herHurt--;
    if (sGames.claws)
        sGames.claws--;
    mid = sGames.she.pos;
    mid.y += 26.f;
    d = Pack_DistXZ(&sGames.she.pos, &link->actor.world.pos);
    if (sGames.her != HER_AWAY && d > 900.f)
    {
        sGames.her = HER_AWAY;
        sGames.herTime = 0;
    }
    switch (sGames.her)
    {
    case HER_AWAY:
        if (sGames.herTime < 3 * FPS || !gPackEv.ground)
            break;
        /* Not right before his nose */
        if (!Zany_SpotSeen(play, 150.f, 260.f, &to))
            break;
        memset(&sGames.she, 0, sizeof(sGames.she));
        sGames.she.pos = to;
        sGames.she.yaw = (s16)Pack_Rand(0x10000);
        sGames.her = HER_SITS;
        sGames.herTime = sGames.herHits = 0;
        sGames.anger = 0.f;
        break;
    case HER_SITS:
        if (sGames.herTime % 58 == 5)
        {
            /* Sobbing, louder the nearer */
            Pack_Tone(sGames.anger > 0.5f ? NA_SE_EN_REDEAD_CRY : NA_SE_EN_PO_CRY, sGames.anger > 0.5f ? 5 : 9);
            to = mid;
            to.y += 14.f;
            Pack_FloatText(&to, sGames.anger > 0.6f ? "GRRRR..." : sGames.herTime % 116 < 58 ? "Sob..." : "Sniff...", sGames.anger > 0.6f ? 0xff5040ff : 0xc0d0f0ff, 0);
        }
        if (sGames.frames % 7 == 0)
            Pack_Burst(&mid, PART_DROP, 1, 1.5f, 0xa0d0ffff);
        add = -0.004f;
        if (d < 190.f)
            add = 0.004f;
        if (d < 110.f)
            add = 0.02f;
        if (LINK_SPEED(link) > 5.f && d < 380.f)
            add += 0.006f;
        if (gPackEv.swung || gPackEv.used)
            add += 0.22f;
        if (gPackEv.rolled || gPackEv.landed)
            add += 0.12f;
        if (gPackEv.kills || pots != sGames.pots)
            add += 0.5f;
        if (gPackEv.hammer)
            add += 1.f;
        /* Bangs, and what lights up the place */
        EACH_ACTOR(a, play, ACTORCAT_EXPLOSIVE)
        {
            if (Pack_DistXZ(&a->world.pos, &sGames.she.pos) < 420.f)
                add += 0.03f;
        }
        if (Zany_Struck(play, link, &mid, 46.f))
            add += 2.f;
        sGames.anger = Wild_Clamp(sGames.anger + add, 0.f, 1.f);
        if (sGames.anger < 1.f)
            break;
        sGames.her = HER_RISES;
        sGames.herTime = 0;
        PlaySound(NA_SE_EN_REDEAD_CRY);
        Pack_Tone(NA_SE_EN_PO_BIG_CRY, 10);
        Pack_Quake(play, 4, 16);
        break;
    case HER_RISES:
        sGames.she.speed = 0.f;
        sGames.she.yaw = Wild_Yaw(&sGames.she.pos, &link->actor.world.pos);
        if (sGames.herTime < 18)
            break;
        sGames.her = HER_RUNS;
        sGames.herTime = 0;
        Brawl_Banner("YOU STARTLED HER!", 0xff4030ff, 40);
        break;
    case HER_RUNS:
        if (sGames.herTime % 24 == 4)
            Pack_Tone(NA_SE_EN_PO_BIG_CRY, 11);
        Zany_Walk(play, &sGames.she, &link->actor.world.pos, d < 26.f ? 0.f : 9.2f, 0x1800);
        if (!sGames.herHurt && Zany_Struck(play, link, &mid, 50.f))
        {
            sGames.herHurt = 12;
            PlaySound(SFX_STRIKE);
            Brawl_HitMark(play, HITMARK_WHITE, &mid);
            if (++sGames.herHits >= HER_HITS)
                sGames.herTime = 20 * FPS;
        }
        if (d < 34.f && !sGames.claws && !sGames.herHurt && !Games_Busy(link) && fabsf(link->actor.world.pos.y - sGames.she.pos.y) < 50.f)
        {
            sGames.claws = 16;
            Pack_Hurt(play, link, ONE_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 8, 6.f, 0xc02020ff);
            PlaySound(NA_SE_EN_WOLFOS_ATTACK);
            Pack_Trip(play, link);
            /* Three times, and she has had enough of him */
            sGames.herHits += 0x10;
        }
        if (sGames.herTime < 14 * FPS && sGames.herHits < 0x30)
            break;
        sGames.her = HER_LEAVES;
        sGames.herTime = 0;
        break;
    case HER_LEAVES:
        to = Pack_Ahead(&sGames.she.pos, Wild_Yaw(&link->actor.world.pos, &sGames.she.pos), 120.f, 0.f);
        Zany_Walk(play, &sGames.she, &to, 9.f, 0x1800);
        if (sGames.herTime < 2 * FPS)
            break;
        Pack_Burst(&mid, PART_SMOKE, 14, 5.f, 0x404858d0);
        sGames.her = HER_AWAY;
        sGames.herTime = 0;
        break;
    }
    sGames.pots = pots;
}

static void Games_DrawHer(PlayState* play)
{
    static const u32 kSkin = 0xc8d0c8ff;
    MtxF f;
    Vec3f pos;
    f32 size;
    f32 k;
    s16 s;
    s16 arms;

    if (sGames.her == HER_AWAY || Pack_Outside(play, &sGames.she.pos, 100.f))
        return;
    size = GROWN ? 1.35f : 1.1f;
    pos = sGames.she.pos;
    K3_Begin(play, 0);
    if (sGames.her == HER_SITS)
    {
        /* Her shoulders shake */
        K3_Frame(&f, &pos, (s16)(0x200 + Math_SinS((s16)(sGames.frames * 0x1200)) * (0x60 + sGames.anger * 0x200)), sGames.she.yaw, (s16)(Math_SinS((s16)(sGames.frames * 0x300)) * 0x100), size);
        K3_Model(K3M_WEEPER, &f, 0);
    }
    else
    {
        k = sGames.her == HER_RISES ? Wild_Clamp(sGames.herTime / 14.f, 0.f, 1.f) : 1.f;
        s = sGames.her == HER_RISES ? 0 : (s16)(Math_SinS(sGames.she.step) * 0x3000);
        pos.y += 5.f * fabsf(Math_CosS(sGames.she.step)) - 14.f * (1.f - k);
        K3_Frame(&f, &pos, sGames.her == HER_RISES ? (s16)(-0x900 * k) : 0x900, sGames.she.yaw, (s16)(s / 8), size);
        K3_Model(K3M_WEEPER_UP, &f, 0);
        arms = sGames.her == HER_RISES ? (s16)(-0x7000 * k) : sGames.claws > 8 ? -0x3000 : -0x5800;
        for (int side = -1; side <= 1; side += 2)
        {
            K3_ModelR(K3M_FOLK_LEG, &f, side * 3.4f, 17.f, 0.f, (s16)(side * s), 0, 0, 0.7f, 1.f, 0.8f, kSkin);
            K3_ModelR(K3M_WEEPER_ARM, &f, side * 6.4f, 36.f, 0.f, (s16)(arms - side * s / 3), 0, (s16)(side * 0x500), (f32)side, 1.f, 1.f, 0);
        }
    }
    if (sGames.her == HER_SITS && sGames.anger < 0.35f)
        return;
    /* Red light around her as it gets dangerous */
    pos.y += 24.f * size;
    K3_Begin(play, 1);
    K3_LowHalo(&pos, 130.f * size, 0xff201000 | (u32)(sGames.her == HER_SITS ? sGames.anger * 120.f : 130.f));
}

/*
 * Pong
 */
static Vec3f Games_CourtAt(f32 x, f32 z)
{
    Vec3f p;

    p = Pack_Ahead(&sGames.court, sGames.courtYaw, x, 0.f);
    return Pack_Ahead(&p, (s16)(sGames.courtYaw + 0x4000), z, 0.f);
}

static void Games_Serve(Player* link)
{
    sGames.pong = PONG_PLAY;
    sGames.pongTime = 0;
    sGames.ballX = sGames.ballZ = 0.f;
    sGames.ballVx = sGames.scored ? -8.f : 8.f;
    sGames.ballVz = Pack_RandF(2.f, 4.f) * (Pack_Rand(2) ? 1.f : -1.f);
    Pack_Tone(SFX_CURSOR, 5);
}

static void Games_Pong(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Vec3f from;
    f32 y;
    f32 reach;
    int side;

    if (!gChaosState.ctrl)
        return;
    if (sGames.pong != PONG_PLAY)
    {
        if (++sGames.pongTime < FPS * 3 / 2 || !Pack_Standing(link) || sGames.falls)
            return;
        /* The court is where he is */
        sGames.court = link->actor.world.pos;
        sGames.courtYaw = (s16)(Pack_CamYaw(play) - 0x4000);
        sGames.paddle[0] = sGames.paddle[1] = 0.f;
        Games_Serve(link);
        return;
    }
    input = Wild_Input(play);
    /* A bit of spin is all he can give himself */
    y = Brawl_StickAmount(input);
    if (y > 10.f)
        sGames.ballVz += 0.35f * Math_SinS((s16)(Brawl_StickYaw(play, input) - sGames.courtYaw));
    sGames.ballVz = Wild_Clamp(sGames.ballVz, -8.f, 8.f);
    sGames.ballX += sGames.ballVx;
    sGames.ballZ += sGames.ballVz;
    sGames.ballSpin += (s16)(fabsf(sGames.ballVx) * 0x230);
    if (fabsf(sGames.ballZ) > COURT_WIDE && sGames.ballZ * sGames.ballVz > 0.f)
    {
        sGames.ballVz = -sGames.ballVz;
        Pack_Tone(SFX_CURSOR, -5);
    }
    /* The one he goes to goes after him, not quite fast enough every time */
    side = sGames.ballVx > 0.f;
    reach = 3.4f + fabsf(sGames.ballVx) * 0.12f;
    sGames.paddle[side] += Wild_Clamp(sGames.ballZ - sGames.paddle[side], -reach, reach);
    sGames.paddle[!side] *= 0.96f;
    if (fabsf(sGames.ballX) > COURT_LONG - 16.f && sGames.ballX * sGames.ballVx > 0.f)
    {
        if (fabsf(sGames.ballZ - sGames.paddle[side]) < PADDLE_WIDE + 10.f && fabsf(sGames.ballX) < COURT_LONG + 10.f)
        {
            sGames.ballVx *= fabsf(sGames.ballVx) < 16.f ? -1.12f : -1.f;
            sGames.ballVz = (sGames.ballZ - sGames.paddle[side]) * 0.16f + Pack_RandF(0.f, 3.f) - 1.5f;
            Pack_Tone(SFX_CURSOR, 7);
            PlaySound(SFX_BOUND);
            Pack_Voice(link, VOICE_DAMAGE);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 5, 6.f, 0xffffffff);
        }
        else if (fabsf(sGames.ballX) > COURT_LONG + 60.f)
        {
            sGames.scored = side;
            if (sGames.score[!side] < 99)
                sGames.score[!side]++;
            sGames.pong = PONG_OUT;
            sGames.pongTime = 0;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Trip(play, link);
            Pack_Note(play, "OUT!", 0xffffffff);
            PlaySound(SFX_CANCEL);
            return;
        }
    }
    to = Games_CourtAt(sGames.ballX, sGames.ballZ);
    to.y = link->actor.world.pos.y;
    y = Pack_FloorAt(play, &to, 60.f);
    from = link->actor.world.pos;
    from.y += 22.f;
    to.y = y + 22.f;
    if (y < link->actor.world.pos.y - 90.f || Pack_Blocked(play, &from, &to))
    {
        /* A wall, or a drop: off that too */
        sGames.ballX -= sGames.ballVx;
        sGames.ballZ -= sGames.ballVz;
        sGames.ballVx = -sGames.ballVx;
        sGames.ballVz = -sGames.ballVz + Pack_RandF(0.f, 4.f) - 2.f;
        Pack_Tone(SFX_CURSOR, -5);
        return;
    }
    to.y = y;
    Zany_Carry(play, link, &to);
    Brawl_Turn(link, (s16)(sGames.courtYaw + (sGames.ballVx > 0.f ? 0 : 0x8000)));
}

static void Games_DrawPong(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f a;
    Vec3f b;
    f32 x;

    if (sGames.pong == PONG_WAIT)
        return;
    K3_Begin(play, 0);
    for (int side = 0; side < 2; ++side)
    {
        a = Games_CourtAt((side ? 1.f : -1.f) * (COURT_LONG + 12.f), sGames.paddle[side]);
        a.y = Pack_FloorAt(play, &a, 90.f);
        if (a.y < sGames.court.y - 200.f)
            a.y = sGames.court.y;
        K3_Frame(&f, &a, 0, (s16)(sGames.courtYaw + 0x4000), 0, 1.f);
        K3_Part(K3_CUBE, &f, 0.f, 34.f, 0.f, PADDLE_WIDE * 2.f, 68.f, 20.f, 0xf4f6ffff);
        K3_Part(K3_CUBE, &f, 0.f, 34.f, 0.f, PADDLE_WIDE * 2.f + 5.f, 10.f, 23.f, side ? 0xff5060ff : 0x4080ffff);
    }
    /* The lines of the court, the net a dotted one */
    K3_Begin(play, 1);
    K3_Glow(1);
    for (int i = -4; i < 4; ++i)
    {
        x = i * COURT_LONG / 4.f;
        for (int side = -1; side <= 1; side += 2)
        {
            a = Games_CourtAt(x, side * (COURT_WIDE + 16.f));
            b = Games_CourtAt(x + COURT_LONG / 4.f, side * (COURT_WIDE + 16.f));
            a.y = Pack_FloorAt(play, &a, 60.f) + 2.f;
            b.y = Pack_FloorAt(play, &b, 60.f) + 2.f;
            if (fabsf(a.y - b.y) < 60.f)
                K3_Beam(&a, &b, 4.f, 0xffffffc0);
        }
        a = Games_CourtAt(0.f, i * 34.f + 4.f);
        b = Games_CourtAt(0.f, i * 34.f + 24.f);
        a.y = Pack_FloorAt(play, &a, 60.f) + 2.f;
        b.y = Pack_FloorAt(play, &b, 60.f) + 2.f;
        if (fabsf(a.y - b.y) < 40.f)
            K3_Beam(&a, &b, 5.f, 0xffffffc0);
    }
    K3_Glow(0);
}

/*
 * Fruit Slicer
 */
static const u32 kJuice[] = { 0xf04058ff, 0xffa828ff, 0xf8eca8ff, 0x302838ff };

static void Games_Splat(int kind)
{
    for (int i = 0; i < SPLATS; ++i)
    {
        sGames.splat[i].x = 40 + Pack_Rand(200);
        sGames.splat[i].y = 50 + Pack_Rand(140);
        sGames.splat[i].r = 14 + Pack_Rand(22);
        sGames.splat[i].left = 50 + Pack_Rand(24);
        sGames.splat[i].rgba = kJuice[kind];
    }
}

static void Games_Fruit(PlayState* play, Player* link)
{
    LoonyThrown* t;
    Vec3f mid;
    Vec3f to;
    f32 near;
    s16 yaw;

    Loony_Bits(play, sGames.half, HALVES, 0.4f);
    for (int i = 0; i < SPLATS; ++i)
    {
        if (sGames.splat[i].left)
            sGames.splat[i].left--;
    }
    if (!gChaosState.ctrl)
        return;
    mid = link->actor.world.pos;
    mid.y += TALL * 0.55f;
    if (sGames.fruitWait)
        sGames.fruitWait--;
    else
    {
        for (t = sGames.fruit; t < sGames.fruit + FRUITS; ++t)
        {
            if (t->left)
                continue;
            /* From before him more often than from behind */
            yaw = (s16)(Pack_CamYaw(play) + (Pack_Rand(3) ? Pack_Rand(0x8000) - 0x4000 : Pack_Rand(0x10000)));
            t->state = Pack_Rand(4);
            t->pos = Pack_Ahead(&mid, yaw, 330.f, 30.f);
            to = mid;
            if (t->state == FRUIT_BOMB)
                to = Pack_Ahead(&mid, (s16)(yaw + 0x4000), Pack_Rand(2) ? 46.f : -46.f, 0.f);
            else if (LINK_SPEED(link) > 3.f)
                to = Pack_Ahead(&mid, link->actor.world.rot.y, LINK_SPEED(link) * 18.f, 0.f);
            t->vel.x = (to.x - t->pos.x) / 40.f;
            t->vel.y = (to.y - t->pos.y) / 40.f + 0.5f * 0.5f * 40.f;
            t->vel.z = (to.z - t->pos.z) / 40.f;
            t->yaw = yaw;
            t->left = 46;
            Pack_Tone(SFX_SWING, t->state == FRUIT_BOMB ? -7 : 4);
            break;
        }
        sGames.fruitWait = 18 + Pack_Rand(14);
    }
    for (t = sGames.fruit; t < sGames.fruit + FRUITS; ++t)
    {
        if (!t->left)
            continue;
        t->left--;
        t->vel.y -= 0.5f;
        t->pos.x += t->vel.x;
        t->pos.y += t->vel.y;
        t->pos.z += t->vel.z;
        if (t->state == FRUIT_BOMB && sGames.frames % 3 == 0)
            Pack_Burst(&t->pos, PART_FLAME, 1, 1.f, 0xffc040ff);
        if (Zany_Struck(play, link, &t->pos, 62.f))
        {
            t->left = 0;
            if (t->state == FRUIT_BOMB)
            {
                Pack_Blast(play, &t->pos);
                Pack_Hurt(play, link, ONE_HEART, 0);
                ChaosBase_Fling(Wild_Yaw(&t->pos, &link->actor.world.pos), 14.f, 10);
                Zany_Launch(link, 9.f);
                ChaosBase_Flash(8);
                Pack_Voice(link, VOICE_FALL);
                sGames.sliced = 0;
                continue;
            }
            yaw = (s16)(link->actor.shape.rot.y + 0x4000);
            Loony_Toss(sGames.half, HALVES, &t->pos, yaw, 0x800, 5.f, 8.f, t->state);
            Loony_Toss(sGames.half, HALVES, &t->pos, (s16)(yaw + 0x8000), 0x800, 5.f, 8.f, t->state);
            Pack_Burst(&t->pos, PART_DROP, 16, 9.f, kJuice[t->state]);
            PlaySound(SFX_STRIKE);
            Pack_Tone(NA_SE_EV_WATERDROP, sGames.sliced % 12);
            sGames.sliced++;
            if (sGames.sliced % 5 == 0)
            {
                Pack_FloatText(&t->pos, "COMBO!", 0xffe060ff, 1);
                Pack_Heal(QUARTER_HEART);
            }
            continue;
        }
        near = t->state == FRUIT_BOMB ? 0.f : 40.f;
        if (Pack_Dist(&t->pos, &mid) < near && !Games_Busy(link))
        {
            t->left = 0;
            sGames.sliced = 0;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Trip(play, link);
            Pack_Burst(&t->pos, PART_DROP, 20, 9.f, kJuice[t->state]);
            Games_Splat(t->state);
            PlaySound(NA_SE_PL_BODY_HIT);
            PlaySound(NA_SE_EV_DIVE_INTO_WATER);
            Pack_Note(play, "SPLAT!", kJuice[t->state]);
            continue;
        }
        if (t->left)
            continue;
        Pack_Burst(&t->pos, t->state == FRUIT_BOMB ? PART_SMOKE : PART_DROP, 10, 5.f, kJuice[t->state]);
        Zany_SoundAt(play, &t->pos, SFX_THUD);
    }
}

static void Games_DrawFruit(PlayState* play)
{
    static const u16 kHalves[] = { K3M_MELON_HALF, K3M_CITRUS_HALF, K3M_APPLE_HALF };
    const LoonyThrown* t;
    const LoonyBit* b;
    MtxF f;
    f32 size;

    K3_Begin(play, 0);
    size = GROWN ? 1.9f : 1.6f;
    for (t = sGames.fruit; t < sGames.fruit + FRUITS; ++t)
    {
        if (!t->left || Pack_Outside(play, &t->pos, 60.f))
            continue;
        K3_Frame(&f, &t->pos, (s16)(t->left * 0x600), t->yaw, (s16)(t->left * 0x340), t->state == FRUIT_BOMB ? size * 1.5f : size);
        if (t->state == FRUIT_BOMB)
        {
            K3_Bomb(&f, t->left & 4);
            continue;
        }
        K3_Model(kHalves[t->state], &f, 0);
        K3_ModelR(kHalves[t->state], &f, 0.f, 0.f, 0.f, 0, (s16)0x8000, 0, 1.f, 1.f, 1.f, 0);
    }
    for (b = sGames.half; b < sGames.half + HALVES; ++b)
    {
        if (!b->left || Pack_Outside(play, &b->pos, 60.f))
            continue;
        /* On its back once it lies still */
        K3_Frame(&f, &b->pos, b->vel.y ? (s16)(b->left * 0x700) : (s16)-0x4000, b->yaw, 0, b->left < 10 ? size * b->left / 10.f : size);
        K3_Model(kHalves[b->kind], &f, 0);
    }
    K3_Begin(play, 1);
    for (t = sGames.fruit; t < sGames.fruit + FRUITS; ++t)
    {
        Vec3f at = t->pos;

        if (!t->left)
            continue;
        at.y = Pack_FloorAt(play, &at, 20.f);
        Zany_Shadow(&at, 50.f, 130);
    }
}

static void Games_DrawSplats(Gfx** dl)
{
    s16 a;
    f32 far;
    f32 age;
    f32 k;
    f32 x;
    f32 y;
    f32 r;
    u32 rgba;

    for (int i = 0; i < SPLATS; ++i)
    {
        if (!sGames.splat[i].left)
            continue;
        /* Running down the picture */
        age = 74 - sGames.splat[i].left;
        k = sGames.splat[i].left > 24 ? 1.f : sGames.splat[i].left / 24.f;
        rgba = (sGames.splat[i].rgba & 0xffffff00) | (u32)(k * 250.f);
        x = sGames.splat[i].x;
        y = sGames.splat[i].y + age * 0.22f;
        r = sGames.splat[i].r;
        /* Its edge in lobes, darker around them, drops thrown off it, runs that end in a drop, lighter pulp, pips, a shine */
        for (int n = 0; n < 18; ++n)
        {
            u32 c = n < 9 ? Art_Shade(rgba, -0.3f) : rgba;
            f32 o = n < 9 ? 1.6f : 0.f;

            a = (s16)(n * 0x1c72 + i * 0x1000);
            far = 0.62f + (n % 9 * 7 + i * 3) % 5 * 0.09f;
            Art_Oval(dl, x + r * far * Math_SinS(a), y + r * far * Math_CosS(a) + o * 0.5f, r * 0.42f + o, r * 0.36f + o, c);
            if (n % 3 == i % 3)
                Art_Circle(dl, x + r * 1.55f * Math_SinS(a), y + r * 1.45f * Math_CosS(a) + o * 0.5f, r * 0.13f + o * 0.6f, c);
        }
        for (int n = -1; n <= 1; ++n)
        {
            far = y + r * 0.7f + age * (0.24f + (n * 5 + i * 3 + 9) % 4 * 0.13f);
            Art_Oval(dl, x + n * r * 0.5f, (y + far) * 0.5f, r * 0.1f, (far - y) * 0.55f, rgba);
            Art_Oval(dl, x + n * r * 0.5f, far, r * 0.16f, r * 0.2f, rgba);
        }
        Art_Oval(dl, x, y, r * 0.86f, r * 0.78f, rgba);
        Art_Oval(dl, x - r * 0.06f, y - r * 0.08f, r * 0.62f, r * 0.52f, Art_Shade(rgba, 0.22f));
        Art_Flow(dl, ART_CELLS, x - r * 0.45f, y - r * 0.38f, x + r * 0.33f, y + r * 0.24f, i * 7.f, 0.f, 0.7f, 0xffffff00 | (u32)(k * 90.f));
        Art_Glow(dl, x + r * 0.1f, y + r * 0.4f, r * 0.5f, (Art_Shade(rgba, -0.5f) & 0xffffff00) | (u32)(k * 110.f));
        for (int n = 0; n < 5; ++n)
        {
            a = (s16)(n * 0x3333 + i * 0x700);
            Art_Oval(dl, x + r * 0.42f * Math_SinS(a), y + r * 0.36f * Math_CosS(a), r * 0.05f, r * 0.09f, (sGames.splat[i].rgba == kJuice[FRUIT_MELON] ? 0x28101800 : 0xfff4c000) | (u32)(k * 240.f));
        }
        Art_Oval(dl, x - r * 0.3f, y - r * 0.36f, r * 0.2f, r * 0.11f, 0xffffff00 | (u32)(k * 150.f));
    }
}

/*
 * The hooks
 */
static int Games_CanPick(PlayState* play, int effect)
{
    /* One of them at a time has the ground he stands on */
    if (effect == CHAOS_PONG)
        return !Games_On(CHAOS_DISAPPEARING_TILES);
    if (effect == CHAOS_DISAPPEARING_TILES)
        return !Games_On(CHAOS_PONG);
    return 1;
}

static void Games_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_DISAPPEARING_TILES:
        memset(sGames.tile, 0, sizeof(sGames.tile));
        sGames.under = NULL;
        sGames.falls = 0;
        break;
    case CHAOS_PIRANHA_POTS:
        memset(sGames.plant, 0, sizeof(sGames.plant));
        memset(sGames.fire, 0, sizeof(sGames.fire));
        break;
    case CHAOS_CLOUD_RIDER:
        memset(sGames.spiny, 0, sizeof(sGames.spiny));
        sGames.cloudOn = sGames.pricked = sGames.rider.on = 0;
        sGames.cloudWait = FPS / 2;
        break;
    case CHAOS_DONT_DISTURB_HER:
        sGames.her = HER_AWAY;
        sGames.herTime = 2 * FPS;
        sGames.herHurt = sGames.claws = 0;
        sGames.pots = Pack_PotsBroken();
        break;
    case CHAOS_PONG:
        sGames.pong = PONG_WAIT;
        sGames.pongTime = sGames.score[0] = sGames.score[1] = 0;
        break;
    case CHAOS_FRUIT_SLICER:
        memset(sGames.fruit, 0, sizeof(sGames.fruit));
        memset(sGames.half, 0, sizeof(sGames.half));
        memset(sGames.splat, 0, sizeof(sGames.splat));
        sGames.fruitWait = FPS;
        sGames.sliced = 0;
        break;
    }
}

static void Games_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_DISAPPEARING_TILES:
        if (sGames.falls && link)
            Zany_Launch(link, 9.f);
        sGames.falls = 0;
        break;
    case CHAOS_PIRANHA_POTS:
        for (int i = 0; i < PLANTS; ++i)
        {
            if (sGames.plant[i].pot && sGames.plant[i].up > 5)
                Pack_Burst(&sGames.plant[i].head, PART_SMOKE, 8, 4.f, 0xc040a0d0);
        }
        break;
    case CHAOS_CLOUD_RIDER:
        if (sGames.cloudOn)
            Pack_Burst(&sGames.cloud, PART_SMOKE, 16, 6.f, 0xffffffe0);
        sGames.cloudOn = sGames.rider.on = 0;
        break;
    case CHAOS_DONT_DISTURB_HER:
        if (sGames.her)
            Pack_Burst(&sGames.she.pos, PART_SMOKE, 14, 5.f, 0x404858d0);
        sGames.her = HER_AWAY;
        break;
    case CHAOS_PONG:
        sGames.pong = PONG_WAIT;
        break;
    }
}

static void Games_NewScene(void)
{
    memset(sGames.tile, 0, sizeof(sGames.tile));
    memset(sGames.plant, 0, sizeof(sGames.plant));
    memset(sGames.fire, 0, sizeof(sGames.fire));
    memset(sGames.spiny, 0, sizeof(sGames.spiny));
    memset(sGames.fruit, 0, sizeof(sGames.fruit));
    memset(sGames.half, 0, sizeof(sGames.half));
    sGames.under = NULL;
    sGames.falls = sGames.cloudOn = sGames.rider.on = 0;
    sGames.cloudWait = 2 * FPS;
    sGames.her = HER_AWAY;
    sGames.herTime = 0;
    sGames.pong = PONG_WAIT;
    sGames.pongTime = 0;
}

static void Games_Update(PlayState* play, Player* link)
{
    sGames.frames++;
    if (Games_On(CHAOS_DISAPPEARING_TILES))
        Games_Tiles(play, link);
    if (Games_On(CHAOS_PIRANHA_POTS))
        Games_Plants(play, link);
    if (Games_On(CHAOS_CLOUD_RIDER))
        Games_Rider(play, link);
    if (Games_On(CHAOS_DONT_DISTURB_HER))
        Games_Her(play, link);
    if (Games_On(CHAOS_PONG))
        Games_Pong(play, link);
    if (Games_On(CHAOS_FRUIT_SLICER))
        Games_Fruit(play, link);
}

static void Games_PreDraw(PlayState* play)
{
    /* All the way down */
    if (sGames.falls > 16)
        ChaosBase_HideLink();
}

static void Games_LinkMatrix(Actor* link, PlayState* play)
{
    f32 h;

    if (sGames.falls)
        Matrix_Translate(0.f, -(f32)(sGames.falls * sGames.falls) * 26.f, 0.f, MTXMODE_APPLY);
    if (sGames.pong != PONG_PLAY || !Games_On(CHAOS_PONG))
        return;
    /* Rolled up, head over heels */
    h = 1500.f * HIPS / 2300.f;
    Matrix_Translate(0.f, h, 0.f, MTXMODE_APPLY);
    Matrix_RotateXS(sGames.ballSpin, MTXMODE_APPLY);
    Matrix_Translate(0.f, -HIPS - 250.f, 0.f, MTXMODE_APPLY);
}

static void Games_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    int side;

    if (!Loony_OwnBody(play))
        return;
    side = Loony_Side(limb);
    if (sGames.falls)
    {
        wave = (s16)(Math_SinS((s16)(sGames.frames * 0x1800 + side * 0x2400)) * 0xa00);
        if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1000, wave);
        return;
    }
    if (sGames.pong != PONG_PLAY || !Games_On(CHAOS_PONG))
        return;
    /* His knees at his chin, his arms around them */
    if (limb == LIMB_ROOT)
        pos->y = HIPS;
    else if (limb == LIMB_UPPER)
        rot->y -= 0x1400;
    else if (limb == LIMB_HEAD)
        rot->z += 0x1000;
    else if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
        Loony_Rot(rot, 0, 0, -0x6400);
    else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
        Loony_Rot(rot, 0, 0, 0x7000);
    else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
        Loony_Rot(rot, 0, side * 0x300, 0x5800);
    else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
        Loony_Rot(rot, 0, side * 0x1000, -0x800);
}

/* Pong is seen from the side, all of its court */
static void Games_Side(PlayState* play, const Vec3f* mid, Vec3f* eye)
{
    *eye = Pack_Ahead(mid, (s16)(sGames.courtYaw + (sGames.eyeSet == 2 ? 0x4000 : -0x4000)), 350.f, 215.f);
    Pack_Camera(play, mid, eye, 0);
}

static void Games_View(PlayState* play)
{
    Vec3f mid;
    Vec3f eye;
    View* view;

    view = &play->view;
    Wild_ViewBegin(&sGames.view, view);
    if (!Games_On(CHAOS_PONG) || sGames.pong == PONG_WAIT || !gChaosState.ctrl)
    {
        sGames.eyeSet = 0;
        return;
    }
    mid = sGames.court;
    mid.y += 24.f;
    /* From the side that has the room (1: his right, 2: his left), or else as always (3) */
    if (!sGames.eyeSet)
    {
        sGames.eye = view->eye;
        do
        {
            sGames.eyeSet++;
            Games_Side(play, &mid, &eye);
        }
        while (sGames.eyeSet < 3 && Pack_Dist(&mid, &eye) < 330.f);
    }
    if (sGames.eyeSet == 3)
        return;
    Games_Side(play, &mid, &eye);
    sGames.eye.x += (eye.x - sGames.eye.x) * 0.2f;
    sGames.eye.y += (eye.y - sGames.eye.y) * 0.2f;
    sGames.eye.z += (eye.z - sGames.eye.z) * 0.2f;
    view->eye = sGames.eye;
    view->at = mid;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 60.f;
    Wild_ViewEnd(&sGames.view, view);
}

static void Games_DrawHud(PlayState* play, Gfx** dl)
{
    char text[20];
    char num[8];

    if (!gChaosState.ctrl)
        return;
    if (Games_On(CHAOS_PONG) && sGames.pong)
    {
        Pack_Number(text, sGames.score[0]);
        Brawl_Cat(text, "  :  ");
        Pack_Number(num, sGames.score[1]);
        Brawl_Cat(text, num);
        Art_Center(dl, LOW(178.f), text, 0xffffffff, 28.f, ART_TITLE);
    }
}

static void Games_DrawUnder(PlayState* play, Gfx** dl)
{
    if (gChaosState.ctrl && Games_On(CHAOS_FRUIT_SLICER))
        Games_DrawSplats(dl);
}

static void Games_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Games_On(CHAOS_DISAPPEARING_TILES))
        Games_DrawTiles(play);
    if (Games_On(CHAOS_PIRANHA_POTS))
        Games_DrawPlants(play);
    if (Games_On(CHAOS_CLOUD_RIDER))
        Games_DrawRider(play);
    if (Games_On(CHAOS_DONT_DISTURB_HER))
        Games_DrawHer(play);
    if (Games_On(CHAOS_PONG))
        Games_DrawPong(play, link);
    if (Games_On(CHAOS_FRUIT_SLICER))
        Games_DrawFruit(play);
}

const ChaosPart kLoonyGames = {
    .canPick    = Games_CanPick,
    .start      = Games_Start,
    .end        = Games_End,
    .update     = Games_Update,
    .newScene   = Games_NewScene,
    .view       = Games_View,
    .preDraw    = Games_PreDraw,
    .linkMatrix = Games_LinkMatrix,
    .limb       = Games_Limb,
    .drawUnder  = Games_DrawUnder,
    .drawHud    = Games_DrawHud,
    .drawWorld  = Games_DrawWorld,
};
