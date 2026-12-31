// How far out the detail laid over a light mesh lies, by place, and what beside it is another thing. One number for the whole was as far as the farthest: thin things and
// layers then found what lies over them.
#include <float.h>
#include "base/sort.h"
#include "paint/whose.h"

enum { SAMPLES = 150000, NO_PIECE = UINT32_MAX };
/// A place of the heavy surface: `at` on the light one that is nearest to it, `far` from there, on which of its triangles; how far over that it lies, 1 straight out and -1 straight in.
typedef struct { V3 p, at; uint32_t face, tri; float far, over; bool there, taken, copied; } Sample;
LIST(Sample, Samples);
typedef struct { const Mesh *high, *low; const Bvh *under, *over; Ids piece, face; Samples *of; float most_, tiny; } Finding;

static uint32_t root(Ids up, uint32_t i) { while (AT(up, i) != i) i = up.p[i] = AT(up, up.p[i]); return i; }
static void one_of(Ids up, uint32_t a, uint32_t b) { a = root(up, a); b = root(up, b); if (a < b) up.p[b] = a; else up.p[a] = b; }
static uint64_t spot_of(V3 p) {
    uint64_t h = 1469598103934665603u;
    for (int k = 0; k < 3; k++) { const float x = p.c[k] + 0.f; uint32_t b; memcpy(&b, &x, 4); h = (h ^ b) * 1099511628211u; h ^= h >> 29; }
    return h;
}
/// Which piece each point is of: what hangs together by its triangles, or by points at one place.
static Ids pieces(Mem *m, const Mesh *of, Ids face, unsigned threads) {
    Ids up = {0};
    SIZED(m, up, of->at.n);
    for (uint32_t i = 0; i < up.n; i++) up.p[i] = i;
    for (size_t i = 0; i < face.n; i++) { const uint32_t *v = SPAN(of->corners, (size_t)face.p[i] * 3, 3); one_of(up, v[0], v[1]); one_of(up, v[0], v[2]); }
    // Of one piece by its triangles alone nothing more is to be asked.
    const uint32_t first = face.n ? root(up, of->corners.p[(size_t)face.p[0] * 3]) : 0;
    bool more = false;
    for (size_t i = 0; i < face.n && !more; i++) more = root(up, of->corners.p[(size_t)face.p[i] * 3]) != first;
    if (more) {
        Flags used = {0};
        SIZED(m, used, of->at.n);
        FILL(used, 0);
        for (size_t i = 0; i < face.n; i++) for (size_t k = 0; k < 3; k++) AT(used, of->corners.p[(size_t)face.p[i] * 3 + k]) = 1;
        Keyeds by = {0}, spare = {0};
        for (uint32_t i = 0; i < of->at.n; i++) if (used.p[i]) PUSH(m, by, ((Keyed){spot_of(of->at.p[i]), i}));
        sort_keyed(m, &by, &spare, threads);
        for (size_t i = 1; i < by.n; i++) if (by.p[i].key == by.p[i - 1].key) one_of(up, by.p[i - 1].v, by.p[i].v);
    }
    for (uint32_t i = 0; i < up.n; i++) up.p[i] = root(up, i);
    return up;
}
static void under_some(void *of, size_t from, size_t to) {
    const Finding *w = of;
    for (size_t i = from; i < to; i++) {
        Sample *s = &w->of->p[i];
        Near n;
        s->there = bvh_nearest(w->under, s->p, w->most_, &n);
        if (!s->there) continue;
        const V3 way = unit(face_way(w->low, n.tri));
        s->far = n.d; s->at = n.at; s->tri = n.tri;
        s->over = n.d > 0.f ? dot(sub(s->p, n.at), way) / n.d : 1.f;
        // The inside of a wall is met by no ray of its outside.
        if (n.d > w->tiny && dot(unit(face_way(w->high, s->face)), way) < -.2f) s->over = -2.f;
    }
}
/// Whether the light surface below has another piece of the heavy one much nearer; `copied`: right on it, as where the light mesh itself is in the heavy one.
static void taken_some(void *of, size_t from, size_t to) {
    const Finding *w = of;
    for (size_t i = from; i < to; i++) {
        Sample *s = &w->of->p[i];
        Near n;
        s->taken = s->there && s->far > w->tiny && bvh_nearest(w->over, s->at, s->far * .25f, &n)
            && AT(w->piece, AT(w->high->corners, (size_t)AT(w->face, n.tri) * 3)) != AT(w->piece, AT(w->high->corners, (size_t)s->face * 3));
        s->copied = s->taken && n.d < w->tiny * .1f;
    }
}
static uint64_t cell_at(const int64_t c[3]) { return (uint64_t)(c[0] & 2097151) << 42 | (uint64_t)(c[1] & 2097151) << 21 | (uint64_t)(c[2] & 2097151); }
static void cell_of(V3 p, float wide, int64_t c[3]) { for (int k = 0; k < 3; k++) c[k] = whole(floor((double)p.c[k] / (double)wide)); }

Whose whose_new(Mem *m, Mem *its, const Mesh *high, uint32_t own_, const Mesh *low, float most_, unsigned threads) {
    Whose o = {0};
    Mem own;
    mem_open(&own);
    const Layer *l = mesh_layer(high, "part");
    const uint32_t *part = l && l->data.kind == OF_U32 && l->data.u32.n == faces_of(high) ? l->data.u32.p : NULL;
    Ids face = {0};
    double area = 0.;
    for (uint32_t f = 0; f < faces_of(high); f++) if ((part ? part[f] : 0) >= own_) { PUSH(&own, face, f); area += (double)len(face_way(high, f)); }
    if (!face.n || !faces_of(low) || !(area > 0.) || !(most_ > 0.)) { mem_close(&own); return o; }
    // Evenly over its surface, and its points, where a corner is that stands out.
    Samples all = {0};
    double gone = 0.;
    const double each = area / (double)SAMPLES;
    uint32_t turn = 0;
    const size_t every = face.n * 3 / SAMPLES + 1;
    for (size_t i = 0; i < face.n; i++) {
        const uint32_t f = face.p[i], *v = SPAN(high->corners, (size_t)f * 3, 3);
        const V3 a = AT(high->at, v[0]), b = AT(high->at, v[1]), c = AT(high->at, v[2]);
        const double is = (double)len(face_way(high, f));
        for (double x = ceil(gone / each - .5) + .5; x * each < gone + is; x += 1.) {
            const uint32_t k = turn++ % 65521;
            float u = (float)k * .7548777f, q = (float)k * .5698403f;
            u -= floorf(u); q -= floorf(q);
            if (u + q > 1.f) { u = 1.f - u; q = 1.f - q; }
            PUSH(&own, all, ((Sample){.p = add(add(mul(a, 1.f - u - q), mul(b, u)), mul(c, q)), .face = f}));
        }
        gone += is;
        for (size_t k = 0; k < 3; k++) if ((i * 3 + k) % every == 0) PUSH(&own, all, ((Sample){.p = AT(high->at, v[k]), .face = f}));
    }
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(low, &box);
    const float size = len(sub(box.hi, box.lo));
    const Bvh under = bvh_new(&own, mesh_tri3s(&own, low->at, low->corners), threads);
    Finding w = {.high = high, .low = low, .under = &under, .face = face, .of = &all, .most_ = most_, .tiny = size * 1e-4f};
    share(all.n, 256, threads, under_some, &w);

    // ---- what is another thing's: a piece over a surface that has its own detail already, and that goes on beyond it or beside it. A rivet lies on its plate whole.
    w.piece = pieces(&own, high, face, threads);
    SIZED(its, o.other, faces_of(high));
    FILL(o.other, 0);
#define PIECE(s) AT(w.piece, AT(high->corners, (size_t)(s)->face * 3))
    bool several = false;
    for (size_t i = 1; i < all.n && !several; i++) several = PIECE(&all.p[i]) != PIECE(&all.p[0]);
    if (several) {
        Tri3s t = {0};
        SIZED(&own, t, face.n);
        for (size_t i = 0; i < face.n; i++) { const uint32_t *v = SPAN(high->corners, (size_t)face.p[i] * 3, 3); t.p[i] = (Tri3){{AT(high->at, v[0]), AT(high->at, v[1]), AT(high->at, v[2])}}; }
        const Bvh over = bvh_on(&own, t, threads);
        w.over = &over;
        share(all.n, 256, threads, taken_some, &w);
        typedef struct { uint32_t all, off, taken, copied, beside; } Count;
        LIST(Count, Counts);
        Counts of = {0};
        SIZED(&own, of, high->at.n);
        FILL(of, ((Count){0}));
        for (size_t i = 0; i < all.n; i++) {
            const Sample *s = &all.p[i];
            Count *c = &AT(of, PIECE(s));
            c->all++;
            c->off += s->there && s->far > w.tiny;
            c->taken += s->taken;
            c->copied += s->copied;
            c->beside += !s->there || (s->far > w.tiny && s->over > -.7f && s->over < .7f);
        }
        // Who gives a whole scene, for its shade, with the light mesh itself in it, means none of what is round that as its detail, wherever it lies.
        size_t apart = 0;
        for (size_t p = 0; p < of.n; p++) { const Count c = of.p[p]; if (c.beside == c.all || (c.taken * 2 > c.off && c.beside * 5 > c.all)) apart += c.all; }
        for (size_t i = 0; i < face.n; i++) {
            const Count c = AT(of, AT(w.piece, AT(high->corners, (size_t)face.p[i] * 3)));
            AT(o.other, face.p[i]) = (c.taken * 2 > c.off && c.beside * 5 > c.all) || c.beside == c.all || (apart * 10 > all.n && c.copied * 2 > c.off && c.off * 5 > c.all);
        }
    }
#undef PIECE
    // ---- how far out, by place
    o.wide = mostf(2.5f * (float)sqrt(area * .5 / (double)SAMPLES), size * 1e-3f);
    o.least_ = size * 5e-4f;
    Keyeds by = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Sample *s = &all.p[i];
        if (!s->there || AT(o.other, s->face)) continue;
        int64_t c[3];
        cell_of(s->at, o.wide, c);
        PUSH(&own, by, ((Keyed){cell_at(c), (uint32_t)i}));
    }
    sort_keyed(&own, &by, &spare, threads);
    Keyeds wider = {0};
    Floats out = {0}, any = {0};
    for (size_t i = 0, to; i < by.n; i = to) {
        float far = 0.f, deep = 0.f;
        for (to = i; to < by.n && by.p[to].key == by.p[i].key; to++) { const Sample *s = &all.p[by.p[to].v]; if (s->over > -.1f) far = mostf(far, s->far); if (s->over > -1.5f) deep = mostf(deep, s->far); }
        // And to the cells round it: what is found in one is asked for by places beside it too.
        int64_t c[3], d[3];
        cell_of(all.p[by.p[i].v].at, o.wide, c);
        for (int k = 0; k < 27; k++) {
            d[0] = c[0] + k % 3 - 1; d[1] = c[1] + k / 3 % 3 - 1; d[2] = c[2] + k / 9 - 1;
            PUSH(&own, wider, ((Keyed){cell_at(d), (uint32_t)out.n}));
        }
        PUSH(&own, out, far); PUSH(&own, any, deep);
    }
    sort_keyed(&own, &wider, &spare, threads);
    size_t many = 0;
    for (size_t i = 0; i < wider.n; i++) many += !i || wider.p[i].key != wider.p[i - 1].key;
    SIZED(m, o.cells, many);
    many = 0;
    for (size_t i = 0, to; i < wider.n; i = to) {
        float far = 0.f, deep = 0.f;
        for (to = i; to < wider.n && wider.p[to].key == wider.p[i].key; to++) { far = mostf(far, AT(out, wider.p[to].v)); deep = mostf(deep, AT(any, wider.p[to].v)); }
        AT(o.cells, many++) = (WhoseCell){wider.p[i].key, far, deep};
    }
    mem_close(&own);
    return o;
}
Reach whose_reach(const Whose *w, V3 p) {
    if (w->cells.n) {
        int64_t c[3];
        cell_of(p, w->wide, c);
        const uint64_t key = cell_at(c);
        size_t lo = 0, hi = w->cells.n;
        while (lo < hi) { const size_t i = (lo + hi) / 2; if (w->cells.p[i].key < key) lo = i + 1; else hi = i; }
        // A ray that goes slantwise to it goes farther than it lies.
        if (lo < w->cells.n && w->cells.p[lo].key == key) return (Reach){AT(w->cells, lo).far * 1.5f + w->least_, AT(w->cells, lo).any * 3.f + w->least_ * 4.f};
    }
    return (Reach){FLT_MAX, FLT_MAX};
}
