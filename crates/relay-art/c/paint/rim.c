// src/tex/rim.rs in C.
#include "paint/rim.h"
#include <float.h>
#include "base/sort.h"
#define NONE UINT32_MAX

/// A length of an edge: from where, how far, how sharp it is (`keen`), which way it stands out, and how far to its sides it is still on
/// it: half a step of a round made of several, or each step would be an edge and a rod would be striped.
typedef struct { V3 a, e, n; float by, sharp, half; } Rim;
LIST(Rim, RimList);
/// Squares of the room, each with the lengths that come by it: `in` from its `from` to the next one's. `heads`: where the squares of a key begin.
typedef struct { int32_t at[3]; uint32_t from; } Cell;
LIST(Cell, Cells);
typedef struct { RimList segs; Cells cells; Ids heads, in; } Lot;
/// What counts at a place is what comes by its square of `reach`. The squares there are lists of are WIDE times as wide, or thin edges on a large
/// thing take gigabytes: what is in one and does not come by the place is told apart where it is looked at (`comes_by`).
struct Rims { float cell, reach; Lot of[2]; };
static const float WIDE = 2.f;

/// How sharp an edge is that is a part of such a round: 1 for a corner, a half at a millimetre. And back again.
static float keen(float r) { return 1.f / (1.f + r * 1e3f); }
static float round_of(float sharp) { return (1.f / sharp - 1.f) * 1e-3f; }

static inline uint64_t cell_key(const int32_t at[3]) {
    uint64_t h = ((uint64_t)(uint32_t)at[0] * 0x9e3779b97f4a7c15u ^ (uint64_t)(uint32_t)at[1]) * 0xd6e8feb86659fd93u;
    h = ((h ^ h >> 32) ^ (uint64_t)(uint32_t)at[2]) * 0x9e3779b97f4a7c15u;
    return h ^ h >> 32;
}
static inline void cell_at(V3 p, float cell, int32_t at[3]) { for (int k = 0; k < 3; k++) at[k] = to_i32(floorf(p.c[k] / cell)); }
/// In how many steps a length is gone along: each is half a square at most, so that between two of them it is no farther off than a quarter.
static inline size_t steps_of(const Rim *s, float cell) { return place((double)mostf(ceilf(len(s->e) / cell * 2.f), 1.f)); }
static inline V3 step_at(const Rim *s, size_t k, size_t n) { return add(s->a, mul(s->e, (float)k / (float)n)); }
/// Whether a length comes by the square `at` of `cell`: one of its steps is no farther from it than `reach` and a quarter. The step nearest to the
/// place, `t` along it, is most often one; none that is farther from that than seventeen can be.
static bool comes_by(const Rim *s, const int32_t at[3], float t, float cell, float reach) {
    const size_t n = steps_of(s, cell), mid = place(round((double)t * (double)n));
    const float r = reach + cell * 0.25f;
    for (size_t i = 0; i <= 34; i++) {
        const size_t off = (i + 1) / 2;
        if (i % 2 ? off > mid : mid + off > n) continue;
        const V3 p = step_at(s, i % 2 ? mid - off : mid + off, n);
        bool is = true;
        for (int j = 0; j < 3; j++) is &= to_i32(floorf((p.c[j] - r) / cell)) <= at[j] && at[j] <= to_i32(floorf((p.c[j] + r) / cell));
        if (is) return true;
    }
    return false;
}
typedef struct { int32_t at[3]; uint32_t last, n; } Laying;          // `last`: one more than the last length put in it
LIST(Laying, Layings);
typedef struct { Layings cells; Ids spots; } Finding;
static inline size_t spot_of(const Finding *l, const int32_t at[3]) {
    const size_t mask = l->spots.n - 1;
    for (size_t i = cell_key(at) & mask;; i = (i + 1) & mask) {
        const uint32_t c = l->spots.p[i];
        if (c == UINT32_MAX || memcmp(l->cells.p[c].at, at, 12) == 0) return i;
    }
}
static void spots_sized(Mem *m, Finding *l, size_t n) {
    SIZED(m, l->spots, n);
    FILL(l->spots, UINT32_MAX);
    for (uint32_t c = 0; c < l->cells.n; c++) l->spots.p[spot_of(l, l->cells.p[c].at)] = c;
}
static void lay(Mem *m, Lot *l, float small, float reach) {
    const float cell = small * WIDE;
    Mem own;
    mem_open(&own);
    Finding f = {0};
    Edges pairs = {0};               // a cell, and a length that comes by it
    spots_sized(&own, &f, 64);
    // Steps: an edge past that is as if it were none, or a point far out in space would take all memory there is. A step takes 600 bytes, and the most
    // seen of the recipes is 670,000 (a robot's): four million are 2.5 GB, where 2^26 were 40.
    size_t left = (size_t)1 << 22;
    for (uint32_t i = 0; i < l->segs.n; i++) {
        const Rim *s = &l->segs.p[i];
        const size_t of_small = steps_of(s, small);
        if (of_small > left) continue;
        left -= of_small;
        const size_t n = steps_of(s, cell);
        // All that can count: what is nearer than `reach` and its own half, and no farther than `comes_by` goes; and a hair, as places are rounded.
        const float far = leastf(reach + s->half, (reach + small * 1.25f) * 1.7321f) * 1.01f + cell * 0.25f;
        for (size_t k = 0; k <= n; k++) {
            const V3 p = step_at(s, k, n);
            int32_t lo[3], hi[3];
            for (int j = 0; j < 3; j++) { const float r = far + fabsf(p.c[j]) * 2e-6f; lo[j] = to_i32(floorf((p.c[j] - r) / cell)); hi[j] = to_i32(floorf((p.c[j] + r) / cell)); }
            for (int64_t a = lo[0]; a <= hi[0]; a++) for (int64_t b = lo[1]; b <= hi[1]; b++) for (int64_t c = lo[2]; c <= hi[2]; c++) {
                const int32_t at[3] = {(int32_t)a, (int32_t)b, (int32_t)c};
                uint32_t *of = &f.spots.p[spot_of(&f, at)];
                if (*of == UINT32_MAX) {
                    if ((f.cells.n + 1) * 2 > f.spots.n) { spots_sized(&own, &f, f.spots.n * 2); of = &f.spots.p[spot_of(&f, at)]; }
                    *of = (uint32_t)f.cells.n;
                    PUSH(&own, f.cells, (Laying){{at[0], at[1], at[2]}, 0, 0});
                }
                Laying *in = &f.cells.p[*of];
                if (in->last == i + 1) continue;
                in->last = i + 1;
                in->n++;
                PUSH(&own, pairs, (Edge){{*of, i}});
            }
        }
    }
    // Put by their keys, four or fewer to a key, and no larger than they are: it is held as long as the painting is.
    size_t keys = 1;
    while (keys * 4 < f.cells.n) keys *= 2;
    SIZED(m, l->heads, keys + 1);
    FILL(l->heads, 0);
    for (size_t c = 0; c < f.cells.n; c++) l->heads.p[(cell_key(f.cells.p[c].at) & (keys - 1)) + 1]++;
    for (size_t k = 0; k < keys; k++) l->heads.p[k + 1] += l->heads.p[k];
    SIZED(m, l->cells, f.cells.n + 1);
    Ids next = {0}, goes = {0};
    SIZED(&own, next, keys);
    SIZED(&own, goes, f.cells.n);
    copy(next.p, l->heads.p, keys * sizeof *next.p);
    for (size_t c = 0; c < f.cells.n; c++) {
        const Laying *x = &f.cells.p[c];
        goes.p[c] = next.p[cell_key(x->at) & (keys - 1)]++;
        l->cells.p[goes.p[c]] = (Cell){{x->at[0], x->at[1], x->at[2]}, x->n};
    }
    uint32_t all = 0;
    for (size_t c = 0; c < f.cells.n; c++) { const uint32_t n = l->cells.p[c].from; l->cells.p[c].from = all; all += n; }
    l->cells.p[f.cells.n] = (Cell){{0, 0, 0}, all};
    SIZED(m, l->in, all);
    for (size_t c = 0; c < f.cells.n; c++) f.cells.p[c].n = l->cells.p[goes.p[c]].from;
    for (size_t i = 0; i < pairs.n; i++) l->in.p[f.cells.p[pairs.p[i].v[0]].n++] = pairs.p[i].v[1];
    mem_close(&own);
}

typedef struct { const Mesh *m; Ids face; Keyeds *by; int which; } Siding;
static inline int32_t key_of(float x) { double r = round((double)x * 1e6); return r >= 2147483647. ? INT32_MAX : r <= -2147483648. ? INT32_MIN : r != r ? 0 : (int32_t)r; }
static inline uint32_t after(const Mesh *m, uint32_t f, uint32_t c) { return c + 1 == m->from.p[f + 1] ? m->from.p[f] : c + 1; }
/// The two ends of a side, the lower first.
static void side_key(const Siding *w, uint32_t c, int32_t k[6]) {
    int32_t p[2][3];
    uint32_t v[2] = {w->m->corners.p[c], w->m->corners.p[after(w->m, w->face.p[c], c)]};
    for (int e = 0; e < 2; e++) for (int j = 0; j < 3; j++) p[e][j] = key_of(AT(w->m->at, v[e]).c[j]);
    int first = 0;
    for (int j = 2; j >= 0; j--) if (p[0][j] != p[1][j]) first = p[0][j] > p[1][j];
    memcpy(k, p[first], 12);
    memcpy(k + 3, p[!first], 12);
}
static void side_keys(void *of, size_t from, size_t to) {
    Siding *w = of;
    for (size_t i = from; i < to; i++) {
        int32_t k[6];
        side_key(w, w->by->p[i].v, k);
        w->by->p[i].key = (uint64_t)((uint32_t)k[w->which * 2] ^ 0x80000000u) << 32 | ((uint32_t)k[w->which * 2 + 1] ^ 0x80000000u);
    }
}

/// The corners by where the ends of their sides are, and for each the other one of its side. One point may be there several times, once for
/// each seam. The last numbers first: each sorting keeps what is alike in the order it was in.
static void sides_met(Mem *m, const Mesh *mesh, unsigned threads, Siding *w, Ids *mate) {
    Keyeds spare = {0};
    SIZED(m, *w->by, mesh->corners.n);
    SIZED(m, w->face, mesh->corners.n);
    for (uint32_t f = 0; f < faces_of(mesh); f++) for (uint32_t c = mesh->from.p[f]; c < mesh->from.p[f + 1]; c++) { AT(w->face, c) = f; w->by->p[c] = (Keyed){0, c}; }
    for (w->which = 2; w->which >= 0; w->which--) { share(w->by->n, 4096, threads, side_keys, w); sort_keyed(m, w->by, &spare, threads); }
    FILL(*mate, NONE);
    int32_t key[6] = {0}, next[6] = {0};
    for (size_t i = 0, j; i < w->by->n; i = j) {
        if (!i) side_key(w, w->by->p[0].v, key);
        for (j = i + 1; j < w->by->n; j++) { side_key(w, w->by->p[j].v, next); if (memcmp(key, next, sizeof key)) break; }
        memcpy(key, next, sizeof key);
        if (j - i != 2) continue;
        const uint32_t c = w->by->p[i].v, d = w->by->p[i + 1].v;
        mate->p[c] = d;
        mate->p[d] = c;
    }
}
Ids rim_mates(Mem *m, const Mesh *mesh, unsigned threads) {
    Mem own;
    mem_open(&own);
    Keyeds by = {0};
    Siding w = {.m = mesh, .by = &by};
    Ids mate = {0};
    SIZED(m, mate, mesh->corners.n);
    sides_met(&own, mesh, threads, &w, &mate);
    mem_close(&own);
    return mate;
}

/// A way straight on over the faces, across an edge: where it is, by which corner's side it came into its face, how far it has gone and how
/// far round the faces have turned by there.
typedef struct { uint32_t face, by; V3 p; float gone, next, turned, met; uint32_t over; } Stroll;
typedef struct { const Mesh *m; const uint32_t *mate, *face; V3 axis; float bend, far; } Across;
/// Where it leaves the face it is on: `next` that far from the edge, over the side of the corner `over`; NONE where it ends.
static void stroll_on(const Across *w, Stroll *s, V3 n, V3 d) {
    float best = FLT_MAX;
    s->over = NONE;
    for (uint32_t c = w->m->from.p[s->face]; c < w->m->from.p[s->face + 1]; c++) {
        if (c == s->by) continue;
        const V3 a = w->m->at.p[w->m->corners.p[c]], in = cross(n, sub(w->m->at.p[w->m->corners.p[after(w->m, s->face, c)]], a));
        const float goes = dot(d, in);
        if (goes >= 0.f) continue;
        const float t = mostf(dot(sub(a, s->p), in) / goes, 0.f);
        if (t < best) { best = t; s->over = c; }
    }
    if (s->over == NONE || w->mate[s->over] == NONE || s->gone + best > w->far) { s->over = NONE; return; }
    s->next = s->gone + best;
    s->p = add(s->p, mul(d, best));
}
/// Over the next side: false where the form ends there, bends the other way or stands across. `met`: how far off it last turned.
static bool stroll_over(const Across *w, Stroll *s, V3 first, V3 way, float hand) {
    if (s->over == NONE) return false;
    const uint32_t by = w->mate[s->over], f = w->face[by];
    const V3 o = unit(face_way(w->m, f)), on = mul(unit(cross(o, w->axis)), hand);
    const float turned = atan2f(dot(o, way), dot(o, first)) * w->bend;
    s->gone = s->next;
    s->by = by;
    s->face = f;
    if (turned < s->turned - 0.05f || !(len(on) > 0.5f)) { s->over = NONE; return false; }
    if (turned > s->turned + 0.01f) { s->turned = turned; s->met = s->gone; }
    stroll_on(w, s, o, on);
    return true;
}
/// How far on from there the form turns again by as much as counts: a strip's width, however many faces it is made of. `far` where it does not, or bends the other way first.
static float strip_on(const Across *w, Stroll s, V3 first, V3 way, float hand, float much) {
    const float had = s.turned, from = s.met;
    for (int i = 0; i < 32; i++) {
        if (!stroll_over(w, &s, first, way, hand)) return w->far;
        if (s.turned - had >= much) return s.met - from;
    }
    return w->far;
}
/// How round the form is at an edge that turns by `turn`: a thinned round has strips and slivers of any width, so not by the face beside it but by
/// how far one has to go, to both sides, until the form has turned enough to be seen, and the strip after that. `inside`: how far the round goes on
/// to both.
static float round_across(const Across *w, uint32_t c, const V3 n[2], V3 mid, float turn, float thin, float *inside) {
    const float ENOUGH = 0.3f, hand[2] = {1.f, -1.f};
    Stroll side[2];
    V3 way[2];
    for (int k = 0; k < 2; k++) {
        const uint32_t by = k ? w->mate[c] : c;
        // The first lies on the one hand of the edge, the second on the other.
        way[k] = mul(unit(cross(n[k], w->axis)), hand[k]);
        side[k] = (Stroll){.face = w->face[by], .by = by, .p = mid, .over = NONE};
        stroll_on(w, &side[k], n[k], way[k]);
    }
    float all = turn;
    for (int i = 0; i < 32 && all < ENOUGH; i++) {
        const int k = side[1].over == NONE || (side[0].over != NONE && side[0].next <= side[1].next) ? 0 : 1;
        if (side[k].over == NONE) break;
        const Stroll was = side[k];
        stroll_over(w, &side[k], n[k], way[k], hand[k]);
        // One that turns far more than this is an edge by itself, and this one none beside it.
        if (side[k].turned - was.turned > turn * 4.f) { side[k] = was; side[k].over = NONE; continue; }
        all = turn + side[0].turned + side[1].turned;
    }
    *inside = leastf(side[0].met, side[1].met);
    if (all < ENOUGH) return FLT_MAX;
    // Between the two strips' widths: of a slant the slant's own counts most, of a round in unlike steps both.
    float strip[2];
    for (int k = 0; k < 2; k++) strip[k] = leastf(strip_on(w, side[k], n[k], way[k], hand[k], turn * 0.3f), w->far);
    const float both = strip[0] < w->far || strip[1] < w->far ? mostf(sqrtf(strip[0] * strip[1]), thin) : thin;
    return (side[0].met + side[1].met + both) / all * 0.85f;
}

/// A length that may count: how much, of 1, and the points at its ends.
typedef struct { Rim seg; float much, turn; uint32_t low, end[2]; } Maybe;
LIST(Maybe, Maybes);
/// An edge goes on: a short one among others that do not count is a crumb of the mesh and counts no more than they do; and one that goes on
/// from others counts nearly as they do, though a thinned mesh has it between broader faces: no line stops short.
static void edges_go_on(Mem *m, Maybes *of, float reach) {
    Keyeds ends = {0}, spare = {0};
    Floats next = {0};
    Ids heads = {0};
    SIZED(m, ends, of->n * 2);
    SIZED(m, next, of->n);
    for (size_t i = 0; i < ends.n; i++) {
        const Rim *s = &of->p[i / 2].seg;
        const V3 p = i % 2 ? add(s->a, s->e) : s->a;
        // To a hundredth of a millimetre, and those that lie in apart from those that stand out.
        const int32_t at[3] = {to_i32(roundf(p.c[0] * 1e5f)), to_i32(roundf(p.c[1] * 1e5f)), to_i32(roundf(p.c[2] * 1e5f))};
        ends.p[i] = (Keyed){cell_key(at) ^ of->p[i / 2].low, (uint32_t)i};
    }
    sort_keyed(m, &ends, &spare, 1);
    for (uint32_t i = 0; i < ends.n; i++) {
        if (!i || ends.p[i].key != ends.p[i - 1].key) PUSH(m, heads, i);
        of->p[ends.p[i].v / 2].end[ends.p[i].v % 2] = (uint32_t)heads.n - 1;
    }
    PUSH(m, heads, (uint32_t)ends.n);
    for (int turn = 0; turn < 4; turn++) {
        for (uint32_t i = 0; i < of->n; i++) {
            const Maybe *x = &of->p[i];
            float any[2] = {0.f, 0.f}, on[2] = {0.f, 0.f};
            const V3 way = unit(x->seg.e);
            for (int k = 0; k < 2; k++) {
                // A point where hundreds meet is the middle of a fan.
                const uint32_t from = heads.p[x->end[k]], to = heads.p[x->end[k] + 1];
                for (uint32_t j = from; j < to && j < from + 24; j++) {
                    const Maybe *y = &of->p[ends.p[j].v / 2];
                    if (y == x) continue;
                    any[k] = mostf(any[k], y->much);
                    if (fabsf(dot(way, unit(y->seg.e))) > 0.8f) on[k] = mostf(on[k], y->much);
                }
            }
            const float least_ = leastf(any[0], any[1]), goes = (on[0] + on[1]) * 0.5f, small = withinf(1.5f - len(x->seg.e) / (reach * 2.f), 0.f, 1.f);
            float much = x->much;
            if (least_ < much) much += (least_ - much) * small;
            else if (goes > much && x->turn > 0.12f) much += (goes - much) * 0.7f * withinf((x->turn - 0.12f) / 0.12f, 0.f, 1.f);
            next.p[i] = much;
        }
        for (size_t i = 0; i < of->n; i++) of->p[i].much = next.p[i];
    }
}

Rims *rim_new(Mem *m, const Mesh *mesh, double reach_, unsigned threads) {
    float reach = (float)reach_;
    size_t got = 0;
    Rims *all = mem_grow(m, NULL, &got, 1, sizeof *all);
    *all = (Rims){.cell = reach, .reach = reach};
    Mem own;
    mem_open(&own);
    Keyeds by = {0};
    Ids mate = {0};
    Maybes some = {0};
    Siding w = {.m = mesh, .by = &by};
    SIZED(&own, mate, mesh->corners.n);
    sides_met(&own, mesh, threads, &w, &mate);
    // Of a dense sculpt the small faces that turn by next to nothing are one smooth face, and too many.
    size_t bent_ = 0;
    for (uint32_t c = 0; c < mate.n; c++) {
        const uint32_t d = mate.p[c];
        if (d == NONE || d < c) continue;
        const float same = dot(unit(face_way(mesh, w.face.p[c])), unit(face_way(mesh, w.face.p[d])));
        bent_ += same < 0.9992f && same > 0.9928f;
    }
    const bool crowded = bent_ > 100000;
    for (size_t i = 0; i + 1 < by.n; i++) {
        const uint32_t c = by.p[i].v;
        // Each side once: at the first of its two.
        if (mate.p[c] == NONE || mate.p[c] != by.p[i + 1].v) continue;
        const uint32_t f = w.face.p[c], g = w.face.p[mate.p[c]];
        V3 n = unit(face_way(mesh, f)), o = unit(face_way(mesh, g));
        float turn = acosf(withinf(dot(n, o), -1.f, 1.f));
        if (turn < 0.04f) continue;
        V3 a = mesh->at.p[mesh->corners.p[c]], b = mesh->at.p[mesh->corners.p[after(mesh, f, c)]], e = sub(b, a);
        float l = len(e);
        if (l < 1e-7f) continue;
        // How far a face goes from the edge, and whether that is below the other's plane.
        float wide_[2] = {0.f, 0.f}, below = 0.f;
        for (int k = 0; k < 2; k++) for (uint32_t x = mesh->from.p[k ? g : f]; x < mesh->from.p[(k ? g : f) + 1]; x++) {
            V3 d = sub(mesh->at.p[mesh->corners.p[x]], a);
            wide_[k] = mostf(wide_[k], len(cross(d, e)) / l);
            if (k) { float z = dot(n, d); if (fabsf(z) > fabsf(below)) below = z; }
        }
        // The round it is a part of. The last step of one has a side beside it, and that is no part of the round.
        float thin = leastf(wide_[0], wide_[1]), broad = mostf(wide_[0], wide_[1]), inside = 0.f;
        if (crowded && turn < 0.12f && broad < reach * 0.1f) continue;
        const Across way = {mesh, mate.p, w.face.p, mul(e, 1.f / l), below < 0.f ? 1.f : -1.f, reach * 2.f};
        // From a sixth of a circle on it is a corner however broad its faces are; a little below that it is on the way to one.
        const float corner = withinf((turn - 0.8f) / 0.24f, 0.f, 1.f);
        float r = corner < 1.f ? round_across(&way, c, (V3[2]){n, o}, add(a, mul(e, 0.5f)), turn, thin, &inside) : 0.f;
        if (corner > 0.f) r = leastf(r, reach * (2.2f - 0.8f * corner) * (1.f - corner));
        const float much = withinf((2.2f - r / reach) / 0.8f, 0.f, 1.f);
        V3 s = add(n, o);
        float k = len(s);
        Rim seg = {a, e, k > 1e-6f ? mul(s, 1.f / k) : n, 1.f / (l * l), keen(r), inside + (turn < 0.6f && broad < thin * 3.f ? thin * 0.5f : 0.f)};
        PUSH(&own, some, ((Maybe){seg, much, turn, below < 0.f ? 0 : 1, {0, 0}}));
    }
    edges_go_on(&own, &some, reach);
    for (size_t i = 0; i < some.n; i++) {
        Maybe *x = &some.p[i];
        if (!(x->much > 0.04f)) continue;              // what nobody sees
        if (x->much < 1.f) x->seg.sharp = keen(reach * (2.2f - 0.8f * x->much));
        PUSH(m, all->of[x->low].segs, x->seg);
    }
    lay(m, &all->of[0], all->cell, all->reach);
    lay(m, &all->of[1], all->cell, all->reach);
    mem_close(&own);
    return all;
}
size_t rim_count(const Rims *r, bool low) { return r->of[low].segs.n; }

/// One more length looked at: `at` is the place's square of `reach`; what is nearer than `sure` comes by it whatever its steps.
static inline void nearer(const Rims *r, const Rim *s, V3 p, V3 n, const int32_t at[3], float sure, float *best, float *sharp) {
    // The edge of another thing that lies near, or of the far side, is not this one's.
    if (dot(s->n, n) < 0.25f) return;
    V3 w = sub(p, s->a);
    float t = withinf(dot(w, s->e) * s->by, 0.f, 1.f), off = len(sub(w, mul(s->e, t))), d = mostf(off - s->half, 0.f);
    if (!(d < r->reach)) return;
    // Of two as near as each other the sharper; a dull one farther off does not hide it.
    if ((1.f - d / r->reach) * s->sharp > (1.f - leastf(*best / r->reach, 1.f)) * *sharp && (off < sure || comes_by(s, at, t, r->cell, r->reach))) { *best = d; *sharp = s->sharp; }
}
static inline float sure_of(const Rims *r, V3 p) { return r->reach * 0.99f - mostf(fabsf(p.c[0]), mostf(fabsf(p.c[1]), fabsf(p.c[2]))) * 4e-6f; }
RimNear rim_near(const Rims *r, V3 p, V3 n) {
    RimNear out;
    int32_t at[3], wide_[3];
    cell_at(p, r->cell, at);
    cell_at(p, r->cell * WIDE, wide_);
    const uint64_t key = cell_key(wide_);
    const float sure = sure_of(r, p);
    for (int k = 0; k < 2; k++) {
        const Lot *l = &r->of[k];
        float best = FLT_MAX, sharp = 0.f;
        const size_t head = key & (l->heads.n - 2);
        for (uint32_t c = l->heads.p[head], end = l->heads.p[head + 1]; c < end; c++) {
            if (memcmp(l->cells.p[c].at, wide_, 12)) continue;
            for (uint32_t i = l->cells.p[c].from, to = l->cells.p[c + 1].from; i < to; i++) nearer(r, &l->segs.p[l->in.p[i]], p, n, at, sure, &best, &sharp);
            break;
        }
        out.of[k].off = best;
        out.of[k].sharp = sharp;
    }
    return out;
}
/// The lengths by the square `wide_` that can count for any place within `far` of `mid`, in the order they lie there, into `some`: how many.
static size_t rim_some(const Rims *r, const Lot *l, const int32_t wide_[3], V3 mid, float far, uint32_t *some, size_t room) {
    const size_t head = cell_key(wide_) & (l->heads.n - 2);
    size_t n = 0;
    for (uint32_t c = l->heads.p[head], end = l->heads.p[head + 1]; c < end; c++) {
        if (memcmp(l->cells.p[c].at, wide_, 12)) continue;
        for (uint32_t i = l->cells.p[c].from, to = l->cells.p[c + 1].from; i < to; i++) {
            const Rim *s = &l->segs.p[l->in.p[i]];
            const V3 w = sub(mid, s->a), off = sub(w, mul(s->e, withinf(dot(w, s->e) * s->by, 0.f, 1.f)));
            const float reach = r->reach + s->half + far;
            if (dot(off, off) > reach * reach) continue;
            if (n == room) return SIZE_MAX;
            some[n++] = l->in.p[i];
        }
        break;
    }
    return n;
}
void rim_nears(const Rims *r, const V3 *p, const V3 *ways, size_t n, RimNear *out) {
    enum { FEW = 16, ROOM = 2048 };
    uint32_t some[ROOM];
    for (size_t from = 0, to; from < n; from = to) {
        // A few that lie in one square.
        int32_t wide_[3], next[3];
        cell_at(p[from], r->cell * WIDE, wide_);
        V3 lo = p[from], hi = lo;
        for (to = from + 1; to < n && to < from + FEW; to++) {
            cell_at(p[to], r->cell * WIDE, next);
            if (memcmp(next, wide_, 12)) break;
            for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], p[to].c[k]); hi.c[k] = mostf(hi.c[k], p[to].c[k]); }
        }
        const V3 mid = lerp(lo, hi, .5f);
        // A hair more, as places are rounded.
        const float far = len(sub(hi, mid)) * 1.001f + r->reach * 1e-3f + len(mid) * 4e-6f;
        for (int k = 0; k < 2; k++) {
            const Lot *l = &r->of[k];
            const size_t many = to - from > 2 ? rim_some(r, l, wide_, mid, far, some, ROOM) : SIZE_MAX;
            for (size_t i = from; i < to; i++) {
                if (many == SIZE_MAX) { out[i].of[k] = rim_near(r, p[i], ways[i]).of[k]; continue; }
                int32_t at[3];
                float best = FLT_MAX, sharp = 0.f;
                cell_at(p[i], r->cell, at);
                const float sure = sure_of(r, p[i]);
                for (size_t j = 0; j < many; j++) nearer(r, &l->segs.p[some[j]], p[i], ways[i], at, sure, &best, &sharp);
                out[i].of[k].off = best;
                out[i].of[k].sharp = sharp;
            }
        }
    }
}
RimNear rim_near_plain(const Rims *r, V3 p, V3 n) {
    RimNear out;
    int32_t at[3];
    cell_at(p, r->cell, at);
    const float sure = sure_of(r, p);
    for (int k = 0; k < 2; k++) {
        float best = FLT_MAX, sharp = 0.f;
        for (size_t i = 0; i < r->of[k].segs.n; i++) nearer(r, &r->of[k].segs.p[i], p, n, at, sure, &best, &sharp);
        out.of[k].off = best;
        out.of[k].sharp = sharp;
    }
    return out;
}
float rim_much(double reach, bool low, const RimNear *near) {
    float r = (float)reach, d = near->of[low].off, sharp = near->of[low].sharp;
    return sharp > 0.f ? mostf(1.f - d / r, 0.f) * withinf((2.2f - round_of(sharp) / r) / 0.8f, 0.f, 1.f) : 0.f;
}
