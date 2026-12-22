/*
 * Fork: Chaos Mode's effect pack "Meme" (see meme_local.h): its entry points,
 * what its files share, and its gPackCore (the helpers every pack shares are
 * in the module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "meme_local.h"

/*
 * The files of this pack (kParts), and its number: Custom_Chaos_Meme's own,
 * unless another pack of the Meme family includes this file with its own
 * (the Meme effects are split in packs small enough for MM's heap, each
 * pack with a copy of what the files share)
 */
#if !defined(MEME_PACK)
# define MEME_PACK      CHAOS_PACK_MEME
# define MEME_PARTS     &kMemeGames
#endif
#include "../Custom_Chaos/chaos_pack.inc"

#if defined(GAME_OOT)
u32 SurfaceType_GetMaterial(CollisionContext* colCtx, CollisionPoly* poly, s32 bgId);
#endif

/* Vanilla: the color of the black and white filter, see-through when its alpha is 0 */
#if defined(GAME_OOT)
# define VIS_MONO_COLOR ((u8*)0x8011d160)   /* gVisMonoColor */
#else
# define VIS_MONO_COLOR ((u8*)0x801f6d30)   /* gPlayVisMonoColor */
#endif

static struct
{
    /* The view as it was before this pack changed it, and as this pack left it */
    u8          viewBegun;
    u8          viewSet;
    Vec3f       baseEye;
    Vec3f       baseAt;
    Vec3f       baseUp;
    f32         baseFovy;
    Vec3f       setEye;
    Vec3f       setAt;
    Vec3f       setUp;
    f32         setFovy;
    /* The black and white filter */
    u8          monoSet;
    u8          mono[4];
    /* The picture's box */
    u8          portSet;
    Viewport    port;
}
sMeme;

static const MemePart* const kParts[] = {
    MEME_PARTS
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
void Meme_Hold(Actor* a)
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

int Meme_EnemyOk(PlayState* play, Actor* a)
{
    if (!a)
        return 0;
    for (Actor* e = Pack_Enemies(play); e; e = e->next)
    {
        if (e == a)
            return e->update != NULL;
    }
    return 0;
}

void Meme_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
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

void Meme_Defeat(PlayState* play, Actor* a, s16 params)
{
    if (a->colChkInfo.health > 1)
        a->colChkInfo.health = 1;
    Meme_ShootAt(play, a, 35.f, params);
}

s16 Meme_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
}

void Meme_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

void Meme_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

f32 Meme_StickAmount(Input* input)
{
    f32 x;
    f32 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    return sqrtf(x * x + y * y);
}

void Meme_BlockInput(Input* input)
{
    Meme_SetStick(input, 0, 0);
    Meme_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | L_TRIG | START_BUTTON
        | U_CBUTTONS | D_CBUTTONS | L_CBUTTONS | R_CBUTTONS | U_JPAD | D_JPAD | L_JPAD | R_JPAD);
}

int Meme_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

Actor* Meme_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range)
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

void Meme_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

void Meme_Number(char* buf, int n)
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

void Meme_Copy(char* dst, const char* src)
{
    dst[0] = 0;
    Meme_Cat(dst, src);
}

void Meme_Cat(char* dst, const char* src)
{
    while (*dst)
        dst++;
    while (*src)
        *dst++ = *src++;
    *dst = 0;
}

void Meme_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba)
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
static Lights1 sMemeLights[2];

void Meme_LinkLights(PlayState* play, u32 rgb)
{
    Lights1* l;
    u8 r;
    u8 g;
    u8 b;

    l = &sMemeLights[play->state.frameCount & 1];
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

void Meme_TextCentered(Gfx** dl, int y, const char* str, u32 rgba)
{
    Pack_TextCentered(dl, SCREEN_W / 2, y, str, rgba);
}

void Meme_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale)
{
    Pack_TextBig(dl, (SCREEN_W - Pack_TextWidth(str) * scale) / 2, y, str, rgba, scale);
}

f32 Meme_FloorAt(PlayState* play, const Vec3f* pos, f32 up)
{
    Vec3f p;

    p = *pos;
    p.y += up;
    return Pack_Floor(play, &p);
}

static int Meme_CanClone(Actor* a)
{
    for (int i = 0; i < (int)ARRAY_COUNT(kClones); ++i)
    {
        if (kClones[i] == a->id)
            return 1;
    }
    return 0;
}

Actor* Meme_Clonable(PlayState* play, const Vec3f* near)
{
    Actor* best;
    f32 range;
    f32 d;

    best = NULL;
    range = 100000.f;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !Meme_CanClone(a))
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

int Meme_Clone(PlayState* play, Actor* model, const Vec3f* pos, f32 scale)
{
    Actor* a;

    if (!model || !Meme_CanClone(model))
        return 0;
    a = Actor_Spawn(&play->actorCtx, play, model->id, pos->x, pos->y, pos->z, 0, (s16)Rand_Next(), 0, model->params);
    if (!a)
        return 0;
    if (scale != 1.f)
    {
        a->scale.x *= scale;
        a->scale.y *= scale;
        a->scale.z *= scale;
    }
    return 1;
}

u32 Meme_Floor(PlayState* play, Player* link)
{
    if (!link->actor.floorPoly || !(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND))
        return 0xff;
    return (u32)SurfaceType_GetMaterial(&play->colCtx, link->actor.floorPoly, link->actor.floorBgId);
}

static int Meme_Same(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

/* What the game didn't write again since the frame was drawn is still ours */
static void Meme_ViewRestore(PlayState* play)
{
    View* view;

    if (!sMeme.viewSet)
        return;
    view = &play->view;
    if (view->fovy == sMeme.setFovy)
        view->fovy = sMeme.baseFovy;
    if (Meme_Same(&view->up, &sMeme.setUp))
        view->up = sMeme.baseUp;
    if (Meme_Same(&view->eye, &sMeme.setEye))
        view->eye = sMeme.baseEye;
    if (Meme_Same(&view->at, &sMeme.setAt))
        view->at = sMeme.baseAt;
    sMeme.viewSet = 0;
}

View* Meme_View(PlayState* play)
{
    View* view;

    view = &play->view;
    if (!sMeme.viewBegun)
    {
        sMeme.baseEye = view->eye;
        sMeme.baseAt = view->at;
        sMeme.baseUp = view->up;
        sMeme.baseFovy = view->fovy;
        sMeme.viewBegun = 1;
    }
    return view;
}

void Meme_Mono(u8 r, u8 g, u8 b, u8 a)
{
    if (!sMeme.monoSet)
        memcpy(sMeme.mono, VIS_MONO_COLOR, 4);
    sMeme.monoSet = 1;
    VIS_MONO_COLOR[0] = r;
    VIS_MONO_COLOR[1] = g;
    VIS_MONO_COLOR[2] = b;
    VIS_MONO_COLOR[3] = a;
}

void Meme_Viewport(PlayState* play, int x0, int y0, int x1, int y1)
{
    Viewport* port;

    port = &play->view.viewport;
    if (!sMeme.portSet)
        sMeme.port = *port;
    sMeme.portSet = 1;
    port->leftX = x0;
    port->topY = y0;
    port->rightX = x1;
    port->bottomY = y1;
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Meme_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
    sMeme.viewBegun = 0;
    sMeme.viewSet = 0;
    sMeme.monoSet = 0;
    sMeme.portSet = 0;
}

static int Meme_CanPick(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->canPick && !kParts[i]->canPick(play, effect))
            return 0;
    }
    return 1;
}

static void Meme_Start(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->start)
            kParts[i]->start(play, effect);
    }
}

static void Meme_EndEffect(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->end)
            kParts[i]->end(play, effect);
    }
}

static int Meme_Fire(PlayState* play, Player* link, int effect)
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

static int Meme_Busy(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->busy && kParts[i]->busy())
            return 1;
    }
    return 0;
}

static void Meme_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->update)
            kParts[i]->update(play, link);
    }
}

static void Meme_Paused(PlayState* play)
{
}

static void Meme_NewScene(void)
{
    Pack_LibNewScene();
    sMeme.viewSet = 0;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->newScene)
            kParts[i]->newScene();
    }
}

static void Meme_PreDraw(PlayState* play)
{
    View* view;

    Meme_ViewRestore(play);
    sMeme.viewBegun = 0;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->preDraw)
            kParts[i]->preDraw(play);
    }
    if (sMeme.viewBegun)
    {
        view = &play->view;
        if (view->fovy < 10.f)
            view->fovy = 10.f;
        if (view->fovy > 150.f)
            view->fovy = 150.f;
        sMeme.setEye = view->eye;
        sMeme.setAt = view->at;
        sMeme.setUp = view->up;
        sMeme.setFovy = view->fovy;
        sMeme.viewSet = 1;
        sMeme.viewBegun = 0;
    }
}

static void Meme_PostDraw(PlayState* play)
{
    for (int i = PART_COUNT - 1; i >= 0; --i)
    {
        if (kParts[i]->postDraw)
            kParts[i]->postDraw(play);
    }
    if (sMeme.monoSet)
    {
        memcpy(VIS_MONO_COLOR, sMeme.mono, 4);
        sMeme.monoSet = 0;
    }
    if (sMeme.portSet)
    {
        play->view.viewport = sMeme.port;
        sMeme.portSet = 0;
    }
    Meme_ViewRestore(play);
}

static void Meme_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawHud)
            kParts[i]->drawHud(play, dl);
    }
    Pack_LibHudEnd(dl);
}

static int Meme_WantsLink(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->wantsLink && kParts[i]->wantsLink())
            return 1;
    }
    return 0;
}

static void Meme_LinkMatrix(Actor* link, PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->linkMatrix && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->linkMatrix(link, play);
    }
}

static void Meme_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
}

static void Meme_DrawWorld(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawWorld && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->drawWorld(play);
    }
}

static const ChaosPackApi kMemeApi = {
    Meme_Init,
    Meme_CanPick,
    Meme_Start,
    Meme_EndEffect,
    Meme_Fire,
    Meme_Busy,
    Meme_Update,
    Meme_Paused,
    Meme_NewScene,
    Meme_PreDraw,
    Meme_PostDraw,
    Meme_DrawHud,
    Meme_WantsLink,
    Meme_LinkMatrix,
    Meme_Limb,
    Meme_DrawWorld,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (MEME_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, MEME_PACK, (void*)&kMemeApi };
