/*
 * Fork: Chaos Mode's "Loony" packs (see Custom_Chaos_Brawl/loony_local.h):
 * enemies with new tricks. Wrestlers, Gone Fishing, Belly Floppers, Bad
 * Breath, Rocket Packs and On the Beat. Where an area has no enemies, two imps
 * do it (loony_foe.h).
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/loony_foe.h"

/* Wrestlers */
enum { WRESTLE_LIFT = 1, WRESTLE_HOLD, WRESTLE_SLAM, WRESTLE_POSE };
#define LIFT_FRAMES     12
#define HOLD_FRAMES     34
#define SLAM_FRAMES     7
#define POSE_FRAMES     64
#define LIE_FRAMES      18              /* Link, after it */
/* Gone Fishing */
enum { FISH_CAST = 1, FISH_REEL };
enum { CATCH_NONE, CATCH_HAT, CATCH_RUPEES, CATCH_LINK };
#define CAST_FRAMES     14
#define CATCH_WORTH     15
/* Belly Floppers */
enum { FLOP_CROUCH = 1, FLOP_RISE, FLOP_HANG, FLOP_FALL, FLOP_LIE };
#define FLOP_UP         230.f
#define FLAT_FRAMES     (FPS * 3 / 2)
/* Bad Breath */
#define CLOUD_FAR       44.f
#define CLOUD_R         56.f
/* Rocket Packs */
enum { ROCKET_LIT = 1, ROCKET_FLY, ROCKET_DIVE };
/* On the Beat */
#define BEAT_SLOW       26
#define BEAT_FAST       7
#define BEAT_MOVE       5
#define DRUMMER         1.9f

static struct
{
    u16         frames;
    LoonyFoes   wrestlers;
    LoonyFoe*   grip;                   /* Who has Link */
    u8          lying;                  /* Link, slammed */
    LoonyFoes   fishers;
    LoonyFoe*   hatBy;                  /* Who has his hat */
    MtxF        head;
    u8          headSet;
    LoonyFoes   floppers;
    u8          flat;                   /* Link, under one */
    LoonyFoes   breathers;
    u8          sick;
    u8          sickFor;
    LoonyFoes   rockets;
    LoonyFoes   dancers;
    Vec3f       drum;
    s16         drumYaw;
    u8          drumOn;
    u8          beat;                   /* Frames to the next one */
    u8          beatOf;
    u8          beats;
    u8          sway;
}
sFoe;

static int Foe_On(int effect)
{
    return Pack_Running(effect);
}

/* Doing something of another of these effects */
static int Foe_Busy(const LoonyFoes* mine, const LoonyFoe* f)
{
    const LoonyFoes* const kLists[] = { &sFoe.wrestlers, &sFoe.fishers, &sFoe.floppers, &sFoe.rockets };

    if (!f->actor)
        return 0;
    for (int i = 0; i < (int)ARRAY_COUNT(kLists); ++i)
    {
        if (kLists[i] == mine)
            continue;
        for (int j = 0; j < FOES; ++j)
        {
            if (kLists[i]->foe[j].on && kLists[i]->foe[j].actor == f->actor && kLists[i]->foe[j].state)
                return 1;
        }
    }
    return 0;
}

/*
 * Wrestlers
 */
static void Foe_LetGo(LoonyFoe* f, int wait)
{
    f->state = 0;
    f->wait = wait;
    if (sFoe.grip == f)
        sFoe.grip = NULL;
}

static void Foe_Wrestle(PlayState* play, Player* link)
{
    static const char* const kCounts[] = { "1!", "2!", "3!" };
    Vec3f head;
    Vec3f to;
    Vec3f* pos;
    f32 k;
    f32 d;

    Foes_Sync(play, link, &sFoe.wrestlers, 2, 1.5f);
    if (sFoe.lying)
        sFoe.lying--;
    if (sFoe.grip && (!sFoe.grip->on || !sFoe.grip->state))
        sFoe.grip = NULL;
    if (!gChaosState.ctrl)
        return;
    EACH_FOE(f, &sFoe.wrestlers)
    {
        pos = Foe_Pos(f);
        d = Pack_DistXZ(pos, &link->actor.world.pos);
        if (!f->state)
        {
            if (!f->actor)
                Imp_Update(play, link, &f->imp, 0.f);
            if (sFoe.grip || sFoe.lying || f->wait || d > 420.f || f->hurt || (!f->actor && f->imp.hurt) || Foe_Busy(&sFoe.wrestlers, f))
                continue;
            if (d > 46.f)
            {
                /* Arms wide, right at him */
                Foe_Walk(play, f, &link->actor.world.pos, 4.6f);
                continue;
            }
            if (!Pack_Free(link) || fabsf(pos->y - link->actor.world.pos.y) > 60.f)
                continue;
            sFoe.grip = f;
            f->state = WRESTLE_LIFT;
            f->time = LIFT_FRAMES;
            f->from = link->actor.world.pos;
            PlaySound(NA_SE_PL_PULL_UP_BIGROCK);
            Pack_Voice(link, VOICE_SURPRISE);
            continue;
        }
        Foe_Hold(f);
        f->time--;
        if (f->state == WRESTLE_POSE)
        {
            /* For the crowd: up and down, this side and that side, and everybody takes a picture */
            Foe_Turn(f, Wild_Yaw(pos, &play->view.eye), 0x1000);
            if (f->actor)
                f->actor->shape.rot.z = (s16)(f->rot.z + Math_SinS((s16)(f->time * 0x1000)) * 0x900);
            else if (f->time % 16 == 8)
                f->imp.rise = 5.f;
            if (!f->actor)
                Imp_Fall(&f->imp);
            if (f->time > POSE_FRAMES - 38 && (POSE_FRAMES - f->time) % 12 == 2 && (POSE_FRAMES - f->time) / 12 < 3)
            {
                to = Pack_Ahead(pos, 0, 0.f, Foe_Top(f) + 26.f);
                Pack_FloatText(&to, kCounts[(POSE_FRAMES - f->time) / 12], 0xffe060ff, 1);
                PlaySound(SFX_HAMMER);
            }
            if (f->time == POSE_FRAMES - 38)
            {
                to = Pack_Ahead(pos, 0, 0.f, 70.f);
                Pack_Confetti(&to, 24, 6.f);
                PlaySound(NA_SE_SY_CORRECT_CHIME);
            }
            if (f->time % 5 == 0)
                Pack_Tone(NA_SE_IT_HAND_CLAP, Pack_Rand(7) - 3);
            if (f->time)
                continue;
            Foe_Up(f);
            Foe_LetGo(f, 4 * FPS);
            continue;
        }
        /* It has him. A blow makes it let go */
        if (f->hurt || !Wild_CanDrawLink(link))
        {
            Foe_LetGo(f, 2 * FPS);
            continue;
        }
        Wild_Safe(link);
        head = *pos;
        head.y += Foe_Top(f);
        switch (f->state)
        {
        case WRESTLE_LIFT:
            k = 1.f - (f32)f->time / LIFT_FRAMES;
            to.x = f->from.x + (head.x - f->from.x) * k;
            to.y = f->from.y + (head.y - f->from.y) * k + 14.f * Math_SinS((s16)(k * 0x8000));
            to.z = f->from.z + (head.z - f->from.z) * k;
            Zany_Carry(play, link, &to);
            if (f->time)
                break;
            f->state = WRESTLE_HOLD;
            f->time = HOLD_FRAMES;
            f->turn = 0;
            Pack_Voice(link, VOICE_FALL);
            break;
        case WRESTLE_HOLD:
            /* Round and round with him, faster and faster */
            f->turn += 0x90;
            *Foe_Yaw(f) += f->turn;
            Zany_Carry(play, link, &head);
            Brawl_Turn(link, (s16)(*Foe_Yaw(f) + 0x4000));
            if (f->time % 7 == 0)
                PlaySound(NA_SE_IT_ROLLING_CUT);
            if (f->time)
                break;
            f->state = WRESTLE_SLAM;
            f->time = SLAM_FRAMES;
            f->from = link->actor.world.pos;
            to = Pack_Ahead(pos, *Foe_Yaw(f), 46.f, 0.f);
            to.y = Pack_FloorAt(play, &to, 60.f);
            if (to.y < pos->y - 60.f || Pack_Blocked(play, pos, &to))
                to = *pos;
            f->to = to;
            break;
        case WRESTLE_SLAM:
            k = 1.f - (f32)f->time / SLAM_FRAMES;
            to.x = f->from.x + (f->to.x - f->from.x) * k;
            to.y = f->from.y + (f->to.y - f->from.y) * k * k;
            to.z = f->from.z + (f->to.z - f->from.z) * k;
            Zany_Carry(play, link, &to);
            if (f->time)
                break;
            f->state = WRESTLE_POSE;
            f->time = POSE_FRAMES;
            Foe_Take(f);
            sFoe.lying = LIE_FRAMES;
            sFoe.grip = NULL;
            link->invincibilityTimer = 0;
            Pack_Hurt(play, link, HALF_HEART, 0);
            Pack_Voice(link, VOICE_DAMAGE);
            PlaySound(SFX_EXPLOSION);
            PlaySound(SFX_HAMMER);
            Pack_Quake(play, 6, 12);
            Pack_Burst(&f->to, PART_SMOKE, 12, 6.f, 0xd8c8a0c0);
            Pack_Burst(&f->to, PART_STAR, 8, 5.f, 0xffe060ff);
            Pack_Note(play, "SLAM!", 0xffc040ff);
            break;
        }
    }
    if (sFoe.lying)
    {
        Brawl_Stop(play, Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        if (sFoe.lying == 1)
            Pack_Trip(play, link);
    }
}

/* The crowd's cameras going off, here and there */
static void Foe_DrawFlashes(PlayState* play, const LoonyFoe* f)
{
    const Vec3f* pos;
    Vec3f at;
    u32 h;

    if (f->state != WRESTLE_POSE)
        return;
    pos = Foe_Pos((LoonyFoe*)f);
    for (int i = 0; i < 3; ++i)
    {
        h = Wild_Hash(f->time / 3, i, 7);
        at = Pack_Ahead(pos, (s16)h, 90.f + (h >> 16 & 63), 30.f + (h >> 24 & 63));
        K3_Halo(&at, 60.f, 0xffffff00 | (f->time % 3 == 2 ? 0xf0 : 0x60));
    }
}

/*
 * Gone Fishing
 */
/* Its rod: held out in front of it; where its tip is */
static Vec3f Foe_Rod(LoonyFoe* f, MtxF* frame)
{
    Vec3f grip;
    Vec3f tip;
    f32 k;
    f32 y;
    f32 z;
    s16 pitch;

    /* Back, then whipped forward */
    pitch = 0;
    if (f->state == FISH_CAST)
        pitch = f->time > CAST_FRAMES - 5 ? -0x3000 : 0x1400;
    else if (f->state == FISH_REEL)
        pitch = (s16)(-0x600 + Math_SinS((s16)(sFoe.frames * 0x1800)) * 0x500);
    k = Wild_Clamp(Foe_Mid(f) / 22.f, 0.8f, 1.5f);
    grip = Pack_Ahead(Foe_Pos(f), *Foe_Yaw(f), 9.f * k, Foe_Mid(f) + (f->actor ? 0.f : f->imp.up));
    if (frame)
        K3_Frame(frame, &grip, pitch, *Foe_Yaw(f), 0, k);
    y = 34.f * k;
    z = 46.f * k;
    tip = Pack_Ahead(&grip, *Foe_Yaw(f), z * Math_CosS(pitch) + y * Math_SinS(pitch), y * Math_CosS(pitch) - z * Math_SinS(pitch));
    return tip;
}

static void Foe_HatBack(PlayState* play)
{
    if (!sFoe.hatBy)
        return;
    sFoe.hatBy = NULL;
    Pack_Note(play, "Got it back!", 0x90ff90ff);
    PlaySound(SFX_ITEM);
}

static void Foe_Caught(PlayState* play, Player* link, LoonyFoe* f)
{
    int n;

    n = 1 + Pack_Rand(3);
    if (n == CATCH_HAT && (sFoe.hatBy || !Loony_OwnBody(play)))
        n = CATCH_LINK;
    if (n == CATCH_RUPEES && gSave.info.playerData.rupees < CATCH_WORTH)
        n = CATCH_LINK;
    f->n = n;
    f->time = 0;
    PlaySound(NA_SE_IT_HOOKSHOT_STICK_OBJ);
    if (n == CATCH_HAT)
    {
        sFoe.hatBy = f;
        Pack_Note(play, "My hat!", 0xffc060ff);
        Pack_Voice(link, VOICE_SURPRISE);
        return;
    }
    if (n == CATCH_RUPEES)
    {
        Pack_AddRupees(-CATCH_WORTH);
        Pack_Note(play, "-15", 0xff8060ff);
        PlaySound(SFX_RUPEE_COUNT);
        return;
    }
    Pack_Note(play, "It's a big one!", 0xffe060ff);
    Pack_Voice(link, VOICE_FALL);
}

static void Foe_Fish(PlayState* play, Player* link)
{
    Vec3f tip;
    Vec3f waist;
    f32 d;
    f32 k;

    Foes_Sync(play, link, &sFoe.fishers, 2, 1.4f);
    if (sFoe.hatBy && !sFoe.hatBy->on)
        Foe_HatBack(play);
    if (!gChaosState.ctrl)
        return;
    waist = link->bodyPartsPos[BP_WAIST];
    EACH_FOE(f, &sFoe.fishers)
    {
        d = Pack_DistXZ(Foe_Pos(f), &link->actor.world.pos);
        tip = Foe_Rod(f, NULL);
        if (f->hurt)
        {
            /* Whatever it has, it drops */
            if (sFoe.hatBy == f)
                Foe_HatBack(play);
            else if (f->state == FISH_REEL && f->n == CATCH_RUPEES)
                Pack_AddRupees(CATCH_WORTH);
            f->state = 0;
            f->wait = 3 * FPS;
        }
        switch (f->state)
        {
        case 0:
            f->to = tip;
            f->to.y -= 14.f;
            if (!f->actor)
                Imp_Update(play, link, &f->imp, d > 260.f ? 2.5f : 0.f);
            if (f->wait || d < 70.f || d > 460.f || Foe_Busy(&sFoe.fishers, f) || Pack_Blocked(play, &tip, &waist))
                break;
            f->state = FISH_CAST;
            f->time = CAST_FRAMES;
            f->from = tip;
            /* Where he is going to be */
            f->to = Pack_Ahead(&waist, LINK_YAW(link), LINK_SPEED(link) * 8.f, 0.f);
            Zany_SoundAt(play, &tip, NA_SE_IT_SWORD_SWING_HARD);
            break;
        case FISH_CAST:
            Foe_Hold(f);
            Foe_Turn(f, Wild_Yaw(Foe_Pos(f), &link->actor.world.pos), 0x1800);
            if (--f->time)
                break;
            f->state = FISH_REEL;
            f->n = CATCH_NONE;
            f->time = 0;
            if (Pack_Dist(&f->to, &waist) < 40.f && Pack_Free(link))
                Foe_Caught(play, link, f);
            break;
        case FISH_REEL:
            Foe_Hold(f);
            if (f->time < 200)
                f->time++;
            if (f->time % 6 == 0)
                Zany_SoundAt(play, &tip, NA_SE_IT_FISHING_REEL_SLOW);
            if (f->n == CATCH_LINK)
            {
                Foe_Turn(f, Wild_Yaw(Foe_Pos(f), &link->actor.world.pos), 0x1800);
                f->to = waist;
                if (!Pack_Free(link) || f->time > 70)
                {
                    f->state = 0;
                    f->wait = 3 * FPS;
                    break;
                }
                Brawl_Push(link, Wild_Yaw(&link->actor.world.pos, Foe_Pos(f)), 11.f);
                ChaosBase_SafeFall();
                if (sFoe.frames % 4 == 0)
                    Pack_Burst(&link->actor.world.pos, PART_SMOKE, 1, 2.f, 0xd8c8a0a0);
                if (d > 54.f)
                    break;
                /* Too small: back with it. But first... */
                Pack_Hurt(play, link, HALF_HEART, 0);
                ChaosBase_Fling(Wild_Yaw(Foe_Pos(f), &link->actor.world.pos), 9.f, 8);
                Pack_Note(play, "Too small!", 0xffa060ff);
                PlaySound(SFX_HAMMER);
                f->state = 0;
                f->wait = 4 * FPS;
                break;
            }
            k = Pack_Dist(&f->to, &tip);
            if (k < 14.f)
            {
                if (f->n == CATCH_RUPEES)
                    PlaySound(SFX_FIVE);
                f->state = 0;
                f->n = CATCH_NONE;
                f->wait = 2 * FPS + Pack_Rand(2 * FPS);
                break;
            }
            k = 12.f / k;
            f->to.x += (tip.x - f->to.x) * k;
            f->to.y += (tip.y - f->to.y) * k;
            f->to.z += (tip.z - f->to.z) * k;
            break;
        }
    }
}

static void Foe_DrawFishers(PlayState* play)
{
    MtxF f1;
    Vec3f tip;
    Vec3f hook;
    f32 k;

    K3_Begin(play, 0);
    EACH_FOE(f, &sFoe.fishers)
    {
        if (!f->actor)
            Foe_DrawImp(play, f, 0, -0x4000, -0x4000, 0);
        if (Pack_DistXZ(Foe_Pos(f), &GET_PLAYER(play)->actor.world.pos) > 700.f)
            continue;
        tip = Foe_Rod(f, &f1);
        K3_Model(K3M_FISHING_ROD, &f1, 0);
        hook = f->to;
        if (f->state == FISH_CAST)
        {
            k = 1.f - (f32)f->time / CAST_FRAMES;
            hook.x = f->from.x + (f->to.x - f->from.x) * k;
            hook.y = f->from.y + (f->to.y - f->from.y) * k + 60.f * Math_SinS((s16)(k * 0x8000));
            hook.z = f->from.z + (f->to.z - f->from.z) * k;
        }
        K3_Beam(&tip, &hook, 0.7f, 0xf0f0f0ff);
        K3_Frame(&f1, &hook, 0, (s16)(sFoe.frames * 0x300), 0, 0.26f);
        K3_Model(K3M_FISH_HOOK, &f1, 0);
        if (sFoe.hatBy == f)
        {
            K3_Frame(&f1, &hook, 0x3000, (s16)(sFoe.frames * 0x300), 0, 1.1f * THICK);
            K3_Model(K3M_LINK_CAP, &f1, Wild_TunicColor(GET_PLAYER(play)));
        }
        else if (f->state == FISH_REEL && f->n == CATCH_RUPEES)
        {
            K3_Frame(&f1, &hook, 0, (s16)(sFoe.frames * 0x900), 0, 0.8f);
            K3_Model(K3M_BAIT_RUPEE, &f1, 0xe03030ff);
        }
    }
}

/*
 * Belly Floppers
 */
static void Foe_FlopLand(PlayState* play, Player* link, LoonyFoe* f)
{
    Vec3f* pos;

    pos = Foe_Pos(f);
    f->state = FLOP_LIE;
    f->time = FPS * 5 / 4;
    PlaySound(SFX_EXPLOSION);
    PlaySound(SFX_THUD);
    Pack_Quake(play, 5, 10);
    Pack_Burst(pos, PART_SMOKE, 14, 7.f, 0xd8c8a0c0);
    if (Pack_DistXZ(pos, &link->actor.world.pos) > 46.f || fabsf(pos->y - link->actor.world.pos.y) > 40.f || !Pack_Free(link) || link->invincibilityTimer)
        return;
    sFoe.flat = FLAT_FRAMES;
    Pack_Hurt(play, link, HALF_HEART, 0);
    Pack_Voice(link, VOICE_GROAN);
    Pack_Note(play, "SPLAT!", 0xffc040ff);
    Pack_Burst(&link->actor.world.pos, PART_STAR, 8, 5.f, 0xffe060ff);
}

static void Foe_Flop(PlayState* play, Player* link)
{
    Vec3f* pos;
    Vec3f to;
    f32 d;
    f32 k;

    Foes_Sync(play, link, &sFoe.floppers, 2, 1.6f);
    if (sFoe.flat)
    {
        sFoe.flat--;
        Brawl_Stop(play, Wild_Input(play));
        LINK_SPEED(link) = 0.f;
        if (!sFoe.flat)
            PlaySound(SFX_POP);
    }
    if (!gChaosState.ctrl)
        return;
    EACH_FOE(f, &sFoe.floppers)
    {
        pos = Foe_Pos(f);
        d = Pack_DistXZ(pos, &link->actor.world.pos);
        if (f->state)
        {
            Foe_Hold(f);
            if (f->time)
                f->time--;
        }
        switch (f->state)
        {
        case 0:
            if (!f->actor)
                Imp_Update(play, link, &f->imp, 2.5f);
            if (f->wait || d > 420.f || Foe_Busy(&sFoe.floppers, f) || (!f->actor && f->imp.hurt))
                break;
            Foe_Take(f);
            f->state = FLOP_CROUCH;
            f->time = 9;
            f->from = *pos;
            Foe_Turn(f, Wild_Yaw(pos, &link->actor.world.pos), 0x7fff);
            break;
        case FLOP_CROUCH:
            if (f->actor)
                f->actor->scale.y = f->scale.y * (0.6f + 0.04f * f->time);
            if (f->time)
                break;
            if (f->actor)
                f->actor->scale = f->scale;
            f->state = FLOP_RISE;
            f->time = 16;
            Zany_SoundAt(play, pos, NA_SE_PL_SKIP);
            Zany_SoundAt(play, pos, SFX_ZOOM);
            Pack_Burst(pos, PART_SMOKE, 6, 4.f, 0xd8c8a0c0);
            break;
        case FLOP_RISE:
        case FLOP_HANG:
            /* Over him, where he is going */
            to = Pack_Ahead(&link->actor.world.pos, LINK_YAW(link), LINK_SPEED(link) * 5.f, 0.f);
            k = f->state == FLOP_RISE ? 0.16f : 0.1f;
            pos->x += Wild_Clamp((to.x - pos->x) * k, -22.f, 22.f);
            pos->z += Wild_Clamp((to.z - pos->z) * k, -22.f, 22.f);
            pos->y += (link->actor.world.pos.y + FLOP_UP - pos->y) * 0.22f;
            f->spin = f->state == FLOP_RISE ? (s16)(0x4000 * (1.f - f->time / 16.f)) : 0x4000;
            if (f->time)
                break;
            f->time = f->state == FLOP_RISE ? 9 : 40;
            f->state++;
            if (f->state == FLOP_FALL)
            {
                f->to = *pos;
                f->turn = 10;
                Zany_SoundAt(play, &link->actor.world.pos, NA_SE_EV_PASS_AIR);
            }
            break;
        case FLOP_FALL:
            f->turn += 5;
            pos->y -= f->turn;
            to = *pos;
            k = Pack_FloorAt(play, &to, f->turn + 60.f);
            if (pos->y <= k + 4.f)
            {
                pos->y = k;
                Foe_FlopLand(play, link, f);
            }
            else if (!f->time)
            {
                /* Nothing under it: home */
                *pos = f->from;
                Foe_FlopLand(play, link, f);
            }
            break;
        case FLOP_LIE:
            f->spin = f->time < 8 ? (s16)(f->time * 0x800) : 0x4000;
            if (f->time)
                break;
            Foe_Up(f);
            f->state = 0;
            f->wait = 3 * FPS + Pack_Rand(3 * FPS);
            continue;
        }
        if (f->state >= FLOP_RISE && f->actor)
            f->actor->shape.rot.x = (s16)(f->rot.x + f->spin);
    }
}

/* A ring of light on the ground */
static void Foe_Ring(const Vec3f* at, f32 r, f32 wide, u32 rgba)
{
    Vec3f p[17];

    for (int i = 0; i < 17; ++i)
        p[i] = Pack_Ahead(at, (s16)(i * 0x1000), r, 2.f);
    K3_Glow(1);
    K3_Ribbon(p, 17, wide, wide, rgba);
    K3_Glow(0);
}

/* On the ground under whoever is up there: a shadow that grows, and a ring closing in */
static void Foe_DrawFlopShadows(PlayState* play, Player* link)
{
    Vec3f at;
    f32 k;

    EACH_FOE(f, &sFoe.floppers)
    {
        if (f->state < FLOP_RISE || f->state > FLOP_FALL)
            continue;
        at = *Foe_Pos(f);
        at.y = link->actor.world.pos.y;
        at.y = Pack_FloorAt(play, &at, 60.f);
        if (at.y < link->actor.world.pos.y - 200.f)
            continue;
        k = Wild_Clamp(1.f - (Foe_Pos(f)->y - at.y) / (FLOP_UP + 40.f), 0.1f, 1.f);
        K3_Shadow(&at, 60.f + 100.f * k, (u8)(0x80 + 0x78 * k));
        Foe_Ring(&at, 150.f - 96.f * k, 5.f, f->state == FLOP_FALL ? 0xff4020e0 : 0xffd040b0);
    }
}

/*
 * Bad Breath
 */
static Vec3f Foe_Mouth(LoonyFoe* f)
{
    return Pack_Ahead(Foe_Pos(f), *Foe_Yaw(f), CLOUD_FAR, Foe_Mid(f) + 6.f);
}

static void Foe_Breath(PlayState* play, Player* link)
{
    Input* input;
    Vec3f at;
    Vec3f waist;
    f32 amount;
    int in;

    Foes_Sync(play, link, &sFoe.breathers, 2, 1.5f);
    in = 0;
    waist = link->bodyPartsPos[BP_WAIST];
    EACH_FOE(f, &sFoe.breathers)
    {
        if (!f->actor)
            Imp_Update(play, link, &f->imp, 2.8f);
        at = Foe_Mouth(f);
        if ((sFoe.frames + f->n) % 5 == 0 && Pack_DistXZ(&at, &link->actor.world.pos) < 500.f)
            Pack_Burst(&at, PART_SMOKE, 1, 2.f, 0x80b83090);
        if (Pack_Dist(&at, &waist) < CLOUD_R)
            in = 1;
    }
    if (!gChaosState.ctrl)
        return;
    if (in)
    {
        if (!sFoe.sick)
        {
            Pack_Note(play, "Bleurgh!", 0xa0e040ff);
            Pack_Voice(link, VOICE_GROAN);
            sFoe.sickFor = 0;
        }
        sFoe.sick = FPS;
        if (++sFoe.sickFor >= 3 * FPS)
        {
            sFoe.sickFor = FPS;
            Pack_Hurt(play, link, QUARTER_HEART, 0);
        }
    }
    else if (sFoe.sick)
        sFoe.sick--;
    if (!sFoe.sick)
        return;
    /* The wrong way, and not even straight */
    input = Wild_Input(play);
    amount = Brawl_StickAmount(input);
    if (amount > 8.f && Pack_Free(link))
        Brawl_StickWorld(play, input, (s16)(Brawl_StickYaw(play, input) + 0x8000 + Math_SinS((s16)(sFoe.frames * 0x700)) * 0x2400), amount * 0.62f);
    Pack_Release(input, A_BUTTON);
    if (sFoe.frames % 26 == 0)
    {
        Pack_Voice(link, VOICE_SNEEZE);
        Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_BUBBLE, 3, 2.f, 0xa0e040ff);
    }
    Pack_Sign(NULL, SIGN_LIGHT, 32.f, 0, 0x60a01060, 0x90d03070);
}

static void Foe_DrawBreath(PlayState* play)
{
    Vec3f at;
    Vec3f p;
    s16 a;

    EACH_FOE(f, &sFoe.breathers)
    {
        at = Foe_Mouth(f);
        if (Pack_DistXZ(&at, &GET_PLAYER(play)->actor.world.pos) > 700.f)
            continue;
        for (int i = 0; i < 5; ++i)
        {
            a = (s16)(i * 0x3333 + sFoe.frames * (0x100 + i * 0x30));
            p = Pack_Ahead(&at, a, 15.f + 5.f * Math_SinS((s16)(sFoe.frames * 0x180 + i * 0x2000)), 9.f * Math_SinS((s16)(a * 2)));
            K3_Halo(&p, 74.f + 14.f * Math_SinS((s16)(sFoe.frames * 0x260 + i * 0x4000)), i & 1 ? 0x70a02098 : 0xa8c83088);
        }
    }
}

/*
 * Rocket Packs. The way it flies is up its own body: `spin` from straight up
 */
static void Foe_Boom(PlayState* play, LoonyFoe* f)
{
    Vec3f* pos;
    f32 y;

    pos = Foe_Pos(f);
    y = Pack_FloorAt(play, pos, 80.f);
    if (y < pos->y - 400.f || y > pos->y + 90.f)
        *pos = f->from;
    else
        pos->y = y;
    Foe_Up(f);
    f->state = 0;
    f->wait = 5 * FPS + Pack_Rand(3 * FPS);
    Pack_Explode(play, pos);
    if (f->actor || !f->on)
        return;
    Imp_Out(&f->imp);
    f->on = 0;
}

static void Foe_Rocket(PlayState* play, Player* link)
{
    Vec3f* pos;
    Vec3f next;
    Vec3f back;
    f32 speed;
    f32 floor;
    f32 s;

    Foes_Sync(play, link, &sFoe.rockets, 2, 1.4f);
    if (!gChaosState.ctrl)
        return;
    EACH_FOE(f, &sFoe.rockets)
    {
        pos = Foe_Pos(f);
        if (!f->state)
        {
            if (!f->actor)
                Imp_Update(play, link, &f->imp, 3.f);
            if (f->wait || Pack_DistXZ(pos, &link->actor.world.pos) > 600.f || Foe_Busy(&sFoe.rockets, f))
                continue;
            f->state = ROCKET_LIT;
            f->time = FPS;
            f->from = *pos;
            Foe_Take(f);
            Zany_SoundAt(play, pos, SFX_IGNITE);
            continue;
        }
        Foe_Hold(f);
        if (f->time)
            f->time--;
        back = Pack_Ahead(pos, *Foe_Yaw(f), -10.f, 6.f);
        if (f->state == ROCKET_LIT)
        {
            Pack_Burst(&back, PART_SMOKE, 1, 3.f, 0xc0c0c0c0);
            if (f->actor)
                f->actor->shape.rot.z = (s16)(f->rot.z + (f->time & 1 ? 0x300 : -0x300));
            if (f->time)
                continue;
            f->state = ROCKET_FLY;
            f->time = 3 * FPS + Pack_Rand(2 * FPS);
            f->spin = 0;
            f->turn = Pack_Rand(2) ? 0x700 : -0x700;
            f->n = 4;
            if (f->actor)
                f->actor->shape.rot.z = f->rot.z;
            Zany_SoundAt(play, pos, NA_SE_IT_BOMB_EXPLOSION);
            continue;
        }
        if (f->state == ROCKET_FLY)
        {
            /* Up, over, around and through: nobody steers */
            if (sFoe.frames % 11 == 0)
                f->turn = (s16)(Pack_Rand(0x1200) - 0x900);
            f->spin += f->turn;
            *Foe_Yaw(f) += (s16)(Math_SinS((s16)(sFoe.frames * 0x500)) * 0x600);
            if (f->n < 15)
                f->n++;
            if (Pack_DistXZ(pos, &link->actor.world.pos) > 380.f)
            {
                Foe_Turn(f, Wild_Yaw(pos, &link->actor.world.pos), 0x1800);
                Math_ScaledStepToS(&f->spin, 0x3000, 0x1000);
            }
            if (!f->time)
            {
                f->state = ROCKET_DIVE;
                f->time = 3 * FPS;
            }
        }
        else
        {
            /* Down, somewhere near him */
            Foe_Turn(f, Wild_Yaw(pos, &link->actor.world.pos), 0x700);
            Math_ScaledStepToS(&f->spin, 0x5c00, 0xa00);
        }
        speed = f->n;
        s = Math_SinS(f->spin) * speed;
        next = Pack_Ahead(pos, *Foe_Yaw(f), s, Math_CosS(f->spin) * speed);
        if (Pack_Blocked(play, pos, &next))
        {
            *Foe_Yaw(f) += 0x7000;
            next = *pos;
            next.y += 4.f;
            Zany_SoundAt(play, pos, SFX_THUD);
        }
        *pos = next;
        floor = Pack_FloorAt(play, pos, 60.f);
        if (pos->y > link->actor.world.pos.y + 260.f)
            Math_ScaledStepToS(&f->spin, 0x5000, 0x1400);
        if (pos->y < floor + 12.f)
        {
            if (f->state == ROCKET_DIVE || Foe_Mid(f) + pos->y < floor)
            {
                Foe_Boom(play, f);
                continue;
            }
            pos->y = floor + 12.f;
            f->spin = 0x1000;
        }
        if (!f->time && f->state == ROCKET_DIVE)
        {
            Foe_Boom(play, f);
            continue;
        }
        if (f->actor)
            f->actor->shape.rot.x = (s16)(f->rot.x + f->spin);
        Pack_Burst(&back, PART_SMOKE, 1, 1.5f, 0xe0d8d0d0);
        if (sFoe.frames % 2 == 0)
            Pack_Burst(&back, PART_FLAME, 1, 1.f, 0xffa030ff);
        if (sFoe.frames % 6 == 0)
            Zany_SoundAt(play, pos, SFX_FUSE);
    }
}

static void Foe_DrawRockets(PlayState* play)
{
    MtxF f1;
    Vec3f nozzle;
    f32 k;
    f32 r;

    K3_Begin(play, 0);
    EACH_FOE(f, &sFoe.rockets)
    {
        if (!f->actor)
            Foe_DrawImp(play, f, f->state >= ROCKET_FLY ? f->spin : 0, f->state >= ROCKET_FLY ? -0x7000 : 0, f->state >= ROCKET_FLY ? -0x7000 : 0, f->state < ROCKET_FLY);
        if (f->wait > FPS || Pack_DistXZ(Foe_Pos(f), &GET_PLAYER(play)->actor.world.pos) > 700.f)
            continue;
        k = Wild_Clamp(Foe_Mid(f) / 17.f, 0.8f, 2.2f);
        r = f->actor ? 12.f * k : 9.f * k;
        K3_Frame(&f1, Foe_Pos(f), f->state >= ROCKET_FLY ? f->spin : 0, *Foe_Yaw(f), 0, k);
        K3_ModelR(K3M_ROCKET_PACK, &f1, 0.f, Foe_Mid(f) / k, -r / k, 0, 0, 0, 1.f, 1.f, 1.f, 0xe03030ff);
        if (!f->state)
            continue;
        for (int i = -1; i <= 1; i += 2)
            K3_ModelR(K3M_FLAME, &f1, i * 5.f, Foe_Mid(f) / k - 12.f, -r / k - 3.f, -0x4000, 0, 0, 0.6f, 0.6f, (f->state == ROCKET_LIT ? 0.4f : 1.f) + 0.2f * (sFoe.frames & 1), 0xff8020ff);
    }
    K3_Begin(play, 1);
    EACH_FOE(f, &sFoe.rockets)
    {
        if (f->state < ROCKET_FLY)
            continue;
        nozzle = Pack_Ahead(Foe_Pos(f), *Foe_Yaw(f), -12.f, 0.f);
        K3_Halo(&nozzle, 60.f, 0xff903080);
    }
}

/*
 * On the Beat
 */
static void Foe_Beat(PlayState* play, Player* link)
{
    Vec3f to;
    s16 yaw;
    f32 d;
    f32 step;
    int moves;
    int now;

    Foes_Sync(play, link, &sFoe.dancers, 3, 1.4f);
    if (!sFoe.drumOn || Pack_DistXZ(&sFoe.drum, &link->actor.world.pos) > 620.f)
    {
        if (!Pack_Standing(link) || !Zany_SpotSeen(play, 150.f, 240.f, &sFoe.drum))
            return;
        sFoe.drumYaw = Wild_Yaw(&sFoe.drum, &link->actor.world.pos);
        sFoe.drumOn = 1;
        to = sFoe.drum;
        to.y += 30.f;
        Pack_Burst(&to, PART_SMOKE, 12, 5.f, 0xd8c8a0c0);
    }
    now = 0;
    if (gChaosState.ctrl && !sFoe.beat--)
    {
        /* Every fourth one is a little sooner than the last */
        now = 1;
        sFoe.beats++;
        if (sFoe.beats % 3 == 0 && sFoe.beatOf > BEAT_FAST)
            sFoe.beatOf--;
        sFoe.beat = sFoe.beatOf - 1;
        sFoe.sway ^= 1;
        Pack_Tone(SFX_HAMMER, sFoe.beats % 4 == 1 ? -9 : -5);
        Pack_Tone(NA_SE_PL_WALK_CONCRETE, -8);
        Pack_SignAt(&sFoe.drum, SIGN_WAVE, 90.f, 0, 0xffc04000, 0xffc04080);
        Pack_Quake(play, 1, 3);
    }
    Loony_Solid(link, &sFoe.drum, 40.f);
    moves = gChaosState.ctrl && sFoe.beatOf - sFoe.beat <= BEAT_MOVE;
    EACH_FOE(f, &sFoe.dancers)
    {
        d = Pack_DistXZ(Foe_Pos(f), &link->actor.world.pos);
        yaw = Wild_Yaw(Foe_Pos(f), &link->actor.world.pos);
        Foe_Take(f);
        if (now && d > 40.f && d < 700.f && !f->hurt)
        {
            /* All of them, one step, at him */
            step = Wild_Clamp(d - 30.f, 0.f, 36.f);
            if (f->actor)
            {
                Foe_Turn(f, yaw, 0x3000);
                Brawl_Knock(f->actor, yaw, step);
            }
            else
            {
                f->imp.rise = 4.f;
                f->turn = yaw;
                f->n = (u8)step;
            }
        }
        if (f->actor)
        {
            f->actor->shape.rot.z = (s16)(f->rot.z + (sFoe.sway ? 0x480 : -0x480));
            if (!moves)
                Foe_Hold(f);
            continue;
        }
        Imp_Fall(&f->imp);
        if (f->imp.swing || f->imp.hurt || (now && d < IMP_REACH * f->imp.size + 14.f))
        {
            if (now && !f->imp.swing && !f->imp.hurt)
                f->imp.swing = 10;
            Imp_Update(play, link, &f->imp, 0.f);
            continue;
        }
        f->imp.w.speed = 0.f;
        if (f->n)
        {
            Foe_Turn(f, f->turn, 0x3000);
            Zany_Walk(play, &f->imp.w, &link->actor.world.pos, f->n > 9 ? 9.f : f->n, 0x3000);
            f->n = f->n > 9 ? f->n - 9 : 0;
        }
    }
}

static void Foe_DrawBeat(PlayState* play)
{
    MtxF f1;
    Vec3f at;
    f32 k;
    s16 arm;
    s16 other;

    K3_Begin(play, 0);
    EACH_FOE(f, &sFoe.dancers)
    {
        if (!f->actor)
            Foe_DrawImp(play, f, f->imp.swing && f->imp.swing <= 5 ? 0x1000 : 0, sFoe.sway ? -0x7000 : -0x800, f->imp.swing ? (f->imp.swing > 5 ? -0x9000 : -0x2800) : sFoe.sway ? -0x2000 : -0x6000, 1);
    }
    if (!sFoe.drumOn || Pack_Outside(play, &sFoe.drum, 160.f))
        return;
    /* The drum gives under the stick, the drummer goes from one arm to the other */
    k = sFoe.beatOf - sFoe.beat <= 3 ? 0.06f * (3 - (sFoe.beatOf - sFoe.beat)) : 0.f;
    K3_Frame(&f1, &sFoe.drum, 0, sFoe.drumYaw, 0, 1.f);
    K3_ModelR(K3M_WAR_DRUM, &f1, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + k, 1.f - k, 1.f + k, 0);
    at = Pack_Ahead(&sFoe.drum, (s16)(sFoe.drumYaw + 0x8000), 40.f, 0.f);
    K3_Frame(&f1, &at, 0x500, sFoe.drumYaw, (s16)(sFoe.sway ? 0x300 : -0x300), DRUMMER);
    /* Up while he waits, down on the beat */
    arm = sFoe.beatOf - sFoe.beat <= 3 ? -0x3400 : (s16)(-0x3400 - 0x3800 * Wild_Clamp((f32)(sFoe.beatOf - sFoe.beat) / sFoe.beatOf, 0.f, 1.f));
    other = -0x6000;
    Imp_Pose(&f1, 0, sFoe.sway ? arm : other, sFoe.sway ? other : arm, 0xd84838ff, 0);
    for (int i = 0; i < 2; ++i)
    {
        s16 a = (i == 0) == (sFoe.sway != 0) ? arm : other;

        /* In each hand: 10 down its arm */
        K3_ModelR(K3M_DRUM_STICK, &f1, i ? -6.f : 6.f, 18.f - 10.f * Math_CosS(a), -10.f * Math_SinS(a), (s16)(a + 0x4000 + 0x800), 0, 0, 0.6f, 0.6f, 0.6f, 0);
    }
}

/*
 * The hooks
 */
static void Foe_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_WRESTLERS:
        memset(&sFoe.wrestlers, 0, sizeof(sFoe.wrestlers));
        sFoe.grip = NULL;
        sFoe.lying = 0;
        break;
    case CHAOS_GONE_FISHING:
        memset(&sFoe.fishers, 0, sizeof(sFoe.fishers));
        sFoe.hatBy = NULL;
        break;
    case CHAOS_BELLY_FLOPPERS:
        memset(&sFoe.floppers, 0, sizeof(sFoe.floppers));
        sFoe.flat = 0;
        break;
    case CHAOS_BAD_BREATH:
        memset(&sFoe.breathers, 0, sizeof(sFoe.breathers));
        sFoe.sick = 0;
        break;
    case CHAOS_ROCKET_PACKS:
        memset(&sFoe.rockets, 0, sizeof(sFoe.rockets));
        break;
    case CHAOS_ON_THE_BEAT:
        memset(&sFoe.dancers, 0, sizeof(sFoe.dancers));
        sFoe.drumOn = 0;
        sFoe.beats = 0;
        sFoe.beat = sFoe.beatOf = BEAT_SLOW;
        break;
    }
}

static void Foe_End(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_WRESTLERS:
        Foes_Over(play, &sFoe.wrestlers);
        sFoe.grip = NULL;
        sFoe.lying = 0;
        break;
    case CHAOS_GONE_FISHING:
        Foes_Over(play, &sFoe.fishers);
        sFoe.hatBy = NULL;
        break;
    case CHAOS_BELLY_FLOPPERS:
        Foes_Over(play, &sFoe.floppers);
        sFoe.flat = 0;
        break;
    case CHAOS_BAD_BREATH:
        Foes_Over(play, &sFoe.breathers);
        sFoe.sick = 0;
        break;
    case CHAOS_ROCKET_PACKS:
        Foes_Over(play, &sFoe.rockets);
        break;
    case CHAOS_ON_THE_BEAT:
        Foes_Over(play, &sFoe.dancers);
        sFoe.drumOn = 0;
        break;
    }
}

static void Foe_NewScene(void)
{
    LoonyFoes* const kLists[] = { &sFoe.wrestlers, &sFoe.fishers, &sFoe.floppers, &sFoe.breathers, &sFoe.rockets, &sFoe.dancers };

    for (int i = 0; i < (int)ARRAY_COUNT(kLists); ++i)
        memset(kLists[i], 0, sizeof(LoonyFoes));
    sFoe.grip = sFoe.hatBy = NULL;
    sFoe.lying = sFoe.flat = sFoe.sick = sFoe.drumOn = 0;
}

static void Foe_Update(PlayState* play, Player* link)
{
    sFoe.frames++;
    if (Foe_On(CHAOS_WRESTLERS))
        Foe_Wrestle(play, link);
    if (Foe_On(CHAOS_GONE_FISHING))
        Foe_Fish(play, link);
    if (Foe_On(CHAOS_BELLY_FLOPPERS))
        Foe_Flop(play, link);
    if (Foe_On(CHAOS_BAD_BREATH))
        Foe_Breath(play, link);
    if (Foe_On(CHAOS_ROCKET_PACKS))
        Foe_Rocket(play, link);
    if (Foe_On(CHAOS_ON_THE_BEAT))
        Foe_Beat(play, link);
}

static void Foe_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    if (sFoe.grip && sFoe.grip->state != WRESTLE_LIFT)
        Loony_Lay(600.f, 2200.f, -0x4000);
    else if (sFoe.grip)
        Loony_Lay(600.f, 2200.f, (s16)(-0x4000 * (1.f - (f32)sFoe.grip->time / LIFT_FRAMES)));
    else if (sFoe.lying)
        Loony_Lay(520.f, 2400.f, -0x4000);
    if (sFoe.flat)
    {
        /* A pancake, and up again with a wobble */
        k = sFoe.flat > 8 ? 0.12f : 1.f - 0.1f * sFoe.flat;
        Matrix_Scale(1.f + (1.f - k) * 0.35f, k, 1.f + (1.f - k) * 0.35f, MTXMODE_APPLY);
    }
}

static void Foe_Limb(PlayState* play, int limb, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    s16 wave;
    int side;

    side = Loony_Side(limb);
    wave = (s16)(Math_SinS((s16)(sFoe.frames * 0x1100 + side * 0x3000)) * 0xa00);
    if (sFoe.grip || sFoe.lying)
    {
        if (sFoe.lying)
            wave = 0;
        if (limb == LIMB_L_THIGH || limb == LIMB_R_THIGH)
            Loony_Rot(rot, 0, side * 0x800, (s16)(-0x1400 * side - 0x800 + wave));
        else if (limb == LIMB_L_SHIN || limb == LIMB_R_SHIN)
            Loony_Rot(rot, 0, 0, 0x2000);
        else if (limb == LIMB_L_SHOULDER || limb == LIMB_R_SHOULDER)
            Loony_Rot(rot, 0, -side * 0x1800, (s16)(0x2800 + side * 0x1000 + wave));
    }
    if (sFoe.sick && Foe_On(CHAOS_BAD_BREATH))
    {
        /* Bent over, coughing his lungs out */
        if (limb == LIMB_UPPER)
            rot->y -= (s16)(0x1000 + fabsf(Math_SinS((s16)(sFoe.frames * 0x900))) * 0x900);
        else if (limb == LIMB_HEAD)
            rot->z += (s16)(0xc00 + Math_SinS((s16)(sFoe.frames * 0x1200)) * 0x600);
        else if (limb == LIMB_L_SHOULDER)
            Loony_Rot(rot, 0, 0x1400, 0x4c00);
        else if (limb == LIMB_L_FOREARM)
            Loony_Rot(rot, 0, 0x1800, -0x3800);
    }
    if (sFoe.hatBy && limb == LIMB_HAT)
        *dList = NULL;
    if (sFoe.hatBy && limb == LIMB_HEAD)
        sFoe.headSet = Pack_HeadFrame(GET_PLAYER(play), &sFoe.head, pos, rot);
}

static void Foe_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Foe_On(CHAOS_WRESTLERS))
    {
        K3_Begin(play, 0);
        EACH_FOE(f, &sFoe.wrestlers)
        {
            /* Arms wide, up with him, or flexing */
            if (!f->state)
                Foe_DrawImp(play, f, 0, -0x4000, -0x4000, 0);
            else if (f->state == WRESTLE_POSE)
                Foe_DrawImp(play, f, 0, f->time & 8 ? -0x7800 : -0x5000, f->time & 8 ? -0x5000 : -0x7800, 0);
            else
                Foe_DrawImp(play, f, 0, -0x7c00, -0x7c00, 0);
        }
        K3_Begin(play, 1);
        EACH_FOE(f, &sFoe.wrestlers)
            Foe_DrawFlashes(play, f);
    }
    if (Foe_On(CHAOS_GONE_FISHING))
        Foe_DrawFishers(play);
    if (sFoe.hatBy && sFoe.headSet && !(link->stateFlags1 & P1_FIRST_PERSON))
    {
        K3_Begin(play, 0);
        Loony_Hair(&sFoe.head);
    }
    sFoe.headSet = 0;
    if (Foe_On(CHAOS_BELLY_FLOPPERS))
    {
        K3_Begin(play, 0);
        EACH_FOE(f, &sFoe.floppers)
        {
            if (f->state >= FLOP_RISE)
                Foe_DrawImp(play, f, f->spin, -0x6c00, -0x6c00, 0);
            else
                Foe_DrawImp(play, f, 0, 0, 0, 1);
        }
        K3_Begin(play, 1);
        Foe_DrawFlopShadows(play, link);
    }
    if (Foe_On(CHAOS_ON_THE_BEAT))
        Foe_DrawBeat(play);
    if (Foe_On(CHAOS_ROCKET_PACKS))
        Foe_DrawRockets(play);
    if (Foe_On(CHAOS_BAD_BREATH))
    {
        K3_Begin(play, 0);
        EACH_FOE(f, &sFoe.breathers)
            Foe_DrawImp(play, f, 0, 0, 0, 1);
        K3_Begin(play, 1);
        Foe_DrawBreath(play);
    }
}

const ChaosPart kLoonyFoes = {
    .start      = Foe_Start,
    .end        = Foe_End,
    .update     = Foe_Update,
    .newScene   = Foe_NewScene,
    .linkMatrix = Foe_LinkMatrix,
    .limb       = Foe_Limb,
    .drawWorld  = Foe_DrawWorld,
};
