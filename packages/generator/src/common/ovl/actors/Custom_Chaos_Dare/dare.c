/*
 * Fork: Chaos Mode's effect pack "Dare" (see dare_local.h): its entry points,
 * what its files share, and its gPackCore (the helpers every pack shares are
 * in the module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "dare_local.h"

/*
 * The files of this pack (kParts), and its number: Custom_Chaos_Dare's own,
 * unless another pack of the Dare family includes this file with its own
 * (the Dare effects are split in packs small enough for MM's heap, each
 * pack with a copy of what the files share)
 */
#if !defined(DARE_PACK)
# define DARE_PACK      CHAOS_PACK_DARE
# define DARE_PARTS     &kDareMobs, &kDareDares
#endif
#include "../Custom_Chaos/chaos_pack.inc"

#define HURT_WAIT       FPS             /* Dare_Hurt: at most once a second */

static struct
{
    u8          hurtWait;
    /* A line across the middle of the screen */
    char        banner[40];
    u32         bannerColor;
    u8          bannerLeft;
}
sDare;

static const DarePart* const kParts[] = {
    DARE_PARTS
};

#define PART_COUNT  ((int)ARRAY_COUNT(kParts))

/* Enemies the game can copy: ones whose copies stand on their own (the
 * Chaos module's Wanted list) */
static const u16 kClones[] = {
    ACTOR_EN_FIREFLY,
    ACTOR_EN_SKB,
    ACTOR_EN_WF,
    ACTOR_EN_TITE,
    ACTOR_EN_BB,
    ACTOR_EN_RD,
    ACTOR_EN_DEKUBABA,
    ACTOR_EN_ST,
    ACTOR_EN_RR,
    ACTOR_EN_SB,
    ACTOR_EN_CROW,
#if defined(GAME_OOT)
    ACTOR_EN_DODOJR,
#else
    ACTOR_EN_SLIME,
    ACTOR_EN_BAT,
    ACTOR_EN_MKK,
#endif
};

/*
 * What the files share
 */
void Dare_Hold(Actor* a)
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

int Dare_ActorOk(PlayState* play, Actor* a, int cat)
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

int Dare_EnemyOk(PlayState* play, Actor* a)
{
    return Dare_ActorOk(play, a, ACTORCAT_ENEMY);
}

void Dare_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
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
    Pack_Arrow(play, &from, -pitch, Math_Vec3f_Yaw(&from, &to), params);
}

s16 Dare_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
}

static s8 Dare_ClampS8(f32 v)
{
    if (v > 127.f)
        return 127;
    if (v < -128.f)
        return -128;
    return (s8)v;
}

void Dare_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

/* The stick read the camera's way (as the Chaos module's Tank Controls do):
 * up is the way the camera looks */
void Dare_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount)
{
    s16 angle;

    angle = yaw - Dare_CamYaw(play);
    Dare_SetStick(input, Dare_ClampS8(-amount * Math_SinS(angle)), Dare_ClampS8(amount * Math_CosS(angle)));
}

s16 Dare_StickYaw(PlayState* play, Input* input)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;

    dir.x = -(f32)input->rel.stick_x;
    dir.y = 0.f;
    dir.z = (f32)input->rel.stick_y;
    return Math_Vec3f_Yaw(&origin, &dir) + Dare_CamYaw(play);
}

f32 Dare_StickAmount(Input* input)
{
    f32 x;
    f32 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    return sqrtf(x * x + y * y);
}

void Dare_Press(Input* input, u16 buttons)
{
    input->cur.button |= buttons;
    input->press.button |= buttons;
}

void Dare_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

void Dare_BlockInput(Input* input)
{
    Dare_SetStick(input, 0, 0);
    Dare_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS
        | U_JPAD | D_JPAD | L_JPAD | R_JPAD);
}

int Dare_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

Actor* Dare_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range)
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

void Dare_Number(char* buf, int n)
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

void Dare_Cat(char* dst, const char* src)
{
    while (*dst)
        dst++;
    while (*src)
        *dst++ = *src++;
    *dst = 0;
}

void Dare_Copy(char* dst, const char* src)
{
    dst[0] = 0;
    Dare_Cat(dst, src);
}

void Dare_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba)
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

/* Two sets of lights, one for the frame being drawn and one for the next */
static Lights1 sDareLights[2];

void Dare_LinkLights(PlayState* play, u32 rgb)
{
    Lights1* l;
    u8 r;
    u8 g;
    u8 b;

    l = &sDareLights[play->state.frameCount & 1];
    r = rgb >> 24;
    g = (rgb >> 16) & 0xff;
    b = (rgb >> 8) & 0xff;
    l->a.l.col[0] = l->a.l.colc[0] = r * 3 / 5;
    l->a.l.col[1] = l->a.l.colc[1] = g * 3 / 5;
    l->a.l.col[2] = l->a.l.colc[2] = b * 3 / 5;
    l->l[0].l.col[0] = l->l[0].l.colc[0] = r;
    l->l[0].l.col[1] = l->l[0].l.colc[1] = g;
    l->l[0].l.col[2] = l->l[0].l.colc[2] = b;
    l->l[0].l.dir[0] = 0x49;
    l->l[0].l.dir[1] = 0x49;
    l->l[0].l.dir[2] = 0x49;

    OPEN_DISPS(play->state.gfxCtx);
    gSPSetLights1(POLY_OPA_DISP++, (*l));
    gSPSetLights1(POLY_XLU_DISP++, (*l));
    CLOSE_DISPS();
}

void Dare_TextCentered(Gfx** dl, int y, const char* str, u32 rgba)
{
    Pack_TextCentered(dl, SCREEN_W / 2, y, str, rgba);
}

void Dare_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale)
{
    Pack_TextBig(dl, (SCREEN_W - Pack_TextWidth(str) * scale) / 2, y, str, rgba, scale);
}

/* A little heart: px is the size of its squares */
void Dare_Heart(Gfx** dl, int x, int y, int px, u32 rgba)
{
    static const u8 kRuns[6][4] = {
        { 1, 3, 4, 6 },
        { 0, 7, 0, 0 },
        { 0, 7, 0, 0 },
        { 1, 6, 0, 0 },
        { 2, 5, 0, 0 },
        { 3, 4, 0, 0 },
    };

    x -= 7 * px / 2;
    for (int r = 0; r < 6; ++r)
    {
        for (int k = 0; k < 4; k += 2)
        {
            if (kRuns[r][k] != kRuns[r][k + 1])
                Pack_Rect(dl, x + kRuns[r][k] * px, y + r * px, x + kRuns[r][k + 1] * px, y + (r + 1) * px, rgba);
        }
    }
}

/* A speech bubble, its tail pointing down at (cx, bottom) */
void Dare_Bubble(Gfx** dl, int cx, int bottom, const char* text, u32 fill, u32 ink)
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
    Pack_Box(dl, x0, bottom - 22, x0 + w, bottom - 6, fill, ink);
    Pack_Rect(dl, cx - 3, bottom - 7, cx + 3, bottom - 4, fill);
    Pack_Rect(dl, cx - 1, bottom - 4, cx + 1, bottom - 1, fill);
    Pack_Text(dl, x0 + 4, bottom - 20, text, ink);
}

int Dare_CanClone(s16 id)
{
    for (int i = 0; i < (int)ARRAY_COUNT(kClones); ++i)
    {
        if (kClones[i] == id)
            return 1;
    }
    return 0;
}

Actor* Dare_Clonable(PlayState* play, const Vec3f* near, f32 range)
{
    Actor* best;
    f32 d;

    best = NULL;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !Dare_CanClone(a->id))
            continue;
        d = Math_Vec3f_DistXYZ(&a->world.pos, (Vec3f*)near);
        if (d < range)
        {
            range = d;
            best = a;
        }
    }
    return best;
}

Actor* Dare_Clone(PlayState* play, s16 id, s16 params, const Vec3f* pos, f32 scale)
{
    Actor* a;

    if (!Dare_CanClone(id))
        return NULL;
    a = Actor_Spawn(&play->actorCtx, play, id, pos->x, pos->y, pos->z, 0, (s16)Rand_Next(), 0, params);
    if (!a)
        return NULL;
    if (scale != 1.f)
    {
        a->scale.x *= scale;
        a->scale.y *= scale;
        a->scale.z *= scale;
    }
    return a;
}

int Dare_SwordOnB(void)
{
#if defined(GAME_OOT)
    u8 b = gSave.info.equips.buttonItems[0];
    return (b >= ITEM_OOT_SWORD_KOKIRI && b <= ITEM_OOT_SWORD_KNIFE_BIGGORON) || b == ITEM_OOT_SWORD_KNIFE_BROKEN;
#else
    u8 b = gSave.info.itemEquips.buttonItems[CUR_FORM][0];
    return (b >= ITEM_MM_SWORD_KOKIRI && b <= ITEM_MM_SWORD_GILDED + 1) || b == ITEM_MM_SWORD_MASTER;
#endif
}

u8 Dare_CItem(int button)
{
#if defined(GAME_OOT)
    return gSave.info.equips.buttonItems[button];
#else
    return gSave.info.itemEquips.buttonItems[0][button];   /* The C buttons are the human's in every form */
#endif
}

/* A dare's punishment: at most one a second, whatever deals it */
void Dare_Hurt(PlayState* play, Player* link, s16 damage, int zap)
{
    if (sDare.hurtWait)
        return;
    sDare.hurtWait = HURT_WAIT;
    Pack_Hurt(play, link, damage, zap);
}

int Dare_Hurting(void)
{
    return sDare.hurtWait != 0;
}

void Dare_Banner(const char* text, u32 rgba, u8 frames)
{
    int i;

    for (i = 0; text[i] && i < (int)sizeof(sDare.banner) - 1; ++i)
        sDare.banner[i] = text[i];
    sDare.banner[i] = 0;
    sDare.bannerColor = rgba;
    sDare.bannerLeft = frames;
}

int Dare_HurtTaken(void)
{
    s16 health;

    health = gSave.info.playerData.health;
    if (!gChaosState.ctrl || health <= 0 || health >= gChaosState.health)
        return 0;
    return gChaosState.health - health;
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Dare_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
    sDare.hurtWait = 0;
    sDare.bannerLeft = 0;
}

static int Dare_CanPick(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->canPick && !kParts[i]->canPick(play, effect))
            return 0;
    }
    return 1;
}

static void Dare_Start(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->start)
            kParts[i]->start(play, effect);
    }
}

static void Dare_EndEffect(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->end)
            kParts[i]->end(play, effect);
    }
}

static int Dare_Fire(PlayState* play, Player* link, int effect)
{
    int ret;

    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (!kParts[i]->fire)
            continue;
        ret = kParts[i]->fire(play, link, effect);
        if (ret >= 0)
            return ret;
    }
    return -1;
}

static int Dare_Busy(void)
{
    if (sDare.bannerLeft)
        return 1;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->busy && kParts[i]->busy())
            return 1;
    }
    return 0;
}

static void Dare_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    if (sDare.hurtWait && gChaosState.ctrl)
        sDare.hurtWait--;
    if (sDare.bannerLeft)
        sDare.bannerLeft--;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->update)
            kParts[i]->update(play, link);
    }
}

static void Dare_Paused(PlayState* play)
{
}

static void Dare_NewScene(void)
{
    Pack_LibNewScene();
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->newScene)
            kParts[i]->newScene();
    }
}

static void Dare_PreDraw(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->preDraw)
            kParts[i]->preDraw(play);
    }
}

static void Dare_PostDraw(PlayState* play)
{
    for (int i = PART_COUNT - 1; i >= 0; --i)
    {
        if (kParts[i]->postDraw)
            kParts[i]->postDraw(play);
    }
}

static void Dare_DrawHud(PlayState* play, Gfx** dl)
{
    u32 a;

    Pack_LibHudBegin(play, dl);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawHud)
            kParts[i]->drawHud(play, dl);
    }
    if (sDare.bannerLeft)
    {
        a = (sDare.bannerLeft < 10) ? sDare.bannerLeft * 25 : 250;
        Pack_Rect(dl, 0, 100, SCREEN_W, 130, a * 2 / 3);
        Dare_TextCentered(dl, 109, sDare.banner, (sDare.bannerColor & 0xffffff00) | a);
    }
    Pack_LibHudEnd(dl);
}

static int Dare_WantsLink(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->wantsLink && kParts[i]->wantsLink())
            return 1;
    }
    return 0;
}

static void Dare_LinkMatrix(Actor* link, PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->linkMatrix && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->linkMatrix(link, play);
    }
}

static void Dare_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->limb && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Dare_DrawWorld(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawWorld && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->drawWorld(play);
    }
}

static const ChaosPackApi kDareApi = {
    Dare_Init,
    Dare_CanPick,
    Dare_Start,
    Dare_EndEffect,
    Dare_Fire,
    Dare_Busy,
    Dare_Update,
    Dare_Paused,
    Dare_NewScene,
    Dare_PreDraw,
    Dare_PostDraw,
    Dare_DrawHud,
    Dare_WantsLink,
    Dare_LinkMatrix,
    Dare_Limb,
    Dare_DrawWorld,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (DARE_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, DARE_PACK, (void*)&kDareApi };
