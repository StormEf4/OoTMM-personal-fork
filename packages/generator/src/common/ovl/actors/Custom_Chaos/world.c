/*
 * Fork: Chaos Mode, the world: the items on the C buttons, health, magic,
 * rupees and ammo, what appears around Link, the enemies, the clock, and the
 * fairy's texts.
 *
 * The items on the C buttons are the one thing an effect changes in the save
 * only for a while (C-Button Carousel, Item Roulette): what they held is put
 * back whenever the player doesn't have control (the pause menu and some
 * text boxes can save, and a scene change can switch games) and when the
 * effect ends, then put on again once the player has control. The game
 * itself puts away an item in Link's hands that is no longer on a button.
 *
 * What appears is only spawned where the game already loaded its object:
 * loading an object in the middle of a scene isn't safe. Angry cuccos also
 * need a cucco of the scene to belong to (their code reads it).
 */
#include "chaos_local.h"
#include <combo/global.h>
#include <combo/text.h>
#include <combo/mask.h>

#define DROP_GREEN      0x00
#define DROP_BLUE       0x01
#define DROP_RED        0x02
#define DROP_HEART      0x03
#define DROP_HUGE       0x13            /* 200 Rupees, in both games */

#define FAIRY_HEAL_TIMED    2           /* EnElf: heals Link when he touches it, then flies off */
#define ARWING_ATTACK       1           /* OoT EnClearTag: an Arwing that shoots at Link (MM has none: Custom_Chaos_Dare/crossover.c) */
#define STALCHILD_RISE      0           /* EnSkb: rises from the ground and attacks (both games) */
#define NIW_PARAMS          0           /* EnAttackNiw has no params */

#define QUARTER_HEART   4
#define ONE_HEART       16
#define DAWN            0x4000          /* 6:00 */
#define DUSK            0xc000          /* 18:00 */
#define HOUR            0xaab           /* One hour on the clock */
#define FLIP_EARLY      0x20            /* MM Day/Night Flip: this much before 18:00 or 6:00 (about half a second) */

#define MAX_ENEMIES     48
#define TEXT_QUEUE      2
#define TEXT_WAIT_FRAMES (10 * FPS)     /* How long to wait for the fairy before using a plain text box */
#define CAROUSEL_STEP   (3 * FPS)
#define ROULETTE_STEP   (5 * FPS)
#define SLOT_EMPTY      0xff

#if defined(GAME_OOT)
# define BTN_ITEM(i)        (gSave.info.equips.buttonItems[i])
# define C_SLOT(i)          (gSave.info.equips.cButtonSlots[(i) - 1])
# define CUR_B              (gSave.info.equips.buttonItems[0])
# define ITEM_SLOTS         24
# define CLOCK              (gSave.dayTime)
# define CLOCK_EXTRA        9           /* Fast Clock: ten times faster */
# define COLOR_BLUE         0           /* Actor_SetColorFilter's colors */
# define COLOR_GRAY         ((s16)0x8000)
# define REDEAD_PARAMS      0x0001      /* REDEAD_TYPE_DEFAULT */
# define FAIRY_TEXT_ID      0x0140      /* A Navi text: black box at the bottom, replaced once it opens */
# define FAIRY_ACTOR(link)  ((link)->naviActor)
# define FAIRY_TEXT(link)   ((link)->naviTextId)
# define MSG_BUFFER(play)   ((play)->msgCtx.font.msgBuf)
# define MSG_TEXT_ID(play)  ((play)->msgCtx.textId)
# define MSG_ACTOR(play)    ((play)->msgCtx.talkActor)
#else
# define BTN_ITEM(i)        (gSave.info.itemEquips.buttonItems[0][i])
# define C_SLOT(i)          (gSave.info.itemEquips.cButtonSlots[0][i])
# define CUR_B              (gSave.info.itemEquips.buttonItems[CUR_FORM][0])
# define ITEM_SLOTS         48          /* Items, then masks */
# define CLOCK              (gSave.time)
# define CLOCK_EXTRA        3           /* Fast Clock: four times faster, or the three days go by in no time */
# define COLOR_BLUE         0
# define COLOR_GRAY         0x8000
# define REDEAD_PARAMS      0x7f01      /* No switch flag, a regular ReDead */
# define SWORD_DEITY        0x50        /* ITEM_SWORD_DEITY: Fierce Deity's sword */
# define FAIRY_TEXT_ID      0x0224      /* A Tatl text: black box, replaced once it opens */
# define FAIRY_ACTOR(link)  ((link)->tatlActor)
# define FAIRY_TEXT(link)   ((link)->tatlTextId)
# define MSG_BUFFER(play)   ((play)->msgCtx.font.textBuffer.schar)
# define MSG_TEXT_ID(play)  ((play)->msgCtx.currentTextId)
# define MSG_ACTOR(play)    ((play)->msgCtx.unkActor)
#endif

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      max;            /* Enemy Heal: the most health it was seen with */
    u8      seen;
}
WorldEnemy;

typedef struct
{
    Actor*          actor;
    DamageTable*    table;  /* Its own, put back when Iron Enemies ends */
}
WorldIron;

static struct
{
    /* The C buttons */
    u8          applied;            /* They hold what the effect wants */
    u8          baseSlot[4];        /* What they held before ([1] to [3]) */
    u8          carousel;           /* How far the items turned */
    u16         itemsTimer;         /* Frames to the next turn or roll */

    /* Health */
    s16         oneHeartMissing;
    u16         drainTimer;
    u16         regenTimer;
    u8          magicTimer;
    u8          rupeeTimer;

    /* Enemies */
    WorldEnemy  seen[MAX_ENEMIES];
    u8          seenCount;
    WorldIron   iron[MAX_ENEMIES];
    u8          ironCount;
    Actor*      sized[MAX_ENEMIES];
    Vec3f       sizedScale[MAX_ENEMIES];
    u8          sizedCount;

    /* The clock */
    u16         lastClock;
    u8          clockSeen;

    /* The fairy's texts */
    const char* texts[TEXT_QUEUE];
    u8          textCount;
    u16         textWait;
    u16         tipTimer;
}
sWorld;

/* Enemies hit while Iron Enemies runs: no damage, no effect */
static DamageTable sIronTable;

static const char* const kTips[] = {
    "Did you know? Pressing A does things.",
    "Tip: If you get lost, try not being lost.",
    "Hint: The enemies are the ones attacking you.",
    "Fun fact: Hearts are good. Losing them is bad.",
    "Tip: You can't fall into a pit if you don't walk into it.",
    "Did you know? Rupees are worth money!",
    "Hint: Swinging your sword at things sometimes hurts them.",
    "Tip: Walking forward gets you places. Most of the time.",
    "Pro tip: Don't die.",
    "Did you know? Water is wet.",
    "Did you know? Cuccos never forget.",
    "Hint: The bar at the top fills up. Then something happens.",
#if defined(GAME_OOT)
    "Tip: Ganondorf is the bad guy. Probably.",
#else
    "Tip: The moon is getting closer. Just so you know.",
#endif
};

static const char* const kInsults[] = {
    "Are you even trying?",
    "Even the chickens are laughing at you.",
    "I've seen Deku Scrubs with better aim.",
    "Wow. Just... wow.",
    "Is this your first time holding a controller?",
    "That was embarrassing. For both of us.",
    "I'd help, but I don't think it would matter.",
    "You fight like a Keese with a headache.",
#if defined(GAME_OOT)
    "Maybe the Great Deku Tree picked the wrong kid.",
#else
    "No wonder the Skull Kid keeps winning.",
#endif
};

/*
 * Helpers
 */
static int World_IsSword(u8 item)
{
#if defined(GAME_OOT)
    return item == ITEM_OOT_SWORD_KOKIRI || item == ITEM_OOT_SWORD_MASTER || item == ITEM_OOT_SWORD_KNIFE_BIGGORON || item == ITEM_OOT_SWORD_KNIFE_BROKEN;
#else
    return (item >= ITEM_MM_SWORD_KOKIRI && item <= SWORD_DEITY) || (item >= ITEM_MM_SWORD_MASTER && item <= ITEM_MM_SWORD_BIGGORON);
#endif
}

static int World_Allowed(int effect)
{
    return (gChaosState.config.effects[effect >> 5] >> (effect & 31)) & 1;
}

static void World_Trap(int trap)
{
    if (gSharedCustomSave.traps[trap] < 255)
        gSharedCustomSave.traps[trap]++;
}

static Actor* World_Spawn(PlayState* play, s16 id, f32 x, f32 y, f32 z, s16 yaw, u16 params)
{
    return Actor_Spawn(&play->actorCtx, play, id, x, y, z, 0, yaw, 0, params);
}

/* `count` actors in a circle around Link, facing him */
static int World_SpawnAround(PlayState* play, Player* link, s16 id, u16 params, int count, f32 radius, f32 height)
{
    int spawned;
    s16 angle;

    spawned = 0;
    angle = link->actor.shape.rot.y;
    for (int i = 0; i < count; ++i)
    {
        if (World_Spawn(play, id,
            link->actor.world.pos.x + radius * Math_SinS(angle),
            link->actor.world.pos.y + height,
            link->actor.world.pos.z + radius * Math_CosS(angle),
            angle + 0x8000, params))
        {
            spawned++;
        }
        angle += 0x10000 / count;
    }
    return spawned;
}

/* One actor at `dist` from Link, in the direction he faces turned by `turn` */
static Actor* World_SpawnNear(PlayState* play, Player* link, s16 id, u16 params, f32 dist, s16 turn, f32 height)
{
    s16 angle;

    angle = link->actor.shape.rot.y + turn;
    return World_Spawn(play, id,
        link->actor.world.pos.x + dist * Math_SinS(angle),
        link->actor.world.pos.y + height,
        link->actor.world.pos.z + dist * Math_CosS(angle),
        angle + 0x8000, params);
}

static void World_Drops(PlayState* play, Player* link, int count, int type, f32 minDist, f32 maxDist, f32 height)
{
    Vec3f pos;
    s16 angle;
    f32 dist;

    for (int i = 0; i < count; ++i)
    {
        angle = (s16)Rand_Next();
        dist = ChaosFx_RandF(minDist, maxDist);
        pos.x = link->actor.world.pos.x + dist * Math_SinS(angle);
        pos.y = link->actor.world.pos.y + height;
        pos.z = link->actor.world.pos.z + dist * Math_CosS(angle);
        Item_DropCollectible(play, &pos, (type >= 0) ? type : (i == 0) ? DROP_RED : (i < 4) ? DROP_BLUE : DROP_GREEN);
    }
}

static int World_ObjectLoaded(PlayState* play, s16 objectId)
{
    int slot;

    slot = Object_GetSlot(&play->objectCtx, objectId);
    return slot >= 0 && Object_IsLoaded(&play->objectCtx, slot);
}

static Actor* World_FindActor(PlayState* play, s16 id)
{
    for (int cat = 0; cat < ACTORCAT_MAX; ++cat)
    {
        for (Actor* a = play->actorCtx.actors[cat].first; a; a = a->next)
        {
            if (a->id == id && a->update)
                return a;
        }
    }
    return NULL;
}

static int World_IsEnemy(PlayState* play, Actor* actor)
{
    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (a == actor)
            return 1;
    }
    return 0;
}

/*
 * The C buttons
 */
static u8 World_SlotItem(u8 slot)
{
    if (slot >= ITEM_SLOTS)
        return ITEM_NONE;
    return gSave.info.inventory.items[slot];
}

/* Puts a slot's item on a C button, as the pause menu does */
static void World_SetC(PlayState* play, int c, u8 slot)
{
    u8 item;

    item = World_SlotItem(slot);
    if (item == ITEM_NONE)
        slot = SLOT_EMPTY;
    if (C_SLOT(c) == slot && BTN_ITEM(c) == item)
        return;
    C_SLOT(c) = slot;
    BTN_ITEM(c) = item;
    if (item != ITEM_NONE)
        Interface_LoadItemIconImpl(play, c);
}

static void World_RestoreC(PlayState* play)
{
    if (!sWorld.applied)
        return;
    for (int c = 1; c <= 3; ++c)
        World_SetC(play, c, sWorld.baseSlot[c]);
    sWorld.applied = 0;
}

static int World_OwnedSlots(u8* list)
{
    int count;

    count = 0;
    for (int s = 0; s < ITEM_SLOTS; ++s)
    {
        if (gSave.info.inventory.items[s] != ITEM_NONE)
        {
            if (list)
                list[count] = s;
            count++;
        }
    }
    return count;
}

static int World_FilledC(void)
{
    int count;

    count = 0;
    for (int c = 1; c <= 3; ++c)
    {
        if (BTN_ITEM(c) != ITEM_NONE)
            count++;
    }
    return count;
}

static void World_TurnC(PlayState* play)
{
    u8 list[ITEM_SLOTS];
    int count;
    int pick;

    if (ChaosFx_Running(CHAOS_C_CAROUSEL))
    {
        /* Each item moves one button over */
        sWorld.carousel = (sWorld.carousel + 1) % 3;
        for (int c = 1; c <= 3; ++c)
            World_SetC(play, c, sWorld.baseSlot[((c - 1 + sWorld.carousel) % 3) + 1]);
        sWorld.itemsTimer = CAROUSEL_STEP;
    }
    else
    {
        /* Item Roulette: items you own, each on one button */
        count = World_OwnedSlots(list);
        for (int c = 1; c <= 3; ++c)
        {
            if (!count)
            {
                World_SetC(play, c, SLOT_EMPTY);
                continue;
            }
            pick = ChaosFx_Rand(count);
            World_SetC(play, c, list[pick]);
            list[pick] = list[--count];
        }
        sWorld.itemsTimer = ROULETTE_STEP;
    }
}

static void World_UpdateC(PlayState* play)
{
    if (!ChaosFx_Running(CHAOS_C_CAROUSEL) && !ChaosFx_Running(CHAOS_ITEM_ROULETTE))
    {
        World_RestoreC(play);
        return;
    }

    if (!sWorld.applied)
    {
        for (int c = 1; c <= 3; ++c)
            sWorld.baseSlot[c] = (BTN_ITEM(c) == ITEM_NONE) ? SLOT_EMPTY : C_SLOT(c);
        sWorld.applied = 1;
        sWorld.itemsTimer = 0;
    }

    if (sWorld.itemsTimer)
        sWorld.itemsTimer--;
    if (!sWorld.itemsTimer)
        World_TurnC(play);
}

/*
 * Health, magic, rupees, ammo
 */
static void World_DoubleDamage(void)
{
    s16 health;
    s16 hurt;
    s16 extra;
    s16 floor;

    health = gSave.info.playerData.health;
    if (health <= 0 || health >= gChaosState.health)
        return;

    /* One Hit KO: any hit takes everything (the game then decides whether
     * a fairy saves him) */
    if (ChaosFx_Running(CHAOS_ONE_HIT_KO))
    {
        ChaosFx_SetHealth(0);
        return;
    }

    /* The hit again (Double Damage), or a quarter of it more for each of
     * Wanted's stars, never down to 0: the game decides when Link dies */
    hurt = gChaosState.health - health;
    if (ChaosFx_Running(CHAOS_DOUBLE_DAMAGE))
        extra = hurt;
    else
        extra = (hurt * ChaosCrowd_WantedStars() + 3) / 4;
    if (!extra)
        return;
    floor = (health < QUARTER_HEART) ? health : QUARTER_HEART;
    health -= extra;
    if (health < floor)
        health = floor;
    ChaosFx_SetHealth(health);
}

static void World_UpdateHealth(void)
{
    s16 health;

    health = gSave.info.playerData.health;

    /* One Heart Wonder: dying gives nothing back */
    if (ChaosFx_Running(CHAOS_ONE_HEART))
    {
        if (health <= 0)
            sWorld.oneHeartMissing = 0;
        else if (health > ONE_HEART)
            ChaosFx_SetHealth(ONE_HEART);
    }

    if (!gChaosState.ctrl)
        return;

    if (ChaosFx_Running(CHAOS_HEART_DRAIN) && ++sWorld.drainTimer >= 5 * FPS)
    {
        sWorld.drainTimer = 0;
        if (health > ONE_HEART)
            ChaosFx_SetHealth((health - QUARTER_HEART < ONE_HEART) ? ONE_HEART : health - QUARTER_HEART);
    }

    if (ChaosFx_Running(CHAOS_REGENERATION) && ++sWorld.regenTimer >= 2 * FPS)
    {
        sWorld.regenTimer = 0;
        if (health > 0 && health < gSave.info.playerData.healthCapacity)
            ChaosFx_SetHealth(health + QUARTER_HEART);
    }

    if (ChaosFx_Running(CHAOS_MAGIC_DRAIN) && ++sWorld.magicTimer >= 6)
    {
        sWorld.magicTimer = 0;
        if (gSave.info.playerData.magic > 0)
            gSave.info.playerData.magic--;
    }

    if (ChaosFx_Running(CHAOS_RUPEE_DRAIN) && ++sWorld.rupeeTimer >= FPS)
    {
        sWorld.rupeeTimer = 0;
        if (gSave.info.playerData.rupees > 0)
            AddRupees(-1);
    }
}

/* Ammo Spill: half of the bombs, Bombchus, arrows and seeds. With `spill` 0, only says whether there is any to lose */
static int World_AmmoSpill(int spill)
{
    static const u8 kSlots[] = {
        ITS_NATIVE_BOMBS,
        ITS_NATIVE_BOMBCHU,
        ITS_NATIVE_BOW,
#if defined(GAME_OOT)
        ITS_OOT_SLINGSHOT,
#endif
    };
    int any;
    u8 slot;

    any = 0;
    for (int i = 0; i < ARRAY_COUNT(kSlots); ++i)
    {
        slot = kSlots[i];
        if (gSave.info.inventory.items[slot] == ITEM_NONE || gSave.info.inventory.ammo[slot] < 2)
            continue;
        any = 1;
        if (spill)
            gSave.info.inventory.ammo[slot] /= 2;
    }
    return any;
}

/*
 * Enemies
 */

/* Enemy Heal: the most health each enemy had */
static void World_TrackEnemies(PlayState* play)
{
    WorldEnemy* e;
    int found;
    int n;

    for (int i = 0; i < sWorld.seenCount; ++i)
        sWorld.seen[i].seen = 0;

    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!a->update)
            continue;
        found = 0;
        for (int i = 0; i < sWorld.seenCount; ++i)
        {
            e = &sWorld.seen[i];
            if (e->actor == a && e->id == a->id)
            {
                if (a->colChkInfo.health > e->max)
                    e->max = a->colChkInfo.health;
                e->seen = 1;
                found = 1;
                break;
            }
        }
        if (!found && sWorld.seenCount < MAX_ENEMIES)
        {
            e = &sWorld.seen[sWorld.seenCount++];
            e->actor = a;
            e->id = a->id;
            e->max = a->colChkInfo.health;
            e->seen = 1;
        }
    }

    /* The ones gone */
    n = 0;
    for (int i = 0; i < sWorld.seenCount; ++i)
    {
        if (sWorld.seen[i].seen)
            sWorld.seen[n++] = sWorld.seen[i];
    }
    sWorld.seenCount = n;
}

/* With `heal` 0, only says whether one is hurt. An enemy can be gone since
 * it was last seen (this runs before the list is checked again) */
static int World_HealEnemies(PlayState* play, int heal)
{
    WorldEnemy* e;
    int any;

    any = 0;
    for (int i = 0; i < sWorld.seenCount; ++i)
    {
        e = &sWorld.seen[i];
        if (!World_IsEnemy(play, e->actor) || e->actor->id != e->id)
            continue;
        if (e->actor->colChkInfo.health == 0 || e->actor->colChkInfo.health >= e->max)
            continue;
        any = 1;
        if (heal)
            e->actor->colChkInfo.health = e->max;
    }
    return any;
}

static void World_IronRestore(PlayState* play)
{
    WorldIron* r;

    for (int i = 0; i < sWorld.ironCount; ++i)
    {
        r = &sWorld.iron[i];
        if (World_IsEnemy(play, r->actor) && r->actor->colChkInfo.damageTable == &sIronTable)
            r->actor->colChkInfo.damageTable = r->table;
    }
    sWorld.ironCount = 0;
}

static void World_UpdateEnemies(PlayState* play)
{
    WorldIron* r;
    int i;

    for (Actor* a = ChaosFx_Enemies(play); a; a = a->next)
    {
        if (!ChaosFx_LiveEnemy(a))
            continue;

        if ((ChaosFx_Running(CHAOS_IRON_ENEMIES) || ChaosFx_Running(CHAOS_PACIFIST)) && a->colChkInfo.damageTable != &sIronTable)
        {
            /* Its own table, or a new one the game gave it */
            for (i = 0; i < sWorld.ironCount; ++i)
            {
                if (sWorld.iron[i].actor == a)
                    break;
            }
            if (i == sWorld.ironCount && sWorld.ironCount < MAX_ENEMIES)
                sWorld.ironCount++;
            if (i < sWorld.ironCount)
            {
                r = &sWorld.iron[i];
                r->actor = a;
                r->table = a->colChkInfo.damageTable;
                a->colChkInfo.damageTable = &sIronTable;
            }
        }

        if (ChaosFx_Running(CHAOS_FREEZE_TAG))
        {
            /* Not updated while this is set: frozen in place, a little blue */
            if (a->freezeTimer < 2)
                a->freezeTimer = 2;
            Actor_SetColorFilter(a, COLOR_BLUE, 180, 0, 2);
        }
    }
}

/*
 * The clock
 */
static void World_UpdateClock(void)
{
    u16 now;
    u16 step;
    u16 extra;

    now = CLOCK;
    if (!sWorld.clockSeen)
    {
        sWorld.lastClock = now;
        sWorld.clockSeen = 1;
        return;
    }

    /* What the game moved the clock by this frame: not a jump (songs, new day) */
    step = (u16)(now - sWorld.lastClock);
    if (gChaosState.ctrl && step && step <= 0x200)
    {
        if (ChaosFx_Running(CHAOS_FROZEN_CLOCK))
        {
            now = sWorld.lastClock;
            CLOCK = now;
        }
        else if (ChaosFx_Running(CHAOS_FAST_CLOCK))
        {
            extra = step * CLOCK_EXTRA;
#if defined(GAME_MM)
            /* Never over 6:00, where a new day (or the moon) starts */
            if ((u16)(DAWN - now) <= extra + 0x100)
                extra = 0;
#endif
            now += extra;
            CLOCK = now;
        }
    }
    sWorld.lastClock = now;
}

/*
 * The fairy's texts: she is told to talk right away with one of her own
 * texts, like the game does for her own hints, and that text is replaced as
 * soon as its box opens (as the Versus pranks do).
 */
static void World_QueueText(const char* text)
{
    if (sWorld.textCount < TEXT_QUEUE)
        sWorld.texts[sWorld.textCount++] = text;
}

static void World_WriteText(PlayState* play)
{
    char* b;
    char* start;

    b = MSG_BUFFER(play);
    comboTextAppendHeader(&b);
    start = b;
    comboTextAppendStr(&b, sWorld.texts[0]);
    comboTextAppendStr(&b, TEXT_END);
    comboTextAutoLineBreaks(start);

    sWorld.textCount--;
    sWorld.textWait = 0;
    sWorld.texts[0] = sWorld.texts[1];
}

static void World_UpdateText(PlayState* play, Player* link)
{
    Actor* fairy;

    if (!sWorld.textCount)
        return;
    fairy = FAIRY_ACTOR(link);

    if (sWorld.textWait && fairy && Message_GetState(&play->msgCtx) && MSG_TEXT_ID(play) == FAIRY_TEXT_ID && MSG_ACTOR(play) == fairy)
    {
        World_WriteText(play);
        return;
    }

    if (!gChaosState.ctrl || !Item_SafeToReceive(play) || g.decoysCount)
        return;

    if (fairy && sWorld.textWait < TEXT_WAIT_FRAMES)
    {
        if (!sWorld.textWait)
            PlaySound(SFX_HEY);
        sWorld.textWait++;
        FAIRY_TEXT(link) = -FAIRY_TEXT_ID;
        return;
    }

    /* No fairy here, or Link couldn't talk to her: a plain text box */
    Message_StartBlocking(play);
    World_WriteText(play);
}

static void World_NoMasks(Player* link);

#if defined(GAME_MM)
/* 18:00 to 6:00 */
static int World_Night(void)
{
    return gSave.time >= DUSK || gSave.time < DAWN;
}
#endif

/*
 * Hooks (chaos_local.h)
 */
int ChaosWorld_CanPick(PlayState* play, int effect)
{
    s16 health;

    health = gSave.info.playerData.health;
    switch (effect)
    {
    case CHAOS_ANTI_MAGIC:
    case CHAOS_MAGIC_DRAIN:
        return gSave.info.playerData.isMagicAcquired && gSave.info.playerData.magic > 0;
    case CHAOS_RUPEE_TAX:
        return gSave.info.playerData.rupees >= 4;
    case CHAOS_RUPEE_DRAIN:
        return gSave.info.playerData.rupees > 0;
    case CHAOS_FULL_HEAL:
    case CHAOS_REGENERATION:
        return health < gSave.info.playerData.healthCapacity;
    case CHAOS_OUCH:
    case CHAOS_HEART_DRAIN:
    case CHAOS_ONE_HEART:
        return health > ONE_HEART;
    case CHAOS_AMMO_SPILL:
        return World_AmmoSpill(0);
    case CHAOS_NO_SWORD:
        return World_IsSword(CUR_B);
    case CHAOS_C_CAROUSEL:
        return World_FilledC() >= 2;
    case CHAOS_ITEM_ROULETTE:
        return World_OwnedSlots(NULL) > 0;
    case CHAOS_DEKU_FLASH:
    case CHAOS_GIANT_ENEMIES:
    case CHAOS_TINY_ENEMIES:
    case CHAOS_IRON_ENEMIES:
    case CHAOS_PACIFIST:
    case CHAOS_FREEZE_TAG:
        return ChaosFx_EnemyCount(play) > 0;
    case CHAOS_ENEMY_HEAL:
        return World_HealEnemies(play, 0);
    case CHAOS_CUCCO_STORM:
        return World_FindActor(play, ACTOR_EN_NIW) != NULL && World_ObjectLoaded(play, OBJECT_NIW);
    case CHAOS_LIKE_LIKE:
        return World_ObjectLoaded(play, OBJECT_RR);
    case CHAOS_REDEAD:
        return World_ObjectLoaded(play, OBJECT_RD);
    case CHAOS_STALCHILD:
        /* Only where they appear (OoT: Hyrule Field at night; MM: Ikana Graveyard) */
        return World_ObjectLoaded(play, OBJECT_SKB);
#if defined(GAME_OOT)
    case CHAOS_FAST_CLOCK:
    case CHAOS_FROZEN_CLOCK:
    case CHAOS_DAY_NIGHT_FLIP:
    case CHAOS_TIME_SKIP:
        /* Only where time goes by: not indoors or in dungeons */
        return gTimeSpeed != 0;
#else
    case CHAOS_FAST_CLOCK:
        return (u16)(DAWN - CLOCK) > 2 * HOUR;
    case CHAOS_TIME_SKIP:
        return (u16)(DAWN - CLOCK) > HOUR + 0x400;
    case CHAOS_DAY_NIGHT_FLIP:
        /* Night turns into the next day: never on the final night (the moon) */
        return !World_Night() || gSave.day < 3;
#endif
    case CHAOS_NAVI_TIPS:
    case CHAOS_RUDE_NAVI:
        return sWorld.textCount < TEXT_QUEUE;
    }
    return 1;
}

void ChaosWorld_Start(PlayState* play, int effect)
{
    s16 health;

    switch (effect)
    {
    case CHAOS_ONE_HEART:
        health = gSave.info.playerData.health;
        sWorld.oneHeartMissing = (health > ONE_HEART) ? health - ONE_HEART : 0;
        ChaosFx_SetHealth((health > ONE_HEART) ? ONE_HEART : health);
        break;
    case CHAOS_C_CAROUSEL:
    case CHAOS_ITEM_ROULETTE:
        sWorld.itemsTimer = 0;
        break;
    case CHAOS_HEART_DRAIN:
        sWorld.drainTimer = 0;
        break;
    case CHAOS_REGENERATION:
        sWorld.regenTimer = 0;
        break;
    case CHAOS_NAVI_TIPS:
        sWorld.tipTimer = 3 * FPS;
        break;
    }
}

void ChaosWorld_End(PlayState* play, int effect)
{
    s16 health;

    switch (effect)
    {
    case CHAOS_ONE_HEART:
        health = gSave.info.playerData.health;
        if (health > 0)
            ChaosFx_SetHealth(health + sWorld.oneHeartMissing);
        sWorld.oneHeartMissing = 0;
        break;
    case CHAOS_C_CAROUSEL:
    case CHAOS_ITEM_ROULETTE:
        World_RestoreC(play);
        break;
    case CHAOS_IRON_ENEMIES:
    case CHAOS_PACIFIST:
        World_IronRestore(play);
        break;
    }
}

int ChaosWorld_Fire(PlayState* play, Player* link, int effect)
{
    Actor* niw;
    Actor* a;
    s16 health;
    s16 rupees;

    switch (effect)
    {
    case CHAOS_ICE_TRAP:
        World_Trap(TRAP_ICE);
        return 1;
    case CHAOS_SHOCK:
        World_Trap(TRAP_SHOCK);
        return 1;
    case CHAOS_FIRE:
        World_Trap(TRAP_FIRE);
        return 1;
    case CHAOS_KNOCKBACK:
        World_Trap(TRAP_KNOCKBACK);
        return 1;
    case CHAOS_ANTI_MAGIC:
        World_Trap(TRAP_ANTI_MAGIC);
        return 1;
    case CHAOS_AMBUSH:
        /* Three Keese or a Wallmaster, like the Sabotage Shop: they can't
         * appear in cleared rooms, without their soul, or in MM where their
         * models aren't loaded. Then it is a Bomb Rain */
        for (int i = 0; i < 2; ++i)
        {
            if (((play->gameplayFrames ^ i) & 1)
                ? World_SpawnAround(play, link, ACTOR_EN_FIREFLY, 2, 3, 80.f, 60.f)
                : World_SpawnAround(play, link, ACTOR_EN_WALLMAS, 0, 1, 0.f, 0.f))
                return 1;
        }
        /* fallthrough */
    case CHAOS_BOMB_RAIN:
        World_SpawnAround(play, link, ACTOR_EN_BOM, 0, 5, 70.f, 50.f);
        return 1;
    case CHAOS_RUPEE_RAIN:
        World_Drops(play, link, 12, -1, 20.f, 100.f, 60.f);
        return 1;
    case CHAOS_RUPEE_TAX:
        /* A quarter of the wallet */
        rupees = gSave.info.playerData.rupees / 4;
        if (rupees > 0)
            AddRupees(-rupees);
        return 1;
    case CHAOS_FULL_HEAL:
        ChaosFx_SetHealth(gSave.info.playerData.healthCapacity);
        PlaySound(SFX_HEAL);
        return 1;
    case CHAOS_OUCH:
        /* One and a half hearts, never below a quarter heart */
        health = gSave.info.playerData.health - 0x18;
        ChaosFx_SetHealth((health < QUARTER_HEART) ? QUARTER_HEART : health);
        World_Trap(TRAP_KNOCKBACK);
        return 1;
    case CHAOS_JACKPOT:
        World_Drops(play, link, 1, DROP_HUGE, 30.f, 40.f, 60.f);
        return 1;
    case CHAOS_HEART_RAIN:
        World_Drops(play, link, 6, DROP_HEART, 30.f, 100.f, 80.f);
        return 1;
    case CHAOS_FREE_FAIRY:
        World_SpawnNear(play, link, ACTOR_EN_ELF, FAIRY_HEAL_TIMED, 40.f, 0, 50.f);
        return 1;
    case CHAOS_AMMO_SPILL:
        World_AmmoSpill(1);
        PlaySound(SFX_ERROR);
        return 1;
    case CHAOS_BOMBCHU_PANIC:
        for (int i = 0; i < 3; ++i)
            World_SpawnNear(play, link, ACTOR_EN_BOM_CHU, 0, 40.f, (s16)Rand_Next(), 0.f);
        return 1;
    case CHAOS_DEKU_FLASH:
        for (a = ChaosFx_Enemies(play); a; a = a->next)
        {
            if (!ChaosFx_LiveEnemy(a) || a->xzDistToPlayer > 500.f)
                continue;
            if (a->freezeTimer < 3 * FPS)
                a->freezeTimer = 3 * FPS;
            Actor_SetColorFilter(a, COLOR_GRAY, 200, 0, 3 * FPS);
        }
        ChaosScreen_Flash(15);
        PlaySound(SFX_DEKU_NUT);
        return 1;
    case CHAOS_CUCCO_STORM:
        /* Angry cuccos belong to a cucco of the scene (their code reads it) */
        niw = World_FindActor(play, ACTOR_EN_NIW);
        if (!niw || !World_ObjectLoaded(play, OBJECT_NIW))
            return 1;
        for (int i = 0; i < 6; ++i)
        {
            a = World_SpawnNear(play, link, ACTOR_EN_ATTACK_NIW, NIW_PARAMS, 250.f, i * (0x10000 / 6), 100.f);
            if (a)
                a->parent = niw;
        }
        return 1;
#if defined(GAME_OOT)
    case CHAOS_ARWING:
        World_SpawnNear(play, link, ACTOR_EN_CLEAR_TAG, ARWING_ATTACK, 400.f, 0, 200.f);
        return 1;
#endif
    case CHAOS_STALCHILD:
        if (World_ObjectLoaded(play, OBJECT_SKB))
            World_SpawnAround(play, link, ACTOR_EN_SKB, STALCHILD_RISE, 3, 120.f, 0.f);
        return 1;
    case CHAOS_LIKE_LIKE:
        if (World_ObjectLoaded(play, OBJECT_RR))
            World_SpawnNear(play, link, ACTOR_EN_RR, 0, 70.f, 0, 0.f);
        return 1;
    case CHAOS_REDEAD:
        if (World_ObjectLoaded(play, OBJECT_RD))
            World_SpawnNear(play, link, ACTOR_EN_RD, REDEAD_PARAMS, 100.f, (s16)0x8000, 0.f);
        return 1;
    case CHAOS_ENEMY_HEAL:
        World_HealEnemies(play, 1);
        PlaySound(SFX_HEAL);
        return 1;
#if defined(GAME_OOT)
    case CHAOS_DAY_NIGHT_FLIP:
        gSave.dayTime += 0x8000;
        gSaveContext.skyboxTime = gSave.dayTime;
        sWorld.lastClock = gSave.dayTime;
        return 1;
    case CHAOS_TIME_SKIP:
        gSave.dayTime += HOUR;
        gSaveContext.skyboxTime = gSave.dayTime;
        sWorld.lastClock = gSave.dayTime;
        PlaySound(SFX_CHIME);
        return 1;
#else
    case CHAOS_DAY_NIGHT_FLIP:
        /* The clock jumps to just before 18:00, or the next 6:00, and the
         * game's own night or new day follows a moment later (its title
         * card, the new day's people), as if Link had waited there */
        if (World_Night())
        {
            if (gSave.day >= 3)
                return 1;
            if ((u16)(DAWN - gSave.time) > FLIP_EARLY)
                gSave.time = DAWN - FLIP_EARLY;
        }
        else if ((u16)(DUSK - gSave.time) > FLIP_EARLY)
            gSave.time = DUSK - FLIP_EARLY;
        gSaveContext.skyboxTime = gSave.time;
        sWorld.lastClock = gSave.time;
        return 1;
    case CHAOS_TIME_SKIP:
        gSave.time += HOUR;
        sWorld.lastClock = gSave.time;
        PlaySound(SFX_CHIME);
        return 1;
#endif
    case CHAOS_RUDE_NAVI:
        World_QueueText(kInsults[ChaosFx_Rand(ARRAY_COUNT(kInsults))]);
        return 1;
    }
    return -1;
}

void ChaosWorld_Update(PlayState* play, Player* link)
{
    World_UpdateText(play, link);
    if (World_Allowed(CHAOS_ENEMY_HEAL))
        World_TrackEnemies(play);
    World_UpdateClock();
    World_DoubleDamage();
    World_UpdateHealth();
    World_UpdateEnemies(play);

    if (!gChaosState.ctrl)
    {
        World_RestoreC(play);
        return;
    }
    World_UpdateC(play);
    if (ChaosFx_Running(CHAOS_NO_MASKS))
        World_NoMasks(link);

    if (ChaosFx_Running(CHAOS_NAVI_TIPS))
    {
        if (sWorld.tipTimer)
            sWorld.tipTimer--;
        if (!sWorld.tipTimer)
        {
            World_QueueText(kTips[ChaosFx_Rand(ARRAY_COUNT(kTips))]);
            sWorld.tipTimer = (12 + ChaosFx_Rand(9)) * FPS;
        }
    }
}

void ChaosWorld_Paused(PlayState* play)
{
    /* The pause menu shows the C buttons and can save */
    World_RestoreC(play);
}

void ChaosWorld_NewScene(void)
{
    /* The actors are gone, with the tables they were given */
    sWorld.seenCount = 0;
    sWorld.ironCount = 0;
    sWorld.clockSeen = 0;
    sWorld.textWait = 0;
}

u8 ChaosWorld_CItem(int c)
{
    return BTN_ITEM(c);
}

/* No Masks: a mask Link wears comes off (not the Giant's Mask or the forms) */
static void World_NoMasks(Player* link)
{
#if defined(GAME_OOT)
    if (LINK_MASK(link) >= MASK_KEATON && LINK_MASK(link) <= MASK_KAMARO)
        LINK_MASK(link) = MASK_NONE;
#else
    if (LINK_MASK(link) >= MASK_TRUTH && LINK_MASK(link) <= MASK_SCENTS)
        LINK_MASK(link) = MASK_NONE;
#endif
}

int ChaosWorld_SwordHidden(void)
{
    return ChaosFx_Running(CHAOS_NO_SWORD) && World_IsSword(CUR_B);
}

void ChaosWorld_PreDraw(PlayState* play)
{
    f32 scale;

    /* No Sword: the B button is dimmed (the game raises it again by itself) */
    if (ChaosWorld_SwordHidden() && play->interfaceCtx.bAlpha > 70)
        play->interfaceCtx.bAlpha = 70;

    /* Giant and Tiny Enemies: only how they are drawn */
    sWorld.sizedCount = 0;
    if (ChaosFx_Running(CHAOS_GIANT_ENEMIES))
        scale = 2.f;
    else if (ChaosFx_Running(CHAOS_TINY_ENEMIES))
        scale = 0.4f;
    else
        return;
    for (Actor* a = ChaosFx_Enemies(play); a && sWorld.sizedCount < MAX_ENEMIES; a = a->next)
    {
        if (!a->update || !a->draw)
            continue;
        sWorld.sized[sWorld.sizedCount] = a;
        sWorld.sizedScale[sWorld.sizedCount] = a->scale;
        sWorld.sizedCount++;
        a->scale.x *= scale;
        a->scale.y *= scale;
        a->scale.z *= scale;
    }
}

void ChaosWorld_PostDraw(PlayState* play)
{
    for (int i = 0; i < sWorld.sizedCount; ++i)
        sWorld.sized[i]->scale = sWorld.sizedScale[i];
    sWorld.sizedCount = 0;
}
