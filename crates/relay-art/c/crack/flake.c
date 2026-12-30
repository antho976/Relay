// See torn.h. A coat is split by one crack after another, each across what is left between the earlier ones: so its plates have straight sides, sharp
// corners and cracks that end on cracks, as plaster has. Which plates are gone is said by the line, the holes or a share of the whole.
#include "crack/torn.h"
#include "crack/in.h"
#include "solid/in.h"
#include "base/sort.h"

typedef struct { D2s p; uint64_t id; D2 mid; double r, d; bool gone, loose; } Plate;
LIST(Plate, Plates);
typedef struct { Mem *m; const Torn_ *how; TornFlat f; TornEdge e; double least_d, side; Plates all; } Coat;

static D3 in_room(const TornFlat *f, double u, double v, double w) { return dadd(f->at, dadd(dadd(dmul(f->u, u), dmul(f->v, v)), dmul(f->w, w))); }
static double patchy(const Coat *c, double u, double v) { const double b = c->how->bite; return torn_lumps(c->e.seed + 71, u, v, b * 2.1) + 0.45 * torn_lumps(c->e.seed + 72, u, v, b * 0.8); }
/// Over 0 where it holds, in metres or nearly so.
static double holds(const Coat *c, double u, double v) {
    const double x = c->how->much > 0. ? (patchy(c, u, v) - c->least_d) * c->how->bite * 1.4 : 1e3;
    return least(x, torn_from(&c->e, u, v));
}
static void about(Plate *p) {
    double u = 0., v = 0., area = 0.;
    if (!p->p.p || !p->p.n) { p->mid = (D2){{0., 0.}}; p->r = 0.; return; }
    for (size_t i = 0; i < p->p.n; i++) { const D2 a = p->p.p[i], b = p->p.p[(i + 1) % p->p.n]; const double x = a.c[0] * b.c[1] - b.c[0] * a.c[1]; area += x; u += (a.c[0] + b.c[0]) * x; v += (a.c[1] + b.c[1]) * x; }
    p->mid = area > 1e-12 ? (D2){{u / (3. * area), v / (3. * area)}} : p->p.p[0]; p->r = sqrt(most(area, 0.) / 2.);
}
/// What of a plate lies on one side of a line.
static Plate side_of(Mem *m, const Plate *p, D2 at, D2 way, double sign) {
    Plate o = {.id = stirred(p->id * 2u + (sign > 0.))};
    for (size_t i = 0; i < p->p.n; i++) {
        const D2 a = p->p.p[i], b = p->p.p[(i + 1) % p->p.n]; const double x = ((a.c[0] - at.c[0]) * way.c[0] + (a.c[1] - at.c[1]) * way.c[1]) * sign, y = ((b.c[0] - at.c[0]) * way.c[0] + (b.c[1] - at.c[1]) * way.c[1]) * sign;
        if (x >= 0.) PUSH(m, o.p, a);
        if ((x > 0.) != (y > 0.) && fabs(x - y) > 1e-12) { const double t = within(x / (x - y), 0., 1.); if (t > 1e-6 && t < 1. - 1e-6) PUSH(m, o.p, ((D2){{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t}})); }
    }
    about(&o);
    return o;
}
/// The sharpest corner of a plate, as an angle.
static double bluntness(const Plate *p) {
    double o = TAU_ / 2.;
    if (p->p.n < 3) return 0.;
    for (size_t i = 0; i < p->p.n; i++) {
        const D2 q = p->p.p[i], a = p->p.p[(i + p->p.n - 1) % p->p.n], b = p->p.p[(i + 1) % p->p.n]; const double x = a.c[0] - q.c[0], y = a.c[1] - q.c[1], z = b.c[0] - q.c[0], w = b.c[1] - q.c[1];
        o = least(o, fabs(atan2(x * w - y * z, x * z + y * w)));
    }
    return o;
}
static void split(Coat *c) {
    Mem *m = c->m; Plates todo = {0}; Plate whole_ = {.id = c->e.seed + 5}; const double over = 0.05, lu = c->f.lu, lv = c->f.lv, bite = c->how->bite;
    // Never finer than some thousands in all.
    const double fine = sqrt(lu * lv / 6000.);
    PUSH(m, whole_.p, ((D2){{-over, -over}})); PUSH(m, whole_.p, ((D2){{lu + over, -over}})); PUSH(m, whole_.p, ((D2){{lu + over, lv + over}})); PUSH(m, whole_.p, ((D2){{-over, lv + over}}));
    about(&whole_); PUSH(m, todo, whole_);
    while (todo.n) {
        const Plate p = todo.p[--todo.n]; const double d = holds(c, p.mid.c[0], p.mid.c[1]), x = hash_unit(p.id, 1); double size = bite * (0.14 + 0.36 * x * x);
        // Far from any edge nothing hangs on where it is split.
        if (d > p.r * 3. + bite * 1.2) size = most(size, p.r * 0.9);
        if (fabs(d) < bite * 0.3 && hash_unit(p.id, 2) < 0.3) size *= 0.4;
        if (p.r < most(size, fine) || p.p.n < 3) { if (p.p.n > 2 && p.r > 1e-5) PUSH(m, c->all, p); continue; }
        D2 a = p.p.p[0], b = p.p.p[1]; double far = -1.;
        for (size_t i = 0; i < p.p.n; i++) for (size_t k = i + 1; k < p.p.n; k++) { const double l = hypot(p.p.p[i].c[0] - p.p.p[k].c[0], p.p.p[i].c[1] - p.p.p[k].c[1]); if (l > far) { far = l; a = p.p.p[i]; b = p.p.p[k]; } }
        // Of a few cracks the one that leaves the bluntest corners: plaster has corners, not needles.
        Plate best[2] = {{.id = 0}}; double blunt = -1.;
        for (uint64_t go = 0; go < 6 && blunt < 0.9; go++) {
            const double t = 0.3 + 0.4 * hash_unit(p.id, 3 + go * 20), turn = (hash_unit(p.id, 4 + go * 20) - 0.5) * 1.3, u = (b.c[0] - a.c[0]) / far, v = (b.c[1] - a.c[1]) / far;
            const D2 at = {{p.mid.c[0] + (b.c[0] - a.c[0]) * (t - 0.5) * 0.7, p.mid.c[1] + (b.c[1] - a.c[1]) * (t - 0.5) * 0.7}}, way = {{u * cos(turn) - v * sin(turn), u * sin(turn) + v * cos(turn)}};
            const Plate one = side_of(m, &p, at, way, 1.), two = side_of(m, &p, at, way, -1.); const double is = least(bluntness(&one), bluntness(&two));
            if (is > blunt) { blunt = is; best[0] = one; best[1] = two; }
        }
        PUSH(m, todo, best[0]); PUSH(m, todo, best[1]);
    }
}
/// Is there less than half of what it held on to behind a plate?
static bool hangs(const Coat *c, const Bvh *on, const Plate *p) {
    size_t held = 0, all = 0; const double far = c->f.lw + 0.07;
    for (size_t i = 0; i <= p->p.n * 2; i++) {
        const double t = i ? (i & 1 ? 0.45 : 0.85) : 0.; const D2 q = p->p.p[i ? (i - 1) / 2 : 0]; const double u = p->mid.c[0] + (q.c[0] - p->mid.c[0]) * t, v = p->mid.c[1] + (q.c[1] - p->mid.c[1]) * t; const V3 at = stages_thin(in_room(&c->f, u, v, c->f.lw / 2.));
        bool is = false;
        if (u < 0. || v < 0. || u > c->f.lu || v > c->f.lv) continue;       // plates are cut out of more than the coat
        for (int k = 0; k < 2 && !is; k++) { const double way = k ? 1. : -1.; if (!c->how->faces || way * c->side < 0.) is = bvh_meets(on, at, stages_thin(dmul(c->f.w, way)), (float)far); }
        held += is; all++;
    }
    return (double)held < 0.55 * (double)all;
}
/// Every crack a little bent, the same for the two plates beside it.
static D2 bent(const Coat *c, double u, double v) {
    const uint64_t s = c->e.seed + 90; const double b = least(c->how->bite * 0.03, 0.012), f = least(b * 0.4, 0.0025);
    return (D2){{u + b * torn_lumps(s, u, v, 0.16) + f * torn_lumps(s + 1, u, v, 0.05), v + b * torn_lumps(s + 2, u, v, 0.16) + f * torn_lumps(s + 3, u, v, 0.05)}};
}
static D2s outline(const Coat *c, Mem *m, const Plate *p) {
    D2s o = {0};
    // Amid what is gone nobody sees how it ran.
    if (p->d < -p->r * 2.5 - c->how->bite * 0.1) return p->p;
    for (size_t i = 0; i < p->p.n; i++) {
        const D2 a = p->p.p[i], b = p->p.p[(i + 1) % p->p.n]; const size_t n = place(within(ceil(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]) / most(0.03, p->r * 0.25)), 1., 24.));
        for (size_t k = 0; k < n; k++) { const double t = (double)k / (double)n; PUSH(m, o, bent(c, a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t)); }
    }
    return o;
}
/// A plate as a body, `grow` larger all round, and larger again by up to `slant` where the coat looks out.
static Mesh plate(const Coat *c, Mem *m, const Plate *p, double grow, double slant) {
    const D2s o = outline(c, m, p); V3s at = {0}; Tris tris = {0}; const uint32_t n = (uint32_t)o.n; const double over = c->f.lw * 0.5 + 0.02; D2 mid = {{0., 0.}};
    for (size_t i = 0; i < o.n; i++) { mid.c[0] += o.p[i].c[0] / (double)n; mid.c[1] += o.p[i].c[1] / (double)n; }
    for (int k = 0; k < 2; k++) {
        const bool out = c->side > 0. ? k == 1 : k == 0;
        for (uint32_t i = 0; i <= n; i++) {
            const D2 q = i < n ? o.p[i] : mid; const double du = q.c[0] - mid.c[0], dv = q.c[1] - mid.c[1], l = most(hypot(du, dv), 1e-9), much = 0.55 + 0.45 * torn_lumps(c->e.seed + 95, q.c[0], q.c[1], 0.07);
            // It goes on beyond the coat, on the same slant.
            const double far = i < n ? grow + (out ? 1. : 0.) * slant * most(much, 0.1) * (c->f.lw + 2. * over) / most(c->f.lw, 1e-6) - (slant > 0. ? slant * most(much, 0.1) * over / most(c->f.lw, 1e-6) : 0.) : 0., x = most(far, -l * 0.6) / l;
            PUSH(m, at, stages_thin(in_room(&c->f, q.c[0] + du * x, q.c[1] + dv * x, k ? c->f.lw + over : -over)));
        }
    }
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t j = (i + 1) % n, h = n + 1;
        PUSH(m, tris, ((Tri){{i, j, h + j}})); PUSH(m, tris, ((Tri){{i, h + j, h + i}}));
        PUSH(m, tris, ((Tri){{n, j, i}})); PUSH(m, tris, ((Tri){{h + n, h + i, h + j}}));
    }
    return mesh_of_tris(m, at, tris);
}
/// A hair crack along one side of a plate, widest where it begins.
static Mesh hair(const Coat *c, Mem *m, const Plate *p, size_t side, double wide_) {
    const D2 a = p->p.p[side % p->p.n], b = p->p.p[(side + 1) % p->p.n]; const double l = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), nu = -(b.c[1] - a.c[1]) / most(l, 1e-9), nv = (b.c[0] - a.c[0]) / most(l, 1e-9), over = 0.02; const uint32_t n = (uint32_t)within(ceil(l / 0.06), 2., 40.);
    V3s at = {0}; Tris t = {0}; const bool turned = holds(c, a.c[0], a.c[1]) > holds(c, b.c[0], b.c[1]);
    for (uint32_t i = 0; i <= n; i++) {
        const double x = (double)i / n, w = wide_ * (0.12 + 0.88 * (turned ? x : 1. - x)) / 2.; const D2 q = bent(c, a.c[0] + (b.c[0] - a.c[0]) * x, a.c[1] + (b.c[1] - a.c[1]) * x);
        for (int k = 0; k < 4; k++) { const double s = k & 1 ? w : -w; PUSH(m, at, stages_thin(in_room(&c->f, q.c[0] + nu * s, q.c[1] + nv * s, k & 2 ? c->f.lw + over : -over))); }
    }
#define QUAD4(a_, b_, c_, d_) do { PUSH(m, t, ((Tri){{(a_), (b_), (c_)}})); PUSH(m, t, ((Tri){{(a_), (c_), (d_)}})); } while (0)
    for (uint32_t i = 0; i < n; i++) { const uint32_t o = i * 4, e = o + 4; QUAD4(o, o + 1, e + 1, e); QUAD4(o + 2, e + 2, e + 3, o + 3); QUAD4(o, e, e + 2, o + 2); QUAD4(o + 1, o + 3, e + 3, e + 1); }
    QUAD4(0, 2, 3, 1); QUAD4(n * 4, n * 4 + 1, n * 4 + 3, n * 4 + 2);
    return mesh_of_tris(m, at, t);
}
Why torn_flakes(Mem *mem, const Mesh *m_, const Torn_ *how, TornPieces *out) {
    Mem own, *m = &own; mem_open(m); Why bad; Body coat, x; Bodies cut = {0}; Mesh one;
    Coat c = {.m = m, .how = how, .f = torn_flat(m_, false), .side = 1.};
    if (how->faces && ddot(how->out, c.f.w) < 0.) c.side = -1.;
    c.e = torn_edge(m, &c.f, how);
    if (how->much > 0.) {
        LIST(uint64_t, Keys_); Keys_ k = {0};
        for (int i = 0; i < 80; i++) for (int j = 0; j < 80; j++) PUSH(m, k, place((patchy(&c, (i + 0.5) / 80. * c.f.lu, (j + 0.5) / 80. * c.f.lv) + 4.) * 1e9));
        sort_numbers(k.p, k.n);
        c.least_d = (double)AT(k, place(within(how->much * (double)k.n, 0., (double)k.n - 1.))) / 1e9 - 4.;
    }
    Shop *shop = shop_open(m, how->threads);
    if ((bad = torn_body(shop, m, m_, &coat))) { bad = solid_why(mem, "%s", bad); shop_close(shop); mem_close(m); return bad; }
    split(&c);
    const Bvh on = how->on.n ? bvh_new(m, how->on, how->threads) : (Bvh){0};
    const double thick = c.f.lw, slant = how->faces ? thick * 1.6 : 0.; Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < c.all.n; i++) {
        Plate *p = &c.all.p[i]; p->d = holds(&c, p->mid.c[0], p->mid.c[1]) + (hash_unit(p->id, 5) - 0.5) * how->bite * 0.16;
        if (p->d >= 0. && how->on.n && hangs(&c, &on, p)) p->d = -1e-3;
        p->gone = p->d < 0.; p->loose = !p->gone && how->faces && p->d < how->bite * 0.35 && hash_unit(p->id, 6) < 0.14;
        if (p->gone) PUSH(m, order, ((Keyed){stirred(p->id + 9), (uint32_t)i}));
        if (p->gone || p->loose) { const Mesh k = plate(&c, m, p, p->gone ? 0.003 : 0.0004, p->gone ? slant : 0.); if (!shop_body(shop, &k, true, "a plate", &x)) PUSH(m, cut, x); }
        else if (p->d < how->bite * 0.4 && hash_unit(p->id, 7) < 0.4) { const Mesh k = hair(&c, m, p, (size_t)(hash_unit(p->id, 8) * (double)p->p.n), 0.0012 + 0.002 * hash_unit(p->id, 10)); if (!shop_body(shop, &k, true, "a crack", &x)) PUSH(m, cut, x); }
    }
    const Body stands = cut.n ? torn_whole(shop, m, shop_mix(shop, coat, torn_joined(shop, cut.p, cut.n), BODY_CUT), thick * how->bite * how->bite * 0.004) : coat;
    if (torn_mesh(shop, m, stands, how->slot, &one)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one)}));
    for (size_t i = 0; i < c.all.n; i++) {
        // Loose ones hang on by one side and lean out.
        const Plate *p = &c.all.p[i];
        if (!p->loose) continue;
        const Mesh k = plate(&c, m, p, -0.0012, 0.);
        if (shop_body(shop, &k, true, "a plate", &x) || !torn_mesh(shop, m, shop_mix(shop, coat, x, BODY_KEEP), how->slot, &one)) continue;
        const double turn = 0.02 + 0.07 * hash_unit(p->id, 11), a = hash_unit(p->id, 12) * TAU_; const D3 mid = in_room(&c.f, p->mid.c[0], p->mid.c[1], thick / 2.), by = dmul(c.f.w, c.side * (sin(turn) * p->r + thick * 0.12)), ax = dadd(dmul(c.f.u, cos(a)), dmul(c.f.v, sin(a)));
        for (size_t v = 0; v < one.at.n; v++) { const D3 q = dsub(wide(one.at.p[v]), mid); one.at.p[v] = stages_thin(dadd(dadd(mid, by), dadd(dadd(dmul(q, cos(turn)), dmul(dcross(ax, q), sin(turn))), dmul(ax, ddot(ax, q) * (1. - cos(turn)))))); }
        PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one)}));
    }
    sort_keyed(m, &order, &spare, 1);
    Bodies in = {0}; TornPieces made = {0};
    for (size_t i = 0; i < order.n && in.n < how->most_; i++) { const Mesh k = plate(&c, m, &c.all.p[order.p[i].v], -0.0004, 0.); if (!shop_body(shop, &k, true, "a plate", &x)) PUSH(m, in, x); }
    torn_each(shop, mem, coat, in.p, in.n, how->slot, how->threads, &made);
    for (size_t i = 0; i < in.n; i++) if (faces_of(&made.p[i].mesh)) { made.p[i].lump = (uint32_t)i; made.p[i].fell = true; PUSH(mem, *out, made.p[i]); }
    shop_close(shop); mem_close(m);
    return NULL;
}
