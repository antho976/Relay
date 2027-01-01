// src/tex/again.rs in C.
#include "file/png.h"
#include "paint/again.h"

const Field *again_field(const Coat *c, int i) {
    switch (i) {
        case 0: return c->rough;
        case 1: return c->metal;
        case 2: return c->height;
        case 3: return c->mask;
        case 4: return c->color.is == PAINT_RAMP ? &c->color.field : NULL;
        case 5: return c->glow.is == PAINT_RAMP ? &c->glow.field : NULL;
        case 6: return c->alpha;
        case 7: case 8: case 9: return c->lean ? &c->lean[i - 7] : NULL;
        case 10: return c->clear;
        default: return NULL;
    }
}
bool again_any(const Field *f, Is is, const void *of) {
    if (is(of, f)) return true;
    for (size_t i = 0; i < f->of.n; i++) if (again_any(&f->of.p[i], is, of)) return true;
    return false;
}
bool again_coat(const Coat *c, Is is, const void *of) {
    EACH_FIELD(c, f) if (again_any(f, is, of)) return true;
    return false;
}
bool again_relief(const void *none, const Field *f) { (void)none; return f->is == F_RAISED || f->is == F_SUNK; }

// ---- a coat as bytes. Every list with its length before it, so that no two things are written alike.
typedef struct { Mem *m; Bytes *to; } Pen;
static void put(const Pen *w, const void *of, size_t n) { bytes_put(w->m, w->to, of, n); }
static void put_u(const Pen *w, uint64_t x) { put(w, &x, 8); }
static void put_d(const Pen *w, double x) { put(w, &x, 8); }
static void put_3(const Pen *w, D3 x) { put(w, &x, sizeof x); }
static void put_s(const Pen *w, const char *s) { size_t n = s ? strlen(s) : 0; put_u(w, s ? n + 1 : 0); put(w, s, n); }
static void put_what(const Pen *w, const What *what) { put_u(w, what->is); put_s(w, what->said); }
static void put_field(const Pen *w, const Field *f);
void paint_field_words(Mem *m, Bytes *to, const Field *f) { put_field(&(Pen){m, to}, f); }
static void put_field(const Pen *w, const Field *f) {
    put_u(w, f->is);
    put_u(w, f->is == F_ABOVE ? 0 : f->k);
    put_d(w, f->a); put_d(w, f->b); put_3(w, f->p); put_3(w, f->q);
    if (f->is == F_NOISE) {
        const Pattern *p = &f->noise;
        put_u(w, p->kind); put_d(w, p->size);
        for (int i = 0; i < 3; i++) put_d(w, p->stretch[i]);
        put_u(w, p->octaves); put_d(w, p->rough); put_d(w, p->warp); put_u(w, p->seed); put_d(w, p->share); put_d(w, p->wide); put_d(w, p->shift);
        put_u(w, p->fine); put_d(w, p->boards); put_u(w, p->laid);
        if (p->laid == LIE_WAY) put_3(w, p->way);
    }
    if (f->is == F_STITCH) { put_d(w, f->stitch.length); put_d(w, f->stitch.gap); put_d(w, f->stitch.wide); put_d(w, f->stitch.off); }
    if (f->is == F_LINE || f->is == F_STITCH) {
        const PaintWay *way = f->line;
        put_u(w, way->of.n);
        for (size_t s = 0; s < way->of.n; s++) {
            put_u(w, way->of.p[s].n);
            for (size_t i = 0; i < way->of.p[s].n; i++) { const On *o = &way->of.p[s].p[i]; put_u(w, o->seen ? 2 : o->out); put_3(w, o->at); if (o->out || o->seen) put_3(w, o->dir); }
        }
    }
    if (f->is == F_STAMP) {
        const Stamp *s = f->stamp;
        put_3(w, s->at); put_3(w, s->up); put_u(w, s->has);
        if (s->has) put_3(w, s->dir);
        if (s->rayed) { put_u(w, 2); put_3(w, s->out); }
        put(w, &s->size, sizeof s->size);
        put_u(w, s->loops.n);
        for (size_t i = 0; i < s->loops.n; i++) { put_u(w, s->loops.p[i].n); put(w, s->loops.p[i].p, s->loops.p[i].n * sizeof(D2)); }
        put_d(w, s->ring); put_d(w, s->soft); put_d(w, s->deep);
    }
    if (f->is == F_MARK) put_s(w, f->name);
    if (f->is == F_ABOVE) put_what(w, f->what);
    put_u(w, f->mats.n); put(w, f->mats.p, f->mats.n * 4);
    put_u(w, f->points.n); put(w, f->points.p, f->points.n * sizeof(D3));
    put_u(w, f->curve.n); put(w, f->curve.p, f->curve.n * sizeof(D2));
    put_u(w, f->of.n);
    for (size_t i = 0; i < f->of.n; i++) put_field(w, &f->of.p[i]);
}
static void put_some(const Pen *w, const Field *f) { put_u(w, f != NULL); if (f) put_field(w, f); }
static void put_paint(const Pen *w, const Paint *p) {
    put_u(w, p->is);
    if (p->is == PAINT_ONE) put_3(w, p->one);
    if (p->is == PAINT_RAMP) { put_field(w, &p->field); put_u(w, p->colours.n); put(w, p->colours.p, p->colours.n * sizeof(D3)); }
    if (p->is == PAINT_SCAN) put_what(w, p->scan);
}
static void put_lean(const Pen *w, const Field *lean) { put_u(w, lean != NULL); if (lean) for (int i = 0; i < 3; i++) put_field(w, &lean[i]); }
void paint_words(Mem *m, Bytes *to, const Coat *c) {
    Pen w = {m, to};
    put_paint(&w, &c->color); put_paint(&w, &c->glow);
    put_some(&w, c->rough); put_some(&w, c->metal); put_some(&w, c->height); put_some(&w, c->mask); put_some(&w, c->alpha);
    put_lean(&w, c->lean);
    put_d(&w, c->level); put_d(&w, c->fill); put_u(&w, c->multiply); put_u(&w, c->grain); put_d(&w, c->grain_scale); put_s(&w, c->like);
    if (c->clear) { put_s(&w, "clear"); put_field(&w, c->clear); }          // said last, so that all without it stay what they were called
    if (c->wet > 0.) { put_s(&w, "wet"); put_d(&w, c->wet); }
}
/// What has to be found on the model or was worked out beside it, not only reckoned from numbers.
static void put_leaves(const Pen *w, const Field *f) {
    switch (f->is) {
        case F_NUM: case F_AXIS: case F_FLAT: case F_FACING: case F_TOWARD: case F_BALL: case F_ROOM: case F_NEAR: case F_PART: case F_OP: case F_STEP: case F_CURVE: case F_WAVE: case F_POW: case F_THERE: break;
        default: put_u(w, 1); put_field(w, f);
    }
    for (size_t i = 0; i < f->of.n; i++) put_leaves(w, &f->of.p[i]);
}
/// Some coats by all they are.
static Bytes all_of(Mem *m, const CoatRefs *c) {
    Bytes b = {0};
    bytes_u32(m, &b, (uint32_t)c->n);
    for (size_t i = 0; i < c->n; i++) paint_words(m, &b, c->p[i]);
    return b;
}
/// And by how they lie, which is all that has to be the same for them to be painted over the last ones: these differ then in no more than
/// colour, gloss and what of metal they are.
static Bytes how_of(Mem *m, const CoatRefs *coats) {
    Bytes b = {0};
    Pen w = {m, &b};
    put_u(&w, coats->n);
    for (size_t i = 0; i < coats->n; i++) {
        const Coat *c = coats->p[i];
        bool grain = c->grain || c->grain_scale != 0., shapes = c->height || c->fill > 0. || c->level > 0. || c->alpha || grain || c->lean;
        put_some(&w, c->height); put_d(&w, c->level); put_d(&w, c->fill); put_some(&w, c->alpha); put_u(&w, c->grain); put_d(&w, c->grain_scale);
        put_u(&w, (uint64_t)(c->glow.is != PAINT_NONE) | (uint64_t)(c->clear != NULL) << 1); put_u(&w, c->mask != NULL);
        put_some(&w, shapes ? c->mask : NULL);
        EACH_FIELD(c, f) put_leaves(&w, f);
        put_u(&w, 0);
        put_lean(&w, c->lean);
    }
    return b;
}
static bool same_bytes(Bytes a, Bytes b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }

// ---- things that hold the memory they lie in
void *again_memory(size_t size, size_t at) {
    Mem m;
    mem_open(&m);
    size_t cap = 0;
    char *p = mem_grow(&m, NULL, &cap, 1, size);
    Mem *in = (Mem *)(void *)(p + at);
    mem_open(in);
    mem_over(in, &m);                         // nothing is left to be closed but the lock
    mem_close(&m);
    return p;
}
void again_gone(Mem *in) {
    Mem m;
    mem_open(&m);
    mem_over(&m, in);
    mem_close(in);
    mem_close(&m);
}
Found *again_found(void) { return again_memory(sizeof(Found), offsetof(Found, mem)); }
void again_drop(Found *f) { if (f) again_gone(&f->mem); }
void paint_done(Painted *p) {
    if (!p) return;
    again_drop(p->found);
    pthread_mutex_destroy(&p->lock);
    again_gone(&p->mem);
}
#define KEPT(m, to, from) do { SIZED(m, to, (from).n); copy((to).p, (from).p, (from).n * sizeof *(to).p); } while (0)
Painted *again_new(const PaintAsk *ask, Found *found, Flags kinds, Raws raw, Ids from, Sums sums, Pics files, Words notes) {
    Painted *p = again_memory(sizeof(Painted), offsetof(Painted, mem));
    Mem *m = &p->mem;
    if (pthread_mutex_init(&p->lock, NULL)) give_up("no lock to be had");
    p->side = ask->side; p->margin = ask->margin; p->deep = ask->deep; p->grained = ask->grained; p->grain = ask->grain;
    for (size_t i = 0; i < ask->layers.n; i++) {
        const Slot *s = &ask->layers.p[i];
        PUSH(m, p->all, s->is ? all_of(m, &s->coats) : (Bytes){0});
        PUSH(m, p->how, s->is ? how_of(m, &s->coats) : (Bytes){0});
    }
    p->over = all_of(m, &ask->over);
    put_field(&(Pen){m, &p->shade}, &ask->shade);
    p->found = found;
    KEPT(m, p->kinds, kinds); KEPT(m, p->raw, raw); KEPT(m, p->from, from); KEPT(m, p->sums, sums);
    for (size_t i = 0; i < files.n; i++) { Pic f = {files.p[i].is, {0}}; KEPT(m, f.png, files.p[i].png); PUSH(m, p->files, f); }
    for (size_t i = 0; i < notes.n; i++) { Bytes b = {0}; bytes_put(m, &b, notes.p[i], strlen(notes.p[i]) + 1); PUSH(m, p->notes, (const char *)b.p); }
    return p;
}
size_t paint_bytes(const Painted *p) {
    Painted *own = (Painted *)p;
    size_t n = mem_held(&own->mem);
    pthread_mutex_lock(&own->lock);
    if (p->found) n += mem_held(&own->found->mem);
    pthread_mutex_unlock(&own->lock);
    return n;
}

bool again_stands(const PaintAsk *ask, Flags some) {
    bool any = false;
    for (size_t i = 0; i < ask->layers.n && i < some.n; i++) if (some.p[i]) {
        any = true;
        for (size_t k = 0; k < ask->layers.p[i].coats.n; k++) if (again_coat(ask->layers.p[i].coats.p[k], again_relief, NULL)) return true;
    }
    for (size_t k = 0; k < ask->over.n && any; k++) if (again_coat(ask->over.p[k], again_relief, NULL)) return true;
    return false;
}
bool again_which(Mem *m, const Painted *last, const PaintAsk *ask, Flags *some, Found **found) {
    if (last->side != ask->side || last->margin != ask->margin || last->deep != ask->deep || last->grained != ask->grained || (ask->grained && last->grain != ask->grain) || last->all.n != ask->layers.n) return false;
    Bytes shade = {0};
    put_field(&(Pen){m, &shade}, &ask->shade);
    if (!same_bytes(shade, last->shade) || !same_bytes(all_of(m, &ask->over), last->over)) return false;
    some->n = 0;
    for (size_t i = 0; i < ask->layers.n; i++) {
        const Slot *s = &ask->layers.p[i];
        if (s->is != (last->all.p[i].n > 0)) return false;
        if (!s->is || same_bytes(all_of(m, &s->coats), last->all.p[i])) { PUSH(m, *some, 0); continue; }
        if (!same_bytes(how_of(m, &s->coats), last->how.p[i])) return false;
        PUSH(m, *some, 1);
    }
    Painted *l = (Painted *)last;
    pthread_mutex_lock(&l->lock);
    *found = l->found;
    l->found = NULL;
    pthread_mutex_unlock(&l->lock);
    // One without heights is of no use to who asks how high it stands: all is found again.
    if (*found && !(*found)->scene.relief.n && again_stands(ask, *some)) { again_drop(*found); *found = NULL; }
    return true;
}

// ---- on the disk
static void put_all(Mem *m, Bytes *to, Said_ l) { uint64_t n = l.n; SHELF_ONE(m, to, n); for (size_t i = 0; i < l.n; i++) SHELF_LIST(m, to, l.p[i]); }
static bool next_all(Mem *m, ShelfRead *r, Said_ *l) {
    uint64_t n;
    if (!SHELF_THAT(r, n)) return false;
    for (; n; n--) { Bytes b; if (!SHELF_NEXT(m, r, b)) return false; PUSH(m, *l, b); }
    return true;
}
void again_pack(Mem *m, Bytes *to, const Painted *p) {
    uint64_t head[4] = {p->side, p->margin, p->deep, p->grained};
    SHELF_ONE(m, to, head); SHELF_ONE(m, to, p->grain);
    put_all(m, to, p->all); put_all(m, to, p->how);
    SHELF_LIST(m, to, p->over); SHELF_LIST(m, to, p->shade);
    // It is one number over and over.
    SHELF_LIST(m, to, paint_png(m, p->kinds.p, p->side, p->side, PNG_GREY, false));
    uint64_t raws = p->raw.n;
    SHELF_ONE(m, to, raws);
    for (size_t i = 0; i < p->raw.n; i++) { const Raw *r = &p->raw.p[i]; bytes_put(m, to, &r->at, 4); bytes_put(m, to, r->color, 3); bytes_put(m, to, r->orm, 3); }
    SHELF_LIST(m, to, p->sums);
    Said_ files = {0}, notes = {0};
    for (size_t i = 0; i < p->files.n; i++) { bytes_put(m, to, &(uint8_t){(uint8_t)p->files.p[i].is}, 1); PUSH(m, files, p->files.p[i].png); }
    bytes_put(m, to, &(uint8_t){255}, 1);
    for (size_t i = 0; i < p->notes.n; i++) { Bytes b = {0}; bytes_put(m, &b, p->notes.p[i], strlen(p->notes.p[i]) + 1); PUSH(m, notes, b); }
    put_all(m, to, files); put_all(m, to, notes);
}
static bool unpack(Painted *p, ShelfRead *r, Ids faces, unsigned threads) {
    Mem *m = &p->mem;
    uint64_t head[4], raws;
    Bytes png;
    Png grey;
    Wrong w;
    if (!SHELF_THAT(r, head) || !SHELF_THAT(r, p->grain) || head[0] > 32768 || head[1] > 1024 || head[0] * head[0] != faces.n) return false;
    p->side = (size_t)head[0]; p->margin = (size_t)head[1]; p->deep = head[2] != 0; p->grained = head[3] != 0;
    if (!next_all(m, r, &p->all) || !next_all(m, r, &p->how) || p->all.n != p->how.n || !SHELF_NEXT(m, r, p->over) || !SHELF_NEXT(m, r, p->shade) || !SHELF_NEXT(m, r, png)) return false;
    if (!png_read(m, png.p, png.n, false, &grey, &w) || grey.kind != PNG_GREY || grey.bits != 8 || grey.px.n != faces.n) return false;
    p->kinds = (Flags){grey.px.p, grey.px.n, grey.px.n};
    if (!SHELF_THAT(r, raws) || raws > r->n / 10) return false;
    SIZED(m, p->raw, (size_t)raws);
    for (size_t i = 0; i < p->raw.n; i++) {
        Raw *a = &p->raw.p[i];
        if (!SHELF_THAT(r, a->at) || !SHELF_THAT(r, a->color) || !SHELF_THAT(r, a->orm) || a->at >= faces.n) return false;
    }
    if (!SHELF_NEXT(m, r, p->sums)) return false;
    Flags is = {0};
    for (;;) { uint8_t k; if (!SHELF_THAT(r, k)) return false; if (k == 255) break; if (k >= PIC_KINDS) return false; PUSH(m, is, k); }
    Said_ files = {0}, notes = {0};
    if (!next_all(m, r, &files) || !next_all(m, r, &notes) || files.n != is.n) return false;
    // These each painting has, and what is not painted again is taken from there as it is.
    for (int k = 0; k < 3; k++) { static const uint8_t ALL[3] = {PIC_COLOR, PIC_NORMAL, PIC_ORM}; if (!is.n || !memchr(is.p, SPOT(ALL, k), is.n)) return false; }
    for (size_t i = 0; i < files.n; i++) PUSH(m, p->files, (Pic){is.p[i], files.p[i]});
    for (size_t i = 0; i < notes.n; i++) { if (!notes.p[i].n || notes.p[i].p[notes.p[i].n - 1]) return false; PUSH(m, p->notes, (const char *)notes.p[i].p); }
    p->from = paint_spread(m, faces, p->side, p->margin, threads);
    return true;
}
Painted *again_unpack(ShelfRead *from, Ids faces, unsigned threads) {
    Painted *p = again_memory(sizeof(Painted), offsetof(Painted, mem));
    if (pthread_mutex_init(&p->lock, NULL)) give_up("no lock to be had");
    if (unpack(p, from, faces, threads)) return p;
    paint_done(p);
    return NULL;
}
