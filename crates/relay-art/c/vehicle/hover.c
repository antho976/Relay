// A hovercraft: an air-filled skirt of fingers under a flat hull, a cabin of plates with doors that slide, two fans in
// rings behind it with the vanes that steer, a lift fan in the deck.
// The C of src/vehicle/hover.rs.
#include "vehicle/parts.h"
#include "vehicle/keel.h"

typedef struct { D2 a; D2 b; } Tup1;
LIST(Tup1, Tup1s);
typedef struct { double a; double b; double c; double d; double e; double f; } Tup2;
LIST(Tup2, Tup2s);
typedef struct { double all; D2s o; Reals l; } EdgeAt;
static D2 edge_at(const EdgeAt *me, double s) {
    s = around(s, me->all);
    for (size_t i = 0; i < me->o.n; i++) {
        if (s <= AT(me->l, i)) {
            D2 a = AT(me->o, i), b = AT(me->o, (i + 1) % me->o.n);
            double t = s / most(AT(me->l, i), 1e-9);
            return d2(mix(a.c[0], b.c[0], t), mix(a.c[1], b.c[1], t));
        }
        s -= AT(me->l, i);
    }
    return AT(me->o, 0);
}

/// The hull's edge seen from above, counter-clockwise, at `n` even steps, each with its way out.
static Tup1s edge(Mem *mem, size_t n, double inn) {
    D2s o = drawn_round(mem, THE(D3s, {{-1.72, 4.05, 0.42}}, {{-1.86, 2.4, 1.}}, {{-1.86, -2.3, 2.2}}, {{-1.18, -4.02, 0.95}}, {{0., -4.26, 2.}},
        {{1.18, -4.02, 0.95}}, {{1.86, -2.3, 2.2}}, {{1.86, 2.4, 1.}}, {{1.72, 4.05, 0.42}}), 10);

    if (drawn_area(o) < 0.) TURNED_ROUND(o);
    Reals l = {0};
    for (size_t i = 0; i < o.n; i++) { D2 a = AT(o, i), b = AT(o, (i + 1) % o.n); PUSH(mem, l, hypot(b.c[0] - a.c[0], b.c[1] - a.c[1])); }
    double all = -0.;
    EACH(double, x, l) all += x;
    EdgeAt at = {all, o, l};
    // Begun at the middle of the stern, so that its halves are alike.
    bool any = false;
    double s0 = 0.;
    for (size_t i2 = 0; i2 < 4000; i2++) {
        double x2 = all * (double)i2 / 4000.;
        if (edge_at(&at, x2).c[1] > 3.) { if (!any || before(fabs(edge_at(&at, x2).c[0]), fabs(edge_at(&at, s0).c[0]))) { s0 = x2; any = true; } }
    }
    Tup1s all2 = {0};
    for (size_t i3 = 0; i3 < n; i3++) {
        double s = s0 + all * (double)i3 / (double)n;
        D2 a = edge_at(&at, s - 0.10), b = edge_at(&at, s + 0.10), d = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        double k = hypot(d.c[0], d.c[1]);
        D2 w = d2(d.c[1] / k, -d.c[0] / k), p = edge_at(&at, s);
        PUSH(mem, all2, (Tup1){d2(p.c[0] - w.c[0] * inn, p.c[1] - w.c[1] * inn), w});
    }
    return all2;
}

static Rings hoops(Mem *mem, Tup1s e, D2s prof) {
    Rings rings = {0};
    EACH(D2, q, prof) {
        double z = q.c[0], o = q.c[1];
        D3s ring = {0};
        EACH(Tup1, l, e) { D2 p = l.a, w = l.b; PUSH(mem, ring, d3(p.c[0] + w.c[0] * o, p.c[1] + w.c[1] * o, z)); }
        PUSH(mem, rings, ring);
    }
    return rings;
}

/// A wall between four corners, the lower left first as it is seen from outside, measured in metres from there.
typedef struct { D3s c; double w, h; } Wall;
static Wall wall_new(D3s c) {
    return (Wall){.c = c, .w = (dlen(dsub(AT(c, 1), AT(c, 0))) + dlen(dsub(AT(c, 2), AT(c, 3)))) / 2.,
        .h = (dlen(dsub(AT(c, 3), AT(c, 0))) + dlen(dsub(AT(c, 2), AT(c, 1)))) / 2.};
}
static D3 wall_at(const Wall *k, D2 q) {
    double u = q.c[0] / k->w, v = q.c[1] / k->h;
    return dlerp(dlerp(AT(k->c, 0), AT(k->c, 1), u), dlerp(AT(k->c, 3), AT(k->c, 2), u), v);
}
/// By shares of its breadth and height.
static D2s wall_part(Mem *mem, const Wall *k, D2 a, D2 b, double r) {
    return drawn_boxed(mem, a.c[0] * k->w, a.c[1] * k->h, b.c[0] * k->w, b.c[1] * k->h, r);
}
static D2s wall_whole(Mem *mem, const Wall *k) { return KEPT(mem, D2s, {{0., 0.}}, {{k->w, 0.}}, {{k->w, k->h}}, {{0., k->h}}); }
typedef struct { const Wall *k; } WallFrameS;
static D3 wall_frame_s(const void *of, D2 q) { const WallFrameS *me = of; return wall_at(me->k, q); }

static Stand wall_frame(const Wall *k, D2 q) {
    WallFrameS s = {k};
    return stand_along(wall_at(k, q), surf_way((Surf){wall_frame_s, &s}, q), dsub(AT(k->c, 1), AT(k->c, 0)));
}

static void cabin(Craft *b);
static void fan(Craft *b);
static void outfit(Craft *b);
static void bow(Craft *b);
static void roof(Craft *b);

void hover_hovercraft(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    craft_bone(b, c, "root", d3(0., 0., 1.0), d3(0., 0., 1.));
    // ---- the skirt: a full bag over fingers that hang side by side
    size_t per = b->coarse > 1.6 ? 4 : 8, fingers = 76;
    Tup1s e = edge(mem, fingers * per, 0.);
    // Its foot goes in as far as the sheet inside: from below no finger is open.
    D3s prof = KEPT(mem, D3s, {{0.016, -0.066, 0.}}, {{0.0, 0.015, 0.75}}, {{0.012, 0.045, 0.95}}, {{0.10, 0.085, 1.}}, {{0.22, 0.140, 1.}}, {{0.34, 0.195, 0.95}},
        {{0.42, 0.225, 0.75}}, {{0.465, 0.230, 0.35}}, {{0.485, 0.205, 0.05}}, {{0.505, 0.215, 0.}}, {{0.55, 0.275, 0.}}, {{0.63, 0.315, 0.}},
        {{0.72, 0.300, 0.}}, {{0.80, 0.235, 0.}}, {{0.86, 0.130, 0.}}, {{0.885, 0.030, 0.}});
    Rings rings = {0};
    EACH(D3, p, prof) {
        double z = p.c[0], o = p.c[1], k = p.c[2];
        D3s ring = {0};
        for (size_t i = 0; i < e.n; i++) {
            Tup1 l = AT(e, i);
            D2 p2 = l.a, w = l.b;
            double f = (double)(i % per) / (double)per, swell = pow(fabs(sin(PI * f)), 0.65), o2 = o - 0.085 * k * (1. - swell);
            // The bag sags a little between what holds it.
            o2 = o2 + 0.006 * (1. - k) * sin(TAU * (double)i / (double)per / 4.);
            PUSH(mem, ring, d3(p2.c[0] + w.c[0] * o2, p2.c[1] + w.c[1] * o2, z + 0.012 * k * (1. - swell)));
        }
        PUSH(mem, rings, ring);
    }
    shell_loft(craft_on(b, c, RUBBER), rings, true, false, false);
    e = edge(mem, craft_sides(b, 152, 4), 0.);
    // Its inside at the foot, a strip that clamps it with bolts, one at the seam.
    shell_loft(craft_on(b, c, RUBBER), hoops(mem, e, THE(D2s, {{0.45, -0.25}}, {{0.012, -0.055}})), true, true, false);
    shell_loft(craft_on(b, c, METAL), hoops(mem, e, THE(D2s, {{0.872, 0.035}}, {{0.872, 0.062}}, {{0.912, 0.062}}, {{0.915, 0.035}})), true, false,
        false);
    shell_loft(craft_on(b, c, TRIM), hoops(mem, e, THE(D2s, {{0.484, 0.200}}, {{0.484, 0.224}}, {{0.512, 0.228}}, {{0.512, 0.200}})), true, false,
        false);
    size_t step = b->coarse > 1.6 ? 6 : 2;
    for (size_t i = 0; i < e.n; i++) {
        if (i % step != 0) continue;
        Tup1 l = AT(e, i);
        D2 p2 = l.a, w = l.b;
        shell_stud(craft_on(b, c, STEEL), d3(p2.c[0] + w.c[0] * 0.0605, p2.c[1] + w.c[1] * 0.0605, 0.892), d3(w.c[0], w.c[1], 0.), 0.011, 6);
    }
    // ---- the hull's side and its deck
    shell_loft(craft_on(b, c, PAINT), hoops(mem, e, THE(D2s, {{0.90, 0.030}}, {{0.93, 0.055}}, {{1.045, 0.055}}, {{1.085, 0.035}}, {{1.100, -0.005}},
        {{1.100, -0.09}}, {{1.085, -0.10}}, {{1.06, -0.10}})), true, false, false);
    shell_loft(craft_on(b, c, SECOND), hoops(mem, e, THE(D2s, {{0.955, 0.0555}}, {{0.957, 0.0585}}, {{1.003, 0.0585}}, {{1.005, 0.0555}})), true,
        false, false);
    D2s deck = {0};
    Tup1s l = edge(mem, craft_sides(b, 96, 4), 0.095);
    EACH(Tup1, q, l) PUSH(mem, deck, q.a);
    shell_slab(craft_on(b, c, TRIM), HERE, deck, 0.90, 1.066, 0.);
    // ---- the cabin
    cabin(b);
    // ---- the engines' house, louvred
    double x0 = 0.92, y0 = 1.02, y1 = 2.42, z0 = 1.06, z1 = 1.80;
    D2s o = drawn_round(mem, THE(D3s, {{y0, z0, 0.}}, {{y1, z0, 0.}}, {{y1, z1 - 0.26, 0.05}}, {{y1 - 0.30, z1, 0.08}}, {{y0, z1, 0.03}}), 3);
    Stand side = (Stand){d3(0., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    shell_slab(craft_on(b, c, PAINT), side, o, -x0, x0, 0.025);
    Craft *half = craft_half(b);
    shell_block(craft_on(half, c, TRIM), stand_move(side, d3(0., 0., x0)), d3(y0 + 0.14, z0 + 0.16, 0.), d3(y1 - 0.24, z1 - 0.14, 0.004), 0.);
    for (size_t i2 = 0; i2 < 8; i2++) {
        double z = z0 + 0.20 + 0.056 * (double)i2;
        shell_block(craft_on(half, c, PAINT), (Stand){d3(x0 + 0.010, 0., z), d3(0., 1., 0.), dunit(d3(-0.55, 0., 1.)), dunit(d3(1., 0., 0.55))},
            d3(y0 + 0.13, -0.024, -0.004), d3(y1 - 0.23, 0.024, 0.006), 0.002);
    }
    FOR(Tup1, k, {d2(y0 + 0.10, z0 + 0.12), d2(y1 - 0.20, z0 + 0.155)}, {d2(y0 + 0.10, z1 - 0.135), d2(y1 - 0.20, z1 - 0.10)}) {
        D2 a = k.a, e2 = k.b;
        shell_block(craft_on(half, c, PAINT), stand_move(side, d3(0., 0., x0)), d3(a.c[0], a.c[1], 0.), d3(e2.c[0], e2.c[1], 0.022), 0.006);
    }
    // A lid over each engine with its latches, a pipe with a flap out of it.
    shell_block(craft_on(half, c, PAINT), stand_at(d3(0.47, 0., z1)), d3(-0.36, y0 + 0.10, 0.), d3(0.36, y1 - 0.42, 0.028), 0.010);
    FOR(double, y, y0 + 0.28, y1 - 0.62) {
        shell_block(craft_on(half, c, STEEL), stand_at(d3(0.83, y, z1 + 0.018)), d3(-0.02, -0.035, -0.02), d3(0.022, 0.035, 0.018), 0.005);
    }
    D3s l2 = drawn_curve(mem, THE(D3s, {{0.60, y1 - 0.55, z1}}, {{0.60, y1 - 0.55, z1 + 0.16}}, {{0.62, y1 - 0.47, z1 + 0.27}},
        {{0.66, y1 - 0.34, z1 + 0.31}}), 5);
    shell_tube(craft_on(half, c, STEEL), l2, 0.052, 14);
    gear_mouth(half, c, stand_along(dadd(LAST(l2), d3(0.012, 0.035, 0.01)), d3(0.25, 0.8, 0.22), d3(1., 0., 0.)), 0.054, 0.06);
    fan(half);
    outfit(half);
    craft_pair(b, half);
    // ---- what stands between the fans, the lift fan's mouth before the engines
    shell_slab(craft_on(b, c, PAINT), side, drawn_round(mem, THE(D3s, {{2.62, 1.06, 0.}}, {{3.62, 1.06, 0.}}, {{3.50, 1.62, 0.12}},
        {{3.20, 2.55, 0.10}}, {{2.92, 2.55, 0.10}}, {{2.74, 1.62, 0.12}}), 3), -0.055, 0.055, 0.02);
    bow(b);
    roof(b);
    car_plate(b, c, d3(0., 4.112, 0.98), d3(0., 1., 0.), 1.);
    craft_point(b, "driver", "hull", d3(0.42, -1.45, 1.55), d3(0., 0., 0.));
}

typedef struct { Tup2s lev; } CabinP;
static D3 cabin_p(const CabinP *me, size_t l, size_t k, double s) {
    Tup2 v = AT(me->lev, l);
    return k == 0 ? d3(s * v.b, v.c, v.a) : k == 1 ? d3(s * v.d, v.e, v.a) : d3(s * v.d, v.f, v.a);
}

typedef struct { Wall nose; } CabinAt;
static D3 cabin_at(const void *of, D2 q) { const CabinAt *me = of; return wall_at(&me->nose, q); }

typedef struct { Wall w; } CabinAt2;
static D3 cabin_at2(const void *of, D2 q) { const CabinAt2 *me = of; return wall_at(&me->w, q); }

typedef struct { Wall back; } CabinAt3;
static D3 cabin_at3(const void *of, D2 q) { const CabinAt3 *me = of; return wall_at(&me->back, q); }

typedef struct { double k; double z; } CabinOF;
static D3 cabin_o_f(const CabinOF *me, double x, double y) { return d3(x * me->k, -0.6 + (y + 0.6) * me->k, me->z); }

typedef struct { Mem *mem; Tup2s lev; } CabinO;
static D3s cabin_o(const CabinO *me, double z, double k) {
    CabinOF f = {k, z};
    Tup2 v = AT(me->lev, 2);
    return KEPT(me->mem, D3s, cabin_o_f(&f, -v.b, v.c), cabin_o_f(&f, v.b, v.c), cabin_o_f(&f, v.d, v.e), cabin_o_f(&f, v.d, v.f),
        cabin_o_f(&f, -v.d, v.f), cabin_o_f(&f, -v.d, v.e));
}

typedef struct { Wall w2; } CabinAt4;
static D3 cabin_at4(const void *of, D2 q) { const CabinAt4 *me = of; return wall_at(&me->w2, q); }

typedef struct { Wall w2; } CabinAt5;
static D3 cabin_at5(const void *of, D2 q) { const CabinAt5 *me = of; return wall_at(&me->w2, q); }

typedef struct { D3 low; D3 x; D3 y; } CabinAt6;
static D3 cabin_at6(const void *of, D2 q) { const CabinAt6 *me = of; return dmad(dmad(me->low, me->x, q.c[0]), me->y, q.c[1]); }

typedef struct { D3 low; D3 x; D3 y; } CabinTo;
static D2 cabin_to(const CabinTo *me, D3 a) { return d2(ddot(dsub(a, me->low), me->x), ddot(dsub(a, me->low), me->y)); }

typedef struct { Wall w2; } CabinAt7;
static D3 cabin_at7(const void *of, D2 q) { const CabinAt7 *me = of; return wall_at(&me->w2, q); }

typedef struct { Wall w2; const CabinAt7 *at7; } CabinOut;
static D3 cabin_out(const void *of, D2 q) {
    const CabinOut *me = of;
    return dmad(wall_at(&me->w2, q), surf_way((Surf){cabin_at7, me->at7}, q), 0.014);
}

typedef struct { Wall w2; const CabinOut *out2; const CabinAt7 *at7; } CabinH;
static D3 cabin_h(const CabinH *me, double t, double o) {
    D2 q = d2(me->w2.w * 0.405, me->w2.h * t);
    return dmad(cabin_out(me->out2, q), surf_way((Surf){cabin_at7, me->at7}, q), o);
}

typedef struct { Wall w2; } CabinQ;
static D3 cabin_q(const CabinQ *me, double u) { return dadd(wall_at(&me->w2, d2(me->w2.w * u, me->w2.h)), d3(0.03, 0., 0.06)); }

static D2s drawn(Mem *mem, const Wall *w, double by);

static void cabin(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    // Corners at three heights: (half breadth in front, front, half breadth, where the corner ends, back).
    Tup2s lev = KEPT(mem, Tup2s, {1.07, 0.84, -2.70, 1.30, -2.02, 0.92}, {1.66, 0.86, -2.80, 1.258, -2.06, 0.90},
        {2.56, 0.70, -2.02, 1.195, -1.42, 0.84});
    CabinP p = {lev};
    Lay l = craft_lay(b, 0.30);
    Lay lay = (Lay){.step = l.step, .gap = 0.002, .r = 0.006, .deep = 0.035, .out = l.out, .back = true, .flip = l.flip};
    // The front under the glass with a grating, the windscreen, each of one plane.
    Wall nose = wall_new(THE(D3s, cabin_p(&p, 0, 0, -1.), cabin_p(&p, 0, 0, 1.), cabin_p(&p, 1, 0, 1.), cabin_p(&p, 1, 0, -1.)));
    CabinAt at = {nose};
    D2s vent = wall_part(mem, &nose, d2(0.22, 0.28), d2(0.78, 0.72), 0.03);
    shell_panel(craft_on(b, c, PAINT), (Surf){cabin_at, &at}, wall_whole(mem, &nose), THE(Outlines, vent), lay);
    shell_panel(craft_on(b, c, TRIM), (Surf){cabin_at, &at}, vent, (Outlines){0}, (Lay){.step = l.step, .out = -0.05, .back = l.back, .flip = l.flip});
    for (size_t i = 0; i < 5; i++) {
        double v = 0.34 + 0.08 * (double)i;
        Stand f = wall_frame(&nose, d2(nose.w * 0.5, nose.h * v));
        shell_block(craft_on(b, c, TRIM), stand_turn(f, 0, 30.), d3(-nose.w * 0.285, -0.022, -0.012), d3(nose.w * 0.285, 0.022, -0.004), 0.002);
    }
    Wall w = wall_new(THE(D3s, cabin_p(&p, 1, 0, -1.), cabin_p(&p, 1, 0, 1.), cabin_p(&p, 2, 0, 1.), cabin_p(&p, 2, 0, -1.)));
    CabinAt2 at2 = {w};
    Outlines holes = KEPT(mem, Outlines, wall_part(mem, &w, d2(0.045, 0.075), d2(0.485, 0.93), 0.05),
        wall_part(mem, &w, d2(0.515, 0.075), d2(0.955, 0.93), 0.05));
    shell_panel(craft_on(b, c, PAINT), (Surf){cabin_at2, &at2}, wall_whole(mem, &w), holes, lay);
    EACH(D2s, h, holes) car_glaze(b, c, (Surf){cabin_at2, &at2}, h, 0.022, 0.2);
    truck_wipers(b, c, (Surf){cabin_at2, &at2}, THE(D2s, {{w.w * 0.46, 0.36}}, {{w.w * 0.93, 0.36}}), w.h * 0.10, 0.50);
    Wall back = wall_new(THE(D3s, cabin_p(&p, 0, 2, 1.), cabin_p(&p, 0, 2, -1.), cabin_p(&p, 2, 2, -1.), cabin_p(&p, 2, 2, 1.)));
    CabinAt3 at3 = {back};
    D2s win = wall_part(mem, &back, d2(0.14, 0.60), d2(0.86, 0.90), 0.06);
    shell_panel(craft_on(b, c, PAINT), (Surf){cabin_at3, &at3}, wall_whole(mem, &back), THE(Outlines, win), lay);
    car_glaze(b, c, (Surf){cabin_at3, &at3}, win, 0.022, 0.2);
    // Its roof, a shallow box with ribs, gutters round it.
    CabinO o = {mem, lev};
    shell_loft(craft_on(b, c, PAINT), THE(Rings, cabin_o(&o, 2.52, 1.0), cabin_o(&o, 2.545, 1.03), cabin_o(&o, 2.585, 1.03), cabin_o(&o, 2.635, 0.985),
        cabin_o(&o, 2.665, 0.90)), true, true, true);
    Craft *half = craft_half(b);
    Wall w2 = wall_new(THE(D3s, cabin_p(&p, 0, 0, 1.), cabin_p(&p, 0, 1, 1.), cabin_p(&p, 1, 1, 1.), cabin_p(&p, 1, 0, 1.)));
    CabinAt4 at4 = {w2};
    shell_panel(craft_on(half, c, PAINT), (Surf){cabin_at4, &at4}, wall_whole(mem, &w2), (Outlines){0}, lay);
    Stand f = wall_frame(&w2, d2(w2.w * 0.42, w2.h * 0.55));
    gear_bowl(half, c, stand_move(f, d3(0., 0., 0.012)), 0.088, LAMP);
    shell_hoop(craft_on(half, c, TRIM), f, THE(D2s, {{0.085, 0.}}, {{0.115, 0.002}}, {{0.115, 0.020}}, {{0.096, 0.024}}), 20);
    w2 = wall_new(THE(D3s, cabin_p(&p, 1, 0, 1.), cabin_p(&p, 1, 1, 1.), cabin_p(&p, 2, 1, 1.), cabin_p(&p, 2, 0, 1.)));
    CabinAt5 at5 = {w2};
    D2s win2 = drawn(mem, &w2, 0.055);
    shell_panel(craft_on(half, c, PAINT), (Surf){cabin_at5, &at5}, wall_whole(mem, &w2), THE(Outlines, win2), lay);
    car_glaze(half, c, (Surf){cabin_at5, &at5}, win2, 0.022, 0.2);
    // What is left between the corner, which is bent at the foot of the glass, and the straight edge of the side.
    D3 low = cabin_p(&p, 0, 1, 1.), mid = cabin_p(&p, 1, 1, 1.), top = cabin_p(&p, 2, 1, 1.), x = dunit(dsub(top, low));
    D3 out = dunit(dcross(dsub(cabin_p(&p, 0, 2, 1.), low), x)), y = dcross(out, x);
    CabinAt6 at6 = {low, x, y};
    CabinTo to = {low, x, y};
    shell_panel(craft_on(half, c, PAINT), (Surf){cabin_at6, &at6}, THE(D2s, cabin_to(&to, low), cabin_to(&to, top), cabin_to(&to, mid)), (Outlines){0},
        lay);
    // The side in one plane: a door in it that slides back, a window behind.
    w2 = wall_new(THE(D3s, cabin_p(&p, 0, 1, 1.), cabin_p(&p, 0, 2, 1.), cabin_p(&p, 2, 2, 1.), cabin_p(&p, 2, 1, 1.)));
    CabinAt7 at7 = {w2};
    D2s door = wall_part(mem, &w2, d2(0.10, 0.045), d2(0.44, 0.955), 0.07);
    win2 = wall_part(mem, &w2, d2(0.53, 0.47), d2(0.93, 0.885), 0.06);
    shell_panel(craft_on(half, c, PAINT), (Surf){cabin_at7, &at7}, wall_whole(mem, &w2), THE(Outlines, AGAIN(mem, door), AGAIN(mem, win2)), lay);
    car_glaze(half, c, (Surf){cabin_at7, &at7}, win2, 0.022, 0.2);
    craft_bone(half, "door_l", c, wall_at(&w2, d2(w2.w * 0.10, w2.h * 0.5)), d3(0., 0., 1.));
    D2s hole = wall_part(mem, &w2, d2(0.135, 0.50), d2(0.405, 0.90), 0.05);
    Lay d = (Lay){.step = lay.step, .gap = lay.gap, .r = lay.r, .deep = lay.deep, .out = 0.014, .back = lay.back, .flip = lay.flip};
    shell_panel(craft_on(half, "door_l", PAINT), (Surf){cabin_at7, &at7}, door, THE(Outlines, hole), d);
    CabinOut out2 = {w2, &at7};
    car_glaze(half, "door_l", (Surf){cabin_out, &out2}, hole, 0.022, 0.2);
    shell_panel(craft_on(half, "door_l", PAINT), (Surf){cabin_out, &out2}, wall_part(mem, &w2, d2(0.145, 0.10), d2(0.395, 0.42), 0.05), (Outlines){0},
        (Lay){.step = lay.step, .r = 0.006, .deep = 0.010, .out = 0.010, .flip = lay.flip});
    CabinH h2 = {w2, &out2, &at7};
    shell_tube(craft_on(half, "door_l", STEEL), THE(D3s, cabin_h(&h2, 0.36, 0.), cabin_h(&h2, 0.36, 0.045), cabin_h(&h2, 0.47, 0.045),
        cabin_h(&h2, 0.47, 0.)), 0.011, 8);
    FOR(double, v, 0.975, 0.022) {
        D2 a = d2(w2.w * 0.08, w2.h * v), e = d2(w2.w * 0.86, w2.h * v);
        shell_swept(craft_on(half, c, STEEL), THE(D3s, dmad(cabin_at7(&at7, a), surf_way((Surf){cabin_at7, &at7}, a), 0.012),
            dmad(cabin_at7(&at7, e), surf_way((Surf){cabin_at7, &at7}, e), 0.012)), drawn_boxed(mem, -0.012, -0.016, 0.018, 0.016, 0.004),
            d3(0., 0., 1.), false);
    }
    // A handrail along the roof, a mirror, a ring to throw.
    CabinQ q = {w2};
    shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, dadd(cabin_q(&q, 0.06), d3(-0.02, 0., -0.05)), cabin_q(&q, 0.08), cabin_q(&q, 0.5),
        cabin_q(&q, 0.92), dadd(cabin_q(&q, 0.94), d3(-0.02, 0., -0.05))), 4), 0.013, 8);
    f = stand_move(wall_frame(&w2, d2(w2.w * 0.73, w2.h * 0.245)), d3(0., 0., 0.055));
    size_t n = craft_sides(half, 28, 4);
    D2s o2 = {0};
    for (size_t i2 = 0; i2 <= 10; i2++) { double a = TAU * (double)i2 / 10. - 1.; PUSH(mem, o2, d2(0.215 + 0.052 * cos(a), 0.045 * sin(a))); }
    shell_hoop(craft_on(half, c, AMBER), f, o2, n);
    for (size_t i3 = 0; i3 < 4; i3++) {
        D2s o3 = {0};
        for (size_t i4 = 0; i4 <= 8; i4++) { double a = -1.6 + 3.2 * (double)i4 / 8.; PUSH(mem, o3, d2(0.215 + 0.055 * cos(a), 0.048 * sin(a))); }
        shell_part_turned(craft_on(half, c, SECOND), f, o3, 3, 90. * (double)i3 + 35., 90. * (double)i3 + 55.);
    }
    gear_mirror(half, c, d3(1.24, -1.86, 1.95), 1.25, TRIM);
    craft_pair(b, half);
    // ---- in it: a floor, seats, a desk with a wheel, levers
    shell_block(craft_on(b, c, CABIN), HERE, d3(-1.24, -2.5, 1.066), d3(1.24, 0.85, 1.085), 0.);
    FOR(double, x2, -0.55, 0.55) {
        shell_block(craft_on(b, c, CABIN), HERE, d3(x2 - 0.20, -1.45, 1.08), d3(x2 + 0.20, -1.05, 1.33), 0.02);
        gear_seat(b, c, stand_at(d3(x2, -1.25, 1.52)), 0.66, false);
    }
    FOR(double, x3, -0.62, 0., 0.62) gear_seat(b, c, stand_at(d3(x3, 0.30, 1.50)), 0.62, false);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.95, 0.08, 1.08), d3(0.95, 0.52, 1.36), 0.03);
    D2s desk = drawn_round(mem, THE(D3s, {{-2.62, 1.09, 0.}}, {{-1.98, 1.09, 0.05}}, {{-1.94, 1.60, 0.05}}, {{-2.10, 1.74, 0.03}},
        {{-2.66, 1.66, 0.02}}), 3);
    shell_slab(craft_on(b, c, CABIN), (Stand){d3(0., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, desk, -0.98, 0.98, 0.015);
    FOR(D2, q2, {{-0.62, 0.17}}, {{0., 0.20}}, {{0.24, 0.05}}) {
        double x4 = q2.c[0], w3 = q2.c[1];
        gear_screen(b, c, (Stand){d3(x4, -2.02, 1.678), d3(-1., 0., 0.), dunit(d3(0., -0.75, 0.65)), dunit(d3(0., 0.65, 0.75))}, w3, 0.075);
    }
    Stand f2 = stand_along(d3(0.55, -1.80, 1.72), d3(0., 0.80, 0.60), d3(1., 0., 0.));
    craft_bone(b, "steering", c, f2.o, f2.z);
    shell_rod(craft_on(b, c, CABIN), stand_of(f2, d3(0., 0., -0.24)), stand_of(f2, d3(0., 0., -0.02)), 0.03, 10);
    gear_steering(b, "steering", f2, 0.165);
    shell_block(craft_on(b, c, CABIN), HERE, d3(-0.10, -1.95, 1.08), d3(0.10, -1.20, 1.46), 0.03);
    craft_bone(b, "throttle", c, d3(0., -1.62, 1.44), d3(1., 0., 0.));
    FOR(double, x4, -0.035, 0.035) {
        shell_rod(craft_on(b, "throttle", STEEL), d3(x4, -1.62, 1.44), d3(x4, -1.66, 1.60), 0.008, 8);
        shell_turned(craft_on(b, "throttle", RED), stand_at(d3(x4, -1.66, 1.59)), THE(D2s, {{0.012, 0.}}, {{0.022, 0.015}}, {{0.020, 0.035}}, {{0.,
            0.042}}), 10);
    }
}

typedef struct { const Wall *w; } DrawnSkin;
static D3 drawn_skin(const void *of, D2 q) { const DrawnSkin *me = of; return wall_at(me->w, q); }

static D2s drawn(Mem *mem, const Wall *w, double by) {
    DrawnSkin of_ = {w};
    D2s o = car_drawn_in(mem, (Surf){drawn_skin, &of_}, wall_whole(mem, w), by);
    D3s ring = {0};
    EACH(D2, q, o) PUSH(mem, ring, d3(q.c[0], q.c[1], 0.05));
    return drawn_round(mem, ring, 3);
}

typedef struct { Stand f; double r; double a; } FanQ;
static D3 fan_q(const FanQ *me, double k, double z) { return stand_of(me->f, d3(k * me->r * cos(me->a), k * me->r * sin(me->a), z)); }

typedef struct { Mem *mem; } FanFoil;
static D2s fan_foil(const FanFoil *me, double s) {
    return KEPT(me->mem, D2s, {{0., -0.10 * s}}, {{0.018, -0.07 * s}}, {{0.022, 0.}}, {{0.012, 0.16 * s}}, {{0., 0.27 * s}}, {{-0.012, 0.16 * s}},
        {{-0.022, 0.}}, {{-0.018, -0.07 * s}});
}

static size_t b_n(size_t n);

/// A fan in its ring on the left, with the vanes behind it.
static void fan(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    double r = 0.86;
    D3 at = d3(0.955, 3.08, 2.14);
    Stand f = stand_along(at, d3(0., 1., 0.), d3(1., 0., 0.));
    size_t n = craft_sides(b, 56, 4);
    // A ring with a round lip before and thin behind.
    D2s o = {0};
    FOR(D2, q, {{r + 0.012, 0.42}}, {{r + 0.032, 0.42}}, {{r + 0.100, 0.05}}, {{r + 0.112, -0.15}}, {{r + 0.095, -0.235}}, {{r + 0.055, -0.265}},
        {{r + 0.018, -0.235}}, {{r, -0.16}}, {{r, 0.10}}, {{r + 0.012, 0.42}}) {
        PUSH(mem, o, q);
    }
    shell_hoop(craft_on(b, c, PAINT), f, o, n);
    shell_hoop(craft_on(b, c, SECOND), f, THE(D2s, {{r + 0.1115, -0.13}}, {{r + 0.114, -0.125}}, {{r + 0.110, -0.03}}, {{r + 0.107, -0.025}}), n);
    D2s o2 = {0};
    FOR(D2, q2, {{r + 0.002, 0.06}}, {{r - 0.004, 0.055}}, {{r - 0.004, -0.055}}, {{r + 0.002, -0.06}}) PUSH(mem, o2, q2);
    shell_hoop(craft_on(b, c, TRIM), f, o2, n);
    // It stands on two legs.
    FOR(double, y, -0.10, 0.26) {
        shell_slab(craft_on(b, c, PAINT), (Stand){d3(at.c[0], at.c[1] + y, 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
            THE(D2s, {{-0.42, 1.06}}, {{0.42, 1.06}}, {{0.30, 1.40}}, {{-0.30, 1.40}}), -0.05, 0.05, 0.015);
    }
    // What bears it: a pod on vanes from the ring.
    shell_turned(craft_on(b, c, METAL), f, THE(D2s, {{0.02, 0.06}}, {{0.120, 0.07}}, {{0.130, 0.12}}, {{0.125, 0.30}}, {{0.09, 0.40}}, {{0.03, 0.45}},
        {{0., 0.455}}), b_n(n));
    for (size_t i = 0; i < 5; i++) {
        double a = TAU * ((double)i + 0.25) / 5.;
        D3 d = dadd(dmul(f.x, cos(a)), dmul(f.y, sin(a)));
        shell_swept(craft_on(b, c, METAL), THE(D3s, dmad(dadd(at, d3(0., 0.21, 0.)), d, 0.11), dmad(dadd(at, d3(0., 0.21, 0.)), d, r + 0.004)),
            THE(D2s, {{-0.010, -0.06}}, {{0.002, -0.085}}, {{0.012, -0.05}}, {{0.010, 0.02}}, {{0., 0.085}}, {{-0.008, 0.01}}), d3(0., 1., 0.),
            false);
    }
    const char *p = "propeller_l";
    craft_bone(b, p, c, at, d3(0., 1., 0.));
    shell_turned(craft_on(b, p, METAL), f, THE(D2s, {{0., -0.30}}, {{0.045, -0.285}}, {{0.090, -0.22}}, {{0.125, -0.10}}, {{0.130, 0.02}},
        {{0.115, 0.05}}), b_n(n));
    for (size_t i2 = 0; i2 < 5; i2++) {
        double a = TAU * (double)i2 / 5.;
        D3 d = dadd(dmul(f.x, cos(a)), dmul(f.y, sin(a))), side = dcross(f.z, d);
        size_t m = 8;
        Rings rings = {0};
        for (size_t k = 0; k <= m; k++) {
            double t = (double)k / (double)m, rad = mix(0.10, r - 0.022, t);
            double w = (0.075 + 0.055 * sin(PI * pow(t, 0.7))) * (1. - 0.35 * ease(0.93, 1., t));
            double a2 = radians(mix(62., 24., pow(t, 0.7))), s = sin(a2), q3 = cos(a2);
            D3 x = dadd(dmul(side, q3), dmul(f.z, s)), y2 = dadd(dmul(side, -s), dmul(f.z, q3));
            D3s ring = {0};
            FOR(D2, q4, {{-1., 0.}}, {{-0.55, -0.055}}, {{0.1, -0.060}}, {{0.75, -0.045}}, {{1., 0.}}, {{0.7, 0.10}}, {{0.1, 0.13}},
                {{-0.55, 0.09}}) {
                PUSH(mem, ring, dadd(dmad(at, d, rad), dadd(dmul(x, q4.c[0] * w), dmul(y2, q4.c[1] * w * mix(2.0, 0.8, t)))));
            }
            PUSH(mem, rings, ring);
        }
        shell_loft(craft_on(b, p, TRIM), rings, true, true, true);
        Rings rings2 = {0}, l = PART(rings, m - 1, rings.n);
        EACH(D3s, r2, l) {
            D3 c2 = d3(0., 0., 0.);
            EACH(D3, p2, r2) c2 = dadd(c2, p2);
            D3 c3 = dmul(c2, 1. / (double)r2.n);
            D3s ring = {0};
            EACH(D3, p3, r2) { D3 d2 = dsub(p3, c3); PUSH(mem, ring, dmad(p3, dunit(d2), 0.0015)); }
            PUSH(mem, rings2, ring);
        }
        shell_loft(craft_on(b, p, AMBER), rings2, true, true, true);
    }
    // A guard before it: rings and spokes.
    FOR(double, k, 0.30, 0.50, 0.70) {
        D3s ring = {0};
        for (size_t i3 = 0; i3 <= b_n(n) * 2; i3++) {
            double a = TAU * (double)i3 / (double)(b_n(n) * 2);
            PUSH(mem, ring, stand_of(f, d3(k * r * 1.1 * cos(a), k * r * 1.1 * sin(a), -0.345 + 0.05 * k)));
        }
        shell_tube(craft_on(b, c, STEEL), ring, 0.005, 5);
    }
    for (size_t i3 = 0; i3 < 12; i3++) {
        double a = TAU * (double)i3 / 12.;
        FanQ q3 = {f, r, a};
        shell_tube(craft_on(b, c, STEEL), THE(D3s, fan_q(&q3, 0.10, -0.350), fan_q(&q3, 0.6, -0.335), fan_q(&q3, 1.06, -0.262)), 0.0055, 5);
    }
    // Vanes that steer, on their own posts, joined by a bar.
    Reals said = KEPT(mem, Reals, -0.44, 0., 0.44);
    for (size_t i4 = 0; i4 < said.n; i4++) {
        double x = AT(said, i4), h = sqrt(r * r - x * x);
        const char *n2 = craft_name(mem, "vane_%zu_l", i4 + 1);
        D3 o3 = d3(at.c[0] + x, at.c[1] + 0.58, at.c[2]);
        craft_bone(b, n2, c, o3, d3(0., 0., 1.));
        FanFoil foil = {mem};
        double s = -1.;
        D3s ring = {0};
        D2s l = fan_foil(&foil, 1.);
        EACH(D2, q3, l) PUSH(mem, ring, d3(o3.c[0] + q3.c[0], o3.c[1] + q3.c[1], o3.c[2] + s * (h - 0.03)));
        double s2 = 1.;
        D3s ring2 = {0};
        D2s l2 = fan_foil(&foil, 1.);
        EACH(D2, q4, l2) PUSH(mem, ring2, d3(o3.c[0] + q4.c[0], o3.c[1] + q4.c[1], o3.c[2] + s2 * (h - 0.03)));
        Rings rings = {0};
        FOR(double, s3, -1., 1.) {
            D3s ring3 = {0};
            D2s l3 = fan_foil(&foil, 1.);
            EACH(D2, q5, l3) PUSH(mem, ring3, d3(o3.c[0] + q5.c[0], o3.c[1] + q5.c[1], o3.c[2] + s3 * (h - 0.03)));
            PUSH(mem, rings, ring3);
        }
        shell_loft(craft_on(b, n2, PAINT), rings, true, true, true);
        FOR(double, s4, -1., 1.) {
            shell_rod(craft_on(b, c, STEEL), d3(o3.c[0], o3.c[1], o3.c[2] + s4 * (h - 0.05)), d3(o3.c[0], o3.c[1], o3.c[2] + s4 * (h + 0.035)), 0.014,
                8);
            shell_swept(craft_on(b, c, METAL), THE(D3s, {{o3.c[0], o3.c[1] + 0.03, o3.c[2] + s4 * (h + 0.030)}},
                {{o3.c[0], at.c[1] + 0.36, o3.c[2] + s4 * (h + 0.040)}}), drawn_boxed(mem, -0.025, -0.008, 0.025, 0.008, 0.003), d3(0., 0., 1.),
                false);
        }
        shell_block(craft_on(b, n2, STEEL), stand_at(d3(o3.c[0], o3.c[1] + 0.10, o3.c[2] + 0.12)), d3(-0.026, -0.03, -0.012), d3(0.026, 0.03, 0.012),
            0.004);
    }
    shell_rod(craft_on(b, "vane_2_l", STEEL), d3(at.c[0] - 0.47, at.c[1] + 0.70, at.c[2] + 0.135), d3(at.c[0] + 0.47, at.c[1] + 0.70, at.c[2] + 0.135),
        0.010, 8);
}
static size_t b_n(size_t n) { size_t i = n / 3; return i > 8 ? i : 8; }

/// Rails, cleats and boxes along the deck's left.
static void outfit(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    double z = 1.066;
    D3s line = KEPT(mem, D3s, {{1.62, -2.55, z}}, {{1.68, -1.6, z}}, {{1.69, 0.2, z}}, {{1.69, 1.7, z}});
    Shell *s = craft_on(b, c, STEEL);
    FOR(double, h, 0.34, 0.66) {
        D3s l = (D3s){0};
        if (h > 0.5) PUSH(mem, l, dadd(AT(line, 0), d3(-0.01, -0.03, 0.)));
        EACH(D3, p, line) PUSH(mem, l, dadd(p, d3(0., 0., h)));
        if (h > 0.5) PUSH(mem, l, dadd(AT(line, 3), d3(0., 0.03, 0.)));
        shell_tube(s, drawn_curve(mem, l, 5), 0.0155, 8);
    }
    D3s l = carrier_walked3(mem, line, 0.85);
    EACH(D3, p, l) {
        shell_rod(s, p, dadd(p, d3(0., 0., 0.655)), 0.0135, 8);
        shell_turned(s, stand_at(p), THE(D2s, {{0.045, -0.002}}, {{0.045, 0.008}}, {{0.018, 0.014}}, {{0.016, 0.03}}), 10);
    }
    FOR(double, y, -3.15, 2.05, 3.60) {
        double x = y < -3. ? 1.22 : 1.60;
        Stand f = stand_at(d3(x, y, z));
        shell_block(s, f, d3(-0.03, -0.055, 0.), d3(0.03, 0.055, 0.012), 0.004);
        FOR(double, t, -0.03, 0.03) shell_rod(s, stand_of(f, d3(0., t, 0.)), stand_of(f, d3(0., t, 0.055)), 0.010, 8);
        shell_tube(s, THE(D3s, stand_of(f, d3(0., -0.12, 0.062)), stand_of(f, d3(0., 0., 0.055)), stand_of(f, d3(0., 0.12, 0.062))), 0.012, 8);
    }
    // The lift fan's mouth in the side deck, under bars.
    Stand f = stand_at(d3(1.36, 1.72, z));
    D2s o = {0};
    FOR(D2, q, {{0.325, 0.}}, {{0.315, 0.030}}, {{0.290, 0.040}}, {{0.270, 0.02}}, {{0.265, -0.06}}) PUSH(mem, o, q);
    shell_hoop(craft_on(b, c, METAL), f, o, 32);
    shell_turned(craft_on(b, c, TRIM), f, THE(D2s, {{0.27, 0.001}}, {{0.27, 0.003}}, {{0., 0.0035}}), 24);
    for (int32_t i = -4; i <= 4; i++) {
        double x = (double)i * 0.056, h2 = sqrt(0.272 * 0.272 - x * x);
        shell_rod(craft_on(b, c, STEEL), stand_of(f, d3(x, -h2, 0.026)), stand_of(f, d3(x, h2, 0.026)), 0.0055, 6);
    }
    // A raft in its case on the side deck.
    f = (Stand){d3(1.42, 0.55, z + 0.20), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    shell_turned(craft_on(b, c, SECOND), f, THE(D2s, {{0.06, -0.40}}, {{0.13, -0.385}}, {{0.165, -0.34}}, {{0.172, -0.30}}, {{0.172, -0.012}},
        {{0.182, -0.008}}, {{0.182, 0.008}}, {{0.172, 0.012}}, {{0.172, 0.30}}, {{0.165, 0.34}}, {{0.13, 0.385}}, {{0.06, 0.40}}), 24);
    FOR(double, t, -0.2, 0.2) {
        shell_hoop(craft_on(b, c, TRIM), f, THE(D2s, {{0.170, t - 0.02}}, {{0.177, t - 0.018}}, {{0.177, t + 0.018}}, {{0.170, t + 0.02}}), 24);
        shell_block(craft_on(b, c, STEEL), f, d3(-0.13, -0.205, t - 0.025), d3(0.13, -0.145, t + 0.025), 0.008);
    }
    // Lamps for the night: one on the bow's corner, one at the stern.
    shell_turned(craft_on(b, c, RED), stand_at(d3(1.50, -2.95, z + 0.05)), THE(D2s, {{0.030, 0.}}, {{0.034, 0.02}}, {{0.030, 0.05}}, {{0., 0.066}}),
        12);
    shell_turned(craft_on(b, c, TRIM), stand_at(d3(1.50, -2.95, z)), THE(D2s, {{0.045, 0.}}, {{0.045, 0.04}}, {{0.034, 0.052}}), 12);
    shell_block(craft_on(b, c, RED), stand_at(d3(1.38, 4.112, 0.98)), d3(-0.11, -0.006, -0.028), d3(0.11, 0.012, 0.028), 0.005);
}

static void bow(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    double z = 1.066;
    // A hatch, a bitt, a rope, steps up the front.
    shell_block(craft_on(b, c, PAINT), stand_at(d3(0., -3.25, z)), d3(-0.42, -0.28, 0.), d3(0.42, 0.28, 0.045), 0.014);
    FOR(double, x, -0.28, 0.28) shell_rod(craft_on(b, c, STEEL), d3(x - 0.05, -2.965, z + 0.03), d3(x + 0.05, -2.965, z + 0.03), 0.018, 8);
    shell_tube(craft_on(b, c, STEEL), drawn_curve(mem, THE(D3s, {{-0.08, -3.44, z + 0.04}}, {{-0.07, -3.44, z + 0.08}}, {{0.07, -3.44, z + 0.08}},
        {{0.08, -3.44, z + 0.04}}), 3), 0.009, 7);
    shell_turned(craft_on(b, c, STEEL), stand_at(d3(0., -3.82, z)), THE(D2s, {{0.11, 0.}}, {{0.11, 0.012}}, {{0.055, 0.018}}, {{0.05, 0.15}}, {{0.072,
        0.165}}, {{0.072, 0.18}}, {{0.05, 0.19}}, {{0., 0.192}}), 16);
    shell_rod(craft_on(b, c, STEEL), d3(-0.13, -3.82, z + 0.10), d3(0.13, -3.82, z + 0.10), 0.016, 8);
    keel_coil(craft_on(b, c, ROPE), d3(0.78, -3.10, z), 0.17, 0.012, 6, 2.);
    FOR(double, x2, -0.30, 0.30) {
        shell_tube(craft_on(b, c, STEEL), drawn_curve(mem, THE(D3s, {{x2, -4.02, z + 0.02}}, {{x2, -4.30, z + 0.02}}, {{x2, -4.42, 0.93}},
            {{x2, -4.60, 0.50}}), 4), 0.017, 8);
    }
    for (size_t i = 0; i < 3; i++) {
        double t = (double)i / 2.;
        shell_block(craft_on(b, c, STEEL), stand_at(d3(0., mix(-4.42, -4.565, t), mix(0.93, 0.58, t))), d3(-0.30, -0.05, -0.012),
            d3(0.30, 0.05, 0.012), 0.004);
    }
}

static void roof(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "hull";
    double z = 2.655;
    // A mast with a radar that turns, whips, a bar of lamps, a horn.
    FOR(double, x, -0.30, 0.30) {
        shell_tube(craft_on(b, c, METAL), THE(D3s, {{x, 0.42, z - 0.05}}, {{x * 0.45, 0.30, z + 0.62}}), 0.024, 8);
        shell_tube(craft_on(b, c, METAL), THE(D3s, {{x, -0.15, z - 0.03}}, {{x * 0.45, 0.22, z + 0.60}}), 0.018, 8);
    }
    shell_block(craft_on(b, c, METAL), stand_at(d3(0., 0.26, z + 0.62)), d3(-0.22, -0.16, 0.), d3(0.22, 0.16, 0.022), 0.006);
    shell_turned(craft_on(b, c, SECOND), stand_at(d3(0., 0.26, z + 0.64)), THE(D2s, {{0.11, 0.}}, {{0.12, 0.03}}, {{0.10, 0.12}}, {{0.045, 0.15}},
        {{0.04, 0.17}}), 18);
    craft_bone(b, "radar", c, d3(0., 0.26, z + 0.82), d3(0., 0., 1.));
    Rings rings = {0};
    FOR(double, x2, -0.62, -0.58, 0.58, 0.62) {
        double k = fabs(x2) > 0.6 ? 0.7 : 1.;
        D3s ring = {0};
        D2s l = drawn_boxed(mem, -0.055 * k, -0.045 * k, 0.055 * k, 0.05 * k, 0.02);
        EACH(D2, q, l) PUSH(mem, ring, d3(x2, 0.26 + q.c[0], z + 0.85 + q.c[1]));
        PUSH(mem, rings, ring);
    }
    shell_loft(craft_on(b, "radar", SECOND), rings, true, true, true);
    FOR(D3, p, {{-0.92, 0.62, 1.7}}, {{0.92, 0.62, 1.25}}) {
        double x3 = p.c[0], y = p.c[1], h = p.c[2];
        shell_turned(craft_on(b, c, TRIM), stand_at(d3(x3, y, z - 0.03)), THE(D2s, {{0.035, 0.}}, {{0.035, 0.03}}, {{0.018, 0.06}}, {{0.014, 0.16}},
            {{0.006, 0.20}}, {{0.003, h}}, {{0., h + 0.004}}), 8);
    }
    shell_rod(craft_on(b, c, STEEL), d3(-0.62, -1.70, z + 0.06), d3(0.62, -1.70, z + 0.06), 0.018, 8);
    FOR(double, x3, -0.45, -0.15, 0.15, 0.45) {
        Stand f = stand_along(d3(x3, -1.80, z + 0.13), d3(0., -1., -0.10), d3(1., 0., 0.));
        shell_block(craft_on(b, c, TRIM), f, d3(-0.092, -0.072, -0.10), d3(0.092, 0.072, -0.004), 0.02);
        gear_bowl(b, c, f, 0.064, LAMP);
        shell_rod(craft_on(b, c, STEEL), d3(x3, -1.72, z + 0.04), d3(x3, -1.74, z + 0.10), 0.012, 6);
    }
    craft_bone(b, "searchlight", c, d3(0., -1.05, z + 0.10), d3(0., 0., 1.));
    shell_turned(craft_on(b, c, TRIM), stand_at(d3(0., -1.05, z)), THE(D2s, {{0.075, 0.}}, {{0.075, 0.03}}, {{0.045, 0.05}}, {{0.045, 0.10}}), 14);
    Stand f = stand_along(d3(0., -1.13, z + 0.24), d3(0., -1., 0.05), d3(1., 0., 0.));
    shell_turned(craft_on(b, "searchlight", METAL), f, THE(D2s, {{0.03, -0.17}}, {{0.08, -0.15}}, {{0.115, -0.08}}, {{0.125, 0.}}), 20);
    gear_bowl(b, "searchlight", f, 0.115, LAMP);
    shell_tube(craft_on(b, "searchlight", STEEL), drawn_curve(mem, THE(D3s, {{-0.14, -1.10, z + 0.24}}, {{-0.14, -1.06, z + 0.12}}, {{0., -1.05,
        z + 0.09}}, {{0.14, -1.06, z + 0.12}}, {{0.14, -1.10, z + 0.24}}), 4), 0.012, 7);
    shell_turned(craft_on(b, c, AMBER), stand_at(d3(0.70, -0.55, z)), THE(D2s, {{0.06, 0.}}, {{0.062, 0.02}}, {{0.055, 0.09}}, {{0.03, 0.115}}, {{0.,
        0.12}}), 16);
}
