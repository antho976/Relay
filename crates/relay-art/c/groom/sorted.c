// Which hairs share a strip, and the strips a sample of them lies on: lashes and manes, and what is sorted for the others. Of src/groom/cards.rs.
#include "groom/strip.h"
#include "base/sort.h"

/// How long a hair is, as a share of its guides: its points lie evenly over that.
float groom_whole(const Groom *g, uint32_t i) { return withinf(AT(g->roots, i).long_, 0.02f, 1.f); }
/// Where a root's guides are drawn together, how far along their row they start and how long they are.
static V3 tie_of(const Groom *g, const GroomRoot *r) {
    V3 t = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) t = add(t, mul(AT(g->tie, r->by[k]), r->w[k]));
    return t;
}
float groom_end(const Groom *g, uint32_t i) {
    float own = groom_whole(g, i);
    if (g->style.rope > 0.f && g->style.plait > 0.f && g->style.comb.is == COMB_KNOT) {
        V3 t = tie_of(g, &AT(g->roots, i));
        // From its band on it is in a plait.
        if (t.c[0] < 1.f) return leastf(own, t.c[0] + 1.0f * g->cm / mostf(t.c[2], 1e-4f));
    }
    return own;
}
bool groom_woven(const Groom *g) { return g->style.plait > 0.f && g->style.rope > 0.8f && g->style.comb.is == COMB_KNOT; }
bool groom_baked(const Groom *g) { return g->style.curl.c[0] > 0.f && g->style.curl.c[1] < 3.f; }
static float spins(const Groom *g) { const RStyle *s = &g->style; return s->curl.c[0] > 0.f ? s->long_ * (1.f - s->curls) / s->curl.c[1] : 0.f; }
float groom_turns(const Groom *g) { return groom_baked(g) ? 0.f : spins(g); }
float groom_waves(const Groom *g) { const RStyle *s = &g->style; return s->wave.c[0] >= 0.4f ? s->long_ / s->wave.c[1] : 0.f; }
static GroomOf of_root(const Groom *g, const GroomRoot *r) {
    const RStyle *s = &g->style;
    // What hangs in the face is a few hairs by themselves.
    if (groom_scalp(s) && s->comb.is != COMB_ROWS && AT(g->side, r->by[0]) >= GROOM_WISP) return OF_LOOSE;
    return !r->loose ? OF_MASS : !groom_scalp(s) || r->long_ * s->long_ > leastf(4.f, 0.5f * s->long_) ? OF_LOOSE : OF_SHORT;
}
bool groom_has(const Groom *g, const GroomRoot *r, GroomOf kind) { GroomOf own = of_root(g, r); return own == kind || (kind == OF_UNDER && own == OF_MASS); }

// ---- which strips hairs of one kind go on
typedef struct { V3 at; float n; } Sum3;
LIST(Sum3, Sum3s);
typedef struct { const Groom *g; const GroomNear *near; Ids of; } Besides;
static void beside_some(void *of, size_t from, size_t to) {
    const Besides *a = of;
    for (size_t i = from; i < to; i++) { GroomFound f[1]; AT(a->of, i) = groom_near_few(a->near, AT(a->g->locks[1], i).at, 1, NULL, NULL, 0, f) ? f[0].i : 0; }
}
/// For a coat all over a body: thousands of locks alike, each put with those that grow beside it.
static Ids beside(Mem *m, const Groom *g, size_t many, unsigned threads) {
    const GroomRoots *all = &g->locks[1];
    Besides a = {.g = g};
    SIZED(m, a.of, all->n);
    V3s mids = {0};
    Sum3s sums = {0};
    Mem own;
    mem_open(&own);
    SIZED(&own, mids, many);
    for (size_t k = 0; k < many; k++) AT(mids, k) = AT(*all, k * all->n / many).at;
    V3 lo = {{FLT_MAX, FLT_MAX, FLT_MAX}}, hi = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    for (size_t i = 0; i < all->n; i++) { lo = lower(lo, AT(*all, i).at); hi = upper(hi, AT(*all, i).at); }
    V3 s = sub(hi, lo);
    float cell = sqrtf(2.f * (s.c[0] * s.c[1] + s.c[1] * s.c[2] + s.c[2] * s.c[0]) / (float)many);
    for (int t = 0; t < 3; t++) {
        Mem round;
        mem_open(&round);
        GroomNear near = near_new(cell);
        for (uint32_t i = 0; i < mids.n; i++) groom_near_put(&round, &near, AT(mids, i), i);
        a.near = &near;
        share(all->n, 256, threads, beside_some, &a);
        mem_close(&round);
        SIZED(&own, sums, many);
        FILL(sums, ((Sum3){0}));
        for (size_t i = 0; i < all->n; i++) { Sum3 *o = &AT(sums, AT(a.of, i)); o->at = add(o->at, AT(*all, i).at); o->n += 1.f; }
        for (size_t k = 0; k < many; k++) if (AT(sums, k).n > 0.f) AT(mids, k) = mul(AT(sums, k).at, 1.f / AT(sums, k).n);
    }
    mem_close(&own);
    return a.of;
}
typedef struct { float c[12]; } What;
LIST(What, Whats);
static inline float what_far(const What *a, const What *b) {
    float s = 0.f;
    for (int k = 0; k < 12; k++) s += (a->c[k] - b->c[k]) * (a->c[k] - b->c[k]);
    return s;
}
typedef struct { const Whats *what, *mids; Floats near; Ids of; What next; } Sorting;
static void near_first(void *of, size_t from, size_t to) {
    const Sorting *a = of;
    for (size_t i = from; i < to; i++) { float d = FLT_MAX; for (size_t k = 0; k < a->mids->n; k++) d = leastf(d, what_far(&AT(*a->what, i), &AT(*a->mids, k))); AT(a->near, i) = d; }
}
static void near_next(void *of, size_t from, size_t to) {
    const Sorting *a = of;
    float *near = SPAN(a->near, from, to - from);
    const What *what = SPAN(*a->what, from, to - from);
    for (size_t i = 0; i < to - from; i++) near[i] = leastf(near[i], what_far(&what[i], &a->next));
}
static void sort_some(void *of, size_t from, size_t to) {
    const Sorting *a = of;
    for (size_t i = from; i < to; i++) {
        float best = FLT_MAX;
        uint32_t at = 0;
        const What *w = &AT(*a->what, i), *mids = a->mids->p;
        for (uint32_t k = 0; k < a->mids->n; k++) { float d = what_far(w, &mids[k]); if (d < best) { best = d; at = k; } }
        AT(a->of, i) = at;
    }
}
/// What goes its own way round and round has strips of its own: of a curl one behind the other, else side by side.
static Ids by_curl(Mem *m, const Groom *g, V3s lie, size_t n, size_t many, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t all = g->locks[1].n;
    Ids of = {0}, to = {0};
    SIZED(m, of, all);
    SIZED(&own, to, all);
    for (size_t i = 0; i < all; i++) AT(to, i) = AT(g->locks[1], i).lock[0];
    GroomHeaps in = groom_heaps(&own, to, g->locks[0].n);
    Keyeds order = {0}, spare = {0};
    size_t next = 0;
    const size_t at = place((double)(0.6f * (float)(n - 1)));
#define SPOT_(i) AT(lie, (i) * n + at)
    for (size_t c = 0; c < g->locks[0].n; c++) {
        const size_t l = heap_n(&in, c);
        if (!l) continue;
        const uint32_t *p = heap_at(&in, c);
        V3 mid = {{0.f, 0.f, 0.f}}, long_ = {{1.f, 0.7f, 0.4f}};
        for (size_t k = 0; k < l; k++) mid = add(mid, SPOT_(p[k]));
        mid = mul(mid, 1.f / (float)l);
        // Along what it is widest.
        for (int t = 0; t < 8; t++) {
            V3 s = {{1e-9f, 1e-9f, 1e-9f}};
            for (size_t k = 0; k < l; k++) { V3 d = sub(SPOT_(p[k]), mid); s = add(s, mul(d, dot(d, long_))); }
            long_ = unit(s);
        }
        order.n = 0;
        for (size_t k = 0; k < l; k++) {
            float key = g->style.curl.c[0] > 0.f && !groom_baked(g) ? groom_behind(g, p[k]) : dot(sub(SPOT_(p[k]), mid), long_);
            PUSH(&own, order, (Keyed){(uint64_t)groom_tinted(&g->look, g->seed, 0, p[k]).streak << 32 | key_of(key), p[k]});
        }
        sort_keyed(&own, &order, &spare, threads);
        size_t some = between(many * l / all, 1, l);
        for (size_t k = 0; k < l; k++) AT(of, AT(order, k).v) = (uint32_t)(next + k * some / l);
        next += some;
    }
    mem_close(&own);
    return of;
}
Ids groom_sorted(Mem *m, const Groom *g, const GroomPosed *p, size_t many, GroomOf kind, unsigned threads) {
    Mem own;
    mem_open(&own);
    const RStyle *st = &g->style;
    const size_t n = p->n, all = g->locks[1].n;
    V3s lie = groom_lies(&own, g, p, threads);
    Ids on = {0}, out = {0};
    Flags has = {0};
    SIZED(&own, has, all);
    if (kind != OF_MASS) { for (size_t i = 0; i < g->roots.n; i++) if (groom_has(g, &AT(g->roots, i), kind)) AT(has, AT(g->roots, i).lock[1]) = 1; } else FILL(has, 1);
    for (uint32_t i = 0; i < all; i++) if (AT(has, i)) PUSH(&own, on, i);
    // Each brow has its own, and each lid.
    const bool apart = st->comb.is == COMB_BROW || st->comb.is == COMB_LASH;
    many = least_of(most_of(many, apart ? 8 : 1), most_of(on.n, 1));
    if (!on.n) {
        SIZED(m, out, all);
        FILL(out, UINT32_MAX);
    } else if (g->varied && all > 5000) out = beside(m, g, many, threads);
    else if (kind == OF_MASS && (st->curl.c[0] > 0.f || groom_waves(g) > 0.f) && g->locks[0].n * 3 <= many * 2) out = by_curl(m, g, lie, n, many, threads);
    else {
        const float spots[4][2] = {{0.f, 1.f}, {0.3f, 1.f}, {0.6f, 1.f}, {1.f, 0.7f}}, reach = kind == OF_SHORT ? leastf(4.f / st->long_, 1.f) : 1.f;
        Whats what = {0}, mids = {0};
        SIZED(&own, what, on.n);
        for (size_t j = 0; j < on.n; j++) {
            const uint32_t i = AT(on, j);
            What *o = &AT(what, j);
            for (int k = 0; k < 4; k++) {
                V3 q = AT(lie, i * n + place((double)ceilf(spots[k][0] * reach * (float)(n - 1))));
                for (int c = 0; c < 3; c++) o->c[k * 3 + c] = q.c[c] / g->cm * spots[k][1];
            }
            if (apart) o->c[0] += 100.f * (float)AT(g->side, AT(g->locks[1], i).by[0]);
            // A streak is seen by what lies beside it: mixed with that it is gone.
            if (groom_tinted(&g->look, g->seed, 0, i).streak) o->c[1] += 3.f;
        }
        // Every so many of them to begin with, as they are strewn evenly over the skin; and then each time the one farthest from all there are,
        // so that a few hairs that go their own way have a strip of their own.
        Sorting a = {.what = &what, .mids = &mids};
        SIZED(&own, a.near, on.n);
        SIZED(&own, a.of, on.n);
        const size_t even = most_of(many / 2, 1);
        for (size_t k = 0; k < even; k++) PUSH(&own, mids, AT(what, k * on.n / even));
        share(on.n, 32, threads, near_first, &a);
        while (mids.n < many) {
            float d = 0.f;
            size_t next = 0;
            for (size_t i = 0; i < on.n; i++) if (AT(a.near, i) > d) { d = AT(a.near, i); next = i; }
            a.next = AT(what, next);
            share(on.n, 4096, threads, near_next, &a);
            PUSH(&own, mids, a.next);
        }
        Whats sum = {0};
        Floats of_each = {0};
        SIZED(&own, sum, many);
        SIZED(&own, of_each, many);
        for (int t = 0; t < 6; t++) {
            share(on.n, 32, threads, sort_some, &a);
            FILL(sum, ((What){0}));
            FILL(of_each, 0.f);
            for (size_t i = 0; i < on.n; i++) { uint32_t k = AT(a.of, i); AT(of_each, k) += 1.f; for (int c = 0; c < 12; c++) AT(sum, k).c[c] += AT(what, i).c[c]; }
            for (size_t k = 0; k < many; k++) if (AT(of_each, k) > 0.f) for (int c = 0; c < 12; c++) AT(mids, k).c[c] = AT(sum, k).c[c] / AT(of_each, k);
        }
        SIZED(m, out, all);
        FILL(out, UINT32_MAX);
        for (size_t i = 0; i < on.n; i++) AT(out, AT(on, i)) = AT(a.of, i);
    }
    mem_close(&own);
    return out;
}

// ---- the strips a sample of hairs lies on
/// How wide a strip of fur is so far along, beside a plain one.
static float point_(float v) { return mix(0.80f, 1.1f, ease(v / 0.12f)) * mix(1.f, 0.80f, ease((v - 0.5f) / 0.5f)); }
typedef struct { Mem *m; const Groom *g; const GroomPosed *p; const GroomStrands *few; GroomOf kind; GroomHeaps own; Floats ends; Ids count, mid; size_t steps; GroomLocks out; } Laying;
/// Out of the head at a place of a strip, and below it out from its middle line.
static V3 out_of(const Laying *a, size_t by, float u, V3 at) {
    const Groom *g = a->g;
    size_t i = least_of(place((double)(u * (float)(a->p->n - 1))), a->p->n - 1);
    V3 ground = v4_way(&AT(a->p->ground, by * a->p->n + i));
    if (!g->cap) return ground;
    V3 d = sub(at, g->cap->mid);
    d = unit(v3(d.c[0], d.c[1], mostf(d.c[2], -2.f * g->cm) * (d.c[2] > 0.f ? 1.f : 0.3f)));
    return unit(add(ground, d));
}
static void lay_one(const Laying *a, Mem *own, size_t k) {
    const Groom *g = a->g;
    const RStyle *st = &g->style;
    const GroomStrands *few = a->few;
    const GroomOf kind = a->kind;
    const size_t many = heap_n(&a->own, k), steps = a->steps;
    const bool lash = st->comb.is == COMB_LASH;
    // Lashes stand two or one by themselves too.
    if (many <= (lash ? 0 : 2)) return;
    const uint32_t *in = heap_at(&a->own, k);
    const float cm = g->cm;
    Floats e = {0}, wide_ = {0}, back = {0};
    SIZED(own, e, many);
    for (size_t i = 0; i < many; i++) AT(e, i) = AT(a->ends, in[i]);
    order_floats(e.p, many);
    // It goes on for as long as some of its hairs do.
    const float end = AT(e, many * 9 / 10);
#define U(j) (end * (float)(j) / (float)(steps - 1))
#define HAIR(i) SPAN(few->at, (i) * few->n, few->n)
    V3s there = {0}, line = {0}, was = {0}, room = {0};
    Ids from = {0};
    SIZED(own, line, steps);
    SIZED(own, from, steps + 1);
    for (size_t j = 0; j < steps; j++) {
        AT(from, j) = (uint32_t)there.n;
        V3 sum = {{0.f, 0.f, 0.f}};
        float n = 0.f;
        for (size_t i = 0; i < many; i++) {
            if (!lash && !(AT(a->ends, in[i]) >= U(j) * 0.999f)) continue;
            V3 q = line_past(HAIR(in[i]), few->n, groom_whole(g, AT(few->which, in[i])), U(j));
            PUSH(own, there, q);
            sum = add(sum, q);
            n += 1.f;
        }
        AT(line, j) = mul(sum, 1.f / mostf(n, 1.f));
    }
    AT(from, steps) = (uint32_t)there.n;
    groom_smooth(line.p, steps, 2);
    if (groom_baked(g)) {
        // The middle of one whole turn at each place, and as much of one as there is near its ends.
        size_t turn = most_of(place((double)roundf(st->curl.c[1] / (end * st->long_) * (float)(steps - 1) / 2.f)), 1);
        SIZED(own, was, steps);
        for (int t = 0; t < 2; t++) {
            copy(was.p, line.p, steps * sizeof(V3));
            for (size_t j = 0; j < steps; j++) {
                size_t r = least_of(least_of(turn, j), steps - 1 - j);
                V3 sum = {{0.f, 0.f, 0.f}};
                for (size_t i = j - r; i <= j + r; i++) sum = add(sum, AT(was, i));
                AT(line, j) = mul(sum, 1.f / (float)(2 * r + 1));
            }
        }
    }
    const uint32_t mid = AT(a->mid, k);
    const size_t by = AT(g->locks[1], mid).by[0];
    SIZED(own, room, steps * 6);
    V3 *ways = room.p, *outs = room.p + steps, *side = room.p + 2 * steps, *up = room.p + 3 * steps, *round = room.p + 4 * steps, *deeper = room.p + 5 * steps;
    for (size_t j = 0; j < steps; j++) { ways[j] = way_of(line.p, j, steps); outs[j] = out_of(a, by, U(j), AT(line, j)); }
    V3 last = unit(cross(ways[0], outs[0]));
    for (size_t j = 0; j < steps; j++) {
        const V3 t = ways[j], x_ = unit(flat_on(last, t)), y_ = cross(t, x_);
        // Along what its hairs are spread most, where they are more one way than the other.
        float xx = 0.f, yy = 0.f, xy = 0.f, n = 0.f;
        for (size_t i = AT(from, j); i < AT(from, j + 1); i++) {
            V3 d = sub(AT(there, i), AT(line, j));
            float x = dot(d, x_), y = dot(d, y_);
            xx += x * x;
            yy += y * y;
            xy += x * y;
            n += 1.f;
        }
        float turn = 0.5f * atan2f(2.f * xy, xx - yy), most_ = sqrtf(sq(xx - yy) + 4.f * xy * xy) / mostf(xx + yy, 1e-12f);
        // Else as the head has it: laid round it.
        V3 about = flat_on(cross(t, outs[j]), t);
        if (dot(about, x_) < 0.f) about = mul(about, -1.f);
        V3 want = add(mul(add(mul(x_, cosf(turn)), mul(y_, sinf(turn))), most_), mul(about, 0.45f * (1.f - most_)));
        want = n < 3.f || len(want) < 1e-3f ? x_ : unit(flat_on(want, t));
        if (dot(want, x_) < 0.f) want = mul(want, -1.f);
        last = side[j] = unit(add(mul(x_, 0.55f), mul(want, 0.45f)));
    }
    // One that turns over at each wave shows its edge there: it goes by the waves, not with them.
    for (int t = 0; t < (groom_waves(g) > 0.f ? 6 : 1); t++) for (size_t j = 1; j + 1 < steps; j++) side[j] = unit(flat_on(add(mul(side[j], 2.f), add(side[j - 1], side[j + 1])), ways[j]));
    const float least_ = (kind == OF_MASS ? 0.10f : 0.06f) * cm;
    SIZED(own, wide_, steps);
    for (size_t j = 0; j < steps; j++) {
        float s = 0.f, n = 0.f;
        for (size_t i = AT(from, j); i < AT(from, j + 1); i++) { s += sq(dot(sub(AT(there, i), AT(line, j)), side[j])); n += 1.f; }
        AT(wide_, j) = mostf(2.0f * sqrtf(s / mostf(n, 1.f)), least_);
    }
    for (int t = 0; t < 2; t++) for (size_t j = 1; j + 1 < steps; j++) AT(wide_, j) = 0.5f * AT(wide_, j) + 0.25f * (AT(wide_, j - 1) + AT(wide_, j + 1));
    // A few hairs that cross and part again would make beads on a string: they do that on the picture.
    if (kind == OF_LOOSE) { float s = -0.f; for (size_t j = 0; j < steps; j++) s += AT(wide_, j) * AT(wide_, j); s = sqrtf(s / (float)steps); FILL(wide_, s); }
    if (groom_baked(g)) for (size_t j = 0; j < steps; j++) AT(wide_, j) *= 1.2f;
    // On the edge of the scalp hair is thin and fine: there a strip begins as a few hairs together, with skin beside them, and is as wide as it gets
    // a little farther on. All as wide as they are from the first, they are the brim of a wig.
    float fine = -0.f;
    for (size_t i = 0; i < many; i++) fine += AT(g->roots, AT(few->which, in[i])).wide;
    fine = fine / (float)many;
    float edge = groom_scalp(st) && kind != OF_LOOSE ? 1.f - ease((fine - 0.62f) / 0.3f) : 0.f, first = 0.5f, far = 1.8f;
    // What fills up under the others is not there yet at all: through so few hairs one is to see the skin.
    if (kind == OF_UNDER) { edge = leastf(3.f * edge, 1.f); first = 0.03f; far = 2.4f; }
    if (edge > 0.f) {
        float gone = 0.f;
        for (size_t j = 0; j < steps; j++) {
            if (j > 0) gone += len(sub(AT(line, j), AT(line, j - 1)));
            AT(wide_, j) *= mix(1.f, mix(first, 1.f, ease(gone / (far * cm))), edge);
        }
    }
    for (size_t j = 0; j < steps; j++) { V3 n = cross(side[j], ways[j]); up[j] = dot(n, outs[j]) < 0.f ? mul(n, -1.f) : n; }
    if (g->varied) for (size_t j = 0; j < steps; j++) {
        AT(wide_, j) *= point_((float)j / (float)(steps - 1));
        // Lit as the skin under it is, or every lock is a tile of a roof.
        up[j] = unit(add(mul(up[j], 0.22f), mul(outs[0], 0.78f)));
    }
    for (size_t j = 0; j < steps; j++) round[j] = g->varied ? up[j] : unit(add(flat_on(outs[j], ways[j]), mul(up[j], 0.35f)));
    // The under layer lies closer to the head, as far as there is room.
    if (kind == OF_UNDER) for (size_t j = 0; j < steps; j++) {
        size_t i = least_of(place((double)(U(j) * (float)(a->p->n - 1))), a->p->n - 1);
        deeper[j] = mul(outs[j], -withinf(0.45f * AT(a->p->ground, by * a->p->n + i).c[3], 0.f, 0.6f * cm));
    }
    // Its hairs begin here and there, not all where their middle does: it reaches back to the first of them.
    size_t more = 0;
    V3 along = {{0.f, 0.f, 0.f}};
    float step = 0.f;
    if (st->comb.is != COMB_BROW && st->comb.is != COMB_LASH && !g->varied) {
        along = unit(flat_on(ways[0], outs[0]));
        SIZED(own, back, many);
        for (size_t i = 0; i < many; i++) AT(back, i) = dot(sub(AT(line, 0), HAIR(in[i])[0]), along);
        order_floats(back.p, many);
        step = groom_long(line.p, steps) / (float)(steps - 1);
        more = least_of(place((double)roundf(withinf(AT(back, many * 9 / 10), 0.f, 1.6f * cm) / mostf(step, 1e-6f))), steps / 3);
    }
    GroomLock l = groom_lock_new(a->m, steps + more);
    for (size_t j = 0; j < steps + more; j++) {
        size_t i = j < more ? 0 : j - more;
        l.line[j] = j < more ? sub(AT(line, 0), mul(along, step * (float)(more - j))) : AT(line, i);
        if (kind == OF_UNDER && j >= more) l.line[j] = add(l.line[j], deeper[i]);
        l.side[j] = side[i];
        l.up[j] = up[i];
        l.out[j] = round[i];
        l.wide[j] = AT(wide_, i);
    }
    if (more) l.lead = (float)more / (float)(steps + more - 1);
    size_t stripes = 0;
    V3 tone = {{0.f, 0.f, 0.f}};
    for (size_t i = 0; i < many; i++) { stripes += groom_tint(g, AT(few->which, in[i])).streak; if (g->tones.n) tone = add(tone, AT(g->tones, AT(few->which, in[i]))); }
    l.streak = stripes * 2 > many;
    if (g->tones.n) l.tone = mul(tone, 1.f / (float)many);
    l.end = end;
    l.of = kind;
    l.dense = (float)AT(a->count, k) * fine / lock_mean(&l);
    l.edge = edge;
    l.mid = mid;
    AT(a->out, k) = l;
}
static void lay_some(void *of, size_t from, size_t to) {
    for (size_t k = from; k < to; k++) {
        Mem own;
        mem_open(&own);
        lay_one(of, &own, k);
        mem_close(&own);
    }
}
GroomLocks groom_locks_laid(Mem *m, const Groom *g, const GroomPosed *p, const GroomStrands *few, Ids of, size_t many, GroomOf kind, unsigned threads) {
    Mem own;
    mem_open(&own);
    Laying a = {.m = m, .g = g, .p = p, .few = few, .kind = kind};
    // So many places along a strip are looked at before it is made of as few as will do.
    a.steps = least_of(28 + place((double)(14.f * spins(g) + 7.f * groom_waves(g))), few->n * 2);
    Ids to = {0};
    SIZED(&own, to, few->which.n);
    SIZED(&own, a.ends, few->which.n);
    for (size_t k = 0; k < few->which.n; k++) {
        const GroomRoot *r = &AT(g->roots, AT(few->which, k));
        AT(to, k) = groom_has(g, r, kind) ? AT(of, r->lock[1]) : UINT32_MAX;
        AT(a.ends, k) = groom_end(g, AT(few->which, k));
    }
    a.own = groom_heaps(&own, to, many);
    SIZED(&own, a.count, many);
    for (size_t i = 0; i < g->roots.n; i++) if (groom_has(g, &AT(g->roots, i), kind)) AT(a.count, AT(of, AT(g->roots, i).lock[1]))++;
    SIZED(&own, a.mid, many);
    FILL(a.mid, UINT32_MAX);
    for (size_t i = 0; i < of.n; i++) if (AT(of, i) != UINT32_MAX && AT(a.mid, AT(of, i)) == UINT32_MAX) AT(a.mid, AT(of, i)) = (uint32_t)i;
    SIZED(&own, a.out, many);
    share(many, 4, threads, lay_some, &a);
    GroomLocks out = {0};
    for (size_t k = 0; k < many; k++) if (AT(a.out, k).n) PUSH(m, out, AT(a.out, k));
    mem_close(&own);
    return out;
}
