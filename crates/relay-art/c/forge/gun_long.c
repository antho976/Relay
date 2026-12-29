// Guns for two hands: the rifle, the shotgun, the submachine gun, the sniper's rifle and one that never was.
#include "forge/gun.h"

static void bench_pad(Bench *b, double x, double low, double high, double half);

/// The end of a wooden stock, whose last ring this is: a thin line of metal and a pad. Where a strap goes on it.
D3 bench_butt(Bench *b, Ring last) {
    Mem *m = b->m;
    double e = last.at.c[0];
    #define at(d_, o_) ({ Ring z_ = ring_out(last, (o_)); z_.at = Q(e - (d_), 0., last.at.c[2]); z_; })
    Shape line = bench_loft(b, RINGS(at(-0.4, 0.5), at(2.6, 0.5)), P(0., 0.));
    bench_add(b, "gun", "Steel", line);
    Shape pad = bench_loft(b, RINGS(at(2.6, 0.2), at(8., 0.4), at(15., -0.6)), P(0., 4.));
    Shape pad2 = gun_cut(m, pad, MANY_OF(Shapes, 7, i, bench_block(b, Q(e - 30., -40., last.at.c[2] - last.length + 12. + (double)i * last.length * 0.27), Q(e - 17.4, 40., last.at.c[2] - last.length + 14.6 + (double)i * last.length * 0.27), 0.)));
    bench_rubbed(b, "gun", "Rubber", 0.5f, pad2);
    return Q(e + 60., 0., last.at.c[2] - last.length * 0.72);
    #undef at
}

/// What goes to the shoulder. `x`, `z`: where it leaves the receiver, `h` half as high as that is there, `long` to its
/// end; `drop`: how far a wooden one falls away from the barrel's line, 1 for a shotgun's.
D3 bench_stock(Bench *b, const Gun *g, double x, double z, double h, double length, double drop) {
    Mem *m = b->m;
    double e = x - length;
    const char *hard = (like(g->grip, "wood") || like(g->grip, "ivory") ? gun_hand(g) : "Polymer");
    if (like(g->stock, "none")) {
        Shape cap = bench_drawn(b, gun_rect(m, -14., z - h, 14., z + h, 5.), NONE, P(x - 7., x), 1.6);
        bench_rubbed(b, "gun", "Steel", 0.3f, cap);
        Shape eye = bench_wire(b, MANY_OF(D3s, 14, i, ({ double turn1 = ((double)i / 14. * DTAU), s = sin(turn1), c = cos(turn1); Q(x - 10. - 6. * c, 0., z - 2. + 9. * s); })), 2., true);
        bench_rubbed(b, "gun", "Steel", 0.6f, eye);
    } else if (like(g->stock, "wire")) {
        // Two pressed struts with slots in them, a brace under, a plate for the shoulder; it folds at a block with a pin.
        Shape hub = bench_block(b, Q(x - 16., -13., z - h * 0.9), Q(x + 1., 13., z + h * 0.9), 2.4);
        bench_rubbed(b, "gun", "Steel", 0.3f, hub);
        Shape pin = bench_turned(b, PS(P(0., 0.), P(3.4, 0.), P(4., 0.6), P(4., 2.6), P(3., 3.4), P(0., 3.4)), Q(x - 8., 0., z + h * 0.9 - 0.4), TO_UP);
        bench_rubbed(b, "gun", "Bright", 0.4f, pin);
        double a = x - 13.; double c = e + 8.;
        double third = (a - c - 34.) / 3.;
        Rings slots = MANY_OF(Rings, 3, i, ({ double p = c + 20. + (double)i * third; gun_rect(m, p, z + 2.4, p + third - 8., z + 6.6, 2.); }));
        FOR(double, s, 1., -1.) {
            Shape strut = bench_mill(b, QS(Q(a, z + 9.6, 1.5), Q(c - 4., z + 8.6, 2.), Q(c - 4., z - 0.6, 3.), Q(c + 14., z - 0.2, 5.), Q(a, z - 0.6, 1.5)), slots, (s > 0. ? P(8.4, 12.4) : P(-12.4, -8.4)), 0.9);
            bench_rubbed(b, "gun", "Steel", 0.45f, strut);
        }
        Shape brace = bench_mill(b, QS(Q(c + 96., z + 6., 3.), Q(c + 78., z + 6., 3.), Q(c - 2., z - 74., 4.), Q(c - 2., z - 88., 3.), Q(c + 6., z - 88., 5.), Q(c + 98., z - 0.6, 5.)), HOLES(QS(Q(c + 77., z - 1.6, 3.), Q(c + 7., z - 71., 3.), Q(c + 9.6, z - 77., 2.), Q(c + 84., z - 3.4, 2.))), P(-4., 4.), 1.2);
        bench_rubbed(b, "gun", "Steel", 0.4f, brace);
        FOR(double, d, 84., 14.) { Shape rung = bench_rod(b, Q(c + d, -8.8, z + 4.4), TO_LEFT, 2.6, 17.6, 0.2); bench_add(b, "gun", "Bright", rung); }
        Shape plate = bench_drawn(b, gun_rect(m, -13.4, z - 90., 13.4, z + 14., 6.), NONE, P(c - 5., c), 1.4);
        bench_rubbed(b, "gun", "Steel", 0.5f, plate);
        bench_pad(b, c - 4.6, z - 91., z + 15., 14.2);
    } else if (like(g->stock, "classic")) {
        // Wood drawn back from the receiver: a wrist, a comb, and a butt with a pad.
        GunRings k = RINGS(gun_ring(P(x + 2., z - 1.), h, 15.5, 3.4, 90.), gun_ring(P(x - length * 0.10, z - 4. * drop), h * 0.88, 14.6, 2.8, 93.), gun_ring(P(x - length * 0.23, z - 14. * drop), h * 0.86, 14.6, 2.4, 96.), gun_ring(P(x - length * 0.38, z - 26. * drop), h * 1.12, 16.4, 2.3, 96.), gun_ring(P(x - length * 0.62, z - 39. * drop), h * 1.6, 18.6, 2.3, 94.), gun_ring(P(x - length * 0.86, z - 48. * drop), h * 2.02, 19.8, 2.4, 91.), gun_ring(P(e, z - 51. * drop), h * 2.2, 20.2, 2.4, 90.));
        GunRings rings = gun_through(m, k, (b->fine.seg > 1 ? 6 : 3));
        Shape body = bench_loft(b, rings, P(0., 0.));
        bench_rubbed(b, "gun", (like(g->grip, "polymer") ? "Wood" : gun_hand(g)), 0.6f, body);
        bench_butt(b, AT(rings, rings.n - 1));
    } else if (like(g->stock, "skeleton")) {
        // Milled out of one plate, its cheek rest and its pad on it.
        double top = z + h * 0.55;
        double c = top - 12.6;
        // The tube that holds the spring, turned, with a collar and a nut where it goes into the receiver.
        Shape tube = bench_turned(b, PS(P(0., e + 6.), P(11.6, e + 6.), P(12.6, e + 7.), P(12.6, x - 22.), P(13.4, x - 21.), P(13.4, x - 14.), P(12.6, x - 13.), P(12.6, x - 11.), P(15.6, x - 10.), P(15.6, x - 1.4), P(14.4, x), P(0., x)), Q(0., 0., c), TO_AHEAD);
        Shapes bites = MANY_OF(Shapes, 8, i, gun_swung(m, bench_block(b, Q(x - 11., -1.8, c + 13.4), Q(x - 5., 1.8, c + 18.), 0.), Q(0., 0., c), 0, (double)i * 45. + 22.5));
        bench_rubbed(b, "gun", "Alloy", 0.4f, gun_cut(m, tube, bites));
        // One strut from under it to the foot, moulded, waisted; its sides hollowed so that it is a rib with two flanges.
        D3s outer = QS(Q(x - 26., c - 6., 5.), Q(x - 26., z - h - 7., 9.), Q(x - 58., z - h - 13., 24.), Q(e + 58., z - 72., 30.), Q(e + 24., z - 101., 12.), Q(e + 3., z - 101., 7.), Q(e + 3., top + 2., 7.), Q(e + 25., top + 2., 7.), Q(e + 25., c - 9., 5.));
        D3s hole = QS(Q(x - 46., c - 20., 9.), Q(x - 62., z - h - 3., 12.), Q(e + 52., z - 56., 22.), Q(e + 27., z - 77., 9.), Q(e + 27., c - 20., 8.));
        Shape web = bench_mill(b, outer, HOLES(hole), P(-11.4, 11.4), 4.2);
        Shapes t = (Shapes){0};
        FOR(double, s, 1., -1.) {
            #define y(d_) (s > 0. ? P(11.4 - (d_), 30.) : P(-30., -11.4 + (d_)))
            PUSH(m, t, bench_mill(b, QS(Q(x - 66., z - h - 7.2, 3.), Q(e + 60., z - 63.6, 8.), Q(e + 57., z - 67.4, 3.), Q(x - 64., z - h - 10.6, 3.)), NONE, y(2.2), 0.));
            PUSH(m, t, bench_mill(b, gun_rect(m, e + 11., z - 92., e + 17., c - 24., 3.), NONE, y(2.2), 0.));
        }
        // A strap goes through its foot.
        PUSH(m, t, bench_mill(b, gun_rect(m, e + 9., c - 17., e + 19., c - 14., 1.5), NONE, P(-30., 30.), 0.));
        bench_rubbed(b, "gun", hard, 0.45f, gun_cut(m, web, t));
        Shape rest = bench_loft(b, gun_through(m, RINGS(gun_ring(P(e + 30., top + 0.6), 5., 12., 3., 90.), gun_ring(P(e + 74., top + 3.4), 8., 14.8, 2.8, 90.), gun_ring(P(x - 66., top + 0.6), 5., 11.8, 3., 90.)), (b->fine.seg > 1 ? 6 : 3)), P(3., 3.));
        bench_rubbed(b, "gun", "Rubber", 0.7f, rest);
        BOTH(s, to) {
            // Two bolts through the clamp, and the socket a strap's stud is pushed into.
            FOR(double, d, 32., 40.) { bench_screw(b, "gun", Q(x - d, s * 11.2, z - h - 3.2), to, 2.6, true, 0.); }
            Shape cup = bench_turned(b, PS(P(3.4, 0.), P(5.6, 0.), P(5.6, 0.7), P(5., 1.2), P(3.8, 1.2), P(3.4, 0.8), P(3.4, 0.)), Q(e + 14., s * 11.1, z - 95.5 + 0.), to);
            bench_rubbed(b, "gun", "Bright", 0.3f, cup);
            Shape deep = bench_turned(b, PS(P(0., 0.), P(3.5, 0.), P(3.5, 0.3), P(0., 0.3)), Q(e + 14., s * 11.2, z - 95.5), to);
            bench_add(b, "gun", "Dark", deep);
        }
        bench_pad(b, e + 4., z - 106., top + 6., 14.);
    } else {
        // A tube with a stock that slides on it.
        Shape tube = bench_turned(b, PS(P(0., x - length * 0.62), P(13., x - length * 0.62), P(14.4, x - length * 0.62 + 2.), P(14.4, x - 10.), P(17.2, x - 9.), P(17.2, x - 1.), P(14., x + 1.), P(0., x + 1.)), Q(0., 0., z), TO_AHEAD);
        bench_rubbed(b, "gun", "Steel", 0.4f, tube);
        Shapes nut = MANY_OF(Shapes, 6, i, gun_swung(m, bench_block(b, Q(x - 12., -2.2, z + 15.4), Q(x - 4., 2.2, z + 20.), 0.), Q(0., 0., z), 0, (double)i * 60.));
        Shape ring_ = gun_cut(m, bench_turned(b, PS(P(13., x - 9.6), P(18.6, x - 9.6), P(18.6, x - 2.4), P(13., x - 2.4), P(13., x - 9.6)), Q(0., 0., z), TO_AHEAD), nut);
        bench_add(b, "gun", "Steel", ring_);
        double a = x - length * 0.26;
        D3s outer = QS(Q(a, z + 19., 6.), Q(e + 4., z + 21., 5.), Q(e + 4., z - 92., 5.), Q(e + 20., z - 95., 8.), Q(e + 44., z - 56., 22.), Q(a - 24., z - 27., 12.), Q(a, z - 22., 5.));
        D3s hole = QS(Q(e + 24., z - 22., 5.), Q(e + 24., z - 71., 6.), Q(e + 47., z - 41., 12.), Q(a - 58., z - 24.5, 4.));
        Shape body = bench_mill(b, outer, HOLES(hole), P(-18.6, 18.6), 2.6);
        Shapes tools = (Shapes){0};
        FOR(double, s, 1., -1.) {
            #undef y
            #define y(d_) (s > 0. ? P(18.6 - (d_), 30.) : P(-30., -18.6 + (d_)))
            // Drawn in toward its foot, with a long hollow along the tube.
            PUSH(m, tools, bench_mill(b, QS(Q(a + 4., z - 19., 0.), Q(e - 4., z - 22., 0.), Q(e - 4., z - 120., 0.), Q(a + 4., z - 120., 0.)), NONE, y(5.6), 0.));
            PUSH(m, tools, bench_mill(b, QS(Q(a - 12., z + 8., 4.), Q(e + 26., z + 8., 4.), Q(e + 26., z - 6., 4.), Q(a - 12., z - 6., 4.)), NONE, y(1.8), 0.));
            PUSH(m, tools, bench_flat(b, QS(Q(e + 60., s * 20., 0.), Q(a + 4., s * 15.4, 0.), Q(a + 4., s * 40., 0.), Q(e + 60., s * 40., 0.)), NONE, P(z - 60., z + 60.), 0.));
        }
        bench_rubbed(b, "gun", hard, 0.45f, gun_cut(m, body, tools));
        Shape lever = bench_mill(b, QS(Q(a - 6., z - 24., 2.), Q(a - 44., z - 26., 2.), Q(a - 40., z - 35., 4.), Q(a - 12., z - 31., 5.)), NONE, P(-7., 7.), 1.2);
        bench_rubbed(b, "gun", hard, 0.6f, lever);
        bench_pad(b, e + 4., z - 92., z + 20., 16.5);
    }
    // Where a strap is fixed under it.
    return (like(g->stock, "none") ? Q(x - 13., 0., z - 12.) : like(g->stock, "wire") ? Q(e + 98., 0., z - 1.) : like(g->stock, "classic") ? Q(x - length * 0.62, 0., z - 39. * drop - h * 1.6 - 1.) : like(g->stock, "skeleton") ? Q(e + 15., 0., z - 102.) : Q(e + 13., 0., z - 94.));
    #undef y
}

/// What makes a moulded magazine stiff and easy to hold: bars across its lower half that stop short of a spine down each
/// side, two lines where its halves were welded, a plate under it with the catch that holds that.
static void bench_moulded_ribs(Bench *b, Ring (*path)(double), double length) {
    Mem *m = b->m;
    double first = length * 0.40;
    size_t n = place(most(floor(((length - 18. - first) / 8.2)), 1.));
    // What is hidden of a bar inside the box is not worth more sides than its corners need.
    Bench coarse = bench_with(b, least_of(b->fine.loft, (b->fine.seg > 1 ? 64 : 20)));
    #define along(r_, k_) ({ double s_1 = sin(drad(r_.lean)), c_1 = cos(drad(r_.lean)); P(r_.at.c[0] + c_1 * (k_), r_.at.c[2] + s_1 * (k_)); })
    for (size_t i = 0; i < n; i++) {
        double d = first + (double)i * 8.2;
        // Round its front, and round its back, up to the spine.
        Shape whole = (b->fine.seg > 1 ? bench_loft(&coarse, RINGS(ring_out(path(d), 0.1), ring_out(path(d + 0.7), 0.95), ring_out(path(d + 3.1), 0.95), ring_out(path(d + 3.8), 0.1)), P(0., 0.)) : bench_loft(&coarse, RINGS(ring_out(path(d + 0.4), 0.95), ring_out(path(d + 3.5), 0.95)), P(0., 0.)));
        D2 p = along(path(d - 3.), 0.); D2 q = along(path(d + 7.), 0.);
        Shape gap = bench_mill(b, QS(Q(p.c[0] - 4.4, p.c[1], 0.), Q(p.c[0] + 4.4, p.c[1], 0.), Q(q.c[0] + 4.4, q.c[1], 0.), Q(q.c[0] - 4.4, q.c[1], 0.)), NONE, P(-40., 40.), 0.);
        bench_rubbed(b, "magazine", "Polymer", 0.45f, gun_cut(m, whole, SHAPES(gap)));
    }
    size_t steps = (b->fine.seg > 1 ? 12 : 4); size_t around = (b->fine.seg > 1 ? 12 : 8);
    FOR(double, s, 1., -1.) {
        GunRings spine = MANY_OF(GunRings, steps+1, i, ({ __auto_type r = path(44. + (length - 50.) * (double)i / (double)steps); (Ring){.at = Q(r.at.c[0], s * (r.broad - 0.2), r.at.c[2]), .length = 3.1, .broad = 1.2, .square = 4., .lean = r.lean, .egg = 0.}; }));
        Shape bar = LOFTED_WITH(b, around, spine, P(0.8, 0.));
        bench_rubbed(b, "magazine", "Polymer", 0.45f, bar);
    }
    __auto_type end = path(length + 9.);
    Shape latch = bench_turned(b, PS(P(0., -2.), P(3.6, -2.), P(3.6, 0.4), P(3., 0.9), P(0., 0.9)), Q(end.at.c[0], 0., end.at.c[2] - 0.6), TO_DOWN);
    bench_rubbed(b, "magazine", "Steel", 0.5f, gun_swung(m, latch, end.at, 1, -end.lean));
    #undef along
}

/// Rubber for the shoulder, grooved.
static void bench_pad(Bench *b, double x, double low, double high, double half) {
    Mem *m = b->m;
    Shape pad = bench_drawn(b, gun_rect(m, -half, low, half, high, half * 0.55), NONE, P(x - 13., x + 0.6), 3.);
    size_t n = place(floor(((high - low - 16.) / 12.)));
    Shapes cuts = MANY_OF(Shapes, n, i, bench_block(b, Q(x - 20., -60., low + 10. + (double)i * 12.), Q(x - 10.6, 60., low + 13.8 + (double)i * 12.), 0.));
    bench_rubbed(b, "gun", "Rubber", 0.5f, gun_cut(m, pad, cuts));
}

/// A pistol grip under a receiver, its scales on it.
GunRings bench_handle(Bench *b, const Gun *g, D2 top, double lean, double length) {
    Mem *m = b->m;
    // Behind its top a web runs up for the fork of the hand; its back swells into the palm, and its foot is flared so the hand stays on it.
    double s = sin(drad(lean)), c = cos(drad(lean));
    double length2 = length * 0.93;
    #define at(d_, k_, w_, l_, ahead_) gun_ring(P(top.c[0] - s * (d_) * length2 + (ahead_), top.c[1] - c * (d_) * length2), 20.4 * (k_), 13.6 * (w_), 2.7, -lean * (l_))
    GunRings k = RINGS(at(0., 1.52, 0.80, 0.25, -9.6), at(0.05, 1.32, 0.84, 0.4, -6.4), at(0.11, 1.05, 0.86, 0.65, -2.4), at(0.20, 0.93, 0.90, 0.9, -0.6), at(0.36, 0.96, 1.0, 1., -0.8), at(0.55, 1.03, 1.07, 1.05, -1.2), at(0.74, 0.97, 1.02, 1., -0.2), at(0.90, 1.01, 0.99, 0.9, 0.4), at(1., 1.13, 1.03, 0.8, 0.8));
    GunRings rings = (b->fine.seg > 1 ? gun_through(m, k, 5) : k);
    Shape body = bench_loft(b, rings, P(0., 3.));
    const char *mat = (like(g->grip, "rubber") ? "Polymer" : gun_hand(g));
    bench_rubbed(b, "gun", mat, (like(g->grip, "wood") || like(g->grip, "ivory") ? 0.8f : 0.5f), body);
    if (!like(g->grip, "wood") && !like(g->grip, "ivory")) {
        #define p(d_, a_, r_) Q(top.c[0] - s * (d_) + c * (a_), top.c[1] - c * (d_) - s * (a_), (r_))
        bench_scales(b, "gun", g, rings, 0.9, QS(p(22., -12.5, 5.), p(22., 15., 6.), p(length2 - 12., 16., 6.), p(length2 - 12., -14., 6.), p(length2 * 0.5, -16., 14.)));
    }
    return rings;
    #undef at
    #undef p
}

/// What tames the flash: a tube with long slots, or a block with ports to the sides.
static double bench_muzzle(Bench *b, const char *bone, double x, double z, double r, double bore, bool ports) {
    Mem *m = b->m;
    D3 at = Q(0., 0., z);
    return (ports ? ({
            double e = x + 58.;
            double w = r * 1.12;
            Shape body = bench_drawn(b, QS(Q(-w, z - w * 0.7, 2.), Q(-w * 0.6, z - w, 2.), Q(w * 0.6, z - w, 2.), Q(w, z - w * 0.7, 2.), Q(w, z + w * 0.7, 2.), Q(w * 0.6, z + w, 2.), Q(-w * 0.6, z + w, 2.), Q(-w, z + w * 0.7, 2.)), NONE, P(x, e), 1.4);
            Shapes t = SHAPES(bench_turned(b, PS(P(0., x - 2.), P(bore + 1.2, x - 2.), P(bore + 1.2, e - 1.4), P(bore + 3., e + 1.), P(0., e + 1.)), at, TO_AHEAD));
            for (size_t i = 0; i < 3; i++) { double a = x + 13. + (double)i * 14.; PUSH(m, t, bench_mill(b, QS(Q(a, z - r * 0.56, 1.6), Q(a + 8., z - r * 0.56, 1.6), Q(a + 5., z + r * 0.56, 1.6), Q(a - 3., z + r * 0.56, 1.6)), NONE, P(-50., 50.), 0.)); }
            bench_rubbed(b, bone, "Barrel", 0.4f, gun_cut(m, body, t));
            Shape core = bench_turned(b, PS(P(0., x), P(bore + 1., x), P(bore + 1., x + 7.), P(0., x + 7.)), at, TO_AHEAD);
            bench_add(b, bone, "Dark", core);
            e; }) : ({
            double e = x + 44.;
            Shape body = bench_turned(b, PS(P(0., x), P(r * 0.9, x), P(r * 1.06, x + 1.4), P(r * 1.06, x + 7.), P(r, x + 8.), P(r, e - 1.6), P(r - 1.4, e), P(bore + 1.6, e), P(bore + 0.8, e - 1.2), P(bore + 0.8, x + 6.), P(0., x + 6.)), at, TO_AHEAD);
            Shapes t = MANY_OF(Shapes, 5, i, gun_swung(m, bench_flat(b, gun_snub(m, QS(Q(x + 14., -1.6, 0.), Q(e - 6., -1.6, 0.), Q(e - 6., 1.6, 0.), Q(x + 14., 1.6, 0.)), 1.), NONE, P(z + bore * 0.4, z + r + 4.), 0.), at, 0, (double)i * 60. - 120.));
            bench_rubbed(b, bone, "Barrel", 0.4f, gun_cut(m, body, t));
            e; }));
}

/// The way of a rifle's magazine: rings `d` from its mouth.
static Ring rifle_path(double d) { double f = d / 430., s = sin(f), c = cos(f); return gun_ring(P(143. + 430. * (1. - c), -26. - 430. * s), 26.5, 10.6, 5., ddeg(f) + 1.); }

/// A box of a receiver, a rail all along its top, a curved magazine before the hand. The receiver's back is x = 0.
Mounts gun_rifle(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double RAIL = 17.;
    double fore = 190. + 185. * g->length;
    double l = fore + 85. * g->length;
    bool wood = (like(g->grip, "wood") || like(g->grip, "ivory"));
    // ---- upper receiver
    D3s sec = QS(Q(-13., -13., 1.), Q(13., -13., 1.), Q(15.8, -7., 2.), Q(15.8, 6., 4.), Q(10.4, 17.4, 2.), Q(-10.4, 17.4, 2.), Q(-15.8, 6., 4.), Q(-15.8, -7., 2.));
    Shape up = bench_drawn(b, sec, NONE, P(0., 190.), 1.2);
    Shapes t = SHAPES(bench_mill(b, gun_rect(m, 100., -6.6, 162., 8.4, 3.), NONE, P(-30., -5.), 0.), bench_mill(b, gun_rect(m, 92., 2.6, 178., 7.4, 2.4), NONE, P(12., 30.), 0.), bench_mill(b, QS(Q(4., -6., 0.), Q(4., 8., 0.), Q(-2., 8., 0.), Q(-2., -14., 0.), Q(14., -14., 0.)), NONE, P(-30., 30.), 0.), bench_block(b, Q(-2., 12.2, -13.6), Q(200., 20., -12.1), 0.), bench_block(b, Q(-2., -20., -13.6), Q(200., -12.2, -12.1), 0.), bench_block(b, Q(14., 11.4, 14.4), Q(182., 20., 20.), 0.), bench_block(b, Q(14., -20., 14.4), Q(182., -11.4, 20.), 0.), bench_mill(b, gun_rect(m, 176., -5., 186., 4., 1.6), NONE, P(15., 30.), 0.), bench_mill(b, gun_rect(m, 176., -5., 186., 4., 1.6), NONE, P(-30., -15.), 0.));
    // The line it parts from the lower one at, and a step under the rail.
    // Panels milled a little into its sides.
    EACH(D2, y, PS(P(15.1, 30.), P(-30., -15.1))) { PUSH(m, t, bench_mill(b, QS(Q(20., -5., 2.), Q(84., -5., 2.), Q(84., 5., 2.), Q(30., 5., 4.)), NONE, y, 0.)); }
    bench_rubbed(b, "gun", "Alloy", 0.35f, gun_cut(m, up, t));
    bench_rail(b, "gun", "Alloy", P(3., fore - 4.), P(0., RAIL - 1.), TO_UP);
    // The lump that throws cases ahead, the plug of the closing help, the port's lid hung open.
    Shape lump = bench_mill(b, QS(Q(84., -7., 0.), Q(99., -7., 0.), Q(99., 8.4, 1.), Q(94., 8.4, 2.)), NONE, P(-20.6, -13.), 2.4);
    bench_rubbed(b, "gun", "Alloy", 0.3f, lump);
    Shape lid = bench_mill(b, gun_rect(m, 101., -21., 161., -8., 2.), NONE, P(-17.4, -15.4), 0.5);
    bench_add(b, "gun", "Steel", gun_cut(m, lid, SHAPES(bench_mill(b, gun_rect(m, 108., -18., 154., -11., 1.5), NONE, P(-20., -16.8), 0.))));
    Shape hinge = bench_rod(b, Q(99., -16.4, -7.6), TO_AHEAD, 1.5, 64., 0.3);
    bench_add(b, "gun", "Bright", hinge);
    // Its housing stands out of the side as a round tower laid back, the button comes out of that behind.
    #define help(p_) gun_swung(m, (p_), Q(70., -13.4, 2.), 2, 24.)
    Shape tower = bench_turned(b, PS(P(0., -16.), P(5., -13.), P(7.6, -7.), P(7.6, 9.), P(6.9, 9.8), P(0., 9.8)), Q(70., -13.4, 2.), TO_BACK);
    bench_rubbed(b, "gun", "Alloy", 0.35f, help(tower));
    Shape stem_ = bench_turned(b, PS(P(0., 8.), P(4.4, 8.), P(4.4, 13.), P(0., 13.)), Q(70., -13.4, 2.), TO_BACK);
    bench_rubbed(b, "gun", "Bright", 0.3f, help(stem_));
    Shape button = bench_knurl(b, Q(57.4, -13.4, 2.), TO_BACK, 6.2, 4.6, (b->fine.seg > 1 ? 30 : 16), 0.5);
    Shape face = bench_turned(b, PS(P(0., 0.), P(5.5, 0.), P(5., 0.9), P(0., 1.3)), Q(52.9, -13.4, 2.), TO_BACK);
    bench_rubbed(b, "gun", "Steel", 0.7f, help(button));
    bench_rubbed(b, "gun", "Steel", 0.7f, help(face));
    // ---- the bolt, seen through the port, with its handle on the left
    bench_joint(b, "bolt", "gun", Q(130., 0., 0.));
    Shape bolt = bench_turned(b, PS(P(0., 98.), P(11.6, 98.), P(12.4, 99.), P(12.4, 164.), P(0., 164.)), Q(0., 0., 1.), TO_AHEAD);
    Shape bolt2 = gun_cut(m, bolt, SHAPES(bench_block(b, Q(112., -14., 9.5), Q(150., 14., 20.), 0.), bench_turned(b, PS(P(0., 140.), P(3.2, 140.), P(3.2, 156.), P(0., 156.)), Q(0., -12.6, 2.), TO_AHEAD)));
    bench_rubbed(b, "bolt", "Bright", 0.6f, bolt2);
    Shape knob = bench_turned(b, PS(P(0., 0.), P(2.6, 0.), P(2.6, 14.), P(0., 14.)), Q(168., 6., 5.), TO_LEFT);
    bench_rubbed(b, "bolt", "Steel", 0.6f, knob);
    // A small hooked tab close to the side, with teeth for the finger across its face.
    Shape tab = bench_flat(b, QS(Q(164.4, 17.2, 1.4), Q(172.4, 17.2, 2.), Q(173.4, 24., 3.), Q(170.6, 29.4, 2.4), Q(165.4, 29.4, 2.), Q(166.4, 23., 5.)), NONE, P(0.6, 9.4), 1.);
    Shapes teeth = MANY_OF(Shapes, (b->fine.seg > 1 ? 4 : 0), i, bench_block(b, Q(172.2, 18., 1.7 + (double)i * 1.9), Q(180., 40., 2.5 + (double)i * 1.9), 0.));
    bench_rubbed(b, "bolt", "Steel", 0.8f, (!teeth.n ? tab : gun_cut(m, tab, teeth)));
    // What draws it: two ears behind, over the stock.
    Shape ears = bench_flat(b, QS(Q(-9., -21., 3.), Q(-10., 0., 0.), Q(-9., 21., 3.), Q(-3., 21., 2.), Q(0., 9., 4.), Q(6., 9., 0.), Q(6., -9., 0.), Q(0., -9., 4.), Q(-3., -21., 2.)), NONE, P(9.8, 15.), 1.1);
    Shapes teeth2 = MANY_OF(Shapes, 4, i, ({ double y = (i < 2 ? 1. : -1.) * (15.4 + (double)(i % 2) * 2.4); bench_block(b, Q(-12., y - 0.45, 5.), Q(-8.2, y + 0.45, 20.), 0.); }));
    bench_rubbed(b, "gun", "Steel", 0.8f, gun_cut(m, ears, teeth2));
    // ---- lower receiver, with the well and the bow
    Shape low = bench_mill(b, QS(Q(1., -12.4, 1.), Q(186., -12.4, 1.), Q(186., -21., 4.), Q(179., -28., 6.), Q(175.6, -51., 4.), Q(111., -56., 4.), Q(112., -40., 9.), Q(104., -31., 7.), Q(24., -31., 9.), Q(8., -27., 7.), Q(1., -22., 4.)), NONE, P(-12.6, 12.6), 1.7);
    // The well: forged a little thicker than the rest, a round step where it begins, flared at its mouth.
    Shape thick = bench_mill(b, QS(Q(113.4, -17.4, 7.), Q(177.6, -17.4, 6.), Q(177.6, -24., 5.), Q(174.6, -50., 3.), Q(111.4, -55., 3.), Q(112.4, -38., 9.)), NONE, P(-14.2, 14.2), 1.9);
    Shape lip = bench_mill(b, QS(Q(110.6, -50.4, 2.), Q(175.2, -45.6, 2.), Q(174.8, -51.8, 2.), Q(110., -57., 2.)), NONE, P(-15.2, 15.2), 1.9);
    // Bars for the fingers across its front, fine ones.
    Shapes t2 = MANY_OF(Shapes, 7, i, ({ double z = -27.4 - (double)i * 2.7; bench_block(b, Q(177.6 + (double)i * -0.4, -30., z - 1.2), Q(190., 30., z), 0.); }));
    FOR(double, s, 1., -1.) {
        #define y(d_, h_) (s > 0. ? P((h_) - (d_), 30.) : P(-30., -(h_) + (d_)))
        // One shallow field milled into the forging, following its outline, that the maker's mark stands in.
        PUSH(m, t2, bench_mill(b, QS(Q(120., -23.6, 4.), Q(170.4, -23.6, 4.), Q(168.2, -42.6, 3.), Q(118.4, -46.6, 3.), Q(118.8, -36., 9.)), NONE, y(0.8, 14.2), 0.));
        // A step all along above the trigger, where the milled deck meets the forged side.
        PUSH(m, t2, bench_mill(b, QS(Q(24., -12., 0.), Q(92., -12., 0.), Q(92., -15.2, 1.5), Q(24., -15.2, 1.5)), NONE, y(0.7, 12.6), 0.));
        // And the edge behind the grip's screw, relieved.
        PUSH(m, t2, bench_mill(b, QS(Q(-4., -24.6, 0.), Q(9., -24.6, 3.), Q(16., -34., 0.), Q(-4., -34., 0.)), NONE, y(1.2, 12.6), 0.));
    }
    #define path(d_) ({ double f_3 = (d_) / 430.; double s_3 = sin(f_3), c_3 = cos(f_3); gun_ring(P(143. + 430. * (1. - c_3), -26. - 430. * s_3), 26.5, 10.6, 5., ddeg(f_3) + 1.); })
    GunRings hole = EACH_OF(GunRings, d, REALS(20., 50.), ring_out(path(d), 0.7));
    PUSH(m, t2, bench_loft(b, hole, P(0., 0.)));
    bench_rubbed(b, "gun", "Alloy", 0.35f, gun_cut(m, gun_join(m, low, SHAPES(thick, lip)), t2));
    bench_bosses(b, "gun", "Alloy", 12.4, 1.5, QS(Q(12., -19.4, 6.), Q(181., -19., 5.6)));
    bench_guard(b, "gun", "Alloy", QS(Q(116., -29., 0.), Q(115., -50., 8.), Q(106., -60.5, 12.), Q(80., -61.6, 14.), Q(60., -58.5, 13.), Q(51.4, -44., 9.), Q(49., -29., 0.)), QS(Q(111., -34.6, 6.), Q(110.6, -48., 8.), Q(103., -56.2, 11.), Q(80., -57.4, 13.), Q(63.6, -54.6, 11.), Q(57., -43., 8.), Q(55.6, -34.6, 6.)), 5.4);
    // The pin the bow turns on, and the one behind that is driven through.
    bench_pins(b, "gun", 5.7, QS(Q(111.6, -40., 1.5), Q(53.6, -40., 1.3)));
    bench_trigger(b, "gun", P(82., -31.), 22., "curved");
    // The two that hold its halves together: a head with a dish in it, pushed from the other side.
    const struct { double a, b; } row1[] = { { 12., 3.7 }, { 181., 3.5 } };
    for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, r = row1[i_].b; BOTH(s, to) { Shape p = bench_turned(b, PS(P(0., -0.6), P(r, -0.6), P(r - 0.2, 0.7), P(r * 0.62, 0.7), P(r * 0.36, 0.), P(0., 0.)), Q(x, s * 13.9, (x < 20. ? -19.4 : -19.)), to); bench_rubbed(b, "gun", "Steel", 0.5f, p); } }
    bench_pins(b, "gun", 12.6, QS(Q(80., -22.5, 1.9), Q(60., -22.5, 1.9)));
    Shape sel = bench_turned(b, PS(P(0., 0.), P(5.4, 0.), P(5.4, 2.4), P(4.6, 3.2), P(0., 3.2)), Q(44., 12.4, -21.), TO_LEFT);
    Shape bar = bench_mill(b, QS(Q(42., -18.4, 2.), Q(60., -17.8, 2.), Q(61., -22., 2.), Q(42., -23.6, 2.)), NONE, P(14.6, 18.), 0.9);
    bench_rubbed(b, "gun", "Steel", 0.8f, sel);
    bench_rubbed(b, "gun", "Steel", 0.8f, gun_cut(m, bar, MANY_OF(Shapes, 3, i, bench_block(b, Q(52.4 + (double)i * 2.4, 17.3, -30.), Q(53.6 + (double)i * 2.4, 20., -10.), 0.))));
    // Its other end on the right, with a short arm for a left hand's thumb.
    Shape sel2 = bench_turned(b, PS(P(0., 0.), P(5.2, 0.), P(5.2, 1.4), P(4.6, 2.), P(2.2, 2.), P(1.8, 1.4), P(0., 1.4)), Q(44., -12.4, -21.), TO_RIGHT);
    bench_rubbed(b, "gun", "Steel", 0.6f, sel2);
    Shape bar2 = bench_mill(b, QS(Q(44., -18.6, 1.6), Q(57., -18.8, 1.6), Q(57.6, -21.8, 1.6), Q(44., -23.4, 1.6)), NONE, P(-16., -13.6), 0.8);
    bench_rubbed(b, "gun", "Steel", 0.7f, bar2);
    Shape press = bench_turned(b, PS(P(0., 0.), P(5., 0.), P(5., 2.), P(4.2, 2.8), P(0., 2.4)), Q(103., -12.4, -23.), TO_RIGHT);
    bench_rubbed(b, "gun", "Steel", 0.8f, press);
    // A fence round that, so that nothing presses it by chance.
    Shape fence = bench_mill(b, QS(Q(93., -14.6, 3.), Q(111., -14.6, 3.), Q(111., -31., 3.), Q(97., -31., 4.), Q(93., -27., 4.)), HOLES(QS(Q(96.4, -17., 3.), Q(109., -17., 3.), Q(109., -29., 3.), Q(98.6, -29., 4.), Q(96.4, -26.4, 3.))), P(-15.2, -11.6), 0.7);
    bench_rubbed(b, "gun", "Alloy", 0.3f, fence);
    const struct { double a, b; } row2[] = { { 66., -20.2 }, { 57., -28. } };
    for (size_t i_ = 0; i_ < COUNT(row2); i_++) { double x = row2[i_].a, z = row2[i_].b; Shape on2 = bench_turned(b, PS(P(0., -0.4), P(1., -0.4), P(1., 0.06), P(0., 0.06)), Q(x, 12.6, z), TO_LEFT); bench_add(b, "gun", "Mark", on2); }
    bench_stamp(b, "gun", "Mark", "R4-018256", P(124., -40.6), -13.4, 2.3);
    // What only a look from close by reads is left to the finer one.
    if (b->fine.seg > 1) {
        bench_stamp(b, "gun", "Mark", "CAL. 5.7 MM", P(124., -36.6), -13.4, 1.7);
        const struct { const char *a; double b; double c; } row3[] = { { "SAFE", 35.2, -14.4 }, { "FIRE", 47.6, -27.6 } };
        for (size_t i_ = 0; i_ < COUNT(row3); i_++) { const char *w = row3[i_].a; double x = row3[i_].b, z = row3[i_].c; bench_stamp(b, "gun", "Mark", w, P(x, z), -12.6, 1.5); }
    }
    bench_stamp(b, "gun", "Mark", "SAFE", P(74., -20.9), 12.6, 1.5);
    bench_stamp(b, "gun", "Mark", "FIRE", P(52.6, -31.2 + 1.4), 12.6, 1.5);
    Shape catch = bench_mill(b, QS(Q(96., -14., 2.), Q(110., -14., 2.), Q(109., -20., 1.), Q(104., -28., 2.), Q(98., -28., 2.), Q(100., -20., 1.)), NONE, P(12., 15.4), 0.9);
    bench_rubbed(b, "gun", "Steel", 0.7f, catch);
    bench_handle(b, g, P(38., -26.), 21., 98.);
    // ---- the barrel in its hand guard
    bench_barrel(b, "gun", (Barrel){.from = 188., .to = l, .r = 8.4, .bore = 3.6, .y = 0., .z = 0.}, g->barrel);
    double e = (gun_has(g, "silencer") ? l : bench_muzzle(b, "gun", l - 4., 0., 11., 3.6, false));
    if (wood) {
        // Two halves of wood round it, a steel cap at each end, the finger groove along the sides.
        GunRings k = RINGS(gun_ring(P(194., -4.), 21., 20., 3., 90.), gun_ring(P(240., -5.), 22.4, 21.4, 2.8, 90.), gun_ring(P(fore - 40., -4.), 20.4, 19., 2.8, 90.), gun_ring(P(fore - 8., -3.), 18.4, 17., 3., 90.));
        Shape body = bench_loft(b, gun_through(m, k, 3), P(0., 0.));
        Shapes t3 = SHAPES(bench_block(b, Q(100., -40., 12.), Q(fore + 10., 40., 60.), 0.), bench_turned(b, PS(P(0., 180.), P(11., 180.), P(11., fore + 9.), P(0., fore + 9.)), Q(0., 0., 0.), TO_AHEAD));
        FOR(double, s, 1., -1.) { GunRings r = EACH_OF(GunRings, r, RINGS(gun_ring(P(222., 0.), 4.4, 5., 2., 90.), gun_ring(P(fore - 40., 0.), 4.4, 5., 2., 90.)), ({ Ring z_ = r; z_.at = Q(r.at.c[0], s * 23., -2.); z_; })); PUSH(m, t3, bench_loft(b, r, P(4., 4.))); }
        for (size_t i = 0; i < 4; i++) { double x = 226. + (double)i * (fore - 290.) / 3.; PUSH(m, t3, bench_mill(b, gun_rect(m, x, 5., x + 22., 9., 2.), NONE, P(-60., 60.), 0.)); }
        bench_rubbed(b, "gun", gun_hand(g), 0.6f, gun_cut(m, body, t3));
        FOR(double, x, 189., fore - 9.) { double r = (x < 200. ? 22. : 19.4); Shape c = bench_loft(b, RINGS(gun_ring(P(x, -4.), r, r - 0.6, 3., 90.), gun_ring(P(x + 7., -4.), r, r - 0.6, 3., 90.)), P(1.2, 1.2)); bench_rubbed(b, "gun", "Steel", 0.4f, gun_cut(m, c, SHAPES(bench_block(b, Q(100., -40., 15.), Q(fore + 10., 40., 60.), 0.)))); }
    } else {
        D3s sec2 = QS(Q(-12., -21., 2.), Q(12., -21., 2.), Q(18.6, -13., 3.), Q(18.6, 7., 3.), Q(11., 16.6, 2.), Q(-11., 16.6, 2.), Q(-18.6, 7., 3.), Q(-18.6, -13., 3.));
        Shape tube = bench_drawn(b, sec2, HOLES(MANY_OF(D3s, 16, i, ({ double turn1 = ((double)i / 16. * DTAU), s = sin(turn1), c = cos(turn1); Q(13.6 * c, 13.6 * s - 1., 0.); }))), P(189., fore), 1.2);
        size_t n = place(most(floor(((fore - 215.) / 38.)), 1.));
        double step = (fore - 212.) / (double)n;
        Shapes t3 = (Shapes){0};
        for (size_t i = 0; i < n; i++) {
            double x = 204. + (double)i * step;
            PUSH(m, t3, bench_mill(b, gun_rect(m, x, -8., x + step - 9., 1.4, 4.7), NONE, P(-50., 50.), 0.));
            PUSH(m, t3, bench_flat(b, gun_snub(m, QS(Q(x, -4.6, 0.), Q(x + step - 9., -4.6, 0.), Q(x + step - 9., 4.6, 0.), Q(x, 4.6, 0.)), 2.8), NONE, P(-60., -8.), 0.));
        }
        // Its nose cut back below.
        PUSH(m, t3, bench_mill(b, QS(Q(fore - 14., -24., 0.), Q(fore + 3., -24., 0.), Q(fore + 3., -6., 0.)), NONE, P(-50., 50.), 0.));
        bench_rubbed(b, "gun", "Polymer", 0.5f, gun_cut(m, tube, t3));
        FOR(double, x, 196.) { FOR(double, s, 1., -1.) { bench_screw(b, "gun", Q(x, s * 18.6, -3.), (s > 0. ? TO_LEFT : TO_RIGHT), 3., true, 0.); } }
    }
    // Gas block and its pipe, the front post on a foot, the back sight folded up.
    Shape block = bench_mill(b, QS(Q(fore + 6., -11., 2.), Q(fore + 26., -11., 2.), Q(fore + 26., 9., 2.), Q(fore + 20., 16., 2.), Q(fore + 6., 16., 2.)), NONE, P(-10.4, 10.4), 1.6);
    bench_rubbed(b, "gun", "Steel", 0.4f, block);
    Shape pipe = bench_rod(b, Q(fore - 12., 0., 12.), TO_AHEAD, 2.6, 20., 0.3);
    bench_add(b, "gun", "Bright", pipe);
    if (!gun_has(g, "scope") && !gun_has(g, "reddot")) {
        double top = RAIL + 6.6;
        Shape foot = bench_mill(b, QS(Q(fore - 30., top - 3., 1.), Q(fore - 8., top - 3., 1.), Q(fore - 10., top + 6., 2.), Q(fore - 26., top + 6., 2.)), NONE, P(-11.6, 11.6), 1.);
        bench_rubbed(b, "gun", "Steel", 0.4f, foot);
        Shape ears2 = gun_cut(m, bench_mill(b, QS(Q(fore - 25., top + 4., 0.), Q(fore - 11., top + 4., 0.), Q(fore - 14., top + 24., 3.), Q(fore - 21., top + 24., 3.)), NONE, P(-9., 9.), 1.), SHAPES(bench_turned(b, PS(P(0., fore - 40.), P(6.6, fore - 40.), P(6.6, fore), P(0., fore)), Q(0., 0., top + 17.5), TO_AHEAD), bench_block(b, Q(fore - 40., -4.2, top + 18.), Q(fore, 4.2, top + 40.), 0.)));
        bench_rubbed(b, "gun", "Steel", 0.5f, ears2);
        Shape post = bench_turned(b, PS(P(0., top + 5.), P(1.6, top + 5.), P(1.2, top + 17.4), P(0., top + 17.4)), Q(fore - 18., 0., 0.), TO_UP);
        bench_rubbed(b, "gun", "Bright", 0.4f, post);
        Shape foot2 = bench_mill(b, QS(Q(10., top - 3., 1.), Q(34., top - 3., 1.), Q(32., top + 6., 2.), Q(12., top + 6., 2.)), NONE, P(-11.6, 11.6), 1.);
        bench_rubbed(b, "gun", "Steel", 0.4f, foot2);
        Shape leaf = gun_cut(m, bench_drawn(b, QS(Q(-9., top + 3., 0.), Q(9., top + 3., 0.), Q(9., top + 20., 5.), Q(4., top + 25., 4.), Q(-4., top + 25., 4.), Q(-9., top + 20., 5.)), NONE, P(17., 23.), 1.), SHAPES(bench_turned(b, PS(P(0., 0.), P(2.2, 0.), P(2.2, 60.), P(0., 60.)), Q(0., 0., top + 17.5), TO_AHEAD)));
        bench_rubbed(b, "gun", "Steel", 0.5f, leaf);
        Shape nut = bench_turned(b, PS(P(0., 0.), P(5., 0.), P(5., 4.), P(4.4, 4.6), P(0., 4.6)), Q(20., -11.4, top + 2.), TO_RIGHT);
        bench_rubbed(b, "gun", "Steel", 0.6f, nut);
    }
    // ---- the magazine
    double length = (gun_has(g, "longmag") ? 215. : 141.);
    size_t n = (b->fine.seg > 1 ? 16 : 8);
    GunRings rings = MANY_OF(GunRings, n+1, i, path(4. + (length - 4.) * (double)i / (double)n));
    bench_magazine(b, "gun", rings, P(4.9, 52.), Q(8., 2.4, 2.), (wood ? "Steel" : "Polymer"), wood);
    if (!wood) { bench_moulded_ribs(b, rifle_path, length); }
    D3 back = bench_stock(b, g, 1., -1., 15., 238., 0.62);
    D3 hold = Q(24., 0., -66.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q((fore + 200.) / 2., 0., -22.));
    bench_point(b, "muzzle", "gun", Q(e, 0., 0.));
    bench_point(b, "eject", "gun", Q(130., -16., 2.));
    bench_bump(b, Q(0., -16., -32.), Q(190., 16., 25.), 0.);
    bench_bump(b, Q(190., -19., -22.), Q(fore, 19., 25.), 0.);
    bench_bump(b, Q(fore, -11., -12.), Q(e, 11., 16.), 0.);
    bench_bump(b, Q(112., -12., -150.), Q(172., 12., -32.), 14.);
    bench_bump(b, Q(2., -14., -122.), Q(44., 14., -30.), -21.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-245., -18., -96.), Q(0., 18., 20.), 0.); }
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(8., 180.), P(RAIL + 6.6, 0.)}}, .muzzle = {"gun", P(l, 0.), 8.4}, .under = {true, "gun", P(fore - 74., (wood ? -24. : -21.))}, .side = {true, "gun", Q(fore - 66., (wood ? 18. : 18.6), -2.)}, .sling = {true, {Q(fore - 14., 0., -22.), back}}};
    #undef help
    #undef y
    #undef path
}

/// Two barrels side by side that tip down to load, in a round steel body with a wooden stock. The breech is x = 0.
Mounts gun_shotgun(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 130. + 510. * g->length;
    double Y = 11.6;
    const char *wood = (like(g->grip, "polymer") ? "Polymer" : gun_hand(g));
    bench_joint(b, "barrel", "gun", Q(22., 0., -29.));
    // ---- the barrels: thick at the breech, a hollow for the shell, thinner to the mouth
    FOR(double, s, 1., -1.) {
        double y = s * Y;
        if ((like(g->barrel, "plain") || like(g->barrel, "heavy"))) {
            double k = (like(g->barrel, "heavy") ? 1.1 : 1.);
            double e = l * 0.4;
            Shape tube = bench_turned(b, PS(P(0., 62.), P(9.9, 62.), P(9.9, 0.4), P(10.9, 0.), P(12.4 * k, 0.), P(13.2 * k, 0.8), P(13. * k, 30.), P(11.9 * k, 110.), P(11.1 * k, e), P(10.8 * k, l - 1.), P(10.1 * k, l), P(9., l - 0.3), P(8.5, l - 1.2), P(8.5, l - 60.), P(0., l - 60.)), Q(0., y, 0.), TO_AHEAD);
            bench_rubbed(b, "barrel", "Barrel", 0.35f, tube);
            Shape dark = bench_turned(b, PS(P(0., l - 60.4), P(8.45, l - 60.4), P(8.45, l - 59.6), P(0., l - 59.6)), Q(0., y, 0.), TO_AHEAD);
            bench_add(b, "barrel", "Dark", dark);
        } else {
            bench_barrel(b, "barrel", (Barrel){.from = 61., .to = l, .r = 11.2, .bore = 8.5, .y = y, .z = 0.}, g->barrel);
            Shape tube = bench_turned(b, PS(P(0., 62.), P(9.9, 62.), P(9.9, 0.4), P(10.9, 0.), P(12.4, 0.), P(13.2, 0.8), P(13., 60.), P(11.4, 74.), P(0., 74.)), Q(0., y, 0.), TO_AHEAD);
            bench_rubbed(b, "barrel", "Barrel", 0.35f, tube);
        }
    }
    // Between them a rib above, matted, and one below.
    Shape rib = bench_drawn(b, QS(Q(-4.4, 5., 0.), Q(4.4, 5., 0.), Q(3.6, 13.4, 0.8), Q(-3.6, 13.4, 0.8)), NONE, P(1., l - 1.5), 0.5);
    size_t n = (b->fine.seg > 1 ? 60 : 24);
    Shapes cuts = MANY_OF(Shapes, n, i, ({ double x = 8. + (l - 40.) * (double)i / (double)n; bench_block(b, Q(x, -2.6, 13.05), Q(x + (l - 40.) / (double)n * 0.55, 2.6, 15.), 0.); }));
    bench_rubbed(b, "barrel", "Barrel", 0.2f, gun_cut(m, rib, cuts));
    Shape low = bench_drawn(b, gun_rect(m, -4., -11.6, 4., -6., 1.), NONE, P(200., l - 2.), 0.5);
    bench_add(b, "barrel", "Barrel", low);
    Shape bead = bench_turned(b, PS(P(0., 0.), P(1.1, 0.), P(1.1, 1.2), P(2.1, 2.), P(2.4, 3.2), P(1.9, 4.6), P(0., 5.4)), Q(l - 8., 0., 13.), TO_UP);
    bench_rubbed(b, "barrel", "Brass", 0.6f, bead);
    // The lump it turns on, and the shells.
    Shape lump = bench_mill(b, QS(Q(4., -8., 0.), Q(44., -8., 0.), Q(44., -26., 4.), Q(30., -33., 6.), Q(8., -30., 5.)), NONE, P(-7.6, 7.6), 1.);
    bench_add(b, "barrel", "Bright", lump);
    bench_joint(b, "shells", "barrel", Q(0., 0., 0.));
    FOR(double, s, 1., -1.) {
        Shape base = bench_turned(b, PS(P(0., 0.1), P(2.8, 0.1), P(3., -0.5), P(10.2, -0.5), P(10.7, 0.), P(10.7, 0.9), P(9.75, 1.1), P(9.75, 17.), P(0., 17.)), Q(0., s * Y, 0.), TO_AHEAD);
        bench_add(b, "shells", "Brass", base);
        Shape hull = bench_turned(b, PS(P(0., 16.), P(9.6, 16.), P(9.6, 57.), P(8.6, 59.), P(5., 59.), P(4.4, 57.8), P(0., 57.8)), Q(0., s * Y, 0.), TO_AHEAD);
        bench_add(b, "shells", "Shell", hull);
    }
    // The fore-end, cut to the barrels.
    double end = within((l * 0.40), 150., 250.);
    GunRings k = RINGS(gun_ring(P(37., -9.), 20., 25.6, 2.7, 90.), gun_ring(P(70., -9.), 20.6, 26., 2.5, 90.), gun_ring(P(end * 0.66, -7.), 19.4, 24.6, 2.4, 90.), gun_ring(P(end - 10., -5.), 15.6, 22., 2.4, 90.), gun_ring(P(end, -4.), 12.6, 19.6, 2.4, 90.));
    Shape fore = bench_loft(b, gun_through(m, k, 3), P(0., 3.));
    Shapes t = EACH_OF(Shapes, s, REALS(1., -1.), bench_turned(b, PS(P(0., 30.), P(13.1, 30.), P(12., 110.), P(11.3, end + 8.), P(0., end + 8.)), Q(0., s * Y, 0.), TO_AHEAD));
    PUSH(m, t, bench_block(b, Q(0., -60., -3.4), Q(end + 20., 60., 60.), 0.));
    bench_rubbed(b, "barrel", wood, 0.7f, gun_cut(m, fore, t));
    Shape iron = bench_loft(b, RINGS(gun_ring(P(28., -9.), 19.6, 25.2, 2.8, 90.), gun_ring(P(38., -9.), 20.3, 25.9, 2.8, 90.)), P(0., 0.));
    Shapes t2 = CHAINED(EACH_OF(Shapes, s, REALS(1., -1.), bench_turned(b, PS(P(0., 10.), P(12.9, 10.), P(12.9, 60.), P(0., 60.)), Q(0., s * Y, 0.), TO_AHEAD)), SHAPES(bench_block(b, Q(0., -60., -5.), Q(60., 60., 60.), 0.), bench_block(b, Q(0., -20., -26.), Q(36., 20., 0.), 0.)));
    bench_rubbed(b, "barrel", "Steel", 0.3f, gun_cut(m, iron, t2));
    Shape tip = bench_mill(b, QS(Q(end - 44., -24.5, 3.), Q(end - 20., -23.6, 3.), Q(end - 18., -19., 0.), Q(end - 46., -19., 0.)), NONE, P(-5., 5.), 1.);
    bench_rubbed(b, "barrel", "Steel", 0.5f, tip);
    // ---- the body
    // The bar the barrels turn on, ahead; behind it one round body drawn in to what the wood's wrist is.
    Shape bar = bench_mill(b, QS(Q(32., -13.4, 1.), Q(32., -28., 8.), Q(16., -37.5, 10.), Q(-20., -38., 4.), Q(-20., -13.4, 0.)), NONE, P(-24.6, 24.6), 3.4);
    Shape bar2 = gun_keep(m, bar, bench_drawn(b, QS(Q(-30., 20., 0.), Q(-25., -20., 10.), Q(-14., -39., 9.), Q(14., -39., 9.), Q(25., -20., 10.), Q(30., 20., 0.)), NONE, P(-70., 40.), 0.));
    size_t per = (b->fine.seg > 1 ? 6 : 3);
    GunRings line = RINGS(gun_ring(P(-1.2, -11.6), 26.6, 24.8, 3.6, 90.), gun_ring(P(-12., -11.6), 26.4, 24.6, 3.4, 90.), gun_ring(P(-28., -12.), 24.4, 21.8, 3., 91.), gun_ring(P(-46., -12.), 20.6, 17.6, 3., 92.), gun_ring(P(-64., -12.), 18., 15.9, 3.3, 91.));
    #define skin(o_) gun_through(m, EACH_OF(GunRings, r_1, line, ring_out(r_1, (o_))), per)
    Shape body = gun_join(m, bench_loft(b, skin(0.), P(0., 0.)), SHAPES(bar2));
    bench_rubbed(b, "gun", "Bright", 0.4f, gun_cut(m, body, SHAPES(bench_block(b, Q(-0.9, -7.9, -40.), Q(34., 7.9, 0.), 0.))));
    // A plate on each side that carries the lock, standing a little off the body, with a line cut inside its edge.
    D3s edge = QS(Q(-3., -1., 5.), Q(-3., -24., 7.), Q(-16., -30.5, 9.), Q(-38., -23., 14.), Q(-57., -13., 3.), Q(-40., -4.6, 12.), Q(-22., 4., 9.), Q(-10., 4.6, 5.));
    #define around(l_) bench_bow(b, EACH_OF(D3s, q_2, (l_), Q(q_2.c[0], q_2.c[1], most(q_2.c[2], 6.))))
    #define inner(k_) EACH_OF(D3s, q1_, edge, Q(-24. + (q1_.c[0] + 24.) * (1. - (k_)), -13. + (q1_.c[1] + 13.) * (1. - (k_) * 1.7), q1_.c[2] * (1. - (k_))))
    Shape big = bench_loft(b, skin(1.1), P(0., 0.));
    Shape groove = bench_loft(b, skin(0.65), P(0., 0.));
    FOR(double, s, 1., -1.) {
        D2 y = (s > 0. ? P(6., 40.) : P(-40., -6.));
        Shape plate = gun_keep(m, big, bench_mill(b, around(edge), NONE, y, 0.));
        Shape ring_ = gun_cut(m, bench_mill(b, around(inner(0.065)), HOLES(around(inner(0.10))), y, 0.), SHAPES(groove));
        bench_rubbed(b, "gun", "Bright", 0.5f, gun_cut(m, plate, SHAPES(ring_)));
        To to = (s > 0. ? TO_LEFT : TO_RIGHT);
        // The round each barrel's fire is held by, over the plate.
        Shape fence = bench_turned(b, PS(P(0., -13.), P(5., -12.), P(9., -8.6), P(11.4, -3.), P(11.8, 0.), P(0., 0.)), Q(-0.9, s * 12.4, 1.6), TO_AHEAD);
        bench_rubbed(b, "gun", "Bright", 0.4f, fence);
        Shape pin = bench_turned(b, PS(P(0., -1.), P(6., -1.), P(6., 5.), P(5.2, 5.6), P(2., 5.6), P(1.6, 5.1), P(0., 5.1)), Q(22., s * 20., -26.), to);
        bench_rubbed(b, "gun", "Bright", 0.3f, pin);
        const struct { double a, b, c, d, e; } row1[] = { { -11., 25.4, -20., 2.6, 30. }, { -14., 25.2, -4., 2.2, 80. }, { -41., 19.6, -13., 2.2, 130. } };
        for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, y2 = row1[i_].b, z = row1[i_].c, r = row1[i_].d, t3 = row1[i_].e; bench_screw(b, "gun", Q(x, s * y2, z), to, r, false, t3); }
    }
    bench_stamp(b, "gun", "Dark", "SG-40977", P(2., -20.5), -24.62, 2.8);
    bench_joint(b, "lever", "gun", Q(-14., 0., 15.));
    // It lies along the body, which falls away behind.
    Shape lever = bench_flat(b, QS(Q(-7., -6.5, 5.), Q(-7., 6.5, 5.), Q(-16., 5.6, 4.), Q(-44., 3.6, 5.), Q(-60., 6., 4.), Q(-62., -6., 4.), Q(-44., -3.6, 5.), Q(-16., -5.6, 4.)), NONE, P(14.4, 19.8), 1.4);
    Shape lever2 = gun_cut(m, lever, SHAPES(bench_mill(b, QS(Q(-70., 25., 0.), Q(-20., 25., 0.), Q(-20., 19.9, 6.), Q(-46., 16.4, 14.), Q(-70., 17.2, 0.)), NONE, P(-20., 20.), 0.)));
    bench_rubbed(b, "lever", "Steel", 0.8f, gun_swung(m, lever2, Q(-14., 0., 16.), 1, -9.6));
    bench_screw(b, "lever", Q(-14., 0., 19.4), TO_UP, 3.4, false, 90.);
    Shape tang = bench_flat(b, QS(Q(-60., -5., 0.), Q(-60., 5., 0.), Q(-116., 3.4, 3.), Q(-122., 0., 1.), Q(-116., -3.4, 3.)), NONE, P(-40., 40.), 0.);
    // ---- the stock, with the tang let into its wrist
    D3 back = bench_stock(b, g, -62., -11., 17.5, (like(g->stock, "classic") ? 330. : 240.), 1.);
    bool wrist = like(g->stock, "classic");
    if (wrist) {
        #undef skin
        #define skin(o_) gun_through(m, RINGS(gun_ring(P(-60., -12.), 17.5 + (o_), 15.5 + (o_), 3.4, 90.), gun_ring(P(-95., -15.), 15.4 + (o_), 14.6 + (o_), 2.8, 93.), gun_ring(P(-138., -25.), 15.05 + (o_), 14.6 + (o_), 2.4, 96.)), 4)
        Shape strip = gun_keep(m, bench_loft(b, skin(0.9), P(0., 0.)), tang);
        Shape strip2 = gun_cut(m, strip, SHAPES(bench_block(b, Q(-200., -30., -80.), Q(0., 30., -14.), 0.)));
        bench_rubbed(b, "gun", "Steel", 0.5f, strip2);
    }
    // Without a wrist to hold it has a grip under it.
    if (!wrist) { bench_handle(b, g, P(-50., -30.), 17., 98.); }
    double at = (wrist ? -80. : -52.);
    Shape slide = bench_block(b, Q(at - 6., -4., (wrist ? 0.6 : 5.)), Q(at + 6., 4., (wrist ? 6.4 : 13.)), 1.);
    bench_rubbed(b, "gun", "Bright", 0.8f, gun_cut(m, slide, MANY_OF(Shapes, 3, i, ({ double x = at - 4. + (double)i * 3.2; double z = (wrist ? 5.6 : 12.2); bench_block(b, Q(x, -6., z), Q(x + 1.4, 6., z + 3.), 0.); }))));
    D3s bow = (wrist ? QS(Q(12., -35., 2.), Q(9., -58., 14.), Q(-9., -68., 16.), Q(-40., -66., 16.), Q(-56., -50., 8.), Q(-68., -39.5, 14.), Q(-112., -37.4, 2.2), Q(-112., -32., 1.), Q(-56., -30., 1.)) : QS(Q(12., -35., 2.), Q(9., -58., 14.), Q(-9., -68., 16.), Q(-40., -66., 16.), Q(-56., -56., 4.), Q(-56., -30., 1.)));
    bench_guard(b, "gun", "Steel", bow, QS(Q(4., -40., 4.), Q(2.6, -55., 10.), Q(-11., -63., 13.), Q(-38., -61.4, 13.), Q(-52., -46., 6.), Q(-48., -40., 3.)), 5.);
    bench_trigger(b, "gun", P(-12., -38.), 20., "thin");
    Shape second = gun_swung(m, bench_mill(b, QS(Q(-39., -36., 1.), Q(-33., -36., 1.), Q(-34.4, -47., 8.), Q(-31.4, -56., 1.), Q(-34., -57.4, 1.), Q(-38.4, -48., 8.)), NONE, P(-2.4, 2.4), 0.7), Q(-36., 0., -38.), 1, 0.);
    bench_rubbed(b, "gun", "Bright", 0.8f, second);
    D3 hold = (wrist ? Q(-104., 0., -22.) : Q(-64., 0., -74.));
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "barrel", Q(end * 0.62, 0., -26.));
    bench_point(b, "muzzle", "barrel", Q(l, 0., 0.));
    bench_point(b, "eject", "barrel", Q(0., 0., 0.));
    bench_bump(b, Q(-64., -25., -38.), Q(36., 25., 16.), 0.);
    bench_bump(b, Q(30., -25., -28.), Q(end, 25., 14.), 0.);
    bench_bump(b, Q(end, -24., -12.), Q(l, 24., 14.), 0.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-392., -20., -92.), Q(-64., 20., 4.), -5.); }
    return (Mounts){.hold = hold, .sight = {true, "barrel", {P(24., 110.), P(13.2, 0.)}}, .muzzle = {"barrel", P(l, 0.), 11.}, .under = {0}, .side = {0}, .sling = {true, {Q(end + 60., 0., -11.), back}}};
    #undef skin
    #undef around
    #undef inner
}

/// Short, of pressed steel over a moulded grip, a straight magazine ahead of the hand. The receiver's back is x = 0.
Mounts gun_smg(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double fore = 196. + 92. * g->length;
    double l = fore + 20.;
    D3s sec = QS(Q(-14.4, -14., 1.), Q(14.4, -14., 1.), Q(16., -8., 2.), Q(16., 7., 9.), Q(8.6, 17., 5.), Q(-8.6, 17., 5.), Q(-16., 7., 9.), Q(-16., -8., 2.));
    Shape up = bench_drawn(b, sec, NONE, P(0., 196.), 1.);
    Shapes t = SHAPES(bench_mill(b, gun_rect(m, 92., -3., 130., 9., 3.), NONE, P(-30., -4.), 0.), bench_mill(b, gun_rect(m, 110., 3.4, 184., 8., 2.2), NONE, P(11., 30.), 0.));
    FOR(double, s, 1., -1.) {
        // Long hollows pressed into its sides.
        #define y(d_) (s > 0. ? P(16. - (d_), 30.) : P(-30., -16. + (d_)))
        PUSH(m, t, bench_mill(b, gun_rect(m, 14., -7., 84., -2.6, 2.1), NONE, y(1.), 0.));
        PUSH(m, t, bench_mill(b, gun_rect(m, 14., 0.6, 84., 5., 2.1), NONE, y(1.2), 0.));
        PUSH(m, t, bench_mill(b, gun_rect(m, 138., -7., 188., -2.6, 2.1), NONE, y(1.), 0.));
    }
    bench_rubbed(b, "gun", "Steel", 0.4f, gun_cut(m, up, t));
    bench_rail(b, "gun", "Steel", P(6., 190.), P(0., 16.), TO_UP);
    // Its end is a cap that a catch holds; round the port a lip, and what throws the cases out behind it.
    Shape cap = bench_drawn(b, QS(Q(-15.4, -14.4, 2.), Q(15.4, -14.4, 2.), Q(17.2, -8., 3.), Q(17.2, 7., 9.), Q(9., 18.2, 5.), Q(-9., 18.2, 5.), Q(-17.2, 7., 9.), Q(-17.2, -8., 3.)), NONE, P(-1.5, 8.), 1.4);
    bench_rubbed(b, "gun", "Steel", 0.5f, cap);
    Shape lip = bench_mill(b, gun_rect(m, 88., -6.4, 134., 11.6, 5.), HOLES(gun_rect(m, 91.6, -3.4, 130.4, 9.2, 3.)), P(-17.4, -12.), 0.8);
    bench_rubbed(b, "gun", "Steel", 0.6f, gun_cut(m, lip, SHAPES(bench_block(b, Q(80., -14., -20.), Q(140., 0., 20.), 0.))));
    bench_joint(b, "bolt", "gun", Q(110., 0., 0.));
    Shape bolt = gun_cut(m, bench_turned(b, PS(P(0., 88.), P(12.2, 88.), P(12.8, 89.), P(12.8, 134.), P(0., 134.)), Q(0., 0., 1.6), TO_AHEAD), SHAPES(bench_turned(b, PS(P(0., 110.), P(3.4, 110.), P(3.4, 126.), P(0., 126.)), Q(0., -13., 2.4), TO_AHEAD)));
    bench_rubbed(b, "bolt", "Bright", 0.6f, bolt);
    Shape knob = bench_turned(b, PS(P(0., 0.), P(3.2, 0.), P(3.2, 13.), P(6., 14.), P(7.4, 17.), P(6.4, 22.), P(6.4, 24.), P(7.6, 29.), P(6., 33.), P(0., 33.6)), Q(176., 6., 5.7), TO_LEFT);
    bench_rubbed(b, "bolt", "Steel", 0.8f, knob);
    // ---- the lower part, moulded in one with its bow
    Shape low = bench_mill(b, QS(Q(1., -12.4, 1.), Q(193., -12.4, 1.), Q(193., -27., 5.), Q(176., -33., 5.), Q(172., -66., 3.), Q(124., -68., 3.), Q(122., -38., 8.), Q(112., -30., 6.), Q(26., -30., 8.), Q(1., -24., 6.)), NONE, P(-14.6, 14.6), 2.4);
    #define path(d_) ({ double f_2 = (d_) / 1500.; double s_2 = sin(f_2), c_2 = cos(f_2); gun_ring(P(148. + 1500. * (1. - c_2), -26. - 1500. * s_2), 17.4, 9.4, 5., ddeg(f_2)); })
    Shapes t2 = SHAPES(bench_loft(b, RINGS(ring_out(path(20.), 0.7), ring_out(path(60.), 0.7)), P(0., 0.)));
    FOR(double, s, 1., -1.) {
        #undef y
        #define y(d_) (s > 0. ? P(14.6 - (d_), 30.) : P(-30., -14.6 + (d_)))
        for (size_t i = 0; i < 5; i++) { PUSH(m, t2, bench_mill(b, gun_rect(m, 131., -37. - (double)i * 6., 165., -34. - (double)i * 6., 1.4), NONE, y(0.9), 0.)); }
        PUSH(m, t2, bench_mill(b, QS(Q(32., -16.4, 2.), Q(108., -16.4, 2.), Q(104., -26., 4.), Q(36., -26., 4.)), NONE, y(0.7), 0.));
    }
    bench_rubbed(b, "gun", "Polymer", 0.5f, gun_cut(m, low, t2));
    bench_guard(b, "gun", "Polymer", QS(Q(126., -28., 0.), Q(126., -60., 6.), Q(118., -68., 9.), Q(72., -68., 12.), Q(54., -52., 6.), Q(52., -28., 0.)), QS(Q(119., -35., 5.), Q(119., -56., 8.), Q(113., -61.6, 8.), Q(75., -61.6, 11.), Q(62., -48., 8.), Q(62., -35., 5.)), 7.);
    bench_trigger(b, "gun", P(88., -30.), 23., "hooked");
    bench_handle(b, g, P(40., -26.), 14., 96.);
    Shape sel = bench_mill(b, QS(Q(46., -16.6, 3.), Q(66., -18., 2.2), Q(66., -23.4, 2.2), Q(48., -25., 3.4)), NONE, P(14., 18.4), 0.9);
    bench_rubbed(b, "gun", "Steel", 0.8f, sel);
    bench_stamp(b, "gun", "Mark", "S", P(71., -28.4), 14.6, 2.6);
    bench_stamp(b, "gun", "Mark", "F", P(46.6, -29.6), 14.6, 2.6);
    bench_stamp(b, "gun", "Mark", "M9-50342", P(42., -22.6), -13.9, 3.);
    bench_bosses(b, "gun", "Polymer", 14.4, 1.3, QS(Q(12., -19., 5.4), Q(184., -20., 5.4)));
    Shape catch = bench_mill(b, QS(Q(113., -48., 2.), Q(122., -44., 2.), Q(123., -58., 2.), Q(116., -60., 2.)), NONE, P(-6., 6.), 1.2);
    bench_rubbed(b, "gun", "Steel", 0.8f, catch);
    bench_pins(b, "gun", 15.7, QS(Q(12., -19., 2.8), Q(184., -20., 2.8)));
    bench_pins(b, "gun", 14., QS(Q(80., -21., 1.9)));
    // ---- a jacket with holes round the barrel, a stop for the hand under it
    bench_barrel(b, "gun", (Barrel){.from = 190., .to = l, .r = 7.2, .bore = 4.6, .y = 0., .z = 0.}, (like(g->barrel, "heavy") ? "heavy" : g->barrel));
    Shape jacket = bench_turned(b, PS(P(11., 195.), P(14.6, 195.), P(14.6, fore - 1.4), P(13.4, fore), P(9.6, fore), P(9.6, fore - 5.), P(11., fore - 5.), P(11., 195.)), Q(0., 0., 0.), TO_AHEAD);
    size_t n = place(most(floor(((fore - 212.) / 16.)), 1.));
    Shapes t3 = (Shapes){0};
    for (size_t i = 0; i < n; i++) { double x = 210. + (fore - 222.) * ((double)i + 0.5) / (double)n; for (size_t a = 0; a < 4; a++) { PUSH(m, t3, gun_swung(m, bench_turned_by(b, PS(P(0., 0.), P(4.6, 0.), P(4.6, 30.), P(0., 30.)), Q(x + (a % 2 == 1 ? 5. : 0.), 0., 0.), TO_UP, 12), Q(0., 0., 0.), 0, (double)a * 45. - 67.5)); } }
    bench_rubbed(b, "gun", "Steel", 0.5f, gun_cut(m, jacket, t3));
    Shape nut = bench_turned(b, PS(P(11.2, 194.), P(18., 194.), P(18.4, 195.), P(18.4, 203.), P(17.4, 204.), P(11.2, 204.), P(11.2, 194.)), Q(0., 0., 0.), TO_AHEAD);
    Shape nut2 = gun_cut(m, nut, MANY_OF(Shapes, 12, i, gun_swung(m, bench_block(b, Q(197., -1.6, 17.), Q(201.5, 1.6, 22.), 0.), Q(0., 0., 0.), 0, 30. * (double)i)));
    bench_add(b, "gun", "Steel", nut2);
    Shape stop = bench_mill(b, QS(Q(190., -13., 0.), Q(fore - 5., -11.6, 2.), Q(fore - 5., -20., 4.), Q(fore - 16., -42., 7.), Q(fore - 30., -42., 6.), Q(fore - 44., -24., 12.), Q(190., -25., 4.)), NONE, P(-10., 10.), 2.2);
    Shape stop2 = gun_cut(m, stop, SHAPES(bench_turned(b, PS(P(0., 180.), P(14.5, 180.), P(14.5, l), P(0., l)), Q(0., 0., 0.), TO_AHEAD)));
    bench_rubbed(b, "gun", "Polymer", 0.7f, stop2);
    if (!gun_has(g, "scope") && !gun_has(g, "reddot")) { bench_sights(b, "gun", Q(12., 23., 11.), Q(174., 23., 11.), 19., true); }
    // ---- the magazine
    double length = (gun_has(g, "longmag") ? 250. : 172.);
    GunRings rings = EACH_OF(GunRings, d, REALS(4., 40., length * 0.5, length * 0.8, length), path(d));
    bench_magazine(b, "gun", rings, P(4.6, 29.), Q(7., 1.8, 1.8), "Steel", true);
    D3 back = bench_stock(b, g, 1., -1., 14.5, 224., 0.6);
    D3 hold = Q(30., 0., -64.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(fore - 50., 0., -26.));
    bench_point(b, "muzzle", "gun", Q(l, 0., 0.));
    bench_point(b, "eject", "gun", Q(111., -17., 3.));
    bench_bump(b, Q(0., -17., -32.), Q(196., 17., 24.), 0.);
    bench_bump(b, Q(196., -18., -40.), Q(l, 18., 18.), 0.);
    bench_bump(b, Q(128., -11., -206.), Q(168., 11., -32.), 3.);
    bench_bump(b, Q(12., -14., -122.), Q(52., 14., -30.), -14.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-226., -17., -100.), Q(0., 17., 16.), 0.); }
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(8., 176.), P(23.6, 0.)}}, .muzzle = {"gun", P(l, 0.), 7.2}, .under = {0}, .side = {true, "gun", Q(fore - 46., 14., 0.)}, .sling = {true, {Q(190., 16., -6.), back}}};
    #undef y
    #undef path
}

/// A long barrel on a tube with a bolt one turns and draws, in a long stock on two legs. The receiver's back is x = 0.
Mounts gun_sniper(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 228. + 470. * g->length;
    bool wood = (like(g->grip, "wood") || like(g->grip, "ivory"));
    const char *mat = (wood ? gun_hand(g) : "Polymer");
    Shape tube = bench_turned(b, PS(P(0., 0.), P(16., 0.), P(17.4, 1.4), P(17.4, 60.), P(17.4, 200.), P(18.6, 202.), P(18.6, 226.), P(17., 228.), P(0., 228.)), Q(0., 0., 0.), TO_AHEAD);
    Shape port = bench_mill(b, gun_rect(m, 94., -4., 174., 30., 4.), NONE, P(-30., 4.), 0.);
    Shape way = bench_mill(b, gun_rect(m, 52., -14., 74., 30., 3.), NONE, P(-30., 0.), 0.);
    Shape top = bench_block(b, Q(-5., -30., 14.8), Q(240., 30., 40.), 0.);
    Shape track = bench_block(b, Q(70., -30., -5.), Q(98., -11., 6.), 0.);
    bench_rubbed(b, "gun", "Alloy", 0.35f, gun_cut(m, tube, SHAPES(port, way, top, track)));
    bench_rail(b, "gun", "Alloy", P(4., 92.), P(0., 14.), TO_UP);
    bench_rail(b, "gun", "Alloy", P(176., 226.), P(0., 14.), TO_UP);
    // ---- the bolt
    bench_joint(b, "bolt", "gun", Q(40., 0., 0.));
    Shape bolt = bench_turned(b, PS(P(0., -40.), P(7., -40.), P(11., -36.), P(13.6, -28.), P(13.6, -8.), P(11.6, -4.), P(11.6, 176.), P(0., 176.)), Q(0., 0., 0.), TO_AHEAD);
    Shapes spiral = MANY_OF(Shapes, 5, i, gun_swung(m, bench_turned_by(b, PS(P(0., 84.), P(2.6, 86.), P(2.6, 164.), P(0., 166.)), Q(0., 0., 12.6), TO_AHEAD, 8), Q(0., 0., 0.), 0, 72. * (double)i + 10.));
    bench_rubbed(b, "bolt", "Bright", 0.7f, gun_cut(m, bolt, spiral));
    Shape arm = bench_wire(b, EACH_OF(D3s, p, loft_curve(m, KEPT(V3s, v3(62.f, -9.f, -2.f), v3(62.f, -18.f, -5.f), v3(60.f, -27.f, -13.f), v3(57.f, -36.f, -23.f)), (b->fine.seg > 1 ? 6 : 3)), wide(p)), 4.2, false);
    bench_rubbed(b, "bolt", "Bright", 0.7f, arm);
    double r = 8.6;
    Shape knob = bench_turned(b, PS(P(0., -r * 1.1), P(r * 0.45, -r), P(r * 0.82, -r * 0.62), P(r, 0.), P(r * 0.9, r * 0.5), P(r * 0.6, r * 0.9), P(r * 0.5, r * 1.4), P(0., r * 1.4)), Q(0., 0., 0.), TO_LEFT);
    bench_rubbed(b, "bolt", "Barrel", 0.9f, gun_shift(m, gun_swung(m, knob, Q(0., 0., 0.), 0, 40.), Q(56., -40.4, -27.6)));
    // ---- the barrel
    bench_barrel(b, "gun", (Barrel){.from = 224., .to = l, .r = 11.6, .bore = 4.4, .y = 0., .z = 0.}, g->barrel);
    double e = (gun_has(g, "silencer") ? l : bench_muzzle(b, "gun", l - 5., 0., 15., 4.4, true));
    // ---- what it lies in
    double fore = 440.;
    Shape body = (wood ? ({
            GunRings k = RINGS(gun_ring(P(-8., -24.), 21., 20., 2.8, 90.), gun_ring(P(60., -26.), 21., 22.6, 2.8, 90.), gun_ring(P(180., -28.), 20.6, 24., 2.8, 90.), gun_ring(P(300., -24.), 19., 23.4, 2.6, 90.), gun_ring(P(fore - 10., -18.), 16., 20.4, 2.5, 90.), gun_ring(P(fore, -17.), 14., 18., 2.4, 90.));
            bench_loft(b, gun_through(m, k, 3), P(0., 4.)); }) : ({
            Shape side = bench_mill(b, QS(Q(-8., -6., 3.), Q(fore, -6., 4.), Q(fore, -26., 6.), Q(fore - 22., -38., 6.), Q(240., -44., 10.), Q(170., -52., 5.), Q(88., -52., 5.), Q(76., -44., 6.), Q(20., -44., 8.), Q(-8., -36., 5.)), NONE, P(-23., 23.), 4.);
            Shapes t = (Shapes){0};
            FOR(double, s, 1., -1.) {
            #define y(d_) (s > 0. ? P(23. - (d_), 40.) : P(-40., -23. + (d_)))
            for (size_t i = 0; i < 4; i++) { double x = 252. + (double)i * 42.; PUSH(m, t, bench_mill(b, gun_rect(m, x, -26., x + 30., -15., 5.4), NONE, y(6.), 0.)); }
            PUSH(m, t, bench_mill(b, QS(Q(-20., -30., 0.), Q(90., -34., 6.), Q(180., -36., 6.), Q(240., -32., 0.), Q(230., -70., 0.), Q(-20., -70., 0.)), NONE, y(3.4), 0.));
        }
            gun_cut(m, side, t); }));
    Shape bed = bench_turned(b, PS(P(0., -30.), P(17.8, -30.), P(17.8, 228.), P(15.6, 236.), P(15.6, fore + 10.), P(0., fore + 10.)), Q(0., 0., 0.), TO_AHEAD);
    Shape above = bench_block(b, Q(-30., -40., -3.2), Q(fore + 10., 40., 40.), 0.);
    Shape way2 = bench_mill(b, QS(Q(44., 0., 0.), Q(48., -22., 5.), Q(72., -22., 5.), Q(76., 0., 0.)), NONE, P(-40., -14.), 0.);
    #define path(d_) gun_ring(P(129. + (d_) * 0.03, -24. - (d_)), 36., 12.6, 5., 1.7)
    Shape well = bench_loft(b, RINGS(ring_out(path(20.), 0.8), ring_out(path(60.), 0.8)), P(0., 0.));
    bench_rubbed(b, "gun", mat, 0.5f, gun_cut(m, body, SHAPES(bed, above, way2, well)));
    bench_handle(b, g, P(8., -36.), 13., 98.);
    bench_guard(b, "gun", mat, QS(Q(92., -44., 0.), Q(90., -68., 8.), Q(80., -76., 9.), Q(38., -76., 10.), Q(22., -62., 6.), Q(20., -44., 0.)), QS(Q(84., -49., 5.), Q(83., -65., 8.), Q(76., -70.4, 8.), Q(41., -70.4, 9.), Q(30., -58., 7.), Q(30., -49., 5.)), 6.4);
    bench_trigger(b, "gun", P(58., -44.), 22., "flat");
    bench_pins(b, "gun", 19.8, QS(Q(190., -40., 2.6), Q(34., -39., 2.6)));
    // On the left what lets the bolt out, and screws that draw the bed to the barrel.
    Shape let_out = bench_mill(b, QS(Q(18., -7., 3.), Q(46., -7., 3.), Q(46., -13., 2.), Q(32., -14.6, 3.), Q(18., -12.6, 2.)), NONE, P(21., 25.6), 1.);
    bench_rubbed(b, "gun", "Steel", 0.6f, gun_cut(m, let_out, MANY_OF(Shapes, 4, i, bench_block(b, Q(21. + (double)i * 2.6, 24.9, -20.), Q(22.2 + (double)i * 2.6, 30., 0.), 0.))));
    if (!wood) { FOR(double, s, 1., -1.) { FOR(double, x, 108., 206.) { bench_screw(b, "gun", Q(x, s * 22.8, -14.), (s > 0. ? TO_LEFT : TO_RIGHT), 3.2, true, 0.); } } }
    bench_stamp(b, "gun", "Mark", "L-770164", P(176., -25.), (wood ? 60. : 23.), 3.2);
    Shape catch = bench_mill(b, QS(Q(80., -50., 2.), Q(92., -50., 2.), Q(91., -60., 3.), Q(84., -60., 3.)), NONE, P(-7., 7.), 1.2);
    bench_rubbed(b, "gun", "Steel", 0.8f, catch);
    double length = (gun_has(g, "longmag") ? 112. : 62.);
    bench_magazine(b, "gun", RINGS(path(4.), path(30.), path(length - 14.), path(length)), P(6.2, 66.), Q(6., 1.6, 1.8), "Steel", true);
    D3 back = bench_stock(b, g, -6., -34., 15.5, 262., 0.5);
    if (gun_has(g, "bipod")) { bench_bipod(b, Q(fore - 34., 0., -37.)); }
    D3 hold = Q(0., 0., -76.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(300., 0., -42.));
    bench_point(b, "muzzle", "gun", Q(e, 0., 0.));
    bench_point(b, "eject", "gun", Q(134., -18., 8.));
    bench_bump(b, Q(-8., -24., -52.), Q(fore, 24., 22.), 0.);
    bench_bump(b, Q(fore, -16., -16.), Q(e, 16., 16.), 0.);
    bench_bump(b, Q(-20., -14., -134.), Q(24., 14., -44.), -13.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-270., -18., -124.), Q(-8., 18., -4.), 0.); }
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(10., 220.), P(21.6, 0.)}}, .muzzle = {"gun", P(l, 0.), 11.6}, .under = {true, "gun", P(330., (wood ? -42. : -40.))}, .side = {true, "gun", Q(fore - 74., 21., -20.)}, .sling = {true, {Q(fore - 60., 0., -39.), back}}};
    #undef y
    #undef path
}

/// One that never was: a smooth shell round a lit core, coils ahead, a cell for a magazine. Its back is x = 0.
Mounts gun_scifi(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double fore = 262.;
    double l = fore + 150. * g->length;
    #define line(o_) QS(Q(-60., 22. + (o_), 10.), Q(40., 27. + (o_), 20.), Q(190., 27. + (o_), 24.), Q(fore - 6. + (o_), 15., 8.), Q(fore + (o_), -6., 6.), Q(fore - 26., -20. - (o_), 10.), Q(168., -24. - (o_), 10.), Q(150., -46. - (o_), 8.), Q(88., -46. - (o_), 8.), Q(74., -30. - (o_), 10.), Q(0., -30. - (o_), 14.), Q(-60., -18. - (o_), 8.))
    Shape shell = bench_mill(b, line(0.), NONE, P(-20., 20.), 5.6);
    Shapes t = SHAPES(bench_mill(b, QS(Q(86., 40., 0.), Q(92., 17., 5.), Q(176., 17., 5.), Q(184., 40., 0.)), NONE, P(-13., 13.), 0.), bench_flat(b, QS(Q(-80., 16.6, 0.), Q(fore + 20., 16.6, 0.), Q(fore + 20., 40., 0.), Q(-80., 40., 0.)), NONE, P(-60., -13.), 0.), bench_flat(b, QS(Q(-80., -40., 0.), Q(fore + 20., -40., 0.), Q(fore + 20., -16.6, 0.), Q(-80., -16.6, 0.)), NONE, P(-60., -13.), 0.), bench_turned(b, PS(P(0., fore - 30.), P(14.6, fore - 30.), P(14.6, fore + 10.), P(0., fore + 10.)), Q(0., 0., 0.), TO_AHEAD));
    // The bed the core lies open in, above; room for the lid.
    // A step all along its foot.
    FOR(double, s, 1., -1.) {
        #define y(d_) (s > 0. ? P(20. - (d_), 40.) : P(-40., -20. + (d_)))
        // Seams between its panels, and a long hollow a strip of light lies in.
        PUSH(m, t, bench_mill(b, QS(Q(56.6, 40., 0.), Q(60.2, 40., 0.), Q(48.4, 4., 0.), Q(56.2, -12., 0.), Q(56.2, -60., 0.), Q(52.8, -60., 0.), Q(52.8, -12., 0.), Q(44.8, 4., 0.)), NONE, y(4.2), 0.));
        PUSH(m, t, bench_mill(b, QS(Q(204.4, 40., 0.), Q(208., 40., 0.), Q(218.6, 4., 0.), Q(210.6, -12., 0.), Q(210.6, -60., 0.), Q(207.2, -60., 0.), Q(207.2, -12., 0.), Q(215., 4., 0.)), NONE, y(4.2), 0.));
        // Bars to hold low on its body, and a hatch over the cell.
        for (size_t i = 0; i < 4; i++) { double x = 66. + (double)i * 5.6; PUSH(m, t, bench_mill(b, QS(Q(x, -15., 0.), Q(x + 2.8, -15., 0.), Q(x + 2.8, -26., 0.), Q(x, -26., 0.)), NONE, y(5.2), 0.)); }
        PUSH(m, t, bench_mill(b, gun_rect(m, 94., -42., 146., -16.4, 3.), HOLES(gun_rect(m, 95.4, -40.6, 144.6, -17.8, 2.)), y(4.6), 0.));
        PUSH(m, t, bench_mill(b, gun_rect(m, 160., -20.4, 196., -16.4, 1.6), NONE, y(4.8), 0.));
        PUSH(m, t, bench_mill(b, QS(Q(66., 6., 2.), Q(196., 6., 2.), Q(200., 1.6, 2.), Q(196., -2.8, 2.), Q(66., -2.8, 2.), Q(62., 1.6, 2.)), NONE, y(2.4), 0.));
        for (size_t i = 0; i < 5; i++) { double x = -44. + (double)i * 15.; PUSH(m, t, bench_mill(b, gun_snub(m, QS(Q(x, 9., 0.), Q(x + 8., 9., 0.), Q(x + 3., -7., 0.), Q(x - 5., -7., 0.)), 1.1), NONE, y(5.), 0.)); }
    }
    // Dark metal inside, which shows where one plate of the shell ends and the next begins.
    Shape core = gun_cut(m, bench_mill(b, line(-2.6), NONE, P(-16.4, 16.4), 1.), SHAPES(AT(t, 0), AT(t, 3), bench_block(b, Q(-70., 11., -60.), Q(36., 30., 60.), 0.), bench_block(b, Q(-70., -30., -60.), Q(36., -11., 60.), 0.)));
    bench_rubbed(b, "gun", "Alloy", 0.2f, core);
    bench_rubbed(b, "gun", "Polymer", 0.35f, gun_cut(m, shell, t));
    FOR(double, s, 1., -1.) {
        #undef y
        #define y(a_, z_) (s > 0. ? P((a_), (z_)) : P(-(z_), -(a_)))
        // A second skin over its shoulder, and one behind.
        Shape brow = bench_mill(b, QS(Q(221., 17., 3.), Q(243., 10.5, 4.), Q(247., 0., 4.), Q(237., -9., 4.), Q(217., -9., 3.), Q(224., 4., 3.)), NONE, y(19., 22.), 1.3);
        bench_rubbed(b, "gun", "Polymer", 0.5f, brow);
        Shape cheek = bench_mill(b, QS(Q(62., 22., 3.), Q(198., 22., 3.), Q(207., 12., 3.), Q(202., 10., 1.5), Q(58., 10., 1.5), Q(55., 14., 2.)), NONE, y(19., 21.4), 1.1);
        bench_rubbed(b, "gun", "Polymer", 0.4f, gun_cut(m, cheek, SHAPES(bench_mill(b, gun_rect(m, 150., 14.6, 192., 17.6, 1.4), NONE, y(20.6, 30.), 0.))));
        Shape knob = bench_turned(b, PS(P(0., -1.), P(6.4, -1.), P(6.4, 1.6), P(5.6, 2.4), P(0., 2.4)), Q(18., s * 16.4, -21.), (s > 0. ? TO_LEFT : TO_RIGHT));
        bench_rubbed(b, "gun", "Alloy", 0.7f, gun_cut(m, knob, SHAPES(bench_block(b, Q(10., s * 18.2, -22.), Q(26., s * 30., -20.), 0.))));
        bench_stamp(b, "gun", "Dark", "07", (s > 0. ? P(139., -37.) : P(100., -37.)), s * 16.6, 9.);
        bench_stamp(b, "gun", "Dark", "CELL", (s > 0. ? P(122., -28.) : P(119., -28.)), s * 16.6, 3.);
        bench_stamp(b, "gun", "Dark", "X-2090", (s > 0. ? P(78., 14.4) : P(66., 14.4)), s * 21.4, 3.);
    }
    FOR(double, s, 1., -1.) {
        Shape strip = bench_mill(b, QS(Q(70., 3.4, 1.2), Q(193., 3.4, 1.2), Q(195., 1.6, 1.), Q(193., -0.2, 1.2), Q(70., -0.2, 1.2), Q(68., 1.6, 1.)), NONE, (s > 0. ? P(17., 18.4) : P(-18.4, -17.)), 0.3);
        bench_add(b, "gun", "Glow", strip);
        const struct { double a, b, c; } row1[] = { { 232., 2., 21.9 }, { -49., 12.5, 19.9 }, { 32., -8., 19.9 } };
        for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, z = row1[i_].b, y = row1[i_].c; bench_screw(b, "gun", Q(x, s * y, z), (s > 0. ? TO_LEFT : TO_RIGHT), 2.8, true, 0.); }
        Shape vent = bench_block(b, Q(-54., s * 12., -8.), Q(28., s * 15.2, 10.), 0.);
        bench_add(b, "gun", "Dark", vent);
    }
    // ---- the lower frame, of metal: a keel, the well, the bow
    Shape keel = bench_mill(b, QS(Q(-58., -16., 2.), Q(fore - 30., -15., 2.), Q(fore - 34., -26., 6.), Q(176., -31., 8.), Q(158., -53., 6.), Q(82., -53., 6.), Q(68., -37., 8.), Q(6., -37., 8.), Q(-58., -25., 5.)), NONE, P(-15.6, 15.6), 2.4);
    #define path(d_) gun_ring(P(120. - (d_) * 0.12, -30. - (d_)), 25., 11., 6., -6.8)
    bench_rubbed(b, "gun", "Alloy", 0.4f, gun_cut(m, keel, SHAPES(bench_loft(b, RINGS(ring_out(path(10.), 0.7), ring_out(path(50.), 0.7)), P(0., 0.)))));
    bench_guard(b, "gun", "Alloy", QS(Q(92., -34., 0.), Q(88., -64., 8.), Q(78., -74., 10.), Q(30., -74., 12.), Q(10., -60., 5.), Q(10., -34., 0.)), QS(Q(81., -42., 5.), Q(79., -61., 8.), Q(73., -67.4, 8.), Q(35., -67.4, 10.), Q(22., -54., 8.), Q(22., -42., 5.)), 6.6);
    bench_trigger(b, "gun", P(54., -38.), 23., "flat");
    bench_handle(b, g, P(-2., -33.), 15., 98.);
    // ---- the core in its bed, a rod of light in a cage that slides
    Shape core2 = bench_rod(b, Q(84., 0., 19.), TO_AHEAD, 5.2, 100., 1.2);
    bench_add(b, "gun", "Glow", core2);
    bench_joint(b, "bolt", "gun", Q(134., 0., 19.));
    for (size_t i = 0; i < 4; i++) { double x = 100. + (double)i * 19.; Shape r = bench_turned(b, PS(P(6., x), P(10.8, x), P(10.8, x + 7.), P(6., x + 7.), P(6., x)), Q(0., 0., 19.), TO_AHEAD); bench_rubbed(b, "bolt", "Bright", 0.4f, r); }
    FOR(double, a, 0., 120., 240.) { Shape bar = gun_swung(m, bench_rod(b, Q(98., 0., 28.4), TO_AHEAD, 1.7, 68., 0.4), Q(0., 0., 19.), 0, a); bench_rubbed(b, "bolt", "Bright", 0.4f, bar); }
    // The lid over it stands open a little; it is thrown up to cool.
    bench_joint(b, "vent", "gun", Q(88., 0., 26.));
    Shape lid = bench_mill(b, QS(Q(88., 24., 2.), Q(184., 24., 2.), Q(180., 31.4, 5.), Q(96., 31.4, 5.)), NONE, P(-12.4, 12.4), 1.8);
    Shapes slots = MANY_OF(Shapes, 6, i, bench_mill(b, gun_rect(m, 104. + (double)i * 12., 10., 111. + (double)i * 12., 60., 0.), NONE, P(-8., 8.), 0.));
    bench_rubbed(b, "vent", "Alloy", 0.4f, gun_cut(m, lid, slots));
    // ---- coils round the barrel, ever smaller, between three rails
    const char *look = (like(g->barrel, "plain") ? "octagon" : g->barrel);
    bench_barrel(b, "gun", (Barrel){.from = fore - 40., .to = l + 6., .r = 8.4, .bore = 4.6, .y = 0., .z = 0.}, look);
    size_t n = place(most(floor(((l - fore - 34.) / 17.)), 2.));
    for (size_t i = 0; i < n; i++) {
        double x = fore + 6. + (double)i * (l - fore - 34.) / (double)n;
        double r = 17. - 3.6 * (double)i / (double)n;
        Shape coil = bench_turned(b, PS(P(8.4, x), P(r - 1., x), P(r, x + 1.4), P(r, x + 6.6), P(r - 1., x + 8.), P(8.4, x + 8.), P(8.4, x)), Q(0., 0., 0.), TO_AHEAD);
        bench_rubbed(b, "gun", "Bright", 0.3f, coil);
        Shape lit = bench_turned(b, PS(P(8.55, x + 8.), P(r - 3.4, x + 8.), P(r - 3.4, x + 11.4), P(8.55, x + 11.4), P(8.55, x + 8.)), Q(0., 0., 0.), TO_AHEAD);
        bench_add(b, "gun", "Glow", lit);
    }
    FOR(double, a, 0., 125., 235.) {
        Shape rail = bench_mill(b, QS(Q(fore - 20., 14.4, 0.), Q(fore + 4., 16., 4.), Q(l - 24., 13.4, 4.), Q(l - 6., 13.4, 2.), Q(l - 6., 20., 2.), Q(l - 26., 20.4, 4.), Q(fore + 8., 23., 6.), Q(fore - 20., 20., 0.)), NONE, P(-4.2, 4.2), 1.2);
        bench_rubbed(b, "gun", "Polymer", 0.5f, gun_swung(m, rail, Q(0., 0., 0.), 0, a));
    }
    Shape head = bench_turned(b, PS(P(8.4, l - 24.), P(14.6, l - 24.), P(16.2, l - 22.), P(16.2, l - 6.), P(13., l + 2.), P(9.4, l + 2.), P(8.4, l), P(8.4, l - 24.)), Q(0., 0., 0.), TO_AHEAD);
    Shape head2 = gun_cut(m, head, MANY_OF(Shapes, 6, i, gun_swung(m, bench_block(b, Q(l - 19., -2., 12.), Q(l - 9., 2., 24.), 0.), Q(0., 0., 0.), 0, 60. * (double)i + 30.)));
    bench_rubbed(b, "gun", "Steel", 0.5f, head2);
    // ---- the cell: a body with a window on each side that is lit
    double length = (gun_has(g, "longmag") ? 118. : 70.);
    bench_magazine(b, "gun", RINGS(path(2.), path(24.), path(length - 8.), path(length)), P(0., 0.), Q(8., 2., 2.4), "Polymer", false);
    FOR(double, s, 1., -1.) {
        D3 c = path(length * 0.5 + 16.).at;
        double k = length * 0.5 - 20.;
        Shape pane = bench_mill(b, QS(Q(c.c[0] - 12. + k * 0.12, c.c[2] + k, 3.), Q(c.c[0] + 12. + k * 0.12, c.c[2] + k, 3.), Q(c.c[0] + 12. - k * 0.12, c.c[2] - k, 3.), Q(c.c[0] - 12. - k * 0.12, c.c[2] - k, 3.)), NONE, (s > 0. ? P(9.6, 11.7) : P(-11.7, -9.6)), 0.5);
        bench_add(b, "magazine", "Glow", pane);
        FOR(double, d, -6., 6.) { Shape bar = bench_block(b, Q(c.c[0] - 14., s * 11.2, c.c[2] + d - 1.2), Q(c.c[0] + 14., s * 12.8, c.c[2] + d + 1.2), 0.4); bench_add(b, "magazine", "Steel", bar); }
    }
    // ---- a way to aim, and what goes to the shoulder
    bench_rail(b, "gun", "Alloy", P(-42., 74.), P(0., 22.), TO_UP);
    if (!gun_has(g, "scope") && !gun_has(g, "reddot")) { bench_sights(b, "gun", Q(-34., 29., 10.), Q(200., 25., 14.), 18., false); }
    D3 back = bench_stock(b, g, -58., 0., 17., 170., 0.6);
    D3 hold = Q(-12., 0., -72.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(208., 0., -24.));
    bench_point(b, "muzzle", "gun", Q(l + 6., 0., 0.));
    bench_point(b, "eject", "gun", Q(134., 0., 30.));
    bench_bump(b, Q(-60., -20., -34.), Q(fore, 20., 31.), 0.);
    bench_bump(b, Q(fore, -20., -20.), Q(l + 6., 20., 23.), 0.);
    bench_bump(b, Q(88., -14., -110.), Q(140., 14., -40.), -7.);
    bench_bump(b, Q(-44., -14., -130.), Q(4., 14., -32.), -15.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-232., -18., -106.), Q(-60., 18., 20.), 0.); }
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(-38., 70.), P(29.6, 0.)}}, .muzzle = {"gun", P(l + 6., 0.), 8.4}, .under = {true, "gun", P(214., -22.)}, .side = {true, "gun", Q(226., 20., 4.)}, .sling = {true, {Q(fore - 40., 0., -25.), back}}};
    #undef line
    #undef y
    #undef path
}
