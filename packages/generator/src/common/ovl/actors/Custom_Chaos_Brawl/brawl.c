/*
 * Fork: Chaos Mode's effect pack "Brawl" (see brawl_local.h): its entry
 * points, what its files share, and its gPackCore (the helpers every pack
 * shares are in the module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "brawl_local.h"

/*
 * The files of this pack (kParts), and its number: Custom_Chaos_Brawl's own,
 * unless another pack of the Brawl family includes this file with its own
 * (the Brawl effects are split in packs small enough for MM's heap, each
 * pack with a copy of what the files share)
 */
#if !defined(BRAWL_PACK)
# define BRAWL_PACK      CHAOS_PACK_BRAWL
# define BRAWL_PARTS     &kBrawlFoes, &kBrawlTrivia
# define BRAWL_TRIVIA    1      /* Trivia Time is in this one */
#endif
#include "../Custom_Chaos/chaos_pack.inc"

/* Vanilla: the color of the black and white filter, see-through when its alpha is 0 */
#if defined(GAME_OOT)
# define VIS_MONO_COLOR ((u8*)0x8011d160)   /* gVisMonoColor */
#else
# define VIS_MONO_COLOR ((u8*)0x801f6d30)   /* gPlayVisMonoColor */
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
    /* The black and white filter */
    u8          monoSet;
    u8          mono[4];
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

static const BrawlPart* const kParts[] = {
    BRAWL_PARTS
};

#define PART_COUNT  ((int)ARRAY_COUNT(kParts))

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

int Brawl_ActorOk(PlayState* play, Actor* a, int cat)
{
    if (!a)
        return 0;
    for (Actor* e = play->actorCtx.actors[cat].first; e; e = e->next)
    {
        if (e == a)
            return e->update != NULL;
    }
    return 0;
}

int Brawl_EnemyOk(PlayState* play, Actor* a)
{
    return Brawl_ActorOk(play, a, ACTORCAT_ENEMY);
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

s16 Brawl_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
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

    angle = yaw - Brawl_CamYaw(play);
    Brawl_SetStick(input, Brawl_ClampS8(-amount * Math_SinS(angle)), Brawl_ClampS8(amount * Math_CosS(angle)));
}

s16 Brawl_StickYaw(PlayState* play, Input* input)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;

    dir.x = -(f32)input->rel.stick_x;
    dir.y = 0.f;
    dir.z = (f32)input->rel.stick_y;
    return Math_Vec3f_Yaw(&origin, &dir) + Brawl_CamYaw(play);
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

void Brawl_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

void Brawl_BlockInput(Input* input)
{
    Brawl_SetStick(input, 0, 0);
    Brawl_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | L_TRIG | START_BUTTON | U_CBUTTONS | D_CBUTTONS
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
}

int Brawl_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

void Brawl_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

void Brawl_Number(char* buf, int n)
{
    char digits[10];
    int d;
    int i;

    i = 0;
    if (n < 0)
    {
        buf[i++] = '-';
        n = -n;
    }
    d = 0;
    do
    {
        digits[d++] = '0' + n % 10;
        n /= 10;
    }
    while (n && d < 9);
    while (d)
        buf[i++] = digits[--d];
    buf[i] = 0;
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

void Brawl_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba)
{
    f32 t;
    int half;

    if (rx < 1 || ry < 1)
        return;
    for (int dy = -ry; dy < ry; dy += 2)
    {
        t = (f32)(dy + 1) / ry;
        t = 1.f - t * t;
        if (t <= 0.f)
            continue;
        half = (int)(rx * sqrtf(t));
        Pack_Rect(dl, cx - half, cy + dy, cx + half + 1, cy + dy + 2, rgba);
    }
}

/* A line drawn as small squares along it */
void Brawl_Line(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba)
{
    int dx;
    int dy;
    int steps;
    int half;
    int x;
    int y;

    dx = x1 - x0;
    dy = y1 - y0;
    steps = ABS(dx) > ABS(dy) ? ABS(dx) : ABS(dy);
    if (thick < 1)
        thick = 1;
    half = thick / 2;
    steps /= (thick > 1) ? thick - 1 : 1;
    if (steps < 1)
        steps = 1;
    if (steps > 96)
        steps = 96;
    for (int i = 0; i <= steps; ++i)
    {
        x = x0 + dx * i / steps;
        y = y0 + dy * i / steps;
        if (x < -thick || x > SCREEN_W + thick || y < -thick || y > SCREEN_H + thick)
            continue;
        Pack_Rect(dl, x - half, y - half, x - half + thick, y - half + thick, rgba);
    }
}

void Brawl_TextCentered(Gfx** dl, int y, const char* str, u32 rgba)
{
    Pack_TextCentered(dl, SCREEN_W / 2, y, str, rgba);
}

void Brawl_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale)
{
    Pack_TextBig(dl, (SCREEN_W - Pack_TextWidth(str) * scale) / 2, y, str, rgba, scale);
}

/* A speech bubble, its tail pointing down at (cx, bottom) */
void Brawl_Bubble(Gfx** dl, int cx, int bottom, const char* text, u32 fill, u32 ink)
{
    int w;
    int x0;

    w = Pack_TextWidth(text) + 8;
    x0 = cx - w / 2;
    if (x0 < 2)
        x0 = 2;
    if (x0 + w > SCREEN_W - 2)
        x0 = SCREEN_W - 2 - w;
    if (bottom < 24)
        bottom = 24;
    if (bottom > SCREEN_H - 4)
        bottom = SCREEN_H - 4;
    Pack_Box(dl, x0, bottom - 22, x0 + w, bottom - 6, fill, ink);
    Pack_Rect(dl, cx - 3, bottom - 7, cx + 3, bottom - 4, fill);
    Pack_Rect(dl, cx - 1, bottom - 4, cx + 1, bottom - 1, fill);
    Pack_Text(dl, x0 + 4, bottom - 20, text, ink);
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

f32 Brawl_FloorAt(PlayState* play, const Vec3f* pos, f32 up)
{
    Vec3f p;

    p = *pos;
    p.y += up;
    return Pack_Floor(play, &p);
}

int Brawl_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to)
{
    CollisionPoly* poly;
    Vec3f a;
    Vec3f b;
    Vec3f hit;
    s32 bgId;

    a = *from;
    b = *to;
    a.y += 20.f;
    b.y += 20.f;
    return BgCheck_EntityLineTest1(&play->colCtx, &a, &b, &hit, &poly, 1, 0, 0, 1, &bgId);
}

void Brawl_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed)
{
    Vec3f next;
    f32 d;
    f32 y;

    d = Math_Vec3f_DistXZ(&a->world.pos, (Vec3f*)to);
    if (d < 1.f)
        return;
    if (speed > d)
        speed = d;
    next = a->world.pos;
    next.x += (to->x - a->world.pos.x) * speed / d;
    next.z += (to->z - a->world.pos.z) * speed / d;
    y = Brawl_FloorAt(play, &next, 40.f);
    if (y < a->world.pos.y - 60.f || y > a->world.pos.y + 40.f)
        return;
    if (Brawl_Blocked(play, &a->world.pos, &next))
        return;
    a->world.pos.x = next.x;
    a->world.pos.z = next.z;
    if (a->gravity == 0.f)
        a->world.pos.y = y + (a->world.pos.y - y > 0.f ? a->world.pos.y - y : 0.f);
}

int Brawl_Outside(PlayState* play, const Vec3f* pos, f32 margin)
{
    f32 x;
    f32 y;
    f32 w;

    if (!Pack_Project(play, pos, &x, &y, &w))
        return 1;
    return x < -margin || x > SCREEN_W + margin || y < -margin || y > SCREEN_H + margin;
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


void Brawl_Mono(u8 r, u8 g, u8 b, u8 a)
{
    if (!sBrawl.monoSet)
        memcpy(sBrawl.mono, VIS_MONO_COLOR, 4);
    sBrawl.monoSet = 1;
    VIS_MONO_COLOR[0] = r;
    VIS_MONO_COLOR[1] = g;
    VIS_MONO_COLOR[2] = b;
    VIS_MONO_COLOR[3] = a;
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
        if (!Brawl_EnemyOk(play, k->actor))
        {
            k->frames = 0;
            continue;
        }
        to = k->actor->world.pos;
        to.x += Math_SinS(k->yaw) * k->step;
        to.z += Math_CosS(k->yaw) * k->step;
        Brawl_StepToward(play, k->actor, &to, k->step);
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

/* Added to what already pushes him this frame (a current, another effect) */
void Brawl_Push(Player* link, s16 yaw, f32 speed)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;

    dir.x = link->pushedSpeed * Math_SinS(link->pushedYaw) + speed * Math_SinS(yaw);
    dir.y = 0.f;
    dir.z = link->pushedSpeed * Math_CosS(link->pushedYaw) + speed * Math_CosS(yaw);
    link->pushedSpeed = sqrtf(dir.x * dir.x + dir.z * dir.z);
    link->pushedYaw = Math_Vec3f_Yaw(&origin, &dir);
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

/* A cucco: legs, body, wings, head, comb, beak and wattle */
void Brawl_Cucco(Gfx** dl, int x, int y, int r, int facing, u32 eye)
{
    int flap;
    int hx;

    if (r < 2 || r > 60)
        return;
    flap = ((gChaosState.ticks >> 1) & 1) ? r / 2 : 0;
    hx = x + facing * r / 2;
    Pack_Rect(dl, x - r / 3, y + r / 2, x - r / 3 + 2, y + r + r / 3, 0xff9020ff);
    Pack_Rect(dl, x + r / 3, y + r / 2, x + r / 3 + 2, y + r + r / 3, 0xff9020ff);
    Brawl_Ellipse(dl, x, y, r, r * 3 / 4 + 1, 0xf8f8f0ff);
    Brawl_Ellipse(dl, x - r, y - flap, r / 2 + 1, r / 3 + 1, 0xe8e8e0ff);
    Brawl_Ellipse(dl, x + r, y - flap, r / 2 + 1, r / 3 + 1, 0xe8e8e0ff);
    Pack_Circle(dl, hx, y - r, r / 2 + 1, 0xf8f8f0ff);
    Pack_Rect(dl, hx - r / 6, y - r - r / 2 - 2, hx + r / 6 + 2, y - r - r / 3, 0xe02020ff);
    if (facing > 0)
        Pack_Rect(dl, hx + r / 2, y - r, hx + r / 2 + r / 3 + 2, y - r + r / 4 + 2, 0xffc020ff);
    else
        Pack_Rect(dl, hx - r / 2 - r / 3 - 2, y - r, hx - r / 2, y - r + r / 4 + 2, 0xffc020ff);
    Pack_Rect(dl, hx + facing * r / 4 - 1, y - r - r / 6, hx + facing * r / 4 + 1, y - r - r / 6 + 2, eye);
    Pack_Rect(dl, hx + facing * r / 3, y - r + r / 4 + 2, hx + facing * r / 3 + 2, y - r + r / 2, 0xe02020ff);
}

int Brawl_ScaleLimb(PlayState* play, Gfx** dList, Vec3f* pos, Vec3s* rot, f32 x, f32 y, f32 z)
{
    if (!*dList)
        return 0;
    Matrix_Push();
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Scale(x, y, z, MTXMODE_APPLY);
    OPEN_DISPS(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, *dList);
    CLOSE_DISPS();
    Matrix_Pop();
    *dList = NULL;
    return 1;
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Brawl_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
    sBrawl.monoSet = 0;
    sBrawl.bannerLeft = 0;
    for (int i = 0; i < MAX_KNOCKS; ++i)
        sBrawl.knocks[i].frames = 0;
    for (int i = 0; i < MAX_MINE; ++i)
        sBrawl.mine[i] = NULL;
}

static int Brawl_CanPick(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->canPick && !kParts[i]->canPick(play, effect))
            return 0;
    }
    return 1;
}

static void Brawl_Start(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->start)
            kParts[i]->start(play, effect);
    }
}

static void Brawl_EndEffect(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->end)
            kParts[i]->end(play, effect);
    }
}

static int Brawl_Fire(PlayState* play, Player* link, int effect)
{
    return -1;
}

static int Brawl_Busy(void)
{
#if defined(BRAWL_TRIVIA)
    if (BrawlTrivia_Busy())
        return 1;
#endif
    return sBrawl.bannerLeft != 0;
}

static void Brawl_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    if (sBrawl.bannerLeft)
        sBrawl.bannerLeft--;
    Brawl_KnockUpdate(play);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->update)
            kParts[i]->update(play, link);
    }
}

static void Brawl_Paused(PlayState* play)
{
}

static void Brawl_NewScene(void)
{
    Pack_LibNewScene();
    for (int i = 0; i < MAX_KNOCKS; ++i)
        sBrawl.knocks[i].frames = 0;
    for (int i = 0; i < MAX_MINE; ++i)
        sBrawl.mine[i] = NULL;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->newScene)
            kParts[i]->newScene();
    }
}

static void Brawl_PreDraw(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->preDraw)
            kParts[i]->preDraw(play);
    }
}

static void Brawl_PostDraw(PlayState* play)
{
    if (sBrawl.monoSet)
    {
        memcpy(VIS_MONO_COLOR, sBrawl.mono, 4);
        sBrawl.monoSet = 0;
    }
}

static void Brawl_DrawHud(PlayState* play, Gfx** dl)
{
    u32 a;

    Pack_LibHudBegin(play, dl);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawHud)
            kParts[i]->drawHud(play, dl);
    }
    if (sBrawl.bannerLeft)
    {
        a = (sBrawl.bannerLeft < 10) ? sBrawl.bannerLeft * 25 : 250;
        Pack_Rect(dl, 0, 100, SCREEN_W, 130, a * 2 / 3);
        Brawl_TextCentered(dl, 109, sBrawl.banner, (sBrawl.bannerColor & 0xffffff00) | a);
    }
    Pack_LibHudEnd(dl);
}

static int Brawl_WantsLink(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->wantsLink && kParts[i]->wantsLink())
            return 1;
    }
    return 0;
}

static void Brawl_LinkMatrix(Actor* link, PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->linkMatrix)
            kParts[i]->linkMatrix(link, play);
    }
}

static void Brawl_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->limb)
            kParts[i]->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Brawl_DrawWorld(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawWorld && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->drawWorld(play);
    }
}

static const ChaosPackApi kBrawlApi = {
    Brawl_Init,
    Brawl_CanPick,
    Brawl_Start,
    Brawl_EndEffect,
    Brawl_Fire,
    Brawl_Busy,
    Brawl_Update,
    Brawl_Paused,
    Brawl_NewScene,
    Brawl_PreDraw,
    Brawl_PostDraw,
    Brawl_DrawHud,
    Brawl_WantsLink,
    Brawl_LinkMatrix,
    Brawl_Limb,
    Brawl_DrawWorld,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (BRAWL_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, BRAWL_PACK, (void*)&kBrawlApi };
