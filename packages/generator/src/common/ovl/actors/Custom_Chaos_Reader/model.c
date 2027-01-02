/*
 * Fork: Chaos Mode, how a model gets from chaos_models.bin into memory.
 *
 * What is in the file are answers to yes or no questions: is this corner a
 * new one, is it further than one would guess... Each kind of question has a
 * number (its context) and is as likely to be a yes as it was the last times;
 * a likely answer takes less than a bit. The rest is in scripts/chaos_pack.py,
 * which writes them: what is asked here has to be what is written there, in
 * the same order.
 *
 * Notes: docs/custom/code-space.md.
 */

#include "reader.h"

/* Kinds of questions, by their first context (KINDS in chaos_pack.py) */
enum
{
    ASK_OP          = 0,
    ASK_TEXTURE     = ASK_OP + 16 * 16,
    ASK_COLOR       = ASK_TEXTURE + 32,
    ASK_SHIFT       = ASK_COLOR + 3 * 16,
    ASK_COUNT       = ASK_SHIFT + 4,
    ASK_COUNT_TOP   = ASK_COUNT + 16,
    ASK_EDGE        = ASK_COUNT_TOP + 64,
    ASK_CORNER      = ASK_EDGE + 17 * 18,
    ASK_FAR         = ASK_CORNER + 4 * 64,
    ASK_FAR_TOP     = ASK_FAR + 16,
    ASK_SEAM        = ASK_FAR_TOP + 64,
    ASK_PLACE       = ASK_SEAM + 4,
    ASK_PLACE_TOP   = ASK_PLACE + 2 * 16,
    ASK_PLACE_SIGN  = ASK_PLACE_TOP + 64,
    ASK_NEW         = ASK_PLACE_SIGN + 1,
    ASK_WHICH       = ASK_NEW + 1,
    ASK_AT          = ASK_WHICH + 8,
    ASK_AT_TOP      = ASK_AT + 3 * 11 * 16,
    ASK_AT_SIGN     = ASK_AT_TOP + 3 * 64,
    ASK_UV          = ASK_AT_SIGN + 3,
    ASK_UV_TOP      = ASK_UV + 2 * 2 * 11 * 3 * 16,
    ASK_UV_SIGN     = ASK_UV_TOP + 2 * 64,
    ASK_LONG        = ASK_UV_SIGN + 2,
    ASK_LONG_TOP    = ASK_LONG + 4 * 16,
    ASK_LONG_SIGN   = ASK_LONG_TOP + 64,
    ASK_NORMAL      = ASK_LONG_SIGN + 1,
    ASK_NORMAL_TOP  = ASK_NORMAL + 3 * 4 * 16,
    ASK_NORMAL_SIGN = ASK_NORMAL_TOP + 3 * 64,
    ASK_MAX         = (ASK_NORMAL_SIGN + 3 + 0xf) & ~0xf,
};

#define MODEL_EDGES         15      /* How many edges back a triangle can be next to */
#define MODEL_EDGES_MOST    64
#define MODEL_CORNERS       62      /* How many corners back is said by how many */
#define MODEL_LOAD          32      /* The vertices that the RSP has room for */
#define MODEL_NONE          0xffff
#define MODEL_UV_STEP       8       /* A quarter of a texel */
#define MODEL_NORMAL_STEP   4

typedef struct
{
    s16 at[5];      /* Its place, and its place on the texture, in steps */
    s8  n[3];
    u8  want;       /* The load that is being put together has it */
    u16 own;        /* The first vertex there with the same normal: itself, mostly */
    u16 next;       /* The next one there with one of its own */
}
ModelVertex;

typedef struct
{
    u16 a;
    u16 b;
    u16 c;          /* The corner across, of the triangle it is of */
}
ModelEdge;

typedef struct
{
    Unpack          file;
    ALIGNED(16) u16 likely[ASK_MAX];    /* That it is a no, of 0x10000 */
    u32             code;
    u32             range;
    ModelVertex*    vertices;
    Vec3f*          normals;            /* What the triangles around a vertex say, added up */
    u16           (*triangles)[3];      /* Of the part that is being read */
    s32             count;              /* Vertices, so far */
    s32             place;              /* The last one that was where another is */
    s32             shift;              /* How long the steps are that places are in: a power of two */
    u32             seams;              /* Whether the last two were */
    ModelEdge       edges[MODEL_EDGES_MOST + 4];
    s32             edgeCount;
    u16*            corner;
    u16             corners[MODEL_CORNERS * 4];     /* The last ones, from `corner` on, the last one first */
    u16             loaded[MODEL_LOAD];
    Vtx*            vtx;
    Gfx*            list;
}
ModelReader;

/* It is asked tens of thousands of times for a model: what the game can do fast is worth more here than what is short */
#define MODEL_FAST      __attribute__((optimize("O2")))
#define MODEL_INLINE    static inline __attribute__((always_inline))

/* No answer is ever more likely than all but this, of 0x10000 */
#define MODEL_SURE      0x400

/* What is left of the range is too little to split again: the next byte (one is always enough) */
MODEL_INLINE void Model_Range(ModelReader* r, u32* range, u32* code)
{
    if (*range >> 24)
        return;
    *range <<= 8;
    *code = *code << 8 | (r->file.at < r->file.in + sizeof(r->file.in) ? *r->file.at++ : Unpack_Byte(&r->file));
}

MODEL_INLINE u32 Model_AskWith(ModelReader* r, u32 context, u32* range, u32* code)
{
    u16* likely;
    u32 no;
    u32 yes;
    s32 p;

    likely = &r->likely[context];
    p = *likely;
    no = (*range >> 16) * p;
    yes = *code >= no;
    if (yes)
    {
        *code -= no;
        *range -= no;
        p += (MODEL_SURE - p) >> 3;
    }
    else
    {
        *range = no;
        p += (0x10000 - MODEL_SURE - p) >> 3;
    }
    *likely = p;
    Model_Range(r, range, code);
    return yes;
}

MODEL_FAST static u32 Model_Ask(ModelReader* r, u32 context)
{
    u32 range;
    u32 code;
    u32 yes;

    range = r->range;
    code = r->code;
    yes = Model_AskWith(r, context, &range, &code);
    r->range = range;
    r->code = code;
    return yes;
}

/* As likely as not */
MODEL_INLINE u32 Model_EvenWith(ModelReader* r, s32 bits, u32 v, u32* range, u32* code)
{
    while (bits-- > 0)
    {
        *range >>= 1;
        v <<= 1;
        if (*code >= *range)
        {
            *code -= *range;
            v |= 1;
        }
        Model_Range(r, range, code);
    }
    return v;
}

/* A small number, bit by bit from the top, each in the context of those before it; then `even` bits as likely as not */
MODEL_FAST static u32 Model_Tree(ModelReader* r, u32 context, s32 bits, s32 even)
{
    u32 range;
    u32 code;
    u32 node;

    range = r->range;
    code = r->code;
    node = 1;
    for (s32 i = 0; i < bits; ++i)
        node = node << 1 | Model_AskWith(r, context + node, &range, &code);
    node = Model_EvenWith(r, even, node - (1 << bits), &range, &code);
    r->range = range;
    r->code = code;
    return node;
}

/* Any number: how long it is (longer than 0, than 1...), its next two bits, the rest. sign: whether it is less than 0,
 * asked if it isn't 0 (0: it never is) */
MODEL_FAST static s32 Model_Number(ModelReader* r, u32 context, u32 top, u32 sign)
{
    u32 range;
    u32 code;
    s32 bits;
    u32 v;

    range = r->range;
    code = r->code;
    bits = 0;
    while (Model_AskWith(r, context + bits, &range, &code))
        bits++;
    v = bits != 0;
    if (bits > 1)
    {
        top += bits * 4;
        v = 2 | Model_AskWith(r, top + 1, &range, &code);
        if (bits > 2)
            v = v << 1 | Model_AskWith(r, top + v, &range, &code);
        v = Model_EvenWith(r, bits - 3, v, &range, &code);
    }
    if (v && sign && Model_AskWith(r, sign, &range, &code))
        v = -v;
    r->range = range;
    r->code = code;
    return v;
}

static s32 Model_Bits(u32 v)
{
    s32 n;

    for (n = 0; v; v >>= 1)
        n++;
    return n;
}

/* How long the longer side of a triangle is, in k of its values: how many bits, 9 at most */
static s32 Model_Size(const s16* a, const s16* b, const s16* c, s32 k, s32 end)
{
    s32 most;

    most = 0;
    for (; k < end; ++k)
    {
        most = MAX(most, ABS(a[k] - b[k]));
        most = MAX(most, ABS(a[k] - c[k]));
    }
    most = Model_Bits(most);
    return MIN(most, 9);
}

/* A new vertex. across: the corners of an edge, then the one on the other side of it; NULL: nothing is known */
MODEL_FAST static void Model_Vertex(ModelReader* r, const u16* across)
{
    static const s16 kNothing[5];
    ModelVertex* v;
    ModelVertex* o;
    s32 guess[5];
    s32 size;
    s32 sizeUv;
    s32 near;
    s32 seam;
    s32 d;
    u32 k;

    v = &r->vertices[r->count];
    seam = Model_Ask(r, ASK_SEAM + r->seams);
    r->seams = (r->seams << 1 | seam) & 3;
    size = 10;
    sizeUv = 10;
    if (across)
    {
        const s16* a = r->vertices[across[0]].at;
        const s16* b = r->vertices[across[1]].at;
        const s16* c = r->vertices[across[2]].at;

        for (int i = 0; i < 5; ++i)
            guess[i] = a[i] + b[i] - c[i];
        size = Model_Size(a, b, c, 0, 3);
        sizeUv = Model_Size(a, b, c, 3, 5);
    }
    else
    {
        const s16* last = r->count ? v[-1].at : kNothing;

        for (int i = 0; i < 5; ++i)
            guess[i] = last[i];
    }
    if (seam)
    {
        r->place += 1 + Model_Number(r, ASK_PLACE + (across ? 16 : 0), ASK_PLACE_TOP, ASK_PLACE_SIGN);
        memcpy(v->at, r->vertices[r->place].at, 3 * sizeof(s16));
    }
    else
    {
        for (int i = 0; i < 3; ++i)
            v->at[i] = guess[i] + Model_Number(r, ASK_AT + (i * 11 + size) * 16, ASK_AT_TOP + i * 64, ASK_AT_SIGN + i);
    }
    near = 0;
    for (int i = 0; i < 2; ++i)
    {
        d = Model_Number(r, ASK_UV + ((i * 2 + seam) * 33 + sizeUv * 3 + near) * 16, ASK_UV_TOP + i * 64, ASK_UV_SIGN + i);
        v->at[3 + i] = guess[3 + i] + d;
        near = d ? 2 : 1;
    }

    /* Its normal: one that another vertex there has, or its own */
    v->own = r->count;
    v->next = MODEL_NONE;
    v->want = 0;
    if (seam)
    {
        o = &r->vertices[r->place];
        if (Model_Ask(r, ASK_NEW))
        {
            while (o->next != MODEL_NONE)
                o = &r->vertices[o->next];
            o->next = r->count;
        }
        else
        {
            k = o->next != MODEL_NONE ? Model_Tree(r, ASK_WHICH, 3, 0) : 0;
            while (k--)
                o = &r->vertices[o->next];
            v->own = o - r->vertices;
        }
    }
    r->count++;
}

/* A corner of a triangle. kind: 0 to 2 for those of one that is next to none, 3 for the last one of any other */
MODEL_FAST static u32 Model_Corner(ModelReader* r, const u16* across, s32 kind)
{
    u16* corners;
    u32 back;
    u32 v;

    corners = r->corner;
    kind = ASK_CORNER + kind * 64;
    back = MODEL_CORNERS;
    if (!Model_Ask(r, kind))
    {
        v = r->count;
        Model_Vertex(r, across);
    }
    else
    {
        v = Model_Tree(r, kind, 6, 0);
        if (v)
        {
            back = v - 1;
            v = corners[back];
        }
        else
            v = r->count - 1 - Model_Number(r, ASK_FAR, ASK_FAR_TOP, 0);
    }
    if (back == MODEL_CORNERS)
    {
        /* One more: before the others */
        if (corners == r->corners)
        {
            corners = &r->corners[ARRAY_COUNT(r->corners) - MODEL_CORNERS];
            memcpy(corners, r->corners, MODEL_CORNERS * sizeof(u16));
        }
        r->corner = --corners;
    }
    else
    {
        for (; back; --back)
            corners[back] = corners[back - 1];
    }
    corners[0] = v;
    return v;
}

static void Model_Edge(ModelReader* r, u32 a, u32 b, u32 c)
{
    ModelEdge* e;

    e = &r->edges[r->edgeCount++];
    e->a = a;
    e->b = b;
    e->c = c;
}

/* How wide a corner is: acos, about */
MODEL_INLINE f32 Model_Wide(f32 c)
{
    f32 k;

    k = c * c;
    return 1.5707963f - c * (1.f + k * (0.1666667f + k * 0.4041296f));
}

/* What a triangle says about its corners' normals: which way it faces, the more the wider it is there */
MODEL_FAST static void Model_Face(ModelReader* r, const u16* t)
{
    const ModelVertex* v[3];
    Vec3f* s;
    Vec3f a;
    Vec3f b;
    Vec3f up;
    f32 wide[3];
    f32 aa;
    f32 bb;
    f32 cc;
    f32 k;

    for (int i = 0; i < 3; ++i)
        v[i] = &r->vertices[t[i]];
    a.x = v[1]->at[0] - v[0]->at[0];
    a.y = v[1]->at[1] - v[0]->at[1];
    a.z = v[1]->at[2] - v[0]->at[2];
    b.x = v[2]->at[0] - v[0]->at[0];
    b.y = v[2]->at[1] - v[0]->at[1];
    b.z = v[2]->at[2] - v[0]->at[2];
    up.x = a.y * b.z - a.z * b.y;
    up.y = a.z * b.x - a.x * b.z;
    up.z = a.x * b.y - a.y * b.x;
    k = up.x * up.x + up.y * up.y + up.z * up.z;
    if (k == 0.f)
        return;
    k = 1.f / __builtin_sqrtf(k);
    up.x *= k;
    up.y *= k;
    up.z *= k;

    /* From how long its sides are. The third corner is what the others leave */
    aa = a.x * a.x + a.y * a.y + a.z * a.z;
    bb = b.x * b.x + b.y * b.y + b.z * b.z;
    a.x -= b.x;
    a.y -= b.y;
    a.z -= b.z;
    cc = a.x * a.x + a.y * a.y + a.z * a.z;
    wide[0] = Model_Wide((aa + bb - cc) * 0.5f / __builtin_sqrtf(aa * bb));
    wide[1] = Model_Wide((aa + cc - bb) * 0.5f / __builtin_sqrtf(aa * cc));
    wide[2] = 3.1415927f - wide[0] - wide[1];
    for (int i = 0; i < 3; ++i)
    {
        s = &r->normals[v[i]->own];
        s->x += up.x * wide[i];
        s->y += up.y * wide[i];
        s->z += up.z * wide[i];
    }
}

/* The triangles of a part */
MODEL_FAST static void Model_Triangles(ModelReader* r, s32 count)
{
    ModelEdge e;
    u16 across[3];
    u16* t;
    u32 before;
    u32 k;

    r->edgeCount = 0;
    before = MODEL_EDGES + 1;
    for (s32 i = 0; i < count; ++i)
    {
        t = r->triangles[i];
        before = ASK_EDGE + before * 18;
        k = 0;
        /* Mostly one of the last two */
        if (Model_Ask(r, before + 16))
        {
            k = 1;
            if (Model_Ask(r, before + 17))
                k = Model_Tree(r, before, 4, 0);
        }
        before = k;
        if (k < MODEL_EDGES)
        {
            /* Next to one of the last ones */
            k = r->edgeCount - 1 - k;
            e = r->edges[k];
            r->edgeCount--;
            memmove(&r->edges[k], &r->edges[k + 1], (r->edgeCount - k) * sizeof(ModelEdge));
            t[0] = across[0] = e.a;
            t[1] = across[1] = e.b;
            across[2] = e.c;
            t[2] = Model_Corner(r, across, 3);
        }
        else
        {
            t[0] = across[0] = across[2] = Model_Corner(r, NULL, 0);
            t[1] = across[1] = Model_Corner(r, NULL, 1);
            t[2] = Model_Corner(r, across, 2);
            Model_Edge(r, t[1], t[0], t[2]);
        }
        Model_Edge(r, t[2], t[1], t[0]);
        Model_Edge(r, t[0], t[2], t[1]);
        if (r->edgeCount >= MODEL_EDGES_MOST)
        {
            r->edgeCount -= MODEL_EDGES_MOST / 2;
            memmove(&r->edges[0], &r->edges[MODEL_EDGES_MOST / 2], r->edgeCount * sizeof(ModelEdge));
        }
        Model_Face(r, t);
    }
}

/* A part's triangles, for the RSP: it draws those between MODEL_LOAD vertices at a time (batches in scripts/chaos_mesh.py).
 * What the last load left and this one still uses stays where it is */
MODEL_FAST static void Model_Batches(ModelReader* r, s32 count)
{
    u16 want[MODEL_LOAD];
    u8 slot[3];
    ModelVertex* v;
    Vtx* vtx;
    u32 used;
    s32 wanted;
    s32 kept;
    s32 more;
    s32 load;
    s32 from;
    s32 i;
    s32 k;

    for (k = 0; k < MODEL_LOAD; ++k)
        r->loaded[k] = MODEL_NONE;
    for (i = 0; i < count;)
    {
        /* As many triangles as there is room for */
        wanted = 0;
        for (k = i; k < count; ++k)
        {
            more = 0;
            for (int j = 0; j < 3; ++j)
                more += !r->vertices[r->triangles[k][j]].want;
            if (wanted + more > MODEL_LOAD)
                break;
            for (int j = 0; j < 3; ++j)
            {
                v = &r->vertices[r->triangles[k][j]];
                if (!v->want)
                    want[wanted++] = r->triangles[k][j];
                v->want = 1;
            }
        }

        /* What is there already, and one gap for the rest, or all of them again */
        used = 0;
        kept = 0;
        for (int j = 0; j < MODEL_LOAD; ++j)
        {
            if (r->loaded[j] == MODEL_NONE || !r->vertices[r->loaded[j]].want)
                continue;
            used |= 1u << j;
            kept++;
        }
        load = wanted - kept;
        from = 0;
        if (load)
        {
            more = load == MODEL_LOAD ? 0xffffffff : (1u << load) - 1;
            while (from + load <= MODEL_LOAD && (used & (u32)more << from))
                from++;
            if (from + load > MODEL_LOAD)
            {
                used = 0;
                load = wanted;
                from = 0;
            }
            for (int j = 0; j < MODEL_LOAD; ++j)
            {
                if (used >> j & 1)
                    r->vertices[r->loaded[j]].want = 0;
            }
            gSPVertex(r->list++, r->vtx, load, from);
        }
        for (int j = 0; j < MODEL_LOAD; ++j)
        {
            if (!(used >> j & 1))
                r->loaded[j] = MODEL_NONE;
        }
        for (int j = 0; j < wanted && load; ++j)
        {
            v = &r->vertices[want[j]];
            if (!v->want)
                continue;
            r->loaded[from++] = want[j];
            vtx = r->vtx++;
            vtx->v.ob[0] = v->at[0] << r->shift;
            vtx->v.ob[1] = v->at[1] << r->shift;
            vtx->v.ob[2] = v->at[2] << r->shift;
            vtx->v.tc[0] = v->at[3] * MODEL_UV_STEP;
            vtx->v.tc[1] = v->at[4] * MODEL_UV_STEP;
            /* (Its normal comes later: which one it is, until then) */
            *(u16*)vtx->v.cn = v->own;
        }
        for (int j = 0; j < MODEL_LOAD; ++j)
        {
            if (r->loaded[j] != MODEL_NONE)
                r->vertices[r->loaded[j]].want = j;
        }

        /* In twos */
        for (int j = 0; i < k; ++i, j ^= 1)
        {
            for (int c = 0; c < 3; ++c)
                slot[c] = r->vertices[r->triangles[i][c]].want * 2;
            if (!j)
            {
                r->list->words.w0 = G_TRI1 << 24 | slot[0] << 16 | slot[1] << 8 | slot[2];
                r->list->words.w1 = 0;
                r->list++;
            }
            else
            {
                r->list[-1].words.w0 += (G_TRI2 - G_TRI1) << 24;
                r->list[-1].words.w1 = slot[0] << 16 | slot[1] << 8 | slot[2];
            }
        }
        for (int j = 0; j < wanted; ++j)
            r->vertices[want[j]].want = 0;
    }
}

static s32 Model_Round(f32 x)
{
    s32 n;

    x += 0.5f;
    n = (s32)x;
    return x < n ? n - 1 : n;
}

/* k over its length */
static f32 Model_Over(const Vec3f* v, f32 k)
{
    f32 size;

    size = __builtin_sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    return size > 0.0001f ? k / size : 0.f;
}

/* The normals: how far they are from what the triangles say */
MODEL_FAST static void Model_Normals(ModelReader* r)
{
    ModelVertex* v;
    Vec3f* s;
    f32 size;
    s32 length;
    s32 change;
    s32 off;
    s32 d;

    length = 31;
    change = 0;
    for (s32 i = 0; i < r->count; ++i)
    {
        v = &r->vertices[i];
        if (v->own != i)
            continue;
        s = &r->normals[i];
        d = Model_Number(r, ASK_LONG + MIN(Model_Bits(change), 3) * 16, ASK_LONG_TOP, ASK_LONG_SIGN);
        length += d;
        change = ABS(d);
        size = Model_Over(s, length);
        off = 0;
        for (int j = 0; j < 3; ++j)
        {
            d = Model_Number(r, ASK_NORMAL + (j * 4 + MIN(off, 3)) * 16, ASK_NORMAL_TOP + j * 64, ASK_NORMAL_SIGN + j);
            v->n[j] = (d + Model_Round(((f32*)s)[j] * size)) * MODEL_NORMAL_STEP;
            d = Model_Bits(ABS(d));
            off = MAX(off, d);
        }
    }
}

/* (MODEL_LIKELY_AT: how likely the answers are at first, the same for every model) */
int Reader_Model(u32 offset, Vtx* vtx, Gfx* list, Gfx* end, u8* textures)
{
    static const u32 kCommands[] = { K3M_DL_COMMANDS };
    ModelReader* r;
    const u32* same;
    const s8* n;
    s32 sent;
    s32 count;
    const u8* likely;
    u32 op;

    /* (A command is two triangles at most) */
    sent = (Vtx*)list - vtx;
    r = Chaos_Temp(sizeof(ModelReader) + sent * (sizeof(Vec3f) + sizeof(ModelVertex)) + (end - list) * 2 * 3 * sizeof(u16));
    if (!r)
        return 0;
    r->normals = (Vec3f*)(r + 1);
    r->vertices = (ModelVertex*)(r->normals + sent);
    r->triangles = (u16(*)[3])(r->vertices + sent);
    bzero(r->normals, sent * sizeof(Vec3f));
    r->vtx = vtx;
    r->list = list;
    r->count = 0;
    r->place = 0;
    r->seams = 0;
    r->corner = &r->corners[ARRAY_COUNT(r->corners)];

    /* (Read to the second half: a byte is always further on than what the one before became) */
    likely = (u8*)r->likely + ASK_MAX;
    comboDmaLoadFilePartial((u8*)likely, CHAOS_MODELS_VROM, MODEL_LIKELY_AT, ASK_MAX);
    for (int i = 0; i < ASK_MAX; ++i)
        r->likely[i] = likely[i] << 8 | 0x80;
    Unpack_From(&r->file, CHAOS_MODELS_VROM, offset);
    r->code = 0;
    r->range = 0xffffffff;
    for (int i = 0; i < 4; ++i)
        r->code = r->code << 8 | Unpack_Byte(&r->file);

    r->shift = Model_Tree(r, ASK_SHIFT, 2, 0);
    op = 0;
    do
    {
        op = Model_Tree(r, ASK_OP + op * 16, 4, 0);
        switch (op)
        {
        case K3M_DL_PRIM:
        case K3M_DL_ENV:
            r->list->words.w0 = (op == K3M_DL_PRIM ? G_SETPRIMCOLOR : G_SETENVCOLOR) << 24;
            count = 0;
            for (int i = 0; i < 3; ++i)
                count = count << 8 | Model_Tree(r, ASK_COLOR + i * 16, 4, 4);
            r->list->words.w1 = count << 8 | 0xff;
            r->list++;
            break;
        case K3M_DL_PART:
            count = Model_Number(r, ASK_COUNT, ASK_COUNT_TOP, 0);
            Model_Triangles(r, count);
            Model_Batches(r, count);
            break;
        default:
            same = kCommands;
            for (u32 i = 0; i < op; ++i)
                same += 1 + 2 * same[0];
            memcpy(r->list, same + 1, same[0] * sizeof(Gfx));
            if (op == K3M_DL_TEXTURE || op == K3M_DL_TEXTURE_BIG)
                r->list->words.w1 = (u32)textures + Model_Tree(r, ASK_TEXTURE, 5, 0) * MODEL_TEXTURE;
            r->list += same[0];
            break;
        }
    }
    while (op != K3M_DL_END);

    Model_Normals(r);
    for (s32 i = 0; i < sent; ++i)
    {
        n = r->vertices[*(u16*)vtx[i].v.cn].n;
        vtx[i].v.flag = 0;
        vtx[i].v.cn[0] = n[0];
        vtx[i].v.cn[1] = n[1];
        vtx[i].v.cn[2] = n[2];
        vtx[i].v.cn[3] = 0xff;
    }
    Chaos_TempFree();
    return 1;
}
