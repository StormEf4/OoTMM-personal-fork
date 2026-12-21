/*
 * Fork: Chaos Mode's effect pack "Dare" (see dare_local.h): the dares and
 * punishments. Hot Potato, Electric Walls, Don't Stop Moving, Bloodlust,
 * Glass Cannon, Sniper Dot, Get Out, No Healing, Hold It, Cursed Trail, Mine
 * Field, Forbidden Button, Medusa and Stalker.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "dare_local.h"
#include <combo/entrance.h>
#include <combo/save.h>

#define POTATO_FUSE     (8 * FPS)
#define POTATO_AGAIN    (3 * FPS)
#define STILL_TIME      FPS
#define BLOODLUST_TIME  (5 * FPS)
#define SNIPER_SPEED    4.5f
#define SNIPER_LOCK     (3 * FPS)
#define HOLD_EVERY      (10 * FPS)
#define MAX_TRAIL       24
#define TRAIL_LIFE      (4 * FPS)
#define TRAIL_ARMED     FPS
#define MAX_MINES       8
#define MINE_FUSE       12
#define MEDUSA_LOOK     FPS
#define MEDUSA_STONE    (2 * FPS)
#define MEDUSA_GRACE    (2 * FPS)
#define STALKER_SPEED   2.2f
#define FORBIDDEN_COST  0x18            /* A heart and a half */
#define STALKER_COST    0x20            /* Two hearts */

#if defined(GAME_OOT)
void Play_GoToFileSelect(GameState* gs);
#endif

typedef struct
{
    Vec3f   pos;
    u8      life;
}
DareSpot;

typedef struct
{
    Vec3f   pos;
    u8      on;
    u8      fuse;
}
DareMine;

/* Hold It's buttons */
static const u16 kHoldButtons[3] = { L_TRIG, R_TRIG, Z_TRIG };
static const char* const kHoldNames[3] = { "L", "R", "Z" };

/* Forbidden Button's choices */
static const u16 kForbidden[7] = { A_BUTTON, B_BUTTON, Z_TRIG, R_TRIG, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };

static struct
{
    /* Hot Potato */
    Actor*      potatoOn;       /* NULL: Link holds it */
    s16         potatoId;
    u16         potatoFuse;
    u16         potatoAgain;
    /* Don't Stop Moving */
    u8          still;
    /* Bloodlust */
    u16         lust;
    /* Sniper Dot */
    Vec3f       dot;
    u8          dotSet;
    u16         lock;
    /* Get Out */
    u8          outDone;
    u8          outReset;
    /* No Healing */
    s16         capacity;
    /* Hold It */
    u8          holdButton;
    u16         holdTime;
    u8          holdMiss;
    /* Cursed Trail */
    DareSpot    trail[MAX_TRAIL];
    u8          trailNext;
    u8          trailWait;
    /* Mine Field */
    DareMine    mines[MAX_MINES];
    u8          minesSet;
    /* Forbidden Button */
    u8          forbidden;
    u8          forbiddenShow;
    /* Medusa */
    u8          look;
    u8          stone;
    u8          grace;
    /* Stalker */
    Vec3f       ghost;
    u8          ghostSet;
}
sDares;

static int Dares_Free(Player* link)
{
    return gChaosState.ctrl && !(link->stateFlags1 & P1_NOT_FREE);
}

/* A spot on the ground near Link, `dist` away the `yaw` way */
static int Dares_Spot(PlayState* play, Player* link, s16 yaw, f32 dist, Vec3f* out)
{
    Vec3f p;
    f32 y;

    p = link->actor.world.pos;
    p.x += dist * Math_SinS(yaw);
    p.z += dist * Math_CosS(yaw);
    p.y += 60.f;
    y = Pack_Floor(play, &p);
    if (y < link->actor.world.pos.y - 120.f || y > link->actor.world.pos.y + 60.f)
        return 0;
    p.y = y;
    *out = p;
    return 1;
}

/*
 * Hot Potato
 */
static void Dares_Potato(PlayState* play, Player* link)
{
    Actor* holder;
    Vec3f pos;

    if (!gChaosState.ctrl)
        return;
    if (sDares.potatoAgain)
    {
        sDares.potatoAgain--;
        if (!sDares.potatoAgain)
        {
            sDares.potatoOn = NULL;
            sDares.potatoFuse = POTATO_FUSE;
            PlaySound(SFX_FUSE);
        }
        return;
    }
    holder = sDares.potatoOn;
    if (holder && (!Dare_EnemyOk(play, holder) || holder->id != sDares.potatoId || !Pack_LiveEnemy(holder)))
    {
        /* Its holder is gone: back to Link */
        sDares.potatoOn = holder = NULL;
    }
    /* Passed on: Link hits an enemy, an enemy hits Link */
    if (!holder && gPackEv.enemyHits && gPackEv.hitEnemy[0] && Pack_LiveEnemy(gPackEv.hitEnemy[0]))
    {
        sDares.potatoOn = gPackEv.hitEnemy[0];
        sDares.potatoId = gPackEv.hitEnemy[0]->id;
        PlaySound(SFX_SKIP);
    }
    else if (holder && gPackEv.hit)
    {
        sDares.potatoOn = NULL;
        PlaySound(SFX_SKIP);
    }
    if ((sDares.potatoFuse % FPS) == 0)
        PlaySound(sDares.potatoFuse <= 3 * FPS ? SFX_TICK_END : SFX_TICK);
    if (sDares.potatoFuse)
        sDares.potatoFuse--;
    if (sDares.potatoFuse)
        return;
    pos = sDares.potatoOn ? sDares.potatoOn->world.pos : link->actor.world.pos;
    Pack_Explode(play, &pos);
    sDares.potatoAgain = POTATO_AGAIN;
}

static void Dares_DrawPotato(PlayState* play, Gfx** dl)
{
    Player* link;
    Vec3f pos;
    char buf[4];
    f32 x;
    f32 y;
    f32 w;
    int r;

    link = GET_PLAYER(play);
    if (!link || sDares.potatoAgain)
        return;
    pos = sDares.potatoOn ? sDares.potatoOn->focus.pos : link->actor.focus.pos;
    pos.y += 30.f;
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    r = Dare_Pixels(10.f, w);
    if (r < 4)
        r = 4;
    if (r > 16)
        r = 16;
    Pack_Circle(dl, (int)x, (int)y, r, 0x202848ff);
    Pack_Rect(dl, (int)x - 1, (int)y - r - 5, (int)x + 1, (int)y - r, 0xc0a080ff);
    if (gChaosState.ticks & 2)
        Pack_Circle(dl, (int)x, (int)y - r - 6, 2, 0xffa020ff);
    buf[0] = '0' + (sDares.potatoFuse + FPS - 1) / FPS % 10;
    buf[1] = 0;
    Pack_TextCentered(dl, (int)x, (int)y - 6, buf, sDares.potatoFuse <= 3 * FPS ? 0xff4040ff : 0xffffffff);
}

/*
 * Electric Walls
 */
static void Dares_Walls(PlayState* play, Player* link)
{
    if (Dares_Free(link) && (link->actor.bgCheckFlags & BGCHECKFLAG_WALL))
        Dare_Hurt(play, link, QUARTER_HEART, 1);
}

/*
 * Don't Stop Moving
 */
static void Dares_Moving(PlayState* play, Player* link)
{
    f32 speed;

    if (!Dares_Free(link))
    {
        sDares.still = 0;
        return;
    }
    speed = LINK_SPEED(link);
    if (speed > 1.f || speed < -1.f || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
    {
        sDares.still = 0;
        return;
    }
    if (sDares.still < 255)
        sDares.still++;
    if (sDares.still > STILL_TIME)
        Dare_Hurt(play, link, QUARTER_HEART, 0);
}

/*
 * Bloodlust
 */
static void Dares_Bloodlust(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl)
        return;
    if (gPackEv.kills)
    {
        sDares.lust = BLOODLUST_TIME;
        PlaySound(SFX_HEAL);
        return;
    }
    if (sDares.lust)
        sDares.lust--;
    if (sDares.lust)
        return;
    sDares.lust = BLOODLUST_TIME;
    Pack_Hurt(play, link, QUARTER_HEART, 0);
}

/*
 * Glass Cannon: triple damage dealt, five times the damage taken
 */
static void Dares_Glass(PlayState* play, Player* link)
{
    u16 damage;
    s16 hurt;
    s16 health;
    s16 floor;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
            continue;
        damage = a->colChkInfo.damage * 3;
        a->colChkInfo.damage = (damage > 255) ? 255 : (u8)damage;
    }
    hurt = Dare_HurtTaken();
    if (!hurt)
        return;
    health = gSave.info.playerData.health;
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= hurt * 4;
    if (health < floor)
        health = floor;
    Pack_SetHealth(health);
}

/*
 * Sniper Dot
 */
static void Dares_Sniper(PlayState* play, Player* link)
{
    Vec3f* pos;
    f32 d;

    pos = &link->actor.world.pos;
    if (!sDares.dotSet)
    {
        sDares.dot = *pos;
        sDares.dot.x += 200.f * Math_SinS((s16)Rand_Next());
        sDares.dot.z += 200.f * Math_CosS((s16)Rand_Next());
        sDares.dotSet = 1;
    }
    if (!gChaosState.ctrl)
        return;
    d = Math_Vec3f_DistXZ(&sDares.dot, pos);
    if (d > SNIPER_SPEED)
    {
        sDares.dot.x += (pos->x - sDares.dot.x) * SNIPER_SPEED / d;
        sDares.dot.z += (pos->z - sDares.dot.z) * SNIPER_SPEED / d;
    }
    sDares.dot.y = pos->y;
    if (d < 25.f)
    {
        if ((sDares.lock % 10) == 0)
            PlaySound(SFX_TARGET);
        sDares.lock++;
    }
    else if (sDares.lock > 2)
        sDares.lock -= 2;
    else
        sDares.lock = 0;
    if (sDares.lock < SNIPER_LOCK)
        return;
    /* Shot */
    sDares.lock = 0;
    PlaySound(NA_SE_IT_WALL_HIT_HARD);
    ChaosScreen_Flash(2);
    Pack_Hurt(play, link, ONE_HEART, 0);
    sDares.dotSet = 0;
}

static void Dares_DrawSniper(PlayState* play, Gfx** dl)
{
    Vec3f top;
    f32 x;
    f32 y;
    f32 w;
    f32 tx;
    f32 ty;
    f32 tw;
    f32 t;
    int r;

    if (!sDares.dotSet || !Pack_Project(play, &sDares.dot, &x, &y, &w))
        return;
    /* The beam, from high up */
    top = sDares.dot;
    top.x += 300.f;
    top.y += 900.f;
    top.z += 200.f;
    if (Pack_Project(play, &top, &tx, &ty, &tw))
    {
        for (int i = 1; i < 12; ++i)
        {
            t = i / 12.f;
            Pack_Rect(dl, (int)(x + (tx - x) * t), (int)(y + (ty - y) * t), (int)(x + (tx - x) * t) + 2, (int)(y + (ty - y) * t) + 2, 0xff202060);
        }
    }
    Pack_Circle(dl, (int)x, (int)y, 4, 0xff2020ff);
    Pack_Circle(dl, (int)x, (int)y, 2, 0xffc0c0ff);
    if (sDares.lock)
    {
        r = 24 - 18 * sDares.lock / SNIPER_LOCK;
        Pack_Ring(dl, (int)x, (int)y, r, 1, 0xff2020ff);
    }
}

/*
 * Get Out: out of the room by the end, or back to the file select screen
 */
/* A boss's lair, where leaving would undo the fight. By scene, not by the
 * boss actor category: Majora's Mask files Big Octo there too, which kept
 * Get Out from the whole Southern Swamp */
static int Dares_BossRoom(PlayState* play)
{
    switch (play->sceneId)
    {
#if defined(GAME_OOT)
    case SCE_OOT_LAIR_GOHMA:
    case SCE_OOT_LAIR_KING_DODONGO:
    case SCE_OOT_LAIR_BARINADE:
    case SCE_OOT_LAIR_PHANTOM_GANON:
    case SCE_OOT_LAIR_VOLVAGIA:
    case SCE_OOT_LAIR_MORPHA:
    case SCE_OOT_LAIR_TWINROVA:
    case SCE_OOT_LAIR_BONGO_BONGO:
    case SCE_OOT_LAIR_GANONDORF:
    case SCE_OOT_GANON_TOWER_COLLAPSING:
    case SCE_OOT_GANON_BATTLE_ARENA:
#else
    case SCE_MM_LAIR_ODOLWA:
    case SCE_MM_LAIR_GOHT:
    case SCE_MM_LAIR_GYORG:
    case SCE_MM_LAIR_TWINMOLD:
    case SCE_MM_LAIR_IKANA:
    case SCE_MM_LAIR_MAJORA:
#endif
        return 1;
    }
    return 0;
}

static void Dares_Reset(PlayState* play)
{
#if defined(GAME_OOT)
    gSaveContext.gameMode = GAMEMODE_FILE_SELECT;
    Play_GoToFileSelect(&play->state);
    play->state.running = false;
#else
    gSaveContext.fileNum = 0xff;
    comboGameSwitch(NULL, ENTR_INVALID);
#endif
}

static void Dares_GetOut(PlayState* play, Player* link)
{
    ChaosSlot* slot;

    if (sDares.outDone)
        return;
    if (gPackEv.room)
    {
        sDares.outDone = 1;
        PlaySound(SFX_ITEM);
        Dare_Banner("You got out in time!", 0x60ff60ff, 2 * FPS);
        Pack_End(CHAOS_GET_OUT);
        return;
    }
    slot = Pack_Slot(CHAOS_GET_OUT);
    if (!slot)
        return;
    if (slot->left > 2 && slot->left <= 5 * FPS && (slot->left % FPS) == 0)
        PlaySound(SFX_TICK_END);
    if (slot->left > 2 || play->transitionTrigger != TRANS_TRIGGER_OFF || (link->stateFlags1 & P1_DEAD))
        return;
    sDares.outDone = 1;
    Dares_Reset(play);
}

static void Dares_DrawGetOut(Gfx** dl)
{
    ChaosSlot* slot;
    char buf[8];
    int sec;

    slot = Pack_Slot(CHAOS_GET_OUT);
    if (!slot || sDares.outDone)
        return;
    sec = (slot->left + FPS - 1) / FPS;
    Dare_BigCentered(dl, 40, "GET OUT", 0xff3030ff, 3);
    Dare_Number(buf, sec);
    Dare_BigCentered(dl, 80, buf, sec <= 5 ? 0xff3030ff : 0xffffffff, 2);
}

/*
 * No Healing
 */
static void Dares_NoHealing(void)
{
    s16 health;

    health = gSave.info.playerData.health;
    /* A new heart container, and a fairy saving him, are let be */
    if (gSave.info.playerData.healthCapacity != sDares.capacity)
    {
        sDares.capacity = gSave.info.playerData.healthCapacity;
        return;
    }
    if (gChaosState.health > 0 && health > gChaosState.health)
        Pack_SetHealth(gChaosState.health);
}

/*
 * Hold It
 */
static void Dares_Hold(PlayState* play, Player* link, Input* input)
{
    if (!gChaosState.ctrl)
        return;
    if (++sDares.holdTime >= HOLD_EVERY)
    {
        sDares.holdTime = 0;
        sDares.holdButton = (sDares.holdButton + 1 + Pack_Rand(2)) % 3;
        PlaySound(SFX_TARGET);
    }
    if (input->cur.button & kHoldButtons[sDares.holdButton])
    {
        sDares.holdMiss = 0;
        return;
    }
    if (++sDares.holdMiss < FPS)
        return;
    sDares.holdMiss = 0;
    Pack_Hurt(play, link, QUARTER_HEART, 0);
}

static void Dares_DrawHold(PlayState* play, Gfx** dl)
{
    Input* input;
    int held;

    input = &play->state.input[0];
    held = (input->cur.button & kHoldButtons[sDares.holdButton]) != 0;
    Pack_Box(dl, 128, 38, 192, 62, held ? 0x206020c0 : 0x602020c0, 0xffffffff);
    Pack_Text(dl, 134, 44, "HOLD", 0xffffffff);
    Pack_TextBig(dl, 170, 41, kHoldNames[sDares.holdButton], held ? 0x80ff80ff : 0xff6060ff, 2);
}

/*
 * Cursed Trail
 */
static void Dares_Trail(PlayState* play, Player* link)
{
    DareSpot* s;
    Vec3f vel = { 0.f, 0.8f, 0.f };

    for (int i = 0; i < MAX_TRAIL; ++i)
    {
        s = &sDares.trail[i];
        if (!s->life)
            continue;
        s->life--;
        if (Dares_Free(link) && TRAIL_LIFE - s->life > TRAIL_ARMED && (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND)
            && Math_Vec3f_DistXZ(&s->pos, &link->actor.world.pos) < 18.f && Math_Vec3f_DistXYZ(&s->pos, &link->actor.world.pos) < 40.f)
            Dare_Hurt(play, link, QUARTER_HEART, 0);
        if (Pack_Rand(12) == 0)
            Pack_Particle(&s->pos, &vel, PART_SMOKE, 16, 0x9030c0a0);
    }
    if (!Dares_Free(link) || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        return;
    if (++sDares.trailWait < 5)
        return;
    sDares.trailWait = 0;
    s = &sDares.trail[sDares.trailNext];
    sDares.trailNext = (sDares.trailNext + 1) % MAX_TRAIL;
    s->pos = link->actor.world.pos;
    s->life = TRAIL_LIFE;
}

static void Dares_DrawTrail(PlayState* play, Gfx** dl)
{
    DareSpot* s;
    f32 x;
    f32 y;
    f32 w;
    int rx;

    for (int i = 0; i < MAX_TRAIL; ++i)
    {
        s = &sDares.trail[i];
        if (!s->life || !Pack_Project(play, &s->pos, &x, &y, &w))
            continue;
        rx = Dare_Pixels(18.f, w);
        if (rx < 2)
            rx = 2;
        if (rx > 40)
            rx = 40;
        Dare_Ellipse(dl, (int)x, (int)y, rx, rx / 3 + 1, (TRAIL_LIFE - s->life > TRAIL_ARMED) ? 0x9020d0a0 : 0x9020d050);
    }
}

/*
 * Mine Field
 */
static void Dares_Mines(PlayState* play, Player* link)
{
    DareMine* m;
    Vec3f pos;
    f32 d;

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < MAX_MINES; ++i)
    {
        m = &sDares.mines[i];
        if (m->on)
        {
            d = Math_Vec3f_DistXYZ(&m->pos, &link->actor.world.pos);
            if (m->fuse)
            {
                if (--m->fuse == 0)
                {
                    Pack_Explode(play, &m->pos);
                    m->on = 0;
                }
                continue;
            }
            if (d < 45.f)
            {
                m->fuse = MINE_FUSE;
                PlaySound(SFX_FOUND);
            }
            /* Too far behind: buried somewhere ahead instead */
            else if (d > 700.f)
                m->on = 0;
            continue;
        }
        /* A new one, not too near Link */
        if (Pack_Rand(8) || !Dares_Spot(play, link, (s16)Rand_Next(), Pack_RandF(120.f, 450.f), &pos))
            continue;
        m->pos = pos;
        m->on = 1;
        m->fuse = 0;
    }
}

static void Dares_DrawMines(PlayState* play, Gfx** dl)
{
    DareMine* m;
    f32 x;
    f32 y;
    f32 w;

    for (int i = 0; i < MAX_MINES; ++i)
    {
        m = &sDares.mines[i];
        if (!m->on || !m->fuse || !Pack_Project(play, &m->pos, &x, &y, &w))
            continue;
        if (gChaosState.ticks & 2)
            Pack_TextBig(dl, (int)x - 7, (int)y - 30, "!", 0xff2020ff, 2);
    }
}

/*
 * Forbidden Button
 */
static void Dares_Forbidden(PlayState* play, Player* link, Input* input)
{
    if (sDares.forbiddenShow)
        sDares.forbiddenShow--;
    if (!Dares_Free(link) || !(input->press.button & kForbidden[sDares.forbidden]))
        return;
    sDares.forbiddenShow = FPS;
    PlaySound(SFX_ERROR);
    Pack_Hurt(play, link, FORBIDDEN_COST, 1);
}

/*
 * Medusa: looking at an enemy turns Link to stone
 */
static void Dares_Medusa(PlayState* play, Player* link, Input* input)
{
    s16 diff;
    f32 d;
    int looking;

    if (sDares.stone)
    {
        sDares.stone--;
        link->actor.freezeTimer = 2;
        Dare_BlockInput(input);
        if (!sDares.stone)
        {
            sDares.grace = MEDUSA_GRACE;
            PlaySound(SFX_ICE_BREAK);
        }
        return;
    }
    if (sDares.grace)
    {
        sDares.grace--;
        return;
    }
    if (!Dares_Free(link))
    {
        sDares.look = 0;
        return;
    }
    looking = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        d = Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos);
        if (d > 500.f)
            continue;
        diff = (s16)(Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos) - link->actor.shape.rot.y);
        if (diff > -0x1800 && diff < 0x1800)
            looking = 1;
    }
    if (!looking)
    {
        sDares.look = 0;
        return;
    }
    if (++sDares.look < MEDUSA_LOOK)
        return;
    sDares.look = 0;
    sDares.stone = MEDUSA_STONE;
    PlaySound(SFX_STONE);
}

/*
 * Stalker: a ghost, slow, through walls
 */
static void Dares_Stalker(PlayState* play, Player* link)
{
    Vec3f target;
    f32 d;
    s16 yaw;

    if (!sDares.ghostSet)
    {
        yaw = link->actor.shape.rot.y + 0x8000;
        sDares.ghost = link->actor.world.pos;
        sDares.ghost.x += 400.f * Math_SinS(yaw);
        sDares.ghost.z += 400.f * Math_CosS(yaw);
        sDares.ghost.y += 30.f;
        sDares.ghostSet = 1;
    }
    if (!gChaosState.ctrl)
        return;
    target = link->actor.world.pos;
    target.y += 30.f;
    d = Math_Vec3f_DistXYZ(&sDares.ghost, &target);
    if (d > STALKER_SPEED)
    {
        sDares.ghost.x += (target.x - sDares.ghost.x) * STALKER_SPEED / d;
        sDares.ghost.y += (target.y - sDares.ghost.y) * STALKER_SPEED / d;
        sDares.ghost.z += (target.z - sDares.ghost.z) * STALKER_SPEED / d;
    }
    if ((gChaosState.ticks % (3 * FPS)) == 0 && d < 300.f)
        PlaySound(SFX_GHOST);
    if (d > 30.f)
        return;
    /* Caught: two hearts, and it drifts back a way */
    Pack_Hurt(play, link, STALKER_COST, 0);
    PlaySound(SFX_LAUGH);
    yaw = link->actor.shape.rot.y + 0x8000;
    sDares.ghost.x = target.x + 300.f * Math_SinS(yaw);
    sDares.ghost.z = target.z + 300.f * Math_CosS(yaw);
}

static void Dares_DrawGhost(PlayState* play, Gfx** dl)
{
    Vec3f pos;
    f32 x;
    f32 y;
    f32 w;
    int r;
    int cx;
    int cy;

    pos = sDares.ghost;
    pos.y += 8.f * Math_SinS((s16)(gChaosState.ticks * 0x600));
    if (!Pack_Project(play, &pos, &x, &y, &w))
        return;
    r = Dare_Pixels(22.f, w);
    if (r < 3)
        r = 3;
    if (r > 60)
        r = 60;
    cx = (int)x;
    cy = (int)y;
    /* A sheet with a wavy hem, and two dark eyes */
    Pack_Circle(dl, cx, cy - r / 3, r, 0xf0f0ffb0);
    Pack_Rect(dl, cx - r, cy - r / 3, cx + r, cy + r, 0xf0f0ffb0);
    for (int i = 0; i < 4; ++i)
        Pack_Circle(dl, cx - r + r / 4 + i * r / 2, cy + r, r / 4 + 1, 0xf0f0ffb0);
    Pack_Circle(dl, cx - r / 3, cy - r / 3, r / 6 + 1, 0x101030ff);
    Pack_Circle(dl, cx + r / 3, cy - r / 3, r / 6 + 1, 0x101030ff);
}

/*
 * The hooks
 */
static int Dares_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_GET_OUT:
        return link && Pack_Standing(link) && !Dares_BossRoom(play);
    case CHAOS_BLOODLUST:
    case CHAOS_MEDUSA:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Dares_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_HOT_POTATO:
        sDares.potatoOn = NULL;
        sDares.potatoFuse = POTATO_FUSE;
        sDares.potatoAgain = 0;
        break;
    case CHAOS_DONT_STOP:
        sDares.still = 0;
        break;
    case CHAOS_BLOODLUST:
        sDares.lust = BLOODLUST_TIME;
        break;
    case CHAOS_SNIPER_DOT:
        sDares.dotSet = 0;
        sDares.lock = 0;
        break;
    case CHAOS_GET_OUT:
        sDares.outDone = 0;
        PlaySound(SFX_ALARM);
        break;
    case CHAOS_NO_HEALING:
        sDares.capacity = gSave.info.playerData.healthCapacity;
        break;
    case CHAOS_HOLD_IT:
        sDares.holdButton = Pack_Rand(3);
        sDares.holdTime = 0;
        sDares.holdMiss = 0;
        break;
    case CHAOS_CURSED_TRAIL:
        for (int i = 0; i < MAX_TRAIL; ++i)
            sDares.trail[i].life = 0;
        break;
    case CHAOS_MINE_FIELD:
        for (int i = 0; i < MAX_MINES; ++i)
            sDares.mines[i].on = 0;
        break;
    case CHAOS_FORBIDDEN_BUTTON:
        sDares.forbidden = Pack_Rand(ARRAY_COUNT(kForbidden));
        sDares.forbiddenShow = 0;
        break;
    case CHAOS_MEDUSA:
        sDares.look = 0;
        sDares.stone = 0;
        sDares.grace = 0;
        break;
    case CHAOS_STALKER:
        sDares.ghostSet = 0;
        break;
    }
}

static void Dares_Update(PlayState* play, Player* link)
{
    Input* input;

    input = &play->state.input[0];
    if (!link)
        return;
    if (Pack_Running(CHAOS_HOT_POTATO))
        Dares_Potato(play, link);
    if (Pack_Running(CHAOS_ELECTRIC_WALLS))
        Dares_Walls(play, link);
    if (Pack_Running(CHAOS_DONT_STOP))
        Dares_Moving(play, link);
    if (Pack_Running(CHAOS_BLOODLUST))
        Dares_Bloodlust(play, link);
    if (Pack_Running(CHAOS_GLASS_CANNON))
        Dares_Glass(play, link);
    if (Pack_Running(CHAOS_SNIPER_DOT))
        Dares_Sniper(play, link);
    if (Pack_Running(CHAOS_GET_OUT))
        Dares_GetOut(play, link);
    if (Pack_Running(CHAOS_NO_HEALING))
        Dares_NoHealing();
    if (Pack_Running(CHAOS_HOLD_IT))
        Dares_Hold(play, link, input);
    if (Pack_Running(CHAOS_CURSED_TRAIL))
        Dares_Trail(play, link);
    if (Pack_Running(CHAOS_MINE_FIELD))
        Dares_Mines(play, link);
    if (Pack_Running(CHAOS_FORBIDDEN_BUTTON))
        Dares_Forbidden(play, link, input);
    if (Pack_Running(CHAOS_MEDUSA) || sDares.stone)
        Dares_Medusa(play, link, input);
    if (Pack_Running(CHAOS_STALKER))
        Dares_Stalker(play, link);
}

static void Dares_NewScene(void)
{
    sDares.potatoOn = NULL;
    sDares.dotSet = 0;
    sDares.lock = 0;
    sDares.ghostSet = 0;
    sDares.stone = 0;
    for (int i = 0; i < MAX_TRAIL; ++i)
        sDares.trail[i].life = 0;
    for (int i = 0; i < MAX_MINES; ++i)
        sDares.mines[i].on = 0;
}

static void Dares_DrawHud(PlayState* play, Gfx** dl)
{
    char buf[12];

    if (Pack_Running(CHAOS_CURSED_TRAIL))
        Dares_DrawTrail(play, dl);
    if (Pack_Running(CHAOS_MINE_FIELD))
        Dares_DrawMines(play, dl);
    if (Pack_Running(CHAOS_SNIPER_DOT))
        Dares_DrawSniper(play, dl);
    if (Pack_Running(CHAOS_STALKER))
        Dares_DrawGhost(play, dl);
    if (Pack_Running(CHAOS_HOT_POTATO))
        Dares_DrawPotato(play, dl);
    if (Pack_Running(CHAOS_GET_OUT))
        Dares_DrawGetOut(dl);
    if (Pack_Running(CHAOS_HOLD_IT))
        Dares_DrawHold(play, dl);
    if (Pack_Running(CHAOS_DONT_STOP) && sDares.still > FPS / 2 && (gChaosState.ticks & 4))
        Dare_BigCentered(dl, 150, "MOVE!", 0xff4040ff, 2);
    if (Pack_Running(CHAOS_BLOODLUST))
    {
        Dare_Copy(buf, "Kill in ");
        Dare_Number(buf + 8, (sDares.lust + FPS - 1) / FPS);
        Pack_Box(dl, 112, 36, 208, 58, 0x400000c0, 0xff4040ff);
        Pack_TextCentered(dl, SCREEN_W / 2, 41, buf, 0xff8080ff);
    }
    if (Pack_Running(CHAOS_FORBIDDEN_BUTTON) && sDares.forbiddenShow)
        Dare_BigCentered(dl, 150, "FORBIDDEN!", 0xff2020ff, 2);
}

static int Dares_WantsLink(void)
{
    return sDares.stone != 0;
}

static void Dares_LinkMatrix(Actor* link, PlayState* play)
{
    if (sDares.stone)
        Dare_LinkLights(play, 0x909090ff);
}

static int Dares_Busy(void)
{
    return sDares.stone != 0;
}

const DarePart kDareDares = {
    Dares_CanPick,
    Dares_Start,
    NULL,
    NULL,
    Dares_Update,
    Dares_NewScene,
    NULL,
    NULL,
    Dares_DrawHud,
    Dares_WantsLink,
    Dares_LinkMatrix,
    Dares_Busy,
};
