/*
 * Fork: Chaos Mode, 3D things in the world (see chaos_3d.h). Not built on
 * its own: k3.c includes it, in the Chaos module, once for every pack.
 *
 * The shapes (chaos_3d_shapes.inc, made by scripts/chaos-shapes.py) carry
 * normals and are lit by the scene's own lights, as the game's actors are:
 * K3_Begin binds the scene's ambient and directional lights and the point
 * lights near Link (torches, fire...), the way Lights_BindAll does for an
 * actor. Each shape comes twice: a detailed one (rounded edges, more sides)
 * for what is big on the screen, while the frame's budget lasts, and a
 * light one for the rest.
 */
#include "chaos_3d.h"
#include "chaos_3d_shapes.inc"
#include "chaos_unpack.h"
#include <combo/custom.h>

#define K3_LIGHTS       7       /* Directional lights the RSP takes, with the ambient */
#define K3_HI_BUDGET    2400    /* Detailed triangles in a frame */
#define K3_ROOM         0x300   /* What one more thing takes at most in the list it goes to */

/* The models (chaos_models.bin, at CHAOS_MODELS_VROM: a row for each, the
 * textures, then the models, packed) */
#define MODEL_SCALE     (1.f / 16.f)    /* Their vertices are 16 to a unit */
#define MODEL_GIVEN     0
#define MODEL_POLISHED  1
#define MODEL_SLOTS     20              /* In memory at once */
#define MODEL_LOADS     3               /* ...and read in one frame: it takes a few milliseconds each */
#define MODEL_TRY       40              /* Frames before trying again to find memory for one */
#if defined(GAME_OOT)
# define MODEL_RESERVE  0x8000
#else
# define MODEL_RESERVE  0x4000          /* As much as a pack leaves the game */
#endif

#define MODEL_TEXTURE       512     /* Bytes: 32x32, 4 bits each */
#define MODEL_TEXTURES_AT   ((K3M_MAX * sizeof(K3ModelInfo) + 0xf) & ~0xf)

typedef struct
{
    u32 offset;     /* In the file */
    u16 size;       /* In memory: its textures, its vertices, then its display list */
    u16 list;       /* Where that starts, to its end */
    s16 mid[3];
    u16 dim[3];
    u32 rgba;       /* What it mostly is: with no memory for it, a plain shape is drawn. MODEL_GIVEN, MODEL_POLISHED: the color given */
    u16 packed;     /* What it is packed from: how many bytes */
    u8  textures[6];    /* + 1 (0: none) */
}
K3ModelInfo;

typedef struct
{
    K3ModelInfo info;
    u8*         mem;    /* NULL: none was free */
    u32         used;   /* When it was last drawn (gChaosState.ticks) */
    u32         tried;
    u16         model;  /* + 1; 0: a free slot */
    u8          game;   /* Its memory is the game's */
}
K3ModelSlot;

typedef struct
{
    Ambient a;
    Light   l[K3_LIGHTS];
}
K3Lights;

static struct
{
    GraphicsContext*    gfx;
    Gfx**               dl;
    const K3Lights*     lights;     /* What K3_Begin bound */
    Vec3f               eye;
    const MtxF*         facing;     /* What turns a flat thing to the camera */
    u32                 frame;
    s16                 budget;     /* Detailed triangles left this frame */
    u8                  count;      /* Directional lights */
    u8                  skewed;     /* The last shape's lights were turned: bind them back */
    u8                  ready;
    u8                  place;      /* ChaosInfo.places when the models were read */
    u8                  loads;      /* Models read this frame */
    /* The last soft thing: where its texture stops being set, and the end of its commands. Another right after it goes on from there */
    Gfx*                softOff;
    Gfx*                softEnd;
    u8                  softHot;
    K3ModelSlot         models[MODEL_SLOTS];
}
sK3;

/* The shapes' vertices: their addresses, once */
static void K3_Init(void)
{
    u32 i;

    if (sK3.ready)
        return;
    for (i = 0; i < ARRAY_COUNT(kK3Gfx); ++i)
    {
        if ((kK3Gfx[i].words.w0 >> 24) == G_VTX)
            kK3Gfx[i].words.w1 += (u32)kK3Vtx;
    }
    osWritebackDCache(kK3Gfx, sizeof(kK3Gfx));
    sK3.ready = 1;
}

/* A point light, as seen from pos: a light from its way, fading out at its radius */
static void K3_BindPoint(Light* l, const LightPoint* p, const Vec3f* pos)
{
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;
    f32 k;

    dx = p->x - pos->x;
    dy = p->y - pos->y;
    dz = p->z - pos->z;
    dist = sqrtf(dx * dx + dy * dy + dz * dz);
    k = dist / p->radius;
    k = 1.f - k * k;
    l->l.col[0] = l->l.colc[0] = p->color[0] * k;
    l->l.col[1] = l->l.colc[1] = p->color[1] * k;
    l->l.col[2] = l->l.colc[2] = p->color[2] * k;
    k = (dist < 1.f) ? 120.f : 120.f / dist;
    l->l.dir[0] = dx * k;
    l->l.dir[1] = dy * k;
    l->l.dir[2] = dz * k;
}

/* The scene's lights, around Link */
static void K3_BindLights(PlayState* play, Gfx** pdl)
{
    LightContext* ctx;
    LightNode* node;
    LightInfo* info;
    K3Lights* k;
    Player* link;
    Vec3f pos;
    Gfx* dl;
    int n;

    ctx = &play->lightCtx;
    link = GET_PLAYER(play);
    pos = link->actor.world.pos;
    pos.y += 30.f;
    k = (K3Lights*)GRAPH_ALLOC(sK3.gfx, sizeof(K3Lights));
    n = 0;
    for (node = ctx->listHead; node && n < K3_LIGHTS; node = node->next)
    {
        info = node->info;
        if (info->type == LIGHT_DIRECTIONAL)
        {
            k->l[n].l.col[0] = k->l[n].l.colc[0] = info->params.dir.color[0];
            k->l[n].l.col[1] = k->l[n].l.colc[1] = info->params.dir.color[1];
            k->l[n].l.col[2] = k->l[n].l.colc[2] = info->params.dir.color[2];
            k->l[n].l.dir[0] = info->params.dir.x;
            k->l[n].l.dir[1] = info->params.dir.y;
            k->l[n].l.dir[2] = info->params.dir.z;
            n++;
        }
        else
        {
            f32 dx;
            f32 dy;
            f32 dz;
            f32 r;

            dx = info->params.point.x - pos.x;
            dy = info->params.point.y - pos.y;
            dz = info->params.point.z - pos.z;
            r = info->params.point.radius;
            if (dx * dx + dy * dy + dz * dz < r * r)
                K3_BindPoint(&k->l[n++], &info->params.point, &pos);
        }
    }
    if (n == 0)
    {
        /* None: one that gives nothing, as gSPSetLights0 does */
        memset(&k->l[0], 0, sizeof(Light));
        k->l[0].l.dir[1] = 120;
        n = 1;
    }
    k->a.l.col[0] = k->a.l.colc[0] = ctx->ambientColor[0];
    k->a.l.col[1] = k->a.l.colc[1] = ctx->ambientColor[1];
    k->a.l.col[2] = k->a.l.colc[2] = ctx->ambientColor[2];
    sK3.lights = k;
    sK3.count = n;
    sK3.skewed = 0;

    dl = *pdl;
    gSPNumLights(dl++, n);
    for (int i = 0; i < n; ++i)
        gSPLight(dl++, &k->l[i], i + 1);
    gSPLight(dl++, &k->a, n + 1);
    *pdl = dl;
}

static void K3_Cross(Vec3f* out, const Vec3f* a, const Vec3f* b)
{
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

/* No room for another in the list (its end comes after where it is, in a
 * DisplayListBuffer): what is too much is left out, not written past it */
static int K3_Full(void)
{
    return (u8*)sK3.dl[1] - (u8*)sK3.dl[0] < K3_ROOM;
}

/* k over its length */
static f32 K3_Over(const Vec3f* v, f32 k)
{
    f32 len;

    len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    return len > 0.0001f ? k / len : 0.f;
}

void K3_Begin(PlayState* play, int xlu)
{
    Gfx* dl;

    K3_Init();
    sK3.gfx = play->state.gfxCtx;
    sK3.softEnd = NULL;
    sK3.eye = play->view.eye;
    sK3.facing = &play->billboardMtxF;
    if (sK3.frame != play->gameplayFrames)
    {
        sK3.frame = play->gameplayFrames;
        sK3.loads = 0;
        sK3.budget = K3_HI_BUDGET;
    }
    if (xlu)
    {
        Gfx_SetupDL25_Xlu(sK3.gfx);
        sK3.dl = &sK3.gfx->polyXlu.append;
        /* The game's setup is opaque: see-through, here */
        dl = *sK3.dl;
        gDPPipeSync(dl++);
        gDPSetRenderMode(dl++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
        *sK3.dl = dl;
    }
    else
    {
        Gfx_SetupDL25_Opa(sK3.gfx);
        sK3.dl = &sK3.gfx->polyOpa.append;
    }
    dl = *sK3.dl;
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode(dl++, G_LIGHTING | G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | G_FOG);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    /* The color times the light; its alpha alone (the shade's alpha is the fog) */
    gDPSetCombineLERP(dl++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    K3_BindLights(play, &dl);
    /* What polished metal reflects slides by as the camera sees it: which way
     * is right, and down */
    {
        LookAt* l;
        Vec3f a;
        Vec3f r;
        Vec3f u;
        f32 k;

        l = (LookAt*)GRAPH_ALLOC(sK3.gfx, sizeof(LookAt));
        memset(l, 0, sizeof(LookAt));
        a.x = play->view.at.x - sK3.eye.x;
        a.y = play->view.at.y - sK3.eye.y;
        a.z = play->view.at.z - sK3.eye.z;
        K3_Cross(&r, &a, &play->view.up);
        K3_Cross(&u, &a, &r);
        k = K3_Over(&r, 127.f);
        l->l[0].l.dir[0] = r.x * k;
        l->l[0].l.dir[1] = r.y * k;
        l->l[0].l.dir[2] = r.z * k;
        k = K3_Over(&u, 127.f);
        l->l[1].l.dir[0] = u.x * k;
        l->l[1].l.dir[1] = u.y * k;
        l->l[1].l.dir[2] = u.z * k;
        l->l[1].l.col[1] = l->l[1].l.colc[1] = 0x80;
        gSPLookAt(dl++, l);
    }
    *sK3.dl = dl;
}

void K3_Glow(int on)
{
    Gfx* dl;

    dl = *sK3.dl;
    gDPPipeSync(dl++);
    if (on)
    {
        gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    else
    {
        gDPSetCombineLERP(dl++, PRIMITIVE, 0, SHADE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    *sK3.dl = dl;
}

/*
 * A shape stretched more one way than another: the RSP turns the lights
 * into its own space with the stretch, which would light a flat box's top
 * as if the light came from the side. Its lights are turned the other way
 * first (M S^-3 M^T: the shape's own frame, without the stretch), so that
 * each face is lit as it faces.
 */
static Gfx* K3_SkewLights(Gfx* dl, const MtxF* m, const f32* q)
{
    const Light* src;
    Light* l;
    f32 inv[3];
    f32 u[3];
    f32 v[3];
    f32 len;

    l = (Light*)GRAPH_ALLOC(sK3.gfx, sizeof(Light) * sK3.count);
    for (int j = 0; j < 3; ++j)
        inv[j] = 1.f / (q[j] * sqrtf(q[j]));
    for (int i = 0; i < sK3.count; ++i)
    {
        src = &sK3.lights->l[i];
        for (int j = 0; j < 3; ++j)
            u[j] = (m->mf[j][0] * src->l.dir[0] + m->mf[j][1] * src->l.dir[1] + m->mf[j][2] * src->l.dir[2]) * inv[j];
        for (int j = 0; j < 3; ++j)
            v[j] = m->mf[0][j] * u[0] + m->mf[1][j] * u[1] + m->mf[2][j] * u[2];
        len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        len = (len > 0.0001f) ? 120.f / len : 0.f;
        l[i] = *src;
        l[i].l.dir[0] = v[0] * len;
        l[i].l.dir[1] = v[1] * len;
        l[i].l.dir[2] = v[2] * len;
        gSPLight(dl++, &l[i], i + 1);
    }
    return dl;
}

/* Before what is drawn at the current matrix: its lights turned when it is
 * stretched, bound back when it is not. Its longest axis (squared) */
static f32 K3_Place(const MtxF* m)
{
    Gfx* dl;
    f32 q[3];
    f32 lo;
    f32 hi;

    dl = *sK3.dl;
    for (int j = 0; j < 3; ++j)
        q[j] = m->mf[j][0] * m->mf[j][0] + m->mf[j][1] * m->mf[j][1] + m->mf[j][2] * m->mf[j][2];
    lo = q[0];
    hi = q[0];
    for (int j = 1; j < 3; ++j)
    {
        if (q[j] < lo) lo = q[j];
        if (q[j] > hi) hi = q[j];
    }
    if (lo > 0.f && hi > lo * 1.6f)
    {
        dl = K3_SkewLights(dl, m, q);
        sK3.skewed = 1;
    }
    else if (sK3.skewed)
    {
        for (int i = 0; i < sK3.count; ++i)
            gSPLight(dl++, &sK3.lights->l[i], i + 1);
        sK3.skewed = 0;
    }
    *sK3.dl = dl;
    return hi;
}

static void K3_Shape(int shape, u32 rgba)
{
    const MtxF* m;
    Gfx* dl;
    f32 hi;
    f32 dx;
    f32 dy;
    f32 dz;
    int level;

    if (K3_Full())
        return;
    m = Matrix_GetCurrent();
    hi = K3_Place(m);
    dl = *sK3.dl;

    /* The detailed one when it is over about 40 pixels tall on the screen */
    dx = m->xw - sK3.eye.x;
    dy = m->yw - sK3.eye.y;
    dz = m->zw - sK3.eye.z;
    level = K3_LIGHT;
    if (sK3.budget >= kK3Tris[K3_DETAILED][shape] && hi * 10000.f * 27.f > dx * dx + dy * dy + dz * dz)
    {
        level = K3_DETAILED;
        sK3.budget -= kK3Tris[K3_DETAILED][shape];
    }

    gSPMatrix(dl++, Matrix_Finalize(sK3.gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    gSPDisplayList(dl++, &kK3Gfx[kK3Start[level][shape]]);
    *sK3.dl = dl;
}

/*
 * Models: read from the ROM when one is first drawn, into the fork's heap,
 * and kept while it is.
 */
/* The game's memory started over: what we had there is gone */
static void K3_ModelsPlace(void)
{
#if defined(GAME_MM)
    if (sK3.place == gChaosInfo.places)
        return;
    sK3.place = gChaosInfo.places;
    for (int i = 0; i < MODEL_SLOTS; ++i)
    {
        if (!sK3.models[i].game)
            continue;
        sK3.models[i].mem = NULL;
        sK3.models[i].model = 0;
        sK3.models[i].game = 0;
    }
#endif
}

static void K3_ModelMemory(K3ModelSlot* s)
{
#if defined(GAME_MM)
    s->mem = GameMemory_Get(s->info.size, GAME_RESERVE);
    s->game = s->mem != NULL;
    if (s->mem)
        return;
#endif
    s->mem = mallocWithReserve(s->info.size, MODEL_RESERVE);
}

static void K3_ModelMemoryFree(K3ModelSlot* s)
{
#if defined(GAME_MM)
    if (s->mem && s->game)
        ActorFree(s->mem);
    else
#endif
    if (s->mem)
        free(s->mem);
    s->mem = NULL;
    s->game = 0;
}

/* One value of every vertex: each is how far it is from the last one's, its
 * sign in the last bit. A byte, or for the wide ones 255 and two more */
static const u8* K3_ModelColumn(const u8* in, u8* at, int count, int wide, int scale)
{
    s32 value;
    s32 more;

    value = 0;
    while (count--)
    {
        more = *in++;
        if (wide && more == 0xff)
        {
            more = in[0] << 8 | in[1];
            in += 2;
        }
        value += (more >> 1) ^ -(more & 1);
        if (wide)
            *(s16*)at = value * scale;
        else
            *(s8*)at = value * scale;
        at += sizeof(Vtx);
    }
    return in;
}

/* A triangle: its first corner from the last one's, the others from it */
static u32 K3_ModelTriangle(const u8** in, u8* corner)
{
    const u8* t;
    u8 a;

    t = *in;
    *in += 3;
    a = *corner += t[0];
    return (a * 2) << 16 | (u8)(a + t[1]) * 2 << 8 | (u8)(a + t[2]) * 2;
}

/* A model's vertices and display list, from what they were packed as (write_model in scripts/chaos-models.py) */
static void K3_ModelUnpack(const K3ModelSlot* s, const u8* in, u8* vtx)
{
    static const u32 kCommands[] = { K3M_DL_COMMANDS };
    const u32* same;
    Gfx* g;
    int count;
    u32 op;
    u8 corner;

    count = (s->mem + s->info.list - vtx) / sizeof(Vtx);
    for (int i = 0; i < count; ++i)
        ((Vtx*)vtx)[i].v.cn[3] = 0xff;
    for (int i = 0; i < 3; ++i)
        in = K3_ModelColumn(in, vtx + offsetof(Vtx_t, ob) + 2 * i, count, 1, 1);
    for (int i = 0; i < 2; ++i)
        in = K3_ModelColumn(in, vtx + offsetof(Vtx_t, tc) + 2 * i, count, 1, 4);
    for (int i = 0; i < 3; ++i)
        in = K3_ModelColumn(in, vtx + offsetof(Vtx_t, cn) + i, count, 0, 2);

    g = (Gfx*)(s->mem + s->info.list);
    corner = 0;
    do
    {
        op = *in++;
        switch (op)
        {
        case K3M_DL_PRIM:
        case K3M_DL_ENV:
            g->words.w0 = (op == K3M_DL_PRIM ? G_SETPRIMCOLOR : G_SETENVCOLOR) << 24;
            g->words.w1 = in[0] << 24 | in[1] << 16 | in[2] << 8 | 0xff;
            in += 3;
            g++;
            break;
        case K3M_DL_VERTICES:
            gSPVertex(g++, vtx, in[0], in[1]);
            vtx += in[0] * sizeof(Vtx);
            in += 2;
            break;
        case K3M_DL_TRIANGLE:
            g->words.w0 = G_TRI1 << 24 | K3_ModelTriangle(&in, &corner);
            g->words.w1 = 0;
            g++;
            break;
        case K3M_DL_TWO:
            g->words.w0 = G_TRI2 << 24 | K3_ModelTriangle(&in, &corner);
            g->words.w1 = K3_ModelTriangle(&in, &corner);
            g++;
            break;
        default:
            same = kCommands;
            for (u32 i = 0; i < op; ++i)
                same += 1 + 2 * same[0];
            memcpy(g, same + 1, same[0] * sizeof(Gfx));
            if (op == K3M_DL_TEXTURE)
                g->words.w1 = (u32)s->mem + *in++ * MODEL_TEXTURE;
            g += same[0];
            break;
        }
    }
    while (op != K3M_DL_END);
}

static void K3_ModelLoad(K3ModelSlot* s)
{
    Unpack* z;
    u8* at;

    s->tried = gChaosState.ticks;
    K3_ModelMemory(s);
    if (!s->mem)
        return;
    z = Unpack_Memory(sizeof(Unpack) + s->info.packed);
    if (!z)
    {
        K3_ModelMemoryFree(s);
        return;
    }
    at = s->mem;
    for (int i = 0; i < ARRAY_COUNT(s->info.textures) && s->info.textures[i]; ++i)
    {
        comboDmaLoadFilePartial(at, CHAOS_MODELS_VROM, MODEL_TEXTURES_AT + (s->info.textures[i] - 1) * MODEL_TEXTURE, MODEL_TEXTURE);
        at += MODEL_TEXTURE;
    }
    bzero(at, s->mem + s->info.size - at);
    Unpack_Read(z, (u8*)(z + 1), CHAOS_MODELS_VROM, s->info.offset, NULL);
    K3_ModelUnpack(s, (u8*)(z + 1), at);
    Unpack_MemoryFree();
    osWritebackDCache(s->mem, s->info.size);
}

static K3ModelSlot* K3_ModelGet(int model)
{
    ALIGNED(16) K3ModelInfo info; /* The ROM is read into whole cache lines */
    K3ModelSlot* s;
    K3ModelSlot* spare;

    K3_ModelsPlace();
    spare = NULL;
    for (int i = 0; i < MODEL_SLOTS; ++i)
    {
        s = &sK3.models[i];
        if (s->model == model + 1)
        {
            if (!s->mem && gChaosState.ticks - s->tried > MODEL_TRY)
                K3_ModelLoad(s);
            s->used = gChaosState.ticks;
            return s;
        }
        if (!s->model)
            spare = s;
    }
    /* The next ones come with the next frames */
    if (!spare || sK3.loads >= MODEL_LOADS)
        return NULL;
    sK3.loads++;
    comboDmaLoadFilePartial(&info, CHAOS_MODELS_VROM, model * sizeof(K3ModelInfo), sizeof(K3ModelInfo));
    spare->info = info;
    spare->model = model + 1;
    spare->used = gChaosState.ticks;
    K3_ModelLoad(spare);
    return spare;
}

void K3_ModelsFree(u32 unused)
{
    K3ModelSlot* s;

    K3_ModelsPlace();
    for (int i = 0; i < MODEL_SLOTS; ++i)
    {
        s = &sK3.models[i];
        if (s->model && gChaosState.ticks - s->used > unused)
        {
            K3_ModelMemoryFree(s);
            s->model = 0;
        }
    }
}

void K3_ModelR(int model, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 sx, f32 sy, f32 sz, u32 rgba)
{
    K3ModelSlot* s;
    Gfx* dl;
    u32 dark;

    s = K3_ModelGet(model);
    if (!s || K3_Full())
        return;
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    Matrix_Translate(x, y, z, MTXMODE_APPLY);
    if (rx || ry || rz)
        Matrix_RotateZYX(rx, ry, rz, MTXMODE_APPLY);
    Matrix_Scale(sx * MODEL_SCALE, sy * MODEL_SCALE, sz * MODEL_SCALE, MTXMODE_APPLY);
    if (!s->mem)
    {
        /* No memory for it now: something of its size and color */
        Matrix_Translate(s->info.mid[0], s->info.mid[1], s->info.mid[2], MTXMODE_APPLY);
        Matrix_Scale(s->info.dim[0] * 0.01f, s->info.dim[1] * 0.01f, s->info.dim[2] * 0.01f, MTXMODE_APPLY);
        K3_Shape(K3_BALL, s->info.rgba > MODEL_POLISHED ? s->info.rgba : rgba);
    }
    else
    {
        K3_Place(Matrix_GetCurrent());
        dl = *sK3.dl;
        /* A texture goes from the darker one to the color given; what polished
         * things reflect, from the color to a brighter one */
        dark = Art_Shade(rgba, -0.42f);
        if (s->info.rgba == MODEL_POLISHED)
        {
            dark = rgba;
            rgba = Art_Shade(rgba, 0.8f);
        }
        gSPMatrix(dl++, Matrix_Finalize(sK3.gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPSetGeometryMode(dl++, (sx * sy * sz < 0.f) ? G_CULL_FRONT : G_CULL_BACK);
        gDPPipeSync(dl++);
        gDPSetPrimColor(dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
        gDPSetEnvColor(dl++, dark >> 24, (dark >> 16) & 0xff, (dark >> 8) & 0xff, 255);
        gSPDisplayList(dl++, (Gfx*)(s->mem + s->info.list));
        *sK3.dl = dl;
    }
    Matrix_Pop();
}

void K3_Model(int model, const MtxF* f, u32 rgba)
{
    K3_ModelR(model, f, 0.f, 0.f, 0.f, 0, 0, 0, 1.f, 1.f, 1.f, rgba);
}

void K3_Frame(MtxF* out, const Vec3f* pos, s16 pitch, s16 yaw, s16 roll, f32 scale)
{
    Vec3s rot;

    rot.x = pitch;
    rot.y = yaw;
    rot.z = roll;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(pos->x, pos->y, pos->z, &rot);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Get(out);
    Matrix_Pop();
}

void K3_LimbFrame(MtxF* out, Vec3f* pos, Vec3s* rot)
{
    Matrix_Push();
    Matrix_TranslateRotateZYX(pos, rot);
    Matrix_Get(out);
    Matrix_Pop();
}


void K3_PartR(int shape, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 w, f32 h, f32 d, u32 rgba)
{
    Matrix_Push();
    Matrix_Put((MtxF*)f);
    Matrix_Translate(x, y, z, MTXMODE_APPLY);
    if (rx || ry || rz)
        Matrix_RotateZYX(rx, ry, rz, MTXMODE_APPLY);
    Matrix_Scale(w * 0.01f, h * 0.01f, d * 0.01f, MTXMODE_APPLY);
    K3_Shape(shape, rgba);
    Matrix_Pop();
}

void K3_Part(int shape, const MtxF* f, f32 x, f32 y, f32 z, f32 w, f32 h, f32 d, u32 rgba)
{
    K3_PartR(shape, f, x, y, z, 0, 0, 0, w, h, d, rgba);
}

void K3_Beam(const Vec3f* a, const Vec3f* b, f32 thick, u32 rgba)
{
    Vec3s rot;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 len;

    dx = b->x - a->x;
    dy = b->y - a->y;
    dz = b->z - a->z;
    len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.5f)
        return;
    rot.x = Math_Vec3f_Pitch((Vec3f*)a, (Vec3f*)b);
    rot.y = Math_Vec3f_Yaw((Vec3f*)a, (Vec3f*)b);
    rot.z = 0;
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(a->x + dx * 0.5f, a->y + dy * 0.5f, a->z + dz * 0.5f, &rot);
    Matrix_Scale(thick * 0.01f, thick * 0.01f, len * 0.01f, MTXMODE_APPLY);
    K3_Shape(K3_CUBE, rgba);
    Matrix_Pop();
}


void K3_At(int shape, const Vec3f* pos, f32 size, u32 rgba)
{
    Matrix_Push();
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_Scale(size * 0.01f, size * 0.01f, size * 0.01f, MTXMODE_APPLY);
    K3_Shape(shape, rgba);
    Matrix_Pop();
}

/* The soft round texture, for what comes next: in rgba, or `hot`: white in its middle, where it is brightest */
static Gfx* K3_SoftOn(Gfx* dl, const u8* tex, u32 rgba, int hot)
{
    int more;

    /* Right after another: over the commands that ended it, its texture still there */
    more = dl == sK3.softEnd;
    if (more)
        dl = sK3.softOff;
    gSPMatrix(dl++, Matrix_Finalize(sK3.gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync(dl++);
    if (!more)
    {
        gSPClearGeometryMode(dl++, G_CULL_BOTH);
        gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
        gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_I, 32, 32, 0,
            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    }
    if (more && hot == sK3.softHot)
        more = 0;
    else if (hot)
    {
        gDPSetCombineLERP(dl++, 1, PRIMITIVE, TEXEL0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    else
    {
        gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    sK3.softHot = hot;
    gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
    gDPSetPrimColor(dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    return dl;
}

/* ...and plain colors again after it (K3_Glow's) */
static void K3_SoftOff(Gfx* dl)
{
    sK3.softOff = dl;
    gDPPipeSync(dl++);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetRenderMode(dl++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
    *sK3.dl = dl;
    Matrix_Pop();
    K3_Glow(1);
    sK3.softEnd = *sK3.dl;
}

/* It toward the camera and added as light, or flat on the ground as a color over it */
static void K3_Soft(const Vec3f* pos, f32 size, u32 rgba, int ground)
{
    static const Vtx kQuad[4] = {
        { { { -50, -50, 0 }, 0, { 0, 31 << 5 }, { 0, 0, 0, 255 } } },
        { { { 50, -50, 0 }, 0, { 31 << 5, 31 << 5 }, { 0, 0, 0, 255 } } },
        { { { 50, 50, 0 }, 0, { 31 << 5, 0 }, { 0, 0, 0, 255 } } },
        { { { -50, 50, 0 }, 0, { 0, 0 }, { 0, 0, 0, 255 } } },
    };
    const u8* tex;
    Gfx* dl;

    tex = Art_Texture(ART_GLOW);
    if (!tex || K3_Full())
        return;
    Matrix_Push();
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    if (ground)
        Matrix_RotateZYX(-0x4000, 0, 0, MTXMODE_APPLY);
    else
        Matrix_ReplaceRotation((MtxF*)sK3.facing);
    Matrix_Scale(size * 0.01f, size * 0.01f, size * 0.01f, MTXMODE_APPLY);
    dl = K3_SoftOn(*sK3.dl, tex, rgba, 0);
    if (ground)
    {
        gDPSetRenderMode(dl++, G_RM_PASS, G_RM_AA_ZB_XLU_SURF2);
    }
    gSPVertex(dl++, kQuad, 4, 0);
    gSP2Triangles(dl++, 0, 1, 2, 0, 0, 2, 3, 0);
    K3_SoftOff(dl);
}

/*
 * A band of light through points, soft at its sides and its ends: the same
 * texture, its middle row drawn out along it. Two corners a point, beside it
 * as the camera sees it, and two more at each end, half a width farther.
 */
#define RIBBON_POINTS   14
#define BOLT_POINTS     12
#define RIBBON_UNIT     8.f     /* A vertex is in eighths of a unit (whole ones, if it is very long) */

void K3_Ribbon(const Vec3f* points, int count, f32 wideFrom, f32 wideTo, u32 rgba)
{
    const u8* tex;
    Gfx* dl;
    Vtx* vtx;
    Vtx* v;
    const Vec3f* p;
    Vec3f way;
    Vec3f side;
    Vec3f eye;
    f32 unit;
    f32 wide;
    f32 k;
    f32 out;

    tex = Art_Texture(ART_GLOW);
    if (!tex || count < 2 || count > RIBBON_POINTS || K3_Full())
        return;
    way.x = points[count - 1].x - points[0].x;
    way.y = points[count - 1].y - points[0].y;
    way.z = points[count - 1].z - points[0].z;
    unit = (way.x * way.x + way.y * way.y + way.z * way.z < 3000.f * 3000.f) ? RIBBON_UNIT : 1.f;
    v = vtx = (Vtx*)GRAPH_ALLOC(sK3.gfx, (count + 2) * 2 * sizeof(Vtx));
    for (int i = -1; i <= count; ++i)
    {
        p = &points[i < 0 ? 0 : i == count ? count - 1 : i];
        /* Where it goes here: from the point before to the one after */
        {
            const Vec3f* from = (p == points) ? p : p - 1;
            const Vec3f* to = (p == points + count - 1) ? p : p + 1;

            way.x = to->x - from->x;
            way.y = to->y - from->y;
            way.z = to->z - from->z;
        }
        eye.x = sK3.eye.x - p->x;
        eye.y = sK3.eye.y - p->y;
        eye.z = sK3.eye.z - p->z;
        K3_Cross(&side, &way, &eye);
        wide = wideFrom + (wideTo - wideFrom) * (p - points) / (count - 1);
        k = K3_Over(&side, wide * 0.5f * unit);
        out = (i < 0) ? K3_Over(&way, -wide * 0.5f) : (i == count) ? K3_Over(&way, wide * 0.5f) : 0.f;
        for (int s = -1; s <= 1; s += 2)
        {
            v->v.ob[0] = (p->x - points[0].x + way.x * out) * unit + side.x * k * s;
            v->v.ob[1] = (p->y - points[0].y + way.y * out) * unit + side.y * k * s;
            v->v.ob[2] = (p->z - points[0].z + way.z * out) * unit + side.z * k * s;
            v->v.flag = 0;
            v->v.tc[0] = s < 0 ? 0 : 31 << 5;
            v->v.tc[1] = (i < 0) ? 0 : (i == count) ? 31 << 5 : 31 << 4;
            v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = 0;
            v->v.cn[3] = 255;
            v++;
        }
    }
    Matrix_Push();
    Matrix_Translate(points[0].x, points[0].y, points[0].z, MTXMODE_NEW);
    k = 1.f / unit;
    Matrix_Scale(k, k, k, MTXMODE_APPLY);
    dl = K3_SoftOn(*sK3.dl, tex, rgba, 1);
    gSPVertex(dl++, vtx, (count + 2) * 2, 0);
    for (int i = 0; i <= count; ++i)
    {
        gSP2Triangles(dl++, i * 2, i * 2 + 1, i * 2 + 3, 0, i * 2, i * 2 + 3, i * 2 + 2, 0);
    }
    K3_SoftOff(dl);
}

void K3_Ray(const Vec3f* a, const Vec3f* b, f32 wide, u32 rgba)
{
    Vec3f p[2];

    p[0] = *a;
    p[1] = *b;
    K3_Ribbon(p, 2, wide, wide, rgba);
}

/* From -1 to 1, the next of a row of them */
static f32 K3_Next(u32* seed)
{
    *seed = *seed * 1664525 + 1013904223;
    return (s16)(*seed >> 16) / 32768.f;
}

void K3_Bolt(const Vec3f* a, const Vec3f* b, f32 wide, u32 rgba, u32 seed)
{
    Vec3f p[BOLT_POINTS];
    Vec3f q[4];
    Vec3f way;
    f32 off;
    f32 t;
    const int last = BOLT_POINTS - 1;

    way.x = b->x - a->x;
    way.y = b->y - a->y;
    way.z = b->z - a->z;
    off = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z) * 0.055f;
    if (off > 26.f)
        off = 26.f;
    seed *= 0x9e3779b1;
    for (int i = 0; i <= last; ++i)
    {
        t = (f32)i / last;
        p[i].x = a->x + way.x * t;
        p[i].y = a->y + way.y * t;
        p[i].z = a->z + way.z * t;
        if (i && i < last)
        {
            p[i].x += K3_Next(&seed) * off;
            p[i].y += K3_Next(&seed) * off;
            p[i].z += K3_Next(&seed) * off;
        }
    }
    /* The air lit up around it, then itself */
    K3_Ribbon(p, last + 1, wide * 2.6f, wide * 2.6f, (rgba & 0xffffff00) | (rgba & 0xff) / 3);
    K3_Ribbon(p, last + 1, wide, wide, rgba);
    /* Branches, thinner toward their ends */
    for (int k = 0; k < 3; ++k)
    {
        q[0] = p[2 + k * 3];
        for (int i = 1; i < 4; ++i)
        {
            q[i].x = q[i - 1].x + way.x * 0.05f + K3_Next(&seed) * off * 1.1f;
            q[i].y = q[i - 1].y + way.y * 0.05f + K3_Next(&seed) * off * 1.1f;
            q[i].z = q[i - 1].z + way.z * 0.05f + K3_Next(&seed) * off * 1.1f;
        }
        K3_Ribbon(q, 4, wide * 0.6f, wide * 0.15f, (rgba & 0xffffff00) | (rgba & 0xff) * 3 / 4);
    }
}

void K3_Halo(const Vec3f* pos, f32 size, u32 rgba)
{
    K3_Soft(pos, size, rgba, 0);
}

f32 K3_OffGround(const Vec3f* eye, Vec3f* pos, f32 size)
{
    Vec3f way;
    f32 up;
    f32 k;
    f32 dist;

    way.x = eye->x - pos->x;
    way.y = eye->y - pos->y;
    way.z = eye->z - pos->z;
    /* Its edge is faint: what must be off the ground reaches 0.6 of the way down to it */
    size *= 0.3f;
    up = way.y > 30.f ? way.y : 30.f;
    k = size / (up + size);
    /* Not much farther than its own half: it isn't meant to be before what stands there */
    dist = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
    if (k * dist > size * 2.f)
        k = size * 2.f / dist;
    pos->x += way.x * k;
    pos->y += way.y * k;
    pos->z += way.z * k;
    return 1.f - k;
}

void K3_LowHalo(const Vec3f* pos, f32 size, u32 rgba)
{
    Vec3f at;

    at = *pos;
    size *= K3_OffGround(&sK3.eye, &at, size);
    K3_Soft(&at, size, rgba, 0);
}

void K3_Shadow(const Vec3f* pos, f32 size, u8 alpha)
{
    Vec3f up;

    up = *pos;
    up.y += 1.2f;
    K3_Soft(&up, size, alpha, 1);
    K3_Glow(0);
}

void K3_Pool(const Vec3f* pos, f32 size, u32 rgba)
{
    Vec3f up;

    up = *pos;
    up.y += 1.4f;
    K3_Soft(&up, size, rgba, 1);
}

void K3_Bomb(const MtxF* f, int hot)
{
    f32 flicker;

    flicker = 1.f + 0.35f * Math_SinS((s16)(sK3.frame * 0x5300));
    K3_Model(K3M_BOMB, f, hot ? 0xe03828ff : 0x2c3670ff);
    /* The spark */
    K3_Glow(1);
    K3_PartR(K3_STAR, f, 4.8f, 18.5f, 0.f, 0, (s16)(sK3.frame * 0x900), (s16)(sK3.frame * 0x2100), 9.f * flicker, 9.f * flicker, 9.f, 0xff8820ff);
    K3_Part(K3_BALL, f, 4.8f, 18.5f, 0.f, 3.5f * flicker, 3.5f * flicker, 3.5f * flicker, 0xffffb0ff);
    K3_Glow(0);
}

void K3_Cucco(const MtxF* f, s16 flap, u32 body)
{
    K3_Model(K3M_HEN, f, body);
    K3_ModelR(K3M_HEN_WING, f, 7.f, 16.5f, 1.5f, 0, 0, -flap, 1.f, 1.f, 1.f, body);
    K3_ModelR(K3M_HEN_WING, f, -7.f, 16.5f, 1.5f, 0, 0, flap, -1.f, 1.f, 1.f, body);
}


void K3_Tint(PlayState* play, u8 r, u8 g, u8 b, s16 far, const Lights1* lights)
{
    GraphicsContext* gfx;
    Gfx** lists[2];
    Gfx* dl;

    gfx = play->state.gfxCtx;
    lists[0] = &gfx->polyOpa.append;
    lists[1] = &gfx->polyXlu.append;
    for (int i = 0; i < 2; ++i)
    {
        dl = *lists[i];
        gDPPipeSync(dl++);
        gDPSetFogColor(dl++, r, g, b, 255);
        gSPFogPosition(dl++, 0, far);
        if (lights)
        {
            gSPSetLights1(dl++, (*lights));
        }
        *lists[i] = dl;
    }
}

void K3_TintEnd(PlayState* play)
{
    GraphicsContext* gfx;
    LightContext* l;
    Gfx** lists[2];
    Gfx* dl;

    gfx = play->state.gfxCtx;
    l = &play->lightCtx;
    lists[0] = &gfx->polyOpa.append;
    lists[1] = &gfx->polyXlu.append;
    for (int i = 0; i < 2; ++i)
    {
        /* The scene's fog back, as Play_SetFog puts it */
        dl = *lists[i];
        gDPPipeSync(dl++);
        gDPSetFogColor(dl++, l->fogColor[0], l->fogColor[1], l->fogColor[2], 0);
        if (l->fogNear >= 1000)
        {
            gSPFogFactor(dl++, 0, 0);
        }
        else if (l->fogNear >= 997)
        {
            gSPFogFactor(dl++, 0x7fff, 0x8100);
        }
        else if (l->fogNear < 0)
        {
            gSPFogFactor(dl++, 0, 255);
        }
        else
        {
            gSPFogPosition(dl++, l->fogNear, 1000);
        }
        *lists[i] = dl;
    }
}
