// What several guns have: barrels, rails, screws and pins, triggers and their guards, grips, magazines, sights.
#include "forge/gun.h"

/// An outline without the points that are nearer than `near` to the line between their neighbours.
static D2s plain(Mem *m, D2s l, double near) {
    D2s out = {0};
    size_t from = 0;
    for (size_t i = 1; i < l.n; i++) {
        D2 a = AT(l, from); D2 b1 = AT(l, (i + 1) % l.n);
        D2 d = P(b1.c[0] - a.c[0], b1.c[1] - a.c[1]);
        double k = most(hypot(d.c[0], d.c[1]), 1e-9);
        if (({ bool any_ = false; for (size_t j = from + 1; j < i+1; j++) if (fabs(((AT(l, j).c[0] - a.c[0]) * d.c[1] - (AT(l, j).c[1] - a.c[1]) * d.c[0])) / k > near) any_ = true; any_; })) { PUSH(m, out, AT(l, i)); from = i; }
    }
    PUSH(m, out, AT(l, 0));
    return (out.n < 3 ? l : out);
}

/// The round shield behind a cylinder, for a lathe: `r` wide, `deep` back from the plane it ends at. Fuller than a ball, and
/// of enough steps that no light shows them.
D2s gun_dome(Mem *m, double r, double deep, double end) {
    D2s out = MANY_OF(D2s, 9+1, i, ({ double turn1 = ((double)i * DPI / 18.), s = sin(turn1), c = cos(turn1); P(r * pow(s, 0.84), end - (deep + end) * pow(most(c, 0.), 0.84)); }));
    PUSH(m, out, P(0., end));
    return out;
}

/// A barrel with a crowned mouth one sees some way into: plain, heavy, fluted, ribbed or octagon.
void bench_barrel(Bench *b, const char *bone, Barrel of, const char *look) {
    Mem *m = b->m;
    double from = of.from, to = of.to, r = of.r, bore = of.bore, y = of.y, z = of.z;
    double deep = least((bore * 7.), (to - from) * 0.4);
    double r2 = (like(look, "heavy") ? r * 1.24 : r);
    double c = (r2 - bore) * 0.34;
    // The mouth is dished a little round the bore and eased outside.
    #define mouth(r_) PS(P((r_), to - c * 1.3), P((r_) - c * 0.35, to - c * 0.35), P((r_) - c * 1.2, to), P(bore + c * 0.5, to - c * 0.25), P(bore, to - c * 0.8), P(bore, to - deep), P(0., to - deep))
    D3 at = Q(0., y, z);
    Shape body = (like(look, "octagon") ? ({
            double a = r2 * 1.10;
            double k = a * tan((DPI / 8.));
            D3s side = QS(Q(y + a, z - k, 0.4), Q(y + a, z + k, 0.4), Q(y + k, z + a, 0.4), Q(y - k, z + a, 0.4), Q(y - a, z + k, 0.4), Q(y - a, z - k, 0.4), Q(y - k, z - a, 0.4), Q(y + k, z - a, 0.4));
            gun_cut(m, bench_drawn(b, side, NONE, P(from, to), 0.7), SHAPES(bench_turned(b, PS(P(0., to - deep), P(bore, to - deep), P(bore, to - 0.6), P(bore + 1.1, to + 0.5), P(0., to + 0.5)), at, TO_AHEAD))); }) : ({
            D2s p = PS(P(0., from), P(r2, from));
            APPEND(p, mouth(r2));
            bench_turned(b, p, at, TO_AHEAD); }));
    Shape body2 = (like(look, "fluted") ? ({
            // Six long hollows ground along it.
            double a = from + (to - from) * 0.16; double e = to - (to - from) * 0.10;
            double f = r2 * 0.42;
            Shape one = bench_turned_by(b, PS(P(0., a - f), P(f * 0.75, a - f * 0.5), P(f, a + f * 0.6), P(f, e - f * 0.6), P(f * 0.75, e + f * 0.5), P(0., e + f)), Q(0., y, z + r2 * 1.13), TO_AHEAD, 12);
            gun_cut(m, body, MANY_OF(Shapes, 6, i, gun_swung(m, one, Q(0., y, z), 0, 60. * (double)i + 30.))); }) : body);
    bench_add(b, bone, "Barrel", body2);
    // What is at the bottom of it is dark.
    Shape dark = bench_turned(b, PS(P(0., to - deep - 0.4), P(bore * 0.99, to - deep - 0.4), P(bore * 0.99, to - deep + 0.3), P(0., to - deep + 0.3)), at, TO_AHEAD);
    bench_add(b, bone, "Dark", dark);
    if (like(look, "ribbed")) {
        size_t n = least_of((place(((to - from) * 0.42 / 6.5))), 15);
        double step = (to - from) * 0.5 / (double)most_of(n, 1);
        for (size_t i = 0; i < n; i++) {
            double x = from + (to - from) * 0.12 + (double)i * step;
            Shape s = bench_turned(b, PS(P(r2 * 0.9, x), P(r2 * 1.42, x + 0.5), P(r2 * 1.42, x + 2.2), P(r2 * 0.9, x + 2.7), P(r2 * 0.9, x)), at, TO_AHEAD);
            bench_add(b, bone, "Barrel", s);
        }
    }
    #undef mouth
}

/// A sight and light rail: a low bar with a dovetailed edge, slots across it at one spacing. `to`: the way it looks.
void bench_rail(Bench *b, const char *bone, const char *mat, D2 x, D2 at, To to) {
    Mem *m = b->m;
    double STEP = 10.;
    double TOOTH = 5.4;
    size_t n = place(most(floor(((x.c[1] - x.c[0] + STEP - TOOTH) / STEP)), 1.));
    double from = x.c[0] + ((x.c[1] - x.c[0]) - ((double)n * STEP - (STEP - TOOTH))) / 2.;
    double turn = (to == TO_UP ? 0. : to == TO_LEFT ? -90. : to == TO_RIGHT ? 90. : 180.);
    #define set(s_) gun_swung(m, (s_), Q(0., at.c[0], at.c[1]), 0, turn)
    double y = at.c[0]; double z = at.c[1];
    // Its foot and the floor of the slots, then the teeth with their slanted sides.
    Shape foot = bench_drawn(b, QS(Q(y - 7.8, z - 1., 0.), Q(y + 7.8, z - 1., 0.), Q(y + 7.8, z + 3.2, 0.3), Q(y - 7.8, z + 3.2, 0.3)), NONE, x, 0.5);
    bench_add(b, bone, mat, set(foot));
    D3s side = QS(Q(y - 7.8, z + 2.6, 0.), Q(y + 7.8, z + 2.6, 0.), Q(y + 10.6, z + 5.1, 0.), Q(y + 8.2, z + 7.6, 0.), Q(y - 8.2, z + 7.6, 0.), Q(y - 10.6, z + 5.1, 0.));
    for (size_t i = 0; i < n; i++) {
        double a = from + (double)i * STEP;
        Shape tooth = bench_drawn(b, side, NONE, P(a, a + TOOTH), 0.45);
        bench_rubbed(b, bone, mat, 0.3f, set(tooth));
    }
    #undef set
}

/// The head of a screw that stands out of a side: with a slot, or six-sided inside.
void bench_screw(Bench *b, const char *bone, D3 at, To to, double r, bool hex, double turn) {
    Mem *m = b->m;
    double h = r * 0.42;
    Shape head = bench_turned(b, PS(P(0., -0.6), P(r, -0.6), P(r, h * 0.55), P(r * 0.80, h), P(0., h)), Q(0., 0., 0.), TO_UP);
    Shape tool = (hex ? bench_turned_by(b, PS(P(0., h - r * 0.42), P(r * 0.52, h - r * 0.42), P(r * 0.52, h + 1.), P(0., h + 1.)), Q(0., 0., 0.), TO_UP, 6) : bench_block(b, Q(-r * 1.2, -r * 0.13, h - r * 0.34), Q(r * 1.2, r * 0.13, h + 1.), 0.));
    Shape s = gun_swung(m, gun_cut(m, head, SHAPES(tool)), Q(0., 0., 0.), 2, turn);
    Shape s2 = (to == TO_LEFT ? gun_swung(m, s, Q(0., 0., 0.), 0, -90.) : to == TO_RIGHT ? gun_swung(m, s, Q(0., 0., 0.), 0, 90.) : to == TO_DOWN ? gun_swung(m, s, Q(0., 0., 0.), 0, 180.) : to == TO_AHEAD ? gun_swung(m, s, Q(0., 0., 0.), 1, 90.) : to == TO_BACK ? gun_swung(m, s, Q(0., 0., 0.), 1, -90.) : s);
    bench_rubbed(b, bone, "Bright", 0.35f, gun_shift(m, s2, at));
}

/// Pins right through, a hair proud of both sides.
void bench_pins(Bench *b, const char *bone, double half, D3s at) {
    Mem *m = b->m;
    EACH(D3, q1_, at) {
        Shape p = bench_turned(b, PS(P(0., -half - 0.45), P(q1_.c[2] * 0.72, -half - 0.45), P(q1_.c[2], -half + 0.1), P(q1_.c[2], half - 0.1), P(q1_.c[2] * 0.72, half + 0.45), P(0., half + 0.45)), Q(q1_.c[0], 0., q1_.c[1]), TO_LEFT);
        // Of the gun's own steel, as blue as what it is in: a bright one is a white dot from afar.
        bench_rubbed(b, bone, "Steel", 0.1f, p);
    }
}

/// A round thickening on both sides where a pin goes through, `proud` of a side `half` from the middle.
void bench_bosses(Bench *b, const char *bone, const char *mat, double half, double proud, D3s at) {
    Mem *m = b->m;
    EACH(D3, q1_, at) {
        BOTH(s, to) {
            Shape p = bench_turned_by(b, PS(P(0., -1.), P(q1_.c[2], -1.), P(q1_.c[2], proud - 0.5), P(q1_.c[2] - 0.5, proud), P(0., proud)), Q(q1_.c[0], s * half, q1_.c[1]), to, (b->fine.seg > 1 ? 32 : 14));
            bench_rubbed(b, bone, mat, 0.2f, p);
        }
    }
}

/// Letters and numbers cut into a side and filled, as a maker marks one, in the tool's own sans letters. They stand a hair
/// off it, so that no picture's pixels show in them. `at`: where the first begins, as one reads it, `y`: the side, right
/// ones below 0; `size`: how high a capital is.
void bench_stamp(Bench *b, const char *bone, const char *mat, const char *words, D2 at, double y, double size) {
    Mem *m = b->m; GunLetters letters = {0};
    if (b->fine.loft < 20) return;
    if (!b->by) { bench_add(b, bone, mat, (Shape){0}); return; }                // asked only what it is of
    if (b->by->written(b->by->of, m, words, size, "sans", 1.6, 0., 0., &letters)) return;
    double ahead = y > 0. ? -1. : 1., near = size * (b->fine.seg > 1 ? 0.008 : 0.08);
    #define PUT(l) ({ D3s l_ = EACH_OF(D3s, q, plain(m, l, near), Q(at.c[0] + ahead * q.c[0], at.c[1] + q.c[1], 0.)); if (ahead < 0.) ROUND_AGAIN(l_); l_; })
    for (size_t i = 0; i < letters.n; i++) {
        const GunLetter *l = &letters.p[i];
        bench_add(b, bone, mat, bench_mill(b, PUT(l->outer), MANY_OF(Rings, l->holes.n, h, PUT(AT(l->holes, h))), y > 0. ? P(y - 0.3, y + 0.08) : P(y - 0.08, y + 0.3), 0.));
    }
    #undef PUT
}

/// A trigger on its pin, `at`. `look`: "curved" for a finger; "hooked", far round it; "flat" with a foot; "bladed", with a
/// thin one let into its face; "thin", one of an old gun.
void bench_trigger(Bench *b, const char *parent, D2 at, double length, const char *look) {
    Mem *m = b->m;
    bench_joint(b, "trigger", parent, Q(at.c[0], 0., at.c[1]));
    double x = at.c[0], z = at.c[1];
    double k = length / 22.;
    #define to(l_) EACH_OF(D3s, q1_, (l_), Q(x + q1_.c[0] * k, z + q1_.c[1] * k, q1_.c[2] * k))
    D3s l = (like(look, "flat") ? to(QS(Q(-4., 3., 1.5), Q(4.6, 3., 1.5), Q(4.4, -6., 8.), Q(5.4, -20.6, 1.4), Q(2.6, -23., 1.4), Q(0.2, -19., 5.), Q(-1.6, -6., 8.))) : like(look, "hooked") ? to(QS(Q(-4., 3., 1.5), Q(4.4, 3., 1.5), Q(2.6, -5., 6.), Q(0.8, -11.4, 8.), Q(2.8, -17.4, 6.), Q(7.8, -20.4, 1.2), Q(6.2, -23.4, 1.4), Q(0., -20.6, 6.), Q(-3.8, -12., 8.), Q(-2.8, -4., 6.))) : to(QS(Q(-4., 3., 1.5), Q(4.2, 3., 1.5), Q(3.4, -5., 6.), Q(2.0, -11., 9.), Q(3.0, -17., 6.), Q(6.2, -20.8, 1.2), Q(4.0, -23.4, 1.2), Q(-0.6, -19.4, 5.), Q(-2.4, -12., 9.), Q(-2.6, -5., 6.))));
    double w = (like(look, "thin") ? 2.4 : like(look, "flat") ? 3.8 : 3.4);
    Shape t = bench_mill(b, l, NONE, P(-w, w), 0.8 * k);
    bench_rubbed(b, "trigger", "Bright", 0.9f, t);
    if (like(look, "bladed")) {
        Shape blade = bench_mill(b, to(QS(Q(1., -5., 0.), Q(4.4, -5.4, 2.), Q(3.2, -11., 6.), Q(3.9, -16., 3.), Q(5., -18.4, 0.6), Q(1., -17., 0.))), NONE, P(-1.1, 1.1), 0.4);
        bench_rubbed(b, "trigger", "Steel", 0.8f, blade);
    }
    #undef to
}

/// A bow bent in one sweep: each corner of radius 6 and up goes over into its sides by degrees, so none is seen in it.
D3s bench_bow(const Bench *b, D3s l) {
    Mem *m = b->m; size_t n = l.n; D3s out = {0};
    for (size_t i = 0; i < n; i++) {
        D3 a = AT(l, (i + n - 1) % n), o = AT(l, i), c = AT(l, (i + 1) % n);
        if (o.c[2] < 6.) { PUSH(m, out, o); continue; }
        // From how far off it begins to turn: no more than half way to the next one.
        #define TOWARD(p) ({ D2 d_ = P((p).c[0] - o.c[0], (p).c[1] - o.c[1]); double k_ = hypot(d_.c[0], d_.c[1]), back_ = least(o.c[2] * 1.9, k_ * 0.5) / k_; P(o.c[0] + d_.c[0] * back_, o.c[1] + d_.c[1] * back_); })
        D2 from = TOWARD(a), end = TOWARD(c);
        #undef TOWARD
        D2 u = P(o.c[0] - from.c[0], o.c[1] - from.c[1]), v = P(end.c[0] - o.c[0], end.c[1] - o.c[1]);
        double turn = ddeg(fabs(atan2(u.c[0] * v.c[1] - u.c[1] * v.c[0], d2dot(u, v))));
        // A bow is seen from the side against the light, a hand from the eye: steps of 12 degrees are corners there.
        size_t k = place(most(ceil(turn / (b->fine.turn * (b->fine.loft == 24 ? 0.21 : 0.42))), 2.));
        for (size_t j = 0; j <= k; j++) {
            double t = (double)j / (double)k; D3 p = {0};
            for (int x = 0; x < 2; x++) p.c[x] = from.c[x] * (1. - t) * (1. - t) + o.c[x] * 2. * t * (1. - t) + end.c[x] * t * t;
            if (!out.n || hypot(LAST(out).c[0] - p.c[0], LAST(out).c[1] - p.c[1]) > 0.05) PUSH(m, out, p);
        }
    }
    if (out.n > 1 && hypot(out.p[0].c[0] - LAST(out).c[0], out.p[0].c[1] - LAST(out).c[1]) < 0.05) out.n--;
    return out;
}

/// The bow round a trigger: outline and hole, from the side.
void bench_guard(Bench *b, const char *bone, const char *mat, D3s outer, D3s hole, double half) {
    Mem *m = b->m;
    Shape g2 = bench_mill(b, bench_bow(b, outer), HOLES(bench_bow(b, hole)), P(-half, half), least((half * 0.42), 1.5));
    bench_rubbed(b, bone, mat, 0.25f, g2);
}

/// Rings of a pistol grip that leans back from `top` by `lean` degrees, `long` down.
GunRings bench_grip_rings(const Bench *b, D2 top, double lean, double length, D2 size, double square, size_t per) {
    Mem *m = b->m;
    double s = sin(drad(lean)), c = cos(drad(lean));
    #define at(d_, k_, w_, l_, ahead_) gun_ring(P(top.c[0] - s * (d_) + (ahead_), top.c[1] - c * (d_)), size.c[0] * (k_), size.c[1] * (w_), square, -lean * (l_))
    GunRings l = RINGS(at(0., 1.02, 0.86, 0.35, 0.), at(length * 0.14, 0.95, 0.90, 0.7, -0.8), at(length * 0.32, 0.965, 1.0, 0.95, -0.4), at(length * 0.52, 1.0, 1.05, 1., 0.), at(length * 0.72, 0.965, 1.02, 1., 0.3), at(length * 0.90, 0.985, 0.98, 1., 0.), at(length, 1.02, 0.98, 1., 0.));
    return gun_through(m, l, (b->fine.seg > 1 ? 5 : per));
    #undef at
}

/// A grip of two panels let in between metal straps that show down its back, its front and round its foot. It begins at
/// `seam` (from its front to its back, x, z, r), the line its frame ends at too, so neither lies on the other. `half`: half as
/// broad as the straps.
void bench_inlet(Bench *b, const char *bone, const char *wood, const char *strap, float used, GunRings rings, D3s seam, double half) {
    Mem *m = b->m;
    D3 a = AT(seam, 0); D3 c = AT(seam, seam.n - 1);
    // Drawn in as it comes out, a small round would turn inside out: its two ends are corners.
    D3s line = EACH_OF(D3s, q, seam, (q.c[2] < 6. ? Q(q.c[0], q.c[1], 0.) : q));
    D3s below = gun_concat(m, HOLES(line, QS(Q(-160., c.c[1], 0.), Q(-160., -170., 0.), Q(40., -170., 0.), Q(40., a.c[1], 0.))));
    Shape metal = gun_keep(m, bench_loft(b, rings, P(0., 2.8)), bench_mill(b, below, NONE, P(-half, half), 0.));
    bench_rubbed(b, bone, strap, 0.6f, metal);
    Shape body = bench_loft(b, EACH_OF(GunRings, r, rings, ring_out(r, 0.35)), P(0., 2.8));
    D2s l = bench_trace(b, below);
    FOR(double, s, 1., -1.) { Shape tool = bench_drafted(b, l, P((half - 0.2) * s, 32. * s), 0.03); bench_rubbed(b, bone, wood, used, gun_keep(m, body, tool)); }
}

/// Scales let onto the sides of a grip: what is inside `outline` of the grip stood out by `out`.
void bench_scales(Bench *b, const char *bone, const Gun *g, GunRings rings, double out, D3s outline) {
    Mem *m = b->m;
    const char *mat = gun_hand(g);
    GunRings big = EACH_OF(GunRings, r, rings, ring_out(r, out));
    Shape body = bench_loft(b, big, P(0., 0.));
    // Its edge slants in as it comes out, so it catches the light all round.
    double broad = 0.;
    for (size_t i = 0; i < rings.n; i++) broad = most(broad, rings.p[i].broad);
    D2s l = bench_trace(b, outline);
    FOR(double, s, 1., -1.) {
        Shape tool = bench_drafted(b, l, P(broad * 0.78 * s, (broad + out + 2.) * s), 0.5);
        bench_rubbed(b, bone, mat, 0.8f, gun_keep(m, body, tool));
    }
}

/// A magazine as it is seen when it is out: its body with pressed ribs, a foot, and the first rounds between its lips.
/// `path`: rings from the mouth down; it goes with the joint "magazine", which leaves along it.
void bench_magazine(Bench *b, const char *parent, GunRings rings, D2 around, D3 foot, const char *mat, bool ribs) {
    Mem *m = b->m;
    Ring top = AT(rings, 0);
    bench_joint(b, "magazine", parent, top.at);
    Shape body = bench_loft(b, rings, P(0., 0.));
    size_t n = rings.n;
    Shape body2 = (ribs ? ({
            // Two hollows down each side.
            #define line(k_, w_, s_) ({ GunRings l_1 = MANY_OF(GunRings, n - 1 - 1, i_1_, ({ size_t i_1 = i_1_ + 1; ({ Ring r_1 = AT(rings, i_1); double sn_1 = sin(drad(r_1.lean)), c_1 = cos(drad(r_1.lean)); (Ring){.at = Q(r_1.at.c[0] + c_1 * r_1.length * (k_), (s_) * (r_1.broad + 1.0), r_1.at.c[2] + sn_1 * r_1.length * (k_)), .length = (w_), .broad = 1.7, .square = 2., .lean = r_1.lean, .egg = 0.}; }); })); LOFTED_WITH(b, (b->fine.seg > 1 ? 12 : 8), l_1, P(1., 1.)); })
            gun_cut(m, body, ({ Shapes flat_ = {0}; FOR(double, s, 1., -1.) APPEND(flat_, SHAPES(line(0.36, 1.9, s), line(-0.30, 1.9, s))); flat_; })); }) : body);
    bench_rubbed(b, "magazine", mat, 0.35f, body2);
    Ring last = AT(rings, n - 1);
    double turn1 = drad(last.lean), sn = sin(turn1), c = cos(turn1);
    #define down(d_) Q(last.at.c[0] + sn * (d_), last.at.c[1], last.at.c[2] - c * (d_))
    // Its foot: how deep, and how much larger than the body ahead and to the sides.
    #define base(d_, o_) ({ Ring z_ = last; z_.at = down((d_)); z_.length = last.length + foot.c[1] + (o_); z_.broad = last.broad + foot.c[2] + (o_); z_; })
    Shape foot_ = bench_loft(b, RINGS(base(-0.4, -0.5), base(foot.c[0], 0.)), P(0.6, 1.4));
    bench_rubbed(b, "magazine", "Polymer", 0.5f, foot_);
    if (around.c[0] > 0.) {
        // Brass case, copper-coloured nose, lying nose ahead in the mouth, the next one under it at the other side.
        double sn2 = sin(drad(top.lean)), c2 = cos(drad(top.lean));
        double r = around.c[0]; double length = around.c[1];
        for (size_t i = 0; i < 2; i++) {
            double d = r * 0.35 - (double)i * r * 1.55;
            double y = top.broad * 0.30 * (i == 0 ? 1. : -1.);
            double from = -length * 0.52;
            D3 at = Q(top.at.c[0] - sn2 * d + c2 * from, y, top.at.c[2] + c2 * d + sn2 * from);
            D2s prof = PS(P(0., 0.), P(r, 0.), P(r * 0.99, length * 0.62), P(r * 0.78, length * 0.69), P(r * 0.70, length * 0.80), P(r * 0.44, length * 0.93), P(0., length));
            Shape s = gun_swung(m, bench_turned_by(b, prof, at, TO_AHEAD, (b->fine.seg > 1 ? 32 : 10)), at, 1, -top.lean);
            bench_add(b, "magazine", "Brass", s);
        }
    }
    #undef line
    #undef down
    #undef base
}

/// A notch behind and a post ahead, each with its spots to aim by.
void bench_sights(Bench *b, const char *bone, D3 back, D3 front, double broad, bool spots) {
    Mem *m = b->m;
    double x = back.c[0], z = back.c[1], h = back.c[2];
    D3s l = QS(Q(x, z - 1., 0.), Q(x + 13., z - 1., 0.), Q(x + 12., z + h * 0.45, 1.), Q(x + 4., z + h, 1.), Q(x, z + h, 0.5));
    Shape b1 = gun_cut(m, bench_mill(b, l, NONE, P(-broad / 2., broad / 2.), 0.6), SHAPES(bench_block(b, Q(x - 2., -1.7, z + h * 0.36), Q(x + 15., 1.7, z + h + 2.), 0.)));
    bench_rubbed(b, bone, "Steel", 0.5f, b1);
    double x1 = front.c[0], z1 = front.c[1], h1 = front.c[2];
    D3s l2 = QS(Q(x1, z1 - 1., 0.), Q(x1 + 12., z1 - 1., 0.), Q(x1 + 9.5, z1 + h1 * 0.6, 2.), Q(x1 + 3.5, z1 + h1, 0.6), Q(x1, z1 + h1, 0.4));
    Shape f = bench_mill(b, l2, NONE, P(-1.75, 1.75), 0.4);
    bench_rubbed(b, bone, "Steel", 0.6f, f);
    if (spots) {
        const struct { double a, b, c; } row1[] = { { x, -broad * 0.27, z + h * 0.62 }, { x, broad * 0.27, z + h * 0.62 }, { x1, 0., z1 + h1 * 0.68 } };
        for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x2 = row1[i_].a, y = row1[i_].b, z2 = row1[i_].c;
            Shape d = bench_turned(b, PS(P(0., -0.5), P(1.0, -0.5), P(1.0, 0.12), P(0.8, 0.2), P(0., 0.2)), Q(x2, y, z2), TO_BACK);
            bench_add(b, bone, "Mark", d);
        }
    }
}

/// Slanted cuts for the fingers in both sides of a slide or a bolt.
Shapes bench_ridges(const Bench *b, D2 x, D2 z, double y, double step, double slant, double deep) {
    Mem *m = b->m;
    size_t n = place(most(round(((x.c[1] - x.c[0]) / step)), 1.));
    return ({ Shapes flat_ = {0}; for (size_t i = 0; i < n; i++) APPEND(flat_, ({ double a = x.c[0] + (double)i * step; double w = step * 0.46; D3s l = QS(Q(a, z.c[0], 0.), Q(a + w, z.c[0], 0.), Q(a + w + slant, z.c[1], 0.), Q(a + slant, z.c[1], 0.)); SHAPES(bench_mill(b, l, NONE, P(y - deep, y + 3.), 0.), bench_mill(b, l, NONE, P(-y - 3., -y + deep), 0.)); })); flat_; });
}
