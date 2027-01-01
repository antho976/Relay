// What of a coat lies on the skin itself: its colour, and down so small that no strip has it, painted. Where the first strip stands the skin is of the coat's colour already, and
// nobody sees where strips begin. The other side makes pictures of it (undercoat() of relay_art.py).
#include <float.h>
#include "door/door.h"
#include "groom/edge.h"
#include "groom/strip.h"
#include "tex/noise.h"

#define CELL_ 1e-3f                                             /* metres: a piece of a hair is in all of these that it touches */
#define BIT_ 9e-4f
#define DOWN_ 2.6e6                                             /* so many on a m2 */
enum { MOST_DOWN = 2500000, SLAB_ = 2000000 };                   /* SLAB_: of so many places one slab of the skin is made by itself, and its down given back: all of it at once is 2 GB */
/// The coat by the points of the skin it grows on.
/// over: how wide the coat thins out, in it; past: how far what is painted goes beyond it.
typedef struct { const Mesh *skin; Floats length, in, over, past, dense; V3s root, tip, lie; } Coat;
/// A piece of a hair, seen from out of the skin: from its middle so far each way along `way`; u: how far along the hair; high: which of those that cross lies on top.
typedef struct { V3 at, way, root, tip; float half, u, high, wide; } Bit;
LIST(Bit, Bits);
/// A slab of space across one of its three ways, from `lo` on and up to `hi`.
typedef struct { int k; float lo, hi; } Slab;
typedef struct { const Coat *c; const Bvh *tree; const V3s *face; const Bits *pieces; const Ids *of; const GroomCells *cells; const ImportArray *at, *out; float px; Slab in; Floats much, high; Flags hue; } Work;

static float at_f(const Floats *l, const uint32_t *k, V3 on) { return AT(*l, k[0]) * on.c[0] + AT(*l, k[1]) * on.c[1] + AT(*l, k[2]) * on.c[2]; }
static V3 at_v(const V3s *l, const uint32_t *k, V3 on) { return add(add(mul(AT(*l, k[0]), on.c[0]), mul(AT(*l, k[1]), on.c[1])), mul(AT(*l, k[2]), on.c[2])); }
/// How much of the coat is on the skin there: 0 where nothing is, 1 where it stands as it was said.
static float covers(const Coat *c, const uint32_t *k, V3 on, float *in) {
    const float past = mostf(at_f(&c->past, k, on), 1e-4f), wide_ = past + mostf(0.5f * at_f(&c->over, k, on), 0.01f);
    bool none = true, all = true;
    for (int q = 0; q < 3; q++) { const float x = AT(c->in, k[q]); none &= AT(c->length, k[q]) <= 0.f; all &= x >= EDGE_FAR; }
    // Thin hair colours the skin as little as it hides it.
    const float hides = c->dense.n ? withinf(at_f(&c->dense, k, on), 0.f, 1.f) : 1.f;
    if (all) { *in = none ? -EDGE_FAR : EDGE_FAR; return none ? 0.f : hides; }
    // Beside a triangle that knows of an end one that is too far to know it: that far in, or that far out.
    float d = 0.f;
    for (int q = 0; q < 3; q++) { const float x = AT(c->in, k[q]); d += on.c[q] * (x >= EDGE_FAR ? AT(c->length, k[q]) > 0.f ? 0.06f : -0.06f : x); }
    *in = d;
    // Frayed, as hair ends: here it goes further, there less.
    const V3 p = at_v(&c->skin->at, k, on);
    const float frayed = 0.5f * noise_smooth(mul(p, 1.f / 0.012f), 73, (Wrap){{0, 0, 0}}) + 0.3f * noise_smooth(mul(p, 1.f / 0.004f), 74, (Wrap){{0, 0, 0}});
    return withinf((d + past * (1.f + 0.7f * frayed)) / wide_, 0.f, 1.f) * hides;
}
/// A row of three, read where it lies: of a picture of 4096 there are 16 million, and a copy of each is half a GB.
static V3 row_of(const ImportArray *a, size_t i) { return v3((float)import_at(a, i, 0, 0), (float)import_at(a, i, 0, 1), (float)import_at(a, i, 0, 2)); }
static void under_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const Coat *c = w->c;
    for (size_t i = from; i < to; i++) {
        const V3 p = row_of(w->at, i);
        Near n;
        if (!(p.c[w->in.k] >= w->in.lo && p.c[w->in.k] < w->in.hi)) continue;
        if (!bvh_nearest(w->tree, p, 0.012f, &n)) continue;
        const uint32_t *k = SPAN(c->skin->corners, (size_t)n.tri * 3, 3);
        const Tri3 t = {{AT(c->skin->at, k[0]), AT(c->skin->at, k[1]), AT(c->skin->at, k[2])}};
        const V3 on = door_shares(&t, n.at), out = AT(*w->face, n.tri);
        if (w->out && dot(out, row_of(w->out, i)) < 0.f) continue;          // the inside of a cheek
        float in;
        const float is = covers(c, k, on, &in);
        if (!(is > 0.f)) continue;
        const V3 root = at_v(&c->root, k, on), tip = at_v(&c->tip, k, on);
        // Deep under a coat it is dark; where that runs out the light is on it.
        // Beyond it single hairs lie on the skin and no colour, or it is a smear; and short hair is thin, the skin is seen through it.
        const float tint = ease((is - 0.4f) / 0.6f) * mix(0.55f, 0.92f, ease(at_f(&c->length, k, on) / 0.012f));
        V3 hue = lerp(root, tip, mix(0.8f, 0.3f, ease((is - 0.7f) / 0.3f)));
        // Under long hair what is seen of it is seen down a gap.
        hue = mul(hue, mix(1.f, 0.45f, ease((in - 0.01f) / 0.02f) * ease((at_f(&c->length, k, on) - 0.025f) / 0.03f)));
        float much = tint, high = 0.f, best = -1.f;
        int32_t key[3];
        // The coat may grow on a coarser skin than is painted: the down is looked for on that.
        cell_key(n.at, CELL_, key);
        const uint32_t cell = map_get(&w->cells->at, (uint32_t)key[0], (uint32_t)key[1], (uint32_t)key[2]);
        if (cell != UINT32_MAX) {
            const uint32_t *some = heap_at(&w->cells->in, cell);
            for (size_t q = 0, many = heap_n(&w->cells->in, cell); q < many; q++) {
                const Bit *x = &AT(*w->pieces, AT(*w->of, some[q]));
                V3 d = sub(n.at, x->at);
                d = sub(d, mul(out, dot(d, out)));
                const float along = dot(d, x->way), past = mostf(fabsf(along) - x->half, 0.f), side = sqrtf(mostf(dot(d, d) - along * along, 0.f) + past * past), wide = mostf(x->wide * (1.f - 0.6f * x->u), 0.6f * w->px);
                // Thinner than a pixel it is a paler line as wide as one.
                const float lit = withinf(1.4f - side / wide, 0.f, 1.f) * withinf(x->wide * (1.f - 0.5f * x->u) / wide * 1.6f, 0.7f * (1.f - 0.6f * x->u), 1.f);
                if (!(lit > 0.02f) || lit * (0.4f + x->high) < best) continue;
                best = lit * (0.4f + x->high);
                hue = lerp(hue, mul(lerp(x->root, x->tip, mix(0.8f, 1.f, x->u)), mix(0.8f, 1.35f, x->high)), lit);
                much = mostf(tint, lit);
                high = 1.1e-4f * lit * (0.5f + 0.5f * x->high);
            }
        }
        AT(w->much, i) = much;
        AT(w->high, i) = high;
        for (int q = 0; q < 3; q++) {
            const float x = withinf(hue.c[q], 0.f, 1.f);
            AT(w->hue, i * 3 + (size_t)q) = (uint8_t)(255.f * (x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - 0.055f) + 0.5f);
        }
    }
}
/// How far beside a slab down still reaches a place in it: as far as a place may be off the skin, and one as long as they get.
#define BESIDE_ 0.026f
/// Down in a slab, of what there is over all the skin where the coat runs out, and under short hair: finer and further apart the further out.
static void down(Mem *m, const Coat *c, const V3s *face, uint32_t seed, float px, Slab in_, Bits *out) {
    const size_t many = c->skin->corners.n / 3;
    // Where a pixel is wider than a hair each is drawn as wide as one: as many as there are would be paint.
    const double most_ = DOWN_ * (double)leastf(1.6e-4f / px, 1.f);
    double all = 0.;
    for (int turn = 0; turn < 2; turn++) {
        const double each = turn ? most_ * least(1., (double)MOST_DOWN / most(all * most_, 1.)) : 0.;
        double owed = 0.;
        for (size_t t = 0; t < many; t++) {
            const uint32_t *k = SPAN(c->skin->corners, t * 3, 3);
            const Tri3 x = {{AT(c->skin->at, k[0]), AT(c->skin->at, k[1]), AT(c->skin->at, k[2])}};
            const V3 mid = v3(1.f / 3.f, 1.f / 3.f, 1.f / 3.f), up = AT(*face, t);
            float in, is = 0.f, long_ = at_f(&c->length, k, mid);
            for (int q = 0; q < 3; q++) is = mostf(is, covers(c, k, v3(q == 0, q == 1, q == 2), &in));
            (void)covers(c, k, mid, &in);
            if (!(is > 0.f) || (in > 1.5f * at_f(&c->over, k, mid) + 0.004f && long_ > 0.015f)) continue;
            const double area = (double)len(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))) / 2.;
            // What strips hide needs few; what is seen at the rim all of them.
            const double area_ = in < mostf(1.2f * at_f(&c->over, k, mid), 0.012f) ? area : 0.12 * area;
            if (!turn) { all += area_; continue; }
            owed += area_ * each;
            const int z = in_.k;
            if (mostf(mostf(x.p[0].c[z], x.p[1].c[z]), x.p[2].c[z]) < in_.lo - BESIDE_ || leastf(leastf(x.p[0].c[z], x.p[1].c[z]), x.p[2].c[z]) > in_.hi + BESIDE_) { while (owed >= 1.) owed -= 1.; continue; }
            for (uint32_t i = 0; owed >= 1.; i++, owed -= 1.) {
                const uint32_t id = (uint32_t)t;
#define OWN(n) luck_of(seed + 7 * i, id, n)
                float a = OWN(1), b = OWN(2);
                if (a + b > 1.f) { a = 1.f - a; b = 1.f - b; }
                const V3 on = v3(1.f - a - b, a, b);
                const float here = covers(c, k, on, &in);
                if (OWN(3) > powf(here, 1.7f)) continue;
                V3 way = c->lie.n ? at_v(&c->lie, k, on) : v3(0.f, 0.f, -1.f);
                way = flat_on(way, up);
                if (len(way) < 1e-3f) way = flat_on(v3(0.31f, 0.2f, -0.9f), up);
                if (len(way) < 1e-3f) way = flat_on(v3(1.f, 0.f, 0.f), up);
                way = unit(way);
                V3 side = cross(up, way), p = add(add(mul(x.p[0], on.c[0]), mul(x.p[1], on.c[1])), mul(x.p[2], on.c[2]));
                way = unit(add(way, mul(side, 0.9f * (OWN(4) + OWN(5) - 1.f))));
                side = cross(up, way);
                const float far = mix(0.0025f, 0.0065f, here) * mix(0.6f, 1.4f, OWN(6)), bend = 0.8f * (OWN(7) - 0.5f), wide = 0.5f * mix(6e-5f, 1e-4f, here), high = OWN(8);
                const V3 root = at_v(&c->root, k, on), tip = at_v(&c->tip, k, on);
#undef OWN
                const int steps = (int)between(place((double)(far / BIT_)) + 1, 1, 12);
                const float step = far / (float)steps;
                for (int s = 0; s < steps; s++) {
                    const float u = ((float)s + 0.5f) / (float)steps;
                    const V3 now = unit(add(way, mul(side, bend * u)));
                    PUSH(m, *out, ((Bit){add(p, mul(now, 0.5f * step)), now, root, tip, 0.5f * step, u, high, wide}));
                    p = add(p, mul(now, step));
                }
            }
        }
    }
}
/// The first file: the skin `v` `f` with `length` `lie` `root` `tip` as they were said to coat, and its `edge_in` `edge_over`. The second: `at` (n, 3), places on a skin over it, and `out` (n, 3), its ways out there.
/// px: how far those are apart, metres; past: how far down goes beyond the coat, as coat has it where that is not said. Gives `much`, `hue` and `high` of each.
const char *door_under(Door *d) {
    Mem *m = d->m;
    const DoorIn *of = &d->in.p[0];
    const size_t n = of->mesh.at.n;
    const double px = door_real(d, "px", 2e-4), past = door_real(d, "past", 0.);
    if (!(px > 0. && px < 1.)) return "px is how far the places are from each other, metres";
    if (!(past >= 0. && past <= 0.3)) return jot_fmt(m, "past is how far it goes over the bare skin, 0 to 0.3 metres, not %g", past);
    Coat c = {.skin = &of->mesh};
    const char *why = NULL;
    const struct { const char *name; Floats *to; } F[] = {{"length", &c.length}, {"edge_in", &c.in}, {"edge_over", &c.over}};
    for (size_t k = 0; k < 3; k++) {
        const ImportArray *a = door_array(m, of, F[k].name, n, 1, 1, &why);
        if (!a) return why ? why : jot_fmt(m, "under wants the array `%s` as well", F[k].name);
        SIZED(m, *F[k].to, n);
        for (size_t i = 0; i < n; i++) if (!(fabsf(AT(*F[k].to, i) = (float)import_at(a, i, 0, 0)) <= EDGE_FAR)) return jot_fmt(m, "`%s` of point %zu is no number, or none of metres", F[k].name, i);
    }
    const ImportArray *dense = door_array(m, of, "density", n, 1, 1, &why);
    if (why) return why;
    for (size_t i = 0; i < n && dense; i++) PUSH(m, c.dense, withinf((float)import_at(dense, i, 0, 0), 0.f, 1.f));
    for (size_t i = 0; i < n; i++) PUSH(m, c.past, past > 0. ? (float)past : withinf(0.25f * AT(c.over, i), 0.004f, 0.009f));
    const struct { const char *name; V3s *to; } V[] = {{"root", &c.root}, {"tip", &c.tip}, {"lie", &c.lie}};
    for (size_t k = 0; k < 3; k++) {
        const ImportArray *a = door_array(m, of, V[k].name, n, 1, 3, &why);
        if (why) return why;
        if (!a) continue;
        SIZED(m, *V[k].to, n);
        for (size_t i = 0; i < n; i++) for (size_t q = 0; q < 3; q++) if (!(fabsf(AT(*V[k].to, i).c[q] = (float)import_at(a, i, 0, q)) < 1e9f)) return jot_fmt(m, "`%s` of point %zu is no number", V[k].name, i);
        // Colours are a screen's, as strands() takes them.
        float most_ = 0.f;
        for (size_t i = 0; i < n && k < 2; i++) for (int q = 0; q < 3; q++) most_ = mostf(most_, AT(*V[k].to, i).c[q]);
        for (size_t i = 0; i < n && k < 2; i++) for (int q = 0; q < 3; q++) { float *x = &AT(*V[k].to, i).c[q]; const float y = withinf(*x / (a->kind != 'f' || most_ > 1.5f ? 255.f : 1.f), 0.f, 1.f); *x = y <= 0.04045f ? y / 12.92f : powf((y + 0.055f) / 1.055f, 2.4f); }
    }
    // Bare skin beside the coat has what the last of the hair there has.
    const ImportArray *like = door_array(m, of, "edge_like", n, 1, 1, &why);
    if (why) return why;
    if (like) {
        for (size_t i = 0; i < n; i++) { const double x = import_at(like, i, 0, 0); if (!(x >= 0. && x < (double)n)) return jot_fmt(m, "edge_like of point %zu is no point", i); }
        for (size_t i = 0; i < n; i++) {
            const size_t x = (size_t)import_at(like, i, 0, 0);
            if (c.root.n) AT(c.root, i) = AT(c.root, x);
            if (c.tip.n) AT(c.tip, i) = AT(c.tip, x);
            if (c.lie.n) AT(c.lie, i) = AT(c.lie, x);
            if (c.dense.n) AT(c.dense, i) = AT(c.dense, x);
        }
    }
    if (!c.root.n && !c.tip.n) { SIZED(m, c.root, n); FILL(c.root, v3(0.14f, 0.10f, 0.06f)); SIZED(m, c.tip, n); FILL(c.tip, v3(0.23f, 0.16f, 0.10f)); }
    if (!c.root.n) c.root = c.tip;
    if (!c.tip.n) c.tip = c.root;
    const ImportArray *a = door_array(m, &d->in.p[1], "at", d->in.p[1].all.n ? d->in.p[1].all.p[0].rows : 0, 1, 3, &why);
    if (!a) return why ? why : "under takes a second file with `at` (n, 3), places";
    const size_t places = a->rows;
    for (size_t i = 0; i < places; i++) for (size_t q = 0; q < 3; q++) if (!(fabsf((float)import_at(a, i, 0, q)) < 1e4f)) return jot_fmt(m, "place %zu is no number, or nowhere near", i);
    const ImportArray *ways = door_array(m, &d->in.p[1], "out", places, 1, 3, &why);
    if (why) return why;
    const Tri3s tris = mesh_tri3s(m, of->mesh.at, of->mesh.corners);
    V3s face = {0};
    for (size_t t = 0; t < tris.n; t++) { const Tri3 *x = &AT(tris, t); const V3 up = cross(sub(x->p[1], x->p[0]), sub(x->p[2], x->p[0])); PUSH(m, face, len(up) > 0.f ? unit(up) : v3(0.f, 0.f, 1.f)); }
    const Bvh tree = bvh_on(m, tris, d->threads);
    const double seed = door_real(d, "seed", 0.);
    Work w = {.c = &c, .tree = &tree, .face = &face, .at = a, .out = ways, .px = (float)px};
    SIZED(m, w.much, places);
    SIZED(m, w.high, places);
    SIZED(m, w.hue, places * 3);
    FILL(w.much, 0.f);
    FILL(w.high, 0.f);
    FILL(w.hue, 0);
    // Slab by slab across its longest way, none thinner than what lies beside it.
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < places; i++) { const V3 p = row_of(a, i); lo = lower(lo, p); hi = upper(hi, p); }
    const V3 size = places ? sub(hi, lo) : v3(0.f, 0.f, 0.f);
    const int z = size.c[0] >= size.c[1] && size.c[0] >= size.c[2] ? 0 : size.c[1] >= size.c[2] ? 1 : 2;
    const size_t slabs = (size_t)withinf(leastf((float)(places / SLAB_), size.c[z] / (4.f * BESIDE_)), 1.f, 12.f);
    // As many places in each.
    enum { BINS = 2048 };
    size_t many_in[BINS] = {0}, gone = 0;
    const float bin = size.c[z] / (float)BINS;
    for (size_t i = 0; slabs > 1 && i < places; i++) SPOT(many_in, (size_t)withinf((row_of(a, i).c[z] - lo.c[z]) / bin, 0.f, (float)(BINS - 1)))++;
    // The coat may go on past all of them, over the rest of a body.
    float cut = lo.c[z] - BESIDE_;
    for (size_t s = 0, at = 0; s < slabs; s++) {
        // To where its share is full, and no thinner than that.
        const size_t from_ = at;
        while (at < BINS && (gone * slabs < (s + 1) * places || (float)(at - from_) * bin < 4.f * BESIDE_)) gone += SPOT(many_in, at++);
        if (slabs > 1 && from_ == BINS) break;
        const float next = s + 1 < slabs && at < BINS ? lo.c[z] + bin * (float)at : hi.c[z] + BESIDE_;
        Mem own_;
        mem_open(&own_);
        w.in = (Slab){z, cut, next};
        cut = next;
        Bits pieces = {0};
        down(&own_, &c, &face, seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0, (float)px, w.in, &pieces);
        // Each in every cell it goes through or lies beside.
        V3s mids = {0};
        Ids own = {0};
        for (uint32_t i = 0; i < pieces.n; i++) {
            const Bit *x = &AT(pieces, i);
            const float r = mostf(x->wide, 0.6f * (float)px) * 1.4f;
            int32_t from[3], to[3];
            const V3 e = v3(fabsf(x->way.c[0]) * x->half + leastf(r, CELL_), fabsf(x->way.c[1]) * x->half + leastf(r, CELL_), fabsf(x->way.c[2]) * x->half + leastf(r, CELL_));
            cell_key(sub(x->at, e), CELL_, from);
            cell_key(add(x->at, e), CELL_, to);
            for (int32_t k = from[2]; k <= to[2]; k++) for (int32_t y = from[1]; y <= to[1]; y++) for (int32_t q = from[0]; q <= to[0]; q++) { PUSH(&own_, mids, mul(v3((float)q + 0.5f, (float)y + 0.5f, (float)k + 0.5f), CELL_)); PUSH(&own_, own, i); }
        }
        const GroomCells cells = groom_cells(&own_, mids.p, mids.n, CELL_);
        w.pieces = &pieces; w.of = &own; w.cells = &cells;
        share(places, 4096, d->threads, under_some, &w);
        mem_close(&own_);
    }
    door_give(d, "much", w.much.p, places, 1, 1, 'f', 4);
    door_give(d, "high", w.high.p, places, 1, 1, 'f', 4);
    door_give(d, "hue", w.hue.p, places, 1, 3, 'u', 1);
    return NULL;
}
