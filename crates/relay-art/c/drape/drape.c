// Lets a maker's mesh fall: joined where its picture's seams part it, thinned to an even sheet, let fall, and that taken back to every point it had.
#include "drape/in.h"
#include "drape/post.h"
#include "drape/taut.h"
#include <stdlib.h>
DrapeSet drape_usual(void) {
    return (DrapeSet){.fabric = {.weight = 0.18, .stretch = 3000., .shear = 60., .bend = 7e-6, .air = 1.2}, .gap = 0.0025, .friction = 0.4, .grip = 0.6, .gravity = 1., .down = {{0., 0., -1.}}, .points = 24000, .time = 3.};
}

#define FIXED 0.999                    // held as much as that it is pinned
/// How hard a square metre is drawn back to where it was laid, N a metre: each point by itself, which is nothing where it is loose and all where it is held
/// fast; and each patch as wide as half a fold in the mean of it, by its own weight, so that cloth folds as it will and yet stays the form it was laid as.
static double drawn_back(double h) { return 3e4 * h * h * h * h / (1. - least(h, FIXED)); }
#define PATCH_BACK 2500.
#define PATCH_WIDE 0.10               // metres, of cotton
#define BENT 0.4                       // a tube whose outer side is longer than its middle by less than this is as good as straight: 0.22 at 12 degrees, 0.5 at 30
#define BAG 11.                        // degrees, drape_smooth: sleeves of five stuffs, bent 12 to 100 degrees, had 2 to 12 with one slack (silk and pinned ones to 18) and 18 to 27 with two
#define TUBE_HOLD 0.2
#define UNEVEN 0.001                  // metres
#define FOLD_STEP 0.003               // how far apart its points are to have a fold's crest
#define WORN 0.6                      // cloth that was worn bends easier than new
#define CREASE 8.                      // one over metres: bent further than so round, it gives
/// The cloth with every place once: `own` the given point each is, `of` which each given one is.
typedef struct { DrapeCloth c; Ids own, of; } Joined;
static Reals fewer(Mem *m, Reals l, Ids own) { Reals o = {0}; if (l.n) { SIZED(m, o, own.n); for (size_t i = 0; i < own.n; i++) AT(o, i) = AT(l, AT(own, i)); } return o; }
static D3s fewer3(Mem *m, D3s l, Ids own) { D3s o = {0}; if (l.n) { SIZED(m, o, own.n); for (size_t i = 0; i < own.n; i++) AT(o, i) = AT(l, AT(own, i)); } return o; }
static Joined joined(Mem *m, const DrapeCloth *c, double wide_) {
    Joined j = {0};
    bool two = c->cuts.n > 0;
    const Ids one = drape_one(m, c->at, wide_ * 1e-6);
    SIZED(m, j.of, c->at.n);
    for (size_t i = 0; i < c->at.n; i++) if (AT(one, i) == i) { AT(j.of, i) = (uint32_t)j.own.n; PUSH(m, j.own, (uint32_t)i); } else AT(j.of, i) = AT(j.of, AT(one, i));
    j.c = (DrapeCloth){.at = fewer3(m, c->at, j.own), .rest = fewer3(m, c->rest, j.own), .way = fewer3(m, c->way, j.own), .slack = {fewer(m, c->slack[0], j.own), fewer(m, c->slack[1], j.own)},
        .stiff = fewer(m, c->stiff, j.own), .weight = fewer(m, c->weight, j.own), .press = fewer(m, c->press, j.own), .packed = fewer(m, c->packed, j.own), .hold = fewer(m, c->hold, j.own), .crease = fewer(m, c->crease, j.own)};
    // A seam that is laid shut has two places in its pattern, and each triangle keeps those of its own side.
    for (size_t i = 0; i < c->rest.n && !two; i++) two = dlen(dsub(AT(c->rest, i), AT(c->rest, AT(one, i)))) > wide_ * 1e-3;
    ZEROED(m, j.c.pin, j.own.n);
    for (size_t i = 0; i < c->pin.n; i++) if (AT(c->pin, i)) AT(j.c.pin, AT(j.of, i)) = 1;
    for (size_t i = 0; i < c->hold.n; i++) if (AT(c->hold, i) >= FIXED) AT(j.c.pin, AT(j.of, i)) = 1;
    for (size_t t = 0; t < c->tris.n; t++) {
        Tri v = AT(c->tris, t);
        for (int k = 0; k < 3; k++) v.v[k] = AT(j.of, v.v[k]);
        if (v.v[0] == v.v[1] || v.v[1] == v.v[2] || v.v[2] == v.v[0]) continue;
        PUSH(m, j.c.tris, v);
        if (two) for (size_t k = 0; k < 3; k++) PUSH(m, j.c.cuts, c->cuts.n ? AT(c->cuts, t * 3 + k) : AT(c->rest, AT(c->tris, t).v[k]));
    }
    if (two) j.c.rest = (D3s){0};
    for (size_t i = 0; i < c->seams.n; i++) { const Edge e = {{AT(j.of, AT(c->seams, i).v[0]), AT(j.of, AT(c->seams, i).v[1])}}; if (e.v[0] != e.v[1]) PUSH(m, j.c.seams, e); }
    for (size_t i = 0; i < c->cords.n; i++) {
        DrapeCord d = AT(c->cords, i);
        Ids v = {0};
        for (size_t k = 0; k < d.v.n; k++) { const uint32_t p = AT(j.of, AT(d.v, k)); if (!v.n || AT(v, v.n - 1) != p) PUSH(m, v, p); }
        if (v.n > 2 && AT(v, 0) == AT(v, v.n - 1)) { v.n--; d.closed = true; }
        d.v = v;
        if (v.n > 1) PUSH(m, j.c.cords, d);
    }
    for (size_t i = 0; i < c->hauls.n; i++) { DrapeHaul h = AT(c->hauls, i); h.p = AT(j.of, h.p); AT(j.c.pin, h.p) = 1; PUSH(m, j.c.hauls, h); }
    for (size_t i = 0; i < c->bands.n; i++) { DrapeBand b = AT(c->bands, i); b.way = dunit(b.way); PUSH(m, j.c.bands, b); }
    return j;
}

// ------------------------------------------------------------------ what is wrong with it as it is given

static Why asked_wrong(Mem *m, const DrapeCloth *c, size_t many, const DrapeSet *s) {
    const size_t n = c->at.n;
    if (n < 3 || !c->tris.n) return "the cloth has no triangle";
    if (n > DRAPE_MOST) return drape_why(m, "%zu points are more than are taken (%d): give a sparser one and ask for it finer", n, DRAPE_MOST);
    const struct { const char *name; size_t n; } BY[] = {{"rest", c->rest.n}, {"way", c->way.n}, {"slack", c->slack[0].n}, {"slack", c->slack[1].n}, {"stiff", c->stiff.n}, {"weight", c->weight.n}, {"press", c->press.n}, {"packed", c->packed.n}, {"hold", c->hold.n}, {"crease", c->crease.n}, {"pin", c->pin.n}};
    for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) if (BY[i].n && BY[i].n != n) return drape_why(m, "%s has %zu values and the cloth %zu points: one for each", BY[i].name, BY[i].n, n);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) if (!(fabs(AT(c->at, i).c[k]) < 1e6)) return drape_why(m, "point %zu is nowhere, or a thousand kilometres off", i);
    for (size_t i = 0; i < c->rest.n; i++) for (int k = 0; k < 3; k++) if (!(fabs(AT(c->rest, i).c[k]) < 1e6)) return drape_why(m, "rest has no place for point %zu", i);
    if (c->cuts.n && c->cuts.n != c->tris.n * 3) return drape_why(m, "rest has %zu corners and the cloth %zu triangles: three for each", c->cuts.n, c->tris.n);
    for (size_t i = 0; i < c->cuts.n; i++) for (int k = 0; k < 3; k++) if (!(fabs(AT(c->cuts, i).c[k]) < 1e6)) return drape_why(m, "rest has no place for corner %zu of triangle %zu", i % 3, i / 3);
    for (size_t i = 0; i < c->way.n; i++) if (!(dlen(AT(c->way, i)) < 1e6)) return drape_why(m, "way of point %zu is no direction", i);
    const struct { const char *name; Reals l; double lo, hi; const char *is; } OF[] = {{"slack", c->slack[0], -0.9, 3., "a share: 0.05 is a twentieth more cloth"}, {"slack", c->slack[1], -0.9, 3., "a share: 0.05 is a twentieth more cloth"},
        {"stiff", c->stiff, 0., 1e6, "times the fabric's"}, {"weight", c->weight, 0., 1e4, "times the fabric's"}, {"press", c->press, -1e6, 1e6, "N a square metre: 50 is soft, 500 a full sack"}, {"packed", c->packed, -1e9, 1e3, "metres"}, {"hold", c->hold, 0., 1., "0 free, 0.04 loose, 0.5 as under a strap, 1 fixed"}, {"crease", c->crease, 0., 1., "what share of the bends you laid stays: 0 none, 1 all"}};
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) for (size_t v = 0; v < OF[i].l.n; v++)
        if (!(AT(OF[i].l, v) >= OF[i].lo && AT(OF[i].l, v) <= OF[i].hi)) return drape_why(m, "%s of point %zu is %g: %g to %g, %s", OF[i].name, v, AT(OF[i].l, v), OF[i].lo, OF[i].hi, OF[i].is);
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) if (AT(c->tris, t).v[k] >= n) return drape_why(m, "triangle %zu has point %u, and there are %zu", t, AT(c->tris, t).v[k], n);
    for (size_t i = 0; i < c->seams.n; i++) for (int k = 0; k < 2; k++) if (AT(c->seams, i).v[k] >= n) return drape_why(m, "seam %zu has point %u, and there are %zu", i, AT(c->seams, i).v[k], n);
    for (size_t i = 0; i < c->cords.n; i++) {
        const DrapeCord *d = &AT(c->cords, i);
        for (size_t k = 0; k < d->v.n; k++) if (AT(d->v, k) >= n) return drape_why(m, "cord %zu has point %u, and there are %zu", i, AT(d->v, k), n);
        if (!(d->tight > -1. && d->tight < 0.95)) return drape_why(m, "cord %zu is drawn %g tighter: a share under 0.95, 0.1 is a tenth shorter", i, d->tight);
    }
    for (size_t i = 0; i < c->hauls.n; i++) {
        const DrapeHaul h = AT(c->hauls, i);
        if (h.p >= n) return drape_why(m, "point %u is to be pulled to a place, and there are %zu", h.p, n);
        for (int k = 0; k < 3; k++) if (!(fabs(h.to.c[k]) < 1e6)) return drape_why(m, "point %u is pulled to no place", h.p);
        for (size_t k = 0; k < i; k++) if (AT(c->hauls, k).p == h.p) return drape_why(m, "point %u is pulled to two places", h.p);
    }
    for (size_t i = 0; i < c->bands.n; i++) {
        const DrapeBand b = AT(c->bands, i);
        for (int k = 0; k < 3; k++) if (!(fabs(b.at.c[k]) < 1e6) || !(fabs(b.way.c[k]) < 1e6)) return drape_why(m, "tie %zu is nowhere", i);
        if (!(dlen(b.way) > 1e-9) || !(b.r > 1e-4 && b.r < 1e3) || !(b.wide > 1e-4 && b.wide < 1e3) || !(b.reach >= b.r && b.reach < 1e3)) return drape_why(m, "tie %zu: where its middle is, along what it goes round, and how near it is drawn in, metres, then how wide it is and how far off it takes hold, no less than that", i);
    }
    if (!(s->gap > 1e-5 && s->gap < 1.)) return drape_why(m, "gap=%g: how far off what it lies on it stays, metres; 0.0025 is usual", s->gap);
    if (!(s->friction >= 0. && s->friction <= 10.) || !(fabs(s->gravity) <= 100.) || !(s->time > 0. && s->time <= 60.) || (s->floored && !(fabs(s->floor) < 1e6))) return "friction is 0 to 10, gravity times the earth's, time up to 60 seconds, floor a height";
    if (!(s->folds == 0. || (s->folds >= 0.5 && s->folds <= 2000.))) return drape_why(m, "folds=%g: how many are laid across the whole piece, 0.5 to 2000", s->folds);
    const RFabric f = s->fabric;
    if (!(f.weight > 1e-4 && f.weight < 1e3) || !(f.stretch > 1e-2 && f.stretch < 1e8) || !(f.shear >= 0. && f.shear < 1e8) || !(f.bend >= 0. && f.bend < 1e3) || !(f.air >= 0. && f.air < 1e3)) return "that fabric is none";
    if (s->points < 100 || s->points > 200000) return drape_why(m, "points=%zu: how many of them are let fall, 100 to 200000; 24000 is usual", s->points);
    bool held = many || s->floored || c->packed.n || s->gravity == 0.;
    for (size_t i = 0; i < c->pin.n; i++) held |= AT(c->pin, i) != 0;
    for (size_t i = 0; i < c->hold.n; i++) held |= AT(c->hold, i) > 0.;
    held |= c->hauls.n > 0;
    if (!held) return "nothing holds the cloth: say what it lies on (on=), a floor=, or which points are pinned (an array pin)";
    return NULL;
}
/// How much cloth that is, as it was cut.
static double measured(const DrapeCloth *c) {
    const D3s at = c->rest.n ? c->rest : c->at;
    double s = 0.;
    if (c->cuts.n) { for (size_t i = 0; i + 2 < c->cuts.n; i += 3) s += dlen(dcross(dsub(AT(c->cuts, i + 1), AT(c->cuts, i)), dsub(AT(c->cuts, i + 2), AT(c->cuts, i)))) / 2.; return s; }
    for (size_t t = 0; t < c->tris.n; t++) { const Tri v = AT(c->tris, t); s += dlen(dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0])))) / 2.; }
    return s;
}
static void turned_over(Tris t) { for (size_t i = 0; i < t.n; i++) { const uint32_t x = AT(t, i).v[1]; AT(t, i).v[1] = AT(t, i).v[2]; AT(t, i).v[2] = x; } }
static const char *spot3(Mem *m, D3 p) { return drape_why(m, "(%.3f, %.3f, %.3f)", p.c[0], p.c[1], p.c[2]); }
/// Edges of three faces, and faces that look the other way than those beside them. Whether it is closed.
static bool looked_over(Mem *m, const char *name, D3s at, Tris tris, Ids own, bool sided, DrapeFaults *to) {
    const SideList s = cloth_sides_of(m, tris);
    size_t crowded = 0, open = 0, against = 0;
    uint32_t c = 0, a = 0;
    for (size_t e = 0; e < s.ends.n; e++) {
        const uint32_t from = AT(s.from, e), many = AT(s.from, e + 1) - from;
        const Edge v = AT(s.ends, e);
        open += many == 1;
        if (many > 2 && !crowded++) c = v.v[0];
        if (many != 2) continue;
        int way = 0;
        for (uint32_t i = 0; i < 2; i++) { const Tri f = AT(tris, AT(s.faces, from + i)); for (int k = 0; k < 3; k++) if (f.v[k] == v.v[0] && f.v[(k + 1) % 3] == v.v[1]) way++; }
        if (way != 1 && !against++) a = v.v[0];
    }
    if (crowded) FAULT(m, *to, AT(own, c), AT(at, c), 0.6, "%s: three faces or more on one edge, %zu times, at point %u %s; cloth has two at most", name, crowded, AT(own, c), spot3(m, AT(at, c)));
    if (against && sided) FAULT(m, *to, AT(own, a), AT(at, a), 0.7, "%s: faces look opposite ways across %zu edges, one at point %u %s: turn them alike, or press and packed push both ways there", name, against, AT(own, a), spot3(m, AT(at, a)));
    return !open;
}

// ------------------------------------------------------------------ what it lies on

LIST(ClothWall *, WallList);
typedef struct { WallList list; ClothOn on; const DrapeSet *set; } Ground;
static bool wall_look(void *of, size_t wall, const D3 *p, float far, double *d, D3 *at, D3 *way) { const Ground *g = of; return cloth_wall_look(g->on.walls.p[wall], *p, far, d, at, way); }
static bool wall_on(void *of) { const Ground *g = of; return !g->set->go_on || g->set->go_on(g->set->of); }
static void wall_mark(void *of, const D3 *at, size_t n) { (void)of; (void)at; (void)n; }

/// What of a body the cloth may come to: all within its own size of it, and what is under it.
static Mesh in_reach(Mem *m, const Mesh *body, D3 lo, D3 hi) {
    const double more = dlen(dsub(hi, lo)) * 0.6;
    Flags keep = {0};
    size_t kept = 0;
    const size_t n = body->corners.n / 3;
    SIZED(m, keep, n);
    for (size_t t = 0; t < n; t++) {
        bool in = true;
        for (int k = 0; k < 3; k++) {
            float a = AT(body->at, AT(body->corners, t * 3)).c[k], b = a;
            for (size_t c = 1; c < 3; c++) { const float x = AT(body->at, AT(body->corners, t * 3 + c)).c[k]; a = leastf(a, x); b = mostf(b, x); }
            in = in && (double)a < hi.c[k] + more && (double)b > lo.c[k] - more * (k == 2 ? 3. : 1.);
        }
        AT(keep, t) = in;
        kept += in;
    }
    return kept == n ? *body : mesh_keep(m, body, keep);
}
static int by_real(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }
static uint32_t root_of(Ids up, uint32_t v) { while (AT(up, v) != v) v = AT(up, v) = AT(up, AT(up, v)); return v; }
#define EYELET 0.12                    // metres across: pins nearer together than that are one tie
/// Which pins are one: those of an eyelet, no two sides of a triangle from each other.
static Ids pinned_as(Mem *m, const DrapeCloth *c, const SideList *s) {
    Ids up = {0}, by = {0};
    SIZED(m, up, c->at.n);
    SIZED(m, by, c->at.n);
    FILL(by, NOT_ONE);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t e = 0; e < s->ends.n; e++) for (int k = 0; k < 2; k++) {
        const uint32_t a = AT(s->ends, e).v[k], b = AT(s->ends, e).v[1 - k];
        if (!AT(c->pin, a)) continue;
        if (AT(c->pin, b)) AT(up, root_of(up, a)) = root_of(up, b);
        else if (AT(by, b) == NOT_ONE) AT(by, b) = a;
        else AT(up, root_of(up, a)) = root_of(up, AT(by, b));
    }
    return up;
}
/// Lines its points are chosen along first: cords, seams, and where it ends or its pins do.
LIST(Ids, IdRows);
static IdRows lines_of(Mem *m, const DrapeCloth *c) {
    IdRows o = {0}, next = {0};
    Ids seam = {0}, pins = {0};
    Flags done = {0};
    for (size_t i = 0; i < c->cords.n; i++) PUSH(m, o, AT(c->cords, i).v);
    for (size_t i = 0; i < c->seams.n; i++) PUSH(m, seam, AT(c->seams, i).v[0]);
    if (seam.n) PUSH(m, o, seam);
    const SideList s = cloth_sides_of(m, c->tris);
    ZEROED(m, next, c->at.n);
    ZEROED(m, done, c->at.n);
    for (size_t e = 0; e < s.ends.n; e++) {
        const Edge v = AT(s.ends, e);
        if (AT(s.from, e + 1) - AT(s.from, e) == 1) for (int k = 0; k < 2; k++) PUSH(m, AT(next, v.v[k]), v.v[1 - k]);
        if (AT(c->pin, v.v[0]) != AT(c->pin, v.v[1])) PUSH(m, pins, AT(c->pin, v.v[0]) ? v.v[0] : v.v[1]);
    }
    // An eyelet beside the edge comes before the edge, or points of that stand so near that none of the eyelet is chosen, and it holds nothing.
    if (pins.n) {
        const Ids one = pinned_as(m, c, &s);
        D3s lo = {0}, hi = {0};
        Flags by = {0};
        Ids first = {0};
        SIZED(m, lo, c->at.n);
        SIZED(m, hi, c->at.n);
        ZEROED(m, by, c->at.n);
        FILL(lo, d3(MOST, MOST, MOST));
        FILL(hi, d3(-MOST, -MOST, -MOST));
        for (size_t i = 0; i < c->at.n; i++) if (AT(c->pin, i)) {
            const uint32_t r = root_of(one, (uint32_t)i);
            AT(lo, r) = dleast(AT(lo, r), AT(c->at, i));
            AT(hi, r) = dmost(AT(hi, r), AT(c->at, i));
            AT(by, r) |= AT(next, i).n > 0;
        }
        for (size_t i = 0; i < c->at.n; i++) if (AT(c->pin, i)) { const uint32_t r = root_of(one, (uint32_t)i); if (!AT(by, r) && dlen(dsub(AT(hi, r), AT(lo, r))) < EYELET) PUSH(m, first, (uint32_t)i); }
        if (first.n) PUSH(m, o, first);
    }
    for (size_t i = 0; i < c->at.n; i++) {
        if (AT(done, i) || !AT(next, i).n) continue;
        Ids rim = {0};
        for (uint32_t v = (uint32_t)i; v != NOT_ONE;) {
            AT(done, v) = 1;
            PUSH(m, rim, v);
            uint32_t to = NOT_ONE;
            for (size_t k = 0; k < AT(next, v).n; k++) if (!AT(done, AT(AT(next, v), k))) { to = AT(AT(next, v), k); break; }
            v = to;
        }
        PUSH(m, o, rim);
    }
    if (pins.n) PUSH(m, o, pins);
    return o;
}
/// How long its sides are in the middle of them, and whether they are alike enough to fall as they are.
static double sided(Mem *m, const DrapeCloth *c, bool *even) {
    Reals l = {0};
    const D3s at = c->rest.n ? c->rest : c->at;
    if (c->cuts.n) { for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) PUSH(m, l, drape_cut_side(c, t, k)); }
    else {
        const SideList s = cloth_sides_of(m, c->tris);
        for (size_t e = 0; e < s.ends.n; e++) PUSH(m, l, dlen(dsub(AT(at, AT(s.ends, e).v[0]), AT(at, AT(s.ends, e).v[1]))));
    }
    if (l.n > 1) qsort(l.p, l.n, sizeof *l.p, by_real);
    const double mid = AT(l, l.n / 2);
    *even = AT(l, l.n / 100) > mid * 0.4 && AT(l, 0) > mid * 0.15;
    return mid;
}
/// The form it is filled with: itself, let in by so much, and no further than to the middle of what is thin.
static bool packed_in(Mem *m, const DrapeCloth *c, IdRows lines, double side, unsigned threads, Mesh *out) {
    double deep = 0.;
    for (size_t i = 0; i < c->packed.n; i++) deep = most(deep, AT(c->packed, i));
    // Let in by more than its points are apart it would go through itself at every bend: then some of them are enough.
    D3s at = c->at;
    Tris tris = c->tris;
    Reals in = c->packed;
    DrapeFew few;
    if (deep > side && drape_few(m, c->at, c->tris, lines.p, lines.n, (Edges){0}, NULL, deep * 1.5, &few)) { at = fewer3(m, c->at, few.from); tris = few.tris; in = fewer(m, c->packed, few.from); }
    const D3s ways = drape_ways(m, at, tris);
    V3s thin = {0}, to = {0};
    D3s sunk = {0};
    Tris kept = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, thin, narrow(AT(at, i)));
    const Mesh own = mesh_of_tris(m, thin, tris);
    const Bvh tree = bvh_new(m, mesh_tri3s(m, own.at, own.corners), threads);
    for (size_t i = 0; i < at.n; i++) {
        double by = most(AT(in, i), 0.);
        Hit h;
        const V3 back = narrow(dmul(AT(ways, i), -1.));
        if (by > 0. && bvh_ray(&tree, add(AT(thin, i), mul(back, 2e-4f)), back, (float)(by * 2.5), &h)) by = least(by, 0.4 * (double)h.t);
        PUSH(m, sunk, dsub(AT(at, i), dmul(AT(ways, i), by)));
    }
    // Where it is turned over by that it is drawn even until none of it is.
    D3s sum = {0};
    Reals many = {0};
    Flags bad = {0};
    SIZED(m, sum, at.n);
    SIZED(m, many, at.n);
    SIZED(m, bad, at.n);
    for (int turn = 0; turn < 40; turn++) {
        FILL(sum, d3(0., 0., 0.));
        FILL(many, 0.);
        FILL(bad, 0);
        size_t over = 0;
        for (size_t t = 0; t < tris.n; t++) {
            const Tri v = AT(tris, t);
            const D3 was = dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0]))), is = dcross(dsub(AT(sunk, v.v[1]), AT(sunk, v.v[0])), dsub(AT(sunk, v.v[2]), AT(sunk, v.v[0])));
            const bool turned = ddot(was, is) < 0.4 * dlen(was) * dlen(is);
            over += turned;
            for (int k = 0; k < 3; k++) {
                if (turned) AT(bad, v.v[k]) = 1;
                AT(sum, v.v[k]) = dadd(AT(sum, v.v[k]), dadd(AT(sunk, v.v[(k + 1) % 3]), AT(sunk, v.v[(k + 2) % 3])));
                AT(many, v.v[k]) += 2.;
            }
        }
        if (!over) break;
        for (size_t i = 0; i < at.n; i++) if (AT(bad, i)) AT(sunk, i) = dmul(dadd(AT(sunk, i), dmul(AT(sum, i), 1. / AT(many, i))), 0.5);
    }
    for (size_t i = 0; i < at.n; i++) PUSH(m, to, narrow(AT(sunk, i)));
    for (size_t t = 0; t < tris.n; t++) { const Tri v = AT(tris, t); if (AT(in, v.v[0]) >= 0. && AT(in, v.v[1]) >= 0. && AT(in, v.v[2]) >= 0.) PUSH(m, kept, v); }
    if (!kept.n) return false;
    *out = mesh_of_tris(m, to, kept);
    return true;
}

typedef struct { const Ground *g; D3s at; Reals deep; Ids of; } Starts;
static void starts(void *of, size_t from, size_t to) {
    const Starts *s = of;
    for (size_t i = from; i < to; i++) {
        double best = MOST, d;
        D3 at, way;
        for (size_t w = 0; w < s->g->on.walls.n; w++) if (cloth_wall_look(s->g->on.walls.p[w], AT(s->at, i), 0.3f, &d, &at, &way) && d < best) { best = d; AT(s->of, i) = (uint32_t)w; }
        AT(s->deep, i) = best;
    }
}

/// Where a body is open, which it should not be where cloth lies: how wide, and the way out there.
typedef struct { D3 at, out; double r; const char *of; bool sheet; } Hole;
LIST(Hole, Holes);
static void holes_of(Mem *m, const Mesh *body, const char *name, double far, Holes *to) {
    D3s at = {0};
    Tris tris = {0};
    for (size_t i = 0; i < body->at.n; i++) PUSH(m, at, wide(AT(body->at, i)));
    const Ids one = drape_one(m, at, far * 1e-6);
    for (size_t k = 0; k + 2 < body->corners.n; k += 3) PUSH(m, tris, (Tri){{AT(one, AT(body->corners, k)), AT(one, AT(body->corners, k + 1)), AT(one, AT(body->corners, k + 2))}});
    const SideList s = cloth_sides_of(m, tris);
    Edges rim = {0};
    Ids up = {0}, many = {0}, which = {0};
    SIZED(m, up, at.n);
    ZEROED(m, many, at.n);
    SIZED(m, which, at.n);
    FILL(which, NOT_ONE);
    for (size_t i = 0; i < at.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t e = 0; e < s.ends.n; e++) {
        if (AT(s.from, e + 1) - AT(s.from, e) != 1) continue;
        const Tri v = AT(tris, AT(s.faces, AT(s.from, e)));
        const Edge q = AT(s.ends, e);
        for (int k = 0; k < 3; k++) if (side_key(v.v[k], v.v[(k + 1) % 3]) == side_key(q.v[0], q.v[1])) { PUSH(m, rim, (Edge){{v.v[k], v.v[(k + 1) % 3]}}); break; }
        AT(up, root_of(up, q.v[0])) = root_of(up, q.v[1]);
    }
    const size_t first = to->n;
    for (size_t e = 0; e < rim.n; e++) {
        const uint32_t r = root_of(up, AT(rim, e).v[0]);
        if (AT(which, r) == NOT_ONE) { AT(which, r) = (uint32_t)to->n; PUSH(m, *to, ((Hole){.of = name})); }
        Hole *h = &AT(*to, AT(which, r));
        h->at = dadd(h->at, AT(at, AT(rim, e).v[0]));
        AT(many, AT(which, r) - first)++;
    }
    for (size_t i = first; i < to->n; i++) AT(*to, i).at = dmul(AT(*to, i).at, 1. / (double)AT(many, i - first));
    // Round a hole its faces' sides run the other way than round what they are the inside of.
    for (size_t e = 0; e < rim.n; e++) {
        Hole *h = &AT(*to, AT(which, root_of(up, AT(rim, e).v[0])));
        const D3 a = dsub(AT(at, AT(rim, e).v[0]), h->at), b = dsub(AT(at, AT(rim, e).v[1]), h->at);
        h->out = dsub(h->out, dcross(a, b));
        h->r = most(h->r, dlen(a));
    }
    // What is as wide as the body is where it ends: no hole. And what is open there or in two places is a sheet one is within, a shirt or a skirt, its neck as open as its hem:
    // cloth that dips into it is as it should be, and nobody can close it. Those are kept only so that it is not told as sunk in.
    size_t ends = 0;
    for (size_t i = first; i < to->n; i++) ends += AT(*to, i).r >= far * 0.25 ? 2 : AT(*to, i).r >= far * 0.05;
    size_t kept = first;
    for (size_t i = first; i < to->n; i++) if (AT(*to, i).r < far * 0.25 && dlen(AT(*to, i).out) > 1e-12) { Hole h = AT(*to, i); h.out = dunit(h.out); h.sheet = ends > 1; AT(*to, kept++) = h; }
    to->n = kept;
}
/// How much is in a form with each of its openings shut, below 0 where its faces look into it, wherever it lies; how much skin it has, and how much those openings want.
typedef struct { double full, all, open; } Held;
static Held held_in(Mem *m, D3s at, Tris tris) {
    const SideList s = cloth_sides_of(m, tris);
    Ids up = {0};
    D3s mid = {0};
    Reals many = {0};
    double full = cloth_volume(at, tris), open_ = 0., all = 0.;
    SIZED(m, up, at.n);
    ZEROED(m, mid, at.n);
    ZEROED(m, many, at.n);
    for (size_t i = 0; i < at.n; i++) AT(up, i) = (uint32_t)i;
    #define RIM(e) (AT(s.from, (e) + 1) - AT(s.from, e) == 1)
    for (size_t e = 0; e < s.ends.n; e++) if (RIM(e)) AT(up, root_of(up, AT(s.ends, e).v[0])) = root_of(up, AT(s.ends, e).v[1]);
    for (size_t e = 0; e < s.ends.n; e++) if (RIM(e)) for (int k = 0; k < 2; k++) { const uint32_t v = AT(s.ends, e).v[k], r = root_of(up, v); AT(mid, r) = dadd(AT(mid, r), AT(at, v)); AT(many, r) += 1.; }
    // Each opening shut by a fan from its middle, turned as the faces beside it are.
    for (size_t e = 0; e < s.ends.n; e++) if (RIM(e)) {
        const Tri v = AT(tris, AT(s.faces, AT(s.from, e)));
        const uint32_t r = root_of(up, AT(s.ends, e).v[0]);
        const D3 c = dmul(AT(mid, r), 1. / AT(many, r));
        for (int k = 0; k < 3; k++) if (side_key(v.v[k], v.v[(k + 1) % 3]) == side_key(AT(s.ends, e).v[0], AT(s.ends, e).v[1])) {
            const D3 a = AT(at, v.v[(k + 1) % 3]), b = AT(at, v.v[k]);
            full += ddot(a, dcross(b, c)) / 6.;
            open_ += dlen(dcross(dsub(b, a), dsub(c, a))) / 2.;
            break;
        }
    }
    #undef RIM
    for (size_t t = 0; t < tris.n; t++) { const Tri v = AT(tris, t); all += dlen(dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0])))) / 2.; }
    return (Held){full, all, open_};
}
/// Whether a tube or a bag, open by less than a third of itself, has its faces looking into it: then what pushes along them pushes it flat.
static bool looks_in(Mem *m, D3s at, Tris tris) {
    const Held h = held_in(m, at, tris);
    // A sheet that is a little hollow holds next to nothing for its size: a ball holds a tenth of its area to the power of one and a half.
    return h.full < -0.02 * pow(h.all, 1.5) && h.open < h.all / 3.;
}
/// Cloth over one, which is taken for cloth inside the body there: as far as `deep` tells.
static bool sunk_in(Mem *m, Holes holes, D3s now, const Reals *deep, double gap, const D3 *at, Ids own, DrapeFaults *to) {
    bool any = false;
    for (size_t h = 0; h < holes.n; h++) {
        const Hole q = AT(holes, h);
        size_t in = 0;
        uint32_t worst = 0;
        for (size_t i = 0; i < now.n; i++) {
            if (dlen(dsub(AT(now, i), q.at)) > q.r || AT(*deep, i) > -gap * 0.8) continue;
            if (!in++ || AT(*deep, i) < AT(*deep, worst)) worst = (uint32_t)i;
        }
        // `at`: the deepest place of all, where there is one.
        const bool here = at && dlen(dsub(*at, q.at)) <= q.r;
        if (in < 4 && !here) continue;
        if (!in) for (size_t i = 0; i < now.n; i++) if (dlen(dsub(AT(now, i), *at)) < dlen(dsub(AT(now, worst), *at))) worst = (uint32_t)i;
        any = true;
        if (q.sheet) continue;
        FAULT(m, *to, AT(own, worst), AT(now, worst), 1.5, "%s has a hole %.0f mm wide at %s, and the cloth over it counts as inside, as at point %u: close it", q.of, q.r * 2e3, spot3(m, q.at), AT(own, worst));
    }
    return any;
}

// ------------------------------------------------------------------ what is tied elsewhere than where it was laid

#define DRAWN 1.6                      // a pin further off what it is fast to than that many times what lies between is led to its place
#define LED_BY 0.6                     // metres a second
#define LED_MOST 2.5                   // seconds
#define LIFTED 0.35                    // metres: cloth is moved no further than that to be all on one side of a pole
/// Where each pinned point is held in the end, and which of them begin nearer to the cloth round them and are led there as it falls; what the cloth hangs over. `laid`: all of it as it
/// was given. `own`: each point's number there. `names`: of each body, and of each wall.
typedef struct { D3s to, laid; Flags led; Ids own; double seconds; DrapePosts posts; size_t firm; DrapeRoom room; const DrapeBody *bodies; const char *const *names; } Tied;
/// Pins that hang together are taken to where the cloth round them would have them, all of them alike.
static void led_from(Mem *m, DrapeCloth *c, Tied *t, Ids up) {
    const size_t n = c->at.n;
    D3s by = {0};
    Reals many = {0}, drawn = {0};
    ZEROED(m, by, n);
    ZEROED(m, many, n);
    ZEROED(m, drawn, n);
    ZEROED(m, t->led, n);
    for (size_t k = 0; k < c->tris.n; k++) for (int q = 0; q < 3; q++) {
        uint32_t a = AT(c->tris, k).v[q], b = AT(c->tris, k).v[(q + 1) % 3];
        if (AT(c->pin, a) == AT(c->pin, b)) continue;
        if (AT(c->pin, b)) { const uint32_t x = a; a = b; b = x; }
        const double cut = most(drape_cut_side(c, k, q), 1e-7);
        const D3 d = dsub(AT(c->at, b), AT(c->at, a));
        const double l = dlen(d);
        const uint32_t r = root_of(up, a);
        AT(drawn, r) = most(AT(drawn, r), l / cut);
        AT(by, r) = dadd(AT(by, r), dmul(d, l > cut ? 1. - cut / l : 0.));
        AT(many, r) += 1.;
    }
    double far = 0.;
    for (size_t i = 0; i < n; i++) {
        if (!AT(c->pin, i)) continue;
        const uint32_t r = root_of(up, (uint32_t)i);
        if (!(AT(drawn, r) > DRAWN)) continue;
        AT(t->led, i) = 1;
        AT(c->at, i) = dadd(AT(c->at, i), dmul(AT(by, r), 1. / AT(many, r)));
        far = most(far, dlen(dsub(AT(t->to, i), AT(c->at, i))));
    }
    t->seconds = far > 0. ? within(far / LED_BY, 0.2, LED_MOST) : 0.;
}

// ------------------------------------------------------------------ one fall

/// What a level is let fall with: all by its own numbers.
typedef struct { DrapeFew few; double gathered; Reals cut; Flags beside; D3s now; Reals tight, by; ClothTies ties; ClothFell fell; } Level;
static Ids lined(Mem *m, const DrapeFew *few, Ids v) {
    Ids o = {0};
    for (size_t i = 0; i < v.n; i++) { const uint32_t l = AT(few->label, AT(v, i)); if (l != NOT_ONE && (!o.n || AT(o, o.n - 1) != l)) PUSH(m, o, l); }
    if (o.n > 1 && AT(o, 0) == AT(o, o.n - 1)) o.n--;
    return o;
}
/// Each of the few has the middle of what those have that are nearest to it.
static Reals middled(Mem *m, const DrapeFew *few, Reals l) {
    Reals o = {0};
    Ids many = {0};
    if (!l.n) return o;
    ZEROED(m, o, few->from.n);
    ZEROED(m, many, few->from.n);
    for (size_t i = 0; i < l.n; i++) { const uint32_t k = AT(few->label, i); if (k == NOT_ONE) continue; AT(o, k) += AT(l, i); AT(many, k)++; }
    for (size_t i = 0; i < o.n; i++) AT(o, i) = AT(many, i) ? AT(o, i) / (double)AT(many, i) : 0.;
    return o;
}
/// How large its folds are beside those of cotton: as cloth on something soft has them, the fourth root of how stiff it is.
static double fold_size(const DrapeCloth *c, const DrapeSet *set) {
    double stiff = 0.;
    for (size_t i = 0; i < c->stiff.n; i++) stiff += AT(c->stiff, i) / (double)c->stiff.n;
    return within(pow(set->fabric.bend * (c->stiff.n ? stiff : 1.) / 7e-6, 0.25), 0.3, 4.);
}
/// How far cloth hangs under what it is pinned by.
static double hangs(const DrapeCloth *c, D3s now) {
    double low = MOST, high = 0., n = 0.;
    for (size_t i = 0; i < now.n; i++) { low = least(low, AT(now, i).c[2]); if (AT(c->pin, i)) { high += AT(now, i).c[2]; n += 1.; } }
    return n > 0. ? high / n - low : 0.;
}
/// How much cloth one fold takes `under` a line it is gathered on, in metres: bending wants them wide and what hangs on them wants them fine, so they begin
/// small and grow with the root of the way down (Cerda, Mahadevan and Pasini 2004, The elements of draping).
static double gather_fold(const DrapeCloth *c, const DrapeSet *set, double hang, double under) {
    double stiff = c->stiff.n ? 0. : 1., heavy = c->weight.n ? 0. : 1.;
    for (size_t i = 0; i < c->stiff.n; i++) stiff += AT(c->stiff, i) / (double)c->stiff.n;
    for (size_t i = 0; i < c->weight.n; i++) heavy += AT(c->weight, i) / (double)c->weight.n;
    return 5. * pow(set->fabric.bend * stiff / most(set->fabric.weight * heavy * 9.81 * set->gravity * hang, 1e-9), 0.25) * sqrt(under);
}
/// Two points beside each other, as they were cut.
static double beside(const DrapePattern *p, D3s cut, uint32_t a, uint32_t b) { return p ? drape_cut_far(p, a, b, NOT_ONE, NOT_ONE) : dlen(dsub(AT(cut, b), AT(cut, a))); }
#define GATHERED 0.8                  // pins nearer to each other than that share of what lies between them gather it
#define GATHER_ROWS 3.                // so many rows of points on it has all its width again, drawn in to half of it; and more, the more it is drawn in
/// Which each of these few points is sewn to, where the two lie apart.
static Ids sewn_to(Mem *m, const DrapeCloth *c, const DrapeFew *few) {
    Ids o = {0};
    if (!c->seams.n) return o;
    SIZED(m, o, few->from.n);
    FILL(o, NOT_ONE);
    for (size_t i = 0; i < c->seams.n; i++) {
        const uint32_t a = AT(few->label, AT(c->seams, i).v[0]), b = AT(few->label, AT(c->seams, i).v[1]);
        if (a == NOT_ONE || b == NOT_ONE || a == b) continue;
        if (AT(o, a) == NOT_ONE) AT(o, a) = b;
        if (AT(o, b) == NOT_ONE) AT(o, b) = a;
    }
    return o;
}
/// A long edge pinned or sewn to a short one. No fold of it is finer than its points are, so the rows beside the seam cannot have their width: pushed to it,
/// they draw the cloth out along the other way. There the folds are taken for smaller than can be seen, and the width comes back within a few rows. How short
/// the shortest is, as a share of what is sewn to it: 1 where nothing is gathered. `pieces`: which piece of the pattern each triangle is of.
static double gathered(Mem *m, const DrapeCloth *c, const DrapeFew *few, const DrapePattern *sewn, D3s now, Ids pieces, Side3s *sides, Flags *beside_) {
    typedef struct { double by, laid, far; D3 along; uint32_t piece; } Row;
    LIST(Row, Rows);
    Rows rows = {0}, next = {0};
    SIZED(m, rows, few->from.n);
    FILL(rows, ((Row){1., 1., MOST, d3(0., 0., 0.), 0}));
    double most_ = 1.;
    const Ids with = sewn_to(m, c, few);
    const D3s cut = c->rest.n ? c->rest : c->at;
    #define PINNED(i) (AT(c->pin, AT(few->from, i)) != 0)
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t v[2] = {AT(few->tris, t).v[k], AT(few->tris, t).v[(k + 1) % 3]}, p[2] = {AT(few->from, v[0]), AT(few->from, v[1])};
        const D3 d = dsub(AT(now, v[1]), AT(now, v[0]));
        const double own = AT(*sides, t).l[k];
        double to = MOST;
        if (PINNED(v[0]) && PINNED(v[1])) to = dlen(d);
        else {
            if (sewn && drape_cut_in(sewn, AT(pieces, t), p[0], p[1]) > 0.) to = drape_cut_far(sewn, p[0], p[1], NOT_ONE, NOT_ONE);
            if (with.n && AT(with, v[0]) != NOT_ONE && AT(with, v[1]) != NOT_ONE && AT(with, v[0]) != AT(with, v[1])) {
                const uint32_t a = AT(few->from, AT(with, v[0])), b = AT(few->from, AT(with, v[1]));
                to = least(to, PINNED(AT(with, v[0])) && PINNED(AT(with, v[1])) ? dlen(dsub(AT(now, AT(with, v[0])), AT(now, AT(with, v[1])))) : beside(sewn, cut, a, b));
            }
        }
        const double q = most(to / own, 0.05);
        if (!(q < GATHERED)) continue;
        most_ = least(most_, q);
        for (int e = 0; e < 2; e++) if (q < AT(rows, v[e]).by) AT(rows, v[e]) = (Row){q, within(dlen(d) / own, 0.05, 1.), 0., dunit(d), AT(pieces, t)};
    }
    if (!(most_ < 1.)) return 1.;
    const double many = within(GATHER_ROWS * (1. / most_ - 1.), 2., 8.), wide_ = few->apart * many;
    for (int turn = 0; turn < (int)many + 1; turn++) {
        next = COPY_OF(m, rows);
        for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 6; k++) {
            const int from = k % 3, to = (k < 3 ? k + 1 : k + 2) % 3;
            const Row r = AT(rows, AT(few->tris, t).v[from]);
            Row *o = &AT(next, AT(few->tris, t).v[to]);
            const double far = r.far + AT(*sides, t).l[k < 3 ? from : to];
            if (r.by < 1. && r.piece == AT(pieces, t) && !PINNED(AT(few->tris, t).v[to]) && far < wide_ && far < o->far) *o = (Row){r.by, r.laid, far, r.along, r.piece};
        }
        rows = next;
    }
    ZEROED(m, *beside_, rows.n);
    for (size_t i = 0; i < rows.n; i++) AT(*beside_, i) = AT(rows, i).by < 1.;
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t v[2] = {AT(few->tris, t).v[k], AT(few->tris, t).v[(k + 1) % 3]};
        const Row a = AT(rows, v[0]), b = AT(rows, v[1]), *r = a.far < b.far ? &a : &b;
        if (!(r->by < 1.) || r->piece != AT(pieces, t)) continue;
        const double by = r->by + (1. - r->by) * least((least(a.far, wide_) + least(b.far, wide_)) / (2. * wide_), 1.);
        // How much of it runs along the seam, as it was cut.
        const D3 d = dsub(AT(now, v[1]), AT(now, v[0]));
        const double x = ddot(d, r->along) / r->laid, y2 = most(ddot(d, d) - ddot(d, r->along) * ddot(d, r->along), 0.), share_ = x * x / most(x * x + y2, 1e-18);
        const double own = AT(*sides, t).l[k];
        AT(*sides, t).l[k] *= sqrt(by * by * share_ + 1. - share_);
        // Laid in folds it has its width already.
        if (c->crease.n) AT(*sides, t).l[k] = most(AT(*sides, t).l[k], least(dlen(d), own));
    }
    #undef PINNED
    return most_;
}
static ClothSewn body_of(Mem *m, const DrapeCloth *c, Level *l, const DrapeSet *set) {
    const DrapeFew *few = &l->few;
    const D3s cut = c->rest.n ? c->rest : c->at;
    const DrapePattern *sewn = drape_pattern(m, c, few);
    const Reals still = middled(m, few, c->hold), along = middled(m, few, c->slack[0]), across = middled(m, few, c->slack[1]), stiff = middled(m, few, c->stiff), weight = middled(m, few, c->weight);
    ClothPattern p = {.at = l->now, .tris = few->tris, .sided = true};
    Ids pieces = {0};
    ZEROED(m, pieces, few->tris.n);
    for (size_t t = 0; t < few->tris.n; t++) {
        const Tri v = AT(few->tris, t);
        Side3 s;
        if (sewn) AT(pieces, t) = drape_cut_piece(sewn, AT(few->from, v.v[0]), AT(few->from, v.v[1]), AT(few->from, v.v[2]));
        for (int k = 0; k < 3; k++) {
            const uint32_t a = v.v[k], b = v.v[(k + 1) % 3];
            const D3 d = dsub(AT(cut, AT(few->from, b)), AT(cut, AT(few->from, a)));
            // Along a seam between two pieces each has its own length.
            const double own = sewn && AT(pieces, t) != NOT_ONE ? drape_cut_in(sewn, AT(pieces, t), AT(few->from, a), AT(few->from, b)) : 0.;
            const double long_ = most(own > 0. ? own : sewn ? drape_cut_far(sewn, AT(few->from, a), AT(few->from, b), a, b) : dlen(d), 1e-7), x = 1. + (along.n ? (AT(along, a) + AT(along, b)) / 2. : 0.), y = across.n ? 1. + (AT(across, a) + AT(across, b)) / 2. : x;
            double share_ = 1., straight = 0.;
            if (across.n && c->way.n) { const D3 w = dunit(dadd(AT(c->way, AT(few->from, a)), AT(c->way, AT(few->from, b)))); share_ = least(ddot(d, w) * ddot(d, w) / (sewn ? most(ddot(d, d), 1e-14) : long_ * long_), 1.); }
            // Of a tube that was cut straight the way along is not what it is where it lies, bent.
            if (c->along.n) straight = fabs(AT(c->along, AT(few->from, b)) - AT(c->along, AT(few->from, a))) / long_;
            // What is held fast has no room for more cloth than it is: that would only ripple there.
            const double room = (still.n ? 1. - (AT(still, a) + AT(still, b)) / 2. : 1.) * (c->along.n ? 2. : 1.);
            s.l[k] = long_ * (1. + (sqrt(x * x * (c->along.n ? straight * straight : share_) + y * y * (1. - share_)) - 1.) * least(room, 1.));
        }
        PUSH(m, p.sides, s);
    }
    const Side3s plain = COPY_OF(m, p.sides);
    l->gathered = gathered(m, c, few, sewn, l->now, pieces, &p.sides, &l->beside);
    for (size_t i = 0; i < few->from.n; i++) if (AT(c->pin, AT(few->from, i))) PUSH(m, p.held, (uint32_t)i);
    ClothSewn b = cloth_body(m, &p, &set->fabric, few->apart, 1.);
    // What was let in there is not drawn out before it is longer than it was cut: each of the ties by its side.
    if (l->gathered < 1.) {
        const SideList s = cloth_sides_of(m, few->tris);
        for (size_t e = 0; e < s.ends.n; e++) {
            const uint32_t t = AT(s.faces, AT(s.from, e));
            const Tri v = AT(few->tris, t);
            for (int k = 0; k < 3; k++) if (side_key(v.v[k], v.v[(k + 1) % 3]) == side_key(AT(s.ends, e).v[0], AT(s.ends, e).v[1])) { PUSH(m, l->cut, AT(plain, t).l[k]); break; }
        }
    }
    if (weight.n) for (size_t i = 0; i < b.mass.n; i++) AT(b.mass, i) = most(AT(b.mass, i) * AT(weight, i), 1e-9);
    // Cloth that was worn gives where it is bent sharply: so a fold is sharp on its crest and plain beside it.
    if (c->hold.n) for (size_t i = 0; i < b.bends.n; i++) { Bend *q = &AT(b.bends, i); q->k *= WORN; q->crease = CREASE * 2. * WORN * set->fabric.bend / q->k; }
    if (stiff.n) for (size_t i = 0; i < b.bends.n; i++) { Bend *q = &AT(b.bends, i); q->k *= (AT(stiff, q->v[0]) + AT(stiff, q->v[1])) / 2.; }
    // What no triangle has of these is nobody's: it stays.
    Flags used = {0};
    ZEROED(m, used, few->from.n);
    for (size_t t = 0; t < few->tris.n; t++) for (int k = 0; k < 3; k++) AT(used, AT(few->tris, t).v[k]) = 1;
    for (size_t i = 0; i < used.n; i++) if (!AT(used, i)) AT(b.held, i) = 1;
    // A bend of nothing would divide by it.
    for (size_t i = 0; i < b.bends.n; i++) AT(b.bends, i).k = most(AT(b.bends, i).k, 1e-12);
    Book ties = book_of(m, b.ties.n);
    for (size_t i = 0; i < b.ties.n; i++) *book_at(&ties, side_key(AT(b.ties, i).v[0], AT(b.ties, i).v[1])) = (uint32_t)i;
    for (size_t i = 0; i < c->cords.n; i++) {
        const DrapeCord *d = &AT(c->cords, i);
        const Ids v = lined(m, few, d->v);
        const size_t n = d->v.n;
        double all = 0., now = 0.;
        for (size_t k = 0; k + (d->closed ? 0 : 1) < n; k++) all += beside(sewn, cut, AT(d->v, k), AT(d->v, (k + 1) % n));
        const size_t sides = v.n < 2 ? 0 : d->closed && v.n > 2 ? v.n : v.n - 1;
        for (size_t k = 0; k < sides; k++) now += beside(sewn, cut, AT(few->from, AT(v, k)), AT(few->from, AT(v, (k + 1) % v.n)));
        for (size_t k = 0; k < sides; k++) {
            const uint32_t a = AT(v, k), e = AT(v, (k + 1) % v.n), had = book_has(&ties, side_key(a, e));
            const Tie t = {{a, e}, most(beside(sewn, cut, AT(few->from, e), AT(few->from, a)) * (now > 0. ? least(all / now, 1.5) : 1.) * (1. - d->tight), 1e-6), most(set->fabric.stretch, 3000.) * 4.};
            if (had == NOT_ONE) { *book_at(&ties, side_key(a, e)) = (uint32_t)b.ties.n; PUSH(m, b.ties, t); } else AT(b.ties, had) = t;
        }
    }
    for (size_t i = 0; i < c->seams.n; i++) {
        const uint32_t a = AT(few->label, AT(c->seams, i).v[0]), e = AT(few->label, AT(c->seams, i).v[1]);
        if (a != e && a != NOT_ONE && e != NOT_ONE && (!b.seams.n || AT(b.seams, b.seams.n - 1).v[0] != a || AT(b.seams, b.seams.n - 1).v[1] != e)) PUSH(m, b.seams, (Edge){{a, e}});
    }
    return b;
}
LIST(ClothBound, Bounds);
/// Whether a tie takes hold of what was laid there, and how far from its line that is.
static bool in_band(const DrapeBand *b, D3 laid, double least_, double *off) {
    const D3 d = dsub(laid, b->at);
    const double along = ddot(d, b->way);
    *off = dlen(dsub(d, dmul(b->way, along)));
    return fabs(along) < most(b->wide / 2., least_) && *off < b->reach;
}
static Bounds bounds_of(Mem *m, const DrapeCloth *c, const DrapeFew *few) {
    Bounds o = {0};
    for (size_t k = 0; k < c->bands.n; k++) for (size_t i = 0; i < few->from.n; i++) {
        const DrapeBand *b = &AT(c->bands, k);
        double off;
        if (in_band(b, AT(c->at, AT(few->from, i)), few->apart * 0.6, &off)) PUSH(m, o, ((ClothBound){(uint32_t)i, b->at, b->way, off, b->r}));
    }
    return o;
}
/// What is much longer than its room, let out all at once, is thrown into a tangle that holds itself: so it grows into its length by and by.
static void grown(Mem *m, const ClothSewn *b, const ClothBody *body, const ClothRules *r, bool wide_) {
    Reals by = {0};
    ClothTies ties = {0};
    for (size_t i = 0; i < b->ties.n; i++) PUSH(m, by, fabs(AT(b->ties, i).rest / most(dlen(dsub(AT(b->at, AT(b->ties, i).v[0]), AT(b->at, AT(b->ties, i).v[1]))), 1e-6) - 1.));
    Reals all = COPY_OF(m, by);
    if (!all.n) return;
    if (all.n > 1) qsort(all.p, all.n, sizeof *all.p, by_real);
    const int times = (int)within(ceil(AT(all, all.n * 19 / 20) / (body->n_hold ? 0.012 : 0.12)) - 1., 0., wide_ ? 24. : body->n_hold ? 12. : 7.);
    const D3s from = COPY_OF(m, b->at);
    ClothBody o = *body;
    ClothRules u = *r;
    u.time = 0.2;
    for (int k = 0; k < times; k++) {
        const double part = (double)(k + 1) / (double)(times + 1);
        ties.n = 0;
        for (size_t i = 0; i < b->ties.n; i++) {
            Tie t = AT(b->ties, i);
            t.rest = most(dlen(dsub(AT(from, t.v[0]), AT(from, t.v[1]))), 1e-6) * (1. - part) + t.rest * part;
            PUSH(m, ties, t);
        }
        o.ties = ties.p;
        if (cloth_fall(&o, &u).what != FELL) return;
    }
}
LIST(ClothLed, ClothLeds);
/// How far each is from the nearest of those that are 0 already, along the threads.
static void threads_to(const ClothSewn *b, Reals far) {
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < b->ties.n; i++) {
            const Tie *t = &AT(b->ties, i);
            double *x = &AT(far, t->v[0]), *y = &AT(far, t->v[1]);
            if (*x > *y + t->rest) { *x = *y + t->rest; more = true; }
            if (*y > *x + t->rest) { *y = *x + t->rest; more = true; }
        }
    }
}
/// The cloth as it began, `was`, with what is led at its place already and the rest of it gone along, less and less towards what holds it: between them it goes out in a
/// bow as deep as there is cloth for, to the side of it those places are on (`side` 0), to the other (1), or down (2). False: something it lies on is on the way there.
static bool bowed(Mem *m, const Ground *g, ClothSewn *b, D3s was, ClothLeds led, D3s post, Tris posts, D3 down, int side) {
    const size_t n = was.n;
    LIST(Reals, Fars);
    Fars far = {0};
    Flags is_led = {0};
    ZEROED(m, is_led, n);
    for (size_t i = 0; i < led.n; i++) AT(is_led, AT(led, i).p) = 1;
    for (size_t i = 0; i <= led.n; i++) {
        Reals f = {0};
        SIZED(m, f, n);
        FILL(f, MOST);
        if (i < led.n) AT(f, AT(led, i).p) = 0.;
        else for (size_t k = 0; k < n; k++) if (AT(b->held, k) && !AT(is_led, k)) AT(f, k) = 0.;
        threads_to(b, f);
        PUSH(m, far, f);
    }
    const Reals fast = AT(far, led.n);
    const D3s ways = drape_ways(m, was, b->tris);
    for (size_t k = 0; k < n; k++) {
        if (AT(b->held, k) && !AT(is_led, k)) { AT(b->at, k) = AT(was, k); continue; }
        // Each has its say by how near it is, and what is held fast has its own, which is to stay.
        double all = AT(fast, k) < MOST ? 1. / most(AT(fast, k), 1e-9) : 0.;
        D3 by = d3(0., 0., 0.);
        for (size_t i = 0; i < led.n; i++) {
            const double d = AT(AT(far, i), k);
            if (!(d < MOST)) continue;
            const uint32_t p = AT(led, i).p;
            const double near = 1. / most(d, 1e-9), rest = AT(fast, p);
            const D3 to = dsub(AT(led, i).to, AT(was, p)), out = AT(ways, p);
            // Two straight legs to the lowest of the bow would take all of the cloth; round, it is a little less deep.
            const double share_ = AT(fast, k) < MOST ? near / (near + 1. / most(AT(fast, k), 1e-9)) : 1.;
            double across = MOST;
            for (size_t q = 0; rest < MOST && q < n; q++) if (AT(b->held, q) && !AT(is_led, q)) across = least(across, dlen(dsub(AT(led, i).to, AT(was, q))));
            const double deep = rest < MOST && across < rest ? 0.45 * sqrt(rest * rest - across * across) * sin(3.14159265358979 * share_) : 0.;
            const D3 way = side == 2 ? down : dmul(out, (ddot(to, out) < 0.) == (side == 0) ? -1. : 1.);
            by = dadd(by, dmul(dadd(to, dmul(way, deep)), near));
            all += near;
        }
        AT(b->at, k) = all > 0. ? dadd(AT(was, k), dmul(by, 1. / all)) : AT(was, k);
    }
    for (size_t i = 0; i < led.n; i++) AT(b->at, AT(led, i).p) = AT(led, i).to;
    enum { STEPS = 12 };
    for (size_t k = 0; k < n; k++) {
        const D3 a = AT(was, k), z = AT(b->at, k), d = dsub(z, a);
        for (int s = 1; s < STEPS; s++) {
            const D3 p = dadd(a, dmul(d, (double)s / (double)STEPS));
            if (g->on.floored && p.c[2] < g->on.floor && a.c[2] > g->on.floor) return false;
            for (size_t w = 0; w < g->on.walls.n; w++) { double in; D3 at, way; if (wall_look((void *)(uintptr_t)g, w, &p, 0.25f, &in, &at, &way) && in < -0.004) return false; }
        }
        for (size_t t = 0; t < posts.n; t++) { const Tri v = AT(posts, t); double s; if (cloth_pierces(a, z, AT(post, v.v[0]), AT(post, v.v[1]), AT(post, v.v[2]), &s)) return false; }
    }
    return true;
}
LIST(ClothShare, PatchShares);
typedef struct { Reals hold, keep; D3s home; PatchShares of; size_t patches; } Laid;
/// What draws a level back to where it was laid.
static Laid laid_by(Mem *m, const DrapeCloth *c, const Level *l, const DrapeSet *set, const ClothSewn *b, unsigned threads) {
    Laid o = {0};
    const Reals by = middled(m, &l->few, c->hold), weight = middled(m, &l->few, c->weight);
    if (!by.n) return o;
    o.home = fewer3(m, c->at, l->few.from);
    const double wide_ = PATCH_WIDE * fold_size(c, set);
    DrapeFew few = {0};
    if (wide_ > l->few.apart * 1.3) (void)drape_few(m, o.home, l->few.tris, NULL, 0, (Edges){0}, NULL, wide_, &few);
    if (few.tris.n) {
        o.patches = few.from.n;
        const DrapeHolds h = drape_holds(m, o.home, &few, threads);
        for (size_t i = 0; i < h.n; i++) { const DrapeHold q = AT(h, i); PUSH(m, o.of, q.v[0] == NOT_ONE ? (ClothShare){0} : ((ClothShare){{q.v[0], q.v[1], q.v[2]}, {q.w[0], q.w[1], q.w[2]}})); }
    }
    for (size_t i = 0; i < by.n; i++) {
        const double h = AT(b->held, i) ? 0. : AT(by, i), kilos = AT(b->mass, i), square = kilos / (set->fabric.weight * (weight.n ? most(AT(weight, i), 1e-6) : 1.)), patch = PATCH_BACK * h * kilos;
        PUSH(m, o.hold, drawn_back(h) * square + (o.patches ? 0. : patch));
        if (o.patches) PUSH(m, o.keep, patch);
    }
    return o;
}
/// Whether it went through itself as it was laid, near where this point of the level was: where. Then its own two layers push each other away, and draw it out or tear it.
static bool through_itself(Mem *m, D3s laid, const Level *l, unsigned threads, uint32_t point, D3 *at) {
    const D3s was = fewer3(m, laid, l->few.from);
    Apart *self = apart_new(m, was.n, l->few.tris, (Edges){0}, 1e-4, l->few.apart, threads);
    const Pierceds cuts = apart_through(m, self, was);
    double near = l->few.apart * 5.;
    bool is = false;
    for (size_t i = 0; i < cuts.n; i++) {
        const D3 p = AT(was, AT(l->few.tris, AT(cuts, i).tri).v[0]);
        const double d = dlen(dsub(p, AT(was, point)));
        if (d < near) { near = d; *at = p; is = true; }
    }
    return is;
}
/// What is nearest to a place, no further than `far`: in words, or NULL.
static const char *lies_by(Mem *m, const Tied *t, D3 p, double far) {
    double near = far, d;
    D3 on, way;
    const char *is = NULL;
    for (size_t i = 0; i < t->room.rest.n; i++) if (cloth_wall_look(t->room.rest.p[i], p, (float)far, &d, &on, &way) && fabs(d) < near) { near = fabs(d); is = t->names[i]; }
    for (size_t i = 0; i < t->posts.n; i++) {
        const DrapePost *o = &AT(t->posts, i);
        if (cloth_wall_look(o->wall, p, (float)far, &d, &on, &way) && fabs(d) < near) { near = fabs(d); is = drape_post_said(m, o, t->bodies[o->body].name); }
    }
    return is;
}
/// Two pins that are held further apart than there is cloth between them, one of them the nearest to that point of the level: in words, or NULL.
static const char *held_apart(Mem *m, const DrapeCloth *c, const Tied *t, const Level *l, const DrapeSet *set, uint32_t point) {
    Level as = *l;
    const D3s to_ = t->to;
    const ClothSewn b = body_of(m, c, &as, set);
    const size_t n = l->few.from.n;
    Ids from = {0}, to = {0};
    Reals long_ = {0}, far = {0};
    ZEROED(m, from, n + 1);
    SIZED(m, to, b.ties.n * 2);
    SIZED(m, long_, b.ties.n * 2);
    for (size_t i = 0; i < b.ties.n; i++) for (int k = 0; k < 2; k++) AT(from, AT(b.ties, i).v[k] + 1)++;
    for (size_t i = 0; i < n; i++) AT(from, i + 1) += AT(from, i);
    Ids next = COPY_OF(m, from);
    for (size_t i = 0; i < b.ties.n; i++) for (int k = 0; k < 2; k++) { const uint32_t q = AT(next, AT(b.ties, i).v[k])++; AT(to, q) = AT(b.ties, i).v[1 - k]; AT(long_, q) = AT(b.ties, i).rest; }
    // From a point along the cloth to every other: rounds over all of it, which is small.
    uint32_t start = point;
    for (int turn = 0; turn < 2; turn++) {
        SIZED(m, far, n);
        FILL(far, MOST);
        AT(far, start) = 0.;
        for (bool less = true; less;) {
            less = false;
            for (size_t i = 0; i < n; i++) if (AT(far, i) < MOST) for (uint32_t k = AT(from, i); k < AT(from, i + 1); k++)
                if (AT(far, i) + AT(long_, k) < AT(far, AT(to, k)) * (1. - 1e-9)) { AT(far, AT(to, k)) = AT(far, i) + AT(long_, k); less = true; }
        }
        uint32_t best = NOT_ONE;
        double worst = turn ? 1.1 : MOST;
        for (size_t i = 0; i < n; i++) {
            if (!AT(b.held, i) || i == start || !(AT(far, i) < MOST)) continue;
            const double by = turn ? dlen(dsub(AT(to_, AT(l->few.from, i)), AT(to_, AT(l->few.from, start)))) / most(AT(far, i), 1e-6) : AT(far, i);
            if (turn ? by > worst : by < worst) { worst = by; best = (uint32_t)i; }
        }
        if (best == NOT_ONE) return NULL;
        if (turn) return drape_why(m, "it is held at point %u %s and point %u %s, %.0f mm apart, and was cut %.0f mm long between them: more cloth there, or pins nearer to each other", AT(t->own, AT(l->few.from, start)), spot3(m, AT(to_, AT(l->few.from, start))), AT(t->own, AT(l->few.from, best)), spot3(m, AT(to_, AT(l->few.from, best))),
            dlen(dsub(AT(to_, AT(l->few.from, best)), AT(to_, AT(l->few.from, start)))) * 1e3, AT(far, best) * 1e3);
        start = best;
    }
    return NULL;
}
/// A few triangles whose sides `rest` has many times as long as all others are and as they lie: a tube's seam, with one place in the pattern where it has two.
static const char *jumped(Mem *m, const DrapeCloth *c) {
    if (!c->rest.n && !c->cuts.n) return NULL;
    Reals all = {0};
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) PUSH(m, all, drape_cut_side(c, t, k));
    if (all.n > 1) qsort(all.p, all.n, sizeof *all.p, by_real);
    const double usual = AT(all, all.n / 2);
    size_t many = 0;
    double most_ = 0.;
    D3 at = d3(0., 0., 0.);
    for (size_t t = 0; t < c->tris.n; t++) {
        const Tri v = AT(c->tris, t);
        bool is = false;
        for (int k = 0; k < 3; k++) {
            const double cut = drape_cut_side(c, t, k), by = cut / usual;
            if (!(by > 8.) || !(cut > 8. * dlen(dsub(AT(c->at, v.v[(k + 1) % 3]), AT(c->at, v.v[k]))))) continue;
            is = true;
            if (by > most_) { most_ = by; at = AT(c->at, v.v[k]); }
        }
        many += is;
    }
    if (!many || many * 10 > c->tris.n) return NULL;
    return drape_why(m, "rest leaps across %zu triangles, one at %s: their sides are up to %.0f times as long in it as the others'. Where the pattern begins again its points have two places: give rest by corner, (m, 3, 2), as uv is", many, spot3(m, at), most_);
}
#define FIRST 4000.                    // points of the first fall: of half of them its folds are fewer than the stuff would have, and the finer falls after it find no new ones
#define LOOSE 0.25                     // how much of a garment's rub between its threads a free cloth has: with all of it it stands in the air like felt
#define GRIPS 50.
#define CLOSES 1.2                     // seconds a tie takes to close
#define HARD 25.                       // metres a second faster each second: more than that is taken for heavier cloth
/// `first`: it falls all the way; else only its end, for it lies as a coarser one fell.
static Why falls(Mem *m, const DrapeCloth *c, Level *l, const Ground *g, const Tied *tied, bool first, bool last, bool *freed) {
    const DrapeSet *set = g->set;
    ClothSewn b = body_of(m, c, l, set);
    const Reals press = middled(m, &l->few, c->press);
    ClothOn on = g->on;
    // Layers of thick cloth lie further off each other than thin ones, as far as its points can tell them apart.
    on.apart = most(least((set->gap - set->thick / 2.) * 1.3, l->few.apart * (last ? 0.5 : 0.3)), least(set->thick * 1.1, l->few.apart * (last ? 0.55 : 0.3)));
    // Kept off each other as far as elsewhere, folds as near as their pins are would push each other out of the seam.
    if (l->gathered < 1.) on.apart = least(on.apart, l->few.apart * l->gathered * 0.6);
    // What is quite flat would stay so, drawn together and nowhere to go: no cloth lies as even as that.
    if (first && c->hold.n) for (size_t i = 0; i < b.at.n; i++) if (!AT(b.held, i)) {
        uint32_t h = (uint32_t)i;
        for (int k = 0; k < 3; k++) { h = (h ^ h >> 15) * 0x2C1B3C6Du + 0x9E3779B9u; AT(b.at, i).c[k] += ((double)(h >> 8) / 0x1p24 - 0.5) * UNEVEN; }
    }
    // Out of what it lies on before it moves, so that nothing throws it out; and out of itself after that, or its crossings would hold it still.
    (void)drape_cleared(b.at, b.tris, b.held, !last, tied->posts, &tied->room, LIFTED);           // points far apart cannot go round a pole as the last ones will: there a pin gives way
    cloth_out_of(&b, &on, set->gap, on.least);
    *freed = cloth_freed(&b, &on);
    // A pull goes through one more edge at each step, so finer cloth takes more of them a second; what is new in it is small and lies still sooner. What is
    // held near where it lies has no far pull to carry.
    const double rate = within((c->hold.n ? 12. : 24.) / b.step, 1000., first ? 3000. : 12000.);
    // Gathers go on sorting themselves out for longer; and who gives it more time than is usual gives it here too, or it would lie no stiller for it.
    const double time = first ? set->time : least(most(most(3600. / rate, 0.3), l->gathered < 1. ? 0.6 * set->time : set->time > drape_usual().time ? 0.4 * set->time : 0.), set->time);
    const double from = first ? 0. : time;
    ClothLeds led = {0};
    if (first) for (size_t i = 0; i < l->few.from.n; i++) { const uint32_t p = AT(l->few.from, i); if (AT(tied->led, p)) PUSH(m, led, ((ClothLed){(uint32_t)i, AT(tied->to, p)})); }
    D3s post = {0};
    Tris posts = {0};
    for (size_t i = 0; i < tied->posts.n; i++) {
        const DrapePost *p = &AT(tied->posts, i);
        if (p->through) continue;
        for (size_t k = 0; k < p->tris.n; k++) { Tri v = AT(p->tris, k); for (int q = 0; q < 3; q++) v.v[q] += (uint32_t)post.n; PUSH(m, posts, v); }
        APPEND(m, post, p->at);
    }
    // Pushed as hard as a full sack is, light cloth is drawn out further each step than its threads draw it back. Heavier, with as much less gravity, it lies the
    // same in the end and takes longer to get there.
    double hard = 0.;
    for (size_t i = 0; i < press.n; i++) hard = most(hard, fabs(AT(press, i)));
    const double heavy = within(hard / (set->fabric.weight * HARD), 1., 12.);
    for (size_t i = 0; i < b.mass.n; i++) AT(b.mass, i) *= heavy;
    const Laid laid = laid_by(m, c, l, set, &b, on.threads);
    const Reals crease = middled(m, &l->few, c->crease);
    const D3s begun = crease.n ? fewer3(m, c->at, l->few.from) : (D3s){0};
    D3s pull = {0};
    if (set->down.c[2] != -1.) { SIZED(m, pull, b.at.n); FILL(pull, set->down); }
    const ClothBody body = {.n = b.at.n, .at = b.at.p, .n_tris = b.tris.n, .tris = b.tris.p, .n_ties = b.ties.n, .ties = b.ties.p, .n_bends = b.bends.n, .bends = b.bends.p, .mass = b.mass.p, .held = b.held.p,
        .n_seams = b.seams.n, .seams = b.seams.p, .n_press = press.n, .press = press.p, .n_hold = laid.hold.n, .hold = laid.hold.p, .home = laid.home.p, .patches = laid.patches, .of = laid.of.p, .keep = laid.keep.p, .n_set = crease.n, .set = crease.p, .laid = begun.p, .step = b.step,
        .n_pull = pull.n, .pull = pull.p, .n_post = post.n, .post = post.p, .n_post_tris = posts.n, .post_tris = posts.p};
    ClothBody all_ = body;
    all_.n_led = led.n;
    all_.led = led.p;
    const Bounds bound = bounds_of(m, c, &l->few);
    // A tie is stronger than the cloth that hangs from it: what is in one is as heavy as all that, or its threads would draw it out again.
    for (size_t i = 0; i < bound.n; i++) AT(b.mass, AT(bound, i).p) *= GRIPS;
    all_.n_bound = bound.n;
    all_.bound = bound.p;
    const ClothRules r = {.of = (void *)(uintptr_t)g, .look = wall_look, .go_on = wall_on, .mark = wall_mark, .walls = on.walls.n, .floor = on.floor, .gap = set->gap, .least = on.least, .apart = on.apart, .friction = set->friction, .grip = set->grip, .firm = tied->firm,
        .gravity = 9.81 * set->gravity / heavy, .air = set->fabric.air, .time = from + time + (led.n ? tied->seconds : 0.), .from = from, .led = led.n ? tied->seconds : 0., .bound = first && bound.n ? CLOSES : 0., .rate = rate, .easy = first || !last ? 2.5 : 1., .threads = on.threads, .floored = on.floored, .rub = c->hold.n ? 1. : LOOSE,
        .torn = 4. / l->gathered};          // what is let in beside the pins has to be drawn out as far as it was cut first
    if (first) grown(m, &b, &body, &r, l->gathered < 1.);
    const D3s began = led.n ? COPY_OF(m, b.at) : (D3s){0};
    l->fell = cloth_fall(&all_, &r);
    // Pulled straight to its place along the cloth, a corner bunches that up before it until its own folds stop it. So the cloth is laid in a bow with all of it there
    // already, on the side its place is on, then on the other, then hanging down, and falls from that. The first that comes there is taken, or what came nearest.
    if (led.n && (l->fell.own || l->fell.what == TORN) && l->fell.away > 0.003) {
        D3s best = COPY_OF(m, b.at);
        for (int k = 0; k < 3 && (l->fell.what != FELL || l->fell.away > 0.003) && l->fell.what != STOPPED; k++) {
            if (!bowed(m, g, &b, began, led, post, posts, set->down, k)) continue;
            cloth_out_of(&b, &on, set->gap, on.least);
            if (!cloth_freed(&b, &on)) continue;
            grown(m, &b, &body, &r, true);
            const ClothFell now = cloth_fall(&all_, &r);
            if (now.what == STOPPED || (now.what == FELL && (l->fell.what != FELL || now.away < l->fell.away))) { l->fell = now; copy(best.p, b.at.p, best.n * sizeof *best.p); }
        }
        copy(b.at.p, best.p, best.n * sizeof *best.p);
    }
    const ClothFell f = l->fell;
    if (f.what == STOPPED) return "nobody waits for this cloth any longer";
    if (f.what == NOT_CLOTH) return "this is no cloth: a number in it is none";
    if (f.what == TORN) {
        // Only what is so is said: each cause is looked for, and where none is found none is named.
        D3 at;
        const uint32_t p = AT(l->few.from, f.point), q = led.n && f.away > 0.02 ? AT(l->few.from, f.late) : NOT_ONE;
        const bool own_ = p < tied->own.n;                // one that was put in between has no number
        const char *is = through_itself(m, tied->laid, l, on.threads, f.point, &at) ? drape_why(m, "two layers of it go through each other at %s as you laid it, and each is kept off the other. Lay one %.0f mm over the other there; another grid only cuts them elsewhere", spot3(m, at), ceil(set->gap * 1300.)) : NULL;
        if (!is) is = held_apart(m, c, tied, l, set, f.point);
        if (!is) is = jumped(m, c);
        if (!is && q != NOT_ONE) { const char *by = lies_by(m, tied, AT(b.at, f.late), 0.05); is = drape_why(m, "point %u is pinned at %s and comes no nearer than %.0f mm to that%s%s: pin it on this side, or lay the cloth round it", AT(tied->own, q), spot3(m, AT(tied->to, q)), f.away * 1e3, by ? ", kept off by " : "", by ? by : ""); }
        const char *by = lies_by(m, tied, f.where, set->gap * 3. + l->few.apart);
        return drape_why(m, "the cloth was torn after %.2f s: drawn out %.1f times its length at %s%s%s%s%s: %s", f.t, f.by, own_ ? drape_why(m, "point %u ", AT(tied->own, p)) : "", spot3(m, f.where), AT(b.held, f.point) ? ", which is pinned" : "", by ? ", against " : "", by ? by : "", is ? is
            : hard > 0. ? "how it is pinned and cut does not explain it: less press, or lay it nearer to how it is to come out" : "how it is pinned and cut does not explain it: lay it smoother there, nearer to how it is to come out");
    }
    if (f.what == BURST) return drape_why(m, "the cloth flew apart after %.2f s: less press, or begin it further from what it lies on", f.t);
    l->now = b.at;
    l->ties = b.ties;
    l->by.n = 0;
    ZEROED(m, l->tight, b.at.n);
    for (size_t i = 0; i < b.ties.n; i++) {
        const Tie *t = &AT(b.ties, i);
        const double by = dlen(dsub(AT(b.at, t->v[0]), AT(b.at, t->v[1]))) / (i < l->cut.n ? most(t->rest, AT(l->cut, i)) : t->rest) - 1.;
        PUSH(m, l->by, AT(b.held, t->v[0]) && AT(b.held, t->v[1]) ? 0. : by);
        if (AT(b.held, t->v[0]) && AT(b.held, t->v[1])) continue;
        for (int k = 0; k < 2; k++) AT(l->tight, t->v[k]) = most(AT(l->tight, t->v[k]), by);
    }
    return NULL;
}

static DrapeFew all_of(Mem *m, const DrapeCloth *c, double apart) {
    DrapeFew f = {.apart = apart, .tris = c->tris};
    for (size_t i = 0; i < c->at.n; i++) { PUSH(m, f.from, (uint32_t)i); PUSH(m, f.label, (uint32_t)i); }
    return f;
}
/// What it would have come down on first, and lies on no longer: it slid off, or fell past all there is.
static void slid(Mem *m, const DrapeCloth *c, D3s now, Ids own, const DrapeSet *set, const Mesh *on, const char *const *names, size_t many, double wide_, double side, unsigned threads, DrapeFaults *to) {
    enum { LOOKS = 4000 };
    if (!many || !(set->gravity > 0.)) return;
    V3s from = {0}, down = {0}, end = {0}, places = {0};
    Ids who = {0};
    size_t pins = 0;
    double low = MOST;
    const size_t each = now.n / LOOKS + 1;
    for (size_t i = 0; i < now.n; i++) { pins += AT(c->pin, i) != 0; low = least(low, AT(now, i).c[2]); }
    for (size_t i = 0; i < now.n; i += each) if (!AT(c->pin, i)) { PUSH(m, from, narrow(AT(c->at, i))); PUSH(m, down, narrow(set->down)); PUSH(m, end, narrow(AT(now, i))); PUSH(m, who, (uint32_t)i); }
    if (!from.n) return;
    const DrapeHit *h = drape_rays(m, on, many, from, down, (float)(wide_ * 4.), threads);
    typedef struct { V3 at; float far; uint32_t body, point; } Under;
    LIST(Under, Unders);
    Unders under = {0};
    for (size_t i = 0; i < from.n; i++) if (h[i].body != UINT32_MAX) PUSH(m, under, ((Under){h[i].at, h[i].far, h[i].body, AT(who, i)}));
    // A thin rail goes between its points: up from the rail as well.
    V3s begins = {0}, up = {0}, tops = {0};
    Ids of = {0};
    for (size_t i = 0; i < c->at.n; i++) PUSH(m, begins, narrow(AT(c->at, i)));
    const Mesh as = mesh_of_tris(m, begins, c->tris);
    for (size_t b = 0; b < many; b++) for (size_t i = 0; i < on[b].at.n; i += on[b].at.n / LOOKS + 1) { PUSH(m, tops, AT(on[b].at, i)); PUSH(m, up, narrow(dmul(set->down, -1.))); PUSH(m, of, (uint32_t)b); }
    const DrapeHit *over = drape_rays(m, &as, 1, tops, up, (float)(wide_ * 4.), threads);
    size_t rail = 0;
    for (size_t i = 0; i < tops.n; i++) if (over[i].body != UINT32_MAX) { rail++; PUSH(m, under, ((Under){AT(tops, i), over[i].far, AT(of, i), AT(c->tris, over[i].face).v[0]})); }
    double first = MOST;
    for (size_t i = 0; i < under.n; i++) if (!set->floored || (double)AT(under, i).at.c[2] > set->floor + set->gap) first = least(first, (double)AT(under, i).far);
    size_t at = SIZE_MAX, met = 0;
    for (size_t i = 0; i < under.n; i++) if ((double)AT(under, i).far <= first + wide_ * 0.02) { met += i < under.n - rail; PUSH(m, places, AT(under, i).at); if (at == SIZE_MAX || AT(under, i).far < AT(under, at).far) at = i; }
    // What hangs by its pins beside a sill was never laid on it.
    const bool laid = places.n >= 3 && (!pins || (met * 33 > from.n && first < wide_ * 0.05));
    if (places.n && !laid) return;
    const float touch = (float)(set->gap * 4.);
    const DrapeHit *lies = drape_rays(m, on, many, end, (V3s){0}, touch, threads);
    size_t held = SIZE_MAX;
    for (size_t i = 0; i < end.n && held == SIZE_MAX; i++) if (lies[i].body != UINT32_MAX) held = i;
    const bool floored = set->floored && low < set->floor + set->gap * 4.;
    const char *now_ = held != SIZE_MAX ? drape_why(m, "lies against %s", names[lies[held].body]) : floored ? "fell to the floor" : pins ? "hangs free from its pins" : "falls on, with nothing under it";
    if (!laid) {
        if (held == SIZE_MAX && !floored && !pins) FAULT(m, *to, AT(own, AT(who, 0)), AT(now, AT(who, 0)), 2., "it fell past all it was to lie on, and falls on: begin it over that, or give floor=");
        return;
    }
    V3s sheet = {0};
    for (size_t i = 0; i < now.n; i++) PUSH(m, sheet, narrow(AT(now, i)));
    const Mesh cloth = mesh_of_tris(m, sheet, c->tris);
    const DrapeHit *still = drape_rays(m, &cloth, 1, places, (V3s){0}, (float)(set->gap * 4. + side), threads);
    for (size_t i = 0; i < places.n; i++) if (still[i].body != UINT32_MAX) return;
    FAULT(m, *to, AT(own, AT(under, at).point), wide(AT(under, at).at), 2., "it slid off %s, where it lay at %s, and %s: pin two points of it there, or lay as much of it to each side", names[AT(under, at).body], spot3(m, wide(AT(under, at).at)), now_);
}
/// A pole it was laid over, along a good part of it, and that has none of it over it now.
static bool slid_post(Mem *m, const DrapeCloth *c, D3s now, Ids own, const DrapeSet *set, const Tied *t, double wide_, unsigned threads, DrapeFaults *to) {
    if (!t->posts.n || !(set->gravity > 0.)) return false;
    V3s from = {0}, up = {0}, at[2] = {{0}, {0}};
    Ids of = {0};
    for (size_t i = 0; i < t->posts.n; i++) { const DrapePost *p = &AT(t->posts, i); for (size_t k = 0; k < p->at.n; k += p->at.n / 500 + 1) { PUSH(m, from, narrow(AT(p->at, k))); PUSH(m, up, narrow(dmul(set->down, -1.))); PUSH(m, of, (uint32_t)i); } }
    for (size_t i = 0; i < now.n; i++) { PUSH(m, at[0], narrow(AT(c->at, i))); PUSH(m, at[1], narrow(AT(now, i))); }
    const Mesh is[2] = {mesh_of_tris(m, at[0], c->tris), mesh_of_tris(m, at[1], c->tris)};
    const DrapeHit *laid = drape_rays(m, &is[0], 1, from, up, (float)(wide_ * 0.06), threads), *lies = drape_rays(m, &is[1], 1, from, up, (float)(wide_ * 0.1), threads);
    size_t worst = SIZE_MAX, many = 0;
    for (size_t i = 0, k = 0; i < t->posts.n; i++) {
        size_t all = 0, over = 0, still = 0;
        for (; k < of.n && AT(of, k) == i; k++) { all++; over += laid[k].body != UINT32_MAX; still += lies[k].body != UINT32_MAX; }
        if (over * 5 < all * 2 || still || !over) continue;
        if (worst == SIZE_MAX || AT(t->posts, i).long_ > AT(t->posts, worst).long_) { worst = i; many = over; }
    }
    if (worst == SIZE_MAX || !many) return false;
    const DrapePost *p = &AT(t->posts, worst);
    size_t near_ = 0;
    double best = MOST;
    for (size_t i = 0; i < now.n; i++) { const double d = dlen(dsub(AT(c->at, i), p->mid)); if (d < best) { best = d; near_ = i; } }
    FAULT(m, *to, AT(own, near_), AT(now, near_), 2., "it slid off %s, which it was laid over, and point %u went %.0f mm: tie it there, pin= two points or more beside %s, or lay as much of it to each side", drape_post_said(m, p, t->bodies[p->body].name),
        AT(own, near_), dlen(dsub(AT(now, near_), AT(c->at, near_))) * 1e3, spot3(m, p->mid));
    return true;
}
/// Layers that lie nearer to each other than `self` keeps them are moved apart, what is held staying where it is.
static void room_made(Mem *m, Apart *self, ClothSewn *b, int turns) {
    Reals w = {0};
    D3s was = COPY_OF(m, b->at);
    for (size_t i = 0; i < b->at.n; i++) PUSH(m, w, AT(b->held, i) ? 0. : 1. / AT(b->mass, i));
    for (int k = 0; k < turns; k++) {
        copy(was.p, b->at.p, was.n * sizeof *was.p);
        if (!apart_start(self, was)) return;
        apart_push(self, was, b->at, w, 0.);
        apart_stop(self, was, b->at);
    }
}
/// What is said of how it was laid, and only where what came of it is wrong: near one of the faults of the end.
static void laid_told(Mem *m, DrapeFaults laid, size_t ends, double near, DrapeFaults *to) {
    const size_t all = to->n;
    for (size_t i = 0; i < laid.n; i++) for (size_t k = ends; k < all; k++) if (dlen(dsub(AT(*to, k).at, AT(laid, i).at)) < near) { PUSH(m, *to, AT(laid, i)); break; }
}
/// Of the points that threads drawn out by more than `much` join, the places of those that hang together with more than `least_` others: one thread is a stitch nobody sees, a patch is seen.
static V3s patches_of(Mem *m, const Level *l, double much, size_t least_, Ids *of, Ids *whose) {
    Ids up = {0}, many = {0};
    V3s at = {0};
    SIZED(m, up, l->tight.n);
    ZEROED(m, many, l->tight.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t i = 0; i < l->by.n; i++) { const uint32_t a = AT(l->ties, i).v[0], b = AT(l->ties, i).v[1]; if (AT(l->by, i) > much * (l->beside.n && (AT(l->beside, a) || AT(l->beside, b)) ? 3. : 1.)) AT(up, root_of(up, a)) = root_of(up, b); }
    for (size_t i = 0; i < up.n; i++) AT(many, root_of(up, (uint32_t)i))++;
    for (size_t i = 0; i < up.n; i++) if (AT(many, root_of(up, (uint32_t)i)) > least_) { PUSH(m, at, narrow(AT(l->now, i))); PUSH(m, *of, (uint32_t)i); PUSH(m, *whose, root_of(up, (uint32_t)i)); }
    return at;
}
static int by_fault(const void *a, const void *b) {
    const DrapeFault *x = a, *y = b;
    if (x->size != y->size) return x->size > y->size ? -1 : 1;
    return strcmp(x->what, y->what);
}
Why drape_settle(Mem *mem, const DrapeCloth *given, const DrapeBody *bodies, size_t many, const DrapeSet *asked_, unsigned threads, DrapeEnd *out) {
    // What falls is the middle of a thick cloth: its inner side is to be as far off as was asked.
    DrapeSet mid_ = *asked_;
    mid_.gap += mid_.thick / 2.;
    const DrapeSet *set = &mid_;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    DrapeFaults faults = {0}, laid = {0};       // `laid`: what was wrong with it as it was laid, which is nobody's business when it fell well
    *out = (DrapeEnd){0};
    Why why = asked_wrong(m, given, many, asked_);
    if (why) goto done;
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t i = 0; i < given->at.n; i++) { lo = dleast(lo, AT(given->at, i)); hi = dmost(hi, AT(given->at, i)); }
    const double wide_ = dlen(dsub(hi, lo));
    if (!(wide_ > 1e-6)) { why = "all of the cloth lies in one place"; goto done; }
    if (wide_ > 40.) { why = drape_why(m, "the cloth is %.0f m across: centimetres taken for metres? Say scale=0.01 (or 0.001 for millimetres)", wide_); goto done; }
    if (wide_ < 0.004) { why = drape_why(m, "the cloth is %.2f mm across: say scale=, how many metres one of its units is", wide_ * 1e3); goto done; }

    Joined j = joined(m, given, wide_);
    DrapeCloth *c = &j.c;
    if (!c->tris.n) { why = "each triangle of the cloth has two corners in one place"; goto done; }
    double bent = 0.;
    uint32_t bend = NOT_ONE;            // of a tube that got one slack: where it is bent the most
    if (c->slack[0].n && !c->slack[1].n && !c->way.n && !c->rest.n && !c->cuts.n && !c->seams.n && !c->bands.n) {
        DrapeCloth as = *c;
        as.slack[0] = COPY_OF(m, c->slack[0]);
        double more = 0., held = 0.;
        for (size_t i = 0; i < c->at.n; i++) { more += AT(c->slack[0], i) / (double)c->at.n; held += c->hold.n ? AT(c->hold, i) / (double)c->at.n : 0.; }
        if (!(more > 0.07 && held < 0.5 && drape_tube(m, &as, &bent, &bend) && bent > BENT)) bend = NOT_ONE;
    }
    // A tube, a sleeve, was cut straight. Nothing but what it rubs on keeps its cloth from running down in one bag, so it is held a little where it lies.
    if (c->slack[1].n && !c->way.n) {
        if (c->rest.n || c->cuts.n || !drape_tube(m, c, &bent, &bend)) { why = "slack has two numbers, along it and round it, and this cloth is no tube that is open at two ends, nor a pair of trousers, without rest=: one sleeve at a time, or say which way is along it, way= an array (n, 3)"; goto done; }
        if (!c->hold.n) { SIZED(m, c->hold, c->at.n); FILL(c->hold, TUBE_HOLD); }
    }
    bool filled = false, pressed = false;
    for (size_t i = 0; i < c->packed.n; i++) filled |= AT(c->packed, i) >= 0.;
    for (size_t i = 0; i < c->press.n; i++) pressed |= AT(c->press, i) != 0.;
    const bool shut = looked_over(m, "the cloth", c->at, c->tris, j.own, filled || pressed, &faults);
    if (shut && (filled || pressed) && cloth_volume(c->at, c->tris) < 0.) {
        turned_over(c->tris);
        FAULT(m, faults, 0, AT(c->at, 0), 0.5, "the cloth is closed and its faces look inward: press and packed took its other side for the outside");
    }
    double push = 0.;
    for (size_t i = 0; i < c->press.n; i++) push += AT(c->press, i);
    if (!shut && (filled || push > 0.) && looks_in(m, c->at, c->tris)) FAULT(m, faults, 0, AT(c->at, 0), 0.9, "the faces of this tube look into it, so %s it flat: turn them, f[:, ::-1]", push > 0. ? "press pushes" : "packed holds");
    bool even;
    // Folds are as fine as the cloth is thin, and lie as they will, not as the maker's triangles do: so they are looked for on points of their own, no further
    // apart than a crest is round or than a little less than his are.
    double fold = 0.;
    DrapeCloth asked = *c;
    if (c->hold.n) {
        // Its lists grow and so move: what was asked keeps its own.
        Reals *const BY[] = {&asked.slack[0], &asked.slack[1], &asked.stiff, &asked.weight, &asked.press, &asked.packed, &asked.hold, &asked.crease};
        for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) *BY[i] = COPY_OF(m, *BY[i]);
        asked.at = COPY_OF(m, c->at); asked.rest = COPY_OF(m, c->rest); asked.way = COPY_OF(m, c->way); asked.along = COPY_OF(m, c->along);
        asked.tris = COPY_OF(m, c->tris); asked.seams = COPY_OF(m, c->seams); asked.pin = COPY_OF(m, c->pin);
        const double area = measured(c);
        fold = most(most(FOLD_STEP * fold_size(c, set), sided(m, c, &even) * 0.7), sqrt(1.15 * area / (double)set->points));
        while (c->at.n < 400000 && sided(m, c, &even) > fold * 0.7) {
            const Edges mid = drape_halved(m, c);
            for (size_t i = 0; i < mid.n; i++) PUSH(m, j.own, AT(j.own, AT(mid, i).v[0]));
        }
    }
    const IdRows lines = lines_of(m, c);
    const double side = sided(m, c, &even);

    const char *leap = jumped(m, c), *apart_ = NULL;
    if (leap) FAULT(m, faults, 0, AT(c->at, 0), 100., "%s", leap);

    // ---- what it lies on
    Ground g = {.set = set, .on = {.floored = set->floored, .floor = set->floor, .gap = set->gap, .least = set->gap * 0.4, .threads = threads}};
    LIST(const char *, Names);
    Names names = {0}, near_of = {0};
    LIST(Mesh, Nears);
    Nears nears = {0};
    Holes holes = {0};
    Ids one_tie = {0};
    Tied tied = {.to = COPY_OF(m, c->at), .laid = COPY_OF(m, c->at), .own = j.own, .bodies = bodies};
    ZEROED(m, tied.led, c->at.n);
    for (size_t i = 0; i < many; i++) {
        Mesh body = mesh_triangulate(m, &bodies[i].mesh);
        if (!body.corners.n) { why = drape_why(m, "%s has no triangle to lie on", bodies[i].name); goto done; }
        if (body.at.n > DRAPE_MOST) { why = drape_why(m, "%s has %zu points: %d at the most", bodies[i].name, body.at.n, DRAPE_MOST); goto done; }
        Box3 box;
        (void)mesh_box(&body, &box);
        const double far = dlen(dsub(wide(box.hi), wide(box.lo)));
        double off = 0.;
        for (int k = 0; k < 3; k++) { const double d = most(most((double)box.lo.c[k] - hi.c[k], lo.c[k] - (double)box.hi.c[k]), 0.); off += d * d; }
        if ((far > wide_ * 40. || far < wide_ / 40.) && sqrt(off) > wide_) {
            FAULT(m, faults, 0, wide(box.lo), 0.9, "%s is %.3g m across and %.3g m away, the cloth %.3g m: other units, or another place?", bodies[i].name, far, sqrt(off), wide_);
        }
        Mesh near = in_reach(m, &body, lo, hi);
        if (!near.corners.n) continue;
        PUSH(m, nears, near);
        PUSH(m, near_of, bodies[i].name);
        // Held cloth is a garment: what it lies on is a body it goes round.
        if (!c->hold.n) {
            Mesh left;
            drape_posts(m, &body, i, lo, hi, threads, &tied.posts, &left);
            if (left.corners.n < body.corners.n) { body = left; near = in_reach(m, &body, lo, hi); if (!near.corners.n) continue; }
        }
        const bool closed = cloth_shut(m, &body, threads);
        holes_of(m, &body, bodies[i].name, far, &holes);
        if (closed) {
            D3s at = {0};
            Tris tris = {0};
            for (size_t k = 0; k < body.at.n; k++) PUSH(m, at, wide(AT(body.at, k)));
            const Ids one = drape_one(m, at, far * 1e-6);
            for (size_t k = 0; k + 2 < body.corners.n; k += 3) PUSH(m, tris, (Tri){{AT(one, AT(body.corners, k)), AT(one, AT(body.corners, k + 1)), AT(one, AT(body.corners, k + 2))}});
            // Its faces look inward: cloth lies on its other side, and no more is to be said, for it lies well so. Ground that is open all round has no inside, whatever number comes out.
            const Held h = held_in(m, at, tris);
            if (h.full < 0. && h.open < h.all * 0.2) { mesh_flip(m, &body); near = in_reach(m, &body, lo, hi); }
        }
        PUSH(m, g.list, near.corners.n < body.corners.n ? cloth_wall_part(m, &near, &body, threads) : cloth_wall(m, &body, threads));
        PUSH(m, names, bodies[i].name);
    }

    if (filled) { Mesh form; if (packed_in(m, c, lines, side, threads, &form)) { PUSH(m, g.list, cloth_wall(m, &form, threads)); PUSH(m, names, "what it is filled with"); } }
    drape_posts_met(tied.posts, set->gap * 3.);
    tied.room = (DrapeRoom){.laid = true, .rest = {g.list.p, g.list.n}, .floored = set->floored, .floor = set->floor, .gap = set->gap, .threads = threads};
    tied.names = names.p;
    const size_t solid_ = tied.firm = g.list.n;
    {
        // The list goes on with them, and those before keep theirs.
        WallList rest = COPY_OF(m, g.list);
        tied.room.rest = (ClothWalls){rest.p, rest.n};
        ClothWall *of[4];
        size_t n = 0;
        drape_post_walls(m, tied.posts, threads, of, &n);
        for (size_t i = 0; i < n; i++) PUSH(m, g.list, of[i]);
    }
    g.on.walls = (ClothWalls){g.list.p, g.list.n};

    // ---- laid in folds
    double fold_wide = 0.;
    if (set->folds > 0.) {
        DrapeFolds l;
        if ((why = drape_folded(m, c, set->folds, 0., &l))) goto done;
        // With something beside it all of a fold goes to the other side: half of it would begin inside.
        double to[2] = {0., 0.};
        for (int k = 0; k < 2 && g.list.n; k++) {
            Starts s = {.g = &g};
            for (size_t i = 0; i < c->at.n; i += c->at.n / 2000 + 1) PUSH(m, s.at, k ? dsub(AT(l.at, i), AT(l.out, i)) : dadd(AT(l.at, i), AT(l.out, i)));
            SIZED(m, s.deep, s.at.n);
            ZEROED(m, s.of, s.at.n);
            share(s.at.n, 256, threads, starts, &s);
            for (size_t i = 0; i < s.at.n; i++) to[k] += least(AT(s.deep, i), 0.3);
        }
        const double by = to[0] > to[1] ? 1. : to[0] < to[1] ? -1. : 0.;
        if (by != 0. && (why = drape_folded(m, c, set->folds, by, &l))) goto done;
        for (size_t i = 0; i < c->at.n; i++) AT(c->at, i) = AT(l.at, i);
        for (size_t i = 0; i < asked.at.n; i++) AT(asked.at, i) = AT(c->at, i);
        if (!c->crease.n) {
            SIZED(m, c->crease, c->at.n);
            FILL(c->crease, 1.);
            asked.crease = COPY_OF(m, c->crease);
            asked.crease.n = asked.at.n;
        }
        fold_wide = l.wide;
        const double each = fold_wide / side;
        if (each < 3.) { why = drape_why(m, "folds=%g makes each of %.0f mm of cloth, and its points are %.0f mm apart: 8 of them a fold hold it, so fewer folds, or finer=%.0f", set->folds, fold_wide * 1e3, side * 1e3, within(ceil(log2(8. / each) - 0.2), 1., 3.)); goto done; }
        if (each < 6.) FAULT(m, faults, 0, AT(c->at, 0), 0.15, "each of its folds is %.0f mm of cloth and its points are %.0f mm apart, so they come out with corners: finer=1, or fewer folds", fold_wide * 1e3, side * 1e3);
    }

    // ---- what is pulled to a place begins where it lies
    #define HAULED() do { double far = 0.; for (size_t i = 0; i < c->hauls.n; i++) { const DrapeHaul h = AT(c->hauls, i); AT(tied.to, h.p) = h.to; AT(tied.led, h.p) = 1; AT(c->pin, h.p) = AT(asked.pin, h.p) = 2; far = most(far, dlen(dsub(h.to, AT(c->at, h.p)))); } if (c->hauls.n) tied.seconds = most(tied.seconds, within(far / LED_BY, 0.2, LED_MOST)); } while (0)
    if (c->hold.n) HAULED();
    // ---- pins led to where they are to be, and all of it on one side of each pole
    if (!c->hold.n) {
        const SideList sides_ = cloth_sides_of(m, c->tris);
        const Ids one = pinned_as(m, c, &sides_);
        one_tie = one;
        led_from(m, c, &tied, one);
        HAULED();
        size_t tied_in = 0, at_post = 0;
        bool within_ = false;
        uint32_t deep = 0;
        double went = 0.;
        tied.laid = COPY_OF(m, asked.at);
        for (size_t i = tied.laid.n; i < c->at.n; i++) PUSH(m, tied.laid, AT(c->at, i));
        const D3s laid_ = COPY_OF(m, c->at);
        const DrapeCleared o = drape_cleared(c->at, c->tris, c->pin, true, tied.posts, &tied.room, LIFTED);
        tied.room.laid = false;
        if (o.stuck != SIZE_MAX) {
            const DrapePost *p = &AT(tied.posts, o.stuck);
            FAULT(m, laid, AT(j.own, o.stuck_at), o.stuck_where, 3., "%s went right through the cloth where you laid it, at point %u %s: lay all of the cloth to one side of it there, or cut a hole for it", drape_post_said(m, p, bodies[p->body].name), AT(j.own, o.stuck_at), spot3(m, o.stuck_where));
        }
        if (o.far > 0.02) {
            const DrapePost *p = &AT(tied.posts, o.post);
            FAULT(m, laid, AT(j.own, o.point), AT(laid_, o.point), 0.1 + o.far, "%s goes through the cloth where you laid it: at point %u %s it was laid %.0f mm %s", drape_post_said(m, p, bodies[p->body].name), AT(j.own, o.point), spot3(m, AT(laid_, o.point)), o.far * 1e3, (p->side[0] == 3 || p->side[1] == 3) ? "further in, its edge beside that" : "further out, all of it on one side");
        }
        // The pins of one eyelet go as the one of them that had to go furthest, or it would be drawn apart.
        D3s went_ = {0}, lo_ = {0}, hi_ = {0};
        ZEROED(m, went_, c->at.n);
        SIZED(m, lo_, c->at.n);
        SIZED(m, hi_, c->at.n);
        FILL(lo_, d3(MOST, MOST, MOST));
        FILL(hi_, d3(-MOST, -MOST, -MOST));
        for (size_t i = 0; i < c->at.n; i++) if (AT(c->pin, i)) {
            const uint32_t r = root_of(one, (uint32_t)i);
            const D3 by = dsub(AT(c->at, i), AT(laid_, i));
            AT(lo_, r) = dleast(AT(lo_, r), AT(laid_, i));
            AT(hi_, r) = dmost(AT(hi_, r), AT(laid_, i));
            if (dlen(by) > dlen(AT(went_, r))) AT(went_, r) = by;
        }
        for (size_t i = 0; i < c->at.n; i++) if (AT(c->pin, i)) { const uint32_t r = root_of(one, (uint32_t)i); if (dlen(dsub(AT(hi_, r), AT(lo_, r))) < EYELET) AT(c->at, i) = dadd(AT(laid_, i), AT(went_, r)); }
        for (size_t i = 0; i < c->at.n; i++) if (AT(c->pin, i)) {
            const D3 was = AT(tied.to, i);
            size_t p = 0;
            if (!AT(tied.led, i)) AT(tied.to, i) = AT(c->at, i);
            else (void)drape_tied(tied.posts, set->gap, AT(c->at, i), &AT(tied.to, i), &p);
            const double d = dlen(dsub(AT(tied.to, i), was));
            if (d > 0.) AT(c->pin, i) = 2;
            if (d > 0.02) tied_in++;
            if (d > went) { D3 q = was; went = d; deep = (uint32_t)i; within_ = drape_tied(tied.posts, set->gap, AT(c->at, i), &q, &at_post); }
        }
        // Less than the pole is thick is how one ties a cloth to it.
        if (tied_in && went > AT(tied.posts, within_ ? at_post : o.post).thick) {
            const DrapePost *p = &AT(tied.posts, within_ ? at_post : o.post);
            const char *of = drape_post_said(m, p, bodies[p->body].name), *all_ = tied_in > 1 ? drape_why(m, ", and %zu more with it", tied_in - 1) : "", *to = spot3(m, AT(tied.to, deep));
            if (within_) FAULT(m, faults, AT(j.own, deep), AT(tied.to, deep), 0.15 + went, "point %u is pinned within %s: it was tied to the side of that, %.0f mm off, at %s%s. Fix: pin it where it is to hang, outside that", AT(j.own, deep), of, went * 1e3, to, all_);
            else FAULT(m, faults, AT(j.own, deep), AT(tied.to, deep), 0.15 + went, "point %u is pinned where the cloth goes round %s, and went %.0f mm with it, to %s%s", AT(j.own, deep), of, went * 1e3, to, all_);
        }
    }

    // ---- does it begin inside
    if (solid_) {
        const ClothWalls all_walls = g.on.walls;
        g.on.walls.n = solid_;
        Starts s = {.g = &g, .at = c->at};
        SIZED(m, s.deep, c->at.n);
        ZEROED(m, s.of, c->at.n);
        share(c->at.n, 256, threads, starts, &s);
        g.on.walls = all_walls;
        size_t in = 0, all = 0;
        uint32_t worst = 0;
        for (size_t i = 0; i < c->at.n; i++) if (!AT(c->pin, i)) { all++; if (AT(s.deep, i) < -0.004) { if (!in++ || AT(s.deep, i) < AT(s.deep, worst)) worst = (uint32_t)i; } }
        if (in) {
            const double deep = -AT(s.deep, worst);
            const char *said = drape_why(m, "%zu of %zu points begin inside %s, the deepest %.1f mm at point %u %s", in, all, AT(names, AT(s.of, worst)), deep * 1e3, AT(j.own, worst), spot3(m, AT(c->at, worst)));
            if (deep > (in * 4 > all ? 0.03 : 0.058) || in * 2 > all) { why = drape_why(m, "%s: cloth begins outside. Move it out by that, or thin the body there", said); goto done; }
            FAULT(m, laid, AT(j.own, worst), AT(c->at, worst), 0.4 + deep * 10., "%s: it was moved out", said);
        }
    }

    // ---- some of its points first, then more
    const double area = measured(c);
    const size_t top = c->at.n < set->points ? c->at.n : set->points;
    const bool whole_ = even && c->at.n <= set->points && !(fold > 0.);
    const double finest = whole_ ? side : fold > 0. ? fold : most(sqrt(0.7 * area / (double)top), even ? side * 0.9 : 0.);
    double short_ = 0.;
    uint32_t late = NOT_ONE;
    bool own_folds = false;                                // what kept that from its place was the cloth itself
    Level last = {0};
    Flags tied_to = COPY_OF(m, c->pin);                    // what is led goes along with the cloth until it is there
    for (size_t i = 0; i < tied_to.n; i++) if (AT(tied.led, i)) AT(tied_to, i) = 0;
    D3s now = c->at;
    size_t steps = 0;
    double apart = most(fold > 0. ? least(PATCH_WIDE / 3. * fold_size(c, set), sqrt(area / 300.)) : sqrt(0.9 * area / FIRST), finest);
    // A fold that was laid is there from the first: points further apart than it is wide would lose it.
    double kept = 0.;
    for (size_t i = 0; i < c->crease.n; i++) kept = most(kept, AT(c->crease, i));
    if (kept > 0.) apart = least(apart, most(finest, fold_wide / 8.));
    bool freed = true;
    for (bool end = false; !end; steps++) {
        end = set->rough || apart <= finest * 1.3;
        if (end && !set->rough) apart = finest;
        Level l = {0};
        const bool all_ = end && !set->rough ? whole_ : whole_ && apart <= side * 1.3;
        if (all_) l.few = all_of(m, c, side);
        else {
            // What is narrow needs them closer, or it would be a string.
            bool good = false;
            double at = apart;
            for (int turn = 0; turn < 4 && !good; turn++, at *= 0.7) good = drape_few(m, c->at, c->tris, lines.p, lines.n, c->seams, c->rest.n || c->cuts.n ? c : NULL, at, &l.few);
            // All of them were chosen, in another order than theirs: then they are the cloth itself.
            if (l.few.from.n == c->at.n) l.few = all_of(m, c, l.few.apart);
            if (!l.few.tris.n) { if (!even) { why = "the cloth is too narrow for its triangles: give it more of them"; goto done; } l.few = all_of(m, c, side); }
        }
        l.now = fewer3(m, now, l.few.from);
        bool f = true;
        if ((why = falls(m, c, &l, &g, &tied, !steps, end && steps, &f))) goto done;
        if (!steps) freed = f;
        // What was led as far as it goes and is not there has a pole between: it is tied on this side of that, for no cloth goes through one.
        for (size_t i = 0; i < l.few.from.n && !steps; i++) {
            const uint32_t p = AT(l.few.from, i);
            const D3 by = AT(tied.led, p) ? dsub(AT(l.now, i), AT(tied.to, p)) : d3(0., 0., 0.);
            if (!(dlen(by) > 0.003)) continue;
            for (size_t q = 0; q < c->at.n; q++) if (AT(tied.led, q) == 1 && root_of(one_tie, (uint32_t)q) == root_of(one_tie, p)) { AT(tied.to, q) = dadd(AT(tied.to, q), by); AT(tied.led, q) = 2; AT(c->pin, q) = 2; }
            if (dlen(by) > short_) { short_ = dlen(by); late = p; own_folds = l.fell.own; }
        }
        now = l.few.from.n == c->at.n ? l.now : drape_moved(m, c->at, c->tris, &l.few, drape_holds(m, c->at, &l.few, threads), l.now, tied_to, threads);
        for (size_t i = 0; i < tied.to.n; i++) if (AT(tied.led, i)) AT(now, i) = AT(tied.to, i);
        last = l;
        apart *= 0.5;
    }

    if (late != NOT_ONE && short_ > 0.01) {
        const D3 is = AT(tied.to, late);
        D3 at = AT(tied.laid, late);
        for (size_t i = 0; i < c->hauls.n; i++) if (AT(c->hauls, i).p == late) at = AT(c->hauls, i).to;
        const char *by = lies_by(m, &tied, is, 0.05);
        // By a pole that is thicker than that, a tie is at the pole all the same.
        double thick = 0.;
        for (size_t i = 0; i < tied.posts.n; i++) { double d; D3 on, way; if (cloth_wall_look(AT(tied.posts, i).wall, is, 0.05f, &d, &on, &way)) thick = most(thick, AT(tied.posts, i).thick); }
        if (short_ > thick)
        FAULT(m, faults, AT(j.own, late), is, 0.15 + short_, "point %u was to be tied at %s, and %s%s%s: it was tied %.0f mm from it, at %s", AT(j.own, late), spot3(m, at), own_folds ? "its own folds lay before it, whichever way it was led: lead it part of the way in a settled() before this one" : "the cloth cannot come there", by && !own_folds ? " past " : "", by && !own_folds ? by : "", short_ * 1e3, spot3(m, is));
    }

    const size_t ends = faults.n;
    // ---- only its own points from here on
    const D3s all_at = c->at;
    c = &asked;
    now.n = c->at.n;

    // ---- seams shut, and all of it clear of what it lies on
    for (size_t i = 0; i < c->seams.n; i++) {
        const Edge e = AT(c->seams, i);
        const bool a = AT(c->pin, e.v[0]), b = AT(c->pin, e.v[1]);
        const D3 mid = a ? AT(now, e.v[0]) : b ? AT(now, e.v[1]) : dmul(dadd(AT(now, e.v[0]), AT(now, e.v[1])), 0.5);
        if (!a) AT(now, e.v[0]) = mid;
        if (!b) AT(now, e.v[1]) = mid;
    }
    bool even_;
    const double own_side = sided(m, c, &even_);
    Level fine = {.few = all_of(m, c, own_side), .now = COPY_OF(m, now)};
    ClothSewn b = body_of(m, c, &fine, set);
    Apart *self = apart_new(m, now.n, c->tris, c->seams, within(set->thick * 1.05, 5e-4, own_side * 0.55), own_side, threads);
    ClothOn clear = g.on;
    clear.apart = least(set->gap, own_side * 0.3);
    (void)drape_cleared(b.at, b.tris, b.held, false, tied.posts, &tied.room, 0.06);
    // Between the points that fell the cloth is only led along, and moved clear of a body it may be moved into its own next layer: neither may put it through itself.
    for (int turn = 0; turn < 3; turn++) {
        const bool cut = apart_through(m, self, b.at).n > 0;
        if (cut) (void)cloth_freed(&b, &clear); else if (turn) break;
        if (cut || set->thick > 0.) room_made(m, self, &b, 30);
        if (!g.list.n && !set->floored) continue;
        const D3s was = COPY_OF(m, b.at);
        cloth_out_of(&b, &g.on, set->gap * 0.8, set->gap * 0.75);
        cloth_gone(b.at, was, self, 40);
    }
    now = b.at;
    for (size_t i = 0; i < c->pin.n; i++) if (AT(c->pin, i)) AT(now, i) = AT(tied.to, i);
    if (g.list.n || set->floored) {
        D3 where;
        out->inside = cloth_inside(&b, now, &g.on, &where, 0., NULL);
        bool holed = false;
        if (holes.n) {
            Starts s = {.g = &g, .at = now};
            SIZED(m, s.deep, now.n);
            ZEROED(m, s.of, now.n);
            share(now.n, 256, threads, starts, &s);
            holed = sunk_in(m, holes, now, &s.deep, set->gap, out->inside > TOO_DEEP * 0.5 ? &where : NULL, j.own, &faults);
        }
        if (!holed && out->inside > most(TOO_DEEP * 0.5, set->gap * 0.4)) {
            uint32_t near = 0;
            for (size_t i = 1; i < now.n; i++) if (dlen(dsub(AT(now, i), where)) < dlen(dsub(AT(now, near), where))) near = (uint32_t)i;
            // Behind a collar, between an arm and a chest, it is nobody's business how deep it lies in them. A floor is no body, and is seen.
            Reals in = {0};
            V3s deep_ = {0};
            ZEROED(m, in, now.n);
            (void)cloth_inside(&b, now, &g.on, &where, out->inside * 0.5, &in);
            for (size_t i = 0; i < in.n && deep_.n < 400; i++) if (AT(in, i) > 0.) PUSH(m, deep_, narrow(AT(now, i)));
            PUSH(m, deep_, narrow(where));
            bool sight = !nears.n || set->floored;
            const Flags is = sight ? (Flags){0} : drape_in_sight(m, nears.p, nears.n, now, c->tris, deep_, true, threads);
            for (size_t i = 0; i < is.n; i++) sight |= AT(is, i);
            if (sight) FAULT(m, faults, AT(j.own, near), where, 0.4 + out->inside * 50., "%.1f mm inside what it lies on, at point %u %s: too little room there, or a sharp edge between its points", out->inside * 1e3, AT(j.own, near), spot3(m, where));
        }
    }

    // ---- what came of it
    Reals drawn = COPY_OF(m, last.tight);
    if (drawn.n > 1) qsort(drawn.p, drawn.n, sizeof *drawn.p, by_real);
    out->stretched = drawn.n ? AT(drawn, drawn.n * 19 / 20) : 0.;
    uint32_t tight = 0;
    // What gives as knitted cloth does is drawn out further before it is wrong.
    const double much = set->fabric.stretch < 1500. ? 0.25 : 0.12;
    size_t far = 0;
    // In the first rows of a gather the threads run every way, and nobody sees that: there it takes more.
    for (size_t i = 0; i < last.tight.n; i++) if (AT(last.tight, i) > AT(last.tight, tight)) tight = (uint32_t)i;
    for (size_t i = 0; i < last.by.n; i++) { const Tie *t = &AT(last.ties, i); far += AT(last.by, i) > much * (last.beside.n && (AT(last.beside, t->v[0]) || AT(last.beside, t->v[1])) ? 4.2 : 1.); }
    // All over it, or in one patch: that only where more than a stitch or two of it is seen, and it is that place which is told.
    const bool over = !leap && last.tight.n && far * 25 > last.by.n;
    double wide_patch = 0.;
    if (!leap && !over && last.tight.n) {
        enum { STITCH = 8 };
        Ids of = {0}, whose = {0}, many_ = {0};
        const V3s patch = patches_of(m, &last, 0.5, STITCH, &of, &whose);
        const Flags is = drape_in_sight(m, nears.p, nears.n, now, c->tris, patch, false, threads);
        uint32_t most_ = 0, first = 1;
        ZEROED(m, many_, last.tight.n);
        for (size_t i = 0; i < is.n; i++) if (AT(is, i) && ++AT(many_, AT(whose, i)) > AT(many_, most_)) most_ = AT(whose, i);
        V3 lo_ = v3(INFINITY, INFINITY, INFINITY), hi_ = mul(lo_, -1.f);
        for (size_t i = 0; i < is.n; i++) {
            if (!AT(is, i) || AT(whose, i) != most_) continue;
            if (first || AT(last.tight, AT(of, i)) > AT(last.tight, tight)) tight = AT(of, i);
            first = 0;
            for (int k = 0; k < 3; k++) { lo_.c[k] = leastf(lo_.c[k], AT(patch, i).c[k]); hi_.c[k] = mostf(hi_.c[k], AT(patch, i).c[k]); }
        }
        if (AT(many_, most_) > STITCH) wide_patch = (double)len(sub(hi_, lo_));
    }
    if (over || wide_patch > 0.) {
        const uint32_t p = AT(last.few.from, tight);
        D3 cross;
        const D3 there = p < now.n ? AT(now, p) : AT(last.now, tight);          // held cloth is solved on more points than it has
        FAULT(m, faults, AT(j.own, p), there, 0.2 + AT(last.tight, tight), "%s, the most %.0f%% at point %u %s: %s",
            over ? drape_why(m, "stretched over %.0f%% at %.0f%% of it", much * 100., 100. * (double)far / (double)last.by.n) : drape_why(m, "stretched over 50%% in a patch %.0f mm wide", wide_patch * 1e3), AT(last.tight, tight) * 100., AT(j.own, p), spot3(m, there),
            through_itself(m, tied.laid, &last, threads, tight, &cross) ? drape_why(m, "two layers of it go through each other at %s as you laid it, and each is kept off the other: lay one %.0f mm over the other there", spot3(m, cross), ceil(set->gap * 1300.)) : (apart_ = held_apart(m, &j.c, &tied, &last, set, tight)) ? apart_ : last.gathered < 1. && AT(last.beside, tight) ? drape_why(m, "it is gathered into as little as %.0f%% of its width there, more than its folds have room for: pin it on a longer line, or cut it less wide", last.gathered * 100.) : "more slack there, or less that holds it");
    }
    // Held all over, or flat and with nothing to move it, it came out as it was laid: there are no folds to be too large.
    double went = 0.;
    for (size_t i = 0; fold > 0. && i < now.n && i < c->at.n; i++) went = most(went, dlen(dsub(AT(now, i), AT(c->at, i))));
    if (went > 1e-3 && own_side * 0.7 > FOLD_STEP * fold_size(c, set) * 2.5) {
        const double want = FOLD_STEP * fold_size(c, set) * 1.5;
        FAULT(m, faults, 0, AT(now, 0), 0.1, "its folds want points %.0f mm apart and they are %.0f mm, so they came out large and soft: finer=%.0f", want * 1e3, own_side * 1e3, within(ceil(log2(own_side / want) - 0.3), 1., 3.));
    }
    if (!set->rough && !(kept > 0.) && last.gathered < 0.75) {
        const double hang = hangs(c, now), near = least(0.05, hang / 4.), folds_ = gather_fold(c, set, hang, near), points_ = last.few.apart;
        // Points further apart than a sixth of a fold were seen to lose a third of the folds there; a tenth holds them.
        if (hang > 0.06 && points_ > folds_ / 6.) {
            const double times = ceil(log2(points_ / (folds_ / 10.)) - 0.2);
            FAULT(m, faults, 0, AT(now, 0), 0.12, "%.0f mm under its gathers this stuff folds every %.0f mm of cloth, and points %.0f mm apart fall in fewer, wider folds: %.0f mm holds them, %s", near * 1e3, folds_ * 1e3, points_ * 1e3, folds_ * 100.,
                points_ > own_side * 1.3 ? drape_why(m, "points=%.0f", ceil(area / (folds_ * folds_ / 100.) / 1e3) * 1e3) : drape_why(m, "finer=%.0f", within(times, 1., 3.)));
        }
    }
    if (!(fold > 0.) && !slid_post(m, c, now, j.own, set, &tied, wide_, threads, &faults)) slid(m, c, now, j.own, set, nears.p, near_of.p, nears.n, wide_, own_side, threads, &faults);
    out->moving = last.fell.speed[1];
    // A corner that flutters changes nothing of how it lies: cloths of which all went 20 mm a second and more were 50 to 350 mm elsewhere in the end, the others 20 and less.
    if (!set->rough && last.fell.speed[0] > 0.02 && out->moving > 0.05)
        FAULT(m, faults, 0, AT(now, 0), 0.2 + out->moving, "it has not come to rest: after %.1f s its points still go %.0f mm a second, the fastest %.0f: time=%g", last.fell.seconds, last.fell.speed[0] * 1e3, out->moving * 1e3, set->time * 2.);
    const Pierceds before = apart_through(m, self, c->at), after = apart_through(m, self, now);
    out->crossings = after.n;
    if (after.n) {
        const DrapeOuts o = drape_crossed(m, nears.p, nears.n, now, c->tris, apart_edges(self), after.p, after.n, threads);
        const uint32_t p = o.n ? AT(o, 0).point : AT(c->tris, AT(after, after.n / 2).tri).v[0];
        const D3 at = o.n ? AT(o, 0).at : AT(now, p);
        double all_ = 0.;
        for (size_t i = 0; i < o.n; i++) all_ += AT(o, i).wide;
        FAULT(m, faults, AT(j.own, p), at, 0.1 + all_, "goes through itself: %zu of its edges pass through its own triangles, %s at point %u %s: %s", after.n, o.n ? drape_why(m, "seen in %zu place%s, the worst %.0f mm long", o.n, o.n > 1 ? "s" : "", AT(o, 0).wide * 1e3) : "hidden between its layers, one", AT(j.own, p), spot3(m, at),
            before.n && !freed ? drape_why(m, "you laid it so, in %zu places, and it did not come free: lay one layer over the other there", before.n) : set->rough ? drape_why(m, "rough let only %zu of its points fall, without it all do", last.few.from.n) : "less slack there, or finer=1");
    }
    // ---- what comes through it
    for (size_t i = 0; i < tied.posts.n && !leap; i++) {
        const DrapePost *p = &AT(tied.posts, i);
        D3 at;
        uint32_t point;
        if (!p->through || !drape_through(now, c->tris, p, threads, &point, &at)) continue;
        FAULT(m, faults, AT(j.own, point), at, 2., "%s goes through the cloth, at point %u %s", drape_post_said(m, p, bodies[p->body].name), AT(j.own, point), spot3(m, at));
        break;
    }
    if (nears.n && !leap) {
        const DrapeOuts o = drape_out_of(m, nears.p, nears.n, now, c->tris, threads);
        if (o.n) {
            const DrapeOut q = AT(o, 0);
            uint32_t by = 0;
            for (size_t i = 1; i < now.n; i++) if (dlen(dsub(AT(now, i), q.at)) < dlen(dsub(AT(now, by), q.at))) by = (uint32_t)i;
            const bool fixed_ = AT(c->pin, by) || (c->hold.n && AT(c->hold, by) > 0.5);
            FAULT(m, faults, AT(j.own, by), q.at, 0.5 + q.high * 50., "%s comes through it in %zu place%s, the worst %.1f mm high and %.0f mm wide at %s, by point %u: %s", AT(near_of, q.body), o.n, o.n > 1 ? "s" : "", q.high * 1e3, q.wide * 1e3, spot3(m, q.at), AT(j.own, by),
                fixed_ ? "it is held or pinned there: lay it further out, or hold it less" : drape_why(m, "gap=%.4f clears it%s", ceil((asked_->gap + q.high * 1.2) * 1e4) / 1e4, own_side > 0.006 ? ", or finer=1" : ""));
        }
    }
    for (size_t k = 0; k < c->bands.n; k++) {
        const DrapeBand *q = &AT(c->bands, k);
        Reals off = {0};
        uint32_t worst = 0;
        double far_ = 0., d;
        for (size_t i = 0; i < now.n; i++) if (in_band(q, AT(c->at, i), last.few.apart * 0.6, &d)) { const D3 o = dsub(AT(now, i), q->at); const double by = dlen(dsub(o, dmul(q->way, ddot(o, q->way)))); PUSH(m, off, by); if (by > far_) { far_ = by; worst = (uint32_t)i; } }
        if (!off.n) { FAULT(m, faults, 0, q->at, 1., "the tie at %s has no cloth in it: none was laid within %.0f mm of its line, %.0f mm along it", spot3(m, q->at), q->reach * 1e3, q->wide * 1e3); continue; }
        qsort(off.p, off.n, sizeof *off.p, by_real);
        const double is = AT(off, off.n * 19 / 20);
        if (is > q->r * 1.3 + 0.004) FAULT(m, faults, AT(j.own, worst), AT(now, worst), 0.1 + is, "the tie at %s is closed to %.0f mm from its line, not %.0f: what is in it has no more room", spot3(m, q->at), is * 1e3, q->r * 1e3);
    }
    laid_told(m, laid, ends, wide_ * 0.1 + 0.05, &faults);
    if (bend != NOT_ONE && !leap) {
        const double folded = drape_smooth(m, now, c->tris, 0.02);
        if (folded < BAG) FAULT(m, faults, AT(j.own, bend), AT(now, bend), 0.3, "it goes round a bend at %s and came out a smooth bag: one slack makes a sleeve, a trouser leg, as much wider as longer, and folds come of length: slack=(0.3, 0.05), along it and round it, with hold=0.2 but at its ends", spot3(m, AT(now, bend)));
    }
    const DrapeHolds holds = last.few.from.n == all_at.n ? (DrapeHolds){0} : drape_holds(m, all_at, &last.few, threads);
    SIZED(mem, out->at, given->at.n);
    SIZED(mem, out->stretch, given->at.n);
    for (size_t i = 0; i < given->at.n; i++) {
        const uint32_t v = AT(j.of, i);
        double s = 0.;
        if (!holds.n) s = AT(last.tight, v); else if (AT(holds, v).v[0] != NOT_ONE) for (int k = 0; k < 3; k++) s += AT(last.tight, AT(holds, v).v[k]) * AT(holds, v).w[k];
        AT(out->at, i) = given->pin.n && AT(given->pin, i) && !(v < c->pin.n && AT(c->pin, v) == 2) ? AT(given->at, i) : AT(now, v);
        AT(out->stretch, i) = (float)s;
    }

    out->solved = last.few.from.n;
    out->seconds = last.fell.seconds;
    if (faults.n > 1) qsort(faults.p, faults.n, sizeof *faults.p, by_fault);
    for (size_t i = 0; i < faults.n; i++) { DrapeFault f = AT(faults, i); f.what = drape_why(mem, "%s", f.what); PUSH(mem, out->faults, f); }
done:
    if (why) APPEND(m, faults, laid);
    if (why && faults.n) { qsort(faults.p, faults.n, sizeof *faults.p, by_fault); why = drape_why(m, "%s. Before that: %s", why, AT(faults, 0).what); }
    if (why) why = drape_why(mem, "%s", why);
    mem_close(&own);
    return why;
}
