#include "stuff/punch.h"
#include <float.h>
#include "base/sort.h"

static const double TURN = 3.14159265358979323846 / 180.;
enum { SPOTS = 256 };
static const double TRIES = 10.;
/// More marks than this, or more places tried for them, are a mistake.
static const double MOST_MARKS = 4e5, MOST_TRIED = 6e7;

static float smooth(float a, float b, float x) { const float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static float luck(uint32_t i, int32_t k, uint32_t seed) { return noise_unit(noise_hash((int32_t)i, k, 71, seed)); }
static V3 on_plane(V3 way, V3 n) { return unit(sub(way, mul(n, dot(way, n)))); }
static V3 any_across(V3 n) { const V3 up = fabsf(n.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f); return on_plane(up, n); }
static V3 face_of(const Bvh *t, uint32_t f) { const Tri3 x = AT(t->tris, f); return unit(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))); }

// ---- cubes of the room
static void cubes(PunchLaid *l, Box3 box, float least_) {
    l->lo = box.lo;
    l->cell = mostf(least_, 1e-6f);
    for (;;) {
        double all = 1.;
        for (int k = 0; k < 3; k++) { l->many[k] = place((double)((box.hi.c[k] - box.lo.c[k]) / l->cell)) + 1; all *= (double)l->many[k]; }
        if (all <= 4e6) return;
        l->cell *= 1.3f;
    }
}
static size_t cube_on(const PunchLaid *l, float x, int k) { const size_t i = place((double)((x - l->lo.c[k]) / l->cell)); return i < l->many[k] ? i : l->many[k] - 1; }
static size_t cube_at(const PunchLaid *l, size_t x, size_t y, size_t z) { return (z * l->many[1] + y) * l->many[0] + x; }
static size_t cube_of(const PunchLaid *l, V3 p) { return cube_at(l, cube_on(l, p.c[0], 0), cube_on(l, p.c[1], 1), cube_on(l, p.c[2], 2)); }
static void sorted_in(Mem *m, PunchLaid *l, Box3 box) {
    cubes(l, box, l->reach * 2.f);
    const size_t n = l->many[0] * l->many[1] * l->many[2];
    SIZED(m, l->start, n + 1);
    FILL(l->start, 0);
    SIZED(m, l->which, l->all.n);
    for (size_t i = 0; i < l->all.n; i++) AT(l->start, cube_of(l, l->all.p[i].at) + 1)++;
    for (size_t i = 0; i < n; i++) l->start.p[i + 1] += l->start.p[i];
    for (size_t i = l->all.n; i-- > 0;) AT(l->which, --AT(l->start, cube_of(l, l->all.p[i].at) + 1)) = (uint32_t)i;
    // Counted down, each cube's end became its start: one place on.
    for (size_t i = 0; i < n; i++) l->start.p[i] = l->start.p[i + 1];
    l->start.p[n] = (uint32_t)l->all.n;
}

// ---- places
/// One before it lies: the way it points, its share of the size, and which way round a turn goes.
typedef struct { V3 p, n, way; D2 size; float turn; } Wish;
LIST(Wish, Wishes);
/// Those that keep off one another by `e` along and across, taken in their order. Two sides of a thin thing do not hinder each other.
typedef struct { PunchLaid cubes; Ids first, next; const Wishes *all; float e[2]; } Apart;
static Apart apart_for(Mem *own, Box3 box, const Wishes *all, D2 every, float share_) {
    Apart r = {.all = all, .e = {(float)every.c[0] * share_, (float)every.c[1] * share_}};
    cubes(&r.cubes, box, mostf(r.e[0], r.e[1]));
    SIZED(own, r.first, r.cubes.many[0] * r.cubes.many[1] * r.cubes.many[2]);
    FILL(r.first, NONE);
    SIZED(own, r.next, all->n);
    return r;
}
static bool apart_has(const Apart *r, const Wish *w) {
    const V3 u = on_plane(w->way, w->n), v = cross(w->n, u);
    size_t lo[3], hi[3];
    const float far = mostf(r->e[0], r->e[1]);
    for (int k = 0; k < 3; k++) { lo[k] = cube_on(&r->cubes, w->p.c[k] - far, k); hi[k] = cube_on(&r->cubes, w->p.c[k] + far, k); }
    for (size_t z = lo[2]; z <= hi[2]; z++) for (size_t y = lo[1]; y <= hi[1]; y++) for (size_t x = lo[0]; x <= hi[0]; x++)
        for (uint32_t i = AT(r->first, cube_at(&r->cubes, x, y, z)); i != NONE; i = AT(r->next, i)) {
            const Wish *o = &AT(*r->all, i);
            const V3 d = sub(o->p, w->p);
            const float a = dot(d, u) / r->e[0], b = dot(d, v) / r->e[1], c = dot(d, w->n) / leastf(r->e[0], r->e[1]);
            if (a * a + b * b + c * c < 1.f && dot(o->n, w->n) > 0.f) return false;
        }
    return true;
}
static void apart_take(Apart *r, uint32_t i) { uint32_t *f = &AT(r->first, cube_of(&r->cubes, AT(*r->all, i).p)); AT(r->next, i) = *f; *f = i; }

/// The nearest of a line, and the way it goes there.
static float beside(const Laid *l, V3 p, V3 *way) {
    float best = FLT_MAX, along = 0.f;
    for (size_t i = 0; i < l->segs.n; i++) {
        const Seg *s = &l->segs.p[i];
        const V3 e = sub(s->b, s->a);
        const float t = withinf(dot(sub(p, s->a), e) / (s->along * s->along), 0.f, 1.f);
        const V3 d = sub(p, add(s->a, mul(e, t)));
        const float far = dot(d, d);
        if (far < best) { best = far; along = s->from + s->along * t; *way = e; }
    }
    return along;
}

// ---- as many as go over what is asked
/// What one stretch of the faces gave: each stretch for itself, so that it is all the same on one thread and on many.
typedef struct { Mem mem; Wishes all; Floats along; } Tried;
typedef struct { const PunchOn *on; const RPunches *of; const Bvh *tree; double each; Tried *out; } Trying;
enum { STRETCH = 2048 };
static void try_these(const Trying *w, Tried *o, const PunchSpot *at, size_t n, uint32_t first) {
    float much[SPOTS];
    const V3 dir = w->of->dir.n ? narrow(w->of->dir.p[0]) : v3(0.f, 0.f, -1.f);
    const float stray = (float)(w->of->every.c[0] * .3 * w->of->uneven);
    if (w->on->much) w->on->much(w->on->of, at, n, much);
    for (size_t i = 0; i < n; i++) {
        if (w->on->much && !(much[i] > .5f)) continue;
        V3 way = dir;
        const float along = w->on->line ? beside(w->on->line, at[i].p, &way) : dot(at[i].p, unit(dir));
        V3 u = on_plane(way, at[i].n);
        if (!(len(u) > .5f)) u = any_across(at[i].n);
        PUSH(&o->mem, o->all, ((Wish){at[i].p, at[i].n, u, {{1., 1.}}, 0.f}));
        PUSH(&o->mem, o->along, along + stray * luck(first + (uint32_t)i, 4, w->of->seed ^ at[i].tri));
    }
}
static void try_some(void *of, size_t from, size_t to) {
    const Trying *w = of;
    for (size_t s = from; s < to; s++) {
        PunchSpot at[SPOTS];
        size_t n = 0;
        uint32_t done = 0;
        const size_t end = (s + 1) * STRETCH < w->tree->tris.n ? (s + 1) * STRETCH : w->tree->tris.n;
        for (size_t f = s * STRETCH; f < end; f++) {
            if (w->on->uses.n && !AT(w->on->uses, f)) continue;
            const Tri3 t = AT(w->tree->tris, f);
            const V3 e = sub(t.p[1], t.p[0]), g = sub(t.p[2], t.p[0]), out = cross(e, g);
            const size_t want = place((double)len(out) * .5 * w->each + (double)luck((uint32_t)f, 1, w->of->seed));
            for (size_t k = 0; k < want; k++) {
                float a = luck((uint32_t)f, 2 + 2 * (int32_t)(k & 0xffffff), w->of->seed), b = luck((uint32_t)f, 3 + 2 * (int32_t)(k & 0xffffff), w->of->seed);
                if (a + b > 1.f) { a = 1.f - a; b = 1.f - b; }
                at[n++] = (PunchSpot){add(t.p[0], add(mul(e, a), mul(g, b))), unit(out), (uint32_t)f, {1.f - a - b, a, b}};
                if (n == SPOTS) { try_these(w, &w->out[s], at, n, done); done += (uint32_t)n; n = 0; }
            }
        }
        if (n) try_these(w, &w->out[s], at, n, done);
    }
}
static void strewn(Mem *own, const PunchOn *on, const RPunches *of, const Bvh *tree, Wishes *out, Words *notes) {
    const unsigned threads = on->p->threads;
    double area = 0.;
    for (size_t f = 0; f < tree->tris.n; f++) if (!on->uses.n || AT(on->uses, f)) { const Tri3 t = tree->tris.p[f]; area += (double)len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))) * .5; }
    const double one = of->every.c[0] * of->every.c[1];
    if (!(area / one * TRIES <= MOST_TRIED)) { paint_say(on->p->m, notes, "marks %.2f mm apart over %.2f m2 are %.0f million and none was laid: every= farther apart, or paint them on a material of that part alone", of->every.c[0] * 1e3, area, area / one / 1e6); return; }
    const size_t many = (tree->tris.n + STRETCH - 1) / STRETCH;
    size_t cap = 0;
    Trying w = {on, of, tree, TRIES / one, NULL};
    w.out = mem_grow(own, NULL, &cap, many + 1, sizeof *w.out);
    for (size_t i = 0; i < many; i++) mem_open(&w.out[i].mem);
    share(many, 1, threads, try_some, &w);
    Wishes all = {0};
    Keyeds keys = {0}, spare = {0};
    size_t n = 0;
    for (size_t i = 0; i < many; i++) n += w.out[i].all.n;
    if (n > UINT32_MAX / 2) n = 0;
    SIZED(own, all, n);
    SIZED(own, keys, n);
    n = 0;
    for (size_t i = 0; i < many; i++) {
        for (size_t k = 0; k < w.out[i].all.n && n < all.n; k++, n++) { all.p[n] = w.out[i].all.p[k]; keys.p[n] = (Keyed){(uint32_t)rank(AT(w.out[i].along, k)) ^ 0x80000000u, (uint32_t)n}; }
        mem_close(&w.out[i].mem);
    }
    sort_keyed(own, &keys, &spare, threads);
    // The first along the way that there is room for, then the next: they come to lie in rows, each in the gap between two before it.
    Apart r = apart_for(own, bvh_box(tree), &all, of->every, 1.f);
    for (size_t i = 0; i < keys.n && (double)out->n < MOST_MARKS; i++) {
        const uint32_t k = keys.p[i].v;
        if (!apart_has(&r, &AT(all, k))) continue;
        apart_take(&r, k);
        PUSH(own, *out, AT(all, k));
    }
}

// ---- in rows along lines
typedef struct { V3 p, n, way; bool flipped; } Post;
LIST(Post, Posts);
typedef struct { const Bvh *tree; const RPunches *of; const Posts *posts; size_t rows; Wish *out; Flags there; } Rowing;
/// The row in the middle stands as the line does, each beside it in the gaps of the one before; and where a row's begin among all.
static size_t row_odd(size_t rows, size_t r) { return (r + rows / 2) % 2; }
static size_t row_from(const Posts *posts, size_t rows, size_t r) { size_t n = 0; for (size_t i = 0; i < r; i++) n += posts[row_odd(rows, i)].n; return n; }
/// From a place of the line so far across it, step by step over the skin.
static bool walked(const Bvh *t, const Post *from, float off, float step, Wish *out) {
    V3 p = from->p, n = from->n, way = from->way;
    const size_t many = place((double)ceilf(fabsf(off) / step - 1e-3f));
    const float each = many ? off / (float)many : 0.f;
    for (size_t i = 0; i < many; i++) {
        Near on;
        if (!bvh_nearest(t, add(p, mul(unit(cross(n, way)), each)), fabsf(each) * 1.5f, &on)) return false;
        V3 m = face_of(t, on.tri);
        if (dot(m, n) < -.2f || len(sub(on.at, p)) < fabsf(each) * .2f) return false;           // round an edge onto the other side, or no farther
        m = unit(add(n, mul(m, 2.f)));
        p = on.at;
        n = m;
        way = on_plane(way, n);
        if (!(len(way) > .5f)) return false;
    }
    *out = (Wish){p, n, way, {{1., 1.}}, 0.f};
    return true;
}
static void row_some(void *of, size_t from, size_t to) {
    Rowing *w = of;
    for (size_t r = from; r < to; r++) {
        const Posts *l = &w->posts[row_odd(w->rows, r)];
        const double at = ((double)r - (double)(w->rows - 1) / 2.) * w->of->every.c[1];
        const size_t first = row_from(w->posts, w->rows, r);
        for (size_t i = 0; i < l->n; i++) {
            const Post *p = &l->p[i];
            const size_t k = first + i;
            AT(w->there, k) = walked(w->tree, p, (float)(p->flipped ? -at : at), (float)w->of->every.c[1], &w->out[k]);
            w->out[k].turn = p->flipped ? -1.f : 1.f;
        }
    }
}
static void rowed(Mem *own, const PunchOn *on, const RPunches *of, const Bvh *tree, Wishes *out, Words *notes) {
    const Laid *l = on->line;
    Posts posts[2] = {{0}};
    const double e = of->every.c[0], strands = (double)of->along.a.n;
    for (size_t a = 0, b; l && a < l->segs.n; a = b) {
        // One stretch of a line that is not broken.
        double all = 0.;
        for (b = a; b < l->segs.n && l->segs.p[b].strand == l->segs.p[a].strand && (b == a || len(sub(l->segs.p[b].a, l->segs.p[b - 1].b)) < 1e-6f); b++) all += (double)l->segs.p[b].along;
        if (all / e * (double)of->rows > MOST_MARKS) { paint_say(on->p->m, notes, "marks %.2f mm apart in %u rows along %.2f m are too many, and none was laid: every= farther apart", e * 1e3, of->rows, all); return; }
        const size_t n = place(all / e + 1e-6) + 1;
        const double start = (all - (double)(n - 1) * e) / 2.;
        for (int odd = 0; odd < 2; odd++) {
            size_t s = a;
            double had = 0.;
            for (size_t i = 0; i < n; i++) {
                const double at = start + ((double)i + odd * .5) * e;
                while (s + 1 < b && had + (double)l->segs.p[s].along < at) had += (double)l->segs.p[s++].along;
                if (at > all) break;
                const Seg *g = &l->segs.p[s];
                const V3 way = unit(sub(g->b, g->a));
                PUSH(own, posts[odd], ((Post){lerp(g->a, g->b, withinf((float)((at - had) / (double)g->along), 0.f, 1.f)), g->n, way, of->both && (double)g->strand >= strands / 2.}));
            }
        }
    }
    const size_t rows = of->rows ? of->rows : 1, n = row_from(posts, rows, rows);
    if (!n) return;
    if ((double)n > MOST_MARKS) { paint_say(on->p->m, notes, "%zu marks in rows are too many, and none was laid: every= farther apart, or fewer rows", n); return; }
    size_t cap = 0;
    Rowing w = {tree, of, posts, rows, mem_grow(own, NULL, &cap, n, sizeof(Wish)), {0}};
    SIZED(own, w.there, n);
    FILL(w.there, 0);
    share(rows, 1, on->p->threads, row_some, &w);
    Wishes all = {0};
    for (size_t i = 0; i < n; i++) PUSH(own, all, w.out[i]);
    // Where the skin draws together rows come too near each other: those nearer the line stay.
    Apart r = apart_for(own, bvh_box(tree), &all, of->every, .7f);
    for (size_t d = 0; d < rows; d++) {
        const size_t row = d % 2 ? rows / 2 - (d + 1) / 2 : rows / 2 + d / 2;
        const Posts *p = &posts[row_odd(rows, row)];
        const size_t first = row_from(posts, rows, row);
        for (size_t i = 0; i < p->n; i++) {
            const size_t k = first + i;
            if (!w.there.p[k] || !apart_has(&r, &all.p[k])) continue;
            if (on->much) {
                Near at;
                float much = 0.f;
                if (!bvh_nearest(tree, all.p[k].p, 1.f, &at)) continue;
                PunchSpot s = {all.p[k].p, all.p[k].n, at.tri, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}};
                on->much(on->of, &s, 1, &much);
                if (!(much > .5f)) continue;
            }
            apart_take(&r, (uint32_t)k);
            PUSH(own, *out, all.p[k]);
        }
    }
}

// ---- at places
static D3 mirrored(D3 p, uint8_t both) { if (both && both < 4) p.c[both - 1] = -p.c[both - 1]; return p; }
static void placed(Mem *own, const PunchOn *on, const RPunches *of, const Bvh *tree, Wishes *out, Words *notes) {
    const Box3 box = bvh_box(tree);
    size_t lost = 0;
    const RLineOn *first = NULL;
    for (int side = 0; side < (of->both ? 2 : 1); side++) for (size_t i = 0; i < of->at.n && (double)out->n < MOST_MARKS; i++) {
        const RLineOn *o = &of->at.p[i];
        const uint8_t turned = side ? of->both : 0;
        V3 p, n;
        bool is;
        if (o->is == LINE_ON_SEEN) is = way_seen(tree, mirrored(o->seen.from, turned), mirrored(o->seen.to, turned), &p, &n);
        else if (o->is == LINE_ON_OUT) is = way_leaves(tree, mirrored(o->out.a, turned), mirrored(o->out.b, turned), &p, &n);
        else {
            Near at;
            const V3 q = narrow(mirrored(o->near, turned));
            is = bvh_nearest(tree, q, len(sub(box.hi, box.lo)) * 2.f + len(sub(q, box.lo)), &at);
            if (is) { p = at.at; n = face_of(tree, at.tri); }
        }
        if (!is) { if (!lost++) first = o; continue; }
        const V3 way = of->dir.n ? narrow(mirrored(of->dir.p[of->dir.n > 1 ? i % of->dir.n : 0], turned)) : v3(0.f, 0.f, 1.f);
        V3 u = on_plane(way, n);
        if (!(len(u) > .5f)) u = any_across(n);
        PUSH(own, *out, ((Wish){p, n, u, of->size.n > 1 ? (D2){{of->size.p[i % of->size.n].c[0], of->size.p[i % of->size.n].c[1]}} : (D2){{1., 1.}}, side ? -1.f : 1.f}));
        // A turn of its own is kept in the way it points.
        if (of->turn.n > 1) { const float t = (float)(of->turn.p[i % of->turn.n] * TURN) * (side ? -1.f : 1.f); Wish *w = &out->p[out->n - 1]; w->way = add(mul(u, cosf(t)), mul(cross(n, u), sinf(t))); }
    }
    if (lost && first->is == LINE_ON_SEEN) paint_say(on->p->m, notes, "%zu of %zu marks placed on a photograph show nothing of the model there, the first at pixel (%.0f, %.0f), and are left out: nearer the middle of what they are on, or match again if the model stands beside the photo", lost, out->n + lost, first->seen.px.c[0], first->seen.px.c[1]);
}

// ---- each as it lies
typedef struct { const Wishes *all; const RPunches *of; const Bvh *tree; PunchMark *out; } Seating;
static void seat_some(void *of, size_t from, size_t to) {
    const Seating *w = of;
    const RPunches *o = w->of;
    const float uneven = (float)o->uneven, turn = o->turn.n == 1 ? (float)(o->turn.p[0] * TURN) : 0.f;
    for (size_t i = from; i < to; i++) {
        const Wish *x = &AT(*w->all, i);
        const uint32_t k = (uint32_t)i;
        D2 size = o->size.n == 1 ? o->size.p[0] : x->size;
        const float grow = 1.f + uneven * .4f * (luck(k, 1, o->seed) - .5f), a = (float)size.c[0] * .5f * grow, b = (float)size.c[1] * .5f * grow, r = mostf(a, b);
        V3 p = x->p, n = x->n;
        Near on;
        // A little beside where it was wanted, but only as far as there is skin.
        const V3 v0 = cross(n, x->way), stray = add(mul(x->way, (luck(k, 2, o->seed) - .5f) * uneven * .3f * leastf(a, r)), mul(v0, (luck(k, 3, o->seed) - .5f) * uneven * .3f * b));
        if (uneven > 0.f && bvh_nearest(w->tree, add(p, stray), r, &on)) p = on.at;
        // It lies as the skin under all of it does, not as the one triangle at its middle.
        V3 sum = n;
        for (int j = 0; j < 8; j++) {
            const float t = (float)j * .7853982f, far = j % 2 ? .4f : .75f;
            if (bvh_nearest(w->tree, add(p, add(mul(x->way, cosf(t) * a * far), mul(v0, sinf(t) * b * far))), r, &on)) { const V3 m = face_of(w->tree, on.tri); if (dot(m, n) > .2f) sum = add(sum, m); }
        }
        n = unit(sum);
        V3 u = on_plane(x->way, n);
        if (!(len(u) > .5f)) u = any_across(n);
        const float t = turn * (x->turn < 0.f ? -1.f : 1.f) + uneven * .45f * (luck(k, 4, o->seed) - .5f);
        const V3 v = cross(n, u);
        u = add(mul(u, cosf(t)), mul(v, sinf(t)));
        w->out[i] = (PunchMark){p, u, cross(n, u), n, a, b, 1.f - uneven * .6f * luck(k, 5, o->seed), .02f + .98f * luck(k, 6, o->seed)};
    }
}
const PunchLaid *punch_laid(Mem *m, const RPunches *of, const PunchOn *on, Words *notes) {
    size_t cap = 0;
    PunchLaid *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    l->shape = of->shape;
    l->wide = (float)of->wide; l->gap = (float)(of->gap * TURN); l->soft = (float)of->soft;
    for (size_t i = 0; i < of->loops.n; i++) { V2s one = {0}; for (size_t k = 0; k < of->loops.p[i].n; k++) PUSH(m, one, ((V2){{(float)of->loops.p[i].p[k].c[0], (float)of->loops.p[i].p[k].c[1]}})); PUSH(m, l->loops, one); }
    const Bvh *tree = paint_tree(on->p);
    if (!tree->tris.n) return l;
    Mem own;
    mem_open(&own);
    Wishes all = {0};
    if (of->at.n) placed(&own, on, of, tree, &all, notes);
    else if (of->along.a.n && (of->rows || !of->on)) rowed(&own, on, of, tree, &all, notes);
    else strewn(&own, on, of, tree, &all, notes);
    SIZED(m, l->all, all.n);
    share(all.n, 64, on->p->threads, seat_some, &(Seating){&all, of, tree, l->all.p});
    for (size_t i = 0; i < l->all.n; i++) l->reach = mostf(l->reach, hypotf(l->all.p[i].a, l->all.p[i].b));
    // The lip stands as far off as half the cut is wide.
    l->reach += l->wide;
    sorted_in(m, l, bvh_box(tree));
    if (!all.n && !of->at.n) paint_say(on->p->m, notes, of->along.a.n ? "marks along a line found nothing to lie on" : "marks over a place found none of it on the model: look where on= is with a colour first, tex.layer(color=\"red\", mask=<it>)");
    const double fine = l->wide > 0.f ? (double)l->wide : of->size.n ? least(of->size.p[0].c[0], of->size.p[0].c[1]) : 1.;
    if (all.n && fine < 2. * (double)on->p->px && !on->p->bare) paint_say(on->p->m, notes, "marks cut %.2f mm wide are finer than two pixels (%.2f mm each) and hardly to be seen: %s, or wide= broader", fine * 1e3, (double)on->p->px * 1e3, on->p->ask->side < 4096 ? "size=4096" : "dense={..: 2}");
    mem_close(&own);
    return l;
}

// ---- what a place has of them
/// How far within some loops a place is: below 0 inside.
static float loops_off(const V2s *of, size_t n, float x, float y) {
    float best = FLT_MAX;
    bool in = false;
    for (size_t l = 0; l < n; l++) for (size_t i = 0, k = of[l].n; i < of[l].n; k = ++i - 1) {
        if (i == 0) k = of[l].n - 1;
        const V2 a = of[l].p[k], b = of[l].p[i];
        if ((a.c[1] > y) != (b.c[1] > y) && x < (b.c[0] - a.c[0]) * (y - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) in = !in;
        const float ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], t = withinf(((x - a.c[0]) * ex + (y - a.c[1]) * ey) / mostf(ex * ex + ey * ey, 1e-20f), 0.f, 1.f), dx = x - a.c[0] - ex * t, dy = y - a.c[1] - ey * t;
        best = leastf(best, dx * dx + dy * dy);
    }
    return best == FLT_MAX ? best : in ? -sqrtf(best) : sqrtf(best);
}
/// What of a groove `half` wide to each side is `off` its middle, and of its lip.
typedef struct { float cut, in, rim; } Has;
static float groove(float off, float half, float soft, float px) { return 1.f - smooth(half * (1.f - soft) - px * .5f, half + px * .5f, off); }
static float lip(float off, float half, float px) { const float w = mostf(half, px); return smooth(half - w * .4f, half + w * .4f, off) * (1.f - smooth(half + w * .6f, half + w * 1.8f, off)); }
static Has has(const PunchLaid *l, const PunchMark *m, float u, float v, float px) {
    Has o = {0};
    const float half = l->wide * .5f;
    switch (l->shape) {
        case PUNCH_RING: case PUNCH_SCALE: {
            // The groove's outer edge is the mark's.
            const float a = mostf(m->a - half, m->a * .2f), b = mostf(m->b - half, m->b * .2f), r = hypotf(u, v), q = hypotf(u / a, v / b), off = q > 1e-6f ? fabsf(q - 1.f) * r / q : leastf(a, b);
            float open = 1.f;
            if (l->gap > 0.f) { const float t = fabsf(atan2f(-v / b, -u / a)); open = smooth(l->gap * .5f - .25f, l->gap * .5f + .25f, t); }
            o.cut = groove(off, half, l->soft, px) * open;
            o.rim = lip(off, half, px) * open;
            o.in = 1.f - smooth(-px * .5f, px * .5f, (q - 1.f) * (q > 1e-6f ? r / q : 1.f));
            return o;
        }
        case PUNCH_DOT: {
            const float r = hypotf(u, v), q = hypotf(u / m->a, v / m->b), e = q > 1e-6f ? r / q : leastf(m->a, m->b);
            o.in = 1.f - smooth(-px * .5f, px * .5f, (q - 1.f) * e);
            o.cut = 1.f - smooth(leastf(1.f - l->soft, 1.f - px / e), 1.f + px * .25f / e, q);
            o.rim = lip(q * e, e, mostf(px, e * .1f));
            return o;
        }
        case PUNCH_CUT: {
            // Deepest and broadest in its middle, gone at its two points, as a chisel goes in and comes out.
            const float t = u / m->a;
            if (fabsf(t) >= 1.f) return o;
            const float thin = sqrtf(1.f - t * t), h = m->b * thin, off = fabsf(v);
            o.cut = groove(off, h, l->soft, px) * smooth(0.f, .75f, thin) * leastf(1.f, m->b * 2.f / px);
            o.in = 1.f - smooth(h - px * .5f, h + px * .5f, off);
            o.rim = lip(off, h, px) * thin;
            return o;
        }
        default: {
            // An outline stands upright in the way it points.
            const float k = leastf(m->a, m->b), off = l->loops.n ? loops_off(l->loops.p, l->loops.n, -v / m->b, u / m->a) * k : (hypotf(u / m->a, v / m->b) - 1.f) * k;
            o.in = 1.f - smooth(-px * .5f, px * .5f, off);
            if (half > 0.f) { o.cut = groove(fabsf(off + half), half, l->soft, px); o.rim = lip(fabsf(off + half), half, px); }
            else { o.cut = 1.f - smooth(-k * .5f * l->soft - px * .5f, px * .5f, off); o.rim = lip(off + px, px, px); }
            return o;
        }
    }
}
void punch_run(const PunchLaid *l, RPunchIs is, const Batch *b, Floats out) {
    enum { FEW = 16, NEAR_ = 512 };
    FILL(out, 0.f);
    if (!l->all.n) return;
    if (out.n != b->p.n || b->n.n != b->p.n) give_up("marks asked for places without a way out of them");
    const float reach = l->reach + b->px;
    for (size_t from = 0; from < b->p.n; from += FEW) {
        const size_t n = b->p.n - from < FEW ? b->p.n - from : FEW;
        const V3 *p = SPAN(b->p, from, n), *out_ = SPAN(b->n, from, n);
        float *o = SPAN(out, from, n);
        V3 lo = p[0], hi = p[0];
        for (size_t i = 1; i < n; i++) { lo = lower(lo, p[i]); hi = upper(hi, p[i]); }
        size_t a[3], z[3];
        for (int k = 0; k < 3; k++) { a[k] = cube_on(l, lo.c[k] - reach, k); z[k] = cube_on(l, hi.c[k] + reach, k); }
        uint32_t near[NEAR_];
        size_t many = 0;
        for (size_t c = a[2]; c <= z[2]; c++) for (size_t e = a[1]; e <= z[1]; e++) for (size_t d = a[0]; d <= z[0]; d++) {
            const size_t at = cube_at(l, d, e, c);
            for (uint32_t i = AT(l->start, at), end = AT(l->start, at + 1); i < end && many < NEAR_; i++) {
                const PunchMark *m = &AT(l->all, AT(l->which, i));
                bool far = false;
                for (int k = 0; k < 3; k++) far |= m->at.c[k] < lo.c[k] - reach || m->at.c[k] > hi.c[k] + reach;
                if (!far) near[many++] = l->which.p[i];
            }
        }
        for (size_t i = 0; i < n && many; i++) {
            Has best = {0};
            float each = 0.f, deepest = 0.f;
            for (size_t k = 0; k < many; k++) {
                const PunchMark *m = &l->all.p[near[k]];
                const V3 d = sub(p[i], m->at);
                const float far = dot(d, d);
                if (far > reach * reach || dot(out_[i], m->n) < .2f) continue;
                float u = dot(d, m->u), v = dot(d, m->v);
                // Over a bend it is as long as it would be on a leaf laid round it.
                const float flat = sqrtf(u * u + v * v), by = flat > 1e-9f ? leastf(sqrtf(far) / flat, 1.3f) : 1.f;
                const Has h = has(l, m, u * by, v * by, b->px);
                deepest = mostf(deepest, h.cut);
                best.cut = mostf(best.cut, h.cut * m->deep);
                if (h.in > best.in) { best.in = h.in; each = m->each; }
                best.rim = mostf(best.rim, h.rim);
            }
            switch (is) {
                case PUNCH_IS_CUT: o[i] = best.cut; break;
                case PUNCH_IS_IN: o[i] = best.in; break;
                case PUNCH_IS_RIM: o[i] = best.rim * (1.f - deepest); break;
                default: o[i] = best.in > .5f ? each : 0.f;
            }
        }
    }
}

// ---- what an outline on a photograph shows
void punch_seen(const RFieldSeen *of, const Bvh *tree, const Batch *b, Floats out) {
    FILL(out, 0.f);
    if (out.n != b->p.n || b->n.n != b->p.n) give_up("a photograph asked for places without a way out of them");
    Mem own;
    mem_open(&own);
    PunchLoops loops = {0};
    V2 lo = {{FLT_MAX, FLT_MAX}}, hi = {{-FLT_MAX, -FLT_MAX}};
    const float soft = mostf((float)of->soft, 1.f);
    for (size_t i = 0; i < of->loops.n; i++) {
        V2s one = {0};
        for (size_t k = 0; k < of->loops.p[i].n; k++) { const V2 q = {{(float)of->loops.p[i].p[k].c[0], (float)of->loops.p[i].p[k].c[1]}}; for (int c = 0; c < 2; c++) { lo.c[c] = leastf(lo.c[c], q.c[c] - soft); hi.c[c] = mostf(hi.c[c], q.c[c] + soft); } PUSH(&own, one, q); }
        PUSH(&own, loops, one);
    }
    for (int side = 0; side < (of->both ? 2 : 1); side++) {
        const uint8_t turned = side ? of->both : 0;
        const D3 right = mirrored(of->right, turned), up = mirrored(of->up, turned), back = mirrored(of->back, turned), eye = mirrored(of->from, turned);
        for (size_t i = 0; i < b->p.n; i++) {
            const D3 p = wide(b->p.p[i]), d = dsub(p, eye);
            const double deep = -ddot(d, back), far = dlen(d);
            const float facing = -dot(narrow(d), b->n.p[i]) / mostf((float)far, 1e-9f);
            if (!(deep > 1e-6) || !(facing > .05f)) continue;
            const float x = (float)(of->middle.c[0] + of->f * ddot(d, right) / deep), y = (float)(of->middle.c[1] - of->f * ddot(d, up) / deep);
            if (!(x >= lo.c[0] && x <= hi.c[0] && y >= lo.c[1] && y <= hi.c[1])) continue;
            // Skin that is seen edge on has next to nothing of the photo.
            const float is = (1.f - smooth(-soft, soft, loops_off(loops.p, loops.n, x, y))) * smooth(.05f, .25f, facing);
            if (!(is > out.p[i])) continue;
            const V3 way = unit(narrow(dsub(eye, p))), from = add(b->p.p[i], mul(b->n.p[i], (float)far * 1e-4f + b->px));
            if (tree && bvh_meets(tree, add(from, mul(way, (float)far * 1e-3f)), way, (float)far)) continue;
            out.p[i] = is;
        }
    }
    mem_close(&own);
}
