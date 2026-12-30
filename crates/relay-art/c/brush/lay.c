// Where strokes lie: along drawn lines, over all a field says, and down from places as water finds its way.
#include "brush/brush.h"
#include <float.h>
#include "base/sort.h"
#include "paint/uv.h"

static const double TURN = 3.14159265358979323846 / 180.;
/// So many pieces a stroke that runs or a dab may have.
enum { RUN_MOST = 600, DAB_MOST = 12, CHUNK = 64 };

static float luck(uint32_t i, int32_t k, uint32_t seed) { return noise_unit(noise_hash((int32_t)i, k, 179, seed)); }
static V3 on_plane(V3 way, V3 n) { return unit(sub(way, mul(n, dot(way, n)))); }
static V3 any_across(V3 n) { const V3 up = fabsf(n.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f); return on_plane(up, n); }
static V3 face_of(const Bvh *t, uint32_t f) { const Tri3 x = AT(t->tris, f); return unit(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))); }

/// How broad a stroke is a share of the way along it, of all that is said.
static float broad(const Reals *w, float q) {
    if (w->n < 2) return w->n ? (float)w->p[0] : 0.f;
    const float x = withinf(q, 0.f, 1.f) * (float)(w->n - 1);
    const size_t i = (size_t)x < w->n - 2 ? (size_t)x : w->n - 2;
    // A curve through all of them, so that it swells and thins without a corner.
    const float u = x - (float)i, a = (float)w->p[i ? i - 1 : 0], b = (float)w->p[i], c = (float)w->p[i + 1], d = (float)w->p[i + 2 < w->n ? i + 2 : i + 1];
    return mostf(b + .5f * u * (c - a + u * (2.f * a - 5.f * b + 4.f * c - d + u * (3.f * (b - c) + d - a))), 0.f);
}
static double broadest(const Reals *w) { double o = 0.; for (size_t i = 0; i < w->n; i++) o = most(o, w->p[i]); return o; }

/// Strokes as each piece of the work finds them, for itself, so that they come out the same on one thread and on many.
typedef struct { Mem mem; BrushKnots knots; BrushStrokes all; } Found;
typedef struct { const BrushOn *on; const RStrokes *of; const Bvh *tree; const PunchMark *at; const uint32_t *order; Found *out; float step; } Laying;

/// What is asked of a field at one place of the skin.
static PunchSpot spot_at(V3 p, V3 n, const Bvh *t, uint32_t tri) {
    const Tri3 x = AT(t->tris, tri);
    const V3 e = sub(x.p[1], x.p[0]), g = sub(x.p[2], x.p[0]), d = sub(p, x.p[0]);
    const float ee = dot(e, e), eg = dot(e, g), gg = dot(g, g), de = dot(d, e), dg = dot(d, g), det = ee * gg - eg * eg;
    float a = 0.f, b = 0.f;
    if (det > 1e-30f) { a = withinf((gg * de - eg * dg) / det, 0.f, 1.f); b = withinf((ee * dg - eg * de) / det, 0.f, 1.f - a); }
    return (PunchSpot){p, n, tri, {1.f - a - b, a, b}};
}
static float toned(const BrushOn *on, const Bvh *t, V3 p, V3 n, uint32_t tri, float each, float uneven) {
    if (!on->tone) return each;
    const PunchSpot s = spot_at(p, n, t, tri);
    float o = 0.f;
    on->tone(on->on.of, &s, 1, &o);
    return withinf(o + (each - .5f) * uneven * .5f, 0.f, 1.f);
}

// ---- dabs
/// From the middle of a dab one way along the skin, as far as a brush follows it: not over a sharp edge.
static size_t follow(const Bvh *t, V3 p, V3 n, V3 way, float far, float bend, size_t many, V3 at[DAB_MOST], V3 out[DAB_MOST]) {
    const float each = far / (float)many;
    for (size_t i = 0; i < many; i++) {
        way = on_plane(add(way, mul(cross(n, way), bend / (float)many)), n);
        Near on;
        if (!(len(way) > .5f) || !bvh_nearest(t, add(p, mul(way, each)), each * 1.2f, &on)) return i;
        const V3 m = face_of(t, on.tri);
        if (dot(m, n) < .35f || len(sub(on.at, p)) < each * .3f) return i;
        p = on.at; n = unit(add(n, mul(m, 2.f)));
        at[i] = p; out[i] = n;
    }
    return many;
}
static void dab_some(void *of, size_t from, size_t to) {
    const Laying *w = of;
    const RStrokes *o = w->of;
    const float uneven = (float)o->uneven, wide_ = (float)broadest(&o->wide);
    for (size_t c = from; c < to; c++) {
        const PunchMark *k = &w->at[w->order[c]];
        Found *f = &w->out[c / CHUNK];
        const uint32_t own = noise_mix(w->order[c] * 0x9e3779b9u ^ o->seed);
        Near on;
        if (!bvh_nearest(w->tree, k->at, wide_ * 2.f, &on)) continue;
        // Dabs lie along the longest way of the part they are on, unless a way is said.
        V3 way = k->u;
        if (!o->dir.is && !o->along.a.n && w->on->frames && w->on->part) {
            const uint32_t part = w->on->part[on.tri];
            const V3 axis = part < w->on->many ? w->on->frames[part].axes[0] : v3(0.f, 0.f, 1.f);
            way = on_plane(axis, k->n);
            if (!(len(way) > .5f)) way = any_across(k->n);
            // A dab's two ways are one: it may be drawn from either end.
            const float t = (float)(o->turn * TURN) + uneven * .45f * (luck(own, 5, 1) - .5f);
            way = add(mul(way, cosf(t)), mul(cross(k->n, way), sinf(t)));
        }
        // Its round ends are of its length.
        const float grow = 1.f + uneven * .8f * (luck(own, 1, 1) - .5f), far = mostf(k->a * grow - wide_ * .5f, wide_ * .04f);
        const size_t many = place((double)withinf(ceilf(far / mostf(wide_ * .5f, 1e-6f)), 1.f, (float)(DAB_MOST / 2)));
        V3 at[2][DAB_MOST], out[2][DAB_MOST];
        const float bend = uneven * (luck(own, 2, 1) - .5f) * 1.2f;
        size_t n[2];
        n[0] = follow(w->tree, on.at, k->n, mul(way, -1.f), far, -bend, many, at[0], out[0]);
        n[1] = follow(w->tree, on.at, k->n, way, far, bend, many, at[1], out[1]);
        if (n[0] + n[1] < 1) continue;
        const uint32_t first = (uint32_t)f->knots.n;
        for (size_t i = n[0]; i-- > 0;) PUSH(&f->mem, f->knots, ((BrushKnot){at[0][i], out[0][i], 0.f, 0.f}));
        PUSH(&f->mem, f->knots, ((BrushKnot){on.at, k->n, 0.f, 0.f}));
        for (size_t i = 0; i < n[1]; i++) PUSH(&f->mem, f->knots, ((BrushKnot){at[1][i], out[1][i], 0.f, 0.f}));
        const size_t all = f->knots.n - first;
        float long_ = 0.f;
        for (size_t i = 1; i < all; i++) { long_ += len(sub(f->knots.p[first + i].p, f->knots.p[first + i - 1].p)); f->knots.p[first + i].along = long_; }
        const float thick = .5f * (1.f + uneven * .6f * (luck(own, 3, 1) - .5f));
        for (size_t i = 0; i < all; i++) { BrushKnot *q = &f->knots.p[first + i]; q->half = broad(&o->wide, long_ > 0.f ? q->along / long_ : 0.f) * thick; }
        const float each = .02f + .98f * luck(own, 4, 1);
        PUSH(&f->mem, f->all, ((BrushStroke){first, (uint32_t)all, long_, each, toned(w->on, w->tree, on.at, k->n, on.tri, each, uneven), own, true, true}));
    }
}

// ---- what runs
/// Down the skin from a place, step by step; off an edge it falls to what is under it and goes on there.
static void run_down(const Laying *w, Found *f, const PunchMark *k, uint32_t own) {
    const RStrokes *o = w->of;
    const float uneven = (float)o->uneven, l = luck(own, 1, 2), far = (float)o->long_ * (1.f - uneven * .85f * l * (2.f - l)), each = .02f + .98f * luck(own, 4, 2), thick = .5f * (1.f + uneven * .7f * (luck(own, 3, 2) - .5f));
    const V3 down = o->dir.is ? unit(narrow(o->dir.v)) : v3(0.f, 0.f, -1.f);
    Near on;
    if (!(far > w->step) || !bvh_nearest(w->tree, k->at, (float)broadest(&o->wide) * 4.f + w->step, &on)) return;
    // Rain does not begin under a roof; a bead or a ledge narrower than that keeps nothing dry.
    Hit roof;
    if (o->sky > 0. && bvh_ray(w->tree, add(on.at, mul(k->n, (float)o->sky)), mul(down, -1.f), FLT_MAX, &roof)) return;
    const size_t begun = f->all.n;
    uint32_t first = (uint32_t)f->knots.n;
    V3 p = on.at, n = k->n, was = v3(0.f, 0.f, 0.f);
    const float tone = toned(w->on, w->tree, p, n, on.tri, each, uneven);
    float along = 0.f, flat = 0.f;
    PUSH(&f->mem, f->knots, ((BrushKnot){p, n, 0.f, 0.f}));
#define PIECE() do { if (f->knots.n - first > 1) PUSH(&f->mem, f->all, ((BrushStroke){first, (uint32_t)(f->knots.n - first), 0.f, each, tone, own, false, false})); else f->knots.n = first; first = (uint32_t)f->knots.n; } while (0)
    for (size_t i = 0; i < RUN_MOST && along < far; i++) {
        V3 fall = sub(down, mul(n, dot(down, n)));
        const float steep = len(fall);
        // On a level place it goes on the way it went, and not far.
        if (steep < .12f) { flat += w->step; if (flat > (float)broadest(&o->wide) * 5.f) break; }
        V3 way = add(mul(fall, 1.f / mostf(steep, .12f)), mul(was, .8f));
        if (len(way) < .05f) { const float t = luck(own, 9, 2) * 6.2831853f; const V3 u = any_across(n); way = add(mul(u, cosf(t)), mul(cross(n, u), sinf(t))); }
        way = on_plane(way, n);
        // It strays a little to one side and the other, over some widths at a time.
        const float s = along / (w->step * 16.f), u = s - floorf(s), a = luck(own, 20 + (int32_t)s, 3), b = luck(own, 21 + (int32_t)s, 3);
        way = on_plane(add(way, mul(cross(n, way), (a + (b - a) * u - .5f) * uneven * .2f)), n);
        if (!(len(way) > .5f)) break;
        const V3 q = add(p, mul(way, w->step));
        V3 m = v3(0.f, 0.f, 0.f);
        const bool is = bvh_nearest(w->tree, q, w->step * .75f, &on);
        if (is) m = face_of(w->tree, on.tri);
        if (is && dot(m, n) > -.2f && dot(m, down) < .55f && len(sub(on.at, p)) > w->step * .25f) {
            along += len(sub(on.at, p));
            was = unit(sub(on.at, p));
            n = unit(add(n, mul(m, 2.f))); p = on.at;
            PUSH(&f->mem, f->knots, ((BrushKnot){p, n, along, 0.f}));
            continue;
        }
        // Over an edge: what clings under it is a hair's breadth; the rest drips.
        Hit h;
        const V3 off = add(p, mul(add(n, way), w->step * .5f));
        if (!bvh_ray(w->tree, off, down, (float)o->long_ * 3.f, &h) || h.t < w->step) break;
        p = add(off, mul(down, h.t)); n = face_of(w->tree, h.tri);
        if (dot(n, down) > -.05f) break;
        PIECE();
        was = v3(0.f, 0.f, 0.f);
        PUSH(&f->mem, f->knots, ((BrushKnot){p, n, along, 0.f}));
    }
    PIECE();
#undef PIECE
    for (size_t i = begun; i < f->all.n; i++) {
        BrushStroke *s = &f->all.p[i];
        s->long_ = along; s->begins = i == begun; s->ends = i + 1 == f->all.n;
        for (uint32_t c = s->from; c < s->from + s->n; c++) { BrushKnot *q = &f->knots.p[c]; q->half = broad(&o->wide, along > 0.f ? q->along / along : 0.f) * thick; }
    }
}
static void run_some(void *of, size_t from, size_t to) {
    const Laying *w = of;
    for (size_t c = from; c < to; c++) run_down(w, &w->out[c / CHUNK], &w->at[w->order[c]], noise_mix(w->order[c] * 0x9e3779b9u ^ w->of->seed ^ 77u));
}

// ---- drawn ones
static void drawn(const BrushOn *on, const RStrokes *o, const Bvh *tree, BrushLaid *l, Mem *m) {
    const Laid *line = on->on.line;
    for (size_t a = 0, b; line && a < line->segs.n; a = b) {
        // One stretch of a line that is not broken; those of one strand are one stroke.
        float whole_ = 0.f, before = 0.f;
        const uint32_t strand = line->segs.p[a].strand;
        for (b = a; b < line->segs.n && line->segs.p[b].strand == strand && (b == a || len(sub(line->segs.p[b].a, line->segs.p[b - 1].b)) < 1e-6f); b++) { }
        for (size_t i = 0; i < line->segs.n; i++) if (line->segs.p[i].strand == strand) { whole_ += line->segs.p[i].along; if (i < a) before += line->segs.p[i].along; }
        const bool begins = !a || line->segs.p[a - 1].strand != strand, ends = b == line->segs.n || line->segs.p[b].strand != strand;
        const uint32_t own_ = noise_mix((strand + 1) * 0x9e3779b9u ^ o->seed);
        const float uneven = (float)o->uneven, each = .02f + .98f * luck(own_, 4, 4);
        const uint32_t first = (uint32_t)l->knots.n;
        // A hand does not hold a brush at one height: its width swells and thins a little on the way.
        float at = before;
        for (size_t i = a; i < b; i++) {
            const Seg *s = &line->segs.p[i];
            const float half = broad(&o->wide, whole_ > 0.f ? at / whole_ : 0.f) * .5f;
            const float x = at / mostf((float)broadest(&o->wide) * 4.f, 1e-9f), t = x - floorf(x), e = luck(own_, 40 + (int32_t)x, 5), g = luck(own_, 41 + (int32_t)x, 5);
            const V3 n = i > a ? unit(add(line->segs.p[i - 1].n, s->n)) : s->n;
            PUSH(m, l->knots, ((BrushKnot){s->a, n, at, half * (1.f + uneven * .35f * (e + (g - e) * t - .5f))}));
            at += s->along;
        }
        const Seg *z = &line->segs.p[b - 1];
        PUSH(m, l->knots, ((BrushKnot){z->b, z->n, at, broad(&o->wide, whole_ > 0.f ? at / whole_ : 1.f) * .5f}));
        Near is;
        const V3 mid = line->segs.p[a + (b - a) / 2].a;
        const float tone = bvh_nearest(tree, mid, 1.f, &is) ? toned(on, tree, is.at, face_of(tree, is.tri), is.tri, each, uneven) : each;
        PUSH(m, l->all, ((BrushStroke){first, (uint32_t)l->knots.n - first, whole_, each, tone, own_, begins, ends}));
    }
}

// ---- and where they are looked for
static void sorted_in(Mem *m, BrushLaid *l) {
    SIZED(m, l->whose, l->knots.n);
    double sum = 0.;
    size_t pieces = 0;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t s = 0; s < l->all.n; s++) for (uint32_t i = l->all.p[s].from, e = i + l->all.p[s].n; i < e; i++) {
        const BrushKnot *k = &AT(l->knots, i);
        const float r = k->half * 1.7f;
        l->whose.p[i] = (uint32_t)s;
        lo = lower(lo, sub(k->p, v3(r, r, r))); hi = upper(hi, add(k->p, v3(r, r, r)));
        sum += (double)k->half * 2.; pieces++;
    }
    if (!pieces) return;
    l->lo = lo;
    l->cell = (float)most(sum / (double)pieces * 1.5, 1e-6);
    for (;;) {
        double all = 1.;
        for (int k = 0; k < 3; k++) { l->many[k] = place((double)((hi.c[k] - lo.c[k]) / l->cell)) + 1; all *= (double)l->many[k]; }
        if (all <= 4e6) break;
        l->cell *= 1.3f;
    }
    const size_t n = l->many[0] * l->many[1] * l->many[2];
    SIZED(m, l->start, n + 1);
    FILL(l->start, 0);
    // Counted, then put: a piece is in each cube its room reaches into.
    for (int turn = 0; turn < 2; turn++) {
        for (size_t s = 0; s < l->all.n; s++) for (uint32_t i = l->all.p[s].from, e = i + l->all.p[s].n - 1; i < e; i++) {
            const BrushKnot *u = &l->knots.p[i], *v = u + 1;
            const float r = mostf(u->half, v->half) * 1.65f;
            size_t a[3], z[3];
            for (int k = 0; k < 3; k++) {
                const double x = (double)((leastf(u->p.c[k], v->p.c[k]) - r - lo.c[k]) / l->cell), y = (double)((mostf(u->p.c[k], v->p.c[k]) + r - lo.c[k]) / l->cell);
                a[k] = place(x); z[k] = place(y);
                if (a[k] >= l->many[k]) a[k] = l->many[k] - 1;
                if (z[k] >= l->many[k]) z[k] = l->many[k] - 1;
            }
            for (size_t c = a[2]; c <= z[2]; c++) for (size_t d = a[1]; d <= z[1]; d++) for (size_t g = a[0]; g <= z[0]; g++) {
                const size_t at = (c * l->many[1] + d) * l->many[0] + g;
                if (!turn) AT(l->start, at + 1)++; else AT(l->which, AT(l->start, at)++) = i;
            }
        }
        if (turn) break;
        for (size_t i = 0; i < n; i++) l->start.p[i + 1] += l->start.p[i];
        SIZED(m, l->which, l->start.p[n]);
    }
    // Filled up, each cube's beginning has become its end: one place on.
    for (size_t i = n; i > 0; i--) l->start.p[i] = l->start.p[i - 1];
    l->start.p[0] = 0;
}

/// The places that short strokes and runs begin at, found as punched marks are.
static const PunchLaid *begun(Mem *own, const RStrokes *o, const BrushOn *on, Words *notes) {
    const double w = broadest(&o->wide), long_ = o->how == STROKES_RUNS ? w : o->long_;
    RPunches p = {.at = o->at, .along = o->how == STROKES_DABS ? o->along : (RLines){{0}}, .on = o->on, .shape = PUNCH_DOT, .every = {{o->every, o->how == STROKES_RUNS ? o->every : o->every * most(w / most(long_, 1e-9), .2)}}, .uneven = o->uneven, .seed = o->seed, .both = o->both};
    PUSH(own, p.size, ((D2){{long_, w}}));
    if (o->dir.is && o->how == STROKES_DABS) PUSH(own, p.dir, o->dir.v);
    if (o->turn != 0.) PUSH(own, p.turn, o->turn);
    PunchOn to = on->on;
    if (o->at.n) to.much = NULL;
    // How fine a dab is against the pixels is nothing punched marks need tell of.
    Words said = {0};
    const PunchLaid *l = punch_laid(own, &p, &to, &said);
    for (size_t i = 0; i < said.n; i++) if (!strstr(said.p[i], "finer than two pixels")) paint_say(on->on.p->m, notes, "strokes: %s", said.p[i]);
    return l;
}
const BrushLaid *brush_laid(Mem *m, const RStrokes *of, const BrushOn *on, Words *notes) {
    size_t cap = 0;
    BrushLaid *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    l->hair = (float)of->hair; l->soft = (float)of->soft; l->load = (float)of->load; l->much = (float)of->much; l->uneven = (float)of->uneven; l->runs = of->how == STROKES_RUNS;
    const Bvh *tree = paint_tree(on->on.p);
    if (!tree->tris.n || !of->wide.n) return l;
    Mem own;
    mem_open(&own);
    if (of->how == STROKES_DRAWN) drawn(on, of, tree, l, m);
    else {
        const PunchLaid *at = begun(&own, of, on, notes);
        const size_t n = at->all.n, chunks = (n + CHUNK - 1) / CHUNK;
        // One over the other as chance has it, not in the rows they were found in.
        Keyeds keys = {0}, spare = {0};
        Ids order = {0};
        SIZED(&own, keys, n);
        SIZED(&own, order, n);
        for (size_t i = 0; i < n; i++) keys.p[i] = (Keyed){noise_mix((uint32_t)i * 0x9e3779b9u ^ of->seed * 31u), (uint32_t)i};
        sort_keyed(&own, &keys, &spare, on->on.p->threads);
        for (size_t i = 0; i < n; i++) order.p[i] = of->how == STROKES_DABS && !of->at.n ? keys.p[i].v : (uint32_t)i;
        size_t cap2 = 0;
        Laying w = {on, of, tree, at->all.p, order.p, mem_grow(&own, NULL, &cap2, chunks + 1, sizeof(Found)), mostf((float)broadest(&of->wide) * .5f, (float)of->long_ / (float)(RUN_MOST - 20))};
        for (size_t i = 0; i < chunks; i++) mem_open(&w.out[i].mem);
        share(n, CHUNK, on->on.p->threads, of->how == STROKES_DABS ? dab_some : run_some, &w);
        for (size_t i = 0; i < chunks; i++) {
            const uint32_t before = (uint32_t)l->knots.n;
            for (size_t k = 0; k < w.out[i].knots.n; k++) PUSH(m, l->knots, w.out[i].knots.p[k]);
            for (size_t k = 0; k < w.out[i].all.n; k++) { BrushStroke s = w.out[i].all.p[k]; s.from += before; PUSH(m, l->all, s); }
            mem_close(&w.out[i].mem);
        }
    }
    sorted_in(m, l);
    if (!l->all.n && of->how == STROKES_DRAWN) paint_say(on->on.p->m, notes, "strokes: a drawn line found nothing of its material to lie on: put its points on or a little outside the side that is meant");
    const double w = broadest(&of->wide);
    if (l->all.n && w < 3. * (double)on->on.p->px && !on->on.p->bare) paint_say(on->on.p->m, notes, "strokes %.1f mm wide are under three pixels (%.2f mm each): no hair of the brush shows, %s", w * 1e3, (double)on->on.p->px * 1e3, on->on.p->ask->side < 4096 ? "size=4096 or wide= broader" : "dense={..: 2} or wide= broader");
    mem_close(&own);
    return l;
}
