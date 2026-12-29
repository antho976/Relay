// What carries a way over water or a gap: an arched one of stone, a trestle of wood, a slab of concrete on piers, a truss of steel. Each is laid
// out along its way, so that it bends and rises as that does: x along it from where it begins, y to its left, z over what is gone on.
#include "road/road.h"

double road_deck(const RoadWay *w) { const double side = SPOT(road_kinds, w->is).side; return (double)w->half + (w->walk > 0.3f ? (double)w->walk + side : w->is == ROAD_RAIL ? 0.25 : w->is == ROAD_ASPHALT ? 0.55 : w->is == ROAD_PATH ? 0.1 : 0.2); }

typedef struct { Site *q; const RoadWay *w; Along on; double l, d; uint8_t level; } Span_;
/// How far under it the ground is, the lowest of a few places across.
static double under(const Span_ *b, double x) {
    double low = 1e9;
    for (int k = -1; k < 2; k++) { const D3 p = site_along(&b->on, d3(x, b->d * k, 0.)); low = least(low, (double)terra_at(b->q->g, p.c[0], p.c[1]) - (double)lane_high(b->w, (float)(b->on.s + x))); }
    return low;
}
static double lowest(const Span_ *b, double from, double to) { double low = 1e9; for (int i = 0; i <= 8; i++) low = least(low, under(b, from + (to - from) * i / 8.)); return low; }

// ---- pieces that do not stand as they are drawn
/// A bar from one place to another: x along it, y and z across it.
typedef struct { const Along *on; D3 at, x, y, z; } Bar_;
static D3 bar_at(const void *of, D3 p) { const Bar_ *b = of; return site_along(b->on, dadd(b->at, dadd(dmul(b->x, p.c[0]), dadd(dmul(b->y, p.c[1]), dmul(b->z, p.c[2]))))); }
static void bar(const Span_ *s, RoadMat of, D3 a, D3 b, double wide_, double high, const Cut *c) {
    const D3 way = dsub(b, a), x = dway(way); const D3 up = fabs(x.c[2]) > 0.99 ? d3(1., 0., 0.) : d3(0., 0., 1.), y = dway(dcross(up, x)), z = dcross(x, y); const Bar_ k = {&s->on, a, x, y, z};
    site_block(s->q, of, d3(0., -wide_ / 2., -high / 2.), d3(dlen(way), wide_ / 2., high / 2.), c, MAP(bar_at, k));
}
/// An outline over the map, drawn up: its x along, its z to the left, and y how high.
static D3 stood_at(const void *of, D3 p) { return site_along(of, d3(p.c[0], p.c[2], p.c[1])); }
/// An outline across it, drawn along: its x to the left, its z up, and y along.
static D3 drawn_at(const void *of, D3 p) { return site_along(of, d3(p.c[1], p.c[0], p.c[2])); }
/// The same section all along from `a` to `b`, in pieces short enough to bend with it.
static void drawn(const Span_ *s, RoadMat of, D2s section, double a, double b, double piece) {
    const size_t n = upper_n(many_of(ceil((b - a) / piece)), 1);
    // Each its own piece, a millimetre from the next: two that shared an edge would be one body with four faces there.
    for (size_t i = 0; i < n; i++) site_slab(s->q, of, &section, 1, a + (b - a) * (double)i / (double)n + (i ? 5e-4 : 0.), a + (b - a) * (double)(i + 1) / (double)n - (i + 1 < n ? 5e-4 : 0.), (Map){drawn_at, &s->on});
}
static Cut stone(const Span_ *s) { return (Cut){.bevel = s->level ? 0. : 0.018, .rough = 0.010, .bulge = 0., .knock = 0.06}; }
static Cut iron(void) { return (Cut){0}; }

// ---- of stone
/// A stone of a ring: x along the ring from its left foot as an angle, z out from the inner side.
typedef struct { const Along *on; double mid, foot, r, a0; } Ring_;
static D3 ring_at(const void *of, D3 p) { const Ring_ *k = of; const double a = k->a0 - p.c[0], r = k->r + p.c[2]; return site_along(k->on, d3(k->mid + cos(a) * r, p.c[1], k->foot + sin(a) * r)); }
static void arched(const Span_ *s) {
    Mem *m = s->q->w.m; const double e = s->d + 0.34, low = lowest(s, s->l * 0.15, s->l * 0.85), most_ = within(-low * 2.9, 3.2, 13.), end = within(s->l * 0.12, 0.6, 1.6), room = s->l - end * 2.; const size_t n = upper_n(many_of(ceil(room / most_ - 0.15)), 1);
    const double pier = n > 1 ? within(room / (double)n * 0.17, 0.7, 2.2) : 0., open = (room - pier * (double)(n - 1)) / (double)n, crown_ = 0.42 + open * 0.02, rise = within(-low - crown_ - 0.15, open * 0.2, open * 0.5), r = (open * open / 4. + rise * rise) / (2. * rise), top = -0.09, key = -crown_, foot = key - rise, middle_ = key - r, half = asin(within(open / 2. / r, -1., 1.)); const size_t seg = s->level > 1 ? 6 : s->level ? 9 : 16;
    D2s line = {0}; const Cut cut = stone(s); const double from = under(s, 0.) - 0.9, to = under(s, s->l) - 0.9;
    PUSH(m, line, d2(-0.5, top)); PUSH(m, line, d2(-0.5, least(from, foot - 0.3)));
    PUSH(m, line, d2(end, least(under(s, end) - 0.8, foot - 0.3)));
    for (size_t i = 0; i < n; i++) {
        const double a = end + (open + pier) * (double)i, mid = a + open / 2.;
        for (size_t j = 0; j <= seg; j++) { const double k = PI64 / 2. + half - 2. * half * (double)j / (double)seg; PUSH(m, line, d2(mid + cos(k) * r, middle_ + sin(k) * r)); }
        if (i + 1 < n) { const double z = least(least(under(s, a + open), under(s, a + open + pier)) - 0.8, foot - 0.3); PUSH(m, line, d2(a + open, z)); PUSH(m, line, d2(a + open + pier, z)); }
    }
    PUSH(m, line, d2(s->l - end, least(under(s, s->l - end) - 0.8, foot - 0.3))); PUSH(m, line, d2(s->l + 0.5, least(to, foot - 0.3))); PUSH(m, line, d2(s->l + 0.5, top));
    for (size_t i = many_of(s->l / 1.5); i-- > 1;) PUSH(m, line, d2(s->l * (double)i / (double)many_of(s->l / 1.5), top));
    site_slab(s->q, R_MASONRY, &line, 1, -e, e, (Map){site_along, &s->on});
    // The ring of each arch, its stones standing a little out of the wall, the one at its top the largest.
    if (s->level < 3) for (size_t i = 0; i < n; i++) {
        const double mid = end + (open + pier) * (double)i + open / 2.; const size_t many = many_of(round(2. * half * r / (0.36 + open * 0.012) / (s->level > 1 ? 2. : 1.))) | 1; const Ring_ k = {&s->on, mid, middle_, r, PI64 / 2. + half}; const double each = 2. * half / (double)many, deep = 0.34 + open * 0.016;
        for (size_t j = 0; j < many; j++) for (int side = -1; side < 2; side += 2) {
            const bool top_ = j == many / 2; const double out = e + (top_ ? 0.09 : 0.045), in = e - 0.28, gap = 0.006 / r;
            site_block(s->q, R_STONE, d3(each * (double)j + gap, side < 0 ? -out : in, -0.02), d3(each * (double)(j + 1) - gap, side < 0 ? -in : out, deep * (top_ ? 1.22 : j % 2 ? 1.06 : 0.96)), &cut, MAP(ring_at, k));
        }
    }
    // What parts the water before a pier, with a stepped cap.
    for (size_t i = 0; i + 1 < n; i++) {
        const double x0 = end + open * (double)(i + 1) + pier * (double)i, x = x0 + pier / 2., bottom = least(under(s, x0), under(s, x0 + pier)) - 0.8, high = most(foot + 0.25, bottom + 0.6);
        for (int side = -1; side < 2; side += 2) for (int k = 0; k < 4; k++) {
            const double w = pier / 2. * (1. - 0.26 * k) + (k ? 0. : 0.04), far = pier * 0.8 * (1. - 0.27 * k), y = e * side - 0.02 * side; const D2s o = D2S(d2(x - w, y), d2(x + w, y), d2(x + w * 0.35, y + far * 0.72 * side), d2(x, y + far * side), d2(x - w * 0.35, y + far * 0.72 * side));
            site_slab(s->q, k ? R_STONE : R_MASONRY, &o, 1, k ? high + 0.13 * (k - 1) : bottom, k ? high + 0.13 * k : high, (Map){stood_at, &s->on});
        }
    }
    // A course that stands out under the wall one leans on, the wall, and what lies on it.
    const double a = -0.75, b = s->l + 0.75;
    for (int side = -1; side < 2; side += 2) {
        const double in = s->d + 0.02, out = e, lo = side < 0 ? -out : in, hi = side < 0 ? -in : out;
        const D2s wall = D2S(d2(lo, top - 0.02), d2(hi, top - 0.02), d2(hi, 0.66), d2(lo, 0.66)), band = D2S(d2(e * side - 0.04 * side, -0.22), d2((e + 0.08) * side, -0.18), d2((e + 0.08) * side, -0.06), d2(e * side - 0.04 * side, -0.03));
        drawn(s, R_MASONRY, wall, a, b, s->level > 1 ? 6. : 2.);
        if (s->level < 3) drawn(s, R_STONE, band, a, b, s->level > 1 ? 6. : 2.);
        double x = a;
        while (x < b - 0.05) {
            double long_ = FROM(s->q->d, 0.75, 1.25) * (s->level > 1 ? 3. : 1.);
            if (b - x - long_ < 0.5) long_ = b - x;
            site_block(s->q, R_STONE, d3(x + 0.004, lo - 0.045, 0.655), d3(x + long_ - 0.004, hi + 0.045, 0.79), &cut, (Map){site_along, &s->on});
            x += long_;
        }
        for (int k = 0; k < 2; k++) {
            const double at = k ? b - 0.02 : a + 0.02, mid = (lo + hi) / 2.;
            site_block(s->q, R_STONE, d3(at - 0.26, mid - 0.25, -0.5), d3(at + 0.26, mid + 0.25, 0.98), &cut, (Map){site_along, &s->on});
            site_block(s->q, R_STONE, d3(at - 0.31, mid - 0.30, 0.975), d3(at + 0.31, mid + 0.30, 1.10), &cut, (Map){site_along, &s->on});
        }
    }
}

// ---- of wood
static void trestle(const Span_ *s) {
    const bool foot_ = s->w->is == ROAD_PATH; const double e = s->d + 0.12, thick = foot_ ? 0.05 : 0.075, beam = foot_ ? 0.18 : 0.30, a = -0.35, b = s->l + 0.35; Site *q = s->q; Rolls *d = &q->d;
    const Cut board = {.bevel = s->level ? 0. : 0.006, .rough = 0.004, .grain = 1, .knock = 0.05}, along_ = {.bevel = s->level ? 0. : 0.012, .rough = 0.005, .grain = 0, .knock = 0.03}, up = {.bevel = s->level ? 0. : 0.012, .rough = 0.006, .grain = 2, .knock = 0.05}; const Map at = {site_along, &s->on};
    // Its boards, each as it came from the saw.
    if (s->level > 2) site_block(q, R_WOOD, d3(a, -e, -thick), d3(b, e, 0.), &board, at);
    else for (double x = a; x < b;) {
        const double wide_ = FROM(*d, 0.17, 0.25) * (s->level > 1 ? 2. : 1.), l = FROM(*d, -0.05, 0.05), r = FROM(*d, -0.05, 0.05), h = FROM(*d, -0.012, 0.004);
        site_block(q, R_WOOD, d3(x + 0.006, -e + l, -thick + h), d3(least(x + wide_, b) - 0.006, e + r, h), &board, at);
        x += wide_;
    }
    const size_t beams = upper_n(many_of(round(e * 2. / 0.95)), 2), n = upper_n(many_of(round(s->l / 3.8)), 1); const double under_ = -thick - 0.012;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < beams; k++) {
        const double y = -e + 0.22 + (e * 2. - 0.44) * (double)k / (double)(beams - 1), x0 = i ? s->l * (double)i / (double)n - 0.03 : a, x1 = i + 1 < n ? s->l * (double)(i + 1) / (double)n + 0.03 : b;
        site_block(q, R_WOOD, d3(x0, y - beam * 0.32, under_ - beam), d3(x1, y + beam * 0.32, under_), &along_, at);
    }
    // Frames in the water: two posts or three, a beam across their tops, braces where they are tall.
    const size_t posts = e > 1.9 ? 3 : 2; const double p = foot_ ? 0.15 : 0.24;
    for (size_t i = 0; i <= n; i++) {
        const double x = s->l * (double)i / (double)n, top = under_ - beam; const bool end = !i || i == n; const double low = under(s, x);
        site_block(q, R_WOOD, d3(x - p * 0.55, -e - 0.10, top - p), d3(x + p * 0.55, e + 0.10, top), &board, at);
        for (size_t k = 0; k < posts; k++) { const double y = -e + 0.2 + (e * 2. - 0.4) * (double)k / (double)(posts - 1), lean = end ? 0. : (y > 0.1 ? 0.10 : y < -0.1 ? -0.10 : 0.) * (top - p - low); bar(s, R_WOOD, d3(x, y + lean, low - 0.7), d3(x, y, top - p + 0.01), p, p, &along_); }
        if (!end && top - p - low > 1.1 && s->level < 3) for (int k = -1; k < 2; k += 2) bar(s, R_WOOD, d3(x + p * 0.62 * k, (-e + 0.1) * k, low + 0.35), d3(x + p * 0.62 * k, (e - 0.1) * k, top - p - 0.1), 0.05, 0.16, &along_);
        if (end) for (int k = 0; k < (s->level > 1 ? 1 : 3); k++) site_block(q, R_WOOD, d3(x + (i ? 0.14 : -0.36), -e - 0.35, -thick - 0.04 - 0.24 * (k + 1)), d3(x + (i ? 0.36 : -0.14), e + 0.35, -thick - 0.04 - 0.24 * k), &board, at);
    }
    // Something to hold on to.
    const size_t rails = upper_n(many_of(round((b - a) / 1.9)), 1); const double tall = 1.05, t = foot_ ? 0.09 : 0.12;
    for (int side = -1; side < 2; side += 2) for (size_t i = 0; i <= rails; i++) {
        const double x = a + 0.1 + (b - a - 0.2) * (double)i / (double)rails, y = (e + 0.02) * side, next = a + 0.1 + (b - a - 0.2) * (double)(i + 1) / (double)rails, off = FROM(*d, -0.015, 0.015);
        site_block(q, R_WOOD, d3(x - t / 2., y - t / 2. + off, -thick - beam), d3(x + t / 2., y + t / 2. + off, tall), &up, at);
        if (i == rails) continue;
        bar(s, R_WOOD, d3(x - 0.06, y, tall + 0.03), d3(next + 0.06, y, tall + 0.03), t * 1.25, 0.055, &along_);
        bar(s, R_WOOD, d3(x, y - (t / 2. + 0.018) * side, tall * 0.52), d3(next, y - (t / 2. + 0.018) * side, tall * 0.52 + FROM(*d, -0.02, 0.02)), 0.035, 0.12, &along_);
    }
}

// ---- of concrete, and what every long one stands on
static void footed(const Span_ *s, double e, double depth) {
    const Cut cut = {.bevel = s->level ? 0. : 0.02, .rough = 0.002};
    for (int k = 0; k < 2; k++) {
        const double x = k ? s->l : 0., out = k ? 1. : -1., low = least(under(s, x), under(s, k ? s->l - 1. : 1.)) - 0.9, back = x + out * 3.4, ground = least(under(s, x + out * 2.), 0.) - 0.5; Mem *m = s->q->w.m;
        site_block(s->q, R_CONCRETE, d3(least(x, x + out * 0.9), -e, low), d3(most(x, x + out * 0.9), e, -depth), &cut, (Map){site_along, &s->on});
        // Its wings hold the bank it stands before.
        for (int side = -1; side < 2; side += 2) { const D2s wing = D2S(d2(x + out * 0.02, -0.06), d2(x + out * 0.02, low), d2(back, least(ground, -0.7)), d2(back, -0.06)); site_slab(s->q, R_CONCRETE, &wing, 1, side < 0 ? -e : e - 0.32, side < 0 ? -e + 0.32 : e, (Map){site_along, &s->on}); }
    }
}
/// A row of round columns under a beam, `top` under what is gone on.
static D3 column_at(const void *of, D3 p) { const Bar_ *b = of; return site_along(b->on, dadd(b->at, p)); }
static void pier(const Span_ *s, double x, double e, double top) {
    Mem *m = s->q->w.m; const double low = lowest(s, x - 0.6, x + 0.6) - 0.8, r = within(e * 0.13, 0.32, 0.6), head = 0.65; const Cut cut = {.bevel = s->level ? 0. : 0.03, .rough = 0.002}; const size_t n = e > 5. ? 3 : 2;
    site_block(s->q, R_CONCRETE, d3(x - r - 0.1, -e * 0.82, top - head), d3(x + r + 0.1, e * 0.82, top), &cut, (Map){site_along, &s->on});
    for (size_t i = 0; i < n; i++) {
        const Bar_ k = {.on = &s->on, .at = d3(x, e * (-0.55 + 1.1 * (double)i / (double)(n - 1)), low)}; const double h = top - head - low + 0.02;
        if (s->q->want != R_CONCRETE || h < 0.1) continue;
        mason_part(&s->q->w, R_CONCRETE)->soft = true;
        mason_turned(&s->q->w, R_CONCRETE, D2S(d2(r * 1.5, 0.), d2(r * 1.5, least(1.05, h * 0.4)), d2(r, least(1.1, h * 0.41)), d2(r, h)), 20, (Swell){0}, MAP(column_at, k));
        mason_part(&s->q->w, R_CONCRETE)->soft = false;
    }
}
static void guard(const Span_ *s, double y, double a, double b) {
    const size_t n = upper_n(many_of(round((b - a) / 2.)), 1); const Cut c = {.bevel = 0., .rough = 0.};
    for (int side = -1; side < 2; side += 2) for (size_t i = 0; i <= n; i++) {
        const double x = a + (b - a) * (double)i / (double)n, next = a + (b - a) * (double)(i + 1) / (double)n, at = y * side;
        site_block(s->q, R_IRON, d3(x - 0.04, at - 0.045, 0.1), d3(x + 0.04, at + 0.045, 1.08), &c, (Map){site_along, &s->on});
        if (s->level < 2) site_block(s->q, R_IRON, d3(x - 0.09, at - 0.09, 0.19), d3(x + 0.09, at + 0.09, 0.215), &c, (Map){site_along, &s->on});
        if (i == n) continue;
        for (int k = 0; k < 3; k++) bar(s, R_IRON, d3(x + 5e-4, at, 1.06 - 0.33 * k), d3(next - 5e-4, at, 1.06 - 0.33 * k), k ? 0.05 : 0.09, k ? 0.05 : 0.06, &c);
    }
}
static void slabbed(const Span_ *s) {
    Mem *m = s->q->w.m; const double e = s->d + 0.36; const size_t n = upper_n(many_of(ceil(s->l / 19.)), 1); const double open = s->l / (double)n, h = within(open / 17., 0.55, 1.3), web = most(e - 1.25, e * 0.45), piece = s->level > 1 ? 8. : 2.5;
    drawn(s, R_CONCRETE, D2S(d2(-e, -0.035), d2(-e, -0.26), d2(-web - 0.25, -0.36), d2(-web, -h), d2(web, -h), d2(web + 0.25, -0.36), d2(e, -0.26), d2(e, -0.035)), 0., s->l, piece);
    for (int side = -1; side < 2; side += 2) { const double in = s->d, a = side < 0 ? -e - 0.03 : in, b = side < 0 ? -in : e + 0.03; drawn(s, R_CONCRETE, D2S(d2(a, -0.30), d2(b, -0.30), d2(side < 0 ? b : b, side < 0 ? 0.19 : 0.21), d2(a, side < 0 ? 0.21 : 0.19)), -3.4, s->l + 3.4, piece); }
    footed(s, e, h);
    for (size_t i = 1; i < n; i++) pier(s, open * (double)i, e, -h + 0.01);
    guard(s, (s->d + e) / 2., -3.2, s->l + 3.2);
}

// ---- of steel
static void trussed(const Span_ *s) {
    const size_t n = upper_n(many_of(ceil(s->l / 42.)), 1); const double open = s->l / (double)n, e = s->d + 0.32, need = s->w->is == ROAD_RAIL ? 5.6 : 5.0; double h = within(open / 7.5, 1.9, 7.); const bool through = open > 26.; Mem *m = s->q->w.m; const Cut c = iron();
    if (through) h = most(h, need);
    const double chord = within(open * 0.0095, 0.22, 0.42), arm = chord * 0.72, floor_ = within(open * 0.012, 0.30, 0.5), bottom = -0.42, top = bottom + h; const bool rail = s->w->is == ROAD_RAIL;
    for (size_t k = 0; k < n; k++) {
        const double a = open * (double)k + (k ? 0.06 : 0.), b = open * (double)(k + 1) - (k + 1 < n ? 0.06 : 0.); const size_t panels = upper_n(many_of(round((b - a) / (h * 0.95) / 2.)) * 2, 4); const double p = (b - a) / (double)panels;
        for (int side = -1; side < 2; side += 2) {
            const double y = e * side;
            for (size_t i = 0; i < panels; i++) {
                const double x = a + p * (double)i;
                bar(s, R_IRON, d3(x + 5e-4, y, bottom), d3(x + p - 5e-4, y, bottom), chord * 0.8, chord, &c);
                // Up to the middle and down again: what leans out carries, and what stands holds it.
                const bool up = i % 2 == 0;
                bar(s, R_IRON, d3(x, y, up ? bottom : top), d3(x + p, y, up ? top : bottom), (i == 0 || i + 1 == panels ? chord : arm) * 0.8, i == 0 || i + 1 == panels ? chord : arm, &c);
                if (i && i + 1 < panels) bar(s, R_IRON, d3(x + 5e-4, y, top), d3(x + p - 5e-4, y, top), chord * 0.8, chord, &c);
                if (i && s->level < 3) bar(s, R_IRON, d3(x, y, bottom), d3(x, y, top), arm * 0.5, arm * 0.7, &c);
            }
            // Plates where they meet, and their rivets.
            if (s->level < 2) for (size_t i = 0; i <= panels; i++) for (int z = 0; z < 2; z++) {
                if (z && (i == 0 || i == panels)) continue;
                const double x = a + p * (double)i, at = z ? top : bottom, w = chord * 1.55, t = chord * 0.40 + 0.022;
                for (int f = -1; f < 2; f += 2) {
                    const double y0 = y + t * f; const D2s plate = D2S(d2(x - w, at - chord * 0.55), d2(x + w, at - chord * 0.55), d2(x + w, at + chord * (z ? 0.55 : 0.9)), d2(x + w * 0.55, at + chord * (z ? 0.55 : 1.7)), d2(x - w * 0.55, at + chord * (z ? 0.55 : 1.7)), d2(x - w, at + chord * (z ? 0.55 : 0.9)));
                    site_slab(s->q, R_IRON, &plate, 1, y0 - 0.011, y0 + 0.011, (Map){site_along, &s->on});
                    if (!s->level) for (int r = -3; r <= 3; r++) for (int v = 0; v < 2; v++) { const double rx = x + w * 0.28 * r, rz = at + chord * (v ? 0.36 : -0.36); site_block(s->q, R_IRON, d3(rx - 0.017, y0 + (f > 0 ? 0.01 : -0.027), rz - 0.017), d3(rx + 0.017, y0 + (f > 0 ? 0.027 : -0.01), rz + 0.017), &c, (Map){site_along, &s->on}); }
                }
            }
        }
        for (size_t i = 0; i <= panels; i++) {
            const double x = a + p * (double)i;
            bar(s, R_IRON, d3(x, -e, bottom - floor_ * 0.3), d3(x, e, bottom - floor_ * 0.3), floor_ * 0.45, floor_, &c);
            if (through && i && i < panels) {
                bar(s, R_IRON, d3(x, -e, top), d3(x, e, top), arm * 0.7, arm, &c);
                if (i + 1 < panels && s->level < 2) for (int f = -1; f < 2; f += 2) bar(s, R_IRON, d3(x, -e * f, top), d3(x + p, e * f, top), arm * 0.35, arm * 0.35, &c);
            }
        }
        for (int i = -2; i <= 2; i++) if (!rail || i == 1 || i == -1) bar(s, R_IRON, d3(a, rail ? 0.7535 * i : s->d * 0.45 * i, bottom - 0.02), d3(b, rail ? 0.7535 * i : s->d * 0.45 * i, bottom - 0.02), 0.16, 0.30, &c);
        if (!rail) drawn(s, R_CONCRETE, D2S(d2(-s->d - 0.05, -0.24), d2(s->d + 0.05, -0.24), d2(s->d + 0.05, -0.03), d2(-s->d - 0.05, -0.03)), a, b, s->level > 1 ? 8. : 3.);
    }
    footed(s, e + 0.35, 0.42 + floor_ * 0.8);
    for (size_t i = 1; i < n; i++) pier(s, open * (double)i, e + 0.2, bottom - floor_ * 0.8);
}

void road_bridge(Site *q, const RoadWay *way, RoadSpan span) {
    const Span_ s = {q, way, {way, (double)span.from, false}, (double)(span.to - span.from), road_deck(way), q->w.level};
    if (s.l < 0.5) return;
    switch (way->bridge) { case ROAD_STONE: arched(&s); return; case ROAD_WOOD: trestle(&s); return; case ROAD_BEAM: slabbed(&s); return; case ROAD_TRUSS: trussed(&s); return; default: return; }
}
