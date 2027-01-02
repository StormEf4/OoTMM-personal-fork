/*
 * Fork: Chaos Mode's "Fun" packs (see fun_local.h): how Link moves,
 * the camera, confetti and bubbles.
 *
 * The camera is changed right before the frame is drawn and put back right
 * after (FunMoves_PreDraw and FunMoves_PostDraw), after the Chaos module's own
 * camera effects and before it puts them back.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Fun/fun_local.h"

#define JETPACK_FUEL    (3 * FPS)
#define KILL_CAM_FRAMES (FPS * 3 / 2)
#define ZOOM_FRAMES     (FPS * 3 / 2)

static struct
{
    /* Pinball */
    u32     score;
    u8      pinballWait;
    /* Trampoline Walls */
    u8      wallWait;
    /* Helicopter and Tornado */
    s16     spin;
    f32     lift;
    u8      tornado;
    /* Jetpack */
    u8      holdA;
    u8      fuel;
    u8      thrusting;
    /* Rubber Link */
    u8      bounces;
    /* Kill Cam */
    u8      killCam;
    Vec3f   killPos;
    /* Hit Stop */
    u8      hitStopWait;
    /* Dramatic Zoom */
    u16     zoomWait;
    u8      zoom;
    /* Giant Footsteps */
    f32     walked;
    Vec3f   lastPos;
    /* The view, put back after the frame */
    u8      viewSaved;
    Vec3f   eye;
    Vec3f   at;
    f32     fovy;
}
sMoves;

static void Moves_Quake(PlayState* play, s16 y, s16 frames)
{
    s16 quake;

    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, y, 0, 0, 0);
    Quake_SetDuration(quake, frames);
}

/*
 * Every frame
 */
static void Moves_Pinball(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 yaw;

    if (sMoves.pinballWait)
    {
        sMoves.pinballWait--;
        return;
    }
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw)
            continue;
        if (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > 50.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 60.f)
            continue;
        /* Bounced off it like a bumper: away, up, and points */
        yaw = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
        ChaosLink_Fling(yaw, 13.f, 8);
        link->actor.velocity.y = 6.f;
        link->invincibilityTimer = -8;
        ChaosLink_SafeFall();
        sMoves.score += 100 * (1 + Pack_Rand(5));
        PlaySound(SFX_BOUND);
        pos = a->focus.pos;
        pos.y += 10.f;
        Pack_FloatText(&pos, "+100", 0xffe040ff, 0);
        sMoves.pinballWait = 10;
        return;
    }
}

static void Moves_Jetpack(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    Vec3f vel;

    input = &play->state.input[0];
    if (gPackEv.ground)
    {
        if (sMoves.fuel < JETPACK_FUEL)
            sMoves.fuel++;
    }
    if (input->cur.button & A_BUTTON)
    {
        if (sMoves.holdA < 255)
            sMoves.holdA++;
    }
    else
        sMoves.holdA = 0;

    sMoves.thrusting = 0;
    if (sMoves.holdA < 6 || !sMoves.fuel || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)) || Message_GetState(&play->msgCtx))
        return;
    sMoves.thrusting = 1;
    sMoves.fuel--;
    link->actor.velocity.y += 2.6f;
    if (link->actor.velocity.y > 6.f)
        link->actor.velocity.y = 6.f;
    ChaosLink_SafeFall();
    if (gChaosState.ticks & 1)
    {
        pos = link->actor.world.pos;
        pos.y += 25.f;
        pos.x -= Math_SinS(link->actor.shape.rot.y) * 10.f;
        pos.z -= Math_CosS(link->actor.shape.rot.y) * 10.f;
        vel.x = Pack_RandF(-0.5f, 0.5f);
        vel.y = -3.f;
        vel.z = Pack_RandF(-0.5f, 0.5f);
        Pack_Particle(&pos, &vel, PART_SMOKE, 15, 0xd0d0d0c0);
        Pack_Particle(&pos, &vel, PART_STAR, 6, 0xffa020ff);
    }
}

static void Moves_Bubble(Player* link)
{
    if (link->stateFlags1 & (P1_NOT_FREE | P1_WATER))
        return;
    ChaosLink_SafeFall();
    if (gPackEv.ground)
        return;
    /* Floats down slowly, and bounces off walls */
    if (link->actor.velocity.y < -1.2f)
        link->actor.velocity.y = -1.2f;
    if ((link->actor.bgCheckFlags & BGCHECKFLAG_WALL) && !sMoves.wallWait)
    {
        ChaosLink_Fling(link->actor.wallYaw, 6.f, 8);
        PlaySound(SFX_BOUND);
        sMoves.wallWait = 10;
    }
}

static void Moves_Rubber(Player* link)
{
    if (link->stateFlags1 & (P1_NOT_FREE | P1_WATER))
        return;
    if (!gPackEv.ground)
    {
        ChaosLink_SafeFall();
        return;
    }
    if (!gPackEv.landed)
        return;
    /* Back up, a little less high each time */
    if (gPackEv.drop > 80.f)
    {
        f32 up = sqrtf(gPackEv.drop * 1.4f);
        if (up > 20.f)
            up = 20.f;
        link->actor.velocity.y = up;
        ChaosLink_SafeFall();
        PlaySound(SFX_BOUND);
        sMoves.bounces++;
    }
    else
        sMoves.bounces = 0;
}

static void Moves_Slide(Player* link)
{
    CollisionPoly* poly;
    Vec3f n;
    Vec3f zero = { 0.f, 0.f, 0.f };
    f32 ny;
    f32 speed;

    poly = link->actor.floorPoly;
    if (!poly || !Pack_Standing(link))
        return;
    ny = poly->normal.y * (1.f / 32767.f);
    if (ny >= 0.97f || ny < 0.4f)
        return;
    /* Down the slope, faster the steeper it is */
    n.x = poly->normal.x;
    n.y = 0.f;
    n.z = poly->normal.z;
    speed = 6.f + (1.f - ny) * 30.f;
    if (speed > 13.f)
        speed = 13.f;
    ChaosLink_Fling(Math_Vec3f_Yaw(&zero, &n), speed, 2);
}

static void Moves_Footsteps(PlayState* play, Player* link)
{
    f32 d;

    if (!Pack_Standing(link))
    {
        sMoves.lastPos = link->actor.world.pos;
        return;
    }
    d = Math_Vec3f_DistXZ(&link->actor.world.pos, &sMoves.lastPos);
    sMoves.lastPos = link->actor.world.pos;
    if (d > 30.f)
        return;     /* Moved by something else: a door, a warp */
    sMoves.walked += d;
    if (sMoves.walked < 35.f)
        return;
    sMoves.walked = 0.f;
    Moves_Quake(play, 3, 4);
    PlaySound(SFX_BODY_HIT);
}

static void Moves_Confetti(Player* link)
{
    Vec3f pos;
    Vec3f vel;

    for (int i = 0; i < 2; ++i)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-280.f, 280.f);
        pos.y += Pack_RandF(120.f, 220.f);
        pos.z += Pack_RandF(-280.f, 280.f);
        vel.x = Pack_RandF(-0.5f, 0.5f);
        vel.y = -1.f;
        vel.z = Pack_RandF(-0.5f, 0.5f);
        Pack_Particle(&pos, &vel, PART_CONFETTI, 90, kPackColors[Pack_Rand(7)]);
    }
}

static void Moves_Bubbles(Player* link)
{
    Vec3f pos;
    Vec3f vel;

    if (gChaosState.ticks % 3)
        return;
    pos = link->actor.world.pos;
    pos.x += Pack_RandF(-120.f, 120.f);
    pos.y += Pack_RandF(0.f, 40.f);
    pos.z += Pack_RandF(-120.f, 120.f);
    vel.x = Pack_RandF(-0.3f, 0.3f);
    vel.y = Pack_RandF(0.6f, 1.4f);
    vel.z = Pack_RandF(-0.3f, 0.3f);
    Pack_Particle(&pos, &vel, PART_BUBBLE, 70, 0xc0e8ffd0);
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_SLIP_N_SLIDE, SIGN_LIQUID, 56, { 0 }, 0x58a8d8ff, 0xffffffc0 },
    { CHAOS_SLIP_N_SLIDE, SIGN_AIR + ART_BUBBLE, 8, { 0, 4, 0 }, 0, 0xe0f8ffe0 },
    { CHAOS_RUBBER_LINK, SIGN_WAVE, 34, { 0 }, 0, 0xff90c8b0 },
};

static void FunMoves_Update(PlayState* play, Player* link)
{
    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    if (!gChaosState.ctrl)
    {
        sMoves.thrusting = 0;
        return;
    }
    if (sMoves.wallWait)
        sMoves.wallWait--;
    if (sMoves.hitStopWait)
        sMoves.hitStopWait--;

    if (Pack_Running(CHAOS_PINBALL))
        Moves_Pinball(play, link);

    /* Trampoline Walls: running into a wall bounces him back */
    if (Pack_Running(CHAOS_TRAMPOLINE_WALLS) && (link->actor.bgCheckFlags & BGCHECKFLAG_WALL) && !sMoves.wallWait
        && LINK_SPEED(link) > 3.f && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        ChaosLink_Fling(link->actor.wallYaw, 15.f, 10);
        link->actor.velocity.y = 7.f;
        ChaosLink_SafeFall();
        PlaySound(SFX_BOUND);
        sMoves.wallWait = 12;
    }

    /* Helicopter: charging lifts him off the ground for real, spinning (the
     * game is told he still stands, so the charge goes on); letting go sends
     * him up */
    if (Pack_Running(CHAOS_HELICOPTER))
    {
        if ((link->stateFlags1 & P1_CHARGING) && !(link->stateFlags1 & P1_WATER) && link->actor.floorHeight > BGCHECK_Y_MIN)
        {
            if (sMoves.lift < 60.f)
                sMoves.lift += 2.f;
            sMoves.spin += 0x2000;
            link->actor.world.pos.y = link->actor.floorHeight + sMoves.lift;
            link->actor.velocity.y = 0.f;
            link->actor.bgCheckFlags |= BGCHECKFLAG_GROUND;
            ChaosLink_SafeFall();
            if ((gChaosState.ticks & 3) == 0)
                PlaySound(SFX_SWING);
        }
        else
        {
            if (sMoves.lift > 20.f)
            {
                link->actor.velocity.y = 10.f;
                ChaosLink_SafeFall();
                sMoves.tornado = FPS;
            }
            sMoves.lift = 0.f;
        }
    }

    /* Tornado: every spin attack whirls him up */
    if (Pack_Running(CHAOS_TORNADO) && gPackEv.spin && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        link->actor.velocity.y = 14.f;
        ChaosLink_SafeFall();
        sMoves.tornado = FPS + FPS / 2;
    }
    if (sMoves.tornado)
    {
        sMoves.tornado--;
        sMoves.spin += 0x2400;
    }

    if (Pack_Running(CHAOS_JETPACK))
        Moves_Jetpack(play, link);
    else
        sMoves.thrusting = 0;
    if (Pack_Running(CHAOS_BUBBLE_LINK))
        Moves_Bubble(link);
    if (Pack_Running(CHAOS_RUBBER_LINK))
        Moves_Rubber(link);
    if (Pack_Running(CHAOS_SLIP_N_SLIDE))
        Moves_Slide(link);
    if (Pack_Running(CHAOS_GIANT_FOOTSTEPS))
        Moves_Footsteps(play, link);
    if (Pack_Running(CHAOS_CONFETTI_RAIN))
        Moves_Confetti(link);
    if (Pack_Running(CHAOS_BUBBLES))
        Moves_Bubbles(link);

    /* Kill Cam: slow motion, the camera on the enemy */
    if (Pack_Running(CHAOS_KILL_CAM))
    {
        if (gPackEv.kills && !sMoves.killCam)
        {
            sMoves.killCam = KILL_CAM_FRAMES;
            sMoves.killPos = gPackEv.killPos[0];
            PlaySound(SFX_ZOOM);
        }
        if (sMoves.killCam)
        {
            sMoves.killCam--;
            if (sMoves.killCam & 1)
                Pack_FreezeAll(play, 2, 1);
        }
    }

    /* Hit Stop: everything stops for a moment, with a flash */
    if (Pack_Running(CHAOS_HIT_STOP) && (gPackEv.hit || gPackEv.enemyHits) && !sMoves.hitStopWait)
    {
        Pack_FreezeAll(play, 10, 1);
        ChaosScreen_Flash(3);
        sMoves.hitStopWait = FPS;
    }

    /* Dramatic Zoom */
    if (Pack_Running(CHAOS_DRAMATIC_ZOOM))
    {
        if (sMoves.zoom)
            sMoves.zoom--;
        else if (sMoves.zoomWait)
            sMoves.zoomWait--;
        else
        {
            sMoves.zoom = ZOOM_FRAMES;
            sMoves.zoomWait = 6 * FPS + Pack_Rand(3 * FPS);
            PlaySound(SFX_ZOOM);
        }
    }
}

/*
 * Drawing
 */
static void FunMoves_PreDraw(PlayState* play)
{
    Player* link;
    View* view;
    Vec3f face;
    s16 yaw;
    f32 t;

    sMoves.viewSaved = 0;
    link = GET_PLAYER(play);
    if (!link)
        return;
    if (!(Pack_Running(CHAOS_KILL_CAM) && sMoves.killCam) && !(Pack_Running(CHAOS_DRAMATIC_ZOOM) && sMoves.zoom))
        return;

    view = &play->view;
    sMoves.eye = view->eye;
    sMoves.at = view->at;
    sMoves.fovy = view->fovy;
    sMoves.viewSaved = 1;

    if (Pack_Running(CHAOS_DRAMATIC_ZOOM) && sMoves.zoom)
    {
        /* Right in front of his face */
        face = link->actor.focus.pos;
        yaw = link->actor.shape.rot.y;
        view->eye.x = face.x + Math_SinS(yaw) * 45.f;
        view->eye.y = face.y + 4.f;
        view->eye.z = face.z + Math_CosS(yaw) * 45.f;
        Pack_Camera(play, &face, &view->eye, 1);
        view->at = face;
        view->fovy = 45.f;
        return;
    }

    /* Kill Cam: toward the enemy, zoomed in */
    t = 0.65f;
    view->at.x += (sMoves.killPos.x - view->at.x) * t;
    view->at.y += (sMoves.killPos.y + 20.f - view->at.y) * t;
    view->at.z += (sMoves.killPos.z - view->at.z) * t;
    view->fovy *= 0.55f;
}

static void FunMoves_PostDraw(PlayState* play)
{
    View* view;

    if (!sMoves.viewSaved)
        return;
    view = &play->view;
    view->eye = sMoves.eye;
    view->at = sMoves.at;
    view->fovy = sMoves.fovy;
    sMoves.viewSaved = 0;
}

static int FunMoves_WantsLink(void)
{
    return (Pack_Running(CHAOS_HELICOPTER) && sMoves.lift > 0.f) || sMoves.tornado;
}

static void FunMoves_LinkMatrix(Actor* link, PlayState* play)
{
    if ((Pack_Running(CHAOS_HELICOPTER) && sMoves.lift > 0.f) || sMoves.tornado)
        Matrix_RotateYF(sMoves.spin * (M_PI / 0x8000), MTXMODE_APPLY);
}

/* Bubble Link: a soap bubble around him, colors sliding over it */
static void FunMoves_DrawWorld(PlayState* play)
{
    static const u32 kFilm[3] = { 0xff80d850, 0x80ffc050, 0x80a8ff50 };
    Player* link;
    MtxF f;
    Vec3f mid;
    Vec3f pos;
    f32 r;
    f32 wob;
    s16 yaw;
    s16 a;

    link = GET_PLAYER(play);
    if (!link || !Pack_Running(CHAOS_BUBBLE_LINK) || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    r = link->actor.focus.pos.y - link->actor.world.pos.y;
    mid = link->actor.world.pos;
    mid.y += r * 0.55f;
    r = r * 0.62f + 12.f;
    yaw = Camera_GetCamDirYaw(Play_GetCamera(play, play->activeCamId)) + 0x8000;
    wob = 0.035f * Math_SinS((s16)(gChaosState.ticks * 0xc00));
    K3_Begin(play, 1);
    K3_Frame(&f, &mid, 0, yaw, 0, r / 20.f);
    K3_ModelR(K3M_AIR_BUBBLE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + wob, 1.f - wob, 1.f + wob, 0xc0f0ff60);
    K3_Glow(1);
    for (int i = 0; i < 3; ++i)
    {
        a = (s16)(gChaosState.ticks * (0x180 + i * 0x40) + i * 0x5555);
        pos = mid;
        pos.x += (Math_CosS(yaw) * Math_SinS(a) * 0.62f + Math_SinS(yaw) * 0.6f) * r;
        pos.y += Math_CosS(a) * 0.62f * r;
        pos.z += (-Math_SinS(yaw) * Math_SinS(a) * 0.62f + Math_CosS(yaw) * 0.6f) * r;
        K3_Halo(&pos, r * 1.1f, kFilm[i]);
    }
}

static void FunMoves_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    f32 x;
    f32 y;
    f32 r;
    f32 speed;
    int n;
    char buf[16];
    s16 a;

    link = GET_PLAYER(play);
    if (!link)
        return;

    /* Speed Lines: streaks from the edges toward the middle, thinner to their tip */
    if (Pack_Running(CHAOS_SPEED_LINES))
    {
        speed = LINK_SPEED(link);
        if (speed < 0.f)
            speed = -speed;
        if (speed > 4.f && gChaosState.ctrl)
        {
            Art_Vignette(dl, 0.2f, 0xffffff50);
            for (int i = 0; i < 22; ++i)
            {
                a = (s16)Rand_Next();
                r = 105.f + Pack_Rand(40);
                x = Math_SinS(a) * 1.4f;
                y = Math_CosS(a);
                Art_Line(dl, 160 + x * (r + 35), 120 + y * (r + 35), 160 + x * 190, 120 + y * 190, 4.f, 0xffffffb0);
                Art_Line(dl, 160 + x * r, 120 + y * r, 160 + x * (r + 35), 120 + y * (r + 35), 1.5f, 0xffffffa0);
            }
        }
    }

    /* Jetpack: its fuel */
    if (Pack_Running(CHAOS_JETPACK) && (sMoves.thrusting || sMoves.fuel < JETPACK_FUEL))
    {
        n = sMoves.fuel < FPS / 2;
        Art_Board(dl, ART_STEEL, 104, 145, 216, 163, 0x485468f0, 0x181c28f0, 0xd0d8e8ff);
        Art_Glow(dl, 115, 154, 14, sMoves.thrusting ? 0xff801080 : 0);
        Art_Icon(dl, ART_FLAME, 115, 153 + (sMoves.thrusting ? (gChaosState.ticks & 1) : 0), 9, sMoves.thrusting ? 0xffa030ff : 0x909090ff);
        Art_Bar(dl, 126, 150, 211, 158, (f32)sMoves.fuel / JETPACK_FUEL, n ? ((gChaosState.ticks & 2) ? 0xff4030ff : 0xffc0a0ff) : 0xffa020ff);
    }

    /* Pinball: the score, on the table's dot display */
    if (Pack_Running(CHAOS_PINBALL) && sMoves.score)
    {
        char digits[10];
        u32 s = sMoves.score;
        int d = 0;

        do
        {
            digits[d++] = '0' + s % 10;
            s /= 10;
        }
        while (s && d < 9);
        n = 0;
        while (d)
        {
            buf[n++] = digits[--d];
            if (d && d % 3 == 0)
                buf[n++] = ',';
        }
        buf[n] = 0;
        Art_Board(dl, ART_STEEL, 98, 139, 222, 175, 0x706878ff, 0x2c2834ff, 0xe0d8f0ff);
        Art_Panel(dl, 106, 144, 214, 170, 0x0c0400ff, 0x1c0c00ff, 0x0c0808ff);
        Art_Glow(dl, 160, 157, 50, 0xff701040);
        Art_Mark(dl, 160, 157, buf, 0xff9020ff, 24.f, 0);
        /* Its dots: the dark grid over them */
        for (int i = 0; i < 12; ++i)
            Art_Fill(dl, 107, 145 + i * 2, 213, 145.6f + i * 2, 0x140800a0);
        for (int i = 0; i < 53; ++i)
            Art_Fill(dl, 107 + i * 2, 145, 107.6f + i * 2, 169, 0x14080080);
        for (int i = 0; i < 2; ++i)
            Art_Lamp(dl, i ? 218 : 102, 157, 2.8f, 0xff4030ff, ((gChaosState.ticks >> 2) & 1) == i);
    }
}

/*
 * The hooks
 */
static int FunMoves_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_PINBALL:
    case CHAOS_KILL_CAM:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void FunMoves_Start(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_PINBALL:
        sMoves.score = 0;
        sMoves.pinballWait = 0;
        break;
    case CHAOS_JETPACK:
        sMoves.fuel = JETPACK_FUEL;
        sMoves.holdA = 0;
        break;
    case CHAOS_HELICOPTER:
        sMoves.lift = 0.f;
        break;
    case CHAOS_RUBBER_LINK:
        sMoves.bounces = 0;
        break;
    case CHAOS_KILL_CAM:
        sMoves.killCam = 0;
        break;
    case CHAOS_DRAMATIC_ZOOM:
        sMoves.zoom = 0;
        sMoves.zoomWait = 2 * FPS;
        break;
    case CHAOS_GIANT_FOOTSTEPS:
        sMoves.walked = 0.f;
        if (link)
            sMoves.lastPos = link->actor.world.pos;
        break;
    }
}

static void FunMoves_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_HELICOPTER:
        sMoves.lift = 0.f;
        break;
    case CHAOS_TORNADO:
        sMoves.tornado = 0;
        break;
    case CHAOS_JETPACK:
        sMoves.thrusting = 0;
        break;
    case CHAOS_KILL_CAM:
        sMoves.killCam = 0;
        break;
    case CHAOS_DRAMATIC_ZOOM:
        sMoves.zoom = 0;
        break;
    }
}

static void FunMoves_NewScene(void)
{
    sMoves.killCam = 0;
    sMoves.zoom = 0;
    sMoves.tornado = 0;
    sMoves.lift = 0.f;
    sMoves.walked = 0.f;
    sMoves.thrusting = 0;
    sMoves.viewSaved = 0;
    sMoves.lastPos.x = sMoves.lastPos.y = sMoves.lastPos.z = 0.f;
}

const ChaosPart kFunMoves = {
    .canPick    = FunMoves_CanPick,
    .start      = FunMoves_Start,
    .end        = FunMoves_End,
    .update     = FunMoves_Update,
    .newScene   = FunMoves_NewScene,
    .preDraw    = FunMoves_PreDraw,
    .postDraw   = FunMoves_PostDraw,
    .drawHud    = FunMoves_DrawHud,
    .drawWorld  = FunMoves_DrawWorld,
};

/* How he is turned, on its own: before what body.c does to how he is drawn */
const ChaosPart kFunMovesLink = {
    .wantsLink  = FunMoves_WantsLink,
    .linkMatrix = FunMoves_LinkMatrix,
};
