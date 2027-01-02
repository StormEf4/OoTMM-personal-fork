/*
 * Fork: Chaos Mode's "Brawl" packs (see brawl_local.h): what their files share,
 * and the list of the pack's parts (the helpers every pack shares are in the
 * module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"

/*
 * The parts of this pack, and its number: Custom_Chaos_Brawl's own, unless
 * another pack of the Brawl family includes this file with its own (the Brawl
 * effects are split in packs small enough for MM to run a few at once, each
 * pack with a copy of what the files share)
 */
#if !defined(BRAWL_PACK)
# define BRAWL_PACK      CHAOS_PACK_BRAWL
# define BRAWL_PARTS     &kBrawlFoes
#endif

#if defined(GAME_OOT)
void Play_TriggerVoidOut(PlayState* play);
#else
void func_80169EFC(PlayState* play);
#endif

void EnemyNativeFixedHitMark(PlayState* play, s32 type, Vec3f* pos);

#define MAX_KNOCKS  6
#define MAX_MINE    12

typedef struct
{
    Actor*  actor;
    s16     yaw;
    u8      frames;
    f32     step;
}
BrawlKnock;

static struct
{
    /* A line across the middle of the screen */
    char        banner[40];
    u32         bannerColor;
    u8          bannerLeft;
    /* Enemies sliding away */
    BrawlKnock  knocks[MAX_KNOCKS];
    /* The arrows and bombs this pack made */
    Actor*      mine[MAX_MINE];
    u8          mineNext;
}
sBrawl;

/*
 * What the files share
 */
void Brawl_Hold(Actor* a)
{
    if (a->colChkInfo.damage || a->colChkInfo.damageEffect)
    {
        if (a->freezeTimer <= 2)
            a->freezeTimer = 0;
        return;
    }
    if (a->freezeTimer < 2)
        a->freezeTimer = 2;
}

void Brawl_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
{
    Vec3f from;
    Vec3f to;
    s16 yaw;
    s16 pitch;

    to = target->focus.pos;
    yaw = target->yawTowardsPlayer;
    from.x = to.x + back * Math_SinS(yaw);
    from.y = to.y + 10.f;
    from.z = to.z + back * Math_CosS(yaw);
    pitch = Math_Vec3f_Pitch(&from, &to);
    Brawl_Arrow(play, &from, -pitch, Math_Vec3f_Yaw(&from, &to), params);
}

void Brawl_Defeat(PlayState* play, Actor* a, s16 params)
{
    if (a->colChkInfo.health > 1)
        a->colChkInfo.health = 1;
    Brawl_ShootAt(play, a, 35.f, params);
}

Actor* Brawl_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range)
{
    Actor* best;
    f32 d;

    best = NULL;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        d = Math_Vec3f_DistXYZ(&a->world.pos, (Vec3f*)pos);
        if (d < range)
        {
            range = d;
            best = a;
        }
    }
    return best;
}

static s8 Brawl_ClampS8(f32 v)
{
    if (v > 127.f)
        return 127;
    if (v < -128.f)
        return -128;
    return (s8)v;
}

void Brawl_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

/* The stick read the camera's way: up is the way the camera looks */
void Brawl_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount)
{
    s16 angle;

    angle = yaw - Pack_CamYaw(play);
    Brawl_SetStick(input, Brawl_ClampS8(-amount * Math_SinS(angle)), Brawl_ClampS8(amount * Math_CosS(angle)));
}

s16 Brawl_StickYaw(PlayState* play, Input* input)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;

    dir.x = -(f32)input->rel.stick_x;
    dir.y = 0.f;
    dir.z = (f32)input->rel.stick_y;
    return Math_Vec3f_Yaw(&origin, &dir) + Pack_CamYaw(play);
}

f32 Brawl_StickAmount(Input* input)
{
    f32 x;
    f32 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    return sqrtf(x * x + y * y);
}

void Brawl_Press(Input* input, u16 buttons)
{
    input->cur.button |= buttons;
    input->press.button |= buttons;
}

void Brawl_BlockInput(Input* input)
{
    Brawl_SetStick(input, 0, 0);
    Pack_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | L_TRIG | START_BUTTON | U_CBUTTONS | D_CBUTTONS
        | L_CBUTTONS | R_CBUTTONS | U_JPAD | D_JPAD | L_JPAD | R_JPAD);
}

void Brawl_Turn(Player* link, s16 yaw)
{
    link->actor.shape.rot.y = yaw;
    link->actor.world.rot.y = yaw;
    LINK_YAW(link) = yaw;
}

void Brawl_Stop(PlayState* play, Input* input)
{
    Pack_FreezeAll(play, 2, 1);
    Brawl_BlockInput(input);
    Pack_Hold();
}

int Brawl_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

void Brawl_Cat(char* dst, const char* src)
{
    while (*dst)
        dst++;
    while (*src)
        *dst++ = *src++;
    *dst = 0;
}

void Brawl_Copy(char* dst, const char* src)
{
    dst[0] = 0;
    Brawl_Cat(dst, src);
}

void Brawl_Banner(const char* text, u32 rgba, u8 frames)
{
    int i;

    for (i = 0; text[i] && i < (int)sizeof(sBrawl.banner) - 1; ++i)
        sBrawl.banner[i] = text[i];
    sBrawl.banner[i] = 0;
    sBrawl.bannerColor = rgba;
    sBrawl.bannerLeft = frames;
}

int Brawl_HurtTaken(void)
{
    s16 health;

    health = gSave.info.playerData.health;
    if (!gChaosState.ctrl || health <= 0 || health >= gChaosState.health)
        return 0;
    return gChaosState.health - health;
}

/* The game counts a hit on Link in his own update: the collision of the last
 * frame left it here */
int Brawl_HitPending(Player* link)
{
    return link->invincibilityTimer == 0 && (link->cylinder.base.acFlags & AC_HIT) && link->actor.colChkInfo.damage;
}

void Brawl_CancelHit(Player* link)
{
    if (Brawl_HitPending(link))
        link->actor.colChkInfo.damage = 0;
}

int Brawl_SwordOnB(void)
{
#if defined(GAME_OOT)
    u8 b = gSave.info.equips.buttonItems[0];
    return (b >= ITEM_OOT_SWORD_KOKIRI && b <= ITEM_OOT_SWORD_KNIFE_BIGGORON) || b == ITEM_OOT_SWORD_KNIFE_BROKEN;
#else
    u8 b = gSave.info.itemEquips.buttonItems[CUR_FORM][0];
    return (b >= ITEM_MM_SWORD_KOKIRI && b <= ITEM_MM_SWORD_GILDED + 1) || b == ITEM_MM_SWORD_MASTER;
#endif
}

void Brawl_VoidOut(PlayState* play)
{
#if defined(GAME_OOT)
    Play_TriggerVoidOut(play);
#else
    func_80169EFC(play);
#endif
}


void Brawl_Knock(Actor* a, s16 yaw, f32 dist)
{
    BrawlKnock* k;

    k = NULL;
    for (int i = 0; i < MAX_KNOCKS; ++i)
    {
        if (sBrawl.knocks[i].actor == a || !sBrawl.knocks[i].frames)
        {
            k = &sBrawl.knocks[i];
            break;
        }
    }
    if (!k)
        return;
    k->actor = a;
    k->yaw = yaw;
    k->frames = 10;
    k->step = dist / 10.f;
}

static void Brawl_KnockUpdate(PlayState* play)
{
    BrawlKnock* k;
    Vec3f to;

    for (int i = 0; i < MAX_KNOCKS; ++i)
    {
        k = &sBrawl.knocks[i];
        if (!k->frames)
            continue;
        k->frames--;
        if (!Pack_EnemyOk(play, k->actor))
        {
            k->frames = 0;
            continue;
        }
        to = k->actor->world.pos;
        to.x += Math_SinS(k->yaw) * k->step;
        to.z += Math_CosS(k->yaw) * k->step;
        Pack_StepToward(play, k->actor, &to, k->step);
    }
}

void Brawl_Mine(Actor* a)
{
    if (!a)
        return;
    sBrawl.mine[sBrawl.mineNext] = a;
    sBrawl.mineNext = (sBrawl.mineNext + 1) % MAX_MINE;
}

int Brawl_IsMine(Actor* a)
{
    for (int i = 0; i < MAX_MINE; ++i)
    {
        if (sBrawl.mine[i] == a)
            return 1;
    }
    return 0;
}

Actor* Brawl_Arrow(PlayState* play, const Vec3f* pos, s16 pitch, s16 yaw, s16 params)
{
    Actor* a;

    a = Pack_Arrow(play, pos, pitch, yaw, params);
    Brawl_Mine(a);
    return a;
}

/* Added to what else pushes him this frame (a current, another effect): the
 * module sets the sum once, after every pack's update (Pack_Push) */
void Brawl_Push(Player* link, s16 yaw, f32 speed)
{
    Pack_Push(speed * Math_SinS(yaw), speed * Math_CosS(yaw));
}

void Brawl_HitMark(PlayState* play, int type, const Vec3f* pos)
{
    Vec3f p;

    p = *pos;
    EnemyNativeFixedHitMark(play, type, &p);
}

u8 Brawl_CItem(int c)
{
#if defined(GAME_OOT)
    return gSave.info.equips.buttonItems[c];
#else
    return gSave.info.itemEquips.buttonItems[0][c];   /* The C buttons are the human's in every form */
#endif
}

/*
 * What the family does before and after the pack's own files: the banner goes
 * over what they draw
 */
static int Brawl_Busy(void)
{
    return sBrawl.bannerLeft != 0;
}

static void Brawl_Update(PlayState* play, Player* link)
{
    if (sBrawl.bannerLeft)
        sBrawl.bannerLeft--;
    Brawl_KnockUpdate(play);
}

static void Brawl_NewScene(void)
{
    for (int i = 0; i < MAX_KNOCKS; ++i)
        sBrawl.knocks[i].frames = 0;
    for (int i = 0; i < MAX_MINE; ++i)
        sBrawl.mine[i] = NULL;
}

static const ChaosPart kBrawlFirst = {
    .busy       = Brawl_Busy,
    .update     = Brawl_Update,
    .newScene   = Brawl_NewScene,
};

static void Brawl_DrawHud(PlayState* play, Gfx** dl)
{
    if (sBrawl.bannerLeft)
        Art_Banner(dl, sBrawl.banner, sBrawl.bannerColor, sBrawl.bannerLeft);
}

static const ChaosPart kBrawlLast = {
    .drawHud    = Brawl_DrawHud,
};

CHAOS_PACK(BRAWL_PACK, &kBrawlFirst, BRAWL_PARTS, &kBrawlLast);
