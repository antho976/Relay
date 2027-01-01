// Strips as a game's artists lay them: from a dense layer on the skin over locks of a few tufts each to loose hairs and the short fine ones of
// an edge. The C of src/groom/tress.rs. Where a strip lies is told by the strands; what is on it is drawn for it, straight down the picture:
// whole tufts that end in points, or curls seen from the side, none of them cut off by the edge of their strip.
#include "groom/strip.h"
#include "base/sort.h"

// How fine a small lock's hairs are from which on it is no more of the edge of what grows, and at which it is all of it.
#define EDGE_NONE_ 0.93f
#define EDGE_ALL_ 0.70f
#define ROUND_ 1.2f                                             /* a curl seen from the side is as wide as its hairs go round, not as the middle of them does */
#define PATCH_ 0.42f                                            /* half as large as a patch of stubble is, the head's centimetres */

static GroomLaying laying(Mem *m, const Groom *g, bool coiled, bool winds, V2 wave) {
    GroomLaying l = {.g = g, .still = *g, .coiled = coiled, .winds = winds};
    RStyle *s = &l.still.style;
    s->wave = wave;
    if (!winds) s->curl.c[0] = 0.f;
    s->frizz = 0.f;
    // On a chin each strip is of hairs beside each other: drawn together to locks they would leave the skin between bare.
    if (!groom_scalp(&g->style)) s->clump = (V2){{0.f, 0.f}};
    l.still.roots = (GroomRoots){0};
    SIZED(m, l.still.roots, g->roots.n);
    Mem own;
    mem_open(&own);
    Ids to = {0};
    SIZED(&own, to, g->roots.n);
    for (size_t i = 0; i < g->roots.n; i++) {
        GroomRoot r = AT(g->roots, i);
        r.long_ = 1.f;
        r.loose = false;
        AT(l.still.roots, i) = r;
        AT(to, i) = r.lock[1];
    }
    const size_t locks = g->locks[1].n;
    l.own = groom_heaps(m, to, locks);
    SIZED(m, l.edge, locks);
    for (size_t k = 0; k < locks; k++) {
        size_t n = heap_n(&l.own, k);
        const uint32_t *in = heap_at(&l.own, k);
        float fine = -0.f;
        for (size_t i = 0; i < n; i++) fine += AT(g->roots, in[i]).wide;
        fine = fine / (float)most_of(n, 1);
        AT(l.edge, k) = 1.f - ease((fine - EDGE_ALL_) / (EDGE_NONE_ - EDGE_ALL_));
    }
    mem_close(&own);
    return l;
}
/// `coiled`: its curls on the picture; else the strips themselves go round with them.
GroomLaying groom_laying(Mem *m, const Groom *g, bool coiled) { return laying(m, g, coiled, !coiled && groom_turns(g) > 0.f, g->style.wave); }
/// What lies straight down under the curls and waves of a head, and is no more than hair between them.
GroomLaying groom_laying_under(Mem *m, const Groom *g) { return laying(m, g, false, false, (V2){{0.f, g->style.wave.c[1]}}); }

/// Out of the head, and below it out from its middle line.
static V3 way_out(const Groom *g, const GroomPosed *p, size_t by, float u, V3 at) {
    size_t i = least_of(place((double)(u * (float)(p->n - 1))), p->n - 1);
    V3 ground = v4_way(&AT(p->ground, by * p->n + i));
    if (!g->cap) return ground;
    V3 d = sub(at, g->cap->mid);
    d = unit(v3(d.c[0], d.c[1], mostf(d.c[2], -2.f * g->cm) * (d.c[2] > 0.f ? 1.f : 0.3f)));
    return unit(add(ground, d));
}
/// Half as wide as a strip is for one curl, beside what its hairs are apart.
static float coil_of(const GroomLaying *l) { return l->coiled ? 1.3f * ROUND_ * l->g->style.curl.c[0] * l->g->cm : 0.f; }
/// It hangs in the face by itself: a few hairs, not a lock of the mass.
static bool is_wisp(const Groom *g, const GroomRoot *r) { return groom_scalp(&g->style) && g->style.comb.is != COMB_ROWS && AT(g->side, r->by[0]) >= GROOM_WISP; }
static bool streaked(const Groom *g, uint32_t lock) { return groom_tinted(&g->look, g->seed, 0, lock).streak; }
static bool blunt_of(const Groom *g) { return g->style.cut < 50.f && g->style.layers < 0.2f; }

/// Where a collar or a chin pushed a line out it turns sharper than hair does: there, and only there, it is made rounder.
static void calm(V3 *line, size_t n, float cm) {
    for (int t = 0; t < 40; t++) {
        bool done = true;
        V3 was = line[0];
        for (size_t j = 1; j + 1 < n; j++) {
            V3 now = line[j], next = line[j + 1], a = sub(now, was), b = sub(next, now);
            float x = len(a), y = len(b);
            if (!(x + y < 1e-9f)) {
                float bent = len(sub(unit(b), unit(a))) / mostf(0.5f * (x + y), 0.4f * cm);
                if (bent * cm > 0.8f) { done = false; line[j] = lerp(now, lerp(was, next, 0.5f), 0.6f); }
            }
            was = now;
        }
        if (done) break;
    }
}
/// To and fro across a strip and out of it by `far`, once in every `turn` of its length.
static void sway_line(V3 *line, const GroomLock *l, float far, float turn, float begun) {
    float gone = 0.f;
    V3 was = line[0];
    for (size_t j = 1; j < l->n; j++) {
        V3 now = line[j];
        gone += len(sub(now, was));
        float a = TAU_ * (gone / turn + begun), much = far * ease(gone / turn);
        line[j] = add(now, add(mul(l->side[j], much * sinf(a)), mul(l->up[j], 0.7f * much * cosf(1.3f * a + 1.f))));
        was = now;
    }
}
/// So much of a line, from its beginning; how many places it has now.
static size_t cut_line(V3 *line, size_t n, float most_) {
    float gone = 0.f;
    for (size_t i = 1; i < n; i++) {
        float l = len(sub(line[i], line[i - 1]));
        if (gone + l >= most_) { line[i] = lerp(line[i - 1], line[i], (most_ - gone) / mostf(l, 1e-9f)); return i + 1; }
        gone += l;
    }
    return n;
}

/// With a way across at each place, laid round the head and rolled by so much about itself. Its widths are the caller's to say.
static GroomLock framed(Mem *m, const Groom *g, const GroomPosed *p, const V3 *line, size_t n, float end, uint32_t mid, size_t by, float roll, GroomOf of) {
    GroomLock l = groom_lock_new(m, n);
    l.end = end;
    l.mid = mid;
    l.of = of;
    copy(l.line, line, n * sizeof *line);
    Mem own;
    mem_open(&own);
    V3s room = {0};
    SIZED(&own, room, n * 3);
    V3 *ways = room.p, *outs = room.p + n, *side = room.p + 2 * n;
    for (size_t j = 0; j < n; j++) {
        ways[j] = way_of(line, j, n);
        outs[j] = way_out(g, p, by, end * (float)j / (float)(n - 1), line[j]);
    }
    V3 was = unit(cross(ways[0], outs[0]));
    if (len(was) < 0.5f) was = v3(1.f, 0.f, 0.f);
    for (size_t j = 0; j < n; j++) {
        V3 a = unit(flat_on(was, ways[j])), round = cross(ways[j], outs[j]);
        if (dot(round, a) < 0.f) round = mul(round, -1.f);
        V3 now = unit(flat_on(add(mul(a, 0.6f), mul(round, 0.4f)), ways[j]));
        side[j] = len(now) < 0.5f ? a : now;
        was = side[j];
    }
    for (int t = 0; t < 4; t++) for (size_t j = 1; j + 1 < n; j++) side[j] = unit(flat_on(add(mul(side[j], 2.f), add(side[j - 1], side[j + 1])), ways[j]));
    // Flat on the skin where it begins, whatever it does after.
    for (size_t j = 0; j < n; j++) {
        float a = roll * ease((float)j / (float)(n - 1) * 4.f);
        V3 u = cross(side[j], ways[j]);
        if (dot(u, outs[j]) < 0.f) u = mul(u, -1.f);
        l.side[j] = unit(add(mul(side[j], cosf(a)), mul(u, sinf(a))));
        l.up[j] = unit(sub(mul(u, cosf(a)), mul(side[j], sinf(a))));
        l.out[j] = unit(add(flat_on(outs[j], ways[j]), mul(l.up[j], 0.35f)));
    }
    mem_close(&own);
    return l;
}

// ---- loose hairs and those of an edge: each strip goes with one hair there is
typedef struct { Mem *m; const GroomLaying *l; const GroomPosed *p; GroomOf kind; const GroomStrands *s; Ids picked; GroomLocks out; } Fewing;
static void few_some(void *of, size_t from, size_t to) {
    const Fewing *a = of;
    const Groom *g = a->l->g;
    const float cm = g->cm;
    const GroomOf kind = a->kind;
    const bool edge = kind == OF_SHORT, brow = g->style.comb.is == COMB_BROW, scalp = groom_scalp(&g->style);
    Mem own;
    mem_open(&own);
    V3s line = {0}, other = {0};
    Floats sum = {0};
    for (size_t k = from; k < to; k++) {
        const uint32_t i = AT(a->picked, k);
        const GroomRoot *r = &AT(g->roots, i);
        size_t n = a->s->n;
        SIZED(&own, line, most_of(n, 14));
        SIZED(&own, other, most_of(n, 14));
        copy(line.p, SPAN(a->s->at, k * n, n), n * sizeof(V3));
        float whole_ = groom_long(line.p, n), all = whole_;
        if (edge || !scalp) {
            // Hair that has the skin or a collar in its way turns back there: a strip would be folded, and ends before it.
            size_t far = 0;
            float most_ = len(sub(line.p[0], line.p[0]));
            for (size_t j = 1; j < n; j++) { float d = len(sub(AT(line, j), line.p[0])); if (rank(d) >= rank(most_)) { most_ = d; far = j; } }
            if (far + 1 < n && far > 0) {
                groom_even(&own, &sum, line.p, far + 1, other.p, n);
                copy(line.p, other.p, n * sizeof(V3));
                whole_ = groom_long(line.p, n);
            }
        }
        float most_ = edge ? (brow ? whole_ : (2.0f + 2.2f * luck_of(g->seed, i, 120)) * cm) : whole_;
        float end = leastf(r->long_, 1.f) * leastf(most_ / mostf(all, 1e-9f), 1.f);
        if (most_ < whole_) {
            size_t left = cut_line(line.p, n, most_);
            groom_even(&own, &sum, line.p, left, other.p, 14);
            n = 14;
            copy(line.p, other.p, n * sizeof(V3));
        }
        float long_ = leastf(whole_, most_);
        if (long_ < 0.25f * cm) continue;
        // One that turns back on itself in the skin would be a hook on the forehead.
        if (edge && !brow && len(sub(AT(line, n - 1), line.p[0])) < 0.86f * long_) continue;
        groom_smooth(line.p, n, edge || !scalp ? 8 : 4);
        if (!a->l->winds) calm(line.p, n, cm);
        float roll = (edge || !scalp ? 0.25f : 1.1f) * chance(g->seed, i, 121), w = luck_of(g->seed, i, 122);
        float wide_ = (brow ? 0.09f + 0.05f * w : edge ? 0.3f + 0.17f * w : kind == OF_MASS && !scalp ? leastf((0.17f + 0.14f * w) * cm, 0.6f * long_) / cm : 0.22f + 0.30f * w) * cm * (a->l->coiled ? 0.2f : 1.f) + coil_of(a->l);
        GroomLock l = framed(a->m, g, a->p, line.p, n, end, r->lock[1], r->by[0], roll, kind);
        for (size_t j = 0; j < n; j++) l.wide[j] = wide_ * mix(1.f, 0.6f, ease((float)j / (float)(n - 1) * 1.4f - 0.4f));
        l.streak = streaked(g, r->lock[1]);
        AT(a->out, k) = l;
    }
    mem_close(&own);
}
static bool few_wants(const GroomLaying *l, const GroomRoot *r, GroomOf kind) {
    const Groom *g = l->g;
    const float e = AT(l->edge, r->lock[1]);
    const bool scalp = groom_scalp(&g->style);
    if (kind == OF_LOOSE && is_wisp(g, r)) return true;
    if (g->style.comb.is == COMB_BROW) return true;
    if (kind == OF_MASS && !scalp) return !r->loose && r->wide * luck_of(g->seed, r->lock[1], 97) > 0.55f * e;
    if (kind == OF_MASS) return !r->loose && e < 0.5f && !is_wisp(g, r);
    if (kind == OF_SHORT) return e > 0.25f;
    return r->loose && e < 0.5f && g->roots.n > 100 && r->long_ * g->style.long_ > leastf(0.3f * g->style.long_, 4.f);
}
/// Those of `all` that were made: the others have no places.
static GroomLocks made_of(Mem *m, GroomLocks all) {
    GroomLocks out = {0};
    for (size_t i = 0; i < all.n; i++) if (AT(all, i).n) PUSH(m, out, AT(all, i));
    return out;
}
GroomLocks groom_few(Mem *m, const GroomLaying *on, const GroomPosed *p, size_t many, GroomOf kind, unsigned threads) {
    const Groom *g = on->g;
    Mem own;
    mem_open(&own);
    // Every so many of what is so, `many` at the utmost.
    Ids all = {0};
    for (uint32_t i = 0; i < g->roots.n; i++) if (few_wants(on, &AT(g->roots, i), kind)) PUSH(&own, all, i);
    Fewing a = {.m = m, .l = on, .p = p, .kind = kind};
    many = least_of(many, all.n);
    // As loose and as long as they are, but for their curl: that is on their picture.
    Groom few = on->still;
    few.roots = (GroomRoots){0};
    Ids each = {0};
    for (size_t k = 0; k < many; k++) {
        uint32_t i = AT(all, k * all.n / many);
        PUSH(&own, a.picked, i);
        PUSH(&own, few.roots, AT(g->roots, i));
        PUSH(&own, each, (uint32_t)k);
    }
    GroomLocks out = {0};
    if (many) {
        GroomStrands s = groom_some(&own, &few, p, each, threads);
        a.s = &s;
        SIZED(&own, a.out, many);
        share(many, 16, threads, few_some, &a);
        out = made_of(m, a.out);
    }
    mem_close(&own);
    return out;
}

// ---- strips of the mass, or of what is under it
/// A strip that goes round with its curl: across it lies the band the curl is wound of, and its face is away from the middle of the curl.
/// `there`: its hairs at each place, `many` of them; `behind`: how far round each of its hairs is.
static void wound(Mem *m, const Groom *g, GroomLock *l, const V3 *there, const float *behind, size_t many) {
    const size_t n = l->n, turn = most_of(place((double)roundf((float)(n - 1) / mostf(groom_turns(g), 0.5f) * (1.f - g->style.curls) / 2.f)), 1);
    Mem own;
    mem_open(&own);
    V3s room = {0};
    SIZED(&own, room, n * 3);
    V3 *ways = room.p, *mid = room.p + n, *side = room.p + 2 * n;
    float mean = -0.f;
    for (size_t i = 0; i < many; i++) mean += behind[i];
    mean = mean / (float)many;
    for (size_t j = 0; j < n; j++) ways[j] = way_of(l->line, j, n);
    for (size_t j = 0; j < n; j++) {
        size_t r = least_of(least_of(turn, j), n - 1 - j);
        V3 sum = {{0.f, 0.f, 0.f}}, all = sum, across = sum;
        for (size_t i = j - r; i <= j + r; i++) sum = add(sum, l->line[i]);
        mid[j] = mul(sum, 1.f / (float)(2 * r + 1));
        const V3 *here = there + j * many;
        for (size_t i = 0; i < many; i++) all = add(all, here[i]);
        V3 middle = mul(all, 1.f / (float)many);
        for (size_t i = 0; i < many; i++) across = add(across, mul(sub(here[i], middle), behind[i] - mean));
        V3 d = flat_on(across, ways[j]);
        // Away from its middle, and beside that along it.
        V3 out = flat_on(sub(l->line[j], mid[j]), ways[j]);
        float far = ease(len(out) / mostf(0.5f * g->style.curl.c[0] * g->cm, 1e-6f));
        V3 want = len(out) < 1e-6f ? l->side[j] : cross(ways[j], unit(out));
        if (dot(want, d) < 0.f) want = mul(want, -1.f);
        V3 was = j ? side[j - 1] : l->side[0], mine = dot(l->side[j], want) < 0.f ? mul(l->side[j], -1.f) : l->side[j];
        V3 s = unit(flat_on(add(mul(mine, 1.f - far), mul(want, far)), ways[j]));
        side[j] = len(s) < 0.5f ? was : dot(s, was) < 0.f ? mul(s, -1.f) : s;
    }
    for (int t = 0; t < 2; t++) for (size_t j = 1; j + 1 < n; j++) side[j] = unit(flat_on(add(mul(side[j], 2.f), add(side[j - 1], side[j + 1])), ways[j]));
    for (size_t j = 0; j < n; j++) {
        V3 u = cross(side[j], ways[j]), to = add(mul(l->out[j], 0.15f * g->cm), sub(l->line[j], mid[j]));
        l->side[j] = side[j];
        l->up[j] = dot(u, to) < 0.f ? mul(u, -1.f) : u;
        l->out[j] = unit(add(mul(l->out[j], 0.6f), l->up[j]));
    }
    mem_close(&own);
    (void)m;
}
LIST(Ids, IdsList_);
typedef struct { Mem *m; const GroomLaying *l; const GroomPosed *p; GroomOf kind; const GroomStrands *hairs; IdsList_ locks; Flags bands; Ids from, which; size_t steps; GroomLocks out; } Manying;
typedef struct { float far; V3 at; } BackAt;
LIST(BackAt, BackAts);
static void many_one(const Manying *a, Mem *own, size_t k) {
    const GroomLaying *on = a->l;
    const Groom *g = on->g;
    const GroomPosed *p = a->p;
    const float cm = g->cm;
    const size_t steps = a->steps, n = a->hairs->n, first_ = AT(a->from, k), many = AT(a->from, k + 1) - first_;
    if (many < 2) return;
    const uint32_t *which = SPAN(a->which, first_, many);
    const Ids small = AT(a->locks, k);
    const bool curls = on->winds, scalp = groom_scalp(&g->style), under = a->kind == OF_UNDER;
    Floats ends = {0}, sum = {0}, behind = {0}, sorted = {0};
    V3s there = {0}, line = {0}, other = {0};
    SIZED(own, ends, many);
    for (size_t i = 0; i < many; i++) AT(ends, i) = groom_end(g, which[i]);
    order_floats(ends.p, many);
    const float end = AT(ends, many * 17 / 20);
    SIZED(own, there, steps * many);
    SIZED(own, line, steps + 1);
    SIZED(own, other, steps + 1);
    for (size_t j = 0; j < steps; j++) {
        float x = end * (float)j / (float)(steps - 1) * (float)(n - 1);
        V3 all = {{0.f, 0.f, 0.f}};
        for (size_t i = 0; i < many; i++) { V3 q = line_curve(SPAN(a->hairs->at, (first_ + i) * n, n), n, 1.f, x / (float)(n - 1)); AT(there, j * many + i) = q; all = add(all, q); }
        AT(line, j) = mul(all, 1.f / (float)many);
    }
    float edge = -0.f;
    for (size_t i = 0; i < small.n; i++) edge += AT(on->edge, AT(small, i));
    edge = edge / (float)small.n;
    if (!curls) { groom_smooth(line.p, steps, 2); calm(line.p, steps, cm); }
    const uint32_t mid = AT(small, 0);
    const size_t by = AT(g->locks[1], mid).by[0];
    const V3 outs = way_out(g, p, by, 0.f, line.p[0]);
    // It begins at the first of its hairs, not at the middle of their roots; but on the edge of what grows short fine ones are before it.
    const V3 along = unit(flat_on(sub(AT(line, least_of(2, steps - 1)), line.p[0]), outs));
    BackAts back = {0};
    for (size_t i = 0; i < many; i++) {
        BackAt b = {dot(sub(AT(there, i), line.p[0]), along), AT(there, i)};
        PUSH(own, back, b);
        size_t j = i;
        for (; j && rank(AT(back, j - 1).far) > rank(b.far); j--) AT(back, j) = AT(back, j - 1);
        AT(back, j) = b;
    }
    const BackAt first = AT(back, place((double)((float)(many - 1) * mix(0.08f, 0.5f, leastf(1.6f * edge, 1.f)))));
    // And some reach a little farther than others: two sides of a parting that each end at a line are two boards.
    const float far = withinf(first.far, -1.8f * cm, 0.f) - 0.28f * cm * luck_of(g->seed, mid, 126) * (1.f - leastf(2.f * edge, 1.f)) * (scalp ? 1.f : 0.f);
    if (far < -0.1f * cm) {
        // On the skin where a hair of it grows, but in its own middle.
        V3 to = add(line.p[0], mul(along, far));
        to = add(to, mul(outs, dot(sub(first.at, to), outs)));
        other.p[0] = to;
        copy(other.p + 1, line.p, steps * sizeof(V3));
        groom_even(own, &sum, other.p, steps + 1, line.p, steps);
        groom_smooth(line.p, steps, 2);
    }
    // Its roots are in the skin.
    line.p[0] = sub(line.p[0], mul(outs, 0.06f * cm));
    const float roll = (under ? 0.1f : 0.32f) * chance(g->seed, mid, 121) * (on->coiled ? 4.f : 0.6f);
    GroomLock l = framed(a->m, g, p, line.p, steps, end, mid, by, roll, a->kind);
    if (curls) {
        SIZED(own, behind, many);
        for (size_t i = 0; i < many; i++) AT(behind, i) = groom_behind(g, AT(g->roots, which[i]).lock[1]);
        wound(a->m, g, &l, there.p, behind.p, many);
    }
    float *wide_ = l.wide;
    for (size_t j = 0; j < steps; j++) {
        const V3 *here = SPAN(there, j * many, many);
        V3 mean = {{0.f, 0.f, 0.f}};
        for (size_t i = 0; i < many; i++) mean = add(mean, mul(here[i], 1.f / (float)many));
        float all = -0.f;
        for (size_t i = 0; i < many; i++) all += sq(dot(sub(here[i], mean), l.side[j]));
        wide_[j] = sqrtf(all / (float)many) * 2.3f;
    }
    for (int t = 0; t < 6; t++) for (size_t j = 1; j + 1 < steps; j++) wide_[j] = 0.5f * wide_[j] + 0.25f * (wide_[j - 1] + wide_[j + 1]);
    SIZED(own, sorted, steps);
    copy(sorted.p, wide_, steps * sizeof(float));
    order_floats(sorted.p, steps);
    const float usual = withinf(AT(sorted, steps / 2), 0.12f * cm, (under ? 0.9f : on->coiled ? 1.2f : mix(0.30f, 0.74f, powf(luck_of(g->seed, mid, 123), 1.6f))) * cm);
    const bool blunt = blunt_of(g);
    const float coil = coil_of(on), whole_ = lock_long(&l);
    for (size_t j = 0; j < steps; j++) {
        float v = (float)j / (float)(steps - 1), w = wide_[j];
        w = (coil > 0.f ? 0.5f * leastf(w, usual) : withinf(w, 0.6f * usual, 1.5f * usual)) * (curls ? 0.75f : 1.f) * (blunt ? 1.f : mix(1.f, on->coiled ? 1.f : 0.72f, ease((v - 0.55f) / 0.45f))) + coil;
        // Through the few hairs on the edge one is to see the skin.
        wide_[j] = w * mix(1.f, mix(0.55f, 1.f, ease(v * whole_ / (2.f * cm))), edge);
    }
    if (AT(a->bands, k)) {
        // As wide as leaves some room between one turn and the next.
        const float mine = mix(0.78f, 1.12f, luck_of(g->seed, mid, 124));
        Floats bulge = {0};
        SIZED(a->m, bulge, steps);
        for (size_t j = 0; j < steps; j++) {
            float u = (float)j / (float)(steps - 1), c = ease((end * u - g->style.curls + 0.10f) / 0.22f);
            wide_[j] = mix(leastf(wide_[j], 0.5f * cm), 0.31f * g->style.curl.c[1] * cm * mine * mix(1.f, 0.45f, ease((u - 0.82f) / 0.18f)), c);
            AT(bulge, j) = 0.42f * c;
        }
        l.bulge = bulge.p;
    } else if (curls) for (size_t j = 0; j < steps; j++) wide_[j] *= mix(1.f, 0.5f, ease((end * (float)j / (float)(steps - 1) - g->style.curls + 0.10f) / 0.22f));
    // Curls that are on its picture hang no straighter than those that are not.
    if (on->coiled && a->kind == OF_MASS) sway_line(l.line, &l, 0.55f * g->style.curl.c[0] * cm, 2.6f * g->style.curl.c[1] * cm, luck_of(g->seed, mid, 125));
    if (under) {
        // As deep as there is room, and never in steps: a collar under it would fold it to and fro.
        Floats deep = {0};
        SIZED(own, deep, steps);
        for (size_t j = 0; j < steps; j++) {
            size_t i = least_of(place((double)(end * (float)j / (float)(steps - 1) * (float)(p->n - 1))), p->n - 1);
            AT(deep, j) = withinf(0.45f * AT(p->ground, by * p->n + i).c[3], 0.f, 0.6f * cm) * ease((float)j / 4.f);
        }
        for (int t = 0; t < 12; t++) for (size_t j = 1; j + 1 < steps; j++) AT(deep, j) = leastf(AT(deep, j), 0.5f * AT(deep, j) + 0.25f * (AT(deep, j - 1) + AT(deep, j + 1)));
        for (size_t j = 0; j < steps; j++) l.line[j] = sub(l.line[j], mul(l.out[j], AT(deep, j)));
    }
    size_t stripes = 0;
    for (size_t i = 0; i < small.n; i++) stripes += streaked(g, AT(small, i));
    l.edge = edge;
    l.streak = stripes * 2 > small.n;
    AT(a->out, k) = l;
}
static void many_some(void *of, size_t from, size_t to) {
    for (size_t k = from; k < to; k++) {
        Mem own;
        mem_open(&own);
        many_one(of, &own, k);
        mem_close(&own);
    }
}
/// `of` says which small locks go on which.
GroomLocks groom_many(Mem *m, const GroomLaying *on, const GroomPosed *p, Ids of, size_t many, GroomOf kind, unsigned threads) {
    const Groom *g = on->g;
    enum { EACH = 40 };
    Mem own;
    mem_open(&own);
    Manying a = {.m = m, .l = on, .p = p, .kind = kind};
    SIZED(&own, a.locks, many);
    SIZED(&own, a.bands, many);
    for (size_t i = 0; i < of.n; i++) {
        uint32_t k = AT(of, i);
        if (k != UINT32_MAX && AT(on->edge, i) < (kind == OF_UNDER ? 0.25f : 0.5f) && !is_wisp(g, &AT(g->locks[1], i)) && heap_n(&on->own, i)) PUSH(&own, AT(a.locks, k), (uint32_t)i);
    }
    // Of each curl that is wound the first is the band itself, of all its hairs; the others are what comes loose of it.
    if (on->winds && g->style.curls > 0.f && kind == OF_MASS) {
        Ids first = {0};
        IdsList_ all = {0};
        SIZED(&own, first, g->locks[0].n);
        SIZED(&own, all, g->locks[0].n);
        FILL(first, UINT32_MAX);
        for (size_t k = 0; k < many; k++) {
            const Ids l = AT(a.locks, k);
            if (l.n) { uint32_t *f = &AT(first, AT(g->locks[1], AT(l, 0)).lock[0]); if (*f == UINT32_MAX) *f = (uint32_t)k; }
            for (size_t i = 0; i < l.n; i++) PUSH(&own, AT(all, AT(g->locks[1], AT(l, i)).lock[0]), AT(l, i));
        }
        for (size_t l = 0; l < first.n; l++) if (AT(first, l) != UINT32_MAX) { AT(a.bands, AT(first, l)) = 1; AT(a.locks, AT(first, l)) = AT(all, l); }
    }
    PUSH(&own, a.from, 0);
    Ids all = {0};
    for (size_t k = 0; k < many; k++) {
        const Ids l = AT(a.locks, k);
        all.n = 0;
        for (size_t i = 0; i < l.n; i++) { size_t n = heap_n(&on->own, AT(l, i)); const uint32_t *in = heap_at(&on->own, AT(l, i)); for (size_t j = 0; j < n; j++) PUSH(&own, all, in[j]); }
        size_t some = least_of(EACH, all.n);
        for (size_t j = 0; j < some; j++) PUSH(&own, a.which, AT(all, j * all.n / some));
        PUSH(&own, a.from, (uint32_t)a.which.n);
    }
    GroomStrands hairs = groom_some(&own, &on->still, p, a.which, threads);
    a.hairs = &hairs;
    a.steps = least_of(24 + place((double)(8.f * groom_waves(g) + (on->winds ? 14.f * groom_turns(g) : 0.f))), hairs.n * 2);
    SIZED(&own, a.out, many);
    share(many, 4, threads, many_some, &a);
    GroomLocks out = made_of(m, a.out);
    mem_close(&own);
    return out;
}

// ---- pictures for one kind of strip
/// How far out it is, from where to where, half its width, how much of it is there.
typedef struct { V2 a, b; float half, there; GroomInk ink; } Bit;
LIST(Bit, Bits);
typedef struct { Mem *m; const GroomLaying *l; const GroomDrawn *d; uint32_t seed; float w, h, half, there; Bits bits; Keyeds order; } Painting;
/// One hair: where it goes, x from -1 to 1, how far out from 0 to 1 and which way it leans, by the share of the picture's length.
typedef V3 (*HairAt)(const void *of, float v);
static void paint_hair(Painting *a, uint32_t i, uint32_t lock, float from, float to, size_t steps, HairAt at, const void *of, float fade) {
    const Groom *g = a->l->g;
    const RStyle *s = &g->style;
    const GroomDrawn *d = a->d;
    const bool coiled = a->l->coiled;
    const uint32_t seed = a->seed;
    GroomTint tint = groom_tinted(&g->look, seed, i, seed + lock);
    tint.streak = d->streak ? luck_of(seed, lock, 96) < 0.65f : g->look.streak.is && luck_of(seed, lock, 96) < 0.5f * g->look.streak.v.b;
    const float id = withinf(0.5f + 0.8f * (luck_of(seed, lock, 93) - 0.5f) + 0.6f * (luck_of(seed, i, 93) - 0.5f), 0.f, 1.f);
    const float mine = mix(coiled ? 0.72f : 0.5f, 1.f, luck_of(seed, i, 95)), rough = groom_rough(g);
    bool has = false;
    V2 was = {{0.f, 0.f}};
    for (size_t j = 0; j <= steps; j++) {
        float u = (float)j / (float)steps, v = mix(from, to, u);
        V3 q = at(of, v);
        V2 now = {{(0.5f + 0.47f * q.c[0]) * a->w, v * a->h}};
        if (has) {
            V3 glow, color = groom_look_at(&g->look, &tint, v, &glow);
            float light = mix(coiled ? 0.42f : 0.28f, 1.f, q.c[1]) * mix(0.6f, 1.f, ease(v * d->long_ / (3.5f * g->cm))) * mine * (d->of == OF_UNDER ? 0.6f : 1.f);
            if (d->of == OF_LOOSE || d->of == OF_SHORT) light = mix(light, 1.f, 0.5f);
            float thin = s->comb.is == COMB_BROW ? 1.f - 0.8f * ease((u - 0.3f) / 0.7f) : 1.f - 0.55f * ease((u - 0.65f) / 0.35f);
            GroomInk ink = {mul(color, mix(1.f, light, coiled ? 0.7f : groom_scalp(s) ? 0.6f : 0.4f)), glow, light, id, rough, q.c[2], 0.f};
            PUSH(a->m, a->order, (Keyed){key_of(q.c[1]), (uint32_t)a->bits.n});
            PUSH(a->m, a->bits, (Bit){was, now, a->half * thin, a->there * fade * mix(1.f, 0.75f, ease((u - 0.8f) / 0.2f)), ink});
        }
        has = fabsf(q.c[0]) < 1.04f;
        was = now;
    }
}
typedef struct { const RStyle *s; float per, end, hand, turns, begun, behind, slip, r, l8, mid, off, wide, front; } Curl;
static V3 curl_at(const void *of, float v) {
    const Curl *c = of;
    float grown = ease(v * c->per / 1.2f) * mix(1.f, 0.75f, ease((v / c->end - 0.8f) / 0.2f));
    float a = c->hand * TAU_ * (v * c->turns + 0.12f * sinf(v * 9.f + c->begun * 6.f) + c->begun) + c->behind + c->slip * TAU_ * v;
    float sway = 0.35f * c->r * sinf((v * c->per / (3.4f * c->s->curl.c[1]) + c->l8) * TAU_), z = cosf(a);
    return v3(c->mid + sway + c->off + c->wide * grown * sinf(a), withinf(0.35f * c->front + 0.65f * ease(0.5f + 0.55f * z), 0.f, 1.f), 0.6f * (c->mid + 0.8f * sinf(a)));
}
/// Curls side by side and one behind the other, each a band of hairs wound up.
static void paint_curls(Painting *a, float per) {
    const Groom *g = a->l->g;
    const RStyle *s = &g->style;
    const GroomDrawn *d = a->d;
    const uint32_t seed = a->seed;
    const float r = ROUND_ * s->curl.c[0] * g->cm / d->wide, room = mostf(1.f - 1.08f * r, 0.f);
    const uint32_t many = to_u32(d->of == OF_MASS ? withinf(floorf(0.95f / r), 1.f, 9.f) : d->of == OF_UNDER ? withinf(roundf(1.8f / r), 2.f, 14.f) : 1.f);
    uint32_t i = 0;
    for (uint32_t c = 0; c < many; c++) {
#define OWN(k) luck_of(seed, c, k)
        const float own = 1.f + 0.5f * chance(seed, c, 1) * mostf(s->untidy, 0.3f);
        Curl q = {.s = s, .per = per, .r = r, .turns = per / mostf(s->curl.c[1] * own, 0.2f), .hand = OWN(2) < 0.5f ? -1.f : 1.f, .begun = OWN(5), .l8 = OWN(8)};
        q.mid = (((float)c + 0.5f + 0.7f * (OWN(3) - 0.5f)) / (float)many * 2.f - 1.f) * room;
        q.front = many == 1 ? 1.f : (float)((c * 7 + 3) % many) / (float)(many - 1);
        q.end = blunt_of(g) ? 1.f : 1.f - 0.26f * powf(OWN(6), 1.3f);
        const float round = r * sqrtf(own) * (0.88f + 0.24f * OWN(7));
        const int hairs = d->of == OF_MASS ? 64 : d->of == OF_UNDER ? 44 : d->of == OF_LOOSE ? 20 : 9;
#define F(k) luck_of(seed, i, k)
        for (int t = 0; t < hairs; t++) {
            i++;
            const bool astray = F(20) < 0.10f;
            q.behind = TAU_ * s->band * (chance(seed, i, 21) * 0.55f);
            q.wide = round * (0.86f + 0.26f * F(22)) * (astray ? 0.6f + 0.8f * F(23) : 1.f);
            q.off = 0.10f * r * chance(seed, i, 24);
            const float to = q.end * (1.f - 0.30f * sq(F(25))) * (astray ? 0.6f + 0.4f * F(26) : 1.f), from = 0.35f / per * F(27);
            q.slip = astray ? 1.5f * (F(28) - 0.5f) : 0.25f * (F(28) - 0.5f);
            paint_hair(a, i, c, from, leastf(to, 1.f), between(place((double)(q.turns * 13.f)), 12, 420), curl_at, &q, astray ? 0.7f : 1.f);
        }
#undef OWN
    }
}
typedef struct { float mid, half, end, deep, ways[6]; } Tuft;
typedef struct { const Tuft *t; GroomOf of; float clump, bend[4], sides[4], off, deep; bool blunt, scalp, astray, winds; } Tufted;
static V3 tuft_at(const void *of, float v) {
    const Tufted *a = of;
    const Tuft *t = a->t;
#define WAVES(x) sinf((x) * TAU_)
    float g = leastf(v / t->end, 1.f);
    // Loose in its tuft where it grows, drawn together to its end.
    float near = a->of == OF_SHORT ? mix(0.75f, 1.15f, v) : a->blunt ? mix(1.25f, 0.95f, ease(v * 2.f))
        : mix(1.25f, mix(0.75f, 0.45f, a->clump), ease(v * 2.5f)) * mix(1.f, a->scalp ? 0.16f : 0.6f, powf(ease((g - 0.55f) / 0.45f), 1.2f));
    float sway = 0.09f * WAVES(v * (1.f + 1.5f * t->ways[0]) + t->ways[1]) + 0.05f * WAVES(v * (3.f + 3.f * t->ways[2]) + t->ways[3]);
    if (a->of == OF_SHORT) sway = 0.3f * sway;
    float own = 0.030f * WAVES(v * (2.f + 4.f * a->bend[0]) + a->bend[1]) * ease(v * 4.f)
        + (a->astray ? 0.45f * (a->bend[2] - 0.5f) * ease(v * 1.3f) + 0.12f * WAVES(v * (1.f + 2.f * a->bend[3]) + a->bend[0]) : 0.f);
    float x = t->mid * mix(1.f, 0.8f, ease((v - 0.4f) / 0.6f)) + (sway + own) * ease(v * 3.f) + t->half * near * a->off;
    // Its two sides go in and out, and some hairs go by themselves beside it: straight ones are those of a ribbon.
    if (a->of == OF_MASS && a->scalp) {
        int k = x < 0.f ? 0 : 2;
        float edge = 0.80f + 0.11f * WAVES(v * (2.1f + 1.7f * a->sides[k]) + a->sides[k + 1]) + 0.07f * WAVES(v * (5.3f + 2.f * a->sides[k + 1]) + a->sides[k]);
        x = x * (a->astray ? 1.1f : edge);
    }
    // Never cut off by the side of its strip.
    if (fabsf(x) > 0.86f) x = signf(x) * (0.86f + 0.13f * (1.f - expf(-(fabsf(x) - 0.86f) / 0.13f)));
    // A band that is wound is round across: its middle is lit, and its sides go back from the light.
    float deep = a->winds && a->of == OF_MASS ? leastf(a->deep * mix(1.15f, 0.25f, ease(fabsf(x) * 1.15f)), 1.f) : a->deep;
    return v3(x, deep, 0.45f * x + 0.4f * a->off);
}
/// Tufts, wider and narrower, one before the other, each to a point of its own.
static void paint_tufts(Painting *a, uint32_t n, float per, float full) {
    const Groom *g = a->l->g;
    const RStyle *s = &g->style;
    const GroomDrawn *d = a->d;
    const uint32_t seed = a->seed;
    const bool blunt = blunt_of(g), scalp = groom_scalp(s), brow = s->comb.is == COMB_BROW;
    const GroomOf of = d->of;
    const uint32_t tufts = of == OF_MASS ? (scalp ? 6 + to_u32(luck_of(seed, 0, 1) * 3.f) : 4) : of == OF_UNDER ? 7 : of == OF_LOOSE ? 2 : 1;
    const float cover = of == OF_MASS ? (scalp ? 1.15f : 0.75f) : of == OF_UNDER ? 2.6f : of == OF_LOOSE ? 0.16f : 0.f;
    // A hair of a brow goes over most of its strip, which lies as one of them does, and thins on its way.
    const uint32_t hairs = brow ? to_u32(mostf(full * withinf(a->l->cover, 0.f, 1.f) / 0.72f + luck_of(seed, 0, 1), 1.f)) : of == OF_SHORT ? 5 + n % 5 : to_u32(2.f * full * cover * (scalp ? 1.f : 0.85f));
    Tuft all[9];
    float sums[9], sum = 0.f;
    Tufted q = {.of = of, .clump = 0.5f * (s->clump.c[0] + s->clump.c[1]), .blunt = blunt, .scalp = scalp, .winds = a->l->winds};
    for (uint32_t t = 0; t < tufts; t++) {
#define OWN(k) luck_of(seed, t, k)
        Tuft *o = &SPOT(all, t);
        o->half = of == OF_SHORT ? 0.75f : (0.75f + 0.9f * OWN(3)) / (float)tufts * (of == OF_LOOSE ? 2.2f : 1.7f);
        o->mid = (((float)t + 0.5f + 0.6f * (OWN(4) - 0.5f)) / (float)tufts * 2.f - 1.f) * mostf(1.f - 1.25f * o->half, 0.12f);
        float outer = fabsf(o->mid);
        o->end = blunt ? 1.f - 0.02f * OWN(5) : t == tufts / 2 ? 1.f : 1.f - (0.10f + 0.22f * outer) * OWN(5) - 0.10f * outer - 0.35f * s->spike * OWN(6) * outer;
        o->deep = (float)((t * 5 + 2) % tufts) / (float)(tufts > 2 ? tufts - 1 : 1);
        for (uint32_t k = 0; k < 6; k++) o->ways[k] = OWN(10 + k);
        sum += o->half;
        SPOT(sums, t) = sum;
#undef OWN
    }
    for (uint32_t k = 0; k < 4; k++) q.sides[k] = luck_of(seed, 77, k);
    for (uint32_t i = 0; i < hairs; i++) {
        uint32_t t = 0;
        while (t < tufts && SPOT(sums, t) < F(20) * sum) t++;
        t = t < tufts ? t : tufts - 1;
        const Tuft *tuft = q.t = &SPOT(all, t);
        q.astray = F(21) < (of == OF_LOOSE ? 0.3f : 0.05f + 0.4f * s->fly);
        const float off = q.off = withinf(of == OF_SHORT ? 2.2f * F(22) - 1.1f : chance(seed, i, 22) * 0.95f, -1.2f, 1.2f);
        const float to = (blunt ? tuft->end - 0.025f * sq(F(23)) : tuft->end * (1.f - (brow ? 0.35f : of == OF_SHORT ? 0.7f : scalp ? 0.24f + 0.2f * s->layers : 0.45f) * powf(F(23), 1.8f))) * (q.astray ? 0.55f + 0.45f * F(24) : 1.f);
        float begin = (of == OF_SHORT ? 0.55f : of == OF_LOOSE ? 0.3f : of == OF_UNDER ? 0.4f : 0.9f) * powf(F(25), 1.4f) / per;
        // What grows on a chin has no parting to start from: its hairs begin all along.
        begin = brow ? 0.12f * F(25) : of == OF_SHORT ? 0.6f * F(25) : scalp ? leastf(begin + 0.35f * sq(tuft->mid + 0.6f * tuft->half * off) / per, 0.45f) : 0.6f * F(25);
        for (uint32_t k = 0; k < 4; k++) q.bend[k] = F(26 + k);
        const float round = sqrtf(1.f - sq(off / 1.2f));
        q.deep = withinf(0.55f * tuft->deep + 0.45f * round * sqrtf(F(30)), 0.f, 1.f);
        paint_hair(a, i, t, begin, withinf(to, begin + 0.05f, 1.f), 36, tuft_at, &q, q.astray ? 0.8f : 1.f);
    }
}
static GroomSheet painted(Mem *m, const GroomLaying *on, const GroomDrawn *d, uint32_t n, size_t wide_, size_t high) {
    const Groom *g = on->g;
    const RStyle *s = &g->style;
    GroomSheet out = groom_sheet_new(m, wide_, high);
    Mem own;
    mem_open(&own);
    const float w = (float)wide_, h = (float)high;
    out.long_ = d->long_ / h / (2.f * d->wide / (0.94f * w));
    // One hair is finer than a pixel: as wide as it can show, and there as much as it covers.
    const float real = 0.95f * s->wide * 1e-6f / d->wide * 0.47f * w * (d->of == OF_SHORT ? 0.8f : 1.f);
    Painting a = {.m = &own, .l = on, .d = d, .seed = g->seed * 31 + (n * 977 + 13), .w = w, .h = h, .half = mostf(real, 0.55f)};
    a.there = withinf(real / 0.55f, s->comb.is == COMB_BROW ? 0.8f : groom_scalp(s) ? 0.3f : 0.7f, 1.f);
    const float across = 1.f / mostf(real, 0.35f * a.half);      // hairs side by side over half the picture's width, in pixels
    const float per = d->long_ / g->cm;
    if (on->coiled) paint_curls(&a, per);
    else paint_tufts(&a, n, per, 0.47f * w * across);
    Keyeds spare = {0};
    sort_keyed(&own, &a.order, &spare, 1);
    for (size_t i = 0; i < a.order.n; i++) { const Bit *b = &AT(a.bits, AT(a.order, i).v); groom_sheet_line(&out, b->a, b->b, b->half, b->there, &b->ink); }
    groom_sheet_fill(&out);
    mem_close(&own);
    return out;
}
typedef struct { Mem *m; const GroomLaying *l; GroomDrawns asked; Ids number; size_t wide, high; GroomSheets out; } Picturing;
static void paint_some(void *of, size_t from, size_t to) {
    const Picturing *a = of;
    for (size_t i = from; i < to; i++) AT(a->out, i) = painted(a->m, a->l, &AT(a->asked, i), AT(a->number, i), a->wide, a->high);
}
/// Of the widths and lengths they have, `many` of them, and of each some of its streaks where it has any.
void groom_pictures(Mem *m, const GroomLaying *on, GroomLocks locks, GroomOf kind, size_t many, size_t wide_, size_t high, unsigned threads, GroomDrawns *drawn, GroomSheets *sheets) {
    Mem own;
    mem_open(&own);
    Picturing a = {.m = m, .l = on, .wide = wide_, .high = high};
    for (uint32_t streak = 0; streak < 2; streak++) {
        Floats w = {0}, l = {0};
        for (size_t i = 0; i < locks.n; i++) { const GroomLock *k = &AT(locks, i); if (k->of == kind && k->streak == (streak > 0)) { PUSH(&own, w, lock_mean(k)); PUSH(&own, l, lock_long(k)); } }
        if (!w.n) continue;
        size_t some = least_of(w.n * 6 < locks.n ? (many + 2) / 3 : many, w.n);
        Keyeds order = {0}, spare = {0};
        Floats *both[2] = {&w, &l};
        for (int t = 0; t < 2; t++) {
            order.n = 0;
            for (size_t i = 0; i < w.n; i++) PUSH(&own, order, (Keyed){key_of(AT(*both[t], i)), (uint32_t)i});
            sort_keyed(&own, &order, &spare, threads);
            Floats to = {0};
            for (size_t i = 0; i < w.n; i++) PUSH(&own, to, AT(*both[t], AT(order, i).v));
            *both[t] = to;
        }
        // Three widths, and as many lengths as there are pictures of each.
        size_t widths = least_of(some, 3);
        for (size_t k = 0; k < some; k++) {
            size_t x = k % widths, y = k / widths, deep = (some + widths - 1) / widths;
            GroomDrawn d = {.of = kind, .streak = streak > 0};
            d.wide = AT(w, place((double)(((float)x + 0.5f) / (float)widths * (float)w.n)));
            d.long_ = AT(l, place((double)(leastf((float)(y + 1) / (float)deep, 0.98f) * (float)(l.n - 1))));
            PUSH(&own, a.asked, d);
            PUSH(&own, a.number, (uint32_t)(k + 40 * streak) + 100 * (uint32_t)kind);
        }
    }
    SIZED(&own, a.out, a.asked.n);
    share(a.asked.n, 1, threads, paint_some, &a);
    for (size_t i = 0; i < a.asked.n; i++) { PUSH(m, *drawn, AT(a.asked, i)); PUSH(m, *sheets, AT(a.out, i)); }
    mem_close(&own);
}
/// Which of the pictures suits a strip: by luck one of the few of its kind that do best.
size_t groom_suits(const GroomLock *l, GroomDrawns of, bool coiled, float luck) {
    // Five are looked at; luck may be all of 1, and then it is the one after them.
    struct { float far; size_t i; } best[6];
    size_t n = 0, some = 0;
    const float wide_ = lock_mean(l), long_ = lock_long(l);
    for (size_t i = 0; i < of.n; i++) {
        const GroomDrawn *d = &AT(of, i);
        if (d->of != l->of) continue;
        float far = fabsf(logf(wide_ / d->wide)) + (coiled ? (d->long_ < 0.97f * long_ ? 1.5f * logf(long_ / d->long_) : 0.05f * logf(d->long_ / long_)) : 0.4f * fabsf(logf(long_ / d->long_))) + (d->streak == l->streak ? 0.f : 9.f);
        size_t j = n;
        while (j && rank(best[j - 1].far) > rank(far)) j--;
        if (j >= 6) continue;
        if (n < 6) n++;
        for (size_t k = n - 1; k > j; k--) best[k] = best[k - 1];
        best[j].far = far;
        best[j].i = i;
    }
    for (size_t j = 0; j < n && j < 5; j++) some += best[j].far < best[0].far + 0.4f;
    size_t at = place((double)(luck * (float)some));
    return at < n ? best[at].i : SIZE_MAX;
}

// ---- what is shaved
bool groom_tufted(const Groom *g) { return !g->varied && g->style.comb.is != COMB_LASH; }
static GroomNear roots_near(Mem *m, const Groom *g, float cell) {
    GroomNear n = near_new(cell);
    for (uint32_t i = 0; i < g->roots.n; i++) groom_near_put(m, &n, AT(g->roots, i).at, i);
    return n;
}
/// How many roots of the 96 nearest are so near.
static size_t crowd(const Groom *g, const GroomNear *near, uint32_t i, float size) {
    GroomFound f[96];
    size_t n = groom_near_few(near, AT(g->roots, i).at, 96, NULL, NULL, 0, f), many = 0;
    for (size_t k = 0; k < n; k++) many += f[k].d < size;
    return many;
}
typedef struct { Mem *m; const Groom *g; const GroomPosed *p; const GroomNear *near; const GroomStrands *s; Ids picked, round; GroomOf of; GroomLocks out; } Shaving;
static void crowd_some(void *of, size_t from, size_t to) { const Shaving *a = of; for (size_t k = from; k < to; k++) AT(a->round, k) = (uint32_t)crowd(a->g, a->near, AT(a->picked, k), PATCH_ * a->g->cm); }
/// On the skin at each of its ends, wherever that bends away: as high as the roots nearest there.
typedef struct { const Groom *g; const GroomNear *near; V3 at, across, along, up; float size; } Patch;
static V3 patch_on(const Patch *a, float x, float y) {
    V3 q = add(a->at, add(mul(a->across, x * a->size), mul(a->along, y * a->size)));
    GroomFound f[3];
    size_t n = groom_near_few(a->near, q, 3, NULL, NULL, 0, f);
    float high = -0.f;
    for (size_t k = 0; k < n; k++) high += dot(sub(AT(a->g->roots, f[k].i).at, q), a->up);
    high = n ? high / (float)n : 0.f;
    return add(q, mul(a->up, withinf(high, -0.6f * a->size, 0.6f * a->size) + 0.035f * a->g->cm));
}
static void shave_some(void *of, size_t from, size_t to) {
    const Shaving *a = of;
    const Groom *g = a->g;
    const size_t n = a->s->n;
    for (size_t k = from; k < to; k++) {
        const V3 *hair = SPAN(a->s->at, k * n, n);
        const GroomRoot *r = &AT(g->roots, AT(a->picked, k));
        Patch q = {.g = g, .near = a->near, .at = r->at, .up = unit(v4_way(&AT(a->p->ground, r->by[0] * a->p->n))), .size = PATCH_ * g->cm};
        q.along = unit(flat_on(sub(hair[n - 1], hair[0]), q.up));
        if (len(q.along) < 0.5f) q.along = unit(flat_on(v3(0.f, 0.f, -1.f), q.up));
        q.across = cross(q.up, q.along);
        GroomLock l = groom_lock_new(a->m, 3);
        for (size_t j = 0; j < 3; j++) {
            float y = (float)j - 1.f;
            l.line[j] = patch_on(&q, 0.f, y);
            l.side[j] = unit(sub(patch_on(&q, 1.f, y), patch_on(&q, -1.f, y)));
            l.wide[j] = q.size;
        }
        for (size_t j = 0; j < 3; j++) {
            V3 up = cross(l.side[j], way_of(l.line, j, 3));
            l.up[j] = l.out[j] = dot(up, q.up) < 0.f ? mul(up, -1.f) : up;
        }
        l.mid = r->lock[1];
        l.of = a->of;
        AT(a->out, k) = l;
    }
}
/// What is shaved is too short for strips of it, and in the skin's own picture a hair of it is finer than a pixel: patches that lie on the skin,
/// some dozens of hairs on each, one a root of every so many.
GroomLocks groom_shaved(Mem *m, const Groom *g, const GroomPosed *p, size_t many, GroomOf of, unsigned threads) {
    GroomLocks none = {0};
    const size_t n = g->roots.n;
    if (!n) return none;
    many = between(many, 1, n);
    Mem own;
    mem_open(&own);
    GroomNear near = roots_near(&own, g, PATCH_ * g->cm);
    Shaving a = {.m = m, .g = g, .p = p, .near = &near, .of = of};
    for (size_t k = 0; k < many; k++) PUSH(&own, a.picked, (uint32_t)(k * n / many));
    if (of == OF_UNDER) {
        // Where a beard thins out a patch would lie alone, a dark blot: its own hairs do there.
        SIZED(&own, a.round, many);
        share(many, 16, threads, crowd_some, &a);
        LIST(uint64_t, Sorted);
        Sorted usual = {0};
        for (size_t k = 0; k < many; k++) PUSH(&own, usual, AT(a.round, k));
        sort_numbers(usual.p, many);
        size_t least_ = (size_t)AT(usual, many / 2) * 6 / 10, left = 0;
        for (size_t k = 0; k < many; k++) if (AT(a.round, k) >= least_) { AT(a.picked, left) = AT(a.picked, k); left++; }
        a.picked.n = left;
    }
    GroomStrands s = groom_some(&own, g, p, a.picked, threads);
    a.s = &s;
    SIZED(m, a.out, a.picked.n);
    share(a.picked.n, 32, threads, shave_some, &a);
    mem_close(&own);
    return a.out;
}
/// Its pictures, with as many hairs to each as grow there where there are so many patches.
void groom_shaven(Mem *m, const Groom *g, size_t many, GroomOf of, GroomDrawns *drawn, GroomSheets *sheets) {
    const size_t n = g->roots.n;
    if (!n) return;
    const float size = PATCH_ * g->cm;
    Mem own;
    mem_open(&own);
    GroomNear near = roots_near(&own, g, 2.f * size);
    // So many patches lie over each other as there are of them for its roots.
    size_t some = 0;
    for (size_t k = 0; k < 64; k++) some += crowd(g, &near, (uint32_t)(k * n / 64), size);
    mem_close(&own);
    const float grown = (float)some / 64.f * 4.f / 3.14159265358979323846f, over_ = (float)many * grown / (float)n;
    const uint32_t hairs = to_u32(withinf((of == OF_UNDER ? 1.1f : 1.7f) * grown / mostf(over_, 1.f), 4.f, 90.f));
#define PX 128.f
    for (uint32_t t = 0; t < 5; t++) {
        GroomSheet out = groom_sheet_new(m, 128, 128);
        const uint32_t seed = g->seed + 7 * t;
        for (uint32_t i = 0; i < hairs; i++) {
#undef F
#define F(k) luck_of(seed, i, 140 + (k))
            const float long_ = leastf(g->style.long_, 0.45f) / (2.f * PATCH_) * mix(0.35f, 0.95f, F(0)) * PX;
            // Fewer toward its edges: patches lie over each other, and the last one is to have no border.
            const V2 a = {{(0.04f + 0.46f * (F(1) + F(6))) * PX, 0.5f * (F(2) + F(7)) * (PX - long_ - 2.f) + 1.f}};
            const float lean = 0.5f * chance(seed, i, 150);
            const GroomTint tint = groom_tinted(&g->look, g->seed, i, t);
            V3 glow, color = groom_look_at(&g->look, &tint, 0.5f, &glow);
            const GroomInk ink = {color, glow, mix(0.7f, 1.f, F(3)), F(4), groom_rough(g), 0.f, 0.f};
            groom_sheet_line(&out, a, (V2){{a.c[0] + lean * long_, a.c[1] + long_}}, 0.75f, mix(0.8f, 1.f, F(5)), &ink);
        }
        groom_sheet_fill(&out);
        PUSH(m, *drawn, (GroomDrawn){of, false, size, 2.f * size});
        PUSH(m, *sheets, out);
    }
}
