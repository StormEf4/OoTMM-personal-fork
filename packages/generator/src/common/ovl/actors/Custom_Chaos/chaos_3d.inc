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
#include <combo/custom.h>

#define K3_LIGHTS       7       /* Directional lights the RSP takes, with the ambient */
#define K3_HI_BUDGET    2400    /* Detailed triangles in a frame */

/* The models (chaos_models.bin: in the ROM its list, at CHAOS_MODELS_VROM,
 * and each model a file of its own, compressed: CHAOS_MODEL_VROM) */
#define MODEL_SCALE     (1.f / 16.f)    /* Their vertices are 16 to a unit */
#define MODEL_GIVEN     0
#define MODEL_POLISHED  1
#define MODEL_SLOTS     12              /* In memory at once */
#define MODEL_TRY       40              /* Frames before trying again to find memory for one */
#if defined(GAME_OOT)
# define MODEL_RESERVE  0x8000
#else
# define MODEL_RESERVE  0x4000          /* As much as a pack leaves the game */

/* Majora's Mask: our own memory has room for the packs and little else, but
 * the game's, where its actors are, has 580 to 880 KB nobody uses. The models
 * go there, at its end, while it keeps plenty for the game. It is emptied
 * with every place it loads: ChaosInfo.places tells */
# define MODEL_GAME_RESERVE     0x30000
# define GameArena_MallocR      ((void* (*)(u32))0x80102c88)
# define GameArena_GetSizes     ((void (*)(u32* biggest, u32* unused, u32* used))0x80102d60)
#endif

typedef struct
{
    u32 offset;     /* In the file */
    u16 size;
    u16 list;       /* Where its display list starts, to its end */
    s16 mid[3];
    u16 dim[3];
    u32 rgba;       /* What it mostly is: with no memory for it, a plain shape is drawn. MODEL_GIVEN, MODEL_POLISHED: the color given */
}
K3ModelInfo;

typedef struct
{
    K3ModelInfo info;
    u8*         mem;    /* NULL: none was free */
    u32         used;   /* When it was last drawn (gChaosState.ticks) */
    u32         tried;
    u8          model;  /* + 1; 0: a free slot */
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
    sK3.eye = play->view.eye;
    sK3.facing = &play->billboardMtxF;
    if (sK3.frame != play->gameplayFrames)
    {
        sK3.frame = play->gameplayFrames;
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
 * and kept while it is. The addresses in its display list (vertices,
 * textures) are offsets into it: its own is added once.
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
    u32 biggest;
    u32 unused;
    u32 used;

    GameArena_GetSizes(&biggest, &unused, &used);
    s->game = 0;
    s->mem = NULL;
    if (biggest > s->info.size + MODEL_GAME_RESERVE)
        s->mem = GameArena_MallocR(s->info.size);
    if (s->mem)
    {
        s->game = 1;
        return;
    }
#endif
    s->mem = mallocWithReserve(s->info.size, MODEL_RESERVE);
}

static void K3_ModelLoad(K3ModelSlot* s)
{
    Gfx* g;
    u32 op;

    s->tried = gChaosState.ticks;
    K3_ModelMemory(s);
    if (!s->mem)
        return;
    comboDmaLoadFile(s->mem, CHAOS_MODEL_VROM(s->model - 1));
    for (g = (Gfx*)(s->mem + s->info.list); (g->words.w0 >> 24) != G_ENDDL; ++g)
    {
        op = g->words.w0 >> 24;
        if (op == G_VTX || op == G_SETTIMG)
            g->words.w1 += (u32)s->mem;
    }
    osWritebackDCache(s->mem, s->info.size);
}

static K3ModelSlot* K3_ModelGet(int model)
{
    union { K3ModelInfo info; u8 lines[32]; } read ALIGNED(16); /* The ROM is read into whole cache lines */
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
    if (!spare)
        return NULL;
    comboDmaLoadFilePartial(&read, CHAOS_MODELS_VROM, model * sizeof(K3ModelInfo), sizeof(K3ModelInfo));
    spare->info = read.info;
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
#if defined(GAME_MM)
            if (s->mem && s->game)
                ActorFree(s->mem);
            else
#endif
            if (s->mem)
                free(s->mem);
            s->mem = NULL;
            s->model = 0;
            s->game = 0;
        }
    }
}

void K3_ModelR(int model, const MtxF* f, f32 x, f32 y, f32 z, s16 rx, s16 ry, s16 rz, f32 sx, f32 sy, f32 sz, u32 rgba)
{
    K3ModelSlot* s;
    Gfx* dl;
    u32 dark;

    s = K3_ModelGet(model);
    if (!s)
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

void K3_Halo(const Vec3f* pos, f32 size, u32 rgba)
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
    if (!tex)
        return;
    Matrix_Push();
    Matrix_Translate(pos->x, pos->y, pos->z, MTXMODE_NEW);
    Matrix_ReplaceRotation((MtxF*)sK3.facing);
    Matrix_Scale(size * 0.01f, size * 0.01f, size * 0.01f, MTXMODE_APPLY);
    dl = *sK3.dl;
    gSPMatrix(dl++, Matrix_Finalize(sK3.gfx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_CULL_BOTH);
    gSPTexture(dl++, 0xffff, 0xffff, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock_4b(dl++, tex, G_IM_FMT_I, 32, 32, 0,
        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineLERP(dl++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    gDPSetRenderMode(dl++, G_RM_PASS, RM_ADD2);
    gDPSetPrimColor(dl++, 0, 0, rgba >> 24, (rgba >> 16) & 0xff, (rgba >> 8) & 0xff, rgba & 0xff);
    gSPVertex(dl++, kQuad, 4, 0);
    gSP2Triangles(dl++, 0, 1, 2, 0, 0, 2, 3, 0);
    gDPPipeSync(dl++);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetRenderMode(dl++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_XLU_SURF2);
    *sK3.dl = dl;
    Matrix_Pop();
    K3_Glow(1);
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
