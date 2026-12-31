// Written by hand: of the format it needs one sort of object, curves that are straight between their points, at one moment.
//
// The file is a tree of groups (how many, then where each is) and of data (how long, then the bytes); a place with its highest bit set is data. An
// object is the group of its properties, its children, and what they are called.
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/in.h"
#include "other/blake3/blake3.h"

#define DATA_BIT (1ull << 63)
#define CELL_ 0.006f
#define DEEP_ 3.5f                                              /* how open a strand lies where it is most so: hairs a square millimetre over it. What lies deeper is seen by nobody */
enum { GUIDE = 14, ONES = 256 };                                 // points of a guide a game has at most; strands made at a time

static bool is_of(const Groom *g, const char *const *kinds, size_t n) { for (size_t i = 0; i < n; i++) if (!strcmp(g->kind, kinds[i])) return true; return false; }
static const char *const CHIN[4] = {"beard", "moustache", "goatee", "stubble"}, *const COAT[2] = {"fur", "mane"}, *const EYES[2] = {"brows", "lashes"};
/// How many strands of a groom go into a game: of a head some fifty thousand, and thicker so that they cover as much. By a
/// maker's own numbers all: nothing lies under them, and how many there are was said.
static size_t most_strands(const Groom *g) { return g->own.n ? SIZE_MAX : is_of(g, COAT, 2) ? 200000 : is_of(g, EYES, 2) ? SIZE_MAX : is_of(g, CHIN, 4) ? 27000 : 50000; }
/// How much darker a hair is made for lying alone on a skin, where the engine reckons it among others as pale as itself.
static float alone(const Groom *g) { return is_of(g, EYES, 2) ? 2.25f : is_of(g, CHIN, 4) ? 1.3f : 1.f; }
static float tapered(float u) { return 1.f - 0.75f * ease((u - 0.55f) / 0.45f); }        // render/comb.c's
bool groom_swings(const Groom *g) {
    if (!g->swings) return false;
    for (size_t i = 0; i < g->free.n; i++) if (AT(g->tie, i).c[2] * (1.f - AT(g->free, i)) > 7.f * g->cm) return true;
    return false;
}

// ---- strands that lie under so many others all along that a game may have fewer of them
typedef struct { float x, y, all; } Middle;
LIST(Middle, Middles);
typedef struct { const GroomStrands *s; Map3 much, mid; Floats by; Middles mids; float top; Flags out; } Deep;
static uint32_t cell_of(const Deep *a, V3 p) { return map_get(&a->much, (uint32_t)to_i32(floorf(p.c[0] / CELL_)), (uint32_t)to_i32(floorf(p.c[1] / CELL_)), (uint32_t)to_i32(floorf(p.c[2] / CELL_))); }
static void deep_some(void *of, size_t from, size_t to) {
    const Deep *a = of;
    const size_t n = a->s->n;
    for (size_t i = from; i < to; i++) {
        const V3 *line = SPAN(a->s->at, i * n, n);
        int many = 0;
        for (size_t k = 1; k < 6; k++) {
            const V3 p = line[k * (n - 1) / 5];
            const uint32_t at = map_get(&a->mid, (uint32_t)to_i32(floorf(p.c[2] / 0.02f)), 0, 0);
            if (at == UINT32_MAX) continue;
            const Middle *s = &AT(a->mids, at);
            const V3 out = unit(v3(p.c[0] - s->x / mostf(s->all, 1e-9f), p.c[1] - s->y / mostf(s->all, 1e-9f), 0.12f * ease(1.f - (a->top - p.c[2]) / 0.12f)));
            float sum = -0.f;
            for (int j = 1; j < 8; j++) { const uint32_t c = cell_of(a, add(p, mul(out, CELL_ * ((float)j + 0.5f)))); sum += (c == UINT32_MAX ? 0.f : AT(a->by, c)) * CELL_; }
            many += sum > DEEP_;
        }
        AT(a->out, i) = many >= 4;
    }
}
static Flags deep(Mem *m, const GroomStrands *s, unsigned threads) {
    Mem own;
    mem_open(&own);
    Deep a = {.s = s, .top = -FLT_MAX};
    SIZED(m, a.out, s->which.n);
    for (size_t i = 0; i < s->which.n; i++) {
        const V3 *line = SPAN(s->at, i * s->n, s->n);
        for (size_t j = 0; j + 1 < s->n; j++) {
            // The middle of it at every height: out is away from there.
            const float l = len(sub(line[j + 1], line[j]));
            const V3 mid = mul(add(line[j], line[j + 1]), 0.5f);
            uint32_t c = cell_of(&a, mid);
            if (c == UINT32_MAX) {
                c = (uint32_t)a.by.n;
                map_set(&own, &a.much, (uint32_t)to_i32(floorf(mid.c[0] / CELL_)), (uint32_t)to_i32(floorf(mid.c[1] / CELL_)), (uint32_t)to_i32(floorf(mid.c[2] / CELL_)), c);
                PUSH(&own, a.by, 0.f);
            }
            AT(a.by, c) += l * 2.f * AT(s->wide, i) / (CELL_ * (CELL_ * CELL_));
            const uint32_t high = (uint32_t)to_i32(floorf(mid.c[2] / 0.02f));
            uint32_t h = map_get(&a.mid, high, 0, 0);
            if (h == UINT32_MAX) { h = (uint32_t)a.mids.n; map_set(&own, &a.mid, high, 0, 0, h); PUSH(&own, a.mids, (Middle){0}); }
            Middle *e = &AT(a.mids, h);
            *e = (Middle){e->x + mid.c[0] * l, e->y + mid.c[1] * l, e->all + l};
            a.top = mostf(a.top, mid.c[2]);
        }
    }
    share(s->which.n, ONES, threads, deep_some, &a);
    mem_close(&own);
    return a.out;
}

// ---- guides
static size_t few_of(size_t n) { return least_of(n, GUIDE); }
/// Which point of a guide of `n` the `k`-th a game has is.
static size_t few_at(size_t n, size_t k) { const size_t m = few_of(n); return (k * (n - 1) + (m - 1) / 2) / most_of(m - 1, 1); }
bool groom_guides(Mem *m, const Figure *f, Figure *out) {
    V3s at = {0};
    Hangs skin = {0};
    Tris tris = {0};
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        if (!g->roots.n || !groom_swings(g)) continue;
        for (size_t l = 0; l < g->guides.n / g->n; l++) {
            const V3 *line = SPAN(g->guides, l * g->n, g->n);
            const uint32_t from = (uint32_t)at.n;
            for (size_t j = 0; j < few_of(g->n); j++) {
                const size_t k = few_at(g->n, j);
                const V3 way = sub(line[least_of(k + 1, g->n - 1)], line[most_of(k, 1) - 1]);
                V3 side = cross(way, fabsf(way.c[2]) > 0.8f * len(way) ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f));
                side = mul(len(side) > 0.f ? unit(side) : v3(1.f, 0.f, 0.f), 5e-5f);
                PUSH(m, at, sub(line[k], side));
                PUSH(m, at, add(line[k], side));
                for (int c = 0; c < 2; c++) PUSH(m, skin, AT(g->hang, l * g->n + k));
                const uint32_t v = from + 2 * (uint32_t)j;
                if (j) { PUSH(m, tris, (Tri){{v - 2, v - 1, v}}); PUSH(m, tris, (Tri){{v - 1, v + 1, v}}); }
            }
        }
    }
    if (!tris.n) return false;
    *out = (Figure){.name = rig_words(m, "%s_Guides", f->name), .joints = f->joints, .guest = f->guest, .skin = skin, .mesh = mesh_of_tris(m, at, tris)};
    Data mat = {.kind = OF_U32, .u32 = {0}};
    SIZED(m, mat.u32, tris.n);
    mesh_set(m, &out->mesh, "mat", BY_FACE, &mat);
    PUSH(m, out->mats, "Guides");
    return true;
}

// ---- strands
typedef struct { size_t a, b; } Part;
LIST(Part, Parts);
/// The points of a line that it cannot do without: what lies between two of them is no farther than `off` from straight.
static void needed(Mem *m, const V3 *line, size_t n, float off, Parts *left, Flags *keep) {
    FILL(*keep, 0);
    AT(*keep, 0) = AT(*keep, n - 1) = 1;
    left->n = 0;
    PUSH(m, *left, (Part){0, n - 1});
    while (left->n) {
        const Part p = AT(*left, left->n - 1);
        left->n--;
        if (p.b - p.a < 2) continue;
        const V3 d = sub(line[p.b], line[p.a]);
        const float whole_ = mostf(dot(d, d), 1e-18f);
        size_t at = p.a;
        float most_ = 0.f;
        for (size_t i = p.a + 1; i < p.b; i++) {
            const V3 e = sub(line[i], line[p.a]);
            const float t = withinf(dot(e, d) / whole_, 0.f, 1.f);
            float far = -0.f;
            for (int k = 0; k < 3; k++) far += sq(e.c[k] - d.c[k] * t);
            if (far > most_) { most_ = far; at = i; }
        }
        if (most_ > off * off) { AT(*keep, at) = 1; PUSH(m, *left, (Part){p.a, at}); PUSH(m, *left, (Part){at, p.b}); }
    }
}
/// Of a coat's strands the share a game has, by how long each is: there are the skin's own layers under them, so where it is long a few tufts of
/// thick ones do, and where it is short, on a face, nearly all are there and as fine as they are.
static float thinned(const Groom *g, size_t i) {
    if (g->own.n) return 1.f;
    const GroomRoot *r = &AT(g->roots, i);
    const float long_ = AT(g->tie, r->by[0]).c[2] / g->cm;
    return mix(1.f, 0.32f, ease((long_ - 1.3f) / 3.2f)) * mix(1.f, 0.75f, ease(2.f * r->wide - 1.f));
}
typedef GroomBunch Bunch;
LIST(Bunch, Bunches);
typedef struct { Mem *m; const Groom *g; GroomStrands s; Ids stays; Flags under; Floats shares; float less, more; bool coat; Bunches out; } Bunching;
static V3 unreal(V3 p) { return v3(p.c[0] * 100.f, -p.c[1] * 100.f, p.c[2] * 100.f); }
static void bunch_some(void *of, size_t first, size_t last) {
    const Bunching *a = of;
    const Groom *g = a->g;
    const size_t n = a->s.n;
    const float dark = alone(g);
    Mem own;
    mem_open(&own);
    V3s line = {0}, was = {0};
    Parts left = {0};
    Flags keep = {0};
    SIZED(&own, line, n);
    SIZED(&own, was, n);
    SIZED(&own, keep, n);
    for (size_t one = first; one < last; one++) {
        Bunch b = {0};
        for (size_t q = one * ONES, end = least_of(q + ONES, a->stays.n); q < end; q++) {
            const uint32_t k = AT(a->stays, q), i = AT(a->s.which, k);
            const bool under = AT(a->under, k);
            const float w = AT(a->s.wide, k), more = a->coat ? powf(AT(a->shares, i) * a->less, -0.5f) : under ? a->more * 1.9f : a->more;
            // Without the corners that it has from point to point: an engine draws each as an edge, and a file needs a point for each.
            copy(line.p, SPAN(a->s.at, k * n, n), n * sizeof(V3));
            for (int t = 0; t < (n > 24 ? 2 : 0); t++) {
                copy(was.p, line.p, n * sizeof(V3));
                for (size_t j = 1; j + 1 < n; j++) for (int c = 0; c < 3; c++) AT(line, j).c[c] = 0.25f * (AT(was, j - 1).c[c] + AT(was, j + 1).c[c]) + 0.5f * AT(was, j).c[c];
            }
            const float long_ = groom_long(line.p, n);
            // Hair that falls to the shoulders and past is seen from where all of it is in the picture.
            const float slack = (under ? 3.f : 1.f) * (1.f + 0.5f * ease((long_ - 0.15f) / 0.2f));
            // How far off its own line: of its length, and within these, metres.
            needed(&own, line.p, n, withinf(long_ * 0.0022f, 0.0001f, 0.0007f) * slack, &left, &keep);
            const GroomTint tint = groom_tint(g, i);
            uint32_t many = 0;
            for (size_t j = 0; j < n; j++) {
                if (!AT(keep, j)) continue;
                const float u = (float)j / (float)(n - 1);
                V3 glow, c = groom_look_at(&g->look, &tint, u, &glow);
                for (int x = 0; x < 3; x++) c.c[x] = powf(mostf(c.c[x], 0.f), dark);
                PUSH(a->m, b.at, unreal(AT(line, j)));
                PUSH(a->m, b.wide, 2.f * w * more * 100.f * tapered(u));
                PUSH(a->m, b.color, c);
                many++;
            }
            PUSH(a->m, b.counts, many);
        }
        AT(a->out, one) = b;
    }
    mem_close(&own);
}
#define JOIN(m, to, from) do { const size_t had_ = (to).n; SIZED(m, to, had_ + (from).n); copy((to).p + had_, (from).p, (from).n * sizeof *(from).p); } while (0)
static void joined(Mem *m, Bunch *to, const Bunch *b) {
    JOIN(m, to->counts, b->counts);
    JOIN(m, to->at, b->at);
    JOIN(m, to->color, b->color);
    JOIN(m, to->wide, b->wide);
}
Bunch groom_bunch(Mem *m, const Groom *g, unsigned threads) {
    const size_t all = g->roots.n, want = least_of(all, most_strands(g));
    Mem own;
    mem_open(&own);
    Bunching a = {.m = &own, .g = g, .coat = groom_is_coat(g)};
    Ids picked = {0};
    float sum = -0.f;
    if (a.coat) for (size_t i = 0; i < all; i++) { const float x = thinned(g, i); PUSH(&own, a.shares, x); sum += x; }
    a.less = leastf((float)want / mostf(sum, 1.f), 1.f);
    a.more = a.coat ? 1.f : (float)all / (float)most_of(want, 1);
    if (a.coat) { for (uint32_t i = 0; i < all; i++) if (luck_of(g->seed, i, 171) < AT(a.shares, i) * a.less) PUSH(&own, picked, i); }
    else for (size_t k = 0; k < want; k++) PUSH(&own, picked, (uint32_t)((uint64_t)k * all / most_of(want, 1)));
    const GroomPosed p = groom_posed(&own, g, (Xfs){0}, (Floats){0}, groom_points(g), threads);
    a.s = groom_some(&own, g, &p, picked, threads);
    // Two of three that nobody sees go, and the third is as much wider.
    if (groom_scalp(&g->style) && g->style.long_ > 12.f && a.s.n > 4) a.under = deep(&own, &a.s, threads);
    else SIZED(&own, a.under, a.s.which.n);
    for (uint32_t k = 0, u = 0; k < a.s.which.n; k++) { u += AT(a.under, k); if (!AT(a.under, k) || u % 3 == 0) PUSH(&own, a.stays, k); }
    SIZED(&own, a.out, (a.stays.n + ONES - 1) / ONES);
    share(a.out.n, 1, threads, bunch_some, &a);
    Bunch b = {0};
    if (groom_swings(g)) {
        b.guides = g->guides.n / g->n;
        for (size_t l = 0; l < b.guides; l++) {
            PUSH(m, b.counts, (uint32_t)few_of(g->n));
            for (size_t k = 0; k < few_of(g->n); k++) { PUSH(m, b.at, unreal(AT(g->guides, l * g->n + few_at(g->n, k)))); PUSH(m, b.wide, 0.01f); PUSH(m, b.color, g->look.color); }
        }
    }
    for (size_t i = 0; i < a.out.n; i++) joined(m, &b, &AT(a.out, i));
    mem_close(&own);
    return b;
}
static void three(JsonOut *o, const float *x, size_t n) { json_open(o, '['); for (size_t i = 0; i < n; i++) json_real32(o, x[i]); json_close(o, ']'); }
/// What the engine is told of one.
#define WHOLE(k, x) do { json_key(o, k); json_whole(o, x); } while (0)
#define REAL(k, x) do { json_key(o, k); json_real32(o, x); } while (0)
void groom_bunch_said(JsonOut *o, const Groom *g, const Bunch *b) {
    float wide_ = 0.f;
    for (size_t k = 0; k < b->wide.n; k++) wide_ = mostf(wide_, AT(b->wide, k));
    json_open(o, '{');
    json_key(o, "kind");
    json_say(o, g->kind);
    json_key(o, "mat");
    json_say(o, g->mat);
    WHOLE("strands", b->counts.n - b->guides);
    WHOLE("guides", b->guides);
    WHOLE("of", g->roots.n);
    WHOLE("points", b->at.n);
    REAL("wide_mm", roundf(wide_ * 1000.f) / 100.f);
    REAL("shine", g->look.shine);
    REAL("wet", g->look.wet);
    REAL("gray", g->look.gray);
    json_key(o, "color");
    three(o, g->look.color.c, 3);
    json_key(o, "coat");
    json_word(o, groom_is_coat(g) ? "true" : "false");
    if (g->own.n) { json_key(o, "own"); json_word(o, "true"); }  // by a maker's own numbers: its colours are as they are meant, and nothing lies under it
    REAL("thin", groom_thin(g));
    json_key(o, "glow");
    if (g->look.glow.is) { const float x[4] = {g->look.glow.v.a.c[0], g->look.glow.v.a.c[1], g->look.glow.v.a.c[2], g->look.glow.v.b}; three(o, x, 4); }
    else json_word(o, "null");
    json_close(o, '}');
}
bool groom_written(Mem *m, const Figure *f, unsigned threads, Bytes *file, Json *said) {
    Mem own;
    mem_open(&own);
    Bunch all = {0};
    Ids group = {0}, guide = {0};
    JsonOut o = json_out(&own, false);
    json_open(&o, '[');
    uint32_t some = 0;
    size_t guides = 0;
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        if (!g->roots.n) continue;
        Mem one;
        mem_open(&one);
        const Bunch b = groom_bunch(&one, g, threads);
        for (size_t k = 0; k < b.counts.n; k++) { PUSH(&own, group, some); PUSH(&own, guide, k < b.guides); }
        joined(&own, &all, &b);
        guides += b.guides;
        some++;
        groom_bunch_said(&o, g, &b);
        mem_close(&one);
    }
    json_close(&o, ']');
    if (!some) { mem_close(&own); return false; }
    bytes_put(&own, &o.to, "", 1);
    const char *each = (const char *)o.to.p;
    o = json_out(m, false);
    json_open(&o, '{');
    *file = groom_curves(m, all.counts, all.at, all.wide, all.color, group, guide);
    json_key(&o, "strands");
    json_whole(&o, all.counts.n - guides);
    json_key(&o, "points");
    json_whole(&o, all.at.n);
    json_key(&o, "mb");
    json_real(&o, round((double)file->n / 1e4) / 100.);
    json_key(&o, "groups");
    json_word(&o, each);
    json_close(&o, '}');
    JsonWrong w;
    if (!json_read(m, o.to.p, o.to.n, said, &w)) give_up(w.why);
    mem_close(&own);
    return true;
}

// ---- the file: what is put down is never touched again but the place of the root
typedef struct { Mem *m; Bytes to; } Tree;
static void put(Tree *t, const void *p, size_t n) { const size_t had = t->to.n; SIZED(t->m, t->to, had + n); copy(t->to.p + had, p, n); }
static uint64_t data_of(Tree *t, const void *a, size_t na, const void *b, size_t nb) {
    const uint64_t n = na + nb, at = t->to.n;
    if (!n) return DATA_BIT;
    put(t, &n, 8);
    put(t, a, na);
    put(t, b, nb);
    return at | DATA_BIT;
}
static uint64_t group_of(Tree *t, const uint64_t *of, uint64_t n) { const uint64_t at = t->to.n; put(t, &n, 8); put(t, of, n * 8); return at; }
#define GROUP(t, ...) group_of(t, (const uint64_t[]){__VA_ARGS__}, sizeof((const uint64_t[]){__VA_ARGS__}) / 8)
/// The one sample of a property, by whose digest a reader knows it from others.
static uint64_t sample(Tree *t, const void *p, size_t n) {
    blake3_hasher h;
    uint8_t key[16];
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, p, n);
    blake3_hasher_finalize(&h, key, sizeof key);
    return data_of(t, key, sizeof key, p, n);
}
/// A property of many values: its sample, and that they lie in one row.
static uint64_t many_of(Tree *t, const void *p, size_t n) { const uint64_t s = sample(t, p, n); return GROUP(t, s, DATA_BIT); }
/// Kinds of number, as the format counts them.
enum { POD_U8 = 1, POD_I32 = 6, POD_F32 = 10, POD_F64 = 11 };
/// What a property is: its name, 1 for one value and 2 for many, of what number, how many in each, and which of the words at the end of the file tell
/// more of it. All that do not change in time.
static void head(Tree *o, const char *name, uint32_t sort, uint32_t pod, uint32_t each, uint32_t words) {
    const uint32_t x = sort | pod << 4 | 0x400 | (sort == 1 ? 0x800 : 0) | each << 12 | words << 20;
    const uint8_t two[2] = {1, (uint8_t)strlen(name)};
    put(o, &x, 4);
    put(o, two, 2);
    put(o, name, two[1]);
}
Bytes groom_curves(Mem *m, Ids counts, V3s at, Floats wide_, V3s color, Ids group, Ids guide) {
    static const char *const WORDS[7] = {
        "arrayExtent=1;geoScope=uni;isGeomParam=true;podExtent=1;podName=int32_t", "arrayExtent=1;geoScope=vtx;interpretation=vector;isGeomParam=true;podExtent=3;podName=float32_t",
        "interpretation=box", "geoScope=vtx;interpretation=point", "arrayExtent=1;geoScope=vtx;isGeomParam=true;podExtent=1;podName=float32_t",
        "schema=AbcGeom_Curve_v2;schemaBaseType=AbcGeom_GeomBase_v1", "schema=AbcGeom_Curve_v2;schemaBaseType=AbcGeom_GeomBase_v1;schemaObjTitle=AbcGeom_Curve_v2:.geom",
    };
    static const uint8_t NONE[32] = {0};
    Mem own;
    mem_open(&own);
    Tree t = {.m = m}, more = {.m = &own}, heads = {.m = &own}, geom = {.m = &own}, names = {.m = &own}, time = {.m = &own}, told = {.m = &own};
    put(&t, "Ogawa\xff\x00\x01", 8);
    put(&t, NONE, 8);
    double room[6];
    for (int k = 0; k < 3; k++) {
        float low = FLT_MAX, high = -FLT_MAX;
        for (size_t i = 0; i < at.n; i++) { low = leastf(low, AT(at, i).c[k]); high = mostf(high, AT(at, i).c[k]); }
        room[k] = (double)low;
        room[3 + k] = (double)high;
    }
#define MANY(l) many_of(&t, (l).p, (l).n * sizeof *(l).p)
    const uint64_t of_group = MANY(group), of_color = MANY(color), of_guide = MANY(guide);
    head(&more, "groom_group_id", 2, POD_I32, 1, 1);
    head(&more, "groom_color", 2, POD_F32, 3, 2);
    head(&more, "groom_guide", 2, POD_I32, 1, 1);
#define PUT(x) data_of(&t, (x).to.p, (x).to.n, NULL, 0)
    const uint64_t more_heads = PUT(more), more_all = GROUP(&t, of_group, of_color, of_guide, more_heads);
    const uint64_t box = sample(&t, room, sizeof room), box_all = GROUP(&t, box);
    const uint64_t points = MANY(at), many = MANY(counts);
    // Straight between points, open, of no basis.
    const uint64_t sort = sample(&t, "\1\0\0", 4), sort_all = GROUP(&t, sort);
    const uint64_t width = MANY(wide_);
    head(&heads, ".selfBnds", 1, POD_F64, 6, 3);
    head(&heads, "P", 2, POD_F32, 3, 4);
    head(&heads, "nVertices", 2, POD_I32, 1, 0);
    head(&heads, "curveBasisAndType", 1, POD_U8, 4, 0);
    head(&heads, "width", 2, POD_F32, 1, 5);
    put(&heads, NONE, 4);
    put(&heads, "\x0e.arbGeomParams", 15);
    const uint64_t of_heads = PUT(heads), shape = GROUP(&t, box_all, points, many, sort_all, width, more_all, of_heads);
    const uint32_t six = 6u << 20, four = 4, one = 1, version = 10809;
    put(&geom, &six, 4);
    put(&geom, "\5.geom", 6);
    const uint64_t of_geom = PUT(geom), own_ = GROUP(&t, shape, of_geom);
    // The object's one child is none; what it says of children is two digests of nothing.
    const uint64_t none = data_of(&t, NONE, 32, NULL, 0), hair = GROUP(&t, own_, none);
    put(&names, &four, 4);
    put(&names, "hair\7", 5);
    put(&names, NONE, 32);
    const uint64_t of_names = PUT(names), nothing = GROUP(&t, DATA_BIT), top = GROUP(&t, nothing, hair, of_names);
    const uint64_t made = data_of(&t, "_ai_Application=relay-art", 25, NULL, 0);
    const double second = 1., zero = 0.;
    put(&time, &one, 4);
    put(&time, &second, 8);
    put(&time, &one, 4);
    put(&time, &zero, 8);
    const uint64_t of_time = PUT(time);
    for (int i = 0; i < 7; i++) { const uint8_t n = (uint8_t)strlen(WORDS[i]); put(&told, &n, 1); put(&told, WORDS[i], n); }
    const uint64_t of_told = PUT(told), form = data_of(&t, NONE, 4, NULL, 0), library = data_of(&t, &version, 4, NULL, 0);
    const uint64_t root = GROUP(&t, form, library, top, made, of_time, of_told);
    copy(t.to.p + 8, &root, 8);
    mem_close(&own);
    return t.to;
}
Words groom_instead(Mem *m, const Figure *f) {
    Words o = {0};
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        bool had = !g->roots.n;
        for (size_t k = 0; k < o.n && !had; k++) had = !strcmp(AT(o, k), g->mat);
        if (!had) PUSH(m, o, g->mat);
    }
    return o;
}
