/*
 * Fork: Chaos Mode's effect pack "Fun" (see fun_local.h): enemies, people,
 * the fairy, swords, bombs and rupees.
 *
 * What only changes how things look (upside down, flat, huge...) is changed
 * right before the frame is drawn and put back right after (FunProps_PreDraw
 * and FunProps_PostDraw): the game never sees it.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Fun/fun_local.h"

#define MAX_SAVED       48
#define MAX_FLIGHTS     4
#define MAX_SQUASHED    8
#define MAX_BOUNCES     8
#define MAX_SHY         16
#define MAX_KAMIKAZE    16
#define DRAW_RANGE      900.f       /* Hats, eyes and mustaches on what's this close */

typedef struct
{
    Actor*  actor;
    Vec3f   pos;
    Vec3s   rot;
    Vec3f   scale;
}
PropSaved;

/* Home Run: a scripted flight */
typedef struct
{
    Actor*  actor;
    s16     id;
    u8      frame;
    Vec3f   from;
    Vec3f   to;
}
PropFlight;

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      left;
}
PropTimer;

typedef struct
{
    Actor*  actor;
    Vec3f   origin;
}
PropShy;

static struct
{
    PropSaved   saved[MAX_SAVED];
    u8          savedCount;
    PropFlight  flights[MAX_FLIGHTS];
    PropTimer   squashed[MAX_SQUASHED];
    PropTimer   bounces[MAX_BOUNCES];
    PropTimer   kamikaze[MAX_KAMIKAZE];
    PropShy     shy[MAX_SHY];
    u8          rupeeWait;
    u8          hammerWait;
    u8          rocketWait;
    u8          headSet;
    MtxF        head;       /* Link's head, for his mustache (FunProps_DrawWorld) */
}
sProps;

/*
 * Small helpers
 */
static int Props_IsSword(Player* link)
{
#if defined(GAME_OOT)
    return link->leftHandType >= 2 && link->leftHandType <= 4;
#else
    return link->leftHandType == 2 || link->leftHandType == 3;
#endif
}

static PropTimer* Props_Timer(PropTimer* list, int count, Actor* a, int add)
{
    PropTimer* free;

    free = NULL;
    for (int i = 0; i < count; ++i)
    {
        if (list[i].actor == a && list[i].id == a->id && list[i].left)
            return &list[i];
        if (!list[i].left && !free)
            free = &list[i];
    }
    if (!add || !free)
        return NULL;
    free->actor = a;
    free->id = a->id;
    free->left = 0;
    return free;
}

/* An actor still there (and the same one) */
static int Props_Alive(PlayState* play, Actor* a, s16 id, int cat)
{
    for (Actor* b = play->actorCtx.actors[cat].first; b; b = b->next)
    {
        if (b == a)
            return b->id == id && b->update != NULL;
    }
    return 0;
}

static void Props_TimersDown(PropTimer* list, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (list[i].left)
            list[i].left--;
    }
}

/*
 * Home Run
 */
static void Props_HomeRun(PlayState* play, Player* link, Actor* a)
{
    PropFlight* f;
    Vec3f to;
    Vec3f up;
    f32 floor;
    f32 dist;
    s16 yaw;

    if (!Pack_LiveEnemy(a))
        return;
    f = NULL;
    for (int i = 0; i < MAX_FLIGHTS; ++i)
    {
        if (sProps.flights[i].actor == a)
            return;
        if (!sProps.flights[i].actor && !f)
            f = &sProps.flights[i];
    }
    if (!f)
        return;

    /* Far away the way Link hit it, where there's ground (or closer, or straight up) */
    yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
    for (dist = 280.f; dist > 0.f; dist -= 70.f)
    {
        to.x = a->world.pos.x + Math_SinS(yaw) * dist;
        to.z = a->world.pos.z + Math_CosS(yaw) * dist;
        up = to;
        up.y = a->world.pos.y + 60.f;
        floor = Pack_Floor(play, &up);
        if (floor > BGCHECK_Y_MIN && floor > a->world.pos.y - 150.f)
        {
            to.y = floor;
            break;
        }
    }
    if (dist <= 0.f)
        to = a->world.pos;
    f->actor = a;
    f->id = a->id;
    f->frame = 0;
    f->from = a->world.pos;
    f->to = to;
    PlaySound(SFX_BOUND);
    up = a->world.pos;
    up.y += 30.f;
    Pack_FloatText(&up, "HOME RUN!", 0xffe040ff, 1);
}

#define FLIGHT_FRAMES   24

static void Props_Flights(PlayState* play)
{
    PropFlight* f;
    f32 t;

    for (int i = 0; i < MAX_FLIGHTS; ++i)
    {
        f = &sProps.flights[i];
        if (!f->actor)
            continue;
        if (!Props_Alive(play, f->actor, f->id, ACTORCAT_ENEMY))
        {
            f->actor = NULL;
            continue;
        }
        f->frame++;
        t = (f32)f->frame / FLIGHT_FRAMES;
        f->actor->world.pos.x = f->from.x + (f->to.x - f->from.x) * t;
        f->actor->world.pos.z = f->from.z + (f->to.z - f->from.z) * t;
        f->actor->world.pos.y = f->from.y + (f->to.y - f->from.y) * t + Math_SinS((s16)(t * 0x8000)) * 220.f;
        f->actor->shape.rot.x += 0x1800;
        f->actor->velocity.x = f->actor->velocity.y = f->actor->velocity.z = 0.f;
        if (f->frame >= FLIGHT_FRAMES)
        {
            f->actor->shape.rot.x = 0;
            f->actor->world.pos = f->to;
            f->actor->home.pos = f->to;
            f->actor = NULL;
            continue;
        }
        /* Its own update waits */
        f->actor->freezeTimer = 2;
    }
}

/*
 * Kamikaze: everyone runs at Link, and blows up next to him
 */
static void Props_KamikazeActor(PlayState* play, Player* link, Actor* a, int person)
{
    PropTimer* t;
    Vec3f probe;
    f32 floor;
    s16 yaw;

    if (a->xzDistToPlayer > 700.f)
        return;
    t = Props_Timer(sProps.kamikaze, MAX_KAMIKAZE, a, 0);
    if (t)
        return;     /* Just went off: back home for a while */

    if (a->xzDistToPlayer < 30.f && fabsf(a->world.pos.y - link->actor.world.pos.y) < 60.f)
    {
        Pack_Explode(play, &a->world.pos);
        t = Props_Timer(sProps.kamikaze, MAX_KAMIKAZE, a, 1);
        if (t)
            t->left = 3 * FPS;
        /* Sent back where it came from (people unhurt: the blast is where it was) */
        a->world.pos = a->home.pos;
        return;
    }
    yaw = Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos);
    a->world.pos.x += Math_SinS(yaw) * 4.f;
    a->world.pos.z += Math_CosS(yaw) * 4.f;
    a->world.rot.y = a->shape.rot.y = yaw;
    if (person)
    {
        /* On the ground as he walks */
        probe = a->world.pos;
        probe.y += 40.f;
        floor = Pack_Floor(play, &probe);
        if (floor > BGCHECK_Y_MIN && fabsf(floor - a->world.pos.y) < 50.f)
            a->world.pos.y = floor;
    }
    else if (a->world.pos.y < link->actor.world.pos.y - 5.f)
        a->world.pos.y += 1.f;
}

static void Props_Kamikaze(PlayState* play, Player* link)
{
    Props_TimersDown(sProps.kamikaze, MAX_KAMIKAZE);
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a) && a->draw)
            Props_KamikazeActor(play, link, a, 0);
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (Pack_Person(a))
            Props_KamikazeActor(play, link, a, 1);
    }
}

/*
 * Bombs
 */
static void Props_Bombs(PlayState* play, Player* link)
{
    PropTimer* t;
    f32 d;

    /* Bouncy Bombs count each bomb's bounces (left): forget the bombs gone */
    for (int i = 0; i < MAX_BOUNCES; ++i)
    {
        if (sProps.bounces[i].left && !Props_Alive(play, sProps.bounces[i].actor, sProps.bounces[i].id, ACTORCAT_EXPLOSIVE))
            sProps.bounces[i].left = 0;
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_BOM || !a->update)
            continue;
        if (a != link->heldActor && a->parent == NULL)
        {
            if (Pack_Running(CHAOS_BALLOON_BOMBS))
            {
                a->gravity = 0.f;
                a->velocity.y = 1.5f;
                a->speed *= 0.9f;
            }
            else if (Pack_Running(CHAOS_BOUNCY_BOMBS) && (a->bgCheckFlags & BGCHECKFLAG_GROUND) && BOMB_TIMER(a) > 3)
            {
                /* Up again, a little less each time, off somewhere */
                t = Props_Timer(sProps.bounces, MAX_BOUNCES, a, 1);
                if (t)
                {
                    t->left++;
                    if (t->left < 6)
                    {
                        a->velocity.y = 10.f - t->left * 1.5f;
                        a->speed = 3.f;
                        a->world.rot.y = (s16)Rand_Next();
                        Actor_PlaySfx(a, SFX_BOUND);
                    }
                }
            }
        }

        /* Rocket Jump: a blast right next to Link sends him flying, unhurt */
        if (Pack_Running(CHAOS_ROCKET_JUMP) && BOMB_TIMER(a) <= 1 && !sProps.rocketWait)
        {
            d = Math_Vec3f_DistXYZ(&a->world.pos, &link->actor.world.pos);
            if (d < 130.f && Pack_Free(link))
            {
                link->invincibilityTimer = -20;
                link->actor.velocity.y = 18.f;
                ChaosLink_Fling(Math_Vec3f_Yaw(&a->world.pos, &link->actor.world.pos), 7.f, 10);
                ChaosLink_SafeFall();
                sProps.rocketWait = 10;
            }
        }
    }
}

/*
 * Shy Items: rupees and hearts slide away from Link (never far: they go back
 * where they were when the effect ends)
 */
static PropShy* Props_Shy(Actor* a)
{
    PropShy* free;

    free = NULL;
    for (int i = 0; i < MAX_SHY; ++i)
    {
        if (sProps.shy[i].actor == a)
            return &sProps.shy[i];
        if (!sProps.shy[i].actor && !free)
            free = &sProps.shy[i];
    }
    if (free)
    {
        free->actor = a;
        free->origin = a->world.pos;
    }
    return free;
}

static void Props_ShyItems(PlayState* play, Player* link)
{
    PropShy* s;
    Vec3f next;
    Vec3f probe;
    f32 floor;
    s16 yaw;

    /* Forget what's gone */
    for (int i = 0; i < MAX_SHY; ++i)
    {
        if (sProps.shy[i].actor && !Props_Alive(play, sProps.shy[i].actor, ACTOR_EN_ITEM00, ACTORCAT_MISC))
            sProps.shy[i].actor = NULL;
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_MISC].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_ITEM00 || !a->update || (a->params & 0xff) > ITEM00_RECOVERY_HEART)
            continue;
        if (Math_Vec3f_DistXZ(&a->world.pos, &link->actor.world.pos) > 90.f || !(a->bgCheckFlags & BGCHECKFLAG_GROUND))
            continue;
        s = Props_Shy(a);
        if (!s)
            continue;
        yaw = Math_Vec3f_Yaw(&link->actor.world.pos, &a->world.pos);
        next = a->world.pos;
        next.x += Math_SinS(yaw) * 4.f;
        next.z += Math_CosS(yaw) * 4.f;
        if (Math_Vec3f_DistXZ(&next, &s->origin) > 70.f)
            continue;
        probe = next;
        probe.y += 20.f;
        floor = Pack_Floor(play, &probe);
        if (floor <= BGCHECK_Y_MIN || fabsf(floor - a->world.pos.y) > 15.f)
            continue;
        next.y = floor;
        a->world.pos = next;
    }
}

static void Props_ShyRestore(PlayState* play)
{
    for (int i = 0; i < MAX_SHY; ++i)
    {
        if (sProps.shy[i].actor && Props_Alive(play, sProps.shy[i].actor, ACTOR_EN_ITEM00, ACTORCAT_MISC))
            sProps.shy[i].actor->world.pos = sProps.shy[i].origin;
        sProps.shy[i].actor = NULL;
    }
}

/*
 * Rupee Splash: a hit knocks rupees out of Link
 */
static void Props_RupeeSplash(PlayState* play, Player* link)
{
    s16 rupees;
    int lost;
    Vec3f pos;

    rupees = gSave.info.playerData.rupees;
    lost = 5 + Pack_Rand(6);
    if (lost > rupees)
        lost = rupees;
    if (lost <= 0)
        return;
    gSave.info.playerData.rupees = rupees - lost;
    while (lost > 0)
    {
        pos = link->actor.world.pos;
        pos.x += Pack_RandF(-25.f, 25.f);
        pos.y += 20.f;
        pos.z += Pack_RandF(-25.f, 25.f);
        if (lost >= 5)
        {
            Item_DropCollectible(play, &pos, ITEM00_RUPEE_BLUE);
            lost -= 5;
        }
        else
        {
            Item_DropCollectible(play, &pos, ITEM00_RUPEE_GREEN);
            lost--;
        }
    }
    PlaySound(SFX_FIVE);
}

void FunProps_Update(PlayState* play, Player* link)
{
    Vec3f pos;

    if (!gChaosState.ctrl)
        return;

    if (sProps.rocketWait)
        sProps.rocketWait--;
    if (sProps.rupeeWait)
        sProps.rupeeWait--;

    /* What Link's hits did */
    for (int i = 0; i < gPackEv.enemyHits; ++i)
    {
        Actor* a = gPackEv.hitEnemy[i];

        if (Pack_Running(CHAOS_HOME_RUN) && gPackEv.swordHit[i])
            Props_HomeRun(play, link, a);
        if (Pack_Running(CHAOS_PANCAKE_ENEMIES) && a->colChkInfo.health > 0)
        {
            PropTimer* t = Props_Timer(sProps.squashed, MAX_SQUASHED, a, 1);
            if (t)
            {
                t->left = FPS + FPS / 2;
                Actor_PlaySfx(a, SFX_BODY_HIT);
            }
        }
    }
    Props_Flights(play);
    if (Pack_Running(CHAOS_PANCAKE_ENEMIES))
    {
        Props_TimersDown(sProps.squashed, MAX_SQUASHED);
        for (int i = 0; i < MAX_SQUASHED; ++i)
        {
            PropTimer* t = &sProps.squashed[i];
            if (t->left > 8 && Props_Alive(play, t->actor, t->id, ACTORCAT_ENEMY))
                t->actor->freezeTimer = 2;
        }
    }

    if (Pack_Running(CHAOS_KAMIKAZE))
        Props_Kamikaze(play, link);

    if (Pack_Running(CHAOS_SWORD_BEAM) && gPackEv.swung)
    {
        pos = link->actor.world.pos;
        pos.y += 30.f;
        pos.x += Math_SinS(link->actor.shape.rot.y) * 20.f;
        pos.z += Math_CosS(link->actor.shape.rot.y) * 20.f;
        Pack_Arrow(play, &pos, 0, link->actor.shape.rot.y, ARROW_LIGHT);
    }

    if (Pack_Running(CHAOS_CONFETTI_SWORD) && link->meleeWeaponState)
        Pack_Confetti(&link->meleeWeaponInfo[0].tip, 2, 3.f);

    if (Pack_Running(CHAOS_PARTY_POPPERS))
    {
        for (int i = 0; i < gPackEv.kills; ++i)
        {
            pos = gPackEv.killPos[i];
            pos.y += 20.f;
            Pack_Confetti(&pos, 28, 6.f);
            PlaySound(SFX_POP);
        }
    }

    if (Pack_Running(CHAOS_BALLOON_BOMBS) || Pack_Running(CHAOS_BOUNCY_BOMBS) || Pack_Running(CHAOS_ROCKET_JUMP))
        Props_Bombs(play, link);

    /* Rocket Jump: the Megaton Hammer too, as it hits the ground */
    if (Pack_Running(CHAOS_ROCKET_JUMP))
    {
        if (gPackEv.hammer)
            sProps.hammerWait = 6;
        else if (sProps.hammerWait && !--sProps.hammerWait && Pack_Free(link))
        {
            link->actor.velocity.y = 18.f;
            link->invincibilityTimer = -10;
            ChaosLink_SafeFall();
            Pack_Blast(play, &link->actor.world.pos);
        }
    }

    /* Explosive Landing: a blast that hurts what's around, not Link */
    if (Pack_Running(CHAOS_EXPLOSIVE_LANDING) && gPackEv.landed && gPackEv.airFrames >= 8 && !(link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        link->invincibilityTimer = -15;
        Pack_Explode(play, &link->actor.world.pos);
    }

    if (Pack_Running(CHAOS_RUPEE_SPLASH) && gPackEv.hit)
        Props_RupeeSplash(play, link);

    /* Exploding Rupees: once a second at most, as the counter goes up */
    if (Pack_Running(CHAOS_EXPLODING_RUPEES) && gPackEv.rupees > 0 && !sProps.rupeeWait)
    {
        Pack_Blast(play, &link->actor.world.pos);
        Pack_Hurt(play, link, 4, 0);
        sProps.rupeeWait = FPS;
    }

    if (Pack_Running(CHAOS_SHY_ITEMS))
        Props_ShyItems(play, link);
}

/*
 * Drawing: changed for the picture only
 */
static PropSaved* Props_Save(Actor* a)
{
    PropSaved* s;

    for (int i = 0; i < sProps.savedCount; ++i)
    {
        if (sProps.saved[i].actor == a)
            return &sProps.saved[i];
    }
    if (sProps.savedCount >= MAX_SAVED)
        return NULL;
    s = &sProps.saved[sProps.savedCount++];
    s->actor = a;
    s->pos = a->world.pos;
    s->rot = a->shape.rot;
    s->scale = a->scale;
    return s;
}

static f32 Props_Height(Actor* a)
{
    f32 h;

    h = (a->focus.pos.y - a->world.pos.y) * 1.3f;
    if (h < 25.f)
        h = 25.f;
    if (h > 200.f)
        h = 200.f;
    return h;
}

static int Props_EnemyLook(void)
{
    return Pack_Running(CHAOS_UPSIDE_DOWN_WORLD) || Pack_Running(CHAOS_MOONWALKING_ENEMIES) || Pack_Running(CHAOS_FLAT_ENEMIES)
        || Pack_Running(CHAOS_NOODLE_ENEMIES) || Pack_Running(CHAOS_JELLY_ENEMIES) || Pack_Running(CHAOS_PANCAKE_ENEMIES);
}

void FunProps_PreDraw(PlayState* play)
{
    PropSaved* s;
    PropTimer* t;
    Player* link;
    Actor* fairy;
    View* view;
    f32 w;
    f32 d;
    int i;

    sProps.savedCount = 0;
    link = GET_PLAYER(play);
    if (!link)
        return;

    if (Props_EnemyLook())
    {
        i = 0;
        for (Actor* a = Pack_Enemies(play); a; a = a->next, ++i)
        {
            if (!a->update || !a->draw)
                continue;
            s = Props_Save(a);
            if (!s)
                break;
            if (Pack_Running(CHAOS_UPSIDE_DOWN_WORLD))
            {
                a->shape.rot.z += 0x8000;
                a->world.pos.y += Props_Height(a);
            }
            if (Pack_Running(CHAOS_MOONWALKING_ENEMIES))
                a->shape.rot.y += 0x8000;
            if (Pack_Running(CHAOS_FLAT_ENEMIES))
                a->scale.x *= 0.12f;
            else if (Pack_Running(CHAOS_NOODLE_ENEMIES))
            {
                a->scale.x *= 0.45f;
                a->scale.z *= 0.45f;
                a->scale.y *= 2.2f;
            }
            else if (Pack_Running(CHAOS_JELLY_ENEMIES))
            {
                w = Math_SinS((s16)(gChaosState.ticks * 0x1800 + i * 0x2400)) * 0.25f;
                a->scale.x *= 1.f + w;
                a->scale.z *= 1.f + w;
                a->scale.y *= 1.f - w;
            }
            if (Pack_Running(CHAOS_PANCAKE_ENEMIES))
            {
                t = Props_Timer(sProps.squashed, MAX_SQUASHED, a, 0);
                if (t)
                {
                    if (t->left > 8)
                        w = 0.12f;
                    else
                        w = 1.f + Math_SinS((s16)((8 - t->left) * 0x2000)) * 0.4f;
                    a->scale.y *= w;
                    a->scale.x *= 1.f + (1.f - w) * 0.6f;
                    a->scale.z *= 1.f + (1.f - w) * 0.6f;
                }
            }
        }
    }

    /* People, upside down too */
    if (Pack_Running(CHAOS_UPSIDE_DOWN_WORLD))
    {
        for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
        {
            if (!Pack_Person(a))
                continue;
            s = Props_Save(a);
            if (!s)
                break;
            a->shape.rot.z += 0x8000;
            a->world.pos.y += Props_Height(a);
        }
    }

    if (Pack_Running(CHAOS_GIANT_BOMBS))
    {
        for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_BOM || !a->draw)
                continue;
            s = Props_Save(a);
            if (!s)
                break;
            a->scale.x *= 3.f;
            a->scale.y *= 3.f;
            a->scale.z *= 3.f;
        }
    }

    /* The fairy */
    fairy = LINK_FAIRY(link);
    if (fairy && fairy->draw && (Pack_Running(CHAOS_HUGE_NAVI) || Pack_Running(CHAOS_CLINGY_FAIRY)))
    {
        s = Props_Save(fairy);
        if (s)
        {
            if (Pack_Running(CHAOS_HUGE_NAVI))
            {
                fairy->scale.x *= 10.f;
                fairy->scale.y *= 10.f;
                fairy->scale.z *= 10.f;
            }
            if (Pack_Running(CHAOS_CLINGY_FAIRY))
            {
                /* Right in front of the camera, a little off to the side */
                view = &play->view;
                d = Math_Vec3f_DistXYZ(&view->eye, &view->at);
                if (d > 1.f)
                {
                    fairy->world.pos.x = view->eye.x + (view->at.x - view->eye.x) / d * 28.f + Math_SinS((s16)(gChaosState.ticks * 0x500)) * 4.f;
                    fairy->world.pos.y = view->eye.y + (view->at.y - view->eye.y) / d * 28.f + Math_CosS((s16)(gChaosState.ticks * 0x700)) * 3.f;
                    fairy->world.pos.z = view->eye.z + (view->at.z - view->eye.z) / d * 28.f;
                }
            }
        }
    }
}

void FunProps_PostDraw(PlayState* play)
{
    PropSaved* s;

    for (int i = sProps.savedCount - 1; i >= 0; --i)
    {
        s = &sProps.saved[i];
        s->actor->world.pos = s->pos;
        s->actor->shape.rot = s->rot;
        s->actor->scale = s->scale;
    }
    sProps.savedCount = 0;
}

int FunProps_WantsLink(void)
{
    return Pack_Running(CHAOS_TINY_SWORD) || Pack_Running(CHAOS_GIANT_SWORD) || Pack_Running(CHAOS_MUSTACHE_DAY);
}

/* Mustache Day: Link's own is on his head, in the world: a handlebar under
 * his nose, its ends curled up past his cheeks (in his head's frame,
 * Pack_HeadFrame: +x forward, -y up) */
void FunProps_DrawWorld(PlayState* play)
{
    if (!sProps.headSet)
        return;
    sProps.headSet = 0;
    if (!Pack_Running(CHAOS_MUSTACHE_DAY))
        return;
    K3_Begin(play, 0);
    for (int e = -1; e <= 1; e += 2)
    {
        K3_Part(K3_BALL, &sProps.head, 830.f, -330.f, e * 160.f, 150.f, 150.f, 340.f, 0x2a1a10ff);
        K3_Part(K3_BALL, &sProps.head, 800.f, -390.f, e * 370.f, 130.f, 150.f, 200.f, 0x2a1a10ff);
        K3_Part(K3_BALL, &sProps.head, 740.f, -480.f, e * 490.f, 110.f, 160.f, 110.f, 0x2a1a10ff);
    }
}

/* Tiny and Giant Sword: the hand holding it, drawn at another size where it
 * is, without changing the matrix (the game works out where the sword hits
 * from it, after this) */
void FunProps_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    Player* link;
    f32 s;

    if (limbIndex == LIMB_HEAD && Pack_Running(CHAOS_MUSTACHE_DAY) && GET_PLAYER(play))
        sProps.headSet = Pack_HeadFrame(GET_PLAYER(play), &sProps.head, pos, rot);
    if (limbIndex != LIMB_L_HAND || !*dList)
        return;
    if (Pack_Running(CHAOS_TINY_SWORD))
        s = 0.35f;
    else if (Pack_Running(CHAOS_GIANT_SWORD))
        s = 2.5f;
    else
        return;
    link = GET_PLAYER(play);
    if (!link || !Props_IsSword(link))
        return;

    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Push();
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Scale(s, s, s, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, Matrix_Finalize(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, *dList);
    Matrix_Pop();
    CLOSE_DISPS();
    *dList = NULL;
}

/*
 * Over the picture: party hats, googly eyes, mustaches, balloons, the bomb
 * on Link's head
 */
static void Props_Hat(Gfx** dl, int x, int y, int size, u32 color)
{
    int h;
    int half;

    h = size * 2;
    for (int i = 0; i < h; i += 2)
    {
        half = size * (h - i) / h / 2 + 1;
        Pack_Rect(dl, x - half, y - i - 2, x + half, y - i, ((i / 4) & 1) ? 0xffffffff : color);
    }
    Pack_Circle(dl, x, y - h - 1, size / 4 + 1, 0xffe040ff);
}

static void Props_Eyes(Gfx** dl, int x, int y, int size, int seed)
{
    int r;
    int ox;
    int oy;

    r = size / 2 + 1;
    for (int e = -1; e <= 1; e += 2)
    {
        ox = (int)(Math_SinS((s16)(gChaosState.ticks * 0x1300 + seed * 0x2100 + e * 0x1800)) * r * 0.45f);
        oy = (int)(Math_CosS((s16)(gChaosState.ticks * 0x1700 + seed * 0x1900)) * r * 0.45f);
        Pack_Circle(dl, x + e * (r + 1), y, r, 0xffffffff);
        Pack_Circle(dl, x + e * (r + 1) + ox, y + oy, r / 2 + 1, 0x101010ff);
    }
}

static void Props_Mustache(Gfx** dl, int x, int y, int size)
{
    int r;

    r = size / 3 + 1;
    Pack_Circle(dl, x - r, y, r, 0x2a1a10ff);
    Pack_Circle(dl, x + r, y, r, 0x2a1a10ff);
    Pack_Circle(dl, x - r * 2 - r / 2, y - r / 2, r / 2 + 1, 0x2a1a10ff);
    Pack_Circle(dl, x + r * 2 + r / 2, y - r / 2, r / 2 + 1, 0x2a1a10ff);
}

static void Props_DressUp(PlayState* play, Gfx** dl, Actor* a, int i, int enemy)
{
    f32 x;
    f32 y;
    f32 w;
    int size;

    if (!a->draw || Math_Vec3f_DistXYZ(&a->focus.pos, &play->view.eye) > DRAW_RANGE)
        return;
    if (!Pack_Project(play, &a->focus.pos, &x, &y, &w))
        return;
    size = (int)(2200.f / w);
    if (size < 3)
        return;
    if (size > 30)
        size = 30;
    if (Pack_Running(CHAOS_PARTY_HATS))
        Props_Hat(dl, (int)x, (int)y - size / 2, size, kPackColors[i % 7]);
    if (Pack_Running(CHAOS_GOOGLY_EYES) && enemy)
        Props_Eyes(dl, (int)x, (int)y, size, i);
    if (Pack_Running(CHAOS_MUSTACHE_DAY))
        Props_Mustache(dl, (int)x, (int)y + size / 2 + 1, size);
}

void FunProps_DrawHud(PlayState* play, Gfx** dl)
{
    Player* link;
    f32 x;
    f32 y;
    f32 w;
    int i;
    int r;
    Vec3f pos;

    link = GET_PLAYER(play);
    if (!link)
        return;

    if (Pack_Running(CHAOS_PARTY_HATS) || Pack_Running(CHAOS_GOOGLY_EYES) || Pack_Running(CHAOS_MUSTACHE_DAY))
    {
        i = 0;
        for (Actor* a = Pack_Enemies(play); a; a = a->next)
        {
            if (Pack_LiveEnemy(a))
                Props_DressUp(play, dl, a, i++, 1);
        }
        if (Pack_Running(CHAOS_PARTY_HATS) || Pack_Running(CHAOS_MUSTACHE_DAY))
        {
            for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
            {
                if (Pack_Person(a))
                    Props_DressUp(play, dl, a, i++, 0);
            }
        }
    }

    /* Balloon Bombs: each bomb hangs from a balloon */
    if (Pack_Running(CHAOS_BALLOON_BOMBS))
    {
        i = 0;
        for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
        {
            if (a->id != ACTOR_EN_BOM || !a->draw || a == link->heldActor)
                continue;
            pos = a->world.pos;
            pos.y += 30.f;
            if (!Pack_Project(play, &pos, &x, &y, &w))
                continue;
            r = (int)(1400.f / w);
            if (r < 2 || r > 40)
                continue;
            Pack_Rect(dl, (int)x, (int)y, (int)x + 1, (int)y + r * 2, 0xe0e0e0ff);
            Pack_Circle(dl, (int)x, (int)y - r, r, kPackColors[i++ % 7]);
            Pack_Circle(dl, (int)x - r / 3, (int)y - r - r / 3, r / 4 + 1, 0xffffffa0);
        }
    }

    /* Ticking Head: a lit bomb on top of Link's head */
    if (Pack_Running(CHAOS_TICKING_HEAD))
    {
        pos = link->actor.focus.pos;
        pos.y += 18.f;
        if (Pack_Project(play, &pos, &x, &y, &w))
        {
            r = (int)(1500.f / w);
            if (r >= 3 && r < 40)
            {
                Pack_Circle(dl, (int)x, (int)y, r, 0x202040ff);
                Pack_Circle(dl, (int)x - r / 3, (int)y - r / 3, r / 4 + 1, 0x8080c0ff);
                Pack_Rect(dl, (int)x - 1, (int)y - r - r / 2, (int)x + 1, (int)y - r + 1, 0xc0a080ff);
                if (gChaosState.ticks & 2)
                    Pack_Circle(dl, (int)x, (int)y - r - r / 2, r / 4 + 1, 0xffc040ff);
            }
        }
    }
}

/*
 * The hooks
 */
int FunProps_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_MOONWALKING_ENEMIES:
    case CHAOS_FLAT_ENEMIES:
    case CHAOS_NOODLE_ENEMIES:
    case CHAOS_JELLY_ENEMIES:
    case CHAOS_HOME_RUN:
    case CHAOS_PANCAKE_ENEMIES:
    case CHAOS_GOOGLY_EYES:
    case CHAOS_PARTY_POPPERS:
        return Pack_EnemyCount(play) > 0;
    case CHAOS_PARTY_HATS:
    case CHAOS_UPSIDE_DOWN_WORLD:
    case CHAOS_KAMIKAZE:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    case CHAOS_HUGE_NAVI:
    case CHAOS_CLINGY_FAIRY:
    {
        Player* link = GET_PLAYER(play);
        return link && LINK_FAIRY(link) != NULL;
    }
    case CHAOS_EXPLODING_RUPEES:
    case CHAOS_RUPEE_SPLASH:
        return gSave.info.playerData.rupees > 0;
    }
    return 1;
}

void FunProps_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_KAMIKAZE:
        for (int i = 0; i < MAX_KAMIKAZE; ++i)
            sProps.kamikaze[i].left = 0;
        break;
    case CHAOS_PANCAKE_ENEMIES:
        for (int i = 0; i < MAX_SQUASHED; ++i)
            sProps.squashed[i].left = 0;
        break;
    case CHAOS_TICKING_HEAD:
        PlaySound(SFX_FUSE);
        break;
    }
}

void FunProps_End(PlayState* play, int effect)
{
    Player* link;
    Vec3f pos;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_SHY_ITEMS:
        Props_ShyRestore(play);
        break;
    case CHAOS_TICKING_HEAD:
        if (link)
        {
            pos = link->actor.focus.pos;
            pos.y += 15.f;
            Pack_Blast(play, &pos);
            Pack_Hurt(play, link, 8, 0);
        }
        break;
    }
}

void FunProps_Paused(PlayState* play)
{
    /* Ticking Head ticks on, quietly: nothing to do */
}

void FunProps_NewScene(void)
{
    for (int i = 0; i < MAX_FLIGHTS; ++i)
        sProps.flights[i].actor = NULL;
    for (int i = 0; i < MAX_SQUASHED; ++i)
        sProps.squashed[i].left = 0;
    for (int i = 0; i < MAX_BOUNCES; ++i)
        sProps.bounces[i].left = 0;
    for (int i = 0; i < MAX_KAMIKAZE; ++i)
        sProps.kamikaze[i].left = 0;
    for (int i = 0; i < MAX_SHY; ++i)
        sProps.shy[i].actor = NULL;
    sProps.savedCount = 0;
    sProps.hammerWait = 0;
}
