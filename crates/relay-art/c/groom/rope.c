// Hairs woven or twisted to one rope: dreadlocks, a plait, rows along the skull, as tubes with their skin unrolled for a picture. Of src/groom/cards.rs.
#include "groom/strip.h"
#include "base/sort.h"

typedef struct { uint32_t id; size_t guide; int third; } Led;    // third: which of a plait's three, -1 where it is one
LIST(Led, Leds);
typedef struct { Mem *m; const Groom *g; const GroomPosed *p; const GroomStrands *few; size_t sides; Leds made; GroomHeaps hairs; Ids place; GroomRopes out; } Roping;
/// A rope each guide; or all of one row, of one band.
static uint32_t rope_of(const Groom *g, size_t guide) {
    return g->style.plait == 0.f ? (uint32_t)guide : g->style.comb.is == COMB_KNOT ? AT(g->side, guide) % GROOM_WISP / 10 : AT(g->side, guide);
}
static void rope_one(const Roping *a, Mem *own, size_t which) {
    const Groom *g = a->g;
    const GroomPosed *p = a->p;
    const GroomStrands *few = a->few;
    const RStyle *s = &g->style;
    const Led *led = &AT(a->made, which);
    const size_t sides = a->sides, guide = led->guide;
    const uint32_t heap = AT(a->place, which);
    if (heap == UINT32_MAX) return;
    const bool knot = s->comb.is == COMB_KNOT;
    const float cm = g->cm, tie = AT(g->tie, guide).c[0], row = AT(g->tie, guide).c[1], all = AT(g->tie, guide).c[2], from = knot ? tie : 0.f;
    const V3 *line_ = SPAN(p->at, guide * p->n, p->n);
#define FAR(u) (((u) - from) * all + row)
#define ALONG(j) (from + (1.f - from) * (float)(j) / (float)(steps - 1))
    const float ends[2] = {FAR(from), FAR(1.f)};
    const size_t steps = place((double)withinf((ends[1] - ends[0]) / (0.35f * cm), 8.f, 220.f));
    GroomRope r = {.sides = sides, .guide = guide, .span = {from, 1.f}, .is = true};
    SIZED(a->m, r.line, steps);
    SIZED(a->m, r.side, steps);
    SIZED(a->m, r.up, steps);
    SIZED(a->m, r.round, steps * sides);
    V3s ways = {0};
    SIZED(own, ways, steps);
    for (size_t j = 0; j < steps; j++) AT(r.line, j) = line_at(line_, p->n, 1.f, ALONG(j));
    groom_smooth(r.line.p, steps, 1);
    for (size_t j = 0; j < steps; j++) AT(ways, j) = way_of(r.line.p, j, steps);
    for (size_t j = 0; j < steps; j++) {
        Along x = along_of(ALONG(j), p->n);
        const V4 *u = SPAN(p->ground, guide * p->n + x.k, 2);
        V3 up;
        for (int c = 0; c < 3; c++) up.c[c] = mix(u[0].c[c], u[1].c[c], x.t);
        AT(r.up, j) = unit(flat_on(up, AT(ways, j)));
        AT(r.side, j) = cross(AT(r.up, j), AT(ways, j));
    }
    if (led->third >= 0) {
        for (size_t j = 0; j < steps; j++) {
            float u = ALONG(j);
            V2 o = groom_across(s, FAR(u) / cm, (1.f - u) * all / cm, 0.f, 0.f, (float)led->third, v3(0.f, 0.f, 0.f));
            AT(r.line, j) = add(AT(r.line, j), add(mul(AT(r.side, j), o.c[0] * cm), mul(AT(r.up, j), o.c[1] * cm)));
        }
        for (size_t j = 0; j < steps; j++) AT(ways, j) = way_of(r.line.p, j, steps);
        for (size_t j = 0; j < steps; j++) { AT(r.up, j) = unit(flat_on(AT(r.up, j), AT(ways, j))); AT(r.side, j) = cross(AT(r.up, j), AT(ways, j)); }
    }
    const uint32_t *in = heap_at(&a->hairs, heap);
    // Room for all there can be at once: what is not used of it is never touched, and a list that grows is there twice meanwhile.
    r.at.p = mem_grow(a->m, NULL, &r.at.cap, heap_n(&a->hairs, heap) * few->n, sizeof *r.at.p);
    for (size_t h = 0, n = heap_n(&a->hairs, heap); h < n; h++) {
        const uint32_t k = in[h], i = AT(few->which, k);
        if (led->third >= 0 && floorf(luck_of(g->seed, i, 43) * 3.f) != (float)led->third) continue;
        PUSH(a->m, r.hairs, k);
        PUSH(a->m, r.from, (uint32_t)r.at.n);
        const float end = groom_whole(g, i);
        V3 t = {{0.f, 0.f, 0.f}};
        for (int c = 0; c < 3; c++) t = add(t, mul(AT(g->tie, AT(g->roots, i).by[c]), AT(g->roots, i).w[c]));
        const V3 *hair = SPAN(few->at, k * few->n, few->n);
        for (size_t j = 0; j < few->n; j++) {
            float u = end * (float)j / (float)(few->n - 1), f = (u - (knot ? t.c[0] : 0.f)) * t.c[2] + t.c[1], v = (f - ends[0]) / (ends[1] - ends[0]);
            if (!(v >= 0.f && v <= 1.f)) continue;
            Along x = along_of(v, steps);
            V3 d = sub(hair[j], lerp(AT(r.line, x.k), AT(r.line, x.k + 1), x.t));
            float across = dot(d, lerp(AT(r.side, x.k), AT(r.side, x.k + 1), x.t)), up = dot(d, lerp(AT(r.up, x.k), AT(r.up, x.k + 1), x.t));
            PUSH(a->m, r.at, (GroomRopeAt){atan2f(up, across) / TAU_, v, hypotf(across, up)});
        }
    }
    PUSH(a->m, r.from, (uint32_t)r.at.n);
    // How far it is out at each point, all round.
    for (size_t h = 0; h < r.at.n; h++) {
        const GroomRopeAt *q = &AT(r.at, h);
        size_t j = place((double)roundf(q->v * (float)(steps - 1))), k = (size_t)rest(to_i32(roundf(q->round * (float)sides)), (int32_t)sides);
        if (q->out < 2.2f * s->rope * cm) { float *o = &AT(r.round, j * sides + k); *o = mostf(*o, q->out); }
    }
    // Where few hairs were looked at, as its neighbours have it.
    const float usual = (groom_woven(g) ? 0.36f : 0.8f) * s->rope * cm;
    Floats was = {0};
    SIZED(own, was, r.round.n);
    for (int t = 0; t < 2; t++) {
        copy(was.p, r.round.p, was.n * sizeof(float));
#define WAS(j, k) AT(was, (j) * sides + (k))
        for (size_t j = 0; j < steps; j++) for (size_t k = 0; k < sides; k++) {
            float most_ = (WAS(j, (k + 1) % sides) + WAS(j, (k + sides - 1) % sides) + WAS(most_of(j, 1) - 1, k) + WAS(least_of(j + 1, steps - 1), k)) / 4.f;
            AT(r.round, j * sides + k) = WAS(j, k) <= 0.f ? most_ : 0.6f * WAS(j, k) + 0.4f * most_;
        }
    }
    for (size_t i = 0; i < r.round.n; i++) AT(r.round, i) = mostf(0.94f * AT(r.round, i), 0.25f * usual);
    AT(a->out, which) = r;
}
static void rope_some(void *of, size_t from, size_t to) {
    for (size_t k = from; k < to; k++) {
        Mem own;
        mem_open(&own);
        rope_one(of, &own, k);
        mem_close(&own);
    }
}
GroomRopes groom_ropes(Mem *m, const Groom *g, const GroomPosed *p, const GroomStrands *few, size_t sides, unsigned threads) {
    Mem own;
    mem_open(&own);
    const bool knot = g->style.comb.is == COMB_KNOT;
    // By the guide that is longest in it: the first of those as long.
    Map3 at = {0};
    LIST(Led, Leds_);
    Leds_ led = {0};
    Floats long_ = {0};
    for (size_t i = 0; i < g->tie.n; i++) {
        const float *t = AT(g->tie, i).c;
        if (knot && !(t[0] < 1.f)) continue;
        const float l = knot ? (1.f - t[0]) * t[2] : g->style.plait > 0.f ? -t[1] : t[2];
        const uint32_t id = rope_of(g, i), had = map_get(&at, id, 0, 0);
        if (had == UINT32_MAX) {
            map_set(&own, &at, id, 0, 0, (uint32_t)led.n);
            PUSH(&own, led, (Led){id, i, -1});
            PUSH(&own, long_, l);
        } else if (l > AT(long_, had)) { AT(long_, had) = l; AT(led, had).guide = i; }
    }
    Ids to = {0};
    for (size_t k = 0; k < few->which.n; k++) {
        const GroomRoot *r = &AT(g->roots, AT(few->which, k));
        PUSH(&own, to, r->loose ? UINT32_MAX : map_get(&at, rope_of(g, r->by[0]), 0, 0));
    }
    Roping a = {.m = m, .g = g, .p = p, .few = few, .sides = sides, .hairs = groom_heaps(&own, to, led.n)};
    Keyeds order = {0}, spare = {0};
    for (uint32_t i = 0; i < led.n; i++) PUSH(&own, order, (Keyed){AT(led, i).id, i});
    sort_keyed(&own, &order, &spare, 1);
    // A plait that hangs is three ropes that go over and under each other, not one with a picture of that on it.
    const bool thirds = groom_woven(g);
    for (size_t i = 0; i < order.n; i++) for (int t = thirds ? 0 : -1; t < (thirds ? 3 : 0); t++) {
        const uint32_t k = AT(order, i).v;
        Led l = AT(led, k);
        l.third = t;
        PUSH(&own, a.made, l);
        PUSH(&own, a.place, heap_n(&a.hairs, k) ? k : UINT32_MAX);
    }
    SIZED(&own, a.out, a.made.n);
    share(a.made.n, 1, threads, rope_some, &a);
    GroomRopes out = {0};
    for (size_t i = 0; i < a.out.n; i++) if (AT(a.out, i).is) PUSH(m, out, AT(a.out, i));
    mem_close(&own);
    return out;
}

// ---- a rope's skin unrolled
static float surface(const GroomRope *r, float a, float v) {
    const size_t n = r->line.n, sides = r->sides;
    const float y = remf(a, 1.f) * (float)sides;
    const Along x = along_of(v, n);
    const size_t k = place((double)y) % sides, next = (k + 1) % sides;
    const float *row = SPAN(r->round, x.k * sides, 2 * sides);
    return mix(mix(row[k], row[next], fract(y)), mix(row[sides + k], row[sides + next], fract(y)), x.t);
}
typedef struct { float deep; uint32_t i; GroomRopeAt a, b; uint32_t at; } Bit;
LIST(Bit, Bits);
static int deeper(const void *x, const void *y) {
    const Bit *a = x, *b = y;
    if (rank(a->deep) != rank(b->deep)) return rank(a->deep) < rank(b->deep) ? -1 : 1;
    if (a->i != b->i) return a->i < b->i ? -1 : 1;
    if (rank(a->a.v) != rank(b->a.v)) return rank(a->a.v) < rank(b->a.v) ? -1 : 1;
    return a->at < b->at ? -1 : a->at > b->at;
}
GroomSheet groom_unrolled(Mem *m, const Groom *g, const GroomRope *r, const GroomStrands *s, size_t wide_, size_t high) {
    GroomSheet out = groom_sheet_new(m, wide_, high);
    const float w = (float)wide_, h = (float)high;
    float round = -0.f;
    for (size_t i = 0; i < r->round.n; i++) round += AT(r->round, i);
    out.long_ = groom_long(r->line.p, r->line.n) / h / mostf(TAU_ * round / (float)r->round.n / w, 1e-9f);
    Mem own;
    mem_open(&own);
    // Piece by piece, the deepest first: a hair of a plait is now under and now over.
    Bits parts = {0};
    parts.p = mem_grow(&own, NULL, &parts.cap, r->at.n, sizeof *parts.p);
    for (size_t k = 0; k < r->hairs.n; k++) for (size_t j = AT(r->from, k); j + 1 < AT(r->from, k + 1); j++) {
        GroomRopeAt a = AT(r->at, j), b = AT(r->at, j + 1);
        b.round = a.round + remf(b.round - a.round + 0.5f, 1.f) - 0.5f;
        if (fabsf(b.round - a.round) > 0.2f) continue;
        float deep = 0.5f * (a.out / surface(r, a.round, a.v) + b.out / surface(r, b.round, b.v));
        if (deep > 0.35f) PUSH(&own, parts, (Bit){deep, AT(s->which, AT(r->hairs, k)), a, b, (uint32_t)parts.n});
    }
    if (parts.n) qsort(parts.p, parts.n, sizeof(Bit), deeper);
    V3 glow;
    GroomTint first = groom_tinted(&g->look, g->seed, 0, 0);
    groom_sheet_ground(&out, groom_look_at(&g->look, &first, 0.5f, &glow), 0.35f);
    const float rough = groom_rough(g) * 1.15f;
    for (size_t i = 0; i < parts.n; i++) {
        const Bit *q = &AT(parts, i);
        GroomTint tint = groom_tint(g, q->i);
        GroomInk ink = {.light = mix(0.18f, 1.f, ease((q->deep - 0.45f) / 0.6f)), .id = luck_of(g->seed, q->i, 93), .rough = rough};
        ink.color = groom_look_at(&g->look, &tint, 0.5f * (q->a.v + q->b.v), &ink.glow);
        for (int t = -1; t <= 1; t++) {
            V2 a = {{(q->a.round + (float)t) * w, q->a.v * h}}, b = {{(q->b.round + (float)t) * w, q->b.v * h}};
            if (mostf(a.c[0], b.c[0]) > -2.f && leastf(a.c[0], b.c[0]) < w + 2.f) groom_sheet_line(&out, a, b, 0.75f, 0.9f, &ink);
        }
    }
    mem_close(&own);
    groom_sheet_fill(&out);
    return out;
}
