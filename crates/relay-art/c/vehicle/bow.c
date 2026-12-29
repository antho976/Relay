// Lines of straights and true arcs, belts round discs, and walls that stand on such a line: what buses, trains, coaches and cabs are
// drawn on, and what tracks run along.
#include <float.h>
#include "vehicle/roll.h"

static double turned(double from, double to) { double d = fmod(to - from, TAU); return d < 0. ? d + TAU : d; }
static void straight(Mem *mem, Bow *k, D2 a, D2 b) {
    double l = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
    if (l < 1e-9) return;
    PUSH(mem, k->of, ((Arc){.a = a, .b = b, .at = k->all, .long_ = l}));
    k->all += l;
}
static void arc(Mem *mem, Bow *k, D2 mid, double r, double from, double turn) {
    if (r * fabs(turn) < 1e-9) return;
    PUSH(mem, k->of, ((Arc){.mid = mid, .r = r, .from = from, .turn = turn, .at = k->all, .long_ = r * fabs(turn)}));
    k->all += r * fabs(turn);
}

Bow bow_new(Mem *mem, D3s p, bool round) {
    Bow k = {.round = round};
    size_t n = p.n;
    // Each corner's two places where its arc begins and ends.
    D2s in = {0}, out = {0};
    for (size_t i = 0; i < n; i++) {
        D3 b = AT(p, i);
        D2 at = d2(b.c[0], b.c[1]);
        if ((!round && (!i || i + 1 == n)) || b.c[2] <= 0.) { PUSH(mem, in, at); PUSH(mem, out, at); continue; }
        D3 a = AT(p, (i + n - 1) % n), c = AT(p, (i + 1) % n);
        D2 u = d2(a.c[0] - b.c[0], a.c[1] - b.c[1]), v = d2(c.c[0] - b.c[0], c.c[1] - b.c[1]);
        double lu = hypot(u.c[0], u.c[1]), lv = hypot(v.c[0], v.c[1]), half = acos(within((u.c[0] * v.c[0] + u.c[1] * v.c[1]) / (lu * lv), -1., 1.)) / 2.;
        double back = least(least(b.c[2] / tan(half), lu * 0.499), lv * 0.499);
        PUSH(mem, in, d2(at.c[0] + u.c[0] / lu * back, at.c[1] + u.c[1] / lu * back));
        PUSH(mem, out, d2(at.c[0] + v.c[0] / lv * back, at.c[1] + v.c[1] / lv * back));
    }
    for (size_t i = 0; i < n; i++) {
        D2 a = AT(in, i), b = AT(out, i), at = d2(AT(p, i).c[0], AT(p, i).c[1]);
        double ua = hypot(a.c[0] - at.c[0], a.c[1] - at.c[1]);
        if (ua > 1e-9) {
            D2 u = d2((at.c[0] - a.c[0]) / ua, (at.c[1] - a.c[1]) / ua), v = d2((b.c[0] - at.c[0]) / ua, (b.c[1] - at.c[1]) / ua);
            double turn = atan2(u.c[0] * v.c[1] - u.c[1] * v.c[0], u.c[0] * v.c[0] + u.c[1] * v.c[1]);
            if (fabs(turn) > 1e-6) {
                double r = ua / tan(fabs(turn) / 2.), s = sign_of(turn);
                D2 mid = d2(a.c[0] - u.c[1] * r * s, a.c[1] + u.c[0] * r * s);
                arc(mem, &k, mid, r, atan2(a.c[1] - mid.c[1], a.c[0] - mid.c[0]), turn);
            } else straight(mem, &k, a, b);
        }
        if (i + 1 < n || round) straight(mem, &k, b, AT(in, (i + 1) % n));
    }
    return k;
}

Bow bow_belt(Mem *mem, D3s p) {
    Bow k = {.round = true};
    size_t n = p.n;
    Reals way = {0};                                                    // where on disc i the belt leaves for the next, seen from its middle
    for (size_t i = 0; i < n; i++) {
        D3 a = AT(p, i), b = AT(p, (i + 1) % n);
        double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1];
        PUSH(mem, way, atan2(y, x) - acos(within((a.c[2] - b.c[2]) / hypot(x, y), -1., 1.)));
    }
    for (size_t i = 0; i < n; i++) {
        D3 a = AT(p, i), b = AT(p, (i + 1) % n);
        double from = AT(way, (i + n - 1) % n), to = AT(way, i), t = turned(from, to);
        if (t > TAU - 0.3) t = 0.;                                      // it hangs clear of a disc that it would bend the other way round
        arc(mem, &k, d2(a.c[0], a.c[1]), a.c[2], from, t);
        straight(mem, &k, d2(a.c[0] + a.c[2] * cos(to), a.c[1] + a.c[2] * sin(to)), d2(b.c[0] + b.c[2] * cos(to), b.c[1] + b.c[2] * sin(to)));
    }
    return k;
}

static const Arc *piece(const Bow *k, double *s) {
    if (k->round) *s = around(*s, k->all);
    size_t lo = 0, hi = k->of.n;
    while (hi - lo > 1) { size_t m = (lo + hi) / 2; if (AT(k->of, m).at <= *s) lo = m; else hi = m; }
    *s -= AT(k->of, lo).at;
    return &AT(k->of, lo);
}
/// Past its ends it goes on straight.
D2 bow_at(const Bow *k, double s) {
    const Arc *a = piece(k, &s);
    if (a->r > 0. && s >= 0. && s <= a->long_) { double t = a->from + a->turn * s / a->long_; return d2(a->mid.c[0] + a->r * cos(t), a->mid.c[1] + a->r * sin(t)); }
    if (a->r > 0.) {
        double t = a->from + (s < 0. ? 0. : a->turn), over = s < 0. ? s : s - a->long_, w = sign_of(a->turn);
        return d2(a->mid.c[0] + a->r * cos(t) - w * over * sin(t), a->mid.c[1] + a->r * sin(t) + w * over * cos(t));
    }
    double t = s / a->long_, down = 4. * a->sag * t * (1. - t);
    return d2(mix(a->a.c[0], a->b.c[0], t), mix(a->a.c[1], a->b.c[1], t) - down);
}
D2 bow_way(const Bow *k, double s) {
    const Arc *a = piece(k, &s);
    if (a->r > 0.) { double t = a->from + a->turn * within(s / a->long_, 0., 1.), w = sign_of(a->turn); return d2(-w * sin(t), w * cos(t)); }
    return d2((a->b.c[0] - a->a.c[0]) / a->long_, (a->b.c[1] - a->a.c[1]) / a->long_);
}
double bow_where(const Bow *k, int axis, double v) {
    double best = DBL_MAX, at = 0., was = 0., s0 = 0.;
    const size_t n = 256;
    for (size_t i = 0; i <= n; i++) {
        double s = k->all * (double)i / (double)n, d = bow_at(k, s).c[axis] - v;
        if (i && ((d >= 0.) != (was >= 0.))) {
            double lo = s0, hi = s;
            for (int j = 0; j < 40; j++) { double m = (lo + hi) / 2.; if ((bow_at(k, m).c[axis] - v >= 0.) == (was >= 0.)) lo = m; else hi = m; }
            return (lo + hi) / 2.;
        }
        if (fabs(d) < best) { best = fabs(d); at = s; }
        was = d;
        s0 = s;
    }
    return at;
}

// ---- walls
D3 bow_wall_at(const Walls *k, D2 q) {
    double all = k->plan.all, u = q.c[0], side = 1.;
    if (u > all) { u = 2. * all - u; side = -1.; }
    if (u < 0.) { u = -u; side = -side; }
    D2 p = bow_at(&k->plan, u), out = bow_out(&k->plan, u), w = bow_at(&k->wall, q.c[1]);
    double z = w.c[1];
    double y = p.c[1] - out.c[1] * w.c[0];
    // Pressed together along y, so that it folds nowhere however tight its corners are.
    if (k->front) y += k->front(z) * within(1. - (p.c[1] - AT(k->plan.of, 0).a.c[1]) / k->deep, 0., 1.);
    return d3(side * (p.c[0] - out.c[0] * w.c[0]), y, z);
}
static D3 on_walls(const void *of, D2 q) { return bow_wall_at(of, q); }
Surf bow_walls(const Walls *k) { return (Surf){on_walls, k}; }
double bow_side(const Walls *k, double y) { return bow_where(&k->plan, 1, y); }
double bow_face(const Walls *k, double x) { double s = bow_where(&k->plan, 0, fabs(x)); return x < 0. ? -s : s; }
double bow_up(const Walls *k, double z) { return bow_where(&k->wall, 1, z); }
D2s bow_pane(Mem *mem, const Walls *k, D2 u, D2 z, double r) {
    double lo = bow_up(k, z.c[0]), hi = bow_up(k, z.c[1]);
    return r > 0. ? drawn_round(mem, THE(D3s, {{u.c[0], lo, r}}, {{u.c[1], lo, r}}, {{u.c[1], hi, r}}, {{u.c[0], hi, r}}), 4)
        : KEPT(mem, D2s, {{u.c[0], lo}}, {{u.c[1], lo}}, {{u.c[1], hi}}, {{u.c[0], hi}});
}
typedef struct { const Walls *k; double crown, x, y0, y1, z; } Roof;
static Roof roof_of(const Walls *k, double crown) {
    double v = k->wall.all;
    double x = bow_wall_at(k, d2(bow_where(&k->plan, 1, (AT(k->plan.of, 0).a.c[1] + bow_at(&k->plan, k->plan.all).c[1]) / 2.), v)).c[0];
    return (Roof){k, crown, x, bow_wall_at(k, d2(0., v)).c[1], bow_wall_at(k, d2(k->plan.all, v)).c[1], bow_wall_at(k, d2(0., v)).c[2]};
}
static D3 roof_at(const void *of, D2 q) {
    const Roof *me = of;
    double x = within(q.c[0] / me->x, -1., 1.), y = within((2. * q.c[1] - me->y0 - me->y1) / (me->y1 - me->y0), -1., 1.);
    return d3(q.c[0], q.c[1], me->z + me->crown * (1. - x * x) * (1. - power(y, 16)));
}
D3 bow_roof_at(const Walls *k, double crown, D2 at) { Roof r = roof_of(k, crown); return roof_at(&r, at); }
void bow_roof(Craft *b, const char *bone, Stuff m, const Walls *k, double crown, double step, Outlines holes) {
    Mem *mem = b->mem;
    Roof r = roof_of(k, crown);
    D2s o = {0};
    double all = k->plan.all, v = k->wall.all;
    // Closer where the plan is bent, which are its arcs.
    Reals at = {0};
    EACH(Arc, a, k->plan.of) { size_t many = a.r > 0. ? 7 : place(most(ceil(a.long_ / 0.5), 1.)); for (size_t i = 0; i < many; i++) PUSH(mem, at, a.at + a.long_ * (double)i / (double)many); }
    PUSH(mem, at, all);
    EACH(double, u, at) { D3 p = bow_wall_at(k, d2(u, v)); PUSH(mem, o, d2(p.c[0], p.c[1])); }
    for (size_t j = at.n; j--;) { D3 p = bow_wall_at(k, d2(AT(at, j), v)); if (p.c[0] > 1e-6) PUSH(mem, o, d2(-p.c[0], p.c[1])); }
    Lay l = craft_lay(b, step);
    l.gap = 0.;
    shell_panel(craft_on(b, bone, m), (Surf){roof_at, &r}, o, holes, l);
}

void bow_box(Craft *b, const char *bone, Stuff m, D3 lo, D3 hi, double cut) { shell_block(craft_on(b, bone, m), HERE, lo, hi, cut); }
void bow_rod(Craft *b, const char *bone, Stuff m, D3 from, D3 to, double r) { shell_rod(craft_on(b, bone, m), from, to, r, craft_sides(b, r > 0.03 ? 14 : r > 0.012 ? 10 : 6, 2)); }
void bow_pipe(Craft *b, const char *bone, Stuff m, D3s through, double r, bool curved) {
    shell_tube(craft_on(b, bone, m), curved ? drawn_curve(b->mem, through, craft_sides(b, 5, 1)) : through, r, craft_sides(b, r > 0.03 ? 14 : r > 0.012 ? 10 : 6, 2));
}
void bow_both(Craft *b, const Craft *half) { craft_pair(b, half); }

// ---- a cab
Walls bow_cab(Craft *b, const Cab *c) {
    Mem *mem = b->mem;
    double h = c->half, tall = c->head - c->foot;
    Walls k = {.plan = bow_new(mem, THE(D3s, {{0., c->y0, 0.}}, {{h, c->y0, c->round}}, {{h, c->y1, c->round}}, {{0., c->y1, 0.}}), false),
        .wall = bow_new(mem, THE(D3s, {{0.02, c->foot, 0.}}, {{0., c->foot + tall * 0.35, 0.6}}, {{0.045, c->head - 0.02, 0.10}}, {{0.10, c->head, 0.}}), false)};
    Surf s = bow_walls(&k);
    double all = bow_far(&k), side = bow_side(&k, c->y0 + c->round + 0.03), back = bow_side(&k, c->y1 - c->round - 0.02), top = bow_wall_at(&k, d2(0., k.wall.all)).c[2] - 0.001;
    Lay l = craft_lay(b, 0.10);
    l.deep = 0.035;
    const char *on = c->bone;
    // In front: the screen between two corners, which are painted.
    double x = bow_face(&k, h - c->round * 0.62), hood = c->head - 0.115;
    D2s screen = bow_pane(mem, &k, d2(-x, x), d2(c->sill, hood), 0.05);
    shell_panel(craft_on(b, on, c->of), s, bow_pane(mem, &k, d2(-side, side), d2(c->foot, top), 0.), THE(Outlines, screen), l);
    car_glaze(b, on, s, screen, 0.016, 0.25);
    for (int i = 0; i < 2; i++) {
        double m = i ? -1. : 1.;
        D2s wall = bow_pane(mem, &k, d2(side, back), d2(c->foot, top), 0.);
        if (c->doors[i]) {
            D2s open = bow_pane(mem, &k, d2(side + 0.035, back - 0.035), d2(c->foot + 0.05, c->head - 0.075), 0.07), pane = bow_pane(mem, &k, d2(side + 0.095, back - 0.095), d2(c->belt, c->head - 0.135), 0.06);
            const char *door = i ? "door_r" : "door_l";
            D3 hinge = bow_wall_at(&k, d2(back - 0.035, bow_up(&k, (c->foot + c->head) / 2.)));
            craft_bone(b, door, on, d3(m * hinge.c[0], hinge.c[1], hinge.c[2]), d3(0., 0., m));
            Craft one = craft_new(mem, b->coarse);
            Lay d = l;
            d.back = true;
            shell_panel(craft_on(&one, on, c->of), s, wall, THE(Outlines, open), l);
            shell_panel(craft_on(&one, door, c->of), s, open, THE(Outlines, pane), d);
            car_glaze(&one, door, s, pane, 0.016, 0.25);
            D3 at = bow_wall_at(&k, d2(side + 0.14, bow_up(&k, c->belt - 0.09)));
            bow_box(&one, door, TRIM, dadd(at, d3(-0.004, -0.05, -0.03)), dadd(at, d3(0.008, 0.10, 0.03)), 0.004);
            bow_pipe(&one, door, TRIM, THE(D3s, dadd(at, d3(0.004, -0.03, 0.)), dadd(at, d3(0.036, -0.02, 0.)), dadd(at, d3(0.036, 0.07, 0.)), dadd(at, d3(0.004, 0.08, 0.))), 0.008, true);
            FOR(double, z, c->foot + 0.22, c->head - 0.28) { D3 q = bow_wall_at(&k, d2(back - 0.035, bow_up(&k, z))); bow_rod(&one, on, TRIM, dadd(q, d3(0.006, 0., -0.05)), dadd(q, d3(0.006, 0., 0.05)), 0.015); }
            EACH(PartAt, p, one.parts) { Shell o = i ? shell_other_side(&p->s) : p->s; shell_add(craft_on(b, p->bone, p->of), &o); }
        } else {
            D2s pane = bow_pane(mem, &k, d2(side + 0.03, back - 0.03), d2(c->belt, c->head - 0.115), 0.06);
            Craft one = craft_new(mem, b->coarse);
            shell_panel(craft_on(&one, on, c->of), s, wall, THE(Outlines, pane), l);
            car_glaze(&one, on, s, pane, 0.016, 0.25);
            EACH(PartAt, p, one.parts) { Shell o = i ? shell_other_side(&p->s) : p->s; shell_add(craft_on(b, p->bone, p->of), &o); }
        }
    }
    double rear = all - (h - c->round * 0.62);
    D2s behind = bow_pane(mem, &k, d2(rear, 2. * all - rear), d2(c->belt, c->head - 0.115), 0.05);
    shell_panel(craft_on(b, on, c->of), s, bow_pane(mem, &k, d2(back, 2. * all - back), d2(c->foot, top), 0.), c->behind ? THE(Outlines, behind) : (Outlines){0}, l);
    if (c->behind) car_glaze(b, on, s, behind, 0.016, 0.25);
    bow_roof(b, on, c->of, &k, 0.035, 0.16, (Outlines){0});
    // A floor, and a lining over one's head.
    bow_box(b, on, CABIN, d3(-h + 0.05, c->y0 + 0.05, c->foot - 0.01), d3(h - 0.05, c->y1 - 0.05, c->foot + 0.045), 0.01);
    return k;
}

void bow_ram(Craft *b, const char *barrel, const char *on, D3 from, const char *rod, const char *off, D3 to, double r) {
    double l = dlen(dsub(to, from));
    size_t n = craft_sides(b, 18, 2);
    craft_bone(b, barrel, on, from, d3(1., 0., 0.));
    craft_bone(b, rod, off, to, d3(1., 0., 0.));
    Stand f = stand_along(from, dsub(to, from), d3(1., 0., 0.)), g = stand_along(to, dsub(from, to), d3(1., 0., 0.));
    shell_turned(craft_on(b, barrel, PAINT), f, THE(D2s, {{r * 0.7, r * 0.9}}, {{r, r * 1.2}}, {{r, l * 0.60}}, {{r * 1.16, l * 0.602}}, {{r * 1.16, l * 0.635}}, {{r * 0.75, l * 0.645}}, {{r * 0.62, l * 0.655}}), n);
    shell_turned(craft_on(b, rod, METAL), g, THE(D2s, {{r * 0.55, r * 0.9}}, {{r * 0.55, l * 0.70}}), n);
    // An eye with its pin at each end.
    for (int i = 0; i < 2; i++) {
        const char *bone = i ? rod : barrel;
        D3 o = i ? to : from;
        shell_turned(craft_on(b, bone, i ? STEEL : PAINT), (Stand){dadd(o, d3(-r * 0.8, 0., 0.)), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, THE(D2s, {{r * 0.9, 0.}}, {{r * 1.05, r * 0.1}}, {{r * 1.05, r * 1.5}}, {{r * 0.9, r * 1.6}}), n);
        shell_rod(craft_on(b, bone, STEEL), dadd(o, d3(-r * 1.5, 0., 0.)), dadd(o, d3(r * 1.5, 0., 0.)), r * 0.5, 12);
    }
    // The pipe that feeds it.
    D3 up = f.y;
    shell_tube(craft_on(b, barrel, STEEL), THE(D3s, dadd(dmad(from, f.z, l * 0.14), dmul(up, r)), dadd(dmad(from, f.z, l * 0.15), dmul(up, r * 1.35)), dadd(dmad(from, f.z, l * 0.56), dmul(up, r * 1.35)), dadd(dmad(from, f.z, l * 0.575), dmul(up, r))), r * 0.16, 6);
}

void bow_lamp(Craft *b, const char *bone, Stand f, double r, Stuff lit) {
    gear_bowl(b, bone, f, r, lit);
    shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{0., -r * 0.86}}, {{r * 0.36, -r * 0.84}}, {{r * 0.80, -r * 0.52}}, {{r * 1.04, -r * 0.16}}), craft_sides(b, 16, 2));
}
