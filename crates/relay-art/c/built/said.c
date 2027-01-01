// A finished asset as bytes and back (built.h). One walk does both, so what is written and what is read cannot come apart.
#include "built/built.h"
#include "paint/walk.h"

static void words_io(Io *o, Words *w) {
    size_t n = many_io(o, w->n);
    if (!o->to) *w = (Words){0};
    for (size_t i = 0; i < n && o->ok; i++) { const char *one = o->to ? w->p[i] : NULL; word_io(o, &one); if (!one) o->ok = false; else if (!o->to) PUSH(o->m, *w, one); }
}
static void said_io(Io *o, Said *s) {
    ONE_IO(o, s->size);
    size_io(o, &s->pieces); size_io(o, &s->overlaps); size_io(o, &s->outside);
    float *f[] = {&s->coverage, &s->stretch, &s->worst_stretch, &s->px_per_m, &s->missed, &s->cage, &s->mean, &s->dark, &s->light, &s->memory_mb, &s->uv_ms, &s->bake_ms, &s->paint_ms};
    for (size_t i = 0; i < sizeof f / sizeof *f; i++) ONE_IO(o, *f[i]);
    flag_io(o, &s->has_high);
    words_io(o, &s->unpainted);
    words_io(o, &s->notes);
    if (s->has_high) word_io(o, &s->flaws);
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
/// How its mesh is and what is to be seen of it, once somebody has looked: that takes longer than all else on the way back.
static void told_io(Io *o, Built *b) {
    flag_io(o, &b->told);
    if (!b->told || !o->ok) return;
    Report *r = &b->report;
    size_t *n[] = {&r->points, &r->faces, &r->tris, &r->edges, &r->open, &r->crowded, &r->flipped, &r->flat, &r->shells, &r->inside_out};
    for (size_t i = 0; i < sizeof n / sizeof *n; i++) size_io(o, SPOT(n, i));
    ONE_IO(o, r->genus); ONE_IO(o, r->volume); ONE_IO(o, r->area); ONE_IO(o, r->lo); ONE_IO(o, r->hi); ONE_IO(o, r->leak);
    flag_io(o, &r->closed); flag_io(o, &r->leaks);
    const size_t many = many_io(o, b->looks.n), faces = faces_of(&b->mesh);
    if (!o->to) b->looks = (BuiltLooks){0};
    for (size_t i = 0; i < many && o->ok; i++) {
        BuiltLook one = {0};
        if (o->to) one = AT(b->looks, i);
        word_io(o, &one.check); word_io(o, &one.message); word_io(o, &one.fix); size_io(o, &one.face);
        if (!one.check || !one.message || !one.fix || (one.face != SIZE_MAX && one.face >= faces)) o->ok = false;
        if (!o->to && o->ok) PUSH(o->m, b->looks, one);
    }
}
static void built_io(Io *o, Built *b, bool deeper) {
    word_io(o, &b->name);
    if (!b->name) { o->ok = false; return; }
    bytes_io(o, b->key, sizeof b->key);
    mesh_io(o, &b->mesh);
    if (!o->to && o->ok && !mesh_by_threes(&b->mesh)) o->ok = false;
    told_io(o, b);
    words_io(o, &b->mats);
    size_t n = many_io(o, b->collision.n);
    if (!o->to) b->collision = (Meshes){0};
    for (size_t i = 0; i < n && o->ok; i++) { Mesh one = {0}; if (o->to) one = b->collision.p[i]; mesh_io(o, &one); if (!o->to && o->ok && !mesh_by_threes(&one)) o->ok = false; if (!o->to && o->ok) PUSH(o->m, b->collision, one); }
    flag_io(o, &b->painted);
    if (b->painted && o->ok) maps_io(o, &b->maps, true);
    words_io(o, &b->notes);
    words_io(o, &b->came);
    words_io(o, &b->spent);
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
const struct Maps *built_maps_new(Mem *m, const uint8_t *p, size_t n) { Maps *x = NEW(m, Maps, {0}); return built_maps_back(m, p, n, x) ? x : NULL; }
bool built_maps_pic(const struct Maps *x, int fig_kind, Bytes *out) {
    static const PicIs IS[] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_GRAIN, PIC_CLEAR};
    const Bytes *b = sheet_pic(x, SPOT(IS, fig_kind));
    if (b) *out = *b;
    return b != NULL;
}
bool built_back(Mem *m, const uint8_t *p, size_t n, const RStuffs *stuffs, unsigned threads, Built *out) {
    Io o = {.m = m, .from = {p, n}, .ok = true};
    *out = (Built){0};
    built_io(&o, out, true);
    if (!o.ok || o.from.n) return false;
    built_ready(m, out, stuffs, threads);
    return true;
}
void built_ready(Mem *m, Built *out, const RStuffs *stuffs, unsigned threads) {
    out->stuffs = *stuffs;
    built_whole(m, out, threads);
    for (size_t i = 0; i < out->pieces.n; i++) { Built *one = (Built *)(uintptr_t)out->pieces.p[i].is; one->stuffs = *stuffs; built_whole(m, one, threads); if (out->painted) one->worn = out->worn; }
}
static void maps_plain(Maps *x) { x->over = false; for (size_t i = 0; i < x->others.n; i++) maps_plain(&x->others.p[i]); }
/// An asset made just now is as it is read back later: what its bytes leave out is not in it either.
void built_plain(Built *b) {
    if (b->painted) maps_plain(&b->maps); else b->maps = (Maps){0};
    for (size_t i = 0; i < b->pieces.n; i++) { Built *one = (Built *)(uintptr_t)b->pieces.p[i].is; one->pieces = (BuiltPieces){0}; if (one->painted) maps_plain(&one->maps); }
}
