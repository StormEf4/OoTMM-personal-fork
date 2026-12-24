/*
 * Fork: Chaos Mode's "Dare" packs (see dare_local.h): the gear. Spread
 * Shot, Negative Rupees, Sword Toss, Blood Magic, Rusty Sword, Bombchu Swap,
 * Longest Hookshot and Stuck Mask.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Dare/dare_local.h"
#include <combo/inventory.h>
#if defined(GAME_OOT)
# include <combo/oot/form.h>
#endif

#define MAX_ARROWS      16
#define SPREAD_ANGLE    0x1000
#define TOSS_OUT        14
#define TOSS_SPEED      13.f
#define TOSS_BACK       15.f
#define TOSS_MAX        (3 * FPS)
#define TOSS_HITS       6
#define MAX_BOMBS       16
#define HOOK_MORE       150             /* Longest Hookshot: frames it flies on, at most */
#define HITMARK_METAL   3               /* EFFECT_HITMARK_METAL */

/* The game's own fixed-size hit mark (linked in both games). */
void EnemyNativeFixedHitMark(PlayState* play, s32 type, Vec3f* pos);

static struct
{
    /* Spread Shot: arrows seen flying, and the ones it shot */
    Actor*  arrows[MAX_ARROWS];
    u8      arrowNext;
    /* Negative Rupees */
    s16     lost;
    u8      lostShow;
    /* Sword Toss */
    u8      tossOn;
    u8      tossTime;
    u8      tossBack;
    s16     tossYaw;
    s16     tossSpin;
    Vec3f   tossPos;
    Actor*  tossHits[TOSS_HITS];
    u8      tossHitCount;
    /* Blood Magic */
    u8      magicSet;
    s16     lastMagic;
    s16     spent;
    s16     owed;
    /* Bombchu Swap: bombs and Bombchus seen */
    Actor*  bombs[MAX_BOMBS];
    u8      bombNext;
    /* Longest Hookshot */
    u8      hookMore;
    /* Stuck Mask */
    u8      stuckShow;
}
sItems;

static int Items_Known(Actor** list, int count, Actor* a)
{
    for (int i = 0; i < count; ++i)
    {
        if (list[i] == a)
            return 1;
    }
    return 0;
}

/*
 * Spread Shot
 */
static void Items_Spread(PlayState* play)
{
    Actor* more;
    s16 params;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_ARROW || a->parent || !a->update || a->speed <= 0.f)
            continue;
        if (Items_Known(sItems.arrows, MAX_ARROWS, a))
            continue;
        sItems.arrows[sItems.arrowNext] = a;
        sItems.arrowNext = (sItems.arrowNext + 1) % MAX_ARROWS;
        params = a->params;
        if (params > ARROW_PLAIN && params != ARROW_SEEDS)
            continue;
        for (int k = -1; k <= 1; k += 2)
        {
            more = Pack_Arrow(play, &a->world.pos, a->world.rot.x, a->world.rot.y + k * SPREAD_ANGLE, params);
            if (more)
            {
                sItems.arrows[sItems.arrowNext] = more;
                sItems.arrowNext = (sItems.arrowNext + 1) % MAX_ARROWS;
            }
        }
    }
}

/*
 * Negative Rupees
 */
static void Items_Negative(void)
{
    if (sItems.lostShow)
        sItems.lostShow--;
    if (!gChaosState.ctrl || gPackEv.rupees <= 0)
        return;
    Pack_AddRupees(-2 * gPackEv.rupees);
    if (!sItems.lostShow)
        sItems.lost = 0;
    sItems.lost += gPackEv.rupees;
    sItems.lostShow = FPS * 3 / 2;
}

/*
 * Sword Toss
 */
static void Items_TossHit(PlayState* play)
{
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || Items_Known(sItems.tossHits, sItems.tossHitCount, a))
            continue;
        if (Math_Vec3f_DistXYZ(&a->focus.pos, &sItems.tossPos) > 45.f)
            continue;
        if (sItems.tossHitCount < TOSS_HITS)
            sItems.tossHits[sItems.tossHitCount++] = a;
        Dare_ShootAt(play, a, 30.f, ARROW_PLAIN);
        PlaySound(SFX_STRIKE);
    }
}

static void Items_Toss(PlayState* play, Player* link, Input* input)
{
    CollisionPoly* poly;
    Vec3f next;
    Vec3f hit;
    Vec3f hand;
    s32 bgId;
    f32 d;

    if (!sItems.tossOn)
    {
        if (!Pack_Running(CHAOS_SWORD_TOSS) || !gChaosState.ctrl || !(input->press.button & B_BUTTON) || !Dare_SwordOnB())
            return;
        if (link->stateFlags1 & (P1_NOT_FREE | P1_WATER | P1_FIRST_PERSON))
            return;
        Dare_Release(input, B_BUTTON);
        sItems.tossOn = 1;
        sItems.tossTime = 0;
        sItems.tossBack = 0;
        sItems.tossYaw = link->actor.shape.rot.y;
        sItems.tossHitCount = 0;
        sItems.tossPos = link->actor.focus.pos;
        sItems.tossPos.x += 20.f * Math_SinS(sItems.tossYaw);
        sItems.tossPos.z += 20.f * Math_CosS(sItems.tossYaw);
        sItems.tossPos.y -= 10.f;
        Pack_Voice(link, VOICE_ATTACK);
        PlaySound(SFX_SWING);
        return;
    }
    /* B does nothing while the sword is away */
    Dare_Release(input, B_BUTTON);
    sItems.tossSpin += 0x1800;
    PlaySound(SFX_LOOP(NA_SE_IT_BOOMERANG_FLY));
    sItems.tossTime++;
    hand = link->actor.focus.pos;
    hand.y -= 10.f;
    if (!sItems.tossBack)
    {
        next = sItems.tossPos;
        next.x += TOSS_SPEED * Math_SinS(sItems.tossYaw);
        next.z += TOSS_SPEED * Math_CosS(sItems.tossYaw);
        if (BgCheck_EntityLineTest1(&play->colCtx, &sItems.tossPos, &next, &hit, &poly, 1, 1, 1, 1, &bgId))
        {
            sItems.tossBack = 1;
            PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
        }
        else
            sItems.tossPos = next;
        if (sItems.tossTime >= TOSS_OUT)
            sItems.tossBack = 1;
    }
    else
    {
        /* Back to his hand, through anything */
        d = Math_Vec3f_DistXYZ(&sItems.tossPos, &hand);
        if (d < 25.f || sItems.tossTime >= TOSS_MAX)
        {
            sItems.tossOn = 0;
            PlaySound(NA_SE_IT_SWORD_PICKOUT);
            return;
        }
        sItems.tossPos.x += (hand.x - sItems.tossPos.x) * TOSS_BACK / d;
        sItems.tossPos.y += (hand.y - sItems.tossPos.y) * TOSS_BACK / d;
        sItems.tossPos.z += (hand.z - sItems.tossPos.z) * TOSS_BACK / d;
    }
    Items_TossHit(play);
}

/* The sword on B: its model (a custom object of the randomizer's, the blade
 * along +x from the grip, as in Link's hand) and half its length */
static int Items_SwordModel(void** obj, u32* dl, f32* half)
{
    u16 id;

    id = 0;
#if defined(GAME_OOT)
    switch (gSave.info.equips.equipment.swords)
    {
    case 1:
        switch (OotChildSword_GetEquippedVariant())
        {
        case 1: id = CUSTOM_OBJECT_ID_EQ_RAZOR_SWORD; break;
        case 2: id = CUSTOM_OBJECT_ID_EQ_GILDED_SWORD; break;
        default: id = CUSTOM_OBJECT_ID_EQ_KOKIRI_SWORD; break;
        }
        break;
    case 2:
        id = CUSTOM_OBJECT_ID_EQ_MASTER_SWORD;
        break;
    case 3:
        id = gSave.info.playerData.swordHealth ? CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD : CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD_BROKEN;
        break;
    }
#else
    switch (MmSword_GetEquipped())
    {
    case MM_SWORD_KOKIRI: id = CUSTOM_OBJECT_ID_EQ_KOKIRI_SWORD; break;
    case MM_SWORD_RAZOR: id = CUSTOM_OBJECT_ID_EQ_RAZOR_SWORD; break;
    case MM_SWORD_GILDED: id = CUSTOM_OBJECT_ID_EQ_GILDED_SWORD; break;
    case MM_SWORD_MASTER: id = CUSTOM_OBJECT_ID_EQ_MASTER_SWORD; break;
    case MM_SWORD_GIANTS_KNIFE:
        id = MmSword_GetGiantsKnifeHealth() ? CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD : CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD_BROKEN;
        break;
    case MM_SWORD_BIGGORON: id = CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD; break;
    default: break;
    }
#endif
    switch (id)
    {
    case CUSTOM_OBJECT_ID_EQ_KOKIRI_SWORD: *dl = CUSTOM_OBJECT_EQ_KOKIRI_SWORD_0; *half = 1300.f; break;
    case CUSTOM_OBJECT_ID_EQ_RAZOR_SWORD: *dl = CUSTOM_OBJECT_EQ_RAZOR_SWORD_0; *half = 1500.f; break;
    case CUSTOM_OBJECT_ID_EQ_GILDED_SWORD: *dl = CUSTOM_OBJECT_EQ_GILDED_SWORD_0; *half = 1700.f; break;
    case CUSTOM_OBJECT_ID_EQ_MASTER_SWORD: *dl = CUSTOM_OBJECT_EQ_MASTER_SWORD_0; *half = 2000.f; break;
    case CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD: *dl = CUSTOM_OBJECT_EQ_BIGGORON_SWORD_0; *half = 2700.f; break;
    case CUSTOM_OBJECT_ID_EQ_BIGGORON_SWORD_BROKEN: *dl = CUSTOM_OBJECT_EQ_BIGGORON_SWORD_BROKEN_0; *half = 900.f; break;
    default: return 0;
    }
    *obj = comboGetObject(id);
    return *obj != NULL;
}

/* Link's real sword, spinning flat around its middle where it flies */
static void Items_DrawToss(PlayState* play)
{
    void* obj;
    u32 dl;
    f32 half;
    MtxF f;

    if (!Items_SwordModel(&obj, &dl, &half))
        return;
    K3_Frame(&f, &sItems.tossPos, 0x0600, sItems.tossSpin, 0, 0.01f);   /* Link's size */
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Put(&f);
    Matrix_Translate(-half, 0.f, 0.f, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(POLY_OPA_DISP++, 0x0a, obj);
    gSPDisplayList(POLY_OPA_DISP++, dl);
    Matrix_Pop();
    CLOSE_DISPS();
}

/* While it flies his hand is empty: the closed hand, without the sword */
static void Items_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;

    if (limbIndex != LIMB_L_HAND || !sItems.tossOn || !*dList)
        return;
    link = GET_PLAYER(play);
    if (!link)
        return;
#if defined(GAME_OOT)
    if (link->leftHandType >= PLAYER_MODELTYPE_LH_SWORD && link->leftHandType <= PLAYER_MODELTYPE_LH_BGS)
        *dList = (Gfx*)(*(u32*)(gSave.age == AGE_CHILD ? 0x800f78ec : 0x800f78e8));     /* sPlayerLeftHandClosedDLs */
#else
    if (link->transformation == MM_PLAYER_FORM_HUMAN && (link->leftHandType == PLAYER_MODELTYPE_LH_ONE_HAND_SWORD || link->leftHandType == PLAYER_MODELTYPE_LH_TWO_HAND_SWORD))
        *dList = (Gfx*)(*(u32*)0x801c015c);     /* gPlayerLeftHandClosedDLs, the human's */
#endif
}

static int Items_WantsLink(void)
{
    return sItems.tossOn;
}

static void Items_DrawWorld(PlayState* play)
{
    if (sItems.tossOn)
        Items_DrawToss(play);
}

/*
 * Blood Magic: the magic he uses comes back, and he pays for it in hearts
 */
static void Items_BloodMagic(void)
{
    s16 magic;
    s16 health;
    s16 most;

    magic = gSave.info.playerData.magic;
    if (!sItems.magicSet)
    {
        sItems.lastMagic = magic;
        sItems.magicSet = 1;
    }
    if (magic < sItems.lastMagic)
        sItems.spent += sItems.lastMagic - magic;
    /* A quarter heart for every 4 magic, never his last quarter (then he pays in magic) */
    while (sItems.spent >= 4)
    {
        sItems.spent -= 4;
        health = gSave.info.playerData.health;
        if (health <= QUARTER_HEART)
            continue;
        Pack_SetHealth(health - QUARTER_HEART);
        sItems.owed += 4;
    }
    /* Given back once the game is done using it (the meter idle) */
    if (sItems.owed && gSaveContext.magicState == 0)
    {
        most = gSaveContext.magicCapacity;
        magic += sItems.owed;
        if (magic > most)
            magic = most;
        gSave.info.playerData.magic = magic;
        sItems.owed = 0;
    }
    sItems.lastMagic = gSave.info.playerData.magic;
}

/*
 * Rusty Sword: half damage and sparks
 */
static void Items_Rusty(PlayState* play, Player* link)
{
    Vec3f pos;
    u8 damage;

    /* A hit the enemy hasn't taken yet, from his sword: half as much */
    if (link->meleeWeaponState)
    {
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (!Pack_LiveEnemy(a) || !a->colChkInfo.damage)
                continue;
            damage = a->colChkInfo.damage;
            a->colChkInfo.damage = (damage + 1) / 2;
        }
    }
    for (int i = 0; i < gPackEv.enemyHits && i < PACK_HITS; ++i)
    {
        if (!gPackEv.swordHit[i] || !gPackEv.hitEnemy[i])
            continue;
        pos = gPackEv.hitEnemy[i]->focus.pos;
        EnemyNativeFixedHitMark(play, HITMARK_METAL, &pos);
        PlaySound(NA_SE_IT_SHIELD_REFLECT_SW);
        for (int k = 0; k < 5; ++k)
        {
            Vec3f vel;

            vel.x = Pack_RandF(-3.f, 3.f);
            vel.y = Pack_RandF(1.f, 4.f);
            vel.z = Pack_RandF(-3.f, 3.f);
            Pack_Particle(&pos, &vel, PART_STAR, 10, 0xffa030ff);
        }
    }
}

/*
 * Bombchu Swap
 */
static void Items_Swap(PlayState* play, Player* link)
{
    Actor* made;
    Vec3f pos;

    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (!a->update || (a->id != ACTOR_EN_BOM && a->id != ACTOR_EN_BOM_CHU))
            continue;
        if (a->parent || a == link->heldActor || Items_Known(sItems.bombs, MAX_BOMBS, a))
            continue;
        sItems.bombs[sItems.bombNext] = a;
        sItems.bombNext = (sItems.bombNext + 1) % MAX_BOMBS;
        pos = a->world.pos;
        made = NULL;
        if (a->id == ACTOR_EN_BOM)
        {
            /* Not one about to blow (or made to blow: an effect's explosion) */
            if (BOMB_TIMER(a) <= 10)
                continue;
            made = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM_CHU, pos.x, pos.y, pos.z, 0, link->actor.shape.rot.y, 0, 0);
        }
        else
        {
            made = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, pos.x, pos.y, pos.z, 0, 0, 0, 0);
            if (made)
                BOMB_TIMER(made) = 50;
        }
        if (!made)
            continue;
        sItems.bombs[sItems.bombNext] = made;
        sItems.bombNext = (sItems.bombNext + 1) % MAX_BOMBS;
        Actor_Kill(a);
        PlaySound(SFX_SKIP);
    }
}

/*
 * Longest Hookshot: it flies on until it hits something
 */
static void Items_Hook(PlayState* play)
{
    int found;

    found = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_ITEMACTION].first; a; a = a->next)
    {
        if (a->id != ACTOR_ARMS_HOOK || !a->update)
            continue;
        found = 1;
        /* Still on its way out: kept going */
        if (HOOK_TIMER(a) > 0 && HOOK_TIMER(a) < 4 && !HOOK_GRABBED(a) && sItems.hookMore < HOOK_MORE)
        {
            HOOK_TIMER(a) = 4;
            sItems.hookMore++;
        }
    }
    if (!found)
        sItems.hookMore = 0;
}

/*
 * Stuck Mask: the C buttons with a mask (or a form's mask) on them and the
 * D-pad do nothing
 */
static int Items_IsMask(u8 item)
{
#if defined(GAME_OOT)
    return (item >= ITEM_OOT_KEATON_MASK && item <= ITEM_OOT_MASK_OF_TRUTH) || (item >= ITEM_OOT_MASK_BLAST && item <= ITEM_OOT_MASK_KAMARO)
        || (item >= ITEM_OOT_FORM_DEKU && item <= ITEM_OOT_MASK_GIANT);
#else
    return (item >= ITEM_MM_MASK_DEKU && item <= ITEM_MM_MASK_GIANT) || (item >= ITEM_MM_MASK_GERUDO && item <= ITEM_MM_MASK_ADULT);
#endif
}

static void Items_Stuck(Input* input)
{
    static const u16 kC[3] = { L_CBUTTONS, D_CBUTTONS, R_CBUTTONS };

    if (sItems.stuckShow)
        sItems.stuckShow--;
    for (int c = 1; c <= 3; ++c)
    {
        if (!Items_IsMask(Dare_CItem(c)))
            continue;
        if (input->press.button & kC[c - 1])
        {
            sItems.stuckShow = FPS;
            PlaySound(SFX_ERROR);
        }
        Dare_Release(input, kC[c - 1]);
        Pack_SignButtons(kC[c - 1]);
    }
    Dare_Release(input, U_JPAD | D_JPAD | L_JPAD | R_JPAD);
    Pack_SignButtons(D_JPAD);
}

/*
 * The hooks
 */
static int Items_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_SWORD_TOSS:
        return Dare_SwordOnB();
    case CHAOS_BLOOD_MAGIC:
        return gSave.info.playerData.isMagicAcquired && gSaveContext.magicCapacity > 0;
    case CHAOS_STUCK_MASK:
#if defined(GAME_MM)
        return GET_PLAYER(play) && (LINK_MASK(GET_PLAYER(play)) != PLAYER_MASK_NONE || GET_PLAYER(play)->transformation != MM_PLAYER_FORM_HUMAN);
#else
        return GET_PLAYER(play) && (LINK_MASK(GET_PLAYER(play)) != 0 || OotPlayerForm() != ITEM_NONE);
#endif
    }
    return 1;
}

static void Items_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_BLOOD_MAGIC:
        sItems.magicSet = 0;
        sItems.spent = 0;
        sItems.owed = 0;
        break;
    case CHAOS_NEGATIVE_RUPEES:
        sItems.lost = 0;
        sItems.lostShow = 0;
        break;
    }
}

static void Items_End(PlayState* play, int effect)
{
    if (effect == CHAOS_BLOOD_MAGIC && sItems.owed && gSaveContext.magicState == 0)
    {
        s16 magic;

        magic = gSave.info.playerData.magic + sItems.owed;
        if (magic > gSaveContext.magicCapacity)
            magic = gSaveContext.magicCapacity;
        gSave.info.playerData.magic = magic;
        sItems.owed = 0;
    }
}

/* What shows the effects that only change how he plays (Custom_Chaos/signs.c) */
static const SignRow kSigns[] = {
    { CHAOS_BLOOD_MAGIC, SIGN_AIR + ART_SPARK, 9, { 0, 7, 0 }, 0, 0xff3850ff },
    { CHAOS_RUSTY_SWORD, SIGN_AIR + AIR_FLAKE, 10, { 1, -4, 1 }, 0, 0xb06028e0 },
    { CHAOS_NEGATIVE_RUPEES, SIGN_AIR + ART_TEXTURES + ART_RUPEE, 5, { 0, 6, 0 }, 0, 0xff5048e0 },
    { CHAOS_LONGEST_HOOKSHOT, SIGN_AIR + ART_SPARK, 5, { 0, 2, 0 }, 0, 0xa0c8ffe0 },
};

static void Items_Update(PlayState* play, Player* link)
{
    Input* input;

    Pack_SignTable(play, kSigns, ARRAY_COUNT(kSigns));
    input = &play->state.input[0];
    if (!link)
        return;
    if (Pack_Running(CHAOS_SPREAD_SHOT))
        Items_Spread(play);
    if (Pack_Running(CHAOS_NEGATIVE_RUPEES))
        Items_Negative();
    if (Pack_Running(CHAOS_SWORD_TOSS) || sItems.tossOn)
        Items_Toss(play, link, input);
    if (Pack_Running(CHAOS_BLOOD_MAGIC))
        Items_BloodMagic();
    if (Pack_Running(CHAOS_RUSTY_SWORD))
        Items_Rusty(play, link);
    if (Pack_Running(CHAOS_BOMBCHU_SWAP))
        Items_Swap(play, link);
    if (Pack_Running(CHAOS_LONGEST_HOOKSHOT))
        Items_Hook(play);
    if (Pack_Running(CHAOS_STUCK_MASK))
        Items_Stuck(input);
}

static void Items_NewScene(void)
{
    sItems.tossOn = 0;
    sItems.hookMore = 0;
    for (int i = 0; i < MAX_ARROWS; ++i)
        sItems.arrows[i] = NULL;
    for (int i = 0; i < MAX_BOMBS; ++i)
        sItems.bombs[i] = NULL;
}

static void Items_DrawHud(PlayState* play, Gfx** dl)
{
    char buf[12];

    if (Pack_Running(CHAOS_NEGATIVE_RUPEES) && sItems.lostShow)
    {
        /* Over his rupees, sinking */
        Dare_Copy(buf, "-");
        Dare_Number(buf + 1, sItems.lost * 2);
        Art_Badge(dl, ART_RUPEE, 40, 192, 11, 0xff5050ff);
        Art_Text(dl, 54, 180, buf, 0xff5040ff, 26.f, ART_TITLE);
    }
    if (sItems.stuckShow)
        Art_Center(dl, 146, "It's stuck!", 0xffd040ff, 22.f, ART_TITLE);
}

static int Items_Busy(void)
{
    return sItems.tossOn;
}

const ChaosPart kDareItems = {
    .canPick   = Items_CanPick,
    .start     = Items_Start,
    .busy      = Items_Busy,
    .end       = Items_End,
    .update    = Items_Update,
    .newScene  = Items_NewScene,
    .drawHud   = Items_DrawHud,
    .wantsLink = Items_WantsLink,
    .limb      = Items_Limb,
    .drawWorld = Items_DrawWorld,
};
