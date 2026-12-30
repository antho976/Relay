// A picture's things, materials and lights put on the card, as wgsl/base.wgsl has them. The C of src/render/gpu/load.rs.
//
// Whoever adds something to a scene that a picture shows has to teach it to the programs, or have it refused here in words, so that the
// processor draws the picture and none is wrong in silence. The Rust no longer compiles then (`named`); here the sizes of what a scene is
// made of are held to what they were when this was written.
#include "gpu/in.h"

typedef struct { float rows[3][4]; uint32_t id[4], twin[4]; } Inst;
LIST(Inst, Insts);
typedef struct { uint32_t pos, vert, normal, uv, color, mat, order, first, mats, second, pad[2]; } Geo;
LIST(Geo, Geos);
typedef struct {
    V3 color; float alpha; V3 emit; float metal; V3 absorb; float rough; V3 sheen; float soft; V3 wear; float coat; V3 dirt; float coat_rough;
    float glass, ior, shine, over;
    uint32_t flags; float cut, bumpy; uint32_t group;
    uint32_t pics[4], table; float table_ior; uint32_t grain; float grain_by;
    V3 other; uint32_t cover, water, strips, soft_on, back;
} Mat;
LIST(Mat, Mats);
typedef struct { V3 at; uint32_t kind; V3 glow; uint32_t flags; V3 a; float r; V3 b; float inner; V3 n; float outer, area; uint32_t gobo; float wide; uint32_t fire; } Lamp;
LIST(Lamp, LampList);
_Static_assert(sizeof(Inst) == 80 && sizeof(Geo) == 48 && sizeof(Mat) == 192 && sizeof(Lamp) == 96, "as base.wgsl has them");
_Static_assert(sizeof(Thing) == 160 && sizeof(Material) == 584 && sizeof(Light) == 136 && sizeof(Eye) == 116 && sizeof(Shot) == 64 && sizeof(Haze) == 80 && sizeof(HazeLayer) == 56 && sizeof(Puff) == 72,
    "there is more to a scene than the card's programs know: teach them, or have `gpu_load` refuse what has it, and only then change this");     // a material's Live is settled for the moment before it comes here (ask/draw.c)

/// Something that glows: which material, its light, its faces with the thing they are of, and each place a corner of one that goes about
/// comes by.
LIST(Edge, Pairs);
typedef struct { size_t mat; V3 glow; Lits lit; Pairs at; V3s far; Group group; } Glow;
LIST(Glow, Glows);
/// One tree to be grown over a mesh: its lists, and how many of its faces need no asking.
typedef struct { GpuKey key; uint32_t points, pos, index, faces, first; } Plan;
LIST(Plan, Plans);
typedef struct { GpuKey key; uint32_t inst; uint8_t mask; } Stands;
LIST(Stands, Standing);
/// A list on the card and what is in it; `at` GPU_NONE: it is not there.
typedef struct { uint32_t at; GpuKey key; } Laid;

typedef struct {
    GpuCard *c; const GpuJob *job; Mem *m, *notes; GpuLoaded *out;
    Insts insts; Geos geos; Mats mats; Plans plans; Standing trees; Glows glows;
    bool asks; uint32_t tri, twins; uint64_t tiles; size_t lamps;
} Loading;

static V3 or_none(MaybeV3 a) { return a.is ? a.at : v3(0.f, 0.f, 0.f); }
/// How a light lies on the card.
static Lamp lamp(const Light *l) {
    const float pi = 3.14159274f;
    Lamp o = {.at = l->at, .glow = l->glow, .flags = (uint32_t)l->seen | (uint32_t)l->ghost << 1, .kind = (uint32_t)l->kind};
    switch (l->kind) {
        case LIGHT_RECT: o.a = l->a; o.b = l->b; o.n = l->n; o.area = 4.f * len(l->a) * len(l->b); o.r = hypotf(len(l->a), len(l->b)); break;
        case LIGHT_DISC: o.r = l->r; o.n = l->n; o.area = pi * l->r * l->r; break;
        case LIGHT_BALL: o.r = l->r; o.area = pi * l->r * l->r; break;
        case LIGHT_SPOT: {
            V3 side = cross(l->n, v3(0.f, 0.f, 1.f)), a = len(side) < 1e-4f ? v3(1.f, 0.f, 0.f) : unit(side);
            o.r = l->r; o.n = l->n; o.inner = l->inner; o.outer = l->outer; o.area = pi * l->r * l->r;
            o.a = a; o.b = cross(a, l->n);
            o.gobo = (uint32_t)l->gobo;
            break;
        }
        case LIGHT_SUN: o.wide = 1.f - l->edge; break;
        // Which cloud burns there is said once those are on the card.
        case LIGHT_FIRE: break;
    }
    return o;
}
/// How a picture lies on the card, laid as its material lays it.
static uint32_t pic(Loading *w, const MatLaid *l) {
    if (!l->of) return GPU_NONE;
    if (!l->of->wide || !l->of->high) { gpu_no(w->c, "a picture of no size"); return GPU_NONE; }
    Ids o = {0};
    Mem own;
    mem_open(&own);
    put_u(w->m, &o, gpu_list(w->c, picture_whole(&own, l->of), l->of->wide * l->of->high * sizeof(Rgba), NULL));
    mem_close(&own);
    put_u(w->m, &o, (uint32_t)l->of->wide);
    put_u(w->m, &o, (uint32_t)l->of->high);
    for (int k = 0; k < 6; k++) put_f(w->m, &o, l->by[k / 3][k % 3]);
    return gpu_own(w->c, o.p, o.n);
}
static uint32_t bit(bool on, uint32_t b) { return on ? b : 0; }
/// A tile with each smaller copy of it, and behind those how much of its leaning each has lost. `k`: by what it is found again, or NULL.
static uint32_t tile_put(Loading *w, const GpuFine *t, const GpuKey *k) {
    Rgbas all = {0};
    for (size_t i = 0, side = t->side; i < t->copies; i++, side = side > 1 ? side / 2 : 1) for (size_t j = 0; j < side * side; j++) PUSH(w->m, all, t->px[i][j]);
    for (size_t i = 0; i < t->copies; i++) { Rgba x = {{0}}; if (t->lost) memcpy(&x, &t->lost[i], 4); PUSH(w->m, all, x); }
    return k ? gpu_lay(w->c, k, all.p, all.n * sizeof *all.p) : gpu_list(w->c, all.p, all.n * sizeof *all.p, NULL);
}
/// How the fine tiles lie on a set, as grain.wgsl has it, and a bit for each tile that is named.
static uint32_t fine(Loading *w, const GrainAt *a) {
    GpuGrain g;
    const GpuOpens *o = w->job->opens;
    if (!o || !o->grain || !o->grain(o->of, a, &g)) { gpu_no(w->c, "it has fine tiles the card is not told of"); return GPU_NONE; }
    uint32_t at = gpu_list(w->c, g.px, g.side * g.side * 4, NULL);
    for (size_t i = 0; i < g.side * g.side; i++) w->tiles |= (uint64_t)1 << (g.px[i][0] & 63) | (uint64_t)1 << (g.px[i][1] & 63);
    Ids s = {0};
    put_u(w->m, &s, at); put_u(w->m, &s, (uint32_t)g.side); put_f(w->m, &s, g.metres); put_f(w->m, &s, g.strength); put_u(w->m, &s, bit(g.second, 1) | bit(g.rests, 2));
    for (int k = 0; k < 2; k++) {
        const bool is = g.own[k].px != NULL;
        put_u(w->m, &s, is ? tile_put(w, &g.own[k], NULL) : GPU_NONE);
        for (int i = 0; i < 2; i++) put_f(w->m, &s, is ? g.own[k].size[i] : 1.f);
    }
    return gpu_own(w->c, s.p, s.n);
}
static Laid list_of(Loading *w, const void *p, size_t bytes) { Laid l; l.at = gpu_list(w->c, p, bytes, &l.key); return l; }
/// The colour a corner has, its way and so on, one after another: only what the mesh has.
static Laid layer(Loading *w, const Mesh *a, const char *name, uint32_t kind) {
    const Layer *l = mesh_layer(a, name);
    if (!l || l->data.kind != kind) return (Laid){.at = GPU_NONE};
    if (kind == OF_V3) return list_of(w, l->data.v3.p, l->data.v3.n * sizeof(V3));
    if (kind == OF_V2) return list_of(w, l->data.v2.p, l->data.v2.n * sizeof(V2));
    if (kind == OF_U32) return list_of(w, l->data.u32.p, l->data.u32.n * 4);
    return list_of(w, l->data.rgba.p, l->data.rgba.n * sizeof(Rgba));
}
static void world(Loading *w, const World *a, GpuSetup *s) {
    s->world_wide = (uint32_t)a->wide; s->world_high = (uint32_t)a->high; s->world_mean = a->mean; s->world_turn = a->turn;
    if (a->even) { s->flags |= ON_EVEN; s->world_even = a->all; return; }
    s->world_px = gpu_list(w->c, a->px.p, a->px.n * sizeof(V3), NULL);
    s->world_rows = gpu_list(w->c, a->rows.p, a->rows.n * 4, NULL);
    s->world_cols = gpu_list(w->c, a->cols.p, a->cols.n * 4, NULL);
}
static float twice(const Tri3 *t) { return len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
static void note(Loading *w, const char *name, const char *rest) {
    Bytes b = {0};
    bytes_put(w->notes, &b, name, strlen(name));
    bytes_put(w->notes, &b, rest, strlen(rest) + 1);
    PUSH(w->notes, w->out->notes, (const char *)b.p);
}

/// One mesh with its materials, as it is asked about while it is loaded.
typedef struct { const Thing *t; Xf xf; size_t faces, many; const uint32_t *which; } Shape;
static size_t mat_of(const Shape *a, size_t f) { size_t k = a->which ? a->which[f] : 0; return k < a->many ? k : a->many - 1; }
static Tri3 corners(const Shape *a, size_t f) {
    Tri3 o;
    for (size_t k = 0; k < 3; k++) o.p[k] = xf_point(&a->xf, AT(a->t->mesh->at, AT(a->t->mesh->corners, f * 3 + k)));
    return o;
}
/// Whether the faces of one of its materials close: found once for a shape in a place.
static bool closed(Loading *w, const Shape *a, size_t k, const Laid *pos, const Laid *vert, const Laid *mat) {
    struct { char is[8]; GpuKey pos, vert, mat; uint32_t k, many; Xf xf; } said = {.is = "closes", .pos = pos->key, .vert = vert->key, .mat = mat->key, .k = (uint32_t)k, .many = (uint32_t)a->many, .xf = a->xf};
    GpuKey key = gpu_key(&said, sizeof said, NULL, 0);
    uint64_t yes;
    if (gpu_fact(w->c, &key, &yes)) return yes;
    LIST(bool, Bools);
    Tri3s tris = {0};
    Bools own = {0};
    float reach = 0.f;
    for (size_t i = 0; i < a->t->mesh->corners.n; i++) { V3 p = xf_point(&a->xf, AT(a->t->mesh->at, a->t->mesh->corners.p[i])); for (int c = 0; c < 3; c++) reach = mostf(reach, fabsf(p.c[c])); }
    for (size_t f = 0; f < a->faces; f++) { Tri3 t = corners(a, f); if (twice(&t) > 0.f) { PUSH(w->m, tris, t); PUSH(w->m, own, mat_of(a, f) == k); } }
    yes = scene_closes(w->m, tris.p, own.p, tris.n, reach, 1);
    gpu_know(w->c, &key, yes);
    return yes;
}
/// What of a material glows, noted to be aimed for; and what of it is glass that does not close. False: this picture is not for the card.
static bool looked_at(Loading *w, const Shape *a, Materials *own, size_t first, size_t thing, bool goes, const Laid *pos, const Laid *vert, const Laid *mat, bool uv) {
    const Moments *moments = &w->job->moments;
    bool once = !a->t->many.n;
    Ids thin = {0};
    for (size_t k = 0; k < own->n; k++) {
        const Material *o = &AT(*own, k);
        if (o->glass > 0.f && !o->thin && !o->water && !o->lens && !closed(w, a, k, pos, vert, mat)) {
            note(w, o->name, " is glass on a surface that does not close, so it is drawn as a thin pane; close it, or say thin=True");
            PUSH(w->m, thin, (uint32_t)k);
            continue;
        }
        bool any = false;
        if (material_needs_uv(o) && !uv) { for (size_t f = 0; f < a->faces && !any; f++) any = mat_of(a, f) == k; if (any) note(w, o->name, " has a picture and its mesh no UVs: one point of it colours all"); }
        V3 glow = material_mean_emit(o, &w->job->tables->linear);
        if (!(glow.c[0] > 0.f || glow.c[1] > 0.f || glow.c[2] > 0.f)) continue;
        Glow g = {.mat = first + k, .glow = glow};
        uint32_t n = 0;
        for (size_t f = 0; f < a->faces; f++) {
            if (mat_of(a, f) != k) continue;
            Tri3 t = corners(a, f);
            if (twice(&t) > 0.f) { PUSH(w->m, g.lit, (Lit){once ? n++ : 0, t, twice(&t) / 2.f}); PUSH(w->m, g.at, (Edge){{(uint32_t)w->insts.n, (uint32_t)f}}); }
        }
        if (!once) {
            // The processor aims for each lamp of each of them; here they would be met by luck, and leave specks.
            w->lamps += lamp_apart(w->m, g.lit, 256).n * a->t->many.n;
            if (w->lamps > 8) return gpu_no(w->c, "it has %zu lamps and more on things that are there many times", w->lamps);
            continue;
        }
        if (!g.lit.n) continue;
        if (goes) for (size_t i = 0; i < moments->n; i++) {
            const Thing *t = &AT(AT(*moments, i), thing);
            for (size_t j = 0; j < g.at.n; j++) for (size_t c = 0; c < 3; c++) PUSH(w->m, g.far, xf_point(&t->xf, AT(t->mesh->at, AT(t->mesh->corners, g.at.p[j].v[1] * (size_t)3 + c))));
        }
        PUSH(w->m, w->glows, g);
    }
    for (size_t i = 0; i < thin.n; i++) material_as_pane(&AT(*own, thin.p[i]));
    return true;
}
static Mat mat_put(Loading *w, const Material *o) {
    const GpuOpens *opens = w->job->opens;
    Mat a = {.color = o->color, .alpha = o->alpha, .emit = o->emit, .metal = o->metal, .absorb = o->absorb, .rough = o->rough, .sheen = o->sheen, .soft = o->soft, .wear = or_none(o->wear), .coat = o->coat,
        .dirt = or_none(o->dirt), .coat_rough = o->coat_rough, .glass = o->glass, .ior = o->ior, .shine = o->shine, .over = o->over, .cut = o->holes == HOLES_CUT ? o->cut : 0.f, .group = GPU_NONE,
        .other = or_none(o->other), .table = GPU_NONE, .grain = GPU_NONE, .cover = GPU_NONE, .water = GPU_NONE, .strips = o->hair ? o->strips.kind : GPU_NONE, .soft_on = o->soft_on};
    a.pics[0] = pic(w, &o->color_map); a.pics[1] = pic(w, &o->orm_map); a.pics[2] = pic(w, &o->normal_map); a.pics[3] = pic(w, &o->emit_map);
    if (o->clear_map.of && o->glass > 0.f) gpu_no(w->c, "%s is glass whose clearness is painted", o->name);
    if (o->normal_map.of) a.bumpy = o->bump;
    if (o->table) { a.table = gpu_list(w->c, o->table->t, sizeof o->table->t, NULL); a.table_ior = o->table->ior; }
    if (o->grain.of) { a.grain = fine(w, &o->grain); a.grain_by = o->grain.by; }
    if (o->cover) {
        GpuCover of;
        if (opens && opens->cover && opens->cover(opens->of, w->m, o->cover, &of)) a.cover = gpu_cover(w->c, w->m, &of);
        else gpu_no(w->c, "it has a cover the card is not told of");
    }
    if (o->water) {
        GpuWater of;
        if (opens && opens->water && opens->water(opens->of, w->m, o->water, &of)) a.water = gpu_water(w->c, w->m, &of);
        else gpu_no(w->c, "it has water the card is not told of");
    }
    a.flags = (o->holes == HOLES_NONE ? 0 : o->holes == HOLES_CUT ? 1 : 2) | bit(o->thin, 4) | bit(o->tint, 8) | bit(o->wear.is, 16) | bit(o->dirt.is, 32) | bit(o->other.is, 64) | bit(o->water && o->water->falls, 128) |
        bit(material_pane(o), 256) | (uint32_t)o->burns << 9 | bit(o->layered, 2048) | bit(o->lens, 4096);
    for (int k = 0; o->lens && k < 3; k++) a.back |= (uint32_t)roundf(withinf(o->back.c[k], 0.f, 1.f) * 255.f) << (8 * k);
    return a;
}
/// Faces that rays have to ask about lie in a part of the tree of their own: the rest cost no questions. `order` and `index` are the mesh's
/// faces and corners so ordered, `solid` how many need no asking; the tree's name comes of them.
static bool parted(Loading *w, const Shape *a, const Materials *own, const Laid *pos, const Laid *vert, const Laid *mat, uint32_t *order, uint32_t *solid, uint32_t *index, GpuKey *shape) {
    Flags asked = {0};
    bool any = false;
    // Steps of light are laid on the whole picture once it is clean, and hard pixels and lines of ink are the processor's alone.
    for (size_t k = 0; k < own->n; k++) if (own->p[k].bands || own->p[k].ink || own->p[k].color_map.hard) return gpu_no(w->c, "it has a look of its own");
    for (size_t k = 0; k < own->n; k++) { PUSH(w->m, asked, (uint8_t)(own->p[k].holes != HOLES_NONE || own->p[k].glass > 0.f)); any |= asked.p[k]; }
    w->asks |= any;
    if (!any) { *shape = gpu_key(&pos->key, sizeof pos->key, &vert->key, sizeof vert->key); return true; }
    struct { char is[8]; GpuKey vert, mat; } said = {.is = "order", .vert = vert->key, .mat = mat->key};
    GpuKey k = gpu_key(&said, sizeof said, asked.p, asked.n), i;
    uint64_t first = GPU_NONE;
    if (!gpu_there(w->c, &k, order)) {
        Ids all = {0};
        put_to(w->m, &all, GPU_STEP);
        for (int turn = 0; turn < 2; turn++) {
            for (size_t f = 0; f < a->faces; f++) if (AT(asked, mat_of(a, f)) == turn) PUSH(w->m, all, (uint32_t)f);
            if (!turn) all.p[0] = (uint32_t)(all.n - GPU_STEP);
        }
        first = all.p[0];
        *order = gpu_lay(w->c, &k, all.p, all.n * 4);
        uint64_t was;
        if (!gpu_fact(w->c, &k, &was)) gpu_know(w->c, &k, first);
    } else if (!gpu_fact(w->c, &k, &first)) return gpu_no(w->c, "what it knew of a mesh was lost");
    *order += GPU_STEP;
    *solid = (uint32_t)first;
    i = gpu_key("index", 5, &k, sizeof k);
    if (!gpu_there(w->c, &i, index)) {
        Ids all = {0};
        for (int turn = 0; turn < 2; turn++) for (size_t f = 0; f < a->faces; f++) if (AT(asked, mat_of(a, f)) == turn) for (size_t c = 0; c < 3; c++) PUSH(w->m, all, a->t->mesh->corners.p[f * 3 + c]);
        *index = gpu_lay(w->c, &i, all.p, all.n * 4);
    }
    *shape = gpu_key(&pos->key, sizeof pos->key, &i, sizeof i);
    return true;
}
static void rows(float to[3][4], const Xf *xf) { for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) to[r][c] = (float)xf->m[r][c]; }
static bool thing(Loading *w, size_t which) {
    GpuCard *c = w->c;
    const GpuJob *job = w->job;
    const Thing *t = &AT(AT(job->moments, job->moments.n / 2), which);
    const Mesh *a = t->mesh;
    bool once = !t->many.n;
    Shape s = {.t = t, .xf = once ? t->xf : xf_none(), .faces = a->corners.n / 3};
    if (!s.faces) return true;
    if (s.faces > UINT32_MAX) return gpu_no(c, "it has more triangles than can be counted");
    uint32_t goer = 0;
    if (once && job->moments.n > 1 && gpu_goes(&job->moments, which, job->least)) goer = gpu_going_add(c, w->m, &w->out->going, &job->moments, which, (GpuGoer){(uint32_t)w->insts.n, (uint32_t)s.faces, t->seen});
    size_t first = w->mats.n;
    Materials own = {0};
    if (t->mats.n) for (size_t i = 0; i < t->mats.n; i++) PUSH(w->m, own, t->mats.p[i]); else PUSH(w->m, own, material_plain());
    s.many = own.n;
    bool flip = xf_size(&s.xf) < 0.;
    Laid pos = list_of(w, a->at.p, a->at.n * sizeof(V3)), vert = list_of(w, a->corners.p, a->corners.n * 4);
    Laid normal = layer(w, a, "normal", OF_V3), uv = layer(w, a, "uv", OF_V2), second = layer(w, a, "uv_fine", OF_V2), color = layer(w, a, "color", OF_RGBA8), mat = layer(w, a, "mat", OF_U32);
    if (mat.at != GPU_NONE) s.which = mesh_layer(a, "mat")->data.u32.p;
    if (!looked_at(w, &s, &own, first, which, goer > 0, &pos, &vert, &mat, uv.at != GPU_NONE)) return false;
    // Nothing painted: no stain, no wear.
    if (color.at == GPU_NONE) for (size_t i = 0; i < own.n; i++) own.p[i].tint = own.p[i].wear.is = own.p[i].dirt.is = false;
    if (job->hair && once) hair_named(job->hair->named, job->hair->n_named, job->hair->n_kinds, own.p, own.n);
    for (size_t i = 0; i < own.n && gpu_well(c); i++) PUSH(w->m, w->mats, mat_put(w, &own.p[i]));
    if (!gpu_well(c)) return false;
    w->asks |= !t->seen;
    uint32_t order = GPU_NONE, solid = (uint32_t)s.faces, index = vert.at;
    GpuKey shape = {0};
    if (goer) for (size_t i = 0; i < own.n; i++) w->asks |= own.p[i].holes != HOLES_NONE || own.p[i].glass > 0.f;
    else if (!parted(w, &s, &own, &pos, &vert, &mat, &order, &solid, &index, &shape)) return false;
    bool planned = goer || gpu_grown(c, &shape);
    for (size_t i = 0; i < w->plans.n && !planned; i++) planned = !memcmp(&w->plans.p[i].key, &shape, sizeof shape);
    if (!planned) PUSH(w->m, w->plans, (Plan){shape, (uint32_t)a->at.n, pos.at, index, (uint32_t)s.faces, solid});
    uint32_t geo = (uint32_t)w->geos.n, bits = (uint32_t)flip | (uint32_t)t->seen << 1 | (uint32_t)t->subject << 2 | goer << 8;
    size_t from = w->insts.n;
    if (once) { Inst i = {.id = {geo, (uint32_t)first, w->tri, bits}, .twin = {GPU_NONE}}; rows(i.rows, &s.xf); PUSH(w->m, w->insts, i); }
    for (size_t i = 0; i < t->many.n; i++) {
        const Twin *q = &t->many.p[i];
        Xf put;
        for (int k = 0; k < 12; k++) put.m[k / 4][k % 4] = (double)q->xf.m[k / 4][k % 4];
        put = xf_after(&t->xf, &put);
        double d = xf_size(&put);
        // One squashed flat is not there.
        if (fabs(d) < 1e-18 || !isfinite(d)) continue;
        // No recipe mirrors one yet. The processor shades it by its triangles, which then face inwards: not the same picture.
        if (d < 0.) return gpu_no(c, "it has copies that are mirrored");
        w->twins++;
        Inst o = {.id = {geo, (uint32_t)first, w->tri, bits}, .twin = {0, w->twins * 0x85ebca6bu}};
        memcpy(&o.twin[0], &q->tint, 4);
        rows(o.rows, &put);
        PUSH(w->m, w->insts, o);
    }
    PUSH(w->m, w->geos, (Geo){.pos = pos.at, .vert = vert.at, .normal = normal.at, .uv = uv.at, .color = color.at, .mat = mat.at, .order = order, .first = solid, .mats = (uint32_t)own.n, .second = second.at});
    if (!goer) for (size_t i = from; i < w->insts.n; i++) PUSH(w->m, w->trees, (Stands){shape, (uint32_t)i, (uint8_t)(1 | t->seen << 1)});
    if (__builtin_add_overflow(w->tri, (uint32_t)s.faces, &w->tri)) return gpu_no(c, "it has more triangles than can be counted");
    return true;
}
/// What glows is aimed for by its material, the brightest first; past the room there is, a path finds the rest itself.
static size_t groups(Loading *w, GpuSetup *s) {
    size_t n = w->glows.n, room = LIGHT_MOST > w->job->n + 1 ? LIGHT_MOST - w->job->n - 1 : 0;
    for (size_t i = 0; i < n; i++) {
        Glow *g = &w->glows.p[i];
        g->group = light_group(w->m, g->glow, g->lit);
        for (size_t j = 0; j < g->far.n; j++) g->group.reach = mostf(g->group.reach, len(sub(g->far.p[j], g->group.mid)));
    }
    Keyeds keys = {0}, spare = {0};
    for (size_t i = 0; i < n; i++) PUSH(w->m, keys, (Keyed){~((uint32_t)rank(light_power(&w->glows.p[i].group)) ^ 0x80000000u), (uint32_t)i});
    sort_keyed(w->m, &keys, &spare, 1);
    if (n > room) n = room;
    Ids o = {0};
    for (size_t i = 0; i < n; i++) {
        const Glow *g = &AT(w->glows, AT(keys, i).v);
        AT(w->mats, g->mat).group = (uint32_t)i;
        uint32_t tris = gpu_own(w->c, g->at.p, g->at.n * 2), sums = gpu_own(w->c, g->group.sums.p, g->group.sums.n);
        put_v(w->m, &o, g->group.glow); put_f(w->m, &o, g->group.area); put_v(w->m, &o, g->group.mid); put_f(w->m, &o, g->group.reach);
        put_u(w->m, &o, (uint32_t)g->at.n); put_u(w->m, &o, tris); put_u(w->m, &o, sums); put_u(w->m, &o, 0);
    }
    s->groups = gpu_own(w->c, o.p, o.n);
    return n;
}
/// Each fine tile that is named: where it lies, and its two sides.
static uint32_t library(Loading *w) {
    Ids o = {0};
    const GpuOpens *opens = w->job->opens;
    for (int i = 0; w->tiles && i < 63 * 3; i++) put_u(w->m, &o, GPU_NONE);
    for (uint32_t n = 1; n < 64; n++) {
        GpuFine t;
        if (!(w->tiles >> n & 1) || !opens || !opens->tile || !opens->tile(opens->of, n, &t)) continue;
        GpuKey k = gpu_key("tile", 4, &n, 4);
        uint32_t at;
        if (!gpu_there(w->c, &k, &at)) at = tile_put(w, &t, &k);
        AT(o, (n - 1) * 3) = at;
        memcpy(&AT(o, (n - 1) * 3 + 1), t.size, sizeof t.size);
    }
    return gpu_own(w->c, o.p, o.n);
}
/// Trees over what is new, and one over all that stand in the picture.
static bool grow(Loading *w, GpuSetup *s) {
    GpuCard *c = w->c;
    GpuLoaded *out = w->out;
    LIST(VkGrow, Grows);
    Grows all = {0};
    for (size_t i = 0; i < w->plans.n; i++) {
        const Plan *p = &w->plans.p[i];
        VkGrow g = {0};
        for (int k = 0; k < 2; k++) {
            uint32_t many = k ? p->faces - p->first : p->first;
            if (many) g.parts[g.n++] = (VkFaces){.points = p->points, .faces = many, .solid = !k};
        }
        if (!gpu_plant(c, &p->key, g.parts, g.n)) return false;
        PUSH(w->m, all, g);
    }
    if (w->job->hair) { out->haired = true; if (!gpu_combed(c, w->m, w->job->hair, s, &out->hair)) return false; }
    // Hair is the last of all.
    size_t last = w->trees.n + out->going.all.n * out->going.steps;
    if (last >= UINT32_MAX) return gpu_no(c, "it has %zu things", last);
    out->still = w->trees.n;
    out->over = vk_tree(&c->vk, NULL, 0, (uint32_t)last + 1);
    SIZED(w->m, out->puts, last + 1);
    for (size_t i = 0; i < out->puts.n; i++) out->puts.p[i] = (VkPut){0};
    if (out->haired && out->hair.grown && out->hair.parts) out->puts.p[last] = gpu_combed_put(c, &out->hair);
    for (size_t i = 0; i < w->trees.n; i++) {
        const Stands *q = &w->trees.p[i];
        const VkTree *t = gpu_grown(c, &q->key);
        if (!t) give_up("a thing without its tree");
        VkPut *o = &AT(out->puts, i);
        *o = (VkPut){.is = true, .name = q->inst, .mask = q->mask, .tree = t->at};
        memcpy(o->rows, AT(w->insts, q->inst).rows, sizeof o->rows);
    }
    // Where the heap is by now: it lies elsewhere when it had to grow.
    uint64_t heap = c->store.heap.at;
    for (size_t i = 0; i < all.n; i++) {
        const Plan *p = &w->plans.p[i];
        VkGrow *g = &all.p[i];
        g->tree = gpu_grown(c, &p->key);
        for (uint32_t k = 0, from = p->index; k < g->n; from += g->parts[k++].faces * 3) { g->parts[k].at = heap + (uint64_t)p->pos * 4; g->parts[k].corners = heap + (uint64_t)from * 4; }
    }
    if (!gpu_well(c)) return false;
    vk_grow(&c->vk, all.p, all.n);
    vk_grow_over(&c->vk, &out->over, &out->puts);
    vk_send(&c->vk);
    return gpu_well(c);
}

bool gpu_load(GpuCard *c, const GpuJob *job, Mem *m, Mem *notes, GpuLoaded *out) {
    *out = (GpuLoaded){.going = {.steps = (uint32_t)job->moments.n - 1, .lo = {{3.40282347e38f, 3.40282347e38f, 3.40282347e38f}}, .hi = {{-3.40282347e38f, -3.40282347e38f, -3.40282347e38f}}}};
    Loading w = {.c = c, .job = job, .m = m, .notes = notes, .out = out};
    GpuSetup *s = &out->setup;
    if (job->catch_.is) { s->catch_z = job->catch_.z; s->catch_color = job->catch_.color; s->flags |= ON_CATCH; }
    // What is there many times comes after all that is there once, as in scene.c: its own triangles are where they are in the thing itself,
    // and a few lamps on it are left to luck, and nothing of it goes about.
    const Things *mid = &AT(job->moments, job->moments.n / 2);
    for (size_t i = 0; i < job->moments.n; i++) if (AT(job->moments, i).n != mid->n) give_up("moments of not as many things");
    for (int many = 0; many < 2; many++) for (size_t i = 0; i < mid->n; i++) if (!AT(*mid, i).many.n == !many && !thing(&w, i)) return false;
    if (w.insts.n >> 24) return gpu_no(c, "it has %zu things", w.insts.n);
    if (w.mats.n > 65534) return gpu_no(c, "it has %zu materials", w.mats.n);
    if (w.asks) s->flags |= ON_ASKS;
    size_t glow = groups(&w, s);
    LampList lamps = {0};
    for (size_t i = 0; i < job->n; i++) { PUSH(m, lamps, lamp(&job->lights[i])); if (job->lights[i].seen) s->flags |= ON_LIT_SEEN; }
    if (job->n > UINT16_MAX) return gpu_no(c, "it has %zu lights", job->n);
    s->lights = (uint32_t)lamps.n | (uint32_t)glow << 16;
    world(&w, job->world, s);
    s->tiles = library(&w);
    s->table = gpu_list(c, job->tables->shine.t, sizeof job->tables->shine.t, NULL);
    if (!grow(&w, s)) return false;

    gpu_going_told(c, &out->going, s);
    if (out->going.all.n) s->flags |= ON_TRIS_GO | ON_MOVES;
    GpuFires fires = {0};
    if (job->glows) {
        s->glows = gpu_shine(c, m, job->glows, &out->lines, &fires);
        if (gpu_shines_go(job->glows)) s->flags |= ON_GLOWS_GO | ON_MOVES;
    }
    if (!gpu_hang(c, m, job, s, &out->air, &fires)) return false;
    for (size_t i = 0; i < fires.n; i++) AT(lamps, fires.p[i].light).fire = fires.p[i].flame;
    out->insts = gpu_filled(c, ROOM_INSTS, w.insts.p, w.insts.n * sizeof *w.insts.p);
    out->geos = gpu_filled(c, ROOM_GEOS, w.geos.p, w.geos.n * sizeof *w.geos.p);
    out->mats = gpu_filled(c, ROOM_MATS, w.mats.p, w.mats.n * sizeof *w.mats.p);
    out->lamps = gpu_filled(c, ROOM_LAMPS, lamps.p, lamps.n * sizeof *lamps.p);
    return gpu_well(c);
}
