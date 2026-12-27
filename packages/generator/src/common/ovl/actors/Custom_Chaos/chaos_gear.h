#ifndef CUSTOM_CHAOS_GEAR_H
#define CUSTOM_CHAOS_GEAR_H

/*
 * Fork: Link's own sword and shield, for the effects that take them out of
 * his hands: Sword Throw (Custom_Chaos_DareGear/items.c), Flail, Shield Throw
 * and the others of Custom_Chaos_WildGear/gear.c.
 */
#include <combo/inventory.h>

/* The sword on B: its model (a custom object of the randomizer's, the blade
 * along +x from the grip, as in Link's hand) and half its length */
static inline __attribute__((unused)) int Gear_SwordModel(void** obj, u32* dl, f32* half)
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

/* It, along the frame's +x, its middle at the origin (a frame of 0.01: Link's size) */
static inline __attribute__((unused)) void Gear_DrawSword(PlayState* play, const MtxF* f, void* obj, u32 dl, f32 half)
{
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    Matrix_Translate(-half, 0.f, 0.f, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(POLY_OPA_DISP++, 0x0a, obj);
    gSPDisplayList(POLY_OPA_DISP++, dl);
    Matrix_Pop();
    CLOSE_DISPS();
}

/* His sword is in his hand */
static inline __attribute__((unused)) int Gear_Holds(Player* link)
{
#if defined(GAME_OOT)
    return link->leftHandType >= PLAYER_MODELTYPE_LH_SWORD && link->leftHandType <= PLAYER_MODELTYPE_LH_BGS;
#else
    return link->transformation == MM_PLAYER_FORM_HUMAN && (link->leftHandType == PLAYER_MODELTYPE_LH_ONE_HAND_SWORD || link->leftHandType == PLAYER_MODELTYPE_LH_TWO_HAND_SWORD);
#endif
}

/* In a limb hook, at LIMB_L_HAND: the closed hand, without the sword. 1: he held it */
static inline __attribute__((unused)) int Gear_EmptyHand(Player* link, Gfx** dList)
{
#if defined(GAME_OOT)
    if (link->leftHandType < PLAYER_MODELTYPE_LH_SWORD || link->leftHandType > PLAYER_MODELTYPE_LH_BGS)
        return 0;
    *dList = (Gfx*)(*(u32*)(gSave.age == AGE_CHILD ? 0x800f78ec : 0x800f78e8));     /* sPlayerLeftHandClosedDLs */
#else
    if (link->transformation != MM_PLAYER_FORM_HUMAN || (link->leftHandType != PLAYER_MODELTYPE_LH_ONE_HAND_SWORD && link->leftHandType != PLAYER_MODELTYPE_LH_TWO_HAND_SWORD))
        return 0;
    *dList = (Gfx*)(*(u32*)0x801c015c);     /* gPlayerLeftHandClosedDLs, the human's */
#endif
    return 1;
}

/* ...and at LIMB_R_HAND, without the shield */
static inline __attribute__((unused)) int Gear_EmptyRightHand(Player* link, Gfx** dList)
{
    if (link->rightHandType != PLAYER_MODELTYPE_RH_SHIELD)
        return 0;
#if defined(GAME_OOT)
    *dList = (Gfx*)(*(u32*)(gSave.age == AGE_CHILD ? 0x800f77c4 : 0x800f77b8));     /* A hand of the shields' list, the one with none */
#else
    if (link->transformation != MM_PLAYER_FORM_HUMAN)
        return 0;
    *dList = (Gfx*)(*(u32*)0x801c01ec);     /* gPlayerRightHandClosedDLs, the human's */
#endif
    return 1;
}

/* The shield he carries, as it hangs on his back: its model (obj NULL: in
 * his own object, segment 6) */
static inline __attribute__((unused)) int Gear_ShieldModel(Player* link, void** obj, u32* dl)
{
    u16 id;

    id = 0;
#if defined(GAME_OOT)
    switch (gSave.info.equips.equipment.shields)
    {
    case 1:
        if (OotChildShield_GetEquippedVariant() == OOT_CHILD_SHIELD_HERO)
        {
            id = CUSTOM_OBJECT_ID_EQ_SHIELD_HERO;
            *dl = CUSTOM_OBJECT_EQ_SHIELD_HERO_1;
        }
        else
        {
            id = CUSTOM_OBJECT_ID_EQ_SHIELD_DEKU;
            *dl = CUSTOM_OBJECT_EQ_SHIELD_DEKU_1;
        }
        break;
    case 2:
        id = CUSTOM_OBJECT_ID_EQ_SHEATH_SHIELD_HYLIAN_ADULT;
        *dl = CUSTOM_OBJECT_EQ_SHEATH_SHIELD_HYLIAN_ADULT_0;
        break;
    case 3:
        id = CUSTOM_OBJECT_ID_EQ_SHEATH_SHIELD_MIRROR;
        *dl = CUSTOM_OBJECT_EQ_SHEATH_SHIELD_MIRROR_0;
        break;
    default:
        return 0;
    }
#else
    if (!link->currentShield || link->transformation != MM_PLAYER_FORM_HUMAN)
        return 0;
    switch (MmShield_GetEquipped())
    {
    case MM_SHIELD_DEKU:
        id = CUSTOM_OBJECT_ID_EQ_SHIELD_DEKU;
        *dl = CUSTOM_OBJECT_EQ_SHIELD_DEKU_1;
        break;
    case MM_SHIELD_HYLIAN:
        id = CUSTOM_OBJECT_ID_EQ_SHEATH_SHIELD_HYLIAN_ADULT;
        *dl = CUSTOM_OBJECT_EQ_SHEATH_SHIELD_HYLIAN_ADULT_0;
        break;
    default:
        *obj = NULL;
        *dl = *(u32*)(0x801c00ac + (link->currentShield - 1) * 8);      /* kLinkHumanShieldsDLs */
        return *dl != 0;
    }
#endif
    *obj = comboGetObject(id);
    return *obj != NULL;
}

/* How far a display list's points reach, from its G_VTX commands (F3DEX2). obj: segment 0x0a; six: segment 6 */
static inline __attribute__((unused)) void Gear_Bounds(u32 dl, const void* obj, const void* six, Vec3f* lo, Vec3f* hi, int deep)
{
    const u32* g;
    const s16* v;
    const u8* base;
    u32 to;
    int n;

    base = (dl >> 24) == 0x0a ? obj : (dl >> 24) == 0x06 ? six : NULL;
    if (!base)
        return;
    g = (const u32*)(base + (dl & 0xffffff));
    for (int i = 0; i < 400; ++i, g += 2)
    {
        to = g[1];
        switch (g[0] >> 24)
        {
        case G_ENDDL & 0xff:
            return;
        case G_DL & 0xff:
            if (deep < 3)
                Gear_Bounds(to, obj, six, lo, hi, deep + 1);
            if ((g[0] >> 16) & 0xff)
                return;
            break;
        case G_VTX & 0xff:
            base = (to >> 24) == 0x0a ? obj : (to >> 24) == 0x06 ? six : NULL;
            if (!base)
                break;
            v = (const s16*)(base + (to & 0xffffff));
            n = (g[0] >> 12) & 0xff;
            for (; n > 0; --n, v += 8)
            {
                lo->x = v[0] < lo->x ? v[0] : lo->x;
                lo->y = v[1] < lo->y ? v[1] : lo->y;
                lo->z = v[2] < lo->z ? v[2] : lo->z;
                hi->x = v[0] > hi->x ? v[0] : hi->x;
                hi->y = v[1] > hi->y ? v[1] : hi->y;
                hi->z = v[2] > hi->z ? v[2] : hi->z;
            }
            break;
        }
    }
}

/* It, flat on the frame's ground, its middle at the origin */
static inline __attribute__((unused)) void Gear_DrawShield(PlayState* play, const MtxF* f, void* obj, u32 dl, const void* six)
{
    Vec3f lo = { 30000.f, 30000.f, 30000.f };
    Vec3f hi = { -30000.f, -30000.f, -30000.f };
    Vec3f size;

    Gear_Bounds(dl, obj, six, &lo, &hi, 0);
    if (lo.x > hi.x)
        return;
    size.x = hi.x - lo.x;
    size.y = hi.y - lo.y;
    size.z = hi.z - lo.z;
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    /* Its thinnest side up */
    if (size.x <= size.y && size.x <= size.z)
        Matrix_RotateZS(0x4000, MTXMODE_APPLY);
    else if (size.z <= size.y)
        Matrix_RotateXS(-0x4000, MTXMODE_APPLY);
    Matrix_Translate(-(lo.x + hi.x) * 0.5f, -(lo.y + hi.y) * 0.5f, -(lo.z + hi.z) * 0.5f, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (obj)
    {
        gSPSegment(POLY_OPA_DISP++, 0x0a, obj);
    }
    gSPDisplayList(POLY_OPA_DISP++, dl);
    Matrix_Pop();
    CLOSE_DISPS();
}

#endif
