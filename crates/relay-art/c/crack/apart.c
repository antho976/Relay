// A thing in pieces. It is halved again and again, always the largest piece or the one nearest to where it was hit, each time along a face as its stuff
// breaks: stone rough and in lumps, wood across its grain in splinters or along it, bricks along their joints, sheet in a jagged line, glass smooth. A flat pane
// goes in rays and rings about where it was hit, and plaster comes off what it is on. What a face cuts off on one side it leaves on the other, so all of it fits.
#include "crack/in.h"
#include "solid/in.h"
#include "crack/torn.h"

typedef struct { Body b; uint32_t part; D3 grain; } Bulk;        // `grain`: of wood, each board has its own
LIST(Bulk, Bulks);
/// A piece so far: its closed bodies, the corners of all of them, how much it is.
typedef struct { Bulks of; V3s at; double holds; bool whole_, done; } Bit;
LIST(Bit, Bits);
typedef struct { uint32_t part; float rand; } Said;
LIST(Said, Saids);
LIST(Box3, Rooms);
LIST(Bvh, Trees);
LIST(D2s, Cells);
typedef struct {
    Mem *mem, *own; Shop *shop; const Crack *how; StagesDice dice;
    Saids said; Bits bits; Box3 box; double size, all; D3 grain, hit; bool aimed; uint32_t slot; unsigned threads;
    Meshes made; V3s mid;
} Work;

// ---- the face a break leaves
typedef struct { D3 at, way, a, b; double ra, rb, deep; } Plane;
/// All that is past a plane, its face as high as told: `h` one a corner, line by line, at `col` along `a` and `row` along `b`, both from -1 to 1.
static Mesh past(Mem *m, const Plane *p, Reals col, Reals row, Reals h) {
    V3s pts = {0}; Tris tris = {0}; double high = 0.;
    const uint32_t na = (uint32_t)col.n - 1, nb = (uint32_t)row.n - 1, line = nb + 1, flat = (na + 1) * line;
    for (uint32_t i = 0; i <= na; i++) for (uint32_t k = 0; k <= nb; k++) {
        const double x = AT(h, i * line + k);
        high = most(high, fabs(x));
        PUSH(m, pts, stages_thin(dadd(dadd(p->at, dmul(p->way, x)), dadd(dmul(p->a, col.p[i] * p->ra), dmul(p->b, row.p[k] * p->rb)))));
    }
    for (int k = 0; k < 4; k++) PUSH(m, pts, stages_thin(dadd(dadd(p->at, dmul(p->way, p->deep + high * 3.)), dadd(dmul(p->a, k & 1 ? p->ra : -p->ra), dmul(p->b, k & 2 ? p->rb : -p->rb)))));
#define FACE3(x, y, z) PUSH(m, tris, ((Tri){{x, y, z}}))
    for (uint32_t i = 0; i < na; i++) for (uint32_t k = 0; k < nb; k++) {
        const uint32_t q = i * line + k, r = q + line;
        // Parted along the lower of its two ridges, or every slope would show the net it is made of.
        if (h.p[q] + h.p[r + 1] < h.p[q + 1] + h.p[r]) { FACE3(q, q + 1, r + 1); FACE3(q, r + 1, r); }
        else { FACE3(q, q + 1, r); FACE3(q + 1, r + 1, r); }
    }
    FACE3(flat, flat + 1, flat + 3); FACE3(flat, flat + 3, flat + 2);
#define RIM(from, step, n, u, v) do { \
        for (uint32_t i = 0; i < (n); i++) FACE3((from) + i * (step), (from) + (i + 1) * (step), i < (n) / 2 ? (u) : (v)); \
        FACE3((from) + (n) / 2 * (step), (v), (u)); } while (0)
    const uint32_t end = na * line;
    RIM(0, line, na, flat, flat + 1);
    RIM(end + nb, 0u - line, na, flat + 3, flat + 2);
    RIM(end, 1, nb, flat + 1, flat + 3);
    RIM(nb, 0u - 1u, nb, flat + 2, flat);
#undef RIM
    return mesh_of_tris(m, pts, tris);
}
static Reals evenly(Mem *m, size_t n) { Reals o = {0}; for (size_t i = 0; i <= n; i++) PUSH(m, o, (double)i / (double)n * 2. - 1.); return o; }
static double hashed(uint64_t seed, int64_t i, int64_t k) { return hash_unit(stirred(seed ^ (uint64_t)i * 0x9E3779B97F4A7C15u), (uint64_t)k); }

/// Stone and all that has no grain: hollows and humps, flat for a stretch and then bent, finer grit on it.
static Mesh rough_face(Work *w, Mem *m, const Plane *p, double cell, double high, double fine) {
    const size_t na = place(within(p->ra * 2. / fine, 6., 40.)), nb = place(within(p->rb * 2. / fine, 3., 40.));
    const Reals col = evenly(m, na), row = evenly(m, nb); Reals h = {0}; const uint64_t seed = stirred(w->dice.s);
    const double big = cell * 0.7;
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k <= nb; k++) {
        const D3 at = dadd(p->at, dadd(dmul(p->a, col.p[i] * p->ra), dmul(p->b, row.p[k] * p->rb)));
        const double x = solid_noise(dmul(at, 1. / big), seed), y = solid_noise(dmul(at, 2.7 / big), seed + 1);
        PUSH(m, h, high * (x + 0.5 * (0.35 - fabs(y)) + 0.22 * solid_noise(dmul(at, 7.3 / big), seed + 2)) + least(high * 0.1, fine * 0.25) * (hashed(seed, (int64_t)i, (int64_t)k) * 2. - 1.));
    }
    return past(m, p, col, row, h);
}
/// Across the grain (`way` runs along it): bundles of fibres torn off each at a length of its own, some drawn out to a point.
static Mesh torn_face(Work *w, Mem *m, const Plane *p, double cell) {
    StagesDice *d = &w->dice; const uint64_t seed = stirred(d->s);
    const double fibre = most(w->size * 0.006, 0.0025), high = least(within(p->ra * 1.3, 0.006, 0.16), cell * 0.42), slant = stages_both(d), bow = stages_both(d);
    Reals col = {0}, row = {0}, h = {0}, up = {0};
    // As wide as they fall out; a bundle's two sides are steep and its end is cut off, slanted or a point.
    const size_t na = place(within(p->ra * 2. / (fibre * 1.6), 8., 44.)), nb = place(within(p->rb * 2. / (fibre * 1.6), 3., 12.));
    double sum = 0.;
    for (size_t i = 0; i <= na; i++) { PUSH(m, col, sum); sum += stages_span(d, 0.4, 1.7); }
    for (size_t i = 0; i <= na; i++) col.p[i] = col.p[i] / AT(col, na) * 2. - 1.;
    row = evenly(m, nb);
    for (size_t i = 0; i <= na; i++) {
        const double t = stages_toss(d), x = stages_toss(d);
        // A few long ones, and what lies beside them goes some of the way with them.
        PUSH(m, up, t < 0.13 ? 0.45 + 0.85 * x * x : t < 0.3 ? -0.3 - 0.6 * x : (x - 0.5) * 0.4 + (i ? 0.35 * AT(up, i - 1) : 0.));
    }
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k <= nb; k++) {
        const double deep = hashed(seed, (int64_t)(i / 2), (int64_t)k) - 0.5, own = hashed(seed + 1, (int64_t)i, (int64_t)k) - 0.5;
        PUSH(m, h, high * (0.8 * AT(up, i) * (1. - 0.6 * hashed(seed + 2, (int64_t)i, (int64_t)k)) + 0.5 * slant * col.p[i] + 0.35 * bow * (row.p[k]) + 0.45 * deep + 0.25 * own));
    }
    return past(m, p, col, row, h);
}
/// Along the grain: nearly flat, in long low waves that run with it.
static Mesh riven_face(Work *w, Mem *m, const Plane *p, double high) {
    // `a` runs along the grain.
    const size_t na = place(within(p->ra * 2. / (w->size * 0.05), 3., 24.)), nb = place(within(p->rb * 2. / (w->size * 0.012), 3., 12.));
    const Reals col = evenly(m, na), row = evenly(m, nb); Reals h = {0}; const uint64_t seed = stirred(w->dice.s); const double run = stages_both(&w->dice);
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k <= nb; k++) {
        const D3 q = d3(col.p[i] * p->ra / (w->size * 0.35), row.p[k] * p->rb / (w->size * 0.05), 0.5);
        PUSH(m, h, high * (solid_noise(q, seed) + 0.5 * run * col.p[i] + 0.35 * (hashed(seed, (int64_t)k, 0) - 0.5)));
    }
    return past(m, p, col, row, h);
}
/// Bricks part along their joints: a face that steps by half a brick from course to course, or, level, by a course from brick to brick.
static Mesh brick_face(Work *w, Mem *m, const Plane *p, double course, bool level) {
    const double half = course * 1.5; const uint64_t seed = stirred(w->dice.s), own = w->how->seed;
    Reals col = {0}, row = {0}, h = {0}; const double low = (double)w->box.lo.c[2];
    if (level) {
        // `a`, `b` are level: bricks `half` long in the wall's own joints, some of them gone, a course high.
        for (int side = 0; side < 2; side++) {
            const D3 along = side ? p->b : p->a; const double r = side ? p->rb : p->ra, mid = ddot(p->at, along); Reals *to = side ? &row : &col;
            PUSH(m, *to, -1.);
            for (double x = ceil((mid - r) / half) * half; x < mid + r && x + half > x && to->n < 80; x += half) { const double u = (x - mid) / r, e = 0.004 / r; if (u - e > AT(*to, to->n - 1) + 1e-6 && u + e < 1.) { PUSH(m, *to, u - e); PUSH(m, *to, u + e); } }
            PUSH(m, *to, 1.);
        }
        const double z = p->at.c[2] * p->way.c[2] > -1e300 ? low + round((p->at.c[2] - low) / course) * course - p->at.c[2] : 0.;
        for (size_t i = 0; i < col.n; i++) for (size_t k = 0; k < row.n; k++) {
            const D3 q = dadd(p->at, dadd(dmul(p->a, (i ? col.p[i] - 1e-3 * (double)(i % 2 == 0) : col.p[0]) * p->ra), dmul(p->b, row.p[k] * p->rb)));
            const int64_t x = whole(floor(ddot(q, p->a) / half + (i % 2 ? -0.02 : 0.02))), y = whole(floor(ddot(q, p->b) / half + (k % 2 ? -0.02 : 0.02)));
            const double up = hashed(seed, x, y), steps = up < 0.22 ? -1. : up > 0.78 ? 1. : 0.;
            PUSH(m, h, (z + steps * course) * (p->way.c[2] < 0. ? -1. : 1.) + 0.0035 * (hashed(seed + 1, (int64_t)i, (int64_t)k) * 2. - 1.));
        }
        return past(m, p, col, row, h);
    }
    // Upright: `b` runs up. Two rows at every joint, one for each course.
    const double mid = p->at.c[2];
    PUSH(m, row, -1.);
    for (double z = low + ceil((mid - p->rb - low) / course) * course; z < mid + p->rb && z + course > z && row.n < 160; z += course) { const double u = (z - mid) / p->rb, e = 0.0015 / p->rb; if (u - e > AT(row, row.n - 1) + 1e-6 && u + e < 1.) { PUSH(m, row, u - e); PUSH(m, row, u + e); } }
    PUSH(m, row, 1.);
    const size_t na = place(within(p->ra * 2. / most(course * 0.35, 1e-6), 3., 12.));
    col = evenly(m, na);
    const double base = ddot(p->at, p->way), from = ddot(wide(w->box.lo), p->way);
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k < row.n; k++) {
        const double z = mid + row.p[k] * p->rb; const int64_t c = whole(floor((z - low) / course + (k % 2 ? -0.02 : 0.02)));
        const double joint = (double)(((c % 2) + 2) % 2) * half + (double)(whole(floor(hashed(seed, c, 7) * 3.)) - 1) * half * 2. * 0.5;
        const double x = from + round((base - from - joint) / (2. * half)) * 2. * half + joint;
        PUSH(m, h, x - base + 0.0035 * (hashed(own + 5, (int64_t)i, (int64_t)k) * 2. - 1.));
    }
    return past(m, p, col, row, h);
}
/// Glass: smooth, a little bent. Sheet: a line of teeth, for it is torn.
static Mesh line_face(Work *w, Mem *m, const Plane *p, double cell, bool torn) {
    const double fine = most(w->size * (torn ? 0.018 : 0.03), cell * 0.03); const uint64_t seed = stirred(w->dice.s);
    const size_t na = place(within(p->ra * 2. / fine, 5., torn ? 44. : 20.)), nb = place(within(p->rb * 2. / fine, 1., torn ? 44. : 20.));
    const Reals col = evenly(m, na), row = evenly(m, nb); Reals h = {0};
    for (size_t i = 0; i <= na; i++) for (size_t k = 0; k <= nb; k++) {
        const D3 at = dadd(p->at, dadd(dmul(p->a, col.p[i] * p->ra), dmul(p->b, row.p[k] * p->rb)));
        PUSH(m, h, cell * (torn ? 0.1 : 0.09) * solid_noise(dmul(at, 1.3 / cell), seed) + (torn ? cell * 0.035 * solid_noise(dmul(at, 1. / (fine * 2.2)), seed + 1) : 0.));
    }
    return past(m, p, col, row, h);
}

// ---- pieces
static void measured(Work *w, Bit *b) {
    b->at.n = 0; b->holds = 0.;
    for (size_t i = 0; i < b->of.n; i++) { const V3s p = shop_points(w->shop, w->own, b->of.p[i].b); for (size_t k = 0; k < p.n; k++) PUSH(w->own, b->at, p.p[k]); b->holds += shop_volume(w->shop, b->of.p[i].b); }
}
static Box3 box_of(const V3s *p) { Box3 b = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)}; for (size_t i = 0; i < p->n; i++) { b.lo = lower(b.lo, p->p[i]); b.hi = upper(b.hi, p->p[i]); } return b; }
static D3 middle_of(const V3s *p) { const Box3 b = box_of(p); return dmul(dadd(wide(b.lo), wide(b.hi)), 0.5); }
/// Whether two bodies touch, as the seat of a chair does its legs, whoever put them side by side.
static bool touching_(const Mesh *a, const Box3 *ba, const Bvh *ta, const Mesh *b, const Box3 *bb, const Bvh *tb, float near) {
    for (int k = 0; k < 3; k++) if (ba->lo.c[k] > bb->hi.c[k] + near || bb->lo.c[k] > ba->hi.c[k] + near) return false;
    for (int turn = 0; turn < 2; turn++) {
        const Mesh *of = turn ? b : a; const Bvh *on = turn ? ta : tb; const Box3 *in = turn ? ba : bb;
        for (size_t i = 0; i < of->corners.n; i++) {
            const V3 p = corner_at(of, i), q = lerp(p, corner_at(of, i - i % 3 + (i + 1) % 3), 0.5f);
            for (int h = 0; h < 2; h++) { const V3 x = h ? q : p; bool out = false; for (int k = 0; k < 3; k++) out = out || x.c[k] < in->lo.c[k] - near || x.c[k] > in->hi.c[k] + near; Near n; if (!out && bvh_nearest(on, x, near, &n)) return true; }
        }
    }
    return false;
}
/// Those of its bodies that touch stay one piece; crumbs too small to see are left out.
static void sorted_out(Work *w, Bulks all) {
    Bulks one = {0}; Mem few; mem_open(&few);
    for (size_t i = 0; i < all.n; i++) {
        if (shop_empty(w->shop, all.p[i].b)) continue;
        const Bodies b = shop_apart(w->shop, w->own, all.p[i].b);
        for (size_t k = 0; k < b.n; k++) if (shop_volume(w->shop, b.p[k]) > 1e-3 * w->all / (double)most_u(w->how->n, 1)) PUSH(w->own, one, ((Bulk){b.p[k], all.p[i].part, all.p[i].grain}));
    }
    Ids group = {0}; Meshes form = {0}; Rooms room = {0}; Trees tree = {0};
    for (uint32_t i = 0; i < one.n; i++) {
        PUSH(&few, group, i);
        if (one.n < 2) break;
        Mesh m = {0};
        if (shop_mesh(w->shop, &few, one.p[i].b, &m)) m = (Mesh){0};
        PUSH(&few, form, m); PUSH(&few, room, box_of(&m.at)); PUSH(&few, tree, bvh_new(&few, mesh_tri3s(&few, m.at, m.corners), 1));
    }
    for (uint32_t i = 0; i < one.n && one.n > 1; i++) for (uint32_t k = i + 1; k < one.n; k++) {
        if (group.p[i] == group.p[k] || !touching_(&form.p[i], &room.p[i], &tree.p[i], &form.p[k], &room.p[k], &tree.p[k], (float)w->size * 1e-4f)) continue;
        const uint32_t was = group.p[k], is = group.p[i];
        for (size_t q = 0; q < group.n; q++) if (group.p[q] == was) group.p[q] = is;
    }
    for (uint32_t g = 0; g < one.n; g++) {
        Bit b = {0};
        for (uint32_t i = 0; i < one.n; i++) if (group.p[i] == g) PUSH(w->own, b.of, one.p[i]);
        if (!b.of.n) continue;
        measured(w, &b);
        PUSH(w->own, w->bits, b);
    }
    mem_close(&few);
}
static void parted(Work *w, size_t at, const Mesh *tool) {
    Body by;
    const Bit was = w->bits.p[at];
    if (shop_body(w->shop, tool, true, "a break", &by)) { w->bits.p[at].done = true; return; }
    Bulks two[2] = {{0}, {0}}; double holds[2] = {0., 0.};
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < was.of.n; i++) { const Body b = shop_mix(w->shop, was.of.p[i].b, by, k ? BODY_KEEP : BODY_CUT); if (!shop_empty(w->shop, b)) { holds[k] += shop_volume(w->shop, b); PUSH(w->own, two[k], ((Bulk){b, was.of.p[i].part, was.of.p[i].grain})); } }
    // A cut that took next to nothing is none.
    if (least(holds[0], holds[1]) < 1e-3 * was.holds) { w->bits.p[at].done = true; return; }
    w->bits.p[at] = AT(w->bits, w->bits.n - 1); w->bits.n--;
    sorted_out(w, two[0]); sorted_out(w, two[1]);
}
/// How far a piece reaches along a way, from where to where.
static double long_in(const V3s *p, D3 way, double *lo) {
    double from = INFINITY, to = -INFINITY;
    for (size_t i = 0; i < p->n; i++) { const double x = ddot(wide(p->p[i]), way); from = least(from, x); to = most(to, x); }
    if (lo) *lo = from;
    return most(to - from, 0.);
}
static Plane plane_at(const V3s *pts, D3 at, D3 way, D3 a) {
    Plane p = {.at = at, .way = way};
    p.a = stages_long1(dsub(a, dmul(way, ddot(way, a)))); p.b = dcross(way, p.a);
    for (size_t i = 0; i < pts->n; i++) { const D3 q = dsub(wide(pts->p[i]), at); p.ra = most(p.ra, fabs(ddot(q, p.a))); p.rb = most(p.rb, fabs(ddot(q, p.b))); p.deep = most(p.deep, ddot(q, way)); }
    p.ra = p.ra * 1.05 + 1e-4; p.rb = p.rb * 1.05 + 1e-4; p.deep += 1e-3;
    return p;
}
static const double WAYS[13][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {1, -1, 0}, {1, 0, 1}, {1, 0, -1}, {0, 1, 1}, {0, 1, -1}, {1, 1, 1}, {1, 1, -1}, {1, -1, 1}, {-1, 1, 1}};
static D3 longest(const V3s *p, double *how) {
    D3 best = d3(0., 0., 1.); *how = 0.;
    for (int k = 0; k < 13; k++) { const D3 w = stages_long1(d3(WAYS[k][0], WAYS[k][1], WAYS[k][2])); const double x = long_in(p, w, NULL) * (k < 3 ? 1.04 : 1.); if (x > *how) { *how = x; best = w; } }
    return best;
}
static D3 side_of(D3 grain) { return stages_long1(dcross(grain, fabs(grain.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.))); }
/// The one break of a piece: where it goes through and how its face is.
static bool break_once(Work *w, size_t at) {
    const Bit *b = &w->bits.p[at]; StagesDice *d = &w->dice; const CrackStuff of = w->how->of; const V3s *pts = &b->at;
    if (!pts->n) return false;
    Mem few; mem_open(&few); Mesh tool; const D3 mid = middle_of(pts); double lo;
    const double fine = most(w->size / 34., 1e-6);
    if (of == CRACK_WOOD) {
        size_t big = 0; double most_ = 0.;
        for (size_t i = 0; i < b->of.n; i++) { const double v = shop_volume(w->shop, b->of.p[i].b); if (v > most_) { most_ = v; big = i; } }
        const D3 grain = b->of.p[big].grain, side = side_of(grain), over = dcross(grain, side);
        const double l = long_in(pts, grain, &lo), s = long_in(pts, side, NULL), o = long_in(pts, over, NULL), across = most(s, o);
        if (l > across * stages_span(d, 1.6, 3.2)) {
            double t = lo + l * stages_span(d, 0.32, 0.68);
            // Where it was hit it gives.
            if (w->aimed && b->whole_) t = within(ddot(w->hit, grain), lo + l * 0.12, lo + l * 0.88);
            const Plane p = plane_at(pts, dadd(mid, dmul(grain, t - ddot(mid, grain))), grain, s > o ? side : over);
            tool = torn_face(w, &few, &p, l);
        } else {
            const D3 way = stages_long1(dadd(s > o ? side : over, dmul(s > o ? over : side, stages_both(d) * 0.5))); const double r = long_in(pts, way, &lo);
            const Plane p = plane_at(pts, dadd(mid, dmul(way, lo + r * stages_span(d, 0.34, 0.66) - ddot(mid, way))), way, grain);
            tool = riven_face(w, &few, &p, r * 0.1);
        }
    } else if (of == CRACK_BRICK) {
        const double course = w->how->size > 0. ? w->how->size : 0.075, z = long_in(pts, d3(0., 0., 1.), NULL), x = long_in(pts, d3(1., 0., 0.), NULL), y = long_in(pts, d3(0., 1., 0.), NULL), across = most(x, y);
        const bool level = z > across * 0.9 && z > course * 1.6;
        if (!level && across < course * 2.) { mem_close(&few); return false; }
        const D3 way = level ? d3(0., 0., 1.) : x > y ? d3(1., 0., 0.) : d3(0., 1., 0.); const double r = long_in(pts, way, &lo);
        const Plane p = plane_at(pts, dadd(mid, dmul(way, lo + r * stages_span(d, 0.36, 0.64) - ddot(mid, way))), way, level ? d3(1., 0., 0.) : dcross(d3(0., 0., 1.), way));
        tool = brick_face(w, &few, &p, course, level);
    } else {
        double r; D3 way = longest(pts, &r);
        const double lean = of == CRACK_GLASS ? 0.5 : 0.3, x = stages_both(d), y = stages_both(d), z = stages_both(d), t = stages_span(d, 0.36, 0.64);
        way = stages_long1(dadd(way, dmul(d3(x, y, z), lean)));
        r = long_in(pts, way, &lo);
        D3 through = dadd(mid, dmul(way, lo + r * t - ddot(mid, way)));
        // Glass and sheet run on from where they were hit: a break that comes near goes through it.
        if (w->aimed && of != CRACK_STONE) { const double off = ddot(w->hit, way) - lo; if (off > r * 0.2 && off < r * 0.8) through = dadd(mid, dmul(way, ddot(w->hit, way) - ddot(mid, way))); }
        const Plane p = plane_at(pts, through, way, fabs(way.c[2]) < 0.8 ? d3(0., 0., 1.) : d3(1., 0., 0.));
        const double cell = least(r, w->size * 0.5);
        tool = of == CRACK_STONE ? rough_face(w, &few, &p, cell, cell * 0.15, fine) : line_face(w, &few, &p, cell, of == CRACK_SHEET);
    }
    parted(w, at, &tool);
    mem_close(&few);
    return true;
}
static void halved(Work *w) {
    for (size_t go = 0; w->bits.n < w->how->n && go < w->how->n * 4 + 16; go++) {
        size_t best = SIZE_MAX; double most_ = 0.;
        for (size_t i = 0; i < w->bits.n; i++) {
            const Bit *b = &w->bits.p[i];
            if (b->done) continue;
            const double far = w->aimed ? dlen(dsub(middle_of(&b->at), w->hit)) / w->size : 0., x = cbrt(b->holds) / (w->aimed ? 0.08 + far * far * 2. : 1.);
            if (x > most_) { most_ = x; best = i; }
        }
        if (best == SIZE_MAX) break;
        if (!break_once(w, best)) w->bits.p[best].done = true;
    }
}

// ---- cells on a flat side: of a pane, and of the plaster on a wall
/// A cell as a body: its outline in the plane of `a` and `b` about `o`, from `lo` to `hi` along `way`; at `hi` it lies `lean` further, all of them alike.
static Mesh prism(Mem *m, const D2s *c, D3 o, D3 a, D3 b, D3 way, double lo, double hi, D2 lean) {
    V3s pts = {0}; Tris tris = {0}; const uint32_t n = (uint32_t)c->n;
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < n; i++) PUSH(m, pts, stages_thin(dadd(dadd(o, dmul(way, k ? hi : lo)), dadd(dmul(a, c->p[i].c[0] + (k ? lean.c[0] : 0.)), dmul(b, c->p[i].c[1] + (k ? lean.c[1] : 0.))))));
    for (uint32_t i = 0; i < n; i++) { const uint32_t j = (i + 1) % n; FACE3(i, j, n + j); FACE3(i, n + j, n + i); }
    // Its two ends: an ear at a time, for an outline goes in and out.
    Ids left = {0};
    for (uint32_t i = 0; i < n; i++) PUSH(m, left, i);
#define TURN(x_, y_, z_) ((c->p[y_].c[0] - c->p[x_].c[0]) * (c->p[z_].c[1] - c->p[x_].c[1]) - (c->p[y_].c[1] - c->p[x_].c[1]) * (c->p[z_].c[0] - c->p[x_].c[0]))
    for (size_t tries = 0, i = 0; left.n > 2 && tries < left.n * 2 + 4; tries++, i++) {
        const size_t k = left.n; const uint32_t p = left.p[i % k], q = left.p[(i + 1) % k], r = left.p[(i + 2) % k]; bool ear = k == 3 || TURN(p, q, r) > 0.;
        for (size_t j = 3; j < k && ear; j++) { const uint32_t x = left.p[(i + j) % k]; ear = !(TURN(p, q, x) >= 0. && TURN(q, r, x) >= 0. && TURN(r, p, x) >= 0.); }
        if (!ear && tries < k * 2 + 3) continue;
        FACE3(p, r, q); FACE3(n + p, n + q, n + r);
        const size_t gone = (i + 1) % k;
        for (size_t j = gone; j + 1 < k; j++) left.p[j] = left.p[j + 1];
        left.n--; tries = 0;
    }
    return mesh_of_tris(m, pts, tris);
}
/// Rays out from where it was hit, each a little bent, and rings between them that lie farther apart the farther out: about `n` cells, those at the
/// middle small. None reaches less than `far`.
static Cells rays(Mem *m, StagesDice *d, size_t n, double far, double thick) {
    const size_t sides = place(within(round(sqrt((double)n) * 1.7), 5., 17.)), knots = 9; Cells o = {0}; Cells ray = {0};
    // Knots along each, closer together near the middle.
    double at[12]; const double first = most(far * 0.018, thick * 1.2);
    at[0] = 0.;
    for (size_t k = 1; k <= knots; k++) at[k] = first * pow(far * 1.02 / first, (double)(k - 1) / (double)(knots - 1));
    const double from = stages_span(d, 0., TAU_);
    for (size_t s = 0; s < sides; s++) {
        const double off = stages_both(d); double turn = from + ((double)s + off * 0.55) / (double)sides * TAU_; D2s line = {0};
        PUSH(m, line, ((D2){{0., 0.}}));
        for (size_t k = 1; k <= knots; k++) { turn += stages_both(d) * 0.05; PUSH(m, line, ((D2){{cos(turn) * at[k], sin(turn) * at[k]}})); }
        PUSH(m, ray, line);
    }
    for (size_t s = 0; s < sides; s++) {
        const D2s *u = &ray.p[s], *v = &ray.p[(s + 1) % sides];
        // Where rings cross this gap: as many as make up `n`, each some way on from the last.
        const size_t rings = most_u(n * (s + 1) / sides - n * s / sides, 1); Reals cut = {0};
        double r = 0.;
        for (size_t k = 1; k < rings; k++) { const double t = (double)k / (double)rings; r = most(r * 1.15, first * pow(far * 0.75 / first, t) * stages_span(d, 0.75, 1.3)); if (r < far * 0.8) PUSH(m, cut, r); }
        PUSH(m, cut, at[knots]);
        double was[2] = {0., 0.};
        for (size_t k = 0; k < cut.n; k++) {
            // A ring meets the two rays not quite as far out.
            const bool last = k + 1 == cut.n; const double skew = last ? 0. : stages_both(d) * 0.18; double to[2] = {cut.p[k] * (1. + skew), cut.p[k] * (1. - skew)};
            for (int e = 0; e < 2; e++) to[e] = last ? at[knots] : within(to[e], was[e] * 1.05, at[knots] * 0.96);
            D2s cell = {0};
#define ALONG(l, r_) ({ size_t q_ = 1; while (q_ < knots && at[q_] < (r_)) q_++; const double t_ = ((r_) - at[q_ - 1]) / (at[q_] - at[q_ - 1]); (D2){{(l)->p[q_ - 1].c[0] + ((l)->p[q_].c[0] - (l)->p[q_ - 1].c[0]) * t_, (l)->p[q_ - 1].c[1] + ((l)->p[q_].c[1] - (l)->p[q_ - 1].c[1]) * t_}}; })
            PUSH(m, cell, ALONG(u, was[0]));
            for (size_t q = 1; q < knots; q++) if (at[q] > was[0] * 1.0001 && at[q] < to[0] * 0.9999) PUSH(m, cell, u->p[q]);
            PUSH(m, cell, ALONG(u, to[0])); PUSH(m, cell, ALONG(v, to[1]));
            for (size_t q = knots; q-- > 1;) if (at[q] > was[1] * 1.0001 && at[q] < to[1] * 0.9999) PUSH(m, cell, v->p[q]);
            if (was[0] > 0. || was[1] > 0.) PUSH(m, cell, ALONG(v, was[1]));
            PUSH(m, o, cell);
            was[0] = to[0]; was[1] = to[1];
        }
    }
    return o;
}
/// A field of about `n` cells within `r`, as mud and plaster crack: what is nearest to each of so many places, the lines between them uneven.
static Cells map_of(Mem *m, StagesDice *d, size_t n, double r) {
    D2s at = {0}; Cells o = {0}; const uint64_t seed = stirred(d->s);
    for (size_t i = 0; i < n; i++) {
        // Of a few the one farthest from the others.
        D2 best = {{0., 0.}}; double most_ = -1.;
        for (int k = 0; k < 6; k++) { const double a = stages_span(d, 0., TAU_), q = r * sqrt(stages_toss(d)); const D2 p = {{cos(a) * q, sin(a) * q}}; double near = INFINITY; for (size_t j = 0; j < i; j++) near = least(near, hypot(p.c[0] - at.p[j].c[0], p.c[1] - at.p[j].c[1])); if (near > most_) { most_ = near; best = p; } }
        PUSH(m, at, best);
    }
    // A rim about them, so that the outer ones end somewhere: that is as uneven.
    const double gap = r * 1.7 / sqrt((double)n);
    for (int k = 0; k < 26; k++) { const double a = (double)k / 26. * TAU_, q = (r + gap * 0.55) * stages_span(d, 0.94, 1.14); PUSH(m, at, ((D2){{cos(a) * q, sin(a) * q}})); }
    for (size_t i = 0; i < n; i++) {
        D2s c = {0}, next = {0}; const double big = r * 4.;
        PUSH(m, c, ((D2){{-big, -big}})); PUSH(m, c, ((D2){{big, -big}})); PUSH(m, c, ((D2){{big, big}})); PUSH(m, c, ((D2){{-big, big}}));
        for (size_t j = 0; j < at.n; j++) {
            if (j == i) continue;
            const double nx = at.p[j].c[0] - at.p[i].c[0], ny = at.p[j].c[1] - at.p[i].c[1], c0 = (at.p[j].c[0] * at.p[j].c[0] + at.p[j].c[1] * at.p[j].c[1] - at.p[i].c[0] * at.p[i].c[0] - at.p[i].c[1] * at.p[i].c[1]) / 2.;
            next.n = 0;
            for (size_t k = 0; k < c.n; k++) {
                const D2 p = c.p[k], q = c.p[(k + 1) % c.n]; const double dp = p.c[0] * nx + p.c[1] * ny - c0, dq = q.c[0] * nx + q.c[1] * ny - c0;
                if (dp <= 0.) PUSH(m, next, p);
                if ((dp < 0. && dq > 0.) || (dp > 0. && dq < 0.)) { const double t = dp / (dp - dq); PUSH(m, next, ((D2){{p.c[0] + (q.c[0] - p.c[0]) * t, p.c[1] + (q.c[1] - p.c[1]) * t}})); }
            }
            const D2s x = c; c = next; next = x;
        }
        if (c.n < 3) continue;
        // Its sides bent by a noise of the place alone, so that two that share one bend it alike.
        D2s out = {0};
        for (size_t k = 0; k < c.n; k++) {
            const D2 p = c.p[k], q = c.p[(k + 1) % c.n]; const double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]); const int steps = (int)within(ceil(l / (gap * 0.2)), 1., 12.);
            const bool turn = p.c[0] > q.c[0] || (p.c[0] == q.c[0] && p.c[1] > q.c[1]);
            for (int s = 0; s < steps; s++) {
                const double t = turn ? 1. - (double)(steps - s) / steps : (double)s / steps; const D2 e = turn ? (D2){{q.c[0] + (p.c[0] - q.c[0]) * (1. - t), q.c[1] + (p.c[1] - q.c[1]) * (1. - t)}} : (D2){{p.c[0] + (q.c[0] - p.c[0]) * t, p.c[1] + (q.c[1] - p.c[1]) * t}};
                const D3 at_ = d3(e.c[0] / (gap * 0.45), e.c[1] / (gap * 0.45), 0.3);
                PUSH(m, out, ((D2){{e.c[0] + gap * 0.09 * solid_noise(at_, seed), e.c[1] + gap * 0.09 * solid_noise(at_, seed + 1)}}));
            }
        }
        PUSH(m, o, out);
    }
    return o;
}
/// The skin nearest to a place: where, and its way out.
static bool on_skin(Mem *m, const Mesh *all, D3 p, D3 *at, D3 *way) {
    const Bvh t = bvh_new(m, mesh_tri3s(m, all->at, all->corners), 1); Near n;
    if (!bvh_nearest(&t, stages_thin(p), INFINITY, &n)) return false;
    *at = wide(n.at); *way = stages_long1(wide(face_way(all, n.tri)));
    return true;
}
/// The cells one after another out of all there is, what is left last. `rest`: kept, as the wall is; else what no cell held goes with the piece it touches.
static void celled(Work *w, const Cells *c, D3 o, D3 a, D3 b, D3 way, double lo, double hi, D2 lean, bool rest) {
    Bulks left = {0};
    for (size_t i = 0; i < w->bits.n; i++) for (size_t k = 0; k < w->bits.p[i].of.n; k++) PUSH(w->own, left, w->bits.p[i].of.p[k]);
    w->bits.n = 0;
    Mem few; mem_open(&few);
    const size_t first = w->bits.n;
    if (rest) PUSH(w->own, w->bits, ((Bit){0}));
    for (size_t i = 0; i < c->n; i++) {
        mem_close(&few); mem_open(&few);
        const Mesh tool = prism(&few, &c->p[i], o, a, b, way, lo, hi, lean); Body by; Bulks got = {0};
        if (shop_body(w->shop, &tool, true, "a break", &by)) continue;
        for (size_t k = 0; k < left.n; k++) {
            const Body in = shop_mix(w->shop, left.p[k].b, by, BODY_KEEP);
            if (shop_empty(w->shop, in)) continue;
            left.p[k].b = shop_mix(w->shop, left.p[k].b, by, BODY_CUT);
            PUSH(w->own, got, ((Bulk){in, left.p[k].part, left.p[k].grain}));
        }
        if (got.n) sorted_out(w, got);
    }
    Bulks last = {0};
    for (size_t k = 0; k < left.n; k++) if (!shop_empty(w->shop, left.p[k].b)) PUSH(w->own, last, left.p[k]);
    if (rest) {
        // The wall is one, whatever comes of it.
        Bit all = {.of = last};
        measured(w, &all);
        w->bits.p[first] = all;
    } else if (last.n) sorted_out(w, last);
    mem_close(&few);
}

// ---- what comes out
static void bent_piece(Mesh *of, uint64_t seed) {
    // Torn off it curls away and is crumpled at the tear.
    Box3 box; if (!mesh_box(of, &box)) return;
    const D3 mid = dmul(dadd(wide(box.lo), wide(box.hi)), 0.5); const double size = dlen(dsub(wide(box.hi), wide(box.lo)));
    StagesDice d = {seed};
    // The way it is thinnest is the way it bends.
    D3 thin_ = d3(0., 0., 1.); double least_ = INFINITY;
    for (int k = 0; k < 13; k++) { const D3 q = stages_long1(d3(WAYS[k][0], WAYS[k][1], WAYS[k][2])); const double x = long_in(&of->at, q, NULL); if (x < least_) { least_ = x; thin_ = q; } }
    const double turn = stages_span(&d, 0., TAU_), curl = stages_span(&d, 0.25, 0.6) * (stages_toss(&d) < 0.5 ? -1. : 1.);
    const D3 u0 = stages_long1(dcross(thin_, fabs(thin_.c[0]) < 0.8 ? d3(1., 0., 0.) : d3(0., 1., 0.))), v0 = dcross(thin_, u0), u = dadd(dmul(u0, cos(turn)), dmul(v0, sin(turn)));
    const Bent how = {mid, thin_, u, size, curl, seed};
    for (size_t i = 0; i < of->at.n; i++) { const D3 p = wide(of->at.p[i]); of->at.p[i] = stages_thin(dadd(p, stages_creased(p, size * 0.13, crack_curled, &how))); }
}
D3 crack_curled(const void *of, D3 p) {
    const Bent *b = of; const D3 q = dsub(p, b->mid); const double x = ddot(q, b->along) / b->size;
    const double n = solid_noise(dmul(p, 5. / b->size), b->seed) * 0.03 * b->size;
    return dadd(dmul(b->up, b->curl * b->size * x * x + n), dmul(b->along, -0.35 * b->curl * b->curl * b->size * x * fabs(x)));
}
/// Broken faces laid on their picture in metres: wood's with its grain along u, its ends across.
void crack_grained(uint32_t slot, D3 grain, Mesh *m, Ids mats) {
    V2s *uv = v2s(m, "uv");
    if (!uv) return;
    const D3 side = side_of(grain), over = dcross(grain, side);
    for (size_t f = 0; f < mats.n; f++) {
        if (mats.p[f] != slot) continue;
        const D3 n = stages_long1(wide(face_way(m, f))); const bool flat = fabs(ddot(n, side)) > fabs(ddot(n, over)), end = fabs(ddot(n, grain)) > 0.85;
        for (size_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) { const D3 p = wide(corner_at(m, c)); AT(*uv, c) = end ? (V2){{(float)ddot(p, side), (float)ddot(p, over)}} : (V2){{(float)ddot(p, grain), (float)ddot(p, flat ? over : side)}}; }
    }
}
static void made_some(void *of, size_t from, size_t to) {
    Work *w = of;
    for (size_t i = from; i < to; i++) {
        Mem own; mem_open(&own);
        Mesh out = {0}; const Bit *b = &w->bits.p[i];
        for (size_t k = 0; k < b->of.n; k++) {
            Mesh m;
            if (shop_mesh(w->shop, &own, b->of.p[k].b, &m)) continue;
            solid_unslivered(&own, &m, 1);
            if (w->how->of == CRACK_SHEET && w->bits.n > 1) bent_piece(&m, stirred(w->how->seed * 977 + i));
            solid_piece_said(&own, &m, w->said.p[b->of.p[k].part].part, w->said.p[b->of.p[k].part].rand, w->slot);
            if (w->how->of == CRACK_WOOD) { const Ids *mat = u32s(&m, "mat"); if (mat) crack_grained(w->slot, b->of.p[k].grain, &m, *mat); }
            mesh_add(&own, &out, &m);
        }
        Box3 box;
        if (faces_of(&out) && mesh_box(&out, &box)) {
            const V3 c = lerp(box.lo, box.hi, 0.5f); const Xf by = xf_move(d3((double)-c.c[0], (double)-c.c[1], (double)-c.c[2]));
            mesh_move(&own, &out, &by);
            w->made.p[i] = mesh_copy(w->mem, &out); w->mid.p[i] = c;
        }
        mem_close(&own);
    }
}
static Why apart(Work *w, const Mesh *const *parts, size_t many, const Mesh *all) {
    const Crack *how = w->how; const D3 size = dsub(wide(w->box.hi), wide(w->box.lo)); Bulks first = {0};
    for (size_t k = 0; k < many; k++) {
        // Each face takes its own material through the breaks as `inner`, at or under 0; a break's is 1.
        // What will bend is parted fine enough for it first: afterwards it is all long thin triangles that end at the breaks.
        Mesh part = how->of == CRACK_SHEET ? stages_finer(w->own, parts[k], w->size / 26., NULL, NULL) : mesh_copy(w->own, parts[k]); const Ids *mat = u32s(&part, "mat"), *who = u32s(&part, "part"); const Floats *rand = f32s(&part, "rand"); Floats inner = {0}; Body b;
        for (size_t f = 0; f < faces_of(&part); f++) PUSH(w->own, inner, mat ? -(float)AT(*mat, f) : 0.f);
        PUSH(w->own, w->said, ((Said){who && who->n ? AT(*who, 0) : 0, rand && rand->n ? AT(*rand, 0) : 0.f}));
        set_f32(w->own, &part, "inner", BY_FACE, inner);
        Why bad = shop_body(w->shop, &part, false, "a part", &b);
        if (bad) return bad;
        w->all += shop_volume(w->shop, b);
        PUSH(w->own, first, ((Bulk){b, (uint32_t)k, w->grain}));
    }
    if (!(w->all > 0.)) return "shatter() found no inside to break: the asset should be closed and thicker than a sheet";
    // The way it grows, and the two across it.
    int l = 0, t = 0;
    for (int k = 1; k < 3; k++) { if (size.c[k] > size.c[l]) l = k; if (size.c[k] <= size.c[t]) t = k; }
    D3 own_ = d3(0., 0., 0.); own_.c[l] = 1.;
    const double low = least(least(how->along.c[0], how->along.c[1]), how->along.c[2]); const D3 grows = dsub(how->along, d3(low, low, low));
    w->grain = dlen(grows) > 1e-9 ? stages_long1(grows) : own_;
    const D3 mid = dmul(dadd(wide(w->box.lo), wide(w->box.hi)), 0.5); D3 on = mid, out = d3(0., 0., 1.);
    // Untold, plaster comes off the middle of its largest side.
    D3 before = mid;
    if (how->of == CRACK_PLASTER) before.c[t] += size.c[t] * (size.c[t] > size.c[2] * 0.999 ? 0.5 : -0.5);
    if (how->of == CRACK_PLASTER || how->of == CRACK_GLASS || w->aimed) {
        if (!on_skin(w->own, all, w->aimed ? w->hit : before, &on, &out)) return "nothing to break";
    }
    sorted_out(w, first);
    for (size_t i = 0; i < w->bits.n; i++) {
        w->bits.p[i].whole_ = true;
        // A board grows along its length, whichever way it lies.
        for (size_t k = 0; k < w->bits.p[i].of.n && dlen(grows) < 1e-9; k++) {
            Bulk *b = &w->bits.p[i].of.p[k]; D3 from, to; int best = 0;
            shop_box(w->shop, b->b, &from, &to);
            const D3 l3 = dsub(to, from);
            for (int c = 1; c < 3; c++) if (l3.c[c] > l3.c[best]) best = c;
            b->grain = d3(0., 0., 0.); b->grain.c[best] = 1.;
        }
    }
    if (how->of == CRACK_GLASS && size.c[t] < 0.08 * most(size.c[(t + 1) % 3], size.c[(t + 2) % 3])) {
        // A pane: rays and rings through it.
        const int u = (t + 1) % 3, v = (t + 2) % 3; D3 a = d3(0., 0., 0.), b = a, way = a, o = mid;
        a.c[u] = b.c[v] = way.c[t] = 1.;
        for (int k = 0; k < 3; k++) if (k != t) o.c[k] = w->aimed ? w->hit.c[k] : mid.c[k] + size.c[k] * stages_span(&w->dice, -0.22, 0.22);
        double far = 0.;
        for (int k = 0; k < 4; k++) far = most(far, hypot((k & 1 ? (double)w->box.hi.c[u] : (double)w->box.lo.c[u]) - o.c[u], (k & 2 ? (double)w->box.hi.c[v] : (double)w->box.lo.c[v]) - o.c[v]));
        const Cells c = rays(w->own, &w->dice, how->n, far * 1.05, size.c[t]); const double over = size.c[t] * 0.1 + 1e-4, x = stages_both(&w->dice), y = stages_both(&w->dice);
        celled(w, &c, o, a, b, way, -size.c[t] / 2. - over, size.c[t] / 2. + over, (D2){{x * size.c[t] * 0.5, y * size.c[t] * 0.5}}, false);
    } else if (how->of == CRACK_PLASTER) {
        const double deep = how->size > 0. ? how->size : within(size.c[t] * 0.12, 0.003, 0.02);
        const D3 way = out; double face = INFINITY; const D3 a = stages_long1(dcross(fabs(way.c[2]) < 0.8 ? d3(0., 0., 1.) : d3(1., 0., 0.), way)), b = dcross(way, a);
        // As far as the side goes, no more than a third of it across.
        V3s at = {0}; for (size_t i = 0; i < all->at.n; i++) PUSH(w->own, at, all->at.p[i]);
        face = least(long_in(&at, a, NULL), long_in(&at, b, NULL));
        const Cells c = map_of(w->own, &w->dice, how->n > 1 ? how->n - 1 : 1, face * 0.34);
        celled(w, &c, on, a, b, way, -deep, deep * 2. + w->size * 0.02, (D2){{0., 0.}}, true);
    } else {
        if (w->aimed) w->hit = on;
        halved(w);
    }
    if (!w->bits.n) return "shatter() left nothing of it";
    SIZED(w->own, w->made, w->bits.n); FILL(w->made, ((Mesh){0}));
    SIZED(w->own, w->mid, w->bits.n);
    share(w->bits.n, 1, w->threads, made_some, w);
    return NULL;
}
Why crack_pieces(Mem *mem, const Mesh *const *parts, size_t many, const Crack *how, uint32_t slot, unsigned threads, Meshes *out, V3s *middles) {
    if (how->of == CRACK_ANY) return solid_shatter(mem, parts, many, how->n, how->seed, how->along, how->hit, slot, threads, out, middles);
    if (how->n > 4096) return "shatter() into more pieces than can be made";
    Mem own; mem_open(&own); Why bad = NULL;
    Work w = {.mem = mem, .own = &own, .how = how, .dice = {stirred(how->seed ^ 0x9D39247E33776D41u)}, .slot = slot, .threads = threads, .aimed = how->hit != NULL, .hit = how->hit ? *how->hit : d3(0., 0., 0.)};
    const Mesh joined = solid_joined(&own, parts, many), all = mesh_triangulate(&own, &joined);
    if (!mesh_box(&all, &w.box)) bad = "nothing to break";
    else {
        w.size = dlen(dsub(wide(w.box.hi), wide(w.box.lo)));
        w.shop = shop_open(&own, threads);
        bad = apart(&w, parts, many, &all);
        if (bad) bad = solid_why(mem, "%s", bad);
        shop_close(w.shop);
    }
    if (!bad) for (size_t i = 0; i < w.made.n; i++) if (faces_of(&w.made.p[i])) { PUSH(mem, *out, w.made.p[i]); PUSH(mem, *middles, w.mid.p[i]); }
    mem_close(&own);
    return bad;
}
Mesh crack_rough(Mem *m, uint64_t seed, const V3s *about, D3 at, D3 way, double high) {
    Work w = {.dice = {seed}}; const Plane p = plane_at(about, at, way, fabs(way.c[2]) < 0.8 ? d3(0., 0., 1.) : d3(1., 0., 0.)); const double wide_ = most(p.ra, p.rb);
    return rough_face(&w, m, &p, wide_ * 1.2, high, wide_ / 4.);
}
Mesh crack_past(Mem *m, D3 at, D3 way, D3 a, double ra, double rb, double deep, Reals col, Reals row, Reals h) { const Plane p = {.at = at, .way = way, .a = a, .b = dcross(way, a), .ra = ra, .rb = rb, .deep = deep}; return past(m, &p, col, row, h); }
