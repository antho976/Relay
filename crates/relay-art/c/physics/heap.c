// See heap.h.
#include "physics/work.h"
#include "physics/lying.h"
#include "physics/heap.h"
#include "mesh/bvh.h"

// ---- the ground as a net of cells, and sand on it
typedef struct { size_t nx, ny; double x, y, cell; Reals ground, sand, need, top; Floats sill[2]; Ids over; } Net;
#define CELL(g, i, j) ((j) * (g)->nx + (i))
static double mid_x(const Net *g, size_t i) { return g->x + ((double)i + 0.5) * g->cell; }
static double mid_y(const Net *g, size_t j) { return g->y + ((double)j + 0.5) * g->cell; }
static const double UP[] = {0.06, 0.2, 0.45, 0.8, 1.3, 2., 3.};
enum { UPS = sizeof UP / sizeof *UP };
typedef struct { Net *g; const Bvh *tree; const HeapAsk *ask; double from, floor_; } Look;
static void ground_rows(void *of, size_t a, size_t b) {
    const Look *w = of; Net *g = w->g;
    for (size_t j = a; j < b; j++) for (size_t i = 0; i < g->nx; i++) {
        const double x = mid_x(g, i), y = mid_y(g, j); double from = w->from, near = MOST_D;
        // From as high as the nearest place it is poured at says.
        for (size_t k = 0; k < w->ask->at.n; k++) { const HeapSpot *s = &w->ask->at.p[k]; const double d = hypot(s->at.c[0] - x, s->at.c[1] - y); if (d < near) { near = d; from = s->high ? s->at.c[2] : w->from; } }
        Hit h; const bool is = w->tree && bvh_ray(w->tree, thin(d3(x, y, from)), v3(0.f, 0.f, -1.f), 1e6f, &h);
        double z = is ? from - (double)h.t : w->floor_; Hit up;
        // What begins in a wall comes out on top of it: it leaves through the back of a face.
        for (int go = 0; w->tree && from < w->from && go < 64 && bvh_ray(w->tree, thin(d3(x, y, from)), v3(0.f, 0.f, 1.f), 1e6f, &up); go++) {
            const Tri3 *t = &AT(w->tree->tris, up.tri); const V3 n = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
            if (!(n.c[2] > 0.f)) break;
            z = from + (double)up.t; from = z + 1e-4;
        }
        g->ground.p[CELL(g, i, j)] = z;
    }
}
static void sill_rows(void *of, size_t a, size_t b) {
    const Look *w = of; Net *g = w->g;
    for (size_t j = a; j < b; j++) for (size_t i = 0; i < g->nx; i++) for (size_t k = 0; k < 2; k++) {
        const size_t c = CELL(g, i, j), i2 = i + (k == 0), j2 = j + (k == 1); float low = 0.f;
        if (i2 >= g->nx || j2 >= g->ny) { g->sill[k].p[c] = 1e9f; continue; }
        const double at = most(g->ground.p[c], g->ground.p[CELL(g, i2, j2)]);
        for (size_t u = 0; w->tree && at > -1e8 && u < UPS; u++) {
            const V3 p = thin(d3(mid_x(g, i), mid_y(g, j), at + UP[u])), q = thin(d3(mid_x(g, i2), mid_y(g, j2), at + UP[u]));
            if (!bvh_between(w->tree, p, q, &(Hit){0})) break;
            low = u + 1 < UPS ? (float)UP[u + 1] : 1e9f;
        }
        g->sill[k].p[c] = low > 0.f ? (float)at + low : -1e9f;
    }
}
/// Sand slides until none of it is steeper than `steep`.
static void slide(Mem *m, Net *g, double steep, int rounds) {
    Reals go = {0}; const double most_ = steep * g->cell;
    SIZED(m, go, g->sand.n);
    for (int round_ = 0; round_ < rounds; round_++) {
        double moved = 0.;
        FILL(go, 0.);
        for (size_t j = 0; j < g->ny; j++) for (size_t i = 0; i < g->nx; i++) for (size_t k = 0; k < 2; k++) {
            const size_t a = CELL(g, i, j), b = a + (k ? g->nx : 1);
            if ((k ? j + 1 >= g->ny : i + 1 >= g->nx) || (g->sand.p[a] <= 0. && g->sand.p[b] <= 0.)) continue;
            const double ha = g->ground.p[a] + g->sand.p[a], hb = g->ground.p[b] + g->sand.p[b], d = ha - hb;
            if (fabs(d) <= most_) continue;
            const size_t up = d > 0. ? a : b; const double high = most(ha, hb), over = high - (double)g->sill[k].p[a];
            const double much = least(least((fabs(d) - most_) * 0.2, g->sand.p[up] * 0.24), over);
            if (!(much > 0.)) continue;
            go.p[up] -= much; go.p[up == a ? b : a] += much; moved = most(moved, much);
        }
        for (size_t c = 0; c < go.n; c++) g->sand.p[c] = most(g->sand.p[c] + go.p[c], 0.);
        if (moved < 2e-4) break;
    }
}
/// A noise of the place, -1 to 1, in lumps `size` wide.
static double lumps(uint64_t seed, double x, double y, double size) {
    const double u = x / size, v = y / size, i = floor(u), j = floor(v); double c[4];
    for (int k = 0; k < 4; k++) { PhDice d = {seed ^ (uint64_t)(whole(i) + (k & 1)) * 0x9E3779B97F4A7C15ull ^ (uint64_t)(whole(j) + (k >> 1)) * 0xC2B2AE3D27D4EB4Full}; c[k] = phdice_from(&d, -1., 1.); }
    const double a = smooth(u - i), b = smooth(v - j);
    return (c[0] * (1. - a) + c[1] * a) * (1. - b) + (c[2] * (1. - a) + c[3] * a) * b;
}
/// The core: each cell a square of its own, its corners as high as the cells round them that no wall parts from it.
static void cored(Mem *m, const Net *g, const Reals *core, Heap *out) {
    Ids at[4]; Mem few; mem_open(&few);
    for (int k = 0; k < 4; k++) { at[k] = (Ids){0}; SIZED(&few, at[k], g->sand.n); FILL(at[k], UINT32_MAX); }
#define OPEN(k, c, h) ((double)g->sill[k].p[c] < (h) + 0.05)
    for (size_t j = 0; j <= g->ny; j++) for (size_t i = 0; i <= g->nx; i++) {
        // The four cells about a corner, in turn round it; which of its own corners it is for each.
        static const int DI[4] = {-1, 0, 0, -1}, DJ[4] = {-1, -1, 0, 0};
        size_t c[4]; bool is[4]; int lot[4] = {0, 1, 2, 3}; bool any = false;
        for (int k = 0; k < 4; k++) {
            is[k] = !((i == 0 && DI[k] < 0) || (j == 0 && DJ[k] < 0) || (i == g->nx && DI[k] == 0) || (j == g->ny && DJ[k] == 0));
            c[k] = is[k] ? CELL(g, i + (size_t)(DI[k] + 1) - 1, j + (size_t)(DJ[k] + 1) - 1) : 0; any = any || (is[k] && core->p[c[k]] > 0.);
        }
        if (!any) continue;
        const size_t edge[4][2] = {{0, c[0]}, {1, c[1]}, {0, c[3]}, {1, c[0]}}; const int ends[4][2] = {{0, 1}, {1, 2}, {3, 2}, {0, 3}};
        for (int go = 0; go < 3; go++) for (int e = 0; e < 4; e++) {
            const int a = ends[e][0], b = ends[e][1];
            if (!is[a] || !is[b]) continue;
            const double h = most(g->ground.p[c[a]] + core->p[c[a]], g->ground.p[c[b]] + core->p[c[b]]);
            // Of what lies on a wall and at its foot no one skin is made.
            const double step = fabs(g->ground.p[c[a]] + core->p[c[a]] - g->ground.p[c[b]] - core->p[c[b]]);
            if (step < g->cell * 2.5 && OPEN(edge[e][0], edge[e][1], h)) { const int l = lot[a] < lot[b] ? lot[a] : lot[b]; lot[a] = lot[b] = l; }
        }
        for (int l = 0; l < 4; l++) {
            double sum = 0., many = 0.; bool with = false, ends_ = false;
            for (int k = 0; k < 4; k++) if (is[k] && lot[k] == l) { sum += g->ground.p[c[k]] + core->p[c[k]]; many += 1.; with = with || core->p[c[k]] > 0.; ends_ = ends_ || !(core->p[c[k]] > 0.); }
            // Where it ends it goes down into the ground.
            if (ends_ && with) { sum = 0.; for (int k = 0; k < 4; k++) if (is[k] && lot[k] == l) sum += g->ground.p[c[k]] - 0.03; }
            if (!with || !(sum / many > -1e8)) continue;
            for (int k = 0; k < 4; k++) if (is[k] && lot[k] == l) at[k].p[c[k]] = (uint32_t)out->core.n;
            PUSH(m, out->core, thin(d3(g->x + (double)i * g->cell, g->y + (double)j * g->cell, sum / many)));
        }
    }
    for (size_t c = 0; c < core->n; c++) {
        // A cell is the last of the four about its low corner, and so on round.
        const uint32_t p = at[2].p[c], q = at[3].p[c], r = at[0].p[c], s = at[1].p[c];
        if (!(core->p[c] > 0.) || p == UINT32_MAX || q == UINT32_MAX || r == UINT32_MAX || s == UINT32_MAX) continue;
        PUSH(m, out->core_tris, ((Tri){{p, q, r}})); PUSH(m, out->core_tris, ((Tri){{p, r, s}}));
    }
    mem_close(&few);
}

// ---- pieces
typedef struct { const PhThing *t; double far, volume, size; bool long_; } Kind_;       // size: how large it is as a whole at size 1; far: how far it reaches from its middle
LIST(Kind_, Kinds);
typedef struct { uint32_t of; double size; int turn; double order; } Next;
LIST(Next, Nexts);
/// A body's shapes at a size: what is told of a hull is as long as it is, but for how its corners hang together.
static const Convexes *sized(Mem *m, const Convexes *of, double by) {
    Convexes *o = FRESH(m, Convexes);
    for (size_t i = 0; i < of->n; i++) {
        Convex c = of->p[i]; D3s p = {0}; ConvexSides s = {0};
        for (size_t k = 0; k < c.p.n; k++) PUSH(m, p, dmul(c.p.p[k], by));
        for (size_t k = 0; k < c.sides.n; k++) { ConvexSide x = c.sides.p[k]; x.d *= by; PUSH(m, s, x); }
        c.p = p; c.sides = s; c.r *= by; c.middle = dmul(c.middle, by); c.reach *= by; c.lo = dmul(c.lo, by); c.hi = dmul(c.hi, by);
        PUSH(m, *o, c);
    }
    return o;
}
typedef struct { const HeapAsk *ask; Mem *m; Kinds *to; } Making;
static void kinds_some(void *of, size_t a, size_t b) {
    const Making *w = of; const PhMade made = {.of = w->ask->stuff};
    for (size_t i = a; i < b; i++) {
        const HeapKind *k = &w->ask->of.p[i]; Box3 box;
        if (!mesh_box(k->mesh, &box)) continue;
        const double big = (double)len(sub(box.hi, box.lo)) * k->hi;
        PhThing *t = thing_new(w->m, "piece", k->mesh, (Words){w->ask->mats.p, w->ask->mats.n, w->ask->mats.cap}, &made, big < 0.45 ? 1 : big < 1.2 ? 4 : 10, 1);
        // What a hull has more corners than a stone needs is left out: the outermost some ways round stay.
        for (size_t s = 0; s < t->shapes.n; s++) {
            Convex *c = &t->shapes.p[s], less;
            if (c->p.n <= 8 || c->r > 1e-6) continue;
            // A brick with its edges off is a box of eight; else the six ways between as well; else some all round.
            const D3 l = dsub(c->hi, c->lo); const double was = convex_volume(c);
            for (int how = 0; how < 3; how++) {
                D3s few = {0}; Ids had = {0}; const int many = how == 0 ? 8 : how == 1 ? 14 : 26;
                if ((size_t)many >= c->p.n + 8) break;
                for (int q = 0; q < many; q++) {
                    const double z = 1. - (2. * q + 1.) / 26., r = sqrt(1. - z * z), an = q * 2.399963229728653; D3 way = d3(cos(an) * r, sin(an) * r, z); bool is = false;
                    if (how < 2) way = q < 8 ? d3((q & 1 ? 1. : -1.) / most(l.c[0], 1e-6), (q & 2 ? 1. : -1.) / most(l.c[1], 1e-6), (q & 4 ? 1. : -1.) / most(l.c[2], 1e-6)) : d3((q - 8) / 2 == 0 ? q % 2 * 2. - 1. : 0., (q - 8) / 2 == 1 ? q % 2 * 2. - 1. : 0., (q - 8) / 2 == 2 ? q % 2 * 2. - 1. : 0.);
                    const uint32_t at = (uint32_t)convex_far(c, way, 0);
                    for (size_t h = 0; h < had.n; h++) is = is || had.p[h] == at;
                    if (!is) { PUSH(w->m, had, at); PUSH(w->m, few, c->p.p[at]); }
                }
                if (few.n >= 4 && convex_hull(w->m, few, &less) && (how == 2 || convex_volume(&less) > was * 0.88)) { *c = less; break; }
            }
        }
        double volume = 0., far = 0.;
        for (size_t s = 0; s < t->shapes.n; s++) { volume += convex_volume(&t->shapes.p[s]); far = most(far, dlen(dsub(t->shapes.p[s].middle, t->heft.at)) + t->shapes.p[s].reach); }
        const D3 l = dsub(t->hi, t->lo); const double long_ = most(most(l.c[0], l.c[1]), l.c[2]), least_ = least(least(l.c[0], l.c[1]), l.c[2]), mid = l.c[0] + l.c[1] + l.c[2] - long_ - least_;
        w->to->p[i] = (Kind_){t, far, volume, dlen(l), long_ > 2.6 * most(mid, 1e-9)};
    }
}
typedef struct { D3 lo, hi; } Room_;
/// How high a body is over a place, where it is.
static bool high_at(const PhBody *b, const D33 *r, double x, double y, double *z) {
    bool any = false;
    for (size_t s = 0; s < b->shapes->n; s++) {
        const Convex *c = &b->shapes->p[s]; double lo = -MOST_D, hi = MOST_D; bool out = !c->sides.n;
        for (size_t k = 0; k < c->sides.n && !out; k++) {
            const D3 n = d33_on(r, c->sides.p[k].n); const double d = c->sides.p[k].d + c->r + ddot(n, b->at.x), left = d - n.c[0] * x - n.c[1] * y;
            if (n.c[2] > 1e-9) hi = least(hi, left / n.c[2]); else if (n.c[2] < -1e-9) lo = most(lo, left / n.c[2]); else out = left < 0.;
        }
        if (!out && lo <= hi && hi < MOST_D && (!any || hi > *z)) { any = true; *z = hi; }
    }
    return any;
}
static void box_of(const PhBody *b, D3 *lo, D3 *hi) {
    const D33 r = dq_mat(b->at.q); *lo = d3(MOST_D, MOST_D, MOST_D); *hi = d3(-MOST_D, -MOST_D, -MOST_D);
    for (size_t s = 0; s < b->shapes->n; s++) for (size_t k = 0; k < b->shapes->p[s].p.n; k++) { const D3 p = dadd(d33_on(&r, b->shapes->p[s].p.p[k]), b->at.x); *lo = dlower(*lo, p); *hi = dupper(*hi, p); }
}
typedef struct { size_t i0, i1, j0, j1; } Span;
static bool span_of(const Net *g, D3 lo, D3 hi, Span *s) {
    const double a = floor((lo.c[0] - g->x) / g->cell), b = floor((hi.c[0] - g->x) / g->cell), c = floor((lo.c[1] - g->y) / g->cell), d = floor((hi.c[1] - g->y) / g->cell);
    if (!(b >= 0. && d >= 0. && a < (double)g->nx && c < (double)g->ny)) return false;
    *s = (Span){place(a), place(least(b, (double)g->nx - 1.)), place(c), place(least(d, (double)g->ny - 1.))};
    return true;
}
#define CELLS(g, s, c) for (size_t j_ = (s).j0; j_ <= (s).j1; j_++) for (size_t c = CELL(g, (s).i0, j_); c <= CELL(g, (s).i1, j_); c++)
typedef struct { PhBody b; uint32_t of; double size; D3 lo, hi; int tries; } Lying;
LIST(Lying, Lyings);

static int by_order(const Next *a, const Next *b) { return a->turn != b->turn ? a->turn < b->turn ? -1 : 1 : a->order < b->order ? -1 : a->order > b->order; }
static void in_turn(Mem *m, Nexts *l) {
    // Merged run by run: equals stay as they were.
    Nexts spare = {0}; SIZED(m, spare, l->n); Next *a = l->p, *b = spare.p; const size_t n = l->n;
    for (size_t run = 1; run < n; run *= 2) {
        for (size_t from = 0; from < n; from += run * 2) { const size_t mid = from + run < n ? from + run : n, to = mid + run < n ? mid + run : n; size_t i = from, j = mid; for (size_t k = from; k < to; k++) b[k] = i < mid && (j >= to || by_order(&a[i], &a[j]) <= 0) ? a[i++] : a[j++]; }
        Next *c = a; a = b; b = c;
    }
    if (a != l->p) copy(l->p, a, n * sizeof *a);
}
/// So deep a cover, in pieces: the large ones as many as are told, of the small ones what is left of it.
static Nexts chosen(Mem *m, const HeapAsk *ask, const Kinds *kinds, double room, PhDice *d, size_t *under) {
    Keyeds k = {0}, spare = {0}; Nexts o = {0}; double left = room, all = 0.; Reals each = {0}, num = {0};
    SIZED(m, num, kinds->n); FILL(num, 0.);
    for (size_t i = 0; i < kinds->n; i++) {
        const HeapKind *h = &ask->of.p[i]; const double s = cbrt((square(h->lo) + square(h->hi)) * (h->lo + h->hi) / 4.);
        PUSH(m, each, kinds->p[i].volume * s * s * s); all += each.p[i] * (double)h->n;
        PUSH(m, k, (Keyed){~dkey(each.p[i]), (uint32_t)i});
    }
    sort_keyed(m, &k, &spare, 1);
    for (size_t q = 0; q < k.n; q++) {
        const size_t i = k.p[q].v; const HeapKind *h = &ask->of.p[i]; const double own = each.p[i] * (double)h->n; size_t n = h->n;
        if (!kinds->p[i].t || !h->n) continue;
        // No kind takes more than half of what is left, but in step with the rest.
        if (all > left && !h->as_it_is) n = place(ceil((double)h->n * most(left / all, least(1., left * 0.4 / own))));
        if (n > h->n) n = h->n;
        *under += h->n - n; left = most(left - each.p[i] * (double)n, 0.); all = most(all - own, 1e-12);
        num.p[i] = (double)n;
    }
    // Too many to be drawn: each kind gets of the triangles what it would cover of the heap.
    Reals few = {0}; double rest = ask->tris; bool full = false;
    for (size_t i = 0; i < num.n; i++) PUSH(m, few, ask->tris > 0. ? -1. : num.p[i]);
    while (ask->tris > 0. && !full) {
        double sum = 0.; full = true;
        for (size_t i = 0; i < num.n; i++) if (few.p[i] < 0.) sum += num.p[i] * square(cbrt(each.p[i]));
        const double now = rest;
        for (size_t i = 0; i < num.n; i++) if (few.p[i] < 0. && (!(sum > 0.) || now * square(cbrt(each.p[i])) / sum >= ask->of.p[i].tris)) { few.p[i] = num.p[i]; rest = most(rest - num.p[i] * ask->of.p[i].tris, 0.); full = false; }
        if (full) for (size_t i = 0; i < num.n; i++) if (few.p[i] < 0.) few.p[i] = ceil(rest * num.p[i] * square(cbrt(each.p[i])) / sum / ask->of.p[i].tris);
    }
    for (size_t q = 0; q < k.n; q++) {
        const size_t i = k.p[q].v; const HeapKind *h = &ask->of.p[i]; const size_t n = (size_t)(h->as_it_is ? num.p[i] : least(num.p[i], few.p[i]));
        *under += (size_t)num.p[i] - n;
        for (size_t c = 0; c < n; c++) {
            const double s = h->lo * pow(h->hi / h->lo, phdice_one(d)), turn = phdice_one(d), order = phdice_from(d, 0.75, 1.33);
            PUSH(m, o, ((Next){(uint32_t)i, s, h->as_it_is ? 0 : (int)floor(turn * turn * 4.), -kinds->p[i].size * s * order}));
        }
    }
    in_turn(m, &o);
    return o;
}

typedef struct { const HeapAsk *ask; Net *g; const Kinds *kinds; const PhGround *ground, *core; PhDice *d; double floor_; Heap *out; Mem *keep; Lyings all, on_way; } Pour;       // on_way: those of the last lot that had not come to rest: they go on in the next
/// One lot: let go of side by side over what lies there, and left to come to rest.
static bool lot(Pour *w, Nexts *next, size_t *from) {
    Net *g = w->g; Mem own_, *m = &own_; mem_open(m);
    World o = phworld_new(m, w->ask->threads); Flags taken_ = {0}; Reals sum = {0}; Lyings fall = {0}; Ats body = {0}; double total = 0., high = -MOST_D;
    enum { LOT = 700, TRIES = 14 };
    o.has_floor = !w->ground; o.floor = w->floor_;
    o.dt = 1. / 100.; o.steps = 2;
    phworld_alone(&o, true); phworld_slow(&o, 3.5);
    if (w->ground) PUSH(m, o.ground, ((PhLand){w->ground, 0.75, 0.05}));
    if (w->core) PUSH(m, o.ground, ((PhLand){w->core, 1.7, 0.02}));
    SIZED(m, taken_, g->top.n); FILL(taken_, 0);
    for (size_t c = 0; c < g->need.n; c++) { total += most(g->need.p[c], 0.) + 1e-9 * g->sand.p[c]; PUSH(m, sum, total); }
    size_t failed = 0; const bool last = *from >= next->n;
    for (size_t i = 0; i < w->on_way.n; i++) {
        Lying l = w->on_way.p[i]; Span s; D3 lo, hi;
        l.b.damp = last ? 3. : 0.4; box_of(&l.b, &lo, &hi);
        if (span_of(g, lo, hi, &s)) CELLS(g, s, c) taken_.p[c] = 1;
        PUSH(m, fall, l); PUSH(m, body, phworld_add(&o, l.b));
    }
    w->on_way.n = 0;
    while (*from < next->n && fall.n < LOT && failed < 40) {
        Next *x = &next->p[*from]; const Kind_ *k = &w->kinds->p[x->of]; const HeapKind *h = &w->ask->of.p[x->of]; bool is = false;
        const Convexes *shapes = sized(w->keep, &k->t->shapes, x->size); Heft heft = k->t->heft; const double s3 = x->size * x->size * x->size;
        // About its own middle of weight, as a body is.
        heft.at = dmul(heft.at, x->size); heft.mass *= s3; for (int q = 0; q < 3; q++) heft.inertia.r[q] = dmul(heft.inertia.r[q], s3 * x->size * x->size);
        PhBody b = phbody_new(w->keep, "piece", shapes, &heft, DPOSE_HERE);
        b.friction = most(k->t->stuff.friction, 0.6); b.bounce = 0.02; b.roll = k->t->stuff.roll * k->size * x->size * 0.2; b.damp = 0.4;
        for (int go = 0; go < TRIES && !is; go++) {
            D3 lo, hi; Span s; double z0 = -MOST_D; size_t spot = 0;
            if (h->as_it_is) {
                const double u = phdice_from(w->d, -1., 1.), v = phdice_from(w->d, -1., 1.), t0 = phdice_from(w->d, -.5, .5), t1 = phdice_from(w->d, -.5, .5), t2 = phdice_from(w->d, -.5, .5); D3 at = heft.at; size_t i = 0, j = 0;
                i = place((at.c[0] - g->x) / g->cell); j = place((at.c[1] - g->y) / g->cell);
                const double drop = i < g->nx && j < g->ny ? most(at.c[2] - g->ground.p[CELL(g, i, j)], 0.) : 0., wide_ = least(0.1 + 0.3 * drop + 0.06 * go, 2.5);
                b.at = (DPose){d3(at.c[0] + u * wide_, at.c[1] + v * wide_, at.c[2]), dq_exp(dmul(d3(t0, t1, t2), least(drop * 2., 3.)))};
            } else {
                const double t = phdice_one(w->d) * total; size_t l = 0, r = sum.n - 1;
                while (l < r) { const size_t q = (l + r) / 2; if (sum.p[q] < t) l = q + 1; else r = q; }
                const double u = phdice_one(w->d), v = phdice_one(w->d), a = phdice_from(w->d, 0., TAU_), e0 = phdice_from(w->d, -1., 1.), e1 = phdice_from(w->d, -1., 1.);
                // A board or a slab comes down flat enough to stay under what is over it, a brick any way round.
                Dq q = phdice_turn(w->d);
                if (k->long_ || k->size * x->size > 0.7) {
                    const D3 l3 = dsub(k->t->hi, k->t->lo); int thin_ = 0; for (int c = 1; c < 3; c++) if (l3.c[c] < l3.c[thin_]) thin_ = c;
                    const D3 up = d3(thin_ == 0, thin_ == 1, thin_ == 2); const Dq lies = dq_between(up, d3(0., 0., phdice_one(w->d) < 0.5 ? 1. : -1.));
                    q = dq_mul(dq_mul(dq_exp(d3(e0 * 0.45, e1 * 0.45, 0.)), dq_exp(DUP(a))), lies);
                }
                spot = l;
                b.at = (DPose){d3(g->x + ((double)(l % g->nx) + u) * g->cell, g->y + ((double)(l / g->nx) + v) * g->cell, 0.), dq_norm(q)};
            }
            box_of(&b, &lo, &hi);
            // With some room about it: a wall that begins between two of the net's lines is not to be begun in.
            const D3 room = d3(g->cell * 0.75, g->cell * 0.75, 0.);
            if (!span_of(g, dsub(lo, room), dadd(hi, room), &s)) break;
            is = true;
            CELLS(g, s, c) { is = is && !taken_.p[c]; z0 = most(z0, g->top.p[c]); }
            // No piece begins in a wall.
            const double low = h->as_it_is ? z0 : g->top.p[spot];
            if (!h->as_it_is && z0 > low + most(1.2, hi.c[2] - lo.c[2])) is = false;
            if (!is || !(z0 > -1e8)) { is = false; continue; }
            b.at.x.c[2] += z0 + 0.012 - lo.c[2];
            b.v = d3(0., 0., -0.8);
            CELLS(g, s, c) taken_.p[c] = 1;
        }
        if (!is) {
            // Not now: it takes the place of one farther on, or is given up once there is nothing else.
            failed++;
            if (!fall.n && failed >= 40) { if (h->as_it_is) { if (!w->out->lost++) w->out->lost_at = heft.at; } else w->out->under++; (*from)++; }
            else if (*from + 1 < next->n) { const size_t to = *from + 1 + (size_t)(phdice_roll(w->d) % 60); if (to < next->n) { const Next y = *x; *x = next->p[to]; next->p[to] = y; } }
            continue;
        }
        PUSH(m, fall, ((Lying){.b = b, .of = x->of, .size = x->size}));
        PUSH(m, body, phworld_add(&o, b));
        high = most(high, b.at.x.c[2]);
        (*from)++;
    }
    if (!fall.n) { mem_close(m); return true; }
    // Of what lies there only what can be met: some of its top is the top of all.
    const size_t moving = o.bodies.n;
    for (size_t i = 0; i < w->all.n; i++) {
        const Lying *l = &w->all.p[i]; Span s; bool shows = false;
        if (!span_of(g, l->lo, l->hi, &s)) continue;
        const D3 margin = d3(1., 1., 0.); Span near; bool met = false;
        if (span_of(g, dsub(l->lo, margin), dadd(l->hi, margin), &near)) CELLS(g, near, c) met = met || taken_.p[c];
        if (!met) continue;
        CELLS(g, s, c) shows = shows || g->top.p[c] < l->hi.c[2] + 0.02;
        if (shows) phworld_add(&o, l->b);
    }
    const double end = 3.; bool going = true;
    for (size_t step = 0; going && o.time < end; step++) {
        phworld_step(&o);
        size_t loud = 0;
        for (size_t i = 0; i < moving; i++) {
            PhBody *b = &o.bodies.p[i];
            if (b->gone) continue;
            if (b->at.x.c[2] < w->floor_ - 3.) b->gone = true;
            loud += !b->asleep && (ddot(b->v, b->v) > 0.0016 || o.time < 0.5);
            // It has slowed down once and lies among others: held back more and more.
            if (o.time > 0.35 && ddot(b->v, b->v) < 0.09) b->damp = least(b->damp + 0.15, 14.);
        }
        // The last few of many are held where they are.
        going = loud > (o.time > 1.5 ? moving / 25 : moving / 100);
        if (step % 16 == 0 && w->ask->go_on && !w->ask->go_on(w->ask->of_)) { mem_close(m); return false; }
    }
    w->out->seconds += o.time;
    for (size_t i = 0; i < fall.n; i++) {
        PhBody b = o.bodies.p[body.p[i]]; Lying l = fall.p[i]; Span s;
        if (b.gone) { if (!w->out->lost++) w->out->lost_at = l.b.at.x; continue; }
        if (!b.asleep && (dlen(b.v) > 0.06 || dlen(b.w) > 0.8) && l.tries < 6) { l.b = b; l.tries++; PUSH(w->keep, w->on_way, l); continue; }
        if (!b.asleep && dlen(b.v) > 0.25) { if (!w->out->rock++) w->out->rock_at = b.at.x; }
        b.mass = 0.; b.inertia = D33_NONE; b.v = b.w = D0; b.asleep = false;
        l.b = b;
        box_of(&b, &l.lo, &l.hi);
        if (span_of(g, l.lo, l.hi, &s)) {
            const D33 r = dq_mat(b.at.q);
            for (size_t j = s.j0; j <= s.j1; j++) for (size_t c = CELL(g, s.i0, j); c <= CELL(g, s.i1, j); c++) {
                double z; const double part = w->kinds->p[l.of].volume * l.size * l.size * l.size / ((double)((s.i1 - s.i0 + 1) * (s.j1 - s.j0 + 1)) * square(g->cell)) / 0.6;
                g->need.p[c] -= part;
                if (high_at(&b, &r, mid_x(g, c % g->nx), mid_y(g, j), &z)) g->top.p[c] = most(g->top.p[c], z);
            }
        }
        PUSH(w->keep, w->all, l);
    }
    mem_close(m);
    return true;
}

const char *heap_pour(Mem *mem, const HeapAsk *ask, Heap *out) {
    Mem own_, *m = &own_; mem_open(m);
    const char *why = NULL; Kinds kinds = {0}; Net g = {0}; double volume = 0., span = 0., cover_ = 0., many = 0.; bool all_own = true; PhDice d = {ask->seed * 0x9E3779B97F4A7C15ull + 71};
    *out = (Heap){0};
    SIZED(m, kinds, ask->of.n); FILL(kinds, ((Kind_){0}));
    share(ask->of.n, 1, ask->threads, kinds_some, &(Making){ask, m, &kinds});
    for (size_t i = 0; i < kinds.n; i++) {
        const HeapKind *h = &ask->of.p[i]; const double s = cbrt((square(h->lo) + square(h->hi)) * (h->lo + h->hi) / 4.);
        volume += kinds.p[i].volume * s * s * s * (double)h->n; many += (double)h->n; { const double r = cbrt(most(kinds.p[i].volume, 0.)) * s; span += r * r * r * (double)h->n; cover_ += r * r * (double)h->n; } all_own = all_own && h->as_it_is;
    }
#define NO(...) do { why = rig_words(mem, __VA_ARGS__); mem_close(m); return why; } while (0)
    if (!(many > 0.) || !(volume > 0.)) NO("there is nothing to let fall: the pieces have no volume, or n is 0");
    if (!ask->at.n && !all_own) NO("heap() is not told where: at=[(x, y), ..]");
    // As large as what covers most: a thousand chips are not what a heap is made of, nor is its one slab.
    const double usual = span / cover_;
    // As far as sand of that much could lie about each place.
    D3 lo = d3(MOST_D, MOST_D, MOST_D), hi = d3(-MOST_D, -MOST_D, -MOST_D), glo = lo, ghi = hi; double much = 0.;
    for (size_t i = 0; i < ask->on.n; i++) for (int k = 0; k < 3; k++) { glo = dlower(glo, ask->on.p[i].p[k]); ghi = dupper(ghi, ask->on.p[i].p[k]); }
    if (!ask->on.n) { glo.c[2] = 0.; ghi.c[2] = 0.; }
    for (size_t i = 0; i < ask->at.n; i++) much += ask->at.p[i].much;
    if (ask->at.n && !(much > 0.)) NO("heap(at=): how much falls at a place is over 0");
    const double steep = tan(in_radians(ask->steep));
    for (size_t i = 0; i < ask->at.n; i++) { const HeapSpot *s = &ask->at.p[i]; const double r = s->wide * 1.3 + cbrt(3. * volume / 0.55 * s->much / much / PI_ / steep / steep) * 1.15 + usual * 4.; const D3 by = d3(r, r, 0.); lo = dlower(lo, dsub(s->at, by)); hi = dupper(hi, dadd(s->at, by)); }
    for (size_t i = 0; i < kinds.n; i++) if (ask->of.p[i].as_it_is && kinds.p[i].t) { const double r = 3. + kinds.p[i].far; lo = dlower(lo, dsub(kinds.p[i].t->heft.at, d3(r, r, 0.))); hi = dupper(hi, dadd(kinds.p[i].t->heft.at, d3(r, r, 0.))); }
    if (ask->on.n) for (int k = 0; k < 2; k++) { lo.c[k] = most(lo.c[k], glo.c[k]); hi.c[k] = least(hi.c[k], ghi.c[k]); }
    const double wide_ = most(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]);
    if (!(hi.c[0] > lo.c[0] && hi.c[1] > lo.c[1])) NO("heap(at=): there is nothing of on= under it: it lies from (%.2f, %.2f) to (%.2f, %.2f)", glo.c[0], glo.c[1], ghi.c[0], ghi.c[1]);
    g.cell = most(within(usual * 0.7, 0.004, 0.15), wide_ / 420.); g.x = lo.c[0]; g.y = lo.c[1];
    g.nx = place(ceil((hi.c[0] - lo.c[0]) / g.cell)) + 1; g.ny = place(ceil((hi.c[1] - lo.c[1]) / g.cell)) + 1;
    const size_t cells = g.nx * g.ny;
    SIZED(m, g.ground, cells); SIZED(m, g.sand, cells); SIZED(m, g.need, cells); SIZED(m, g.top, cells); SIZED(m, g.sill[0], cells); SIZED(m, g.sill[1], cells); FILL(g.sand, 0.);
    // Only what stands near is looked at.
    PhTris near = {0}; Tri3s flat = {0};
    for (size_t i = 0; i < ask->on.n; i++) {
        const D3 *p = ask->on.p[i].p; const D3 a = dlower(dlower(p[0], p[1]), p[2]), b = dupper(dupper(p[0], p[1]), p[2]);
        if (a.c[0] > hi.c[0] + 1. || b.c[0] < lo.c[0] - 1. || a.c[1] > hi.c[1] + 1. || b.c[1] < lo.c[1] - 1.) continue;
        PUSH(m, near, ask->on.p[i]); PUSH(m, flat, ((Tri3){{thin(p[0]), thin(p[1]), thin(p[2])}}));
    }
    const Bvh tree = near.n ? bvh_new(m, flat, ask->threads) : (Bvh){0};
    const Look look = {&g, near.n ? &tree : NULL, ask, ghi.c[2] + 1., near.n ? -1e9 : 0.};
    share(g.ny, 4, ask->threads, ground_rows, (void *)&look);
    share(g.ny, 4, ask->threads, sill_rows, (void *)&look);
    // The sand: thrown about each place, in lumps, and slid down.
    double sum = 0.; const uint64_t seed = ask->seed * 1009u + 5; Flags met = {0}; Ids way = {0};
    SIZED(m, met, cells);
    for (size_t k = 0; k < ask->at.n; k++) {
        // Only where one comes from there on foot, up no higher step than a knee's: not on the wall it lies against, nor in the room behind it.
        const HeapSpot *s = &ask->at.p[k]; const double r = most(s->wide * 0.5, g.cell), x = (s->at.c[0] - g.x) / g.cell, y = (s->at.c[1] - g.y) / g.cell; const size_t i0 = place(within(x, 0., (double)g.nx - 1.)), j0 = place(within(y, 0., (double)g.ny - 1.));
        FILL(met, 0); way.n = 0; PUSH(m, way, (uint32_t)CELL(&g, i0, j0)); met.p[way.p[0]] = 1;
        for (size_t at = 0; at < way.n; at++) {
            const size_t c = way.p[at], i = c % g.nx, j = c / g.nx; const double q = square((mid_x(&g, i) - s->at.c[0]) / r) + square((mid_y(&g, j) - s->at.c[1]) / r);
            if (g.ground.p[c] > -1e8 && q < 9.) g.sand.p[c] += s->much / much / (r * r) * exp(-0.5 * q);
            const size_t to[4] = {i ? c - 1 : c, i + 1 < g.nx ? c + 1 : c, j ? c - g.nx : c, j + 1 < g.ny ? c + g.nx : c}, edge[4] = {i ? c - 1 : c, c, j ? c - g.nx : c, c};
            for (int e = 0; e < 4; e++) {
                const double up = g.ground.p[to[e]] - g.ground.p[c];
                if (met.p[to[e]] || up > most(0.35, 2. * g.cell) || (double)g.sill[e / 2].p[edge[e]] > most(g.ground.p[c], g.ground.p[to[e]]) + 0.5) continue;
                met.p[to[e]] = 1; PUSH(m, way, (uint32_t)to[e]);
            }
        }
    }
    for (size_t j = 0; j < g.ny; j++) for (size_t i = 0; i < g.nx; i++) {
        const size_t c = CELL(&g, i, j);
        g.sand.p[c] *= most(1. + 0.45 * lumps(seed, mid_x(&g, i), mid_y(&g, j), usual * 14.) + 0.3 * lumps(seed + 1, mid_x(&g, i), mid_y(&g, j), usual * 6.), 0.1);
        sum += g.sand.p[c];
    }
    if (ask->at.n && !(sum > 0.)) NO("heap(at=): there is nothing of on= under any of its places");
    for (size_t c = 0; c < cells && sum > 0.; c++) g.sand.p[c] *= volume / 0.55 / square(g.cell) / sum;
    slide(m, &g, steep, 1200);
    // Rubble has no peaks: the top is rounded over some pieces' width.
    slide(m, &g, 0., (int)within(square(usual * 1.8 / g.cell) / 0.4, 2., 80.));
    // How deep the pieces lie, and the core under them.
    double big = 0.; for (size_t i = 0; i < kinds.n; i++) if (ask->of.p[i].n) big = most(big, cbrt(most(kinds.p[i].volume, 0.)) * ask->of.p[i].hi);
    const double cover = ask->cover > 0. ? ask->cover : most(usual * 2.4, least(big, usual * 3.4)); Reals core = {0}; double room = 0., heaped = 0.;
    SIZED(m, core, cells);
    for (size_t j = 0; j < g.ny; j++) for (size_t i = 0; i < g.nx; i++) {
        const size_t c = CELL(&g, i, j); const double deep = cover * (1. + 0.35 * lumps(seed + 2, mid_x(&g, i), mid_y(&g, j), usual * 5.)), in = g.sand.p[c] - deep;
        core.p[c] = ask->core && in > 0.25 * usual ? in : 0.;
        g.need.p[c] = g.sand.p[c] - core.p[c]; g.top.p[c] = g.ground.p[c] + core.p[c]; room += g.need.p[c]; heaped = most(heaped, core.p[c]);
    }
    if (heaped > 0.) cored(mem, &g, &core, out);
    PhTris under = {0};
    for (size_t i = 0; i < out->core_tris.n; i++) { PhTri t; for (int k = 0; k < 3; k++) t.p[k] = wide(AT(out->core, out->core_tris.p[i].v[k])); PUSH(m, under, t); }
    PhGround ground = {0}, inner = {0};
    if (near.n) ground = terrain_new(m, near);
    if (under.n) inner = terrain_new(m, under);
    Nexts next = chosen(m, ask, &kinds, all_own ? MOST_D : room * square(g.cell) * 0.55, &d, &out->under);
    Pour w = {.ask = ask, .g = &g, .kinds = &kinds, .ground = near.n ? &ground : NULL, .core = under.n ? &inner : NULL, .d = &d, .floor_ = near.n ? glo.c[2] : 0., .out = out, .keep = m};
    for (size_t at = 0; at < next.n || w.on_way.n;) if (!lot(&w, &next, &at)) NO("stopped");
    // Where the core still shows, some of those that were to lie in it, the small ones.
    size_t more = ask->tris > 0. ? next.n / 6 : SIZE_MAX;
    for (int go = 0; go < 4 && out->under && more && heaped > 0.; go++) {
        size_t bare = 0; double small = 0., all = 0.; Nexts few = {0};
        for (size_t c = 0; c < cells; c++) { const bool is = core.p[c] > 0. && g.top.p[c] < g.ground.p[c] + core.p[c] + 0.3 * usual; g.need.p[c] = is ? 1. : 0.; g.sand.p[c] = 0.; bare += is; }
        for (size_t i = 0; i < kinds.n; i++) if (kinds.p[i].t && kinds.p[i].size * ask->of.p[i].lo < usual * 2.5) small += (double)ask->of.p[i].n;
        const size_t n = (size_t)least((double)(out->under < more ? out->under : more), ceil((double)bare * square(g.cell / usual) * 0.9));
        if (n < 3 || !(small > 0.)) break;
        for (size_t c = 0; c < n; c++) {
            const double t = phdice_one(&d) * small, u = phdice_one(&d); size_t i = 0; all = 0.;
            for (size_t q = 0; q < kinds.n; q++) if (kinds.p[q].t && kinds.p[q].size * ask->of.p[q].lo < usual * 2.5 && ask->of.p[q].n) { i = q; all += (double)ask->of.p[q].n; if (all > t) break; }
            const HeapKind *h = &ask->of.p[i]; const double hi = most(h->lo, least(h->hi, usual * 2.5 / kinds.p[i].size));
            PUSH(m, few, ((Next){(uint32_t)i, h->lo * pow(hi / h->lo, u), 0, 0.}));
        }
        out->under -= n; more -= n;
        for (size_t at = 0; at < few.n || w.on_way.n;) if (!lot(&w, &few, &at)) NO("stopped");
    }
    // Where each point of its mesh went; and how much of it one sees.
    Tri3s seen = {0}; Ids from = {0};
    for (size_t i = 0; i < w.all.n; i++) {
        const Lying *l = &w.all.p[i]; const PhThing *t = kinds.p[l->of].t; const Mesh *of = ask->of.p[l->of].mesh; const D33 r = dq_mat(l->b.at.q); const DPose at = {dsub(l->b.at.x, d33_on(&r, dmul(t->heft.at, l->size))), l->b.at.q};
        PUSH(mem, out->lie, ((HeapPiece){.of = l->of, .size = l->size, .at = at}));
        PUSH(m, from, (uint32_t)seen.n);
        for (size_t f = 0; f + 2 < of->corners.n; f += 3) { Tri3 x; for (size_t k = 0; k < 3; k++) x.p[k] = thin(dadd(d33_on(&r, dmul(wide(AT(of->at, of->corners.p[f + k])), l->size)), at.x)); PUSH(m, seen, x); }
    }
    PUSH(m, from, (uint32_t)seen.n);
    for (size_t i = 0; i < under.n; i++) PUSH(m, near, under.p[i]);
    const Floats shows = heap_seen(m, seen, from, near, ask->threads);
    for (size_t i = 0; i < out->lie.n; i++) out->lie.p[i].seen = shows.p[i];
    mem_close(m);
    return NULL;
}
