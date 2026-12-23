/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): its entry points,
 * what its files share, and its gPackCore (the helpers every pack shares are
 * in the module: Custom_Chaos/chaos_lib.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "plus_local.h"

/*
 * The files of this pack (kParts), and its number: Custom_Chaos_Plus's own,
 * unless another pack of the Plus family includes this file with its own
 * (the Plus effects are split in packs small enough for MM to run a few
 * at once, each pack with a copy of what the files share)
 */
#if !defined(PLUS_PACK)
# define PLUS_PACK      CHAOS_PACK_PLUS
# define PLUS_PARTS     &kPlusView
#endif
#include "../Custom_Chaos/chaos_pack.inc"

#define MAX_STUNS       16
#define MAX_BYTES       32

typedef struct
{
    Actor*  actor;
    s16     id;
    u16     left;
    u16     color;
    u8      ice;
}
PlusStun;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      tag;
    u8      value;
}
PlusByte;

static struct
{
    PlusStun    stuns[MAX_STUNS];
    u8          stunCount;
    PlusByte    bytes[MAX_BYTES];
    u8          byteCount;
}
sPlus;

static const PlusPart* const kParts[] = {
    PLUS_PARTS
};

#define PART_COUNT  ((int)ARRAY_COUNT(kParts))

/*
 * What the files share
 */
int Plus_SwordOnB(void)
{
#if defined(GAME_OOT)
    u8 b = gSave.info.equips.buttonItems[0];
    return (b >= ITEM_OOT_SWORD_KOKIRI && b <= ITEM_OOT_SWORD_KNIFE_BIGGORON) || b == ITEM_OOT_SWORD_KNIFE_BROKEN;
#else
    u8 b = gSave.info.itemEquips.buttonItems[CUR_FORM][0];
    return (b >= ITEM_MM_SWORD_KOKIRI && b <= ITEM_MM_SWORD_GILDED + 1) || b == ITEM_MM_SWORD_MASTER;
#endif
}

/* The game skips the update of an actor with a freeze timer, and with it the
 * hit it took last frame: an actor with a hit waiting is let go for a frame */
void Plus_Hold(Actor* a)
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

int Plus_EnemyOk(PlayState* play, Actor* a)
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

void Plus_Stun(Actor* a, u16 frames, u16 color, u8 ice)
{
    PlusStun* s;

    s = NULL;
    for (int i = 0; i < sPlus.stunCount; ++i)
    {
        if (sPlus.stuns[i].actor == a)
            s = &sPlus.stuns[i];
    }
    if (!s)
    {
        if (sPlus.stunCount >= MAX_STUNS)
            return;
        s = &sPlus.stuns[sPlus.stunCount++];
        s->actor = a;
        s->id = a->id;
        s->left = 0;
    }
    if (s->left < frames)
        s->left = frames;
    s->color = color;
    s->ice = ice;
}

int Plus_Stunned(Actor* a)
{
    for (int i = 0; i < sPlus.stunCount; ++i)
    {
        if (sPlus.stuns[i].actor == a && sPlus.stuns[i].left)
            return 1;
    }
    return 0;
}

static void Plus_UpdateStuns(PlayState* play)
{
    PlusStun* s;
    int n;

    n = 0;
    for (int i = 0; i < sPlus.stunCount; ++i)
    {
        s = &sPlus.stuns[i];
        if (!s->left || !Plus_EnemyOk(play, s->actor) || s->actor->id != s->id)
            continue;
        Plus_Hold(s->actor);
        if (s->color != COLOR_NONE)
            Actor_SetColorFilter(s->actor, s->color, 200, 0, 3);
        if (gChaosState.ctrl)
            s->left--;
        sPlus.stuns[n++] = *s;
    }
    sPlus.stunCount = n;
}

/* The ones in ice: a block around them */
static void Plus_DrawIce(PlayState* play, Gfx** dl)
{
    PlusStun* s;
    Vec3f mid;
    f32 x;
    f32 y;
    f32 w;
    f32 h;
    int half;
    int tall;

    for (int i = 0; i < sPlus.stunCount; ++i)
    {
        s = &sPlus.stuns[i];
        if (!s->ice || !s->left || !Plus_EnemyOk(play, s->actor))
            continue;
        h = s->actor->focus.pos.y - s->actor->world.pos.y;
        if (h < 20.f)
            h = 20.f;
        if (h > 120.f)
            h = 120.f;
        mid = s->actor->world.pos;
        mid.y += h * 0.6f;
        if (!Pack_Project(play, &mid, &x, &y, &w))
            continue;
        half = Plus_Pixels(h * 0.6f, w);
        tall = Plus_Pixels(h * 0.75f, w);
        if (half < 4 || half > 140)
            continue;
        /* A block of ice: clear at the top, deep blue at the foot, two slanted
         * gleams across it, sparkles that come and go at its corners */
        Art_Panel(dl, x - half, y - tall, x + half, y + tall, 0xd0f4ff68, 0x58b0ff98, 0xe8fcffd8);
        Art_Line(dl, x - half * 0.7f, y - tall * 0.2f, x - half * 0.1f, y - tall * 0.8f, half * 0.12f + 1.f, 0xffffffb0);
        Art_Line(dl, x - half * 0.5f, y + tall * 0.1f, x + half * 0.4f, y - tall * 0.8f, half * 0.05f + 1.f, 0xffffff90);
        Art_Fill(dl, x - half + 2, y - tall + 2, x + half - 2, y - tall + 4, 0xffffffa0);
        w = Math_SinS((s16)(gChaosState.ticks * 0x800 + i * 0x4000));
        if (w > 0.f)
            Art_Icon(dl, ART_SPARK, x + half * 0.7f, y - tall * 0.75f, 10.f * w + 2.f, 0xffffffff);
        else
            Art_Icon(dl, ART_SPARK, x - half * 0.75f, y + tall * 0.5f, 2.f - 8.f * w, 0xffffffe0);
    }
}

void Plus_ShootAt(PlayState* play, Actor* target, f32 back, s16 params)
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

void Plus_Defeat(PlayState* play, Actor* a, s16 params)
{
    if (a->colChkInfo.health > 1)
        a->colChkInfo.health = 1;
    Plus_ShootAt(play, a, 35.f, params);
}

void Plus_VoidOut(PlayState* play)
{
#if defined(GAME_OOT)
    Play_TriggerVoidOut(play);
#else
    func_80169EFC(play);
#endif
}

s16 Plus_CamYaw(PlayState* play)
{
    Camera* camera;

    camera = Play_GetCamera(play, play->activeCamId);
    return camera ? Camera_GetCamDirYaw(camera) : 0;
}

static s8 Plus_ClampS8(f32 v)
{
    if (v > 127.f)
        return 127;
    if (v < -128.f)
        return -128;
    return (s8)v;
}

void Plus_SetStick(Input* input, s8 x, s8 y)
{
    input->cur.stick_x = input->rel.stick_x = x;
    input->cur.stick_y = input->rel.stick_y = y;
}

/* The stick read the camera's way (as the Chaos module's Tank Controls do):
 * up is the way the camera looks */
void Plus_StickWorld(PlayState* play, Input* input, s16 yaw, f32 amount)
{
    s16 angle;

    angle = yaw - Plus_CamYaw(play);
    Plus_SetStick(input, Plus_ClampS8(-amount * Math_SinS(angle)), Plus_ClampS8(amount * Math_CosS(angle)));
}

f32 Plus_StickAmount(Input* input)
{
    f32 x;
    f32 y;

    x = input->rel.stick_x;
    y = input->rel.stick_y;
    return sqrtf(x * x + y * y);
}

void Plus_Press(Input* input, u16 buttons)
{
    input->cur.button |= buttons;
    input->press.button |= buttons;
}

void Plus_Release(Input* input, u16 buttons)
{
    input->cur.button &= ~buttons;
    input->press.button &= ~buttons;
    input->rel.button &= ~buttons;
}

/* Pack_Project's w is about the distance: at 60 degrees, about 208 pixels for
 * a unit one unit away */
int Plus_Pixels(f32 units, f32 w)
{
    if (w < 1.f)
        w = 1.f;
    return (int)(units * 208.f / w);
}

Actor* Plus_NearestEnemy(PlayState* play, const Vec3f* pos, f32 range, int ground)
{
    Actor* best;
    f32 d;

    best = NULL;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (ground && !(a->bgCheckFlags & BGCHECKFLAG_GROUND))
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

Actor* Plus_FindActor(PlayState* play, int cat, s16 id)
{
    for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
    {
        if (a->id == id && a->update)
            return a;
    }
    return NULL;
}

void Plus_SetHealth(s16 health)
{
    Pack_SetHealth(health);
}

/* A byte for each enemy and tag (Health Bars' most health seen, Shrinking
 * Enemies' hits...): forgotten once the enemy is gone */
u8* Plus_ActorByte(Actor* a, u8 tag, u8 make)
{
    PlusByte* b;

    for (int i = 0; i < sPlus.byteCount; ++i)
    {
        b = &sPlus.bytes[i];
        if (b->actor == a && b->id == a->id && b->tag == tag)
            return &b->value;
    }
    if (!make || sPlus.byteCount >= MAX_BYTES)
        return NULL;
    b = &sPlus.bytes[sPlus.byteCount++];
    b->actor = a;
    b->id = a->id;
    b->tag = tag;
    b->value = 0;
    return &b->value;
}

static void Plus_UpdateBytes(PlayState* play)
{
    int n;

    n = 0;
    for (int i = 0; i < sPlus.byteCount; ++i)
    {
        if (Plus_EnemyOk(play, sPlus.bytes[i].actor) && sPlus.bytes[i].actor->id == sPlus.bytes[i].id)
            sPlus.bytes[n++] = sPlus.bytes[i];
    }
    sPlus.byteCount = n;
}

void Plus_AddRupees(s16 n)
{
    Pack_AddRupees(n);
}

void Plus_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

void Plus_Number(char* buf, int n)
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

/* Filled, in bands two pixels high (a shadow on the floor, a spotlight) */
void Plus_Ellipse(Gfx** dl, int cx, int cy, int rx, int ry, u32 rgba)
{
    Art_Oval(dl, cx, cy, rx, ry, rgba);
}

/* Two sets of lights, one for the frame being drawn and one for the next:
 * the RSP reads them after this frame's code has run */
static Lights1 sPlusLights[2];

void Plus_LinkLights(PlayState* play, u32 rgb)
{
    Lights1* l;
    u8 r;
    u8 g;
    u8 b;

    l = &sPlusLights[play->state.frameCount & 1];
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

void Plus_TextCentered(Gfx** dl, int y, const char* str, u32 rgba)
{
    Pack_TextCentered(dl, SCREEN_W / 2, y, str, rgba);
}

void Plus_BigCentered(Gfx** dl, int y, const char* str, u32 rgba, int scale)
{
    Pack_TextBig(dl, (SCREEN_W - Pack_TextWidth(str) * scale) / 2, y, str, rgba, scale);
}

/*
 * The pack's entry points (ChaosPackApi)
 */
static void Plus_Init(const ChaosCore* core)
{
    Pack_LibInit(core);
    sPlus.stunCount = 0;
    sPlus.byteCount = 0;
}

static int Plus_CanPick(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->canPick && !kParts[i]->canPick(play, effect))
            return 0;
    }
    return 1;
}

static void Plus_Start(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->start)
            kParts[i]->start(play, effect);
    }
}

static void Plus_EndEffect(PlayState* play, int effect)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->end)
            kParts[i]->end(play, effect);
    }
}

static int Plus_Fire(PlayState* play, Player* link, int effect)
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

static int Plus_Busy(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->busy && kParts[i]->busy())
            return 1;
    }
    return 0;
}

static void Plus_Update(PlayState* play, Player* link)
{
    Pack_LibUpdate(play, link);
    Plus_UpdateBytes(play);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->update)
            kParts[i]->update(play, link);
    }
    Plus_UpdateStuns(play);
}

static void Plus_Paused(PlayState* play)
{
}

static void Plus_NewScene(void)
{
    Pack_LibNewScene();
    sPlus.stunCount = 0;
    sPlus.byteCount = 0;
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->newScene)
            kParts[i]->newScene();
    }
}

static void Plus_PreDraw(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->preDraw)
            kParts[i]->preDraw(play);
    }
}

static void Plus_PostDraw(PlayState* play)
{
    for (int i = PART_COUNT - 1; i >= 0; --i)
    {
        if (kParts[i]->postDraw)
            kParts[i]->postDraw(play);
    }
}

static void Plus_DrawHud(PlayState* play, Gfx** dl)
{
    Pack_LibHudBegin(play, dl);
    Plus_DrawIce(play, dl);
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawHud)
            kParts[i]->drawHud(play, dl);
    }
    Pack_LibHudEnd(dl);
}

static int Plus_WantsLink(void)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->wantsLink && kParts[i]->wantsLink())
            return 1;
    }
    return 0;
}

static void Plus_LinkMatrix(Actor* link, PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->linkMatrix && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->linkMatrix(link, play);
    }
}

static void Plus_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->limb && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Plus_DrawWorld(PlayState* play)
{
    for (int i = 0; i < PART_COUNT; ++i)
    {
        if (kParts[i]->drawWorld && kParts[i]->wantsLink && kParts[i]->wantsLink())
            kParts[i]->drawWorld(play);
    }
}

static const ChaosPackApi kPlusApi = {
    Plus_Init,
    Plus_CanPick,
    Plus_Start,
    Plus_EndEffect,
    Plus_Fire,
    Plus_Busy,
    Plus_Update,
    Plus_Paused,
    Plus_NewScene,
    Plus_PreDraw,
    Plus_PostDraw,
    Plus_DrawHud,
    Plus_WantsLink,
    Plus_LinkMatrix,
    Plus_Limb,
    Plus_DrawWorld,
};

/* Type 0x12: a Chaos Mode effect pack, its id its number (PLUS_PACK), not an actor (lib/combo/patch-build/index.ts) */
__attribute__((section(".meta"), used)) static OvlInfoMetaActor __meta = { { 0x12 }, PLUS_PACK, (void*)&kPlusApi };
