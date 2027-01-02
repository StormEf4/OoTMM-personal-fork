/*
 * Fork: Chaos Mode's "Show" packs (see show_local.h): what comes from
 * other games. Minecraft's creeper, Tetris, Breath of the Wild's breaking
 * swords, Doom's face, Halo's Grunt Birthday Party, Hotline Miami, Kirby's
 * inhale, a Pokemon battle, Sonic's rings, Smash's Smash Ball, Animal
 * Crossing's loan, Getting Over It and QWOP.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "show_local.h"

#define CREEPER_SPEED   2.2f
#define CREEPER_FUSE    (3 * FPS / 2)
#define CREEPER_WAIT    (3 * FPS)
#define GRID_W          20
#define GRID_H          15
#define CELL            16
#define TETRIS_FALL     4               /* Frames a piece takes to fall one row */
#define DUR_WARN        15
#define DUR_BREAK       20
#define KIRBY_RANGE     240.f
#define STAR_LIFE       45
#define STAR_SPEED      14.f
#define LOAN            500
#define TURN_STEP       0x0600

/* Tetris pieces: four cells each, (column, row) */
static const s8 kPieces[7][4][2] = {
    { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } },     /* I */
    { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } },     /* O */
    { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 1, 1 } },     /* T */
    { { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } },     /* S */
    { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } },     /* Z */
    { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },     /* J */
    { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },     /* L */
};

static const u32 kPieceColors[8] = {
    0, 0x30e0e0ff, 0xf0e030ff, 0xb040e0ff, 0x40e040ff, 0xe04040ff, 0x4060f0ff, 0xf09030ff,
};

enum
{
    BATTLE_NONE,
    BATTLE_INTRO,
    BATTLE_MENU,
    BATTLE_FIGHT,
    BATTLE_FOE,
    BATTLE_RUN,
    BATTLE_WON,
};

static struct
{
    /* Creeper */
    u8          creeperOn;
    Vec3f       creeper;
    u8          fuse;
    u16         creeperWait;
    u8          stuck;
    /* Tetris */
    u8          grid[GRID_H][GRID_W];
    s8          cells[4][2];
    s8          pieceX;
    s8          pieceY;
    u8          piece;
    u8          pieceOn;
    u8          fall;
    u8          clearFlash;
    /* Weapon Durability */
    u8          durHits;
    u8          broken;
    /* Doom Face */
    u8          grin;
    u8          ouch;
    /* Hotline Mode */
    u16         hotTicks;
    /* Kirby */
    u8          mouthful;
    u8          inhaling;
    Vec3f       star;
    s16         starYaw;
    u8          starLife;
    /* Battle Screen */
    u8          battle;
    Actor*      foe;
    u8          foeMax;
    u8          battleTimer;
    u8          cursor;
    s8          lastStickY;
    u8          battleWait;
    u8          foeDown;
    /* Smash Ball */
    Vec3f       ball;
    s16         ballAngle;
    u8          ballHits;
    u8          ballWait;
    u8          ballSet;
    /* Nook Loan */
    s16         debt;
    /* QWOP */
    u8          lastLeg;
    u8          legFlash[2];
    u8          presses[6];
    u8          pressCount;
}
sGames;

static Input* Games_Input(PlayState* play)
{
    return &play->state.input[0];
}

static const char* Games_Name(s16 id)
{
    switch (id)
    {
    case ACTOR_EN_FIREFLY:  return "KEESE";
    case ACTOR_EN_SKB:      return "STALCHILD";
    case ACTOR_EN_WF:       return "WOLFOS";
    case ACTOR_EN_TITE:     return "TEKTITE";
    case ACTOR_EN_BB:       return "BUBBLE";
    case ACTOR_EN_RD:       return "REDEAD";
    case ACTOR_EN_DEKUBABA: return "DEKU BABA";
    case ACTOR_EN_ST:       return "SKULLTULA";
    case ACTOR_EN_RR:       return "LIKE LIKE";
    case ACTOR_EN_SB:       return "SHELL BLADE";
    case ACTOR_EN_CROW:     return "GUAY";
#if defined(GAME_OOT)
    case ACTOR_EN_DODOJR:   return "BABY DODONGO";
#else
    case ACTOR_EN_SLIME:    return "CHUCHU";
    case ACTOR_EN_BAT:      return "BAD BAT";
    case ACTOR_EN_MKK:      return "BOE";
#endif
    }
    return "MONSTER";
}

/* A point moved along the floor, never through a wall */
static int Games_StepPos(PlayState* play, Vec3f* pos, const Vec3f* to, f32 speed)
{
    Vec3f next;
    f32 d;
    f32 y;

    d = Math_Vec3f_DistXZ(pos, (Vec3f*)to);
    if (d < 1.f)
        return 0;
    if (speed > d)
        speed = d;
    next = *pos;
    next.x += (to->x - pos->x) * speed / d;
    next.z += (to->z - pos->z) * speed / d;
    y = Show_FloorAt(play, &next, 40.f);
    if (y < pos->y - 60.f || y > pos->y + 40.f || Show_Blocked(play, pos, &next))
        return 0;
    next.y = y;
    *pos = next;
    return 1;
}

static int Games_InFront(Player* link, const Vec3f* pos, f32 range, s16 cone)
{
    s16 diff;

    if (Math_Vec3f_DistXZ(&link->actor.world.pos, (Vec3f*)pos) > range)
        return 0;
    diff = Math_Vec3f_Yaw(&link->actor.world.pos, (Vec3f*)pos) - link->actor.shape.rot.y;
    return ABS(diff) < cone;
}

/*
 * Creeper
 */
static int Games_CreeperPlace(PlayState* play, Player* link, f32 dist)
{
    Vec3f pos;
    f32 y;
    s16 yaw;

    for (int i = 0; i < 10; ++i)
    {
        yaw = (s16)Rand_Next();
        pos = link->actor.world.pos;
        pos.x += dist * Math_SinS(yaw);
        pos.z += dist * Math_CosS(yaw);
        y = Show_FloorAt(play, &pos, 100.f);
        if (y < BGCHECK_Y_MIN + 1.f || fabsf(y - link->actor.world.pos.y) > 150.f)
            continue;
        pos.y = y;
        if (Show_Blocked(play, &link->actor.world.pos, &pos))
            continue;
        sGames.creeper = pos;
        sGames.creeperOn = 1;
        sGames.fuse = 0;
        sGames.stuck = 0;
        return 1;
    }
    return 0;
}

static void Games_Creeper(PlayState* play, Player* link)
{
    f32 d;

    if (!gChaosState.ctrl)
        return;
    if (!sGames.creeperOn)
    {
        if (sGames.creeperWait)
            sGames.creeperWait--;
        else if (!Games_CreeperPlace(play, link, 450.f) && !Games_CreeperPlace(play, link, 250.f))
            sGames.creeperWait = FPS;
        return;
    }
    d = Math_Vec3f_DistXZ(&sGames.creeper, &link->actor.world.pos);
    /* A sword hit gets rid of it */
    if (gPackEv.swung && Games_InFront(link, &sGames.creeper, 90.f, 0x3800))
    {
        Vec3f puff = sGames.creeper;
        puff.y += 15.f;
        for (int i = 0; i < 8; ++i)
        {
            Vec3f vel = { Pack_RandF(-2.f, 2.f), Pack_RandF(1.f, 3.f), Pack_RandF(-2.f, 2.f) };
            Pack_Particle(&puff, &vel, PART_SMOKE, 25, 0xd0d0d0c0);
        }
        Actor_PlaySfx(&link->actor, SFX_STRIKE);
        sGames.creeperOn = 0;
        sGames.creeperWait = CREEPER_WAIT;
        return;
    }
    if (sGames.fuse)
    {
        if (d > 170.f)
            sGames.fuse = 0;
        else if (++sGames.fuse >= CREEPER_FUSE)
        {
            Pack_Explode(play, &sGames.creeper);
            sGames.creeperOn = 0;
            sGames.creeperWait = CREEPER_WAIT;
        }
        else
            PlaySound(SFX_FUSE);
        return;
    }
    if (d < 70.f)
    {
        sGames.fuse = 1;
        return;
    }
    if (Games_StepPos(play, &sGames.creeper, &link->actor.world.pos, CREEPER_SPEED))
        sGames.stuck = 0;
    else if (++sGames.stuck > 2 * FPS)
        Games_CreeperPlace(play, link, 250.f);
}

/* The Hiss Bulb, a plant that walks (its model CREEPER_PX times its size), coming at
 * Link; it swells and flashes white as its fuse burns */
#define CREEPER_PX      2.2f

static void Games_DrawCreeper(PlayState* play)
{
    /* Its roots: where each comes out of it, and which way it points */
    static const struct { f32 x, z; s16 yaw; } kRoots[] = {
        { 3.6f, 3.4f, 0x1c00 }, { -3.6f, 3.4f, -0x1c00 }, { 3.6f, -3.2f, 0x6400 }, { -3.6f, -3.2f, -0x6400 },
    };
    Player* link;
    MtxF f;
    Vec3f fire;
    f32 swell;
    f32 fuse;
    s16 step;
    u32 color;

    if (!sGames.creeperOn)
        return;
    link = GET_PLAYER(play);
    if (!link)
        return;
    fuse = (f32)sGames.fuse / CREEPER_FUSE;
    /* It swells and trembles before it bursts; it rocks as it walks */
    step = (s16)(gChaosState.ticks * 0x1400);
    swell = 1.f + 0.3f * fuse + (sGames.fuse ? 0.03f * Math_SinS((s16)(gChaosState.ticks * 0x5000)) : 0.f);
    K3_Frame(&f, &sGames.creeper, 0, Math_Vec3f_Yaw(&sGames.creeper, &link->actor.world.pos),
        sGames.fuse ? 0 : (s16)(Math_SinS(step) * 0x300), CREEPER_PX * swell);
    color = (sGames.fuse && ((sGames.fuse >> 2) & 1)) ? 0xfff0e0ff : 0xb04890ff;
    K3_Model(K3M_HISSBULB, &f, color);
    for (int i = 0; i < ARRAY_COUNT(kRoots); ++i)
    {
        /* In turn: across from each other together */
        K3_ModelR(K3M_HISS_ROOT, &f, kRoots[i].x, 5.4f, kRoots[i].z,
            sGames.fuse ? 0 : (s16)(Math_SinS((s16)(step + ((i == 1 || i == 2) ? 0x8000 : 0))) * 0x1000), kRoots[i].yaw, 0, 1.f, 1.f, 1.f, 0);
    }
    if (sGames.fuse)
    {
        /* What burns in its mouth */
        K3_Glow(1);
        K3_Part(K3_BALL, &f, 0.f, 23.f, 0.f, 3.f + 4.f * fuse, 4.f + 6.f * fuse, 3.f + 4.f * fuse, (gChaosState.ticks & 2) ? 0xffe060ff : 0xff8020ff);
        fire = sGames.creeper;
        fire.y += 25.f;
        K3_Begin(play, 1);
        K3_Halo(&fire, 24.f + 50.f * fuse, (gChaosState.ticks & 2) ? 0xffc040c0 : 0xff7020c0);
        K3_Begin(play, 0);
    }
}

/*
 * Tetris Blocks
 */
static int Games_Fits(s8 px, s8 py)
{
    int x;
    int y;

    for (int i = 0; i < 4; ++i)
    {
        x = px + sGames.cells[i][0];
        y = py + sGames.cells[i][1];
        if (x < 0 || x >= GRID_W || y >= GRID_H)
            return 0;
        if (y >= 0 && sGames.grid[y][x])
            return 0;
    }
    return 1;
}

static void Games_NewPiece(void)
{
    s8 c[4][2];
    s8 t;
    int turns;
    int bestX;
    int bestY;
    int y;

    sGames.piece = Pack_Rand(7);
    for (int i = 0; i < 4; ++i)
    {
        c[i][0] = kPieces[sGames.piece][i][0];
        c[i][1] = kPieces[sGames.piece][i][1];
    }
    /* Turned a random number of times */
    turns = Pack_Rand(4);
    for (int k = 0; k < turns; ++k)
    {
        for (int i = 0; i < 4; ++i)
        {
            t = c[i][0];
            c[i][0] = 3 - c[i][1];
            c[i][1] = t;
        }
    }
    for (int i = 0; i < 4; ++i)
    {
        sGames.cells[i][0] = c[i][0];
        sGames.cells[i][1] = c[i][1];
    }
    /* Dropped where it lands lowest (a random column when it's a tie), so rows fill up */
    bestX = -1;
    bestY = -1;
    for (int x = -3; x < GRID_W; ++x)
    {
        if (!Games_Fits(x, -4))
            continue;
        y = -4;
        while (Games_Fits(x, y + 1))
            y++;
        if (y > bestY || (y == bestY && Pack_Rand(3) == 0))
        {
            bestY = y;
            bestX = x;
        }
    }
    if (bestX < -3 || bestY < 2)
    {
        /* Full enough: no more */
        sGames.pieceOn = 0;
        return;
    }
    sGames.pieceX = bestX;
    sGames.pieceY = -4;
    sGames.pieceOn = 1;
}

static void Games_Lock(void)
{
    int full;
    int x;
    int y;

    for (int i = 0; i < 4; ++i)
    {
        x = sGames.pieceX + sGames.cells[i][0];
        y = sGames.pieceY + sGames.cells[i][1];
        if (y >= 0 && y < GRID_H && x >= 0 && x < GRID_W)
            sGames.grid[y][x] = sGames.piece + 1;
    }
    PlaySound(SFX_CURSOR);
    for (y = GRID_H - 1; y >= 0; --y)
    {
        full = 1;
        for (x = 0; x < GRID_W; ++x)
        {
            if (!sGames.grid[y][x])
            {
                full = 0;
                break;
            }
        }
        if (!full)
            continue;
        for (int r = y; r > 0; --r)
            memcpy(sGames.grid[r], sGames.grid[r - 1], GRID_W);
        memset(sGames.grid[0], 0, GRID_W);
        sGames.clearFlash = 10;
        PlaySound(NA_SE_SY_CORRECT_CHIME);
        y++;
    }
    sGames.pieceOn = 0;
}

static void Games_Tetris(PlayState* play)
{
    if (sGames.clearFlash)
        sGames.clearFlash--;
    if (!sGames.pieceOn)
    {
        Games_NewPiece();
        return;
    }
    if (++sGames.fall < TETRIS_FALL)
        return;
    sGames.fall = 0;
    if (Games_Fits(sGames.pieceX, sGames.pieceY + 1))
        sGames.pieceY++;
    else
        Games_Lock();
}

/* One layer of a block: its black edge, its shaded face, its lit top left, its
 * dark foot. Layer by layer, so the drawing state changes as little as can be */
static void Games_Cell(Gfx** dl, int layer, int x, int y, u32 color)
{
    x *= CELL;
    y *= CELL;
    switch (layer)
    {
    case 0:
        Art_Fill(dl, x, y, x + CELL, y + CELL, 0x101018ff);
        break;
    case 1:
        Art_Gradient(dl, x + 1, y + 1, x + CELL - 1, y + CELL - 1, Art_Shade(color, 0.3f), Art_Shade(color, -0.3f));
        break;
    case 2:
        Art_Fill(dl, x + 1, y + 1, x + CELL - 1, y + 2.5f, 0xffffff90);
        Art_Fill(dl, x + 1, y + 2.5f, x + 2.5f, y + CELL - 1, 0xffffff60);
        break;
    case 3:
        Art_Fill(dl, x + 2.5f, y + CELL - 2.5f, x + CELL - 1, y + CELL - 1, 0x00000070);
        Art_Fill(dl, x + CELL - 2.5f, y + 2.5f, x + CELL - 1, y + CELL - 2.5f, 0x00000040);
        break;
    }
}

static void Games_DrawTetris(PlayState* play, Gfx** dl)
{
    int x;
    int y;

    if (!Pack_Room(dl, 1600))
        return;
    for (int layer = 0; layer < 4; ++layer)
    {
        for (y = 0; y < GRID_H; ++y)
        {
            for (x = 0; x < GRID_W; ++x)
            {
                if (sGames.grid[y][x])
                    Games_Cell(dl, layer, x, y, sGames.clearFlash ? 0xffffffff : kPieceColors[sGames.grid[y][x]]);
            }
        }
        for (int i = 0; sGames.pieceOn && i < 4; ++i)
        {
            y = sGames.pieceY + sGames.cells[i][1];
            if (y >= 0)
                Games_Cell(dl, layer, sGames.pieceX + sGames.cells[i][0], y, kPieceColors[sGames.piece + 1]);
        }
    }
}

/*
 * Weapon Durability
 */
static void Games_Durability(PlayState* play, Player* link)
{
    if (sGames.broken)
    {
        if (Show_SwordOnB())
            Show_Release(Games_Input(play), B_BUTTON);
        return;
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        if (!gPackEv.swordHit[i])
            continue;
        sGames.durHits++;
        if (sGames.durHits == DUR_WARN)
        {
            Show_Banner("Your sword is badly damaged", 0xffc040ff, 2 * FPS);
            PlaySound(NA_SE_SY_ERROR);
        }
        if (sGames.durHits >= DUR_BREAK)
        {
            sGames.broken = 1;
            Show_Banner("Your sword broke!", 0xff4040ff, 2 * FPS);
            Actor_PlaySfx(&link->actor, NA_SE_EV_ICE_BROKEN);
            break;
        }
    }
}

static void Games_DrawDurability(PlayState* play, Gfx** dl)
{
    int left;

    if (sGames.broken)
    {
        Art_Glow(dl, 160, 46, 40, 0xff202060);
        Pack_TextCentered(dl, 160, 40, "BROKEN", 0xff5050ff);
        return;
    }
    left = DUR_BREAK - sGames.durHits;
    /* Nearly gone: it blinks */
    if (left <= 5 && (gChaosState.ticks & 8))
        Art_Glow(dl, 160, 46, 44, 0xff202070);
    /* Set in steel, a sword's hilt at its left */
    Art_Board(dl, ART_STEEL, 104, 37, 201, 55, 0x505868e0, 0x1c2028e0, 0xb0b8c8ff);
    Art_Taper(dl, 118, 41, 1.4f, 0.8f, 10, -6, 0xffffffff, 0xb0bccc00 | 0xff);
    Art_Line(dl, 110, 46, 116, 51, 2.f, 0xd8a838ff);
    Art_Line(dl, 112, 49, 109, 52, 2.2f, 0x4860d0ff);
    Art_Bar(dl, 124, 41, 196, 51, (f32)left / DUR_BREAK, (left > 10) ? 0x40e040ff : (left > 5) ? 0xf0d020ff : 0xff4040ff);
}

/*
 * Doom Face
 */
static void Games_Doom(PlayState* play, Player* link)
{
    if (sGames.grin)
        sGames.grin--;
    if (sGames.ouch)
        sGames.ouch--;
    if (gPackEv.kills)
        sGames.grin = 2 * FPS;
    if (gPackEv.hit)
        sGames.ouch = FPS / 2;
}

static void Games_DoomNumber(Gfx** dl, int cx, const char* str, const char* label)
{
    Art_Text(dl, cx - Art_TextWidth(str, 24.f) * 0.5f, 203, str, 0xe02018ff, 24.f, ART_TITLE);
    Art_Text(dl, cx - Art_TextWidth(label, 10.f) * 0.5f, 228, label, 0xe8e0d0ff, 10.f, ART_SHADOW);
}

static void Games_DrawDoom(PlayState* play, Gfx** dl)
{
    /* Where he bleeds, more of them the lower his health: x, y, how far it runs */
    static const u8 kBlood[4][3] = { { 152, 212, 8 }, { 169, 222, 9 }, { 157, 226, 9 }, { 172, 210, 14 } };
    char buf[12];
    s16 health;
    s16 max;
    int pct;
    int mood;
    int blood;
    u32 h;

    health = gSave.info.playerData.health;
    max = gSave.info.playerData.healthCapacity;
    pct = max ? health * 100 / max : 0;
    /* The bar: speckled stone with a lit edge, split by grooves */
    Art_Gradient(dl, 0, 204, SCREEN_W, SCREEN_H, 0x908880ff, 0x3c3834ff);
    Art_Flow(dl, ART_STEEL, 0, 206, SCREEN_W, SCREEN_H, 3.f, 5.f, 0.9f, 0x00000070);
    Art_Flow(dl, ART_PAPER, 0, 206, SCREEN_W, SCREEN_H, 9.f, 0.f, 0.7f, 0xffffff28);
    for (int i = 0; i < 40; ++i)
    {
        h = (u32)i * 2654435761u;
        Art_Fill(dl, h % SCREEN_W, 206 + (h >> 12) % 33, h % SCREEN_W + 2 + (i & 1), 207 + (h >> 12) % 33, i < 20 ? 0x00000048 : 0xffffff28);
    }
    for (int i = 0; i < 4; ++i)
        Art_Screw(dl, (i & 1) ? SCREEN_W - 7 : 7, (i & 2) ? 233 : 212, 2.4f);
    Art_Fill(dl, 0, 203, SCREEN_W, 204, 0x181614ff);
    Art_Fill(dl, 0, 204, SCREEN_W, 206, 0xb8b0a4ff);
    for (int i = 0; i < 2; ++i)
    {
        Art_Fill(dl, i ? 183 : 135, 206, i ? 185 : 137, SCREEN_H, 0x201c18ff);
        Art_Fill(dl, i ? 185 : 134, 206, i ? 186 : 135, SCREEN_H, 0xa8a094ff);
    }
    Art_Gradient(dl, 137, 206, 183, SCREEN_H, 0x141010ff, 0x3c2c24ff);
    Show_Number(buf, pct);
    Show_Cat(buf, "%");
    Games_DoomNumber(dl, 67, buf, "HEALTH");
    Show_Number(buf, gSave.info.playerData.rupees);
    Games_DoomNumber(dl, 253, buf, "RUPEES");
    mood = sGames.grin ? FACE_GRIN : sGames.ouch ? FACE_SHOCK : (pct < 25) ? FACE_HURT : FACE_CALM;
    Show_Face(dl, 160, 224, 28, mood);
    blood = (pct >= 80) ? 0 : (pct >= 60) ? 1 : (pct >= 40) ? 2 : (pct >= 20) ? 3 : 4;
    for (int i = 0; i < blood; ++i)
    {
        Art_Oval(dl, kBlood[i][0], kBlood[i][1], 3.2f, 2.f, 0x980000ff);
        Art_Oval(dl, kBlood[i][0], kBlood[i][1] + kBlood[i][2] * 0.5f, 1.4f, kBlood[i][2] * 0.5f, 0xa80000ff);
        Art_Badge(dl, ART_BALL, kBlood[i][0], kBlood[i][1] + kBlood[i][2], 2.4f, 0xf01818ff);
    }
}

/*
 * Grunt Birthday Party
 */
static void Games_Party(PlayState* play, Player* link)
{
    for (int i = 0; i < gPackEv.kills && i < PACK_HITS; ++i)
    {
        Pack_Confetti(&gPackEv.killPos[i], 30, 6.f);
        Pack_FloatText(&gPackEv.killPos[i], "YAY!", kPackColors[Pack_Rand(8)], 1);
        PlaySound(NA_SE_SY_CORRECT_CHIME);
    }
}

/*
 * Hotline Mode
 */
static void Games_Hotline(PlayState* play, Player* link)
{
    sGames.hotTicks++;
    if (!gChaosState.ctrl)
        return;
    /* One hit and it's over: for the enemies... */
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a) && a->colChkInfo.damage)
            a->colChkInfo.damage = 0xff;
    }
    /* ...and for Link */
    Show_LethalHit(link);
}

static void Games_HotlinePreDraw(PlayState* play)
{
    View* view;
    Vec3f f;
    Vec3f r;
    Vec3f up;
    f32 len;
    f32 a;

    Pack_Mono(0xff32be78, 0);
    /* The camera rocks: its up turns around the way it looks */
    view = Show_View(play);
    f.x = view->at.x - view->eye.x;
    f.y = view->at.y - view->eye.y;
    f.z = view->at.z - view->eye.z;
    up = view->up;
    r.x = f.y * up.z - f.z * up.y;
    r.y = f.z * up.x - f.x * up.z;
    r.z = f.x * up.y - f.y * up.x;
    len = sqrtf(r.x * r.x + r.y * r.y + r.z * r.z);
    if (len < 0.001f)
        return;
    a = Math_SinS((s16)(sGames.hotTicks * 0x2c0)) * 0.22f;
    view->up.x = up.x * cosf(a) + r.x / len * sinf(a);
    view->up.y = up.y * cosf(a) + r.y / len * sinf(a);
    view->up.z = up.z * cosf(a) + r.z / len * sinf(a);
}

static void Games_DrawHotline(PlayState* play, Gfx** dl)
{
    u32 a;
    f32 dx;

    /* Neon bands breathing at the top and the bottom, dark lines over them */
    a = 0x60 + (int)(Math_SinS((s16)(sGames.hotTicks * 0x600)) * 32.f);
    Art_Gradient(dl, 0, 0, SCREEN_W, 40, 0x00f0e000 | a, 0xff209000);
    Art_Gradient(dl, 0, 196, SCREEN_W, SCREEN_H, 0x8020ff00, 0xff30b000 | a);
    for (int y = 0; y < 12; ++y)
        Art_Fill(dl, 0, y < 6 ? y * 5 : 180 + y * 5, SCREEN_W, (y < 6 ? y * 5 : 180 + y * 5) + 1, 0x00000040);
    if ((sGames.hotTicks % 60) < 40)
    {
        dx = 1.5f + Math_SinS((s16)(sGames.hotTicks * 0x900)) * 1.f;
        Art_Glow(dl, 62, 222, 60, 0xff208050);
        Art_Text(dl, 10 + dx, 210, "ONE HIT", 0x00f0e0c0, 26.f, 0);
        Art_Text(dl, 10 - dx, 210, "ONE HIT", 0xff40c0ff, 26.f, ART_TITLE);
    }
}

/*
 * Kirby Inhale
 */
static int Games_Small(Actor* a)
{
    if (a->category == ACTORCAT_ENEMY)
        return Pack_LiveEnemy(a) && a->colChkInfo.health <= 6;
    return a->id == ACTOR_OBJ_TSUBO || a->id == ACTOR_EN_KUSA || a->id == ACTOR_EN_ISHI;
}

static void Games_Kirby(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Input* input;
    Vec3f mouth;
    Vec3f vel;
    Vec3f next;
    Actor* hit;
    f32 d;

    input = Games_Input(play);
    if (!gChaosState.ctrl)
        return;
    sGames.inhaling = 0;
    mouth = link->actor.world.pos;
    mouth.y += 25.f;

    if (sGames.mouthful)
    {
        if (input->press.button & B_BUTTON)
        {
            /* Out comes a star */
            sGames.mouthful = 0;
            sGames.star = mouth;
            sGames.star.x += 25.f * Math_SinS(link->actor.shape.rot.y);
            sGames.star.z += 25.f * Math_CosS(link->actor.shape.rot.y);
            sGames.starYaw = link->actor.shape.rot.y;
            sGames.starLife = STAR_LIFE;
            PlaySound(SFX_STAR);
        }
    }
    else if (input->cur.button & B_BUTTON)
    {
        sGames.inhaling = 1;
        Actor_PlaySfx(&link->actor, SFX_LOOP(NA_SE_EV_WIND_TRAP));
        for (int c = 0; c < (int)ARRAY_COUNT(kCats) && !sGames.mouthful; ++c)
        {
            for (Actor* a = play->actorCtx.actors[kCats[c]].first; a; a = a->next)
            {
                if (!a->update || !a->draw || a == link->heldActor || !Games_Small(a)
                    || !Games_InFront(link, &a->world.pos, KIRBY_RANGE, 0x2800))
                    continue;
                if (a->category == ACTORCAT_ENEMY)
                    Show_Hold(a);
                d = Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos);
                if (d < 40.f)
                {
                    /* Gulp */
                    Actor_Kill(a);
                    sGames.mouthful = 1;
                    Actor_PlaySfx(&link->actor, SFX_POP);
                    break;
                }
                Show_StepToward(play, a, &link->actor.world.pos, 6.f);
            }
        }
        /* The wind, in front */
        vel.x = -3.f * Math_SinS(link->actor.shape.rot.y);
        vel.y = 0.f;
        vel.z = -3.f * Math_CosS(link->actor.shape.rot.y);
        next = mouth;
        next.x += Pack_RandF(60.f, 160.f) * Math_SinS(link->actor.shape.rot.y) + Pack_RandF(-30.f, 30.f);
        next.z += Pack_RandF(60.f, 160.f) * Math_CosS(link->actor.shape.rot.y) + Pack_RandF(-30.f, 30.f);
        Pack_Particle(&next, &vel, PART_BUBBLE, 20, 0xe0f0ffa0);
    }
    /* No sword while it lasts: B is the mouth */
    Show_Release(input, B_BUTTON);

    if (sGames.starLife)
    {
        sGames.starLife--;
        next = sGames.star;
        next.x += STAR_SPEED * Math_SinS(sGames.starYaw);
        next.z += STAR_SPEED * Math_CosS(sGames.starYaw);
        hit = Show_NearestEnemy(play, &next, 45.f);
        if (hit || Show_Blocked(play, &sGames.star, &next) || !sGames.starLife)
        {
            if (hit)
                Show_ShootAt(play, hit, 30.f, ARROW_PLAIN);
            Pack_Confetti(&sGames.star, 12, 4.f);
            Actor_PlaySfx(&link->actor, SFX_STRIKE);
            sGames.starLife = 0;
            return;
        }
        sGames.star = next;
    }
}

/* The spat-out star: a 3D star spinning as it flies, a fainter one behind */
static void Games_DrawStar(PlayState* play)
{
    MtxF f;
    Vec3f trail;
    s16 spin;

    spin = (s16)(sGames.starLife * 0x1c00);
    K3_Begin(play, 0);
    K3_Frame(&f, &sGames.star, 0, sGames.starYaw, spin, 1.f);
    K3_Model(K3M_WISH_STAR, &f, 0xffd028ff);
    K3_Begin(play, 1);
    K3_Glow(1);
    trail = sGames.star;
    trail.x -= 18.f * Math_SinS(sGames.starYaw);
    trail.z -= 18.f * Math_CosS(sGames.starYaw);
    K3_Frame(&f, &trail, 0, sGames.starYaw, (s16)(spin - 0x1800), 1.f);
    K3_ModelR(K3M_WISH_STAR, &f, 0.f, 0.f, 0.f, 0, 0, 0, 0.66f, 0.66f, 0.66f, 0xffd02870);
    K3_Halo(&sGames.star, 70.f, 0xffe060a0);
}

static void Games_DrawKirby(PlayState* play, Gfx** dl)
{
    const char* text;

    /* Pink candy, a star on it */
    text = sGames.mouthful ? "Mouthful!  " ART_B " spit a star" : "Hold " ART_B " to inhale";
    Art_Panel(dl, 6, 183, 32 + Art_TextWidth(text, 13.f), 203, 0xffb0d8f0, 0xc84890f0, 0xffffffff);
    Art_Flow(dl, ART_DOTS, 8, 185, 30 + Art_TextWidth(text, 13.f), 201, 0.f, 0.f, 0.8f, 0xffffff28);
    Art_Badge(dl, ART_STAR, 18, 193, 9, 0xffe860ff);
    Art_Text(dl, 28, 186, text, 0xffffffff, 13.f, ART_SHADOW);
}

/*
 * Battle Screen
 */
static void Games_BattleEnd(PlayState* play, int wait)
{
    sGames.battle = BATTLE_NONE;
    sGames.battleWait = wait;
    if (sGames.foe && Show_EnemyOk(play, sGames.foe))
    {
        sGames.foe->freezeTimer = 0;
        if (sGames.foeDown)
            Show_Defeat(play, sGames.foe, ARROW_PLAIN);
    }
    sGames.foe = NULL;
    sGames.foeDown = 0;
}

static void Games_Battle(PlayState* play, Player* link)
{
    Input* input;
    Actor* a;
    s8 stick;

    input = Games_Input(play);
    if (sGames.battle == BATTLE_NONE)
    {
        if (sGames.battleWait)
            sGames.battleWait--;
        if (!gChaosState.ctrl || sGames.battleWait || Pack_Taken())
            return;
        a = Show_NearestEnemy(play, &link->actor.world.pos, 60.f);
        if (!a)
            return;
        sGames.battle = BATTLE_INTRO;
        sGames.foe = a;
        sGames.foeMax = a->colChkInfo.health ? a->colChkInfo.health : 1;
        sGames.foeDown = 0;
        sGames.battleTimer = 50;
        sGames.cursor = 0;
        ChaosBase_Flash(8);
        PlaySound(NA_SE_SY_TRE_BOX_APPEAR);
    }
    if (!Show_EnemyOk(play, sGames.foe))
    {
        sGames.foe = NULL;
        Games_BattleEnd(play, FPS);
        return;
    }
    stick = input->rel.stick_y;
    if (sGames.battle == BATTLE_MENU)
    {
        if ((stick > 40 && sGames.lastStickY <= 40) || (stick < -40 && sGames.lastStickY >= -40))
        {
            sGames.cursor ^= 1;
            PlaySound(SFX_CURSOR);
        }
        if (input->press.button & A_BUTTON)
        {
            PlaySound(SFX_DECIDE);
            sGames.battle = sGames.cursor ? BATTLE_RUN : BATTLE_FIGHT;
            sGames.battleTimer = 40;
            if (!sGames.cursor)
            {
                /* Two of its health a hit */
                a = sGames.foe;
                Actor_PlaySfx(&link->actor, SFX_STRIKE);
                if (a->colChkInfo.health > 2)
                    a->colChkInfo.health -= 2;
                else
                {
                    a->colChkInfo.health = 1;
                    sGames.foeDown = 1;
                }
            }
        }
    }
    sGames.lastStickY = stick;
    Show_Stop(play, input);

    if (sGames.battle == BATTLE_MENU)
        return;
    if (sGames.battleTimer)
    {
        sGames.battleTimer--;
        return;
    }
    switch (sGames.battle)
    {
    case BATTLE_INTRO:
        sGames.battle = BATTLE_MENU;
        break;
    case BATTLE_FIGHT:
        sGames.battle = sGames.foeDown ? BATTLE_WON : BATTLE_FOE;
        sGames.battleTimer = 40;
        if (!sGames.foeDown)
            Pack_Hurt(play, link, HALF_HEART, 0);
        break;
    case BATTLE_FOE:
        sGames.battle = BATTLE_MENU;
        break;
    case BATTLE_RUN:
        Games_BattleEnd(play, 3 * FPS);
        break;
    case BATTLE_WON:
        Games_BattleEnd(play, 2 * FPS);
        break;
    }
}

static void Games_HpBar(Gfx** dl, int x, int y, int value, int max)
{
    if (max < 1)
        max = 1;
    if (value < 0)
        value = 0;
    if (value > max)
        value = max;
    /* "HP" on its dark tab, the bar right of it */
    Art_Panel(dl, x, y - 2, x + 106, y + 9, 0x48505cff, 0x30343cff, 0);
    Art_Text(dl, x + 4, y - 2, "HP", 0xffc040ff, 10.f, ART_SHADOW);
    Art_Bar(dl, x + 20, y, x + 103, y + 7, (f32)value / max, (value * 2 > max) ? 0x40d840ff : (value * 5 > max) ? 0xf0c020ff : 0xe83030ff);
}

/* A name plate: cream, a dark rim, a green stripe down its side */
static void Games_Plate(Gfx** dl, int x, int y, const char* name, int hp, int max)
{
    Art_Board(dl, ART_PAPER, x, y, x + 132, y + 34, 0xfffff4ff, 0xd8d4b4ff, 0x383c44ff);
    Art_Gradient(dl, x + 2, y + 4, x + 7, y + 30, 0x90e078ff, 0x286c30ff);
    Art_Text(dl, x + 11, y + 3, name, 0x282828ff, 13.f, 0);
    Games_HpBar(dl, x + 14, y + 21, hp, max);
}

static void Games_DrawBattle(PlayState* play, Gfx** dl)
{
    char buf[48];
    const char* name;
    int foeHp;
    f32 bob;

    if (sGames.battle == BATTLE_NONE || !sGames.foe)
        return;
    name = Games_Name(sGames.foe->id);
    foeHp = sGames.foeDown ? 0 : sGames.foe->colChkInfo.health;
    Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, 0xf8f8f050, 0x80c08038);
    /* The enemy's plate, up left; Link's, down right, bobbing in the menu */
    bob = (sGames.battle == BATTLE_MENU && (gChaosState.ticks & 8)) ? 1 : 0;
    Games_Plate(dl, 16, 20, name, foeHp, sGames.foeMax);
    Show_Copy(buf, "LINK  Lv");
    Show_Number(buf + 8, gSave.info.playerData.healthCapacity / ONE_HEART);
    Games_Plate(dl, 174, 122 + (int)bob, buf, gSave.info.playerData.health, gSave.info.playerData.healthCapacity);
    /* The message, in a double frame */
    Art_Panel(dl, 5, 164, 315, 232, 0xffd468ff, 0xa06818ff, 0x40301cff);
    Art_Panel(dl, 10, 169, 310, 227, 0x4880a0ff, 0x18384cff, 0xf0f8ffff);
    Art_Flow(dl, ART_WEAVE, 13, 172, 307, 224, 0.f, 0.f, 0.5f, 0x00000038);
    switch (sGames.battle)
    {
    case BATTLE_INTRO:
        Show_Copy(buf, "A wild ");
        Show_Cat(buf, name);
        Show_Cat(buf, " appeared!");
        break;
    case BATTLE_MENU:
        Show_Copy(buf, "What will\nLINK do?");
        /* The choices on their own white panel, a red arrow at the cursor */
        Art_Panel(dl, 198, 166, 313, 230, 0xffffffff, 0xe0e4f0ff, 0x485068ff);
        for (int i = 0; i < 2; ++i)
            Art_Text(dl, 226, 176 + i * 23, i ? "RUN" : "FIGHT", 0x303038ff, 17.f, 0);
        /* (The chosen one on a pale light) */
        Art_Gradient(dl, 203, 174 + sGames.cursor * 23, 308, 195 + sGames.cursor * 23, 0xffe06090, 0xffc02030);
        for (int i = 0; i < 7; ++i)
            Art_Fill(dl, 211 + i, 177 + sGames.cursor * 23 + i, 212 + i, 191 + sGames.cursor * 23 - i, 0xe03030ff);
        break;
    case BATTLE_FIGHT:
        Show_Copy(buf, "LINK used SWORD!");
        break;
    case BATTLE_FOE:
        Show_Copy(buf, name);
        Show_Cat(buf, " attacks!");
        break;
    case BATTLE_RUN:
        Show_Copy(buf, "Got away safely!");
        break;
    case BATTLE_WON:
        Show_Copy(buf, "The wild ");
        Show_Cat(buf, name);
        Show_Cat(buf, " fainted!");
        break;
    default:
        buf[0] = 0;
        break;
    }
    Art_Text(dl, 20, 178, buf, 0xffffffff, 15.f, ART_SHADOW);
}

/*
 * Ring Loss
 */
static void Games_RingLoss(PlayState* play, Player* link)
{
    static const s16 kDrops[] = { ITEM00_RUPEE_ORANGE, ITEM00_RUPEE_PURPLE, ITEM00_RUPEE_RED, ITEM00_RUPEE_BLUE, ITEM00_RUPEE_GREEN };
    static const s16 kValues[] = { 200, 50, 20, 5, 1 };
    Actor* drop;
    Vec3f pos;
    s16 left;
    int count;

    if (!gChaosState.ctrl || !Show_HitPending(link))
        return;
    left = gSave.info.playerData.rupees;
    if (!left)
    {
        Show_LethalHit(link);
        return;
    }
    Show_CancelHit(link);
    Pack_AddRupees(-left);
    PlaySound(SFX_RUPEE_COUNT);
    /* Out they burst, the biggest first */
    count = 0;
    for (int k = 0; k < (int)ARRAY_COUNT(kDrops) && count < 12; ++k)
    {
        while (left >= kValues[k] && count < 12)
        {
            pos = link->actor.world.pos;
            pos.y += 20.f;
            drop = Item_DropCollectible(play, &pos, kDrops[k]);
            if (drop)
            {
                drop->world.rot.y = (s16)(count * 0x1555 + Pack_Rand(0x800));
                drop->velocity.y = Pack_RandF(5.f, 8.f);
                drop->speed = Pack_RandF(3.f, 6.f);
            }
            left -= kValues[k];
            count++;
        }
    }
}

/*
 * Smash Ball
 */
static void Games_SmashBall(PlayState* play, Player* link)
{
    Vec3f to;
    f32 r;

    if (!gChaosState.ctrl)
        return;
    if (!sGames.ballSet)
    {
        sGames.ball = link->actor.world.pos;
        sGames.ball.y += 45.f;
        sGames.ballAngle = (s16)Rand_Next();
        sGames.ballSet = 1;
    }
    if (sGames.ballWait)
        sGames.ballWait--;
    /* It floats around Link */
    sGames.ballAngle += 0x0140;
    r = 110.f + 30.f * Math_SinS((s16)(gChaosState.ticks * 0x300));
    to = link->actor.world.pos;
    to.x += r * Math_SinS(sGames.ballAngle);
    to.z += r * Math_CosS(sGames.ballAngle);
    to.y += 40.f + 12.f * Math_SinS((s16)(gChaosState.ticks * 0x500));
    sGames.ball.x += (to.x - sGames.ball.x) * 0.08f;
    sGames.ball.y += (to.y - sGames.ball.y) * 0.08f;
    sGames.ball.z += (to.z - sGames.ball.z) * 0.08f;

    if (!gPackEv.swung || sGames.ballWait || !Games_InFront(link, &sGames.ball, 95.f, 0x3800))
        return;
    sGames.ballHits++;
    sGames.ballWait = 12;
    sGames.ballAngle += 0x6000;
    Pack_Confetti(&sGames.ball, 10, 4.f);
    Actor_PlaySfx(&link->actor, SFX_STRIKE);
    if (sGames.ballHits < 3)
        return;
    /* The Final Smash: every enemy in sight */
    ChaosBase_Flash(10);
    Show_Quake(play, 6, 20);
    Show_Banner("FINAL SMASH!", 0xffe020ff, 2 * FPS);
    PlaySound(NA_SE_SY_TRE_BOX_APPEAR);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a) && Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos) < 1500.f
            && !Show_Outside(play, &a->focus.pos, 0.f))
            Show_Defeat(play, a, ARROW_LIGHT);
    }
    Pack_End(CHAOS_SMASH_BALL);
}

/* The Rift Orb, in a glow of its color */
static void Games_DrawSmashBall(PlayState* play)
{
    MtxF f;
    f32 beat;
    s16 spin;

    if (!sGames.ballSet)
        return;
    spin = (s16)(gChaosState.ticks * 0x400);
    beat = 1.f + 0.08f * Math_SinS((s16)(gChaosState.ticks * 0xc00));
    /* A crystal in two brass rings, turning; its color drifts */
    K3_Begin(play, 0);
    K3_Frame(&f, &sGames.ball, (s16)(spin / 3), spin, 0x1000, 1.1f);
    K3_Model(K3M_RIFT_ORB, &f, kPackColors[(gChaosState.ticks >> 4) & 7]);
    K3_Begin(play, 1);
    K3_Halo(&sGames.ball, 84.f * beat, (kPackColors[(gChaosState.ticks >> 4) & 7] & 0xffffff00) | 0xa0);
}

/*
 * Nook Loan
 */
static void Games_Loan(PlayState* play, Player* link)
{
    char buf[12];
    s16 pay;

    if (gPackEv.rupees <= 0 || sGames.debt <= 0)
        return;
    pay = (gPackEv.rupees < sGames.debt) ? gPackEv.rupees : sGames.debt;
    if (pay > gSave.info.playerData.rupees)
        pay = gSave.info.playerData.rupees;
    if (pay <= 0)
        return;
    Pack_AddRupees(-pay);
    sGames.debt -= pay;
    buf[0] = '-';
    Show_Number(buf + 1, pay);
    Pack_FloatText(&link->actor.focus.pos, buf, 0x40c0ffff, 0);
    PlaySound(SFX_RUPEE_COUNT);
    if (sGames.debt <= 0)
    {
        Show_Banner("Loan paid off! Thanks, hm?", 0x80ff80ff, 2 * FPS);
        PlaySound(NA_SE_SY_CORRECT_CHIME);
        Pack_End(CHAOS_NOOK_LOAN);
    }
}

static void Games_DrawLoan(PlayState* play, Gfx** dl)
{
    char buf[24];

    /* A leaf green card, what he owes beside a rupee */
    Art_Board(dl, ART_WEAVE, 208, 104, 314, 143, 0x68c878f4, 0x1c5830f4, 0xf8f0c0ff);
    Art_Icon(dl, ART_LEAF, 300, 112, 12, 0xb8f080c0);
    Art_Text(dl, 261 - Art_TextWidth("NOOK LOAN", 12.f) * 0.5f, 109, "NOOK LOAN", 0xfff4c0ff, 12.f, ART_TITLE);
    Art_Badge(dl, ART_RUPEE, 219, 131, 7, 0x40e060ff);
    Show_Copy(buf, "Owed: ");
    Show_Number(buf + 6, sGames.debt);
    Art_Text(dl, 229, 125, buf, 0xffffffff, 12.f, ART_SHADOW);
}

/*
 * Getting Over It and QWOP Legs: the stick only turns Link
 */
static void Games_TurnOnly(PlayState* play, Player* link, Input* input)
{
    s16 target;
    s16 diff;

    if (Show_StickAmount(input) > 30.f)
    {
        target = Show_StickYaw(play, input);
        diff = target - link->actor.shape.rot.y;
        if (diff > TURN_STEP)
            diff = TURN_STEP;
        if (diff < -TURN_STEP)
            diff = -TURN_STEP;
        Show_Turn(link, link->actor.shape.rot.y + diff);
    }
    Show_SetStick(input, 0, 0);
}

static void Games_GettingOverIt(PlayState* play, Player* link)
{
    Input* input;

    if (!gChaosState.ctrl)
        return;
    input = Games_Input(play);
    Games_TurnOnly(play, link, input);
    if (gPackEv.swung)
        ChaosBase_Fling(link->actor.shape.rot.y, 9.f, 6);
}

static void Games_Qwop(PlayState* play, Player* link)
{
    Input* input;
    u8 leg;
    int recent;

    if (!gChaosState.ctrl)
        return;
    input = Games_Input(play);
    Games_TurnOnly(play, link, input);
    for (int i = 0; i < 2; ++i)
    {
        if (sGames.legFlash[i])
            sGames.legFlash[i]--;
    }
    for (int i = 0; i < sGames.pressCount; ++i)
    {
        if (sGames.presses[i] < 255)
            sGames.presses[i]++;
    }
    leg = 0;
    if (input->press.button & L_TRIG)
        leg = 1;
    else if (input->press.button & R_TRIG)
        leg = 2;
    Show_Release(input, L_TRIG | R_TRIG);
    if (!leg)
        return;
    sGames.legFlash[leg - 1] = 8;
    /* Mashing: four presses in a third of a second */
    if (sGames.pressCount == ARRAY_COUNT(sGames.presses))
    {
        for (int i = 1; i < sGames.pressCount; ++i)
            sGames.presses[i - 1] = sGames.presses[i];
        sGames.pressCount--;
    }
    sGames.presses[sGames.pressCount++] = 0;
    recent = 0;
    for (int i = 0; i < sGames.pressCount; ++i)
    {
        if (sGames.presses[i] < FPS / 3)
            recent++;
    }
    if (leg == sGames.lastLeg || recent >= 4)
    {
        if (Pack_Standing(link))
        {
            Pack_Trip(play, link);
            Pack_FloatText(&link->actor.focus.pos, "OOF", 0xffffffff, 0);
        }
        sGames.lastLeg = 0;
        sGames.pressCount = 0;
        return;
    }
    sGames.lastLeg = leg;
    ChaosBase_Fling(link->actor.shape.rot.y, 7.f, 7);
    Actor_PlaySfx(&link->actor, SFX_SKIP);
}

static void Games_DrawQwop(PlayState* play, Gfx** dl)
{
    /* Two key caps, pushed down and lit while pressed */
    for (int i = 0; i < 2; ++i)
    {
        int down = sGames.legFlash[i] != 0;
        int x = 120 + i * 44;
        int y = 198 + (down ? 3 : 0);

        if (down)
            Art_Glow(dl, x + 18, y + 13, 34, 0xffffff80);
        /* The key's skirt, its cap, the dip in the cap */
        Art_Panel(dl, x - 1, 200, x + 37, 231, 0x686874ff, 0x202028ff, 0x101014ff);
        Art_Panel(dl, x + 2, y, x + 34, y + 25, down ? 0xffffffff : 0xe4e4ecff, down ? 0xe0e8ffff : 0x9898a8ff, down ? 0x60a0ffff : 0xffffffff);
        Art_Panel(dl, x + 5, y + 2, x + 31, y + 20, down ? 0xe8f0ffff : 0xc4c4d0ff, down ? 0xffffffff : 0xe8e8f0ff, 0);
        Art_Mark(dl, x + 18, y + 11, i ? "R" : "L", 0x202028ff, 19.f, 0);
    }
}

/*
 * The hooks
 */
static int Games_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SMASH_BALL:
    case CHAOS_BATTLE_SCREEN:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_GETTING_OVER_IT:
#if defined(GAME_MM)
        if (link->transformation != MM_PLAYER_FORM_HUMAN)
            return 1;
#endif
        return Show_SwordOnB() && link != NULL;
    case CHAOS_WEAPON_DURABILITY:
        return Show_SwordOnB();
    }
    return 1;
}

static void Games_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CREEPER:
        sGames.creeperOn = 0;
        sGames.creeperWait = FPS;
        break;
    case CHAOS_TETRIS:
        memset(sGames.grid, 0, sizeof(sGames.grid));
        sGames.pieceOn = 0;
        sGames.fall = 0;
        sGames.clearFlash = 0;
        break;
    case CHAOS_WEAPON_DURABILITY:
        sGames.durHits = 0;
        sGames.broken = 0;
        break;
    case CHAOS_DOOM_FACE:
        sGames.grin = 0;
        sGames.ouch = 0;
        break;
    case CHAOS_KIRBY:
        sGames.mouthful = 0;
        sGames.starLife = 0;
        break;
    case CHAOS_BATTLE_SCREEN:
        sGames.battle = BATTLE_NONE;
        sGames.battleWait = FPS;
        sGames.foe = NULL;
        break;
    case CHAOS_SMASH_BALL:
        sGames.ballSet = 0;
        sGames.ballHits = 0;
        sGames.ballWait = 0;
        break;
    case CHAOS_NOOK_LOAN:
        sGames.debt = LOAN;
        PlaySound(NA_SE_SY_MESSAGE_WOMAN);
        break;
    case CHAOS_QWOP:
        sGames.lastLeg = 0;
        sGames.pressCount = 0;
        break;
    }
}

static void Games_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CREEPER:
        sGames.creeperOn = 0;
        break;
    case CHAOS_TETRIS:
        memset(sGames.grid, 0, sizeof(sGames.grid));
        sGames.pieceOn = 0;
        break;
    case CHAOS_KIRBY:
        sGames.starLife = 0;
        break;
    case CHAOS_BATTLE_SCREEN:
        if (sGames.battle != BATTLE_NONE)
            Games_BattleEnd(play, 0);
        break;
    case CHAOS_SMASH_BALL:
        sGames.ballSet = 0;
        break;
    }
}

static void Games_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_CREEPER))
        Games_Creeper(play, link);
    if (Pack_Running(CHAOS_TETRIS))
        Games_Tetris(play);
    if (Pack_Running(CHAOS_WEAPON_DURABILITY))
        Games_Durability(play, link);
    if (Pack_Running(CHAOS_DOOM_FACE))
        Games_Doom(play, link);
    if (Pack_Running(CHAOS_GRUNT_BIRTHDAY))
        Games_Party(play, link);
    if (Pack_Running(CHAOS_HOTLINE))
        Games_Hotline(play, link);
    if (Pack_Running(CHAOS_KIRBY))
        Games_Kirby(play, link);
    if (Pack_Running(CHAOS_BATTLE_SCREEN))
        Games_Battle(play, link);
    if (Pack_Running(CHAOS_RING_LOSS))
        Games_RingLoss(play, link);
    if (Pack_Running(CHAOS_SMASH_BALL))
        Games_SmashBall(play, link);
    if (Pack_Running(CHAOS_NOOK_LOAN))
        Games_Loan(play, link);
    if (Pack_Running(CHAOS_GETTING_OVER_IT))
        Games_GettingOverIt(play, link);
    if (Pack_Running(CHAOS_QWOP))
        Games_Qwop(play, link);
}

static void Games_NewScene(void)
{
    sGames.creeperOn = 0;
    sGames.creeperWait = FPS;
    sGames.mouthful = 0;
    sGames.starLife = 0;
    sGames.battle = BATTLE_NONE;
    sGames.foe = NULL;
    sGames.ballSet = 0;
}

static void Games_PreDraw(PlayState* play)
{
    if (Pack_Running(CHAOS_HOTLINE))
        Games_HotlinePreDraw(play);
}

static void Games_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_KIRBY))
        Games_DrawKirby(play, dl);
    if (Pack_Running(CHAOS_HOTLINE))
        Games_DrawHotline(play, dl);
    if (Pack_Running(CHAOS_WEAPON_DURABILITY))
        Games_DrawDurability(play, dl);
    if (Pack_Running(CHAOS_NOOK_LOAN))
        Games_DrawLoan(play, dl);
    if (Pack_Running(CHAOS_QWOP))
        Games_DrawQwop(play, dl);
    if (Pack_Running(CHAOS_DOOM_FACE))
        Games_DrawDoom(play, dl);
    if (Pack_Running(CHAOS_TETRIS))
        Games_DrawTetris(play, dl);
    if (Pack_Running(CHAOS_BATTLE_SCREEN))
        Games_DrawBattle(play, dl);
}

static int Games_WantsLink(void)
{
    return Pack_Running(CHAOS_CREEPER) || Pack_Running(CHAOS_SMASH_BALL) || (Pack_Running(CHAOS_KIRBY) && sGames.starLife);
}

/* The creeper, the Smash Ball and Kirby's star: 3D things in the world (chaos_3d.h) */
static void Games_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_CREEPER))
    {
        K3_Begin(play, 0);
        Games_DrawCreeper(play);
    }
    if (Pack_Running(CHAOS_SMASH_BALL))
        Games_DrawSmashBall(play);
    if (Pack_Running(CHAOS_KIRBY) && sGames.starLife)
        Games_DrawStar(play);
}

const ChaosPart kShowGames = {
    .canPick   = Games_CanPick,
    .start     = Games_Start,
    .end       = Games_End,
    .update    = Games_Update,
    .newScene  = Games_NewScene,
    .preDraw   = Games_PreDraw,
    .drawHud   = Games_DrawHud,
    .wantsLink = Games_WantsLink,
    .drawWorld = Games_DrawWorld,
};
