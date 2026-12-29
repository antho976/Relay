#include "vehicle/shell.h"

Stand stand_at(D3 o) { Stand f = HERE; f.o = o; return f; }
Stand stand_along(D3 o, D3 z, D3 x) {
    z = dunit(z);
    x = dsub(x, dmul(z, ddot(x, z)));
    if (dlen(x) < 1e-6) { x = fabs(z.c[0]) < 0.9 ? d3(1., 0., 0.) : d3(0., 1., 0.); x = dsub(x, dmul(z, ddot(x, z))); }
    x = dunit(x);
    return (Stand){o, x, dcross(z, x), z};
}
Stand stand_axle(D3 o) { return (Stand){o, {{0., 1., 0.}}, {{0., 0., 1.}}, {{1., 0., 0.}}}; }
Stand stand_turn(Stand f, int axis, double deg) {
    double r = radians(deg), s = sin(r), c = cos(r);
    D3 *a = axis == 0 ? &f.y : axis == 1 ? &f.z : &f.x, *b = axis == 0 ? &f.z : axis == 1 ? &f.x : &f.y, was = *a;
    *a = dadd(dmul(was, c), dmul(*b, s));
    *b = dsub(dmul(*b, c), dmul(was, s));
    return f;
}
Stand stand_move(Stand f, D3 p) { f.o = stand_of(f, p); return f; }

// ---- triangles
static bool none(D3 n) { return n.c[0] == 0. && n.c[1] == 0. && n.c[2] == 0.; }

uint32_t shell_own(Shell *k, D3 p, D3 n) {
    if (k->p.n >= UINT32_MAX - 1) give_up("more points than a number can tell");
    PUSH(k->mem, k->p, p);
    PUSH(k->mem, k->n, n);
    return (uint32_t)k->p.n - 1;
}
uint32_t shell_pt(Shell *k, D3 p) { return shell_own(k, p, d3(0., 0., 0.)); }

static void tri(Shell *k, uint32_t a, uint32_t b, uint32_t c, bool soft) {
    D3 p = AT(k->p, a);
    if (dlen(dcross(dsub(AT(k->p, b), p), dsub(AT(k->p, c), p))) < 1e-12) return;
    PUSH(k->mem, k->t, ((Tri){{a, b, c}}));
    PUSH(k->mem, k->soft, soft);
}
/// Cut across its shorter way.
static void quad(Shell *k, uint32_t a, uint32_t b, uint32_t c, uint32_t d, bool soft) {
    bool first = dlen(dsub(AT(k->p, a), AT(k->p, c))) <= dlen(dsub(AT(k->p, b), AT(k->p, d)));
    tri(k, a, b, first ? c : d, soft);
    tri(k, first ? a : b, c, d, soft);
}

void shell_add(Shell *k, const Shell *o) {
    uint32_t first = (uint32_t)k->p.n;
    APPEND(k->mem, k->p, o->p);
    APPEND(k->mem, k->n, o->n);
    for (size_t i = 0; i < o->t.n; i++) { Tri t = AT(o->t, i); PUSH(k->mem, k->t, ((Tri){{t.v[0] + first, t.v[1] + first, t.v[2] + first}})); }
    APPEND(k->mem, k->soft, o->soft);
}

Shell shell_put(const Shell *k, Stand f, D3 s) {
    Shell out = {.mem = k->mem};
    for (size_t i = 0; i < k->p.n; i++) {
        D3 p = AT(k->p, i), n = AT(k->n, i);
        PUSH(k->mem, out.p, stand_of(f, d3(p.c[0] * s.c[0], p.c[1] * s.c[1], p.c[2] * s.c[2])));
        PUSH(k->mem, out.n, none(n) ? n : dunit(stand_dir(f, d3(n.c[0] / s.c[0], n.c[1] / s.c[1], n.c[2] / s.c[2]))));
    }
    bool turn = s.c[0] * s.c[1] * s.c[2] * ddot(dcross(f.x, f.y), f.z) < 0.;
    for (size_t i = 0; i < k->t.n; i++) { Tri t = AT(k->t, i); PUSH(k->mem, out.t, turn ? (Tri){{t.v[0], t.v[2], t.v[1]}} : t); }
    APPEND(k->mem, out.soft, k->soft);
    return out;
}
Shell shell_other_side(const Shell *k) { return shell_put(k, HERE, d3(-1., 1., 1.)); }

void shell_bent(Shell *k, Bend3 f) {
    for (size_t i = 0; i < k->p.n; i++) {
        D3 p = AT(k->p, i), n = AT(k->n, i), q = f.f(f.of, p);
        if (!none(n)) {
            Stand at = stand_along(p, n, d3(1., 0., 0.));
            const double e = 0.004;
            D3 a = dsub(f.f(f.of, dmad(p, at.x, e)), f.f(f.of, dmad(p, at.x, -e))), b = dsub(f.f(f.of, dmad(p, at.y, e)), f.f(f.of, dmad(p, at.y, -e)));
            D3 m = dcross(a, b);
            if (dlen(m) > 1e-12) AT(k->n, i) = dunit(m);
        }
        AT(k->p, i) = q;
    }
}

// ---- a panel
/// A point of a rim: where it lies, the surface's way out there and its own, along the surface.
typedef struct { D3 p, way, out; } Rim;
LIST(Rim, Rims);

static D3 laid(Surf s, const Lay *l, D2 q) { return l->out == 0. ? surf_at(s, q) : dmad(surf_at(s, q), surf_way(s, q), l->out * (l->flip ? -1. : 1.)); }
static D3 beside(D3 a, D3 b, D3 w) { return dunit(dcross(dsub(b, a), w)); }
static Rims rim_of(Mem *mem, Surf s, const Lay *l, D2s o) {
    D3s p = {0};
    Rims out = {0};
    for (size_t i = 0; i < o.n; i++) PUSH(mem, p, laid(s, l, AT(o, i)));
    for (size_t i = 0, n = o.n; i < n; i++) {
        D3 w = surf_way(s, AT(o, i)), at = AT(p, i), a = beside(AT(p, (i + n - 1) % n), at, w), b = beside(at, AT(p, (i + 1) % n), w);
        PUSH(mem, out, ((Rim){at, w, dmul(dadd(a, b), 1. / most(1. + ddot(a, b), 0.35))}));
    }
    return out;
}
/// How far to go over an unrolled surface to be so much away on it.
static D2 over(Surf s, D2 q, D3 w) {
    const double e = 1e-3;
    double x = q.c[0], y = q.c[1];
    D3 a = dmul(dsub(surf_at(s, d2(x + e, y)), surf_at(s, d2(x - e, y))), 0.5 / e), b = dmul(dsub(surf_at(s, d2(x, y + e)), surf_at(s, d2(x, y - e))), 0.5 / e);
    double aa = ddot(a, a) + 1e-9, ab = ddot(a, b), bb = ddot(b, b) + 1e-9, aw = ddot(a, w), bw = ddot(b, w), d = aa * bb - ab * ab;
    return d2(x + (aw * bb - bw * ab) / d, y + (bw * aa - aw * ab) / d);
}
/// One ring more round a rim, `out` along it and `in` below its face, looking out by `c` of the face's way and `sn` of the rim's.
static void lip(Shell *k, Rims r, Ids last, double out, double in, double c, double sn, bool flip) {
    uint32_t n = (uint32_t)r.n, first = (uint32_t)k->p.n;
    for (uint32_t i = 0; i < n; i++) {
        Rim x = AT(r, i);
        D3 w = dmul(x.way, flip ? -1. : 1.);
        shell_own(k, dmad(dmad(x.p, x.out, out), w, in), c == 0. ? dunit(x.out) : dunit(dadd(dmul(w, c), dmul(dunit(x.out), sn))));
    }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t j = (i + 1) % n, a = AT(last, i), b = first + i, d = AT(last, j), e = first + j;
        if (flip) quad(k, a, d, e, b, true); else quad(k, a, b, e, d, true);
    }
    for (uint32_t i = 0; i < n; i++) AT(last, i) = first + i;
}

void shell_panel(Shell *k, Surf s, D2s outer, Outlines holes, Lay l) {
    Mem own;
    mem_open(&own);
    Outlines loops = {0};
    PUSH(&own, loops, drawn_walked(&own, drawn_uncrossed(&own, outer), l.step));
    for (size_t i = 0; i < holes.n; i++) PUSH(&own, loops, drawn_walked(&own, drawn_uncrossed(&own, AT(holes, i)), l.step));
    for (size_t i = 0; i < loops.n; i++) { double a = drawn_area(AT(loops, i)); if (i ? a > 0. : a < 0.) TURNED_ROUND(AT(loops, i)); }
    double up = l.flip ? -1. : 1., in = l.gap + l.r;
    size_t rims = loops.n - (l.flush < holes.n ? l.flush : holes.n);
    if (in > 0.) for (size_t i = 0; i < rims; i++) {
        D2s o = AT(loops, i);
        Rims r = rim_of(&own, s, &l, o);
        for (size_t j = 0; j < o.n; j++) AT(o, j) = over(s, AT(o, j), dmul(AT(r, j).out, -in));
        AT(loops, i) = drawn_uncrossed(&own, o);
    }
    D2s all = {0};
    Tris tris = drawn_parted(&own, &loops, l.step, &all);
    D3s on = {0}, ways = {0};
    uint32_t first = (uint32_t)k->p.n;
    for (size_t i = 0; i < all.n; i++) {
        PUSH(&own, ways, dmul(surf_way(s, AT(all, i)), up));
        PUSH(&own, on, laid(s, &l, AT(all, i)));
        shell_own(k, AT(on, i), AT(ways, i));
    }
    for (size_t i = 0; i < tris.n; i++) { Tri t = AT(tris, i); tri(k, t.v[0] + first, t.v[l.flip ? 2 : 1] + first, t.v[l.flip ? 1 : 2] + first, true); }
    if (l.deep > 0.) {
        uint32_t from = first;
        for (size_t i = 0; i < rims; i++) {
            Rims r = rim_of(&own, s, &l, AT(loops, i));
            Ids last = {0};
            for (size_t j = 0; j < r.n; j++) PUSH(&own, last, from++);
            if (l.r > 0.) FOR(double, a, PI / 2. * 0.5, PI / 2.) lip(k, r, last, l.r * sin(a), -l.r * (1. - cos(a)), cos(a), sin(a), l.flip);
            lip(k, r, last, l.r, -l.r - l.deep, 0., 1., l.flip);
            if (!l.shut) lip(k, r, last, 0., -l.r - l.deep, -1., 0., l.flip);   // back in to where its inside begins
        }
        if (l.shut) { mem_close(&own); return; }
        // Its inside: seen where something is open, so it is there, with as few points as its curve lets it have: a chord over sheet
        // bent to half a metre sinks no more than a fifth of how deep it lies.
        D2s within_ = {0};
        Tris inner = drawn_parted(&own, &loops, l.back ? l.step : within(sqrt(0.8 * (l.r + l.deep)), l.step, l.step * 3.), &within_);
        first = (uint32_t)k->p.n;
        for (size_t i = 0; i < within_.n; i++) { D3 w = dmul(surf_way(s, AT(within_, i)), up); shell_own(k, dmad(laid(s, &l, AT(within_, i)), w, -l.r - l.deep), dmul(w, -1.)); }
        for (size_t i = 0; i < inner.n; i++) { Tri t = AT(inner, i); tri(k, t.v[0] + first, t.v[l.flip ? 1 : 2] + first, t.v[l.flip ? 2 : 1] + first, true); }
    }
    mem_close(&own);
}

// ---- grids and rings
static double part_of(double x) { return within(x, 0., 1.); }
void shell_grid(Shell *k, Surf s, size_t nu, size_t nv, bool soft) {
    uint32_t first = (uint32_t)k->p.n, w = (uint32_t)nu + 1;
    for (size_t j = 0; j <= nv; j++) for (size_t i = 0; i <= nu; i++) {
        double x = (double)i / (double)nu, y = (double)j / (double)nv;
        D3 p = surf_at(s, d2(x, y)), n = d3(0., 0., 0.);
        if (soft) {
            const double e = 1e-3;
            n = dcross(dsub(surf_at(s, d2(part_of(x + e), y)), surf_at(s, d2(part_of(x - e), y))), dsub(surf_at(s, d2(x, part_of(y + e))), surf_at(s, d2(x, part_of(y - e)))));
            n = dlen(n) > 1e-14 ? dunit(n) : d3(0., 0., 0.);
        }
        shell_own(k, p, n);
    }
    for (uint32_t j = 0; j < nv; j++) for (uint32_t i = 0; i < nu; i++) { uint32_t a = first + j * w + i; quad(k, a, a + 1, a + 1 + w, a + w, soft); }
}

/// A ring lies flat enough at an end: seen from where it looks, does it turn one way all round.
static bool one_way(D3s ring, D3 out) {
    double l = dlen(out);
    for (size_t i = 0, n = ring.n; i < n; i++) {
        D3 a = AT(ring, i), b = AT(ring, (i + 1) % n), c = AT(ring, (i + 2) % n);
        if (ddot(dcross(dsub(b, a), dsub(c, b)), out) < -1e-3 * l * dlen(dsub(b, a)) * dlen(dsub(c, b))) return false;
    }
    return true;
}
/// The end of a loft whose ring turns both ways, which a fan would go over the edge of.
static void hollow_end(Shell *k, D3s ring, uint32_t a, D3 out, bool top) {
    Mem own;
    mem_open(&own);
    D3 z = dunit(out), x = dunit(dcross(fabs(z.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(1., 0., 0.), z)), y = dcross(z, x);
    D2s l = {0};
    EACH(D3, p, ring) PUSH(&own, l, d2(ddot(p, x), ddot(p, y)));
    Tris tris = mesh_polygon(&own, l, (Ids){0});
    for (size_t i = 0; i < tris.n; i++) {
        Tri t = AT(tris, i);
        D2 p = AT(l, t.v[0]), q = AT(l, t.v[1]), r = AT(l, t.v[2]);
        double two = (q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (q.c[1] - p.c[1]) * (r.c[0] - p.c[0]);
        if (fabs(two) < 1e-14) continue;
        bool turn = (two < 0.) == top;
        tri(k, a + t.v[0], a + t.v[turn ? 2 : 1], a + t.v[turn ? 1 : 2], false);
    }
    mem_close(&own);
}

typedef struct { uint32_t i, j; } Fan;
void shell_loft(Shell *k, Rings rings, bool shut, bool first, bool last) {
    uint32_t n = (uint32_t)AT(rings, 0).n, from = (uint32_t)k->p.n;
    for (size_t j = 0; j < rings.n; j++) {
        if (AT(rings, j).n != n) give_up("rings of not as many points each");
        for (size_t i = 0; i < n; i++) shell_pt(k, AT(AT(rings, j), i));
    }
    for (uint32_t j = 0; j + 1 < rings.n; j++) for (uint32_t i = 0; i + !shut < n; i++) {
        uint32_t next = (i + 1) % n, a = from + j * n;
        quad(k, a + i, a + next, a + next + n, a + i + n, false);
    }
    for (int end = 0; end < 2; end++) {
        if (!(end ? last : first)) continue;
        uint32_t a = from + (end ? (uint32_t)(rings.n - 1) * n : 0);
        D3s ring = AT(rings, end ? rings.n - 1 : 0);
        D3 out = {0};
        for (size_t i = 0; i < n; i++) out = dadd(out, dcross(AT(ring, i), AT(ring, (i + 1) % n)));
        if (dlen(out) > 1e-12 && !one_way(ring, out)) { hollow_end(k, ring, a, out, end); continue; }
        // Fanned by halves, which leaves no slivers of a round one.
        Fan span[64];
        size_t left = 0;
        SPOT(span, left++) = (Fan){0, n - 1};
        while (left) {
            Fan f = SPOT(span, --left);
            if (f.j <= f.i + 1) continue;
            uint32_t m = (f.i + f.j) / 2;
            tri(k, a + f.i, a + (end ? m : f.j), a + (end ? f.j : m), false);
            SPOT(span, left++) = (Fan){f.i, m};
            SPOT(span, left++) = (Fan){m, f.j};
        }
    }
}

void shell_part_turned(Shell *k, Stand f, D2s prof, size_t n, double a, double b) {
    bool all = fabs(b - a) >= 360. - 1e-9;
    size_t m = all ? n : n + 1;
    Mem own;
    mem_open(&own);
    Rings rings = {0};
    for (size_t j = 0; j < prof.n; j++) {
        double r = AT(prof, j).c[0], z = AT(prof, j).c[1];
        D3s ring = {0};
        for (size_t i = 0; i < m; i++) { double t = radians(a + (b - a) * (double)i / (double)n); PUSH(&own, ring, stand_of(f, d3(r * cos(t), r * sin(t), z))); }
        PUSH(&own, rings, ring);
    }
    shell_loft(k, rings, all, AT(prof, 0).c[0] > 1e-6 && all, LAST(prof).c[0] > 1e-6 && all);
    mem_close(&own);
}
void shell_turned(Shell *k, Stand f, D2s prof, size_t n) { shell_part_turned(k, f, prof, n, 0., 360.); }
void shell_hoop(Shell *k, Stand f, D2s prof, size_t n) {
    Mem own;
    mem_open(&own);
    Rings rings = {0};
    for (size_t j = 0; j < prof.n; j++) {
        double r = AT(prof, j).c[0], z = AT(prof, j).c[1];
        D3s ring = {0};
        for (size_t i = 0; i < n; i++) { double t = TAU * (double)i / (double)n; PUSH(&own, ring, stand_of(f, d3(r * cos(t), r * sin(t), z))); }
        PUSH(&own, rings, ring);
    }
    shell_loft(k, rings, true, false, false);
    mem_close(&own);
}
void shell_rod(Shell *k, D3 a, D3 b, double r, size_t n) {
    double l = dlen(dsub(b, a)), c = least(r * 0.22, l * 0.2);
    shell_turned(k, stand_along(a, dsub(b, a), d3(1., 0., 0.)), THE(D2s, {{r - c, 0.}}, {{r, c}}, {{r, l - c}}, {{r - c, l}}), n);
}

/// How a line goes at each of its points and which way is up there: as near `up` as can be; where the line goes along `up`, over the
/// top of a rail say, that way would turn round at once, so it goes on as it was.
typedef struct { D3 w, y; } Course;
LIST(Course, Courses);
static D3 carried(D3 y, D3 w) { return dsub(y, dmul(w, ddot(y, w))); }
static Courses courses(Mem *mem, D3s line, D3 up, bool round) {
    size_t m = line.n;
    Courses to = {0};
    for (size_t i = 0; i < m; i++) {
        D3 a = AT(line, round ? (i + m - 1) % m : i ? i - 1 : 0), b = AT(line, round ? (i + 1) % m : i + 1 < m ? i + 1 : m - 1);
        D3 w = dunit(dsub(b, a)), y = carried(up, w), on = i ? carried(LAST(to).y, w) : d3(0., 0., 0.);
        if (dlen(on) > 0.05 && ddot(y, on) < 0.5 * dlen(y) * dlen(on) + 0.05 * dlen(on)) y = on;
        if (dlen(y) < 0.05) y = carried(fabs(w.c[0]) < 0.8 ? d3(1., 0., 0.) : d3(0., 1., 0.), w);
        PUSH(mem, to, ((Course){w, dunit(y)}));
    }
    // Round, it has to come back as it left: what is over is given to all of them alike.
    if (round && m > 2) {
        D3 w = AT(to, 0).w, y = AT(to, 0).y, end = dunit(carried(LAST(to).y, w));
        double over = atan2(ddot(dcross(end, y), w), ddot(end, y));
        if (fabs(over) > 0.5) for (size_t i = 0; i < m; i++) {
            Course *c = &AT(to, i);
            double by = over * (double)i / (double)m;
            c->y = dadd(dmul(c->y, cos(by)), dmul(dcross(c->w, c->y), sin(by)));
        }
    }
    return to;
}
void shell_swept_by(Shell *k, D3s line, Outline o, D3 up, bool round) {
    size_t m = line.n;
    Mem own;
    mem_open(&own);
    Rings rings = {0};
    Courses way = courses(&own, line, up, round);
    for (size_t i = 0; i < m; i++) {
        D3 a = AT(line, round ? (i + m - 1) % m : i ? i - 1 : 0), b = AT(line, round ? (i + 1) % m : i + 1 < m ? i + 1 : m - 1), at = AT(line, i);
        D3 w = AT(way, i).w, y = AT(way, i).y, x = dcross(y, w);
        // Thicker in a bend, as a mitre is.
        double wider = 1.;
        if (!(dlen(dsub(at, a)) < 1e-9 || dlen(dsub(b, at)) < 1e-9)) wider = least(1. / sqrt(most((1. + ddot(dunit(dsub(at, a)), dunit(dsub(b, at)))) / 2., 0.3)), 1.5);
        D2s l = o.f(o.of, &own, (double)i / (double)(m - 1 > 1 ? m - 1 : 1));
        D3s ring = {0};
        for (size_t j = 0; j < l.n; j++) PUSH(&own, ring, dadd(at, dadd(dmul(x, AT(l, j).c[0] * wider), dmul(y, AT(l, j).c[1]))));
        PUSH(&own, rings, ring);
    }
    if (round) PUSH(&own, rings, AT(rings, 0));
    shell_loft(k, rings, true, !round, !round);
    mem_close(&own);
}
static D2s the_same(const void *of, Mem *mem, double t) { (void)mem; (void)t; return *(const D2s *)of; }
void shell_swept(Shell *k, D3s line, D2s o, D3 up, bool round) { shell_swept_by(k, line, (Outline){the_same, &o}, up, round); }

typedef struct { Along r; size_t n; } Bar;
static D2s bar(const void *of, Mem *mem, double t) { const Bar *k = of; return drawn_disc(mem, 0., 0., k->r.f(k->r.of, t), k->n); }
void shell_tube_by(Shell *k, D3s line, Along r, size_t n) { Bar of = {r, n}; shell_swept_by(k, line, (Outline){bar, &of}, d3(0., 0., 1.), false); }
static double always(const void *of, double t) { (void)t; return *(const double *)of; }
void shell_tube(Shell *k, D3s line, double r, size_t n) { shell_tube_by(k, line, (Along){always, &r}, n); }

// ---- plates
void shell_block(Shell *k, Stand f, D3 lo, D3 hi, double c) {
    c = most(least(c, least(least(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]), hi.c[2] - lo.c[2]) * 0.45), 0.);
    shell_slab(k, f, THE(D2s, {{lo.c[0], lo.c[1]}}, {{hi.c[0], lo.c[1]}}, {{hi.c[0], hi.c[1]}}, {{lo.c[0], hi.c[1]}}), lo.c[2], hi.c[2], c);
}
static D2 way_out(D2 a, D2 b) { double l = most(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), 1e-12); return d2((b.c[1] - a.c[1]) / l, -(b.c[0] - a.c[0]) / l); }
static void ring_at(Mem *mem, Rings *rings, Stand f, D2s l, double z) {
    D3s ring = {0};
    for (size_t i = 0; i < l.n; i++) PUSH(mem, ring, stand_of(f, d3(AT(l, i).c[0], AT(l, i).c[1], z)));
    PUSH(mem, *rings, ring);
}
void shell_slab(Shell *k, Stand f, D2s o, double z0, double z1, double c) {
    c = least(c, fabs(z1 - z0) * 0.45);   // no more than it is thick, or its two cuts would cross
    Mem own;
    mem_open(&own);
    if (drawn_area(o) < 0.) o = drawn_reversed(&own, o);
    // Each corner cut too, by the same.
    D2s far = {0}, near = {0};
    for (size_t i = 0, n = o.n; i < n; i++) {
        D2 b = AT(o, i), p = way_out(AT(o, (i + n - 1) % n), b), q = way_out(b, AT(o, (i + 1) % n));
        double m = 1. / most(1. + p.c[0] * q.c[0] + p.c[1] * q.c[1], 0.3);
        D2 in = d2(b.c[0] - (p.c[0] + q.c[0]) * m * c, b.c[1] - (p.c[1] + q.c[1]) * m * c);
        if (p.c[0] * q.c[0] + p.c[1] * q.c[1] < 0.75 && c > 0.) {
            PUSH(&own, far, d2(in.c[0] + p.c[0] * c, in.c[1] + p.c[1] * c));
            PUSH(&own, far, d2(in.c[0] + q.c[0] * c, in.c[1] + q.c[1] * c));
            PUSH(&own, near, in);
            PUSH(&own, near, in);
        } else { PUSH(&own, far, b); PUSH(&own, near, in); }
    }
    Rings rings = {0};
    if (c > 0.) { ring_at(&own, &rings, f, near, z0); ring_at(&own, &rings, f, far, z0 + c); ring_at(&own, &rings, f, far, z1 - c); ring_at(&own, &rings, f, near, z1); }
    else { ring_at(&own, &rings, f, o, z0); ring_at(&own, &rings, f, o, z1); }
    uint32_t first = (uint32_t)k->p.n, top = first + (uint32_t)((rings.n - 1) * AT(rings, 0).n);
    shell_loft(k, rings, true, false, false);
    D2s l = c > 0. ? near : o;
    Tris tris = mesh_polygon(&own, l, (Ids){0});
    for (size_t i = 0; i < tris.n; i++) {
        Tri t = AT(tris, i);
        D2 a = AT(l, t.v[0]), b = AT(l, t.v[1]), d = AT(l, t.v[2]);
        double two = (b.c[0] - a.c[0]) * (d.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (d.c[0] - a.c[0]);
        if (fabs(two) < 1e-14) continue;
        uint32_t x = t.v[0], y = t.v[two < 0. ? 2 : 1], z = t.v[two < 0. ? 1 : 2];
        tri(k, x + top, y + top, z + top, false);
        tri(k, x + first, z + first, y + first, false);
    }
    mem_close(&own);
}
static D3 flat(const void *of, D2 q) { return stand_of(*(const Stand *)of, d3(q.c[0], q.c[1], 0.)); }
void shell_plate(Shell *k, Stand f, D2s outer, Outlines holes, double t, double r) {
    shell_panel(k, (Surf){flat, &f}, outer, holes, (Lay){.step = INFINITY, .r = r, .deep = t - r, .back = true});
}
void shell_stud(Shell *k, D3 at, D3 out, double r, size_t n) {
    Stand f = stand_along(at, out, d3(0.3, 0.5, 0.8));
    if (n <= 6) shell_turned(k, f, THE(D2s, {{r * 1.25, -r * 0.2}}, {{r * 1.25, r * 0.12}}, {{r, r * 0.14}}, {{r, r * 0.62}}, {{r * 0.84, r * 0.75}}), 6);
    else shell_turned(k, f, THE(D2s, {{r, -r * 0.2}}, {{r * 0.92, r * 0.25}}, {{r * 0.6, r * 0.5}}, {{0., r * 0.6}}), n);
}

static V3s small(Mem *mem, D3s of) {
    V3s out = {0};
    SIZED(mem, out, of.n);
    for (size_t i = 0; i < of.n; i++) { D3 p = AT(of, i); AT(out, i) = v3((float)p.c[0], (float)p.c[1], (float)p.c[2]); }
    return out;
}
Mesh shell_mesh(Mem *mem, const Shell *k) {
    Mesh m = mesh_of_tris(mem, small(mem, k->p), k->t);
    Data uv = {.kind = OF_V2, .v2 = {0}}, wear = {.kind = OF_F32, .f32 = {0}}, soft = {.kind = OF_F32, .f32 = {0}}, normal = {.kind = OF_V3, .v3 = {0}};
    SIZED(mem, uv.v2, k->t.n * 3);
    FILL(uv.v2, ((V2){{0.f, 0.f}}));
    SIZED(mem, wear.f32, k->t.n);
    FILL(wear.f32, 0.f);
    mesh_set(mem, &m, "uv", BY_CORNER, &uv);
    mesh_set(mem, &m, "wear", BY_FACE, &wear);
    bool any = false;
    SIZED(mem, soft.f32, k->soft.n);
    for (size_t i = 0; i < k->soft.n; i++) { AT(soft.f32, i) = AT(k->soft, i) ? 1.f : 0.f; any |= AT(k->soft, i); }
    if (!any) return m;
    normal.v3 = small(mem, k->n);
    mesh_set(mem, &m, "soft", BY_FACE, &soft);
    mesh_set(mem, &m, "normal", BY_POINT, &normal);
    return m;
}
