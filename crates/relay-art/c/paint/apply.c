// src/tex/mod.rs in C: from a model and its texture to the pictures.
#include <stdio.h>
#include <time.h>
#include "file/png.h"
#include "paint/again.h"
#include "paint/apply.h"
#include "tex/bc.h"

static const char *CLOSE = "close", *SEEN = "seen";
static const float FINER[4] = {1.f, 2.f, 0.5f, 1.5f};

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }
static float ms(double from) { return roundf((float)((now() - from) / 1e3) * 1e4f) / 10.f; }
static float to(float x, float by) { return roundf(x * by) / by; }

const Bytes *sheet_pic(const Maps *m, PicIs is) {
    for (size_t i = 0; i < m->files.n; i++) if (m->files.p[i].is == is) return &m->files.p[i].png;
    return NULL;
}
const Maps *sheet_of(const Maps *m, const char *material) {
    if (!strcmp(m->material, material)) return m;
    for (size_t i = 0; i < m->others.n; i++) if (!strcmp(m->others.p[i].material, material)) return &m->others.p[i];
    return NULL;
}
bool sheet_holes(const Maps *m) { const Bytes *b = sheet_pic(m, PIC_COLOR); return b && b->n > 25 && b->p[25] == 6; }
size_t sheet_bytes(const Maps *m) {
    size_t n = 0;
    for (size_t i = 0; i < m->files.n; i++) n += m->files.p[i].png.n;
    for (size_t i = 0; i < m->others.n; i++) n += sheet_bytes(&m->others.p[i]);
    return n;
}
const char *sheet_bare(const char *name) {
    static const char *const HEADS[4] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4; i++) if (!strncmp(name, HEADS[i], strlen(HEADS[i]))) return name + strlen(HEADS[i]);
    return name;
}

// ---- how large
/// Lace a centimetre wide sewn along the edge of a cuff or a lapel is ragged in the pixels a whole coat has: it gets so many times
/// finer ones where nothing is said of it.
static const double LACED = 2.2;
static bool laced(const char *name) {
    // Its words, between the low lines: the last but one is "laced", or there are three and the last two are colours.
    const char *at[3] = {name, name, name};         // where the last three begin
    size_t words = 1;
    for (const char *c = name; *c; c++) if (*c == '_') { at[0] = at[1]; at[1] = at[2]; at[2] = c + 1; words++; }
    if (words < 3) return false;
    if (at[2] - at[1] == 6 && !memcmp(at[1], "laced", 5)) return true;
    const char *hex = "0123456789abcdefABCDEF";
    return words == 3 && at[2] - at[1] == 7 && strspn(at[1], hex) == 6 && strlen(at[2]) == 6 && strspn(at[2], hex) == 6;
}
static double dense_of(const Sheet *t, const char *name) {
    for (size_t i = 0; i < t->dense.n; i++) if (!strcmp(t->dense.p[i].name, name)) return t->dense.p[i].by;
    return laced(name) ? LACED : 1.;
}
static const void *layer_of(const Mesh *m, const char *name, uint32_t kind, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    return l && l->by == by && l->data.kind == kind && data_len(&l->data) ? (const void *)l->data.u32.p : NULL;
}
static float area_of(const Mesh *m, size_t f) { return len(face_way(m, f)); }

Sheet sheet_sized(const Sheet *t, const Mesh *mesh) {
    double area = 0.;
    for (size_t f = 0; f < faces_of(mesh); f++) area += (double)area_of(mesh, f);
    double dense = 1000. * within(pow(2.4 / most(area, 1e-6), 0.36), 0.8, 5.), side = sqrt(area * dense * dense / 0.62);
    uint32_t size = side < 1024. * 1.1 ? 1024 : side < 2048. * 1.1 ? 2048 : 4096, usual = t->size / 256 > 2 ? t->size / 256 : 2;
    Sheet out = *t;
    out.size = size;
    if (t->margin == usual) out.margin = size / 256 > 2 ? size / 256 : 2;
    return out;
}
static uint32_t least_u(uint32_t a, uint32_t b) { return a < b ? a : b; }
bool sheet_small(Mem *m, const Sheet *t, Sheet *out) {
    if (!t->quick) return false;
    bool other = t->size > t->quick || t->is_auto;
    SheetSets sets = {0};
    for (size_t i = 0; i < t->sets.n; i++) {
        SheetSet s = t->sets.p[i];
        s.size = least_u(s.size, t->quick);
        s.margin = least_u(s.margin, 4);
        other |= s.size != t->sets.p[i].size || s.margin != t->sets.p[i].margin;
        PUSH(m, sets, s);
    }
    if (!other) return false;
    *out = *t;
    out->size = least_u(t->size, t->quick);
    out->is_auto = false;
    out->quick = 0;
    out->margin = least_u(t->margin, 4);
    out->sets = sets;
    return true;
}
bool sheet_enough(Mem *m, const Sheet *t, const Mesh *mesh, Words names, Sheet *out) {
    Box3 box;
    if (!mesh_box(mesh, &box) || !t->shown || t->is_auto) return false;
    float far = 0.f;
    for (int k = 0; k < 3; k++) far = mostf(far, box.hi.c[k] - box.lo.c[k]);
    // What is laid finer (an eye, five times) takes room from the rest, which is what must still have its pixel; so must what
    // is laid coarser, if there is enough of it to be seen.
    const uint32_t *close = layer_of(mesh, CLOSE, OF_U32, BY_FACE), *mat = layer_of(mesh, "mat", OF_U32, BY_FACE);
    const float *seen = layer_of(mesh, SEEN, OF_F32, BY_FACE);
    Mem own;
    mem_open(&own);
    Reals each = {0}, times = {0};
    double all = 0., some = 0., least_ = 1.;
    for (size_t i = 0; i < names.n; i++) { PUSH(&own, each, 0.); PUSH(&own, times, dense_of(t, names.p[i])); }
    for (size_t f = 0; f < faces_of(mesh); f++) {
        double a = (double)area_of(mesh, f);
        size_t k = mat ? mat[f] : 0;
        double by = (k < times.n ? times.p[k] : 1.) * (close ? (double)FINER[least_u(close[f], 3)] : 1.) * (seen ? (double)seen[f] : 1.);
        if (k < each.n) each.p[k] += a;
        all += a * by * by;
    }
    for (size_t i = 0; i < each.n; i++) some += each.p[i];
    some /= 20.;
    for (size_t i = 0; i < each.n; i++) if (each.p[i] > some) least_ = least(least_, times.p[i]);
    mem_close(&own);
    double need = t->shown * 1.25 / most((double)far, 1e-6) * sqrt(all / 0.62) / least_;
    if (!(need <= 2048.)) return false;
    Sheet s = *t;
    s.quick = need <= 1024. ? 1024 : 2048;
    s.shown = 0;
    return sheet_small(m, &s, out);
}
/// Megabytes on the card: a byte a pixel each (BC7 and BC5), and a third more for the smaller copies. The picture that
/// says which fine tile lies where has a quarter of the side, four bytes a pixel and no copies.
static float memory(uint32_t size, const Pics *files) {
    float maps = 0.f, side = (float)size, grain = 0.f;
    for (size_t i = 0; i < files->n; i++) { PicIs is = files->p[i].is; if (is <= PIC_GLOW || is == PIC_CLEAR) maps += 1.f; if (is == PIC_GRAIN) grain = 0.25f; }
    return to(side * side * (maps * 4.f / 3.f + grain) / 1048576.f, 10.f);
}
static bool has_pic(const Pics *files, PicIs is) { for (size_t i = 0; i < files->n; i++) if (files->p[i].is == is) return true; return false; }

// ---- what is kept
enum { KEEP_BAKED, KEEP_NOISE, KEEP_PAINTED, KEEP_KINDS };
/// What was found out of a model before any paint: a change of colour alone starts from here. The probes have memory of their own, as another
/// paint asks for others.
typedef struct { Mem mem, probed; Layout layout; V4s tangent; Ids faces; bool has_high; float cage, missed; Bytes flaws; Unders hits; Probes probes; } Baked;
typedef struct { Mem mem; Worked *w; } Noise;
typedef struct { ShelfKey key; int kind; void *thing; size_t bytes; uint64_t used; } Held;
LIST(Held, Helds);
struct SheetKept { Mem mem; pthread_mutex_t lock; Helds all; size_t held[KEEP_KINDS]; uint64_t clock; Shelf *shelf; };
// 256 MB holds every pattern of two models of 2048 px.
static const size_t MOST_HELD[KEEP_KINDS] = {(size_t)300 << 20, (size_t)256 << 20, (size_t)320 << 20};
// So much for the models painted before, once another is: a recipe of many had a gigabyte of the last ones in memory beside the one it was at. Small
// ones still have room; of a large one the bake and the painting are on the disk, and its patterns are worked out again.
static const size_t MOST_OLD[KEEP_KINDS] = {(size_t)64 << 20, (size_t)64 << 20, (size_t)64 << 20};

static void drop(int kind, void *thing) {
    if (!thing) return;
    if (kind == KEEP_BAKED) { Baked *b = thing; mem_close(&b->probed); again_gone(&b->mem); }
    if (kind == KEEP_NOISE) { Noise *n = thing; worked_done(n->w); again_gone(&n->mem); }
    if (kind == KEEP_PAINTED) paint_done(thing);
}
SheetKept *sheet_kept_new(Shelf *shelf) {
    SheetKept *k = again_memory(sizeof(SheetKept), offsetof(SheetKept, mem));
    if (pthread_mutex_init(&k->lock, NULL)) give_up("no lock to be had");
    k->shelf = shelf;
    return k;
}
void sheet_kept_done(SheetKept *k) {
    if (!k) return;
    for (size_t i = 0; i < k->all.n; i++) drop(k->all.p[i].kind, k->all.p[i].thing);
    pthread_mutex_destroy(&k->lock);
    again_gone(&k->mem);
}
/// What is kept under a key, out of it: it is the caller's until it is put back.
static void *take(SheetKept *k, int kind, const ShelfKey *key) {
    void *out = NULL;
    if (!k) return out;
    pthread_mutex_lock(&k->lock);
    for (size_t i = 0; i < k->all.n; i++) {
        Held *h = &k->all.p[i];
        if (h->kind != kind || memcmp(&h->key, key, sizeof *key)) continue;
        out = h->thing;
        k->held[kind] -= h->bytes;
        *h = k->all.p[--k->all.n];
        break;
    }
    pthread_mutex_unlock(&k->lock);
    return out;
}
static void give(SheetKept *k, int kind, const ShelfKey *key, void *thing, size_t bytes) {
    if (!thing) return;
    if (!k) { drop(kind, thing); return; }
    Mem own;
    Helds gone = {0};
    mem_open(&own);
    pthread_mutex_lock(&k->lock);
    for (size_t i = 0; i < k->all.n; i++) if (k->all.p[i].kind == kind && !memcmp(&k->all.p[i].key, key, sizeof *key)) {
        // Another call made the same meanwhile.
        k->held[kind] -= k->all.p[i].bytes;
        PUSH(&own, gone, k->all.p[i]);
        k->all.p[i] = k->all.p[--k->all.n];
        break;
    }
    PUSH(&k->mem, k->all, (Held){*key, kind, thing, bytes, ++k->clock});
    k->held[kind] += bytes;
    while (k->held[kind] > MOST_HELD[kind]) {
        size_t old = SIZE_MAX, many = 0;
        for (size_t i = 0; i < k->all.n; i++) if (k->all.p[i].kind == kind) { many++; if (old == SIZE_MAX || k->all.p[i].used < k->all.p[old].used) old = i; }
        if (many < 2) break;
        k->held[kind] -= k->all.p[old].bytes;
        PUSH(&own, gone, k->all.p[old]);
        k->all.p[old] = k->all.p[--k->all.n];
    }
    pthread_mutex_unlock(&k->lock);
    for (size_t i = 0; i < gone.n; i++) drop(kind, gone.p[i].thing);
    mem_close(&own);
}
/// What was found of other models goes, but for the last of it: what was used since `since`, or lies under `key`, is of the one that is painted now.
static void shed(SheetKept *k, uint64_t since, const ShelfKey *key) {
    if (!k) return;
    Mem own;
    Helds gone = {0};
    mem_open(&own);
    pthread_mutex_lock(&k->lock);
    for (int kind = 0; kind < KEEP_KINDS; kind++) for (;;) {
        size_t old = SIZE_MAX, bytes = 0;
        for (size_t i = 0; i < k->all.n; i++) {
            const Held *h = &k->all.p[i];
            if (h->kind != kind || h->used > since || !memcmp(&h->key, key, sizeof *key)) continue;
            bytes += h->bytes;
            if (old == SIZE_MAX || h->used < k->all.p[old].used) old = i;
        }
        if (bytes <= MOST_OLD[kind]) break;
        k->held[kind] -= k->all.p[old].bytes;
        PUSH(&own, gone, k->all.p[old]);
        k->all.p[old] = k->all.p[--k->all.n];
    }
    pthread_mutex_unlock(&k->lock);
    for (size_t i = 0; i < gone.n; i++) drop(gone.p[i].kind, gone.p[i].thing);
    mem_close(&own);
}
void sheet_kept_shed(SheetKept *k) { shed(k, UINT64_MAX, &(ShelfKey){{0}}); }
static uint64_t clock_of(SheetKept *k) { if (!k) return 0; pthread_mutex_lock(&k->lock); const uint64_t at = k->clock; pthread_mutex_unlock(&k->lock); return at; }
static size_t baked_bytes(Baked *b) { return mem_held(&b->mem) + mem_held(&b->probed); }

// ---- keys
/// How rays find a detailed model (bake.c): what lies on the disk of another way is not taken for it. One more each time that changes.
static const uint32_t BAKED_AS = 4;
static void told(blake3_hasher *h, const void *p, size_t n) { blake3_hasher_update(h, &n, sizeof n); if (n) blake3_hasher_update(h, p, n); }
#define TOLD(h, x) blake3_hasher_update(h, &(x), sizeof(x))
static ShelfKey told_all(const blake3_hasher *h) { ShelfKey k; blake3_hasher_finalize(h, k.b, sizeof k.b); return k; }
static size_t size_of(uint32_t kind) { return kind == OF_V2 ? 8 : kind == OF_V3 ? 12 : 4; }
static void told_layer(blake3_hasher *h, const Layer *l) {
    told(h, l->name, strlen(l->name));
    TOLD(h, l->by); TOLD(h, l->data.kind);
    told(h, l->data.u32.p, data_len(&l->data) * size_of(l->data.kind));
}
/// A mesh with all its layers: paint may ask for any. `few`: only what its layout and hits go by, and its marks.
static void told_mesh(blake3_hasher *h, const Mesh *m, bool few) {
    static const char *const FEW[] = {"normal", "uv", "strip", "mat", "part", "leaf", "sewn", "close", "seen"};
    told(h, m->at.p, m->at.n * sizeof(V3));
    told(h, m->from.p, m->from.n * 4);
    told(h, m->corners.p, m->corners.n * 4);
    for (size_t i = 0; i < m->layers.n; i++) {
        const Layer *l = &m->layers.p[i];
        bool is = !few || !strncmp(l->name, "mark:", 5) || !strncmp(l->name, "face:", 5);
        for (size_t k = 0; k < sizeof FEW / sizeof *FEW && !is; k++) is = !strcmp(l->name, FEW[k]);
        if (is) told_layer(h, l);
    }
}
static void told_ways(blake3_hasher *h, const HighWays *w) {
    if (!w->corner.n && !w->point.n) return;
    told(h, w->corner.p, w->corner.n * sizeof(V3));
    told(h, w->point.p, w->point.n * sizeof(V3));
}
static void told_coats(blake3_hasher *h, Mem *own, const Coats *c) {
    Bytes b = {0};
    for (size_t i = 0; i < c->n; i++) paint_words(own, &b, &c->p[i]);
    TOLD(h, c->n);
    told(h, b.p, b.n);
}

// ---- one set
/// The detailed model a game's one is painted from, made ready once however many sets ask for it. `sets`: so many are still to be laid.
typedef struct { const SheetHigh *from; bool made; const Mesh *mesh; Words names; High *ready; size_t sets; } Detail;
/// One set laid out, baked and painted: which faces are its, and what goes on their corners.
typedef struct { size_t k; bool there; ShelfKey key; Flags on; V2s uv; V4s tangent; Maps maps; } Set;
LIST(Set, Sets);
typedef struct {
    Mem *m, own;                   // of what is given back; and for this call alone
    const char *name;
    const Mesh *mesh;
    Words mats;
    Ids slot;                      // of each face
    Detail *detail;                // NULL without
    double shade;
    const SheetWith *with;
    const char *set;               // the name of the one that is laid, for `texels`
    uint64_t since;                // what is kept was used later than that by this call, or by one beside it
} Call;

static const char *detail_made(Call *c) {
    Detail *d = c->detail;
    if (d->made) return NULL;
    Mesh *mesh = NULL;
    size_t cap = 0;
    d->mesh = d->from->mesh;
    d->names = d->from->names;
    if (d->from->later) {
        mesh = mem_grow(&c->own, NULL, &cap, 1, sizeof *mesh);
        d->names = (Words){0};
        const char *why = d->from->later->make(d->from->later->of, &c->own, mesh, &d->names);
        if (why) return why;
        d->mesh = mesh;
    }
    if (mesh_wrong(d->mesh) || d->mesh->corners.n != faces_of(d->mesh) * 3) return "the detailed model is no mesh of triangles";
    d->made = true;
    return NULL;
}
static void ready(Call *c, float cage) {
    c->detail->ready = bake_high(&c->own, c->detail->mesh, c->detail->from->own, c->mesh, cage, c->with->threads);
    bake_high_ways(c->detail->ready, c->detail->from->ways);
}

static Coat coat_copy(Mem *m, const Coat *c);
static Field field_copy(Mem *m, const Field *f) {
    Field out = *f;
    out.of = (Fields){0};
    for (size_t i = 0; i < f->of.n; i++) PUSH(m, out.of, field_copy(m, &f->of.p[i]));
    return out;
}
static const Field *some_copy(Mem *m, const Field *f, size_t n) {
    Fields out = {0};
    for (size_t i = 0; f && i < n; i++) PUSH(m, out, field_copy(m, &f[i]));
    return f ? out.p : NULL;
}
/// A coat whose fields may be changed.
static Coat coat_copy(Mem *m, const Coat *c) {
    Coat o = *c;
    o.rough = some_copy(m, c->rough, 1); o.metal = some_copy(m, c->metal, 1); o.height = some_copy(m, c->height, 1); o.mask = some_copy(m, c->mask, 1);
    o.alpha = some_copy(m, c->alpha, 1); o.clear = some_copy(m, c->clear, 1); o.lean = some_copy(m, c->lean, 3);
    if (c->color.is == PAINT_RAMP) o.color.field = field_copy(m, &c->color.field);
    if (c->glow.is == PAINT_RAMP) o.glow.field = field_copy(m, &c->glow.field);
    return o;
}
static void beside(Coat *c, Numbers metal) { EACH_FIELD(c, f) field_beside((Field *)f, metal); }
/// Painted whole, with no tile to draw its finest part.
static void no_tile(void *none, Field *f) { (void)none; if (f->is == F_NOISE) f->noise.fine = false; }

static void want(Mem *m, Fields *all, const Field *f) {
    bool ray = f->is == F_AO || f->is == F_EDGE || f->is == F_CAVITY || f->is == F_THIN || f->is == F_PROUD || (f->is == F_BESIDE && f->mats.n);
    for (size_t i = 0; i < all->n && ray; i++) ray = !field_same(&all->p[i], f);
    if (ray) PUSH(m, *all, *f);
    for (size_t i = 0; i < f->of.n; i++) want(m, all, &f->of.p[i]);
}
static bool in_all(const Fields *all, const Field *f) { for (size_t i = 0; i < all->n; i++) if (field_same(&all->p[i], f)) return true; return false; }
static bool found_out(const Probes *all, const Field *f) { for (size_t i = 0; i < all->n; i++) if (field_same(&all->p[i].f, f)) return true; return false; }
LIST(Pattern, Patterns);
static bool in_patterns(const Patterns *all, const Pattern *p) { for (size_t i = 0; i < all->n; i++) if (pattern_same(&all->p[i], p)) return true; return false; }
static void patterns_of(Mem *m, Patterns *all, const Field *f) {
    if (!f) return;
    if (f->is == F_NOISE && !in_patterns(all, &f->noise)) PUSH(m, *all, f->noise);
    for (size_t i = 0; i < f->of.n; i++) patterns_of(m, all, &f->of.p[i]);
}
static ShelfKey field_key(Mem *own, const ShelfKey *key, const Field *f) {
    Bytes b = {0};
    paint_field_words(own, &b, f);
    return shelf_key_with(key, b.p, b.n);
}

/// Poured out as it goes: of a picture of 4096 px it is 280 MB, which lay in memory twice beside what it is of.
static void baked_pack(ShelfPour *to, const Baked *b) {
#define LISTED(list) shelf_pour_list(to, list.p, list.n, sizeof *list.p)
    enum { FULL = 1 << 20 };
    Mem own;
    Bytes o = {0};
    const uint32_t has = b->has_high;
    mem_open(&own);
    LISTED(b->layout.uv); LISTED(b->layout.flat); LISTED(b->layout.piece);
    SHELF_ONE(&own, &o, b->layout.said);
    shelf_pour(to, &o);
    LISTED(b->tangent); LISTED(b->faces);
    SHELF_ONE(&own, &o, has); SHELF_ONE(&own, &o, b->cage); SHELF_ONE(&own, &o, b->missed);
    SHELF_LIST(&own, &o, b->flaws);
    // No more of its pixels than are on the model.
    for (size_t i = 0; i < b->hits.n; i++) {
        if (AT(b->faces, i) != NONE) SHELF_ONE(&own, &o, b->hits.p[i]);
        if (o.n >= FULL) shelf_pour(to, &o);
    }
    shelf_pour(to, &o);
    mem_close(&own);
#undef LISTED
}
static Baked *baked_new(void) { Baked *b = again_memory(sizeof(Baked), offsetof(Baked, mem)); mem_open(&b->probed); return b; }
/// `high`: the detailed model its hits lie on, NULL where there is none. What names a face or a piece that is not there is not read at all.
static bool baked_unpack(Baked *b, ShelfRead *r, const Mesh *mesh, size_t side, const Mesh *high) {
    uint32_t has;
    Mem *m = &b->mem;
    if (!SHELF_NEXT(m, r, b->layout.uv) || !SHELF_NEXT(m, r, b->layout.flat) || !SHELF_NEXT(m, r, b->layout.piece) || !SHELF_THAT(r, b->layout.said)
        || !SHELF_NEXT(m, r, b->tangent) || !SHELF_NEXT(m, r, b->faces) || !SHELF_THAT(r, has) || !SHELF_THAT(r, b->cage) || !SHELF_THAT(r, b->missed) || !SHELF_NEXT(m, r, b->flaws)) return false;
    size_t n = mesh->corners.n;
    if (b->layout.uv.n != n || b->layout.flat.n != n || b->tangent.n != n || b->layout.piece.n != n / 3 || b->faces.n != side * side || (has != 0) != (high != NULL)) return false;
    // No more pieces than faces, whoever laid it out: what goes by piece is as long as the last one says.
    for (size_t i = 0; i < n / 3; i++) if (b->layout.piece.p[i] != NONE && b->layout.piece.p[i] >= n / 3) return false;
    if (high && !(b->cage >= 0.f && b->cage < HUGE_VALF)) return false;
    b->has_high = high != NULL;
    if (high) SIZED(m, b->hits, b->faces.n);
    for (size_t i = 0; i < b->faces.n; i++) {
        bool on = b->faces.p[i] != NONE;
        if (on && b->faces.p[i] >= n / 3) return false;
        if (high) b->hits.p[i] = (Under){.face = NONE};
        if (!high || !on) continue;
        if (!SHELF_THAT(r, b->hits.p[i])) return false;
        const Under *u = &b->hits.p[i];
        if (u->face != NONE && (u->face >= faces_of(high) || !isfinite(u->t) || !isfinite(u->n.c[0]) || !isfinite(u->n.c[1]))) return false;
    }
    return !r->n;
}

/// What is not as it should be of a bake from what the maker laid over the model, a line each: its check, what is so, what mends it, a tab between.
static void flawed(Call *c, const Sheet *t, Baked *b, const Model *model, size_t side) {
    Mem own;
    mem_open(&own);
    const BakeProof p = {.model = model, .high = c->detail->ready, .faces = b->faces, .side = side, .names = c->mats.p, .n = c->mats.n, .kept = t->keep};
    const BakeFlaws l = t->rough ? (BakeFlaws){0} : bake_proved(&own, &p, c->with->threads);
    for (size_t i = 0; i < l.n; i++) for (int k = 0; k < 3; k++) {
        const char *w = k == 0 ? l.p[i].check : k == 1 ? l.p[i].message : l.p[i].fix;
        bytes_put(&b->mem, &b->flaws, w, strlen(w));
        bytes_put(&b->mem, &b->flaws, k < 2 ? "\t" : "\n", 1);
    }
    mem_close(&own);
}
/// The bake of this layout, from memory, the disk, or made; NULL, and `why`, when it cannot be.
static Baked *bake(Call *c, const Sheet *t, Flags on, Floats dense, const ShelfKey *key, float *uv_ms, float *bake_ms, const char **why) {
    Detail *d = c->detail;
    unsigned threads = c->with->threads;
    Shelf *shelf = c->with->kept ? c->with->kept->shelf : NULL;
    double start = now();
    size_t side = t->size;
    Baked *b = take(c->with->kept, KEEP_BAKED, key);
    if (b) return b;
    shed(c->with->kept, c->since, key);
    Mem own;
    mem_open(&own);
    Bytes had;
    if (shelf_get(&own, shelf, "baked", key, &had)) {
        b = baked_new();
        if (baked_unpack(b, &(ShelfRead){had.p, had.n}, c->mesh, side, d ? d->mesh : NULL)) { mem_close(&own); return b; }
        drop(KEEP_BAKED, b);
    }
    // A lock's keyhole on a chest is looked at from as near as any of it, and has a hundredth of the picture: what there is little of is
    // laid finer, which costs the rest next to nothing. Where the recipe says how fine anything is, it said all of it.
    if (!t->dense.n && !t->rough && dense.n > 1) {
        Floats each = {0};
        SIZED(&own, each, dense.n);
        FILL(each, 0.f);
        for (size_t i = 0; i < c->slot.n; i++) if (on.p[i] && c->slot.p[i] < each.n) each.p[c->slot.p[i]] += area_of(c->mesh, i);
        float all = 0.f;
        for (size_t i = 0; i < each.n; i++) all += each.p[i];
        for (size_t i = 0; i < each.n; i++) dense.p[i] *= each.p[i] < all * 0.015f ? 1.9f : each.p[i] < all * 0.05f ? 1.5f : 1.f;
    }
    Floats by_face = {0};
    for (size_t i = 0; i < c->slot.n; i++) PUSH(&own, by_face, c->slot.p[i] < dense.n ? dense.p[c->slot.p[i]] : 1.f);
    // Where it is marked fine it has twice the pixels each way, as it has more triangles there.
    const Layer *finer = mesh_layer(c->mesh, "mark:fine");
    if (finer && finer->by == BY_POINT && finer->data.kind == OF_F32) for (size_t i = 0; i < by_face.n; i++) {
        float is = 0.f;
        for (uint32_t k = AT(c->mesh->from, i); k < AT(c->mesh->from, i + 1); k++) is = mostf(is, AT(finer->data.f32, AT(c->mesh->corners, k)));
        if (is > .1f) by_face.p[i] *= 2.f;
    }
    b = baked_new();
    if (t->keep) {
        Wrong w;
        if (!uv_kept(&b->mem, c->mesh, on, t->size, threads, &b->layout, &w)) {
            Words said = {0};
            paint_say(c->m, &said, "%s", w.why);
            *why = said.p[0];
            drop(KEEP_BAKED, b);
            mem_close(&own);
            return NULL;
        }
    } else if (t->rough) {
        // Its pieces are put on a coarser square, which wastes a little of it.
        b->layout = uv_unwrap(&b->mem, c->mesh, on, (UvAsk){256, 1, t->size, false}, by_face, threads);
        b->layout.said.density *= (float)t->size / 256.f;
    } else b->layout = uv_unwrap(&b->mem, c->mesh, on, (UvAsk){.size = t->size, .margin = t->margin}, by_face, threads);
    b->tangent = bake_tangents(&b->mem, c->mesh, b->layout.uv);
    *uv_ms = ms(start);
    double at = now();
    b->faces = bake_raster(&b->mem, &b->layout, side, 2, threads, &b->layout.said.overlaps);
    // All fish of a shoal (fish/shoal.c) wear one picture, and mean to.
    if (t->keep && (t->alike || mesh_layer(c->mesh, "mark:sea.along"))) b->layout.said.overlaps = 0;
    if (d) {
        if (!d->ready) ready(c, (float)t->cage);
        Model model = bake_model(&own, c->mesh, &b->layout, b->tangent);
        b->hits = bake_under(&b->mem, &model, d->ready, b->faces, side, true, threads, &b->missed);
        b->cage = bake_cage(d->ready);
        b->has_high = true;
        flawed(c, t, b, &model, side);
    }
    *bake_ms = ms(at);
    if (shelf && shelf->dir && now() - start >= shelf->worth) { ShelfPour to; shelf_pour_begin(&to, shelf, "baked", key); baked_pack(&to, b); shelf_pour_end(&to); }
    mem_close(&own);
    return b;
}
/// All the paint asks of the shape, in the bake's own list.
static void probe_in(Call *c, Mem *own, const Sheet *t, Baked *b, const Model *model, const Fields *wanted, const ShelfKey *key) {
    Shelf *shelf = c->with->kept ? c->with->kept->shelf : NULL;
    double at = now();
    Probes all = {0};
    for (size_t i = 0; i < b->probes.n; i++) if (in_all(wanted, &b->probes.p[i].f)) PUSH(own, all, b->probes.p[i]);
    size_t had = all.n;
    // Each on the disk by itself: another paint may ask for one more, or for less.
    for (size_t i = 0; i < wanted->n; i++) {
        if (found_out(&all, &wanted->p[i])) continue;
        ShelfKey k = field_key(own, key, &wanted->p[i]);
        Bytes f;
        if (!shelf_get(own, shelf, "probes", &k, &f)) continue;
        ShelfRead r = {f.p, f.n};
        uint64_t side;
        Probe p = {.f = wanted->p[i]};
        if (!SHELF_THAT(&r, side) || !SHELF_NEXT(own, &r, p.small.v) || side > 65536 || side * side != p.small.v.n || !side) continue;
        p.small.side = (size_t)side;
        PUSH(own, all, p);
    }
    Fields missing = {0};
    for (size_t i = 0; i < wanted->n; i++) if (!found_out(&all, &wanted->p[i])) PUSH(own, missing, wanted->p[i]);
    if (had == b->probes.n && all.n == had && !missing.n) return;
    size_t side = t->rough ? 256 : t->size == 4096 ? 1536 : t->size / 2 > 256 ? t->size / 2 : 256;
    Detail *d = c->detail;
    Probes made = (d && d->sets == 1 ? bake_probes_last : bake_probes)(own, model, d ? d->ready : NULL, missing, side, c->with->threads);
    bool worth = shelf && shelf->dir && now() - at >= shelf->worth;
    for (size_t i = 0; i < made.n; i++) {
        PUSH(own, all, made.p[i]);
        if (!worth) continue;
        Mem one;
        mem_open(&one);
        ShelfKey k = field_key(&one, key, &made.p[i].f);
        Bytes o;
        uint64_t s = made.p[i].small.side;
        shelf_begin(&one, &o, made.p[i].small.v.n * sizeof *made.p[i].small.v.p + 16);
        SHELF_ONE(&one, &o, s);
        SHELF_LIST(&one, &o, made.p[i].small.v);
        shelf_end(&one, shelf, "probes", &k, &o);
        mem_close(&one);
    }
    Mem next;
    mem_open(&next);
    Probes list = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Probe *p = &all.p[i];
        Probe q = {.f = {.is = p->f.is, .k = p->f.k, .a = p->f.a, .b = p->f.b}, .small = {.side = p->small.side}};
        for (size_t k = 0; k < p->f.mats.n; k++) PUSH(&next, q.f.mats, p->f.mats.p[k]);
        SIZED(&next, q.small.v, p->small.v.n);
        copy(q.small.v.p, p->small.v.p, p->small.v.n * 4);
        PUSH(&next, list, q);
    }
    mem_close(&b->probed);
    mem_open(&b->probed);
    mem_over(&b->probed, &next);
    mem_close(&next);
    b->probes = list;
}

static void probe(Call *c, const Sheet *t, Baked *b, const Model *model, const Fields *wanted, const ShelfKey *key) {
    Mem own;
    mem_open(&own);
    probe_in(c, &own, t, b, model, wanted, key);
    mem_close(&own);
}

// ---- the surface under each pixel, for a painter of the maker's own
const char SHEET_TEXELS[] = "the surface was asked for, and no paint";
typedef struct { SheetTexel *o; const Model *model; const High *high; const Ids *faces; const Unders *hits; } Taking;
static void texel_rows(void *of, size_t from, size_t to) {
    const Taking *w = of;
    const size_t side = w->o->side;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < side; x++) {
        const size_t i = y * side + x;
        const uint32_t face = AT(*w->faces, i);
        AT(w->o->mat, i) = AT(w->o->part, i) = -1;
        AT(w->o->p, i) = AT(w->o->n, i) = v3(0.f, 0.f, 0.f);
        if (face == NONE) continue;
        V3 out;
        Spot s = bake_spot(w->model, face, side, (float)x + .5f, (float)y + .5f, false, w->high ? &out : NULL);
        if (w->high) s = bake_moved(w->high, s, out, w->hits->n ? &AT(*w->hits, i) : &(Under){.face = NONE});
        w->o->p.p[i] = s.p;
        w->o->n.p[i] = unit(s.n);
        w->o->part.p[i] = s.part < INT16_MAX ? (int16_t)s.part : INT16_MAX;
        w->o->mat.p[i] = s.mat < INT16_MAX ? (int16_t)s.mat : INT16_MAX;
    }
}
static void texels_of(const Call *c, const Sheet *t, const Set *s, const Model *model, const High *high, const Baked *b, Words names) {
    SheetTexels *to = c->with->texels;
    Mem *m = to->m;
    SheetTexel o = {.side = t->size};
    const size_t n = (size_t)t->size * t->size;
    SIZED(m, o.p, n); SIZED(m, o.n, n); SIZED(m, o.part, n); SIZED(m, o.mat, n);
    share(t->size, 16, c->with->threads, texel_rows, &(Taking){&o, model, high, &b->faces, &b->hits});
    for (size_t i = 0; i < names.n; i++) paint_say(m, &o.names, "%s", names.p[i]);
    Words set = {0};
    if (s->k) { paint_say(m, &set, "%s", c->set); o.set = set.p[0]; }
    for (size_t f = 0; f < b->layout.piece.n; f++) {
        if (b->layout.piece.p[f] == NONE) continue;
        Tri3 one;
        for (size_t k = 0; k < 3; k++) { one.p[k] = AT(c->mesh->at, AT(c->mesh->corners, f * 3 + k)); PUSH(m, o.uv, AT(b->layout.uv, f * 3 + k)); }
        PUSH(m, o.tri, one);
    }
    PUSH(m, to->of, o);
}

/// What a detailed model gave that its light one does not show: places so far under the skin that the skin's own shadow is on them, and one stuff's paint on
/// the faces of another. Some of either is how such a model is, a rivet on a board; a large share of a stuff is not.
static void mislaid(Call *c, const Baked *b, const Model *model, const High *high, const Words *names, const Mats *painted, const Field *shade, size_t side, Words *notes) {
    const float cage = bake_cage(high);
    const Probe *open = NULL;
    for (size_t i = 0; i < b->probes.n && !open; i++) if (field_same(&b->probes.p[i].f, shade)) open = &b->probes.p[i];
    Mem own;
    mem_open(&own);
    // By stuff: its pixels, those in the dark under it, and those of each other one that is painted on it; and a pixel of each kind.
    const size_t n = names->n;
    Ids all = {0}, dark = {0}, from = {0}, dark_at = {0}, from_at = {0};
    Flags light = {0};
    SIZED(&own, light, n);
    FILL(light, 0);
    SIZED(&own, all, n); SIZED(&own, dark, n); SIZED(&own, dark_at, n); SIZED(&own, from, n * n); SIZED(&own, from_at, n * n);
    FILL(all, 0); FILL(dark, 0); FILL(from, 0); FILL(dark_at, 0); FILL(from_at, 0);
    // What has paint of its own: a light mesh of one plain stuff under many is meant to take theirs.
    for (size_t k = 0; k < n; k++) for (size_t i = 0; i < painted->n; i++) if (!strcmp(painted->p[i].name, names->p[k])) light.p[k] = 1;
    for (size_t i = 0; i < b->hits.n; i++) {
        const uint32_t f = AT(b->faces, i), of = f == NONE ? NONE : AT(c->slot, f);
        const Under *u = &b->hits.p[i];
        if (of >= n) continue;
        AT(all, of)++;
        if (u->face == NONE) continue;
        const size_t x = i % side, y = i / side;
        if (open && u->t > cage * 1.25f && AT(open->small.v, y * open->small.side / side * open->small.side + x * open->small.side / side) < .35f) { if (AT(dark, of)++ % 64 == 0) AT(dark_at, of) = (uint32_t)i; }
        const uint32_t is = bake_high_mat(high, u->face);
        if (is < n && is != of && light.p[of] && AT(from, of * n + is)++ % 64 == 0) AT(from_at, of * n + is) = (uint32_t)i;
    }
    for (size_t k = 0; k < n; k++) {
        if (AT(all, k) < side * side / 400) continue;
        size_t other = n;
        for (size_t q = 0; q < n; q++) if (AT(from, k * n + q) > all.p[k] / 4 && (other == n || AT(from, k * n + q) > AT(from, k * n + other))) other = q;
        if (dark.p[k] > all.p[k] / 7) {
            const size_t i = dark_at.p[k];
            const V3 p = bake_spot(model, AT(b->faces, i), side, (float)(i % side) + .5f, (float)(i / side) + .5f, false, NULL).p;
            paint_say(c->m, notes, "high=: %.0f%% of %s is baked dark, such as at (%.3g, %.3g, %.3g): the fine mesh lies %.1f mm under the skin there, or within it, and the skin's shadow is baked on. The skin goes on the fine mesh or just under it; or a smaller cage= than %.4g m",
                100. * (double)dark.p[k] / (double)all.p[k], names->p[k], (double)p.c[0], (double)p.c[1], (double)p.c[2], (double)((AT(b->hits, i).t - cage) * 1e3f), (double)cage);
        }
        if (other < n) {
            const size_t i = AT(from_at, k * n + other);
            const V3 p = bake_spot(model, AT(b->faces, i), side, (float)(i % side) + .5f, (float)(i / side) + .5f, false, NULL).p;
            paint_say(c->m, notes, "high=: %.0f%% of %s is painted as %s, such as at (%.3g, %.3g, %.3g): that one's fine mesh is what lies nearest there. Give %s a fine mesh of its own in high=, or a smaller cage= than %.4g m",
                100. * (double)AT(from, k * n + other) / (double)all.p[k], names->p[k], names->p[other], (double)p.c[0], (double)p.c[1], (double)p.c[2], names->p[k], (double)cage);
        }
    }
    mem_close(&own);
}
/// The faces `on` of a model laid out, baked and painted on one picture of the size `t` says.
static const char *lay(Call *c, const Sheet *t, Set *s) {
    Detail *d = c->detail;
    const SheetWith *with = c->with;
    Shelf *shelf = with->kept ? with->kept->shelf : NULL;
    const char *why = NULL;
    if (d && (why = detail_made(c))) return why;
    Mem own;
    mem_open(&own);
    Words names = d ? d->names : c->mats;
    // What this picture is of: no rays and no patterns for the paint of what is in another set. A
    // detailed model may show any of its own through.
    Flags here = {0};
    for (size_t i = 0; i < names.n; i++) PUSH(&own, here, d != NULL);
    for (size_t i = 0; i < c->slot.n; i++) if (s->on.p[i] && c->slot.p[i] < here.n) here.p[c->slot.p[i]] = 1;
    // Which of them are metal, for what lies beside it: wood goes dark round iron. And each material's paint told of it.
    Numbers metal = {0};
    Mats painted = {0};
    for (size_t i = 0; i < t->mats.n; i++) {
        bool is = false;
        for (size_t k = 0; k < names.n; k++) is |= here.p[k] && !strcmp(names.p[k], t->mats.p[i].name);
        if (is) PUSH(&own, painted, t->mats.p[i]);
    }
    for (size_t k = 0; k < names.n; k++) {
        bool is = false;
        for (size_t i = 0; i < painted.n && here.p[k]; i++) {
            const Mat *p = &painted.p[i];
            const Field *f = p->coats.n && !strcmp(p->name, names.p[k]) ? p->coats.p[0].metal : NULL;
            is |= f && f->is == F_NUM && f->a > 0.9;
        }
        if (is) PUSH(&own, metal, (uint32_t)k);
    }
    for (size_t i = 0; i < painted.n; i++) {
        Coats told_ = {0};
        for (size_t k = 0; k < painted.p[i].coats.n; k++) { PUSH(&own, told_, coat_copy(&own, &painted.p[i].coats.p[k])); beside(&told_.p[k], metal); }
        painted.p[i].coats = told_;
    }
    // Nothing of it goes by what its materials are called, but how dense each is.
    Floats dense = {0};
    for (size_t i = 0; i < names.n; i++) PUSH(&own, dense, (float)dense_of(t, names.p[i]));
    blake3_hasher h;
    blake3_hasher_init(&h);
    uint32_t much[4] = {t->size, t->margin, t->keep, t->rough}, said_dense = t->dense.n != 0;
    TOLD(&h, much); TOLD(&h, said_dense); TOLD(&h, t->cage);
    told(&h, dense.p, dense.n * 4);
    told(&h, s->on.p, s->on.n);
    told_mesh(&h, c->mesh, true);
    if (d) { TOLD(&h, BAKED_AS); TOLD(&h, d->from->own); told_mesh(&h, d->mesh, true); told_ways(&h, &d->from->ways); }
    ShelfKey key = told_all(&h);
    float uv_ms = 0.f, bake_ms = 0.f;
    Baked *b = bake(c, t, s->on, dense, &key, &uv_ms, &bake_ms, &why);
    if (!b) { mem_close(&own); return why; }
    if (d && !d->ready) ready(c, b->cage);
    Model model = bake_model(&own, c->mesh, &b->layout, b->tangent);
    if (with->texels) {
        texels_of(c, t, s, &model, d ? d->ready : NULL, b, names);
        give(with->kept, KEEP_BAKED, &key, b, baked_bytes(b));
        mem_close(&own);
        return NULL;
    }

    // What the paint asks of the shape, and how much sky each place sees, for the red of ORM.
    CoatRefs coats = {0}, over = {0};
    for (size_t i = 0; i < painted.n; i++) for (size_t k = 0; k < painted.p[i].coats.n; k++) PUSH(&own, coats, &painted.p[i].coats.p[k]);
    for (size_t i = 0; i < t->over.n; i++) { PUSH(&own, coats, &t->over.p[i]); PUSH(&own, over, &t->over.p[i]); }
    Field shade = {.is = F_AO, .a = c->shade};
    Fields wanted = {0};
    PUSH(&own, wanted, shade);
    for (size_t i = 0; i < coats.n; i++) EACH_FIELD(coats.p[i], f) want(&own, &wanted, f);
    double at = now();
    probe(c, t, b, &model, &wanted, &key);
    // From here on it is only read, and no ray is sent.
    if (d && !--d->sets) bake_high_bare(d->ready);
    bake_ms += ms(at);

    // The patterns this painting runs, with what an earlier one worked out of them on this bake. Each is a number a pixel, 64 MB of a picture of
    // 4096 px. Those the heights and the colours both ask for come first, which would be worked out twice within this very painting; the others are
    // of use to the next one alone, and take half the room.
    const size_t side = t->size, each = side * side * 4;
    Patterns patterns = {0}, tall = {0}, all_ = {0};
    for (size_t i = 0; i < coats.n; i++) {
        const Coat *a = coats.p[i];
        if (a->height) { patterns_of(&own, &tall, a->height); patterns_of(&own, &tall, a->mask); }
        EACH_FIELD(a, f) if (f != a->height) patterns_of(&own, &all_, f);
    }
    for (size_t i = 0; i < all_.n; i++) if (in_patterns(&tall, &all_.p[i])) PUSH(&own, patterns, all_.p[i]);
    const size_t twice_ = patterns.n, room[2] = {((size_t)640 << 20) / each, ((size_t)256 << 20) / each};
    for (size_t i = 0; i < tall.n; i++) if (!in_patterns(&patterns, &tall.p[i])) PUSH(&own, patterns, tall.p[i]);
    for (size_t i = 0; i < all_.n; i++) if (!in_patterns(&patterns, &all_.p[i])) PUSH(&own, patterns, all_.p[i]);
    const size_t most_ = twice_ > room[1] ? (twice_ < room[0] ? twice_ : room[0]) : room[1];
    if (patterns.n > most_) patterns.n = most_;
    Kepts worked = {0};
    struct { ShelfKey key; Noise *n; } *noise = NULL;
    size_t cap = 0;
    noise = mem_grow(&own, noise, &cap, patterns.n + 1, sizeof *noise);
    for (size_t i = 0; i < patterns.n; i++) {
        noise[i].key = field_key(&own, &key, &(Field){.is = F_NOISE, .noise = patterns.p[i]});
        noise[i].n = take(with->kept, KEEP_NOISE, &noise[i].key);
        if (!noise[i].n) { noise[i].n = again_memory(sizeof(Noise), offsetof(Noise, mem)); noise[i].n->w = worked_new(&noise[i].n->mem, side); }
        PUSH(&own, worked, (Kept){patterns.p[i], noise[i].n->w});
    }
    at = now();
    Painted *last = take(with->kept, KEEP_PAINTED, &key);
    Bytes had;
    if (!last && shelf_get(&own, shelf, "painted", &key, &had)) last = again_unpack(&(ShelfRead){had.p, had.n}, b->faces, with->threads);

    PaintAsk ask = {
        .model = &model, .high = d ? d->ready : NULL, .faces = b->faces, .hits = b->hits, .side = side, .margin = t->margin > 4 ? t->margin : 4,
        .over = over, .shaded = true, .shade = shade, .worked = worked, .deep = t->out == OUT_PNG16 || t->out == OUT_DDS,
        .grained = t->grain > 0., .grain = b->layout.said.density, .last = last, .stop = with->stop,
    };
    for (size_t i = 0; i < names.n; i++) {
        // What is said of them is kept with the pictures, which go by no names: they are put in where it is read.
        paint_say(&own, &ask.names, "\2%zu\2", i);
        Slot slot = {0};
        for (size_t k = 0; k < painted.n && !slot.is; k++) if (!strcmp(painted.p[k].name, names.p[i])) {
            slot.is = true;
            for (size_t j = 0; j < painted.p[k].coats.n; j++) PUSH(&own, slot.coats, &painted.p[k].coats.p[j]);
        }
        PUSH(&own, ask.layers, slot);
    }
    Done done = paint_all(c->m, &ask, b->probes, with->stuffs, with->threads);
    if (done.painted) {
        drop(KEEP_PAINTED, last);
        if (shelf && shelf->dir && now() - at >= shelf->worth) {
            Mem one;
            Bytes o;
            mem_open(&one);
            size_t most_ = done.painted->raw.n * 10 + side * side / 8;
            for (size_t i = 0; i < done.painted->files.n; i++) most_ += done.painted->files.p[i].png.n;
            shelf_begin(&one, &o, most_);
            again_pack(&one, &o, done.painted);
            shelf_end(&one, shelf, "painted", &key, &o);
            mem_close(&one);
        }
        give(with->kept, KEEP_PAINTED, &key, done.painted, paint_bytes(done.painted));
    } else if (last) give(with->kept, KEEP_PAINTED, &key, last, paint_bytes(last));
    for (size_t i = 0; i < patterns.n; i++) give(with->kept, KEEP_NOISE, &noise[i].key, noise[i].n, mem_held(&noise[i].n->mem));

    const UvSaid *u = &b->layout.said;
    Said said = {
        .size = t->size, .pieces = u->pieces, .coverage = to(u->coverage, 1e3f), .stretch = to(u->stretch, 1e3f), .worst_stretch = t->alike ? leastf(to(u->worst, 1e3f), 1.f) : to(u->worst, 1e3f), .px_per_m = roundf(u->density),
        .overlaps = u->overlaps, .has_high = d != NULL, .missed = d ? to(b->missed, 1e4f) : 0.f, .cage = d ? to(bake_cage(d->ready), 1e5f) : 0.f,
        .mean = to(done.mean, 1e3f), .dark = to(done.dark, 1e3f), .light = to(done.light, 1e3f), .memory_mb = memory(t->size, &done.files),
        .uv_ms = uv_ms, .bake_ms = to(bake_ms, 10.f), .paint_ms = ms(at), .notes = done.notes, .flaws = "",
    };
    if (b->flaws.n) { Bytes w = {0}; bytes_put(c->m, &w, b->flaws.p, b->flaws.n); bytes_put(c->m, &w, "", 1); said.flaws = (const char *)w.p; }
    if (d && !t->rough) mislaid(c, b, &model, d->ready, &names, &painted, &shade, side, &said.notes);
    for (size_t i = 0; i < b->layout.uv.n; i++) {
        const V2 *x = &b->layout.uv.p[i];
        if (AT(b->layout.piece, i / 3) != NONE && !(x->c[0] >= -1e-4f && x->c[0] <= 1.0001f && x->c[1] >= -1e-4f && x->c[1] <= 1.0001f)) said.outside++;
    }
    SIZED(c->m, s->uv, b->layout.uv.n); copy(s->uv.p, b->layout.uv.p, s->uv.n * sizeof(V2));
    SIZED(c->m, s->tangent, b->tangent.n); copy(s->tangent.p, b->tangent.p, s->tangent.n * sizeof(V4));
    bool grained = has_pic(&done.files, PIC_GRAIN);
    s->maps = (Maps){.size = t->size, .material = "", .green = t->green, .out = t->out, .files = done.files, .said = said, .grained = grained,
        .metres = grained ? (float)t->size / mostf(u->density, 1e-6f) : 0.f, .strength = grained ? (float)t->grain : 0.f};
    s->there = !done.stopped;
    give(with->kept, KEEP_BAKED, &key, b, baked_bytes(b));
    mem_close(&own);
    return done.stopped ? "stopped" : NULL;
}

// ---- a set's pictures on the disk
static ShelfKey set_key(Call *c, const ShelfKey *high, Flags on, const Sheet *t) {
    blake3_hasher h;
    blake3_hasher_init(&h);
    Mem own;
    mem_open(&own);
    uint32_t much[8] = {t->size, t->margin, t->keep, t->rough, t->out, t->green, t->lightmap, high != NULL};
    TOLD(&h, much); TOLD(&h, t->cage); TOLD(&h, t->grain); TOLD(&h, c->shade);
    for (size_t i = 0; i < t->dense.n; i++) { told(&h, t->dense.p[i].name, strlen(t->dense.p[i].name)); TOLD(&h, t->dense.p[i].by); }
    TOLD(&h, t->dense.n);
    told_coats(&h, &own, &t->over);
    Flags worn = {0};
    for (size_t i = 0; i < c->mats.n; i++) { PUSH(&own, worn, 0); told(&h, c->mats.p[i], strlen(c->mats.p[i])); }
    for (size_t i = 0; i < on.n; i++) if (on.p[i] && c->slot.p[i] < worn.n) worn.p[c->slot.p[i]] = 1;
    // Of the other materials nothing: another set's paint is no business of this one. But of a detailed model any of its own may show through,
    // and what they are is not known before it is made.
    for (size_t i = 0; i < t->mats.n; i++) {
        bool is = high != NULL;
        for (size_t k = 0; k < c->mats.n && !is; k++) is = worn.p[k] && !strcmp(c->mats.p[k], t->mats.p[i].name);
        if (is) { told(&h, t->mats.p[i].name, strlen(t->mats.p[i].name)); told_coats(&h, &own, &t->mats.p[i].coats); }
    }
    if (high) { TOLD(&h, BAKED_AS); TOLD(&h, high->b); TOLD(&h, c->detail->from->own); }
    told(&h, on.p, on.n);
    told_mesh(&h, c->mesh, false);
    mem_close(&own);
    return told_all(&h);
}
static void put_text(Mem *m, Bytes *o, const char *s) { shelf_list(m, o, s, strlen(s) + 1, 1); }
static void set_write(Shelf *shelf, const Set *s) {
    const Said *a = &s->maps.said;
    if (!shelf || !shelf->dir || (double)(a->uv_ms + a->bake_ms + a->paint_ms) < shelf->worth) return;
    Mem own;
    mem_open(&own);
    Bytes o = {0};
    SHELF_LIST(&own, &o, s->uv); SHELF_LIST(&own, &o, s->tangent);
    uint64_t whole_[4] = {a->pieces, a->overlaps, a->outside, a->notes.n};
    uint32_t flags[3] = {a->size, a->has_high, s->maps.grained};
    float real[12] = {a->coverage, a->stretch, a->worst_stretch, a->px_per_m, a->missed, a->cage, a->mean, a->dark, a->light, a->memory_mb, s->maps.metres, s->maps.strength};
    SHELF_ONE(&own, &o, whole_); SHELF_ONE(&own, &o, flags); SHELF_ONE(&own, &o, real);
    for (size_t i = 0; i < a->notes.n; i++) put_text(&own, &o, a->notes.p[i]);
    if (a->has_high) put_text(&own, &o, a->flaws ? a->flaws : "");
    uint64_t files = s->maps.files.n;
    SHELF_ONE(&own, &o, files);
    for (size_t i = 0; i < s->maps.files.n; i++) { uint32_t is = s->maps.files.p[i].is; SHELF_ONE(&own, &o, is); SHELF_LIST(&own, &o, s->maps.files.p[i].png); }
    shelf_put(shelf, "maps", &s->key, &o);
    mem_close(&own);
}
static bool set_read(Mem *m, Mem *own, const Shelf *shelf, const Sheet *t, size_t corners, Set *s) {
    Bytes b;
    if (!shelf_get(own, shelf, "maps", &s->key, &b)) return false;
    ShelfRead r = {b.p, b.n};
    uint64_t w[4], files;
    uint32_t flags[3];
    float f[12];
    Maps maps = {.size = t->size, .material = "", .green = t->green, .out = t->out};
    if (!SHELF_NEXT(m, &r, s->uv) || !SHELF_NEXT(m, &r, s->tangent) || s->uv.n != corners || s->tangent.n != corners || !SHELF_THAT(&r, w) || !SHELF_THAT(&r, flags) || !SHELF_THAT(&r, f)) return false;
    maps.said = (Said){.size = flags[0], .pieces = (size_t)w[0], .overlaps = (size_t)w[1], .outside = (size_t)w[2], .has_high = flags[1] != 0, .coverage = f[0], .stretch = f[1], .worst_stretch = f[2],
        .px_per_m = f[3], .missed = f[4], .cage = f[5], .mean = f[6], .dark = f[7], .light = f[8], .memory_mb = f[9]};
    maps.grained = flags[2] != 0; maps.metres = f[10]; maps.strength = f[11];
    for (uint64_t i = 0; i < w[3]; i++) { Bytes n; if (!SHELF_NEXT(m, &r, n) || !n.n || n.p[n.n - 1]) return false; PUSH(m, maps.said.notes, (const char *)n.p); }
    maps.said.flaws = "";
    if (maps.said.has_high) { Bytes n; if (!SHELF_NEXT(m, &r, n) || !n.n || n.p[n.n - 1]) return false; maps.said.flaws = (const char *)n.p; }
    if (!SHELF_THAT(&r, files)) return false;
    for (; files; files--) {
        uint32_t is;
        Pic p = {0};
        if (!SHELF_THAT(&r, is) || is >= PIC_KINDS || !SHELF_NEXT(m, &r, p.png)) return false;
        p.is = is;
        PUSH(m, maps.files, p);
    }
    if (r.n) return false;
    s->maps = maps;
    return s->there = true;
}

// ---- all sets
static void put_s(Mem *m, Bytes *b, const char *s) { bytes_put(m, b, s, strlen(s)); }
static const char *end_s(Mem *m, Bytes *b) { bytes_put(m, b, "", 1); return (const char *)b->p; }
static void put_names(Mem *m, Bytes *b, Words w) { for (size_t i = 0; i < w.n; i++) { if (i) put_s(m, b, ", "); put_s(m, b, w.p[i]); } }
/// What is said of a painting, with the names its slots stand for.
static const char *named(Mem *m, const char *note, Words mats) {
    if (!strchr(note, 2)) return note;
    Bytes out = {0};
    while (*note) {
        const char *end = *note == 2 ? strchr(note + 1, 2) : NULL;
        if (!end) { bytes_put(m, &out, note++, 1); continue; }
        size_t slot = 0;
        for (const char *c = note + 1; c < end; c++) slot = slot * 10 + (size_t)(*c - '0');
        // What the fine make alone is of has no name here.
        put_s(m, &out, slot < mats.n ? mats.p[slot] : "its high=");
        note = end + 1;
    }
    return end_s(m, &out);
}
/// Which set each material of the model is in: 0 for the model's own, then those with a name; NONE for one that is not painted.
static uint32_t whose_of(const Sheet *t, const char *name) {
    for (size_t i = 0; i < t->sets.n; i++) for (size_t k = 0; k < t->sets.p[i].mats.n; k++) if (!strcmp(t->sets.p[i].mats.p[k], name)) return (uint32_t)i + 1;
    for (size_t i = 0; i < t->mats.n; i++) if (!strcmp(t->mats.p[i].name, name)) return 0;
    return NONE;
}
static const char *no_part(Mem *m, const char *name, Words mats, const char *before) {
    Bytes b = {0};
    put_s(m, &b, before); put_s(m, &b, ", and no part of "); put_s(m, &b, name); put_s(m, &b, " is of those: its materials are "); put_names(m, &b, mats);
    return end_s(m, &b);
}
static Sheet sheet_for(const Sheet *t, size_t k) {
    Sheet out = *t;
    if (k) { out.size = t->sets.p[k - 1].size; out.margin = t->sets.p[k - 1].margin; out.alike = t->sets.p[k - 1].keep; out.keep |= out.alike; }
    return out;
}
static void set_values(Mem *m, Mesh *mesh, const char *name, uint32_t by, Data d) { if (!mesh_set(m, mesh, name, by, &d)) give_up("a layer that is not as long as its mesh"); }

static const char *apply(Call *c, Mesh *mesh, Words *mats, SheetPaint paint, Maps *out) {
    Mem *m = c->m, *own = &c->own;
    const Sheet *t = paint.t;
    size_t faces = faces_of(mesh);
    if (mesh_wrong(mesh) || mesh->corners.n != faces * 3) return "a texture is painted on a mesh of triangles, and this is none";
    const uint32_t *mat = layer_of(mesh, "mat", OF_U32, BY_FACE);
    for (size_t f = 0; f < faces; f++) PUSH(own, c->slot, mat ? mat[f] : 0);
    Ids whose = {0};
    Flags worn = {0};
    for (size_t i = 0; i < mats->n; i++) PUSH(own, whose, whose_of(t, mats->p[i]));
    for (size_t k = 0; k <= t->sets.n; k++) PUSH(own, worn, 0);
    for (size_t f = 0; f < faces; f++) { uint32_t s = c->slot.p[f]; if (s < whose.n && whose.p[s] != NONE) worn.p[whose.p[s]] = 1; }
    bool any = false;
    for (size_t k = 0; k < worn.n; k++) any |= worn.p[k];
    if (!any) {
        Bytes b = {0};
        Words names = {0};
        for (size_t i = 0; i < t->mats.n; i++) PUSH(own, names, t->mats.p[i].name);
        put_s(own, &b, "texture() paints "); put_names(own, &b, names);
        return no_part(m, c->name, *mats, end_s(own, &b));
    }
    for (size_t k = 1; k < worn.n; k++) if (!worn.p[k]) {
        Bytes b = {0};
        put_s(own, &b, "texture() set \""); put_s(own, &b, t->sets.p[k - 1].name); put_s(own, &b, "\" is of "); put_names(own, &b, t->sets.p[k - 1].mats);
        return no_part(m, c->name, *mats, end_s(own, &b));
    }
    for (size_t k = 0; k < worn.n; k++) { Sheet s = sheet_for(t, k); if (worn.p[k] && (!s.size || s.size > 32768)) return "a texture's size is from 1 to 32768 pixels"; }
    Shelf *shelf = c->with->kept ? c->with->kept->shelf : NULL;
    if (shelf && !shelf->dir) shelf = NULL;
    ShelfKey high = {0};
    if (c->detail && shelf) {
        const SheetHigh *d = c->detail->from;
        if (d->later) high = d->later->key;
        else {
            blake3_hasher h;
            blake3_hasher_init(&h);
            for (size_t i = 0; i < d->names.n; i++) told(&h, d->names.p[i], strlen(d->names.p[i]));
            if (mesh_wrong(d->mesh)) return "the detailed model is no mesh of triangles";
            told_mesh(&h, d->mesh, false);
            told_ways(&h, &d->ways);
            high = told_all(&h);
        }
    }
    // The model's own material first, so the biggest draw comes first.
    Sets done = {0};
    bool all = true;
    for (size_t k = 0; k < worn.n; k++) if (worn.p[k]) {
        Set s = {.k = k};
        Sheet one = sheet_for(t, k);
        for (size_t f = 0; f < faces; f++) PUSH(own, s.on, c->slot.p[f] < whose.n && whose.p[c->slot.p[f]] == k);
        if (shelf && !c->with->texels) { s.key = set_key(c, c->detail ? &high : NULL, s.on, &one); set_read(m, own, shelf, &one, mesh->corners.n, &s); }
        all &= s.there;
        PUSH(own, done, s);
    }
    Sheet real;
    if (!all && paint.real) { const char *why = paint.real(paint.of, own, &real); if (why) return why; t = &real; }
    for (size_t i = 0; c->detail && i < done.n; i++) c->detail->sets += !done.p[i].there;
    for (size_t i = 0; i < done.n; i++) {
        Set *s = &done.p[i];
        if (!s->there) {
            if (s->k > t->sets.n) return "the paint that was made has other sets than was said";
            Sheet one = sheet_for(t, s->k);
            s->uv.n = s->tangent.n = 0;
            c->set = s->k ? t->sets.p[s->k - 1].name : NULL;
            const char *why = lay(c, &one, s);
            if (why) return why;
            if (c->with->texels) continue;
            set_write(shelf, s);
        }
        Bytes b = {0};
        put_s(m, &b, "M_"); put_s(m, &b, sheet_bare(c->name));
        if (s->k) { put_s(m, &b, "_"); put_s(m, &b, paint.t->sets.p[s->k - 1].name); }
        s->maps.material = end_s(m, &b);
        for (size_t k = 0; k < s->maps.said.notes.n; k++) s->maps.said.notes.p[k] = named(m, s->maps.said.notes.p[k], *mats);
    }
    if (c->with->texels) return SHEET_TEXELS;
    for (size_t i = 0; i < mats->n; i++) if (whose.p[i] == NONE) PUSH(m, done.p[0].maps.said.unpainted, mats->p[i]);

    Words names = {0};
    Ids goes = {0};
    for (size_t i = 0; i < done.n; i++) PUSH(m, names, done.p[i].maps.material);
    for (size_t i = 0; i < mats->n; i++) {
        uint32_t is = 0;
        for (size_t k = done.n; k-- > 0;) if (done.p[k].k == whose.p[i]) is = (uint32_t)k;
        if (whose.p[i] == NONE) { is = (uint32_t)names.n; PUSH(m, names, mats->p[i]); }
        PUSH(own, goes, is);
    }
    *mats = names;
    Ids slot = {0};
    for (size_t f = 0; f < faces; f++) PUSH(own, slot, c->slot.p[f] < goes.n ? goes.p[c->slot.p[f]] : 0);
    set_values(m, mesh, "mat", BY_FACE, (Data){.kind = OF_U32, .u32 = slot});
    if (t->lightmap) {
        Flags on = {0};
        Floats dense = {0};
        for (size_t f = 0; f < faces; f++) { PUSH(own, on, 1); PUSH(own, dense, 1.f); }
        set_values(m, mesh, "uv2", BY_CORNER, (Data){.kind = OF_V2, .v2 = uv_unwrap(own, mesh, on, (UvAsk){.size = 256, .margin = 2}, dense, c->with->threads).uv});
    }
    size_t n = mesh->corners.n;
    const V2 *was = layer_of(mesh, "uv", OF_V2, BY_CORNER);
    V2s uv = {0};
    V3s way = {0};
    Floats side = {0};
    SIZED(own, uv, n); SIZED(own, way, n); SIZED(own, side, n);
    for (size_t i = 0; i < n; i++) {
        const Set *s = &done.p[0];
        uv.p[i] = was ? was[i] : (V2){{0.f, 0.f}};
        for (size_t k = 0; k < done.n; k++) if (done.p[k].on.p[i / 3]) { s = &done.p[k]; uv.p[i] = AT(s->uv, i); }
        const float *g = AT(s->tangent, i).c;
        way.p[i] = v3(g[0], g[1], g[2]);
        side.p[i] = g[3];
    }
    set_values(m, mesh, "tangent", BY_CORNER, (Data){.kind = OF_V3, .v3 = way});
    set_values(m, mesh, "tangent_w", BY_CORNER, (Data){.kind = OF_F32, .f32 = side});
    set_values(m, mesh, "uv", BY_CORNER, (Data){.kind = OF_V2, .v2 = uv});
    *out = done.p[0].maps;
    for (size_t i = 1; i < done.n; i++) PUSH(m, out->others, done.p[i].maps);
    return NULL;
}
const char *sheet_apply(Mem *m, const char *name, Mesh *mesh, Words *mats, const SheetHigh *high, SheetPaint paint, double shade, const SheetWith *with, Maps *out) {
    Detail d = {.from = high};
    Call c = {.m = m, .name = name, .mesh = mesh, .mats = *mats, .detail = high ? &d : NULL, .shade = shade, .with = with, .since = clock_of(with->kept)};
    mem_open(&c.own);
    const char *why = apply(&c, mesh, mats, paint, out);
    if (why) { Bytes b = {0}; put_s(m, &b, why); why = end_s(m, &b); }     // it may lie in what goes now
    bake_high_bare(d.ready);
    mem_close(&c.own);
    return why;
}

// ---- a picture that repeats
bool sheet_tile(Mem *m, const TileAsk *t, const SheetWith *with, Maps *out) {
    double from = now();
    float wide = (float)t->metres, side = (float)t->size;
    Mem own;
    mem_open(&own);
    V3s at = {0}, up = {0};
    Tris tris = {0};
    static const float CORNER[6][2] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    PUSH(&own, at, v3(0.f, 0.f, 0.f)); PUSH(&own, at, v3(wide, 0.f, 0.f)); PUSH(&own, at, v3(wide, wide, 0.f)); PUSH(&own, at, v3(0.f, wide, 0.f));
    PUSH(&own, tris, (Tri){{0, 1, 2}}); PUSH(&own, tris, (Tri){{0, 2, 3}});
    Mesh mesh = mesh_of_tris(&own, at, tris);
    Layout l = {0};
    V4s tangent = {0};
    for (int i = 0; i < 6; i++) {
        PUSH(&own, up, v3(0.f, 0.f, 1.f));
        PUSH(&own, l.uv, (V2){{CORNER[i][0], CORNER[i][1]}});
        PUSH(&own, l.flat, (V2){{CORNER[i][0] * wide, CORNER[i][1] * wide}});
        PUSH(&own, tangent, (V4){{1.f, 0.f, 0.f, 1.f}});
    }
    PUSH(&own, l.piece, 0); PUSH(&own, l.piece, 0);
    set_values(&own, &mesh, "normal", BY_CORNER, (Data){.kind = OF_V3, .v3 = up});
    size_t twice;
    Ids faces = bake_raster(&own, &l, t->size, 0, with->threads, &twice);
    Model model = bake_model(&own, &mesh, &l, tangent);
    // A small one holds its last millimetre itself.
    bool fine = wide / side > 4e-4f;
    Coats coats = {0};
    for (size_t i = 0; i < t->coats.n; i++) {
        Coat flat = paint_flat(&own, &t->coats.p[i]);
        PUSH(&own, coats, coat_copy(&own, &flat));
        Coat *c = &coats.p[i];
        if (!fine) { c->grain = 0; c->grain_scale = 0.; EACH_FIELD(c, f) field_each((Field *)f, no_tile, NULL); }
    }
    // The patterns both the heights and the colours ask for are worth keeping from the one to the other.
    Patterns tall = {0}, others = {0};
    for (size_t i = 0; i < coats.n; i++) {
        const Coat *c = &coats.p[i];
        if (c->height) { patterns_of(&own, &tall, c->height); patterns_of(&own, &tall, c->mask); }
        EACH_FIELD(c, f) if (f != c->height) patterns_of(&own, &others, f);
    }
    PaintAsk ask = {.model = &model, .faces = faces, .side = t->size, .tiled = true, .tile = wide, .deep = t->out == OUT_PNG16 || t->out == OUT_DDS, .grained = fine, .grain = fine ? side / wide : 0.f, .stop = with->stop};
    for (size_t i = 0; i < others.n; i++) if (in_patterns(&tall, &others.p[i])) PUSH(&own, ask.worked, (Kept){others.p[i], worked_new(&own, t->size)});
    PUSH(&own, ask.names, t->name);
    Slot slot = {.is = true};
    for (size_t i = 0; i < coats.n; i++) PUSH(&own, slot.coats, &coats.p[i]);
    PUSH(&own, ask.layers, slot);
    Done done = paint_all(m, &ask, (Probes){0}, with->stuffs, with->threads);
    paint_done(done.painted);
    for (size_t i = 0; i < ask.worked.n; i++) worked_done(ask.worked.p[i].w);
    bool grained = has_pic(&done.files, PIC_GRAIN);
    Said said = {.size = t->size, .pieces = 1, .coverage = 1.f, .stretch = 1.f, .worst_stretch = 1.f, .px_per_m = roundf(side / wide), .mean = to(done.mean, 1e3f), .dark = to(done.dark, 1e3f), .light = to(done.light, 1e3f),
        .memory_mb = memory(t->size, &done.files), .paint_ms = ms(from), .notes = done.notes};
    *out = (Maps){.size = t->size, .material = t->name, .green = t->green, .out = t->out, .files = done.files, .said = said, .grained = grained, .metres = grained ? wide : 0.f, .strength = grained ? 1.f : 0.f};
    mem_close(&own);
    return !done.stopped;
}

SheetFiles sheet_beside(Mem *m, const Maps *maps, bool godot, SheetGrain grain, unsigned threads) {
    static const struct { const char *png, *dds; PictureOf of; } END[5] = {{"BC.png", "BC.dds", OF_COLOR}, {"N.png", "N.dds", OF_NORMAL}, {"ORM.png", "ORM.dds", OF_DATA}, {"E.png", "E.dds", OF_COLOR}, {"T.png", "T.dds", OF_DATA}};
    bool down = maps->green == GREEN_UNREAL && !godot;
    SheetFiles out = {0};
    for (size_t i = 0; i < maps->files.n; i++) {
        const Pic *p = &maps->files.p[i];
        SheetFile f = {0};
        if (p->is == PIC_GRAIN) {
            // Numbers of tiles: no packing, and no smaller copies.
            Wrong w;
            f.end = "Grain.png";
            if (!godot && maps->grained && grain && grain(m, p->png.p, p->png.n, maps->metres, maps->strength, &f.b, &w)) PUSH(m, out, f);
            continue;
        }
        if (p->is > PIC_GLOW && p->is != PIC_CLEAR) continue;
        const size_t as = p->is == PIC_CLEAR ? 4 : p->is;
        bool turn = p->is == PIC_NORMAL && down;
        if (maps->out == OUT_DDS) {
            Mem own;
            mem_open(&own);
            V3s px = paint_fine(&own, p->png);
            for (size_t k = 0; k < px.n && turn; k++) px.p[k].c[1] = 255.f - px.p[k].c[1];
            f.end = END[as].dds;
            bool ok = bc_dds(m, px, maps->size, END[as].of, threads, &f.b);
            mem_close(&own);
            if (ok) PUSH(m, out, f);
            continue;
        }
        f.end = END[as].png;
        f.b = turn ? paint_green_down(m, p->png) : p->png;
        PUSH(m, out, f);
    }
    return out;
}
