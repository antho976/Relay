// The bays of a dungeon, each of cut stone: a floor of flags, a vault on four round piers with ribs along its groins, walls in courses, a wall with an
// arched door in it, a grille with its gate, a stair under a vault that goes down with it, a channel. A bay is `size` wide each way and high; it lies round the
// origin, its floor at 0. A wall stands along x with its face at y = 0, looking to -y; what is behind that is rock.
#include "cave/cave.h"

enum { STONE, FLAGS, MORTAR, IRON, WOOD, WATER };
const char *const crypt_mats[CRYPT_PARTS] = {"Stone", "Flags", "Mortar", "Iron", "Wood", "Water"};
typedef struct { Works *w; Mem *m; double half, spring, high, drop, age; Cut cut; uint8_t level; } Bay;

uint32_t crypt_parts(Text what) {
    #define P(x) (1u << (x))
    return IS(what, "floor") ? P(FLAGS) | P(MORTAR) : IS(what, "vault") || IS(what, "wall") || IS(what, "doorway") ? P(STONE) | P(MORTAR) : IS(what, "pier") ? P(STONE) : IS(what, "door") ? P(WOOD) | P(IRON) : IS(what, "gate") || IS(what, "bars") || IS(what, "wicket") ? P(IRON)
        : IS(what, "stairs") ? P(STONE) | P(FLAGS) | P(MORTAR) : IS(what, "channel") ? P(FLAGS) | P(STONE) | P(MORTAR) : IS(what, "water") ? P(WATER) : 0;
    #undef P
}

// ---- where a stone goes
/// Goes down along y as a stair does: 0 at -half, `drop` at +half.
typedef struct { double half, drop; Map then; } Sheer;
static D3 sheered(const void *of, D3 p) { const Sheer *s = of; p.c[2] -= s->drop * (p.c[1] + s->half) / (2. * s->half); return map_at(s->then, p); }
/// x along a wall and y into it, turned by quarters round the bay and moved out to its side.
typedef struct { int turn; double out; Map then; } Sided;
static D3 sided(const void *of, D3 p) { const Sided *s = of; double x = p.c[0], y = p.c[1] + s->out; for (int i = 0; i < s->turn; i++) { const double t = x; x = y; y = -t; } return map_at(s->then, d3(x, y, p.c[2])); }
/// On a round vault along y: x metres round it from its left foot, z out of it. Where another vault crosses it, a stone reaches only to the groin: y goes from 0 there to 1 at the bay's edge.
typedef struct { double r, spring; bool groin; Map then; } Round;
static D3 rounded(const void *of, D3 p) {
    const Round *s = of; const double a = PI64 - p.c[0] / s->r, q = s->r + p.c[2], x = cos(a) * q, from = s->groin ? fabs(cos(a)) * s->r : -s->r;
    return map_at(s->then, d3(x, from + (s->r - from) * p.c[1], s->spring + sin(a) * q));
}
/// A rib over a corner of the bay to the one across: x round it, y across it, z out of the vault.
typedef struct { double r, spring; int hand; } Rib;
static D3 ribbed(const void *of, D3 p) {
    const Rib *s = of; const double a = PI64 - p.c[0], c = cos(a), n = sin(a), h = hypot(n, c / 1.4142135623730951); const double x = s->r * c, z = s->spring + s->r * n;
    // Out of an ellipse: its own upright way there.
    const double ox = c / 1.4142135623730951 / h * 0.7071067811865476, oz = n / h, k = s->hand ? -1. : 1.;
    return d3(x + ox * p.c[2] - 0.7071067811865476 * p.c[1] * k, (x + ox * p.c[2]) * k + 0.7071067811865476 * p.c[1], z + oz * p.c[2]);
}

// ---- stones in courses
/// What is left free of a wall at a height: a round arch on two jambs.
typedef struct { double half, spring; } Opening;
static double free_at(const Opening *o, double z) { return !o || z >= o->spring + o->half ? 0. : z <= o->spring ? o->half : sqrt(o->half * o->half - square(z - o->spring)); }
/// Courses from `z0` to `z1` over x0 to x1, `deep` into the wall from y0; round an opening in its middle.
static void coursed(Bay *b, double x0, double x1, double z0, double z1, double y0, double deep, const Opening *o, Map at) {
    Works *w = b->w; const size_t rows = place(most(round((z1 - z0) / 0.34), 1.)); double z = z0; Reals cuts = {0}; double sum = 0.;
    for (size_t i = 0; i < rows; i++) { const double h = FROM(w->d, 0.8, 1.2); PUSH(b->m, cuts, h); sum += h; }
    for (size_t i = 0; i < rows; i++) {
        const double h = cuts.p[i] / sum * (z1 - z0), mid = z + h / 2., free = o ? most(most(free_at(&(Opening){o->half + 0.16, o->spring}, z), free_at(&(Opening){o->half + 0.16, o->spring}, z + h)), free_at(&(Opening){o->half + 0.16, o->spring}, mid)) : 0.; const double first = FROM(w->d, 0.18, 0.62);
        for (int side = 0; side < (free > 0. ? 2 : 1); side++) {
            const double a = side ? free : x0, e = free > 0. && !side ? -free : x1; double x = a;
            for (size_t k = 0; x < e - 1e-6 && k < 64; k++) {
                double l = k ? FROM(w->d, 0.42, 0.86) : first; const double out = FROM(w->d, -0.010, 0.012);
                if (e - x - l < 0.2) l = e - x;
                Cut c = b->cut;
                c.joined = 0;
                mason_block(w, STONE, d3(x + 0.004, y0 - out, z + 0.004), d3(x + l - 0.004, y0 + deep, z + h - 0.004), &c, at);
                x += l;
            }
        }
        z += h;
    }
}
/// What is between the stones, a little behind their faces: one skin, so that no light comes through a joint.
static void sheet(Bay *b, size_t nx, size_t ny, D3 (*f)(const void *of, double u, double v), const void *of, Map at) {
    Skin *k = mason_part(b->w, MORTAR); const uint32_t first = (uint32_t)k->p.n;
    for (size_t j = 0; j <= ny; j++) for (size_t i = 0; i <= nx; i++) skin_point(b->m, k, small(map_at(at, f(of, (double)i / (double)nx, (double)j / (double)ny))));
    for (size_t j = 0; j < ny; j++) for (size_t i = 0; i < nx; i++) {
        const uint32_t a = first + (uint32_t)(j * (nx + 1) + i), n = (uint32_t)nx + 1; const float du = len(sub(k->p.p[a + 1], k->p.p[a])), dv = mostf(len(sub(k->p.p[a + n], k->p.p[a])), len(sub(k->p.p[a + n + 1], k->p.p[a + 1]))), u0 = (float)i * du, v0 = (float)j * dv;
        skin_quad(b->m, k, (uint32_t[]){a, a + 1, a + n + 1, a + n}, (V2[]){uv2(u0, v0), uv2(u0 + du, v0), uv2(u0 + du, v0 + dv), uv2(u0, v0 + dv)});
    }
    mason_one(b->w, MORTAR);
}
typedef struct { D3 a, u, v; } Flat;
static D3 flat_at(const void *of, double u, double v) { const Flat *f = of; return dadd(f->a, dadd(dmul(f->u, u), dmul(f->v, v))); }
/// Flags from x0 to x1 and y0 to y1, their tops on 0.
static void flagged(Bay *b, double x0, double x1, double y0, double y1, double deep) {
    Works *w = b->w; const size_t rows = place(most(round((y1 - y0) / 0.52), 1.)); double y = y0, sum = 0.; Reals cuts = {0};
    for (size_t i = 0; i < rows; i++) { const double h = FROM(w->d, 0.78, 1.22); PUSH(b->m, cuts, h); sum += h; }
    for (size_t i = 0; i < rows; i++) {
        const double h = cuts.p[i] / sum * (y1 - y0); double x = x0;
        for (size_t k = 0; x < x1 - 1e-6 && k < 32; k++) {
            double l = k ? FROM(w->d, 0.45, 0.95) : FROM(w->d, 0.25, 0.8); const double up = FROM(w->d, -0.012, 0.004) * (0.5 + b->age);
            if (x1 - x - l < 0.26) l = x1 - x;
            Cut c = b->cut;
            c.bevel = 0.012; c.bulge = 0.004; c.rough = 0.005; c.knock = 0.10 + 0.25 * b->age;
            mason_block(w, FLAGS, d3(x + 0.006, y + 0.006, -deep), d3(x + l - 0.006, y + h - 0.006, up), &c, FLAT_);
            x += l;
        }
        y += h;
    }
}
static size_t of_level(const Bay *b, size_t a, size_t b_, size_t c, size_t d) { return ((size_t[]){a, b_, c, d})[b->level < 3 ? b->level : 3]; }

// ---- vaults
typedef struct { double r, spring; } Barrel;
static D3 web_at(const void *of, double u, double v) { const Barrel *s = of; const double a = PI64 * u, g = fabs(cos(a)); return d3(cos(a) * (s->r + 0.03), s->r * (g + (1. - g) * v), s->spring + sin(a) * (s->r + 0.03)); }
static D3 barrel_at(const void *of, double u, double v) { const Barrel *s = of; const double a = PI64 * u; return d3(cos(a) * (s->r + 0.03), s->r * (2. * v - 1.), s->spring + sin(a) * (s->r + 0.03)); }
/// The arch along one edge of a bay, half of it: the next bay has the other. Its stones stand out of the vault.
static void edge_arch(Bay *b, Map at) {
    const size_t n = of_level(b, 13, 13, 7, 5); const double r = b->half; const Round q = {r, b->spring, false, at}; const Cut c = {.bevel = 0.018, .rough = 0.006, .grain = 1, .knock = 0.05 + 0.2 * b->age};
    for (size_t i = 0; i < n; i++) { const double s = PI64 * r / (double)n; mason_block(b->w, STONE, d3((double)i * s + 0.003, 1. - 0.19 / (2. * r), -0.13), d3((double)(i + 1) * s - 0.003, 1., 0.10), &c, MAP(rounded, q)); }
}
static void webbed(Bay *b, bool groin, Map at) {
    Works *w = b->w; const double r = b->half, round_ = PI64 * r; const size_t n = of_level(b, 15, 11, 9, 7); const Round q = {r, b->spring, groin, at};
    for (size_t i = 0; i < n; i++) {
        const double s = round_ / (double)n, a = (double)i * s, mid = (a + s / 2.) / r, far = groin ? r * (1. - fabs(cos(mid))) : 2. * r; const size_t many = place(most(round(far / 0.62), 1.)); double y = 0.;
        for (size_t k = 0; k < many; k++) {
            const double e = k + 1 == many ? 1. : ((double)k + 1. + FROM(w->d, -0.22, 0.22)) / (double)many, out = FROM(w->d, -0.008, 0.010), g = least(0.004 / most(far, 0.05), 0.2 * (e - y));
            // Its stone is measured in metres one way and in shares the other: the edges it has are what it can have in both.
            const double wide_ = most(far, 0.05);
            mason_block(w, STONE, d3(a + 0.004, y + g, out), d3(a + s - 0.004, e - g, 0.20), &(Cut){.bevel = least(0.012, 0.012 / wide_), .rough = least(0.004, 0.004 / wide_), .grain = 0, .knock = 0.}, MAP(rounded, q));
            y = e;
        }
    }
}
static void vaulted(Bay *b) {
    Mem *m = b->m;
    const double r = b->half; const Barrel own = {r, b->spring};
    for (int t = 0; t < 4; t++) { const Sided s = {t, 0., FLAT_}; const Map at = MAP(sided, s); webbed(b, true, at); edge_arch(b, at); sheet(b, of_level(b, 24, 16, 10, 6), 1, web_at, &own, at); }
    // Ribs from corner to corner, and the stone they meet in.
    const size_t n = of_level(b, 19, 13, 9, 6); const Cut c = {.bevel = 0.022, .rough = 0.004, .grain = 0, .knock = 0.05 + 0.15 * b->age};
    for (int h = 0; h < 2; h++) for (size_t i = 0; i < n; i++) { const double s = PI64 / (double)n; const Rib q = {r, b->spring, h}; mason_block(b->w, STONE, d3((double)i * s + 0.002, -0.085, -0.15), d3((double)(i + 1) * s - 0.002, 0.085, 0.10), &c, MAP(ribbed, q)); }
    const double z = b->spring + r; mason_turned(b->w, STONE, D2S(d2(0., z - 0.235), d2(0.06, z - 0.23), d2(0.09, z - 0.205), d2(0.15, z - 0.20), d2(0.19, z - 0.17), d2(0.20, z - 0.10), d2(0.20, z + 0.05), d2(0., z + 0.05)), 20, (Swell){0}, FLAT_);
}

// ---- piers
static void piered(Bay *b) {
    Works *w = b->w; Mem *m = b->m; const double s = b->spring; const Cut c = {.bevel = 0.022, .rough = 0.005, .bulge = 0.004, .knock = 0.1 + 0.3 * b->age}; const double q = 0.36, r = 0.235; const size_t seg = 28;
    mason_block(w, STONE, d3(-q, -q, -0.1), d3(q, q, 0.17), &c, FLAT_);
    mason_turned(w, STONE, D2S(d2(0., 0.165), d2(0.335, 0.165), d2(0.345, 0.19), d2(0.335, 0.215), d2(0.285, 0.225), d2(0.275, 0.245), d2(0.285, 0.265), d2(0.275, 0.285), d2(r, 0.30), d2(0., 0.30)), seg, (Swell){0}, FLAT_);
    const size_t n = place(most(round((s - 0.60) / 0.42), 1.)); const double h = (s - 0.62) / (double)n;
    for (size_t i = 0; i < n; i++) { const double z = 0.295 + h * (double)i, k = FROM(w->d, 0.985, 1.012) * r; mason_turned(w, STONE, D2S(d2(0., z), d2(k - 0.012, z), d2(k, z + 0.012), d2(k, z + h - 0.012), d2(k - 0.012, z + h), d2(0., z + h)), seg, (Swell){0}, FLAT_); }
    mason_turned(w, STONE, D2S(d2(0., s - 0.33), d2(0.262, s - 0.33), d2(0.268, s - 0.31), d2(0.250, s - 0.295), d2(0.262, s - 0.25), d2(0.31, s - 0.17), d2(0.365, s - 0.12), d2(0., s - 0.12)), seg, (Swell){0}, FLAT_);
    mason_block(w, STONE, d3(-0.375, -0.375, s - 0.125), d3(0.375, 0.375, s + 0.015), &c, FLAT_);
}

// ---- a door and its arch
static const double DOOR = 0.62, DOOR_UP = 1.46;                // half its width; where its arch begins
typedef struct { double r, spring; } Ringed;
static D3 on_ring(const void *of, D3 p) { const Ringed *s = of; const double a = PI64 - p.c[0], q = s->r + p.c[2]; return d3(cos(a) * q, p.c[1], s->spring + sin(a) * q); }
static void doorway(Bay *b) {
    Works *w = b->w; const double t = 0.25, r = b->half; const Opening o = {DOOR, DOOR_UP}; const Cut c = {.bevel = 0.02, .rough = 0.005, .bulge = 0.004, .knock = 0.08 + 0.25 * b->age};
    coursed(b, -r, r, -0.02, b->high + 0.1, -t, 2. * t, &o, FLAT_);
    // Its jambs, long and short by turns, and the stones of its arch: they stand out of the wall both ways.
    const size_t rows = 5;
    for (int e = 0; e < 2; e++) for (size_t i = 0; i < rows; i++) { const double h = DOOR_UP / (double)rows, k = e ? 1. : -1., wide_ = i % 2 ? 0.24 : 0.36, x0 = k * DOOR, x1 = k * (DOOR + wide_); mason_block(w, STONE, d3(least(x0, x1), -t - 0.035, (double)i * h + 0.003 - (i ? 0. : 0.05)), d3(most(x0, x1), t + 0.035, (double)(i + 1) * h - 0.003), &c, FLAT_); }
    const size_t n = of_level(b, 11, 11, 9, 7);
    for (size_t i = 0; i < n; i++) { const double s = PI64 / (double)n; const Ringed q = {DOOR, DOOR_UP}; const double more = 2 * i + 1 == n ? 0.07 : 0.; mason_block(w, STONE, d3((double)i * s + 0.004, -t - 0.035 - more * 0.4, 0.), d3((double)(i + 1) * s - 0.004, t + 0.035 + more * 0.4, 0.29 + more), &c, MAP(on_ring, q)); }
    for (int s = 0; s < 2; s++) for (int e = 0; e < 2; e++) {
        const double y = s ? t - 0.03 : -t + 0.03, x0 = e ? DOOR + 0.05 : -r, x1 = e ? r : -DOOR - 0.05;
        sheet(b, 1, 1, flat_at, &(Flat){d3(s ? x1 : x0, y, -0.02), d3(s ? x0 - x1 : x1 - x0, 0., 0.), d3(0., 0., b->high + 0.1)}, FLAT_);
        if (!e) sheet(b, 1, 1, flat_at, &(Flat){d3(s ? DOOR + 0.06 : -DOOR - 0.06, y, DOOR_UP + DOOR + 0.06), d3((s ? -2. : 2.) * (DOOR + 0.06), 0., 0.), d3(0., 0., b->high - DOOR_UP - DOOR)}, FLAT_);
    }
    // The threshold.
    mason_block(w, STONE, d3(-DOOR - 0.02, -t - 0.02, -0.12), d3(DOOR + 0.02, t + 0.02, 0.012), &c, FLAT_);
}
/// Something turned, on a face that looks to -y.
static D3 seat_front(const void *of, D3 p) { const D3 *at = of; return d3(at->c[0] + p.c[0], at->c[1] - p.c[2], at->c[2] + p.c[1]); }
/// Iron laid flat on a leaf along x, wider at its hinge and split into two curls at its end.
static void strapped(Works *w, double z, double x0, double x1, double y) {
    Mem *m = w->m;
    const Cut c = {.bevel = 0.002, .rough = 0.0008, .grain = 0};
    mason_block(w, IRON, d3(x0, y - 0.004, z - 0.030), d3(x0 + (x1 - x0) * 0.45, y + 0.003, z + 0.030), &c, FLAT_);
    mason_block(w, IRON, d3(x0 + (x1 - x0) * 0.44, y - 0.004, z - 0.022), d3(x1 - 0.05, y + 0.003, z + 0.022), &c, FLAT_);
    if (w->level > 0) return;
    for (int s = 0; s < 2; s++) {
        Sections at = {0}; Reals us = {0}; const double k = s ? 1. : -1.;
        for (int i = 0; i <= 9; i++) { const double a = PI64 * 1.45 * i / 9., r = 0.034 * (1. - 0.045 * i), cx = x1 - 0.055 + sin(a) * r, cz = z + k * (0.012 + 0.034 - cos(a) * r), nx = sin(a), nz = -cos(a) * k, h = 0.009 * (1. - 0.05 * i); Section q = {{d3(cx - nx * h, y - 0.004, cz - nz * h), d3(cx + nx * h, y - 0.004, cz + nz * h), d3(cx + nx * h, y + 0.003, cz + nz * h), d3(cx - nx * h, y + 0.003, cz - nz * h)}}; PUSH(m, at, q); PUSH(m, us, 0.02 * i); }
        mason_strap(w, IRON, at, us);
    }
    const size_t n = place(round((x1 - x0) / 0.14));
    for (size_t i = 0; i < n; i++) mason_turned(w, IRON, D2S(d2(0.011, 0.), d2(0.010, 0.004), d2(0.005, 0.0075), d2(0., 0.0085)), 8, (Swell){0}, MAP(seat_front, (D3){{x0 + 0.05 + ((x1 - x0) - 0.12) * (double)i / (double)(n - 1), y - 0.004, z}}));
}
/// An oak leaf: upright boards, boards across behind them, straps, a ring to pull. Its hinge is at the origin, it goes to +x; its face looks to -y.
static void leaf(Bay *b) {
    Works *w = b->w; Mem *m = b->m; const size_t n = 6; const double wide_ = 2. * DOOR - 0.03, t = 0.030;
    for (size_t i = 0; i < n; i++) {
        const double x0 = 0.015 + wide_ * (double)i / (double)n + 0.0025, x1 = 0.015 + wide_ * (double)(i + 1) / (double)n - 0.0025, out = FROM(w->d, -0.0025, 0.0025); D2s l = D2S(d2(x0, 0.018), d2(x1, 0.018)); const size_t k = of_level(b, 5, 3, 2, 2);
        for (size_t j = 0; j <= k; j++) { const double x = x1 + (x0 - x1) * (double)j / (double)k; PUSH(m, l, d2(x, DOOR_UP + sqrt(most(square(DOOR - 0.012) - square(x - DOOR), 0.0004)))); }
        mason_slab(w, WOOD, &l, 1, -t + out, t * 0.35 + out, FLAT_);
    }
    const Cut c = {.bevel = 0.008, .rough = 0.002, .grain = 0, .knock = 0.05};
    for (int i = 0; i < 3; i++) { const double z = 0.32 + 0.62 * i; mason_block(w, WOOD, d3(0.06, t * 0.36, z - 0.075), d3(wide_ - 0.05, t * 0.36 + 0.035, z + 0.075), &c, FLAT_); }
    for (int i = 0; i < 2; i++) { strapped(w, 0.36 + 1.12 * i, 0., wide_ - 0.10, -t - 0.004); mason_turned(w, IRON, D2S(d2(0., 0.28 + 1.12 * i), d2(0.017, 0.28 + 1.12 * i), d2(0.017, 0.44 + 1.12 * i), d2(0., 0.44 + 1.12 * i)), 10, (Swell){0}, FLAT_); }
    // A ring on a rose, and the plate of its lock.
    const double x = wide_ - 0.13, z = 1.02;
    mason_block(w, IRON, d3(x - 0.055, -t - 0.007, z - 0.21), d3(x + 0.055, -t, z - 0.06), &(Cut){.bevel = 0.002, .rough = 0.0006}, FLAT_);
    mason_turned(w, IRON, D2S(d2(0.042, 0.), d2(0.040, 0.006), d2(0.018, 0.011), d2(0.014, 0.026), d2(0., 0.030)), 14, (Swell){0}, MAP(seat_front, (D3){{x, -t, z + 0.06}}));
    if (b->level < 2) {
        Sections at = {0}; Reals us = {0}; const size_t seg = b->level ? 10 : 18;
        for (size_t i = 0; i <= seg; i++) { const double a = TAU64 * (double)i / (double)seg, r = 0.062, h = 0.007; const D3 mid = d3(x + sin(a) * r, -t - 0.022 - 0.004, z + 0.06 - r + cos(a) * r); const D3 o = d3(sin(a) * h, 0., cos(a) * h); Section q = {{dsub(mid, o), dadd(mid, d3(0., -h, 0.)), dadd(mid, o), dadd(mid, d3(0., h, 0.))}}; PUSH(m, at, q); PUSH(m, us, 0.02 * (double)i); }
        mason_strap(w, IRON, at, us);
    }
}
static void rod(Works *w, D3 a, D3 b, double r) {
    // A bar as a smith drew it out: square, a corner to the front.
    const D3 z = dway(dsub(b, a)), x = fabs(z.c[2]) > 0.9 ? d3(1., 0., 0.) : d3(0., 0., 1.), y = d3(0., 1., 0.); const double l = dlen(dsub(b, a)); const int n = w->level > 1 ? 1 : 3; Sections at = {0}; Reals us = {0};
    for (int i = 0; i <= n; i++) { const double t = (double)i / n, k = r * (1. + (i && i < n ? FROM(w->cut, -0.05, 0.05) : 0.)); const D3 m_ = dbetween(a, b, t); Section q = {{dadd(m_, dmul(x, k)), dadd(m_, dmul(y, k)), dadd(m_, dmul(x, -k)), dadd(m_, dmul(y, -k))}}; PUSH(w->m, at, q); PUSH(w->m, us, l * t); }
    mason_strap(w, IRON, at, us);
}
static void band(Works *w, double x0, double x1, double z, double h) { mason_block(w, IRON, d3(least(x0, x1), -0.021, z - h / 2.), d3(most(x0, x1), 0.021, z + h / 2.), &(Cut){.bevel = 0.004, .rough = 0.001, .grain = 0}, FLAT_); }
/// A gate of iron that fills the arch of a door; hinge at the origin.
static void gate(Bay *b) {
    Works *w = b->w; const double wide_ = 2. * DOOR - 0.03; const int n = 9;
    for (int i = 0; i < n; i++) { const double x = 0.04 + (wide_ - 0.05) * i / (n - 1.); rod(w, d3(x, 0., 0.05), d3(x, 0., DOOR_UP + sqrt(most(square(DOOR - 0.03) - square(x - DOOR), 0.0004))), 0.015); }
    for (int i = 0; i < 3; i++) band(w, 0.015, wide_, 0.14 + 0.62 * i, 0.045);
    Sections at = {0}; Reals us = {0}; const size_t seg = of_level(b, 14, 9, 6, 4);
    for (size_t i = 0; i <= seg; i++) { const double a = PI64 * (double)i / (double)seg, r = DOOR - 0.030; Section q = {{d3(DOOR - cos(a) * (r - 0.02), -0.018, DOOR_UP + sin(a) * (r - 0.02)), d3(DOOR - cos(a) * (r + 0.015), -0.018, DOOR_UP + sin(a) * (r + 0.015)), d3(DOOR - cos(a) * (r + 0.015), 0.018, DOOR_UP + sin(a) * (r + 0.015)), d3(DOOR - cos(a) * (r - 0.02), 0.018, DOOR_UP + sin(a) * (r - 0.02))}}; PUSH(b->m, at, q); PUSH(b->m, us, a * r); }
    mason_strap(w, IRON, at, us);
    mason_block(w, IRON, d3(wide_ - 0.16, -0.04, 0.95), d3(wide_ - 0.02, 0.04, 1.15), &(Cut){.bevel = 0.006, .rough = 0.001}, FLAT_);
}
static const double WICKET = 0.46, WICKET_UP = 1.98;
/// A grille from pier to pier under the vault's edge, with room for a door.
static void grille(Bay *b) {
    Works *w = b->w; const double r = b->half; const int n = (int)place(round(2. * r / 0.125));
    for (int i = 1; i < n; i++) {
        const double x = -r + 2. * r * i / n, top = b->spring + sqrt(most(square(r - 0.06) - x * x, 0.)); const bool in = fabs(x) < WICKET - 0.01;
        if (fabs(fabs(x) - WICKET) < 0.03) continue;
        rod(w, d3(x, 0., in ? WICKET_UP + 0.03 : -0.05), d3(x, 0., top), 0.014);
    }
    for (int e = 0; e < 2; e++) { const double k = e ? 1. : -1.; for (int i = 0; i < 3; i++) band(w, k * WICKET, k * (r - 0.05), 0.12 + 0.92 * i, 0.05); mason_block(w, IRON, d3(k * WICKET - 0.022, -0.026, -0.05), d3(k * WICKET + 0.022, 0.026, WICKET_UP + 0.05), &(Cut){.bevel = 0.004, .rough = 0.001, .grain = 2}, FLAT_); }
    band(w, -r + 0.05, r - 0.05, WICKET_UP + 0.03, 0.06);
}
static void wicket(Bay *b) {
    Works *w = b->w; const double wide_ = 2. * WICKET - 0.055; const int n = 7;
    for (int i = 0; i <= n; i++) { const double x = 0.02 + (wide_ - 0.02) * i / n; if (i && i < n) rod(w, d3(x, 0., 0.06), d3(x, 0., WICKET_UP - 0.05), 0.014); else mason_block(w, IRON, d3(x - 0.018, -0.02, 0.04), d3(x + 0.018, 0.02, WICKET_UP - 0.03), &(Cut){.bevel = 0.003, .rough = 0.001, .grain = 2}, FLAT_); }
    for (int i = 0; i < 4; i++) band(w, 0.02, wide_, 0.06 + (WICKET_UP - 0.12) * i / 3., 0.045);
    mason_block(w, IRON, d3(wide_ - 0.14, -0.045, 0.92), d3(wide_, 0.045, 1.12), &(Cut){.bevel = 0.006, .rough = 0.001}, FLAT_);
}

// ---- a stair, a channel
static void stair(Bay *b) {
    Works *w = b->w; const double r = b->half; const size_t n = place(most(round(b->drop / 0.185), 1.)); const double rise = b->drop / (double)n, go = 2. * r / (double)n; const Sheer down = {r, b->drop, FLAT_}; const Barrel own = {r, b->spring};
    for (size_t i = 0; i < n; i++) {
        // A step is of two or three stones, hollowed where all have trodden.
        const double y = -r + go * (double)i, z = -rise * (double)(i + 1); const size_t many = 2 + (size_t)(NEXT(w->d) * 2.); double x = -r;
        for (size_t k = 0; k < many; k++) { const double e = k + 1 == many ? r : -r + 2. * r * ((double)k + 1. + FROM(w->d, -0.2, 0.2)) / (double)many; Cut c = b->cut; c.bevel = 0.018; c.rough = 0.006; c.bulge = 0.; c.knock = 0.1 + 0.35 * b->age; mason_block(w, FLAGS, d3(x + 0.004, y - 0.02, z - 0.35), d3(e - 0.004, y + go + 0.05, z), &c, FLAT_); x = e; }
    }
    webbed(b, false, MAP(sheered, down));
    sheet(b, of_level(b, 24, 16, 10, 6), 1, barrel_at, &own, MAP(sheered, down));
    for (int e = 0; e < 2; e++) { const Sided s = {e ? 3 : 1, r, MAP(sheered, down)}; coursed(b, -r, r, -0.25, b->spring, 0., 0.3, NULL, MAP(sided, s)); sheet(b, 1, 1, flat_at, &(Flat){d3(-r, 0.03, -0.25), d3(2. * r, 0., 0.), d3(0., 0., b->spring + 0.3)}, MAP(sided, s)); }
    for (int e = 0; e < 2; e++) { const Sheer flat_ = {r, 0., MOVED(0., 0., e ? 0. : -b->drop)}; const Sided s = {e ? 2 : 0, 0., MAP(sheered, flat_)}; edge_arch(b, MAP(sided, s)); }
}
static void channel(Bay *b) {
    const double r = b->half, q = 0.62, deep = 0.42; const Cut c = {.bevel = 0.02, .rough = 0.006, .bulge = 0.004, .grain = 1, .knock = 0.1 + 0.3 * b->age}; Works *w = b->w;
    flagged(b, -r, -q - 0.24, -r, r, 0.12); flagged(b, q + 0.24, r, -r, r, 0.12);
    for (int e = 0; e < 2; e++) { const double k = e ? 1. : -1.; double y = -r; for (int i = 0; i < 4; i++) { const double y1 = i == 3 ? r : -r + 2. * r * (i + 1. + FROM(w->d, -0.15, 0.15)) / 4.; mason_block(w, STONE, d3(least(k * q, k * (q + 0.24)), y + 0.004, -deep - 0.1), d3(most(k * q, k * (q + 0.24)), y1 - 0.004, 0.035), &c, FLAT_); y = y1; } }
    double y = -r;
    for (int i = 0; i < 4; i++) { const double y1 = i == 3 ? r : -r + 2. * r * (i + 1. + FROM(w->d, -0.15, 0.15)) / 4.; mason_block(w, FLAGS, d3(-q, y + 0.004, -deep - 0.15), d3(q, y1 - 0.004, -deep), &c, FLAT_); y = y1; }
    sheet(b, 1, 1, flat_at, &(Flat){d3(-r, -r, -0.03), d3(r - q - 0.1, 0., 0.), d3(0., 2. * r, 0.)}, FLAT_); sheet(b, 1, 1, flat_at, &(Flat){d3(q + 0.1, -r, -0.03), d3(r - q - 0.1, 0., 0.), d3(0., 2. * r, 0.)}, FLAT_);
}
static Mesh pool(Mem *m, const Bay *b) {
    V3s at = {0}; Tris tris = {0}; const int n = (int)of_level(b, 6, 3, 1, 1); const float x = 0.62f, r = (float)b->half;
    for (int j = 0; j <= n; j++) for (int i = 0; i < 3; i++) PUSH(m, at, v3((float)(i - 1) * x, -r + 2.f * r * (float)j / (float)n, -0.20f));
    for (int j = 0; j < n; j++) for (int i = 0; i < 2; i++) { const uint32_t a = (uint32_t)(j * 3 + i); PUSH(m, tris, (Tri){{a, a + 1, a + 4}}); PUSH(m, tris, (Tri){{a, a + 4, a + 3}}); }
    return cavern_sheet(m, at, tris);
}

Mesh crypt_mesh(Mem *m, const RCrypt *c, uint8_t part, uint8_t level) {
    Works w = mason_new(m, c->seed, 0xC497, level, CRYPT_PARTS); const double r = c->size.c[0] / 2.;
    Bay b = {.w = &w, .m = m, .half = r, .high = c->size.c[2], .spring = c->size.c[2] - r, .drop = c->drop, .age = c->age, .level = level};
    b.cut = (Cut){.bevel = 0.016 + 0.014 * c->age, .rough = 0.006 + 0.006 * c->age, .bulge = 0.010, .grain = 0, .knock = 0.03 + 0.14 * c->age};
    if (!(crypt_parts(c->what) >> part & 1)) return (Mesh){0};
    if (IS(c->what, "water")) return pool(m, &b);
    if (IS(c->what, "floor")) {
        flagged(&b, -r, r, -r, r, 0.12); sheet(&b, 1, 1, flat_at, &(Flat){d3(-r - 0.1, -r - 0.1, -0.022), d3(2. * r + 0.2, 0., 0.), d3(0., 2. * r + 0.2, 0.)}, FLAT_);
        // Its edges, down to under a channel's bed: beside a stair or a channel they are seen.
        for (int t = 0; t < 4; t++) { const Sided q = {t, 0., FLAT_}; sheet(&b, 1, 1, flat_at, &(Flat){d3(-r, -r + 0.004, -0.95), d3(2. * r, 0., 0.), d3(0., 0., 0.93)}, MAP(sided, q)); }
    }
    else if (IS(c->what, "vault")) vaulted(&b);
    else if (IS(c->what, "wall")) { coursed(&b, -r, r, -0.03, b.high + 0.1, 0., 0.30, NULL, FLAT_); sheet(&b, 1, 1, flat_at, &(Flat){d3(-r, 0.03, -0.95), d3(2. * r, 0., 0.), d3(0., 0., b.high + 1.05)}, FLAT_); }
    else if (IS(c->what, "pier")) piered(&b);
    else if (IS(c->what, "doorway")) doorway(&b);
    else if (IS(c->what, "door")) leaf(&b);
    else if (IS(c->what, "gate")) gate(&b);
    else if (IS(c->what, "bars")) grille(&b);
    else if (IS(c->what, "wicket")) wicket(&b);
    else if (IS(c->what, "stairs")) stair(&b);
    else if (IS(c->what, "channel")) channel(&b);
    return mason_lent(&w, part);
}
