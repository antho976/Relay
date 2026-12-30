// Where the limbs of a body run. From a root outwards through the body everything lies so far or so far: that cuts it into rings, one after another,
// and where a ring falls in two a limb begins. A ring's middle is where a bone goes through; one that ends soon for how thick it is was a bump.
#include <float.h>
#include <stdlib.h>
#include "base/sort.h"
#include "bones/in.h"

enum { LIMBS = 40 };                                           // the most that are told apart
static const float RING = 1.6f;                                // cubes from ring to ring
typedef struct { V3 at; float wide, deep, low, tip_far; uint32_t level, up, below, tip, many; bool claimed, kept, trunk, line, other; uint32_t uses; uint32_t row; } Ring;    // up: the one before it; below: how many come after; tip: its farthest cube
LIST(Ring, Rings);
typedef struct { uint32_t ring, up; } Second;                  // a ring that touches one more before it than the one it hangs on: there a loop closes
LIST(Second, Seconds);
typedef struct { Rings of; Ids at; Seconds loops; Floats far; float step; } Cut;    // at: the ring of each cube; far: how far each is from the root

static uint32_t top_of(Ids *top, uint32_t v) { while (AT(*top, v) != v) { top->p[v] = AT(*top, top->p[v]); v = top->p[v]; } return v; }
static Cut cut_from(Mem *m, const BonesSolid *s, uint32_t root) {
    Ids one = {0}, top = {0}, name = {0}; Cut o = {.step = RING * s->cell}; LIST(uint64_t, Longs); Longs pairs = {0};
    PUSH(m, one, root);
    const Floats far = o.far = bones_far(m, s, one); const size_t n = s->at.n;
#define LEVEL(v) ((uint32_t)(far.p[v] / RING))
    SIZED(m, top, n); SIZED(m, o.at, n); SIZED(m, name, n); FILL(name, NOWHERE);
    for (size_t v = 0; v < n; v++) top.p[v] = (uint32_t)v;
    for (size_t v = 0; v < n; v++) for (int k = 14; k < 27; k++) {
        const uint32_t to = bones_next(s, (uint32_t)v, k);
        if (to == NOWHERE || LEVEL(v) != LEVEL(to)) continue;
        const uint32_t a = top_of(&top, (uint32_t)v), b = top_of(&top, to);
        if (a != b) top.p[a > b ? a : b] = a > b ? b : a;
    }
    for (size_t v = 0; v < n; v++) {
        const uint32_t r = top_of(&top, (uint32_t)v);
        if (name.p[r] == NOWHERE) { name.p[r] = (uint32_t)o.of.n; PUSH(m, o.of, ((Ring){.level = LEVEL(v), .up = NOWHERE, .low = FLT_MAX, .tip = (uint32_t)v, .tip_far = far.p[v], .row = NOWHERE})); }
        Ring *q = &AT(o.of, name.p[r]);
        o.at.p[v] = name.p[r];
        q->at = add(q->at, s->at.p[v]); q->many++;
        q->deep = mostf(q->deep, s->deep.p[v] * s->cell); q->low = leastf(q->low, s->at.p[v].c[2] - 0.5f * s->cell);
        if (far.p[v] > q->tip_far) { q->tip_far = far.p[v]; q->tip = (uint32_t)v; }
    }
    for (size_t i = 0; i < o.of.n; i++) o.of.p[i].at = mul(o.of.p[i].at, 1.f / (float)o.of.p[i].many);
    for (size_t v = 0; v < n; v++) {
        const V3 d = sub(s->at.p[v], AT(o.of, o.at.p[v]).at); o.of.p[o.at.p[v]].wide += dot(d, d);
        if (LEVEL(v)) for (int k = 0; k < 27; k++) { const uint32_t to = k == 13 ? NOWHERE : bones_next(s, (uint32_t)v, k); if (to != NOWHERE && LEVEL(to) + 1 == LEVEL(v)) PUSH(m, pairs, (uint64_t)o.at.p[v] << 32 | o.at.p[to]); }
    }
    for (size_t i = 0; i < o.of.n; i++) o.of.p[i].wide = sqrtf(2.f * o.of.p[i].wide / (float)o.of.p[i].many) + 0.5f * s->cell;
    // Each hangs on the ring before it that it touches most.
    sort_numbers(pairs.p, pairs.n);
    size_t best = 0;
    for (size_t i = 0, k; i < pairs.n; i = k) {
        for (k = i; k < pairs.n && pairs.p[k] == pairs.p[i]; k++) {}
        Ring *q = &AT(o.of, pairs.p[i] >> 32);
        if (!i || pairs.p[i - 1] >> 32 != pairs.p[i] >> 32) best = 0;
        if (k - i > best) { best = k - i; q->up = (uint32_t)pairs.p[i]; }
    }
    // Over a string of cubes that lies aslant a step may be longer than a ring: what it leads to hangs on the ring before that.
    for (size_t v = 0; v < n; v++) { Ring *q = &AT(o.of, o.at.p[v]); if (q->up == NOWHERE && LEVEL(v) && far.p[v] < FAR_OFF) for (int k = 0; k < 27; k++) { const uint32_t to = k == 13 ? NOWHERE : bones_next(s, (uint32_t)v, k); if (to != NOWHERE && LEVEL(to) < LEVEL(v)) { q->up = o.at.p[to]; break; } } }
#undef LEVEL
    for (size_t i = 0; i < pairs.n; i++) if ((!i || pairs.p[i] != pairs.p[i - 1]) && AT(o.of, pairs.p[i] >> 32).up != (uint32_t)pairs.p[i]) PUSH(m, o.loops, ((Second){(uint32_t)(pairs.p[i] >> 32), (uint32_t)pairs.p[i]}));
    for (size_t i = 0; i < o.of.n; i++) if (o.of.p[i].up != NOWHERE) AT(o.of, o.of.p[i].up).below++;
    return o;
}

// ---- which ends are limbs
typedef struct { uint32_t ring; float far; } End;
LIST(End, Ends);
static int farther(const void *a, const void *b) { const End *x = a, *y = b; return x->far != y->far ? (x->far > y->far ? -1 : 1) : x->ring < y->ring ? -1 : x->ring > y->ring; }
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
/// The rings that end a limb, longest first; every ring on the way to one is `kept`. small: the shortest that counts, in metres.
static Ids ends_of(Mem *m, Cut *c, float small) {
    Ends all = {0}; Ids o = {0};
    for (size_t i = 0; i < c->of.n; i++) if (!c->of.p[i].below) PUSH(m, all, ((End){(uint32_t)i, c->of.p[i].tip_far}));
    if (all.n) qsort(all.p, all.n, sizeof *all.p, farther);
    for (size_t i = 0; i < all.n; i++) {
        Floats wide_ = {0}; uint32_t r = all.p[i].ring;
        for (; r != NOWHERE && !AT(c->of, r).claimed; r = c->of.p[r].up) { PUSH(m, wide_, c->of.p[r].wide); c->of.p[r].claimed = true; }
        if (!wide_.n) continue;
        const float long_ = (float)wide_.n * c->step;
        qsort(wide_.p, wide_.n, sizeof *wide_.p, by_size);
        if (o.n && (long_ < 2.f * wide_.p[wide_.n / 2] || long_ < small)) continue;
        for (r = all.p[i].ring; r != NOWHERE && !c->of.p[r].kept; r = c->of.p[r].up) c->of.p[r].kept = true;
        for (r = all.p[i].ring; r != NOWHERE; r = c->of.p[r].up) c->of.p[r].uses++;
        PUSH(m, o, all.p[i].ring);
        if (o.n == LIMBS) break;
    }
    return o;
}
/// Whether the last part of a limb is on the floor.
static bool stands(const Cut *c, uint32_t end, float floor_, float size) {
    float low = FLT_MAX; uint32_t r = end;
    for (int i = 0; i < 4 && r != NOWHERE; i++, r = c->of.p[r].up) low = leastf(low, AT(c->of, r).low);
    return low < floor_ + 0.025f * size;
}
static uint32_t join(const Cut *c, uint32_t a, uint32_t b) { while (a != b && a != NOWHERE && b != NOWHERE) if (AT(c->of, a).level >= AT(c->of, b).level) a = c->of.p[a].up; else b = c->of.p[b].up; return a == b ? a : NOWHERE; }

// ---- loops
/// The cubes of a ring no longer hang on those before it: all of them, or one.
static void severed(BonesSolid *s, const Cut *c, uint32_t ring, uint32_t from) {
    const uint32_t level = AT(c->of, ring).level;
    for (size_t v = 0; v < c->at.n; v++) if (c->at.p[v] == ring) for (int k = 0; k < 27; k++) {
        const uint32_t to = k == 13 ? NOWHERE : bones_next(s, (uint32_t)v, k);
        if (to == NOWHERE || (from == NOWHERE ? AT(c->of, c->at.p[to]).level + 1 != level : c->at.p[to] != from)) continue;
        s->link.p[v] &= ~(1u << k); s->link.p[to] &= ~(1u << (26 - k));
    }
}
/// The narrowest of a way round from ring to ring, if it is a neck between two that are far wider: a hand that touches a hip. NOWHERE if there is none.
static size_t neck_of(const Cut *c, Ids round) {
    size_t o = SIZE_MAX, least_ = SIZE_MAX;
    for (size_t i = 1; i + 1 < round.n; i++) {
        const size_t many = AT(c->of, round.p[i]).many, span = (size_t)(2.2f * sqrtf((float)many)) + 3; size_t side[2] = {0, 0};
        for (size_t k = 1; k <= span; k++) { if (i >= k) side[0] = side[0] > c->of.p[round.p[i - k]].many ? side[0] : c->of.p[round.p[i - k]].many; if (i + k < round.n) side[1] = side[1] > c->of.p[round.p[i + k]].many ? side[1] : c->of.p[round.p[i + k]].many; }
        if (many < least_ && (float)many < 0.4f * (float)(side[0] < side[1] ? side[0] : side[1])) { least_ = many; o = i; }
    }
    return o;
}
/// Two cuts, each right alone, may leave a hand on no arm: what cannot be reached any more hangs again on what it hung on.
static void rejoined(BonesSolid *s, uint32_t root, Ids was) {
    for (int again = 0; again < 64; again++) {
        Mem own; Ids one = {0}, to_ = {0}, bit = {0}; const Ids cut = s->link;
        mem_open(&own);
        PUSH(&own, one, root);
        const Floats far = bones_far(&own, s, one);
        s->link = was;
        for (uint32_t v = 0; v < far.n; v++) if (far.p[v] >= FAR_OFF) for (int k = 0; k < 27; k++) { const uint32_t to = k == 13 ? NOWHERE : bones_next(s, v, k); if (to != NOWHERE && far.p[to] < FAR_OFF) { PUSH(&own, to_, v); PUSH(&own, bit, (uint32_t)k); PUSH(&own, to_, to); PUSH(&own, bit, (uint32_t)(26 - k)); } }
        s->link = cut;
        for (size_t i = 0; i < to_.n; i++) s->link.p[to_.p[i]] |= 1u << bit.p[i];
        mem_close(&own);
        if (!to_.n) break;
    }
}
/// No limb may be reached from two ends. Where a way leads round, it is cut: at its neck, where two parts only touch, and else in the middle, as a handle is.
static void unlooped(Mem *m, BonesSolid *s, uint32_t root, float small) {
    Ids was = {0};
    SIZED(m, was, s->link.n); copy(was.p, s->link.p, was.n * sizeof *was.p);
    for (int again = 0; again < 16; again++) {
        Mem own; bool any = false;
        mem_open(&own);
        const Cut c = cut_from(&own, s, root); Flags used = {0};
        SIZED(&own, used, c.of.n); FILL(used, 0);
        for (size_t i = 0; i < c.loops.n; i++) {
            const uint32_t ring = c.loops.p[i].ring, other = c.loops.p[i].up, a = AT(c.of, ring).up, j = join(&c, a, other); Ids round = {0}; bool free_ = true;
            if (j == NOWHERE || (float)(c.of.p[ring].level - c.of.p[j].level) * c.step < small) continue;
            // From where the two ways part up the one, over where they meet, and down the other.
            for (uint32_t r = other; r != j; r = c.of.p[r].up) PUSH(&own, round, r);
            PUSH(&own, round, j);
            for (size_t k = 0; k < round.n / 2; k++) { const uint32_t t = round.p[k]; round.p[k] = round.p[round.n - 1 - k]; round.p[round.n - 1 - k] = t; }
            for (uint32_t r = ring; r != j; r = c.of.p[r].up) PUSH(&own, round, r);
            PUSH(&own, round, j);
            for (size_t k = 1; k + 1 < round.n; k++) free_ &= !AT(used, round.p[k]);
            if (!free_) continue;
            for (size_t k = 1; k + 1 < round.n; k++) used.p[round.p[k]] = 1;
            const size_t neck = neck_of(&c, round);
            if (neck != SIZE_MAX && round.p[neck] != ring) severed(s, &c, round.p[neck], NOWHERE); else severed(s, &c, ring, other);
            any = true;
        }
        mem_close(&own);
        if (!any) break;
    }
    rejoined(s, root, was);
}

// ---- where it begins
static uint32_t deepest(const BonesSolid *s, float mid, bool alike, float below) {
    uint32_t o = 0; float best = -FLT_MAX, most_ = 0.f; V3 all = v3(0.f, 0.f, 0.f);
    for (size_t v = 0; v < s->at.n; v++) { all = add(all, mul(s->at.p[v], 1.f / (float)s->at.n)); if (s->at.p[v].c[2] < below) most_ = mostf(most_, s->deep.p[v]); }
    // Of those that are as good as deepest the one nearest to the middle of it all.
    for (size_t v = 0; v < s->at.n; v++) {
        const V3 p = s->at.p[v];
        if (p.c[2] >= below || s->deep.p[v] < 0.9f * most_ - 0.35f) continue;
        const float x = s->deep.p[v] / mostf(most_, 1.f) - len(sub(p, all)) / s->size - (alike ? 2.f * fabsf(p.c[0] - mid) / s->size : 0.f);
        if (x > best) { best = x; o = (uint32_t)v; }
    }
    return o;
}
/// Something all skin and no flesh, a bell or a sail, begins in the middle of it: what is farthest from there is as near as can be.
static uint32_t midst(Mem *m, const BonesSolid *s, uint32_t from) {
    Ids one = {0}; Floats near = {0}, worst = {0}; uint32_t p = from, o = from; float best = FLT_MAX;
    SIZED(m, near, s->at.n); SIZED(m, worst, s->at.n); FILL(near, FAR_OFF); FILL(worst, 0.f);
    // Its ends, the farthest from all that are known already, one after another.
    for (int i = 0; i < 9; i++) {
        one.n = 0; PUSH(m, one, p);
        const Floats a = bones_far(m, s, one); float far = -1.f;
        for (size_t v = 0; v < a.n; v++) { near.p[v] = i > 1 ? leastf(near.p[v], a.p[v]) : a.p[v]; if (i && a.p[v] < FAR_OFF) worst.p[v] = mostf(worst.p[v], a.p[v]); if (near.p[v] < FAR_OFF && near.p[v] > far) { far = near.p[v]; p = (uint32_t)v; } }
    }
    for (size_t v = 0; v < worst.n; v++) if (near.p[v] < FAR_OFF) { const float x = worst.p[v] - 0.02f * s->at.p[v].c[2] / s->cell; if (x < best) { best = x; o = (uint32_t)v; } }
    // Where it is thickest will do as well, if that is about there, and is not one arm of many.
    return worst.p[from] < 1.15f * worst.p[o] ? from : o;
}
bool bones_alike(const BonesSolid *s, float *mid_) {
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t v = 0; v < s->at.n; v++) { lo = leastf(lo, s->at.p[v].c[0]); hi = mostf(hi, s->at.p[v].c[0]); }
    const float mid = *mid_ = (lo + hi) * 0.5f;
    size_t is = 0, all = 0;
    for (size_t v = 0; v < s->at.n; v += 3) {
        const V3 p = v3(2.f * mid - s->at.p[v].c[0], s->at.p[v].c[1], s->at.p[v].c[2]); int32_t q[3]; bool there = false;
        for (int k = 0; k < 3; k++) q[k] = (int32_t)floorf((p.c[k] - s->lo.c[k]) / s->cell);
        for (int k = 0; k < 27 && !there; k++) {
            int32_t w[3]; bool in = true; bones_way(k, w);
            for (int a = 0; a < 3; a++) { w[a] += q[a]; in &= w[a] >= 0 && w[a] < s->n[a]; }
            there = in && AT(s->of, ((size_t)w[2] * (size_t)s->n[1] + (size_t)w[1]) * (size_t)s->n[0] + (size_t)w[0]) != NOWHERE;
        }
        is += there; all++;
    }
    return (float)is > 0.95f * (float)all;
}

// ---- a line
void bones_measure(Mem *m, BonesRow *r) { r->far.n = 0; for (size_t i = 0; i < r->at.n; i++) PUSH(m, r->far, i ? r->far.p[i - 1] + len(sub(r->at.p[i], r->at.p[i - 1])) : 0.f); }
static size_t span_at(const BonesRow *r, float far, float *t) {
    size_t i = 1;
    while (i + 1 < r->at.n && AT(r->far, i) < far) i++;
    if (r->at.n < 2) { *t = 0.f; return 0; }
    const float a = AT(r->far, i - 1), b = AT(r->far, i);
    *t = b > a ? bones_01((far - a) / (b - a)) : 0.f;
    return i - 1;
}
V3 bones_along(const BonesRow *r, float far) { float t; const size_t i = span_at(r, far, &t); return i + 1 < r->at.n ? lerp(r->at.p[i], r->at.p[i + 1], t) : AT(r->at, i); }
float bones_wide(const BonesRow *r, float far) { float t; const size_t i = span_at(r, far, &t); return i + 1 < r->wide.n ? r->wide.p[i] + (r->wide.p[i + 1] - r->wide.p[i]) * t : AT(r->wide, i); }
float bones_nearest(const BonesRow *r, V3 p, float from, float to, float *off) {
    float best = FLT_MAX, o = from;
    for (size_t i = 0; i + 1 < r->at.n; i++) {
        const float a = r->far.p[i], b = r->far.p[i + 1];
        if (b < from || a > to) continue;
        const V3 d = sub(r->at.p[i + 1], r->at.p[i]); const float l = b - a; float t = l > 1e-9f ? dot(sub(p, r->at.p[i]), d) / (l * l) : 0.f;
        t = withinf(t, l > 1e-9f ? bones_01((from - a) / l) : 0.f, l > 1e-9f ? bones_01((to - a) / l) : 1.f);
        const float x = len(sub(p, add(r->at.p[i], mul(d, t))));
        if (x < best) { best = x; o = a + l * t; }
    }
    if (off) *off = best;
    return o;
}
/// Evened out: rings of cubes lie a little to and fro.
static void eased(BonesRow *r) {
    for (int k = 0; k < 3; k++) { V3 was = r->at.p[0]; for (size_t i = 1; i + 1 < r->at.n; i++) { const V3 now = r->at.p[i]; r->at.p[i] = add(mul(now, 0.5f), mul(add(was, r->at.p[i + 1]), 0.25f)); was = now; } }
}

static float deep_at(const BonesSolid *s, V3 p) {
    size_t w = 0;
    for (int k = 2; k >= 0; k--) { const float x = floorf((p.c[k] - s->lo.c[k]) / s->cell); if (!(x >= 0.f) || !(x < (float)s->n[k])) return 0.f; w = w * (size_t)s->n[k] + (size_t)x; }
    return AT(s->of, w) == NOWHERE ? 0.f : AT(s->deep, s->of.p[w]);
}
/// Whether it is thinner somewhere between a place and a line than at the place itself: they only lie against each other.
static bool beside(const BonesSolid *s, V3 p, V3 to) {
    const float l = len(sub(to, p)), all = deep_at(s, p); const size_t n = (size_t)(l / s->cell) + 1;
    for (size_t i = 1; i < n; i++) if (deep_at(s, lerp(p, to, (float)i / (float)n)) < 0.82f * all - 0.3f) return true;
    return false;
}
/// A limb that lies against the body it grows from leaves it, by the rings, where that ends: an upper arm along ribs. It goes on inside the flesh, in
/// the middle of its own, for as long as there is a crease between the two; from its first ring inwards, that not among them.
static V3s inwards(Mem *m, const BonesSolid *s, const BonesRow *on, V3 first, V3 way, float wide) {
    V3s o = {0}; V3 p = first, d = way; size_t over = 0; const float deep = mostf(deep_at(s, p), 1.f);
    for (size_t i = 0; i < 400; i++) {
        V3 q = add(p, mul(d, s->cell)); float best = deep_at(s, q), off;
        // To the middle of its own flesh, across the way it goes.
        for (int k = 0; k < 27; k++) {
            int32_t w[3]; bones_way(k, w);
            const V3 x = mul(v3((float)w[0], (float)w[1], (float)w[2]), 0.5f * s->cell), y = add(add(p, mul(d, s->cell)), sub(x, mul(d, dot(x, d)))); const float z = deep_at(s, y);
            if (z > best + 0.05f) { best = z; q = y; }
        }
        if (best < 0.75f * deep || best > 1.5f * deep + 1.f) break;
        const V3 to = bones_along(on, bones_nearest(on, q, 0.f, FLT_MAX, &off));
        if (off < wide || (!beside(s, q, to) && (float)++over * s->cell > 0.4f * wide)) break;
        d = unit(add(mul(d, 0.93f), mul(unit(sub(q, p)), 0.07f))); p = q;
        // Round a corner it is another's flesh: a flank, not a thigh.
        if (dot(d, way) < 0.75f) break;
        PUSH(m, o, p);
    }
    if ((float)o.n * s->cell > 5.f * wide) o.n = 0;
    // Where there never was a crease it only went on into the thick of it.
    if (o.n < over + 2) o.n = 0;
    return o;
}
/// On a hollow body, a bell, a limb begins where the bell does and runs down in its wall.
static V3s walled(Mem *m, const BonesSolid *s, const Cut *c, uint32_t ring) {
    V3s o = {0}; uint32_t v = NOWHERE; float near = FLT_MAX;
    for (size_t i = 0; i < c->at.n; i++) if (c->at.p[i] == ring) { const float d = len(sub(s->at.p[i], AT(c->of, ring).at)); if (d < near) { near = d; v = (uint32_t)i; } }
    for (int i = 0; v != NOWHERE; i++) {
        uint32_t to = NOWHERE; float far = c->far.p[v];
        for (int k = 0; k < 27; k++) { const uint32_t x = k == 13 ? NOWHERE : bones_next(s, v, k); if (x != NOWHERE && AT(c->far, x) < far) { far = c->far.p[x]; to = x; } }
        if (to == NOWHERE || far < 3.f) break;
        v = to; if (i % 2) PUSH(m, o, s->at.p[v]);
    }
    for (int again = 0; again < 6; again++) for (size_t i = 1; i + 1 < o.n; i++) o.p[i] = add(mul(o.p[i], 0.5f), mul(add(o.p[i - 1], o.p[i + 1]), 0.25f));
    return o;
}

bool bones_lines(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why) {
    BonesSolid *s = &b->solid; const float size = s->size, small = mostf(0.05f * size, 5.f * s->cell);
    // It stands on what is lowest of it, where that is the floor.
    const float floor_ = ask->floor || fabsf(s->low) < 0.03f * size ? s->low : -FLT_MAX;
    float deep = 0.f;
    for (size_t v = 0; v < s->at.n; v++) deep = mostf(deep, s->deep.p[v]);
    const bool thin = deep < 2.2f || deep * s->cell < 0.04f * size;
    b->alike = bones_alike(s, &b->mid);
    uint32_t root;
    if (ask->has_root) {
        root = bones_cube(s, ask->root);
        if (root != NOWHERE) unlooped(m, s, root, small);
        if (root == NOWHERE) { *why = rig_words(m, "root=(%.3g, %.3g, %.3g) is not in the shape: that is from %.3g to %.3g in height", (double)ask->root.c[0], (double)ask->root.c[1], (double)ask->root.c[2], (double)s->low, (double)(s->lo.c[2] + (float)s->n[2] * s->cell)); return false; }
    } else {
        root = deepest(s, b->mid, b->alike, FLT_MAX);
        const uint32_t was = root;
        if (thin) root = midst(m, s, root);
        unlooped(m, s, root, small);
        // Once from there, to see what it stands on: a body is where its legs meet, and what has one foot or none begins there.
        Cut c = cut_from(m, s, root); const Ids ends = ends_of(m, &c, small); Ids legs = {0}, meet = {0};
        for (size_t i = 0; i < ends.n; i++) if (stands(&c, ends.p[i], floor_, size)) PUSH(m, legs, ends.p[i]);
        if (legs.n > 1 && root == was) {
            // Where they leave each other or the rest; the thickest place on the way between those.
            for (size_t i = 0; i < legs.n; i++) { uint32_t near = NOWHERE; for (size_t k = 0; k < legs.n; k++) if (k != i) { const uint32_t x = join(&c, legs.p[i], legs.p[k]); if (x != NOWHERE && (near == NOWHERE || AT(c.of, x).level > AT(c.of, near).level)) near = x; } if (near != NOWHERE) PUSH(m, meet, near); }
            uint32_t all = meet.n ? meet.p[0] : NOWHERE, best = NOWHERE;
            for (size_t i = 1; i < meet.n; i++) all = join(&c, all, meet.p[i]);
            for (size_t i = 0; i < meet.n; i++) for (uint32_t r = meet.p[i]; r != NOWHERE; r = c.of.p[r].up) { if (best == NOWHERE || c.of.p[r].deep > c.of.p[best].deep) best = r; if (r == all) break; }
            if (best != NOWHERE && best != AT(c.at, root)) { float d = -1.f; for (size_t v = 0; v < c.at.n; v++) if (c.at.p[v] == best && s->deep.p[v] - fabsf(s->at.p[v].c[0] - b->mid) / s->cell * (b->alike ? 0.5f : 0.f) > d) { d = s->deep.p[v] - fabsf(s->at.p[v].c[0] - b->mid) / s->cell * (b->alike ? 0.5f : 0.f); root = (uint32_t)v; } }
        } else if (floor_ > -FLT_MAX && !thin && legs.n < 2) {
            const float high = s->lo.c[2] + (float)s->n[2] * s->cell - s->low;
            if (s->at.p[root].c[2] > s->low + 0.45f * high) root = deepest(s, b->mid, b->alike, s->low + 0.3f * high);
        }
    }
    Cut c = cut_from(m, s, root); const Ids ends = ends_of(m, &c, small); const uint32_t first = AT(c.at, root);
    // ---- the trunk: what is about as thick as most of the body is, round the root
    Keyeds thick = {0}, spare = {0}; size_t sum = 0; float usual = 0.f;
    for (size_t i = 0; i < c.of.n; i++) PUSH(m, thick, ((Keyed){(uint64_t)(c.of.p[i].wide * 1e6f), (uint32_t)i}));
    sort_keyed(m, &thick, &spare, 1);
    for (size_t i = 0; i < thick.n; i++) { sum += c.of.p[thick.p[i].v].many; usual = c.of.p[thick.p[i].v].wide; if (sum > s->at.n * 6 / 10) break; }
    const float near = 1.2f * s->deep.p[root] * s->cell;
    for (size_t e = 0; e < ends.n; e++) { const bool leg = ends.n > 1 && stands(&c, ends.p[e], floor_, size); for (uint32_t r = ends.p[e]; r != NOWHERE; r = c.of.p[r].up) c.of.p[r].other |= !leg; }
    uint32_t a = first, z = first;
    for (int again = 0; again < 2; again++) {
        uint32_t best = first; float far = -1.f;
        for (size_t e = 0; e < ends.n; e++) {
            // From the root out along this limb as far as it is trunk.
            Ids way = {0}; bool on = true;
            for (uint32_t r = ends.p[e]; r != NOWHERE; r = c.of.p[r].up) PUSH(m, way, r);
            for (size_t i = way.n; i-- > 0 && on;) {
                const Ring *r = &c.of.p[way.p[i]]; const float d = (float)r->level * c.step;
                // Past where the last limb leaves it a neck ends it sooner; what is narrow before that is still trunk if limbs part from it soon after.
                on = r->wide >= (r->uses > 1 || ends.n < 2 ? 0.55f : 0.75f) * usual || d <= near;
                if (!on && r->uses > 1) { size_t k = i; while (k > 0 && c.of.p[way.p[k - 1]].uses > 1) k--; on = (float)(i - k + 1) * c.step < 1.5f * r->wide;
                    // Or if it is soon as thick again: the hinge of a lid.
                    for (size_t x = i; x > k && (float)(i - x) * c.step < 0.1f * size && !on; x--) on = c.of.p[way.p[x - 1]].uses > 1 && c.of.p[way.p[x - 1]].wide > 0.55f * usual;
                }
                if (!on) break;
                // The top of a leg is no end of a trunk.
                if (!(r->uses > 1 || r->other)) continue;
                const uint32_t j = again ? join(&c, way.p[i], a) : first; const float l = d + (again ? (float)c.of.p[a].level - 2.f * (float)c.of.p[j == NOWHERE ? first : j].level : 0.f) * c.step;
                if (l > far) { far = l; best = way.p[i]; }
            }
        }
        if (again) z = best; else a = best;
    }
    Ids line = {0}, back = {0}; const uint32_t j = join(&c, a, z);
    for (uint32_t r = z; r != j && r != NOWHERE; r = c.of.p[r].up) PUSH(m, line, r);
    for (uint32_t r = a; r != j && r != NOWHERE; r = c.of.p[r].up) PUSH(m, back, r);
    PUSH(m, line, j == NOWHERE ? first : j);
    while (back.n) PUSH(m, line, back.p[--back.n]);
    // From its hind or lower end on.
    { const V3 d = sub(AT(c.of, line.p[line.n - 1]).at, AT(c.of, line.p[0]).at); const bool up = fabsf(d.c[2]) > 0.8f * mostf(fabsf(d.c[0]), fabsf(d.c[1])), turn = up ? d.c[2] < 0.f : fabsf(d.c[1]) >= fabsf(d.c[0]) ? d.c[1] > 0.f : d.c[0] < 0.f;
      if (turn) for (size_t i = 0; i < line.n / 2; i++) { const uint32_t t = line.p[i]; line.p[i] = line.p[line.n - 1 - i]; line.p[line.n - 1 - i] = t; } }
    BonesRow trunk = {.name = "body", .on = NO_BONE, .middle = true};
    // Round the root the rings are balls about that, wherever in the thick of it that was: the line goes past there straight.
    const float ball = 0.9f * s->deep.p[root] * s->cell; bool before = false, after = false, seen_ = false;
    for (size_t i = 0; i < line.n; i++) { const Ring *r = &c.of.p[line.p[i]]; const bool in = (float)r->level * c.step < ball; seen_ |= in; before |= !in && !seen_; after |= !in && seen_; }
    for (size_t i = 0; i < line.n; i++) { Ring *r = &c.of.p[line.p[i]]; r->line = true; r->row = 0; if (before && after && (float)r->level * c.step < ball) continue; V3 p = r->at; if (b->alike) p.c[0] = b->mid; PUSH(m, trunk.at, p); PUSH(m, trunk.wide, r->wide); }
    if (trunk.at.n < 3 || len(sub(trunk.at.p[0], trunk.at.p[trunk.at.n - 1])) < 2.f * s->cell) {
        const V3 p = b->alike ? v3(b->mid, s->at.p[root].c[1], s->at.p[root].c[2]) : s->at.p[root]; const float w = mostf(s->deep.p[root], 1.f) * s->cell;
        trunk.at.n = trunk.wide.n = 0;
        PUSH(m, trunk.at, add(p, v3(0.f, 0.f, -0.4f * w))); PUSH(m, trunk.at, p); PUSH(m, trunk.at, add(p, v3(0.f, 0.f, 0.4f * w)));
        for (int i = 0; i < 3; i++) PUSH(m, trunk.wide, w);
    }
    eased(&trunk); bones_measure(m, &trunk);
    trunk.tip = trunk.at.p[trunk.at.n - 1];
    PUSH(m, b->rows, trunk);
    // ---- the limbs, the stoutest first, each from where it leaves what is there already
    Ends sorted = {0};
    for (size_t e = 0; e < ends.n; e++) { float all = 0.f; for (uint32_t r = ends.p[e]; r != NOWHERE; r = c.of.p[r].up) all += (float)c.of.p[r].many; PUSH(m, sorted, ((End){ends.p[e], all})); }
    if (sorted.n) qsort(sorted.p, sorted.n, sizeof *sorted.p, farther);
    for (size_t e = 0; e < sorted.n && !ask->only; e++) {
        Ids way = {0}; BonesRow o = {0}; const uint32_t end = sorted.p[e].ring; uint32_t r = end;
        for (; r != NOWHERE && AT(c.of, r).row == NOWHERE; r = c.of.p[r].up) PUSH(m, way, r);
        // The rings of a hollow body lie round nothing: they are no part of one limb of it.
        for (size_t i = 2; i < way.n; i++) {
            const Ring *x = &c.of.p[way.p[i]]; const float is = x->wide / s->cell;
            if (x->uses > 1 && deep_at(s, x->at) <= 0.f && (float)x->many < 0.35f * RING * 3.14159f * is * is) way.n = i;
        }
        if (way.n < 2 || (float)way.n * c.step < small) continue;
        o.on = r == NOWHERE ? 0 : c.of.p[r].row;
        o.stands = stands(&c, end, floor_, size);
        o.tip = s->at.p[c.of.p[end].tip];
        // What is cut off flat ends in one of its corners: it goes on straight there instead.
        {
            const size_t span = way.n < 4 ? 0 : (size_t)(1.5f * c.of.p[way.p[way.n / 2]].wide / c.step) + 2; float most_ = 0.f; size_t k = 0;
            for (size_t i = 0; i < way.n / 2 && i < 2 * span; i++) most_ = mostf(most_, c.of.p[way.p[i]].wide);
            while (k < span && k + 4 < way.n && c.of.p[way.p[k]].wide < 0.8f * most_) k++;
            if (k && k < span) {
                const V3 z = c.of.p[way.p[k]].at, d = unit(sub(z, c.of.p[way.p[k + 3]].at)), to = sub(o.tip, z);
                o.tip = add(z, mul(d, mostf(dot(to, d), 0.f)));
                for (size_t i = 0; i + k < way.n; i++) way.p[i] = way.p[i + k];
                way.n -= k;
            }
        }
        const BonesRow *on = &AT(b->rows, o.on); const V3 fork = r == NOWHERE ? c.of.p[way.p[way.n - 1]].at : c.of.p[r].at;
        o.from = bones_nearest(on, fork, 0.f, FLT_MAX, NULL);
        // Where another limb has hardly begun it is not that one it hangs on, but what both come from.
        while (o.on && o.from < 1.3f * AT(on->wide, 0) + 2.f * c.step) { o.on = on->on; on = &b->rows.p[o.on]; o.from = bones_nearest(on, fork, 0.f, FLT_MAX, NULL); }
        // It turns a little further in than where it parts.
        const Ring *q = &c.of.p[way.p[way.n - 1]]; V3s more = {0}; size_t out_ = way.n - 1;
        while (out_ > way.n / 2 && len(sub(c.of.p[way.p[out_]].at, q->at)) < 2.f * q->wide) out_--;
        size_t air = 0; const size_t looks = (size_t)(len(sub(fork, q->at)) / s->cell) + 1;
        for (size_t i = 0; i < looks; i++) air += deep_at(s, lerp(q->at, fork, (float)i / (float)looks)) <= 0.f;
        if (air > 3 && 2 * air > looks) more = walled(m, s, &c, way.p[way.n - 1]);
        else if (out_ < way.n - 1) more = inwards(m, s, on, q->at, unit(sub(q->at, c.of.p[way.p[out_]].at)), q->wide);
        // A leg turns in the hip, over where the two part: as far up as that is still well within.
        if (!more.n && o.stands && out_ < way.n - 1) {
            const V3 up = unit(sub(q->at, c.of.p[way.p[out_]].at)); float l = up.c[2] > 0.6f ? 1.5f * q->wide : 0.f; const float had = deep_at(s, q->at);
            while (l > s->cell && deep_at(s, add(q->at, mul(up, l))) < 0.6f * had) l -= s->cell;
            for (float x = s->cell; x < l; x += s->cell) PUSH(m, more, add(q->at, mul(up, x)));
        }
        if (more.n) o.from = bones_nearest(on, more.p[more.n - 1], 0.f, FLT_MAX, NULL);
        for (size_t i = more.n; i-- > 0;) if ((more.n - 1 - i) % 2 == 0) { PUSH(m, o.at, more.p[i]); PUSH(m, o.wide, q->wide); }
        const V3 in = sub(bones_along(on, o.from), q->at); const float l = len(in);
        if (!more.n) PUSH(m, o.at, add(q->at, mul(in, l > 1e-9f ? leastf(0.7f * q->wide, 0.45f * l) / l : 0.f)));
        if (!more.n) PUSH(m, o.wide, q->wide);
        for (size_t i = way.n; i-- > 0;) { Ring *x = &c.of.p[way.p[i]]; x->row = (uint32_t)b->rows.n; PUSH(m, o.at, x->at); PUSH(m, o.wide, x->wide); }
        PUSH(m, o.at, o.tip); PUSH(m, o.wide, o.wide.p[o.wide.n - 1]);
        eased(&o); bones_measure(m, &o);
        PUSH(m, b->rows, o);
    }
    return true;
}
