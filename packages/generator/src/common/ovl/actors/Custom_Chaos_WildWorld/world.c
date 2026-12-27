/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h): the
 * ground, the water and the sky. Tidal Wave, Crushing Walls, Rising Flood,
 * Giant Foot, Firefly Night, Cobwebs and Overgrown.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define WAVE_EVERY      (15 * FPS)
#define WAVE_FAR        950.f           /* Where it starts from him, and where it is over */
#define WAVE_SPEED      15.f
#define WAVE_HIGH       92.f            /* He is out of its reach above that */
#define WAVE_WIDE       4               /* Pieces of 120 to each side */
#define WALL_START      330.f           /* Crushing Walls: from the middle to each */
#define WALL_SPEED      2.9f
#define WALL_PIECE      80.f
#define WALL_SHOWN      4               /* Pieces to each side of him */
#define WALL_PAUSE      (3 * FPS)
#define FLOOD_RISE      0.36f
#define FLOOD_DEEP      88.f            /* Over his head */
#define FLOOD_DRAIN     (9 * FPS)       /* The last frames: it goes down again */
#define MAX_POOLS       24              /* A scene's own water, copied */
#define FOOT_EVERY      (3 * FPS)
#define FOOT_AIM        26
#define FOOT_REACH      62.f
#define FLAT_FRAMES     (2 * FPS + 10)  /* He is flat this long... */
#define FLAT_POP        12              /* ...the last of them popping up again */
#define FIREFLIES       12
#define WEBS            9
#define WEB_HITS        3
#define PLOTS           9               /* Overgrown: so many squares to each side of a square */
#define PLOT            62.f
#define SFX_WATER       SFX_LOOP(NA_SE_EV_WATER_WALL_BIG)
#define SFX_SPLASH      0x2817          /* NA_SE_EV_BOMB_DROP_WATER */
#define SFX_WEB         0x3914
#define SFX_STONE       SFX_LOOP(NA_SE_EV_BLOCKSINK)

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    u8      left;               /* Hits it still takes, 0: gone */
    u8      age;
}
WorldWeb;

typedef struct
{
    s16     gx;
    s16     gz;
    s16     y;
    u8      kind;               /* 0: nothing grows there, 1: weeds, 2: thorns */
    u8      age;                /* 255: cut */
}
WorldPlant;

static struct
{
    u16         frames;
    /* Tidal Wave */
    u16         waveWait;
    s16         waveYaw;
    Vec3f       wave;           /* The middle of its front */
    u8          waveOn;
    u8          soaked;
    /* Crushing Walls */
    Vec3f       walls;          /* The middle */
    s16         wallYaw;        /* The way from one to the other */
    f32         wallHalf;
    s8          gap[2];
    u8          wallWait;
    u8          wallShut;       /* Frames they stay shut */
    /* Rising Flood */
    WaterBox    pools[MAX_POOLS + 1];
    WaterBox*   ownPools;       /* The scene's */
    u16         ownCount;
    CollisionHeader* poolsOf;
    f32         flood;
    u8          floodSet;
    /* Giant Foot */
    Vec3f       foot;
    s16         footYaw;
    u16         footWait;
    u8          footDown;       /* Frames since it came down */
    u8          footSet;
    u8          flat;           /* Frames he is still flat under it, and after it */
    /* Firefly Night */
    Vec3f       flies[FIREFLIES];
    Vec3f       flyAim[FIREFLIES];
    u8          fliesSet;
    f32         calm;           /* 1: they glow around him, 0: gone */
    /* Cobwebs */
    WorldWeb    webs[WEBS];
    s8          caught;         /* In which one, -1: none */
    u8          webWait;
    /* Overgrown */
    WorldPlant  plants[PLOTS * PLOTS];
    s16         plotX;
    s16         plotZ;
    u8          plotSet;
    u8          pricked;
}
sWorld;

static int World_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Tidal Wave
 */
static void World_Wave(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Vec3f to;
    f32 along;
    f32 x;
    f32 z;

    if (!gChaosState.ctrl)
        return;
    if (!sWorld.waveOn)
    {
        if (sWorld.waveWait)
            sWorld.waveWait--;
        if (sWorld.waveWait == 2 * FPS)
        {
            PlaySound(SFX_FOUND);
            Pack_Note(play, "Here it comes!", 0x80d0ffff);
            sWorld.waveYaw = (s16)Pack_Rand(0x10000);
        }
        if (sWorld.waveWait && sWorld.waveWait < 2 * FPS && sWorld.frames % 6 == 0)
            Brawl_Quake(play, 2, 6);
        if (sWorld.waveWait)
            return;
        sWorld.waveOn = 1;
        sWorld.soaked = 0;
        sWorld.wave = Wild_Ahead(&link->actor.world.pos, sWorld.waveYaw, -WAVE_FAR, 0.f);
    }
    PlaySound(SFX_WATER);
    sWorld.wave = Wild_Ahead(&sWorld.wave, sWorld.waveYaw, WAVE_SPEED, 0.f);
    x = Math_SinS(sWorld.waveYaw);
    z = Math_CosS(sWorld.waveYaw);
    along = (sWorld.wave.x - link->actor.world.pos.x) * x + (sWorld.wave.z - link->actor.world.pos.z) * z;
    if (along > WAVE_FAR)
    {
        sWorld.waveOn = 0;
        sWorld.waveWait = WAVE_EVERY;
        return;
    }
    /* Its ground is his, as he goes up or down before it is there */
    if (along < -120.f)
        sWorld.wave.y += Wild_Clamp(link->actor.world.pos.y - sWorld.wave.y, -8.f, 8.f);
    if (fabsf(along) < 260.f)
        Brawl_Quake(play, 2, 4);
    /* Whoever is in it goes with it */
    if (along > -46.f && along < 40.f && link->actor.world.pos.y < sWorld.wave.y + WAVE_HIGH && link->actor.world.pos.y > sWorld.wave.y - 90.f)
    {
        if (!sWorld.soaked)
        {
            sWorld.soaked = 1;
            PlaySound(SFX_SPLASH);
            Pack_Voice(link, VOICE_FALL);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_DROP, 14, 6.f, 0xd0f0ffff);
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_BUBBLE, 6, 4.f, 0xd0f0ffff);
        }
        Pack_Push(x * (WAVE_SPEED + 1.f), z * (WAVE_SPEED + 1.f));
        Brawl_SetStick(Wild_Input(play), 0, 0);
        LINK_SPEED(link) = 0.f;
        if (!(link->actor.bgCheckFlags & BGCHECKFLAG_WALL))
            link->actor.velocity.y = Wild_Clamp((sWorld.wave.y + 34.f - link->actor.world.pos.y) * 0.3f, -4.f, 5.f);
        ChaosBase_SafeFall();
        Brawl_Turn(link, link->actor.shape.rot.y + 0x900);
        if (sWorld.frames % 4 == 0)
            Pack_Burst(&link->bodyPartsPos[BP_WAIST], (sWorld.frames & 2) ? PART_DROP : PART_BUBBLE, 2, 3.f, 0xd0f0ffff);
    }
    for (int c = 0; c < (int)ARRAY_COUNT(kCats); ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a)))
                continue;
            along = (sWorld.wave.x - a->world.pos.x) * x + (sWorld.wave.z - a->world.pos.z) * z;
            if (along < -46.f || along > 40.f || fabsf(a->world.pos.y - sWorld.wave.y) > WAVE_HIGH)
                continue;
            to = Wild_Ahead(&a->world.pos, sWorld.waveYaw, 60.f, 0.f);
            Brawl_StepToward(play, a, &to, WAVE_SPEED + 1.f);
        }
    }
    /* Pots don't last */
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (!Wild_IsPot(a))
            continue;
        along = (sWorld.wave.x - a->world.pos.x) * x + (sWorld.wave.z - a->world.pos.z) * z;
        if (along > -20.f && along < -20.f + WAVE_SPEED)
            Wild_Hit(play, a);
    }
    if (sWorld.frames & 1)
        return;
    to = Wild_Ahead(&sWorld.wave, sWorld.waveYaw + 0x4000, Pack_RandF(-300.f, 300.f), Pack_RandF(70.f, 110.f));
    Pack_Burst(&to, PART_DROP, 3, 5.f, 0xe0f8ffff);
}

static void World_DrawWave(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 y;

    for (int xlu = 0; xlu < 2; ++xlu)
    {
        K3_Begin(play, xlu);
        for (int i = -WAVE_WIDE; i <= WAVE_WIDE; ++i)
        {
            pos = Wild_Ahead(&sWorld.wave, sWorld.waveYaw + 0x4000, i * 119.f, -4.f);
            y = 1.f + 0.07f * Math_SinS((s16)(sWorld.frames * 0x700 + i * 0x2c00));
            K3_Frame(&f, &pos, 0, sWorld.waveYaw, 0, 1.f);
            if (xlu)
                K3_ModelR(K3M_WAVE_BODY, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, y, 1.f, 0x4898e0d8);
            else
                K3_ModelR(K3M_WAVE_FOAM, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, y, 1.f, 0);
        }
    }
}

/*
 * Crushing Walls: across wallYaw, from both sides; the gap is a piece that
 * isn't there
 */
static void World_WallsSet(PlayState* play, Player* link)
{
    sWorld.walls = link->actor.world.pos;
    /* From the left and the right of the picture: one ahead would soon be over the camera */
    sWorld.wallYaw = Brawl_CamYaw(play) + 0x4000;
    sWorld.wallHalf = WALL_START;
    /* One in each, never the same, near enough to be reached */
    sWorld.gap[0] = Pack_Rand(2) ? 1 + Pack_Rand(2) : -1 - Pack_Rand(2);
    sWorld.gap[1] = -sWorld.gap[0] + (Pack_Rand(2) ? 1 : 0);
    sWorld.wallShut = 0;
    PlaySound(SFX_HAMMER);
    Brawl_Quake(play, 4, 12);
}

/* Where that is: across (0 in the middle), along the walls */
static void World_WallPlace(const Vec3f* p, f32* across, f32* along)
{
    f32 x;
    f32 z;
    f32 s;
    f32 c;

    x = p->x - sWorld.walls.x;
    z = p->z - sWorld.walls.z;
    s = Math_SinS(sWorld.wallYaw);
    c = Math_CosS(sWorld.wallYaw);
    *across = x * s + z * c;
    *along = x * c - z * s;
}

static int World_InGap(int side, f32 along)
{
    return fabsf(along - sWorld.gap[side] * WALL_PIECE) < WALL_PIECE * 0.5f - 6.f;
}

static void World_Walls(PlayState* play, Player* link)
{
    Vec3f pos;
    f32 across;
    f32 along;
    f32 deep;
    int side;

    if (!gChaosState.ctrl)
        return;
    if (sWorld.wallWait)
    {
        if (!--sWorld.wallWait)
            World_WallsSet(play, link);
        return;
    }
    if (sWorld.wallShut)
    {
        if (!--sWorld.wallShut)
            sWorld.wallWait = WALL_PAUSE;
        return;
    }
    World_WallPlace(&link->actor.world.pos, &across, &along);
    sWorld.wallHalf -= WALL_SPEED;
    PlaySound(SFX_STONE);
    if (sWorld.frames % 6 == 0)
        Brawl_Quake(play, 1, 6);
    side = across > 0.f;
    deep = fabsf(across) - (sWorld.wallHalf - 30.f);      /* (The spikes) */
    if (link->actor.world.pos.y < sWorld.walls.y + 100.f && deep > 0.f && deep < 62.f && !World_InGap(side, along))
    {
        /* Pushed along */
        Brawl_Push(link, sWorld.wallYaw + (side ? 0x8000 : 0), Wild_Clamp(deep, 1.f, 12.f));
        if (link->invincibilityTimer == 0 && deep > 6.f)
        {
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            PlaySound(SFX_STRIKE);
        }
    }
    if (sWorld.wallHalf > 20.f)
        return;
    /* Shut */
    sWorld.wallHalf = 20.f;
    sWorld.wallShut = 2 * FPS;
    Brawl_Quake(play, 9, 14);
    PlaySound(SFX_EXPLOSION);
    PlaySound(SFX_HAMMER);
    for (int i = -3; i <= 3; ++i)
    {
        pos = Wild_Ahead(&sWorld.walls, sWorld.wallYaw + 0x4000, i * WALL_PIECE, 40.f);
        Pack_Burst(&pos, PART_SMOKE, 3, 5.f, 0xc8c0b0d0);
    }
    if (fabsf(across) < 44.f && link->actor.world.pos.y < sWorld.walls.y + 100.f && !World_InGap(0, along) && !World_InGap(1, along))
    {
        Pack_Hurt(play, link, 2 * ONE_HEART, 0);
        ChaosBase_Fling(link->actor.shape.rot.y, 6.f, 8);
        link->actor.velocity.y = 14.f;
        ChaosBase_SafeFall();
        Pack_Note(play, "CRUNCH!", 0xff6040ff);
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || fabsf(a->world.pos.y - sWorld.walls.y) > 100.f)
            continue;
        World_WallPlace(&a->world.pos, &across, &along);
        if (fabsf(across) < 44.f && fabsf(along) < WALL_PIECE * (WALL_SHOWN + 1))
            Wild_Hit(play, a);
    }
}

static void World_DrawWalls(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 across;
    f32 along;
    f32 up;
    int at;

    World_WallPlace(&link->actor.world.pos, &across, &along);
    at = Wild_Cell(along + WALL_PIECE * 0.5f, WALL_PIECE);
    /* Up out of the ground, and down into it */
    up = Wild_Clamp((WALL_START - sWorld.wallHalf) * 5.f, 0.f, 112.f) - 112.f;
    if (sWorld.wallShut && sWorld.wallShut < 14)
        up = -(14 - sWorld.wallShut) * 8.f;
    K3_Begin(play, 0);
    for (int side = 0; side < 2; ++side)
    {
        for (int i = at - WALL_SHOWN; i <= at + WALL_SHOWN; ++i)
        {
            if (i == sWorld.gap[side])
                continue;
            pos = Wild_Ahead(&sWorld.walls, sWorld.wallYaw + 0x4000, i * WALL_PIECE, up);
            pos = Wild_Ahead(&pos, sWorld.wallYaw + (side ? 0 : 0x8000), sWorld.wallHalf, 0.f);
            if (Brawl_Outside(play, &pos, 140.f))
                continue;
            K3_Frame(&f, &pos, 0, sWorld.wallYaw + (side ? 0x8000 : 0), 0, 1.f);
            K3_Model(K3M_SPIKE_WALL, &f, 0);
        }
    }
}

/*
 * Rising Flood: a water box of our own in front of the scene's, so that he
 * swims in it as in any other
 */
static void World_FloodOut(PlayState* play)
{
    if (sWorld.poolsOf && play->colCtx.colHeader == sWorld.poolsOf && sWorld.poolsOf->waterBoxes == sWorld.pools)
    {
        sWorld.poolsOf->waterBoxes = sWorld.ownPools;
        sWorld.poolsOf->numWaterBoxes = sWorld.ownCount;
    }
    sWorld.poolsOf = NULL;
    sWorld.floodSet = 0;
}

static int World_CanSwim(Player* link)
{
#if defined(GAME_MM)
    return link->transformation == MM_PLAYER_FORM_HUMAN || link->transformation == MM_PLAYER_FORM_ZORA;
#else
    return gCustomSave.playerForm == 0;
#endif
}

static void World_Flood(PlayState* play, Player* link)
{
    ChaosSlot* slot;
    WaterBox* box;
    f32 floor;
    f32 want;

    slot = Pack_Slot(CHAOS_RISING_FLOOD);
    if (!slot)
        return;
    if (!sWorld.floodSet)
    {
        if (!gChaosState.ctrl)
            return;
        sWorld.poolsOf = play->colCtx.colHeader;
        sWorld.ownPools = sWorld.poolsOf->waterBoxes;
        sWorld.ownCount = sWorld.poolsOf->numWaterBoxes;
        for (int i = 0; i < sWorld.ownCount && i < MAX_POOLS; ++i)
            sWorld.pools[i + 1] = sWorld.ownPools[i];
        sWorld.flood = link->actor.world.pos.y - 12.f;
        sWorld.floodSet = 1;
    }
    if (gChaosState.ctrl)
    {
        floor = Brawl_FloorAt(play, &link->actor.world.pos, 30.f);
        if (floor < link->actor.world.pos.y - 400.f)
            floor = link->actor.world.pos.y - 400.f;
        want = floor + (World_CanSwim(link) ? FLOOD_DEEP : 14.f);
        if (slot->left < FLOOD_DRAIN)
            sWorld.flood -= 0.9f;
        else
            sWorld.flood += Wild_Clamp(want - sWorld.flood, -FLOOD_RISE * 2.f, FLOOD_RISE);
    }
    box = &sWorld.pools[0];
    box->xMin = (s16)Wild_Clamp(link->actor.world.pos.x - 2000.f, -32000.f, 28000.f);
    box->zMin = (s16)Wild_Clamp(link->actor.world.pos.z - 2000.f, -32000.f, 28000.f);
    box->xLength = 4000;
    box->zLength = 4000;
    box->ySurface = (s16)sWorld.flood;
    box->properties = 0x3f << 13;       /* Every room */
    sWorld.poolsOf->waterBoxes = sWorld.pools;
    sWorld.poolsOf->numWaterBoxes = (sWorld.ownCount < MAX_POOLS ? sWorld.ownCount : MAX_POOLS) + 1;
    if (sWorld.frames % 40 == 0 && slot->left > FLOOD_DRAIN)
        PlaySound(SFX_SPLASH);
}

/* The place nearest to `to` of those that come back every `every` units, from `at` on */
static f32 World_Near(f32 to, f32 at, f32 every)
{
    return at + every * (f32)(s32)((to - at) / every + (to > at ? 0.5f : -0.5f));
}

static void World_DrawFlood(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;

    /* Two sheets of ripples that slide over each other */
    pos.y = sWorld.flood + 0.7f * Math_SinS((s16)(sWorld.frames * 0x300));
    K3_Begin(play, 1);
    pos.x = link->actor.world.pos.x + Math_SinS((s16)(sWorld.frames * 0x40)) * 60.f;
    pos.z = link->actor.world.pos.z + Math_CosS((s16)(sWorld.frames * 0x34)) * 60.f;
    K3_Frame(&f, &pos, 0, 0, 0, 1.f);
    K3_ModelR(K3M_WATER_SHEET, &f, 0.f, 0.f, 0.f, 0, 0, 0, 26.f, 20.f, 26.f, 0xb0e8ff98);
    pos.y -= 1.5f;
    pos.x = link->actor.world.pos.x - Math_SinS((s16)(sWorld.frames * 0x38)) * 70.f;
    K3_Frame(&f, &pos, 0, 0x2700, 0, 1.f);
    K3_ModelR(K3M_WATER_SHEET, &f, 0.f, 0.f, 0.f, 0, 0, 0, 26.f, 20.f, 26.f, 0x2070c0a0);
    /* The sky's light on it here and there, coming and going, each in its place on the water */
    pos.y += 1.f;
    for (int i = 0; i < 14; ++i)
    {
        f32 k = Math_SinS((s16)(sWorld.frames * (0x240 + i * 0x18) + i * 0x2f37));

        if (k <= 0.f)
            continue;
        pos.x = World_Near(link->actor.world.pos.x, i * 157.f, 460.f);
        pos.z = World_Near(link->actor.world.pos.z, i * 271.f + 40.f, 460.f);
        K3_Pool(&pos, 16.f + 12.f * k, 0xe8f8ff00 | (u32)(150.f * k));
    }
    /* Rings spread from his legs while he wades */
    if (link->actor.world.pos.y < sWorld.flood && link->actor.world.pos.y > sWorld.flood - 50.f)
    {
        pos.x = link->actor.world.pos.x;
        pos.z = link->actor.world.pos.z;
        K3_Pool(&pos, 40.f + 3.f * Math_SinS((s16)(sWorld.frames * 0x700)), 0xd8f0ff70);
    }
}

/*
 * Giant Foot
 */
static void World_Foot(PlayState* play, Player* link)
{
    Vec3f at;
    f32 lead;

    if (!sWorld.footSet)
    {
        sWorld.footWait = FOOT_EVERY;
        sWorld.footDown = 0;
        sWorld.footSet = 1;
    }
    if (sWorld.flat)
    {
        /* Under it he doesn't move, and then he peels himself off the ground */
        sWorld.flat--;
        Brawl_BlockInput(Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        link->actor.velocity.y = link->actor.velocity.y > 0.f ? 0.f : link->actor.velocity.y;
        if (sWorld.flat == FLAT_POP)
            PlaySound(SFX_POP);
    }
    if (!gChaosState.ctrl)
        return;
    if (sWorld.footDown)
    {
        if (++sWorld.footDown > 34)
        {
            sWorld.footDown = 0;
            sWorld.footWait = FOOT_EVERY - Pack_Rand(FPS);
        }
        return;
    }
    if (sWorld.footWait)
        sWorld.footWait--;
    if (sWorld.footWait == FOOT_AIM)
    {
        /* Where he will be, about */
        lead = LINK_SPEED(link) * 12.f;
        at = Wild_Ahead(&link->actor.world.pos, LINK_YAW(link), lead, 0.f);
        at.x += Pack_RandF(-20.f, 20.f);
        at.z += Pack_RandF(-20.f, 20.f);
        if (Brawl_Blocked(play, &link->actor.world.pos, &at))
            at = link->actor.world.pos;
        sWorld.foot = at;
        sWorld.foot.y = Brawl_FloorAt(play, &at, 60.f);
        if (sWorld.foot.y < link->actor.world.pos.y - 200.f)
            sWorld.foot = link->actor.world.pos;
        sWorld.footYaw = Brawl_CamYaw(play) + 0x8000 + (s16)Pack_RandF(-0x2000, 0x2000);
    }
    if (sWorld.footWait)
        return;
    sWorld.footDown = 1;
    PlaySound(SFX_EXPLOSION);
    PlaySound(SFX_HAMMER);
    Brawl_Quake(play, 12, 16);
    for (int i = 0; i < 12; ++i)
    {
        at = Wild_Ahead(&sWorld.foot, (s16)(i * 0x1555), 54.f, 3.f);
        Pack_Burst(&at, PART_SMOKE, 1, 5.f, 0xd8d0c0d8);
    }
    if (Wild_DistXZ(&sWorld.foot, &link->actor.world.pos) < FOOT_REACH && fabsf(link->actor.world.pos.y - sWorld.foot.y) < 90.f && link->invincibilityTimer == 0)
    {
        Pack_Hurt(play, link, ONE_HEART + HALF_HEART, 0);
        Pack_Note(play, "SPLAT!", 0xffb080ff);
        sWorld.flat = FLAT_FRAMES;
    }
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_DistXZ(&sWorld.foot, &a->world.pos) < FOOT_REACH + 10.f)
            Wild_Hit(play, a);
    }
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (Wild_IsPot(a) && Wild_DistXZ(&sWorld.foot, &a->world.pos) < FOOT_REACH + 10.f)
            Wild_Hit(play, a);
    }
}

/* As flat as the foot left him, and back into shape with a wobble */
static void World_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (!sWorld.flat)
        return;
    if (sWorld.flat > FLAT_POP)
    {
        Matrix_Scale(1.7f, 0.035f, 1.7f, MTXMODE_APPLY);
        return;
    }
    k = (f32)sWorld.flat / FLAT_POP;
    k = 1.f - k * Math_CosS((s16)((1.f - k) * 0x14000));
    Matrix_Scale(1.f + (1.f - k) * 0.35f, 0.2f + 0.8f * k, 1.f + (1.f - k) * 0.35f, MTXMODE_APPLY);
}

static void World_DrawFoot(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 up;
    f32 k;

    if (!sWorld.footDown && sWorld.footWait > FOOT_AIM)
        return;
    k = sWorld.footDown ? 1.f : 1.f - sWorld.footWait / (f32)FOOT_AIM;
    if (sWorld.footDown)
        up = sWorld.footDown < 16 ? 0.f : (sWorld.footDown - 16) * (sWorld.footDown - 16) * 1.8f;
    else
        up = sWorld.footWait < 6 ? sWorld.footWait * 105.f : 0.f;
    if (up < 300.f)
    {
        pos = sWorld.foot;
        pos.y += 1.2f;
        Pack_SignAt(&pos, SIGN_POOL, 25.f + 105.f * k, sWorld.footYaw, 0x000000ff, 0x00000000 | (u32)(90.f + 110.f * k));
    }
    if (!sWorld.footDown && sWorld.footWait >= 6)
        return;
    pos = sWorld.foot;
    pos.y += up;
    /* It flattens a little as it lands */
    k = sWorld.footDown && sWorld.footDown < 5 ? 1.f - 0.05f * (5 - sWorld.footDown) : 1.f;
    K3_Frame(&f, &pos, 0, sWorld.footYaw, 0, 1.15f);
    K3_Begin(play, 0);
    K3_ModelR(K3M_BARE_FOOT, &f, 0.f, 0.f, 0.f, 0, 0, 0, 2.f - k, k * 1.3f, 2.f - k, 0);
}

/*
 * Firefly Night
 */
static void World_Flies(PlayState* play, Player* link)
{
    Vec3f to;
    f32 k;
    f32 want;

    if (!sWorld.fliesSet)
    {
        for (int i = 0; i < FIREFLIES; ++i)
        {
            sWorld.flies[i] = Wild_Ahead(&link->actor.world.pos, (s16)(i * 0x1555), 130.f, 40.f);
            sWorld.flyAim[i] = sWorld.flies[i];
        }
        sWorld.fliesSet = 1;
        sWorld.calm = 1.f;
    }
    if (gChaosState.ctrl)
    {
        /* Running (or fighting) scares them off; walking softly doesn't */
        want = LINK_SPEED(link) > 3.4f || link->meleeWeaponState || gPackEv.rolled || !gPackEv.ground ? 0.f : 1.f;
        if (want == 0.f && sWorld.calm > 0.9f)
            PlaySound(NA_SE_EN_BUBLE_WING);
        sWorld.calm += Wild_Clamp(want - sWorld.calm, -0.06f, 0.022f);
    }
    for (int i = 0; i < FIREFLIES; ++i)
    {
        k = 45.f + (i % 4) * 22.f + (1.f - sWorld.calm) * 420.f;
        if (Pack_Rand(18) == 0 || Wild_DistXZ(&sWorld.flyAim[i], &link->actor.world.pos) > k + 90.f)
        {
            to = Wild_Ahead(&link->actor.world.pos, (s16)(i * 0x1555 + Pack_Rand(0x2000)), k, Pack_RandF(14.f, 78.f));
            sWorld.flyAim[i] = to;
        }
        to = sWorld.flyAim[i];
        k = 0.05f + 0.05f * (1.f - sWorld.calm);
        sWorld.flies[i].x += (to.x - sWorld.flies[i].x) * k + Math_SinS((s16)(sWorld.frames * 0x700 + i * 0x2100)) * 1.2f;
        sWorld.flies[i].y += (to.y - sWorld.flies[i].y) * k + Math_SinS((s16)(sWorld.frames * 0x500 + i * 0x3100)) * 0.9f;
        sWorld.flies[i].z += (to.z - sWorld.flies[i].z) * k + Math_CosS((s16)(sWorld.frames * 0x600 + i * 0x1900)) * 1.2f;
    }
}

/* The dark, and their light in it */
static void World_DrawNight(PlayState* play, Player* link, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    f32 r;
    f32 k;
    u32 a;

    pos = link->actor.world.pos;
    pos.y += 34.f;
    r = 20.f + 74.f * sWorld.calm;
    if (!Pack_Project(play, &pos, &x, &y, &w))
    {
        x = 160.f;
        y = 120.f;
    }
    Art_Dark(dl, x, y, r * 1.6f, r * 1.4f, 0x02040cf8);
    for (int i = 0; i < FIREFLIES; ++i)
    {
        if (!Pack_Project(play, &sWorld.flies[i], &x, &y, &w))
            continue;
        k = Wild_Clamp(260.f / (w > 40.f ? w : 40.f), 0.35f, 2.2f);
        a = (u32)(150.f + 90.f * Math_SinS((s16)(sWorld.frames * (0x380 + i * 0x18) + i * 0x4321)));
        Art_Glow(dl, x, y, 11.f * k, 0xc8ff5000 | (a / 2));
        Art_Glow(dl, x, y, 3.4f * k, 0xf4ffb000 | a);
    }
}

/*
 * Cobwebs
 */
static void World_WebCut(WorldWeb* w, int burnt)
{
    w->left = 0;
    w->age = 0;
    Pack_Burst(&w->pos, burnt ? PART_FLAME : PART_CONFETTI, 14, 4.f, burnt ? 0xff9030ff : 0xf0f4f8ff);
    PlaySound(burnt ? SFX_IGNITE : NA_SE_IT_LASH);
}

static void World_Webs(PlayState* play, Player* link)
{
    static const u8 kShots[] = { ACTORCAT_ITEMACTION, ACTORCAT_EXPLOSIVE };
    WorldWeb* w;
    Input* input;
    f32 along;
    f32 out;
    f32 d;
    int fire;

    if (!gChaosState.ctrl)
        return;
    if (sWorld.webWait)
        sWorld.webWait--;
    for (int i = 0; i < WEBS; ++i)
    {
        w = &sWorld.webs[i];
        if (!w->left)
        {
            /* A new one, across a way he might take */
            if (sWorld.webWait || !Wild_Spot(play, &link->actor.world.pos, 90.f, 420.f, &w->pos))
                continue;
            w->pos.y += 44.f;
            w->yaw = Wild_Yaw(&w->pos, &link->actor.world.pos) + (s16)Pack_RandF(-0x1c00, 0x1c00);
            w->left = WEB_HITS;
            w->age = 0;
            sWorld.webWait = sWorld.frames < 4 * FPS ? 4 : 2 * FPS;
            continue;
        }
        if (w->age < 255)
            w->age++;
        d = Wild_DistXZ(&w->pos, &link->actor.world.pos);
        if (d > 760.f)
        {
            w->left = 0;
            continue;
        }
        /* Fire, arrows and bombs */
        fire = 0;
        for (int c = 0; c < 2 && w->left; ++c)
        {
            EACH_ACTOR(a, play, kShots[c])
            {
                if (!a->update || Wild_Dist(&a->world.pos, &w->pos) > (c ? 80.f : 52.f))
                    continue;
                fire = a->id == ACTOR_EN_ARROW ? a->params >= ARROW_FIRE : a->id == ACTOR_EN_BOM && a->params != 0;
                if (a->id == ACTOR_EN_ARROW || fire)
                {
                    World_WebCut(w, fire);
                    break;
                }
            }
        }
        if (!w->left)
        {
            if (sWorld.caught == i)
                sWorld.caught = -1;
            continue;
        }
        if (sWorld.caught >= 0 || w->age < 12)
            continue;
        along = (link->actor.world.pos.x - w->pos.x) * Math_CosS(w->yaw) - (link->actor.world.pos.z - w->pos.z) * Math_SinS(w->yaw);
        out = (link->actor.world.pos.x - w->pos.x) * Math_SinS(w->yaw) + (link->actor.world.pos.z - w->pos.z) * Math_CosS(w->yaw);
        if (link->actor.world.pos.y > w->pos.y + 30.f || link->actor.world.pos.y < w->pos.y - 90.f)
            continue;
        /* His sword gets there first */
        if (link->meleeWeaponState && fabsf(along) < 60.f && fabsf(out) < 62.f)
        {
            World_WebCut(w, 0);
            continue;
        }
        if (fabsf(along) > 40.f || fabsf(out) > 13.f)
            continue;
        sWorld.caught = i;
        PlaySound(SFX_WEB);
        PlaySound(NA_SE_PL_BODY_HIT);
        Pack_Voice(link, VOICE_SURPRISE);
        Pack_FloatText(&link->actor.focus.pos, "Stuck!", 0xf0f4f8ff, 1);
    }
    if (sWorld.caught < 0)
        return;
    w = &sWorld.webs[sWorld.caught];
    input = Wild_Input(play);
    /* Held where he hangs: only his arms are free */
    LINK_SPEED(link) = 0.f;
    Brawl_SetStick(input, 0, 0);
    Brawl_Release(input, A_BUTTON);
    along = (w->pos.x - link->actor.world.pos.x) * Math_SinS(w->yaw) + (w->pos.z - link->actor.world.pos.z) * Math_CosS(w->yaw);
    Pack_Push(Math_SinS(w->yaw) * along * 0.2f, Math_CosS(w->yaw) * along * 0.2f);
    if (!gPackEv.swung && !gPackEv.spin && !((input->press.button & B_BUTTON) && !Brawl_SwordOnB()))
        return;
    w->left--;
    PlaySound(NA_SE_IT_LASH);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_CONFETTI, 5, 3.f, 0xf0f4f8ff);
    if (w->left && !gPackEv.spin)
        return;
    World_WebCut(w, 0);
    sWorld.caught = -1;
}

static void World_DrawWebs(PlayState* play)
{
    WorldWeb* w;
    MtxF f;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < WEBS; ++i)
    {
        w = &sWorld.webs[i];
        if (!w->left || Brawl_Outside(play, &w->pos, 100.f))
            continue;
        k = w->age < 12 ? w->age / 12.f : 1.f;
        if (sWorld.caught == i)
            k += 0.05f * Math_SinS((s16)(sWorld.frames * 0x2800));
        K3_Frame(&f, &w->pos, 0, w->yaw, (s16)(i * 0x1700), 1.05f * k);
        K3_Model(K3M_COBWEB, &f, 0);
    }
}

/*
 * Overgrown: squares around him, each with its own plant or none
 */
static WorldPlant* World_PlantAt(int gx, int gz)
{
    int x;
    int z;

    x = gx % PLOTS;
    z = gz % PLOTS;
    return &sWorld.plants[(z < 0 ? z + PLOTS : z) * PLOTS + (x < 0 ? x + PLOTS : x)];
}

static void World_PlantPos(const WorldPlant* p, Vec3f* pos)
{
    u32 h;

    h = Wild_Hash(p->gx, p->gz, 7);
    pos->x = (p->gx + 0.5f) * PLOT + (f32)(s32)(h & 31) - 16.f;
    pos->y = p->y;
    pos->z = (p->gz + 0.5f) * PLOT + (f32)(s32)((h >> 5) & 31) - 16.f;
}

static void World_Plants(PlayState* play, Player* link)
{
    static const u8 kShots[] = { ACTORCAT_EXPLOSIVE };
    WorldPlant* p;
    Vec3f pos;
    f32 d;
    f32 reach;
    s16 diff;
    int gx;
    int gz;
    u32 h;

    if (!gChaosState.ctrl)
        return;
    if (sWorld.pricked)
        sWorld.pricked--;
    gx = Wild_Cell(link->actor.world.pos.x, PLOT);
    gz = Wild_Cell(link->actor.world.pos.z, PLOT);
    if (!sWorld.plotSet || gx != sWorld.plotX || gz != sWorld.plotZ)
    {
        /* What came into the square around him since he moved */
        for (int z = gz - PLOTS / 2; z <= gz + PLOTS / 2; ++z)
        {
            for (int x = gx - PLOTS / 2; x <= gx + PLOTS / 2; ++x)
            {
                p = World_PlantAt(x, z);
                if (sWorld.plotSet && p->gx == x && p->gz == z)
                    continue;
                p->gx = x;
                p->gz = z;
                p->age = 0;
                h = Wild_Hash(x, z, 3) % 100;
                p->kind = h < 38 ? 1 : h < 62 ? 2 : 0;
                if (!sWorld.plotSet && ABS(x - gx) <= 1 && ABS(z - gz) <= 1)
                    p->kind = 0;
                if (!p->kind)
                    continue;
                p->y = (s16)link->actor.world.pos.y;
                World_PlantPos(p, &pos);
                d = Brawl_FloorAt(play, &pos, 90.f);
                if (d < link->actor.world.pos.y - 150.f || d > link->actor.world.pos.y + 90.f)
                    p->kind = 0;
                p->y = (s16)d;
            }
        }
        if (!sWorld.plotSet)
        {
            PlaySound(NA_SE_EV_DIG_UP);
            Brawl_Quake(play, 3, 14);
        }
        sWorld.plotSet = 1;
        sWorld.plotX = gx;
        sWorld.plotZ = gz;
    }
    for (int i = 0; i < PLOTS * PLOTS; ++i)
    {
        p = &sWorld.plants[i];
        if (!p->kind || p->age == 255)
            continue;
        if (p->age < 20)
            p->age++;
        if (ABS(p->gx - gx) > 2 || ABS(p->gz - gz) > 2)
            continue;
        World_PlantPos(p, &pos);
        d = Wild_DistXZ(&pos, &link->actor.world.pos);
        if (fabsf(pos.y - link->actor.world.pos.y) > 90.f)
            continue;
        diff = Wild_Yaw(&link->actor.world.pos, &pos) - link->actor.shape.rot.y;
        reach = 0.f;
        if (link->meleeWeaponState && ABS(diff) < 0x3800)
            reach = 74.f;
        if (gPackEv.spin)
            reach = 88.f;
        h = d < reach;
        EACH_ACTOR(a, play, kShots[0])
        {
            if (a->id == ACTOR_EN_BOM && a->params != 0 && Wild_DistXZ(&a->world.pos, &pos) < 110.f)
                h = 1;
        }
        if (h)
        {
            p->age = 255;
            pos.y += 34.f;
            Pack_Burst(&pos, PART_CONFETTI, 10, 4.f, p->kind == 1 ? 0x70b840ff : 0x4c7030ff);
            PlaySound(NA_SE_IT_LASH);
            if (Pack_Rand(9) == 0)
                Pack_AddRupees(1);
            continue;
        }
        if (d > 32.f || p->age < 6)
            continue;
        /* In the way */
        Brawl_Push(link, Wild_Yaw(&pos, &link->actor.world.pos), Wild_Clamp((32.f - d) * 0.5f, 1.f, 8.f));
        if (p->kind == 2 && !sWorld.pricked && link->invincibilityTimer == 0)
        {
            sWorld.pricked = FPS;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
            Pack_FloatText(&link->actor.focus.pos, "Ouch!", 0xff9080ff, 1);
        }
    }
}

static void World_DrawPlants(PlayState* play)
{
    WorldPlant* p;
    MtxF f;
    Vec3f pos;
    f32 k;
    u32 h;

    K3_Begin(play, 0);
    for (int i = 0; i < PLOTS * PLOTS; ++i)
    {
        p = &sWorld.plants[i];
        if (!p->kind || p->age == 255)
            continue;
        World_PlantPos(p, &pos);
        if (Brawl_Outside(play, &pos, 90.f))
            continue;
        h = Wild_Hash(p->gx, p->gz, 11);
        k = p->age / 20.f;
        k = k < 0.7f ? k * 1.6f : 1.12f - (k - 0.7f) * 0.4f;
        K3_Frame(&f, &pos, 0, (s16)h, (s16)(Math_SinS((s16)(sWorld.frames * 0x260 + h)) * 0x200), 0.85f + (h & 15) * 0.02f);
        K3_ModelR(p->kind == 1 ? K3M_GIANT_WEED : K3M_THORN_VINE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, k, 1.f, 0);
    }
}

/*
 * The hooks
 */
static int World_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_RISING_FLOOD:
        return World_CanSwim(link) && !(link->stateFlags1 & P1_WATER) && play->colCtx.colHeader && play->colCtx.colHeader->numWaterBoxes <= MAX_POOLS;
    case CHAOS_TIDAL_WAVE:
    case CHAOS_CRUSHING_WALLS:
        return !(link->stateFlags1 & P1_WATER);
    }
    return 1;
}

static void World_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_TIDAL_WAVE:
        sWorld.waveOn = 0;
        sWorld.waveWait = 4 * FPS;
        break;
    case CHAOS_CRUSHING_WALLS:
        sWorld.wallWait = FPS;
        sWorld.wallShut = 0;
        break;
    case CHAOS_RISING_FLOOD:
        World_FloodOut(play);
        break;
    case CHAOS_GIANT_FOOT:
        sWorld.footSet = sWorld.flat = 0;
        break;
    case CHAOS_FIREFLY_NIGHT:
        sWorld.fliesSet = 0;
        break;
    case CHAOS_COBWEBS:
        memset(sWorld.webs, 0, sizeof(sWorld.webs));
        sWorld.caught = -1;
        sWorld.webWait = 0;
        break;
    case CHAOS_OVERGROWN:
        sWorld.plotSet = 0;
        sWorld.pricked = 0;
        break;
    }
}

static void World_End(PlayState* play, int effect)
{
    if (effect == CHAOS_RISING_FLOOD)
        World_FloodOut(play);
}

static void World_NewScene(void)
{
    /* (The scene's own collision went with it) */
    sWorld.poolsOf = NULL;
    sWorld.floodSet = 0;
    sWorld.waveOn = 0;
    if (sWorld.waveWait < 3 * FPS)
        sWorld.waveWait = 3 * FPS;
    sWorld.wallShut = 0;
    sWorld.wallWait = 2 * FPS;
    sWorld.footSet = sWorld.flat = sWorld.fliesSet = sWorld.plotSet = 0;
    memset(sWorld.webs, 0, sizeof(sWorld.webs));
    sWorld.caught = -1;
}

static void World_Update(PlayState* play, Player* link)
{
    sWorld.frames++;
    if (World_On(CHAOS_TIDAL_WAVE))
        World_Wave(play, link);
    if (World_On(CHAOS_CRUSHING_WALLS))
        World_Walls(play, link);
    if (World_On(CHAOS_RISING_FLOOD))
        World_Flood(play, link);
    if (World_On(CHAOS_GIANT_FOOT))
        World_Foot(play, link);
    if (World_On(CHAOS_FIREFLY_NIGHT))
        World_Flies(play, link);
    if (World_On(CHAOS_COBWEBS))
        World_Webs(play, link);
    if (World_On(CHAOS_OVERGROWN))
        World_Plants(play, link);
}

/* Not to be thrown away while the water is ours */
static int World_Busy(void)
{
    return sWorld.poolsOf != NULL;
}

static void World_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (World_On(CHAOS_CRUSHING_WALLS) && !sWorld.wallWait)
        World_DrawWalls(play, link);
    if (World_On(CHAOS_GIANT_FOOT) && sWorld.footSet)
        World_DrawFoot(play);
    if (World_On(CHAOS_COBWEBS))
        World_DrawWebs(play);
    if (World_On(CHAOS_OVERGROWN) && sWorld.plotSet)
        World_DrawPlants(play);
    if (World_On(CHAOS_TIDAL_WAVE) && sWorld.waveOn)
        World_DrawWave(play);
    if (World_On(CHAOS_RISING_FLOOD) && sWorld.floodSet)
        World_DrawFlood(play, link);
}

static void World_DrawUnder(PlayState* play, Gfx** dl)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link && World_On(CHAOS_FIREFLY_NIGHT) && sWorld.fliesSet)
        World_DrawNight(play, link, dl);
}

const ChaosPart kWildWorld = {
    .canPick    = World_CanPick,
    .start      = World_Start,
    .end        = World_End,
    .busy       = World_Busy,
    .update     = World_Update,
    .newScene   = World_NewScene,
    .linkMatrix = World_LinkMatrix,
    .drawWorld  = World_DrawWorld,
    .drawUnder  = World_DrawUnder,
};
