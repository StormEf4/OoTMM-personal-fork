/*
 * Fork: Chaos Mode's "Zany" packs (see Custom_Chaos_Brawl/zany_local.h):
 * crowds and animals. Conga Line, Tax Collectors, Cow Stampede, Dogpile, Food
 * Fight, Skunked and Toast Cat. (People of their own: folk.c.)
 *
 * Notes: docs/custom/chaos-mode.md.
 */
#include "../Custom_Chaos_Brawl/zany_imp.h"
#include "../Custom_Chaos_Brawl/zany_folk.h"

#define CONGA_MOST      12
#define CONGA_GAP       34.f
#define TRAIL           96              /* Places Link was, TRAIL_STEP apart */
#define TRAIL_STEP      6.f
#define COWS            7
#define COW_EVERY       (15 * FPS)
#define COW_WARN        (2 * FPS)
#define COW_FAR         620.f
#define COW_SPEED       13.f
#define PILE            8
#define PILE_MASH       22
#define PILE_MOST       (11 * FPS)
#define FOOD            6
#define FOOD_G          0.75f
#define PIE_WIPES       5
#define PIE_FRAMES      (12 * FPS)
#define FLIES           9
#define TOAST_TRAIL     44              /* Toast Cat: pieces of the rainbow */
#define TOAST_R         190.f
#define RIDERS          5
#define RIDE_FRAMES     (6 * FPS)

typedef struct
{
    Actor*  actor;
    u8      cat;
    s16     id;
    Vec3f   home;               /* Where a person stood */
}
CrowdMember;

/* Toast Cat */
typedef struct
{
    Actor*  actor;      /* NULL: Link himself */
    u8      on;
    u8      cat;
    s16     id;
    f32     back;       /* How far down the rainbow */
}
ToastRider;

/* Food Fight */
enum { FOOD_PIE, FOOD_TOMATO, FOOD_FISH };

typedef struct
{
    Vec3f   pos;
    Vec3f   vel;
    u8      on;
    u8      kind;
    s16     spin;
}
ZanyFood;

static struct
{
    u16         frames;
    /* Food Fight */
    ZanyFood    food[FOOD];
    Actor*      thrower;
    u8          throwWait;
    u8          pie;            /* Wipes left */
    u16         pieTime;
    u8          tomato;         /* Frames of it on the glass */
    u8          wiped;
    /* Conga Line */
    CrowdMember  line[CONGA_MOST];
    u8          lined;
    Vec3f       trail[TRAIL];
    u8          trailAt;
    u8          trailSet;
    s16         sway;
    /* Tax Collectors */
    u8          taxed;
    /* Cow Stampede */
    struct
    {
        Vec3f   pos;
        s16     step;
        u8      on;
        u8      hit;
    }
    cows[COWS];
    u16         cowWait;
    u8          cowsRun;
    s16         cowYaw;
    /* Dogpile */
    CrowdMember  pile[PILE];
    ZanyImp     pileImps[PILE];
    Vec3f       pileFrom[PILE];
    u8          piled;          /* 0: not now, else frames of the jump, up to 16 */
    u8          mash;
    u16         pileTime;
    u16         pileWait;
    s16         pileShake;
    /* Skunked */
    ZanyWalker  skunk;
    u8          skunkAct;       /* 1: coming, 2: spraying, 3: leaving, 4: gone */
    u8          skunkTime;
    u8          stink;
    Vec3f       flies[FLIES];
    /* Toast Cat */
    Vec3f       toastMid;
    s16         toastTurn;
    Vec3f       bow[TOAST_TRAIL];
    u8          bowAt;
    u8          bowSet;
    ToastRider  riders[RIDERS];
    u16         ride;           /* Frames he has ridden along */
    u8          rideWait;
}
sCrowd;

static int Crowd_On(int effect)
{
    return Pack_Running(effect);
}

static void Crowd_Strike(PlayState* play, Player* link, s16 damage, s16 yaw, f32 speed)
{
    if (damage)
        Pack_Hurt(play, link, damage, 0);
    ChaosBase_Fling(yaw, speed, 8);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_STAR, 8, 4.f, 0xffe060ff);
}

/* "-12 rupees" over his head */
static void Crowd_Paid(PlayState* play, int n)
{
    char buf[20];

    buf[0] = '-';
    Brawl_Number(buf + 1, n);
    Brawl_Cat(buf, " rupees");
    Pack_AddRupees(-n);
    Pack_Note(play, buf, 0x60ff80ff);
    PlaySound(SFX_RUPEE_COUNT);
}

static int Crowd_MemberOk(PlayState* play, CrowdMember* m)
{
    return m->actor && Brawl_ActorOk(play, m->actor, m->cat) && m->actor->id == m->id;
}

/*
 * Conga Line
 */
static Vec3f* Crowd_Trail(f32 back)
{
    int n;

    n = (int)(back / TRAIL_STEP);
    if (n >= sCrowd.trailSet)
        n = sCrowd.trailSet ? sCrowd.trailSet - 1 : 0;
    return &sCrowd.trail[(sCrowd.trailAt + TRAIL - n) % TRAIL];
}

static void Crowd_LineOut(PlayState* play)
{
    CrowdMember* m;

    for (int i = 0; i < sCrowd.lined; ++i)
    {
        m = &sCrowd.line[i];
        if (!Crowd_MemberOk(play, m))
            continue;
        if (m->cat == ACTORCAT_NPC)
            m->actor->world.pos = m->home;
        else
            m->actor->freezeTimer = 0;
        m->actor->shape.rot.z = 0;
    }
    sCrowd.lined = 0;
}

static void Crowd_Conga(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_NPC, ACTORCAT_ENEMY };
    CrowdMember* m;
    Vec3f* at;
    Vec3f* ahead;
    f32 pull;
    int known;
    int beat;

    /* Where he went */
    at = &sCrowd.trail[sCrowd.trailAt];
    if (!sCrowd.trailSet || Wild_Dist(at, &link->actor.world.pos) > 120.f)
    {
        sCrowd.trailAt = 0;
        sCrowd.trailSet = 1;
        sCrowd.trail[0] = link->actor.world.pos;
        /* A line back from where he stands */
        for (int i = 1; i < TRAIL; ++i)
        {
            sCrowd.trail[TRAIL - i] = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, -TRAIL_STEP * i, 0.f);
            if (!Brawl_Blocked(play, &link->actor.world.pos, &sCrowd.trail[TRAIL - i]))
                sCrowd.trailSet = i + 1;
            else
                break;
        }
    }
    else if (Wild_DistXZ(at, &link->actor.world.pos) >= TRAIL_STEP)
    {
        sCrowd.trailAt = (sCrowd.trailAt + 1) % TRAIL;
        sCrowd.trail[sCrowd.trailAt] = link->actor.world.pos;
        if (sCrowd.trailSet < TRAIL)
            sCrowd.trailSet++;
    }
    /* Whoever sees him joins */
    for (int c = 0; c < 2 && sCrowd.frames % 6 == 0; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (sCrowd.lined >= CONGA_MOST || !a->draw || (c ? !Pack_LiveEnemy(a) : !Pack_Person(a)))
                continue;
            if (Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > 380.f || fabsf(a->world.pos.y - link->actor.world.pos.y) > 120.f)
                continue;
            if (a->colChkInfo.mass == MASS_IMMOVABLE && c)
                continue;
            known = 0;
            for (int i = 0; i < sCrowd.lined; ++i)
                known |= sCrowd.line[i].actor == a;
            if (known)
                continue;
            m = &sCrowd.line[sCrowd.lined++];
            m->actor = a;
            m->cat = kCats[c];
            m->id = a->id;
            m->home = a->world.pos;
            Pack_Burst(&a->focus.pos, PART_NOTE, 3, 3.f, kPackColors[sCrowd.lined & 7]);
            PlaySound(SFX_POP);
        }
    }
    beat = sCrowd.frames % 24;
    sCrowd.sway = (s16)(Math_SinS((s16)(sCrowd.frames * (0x10000 / 24))) * 0x700);
    known = 0;
    for (int i = 0; i < sCrowd.lined; ++i)
    {
        m = &sCrowd.line[i];
        if (!Crowd_MemberOk(play, m) || (m->cat == ACTORCAT_ENEMY && !Pack_LiveEnemy(m->actor)))
        {
            m->actor = NULL;
            continue;
        }
        sCrowd.line[known] = *m;
        m = &sCrowd.line[known];
        at = Crowd_Trail(CONGA_GAP * (known + 1));
        ahead = Crowd_Trail(CONGA_GAP * (known + 1) - 14.f);
        known++;
        /* Into place, then step by step with the rest */
        m->actor->world.pos.x += Wild_Clamp((at->x - m->actor->world.pos.x) * 0.3f, -14.f, 14.f);
        m->actor->world.pos.y += Wild_Clamp((at->y - m->actor->world.pos.y) * 0.3f, -14.f, 14.f);
        m->actor->world.pos.z += Wild_Clamp((at->z - m->actor->world.pos.z) * 0.3f, -14.f, 14.f);
        if (beat >= 18)
            m->actor->world.pos.y += 2.5f;
        m->actor->prevPos = m->actor->world.pos;
        m->actor->velocity.y = 0.f;
        m->actor->shape.rot.y = Wild_DistXZ(at, ahead) > 2.f ? Wild_Yaw(at, ahead) : link->actor.shape.rot.y;
        m->actor->shape.rot.z = known & 1 ? sCrowd.sway : -sCrowd.sway;
        if (m->cat == ACTORCAT_ENEMY)
            Brawl_Hold(m->actor);
    }
    sCrowd.lined = known;
    if (beat == 0 || beat == 6 || beat == 12)
        PlaySound(SFX_CURSOR);
    if (beat == 18)
        PlaySound(SFX_SKIP);
    if (!gChaosState.ctrl || !known || !gPackEv.ground)
        return;
    /* One, two, three, kick: the more of them, the less it is up to him */
    pull = Wild_Clamp(0.8f + known * 0.4f, 0.f, 4.5f) * Math_SinS((s16)(sCrowd.frames * 0x2aa));
    Pack_Push(Math_CosS(link->actor.shape.rot.y) * pull, -Math_SinS(link->actor.shape.rot.y) * pull);
    if (beat == 18 && known > 2)
        Pack_Push(Math_SinS(link->actor.shape.rot.y + 0x4000) * 5.f, Math_CosS(link->actor.shape.rot.y + 0x4000) * 5.f);
}

/* From one's shoulders to the hips of the one before */
static void Crowd_DrawConga(PlayState* play, Player* link)
{
    Vec3f from;
    Vec3f to;
    Vec3f side;
    MtxF f;
    Actor* a;
    f32 len;

    K3_Begin(play, 0);
    for (int i = 0; i < sCrowd.lined; ++i)
    {
        a = sCrowd.line[i].actor;
        if (!a || !a->update || Brawl_Outside(play, &a->world.pos, 60.f))
            continue;
        side.x = Math_CosS(a->shape.rot.y);
        side.z = -Math_SinS(a->shape.rot.y);
        for (int s = -1; s <= 1; s += 2)
        {
            from = a->world.pos;
            from.y += Wild_Clamp(Wild_Middle(a) * 1.2f, 12.f, 40.f);
            from.x += side.x * s * 7.f;
            from.z += side.z * s * 7.f;
            if (i)
            {
                to = sCrowd.line[i - 1].actor->world.pos;
                to.y += Wild_Clamp(Wild_Middle(sCrowd.line[i - 1].actor) * 0.9f, 10.f, 34.f);
            }
            else
                to = link->bodyPartsPos[BP_WAIST];
            to.x += side.x * s * 8.f;
            to.z += side.z * s * 8.f;
            len = Wild_Dist(&from, &to);
            /* Not there yet */
            if (len > 56.f)
                continue;
            len = Wild_Clamp(len, 6.f, 34.f);
            K3_Frame(&f, &from, -Wild_Way(to.y - from.y, Wild_DistXZ(&from, &to)), Wild_Yaw(&from, &to), 0, 1.f);
            K3_ModelR(K3M_FOLK_ARM, &f, 0.f, 0.f, 0.f, -0x4000, 0, 0, 0.6f, (len - 3.f) / 13.f, 0.6f, kPackColors[i & 7]);
            K3_ModelR(K3M_FOLK_HAND, &f, 0.f, 0.f, len - 3.f, -0x4000, 0, 0, s * 0.8f, 0.8f, 0.8f, 0xffffffff);
        }
    }
}

/*
 * Tax Collectors
 */
static void Crowd_Taxes(PlayState* play, Player* link)
{
    Actor* who;
    int n;

    if (sCrowd.taxed)
        sCrowd.taxed--;
    if (!Brawl_HitPending(link))
        return;
    who = link->cylinder.base.ac;
    if (!who || who->category != ACTORCAT_ENEMY)
        return;
    Brawl_CancelHit(link);
    if (sCrowd.taxed)
        return;
    sCrowd.taxed = FPS;
    n = gSave.info.playerData.rupees;
    if (n > 0)
    {
        n = (n + 9) / 10;
        Crowd_Paid(play, n);
        Pack_FloatText(&who->focus.pos, "TAX!", 0x60ff80ff, 1);
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_RUPEE, 6, 5.f, 0x60ff80ff);
        PlaySound(SFX_STRIKE);
        return;
    }
    /* Nothing left: they take what he has */
    Pack_Hurt(play, link, ONE_HEART, 0);
    Pack_FloatText(&who->focus.pos, "A heart, then.", 0xff6080ff, 1);
    Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_HEART, 5, 4.f, 0xff4060ff);
    PlaySound(SFX_LAUGH);
}

static void Crowd_DrawTaxes(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 size;

    K3_Begin(play, 0);
    EACH_ACTOR(a, play, ACTORCAT_ENEMY)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || Brawl_Outside(play, &a->focus.pos, 40.f))
            continue;
        /* A bowler hat, and a briefcase at its side */
        size = Wild_Clamp(Wild_Middle(a) / 22.f, 0.6f, 1.7f);
        pos = a->focus.pos;
        pos.y += 8.f * size;
        K3_Frame(&f, &pos, 0, a->shape.rot.y, (s16)(Math_SinS((s16)(sCrowd.frames * 0x500)) * 0x300), size);
        K3_Model(K3M_BOWLER, &f, 0);
        pos = Wild_Ahead(&a->world.pos, a->shape.rot.y + 0x4000, 16.f * size, 7.f * size + 2.f * Math_SinS((s16)(sCrowd.frames * 0x700)));
        K3_Frame(&f, &pos, 0, a->shape.rot.y, 0, size);
        K3_Model(K3M_BRIEFCASE, &f, 0);
    }
}

/*
 * Cow Stampede
 */
static void Crowd_Cows(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_PROP };
    Vec3f pos;
    f32 y;
    f32 d;
    s16 way;
    int left;

    if (!sCrowd.cowsRun)
    {
        if (!gChaosState.ctrl)
            return;
        if (sCrowd.cowWait)
            sCrowd.cowWait--;
        if (sCrowd.cowWait == COW_WARN)
        {
            sCrowd.cowYaw = (s16)Pack_Rand(0x10000);
            PlaySound(NA_SE_EV_COW_CRY);
        }
        if (sCrowd.cowWait < COW_WARN)
        {
            Pack_Sign(NULL, SIGN_ARROWS, 130.f, sCrowd.cowYaw, 0x40100060, 0xff8040c0);
            if (sCrowd.cowWait % 8 == 0)
            {
                Brawl_Quake(play, 2 + (COW_WARN - sCrowd.cowWait) / 14, 8);
                PlaySound(NA_SE_EV_HORSE_RUN);
            }
        }
        if (sCrowd.cowWait)
            return;
        sCrowd.cowsRun = 1;
        for (int i = 0; i < COWS; ++i)
        {
            pos = Wild_Ahead(&link->actor.world.pos, sCrowd.cowYaw, -COW_FAR - Pack_RandF(0.f, 160.f), 0.f);
            d = (i - (COWS - 1) * 0.5f) * 52.f + Pack_RandF(-14.f, 14.f);
            pos.x += Math_CosS(sCrowd.cowYaw) * d;
            pos.z -= Math_SinS(sCrowd.cowYaw) * d;
            sCrowd.cows[i].pos = pos;
            sCrowd.cows[i].step = (s16)Pack_Rand(0x10000);
            sCrowd.cows[i].on = 1;
            sCrowd.cows[i].hit = 0;
        }
        PlaySound(NA_SE_EV_COW_CRY);
        PlaySound(NA_SE_EV_COW_CRY_LV);
        return;
    }
    left = 0;
    for (int i = 0; i < COWS; ++i)
    {
        if (!sCrowd.cows[i].on)
            continue;
        pos = Wild_Ahead(&sCrowd.cows[i].pos, (s16)(sCrowd.cowYaw + Math_SinS((s16)(sCrowd.frames * 0x300 + i * 0x2500)) * 0x500), COW_SPEED + (i & 3) * 0.6f, 0.f);
        y = Brawl_FloorAt(play, &pos, 70.f);
        /* Over hills and ledges, nothing stops them */
        if (y > pos.y - 220.f)
            pos.y += Wild_Clamp(y - pos.y, -16.f, 16.f);
        sCrowd.cows[i].pos = pos;
        sCrowd.cows[i].step += 0x1a00;
        if (sCrowd.frames % 4 == i % 4)
            Pack_Burst(&pos, PART_SMOKE, 1, 2.f, 0xc8b8a0a0);
        way = Wild_Yaw(&link->actor.world.pos, &pos) - sCrowd.cowYaw;
        d = Wild_DistXZ(&pos, &link->actor.world.pos);
        if (d > COW_FAR && Math_CosS(way) > 0.f)
        {
            sCrowd.cows[i].on = 0;
            continue;
        }
        left++;
        if (gChaosState.ctrl && !sCrowd.cows[i].hit && d < 34.f && fabsf(pos.y - link->actor.world.pos.y) < 46.f && link->invincibilityTimer <= 0)
        {
            sCrowd.cows[i].hit = 1;
            Crowd_Strike(play, link, ONE_HEART, sCrowd.cowYaw, 14.f);
            Pack_Trip(play, link);
            PlaySound(SFX_HAMMER);
            PlaySound(NA_SE_EV_COW_CRY);
            Pack_Note(play, "MOO!", 0xffffffff);
        }
        if ((sCrowd.frames + i) % 5)
            continue;
        for (int c = 0; c < 2; ++c)
        {
            EACH_ACTOR(a, play, kCats[c])
            {
                if (c ? !Wild_IsPot(a) || a == link->heldActor : !Pack_LiveEnemy(a))
                    continue;
                if (Wild_DistXZ(&a->world.pos, &pos) > 46.f || fabsf(a->world.pos.y - pos.y) > 60.f)
                    continue;
                Wild_Hit(play, a);
                if (!c)
                    Brawl_Knock(a, sCrowd.cowYaw, 110.f);
                PlaySound(SFX_HAMMER);
            }
        }
    }
    if (sCrowd.frames % 6 == 0)
    {
        Brawl_Quake(play, 4, 6);
        PlaySound(NA_SE_EV_HORSE_RUN);
    }
    if (left)
        return;
    sCrowd.cowsRun = 0;
    sCrowd.cowWait = COW_EVERY;
}

static void Crowd_DrawCows(PlayState* play)
{
    MtxF f;
    Vec3f pos;
    f32 s;
    s16 leg;

    if (!sCrowd.cowsRun)
        return;
    K3_Begin(play, 0);
    for (int i = 0; i < COWS; ++i)
    {
        if (!sCrowd.cows[i].on || Brawl_Outside(play, &sCrowd.cows[i].pos, 80.f))
            continue;
        pos = sCrowd.cows[i].pos;
        s = Math_SinS(sCrowd.cows[i].step);
        pos.y += 4.f + 4.f * s;
        K3_Frame(&f, &pos, (s16)(Math_CosS(sCrowd.cows[i].step) * 0x500), sCrowd.cowYaw, 0, 1.15f);
        K3_Model(K3M_COW, &f, 0);
        /* A gallop: the front pair, then the back pair */
        for (int k = 0; k < 4; ++k)
        {
            leg = (s16)(Math_SinS((s16)(sCrowd.cows[i].step + (k & 2 ? 0x7000 : 0) + (k & 1) * 0x1000)) * 0x2600);
            K3_ModelR(K3M_COW_LEG, &f, k & 1 ? 8.f : -8.f, 22.f, k & 2 ? -17.f : 15.f, leg, 0, 0, 1.f, 1.f, 1.f, 0);
        }
        K3_ModelR(K3M_COW_TAIL, &f, 0.f, 38.f, -25.f, (s16)(0x2400 + s * 0x1000), 0, 0, 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Dogpile
 */
static const s8 kPileAt[PILE][3] = { { 17, 5, 6 }, { -17, 5, 4 }, { 3, 6, 18 }, { -2, 6, -18 }, { 9, 19, 5 }, { -9, 19, -4 }, { 1, 21, -9 }, { 0, 33, 1 } };

static void Crowd_PileOff(PlayState* play, Player* link, int hurt)
{
    CrowdMember* m;
    s16 yaw;

    for (int i = 0; i < PILE; ++i)
    {
        m = &sCrowd.pile[i];
        yaw = (s16)(i * 0x2000);
        if (Crowd_MemberOk(play, m))
        {
            m->actor->shape.rot.x = m->actor->shape.rot.z = 0;
            if (m->cat == ACTORCAT_NPC)
                m->actor->world.pos = m->home;
            else
            {
                m->actor->freezeTimer = 0;
                m->actor->world.pos.y = Brawl_FloorAt(play, &m->actor->world.pos, 30.f);
                Brawl_Knock(m->actor, yaw, 110.f);
                Wild_Stun(m->actor, 30);
            }
        }
        else if (sCrowd.pileImps[i].on)
            Imp_Out(&sCrowd.pileImps[i]);
        m->actor = NULL;
        sCrowd.pileImps[i].on = 0;
    }
    sCrowd.piled = 0;
    sCrowd.pileWait = 8 * FPS;
    if (!hurt)
        return;
    Pack_Burst(&link->actor.world.pos, PART_STAR, 16, 7.f, 0xffe060ff);
    Pack_Blast(play, &link->actor.world.pos);
    Zany_Launch(link, 9.f);
    Pack_Voice(link, VOICE_SURPRISE);
}

static void Crowd_PileOn(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    Vec3f pos;
    int n;

    n = 0;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (n >= PILE || !a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a) || a->colChkInfo.mass == MASS_IMMOVABLE))
                continue;
            if (Wild_DistXZ(&a->world.pos, &link->actor.world.pos) > 550.f || Wild_Middle(a) > 40.f)
                continue;
            sCrowd.pile[n].actor = a;
            sCrowd.pile[n].cat = kCats[c];
            sCrowd.pile[n].id = a->id;
            sCrowd.pile[n].home = a->world.pos;
            sCrowd.pileFrom[n++] = a->world.pos;
        }
    }
    /* Too few for a heap: some more drop by */
    for (; n < 5; ++n)
    {
        if (!Wild_Spot(play, &link->actor.world.pos, 90.f, 170.f, &pos))
            pos = Wild_Ahead(&link->actor.world.pos, (s16)(n * 0x3000), 60.f, 0.f);
        sCrowd.pile[n].actor = NULL;
        Imp_Set(&sCrowd.pileImps[n], &pos, Wild_Yaw(&pos, &link->actor.world.pos), 1.3f, 1);
        sCrowd.pileFrom[n] = pos;
        Pack_Burst(&pos, PART_SMOKE, 6, 3.f, 0xf0f0f0c0);
    }
    for (; n < PILE; ++n)
    {
        sCrowd.pile[n].actor = NULL;
        sCrowd.pileImps[n].on = 0;
    }
    sCrowd.piled = 1;
    sCrowd.mash = PILE_MASH;
    sCrowd.pileTime = 0;
    PlaySound(SFX_FOUND);
    Pack_Note(play, "DOGPILE!", 0xffd040ff);
}

static void Crowd_Pile(PlayState* play, Player* link)
{
    CrowdMember* m;
    Input* input;
    Vec3f to;
    f32 t;
    f32 wob;

    if (!sCrowd.piled)
    {
        if (!gChaosState.ctrl)
            return;
        if (sCrowd.pileWait)
            sCrowd.pileWait--;
        else if (Pack_Standing(link) && Pack_Free(link))
            Crowd_PileOn(play, link);
        return;
    }
    if (gPackEv.room || !gChaosState.ctrl)
    {
        Crowd_PileOff(play, link, 0);
        return;
    }
    sCrowd.pileTime++;
    if (sCrowd.piled < 18)
        sCrowd.piled++;
    t = Wild_Clamp((sCrowd.piled - 1) / 16.f, 0.f, 1.f);
    if (sCrowd.pileShake)
        sCrowd.pileShake -= sCrowd.pileShake > 0x100 ? 0x100 : sCrowd.pileShake;
    for (int i = 0; i < PILE; ++i)
    {
        m = &sCrowd.pile[i];
        if (!Crowd_MemberOk(play, m) && !sCrowd.pileImps[i].on)
            continue;
        wob = Math_SinS((s16)(sCrowd.frames * 0x2800 + i * 0x2f00)) * (1.f + sCrowd.pileShake / 512.f);
        to.x = link->actor.world.pos.x + kPileAt[i][0] + wob;
        to.y = link->actor.world.pos.y + kPileAt[i][1] + wob * 0.6f;
        to.z = link->actor.world.pos.z + kPileAt[i][2];
        /* A leap, all at once */
        to.x = sCrowd.pileFrom[i].x + (to.x - sCrowd.pileFrom[i].x) * t;
        to.y = sCrowd.pileFrom[i].y + (to.y - sCrowd.pileFrom[i].y) * t + 300.f * t * (1.f - t);
        to.z = sCrowd.pileFrom[i].z + (to.z - sCrowd.pileFrom[i].z) * t;
        if (!Crowd_MemberOk(play, m))
        {
            sCrowd.pileImps[i].w.pos = to;
            continue;
        }
        m->actor->world.pos = m->actor->prevPos = to;
        m->actor->velocity.y = 0.f;
        m->actor->shape.rot.y = (s16)(i * 0x3700);
        m->actor->shape.rot.x = (s16)(t * 0x3400);
        m->actor->shape.rot.z = (s16)(wob * 0x180);
        if (m->cat == ACTORCAT_ENEMY)
            Brawl_Hold(m->actor);
    }
    if (sCrowd.piled == 17)
    {
        PlaySound(SFX_THUD);
        PlaySound(SFX_HAMMER);
        Brawl_Quake(play, 6, 10);
        Pack_Burst(&link->actor.world.pos, PART_SMOKE, 14, 6.f, 0xd0c8b8d0);
        Pack_Hurt(play, link, HALF_HEART, 0);
        Pack_Voice(link, VOICE_GROAN);
    }
    if (sCrowd.piled < 17)
        return;
    input = Wild_Input(play);
    if (input->press.button & A_BUTTON)
    {
        if (sCrowd.mash)
            sCrowd.mash--;
        sCrowd.pileShake = 0x600;
        PlaySound(sCrowd.mash & 1 ? NA_SE_EV_DIG_UP : SFX_CURSOR);
        to = link->actor.world.pos;
        to.y += 20.f;
        Pack_Burst(&to, PART_SMOKE, 3, 4.f, 0xd0c8b8b0);
    }
    Brawl_BlockInput(input);
    LINK_SPEED(link) = 0.f;
    Wild_Safe(link);
    if (sCrowd.pileTime % (2 * FPS) == 0)
        Pack_Hurt(play, link, QUARTER_HEART, 0);
    if (!sCrowd.mash || sCrowd.pileTime > PILE_MOST)
        Crowd_PileOff(play, link, 1);
}

static void Crowd_DrawPile(PlayState* play)
{
    MtxF f;
    f32 t;

    if (!sCrowd.piled)
        return;
    t = Wild_Clamp((sCrowd.piled - 1) / 16.f, 0.f, 1.f);
    K3_Begin(play, 0);
    for (int i = 0; i < PILE; ++i)
    {
        if (!sCrowd.pileImps[i].on)
            continue;
        K3_Frame(&f, &sCrowd.pileImps[i].w.pos, (s16)(t * 0x3400), (s16)(i * 0x3700), 0, 1.3f);
        Imp_Pose(&f, (s16)(Math_SinS((s16)(sCrowd.frames * 0x1000 + i * 0x3000)) * 0x1800), -0x7000, -0x6000, sCrowd.pileImps[i].color, 0);
    }
}

/*
 * Food Fight
 */
static void Crowd_Throw(PlayState* play, Player* link)
{
    ZanyFood* food;
    Actor* by;
    Vec3f to;
    f32 t;
    int n;

    food = NULL;
    for (int i = 0; i < FOOD; ++i)
        if (!sCrowd.food[i].on)
            food = &sCrowd.food[i];
    if (!food)
        return;
    by = NULL;
    n = 0;
    for (int c = 0; c < 2; ++c)
    {
        EACH_ACTOR(a, play, c ? ACTORCAT_NPC : ACTORCAT_ENEMY)
        {
            if (c ? !Pack_Person(a) : !Pack_LiveEnemy(a))
                continue;
            if (a == sCrowd.thrower && Pack_Rand(3))
                continue;
            if (Wild_DistXZ(&a->world.pos, &link->actor.world.pos) < 520.f && Pack_Rand(++n) == 0)
                by = a;
        }
    }
    if (by)
    {
        food->pos = by->focus.pos;
        food->pos.y += 6.f;
        by->shape.rot.y = Wild_Yaw(&by->world.pos, &link->actor.world.pos);
    }
    else
    {
        /* Nobody here: from who knows where */
        if (!Wild_Spot(play, &link->actor.world.pos, 230.f, 330.f, &food->pos))
            return;
        food->pos.y += 70.f;
    }
    sCrowd.thrower = by;
    food->on = 1;
    food->kind = Pack_Rand(3);
    food->spin = 0;
    to = link->bodyPartsPos[BP_HEAD];
    t = Wild_Clamp(Wild_Dist(&food->pos, &to) / 11.f, 12.f, 36.f);
    /* Where he will be, more or less */
    to.x += Math_SinS(LINK_YAW(link)) * LINK_SPEED(link) * t * 0.7f;
    to.z += Math_CosS(LINK_YAW(link)) * LINK_SPEED(link) * t * 0.7f;
    food->vel.x = (to.x - food->pos.x) / t;
    food->vel.y = (to.y - food->pos.y) / t + FOOD_G * 0.5f * t;
    food->vel.z = (to.z - food->pos.z) / t;
    PlaySound(NA_SE_IT_SLING_SHOT);
}

static void Crowd_Splat(ZanyFood* food, int big)
{
    static const u32 kColors[3][2] = { { 0xfff4d8ff, 0xf0d8a0ff }, { 0xe02818ff, 0xf07038ff }, { 0x90b8d8ff, 0xd8e8f0ff } };

    Pack_Burst(&food->pos, PART_DROP, big ? 12 : 7, big ? 5.f : 3.f, kColors[food->kind][0]);
    Pack_Burst(&food->pos, PART_BUBBLE, 5, 3.f, kColors[food->kind][1]);
    food->on = 0;
}

static void Crowd_Eat(PlayState* play, Player* link, ZanyFood* food)
{
    s16 yaw;

    yaw = Wild_Way(food->vel.x, food->vel.z);
    if ((link->stateFlags1 & P1_SHIELDING) && Math_CosS(yaw + 0x8000 - link->actor.shape.rot.y) > 0.3f)
    {
        PlaySound(NA_SE_IT_SHIELD_BOUND);
        Crowd_Splat(food, 1);
        return;
    }
    switch (food->kind)
    {
    case FOOD_PIE:
        sCrowd.pie = PIE_WIPES;
        sCrowd.pieTime = PIE_FRAMES;
        PlaySound(NA_SE_EV_BOMB_DROP_WATER);
        PlaySound(SFX_LAUGH);
        Pack_Voice(link, VOICE_SURPRISE);
        Pack_Note(play, "SPLAT!", 0xfff0c0ff);
        break;
    case FOOD_TOMATO:
        sCrowd.tomato = 3 * FPS;
        Pack_Hurt(play, link, QUARTER_HEART, 0);
        PlaySound(NA_SE_EN_AWA_BREAK);
        Pack_Voice(link, VOICE_DAMAGE);
        break;
    default:
        /* A slap that turns him around */
        Crowd_Strike(play, link, QUARTER_HEART, yaw, 9.f);
        Brawl_Turn(link, link->actor.shape.rot.y + 0x7000);
        PlaySound(NA_SE_IT_SHIELD_BOUND);
        PlaySound(NA_SE_EV_FISH_LEAP);
        Pack_Note(play, "SLAP!", 0xa0d8ffff);
        break;
    }
    Crowd_Splat(food, 1);
}

static void Crowd_Food(PlayState* play, Player* link)
{
    ZanyFood* food;
    Vec3f mid;
    Input* input;
    f32 floor;

    if (sCrowd.tomato)
        sCrowd.tomato--;
    if (sCrowd.wiped)
        sCrowd.wiped--;
    if (sCrowd.pie)
    {
        if (!--sCrowd.pieTime)
            sCrowd.pie = 0;
        input = Wild_Input(play);
        if (gChaosState.ctrl && (input->press.button & B_BUTTON) && sCrowd.wiped < 3)
        {
            sCrowd.pie--;
            sCrowd.wiped = 9;
            PlaySound(NA_SE_PL_WALK_CONCRETE);
            Pack_Burst(&link->bodyPartsPos[BP_HEAD], PART_DROP, 6, 4.f, 0xfff4d8ff);
            if (!sCrowd.pie)
                PlaySound(SFX_DECIDE);
        }
        Brawl_Release(input, B_BUTTON);
    }
    mid = link->bodyPartsPos[BP_HEAD];
    mid.y -= 8.f;
    for (int i = 0; i < FOOD; ++i)
    {
        food = &sCrowd.food[i];
        if (!food->on)
            continue;
        food->vel.y -= FOOD_G;
        food->pos.x += food->vel.x;
        food->pos.y += food->vel.y;
        food->pos.z += food->vel.z;
        food->spin += 0x900;
        if (gChaosState.ctrl && Wild_Dist(&food->pos, &mid) < 24.f)
        {
            Crowd_Eat(play, link, food);
            continue;
        }
        floor = Brawl_FloorAt(play, &food->pos, 20.f);
        if (food->pos.y < floor + 2.f || food->pos.y < link->actor.world.pos.y - 300.f || ++food->on > 90)
        {
            PlaySound(NA_SE_EN_AWA_BREAK);
            Crowd_Splat(food, 0);
        }
    }
    if (!gChaosState.ctrl)
        return;
    if (sCrowd.throwWait)
    {
        sCrowd.throwWait--;
        return;
    }
    sCrowd.throwWait = FPS * 2 / 3 + Pack_Rand(FPS);
    Crowd_Throw(play, link);
}

static void Crowd_DrawFood(PlayState* play)
{
    static const u16 kModels[3] = { K3M_CREAM_PIE, K3M_TOMATO, K3M_THROWN_FISH };
    ZanyFood* food;
    MtxF f;

    K3_Begin(play, 0);
    for (int i = 0; i < FOOD; ++i)
    {
        food = &sCrowd.food[i];
        if (!food->on)
            continue;
        /* A pie flies with its cream ahead, the rest tumbles */
        K3_Frame(&f, &food->pos, food->kind == FOOD_PIE ? 0x3000 : food->spin, Wild_Way(food->vel.x, food->vel.z), food->kind == FOOD_PIE ? 0 : food->spin / 2, 1.15f);
        K3_Model(kModels[food->kind], &f, 0);
    }
}

/* What is on his face, on the glass in front of the camera */
static void Crowd_DrawFace(PlayState* play)
{
    static const struct { s16 x, y; u8 size; s16 turn; } kCream[] = {
        { 160, 112, 34, 0 }, { 82, 78, 28, 0x2400 }, { 244, 84, 28, 0x6800 },
        { 74, 182, 28, 0x9c00 }, { 246, 184, 30, 0xd000 }, { 160, 200, 26, 0x4400 },
        { 160, 32, 26, 0xb800 }, { 20, 124, 24, 0x7000 }, { 306, 128, 24, 0x1800 },
        { 28, 26, 22, 0xe000 }, { 296, 24, 22, 0x5400 }, { 16, 222, 20, 0x1000 }, { 306, 226, 20, 0x8800 },
    };
    MtxF f;
    f32 slide;
    int left;

    K3_Begin(play, 0);
    if (sCrowd.pie)
    {
        /* Wiped away from the middle outward, the rest running down */
        left = (int)ARRAY_COUNT(kCream) * sCrowd.pie / PIE_WIPES;
        slide = (PIE_FRAMES - sCrowd.pieTime) * 0.08f;
        for (int i = 0; i < (int)ARRAY_COUNT(kCream); ++i)
        {
            if (i < (int)ARRAY_COUNT(kCream) - left)
                continue;
            Wild_Glass(play, &f, kCream[i].x, kCream[i].y + slide, 1.f + (i & 3), kCream[i].turn, kCream[i].size * 0.1f);
            K3_Model(K3M_CREAM_SPLAT, &f, 0);
        }
    }
    if (sCrowd.tomato)
    {
        slide = (3 * FPS - sCrowd.tomato) * 0.5f;
        Wild_Glass(play, &f, 216.f, 74.f + slide, 6.f, 0x3000, sCrowd.tomato < 12 ? sCrowd.tomato * 0.11f : 1.35f);
        K3_Model(K3M_TOMATO_SPLAT, &f, 0);
    }
}

/*
 * Skunked
 */
static void Crowd_Skunk(PlayState* play, Player* link)
{
    Vec3f to;
    Vec3f vel;
    Input* input;
    f32 d;
    s16 yaw;

    if (sCrowd.skunkAct < 4 && gChaosState.ctrl)
    {
        if (sCrowd.skunkTime < 250)
            sCrowd.skunkTime++;
        switch (sCrowd.skunkAct)
        {
        case 0:
            if (!Zany_SpotSeen(play, 120.f, 200.f, &sCrowd.skunk.pos))
                sCrowd.skunk.pos = Wild_Ahead(&link->actor.world.pos, link->actor.shape.rot.y, 60.f, 0.f);
            sCrowd.skunkAct = 1;
            break;
        case 1:
            if (Zany_Walk(play, &sCrowd.skunk, &link->actor.world.pos, 9.f, 0x1000) > 48.f && sCrowd.skunkTime < 100)
                break;
            /* Around it turns, up goes the tail */
            sCrowd.skunkAct = 2;
            sCrowd.skunkTime = 0;
            break;
        case 2:
            sCrowd.skunk.speed = 0.f;
            yaw = Wild_Yaw(&sCrowd.skunk.pos, &link->actor.world.pos);
            Math_ScaledStepToS(&sCrowd.skunk.yaw, yaw + 0x8000, 0x1800);
            if (sCrowd.skunkTime == 14)
            {
                PlaySound(NA_SE_EN_FREEZAD_BREATH);
                PlaySound(SFX_LAUGH);
            }
            if (sCrowd.skunkTime > 13)
            {
                to = Wild_Ahead(&sCrowd.skunk.pos, yaw, 12.f, 14.f);
                for (int i = 0; i < 2; ++i)
                {
                    vel.x = Math_SinS(yaw) * 6.f + Pack_RandF(-1.5f, 1.5f);
                    vel.y = Pack_RandF(0.f, 3.f);
                    vel.z = Math_CosS(yaw) * 6.f + Pack_RandF(-1.5f, 1.5f);
                    Pack_Particle(&to, &vel, PART_SMOKE, 22, i & 1 ? 0xa8dc50a0 : 0x6cb83090);
                }
            }
            if (sCrowd.skunkTime < 34)
                break;
            sCrowd.stink = 1;
            Pack_Voice(link, VOICE_SNEEZE);
            Pack_Note(play, "PEE-YEW!", 0xb0f040ff);
            sCrowd.skunkAct = 3;
            sCrowd.skunkTime = 0;
            break;
        case 3:
            to = Wild_Ahead(&sCrowd.skunk.pos, Wild_Yaw(&link->actor.world.pos, &sCrowd.skunk.pos), 200.f, 0.f);
            Zany_Walk(play, &sCrowd.skunk, &to, 10.f, 0x1000);
            if (sCrowd.skunkTime < 3 * FPS)
                break;
            Pack_Burst(&sCrowd.skunk.pos, PART_SMOKE, 6, 3.f, 0x90d040b0);
            sCrowd.skunkAct = 4;
            break;
        }
    }
    if (!sCrowd.stink)
        return;
    if (link->stateFlags1 & P1_WATER)
    {
        /* A bath */
        sCrowd.stink = 0;
        Pack_Burst(&link->bodyPartsPos[BP_WAIST], PART_BUBBLE, 24, 6.f, 0xd0f0ffff);
        Pack_Note(play, "Fresh!", 0xa0e8ffff);
        PlaySound(SFX_ITEM);
        Pack_End(CHAOS_SKUNKED);
        return;
    }
    if (sCrowd.frames % 3 == 0)
    {
        /* It rises off him in wisps */
        to = link->bodyPartsPos[sCrowd.frames % 2 ? BP_HEAD : BP_WAIST];
        to.x += Pack_RandF(-9.f, 9.f);
        to.z += Pack_RandF(-9.f, 9.f);
        vel.x = Pack_RandF(-0.4f, 0.4f);
        vel.y = 1.7f;
        vel.z = Pack_RandF(-0.4f, 0.4f);
        Pack_Particle(&to, &vel, PART_SMOKE, 26, 0x98d038a0);
    }
    if (sCrowd.frames % 24 == 0)
        PlaySound(NA_SE_EN_PIHAT_FLY);
    input = Wild_Input(play);
    EACH_ACTOR(a, play, ACTORCAT_NPC)
    {
        if (!Pack_Person(a))
            continue;
        d = Wild_DistXZ(&a->world.pos, &link->actor.world.pos);
        if (d > 230.f)
            continue;
        /* Away from him, a hand on the nose; nobody will talk to that */
        yaw = Wild_Yaw(&link->actor.world.pos, &a->world.pos);
        to = Wild_Ahead(&a->world.pos, yaw, 60.f, 0.f);
        Brawl_StepToward(play, a, &to, 5.f);
        a->shape.rot.y = yaw;
        if (d > 130.f)
            continue;
        if ((input->press.button & A_BUTTON) && gChaosState.ctrl)
        {
            Pack_FloatText(&a->focus.pos, "Not with that smell!", 0xc0f060ff, 1);
            PlaySound(SFX_CANCEL);
        }
        Brawl_Release(input, A_BUTTON);
    }
}

static void Crowd_DrawSkunk(PlayState* play)
{
    MtxF f;
    f32 x;
    f32 y;
    s16 t;

    K3_Begin(play, 0);
    if (sCrowd.skunkAct && sCrowd.skunkAct < 4)
    {
        Zany_WalkerFrame(&f, &sCrowd.skunk, 3.f, 1.f);
        K3_Model(K3M_SKUNK, &f, 0);
        K3_ModelR(K3M_SKUNK_TAIL, &f, 0.f, 11.f, -11.f, sCrowd.skunkAct == 2 ? -0x200 : (s16)(-0x1c00 + Math_SinS(sCrowd.skunk.step) * 0x400), 0, 0, 1.f, 1.f, 1.f, 0);
    }
    if (!sCrowd.stink)
        return;
    for (int i = 0; i < FLIES; ++i)
    {
        /* On the glass: they buzz about, settle, and buzz about again */
        t = (s16)(sCrowd.frames * (0x190 + i * 0x31) + i * 0x1d3b);
        x = 160.f + Math_SinS(t) * (60.f + i * 10.f) + 14.f * Math_SinS((s16)(sCrowd.frames * 0x1300 + i * 0x3000));
        y = 116.f + Math_CosS((s16)(t * 3 / 2)) * (40.f + i * 6.f) + 10.f * Math_CosS((s16)(sCrowd.frames * 0x1700 + i * 0x5000));
        Wild_Glass(play, &f, x, y, 2.f, (s16)(t * 2 + Math_SinS((s16)(sCrowd.frames * 0x700 + i * 0x2000)) * 0x3000), 0.6f + (i % 3) * 0.16f);
        K3_Model(K3M_FLY, &f, 0);
        for (int w = -1; w <= 1; w += 2)
            K3_ModelR(K3M_FLY_WING, &f, w * 4.f, 8.f, 11.f, 0, (s16)(w * (sCrowd.frames & 1 ? -0x3400 : 0x600)), (s16)(w * 0x1c00), w * 1.f, 1.f, 1.f, 0);
    }
}

/*
 * Toast Cat
 */
static Vec3f* Crowd_Rainbow(int back)
{
    if (back >= sCrowd.bowSet)
        back = sCrowd.bowSet - 1;
    return &sCrowd.bow[(sCrowd.bowAt + TOAST_TRAIL - back) % TOAST_TRAIL];
}

/* The piece of it that is at `at`, or -1 */
static int Crowd_OnRainbow(const Vec3f* at)
{
    Vec3f* p;

    for (int i = 4; i < sCrowd.bowSet; i += 2)
    {
        p = Crowd_Rainbow(i);
        if (Wild_DistXZ(p, at) < 25.f && at->y > p->y - 52.f && at->y < p->y + 24.f)
            return i;
    }
    return -1;
}

static void Crowd_Board(Actor* a, int cat, int back)
{
    ToastRider* r;

    for (int i = a ? 1 : 0; i < (a ? RIDERS : 1); ++i)
    {
        r = &sCrowd.riders[i];
        if (r->on)
            continue;
        r->on = 1;
        r->actor = a;
        r->cat = cat;
        r->id = a ? a->id : 0;
        r->back = back;
        PlaySound(NA_SE_EV_FANTOM_WARP_S2);
        return;
    }
}

static int Crowd_Rides(const Actor* a)
{
    for (int i = 1; i < RIDERS; ++i)
    {
        if (sCrowd.riders[i].on && sCrowd.riders[i].actor == a)
            return 1;
    }
    return 0;
}

static void Crowd_Toast(PlayState* play, Player* link)
{
    static const u8 kCats[] = { ACTORCAT_ENEMY, ACTORCAT_NPC };
    ToastRider* r;
    Input* input;
    Vec3f at;
    int n;

    if (!gChaosState.ctrl)
        return;
    /* Around and around, and slowly after him */
    if (!sCrowd.bowSet)
        sCrowd.toastMid = link->actor.world.pos;
    at = link->actor.world.pos;
    n = Wild_DistXZ(&sCrowd.toastMid, &at) > 60.f;
    Math_StepToF(&sCrowd.toastMid.y, at.y, 2.f);
    if (n && !sCrowd.riders[0].on)
        sCrowd.toastMid = Wild_Ahead(&sCrowd.toastMid, Wild_Yaw(&sCrowd.toastMid, &at), 1.3f, 0.f);
    sCrowd.toastTurn += 0x2a0;
    at = Wild_Ahead(&sCrowd.toastMid, sCrowd.toastTurn, TOAST_R * (0.72f + 0.42f * Math_SinS((s16)(sCrowd.toastTurn * 3 / 2 + sCrowd.frames * 0x30))), 36.f + Math_SinS((s16)(sCrowd.toastTurn * 3)) * 16.f);
    sCrowd.bowAt = (sCrowd.bowAt + 1) % TOAST_TRAIL;
    sCrowd.bow[sCrowd.bowAt] = at;
    if (sCrowd.bowSet < TOAST_TRAIL)
        sCrowd.bowSet++;
    if (sCrowd.frames % 8 == 0)
        Zany_SoundAt(play, &at, (sCrowd.frames & 8) ? NA_SE_SY_FSEL_CURSOR : NA_SE_SY_CARROT_RECOVER);
    Pack_Particle(Crowd_Rainbow(6 + Pack_Rand(30)), &(Vec3f){ 0.f, 0.4f, 0.f }, PART_STAR, 14, 0xffffffff);
    /* Who touches it goes along */
    if (sCrowd.rideWait)
        sCrowd.rideWait--;
    else if (!sCrowd.riders[0].on && Pack_Free(link))
    {
        n = Crowd_OnRainbow(&link->actor.world.pos);
        if (n >= 0)
        {
            Crowd_Board(NULL, 0, n);
            sCrowd.ride = 0;
            Pack_Voice(link, VOICE_SURPRISE);
        }
    }
    for (int c = 0; c < (int)ARRAY_COUNT(kCats) && sCrowd.frames % 3 == 0; ++c)
    {
        EACH_ACTOR(a, play, kCats[c])
        {
            if (!a->draw || (c ? !Pack_Person(a) : !Pack_LiveEnemy(a)) || Crowd_Rides(a))
                continue;
            n = Crowd_OnRainbow(&a->world.pos);
            if (n >= 0)
                Crowd_Board(a, kCats[c], n);
        }
    }
    for (int i = 0; i < RIDERS; ++i)
    {
        r = &sCrowd.riders[i];
        if (!r->on)
            continue;
        /* Up the rainbow, toward the cat */
        if (r->back > 7.f + i * 5)
            r->back -= 0.22f;
        at = *Crowd_Rainbow((int)r->back);
        at.y -= 8.f;
        if (r->actor)
        {
            if (!Brawl_ActorOk(play, r->actor, r->cat) || r->actor->id != r->id)
            {
                r->on = 0;
                continue;
            }
            r->actor->world.pos = at;
            r->actor->velocity.y = 0.f;
            r->actor->shape.rot.y += 0x700;
            Brawl_Hold(r->actor);
            continue;
        }
        input = Wild_Input(play);
        if ((input->press.button & A_BUTTON) || ++sCrowd.ride > RIDE_FRAMES || !Pack_Free(link))
        {
            /* Off he goes */
            r->on = 0;
            sCrowd.rideWait = 2 * FPS;
            ChaosBase_Fling(sCrowd.toastTurn + 0x4000, 9.f, 10);
            Zany_Launch(link, 7.f);
            PlaySound(SFX_POP);
            continue;
        }
        Zany_Carry(play, link, &at);
        Brawl_Turn(link, (s16)(sCrowd.toastTurn + 0x4000));
    }
}

static void Crowd_ToastEnd(PlayState* play)
{
    ToastRider* r;

    for (int i = 0; i < RIDERS; ++i)
    {
        r = &sCrowd.riders[i];
        if (r->on && r->actor && play && Brawl_ActorOk(play, r->actor, r->cat))
            r->actor->freezeTimer = 0;
        r->on = 0;
    }
    ChaosBase_SafeFall();
    sCrowd.bowSet = 0;
}

static void Crowd_DrawToast(PlayState* play)
{
    MtxF f;
    Vec3f* a;
    Vec3f* b;
    Vec3f mid;
    s16 yaw;
    s16 leg;
    f32 k;

    if (sCrowd.bowSet < 3)
        return;
    K3_Begin(play, 0);
    for (int i = 2; i + 1 < sCrowd.bowSet; ++i)
    {
        a = Crowd_Rainbow(i + 1);
        b = Crowd_Rainbow(i);
        /* (Not right at the camera, where it would be all there is to see) */
        if (Brawl_Outside(play, a, 40.f) || Wild_Dist(a, &play->view.eye) < 60.f)
            continue;
        mid.x = (a->x + b->x) * 0.5f;
        mid.y = (a->y + b->y) * 0.5f + (((i / 2 + sCrowd.frames / 4) & 1) ? 1.8f : -1.8f);
        mid.z = (a->z + b->z) * 0.5f;
        k = Wild_Clamp((sCrowd.bowSet - i) / 10.f, 0.25f, 1.f);
        K3_Frame(&f, &mid, 0, (s16)(Wild_Yaw(a, b) - 0x4000), 0, 1.f);
        K3_ModelR(K3M_RAINBOW_PIECE, &f, 0.f, 0.f, 0.f, 0, 0, 0, Wild_DistXZ(a, b) * 0.106f, 0.92f * k, 1.f, 0xffffffff);
    }
    yaw = Wild_Yaw(Crowd_Rainbow(1), Crowd_Rainbow(0)) - 0x4000;
    mid = *Crowd_Rainbow(0);
    mid.y += Math_SinS((s16)(sCrowd.frames * 0x1400)) * 2.f;
    if (Wild_Dist(&mid, &play->view.eye) < 100.f)
        return;
    K3_Frame(&f, &mid, 0, yaw, (s16)(Math_SinS((s16)(sCrowd.frames * 0x1400)) * 0x300), 1.1f);
    K3_Model(K3M_TOAST, &f, 0);
    K3_ModelR(K3M_CAT_HEAD, &f, 21.f, -5.f, 3.f, 0, 0x2400, 0, 0.92f, 0.92f, 0.92f, 0);
    K3_ModelR(K3M_CAT_TAIL, &f, -20.f, -4.f, 0.f, 0, 0, (s16)(0xc00 + Math_SinS((s16)(sCrowd.frames * 0x1000)) * 0x900), 0.62f, 0.62f, 0.62f, 0);
    for (int i = 0; i < 4; ++i)
    {
        leg = (s16)(Math_SinS((s16)(sCrowd.frames * 0x1800 + (i == 0 || i == 3 ? 0 : 0x8000))) * 0x1400);
        K3_ModelR(K3M_CAT_LIMB, &f, i < 2 ? 13.f : -13.f, -17.f, i & 1 ? 5.f : -5.f, 0, 0, leg, 0.6f, 0.5f, 0.6f, 0);
    }
}

/*
 * The pack's hooks
 */
static int Crowd_CanPick(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CONGA_LINE:
        return Pack_EnemyCount(play) + Pack_PeopleCount(play) > 0;
    case CHAOS_TAX_COLLECTORS:
        return Pack_EnemyCount(play) > 0;
    }
    return 1;
}

static void Crowd_Start(PlayState* play, int effect)
{
    switch (effect)
    {
    case CHAOS_CONGA_LINE:
        sCrowd.lined = sCrowd.trailSet = 0;
        break;
    case CHAOS_TAX_COLLECTORS:
        sCrowd.taxed = 0;
        break;
    case CHAOS_COW_STAMPEDE:
        sCrowd.cowsRun = 0;
        sCrowd.cowWait = COW_WARN + 1;
        break;
    case CHAOS_DOGPILE:
        memset(sCrowd.pile, 0, sizeof(sCrowd.pile));
        memset(sCrowd.pileImps, 0, sizeof(sCrowd.pileImps));
        sCrowd.piled = 0;
        sCrowd.pileWait = FPS;
        break;
    case CHAOS_FOOD_FIGHT:
        memset(sCrowd.food, 0, sizeof(sCrowd.food));
        sCrowd.thrower = NULL;
        sCrowd.throwWait = FPS / 2;
        sCrowd.pie = sCrowd.tomato = sCrowd.wiped = 0;
        break;
    case CHAOS_SKUNKED:
        memset(&sCrowd.skunk, 0, sizeof(sCrowd.skunk));
        sCrowd.skunkAct = sCrowd.skunkTime = sCrowd.stink = 0;
        break;
    case CHAOS_TOAST_CAT:
        sCrowd.bowSet = sCrowd.rideWait = 0;
        break;
    }
}

static void Crowd_End(PlayState* play, int effect)
{
    Player* link;

    link = GET_PLAYER(play);
    if (effect == CHAOS_CONGA_LINE)
        Crowd_LineOut(play);
    if (effect == CHAOS_DOGPILE && sCrowd.piled && link)
        Crowd_PileOff(play, link, 1);
    if (effect == CHAOS_TOAST_CAT)
        Crowd_ToastEnd(play);
}

static void Crowd_NewScene(void)
{
    /* Whoever lives there stays there; the skunk comes along */
    sCrowd.lined = sCrowd.trailSet = sCrowd.cowsRun = sCrowd.piled = sCrowd.bowSet = 0;
    memset(sCrowd.riders, 0, sizeof(sCrowd.riders));
    sCrowd.cowWait = 4 * FPS;
    sCrowd.pileWait = 2 * FPS;
    memset(sCrowd.pile, 0, sizeof(sCrowd.pile));
    memset(sCrowd.pileImps, 0, sizeof(sCrowd.pileImps));
    memset(sCrowd.food, 0, sizeof(sCrowd.food));
    sCrowd.thrower = NULL;
    if (sCrowd.skunkAct)
        sCrowd.skunkAct = sCrowd.stink ? 4 : 0;
}

static void Crowd_Update(PlayState* play, Player* link)
{
    sCrowd.frames++;
    if (Crowd_On(CHAOS_CONGA_LINE))
        Crowd_Conga(play, link);
    if (Crowd_On(CHAOS_TAX_COLLECTORS))
        Crowd_Taxes(play, link);
    if (Crowd_On(CHAOS_COW_STAMPEDE))
        Crowd_Cows(play, link);
    if (Crowd_On(CHAOS_DOGPILE))
        Crowd_Pile(play, link);
    if (Crowd_On(CHAOS_FOOD_FIGHT))
        Crowd_Food(play, link);
    if (Crowd_On(CHAOS_SKUNKED))
        Crowd_Skunk(play, link);
    if (Crowd_On(CHAOS_TOAST_CAT))
        Crowd_Toast(play, link);
}

static void Crowd_LinkMatrix(Actor* link, PlayState* play)
{
    if (Crowd_On(CHAOS_CONGA_LINE) && sCrowd.lined)
        Matrix_RotateZS(sCrowd.sway, MTXMODE_APPLY);
    if (Crowd_On(CHAOS_DOGPILE) && sCrowd.piled >= 17)
    {
        /* Flat on his face under all of them */
        Matrix_Translate(0.f, 700.f, 0.f, MTXMODE_APPLY);
        Matrix_RotateXS(0x3c00, MTXMODE_APPLY);
        Matrix_RotateYS((s16)(Math_SinS((s16)(sCrowd.frames * 0x3000)) * sCrowd.pileShake), MTXMODE_APPLY);
        Matrix_Translate(0.f, -2000.f, 0.f, MTXMODE_APPLY);
    }
}

static void Crowd_DrawWorld(PlayState* play)
{
    Player* link;

    link = GET_PLAYER(play);
    if (!link)
        return;
    if (Crowd_On(CHAOS_CONGA_LINE) && sCrowd.lined)
        Crowd_DrawConga(play, link);
    if (Crowd_On(CHAOS_TAX_COLLECTORS))
        Crowd_DrawTaxes(play);
    if (Crowd_On(CHAOS_COW_STAMPEDE))
        Crowd_DrawCows(play);
    if (Crowd_On(CHAOS_DOGPILE))
        Crowd_DrawPile(play);
    if (Crowd_On(CHAOS_FOOD_FIGHT))
    {
        Crowd_DrawFood(play);
        Crowd_DrawFace(play);
    }
    if (Crowd_On(CHAOS_SKUNKED))
        Crowd_DrawSkunk(play);
    if (Crowd_On(CHAOS_TOAST_CAT))
        Crowd_DrawToast(play);
}

const ChaosPart kZanyCrowd = {
    .canPick    = Crowd_CanPick,
    .start      = Crowd_Start,
    .end        = Crowd_End,
    .update     = Crowd_Update,
    .newScene   = Crowd_NewScene,
    .linkMatrix = Crowd_LinkMatrix,
    .drawWorld  = Crowd_DrawWorld,
};
