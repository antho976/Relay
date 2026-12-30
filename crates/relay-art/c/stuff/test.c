// The special surfaces by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test all            every ready stuff, leaf, water and cover, all tiles, persons and beasts and what they wear, painted on one thread and on
//                       eight: the same to the last bit; it prints a number of what came out, which has to be the same for every compiler
//   test fields <n>     n coats put together at random from the tables of the recipe's own types, turned into what paints, and painted
//   test spoilt <n>     n models (.glb), pictures and shapes with bytes and numbers spoilt: read or passed over, and no memory touched but their own
//   test race <n>       n threads that paint with one shelf of scans and of tiles
// run: all
// run: fields 40
// run: spoilt 3000
// run: moved
// threads: race 4
#include "stuff/said.h"
#include "stuff/coats.h"
#include "stuff/doc.h"
#include "stuff/files.h"
#include "stuff/leafage.h"
#include "stuff/looks.h"
#include "stuff/nature.h"
#include "stuff/stuff.h"
#include "stuff/water.h"
#include "stuff/work.h"
#include "stuff/course.h"
#include "stuff/own.h"
#include "stuff/plank.h"
#include "model/npz.h"
#include "stuff/sewn.h"
#include "paint/again.h"
#include "paint/bake.h"
#include "call/call.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static void *room(Mem *m, size_t n) { size_t cap = 0; return mem_grow(m, NULL, &cap, n ? n : 1, 1); }

// ------------------------------------------------------------------ a model: blocks, a post, a ball and two sheets sewn together

typedef struct { V3s at; Tris tris; Ids mat, part; Floats sewn; } Shaped;
static void quad(Mem *m, Shaped *s, V3 a, V3 b, V3 c, V3 d, uint32_t mat, uint32_t part, float sewn) {
    uint32_t k = (uint32_t)s->at.n;
    PUSH(m, s->at, a); PUSH(m, s->at, b); PUSH(m, s->at, c); PUSH(m, s->at, d);
    PUSH(m, s->tris, (Tri){{k, k + 1, k + 2}}); PUSH(m, s->tris, (Tri){{k, k + 2, k + 3}});
    for (int i = 0; i < 2; i++) { PUSH(m, s->mat, mat); PUSH(m, s->part, part); PUSH(m, s->sewn, sewn); }
}
static void block(Mem *m, Shaped *s, V3 at, V3 r, uint32_t mat, uint32_t part) {
    for (int k = 0; k < 3; k++) for (int side = -1; side < 2; side += 2) {
        V3 n = v3(0.f, 0.f, 0.f), u = n, v = n;
        n.c[k] = r.c[k] * (float)side; u.c[(k + 1) % 3] = r.c[(k + 1) % 3] * (float)side; v.c[(k + 2) % 3] = r.c[(k + 2) % 3];
        V3 o = add(at, n);
        quad(m, s, sub(sub(o, u), v), sub(add(o, u), v), add(add(o, u), v), add(sub(o, u), v), mat, part, 0.f);
    }
}
static void post(Mem *m, Shaped *s, V3 at, float r, float high, uint32_t mat, uint32_t part) {
    for (int i = 0; i < 16; i++) {
        float a = (float)i / 16.f * 6.2831855f, b = (float)(i + 1) / 16.f * 6.2831855f;
        V3 p = add(at, v3(cosf(a) * r, 0.f, -sinf(a) * r)), q = add(at, v3(cosf(b) * r, 0.f, -sinf(b) * r)), up = v3(0.f, high, 0.f);
        quad(m, s, p, q, add(q, up), add(p, up), mat, part, 0.f);
    }
}
enum { SLOTS = 4, SIDE = 96 };
typedef struct { Mem mem; Mesh mesh; Layout layout; Model model; Ids faces; float marks; } Shape_;
static Shape_ *shape(Mem *m) {
    Shape_ *o = room(m, sizeof *o);
    Shaped s = {0};
    block(m, &s, v3(0.f, 0.f, 0.f), v3(0.3f, 0.2f, 0.02f), 0, 0);
    block(m, &s, v3(0.8f, 0.f, 0.f), v3(0.1f, 0.2f, 0.12f), 1, 1);
    post(m, &s, v3(-0.7f, -0.2f, 0.f), 0.07f, 0.5f, 1, 2);
    quad(m, &s, v3(0.f, 0.5f, 0.f), v3(0.2f, 0.5f, 0.f), v3(0.2f, 0.8f, 0.f), v3(0.f, 0.8f, 0.f), 2, 3, 1.f);
    quad(m, &s, v3(0.2f, 0.5f, 0.f), v3(0.4f, 0.5f, 0.05f), v3(0.4f, 0.8f, 0.05f), v3(0.2f, 0.8f, 0.f), 2, 3, 2.f);
    block(m, &s, v3(0.f, 1.2f, 0.f), v3(0.08f, 0.12f, 0.1f), 3, 4);
    o->mesh = mesh_of_tris(m, s.at, s.tris);
    Data d = {.kind = OF_U32, .u32 = s.mat};
    mesh_set(m, &o->mesh, "mat", BY_FACE, &d);
    d.u32 = s.part;
    mesh_set(m, &o->mesh, "part", BY_FACE, &d);
    d = (Data){.kind = OF_F32, .f32 = s.sewn};
    mesh_set(m, &o->mesh, "sewn", BY_FACE, &d);
    Floats edge = {0};
    for (size_t i = 0; i < s.at.n; i++) PUSH(m, edge, (float)(i % 5) / 4.f);
    d.f32 = edge;
    mesh_set(m, &o->mesh, "mark:edge", BY_POINT, &d);
    Flags on = {0};
    Floats dense = {0};
    for (size_t f = 0; f < faces_of(&o->mesh); f++) { PUSH(m, on, 1); PUSH(m, dense, 1.f); }
    o->layout = uv_unwrap(m, &o->mesh, on, (UvAsk){.size = SIDE, .margin = 2}, dense, 1);
    d = (Data){.kind = OF_V2, .v2 = o->layout.uv};
    mesh_set(m, &o->mesh, "uv", BY_CORNER, &d);
    o->model = bake_model(m, &o->mesh, &o->layout, bake_tangents(m, &o->mesh, o->layout.uv));
    size_t twice;
    o->faces = bake_raster(m, &o->layout, SIDE, 2, 1, &twice);
    return o;
}

// ------------------------------------------------------------------ what the parts that make bodies hand in, made up

static PeltLie lie(const void *of, V3 q, V3 n) { (void)of; return (PeltLie){q.c[1], -n.c[1], q.c[0], q.c[2], q.c[1] - 0.5f}; }
static V3 as_it_is(const void *of, V3 q) { (void)of; return q; }
static void leather(const void *of, V3 q, float out[2]) { (void)of; out[0] = q.c[0]; out[1] = q.c[1]; }
static float across(const void *of, V3 q) { (void)of; return q.c[0]; }
static float coat_at(const void *of, V3 q, V3 at) { (void)of; return q.c[1] * at.c[0]; }
static void lock(const void *laid, V3 p, V3 n, float long_, float out[5]) { const float *k = laid; for (int i = 0; i < 5; i++) out[i] = p.c[i % 3] * n.c[1] * k[i] + long_; }
static void scale(const void *laid, V3 p, V3 n, float out[4]) { const float *k = laid; for (int i = 0; i < 4; i++) out[i] = p.c[i % 3] * n.c[2] * k[i]; }
static const Pelt PELT = {.lie = lie, .of_place = as_it_is, .leather = leather, .ear_deep = across, .in_ear = across, .at_eye = as_it_is, .in_eye = across, .coat_at = coat_at, .between = across, .lock = lock, .scale = scale, .nap = scale,
    .size = 0.8f, .ear_out = {{0.f, 0.f, 1.f}}, .ball = 0.02f, .fang = 0.03f, .ear = 0.1f, .eye = 0.02f, .lids = 0.03f, .toed = true, .toe = 0.02f, .kind = "wolf"};
static Pelt second;
static const Pelt *pelt_of(const void *b, const RBeast *of) { (void)b; return of->of && recipe_is(of->of->kind, "cat") ? &second : &PELT; }
static const void *strewn(const void *b, Mem *m, const RBeast *of, PeltRow row, V3s at, Tris tris, Floats px, unsigned threads) {
    (void)b; (void)of; (void)threads;
    float *k = room(m, 5 * sizeof *k);
    for (int i = 0; i < 5; i++) k[i] = (float)row + (tris.n ? AT(at, AT(tris, 0).v[0]).c[0] : 0.f) + (px.n ? AT(px, 0) : 0.f);
    return k;
}
static float chart_in(const void *of, size_t chart, const Round *at) { (void)of; return 0.01f - at->w[chart % 3] * 0.02f; }
static float chart_on(const void *of, size_t chart, float far, float px) { (void)of; (void)chart; return far > px ? 1.f : 0.f; }
static void marks_run(const void *of, V3s p, V3s n, float px, float (*out)[MARKED_SAYS]) { (void)of; for (size_t i = 0; i < p.n; i++) for (int k = 0; k < MARKED_SAYS; k++) out[i][k] = AT(p, i).c[k % 3] * AT(n, i).c[1] + px; }
static const Marked *marked_of(const void *b, const RHideMarks *of) { (void)of; return b; }

typedef struct { Mem mem; GrainShelf *tiles; ScanShelf *scans; GrowthGround *ground; Marked marked; StuffKit kit; } Kit;
static void kit_up(Kit *k) {
    memset(k, 0, sizeof *k);
    mem_open(&k->mem);
    Mem *m = &k->mem;
    second = PELT;
    second.size = 0.3f;
    k->tiles = room(m, sizeof *k->tiles);
    grain_open(k->tiles);
    k->scans = scan_open(m);
    // A head as a ball of the size of one, in centimetres.
    GrowthHead h = {0};
    for (int i = 0; i < 12; i++) for (int j = 0; j < 24; j++) {
        V3 c[4];
        for (int q = 0; q < 4; q++) { float a = (float)(i + (q == 1 || q == 2)) / 12.f * 3.1415927f, b = (float)(j + (q > 1)) / 24.f * 6.2831855f; c[q] = v3(sinf(a) * cosf(b) * 8.f, 6.f + cosf(a) * 11.f, sinf(a) * sinf(b) * 9.f); }
        PUSH(m, h.tris, (Tri3){{c[0], c[2], c[1]}}); PUSH(m, h.over, (Tri3){{c[0], c[2], c[1]}});
        PUSH(m, h.tris, (Tri3){{c[0], c[3], c[2]}}); PUSH(m, h.over, (Tri3){{c[0], c[3], c[2]}});
    }
    for (int i = 0; i < 5; i++) { h.low[i] = v3(1.5f + (float)i, 8.f, 8.f); h.high[i] = v3(1.5f + (float)i, 9.f, 8.f); }
    k->ground = growth_ground(m, &h, 1);
    k->marked = (Marked){.s = 1.f, .charts = 2, .within = chart_in, .cover = chart_on, .run = marks_run};
    for (int i = 0; i < 60; i++) { MarkedHere x = {.way = v3((float)(i % 3) - 1.f, 1.f, 0.f)}; for (int j = 0; j < 8; j++) x.is[j] = (float)(i % (j + 2)) / 8.f; PUSH(m, k->marked.skin, x); }
    k->kit = (StuffKit){.scans = k->scans, .tiles = k->tiles, .ground = k->ground, .bodies = &k->marked, .marked = marked_of, .pelt = pelt_of, .strew = strewn};
}
static void kit_down(Kit *k) { scan_close(k->scans); grain_close(k->tiles); mem_close(&k->mem); }

// ------------------------------------------------------------------ painted

static void rays(void *of, Field *f) { Fields *w = ((void **)of)[0]; Mem *m = ((void **)of)[1]; if (f->is >= F_AO && f->is <= F_BESIDE && f->is != F_BESIDE) PUSH(m, *w, *f); }
/// The first coats on one material and the others on the rest; on so many threads.
static uint64_t painted(Mem *m, const Shape_ *s, const RLayers *of[SLOTS], const RLayers *over, const Kit *k, unsigned threads) {
    static const char *const NAMES[SLOTS] = {"Block", "Post", "Cloth", "Head"};
    PaintAsk ask = {.model = &s->model, .faces = s->faces, .side = SIDE, .margin = 4, .grained = true, .grain = s->layout.said.density, .shaded = true, .shade = {.is = F_AO, .a = 0.1}};
    Coats coats[SLOTS + 1] = {{0}};
    Fields wanted = {0};
    PUSH(m, wanted, ask.shade);
    void *see[2] = {&wanted, m};
    for (int i = 0; i <= SLOTS; i++) {
        const RLayers *l = i < SLOTS ? of[i] : over;
        if (l) coats[i] = stuff_coats(m, l, &k->kit);
        for (size_t j = 0; j < coats[i].n; j++) EACH_FIELD(&coats[i].p[j], f) field_each((Field *)(uintptr_t)f, rays, see);
        if (i == SLOTS) { for (size_t j = 0; j < coats[i].n; j++) PUSH(m, ask.over, &coats[i].p[j]); break; }
        Slot slot = {.is = l != NULL};
        for (size_t j = 0; j < coats[i].n; j++) PUSH(m, slot.coats, &coats[i].p[j]);
        PUSH(m, ask.layers, slot);
        PUSH(m, ask.names, NAMES[i]);
    }
    Probes probes = bake_probes(m, &s->model, NULL, wanted, 64, threads);
    Stuffs ways = stuff_ways(&k->kit);
    Done done = paint_all(m, &ask, probes, &ways, threads);
    uint64_t h = 1469598103934665603u;
    for (size_t i = 0; i < done.files.n; i++) h = hashed(h, done.files.p[i].png.p, done.files.p[i].png.n);
    for (size_t i = 0; i < done.notes.n; i++) h = hashed(h, done.notes.p[i], strlen(done.notes.p[i]));
    paint_done(done.painted);
    return h;
}
static uint64_t both(const Shape_ *s, const RLayers *of[SLOTS], const RLayers *over, const Kit *k, const char *what, int i) {
    uint64_t h[2];
    for (int t = 0; t < 2; t++) { Mem m; mem_open(&m); h[t] = painted(&m, s, of, over, k, t ? 8 : 1); mem_close(&m); }
    if (h[0] != h[1]) { printf("%s %d: another picture on eight threads\n", what, i); exit(1); }
    return h[0];
}

// ------------------------------------------------------------------ coats at random, from the tables of a recipe's types

static const char *one_of(uint32_t *s, const char *const *of, uint32_t n) { return of[next(s) % n]; }
#define ONE_OF(s, ...) one_of(s, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static const char *band(uint32_t *s) { return ONE_OF(s, "line", "beads", "rope", "key", "wave", "vine", "knot", "leaves", "chevron", "lozenge", "arches", "runes", "dots"); }
static void design(uint32_t *s, Mem *m, RDesign *d) {
    if (next(s) % 3) *d = (RDesign){.fill = {true, recipe_words(ONE_OF(s, "filigree", "vine", "scales", "lattice", "rays", "knot", "damask", "flutes", "plain"))}};
    for (uint32_t n = next(s) % 4; n; n--) { Text t = recipe_words(band(s)); PUSH(m, d->border, t); }
    if (next(s) % 2) { Text t = recipe_words(ONE_OF(s, "sun", "rose", "cross", "star", "lily", "eye", "moon", "knot")); d->centre.is = true; d->centre.v = t; }
    d->line = 0.002 + real(s) * 0.003;
    d->size = 0.03 + real(s) * 0.05;
    d->wide = 0.008 + real(s) * 0.01;
    d->gap = real(s) * 0.006;
    d->high = real(s) * 2. - 1.;
    d->seed = next(s) % 999;
    if (next(s) % 4 == 0) { Text t = recipe_words(band(s)); d->spine.is = true; d->spine.v.a = t; d->spine.v.b = 0.006 + real(s) * 0.02; }
    d->every = next(s) % 6 == 0;
}
static _Thread_local bool on_face;                         // hairs are drawn on a face: one ten thousand kilometres off is stopped at, and by right
/// What a face is drawn by has no metres that a head has not: a stroke 10,000 km off gives up, and no recipe can say one.
static bool on_a_face;
static double some(uint32_t *s) {
    static const double OF[8] = {0., 0.0005, 0.002, 0.01, 0.05, 0.3, 1., -0.4};
    uint32_t k = next(s) % 40;
    if (k < 24) return OF[k % 8];
    if (k == 24) return on_face ? 1. : on_a_face ? 0.3 : 1e7;
    return real(s) * (k % 2 ? 1. : 0.05);
}
static void any(uint32_t *s, Mem *m, const Way *w, void *to, int deep, const char *name) {
    uint8_t *at = to;
    if (w == recipe_way_RDesign()) { design(s, m, to); return; }
    if (w == recipe_way_RHumanFace()) {
        *(RHumanFace *)to = (RHumanFace){.at = v3(0.f, 1.2f, 0.f), .cm = 0.011f, .eye = v3(0.03f, 1.22f, 0.08f), .ball = 0.012f, .lid = 0.015f, .open = v3(0.3f, 0.4f, 0.3f), .tilt = 0.1f, .lips = {{0.008f, 0.01f}}, .nose = v3(0.f, 1.19f, 0.11f), .nose_wide = 0.016f,
            .cheek = v3(0.04f, 1.19f, 0.07f), .ear = v3(0.08f, 1.2f, 0.f), .ear_size = 0.03f, .chin = v3(0.f, 1.1f, 0.09f), .hinge = v3(0.06f, 1.16f, 0.f), .jaw = 0.02f, .iris = 0.006f};
        RHumanFace *f = to;
        for (int i = 0; i < 2; i++) f->mouth.c[i] = v3(0.02f * (float)i, 1.14f, 0.1f);
        for (int i = 0; i < 4; i++) PUSH(m, f->brow, v3(0.01f + 0.012f * (float)i, 1.245f, 0.09f));
        return;
    }
    if (w == recipe_way_RDrawn() && !on_face) { on_face = true; any(s, m, w, to, deep, name); on_face = false; return; }
    if (w == recipe_way_RVisage() && !on_a_face) { on_a_face = true; any(s, m, w, to, deep, name); on_a_face = false; return; }
    switch (w->is) {
        // No hair is longer than the call that asks for it lets it be.
        case WAY_F64: { double x = some(s); if (!strncmp(name, "long", 4)) x = least(x, 30.); memcpy(to, &x, sizeof x); return; }
        case WAY_F32: { float x = (float)some(s); memcpy(to, &x, sizeof x); return; }
        case WAY_UINT: case WAY_INT: { uint32_t x = next(s); at[0] = (uint8_t)(!strcmp(name, "axis") ? x % 3 : !strcmp(name, "flat") ? x % 2 : !strcmp(name, "octaves") ? 1 + x % 6 : x % 50); return; }
        case WAY_BOOL: at[0] = next(s) % 2 == 1; return;
        case WAY_TEXT: { Text t = recipe_words(!strcmp(name, "of") ? ONE_OF(s, "bark", "cobble", "slate", "moss", "nothing") : ONE_OF(s, "edge", "low", "nowhere", "")); memcpy(to, &t, sizeof t); return; }
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP: for (size_t i = 0; i < w->n; i++) any(s, m, w->parts[i].of(), at + w->parts[i].at, deep, w->is == WAY_STRUCT || w->is == WAY_FIELDS ? w->parts[i].name : name); return;
        case WAY_ENUM: case WAY_WORDS: {
            uint32_t k = next(s) % (uint32_t)w->n;
            // Deep down only what holds no other.
            if (w == recipe_way_RField() && deep > 3) k = next(s) % 2 ? FIELD_NOISE : FIELD_AXIS;
            memcpy(to, &k, sizeof k);
            if (w->is == WAY_ENUM && w->parts[k].of) any(s, m, w->parts[k].of(), at + w->parts[k].at, deep + 1, w == recipe_way_RField() && k == FIELD_AXIS ? "axis" : w == recipe_way_RField() && k == FIELD_FLAT ? "flat" : name);
            return;
        }
        case WAY_LIST: {
            const Way *of = w->of();
            size_t n = 2 + next(s) % 3, cap = 0;
            uint8_t *p = mem_grow(m, NULL, &cap, n, of->size);
            for (size_t i = 0; i < n; i++) any(s, m, of, p + i * of->size, deep + 1, name);
            Bytes l = {p, n, cap};
            memcpy(to, &l, sizeof l);
            return;
        }
        // The recipe's reader lets no size through that is none.
        case WAY_ROW:
            for (size_t i = 0; i < w->n; i++) {
                if (w == recipe_way_D2() && !strcmp(name, "size")) { double x = 0.05 + real(s) * 0.3; memcpy(at + i * sizeof x, &x, sizeof x); } else any(s, m, w->of(), at + i * w->of()->size, deep, name);
            }
            return;
        case WAY_MAY: if (next(s) % 3 == 0) return; // fall through
        case WAY_BOX: { void *p = room(m, w->of()->size); any(s, m, w->of(), p, deep, name); memcpy(to, &p, sizeof p); return; }
        case WAY_OPT: if (next(s) % 2) return; at[0] = 1; any(s, m, w->of(), at + w->v, deep, name); return;
        case WAY_LATER: case WAY_KEYED: case WAY_MADE: return;
        case WAY_JSON: case WAY_JSON_MAP: case WAY_XF: case WAY_MAP: give_up("a coat has none of these");
    }
}
static int fields(unsigned n) {
    Kit k;
    kit_up(&k);
    Mem m;
    mem_open(&m);
    const Shape_ *sh = shape(&m);
    uint64_t h = 0;
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 7919 + 5;
        Mem own;
        mem_open(&own);
        RLayers all[SLOTS] = {{0}};
        const RLayers *of[SLOTS];
        for (int j = 0; j < SLOTS; j++) {
            for (uint32_t c = 1 + next(&s) % 3; c; c--) {
                RLayer l;
                memset(&l, 0, sizeof l);
                any(&s, &own, recipe_way_RLayer(), &l, 0, "");
                if (l.grain.is) l.grain.v.a = (uint8_t)(l.grain.v.a % GRAIN_TILES);
                PUSH(&own, all[j], l);
            }
            of[j] = &all[j];
        }
        if (getenv("SAY")) { Text t = call_json_text(&own, recipe_way_RLayers(), &all[0]); printf("%u %.*s\n", i, (int)(t.n < 3000 ? t.n : 3000), t.p); fflush(stdout); }
        h = h * 31 + both(sh, of, i % 3 ? NULL : &all[0], &k, "fields", (int)i);
        mem_close(&own);
    }
    mem_close(&m);
    kit_down(&k);
    printf("%u pictures of coats put together at random, %016llx\n", n, (unsigned long long)h);
    return 0;
}

// ------------------------------------------------------------------ all that is ready

static bool a_skin(void *of, Mem *m, const LooksPlain *how, RLayers *out) { (void)of; looks_leathery(m, how->scale, out); return true; }
static LooksPerson person(const RHumanFace *f) {
    LooksPerson p = {.masc = 0.6, .weight = 0.5, .age = 50., .old = 0.5f, .brow_of = 0.5f, .brow_full = 0.5f, .own = 7, .trunk = true, .face = f, .scale = 1.f, .hand = v3(0.7f, 1.2f, 0.f), .lowerarm = v3(0.45f, 1.3f, 0.f), .upperarm = v3(0.2f, 1.4f, 0.f), .thigh = v3(0.1f, 0.9f, 0.f),
        .calf = v3(0.1f, 0.5f, 0.f), .foot = v3(0.1f, 0.1f, 0.f), .ball = v3(0.1f, 0.02f, 0.1f), .neck = v3(0.f, 1.5f, 0.f), .pelvis = v3(0.f, 1.f, 0.f), .spine = v3(0.f, 1.1f, 0.f)};
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 3; j++) p.finger[i][j] = v3(0.75f + 0.03f * (float)j, 1.2f, 0.02f * (float)i);
        for (int j = 0; j < 4; j++) { p.digits[i].at[j] = v3(0.75f + 0.03f * (float)j, 1.2f, 0.02f * (float)i); p.sole.toes[i][j] = v3(0.05f + 0.02f * (float)i, 0.02f, 0.1f + 0.02f * (float)j); }
        p.digits[i].nail = v3(0.f, 1.f, 0.f);
        p.digits[i].thick = 0.008f;
    }
    p.palm.wrist = p.hand; p.palm.side = v3(0.f, 0.f, 1.f); p.palm.along = v3(1.f, 0.f, 0.f); p.palm.up = v3(0.f, 1.f, 0.f); p.palm.k = 1.f;
    p.sole.ankle = p.foot; p.sole.k = 1.f;
    return p;
}
static uint64_t mats_painted(const Shape_ *s, const RTextMats *of, const Kit *k, const char *what, int i) {
    uint64_t h = 0;
    for (size_t j = 0; j < of->n; j += SLOTS) {
        const RLayers *l[SLOTS] = {NULL};
        for (size_t q = 0; q < SLOTS && j + q < of->n; q++) l[q] = &of->p[j + q].b.layers;
        h = h * 31 + both(s, l, NULL, k, what, i);
    }
    return h;
}
static int all(void) {
    Kit k;
    kit_up(&k);
    Mem m;
    mem_open(&m);
    const Shape_ *s = shape(&m);
    uint64_t h = 0;
    grain_ready(k.tiles, ~(uint64_t)0 >> (64 - GRAIN_TILES), 8);
    for (uint32_t i = 1; i < GRAIN_TILES; i++) { const GrainDrawn *d = grain_drawn(k.tiles, i); h = hashed(h, &d->size, sizeof d->size); }
    // 44 threads a tile: where 64 pixels cannot hold them they are gone, and not there as 20 wider ones.
    {
        const GrainDrawn *d = grain_drawn(k.tiles, (uint32_t)grain_number("cordura"));
        double was[2] = {0., 0.};
        for (int i = 0; i < 2; i++) { const size_t n = (size_t)PLOT >> (2 + i); for (size_t j = 0; j < n * n; j++) { const double x = (double)d->copies[2 + i][j].c[0] - 128.; was[i] += x * x / (double)(n * n); } }
        if (was[0] < 400. || was[1] > 20.) { printf("a weave's copies: %g and %g\n", was[0], was[1]); return 1; }
    }
    Bytes array = {0};
    grain_array(&m, k.tiles, 8, &array);
    h = hashed(h, array.p, array.n);
    for (int i = 0; i < NATURE_KINDS; i++) {
        RLayers one = {0};
        NatureLook look = {.age = 0.5, .scale = 1., .seed = 3};
        if (!nature_layers(&m, recipe_words(nature_names[i]), &look, &one)) { printf("%s is not there\n", nature_names[i]); return 1; }
        const RLayers *of[SLOTS] = {&one, &one, NULL, &one};
        h = h * 31 + both(s, of, NULL, &k, "ready ground", i);
    }
    static const double SEAMS[2] = {0.004, 0.01};
    RLayers cloth = {0};
    SewnWork work = {.thread = d3(0.6, 0.5, 0.3), .thick = 0.001, .length = 0.003, .gap = 0.001, .wide = 0.001, .seams = SEAMS, .rows = 2, .second = 0.004, .pucker = 0.001, .size = 0.02, .pale = d3(0.5, 0.5, 0.6), .much = 0.5};
    sewn_coats(&m, &work, d3(0.1, 0.1, 0.2), &cloth);
    const RLayers *sewn[SLOTS] = {NULL, &cloth, &cloth, NULL};
    h = h * 31 + both(s, sewn, NULL, &k, "sewn cloth", 0);
    RHumanFace face;
    memset(&face, 0, sizeof face);
    uint32_t seed = 1;
    any(&seed, &m, recipe_way_RHumanFace(), &face, 0, "");
    for (int i = 0; i < 3; i++) {
        LooksPerson p = person(&face);
        p.scanned = i == 1;
        p.caged = i == 2;
        LooksSkin look = {.skin = d3(0.5, 0.3, 0.2), .eyes = d3(0.1, 0.2, 0.3), .hair = d3(0.1, 0.05, 0.02), .blush = 0.5, .stubble = 0.5, .freckles = 0.5, .scalp = 0.4, .rough = 0.5, .under = d3(0.5, 0.5, 0.5), .top = true, .quilted = i == 0, .seed = 5};
        RTextMats mats = {0};
        LooksHelp help = {.skin = a_skin};
        if (!looks_person(&m, &p, &look, &help, &mats)) { printf("no coats for a person\n"); return 1; }
        h = h * 31 + mats_painted(s, &mats, &k, "a person", i);
    }
    static const char *const BEASTS[10] = {"wolf", "horse", "dragon", "lion", "sheep", "elephant", "crocodile", "cow", "turtle", "frog"};
    for (int i = 0; i < 10; i++) {
        LooksBeast b = {.kind = recipe_words(BEASTS[i]), .height = 0.8, .fur = 0.5, .ear = 0.1f, .old = 0.3f, .ball = 0.02f, .whisk = 0.5f, .claws = 0.5f, .foot = i == 1 || i == 4 || i == 7 ? LOOKS_HOOF : i == 2 ? LOOKS_TALON : LOOKS_PAW, .horned = i == 2, .winged = i == 2, .brush = true};
        const char *const *coats = looks_coats(b.kind);
        LooksPelt look = {.coat = recipe_words(coats && coats[0] ? coats[0] : ""), .pattern = recipe_words(looks_patterns[i % 8]), .seed = 3};
        for (int j = 0; j < 5; j++) PUSH(&m, look.marks, recipe_words(looks_beast_marks[j]));
        RTextMats mats = {0};
        looks_beast(&m, &b, &look, &mats);
        h = h * 31 + mats_painted(s, &mats, &k, "a beast", i);
    }
    for (int i = LEAF_SPRUCE; i <= LEAF_FALLEN; i++) { Bytes two[2] = {{0}}; leaf_pictures(&m, (Leafage)i, d3(0.1, 0.2, 0.05), d3(0.3, 0.2, 0.05), two); for (int j = 0; j < 2; j++) h = hashed(h, two[j].p, two[j].n); }
    for (int i = 0; i < STUFF_KINDS; i++) { RStuff one; if (!stuff_like(recipe_words(stuff_names[i]), &one)) { printf("%s is not there\n", stuff_names[i]); return 1; } }
    for (int i = 0; i < WATER_KINDS; i++) { WaterReady w; if (!water_ready(recipe_words(water_names[i]), &w)) { printf("%s is not there\n", water_names[i]); return 1; } h = hashed(h, &w.color, sizeof w.color); }
    mem_close(&m);
    kit_down(&k);
    printf("all that is ready, %016llx\n", (unsigned long long)h);
    return 0;
}

// ------------------------------------------------------------------ spoilt

static StuffGuess guess(void *of, Text name) { (void)of; return (StuffGuess){{0.5f, 0.4f, 0.3f}, (float)(name.n % 2), 0.5f, 0.f}; }
static bool winged(void *of, const RBeastRecipe *b) { (void)of; (void)b; return false; }
static Bytes spoilt(Mem *m, uint32_t *s, const uint8_t *p, size_t n) {
    Bytes out = {0};
    bytes_put(m, &out, p, n);
    for (uint32_t k = 1 + next(s) % 6; k; k--) { size_t at = next(s) % (next(s) % 2 && n > 64 ? 64 : n); uint8_t x = (uint8_t)next(s); out.p[at] = x; }
    if (next(s) % 3 == 0) out.n = next(s) % n;
    return out;
}
static Bytes a_glb(Mem *m) {
    static const char JSON[] = "{\"asset\":{\"version\":\"2.0\"},\"materials\":[{\"name\":\"Glass\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1,1]}},{\"name\":\"Leaf\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"COLOR_0\":1},\"material\":0}]}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},{\"bufferView\":1,\"componentType\":5121,\"count\":3,\"type\":\"VEC4\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12}],\"buffers\":[{\"byteLength\":48}]}";
    size_t n = (sizeof JSON - 1 + 3) / 4 * 4;
    uint32_t head[5] = {0x46546c67, 2, (uint32_t)(12 + 8 + n + 8 + 48), (uint32_t)n, 0x4e4f534a}, two[2] = {48, 0x004e4942};
    Bytes out = {0};
    bytes_put(m, &out, head, sizeof head);
    bytes_put(m, &out, JSON, sizeof JSON - 1);
    while (out.n < 20 + n) PUSH(m, out, ' ');
    bytes_put(m, &out, two, sizeof two);
    uint8_t none[48] = {0};
    bytes_put(m, &out, none, sizeof none);
    return out;
}
/// The marks of what the wind moves go from one colour into two pairs of UVs: each begins at a multiple of four in its view, and the second reads what stood
/// two bytes on.
static int moved(void) {
    Mem m;
    mem_open(&m);
    Bytes glb = a_glb(&m), out = {0};
    RStuffs of = {0};
    RStuff one;
    Json j;
    JsonWrong w;
    if (!stuff_like(recipe_words("ivy"), &one)) return 1;
    one.name = recipe_words("Glass");
    PUSH(&m, of, one);
    StuffHelp help = {.guess = guess, .winged = winged};
    stuff_dressed(&m, glb.p, glb.n, &of, &help, &out);
    uint32_t n;
    memcpy(&n, out.p + 12, sizeof n);
    if (!json_read(&m, out.p + 20, n, &j, &w)) return 1;
    const Json *a = json_get(json_at(json_get(json_at(json_get(&j, "meshes"), 0), "primitives"), 0), "attributes");
    uint64_t from[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        uint64_t at = 0, view = 0, off = 0, begins = 0, stride = 0;
        if (!json_u64(json_get(a, k ? "TEXCOORD_2" : "TEXCOORD_1"), &at)) { printf("no marks\n"); return 1; }
        const Json *x = json_at(json_get(&j, "accessors"), at);
        json_u64(json_get(x, "byteOffset"), &off);
        json_u64(json_get(x, "bufferView"), &view);
        const Json *v = json_at(json_get(&j, "bufferViews"), view);
        json_u64(json_get(v, "byteOffset"), &begins);
        json_u64(json_get(v, "byteStride"), &stride);
        if (off % 4 || stride % 4) { printf("TEXCOORD_%d begins at %zu in its view\n", k + 1, (size_t)off); return 1; }
        from[k] = begins + off;
    }
    if (from[1] != from[0] + 2) { printf("the second marks are elsewhere\n"); return 1; }
    mem_close(&m);
    printf("marks at %zu and %zu\n", (size_t)from[0], (size_t)from[1]);
    return 0;
}
static int spoil(unsigned n) {
    Mem m;
    mem_open(&m);
    Bytes glb = a_glb(&m);
    RStuffs of = {0};
    for (int i = 0; i < 2; i++) { RStuff one; if (!stuff_like(recipe_words(i ? "ivy" : "glass"), &one)) return 1; one.name = recipe_words(i ? "Leaf" : "Glass"); PUSH(&m, of, one); }
    StuffHelp help = {.guess = guess, .winged = winged};
    Bytes good = {0};
    stuff_dressed(&m, glb.p, glb.n, &of, &help, &good);
    uint64_t h = hashed(0, good.p, good.n);
    size_t read = 0;
    uint8_t px[32 * 32 * 4];
    for (size_t i = 0; i < sizeof px; i++) px[i] = (uint8_t)(i * 7 % 61);
    const Bytes picture = paint_png(&m, px, 32, 32, 6, false);
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 7919 + 11;
        Mem own;
        mem_open(&own);
        // Leaves are drawn anew each time: seldom.
        RStuffs some_ = of;
        if (i % 200) some_.n = 1;
        Bytes b = spoilt(&own, &s, glb.p, glb.n), out = {0};
        stuff_dressed(&own, b.p, b.n, &some_, &help, &out);
        h = hashed(h, out.p, out.n);
        Wrong w;
        Bytes png = i % 8 ? spoilt(&own, &s, picture.p, picture.n) : picture, grain = {0};
        read += grain_file(&own, png.p, png.n, 0.01f, 1.f, &grain, &w) && grain.n != png.n;
        h = hashed(h, grain.p, grain.n);
        // A shape whose numbers are none, or far too large.
        if (i % 20 == 0) {
            const Shape_ *sh = shape(&own);
            Mesh bad = mesh_copy(&own, &sh->mesh);
            for (int k = 0; k < 4; k++) { size_t v = next(&s) % bad.at.n; uint32_t c = next(&s) % 3, how = next(&s) % 4; bad.at.p[v].c[c] = how == 0 ? NAN : how == 1 ? INFINITY : how == 2 ? 1e30f : -1e30f; }
            Flags on = {0};
            for (size_t f = 0; f < faces_of(&bad); f++) PUSH(&own, on, 1);
            Planks p = planks_of(&own, &bad, on);
            for (uint32_t f = 0; f < faces_of(&bad); f += 3) { const Plank *q = plank_get(&p, f); if (q) { Board o = plank_at(q, bad.at.p[f], v3(0.f, 1.f, 0.f), 0.1); h = hashed(h, &o.seed, sizeof o.seed); } }
            Courses c = courses_of(&own, &bad, 5);
            for (size_t j = 0; j < c.n; j++) course_at(&c.p[j], bad.at.p[j], v3(0.f, 0.f, 1.f), 0.2f, 0.1f);
            Seams *seams = sewn_seams(&own, &bad);
            if (seams) for (uint32_t f = 0; f < faces_of(&bad); f++) { float w3[3] = {0.3f, 0.3f, 0.4f}; sewn_near(seams, sewn_place(seams, f, w3)); }
        }
        mem_close(&own);
    }
    mem_close(&m);
    printf("%u files and shapes spoilt, %zu read all the same, %016llx\n", n, read, (unsigned long long)h);
    return 0;
}

// ------------------------------------------------------------------ many at once

typedef struct { const Shape_ *s; const Kit *k; uint64_t out; } Racer;
static void *racer(void *of) {
    Racer *r = of;
    Mem m;
    mem_open(&m);
    uint32_t s = 77;
    RLayers all_[SLOTS] = {{0}};
    const RLayers *l[SLOTS];
    for (int j = 0; j < SLOTS; j++) {
        NatureLook look = {.age = 0.5, .scale = 1., .seed = next(&s)};
        nature_layers(&m, recipe_words(nature_names[j * 3]), &look, &all_[j]);
        l[j] = &all_[j];
    }
    r->out = painted(&m, r->s, l, NULL, r->k, 4);
    grain_ready(r->k->tiles, 0xff0, 2);
    mem_close(&m);
    return NULL;
}
static int race(unsigned n) {
    Kit k;
    kit_up(&k);
    Mem m;
    mem_open(&m);
    const Shape_ *s = shape(&m);
    pthread_t t[32];
    Racer r[32];
    if (n > 32) n = 32;
    for (unsigned i = 0; i < n; i++) { r[i] = (Racer){s, &k, 0}; if (pthread_create(&t[i], NULL, racer, &r[i])) return 1; }
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (unsigned i = 1; i < n; i++) if (r[i].out != r[0].out) { printf("two threads painted two pictures\n"); return 1; }
    mem_close(&m);
    kit_down(&k);
    printf("%u at once, %016llx\n", n, (unsigned long long)r[0].out);
    return 0;
}

/// Three things painted by one list of coats and one of sets, as effect(bursts=) leaves them: each gets its own glow and its own set.
static int torn(void) {
    Mem m;
    mem_open(&m);
    RTexture whole = {.size = 512, .margin = 2};
    static const char *const names[3] = {"Drum", "Glass", "Cap"};
    for (int i = 0; i < 3; i++) {
        RTextMat x = {.a = recipe_words(names[i])};
        do PUSH(&m, x.b.layers, (RLayer){.level = 1.}); while (x.b.layers.n < x.b.layers.cap);
        PUSH(&m, whole.mats, x);
    }
    do { RTexSet set = {.name = recipe_words("Own"), .size = 64}; PUSH(&m, whole.sets, set); } while (whole.sets.n < whole.sets.cap);
    const size_t coats = whole.mats.p[0].b.layers.n, sets = whole.sets.n;
    RTexture each[3] = {whole, whole, whole};
    RRecipe r = {0};
    for (int i = 0; i < 3; i++) {
        RAssetRecipe a = {.name = recipe_words("SM_Drum"), .texture = &each[i]};
        for (int k = 0; k < 3; k++) PUSH(&m, a.parts, (RPart){.mat = recipe_words(names[k])});
        PUSH(&m, r.assets, a);
    }
    RStuffs of = {0};
    PUSH(&m, of, (RStuff){.name = recipe_words("Drum"), .glow = {true, d3(1., 0.1, 0.)}});
    PUSH(&m, of, (RStuff){.name = recipe_words("Glass"), .glass = 1.});
    StuffHelp help = {.guess = guess, .winged = winged};
    RSpan at;
    Text why;
    bool good = stuff_settle(&m, &r, &of, &help, &at, &why);
    for (int i = 0; i < 3; i++) good = good && each[i].mats.p[0].b.layers.n == coats + 1 && each[i].mats.p[0].b.layers.p[coats].glow && each[i].sets.n == sets + 1 && each[i].sets.p[sets].mats.n == 1;
    good = good && each[0].mats.p != each[1].mats.p && each[0].sets.p != each[1].sets.p && each[1].mats.p[0].b.layers.p != each[2].mats.p[0].b.layers.p;
    mem_close(&m);
    if (!good) printf("what was torn from one thing is not painted as each of its own\n");
    return !good;
}

/// Two beasts in one stuff each have their own hide, however many there are.
static int hides(void) {
    Kit k;
    kit_up(&k);
    Mem m;
    mem_open(&m);
    const Shape_ *s = shape(&m);
    uint64_t h[4];
    static RBeastRecipe all[4][6];
    for (int two = 0; two < 4; two++) {
        const int beasts = two < 2 ? 2 : 6;
        RLayers l = {0};
        for (int i = 0; i < beasts; i++) {
            RField *is = room(&m, sizeof *is);
            memset(is, 0, sizeof *is);
            is->is = FIELD_PELT;
            all[two][i] = (RBeastRecipe){.kind = recipe_words(two % 2 && i == beasts - 1 ? "cat" : "wolf"), .seed = (uint32_t)i};
            is->pelt.of = (RBeast){.of = &all[two][i]};
            is->pelt.is_ = PELT_IS_ALONG;
            RLayer x;
            memset(&x, 0, sizeof x);
            x.rough = is;
            PUSH(&m, l, x);
        }
        const RLayers *of[SLOTS] = {&l, &l, &l, &l};
        h[two] = both(s, of, NULL, &k, "hides", two);
    }
    mem_close(&m);
    kit_down(&k);
    const bool same = h[0] == h[1] || h[2] == h[3];
    if (same) printf("a second beast has the first one's hide\n");
    return same;
}
/// A cut that goes on for ever, or lies nowhere, ends.
static int cuts(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    enum { WIDE = 16 };
    GrainMarks marks = {0}; Ids faces = {0}, piece = {0}, slot = {0}; Floats large = {0};
    for (int i = 0; i < WIDE * WIDE; i++) PUSH(m, faces, 0u);
    for (int i = 0; i < WIDE * WIDE / 4; i++) PUSH(m, marks, ((GrainMark){{1, 1}, 255}));
    PUSH(m, piece, 0u); PUSH(m, slot, 0u); PUSH(m, large, 1.f);
    GrainRuns runs = {0};
    PUSH(m, runs.across, 0); PUSH(m, runs.end, 0.f); PUSH(m, runs.close, 1.f); PUSH(m, runs.turn, ((GrainTurn){{0, 0, 0}}));
    static const float FAR[] = {1e30f, INFINITY, NAN};
    for (int i = 0; i < 3; i++) PUSH(m, runs.cuts, ((GrainCut){{{0.f, 0.f}}, {{FAR[i], 0.f}}, {{0.f, 1.f}}}));
    Bytes out = {0};
    Wrong w;
    const bool good = grain_compose(m, marks, faces, WIDE, &runs, piece, slot, large, 4, false, 1, &out, &w);
    mem_close(m);
    if (!good) printf("no small picture: %s\n", w.why);
    return !good;
}
// ------------------------------------------------------------------ paint of a maker's own
enum { OWN = 64 };
/// A square a metre wide whose picture has red going across and a height going down it; one more turned to the side; and what is refused.
static bool amiss(bool is, const char *what) { if (is) printf("%s\n", what); return is; }
static int own(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    static const float TRI[2][3][3] = {{{0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {1.f, 1.f, 0.f}}, {{0.f, 0.f, 0.f}, {1.f, 1.f, 0.f}, {0.f, 1.f, 0.f}}};
    static const float UV[2][3][2] = {{{0.f, 1.f}, {1.f, 1.f}, {1.f, 0.f}}, {{0.f, 1.f}, {1.f, 0.f}, {0.f, 0.f}}};
    static uint8_t red[OWN][OWN][3];
    static float high[OWN][OWN];
    static uint16_t mask[OWN][OWN];
    for (int y = 0; y < OWN; y++) for (int x = 0; x < OWN; x++) { red[y][x][0] = (uint8_t)(x * 4); high[y][x] = (float)y * 1e-4f; mask[y][x] = import_half(y < OWN / 2 ? 1.f : .25f); }
    const ImportArray of[] = {{.name = "tri", .p = (const uint8_t *)TRI, .rows = 2, .deep = 3, .each = 3, .kind = 'f', .size = 4}, {.name = "uv", .p = (const uint8_t *)UV, .rows = 2, .deep = 3, .each = 2, .kind = 'f', .size = 4},
        {.name = "color", .p = (const uint8_t *)red, .rows = OWN, .deep = OWN, .each = 3, .kind = 'u', .size = 1}, {.name = "height", .p = (const uint8_t *)high, .rows = OWN, .deep = OWN, .each = 1, .kind = 'f', .size = 4},
        {.name = "mask", .p = (const uint8_t *)mask, .rows = OWN, .deep = OWN, .each = 1, .kind = 'f', .size = 2},
        {.name = "clear", .p = (const uint8_t *)mask, .rows = OWN, .deep = OWN, .each = 1, .kind = 'f', .size = 2}};
    const Bytes b = import_npz_of(m, of, 6), bare = import_npz_of(m, of, 2);
    const OwnBytes none[OWN_KINDS] = {{0}};
    Why why;
    int bad = 0;
    bad |= amiss(!own_is(b.p, b.n) || own_is("PK", 2), "own paint is not known as what it is");
    const OwnFile *f = own_read(m, (OwnBytes){b.p, b.n}, none, .001, 2, &why);
    if (!f) { printf("own paint: %s\n", why); return 1; }
    bad |= amiss(own_read(m, (OwnBytes){bare.p, bare.n}, none, .001, 2, &why) || !why || !strstr(why, "it has no picture"), "places without a picture are taken");
    // What an agent's own pictures are wrong in, each told with what mends it.
    {
        static float hot[OWN][OWN][3], deep[OWN][OWN], none_[OWN][OWN];
        for (int y = 0; y < OWN; y++) for (int x = 0; x < OWN; x++) { for (int k_ = 0; k_ < 3; k_++) hot[y][x][k_] = (float)(x * 4); deep[y][x] = 3.f; none_[y][x] = y == 2 && x == 38 ? NAN : .001f; }
        const struct { ImportArray is; const char *says; } NO[] = {
            {{.name = "color", .p = (const uint8_t *)hot, .rows = OWN, .deep = OWN, .each = 3, .kind = 'f', .size = 4}, "floats go from 0 to 1, or .astype(np.uint8) for 0 to 255"},
            {{.name = "color", .p = (const uint8_t *)hot, .rows = 3, .deep = OWN, .each = OWN, .kind = 'f', .size = 4}, "np.moveaxis(a, 0, -1) puts them last"},
            {{.name = "height", .p = (const uint8_t *)deep, .rows = OWN, .deep = OWN, .each = 1, .kind = 'f', .size = 4}, "it is in metres, .002 for two millimetres"},
            {{.name = "height", .p = (const uint8_t *)none_, .rows = OWN, .deep = OWN, .each = 1, .kind = 'f', .size = 4}, "the first at row 2, column 38"}};
        for (size_t i = 0; i < sizeof NO / sizeof *NO; i++) {
            const ImportArray all_[] = {of[0], of[1], NO[i].is};
            const Bytes no = import_npz_of(m, all_, 3);
            bad |= amiss(own_read(m, (OwnBytes){no.p, no.n}, none, .001, 2, &why) || !why || !strstr(why, NO[i].says), NO[i].says);
        }
        const ImportArray lone[] = {of[2]};
        const Bytes no = import_npz_of(m, lone, 1);
        bad |= amiss(!own_is(no.p, no.n) || own_read(m, (OwnBytes){no.p, no.n}, none, .001, 2, &why) || !why || !strstr(why, "it has no `tri` and `uv`"), "pictures without places are not told what they lack");
    }
    Batch at;
    batch_open(&at);
    const float wide_ = (float)OWN;
    at.px = 1.f / wide_;
    for (int i = 0; i < 9; i++) { PUSH(&at.mem, at.p, v3(((float)(i * 7) + .5f) / wide_, 1.f - ((float)(i * 6) + .5f) / wide_, .0002f)); PUSH(&at.mem, at.n, v3(0.f, 0.f, 1.f)); }
    float c[27], h[9], k[9], r[9], see[9];
    own_run(f, OWN_IS_COLOR, &at, c, 27); own_run(f, OWN_IS_HEIGHT, &at, h, 9); own_run(f, OWN_IS_MASK, &at, k, 9); own_run(f, OWN_IS_ROUGH, &at, r, 9);
    own_run(f, OWN_IS_CLEAR, &at, see, 9);
    for (int i = 0; i < 9; i++) bad |= amiss(see[i] != k[i], "how clear it is lies elsewhere than it was painted");
    for (int i = 0; i < 9; i++) {
        const float s = (float)(i * 28) / 255.f, is = s <= .04045f ? s / 12.92f : powf((s + .055f) / 1.055f, 2.4f);
        bad |= amiss(fabsf(c[i * 3] - is) > 1e-3f || c[i * 3 + 1] != 0.f || fabsf(h[i] - (float)(i * 6) * 1e-4f) > 2e-6f || fabsf(k[i] - (i * 6 < OWN / 2 ? 1.f : .25f)) > 1e-3f || r[i] != .6f, "own paint lies elsewhere than it was painted");
    }
    batch_close(&at);
    // The same square moved by less than a look would show, and by more.
    for (int i = 0; i < 2; i++) {
        V3s p = {0}; Tris t = {0};
        for (int j = 0; j < 6; j++) { const float *q = TRI[j / 3][j % 3]; PUSH(m, p, v3(q[0], q[1], q[2] + (i ? .02f : .001f))); }
        PUSH(m, t, ((Tri){{0, 1, 2}})); PUSH(m, t, ((Tri){{3, 4, 5}}));
        const Mesh now = mesh_of_tris(m, p, t);
        const char *no = own_apart(m, f, &now, (Flags){0}, 2);
        bad |= amiss(i ? !no || !strstr(no, "20.0 mm") : no != NULL, "whether a model is another than was painted");
    }
    mem_close(m);
    return bad;
}
// ------------------------------------------------------------------ small marks
enum { LAWN = 121 };
/// What marks are at every millimetre of a board 12 cm wide with a wall standing on it, on so many threads.
static Floats marked_at(Mem *m, const Mesh *board, V3s up, const RField *f, unsigned threads, float cell) {
    StuffKit kit = {0};
    const Stuffs ways = stuff_ways(&kit);
    const Field is = stuff_field(m, f, &kit), *of[1] = {&is};
    Floats out = {0};
    paint_numbers(m, board, (Marks){0}, up, of, 1, cell, &ways, threads, &out);
    return out;
}
static float board_at(const Floats *f, double x, double y) { return AT(*f, (size_t)lround((y + .06) * 1000.) * LAWN + (size_t)lround((x + .06) * 1000.)); }
static int marks(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    V3s at = {0}, up = {0};
    Tris tris = {0};
    for (int y = 0; y < LAWN; y++) for (int x = 0; x < LAWN; x++) { PUSH(m, at, v3((float)(x - 60) * .001f, (float)(y - 60) * .001f, 0.f)); PUSH(m, up, v3(0.f, 0.f, 1.f)); }
    for (uint32_t y = 0; y + 1 < LAWN; y++) for (uint32_t x = 0; x + 1 < LAWN; x++) { const uint32_t a = y * LAWN + x; PUSH(m, tris, ((Tri){{a, a + 1, a + LAWN + 1}})); PUSH(m, tris, ((Tri){{a, a + LAWN + 1, a + LAWN}})); }
    // A lid over one corner, which a lens above sees and the board under it does not get.
    const uint32_t k = (uint32_t)at.n;
    static const float LID[4][2] = {{.03f, .03f}, {.06f, .03f}, {.06f, .06f}, {.03f, .06f}};
    for (int i = 0; i < 4; i++) { PUSH(m, at, v3(LID[i][0], LID[i][1], .02f)); PUSH(m, up, v3(0.f, 0.f, 1.f)); }
    PUSH(m, tris, ((Tri){{k, k + 1, k + 2}})); PUSH(m, tris, ((Tri){{k, k + 2, k + 3}}));
    const Mesh board = mesh_of_tris(m, at, tris);
    int bad = 0;
    // One ring 20 mm across: 1 on the middle of its groove, nothing in its middle, nothing beside it.
    RPunches one = {.shape = PUNCH_RING, .wide = .004, .soft = .5};
    PUSH(m, one.at, ((RLineOn){.is = LINE_ON_NEAR, .near = {{0., 0., .01}}}));
    PUSH(m, one.size, ((D2){{.02, .02}}));
    RField f = {.is = FIELD_PUNCH, .punch = {&one, PUNCH_IS_CUT}};
    Floats v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, .008, 0.) > .95f && board_at(&v, 0., -.008) > .95f), "a ring is not cut where its groove is");
    bad |= amiss(board_at(&v, 0., 0.) != 0.f || board_at(&v, .015, 0.) != 0.f, "a ring is cut where it is not");
    // The same with a quarter of it open behind, pointing along +X.
    one.shape = PUNCH_SCALE; one.gap = 90.;
    PUSH(m, one.dir, d3(1., 0., 0.));
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, .008, 0.) > .95f && board_at(&v, -.008, 0.) == 0.f), "a scale is open on the wrong side");
    f.punch.is_ = PUNCH_IS_IN;
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(board_at(&v, 0., 0.) != 1.f || board_at(&v, .012, 0.) != 0.f, "what is within a mark");
    // Strewn over the half of the board with x > 0: none on the other, all of that covered, no two nearer than was asked.
    RPunches many = {.shape = PUNCH_DOT, .soft = .5, .uneven = .3, .seed = 7, .every = {{.006, .006}}};
    PUSH(m, many.size, ((D2){{.005, .005}}));
    RField ball = {.is = FIELD_BALL, .ball = {.at = {{.03, -.03, 0.}}, .r = {{.025, .025, .025}}}};
    RField within = {.is = FIELD_STEP, .step = {&ball, 1.01, 1.}};
    many.on = &within;
    f = (RField){.is = FIELD_PUNCH, .punch = {&many, PUNCH_IS_EACH}};
    v = marked_at(m, &board, up, &f, 1, .0005f);
    const Floats w = marked_at(m, &board, up, &f, 8, .0005f);
    bad |= amiss(memcmp(v.p, w.p, v.n * 4) != 0, "others on eight threads");
    size_t in = 0, out = 0;
    Floats seen = {0};
    for (size_t i = 0; i < v.n; i++) if (v.p[i] > 0.f) {
        bool had = false;
        for (size_t j = 0; j < seen.n && !had; j++) had = seen.p[j] == v.p[i];
        if (!had) PUSH(m, seen, v.p[i]);
        if (len(sub(at.p[i], v3(.03f, -.03f, 0.f))) < .029f) in++; else out++;
    }
    // The ball has 1963 mm2; packed as tightly as can be, one takes 31 of them, and loosely 60.
    bad |= amiss(out || seen.n < 1963 / 60 || seen.n > 1963 / 28, "as many over a place as lie there");
    if (bad) printf("%zu marks, %zu in, %zu out\n", seen.n, in, out);
    // Three rows along a line, and what turns them across it.
    RPunches rows = {.shape = PUNCH_CUT, .soft = .5, .every = {{.01, .01}}, .rows = 3};
    PUSH(m, rows.size, ((D2){{.008, .004}}));
    RLineOns line = {0};
    PUSH(m, line, ((RLineOn){.is = LINE_ON_NEAR, .near = {{-.05, -.03, 0.}}}));
    PUSH(m, line, ((RLineOn){.is = LINE_ON_NEAR, .near = {{.05, -.03, 0.}}}));
    PUSH(m, rows.along.a, line);
    f = (RField){.is = FIELD_PUNCH, .punch = {&rows, PUNCH_IS_CUT}};
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, -.05, -.03) > .9f && board_at(&v, 0., -.03) > .9f && board_at(&v, .005, -.04) > .9f && board_at(&v, -.005, -.02) > .9f), "rows along a line");
    bad |= amiss(board_at(&v, .005, -.03) != 0.f || board_at(&v, 0., -.05) != 0.f, "marks between the rows");
    PUSH(m, rows.turn, 90.);
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, 0., -.027) > .3f) || board_at(&v, .003, -.03) != 0.f, "marks turned across a line");
    // Through a lens straight above, a pixel a millimetre: up in it is +Y. The lid hides the board under it, and pixels beside the board show nothing.
    const RFieldSeen lens = {.right = {{1., 0., 0.}}, .up = {{0., 1., 0.}}, .back = {{0., 0., 1.}}, .from = {{0., 0., 1.}}, .f = 1000., .middle = {{500., 500.}}, .soft = 1.};
    RFieldSeen s = lens;
    D2s all = {0};
    static const double WHOLE[4][2] = {{430., 430.}, {570., 430.}, {570., 570.}, {430., 570.}};
    for (int i = 0; i < 4; i++) PUSH(m, all, ((D2){{WHOLE[i][0], WHOLE[i][1]}}));
    PUSH(m, s.loops, all);
    f = (RField){.is = FIELD_SEEN, .seen = s};
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, 0., 0.) > .99f && board_at(&v, .05, -.05) > .99f) || board_at(&v, .045, .045) != 0.f || !(AT(v, k) > .9f), "what a photograph shows");
    RPunches px = {.shape = PUNCH_DOT, .soft = .2};
    PUSH(m, px.size, ((D2){{.01, .01}}));
    static const double PX[3][2] = {{480., 520.}, {900., 500.}, {480., 480.}};
    for (int i = 0; i < 3; i++) PUSH(m, px.at, ((RLineOn){.is = LINE_ON_SEEN, .seen = {{{0., 0., 1.}}, {{(PX[i][0] - 500.) / 1000., -(PX[i][1] - 500.) / 1000., -1.}}, {{PX[i][0], PX[i][1]}}}}));
    f = (RField){.is = FIELD_PUNCH, .punch = {&px, PUNCH_IS_CUT}};
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, -.02, -.02) > .9f && board_at(&v, -.02, .02) > .9f) || board_at(&v, .02, .02) != 0.f, "marks at pixels of a photograph");
    px.both = 1;
    v = marked_at(m, &board, up, &f, 1, .0005f);
    bad |= amiss(!(board_at(&v, .02, .02) > .9f && board_at(&v, -.02, .02) > .9f), "their like in a mirror");
    mem_close(m);
    return bad;
}
/// What is seen through and has a picture with alpha fades by it: it is not cut out.
static int faded(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    #define TOLD(text) ({ Json j_; JsonWrong w_; const char *t_ = (text); json_read(m, t_, strlen(t_), &j_, &w_) ? stuff_doc(m, &j_) : stuff_doc_none(m); })
    const char *was = "";
    for (int i = 0; i < 2; i++) {
        Doc *said = TOLD(i ? "{\"extras\": {\"relay\": {}}, \"alphaMode\": \"BLEND\", \"pbrMetallicRoughness\": {\"baseColorFactor\": [1, 1, 1, 0.4]}}" : "{\"extras\": {\"relay\": {}}, \"pbrMetallicRoughness\": {\"baseColorFactor\": [1, 1, 1, 1]}}");
        Doc *painted = TOLD("{\"alphaMode\": \"MASK\", \"pbrMetallicRoughness\": {}}");
        const Doc *mode = stuff_doc_get(stuff_over(m, said, painted), "alphaMode");
        if (!stuff_doc_is(mode, JSON_TEXT) || mode->n != (i ? 5 : 4) || memcmp(mode->text, i ? "BLEND" : "MASK", mode->n)) was = i ? "what fades is cut out" : "what is cut out fades";
    }
    if (*was) puts(was);
    mem_close(m);
    return *was != 0;
}
int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "marks")) return marks() || own();
    if (n > 1 && !strcmp(arg[1], "all")) return faded() || torn() || hides() || cuts() || marks() || own() || all();
    if (n > 2 && !strcmp(arg[1], "fields")) return fields((unsigned)atoi(arg[2]));
    if (n > 1 && !strcmp(arg[1], "moved")) return moved();
    if (n > 2 && !strcmp(arg[1], "spoilt")) return spoil((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}
