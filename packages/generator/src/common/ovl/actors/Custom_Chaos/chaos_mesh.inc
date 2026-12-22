/*
 * Fork: Chaos Mode, meshes of an effect's own: triangles whose vertices are
 * made each frame, their color and alpha the only shading (the aurora, the
 * dark sun, ghosts, the Black Hole, broken glass). For what fades smoothly
 * across a surface, which the 3D kit's shapes (chaos_3d.h) can't do.
 *
 * Included by the packs that draw some (it is small, and they are only
 * loaded while they run), not part of the module's shared code.
 *
 * Vertices come from GRAPH_ALLOC, 16 bytes each, up to 32 in one load: keep
 * an effect under about 6 KB a frame.
 *
 * Notes: docs/custom/chaos-art.md.
 */
#define MESH_SCREEN     8.f             /* Mesh_Screen: units in a pixel */

static void Mesh_Vtx(Vtx* v, f32 x, f32 y, f32 z, u32 rgb, f32 alpha)
{
    v->v.ob[0] = (s16)x;
    v->v.ob[1] = (s16)y;
    v->v.ob[2] = (s16)z;
    v->v.flag = 0;
    v->v.tc[0] = 0;
    v->v.tc[1] = 0;
    v->v.cn[0] = rgb >> 16;
    v->v.cn[1] = rgb >> 8;
    v->v.cn[2] = rgb;
    v->v.cn[3] = (alpha <= 0.f) ? 0 : (alpha >= 255.f) ? 255 : (u8)alpha;
}

/* Quads between columns of vertices, each of so many rows */
static Gfx* Mesh_Quads(Gfx* dl, const Vtx* v, int cols, int rows)
{
    int a;

    gSPVertex(dl++, v, cols * rows, 0);
    for (int i = 0; i < cols - 1; ++i)
    {
        for (int j = 0; j < rows - 1; ++j)
        {
            a = i * rows + j;
            gSP2Triangles(dl++, a, a + 1, a + rows + 1, 0, a, a + rows + 1, a + rows, 0);
        }
    }
    return dl;
}

#if defined(MESH_WORLD)
/* In the world, see-through, from drawWorld: the display list to add to, until Mesh_End */
static Gfx* Mesh_Begin(PlayState* play)
{
    Gfx* dl;

    Matrix_Push();
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    dl = play->state.gfxCtx->polyXlu.append;
    gDPPipeSync(dl++);
    gSPClearGeometryMode(dl++, G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH | G_LIGHTING | G_FOG);
    gSPSetGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetRenderMode(dl++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    gDPSetCombineLERP(dl++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    return dl;
}

static void Mesh_End(PlayState* play, Gfx* dl)
{
    gDPPipeSync(dl++);
    gDPSetDepthSource(dl++, G_ZS_PIXEL);
    play->state.gfxCtx->polyXlu.append = dl;
    Matrix_Pop();
}
#endif

#if defined(MESH_HUD)
/* On the screen, after the HUD: vertices in pixels times MESH_SCREEN, y down */
static void Mesh_Screen(PlayState* play, Gfx** pdl)
{
    MtxF f;
    Mtx* ortho;
    Mtx* one;
    Gfx* dl;

    /* Pixels to the screen, all of it (w too) 64 times: small numbers lose too much as fixed point */
    memset(&f, 0, sizeof(f));
    f.xx = f.yy = f.zz = f.ww = 1.f;
    Matrix_Push();
    Matrix_Put(&f);
    one = Matrix_Finalize(play->state.gfxCtx);
    f.xx = 64.f * 2.f / (320.f * MESH_SCREEN);
    f.yy = 64.f * -2.f / (240.f * MESH_SCREEN);
    f.xw = -64.f;
    f.yw = 64.f;
    f.ww = 64.f;
    Matrix_Put(&f);
    ortho = Matrix_Finalize(play->state.gfxCtx);
    Matrix_Pop();

    Draw_Init2D(pdl);
    dl = *pdl;
    gSPLoadGeometryMode(dl++, G_SHADE | G_SHADING_SMOOTH);
    gSPTexture(dl++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gDPSetCombineMode(dl++, G_CC_SHADE, G_CC_SHADE);
    gSPMatrix(dl++, ortho, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(dl++, one, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    *pdl = dl;
}

/* Before anything else is drawn with Art_*: it has to set its colors and textures again */
static void Mesh_ScreenEnd(Gfx** pdl)
{
    Pack_Color(pdl, 0xffffffff);
}
#endif
