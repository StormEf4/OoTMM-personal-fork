#include <combo.h>
#include <combo/item.h>
#include <combo/gun.h>

void EnHy_GiveItem(Actor* actor, PlayState* play, s16 gi, float a, float b)
{
    int npc;

    npc = -1;
    if (gi == GI_OOT_HEART_PIECE)
        npc = NPC_OOT_DOG_LADY;
    comboGiveItemNpc(actor, play, gi, npc, a, b);
}

PATCH_CALL(0x80ae5138, EnHy_GiveItem);
PATCH_CALL(0x80ae6e84, EnHy_GiveItem);

static s32 EnHy_PlayerHasSpecificBottle(u8 bottleItem)
{
    s32 slot;

    for (slot = ITS_OOT_BOTTLE; slot <= ITS_OOT_BOTTLE4; slot++) {
        if (gSaveContext.save.info.inventory.items[slot] == bottleItem) {
            return true;
        }
    }

    if (gOotExtraItems.bottleAdultSlot == bottleItem || gOotExtraItems.bottleChildSlot == bottleItem)
    {
        return true;
    }

    return false;
}

static s8 sExchangingItemId = -1;

void EnHy_OfferBuyBottledItem(Actor* this, PlayState* play)
{
    Player* player = GET_PLAYER(play);

    if ((this->params & 0x7f) == 5) /* ENHY_TYPE_BEGGAR */
    {
        if (!EnHy_PlayerHasSpecificBottle(ITEM_OOT_BLUE_FIRE)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_BUGS)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_FISH)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_MAGIC_MUSHROOM)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_CHATEAU)
            /* && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_GOLD_DUST) */
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_SPRING_WATER)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_SPRING_WATER_HOT)
            && !EnHy_PlayerHasSpecificBottle(ITEM_OOT_ZORA_EGG))
        {
            switch (Actor_GetPlayerExchangeItemId(play))
            {
            case EXCH_ITEM_BOTTLE_POE:
            case EXCH_ITEM_BOTTLE_BIG_POE:
            case EXCH_ITEM_BOTTLE_RUTOS_LETTER:
            case EXCH_CUSTOM_ITEM_DEKU_PRINCESS:
            case EXCH_CUSTOM_ITEM_SEAHORSE:
            case EXCH_CUSTOM_ITEM_GOLD_DUST: /* TODO can we remove this and force gold dust renewable? */
                this->messageId = 0x70EF;
                break;

            default:
                if (Player_GetMask(play) == 0) /* PLAYER_MASK_NONE */
                {
                    /* Fork: with the Gun, he offers bullets (0x700C becomes the offer, see EnHy_TalkedTo) */
                    this->messageId = Gun_IsOwned() ? 0x700C : 0x70ED;
                }
                break;
            }
        }
        else
        {
            s8 exchangingItemId = Actor_GetPlayerExchangeItemId(play);
            switch (exchangingItemId)
            {
            /* Set all valid sales to 0x70f0 and handle each later */
            case EXCH_ITEM_BOTTLE_BLUE_FIRE:
            case EXCH_ITEM_BOTTLE_FISH:
            case EXCH_ITEM_BOTTLE_BUG:
            case EXCH_CUSTOM_ITEM_MAGIC_MUSHROOM:
            case EXCH_CUSTOM_ITEM_CHATEAU:
            /* case EXCH_CUSTOM_ITEM_GOLD_DUST: */
            case EXCH_CUSTOM_ITEM_SPRING_WATER:
            case EXCH_CUSTOM_ITEM_SPRING_WATER_HOT:
            case EXCH_CUSTOM_ITEM_ZORA_EGG:
                this->messageId = 0x70F0;
                sExchangingItemId = exchangingItemId;
                break;

            default:
                sExchangingItemId = -1;
                if (Player_GetMask(play) == 0) /* PLAYER_MASK_NONE */
                {
                    this->messageId = 0x700C;
                }
                break;
            }
        }

        player->actor.messageId = this->messageId;
    }
}

PATCH_FUNC(0x80ae6178, EnHy_OfferBuyBottledItem)

void EnHy_ExchangeItemForRupees()
{
    s16 rupees;
    switch (sExchangingItemId)
    {
        case EXCH_ITEM_BOTTLE_BLUE_FIRE:
            rupees = 150;
            break;
        case EXCH_ITEM_BOTTLE_FISH:
            rupees = 100;
            break;
        case EXCH_ITEM_BOTTLE_BUG:
            rupees = 50;
            break;
        case EXCH_CUSTOM_ITEM_MAGIC_MUSHROOM:
            rupees = 5;
            break;
        /* case EXCH_CUSTOM_ITEM_GOLD_DUST:  */
        case EXCH_CUSTOM_ITEM_CHATEAU:
            rupees = 200;
            break;

        case EXCH_CUSTOM_ITEM_SPRING_WATER:
        case EXCH_CUSTOM_ITEM_SPRING_WATER_HOT:
        case EXCH_CUSTOM_ITEM_ZORA_EGG:
            rupees = 20;
            break;
        default:
            rupees = 0;
            break;
    }

    if (rupees)
    {
        AddRupees(rupees);
    }
}

PATCH_CALL(0x80ae5c1c, EnHy_ExchangeItemForRupees)

/*
 * Fork: once Link owns the Gun, the kneeling beggar in the Market also sells bullets, always 10 for 80 Rupees
 * (never shuffled or repriced). When Link talks to him (A, no bottle presented, no mask), his text is 0x700C and it
 * becomes the offer (EnHy_OfferBuyBottledItem picks 0x700C instead of 0x70ED once Link owns the Gun). Selling him
 * bottles by presenting them is unchanged.
 */
#define ENHY_TEXT_BEGGAR 0x700C

static u8 sBulletOffer;

s32 Npc_UpdateTalking(PlayState* play, Actor* actor, s16* talkState, f32 interactRange, void* getTextId, void* updateTalkState);

void EnHy_TalkedTo(Actor* this, PlayState* play, s16 textId)
{
    char* b;

    sBulletOffer = 0;
    if (textId != ENHY_TEXT_BEGGAR || (this->params & 0x7f) != 5 || !Gun_IsOwned())
        return;

    sBulletOffer = 1;
    b = play->msgCtx.font.msgBuf;
    comboTextAppendHeader(&b);
    comboTextAppendStr(&b, "Psst... I've got bullets for that" TEXT_NL "gun of yours. " TEXT_COLOR_RED "10 bullets" TEXT_CZ " for " TEXT_COLOR_RED "80 Rupees");
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, "?" TEXT_NL TEXT_COLOR_GREEN TEXT_CHOICE2 "Buy" TEXT_NL "No thanks" TEXT_END);
}

static void EnHy_BulletOfferUpdate(PlayState* play)
{
    char* b;

    if (play->msgCtx.textId != ENHY_TEXT_BEGGAR)
    {
        sBulletOffer = 0;
        return;
    }
    if (Message_GetState(&play->msgCtx) != 4 || !Message_ShouldAdvance(play))
        return;
    sBulletOffer = 0;
    if (play->msgCtx.choiceIndex != 0)
    {
        Message_Close(play);
        return;
    }

    DisplayTextBox2(play, 0x85);
    if (Gun_Bullets() >= GUN_BULLETS_MAX)
    {
        comboTextMessageCantBuy(play, 0);
        return;
    }
    if (gSave.info.playerData.rupees < GUN_BULLETS_PRICE)
    {
        comboTextMessageNoRupees(play, 0);
        return;
    }
    AddRupeesRaw(-GUN_BULLETS_PRICE);
    Gun_AddBullets(GUN_BULLETS_SHOP);
    PlaySound(NA_SE_SY_GET_ITEM);
    b = play->msgCtx.font.msgBuf;
    comboTextAppendHeader(&b);
    comboTextAppendStr(&b, "Heh heh... pleasure doing" TEXT_NL "business. Here are your " TEXT_COLOR_RED "bullets");
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, "." TEXT_END);
}

s32 EnHy_UpdateTalking(PlayState* play, Actor* actor, s16* talkState, f32 interactRange, void* getTextId, void* updateTalkState)
{
    s32 ret;

    ret = Npc_UpdateTalking(play, actor, talkState, interactRange, getTextId, updateTalkState);
    if (sBulletOffer && (actor->params & 0x7f) == 5)
        EnHy_BulletOfferUpdate(play);
    return ret;
}

PATCH_CALL(0x80ae6404, EnHy_UpdateTalking);
