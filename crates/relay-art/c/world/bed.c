// What lies on the ground in beds and hangs from edges: flowers, cushions of moss, fallen leaves, a fallen trunk, vines, dead roots. The
// C of src/world/bed.rs.
#include "world/ground.h"
#include "world/tree.h"

static const double FEWER[4][2] = {{1., 1.}, {0.5, 1.45}, {0.2, 2.3}, {0.08, 3.6}};
static void draw(Rolls *d, double *b, int n) { for (int i = 0; i < n; i++) b[i] = rolls_next(d); }
static size_t rank_of(uint8_t level) { return lower_n(level, 3); }
static Floats steps_of(Mem *m, double long_, size_t n) { Floats l = {0}; for (size_t i = 0; i <= n; i++) PUSH(m, l, (float)(long_ * (double)i / (double)n)); return l; }

/// How thick a stick is at a share of its length, and how much wind moves its end.
typedef struct { double (*r)(const void *of, double t); const void *of; float wind; } Stick;
/// A round stick along places, thinner to its end.
static void stick(Mem *m, Skin *k, D3s p, Stick s, size_t seg) {
    Frames line = curve_frames(m, p, false, NULL); size_t n = line.n - 1, first = k->p.n; V3Rows rings = {0}; Floats us = {0};
    if (line.n < 2) return;
    Floats vs = steps_of(m, TAU64 * s.r(s.of, 0.), seg);
    for (size_t i = 0; i <= n; i++) {
        const Frame *f = &line.p[i]; double r = s.r(s.of, (double)i / (double)n); V3s ring = v3s_of(m, seg);
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg; ring.p[j] = small(dadd(f->at, dadd(dmul(f->x, cos(a) * r), dmul(f->y, sin(a) * r)))); }
        PUSH(m, rings, ring);
        PUSH(m, us, (float)f->run);
    }
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    floats_to(m, &k->wind, first, 0.f);
    for (size_t i = 0; i <= n; i++) floats_to(m, &k->wind, k->wind.n + seg, s.wind * (float)((double)i / (double)n));
}

static D3 bowed(D3 foot, D3 bow, double h, double t) { return dadd(foot, d3(bow.c[0] * t * t, bow.c[1] * t * t, h * t)); }
/// Stems out of low leaves, a flower on each, turned to the light; thick here and thin there.
static Leaves flowers(Mem *m, const RPlant *s, uint8_t part, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0xF10); Leaves l = {0}; double share = FEWER[rank_of(level)][0], larger = FEWER[rank_of(level)][1], b[9]; const D3 UP = d3(0., 0., 1.);
    for (uint32_t q = 0; q < s->n; q++) {
        double r = pow(NEXT(d), 0.6) * s->wide / 2., a = FROM(d, 0., TAU64);
        draw(&d, b, 9);
        if (b[8] > share) continue;
        D3 foot = d3(cos(a) * r, sin(a) * r, 0.); double h = s->high * (0.55 + 0.45 * b[0]) * (1. - 0.35 * square(2. * r / s->wide)), face = a + (b[1] - 0.5) * 2.; D3 bow = d3(cos(face) * h * 0.35 * b[2], sin(face) * h * 0.35 * b[2], h); float own = (float)b[3];
        if (part == 0) {
            // A stem as one narrow leaf, and the leaves about its foot and up it.
            D3 side = d3(-sin(face), cos(face), 0.); int n = level > 1 ? 2 : 5;
            for (int i = 0; i < 3; i++) { D3 p = bowed(foot, bow, h, i / 3.), to = dsub(bowed(foot, bow, h, (i + 1) / 3.), p); Laid on = {.at = p, .dir = dway(to), .up = side, .lit = UP, .wind = uv2(0.2f * (float)i, 0.2f * (float)(i + 1)), .own = own}; grove_leaf(m, &l, &on, d2(dlen(to) * 1.05, h * 0.022 * larger), 0., false, true); }
            for (int i = 0; i < n; i++) {
                double e = face + i * 2.4 + b[4], t = i < 3 ? 0.03 : 0.18 * i - 0.3, size = s->high * (0.42 - 0.05 * i) * sqrt(larger); D3 dir = dway(d3(cos(e), sin(e), 0.35 + 0.5 * b[5]));
                Laid on = {.at = bowed(foot, bow, h, t), .dir = dir, .up = dway(d3(-dir.c[0] * 0.4, -dir.c[1] * 0.4, 1.)), .lit = UP, .wind = uv2(0.1f, 0.35f), .own = fractf(own + 0.17f * (float)i)};
                grove_leaf(m, &l, &on, d2(size, size * 0.30), 0.35, false, level > 0);
            }
            continue;
        }
        // Its head: a few small flowers on short stalks.
        D3 up0 = dway(dadd(UP, dmul(d3(b[5] - 0.5, b[6] - 0.5, 0.), 1.1))); size_t heads = level > 1 ? 1 : 3 + many_of(b[7] * 3.), n = level > 1 ? 3 : 5;
        for (size_t j = 0; j < heads; j++) {
            double x_ = (double)j, e = x_ * 2.4 + b[4] * TAU64, far = j ? s->high * (0.07 + 0.05 * fract(b[6] * 7.3 + x_ * 0.37)) : 0., size = s->high * (0.055 + 0.03 * b[7]) * larger * (level > 1 ? 2.2 : 1.);
            D3 up = dway(dadd(up0, dmul(d3(cos(e), sin(e), 0.), j ? 0.7 : 0.))), top = dadd(bowed(foot, bow, h, 1. - 0.10 * x_ * b[2]), dmul(d3(cos(e), sin(e), 0.35), far)), x = frame_upright(up);
            for (size_t i = 0; i < n; i++) {
                Laid on = {.at = top, .dir = dway(dadd(frame_turned(x, up, TAU64 * (double)i / (double)n + e), dmul(up, 0.25))), .up = up, .lit = up, .wind = uv2(0.5f, 0.6f), .own = fractf(own + 0.07f * (float)i + 0.31f * (float)j)};
                grove_leaf(m, &l, &on, d2(size, size * (level > 1 ? 1.2 : 0.95)), 0.15, false, level > 0);
            }
        }
    }
    return l;
}

typedef struct { const RPlant *s; double half; D3 humps[7]; double r[7]; } Cushion;
static double cushion_ragged(const Cushion *q, double x, double y) { double w = q->s->wide; uint32_t s = (uint32_t)q->s->seed; return 0.34 * noise3(x / w * 5., y / w * 5., 0.9, s ^ 5) + 0.18 * noise3(x / w * 13., y / w * 13., 0.2, s ^ 6); }
static double cushion_high(const Cushion *c, double x, double y) {
    double o = -1.;
    for (int i = 0; i < 7; i++) { double r = c->r[i], q = (square(x - c->humps[i].c[0]) + square(y - c->humps[i].c[1])) / (r * r); o = most(o, most(1. - q, -0.4) * r / c->half); }
    return o + cushion_ragged(c, x, y) * 0.6 * least((x * x + y * y) / (c->half * c->half), 1.);
}
/// It thins out to nothing at its edge, as a skin does, and has one that goes down into what it grows on.
static double cushion_rise(const Cushion *c, double x, double y) { return c->s->high * pow(most(cushion_high(c, x, y), 0.), 0.85) * 1.05; }
static double cushion_bumpy(const Cushion *c, double x, double y) { uint32_t s = (uint32_t)c->s->seed; return 0.86 + 0.30 * noise3(x / c->half * 7., y / c->half * 7., 0.3, s) + 0.34 * noise3(x / c->half * 17., y / c->half * 17., 0.6, s ^ 9); }
/// A low cushion of short shoots, each standing off it.
static Mesh moss(Mem *m, const RPlant *s, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0x3055); Leaves l = {0}; size_t lv = rank_of(level), seg = (size_t[]){72, 36, 14, 8}[lv], rows = (size_t[]){18, 8, 4, 2}[lv]; double share = FEWER[lv][0], larger = FEWER[lv][1], half = s->wide / 2., b[5]; Cushion q = {.s = s, .half = half}; Skin k = {.soft = true}; Reals rim = {0}; V3Rows rings = {0};
    // Several humps run into one.
    for (int i = 0; i < 7; i++) { double a = FROM(d, 0., TAU64), r = i ? half * FROM(d, 0.3, 0.62) : 0.; q.humps[i] = d3(cos(a) * r, sin(a) * r, 0.); q.r[i] = half * (i ? FROM(d, 0.30, 0.48) : 0.72); }
    // What it is all made of, under its shoots.
    for (size_t j = 0; j < seg; j++) {
        double a = TAU64 * (double)j / (double)seg, far = half * 0.1;
        for (int i = 1; i <= 60; i++) { double r = half * i / 60.; if (!(cushion_high(&q, cos(a) * r, sin(a) * r) > 0.)) break; far = r; }
        PUSH(m, rim, far);
    }
    for (size_t i = 0; i < rows; i++) {
        double t = i ? 1. - (double)(i - 1) / (double)(rows - 1) : 0.96; V3s ring = v3s_of(m, seg);
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg, r = rim.p[j] * t, x = cos(a) * r, y = sin(a) * r; ring.p[j] = small(d3(x, y, i ? cushion_rise(&q, x, y) * cushion_bumpy(&q, x, y) : -s->high * 0.65)); }
        PUSH(m, rings, ring);
    }
    V3s tip = v3s_of(m, 1);
    tip.p[0] = small(d3(0., 0., cushion_rise(&q, 0., 0.)));
    PUSH(m, rings, tip);
    Floats us = steps_of(m, half, rows), vs = steps_of(m, TAU64 * half, seg);
    skin_rings(m, &k, rings.p, rings.n, us, vs, false);
    uint32_t left = s->n;
    for (uint64_t i = 0; i < (uint64_t)s->n * 4 && left; i++) {
        double r = sqrt(NEXT(d)) * half, a = FROM(d, 0., TAU64), x = cos(a) * r, y = sin(a) * r, z = cushion_high(&q, x, y), e = half * 0.05;
        if (z < 0.) continue;
        left--;
        draw(&d, b, 5);
        if (b[4] > share) continue;
        D3 n = dway(d3((cushion_high(&q, x - e, y) - cushion_high(&q, x + e, y)) * s->high, (cushion_high(&q, x, y - e) - cushion_high(&q, x, y + e)) * s->high, 2. * e));
        // Most lie nearly down: a stand of upright ones keeps the sky from itself, and is black in the shade.
        D3 dir = dway(dadd(n, dmul(d3(b[0] - 0.5, b[1] - 0.5, 0.1 * b[2]), 3.6))); double size = s->high * (0.11 + 0.10 * b[3]) * larger;
        // Hardly shorter toward its edge: small ones left what they grow on bare there, a smooth green dish.
        size = size * (0.85 + 0.15 * least(z, 0.4) / 0.4);
        Laid on = {.at = d3(x, y, cushion_rise(&q, x, y) * cushion_bumpy(&q, x, y) - size * 0.12), .dir = dir, .up = frame_upright(dir), .lit = n, .wind = uv2(0.f, 0.05f), .own = (float)b[2]};
        grove_leaf(m, &l, &on, d2(size, size * 0.45), 0.2, false, true);
    }
    // And down its edge, as far as it may be seen: on what is round or uneven that was a bare wall.
    for (uint32_t i = 0; i < s->n / 4; i++) {
        double turn = NEXT(d) * (double)seg, down = NEXT(d); size_t j = lower_n(many_of(turn), seg - 1), next = (j + 1) % seg;
        draw(&d, b, 5);
        if (b[4] > share) continue;
        double a = TAU64 * turn / (double)seg, r = rim.p[j] + (rim.p[next] - rim.p[j]) * (turn - (double)j), size = s->high * (0.10 + 0.08 * b[3]) * larger; D3 out_way = d3(cos(a), sin(a), 0.);
        D3 dir = dway(dadd(dmul(out_way, 0.55), d3((b[0] - 0.5) * 1.6, (b[1] - 0.5) * 1.6, 0.5 - 1.1 * b[2])));
        Laid on = {.at = d3(cos(a) * r * (1. - 0.04 * down), sin(a) * r * (1. - 0.04 * down), -s->high * 0.62 * down), .dir = dir, .up = frame_upright(dir), .lit = dway(dadd(out_way, d3(0., 0., 0.8))), .wind = uv2(0.f, 0.05f), .own = (float)b[2]};
        grove_leaf(m, &l, &on, d2(size, size * 0.45), 0.2, false, true);
    }
    Mesh out = skin_mesh(m, &k), more = grove_leaves_mesh(m, &l);
    mesh_add(m, &out, &more);
    return out;
}

static const D2 EGG[] = {{{0., 0.012}}, {{0.16, 0.012}}, {{0.22, 0.13}}, {{0.34, 0.25}}, {{0.50, 0.30}}, {{0.66, 0.255}}, {{0.82, 0.145}}, {{0.93, 0.05}}, {{1., 0.}}};
static const D2 OAK[] = {{{0., 0.012}}, {{0.13, 0.014}}, {{0.20, 0.09}}, {{0.28, 0.19}}, {{0.34, 0.12}}, {{0.45, 0.27}}, {{0.53, 0.155}}, {{0.65, 0.29}}, {{0.74, 0.16}}, {{0.85, 0.20}}, {{0.95, 0.12}}, {{1., 0.}}};
/// One fallen leaf from its stalk's foot along `dir`: an egg's outline or an oak's lobes, curled along it, across it and twisted.
static void curled(Mem *m, Leaves *l, D3 at, D3 dir, D3 up, D2 size, const double curl[3], bool oak, float own) {
    typedef struct { uint32_t id; V2 uv; } Spot;
    D3 side = dway(dcross(dir, up)); double long_ = size.c[0], wide_ = size.c[1], roll = curl[1]; Spot was[3] = {0}, now[3];
    for (size_t i = 0; i < (oak ? COUNT(OAK) : COUNT(EGG)); i++) {
        double t = (oak ? OAK : EGG)[i].c[0], w = (oak ? OAK : EGG)[i].c[1], q = t - 0.45;
        for (int j = 0; j < 3; j++) {
            // Its edges are higher than its middle, and so are its tip and its foot, as it dried.
            double x = j - 1., e = x * w, sn = sin(curl[2] * q), cs = cos(curl[2] * q), z = curl[0] * q * q + roll * e * e * 2.4 + 0.02 * sin(t * 23. + x * 2.) * least(w * 4., 1.), y = e * cs * (1. - 0.35 * roll * fabs(e)) * wide_, up_ = z * long_ + e * sn * wide_;
            now[j].id = skin_blown(m, &l->k, small(dadd(at, dadd(dmul(dir, long_ * q), dadd(dmul(side, y), dmul(up, up_))))), 0.03f * (float)fabs(t));
            now[j].uv = uv2((float)t, (float)(0.5 + e));
            PUSH(m, l->ways, small(dway(dadd(dmul(up, 1.), dmul(side, -x * roll * w * 2.2)))));
        }
        if (i) for (int j = 0; j < 2; j++) {
            Spot a = was[j], b = was[j + 1], c = now[j], e = now[j + 1];
            grove_tri(m, l, (uint32_t[]){a.id, e.id, b.id}, (V2[]){a.uv, e.uv, b.uv}, own);
            grove_tri(m, l, (uint32_t[]){a.id, c.id, e.id}, (V2[]){a.uv, c.uv, e.uv}, own);
        }
        memcpy(was, now, sizeof was);
    }
}
static double twig_r(const void *of, double t) { return *(const double *)of * (1. - 0.6 * t); }
/// Leaves that fell, curled as they dried, one on another; broken twigs among them. `high` is a leaf's length.
static void litter(Mem *m, const RPlant *s, uint8_t part, uint8_t level, Skin *k, Leaves *l) {
    Rolls d = rolls_new(s->seed, 0x117E); double share = FEWER[rank_of(level)][0], larger = FEWER[rank_of(level)][1], b[10];
    k->soft = true;
    for (uint32_t i = 0; i < s->n; i++) {
        draw(&d, b, 10);
        // Most in the middle, fewer and fewer out to its rim: a patch has no edge.
        double r = sqrt(-log(1. - 0.985 * b[0]) / 4.2) * s->wide / 2. * 1.15, a = TAU64 * b[1]; D3 at = d3(cos(a) * r, sin(a) * r, s->high * (0.04 + 0.16 * b[2] * most(1. - 2. * r / s->wide, 0.)));
        if (part == 0 && b[3] <= share) {
            double e = TAU64 * b[4], size = s->high * (0.7 + 0.6 * b[8]) * larger, by = level > 0 ? 1.7 : 2.9; size_t was = l->k.uv.n; D3 up = dway(d3(0.34 * (b[5] - 0.5), 0.34 * (b[6] - 0.5), 1.)), dir = dway(d3(cos(e), sin(e), 0.22 * (b[7] - 0.35)));
            // Its two sides stand up, and its tip as often as it lies.
            if (level > 0) { Laid on = {.at = at, .dir = dir, .up = up, .lit = d3(0., 0., 1.), .wind = uv2(0.f, 0.05f), .own = (float)b[8]}; grove_leaf(m, l, &on, d2(size, size * (0.42 + 0.22 * b[9])), (b[7] - 0.6) * 0.7, b[5] > 0.55, level > 1); }
            else curled(m, l, at, dir, up, d2(size, size * (0.8 + 0.4 * b[9])), (double[]){(b[7] - 0.35) * 1.1, 0.25 + 0.9 * b[2], (b[6] - 0.5) * 1.3}, s->seed % 3 == 0 || b[5] > 0.8, (float)b[8]);
            // Which of the scanned ones is on it: two of last year's to one that is new.
            LeafTile tile = leaf_fell_at(b[9] < 0.34 ? many_of(b[9] * 11.7) : 4 + many_of(b[9] * 91.) % 4);
            for (size_t j = was; j < l->k.uv.n; j++) { V2 *uv = &l->k.uv.p[j]; *uv = leaf_on(tile, 0.04 + 0.92 * (double)uv->c[0], ((double)uv->c[1] - 0.5) * by); }
        }
        if (part == 1 && i % 7 == 0 && (level < 2 || i % 21 == 0)) {
            double e = TAU64 * b[4], long_ = s->high * (1.2 + 3.2 * b[8]), bend = (b[7] - 0.5) * 0.5, thick = s->high * (0.035 + 0.05 * b[9]); D3s p = {0};
            for (int j = 0; j < 6; j++) { double t = j / 5. - 0.5; PUSH(m, p, dadd(at, d3(cos(e) * t * long_ - sin(e) * bend * t * t * long_, sin(e) * t * long_ + cos(e) * bend * t * t * long_, s->high * (0.10 + 0.10 * b[6] * sin(t * 5.))))); }
            stick(m, k, p, (Stick){twig_r, &thick, 0.f}, (size_t[]){6, 5, 4, 3}[rank_of(level)]);
        }
    }
}

/// A trunk that fell and lies along x, sunk a little, broken off at both its ends, what is left of its branches on it.
/// `high`: how thick it is; `wide`: how long. A snag is what still stands of one: its foot in the ground, broken off at `high`.
typedef struct { Mem *m; const RPlant *s; double r0, long_; bool stands, near; uint32_t seed; size_t seg; } Fallen_;
static double grain(const Fallen_ *q, double x, double y, double z, uint32_t k) { return noise3(x, y, z, q->seed ^ k); }
static D3 log_mid(const Fallen_ *q, double t) {
    double l = q->long_;
    if (q->stands) return d3((t - 0.5) * l, l * 0.05 * grain(q, t * 1.7, 0.3, 0., 1), l * 0.05 * grain(q, t * 1.7, 0.7, 0., 2));
    // It sags between what it lies on, and winds as it grew.
    return d3((t - 0.5) * l, l * 0.05 * grain(q, t * 2.2, 0.3, 0., 1), q->r0 * (0.80 + 0.24 * grain(q, t * 3.1, 0.7, 0., 2) - 0.22 * t));
}
static double log_thick(const Fallen_ *q, double t, double a) {
    // Swollen toward its foot, ribbed along, here and there a knot, each a swelling where a branch was.
    double c = cos(a), s = sin(a), r0 = q->r0, l = q->long_, foot = exp(-t * l / (r0 * 2.2)), rib = grain(q, c * 2.1, s * 2.1, t * l / r0 * 0.10, 3);
    if (q->stands) foot = foot * (1.2 + 1.1 * most(cos(a * 4. + (double)q->s->seed), -0.2));
    double knot = most(grain(q, c * 1.9 + 7., s * 1.9, t * l / r0 * 0.55, 8) - 0.42, 0.) * 0.8;
    double r = r0 * (1.06 - (q->stands ? 0.12 : 0.42) * t + foot * (0.18 + 0.30 * most(rib, 0.))) * (1. + 0.10 * rib + knot + 0.035 * grain(q, c * 5., s * 5., t * l / r0 * 0.5, 4));
    if (!q->near) return r;
    double bare = within(grain(q, c * r0 * 2.6, s * r0 * 2.6, t * l * 1.1, 9) * 9. - 2.6, 0., 1.), deep = 0.012 + 0.030 * least(r0, 1.);
    return r - bare * deep * 1.1 + deep * (1. - bare * 0.85) * grove_ribs(c * r, s * r, t * l, r, q->seed);
}
/// It broke, and was not sawn: splinters along its grain, longest at one side.
static double log_end(const Fallen_ *q, double a, bool tail) {
    uint32_t k = tail ? 5 : 6; double c = cos(a), s = sin(a), e;
    if (q->stands && tail) return 0.;
    e = grain(q, c * 3.2, s * 3.2, 0., k) + 0.7 * grain(q, c * 9., s * 9., 0.4, k);
    e = q->r0 * (0.55 * e + 0.45 * cos(a - (double)k)) / q->long_;
    return q->stands ? e * 1.5 + 0.10 * q->r0 / q->long_ : e;
}
/// What stands is what lies, set on its foot, a little of it in the ground.
static D3 log_up(const Fallen_ *q, D3 p) { return q->stands ? d3(p.c[1], p.c[2], p.c[0] + q->long_ * 0.5 - q->r0 * 0.12) : p; }
static V3 log_at(const Fallen_ *q, double t, double a, double much) { D3 c = log_mid(q, t); double r = log_thick(q, within(t, 0., 1.), a) * much; return small(log_up(q, d3(c.c[0], c.c[1] + cos(a) * r, c.c[2] + sin(a) * r))); }

/// The stub of a branch that broke: its line, where it leaves the trunk, how long and thick it is.
typedef struct { const Fallen_ *q; Frames line; D3 on; double skin, r, reach, whole, w, lean; size_t many; } Stub;
/// How far each side of it goes on past its end, and what is left of its bark.
static double stub_torn(const Stub *b, double a) { return b->r * (0.9 * grain(b->q, cos(a) * 2.6 + b->w, sin(a) * 2.6, 0.3, 14) + 0.5 * grain(b->q, cos(a) * 7. + b->w, sin(a) * 7., 0.9, 15) + 0.55 * cos(a - b->lean)); }
/// Its rings lie close together where it leaves the trunk.
static double stub_along(const Stub *b, double x) { return (b->skin - b->r * 0.5 + (b->whole - b->skin + b->r * 0.5) * pow(x, 1.7)) / b->whole; }
static double stub_wide(const Stub *b, double x, double a) {
    double q = stub_along(b, x), past = most(q * b->whole - b->skin + b->r * 0.15, 0.), c = cos(a), s = sin(a), z = q * b->whole / b->r;
    return b->r * (1.05 - 0.3 * q + 1.0 * exp(-past / (b->r * 0.5))) * (1. + 0.16 * grain(b->q, c * 1.6 + b->w, s * 1.6, z * 0.5, 12) + 0.07 * grain(b->q, c * 4.6 + b->w, s * 4.6, z * 0.4, 13));
}
/// `turn`, `k`, `into`: how far along each side goes on there.
static V3s stub_ring(const Stub *b, size_t f, double much, double turn, double k, double into) {
    const Fallen_ *q = b->q; V3s o = v3s_of(q->m, b->many); const Frame *l = &AT(b->line, f); size_t last = b->line.n - 1; static const double ON[4] = {0.90, 0.985, 1.01, 1.05}, HOLD[5] = {1., 0.92, 0.6, 0.25, 0.};
    for (size_t j = 0; j < b->many; j++) {
        double a = TAU64 * (double)j / (double)b->many, r = stub_wide(b, (double)f / (double)last, a) * much; D3 p = dadd(dadd(l->at, dadd(dmul(l->x, cos(a) * r), dmul(l->y, sin(a) * r))), dmul(b->on, stub_torn(b, a + turn) * k - into));
        // Its foot lies on the trunk, whichever way that bends under it.
        double t = p.c[0] / q->long_ + 0.5; D3 c = log_mid(q, t);
        double y = p.c[1] - c.c[1], z = p.c[2] - c.c[2], far = most(hypot(y, z), 1e-9), there = log_thick(q, within(t, 0., 1.), atan2(z, y)) * ON[lower_n(f, 3)], by = 1. + (there / far - 1.) * HOLD[lower_n(f, 4)];
        o.p[j] = small(log_up(q, d3(p.c[0], c.c[1] + y * by, c.c[2] + z * by)));
    }
    return o;
}
static double eased_in(double x) { x = within(x / 0.14, 0., 1.); return x * x * (3. - 2. * x); }
static Skin trunk(Mem *m, const RPlant *s, uint8_t part, uint8_t level) {
    Rolls d = rolls_new(s->seed, 0x106); Skin k = {.soft = true}; size_t lv = rank_of(level); bool stands = IS(s->kind, "snag"); Fallen_ q = {.m = m, .s = s, .stands = stands, .r0 = stands ? s->wide / 2. : s->high / 2., .long_ = stands ? s->high : s->wide, .seed = (uint32_t)s->seed}; double r0 = q.r0, long_ = q.long_;
    // Near by its bark is ribs and clefts, and it lies in plates that have come off here and there.
    q.near = level == 0 && r0 > 0.12;
    size_t seg = q.near ? within_n(many_of(TAU64 * r0 / 0.034), 56, 200) : (size_t[]){56, 28, 14, 8}[lv], steps = q.near ? within_n(many_of(long_ / 0.07), 44, 220) : (size_t[]){44, 24, 12, 6}[lv];
    Floats vs = steps_of(m, TAU64 * r0, seg);
    if (part == 0) {
        V3Rows rings = {0};
        for (size_t i = 0; i <= steps; i++) {
            double t = (double)i / (double)steps, low = most(1. - t * long_ / (r0 * 3.), 0.), top = most(1. - (1. - t) * long_ / (r0 * 3.), 0.); V3s ring = v3s_of(m, seg);
            for (size_t j = 0; j < seg; j++) { double a = -TAU64 * (double)j / (double)seg; ring.p[j] = log_at(&q, t + log_end(&q, a, true) * low + log_end(&q, a, false) * top, a, 1.); }
            PUSH(m, rings, ring);
        }
        skin_rings(m, &k, rings.p, rings.n, steps_of(m, long_, steps), vs, false);
    } else for (int e = stands ? 1 : 0; e < 2; e++) {
        // Broken wood: splinters as thick as a finger or an arm, each torn off at a length of its own, about a face that leans as its rim does. What
        // stands is rotten out in its middle. (A smooth funnel in twelve folds is what a paper cup looks like.)
        const bool tail = !e; const size_t in = (size_t[]){16, 8, 4, 3}[lv]; const double t0 = tail ? 0. : 1., out_ = (tail ? -1. : 1.) * r0 / long_, rot = stands ? 0.75 : 0.16; V3Rows rings = {0}; Floats us = {0}; V3s tip = v3s_of(m, 1);
        for (size_t i = 0; i <= in; i++) {
            // Its rim is the bark's.
            const double far = 1. - (double)i / (double)(in + 1), own = eased_in(1. - far); V3s ring = i < in ? v3s_of(m, seg) : tip;
            for (size_t j = 0; j < ring.n; j++) {
                const double a = -TAU64 * (double)j / (double)seg, x = i < in ? cos(a) * far : 0., y = i < in ? sin(a) * far : 0.;
                const float w = lv ? 0.34f : 0.15f; const Celled c = noise_cell(v3((float)x / w, (float)y / w, tail ? 3.5f : 8.5f), q.seed ^ 0x5B1); const Celled f = noise_cell(v3((float)x / (w * 0.4f), (float)y / (w * 0.4f), 5.5f), q.seed ^ 0x5B2);
                const double torn = 0.45 * (x * cos(tail ? 5. : 6.) + y * sin(tail ? 5. : 6.)) + 0.50 * ((double)noise_unit(c.own) - 0.55) + (lv ? 0. : 0.14 * ((double)noise_unit(f.own) - 0.5)) - rot * (1. - far * far) * (0.8 + 0.5 * grain(&q, x * 2., y * 2., 0.6, 7));
                const V3 p = log_at(&q, t0 + log_end(&q, a, tail) * (1. - own) + out_ * torn * own, a, i < in ? far : 0.);
                // The face of one end goes the way its loops turn, and that of the other against it.
                ring.p[tail && i < in ? seg - 1 - j : j] = p;
            }
            PUSH(m, rings, ring);
            PUSH(m, us, (float)((1. - far) * r0));
        }
        skin_rings(m, &k, rings.p, rings.n, us, vs, false);
    }
    // Stubs of branches that broke, crooked as they grew: most are short. The bark goes over from the trunk to each in a collar, and it
    // ends in splinters round broken wood.
    enum { RINGS = 14 };
    for (uint32_t i = 0; i < s->n; i++) {
        double t = ((double)i + FROM(d, 0.15, 0.85)) / (double)s->n * 0.8 + 0.15, a = FROM(d, 0.1, 0.9) * (stands ? TAU64 : TAU64 / 2.); D3 out = dway(d3(FROM(d, 0.1, 0.7), cos(a), sin(a)));
        Stub b = {.q = &q, .many = (size_t[]){26, 12, 6, 4}[lv], .w = (double)i * 3.7}; double square_ = hypot(out.c[1], out.c[2]);
        b.reach = r0 * (0.30 + 1.4 * raised(NEXT(d), 3));
        b.r = r0 * FROM(d, 0.10, 0.24);
        double deep = least(log_thick(&q, t, a) * 0.72, r0 * 0.6); D3 from = dadd(log_mid(&q, t), dmul(out, deep / square_)); D3s p = {0};
        b.skin = (log_thick(&q, t, a) - deep) / square_;
        b.whole = b.skin + b.r * 0.6 + b.reach;
        for (int j = 0; j <= RINGS; j++) {
            double e = stub_along(&b, j / 14.), by = b.reach * e * 0.42; D3 bent = d3(by * grain(&q, e * 1.9 + b.w, 0.2 + 0., 0.6, 11), by * grain(&q, e * 1.9 + b.w, 0.2 + 1., 0.6, 11), by * grain(&q, e * 1.9 + b.w, 0.2 + 2., 0.6, 11));
            PUSH(m, p, dadd(dadd(dadd(from, dmul(out, b.whole * e)), d3(0.25 * b.reach * e * e, 0., 0.15 * b.reach * e * e)), bent));
        }
        b.line = curve_frames(m, p, false, NULL);
        if (b.line.n < 2) continue;
        size_t last = b.line.n - 1; Floats vs_ = steps_of(m, TAU64 * b.r, b.many), us = {0}; V3Rows rings = {0};
        b.on = dway(dadd(b.line.p[last].at, dmul(b.line.p[last - 1].at, -1.)));
        b.lean = FROM(d, 0., TAU64);
        if (part == 0) for (size_t f = 0; f <= last; f++) { PUSH(m, rings, stub_ring(&b, f, 1., 0., square(most(((double)f / (double)last - 0.55) / 0.45, 0.)), 0.)); PUSH(m, us, (float)b.line.p[f].run); }
        else {
            static const double IN[3][3] = {{0.82, 0.55, 0.10}, {0.5, 0.75, 0.22}, {0.22, 0.3, 0.16}}; V3s tip = v3s_of(m, 1);
            PUSH(m, rings, stub_ring(&b, last, 1., 0., 1., 0.));
            if (lv < 2) for (int j = 0; j < 3; j++) PUSH(m, rings, stub_ring(&b, last, IN[j][0], 0.7 * (1. - IN[j][0]), IN[j][1], IN[j][2] * b.r));
            tip.p[0] = small(log_up(&q, dadd(b.line.p[last].at, dmul(b.on, -0.1 * b.r))));
            PUSH(m, rings, tip);
            for (size_t j = 0; j < rings.n; j++) PUSH(m, us, (float)((double)j * 0.3 * b.r));
        }
        skin_rings(m, &k, rings.p, rings.n, us, vs_, false);
    }
    return k;
}

typedef struct { D3 from; double long_, r; bool first; } Strand;
LIST(Strand, Strands);
typedef struct { bool dead; float wild; uint32_t seed; double r; } Strung;
static double strung(const Strung *q, double t, uint32_t k) { return (double)noise_smooth(v3((float)(t * (q->dead ? 3.4 : 2.2)) + q->wild, 0.4f, 0.8f), q->seed ^ k, (Wrap){0}); }
static double strung_r(const void *of, double t) { const Strung *q = of; return q->r * pow(1. - t * 0.92, 0.7) * (1. + (q->dead ? 0.22 * strung(q, t * 3., 3) : 0.)); }
/// Strands that come over an edge at the origin, along x, and hang down its face, which looks to -y.
static void hangs(Mem *m, const RPlant *s, uint8_t part, uint8_t level, Skin *k, Leaves *l) {
    Rolls d = rolls_new(s->seed, 0x4A6); size_t lv = rank_of(level); double share = FEWER[lv][0], larger = FEWER[lv][1], b[6]; bool dead = IS(s->kind, "rootfall"); Strands todo = {0};
    k->soft = true;
    for (uint32_t i = 0; i < s->n; i++) {
        double x = (((double)i + 0.5) / (double)s->n - 0.5 + FROM(d, -0.03, 0.03)) * s->wide; Strand o = {.first = true};
        // They come over an edge in bunches, with the stone between.
        if (!dead) x = x + 0.10 * s->wide * noise3(x / s->wide * 5., 0.3, 0.9, (uint32_t)s->seed ^ 3) * 1.6;
        o.from = d3(x, s->wide * FROM(d, 0.05, 0.22), 0.);
        o.long_ = s->high * FROM(d, 0.35, 1.) * (1. - 0.4 * square(2. * x / s->wide));
        o.r = dead ? s->high * FROM(d, 0.005, 0.016) : s->high * FROM(d, 0.0016, 0.0045);
        PUSH(m, todo, o);
    }
    while (todo.n) {
        Strand o = todo.p[--todo.n]; size_t steps = dead ? 26 : 18; Strung q = {.dead = dead, .wild = (float)FROM(d, 0., 100.), .seed = (uint32_t)s->seed}; D3s p = {0}; double off = -(o.r * 2.2 + s->high * 0.012), long_ = o.long_, sway = dead ? 0.75 : 0.28;
        PUSH(m, p, o.from);
        // To the edge and over its lip, a hand off the stone.
        if (o.first) {
            for (int j = 0; j < 2; j++) { double t = j ? 0.95 : 0.5; PUSH(m, p, d3(o.from.c[0] + 0.1 * s->wide * 0.3 * strung(&q, t, 5), o.from.c[1] * (1. - t), o.r * 0.9)); }
            PUSH(m, p, d3(o.from.c[0] + 0.03 * s->wide * strung(&q, 1., 5), off * 0.75, -o.r * 0.3));
        }
        size_t head = p.n - 1;
        for (size_t i = head; i < head + steps; i++) { double t = (double)(i + 1 - head) / (double)steps; D3 at = p.p[i], dir = dway(d3(strung(&q, t, 1) * sway, strung(&q, t, 2) * sway * 0.45 + within((off * 1.6 - at.c[1]) / (s->high * 0.05), -1., 1.) * 0.5, -1.)); PUSH(m, p, dadd(at, dmul(dir, long_ / (double)steps))); }
        bool kept = NEXT(d) < most(share, 0.3);
        q.r = o.r * sqrt(larger);
        if (part == 0 && kept && (level < 2 || dead)) stick(m, k, p, (Stick){strung_r, &q, dead ? 0.10f : 0.7f}, dead ? (size_t[]){9, 6, 4, 3}[lv] : 3);
        if (dead) {
            if (o.r > s->high * 0.004) for (int j = 0; j < 2; j++) { size_t i = head + 3 + many_of(NEXT(d) * 14.); double more = long_ * FROM(d, 0.2, 0.5), r = o.r * FROM(d, 0.35, 0.6); PUSH(m, todo, ((Strand){AT(p, i), more, r, false})); }
            continue;
        }
        // Now and then one forks.
        if (o.first && NEXT(d) < 0.7) for (size_t j = 1 + rolls_below(&d, 2); j--;) { size_t i = head + 2 + rolls_below(&d, 10); double more = long_ * FROM(d, 0.2, 0.55); PUSH(m, todo, ((Strand){AT(p, i), more, o.r * 0.6, false})); }
        size_t count = many_of(long_ / most(s->high * 0.013, 0.022));
        for (size_t i = 0; i < count; i++) {
            draw(&d, b, 6);
            if (part == 0 || b[5] > share) continue;
            double t = ((double)i + b[0]) / (double)count, x = t * (double)steps, a = (double)i * 2.4 + b[1]; size_t j = head + lower_n(many_of(x), steps - 1); D3 at = dbetween(AT(p, j), AT(p, j + 1), x - floor(x));
            // Out from the face, and down. Large where it is old, small and light at its young end.
            D3 dir = dway(d3(cos(a) * 0.9, -0.55 - 0.4 * fabs(sin(a)), -0.55 + 0.5 * b[2])); double size = (0.045 + 0.085 * b[3] * b[3]) * (1.2 - 0.65 * t) * pow(s->high / 3., 0.35) * larger;
            // On a stalk, off the string they hang on.
            Laid on = {.at = dadd(at, dmul(dir, size * 0.45)), .dir = dir, .up = dway(dadd(dcross(dir, dcross(d3(0., -0.3, 1.), dir)), d3(0., 0., 0.2))), .lit = dway(d3(dir.c[0] * 0.4, -0.8, 0.5)), .wind = uv2(0.4f + 0.5f * (float)t, 0.6f + 0.4f * (float)t), .own = (float)(0.15 + 0.5 * b[4] + 0.35 * t)};
            if (level > 0) grove_leaf(m, l, &on, d2(size, size * 0.72), 0.3, false, true);
            else foliage_broad(m, l, &on, d2(size, size * 0.86), (double[]){0.10 + 0.5 * b[1], 0.7 * (b[2] - 0.35), 0.8 * (b[0] - 0.5)}, foliage_heart, 7);
        }
    }
}

bool bed_is(Text kind) { static const char *const KINDS[] = {"flowers", "moss", "litter", "log", "snag", "vines", "rootfall"}; for (size_t i = 0; i < COUNT(KINDS); i++) if (IS(kind, KINDS[i])) return true; return false; }
Mesh bed_mesh(Mem *m, const RPlant *s, uint8_t part, uint8_t level) {
    Text kind = s->kind; Skin k = {0}; Leaves l = {0}; bool leaves = true;
    if (IS(kind, "moss")) return moss(m, s, level);
    if (IS(kind, "flowers")) l = flowers(m, s, part, level);
    else if (IS(kind, "litter")) { litter(m, s, part, level, &k, &l); leaves = part == 0; }
    else if (IS(kind, "log") || IS(kind, "snag")) { k = trunk(m, s, part, level); leaves = false; }
    else { hangs(m, s, part, level, &k, &l); leaves = part != 0 || !k.tris.n; }
    return leaves ? grove_leaves_mesh(m, &l) : skin_mesh(m, &k);
}
