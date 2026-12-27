// A figure of fewer triangles, its weights and face shapes kept: src/rig/make.rs's `fewer_in` and harness.rs's `stiffen` in C.
#include "dress/in.h"
#include "dress/moves.h"
#include "dress/swing.h"

// Of solid.h, whose other names clash with recipe.h's.
Why solid_fewer(Mem *mem, const Mesh *m, size_t tris, float error, Mesh *out);
Why solid_fewer_posed(Mem *mem, const Mesh *m, size_t tris, const V3s *poses, size_t n, bool loose, Mesh *out);
enum { SOLID_POSES = 10 };

// ---- moments that are the least alike
typedef struct { const Clip *c; size_t at; } When;
LIST(When, Whens);
typedef struct { Mem *m; const Figure *f; Whens all; FloatsList is; size_t step; } Unlike;
static V3s where(Mem *m, const Figure *f, When w) { return rig_posed(m, f, AT(w.c->frames, w.at), w.at < w.c->morphs.n ? w.c->morphs.p[w.at] : (Floats){0}, 1); }
static void apart(Mem *m, V3s p, size_t step, Floats *out) {
    out->n = 0;
    for (size_t v = 0; v < p.n; v += step) PUSH(m, *out, len(sub(p.p[v], p.p[(v + p.n / 3) % p.n])));
}
static void unlike(void *of, size_t from, size_t to) {
    Unlike *o = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        apart(o->m, where(&own, o->f, o->all.p[i]), o->step, &AT(o->is, i));
        mem_close(&own);
    }
}
/// Where its points are at a few moments of these clips that are the least alike.
static FrameAts poses_of(Mem *m, const Figure *f, Clips clips, unsigned threads) {
    FrameAts out = {0};
    const size_t n = f->mesh.at.n;
    Unlike o = {.m = m, .f = f, .step = n / 800 ? n / 800 : 1};
    for (size_t c = 0; c < clips.n; c++) {
        const Clip *k = &clips.p[c];
        bool fits = true;
        for (size_t i = 0; i < k->frames.n; i++) fits &= k->frames.p[i].n == f->joints.n;
        size_t step = (k->frames.n + 7) / 8;
        if (fits) for (size_t i = 0; i < k->frames.n; i += step) PUSH(m, o.all, (When){k, i});
    }
    if (n < 2 || !o.all.n) return out;
    // By how far points of it are from others of it: where all of it goes to is no difference.
    ZEROES(m, o.is, o.all.n);
    share(o.all.n, 1, threads, unlike, &o);
    Floats far = {0}, last = {0};
    SIZED(m, far, o.all.n);
    FILL(far, FLT_MAX);
    apart(m, f->mesh.at, o.step, &last);
    for (int turn = 0; turn < SOLID_POSES; turn++) {
        size_t next = 0;
        for (size_t i = 0; i < far.n; i++) {
            float s = -0.f;
            for (size_t k = 0; k < last.n; k++) { float d = AT(o.is.p[i], k) - last.p[k]; s += d * d; }
            far.p[i] = leastf(far.p[i], s);
        }
        for (size_t i = 1; i < far.n; i++) if (rank(far.p[i]) > rank(far.p[next])) next = i;
        if (!(far.p[next] > 1e-6f)) break;
        last = o.is.p[next];
        PUSH(m, out, where(m, f, o.all.p[next]));
    }
    return out;
}

// ---- plates that bend no more
static Share main_of(const Hang *h) {
    Share best = h->c[0];
    for (int i = 1; i < HANGS; i++) { int32_t a = rank(h->c[i].by), b = rank(best.by); if (a > b || (a == b && h->c[i].bone <= best.bone)) best = h->c[i]; }
    return best;
}
static uint32_t top_of(Ids r, uint32_t i) { while (r.p[i] != i) { r.p[i] = r.p[r.p[i]]; i = r.p[i]; } return i; }
typedef struct { uint32_t piece; uint16_t bone; float by; } Holds_;
LIST(Holds_, HoldsList);
static int by_piece(const void *a, const void *b) { const Holds_ *x = a, *y = b; return x->piece != y->piece ? (x->piece > y->piece) - (x->piece < y->piece) : (x->bone > y->bone) - (x->bone < y->bone); }
/// Each piece of plate hung on one bone: what of it is on two is all put on that which holds the most of it.
void harness_stiffen(Mem *m, Figure *f) {
    const Layer *pl = mesh_layer(&f->mesh, "plate"), *pa = mesh_layer(&f->mesh, "part"), *so = mesh_layer(&f->mesh, "leather");
    if (!pl || !pa || pl->data.kind != OF_U32 || pa->data.kind != OF_U32) return;
    Ids plate = pl->data.u32, part = pa->data.u32, soft = so && so->data.kind == OF_U32 ? so->data.u32 : (Ids){0};
    const bool has = so && so->data.kind == OF_U32;
    Mem own;
    mem_open(&own);
    Tris tris = dress_tris(&own, &f->mesh);
    Ids steel = {0}, root = {0};
    Flags shared = {0};
    ZEROES(&own, shared, f->mesh.at.n);
    for (size_t t = 0; t < tris.n; t++) {
        if (AT(plate, t) > 0 && (!has || AT(soft, t) == 0)) PUSH(&own, steel, (uint32_t)t);
        else for (int k = 0; k < 3; k++) AT(shared, tris.p[t].v[k]) = 1;
    }
    // The pieces: what of one part hangs together, by where its points are.
    SIZED(&own, root, steel.n);
    for (size_t i = 0; i < root.n; i++) root.p[i] = (uint32_t)i;
    Threes at = threes_of(&own, steel.n), spot = threes_of(&own, steel.n);
    Ids first = {0};
    for (size_t i = 0; i < steel.n; i++) for (int k = 0; k < 3; k++) {
        V3 p = AT(f->mesh.at, tris.p[steel.p[i]].v[k]);
        uint32_t w[3];
        bool is_new;
        for (int c = 0; c < 3; c++) { float x = p.c[c] + 0.f; memcpy(&w[c], &x, 4); }
        uint32_t s = threes_at(&spot, threes_at(&at, w[0], w[1], w[2], &is_new), AT(part, steel.p[i]), 0, &is_new);
        if (is_new) PUSH(&own, first, (uint32_t)i);
        uint32_t a = top_of(root, AT(first, s)), b = top_of(root, (uint32_t)i);
        root.p[high_of(a, b)] = low_of(a, b);
    }
    // What each hangs on most, and whether any of it hangs on two.
    Holds_ *h;
    HoldsList holds = {0};
    Flags blended = {0};
    ZEROES(&own, blended, steel.n);
    Ids of = {0};
    SIZED(&own, of, steel.n);
    Book book = book_of(&own, 64);
    for (size_t i = 0; i < steel.n; i++) {
        uint32_t r = of.p[i] = top_of(root, (uint32_t)i);
        for (int k = 0; k < 3; k++) {
            Share s = main_of(&AT(f->skin, tris.p[steel.p[i]].v[k]));
            uint32_t *w = book_at(&book, way_key(r, s.bone));
            if (*w == NO_POINT) { *w = (uint32_t)holds.n; PUSH(&own, holds, (Holds_){r, s.bone, 0.f}); }
            holds.p[*w].by += s.by;
            blended.p[r] |= s.by < 0.999f;
        }
    }
    if (holds.n) qsort(holds.p, holds.n, sizeof *holds.p, by_piece);
    Ids goes = {0}, whole_ = {0};
    SIZED(&own, goes, steel.n);
    SIZED(&own, whole_, steel.n);
    // The most of its bones, the lowest of like ones: they lie in order.
    for (size_t a = 0; a < holds.n;) { h = &holds.p[a]; size_t b = a; for (; b < holds.n && holds.p[b].piece == holds.p[a].piece; b++) if (rank(holds.p[b].by) > rank(h->by)) h = &holds.p[b]; whole_.p[h->piece] = h->bone; a = b; }
    for (size_t i = 0; i < steel.n; i++) {
        // Lames that touch are each their own; what is on two bones anywhere goes all with one.
        if (blended.p[of.p[i]]) { goes.p[i] = whole_.p[of.p[i]]; continue; }
        uint16_t b[3];
        for (int k = 0; k < 3; k++) b[k] = main_of(&f->skin.p[tris.p[steel.p[i]].v[k]]).bone;
        goes.p[i] = b[0] == b[1] || b[0] == b[2] ? b[0] : b[1] == b[2] ? b[1] : low_of(b[0], low_of(b[1], b[2]));
    }
    // A point that all else of the figure has too stays as it is; so does the first bone's of two.
    Ids held = {0}, from = {0}, corners = COPY_OF(m, f->mesh.corners);
    SIZED(&own, held, f->mesh.at.n);
    FILL(held, NO_POINT);
    V3s points = COPY_OF(m, f->mesh.at);
    Hangs skin = SAME_OF(m, f->skin);
    SIZED(&own, from, points.n);
    for (size_t i = 0; i < from.n; i++) from.p[i] = (uint32_t)i;
    Book new_ = book_of(&own, 64);
    for (size_t i = 0; i < steel.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t v = tris.p[steel.p[i]].v[k], to = goes.p[i];
        Share s = main_of(&f->skin.p[v]);
        if (held.p[v] == to || (s.bone == to && s.by >= 0.999f && held.p[v] == NO_POINT)) { held.p[v] = to; continue; }
        if (held.p[v] == NO_POINT && !shared.p[v]) { held.p[v] = to; skin.p[v] = rig_whole(to); continue; }
        uint32_t *w = book_at(&new_, way_key(v, to));
        if (*w == NO_POINT) { *w = (uint32_t)points.n; PUSH(m, points, AT(f->mesh.at, v)); PUSH(&own, from, v); PUSH(m, skin, rig_whole(to)); }
        AT(corners, (size_t)steel.p[i] * 3 + (size_t)k) = *w;
    }
    f->skin = skin;
    if (new_.n) {
        Layers layers = COPY_OF(m, f->mesh.layers);
        for (size_t i = 0; i < layers.n; i++) if (layers.p[i].by == BY_POINT) layers.p[i].data = data_pick(m, &layers.p[i].data, from);
        f->mesh.layers = layers;
        f->mesh.corners = corners;
        f->mesh.at = points;
    }
    mem_close(&own);
}

static int by_point(const void *a, const void *b) { const Keyed *x = a, *y = b; return x->key != y->key ? (x->key > y->key) - (x->key < y->key) : (x->v > y->v) - (x->v < y->v); }
bool dress_fewer(Mem *m, const Figure *f, Clips clips, size_t tris, unsigned threads, Figure *out, Why *why) {
    Mem own;
    mem_open(&own);
    bool ok = false;
    FrameAts poses = poses_of(&own, f, clips, threads);
    Mesh x = mesh_copy(&own, &f->mesh), thin;
    // Which point each was, carried through as a corner layer.
    Data d = {.kind = OF_U32};
    d.u32 = COPY_OF(&own, x.corners);
    mesh_set(&own, &x, "was", BY_CORNER, &d);
    // Its seams kept as long as that will do: a triangle across two pieces of its paint shows a strip of all that lies between them there.
    Why bad = solid_fewer_posed(&own, &x, tris, poses.p, poses.n, false, &thin);
    if (!bad && faces_of(&thin) > tris) { Mesh more; bad = solid_fewer(&own, &thin, tris, 0.f, &more); if (!bad) thin = more; }
    const Layer *l = bad ? NULL : mesh_layer(&thin, "was");
    if (bad || !l || l->data.kind != OF_U32) { *why = bad ? rig_words(m, "%s", bad) : "lost its points"; goto done; }
    Ids was = l->data.u32, to = {0}, from = {0}, corners = {0};
    SIZED(&own, to, f->mesh.at.n);
    FILL(to, NO_POINT);
    *out = *f;
    out->skin = (Hangs){0};
    V3s at = {0};
    SIZED(&own, corners, was.n);
    for (size_t i = 0; i < was.n; i++) {
        uint32_t w = was.p[i];
        if (AT(to, w) == NO_POINT) { to.p[w] = (uint32_t)at.n; PUSH(&own, from, w); PUSH(&own, at, AT(f->mesh.at, w)); PUSH(m, out->skin, AT(f->skin, w)); }
        corners.p[i] = to.p[w];
    }
    Layers kept = {0};
    for (size_t i = 0; i < thin.layers.n; i++) if (strcmp(thin.layers.p[i].name, "was")) PUSH(&own, kept, thin.layers.p[i]);
    thin.corners = corners;
    thin.at = at;
    thin.layers = kept;
    out->mesh = mesh_copy(m, &thin);
    uint32_t shod[2] = {f->dress + f->cut, f->sewn};
    lining_under(m, &out->mesh, &f->mesh, from, shod, poses.p, poses.n, dress_size(&own, f), threads);
    out->morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        const Morph *a = &f->morphs.p[i];
        Morph b = {.name = a->name};
        Keyeds order = {0};
        for (size_t k = 0; k < a->moves.n; k++) { uint32_t v = AT(to, a->moves.p[k].v); if (v != NO_POINT) PUSH(&own, order, (Keyed){v, (uint32_t)k}); }
        if (order.n) qsort(order.p, order.n, sizeof *order.p, by_point);
        for (size_t k = 0; k < order.n; k++) PUSH(m, b.moves, (Move){(uint32_t)order.p[k].key, a->moves.p[order.p[k].v].by});
        PUSH(m, out->morphs, b);
    }
    // What thins it takes points in one place for one: a buckle's on a lame would be the lame's.
    harness_stiffen(m, out);
    ok = true;
done:
    mem_close(&own);
    return ok;
}
