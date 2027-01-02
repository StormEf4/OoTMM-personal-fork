/*
 * Fork: Chaos Mode's "Wild" packs (see Custom_Chaos_Brawl/wild_local.h):
 * memes. Coffin Dance, Skibidi Pots, Bonk Jail, Dove Jump, Trolley Problem
 * and BEN.
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/wild_local.h"
#include "../Custom_Chaos/chaos_gear.h"

#define BEARERS         6               /* Coffin Dance */
#define CARRY           4.2f
#define COFFIN_HIGH     44.f
#define HEADS           6               /* Skibidi Pots */
#define HEAD_FAR        420.f
#define NECK            62.f            /* Its longest */
#define JAIL            (5 * FPS)
#define JAIL_ROOM       26.f
#define DOVES           14
#define TRACK           9               /* Trolley Problem: pieces of 60 */
#define TRAGEDY         5               /* Cuccos on it */
#define ROLL_TIME       (6 * FPS)       /* Until it gets there */
#define INTRO           (3 * FPS / 2)
#define AVENGERS        6
#define BEN_SPEED       7.f
#define BEN_NEAR        38.f
#define SFX_CROW        0x2813          /* NA_SE_EV_CHICKEN_CRY_M */
#define SFX_CLUCK       0x2811          /* NA_SE_EV_CHICKEN_CRY_N */
#define SFX_CLAP        0x184d
#define SFX_CHAIN       NA_SE_EV_METALDOOR_CLOSE

typedef struct
{
    Actor*  pot;                /* The scene's, or NULL: one of ours */
    Vec3f   foot;               /* Its mouth */
    Vec3f   head;
    s16     yaw;
    s16     pitch;
    u8      on;
    u8      grown;              /* Up to 20 */
    u8      snap;               /* Frames of its bite */
    u8      wait;
}
MemeHead;

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    s16     yaw;
    u8      left;
}
MemeDove;

typedef struct
{
    Vec3f   pos;
    s16     yaw;
    f32     vy;
    u8      dive;
}
MemeHen;

enum
{
    TROLLEY_NONE,
    TROLLEY_ROLLS,
    TROLLEY_TURNED,
    TROLLEY_HIT_HIM,
    TROLLEY_TRAGEDY,
    TROLLEY_REVENGE,
};

static struct
{
    u16         frames;
    /* Coffin Dance */
    u8          carried;
    s16         carryYaw;
    s16         carryTo;
    u16         beat;
    MtxF        chests[BEARERS];
    u8          chestSet[BEARERS];
    int         bearer;
    /* Skibidi Pots */
    MemeHead    heads[HEADS];
    MtxF        headAt;         /* Of the one that is being drawn */
    /* Bonk Jail */
    u8          jail;
    Vec3f       jailAt;
    f32         jailUp;
    /* Dove Jump */
    MemeDove    doves[DOVES];
    u8          doveAt;
    u8          slow;
    u8          inJump;
    /* Trolley Problem */
    u8          trolley;
    u16         trolleyAge;
    Vec3f       track;          /* Its middle */
    s16         trackYaw;
    Vec3f       goron;
    f32         goronTurn;
    s16         goronYaw;
    MemeHen     hens[AVENGERS];
    WildView    view;
    /* BEN */
    Vec3f       ben;
    s16         benYaw;
    u8          benSet;
    u8          benWait;
}
sMeme;

static int Meme_On(int effect)
{
    return Pack_Running(effect);
}

/*
 * Coffin Dance
 */
static void Meme_Coffin(PlayState* play, Player* link)
{
    Vec3f to;
    s16 turn;

    if (!sMeme.carried)
    {
        if (!gChaosState.ctrl || !Pack_Standing(link))
            return;
        sMeme.carried = 1;
        sMeme.beat = 0;
        sMeme.carryYaw = sMeme.carryTo = link->actor.shape.rot.y;
        PlaySound(NA_SE_EV_WOODBOX_BREAK);
        Pack_Voice(link, VOICE_SURPRISE);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_SMOKE, 10, 4.f, 0xf0e8e0d0);
    }
    if (!gChaosState.ctrl || !Pack_Free(link) || (link->stateFlags1 & P1_WATER))
    {
        sMeme.carried = 0;
        return;
    }
    sMeme.beat++;
    Brawl_BlockInput(Wild_Input(play));
    Pack_Hold();
    LINK_SPEED(link) = 0.f;
    Wild_Safe(link);
    /* Round the area, turning before each wall and edge */
    if (sMeme.beat % 6 == 0)
    {
        for (int i = 0; i < 8; ++i)
        {
            turn = (s16)((i & 1 ? -1 : 1) * ((i + 1) / 2) * 0x1400);
            to = Pack_Ahead(&link->actor.world.pos, sMeme.carryTo + turn, 130.f, 0.f);
            if (Pack_Blocked(play, &link->actor.world.pos, &to) || fabsf(Pack_FloorAt(play, &to, 60.f) - link->actor.world.pos.y) > 60.f)
                continue;
            sMeme.carryTo += turn + (s16)Pack_RandF(-0x700, 0x700);
            break;
        }
    }
    Math_ScaledStepToS(&sMeme.carryYaw, sMeme.carryTo, 0x380);
    Brawl_Turn(link, sMeme.carryYaw);
    Brawl_Push(link, sMeme.carryYaw, CARRY);
    /* The beat */
    if (sMeme.beat % 10 == 0)
        PlaySound(sMeme.beat % 20 ? SFX_CLAP : SFX_THUD);
    if (sMeme.beat % 40 == 35)
        PlaySound(NA_SE_EV_FROG_CRY_0);
}

/* Six of him, in suits: their legs dance, their arms hold it up. Their faces
 * and hands keep their light, the rest of them is black */
static s32 Meme_Bearer(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    static const Lights1 kSuit = gdSPDefLights1(14, 14, 18, 52, 52, 62, 40, 90, 60);
    static const Lights1 kSkin = gdSPDefLights1(105, 100, 100, 180, 175, 165, 40, 90, 60);
    int side;
    int skin;
    s16 step;

    side = (int)(s32)arg;
    step = (s16)(Math_SinS((s16)(sMeme.beat * 0xccc)) * 0x1500);
    skin = limb == LIMB_HEAD || limb == LIMB_L_HAND || limb == LIMB_R_HAND;
    OPEN_DISPS(play->state.gfxCtx);
    if (skin)
    {
        gSPSetLights1(POLY_OPA_DISP++, (*(Lights1*)&kSkin));
    }
    else
    {
        gSPSetLights1(POLY_OPA_DISP++, (*(Lights1*)&kSuit));
    }
    CLOSE_DISPS();
    switch (limb)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = (s16)(0x7c00 + (limb == LIMB_L_THIGH ? step : -step));
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = 0;
        rot->z = (s16)(0x700 + ((limb == LIMB_L_SHIN) == (step > 0) ? 0 : ABS(step)));
        break;
    case LIMB_L_FOOT:
    case LIMB_R_FOOT:
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* The arm next to the coffin up, the other one swings */
        rot->x = rot->y = 0;
        rot->z = (limb == LIMB_L_SHOULDER) == (side > 0) ? 0x0700 : (s16)(0x7800 - step);
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = rot->y = 0;
        rot->z = 0;
        break;
    case LIMB_L_HAND:
        Gear_EmptyHand(GET_PLAYER(play), dl);
        break;
    case LIMB_SHEATH:
        *dl = NULL;
        break;
    case LIMB_UPPER:
    case LIMB_TORSO:
        Matrix_Push();
        Matrix_TranslateRotateZYX(pos, rot);
        Matrix_Get(&sMeme.chests[sMeme.bearer]);
        Matrix_Pop();
        sMeme.chestSet[sMeme.bearer] = 1;
        break;
    }
    return 0;
}

static void Meme_DrawCoffin(PlayState* play, Player* link)
{
    static const s8 kPlace[BEARERS][2] = { { 21, 30 }, { 23, 0 }, { 19, -30 }, { -21, 30 }, { -23, 0 }, { -19, -30 } };
    MtxF f;
    Vec3f pos;
    Vec3f p;
    f32 up;
    s16 roll;

    up = fabsf(Math_SinS((s16)(sMeme.beat * 0xccc))) * 5.f;
    roll = (s16)(Math_SinS((s16)(sMeme.beat * 0x666)) * 0x500);
    pos = link->actor.world.pos;
    pos.y += COFFIN_HIGH - 4.f + up;
    /* His head goes first */
    K3_Frame(&f, &pos, 0, sMeme.carryYaw + 0x8000, roll, 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_COFFIN, &f, 0);
    if (!Wild_CanDrawLink(link))
        return;
    for (int i = 0; i < BEARERS; ++i)
    {
        p = Pack_Ahead(&link->actor.world.pos, sMeme.carryYaw, kPlace[i][1], up * 0.6f);
        p = Pack_Ahead(&p, sMeme.carryYaw + 0x4000, kPlace[i][0], 0.f);
        sMeme.bearer = i;
        sMeme.chestSet[i] = 0;
        Wild_DrawLink(play, &p, 0, sMeme.carryYaw, 0, 1.f, NULL, 0x14141800, NULL, Meme_Bearer, (void*)(s32)(kPlace[i][0] > 0 ? -1 : 1));
    }
    K3_Begin(play, 0);
    for (int i = 0; i < BEARERS; ++i)
    {
        if (!sMeme.chestSet[i])
            continue;
        p.x = sMeme.chests[i].xw;
        p.y = sMeme.chests[i].yw + 6.f;
        p.z = sMeme.chests[i].zw;
        p = Pack_Ahead(&p, sMeme.carryYaw, 4.4f, 0.f);
        K3_Frame(&f, &p, 0, sMeme.carryYaw, 0, 0.62f);
        K3_Model(K3M_SUIT_FRONT, &f, 0);
    }
}

/*
 * Skibidi Pots
 */
static void Meme_HeadsFind(PlayState* play, Player* link)
{
    MemeHead* h;
    MemeHead* free;
    int known;
    int count;

    count = 0;
    EACH_ACTOR(a, play, ACTORCAT_PROP)
    {
        if (!Wild_IsPot(a) || a == link->heldActor || a->xzDistToPlayer > HEAD_FAR)
            continue;
        free = NULL;
        known = 0;
        for (int i = 0; i < HEADS; ++i)
        {
            h = &sMeme.heads[i];
            if (h->on && h->pot == a)
                known = 1;
            else if (!h->on && !free)
                free = h;
        }
        if (known || !free)
            continue;
        memset(free, 0, sizeof(*free));
        free->on = 1;
        free->pot = a;
        free->head = a->world.pos;
    }
    for (int i = 0; i < HEADS; ++i)
        count += sMeme.heads[i].on != 0;
    if (count >= 4)
        return;
    /* Too few of them here: a pot of ours, and a head in it */
    for (int i = 0; i < HEADS; ++i)
    {
        h = &sMeme.heads[i];
        if (h->on)
            continue;
        memset(h, 0, sizeof(*h));
        if (!Pack_Spot(play, &link->actor.world.pos, 110.f, 330.f, &h->foot))
            return;
        /* Not into another pot: the next look finds another place */
        for (int k = 0; k < HEADS; ++k)
        {
            if (sMeme.heads[k].on && Pack_DistXZ(&sMeme.heads[k].foot, &h->foot) < 60.f)
                return;
        }
        h->on = 1;
        h->head = h->foot;
        h->foot.y += 24.f;
        PlaySound(NA_SE_EV_DIG_UP);
        return;
    }
}

static void Meme_Heads(PlayState* play, Player* link)
{
    MemeHead* h;
    Vec3f to;
    f32 d;
    f32 k;
    f32 long_;
    int cut;

    if (!gChaosState.ctrl)
        return;
    if (sMeme.frames % 12 == 0)
        Meme_HeadsFind(play, link);
    for (int i = 0; i < HEADS; ++i)
    {
        h = &sMeme.heads[i];
        if (!h->on)
            continue;
        if (h->pot)
        {
            if (!Pack_ActorOk(play, h->pot, ACTORCAT_PROP) || h->pot->id != ACTOR_OBJ_TSUBO)
            {
                h->on = 0;
                Pack_Burst(&h->head, PART_SMOKE, 8, 3.f, 0xf0e8e0d0);
                Pack_Voice(link, VOICE_FALL);
                continue;
            }
            h->foot = h->pot->world.pos;
            h->foot.y += 22.f;
        }
        d = Pack_DistXZ(&h->foot, &link->actor.world.pos);
        if (d > HEAD_FAR + 60.f)
        {
            h->on = 0;
            continue;
        }
        /* His sword through the neck or the pot */
        cut = link->meleeWeaponState && (Pack_Dist(&h->head, &link->bodyPartsPos[BP_L_HAND]) < 50.f || (!h->pot && d < 62.f));
        if (cut && h->grown > 6)
        {
            PlaySound(NA_SE_EV_POT_BROKEN);
            Pack_Burst(&h->head, PART_STAR, 8, 4.f, 0xffe060ff);
            Wild_Shards(&h->foot, 12, 4.f, 0xc87840ff, 0x8c4820ff);
            if (h->pot)
                Wild_Hit(play, h->pot);
            h->on = 0;
            continue;
        }
        if (h->grown < 20)
        {
            h->grown++;
            if (h->grown == 2)
                PlaySound(SFX_POP);
        }
        if (h->wait)
            h->wait--;
        k = h->grown / 20.f;
        long_ = NECK * k;
        Math_ScaledStepToS(&h->yaw, Wild_Yaw(&h->foot, &link->actor.world.pos), 0x700);
        if (h->snap)
        {
            /* Out it darts, and back */
            h->snap--;
            to = link->actor.focus.pos;
            if (h->snap == 7)
            {
                PlaySound(NA_SE_IT_LASH);
                if (Pack_Dist(&h->head, &to) < 40.f && link->invincibilityTimer == 0)
                {
                    Pack_Hurt(play, link, QUARTER_HEART, 0);
                    Pack_FloatText(&h->head, "CHOMP!", 0xffffffff, 1);
                }
            }
            if (h->snap < 7)
                to = Pack_Ahead(&h->foot, h->yaw, 10.f, long_ * 0.8f);
            h->head.x += (to.x - h->head.x) * 0.5f;
            h->head.y += (to.y - h->head.y) * 0.5f;
            h->head.z += (to.z - h->head.z) * 0.5f;
            continue;
        }
        /* It sways after him, bobbing on the beat */
        to = Pack_Ahead(&h->foot, h->yaw + (s16)(Math_SinS((s16)(sMeme.frames * 0x700 + i * 0x2a00)) * 0x2800), 26.f * k, long_ * (0.86f + 0.14f * Math_SinS((s16)(sMeme.frames * 0x1200 + i * 0x3000))));
        h->head.x += (to.x - h->head.x) * 0.3f;
        h->head.y += (to.y - h->head.y) * 0.3f;
        h->head.z += (to.z - h->head.z) * 0.3f;
        h->pitch = (s16)(Math_SinS((s16)(sMeme.frames * 0x1200 + i * 0x3000)) * 0x900);
        if (d < 82.f && !h->wait && h->grown >= 20)
        {
            h->snap = 13;
            h->wait = 3 * FPS / 2;
        }
        else if (Pack_Rand(200) == 0)
            Pack_Voice(link, Pack_Rand(2) ? VOICE_SNEEZE : VOICE_GROAN);
    }
}

/* Only his head, where it has to be. The rest of him has to come along unseen: his neck ends in his chest */
static s32 Meme_HeadLimb(PlayState* play, s32 limb, Gfx** dl, Vec3f* pos, Vec3s* rot, void* arg)
{
    Player* link;
    const Vec3s* neck;
    const Vec3s* turn;

    if (limb != LIMB_HEAD && limb != LIMB_HAT)
        *dl = NULL;
    if (limb == LIMB_UPPER)
    {
        /* From his head back to his chest */
        link = GET_PLAYER(play);
        neck = SEGMENTED_TO_VIRTUAL(link->skelAnime.skeleton[LIMB_HEAD - 1]);
        turn = &link->skelAnime.jointTable[LIMB_HEAD];
        Matrix_Put(&sMeme.headAt);
        Matrix_RotateXS(-turn->x, MTXMODE_APPLY);
        Matrix_RotateYS(-turn->y, MTXMODE_APPLY);
        Matrix_RotateZS(-turn->z, MTXMODE_APPLY);
        Matrix_Translate(-neck->x, -neck->y, -neck->z, MTXMODE_APPLY);
        pos->x = pos->y = pos->z = 0.f;
        rot->x = rot->y = rot->z = 0;
    }
    return 0;
}

static void Meme_DrawHeads(PlayState* play, Player* link)
{
    MemeHead* h;
    MtxF f;
    Vec3f a;
    Vec3f b;
    Vec3f mid;
    f32 t;
    f32 s;
    f32 d;

    for (int i = 0; i < HEADS; ++i)
    {
        h = &sMeme.heads[i];
        if (!h->on)
            continue;
        K3_Begin(play, 0);
        if (!h->pot)
        {
            a = h->foot;
            a.y -= 24.f - (h->grown < 8 ? h->grown * 3.f - 24.f : 0.f);
            K3_Frame(&f, &a, 0, (s16)(i * 0x2000), 0, 0.8f);
            K3_Model(K3M_CLAY_POT, &f, 0);
        }
        if (h->grown < 3)
            continue;
        /* The neck: a bow from the pot to under the chin */
        mid.x = h->foot.x;
        mid.y = h->foot.y + (h->head.y - h->foot.y) * 0.7f;
        mid.z = h->foot.z;
        a = h->foot;
        for (int k = 1; k <= 7; ++k)
        {
            t = k / 7.f;
            b.x = h->foot.x * (1.f - t) * (1.f - t) + mid.x * 2.f * t * (1.f - t) + h->head.x * t * t;
            b.y = h->foot.y * (1.f - t) * (1.f - t) + mid.y * 2.f * t * (1.f - t) + h->head.y * t * t;
            b.z = h->foot.z * (1.f - t) * (1.f - t) + mid.z * 2.f * t * (1.f - t) + h->head.z * t * t;
            d = Pack_Dist(&a, &b);
            if (d > 0.5f)
            {
                K3_Frame(&f, &a, (s16)(0x4000 + Math_Vec3f_Pitch(&a, &b)), Wild_Yaw(&a, &b), 0, 1.f);
                K3_ModelR(K3M_NECK, &f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, d * 0.106f, 1.f, 0xf0b890ff);
            }
            a = b;
        }
        if (!Wild_CanDrawLink(link))
            continue;
        s = link->actor.scale.x * 1.4f;
        Matrix_Push();
        Matrix_Translate(h->head.x, h->head.y, h->head.z, MTXMODE_NEW);
        Matrix_RotateYS(h->yaw, MTXMODE_APPLY);
        Matrix_RotateXS(h->snap ? 0x800 : h->pitch, MTXMODE_APPLY);
        Matrix_Scale(s, s, s, MTXMODE_APPLY);
        /* His head's own frame: +x his face, -y up */
        Matrix_RotateZS(0x8000, MTXMODE_APPLY);
        Matrix_RotateYS(-0x4000, MTXMODE_APPLY);
        Matrix_Get(&sMeme.headAt);
        Matrix_Pop();
        Wild_DrawLink(play, &h->head, 0, h->yaw, 0, 1.f, NULL, 0, NULL, Meme_HeadLimb, NULL);
    }
}

/*
 * Bonk Jail
 */
static void Meme_Jail(PlayState* play, Player* link)
{
    f32 d;
    s16 yaw;

    if (gPackEv.hit)
    {
        sMeme.jail = JAIL;
        sMeme.jailAt = link->actor.world.pos;
        sMeme.jailUp = 260.f;
        Brawl_Banner("BONK! Go to jail", 0xffd040ff, 2 * FPS);
        PlaySound(SFX_HAMMER);
        return;
    }
    if (!sMeme.jail)
        return;
    if (sMeme.jailUp > 0.f)
    {
        sMeme.jailUp -= 44.f;
        if (sMeme.jailUp <= 0.f)
        {
            sMeme.jailUp = 0.f;
            PlaySound(SFX_CHAIN);
            PlaySound(NA_SE_EV_METAL_BOX_BOUND);
            Pack_Quake(play, 6, 8);
            sMeme.jailAt.y = Pack_FloorAt(play, &sMeme.jailAt, 40.f);
            if (sMeme.jailAt.y < link->actor.world.pos.y - 60.f)
                sMeme.jailAt.y = link->actor.world.pos.y;
        }
    }
    if (!gChaosState.ctrl)
        return;
    d = Pack_DistXZ(&sMeme.jailAt, &link->actor.world.pos);
    if (d > 260.f || !--sMeme.jail)
    {
        /* Served, or gone from it some other way */
        sMeme.jail = 0;
        PlaySound(NA_SE_EV_CHAIN_KEY_UNLOCK_B);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 12, 5.f, 0xd0d0d8d0);
        return;
    }
    if (d <= JAIL_ROOM)
        return;
    yaw = Wild_Yaw(&link->actor.world.pos, &sMeme.jailAt);
    Brawl_Push(link, yaw, Wild_Clamp((d - JAIL_ROOM) * 0.8f, 0.f, 14.f));
    if (LINK_SPEED(link) > 5.f && sMeme.frames % 14 == 0)
        PlaySound(NA_SE_IT_SHIELD_BOUND);
}

static void Meme_DrawJail(PlayState* play)
{
    MtxF f;
    Vec3f pos;

    pos = sMeme.jailAt;
    pos.y += sMeme.jailUp;
    if (sMeme.jail < 10)
        pos.y += (10 - sMeme.jail) * 26.f;
    K3_Frame(&f, &pos, 0, Pack_CamYaw(play) + 0x8800, 0, 1.f);
    K3_Begin(play, 0);
    K3_Model(K3M_CAGE, &f, 0);
}

/*
 * Dove Jump
 */
static void Meme_Doves(PlayState* play, Player* link)
{
    MemeDove* v;
    s16 yaw;
    u8 frames;

    if (gPackEv.jumped && gChaosState.ctrl)
    {
        sMeme.inJump = 1;
        PlaySound(NA_SE_EN_BUBLE_WING);
        PlaySound(SFX_SWING);
        for (int i = 0; i < DOVES; ++i)
        {
            v = &sMeme.doves[i];
            yaw = (s16)(i * (0x10000 / DOVES) + Pack_Rand(0x1000));
            v->pos = Pack_Ahead(&link->actor.world.pos, yaw, Pack_RandF(14.f, 60.f), Pack_RandF(0.f, 22.f));
            v->vel.x = Math_SinS(yaw) * Pack_RandF(1.5f, 4.f);
            v->vel.y = Pack_RandF(3.f, 6.5f);
            v->vel.z = Math_CosS(yaw) * Pack_RandF(1.5f, 4.f);
            v->yaw = yaw;
            v->left = 40 + Pack_Rand(20);
            Pack_Burst(&v->pos, PART_CONFETTI, 1, 3.f, 0xffffffff);
        }
    }
    if (gPackEv.ground)
        sMeme.inJump = 0;
    for (int i = 0; i < DOVES; ++i)
    {
        v = &sMeme.doves[i];
        if (!v->left)
            continue;
        v->left--;
        v->pos.x += v->vel.x * 0.6f;
        v->pos.y += v->vel.y * 0.6f;
        v->pos.z += v->vel.z * 0.6f;
        v->vel.y += 0.06f;
    }
    if (!sMeme.inJump || !gChaosState.ctrl || (link->stateFlags1 & (P1_NOT_FREE | P1_WATER)))
    {
        sMeme.slow = 0;
        return;
    }
    /* Two frames of three nothing moves but the doves. (A hit is handled the
     * frame after it: never held then) */
    if ((link->cylinder.base.acFlags & AC_HIT) || link->actor.colChkInfo.damage || link->actor.freezeTimer)
        return;
    if (sMeme.slow)
    {
        sMeme.slow--;
        return;
    }
    frames = 3;
    sMeme.slow = 2;
    Pack_FreezeAll(play, frames, 1);
}

static void Meme_DrawDoves(PlayState* play)
{
    MemeDove* v;
    MtxF f;
    s16 flap;
    f32 k;

    K3_Begin(play, 0);
    for (int i = 0; i < DOVES; ++i)
    {
        v = &sMeme.doves[i];
        if (!v->left)
            continue;
        k = v->left < 12 ? v->left / 12.f : 1.f;
        flap = (s16)(Math_SinS((s16)(sMeme.frames * 0x2400 + i * 0x2b00)) * 0x2c00);
        K3_Frame(&f, &v->pos, -0x1000, v->yaw, 0, 0.85f * k);
        K3_Model(K3M_DOVE, &f, 0);
        K3_ModelR(K3M_DOVE_WING, &f, 1.4f, 1.6f, 0.f, 0, 0, flap, 1.f, 1.f, 1.f, 0);
        K3_ModelR(K3M_DOVE_WING, &f, -1.4f, 1.6f, 0.f, 0, 0, -flap, -1.f, 1.f, 1.f, 0);
    }
}

/*
 * Trolley Problem
 */
static Vec3f Meme_OnTrack(f32 along)
{
    return Pack_Ahead(&sMeme.track, sMeme.trackYaw, along, 0.f);
}

static void Meme_Trolley(PlayState* play, Player* link)
{
    Input* input;
    MemeHen* h;
    Vec3f to;
    Vec3f vel;
    f32 d;
    s16 health;
    int press;

    sMeme.trolleyAge++;
    if (sMeme.trolley == TROLLEY_REVENGE)
    {
        /* Until he leaves, or can't any more */
        if (!gChaosState.ctrl)
            return;
        for (int i = 0; i < AVENGERS; ++i)
        {
            h = &sMeme.hens[i];
            to = link->actor.focus.pos;
            d = Pack_DistXZ(&h->pos, &to);
            if (d > 900.f)
                h->pos = Pack_Ahead(&link->actor.world.pos, (s16)(i * 0x2aaa), 300.f, 160.f);
            if (!h->dive)
            {
                /* Round him, up in the air, then down */
                to = Pack_Ahead(&link->actor.world.pos, (s16)(sMeme.trolleyAge * 0x180 + i * 0x2aaa), 170.f, 120.f + 20.f * (i % 3));
                h->yaw = Wild_Yaw(&h->pos, &to);
                h->pos.x += Wild_Clamp((to.x - h->pos.x) * 0.1f, -11.f, 11.f);
                h->pos.y += Wild_Clamp((to.y - h->pos.y) * 0.1f, -9.f, 9.f);
                h->pos.z += Wild_Clamp((to.z - h->pos.z) * 0.1f, -11.f, 11.f);
                if (Pack_Rand(3 * FPS) == 0)
                {
                    h->dive = 40;
                    PlaySound(Pack_Rand(2) ? SFX_CROW : SFX_CLUCK);
                }
                continue;
            }
            h->dive--;
            if (h->dive > 12)
                h->yaw = Wild_Yaw(&h->pos, &to);
            else
                to = Pack_Ahead(&h->pos, h->yaw, 100.f, 60.f);
            d = Pack_Dist(&h->pos, &to);
            if (d > 1.f)
            {
                h->pos.x += (to.x - h->pos.x) * 11.f / d;
                h->pos.y += (to.y - h->pos.y) * 11.f / d;
                h->pos.z += (to.z - h->pos.z) * 11.f / d;
            }
            if (h->dive <= 12 || Pack_Dist(&h->pos, &link->actor.focus.pos) > 24.f)
                continue;
            h->dive = 12;
            Pack_Burst(&h->pos, PART_CONFETTI, 6, 3.f, 0xffffffff);
            PlaySound(SFX_CLUCK);
            if (link->invincibilityTimer != 0)
                continue;
            health = gSave.info.playerData.health;
            if (health > QUARTER_HEART)
                Pack_Hurt(play, link, QUARTER_HEART, 0);
            else
            {
                Pack_SetHealth(0);
                sMeme.trolley = TROLLEY_NONE;
                return;
            }
        }
        return;
    }
    /* The cutaway: the world waits */
    input = Wild_Input(play);
    press = input->press.button & A_BUTTON;
    Brawl_BlockInput(input);
    Pack_Hold();
    Pack_FreezeAll(play, 2, 1);
    Wild_Safe(link);
    switch (sMeme.trolley)
    {
    case TROLLEY_ROLLS:
        d = (f32)sMeme.trolleyAge / ROLL_TIME;
        sMeme.goron = Meme_OnTrack(-TRACK * 30.f + d * (TRACK * 60.f - 90.f));
        sMeme.goronYaw = sMeme.trackYaw;
        sMeme.goronTurn += 0x500;
        PlaySound(SFX_LOOP(NA_SE_EV_ROCK_SLIDE));
        if (sMeme.trolleyAge % 25 == 0)
            PlaySound(SFX_CLUCK);
        if (sMeme.trolleyAge > INTRO && press)
        {
            sMeme.trolley = TROLLEY_TURNED;
            sMeme.trolleyAge = 0;
            PlaySound(NA_SE_EV_METALDOOR_CLOSE);
            PlaySound(SFX_DECIDE);
            break;
        }
        if (sMeme.trolleyAge < ROLL_TIME)
            break;
        sMeme.trolley = TROLLEY_TRAGEDY;
        sMeme.trolleyAge = 0;
        PlaySound(SFX_EXPLOSION);
        PlaySound(SFX_CROW);
        to = Meme_OnTrack(TRACK * 30.f - 70.f);
        to.y += 20.f;
        Pack_Burst(&to, PART_CONFETTI, 30, 8.f, 0xffffffff);
        Pack_Burst(&to, PART_SMOKE, 10, 5.f, 0xf0e8e0d0);
        break;
    case TROLLEY_TURNED:
        /* Off the rails and at him */
        to = link->actor.world.pos;
        sMeme.goronYaw = Wild_Yaw(&sMeme.goron, &to);
        sMeme.goronTurn += 0x900;
        d = Pack_DistXZ(&sMeme.goron, &to);
        vel = Pack_Ahead(&sMeme.goron, sMeme.goronYaw, d < 13.f ? d : 13.f, 0.f);
        vel.y = sMeme.goron.y + Wild_Clamp(to.y - sMeme.goron.y, -8.f, 8.f);
        sMeme.goron = vel;
        PlaySound(SFX_LOOP(NA_SE_EV_ROCK_SLIDE));
        if (d > 34.f && sMeme.trolleyAge < 5 * FPS)
            break;
        sMeme.trolley = TROLLEY_HIT_HIM;
        sMeme.trolleyAge = 0;
        PlaySound(SFX_EXPLOSION);
        PlaySound(NA_SE_PL_BODY_HIT);
        Pack_Voice(link, VOICE_FALL);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 20, 7.f, 0xffe060ff);
        if (gSave.info.playerData.health > QUARTER_HEART)
            Pack_SetHealth(QUARTER_HEART);
        gSave.info.playerData.magic = 0;
        ChaosBase_Flash(8);
        break;
    case TROLLEY_HIT_HIM:
        sMeme.goron = Pack_Ahead(&sMeme.goron, sMeme.goronYaw, 13.f, 0.f);
        sMeme.goronTurn += 0x900;
        if (sMeme.trolleyAge < 2)
            break;
        if (sMeme.trolleyAge < 24)
            break;
        sMeme.trolley = TROLLEY_NONE;
        ChaosBase_Fling(sMeme.goronYaw, 8.f, 10);
        link->actor.freezeTimer = 0;
        link->actor.velocity.y = 8.f;
        ChaosBase_SafeFall();
        Pack_Note(play, "The cuccos are safe.", 0xffffffff);
        break;
    case TROLLEY_TRAGEDY:
        sMeme.goron = Pack_Ahead(&sMeme.goron, sMeme.trackYaw, 6.f, 0.f);
        sMeme.goronTurn += 0x500;
        if (sMeme.trolleyAge < 2 * FPS)
            break;
        sMeme.trolley = TROLLEY_REVENGE;
        sMeme.trolleyAge = 0;
        for (int i = 0; i < AVENGERS; ++i)
        {
            h = &sMeme.hens[i];
            h->pos = Pack_Ahead(&link->actor.world.pos, (s16)(i * 0x2aaa), 330.f, 190.f);
            h->dive = 0;
        }
        PlaySound(SFX_CROW);
        Pack_Note(play, "They remember.", 0xff6050ff);
        break;
    }
}

static void Meme_TrolleyStart(PlayState* play, Player* link)
{
    s16 yaw;
    Vec3f to;

    /* In front of him, across the picture, where there is ground */
    yaw = Pack_CamYaw(play);
    sMeme.track = Pack_Ahead(&link->actor.world.pos, yaw, 170.f, 0.f);
    for (int i = 0; i < 8; ++i)
    {
        to = Pack_Ahead(&link->actor.world.pos, yaw + (s16)(i * 0x2000), 170.f, 0.f);
        if (Pack_Blocked(play, &link->actor.world.pos, &to) || fabsf(Pack_FloorAt(play, &to, 60.f) - link->actor.world.pos.y) > 50.f)
            continue;
        sMeme.track = to;
        sMeme.track.y = Pack_FloorAt(play, &to, 60.f);
        yaw += (s16)(i * 0x2000);
        break;
    }
    sMeme.trackYaw = yaw + 0x4000;
    sMeme.trolley = TROLLEY_ROLLS;
    sMeme.trolleyAge = 0;
    sMeme.goronTurn = 0.f;
    PlaySound(SFX_FOUND);
}

static int Meme_InCutaway(void)
{
    return sMeme.trolley != TROLLEY_NONE && sMeme.trolley != TROLLEY_REVENGE;
}

static void Meme_TrolleyView(PlayState* play, Player* link)
{
    View* view;
    Vec3f at;
    Vec3f eye;

    view = &play->view;
    if (sMeme.trolley == TROLLEY_ROLLS || sMeme.trolley == TROLLEY_TRAGEDY)
    {
        if (sMeme.trolley == TROLLEY_ROLLS && sMeme.trolleyAge < INTRO)
        {
            /* First the ones on the track */
            at = Meme_OnTrack(TRACK * 30.f - 60.f);
            at.y += 16.f;
            eye = Pack_Ahead(&at, sMeme.trackYaw + 0x5400, 120.f, 40.f);
        }
        else
        {
            at = Meme_OnTrack(20.f);
            at.y += 20.f;
            eye = Pack_Ahead(&at, sMeme.trackYaw + 0x5800, 330.f, 150.f);
        }
    }
    else
    {
        at = link->actor.focus.pos;
        eye = Pack_Ahead(&at, sMeme.goronYaw + 0x2a00, 190.f, 40.f);
    }
    Pack_Camera(play, &at, &eye, 0);
    view->eye = eye;
    view->at = at;
    view->up.x = view->up.z = 0.f;
    view->up.y = 1.f;
    view->fovy = 60.f;
}

static void Meme_DrawTrolley(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 along;

    K3_Begin(play, 0);
    if (sMeme.trolley == TROLLEY_REVENGE)
    {
        for (int i = 0; i < AVENGERS; ++i)
        {
            K3_Frame(&f, &sMeme.hens[i].pos, sMeme.hens[i].dive ? 0x1000 : 0, sMeme.hens[i].yaw, 0, 1.f);
            K3_Cucco(&f, (s16)(Math_SinS((s16)(sMeme.frames * 0x2c00 + i * 0x2000)) * 0x2400), 0xffffffff);
        }
        return;
    }
    for (int i = 0; i < TRACK; ++i)
    {
        pos = Meme_OnTrack((i - (TRACK - 1) * 0.5f) * 60.f);
        K3_Frame(&f, &pos, 0, sMeme.trackYaw, 0, 1.f);
        K3_Model(K3M_RAIL, &f, 0);
    }
    if (sMeme.trolley != TROLLEY_TRAGEDY)
    {
        for (int i = 0; i < TRAGEDY; ++i)
        {
            along = TRACK * 30.f - 96.f + i * 17.f;
            pos = Meme_OnTrack(along);
            pos = Pack_Ahead(&pos, sMeme.trackYaw + 0x4000, i & 1 ? 8.f : -8.f, 4.f + fabsf(Math_SinS((s16)(sMeme.frames * 0x1100 + i * 0x2700))) * 6.f);
            K3_Frame(&f, &pos, 0, sMeme.trackYaw + 0x8000 + (s16)(Math_SinS((s16)(sMeme.frames * 0x900 + i * 0x3300)) * 0x2000), 0, 0.8f);
            K3_Cucco(&f, (s16)(Math_SinS((s16)(sMeme.frames * 0x3000 + i * 0x1000)) * 0x2000), 0xffffffff);
        }
    }
    pos = Meme_OnTrack(-30.f);
    pos = Pack_Ahead(&pos, sMeme.trackYaw + 0x4000, 52.f, 0.f);
    K3_Begin(play, 0);
    K3_Frame(&f, &pos, 0, sMeme.trackYaw, sMeme.trolley == TROLLEY_ROLLS ? 0 : 0x1400, 1.f);
    K3_Model(K3M_SWITCH_LEVER, &f, 0);
    pos = sMeme.goron;
    pos.y += 34.f;
    K3_Frame(&f, &pos, (s16)(s32)sMeme.goronTurn, sMeme.goronYaw, 0, 1.f);
    K3_Model(K3M_GORON_BALL, &f, 0);
}

static void Meme_TrolleyHud(Gfx** dl)
{
    char buf[8];
    int left;

    if (sMeme.trolley != TROLLEY_ROLLS)
        return;
    Art_Fill(dl, 0, 0, 320, 22, 0x000000ff);
    Art_Fill(dl, 0, 194, 320, 240, 0x000000ff);
    /* A film's bars, a brass line along each */
    Art_Gradient(dl, 0, 21, 320, 22.5f, 0xffe0a0ff, 0x905820ff);
    Art_Gradient(dl, 0, 193.5f, 320, 195, 0xffe0a0ff, 0x905820ff);
    if (sMeme.trolleyAge < INTRO)
    {
        Art_Center(dl, 202, "THE TROLLEY PROBLEM", 0xffe040ff, 20.f, ART_TITLE);
        return;
    }
    Art_Center(dl, 197, ART_A " Turn it toward Link", 0xffffffff, 15.f, ART_SHADOW);
    Art_Center(dl, 215, "(all his magic, all but a quarter heart)", 0xd0c0b0ff, 11.f, ART_SHADOW);
    left = (ROLL_TIME - sMeme.trolleyAge + FPS - 1) / FPS;
    Pack_Number(buf, left);
    Art_Text(dl, 284, 199, buf, left < 3 ? 0xff5040ff : 0xffffffff, 24.f, ART_OUTLINE);
}

/*
 * BEN
 */
static void Meme_Ben(PlayState* play, Player* link)
{
    Vec3f mid;
    Vec3f to;
    Vec3f view;
    f32 d;
    f32 y;
    s16 cam;
    int seen;

    if (!gChaosState.ctrl)
        return;
    cam = Pack_CamYaw(play);
    if (!sMeme.benSet)
    {
        /* Out of the picture, behind the camera */
        to = Pack_Ahead(&link->actor.world.pos, cam + 0x8000, 330.f, 0.f);
        y = Pack_FloorAt(play, &to, 90.f);
        if (fabsf(y - link->actor.world.pos.y) > 120.f && !Pack_Spot(play, &link->actor.world.pos, 180.f, 380.f, &to))
            return;
        if (fabsf(y - link->actor.world.pos.y) <= 120.f)
            to.y = y;
        sMeme.ben = to;
        sMeme.benSet = 1;
        sMeme.benWait = 2 * FPS;
        PlaySound(NA_SE_EN_PO_LAUGH);
    }
    if (sMeme.benWait)
        sMeme.benWait--;
    mid = sMeme.ben;
    mid.y += 26.f;
    d = Pack_DistXZ(&sMeme.ben, &link->actor.world.pos);
    view = play->view.eye;
    seen = !Pack_Outside(play, &mid, 34.f);
    if (seen)
    {
        /* (Not through a wall) */
        view.y -= 20.f;
        to = mid;
        to.y -= 20.f;
        seen = !Pack_Blocked(play, &view, &to);
    }
    if (d > 1100.f)
    {
        sMeme.benSet = 0;
        return;
    }
    if (seen)
    {
        return;
    }
    if (sMeme.benWait)
        return;
    /* Nobody looks. Toward his back */
    to = Pack_Ahead(&link->actor.world.pos, link->actor.shape.rot.y + 0x8000, 30.f, 0.f);
    sMeme.benYaw = Wild_Yaw(&sMeme.ben, &link->actor.world.pos);
    if (d > BEN_NEAR)
    {
        to = Pack_Ahead(&sMeme.ben, Wild_Yaw(&sMeme.ben, &to), d < 90.f ? 4.f : BEN_SPEED, 0.f);
        y = Pack_FloorAt(play, &to, 60.f);
        if (y > sMeme.ben.y - 200.f)
        {
            sMeme.ben = to;
            sMeme.ben.y = y;
        }
        PlaySound(SFX_LOOP(NA_SE_EV_BLOCKSINK));
        return;
    }
    /* There */
    sMeme.benSet = 0;
    PlaySound(NA_SE_EN_PO_LAUGH);
    PlaySound(NA_SE_EN_PO_CRY);
    ChaosBase_Flash(4);
    Pack_Hurt(play, link, ONE_HEART, 0);
    Pack_Trip(play, link);
    Brawl_Banner("You shouldn't have done that...", 0xff5040ff, 2 * FPS);
}

static void Meme_DrawBen(PlayState* play)
{
    MtxF f;

    K3_Frame(&f, &sMeme.ben, 0, sMeme.benYaw, 0, 1.1f);
    K3_Begin(play, 0);
    K3_Model(K3M_BEN_STATUE, &f, 0);
}

/*
 * The hooks
 */
static int Meme_CanPick(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    switch (effect)
    {
    case CHAOS_COFFIN_DANCE:
        return Pack_Standing(link) && Wild_CanDrawLink(link);
    case CHAOS_TROLLEY_PROBLEM:
        return Pack_Standing(link) && gSave.info.playerData.health > QUARTER_HEART && !sMeme.trolley;
    }
    return 1;
}

static void Meme_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_COFFIN_DANCE:
        sMeme.carried = 0;
        break;
    case CHAOS_SKIBIDI_POTS:
        memset(sMeme.heads, 0, sizeof(sMeme.heads));
        break;
    case CHAOS_BONK_JAIL:
        sMeme.jail = 0;
        break;
    case CHAOS_DOVE_JUMP:
        memset(sMeme.doves, 0, sizeof(sMeme.doves));
        sMeme.slow = sMeme.inJump = 0;
        break;
    case CHAOS_BEN:
        sMeme.benSet = 0;
        break;
    }
}

static int Meme_Fire(PlayState* play, Player* link, int effect)
{
    if (effect != CHAOS_TROLLEY_PROBLEM)
        return 1;
    if (!Pack_Standing(link))
        return 0;
    Meme_TrolleyStart(play, link);
    return 1;
}

static void Meme_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    if (effect != CHAOS_COFFIN_DANCE || !sMeme.carried || !link)
        return;
    /* They let go of it */
    sMeme.carried = 0;
    PlaySound(NA_SE_EV_WOODBOX_BREAK);
    Wild_Shards(&link->bodyPartsPos[BP_WAIST], 20, 5.f, 0x5c3018ff, 0xf8f0f0ff);
    Pack_Trip(play, link);
}

static void Meme_NewScene(void)
{
    sMeme.carried = sMeme.jail = sMeme.inJump = sMeme.benSet = 0;
    sMeme.trolley = TROLLEY_NONE;
    memset(sMeme.heads, 0, sizeof(sMeme.heads));
    memset(sMeme.doves, 0, sizeof(sMeme.doves));
    sMeme.view.set = 0;
}

static int Meme_Busy(void)
{
    return sMeme.trolley != TROLLEY_NONE;
}

static void Meme_Update(PlayState* play, Player* link)
{
    sMeme.frames++;
    if (Meme_On(CHAOS_COFFIN_DANCE))
        Meme_Coffin(play, link);
    if (Meme_On(CHAOS_SKIBIDI_POTS))
        Meme_Heads(play, link);
    if (Meme_On(CHAOS_BONK_JAIL))
        Meme_Jail(play, link);
    if (Meme_On(CHAOS_DOVE_JUMP))
        Meme_Doves(play, link);
    if (sMeme.trolley)
        Meme_Trolley(play, link);
    if (Meme_On(CHAOS_BEN))
        Meme_Ben(play, link);
}

static void Meme_View(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    Wild_ViewBegin(&sMeme.view, &play->view);
    if (!link || !Meme_InCutaway())
        return;
    Meme_TrolleyView(play, link);
    Wild_ViewEnd(&sMeme.view, &play->view);
}

static void Meme_PreDraw(PlayState* play)
{
    if (Meme_InCutaway())
        Pack_HideHud(play);
}

/* On his back in it, his feet behind */
static void Meme_LinkMatrix(Actor* link, PlayState* play)
{
    f32 s;

    if (!sMeme.carried)
        return;
    s = link->scale.y > 0.f ? link->scale.y : 0.01f;
    Matrix_Translate(0.f, (COFFIN_HIGH + 6.f + fabsf(Math_SinS((s16)(sMeme.beat * 0xccc))) * 5.f) / s, -28.f / s, MTXMODE_APPLY);
    Matrix_RotateXS(0x4000, MTXMODE_APPLY);
    Matrix_RotateYS(0x8000, MTXMODE_APPLY);
}

static void Meme_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot)
{
    if (!sMeme.carried)
        return;
    switch (limbIndex)
    {
    case LIMB_L_THIGH:
    case LIMB_R_THIGH:
        rot->x = rot->y = 0;
        rot->z = 0x8000;
        break;
    case LIMB_L_SHIN:
    case LIMB_R_SHIN:
        rot->x = rot->y = rot->z = 0;
        break;
    case LIMB_L_SHOULDER:
    case LIMB_R_SHOULDER:
        /* His hands folded on his chest */
        rot->x = limbIndex == LIMB_L_SHOULDER ? -0xc00 : 0xc00;
        rot->y = 0;
        rot->z = 0x6800;
        break;
    case LIMB_L_FOREARM:
    case LIMB_R_FOREARM:
        rot->x = 0;
        rot->y = limbIndex == LIMB_L_FOREARM ? 0x1800 : -0x1800;
        rot->z = -0x5000;
        break;
    case LIMB_SHEATH:
        *dList = NULL;
        break;
    }
}

static void Meme_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Meme_On(CHAOS_COFFIN_DANCE) && sMeme.carried)
        Meme_DrawCoffin(play, link);
    if (Meme_On(CHAOS_SKIBIDI_POTS))
        Meme_DrawHeads(play, link);
    if (Meme_On(CHAOS_BONK_JAIL) && sMeme.jail)
        Meme_DrawJail(play);
    if (Meme_On(CHAOS_DOVE_JUMP))
        Meme_DrawDoves(play);
    if (sMeme.trolley)
        Meme_DrawTrolley(play);
    if (Meme_On(CHAOS_BEN) && sMeme.benSet)
        Meme_DrawBen(play);
}

static void Meme_DrawHud(PlayState* play, Gfx** dl)
{
    if (sMeme.trolley)
        Meme_TrolleyHud(dl);
}

const ChaosPart kWildMemes = {
    .canPick    = Meme_CanPick,
    .start      = Meme_Start,
    .fire       = Meme_Fire,
    .busy       = Meme_Busy,
    .end        = Meme_End,
    .update     = Meme_Update,
    .newScene   = Meme_NewScene,
    .view       = Meme_View,
    .preDraw    = Meme_PreDraw,
    .drawHud    = Meme_DrawHud,
    .linkMatrix = Meme_LinkMatrix,
    .limb       = Meme_Limb,
    .drawWorld  = Meme_DrawWorld,
};
