/*
 * Fork: Chaos Mode, signs: what shows that an effect is at work when it only
 * changes how something plays. Ground that glows, freezes or moves under
 * Link, wind, falling weight or rising sparks around him, a glow on him or
 * on an enemy, the path he leaves behind, a cross over a button that does
 * nothing.
 *
 * A pack asks for its signs from its update, every frame (Pack_Sign,
 * Pack_SignAir, Pack_SignButtons): they are gathered here and drawn together,
 * the ones in the world after Link (with the particles), the buttons' after
 * the game's HUD. No sign asked for, nothing drawn, so there is nothing to
 * end or to put back.
 *
 * Nothing moves by itself: where each streak or spark is follows from the
 * frame count (gChaosState.ticks) and its number, so no memory is kept for
 * them. Only the path keeps where Link was over the last frames.
 *
 * Notes: docs/custom/chaos-art.md.
 */
#include "chaos_lib.h"
#define MESH_WORLD 1
#include "chaos_mesh.inc"

#define MAX_SIGNS       12
#define UNIT            10.f            /* A mesh's units in one of the world's */
#define TILE            1024            /* A texture's width, in a vertex's texture units */
#define CELL            36.f            /* The ground's texture, in the world */
#define SIDES           12              /* Of a round sign */
#define AROUND          8               /* Directions the ground's height is known in... */
#define REACH           70.f            /* ...as far as this from Link */
#define LIFT            1.6f            /* Above the ground, not to be lost in it */
#define PATH_STEPS      14
#define AIR_WIDTH       75.f            /* What flies around Link: half as wide as this... */
#define AIR_HEIGHT      110.f           /* ...and this high */
#define SNOW_WIDTH      300.f           /* The same for snow: all the camera sees near him */
#define SNOW_HEIGHT     300.f

typedef struct
{
    u8      kind;
    u8      count;
    u8      onLink;
    s16     yaw;
    f32     size;
    Vec3f   vec;            /* On another actor: where. In the air: how fast */
    u32     dark;
    u32     light;
}
Sign;

static struct
{
    Sign    list[MAX_SIGNS];
    u8      count;
    u8      pathCount;
    u8      pathNext;
    u16     buttons;        /* Crossed out */
    Vec3f   path[PATH_STEPS];
    f32     ground[AROUND]; /* The ground's height around Link, from where he stands */
    s8      stick[2][2];    /* The stick as held, and as the effects left it */
    f32     stickX;         /* The same, smoothed for the picture */
    f32     stickY;
}
sSigns;

/*
 * What the packs call
 */
static Sign* Signs_New(int kind)
{
    Sign* s;

    if (sSigns.count >= MAX_SIGNS)
        return NULL;
    s = &sSigns.list[sSigns.count++];
    memset(s, 0, sizeof(*s));
    s->kind = kind;
    return s;
}

void Pack_SignAt(const Vec3f* pos, int kind, f32 size, s16 yaw, u32 dark, u32 light)
{
    Sign* s;

    s = Signs_New(kind);
    if (!s)
        return;
    s->onLink = (pos == NULL);
    if (pos)
        s->vec = *pos;
    s->size = size;
    s->yaw = yaw;
    s->dark = dark;
    s->light = light;
}

void Pack_Sign(const Actor* on, int kind, f32 size, s16 yaw, u32 dark, u32 light)
{
    Pack_SignAt(on ? &on->world.pos : NULL, kind, size, yaw, dark, light);
}

void Pack_SignAir(int picture, int count, f32 vx, f32 vy, f32 vz, u32 rgba)
{
    Sign* s;

    s = Signs_New(SIGN_AIR + picture);
    if (!s)
        return;
    s->onLink = 1;
    s->count = count;
    s->vec.x = vx;
    s->vec.y = vy;
    s->vec.z = vz;
    s->light = rgba;
}

void Pack_SignButtons(u16 buttons)
{
    sSigns.buttons |= buttons;
}

/* The enemies near Link, a few of them, each as big as it is */
static void Signs_Enemies(PlayState* play, int kind, u32 dark, u32 light)
{
    f32 size;
    int n;

    n = 0;
    for (Actor* a = Pack_Enemies(play); a && n < 6; a = a->next)
    {
        if (!Pack_LiveEnemy(a) || !a->draw || a->xzDistToPlayer > 700.f)
            continue;
        size = (a->focus.pos.y - a->world.pos.y) * 1.3f;
        if (size < 34.f)
            size = 34.f;
        if (size > 110.f)
            size = 110.f;
        Pack_Sign(a, kind, size, n * 0x2700, dark, light);
        n++;
    }
}

void Pack_SignTable(PlayState* play, const SignRow* rows, int count)
{
    const SignRow* r;

    if (!gChaosState.ctrl)
        return;
    for (int i = 0; i < count; ++i)
    {
        r = &rows[i];
        if (!Pack_Running(r->effect))
            continue;
        if (r->kind == SIGN_BUTTONS)
            Pack_SignButtons(r->dark);
        else if (r->kind & SIGN_ENEMIES)
            Signs_Enemies(play, r->kind & ~SIGN_ENEMIES, r->dark, r->light);
        else if (r->kind >= SIGN_AIR)
            Pack_SignAir(r->kind - SIGN_AIR, r->size, r->vel[0] * 0.125f, r->vel[1] * 0.125f, r->vel[2] * 0.125f, r->light);
        else
            Pack_Sign(NULL, r->kind, r->size, 0, r->dark, r->light);
    }
}

/*
 * Every frame (packlib.c): before the packs' update, then after it
 */
void Signs_Begin(PlayState* play, Player* link)
{
    const Input* input;

    sSigns.count = 0;
    sSigns.buttons = 0;
    if (!gChaosState.ctrl)
        return;
    input = &play->state.input[0];
    sSigns.stick[0][0] = input->rel.stick_x;
    sSigns.stick[0][1] = input->rel.stick_y;

    /* His path: none of it left after he was moved far at once */
    if (sSigns.pathCount && Math_Vec3f_DistXYZ(&sSigns.path[(sSigns.pathNext + PATH_STEPS - 1) % PATH_STEPS], &link->actor.world.pos) > 120.f)
        sSigns.pathCount = 0;
    sSigns.path[sSigns.pathNext] = link->actor.world.pos;
    sSigns.pathNext = (sSigns.pathNext + 1) % PATH_STEPS;
    if (sSigns.pathCount < PATH_STEPS)
        sSigns.pathCount++;
}

void Signs_End(PlayState* play)
{
    const Input* input;

    input = &play->state.input[0];
    sSigns.stick[1][0] = input->rel.stick_x;
    sSigns.stick[1][1] = input->rel.stick_y;
    sSigns.stickX += (sSigns.stick[1][0] - sSigns.stickX) * 0.5f;
    sSigns.stickY += (sSigns.stick[1][1] - sSigns.stickY) * 0.5f;
}

void Signs_NewScene(void)
{
    sSigns.count = 0;
    sSigns.buttons = 0;
    sSigns.pathCount = 0;
}

int Signs_Busy(void)
{
    return sSigns.count != 0;
}

/*
 * In the world
 */
/* The same number between 0 and 1 for the same i, every time */
static f32 Signs_Hash(u32 i)
{
    i = (i ^ 61) ^ (i >> 16);
    i *= 9;
    i ^= i >> 4;
    i *= 0x27d4eb2d;
    i ^= i >> 15;
    return (i & 0xffff) * (1.f / 65536.f);
}

static f32 Signs_Wrap(f32 v, f32 size)
{
    v -= (s32)(v / size) * size;
    return (v < 0.f) ? v + size : v;
}

/* The ground around Link, in eight directions: a hole or a wall there is taken as flat */
static void Signs_Ground(PlayState* play, Player* link)
{
    Vec3f p;
    f32 floor;

    for (int i = 0; i < AROUND; ++i)
    {
        p.x = link->actor.world.pos.x + REACH * Math_SinS(i << 13);
        p.y = link->actor.world.pos.y + 45.f;
        p.z = link->actor.world.pos.z + REACH * Math_CosS(i << 13);
        floor = Pack_Floor(play, &p) - link->actor.world.pos.y;
        sSigns.ground[i] = (floor > 44.f || floor < -60.f) ? 0.f : floor;
    }
}

/* Its height at a point around Link: between two of those directions, as far as it is */
static f32 Signs_Height(const Sign* s, s16 yaw, f32 dist)
{
    f32 a;
    f32 b;
    int i;

    if (!s->onLink)
        return LIFT;
    i = (u16)yaw >> 13;
    a = sSigns.ground[i];
    b = sSigns.ground[(i + 1) % AROUND];
    a += (b - a) * ((u16)yaw & 0x1fff) * (1.f / 0x2000);
    return a * dist / REACH + LIFT;
}

/* A repeating texture between two colors; `lit`: its light added to what is
 * behind it, its dark parts clear */
static Gfx* Signs_Texture(PlayState* play, Gfx* dl, int kind, u32 dark, u32 light, int lit)
{
    const u8* tex;
    u8 c[6];
    s32 k;

    tex = Art_Texture(kind);
    if (!tex)
        return NULL;
    gDPPipeSync(dl++);
    gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_I, 32, 32, 0,
        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    for (int i = 0; i < 3; ++i)
    {
        /* What lies on the ground is as dark as the place is; light isn't */
        k = 256;
        if (!lit)
        {
            k = 90 + play->envCtx.lightSettings.ambientColor[i] + play->envCtx.lightSettings.light1Color[i];
            if (k > 256)
                k = 256;
        }
        c[i] = (u8)(((light >> (24 - 8 * i)) & 0xff) * k >> 8);
        c[3 + i] = (u8)(((dark >> (24 - 8 * i)) & 0xff) * k >> 8);
    }
    gDPSetPrimColor(dl++, 0, 0, c[0], c[1], c[2], 255);
    gDPSetEnvColor(dl++, c[3], c[4], c[5], 255);
    if (lit)
    {
        gDPSetCombineLERP(dl++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
    }
    else
    {
        gDPSetCombineLERP(dl++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    }
    return dl;
}

/* A color of its own for each vertex */
static Gfx* Signs_Plain(Gfx* dl, int lit)
{
    gDPPipeSync(dl++);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetCombineLERP(dl++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    if (lit)
    {
        gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
    }
    else
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    }
    return dl;
}

static void Signs_At(GraphicsContext* gfx, Gfx** dl, const Vec3f* pos)
{
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_Scale(1.f / UNIT, 1.f / UNIT, 1.f / UNIT, MTXMODE_APPLY);
    gSPMatrix((*dl)++, Matrix_Finalize(gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
}

/*
 * Round, on the ground (a pool, a whirlpool, a wave going out) or standing on
 * it (a glow): rings of vertices from the middle out, or from the ground up
 */
static Gfx* Signs_Round(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    static const f32 kPool[4] = { 0.02f, 0.45f, 0.8f, 1.f };
    static const u8 kPoolAlpha[4] = { 255, 255, 190, 0 };
    static const u8 kGlowAlpha[4] = { 0, 235, 130, 0 };
    static const u8 kWaveAlpha[4] = { 0, 60, 255, 0 };
    const u8* alphas;
    Vtx* v;
    Vtx* w;
    f32 a;
    f32 r;
    f32 y;
    f32 t;
    f32 out;
    f32 baseX;
    f32 baseZ;
    f32 x;
    f32 z;
    s16 yaw;
    u32 ticks;

    ticks = gChaosState.ticks;
    a = (s->light & 0xff) * (1.f / 255.f);
    out = 0.f;
    if (s->kind == SIGN_WAVE)
    {
        /* One after the other, fading as they grow */
        out = Signs_Wrap(ticks * 0.055f + (u16)s->yaw * (1.f / 65536.f), 1.f);
        if (s->size < 0.f)
            a *= 4.f * out * (1.f - out);
        else
            a *= 1.f - out;
    }
    if (s->kind == SIGN_WAVE)
        dl = Signs_Plain(dl, 1);
    else
        dl = Signs_Texture(play, dl, s->kind == SIGN_GLOW ? ART_STREAM : s->kind == SIGN_LIQUID ? ART_LIQUID : ART_CELLS, s->dark, s->light, s->kind == SIGN_GLOW);
    if (!dl)
        return NULL;
    alphas = (s->kind == SIGN_GLOW) ? kGlowAlpha : (s->kind == SIGN_WAVE) ? kWaveAlpha : kPoolAlpha;
    v = GRAPH_ALLOC(play->state.gfxCtx, 2 * (SIDES / 2 + 1) * 4 * sizeof(Vtx));
    if (!v)
        return NULL;
    /* The ground's texture stays where it is as he walks over it */
    baseX = Signs_Wrap(pos->x, CELL);
    baseZ = Signs_Wrap(pos->z, CELL);
    w = v;
    for (int half = 0; half < 2; ++half)
    {
        for (int i = 0; i <= SIDES / 2; ++i)
        {
            yaw = (s16)((half * SIDES / 2 + i) * 0x10000 / SIDES);
            for (int j = 0; j < 4; ++j, ++w)
            {
                switch (s->kind)
                {
                case SIGN_GLOW:
                    t = j * (1.f / 3.f);
                    r = s->size * (0.34f + 0.16f * Math_SinS((s16)(t * 0x7000)));
                    y = s->size * 1.25f * t;
                    break;
                case SIGN_WAVE:
                    r = ((s->size < 0.f) ? -s->size * (1.f - out) : s->size * out) - (3 - j) * 6.f;
                    if (r < 0.f)
                        r = 0.f;
                    y = Signs_Height(s, yaw, r);
                    break;
                default:
                    r = s->size * kPool[j];
                    if (j == 3)
                        r *= 1.f + 0.07f * Math_SinS((s16)(yaw * 3 + ticks * 0x300));
                    y = Signs_Height(s, yaw, r);
                    break;
                }
                x = r * Math_SinS(yaw);
                z = r * Math_CosS(yaw);
                Mesh_Vtx(w, x * UNIT, y * UNIT, z * UNIT, s->kind == SIGN_WAVE ? s->light >> 8 : 0xffffff, alphas[j] * a);
                if (s->kind == SIGN_GLOW)
                {
                    w->v.tc[0] = (s16)((half * SIDES / 2 + i) * 3 * TILE / SIDES);
                    w->v.tc[1] = (s16)(j * TILE / 3 + (ticks * 90) % TILE);
                }
                else if (s->kind == SIGN_WHIRL)
                {
                    /* Turning, and more the closer to the middle */
                    w->v.tc[0] = (s16)((half * SIDES / 2 + i) * 3 * TILE / SIDES + j * 420 - (ticks * 40) % TILE);
                    w->v.tc[1] = (s16)(j * 500 + (ticks * 60) % TILE);
                }
                else
                {
                    t = TILE / CELL;
                    w->v.tc[0] = (s16)((baseX + x) * t);
                    w->v.tc[1] = (s16)((baseZ + z) * t);
                    if (s->kind == SIGN_LIQUID)
                    {
                        w->v.tc[0] += (s16)(Math_SinS(ticks * 0x180 + yaw) * 60.f);
                        w->v.tc[1] += (s16)((ticks * 6) % TILE);
                    }
                    else if (s->kind == SIGN_POOL)
                        w->v.tc[0] += (s16)(Math_SinS(ticks * 0x100 + (yaw >> 1)) * 90.f);
                }
            }
        }
    }
    Signs_At(play->state.gfxCtx, &dl, pos);
    dl = Mesh_Quads(dl, v, SIDES / 2 + 1, 4);
    dl = Mesh_Quads(dl, v + (SIDES / 2 + 1) * 4, SIDES / 2 + 1, 4);
    return dl;
}

/* A hand's shadow on the ground: a palm fading at its edge, five fingers
 * that bend inward as it closes */
static Gfx* Signs_Hand(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    /* Where each finger leaves the palm, how long it is, how thick */
    static const struct { s16 yaw; u8 len; u8 wide; } kFingers[5] = {
        { 0x3a00, 62, 15 }, { 0x1300, 98, 11 }, { 0x0600, 112, 12 }, { -0x0700, 104, 11 }, { -0x1500, 80, 10 },
    };
    static const u8 kPalmAlpha[3] = { 255, 235, 0 };
    static const u8 kWide[4] = { 100, 92, 84, 10 };
    static const f32 kPalm[3] = { 0.02f, 0.72f, 1.f };
    Vtx* v;
    Vtx* w;
    f32 a;
    f32 r;
    f32 x;
    f32 z;
    f32 dx;
    f32 dz;
    f32 closed;
    f32 step;
    f32 half;
    s16 yaw;
    s16 dir;
    s16 to;

    v = GRAPH_ALLOC(play->state.gfxCtx, (2 * (SIDES / 2 + 1) * 3 + 5 * 4 * 3) * sizeof(Vtx));
    if (!v)
        return NULL;
    dl = Signs_Plain(dl, 0);
    Signs_At(play->state.gfxCtx, &dl, pos);
    a = s->light & 0xff;
    closed = (s->dark & 0xff) * (1.f / 255.f);
    w = v;
    for (int half2 = 0; half2 < 2; ++half2)
    {
        for (int i = 0; i <= SIDES / 2; ++i)
        {
            yaw = (s16)((half2 * SIDES / 2 + i) * 0x10000 / SIDES);
            for (int j = 0; j < 3; ++j, ++w)
            {
                r = s->size * 0.5f * kPalm[j];
                Mesh_Vtx(w, r * Math_SinS(yaw) * UNIT, Signs_Height(s, yaw, r) * UNIT, r * Math_CosS(yaw) * UNIT, s->light >> 8, kPalmAlpha[j] * a * (1.f / 255.f));
            }
        }
        dl = Mesh_Quads(dl, w - (SIDES / 2 + 1) * 3, SIDES / 2 + 1, 3);
    }
    for (int i = 0; i < ARRAY_COUNT(kFingers); ++i)
    {
        yaw = s->yaw + kFingers[i].yaw;
        x = s->size * 0.34f * Math_SinS(yaw);
        z = s->size * 0.34f * Math_CosS(yaw);
        dir = yaw;
        /* Each joint bends toward the palm's middle line, and shows shorter */
        to = (kFingers[i].yaw > 0) ? -0x1a00 : 0x1a00;
        step = s->size * kFingers[i].len * 0.01f * (1.f - 0.35f * closed) * (1.f / 3.f);
        for (int j = 0; j < 4; ++j)
        {
            dx = Math_SinS(dir);
            dz = Math_CosS(dir);
            half = s->size * kFingers[i].wide * kWide[j] * 0.0001f;
            for (int k = -1; k <= 1; ++k, ++w)
            {
                f32 px = x + k * half * dz;
                f32 pz = z - k * half * dx;

                Mesh_Vtx(w, px * UNIT, Signs_Height(s, Math_Atan2S(pz, px), sqrtf(px * px + pz * pz)) * UNIT, pz * UNIT, s->light >> 8, k ? 0.f : a);
            }
            x += dx * step;
            z += dz * step;
            dir += (s16)(to * closed);
        }
        dl = Mesh_Quads(dl, w - 12, 4, 3);
    }
    return dl;
}

/* A picture in each vertex's color. `badge`: it has a light and shade of its own and is in this color, the vertices only
 * have how clear it is */
static Gfx* Signs_Picture(Gfx* dl, int kind, u32 badge, int lit)
{
    const u8* tex;

    gDPPipeSync(dl++);
    gDPSetTextureFilter(dl++, G_TF_BILERP);
    if (badge)
    {
        gSPTexture(dl++, BADGE_SCALE, BADGE_SCALE, 0, G_TX_RENDERTILE, G_ON);
        dl = Art_BadgeTiles(dl, kind - ART_TEXTURES);
        if (!dl)
            return NULL;
        gDPSetPrimColor(dl++, 0, 0, badge >> 24, badge >> 16, badge >> 8, 0xff);
        gDPSetCombineLERP(dl++, TEXEL0, 0, PRIMITIVE, TEXEL1, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    else
    {
        tex = Art_Texture(kind);
        if (!tex)
            return NULL;
        gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
        gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_I, 32, 32, 0,
            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        gDPSetCombineLERP(dl++, 0, 0, 0, SHADE, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    if (lit)
    {
        gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
    }
    else
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    }
    return dl;
}

/* A flat piece of a picture: its middle, half its width and half its height,
 * and the colors of its lower and upper sides */
static void Signs_Quad(Vtx* w, const Vec3f* p, const Vec3f* right, const Vec3f* up, u32 low, f32 lowAlpha, u32 top, f32 alpha)
{
    f32 x;
    f32 y;

    for (int i = 0; i < 4; ++i, ++w)
    {
        x = (i == 1 || i == 2) ? UNIT : -UNIT;
        y = (i >= 2) ? UNIT : -UNIT;
        Mesh_Vtx(w, p->x * UNIT + right->x * x + up->x * y, p->y * UNIT + right->y * x + up->y * y, p->z * UNIT + right->z * x + up->z * y,
            (i >= 2) ? top : low, (i >= 2) ? alpha : lowAlpha);
        w->v.tc[0] = (i == 1 || i == 2) ? TILE : 0;
        w->v.tc[1] = (i >= 2) ? 0 : TILE;
    }
}

/* `n` of them */
static Gfx* Signs_Quads(Gfx* dl, const Vtx* v, int n)
{
    gSPVertex(dl++, v, n * 4, 0);
    for (int i = 0; i < n * 4; i += 4)
        gSP2Triangles(dl++, i, i + 1, i + 2, 0, i, i + 2, i + 3, 0);
    return dl;
}

/* The picture's right and up, facing the camera, turned and as big as wanted */
static void Signs_Facing(PlayState* play, Vec3f* right, Vec3f* up, s16 turn, f32 width, f32 height)
{
    const MtxF* view;
    f32 sn;
    f32 cs;

    view = &play->billboardMtxF;
    sn = Math_SinS(turn);
    cs = Math_CosS(turn);
    right->x = (view->xx * cs + view->xy * sn) * width;
    right->y = (view->yx * cs + view->yy * sn) * width;
    right->z = (view->zx * cs + view->zy * sn) * width;
    up->x = (view->xy * cs - view->xx * sn) * height;
    up->y = (view->yy * cs - view->yx * sn) * height;
    up->z = (view->zy * cs - view->zx * sn) * height;
}

/* A ball of light: its glow, wide, and its bright heart, both facing the camera */
static Gfx* Signs_Light(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    static const Vec3f kMiddle = { 0.f, 0.f, 0.f };
    Vec3f right;
    Vec3f up;
    Vtx* v;
    f32 r;

    v = GRAPH_ALLOC(play->state.gfxCtx, 2 * 4 * sizeof(Vtx));
    dl = v ? Signs_Picture(dl, ART_GLOW, 0, 1) : NULL;
    if (!dl)
        return NULL;
    Signs_At(play->state.gfxCtx, &dl, pos);
    r = s->size * (1.f + 0.08f * Math_SinS((s16)(gChaosState.ticks * 0x900)));
    Signs_Facing(play, &right, &up, 0, r, r);
    Signs_Quad(v, &kMiddle, &right, &up, s->dark >> 8, s->dark & 0xff, s->dark >> 8, s->dark & 0xff);
    r = s->size * 0.45f;
    Signs_Facing(play, &right, &up, 0, r, r);
    Signs_Quad(v + 4, &kMiddle, &right, &up, s->light >> 8, s->light & 0xff, s->light >> 8, s->light & 0xff);
    return Signs_Quads(dl, v, 2);
}

/* Arrows that move over the ground, one way */
static Gfx* Signs_Arrows(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    Vtx* v;
    Vtx* w;
    f32 sn;
    f32 cs;
    f32 along;
    f32 x;
    f32 z;
    f32 dist;
    f32 side;
    s16 yaw;

    v = GRAPH_ALLOC(play->state.gfxCtx, 2 * 5 * 6 * sizeof(Vtx));
    if (!v)
        return NULL;
    dl = Signs_Plain(dl, 0);
    sn = Math_SinS(s->yaw);
    cs = Math_CosS(s->yaw);
    w = v;
    Signs_At(play->state.gfxCtx, &dl, pos);
    for (int i = 0; i < 5; ++i)
    {
        along = Signs_Wrap(gChaosState.ticks * 2.5f + i * (2.f * s->size / 5.f), 2.f * s->size) - s->size;
        /* Its dark rim, then itself, its front the lighter side */
        for (int in = 0; in < 2; ++in)
        {
            for (int c = -1; c <= 1; ++c)
            {
                for (int k = 0; k < 2; ++k, ++w)
                {
                    side = c * (s->size * 0.32f + (in ? 0.f : 3.f));
                    dist = along + (c ? -14.f : 0.f) - k * 9.f;
                    if (!in)
                        dist += k ? -3.f : 3.f;
                    x = dist * sn + side * cs;
                    z = dist * cs - side * sn;
                    yaw = Math_Atan2S(z, x);
                    Mesh_Vtx(w, x * UNIT, Signs_Height(s, yaw, sqrtf(x * x + z * z)) * UNIT, z * UNIT,
                        in ? (k ? s->dark : s->light) >> 8 : Art_Shade(s->dark | 0xff, -0.72f) >> 8,
                        (s->light & 0xff) * (in ? 1.f : 0.7f) * (1.f - along * along / (s->size * s->size)));
                }
            }
        }
        gSPVertex(dl++, w - 12, 12, 0);
        for (int in = 0; in < 12; in += 6)
        {
            gSP2Triangles(dl++, in, in + 1, in + 3, 0, in, in + 3, in + 2, 0);
            gSP2Triangles(dl++, in + 2, in + 3, in + 5, 0, in + 2, in + 5, in + 4, 0);
        }
    }
    return dl;
}

/* Where Link just was: a strip on the ground, or streaks through the air behind him */
static Gfx* Signs_Path(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    static const u8 kHeight[3] = { 12, 26, 40 };
    const Vec3f* p;
    Vtx* v;
    Vtx* w;
    Vec3f d;
    f32 age;
    f32 half;
    f32 len;
    int n;
    int strips;
    int i;

    n = sSigns.pathCount;
    if (n < 3)
        return NULL;
    strips = (s->kind == SIGN_STREAKS) ? ARRAY_COUNT(kHeight) : 1;
    v = GRAPH_ALLOC(play->state.gfxCtx, strips * n * 2 * sizeof(Vtx));
    if (!v)
        return NULL;
    if (s->kind == SIGN_STREAKS)
        dl = Signs_Plain(dl, 1);
    else
        dl = Signs_Texture(play, dl, ART_CELLS, s->dark, s->light, 0);
    if (!dl)
        return NULL;
    Signs_At(play->state.gfxCtx, &dl, pos);
    w = v;
    for (int k = 0; k < strips; ++k)
    {
        for (i = 0; i < n; ++i, w += 2)
        {
            /* The oldest first */
            p = &sSigns.path[(sSigns.pathNext + PATH_STEPS - n + i) % PATH_STEPS];
            age = (f32)i / (n - 1);
            d.x = p->x - pos->x;
            d.y = p->y - pos->y;
            d.z = p->z - pos->z;
            if (s->kind == SIGN_STREAKS)
            {
                half = (1.2f + 2.4f * age) * (k == 1 ? 1.3f : 1.f);
                d.y += kHeight[k] * s->size;
                Mesh_Vtx(w, d.x * UNIT, (d.y - half) * UNIT, d.z * UNIT, s->dark >> 8, (s->light & 0xff) * age * age);
                Mesh_Vtx(w + 1, d.x * UNIT, (d.y + half) * UNIT, d.z * UNIT, s->light >> 8, (s->light & 0xff) * age * age);
            }
            else
            {
                const Vec3f* q = &sSigns.path[(sSigns.pathNext + PATH_STEPS - n + (i ? i - 1 : 1)) % PATH_STEPS];
                f32 dx = (p->x - q->x) * (i ? 1.f : -1.f);
                f32 dz = (p->z - q->z) * (i ? 1.f : -1.f);

                len = sqrtf(dx * dx + dz * dz);
                half = (len > 0.05f) ? s->size * (0.8f + 0.2f * Signs_Hash((u32)(p->x * 3.f + p->z))) / len : 0.f;
                Mesh_Vtx(w, (d.x + dz * half) * UNIT, (d.y + LIFT) * UNIT, (d.z - dx * half) * UNIT, 0xffffff, (s->light & 0xff) * age);
                Mesh_Vtx(w + 1, (d.x - dz * half) * UNIT, (d.y + LIFT) * UNIT, (d.z + dx * half) * UNIT, 0xffffff, (s->light & 0xff) * age);
                w[0].v.tc[0] = 0;
                w[1].v.tc[0] = TILE / 2;
                w[0].v.tc[1] = w[1].v.tc[1] = (s16)(i * 220);
            }
        }
        dl = Mesh_Quads(dl, w - n * 2, n, 2);
    }
    return dl;
}

/*
 * In the air around Link: streaks of wind or rain, leaves, sparks, bubbles,
 * hearts... all going the same way, coming back on the other side
 */
#define AIR_LOAD        8               /* Four vertices each, 32 in a load */

static Gfx* Signs_Air(PlayState* play, Gfx* dl, const Sign* s, const Vec3f* pos)
{
    Vtx* v;
    Vec3f p;
    Vec3f eye;
    Vec3f right;
    Vec3f up;
    f32 fast;
    f32 k;
    f32 a;
    f32 e;
    f32 size;
    f32 wide;
    f32 high;
    f32 near;
    f32 narrow;
    u32 low;
    u32 top;
    s16 turn;
    int kind;
    int n;

    kind = s->kind - SIGN_AIR;
    wide = AIR_WIDTH;
    high = AIR_HEIGHT;
    near = 1.f / 45.f;
    size = (kind == ART_SMOKE) ? 11.f : (kind >= ART_TEXTURES) ? 4.2f : 5.f;
    switch (kind)
    {
    case AIR_SNOW:
        wide = SNOW_WIDTH;
        high = SNOW_HEIGHT;
        near = 1.f / 25.f;
        size = 4.5f;
        break;
    case AIR_LEAF:
        size = 5.f;
        break;
    case AIR_FEATHER:
        size = 6.5f;
        break;
    case AIR_FLAKE:
        size = 2.8f;
        break;
    }
    v = GRAPH_ALLOC(play->state.gfxCtx, s->count * 4 * sizeof(Vtx));
    if (!v)
        return NULL;
    if (kind == AIR_STREAK)
        dl = Signs_Plain(dl, 1);
    else
        dl = Signs_Picture(dl, kind == AIR_SNOW ? ART_GLOW : kind >= AIR_LEAF ? ART_LEAF : kind, (kind >= ART_TEXTURES && kind < AIR_STREAK) ? s->light : 0,
            kind == ART_SPARK || kind == ART_FLAME || kind == ART_GLOW);
    if (!dl)
        return NULL;
    Signs_At(play->state.gfxCtx, &dl, pos);

    fast = sqrtf(s->vec.x * s->vec.x + s->vec.y * s->vec.y + s->vec.z * s->vec.z);
    n = 0;
    for (int i = 0; i < s->count; ++i)
    {
        /* A place of its own in the box around him, moving, in the world: he can walk past it */
        k = (0.75f + 0.5f * Signs_Hash(i * 7 + 3)) * gChaosState.ticks;
        p.x = Signs_Wrap(Signs_Hash(i * 7) * 2.f * wide + s->vec.x * k - pos->x, 2.f * wide) - wide;
        p.y = Signs_Wrap(Signs_Hash(i * 7 + 1) * high + s->vec.y * k - pos->y, high);
        p.z = Signs_Wrap(Signs_Hash(i * 7 + 2) * 2.f * wide + s->vec.z * k - pos->z, 2.f * wide) - wide;
        eye.x = play->view.eye.x - pos->x - p.x;
        eye.y = play->view.eye.y - pos->y - p.y;
        eye.z = play->view.eye.z - pos->z - p.z;
        /* Fading in and out at the box's sides, its bottom and its top, and in
         * front of the camera, where it would fill the screen */
        a = (1.f - sqrtf(p.x * p.x + p.z * p.z) / wide) * 2.5f;
        k = (p.y < high * 0.5f ? p.y : high - p.y) * (4.f / high);
        e = sqrtf(eye.x * eye.x + eye.y * eye.y + eye.z * eye.z) * near - 1.f;
        if (k < a)
            a = k;
        if (e < a)
            a = e;
        a = (a < 0.f) ? 0.f : (a > 1.f) ? 1.f : a;
        a *= s->light & 0xff;

        low = s->light >> 8;
        top = low;
        if (kind == AIR_STREAK)
        {
            /* Along its way, thin, its front bright and its tail clear */
            k = (fast > 0.1f) ? (5.f + 1.1f * fast) / fast : 0.f;
            up.x = s->vec.x * k;
            up.y = s->vec.y * k;
            up.z = s->vec.z * k;
            right.x = s->vec.y * eye.z - s->vec.z * eye.y;
            right.y = s->vec.z * eye.x - s->vec.x * eye.z;
            right.z = s->vec.x * eye.y - s->vec.y * eye.x;
            e = sqrtf(right.x * right.x + right.y * right.y + right.z * right.z);
            e = (e > 0.01f) ? 0.9f / e : 0.f;
            right.x *= e;
            right.y *= e;
            right.z *= e;
        }
        else
        {
            /* Facing the camera, turning as it goes */
            turn = (s16)(Signs_Hash(i * 7 + 4) * 65536.f);
            k = size * (0.7f + 0.6f * Signs_Hash(i * 7 + 5));
            narrow = 1.f;
            if (kind == AIR_SNOW)
            {
                p.x += Math_SinS((s16)(turn + gChaosState.ticks * 0x240)) * 9.f;
                p.z += Math_CosS((s16)(turn + gChaosState.ticks * 0x1c0)) * 9.f;
                turn = 0;
            }
            else if (kind >= AIR_LEAF)
            {
                /* It tumbles: its narrow side, then its back, darker, the lower half in the shade */
                turn += (s16)(gChaosState.ticks * (0x380 + (i & 7) * 0xa0));
                narrow = Math_SinS((s16)(turn * 2 + i * 0x2300));
                low = Art_Shade(s->light, narrow < 0.f ? -0.5f : -0.3f) >> 8;
                if (narrow < 0.f)
                {
                    top = Art_Shade(s->light, -0.25f) >> 8;
                    narrow = -narrow;
                }
                narrow = 0.3f + 0.7f * narrow;
                if (kind == AIR_FEATHER)
                    narrow *= 0.55f;
            }
            else if (kind >= ART_TEXTURES || kind == ART_NOTE || kind == ART_FLAME || kind == ART_BUBBLE)
                turn = (s16)(Math_SinS((s16)(turn + gChaosState.ticks * 0x500)) * 0x700);
            Signs_Facing(play, &right, &up, turn, k * narrow, k);
        }
        Signs_Quad(v, &p, &right, &up, low, kind == AIR_STREAK ? 0.f : a, top, a);
        v += 4;
        if (++n == AIR_LOAD || i == s->count - 1)
        {
            dl = Signs_Quads(dl, v - n * 4, n);
            n = 0;
        }
    }
    return dl;
}

/* Stones that float up around him, as lit as the ground they come from */
static void Signs_Stones(PlayState* play, const Sign* s, const Vec3f* pos)
{
    Vec3f p;
    MtxF f;
    f32 h;
    f32 r;
    f32 size;
    s16 yaw;

    K3_Begin(play, 0);
    for (int i = 0; i < 7; ++i)
    {
        h = Signs_Wrap(Signs_Hash(i * 5) + gChaosState.ticks * (0.006f + 0.004f * Signs_Hash(i * 5 + 1)), 1.f);
        yaw = (s16)(Signs_Hash(i * 5 + 2) * 65536.f + h * 0x3000);
        r = s->size * (0.4f + 0.6f * Signs_Hash(i * 5 + 3));
        /* Growing out of the ground, and gone at the top */
        size = (h < 0.15f) ? h / 0.15f : (h > 0.8f) ? (1.f - h) / 0.2f : 1.f;
        size *= 3.f + 4.f * Signs_Hash(i * 5 + 4);
        p.x = pos->x + r * Math_SinS(yaw);
        p.y = pos->y + h * 85.f;
        p.z = pos->z + r * Math_CosS(yaw);
        K3_Frame(&f, &p, (s16)(gChaosState.ticks * 0x180 + i * 0x2100), (s16)(gChaosState.ticks * 0x240 + i * 0x3700), 0, 1.f);
        K3_Part(K3_BALL, &f, 0.f, 0.f, 0.f, size, size * 0.7f, size * 0.85f, (i & 1) ? s->dark : s->light);
    }
}

void Signs_DrawWorld(PlayState* play)
{
    Player* link;
    const Sign* s;
    const Vec3f* pos;
    Gfx* dl;
    Gfx* next;
    int ground;

    if (!sSigns.count)
        return;
    link = GET_PLAYER(play);
    ground = 0;
    for (int i = 0; i < sSigns.count; ++i)
    {
        s = &sSigns.list[i];
        if (s->kind == SIGN_STONES)
            Signs_Stones(play, s, &link->actor.world.pos);
        if (s->onLink && s->kind <= SIGN_HAND)
            ground = 1;
    }
    if (ground)
        Signs_Ground(play, link);

    dl = Mesh_Begin(play);
    /* Thin things, seen from both sides */
    for (int i = 0; i < sSigns.count; ++i)
    {
        s = &sSigns.list[i];
        pos = s->onLink ? &link->actor.world.pos : &s->vec;
        next = NULL;
        switch (s->kind)
        {
        case SIGN_STONES:
            break;
        case SIGN_ARROWS:
            next = Signs_Arrows(play, dl, s, pos);
            break;
        case SIGN_HAND:
            next = Signs_Hand(play, dl, s, pos);
            break;
        case SIGN_LIGHT:
            next = Signs_Light(play, dl, s, pos);
            break;
        case SIGN_STRIP:
        case SIGN_STREAKS:
            next = Signs_Path(play, dl, s, pos);
            break;
        case SIGN_POOL:
        case SIGN_LIQUID:
        case SIGN_WHIRL:
        case SIGN_WAVE:
        case SIGN_GLOW:
            next = Signs_Round(play, dl, s, pos);
            break;
        default:
            next = Signs_Air(play, dl, s, pos);
            break;
        }
        /* No room for its vertices or its texture: left out of this frame */
        if (next)
            dl = next;
    }
    Mesh_End(play, dl);
}

/*
 * On the screen
 */
/* The game's buttons on its HUD, their middles */
typedef struct
{
    u16 button;
    s16 x;
    s16 y;
    s16 r;
}
SignButton;

static const SignButton kButtons[] = {
#if defined(GAME_OOT)
    { B_BUTTON, 174, 31, 13 },
    { A_BUTTON, 207, 30, 13 },
#else
    { B_BUTTON, 182, 31, 13 },
    { A_BUTTON, 211, 45, 13 },
#endif
    { L_CBUTTONS, 240, 31, 12 },
    { D_CBUTTONS, 262, 47, 12 },
    { R_CBUTTONS, 284, 31, 12 },
    { D_JPAD, 283, 83, 14 },
};

void Signs_DrawHud(PlayState* play, Gfx** dl)
{
    const SignButton* b;
    f32 k;

    if (!sSigns.buttons)
        return;
    for (int i = 0; i < ARRAY_COUNT(kButtons); ++i)
    {
        b = &kButtons[i];
        if (!(sSigns.buttons & b->button))
            continue;
        k = b->r * 0.66f;
        Art_Circle(dl, b->x, b->y, b->r, 0x00000078);
        Art_Line(dl, b->x - k, b->y - k, b->x + k, b->y + k, 3.4f, 0x500000ff);
        Art_Line(dl, b->x - k, b->y - k, b->x + k, b->y + k, 2.2f, 0xff4038ff);
        Art_Ring(dl, b->x, b->y, b->r + 0.6f, 3.4f, 0x500000ff);
        Art_Ring(dl, b->x, b->y, b->r, 2.2f, 0xff4038ff);
    }
}

/* A small stick: a faint dot where it is held, a bright one where the effects
 * put it, r its half size */
void Signs_DrawStick(Gfx** dl, f32 cx, f32 cy, f32 r)
{
    f32 k;
    f32 x;
    f32 y;

    k = (r - 2.5f) / 72.f;
    Art_Circle(dl, cx, cy, r, 0x181c28ff);
    Art_Ring(dl, cx, cy, r, 1.6f, 0xa0a8c0ff);
    Art_Circle(dl, cx + sSigns.stick[0][0] * k, cy - sSigns.stick[0][1] * k, 2.2f, 0x8088a0a0);
    x = cx + sSigns.stickX * k;
    y = cy - sSigns.stickY * k;
    Art_Line(dl, cx, cy, x, y, 1.6f, 0xffa030ff);
    Art_Circle(dl, x, y, 2.8f, 0xffe070ff);
}
