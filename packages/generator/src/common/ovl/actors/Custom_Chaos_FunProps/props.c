/*
 * Fork: Chaos Mode's "Fun" packs (see fun_local.h): enemies, people,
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
    return Pack_Running(CHAOS_TINY_SWORD) || Pack_Running(CHAOS_GIANT_SWORD) || Pack_Running(CHAOS_MUSTACHE_DAY)
        || Pack_Running(CHAOS_GOOGLY_EYES) || Pack_Running(CHAOS_PARTY_HATS) || Pack_Running(CHAOS_BALLOON_BOMBS)
        || Pack_Running(CHAOS_TICKING_HEAD);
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
 * In the world: party hats, googly eyes, mustaches, balloons, the bomb on
 * Link's head
 */
static int Props_Near(PlayState* play, Actor* a)
{
    /* Not under the ground still: Wolfos are flat there, Stalchildren far below their place */
    return a->draw && a->scale.y > a->scale.x * 0.05f && a->shape.yOffset * a->scale.y > -15.f
        && Math_Vec3f_DistXYZ(&a->focus.pos, &play->view.eye) < DRAW_RANGE;
}

/* The game aims at the middle of most enemies, about where their face is.
 * These lean and bow: where their head is, from their skeleton as it stands */
typedef struct
{
    s16 id;
    u16 skelAnime;  /* Its place in the actor */
    u8  limb;       /* The head */
    s16 x;          /* The head's middle, in the limb */
    s16 y;
}
PropHead;

static const PropHead kHeads[] = {
#if defined(GAME_OOT)
    { ACTOR_EN_SKB, 0x13c, 10,  700, 800 },
    { ACTOR_EN_WF,  0x178, 16, 1200, 600 },
#else
    { ACTOR_EN_SKB, 0x144, 10,  700, 800 },
    { ACTOR_EN_WF,  0x144, 16, 1200, 600 },
#endif
};

/* A limb of a skeleton, as in the object files */
typedef struct
{
    Vec3s   pos;
    u8      child;
    u8      sibling;
}
PropLimb;

/* pos: from a point of the limb `want` to where it is */
static int Props_LimbPos(void** limbs, Vec3s* joints, int i, int want, Vec3f* pos)
{
    PropLimb* limb;
    Vec3f at;
    int found;

    limb = SEGMENTED_TO_VIRTUAL(limbs[i]);
    Math_Vec3s_ToVec3f(&at, i ? &limb->pos : joints);
    found = i == want;
    Matrix_Push();
    Matrix_TranslateRotateZYX(&at, &joints[i + 1]);
    if (found)
    {
        at = *pos;
        Matrix_MultVec3f(&at, pos);
    }
    else if (limb->child != 0xff)
        found = Props_LimbPos(limbs, joints, limb->child, want, pos);
    Matrix_Pop();
    if (!found && limb->sibling != 0xff)
        found = Props_LimbPos(limbs, joints, limb->sibling, want, pos);
    return found;
}

/* The middle of an actor's head: 1 if it is measured, 0 if it's only where the game aims */
static int Props_Head(PlayState* play, Actor* a, Vec3f* pos)
{
    SkelAnime* skel;
    u32 segment;

    *pos = a->focus.pos;
    for (int i = 0; i < ARRAY_COUNT(kHeads); ++i)
    {
        if (kHeads[i].id != a->id)
            continue;
        skel = (void*)((u8*)a + kHeads[i].skelAnime);
        pos->x = kHeads[i].x;
        pos->y = kHeads[i].y;
        pos->z = 0.f;
        segment = gSegments[6];
        Actor_SetObjectDependency(play, a);
        Matrix_Push();
        Matrix_SetTranslateRotateYXZ(a->world.pos.x, a->world.pos.y + a->shape.yOffset * a->scale.y, a->world.pos.z, &a->shape.rot);
        Matrix_Scale(a->scale.x, a->scale.y, a->scale.z, MTXMODE_APPLY);
        Props_LimbPos(skel->skeleton, skel->jointTable, 0, kHeads[i].limb, pos);
        Matrix_Pop();
        gSegments[6] = segment;
        return 1;
    }
    return 0;
}

/* The front of an actor's face, looking at the camera: r how far it is from its middle */
static void Props_FaceFrame(PlayState* play, Actor* a, MtxF* f, f32 r, f32 y)
{
    Vec3f pos;

    Props_Head(play, a, &pos);
    r /= Math_Vec3f_DistXYZ(&pos, &play->view.eye);
    pos.x += (play->view.eye.x - pos.x) * r;
    pos.y += (play->view.eye.y - pos.y) * r + y;
    pos.z += (play->view.eye.z - pos.z) * r;
    K3_Frame(f, &pos, Math_Vec3f_Pitch(&pos, &play->view.eye), Math_Vec3f_Yaw(&pos, &play->view.eye), 0, 1.f);
}

/* A handlebar mustache, w half as wide */
static void Props_FaceMustache(const MtxF* f, f32 y, f32 w)
{
    for (int e = -1; e <= 1; e += 2)
    {
        K3_Part(K3_BALL, f, e * w * 0.27f, y, 0.f, w * 0.66f, w * 0.32f, w * 0.42f, 0x3a2414ff);
        K3_Part(K3_BALL, f, e * w * 0.63f, y + w * 0.04f, 0.f, w * 0.49f, w * 0.27f, w * 0.37f, 0x3a2414ff);
        K3_Part(K3_BALL, f, e * w * 0.87f, y + w * 0.2f, 0.f, w * 0.26f, w * 0.32f, w * 0.27f, 0x3a2414ff);
        K3_Part(K3_BALL, f, e * w * 0.84f, y + w * 0.38f, 0.f, w * 0.19f, w * 0.23f, w * 0.19f, 0x3a2414ff);
    }
}

/* Two balls whose pupils roll, each its own way */
static void Props_FaceEyes(const MtxF* f, f32 size, int seed)
{
    f32 x;
    f32 px;
    f32 py;

    for (int e = -1; e <= 1; e += 2)
    {
        x = e * size * 0.52f;
        px = x + Math_SinS((s16)(gChaosState.ticks * 0x1300 + seed * 0x2100 + e * 0x1800)) * size * 0.17f;
        py = Math_CosS((s16)(gChaosState.ticks * 0x1700 + seed * 0x1900)) * size * 0.17f;
        K3_Part(K3_BALL, f, x, 0.f, 0.f, size, size, size, 0xffffffff);
        K3_Part(K3_BALL, f, px, py, size * 0.36f, size * 0.48f, size * 0.48f, size * 0.36f, 0x101018ff);
        K3_Part(K3_BALL, f, px - size * 0.09f, py + size * 0.1f, size * 0.51f, size * 0.13f, size * 0.13f, size * 0.08f, 0xffffffff);
    }
}

static void Props_WorldFaces(PlayState* play)
{
    MtxF f;
    f32 size;
    f32 near;
    int i;

    K3_Begin(play, 0);
    i = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next, ++i)
    {
        if (!Pack_LiveEnemy(a) || !Props_Near(play, a))
            continue;
        /* As big as the enemy: its hit cylinder says it */
        size = a->colChkInfo.cylRadius * 0.7f;
        size = size < 11.f ? 11.f : size > 24.f ? 24.f : size;
        /* Right in front of the camera, small enough to see past */
        near = Math_Vec3f_DistXYZ(&a->focus.pos, &play->view.eye) * 0.12f;
        if (size > near)
            size = near;
        Props_FaceFrame(play, a, &f, size * 0.9f, 0.f);
        if (Pack_Running(CHAOS_GOOGLY_EYES))
            Props_FaceEyes(&f, size, i);
        if (Pack_Running(CHAOS_MUSTACHE_DAY))
            Props_FaceMustache(&f, size * -0.8f, size * 0.95f);
    }
    if (!Pack_Running(CHAOS_MUSTACHE_DAY))
        return;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        /* On people only from the front */
        if (!Pack_Person(a) || !Props_Near(play, a)
            || Math_CosS((s16)(Math_Vec3f_Yaw(&a->focus.pos, &play->view.eye) - a->shape.rot.y)) < 0.2f)
            continue;
        Props_FaceFrame(play, a, &f, 10.f, -4.f);
        Props_FaceMustache(&f, 0.f, 8.f);
    }
}

/* A party hat, in the world: a striped cone on the top of its head, a pompon, its base's frill */
static void Props_WorldHat(PlayState* play, Actor* a, int i)
{
    Vec3f pos;
    MtxF f;
    f32 top;
    f32 k;
    u32 color;
    int head;

    if (!Props_Near(play, a))
        return;
    head = Props_Head(play, a, &pos);
    pos.y += 8.f;
    top = a->world.pos.y + a->colChkInfo.cylHeight;
    if (!head && a->colChkInfo.cylHeight && top > pos.y && top < pos.y + 60.f)
        pos.y = top;
    k = a->colChkInfo.cylRadius > 30 ? 1.7f : 1.15f;
    color = kPackColors[i % 7];
    K3_Frame(&f, &pos, 0, a->shape.rot.y, (s16)(0x500 + Math_SinS((s16)(gChaosState.ticks * 0x400 + i * 0x3000)) * 0x200), k);
    K3_Part(K3_CONE, &f, 0.f, 11.f, 0.f, 15.f, 24.f, 15.f, color);
    K3_Part(K3_CYL, &f, 0.f, 3.f, 0.f, 13.6f, 2.2f, 13.6f, 0xffffffff);
    K3_Part(K3_CYL, &f, 0.f, 9.f, 0.f, 9.8f, 2.2f, 9.8f, 0xffffffff);
    K3_Part(K3_CYL, &f, 0.f, 15.f, 0.f, 6.f, 2.2f, 6.f, 0xffffffff);
    K3_Part(K3_BALL, &f, 0.f, 23.5f, 0.f, 6.f, 6.f, 6.f, 0xffe040ff);
    for (int e = 0; e < 6; ++e)
        K3_Part(K3_BALL, &f, Math_SinS(e * 0x2aaa) * 7.f, -0.5f, Math_CosS(e * 0x2aaa) * 7.f, 3.5f, 3.f, 3.5f, 0xffe040ff);
}

static void Props_WorldHats(PlayState* play)
{
    int i;

    K3_Begin(play, 0);
    i = 0;
    for (Actor* a = Pack_Enemies(play); a; a = a->next)
    {
        if (Pack_LiveEnemy(a))
            Props_WorldHat(play, a, i++);
    }
    for (Actor* a = play->actorCtx.actors[ACTORCAT_NPC].first; a; a = a->next)
    {
        if (Pack_Person(a))
            Props_WorldHat(play, a, i++);
    }
}

/* Balloon Bombs: each hangs from a balloon */
static void Props_WorldBalloons(PlayState* play, Player* link)
{
    Vec3f from;
    Vec3f to;
    MtxF f;
    u32 color;
    int i;

    K3_Begin(play, 0);
    i = 0;
    for (Actor* a = play->actorCtx.actors[ACTORCAT_EXPLOSIVE].first; a; a = a->next)
    {
        if (a->id != ACTOR_EN_BOM || !a->draw || a == link->heldActor)
            continue;
        color = kPackColors[i % 7];
        from = a->world.pos;
        from.y += 12.f;
        to = a->world.pos;
        to.x += 3.f * Math_SinS((s16)(gChaosState.ticks * 0x500 + i * 0x4000));
        to.y += 52.f;
        K3_Beam(&from, &to, 0.7f, 0xe8e8e8ff);
        K3_Frame(&f, &to, 0, 0, (s16)(Math_SinS((s16)(gChaosState.ticks * 0x500 + i * 0x4000)) * 0x500), 1.f);
        K3_Part(K3_CONE, &f, 0.f, 1.f, 0.f, 4.f, 4.f, 4.f, color);
        K3_Part(K3_BALL, &f, 0.f, 19.f, 0.f, 28.f, 34.f, 28.f, color);
        K3_Part(K3_CONE, &f, 0.f, 4.f, 0.f, 17.f, -9.f, 17.f, color);
        K3_Part(K3_BALL, &f, -6.f, 27.f, 9.f, 6.f, 8.f, 5.f, 0xffffffff);
        i++;
    }
}

/* Mustache Day: Link's own is on his head, in the world: a handlebar under
 * his nose, its ends curled up past his cheeks (in his head's frame,
 * Pack_HeadFrame: +x forward, -y up) */
static void Props_WorldMustache(PlayState* play)
{
    if (!sProps.headSet)
        return;
    sProps.headSet = 0;
    K3_Begin(play, 0);
    for (int e = -1; e <= 1; e += 2)
    {
        K3_Part(K3_BALL, &sProps.head, 770.f, -58.f, e * 95.f, 150.f, 110.f, 230.f, 0x3a2414ff);
        K3_Part(K3_BALL, &sProps.head, 730.f, -72.f, e * 220.f, 130.f, 95.f, 170.f, 0x3a2414ff);
        K3_Part(K3_BALL, &sProps.head, 690.f, -125.f, e * 305.f, 95.f, 110.f, 90.f, 0x3a2414ff);
        K3_Part(K3_BALL, &sProps.head, 680.f, -190.f, e * 295.f, 65.f, 80.f, 65.f, 0x3a2414ff);
    }
}

void FunProps_DrawWorld(PlayState* play)
{
    Player* link;
    Vec3f pos;
    MtxF f;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Pack_Running(CHAOS_MUSTACHE_DAY))
        Props_WorldMustache(play);
    if (Pack_Running(CHAOS_MUSTACHE_DAY) || Pack_Running(CHAOS_GOOGLY_EYES))
        Props_WorldFaces(play);
    if (Pack_Running(CHAOS_PARTY_HATS))
        Props_WorldHats(play);
    if (Pack_Running(CHAOS_BALLOON_BOMBS))
        Props_WorldBalloons(play, link);
    if (Pack_Running(CHAOS_TICKING_HEAD))
    {
        /* On top of his head */
        pos = link->actor.focus.pos;
        pos.y += 21.f;
        K3_Begin(play, 0);
        K3_Frame(&f, &pos, 0, link->actor.shape.rot.y, 0, 0.9f + 0.06f * Math_SinS((s16)(gChaosState.ticks * 0x1800)));
        K3_Bomb(&f, 0);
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
