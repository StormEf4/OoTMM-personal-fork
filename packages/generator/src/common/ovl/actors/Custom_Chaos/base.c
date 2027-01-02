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
 * - The white flash over everything (ChaosBase_Flash), and what changes the
 *   whole picture: the color filters (Pack_Mono) and the blur
 *   (ChaosBase_DrawUnder).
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
#define MAX_LIVED       16

typedef void (*ActorDrawFunc)(Actor* actor, PlayState* play);

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      max;            /* Enemy Heal: the most health it was seen with */
    u8      seen;
}
BaseEnemy;

/* An enemy of this area, there now or not any more */
typedef struct
{
    Actor*  actor;
    s16     id;
    s16     params;
    Vec3s   home;
    s16     yaw;
    s8      room;
}
BaseLived;

static struct
{
    /* Drawing: the game's draw function of Link, while it is replaced, and
     * the parts that change how he is drawn (while he is) */
    ActorDrawFunc linkDraw;
    const ChaosPart** linkParts;

    /* A fling: a push for a few frames */
    s16         flyYaw;
    u8          flyLeft;
    f32         flySpeed;

    /* No fall damage until he lands (2: not off the ground yet) */
    u8          safeFall;
    u8          safeWait;
    u8          overSet;
    Vec3f       overGround;

    /* The white flash */
    u8          flashLeft;
    u8          flashTotal;

    /* The black and white filter's color for this frame (0: none), and how
     * much brighter it makes the picture */
    u32         mono;
    u8          monoGain;
    u16*        frame;          /* The picture, where it can be read back (Pack_FrameBuffer) */

    u8          hidden;         /* Link isn't drawn this time (ChaosBase_HideLink) */
    u8          limbSeen;
    Gfx*        limbs[LIMB_MAX];    /* What the game last drew for each of his limbs (ChaosBase_LinkLimb) */
    f32         rootScale;          /* and how much lower his hips were than in his animations, made for the adult */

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

    /* Bonfire: who lives here (Pack_BringBack) */
    BaseLived   lived[MAX_LIVED];
    u8          livedCount;
    u8          pots;           /* Of this room, still whole */
    u8          potRoom;
    u8          potWait;        /* Looks until those of another room are gone */
    u16         potsBroken;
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

/* From preDraw: this picture is without Link. What the packs draw in the world still comes */
void ChaosBase_HideLink(void)
{
    sBase.hidden = 1;
}

static void Base_SafeFall(Player* link, int ground)
{
    if (!sBase.safeFall)
    {
        sBase.overSet = 0;
        return;
    }
    /* Thrown over the top of a wall, out of the world: he stays above its ground */
    if (link->actor.floorHeight > BGCHECK_Y_MIN + 1.f)
    {
        sBase.overGround = link->actor.world.pos;
        sBase.overSet = 1;
    }
    else if (sBase.overSet && !ground)
    {
        link->actor.world.pos.x = sBase.overGround.x;
        link->actor.world.pos.z = sBase.overGround.z;
        LINK_SPEED(link) = 0.f;
        sBase.flyLeft = 0;
    }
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

/* Order in the Court, Library Rules: a pot fewer in the same room is a broken one */
static void Base_CountPots(PlayState* play)
{
    int n;

    n = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_PROP].first; a; a = a->next)
    {
        if (a->id == ACTOR_OBJ_TSUBO && a->update && a->draw && n < 255)
            n++;
    }
    if ((u8)play->roomCtx.curRoom.num != sBase.potRoom)
    {
        sBase.potRoom = (u8)play->roomCtx.curRoom.num;
        sBase.potWait = 5;
    }
    else if (sBase.potWait)
        sBase.potWait--;
    else if (n < sBase.pots)
        sBase.potsBroken += sBase.pots - n;
    sBase.pots = n;
}

int Pack_PotsBroken(void)
{
    return sBase.potsBroken;
}

/* Bonfire: every enemy of this area is remembered, from when it is first
 * seen, so that those he beats can come back */
static void Base_TrackLived(PlayState* play)
{
    BaseLived* l;
    int i;

    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!a->update || !Pack_LiveEnemy(a))
            continue;
        for (i = 0; i < sBase.livedCount; ++i)
        {
            if (sBase.lived[i].actor == a && sBase.lived[i].id == a->id)
                break;
        }
        if (i < sBase.livedCount || i == MAX_LIVED)
            continue;
        l = &sBase.lived[sBase.livedCount++];
        l->actor = a;
        l->id = a->id;
        l->params = a->params;
        l->home.x = a->home.pos.x;
        l->home.y = a->home.pos.y;
        l->home.z = a->home.pos.z;
        l->yaw = a->home.rot.y;
        l->room = a->room;
    }
}

int Pack_BringBack(PlayState* play)
{
    BaseLived* l;
    Actor* a;
    int count;

    count = 0;
    for (int i = 0; i < sBase.livedCount; ++i)
    {
        l = &sBase.lived[i];
        if ((l->room >= 0 && l->room != play->roomCtx.curRoom.num) || (Base_IsEnemy(play, l->actor) && l->actor->id == l->id))
            continue;
        a = Actor_Spawn(&play->actorCtx, play, l->id, l->home.x, l->home.y, l->home.z, 0, l->yaw, 0, l->params);
        l->actor = a;
        count += a != NULL;
    }
    return count;
}

/*
 * How Link is drawn
 */
/* A part that draws in the world and doesn't say when: while its pack is loaded */
static int Base_Wants(const ChaosPart* p)
{
    return p->wantsLink ? p->wantsLink() : p->drawWorld != NULL;
}

static int Base_DrawEffects(void)
{
    if (Pack_Running(CHAOS_INVISIBLE_LINK) || PackLib_WorldBusy())
        return 1;
    for (const ChaosPart** p = gChaosParts; *p; ++p)
    {
        if (Base_Wants(*p))
            return 1;
    }
    return 0;
}

/* For another drawing of Link: this limb as it is on him, with what he holds and wears on his back */
void ChaosBase_LinkLimb(int limb, Gfx** dList, Vec3f* pos)
{
    if (!sBase.limbSeen || (u32)limb >= LIMB_MAX)
        return;
    *dList = sBase.limbs[limb];
    if (limb != LIMB_ROOT)
        return;
    pos->x *= sBase.rootScale;
    pos->y *= sBase.rootScale;
    pos->z *= sBase.rootScale;
}

/* A limb of Link, after the game's own changes (src/common/chaos.c), while
 * he is drawn through Base_LinkDraw */
void ChaosBase_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    f32 y;

    if ((u32)limbIndex < LIMB_MAX)
    {
        sBase.limbs[limbIndex] = *dList;
        sBase.limbSeen = 1;
        if (limbIndex == LIMB_ROOT)
        {
            y = GET_PLAYER(play)->skelAnime.jointTable[0].y;
            sBase.rootScale = y > 100.f ? pos->y / y : 1.f;
        }
    }
    for (const ChaosPart** p = sBase.linkParts; *p; ++p)
    {
        if ((*p)->limb)
            (*p)->limb(play, limbIndex, dList, pos, rot);
    }
}

static void Base_LinkDraw(Actor* actor, PlayState* play)
{
    const ChaosPart* parts[CHAOS_PARTS + 1];    /* The parts with something to do here */
    const ChaosPart** p;
    Gfx* opa;
    Gfx* xlu;
    int invisible;

    if (!sBase.linkDraw)
        return;

    OPEN_DISPS(play->state.gfxCtx);
    opa = POLY_OPA_DISP;
    xlu = POLY_XLU_DISP;
    invisible = Pack_Running(CHAOS_INVISIBLE_LINK) || sBase.hidden;
    sBase.hidden = 0;

    /* The matrix is the actor's: its position, its rotation and its size */
    sBase.linkParts = p = parts;
    for (const ChaosPart** q = gChaosParts; *q; ++q)
    {
        if (!Base_Wants(*q))
            continue;
        *p++ = *q;
        if ((*q)->linkMatrix)
            (*q)->linkMatrix(actor, play);
    }
    *p = NULL;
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
    for (p = parts; *p; ++p)
    {
        if ((*p)->drawWorld && Room_Has(play, NULL, ROOM_WORLD))
            (*p)->drawWorld(play);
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
 * Changes to the whole picture, drawn before the HUD: the frame buffer read
 * back as a texture.
 *
 * - Black and white in one color (Pack_Mono: Sepia, Night Vision, Film
 *   Noir...). The picture is read as gray and black (IA16), so what shows is
 *   its red (a red lens, as old films had); GLideN64 knows this trick and
 *   gives real gray. The game's own filter (gVisMonoColor) isn't used: it
 *   reads the picture in a way that emulators only follow in a ROM that is
 *   named after one of the two games, and gives a white or black world in
 *   this one.
 * - I Need Glasses and Motion Blur: the last frame, still in the other frame
 *   buffer, laid over this one, see-through.
 *
 * Some emulators draw on the PC's screen only, and the frame buffer stays
 * empty: a black world. So two pixels in the corner tell (Base_CanRead):
 * nearly black, written before a frame is drawn there, gone when that buffer
 * comes around again if the picture is really in it. Until then, and where it
 * never is, a filter is a tint, I Need Glasses a haze, and Motion Blur nothing.
 */
#define BLUR_ALPHA      180             /* The last frame's share */
#define MARK_LEFT       0x0841
#define MARK_RIGHT      0x0043

static int Base_CanRead(u16* cur)
{
    static u16* sMarked;
    static u8 sCanRead;
    volatile u16* line;

    if (sCanRead)
        return 1;
    /* Past the cache, as the RDP draws */
    line = (volatile u16*)((u32)cur | 0x20000000);
    if (sMarked == cur && (line[0] != MARK_LEFT || line[SCREEN_W - 1] != MARK_RIGHT))
    {
        sCanRead = 1;
        return 1;
    }
    if (!sMarked)
        sMarked = cur;
    if (sMarked == cur)
    {
        line[0] = MARK_LEFT;
        line[SCREEN_W - 1] = MARK_RIGHT;
    }
    return 0;
}

/* A frame buffer over the whole picture, six lines at a time: 3,840 bytes of
 * the 4 KB texture memory */
static Gfx* Base_Buffer(Gfx* dl, u16* cur, u16* from, int fmt)
{
    gDPSetColorImage(dl++, G_IM_FMT_RGBA, G_IM_SIZ_16b, SCREEN_W, cur);
    gDPSetScissor(dl++, G_SC_NON_INTERLACE, 0, 0, SCREEN_W, SCREEN_H);
    for (int y = 0; y < SCREEN_H; y += 6)
    {
        gDPLoadTextureTile(dl++, from, fmt, G_IM_SIZ_16b, SCREEN_W, SCREEN_H, 0, y, SCREEN_W - 1, y + 5,
            0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
        gSPTextureRectangle(dl++, 0, y << 2, SCREEN_W << 2, (y + 6) << 2, G_TX_RENDERTILE, 0, y << 5, 1 << 10, 1 << 10);
    }
    gDPPipeSync(dl++);
    return dl;
}

static Gfx* Base_Blur(Gfx* dl, u16* cur, u16* last)
{
    gDPPipeSync(dl++);
    gDPSetOtherMode(dl++,
        G_AD_NOISE | G_CD_NOISE | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
        G_TD_CLAMP | G_TP_NONE | G_CYC_1CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PRIM | G_RM_CLD_SURF | G_RM_CLD_SURF2);
    gDPSetEnvColor(dl++, 255, 255, 255, BLUR_ALPHA);
    gDPSetCombineLERP(dl++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT,
                            TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, ENVIRONMENT);
    return Base_Buffer(dl, cur, last, G_IM_FMT_RGBA);
}

/* The gray times the color, then a bit brighter (sBase.monoGain) */
static Gfx* Base_Mono(Gfx* dl, u16* cur)
{
    gDPPipeSync(dl++);
    gDPSetOtherMode(dl++,
        G_AD_DISABLE | G_CD_MAGICSQ | G_CK_NONE | G_TC_FILT | G_TF_POINT | G_TT_NONE | G_TL_TILE |
        G_TD_CLAMP | G_TP_NONE | G_CYC_2CYCLE | G_PM_NPRIMITIVE,
        G_AC_NONE | G_ZS_PRIM | G_RM_PASS | G_RM_CLD_SURF2);
    gDPSetPrimColor(dl++, 0, 0, sBase.mono >> 24, (sBase.mono >> 16) & 0xff, (sBase.mono >> 8) & 0xff, sBase.mono & 0xff);
    gDPSetEnvColor(dl++, sBase.monoGain, sBase.monoGain, sBase.monoGain, 255);
    gDPSetCombineLERP(dl++, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE,
                            COMBINED, 0, ENVIRONMENT, COMBINED, 0, 0, 0, COMBINED);
    return Base_Buffer(dl, cur, cur, G_IM_FMT_IA);
}

/* I Need Glasses where the last frame can't be read: breath on the lenses,
 * drifting */
static void Base_Haze(PlayState* play, Gfx** dl)
{
    s16 a;

    Art_Fill(dl, 0.f, 0.f, SCREEN_W, SCREEN_H, 0xc8d0d848);
    for (int i = 0; i < 7; ++i)
    {
        a = (s16)(play->gameplayFrames * 0x50 + i * 0x2493);
        Art_Glow(dl, 160.f + Math_CosS(a) * (60.f + i * 16.f), 120.f + Math_SinS((s16)(a * 2)) * 80.f, 70.f + i * 6.f, 0xe0e8f050);
    }
}

/* The filter for this frame, from an effect's preDraw. gain: up to 127, that
 * much of 255 brighter (night vision) */
void Pack_Mono(u32 rgba, u8 gain)
{
    sBase.mono = rgba;
    sBase.monoGain = gain;
}

/* This frame's own picture so far, from a drawUnder hook: 320 across, 16 bits
 * a dot. NULL where it can't be read back */
u16* Pack_FrameBuffer(void)
{
    return sBase.frame;
}

void ChaosBase_DrawUnder(PlayState* play, Gfx** dlp)
{
    static u16* sLastFrame;
    u16* cur;
    u16* last;
    int canRead;
    int blur;

#if defined(GAME_OOT)
    cur = play->state.gfxCtx->curFrameBuffer;
#else
    cur = play->state.gfxCtx->framebuffer;
#endif
    last = sLastFrame;
    sLastFrame = cur;
    /* Looked at all the time, so that it is known when the first one starts */
    canRead = cur && Base_CanRead(cur);
    sBase.frame = canRead ? cur : NULL;
    blur = Pack_Running(CHAOS_NEED_GLASSES) || Pack_Running(CHAOS_MOTION_BLUR);
    if (!blur && !sBase.mono)
        return;

    if (canRead)
    {
        if (blur && last && last != cur)
            *dlp = Base_Blur(*dlp, cur, last);
        if (sBase.mono)
            *dlp = Base_Mono(*dlp, cur);
        /* What is drawn after it expects the 2D setup */
        Draw_Init2D(dlp);
    }
    else
    {
        if (Pack_Running(CHAOS_NEED_GLASSES))
            Base_Haze(play, dlp);
        if (sBase.mono)
            Art_Fill(dlp, 0.f, 0.f, SCREEN_W, SCREEN_H, (sBase.mono & 0xffffff00) | ((sBase.mono & 0xff) * 90 / 255));
    }
    sBase.mono = 0;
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
    sBase.overSet = 0;
    sBase.flyLeft = 0;
    sBase.seenCount = 0;
    sBase.livedCount = 0;
    sBase.pots = 0;
}

/* Every frame, before the packs' update */
void ChaosBase_Update(PlayState* play, Player* link)
{
    /* Drawing, whether or not the player has control */
    Base_DrawHook(link);
    if (Base_Allowed(CHAOS_ENEMY_HEAL))
        Base_TrackEnemies(play);
    if (Base_Allowed(CHAOS_BONFIRE) && (gChaosState.ticks & 7) == 0)
        Base_TrackLived(play);
    if ((gChaosState.ticks & 3) == 0 && (Base_Allowed(CHAOS_ORDER_IN_THE_COURT) || Base_Allowed(CHAOS_LIBRARY_RULES)))
        Base_CountPots(play);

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
