// A finished asset as bytes and back (built.h). One walk does both, so what is written and what is read cannot come apart.
#include "built/built.h"

typedef struct { Mem *m; Bytes *to; ShelfRead from; bool ok; } Io;      // `to` NULL: it is read
static void bytes_io(Io *o, void *p, size_t n) {
    if (o->to) bytes_put(o->m, o->to, p, n);
    else if (o->ok) o->ok = shelf_that(&o->from, p, n);
}
#define ONE_IO(o, x) bytes_io(o, &(x), sizeof(x))
/// Any list of plain numbers.
#define LIST_IO(o, list) do { if ((o)->to) SHELF_LIST((o)->m, (o)->to, list); else if ((o)->ok) (o)->ok = SHELF_NEXT((o)->m, &(o)->from, list); } while (0)
/// How many there are of what is walked one by one: each takes a byte at least, so no more than are left.
static size_t many_io(Io *o, size_t n) { uint64_t k = n; ONE_IO(o, k); if (!o->to && (!o->ok || k > o->from.n)) { o->ok = false; return 0; } return (size_t)k; }
static void flag_io(Io *o, bool *b) { uint8_t x = *b; ONE_IO(o, x); if (!o->to) { if (x > 1) o->ok = false; *b = x == 1; } }
static void size_io(Io *o, size_t *n) { uint64_t x = *n; ONE_IO(o, x); if (!o->to) *n = (size_t)x; }
static void word_io(Io *o, const char **w) {
    Bytes b = {0};
    uint8_t there = *w != NULL;
    ONE_IO(o, there);
    if (!o->to && there > 1) o->ok = false;
    if (!there || !o->ok) { if (!o->to) *w = NULL; return; }
    if (o->to) { shelf_list(o->m, o->to, *w, strlen(*w) + 1, 1); return; }
    LIST_IO(o, b);
    if (!o->ok) return;
    if (!b.n || b.p[b.n - 1] || strlen((const char *)b.p) + 1 != b.n) { o->ok = false; return; }
    *w = (const char *)b.p;
}
static void words_io(Io *o, Words *w) {
    size_t n = many_io(o, w->n);
    if (!o->to) *w = (Words){0};
    for (size_t i = 0; i < n && o->ok; i++) { const char *one = o->to ? w->p[i] : NULL; word_io(o, &one); if (!one) o->ok = false; else if (!o->to) PUSH(o->m, *w, one); }
}
static void mesh_io(Io *o, Mesh *m) {
    LIST_IO(o, m->at);
    LIST_IO(o, m->from);
    LIST_IO(o, m->corners);
    size_t n = many_io(o, m->layers.n);
    if (!o->to) m->layers = (Layers){0};
    for (size_t i = 0; i < n && o->ok; i++) {
        Layer l = {0};
        if (o->to) l = m->layers.p[i];
        word_io(o, &l.name);
        ONE_IO(o, l.by);
        ONE_IO(o, l.data.kind);
        if (!o->ok || !l.name) { o->ok = false; return; }
        switch (l.data.kind) {
            case OF_F32: LIST_IO(o, l.data.f32); break;
            case OF_V2: LIST_IO(o, l.data.v2); break;
            case OF_V3: LIST_IO(o, l.data.v3); break;
            case OF_RGBA8: LIST_IO(o, l.data.rgba); break;
            case OF_U32: LIST_IO(o, l.data.u32); break;
            default: o->ok = false; return;
        }
        if (!o->to && o->ok) PUSH(o->m, m->layers, l);
    }
    if (!o->to && o->ok && mesh_wrong(m)) o->ok = false;
    // A part's or a slot's number says how much room its reader asks for: past a million no recipe goes, only a file that was spoilt (sixteen million took gigabytes).
    if (!o->to) for (size_t i = 0; o->ok && i < m->layers.n; i++) {
        const Layer *l = &m->layers.p[i];
        if (l->data.kind == OF_U32 && (!strcmp(l->name, "part") || !strcmp(l->name, "mat"))) for (size_t k = 0; k < l->data.u32.n; k++) if (l->data.u32.p[k] >> 20) { o->ok = false; break; }
    }
}
static void said_io(Io *o, Said *s) {
    ONE_IO(o, s->size);
    size_io(o, &s->pieces); size_io(o, &s->overlaps); size_io(o, &s->outside);
    float *f[] = {&s->coverage, &s->stretch, &s->worst_stretch, &s->px_per_m, &s->missed, &s->cage, &s->mean, &s->dark, &s->light, &s->memory_mb, &s->uv_ms, &s->bake_ms, &s->paint_ms};
    for (size_t i = 0; i < sizeof f / sizeof *f; i++) ONE_IO(o, *f[i]);
    flag_io(o, &s->has_high);
    words_io(o, &s->unpainted);
    words_io(o, &s->notes);
}
static void maps_io(Io *o, Maps *x, bool deeper) {
    uint32_t green = x->green, out = x->out;
    ONE_IO(o, x->size);
    word_io(o, &x->material);
    ONE_IO(o, green);
    ONE_IO(o, out);
    if (!o->ok || !x->material || green > GREEN_GODOT || out > OUT_DDS) { o->ok = false; return; }
    x->green = (Green)green;
    x->out = (OutTo)out;
    size_t n = many_io(o, x->files.n);
    if (!o->to) x->files = (Pics){0};
    for (size_t i = 0; i < n && o->ok; i++) {
        Pic p = {0};
        if (o->to) p = x->files.p[i];
        uint32_t is = p.is;
        ONE_IO(o, is);
        LIST_IO(o, p.png);
        if (is >= PIC_KINDS) o->ok = false;
        p.is = (PicIs)is;
        if (!o->to && o->ok) PUSH(o->m, x->files, p);
    }
    said_io(o, &x->said);
    flag_io(o, &x->grained);
    ONE_IO(o, x->metres);
    ONE_IO(o, x->strength);
    n = many_io(o, x->others.n);
    if (!o->to) x->others = (MapsList){0};
    if (n && !deeper) { o->ok = false; return; }
    for (size_t i = 0; i < n && o->ok; i++) {
        Maps one = {0};
        if (o->to) one = x->others.p[i];
        maps_io(o, &one, false);
        if (!o->to && o->ok) PUSH(o->m, x->others, one);
    }
}
static void cloth_io(Io *o, ClothTold *s) {
    size_io(o, &s->part); size_io(o, &s->points); size_io(o, &s->crossings);
    double *f[] = {&s->seconds, &s->speed_mm, &s->stretch, &s->inside_mm};
    for (size_t i = 0; i < sizeof f / sizeof *f; i++) ONE_IO(o, *f[i]);
    flag_io(o, &s->settled);
    size_t n = many_io(o, s->wrong.n);
    if (!o->to) s->wrong = (ClothWrongs){0};
    for (size_t i = 0; i < n && o->ok; i++) {
        ClothWrong one = {0};
        if (o->to) one = s->wrong.p[i];
        word_io(o, &one.message); word_io(o, &one.fix); flag_io(o, &one.bad);
        if (!one.message || !one.fix) o->ok = false;
        if (!o->to && o->ok) PUSH(o->m, s->wrong, one);
    }
}
static void built_io(Io *o, Built *b, bool deeper) {
    word_io(o, &b->name);
    if (!b->name) { o->ok = false; return; }
    bytes_io(o, b->key, sizeof b->key);
    mesh_io(o, &b->mesh);
    words_io(o, &b->mats);
    size_t n = many_io(o, b->collision.n);
    if (!o->to) b->collision = (Meshes){0};
    for (size_t i = 0; i < n && o->ok; i++) { Mesh one = {0}; if (o->to) one = b->collision.p[i]; mesh_io(o, &one); if (!o->to && o->ok) PUSH(o->m, b->collision, one); }
    flag_io(o, &b->painted);
    if (b->painted && o->ok) maps_io(o, &b->maps, true);
    words_io(o, &b->notes);
    LIST_IO(o, b->glb);
    n = many_io(o, b->far.n);
    if (!o->to) b->far = (BuiltFars){0};
    for (size_t i = 0; i < n && o->ok; i++) { BuiltFar one = {0}; if (o->to) one = b->far.p[i]; size_io(o, &one.tris); LIST_IO(o, one.glb); if (!o->to && o->ok) PUSH(o->m, b->far, one); }
    n = many_io(o, b->cloth.n);
    if (!o->to) b->cloth = (ClothTolds){0};
    for (size_t i = 0; i < n && o->ok; i++) { ClothTold one = {0}; if (o->to) one = b->cloth.p[i]; cloth_io(o, &one); if (!o->to && o->ok) PUSH(o->m, b->cloth, one); }
    n = many_io(o, b->pieces.n);
    if (!o->to) b->pieces = (BuiltPieces){0};
    if (n && !deeper) { o->ok = false; return; }
    for (size_t i = 0; i < n && o->ok; i++) {
        V3 at = v3(0.f, 0.f, 0.f);
        Built *one = NEW(o->m, Built, {0});
        if (o->to) { *one = *b->pieces.p[i].is; at = b->pieces.p[i].at; }
        ONE_IO(o, at);
        built_io(o, one, false);
        if (!o->to && o->ok) PUSH(o->m, b->pieces, (BuiltPiece){one, at});
    }
}
void built_write(Mem *m, Bytes *to, const Built *b) {
    Built one = *b;                                     // the walk does not change what it writes
    Io o = {.m = m, .to = to, .ok = true};
    built_io(&o, &one, true);
}
void built_maps_write(Mem *m, Bytes *to, const Maps *x) { Maps one = *x; Io o = {.m = m, .to = to, .ok = true}; maps_io(&o, &one, true); }
bool built_maps_back(Mem *m, const uint8_t *p, size_t n, Maps *out) { Io o = {.m = m, .from = {p, n}, .ok = true}; *out = (Maps){0}; maps_io(&o, out, true); return o.ok && !o.from.n; }
bool built_back(Mem *m, const uint8_t *p, size_t n, const RStuffs *stuffs, unsigned threads, Built *out) {
    Io o = {.m = m, .from = {p, n}, .ok = true};
    *out = (Built){0};
    built_io(&o, out, true);
    if (!o.ok || o.from.n) return false;
    out->stuffs = *stuffs;
    built_whole(m, out, threads);
    for (size_t i = 0; i < out->pieces.n; i++) { Built *one = (Built *)(uintptr_t)out->pieces.p[i].is; one->stuffs = *stuffs; if (out->painted) { built_whole(m, one, threads); one->worn = out->worn; } else built_whole(m, one, threads); }
    return true;
}
