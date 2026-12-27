// A piece of meadow: what grows there grows together. Low broad blades, long thin ones that fall over, leaves close to the ground, and
// over them dry stalks with their seeds on. The C of src/world/meadow.rs.
#include "world/tree.h"

static const struct { double share, larger; size_t steps; } FEWER[4] = {{1., 1., 4}, {0.5, 1.7, 3}, {0.22, 2.8, 2}, {0.1, 4.5, 1}};
typedef struct { double c[4]; } Tuft;
/// Where the next stands and how high; `close`: how likely in a tussock.
typedef struct { Rolls d; double wide_; Tuft tufts[7]; } Turf;
static D3 spot(Turf *q, double close) {
    double a = FROM(q->d, 0., TAU64), r = sqrt(NEXT(q->d)); bool in = NEXT(q->d) < close;
    if (!in) return d3(cos(a) * r * q->wide_, sin(a) * r * q->wide_, 0.8 * (1.1 - 0.45 * r));
    const double *k = q->tufts[many_of(NEXT(q->d) * 7.) % 7].c;
    return d3(k[0] + cos(a) * r * k[2], k[1] + sin(a) * r * k[2], k[3]);
}
static void draw(Turf *q, double *b, int n) { for (int i = 0; i < n; i++) b[i] = NEXT(q->d); }
/// `part` 0: what is green, 1: what is dry.
Leaves meadow_leaves(Mem *m, const RPlant *s, uint8_t part, uint8_t level) {
    size_t lv = lower_n(level, 3), steps = FEWER[lv].steps; double share = FEWER[lv].share, larger = FEWER[lv].larger, b[6]; Leaves l = {0};
    // Tussocks: it stands thicker in some places than in others.
    Turf q = {.d = rolls_new(s->seed, 0x3EAD + (uint64_t)part), .wide_ = s->wide / 2.}; Rolls t = rolls_new(s->seed, 0x3EAC); const D3 UP = d3(0., 0., 1.);
    for (int i = 0; i < 7; i++) {
        double a = FROM(t, 0., TAU64), r = sqrt(NEXT(t)) * 0.8, *k = q.tufts[i].c;
        k[0] = cos(a) * r * q.wide_; k[1] = sin(a) * r * q.wide_;
        k[2] = FROM(t, 0.12, 0.34) * q.wide_;
        k[3] = FROM(t, 0.65, 1.1);
    }
    if (part == 0) {
        for (uint32_t i = 0; i < s->n; i++) {
            D3 at = spot(&q, 0.84), foot = d3(at.c[0], at.c[1], 0.);
            draw(&q, b, 6);
            if (b[5] > share) continue;
            double face = b[0] * TAU64, high = s->high * at.c[2];
            // Fine ones, as high as the stalks and bent by their own weight.
            if (i % 9 <= 2) plant_blade(m, &l, foot, face, 0.15 + 0.35 * b[1], high * (0.55 + 0.35 * b[2]), s->high * 0.010 * larger, 0.45 + 0.8 * b[3], steps, (float)b[4]);
            // A leaf or two lying almost flat.
            else if (i % 9 == 3) {
                double size = s->high * (0.10 + 0.13 * b[2]) * sqrt(larger); Laid on = {.at = dadd(foot, d3(0., 0., -0.004)), .dir = dway(d3(cos(face), sin(face), 0.10 + 0.32 * b[1])), .up = UP, .lit = UP, .wind = uv2(0.f, 0.25f), .own = (float)b[4]};
                grove_leaf(m, &l, &on, d2(size, size * 0.42), 0.35, false, level > 0);
            } else plant_blade(m, &l, foot, face, 0.10 + 0.5 * b[1], high * (0.22 + 0.34 * b[2]), s->high * 0.020 * larger, 0.25 + 0.7 * b[3], steps, (float)b[4]);
        }
        return l;
    }
    // Last year's, laid flat between the living: what a tuft stands in, and why its foot is not seen.
    for (uint32_t i = 0; i < s->n / 3; i++) {
        D3 at = spot(&q, 0.92);
        draw(&q, b, 5);
        if (b[4] > share && i > 1) continue;
        plant_blade(m, &l, d3(at.c[0], at.c[1], 0.), b[0] * TAU64, 1.1 + 0.9 * b[1], s->high * (0.24 + 0.26 * b[2]), s->high * 0.014 * larger, 1.2 + 0.9 * b[3], lower_n(steps, 2), fractf((float)i * 0.618f));
    }
    for (uint32_t i = 0; i < (s->n / 7 > 3 ? s->n / 7 : 3); i++) {
        D3 at = spot(&q, 0.7), foot = d3(at.c[0], at.c[1], 0.);
        draw(&q, b, 6);
        if (b[5] > least(share * 1.5, 1.) && i > 1) continue;
        double face = b[0] * TAU64, high = s->high * at.c[2] * (0.72 + 0.36 * b[2]), lean = 0.05 + 0.22 * b[1], bow = 0.10 + 0.35 * b[3]; float own = (float)b[4];
        if (i % 4 == 3) { plant_blade(m, &l, foot, face, lean + 0.2, high * 0.55, s->high * 0.014 * larger, bow + 0.7, steps, own); continue; }
        plant_blade(m, &l, foot, face, lean, high, s->high * 0.0075 * larger, bow, steps, own);
        if (level > 2) continue;
        // Its seeds: a plume, short husks round its upper part, all of them hanging one way.
        D3 out = d3(cos(face), sin(face), 0.); int n = (int[]){22, 12, 6}[level];
        for (int j = 0; j < n; j++) {
            double u = (j + 0.5) / n, a = j * 2.399963 + face, size = high * (0.050 + 0.020 * NEXT(q.d)) * (1.15 - 0.6 * u) * (double[]){1., 1.4, 2.1}[level], t_ = 0.74 + 0.26 * u, e = lean * t_ + bow * t_ * t_;
            Laid on = {.at = dadd(foot, dadd(dmul(out, high * e * 0.75), d3(0., 0., high * t_ * most(1. - 0.34 * square(e / 1.2), 0.1)))), .dir = dway(d3(cos(a) * 0.45 + out.c[0] * 0.5, sin(a) * 0.45 + out.c[1] * 0.5, 0.75 - 0.5 * u)), .up = UP, .lit = UP, .wind = uv2(0.7f, 1.f), .own = own};
            grove_leaf(m, &l, &on, d2(size, size * 0.26), 0.3, false, true);
        }
    }
    return l;
}
