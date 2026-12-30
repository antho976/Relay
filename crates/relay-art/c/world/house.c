// A town house: what its pieces (c/call/house.c) have not is made here: sashes with small panes, doors, joists under each floor, a lantern, a
// sign, rooms behind what is lit. The C of `House::part` of src/world/house.rs.
#include "world/built.h"

enum { WOOD, GLASS, LIGHT, IRON, CLAY, STONE, ROOM, CURTAIN, HOUSE_PARTS };
D3 carted_by(const void *of, D3 p) { const Moved *q = of; return map_at(q->then, d3(q->by.c[0] + p.c[0], q->by.c[1] + p.c[1], q->by.c[2] + p.c[2])); }

/// A hole in a front: the middle along it, how wide, how high, how far over its floor; what stands in it.
typedef struct { double x, wide, high, up; bool door, lit; double open; } Hole;
LIST(Hole, Holes);
/// A front: which floor, whether it is the back, how far out it stands, and what is in it.
typedef struct { size_t storey; bool back; double y, z, high, thick; Holes holes; } Front;
LIST(Front, Fronts);
/// Of each storey, how high it is: the ground is the highest.
static double high_of(const RHouse *h, size_t i) { return h->size.c[2] * (i ? 1. : 1.12); }
static double foot_of(const RHouse *h, size_t i) { double z = -0.; for (size_t j = 0; j < i; j++) z += high_of(h, j); return z; }
static double thick_of(const RHouse *h, size_t storey) { return storey && IS(h->kind, "timber") ? 0.18 : IS(h->kind, "brick") ? 0.24 : IS(h->kind, "plaster") ? 0.30 : 0.36; }
/// Its front and its back, floor by floor.
static Fronts fronts(Mem *m, const RHouse *h) {
    Rolls d = rolls_new(h->seed, 0x4005); double w = h->size.c[0], deep = h->size.c[1], room = w - 0.7; Fronts out = {0};
    for (size_t storey = 0; storey < h->storeys; storey++) for (int back = 0; back < 2; back++) {
        double high = high_of(h, storey); Front f = {.storey = storey, .back = back, .high = high, .thick = thick_of(h, storey)};
        if (!storey && !back) {
            // A door to one side, and beside it a window, wide where something is sold.
            double side = NEXT(d) < 0.5 ? -1. : 1., dw = 1.02, dx = side * (w / 2. - 0.55 - dw / 2.);
            PUSH(m, f.holes, (Hole){.x = dx + w / 2., .wide = dw, .high = least(2.15, high - 0.55), .door = true});
            double a = side < 0. ? dx + dw / 2. + 0.55 : -w / 2. + 0.5, b = side < 0. ? w / 2. - 0.5 : dx - dw / 2. - 0.55, room_ = b - a; size_t n = h->shop ? 1 : many_of(most(floor((room_ + 0.7) / 1.75), 1.));
            double ow = h->shop ? least(room_, 2.8) : least(room_ / (double)n - 0.5, 1.15), oh = h->shop ? least(1.55, high - 1.3) : least(1.25, high - 1.5);
            if (ow > 0.4) for (size_t i = 0; i < n; i++) {
                Hole o = {.x = a + room_ * ((double)i + 0.5) / (double)n + w / 2., .wide = ow, .high = oh, .up = h->shop ? 0.72 : 0.98};
                o.lit = NEXT(d) < h->lit || (h->shop && h->lit > 0.);
                if (!h->shop) o.open = NEXT(d);
                PUSH(m, f.holes, o);
            }
        } else {
            size_t n = many_of(most(round((room + 0.5) / 1.75), 1.)); double ow = within(room / (double)n - 0.62, 0.5, 1.15);
            for (size_t i = 0; i < n; i++) {
                Hole o = {.x = room * (((double)i + 0.5) / (double)n - 0.5) + w / 2., .wide = ow, .high = within(high * 0.50, 0.6, 1.45), .up = high * 0.32};
                if (back && !(NEXT(d) < 0.6)) continue;
                o.lit = NEXT(d) < h->lit;
                o.open = NEXT(d);
                PUSH(m, f.holes, o);
            }
        }
        f.y = back ? deep / 2. : -deep / 2. - h->jetty * (double)storey;
        f.z = foot_of(h, storey);
        PUSH(m, out, f);
    }
    return out;
}
/// The room behind a window that is lit, from side to side and how deep: a hand wider than the window, and never into the walls at the
/// house's sides, whose stones would stand in the light.
static double room_of(const RHouse *h, const Front *f, double *a, double *b) {
    double most_ = h->size.c[0] / 2. - thick_of(h, f->storey) - 0.075;
    *a = most(*a - 0.22, -most_);
    *b = least(*b + 0.22, most_);
    return within(h->size.c[1] / 2. - 0.4, 1.15, 2.5);
}
HouseRooms house_rooms(Mem *m, const RHouse *h) {
    Fronts all = fronts(m, h); HouseRooms out = {0};
    for (size_t i = 0; i < all.n; i++) for (size_t j = 0; j < all.p[i].holes.n; j++) {
        const Front *f = &all.p[i]; const Hole *o = &f->holes.p[j];
        if (!o->lit || o->door) continue;
        double s = f->back ? -1. : 1., x = (o->x - h->size.c[0] / 2.) * s, a = x - o->wide / 2., b = x + o->wide / 2., far = room_of(h, f, &a, &b), y = f->y + s * f->thick * 0.45, p = y + s * (f->thick * 0.55 + 0.05), q = y + s * far;
        PUSH(m, out, (HouseRoom){d3(a, least(p, q), f->z + o->up), d3(b, most(p, q), f->z + o->up + o->high)});
    }
    return out;
}

#define NONE ((Cut){0})
static void block(Works *w, size_t part, double x0, double y0, double z0, double x1, double y1, double z1, Cut c) { mason_block(w, part, d3(x0, y0, z0), d3(x1, y1, z1), &c, FLAT_); }
typedef struct { double cx, cz, y, p, q; } Leaded;
static D3 leaded(const void *of, D3 v) { const Leaded *q = of; return d3(q->cx + v.c[0], q->y + 0.006 + v.c[1] + v.c[0] * q->p + v.c[2] * q->q, q->cz + v.c[2]); }
typedef struct { double at, y, sn, cs; } Folded;
static D3 folded_at(const void *of, D3 p) { const Folded *q = of; return d3(q->at + p.c[0] * q->cs - p.c[1] * q->sn, q->y + p.c[0] * q->sn + p.c[1] * q->cs, p.c[2]); }
/// Along a line of the drawing across the house: from (y, z) so far to the next, v[1] or v[2] the way along it.
typedef struct { double x, y, z, dy, dz, l; } Leaning;
static D3 braced(const void *of, D3 p) { const Leaning *q = of; return d3(q->x + p.c[0], q->y - q->dy * p.c[2] / q->l + p.c[1] * q->dz / q->l, q->z + q->dz * p.c[2] / q->l + p.c[1] * q->dy / q->l); }
static D3 strip(const void *of, D3 v) { const Leaning *q = of; return d3(q->x + v.c[0], q->y + q->dy * v.c[1] / q->l, q->z + q->dz * v.c[1] / q->l + v.c[2]); }
static D3 strip_long(const void *of, D3 v) { const Leaning *q = of; return d3(v.c[0], q->y + q->dy * v.c[1] / q->l, q->z + q->dz * v.c[1] / q->l + v.c[2]); }
static D3 piped(const void *of, D3 v) { const Leaning *q = of; return d3(q->x + v.c[0], q->y + q->dy * v.c[2] - q->dz * v.c[1], q->z + q->dz * v.c[2] + q->dy * v.c[1]); }
static D3 armed(const void *of, D3 p) { const Leaning *q = of; return d3(q->x + p.c[0], q->y - q->dy * p.c[2] / q->l, q->z + q->dz * p.c[2] / q->l + p.c[1]); }
static D3 held_up(const void *of, D3 p) { const Leaning *q = of; return d3(q->x + p.c[0], q->y - p.c[2] * 0.80, q->z + p.c[2] * 0.60 + p.c[1]); }

typedef struct { Works *w; const RHouse *h; const Front *f; uint8_t level; Cut old, up, bar; } Build;
/// The room behind a window that is lit: its walls faintly lit, a lamp in it, and cloth that hangs before them or is drawn aside.
static void back_block(Works *w, size_t part, double y, double s, D3 lo, D3 hi, Cut c) { double p = y + s * lo.c[1], q = y + s * hi.c[1]; block(w, part, lo.c[0], least(p, q), lo.c[2], hi.c[0], most(p, q), hi.c[2], c); }
static void lit_room(const Build *b, double x, double z, double y, double s, double ow, double oh) {
    Works *w = b->w; Mem *m = w->m; double a = x - ow / 2., e = x + ow / 2., x0 = a, x1 = e, far = room_of(b->h, b->f, &x0, &x1), z0 = z - 0.16, z1 = z + oh + 0.16, n = b->f->thick * 0.55 + 0.01, d = far + 0.012, l = 0., r = 0.; uint8_t level = b->level;
#define WALL(...) back_block(w, ROOM, y, s, __VA_ARGS__, NONE)
    WALL(d3(x0, far, z0), d3(x1, d, z1));
    WALL(d3(x0 - 0.012, n, z0), d3(x0, d, z1));
    WALL(d3(x1, n, z0), d3(x1 + 0.012, d, z1));
    WALL(d3(x0, n, z0 - 0.012), d3(x1, d, z0));
    WALL(d3(x0, n, z1), d3(x1, d, z1 + 0.012));
#undef WALL
    // A table in it: a room has a depth by what stands there.
    if (level < 2) {
        Rolls k = rolls_new(b->h->seed ^ (uint64_t)whole(x * 97.) ^ (uint64_t)many_of(z * 31.) << 9, 0x5E1F); double tx = x + FROM(k, -0.2, 0.2) * ow, tw = within(ow * 0.35, 0.28, 0.7); Cut c = {.bevel = 0.004};
        back_block(w, WOOD, y, s, d3(tx - tw, far * 0.52, z + 0.02), d3(tx + tw, far * 0.52 + 0.5, z + 0.06), c);
        if (far > 1.8) for (int i = -1; i < 2; i += 2) back_block(w, WOOD, y, s, d3(tx + (double)i * tw * 0.7 - 0.02, far * 0.50, z0), d3(tx + (double)i * tw * 0.7 + 0.02, far * 0.50 + 0.03, z + 0.42), c);
    }
    double lx = FROM(w->d, a + ow * 0.2, e - ow * 0.2), lz = z + oh * FROM(w->d, 0.50, 0.85);
    mason_turned(w, LIGHT, D2S(d2(0., 0.), d2(0.040, 0.018), d2(0.056, 0.06), d2(0.040, 0.10), d2(0., 0.12)), (size_t[]){12, 8, 6, 4}[level < 3 ? level : 3], (Swell){0}, MOVED(lx, y + s * 0.56, lz));
    double how = NEXT(w->d);
    if (how < 0.50) { l = FROM(w->d, 0.16, 0.40); r = FROM(w->d, 0.16, 0.40); } else if (how < 0.78) { l = FROM(w->d, 0.35, 0.6); r = 0.97 - l; }
    for (int side = 0; side < 2; side++) {
        double from = side ? e - ow * r : a - 0.05, to = side ? e + 0.05 : a + ow * l;
        if (to - from < 0.08) continue;
        // In folds: narrow strips, each turned against the next.
        double many = level > 1 ? 1. : most(round((to - from) / 0.045), 2.), step = (to - from) / many, tilt = level > 1 ? 0. : 0.72;
        for (size_t i = 0; i < many_of(many); i++) {
            double t = (i % 2 ? -tilt : tilt) * FROM(w->d, 0.7, 1.25), sn = sin(t), cs = cos(t), half = step / 2. / most(cs, 0.3) + 0.001;
            mason_block(w, CURTAIN, d3(-half, -0.0012, z - 0.12), d3(half, 0.0012, z + oh + 0.1), &NONE, MAP(folded_at, (Folded){from + step * ((double)i + 0.5), y + s * 0.17, sn, cs}));
        }
    }
    if (!(l + r <= 0.)) return;
    // Nothing hangs there, so what stands on the sill is seen against the light.
    for (size_t i = 0, pots = 1 + many_of(NEXT(w->d) * 3.); i < pots; i++) {
        double px = FROM(w->d, a + 0.16, e - 0.16), q = FROM(w->d, 0.035, 0.07), h = FROM(w->d, 0.12, 0.26);
        mason_turned(w, CLAY, D2S(d2(0., 0.), d2(q * 0.7, 0.), d2(q, h * 0.35), d2(q * 0.75, h * 0.7), d2(q * 0.4, h * 0.82), d2(q * 0.5, h), d2(0., h)), 10, (Swell){0}, MOVED(px, y + s * 0.13, z + 0.065));
    }
}
static bool post(size_t i, size_t cols) { return cols > 2 && i > 0 && i < cols && (i * 2 == cols || (cols % 2 == 1 && cols > 4 && (i == cols / 3 || i == cols - cols / 3))); }
/// Something turned that stands out of a wall towards the street: its axis along -y.
typedef struct { double x, y, z; } Out;
static D3 outward(const void *of, D3 p) { const Out *q = of; return d3(q->x + p.c[0], q->y - p.c[2], q->z + p.c[1]); }
/// Laid on a wall with a corner up.
static D3 cornered(const void *of, D3 p) { const Out *q = of; return d3(q->x + (p.c[0] - p.c[2]) * 0.70710678, q->y + p.c[1], q->z + (p.c[0] + p.c[2]) * 0.70710678); }
/// What a door hangs on and is opened by: two straps that end in a point, nailed on, and a ring on a plate at its other side.
static void fittings_put(const Build *b, double x0, double x1, double y, double z, double high) {
    Works *w = b->w; Mem *m = w->m; double wide_ = x1 - x0, rx = x1 - wide_ * 0.10, rz = z + least(1.02, high * 0.5), r = 0.052;
    for (int i = 0; i < 2; i++) {
        double q = z + high * (i ? 0.78 : 0.22), end = x0 + wide_ * 0.76;
        block(w, IRON, x0, y - 0.010, q - 0.022, end, y + 0.006, q + 0.022, b->bar);
        mason_block(w, IRON, d3(-0.026, -0.010, -0.026), d3(0.026, 0.006, 0.026), &b->bar, MAP(cornered, (Out){end + 0.012, y, q}));
        if (b->level) continue;
        for (int j = 0; j < 5; j++) mason_turned(w, IRON, D2S(d2(0.0095, 0.), d2(0.0095, 0.003), d2(0.006, 0.007), d2(0., 0.0085)), 8, (Swell){0}, MAP(outward, (Out){x0 + 0.05 + (end - x0 - 0.05) * (double)j / 4., y - 0.009, q}));
    }
    mason_turned(w, IRON, D2S(d2(0., -0.004), d2(0.046, -0.004), d2(0.046, 0.003), d2(0.030, 0.007), d2(0.016, 0.009), d2(0.015, 0.024), d2(0.010, 0.030), d2(0., 0.031)), 14, (Swell){0}, MAP(outward, (Out){rx, y, rz}));
    if (b->level > 1) return;
    Sections at = {0}; Reals us = {0}; int n = b->level ? 10 : 20;
    for (int i = 0; i <= n; i++) {
        double a = TAU64 * (double)i / (double)n; Section o;
        for (int k = 0; k < 4; k++) { double out = r + (k == 1 || k == 2 ? 0.006 : -0.006), dy = k < 2 ? -0.006 : 0.006; o.p[k] = d3(rx + out * sin(a), y - 0.021 + dy, rz - r * 0.9 + out * cos(a)); }
        PUSH(m, at, o);
        PUSH(m, us, r * a);
    }
    mason_strap(w, IRON, at, us);
}
static void hole_put(const Build *b, const Hole *h) {
    Works *w = b->w; const Front *f = b->f; double s = f->back ? -1. : 1., ow = h->wide, oh = h->high, x = (h->x - b->h->size.c[0] / 2.) * s, z = f->z + h->up, a = x - ow / 2., e = x + ow / 2., y = f->y + s * f->thick * 0.45, t = 0.065; Cut thin = b->up, flat = b->old;
    // A frame a hand's breadth behind the face of the wall.
    block(w, WOOD, a, y - 0.05, z, a + t, y + 0.05, z + oh, b->up);
    block(w, WOOD, e - t, y - 0.05, z, e, y + 0.05, z + oh, b->up);
    block(w, WOOD, a + t, y - 0.05, z + oh - t, e - t, y + 0.05, z + oh, b->old);
    block(w, WOOD, a + t, y - 0.06, z, e - t, y + 0.06, z + (h->door ? 0. : t), b->old);
    if (h->door) {
        double yy = f->y + f->thick * 0.42;
        fittings_put(b, a + t, e - t, yy - 0.042, z, oh);
        // Battens and boards the other way behind it: between boards alone the lamps inside shine out.
        block(w, WOOD, a + 0.01, yy + 0.082, z, e - 0.01, yy + 0.112, z + oh, b->old);
        block(w, STONE, a - 0.12, f->y - 0.38, 0., e + 0.12, f->y + f->thick, 0.05, CUT(0.012, 0.006, 0.003, 0, 0.2));
        return;
    }
    size_t cols = many_of(most(round((ow - 2. * t) / 0.24), 2.)), rows = many_of(most(round((oh - 2. * t) / 0.30), 2.)); double gx = (ow - 2. * t) / (double)cols, gz = (oh - 2. * t) / (double)rows;
    thin.bevel = flat.bevel = 0.003;
    for (size_t i = 1; i < cols; i++) { bool p = post(i, cols); double xx = a + t + gx * (double)i, r = p ? 0.026 : 0.010; if (b->level < 2 || p) block(w, WOOD, xx - r, y - (p ? 0.042 : 0.020), z + t, xx + r, y + 0.028, z + oh - t, thin); }
    if (b->level < 2) for (size_t j = 1; j < rows; j++) { double zz = z + t + gz * (double)j; block(w, WOOD, a + t, y - 0.018, zz - 0.010, e - t, y + 0.026, zz + 0.010, flat); }
    // Each pane sits a little otherwise in its lead: so a row of them glints here and there.
    for (size_t i = 0; i < cols; i++) for (size_t j = 0; j < rows; j++) {
        double p = FROM(w->d, -0.022, 0.022), q = FROM(w->d, -0.022, 0.022);
        mason_pane(w, GLASS, d2(-gx / 2., -gz / 2.), d2(gx / 2., gz / 2.), 0., MAP(leaded, (Leaded){a + t + gx * ((double)i + 0.5), z + t + gz * ((double)j + 0.5), y, p, q}));
    }
    if (h->lit) lit_room(b, x, z, y, s, ow, oh);
}
/// Under each floor that stands out, the ends of its joists and the boards that lie on them.
static void jetty_put(const Build *b, size_t i) {
    Works *w = b->w; double jetty = b->h->jetty, wide_ = b->h->size.c[0], y = -b->h->size.c[1] / 2. - jetty * (double)i, z = foot_of(b->h, i); Cut joist = b->old; size_t n = many_of(most(round(wide_ / 0.46), 2.));
    if (jetty < 0.05) return;
    joist.grain = 1;
    joist.bevel = 0.012;
    for (size_t j = 0; j <= n; j++) { double x = (wide_ - 0.15) * ((double)j / (double)n - 0.5); block(w, WOOD, x - 0.065, y - 0.05, z - 0.17, x + 0.065, y + jetty + 0.5, z - 0.02, joist); }
    block(w, WOOD, -wide_ / 2., y - 0.02, z - 0.02, wide_ / 2., y + jetty + 0.45, z + 0.02, b->old);
    // Braces from the wall below out to them.
    for (int e = 0; e < 2; e++) { double dy = jetty + 0.02, dz = jetty * 1.5 + 0.15, l = hypot(dy, dz); mason_block(w, WOOD, d3(-0.06, -0.05, 0.), d3(0.06, 0.05, l), &b->up, MAP(braced, (Leaning){e ? wide_ / 2. - 0.14 : -wide_ / 2. + 0.14, y + jetty, z - 0.17 - dz, dy, dz, l})); }
}
/// Where its eaves are to the street, a gutter along them and a pipe down to the ground at one end.
static void gutter_put(const Build *b, double y0, double side) {
    Works *w = b->w; Mem *m = w->m; const RHouse *h = b->h; double wide_ = h->size.c[0], z = foot_of(h, h->storeys) - 0.02, r = 0.065, gy = y0 - 0.38 - r, wall = -h->size.c[1] / 2., last = foot_of(h, h->storeys - 1), jut = most(last + 0.1, 0.16); int n = b->level ? 4 : 8;
    for (int k = 0; k < n; k++) {
        double a = PI64 * (double)k / (double)n, e = PI64 * (double)(k + 1) / (double)n, p0 = -r * cos(a), p1 = -r * sin(a), q0 = -r * cos(e), q1 = -r * sin(e), l = hypot(q0 - p0, q1 - p1);
        mason_block(w, IRON, d3(-wide_ / 2. - 0.3, 0., -0.003), d3(wide_ / 2. + 0.3, l, 0.003), &b->bar, MAP(strip_long, (Leaning){0., gy + p0, z + p1, q0 - p0, q1 - p1, l}));
    }
    // One storey has no jetty for the pipe to go in under: it goes straight down, never back up.
    const D2 LINE[] = {d2(gy, z - r), d2(gy, z - r - 0.10), d2(y0 - 0.075, z - r - 0.42), d2(y0 - 0.075, jut), d2(wall - 0.075, least(most(last - 0.35, 0.5), jut)), d2(wall - 0.075, 0.16), d2(wall - 0.20, 0.06)};
    for (size_t i = 0; i + 1 < COUNT(LINE); i++) {
        double y = LINE[i].c[0], up = LINE[i].c[1], dy = LINE[i + 1].c[0] - y, dz = LINE[i + 1].c[1] - up, l = hypot(dy, dz); size_t seg = b->level ? 6 : 10;
        if (l < 0.02) continue;
        Map at = MAP(piped, (Leaning){side * (wide_ / 2. - 0.12), y, up, dy / l, dz / l, l});
        mason_turned(w, IRON, D2S(d2(0.042, -0.015), d2(0.042, l + 0.015)), seg, (Swell){0}, at);
        for (size_t j = 1, many = many_of(floor(l / 1.6)); j <= many; j++) { double t = l * (double)j / (double)(many + 1); mason_turned(w, IRON, D2S(d2(0.042, t - 0.03), d2(0.054, t - 0.028), d2(0.054, t + 0.028), d2(0.042, t + 0.03)), seg, (Swell){0}, at); }
    }
}
static void lantern_put(const Build *b, double x, double y, double z) {
    Works *w = b->w; Mem *m = w->m; double r = 0.085; Map at = MOVED(x, y - 0.25, z);
    block(w, IRON, x - 0.011, y - 0.30, z + 0.30, x + 0.011, y + 0.02, z + 0.322, b->bar);
    block(w, IRON, x - 0.007, y - 0.257, z + 0.22, x + 0.007, y - 0.243, z + 0.31, b->bar);
    mason_turned(w, IRON, D2S(d2(0., 0.235), d2(0.02, 0.225), d2(r * 1.35, 0.15), d2(r * 1.35, 0.14), d2(0., 0.14)), 8, (Swell){0}, at);
    mason_turned(w, IRON, D2S(d2(0., -0.02), d2(r, -0.02), d2(r * 1.1, 0.), d2(r, 0.008), d2(0., 0.008)), 8, (Swell){0}, at);
    for (int i = 0; i < 4; i++) { double q = ((double)i + 0.5) * HALF_PI, c = cos(q) * r, d = sin(q) * r; mason_block(w, IRON, d3(c - 0.005, d - 0.005, 0.), d3(c + 0.005, d + 0.005, 0.145), &b->bar, at); }
    mason_turned(w, LIGHT, D2S(d2(0., 0.02), d2(0.018, 0.022), d2(0.026, 0.05), d2(0.012, 0.09), d2(0., 0.115)), 10, (Swell){0}, at);
}
/// Cloth over what is laid out to be sold, on two arms.
static D2 awning(double y, double top, size_t i, double u) { return d2(y - 0.98 * u, top - 0.42 * u - 0.07 * (u * (1. - u) * 4.) * (0.75 + 0.25 * ((double)(i * 7 % 5) / 4.))); }
static void awning_put(const Build *b, const Hole *g, double y) {
    Works *w = b->w; double mid = g->x - b->h->size.c[0] / 2., half = g->wide / 2. + 0.18, top = least(g->up + g->high + 0.34, high_of(b->h, 0) - 0.12), out = 0.98, drop = 0.42; size_t n = many_of(most(round((half * 2.) / 0.26), 3.)), parts = b->level > 1 ? 1 : 5; double step = half * 2. / (double)n;
    for (size_t i = 0; i < n; i++) {
        double x0 = mid - half + step * (double)i, low;
        // It hangs a little between wall and rail, and each breadth of it for itself.
        for (size_t j = 0; j < parts; j++) { D2 p = awning(y, top, i, (double)j / (double)parts), q = awning(y, top, i, (double)(j + 1) / (double)parts); double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]); mason_block(w, CURTAIN, d3(0.002, 0., -0.002), d3(step - 0.002, l, 0.002), &NONE, MAP(strip, (Leaning){x0, p.c[0], p.c[1], q.c[0] - p.c[0], q.c[1] - p.c[1], l})); }
        low = FROM(w->d, 0.13, 0.17);
        block(w, CURTAIN, x0 + 0.004, y - out - 0.004, top - drop - low, x0 + step - 0.004, y - out + 0.001, top - drop + 0.004, NONE);
    }
    block(w, WOOD, mid - half, y - out - 0.002, top - drop - 0.034, mid + half, y - out + 0.034, top - drop - 0.004, b->old);
    for (int e = 0; e < 2; e++) { double dz = 0.55 - drop + 0.42, l = hypot(out, dz); mason_block(w, IRON, d3(-0.010, -0.010, 0.), d3(0.010, 0.010, l - 0.03), &b->bar, MAP(armed, (Leaning){e ? mid + half - 0.05 : mid - half + 0.05, y, top - drop - dz, out, dz, l})); }
}
/// What is sold there on a board over the street.
static void board_put(const Build *b, double sx, double y) {
    Works *w = b->w; double z = least(2.75, high_of(b->h, 0) - 0.3); Cut wide_ = b->old, edge = b->old;
    block(w, IRON, sx - 0.013, y - 1.0, z, sx + 0.013, y + 0.02, z + 0.026, b->bar);
    mason_block(w, IRON, d3(-0.009, -0.009, 0.), d3(0.009, 0.009, 0.62 * 1.12), &b->bar, MAP(held_up, (Leaning){.x = sx, .y = y + 0.01, .z = z - 0.42}));
    for (int i = 0; i < 2; i++) { double q = i ? -0.36 : -0.90; block(w, IRON, sx - 0.005, y + q - 0.005, z - 0.07, sx + 0.005, y + q + 0.005, z + 0.01, b->bar); }
    wide_.grain = edge.grain = 1;
    wide_.bevel = 0.008;
    block(w, WOOD, sx - 0.02, y - 0.98, z - 0.52, sx + 0.02, y - 0.28, z - 0.06, wide_);
    for (int i = 0; i < 2; i++) { double zz = i ? z - 0.07 : z - 0.53; block(w, WOOD, sx - 0.032, y - 1.0, zz - 0.012, sx + 0.032, y - 0.26, zz + 0.022, edge); }
}
/// A window under the gable, its frame before the beams.
static void gable_put(const Build *b, double y0) {
    Works *w = b->w; double z = foot_of(b->h, b->h->storeys) + b->h->ridge * 0.20, hw = 0.36, h = least(b->h->ridge * 0.30, 1.1);
    block(w, WOOD, -hw - 0.08, y0 - 0.07, z - 0.09, hw + 0.08, y0 + 0.02, z, b->old);
    block(w, WOOD, -hw - 0.08, y0 - 0.06, z + h, hw + 0.08, y0 + 0.02, z + h + 0.09, b->old);
    block(w, WOOD, -hw - 0.08, y0 - 0.05, z, -hw, y0 + 0.02, z + h, b->old);
    block(w, WOOD, hw, y0 - 0.05, z, hw + 0.08, y0 + 0.02, z + h, b->old);
    block(w, WOOD, -0.02, y0 - 0.045, z, 0.02, y0 - 0.02, z + h, b->old);
    for (int q = 1; q < 4; q++) { double zz = z + h * (double)q / 4.; block(w, WOOD, -hw, y0 - 0.04, zz - 0.01, hw, y0 - 0.022, zz + 0.01, b->bar); }
    mason_pane(w, GLASS, d2(-hw, z), d2(hw, z + h), y0 - 0.024, FLAT_);
    // It is dark behind it: a sheet of iron there would mirror the sky.
    block(w, WOOD, -hw, y0 - 0.016, z, hw, y0 - 0.012, z + h, b->bar);
}
Mesh house_mesh(Mem *m, const RHouse *h, uint8_t part, uint8_t level) {
    Works w = mason_new(m, h->seed, 0x4006, level, HOUSE_PARTS); Fronts all = fronts(m, h); double wide_ = h->size.c[0], deep = h->size.c[1], knock = 0.04 + 0.12 * h->age;
    Build b = {.w = &w, .h = h, .level = level, .old = cut_knock(BOARD, knock), .up = cut_grain(cut_knock(BOARD, knock), 2), .bar = CUT(0.004, 0.001, 0., 0, 0.)};
    if (!h->storeys) return mason_lent(&w, part);
    for (size_t i = 0; i < all.n; i++) { b.f = &all.p[i]; for (size_t j = 0; j < b.f->holes.n; j++) hole_put(&b, &b.f->holes.p[j]); }
    for (size_t i = 1; i < h->storeys; i++) jetty_put(&b, i);
    double y0 = -deep / 2. - h->jetty * (double)(h->storeys - 1), side = h->seed & 1 ? 1. : -1., mid = (y0 + deep / 2.) / 2.; bool gabled = IS(h->front, "gable");
    if (gabled && h->ridge > 1.9) gable_put(&b, y0);
    // Pots on the chimney.
    // The middle of its stack, which is a wall that stands across (call/house.c).
    double cx = side * wide_ * (gabled ? 0.26 : 0.33) - 0.25, cy = gabled ? deep * 0.16 : mid + (deep / 2. - y0) * 0.16, top = foot_of(h, h->storeys) + h->ridge * 1.10 + 1.1;
    block(&w, STONE, cx - 0.33, cy - 0.55, top - 0.02, cx + 0.33, cy + 0.55, top + 0.09, CUT(0.012, 0.006, 0., 1, 0.2));
    for (int q = 0; q < 2; q++) { double t = FROM(w.d, 0.32, 0.5); mason_turned(&w, CLAY, D2S(d2(0., 0.), d2(0.13, 0.), d2(0.105, t * 0.8), d2(0.135, t * 0.86), d2(0.135, t), d2(0.09, t), d2(0.085, t * 0.5), d2(0., t * 0.5)), 14, (Swell){0}, MOVED(cx, cy + (q ? 0.24 : -0.24), top + 0.08)); }
    if (!gabled && level < 3) gutter_put(&b, y0, side);
    // A lantern beside the door.
    const Front *f = &all.p[0]; const Hole *door = &AT(f->holes, 0), *shown = f->holes.n > 1 ? &f->holes.p[1] : NULL; double x = door->x - wide_ / 2., s = x < 0. ? 1. : -1.;
    if (h->lit > 0.) lantern_put(&b, x + s * (door->wide / 2. + 0.30), f->y, 1.95);
    if (shown && h->shop && h->lit > 0.) awning_put(&b, shown, f->y);
    // On the door's other side: here it would hang through the awning.
    if (h->shop) board_put(&b, x - s * (door->wide / 2. + 0.28), f->y);
    return mason_lent(&w, part);
}
