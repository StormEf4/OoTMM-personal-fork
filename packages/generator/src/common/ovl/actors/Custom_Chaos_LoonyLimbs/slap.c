/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * Slap Contest. A meme like those of Custom_Chaos_LoonyMemes/memes.c, in this
 * pack because that one is full.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_local.h"
#include "../Custom_Chaos_Brawl/zany_imp.h"

enum { SLAP_NONE, SLAP_SIT, SLAP_MINE, SLAP_SLAP, SLAP_THEIRS, SLAP_TAKEN, SLAP_OUT };
#define SLAP_TIME       (4 * FPS)
#define SLAPS           2               /* As many good ones he takes */
#define TABLE           24.f
#define SEAT            17.f

static struct
{
    u16         frames;
    WildView    view;
    Vec3f       eye;
    u8          eyeSet;
    u8          slap;
    u8          slapped;            /* Good ones he gave */
    u8          good;
    u16         slapTime;
    s16         slapYaw;
    s16         needle;
    f32         green;
    Vec3f       seat;
    ZanyImp     rival;
    Actor*      rivalIs;            /* NULL: the imp */
}
sSlap;

static Vec3f Slap_RivalSeat(void)
{
    return Pack_Ahead(&sSlap.seat, sSlap.slapYaw, TABLE * 2.f * (GROWN ? 1.3f : 1.f), 0.f);
}

static void Slap_Stop(PlayState* play)
{
    if (sSlap.rivalIs && Pack_EnemyOk(play, sSlap.rivalIs))
        sSlap.rivalIs->freezeTimer = 0;
    if (sSlap.slap && !sSlap.rivalIs && sSlap.rival.on)
        Imp_Out(&sSlap.rival);
    sSlap.rivalIs = NULL;
    sSlap.rival.on = 0;
    sSlap.slap = SLAP_NONE;
    sSlap.slapTime = 0;
}

static void Slap_Turn(int whose)
{
    sSlap.slap = whose;
    sSlap.slapTime = 0;
    sSlap.needle = 0;
    sSlap.good = 0;
    sSlap.green = Pack_RandF(0.4f, 0.8f);
    PlaySound(SFX_TICK);
}

/* 0 to 1, there and back */
static f32 Slap_Needle(void)
{
    return fabsf((f32)sSlap.needle) / 0x8000;
}

static void Slap_Contest(PlayState* play, Player* link)
{
    Input* input;
    Vec3f to;
    Vec3f mid;
    Actor* a;
    int hit;

    if (sSlap.slap == SLAP_NONE)
    {
        if (!gChaosState.ctrl || ++sSlap.slapTime < 2 * FPS || !Pack_Standing(link))
            return;
        /* Seen from the side if there is room for a table that way */
        sSlap.seat = link->actor.world.pos;
        for (int i = 0; ; ++i)
        {
            if (i == 4)
                return;
            sSlap.slapYaw = (s16)(Pack_CamYaw(play) + 0x3800 + i * 0x4000);
            to = Slap_RivalSeat();
            to.y = Pack_FloorAt(play, &to, 40.f);
            if (fabsf(to.y - sSlap.seat.y) < 16.f && !Pack_Blocked(play, &sSlap.seat, &to))
                break;
        }
        a = Brawl_NearestEnemy(play, &sSlap.seat, 420.f);
        if (a && Wild_Middle(a) > 32.f)
            a = NULL;
        sSlap.rivalIs = a;
        if (!a)
            Imp_Set(&sSlap.rival, &to, (s16)(sSlap.slapYaw + 0x8000), GROWN ? 1.6f : 1.3f, 9);
        Pack_Burst(&to, PART_SMOKE, 12, 5.f, 0xffffffb0);
        Pack_Burst(&sSlap.seat, PART_SMOKE, 8, 4.f, 0xffffffb0);
        Brawl_Banner("SLAP CONTEST!", 0xffd060ff, 34);
        PlaySound(SFX_BOX);
        sSlap.slap = SLAP_SIT;
        sSlap.slapTime = sSlap.slapped = 0;
        return;
    }
    if (sSlap.rivalIs && !Pack_EnemyOk(play, sSlap.rivalIs))
    {
        sSlap.rivalIs = NULL;
        Slap_Stop(play);
        return;
    }
    if (sSlap.rivalIs && sSlap.slap != SLAP_OUT)
    {
        to = Slap_RivalSeat();
        to.y += SEAT;
        sSlap.rivalIs->world.pos = to;
        sSlap.rivalIs->shape.rot.y = (s16)(sSlap.slapYaw + 0x8000);
        Brawl_Hold(sSlap.rivalIs);
    }
    if (!gChaosState.ctrl)
        return;
    sSlap.slapTime++;
    input = Wild_Input(play);
    hit = input->press.button & A_BUTTON;
    if (sSlap.slap < SLAP_OUT)
    {
        Zany_Carry(play, link, &sSlap.seat);
        Brawl_Turn(link, sSlap.slapYaw);
    }
    switch (sSlap.slap)
    {
    case SLAP_SIT:
        if (sSlap.slapTime > 2 * FPS)
            Slap_Turn(SLAP_MINE);
        break;
    case SLAP_MINE:
    case SLAP_THEIRS:
        sSlap.needle += 0x500 + sSlap.slapped * 0x180;
        if (sSlap.slapTime < 8 || (!hit && sSlap.slapTime < SLAP_TIME))
            break;
        sSlap.good = hit && fabsf(Slap_Needle() - sSlap.green) < 0.1f;
        sSlap.slap = sSlap.slap == SLAP_MINE ? SLAP_SLAP : SLAP_TAKEN;
        sSlap.slapTime = 0;
        PlaySound(sSlap.good ? SFX_DECIDE : SFX_CANCEL);
        break;
    case SLAP_SLAP:
        if (sSlap.slapTime == 5)
        {
            to = Slap_RivalSeat();
            mid = to;
            mid.y += SEAT + 22.f;
            PlaySound(SFX_SWING);
            if (!sSlap.good)
            {
                Pack_FloatText(&mid, "WHIFF!", 0xc0c0d0ff, 0);
                break;
            }
            sSlap.slapped++;
            PlaySound(NA_SE_IT_HAND_CLAP);
            PlaySound(SFX_HAMMER);
            Pack_Burst(&mid, PART_STAR, 9, 6.f, 0xffe060ff);
            Pack_FloatText(&mid, "SLAP!", 0xffd040ff, 1);
            sSlap.rival.hurt = 10;
            if (sSlap.slapped < SLAPS)
                break;
            /* Out of the picture */
            sSlap.slap = SLAP_OUT;
            sSlap.slapTime = 0;
            sSlap.rival.rise = 15.f;
            if (sSlap.rivalIs)
            {
                sSlap.rivalIs->world.pos.y -= SEAT;
                sSlap.rivalIs->freezeTimer = 0;
                Brawl_Knock(sSlap.rivalIs, sSlap.slapYaw, 200.f);
                Brawl_Defeat(play, sSlap.rivalIs, 0);
            }
            Pack_Quake(play, 5, 10);
            Brawl_Banner("KNOCKOUT!", 0x80ff90ff, 30);
            break;
        }
        if (sSlap.slapTime > 22)
            Slap_Turn(SLAP_THEIRS);
        break;
    case SLAP_TAKEN:
        if (sSlap.slapTime == 5)
        {
            mid = link->bodyPartsPos[BP_HEAD];
            PlaySound(SFX_SWING);
            if (sSlap.good)
            {
                Pack_FloatText(&mid, "DUCKED!", 0x80ff90ff, 0);
                break;
            }
            PlaySound(NA_SE_IT_HAND_CLAP);
            PlaySound(SFX_HAMMER);
            Pack_Burst(&mid, PART_STAR, 10, 6.f, 0xffe060ff);
            Pack_Voice(link, VOICE_FALL);
            Pack_Note(play, "SLAP!", 0xff6050ff);
            Pack_Hurt(play, link, ONE_HEART, 0);
            ChaosBase_Fling((s16)(sSlap.slapYaw + 0x8000 - 0x1000), 24.f, 16);
            Zany_Launch(link, 14.f);
            Pack_Quake(play, 6, 12);
            Slap_Stop(play);
            break;
        }
        if (sSlap.slapTime > 22)
            Slap_Turn(SLAP_MINE);
        break;
    case SLAP_OUT:
        if (!sSlap.rivalIs && sSlap.rival.on)
        {
            to = Pack_Ahead(&sSlap.rival.w.pos, sSlap.slapYaw, 17.f, 0.f);
            if (!Pack_Blocked(play, &sSlap.rival.w.pos, &to))
                sSlap.rival.w.pos = to;
            if (Imp_Fall(&sSlap.rival))
                Imp_Out(&sSlap.rival);
        }
        if (sSlap.slapTime < 2 * FPS)
            break;
        sSlap.rivalIs = NULL;
        Slap_Stop(play);
        break;
    }
}

static void Slap_Draw(PlayState* play)
{
    const ZanyImp* m;
    MtxF f;
    Vec3f pos;
    f32 k;
    s16 arm;
    int out;

    if (!sSlap.slap)
        return;
    k = GROWN ? 1.3f : 1.f;
    K3_Begin(play, 0);
    K3_Frame(&f, &sSlap.seat, 0, sSlap.slapYaw, 0, k);
    K3_ModelR(K3M_TEA_CHAIR, &f, 0.f, 0.f, -4.f, 0, 0, 0, 1.f, 1.f, 1.f, 0);
    K3_ModelR(K3M_TEA_TABLE, &f, 0.f, 0.f, TABLE, 0, 0, 0, 0.8f, 1.f, 0.8f, 0);
    K3_ModelR(K3M_TEA_CHAIR, &f, 0.f, 0.f, TABLE * 2.f + 4.f, 0, (s16)0x8000, 0, 1.f, 1.f, 1.f, 0);
    m = &sSlap.rival;
    if (sSlap.rivalIs || !m->on)
        return;
    out = sSlap.slap == SLAP_OUT;
    arm = -0x1800;
    if (sSlap.slap == SLAP_THEIRS)
        arm = (s16)(-0x6000 + Math_SinS((s16)(sSlap.frames * 0x900)) * 0x500);
    else if (sSlap.slap == SLAP_TAKEN && sSlap.slapTime < 14)
        arm = -0x4000;
    pos = m->w.pos;
    if (out)
        pos.y += m->up;
    K3_Frame(&f, &pos, out ? (s16)(-sSlap.slapTime * 0x1400) : m->hurt ? -0xa00 : sSlap.slap == SLAP_TAKEN && sSlap.slapTime < 14 ? 0xc00 : 0, (s16)(sSlap.slapYaw + 0x8000), 0, m->size);
    /* He sits: his feet over the edge of the seat */
    k = out ? 0.f : (SEAT * (GROWN ? 1.3f : 1.f)) / m->size - 9.f;
    K3_ModelR(K3M_IMP_BODY, &f, 0.f, k, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, m->hurt & 2 ? 0xffffffff : m->color);
    for (int s = -1; s <= 1; s += 2)
    {
        K3_ModelR(K3M_IMP_LEG, &f, s * 3.3f, 9.f + k, 0.f, -0x3800, (s16)(s * 0x600), 0, 1.f, 1.f, 1.f, m->color);
        K3_ModelR(K3M_IMP_ARM, &f, s * 5.8f, 18.f + k, 0.f, s < 0 ? arm : -0x1400, s < 0 && arm == -0x4000 ? 0x2000 : 0, (s16)(s * 0x500), 1.f, 1.f, 1.f, m->color);
    }
}

static void Slap_Hud(Gfx** dl)
{
    f32 left;
    f32 x;
    f32 y;
    f32 g;

    if (sSlap.slap != SLAP_MINE && sSlap.slap != SLAP_THEIRS)
        return;
    /* Where Loony_Prompt puts what it says */
#if defined(GAME_MM)
    left = 188.f;
    y = 142.f;
#else
    left = 98.f;
    y = 186.f;
#endif
    Loony_Prompt(dl, y, sSlap.slap == SLAP_MINE ? "Slap him " ART_A : "Duck " ART_A, 0.f, sSlap.slap == SLAP_MINE ? 0x60e070ff : 0xff7050ff);
    /* Over its bar: longer, with the good part in green */
    Art_Panel(dl, left - 2.f, y + 12.f, left + 126.f, y + 24.f, 0x701c28ff, 0x300c14ff, 0xfff4d8ff);
    g = left + 124.f * sSlap.green;
    Art_Gradient(dl, g - 21.f, y + 14.f, g + 21.f, y + 22.f, 0xe8b830ff, 0xa07010ff);
    Art_Gradient(dl, g - 12.4f, y + 14.f, g + 12.4f, y + 22.f, 0x60f070ff, 0x20a040ff);
    x = left + 124.f * Slap_Needle();
    Art_Fill(dl, x - 2.2f, y + 10.f, x + 2.2f, y + 26.f, 0x100808c0);
    Art_Fill(dl, x - 1.4f, y + 10.f, x + 1.4f, y + 25.f, 0xffffffff);
    Art_Badge(dl, ART_BALL, x, y + 10.f, 3.6f, 0xffe880ff);
}

/*
 * The hooks
 */
static void Slap_Start(PlayState* play, int effect)
{
    if (effect != CHAOS_SLAP_CONTEST)
        return;
    memset(&sSlap, 0, sizeof(sSlap));
    sSlap.slapTime = FPS;
}

static void Slap_End(PlayState* play, int effect)
{
    if (effect == CHAOS_SLAP_CONTEST)
        Slap_Stop(play);
}

static void Slap_NewScene(void)
{
    memset(&sSlap, 0, sizeof(sSlap));
}

static void Slap_Update(PlayState* play, Player* link)
{
    sSlap.frames++;
    if (Pack_Running(CHAOS_SLAP_CONTEST))
        Slap_Contest(play, link);
}

static int Slap_Seated(void)
{
    return sSlap.slap && sSlap.slap < SLAP_OUT;
}

/* From the side, as such contests are shown */
static void Slap_View(PlayState* play)
{
    Vec3f mid;
    Vec3f eye;
    View* view;

    view = &play->view;
    Wild_ViewBegin(&sSlap.view, view);
    if (!Slap_Seated() || !gChaosState.ctrl)
    {
        sSlap.eyeSet = 0;
        return;
    }
    mid = Pack_Ahead(&sSlap.seat, sSlap.slapYaw, TABLE * (GROWN ? 1.3f : 1.f), TALL * 0.7f);
    eye = Pack_Ahead(&mid, (s16)(sSlap.slapYaw - 0x3400), 150.f, 34.f);
    Pack_Camera(play, &mid, &eye, 1);
    if (!sSlap.eyeSet)
        sSlap.eye = view->eye;
    sSlap.eyeSet = 1;
    sSlap.eye.x += (eye.x - sSlap.eye.x) * 0.2f;
    sSlap.eye.y += (eye.y - sSlap.eye.y) * 0.2f;
    sSlap.eye.z += (eye.z - sSlap.eye.z) * 0.2f;
    view->eye = sSlap.eye;
    view->at = mid;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 50.f;
    Wild_ViewEnd(&sSlap.view, view);
}

static void Slap_LinkMatrix(Actor* link, PlayState* play)
{
    if (Slap_Seated())
        Matrix_Translate(0.f, SEAT * 100.f * (GROWN ? 1.3f : 1.f) + 350.f - HIPS, 0.f, MTXMODE_APPLY);
}

static void Slap_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (!Slap_Seated() || !Loony_OwnBody(play))
        return;
    if (limb == LIMB_ROOT)
        pos->y = HIPS;
    Wild_SitLimb(limb, rot, 0x4400);
    if (limb == LIMB_L_SHOULDER)
        Loony_Rot(rot, 0, 0x300, 0x6800);
    else if (limb == LIMB_R_SHOULDER)
    {
        if (sSlap.slap == SLAP_MINE)
            Loony_Rot(rot, 0, 0x5000, (s16)(0x4000 + Math_SinS((s16)(sSlap.frames * 0x1800)) * 0x380));
        else if (sSlap.slap == SLAP_SLAP && sSlap.slapTime < 14)
            Loony_Rot(rot, 0, sSlap.slapTime < 4 ? 0x5800 : -0x1800, 0x4000);
        else
            Loony_Rot(rot, 0, -0x300, 0x6800);
    }
    else if (limb == LIMB_L_FOREARM || limb == LIMB_R_FOREARM)
        Loony_Rot(rot, 0, 0, 0);
    else if (limb == LIMB_UPPER && sSlap.slap == SLAP_TAKEN && sSlap.good && sSlap.slapTime < 16)
        rot->y -= 0x2400;
}

static void Slap_DrawHud(PlayState* play, Gfx** dl)
{
    if (gChaosState.ctrl && Pack_Running(CHAOS_SLAP_CONTEST))
        Slap_Hud(dl);
}

static void Slap_DrawWorld(PlayState* play)
{
    if (Pack_Running(CHAOS_SLAP_CONTEST))
        Slap_Draw(play);
}

const ChaosPart kLoonySlap = {
    .start      = Slap_Start,
    .end        = Slap_End,
    .update     = Slap_Update,
    .newScene   = Slap_NewScene,
    .view       = Slap_View,
    .linkMatrix = Slap_LinkMatrix,
    .limb       = Slap_Limb,
    .drawHud    = Slap_DrawHud,
    .drawWorld  = Slap_DrawWorld,
};
