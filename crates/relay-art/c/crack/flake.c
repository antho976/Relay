// See torn.h. A coat comes off in patches: where it lets go is a field over it (a share of all, a line, holes, and where nothing is behind it), of which thin strips,
// bridges, crumbs and pinholes are taken out, for those do not hold. The edge of what is left is one outline, cut through the coat a little slantwise, and from
// some of its corners a crack runs on into what holds. What came off is split by one crack after another, each across what is left between the earlier ones, so
// the fallen plates have straight sides and sharp corners.
#include "crack/torn.h"
#include "crack/in.h"
#include "solid/in.h"
#include "base/sort.h"

typedef struct { D2s p; uint64_t id; D2 mid; double r; } Plate;
LIST(Plate, Plates);
/// Over the coat and `RIM_` steps past it, `n` places each way, a step of `h` between them.
typedef struct { size_t n[2]; double h; Reals at; } Over_;
#define RIM_ 4
typedef struct { Mem *m; const Torn_ *how; TornFlat f; TornEdge e; double least_d, side; Plates all; Over_ net; } Coat;

static D3 in_room(const TornFlat *f, double u, double v, double w) { return dadd(f->at, dadd(dadd(dmul(f->u, u), dmul(f->v, v)), dmul(f->w, w))); }
static double patchy(const Coat *c, double u, double v) { const double b = c->how->bite; return torn_lumps(c->e.seed + 71, u, v, b * 2.1) + 0.45 * torn_lumps(c->e.seed + 72, u, v, b * 0.8); }
/// Over 0 where it holds, in metres or nearly so.
static double holds(const Coat *c, double u, double v) {
    const double x = c->how->much > 0. ? (patchy(c, u, v) - c->least_d) * c->how->bite * 1.4 : 1e3;
    return least(x, torn_from(&c->e, u, v));
}

// ---- the net
static double net_u(const Over_ *n, size_t i) { return ((double)i - (double)RIM_) * n->h; }
/// How far it is from each place to the nearest where `is` is `to`, in steps: along one way, then along the other (Felzenszwalb and Huttenlocher).
static void line_far(const double *f, size_t n, double *out, size_t *v, double *z) {
    size_t k = 0; v[0] = 0; z[0] = -INFINITY; z[1] = INFINITY;
    for (size_t q = 1; q < n; q++) {
        double s;
        for (;;) { const double a = (double)q, b = (double)v[k]; s = ((f[q] + a * a) - (f[v[k]] + b * b)) / (2. * a - 2. * b); if (s > z[k] || !k) break; k--; }
        if (s <= z[k]) { v[k] = q; z[k + 1] = INFINITY; continue; }
        k++; v[k] = q; z[k] = s; z[k + 1] = INFINITY;
    }
    k = 0;
    for (size_t q = 0; q < n; q++) { while (z[k + 1] < (double)q) k++; const double a = (double)q - (double)v[k]; out[q] = a * a + f[v[k]]; }
}
static Reals far_from(Mem *m, const Over_ *net, const Flags *is, uint8_t to) {
    const size_t a = net->n[0], b = net->n[1], most__ = most_u(a, b); Reals o = {0}, f = {0}, g = {0}, z = {0}; LIST(size_t, Places); Places v = {0};
    SIZED(m, o, a * b); SIZED(m, f, most__); SIZED(m, g, most__); SIZED(m, z, most__ + 1); SIZED(m, v, most__);
    for (size_t k = 0; k < b; k++) { for (size_t i = 0; i < a; i++) f.p[i] = (is->p[k * a + i] != 0) == (to != 0) ? 0. : 1e12; line_far(f.p, a, g.p, v.p, z.p); for (size_t i = 0; i < a; i++) o.p[k * a + i] = g.p[i]; }
    for (size_t i = 0; i < a; i++) { for (size_t k = 0; k < b; k++) f.p[k] = o.p[k * a + i]; line_far(f.p, b, g.p, v.p, z.p); for (size_t k = 0; k < b; k++) o.p[k * a + i] = sqrt(g.p[k]) * net->h; }
    return o;
}
/// Wider all round by so much (`to` 1), or narrower (0).
static void grown(Mem *m, const Over_ *net, Flags *is, uint8_t to, double by) {
    Mem own; mem_open(&own); const Reals d = far_from(&own, net, is, to); (void)m;
    for (size_t i = 0; i < is->n; i++) if (d.p[i] <= by) is->p[i] = to;
    mem_close(&own);
}
/// Patches of `of` smaller than so many square metres become the other; `may`, if any: only those that lie on it for the most part.
static void crumbs(Mem *m, const Over_ *net, Flags *is, uint8_t of, double least_, const Flags *may) {
    Ids todo = {0}; Flags seen = {0}; const size_t a = net->n[0]; SIZED(m, seen, is->n); FILL(seen, 0);
    for (size_t from = 0; from < is->n; from++) {
        if (is->p[from] != of || seen.p[from]) continue;
        size_t on = 0; todo.n = 0; PUSH(m, todo, (uint32_t)from); seen.p[from] = 1;
        for (size_t i = 0; i < todo.n; i++) {
            const size_t p = todo.p[i], x = p % a; const size_t by[4] = {x ? p - 1 : p, x + 1 < a ? p + 1 : p, p >= a ? p - a : p, p + a < is->n ? p + a : p};
            on += !may || may->p[p];
            for (int k = 0; k < 4; k++) if (is->p[by[k]] == of && !seen.p[by[k]]) { seen.p[by[k]] = 1; PUSH(m, todo, (uint32_t)by[k]); }
        }
        if ((double)todo.n * net->h * net->h < least_ && on * 10 >= todo.n * 9) for (size_t i = 0; i < todo.n; i++) is->p[todo.p[i]] = !of;
    }
}
typedef struct { const Coat *c; const Bvh *on; Flags *is; } Behind;
static void behind_some(void *of, size_t from, size_t to) {
    const Behind *b = of; const Coat *c = b->c; const size_t a = c->net.n[0]; const double far = c->f.lw + 0.07, in = least(0.015, least(c->f.lu, c->f.lv) * 0.1);      // its own rim is as what lies a little in from it
    for (size_t k = from; k < to; k++) for (size_t i = 0; i < a; i++) {
        const V3 at = stages_thin(in_room(&c->f, within(net_u(&c->net, i), in, c->f.lu - in), within(net_u(&c->net, k), in, c->f.lv - in), c->f.lw / 2.)); bool is = false;
        for (int s = 0; s < 2 && !is; s++) { const double way = s ? 1. : -1.; if (!c->how->faces || way * c->side < 0.) is = bvh_meets(b->on, at, stages_thin(dmul(c->f.w, way)), (float)far); }
        b->is->p[k * a + i] = is;
    }
}
/// How far inside what holds each place is, below 0 where it is gone.
static void netted(Coat *c, const Bvh *on) {
    Mem *m = c->m; Over_ *net = &c->net; const double lu = c->f.lu, lv = c->f.lv, bite = c->how->bite; Flags is = {0}, behind = {0}; Reals under = {0};
    net->h = most(most(least(bite * 0.022, 0.012), sqrt(lu * lv / 300000.)), most(lu, lv) / 4000.);
    for (int k = 0; k < 2; k++) net->n[k] = place(within(ceil((k ? lv : lu) / net->h), 1., 5000.)) + 1 + 2 * RIM_;
    const size_t a = net->n[0], b = net->n[1], n = a * b; SIZED(m, is, n);
    if (on) {
        // Joints and gaps no wider than a course are bridged; past its end it hangs on by a finger's breadth.
        SIZED(m, behind, n); share(b, 4, c->how->threads, behind_some, &(Behind){c, on, &behind});
        grown(m, net, &behind, 1, 0.036); grown(m, net, &behind, 0, 0.036);
        const Reals in = far_from(m, net, &behind, 0), out = far_from(m, net, &behind, 1); SIZED(m, under, n); for (size_t i = 0; i < n; i++) under.p[i] = in.p[i] - out.p[i];
    }
    for (size_t k = 0; k < b; k++) for (size_t i = 0; i < a; i++) {
        const double u = net_u(net, i), v = net_u(net, k); double d = holds(c, u, v);
        if (on) d = least(d, under.p[k * a + i] + 0.008 + 0.012 * torn_lumps(c->e.seed + 81, u, v, 0.12));
        is.p[k * a + i] = d > 0.;
    }
    // Strips and bridges first, then what is left of them, then holes nothing came out of.
    const double thin = least(most(0.075 * bite, net->h * 1.6), least(lu, lv) * 0.2);
    grown(m, net, &is, 0, thin); grown(m, net, &is, 1, thin);
    crumbs(m, net, &is, 1, bite * bite * 0.16, NULL); crumbs(m, net, &is, 0, bite * bite * 0.045, on ? &behind : NULL);
    const Reals in = far_from(m, net, &is, 0), out = far_from(m, net, &is, 1); const double fine = least(bite * 0.03, 0.014); const uint64_t s = c->e.seed + 90;
    SIZED(m, net->at, n);
    for (size_t k = 0; k < b; k++) for (size_t i = 0; i < a; i++) {
        const double u = net_u(net, i), v = net_u(net, k); double d = in.p[k * a + i] - out.p[k * a + i];
        // Its edge goes in scallops a hand wide and smaller ones on them.
        if (fabs(d) < 0.4 * bite) d += fine * (0.9 * torn_lumps(s, u, v, fine * 13.) + 0.8 * torn_lumps(s + 1, u, v, fine * 4.5));
        // Two coats: this one is gone a little farther than the one under it, here a finger's breadth and there a hand's.
        if (c->how->band > 0.) { const double x = most(0.62 + 0.95 * torn_lumps(s + 2, u, v, bite * 0.55) + 0.4 * torn_lumps(s + 3, u, v, bite * 0.17), 0.); d -= c->how->band * least(0.06 + 1.7 * x * x, 3.); }
        // Beyond the coat itself all of it is cut, and round that the net ends.
        if (!i || !k || i + 1 == a || k + 1 == b) d = 1.;
        net->at.p[k * a + i] = d == 0. ? 1e-9 : d;
    }
}
static double net_at(const Over_ *n, double u, double v) {
    const double x = within(u / n->h + RIM_, 0., (double)n->n[0] - 1.001), y = within(v / n->h + RIM_, 0., (double)n->n[1] - 1.001); const size_t i = place(x), k = place(y), at = k * n->n[0] + i; const double fu = x - (double)i, fv = y - (double)k;
    return (AT(n->at, at) * (1. - fu) + AT(n->at, at + 1) * fu) * (1. - fv) + (AT(n->at, at + n->n[0]) * (1. - fu) + AT(n->at, at + n->n[0] + 1) * fu) * fv;
}
/// The outlines of what is gone, it to the left of them.
static Flats outlines(Mem *m, const Over_ *net) {
    const size_t a = net->n[0], b = net->n[1]; Ids next = {0}; Flats out = {0}; const double *f = net->at.p;
    // A place on the side of a square: that which goes on from (i, k) along (0) or up (1).
#define SIDE_(i, k, up) ((uint32_t)(((k) * a + (i)) * 2 + (up)))
    SIZED(m, next, a * b * 2); FILL(next, UINT32_MAX);
    for (size_t k = 0; k + 1 < b; k++) for (size_t i = 0; i + 1 < a; i++) {
        const double c[4] = {f[k * a + i], f[k * a + i + 1], f[(k + 1) * a + i + 1], f[(k + 1) * a + i]}; const uint32_t s[4] = {SIDE_(i, k, 0), SIDE_(i + 1, k, 1), SIDE_(i, k + 1, 0), SIDE_(i, k, 1)};
        const bool joined = c[0] + c[1] + c[2] + c[3] < 0.;
        // Round the square: where it goes from holding to gone a line comes in or leaves, with what is gone on its left.
        for (int x = 0; x < 4; x++) {
            if (!(c[x] < 0. && c[(x + 1) % 4] > 0.)) continue;       // leaves what is gone at side x: the line comes in there
            int y = x;
            if (joined) { do y = (y + 1) % 4; while (!(c[y] > 0. && c[(y + 1) % 4] < 0.)); } else { do y = (y + 3) % 4; while (!(c[y] > 0. && c[(y + 1) % 4] < 0.)); }
            next.p[s[x]] = s[y];
        }
    }
    for (size_t from = 0; from < next.n; from++) {
        D2s l = {0};
        for (uint32_t at = (uint32_t)from; next.p[at] != UINT32_MAX;) {
            const size_t p = at / 2, i = p % a, k = p / a, q = at & 1 ? p + a : p + 1; const double t = f[p] / (f[p] - f[q]);
            PUSH(m, l, ((D2){{net_u(net, i) + (at & 1 ? 0. : t * net->h), net_u(net, k) + (at & 1 ? t * net->h : 0.)}}));
            const uint32_t to = next.p[at]; next.p[at] = UINT32_MAX; at = to;
        }
        if (l.n > 3) PUSH(m, out, l);
    }
#undef SIDE_
    return out;
}
static void kept_of(const D2s *l, Flags *stay, size_t from, size_t to, double near) {
    // From `from` on to `to`, over the end of the list if need be.
    const size_t n = l->n, many = (to + n - from) % n; double far = near; size_t at = 0; const D2 a = l->p[from], b = l->p[to]; const double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], ll = x * x + y * y;
    for (size_t i = 1; i < many; i++) { const D2 p = l->p[(from + i) % n]; const double u = p.c[0] - a.c[0], v = p.c[1] - a.c[1], t = ll > 0. ? within((u * x + v * y) / ll, 0., 1.) : 0., d = hypot(u - x * t, v - y * t); if (d > far) { far = d; at = i; } }
    if (!at) return;
    const size_t mid = (from + at) % n; stay->p[mid] = 1;
    kept_of(l, stay, from, mid, near); kept_of(l, stay, mid, to, near);
}
/// With no more places than it wants, none farther off than `near`.
static D2s plainer(Mem *m, const D2s *l, double near) {
    Flags stay = {0}; D2s o = {0}; size_t far = 0; double most__ = -1.; SIZED(m, stay, l->n); FILL(stay, 0);
    for (size_t i = 0; i < l->n; i++) { const double d = hypot(l->p[i].c[0] - l->p[0].c[0], l->p[i].c[1] - l->p[0].c[1]); if (d > most__) { most__ = d; far = i; } }
    if (!far) return o;
    stay.p[0] = stay.p[far] = 1; kept_of(l, &stay, 0, far, near); kept_of(l, &stay, far, 0, near);
    for (size_t i = 0; i < l->n; i++) if (stay.p[i]) PUSH(m, o, l->p[i]);
    return o;
}
static double area_of(const D2s *l) { double x = 0.; for (size_t i = 0; i < l->n; i++) { const D2 a = l->p[i], b = l->p[(i + 1) % l->n]; x += a.c[0] * b.c[1] - b.c[0] * a.c[1]; } return x / 2.; }
static bool inside_of(const D2s *l, D2 q) { bool in = false; for (size_t i = 0; i < l->n; i++) { const D2 a = l->p[i], b = l->p[(i + 1) % l->n]; if ((a.c[1] > q.c[1]) != (b.c[1] > q.c[1]) && q.c[0] < (b.c[0] - a.c[0]) * (q.c[1] - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) in = !in; } return in; }
/// An outline with holes through the whole coat, and on past both its sides; on the side the coat looks to wider by up to `slant`.
static bool through(const Coat *c, Mem *m, const D2s *outer, const Flats *holes, double slant, Mesh *out) {
    const double over = c->f.lw * 0.5 + 0.02, t = c->f.lw + 2. * over; Mesh o; Flats none = {0}; D2s at = {0}, off = {0}; Keyeds key = {0}, spare = {0};
    const Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = *outer, .holes = holes ? *holes : none, .t = t}};
    if (solid_basic(m, &s, &o)) return false;
    for (size_t h = 0; slant > 0. && h <= (holes ? holes->n : 0); h++) {
        const D2s *l = h ? &holes->p[h - 1] : outer;
        for (size_t i = 0; i < l->n; i++) {
            // Out of what is gone: to the right of the way the outline goes. Never so far that a short side would turn over.
            const D2 a = l->p[(i + l->n - 1) % l->n], p = l->p[i], b = l->p[(i + 1) % l->n]; const double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], len_ = most(hypot(x, y), 1e-9), room = least(hypot(p.c[0] - a.c[0], p.c[1] - a.c[1]), hypot(b.c[0] - p.c[0], b.c[1] - p.c[1])) * 0.45;
            const double much = least(slant * within(0.55 + 0.6 * torn_lumps(c->e.seed + 95, p.c[0], p.c[1], 0.06), 0.1, 1.), room);
            PUSH(m, at, p); PUSH(m, off, ((D2){{y / len_ * much, -x / len_ * much}}));
        }
    }
    for (size_t i = 0; i < at.n; i++) PUSH(m, key, ((Keyed){(uint64_t)bits((float)at.p[i].c[0]) << 32 | bits((float)at.p[i].c[1]), (uint32_t)i}));
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 0; i < o.at.n; i++) {
        V3 *p = &o.at.p[i]; double u = (double)p->c[0], v = (double)p->c[1], x = (double)p->c[2]; const uint64_t k = (uint64_t)bits(p->c[0]) << 32 | bits(p->c[1]); size_t lo = 0, hi = key.n;
        while (lo < hi) { const size_t mid = (lo + hi) / 2; if (key.p[mid].key < k) lo = mid + 1; else hi = mid; }
        // On the same slant past the coat: it is as told on its face, and as it was on its back.
        if (lo < key.n && key.p[lo].key == k) { const D2 by = off.p[key.p[lo].v]; const double deep = (x - over) / most(c->f.lw, 1e-9), to = c->side > 0. ? deep : 1. - deep, much = within(to, -0.5, 1.5); u += by.c[0] * much; v += by.c[1] * much; }
        *p = stages_thin(in_room(&c->f, u, v, x - over));
    }
    o.layers.n = 0; *out = o;
    return true;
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
    const double fine = sqrt(lu * lv / 3000.);
    PUSH(m, whole_.p, ((D2){{-over, -over}})); PUSH(m, whole_.p, ((D2){{lu + over, -over}})); PUSH(m, whole_.p, ((D2){{lu + over, lv + over}})); PUSH(m, whole_.p, ((D2){{-over, lv + over}}));
    about(&whole_); PUSH(m, todo, whole_);
    while (todo.n) {
        const Plate p = todo.p[--todo.n]; const double x = hash_unit(p.id, 1); double size = bite * (0.12 + 0.42 * x * x);
        // Where all of it holds nothing falls.
        if (net_at(&c->net, p.mid.c[0], p.mid.c[1]) > p.r * 3.) continue;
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
/// A crack that runs on from the edge into what holds: `wide_` where it begins, to nothing.
static bool crack_on(const Coat *c, Mem *m, StagesDice *d, D2 from, D2 way, double long_, double wide_, Mesh *out) {
    D2s l = {0}, back = {0}; D2 at = {{from.c[0] - way.c[0] * 0.01, from.c[1] - way.c[1] * 0.01}}; double a = atan2(way.c[1], way.c[0]); const double step = least(most(long_ / 9., 0.03), 0.09); const size_t n = place(within(long_ / step, 2., 16.));
    size_t i = 0;
    for (; i <= n; i++) {
        const double w = wide_ * (1. - 0.85 * (double)i / (double)n) / 2., nu = -sin(a), nv = cos(a);
        PUSH(m, l, ((D2){{at.c[0] - nu * w, at.c[1] - nv * w}})); PUSH(m, back, ((D2){{at.c[0] + nu * w, at.c[1] + nv * w}}));
        const double bend = stages_both(d), go = step * stages_span(d, 0.6, 1.4);
        a += bend * 0.42; at = (D2){{at.c[0] + cos(a) * go, at.c[1] + sin(a) * go}};
        if (i && net_at(&c->net, at.c[0], at.c[1]) < 0.02) break;
    }
    if (l.n < 3) return false;
    while (back.n) PUSH(m, l, back.p[--back.n]);
    return through(c, m, &l, NULL, 0., out);
}
static double mesh_holds(const Mesh *m) { double v = 0.; for (size_t f = 0; f < faces_of(m); f++) { const Tri3 t = tri3_at(m, f); v += ddot(wide(t.p[0]), dcross(wide(t.p[1]), wide(t.p[2]))); } return fabs(v / 6.); }
Why torn_flakes(Mem *mem, const Mesh *m_, const Torn_ *how, TornPieces *out) {
    Mem own, *m = &own; mem_open(m); Why bad; Body coat, x; Bodies cut = {0}, lines = {0}; Mesh one, k;
    Coat c = {.m = m, .how = how, .f = torn_flat(m_, false), .side = 1.};
    if (how->faces && ddot(how->out, c.f.w) < 0.) c.side = -1.;
    c.e = torn_edge(m, &c.f, how);
    if (how->much > 0.) {
        LIST(uint64_t, Keys_); Keys_ all = {0};
        for (int i = 0; i < 80; i++) for (int j = 0; j < 80; j++) PUSH(m, all, place((patchy(&c, (i + 0.5) / 80. * c.f.lu, (j + 0.5) / 80. * c.f.lv) + 4.) * 1e9));
        sort_numbers(all.p, all.n);
        c.least_d = (double)AT(all, place(within(how->much * (double)all.n, 0., (double)all.n - 1.))) / 1e9 - 4.;
    }
    Shop *shop = shop_open(m, how->threads);
    if ((bad = torn_body(shop, m, m_, &coat))) { bad = solid_why(mem, "%s", bad); shop_close(shop); mem_close(m); return bad; }
    const Bvh on = how->on.n ? bvh_new(m, how->on, how->threads) : (Bvh){0};
    netted(&c, how->on.n ? &on : NULL);
    const double thick = c.f.lw, near = most(c.net.h * 0.45, least(how->bite * 0.011, 0.006)), slant = how->faces ? thick * 0.8 : 0.;
    Flats edge = {0}; { const Flats raw = outlines(m, &c.net); for (size_t i = 0; i < raw.n; i++) { const D2s l = plainer(m, &raw.p[i], near); if (l.n > 2 && fabs(area_of(&l)) > near * near) PUSH(m, edge, l); } }
    StagesDice d = {stirred(c.e.seed + 97)}; double run = stages_span(&d, 0.2, 1.) * how->bite;
    for (size_t i = 0; i < edge.n; i++) {
        const D2s *l = &edge.p[i];
        if (area_of(l) > 0.) {
            // With those that hold in the midst of it.
            Flats holes = {0};
            for (size_t h = 0; h < edge.n; h++) if (area_of(&edge.p[h]) < 0. && inside_of(l, edge.p[h].p[0])) {
                bool nearer = false;
                for (size_t o = 0; o < edge.n && !nearer; o++) nearer = o != i && area_of(&edge.p[o]) > 0. && area_of(&edge.p[o]) < area_of(l) && inside_of(&edge.p[o], edge.p[h].p[0]);
                if (!nearer) PUSH(m, holes, edge.p[h]);
            }
            if (through(&c, m, l, &holes, slant, &k) && !shop_body(shop, &k, true, "what is gone", &x)) PUSH(m, cut, x);
        }
        for (size_t p = 0; p < l->n; p++) {
            const D2 a = l->p[(p + l->n - 1) % l->n], q = l->p[p], b = l->p[(p + 1) % l->n]; const double x1 = q.c[0] - a.c[0], y1 = q.c[1] - a.c[1], x2 = b.c[0] - q.c[0], y2 = b.c[1] - q.c[1], turn = atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2);
            // One to about three bites of edge, at the next corner that points into what holds.
            run -= hypot(x1, y1);
            if (run > 0. || turn < 0.35 || q.c[0] < 0. || q.c[1] < 0. || q.c[0] > c.f.lu || q.c[1] > c.f.lv) continue;
            const double off = stages_both(&d) * 0.5, much = stages_toss(&d), a0 = atan2(-(b.c[0] - a.c[0]), b.c[1] - a.c[1]) + off;
            run = how->bite * stages_span(&d, 1.8, 4.2);
            if (crack_on(&c, m, &d, q, (D2){{cos(a0), sin(a0)}}, how->bite * (0.35 + 1.3 * much * much), least(0.003, how->bite * 0.007), &k) && !shop_body(shop, &k, true, "a crack", &x)) PUSH(m, lines, x);
        }
    }
    const Body gone = cut.n ? torn_joined(shop, cut.p, cut.n) : (Body){0}; Body stands = cut.n ? shop_mix(shop, coat, gone, BODY_CUT) : coat;
    if (lines.n) stands = shop_mix(shop, stands, torn_joined(shop, lines.p, lines.n), BODY_CUT);
    if (cut.n || lines.n) stands = torn_whole(shop, m, stands, thick * how->bite * how->bite * 0.03);
    if (torn_mesh(shop, m, stands, how->slot, &one)) PUSH(mem, *out, ((TornPiece){.mesh = mesh_copy(mem, &one)}));
    if (!cut.n) { shop_close(shop); mem_close(m); return NULL; }
    // What fell, by plates.
    split(&c);
    Keyeds order = {0}, spare = {0}; Bodies in = {0}; TornPieces made = {0}; const Body off = shop_mix(shop, coat, gone, BODY_KEEP); const double least_ = thick * how->bite * how->bite * 0.004;
    for (size_t i = 0; i < c.all.n; i++) if (net_at(&c.net, c.all.p[i].mid.c[0], c.all.p[i].mid.c[1]) < c.all.p[i].r) PUSH(m, order, ((Keyed){stirred(c.all.p[i].id + 9), (uint32_t)i}));
    sort_keyed(m, &order, &spare, 1);
    for (size_t i = 0; i < order.n && in.n < how->most_; i++) if (through(&c, m, &c.all.p[order.p[i].v].p, NULL, 0., &k) && !shop_body(shop, &k, true, "a plate", &x)) PUSH(m, in, x);
    torn_each(shop, mem, off, in.p, in.n, how->slot, how->threads, &made);
    for (size_t i = 0; i < in.n; i++) if (faces_of(&made.p[i].mesh) && mesh_holds(&made.p[i].mesh) > least_) { made.p[i].lump = (uint32_t)i; made.p[i].fell = true; PUSH(mem, *out, made.p[i]); }
    shop_close(shop); mem_close(m);
    return NULL;
}
