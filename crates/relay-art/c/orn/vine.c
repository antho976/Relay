#include "orn/in.h"

// A stem that grows over a panel in curls. Each curl is a circle that touches the one it grew from and turns the other way, so the
// stem goes from one into the next without a corner; the largest that still fits is grown first.
#define NONE UINT32_MAX
typedef struct {
    V2 c;
    float r;
    uint32_t from;       // which one it grew from, NONE for the first, and at which angle of that
    float a, turn;       // `turn`: 1 is to the left
    float last;          // how far round it goes to its last branch, at its full size
    int32_t cell[2];
    uint32_t next;       // the one put before it in the same slot of the room
} Curl;
LIST(Curl, Curls);
typedef struct { const Panel *panel; const Grow *g; bool half; float mid, side; Curls curls; Ids slots; } Room;

/// How large a circle here may be for the panel's edges alone.
static float edge(const Room *o, V2 p) {
    float d = panel_deep(o->panel, p) - o->g->rim;
    if (o->half) d = leastf(d, p.c[0] - o->mid);
    if (o->panel->ring) d = leastf(leastf(d, o->panel->hi.c[0] - p.c[0]), p.c[0] - o->panel->lo.c[0]);
    if (o->g->kept) d = leastf(d, len2(sub2(p, o->g->free)) - o->g->round);
    return d;
}
static int32_t cell_of(const Room *o, float x) { return int_f(floorf(x / o->side)); }
static uint32_t *slot_of(const Room *o, int32_t i, int32_t j) { return &AT(o->slots, ((uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u) & (uint32_t)(o->slots.n - 1)); }

static bool fits(const Room *o, V2 p, float r, uint32_t but) {
    if (edge(o, p) < r) return false;
    float far = r + o->g->most;
    int32_t a[2], b[2];
    for (int k = 0; k < 2; k++) { a[k] = cell_of(o, p.c[k] - far); b[k] = cell_of(o, p.c[k] + far); }
    for (int64_t i = a[0]; i <= b[0]; i++) for (int64_t j = a[1]; j <= b[1]; j++)
        for (uint32_t k = *slot_of(o, (int32_t)i, (int32_t)j); k != NONE; k = AT(o->curls, k).next) {
            const Curl *c = &AT(o->curls, k);
            if (k != but && c->cell[0] == i && c->cell[1] == j && len2(sub2(c->c, p)) < c->r + r) return false;
        }
    return true;
}

/// A curl that could be: by its size with a little chance in it.
typedef struct { float rank; uint32_t of; float a, r; } Could;
LIST(Could, Coulds);
static bool before(const Could *a, const Could *b) {
    if (rank(a->rank) != rank(b->rank)) return rank(a->rank) > rank(b->rank);
    return a->of != b->of ? a->of < b->of : rank(a->a) < rank(b->a);
}
static void heap_put(Mem *m, Coulds *h, Could c) {
    PUSH(m, *h, c);
    size_t i = h->n - 1;
    for (; i && before(&c, &AT(*h, (i - 1) / 2)); i = (i - 1) / 2) h->p[i] = h->p[(i - 1) / 2];
    h->p[i] = c;
}
static bool heap_take(Coulds *h, Could *out) {
    if (!h->n) return false;
    *out = h->p[0];
    Could c = h->p[--h->n];
    size_t i = 0, k;
    for (; (k = 2 * i + 1) < h->n; i = k) {
        if (k + 1 < h->n && before(&h->p[k + 1], &h->p[k])) k++;
        if (!before(&h->p[k], &c)) break;
        h->p[i] = h->p[k];
    }
    if (h->n) h->p[i] = c;
    return true;
}

/// The largest curl, `from` at most, that fits beside another at this angle; below 0 for none.
static float fit(const Room *o, uint32_t of, float a, float from, float least_) {
    const Curl *c = &AT(o->curls, of);
    for (float r = from; r >= least_; r *= 0.88f) if (fits(o, add2(c->c, mul2(way2(a), c->r + r)), r * 0.999f, of)) return r;
    return -1.f;
}

static float turned2(float x) { float r = fmodf(x, ORN_TAU); return r < 0.f ? r + ORN_TAU : r; }
/// Where the stem comes into a curl that grew from another.
static float start_of(const Curl *c) { return c->a + ORN_PI; }

static void grow(Mem *m, Room *o, Coulds *heap, Dice *dice, Curl one, float least_) {
    enum { ROUND = 28 };
    uint32_t i = (uint32_t)o->curls.n;
    for (int k = 0; k < 2; k++) one.cell[k] = cell_of(o, one.c.c[k]);
    uint32_t *slot = slot_of(o, one.cell[0], one.cell[1]);
    one.next = *slot;
    *slot = i;
    PUSH(m, o->curls, one);
    for (int k = 0; k < ROUND; k++) {
        float a = ((float)k + dice_roll(dice) * 0.8f) / (float)ROUND * ORN_TAU;
        float r = fit(o, i, a, o->g->most * dice_from(dice, 0.75f, 1.f), least_);
        if (r >= 0.f) heap_put(m, heap, (Could){r * dice_from(dice, 0.8f, 1.f), i, a, r});
    }
}

typedef struct { float r; V2 p; } Spot;
LIST(Spot, Spots);

/// How wide a curl's stem is.
static float stem(const Grow *g, float r) { return g->half * withinf(sqrtf(r / g->most), 0.5f, 1.f); }
/// `a` round from where its stem comes in, `r` from its middle.
static V2 round_at(const Curl *c, float start, float a, float r) { return add2(c->c, mul2(way2(start + a * c->turn), r)); }

static void curl_drawn(Mem *m, const Grow *g, const Curl *c, const Curl *up, bool half, Dice *dice, Strokes *out) {
    float w = stem(g, c->r), ring = c->r - g->gap / 2.f - w;
    if (ring <= w * 0.6f) { ink_dot(m, out, c->c, mostf(c->r - g->gap / 2.f, g->half * 0.5f)); return; }
    float start = up ? start_of(c) : half ? ORN_PI : dice_from(dice, 0.f, ORN_TAU);
    V2 p[11];
    if (up) {
        // From the curl it grew from, over the gap between them, in one bend.
        float uw = stem(g, up->r), ur = up->r - g->gap / 2.f - uw, d = withinf(c->r / up->r * 0.7f, 0.12f, 0.6f), e = 0.65f;
        V2 from = add2(up->c, mul2(way2(c->a - d * up->turn), ur)), to = round_at(c, start, e, ring);
        V2 df = mul2(left2(way2(c->a - d * up->turn)), up->turn), dt = mul2(left2(way2(start + e * c->turn)), c->turn);
        float l = len2(sub2(to, from)) * 1.1f;
        for (int i = 0; i <= 10; i++) {
            float t = (float)i / 10.f, t2 = t * t, t3 = t * t * t;
            p[i] = add2(add2(mul2(from, 2.f * t3 - 3.f * t2 + 1.f), mul2(df, l * (t3 - 2.f * t2 + t))), add2(mul2(to, 3.f * t2 - 2.f * t3), mul2(dt, l * (t3 - t2))));
        }
        ink_taper(m, out, p, 11, leastf(w, uw), w);
    } else if (half) {
        // The first two grow from one stem on the middle line.
        for (int i = 0; i <= 6; i++) p[i] = round_at(c, start, (float)i / 6.f * 0.7f - 0.05f, ring + (1.f - (float)i / 6.f) * (g->gap / 2.f + w));
        ink_taper(m, out, p, 7, w, w);
    }
    if (c->last > 0.8f) {
        size_t n = at_f(c->last * 7.f) + 2;
        Stroke s = {0};
        for (size_t i = 0; i <= n; i++) dab(m, &s, round_at(c, start, 0.6f + mostf(c->last - 0.7f, 0.f) * (float)i / (float)n, ring), w + (w * 0.6f - w) * (float)i / (float)n);
        ink_push(m, out, s);
    }
    // And in to its middle, with room between its turns.
    float turns = withinf(ring / (2.f * w + g->gap) * 0.62f, 0.55f, 2.1f), sweep = turns * ORN_TAU, bud = leastf(w * 1.55f, ring * 0.5f), end = bud * 1.05f;
    size_t n = at_f(sweep * 6.f) + 6;
    Stroke s = {0};
    for (size_t i = 0; i <= n; i++) {
        float t = (float)i / (float)n;
        dab(m, &s, round_at(c, start, 0.6f + sweep * t, ring + (end - ring) * powf(t, 0.85f)), w * (1.f - 0.4f * t));
    }
    ink_push(m, out, s);
    // In the middle a bud, and in a large one a flower.
    if (ring > g->half * 13.f) {
        float petal = mostf(ring * 0.17f, bud * 1.3f);
        for (int k = 0; k < 6; k++) {
            float a = start + (float)k / 6.f * ORN_TAU;
            ink_leaf(m, out, add2(c->c, mul2(way2(a), petal * 0.35f)), add2(c->c, mul2(way2(a), petal * 1.5f)), petal * 0.36f, 0.06f);
        }
        ink_dot(m, out, c->c, petal * 0.36f);
    } else ink_dot(m, out, c->c, bud);
    // Leaves on the outside of the turn, where it has the room of its own circle.
    if (g->leaves && ring > g->half * 9.f) {
        size_t many = 3 + at_f(ring / g->half / 9.f);
        for (size_t k = 0; k < many; k++) {
            float a = 1.1f + (leastf(sweep, ORN_TAU) - 1.6f) * (float)k / (float)many, t = (a - 0.6f) / sweep;
            float r = ring + (end - ring) * powf(t, 0.85f), l = leastf(ring * 0.36f, r * 0.6f);
            ink_leaf(m, out, round_at(c, start, a, r), round_at(c, start, a + l / r * 1.1f, r - l * 0.62f), w * 1.05f, 0.16f * -c->turn);
        }
    }
}

void vine_grow(Mem *mem, const Panel *panel, const Grow *g, Strokes *out) {
    enum { MOST_CURLS = 2500, SLOTS = 4096 };
    Mem own;
    mem_open(&own);
    Dice dice = dice_new(g->seed);
    float least_ = mostf(g->half * 2.6f + g->gap, g->most * 0.12f);
    bool half = panel->even;
    Room o = {.panel = panel, .g = g, .half = half, .mid = panel_mid(panel), .side = g->most * 2.f};
    SIZED(&own, o.slots, SLOTS);
    FILL(o.slots, NONE);
    // Where it starts: the roomiest places first, those by the middle line and low down before others.
    V2 size = sub2(panel->hi, panel->lo);
    float step = mostf(g->most * 0.4f, mostf(size.c[0], size.c[1]) / 120.f);
    size_t n[2];
    for (int k = 0; k < 2; k++) n[k] = at_f(size.c[k] / step) + 1;
    Spots seeds = {0};
    Keyeds order = {0}, spare = {0};
    for (size_t j = 0; j <= n[1]; j++) for (size_t i = 0; i <= n[0]; i++) {
        V2 p = v2(panel->lo.c[0] + (float)i * step, panel->lo.c[1] + (float)j * step);
        float r = leastf(edge(&o, p), g->most);
        if (r < least_) continue;
        // One that touches the middle line meets its twin there.
        if (half && p.c[0] - o.mid < g->most * 1.4f) { p.c[0] = o.mid + r; r = leastf(edge(&o, p), r); }
        if (r < least_) continue;
        float s = r / g->most - (p.c[1] - panel->lo.c[1]) / size.c[1] * 0.25f - fabsf(p.c[0] - o.mid) / size.c[0] * 0.5f;
        PUSH(&own, order, (Keyed){~rising(s), (uint32_t)seeds.n});
        PUSH(&own, seeds, (Spot){r, p});
    }
    sort_keyed(&own, &order, &spare, 1);
    Coulds heap = {0};
    for (size_t s = 0; s < order.n; s++) {
        Spot at = AT(seeds, order.p[s].v);
        if (o.curls.n > MOST_CURLS) break;
        if (!fits(&o, at.p, at.r * 0.999f, NONE)) continue;
        float turn = half || dice_roll(&dice) > 0.5f ? 1.f : -1.f;
        grow(&own, &o, &heap, &dice, (Curl){.c = at.p, .r = at.r, .from = NONE, .turn = turn}, least_);
        for (Could c; heap_take(&heap, &c);) {
            if (o.curls.n > MOST_CURLS) break;
            // Something may stand there by now.
            float r = fit(&o, c.of, c.a, c.r, least_);
            if (r < 0.f) continue;
            if (r < c.r * 0.97f) { heap_put(&own, &heap, (Could){r * 0.9f, c.of, c.a, r}); continue; }
            Curl up = AT(o.curls, c.of);
            grow(&own, &o, &heap, &dice, (Curl){.c = add2(up.c, mul2(way2(c.a), up.r + r)), .r = r, .from = c.of, .a = c.a, .turn = -up.turn}, least_);
        }
    }
    // As far round as each one's last branch. Of the first ones, whose start is by chance, that is told below.
    size_t first = out->n;
    Ids kids = {0}, was = {0};     // each curl's first branch, and each branch's next one of the same curl
    SIZED(&own, kids, o.curls.n); SIZED(&own, was, o.curls.n);
    FILL(kids, NONE); FILL(was, NONE);
    for (size_t i = 0; i < o.curls.n; i++) if (o.curls.p[i].from != NONE) { was.p[i] = AT(kids, o.curls.p[i].from); kids.p[o.curls.p[i].from] = (uint32_t)i; }
    for (size_t i = 0; i < o.curls.n; i++) {
        Curl *c = &o.curls.p[i];
        const Curl *up = c->from == NONE ? NULL : &AT(o.curls, c->from);
        // The chance is thrown where the start is asked for, and only by one that is no dot: looked at first, thrown there.
        Dice peek = dice;
        float start = up ? start_of(c) : half ? ORN_PI : dice_from(&peek, 0.f, ORN_TAU);
        c->last = 0.f;
        for (uint32_t k = AT(kids, i); k != NONE; k = AT(was, k)) {
            float a = turned2((AT(o.curls, k).a - start) * c->turn);
            if (a < ORN_TAU * 0.92f) c->last = mostf(c->last, a);
        }
        curl_drawn(mem, g, c, up, half, &dice, out);
    }
    if (half) ink_twins(mem, out, first, o.mid);
    mem_close(&own);
}

typedef struct { const Drawn *d; const Panel *panel; const Grow *g; float least; Mem *m; Spots spots; } Looking;

/// Places that are nowhere farther from a line than here, with that distance.
static void look(Looking *l) {
    const Drawn *d = l->d;
    size_t w = d->n[0], h = d->n[1];
    float mid = panel_mid(l->panel);
    for (size_t y = 1; y + 1 < h; y++) for (size_t x = 1; x + 1 < w; x++) {
        size_t i = y * w + x;
        float v = AT(d->off, i);
        if (v < l->least || AT(d->off, i - 1) > v || AT(d->off, i + 1) >= v || AT(d->off, i - w) > v || AT(d->off, i + w) >= v) continue;
        V2 p = add2(d->lo, v2((float)x * d->cell, (float)y * d->cell));
        // Its left half is its right half turned over.
        if (l->panel->even && p.c[0] < mid - d->cell) continue;
        if (panel_deep(l->panel, p) - l->g->rim > l->g->half * 0.6f && (!l->g->kept || len2(sub2(p, l->g->free)) > l->g->round)) PUSH(l->m, l->spots, (Spot){v, p});
    }
}

/// Which way a distance grows.
static V2 rise(const Drawn *d, V2 q, float e, float more) {
    float x = ink_off(d, v2(q.c[0] + e, q.c[1])) - ink_off(d, v2(q.c[0] - e, q.c[1]));
    return v2(x + more, ink_off(d, v2(q.c[0], q.c[1] + e)) - ink_off(d, v2(q.c[0], q.c[1] - e)));
}

void vine_fill(Mem *mem, Drawn *d, const Panel *panel, const Grow *g, Strokes *out, unsigned threads) {
    Mem own;
    mem_open(&own);
    float mid = panel_mid(panel);
    Looking l = {.d = d, .panel = panel, .g = g, .least = g->half * 1.1f + g->gap, .m = &own};
    look(&l);
    // The largest first; of like ones by where they are.
    Keyeds order = {0}, spare = {0};
    SIZED(&own, order, l.spots.n);
    for (size_t i = 0; i < l.spots.n; i++) order.p[i] = (Keyed){(uint64_t)rising(l.spots.p[i].p.c[0]) << 32 | rising(l.spots.p[i].p.c[1]), (uint32_t)i};
    sort_keyed(&own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) order.p[i].key = ~rising(AT(l.spots, order.p[i].v).r);
    sort_keyed(&own, &order, &spare, 1);
    Spots had = {0};
    Strokes made = {0};
    for (size_t i = 0; i < order.n; i++) {
        float v = AT(l.spots, order.p[i].v).r;
        V2 p = l.spots.p[order.p[i].v].p;
        // On the middle line it stands on it.
        if (panel->even && p.c[0] - mid < v * 0.8f) p.c[0] = mid;
        bool taken = false;
        for (size_t k = 0; k < had.n && !taken; k++) taken = len2(sub2(had.p[k].p, p)) < had.p[k].r + v * 0.6f;
        if (taken) continue;
        PUSH(&own, had, (Spot){v, p});
        float r = leastf(leastf(v - g->gap, panel_deep(panel, p) - g->rim), g->half * 2.4f);
        if (v < g->half * 3.f + g->gap || (panel->even && p.c[0] == mid)) { ink_dot(mem, &made, p, r); continue; }
        // From the nearest line away into the room.
        float e = d->cell * 2.f;
        V2 up = unit2(rise(d, p, e, 1e-6f)), q = p;
        for (int k = 0; k < 24; k++) {
            float s = ink_off(d, q);
            if (s <= 0.f) break;
            V2 f = rise(d, q, e, 0.f);
            q = sub2(q, mul2(len2(f) > 1e-7f ? unit2(f) : up, mostf(s, d->cell)));
        }
        ink_leaf(mem, &made, q, add2(p, mul2(unit2(sub2(p, q)), r * 0.7f)), mostf(r, g->half * 0.8f), 0.12f);
    }
    if (panel->even) ink_twins(mem, &made, 0, mid);
    ink_draw(d, &made, g->half, 0.f, threads);
    for (size_t i = 0; i < made.n; i++) ink_push(mem, out, made.p[i]);
    mem_close(&own);
}
