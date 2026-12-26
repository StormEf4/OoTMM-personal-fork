/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * what becomes of Link's body. Accordion Link, Wrong-Way Joints, Puddle
 * Link, Hot Pants, Long Nose, Spare Parts, Two-Headed Link, He's a Phantom,
 * Old Man Link and Baby Link.
 *
 * His limbs are changed in the module's limb hook, as in
 * Custom_Chaos_BrawlBody/body.c; what grows on them is drawn right after him,
 * in the frames kept from that hook.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"

#define MELT_AFTER      14              /* Puddle Link: frames of standing still before he melts, */
#define MELT_FRAMES     16              /* and how long that takes */
#define FLESH_ARMS      4               /* Hot Pants: the arms of flesh that grope around him */
#define FLESH_BEADS     6
#define NOSE_MAX        110.f           /* Long Nose: how far it sticks out */
#define SWAP_EVERY      (4 * FPS)       /* Spare Parts */
#define SECOND_OWN      (5 * FPS)       /* Two-Headed Link: Link's turn, */
#define SECOND_TURN     (2 * FPS + 8)   /* and the other one's */
#define CRY_FRAMES      (3 * FPS)       /* Baby Link */
#if defined(GAME_OOT)
# define ANKLE          (gSave.age == AGE_ADULT ? 5.f : 3.f)    /* How high his feet's joints are when he stands */
# define BABY_SIZE      (gSave.age == AGE_ADULT ? 1.5f : 1.f)
# define BABY_KNEES     105.f           /* His knees on the ground */
#else
# define ANKLE          3.f
# define BABY_SIZE      1.f
# define BABY_KNEES     220.f
#endif
#define BACK_FRAMES     (FPS + 6)       /* Old Man Link */
#define SFX_SQUEEZE     NA_SE_EN_AWA_BOUND

/* The limbs that Spare Parts swaps: those at the ends */
#define SPARES          5
static const u8 kSpares[SPARES] = { LIMB_HEAD, LIMB_L_HAND, LIMB_R_HAND, LIMB_L_FOOT, LIMB_R_FOOT };

static struct
{
    WildLimbs   limbs;
    u16         frames;
    /* His head's frame, as last drawn */
    MtxF        head;
    u8          headSet;
    /* Wrong-Way Joints */
    f32         sink;           /* How much shorter his legs are that way */
    /* Puddle Link */
    u8          still;
    u8          melt;           /* 0 to MELT_FRAMES */
    /* Hot Pants */
    MtxF        chest;
    u8          chestSet;
    /* Long Nose */
    f32         nose;
    u8          poke;
    /* Spare Parts: whose place each one is in, and where the places were */
    u8          place[SPARES];
    u16         swapLeft;
    MtxF        places[SPARES];
    Vec3f       placesAt;       /* Where Link was then */
    u8          placesSet;
    /* Two-Headed Link */
    u16         secondLeft;
    u8          second;         /* It has the legs now */
    s16         secondYaw;
    /* He's a Phantom */
    Vec3f       ghost;
    Vec3f       ghostStart;
    u8          ghostOn;
    WildSwaps   swaps;
    /* Old Man Link */
    u8          back;           /* Frames his back is out */
    u8          swings;         /* Frames in which one more swing is too fast */
    /* Baby Link */
    u8          cry;
}
sBody;

static int Body_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Accordion Link: squashed, opening and closing with his steps
 */
static f32 Body_Squeeze(Player* link)
{
    f32 k;

    k = Math_SinS((s16)(sBody.frames * (LINK_SPEED(link) > 1.f ? 0x1800 : 0x500)));
    return 0.5f + 0.13f * k;
}

static void Body_Accordion(PlayState* play, Player* link)
{
    if (!gChaosState.ctrl || LINK_SPEED(link) < 1.f)
        return;
    /* He waddles: out and in, a wheeze each way */
    if (sBody.frames % 11 == 0)
        PlaySound((sBody.frames / 11) & 1 ? NA_SE_EV_FROG_CRY_0 : NA_SE_EV_FROG_CRY_1);
    if (sBody.frames % 22 < 9 && LINK_SPEED(link) > 3.f)
        LINK_SPEED(link) = 3.f;
}

/* The bellows, from his hips to his neck */
static void Body_DrawAccordion(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hips;
    f32 h;

    hips = link->bodyPartsPos[BP_WAIST];
    h = link->bodyPartsPos[BP_HEAD].y - hips.y + 1.f;
    if (h < 4.f)
        h = 4.f;
    hips.y -= 3.f;
    K3_Frame(&f, &hips, 0, link->actor.shape.rot.y, (s16)(Math_SinS((s16)(sBody.frames * 0xc00)) * 0x500), 1.f);
    K3_Begin(play, 0);
    K3_ModelR(K3M_BELLOWS, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.15f, h / 10.f, 1.15f, 0);
}

/*
 * Puddle Link
 */
static void Body_Puddle(PlayState* play, Player* link)
{
    Input* input;
    Vec3f pos;
    Vec3f vel = { 0.f, 0.6f, 0.f };
    f32 k;

    input = Wild_Input(play);
    if (gChaosState.ctrl && Pack_Standing(link))
    {
        if (Brawl_StickAmount(input) < 12.f && LINK_SPEED(link) < 0.5f)
        {
            if (sBody.still < MELT_AFTER)
                sBody.still++;
            else if (sBody.melt < MELT_FRAMES)
            {
                PlaySound(SFX_LOOP(NA_SE_EV_WATER_CONVECTION));
                sBody.melt++;
            }
        }
        else
        {
            sBody.still = 0;
            /* Slowly: a puddle only creeps */
            if (sBody.melt && !(sBody.frames & 1) && !--sBody.melt)
                PlaySound(SFX_POP);
            if (sBody.melt && LINK_SPEED(link) > 1.5f)
                LINK_SPEED(link) = 1.5f;
        }
    }
    else if (sBody.melt)
        sBody.melt--;
    if (!sBody.melt)
        return;
    k = (f32)sBody.melt / MELT_FRAMES;
    Pack_Sign(NULL, SIGN_LIQUID, 20.f + 26.f * k, 0, 0x104818ff, 0x58e070c0);
    if (sBody.melt >= MELT_FRAMES / 2)
        Wild_Safe(link);
    if (sBody.melt == MELT_FRAMES && sBody.frames % 9 == 0)
    {
        pos = Wild_Ahead(&link->actor.world.pos, (s16)Pack_Rand(0x10000), Pack_RandF(4.f, 24.f), 2.f);
        Pack_Particle(&pos, &vel, PART_BUBBLE, 12, 0x80ff90d0);
    }
}

/* What is left of him: a green puddle, his hat afloat */
static void Body_DrawPuddle(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f pos;
    f32 k;

    k = (f32)sBody.melt / MELT_FRAMES;
    if (k < 0.4f)
        return;
    pos = link->actor.world.pos;
    K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, 0, k * (1.f + 0.03f * Math_SinS((s16)(sBody.frames * 0x700))));
    K3_Begin(play, 0);
    K3_Model(K3M_PUDDLE, &f, 0x48c060ff);
    pos.y += 3.f + Math_SinS((s16)(sBody.frames * 0x600)) * 1.2f;
    K3_Frame(&f, &pos, (s16)(Math_SinS((s16)(sBody.frames * 0x400)) * 0x600), link->actor.shape.rot.y + sBody.frames * 0x60, 0x300, k);
    K3_Model(K3M_LINK_CAP, &f, 0x2c9040ff);
}

/*
 * Hot Pants: flesh everywhere, over his mouth too
 */
static int Body_IsOcarina(u8 item)
{
#if defined(GAME_OOT)
    return item == ITEM_OOT_OCARINA_FAIRY || item == ITEM_OOT_OCARINA_TIME;
#else
    return item == ITEM_MM_OCARINA_OF_TIME || item == ITEM_MM_OCARINA_FAIRY;
#endif
}

static void Body_Flesh(PlayState* play, Player* link)
{
    static const u16 kButtons[4] = { 0, L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };
    Input* input;
    Vec3f pos;
    Vec3f vel;
    s16 yaw;

    input = Wild_Input(play);
    for (int c = 1; c < 4; ++c)
    {
        if (!Body_IsOcarina(Brawl_CItem(c)) || !(input->cur.button & kButtons[c]))
            continue;
        if ((input->press.button & kButtons[c]) && gChaosState.ctrl)
        {
            Pack_Note(play, "Mmmph!", 0xffb0a0ff);
            PlaySound(SFX_ERROR);
        }
        Brawl_Release(input, kButtons[c]);
    }
    if (!gChaosState.ctrl || !Wild_Visible(link))
        return;
    /* It spurts out of him now and then */
    if (sBody.frames % 34 < 5)
    {
        if (sBody.frames % 34 == 0)
            PlaySound(NA_SE_EN_AWA_BOUND);
        for (int i = 0; i < 3; ++i)
        {
            yaw = (s16)Pack_Rand(0x10000);
            pos = link->bodyPartsPos[1 + Pack_Rand(15)];
            vel.x = Math_SinS(yaw) * Pack_RandF(2.f, 4.f);
            vel.y = Pack_RandF(1.f, 3.5f);
            vel.z = Math_CosS(yaw) * Pack_RandF(2.f, 4.f);
            Pack_Particle(&pos, &vel, PART_BUBBLE, 14, 0xf0a890ff);
        }
    }
}

/* Arms of flesh that grope around, from his back and his sides: each a row
 * of lumps, thinner toward a little hand */
static void Body_DrawFlesh(PlayState* play, Player* link)
{
    static const u8 kFrom[FLESH_ARMS] = { 13, 10, 2, 14 };
    MtxF f;
    Vec3f p;
    Vec3f next;
    s16 yaw;
    s16 pitch;
    f32 step;
    f32 r;
    int phase;

    K3_Begin(play, 0);
    if (sBody.headSet)
        K3_ModelR(K3M_FLESH_GAG, &sBody.head, 0.f, 0.f, 0.f, 0, 0, 0, 1.f + 0.05f * Math_SinS((s16)(sBody.frames * 0xa00)), 1.f, 1.f, 0);
    for (int i = 0; i < FLESH_ARMS; ++i)
    {
        p = link->bodyPartsPos[kFrom[i]];
        phase = sBody.frames * (0x300 + i * 0x60) + i * 0x4000;
        yaw = (s16)(link->actor.shape.rot.y + 0x8000 + (i - 1) * 0x3000 + (int)(Math_SinS((s16)phase) * 0x1800));
        pitch = (s16)(0x1000 + (int)(Math_CosS((s16)(phase * 2)) * 0x1c00));
        step = 5.2f + 1.6f * Math_SinS((s16)(phase * 3));
        for (int n = 0; n < FLESH_BEADS; ++n)
        {
            r = (4.6f - n * 0.55f) * (1.f + 0.14f * Math_SinS((s16)(sBody.frames * 0x1200 + n * 0x2400)));
            next.x = p.x + Math_SinS(yaw) * Math_CosS(pitch) * step;
            next.y = p.y + Math_SinS(pitch) * step;
            next.z = p.z + Math_CosS(yaw) * Math_CosS(pitch) * step;
            K3_Frame(&f, &p, 0, yaw, 0, 1.f);
            K3_PartR(K3_BALL, &f, 0.f, 0.f, 0.f, -pitch, 0, 0, r * 1.7f, r * 1.7f, r * 2.3f, (n & 1) ? 0xe09880ff : 0xf0b098ff);
            p = next;
            yaw += (s16)(Math_SinS((s16)(phase + n * 0x1a00)) * 0x0b00);
            pitch += (s16)(Math_CosS((s16)(phase + n * 0x1500)) * 0x0a00);
        }
        /* A hand at the end: three fingers */
        K3_Frame(&f, &p, -pitch, yaw, 0, 1.f);
        for (int n = -1; n <= 1; ++n)
            K3_PartR(K3_BALL, &f, n * 2.f, 0.f, 1.4f, 0, n * 0x1000, 0, 1.8f, 1.8f, 5.4f, 0xf8c0a8ff);
    }
}

/* Lumps under his skin: each limb pulses on its own */
static f32 Body_Pulse(int limb, int axis)
{
    return 1.08f + 0.26f * Math_SinS((s16)(sBody.frames * (0x380 + limb * 0x30) + limb * 0x2f00 + axis * 0x5500));
}

/*
 * Long Nose
 */
static Vec3f Body_NoseTip(Player* link, f32 d)
{
    return Wild_Ahead(&link->bodyPartsPos[BP_HEAD], link->actor.shape.rot.y, d, 0.f);
}

static void Body_Nose(PlayState* play, Player* link)
{
    CollisionPoly* poly;
    Vec3f from;
    Vec3f tip;
    Vec3f hit;
    s32 bgId;
    f32 d;

    Math_StepToF(&sBody.nose, NOSE_MAX, 0.35f);
    if (sBody.poke)
        sBody.poke--;
    if (!gChaosState.ctrl || !Pack_Free(link))
        return;
    /* Against a wall: he can't come closer than it is long */
    from = link->bodyPartsPos[BP_HEAD];
    tip = Body_NoseTip(link, sBody.nose + 9.f);
    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &tip, &hit, &poly, 1, 0, 0, 1, &bgId))
    {
        d = sBody.nose + 9.f - Wild_DistXZ(&from, &hit);
        Brawl_Push(link, link->actor.shape.rot.y + 0x8000, Wild_Clamp(d * 0.4f, 1.f, 9.f));
        if (LINK_SPEED(link) > 1.f)
        {
            LINK_SPEED(link) = 1.f;
            if (!sBody.poke)
            {
                sBody.poke = 10;
                PlaySound(NA_SE_EV_HUMAN_BOUND);
                Pack_Burst(&hit, PART_STAR, 5, 3.f, 0xffe080ff);
            }
        }
    }
    /* Whoever it reaches */
    if (sBody.poke || sBody.nose < 15.f)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a))
            continue;
        d = Wild_DistXZ(&a->world.pos, &from);
        if (d > sBody.nose + 25.f)
            continue;
        tip = Body_NoseTip(link, d < sBody.nose ? d : sBody.nose);
        if (Wild_DistXZ(&tip, &a->world.pos) > 26.f || fabsf(a->world.pos.y + 15.f - tip.y) > 60.f)
            continue;
        sBody.poke = 12;
        Brawl_HitMark(play, HITMARK_WHITE, &tip);
        PlaySound(SFX_SKIP);
        Wild_Hit(play, a);
        Brawl_Knock(a, link->actor.shape.rot.y, 50.f);
        break;
    }
}

static void Body_DrawNose(PlayState* play)
{
    f32 k;

    /* (100 of the frame's units are one of the world's) */
    k = sBody.nose / 10.f;
    K3_Begin(play, 0);
    K3_ModelR(K3M_NOSE_POLE, &sBody.head, 760.f, -165.f, 0.f, 0, 0, sBody.poke > 6 ? (sBody.poke & 1 ? 0x200 : -0x200) : 0, k, 1.f + k * 0.03f, 1.f + k * 0.03f, 0);
}

/*
 * Spare Parts
 */
static void Body_Spares(PlayState* play, Player* link)
{
    int a;
    int b;
    u8 t;

    if (!gChaosState.ctrl)
        return;
    if (sBody.swapLeft)
    {
        sBody.swapLeft--;
        return;
    }
    sBody.swapLeft = SWAP_EVERY;
    a = Pack_Rand(SPARES);
    b = (a + 1 + Pack_Rand(SPARES - 1)) % SPARES;
    t = sBody.place[a];
    sBody.place[a] = sBody.place[b];
    sBody.place[b] = t;
    if (sBody.placesSet)
    {
        static const u8 kAt[SPARES] = { BP_HEAD, BP_L_HAND, BP_R_HAND, BP_L_FOOT, BP_R_FOOT };

        Pack_Burst(&link->bodyPartsPos[kAt[sBody.place[a]]], PART_SMOKE, 6, 2.f, 0xf0f0e0c0);
        Pack_Burst(&link->bodyPartsPos[kAt[sBody.place[b]]], PART_STAR, 6, 3.f, 0xffe060ff);
    }
    PlaySound(SFX_POP);
    Pack_Voice(link, VOICE_SURPRISE);
}

/* The frame each of them would have, kept for the next picture, and the one
 * of the place it is in now, from the last (Link's own steps since then added) */
static void Body_SpareLimb(Player* link, int limbIndex, Vec3f* pos, Vec3s* rot)
{
    MtxF f;
    int n;

    for (n = 0; n < SPARES && kSpares[n] != limbIndex; ++n)
        ;
    if (n == SPARES)
        return;
    f = sBody.places[sBody.place[n]];
    Matrix_Push();
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Get(&sBody.places[n]);
    Matrix_Pop();
    if (sBody.place[n] == n || !sBody.placesSet)
        return;
    f.xw += link->actor.world.pos.x - sBody.placesAt.x;
    f.yw += link->actor.world.pos.y - sBody.placesAt.y;
    f.zw += link->actor.world.pos.z - sBody.placesAt.z;
    Matrix_Put(&f);
    /* A head keeps its face forward */
    if (limbIndex == LIMB_HEAD)
    {
        f32 s = link->actor.scale.x;

        Matrix_Translate(f.xw, f.yw, f.zw, MTXMODE_NEW);
        Matrix_RotateYS(link->actor.shape.rot.y, MTXMODE_APPLY);
        Matrix_Scale(s, s, s, MTXMODE_APPLY);
        Matrix_RotateZS(0x4000, MTXMODE_APPLY);
        Matrix_RotateXS(0x4000, MTXMODE_APPLY);
    }
    pos->x = pos->y = pos->z = 0.f;
    rot->x = rot->y = rot->z = 0;
}

/*
 * Two-Headed Link
 */
static void Body_Second(PlayState* play, Player* link)
{
    static const char* const kSays[] = { "My turn!", "This way!", "No, left!", "I'm driving!" };
    Vec3f pos;

    if (!gChaosState.ctrl)
        return;
    if (sBody.secondLeft)
        sBody.secondLeft--;
    if (!sBody.secondLeft)
    {
        sBody.second ^= 1;
        sBody.secondLeft = sBody.second ? SECOND_TURN : SECOND_OWN + Pack_Rand(2 * FPS);
        if (sBody.second)
        {
            sBody.secondYaw = link->actor.shape.rot.y + 0x3000 + Pack_Rand(0xa000);
            pos = link->bodyPartsPos[BP_HEAD];
            pos.y += 18.f;
            Pack_FloatText(&pos, kSays[Pack_Rand(ARRAY_COUNT(kSays))], 0xffd060ff, 1);
            Pack_Voice(link, VOICE_SURPRISE);
        }
    }
    if (!sBody.second || !Pack_Free(link))
        return;
    Brawl_StickWorld(play, Wild_Input(play), sBody.secondYaw + (s16)(Math_SinS((s16)(sBody.frames * 0x500)) * 0x1800), 62.f);
    Brawl_Release(Wild_Input(play), Z_TRIG);
}

static s32 Body_SecondLimb(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    if (limb != LIMB_HEAD && limb != LIMB_HAT)
        *dl = NULL;
    else if (limb == LIMB_HEAD)
    {
        /* It looks around, or where it is going */
        rot->x += sBody.second ? 0 : (s16)(Math_SinS((s16)(sBody.frames * 0x2c0)) * 0x1200);
        rot->y += 0x500;
    }
    return 0;
}

static void Body_DrawSecond(PlayState* play, Player* link)
{
    Vec3f pos;

    /* Beside his own: from his right shoulder, leaning out */
    pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y - 0x4000, 9.f, -1.f);
    Wild_DrawLink(play, &pos, link->actor.shape.rot.x, link->actor.shape.rot.y, 0, link->actor.scale.x * 100.f, NULL, 0, NULL, Body_SecondLimb, NULL);
}

/*
 * He's a Phantom: his own movement stands still, and this moves him, through
 * anything
 */
static void Body_GhostRoom(PlayState* play, const Vec3f* from, const Vec3f* to, f32 reach)
{
    TransitionActorEntry* e;
    s16 yaw;
    s16 room;
    f32 z0;
    f32 z1;
    f32 x;

    if (play->roomCtx.status || !play->transiActorCtx.list)
        return;
    for (int i = 0; i < play->transiActorCtx.numActors; ++i)
    {
        e = &play->transiActorCtx.list[i];
#if defined(GAME_OOT)
        yaw = e->rotY;
#else
        yaw = (s16)(((e->rotY >> 7) & 0x1ff) * 0x10000 / 360);
#endif
        z0 = (from->x - e->pos.x) * Math_SinS(yaw) + (from->z - e->pos.z) * Math_CosS(yaw);
        z1 = (to->x - e->pos.x) * Math_SinS(yaw) + (to->z - e->pos.z) * Math_CosS(yaw);
        x = (to->x - e->pos.x) * Math_CosS(yaw) - (to->z - e->pos.z) * Math_SinS(yaw);
        if ((z0 < 0.f) == (z1 < 0.f) || fabsf(x) > reach || fabsf(to->y - e->pos.y) > 250.f)
            continue;
        room = e->sides[z1 < 0.f ? 0 : 1].room;
        if (room >= 0 && room != play->roomCtx.curRoom.num)
        {
            Room_StartRoomTransition(play, &play->roomCtx, room);
            return;
        }
    }
}

static void Body_Ghost(PlayState* play, Player* link)
{
    Input* input;
    Vec3f last;
    Vec3f vel;
    Vec3f pos;
    f32 amount;
    s16 yaw;

    if (!sBody.ghostOn)
    {
        if (!gChaosState.ctrl || !Pack_Free(link))
            return;
        sBody.ghostOn = 1;
        sBody.ghost = sBody.ghostStart = link->actor.world.pos;
        sBody.ghost.y += 10.f;
    }
    if (!gChaosState.ctrl)
    {
        /* A scene change, a text box: he stands where he is */
        sBody.ghostOn = 0;
        return;
    }
    input = Wild_Input(play);
    last = sBody.ghost;
    amount = Brawl_StickAmount(input);
    if (amount > 10.f)
    {
        yaw = Brawl_StickYaw(play, input);
        Math_ScaledStepToS(&link->actor.shape.rot.y, yaw, 0x900);
        Brawl_Turn(link, link->actor.shape.rot.y);
        sBody.ghost.x += Math_SinS(yaw) * amount * 0.13f;
        sBody.ghost.z += Math_CosS(yaw) * amount * 0.13f;
    }
    if (input->cur.button & A_BUTTON)
        sBody.ghost.y += 5.f;
    if (input->cur.button & B_BUTTON)
        sBody.ghost.y -= 5.f;
    Body_GhostRoom(play, &last, &sBody.ghost, 260.f);
    link->actor.freezeTimer = 2;
    link->actor.world.pos = sBody.ghost;
    link->actor.world.pos.y += Math_SinS((s16)(sBody.frames * 0x500)) * 3.f;
    link->actor.prevPos = link->actor.world.pos;
    link->actor.velocity.x = link->actor.velocity.y = link->actor.velocity.z = 0.f;
    LINK_SPEED(link) = 0.f;
    link->fallStartHeight = (s16)link->actor.world.pos.y;
    Wild_Safe(link);
    /* Wisps behind him */
    if (!(sBody.frames & 1))
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-9.f, 9.f);
        pos.y += Pack_RandF(4.f, 40.f);
        pos.z += Pack_RandF(-9.f, 9.f);
        vel.x = (last.x - sBody.ghost.x) * 0.3f;
        vel.y = 0.5f;
        vel.z = (last.z - sBody.ghost.z) * 0.3f;
        Pack_Particle(&pos, &vel, PART_SMOKE, 16, 0xa0e8ff70);
    }
    if (sBody.frames % 45 == 0)
        PlaySound(NA_SE_EN_PO_CRY);
}

static void Body_GhostEnd(PlayState* play)
{
    Player* link;
    f32 floor;

    link = GET_PLAYER(play);
    if (!sBody.ghostOn || !link)
        return;
    sBody.ghostOn = 0;
    link->actor.freezeTimer = 0;
    link->actor.world.pos = sBody.ghost;
    link->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND;
    ChaosBase_SafeFall();
    Pack_Burst(&link->actor.focus.pos, PART_SMOKE, 12, 4.f, 0xc0f0ffc0);
    /* The ground of another room, maybe, or none at all */
    if (Brawl_Blocked(play, &sBody.ghostStart, &sBody.ghost))
        Body_GhostRoom(play, &sBody.ghostStart, &sBody.ghost, 700.f);
    floor = Brawl_FloorAt(play, &sBody.ghost, 30.f);
    if (floor < sBody.ghost.y - 4000.f)
        Brawl_VoidOut(play);
}

static Lights1 sGhostLights = gdSPDefLights1(0x50, 0x90, 0xb0, 0x90, 0xf0, 0xff, 0x28, 0x50, 0x28);

static void Body_GhostDraw(Actor* actor, PlayState* play)
{
    K3_Tint(play, 0x90, 0xe8, 0xff, 1200, &sGhostLights);
    Wild_OwnDraw(&sBody.swaps, actor, play);
    K3_TintEnd(play);
}

/*
 * Old Man Link
 */
static void Body_OldMan(PlayState* play, Player* link)
{
    Input* input;

    input = Wild_Input(play);
    if (sBody.swings)
        sBody.swings--;
    if (sBody.back)
    {
        sBody.back--;
        Brawl_BlockInput(input);
        if (gChaosState.ctrl)
            Brawl_Hold(&link->actor);
        return;
    }
    if (!gChaosState.ctrl)
        return;
    /* A slow shuffle */
    if (Pack_Standing(link) && LINK_SPEED(link) > 2.6f)
        LINK_SPEED(link) = 2.6f;
    if (LINK_SPEED(link) > 1.f && sBody.frames % 14 == 0)
        PlaySound(SFX_SKIP);
    if (sBody.frames % (9 * FPS) == 5 * FPS)
        Pack_Voice(link, VOICE_SNEEZE);
    if (!gPackEv.swung)
        return;
    /* One swing is fine; a second right after it isn't */
    if (!sBody.swings)
    {
        sBody.swings = FPS;
        return;
    }
    sBody.swings = 0;
    sBody.back = BACK_FRAMES;
    Pack_Note(play, "My back!", 0xffa060ff);
    PlaySound(NA_SE_IT_WOODSTICK_BROKEN);
    Pack_Voice(link, VOICE_GROAN);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 3.f, 0xffd040ff);
}

static void Body_DrawOldMan(PlayState* play, Player* link)
{
    MtxF f;
    Vec3f hand;
    f32 floor;

    K3_Begin(play, 0);
    if (sBody.headSet)
        K3_Model(K3M_BEARD, &sBody.head, 0);
    if (link->meleeWeaponState || link->heldActor || !Pack_Free(link))
        return;
    /* His cane, from his right hand to the ground */
    hand = link->bodyPartsPos[BP_R_HAND];
    floor = link->actor.world.pos.y;
    if (hand.y - floor < 6.f)
        return;
    K3_Frame(&f, &hand, (s16)(-0x400), link->actor.shape.rot.y, 0, 1.f);
    K3_ModelR(K3M_CANE, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, (hand.y - floor) / 24.f, 1.f, 0);
}

/*
 * Baby Link
 */
static void Body_Baby(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;
    s16 yaw;

    if (gPackEv.hit && !sBody.cry)
    {
        sBody.cry = CRY_FRAMES;
        Pack_Note(play, "WAAAH!", 0x80c8ffff);
    }
    if (!sBody.cry)
    {
        if (gChaosState.ctrl && Pack_Standing(link) && LINK_SPEED(link) > 3.2f)
            LINK_SPEED(link) = 3.2f;
        return;
    }
    if (!gChaosState.ctrl)
    {
        sBody.cry = 0;
        return;
    }
    sBody.cry--;
    Brawl_BlockInput(Wild_Input(play));
    Wild_Safe(link);
    if (sBody.cry % 16 == 0)
        Pack_Voice(link, (sBody.cry & 16) ? VOICE_DAMAGE : VOICE_FALL);
    /* A fountain from each eye */
    pos = link->bodyPartsPos[BP_HEAD];
    pos.y += 3.f;
    for (int i = -1; i <= 1; i += 2)
    {
        yaw = link->actor.shape.rot.y + i * 0x3000 + (s16)Pack_Rand(0xc00) - 0x600;
        vel.x = Math_SinS(yaw) * 3.4f;
        vel.y = Pack_RandF(4.f, 5.5f);
        vel.z = Math_CosS(yaw) * 3.4f;
        Pack_Particle(&pos, &vel, PART_BUBBLE, 18, 0x90d8ffff);
        vel.y -= 1.2f;
        Pack_Particle(&pos, &vel, PART_BUBBLE, 16, 0x60b8ffe0);
    }
    Pack_Sign(NULL, SIGN_WAVE, 120.f, (s16)(sBody.cry * 0x1000), 0x3080c040, 0x90d8ffa0);
    if (sBody.cry % 6)
        return;
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (Pack_LiveEnemy(a) && Wild_DistXZ(&a->world.pos, &link->actor.world.pos) < 230.f)
            Brawl_Knock(a, Wild_Yaw(&link->actor.world.pos, &a->world.pos), 80.f);
    }
}

/*
 * On all fours, or sitting down to cry. Each limb runs along its x, and turns
 * around its z: legs -0x4000 forward, arms 0x4000 forward (straight down, for
 * a body that lies along the ground), 0 up along his back
 */
static void Body_BabyLimb(int limbIndex, Vec3s* rot)
{
    Player* link;
    s16 step;
    int side;

    link = GET_PLAYER(gPlay);
    if (sBody.cry)
        step = (s16)(Math_SinS((s16)(sBody.cry * 0x2400)) * 0xc00);
    else
        step = LINK_SPEED(link) > 0.5f ? (s16)(Math_SinS((s16)(sBody.frames * 0x1400)) * 0x1000) : 0;
    /* A knee and the hand across from it go together */
    side = limbIndex >= LIMB_L_THIGH && limbIndex <= LIMB_L_FOOT ? 1 : limbIndex >= LIMB_L_SHOULDER && limbIndex <= LIMB_L_HAND ? 1 : -1;
    switch (limbIndex)
    {
    case LIMB_HEAD:
        /* He looks ahead, or up in tears */
        rot->z -= sBody.cry ? 0x0800 : 0x3c00;
        return;
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->y = sBody.cry ? side * 0x600 : 0;
        rot->z = sBody.cry ? -0x4200 : -0x3000 + side * step;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->y = 0;
        rot->z = sBody.cry ? 0x0300 + side * step / 3 : 0x4400;
        break;
    case LIMB_L_FOOT:
    case LIMB_R_FOOT:
        rot->y = 0;
        rot->z = sBody.cry ? -0x3c00 : -0x1000;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* Waving them, if he cries */
        rot->y = -side * (sBody.cry ? 0x1000 : 0x400);
        rot->z = sBody.cry ? 0x3000 + side * step : 0x4400 + side * step;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->y = 0;
        rot->z = sBody.cry ? -0x1000 : 0;
        break;
    case LIMB_L_HAND:
    case LIMB_R_HAND:
        if (sBody.cry)
            return;
        rot->y = 0;
        rot->z = -0x3000;
        break;
    default:
        return;
    }
    rot->x = 0;
}

/* Wrong-Way Joints: down on his feet again, which his knees lift off the ground */
static void Body_Feet(Player* link)
{
    f32 y;

    if (!Pack_Standing(link))
    {
        sBody.sink *= 0.7f;
        return;
    }
    y = link->bodyPartsPos[BP_L_FOOT].y;
    if (link->bodyPartsPos[BP_R_FOOT].y < y)
        y = link->bodyPartsPos[BP_R_FOOT].y;
    sBody.sink = CLAMP(sBody.sink + (y - link->actor.world.pos.y - ANKLE) * 0.5f, 0.f, 18.f);
}

/*
 * The hooks
 */
static void Body_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_PUDDLE_LINK:
        sBody.still = sBody.melt = 0;
        break;
    case CHAOS_HOT_PANTS:
        PlaySound(NA_SE_EN_AWA_BREAK);
        break;
    case CHAOS_LONG_NOSE:
        sBody.nose = 2.f;
        sBody.poke = 0;
        break;
    case CHAOS_SPARE_PARTS:
        for (int i = 0; i < SPARES; ++i)
            sBody.place[i] = i;
        sBody.swapLeft = 0;
        sBody.placesSet = 0;
        break;
    case CHAOS_TWO_HEADED_LINK:
        sBody.second = 0;
        sBody.secondLeft = 2 * FPS;
        break;
    case CHAOS_HES_A_PHANTOM:
        sBody.ghostOn = 0;
        break;
    case CHAOS_OLD_MAN_LINK:
        sBody.back = sBody.swings = 0;
        break;
    case CHAOS_BABY_LINK:
        sBody.cry = 0;
        break;
    }
}

static int Body_CanPick(PlayState* play, int effect)
{
    /* Not while another effect, or the game, has Link in a bigger or smaller body */
    if (effect == CHAOS_HES_A_PHANTOM)
        return Pack_Free(GET_PLAYER(play));
    return 1;
}

static void Body_End(PlayState* play, int effect)
{
    if (effect == CHAOS_HES_A_PHANTOM)
        Body_GhostEnd(play);
}

static void Body_NewScene(void)
{
    sBody.ghostOn = 0;
    sBody.placesSet = 0;
}

static void Body_Update(PlayState* play, Player* link)
{
    sBody.frames++;
    if (Body_On(CHAOS_ACCORDION_LINK))
        Body_Accordion(play, link);
    if (Body_On(CHAOS_PUDDLE_LINK))
        Body_Puddle(play, link);
    if (Body_On(CHAOS_HOT_PANTS))
        Body_Flesh(play, link);
    if (Body_On(CHAOS_LONG_NOSE))
        Body_Nose(play, link);
    if (Body_On(CHAOS_SPARE_PARTS))
        Body_Spares(play, link);
    if (Body_On(CHAOS_TWO_HEADED_LINK))
        Body_Second(play, link);
    if (Body_On(CHAOS_HES_A_PHANTOM))
        Body_Ghost(play, link);
    if (Body_On(CHAOS_OLD_MAN_LINK))
        Body_OldMan(play, link);
    if (Body_On(CHAOS_BABY_LINK))
        Body_Baby(play, link);
    if (Body_On(CHAOS_WRONG_WAY_JOINTS))
        Body_Feet(link);
    else
        sBody.sink = 0.f;
}

static void Body_PreDraw(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link && Body_On(CHAOS_HES_A_PHANTOM) && sBody.ghostOn)
        Wild_Swap(&sBody.swaps, &link->actor, Body_GhostDraw);
}

static void Body_PostDraw(PlayState* play)
{
    Wild_SwapsBack(&sBody.swaps);
}

static int Body_WantsLink(void)
{
    static const u16 kAll[] = { CHAOS_ACCORDION_LINK, CHAOS_WRONG_WAY_JOINTS, CHAOS_PUDDLE_LINK, CHAOS_HOT_PANTS, CHAOS_LONG_NOSE, CHAOS_SPARE_PARTS,
        CHAOS_TWO_HEADED_LINK, CHAOS_HES_A_PHANTOM, CHAOS_OLD_MAN_LINK, CHAOS_BABY_LINK };

    for (int i = 0; i < (int)ARRAY_COUNT(kAll); ++i)
    {
        if (Body_On(kAll[i]))
            return 1;
    }
    return 0;
}

static void Body_LinkMatrix(Actor* link, PlayState* play)
{
    f32 k;

    Wild_LimbsBegin(&sBody.limbs);
    sBody.headSet = 0;
    if (Body_On(CHAOS_ACCORDION_LINK))
    {
        k = Body_Squeeze((Player*)link);
        Matrix_Scale(1.18f, k, 1.18f, MTXMODE_APPLY);
    }
    if (Body_On(CHAOS_WRONG_WAY_JOINTS))
        Matrix_Translate(0.f, sBody.sink * -100.f, 0.f, MTXMODE_APPLY);
    if (Body_On(CHAOS_PUDDLE_LINK) && sBody.melt)
    {
        k = (f32)sBody.melt / MELT_FRAMES;
        Matrix_Scale(1.f + 0.9f * k, 1.f - 0.985f * k, 1.f + 0.9f * k, MTXMODE_APPLY);
    }
    if (Body_On(CHAOS_BABY_LINK))
    {
        /* Down until he sits, or from his feet over onto his hands and knees: as long as his legs are */
        k = BABY_SIZE;
        Matrix_Scale(0.62f / k, 0.62f / k, 0.62f / k, MTXMODE_APPLY);
        if (sBody.cry)
            Matrix_Translate(0.f, -1480.f * k, 0.f, MTXMODE_APPLY);
        else
        {
            Matrix_Translate(0.f, BABY_KNEES * k, -1980.f * k, MTXMODE_APPLY);
            Matrix_RotateXS(0x3200, MTXMODE_APPLY);
        }
    }
    if (sBody.placesSet == 2)
        sBody.placesSet = 1;
}

static void Body_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;
    f32 k;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;
    link = GET_PLAYER(play);
    Wild_LimbEnter(&sBody.limbs, limbIndex);

    if (Body_On(CHAOS_WRONG_WAY_JOINTS))
    {
        switch (limbIndex)
        {
        case LIMB_L_SHIN:
        case LIMB_R_SHIN:
            /* As far as they bend, and a little more, the other way */
            rot->z = -rot->z - (rot->z < 0 ? -0x1400 : 0x1400);
            break;
        case LIMB_L_FOREARM:
        case LIMB_R_FOREARM:
            rot->x = -rot->x;
            rot->y = -rot->y - (rot->y < 0 ? -0x1400 : 0x1400);
            rot->z = -rot->z;
            break;
        case LIMB_L_HAND:
        case LIMB_R_HAND:
            rot->y = -rot->y;
            break;
        }
    }
    if (Body_On(CHAOS_OLD_MAN_LINK))
    {
        if (limbIndex == LIMB_UPPER)
            rot->z += sBody.back ? 0x2c00 : 0x1700;
        else if (limbIndex == LIMB_HEAD)
            rot->z -= 0x1000;
    }
    if (Body_On(CHAOS_BABY_LINK))
        Body_BabyLimb(limbIndex, rot);
    if (Body_On(CHAOS_SPARE_PARTS))
    {
        Body_SpareLimb(link, limbIndex, pos, rot);
        if (limbIndex == LIMB_TORSO)
        {
            sBody.placesAt = link->actor.world.pos;
            sBody.placesSet = 1;
        }
    }
    /* His head's frame, for what is on his face */
    if (limbIndex == LIMB_HEAD)
        sBody.headSet = Pack_HeadFrame(link, &sBody.head, pos, rot);

    if (Body_On(CHAOS_HOT_PANTS) && limbIndex != LIMB_ROOT && limbIndex != LIMB_HAT && limbIndex != LIMB_SHEATH && limbIndex != LIMB_LOWER)
        Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, Body_Pulse(limbIndex, 0), Body_Pulse(limbIndex, 1), Body_Pulse(limbIndex, 2));
    else if (Body_On(CHAOS_ACCORDION_LINK) && (limbIndex == LIMB_HEAD || limbIndex == LIMB_L_FOREARM || limbIndex == LIMB_R_FOREARM))
    {
        /* His head keeps its shape: its bones run up, along x */
        k = 0.85f / Body_Squeeze(link);
        if (limbIndex == LIMB_HEAD)
            Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, k, k, 0.85f);
    }
    else if (Body_On(CHAOS_BABY_LINK) && limbIndex == LIMB_HEAD)
        Wild_LimbScale(&sBody.limbs, limbIndex, pos, rot, 2.1f, 2.1f, 2.1f);
}

static void Body_DrawWorld(PlayState* play)
{
    Player* link;
    MtxF f;

    link = GET_PLAYER(play);
    if (!link || !Wild_Visible(link))
        return;
    if (Body_On(CHAOS_ACCORDION_LINK))
        Body_DrawAccordion(play, link);
    if (Body_On(CHAOS_PUDDLE_LINK) && sBody.melt)
        Body_DrawPuddle(play, link);
    if (Body_On(CHAOS_HOT_PANTS))
        Body_DrawFlesh(play, link);
    if (Body_On(CHAOS_LONG_NOSE) && sBody.headSet)
        Body_DrawNose(play);
    if (Body_On(CHAOS_TWO_HEADED_LINK))
        Body_DrawSecond(play, link);
    if (Body_On(CHAOS_OLD_MAN_LINK))
        Body_DrawOldMan(play, link);
    if (Body_On(CHAOS_BABY_LINK) && sBody.headSet && !sBody.cry)
    {
        f = sBody.head;
        K3_Begin(play, 0);
        K3_ModelR(K3M_PACIFIER, &f, 0.f, 0.f, 0.f, 0, 0, 0, 2.1f, 2.1f, 2.1f, 0);
    }
}

const ChaosPart kWildBody = {
    .canPick    = Body_CanPick,
    .start      = Body_Start,
    .end        = Body_End,
    .update     = Body_Update,
    .newScene   = Body_NewScene,
    .preDraw    = Body_PreDraw,
    .postDraw   = Body_PostDraw,
    .wantsLink  = Body_WantsLink,
    .linkMatrix = Body_LinkMatrix,
    .limb       = Body_Limb,
    .drawWorld  = Body_DrawWorld,
};
