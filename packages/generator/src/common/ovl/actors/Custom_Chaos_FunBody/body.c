/*
 * Fork: Chaos Mode's "Fun" packs (see fun_local.h): Link's body and his
 * own antics.
 *
 * His limbs are changed through the Chaos module's limb hook (FunBody_Limb,
 * right after the game's own changes) and his whole body through the matrix
 * he is drawn with (FunBody_LinkMatrix): only how he is drawn, never where he
 * is or what he hits.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Fun/fun_local.h"
#include <combo/common/animation.h>

#define S(x)            ((s16)(x))

/* Every limb of the T-pose, worked out from Link's skeleton and standing
 * animation (the same in both games and both ages): his arms straight out,
 * his legs straight down. The root keeps its own position */
static const Vec3s kTPose[LIMB_MAX] = {
    { 0, 0, 0 },
    { 0, 0, 0 },                                /* Root */
    { S(0xc000), S(0x02da), S(0xc000) },        /* Waist */
    { 0, 0, 0 },                                /* Lower body */
    { S(0x091c), S(0x0bfe), S(0xeeea) },        /* Right thigh */
    { 0, 0, S(0x2006) },                        /* Right shin */
    { S(0x0843), S(0x075f), S(0xb0bc) },        /* Right foot */
    { S(0xf9a0), S(0xf456), S(0xedd8) },        /* Left thigh */
    { 0, 0, S(0x2087) },                        /* Left shin */
    { S(0xf851), S(0xf9f1), S(0xb1de) },        /* Left foot */
    { S(0x4000), S(0xf709), S(0x4000) },        /* Upper body */
    { S(0xffe8), S(0xfe51), S(0x34dc) },        /* Head */
    { 0, 0, S(0x4dbe) },                        /* Hat */
    { 0, 0, 0 },                                /* Collar */
    { S(0x9b19), S(0xc000), S(0xe03f) },        /* Left shoulder */
    { 0, 0, 0 },                                /* Left forearm */
    { 0, 0, 0 },                                /* Left hand */
    { S(0xc101), S(0x4000), S(0x5d5f) },        /* Right shoulder */
    { 0, 0, 0 },                                /* Right forearm */
    { 0, 0, 0 },                                /* Right hand */
    { S(0xc000), S(0x6a68), S(0xfd26) },        /* Sheath */
    { 0, 0, 0 },                                /* Torso */
};

/* Item-get animations (gameplay_keep), held up as a victory pose */
#if defined(GAME_OOT)
# define ANIM_ITEM_CHILD    ((void*)0x04002780)     /* gPlayerAnim_link_demo_get_itemA */
# define ANIM_ITEM_ADULT    ((void*)0x04002788)     /* gPlayerAnim_link_demo_get_itemB */
#else
# define ANIM_ITEM_HUMAN    ((void*)0x0400d5a8)     /* gPlayerAnim_link_demo_get_itemA */
#endif

/* Ocarina Solo: the song slot its notes are played from, put back after.
 * Slots the player never plays: the Lost Woods memory game's (OoT), the
 * Termina wall's placeholder (MM) */
#if defined(GAME_OOT)
# define SOLO_SLOT      13
# define OCARINA_A(i)   ((i) == ITEM_OCARINA_FAIRY || (i) == ITEM_OCARINA_TIME)
# define C_ITEM(c)      (gSave.info.equips.buttonItems[c])
#else
# define SOLO_SLOT      23
# define OCARINA_A(i)   ((i) == ITEM_MM_OCARINA_OF_TIME || (i) == ITEM_MM_OCARINA_FAIRY)
# define C_ITEM(c)      (gSave.info.itemEquips.buttonItems[0][c])
#endif
#define SOLO_NOTES      19
#define SOLO_ROUNDS     3

extern OcarinaNote sOcarinaSongNotes[][20];

enum
{
    SOLO_WAIT,
    SOLO_TAKE_OUT,
    SOLO_READY,
    SOLO_PLAYING,
    SOLO_PUT_AWAY,
};

enum
{
    VICTORY_WAIT,
    VICTORY_STOP,
    VICTORY_POSE,
};

static struct
{
    /* Pancake Landing */
    u8      squash;
    /* Balloon Link */
    u8      balloon;
    /* Hiccups and Sneezes */
    u16     hiccupWait;
    u16     sneezeWait;
    /* Dizzy Rolls */
    u8      dizzyDelay;
    u8      dizzy;
    /* Drama Queen */
    u8      drama;
    /* Victory Pose */
    u8      victory;
    u8      victoryFrames;
    u16     victoryWait;
    /* Breakdance */
    u8      still;
    u8      dancing;
    s16     spin;
    /* Glitchy Link */
    Vec3s   glitch[LIMB_MAX];
    u8      glitchWait;
    /* Cartoon Ledge */
    u8      ledge;
    u8      ledgeUsed;
    Vec3f   ledgePos;
    /* Bobblehead */
    f32     bob[2];
    f32     bobVel[2];
    s16     lastYaw;
    f32     lastSpeed;
    /* Owl Head and Long Neck */
    s16     owl;
    f32     neck;
    /* Ocarina Solo */
    u8      solo;
    u8      soloFrames;
    u8      soloRounds;
    u8      soloSaved;
    u16     soloWait;
    OcarinaNote soloBackup[20];
}
sBody;

/* No stick and no buttons for Link this frame (but Start) */
static void Body_Hold(PlayState* play)
{
    Input* input;

    input = &play->state.input[0];
    input->rel.stick_x = input->rel.stick_y = 0;
    input->cur.stick_x = input->cur.stick_y = 0;
    input->cur.button &= START_BUTTON;
    input->press.button &= START_BUTTON;
}

static void Body_Press(PlayState* play, u16 button)
{
    Input* input;

    input = &play->state.input[0];
    input->cur.button |= button;
    input->press.button |= button;
}

/*
 * Ocarina Solo
 */
static u16 Body_OcarinaButton(void)
{
    static const u16 kButtons[] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };

    for (int c = 1; c <= 3; ++c)
    {
        if (OCARINA_A(C_ITEM(c)))
            return kButtons[c - 1];
    }
    return 0;
}

static void Body_SoloRestore(void)
{
    if (!sBody.soloSaved)
        return;
    memcpy(sOcarinaSongNotes[SOLO_SLOT], sBody.soloBackup, sizeof(sBody.soloBackup));
    sBody.soloSaved = 0;
}

static void Body_SoloNotes(void)
{
    static const u8 kPitches[] = { 2, 5, 9, 11, 14 };  /* A, C-down, C-right, C-left, C-up */
    OcarinaNote* notes;
    int i;

    if (!sBody.soloSaved)
    {
        memcpy(sBody.soloBackup, sOcarinaSongNotes[SOLO_SLOT], sizeof(sBody.soloBackup));
        sBody.soloSaved = 1;
    }
    notes = sOcarinaSongNotes[SOLO_SLOT];
    for (i = 0; i < SOLO_NOTES; ++i)
    {
        notes[i].pitch = kPitches[Pack_Rand(ARRAY_COUNT(kPitches))];
        notes[i].length = 3 + Pack_Rand(2);
        notes[i].volume = 0x58;
        notes[i].vibrato = 0;
        notes[i].bend = 0;
        notes[i].bFlat4Flag = 0;
    }
    notes[i].pitch = 0xff;
    notes[i].length = 0;
    notes[i].volume = 0;
    notes[i].vibrato = 0;
    notes[i].bend = 0;
    notes[i].bFlat4Flag = 0;
}

static void Body_Solo(PlayState* play, Player* link)
{
    Vec3f pos;
    Vec3f vel;
    u16 button;

    switch (sBody.solo)
    {
    case SOLO_WAIT:
        if (sBody.soloWait)
        {
            sBody.soloWait--;
            break;
        }
        button = Body_OcarinaButton();
        if (!button || !Pack_Standing(link) || link->heldActor || (link->stateFlags1 & P1_Z_TARGET) || Message_GetState(&play->msgCtx))
        {
            sBody.soloWait = FPS / 2;
            break;
        }
        Body_Press(play, button);
        sBody.solo = SOLO_TAKE_OUT;
        sBody.soloFrames = 0;
        break;
    case SOLO_TAKE_OUT:
        if (link->stateFlags2 & P2_OCARINA)
        {
            sBody.solo = SOLO_READY;
            sBody.soloFrames = 0;
            sBody.soloRounds = 0;
        }
        else if (++sBody.soloFrames > 30)
        {
            sBody.solo = SOLO_WAIT;
            sBody.soloWait = 2 * FPS;
        }
        break;
    case SOLO_READY:
        /* The staff is up: a run of random notes, played back by the game */
        if (!(link->stateFlags2 & P2_OCARINA))
        {
            Body_SoloRestore();
            sBody.solo = SOLO_WAIT;
            sBody.soloWait = 6 * FPS;
            break;
        }
        if (++sBody.soloFrames < 8)
            break;
        Body_SoloNotes();
        AudioOcarina_SetPlaybackSong(SOLO_SLOT + 1, 1);
        sBody.solo = SOLO_PLAYING;
        sBody.soloFrames = 0;
        break;
    case SOLO_PLAYING:
        if ((sBody.soloFrames & 1) == 0)
        {
            pos = link->actor.focus.pos;
            pos.y += 10.f;
            vel.x = Pack_RandF(-1.5f, 1.5f);
            vel.y = Pack_RandF(1.f, 2.5f);
            vel.z = Pack_RandF(-1.5f, 1.5f);
            Pack_Particle(&pos, &vel, PART_NOTE, 25, kPackColors[Pack_Rand(7)]);
        }
        if (++sBody.soloFrames < SOLO_NOTES + 6)
            break;
        if (++sBody.soloRounds < SOLO_ROUNDS && (link->stateFlags2 & P2_OCARINA))
        {
            Body_SoloNotes();
            AudioOcarina_SetPlaybackSong(SOLO_SLOT + 1, 1);
            sBody.soloFrames = 0;
            break;
        }
        Body_SoloRestore();
        sBody.solo = SOLO_PUT_AWAY;
        sBody.soloFrames = 0;
        break;
    case SOLO_PUT_AWAY:
        if (!(link->stateFlags2 & P2_OCARINA) || ++sBody.soloFrames > 40)
        {
            sBody.solo = SOLO_WAIT;
            sBody.soloWait = 6 * FPS + Pack_Rand(3 * FPS);
            break;
        }
        if ((sBody.soloFrames % 4) == 1)
            Body_Press(play, B_BUTTON);
        break;
    }
}

/*
 * Victory Pose
 */
static void* Body_VictoryAnim(Player* link)
{
#if defined(GAME_OOT)
    return (gSave.age == AGE_CHILD) ? ANIM_ITEM_CHILD : ANIM_ITEM_ADULT;
#else
    /* Every form has the same limbs: Goron, Zora, Deku and Fierce Deity Link
     * strike the same pose */
    return ANIM_ITEM_HUMAN;
#endif
}

static void Body_VictoryStart(PlayState* play, Player* link)
{
    void* anim;

    anim = Body_VictoryAnim(link);
    if (anim)
    {
#if defined(GAME_OOT)
        LinkAnimation_PlayOnce(play, &link->skelAnime, anim);
#else
        PlayerAnimation_PlayOnce(play, &link->skelAnime, anim);
#endif
    }
    else
        link->actor.velocity.y = 6.f;
    PlaySound(SFX_CHIME);
    Pack_Confetti(&link->actor.focus.pos, 16, 4.f);
}

static void Body_Victory(PlayState* play, Player* link)
{
    SkelAnime* skel;
    void* anim;

    skel = &link->skelAnime;
    switch (sBody.victory)
    {
    case VICTORY_WAIT:
        if (sBody.victoryWait)
        {
            sBody.victoryWait--;
            break;
        }
        if (!Pack_Standing(link) || link->heldActor || (link->stateFlags2 & P2_OCARINA) || Message_GetState(&play->msgCtx))
        {
            sBody.victoryWait = FPS / 2;
            break;
        }
        sBody.victory = VICTORY_STOP;
        sBody.victoryFrames = 0;
        /* Fallthrough */
    case VICTORY_STOP:
        Body_Hold(play);
        if (!Pack_Standing(link) || ++sBody.victoryFrames > 15)
        {
            sBody.victory = VICTORY_WAIT;
            sBody.victoryWait = 2 * FPS;
            break;
        }
        if (LINK_SPEED(link) > 0.5f || LINK_SPEED(link) < -0.5f)
            break;
        Body_VictoryStart(play, link);
        sBody.victory = VICTORY_POSE;
        sBody.victoryFrames = 0;
        break;
    case VICTORY_POSE:
        Body_Hold(play);
        anim = Body_VictoryAnim(link);
        /* Held near its last frame for a while */
        if (anim && skel->animation == anim && skel->curFrame >= skel->endFrame - 3.f)
        {
            skel->curFrame = skel->endFrame - 3.f;
            skel->playSpeed = 0.f;
        }
        if (++sBody.victoryFrames >= 2 * FPS || (anim && skel->animation != anim) || !Pack_Free(link))
        {
            if (anim && skel->animation == anim)
                skel->playSpeed = 1.f;
            sBody.victory = VICTORY_WAIT;
            sBody.victoryWait = 10 * FPS;
        }
        break;
    }
}

/*
 * Every frame
 */
static void Body_Bobble(Player* link)
{
    f32 speed;
    s16 turn;

    speed = LINK_SPEED(link);
    turn = link->actor.shape.rot.y - sBody.lastYaw;
    /* A spring, pushed by his speeding up and his turns */
    sBody.bobVel[0] += (speed - sBody.lastSpeed) * 0.06f - sBody.bob[0] * 0.25f;
    sBody.bobVel[1] += (f32)turn * 0.00008f - sBody.bob[1] * 0.25f;
    if (link->actor.velocity.y < -2.f || gPackEv.landed)
        sBody.bobVel[0] += 0.15f;
    for (int i = 0; i < 2; ++i)
    {
        sBody.bobVel[i] *= 0.85f;
        sBody.bob[i] += sBody.bobVel[i];
        if (sBody.bob[i] > 1.f)
            sBody.bob[i] = 1.f;
        if (sBody.bob[i] < -1.f)
            sBody.bob[i] = -1.f;
    }
    sBody.lastYaw = link->actor.shape.rot.y;
    sBody.lastSpeed = speed;
}

static void Body_Glitch(void)
{
    if (sBody.glitchWait)
    {
        sBody.glitchWait--;
        return;
    }
    sBody.glitchWait = 2;
    for (int i = 0; i < LIMB_MAX; ++i)
        sBody.glitch[i].x = sBody.glitch[i].y = sBody.glitch[i].z = 0;
    for (int i = 0; i < 5; ++i)
    {
        Vec3s* g = &sBody.glitch[2 + Pack_Rand(LIMB_MAX - 2)];
        g->x = (s16)Pack_Rand(0x4000) - 0x2000;
        g->y = (s16)Pack_Rand(0x4000) - 0x2000;
        g->z = (s16)Pack_Rand(0x4000) - 0x2000;
    }
}

static void Body_Sneeze(PlayState* play, Player* link)
{
    Vec3f pos;
    s16 quake;

    if (sBody.sneezeWait)
        sBody.sneezeWait--;
    pos = link->actor.focus.pos;
    pos.y += 15.f;
    if (sBody.sneezeWait == FPS)
        Pack_FloatText(&pos, "Ah...", 0xffffffff, 0);
    else if (sBody.sneezeWait == FPS / 2)
        Pack_FloatText(&pos, "Ah...!", 0xffffffff, 0);
    if (sBody.sneezeWait)
        return;
    if (!Pack_Free(link))
    {
        sBody.sneezeWait = 1;
        return;
    }
    Pack_FloatText(&pos, "CHOO!", 0xffe040ff, 1);
    Pack_Voice(link, VOICE_SNEEZE);
    ChaosLink_Fling(link->actor.shape.rot.y + 0x8000, 9.f, 6);
    quake = Quake_Request(Play_GetCamera(play, CAM_ID_MAIN), QUAKE_TYPE_3);
    Quake_SetSpeed(quake, -32536);
    Quake_SetPerturbations(quake, 3, 0, 0, 0);
    Quake_SetDuration(quake, 6);
    sBody.sneezeWait = 4 * FPS + Pack_Rand(3 * FPS);
}

static void Body_Ledge(PlayState* play, Player* link)
{
    f32 floor;

    if (sBody.ledge)
    {
        /* Hanging in the air: he stays where he left the ground */
        sBody.ledge--;
        Pack_Hold();
        link->actor.world.pos = sBody.ledgePos;
        link->actor.velocity.y = 0.f;
        LINK_SPEED(link) = 0.f;
        link->actor.speed = 0.f;
        link->fallStartHeight = (s16)sBody.ledgePos.y;
        Body_Hold(play);
        if (sBody.ledge == FPS / 2)
            Pack_Voice(link, VOICE_SURPRISE);
        if (!sBody.ledge)
            link->actor.velocity.y = -4.f;
        return;
    }
    if (gPackEv.ground)
    {
        sBody.ledgeUsed = 0;
        return;
    }
    /* Off the ground just now, by walking off (or the game's own hop off a ledge) */
    if (sBody.ledgeUsed || gPackEv.airFrames != 1 || gPackEv.hit || link->meleeWeaponState || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
        return;
    /* Not pulled by the hookshot (its actor is his parent), not launched (a Deku Flower, a Rocket Jump) */
    if (link->actor.parent || link->actor.velocity.y > 8.f)
        return;
    sBody.ledgeUsed = 1;
    floor = Pack_Floor(play, &link->actor.world.pos);
    if (floor > BGCHECK_Y_MIN && link->actor.world.pos.y - floor < 60.f)
        return;
    sBody.ledge = FPS + FPS / 4;
    sBody.ledgePos = link->actor.world.pos;
}

static void Body_Breakdance(PlayState* play, Player* link)
{
    if (sBody.dancing)
    {
        sBody.spin += 0x1800;
        if (Pack_Free(link))
            Body_Hold(play);
        if ((gChaosState.ticks % 10) == 0)
        {
            Vec3f vel = { Pack_RandF(-1.f, 1.f), 2.f, Pack_RandF(-1.f, 1.f) };
            Pack_Particle(&link->actor.world.pos, &vel, PART_NOTE, 25, kPackColors[Pack_Rand(7)]);
        }
        return;
    }
    if (Pack_Standing(link) && LINK_SPEED(link) < 0.5f && LINK_SPEED(link) > -0.5f && !Message_GetState(&play->msgCtx) && !(link->stateFlags2 & P2_OCARINA))
    {
        if (sBody.still < 255)
            sBody.still++;
        if (sBody.still > FPS / 4 && (sBody.still % (FPS / 2)) == 0)
            PlaySound(SFX_CURSOR);
        if (sBody.still >= 2 * FPS)
        {
            sBody.dancing = 1;
            sBody.spin = 0;
            PlaySound(SFX_ITEM);
        }
    }
    else
        sBody.still = 0;
}

static void FunBody_Update(PlayState* play, Player* link)
{
    if (Pack_Running(CHAOS_OCARINA_SOLO) && gChaosState.ctrl)
        Body_Solo(play, link);
    if (!gChaosState.ctrl)
        return;

    if (Pack_Running(CHAOS_BOBBLEHEAD))
        Body_Bobble(link);
    if (Pack_Running(CHAOS_OWL_HEAD))
        sBody.owl += 0x300;
    if (Pack_Running(CHAOS_LONG_NECK) && sBody.neck < 3.5f)
        sBody.neck += 0.08f;
    if (Pack_Running(CHAOS_GLITCHY_LINK))
        Body_Glitch();

    /* Pancake Landing */
    if (Pack_Running(CHAOS_PANCAKE_LANDING))
    {
        if (gPackEv.landed && gPackEv.airFrames >= 6 && Pack_Free(link))
        {
            sBody.squash = FPS + 6;
            PlaySound(SFX_BODY_HIT);
        }
        if (sBody.squash)
        {
            sBody.squash--;
            if (sBody.squash > 6)
                Body_Hold(play);
        }
    }

    /* Balloon Link: up after every jump, then down slowly */
    if (Pack_Running(CHAOS_BALLOON_LINK) && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        if (gPackEv.jumped)
            sBody.balloon = 30;
        if (gPackEv.ground)
            sBody.balloon = 0;
        else
        {
            if (sBody.balloon)
            {
                sBody.balloon--;
                link->actor.velocity.y = 2.5f;
            }
            else if (link->actor.velocity.y < -1.5f)
                link->actor.velocity.y = -1.5f;
            ChaosLink_SafeFall();
        }
    }

    /* Hiccups */
    if (Pack_Running(CHAOS_HICCUPS))
    {
        if (sBody.hiccupWait)
            sBody.hiccupWait--;
        else if (Pack_Standing(link) && !(link->stateFlags2 & P2_OCARINA))
        {
            link->actor.velocity.y = 5.f;
            Pack_Voice(link, VOICE_SURPRISE);
            Pack_FloatText(&link->actor.focus.pos, "*hic*", 0xffffffff, 0);
            sBody.hiccupWait = 3 * FPS + Pack_Rand(2 * FPS);
        }
    }

    if (Pack_Running(CHAOS_SNEEZES))
        Body_Sneeze(play, link);

    /* Dizzy Rolls: after the roll, a second of stumbling about */
    if (Pack_Running(CHAOS_DIZZY_ROLLS))
    {
        if (gPackEv.rolled)
            sBody.dizzyDelay = 8;
        else if (sBody.dizzyDelay && !--sBody.dizzyDelay)
            sBody.dizzy = FPS + FPS / 4;
        if (sBody.dizzy)
        {
            sBody.dizzy--;
            if ((sBody.dizzy % 5) == 4 && Pack_Standing(link))
                ChaosLink_Fling((s16)Rand_Next(), 5.f, 4);
        }
    }

    /* Drama Queen: any hit, and he falls flat and rolls about */
    if (Pack_Running(CHAOS_DRAMA_QUEEN))
    {
        if (gPackEv.hit && !sBody.drama && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
        {
            Pack_Trip(play, link);
            Pack_Voice(link, VOICE_FALL);
            sBody.drama = 2 * FPS;
        }
        if (sBody.drama)
        {
            sBody.drama--;
            if (sBody.drama == FPS)
                Pack_Voice(link, VOICE_GROAN);
            if (sBody.drama > FPS / 2 && Pack_Free(link))
                Body_Hold(play);
        }
    }

    if (Pack_Running(CHAOS_VICTORY_POSE))
        Body_Victory(play, link);
    if (Pack_Running(CHAOS_BREAKDANCE))
        Body_Breakdance(play, link);
    if (Pack_Running(CHAOS_CARTOON_LEDGE))
        Body_Ledge(play, link);
}

/*
 * Drawing
 */
static int FunBody_WantsLink(void)
{
    return Pack_Running(CHAOS_T_POSE) || Pack_Running(CHAOS_TINY_LEGS) || Pack_Running(CHAOS_NOODLE_ARMS)
        || Pack_Running(CHAOS_BOBBLEHEAD) || Pack_Running(CHAOS_OWL_HEAD) || Pack_Running(CHAOS_LONG_NECK)
        || Pack_Running(CHAOS_GLITCHY_LINK) || (Pack_Running(CHAOS_PANCAKE_LANDING) && sBody.squash)
        || Pack_Running(CHAOS_BALLOON_LINK) || (Pack_Running(CHAOS_DRAMA_QUEEN) && sBody.drama)
        || (Pack_Running(CHAOS_BREAKDANCE) && sBody.dancing) || (Pack_Running(CHAOS_DIZZY_ROLLS) && sBody.dizzy);
}

/* Dizzy: stars going around over his head, as in a cartoon */
static void FunBody_DrawWorld(PlayState* play)
{
    Player* link;
    MtxF f;
    Vec3f mid;
    Vec3f pos;
    f32 r;
    f32 k;
    s16 a;

    link = GET_PLAYER(play);
    if (!link || !sBody.dizzy || !Pack_Running(CHAOS_DIZZY_ROLLS) || (link->stateFlags1 & P1_FIRST_PERSON))
        return;
    k = (link->actor.focus.pos.y - link->actor.world.pos.y) * (1.f / 44.f);
    k = k < 0.6f ? 0.6f : k > 2.f ? 2.f : k;
    if (sBody.dizzy < 6)
        k *= sBody.dizzy / 6.f;
    r = 15.f * k;
    mid = link->bodyPartsPos[BP_HEAD];
    mid.y += 11.f * k;
    K3_Begin(play, 0);
    for (int i = 0; i < 5; ++i)
    {
        /* The ring they are on sways */
        a = (s16)(gChaosState.ticks * 0xc00 + i * 0x3333);
        pos.x = mid.x + Math_SinS(a) * r;
        pos.y = mid.y + 3.f * k * Math_SinS((s16)(a - gChaosState.ticks * 0x500));
        pos.z = mid.z + Math_CosS(a) * r;
        K3_Frame(&f, &pos, 0, (s16)(gChaosState.ticks * 0x900 + i * 0x2000), 0, 0.24f * k);
        K3_Model(K3M_WISH_STAR, &f, (i & 1) ? 0xffe860ff : 0xffc828ff);
    }
}

/* The matrix Link is drawn with: his position, rotation and size (model units) */
static void FunBody_LinkMatrix(Actor* link, PlayState* play)
{
    f32 height;
    f32 t;
    f32 y;

    if (Pack_Running(CHAOS_BREAKDANCE) && sBody.dancing)
    {
        /* On his head, spinning, as for Headstand */
        height = (link->focus.pos.y - link->world.pos.y) / (link->scale.y ? link->scale.y : 0.01f);
        if (height < 2000.f || height > 8000.f)
            height = 4500.f;
        Matrix_Translate(0.f, height, 0.f, MTXMODE_APPLY);
        Matrix_RotateZF(M_PI, MTXMODE_APPLY);
        Matrix_RotateYF(sBody.spin * (M_PI / 0x8000), MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_DRAMA_QUEEN) && sBody.drama)
    {
        t = Math_SinS((s16)(sBody.drama * 0x1400)) * 0.5f;
        Matrix_RotateZF(t, MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_PANCAKE_LANDING) && sBody.squash)
    {
        if (sBody.squash > 6)
            y = 0.15f;
        else
            y = 1.f + Math_SinS((s16)((6 - sBody.squash) * 0x2aaa)) * 0.35f;
        Matrix_Scale(1.f + (1.f - y) * 0.45f, y, 1.f + (1.f - y) * 0.45f, MTXMODE_APPLY);
    }
    if (Pack_Running(CHAOS_BALLOON_LINK))
        Matrix_Scale(1.6f, 1.25f, 1.6f, MTXMODE_APPLY);
}

/* A limb changed where it is: everything after it in the matrix (its own
 * limbs too), then nothing more for the game to do */
static void Body_LimbScale(Vec3f* pos, Vec3s* rot, f32 x, f32 y, f32 z)
{
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Scale(x, y, z, MTXMODE_APPLY);
    pos->x = pos->y = pos->z = 0.f;
    rot->x = rot->y = rot->z = 0;
}

/* Noodle Arms: each arm stretched long and thin from the shoulder, floppy;
 * the hand at its end its usual size. In the limbs' own matrices (drawing
 * them with matrices of their own doesn't work: Link's skinned limbs load
 * the game's), so his sword is in his hand, out at the end of the arm */
#define NOODLE_X        1.9f
#define NOODLE_YZ       0.8f

static void Body_NoodleArm(int limbIndex, Vec3f* pos, Vec3s* rot)
{
    int side;
    int part;
    s16 t;

    side = (limbIndex >= LIMB_R_SHOULDER) ? 1 : 0;
    part = limbIndex - (side ? LIMB_R_SHOULDER : LIMB_L_SHOULDER);
    t = (s16)(gChaosState.ticks * 0x900 + side * 0x4000 + part * 0x2000);
    if (part == 0)
    {
        rot->z += (s16)(Math_SinS(t) * 0x1800);
        rot->y += (s16)(Math_CosS(t) * 0x1000);
        Body_LimbScale(pos, rot, NOODLE_X, NOODLE_YZ, NOODLE_YZ);
    }
    else if (part == 1)
        rot->z += (s16)(Math_SinS(t) * 0x2400);
    else
        Body_LimbScale(pos, rot, 1.f / NOODLE_X, 1.f / NOODLE_YZ, 1.f / NOODLE_YZ);
}

static void FunBody_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    f32 s;

    if (limbIndex <= 0 || limbIndex >= LIMB_MAX)
        return;

    if (Pack_Running(CHAOS_T_POSE) && limbIndex != LIMB_ROOT)
        *rot = kTPose[limbIndex];

    if (Pack_Running(CHAOS_GLITCHY_LINK))
    {
        rot->x += sBody.glitch[limbIndex].x;
        rot->y += sBody.glitch[limbIndex].y;
        rot->z += sBody.glitch[limbIndex].z;
    }

    if (Pack_Running(CHAOS_BREAKDANCE) && sBody.dancing && (limbIndex == LIMB_R_THIGH || limbIndex == LIMB_L_THIGH))
        rot->z += (s16)(Math_SinS(sBody.spin + (limbIndex == LIMB_L_THIGH ? 0x8000 : 0)) * 0x2800);

    switch (limbIndex)
    {
    case LIMB_ROOT:
        /* Tiny Legs: lowered so the stubs still reach the ground, waddling */
        if (Pack_Running(CHAOS_TINY_LEGS))
        {
            if (pos->y > 0.f)
                pos->y *= 0.5f;
            rot->z += (s16)(Math_SinS((s16)(gChaosState.ticks * 0x1c00)) * 0x900);
        }
        break;
    case LIMB_R_THIGH:
    case LIMB_L_THIGH:
        if (Pack_Running(CHAOS_TINY_LEGS))
            Body_LimbScale(pos, rot, 0.4f, 0.4f, 0.4f);
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
    case LIMB_L_HAND:
    case LIMB_R_HAND:
        if (Pack_Running(CHAOS_NOODLE_ARMS))
            Body_NoodleArm(limbIndex, pos, rot);
        break;
    case LIMB_HEAD:
        if (Pack_Running(CHAOS_LONG_NECK))
            pos->x *= sBody.neck;
        if (Pack_Running(CHAOS_OWL_HEAD))
            rot->x += sBody.owl;
        if (Pack_Running(CHAOS_BOBBLEHEAD))
        {
            rot->z += (s16)(sBody.bob[0] * 0x2800 + Math_SinS((s16)(gChaosState.ticks * 0x1000)) * 0x300);
            rot->y += (s16)(sBody.bob[1] * 0x2800);
            /* Bigger, around its joint (like Big Head) */
            s = 1.7f;
            Matrix_Scale(s, s, s, MTXMODE_APPLY);
            pos->x /= s;
            pos->y /= s;
            pos->z /= s;
        }
        break;
    }
}

/* Over the picture: Breakdance's warning, Cartoon Ledge's "!" */
static void FunBody_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    f32 x;
    f32 y;
    f32 w;
    char buf[16];
    int left;

    link = GET_PLAYER(play);
    if (!link)
        return;

    if (Pack_Running(CHAOS_BREAKDANCE) && !sBody.dancing && sBody.still > FPS / 4)
    {
        left = (2 * FPS - sBody.still) * 10 / FPS;
        if (left < 0)
            left = 0;
        buf[0] = '0' + left / 10;
        buf[1] = '.';
        buf[2] = '0' + left % 10;
        buf[3] = 0;
        Art_Center(dl, 126, "MOVE!", (sBody.still & 2) ? 0xff5040ff : 0xffffffff, 32.f, ART_TITLE);
        Art_Center(dl, 156, buf, 0xffe040ff, 22.f, ART_TITLE);
        Art_Bar(dl, 110, 180, 210, 187, left / 20.f, 0xff6030ff);
    }

    if (Pack_Running(CHAOS_CARTOON_LEDGE) && sBody.ledge && Pack_Project(play, &link->actor.focus.pos, &x, &y, &w))
        Art_Text(dl, x - Art_TextWidth("!", 36.f) * 0.5f, y - 52, "!", 0xff4030ff, 36.f, ART_TITLE);
}

/*
 * The hooks
 */
static int FunBody_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_OCARINA_SOLO:
        return Body_OcarinaButton() != 0;
    }
    return 1;
}

static void FunBody_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_LONG_NECK:
        sBody.neck = 1.f;
        break;
    case CHAOS_OWL_HEAD:
        sBody.owl = 0;
        break;
    case CHAOS_BOBBLEHEAD:
        sBody.bob[0] = sBody.bob[1] = 0.f;
        sBody.bobVel[0] = sBody.bobVel[1] = 0.f;
        break;
    case CHAOS_PANCAKE_LANDING:
        sBody.squash = 0;
        break;
    case CHAOS_BALLOON_LINK:
        sBody.balloon = 0;
        break;
    case CHAOS_HICCUPS:
        sBody.hiccupWait = 2 * FPS;
        break;
    case CHAOS_SNEEZES:
        sBody.sneezeWait = 3 * FPS;
        break;
    case CHAOS_DIZZY_ROLLS:
        sBody.dizzy = sBody.dizzyDelay = 0;
        break;
    case CHAOS_DRAMA_QUEEN:
        sBody.drama = 0;
        break;
    case CHAOS_VICTORY_POSE:
        sBody.victory = VICTORY_WAIT;
        sBody.victoryWait = 3 * FPS;
        break;
    case CHAOS_BREAKDANCE:
        sBody.still = 0;
        sBody.dancing = 0;
        break;
    case CHAOS_GLITCHY_LINK:
        sBody.glitchWait = 0;
        break;
    case CHAOS_CARTOON_LEDGE:
        sBody.ledge = 0;
        sBody.ledgeUsed = 1;
        break;
    case CHAOS_OCARINA_SOLO:
        sBody.solo = SOLO_WAIT;
        sBody.soloWait = FPS;
        break;
    }
}

static void FunBody_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_VICTORY_POSE:
        if (link && sBody.victory == VICTORY_POSE && link->skelAnime.playSpeed == 0.f)
            link->skelAnime.playSpeed = 1.f;
        sBody.victory = VICTORY_WAIT;
        break;
    case CHAOS_BREAKDANCE:
        sBody.dancing = 0;
        break;
    case CHAOS_CARTOON_LEDGE:
        sBody.ledge = 0;
        break;
    case CHAOS_OCARINA_SOLO:
        Body_SoloRestore();
        sBody.solo = SOLO_WAIT;
        break;
    }
}

static void FunBody_NewScene(void)
{
    Body_SoloRestore();
    sBody.solo = SOLO_WAIT;
    sBody.soloWait = 2 * FPS;
    sBody.victory = VICTORY_WAIT;
    sBody.ledge = 0;
    sBody.ledgeUsed = 1;
    sBody.squash = 0;
    sBody.balloon = 0;
    sBody.drama = 0;
    sBody.dizzy = sBody.dizzyDelay = 0;
    sBody.still = 0;
}

const ChaosPart kFunBody = {
    .canPick    = FunBody_CanPick,
    .start      = FunBody_Start,
    .end        = FunBody_End,
    .update     = FunBody_Update,
    .newScene   = FunBody_NewScene,
    .drawHud    = FunBody_DrawHud,
    .wantsLink  = FunBody_WantsLink,
    .linkMatrix = FunBody_LinkMatrix,
    .limb       = FunBody_Limb,
    .drawWorld  = FunBody_DrawWorld,
};
