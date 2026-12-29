/*
 * Fork: Chaos Mode's "Dare" packs (see dare_local.h): the dares and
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
#define TRAIL_STAYS     (TRAIL_ARMED + 1)   /* How old the one under Link stays while he stands on it: it bites */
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
static const char* const kHoldNames[3] = { ART_L, ART_R, ART_Z };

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
    PlaySound(SFX_FUSE);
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

static int Dares_PotatoFrame(PlayState* play, MtxF* f, Vec3f* pos)
{
    Player* link;
    int panic;

    link = GET_PLAYER(play);
    if (!link || sDares.potatoAgain)
        return 0;
    *pos = sDares.potatoOn ? sDares.potatoOn->focus.pos : link->actor.focus.pos;
    pos->y += 32.f + 2.f * Math_SinS((s16)(gChaosState.ticks * 0x600));
    /* It swells, faster when it's about to blow */
    panic = sDares.potatoFuse <= 3 * FPS;
    K3_Frame(f, pos, 0, (s16)(gChaosState.ticks * 0x180), 0, 1.f + (panic ? 0.16f : 0.06f) * Math_SinS((s16)(gChaosState.ticks * (panic ? 0x3000 : 0x1000))));
    return 1;
}

/* The bomb is in the world (Dares_DrawWorld); its countdown on it */
static void Dares_DrawPotato(PlayState* play, Gfx** dl)
{
    MtxF frame;
    Vec3f pos;
    char buf[4];
    f32 x;
    f32 y;
    f32 w;
    f32 size;

    if (!Dares_PotatoFrame(play, &frame, &pos) || !Pack_Project(play, &pos, &x, &y, &w))
        return;
    size = 208.f * 16.f / w;
    size = size < 13.f ? 13.f : size > 36.f ? 36.f : size;
    buf[0] = '0' + (sDares.potatoFuse + FPS - 1) / FPS % 10;
    buf[1] = 0;
    if (sDares.potatoFuse <= 3 * FPS)
        Art_Glow(dl, x, y, size * (0.8f + 0.5f * (sDares.potatoFuse % (FPS / 2)) / (FPS / 2)), 0xff400090);
    Art_Mark(dl, x, y, buf, sDares.potatoFuse <= 3 * FPS ? 0xffe040ff : 0xffffffff, size, ART_TITLE);
}

/*
 * Electric Walls
 */
/* One line a frame, a way of its own: where it meets a wall close by, the wall crackles */
static void Dares_WallSparks(PlayState* play, Player* link)
{
    CollisionPoly* poly;
    Vec3f from;
    Vec3f to;
    Vec3f hit;
    s32 bgId;
    s16 yaw;

    yaw = (s16)Rand_Next();
    from = link->actor.world.pos;
    from.y += Pack_RandF(10.f, 70.f);
    to.x = from.x + 170.f * Math_SinS(yaw);
    to.y = from.y;
    to.z = from.z + 170.f * Math_CosS(yaw);
    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, 1, 0, 0, 1, &bgId))
        return;
    hit.x -= 3.f * Math_SinS(yaw);
    hit.z -= 3.f * Math_CosS(yaw);
    Pack_Burst(&hit, PART_STAR, 3, 3.f, (yaw & 1) ? 0xfff890ff : 0x90d0ffff);
}

static void Dares_Walls(PlayState* play, Player* link)
{
    if (Dares_Free(link))
        Dares_WallSparks(play, link);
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
        Pack_FloatText(&a->focus.pos, "x3!", 0xd8f4ffff, 0);
    }
    hurt = Dare_HurtTaken();
    if (!hurt)
        return;
    health = gSave.info.playerData.health;
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= hurt * 4;
    Pack_Note(play, "x5!", 0xff4038ff);
    Pack_Burst(&link->actor.focus.pos, PART_CONFETTI, 12, 6.f, 0xd8f4ffff);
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

/* The laser and its dot are in the world (Dares_DrawWorld); the scope's cross closes in on it as he aims */
static void Dares_DrawSniper(PlayState* play, Gfx** dl)
{
    f32 x;
    f32 y;
    f32 w;
    f32 r;
    f32 in;
    u32 color;

    if (!sDares.dotSet || !sDares.lock || !Pack_Project(play, &sDares.dot, &x, &y, &w))
        return;
    in = (f32)sDares.lock / SNIPER_LOCK;
    r = 34.f - 22.f * in;
    color = 0xff302000 | (int)(110 + 145 * in);
    Art_Ring(dl, x, y, r, 1.5f, color);
    Art_Ring(dl, x, y, r + 5.f, 1.f, (color & 0xffffff00) | 0x60);
    for (int i = -1; i <= 1; i += 2)
    {
        Art_Fill(dl, x + i * r - 6.f, y - 0.75f, x + i * r + 6.f, y + 0.75f, color);
        Art_Fill(dl, x - 0.75f, y + i * r - 6.f, x + 0.75f, y + i * r + 6.f, color);
    }
    /* Locked on */
    if (in > 0.6f && (gChaosState.ticks & 2))
        Art_Vignette(dl, 0.1f, 0xc00000a0);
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

#define OUT_X   142.f   /* The middle of its words */

static void Dares_DrawGetOut(Gfx** dl)
{
    ChaosSlot* slot;
    char buf[8];
    f32 beat;
    f32 x;
    int sec;

    slot = Pack_Slot(CHAOS_GET_OUT);
    if (!slot || sDares.outDone)
        return;
    sec = (slot->left + FPS - 1) / FPS;
    /* The room goes dark red, more as the time runs out, in heartbeats */
    beat = (f32)(slot->left % FPS) / FPS;
    Art_Vignette(dl, sec > 20 ? 0.1f : 0.8f - sec * 0.035f, 0x28000000 | (int)(150 + 90 * beat));
    beat = 38.f + 5.f * beat * beat;
    x = OUT_X - Art_TextWidth("GET OUT", beat) * 0.5f;
    for (int i = 0; i < 2; ++i)
        Art_Text(dl, x, 88 - beat * 0.5f + (i ? 0 : 2), "GET OUT", i ? 0xe01010ff : 0x500000a0, beat, i ? ART_TITLE : 0);
    /* It drips: each runs down from a letter, its drop at the end, and the drop falls off */
    for (int i = 0; i < 6; ++i)
    {
        f32 t = ((gChaosState.ticks + i * 29) % 90) / 90.f;
        f32 len = 4.f + (14.f + (i * 5) % 11) * (t < 0.7f ? t / 0.7f : 1.f);
        f32 fall = t < 0.7f ? 0.f : (t - 0.7f) * (t - 0.7f) * 900.f;
        f32 r = 2.6f + (i & 1) * 0.7f;

        x = OUT_X - 62.f + i * 24.f + (i * 7) % 5;
        /* Its dark edge, then itself */
        for (int k = 0; k < 2; ++k)
        {
            u32 color = k ? 0xa81414ff : 0x280000c0;
            f32 e = k ? 0.f : 0.9f;

            Art_Triangle(dl, x, 104.f + e, r * 1.7f + e, -9.f - e, color);
            Art_Line(dl, x, 96, x, 98 + len, r + e * 2.f, color);
            Art_Circle(dl, x, 98 + len, r * 0.55f + e, color);
            Art_Oval(dl, x, 98 + len + fall, r + e, r * 1.35f + e, color);
        }
        Art_Circle(dl, x - r * 0.35f, 97.4f + len + fall, r * 0.32f, 0xffa0a0c0);
    }
    /* Beside the words, not over Link */
    Dare_Number(buf, sec);
    beat = sec <= 5 ? 34.f : 28.f;
    Art_Text(dl, OUT_X + 103.f - Art_TextWidth(buf, beat) * 0.5f, 88 - beat * 0.5f, buf, sec <= 5 ? 0xff4030ff : 0xffffffff, beat, ART_TITLE);
}

/*
 * No Healing
 */
static void Dares_NoHealing(PlayState* play)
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
    {
        Pack_SetHealth(gChaosState.health);
        Pack_Note(play, "Nope!", 0xa0a0a8ff);
    }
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
    f32 bob;
    int held;

    input = &play->state.input[0];
    held = (input->cur.button & kHoldButtons[sDares.holdButton]) != 0;
    bob = held ? 1.f : -1.5f - 1.5f * Math_SinS((s16)(gChaosState.ticks * 0x1000));
    if (!held)
        Art_Glow(dl, 160, 82, 66, 0xff302090);
    Art_Board(dl, ART_STEEL, 112, 64, 208, 100, held ? 0x3c9048ff : 0xc04038ff, held ? 0x184c24ff : 0x581414ff, 0xffffffff);
    Art_Mark(dl, 144, 82, "HOLD", 0xffffffff, 19.f, ART_TITLE);
    /* The button in its dip, held down or bobbing over it */
    Art_Circle(dl, 187, 83, 15, 0x00000070);
    Art_Button(dl, kHoldNames[sDares.holdButton], 187, 82 + bob, held ? 11.5f : 12.5f, 0);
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
    /* Still on the last one: it lasts, instead of a heap of them in one place */
    s = &sDares.trail[(sDares.trailNext + MAX_TRAIL - 1) % MAX_TRAIL];
    if (s->life && Math_Vec3f_DistXYZ(&s->pos, &link->actor.world.pos) < 12.f)
    {
        if (s->life < TRAIL_LIFE - TRAIL_STAYS)
            s->life = TRAIL_LIFE - TRAIL_STAYS;
        return;
    }
    s = &sDares.trail[sDares.trailNext];
    sDares.trailNext = (sDares.trailNext + 1) % MAX_TRAIL;
    s->pos = link->actor.world.pos;
    s->life = TRAIL_LIFE;
}

/* What is on the ground or in the air, in the world: the bomb, the laser, the cursed ground, the mines, the ghost */
static void Dares_WorldSniper(PlayState* play)
{
    Vec3f top;
    Vec3f dot;
    f32 size;

    if (!sDares.dotSet)
        return;
    /* From high up */
    dot = sDares.dot;
    dot.y += 1.f;
    top = dot;
    top.x += 300.f;
    top.y += 900.f;
    top.z += 200.f;
    size = 1.f + 0.2f * Math_SinS((s16)(gChaosState.ticks * 0x2800));
    K3_Begin(play, 1);
    K3_Ray(&top, &dot, 6.f, 0xff1810a0);
    K3_Pool(&dot, 44.f * size, 0xff101090);
    K3_Pool(&dot, 15.f * size, 0xff3020ff);
    K3_Halo(&dot, 26.f * size, 0xff6040c0);
}

static void Dares_WorldTrail(PlayState* play)
{
    DareSpot* s;
    Vec3f pos;
    f32 k;
    f32 pop;
    int age;
    s16 turn;
    u32 a;

    K3_Begin(play, 1);
    K3_Glow(1);
    /* First what is soft, all of it together, then the bubbles */
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < MAX_TRAIL; ++i)
        {
            s = &sDares.trail[i];
            age = TRAIL_LIFE - s->life;
            if (!s->life || (pass && age <= TRAIL_ARMED))
                continue;
            k = (age < 6) ? age / 6.f : (s->life < 14) ? s->life / 14.f : 1.f;
            if (pass)
            {
                /* It bites now: bubbles swell and burst */
                pop = ((gChaosState.ticks + i * 5) % 16) / 16.f;
                pos = s->pos;
                pos.x += 9.f - (i % 3) * 9.f;
                pos.y += 1.5f + pop * 3.f;
                pos.z += 6.f - (i % 4) * 5.f;
                K3_At(K3_BALL, &pos, 1.5f * (5.f * pop + 1.f) * k, 0xd870ff00 | (u32)(0xd0 * (1.f - pop)));
                continue;
            }
            a = (age > TRAIL_ARMED) ? 0xb0 : 0x50;
            /* A dark pool, a brighter one inside, two lights that turn in it */
            K3_Pool(&s->pos, 74.f * (0.4f + 0.6f * k), 0x18003000 | (u32)(a * k * 1.4f));
            K3_Pool(&s->pos, 56.f * (0.4f + 0.6f * k), 0x8020d000 | (u32)(a * k * 1.4f));
            for (int n = 0; n < 2; ++n)
            {
                turn = (s16)(gChaosState.ticks * 0x500 + i * 0x2a00 + n * 0x8000);
                pos = s->pos;
                pos.x += Math_SinS(turn) * 8.f;
                pos.y += 0.4f;
                pos.z += Math_CosS(turn) * 8.f;
                K3_Pool(&pos, 22.f * k, 0xe078ff00 | (u32)(a * k));
            }
        }
    }
}

/* A mine only shows once stepped on: it pops out of the ground, blinking */
static void Dares_WorldMines(PlayState* play)
{
    DareMine* m;
    Vec3f pos;
    MtxF f;
    f32 up;
    int on;

    K3_Begin(play, 0);
    for (int i = 0; i < MAX_MINES; ++i)
    {
        m = &sDares.mines[i];
        if (!m->on || !m->fuse)
            continue;
        up = (MINE_FUSE - m->fuse) * 2.f;
        on = (gChaosState.ticks & 2) != 0;
        pos = m->pos;
        pos.y += up > 6.f ? 6.f : up;
        K3_Frame(&f, &pos, 0, (s16)(i * 0x1700), 0, 1.f);
        K3_Model(K3M_MINE, &f, 0);
        K3_Glow(1);
        K3_Part(K3_BALL, &f, 0.f, 4.8f, 0.f, 8.f, 7.f, 8.f, on ? 0xff3020ff : 0x601008ff);
        K3_Glow(0);
        if (on)
        {
            pos.y += 8.f;
            K3_Begin(play, 1);
            K3_LowHalo(&pos, 56.f, 0xff3018c0);
            K3_Begin(play, 0);
        }
    }
}

/* The Stalker, always looking at Link */
static void Dares_WorldGhost(PlayState* play)
{
    Player* link;
    Vec3f pos;
    Vec3f in;
    Vec3f eyes[2];
    MtxF f;
    f32 wave;
    s16 t;
    s16 yaw;

    link = GET_PLAYER(play);
    if (!link || !sDares.ghostSet)
        return;
    t = (s16)(gChaosState.ticks * 0x600);
    pos = sDares.ghost;
    pos.y += 8.f * Math_SinS(t);
    yaw = Math_Vec3f_Yaw(&pos, &link->actor.world.pos);
    /* The Hollow: a cloak with nobody in it, leaning at him, its sleeves reaching out */
    K3_Frame(&f, &pos, (s16)(0x300 + Math_SinS(t) * 0x200), yaw, (s16)(Math_SinS((s16)(t / 2)) * 0x500), 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_WRAITH, &f, 0);
    for (int side = -1; side <= 1; side += 2)
    {
        wave = Math_SinS((s16)(t + side * 0x3000));
        K3_ModelR(K3M_WRAITH_ARM, &f, side * 15.f, 6.f, 5.f, (s16)(-0x0800 + wave * 0x0700), (s16)(side * -0x0500), 0, side, 1.f, 1.f, 0);
    }
    /* Two cold lights where its face should be */
    K3_Glow(1);
    for (int side = -1; side <= 1; side += 2)
    {
        K3_Part(K3_BALL, &f, side * 4.2f, 21.5f, 9.5f, 3.4f, 2.6f, 2.f, 0x70e8ffff);
        K3_Part(K3_BALL, &f, side * 4.2f, 21.5f, 10.4f, 1.6f, 1.4f, 1.4f, 0xffffffff);
        in.x = side * 4.2f;
        in.y = 21.5f;
        in.z = 11.f;
        Matrix_Push();
        Matrix_Put(&f);
        Matrix_MultVec3f(&in, &eyes[(side + 1) / 2]);
        Matrix_Pop();
    }
    K3_Begin(play, 1);
    K3_Glow(1);
    K3_Halo(&pos, 150.f, 0x3048c060);
    K3_Halo(&eyes[0], 13.f, 0x60d8ffff);
    K3_Halo(&eyes[1], 13.f, 0x60d8ffff);
    pos.x += Math_SinS(yaw) * 14.f;
    pos.y += 21.f;
    pos.z += Math_CosS(yaw) * 14.f;
    K3_Halo(&pos, 34.f, 0x40b0ffb0);
}

static int Dares_InWorld(void)
{
    return Pack_Running(CHAOS_HOT_POTATO) || Pack_Running(CHAOS_SNIPER_DOT) || Pack_Running(CHAOS_CURSED_TRAIL)
        || Pack_Running(CHAOS_MINE_FIELD) || Pack_Running(CHAOS_STALKER);
}

static void Dares_DrawWorld(PlayState* play)
{
    MtxF frame;
    Vec3f pos;

    if (Pack_Running(CHAOS_MINE_FIELD))
        Dares_WorldMines(play);
    if (Pack_Running(CHAOS_HOT_POTATO) && Dares_PotatoFrame(play, &frame, &pos))
    {
        K3_Begin(play, 0);
        K3_Bomb(&frame, sDares.potatoFuse <= 3 * FPS && (gChaosState.ticks & 2));
    }
    if (Pack_Running(CHAOS_STALKER))
        Dares_WorldGhost(play);
    if (Pack_Running(CHAOS_CURSED_TRAIL))
        Dares_WorldTrail(play);
    if (Pack_Running(CHAOS_SNIPER_DOT))
        Dares_WorldSniper(play);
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
    f32 size;

    for (int i = 0; i < MAX_MINES; ++i)
    {
        m = &sDares.mines[i];
        if (!m->on || !m->fuse || !Pack_Project(play, &m->pos, &x, &y, &w))
            continue;
        /* Pops up big */
        size = (m->fuse > MINE_FUSE - 4) ? 30.f + (m->fuse - (MINE_FUSE - 4)) * 5.f : 30.f;
        Art_Glow(dl, x, y - 32, size, 0xff200080);
        Art_Text(dl, x - Art_TextWidth("!", size) * 0.5f, y - 32 - size * 0.5f, "!", (gChaosState.ticks & 2) ? 0xff3020ff : 0xffe040ff, size, ART_TITLE);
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

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_GLASS_CANNON, SIGN_GLOW, 50, { 0 }, 0x101828ff, 0xd0f0ffa0 },
    { CHAOS_GLASS_CANNON, SIGN_AIR + ART_SPARK, 8, { 0, 4, 0 }, 0, 0xe8f8ffff },
    { CHAOS_NO_HEALING, SIGN_AIR + ART_TEXTURES + ART_HEART, 6, { 0, -4, 0 }, 0, 0x505058d8 },
    { CHAOS_ELECTRIC_WALLS, SIGN_AIR + ART_SPARK, 8, { 0, 3, 0 }, 0, 0xfff070ff },
    { CHAOS_DONT_STOP, SIGN_POOL, 40, { 0 }, 0x601010ff, 0xff906890 },
};

static void Dares_Update(PlayState* play, Player* link)
{
    Input* input;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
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
        Dares_NoHealing(play);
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

/* "FORBIDDEN": a no-entry sign slams down */
static void Dares_DrawForbidden(Gfx** dl)
{
    f32 k;

    k = 1.f + 0.06f * Math_SinS((s16)(gChaosState.ticks * 0x2000));
    Art_Glow(dl, 160, 104, 76, 0xff100090);
    /* Enamel on steel: a pale rim, the red ring lit from above, the bar across white */
    Art_Circle(dl, 161, 107, 33.f * k, 0x00000070);
    Art_Circle(dl, 160, 104, 32.f * k, 0xe8e8f0ff);
    Art_Circle(dl, 160, 104, 30.5f * k, 0x880808ff);
    Art_Circle(dl, 160, 103, 29.5f * k, 0xf02820ff);
    Art_Circle(dl, 160, 104, 21.5f * k, 0xa01010ff);
    Art_Circle(dl, 160, 105, 20.5f * k, 0xf4f4f8ff);
    Art_Line(dl, 160 - 17.f * k, 105 - 17.f * k, 160 + 17.f * k, 105 + 17.f * k, 9.f * k, 0xa01010ff);
    Art_Line(dl, 160 - 17.f * k, 104 - 17.f * k, 160 + 17.f * k, 104 + 17.f * k, 7.f * k, 0xf02820ff);
    Art_Icon(dl, ART_GLOW, 151, 88, 22.f * k, 0xffffff70);
    Art_Center(dl, 136, "FORBIDDEN!", 0xff4038ff, 26.f, ART_TITLE);
}

/* Bloodlust: a vial of blood running dry */
static void Dares_DrawLust(Gfx** dl)
{
    char buf[12];
    f32 k;
    int hungry;

    k = (f32)sDares.lust / BLOODLUST_TIME;
    hungry = k < 0.35f;
    if (hungry)
        Art_Vignette(dl, 0.3f, 0x900000ff & (0xffffff00 | (int)(120 + 80 * Math_SinS((s16)(gChaosState.ticks * 0x1400)))));
    Art_Panel(dl, 100, 66, 220, 95, 0x380810e8, 0x140206e8, 0xb02030ff);
    Art_Badge(dl, ART_SKULL, 115, 80, 11, (hungry && (gChaosState.ticks & 4)) ? 0xff6060ff : 0xffffffff);
    Dare_Copy(buf, "KILL! ");
    Dare_Number(buf + 6, (sDares.lust + FPS - 1) / FPS);
    Art_Text(dl, 131, 67, buf, 0xffc8c8ff, 13.f, ART_SHADOW);
    Art_Bar(dl, 131, 83, 213, 91, k, 0xd81828ff);
}

static void Dares_DrawHud(PlayState* play, Gfx** dl)
{
    f32 shake;

    if (Pack_Running(CHAOS_MINE_FIELD))
        Dares_DrawMines(play, dl);
    if (Pack_Running(CHAOS_SNIPER_DOT))
        Dares_DrawSniper(play, dl);
    if (Pack_Running(CHAOS_HOT_POTATO))
        Dares_DrawPotato(play, dl);
    if (Pack_Running(CHAOS_GET_OUT))
        Dares_DrawGetOut(dl);
    if (Pack_Running(CHAOS_HOLD_IT))
        Dares_DrawHold(play, dl);
    if (Pack_Running(CHAOS_DONT_STOP) && sDares.still > FPS / 2)
    {
        /* Redder and shakier the longer he stands */
        shake = (gChaosState.ticks & 1) ? 2.f : -2.f;
        Art_Vignette(dl, 0.3f, 0xd0000000 | (sDares.still > 100 ? 220 : 60 + sDares.still * 3 / 2));
        Art_Text(dl, 160 - Art_TextWidth("MOVE!", 40.f) * 0.5f + shake, 140, "MOVE!", (gChaosState.ticks & 4) ? 0xffe040ff : 0xff4030ff, 40.f, ART_TITLE);
    }
    if (Pack_Running(CHAOS_BLOODLUST))
        Dares_DrawLust(dl);
    if (Pack_Running(CHAOS_FORBIDDEN_BUTTON) && sDares.forbiddenShow)
        Dares_DrawForbidden(dl);
}

static int Dares_WantsLink(void)
{
    return sDares.stone || Dares_InWorld();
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

const ChaosPart kDareDares = {
    .canPick    = Dares_CanPick,
    .start      = Dares_Start,
    .busy       = Dares_Busy,
    .update     = Dares_Update,
    .newScene   = Dares_NewScene,
    .drawHud    = Dares_DrawHud,
    .wantsLink  = Dares_WantsLink,
    .linkMatrix = Dares_LinkMatrix,
    .drawWorld  = Dares_DrawWorld,
};
