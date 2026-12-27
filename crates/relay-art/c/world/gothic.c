// Gothic stonework of any size: portals with their orders, shafts and gable, windows with tracery, clustered piers, pinnacles. All of it is
// lines on a wall's face with a moulding led along them, so a door of three metres and one of sixty are the same drawing. Seen from in
// front, x is to the right, z up and -y comes towards you. The C of src/world/gothic.rs.
#include "world/built.h"

LIST(Arch, Arches);
LIST(D2s, Loops);
static Arch *arches_of(Mem *m, size_t n) { Arches l = {0}; SIZED(m, l, n); return l.p; }
static D2s *loops_of(Mem *m, size_t n) { Loops l = {0}; SIZED(m, l, n); return l.p; }
Arch gothic_arch(double half, double foot, double spring, double point) { return (Arch){.half = half, .foot = foot, .spring = spring, .r = most(half * 2. * point, half)}; }
static Arch arch_at(double x, double half, double foot, double spring, double point) { Arch a = gothic_arch(half, foot, spring, point); a.x = x; return a; }
double gothic_top(const Arch *a, double out) { return a->spring + sqrt(most(square(a->r + out) - square(a->r - a->half), 0.)); }
D2s gothic_line(Mem *m, const Arch *a, double out, size_t seg, const double *jamb, size_t jambs) {
    double far = acos(within((a->r - a->half) / (a->r + out), -1., 1.)); D2s half = {0}, all = {0};
    for (size_t i = 0; i < jambs; i++) PUSH(m, half, d2(a->half + out, jamb[i]));
    for (size_t i = 0; i <= seg; i++) { double q = far * (double)i / (double)seg; PUSH(m, half, d2(a->half - a->r + (a->r + out) * cos(q), a->spring + (a->r + out) * sin(q))); }
    for (size_t i = 0; i < half.n; i++) PUSH(m, all, d2(a->x - half.p[i].c[0], half.p[i].c[1]));
    for (size_t i = half.n - 1; i-- > 0;) PUSH(m, all, d2(a->x + half.p[i].c[0], half.p[i].c[1]));
    return all;
}
D2s gothic_plain(Mem *m, const Arch *a, double out, size_t seg) { return gothic_line(m, a, out, seg, &a->foot, 1); }
#define LINE(a, out, seg, ...) gothic_line(m, a, out, seg, (const double[]){__VA_ARGS__}, sizeof((const double[]){__VA_ARGS__}) / sizeof(double))
#define PLAIN(a, out, seg) gothic_plain(m, a, out, seg)

static D2s ring(Mem *m, D2 at, double r, size_t seg) { D2s o = {0}; for (size_t i = 0; i < seg; i++) { double a = TAU64 * (double)i / (double)seg; PUSH(m, o, d2(at.c[0] + r * sin(a), at.c[1] + r * cos(a))); } return o; }
/// The outline of so many round lobes about a middle, their points inward.
static D2s foils(Mem *m, D2 at, double r, uint32_t many, double turn, size_t seg) {
    double n = (double)(many < 3 ? 3 : many), s = sin(PI64 / n), own = r * s / (1. + s) * 1.12, far = r / (1. + s) * 0.985, open = PI64 / 2. + PI64 / n - 0.10; D2s o = {0};
    for (size_t k = 0; k < many_of(n); k++) {
        double mid = turn + TAU64 * (double)k / n;
        for (size_t i = 0; i <= seg; i++) { double a = mid - open + 2. * open * (double)i / (double)seg; PUSH(m, o, d2(at.c[0] + far * sin(mid) + own * sin(a), at.c[1] + far * cos(mid) + own * cos(a))); }
    }
    return o;
}
/// Twice what an outline holds, less than nothing where it goes with the clock.
static double turns(D2s of) { double s = -0.; for (size_t i = 0; i < of.n; i++) { D2 a = of.p[i], b = of.p[(i + 1) % of.n]; s += a.c[0] * b.c[1] - b.c[0] * a.c[1]; } return s; }
static D2s backwards(D2s l) { for (size_t i = 0, j = l.n; i + 1 < j; i++) { j--; if (i >= j) break; D2 t = l.p[i]; l.p[i] = l.p[j]; l.p[j] = t; } return l; }
void gothic_right(Skin *k, size_t from) {
    if (from >= k->tris.n) return;
    D3 o = wide(AT(k->p, k->tris.p[from].v[0])); double held = -0.;
    for (size_t i = from; i < k->tris.n; i++) { D3 q[3]; for (int c = 0; c < 3; c++) q[c] = dsub(wide(AT(k->p, k->tris.p[i].v[c])), o); held += ddot(q[0], dcross(q[1], q[2])); }
    if (held < 0.) for (size_t i = from; i < k->tris.n; i++) {
        Tri *t = &k->tris.p[i]; uint32_t v = t->v[1]; t->v[1] = t->v[2]; t->v[2] = v;
        V2 u = AT(k->uv, i * 3 + 1); AT(k->uv, i * 3 + 1) = AT(k->uv, i * 3 + 2); AT(k->uv, i * 3 + 2) = u;
    }
}

static bool one_way(D2 a, D2 b, D2 *o) { double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = hypot(x, y); if (!(l > 1e-9)) return false; *o = d2(x / l, y / l); return true; }
/// Rows of one section, closed at both ends when `ends`, and right side out.
static void skin_put(const Draw *d, const V3Rows *rows, Floats us, D2s section, bool ends) {
    Mem *m = d->w->m; Skin *k = mason_part(d->w, d->carve); size_t from = k->tris.n, n = section.n; Floats vs = {0};
    PUSH(m, vs, 0.f);
    for (size_t i = 0; i < n; i++) { D2 a = section.p[i], b = section.p[(i + 1) % n]; PUSH(m, vs, vs.p[i] + (float)hypot(b.c[0] - a.c[0], b.c[1] - a.c[1])); }
    skin_rings(m, k, rows->p, rows->n, us, vs, false);
    if (ends) { skin_cap(m, k, AT(*rows, 0), section, false); skin_cap(m, k, LAST(*rows), section, true); }
    gothic_right(k, from);
    mason_one(d->w, d->carve);
}
void gothic_led(const Draw *d, D2s line, bool closed, double y, D2s section, const double *scale) {
    Mem *m = d->w->m; size_t n = line.n; V3Rows rings = {0}; Floats us = {0};
    if (n < 2) return;
    // Its ends are closed by which way round it is drawn.
    if (turns(section) < 0.) section = backwards(D2s_of(m, section.p, section.n));
    PUSH(m, us, 0.f);
    for (size_t i = 0; i < n + closed; i++) {
        D2 a = line.p[closed ? (i + n - 1) % n : i ? i - 1 : 0], b = line.p[closed ? i % n : i], c = line.p[closed ? (i + 1) % n : lower_n(i + 1, n - 1)], p = d2(0., 1.), q = p; bool in = one_way(a, b, &p), out = one_way(b, c, &q);
        if (!in) p = q;
        if (!out) q = p;
        // Across at a corner is the mitre of its two sides.
        double s0 = p.c[1] + q.c[1], s1 = -p.c[0] - q.c[0], l = most(hypot(s0, s1), 1e-6);
        s0 /= l;
        s1 /= l;
        double mitre = least(1. / most(s0 * p.c[1] - s1 * p.c[0], 0.4), 2.), k = scale ? scale[i % n] : 1.; V3s row = v3s_of(m, section.n);
        for (size_t j = 0; j < section.n; j++) { double u = section.p[j].c[0], v = section.p[j].c[1]; row.p[j] = small(map_at(d->at, d3(b.c[0] + s0 * u * k * mitre, y - v * k, b.c[1] + s1 * u * k * mitre))); }
        PUSH(m, rings, row);
        if (i) PUSH(m, us, us.p[i - 1] + (float)hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]));
    }
    skin_put(d, &rings, us, section, !closed);
}
/// A bar of tracery: thin towards both sides, `half` wide and `deep` to each.
void gothic_bar(const Draw *d, D2s line, bool closed, double y, double half, double deep) {
    gothic_led(d, line, closed, y, ALL_OF(d2(-half, 0.), d2(-half * 0.72, deep * 0.55), d2(-half * 0.30, deep * 0.72), d2(-half * 0.26, deep), d2(half * 0.26, deep), d2(half * 0.30, deep * 0.72), d2(half * 0.72, deep * 0.55), d2(half, 0.), d2(half * 0.3, -deep), d2(-half * 0.3, -deep)), NULL);
}
/// A round moulding.
void gothic_roll(const Draw *d, D2s line, bool closed, double y, double r, const double *scale) {
    size_t n = within_n(d->fine / 2, 6, 14); D2 section[14];
    for (size_t i = 0; i < n; i++) { double a = TAU64 * (double)i / (double)n; section[i] = d2(r * cos(a), r * sin(a)); }
    gothic_led(d, line, closed, y, (D2s){section, n, 0}, scale);
}
/// A strip that stands out: square behind, moulded in front.
void gothic_mould(const Draw *d, D2s line, bool closed, double y, double half, double out) {
    // Less than a hand wide, its hollows are the breadth of a finger.
    if (half < 0.07) { gothic_led(d, line, closed, y, ALL_OF(d2(-half, -half * 0.3), d2(-half, out * 0.38), d2(-half * 0.42, out), d2(half * 0.42, out), d2(half, out * 0.38), d2(half, -half * 0.3)), NULL); return; }
    gothic_led(d, line, closed, y, ALL_OF(d2(-half, -half * 0.3), d2(-half, out * 0.35), d2(-half * 0.62, out * 0.42), d2(-half * 0.50, out * 0.86), d2(-half * 0.22, out), d2(half * 0.22, out), d2(half * 0.50, out * 0.86), d2(half * 0.62, out * 0.42), d2(half, out * 0.35), d2(half, -half * 0.3)), NULL);
}
/// Leaves that curl off an edge, at so many places along a line.
void gothic_crockets(const Draw *d, D2 a, D2 b, double y, double size, size_t n) {
    static const double CURL[7][3] = {{-0.35, 0., 0.42}, {0.05, 0.42, 0.40}, {0.42, 0.80, 0.36}, {0.88, 0.96, 0.40}, {1.18, 0.72, 0.36}, {1.12, 0.42, 0.24}, {0.92, 0.40, 0.10}};
    double x = b.c[0] - a.c[0], z = b.c[1] - a.c[1], l = most(hypot(x, z), 1e-9), sx = x >= 0. ? -z / l : z / l, sz = x >= 0. ? x / l : -x / l, thick = size * 0.42; size_t by = size < 0.3 ? 2 : 1, many = size < 0.3 ? 4 : 7;
    x /= l;
    z /= l;
    for (size_t i = 0; i < n; i++) {
        double s = l * ((double)i + 0.7) / ((double)n + 0.4), scale[7]; D2 line[7];
        for (size_t j = 0; j < many; j++) { const double *c = CURL[j * by]; line[j] = d2(a.c[0] + x * (s + c[0] * size) + sx * c[1] * size, a.c[1] + z * (s + c[0] * size) + sz * c[1] * size); scale[j] = c[2] / 0.40; }
        if (by == 2) gothic_led(d, (D2s){line, many, 0}, false, y, ALL_OF(d2(-0.5 * size * 0.42, 0.), d2(0., size * 0.38), d2(0.5 * size * 0.42, 0.), d2(0., -size * 0.38)), scale);
        else gothic_led(d, (D2s){line, many, 0}, false, y, ALL_OF(d2(-0.55 * thick, 0.), d2(-0.3 * thick, thick * 0.9), d2(0.3 * thick, thick * 0.9), d2(0.55 * thick, 0.), d2(0.3 * thick, -thick * 0.9), d2(-0.3 * thick, -thick * 0.9)), scale);
    }
}
void gothic_block(const Draw *d, D3 lo, D3 hi) {
    double small_ = 1.7976931348623157e308;
    for (int k = 0; k < 3; k++) small_ = least(small_, hi.c[k] - lo.c[k]);
    mason_block(d->w, d->part, lo, hi, &(Cut){.bevel = least(small_ * 0.06, 0.25)}, d->at);
}
static D3 lying(const void *of, D3 p) { return map_at(*(const Map *)of, d3(p.c[1], p.c[0], p.c[2])); }
/// A prism on x from the points of its side: (y, z).
void gothic_wedge(const Draw *d, double x0, double x1, D2s side) { mason_slab(d->w, d->part, &side, 1, x0, x1, MAP(lying, (Map){d->at.f, d->at.of})); }
/// A little roof or gable: an outline seen from in front, from y0 to y1, of another part.
void gothic_front(const Draw *d, D2 a, D2 b, D2 c, double y0, double y1, size_t part) { mason_slab(d->w, part, &ALL_OF(a, b, c), 1, y0, y1, d->at); }
static double leafy(const void *of, double a, size_t i) { (void)of; return i >= 6 && i <= 8 ? 0.72 + 0.28 * cos(4. * a) : 1.; }
typedef struct { Map at; D3 by; } After;
static D3 after(const void *of, D3 p) { const After *q = of; return map_at(q->at, d3(p.c[0] + q->by.c[0], p.c[1] + q->by.c[1], p.c[2] + q->by.c[2])); }
/// A finial: a stalk, a ring of leaves and a bud.
void gothic_finial(const Draw *d, double x, double y, double z, double h) {
    static const double PROF[13][2] = {{0., -0.1}, {0.10, -0.1}, {0.08, 0.15}, {0.17, 0.22}, {0.10, 0.28}, {0.09, 0.42}, {0.34, 0.52}, {0.40, 0.60}, {0.20, 0.64}, {0.10, 0.70}, {0.19, 0.80}, {0.16, 0.90}, {0., 1.}};
    D2 prof[13];
    for (int i = 0; i < 13; i++) prof[i] = d2(PROF[i][0] * h, PROF[i][1] * h);
    mason_turned(d->w, d->carve, (D2s){prof, 13, 0}, within_n(d->fine * 2, 12, 32), (Swell){leafy, NULL}, MAP(after, (After){d->at, d3(x, y, z)}));
}
typedef struct { Map at; double x, y, c, s; } Quarter;
static D3 quarter(const void *of, D3 p) { const Quarter *q = of; return map_at(q->at, d3(q->x + p.c[0] * q->c - p.c[1] * q->s, q->y + p.c[0] * q->s + p.c[1] * q->c, p.c[2])); }
#define HALF_ROOT 0.707106781186547524400844362104849039
static D3 eighth(const void *of, D3 p) { return quarter(of, d3((p.c[0] - p.c[1]) * HALF_ROOT, (p.c[0] + p.c[1]) * HALF_ROOT, p.c[2])); }
/// A square shaft that ends in a steep little spire, its foot at `z`: `half` wide, `h` high in all.
void gothic_pinnacle(const Draw *d, double x, double y, double z, double half, double h) {
    Mem *m = d->w->m; double shaft = h * 0.42;
    gothic_block(d, d3(x - half, y - half, z), d3(x + half, y + half, z + shaft));
    gothic_block(d, d3(x - half * 1.18, y - half * 1.18, z + shaft * 0.02), d3(x + half * 1.18, y + half * 1.18, z + shaft * 0.12));
    gothic_block(d, d3(x - half * 1.15, y - half * 1.15, z + shaft * 0.60), d3(x + half * 1.15, y + half * 1.15, z + shaft * 0.67));
    for (int q = 0; q < 4; q++) {
        double a = PI64 / 2. * (double)q; Quarter turned = {d->at, x, y, cos(a), sin(a)}; Draw e = *d, f;
        e.at = (Map){quarter, &turned};
        // A gable on each side with a blind arch under it.
        gothic_front(&e, d2(-half * 1.12, z + shaft * 0.98), d2(half * 1.12, z + shaft * 0.98), d2(0., z + shaft + half * 2.1), -half * 1.14, 0., d->part);
        for (int i = -1; i < 2; i += 2) gothic_mould(&e, ALL_OF(d2((double)i * half * 1.2, z + shaft * 0.97), d2(0., z + shaft + half * 2.25)), false, -half * 1.16, half * 0.10, half * 0.14);
        Arch blind = gothic_arch(half * 0.52, z + shaft * 0.14, z + shaft * 0.40, 1.1);
        if (d->fine > 6) gothic_mould(&e, PLAIN(&blind, 0., d->fine / 2), false, -half, half * 0.10, half * 0.12);
        // The spire's edge with its leaves.
        f = e;
        f.at = (Map){eighth, &turned};
        if (h > 0. && d->fine > 5) gothic_crockets(&f, d2(half * 1.24, z + shaft + half * 0.55), d2(half * 0.16, z + h * 0.93), 0., half * 0.42, within_n(many_of(h * 0.5 / (half * 0.9)), 3, 9));
    }
    double a = z + shaft, b = z + h * 0.95; const double foot[4][2] = {{-half * 0.92, -half * 0.92}, {half * 0.92, -half * 0.92}, {half * 0.92, half * 0.92}, {-half * 0.92, half * 0.92}}; Section rows[2]; double us[2] = {0., b - a};
    for (int i = 0; i < 2; i++) for (int j = 0; j < 4; j++) { double k = i ? 0.07 : 1.; rows[i].p[j] = map_at(d->at, d3(x + foot[j][0] * k, y + foot[j][1] * k, i ? b : a)); }
    mason_strap(d->w, d->part, (Sections){rows, 2, 0}, (Reals){us, 2, 0});
    gothic_finial(d, x, y, z + h * 0.93, half * 1.5);
}

typedef struct { const Arch *a; double bar; } Under;
static double tall_of(const Under *u, double r) { return u->a->spring + sqrt(most(square(u->a->r - r - u->bar * 0.4) - square(u->a->r - u->a->half), 0.)); }
/// The bars of a window: `n` lights under it, each halved again, and a ring of lobes between every two.
static void tracery(const Draw *d, const Arch *a, uint32_t n, double y, double bar, double deep) {
    Mem *m = d->w->m; size_t seg = d->fine;
    if (n <= 1) {
        // One light: its own edge, and lobes in its head.
        double h = a->half - bar;
        if (h > bar * 1.5 && d->fine > 6) {
            double lo = a->spring + h * 0.10, hi = gothic_top(a, 0.) - bar * 1.5, up = (hi - lo) * 0.52; D2s line = {0};
            const double LOBES[3][5] = {{-0.46, 0.06, 0.52, -PI64 * 0.62, PI64 * 0.42}, {0., 1., 0.56, -PI64 * 0.52, PI64 * 0.52}, {0.46, 0.06, 0.52, -PI64 * 0.42, PI64 * 0.62}};
            PUSH(m, line, d2(a->x - h, a->spring - h * 0.55));
            for (int k = 0; k < 3; k++) {
                const double *l = LOBES[k]; double mx = a->x + l[0] * h, mz = lo + l[1] * up;
                for (size_t i = 0; i <= seg / 2; i++) { double t = l[3] + (l[4] - l[3]) * (double)i / (double)(seg / 2); PUSH(m, line, d2(mx + l[2] * h * sin(t), mz + l[2] * h * cos(t))); }
            }
            PUSH(m, line, d2(a->x + h, a->spring - h * 0.55));
            gothic_bar(d, line, false, y, bar * 0.55, deep * 0.7);
        }
        return;
    }
    uint32_t many = n % 2 ? n : 2, step = n % 2 ? 1 : n / 2; double own = a->half / (double)many, point = a->r / (2. * a->half);
    // The lights stop where the ring over them has room.
    double drop = many == 2 ? own * 0.35 : a->half * 0.25; Arch *subs = arches_of(m, many);
    for (uint32_t k = 0; k < many; k++) subs[k] = arch_at(a->x + (double)(2 * k + 1) * own - a->half, own, a->foot, a->spring - drop, point);
    for (uint32_t k = 0; k < many; k++) {
        gothic_bar(d, PLAIN(&subs[k], 0., seg), false, y, bar, deep);
        tracery(d, &subs[k], step, y, bar * 0.72, deep * 0.8);
    }
    // The largest ring under the arch that clears its lights.
    Under u = {a, bar}; double lo = 0., hi = a->half * 0.98;
    for (int i = 0; i < 40; i++) {
        double r = (lo + hi) / 2., z = tall_of(&u, r), clear = 1.7976931348623157e308;
        for (uint32_t k = 0; k < many; k++) {
            const Arch *s = &subs[k]; double side = a->x >= s->x ? 1. : -1., cx = s->x + side * (s->half - s->r);
            clear = least(clear, s->x == a->x ? z - gothic_top(s, 0.) - r : hypot(a->x - cx, z - s->spring) - s->r - r);
        }
        if (clear > bar * 0.4) lo = r; else hi = r;
    }
    if (lo > bar * 2.) {
        D2 at = d2(a->x, tall_of(&u, lo)); uint32_t lobes = lo > bar * 9. ? 6 : 4;
        gothic_bar(d, ring(m, at, lo, seg * 2), true, y, bar, deep);
        gothic_bar(d, foils(m, at, lo - bar * 0.8, lobes, 0., seg / 2), true, y, bar * 0.6, deep * 0.75);
        if (lobes == 6) gothic_bar(d, ring(m, at, lo * 0.30, seg), true, y, bar * 0.6, deep * 0.75);
    }
}
static D2 polar(D2 at, double a, double q) { return d2(at.c[0] + q * sin(a), at.c[1] + q * cos(a)); }
/// A round window: a hub, spokes with a lobed head between every two, and small eyes at its rim.
void gothic_rose(const Draw *d, D2 at, double r, uint32_t petals, double y, double bar, double deep) {
    Mem *m = d->w->m; size_t seg = d->fine; uint32_t n = petals < 4 ? 4 : petals > 32 ? 32 : petals; double hub = r * 0.24, half = PI64 / (double)n;
    gothic_bar(d, ring(m, at, r, seg * 4), true, y, bar * 1.5, deep * 1.3);
    gothic_bar(d, ring(m, at, r * 0.86, seg * 4), true, y, bar * 0.6, deep * 0.9);
    gothic_bar(d, ring(m, at, hub, seg * 2), true, y, bar * 1.1, deep);
    gothic_bar(d, foils(m, at, hub - bar, 6, 0., seg / 2), true, y, bar * 0.5, deep * 0.7);
    // Where the round heads between the spokes sit.
    double mid = r * 0.86 / (1. + sin(half)) * 0.985, own = mid * sin(half);
    for (uint32_t k = 0; k < n; k++) {
        double a = TAU64 * (double)k / (double)n; D2 c = polar(at, a + half, mid); D2s head = {0};
        gothic_bar(d, ALL_OF(polar(at, a, hub), polar(at, a, mid)), false, y, bar * 0.75, deep * 0.9);
        for (size_t i = 0; i <= seg; i++) { double t = a + half - PI64 / 2. + PI64 * (double)i / (double)seg; PUSH(m, head, polar(c, t, own)); }
        gothic_bar(d, head, false, y, bar * 0.7, deep * 0.85);
        gothic_bar(d, foils(m, c, own * 0.86, 4, a + half, seg / 3 + 2), true, y, bar * 0.45, deep * 0.6);
        gothic_bar(d, ring(m, polar(at, a, r * 0.93), r * 0.055, lower_n(seg, 12)), true, y, bar * 0.45, deep * 0.6);
    }
}

/// A bud or a pointed tooth of the carving on an order: `c` is where on the drawing, `w` the way the line goes there.
static V3 bud_at(const Draw *d, D2 c, D2 w, double y, D2 p, double out) { return small(map_at(d->at, d3(c.c[0] + w.c[0] * p.c[0] + w.c[1] * p.c[1], y - out, c.c[1] + w.c[1] * p.c[0] - w.c[0] * p.c[1]))); }
static V2 bud_uv(const D2 *ring_, size_t n, size_t k, D2 c) { D2 p = d2(0., 0.); if (k < 2 * n) { double s = k < n ? 1. : 0.65; p = d2(ring_[k % n].c[0] * s, ring_[k % n].c[1] * s); } return uv2((float)(p.c[0] + c.c[0]), (float)(p.c[1] + c.c[1])); }
static void carved(const Draw *d, D2 c, D2 w, double y, double own, bool tooth) {
    Mem *m = d->w->m; Skin *k = mason_part(d->w, d->carve); size_t n = tooth ? 4 : 8, from; D2 r[8] = {d2(-own, -own), d2(own, -own), d2(own, own), d2(-own, own)}; uint32_t id[17]; double in = tooth ? 0.62 : 0.72;
    if (!tooth) for (int i = 0; i < 8; i++) { double t = TAU64 * (double)i / 8., q = own * (i % 2 ? 0.55 : 1.15); r[i] = d2(q * cos(t), q * sin(t)); }
    for (size_t i = 0; i < n; i++) id[i] = skin_point(m, k, bud_at(d, c, w, y, r[i], -own * 0.1));
    for (size_t i = 0; i < n; i++) id[n + i] = skin_point(m, k, bud_at(d, c, w, y, d2(r[i].c[0] * in, r[i].c[1] * in), own * (tooth ? 0.36 : 0.62)));
    id[2 * n] = skin_point(m, k, bud_at(d, c, w, y, d2(0., 0.), own * (tooth ? 1.1 : 0.95)));
    from = k->tris.n;
    for (size_t q = 0; q < n; q++) {
        size_t b = q, e = (q + 1) % n; const size_t T[4][3] = {{b, e, n + e}, {b, n + e, n + b}, {n + b, n + e, 2 * n}, {0, e, b}};
        for (int i = 0; i < (q && q + 1 < n ? 4 : 3); i++) skin_tri(m, k, (uint32_t[]){id[T[i][0]], id[T[i][1]], id[T[i][2]]}, (V2[]){bud_uv(r, n, T[i][0], c), bud_uv(r, n, T[i][1], c), bud_uv(r, n, T[i][2], c)});
    }
    gothic_right(k, from);
    mason_one(d->w, d->carve);
}
static D3 plan(const void *of, D3 p) { return map_at(*(const Map *)of, d3(p.c[0], p.c[2], p.c[1])); }
typedef struct { size_t n; double wide, deep, sw, sd, small; } Steps;
/// One course ties the orders together: `more` out of them, from z0 to z1.
static void course_put(const Draw *d, const Arch *a, const Steps *s, double more, double z0, double z1) {
    Mem *m = d->w->m;
    for (int e = -1; e < 2; e += 2) {
        D2s out = {0};
        PUSH(m, out, d2(a->half + s->wide + s->small * 0.05, s->deep * 1.02));
        PUSH(m, out, d2(a->half - more, s->deep * 1.02));
        for (size_t i = 0; i < s->n; i++) {
            double u = (double)i * s->sw, y = s->deep - (double)(i + 1) * s->sd;
            PUSH(m, out, d2(a->half + u - more, y - more));
            if (i + 1 < s->n) PUSH(m, out, d2(a->half + u + s->sw - more, y - more));
        }
        PUSH(m, out, d2(a->half + s->wide + s->small * 0.05, s->deep - (double)s->n * s->sd - more));
        for (size_t i = 0; i < out.n; i++) out.p[i].c[0] *= (double)e;
        mason_slab(d->w, d->carve, &out, 1, z0, z1, MAP(plan, (Map){d->at.f, d->at.of}));
    }
}
/// The steps round an opening: into the wall from `y` 0 to `deep`, `wide` across them, a shaft in every nook that has a base and a capital, a
/// row of carved leaves on every other face.
static void orders(const Draw *d, const Arch *a, size_t n, double wide_, double deep) {
    Mem *m = d->w->m; double sw = wide_ / (double)n, sd = deep / (double)n, small_ = least(sw, sd), bead = small_ * 0.13; size_t seg = d->fine * 3 / 2; D2s across = {0}; V3Rows rings = {0}; Floats us = {0};
    // Across it from the opening to the wall's face.
    PUSH(m, across, d2(0., deep * 1.02));
    for (size_t i = 0; i < n; i++) {
        double u = (double)i * sw, y = deep - (double)(i + 1) * sd;
        // The edge between a side and its face is a bead with a groove on either side of it.
        PUSH(m, across, d2(u, y + bead * 3.4));
        PUSH(m, across, d2(u + bead * 0.7, y + bead * 2.9));
        PUSH(m, across, d2(u + bead * 0.7, y + bead * 2.2));
        for (int k = 0; k <= 6; k++) { double t = PI64 * 1.25 - (PI64 * 1.5) * (double)k / 6.; PUSH(m, across, d2(u + bead - bead * sin(t - PI64 * 0.25), y + bead - bead * cos(t - PI64 * 0.25))); }
        PUSH(m, across, d2(u + bead * 2.2, y + bead * 0.7));
        PUSH(m, across, d2(u + bead * 2.9, y + bead * 0.7));
        PUSH(m, across, d2(u + bead * 3.4, y));
        PUSH(m, across, d2(u + sw, y));
    }
    PUSH(m, across, d2(wide_ * 1.001, deep * 1.02));
    if (turns(across) < 0.) across = backwards(across);
    D2s *lines = loops_of(m, across.n);
    for (size_t i = 0; i < across.n; i++) lines[i] = PLAIN(a, across.p[i].c[0], seg);
    for (size_t i = 0; i < lines[0].n; i++) { V3s row = v3s_of(m, across.n); for (size_t j = 0; j < across.n; j++) row.p[j] = small(map_at(d->at, d3(lines[j].p[i].c[0], across.p[j].c[1], lines[j].p[i].c[1]))); PUSH(m, rings, row); }
    D2s half = lines[across.n / 2];
    PUSH(m, us, 0.f);
    for (size_t i = 0; i + 1 < half.n; i++) PUSH(m, us, us.p[i] + (float)hypot(half.p[i + 1].c[0] - half.p[i].c[0], half.p[i + 1].c[1] - half.p[i].c[1]));
    skin_put(d, &rings, us, across, true);
    // The shafts, from their bases through their capitals and on round the arch.
    static const double FOOT[8][2] = {{0., 1.75}, {0.30, 1.75}, {0.34, 1.45}, {0.46, 1.60}, {0.62, 1.45}, {0.70, 1.18}, {0.86, 1.32}, {1., 1.0}}, RINGS[7][2] = {{-0.8, 1.}, {-0.55, 1.28}, {-0.2, 1.16}, {0., 1.38}, {0.2, 1.16}, {0.55, 1.28}, {0.8, 1.}},
        HEAD[10][2] = {{0., 1.}, {0.05, 1.28}, {0.12, 1.28}, {0.16, 1.06}, {0.40, 1.20}, {0.62, 1.55}, {0.74, 1.92}, {0.80, 1.60}, {0.84, 2.0}, {0.985, 2.0}};
    double r = small_ * 0.27, up = a->spring - a->foot, base = r * 3.4, cap = r * 4.2; Reals jamb = {0}, size = {0}; size_t many = lower_n(many_of(up / (r * 26.)), 6);
    for (int i = 0; i < 8; i++) { PUSH(m, jamb, i == 0 ? a->foot : i == 7 ? a->foot + base : a->foot + base * FOOT[i][0]); PUSH(m, size, FOOT[i][1]); }
    for (size_t k = 1; k <= many; k++) { double z = a->foot + base + (up - base - cap) * (double)k / (double)(many + 1); for (int i = 0; i < 7; i++) { PUSH(m, jamb, z + RINGS[i][0] * r); PUSH(m, size, RINGS[i][1]); } }
    for (int i = 0; i < 10; i++) { PUSH(m, jamb, a->spring - cap + cap * HEAD[i][0]); PUSH(m, size, HEAD[i][1]); }
    for (size_t i = 0; i < n; i++) {
        double u = (double)(i + 1) * sw - r * 1.02, y = deep - (double)(i + 1) * sd - r * 1.02; D2s line = gothic_line(m, a, u, seg, jamb.p, jamb.n); Reals of = {0};
        for (size_t k = 0; k < line.n; k++) { size_t j = lower_n(k, line.n - 1 - k); PUSH(m, of, j < size.n ? size.p[j] : 1.); }
        gothic_roll(d, line, false, y, r, of.p);
        // Leaves on the capital's bell.
        if (d->fine > 6) for (int e = -1; e < 2; e += 2) for (int q = 0; q < 5; q++) {
            double t = PI64 * (0.5 + 0.30 * ((double)q - 2.)), cx = (double)e * (a->half + u) - (double)e * r * 1.25 * cos(t), cy = y - r * 1.25 * sin(t); Draw bud = *d;
            bud.part = d->carve;
            gothic_block(&bud, d3(cx - r * 0.26, cy - r * 0.26, a->spring - cap * 0.52), d3(cx + r * 0.26, cy + r * 0.26, a->spring - cap * 0.18));
        }
        // Every face carries carving round the arch: buds in one, pointed teeth in the next.
        double own = sw * 0.17, gap = own * (i % 2 ? 2.2 : 2.9), left = gap / 2.; D2s along = gothic_line(m, a, (double)i * sw + bead * 3.4 + (sw - bead * 3.4 - r * 2.) * 0.5, seg * 4, NULL, 0);
        y = deep - (double)(i + 1) * sd;
        for (size_t j = 0; j + 1 < along.n; j++) {
            D2 p = along.p[j], q = along.p[j + 1]; double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]);
            left -= l;
            if (left > 0.) continue;
            left += gap;
            if (!(own < 1e-3)) carved(d, p, d2((q.c[0] - p.c[0]) / l, (q.c[1] - p.c[1]) / l), y, own, i % 2);
        }
    }
    // One course over the capitals and one under the bases ties them together.
    Steps s = {n, wide_, deep, sw, sd, small_};
    course_put(d, a, &s, small_ * 0.16, a->spring - r * 0.05, a->spring + r * 0.85);
    course_put(d, a, &s, small_ * 0.07, a->spring + r * 0.85, a->spring + r * 1.3);
    course_put(d, a, &s, small_ * 0.30, a->foot - r, a->foot + r * 1.5);
    course_put(d, a, &s, small_ * 0.18, a->foot + r * 1.5, a->foot + r * 2.4);
}

/// A pier against a wall: stages that step back over slopes, a blind arch on each, a pinnacle on top.
static void buttress(const Draw *d, double x, double half, double out, double top, size_t stages) {
    Mem *m = d->w->m; double z = 0.;
    for (size_t k = 0; k < stages; k++) {
        double t = (double)k / (double)stages, h = half * (1. - 0.16 * t), o = out * (1. - 0.45 * t), next = top * (double)(k + 1) / (double)stages, o2 = out * (1. - 0.45 * (t + 1. / (double)stages)), s = out * 0.42, lip = half * 0.10;
        gothic_block(d, d3(x - h, -o, z - 0.02 * top), d3(x + h, out * 0.6, next));
        // Its slope back to the next one.
        gothic_wedge(d, x - h - lip, x + h + lip, ALL_OF(d2(-o - lip, next - s * 0.20), d2(out * 0.6, next - s * 0.20), d2(out * 0.6, next + s), d2(-o2 * 0.98, next + s), d2(-o - lip, next)));
        gothic_block(d, d3(x - h * 1.10, -o - h * 0.10, z + (next - z) * 0.035 - 0.02 * top * (k ? 0. : 1.)), d3(x + h * 1.10, out * 0.6, z + (next - z) * 0.075));
        if (d->fine > 6) {
            double a = z + (next - z) * 0.12, b = z + (next - z) * 0.70;
            for (int e = -1; e < 2; e += 2) { Arch blind = arch_at(x + 0.5 * (double)e * h, h * 0.34, a, b, 1.15); gothic_mould(d, PLAIN(&blind, 0., d->fine / 2), false, -o, h * 0.055, h * 0.09); }
            Arch head = arch_at(x, h * 0.88, a, b + h * 0.30, 1.0);
            gothic_mould(d, PLAIN(&head, 0., d->fine / 2), false, -o, h * 0.07, h * 0.13);
            gothic_roll(d, foils(m, d2(x, gothic_top(&head, 0.) - h * 0.72), h * 0.26, 4, 0., d->fine / 3 + 2), true, -o, h * 0.045, NULL);
        }
        z = next;
    }
    gothic_pinnacle(d, x, out * 0.05, top, half * 0.72, half * 5.6);
}

static void more_of(Mem *m, D2s *to, D2s of) { for (size_t i = 0; i < of.n; i++) PUSH(m, *to, of.p[i]); }
static void slab(const Draw *d, size_t part, D2s of, double y0, double y1) { mason_slab(d->w, part, &of, 1, y0, y1, d->at); }
/// What stands in a portal: a plate with doors under a round window.
static void portal_doors(const Draw *d, const RGothic *g, const Arch *a, double r) {
    Mem *m = d->w->m; size_t fine = d->fine, doors = 0; double half = a->half, deep = g->size.c[1], high = g->size.c[2], y0 = deep * 0.72, y1 = y0 + deep * 0.12, bar = half * 0.030, rr = half * 0.80, gap = half * 0.11, lift = sqrt(most(square(a->r - rr - gap) - square(a->r - a->half), 0.)), own = half * 0.40; D2 c = d2(0., a->spring + lift);
    double sill = c.c[1] - rr - gap * 1.2; Arch door[2]; D2s plate = PLAIN(a, r * 0.10, fine * 3 / 2), disc;
    for (int e = -1; e < 2; e += 2) { Arch q = arch_at((double)e * half * 0.49, own, 0., 0., 1.0); q.spring = sill - gap - gothic_top(&q, 0.); if (q.spring > own * 0.5) door[doors++] = q; }
    // Its outline goes up round the doors on its way back.
    for (size_t i = doors; i-- > 0;) more_of(m, &plate, backwards(PLAIN(&door[i], 0., fine)));
    mason_slab(d->w, 0, (const D2s[]){plate, ring(m, c, rr, fine * 4)}, 2, y0, y1, d->at);
    gothic_rose(d, c, rr, g->petals, y0 + bar * 0.4, bar, bar * 1.5);
    gothic_roll(d, ring(m, c, rr + bar * 2.4, fine * 4), true, y0, bar * 0.9, NULL);
    for (size_t i = 0; i < doors; i++) { gothic_mould(d, PLAIN(&door[i], bar * 1.2, fine), false, y0, bar * 1.1, bar * 2.0); gothic_roll(d, PLAIN(&door[i], bar * 3.4, fine), false, y0, bar * 0.7, NULL); }
    gothic_mould(d, ALL_OF(d2(-half, sill), d2(half, sill)), false, y0, bar * 1.6, bar * 2.6);
    // The post between the doors, with a shaft before it.
    if (doors == 2) {
        double h = half * 0.05, top = door[0].spring;
        gothic_roll(d, ALL_OF(d2(0., -0.01 * high), d2(0., top * 0.04), d2(0., top * 0.07), d2(0., top * 0.90), d2(0., top * 0.93), d2(0., top * 0.99), d2(0., top)), false, y0 - h * 0.6, h, (const double[]){1.7, 1.7, 1., 1., 1.25, 1.8, 1.8});
    }
    // Eyes and lobes in the corners the ring leaves.
    for (int e = -1; e < 2; e += 2) { D2 q = d2((double)e * half * 0.80, sill + gap * 1.8); if (hypot(q.c[0], q.c[1] - c.c[1]) > rr + half * 0.12) gothic_bar(d, foils(m, q, half * 0.10, 3, 0., fine / 3 + 2), true, y0, bar * 0.5, bar); }
    // The light behind it.
    disc = backwards(ring(m, c, rr * 0.985, fine * 4));
    slab(d, 2, disc, y0 + deep * 0.075, y0 + deep * 0.085);
    if (g->open) for (size_t i = 0; i < doors; i++) slab(d, 2, PLAIN(&door[i], -bar * 0.2, fine), y0 + deep * 0.095, y0 + deep * 0.105);
}
static void portal_gable(const Draw *d, const RGothic *g, const Arch *a, double across, double r, double span, double wall, double out) {
    Mem *m = d->w->m; size_t fine = d->fine; double deep = g->size.c[1], high = g->size.c[2], foot = a->spring + (gothic_top(a, across) - a->spring) * 0.42, half = span * 1.02, y0 = -r * 0.45, y1 = r * 0.4; D2s edge = LINE(a, across + r * 0.33, fine * 3 / 2, foot), tri = {0};
    PUSH(m, tri, d2(-half, foot));
    // Only the bit of the arch over the gable's feet bites into it.
    for (size_t i = 0; i < edge.n; i++) if (edge.p[i].c[1] >= foot - 1e-9 && fabs(edge.p[i].c[0]) < half * 0.985) PUSH(m, tri, edge.p[i]);
    PUSH(m, tri, d2(half, foot));
    PUSH(m, tri, d2(0., high * 0.955));
    slab(d, 0, tri, y0, y1);
    for (int e = -1; e < 2; e += 2) {
        D2 p = d2((double)e * half * 1.03, foot - high * 0.004), q = d2(0., high * 0.962);
        gothic_mould(d, ALL_OF(p, q), false, (y0 + y1) / 2., r * 0.22, r * 0.72);
        gothic_crockets(d, p, q, (y0 + y1) / 2., r * 0.62, within_n(many_of(high * 0.45 / (r * 1.5)), 5, 16));
    }
    gothic_finial(d, 0., (y0 + y1) / 2., high * 0.945, high * 0.055);
    // A ring of lobes in the gable.
    double room = high * 0.955 - gothic_top(a, across), own = least(room * 0.20, half * 0.2), rail = high * 0.050, step = high * 0.034; D2 c = d2(0., gothic_top(a, across) + room * 0.36); size_t many = many_of(2. * out / step);
    gothic_mould(d, ring(m, c, own, fine * 2), true, y0, r * 0.10, r * 0.24);
    gothic_roll(d, foils(m, c, own * 0.86, 6, 0., fine / 3 + 2), true, y0, r * 0.075, NULL);
    // The wall's top over it, pierced.
    for (size_t k = 0; k < many; k++) {
        double h = out / (double)many; Arch q = arch_at(-out + 2. * out * ((double)k + 0.5) / (double)many, h * 0.86, wall, wall + rail * 0.48, 1.);
        gothic_bar(d, PLAIN(&q, 0., upper_n(fine / 3, 2)), false, deep * 0.12, h * 0.20, h * 0.34);
    }
    gothic_block(d, d3(-out, deep * 0.12 - step * 0.35, wall + rail * 0.94), d3(out, deep * 0.12 + step * 0.35, wall + rail * 1.16));
    // Tall blind lights on the wall between the gable and its piers.
    if (fine > 6) for (int e = -1; e < 2; e += 2) for (int k = 0; k < 3; k++) {
        double x = (double)e * (span * 0.98 - (double)k * span * 0.105), low = foot + (high * 0.955 - foot) * most(1. - fabs(x) / half, 0.) + high * 0.035, h = span * 0.045;
        if (low > wall * 0.90) continue;
        Arch q = arch_at(x, h, low, 0., 1.1);
        q.spring = wall * 0.955 - gothic_top(&q, 0.);
        if (q.spring > low) gothic_mould(d, PLAIN(&q, 0., fine / 2), false, 0., h * 0.16, h * 0.30);
    }
}
static void portal(Works *w, const RGothic *g, size_t fine) {
    Mem *m = w->m; Draw d = {w, 0, 1, FLAT_, fine}; double wide_ = g->size.c[0], deep = g->size.c[1], high = g->size.c[2], pier = g->piers ? wide_ * 0.075 : 0., span = wide_ / 2. - pier * 2.; size_t n = upper_n(g->orders, 1);
    double all = span * 0.95, across = all * least(0.10 * (double)n, 0.52), wall = high * (g->gable ? 0.74 : 0.98), out = wide_ / 2. + g->wall, r = across / (double)n; Arch a = gothic_arch(all - across, 0., 0., g->point); D2s hole, face = {0};
    // Its feet stand on the ground, and it springs so high that its last order ends under the wall's top.
    a.spring = most(high * (g->gable ? 0.665 : 0.90) - gothic_top(&a, across), high * 0.16);
    orders(&d, &a, n, across, deep * 0.72);
    // The wall it is in.
    hole = PLAIN(&a, across, fine * 3 / 2);
    PUSH(m, face, d2(-out, 0.));
    PUSH(m, face, d2(-(a.half + across), 0.));
    for (size_t i = 1; i + 1 < hole.n; i++) PUSH(m, face, hole.p[i]);
    more_of(m, &face, ALL_OF(d2(a.half + across, 0.), d2(out, 0.), d2(out, wall), d2(-out, wall)));
    slab(&d, 0, face, 0., deep);
    // The hood over it.
    gothic_mould(&d, LINE(&a, across + r * 0.16, fine * 3 / 2, a.spring - r * 0.8), false, 0., r * 0.17, r * 0.42);
    if (g->ring) portal_doors(&d, g, &a, r);
    // Courses across the wall.
    gothic_mould(&d, ALL_OF(d2(-out, wall * 0.985), d2(out, wall * 0.985)), false, 0., high * 0.010, high * 0.022);
    if (g->gable) portal_gable(&d, g, &a, across, r, span, wall, out);
    if (g->piers) for (int e = -1; e < 2; e += 2) buttress(&d, (double)e * (wide_ / 2. - pier), pier, deep * 0.34 + pier * 0.6, wall * 0.98, 4);
}

typedef struct { Map at; double deep; } Behind;
static D3 behind(const void *of, D3 p) { const Behind *q = of; return map_at(q->at, d3(-p.c[0], q->deep - p.c[1], p.c[2])); }
/// A window; its glass is of part `glass`, none for less than 0.
static void window_put(Works *w, const RGothic *g, size_t fine, Map id, int glass) {
    Mem *m = w->m; double wide_ = g->size.c[0], deep = g->size.c[1], high = g->size.c[2], frame = least(wide_ * 0.075, deep * 0.8), half = wide_ / 2. - frame, mid = deep / 2.; Arch a = gothic_arch(half, frame * 0.9, 0., g->point); size_t n = upper_n(g->orders, 1); Draw d = {w, 0, 1, id, fine};
    a.spring = high - frame - gothic_top(&a, 0.);
    double bar = within(wide_ * 0.020 / most(sqrt((double)g->lights / 4.), 1.), wide_ * 0.012, wide_ * 0.024);
    // Its frame: a wall if there is one, else a strong moulding.
    if (g->wall > 0.) mason_slab(w, 0, (const D2s[]){D2S(d2(-wide_ / 2. - g->wall, high + g->wall), d2(wide_ / 2. + g->wall, high + g->wall), d2(wide_ / 2. + g->wall, 0.), d2(-wide_ / 2. - g->wall, 0.)), PLAIN(&a, frame, fine * 3 / 2)}, 2, 0., deep, id);
    for (int e = 0; e < 2; e++) {
        // The same on both of its sides.
        Behind back = {id, deep}; Draw s = d;
        if (e) s.at = (Map){behind, &back};
        orders(&s, &a, n, frame, deep * 0.40);
        gothic_mould(&s, LINE(&a, frame * 1.06, fine * 3 / 2, a.spring - frame), false, 0., frame * 0.16, frame * 0.34);
        gothic_block(&s, d3(-wide_ / 2. - frame * 0.4, -frame * 0.35, 0.), d3(wide_ / 2. + frame * 0.4, deep * 0.5, frame * 0.8));
    }
    gothic_bar(&d, PLAIN(&a, -bar * 0.4, fine), false, mid, bar * 1.4, bar * 1.8);
    if (g->ring && g->lights < 2) gothic_rose(&d, d2(0., (a.foot + gothic_top(&a, 0.)) / 2.), half * 0.96, g->petals, mid, bar, bar * 1.6);
    else tracery(&d, &a, g->lights, mid, bar, bar * 1.7);
    // Leaded glass, one thin sheet.
    if (glass >= 0) slab(&d, (size_t)glass, backwards(PLAIN(&a, 0., fine)), mid - bar * 0.12, mid + bar * 0.12);
}

typedef struct { Map at; double e; } Facing;
static D3 facing(const void *of, D3 p) { const Facing *q = of; return map_at(q->at, d3(p.c[0] * q->e, p.c[1] * q->e, p.c[2])); }
/// A row of arches on piers from x0 to x1, `n` of them, its wall `deep` thick about y = 0 and up to `top`.
static void arcade(const Draw *d, double x0, double x1, size_t n, double floor_, double spring, double top, double deep, double point, bool ends) {
    Mem *m = d->w->m; double bay = (x1 - x0) / (double)n, r = least(bay * 0.105, deep * 0.62); size_t fine = d->fine; Arch *arches = arches_of(m, n); D2s face = {0};
    PUSH(m, face, d2(x0 - deep / 2., spring));
    for (size_t i = 0; i < n; i++) { arches[i] = arch_at(x0 + ((double)i + 0.5) * bay, bay / 2. - r * 0.8, spring, spring, point); more_of(m, &face, PLAIN(&arches[i], 0., fine)); }
    more_of(m, &face, ALL_OF(d2(x1 + deep / 2., spring), d2(x1 + deep / 2., top), d2(x0 - deep / 2., top)));
    slab(d, d->part, face, -deep / 2., deep / 2.);
    for (size_t i = 0; i <= n; i++) if (ends || (i && i < n)) gothic_pier(d->w, d->carve, r * 1.5, spring - floor_, fine, MAP(after, (After){d->at, d3(x0 + (double)i * bay, 0., floor_)}));
    for (int s = 0; s < 2; s++) {
        double e = s ? -1. : 1., a = s ? -x1 : x0, b = s ? -x0 : x1; Facing own = {d->at, e}; Draw side = *d;
        side.at = (Map){facing, &own};
        for (size_t i = 0; i < n; i++) {
            Arch q = arches[i]; double k = r * 0.34;
            q.x *= e;
            gothic_roll(&side, PLAIN(&q, -k * 0.5, fine), false, -deep * 0.30, k * 0.9, NULL);
            gothic_mould(&side, PLAIN(&q, k * 0.9, fine), false, -deep / 2., k * 0.8, k * 1.1);
            gothic_mould(&side, gothic_line(m, &q, k * 3.2, fine, NULL, 0), false, -deep / 2., k * 0.45, k * 1.2);
        }
        for (int i = 0; i < 2; i++) { double z = i ? top - bay * 0.16 : top, h = i ? 0.05 : 0.10; gothic_mould(&side, ALL_OF(d2(a - deep * 0.7, z - bay * h * 0.5), d2(b + deep * 0.7, z - bay * h * 0.5)), false, -deep / 2., bay * h * 0.5, bay * h * 1.1); }
        // Lobes in the corners between two arches.
        if (fine > 6) for (size_t i = 1; i < n; i++) {
            double x = (x0 + (double)i * bay) * e, z = gothic_top(&arches[0], 0.) - bay * 0.10, q = most(least(top - bay * 0.22 - z, bay * 0.30), bay * 0.05) * 0.5;
            gothic_roll(&side, ring(m, d2(x, z), q, fine), true, -deep / 2., q * 0.16, NULL);
            gothic_roll(&side, foils(m, d2(x, z), q * 0.84, 4, 0., fine / 3 + 2), true, -deep / 2., q * 0.12, NULL);
        }
    }
}
typedef struct { int k; double x, y; } Turn;
static D3 turn(const void *of, D3 p) {
    const Turn *t = of;
    return t->k == 0 ? d3(p.c[0] + t->x, p.c[1] + t->y, p.c[2]) : t->k == 1 ? d3(t->x - p.c[1], p.c[0] + t->y, p.c[2]) : t->k == 2 ? d3(t->x - p.c[0], t->y - p.c[1], p.c[2]) : d3(t->x + p.c[1], t->y - p.c[0], p.c[2]);
}
static void temple(Works *w, const RGothic *g, size_t fine) {
    Mem *m = w->m; double wide_ = g->size.c[0], long_ = g->size.c[1], high = g->size.c[2], point = g->point; size_t n = upper_n(g->orders, 1); double bay = wide_ / ((double)n + 0.35); size_t many = many_of(most(round((long_ - 0.35 * bay) / bay), 1.));
    double deep = bay * 0.26, x = bay * (double)n / 2., y = (long_ - 0.35 * bay) / 2., step = high * 0.022, floor_ = step * 3., half = bay / 2. - least(bay * 0.105, deep * 0.62) * 0.8; Draw d = {w, 0, 1, FLAT_, fine};
    for (int k = 0; k < 3; k++) { double o = deep * 0.9 + (double)(2 - k) * step * 2.1; gothic_block(&d, d3(-x - o, -y - o, k ? (double)k * step : -high * 0.12), d3(x + o, y + o, (double)(k + 1) * step)); }
    Arch a = gothic_arch(half, 0., 0., point); double eaves = g->gable ? high * 0.62 : high * 0.86, spring = most(eaves - bay * 0.30 - gothic_top(&a, 0.), floor_ + bay * 0.4); Draw s = d;
    s.at = (Map){turn, &(Turn){0, 0., -y}};
    arcade(&s, -x, x, n, floor_, spring, eaves, deep, point, true);
    s.at = (Map){turn, &(Turn){1, x, 0.}};
    arcade(&s, -y, y, many, floor_, spring, eaves, deep, point, false);
    s.at = (Map){turn, &(Turn){3, -x, 0.}};
    arcade(&s, -y, y, many, floor_, spring, eaves, deep, point, false);
    // The back is a wall with a door in it that is all tracery.
    double door = (eaves - floor_) * 0.90, own = least(door * 0.52, x * 1.5), frame; Turn back = {0, 0., y - deep / 2.}; RGothic in_it = *g; D2s face = {0};
    in_it.size = d3(own, deep, door);
    in_it.orders = 2;
    in_it.wall = 0.;
    in_it.ring = false;
    window_put(w, &in_it, fine, MAP(after, (After){{turn, &back}, d3(-0., -0., floor_)}), -1);
    s.at = (Map){turn, &back};
    frame = least(own * 0.075, deep * 0.8);
    Arch hole = gothic_arch(own / 2. - frame, floor_, 0., point);
    hole.spring = floor_ + door - frame - gothic_top(&hole, 0.);
    PUSH(m, face, d2(-x - deep / 2., floor_));
    more_of(m, &face, PLAIN(&hole, frame, fine * 3 / 2));
    more_of(m, &face, ALL_OF(d2(x + deep / 2., floor_), d2(x + deep / 2., eaves), d2(-x - deep / 2., eaves)));
    slab(&s, 0, face, 0., deep);
    for (int e = -1; e < 2; e += 2) {
        double h = (x + deep / 2. - own / 2.) * 0.30;
        if (!(h > 0.05)) continue;
        Arch b = arch_at((double)e * (own / 4. + (x + deep / 2.) / 2.), h, floor_ + bay * 0.2, 0., 1.1);
        b.spring = eaves * 0.80 - gothic_top(&b, 0.);
        if (b.spring > b.foot) gothic_mould(&s, PLAIN(&b, 0., fine), false, 0., h * 0.12, h * 0.24);
    }
    if (g->piers) for (int i = 0; i < 4; i++) gothic_pinnacle(&d, i == 1 || i == 2 ? x : -x, i > 1 ? y : -y, eaves - bay * 0.02, deep * 0.40, bay * 1.15);
    if (!g->gable) return;
    double up = high * 0.96, h = x + deep * 0.6;
    for (int q = 0; q < 2; q++) {
        Turn at = {q ? 2 : 0, 0., q ? y : -y}; D2 c = d2(0., eaves + (up - eaves) * 0.36); double r = (up - eaves) * 0.24;
        s.at = (Map){turn, &at};
        mason_slab(w, 0, (const D2s[]){D2S(d2(-h, eaves), d2(h, eaves), d2(0., up)), ring(m, c, r, fine * 3)}, 2, -deep * 0.4, deep * 0.4, s.at);
        gothic_rose(&s, c, r * 0.98, 8, 0., r * 0.05, r * 0.10);
        for (int e = -1; e < 2; e += 2) { D2 p = d2((double)e * h * 1.04, eaves + bay * 0.03), t = d2(0., up + bay * 0.06); gothic_mould(&s, ALL_OF(p, t), false, 0., deep * 0.16, deep * 0.62); gothic_crockets(&s, p, t, 0., deep * 0.46, 7); }
        gothic_finial(&s, 0., 0., up, bay * 0.42);
    }
    // Its roof, two slopes of slate.
    double far = x + deep * 0.9, t = deep * 0.16;
    for (int e = -1; e < 2; e += 2) {
        Section rows[2]; double us[2] = {0., 2. * y};
        for (int i = 0; i < 2; i++) { double yy = i ? y - deep * 0.3 : -y + deep * 0.3; rows[i] = (Section){{d3(0., yy, up - t * 1.4), d3((double)e * far, yy, eaves - t * 0.4), d3((double)e * far, yy, eaves + t * 0.8), d3(0., yy, up + t * 0.2)}}; }
        mason_strap(w, 2, (Sections){rows, 2, 0}, (Reals){us, 2, 0});
    }
}

static double lobe(double a, double n, double by, double wide_) { double x = fabs(sin((a + by) * n / 2.)); return sqrt(most(1. - square(x / wide_), 0.)); }
static double clustered(const void *of, double a, size_t i) {
    (void)of;
    double k = 0.70 + most(0.30 * lobe(a, 4., 0., 0.62), 0.17 * lobe(a, 4., PI64 / 4., 0.40));
    // What ties them together is rounder than they are.
    return i < 5 || i > 14 ? 0.55 * k + 0.42 : k;
}
void gothic_pier(Works *w, size_t part, double half, double high, size_t fine, Map at) {
    // Four strong shafts and four slender ones round a core, their bases and capitals together.
    static const double ZS[17][2] = {{-0.01, 1.42}, {0.30, 1.42}, {0.34, 1.24}, {0.50, 1.30}, {0.62, 1.12}, {0.80, 1.16}, {0.95, 1.}, {-2.05, 1.}, {-2.0, 1.12}, {-1.90, 1.12}, {-1.85, 1.03}, {-1.20, 1.16}, {-0.70, 1.42}, {-0.52, 1.30}, {-0.48, 1.56}, {-0.10, 1.56}, {-0.0, 1.50}};
    D2 prof[19];
    for (int i = 0; i < 17; i++) prof[i + 1] = d2(half * ZS[i][1] / 1.56, i < 7 ? ZS[i][0] * half : high + ZS[i][0] * half * 0.62);
    prof[0] = d2(0., prof[1].c[1]);
    prof[18] = d2(0., high);
    mason_turned(w, part, (D2s){prof, 19, 0}, within_n(fine * 6, 24, 96), (Swell){clustered, NULL}, at);
}

/// A piece of it, each fewer sided the farther off.
Mesh gothic_mesh(Mem *m, const RGothic *g, uint8_t part, uint8_t level) {
    size_t fine = (size_t[]){16, 9, 5, 4}[level < 3 ? level : 3], parts = IS(g->what, "portal") || IS(g->what, "window") || IS(g->what, "temple") ? 3 : IS(g->what, "pinnacle") ? 2 : 1;
    Works w = mason_new(m, g->seed, 0x607C, level, parts);
    w.apart = g->size.c[2] * 2e-5;
    if (IS(g->what, "portal")) portal(&w, g, fine);
    else if (IS(g->what, "window")) window_put(&w, g, fine, FLAT_, 2);
    else if (IS(g->what, "temple")) temple(&w, g, fine);
    else if (IS(g->what, "pier")) gothic_pier(&w, 0, g->size.c[0] / 2., g->size.c[2], fine, FLAT_);
    else gothic_pinnacle(&(Draw){&w, 0, 1, FLAT_, fine}, 0., 0., 0., g->size.c[0] / 2.36, g->size.c[2]);
    return mason_lent(&w, part);
}
