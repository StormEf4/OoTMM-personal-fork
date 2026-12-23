/*
 * Fork: Chaos Mode, what the effects build on and what has to watch the game
 * all the time. Everything else an effect does is in its pack, loaded only
 * while it runs (chaos.c, Chaos_PackLoad).
 *
 * - How Link is drawn: while an effect changes his picture, his draw
 *   function is this module's (Base_LinkDraw), which calls the packs that
 *   want him (their linkMatrix, limb and drawWorld hooks) around the game's
 *   own. Invisible Link is done here: it only drops what he drew.
 * - Pushes: every effect's push on Link this frame (Pack_Push) adds up into
 *   one, set on the player's own "pushed" speed (packlib.c); flings (a push
 *   for a few frames: ChaosBase_Fling) are counted down here.
 * - Safe falls (Launch, Skyfall...): no fall damage until he lands.
 * - The white flash over everything (ChaosBase_Flash), and Ocarina of
 *   Time's blur (ChaosBase_DrawUnder).
 * - Rewind and Enemy Heal, which need what the game did over the last few
 *   seconds: where Link stood, and the most health each enemy had. They watch
 *   it all the time (Rewind only when it can be picked), so they are done
 *   here rather than in a pack.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "chaos_lib.h"

#define REWIND_STEPS    20                      /* Positions kept for Rewind... */
#define REWIND_EVERY    (5 * FPS / REWIND_STEPS) /* ...one every this many frames: 5 seconds */
#define MAX_ENEMIES     48

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      max;            /* Enemy Heal: the most health it was seen with */
    u8      seen;
}
BaseEnemy;

static struct
{
    /* Drawing: the game's draw function of Link, while it is replaced */
    ActorDrawFunc linkDraw;

    /* A fling: a push for a few frames */
    s16         flyYaw;
    u8          flyLeft;
    f32         flySpeed;

    /* No fall damage until he lands (2: not off the ground yet) */
    u8          safeFall;
    u8          safeWait;

    /* The white flash */
    u8          flashLeft;
    u8          flashTotal;

    /* Rewind: where Link stood, every quarter second, for 5 seconds */
    Vec3f       rewindPos[REWIND_STEPS];
    s16         rewindYaw[REWIND_STEPS];
    s8          rewindRoom[REWIND_STEPS];
    u8          rewindIndex;
    u8          rewindCount;
    u8          rewindTick;

    /* Enemy Heal */
    BaseEnemy   seen[MAX_ENEMIES];
    u8          seenCount;
}
sBase;

static int Base_Allowed(int effect)
{
    return (gChaosState.config.effects[effect >> 5] >> (effect & 31)) & 1;
}

/*
 * Pushes and falls (ChaosCore: what the packs call)
 */
void ChaosBase_Fling(s16 yaw, f32 speed, u8 frames)
{
    sBase.flyYaw = yaw;
    sBase.flySpeed = speed;
    sBase.flyLeft = frames;
}

/* While he is in the air, his fall starts where he is now, so it is never a long one */
void ChaosBase_SafeFall(void)
{
    sBase.safeFall = 2;
    sBase.safeWait = 0;
}

static void Base_SafeFall(Player* link, int ground)
{
    if (!sBase.safeFall)
        return;
    if (!ground)
    {
        sBase.safeFall = 1;
        link->fallStartHeight = (s16)link->actor.world.pos.y;
        return;
    }
    if (sBase.safeFall == 1 || ++sBase.safeWait > 10)
        sBase.safeFall = 0;
}

void ChaosBase_Flash(u8 frames)
{
    sBase.flashLeft = sBase.flashTotal = frames;
}

/*
 * Rewind
 */
static void Base_RewindRecord(PlayState* play, Player* link)
{
    if (++sBase.rewindTick < REWIND_EVERY)
        return;
    sBase.rewindTick = 0;
    if (!(link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
        return;
    sBase.rewindPos[sBase.rewindIndex] = link->actor.world.pos;
    sBase.rewindYaw[sBase.rewindIndex] = link->actor.shape.rot.y;
    sBase.rewindRoom[sBase.rewindIndex] = play->roomCtx.curRoom.num;
    sBase.rewindIndex = (sBase.rewindIndex + 1) % REWIND_STEPS;
    if (sBase.rewindCount < REWIND_STEPS)
        sBase.rewindCount++;
}

/* The oldest spot (the next one to be written over) */
static int Base_RewindReady(PlayState* play)
{
    return sBase.rewindCount == REWIND_STEPS && sBase.rewindRoom[sBase.rewindIndex] == play->roomCtx.curRoom.num;
}

static void Base_Rewind(PlayState* play, Player* link)
{
    int i;

    if (!Base_RewindReady(play))
        return;
    i = sBase.rewindIndex;
    Pack_Burst(&link->actor.focus.pos, PART_STAR, 12, 6.f, 0x80c0ffff);
    link->actor.world.pos = sBase.rewindPos[i];
    link->actor.prevPos = sBase.rewindPos[i];
    link->actor.velocity.x = link->actor.velocity.y = link->actor.velocity.z = 0.f;
    link->actor.shape.rot.y = link->actor.world.rot.y = LINK_YAW(link) = sBase.rewindYaw[i];
    LINK_SPEED(link) = 0.f;
    link->actor.speed = 0.f;
    /* From there, the 5 seconds start over */
    sBase.rewindCount = 0;
    PlaySound(SFX_CHIME);
    Pack_Burst(&sBase.rewindPos[i], PART_STAR, 12, 6.f, 0xc0e0ffff);
    Pack_FloatText(&sBase.rewindPos[i], "<< Rewind", 0xa0d0ffff, 0);
}

/*
 * Enemy Heal: the most health each enemy had
 */
static void Base_TrackEnemies(PlayState* play)
{
    BaseEnemy* e;
    int found;
    int n;

    for (int i = 0; i < sBase.seenCount; ++i)
        sBase.seen[i].seen = 0;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update)
            continue;
        found = 0;
        for (int i = 0; i < sBase.seenCount; ++i)
        {
            e = &sBase.seen[i];
            if (e->actor == a && e->id == a->id)
            {
                if (a->colChkInfo.health > e->max)
                    e->max = a->colChkInfo.health;
                e->seen = 1;
                found = 1;
                break;
            }
        }
        if (!found && sBase.seenCount < MAX_ENEMIES)
        {
            e = &sBase.seen[sBase.seenCount++];
            e->actor = a;
            e->id = a->id;
            e->max = a->colChkInfo.health;
            e->seen = 1;
        }
    }

    /* The ones gone */
    n = 0;
    for (int i = 0; i < sBase.seenCount; ++i)
    {
        if (sBase.seen[i].seen)
            sBase.seen[n++] = sBase.seen[i];
    }
    sBase.seenCount = n;
}

static int Base_IsEnemy(PlayState* play, Actor* actor)
{
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (a == actor)
            return 1;
    }
    return 0;
}

/* With `heal` 0, only says whether one is hurt. An enemy can be gone since
 * it was last seen (this runs before the list is checked again) */
static int Base_HealEnemies(PlayState* play, int heal)
{
    BaseEnemy* e;
    int any;

    any = 0;
    for (int i = 0; i < sBase.seenCount; ++i)
    {
        e = &sBase.seen[i];
        if (!Base_IsEnemy(play, e->actor) || e->actor->id != e->id)
            continue;
        if (e->actor->colChkInfo.health == 0 || e->actor->colChkInfo.health >= e->max)
            continue;
        any = 1;
        if (heal)
        {
            e->actor->colChkInfo.health = e->max;
            Pack_Burst(&e->actor->focus.pos, PART_HEART, 6, 3.f, 0x70ff80ff);
            Pack_FloatText(&e->actor->focus.pos, "Healed!", 0x80ff90ff, 0);
        }
    }
    return any;
}

/*
 * How Link is drawn
 */
static int Base_DrawEffects(void)
{
    const ChaosPackApi* pack;

    if (Pack_Running(CHAOS_INVISIBLE_LINK) || PackLib_WorldBusy())
        return 1;
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack && pack->wantsLink())
            return 1;
    }
    return 0;
}

/* A limb of Link, after the game's own changes (src/common/chaos.c), while
 * he is drawn through Base_LinkDraw */
void ChaosBase_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    const ChaosPackApi* pack;

    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack)
            pack->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Base_LinkDraw(Actor* actor, PlayState* play)
{
    const ChaosPackApi* pack;
    Gfx* opa;
    Gfx* xlu;
    int invisible;

    if (!sBase.linkDraw)
        return;

    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    invisible = Pack_Running(CHAOS_INVISIBLE_LINK);

    /* The matrix is the actor's: its position, its rotation and its size */
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack && pack->wantsLink())
            pack->linkMatrix(actor, play);
    }
    gChaosInfo.limbHook = 1;

    sBase.linkDraw(actor, play);

    gChaosInfo.limbHook = 0;
    if (invisible)
    {
        /* Everything he drew is dropped; his shadow is drawn after him */
        POLY_OPA_DISP = opa;
        POLY_XLU_DISP = xlu;
    }
    CLOSE_DISPS();

    /* What the packs put in the world (chaos_3d.h), with the scene's camera */
    Room_Begin(play);
    for (int i = 0; i < CHAOS_PACKS; ++i)
    {
        pack = ChaosFx_Pack(i);
        if (pack && pack->drawWorld && pack->wantsLink() && Room_Has(play, NULL, ROOM_WORLD))
            pack->drawWorld(play);
    }
    /* The sparks, smoke, confetti... (packlib.c) */
    if (Room_Has(play, NULL, ROOM_WORLD))
        PackLib_DrawWorld(play);
    Room_End(play);
}

/* While a drawing effect runs, Link is drawn through Base_LinkDraw */
static void Base_DrawHook(Player* link)
{
    void* draw;

    draw = link->actor.draw;
    if (Base_DrawEffects())
    {
        if (draw && draw != (void*)Base_LinkDraw)
        {
            sBase.linkDraw = (ActorDrawFunc)draw;
            link->actor.draw = (void*)Base_LinkDraw;
        }
    }
    else if (draw == (void*)Base_LinkDraw)
        link->actor.draw = (void*)sBase.linkDraw;
}

/*
 * I Need Glasses (Custom_Chaos_Basic) and Motion Blur (Custom_Chaos_MemeTv)
 * in Ocarina of Time, which has no motion blur of its own: the last frame,
 * still in the other frame buffer, is laid over this one, see-through, before
 * the HUD is drawn (Majora's Mask's blur does the same; upstream's
 * Form_Transform_Fx too). Here, for both packs: it needs the frame buffer
 * drawn last frame, seen every frame
 */
#define BLUR_ALPHA      180             /* The last frame's share, as MM's Play_EnableMotionBlur(180) */

void ChaosBase_DrawUnder(PlayState* play, Gfx** dlp)
{
#if defined(GAME_OOT)
    static u16* sLastFrame;
    u16* cur;
    u16* last;
    Gfx* dl;

    cur = play->state.gfxCtx->curFrameBuffer;
    last = sLastFrame;
    sLastFrame = cur;
    if (!Pack_Running(CHAOS_NEED_GLASSES) && !Pack_Running(CHAOS_MOTION_BLUR))
        return;
    if (!cur || !last || last == cur)
        return;

    dl = *dlp;
    gDPPipeSync(dl++);
    gDPSetOtherMode(dl++,
        G_AD_NOISE | G_CD_NOISE | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
        G_TD_CLAMP | G_TP_NONE | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PRIM | G_RM_CLD_SURF | G_RM_CLD_SURF2);
    gDPSetEnvColor(dl++, 255, 255, 255, BLUR_ALPHA);
    gDPSetCombineLERP(dl++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT,
                            TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT);
    gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, cur);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    /* Six lines at a time: 3,840 bytes of the 4 KB texture memory */
    for (int y = 0; y < SCREEN_H; y += 6)
    {
        gDPLoadTextureTile(dl++, last, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, SCREEN_H, 0, y, SCREEN_W - 1, y + 5,
            0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
        gSPTextureRectangle(dl++, 0, y << 2, SCREEN_W << 2, (y + 6) << 2, G_TX_RENDERTILE, 0, y << 5, 1 << 10, 1 << 10);
    }
    gDPPipeSync(dl++);
    *dlp = dl;
    /* What is drawn after it expects the 2D setup */
    Draw_Init2D(dlp);
#endif
}

/* Over everything, HUD and text boxes included */
void ChaosBase_PostDraw(PlayState* play)
{
    Gfx* polyOpa;
    Gfx* dl;

    if (!sBase.flashLeft)
        return;

    OPEN_DISPS(play->state.gfxCtx);
    polyOpa = POLY_OPA_DISP;
    dl = Gfx_Open(polyOpa);
    gSPDisplayList(OVERLAY_DISP++, dl);
    Draw_Init2D(&dl);
    gDPPipeSync(dl++);
    gDPSetCombineMode(dl++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(dl++, 0, 0, 255, 255, 255, (u8)(sBase.flashLeft * 255 / (sBase.flashTotal ? sBase.flashTotal : 1)));
    gDPFillRectangle(dl++, 0, 0, SCREEN_W, SCREEN_H);
    if (gChaosState.ctrl)
        sBase.flashLeft--;
    gDPPipeSync(dl++);
    gSPEndDisplayList(dl++);
    Gfx_Close(polyOpa, dl);
    POLY_OPA_DISP = dl;
    CLOSE_DISPS();
}

/*
 * The hooks (chaos.c)
 */
int ChaosBase_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_REWIND:
        return Base_RewindReady(play);
    case CHAOS_ENEMY_HEAL:
        return Base_HealEnemies(play, 0);
    }
    return 1;
}

int ChaosBase_Fire(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case CHAOS_REWIND:
        Base_Rewind(play, link);
        return 1;
    case CHAOS_ENEMY_HEAL:
        Base_HealEnemies(play, 1);
        PlaySound(SFX_HEAL);
        return 1;
    }
    return -1;
}

/* An effect ended: Link's own draw function back, if nothing changes his picture now */
void ChaosBase_End(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (link && !Base_DrawEffects())
        Base_DrawHook(link);
}

void ChaosBase_NewScene(void)
{
    sBase.rewindCount = 0;
    sBase.safeFall = 0;
    sBase.flyLeft = 0;
    sBase.seenCount = 0;
}

/* Every frame, before the packs' update */
void ChaosBase_Update(PlayState* play, Player* link)
{
    /* Drawing, whether or not the player has control */
    Base_DrawHook(link);
    if (Base_Allowed(CHAOS_ENEMY_HEAL))
        Base_TrackEnemies(play);

    if (!gChaosState.ctrl)
        return;

    if (Base_Allowed(CHAOS_REWIND))
        Base_RewindRecord(play, link);
    Base_SafeFall(link, (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0);
    if (sBase.flyLeft && !(link->stateFlags1 & P1_NOT_FREE) && !Player_InCsMode(play))
    {
        sBase.flyLeft--;
        Pack_Push(sBase.flySpeed * Math_SinS(sBase.flyYaw), sBase.flySpeed * Math_CosS(sBase.flyYaw));
    }
}
