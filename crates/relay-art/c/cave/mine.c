// What holds a mine up and what goes in and out of it: sets of two legs and a cap with boards over them, rails on sleepers, plates where ways cross,
// a buffer before each face, lanterns.
#include <float.h>
#include "cave/cave.h"
#include "world/ground.h"

enum { WOOD_, IRON_, GLASS_, FLAME_, PARTS_ };
/// Where something is put: a place and the way its x, y and z go.
typedef struct { D3 at, x, y, z; } Seat_;
static D3 seated(const void *of, D3 p) { const Seat_ *s = of; return dadd(dadd(s->at, dmul(s->x, p.c[0])), dadd(dmul(s->y, p.c[1]), dmul(s->z, p.c[2]))); }
static D3 big(V3 p) { return d3((double)p.c[0], (double)p.c[1], (double)p.c[2]); }
static D3 crossed(D3 a, D3 b) { return d3(a.c[1] * b.c[2] - a.c[2] * b.c[1], a.c[2] * b.c[0] - a.c[0] * b.c[2], a.c[0] * b.c[1] - a.c[1] * b.c[0]); }
/// From one place to another: z along it, x as level as can be.
static Seat_ between(D3 a, D3 b, double turn) {
    const D3 z = dway(dsub(b, a)), side = fabs(z.c[2]) > 0.9 ? dway(crossed(d3(cos(turn), sin(turn), 0.), z)) : dway(crossed(d3(0., 0., 1.), z));
    return (Seat_){a, side, crossed(z, side), z};
}

/// One set: where it stands, the way through it, half how wide it is between its legs, how high under its cap.
typedef struct { D3 at, on, side; double half, high; uint32_t seed; bool first, lamp, left; size_t way, bead; } Set_;
LIST(Set_, Sets);
/// Where a side way leaves another.
typedef struct { D3 at; double turn; } Plate;
LIST(Plate, Plates);
typedef struct { Sets sets; Plates plates; } Works_;
static D3 way_at(const Bead *b, size_t i, size_t n) { const V3 a = b[i ? i - 1 : i].at, c = b[i + 1 < n ? i + 1 : i].at; return dway(d3((double)(c.c[0] - a.c[0]), (double)(c.c[1] - a.c[1]), 0.)); }
/// Whether it lies in a room or where another way crosses.
static bool crossing(const CavernPlan *p, size_t way, V3 at, float more) {
    for (size_t i = 0; i < p->rooms.n; i++) if (len(sub(at, p->rooms.p[i].at)) < p->rooms.p[i].r * 1.02f + more) return true;
    for (size_t w = 0; w < p->ways.n; w++) if (w != way) for (size_t i = 0; i < p->ways.p[w].n; i++) { const Bead *b = &p->beads.p[p->ways.p[w].first + i]; if (len(sub(b->at, at)) < b->half + more) return true; }
    return false;
}
static Works_ planned(Mem *m, const CavernPlan *p, const RCave *c) {
    Works_ o = {0};
    for (size_t w = 0; w < p->ways.n; w++) {
        const CavernWay *way = &p->ways.p[w]; const Bead *b = p->beads.p + way->first; const size_t from = way->from ? 14 : 0, to = way->n - (way->to ? 14 : 0); float next = -FLT_MAX, lamp = (float)c->lamps * 0.35f; size_t many = 0;
        for (int e = 0; e < 2; e++) {
            if (e ? way->to : way->from) continue;
            const Bead *end = &b[e ? to - 1 : from]; const D3 on = way_at(b, e ? to - 1 : from, way->n);
            for (size_t k = 0; k < w; k++) for (size_t i = 0; i < p->ways.p[k].n; i++) if (len(sub(p->beads.p[p->ways.p[k].first + i].at, end->at)) < 0.4f) { PUSH(m, o.plates, (Plate){big(p->beads.p[p->ways.p[k].first + i].at), atan2(on.c[1], on.c[0])}); k = w; break; }
        }
        for (size_t i = from; i < to && c->props > 0.; i++) {
            if (b[i].run < next || crossing(p, w, b[i].at, 0.45f)) continue;
            const uint32_t h = noise_hash((int32_t)w, (int32_t)many, 5, p->seed); const bool lit = c->lamps > 0. && b[i].run >= lamp;
            const double tilt = ((double)noise_unit(h) - 0.5) * 0.10; const D3 on = frame_turned(way_at(b, i, way->n), d3(0., 0., 1.), tilt);
            PUSH(m, o.sets, (Set_){big(b[i].at), on, d3(-on.c[1], on.c[0], 0.), mostf(b[i].half * 0.80f, 0.70f), (double)b[i].high * 0.90, h, many == 0, lit, many % 2, w, i});
            if (lit) lamp = b[i].run + (float)c->lamps;
            next = b[i].run + (float)c->props * (0.85f + 0.3f * noise_unit(noise_hash((int32_t)w, (int32_t)many, 6, p->seed)));
            many++;
        }
    }
    return o;
}

// ---- how each is built
typedef struct { double s; } Knot;
static double knotted(const void *of, double a, size_t row) { const Knot *k = of; return 1. + 0.10 * noise3(cos(a) * 0.9 + k->s, sin(a) * 0.9, (double)row * 0.75, 31) + 0.05 * noise3(cos(a) * 3.2 + k->s, sin(a) * 3.2, (double)row * 0.2, 32); }
/// A trunk with its bark off from one place to another, sawn at both ends.
static void trunk(Works *w, D3 a, D3 b, double r, uint32_t seed) {
    Mem *m = w->m; const double l = dlen(dsub(b, a)); const size_t rows = (size_t[]){7, 4, 2, 1}[lower_n(w->level, 3)]; D2s prof = D2S(d2(0., 0.), d2(r * 1.03, 0.)); const Knot k = {(double)(seed & 1023) * 0.37}; const Seat_ s = between(a, b, (double)(seed & 63) * 0.1);
    for (size_t i = 1; i < rows; i++) PUSH(m, prof, d2(r * (1.03 - 0.09 * (double)i / (double)rows), l * (double)i / (double)rows));
    PUSH(m, prof, d2(r * 0.94, l)); PUSH(m, prof, d2(0., l));
    mason_turned(w, WOOD_, prof, (size_t[]){12, 8, 6, 4}[lower_n(w->level, 3)], (Swell){knotted, &k}, MAP(seated, s));
}
static void board(Works *w, D3 a, D3 b, double wide, double thick, double turn) {
    const double l = dlen(dsub(b, a)); Seat_ s = between(a, b, 0.); const D3 x = frame_turned(s.x, s.z, turn), y = frame_turned(s.y, s.z, turn); const Cut c = {.bevel = 0.006, .rough = 0.004, .grain = 2, .knock = 0.12};
    s.x = x; s.y = y;
    mason_block(w, WOOD_, d3(-wide / 2., -thick / 2., 0.), d3(wide / 2., thick / 2., l), &c, MAP(seated, s));
}
static void lantern(Works *w, D3 at) {
    // Hung from `at`, its flame CAVERN_HOOK under it: a hook, a roof, a glass between four wires, a foot.
    const Seat_ s = {at, d3(1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}; const Map to = MAP(seated, s); Mem *m = w->m; const size_t seg = (size_t[]){14, 9, 6, 4}[lower_n(w->level, 3)];
    mason_turned(w, IRON_, D2S(d2(0., -0.02), d2(0.004, -0.02), d2(0.004, 0.09), d2(0., 0.09)), 5, (Swell){0}, to);
    mason_turned(w, IRON_, D2S(d2(0., -0.115), d2(0.062, -0.115), d2(0.066, -0.108), d2(0.040, -0.078), d2(0.036, -0.055), d2(0.040, -0.050), d2(0.030, -0.034), d2(0.010, -0.020), d2(0., -0.020)), seg, (Swell){0}, to);
    mason_turned(w, IRON_, D2S(d2(0., -0.335), d2(0.060, -0.335), d2(0.066, -0.328), d2(0.066, -0.292), d2(0.058, -0.284), d2(0.034, -0.278), d2(0., -0.278)), seg, (Swell){0}, to);
    if (w->level < 2) for (int i = 0; i < 4; i++) { const double a = TAU64 * (i + 0.5) / 4.; const Seat_ wire = {d3(at.c[0] + cos(a) * 0.055, at.c[1] + sin(a) * 0.055, at.c[2] - 0.29), d3(1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}; mason_turned(w, IRON_, D2S(d2(0., 0.), d2(0.0035, 0.), d2(0.0035, 0.18), d2(0., 0.18)), 4, (Swell){0}, MAP(seated, wire)); }
    mason_turned(w, IRON_, D2S(d2(0., -0.281), d2(0.004, -0.281), d2(0.004, -0.252), d2(0., -0.252)), 5, (Swell){0}, to);       // its wick
    mason_turned(w, GLASS_, D2S(d2(0.036, -0.281), d2(0.046, -0.24), d2(0.047, -0.17), d2(0.036, -0.112)), seg, (Swell){0}, to);
    mason_turned(w, FLAME_, D2S(d2(0., -0.262), d2(0.010, -0.250), d2(0.013, -0.232), d2(0.008, -0.205), d2(0., -0.180)), (size_t[]){8, 6, 4, 3}[lower_n(w->level, 3)], (Swell){0}, to);
}
static D3 flame_of(const Set_ *s) { const double k = s->left ? 1. : -1.; return dadd(dadd(s->at, dmul(s->side, k * s->half * 0.62)), d3(0., 0., s->high - 0.03)); }
static double legs(const Set_ *s) { return 0.085 + 0.030 * (double)noise_unit(noise_hash((int32_t)s->way, (int32_t)s->bead, 11, s->seed)); }
static void set_up(Works *w, const CavernNear *n, const Set_ *s) {
    const double r = legs(s), r2 = r * 1.12; D3 tops[2];
    for (int e = 0; e < 2; e++) {
        const double k = e ? 1. : -1.; const D3 foot = dadd(s->at, dmul(s->side, k * (s->half + 0.10))); D3 top = dadd(dadd(s->at, dmul(s->side, k * s->half)), d3(0., 0., s->high)); const float floor_ = cavern_floor(n, small(dadd(foot, d3(0., 0., 0.8))), 1.6f);
        const double z = floor_ == -FLT_MAX ? s->at.c[2] - 0.05 : (double)floor_ - 0.06;
        trunk(w, d3(foot.c[0], foot.c[1], z), top, r, s->seed + (uint32_t)e * 17);
        // A foot board where it stands.
        if (w->level < 2) { const Seat_ q = {d3(foot.c[0], foot.c[1], z + 0.055), s->side, s->on, d3(0., 0., 1.)}; const Cut c = {.bevel = 0.008, .rough = 0.006, .grain = 1, .knock = 0.2}; mason_block(w, WOOD_, d3(-r * 1.35, -r * 1.7, -0.05), d3(r * 1.35, r * 1.7, 0.03), &c, MAP(seated, q)); }
        tops[e] = top;
    }
    // The cap lies on both, notched over them, and goes on into the rock.
    const D3 a = dadd(tops[0], dadd(dmul(s->side, -0.30), d3(0., 0., r2 * 0.80))), b = dadd(tops[1], dadd(dmul(s->side, 0.30), d3(0., 0., r2 * 0.80)));
    trunk(w, a, b, r2, s->seed + 99);
    // Wedges between the cap and the roof.
    if (w->level < 2) for (int i = 0; i < 3; i++) {
        const double u = -0.62 + 0.62 * i + 0.12 * ((double)noise_unit(noise_hash((int32_t)s->bead, i, 12, s->seed)) - 0.5); const D3 on = dadd(dadd(s->at, dmul(s->side, u * s->half)), d3(0., 0., s->high + r2 * 1.75)); const float roof = cavern_roof(n, small(dadd(on, d3(0., 0., 0.02))), 1.0f);
        if (roof == FLT_MAX || (double)roof - on.c[2] < 0.03 || (double)roof - on.c[2] > 0.7) continue;
        trunk(w, dadd(on, d3(0., 0., -0.02)), d3(on.c[0], on.c[1], (double)roof + 0.06), r * 0.72, s->seed + 31 + (uint32_t)i);
    }
}
/// Boards from one cap over the next, and behind the legs, where the rock is bad.
static void lagged(Works *w, const Set_ *s, const Set_ *t) {
    const double far = dlen(dsub(t->at, s->at)), r = legs(s) * 1.12;
    if (far > 3.4 || w->level > 2) return;
    Rolls d = rolls_new(s->seed, 21); const double wide = 0.17; const size_t n = place(floor(s->half * 2. / (wide * 1.12)));
    const bool bad = NEXT(d) < 0.72;
    for (size_t i = 0; i < n; i++) {
        const double keep_ = NEXT(d), a = NEXT(d), b = NEXT(d), lift = NEXT(d), turn = NEXT(d), wd = wide * (0.8 + 0.35 * NEXT(d));
        if (keep_ > (bad ? 0.86 : 0.30)) continue;
        const double u = ((double)i + 0.5) / (double)n * 2. - 1.; const D3 up = d3(0., 0., s->high + r * 1.86 + 0.022 + lift * 0.012), up2 = d3(0., 0., t->high + legs(t) * 2.08 + 0.022 + lift * 0.012);
        board(w, dadd(dadd(s->at, up), dadd(dmul(s->side, u * s->half), dmul(s->on, -0.14 - 0.14 * a))), dadd(dadd(t->at, up2), dadd(dmul(t->side, u * t->half + (turn - 0.5) * 0.06), dmul(t->on, 0.12 + 0.12 * b))), wd, 0.032, 0.);
    }
    for (int e = 0; e < 2; e++) {
        const double k = e ? 1. : -1., much = NEXT(d);
        for (int i = 0; i < 6; i++) {
            const double keep_ = NEXT(d), z = 0.35 + 0.33 * i + 0.06 * NEXT(d), a = NEXT(d), wd = 0.15 + 0.08 * NEXT(d);
            if (much > 0.45 || keep_ > 0.8 || z > s->high - 0.15 || z > t->high - 0.15) continue;
            const double out = legs(s) + 0.022, lean = 0.10 * (1. - z / s->high);
            board(w, dadd(dadd(s->at, d3(0., 0., z)), dadd(dmul(s->side, k * (s->half + lean + out)), dmul(s->on, -0.12 - 0.1 * a))), dadd(dadd(t->at, d3(0., 0., z + 0.03 * a)), dadd(dmul(t->side, k * (t->half + lean + legs(t) + 0.022)), dmul(t->on, 0.12 + 0.1 * a))), wd, 0.030, PI64 / 2.);
        }
    }
}
static const double GAUGE = 0.60, RAIL = 0.062;
static bool plated(const Works_ *q, D3 at, double by) { for (size_t i = 0; i < q->plates.n; i++) if (dlen(dsub(q->plates.p[i].at, at)) < by) return true; return false; }
static void rail(Works *w, D3s line, double x) {
    // Its foot, its web and its head, led along the way.
    static const double S[8][2] = {{-0.028, 0.}, {0.028, 0.}, {0.028, 0.008}, {0.007, 0.014}, {0.014, 0.046}, {0.014, 0.062}, {-0.014, 0.062}, {-0.014, 0.046}}; Mem *m = w->m; const D3 up = d3(0., 0., 1.); const Frames f = curve_frames(m, line, false, &up);
    V3s *rings = (V3s *)mem_grow(m, NULL, &(size_t){0}, f.n + 1, sizeof(V3s)); Floats us = {0}, vs = {0}; static const int FEW[4] = {0, 1, 5, 6}; const size_t n = w->level > 1 ? 4 : 8;
    for (size_t i = 0; i < f.n; i++) { V3s ring = {0}; const D3 side = dway(d3(-f.p[i].t.c[1], f.p[i].t.c[0], 0.)); for (size_t k = n; k-- > 0;) { const double *s = S[n == 4 ? FEW[k] : (int)k]; PUSH(m, ring, small(dadd(dadd(f.p[i].at, dmul(side, x + s[0])), d3(0., 0., s[1])))); } rings[i] = ring; PUSH(m, us, (float)f.p[i].run); }
    for (size_t k = 0; k <= n; k++) PUSH(m, vs, (float)k * 0.025f);
    skin_rings(m, mason_part(w, IRON_), rings, f.n, us, vs, false);
    for (int e = 0; e < 2; e++) { V3s r = rings[e ? f.n - 1 : 0]; D2s flat = {0}; for (size_t c = 0; c < n; c++) { const double *s = S[n == 4 ? FEW[n - 1 - c] : (int)(n - 1 - c)]; PUSH(m, flat, d2(-s[0], s[1])); } skin_cap(m, mason_part(w, IRON_), r, flat, e); }
    mason_one(w, IRON_);
}
static double bed_at(const Bead *b) { return (double)b->at.c[2] + 0.045; }
static void railed(Works *w, const CavernPlan *p, const Works_ *q, size_t piece) {
    Mem *m = w->m;
    for (size_t v = 0; v < p->ways.n; v++) {
        const CavernWay *way = &p->ways.p[v]; const Bead *b = p->beads.p + way->first; const size_t from = way->from ? 12 : 1, to = way->n - (way->to ? 12 : 2); D3s line = {0};
        bool steep = false;
        for (size_t i = from; i + 1 < to; i++) steep |= fabsf(b[i + 1].at.c[2] - b[i].at.c[2]) > 0.22f * (b[i + 1].run - b[i].run) + 0.02f;
        if (steep || to < from + 6) continue;
        const bool blind = !way->to && !crossing(p, v, b[to].at, 0.3f); const float last = b[to - 1].run - (blind ? 1.5f : 0.f);
        for (size_t i = from; i <= to; i++) {
            const bool on = i < to && b[i].run <= last && cavern_seat(p, add(b[i].at, v3(0.f, 0.f, b[i].high * 0.4f))) == piece && !plated(q, big(b[i].at), 0.86);
            if (on) {
                // A line begins where the piece before ends, so that none is missing.
                if (!line.n && i > from && !plated(q, big(b[i - 1].at), 0.86)) PUSH(m, line, d3((double)b[i - 1].at.c[0], (double)b[i - 1].at.c[1], bed_at(&b[i - 1])));
                PUSH(m, line, d3((double)b[i].at.c[0], (double)b[i].at.c[1], bed_at(&b[i])));
                const uint32_t h = noise_hash((int32_t)v, (int32_t)i, 41, p->seed); const D3 on_ = frame_turned(way_at(b, i, way->n), d3(0., 0., 1.), ((double)noise_unit(h) - 0.5) * 0.12); const double off = ((double)noise_unit(h ^ 7) - 0.5) * 0.08, l = 0.50 + 0.08 * (double)noise_unit(h ^ 9);
                if (w->level < 3) { const Seat_ s = {d3((double)b[i].at.c[0], (double)b[i].at.c[1], bed_at(&b[i])), d3(-on_.c[1], on_.c[0], 0.), on_, d3(0., 0., 1.)}; const Cut c = {.bevel = 0.012, .rough = 0.008, .grain = 0, .knock = 0.25}; Seat_ t = s; t.y = dmul(on_, -1.); mason_block(w, WOOD_, d3(-l + off, -0.07, -0.11), d3(l + off, 0.07, 0.), &c, MAP(seated, t)); }
                if (w->level == 0) for (int e = 0; e < 4; e++) { const double x = (e & 1 ? 1. : -1.) * GAUGE / 2. + (e & 2 ? 0.036 : -0.036); const Seat_ s = {dadd(d3((double)b[i].at.c[0], (double)b[i].at.c[1], bed_at(&b[i])), dmul(d3(-on_.c[1], on_.c[0], 0.), x)), d3(1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}; mason_turned(w, IRON_, D2S(d2(0., 0.), d2(0.011, 0.), d2(0.011, 0.012), d2(0., 0.016)), 5, (Swell){0}, MAP(seated, s)); }
            } else if (line.n) {
                if (line.n > 1) for (int e = 0; e < 2; e++) rail(w, line, (e ? 0.5 : -0.5) * GAUGE);
                line = (D3s){0};
            }
        }
        // A buffer where they end: two stakes and a beam.
        size_t end = to - 1;
        while (end > from && b[end].run > last) end--;
        if (blind && cavern_seat(p, add(b[end].at, v3(0.f, 0.f, b[end].high * 0.4f))) == piece) {
            const D3 on = way_at(b, end, way->n), side = d3(-on.c[1], on.c[0], 0.), at = dadd(big(b[end].at), dmul(on, 0.30));
            for (int e = 0; e < 2; e++) { const D3 foot = dadd(at, dmul(side, (e ? 0.36 : -0.36))); trunk(w, dadd(foot, d3(0., 0., -0.1)), dadd(foot, d3(0., 0., 0.62)), 0.075, p->seed + (uint32_t)v * 3 + (uint32_t)e); board(w, dadd(foot, dadd(dmul(on, 0.55), d3(0., 0., -0.02))), dadd(foot, d3(0., 0., 0.42)), 0.12, 0.06, 0.); }
            const Seat_ s = {dadd(at, dmul(on, -0.115)), side, dmul(on, -1.), d3(0., 0., 1.)}; const Cut c = {.bevel = 0.012, .rough = 0.008, .grain = 0, .knock = 0.1};
            mason_block(w, WOOD_, d3(-0.55, -0.05, 0.28), d3(0.55, 0.05, 0.48), &c, MAP(seated, s));
        }
    }
    for (size_t i = 0; i < q->plates.n; i++) {
        const Plate *o = &q->plates.p[i];
        if (cavern_seat(p, small(dadd(o->at, d3(0., 0., 1.)))) != piece) continue;
        const Seat_ s = {dadd(o->at, d3(0., 0., 0.045 + RAIL - 0.02)), d3(cos(o->turn), sin(o->turn), 0.), d3(-sin(o->turn), cos(o->turn), 0.), d3(0., 0., 1.)}; const Cut c = {.bevel = 0.003, .rough = 0.002, .grain = 0}, wood = {.bevel = 0.012, .rough = 0.008, .grain = 0, .knock = 0.2};
        // Plates of iron on sleepers, on which a cart is turned by hand.
        for (int k = 0; k < 2; k++) mason_block(w, IRON_, d3(-0.88, k ? 0.006 : -0.88, 0.), d3(0.88, k ? 0.88 : -0.006, 0.014), &c, MAP(seated, s));
        for (int k = 0; k < 4 && w->level < 3; k++) mason_block(w, WOOD_, d3(-0.94, -0.80 + 0.49 * k, -0.15), d3(0.94, -0.66 + 0.49 * k, -0.002), &wood, MAP(seated, s));
    }
}

static bool holds(const CavernPlan *p, D3 at, size_t piece) { return cavern_seat(p, small(dadd(at, d3(0., 0., 1.)))) == piece; }
uint32_t cavern_timbered(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, V3s *lamps, V3s *ways) {
    uint32_t o = 0;
    if (!p->mine) return 0;
    const Works_ q = planned(m, p, c);
    for (size_t i = 0; i < q.sets.n; i++) if (holds(p, q.sets.p[i].at, piece)) {
        o |= 1u << CAVERN_WOOD;
        if (q.sets.p[i].lamp) { PUSH(m, *lamps, small(dadd(flame_of(&q.sets.p[i]), d3(0., 0., -CAVERN_HOOK)))); PUSH(m, *ways, small(q.sets.p[i].on)); }
    }
    if (c->rails) for (uint8_t part = CAVERN_WOOD; part <= CAVERN_IRON; part++) if (cavern_timber(m, p, c, piece, part, 2).at.n) o |= 1u << part;
    return o;
}
Mesh cavern_timber(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, uint8_t part, uint8_t level) {
    Works w = mason_new(m, (uint64_t)p->seed ^ piece * 7919, 0x317E, level, PARTS_); V3 lo, hi;
    // One lantern by itself, from its hook, which hangs wherever there is one: an engine has it once, and its light with it.
    if (recipe_is(c->what, "lantern")) { lantern(&w, d3(0., 0., 0.)); return mason_lent(&w, (size_t)(part - CAVERN_WOOD)); }
    const Works_ q = planned(m, p, c);
    if (cavern_box(p, piece, &lo, &hi)) {
        const V3 pad = v3(3.f, 3.f, 3.f); const CavernNear n = cavern_near(m, p, sub(lo, pad), add(hi, pad));
        for (size_t i = 0; i < q.sets.n; i++) {
            const Set_ *s = &q.sets.p[i];
            if (!holds(p, s->at, piece)) continue;
            set_up(&w, &n, s);
            if (i + 1 < q.sets.n && q.sets.p[i + 1].way == s->way) lagged(&w, s, s + 1);
        }
        if (c->rails) railed(&w, p, &q, piece);
    }
    return mason_lent(&w, (size_t)(part - CAVERN_WOOD));
}
