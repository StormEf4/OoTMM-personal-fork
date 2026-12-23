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

#define K3_LIGHTS       7       /* Directional lights the RSP takes, with the ambient */
#define K3_HI_BUDGET    2400    /* Detailed triangles in a frame */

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
    u32                 frame;
    s16                 budget;     /* Detailed triangles left this frame */
    u8                  count;      /* Directional lights */
    u8                  skewed;     /* The last shape's lights were turned: bind them back */
    u8                  ready;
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

void K3_Begin(PlayState* play, int xlu)
{
    Gfx* dl;

    K3_Init();
    sK3.gfx = play->state.gfxCtx;
    sK3.eye = play->view.eye;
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

void K3_Shape(int shape, u32 rgba)
{
    const MtxF* m;
    Gfx* dl;
    f32 q[3];
    f32 lo;
    f32 hi;
    f32 dx;
    f32 dy;
    f32 dz;
    int level;

    m = Matrix_GetCurrent();
    dl = *sK3.dl;

    /* How stretched it is, and how big: its axes' lengths (squared) */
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

void K3_Bomb(const MtxF* f, int hot)
{
    f32 flicker;

    flicker = 1.f + 0.35f * Math_SinS((s16)(sK3.frame * 0x5300));
    K3_Part(K3_BALL, f, 0.f, 0.f, 0.f, 20.f, 20.f, 20.f, hot ? 0xe03828ff : 0x2c3670ff);
    K3_Part(K3_CYL, f, 0.f, 9.5f, 0.f, 8.f, 4.f, 8.f, 0x9aa0b4ff);
    K3_PartR(K3_CYL, f, 0.8f, 13.5f, 0.f, 0, 0, -0x0a00, 1.6f, 5.f, 1.6f, 0xd8c090ff);
    K3_PartR(K3_CYL, f, 2.8f, 16.8f, 0.f, 0, 0, -0x1c00, 1.6f, 4.f, 1.6f, 0xd8c090ff);
    /* The spark */
    K3_Glow(1);
    K3_PartR(K3_STAR, f, 4.8f, 18.5f, 0.f, 0, (s16)(sK3.frame * 0x900), (s16)(sK3.frame * 0x2100), 9.f * flicker, 9.f * flicker, 9.f, 0xff8820ff);
    K3_Part(K3_BALL, f, 4.8f, 18.5f, 0.f, 3.5f * flicker, 3.5f * flicker, 3.5f * flicker, 0xffffb0ff);
    K3_Glow(0);
}

void K3_Cucco(const MtxF* f, s16 flap, u32 body)
{
    /* Legs, then the body, head, comb, wattle, beak, eyes, tail and wings */
    K3_Part(K3_CUBE, f, -3.5f, 3.f, 0.f, 1.5f, 6.f, 1.5f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, 3.5f, 3.f, 0.f, 1.5f, 6.f, 1.5f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, -3.5f, 0.5f, 1.5f, 3.f, 1.f, 5.f, 0xf0a020ff);
    K3_Part(K3_CUBE, f, 3.5f, 0.5f, 1.5f, 3.f, 1.f, 5.f, 0xf0a020ff);
    K3_Part(K3_BALL, f, 0.f, 13.f, -1.f, 16.f, 14.f, 20.f, body);
    K3_Part(K3_BALL, f, 0.f, 22.f, 7.f, 10.f, 11.f, 10.f, body);
    K3_Part(K3_CUBE, f, 0.f, 28.5f, 7.f, 2.5f, 4.f, 7.f, 0xe02020ff);
    K3_Part(K3_BALL, f, 0.f, 17.5f, 11.5f, 3.f, 4.f, 3.f, 0xe02020ff);
    K3_PartR(K3_CONE, f, 0.f, 21.f, 13.f, 0x4000, 0, 0, 3.5f, 5.f, 3.f, 0xf8c030ff);
    K3_Part(K3_CUBE, f, -4.2f, 23.5f, 10.f, 1.5f, 2.f, 1.5f, 0x101010ff);
    K3_Part(K3_CUBE, f, 4.2f, 23.5f, 10.f, 1.5f, 2.f, 1.5f, 0x101010ff);
    K3_PartR(K3_CONE, f, 0.f, 18.f, -11.f, -0x1800, 0, 0, 7.f, 10.f, 4.f, body);
    K3_PartR(K3_BALL, f, -8.f, 14.f, -1.f, 0, 0, flap, 4.f, 10.f, 14.f, body);
    K3_PartR(K3_BALL, f, 8.f, 14.f, -1.f, 0, 0, -flap, 4.f, 10.f, 14.f, body);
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
