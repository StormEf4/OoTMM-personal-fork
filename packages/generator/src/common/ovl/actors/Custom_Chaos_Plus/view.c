/*
 * Fork: Chaos Mode's "Plus" packs (see plus_local.h): the picture and
 * the camera.
 *
 * The cameras change play->view right before the frame is drawn, after the
 * BasicScreen pack's (BasicScreen_View in its screen.c), and put
 * the view back right after it is drawn (View_PreDraw, View_PostDraw): the
 * game's camera never knows.
 * Only one camera effect runs at a time (G_CAMERA), and one field of view
 * effect (G_FOV).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "plus_local.h"

/* Vanilla: the color of the black and white filter, see-through when its alpha is 0 */
#if defined(GAME_OOT)
# define VIS_MONO_COLOR ((u8*)0x8011d160)   /* gVisMonoColor */
#else
# define VIS_MONO_COLOR ((u8*)0x801f6d30)   /* gPlayVisMonoColor */
#endif

#define P1_FIRST_PERSON (1 << 20)
#define MAX_SPLATS      6
#define SPLAT_LIFE      (6 * FPS)
#define MAX_DROPS       14
#define CARD_TIME       FPS
#define DWI_FALL        (FPS * 3 / 2)               /* Deal With It: the glasses come down... */
#define DWI_EDIT        (DWI_FALL + 6 * FPS)        /* ...then the edit, until this frame */
#define MAX_MARKERS     6

typedef struct
{
    s16 x;
    s16 y;
    u8  r;
    u8  life;
    u8  seed;
}
ViewSplat;

typedef struct
{
    f32 x;
    f32 y;
    f32 speed;
    u8  r;
    u8  life;
}
ViewDrop;

typedef struct
{
    s16 x;
    s16 y;
    u8  life;
    u8  kind;
}
ViewMarker;

static struct
{
    /* The view as it was before this pack changed it, and as this pack left it */
    u8          viewSet;
    Vec3f       baseEye;
    Vec3f       baseAt;
    Vec3f       baseUp;
    f32         baseFovy;
    Vec3f       setEye;
    Vec3f       setAt;
    Vec3f       setUp;
    f32         setFovy;
    /* Enemy Cam */
    Vec3f       camAt;
    u8          camAtSet;
    /* Survival Horror */
    Vec3f       spot;
    u8          spotSet;
    u8          spotBlocked;
    /* Side-Scroller */
    s16         sideYaw;
    u8          sideSet;
    /* Silent Film */
    u8          monoSet;
    u8          mono[4];
    u8          cardLeft;
    u8          cardWait;
    u8          cardText;
    /* Mouse Cursor */
    f32         mouseX;
    f32         mouseY;
    f32         mouseToX;
    f32         mouseToY;
    u8          mouseWait;
    u8          clickLeft;
    u8          menuLeft;
    /* Ink Splats */
    ViewSplat   splats[MAX_SPLATS];
    /* Raindrops on the Lens */
    ViewDrop    drops[MAX_DROPS];
    /* Deal With It */
    u16         dwiFrames;
    ViewMarker  markers[MAX_MARKERS];
    u8          dwiText;
}
sView;

static const char* const kCards[] = {
    "Link rolls!",
    "Link swings his sword!",
    "Link leaps!",
    "OUCH!",
    "Link speaks.",
    "Victory!",
    "Riches!",
    "Link enters.",
};

static const char* const kMlg[] = {
    "WOW",
    "360 NO SCOPE",
    "MLG",
    "OH BABY A TRIPLE",
    "GET REKT",
    "+1000",
    "SICK",
    "HEADSHOT",
    "WOMBO COMBO",
    "SKILLS",
};

/*
 * Helpers
 */
static int View_Same(const Vec3f* a, const Vec3f* b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

/* The camera pulled in front of the walls between it and what it looks at */
static void View_Clip(PlayState* play, View* view)
{
    CollisionPoly* poly;
    Vec3f hit;
    s32 bgId;
    f32 d;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &view->at, &view->eye, &hit, &poly, 1, 1, 1, 1, &bgId))
        return;
    d = Math_Vec3f_DistXYZ(&view->at, &hit);
    if (d < 20.f)
        return;
    view->eye.x = view->at.x + (hit.x - view->at.x) * (d - 10.f) / d;
    view->eye.y = view->at.y + (hit.y - view->at.y) * (d - 10.f) / d;
    view->eye.z = view->at.z + (hit.z - view->at.z) * (d - 10.f) / d;
}

static int View_Clear(PlayState* play, Vec3f* from, Vec3f* to)
{
    CollisionPoly* poly;
    Vec3f hit;
    s32 bgId;

    return !BgCheck_EntityLineTest1(&play->colCtx, from, to, &hit, &poly, 1, 1, 1, 1, &bgId);
}

static f32 View_Tan(f32 degrees)
{
    s16 a;

    a = (s16)(degrees * (0x10000 / 360.f));
    return Math_SinS(a) / Math_CosS(a);
}

/*
 * The cameras
 */
static void View_EnemyCam(PlayState* play, Player* link, View* view)
{
    Actor* enemy;
    Vec3f off;

    enemy = Plus_NearestEnemy(play, &link->actor.world.pos, 1000.f, 0);
    if (!sView.camAtSet)
    {
        sView.camAt = view->at;
        sView.camAtSet = 1;
    }
    if (enemy)
    {
        sView.camAt.x += (enemy->focus.pos.x - sView.camAt.x) * 0.2f;
        sView.camAt.y += (enemy->focus.pos.y - sView.camAt.y) * 0.2f;
        sView.camAt.z += (enemy->focus.pos.z - sView.camAt.z) * 0.2f;
    }
    else
    {
        sView.camAt.x += (view->at.x - sView.camAt.x) * 0.2f;
        sView.camAt.y += (view->at.y - sView.camAt.y) * 0.2f;
        sView.camAt.z += (view->at.z - sView.camAt.z) * 0.2f;
    }
    off.x = view->eye.x - view->at.x;
    off.y = view->eye.y - view->at.y;
    off.z = view->eye.z - view->at.z;
    view->at = sView.camAt;
    view->eye.x = view->at.x + off.x;
    view->eye.y = view->at.y + off.y;
    view->eye.z = view->at.z + off.z;
    View_Clip(play, view);
}

static void View_Horror(PlayState* play, Player* link, View* view)
{
    static const s16 kAngles[] = { 0x2800, -0x2800, 0x6000, -0x6000, 0x0000 };
    Vec3f target;
    Vec3f spot;
    s16 yaw;

    target = link->actor.world.pos;
    target.y += 35.f;
    if (sView.spotSet)
    {
        if (View_Clear(play, &target, &sView.spot))
            sView.spotBlocked = 0;
        else if (sView.spotBlocked < 255)
            sView.spotBlocked++;
    }
    if (!sView.spotSet || Math_Vec3f_DistXZ(&sView.spot, &target) > 480.f || sView.spotBlocked > 10)
    {
        /* A cut to a new corner, ahead of him and high up */
        sView.spotSet = 0;
        for (int i = 0; i < (int)ARRAY_COUNT(kAngles); ++i)
        {
            yaw = link->actor.shape.rot.y + kAngles[(i + Pack_Rand(2)) % ARRAY_COUNT(kAngles)];
            spot = target;
            spot.x += Math_SinS(yaw) * 300.f;
            spot.z += Math_CosS(yaw) * 300.f;
            spot.y += 190.f;
            if (View_Clear(play, &target, &spot))
            {
                sView.spot = spot;
                sView.spotSet = 1;
                sView.spotBlocked = 0;
                break;
            }
        }
        if (!sView.spotSet)
            return;
    }
    view->eye = sView.spot;
    view->at = target;
}

static void View_Selfie(PlayState* play, Player* link, View* view)
{
    s16 yaw;

    yaw = link->actor.shape.rot.y;
    view->at = link->actor.focus.pos;
    view->eye = view->at;
    view->eye.x += Math_SinS(yaw) * 85.f + Math_SinS(yaw + 0x4000) * 18.f;
    view->eye.z += Math_CosS(yaw) * 85.f + Math_CosS(yaw + 0x4000) * 18.f;
    view->eye.y += 12.f;
    View_Clip(play, view);
}

static void View_Ankle(PlayState* play, Player* link, View* view)
{
    f32 dx;
    f32 dz;
    f32 d;

    dx = view->eye.x - view->at.x;
    dz = view->eye.z - view->at.z;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 1.f)
        return;
    view->at = link->actor.world.pos;
    view->at.y += 30.f;
    view->eye = link->actor.world.pos;
    view->eye.x += dx / d * 100.f;
    view->eye.z += dz / d * 100.f;
    view->eye.y += 6.f;
    View_Clip(play, view);
}

static void View_Side(PlayState* play, Player* link, View* view)
{
    if (!sView.sideSet)
    {
        /* Locked to his left side as he faced when it began */
        sView.sideYaw = link->actor.shape.rot.y + 0x4000;
        sView.sideSet = 1;
    }
    view->at = link->actor.world.pos;
    view->at.y += 35.f;
    view->eye = view->at;
    view->eye.x += Math_SinS(sView.sideYaw) * 480.f;
    view->eye.z += Math_CosS(sView.sideYaw) * 480.f;
    view->eye.y += 30.f;
    view->fovy *= 0.6f;
    View_Clip(play, view);
}

static void View_Dolly(View* view)
{
    ChaosSlot* slot;
    f32 fov;
    f32 k;

    slot = Pack_Slot(CHAOS_DOLLY_ZOOM);
    if (!slot)
        return;
    /* In and out every four seconds, the distance making up for it */
    fov = view->fovy * (1.f + 0.55f * Math_SinS((s16)(slot->age * (0x10000 / (4 * FPS)))));
    if (fov < 15.f)
        fov = 15.f;
    if (fov > 130.f)
        fov = 130.f;
    k = View_Tan(view->fovy * 0.5f) / View_Tan(fov * 0.5f);
    view->eye.x = view->at.x + (view->eye.x - view->at.x) * k;
    view->eye.y = view->at.y + (view->eye.y - view->at.y) * k;
    view->eye.z = view->at.z + (view->eye.z - view->at.z) * k;
    view->fovy = fov;
}

static void View_DealZoom(Player* link, View* view)
{
    f32 k;
    s16 yaw;
    int t;

    /* Sudden zooms onto his face, from in front of him, a new one every half
     * second: closer or not, from his left, straight on or his right */
    t = (sView.dwiFrames - DWI_FALL) / 15;
    k = (t & 1) ? 55.f : 90.f;
    yaw = link->actor.shape.rot.y + (s16)((t % 3 - 1) * 0x1800);
    view->at = link->actor.focus.pos;
    view->eye.x = view->at.x + Math_SinS(yaw) * k;
    view->eye.y = view->at.y + k * 0.15f;
    view->eye.z = view->at.z + Math_CosS(yaw) * k;
    if (t % 3 == 2)
        view->fovy *= 0.7f;
}

static void View_Camera(PlayState* play)
{
    View* view;
    Player* link;
    int camera;
    int dwi;

    view = &play->view;

    /* What the game didn't write again since it was drawn is still ours:
     * start again from what it was before */
    if (sView.viewSet)
    {
        if (view->fovy == sView.setFovy)
            view->fovy = sView.baseFovy;
        if (View_Same(&view->up, &sView.setUp))
            view->up = sView.baseUp;
        if (View_Same(&view->eye, &sView.setEye))
            view->eye = sView.baseEye;
        if (View_Same(&view->at, &sView.setAt))
            view->at = sView.baseAt;
        sView.viewSet = 0;
    }

    link = GET_PLAYER(play);
    if (!link || Player_InCsMode(play) || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    camera = Pack_Running(CHAOS_ENEMY_CAM) || Pack_Running(CHAOS_SURVIVAL_HORROR) || Pack_Running(CHAOS_SELFIE_CAM)
        || Pack_Running(CHAOS_ANKLE_CAM) || Pack_Running(CHAOS_SIDE_SCROLLER);
    dwi = Pack_Running(CHAOS_DEAL_WITH_IT) && sView.dwiFrames >= DWI_FALL && sView.dwiFrames < DWI_EDIT;
    if (!camera && !dwi && !Pack_Running(CHAOS_DOLLY_ZOOM))
        return;

    sView.baseEye = view->eye;
    sView.baseAt = view->at;
    sView.baseUp = view->up;
    sView.baseFovy = view->fovy;

    if (Pack_Running(CHAOS_ENEMY_CAM))
        View_EnemyCam(play, link, view);
    else if (Pack_Running(CHAOS_SURVIVAL_HORROR))
        View_Horror(play, link, view);
    else if (Pack_Running(CHAOS_SELFIE_CAM))
        View_Selfie(play, link, view);
    else if (Pack_Running(CHAOS_ANKLE_CAM))
        View_Ankle(play, link, view);
    else if (Pack_Running(CHAOS_SIDE_SCROLLER))
        View_Side(play, link, view);
    if (Pack_Running(CHAOS_DOLLY_ZOOM))
        View_Dolly(view);
    if (dwi)
        View_DealZoom(link, view);
    if (view->fovy < 10.f)
        view->fovy = 10.f;
    if (view->fovy > 150.f)
        view->fovy = 150.f;

    sView.setEye = view->eye;
    sView.setAt = view->at;
    sView.setUp = view->up;
    sView.setFovy = view->fovy;
    sView.viewSet = 1;
}

/*
 * Every frame
 */
static void View_SilentFilm(Player* link)
{
    int card;

    if (sView.cardLeft)
    {
        sView.cardLeft--;
        return;
    }
    if (sView.cardWait)
    {
        sView.cardWait--;
        return;
    }
    card = -1;
    if (gPackEv.rolled)
        card = 0;
    else if (gPackEv.swung)
        card = 1;
    else if (gPackEv.jumped)
        card = 2;
    else if (gPackEv.hit)
        card = 3;
    else if (gPackEv.talked)
        card = 4;
    else if (gPackEv.kills)
        card = 5;
    else if (gPackEv.rupees)
        card = 6;
    else if (gPackEv.room)
        card = 7;
    if (card < 0)
        return;
    sView.cardText = (u8)card;
    sView.cardLeft = CARD_TIME;
    sView.cardWait = 4 * FPS;
}

static void View_Mouse(PlayState* play)
{
    f32 dx;
    f32 dy;

    if (sView.clickLeft)
        sView.clickLeft--;
    if (sView.menuLeft)
        sView.menuLeft--;
    dx = sView.mouseToX - sView.mouseX;
    dy = sView.mouseToY - sView.mouseY;
    sView.mouseX += dx * 0.08f;
    sView.mouseY += dy * 0.08f;
    if (sView.mouseWait)
    {
        sView.mouseWait--;
        return;
    }
    /* A click where it is, then off somewhere else */
    sView.mouseWait = 2 * FPS + Pack_Rand(2 * FPS);
    sView.clickLeft = 8;
    PlaySound(Pack_Rand(3) ? SFX_CURSOR : SFX_DECIDE);
    if (!Pack_Rand(3))
        sView.menuLeft = FPS + FPS / 2;
    sView.mouseToX = Pack_RandF(30.f, SCREEN_W - 40.f);
    sView.mouseToY = Pack_RandF(30.f, SCREEN_H - 40.f);
}

static void View_Splat(void)
{
    ViewSplat* s;
    ViewSplat* oldest;

    oldest = &sView.splats[0];
    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        s = &sView.splats[i];
        if (!s->life)
        {
            oldest = s;
            break;
        }
        if (s->life < oldest->life)
            oldest = s;
    }
    oldest->x = 40 + Pack_Rand(SCREEN_W - 80);
    oldest->y = 30 + Pack_Rand(SCREEN_H - 90);
    oldest->r = 22 + Pack_Rand(22);
    oldest->life = SPLAT_LIFE;
    oldest->seed = (u8)Pack_Rand(256);
}

static void View_Rain(void)
{
    ViewDrop* d;

    for (int i = 0; i < MAX_DROPS; ++i)
    {
        d = &sView.drops[i];
        if (!d->life)
            continue;
        d->life--;
        d->y += d->speed;
        if (d->speed > 0.f && d->speed < 4.f)
            d->speed *= 1.05f;
        if (d->y > SCREEN_H + 10)
            d->life = 0;
    }
    if (Pack_Rand(8))
        return;
    for (int i = 0; i < MAX_DROPS; ++i)
    {
        d = &sView.drops[i];
        if (d->life)
            continue;
        d->x = Pack_RandF(5.f, SCREEN_W - 5.f);
        d->y = Pack_RandF(5.f, SCREEN_H - 30.f);
        d->r = 2 + Pack_Rand(5);
        d->speed = Pack_Rand(3) ? 0.f : Pack_RandF(0.4f, 1.f);
        d->life = 3 * FPS + Pack_Rand(3 * FPS);
        break;
    }
}

static void View_DealWithIt(PlayState* play, Player* link)
{
    Input* input;
    ViewMarker* m;

    /* The glasses come down while he plays; once the edit starts, nothing stops it */
    if (sView.dwiFrames < 0xffff && (gChaosState.ctrl || (sView.dwiFrames >= DWI_FALL && sView.dwiFrames < DWI_EDIT)))
        sView.dwiFrames++;
    if (sView.dwiFrames == DWI_FALL)
    {
        PlaySound(SFX_EXPLOSION);
        Plus_Quake(play, 6, 10);
    }
    if (sView.dwiFrames < DWI_FALL || sView.dwiFrames >= DWI_EDIT)
        return;

    /* The edit: nothing moves, no button does anything, not even START */
    Pack_FreezeAll(play, 2, 1);
    input = &play->state.input[0];
    Plus_SetStick(input, 0, 0);
    Plus_Release(input, 0xffff);

    for (int i = 0; i < MAX_MARKERS; ++i)
    {
        if (sView.markers[i].life)
            sView.markers[i].life--;
    }
    if ((sView.dwiFrames % 9) == 0)
    {
        for (int i = 0; i < MAX_MARKERS; ++i)
        {
            m = &sView.markers[i];
            if (m->life)
                continue;
            m->x = 30 + Pack_Rand(SCREEN_W - 60);
            m->y = 30 + Pack_Rand(SCREEN_H - 60);
            m->life = 12;
            m->kind = (u8)Pack_Rand(4);
            PlaySound(m->kind ? SFX_STRIKE : SFX_FOUND);
            break;
        }
    }
    if ((sView.dwiFrames % 15) == 0)
    {
        sView.dwiText = (u8)Pack_Rand(ARRAY_COUNT(kMlg));
        Plus_Quake(play, 4, 6);
        if (!Pack_Rand(3))
            PlaySound(SFX_EXPLOSION);
    }
}

static void View_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_DEAL_WITH_IT))
        View_DealWithIt(play, link);
    if (!gChaosState.ctrl)
        return;
    if (Pack_Running(CHAOS_SILENT_FILM))
        View_SilentFilm(link);
    if (Pack_Running(CHAOS_MOUSE_CURSOR))
        View_Mouse(play);
    if (Pack_Running(CHAOS_INK_SPLATS))
    {
        if (gPackEv.hit)
            View_Splat();
        for (int i = 0; i < MAX_SPLATS; ++i)
        {
            if (sView.splats[i].life)
                sView.splats[i].life--;
        }
    }
    if (Pack_Running(CHAOS_RAINDROPS))
        View_Rain();
}

/*
 * Drawing
 */
static void View_PreDraw(PlayState* play)
{
    View_Camera(play);

    if (Pack_Running(CHAOS_SILENT_FILM))
    {
        if (!sView.monoSet)
            memcpy(sView.mono, VIS_MONO_COLOR, 4);
        sView.monoSet = 1;
        VIS_MONO_COLOR[0] = 255;
        VIS_MONO_COLOR[1] = 250;
        VIS_MONO_COLOR[2] = 235;
        VIS_MONO_COLOR[3] = 255;
    }
}

static void View_PostDraw(PlayState* play)
{
    View* view;

    if (sView.monoSet)
    {
        memcpy(VIS_MONO_COLOR, sView.mono, 4);
        sView.monoSet = 0;
    }
    /* The view goes back as soon as the frame is drawn */
    if (sView.viewSet)
    {
        view = &play->view;
        if (view->fovy == sView.setFovy)
            view->fovy = sView.baseFovy;
        if (View_Same(&view->up, &sView.setUp))
            view->up = sView.baseUp;
        if (View_Same(&view->eye, &sView.setEye))
            view->eye = sView.baseEye;
        if (View_Same(&view->at, &sView.setAt))
            view->at = sView.baseAt;
        sView.viewSet = 0;
    }
}

static void View_DrawScanlines(Gfx** dl)
{
    f32 cut;
    int y;

    for (y = 0; y < SCREEN_H; y += 3)
        Art_Fill(dl, 0, y, SCREEN_W, y + 1, 0x00000058);
    /* A brighter band rolling down, the light on the bulging glass */
    y = (gChaosState.ticks * 2) % (SCREEN_H + 80) - 40;
    Art_Gradient(dl, 0, y - 24, SCREEN_W, y, 0xc0e0ff00, 0xc0e0ff18);
    Art_Gradient(dl, 0, y, SCREEN_W, y + 24, 0xc0e0ff18, 0xc0e0ff00);
    Art_Glow(dl, 90, 60, 110, 0xffffff1c);
    Art_Vignette(dl, 0.25f, 0x000000b0);
    /* The tube's rounded corners */
    for (int i = 0; i < 18; ++i)
    {
        cut = 18.f - sqrtf(324.f - (17.5f - i) * (17.5f - i));
        for (int side = 0; side < 2; ++side)
        {
            y = side ? SCREEN_H - 1 - i : i;
            Art_Fill(dl, 0, y, cut, y + 1, 0x000000ff);
            Art_Fill(dl, SCREEN_W - cut, y, SCREEN_W, y + 1, 0x000000ff);
        }
    }
    if ((gChaosState.ticks % 90) < 3)
        Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xffffff18);
}

static void View_DrawFilm(Gfx** dl)
{
    /* A title card's frame: two lines, and an ornament at each corner */
    static const ArtPiece kFrame[] = {
        { ART_FILL, -128, -66, 128, -65, { 0xe8e4d8ff } },
        { ART_FILL, -128, 65, 128, 66, { 0xe8e4d8ff } },
        { ART_FILL | ART_MIRROR, 127, -66, 128, 66, { 0xe8e4d8ff } },
        { ART_FILL, -112, -58, 112, -57, { 0xa8a498ff } },
        { ART_FILL, -112, 57, 112, 58, { 0xa8a498ff } },
        { ART_FILL | ART_MIRROR, 119, -50, 120, 50, { 0xa8a498ff } },
        { ART_RING | ART_MIRROR, 114, -52, 7, 2, { 0xe8e4d8ff } },
        { ART_RING | ART_MIRROR, 114, 52, 7, 2, { 0xe8e4d8ff } },
        { ART_OVAL | ART_MIRROR, 114, -52, 2, 2, { 0xe8e4d8ff } },
        { ART_OVAL | ART_MIRROR, 114, 52, 2, 2, { 0xe8e4d8ff } },
        { ART_OVAL | ART_MIRROR, 14, 32, 12, 1, { 0xc8c4b8ff } },
        { ART_OVAL | ART_MIRROR, 14, -30, 12, 1, { 0xc8c4b8ff } },
        { ART_OVAL, 0, 32, 3, 3, { 0xe8e4d8ff } },
        { ART_OVAL, 0, -30, 3, 3, { 0xe8e4d8ff } },
    };
    const char* text;
    f32 size;
    f32 x;
    f32 y;

    /* A title card, the picture trembling in the projector's gate */
    if (sView.cardLeft)
    {
        Pack_FullScreen(NULL);
        text = kCards[sView.cardText];
        y = SCREEN_H / 2 + Pack_RandF(-0.6f, 0.6f);
        Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, 0x201e1aff, 0x0c0b0aff);
        Art_Pieces(dl, kFrame, ARRAY_COUNT(kFrame), SCREEN_W / 2, y, 1.f);
        size = 24.f;
        x = Art_TextWidth(text, size);
        if (x > 200.f)
            size *= 200.f / x;
        Art_Text(dl, (SCREEN_W - Art_TextWidth(text, size)) * 0.5f, y - size * 0.5f, text, 0xf4f0e4ff, size, ART_SHADOW);
    }

    /* Flicker, dust, a hair, scratches, dark edges closing in and out */
    Art_Fill(dl, 0, 0, SCREEN_W, SCREEN_H, 0xfff4d800 | (u32)Pack_Rand(28));
    for (int i = 0; i < 7; ++i)
        Art_Oval(dl, Pack_Rand(SCREEN_W), Pack_Rand(SCREEN_H), Pack_RandF(0.7f, 2.4f), Pack_RandF(0.7f, 1.8f), (i & 1) ? 0x100c08c0 : 0xf8f4e8b0);
    if (Pack_Rand(4) == 0)
    {
        x = Pack_Rand(SCREEN_W);
        y = Pack_Rand(SCREEN_H);
        size = Pack_RandF(-8.f, 8.f);
        Art_Line(dl, x, y, x + 7.f, y + size, 1.f, 0x100c08ff);
        Art_Line(dl, x + 7.f, y + size, x + 16.f, y + size * 0.4f, 1.f, 0x100c08ff);
    }
    for (int i = Pack_Rand(3); i > 0; --i)
    {
        x = Pack_Rand(SCREEN_W);
        Art_Fill(dl, x, 0, x + 0.75f, SCREEN_H, 0xf4f0e400 | (u32)(0x30 + Pack_Rand(0x60)));
    }
    Art_Vignette(dl, 0.42f + Pack_RandF(-0.02f, 0.02f), 0x080604e0);
}

static void View_DrawCursor(Gfx** dl, int x, int y)
{
    /* The arrow: a black edge, white inside */
    for (int r = 0; r < 12; ++r)
    {
        Pack_Rect(dl, x, y + r, x + r + 2, y + r + 1, 0x000000ff);
        if (r > 1 && r < 11)
            Pack_Rect(dl, x + 1, y + r, x + r, y + r + 1, 0xffffffff);
    }
    Pack_Rect(dl, x + 4, y + 11, x + 8, y + 17, 0x000000ff);
    Pack_Rect(dl, x + 5, y + 11, x + 7, y + 16, 0xffffffff);
}

static void View_DrawMouse(Gfx** dl)
{
    int x;
    int y;

    x = (int)sView.mouseX;
    y = (int)sView.mouseY;
    if (sView.clickLeft)
    {
        Art_Ring(dl, x, y, 4 + (8 - sView.clickLeft) * 2, 2, 0xffffff00 | (u32)(sView.clickLeft * 30));
        Art_Glow(dl, x, y, 6 + (8 - sView.clickLeft) * 2, 0x60b0ff00 | (u32)(sView.clickLeft * 20));
    }
    if (sView.menuLeft)
    {
        Art_Panel(dl, x + 6, y + 6, x + 96, y + 60, 0xffffffff, 0xe4e4ecff, 0x585868ff);
        Art_Gradient(dl, x + 8, y + 23, x + 94, y + 39, 0x5c98f0ff, 0x2858c0ff);
        Art_Text(dl, x + 14, y + 8, "Open", 0x202028ff, 13.f, 0);
        Art_Text(dl, x + 14, y + 24, "Delete", 0xffffffff, 13.f, ART_SHADOW);
        Art_Text(dl, x + 14, y + 42, "Properties", 0x202028ff, 13.f, 0);
    }
    Art_Glow(dl, x + 7, y + 10, 13, 0x00000070);
    View_DrawCursor(dl, x, y);
}

static void View_DrawSplats(Gfx** dl)
{
    ViewSplat* s;
    u32 color;
    int a;
    f32 drip;
    f32 end;
    f32 x;
    u8 seed;

    for (int i = 0; i < MAX_SPLATS; ++i)
    {
        s = &sView.splats[i];
        if (!s->life)
            continue;
        a = (s->life > 2 * FPS) ? 0xf0 : 0xf0 * s->life / (2 * FPS);
        color = 0x18101c00 | (u32)a;
        /* The blot, its lumps, and spatters flung further out */
        Art_Circle(dl, s->x, s->y, s->r, color);
        seed = s->seed;
        for (int j = 0; j < 9; ++j)
        {
            seed = seed * 37 + 11;
            x = s->r * (j < 5 ? 0.95f : 1.35f + 0.05f * j);
            Art_Circle(dl, s->x + Math_SinS((s16)(seed << 8)) * x, s->y + Math_CosS((s16)(seed << 8)) * x, j < 5 ? 4 + (seed & 7) : 1.5f + (seed & 1), color);
        }
        /* Drips, longer as it runs, a round drop at their ends */
        drip = (SPLAT_LIFE - s->life) / 6.f;
        for (int j = -1; j <= 1; ++j)
        {
            x = s->x + j * s->r * 0.5f;
            end = s->y + s->r * 0.6f + drip * (2 + j * j);
            Art_Fill(dl, x - 1.5f, s->y, x + 1.5f, end, color);
            Art_Oval(dl, x, end, 2.8f, 4.f, color);
        }
        /* Wet: the light on it */
        Art_Glow(dl, s->x - s->r * 0.3f, s->y - s->r * 0.4f, s->r * 0.5f, 0xc0b0ff00 | (u32)(a / 3));
        Art_Oval(dl, s->x - s->r * 0.4f, s->y - s->r * 0.5f, s->r * 0.18f, s->r * 0.1f, 0xffffff00 | (u32)(a * 2 / 3));
    }
}

static void View_DrawDrops(Gfx** dl)
{
    ViewDrop* d;

    for (int i = 0; i < MAX_DROPS; ++i)
    {
        d = &sView.drops[i];
        if (!d->life)
            continue;
        /* A running one leaves a wet track. Each is a little lens: dark at its
         * top, light gathered at its foot, a glint */
        if (d->speed > 0.f)
            Art_Gradient(dl, d->x - d->r * 0.4f, d->y - 26, d->x + d->r * 0.4f, d->y, 0xd0e4ff00, 0xd0e4ff48);
        Art_Oval(dl, d->x, d->y, d->r, d->r * 1.15f, 0x30486048);
        Art_Glow(dl, d->x, d->y + d->r * 0.4f, d->r, 0xe8f4ffc0);
        Art_Ring(dl, d->x, d->y, d->r, 1, 0xf0f8ff70);
        Art_Circle(dl, d->x - d->r * 0.35f, d->y - d->r * 0.45f, d->r * 0.2f + 0.5f, 0xffffffe0);
    }
}

/* Pixel sunglasses, `px` pixels to a dot, centered on x, y */
static void View_DrawGlasses(Gfx** dl, int x, int y, int px)
{
    static const char* const kGlasses[] = {
        "################",
        "#WW###### #WW###",
        " ######    #### ",
        "  ####      ##  ",
    };
    int x0;
    int y0;
    char c;

    if (px < 1)
        px = 1;
    x0 = x - 8 * px;
    y0 = y - 2 * px;
    for (int r = 0; r < 4; ++r)
    {
        for (int col = 0; col < 16; ++col)
        {
            c = kGlasses[r][col];
            if (c == ' ')
                continue;
            Pack_Rect(dl, x0 + col * px, y0 + r * px, x0 + (col + 1) * px, y0 + (r + 1) * px, (c == 'W') ? 0xffffffff : 0x000000ff);
        }
    }
}

static void View_DrawDealWithIt(PlayState* play, Gfx** dl)
{
    Player* link;
    ViewMarker* m;
    Vec3f head;
    f32 tall;
    f32 top;
    f32 x;
    f32 y;
    f32 w;
    int px;
    int gy;
    int t;

    link = GET_PLAYER(play);
    if (!link)
        return;
    /* On his eyes, a little under his focus, and as wide as his face is on
     * the screen (measured there, so the camera's zoom counts too) */
    tall = link->actor.focus.pos.y - link->actor.world.pos.y;
    head = link->actor.focus.pos;
    head.y += tall * 0.14f;
    if (!Pack_Project(play, &head, &x, &top, &w))
        return;
    head.y -= tall * 0.2f;
    if (!Pack_Project(play, &head, &x, &y, &w))
        return;
    px = (int)((y - top) / 14.f + 0.5f);
    if (px > 10)
        px = 10;

    if (sView.dwiFrames < DWI_FALL)
    {
        /* Coming down from the top of the screen */
        gy = -20 + (int)((y + 20) * sView.dwiFrames / DWI_FALL);
        View_DrawGlasses(dl, (int)x, gy, px);
        return;
    }
    if (sView.dwiFrames >= DWI_EDIT)
    {
        /* They gleam once they are on */
        if (sView.dwiFrames < DWI_EDIT + FPS)
            Art_Icon(dl, ART_SPARK, x + 5 * px, y - px, 4 + (sView.dwiFrames - DWI_EDIT) % 12, 0xffffffff);
        View_DrawGlasses(dl, (int)x, (int)y, px);
        if (sView.dwiFrames < DWI_EDIT + 2 * FPS)
            Plus_BigCentered(dl, 190, "DEAL WITH IT", 0xffffffff, 2);
        return;
    }

    /* The edit */
    t = sView.dwiFrames - DWI_FALL;
    Art_Gradient(dl, 0, 0, SCREEN_W, SCREEN_H, (kPackColors[(t / 4) & 7] & 0xffffff00) | 0x60, (kPackColors[(t / 4 + 3) & 7] & 0xffffff00) | 0x60);
    View_DrawGlasses(dl, (int)x, (int)y, px);
    for (int i = 0; i < MAX_MARKERS; ++i)
    {
        m = &sView.markers[i];
        if (!m->life)
            continue;
        if (m->kind == 0)
        {
            /* An Illuminati triangle, its eye glowing */
            Art_Glow(dl, m->x, m->y, 26, 0x60ff6060);
            Art_Triangle(dl, m->x, m->y - 18, 19, 35, 0x105818ff);
            Art_Triangle(dl, m->x, m->y - 14, 15, 29, 0x48d058ff);
            Art_Oval(dl, m->x, m->y + 4, 7, 4, 0xffffffff);
            Art_Circle(dl, m->x, m->y + 4, 3, 0x103818ff);
        }
        else if (m->kind == 1)
        {
            /* A corn chip, its cheese in specks */
            Art_Triangle(dl, m->x, m->y - 13, 14, 25, 0xa04808ff);
            Art_Triangle(dl, m->x, m->y - 10, 11, 20, 0xff9828ff);
            Art_Glow(dl, m->x - 2, m->y + 2, 8, 0xffe080a0);
            for (int k = 0; k < 5; ++k)
                Art_Circle(dl, m->x - 6 + k * 3, m->y + 7 - (k * 7) % 10, 1.f, 0xc83808ff);
        }
        else
        {
            /* A hitmarker, as it lands */
            for (int k = 0; k < 4; ++k)
            {
                int sx = (k & 1) ? 1 : -1;
                int sy = (k & 2) ? 1 : -1;

                Art_Line(dl, m->x + sx * 4, m->y + sy * 4, m->x + sx * 11, m->y + sy * 11, 3.f, 0x000000ff);
                Art_Line(dl, m->x + sx * 4, m->y + sy * 4, m->x + sx * 11, m->y + sy * 11, 1.5f, 0xffffffff);
            }
        }
    }
    /* Lens flares sweeping by */
    for (int k = 0; k < 3; ++k)
    {
        x = (t * (7 + k * 3) + k * 120) % (SCREEN_W + 80) - 40;
        Art_Icon(dl, ART_SPARK, x, 60 + k * 55, 40, kPackColors[(t / 4 + k * 3) & 7]);
        Art_Glow(dl, x, 60 + k * 55, 18, 0xffffffa0);
    }
    Plus_BigCentered(dl, 30 + (t & 2) * 2, kMlg[sView.dwiText], kPackColors[(t / 2) & 7], (Pack_TextWidth(kMlg[sView.dwiText]) * 3 > 300) ? 2 : 3);
    Plus_BigCentered(dl, 196, "DEAL WITH IT", (t & 4) ? 0xffffffff : 0xffff40ff, 2);
}

static void View_DrawHud(PlayState* play, Gfx** dl)
{
    if (Pack_Running(CHAOS_RAINDROPS))
        View_DrawDrops(dl);
    if (Pack_Running(CHAOS_INK_SPLATS))
        View_DrawSplats(dl);
    if (Pack_Running(CHAOS_CRT_SCANLINES))
        View_DrawScanlines(dl);
    if (Pack_Running(CHAOS_SILENT_FILM))
        View_DrawFilm(dl);
    if (Pack_Running(CHAOS_DEAL_WITH_IT))
        View_DrawDealWithIt(play, dl);
    if (Pack_Running(CHAOS_MOUSE_CURSOR))
        View_DrawMouse(dl);
}

/*
 * The hooks
 */
static int View_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ENEMY_CAM:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void View_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_ENEMY_CAM:
        sView.camAtSet = 0;
        break;
    case CHAOS_SURVIVAL_HORROR:
        sView.spotSet = 0;
        break;
    case CHAOS_SIDE_SCROLLER:
        sView.sideSet = 0;
        break;
    case CHAOS_SILENT_FILM:
        sView.cardLeft = 0;
        sView.cardWait = FPS;
        break;
    case CHAOS_MOUSE_CURSOR:
        sView.mouseX = sView.mouseToX = SCREEN_W / 2;
        sView.mouseY = sView.mouseToY = SCREEN_H / 2;
        sView.mouseWait = FPS;
        sView.clickLeft = 0;
        sView.menuLeft = 0;
        break;
    case CHAOS_INK_SPLATS:
        for (int i = 0; i < MAX_SPLATS; ++i)
            sView.splats[i].life = 0;
        break;
    case CHAOS_RAINDROPS:
        for (int i = 0; i < MAX_DROPS; ++i)
            sView.drops[i].life = 0;
        break;
    case CHAOS_DEAL_WITH_IT:
        sView.dwiFrames = 0;
        sView.dwiText = 0;
        for (int i = 0; i < MAX_MARKERS; ++i)
            sView.markers[i].life = 0;
        break;
    }
}

static void View_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SILENT_FILM:
        sView.cardLeft = 0;
        break;
    case CHAOS_DEAL_WITH_IT:
        sView.dwiFrames = 0;
        break;
    }
}

static void View_NewScene(void)
{
    sView.viewSet = 0;
    sView.camAtSet = 0;
    sView.spotSet = 0;
    sView.cardLeft = 0;
}

const PlusPart kPlusView = {
    View_CanPick,
    View_Start,
    View_End,
    NULL,
    View_Update,
    View_NewScene,
    View_PreDraw,
    View_PostDraw,
    View_DrawHud,
    NULL,
    NULL,
    NULL,
};
