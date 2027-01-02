/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * the camera and the picture. Blank World, Arrow Cam, Clumsy Cameraman,
 * Windshield, Fly on the Screen, Fish Tank, Getting Closer, Silhouette,
 * Double Vision and Yo-Yo Cam.
 *
 * What sits on the picture's glass (flies, mud, the tank) are models too,
 * placed close in front of the camera (Wild_Glass): one unit is a dot there.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define RIDE_AFTER      14              /* Arrow Cam: frames it stays where it hit */
#define TRIP_FALL       11              /* Clumsy Cameraman */
#define TRIP_LIE        64
#define TRIP_UP         24
#define TRIP_ALL        (8 + TRIP_FALL + TRIP_LIE + TRIP_UP)
#define SPLATS          14              /* Windshield */
#define PIVOT_X         160.f
#define PIVOT_Y         250.f
#define WIPER_SIZE      1.12f
#define FLIES           7
#define FISH            6
#define BUBBLES         7
#define CLOSE_STEPS     9               /* Getting Closer */
#define COPIES          8               /* Double Vision */
#define YO_UP           26              /* Yo-Yo Cam */
#define YO_TOP          8
#define YO_DOWN         20
#define YO_REST         44
#define YO_HIGH         1000.f
#define SFX_SQUEAK      NA_SE_PL_SLIP_GLASS
#define SFX_BUZZ        NA_SE_EN_FFLY_FLY
#define SFX_SPLAT       0x3949
#if defined(GAME_OOT)
# define LAST_ROOM      prevRoom        /* The one he comes from */
#else
# define LAST_ROOM      prefRoom
#endif

typedef struct
{
    f32     r;                  /* From the wiper's hinge, in dots */
    s16     a;                  /* 0: straight up, to the left more */
    s16     from;               /* Where the blade began to drag it */
    s16     turn;
    f32     size;
    u8      on;
    u8      drag;               /* Frames left under the blade */
    u8      wipes;
    u8      age;
}
LensSplat;

enum
{
    FLY_AWAY,
    FLY_LANDS,
    FLY_WALKS,
    FLY_RUBS,
    FLY_LEAVES,
};

typedef struct
{
    f32     x;
    f32     y;
    f32     toX;
    f32     toY;
    s16     dir;                /* 0: up, to the left more */
    s16     turn;
    s16     left;
    u8      state;
}
LensFly;

typedef struct
{
    f32     x;
    f32     y;
    f32     speed;              /* Under 0: to the left */
    f32     size;
    u8      color;
}
LensFish;

static struct
{
    u16         frames;
    WildView    view;
    /* Blank World */
    void*       room[2];
    u8          roomSet;
    u8          sky;
    /* Arrow Cam */
    Actor*      ride;
    Vec3f       ridePos;
    Vec3f       rideDir;
    u8          rideLeft;
    /* Clumsy Cameraman */
    u16         tripWait;
    u8          trip;
    s8          tripSide;
    s16         tripYaw;
    /* Windshield */
    LensSplat   splats[SPLATS];
    s16         wiper;
    u16         wiperTime;
    u8          mudWait;
    /* Fly on the Screen */
    LensFly     flies[FLIES];
    u8          flyCount;
    /* Fish Tank */
    LensFish    fish[FISH];
    f32         bubbles[BUBBLES][3];
    /* Getting Closer */
    u8          closer;
    f32         close;
    /* Double Vision */
    s16         apart;
    u8          side;
    /* Yo-Yo Cam */
    u8          yo;
}
sLens;

static int Lens_On(int effect)
{
    return Pack_Running(effect);
}

static void Lens_Mix(Vec3f* v, const Vec3f* to, f32 k)
{
    v->x += (to->x - v->x) * k;
    v->y += (to->y - v->y) * k;
    v->z += (to->z - v->z) * k;
}

/*
 * Blank World: the rooms and the sky aren't drawn, what is in them is
 */
static void Lens_Blank(PlayState* play)
{
    if (sLens.roomSet)
        return;
    sLens.room[0] = play->roomCtx.curRoom.segment;
    sLens.room[1] = play->roomCtx.LAST_ROOM.segment;
    sLens.sky = play->envCtx.skyboxDisabled;
    play->roomCtx.curRoom.segment = NULL;
    play->roomCtx.LAST_ROOM.segment = NULL;
    play->envCtx.skyboxDisabled = 1;
    sLens.roomSet = 1;
}

static void Lens_BlankBack(PlayState* play)
{
    if (!sLens.roomSet)
        return;
    play->roomCtx.curRoom.segment = sLens.room[0];
    play->roomCtx.LAST_ROOM.segment = sLens.room[1];
    play->envCtx.skyboxDisabled = sLens.sky;
    sLens.roomSet = 0;
}

/*
 * Arrow Cam
 */
static int Lens_Flies(Actor* a, int bomb)
{
    if (!a->update || a->parent || (SHOT_FLAGS(a) & SHOT_MADE))
        return 0;
    if (bomb)
        return a->id == ACTOR_EN_BOM && a->speed > 1.f && !(a->bgCheckFlags & BGCHECKFLAG_GROUND);
    return a->id == ACTOR_EN_ARROW && a->speed > 0.f;
}

static void Lens_ArrowCam(PlayState* play)
{
    static const u8 kCats[2] = { ACTORCAT_ITEMACTION, ACTORCAT_EXPLOSIVE };
    Actor* found;
    Vec3f v;

    if (!gChaosState.ctrl)
    {
        sLens.ride = NULL;
        sLens.rideLeft = 0;
        return;
    }
    found = NULL;
    for (int i = 0; i < 2; ++i)
    {
        EACH_ACTOR(a, play, kCats[i])
        {
            if (!Lens_Flies(a, i))
                continue;
            if (a == sLens.ride)
            {
                found = a;
                break;
            }
            if (!found)
                found = a;
        }
        if (found)
            break;
    }
    if (!found)
    {
        /* It hit something: a look at that */
        sLens.ride = NULL;
        if (sLens.rideLeft)
            sLens.rideLeft--;
        return;
    }
    if (found != sLens.ride)
    {
        sLens.ride = found;
        sLens.rideLeft = 0;
        sLens.ridePos = found->world.pos;
    }
    v = found->velocity;
    if (v.x * v.x + v.y * v.y + v.z * v.z > 1.f)
        sLens.rideDir = Wild_Norm(v.x, v.y, v.z);
    else if (!sLens.rideLeft)
        return;
    sLens.ridePos = found->world.pos;
    sLens.rideLeft = RIDE_AFTER;
}

static void Lens_ArrowView(PlayState* play, View* view)
{
    Vec3f eye;
    Vec3f at;

    if (!sLens.rideLeft)
        return;
    at.x = sLens.ridePos.x + sLens.rideDir.x * 40.f;
    at.y = sLens.ridePos.y + sLens.rideDir.y * 40.f + 4.f;
    at.z = sLens.ridePos.z + sLens.rideDir.z * 40.f;
    eye.x = sLens.ridePos.x - sLens.rideDir.x * 56.f;
    eye.y = sLens.ridePos.y - sLens.rideDir.y * 56.f + 15.f;
    eye.z = sLens.ridePos.z - sLens.rideDir.z * 56.f;
    Pack_Camera(play, &sLens.ridePos, &eye, 0);
    view->eye = eye;
    view->at = at;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 70.f;
    /* While he aims, the game would set its own view again once Link is drawn */
#if defined(GAME_MM)
    view->unk164 = 0;
#else
    view->unk_124 = 0;
#endif
}

/*
 * Clumsy Cameraman
 */
static void Lens_Clumsy(Player* link)
{
    if (!gChaosState.ctrl)
        return;
    if (!sLens.trip)
    {
        if (sLens.tripWait)
        {
            sLens.tripWait--;
            return;
        }
        sLens.trip = 1;
        sLens.tripSide = Pack_Rand(2) ? 1 : -1;
        sLens.tripYaw = (s16)Pack_RandF(-0x1000, 0x1000);
        PlaySound(NA_SE_PL_SLIP_SAND);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    sLens.trip++;
    if (sLens.trip == 8 + TRIP_FALL)
    {
        PlaySound(SFX_THUD);
        PlaySound(NA_SE_EV_WOODBOX_BREAK);
        ChaosBase_Flash(2);
    }
    else if (sLens.trip == 8 + TRIP_FALL + 9)
        PlaySound(SFX_THUD);
    else if (sLens.trip == 8 + TRIP_FALL + TRIP_LIE)
        PlaySound(NA_SE_PL_SLIP_SAND);
    if (sLens.trip < TRIP_ALL)
        return;
    sLens.trip = 0;
    sLens.tripWait = 4 * FPS + Pack_Rand(4 * FPS);
}

static void Lens_ClumsyView(PlayState* play, Player* link, View* view)
{
    Vec3f eye;
    Vec3f at;
    f32 floor;
    f32 k;
    f32 bounce;
    f32 d;
    s16 roll;
    int t;

    if (!sLens.trip)
        return;
    eye = view->eye;
    floor = Pack_FloorAt(play, &eye, 10.f);
    if (floor < link->actor.world.pos.y - 150.f || floor > eye.y)
        floor = link->actor.world.pos.y;
    eye.y = floor + 8.f;
    /* Where it lies it looks past him */
    d = Pack_DistXZ(&eye, &link->actor.world.pos);
    at = Pack_Ahead(&eye, Wild_Yaw(&eye, &link->actor.world.pos) + sLens.tripYaw, d > 60.f ? d : 60.f, 16.f);
    t = sLens.trip;
    bounce = 0.f;
    roll = 0;
    if (t < 8)
    {
        /* Whoa... */
        k = 0.f;
        roll = (s16)(Math_SinS((s16)(t * 0x2800)) * t * 0x120);
        bounce = Math_SinS((s16)(t * 0x3000)) * 5.f;
    }
    else if (t < 8 + TRIP_FALL)
    {
        k = (f32)(t - 8) / TRIP_FALL;
        k *= k;
    }
    else if (t < 8 + TRIP_FALL + TRIP_LIE)
    {
        k = 1.f;
        t -= 8 + TRIP_FALL;
        if (t < 9)
            bounce = Math_SinS((s16)(t * (0x8000 / 9))) * 14.f;
        else if (t < 15)
            bounce = Math_SinS((s16)((t - 9) * (0x8000 / 6))) * 5.f;
    }
    else
    {
        /* Up again, fumbling */
        t -= 8 + TRIP_FALL + TRIP_LIE;
        k = 1.f - (f32)t / TRIP_UP;
        k = k * k * (3.f - 2.f * k);
        roll = (s16)(Math_SinS((s16)(t * 0x1800)) * 0x500 * k);
    }
    Lens_Mix(&view->eye, &eye, k);
    Lens_Mix(&view->at, &at, k);
    view->eye.y += bounce;
    view->at.y += bounce * 0.5f;
    Wild_ViewRoll(view, (s16)(roll + sLens.tripSide * k * 0x3a00));
}

/*
 * Windshield
 */
static void Lens_Mud(LensSplat* s)
{
    f32 x;
    f32 y;

    /* Anywhere on the glass */
    x = PIVOT_X - Pack_RandF(14.f, 306.f);
    y = PIVOT_Y - Pack_RandF(12.f, 200.f);
    s->a = Wild_Way(x, y);
    s->from = s->a;
    s->r = sqrtf(x * x + y * y);
    s->turn = (s16)Pack_Rand(0x10000);
    s->size = Pack_RandF(0.9f, 1.9f);
    s->on = 1;
    s->drag = s->wipes = s->age = 0;
    PlaySound(SFX_SPLAT);
}

static void Lens_Windshield(void)
{
    LensSplat* s;
    s16 was;
    s16 gap;

    if (!gChaosState.ctrl)
        return;
    was = sLens.wiper;
    sLens.wiperTime++;
    sLens.wiper = (s16)(Math_SinS((s16)(sLens.wiperTime * 0x480)) * 0x3a00);
    if (sLens.wiperTime % 57 == 0 || sLens.wiperTime % 57 == 28)
        PlaySound(SFX_SQUEAK);
    if (sLens.mudWait)
        sLens.mudWait--;
    for (int i = 0; i < SPLATS; ++i)
    {
        s = &sLens.splats[i];
        if (!s->on)
        {
            if (sLens.mudWait)
                continue;
            Lens_Mud(s);
            sLens.mudWait = 14 + Pack_Rand(26);
            continue;
        }
        if (s->age < 200)
            s->age++;
        if (s->drag)
        {
            /* Along with the blade */
            s->a = sLens.wiper;
            if (!--s->drag)
            {
                s->size *= 0.82f;
                if (++s->wipes >= 5)
                    s->on = 0;
            }
            continue;
        }
        if (s->r < 60.f * WIPER_SIZE || s->r > 222.f * WIPER_SIZE || s->age < 4)
            continue;
        gap = s->a - was;
        if ((gap >= 0) == ((s16)(s->a - sLens.wiper) >= 0))
            continue;
        s->from = s->a;
        s->drag = 5 + Pack_Rand(8);
    }
}

static void Lens_DrawWindshield(PlayState* play)
{
    LensSplat* s;
    MtxF f;
    f32 grow;
    f32 len;
    s16 mid;

    K3_Begin(play, 0);
    for (int i = 0; i < SPLATS; ++i)
    {
        s = &sLens.splats[i];
        if (!s->on)
            continue;
        if (s->from != s->a)
        {
            /* Its smear, from where it was */
            mid = s->from + (s16)(s->a - s->from) / 2;
            len = s->r * fabsf((f32)(s16)(s->a - s->from)) * (3.14159f / 0x8000);
            Wild_Glass(play, &f, PIVOT_X - Math_SinS(mid) * s->r, PIVOT_Y - Math_CosS(mid) * s->r, 0.f, mid, 1.f);
            K3_ModelR(K3M_MUD_SMEAR, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.4f + len / 52.f, s->size * 1.1f, 1.f, 0);
        }
        grow = s->age < 4 ? 0.4f + s->age * 0.2f : 1.f;
        Wild_Glass(play, &f, PIVOT_X - Math_SinS(s->a) * s->r, PIVOT_Y - Math_CosS(s->a) * s->r, 1.f, s->turn, s->size * grow);
        K3_Model(K3M_MUD_SPLAT, &f, 0);
    }
    Wild_Glass(play, &f, PIVOT_X, PIVOT_Y, 9.f, sLens.wiper, WIPER_SIZE);
    K3_Model(K3M_WIPER, &f, 0);
}

/*
 * Fly on the Screen
 */
static void Lens_FlyLand(LensFly* f)
{
    f32 a;

    f->toX = Pack_RandF(50.f, 270.f);
    f->toY = Pack_RandF(50.f, 195.f);
    /* In from the edge */
    a = Pack_RandF(-1.f, 1.f);
    f->x = a > 0.f ? 370.f : -50.f;
    f->y = 120.f + a * 100.f;
    f->state = FLY_LANDS;
    f->left = 22;
    f->dir = Wild_Way(f->x - f->toX, f->y - f->toY);
    PlaySound(SFX_BUZZ);
}

static void Lens_Fly(void)
{
    LensFly* f;
    int scared;

    if (!gChaosState.ctrl)
        return;
    scared = gPackEv.swung;
    if (scared)
    {
        scared = 0;
        for (int i = 0; i < sLens.flyCount; ++i)
            scared |= sLens.flies[i].state == FLY_WALKS || sLens.flies[i].state == FLY_RUBS;
        if (scared)
        {
            PlaySound(SFX_BUZZ);
            PlaySound(NA_SE_EN_BUBLE_WING);
        }
    }
    for (int i = 0; i < sLens.flyCount; ++i)
    {
        f = &sLens.flies[i];
        if (scared && f->state != FLY_AWAY)
        {
            f->state = FLY_LEAVES;
            f->left = 16;
            f->toX = f->x < 160.f ? -60.f : 380.f;
            f->toY = f->y - 60.f;
        }
        switch (f->state)
        {
        case FLY_AWAY:
            if (f->left)
                f->left--;
            else
                Lens_FlyLand(f);
            break;
        case FLY_LANDS:
            f->x += (f->toX - f->x) * 0.18f;
            f->y += (f->toY - f->y) * 0.18f + Math_SinS((s16)(sLens.frames * 0x2800)) * 3.f;
            if (--f->left > 0)
                break;
            f->state = FLY_WALKS;
            f->left = 10 + Pack_Rand(30);
            f->turn = 0;
            break;
        case FLY_WALKS:
            f->x -= Math_SinS(f->dir) * 2.1f;
            f->y -= Math_CosS(f->dir) * 2.1f;
            f->dir += f->turn;
            if (f->x < 34.f || f->x > 286.f || f->y < 34.f || f->y > 206.f)
            {
                /* Along the edge and back in */
                f->x = Wild_Clamp(f->x, 34.f, 286.f);
                f->y = Wild_Clamp(f->y, 34.f, 206.f);
                f->dir += 0x900;
            }
            if (--f->left > 0)
                break;
            f->state = Pack_Rand(3) ? FLY_RUBS : FLY_WALKS;
            f->left = 12 + Pack_Rand(34);
            f->turn = (s16)Pack_RandF(-0x240, 0x240);
            break;
        case FLY_RUBS:
            if (--f->left > 0)
                break;
            f->state = FLY_WALKS;
            f->left = 14 + Pack_Rand(30);
            f->dir += (s16)Pack_RandF(-0x3000, 0x3000);
            break;
        case FLY_LEAVES:
            f->x += (f->toX - f->x) * 0.16f;
            f->y += (f->toY - f->y) * 0.16f;
            f->dir += 0x700;
            if (--f->left > 0)
                break;
            f->state = FLY_AWAY;
            f->left = 2 * FPS + Pack_Rand(2 * FPS);
            break;
        }
    }
    if (scared && sLens.flyCount < FLIES)
    {
        /* And a friend */
        f = &sLens.flies[sLens.flyCount++];
        memset(f, 0, sizeof(*f));
        f->left = 3 * FPS;
    }
}

static void Lens_DrawFlies(PlayState* play)
{
    LensFly* v;
    MtxF f;
    f32 size;
    f32 near;
    s16 wing;
    s16 roll;
    int air;

    K3_Begin(play, 0);
    for (int i = 0; i < sLens.flyCount; ++i)
    {
        v = &sLens.flies[i];
        if (v->state == FLY_AWAY)
            continue;
        air = v->state == FLY_LANDS || v->state == FLY_LEAVES;
        size = i == 0 ? 1.7f : 1.25f + 0.1f * (i % 3);
        near = 0.f;
        roll = v->dir;
        if (air)
        {
            /* Closer than the glass, buzzing */
            near = v->state == FLY_LANDS ? v->left * 1.8f : (16 - v->left) * 2.6f;
            wing = sLens.frames & 1 ? 0x3400 : -0x600;
        }
        else
        {
            wing = 0;
            if (v->state == FLY_WALKS)
                roll += (s16)(Math_SinS((s16)(sLens.frames * 0x3000)) * 0x240);
            else if (v->left & 4)
                size *= 1.03f;
        }
        Wild_Glass(play, &f, v->x, v->y, 4.f + near, roll, size);
        K3_Model(K3M_FLY, &f, 0);
        K3_ModelR(K3M_FLY_WING, &f, 4.f, 8.f, 11.f, 0, -wing, air ? 0x1c00 : 0x0600, 1.f, 1.f, 1.f, 0);
        K3_ModelR(K3M_FLY_WING, &f, -4.f, 8.f, 11.f, 0, wing, air ? -0x1c00 : -0x0600, -1.f, 1.f, 1.f, 0);
    }
}

/*
 * Fish Tank
 */
static void Lens_FishNew(LensFish* f, int any)
{
    int left;

    left = Pack_Rand(2);
    f->speed = Pack_RandF(0.9f, 2.4f) * (left ? -1.f : 1.f);
    f->size = Pack_RandF(0.75f, 1.6f);
    f->x = any ? Pack_RandF(0.f, 320.f) : (left ? 370.f : -50.f);
    f->y = Pack_RandF(40.f, 185.f);
    f->color = Pack_Rand(5);
}

static void Lens_BubbleNew(f32* b)
{
    b[0] = Pack_Rand(3) ? Pack_RandF(20.f, 300.f) : 238.f;
    b[1] = Pack_RandF(225.f, 300.f);
    b[2] = Pack_RandF(0.14f, 0.34f);
}

static void Wild_Tank(void)
{
    LensFish* f;

    for (int i = 0; i < FISH; ++i)
    {
        f = &sLens.fish[i];
        f->x += f->speed;
        /* (Now and then one is in a hurry) */
        if (Pack_Rand(12 * FPS) == 0)
            f->speed *= 2.2f;
        if (f->x < -56.f || f->x > 376.f)
            Lens_FishNew(f, 0);
    }
    for (int i = 0; i < BUBBLES; ++i)
    {
        sLens.bubbles[i][1] -= 1.6f;
        if (sLens.bubbles[i][1] < -10.f)
            Lens_BubbleNew(sLens.bubbles[i]);
    }
    if (gChaosState.ctrl && sLens.frames % (4 * FPS) == 0)
        PlaySound(NA_SE_EV_WATER_BUBBLE);
}

static void Lens_DrawTank(PlayState* play)
{
    static const u32 kColors[5] = { 0xf87820ff, 0x3088f0ff, 0xf0d030ff, 0xe04060ff, 0x9050d8ff };
    LensFish* v;
    MtxF f;
    s16 sway;

    K3_Begin(play, 0);
    Wild_Glass(play, &f, 160.f, 236.f, 0.f, 0, 1.f);
    K3_Model(K3M_TANK_GRAVEL, &f, 0);
    Wild_Glass(play, &f, 268.f, 233.f, -14.f, 0, 1.05f);
    K3_ModelR(K3M_TANK_CASTLE, &f, 0.f, 0.f, 0.f, 0, -0x1000, 0, 1.f, 1.f, 1.f, 0);
    for (int i = 0; i < 3; ++i)
    {
        sway = (s16)(Math_SinS((s16)(sLens.frames * 0x260 + i * 0x3000)) * 0x500);
        Wild_Glass(play, &f, i == 0 ? 30.f : i == 1 ? 66.f : 206.f, 235.f, i == 2 ? -8.f : 6.f, sway, i == 0 ? 1.25f : i == 1 ? 0.8f : 0.7f);
        K3_Model(K3M_SEAWEED, &f, 0);
    }
    for (int i = 0; i < FISH; ++i)
    {
        v = &sLens.fish[i];
        Wild_Glass(play, &f, v->x, v->y + Math_SinS((s16)(sLens.frames * 0x300 + i * 0x2700)) * 6.f, i * 4.f - 8.f, 0, v->size);
        /* Seen from its side, wagging its tail */
        K3_ModelR(K3M_TANK_FISH, &f, 0.f, 0.f, 0.f, 0, (s16)((v->speed < 0.f ? 0x8000 : 0) + Math_SinS((s16)(sLens.frames * (0x900 + i * 0x80))) * 0xc00), 0, 1.f, 1.f, 1.f, kColors[v->color]);
    }
    K3_Begin(play, 1);
    for (int i = 0; i < BUBBLES; ++i)
    {
        Wild_Glass(play, &f, sLens.bubbles[i][0] + Math_SinS((s16)(sLens.frames * 0x700 + i * 0x2222)) * 3.f, sLens.bubbles[i][1], 10.f, 0, sLens.bubbles[i][2]);
        K3_Model(K3M_AIR_BUBBLE, &f, 0xc0f0ffa0);
    }
}

/* The water, and light on the glass's edges */
static void Wild_TankUnder(Gfx** dl)
{
    Art_Gradient(dl, 0.f, 0.f, 320.f, 240.f, 0x50d8f040, 0x08386880);
    /* Light wandering through it, the surface rocking */
    Art_Flow(dl, ART_CELLS, 0.f, 6.f, 320.f, 240.f, gChaosState.ticks * 0.06f, gChaosState.ticks * 0.03f, 0.16f, 0xc0fff028);
    Art_Gradient(dl, 0.f, 0.f, 320.f, 9.f, 0xffffff90, 0xffffff10);
    for (int i = 0; i < 9; ++i)
        Art_Oval(dl, i * 40.f, 8.f + Math_SinS((s16)(gChaosState.ticks * 0x300 + i * 0x2000)) * 2.f, 24.f, 2.2f, 0xe0ffffa0);
    for (int i = 0; i < 2; ++i)
    {
        Art_Fill(dl, i ? 314.f : 0.f, 0.f, i ? 320.f : 6.f, 240.f, 0xc0f0ff48);
        Art_Fill(dl, i ? 311.f : 7.f, 0.f, i ? 312.f : 8.f, 240.f, 0xffffff70);
    }
}

/*
 * Getting Closer
 */
static void Lens_CloserView(Player* link, View* view)
{
    Vec3f at;
    Vec3f dir;
    f32 d;

    if (sLens.close <= 0.001f)
        return;
    /* His hat */
    at = link->actor.focus.pos;
    at.y += 9.f;
    dir = Wild_Norm(view->eye.x - at.x, view->eye.y - at.y, view->eye.z - at.z);
    d = Pack_Dist(&view->eye, &at);
    d += (23.f - d) * sLens.close;
    view->eye.x = at.x + dir.x * d;
    view->eye.y = at.y + dir.y * d;
    view->eye.z = at.z + dir.z * d;
    Lens_Mix(&view->at, &at, sLens.close);
}

/*
 * Silhouette
 *
 * Under the HUD, over the finished world, whose depth is still there: all
 * black; then lighter from some way behind Link on, in steps, as cut from
 * paper, so that he and what is near stand out; and where there is nothing,
 * the sky. Those are quads at such a depth: what is nearer hides them.
 */
#define SUN_YAW         0x3000
#define SUN_SIDES       14

static f32 Lens_Depth(View* view, f32 d)
{
    f32 n;
    f32 f;

    n = view->zNear > 1.f ? view->zNear : 10.f;
    f = view->zFar > 100.f ? view->zFar : 12800.f;
    return (f + n) / (f - n) - 2.f * f * n / ((f - n) * d);
}

static void Lens_Vtx(Vtx* v, f32 x, f32 y, f32 depth, u32 rgba)
{
    v->v.ob[0] = (s16)(Wild_Clamp(x - 160.f, -2000.f, 2000.f) * 16.f);
    v->v.ob[1] = (s16)(Wild_Clamp(120.f - y, -2000.f, 2000.f) * 16.f);
    v->v.ob[2] = (s16)(Wild_Clamp(depth, -1.f, 0.9999f) * 32767.f);
    v->v.flag = 0;
    v->v.tc[0] = v->v.tc[1] = 0;
    v->v.cn[0] = rgba >> 24;
    v->v.cn[1] = rgba >> 16;
    v->v.cn[2] = rgba >> 8;
    v->v.cn[3] = rgba;
}

static Gfx* Lens_Quad(PlayState* play, Gfx* dl, f32 y0, f32 y1, f32 depth, u32 top, u32 bottom)
{
    Vtx* v;

    v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, 4 * sizeof(Vtx));
    Lens_Vtx(&v[0], -4.f, y0, depth, top);
    Lens_Vtx(&v[1], 324.f, y0, depth, top);
    Lens_Vtx(&v[2], 324.f, y1, depth, bottom);
    Lens_Vtx(&v[3], -4.f, y1, depth, bottom);
    gSPVertex(dl++, v, 4, 0);
    gSP2Triangles(dl++, 0, 1, 2, 0, 0, 2, 3, 0);
    return dl;
}

/* A round light at the dot (x, y), brighter in the middle */
static Gfx* Lens_Round(PlayState* play, Gfx* dl, f32 x, f32 y, f32 r, u32 mid, u32 rim)
{
    Vtx* v;
    s16 a;

    v = (Vtx*)GRAPH_ALLOC(play->state.gfxCtx, (SUN_SIDES + 1) * sizeof(Vtx));
    Lens_Vtx(&v[0], x, y, 0.9999f, mid);
    for (int i = 0; i < SUN_SIDES; ++i)
    {
        a = (s16)(i * 0x10000 / SUN_SIDES);
        Lens_Vtx(&v[1 + i], x + Math_SinS(a) * r, y + Math_CosS(a) * r, 0.9999f, rim);
    }
    gSPVertex(dl++, v, SUN_SIDES + 1, 0);
    for (int i = 0; i < SUN_SIDES; ++i)
        gSP1Triangle(dl++, 0, 1 + i, 1 + (i + 1) % SUN_SIDES, 0);
    return dl;
}

static void Lens_Silhouette(PlayState* play, Player* link, Gfx** dlp)
{
    static const struct
    {
        s8  deg;        /* Over the horizon */
        u32 rgba;
    }
    kSky[] = {
        { 80, 0x181038ff }, { 50, 0x44205cff }, { 28, 0x98305cff }, { 14, 0xe85038ff },
        { 5, 0xffa030ff }, { 0, 0xffe080ff }, { -8, 0xc06038ff }, { -60, 0x401828ff },
    };
    static const Vp kVp = { { { 640, 480, G_MAXZ / 2, 0 }, { 640, 480, G_MAXZ / 2, 0 } } };
    View* view;
    MtxF proj;
    Mtx* mtx;
    Mtx* none;
    Gfx* dl;
    Vec3f fwd;
    f32 half;
    f32 y[ARRAY_COUNT(kSky)];
    f32 d;
    f32 x;
    f32 sunY;
    f32 flat;
    s16 pitch;
    s16 a;
    u32 col;

    view = &play->view;
    half = Wild_Half(view);
    fwd = Wild_Norm(view->at.x - view->eye.x, view->at.y - view->eye.y, view->at.z - view->eye.z);
    flat = sqrtf(fwd.x * fwd.x + fwd.z * fwd.z);
    pitch = Math_Atan2S(fwd.y, flat);
    d = fwd.x * (link->actor.world.pos.x - view->eye.x) + fwd.y * (link->actor.world.pos.y + 30.f - view->eye.y) + fwd.z * (link->actor.world.pos.z - view->eye.z);
    d = Wild_Clamp(d, 60.f, 900.f) + 45.f;

    /* Two matrices: a sixteenth of a dot is one unit, and nothing */
    memset(&proj, 0, sizeof(proj));
    proj.xx = 1.f / (160.f * 16.f);
    proj.yy = 1.f / (120.f * 16.f);
    proj.zz = 1.f / 32768.f;
    proj.ww = 1.f;
    Matrix_Push();
    Matrix_Put(&proj);
    mtx = Matrix_Finalize(play->state.gfxCtx);
    proj.xx = proj.yy = proj.zz = 1.f;
    Matrix_Put(&proj);
    none = Matrix_Finalize(play->state.gfxCtx);
    Matrix_Pop();

    dl = *dlp;
    gDPPipeSync(dl++);
    gDPSetCycleType(dl++, G_CYC_1CYCLE);
    gDPSetDepthSource(dl++, G_ZS_PIXEL);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPLoadGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH);
    gSPViewport(dl++, (void*)&kVp);
    gSPMatrix(dl++, mtx, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(dl++, none, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetRenderMode(dl++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    dl = Lens_Quad(play, dl, -2.f, 242.f, 0.f, 0x000000ff, 0x000000ff);
    gDPPipeSync(dl++);
    gSPSetGeometryMode(dl++, G_ZBUFFER);
    gDPSetRenderMode(dl++, G_RM_ZB_XLU_SURF, G_RM_ZB_XLU_SURF2);
    for (int i = 1; i <= 7; ++i)
    {
        col = ((u32)(i * 14) << 24) | ((u32)(i * 5) << 16) | ((u32)(i * 7) << 8) | 0xff;
        dl = Lens_Quad(play, dl, -2.f, 242.f, Lens_Depth(view, d), col, col);
        d *= 1.55f;
    }
    /* The sky, from the camera's own slant */
    for (int i = 0; i < ARRAY_COUNT(kSky); ++i)
    {
        a = (s16)(kSky[i].deg * 182 - pitch);
        if (a > 0x3c00)
            y[i] = -1900.f;
        else if (a < -0x3c00)
            y[i] = 1900.f;
        else
            y[i] = 120.f - Wild_Tan(a) / half * 120.f;
    }
    if (y[0] > -2.f)
        dl = Lens_Quad(play, dl, -2.f, y[0], 0.9999f, kSky[0].rgba, kSky[0].rgba);
    for (int i = 1; i < ARRAY_COUNT(kSky); ++i)
    {
        if (y[i] > -2.f && y[i - 1] < 242.f)
            dl = Lens_Quad(play, dl, y[i - 1], y[i], 0.9999f, kSky[i - 1].rgba, kSky[i].rgba);
    }
    if (y[ARRAY_COUNT(kSky) - 1] < 242.f)
        dl = Lens_Quad(play, dl, y[ARRAY_COUNT(kSky) - 1], 242.f, 0.9999f, kSky[ARRAY_COUNT(kSky) - 1].rgba, kSky[ARRAY_COUNT(kSky) - 1].rgba);
    a = (s16)(SUN_YAW - Wild_Way(fwd.x, fwd.z));
    if (ABS(a) < 0x3000)
    {
        x = 160.f - Wild_Tan(a) / half * 120.f;
        sunY = 120.f - Wild_Tan((s16)(7 * 182 - pitch)) / half * 120.f;
        dl = Lens_Round(play, dl, x, sunY, 130.f, 0xffd06080, 0xff903000);
        dl = Lens_Round(play, dl, x, sunY, 25.f, 0xfffff0ff, 0xfff0a8ff);
    }
    gDPPipeSync(dl++);
    *dlp = dl;
    Draw_Init2D(dlp);
}

/*
 * Double Vision
 */
static int Lens_CanDouble(Actor* a)
{
    return a->draw && a->update && a->objectSlot >= 0 && a->projectedPos.z > 0.f && a->xzDistToPlayer < 900.f && a->scale.x != 0.f;
}

static void Lens_DrawDouble(PlayState* play, Player* link)
{
    static const u8 kCats[3] = { ACTORCAT_ENEMY, ACTORCAT_NPC, ACTORCAT_BOSS };
    Vec3f at;
    f32 d;
    s16 side;
    int count;

    /* Apart and together, the second one now on this side, now on the other */
    d = Math_SinS(sLens.apart) * 52.f;
    if (fabsf(d) < 1.5f)
        return;
    side = Pack_CamYaw(play) - 0x4000;
    if (Wild_Visible(link))
    {
        at = Pack_Ahead(&link->actor.world.pos, side, d, 0.f);
        Wild_DrawLink(play, &at, link->actor.shape.rot.x, link->actor.shape.rot.y, link->actor.shape.rot.z, link->actor.scale.y * 100.f, NULL, 0, NULL, NULL, NULL);
    }
    count = 0;
    for (int i = 0; i < 3; ++i)
    {
        EACH_ACTOR(a, play, kCats[i])
        {
            if (!Lens_CanDouble(a) || count >= COPIES)
                continue;
            count++;
            at = Pack_Ahead(&a->world.pos, side, count & 1 ? -d : d, 0.f);
            Wild_DrawActor(play, a, &at, &a->shape.rot, 1.f, NULL);
        }
    }
}

/*
 * Yo-Yo Cam
 */
static void Lens_YoYo(void)
{
    if (!gChaosState.ctrl)
        return;
    sLens.yo++;
    if (sLens.yo == YO_REST)
        PlaySound(NA_SE_IT_LASH);
    else if (sLens.yo == YO_REST + YO_UP + YO_TOP)
        PlaySound(SFX_SWING);
    else if (sLens.yo == YO_REST + YO_UP + YO_TOP + YO_DOWN)
    {
        PlaySound(NA_SE_EV_KAKASHI_SWING);
        sLens.yo = 0;
    }
}

static void Lens_YoYoView(PlayState* play, Player* link, View* view)
{
    Vec3f at;
    Vec3f eye;
    f32 k;
    int t;

    t = sLens.yo - YO_REST;
    if (t <= 0)
    {
        /* A bounce when it is back */
        if (sLens.yo < 14)
            view->eye.y += Math_SinS((s16)(sLens.yo * 0x1400)) * (14 - sLens.yo) * 1.2f;
        return;
    }
    if (t < YO_UP)
    {
        k = 1.f - (f32)t / YO_UP;
        k = 1.f - k * k;
    }
    else if (t < YO_UP + YO_TOP)
        k = 1.f;
    else
    {
        k = (f32)(t - YO_UP - YO_TOP) / YO_DOWN;
        k = 1.f - k * k;
    }
    at = link->actor.focus.pos;
    eye = view->eye;
    /* Over him, so that he stays in the middle */
    eye.x += (at.x - eye.x) * 0.72f * k;
    eye.z += (at.z - eye.z) * 0.72f * k;
    eye.y += YO_HIGH * k;
    Pack_Camera(play, &at, &eye, 0);
    view->eye = eye;
    Lens_Mix(&view->at, &at, k);
}

/*
 * The hooks
 */
static int Lens_CanPick(PlayState* play, int effect)
{
    return 1;
}

static void Lens_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ARROW_CAM:
        sLens.ride = NULL;
        sLens.rideLeft = 0;
        break;
    case CHAOS_CLUMSY_CAMERAMAN:
        sLens.trip = 0;
        sLens.tripWait = 2 * FPS;
        break;
    case CHAOS_WINDSHIELD:
        memset(sLens.splats, 0, sizeof(sLens.splats));
        sLens.wiperTime = 0;
        sLens.wiper = 0;
        sLens.mudWait = 0;
        break;
    case CHAOS_FLY_ON_THE_SCREEN:
        memset(sLens.flies, 0, sizeof(sLens.flies));
        sLens.flyCount = 1;
        break;
    case CHAOS_FISH_TANK:
        for (int i = 0; i < FISH; ++i)
            Lens_FishNew(&sLens.fish[i], 1);
        for (int i = 0; i < BUBBLES; ++i)
        {
            Lens_BubbleNew(sLens.bubbles[i]);
            sLens.bubbles[i][1] = Pack_RandF(0.f, 240.f);
        }
        break;
    case CHAOS_GETTING_CLOSER:
        sLens.closer = 0;
        sLens.close = 0.f;
        break;
    case CHAOS_DOUBLE_VISION:
        sLens.apart = 0;
        break;
    case CHAOS_YO_YO_CAM:
        sLens.yo = YO_REST / 2;
        break;
    }
}

static int Lens_Fire(PlayState* play, Player* link, int effect)
{
    return 1;
}

static void Lens_NewScene(void)
{
    sLens.roomSet = 0;
    sLens.view.set = 0;
    sLens.ride = NULL;
    sLens.rideLeft = sLens.trip = sLens.yo = 0;
}

static void Lens_Update(PlayState* play, Player* link)
{
    sLens.frames++;
    if (Lens_On(CHAOS_ARROW_CAM))
        Lens_ArrowCam(play);
    if (Lens_On(CHAOS_CLUMSY_CAMERAMAN))
        Lens_Clumsy(link);
    if (Lens_On(CHAOS_WINDSHIELD))
        Lens_Windshield();
    if (Lens_On(CHAOS_FLY_ON_THE_SCREEN))
        Lens_Fly();
    if (Lens_On(CHAOS_FISH_TANK))
        Wild_Tank();
    if (Lens_On(CHAOS_GETTING_CLOSER))
    {
        if ((gPackEv.hit || gPackEv.enemyHits) && sLens.closer < CLOSE_STEPS)
        {
            sLens.closer++;
            PlaySound(SFX_CURSOR);
        }
        Math_SmoothStepToF(&sLens.close, (f32)sLens.closer / CLOSE_STEPS, 0.2f, 0.05f, 0.002f);
    }
    if (Lens_On(CHAOS_DOUBLE_VISION) && gChaosState.ctrl)
        sLens.apart += 0x1e0;
    if (Lens_On(CHAOS_YO_YO_CAM))
        Lens_YoYo();
}

static void Lens_View(PlayState* play)
{
    Player* link;
    View* view;

    link = GET_PLAYER(play);
    view = &play->view;
    Wild_ViewBegin(&sLens.view, view);
    if (!link || !gChaosState.ctrl)
        return;
    if (Lens_On(CHAOS_GETTING_CLOSER))
        Lens_CloserView(link, view);
    if (Lens_On(CHAOS_YO_YO_CAM))
        Lens_YoYoView(play, link, view);
    if (Lens_On(CHAOS_ARROW_CAM))
        Lens_ArrowView(play, view);
    if (Lens_On(CHAOS_CLUMSY_CAMERAMAN))
        Lens_ClumsyView(play, link, view);
    Wild_ViewEnd(&sLens.view, view);
}

static void Lens_PreDraw(PlayState* play)
{
    if (Lens_On(CHAOS_BLANK_WORLD))
        Lens_Blank(play);
}

static void Lens_PostDraw(PlayState* play)
{
    Lens_BlankBack(play);
}

static void Lens_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Lens_On(CHAOS_DOUBLE_VISION))
        Lens_DrawDouble(play, link);
    if (Lens_On(CHAOS_FISH_TANK))
        Lens_DrawTank(play);
    if (Lens_On(CHAOS_WINDSHIELD))
        Lens_DrawWindshield(play);
    if (Lens_On(CHAOS_FLY_ON_THE_SCREEN))
        Lens_DrawFlies(play);
}

static void Lens_DrawUnder(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link && Lens_On(CHAOS_SILHOUETTE))
        Lens_Silhouette(play, link, dl);
    if (Lens_On(CHAOS_FISH_TANK))
        Wild_TankUnder(dl);
}

const ChaosPart kWildLens = {
    .canPick    = Lens_CanPick,
    .start      = Lens_Start,
    .fire       = Lens_Fire,
    .update     = Lens_Update,
    .newScene   = Lens_NewScene,
    .view       = Lens_View,
    .preDraw    = Lens_PreDraw,
    .postDraw   = Lens_PostDraw,
    .drawUnder  = Lens_DrawUnder,
    .drawWorld  = Lens_DrawWorld,
};
