#ifndef CUSTOM_CHAOS_LOONY_TAKEN_H
#define CUSTOM_CHAOS_LOONY_TAKEN_H

/*
 * Fork: what a "Loony" effect takes away of the area's own (pots, signs,
 * chests, enemies...): it does nothing while it is carried, is far below the
 * ground once it is put away, and stands where it stood when it is given back.
 */
#include "loony_local.h"

#define PUT_AWAY        4000.f          /* So far under where it was */

typedef struct
{
    Actor*  actor;
    s16     id;
    u8      cat;
    u8      away;           /* 0: it is being carried */
    Vec3f   home;
}
LoonyTaken;

/* Its place in the list, -1: full */
WILD_SHARED int Taken_Add(LoonyTaken* list, int count, Actor* a)
{
    for (int i = 0; i < count; ++i)
    {
        if (list[i].actor)
            continue;
        list[i].actor = a;
        list[i].id = a->id;
        list[i].cat = a->category;
        list[i].home = a->world.pos;
        list[i].away = 0;
        return i;
    }
    return -1;
}

WILD_SHARED int Taken_Ok(PlayState* play, const LoonyTaken* t)
{
    return t->actor && Brawl_ActorOk(play, t->actor, t->cat) && t->actor->id == t->id;
}

WILD_SHARED int Taken_Is(const LoonyTaken* list, int count, const Actor* a)
{
    for (int i = 0; i < count; ++i)
    {
        if (list[i].actor == a)
            return 1;
    }
    return 0;
}

/* Every frame: none of them does anything */
WILD_SHARED void Taken_Keep(PlayState* play, LoonyTaken* list, int count)
{
    for (LoonyTaken* t = list; t < list + count; ++t)
    {
        if (!t->actor)
            continue;
        if (!Taken_Ok(play, t))
        {
            t->actor = NULL;
            continue;
        }
        t->actor->freezeTimer = 3;
        if (!t->away)
            continue;
        t->actor->world.pos = t->home;
        t->actor->world.pos.y -= PUT_AWAY;
    }
}

/* Free again where it is now */
static inline void Taken_Free(PlayState* play, LoonyTaken* t)
{
    if (Taken_Ok(play, t))
        t->actor->freezeTimer = 0;
    t->actor = NULL;
}

static inline void Taken_Back(PlayState* play, LoonyTaken* t)
{
    if (Taken_Ok(play, t))
        t->actor->world.pos = t->home;
    Taken_Free(play, t);
}

/* What an area has standing around: pots, signs, rocks, crates, chests, bushes and trees */
#define LOOSE_ALL       8
#define LOOSE_SMALL     5               /* ...only the first of them */
WILD_SHARED int Taken_Loose(Player* link, const Actor* a, int kinds)
{
    static const s16 kThings[LOOSE_ALL] = {
        ACTOR_OBJ_TSUBO, ACTOR_EN_KANBAN, ACTOR_EN_ISHI, ACTOR_OBJ_KIBAKO, ACTOR_EN_KUSA, ACTOR_EN_BOX, ACTOR_OBJ_KIBAKO2, ACTOR_EN_WOOD02,
    };

    if (!a->update || !a->draw || a->parent || a == link->heldActor)
        return 0;
    for (int i = 0; i < kinds; ++i)
    {
        if (a->id == kThings[i])
            return 1;
    }
    return 0;
}

#endif
