#include <combo.h>
#include <combo/item.h>
#include <combo/inventory.h>
#include <combo/gun.h>
#include <combo/player.h>

#if defined(GAME_MM)
# define ITEM_SLINGSHOT_GUN_PAIR ITEM_MM_SLINGSHOT
#else
# define ITEM_SLINGSHOT_GUN_PAIR ITEM_OOT_SLINGSHOT
#endif

const u8 kOotTradeAdult[] = {
    ITEM_OOT_POCKET_EGG,
    ITEM_OOT_POCKET_CUCCO,
    ITEM_OOT_COJIRO,
    ITEM_OOT_ODD_MUSHROOM,
    ITEM_OOT_ODD_POTION,
    ITEM_OOT_POACHER_SAW,
    ITEM_OOT_GORON_SWORD_BROKEN,
    ITEM_OOT_PRESCRIPTION,
    ITEM_OOT_EYEBALL_FROG,
    ITEM_OOT_EYE_DROPS,
    ITEM_OOT_CLAIM_CHECK,
    ITEM_OOT_BOTTLE_EMPTY,
};

const u8 kOotTradeChild[] = {
    ITEM_OOT_WEIRD_EGG,
    ITEM_OOT_CHICKEN,
    ITEM_OOT_ZELDA_LETTER,
    ITEM_OOT_KEATON_MASK,
    ITEM_OOT_SKULL_MASK,
    ITEM_OOT_SPOOKY_MASK,
    ITEM_OOT_BUNNY_HOOD,
    ITEM_OOT_GORON_MASK,
    ITEM_OOT_ZORA_MASK,
    ITEM_OOT_GERUDO_MASK,
    ITEM_OOT_MASK_OF_TRUTH,
    ITEM_OOT_MASK_BLAST,
    ITEM_OOT_MASK_STONE,
    ITEM_OOT_MASK_KAMARO,
    ITEM_OOT_BOTTLE_EMPTY,
    ITEM_OOT_MASK_GIANT, /* Fork: Giant's Mask (OoT), XITEM_OOT_CHILD_MASK_GIANT */
};

const u8 kOotOcarina[] = {
    ITEM_OOT_OCARINA_FAIRY,
    ITEM_OOT_OCARINA_TIME,
};

const u8 kOotHookshot[] = {
    ITEM_OOT_HOOKSHOT,
    ITEM_OOT_LONGSHOT,
};

const u8 kOotBomb[] = {
    ITEM_OOT_BOMB,
    ITEM_OOT_POWDER_KEG,
};

const u8 kMmTrade1[] = {
    ITEM_MM_SPELL_FIRE,
    ITEM_MM_MOON_TEAR,
    ITEM_MM_DEED_LAND,
    ITEM_MM_DEED_SWAMP,
    ITEM_MM_DEED_MOUNTAIN,
    ITEM_MM_DEED_OCEAN,
};

const u8 kMmTrade2[] = {
    ITEM_MM_SPELL_WIND,
    ITEM_MM_BOOTS_IRON,
    ITEM_MM_TUNIC_GORON,
    ITEM_MM_ROOM_KEY,
    ITEM_MM_LETTER_TO_MAMA,
};

const u8 kMmTrade3[] = {
    ITEM_MM_SPELL_LOVE,
    ITEM_MM_BOOTS_HOVER,
    ITEM_MM_TUNIC_ZORA,
    ITEM_MM_LETTER_TO_KAFEI,
    ITEM_MM_PENDANT_OF_MEMORIES,
};

const u8 kMmHookshot[] = {
    ITEM_MM_HOOKSHOT_SHORT,
    ITEM_MM_HOOKSHOT,
};

const u8 kMmOcarina[] = {
    ITEM_MM_OCARINA_FAIRY,
    ITEM_MM_OCARINA_OF_TIME,
};

const u8 kMmGFSHammer[] = {
    ITEM_MM_GREAT_FAIRY_SWORD,
    ITEM_MM_HAMMER,
};

const u8 kMmPictoBoom[] = {
    ITEM_MM_PICTOGRAPH_BOX,
    ITEM_MM_BOOMERANG,
};

#if defined(GAME_OOT)
u8 OotFormMaskAgeRequirement(u8 item)
{
    static const u16 ageless[] = {
        CFG_OOT_AGELESS_MASK_DEKU,
        CFG_OOT_AGELESS_MASK_GORON,
        CFG_OOT_AGELESS_MASK_ZORA,
        CFG_OOT_AGELESS_MASK_FIERCE_DEITY,
    };
    if (item >= ITEM_OOT_FORM_DEKU && item <= ITEM_OOT_FORM_FIERCE_DEITY &&
        !Config_Flag(ageless[item - ITEM_OOT_FORM_DEKU]))
        return AGE_CHILD;
    return 9;
}

static const u8 kOotFireSlot[] = { ITEM_OOT_SPELL_FIRE, ITEM_OOT_FORM_DEKU };
static const u8 kOotWindSlot[] = { ITEM_OOT_SPELL_WIND, ITEM_OOT_FORM_GORON };
static const u8 kOotLoveSlot[] = { ITEM_OOT_SPELL_LOVE, ITEM_OOT_FORM_ZORA, ITEM_OOT_FORM_FIERCE_DEITY };
#endif

const u8 kOotHammerGFS[] = {
    ITEM_OOT_HAMMER,
    ITEM_OOT_GREAT_FAIRY_SWORD,
};

const u8 kMmBowSlingshot[] = {
    ITEM_MM_BOW,
    ITEM_MM_SLINGSHOT,
    ITEM_MM_GUN, /* Fork: the Gun */
};

/* Fork: the Gun shares the slingshot slot in OoT */
const u8 kOotSlingshotGun[] = {
    ITEM_OOT_SLINGSHOT,
    ITEM_OOT_GUN,
};

const u8 kMmStoneGerudoSkull[] = {
    ITEM_MM_MASK_STONE,
    ITEM_MM_MASK_GERUDO,
    ITEM_MM_MASK_SKULL,
};

const u8 kMmGibdoSpooky[] = {
    ITEM_MM_MASK_GIBDO,
    ITEM_MM_MASK_SPOOKY,
};

const u8 kMmFierceDeityAdult[] = {
    ITEM_MM_MASK_FIERCE_DEITY,
    ITEM_MM_MASK_ADULT,
};

/* Return value is used to index gVertex */
s32 comboGetSlotExtras(u32 slot, u8** outItemPtr, u32* outFlags, const u8** outTable, u32* outTableSize)
{
    s32 result = -1;
    *outItemPtr = gSave.info.inventory.items + slot;
    switch (slot)
    {
#if defined(GAME_MM)
    case ITS_MM_TRADE1:
        *outFlags = gMmExtraTrade.trade1;
        *outTable = kMmTrade1;
        *outTableSize = ARRAY_COUNT(kMmTrade1);
        result = 0;
        break;
    case ITS_MM_TRADE2:
        *outFlags = gMmExtraTrade.trade2;
        *outTable = kMmTrade2;
        *outTableSize = ARRAY_COUNT(kMmTrade2);
        result = 1;
        break;
    case ITS_MM_TRADE3:
        *outFlags = gMmExtraTrade.trade3;
        *outTable = kMmTrade3;
        *outTableSize = ARRAY_COUNT(kMmTrade3);
        result = 2;
        break;
    case ITS_MM_HOOKSHOT:
        *outFlags = gMmExtraItems.hookshot;
        *outTable = kMmHookshot;
        *outTableSize = ARRAY_COUNT(kMmHookshot);
        result = 3;
        break;
    case ITS_MM_OCARINA:
        *outFlags = gMmExtraItems.ocarina;
        *outTable = kMmOcarina;
        *outTableSize = ARRAY_COUNT(kMmOcarina);
        result = 4;
        break;
    case ITS_MM_GREAT_FAIRY_SWORD:
        *outFlags = gMmExtraItems.hammerGFS;
        *outTable = kMmGFSHammer;
        *outTableSize = ARRAY_COUNT(kMmGFSHammer);
        result = 5;
        break;
    case ITS_MM_PICTOBOX:
        *outFlags = gMmExtraItems.boomPicto;
        *outTable = kMmPictoBoom;
        *outTableSize = ARRAY_COUNT(kMmPictoBoom);
        result = 6;
        break;
    case ITS_MM_BOW:
        *outFlags = gMmExtraItems.bowSlingshot | (Gun_IsOwned() ? 4 : 0);
        *outTable = kMmBowSlingshot;
        *outTableSize = ARRAY_COUNT(kMmBowSlingshot);
        result = 7;
        break;
    case ITS_MM_MASK_STONE:
        *outFlags = gMmExtraItems.stoneGerudoSkull;
        *outTable = kMmStoneGerudoSkull;
        *outTableSize = ARRAY_COUNT(kMmStoneGerudoSkull);
        result = 8;
        break;
    case ITS_MM_MASK_GIBDO:
        *outFlags = gMmExtraItems.gibdoSpooky;
        *outTable = kMmGibdoSpooky;
        *outTableSize = ARRAY_COUNT(kMmGibdoSpooky);
        result = 9;
        break;
    case ITS_MM_MASK_FIERCE_DEITY:
        *outFlags = gMmExtraItems.fierceDeityAdult;
        *outTable = kMmFierceDeityAdult;
        *outTableSize = ARRAY_COUNT(kMmFierceDeityAdult);
        result = 10;
        break;
#else
    case ITS_OOT_TRADE_ADULT:
        *outFlags = gOotExtraTrade.adult;
        *outTable = kOotTradeAdult;
        *outTableSize = ARRAY_COUNT(kOotTradeAdult);
        result = 0;
        break;
    case ITS_OOT_TRADE_CHILD:
        *outFlags = OotTradeChild_GetFlags();
        *outTable = kOotTradeChild;
        *outTableSize = ARRAY_COUNT(kOotTradeChild);
        result = 1;
        break;
    case ITS_OOT_HOOKSHOT:
        *outFlags = gOotExtraItems.hookshot;
        *outTable = kOotHookshot;
        *outTableSize = ARRAY_COUNT(kOotHookshot);
        result = 2;
        break;
    case ITS_OOT_OCARINA:
        *outFlags = gOotExtraItems.ocarina;
        *outTable = kOotOcarina;
        *outTableSize = ARRAY_COUNT(kOotOcarina);
        result = 3;
        break;
    case ITS_OOT_BOMBS:
        *outFlags = gOotExtraItems.bombSlot;
        *outTable = kOotBomb;
        *outTableSize = ARRAY_COUNT(kOotBomb);
        result = 4;
        break;
    case ITS_OOT_SPELL_FIRE:
        *outFlags = gOotExtraAmmo.spellMaskSlots[0] | (**outItemPtr == ITEM_OOT_SPELL_FIRE);
        *outTable = kOotFireSlot;
        *outTableSize = ARRAY_COUNT(kOotFireSlot);
        result = 6;
        break;
    case ITS_OOT_SPELL_WIND:
        *outFlags = gOotExtraAmmo.spellMaskSlots[1] | (**outItemPtr == ITEM_OOT_SPELL_WIND);
        *outTable = kOotWindSlot;
        *outTableSize = ARRAY_COUNT(kOotWindSlot);
        result = 7;
        break;
    case ITS_OOT_SPELL_LOVE:
        *outFlags = gOotExtraAmmo.spellMaskSlots[2] | (**outItemPtr == ITEM_OOT_SPELL_LOVE);
        *outTable = kOotLoveSlot;
        *outTableSize = ARRAY_COUNT(kOotLoveSlot);
        result = 8;
        break;
    case ITS_OOT_HAMMER:
        *outFlags = gOotExtraItems.gfsHammer;
        *outTable = kOotHammerGFS;
        *outTableSize = ARRAY_COUNT(kOotHammerGFS);
        result = 5;
        break;
    case ITS_OOT_SLINGSHOT: /* Fork: the Gun */
        *outFlags = (gOotSave.info.inventory.upgrades.bulletBag ? 1 : 0) | (Gun_IsOwned() ? 2 : 0);
        *outTable = kOotSlingshotGun;
        *outTableSize = ARRAY_COUNT(kOotSlingshotGun);
        result = 6;
        break;
#endif
    default:
        return -1;
    }
    if (result >= 0)
    {
        s32 found = 0;
        u32 tableSize = *outTableSize;
        const u8* table = *outTable;
        u8 item = **outItemPtr;
#if defined (GAME_OOT)
        if ((slot == ITS_OOT_TRADE_ADULT || slot == ITS_OOT_TRADE_CHILD) && comboIsTradeBottleOot(item))
        {
            item = ITEM_OOT_BOTTLE_EMPTY;
        }
#endif
        for (int i = 0; i < tableSize; i++)
        {
            if (table[i] == item)
            {
                found = 1;
                break;
            }
        }
        if (!found)
        {
            return -1;
        }
    }
    return result;
}

#if defined(GAME_MM)
# define ITS_HOOKSHOT ITS_MM_HOOKSHOT
#else
# define ITS_HOOKSHOT ITS_OOT_HOOKSHOT
#endif

static s32 tableIndexOf(const u8* table, u32 tableSize, u8 item)
{
    for (u32 i = 0; i < tableSize; ++i)
    {
        if (table[i] == item)
            return i;
    }
    return -1;
}

/* Whether the pause menu should let the player cycle this slot */
int comboSlotCanToggle(u32 slot, u32 flags)
{
    if (popcount(flags) > 1)
        return 1;
    if (slot == ITS_HOOKSHOT && HookshotMagic_IsOwned())
        return 1;
    return 0;
}

void comboToggleSlot(u32 slot)
{
    u32 flags;
    const u8* table;
    u32 tableSize;
    u8* itemPtr;
    u8 oldItem;
    comboGetSlotExtras(slot, &itemPtr, &flags, &table, &tableSize);
    oldItem = *itemPtr;
    comboToggleTrade(itemPtr, flags, table, tableSize);

    /*
     * Fork: the Gun and the slingshot share an item action, so the game doesn't notice when the slot switches
     * between them while one is in Link's hand. Switch the held item too.
     */
    if (gPlay && (oldItem == ITEM_GUN || *itemPtr == ITEM_GUN) && (oldItem == ITEM_SLINGSHOT_GUN_PAIR || *itemPtr == ITEM_SLINGSHOT_GUN_PAIR))
    {
        Player* link = GET_PLAYER(gPlay);
        if (link->heldItemId == oldItem)
            link->heldItemId = *itemPtr;
    }

    /*
     * Magic Hookshot: the slot cycles Hookshot, Longshot, then the same items
     * in magic mode. Flip the mode every time the item cycle wraps around.
     */
    if (slot == ITS_HOOKSHOT && HookshotMagic_IsOwned())
    {
        if (tableIndexOf(table, tableSize, *itemPtr) <= tableIndexOf(table, tableSize, oldItem))
            HookshotMagic_Toggle();
    }

#if defined(GAME_MM)
    reloadSlotMm(gPlay, slot);
#else
    reloadSlotOot(gPlay, slot);
#endif
}

u8 comboGetNextTrade(u8 currentItem, u32 flags, const u8* table, u32 tableSize)
{
    int bitPos;
    int initialBitPos;
    /* We need to get the bit index of the current item */

#if defined (GAME_OOT)
    if (comboIsTradeBottleOot(currentItem))
    {
        currentItem = ITEM_OOT_BOTTLE_EMPTY;
    }
#endif

    bitPos = -1;
    for (u32 i = 0; i < tableSize; ++i)
    {
        if (currentItem == table[i])
        {
            bitPos = i;
            break;
        }
    }
    if (bitPos == -1)
    {
        return ITEM_NONE;
    }
    initialBitPos = bitPos;
    for (;;)
    {
        bitPos++;
        if (bitPos >= tableSize)
            bitPos = 0;
        if (flags & (1 << bitPos) || bitPos == initialBitPos)
        {
            u8 result = table[bitPos];
#if defined (GAME_OOT)
            if (comboIsTradeBottleOot(result))
            {
                result = table == kOotTradeAdult ? gOotExtraItems.bottleAdultSlot : gOotExtraItems.bottleChildSlot;
            }
#endif
            return result;
        }
    }
}

void comboToggleTrade(u8* slot, u32 flags, const u8* table, u32 tableSize)
{
#if defined (GAME_OOT)
    u8 oldItem = *slot;
    if (comboIsTradeBottleOot(oldItem))
    {
        if (table == kOotTradeAdult)
        {
            gOotExtraItems.bottleAdultSlot = oldItem;
        }
        else
        {
            gOotExtraItems.bottleChildSlot = oldItem;
        }
    }
#endif
    u8 newItem = comboGetNextTrade(*slot, flags, table, tableSize);
    if (newItem != ITEM_NONE)
        *slot = newItem;
}

s32 comboIsTradeBottleOot(u8 itemId)
{
    return (itemId >= ITEM_OOT_BOTTLE_EMPTY && itemId <= ITEM_OOT_POE) || (itemId >= ITEM_OOT_MAGIC_MUSHROOM && itemId <= ITEM_OOT_ZORA_EGG);
}
