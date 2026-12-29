// A castle: laid stone, oak, iron and slate.
#include "kit/in.h"
#include "world/props.h"

enum { STONE, MORTAR, SLATE, WOOD, IRON, GLASS };
static const Laid WALL = {.stone = STONE, .mortar = MORTAR, .course = 0.335, .longest = 0.92, .skirt = 0.20};
static const Laid UP = {.stone = STONE, .mortar = MORTAR, .course = 0.29, .longest = 0.80, .skirt = 0.};      // a parapet
static double parapet(const Bench *b) { return least(b->t * 0.58, 0.42); }

static Hole window(Bench *b) { return stone_hole(b, &WALL, (Hole){b->c / 2., least(1.05, b->c * 0.3), b->h * 0.27, b->h * 0.50, true}, b->h); }
static Hole slit(Bench *b, double x) { return stone_hole(b, &WALL, (Hole){x, 0.17, b->h * 0.30, b->h * 0.37, false}, b->h); }
static Hole door(Bench *b) { return stone_hole(b, &WALL, (Hole){b->c / 2., least(1.45, b->c * 0.42), 0., least(2.55, b->h * 0.72), true}, b->h); }
static Hole arch(Bench *b) { double w = least(b->c * 0.64, b->c - 2. * b->t - 0.16); return stone_hole(b, &WALL, (Hole){b->c / 2., w, 0., most(b->h * 0.84, w / 2. + 0.6), true}, b->h); }
static void walled(Bench *b, double long_, const Hole *o) { Stretch s = {0., long_, b->h, {0}, true, true}; if (o) PUSH(b->w.m, s.holes, *o); stone_wall(b, &WALL, &s); }

bool snug_castle_hinge(Bench *b, D3 *at) { Hole o = door(b); *at = d3(o.x - o.w / 2. + 0.015, b->t * 0.42, 0.012); return true; }
bool snug_castle_hole(Bench *b, Hole *o) {
    switch (b->is) { case P_WINDOW: case P_PANE: *o = window(b); return true; case P_WINDOW2: *o = slit(b, b->c / 2.); return true; case P_DOOR: *o = door(b); return true; case P_ARCH: *o = arch(b); return true; default: return false; }
}

/// Lead and glass between a mullion and the jambs, and two bars before them.
static void glazed(Bench *b, const Hole *o) {
    Works *w = &b->w; Mem *m = w->m; double half = o->w / 2., spring = o->z + o->h - half, y = b->t * 0.56; size_t seg = (size_t[]){16, 8, 4, 4}[lower_n(w->level, 3)];
    D2s v = D2S(d2(o->x - half, o->z), d2(o->x + half, o->z));
    for (size_t i = 0; i <= seg; i++) { double t = PI64 * (double)i / (double)seg; PUSH(m, v, d2(o->x + half * cos(t), spring + half * sin(t))); }
    snug_seed(b, 0x20, ITS_OWN);
    if (b->is == P_PANE) { mason_slab(w, GLASS, &v, 1, y, y + 0.006, FLAT_); return; }
    if (w->level >= 2) return;
    Hew k = {0.022, 0.002, 0., 2, 0, 2};
    snug_block(b, STONE, d3(o->x - 0.055, y - 0.07, o->z), d3(o->x + 0.055, y + 0.075, spring + half + 0.02), k, FLAT_);
    // The leads: diamonds, cut to the arch by where they meet it.
    double by = 0.155, r = 0.0045;
    for (int way = -1; way < 2; way += 2) for (int i = -20; i < 40; i++) {
        D3s line = {0}; double z0 = o->z + by * 2. * (double)i; bool in = false; D2 a = d2(0., 0.), e = a;
        for (int k_ = 0; k_ <= 60; k_++) {
            double x = -half + o->w * k_ / 60., z = z0 + 1.35 * (way > 0 ? x + half : half - x); bool ok = z > o->z && (z < spring || x * x + square(z - spring) < half * half);
            if (ok && !in) { a = d2(x, z); in = true; }
            if (ok) e = d2(x, z);
        }
        if (!in || hypot(e.c[0] - a.c[0], e.c[1] - a.c[1]) < 0.03) continue;
        PUSH(m, line, d3(o->x + a.c[0], y - 0.001, a.c[1])); PUSH(m, line, d3(o->x + e.c[0], y - 0.001, e.c[1]));
        snug_bar(b, IRON, line, r, 4);
    }
    for (double z = o->z + 0.34; z < spring + half * 0.6; z += 0.40) {
        double reach = z < spring ? half : sqrt(most(half * half - square(z - spring), 0.)); D3s line = {0};
        PUSH(m, line, d3(o->x - reach, y + 0.11, z)); PUSH(m, line, d3(o->x + reach, y + 0.11, z));
        snug_bar(b, IRON, line, 0.011, 8);
    }
    for (double x = -half + half / 2.; x < half; x += half / 1.) { D3s line = {0}; PUSH(m, line, d3(o->x + x, y + 0.13, o->z)); PUSH(m, line, d3(o->x + x, y + 0.13, spring + sqrt(most(half * half - x * x, 0.)))); snug_bar(b, IRON, line, 0.011, 8); }
}

// ---- a string of dressed stone along the wall's outer face. Nothing of it lies level: at an inner corner two of them pass through each other.
static D2s string(Bench *b, double y, double out, double z0, double high) { Mem *m = b->w.m; return D2S(d2(y - 0.05, z0 + 0.01), d2(y + out * 0.35, z0), d2(y + out * 0.55, z0 + high * 0.30), d2(y + out, z0 + high * 0.42), d2(y + out - 0.006, z0 + high * 0.72), d2(y - 0.05, z0 + high)); }
static void strung(Bench *b, D2s line, double x0, double x1, double by, double first) {
    for (double x = x0 + first; x < x1; x += by) { uint64_t k = (uint64_t)round((x - x0) / by + 1.) % (uint64_t)most(round((x1 - x0) / by), 1.); snug_seed(b, 0x900 + k, SHARED); snug_draw(b, STONE, line, x + 0.0025, x + by - 0.0025, true, FLAT_); }
}
static D3 crossed(const void *of, D3 p) { (void)of; return d3(p.c[1], p.c[0], p.c[2]); }
/// The same line round an outer corner, mitred.
static void strung_round(Bench *b, D2s line, double far) {
    for (int e = 0; e < 2; e++) { const Mark a = snug_mark(b); snug_seed(b, 0x980, ITS_OWN); snug_draw(b, STONE, line, 0., far, false, e ? (Map){crossed, NULL} : FLAT_); snug_cut(b, &a, e ? d3(-0.70710678118654752, 0.70710678118654752, 0.) : d3(0.70710678118654752, -0.70710678118654752, 0.), 0.); }
}

// ---- the top of a wall
static double low_(const Bench *b) { (void)b; return 0.72; }
/// Dressed stones one on another, seen from all sides.
static void pier(Bench *b, D2 lo, D2 hi, double z0, double z1, double course, uint64_t id) {
    size_t n = upper_n(many_of(round((z1 - z0) / course)), 1); Hew h = {0.012 + 0.006 * b->age, 0.004, 0., 2, 0, -1};
    if (b->w.level >= 2) n = 1;
    for (size_t j = 0; j < n; j++) {
        double a = z0 + (z1 - z0) * (double)j / (double)n, e = z0 + (z1 - z0) * (double)(j + 1) / (double)n; int k = j % 2 ? 0 : 1;
        bool two = hi.c[k] - lo.c[k] > 0.45 && b->w.level < 2;
        snug_seed(b, id + j, ITS_OWN);
        double cut = lo.c[k] + (hi.c[k] - lo.c[k]) * (two ? FROM(b->w.d, 0.42, 0.58) : 1.);
        for (int i = 0; i < 1 + two; i++) {
            D3 p = d3(lo.c[0], lo.c[1], a + 0.003), q = d3(hi.c[0], hi.c[1], e - 0.003);
            if (two && !i) q.c[k] = cut - 0.004; else if (two) p.c[k] = cut + 0.004;
            snug_block(b, STONE, p, q, h, FLAT_);
        }
    }
}
static D2s gabled(Bench *b, double y0, double y1, double z0, double z1) { Mem *m = b->w.m; double y = (y0 + y1) / 2.; return D2S(d2(y0 - 0.045, z0), d2(y1 + 0.045, z0), d2(y1 + 0.045, z0 + 0.07), d2(y + 0.03, z1), d2(y - 0.03, z1), d2(y0 - 0.045, z0 + 0.07)); }
static void coped(Bench *b, double x0, double x1, double y0, double y1, double z, double high) { snug_draw(b, STONE, gabled(b, y0, y1, z, z + high), x0, x1, true, FLAT_); }
static void battlement(Bench *b, double long_) {
    double deep = parapet(b), at = b->t - deep, t = b->t, low = low_(b), wide = most(least(b->c * 0.27, 1.15), 0.5); size_t many = upper_n(many_of(round(long_ / 2.)), 1); const Mark from = snug_mark(b);
    // A low wall, laid as the others are, on the outer half of the one below.
    b->t = deep;
    stone_wall(b, &UP, &(Stretch){0., long_, low, {0}, true, true});
    b->t = t;
    snug_shift(b, &from, d3(0., at, 0.));
    for (size_t i = 0; i < many; i++) {
        double x = long_ * ((double)i + 0.5) / (double)many;
        pier(b, d2(x - wide / 2., at - 0.004), d2(x + wide / 2., t + 0.004), low, low + 0.86, 0.30, 0x700 + i * 16);
        snug_seed(b, 0x7f0 + i, ITS_OWN);
        coped(b, x - wide / 2. - 0.05, x + wide / 2. + 0.05, at, t, low + 0.86, 0.24);
    }
    // Sills between them, across the joints too.
    if (b->w.level < 2) for (size_t i = 0; i <= many; i++) {
        double x = long_ * (double)i / (double)many, half = long_ / (double)many / 2. - wide / 2. - 0.004;
        snug_seed(b, i == 0 || i == many ? 0x7e0 : 0x7e0 + i, SHARED);
        snug_draw(b, STONE, gabled(b, at, t, low - 0.004, low + 0.12), x - half, x + half, true, FLAT_);
    }
    // The walk behind it, and what the wall below ends with.
    size_t n = upper_n(many_of(round(long_ / 0.9)), 1); double by = long_ / (double)n;
    for (size_t i = 0; i <= n; i++) { snug_seed(b, i == 0 || i == n ? 0x7a0 : 0x7a0 + i, SHARED); snug_block(b, STONE, d3(by * ((double)i - 0.5) + 0.004, -0.02, -0.035), d3(by * ((double)i + 0.5) - 0.004, at + 0.02, 0.030), (Hew){0.01, 0.003, 0., 2, Z0 | Y1, 0}, FLAT_); }
    strung(b, string(b, t, 0.11, -0.10, 0.22), 0., long_, long_ / most(round(long_), 1.), -long_ / most(round(long_), 1.) / 2.);
    snug_between(b, &from, 0, 0., long_);
}

// ---- a pillar
static void pillar(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; double r = b->t * 0.46, h = b->h, foot = 0.34, head = 0.42; size_t n = upper_n(many_of(round((h - foot - head) / 0.62)), 1), seg = 20;
    Hew k = {0.016, 0.003, 0., 1, 0, 2};
    snug_seed(b, 1, ITS_OWN);
    snug_block(b, STONE, d3(-r * 1.55, -r * 1.55, -0.01), d3(r * 1.55, r * 1.55, foot * 0.45), k, FLAT_);
    if (w->level >= 2) {
        mason_turned(w, STONE, D2S(d2(r * 1.4, foot * 0.45), d2(r, foot), d2(r, h - head), d2(r * 1.46, h - head * 0.36)), 8, (Swell){0}, FLAT_);
        snug_block(b, STONE, d3(-r * 1.55, -r * 1.55, h - head * 0.36), d3(r * 1.55, r * 1.55, h + 0.004), k, FLAT_);
        return;
    }
    D2s base = D2S(d2(0., foot * 0.45), d2(r * 1.42, foot * 0.45), d2(r * 1.46, foot * 0.55), d2(r * 1.40, foot * 0.68), d2(r * 1.20, foot * 0.76), d2(r * 1.24, foot * 0.88), d2(r * 1.05, foot), d2(0., foot));
    mason_turned(w, STONE, base, seg, (Swell){0}, FLAT_);
    for (size_t i = 0; i < n; i++) {
        double a = foot + (h - foot - head) * (double)i / (double)n, e = foot + (h - foot - head) * (double)(i + 1) / (double)n;
        snug_seed(b, 0x30 + i, ITS_OWN);
        D2s drum = D2S(d2(0., a + 0.002), d2(r - 0.010, a + 0.002), d2(r, a + 0.012), d2(r * 1.002, (a + e) / 2.), d2(r, e - 0.012), d2(r - 0.010, e - 0.002), d2(0., e - 0.002));
        mason_turned(w, STONE, drum, seg, (Swell){0}, FLAT_);
    }
    double z = h - head;
    D2s cap = D2S(d2(0., z), d2(r * 1.02, z), d2(r * 1.10, z + 0.03), d2(r * 1.02, z + 0.06), d2(r * 1.06, z + head * 0.35), d2(r * 1.24, z + head * 0.55), d2(r * 1.46, z + head * 0.66), d2(0., z + head * 0.66));
    snug_seed(b, 2, ITS_OWN);
    mason_turned(w, STONE, cap, seg, (Swell){0}, FLAT_);
    snug_block(b, STONE, d3(-r * 1.55, -r * 1.55, z + head * 0.64), d3(r * 1.55, r * 1.55, h + 0.004), k, FLAT_);
}

// ---- floors and stairs
static void floored(Bench *b) {
    const Mark from = snug_mark(b); double d = snug_deep(b->s); size_t rows = upper_n(many_of(round(b->c / 0.62)), 1), beams = upper_n(many_of(round(b->c / 0.95)), 1);
    if (b->w.level >= 2) { snug_slab(b, STONE, -d * 0.55, 0.); snug_slab(b, WOOD, -d, -d * 0.55 - 0.002); return; }
    snug_slab(b, MORTAR, -0.10, -0.012);
    snug_boards(b, STONE, 0, rows, -0.05, 0., 0.010, 1.15, (Hew){0.007 + 0.006 * b->age, 0.0022, 0., 2, Z0, 0}, 0x40);
    snug_boards(b, WOOD, 0, upper_n(many_of(round(b->c / 0.26)), 1), -0.135, -0.10, 0.006, b->c, (Hew){0.004, 0.0015, 0., 1, Z1, 0}, 0x41);
    snug_beams(b, WOOD, 1, beams, 0.20, -d, -0.13, (Hew){0.016, 0.004, 0., 5, Z1, 0}, 0x42);
    snug_between(b, &from, 0, 0., b->c); snug_between(b, &from, 1, 0., b->c);
}
static void stairs(Bench *b) {
    Mem *m = b->w.m; size_t n = snug_steps(b->s), many = upper_n(many_of(round(b->c / 1.3)), 1); double run = (double)snug_run(b->s) * b->c, tread = run / (double)n, rise = b->h / (double)n, thick = 0.30, x0 = 0.30, x1 = b->c - 0.30, slope = rise / tread;
    // What carries them, seen from below and from its sides.
    snug_seed(b, 1, ITS_OWN);
    snug_draw(b, STONE, D2S(d2(0., -0.03), d2((thick - 0.03) / slope, -0.03), d2(run, b->h - thick), d2(run, b->h - 0.02), d2(run - 0.02, b->h - rise - 0.01), d2(tread, -0.01)), 0.02, b->c - 0.02, true, FLAT_);
    for (size_t i = 0; i < n; i++) {
        double z = rise * (double)i, y = tread * (double)i, a = x0; size_t of = b->w.level ? 1 : many;
        for (size_t k = 0; k < of; k++) {
            snug_seed(b, 0x100 + i * 8 + k, ITS_OWN);
            double e = k + 1 == of ? x1 : x0 + (x1 - x0) * ((double)(k + 1) + FROM(b->w.d, -0.22, 0.22)) / (double)of;
            snug_block(b, STONE, d3(a + 0.002, y - (i ? 0.025 : 0.), z + 0.003), d3(e - 0.002, y + tread + (i + 1 < n ? 0.02 : 0.), z + rise), (Hew){0.012 + 0.01 * b->age, 0.0025, 0., 4, i ? Z0 : 0, 0}, FLAT_);
            a = e;
        }
    }
    // A low wall on each side: large blocks laid up the slope, and a coping.
    for (int e = 0; e < 2; e++) {
        double p = e ? x1 : 0.02, q = e ? b->c - 0.02 : x0; size_t parts = b->w.level >= 2 ? 1 : upper_n(many_of(round(run / 0.9)), 1);
        for (size_t i = 0; i < parts; i++) {
            double y0 = run * (double)i / (double)parts + 0.002, y1 = run * (double)(i + 1) / (double)parts - 0.002, top = 0.62;
            snug_seed(b, 0x800 + i * 4 + (size_t)e, ITS_OWN);
            snug_draw(b, STONE, D2S(d2(y0, most(y0 * slope - rise - 0.02, 0.)), d2(y1, y1 * slope - rise - 0.02), d2(y1, y1 * slope + top), d2(y0, y0 * slope + top)), p, q, true, FLAT_);
        }
        snug_seed(b, 0x8f0 + (size_t)e, ITS_OWN);
        double z = 0.62, mid = (p + q) / 2.;
        for (size_t i = 0; i < parts; i++) {
            double y0 = run * (double)i / (double)parts + 0.002, y1 = run * (double)(i + 1) / (double)parts - 0.002; const D2 o[6] = {{{p - 0.03 * (e ? 1. : 0.), 0.}}, {{q + 0.03 * (e ? 0. : 1.), 0.}}, {{q + 0.03 * (e ? 0. : 1.), 0.06}}, {{mid + 0.03, 0.13}}, {{mid - 0.03, 0.13}}, {{p - 0.03 * (e ? 1. : 0.), 0.06}}};
            Skin *k = mason_part(&b->w, STONE); size_t from = k->tris.n; uint32_t id[2][6];
            for (int s = 0; s < 2; s++) for (int j = 0; j < 6; j++) { double y = s ? y1 : y0; id[s][j] = skin_point(m, k, small(d3(o[j].c[0], y, y * slope + z + o[j].c[1]))); }
            for (int j = 0; j < 6; j++) { int j1 = (j + 1) % 6; float u0 = (float)j * 0.07f, u1 = u0 + 0.07f, v0 = (float)y0, v1 = (float)y1; skin_quad(m, k, (uint32_t[]){id[0][j], id[1][j], id[1][j1], id[0][j1]}, (V2[]){uv2(v0, u0), uv2(v1, u0), uv2(v1, u1), uv2(v0, u1)}); }
            for (int s = 0; s < 2; s++) for (int j = 1; j < 5; j++) { int j1 = s ? j : j + 1, j2 = s ? j + 1 : j; skin_tri(m, k, (uint32_t[]){id[s][0], id[s][j2], id[s][j1]}, (V2[]){uv2(0.f, 0.f), uv2((float)o[j2].c[0], (float)o[j2].c[1]), uv2((float)o[j1].c[0], (float)o[j1].c[1])}); }
            mason_settle(&b->w, STONE, from, d3(mid, y0, y0 * slope + z), FLAT_);
        }
    }
    snug_fascia(b, STONE, run, b->h, true);
}
/// A stone rail along the rim of a floor: its top is a low ridge.
static const double RAIL_AT = -0.15, RAIL_HIGH = 0.98;
static void railing(Bench *b, double x0, double x1) {
    Mem *m = b->w.m; double y = RAIL_AT, high = RAIL_HIGH;
    snug_seed(b, 0x10, SHARED);
    snug_draw(b, STONE, D2S(d2(y - 0.13, -0.004), d2(y + 0.12, -0.004), d2(y + 0.12, 0.09), d2(y, 0.13), d2(y - 0.13, 0.09)), x0, x1, true, FLAT_);
    snug_draw(b, STONE, D2S(d2(y - 0.085, high - 0.15), d2(y + 0.085, high - 0.15), d2(y + 0.13, high - 0.09), d2(y + 0.12, high - 0.03), d2(y, high), d2(y - 0.12, high - 0.03), d2(y - 0.13, high - 0.09)), x0, x1, true, FLAT_);
}
/// Where two rails meet: what is left of each up to a pier.
static void rail_post(Bench *b) {
    double a = RAIL_AT, r = 0.115;
    for (int e = 0; e < 2; e++) { const Mark from = snug_mark(b); railing(b, a, 0.003); if (e) snug_swap(b, &from); }
    snug_seed(b, 1, ITS_OWN);
    snug_block(b, STONE, d3(a - r - 0.03, a - r - 0.03, -0.004), d3(a + r + 0.025, a + r + 0.025, 0.16), (Hew){0.012, 0.002, 0., 1, Z0, 2}, FLAT_);
    snug_block(b, STONE, d3(a - r, a - r, 0.15), d3(a + r, a + r, RAIL_HIGH - 0.02), (Hew){0.012, 0.002, 0., 2, Z0 | Z1, 2}, FLAT_);
    snug_block(b, STONE, d3(a - r - 0.035, a - r - 0.035, RAIL_HIGH - 0.03), d3(a + r + 0.03, a + r + 0.03, RAIL_HIGH + 0.05), (Hew){0.012, 0.002, 0., 1, 0, 2}, FLAT_);
    snug_hipped(b, STONE, d2(a - r - 0.01, a - r - 0.01), d2(a + r + 0.01, a + r + 0.01), RAIL_HIGH + 0.05, 0.02, 0.09);
}
static void rail(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; double y = RAIL_AT, high = RAIL_HIGH; size_t n = upper_n(many_of(round(b->c / 0.34)), 1);
    railing(b, 0., b->c);
    if (w->level >= 2) n = upper_n(n / 3, 1);
    double r = 0.062, z0 = 0.10, z1 = high - 0.14;
    for (size_t i = 0; i < n; i++) {
        double x = b->c * ((double)i + 0.5) / (double)n, h = z1 - z0;
        D2s p = D2S(d2(r, z0), d2(r, z0 + 0.05), d2(r * 0.72, z0 + 0.07), d2(r * 0.95, z0 + h * 0.25), d2(r * 1.02, z0 + h * 0.36), d2(r * 0.60, z0 + h * 0.62), d2(r * 0.52, z0 + h * 0.78), d2(r * 0.8, z1 - 0.07), d2(r, z1 - 0.05), d2(r, z1));
        snug_seed(b, 0x20 + i, ITS_OWN);
        const Mark a = snug_mark(b); D3 by = d3(x, y, 0.);
        if (w->level >= 2) snug_block(b, STONE, d3(-r * 0.8, -r * 0.8, z0), d3(r * 0.8, r * 0.8, z1), (Hew){.bare = Z0 | Z1, .along = 2}, FLAT_);
        else mason_turned(w, STONE, p, 12, (Swell){0}, FLAT_);
        snug_shift(b, &a, by);
    }
    snug_fascia(b, STONE, 0., 0., false);
}
/// The leaf of a door, its hinge at the origin: oak boards, iron straps, a ring.
static void leaf(Bench *b) {
    Works *w = &b->w; Mem *m = w->m; Hole o = door(b); double wide = o.w - 0.03, half = wide / 2., spring = o.h - o.w / 2., t = 0.075; size_t n = upper_n(many_of(round(wide / 0.19)), 2);
    const Mark from = snug_mark(b);
    for (size_t i = 0; i < n; i++) {
        double a = wide * (double)i / (double)n, e = wide * (double)(i + 1) / (double)n, mid = (a + e) / 2. - half;
        double top = spring + sqrt(most(half * half - square(fabs(mid) > (e - a) / 2. ? fabs(mid) - (e - a) / 2. : 0.), 0.));
        snug_seed(b, 0x10 + i, ITS_OWN);
        snug_block(b, WOOD, d3(a + 0.002, 0., 0.008), d3(e - 0.002, t, top), (Hew){0.005, 0.0015, 0., 4, 0, 2}, FLAT_);
    }
    // Its round head.
    if (w->level < 2) for (size_t i = 0; i < 14; i++) { double a = PI64 * ((double)i + 0.5) / 14., r = half - 0.004; snug_cut(b, &from, d3(cos(a), 0., sin(a) + 0.), half * cos(a) + (spring) * sin(a) + r * cos(HALF_PI / 14.)); }
    Hew iron = {0.003, 0.001, 0., 6, 0, 0};
    for (int i = 0; i < 2; i++) {
        double z = i ? spring - 0.10 : 0.34; snug_seed(b, 0x40 + (size_t)i, ITS_OWN);
        for (int f = 0; f < 2; f++) { double y = f ? t : -0.009; snug_block(b, IRON, d3(0.0, y, z - 0.032), d3(wide * 0.84, y + 0.009, z + 0.032), iron, FLAT_); }
        if (w->level) continue;
        for (double x = 0.08; x < wide * 0.8; x += 0.17) for (int f = 0; f < 2; f++) wares_nail(w, IRON, d3(x, f ? t + 0.009 : -0.009, z), d3(0., f ? 1. : -1., 0.), 0.012);
        D3s pin = {0}; PUSH(m, pin, d3(0.004, -0.018, z - 0.06)); PUSH(m, pin, d3(0.004, -0.018, z + 0.06)); snug_bar(b, IRON, pin, 0.017, 10);
    }
    if (w->level < 2) for (int f = 0; f < 2; f++) {
        D3s ring = {0}; double y = f ? t + 0.022 : -0.022;
        for (int i = 0; i <= 16; i++) { double a = TAU64 * i / 16.; PUSH(m, ring, d3(wide * 0.86 + 0.055 * sin(a), y, 1.02 + 0.055 * cos(a))); }
        snug_bar(b, IRON, ring, 0.0075, 8);
        wares_nail(w, IRON, d3(wide * 0.86, f ? t : 0., 1.075), d3(0., f ? 1. : -1., 0.), 0.030);
    }
}

// ---- its roof
static void gable(Bench *b, double high, int side) { (void)side; stone_wall(b, &WALL, &(Stretch){0., b->c, high, {0}, true, true}); }
static const Slope ROOF = {.tile = SLATE, .wood = WOOD, .wall = STONE, .metal = IRON, .kind = 0, .over = 0.34, .gable = gable};

bool snug_castle_make(Bench *b) {
    double arc = snug_arc(b); Hole o;
    switch (b->is) {
        case P_WALL: case P_WALL2: walled(b, b->c, NULL); return true;
        case P_WINDOW: o = window(b); walled(b, b->c, &o); glazed(b, &o); return true;
        case P_WINDOW2: o = slit(b, b->c / 2.); walled(b, b->c, &o); return true;
        case P_DOOR: o = door(b); walled(b, b->c, &o); return true;
        case P_ARCH: o = arch(b); walled(b, b->c, &o); return true;
        case P_ROUND: { o = slit(b, arc / 2.); const Mark a = snug_mark(b); walled(b, arc, &o); snug_aslant(b); snug_round(b, &a); return true; }
        case P_CORNER_OUT: stone_out(b, &WALL, b->h); return true;
        case P_CORNER_IN: stone_in(b, &WALL, b->h); return true;
        case P_END_LEFT: case P_END_RIGHT: stone_end(b, &WALL, b->is == P_END_LEFT); return true;
        case P_PILLAR: pillar(b); return true;
        case P_FLOOR: case P_FLOOR2: floored(b); return true;
        case P_FLOOR_ROUND: case P_FLOOR_ROUND_E: case P_FLOOR_ROUND_S: case P_FLOOR_ROUND_W: floored(b); snug_quarter(b, NULL); return true;
        case P_STAIRS: stairs(b); return true;
        case P_RAIL: rail(b); return true;
        case P_RAIL_POST: rail_post(b); return true;
        case P_TRIM: case P_TRIM_ROUND: {
            double l = b->is == P_TRIM ? b->c : arc, by = l / most(round(l / 1.), 1.); const Mark a = snug_mark(b);
            strung(b, string(b, b->t, 0.13, 0., 0.26), 0., l, by, -by / 2.); snug_between(b, &a, 0, 0., l);
            if (b->is == P_TRIM_ROUND) snug_round(b, &a);
            return true;
        }
        case P_TRIM_OUT: strung_round(b, string(b, b->t, 0.13, 0., 0.26), b->t + 0.13); return true;
        case P_TOP: battlement(b, b->c); return true;
        case P_TOP_ROUND: { const Mark a = snug_mark(b); battlement(b, arc); snug_round(b, &a); return true; }
        case P_TOP_OUT: case P_TOP_IN: {
            double t = b->t, top = low_(b) + 1.16; bool out = b->is == P_TOP_OUT;
            pier(b, d2(-0.05, -0.05), d2(t + 0.05, t + 0.05), out ? 0.10 : -0.03, top, 0.30, 0x700);
            snug_seed(b, 0x7f0, ITS_OWN);
            snug_hipped(b, STONE, d2(-0.09, -0.09), d2(t + 0.09, t + 0.09), top, 0.09, 0.42);
            if (!out) { snug_seed(b, 0x7f1, ITS_OWN); snug_block(b, STONE, d3(-0.055, -0.055, -0.125), d3(t + 0.135, t + 0.135, 0.13), (Hew){0.014, 0.003, 0., 2, 0, 0}, FLAT_); }
            if (out) { strung_round(b, string(b, t, 0.11, -0.10, 0.22), t + 0.11); snug_block(b, STONE, d3(0.004, 0.004, -0.035), d3(t - 0.01, t - 0.01, 0.11), (Hew){.along = 0}, FLAT_); }
            return true;
        }
        case P_LEAF: leaf(b); return true;
        case P_PANE: o = window(b); glazed(b, &o); return true;
        default: return slope_make(b, &ROOF);
    }
}
