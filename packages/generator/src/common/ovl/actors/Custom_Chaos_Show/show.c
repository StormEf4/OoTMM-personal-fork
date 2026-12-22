/*
 * Fork: Chaos Mode's "Show" packs (see show_local.h): its entry points,
 * what its files share, and its gPackCore (the helpers every pack shares are
 * in the module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "show_local.h"

/*
 * The files of this pack (kParts), and its number: Custom_Chaos_Show's own,
 * unless another pack of the Show family includes this file with its own
 * (the Show effects are split in packs small enough for MM to run a few
 * at once, each pack with a copy of what the files share)
 */
#if !defined(SHOW_PACK)
# define SHOW_PACK      CHAOS_PACK_SHOW
# define SHOW_PARTS     &kShowGames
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
    /* A line across the middle of the screen */
    char        banner[40];
    u32         bannerColor;
    u8          bannerLeft;
}
sShow;

static const ShowPart* const kParts[] = {
    SHOW_PARTS
};

#define PART_COUNT  ((int)ARRAY_COUNT(kParts))

/*
 * What the files share
 */
void Show_Hold(Actor* a)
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

int Show_ActorOk(PlayState* play, Actor* a, int cat)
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

int Show_EnemyOk(PlayState* play, Actor* a)
{
    return Show_ActorOk(play, a, ACTORCAT_ENEMY);
}

void Show_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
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

void Show_Defeat(PlayState* play, Actor* a, s16 params)
{
    if (a->colChkInfo.health > 1)
        a->colChkInfo.health = 1;
    Show_ShootAt(play, a, 35.f, params);
}

Actor* Show_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range)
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

s16 Show_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
}

static s8 Show_ClampS8(f32 v)
{
    if (v > 127.f)
        return 127;
    if (v < -128.f)
        return -128;
    return (s8)v;
}

void Show_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

/* The stick read the camera's way: up is the way the camera looks */
void Show_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount)
{
    s16 angle;

    angle = yaw - Show_CamYaw(play);
    Show_SetStick(input, Show_ClampS8(-amount * Math_SinS(angle)), Show_ClampS8(amount * Math_CosS(angle)));
}

s16 Show_StickYaw(PlayState* play, Input* input)
{
    Vec3f origin = { 0.f, 0.f, 0.f };
    Vec3f dir;

    dir.x = -(f32)input->rel.stick_x;
    dir.y = 0.f;
    dir.z = (f32)input->rel.stick_y;
    return Math_Vec3f_Yaw(&origin, &dir) + Show_CamYaw(play);
}

f32 Show_StickAmount(Input* input)
{
    f32 x;
    f32 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    return sqrtf(x * x + y * y);
}

void Show_Press(Input* input, u16 buttons)
{
    input->cur.button |= buttons;
    input->press.button |= buttons;
}

void Show_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

void Show_BlockInput(Input* input)
{
    Show_SetStick(input, 0, 0);
    Show_Release(input, A_BUTTON | B_BUTTON | Z_TRIG | R_TRIG | L_TRIG | START_BUTTON | U_CBUTTONS | D_CBUTTONS
        | L_CBUTTONS | R_CBUTTONS | U_JPAD | D_JPAD | L_JPAD | R_JPAD);
}

void Show_Turn(Player* link, s16 yaw)
{
    link->actor.shape.rot.y = yaw;
    link->actor.world.rot.y = yaw;
    LINK_YAW(link) = yaw;
}

void Show_Stop(PlayState* play, Input* input)
{
    Pack_FreezeAll(play, 2, 1);
    Show_BlockInput(input);
}

int Show_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

void Show_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

void Show_Number(char* buf, int n)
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

void Show_Cat(char* dst, const char* src)
{
    while (*dst)
        dst++;
    while (*src)
        *dst++ = *src++;
    *dst = 0;
}

void Show_Copy(char* dst, const char* src)
{
    dst[0] = 0;
    Show_Cat(dst, src);
}

void Show_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba)
{
    Art_Oval(dl, cx, cy, rx, ry, rgba);
}

void Show_Line(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba)
{
    Art_Line(dl, x0, y0, x1, y1, thick, rgba);
}

/* An arrow from (x0, y0) pointing at (x1, y1), a dark edge around it */
void Show_Arrow(Gfx** dl, int x0, int y0, int x1, int y1, int thick, u32 rgba)
{
    f32 dx;
    f32 dy;
    f32 len;
    f32 head;
    int hx[2];
    int hy[2];

    dx = x1 - x0;
    dy = y1 - y0;
    len = sqrtf(dx * dx + dy * dy);
    if (len < 1.f)
        return;
    dx /= len;
    dy /= len;
    head = thick * 2.5f + 4.f;
    /* The head's two strokes, 30 degrees off the shaft */
    hx[0] = x1 - (int)(head * (dx * 0.866f - dy * 0.5f));
    hy[0] = y1 - (int)(head * (dx * 0.5f + dy * 0.866f));
    hx[1] = x1 - (int)(head * (dx * 0.866f + dy * 0.5f));
    hy[1] = y1 - (int)(head * (-dx * 0.5f + dy * 0.866f));
    for (int pass = 0; pass < 2; ++pass)
    {
        int t = pass ? thick : thick + 2;
        u32 c = pass ? rgba : (Art_Shade(rgba, -0.6f) & 0xffffff00) | (rgba & 0xff);

        Show_Line(dl, x0, y0, x1, y1, t, c);
        Show_Line(dl, x1, y1, hx[0], hy[0], t, c);
        Show_Line(dl, x1, y1, hx[1], hy[1], t, c);
    }
}

void Show_TextCentered(Gfx** dl, int y, const char* str, u32 rgba)
{
    Art_Text(dl, (SCREEN_W - Art_TextWidth(str, TEXT_SIZE)) * 0.5f, y, str, rgba, TEXT_SIZE, ART_SHADOW);
}

void Show_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale)
{
    Art_Text(dl, (SCREEN_W - Art_TextWidth(str, TEXT_SIZE * scale)) * 0.5f, y, str, rgba, TEXT_SIZE * scale, ART_TITLE);
}

/* A text box like the game's, at the bottom: up to three lines */
void Show_TextBox(Gfx** dl, const char* text, int chars)
{
    char line[44];
    int row;
    int n;
    int i;

    /* Like the game's: dark, rounded, see-through, the words with a shadow */
    Art_Panel(dl, 34, 160, 286, 222, 0x181828d0, 0x000008e0, 0xffffff30);
    row = 0;
    n = 0;
    for (i = 0; text[i] && i < chars && row < 3; ++i)
    {
        if (text[i] == '\n' || n >= (int)sizeof(line) - 1)
        {
            line[n] = 0;
            Art_Text(dl, 46, 167 + row * 16, line, 0xffffffff, 13.f, ART_SHADOW);
            row++;
            n = 0;
            if (text[i] == '\n')
                continue;
        }
        line[n++] = text[i];
    }
    if (row < 3 && n)
    {
        line[n] = 0;
        Art_Text(dl, 46, 167 + row * 16, line, 0xffffffff, 13.f, ART_SHADOW);
    }
    /* All of it shown: the game's bobbing green arrow */
    if (!text[i])
    {
        f32 by = 212.f + Math_SinS((s16)(gChaosState.ticks * 0x1000)) * 1.5f;

        for (int k = 0; k < 4; ++k)
            Art_Fill(dl, 156 + k, by + k, 165 - k, by + k + 1, 0x40e060ff);
    }
}

/* Link's face: his skin, his hat and hair, his eyes and mouth by mood */
void Show_Face(Gfx** dl, int cx, int cy, int size, int mood)
{
    /* In hundredths of his face's half width */
    static const ArtPiece kHead[] = {
        /* The hat's tip flopping back, his pointed ears */
        { ART_OVAL, 95, -95, 55, 30, { 0x307e30ff } },
        { ART_OVAL | ART_MIRROR, 105, 0, 38, 15, { 0xcfaa88ff } },
        /* His face with a darker edge, his cheeks */
        { ART_OVAL, 0, 5, 106, 109, { 0xaa8c70ff } },
        { ART_OVAL, 0, 0, 100, 102, { 0xf4c8a0ff } },
        { (ART_SOFT + ART_GLOW) | ART_MIRROR, 55, 32, 30, 30, { 0xff707060 } },
        /* His bangs, then the hat over them */
        { ART_OVAL, 0, -50, 95, 30, { 0xf0c840ff } },
        { ART_OVAL | ART_MIRROR, 56, -31, 28, 24, { 0xf0c840ff } },
        { ART_OVAL, 0, -78, 102, 42, { 0x40a840ff } },
        { ART_SOFT + ART_GLOW, -35, -90, 40, 34, { 0xffffff50 } },
    };
    static const ArtPiece kCalm[] = {
        { ART_OVAL | ART_MIRROR, 45, 0, 20, 28, { 0xffffffff } },
        { ART_OVAL | ART_MIRROR, 47, 4, 14, 21, { 0x2060c0ff } },
        { ART_OVAL | ART_MIRROR, 47, 5, 7, 8, { 0x101830ff } },
        { ART_OVAL | ART_MIRROR, 42, -6, 6, 6, { 0xffffffff } },
        { ART_OVAL, 0, 48, 24, 12, { 0x904030ff } },
        { ART_OVAL, 0, 42, 26, 10, { 0xf4c8a0ff } },
    };
    static const ArtPiece kGrin[] = {
        { ART_OVAL, 0, 42, 50, 27, { 0x602020ff } },
        { ART_OVAL, 0, 38, 44, 15, { 0xffffffff } },
        { ART_FILL, -55, 12, 55, 28, { 0xf4c8a0ff } },
    };
    static const ArtPiece kShock[] = {
        { ART_OVAL | ART_MIRROR, 45, 0, 29, 31, { 0xffffffff } },
        { ART_OVAL | ART_MIRROR, 45, 0, 8, 8, { 0x202020ff } },
        { ART_OVAL, 0, 54, 25, 31, { 0x602020ff } },
        { ART_OVAL, 0, 66, 15, 12, { 0xe05060ff } },
    };
    f32 r;
    f32 k;
    f32 eye;

    r = size * 0.5f;
    k = r * 0.01f;
    Art_Pieces(dl, kHead, ARRAY_COUNT(kHead), cx, cy, k);
    if (mood == FACE_SHOCK)
        Art_Pieces(dl, kShock, ARRAY_COUNT(kShock), cx, cy, k);
    else if (mood == FACE_HURT)
    {
        /* Crossed-out eyes, a flat mouth */
        eye = r * 0.2f > 1.f ? r * 0.2f : 1.f;
        for (int s = -1; s <= 1; s += 2)
        {
            Show_Line(dl, cx + s * r * 0.45f - eye, cy - eye, cx + s * r * 0.45f + eye, cy + eye, 2, 0x202020ff);
            Show_Line(dl, cx + s * r * 0.45f - eye, cy + eye, cx + s * r * 0.45f + eye, cy - eye, 2, 0x202020ff);
        }
        Show_Line(dl, cx - r * 0.3f, cy + r * 0.55f, cx + r * 0.3f, cy + r * 0.5f, 2, 0x602020ff);
    }
    else
    {
        /* The grin goes over the calm eyes, in place of the smile */
        Art_Pieces(dl, kCalm, mood == FACE_GRIN ? 4 : ARRAY_COUNT(kCalm), cx, cy, k);
        if (mood == FACE_GRIN)
            Art_Pieces(dl, kGrin, ARRAY_COUNT(kGrin), cx, cy, k);
    }
}

void Show_Banner(const char* text, u32 rgba, u8 frames)
{
    int i;

    for (i = 0; text[i] && i < (int)sizeof(sShow.banner) - 1; ++i)
        sShow.banner[i] = text[i];
    sShow.banner[i] = 0;
    sShow.bannerColor = rgba;
    sShow.bannerLeft = frames;
}

int Show_HurtTaken(void)
{
    s16 health;

    health = gSave.info.playerData.health;
    if (!gChaosState.ctrl || health <= 0 || health >= gChaosState.health)
        return 0;
    return gChaosState.health - health;
}

/* The game counts a hit on Link in his own update: the collision of the last
 * frame left it here */
int Show_HitPending(Player* link)
{
    return link->invincibilityTimer == 0 && (link->cylinder.base.acFlags & AC_HIT) && link->actor.colChkInfo.damage;
}

void Show_LethalHit(Player* link)
{
    if (!Show_HitPending(link))
        return;
    /* Low enough that the most the game takes (halved by double defense) is all he has */
    if (gSave.info.playerData.health > 0x40)
        Pack_SetHealth(0x40);
    link->actor.colChkInfo.damage = 0xff;
}

void Show_CancelHit(Player* link)
{
    if (Show_HitPending(link))
        link->actor.colChkInfo.damage = 0;
}

f32 Show_FloorAt(PlayState* play, const Vec3f* pos, f32 up)
{
    Vec3f p;

    p = *pos;
    p.y += up;
    return Pack_Floor(play, &p);
}

int Show_Blocked(PlayState* play, const Vec3f* from, const Vec3f* to)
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

void Show_StepToward(PlayState* play, Actor* a, const Vec3f* to, f32 speed)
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
    y = Show_FloorAt(play, &next, 40.f);
    if (y < a->world.pos.y - 60.f || y > a->world.pos.y + 40.f)
        return;
    if (Show_Blocked(play, &a->world.pos, &next))
        return;
    a->world.pos.x = next.x;
    a->world.pos.z = next.z;
    if (a->gravity == 0.f)
        a->world.pos.y = y + (a->world.pos.y - y > 0.f ? a->world.pos.y - y : 0.f);
}

int Show_Outside(PlayState* play, const Vec3f* pos, f32 margin)
{
    f32 x;
    f32 y;
    f32 w;

    if (!Pack_Project(play, pos, &x, &y, &w))
        return 1;
    return x < -margin || x > SCREEN_W + margin || y < -margin || y > SCREEN_H + margin;
}

int Show_SwordOnB(void)
{
#if defined(GAME_OOT)
    u8 b = gSave.info.equips.buttonItems[0];
    return (b >= ITEM_OOT_SWORD_KOKIRI && b <= ITEM_OOT_SWORD_KNIFE_BIGGORON) || b == ITEM_OOT_SWORD_KNIFE_BROKEN;
#else
    u8 b = gSave.info.itemEquips.buttonItems[CUR_FORM][0];
    return (b >= ITEM_MM_SWORD_KOKIRI && b <= ITEM_MM_SWORD_GILDED + 1) || b == ITEM_MM_SWORD_MASTER;
#endif
}

void Show_VoidOut(PlayState* play)
{
#if defined(GAME_OOT)
    Play_TriggerVoidOut(play);
#else
    func_80169EFC(play);
#endif
}

static int Show_Same(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

/* What the game didn't write again since the frame was drawn is still ours */
static void Show_ViewRestore(PlayState* play)
{
    View* view;

    if (!sShow.viewSet)
        return;
    view = &play->view;
    if (view->fovy == sShow.setFovy)
        view->fovy = sShow.baseFovy;
    if (Show_Same(&view->up, &sShow.setUp))
        view->up = sShow.baseUp;
    if (Show_Same(&view->eye, &sShow.setEye))
        view->eye = sShow.baseEye;
    if (Show_Same(&view->at, &sShow.setAt))
        view->at = sShow.baseAt;
    sShow.viewSet = 0;
}

View* Show_View(PlayState* play)
{
    View* view;

    view = &play->view;
    if (!sShow.viewBegun)
    {
        sShow.baseEye = view->eye;
        sShow.baseAt = view->at;
        sShow.baseUp = view->up;
        sShow.baseFovy = view->fovy;
        sShow.viewBegun = 1;
    }
    return view;
}

void Show_Mono(u8 r, u8 g, u8 b, u8 a)
{
    if (!sShow.monoSet)
        memcpy(sShow.mono, VIS_MONO_COLOR, 4);
    sShow.monoSet = 1;
    VIS_MONO_COLOR[0] = r;
    VIS_MONO_COLOR[1] = g;
    VIS_MONO_COLOR[2] = b;
    VIS_MONO_COLOR[3] = a;
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Show_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
    sShow.viewBegun = 0;
    sShow.viewSet = 0;
    sShow.monoSet = 0;
    sShow.bannerLeft = 0;
}

static int Show_CanPick(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->canPick && !kParts[i]->canPick(play, effect))
            return 0;
    }
    return 1;
}

static void Show_Start(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->start)
            kParts[i]->start(play, effect);
    }
}

static void Show_EndEffect(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->end)
            kParts[i]->end(play, effect);
    }
}

static int Show_Fire(PlayState* play, Player* link, int effect)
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

static int Show_Busy(void)
{
    if (sShow.bannerLeft)
        return 1;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->busy && kParts[i]->busy())
            return 1;
    }
    return 0;
}

static void Show_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    if (sShow.bannerLeft)
        sShow.bannerLeft--;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->update)
            kParts[i]->update(play, link);
    }
}

static void Show_Paused(PlayState* play)
{
}

static void Show_NewScene(void)
{
    Pack_LibNewScene();
    sShow.viewSet = 0;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->newScene)
            kParts[i]->newScene();
    }
}

static void Show_PreDraw(PlayState* play)
{
    View* view;

    Show_ViewRestore(play);
    sShow.viewBegun = 0;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->preDraw)
            kParts[i]->preDraw(play);
    }
    if (sShow.viewBegun)
    {
        view = &play->view;
        if (view->fovy < 10.f)
            view->fovy = 10.f;
        if (view->fovy > 150.f)
            view->fovy = 150.f;
        sShow.setEye = view->eye;
        sShow.setAt = view->at;
        sShow.setUp = view->up;
        sShow.setFovy = view->fovy;
        sShow.viewSet = 1;
        sShow.viewBegun = 0;
    }
}

static void Show_PostDraw(PlayState* play)
{
    for (int i = PART_COUNT - 1; i >= 0; --i)
    {
        if (kParts[i]->postDraw)
            kParts[i]->postDraw(play);
    }
    if (sShow.monoSet)
    {
        memcpy(VIS_MONO_COLOR, sShow.mono, 4);
        sShow.monoSet = 0;
    }
    Show_ViewRestore(play);
}

static void Show_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawHud)
            kParts[i]->drawHud(play, dl);
    }
    if (sShow.bannerLeft)
        Art_Banner(dl, sShow.banner, sShow.bannerColor, sShow.bannerLeft);
    Pack_LibHudEnd(dl);
}

static int Show_WantsLink(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->wantsLink && kParts[i]->wantsLink())
            return 1;
    }
    return 0;
}

static void Show_LinkMatrix(Actor* link, PlayState* play)
{
}

static void Show_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->limb)
            kParts[i]->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Show_DrawWorld(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawWorld && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->drawWorld(play);
    }
}

static const ChaosPackApi kShowApi = {
    Show_Init,
    Show_CanPick,
    Show_Start,
    Show_EndEffect,
    Show_Fire,
    Show_Busy,
    Show_Update,
    Show_Paused,
    Show_NewScene,
    Show_PreDraw,
    Show_PostDraw,
    Show_DrawHud,
    Show_WantsLink,
    Show_LinkMatrix,
    Show_Limb,
    Show_DrawWorld,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (SHOW_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, SHOW_PACK, (void*)&kShowApi };
