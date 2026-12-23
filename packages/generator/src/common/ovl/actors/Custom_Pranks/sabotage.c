/*
 * Fork: Rupee Sabotage Shop (Custom > Versus > "Rupee Sabotage Shop"): the
 * shop itself, in the Versus module (see pranks.c next to this file).
 *
 * Buying an effect sends it through the multiplayer client as a WAL item
 * entry for SABOTAGE_TO (multi.c, Multi_SendVersus). Every other player in
 * the session gets it in Sabotage_Receive: a text box says who sent what, then
 * the effect hits. Trap effects reuse upstream's traps (traps.c), the others
 * are run here from Sabotage_Update, every frame before Play_Main.
 *
 * The settings (gSabotageConfig) and the page order of the pause menu
 * (Sabotage_MenuNext) stay in the payload: src/common/sabotage.c.
 *
 * Notes: docs/custom/sabotage-shop.md.
 */
#include <combo.h>
#include <combo/actor.h>
#include <combo/config.h>
#include <combo/context.h>
#include <combo/global.h>
#include <combo/item.h>
#include <combo/math.h>
#include <combo/menu.h>
#include <combo/message.h>
#include <combo/multi.h>
#include <combo/player.h>
#include <combo/pranks.h>
#include <combo/rand.h>
#include <combo/sabotage.h>
#include <combo/text.h>
#include <combo/traps.h>
#include "page.h"

#define ROWS            8       /* Effect rows on the page, a status line follows */
#define REVERSE_FRAMES  (20 * 20)
#define STATUS_FRAMES   40

enum
{
    STATUS_READY,
    STATUS_SENT,
    STATUS_POOR,
    STATUS_OFFLINE,
    STATUS_WAIT,
};

static const char* const kStatusText[] = {
    "A: Buy",
    "Sent!",
    "Not enough rupees",
    "Client not connected",
    "Ready in",
};

typedef struct
{
    const char* name;
    u8          price;
    u8          trap;   /* TRAP_* for trap effects, 0xff otherwise */
    u8          count;  /* Traps to queue */
}
SabotageEffect;

static const SabotageEffect kSabotageEffects[SABOTAGE_MAX] = {
    [SABOTAGE_ICE]          = { "Ice Trap",         30, TRAP_ICE,        1 },
    [SABOTAGE_FIRE]         = { "Fire Trap",        40, TRAP_FIRE,       1 },
    [SABOTAGE_SHOCK]        = { "Shock Trap",       40, TRAP_SHOCK,      1 },
    [SABOTAGE_KNOCKBACK]    = { "Knockback Trap",   20, TRAP_KNOCKBACK,  1 },
    [SABOTAGE_ANTI_MAGIC]   = { "Anti-Magic Trap",  30, TRAP_ANTI_MAGIC, 1 },
    [SABOTAGE_RUPEES]       = { "Rupee Thief",      30, TRAP_RUPOOR,     5 },
    [SABOTAGE_BOMBS]        = { "Bomb Drop",        50, 0xff,            0 },
    [SABOTAGE_REVERSE]      = { "Reverse Controls", 60, 0xff,            0 },
    [SABOTAGE_AMBUSH]       = { "Enemy Ambush",     80, 0xff,            0 },
    [SABOTAGE_DRAIN]        = { "Drain Trap",       99, TRAP_DRAIN,      1 },
};

static struct
{
    u8  pending[SABOTAGE_MAX]; /* Effects waiting to hit us (non-trap ones) */
    u16 reverseTimer;
    u16 cooldown;
    u8  status;
    u8  statusTimer;
    u8  sel;
    u8  delay;
}
sState;

static int __attribute__((noinline)) Sabotage_List(u8* out)
{
    int count;

    count = 0;
    for (int i = 0; i < SABOTAGE_MAX; ++i)
    {
        if (gSabotageConfig.effects & (1 << i))
            out[count++] = i;
    }
    return count;
}

static int __attribute__((noinline)) Sabotage_Price(int effect)
{
    int price;

    price = kSabotageEffects[effect].price * gSabotageConfig.priceScale / 100;
    return price > 999 ? 999 : price;
}

static void Sabotage_Buy(int effect)
{
    int price;
    u8 status;

    price = Sabotage_Price(effect);
    if (sState.cooldown)
        status = STATUS_WAIT;
    else if (gSave.info.playerData.rupees < price)
        status = STATUS_POOR;
    else if (!Multi_SendVersus(SABOTAGE_TO, 0, effect, 0, ((u32)SABOTAGE_KEY_MAGIC << 24) | Multi_SabotageId()))
        status = STATUS_OFFLINE;
    else
    {
        gSave.info.playerData.rupees -= price;
        sState.cooldown = gSabotageConfig.cooldown * 20;
        status = STATUS_SENT;
    }

    sState.status = status;
    sState.statusTimer = STATUS_FRAMES;
    PlaySound(status == STATUS_SENT ? 0x4808 : 0x4806);
}

void Sabotage_MenuUpdate(PlayState* play)
{
    u8 list[SABOTAGE_MAX];
    int count;
    int stickY;
    int sel;

    count = Sabotage_List(list);
    if (!count)
        return;
    sel = sState.sel;
    if (sel >= count)
        sel = count - 1;

    if (sState.delay)
        sState.delay--;
    else
    {
        stickY = play->state.input[0].cur.stick_y;
        if ((stickY > 64 && sel > 0) || (stickY < -64 && sel < count - 1))
        {
            sel += (stickY > 0) ? -1 : 1;
            sState.delay = 3;
            PlaySound(0x4809);
        }
    }
    sState.sel = sel;

    if (play->state.input[0].press.button & A_BUTTON)
        Sabotage_Buy(list[sel]);
}

#define SHOP_ACCENT     0xa03050ff

void Sabotage_MenuDraw(PlayState* play)
{
    static const u32 kStatusColor[] = { PAGE_WHITE, PAGE_GREEN, PAGE_RED, PAGE_RED, PAGE_GOLD };
    u8 list[SABOTAGE_MAX];
    int count;
    int top;
    int more;
    int index;
    int price;
    int selected;
    int poor;
    int y;
    int status;

    count = Sabotage_List(list);
    top = (sState.sel >= ROWS) ? sState.sel - (ROWS - 1) : 0;
    more = top + ROWS < count;

    /* The rupees to spend, in the title's band */
    Page_Begin(play, "Sabotage Shop", PAGE_ICON_SKULL, SHOP_ACCENT);
    Page_Icon(play, PAGE_ICON_RUPEE, PAGE_RIGHT - 42, 57, PAGE_WHITE);
    Page_Num(play, gSave.info.playerData.rupees, PAGE_RIGHT - 5, 57, PAGE_WHITE);

    /* The rows, their icons, their prices' Rupees, then the text */
    if (count > ROWS)
        count = ROWS;
    for (int layer = 0; layer < 4; ++layer)
    {
        y = 42;
        for (int i = 0; i < count; ++i, y -= PAGE_ROW)
        {
            index = list[top + i];
            price = Sabotage_Price(index);
            selected = top + i == sState.sel;
            poor = gSave.info.playerData.rupees < price;
            switch (layer)
            {
            case 0:
                Page_Row(play, PAGE_LEFT + 4, y, PAGE_W - 8, selected, SHOP_ACCENT);
                break;
            case 1:
                Page_Icon(play, PAGE_ICON_ICE + index, PAGE_LEFT + 9, y, poor ? 0x909090ff : PAGE_WHITE);
                break;
            case 2:
                Page_Icon(play, PAGE_ICON_RUPEE, PAGE_RIGHT - 46, y, poor ? 0x909090ff : PAGE_WHITE);
                break;
            case 3:
                if (selected)
                    Page_StrBand(play, kSabotageEffects[index].name, PAGE_LEFT + 25, y, poor ? PAGE_DIM : PAGE_GOLD);
                else
                    Page_Str(play, kSabotageEffects[index].name, PAGE_LEFT + 25, y, poor ? PAGE_DIM : PAGE_WHITE);
                Page_Num(play, price, PAGE_RIGHT - 9, y, poor ? PAGE_RED : PAGE_WHITE);
                break;
            }
        }
    }
    /* More of them above or below */
    if (top > 0)
        Page_Str(play, "^", PAGE_RIGHT - 60, 42, PAGE_GOLD);
    if (more)
        Page_Str(play, "v", PAGE_RIGHT - 60, 42 - PAGE_ROW * (ROWS - 1), PAGE_GOLD);

    /* Status line */
    y = 42 - PAGE_ROW * ROWS;
    if (sState.statusTimer && sState.status != STATUS_WAIT)
        status = sState.status;
    else if (sState.cooldown)
        status = STATUS_WAIT;
    else
        status = gComboCtx.isMultiConnected ? STATUS_READY : STATUS_OFFLINE;
    Page_Status(play, kStatusText[status], y - 1, kStatusColor[status]);
    if (status == STATUS_WAIT)
        Page_Num(play, (sState.cooldown + 19) / 20, PAGE_LEFT + 6 + 12 * 8, y - 2, PAGE_WHITE);
    Page_End(play);
}

int Sabotage_Receive(PlayState* play, u16 effect, u32 key, u8 from, const u8* name)
{
    const SabotageEffect* e;
    char* b;
    char* start;
    char sender[9];

    if (!Config_Flag(CFG_CUSTOM_SABOTAGE_SHOP) || (key >> 24) != SABOTAGE_KEY_MAGIC || effect >= SABOTAGE_MAX)
        return 1;

    /* Our own purchase coming back */
    if (from == Multi_WorldID() && (key & 0xffffff) == Multi_SabotageId())
        return 1;

    if (!play || play->pauseCtx.state || !Item_SafeToReceive(play) || g.decoysCount)
        return 0;

    /* Queue the effect: traps run from traps.c once Link is free, the rest from Sabotage_Update */
    e = &kSabotageEffects[effect];
    if (e->trap != 0xff)
    {
        for (int i = 0; i < e->count; ++i)
        {
            if (gSharedCustomSave.traps[e->trap] < 255)
                gSharedCustomSave.traps[e->trap]++;
        }
    }
    else if (sState.pending[effect] < 255)
        sState.pending[effect]++;

    /* Tell who did it */
    memcpy(sender, name, 8);
    sender[8] = 0;
    Message_StartBlocking(play);
#if defined(GAME_OOT)
    b = play->msgCtx.font.msgBuf;
#else
    b = play->msgCtx.font.textBuffer.schar;
#endif
    comboTextAppendHeader(&b);
    start = b;
    comboTextAppendStr(&b, TEXT_COLOR_YELLOW);
    comboTextAppendStr(&b, sender[0] ? sender : "Your rival");
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, " sabotaged you: " TEXT_COLOR_RED);
    comboTextAppendStr(&b, e->name);
    comboTextAppendClearColor(&b);
    comboTextAppendStr(&b, "!" TEXT_END);
    comboTextAutoLineBreaks(start);

    return 1;
}

static int __attribute__((noinline)) Sabotage_SpawnAround(PlayState* play, Player* link, s16 actorId, u16 params, int count, float radius, float height)
{
    int spawned;
    s16 angle;

    spawned = 0;
    angle = link->actor.shape.rot.y;
    for (int i = 0; i < count; ++i)
    {
        if (Actor_Spawn(&play->actorCtx, play, actorId,
            link->actor.world.pos.x + radius * Math_SinS(angle),
            link->actor.world.pos.y + height,
            link->actor.world.pos.z + radius * Math_CosS(angle),
            0, angle + 0x8000, 0, params))
        {
            spawned++;
        }
        angle += 0x5555;
    }
    return spawned;
}

static void Sabotage_Hit(PlayState* play, Player* link, int effect)
{
    switch (effect)
    {
    case SABOTAGE_REVERSE:
        sState.reverseTimer += REVERSE_FRAMES;
        return;
    case SABOTAGE_AMBUSH:
        /* A Wallmaster (its shadow follows Link, then it drops) or three
         * flying Keese, picked at random. Enemies can't spawn in cleared rooms
         * or without their soul, and MM only has their models where they
         * normally appear: try the other one, then drop bombs */
        for (int i = 0; i < 2; ++i)
        {
            if (((play->gameplayFrames ^ i) & 1)
                ? Sabotage_SpawnAround(play, link, ACTOR_EN_FIREFLY, 2, 3, 80.f, 60.f)
                : Sabotage_SpawnAround(play, link, ACTOR_EN_WALLMAS, 0, 1, 0.f, 0.f))
                return;
        }
        /* fallthrough */
    case SABOTAGE_BOMBS:
        Sabotage_SpawnAround(play, link, ACTOR_EN_BOM, 0, 3, 45.f, 30.f);
        return;
    }
}

static void __attribute__((noinline)) Sabotage_Flip(s8* v)
{
    *v = (*v == -128) ? 127 : -*v;
}

void Sabotage_Update(PlayState* play)
{
    Player* link;
    Input* input;

    if (!Config_Flag(CFG_CUSTOM_SABOTAGE_SHOP))
        return;

    if (sState.cooldown)
        sState.cooldown--;
    if (sState.statusTimer)
        sState.statusTimer--;

    if (play->pauseCtx.state)
        return;

    if (sState.reverseTimer && !Player_InCsMode(play))
    {
        sState.reverseTimer--;
        input = &play->state.input[0];
        for (int i = 0; i < 2; ++i)
        {
            Sabotage_Flip(&input->cur.stick_x + i);
            Sabotage_Flip(&input->rel.stick_x + i);
        }
    }

    if (!Item_SafeToReceive(play))
        return;
    link = GET_PLAYER(play);
    if (!link || (link->stateFlags1 & (PLAYER_ACTOR_STATE_CLIMB | PLAYER_ACTOR_STATE_DEATH | PLAYER_ACTOR_STATE_TALKING)))
        return;

    for (int i = SABOTAGE_BOMBS; i <= SABOTAGE_AMBUSH; ++i)
    {
        if (sState.pending[i])
        {
            sState.pending[i]--;
            Sabotage_Hit(play, link, i);
            return;
        }
    }
}
