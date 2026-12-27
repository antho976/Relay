// The shotgun one works by hand: a barrel over the tube its shells lie in, a round-topped body with a port on the right and
// a loading port below, and a fore-end that slides back and takes the bolt with it.
#include "forge/gun.h"

/// How far the fore-end goes back.
/// Half as broad as the body, and how far the tube lies under the barrel.
static const double HALF = 16.4;
static const double LOW = -27.5;
/// A shell with its base at `x`, on a line `z` high.
static void shell(Bench *b, const char *joint, double x, double z) {
    Mem *m = b->m;
    Shape base = bench_turned(b, PS(P(0., x + 0.6), P(2.8, x + 0.6), P(3., x), P(10.2, x), P(10.7, x + 0.5), P(10.7, x + 1.4), P(9.75, x + 1.6), P(9.75, x + 16.), P(0., x + 16.)), Q(0., 0., z), TO_AHEAD);
    bench_add(b, joint, "Brass", base);
    Shape hull = bench_turned(b, PS(P(0., x + 15.), P(9.6, x + 15.), P(9.6, x + 55.), P(8.6, x + 57.), P(5., x + 57.), P(4.4, x + 55.8), P(0., x + 55.8)), Q(0., 0., z), TO_AHEAD);
    bench_add(b, joint, "Shell", hull);
}

/// The body's back is x = 0, the barrel's line z = 0.
Mounts gun_pump(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 130. + 540. * g->length;
    double on2 = (gun_has(g, "longmag") ? l - 46. : least(488., l - 46.));
    const char *wood = (like(g->grip, "polymer") ? "Polymer" : gun_hand(g));
    // ---- the body: flat sides, a round back that falls to the wood, one sweep below
    Shape side = bench_mill(b, QS(Q(212., 16.6, 3.), Q(212., -40.6, 5.), Q(14., -40.6, 12.), Q(0., -35.4, 2.), Q(0., 1.4, 2.), Q(20., 9.6, 40.), Q(62., 16.6, 60.)), NONE, P(-HALF, HALF), 0.);
    Shape over = bench_drawn(b, QS(Q(-HALF, 16.6, 10.5), Q(-HALF, -40.6, 5.), Q(HALF, -40.6, 5.), Q(HALF, 16.6, 10.5)), NONE, P(-0.5, 212.), 1.1);
    Shapes t = SHAPES(bench_mill(b, gun_rect(m, 106., -8.6, 180., 9.4, 4.2), NONE, P(-30., 9.), 0.), bench_mill(b, QS(Q(98., -5., 3.), Q(110., -5., 3.), Q(110., 6., 3.), Q(98., 6., 3.)), NONE, P(-30., -HALF + 1.1), 0.), bench_flat(b, gun_rect(m, 92., -11.4, 190., 11.4, 5.), NONE, P(-60., -29.), 0.), bench_block(b, Q(204., 12.3, LOW - 4.6), Q(230., 15.1, LOW + 4.6), 0.), bench_block(b, Q(204., -15.1, LOW - 4.6), Q(230., -12.3, LOW + 4.6), 0.), bench_turned(b, PS(P(0., 209.), P(12.4, 209.), P(12.4, 214.), P(0., 214.)), Q(0., 0., LOW), TO_AHEAD));
    // The port on the right, the pocket the bolt goes back into, and the bevel the cases leave over.
    // The loading port, below, with its edges broken.
    // Where the bars of the fore-end go in, and room round the barrel's foot.
    // A fine step along the foot of both sides, where it was milled last; the back matted against the light.
    EACH(D2, y, PS(P(HALF - 0.45, 30.), P(-30., -HALF + 0.45))) { PUSH(m, t, bench_mill(b, QS(Q(24., -36., 1.), Q(206., -36., 1.), Q(206., -45., 0.), Q(24., -45., 0.)), NONE, y, 0.)); }
    // Two fine lines follow each side round, as the makers roll them, and the end of what lets the bolt go stands by the bow.
    if (b->fine.seg > 1) {
        const struct { double a, b; } row1[] = { { 0., 0.55 }, { 1.5, 0.28 } };
        for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double d = row1[i_].a, w = row1[i_].b;
            #define o(e_) QS(Q(200.7 - (e_), 5.3 - (e_), 3.), Q(200.7 - (e_), -31.7 + (e_), 3.), Q(18.3 + (e_), -31.7 + (e_), 5.), Q(9. + (e_), -27. + (e_), 3.), Q(9. + (e_), -4. - (e_), 4.), Q(28. + (e_), 3.4 - (e_), 20.), Q(58. + (e_), 5.4 - (e_), 20.))
            EACH(D2, y, PS(P(HALF - 0.28, 30.), P(-30., -HALF + 0.28))) { PUSH(m, t, gun_cut(m, bench_mill(b, o(d), NONE, y, 0.), SHAPES(bench_mill(b, o(d + w), NONE, P(-40., 40.), 0.)))); }
        }
    }
    size_t n = (b->fine.seg > 1 ? 7 : 0);
    APPEND(t, MANY_OF(Shapes, n, i, ({ double y = ((double)i - (double)((n - 1)) / 2.) * 1.5; bench_block(b, Q(70., y - 0.35, 16.1), Q(204., y + 0.35, 20.), 0.); })));
    bench_rubbed(b, "gun", "Steel", 0.45f, gun_cut(m, gun_keep(m, side, over), t));
    bench_pins(b, "gun", HALF, QS(Q(40., -33., 2.9), Q(96., -33., 2.4)));
    bench_stamp(b, "gun", "Mark", "12 GA.", P(128., -24.6), -HALF, 2.6);
    bench_stamp(b, "gun", "Mark", "P 604 118", P(74., -22.4), HALF, 2.6);
    // ---- the bolt in its port, with the claw that draws the case
    bench_joint(b, "bolt", "gun", Q(140., 0., 0.));
    Shape bolt = bench_turned(b, PS(P(0., 86.), P(11.6, 86.), P(12.6, 87.), P(12.6, 176.4), P(12., 177.), P(0., 177.)), Q(0., 0., 0.6), TO_AHEAD);
    Shape claw = bench_block(b, Q(140., -30., -1.2), Q(178., -10.4, 4.2), 0.);
    Shape bolt2 = gun_cut(m, bolt, SHAPES(bench_block(b, Q(80., -30., -20.), Q(180., -11.9, 20.), 0.), claw, bench_mill(b, gun_rect(m, 112., 6.4, 134., 8.2, 0.8), NONE, P(-30., -9.), 0.)));
    bench_rubbed(b, "bolt", "Bright", 0.55f, bolt2);
    Shape claw2 = bench_mill(b, QS(Q(141., -0.6, 1.4), Q(177.4, -0.6, 0.6), Q(177.4, 3.6, 0.6), Q(141., 3.6, 1.4)), NONE, P(-12.4, -9.), 0.5);
    bench_rubbed(b, "bolt", "Steel", 0.5f, claw2);
    Shape pin = bench_turned(b, PS(P(0., -1.), P(1.3, -1.), P(1.3, 0.2), P(0., 0.2)), Q(146., -12.4, 1.5), TO_RIGHT);
    bench_add(b, "bolt", "Bright", pin);
    bench_joint(b, "shell", "bolt", Q(178., 0., 0.));
    shell(b, "shell", 177.4, 0.);
    // What lifts a shell out of the tube, seen in the loading port.
    Shape lift = bench_mill(b, QS(Q(92.6, -39., 2.), Q(170., -38., 3.), Q(189., -33.4, 1.), Q(189., -31.6, 1.), Q(168., -35., 3.), Q(92.6, -35.6, 1.)), NONE, P(-10.6, 10.6), 0.6);
    bench_rubbed(b, "gun", "Bright", 0.4f, gun_cut(m, lift, SHAPES(bench_flat(b, gun_rect(m, 160., -4.6, 196., 4.6, 4.), NONE, P(-60., 0.), 0.))));
    // ---- the plate with the trigger in it, held by the two pins, and its bow
    Shape plate = bench_mill(b, QS(Q(17., -39., 0.), Q(90., -39., 0.), Q(89., -45.4, 3.), Q(27., -45.4, 5.), Q(18., -43., 3.)), NONE, P(-11., 11.), 1.2);
    bench_rubbed(b, "gun", "Alloy", 0.4f, plate);
    bench_guard(b, "gun", "Alloy", QS(Q(90., -40.6, 1.), Q(89., -58., 12.), Q(76., -69.6, 16.), Q(52., -70.6, 18.), Q(30., -62., 16.), Q(21., -46., 8.), Q(19., -40.6, 1.)), QS(Q(84.6, -45., 3.), Q(84., -56.6, 10.), Q(73., -65.4, 14.), Q(52., -66.4, 15.), Q(34.4, -58.6, 13.), Q(29.6, -45., 4.)), 5.6);
    bench_trigger(b, "gun", P(60., -44.), 21., "curved");
    // The bolt one pushes across to make it safe, its red ring on the left.
    Shape safe = bench_turned(b, PS(P(0., -12.), P(3.4, -12.), P(3.4, 12.2), P(2.8, 12.8), P(0., 12.8)), Q(80., 0., -42.2), TO_LEFT);
    bench_rubbed(b, "gun", "Bright", 0.6f, safe);
    // ---- the barrel, thin at the mouth; the tube under it, its cap, and the ring that holds the one to the other
    if ((like(g->barrel, "plain") || like(g->barrel, "heavy"))) {
        double k = (like(g->barrel, "heavy") ? 1.12 : 1.);
        Shape tube = bench_turned(b, PS(P(0., 200.), P(14.2, 200.), P(14.2, 217.), P(13.6, 218.), P(13. * k, 222.), P(11.9 * k, 300.), P(11.2 * k, 420.), P(10.9 * k, l - 0.8), P(10.3 * k, l), P(9.7, l - 0.2), P(9.25, l - 1.), P(9.25, l - 70.), P(0., l - 70.)), Q(0., 0., 0.), TO_AHEAD);
        bench_rubbed(b, "gun", "Barrel", 0.35f, tube);
        Shape dark = bench_turned(b, PS(P(0., l - 70.4), P(9.2, l - 70.4), P(9.2, l - 69.6), P(0., l - 69.6)), Q(0., 0., 0.), TO_AHEAD);
        bench_add(b, "gun", "Dark", dark);
    } else {
        bench_barrel(b, "gun", (Barrel){.from = 200., .to = l, .r = 11.3, .bore = 9.2, .y = 0., .z = 0.}, g->barrel);
        Shape foot = bench_turned(b, PS(P(0., 200.), P(14.2, 200.), P(14.2, 217.), P(13.2, 219.), P(0., 219.)), Q(0., 0., 0.), TO_AHEAD);
        bench_rubbed(b, "gun", "Barrel", 0.35f, foot);
    }
    Shape bead = bench_turned(b, PS(P(0., 0.), P(1.3, 0.), P(1.3, 0.8), P(2.1, 1.5), P(2.4, 2.6), P(1.9, 3.9), P(0., 4.7)), Q(l - 7., 0., 10.4), TO_UP);
    bench_rubbed(b, "gun", "Brass", 0.6f, bead);
    Shape tube = bench_turned(b, PS(P(0., 205.), P(12.2, 205.), P(12.2, on2), P(0., on2)), Q(0., 0., LOW), TO_AHEAD);
    bench_rubbed(b, "gun", "Barrel", 0.5f, tube);
    Shape ring_ = bench_turned(b, PS(P(0., on2 - 13.), P(14.2, on2 - 13.), P(14.8, on2 - 12.4), P(14.8, on2 - 0.8), P(14.2, on2 - 0.2), P(0., on2 - 0.2)), Q(0., 0., LOW), TO_AHEAD);
    Shape web = bench_mill(b, QS(Q(on2 - 13., LOW + 6., 0.), Q(on2 - 0.2, LOW + 6., 0.), Q(on2 - 0.2, -4., 0.), Q(on2 - 26., -4., 0.), Q(on2 - 26., -9., 4.), Q(on2 - 13., LOW + 15., 6.)), NONE, P(-5.4, 5.4), 0.9);
    bench_rubbed(b, "gun", "Barrel", 0.4f, gun_join(m, ring_, SHAPES(web)));
    // Its teeth stand round the cap between two plain bands.
    Shape cap = bench_turned(b, PS(P(0., on2), P(14.6, on2), P(15., on2 + 0.5), P(15., on2 + 4.), P(14.3, on2 + 4.6), P(14.3, on2 + 17.), P(14.7, on2 + 17.5), P(14.4, on2 + 20.), P(12.6, on2 + 23.2), P(9., on2 + 25.4), P(4.6, on2 + 26.4), P(0., on2 + 26.6)), Q(0., 0., LOW), TO_AHEAD);
    bench_rubbed(b, "gun", "Steel", 0.55f, cap);
    Shape teeth = bench_knurl(b, Q(on2 + 4.4, 0., LOW), TO_AHEAD, 15., 12.8, (b->fine.seg > 1 ? 48 : 20), 0.6);
    bench_rubbed(b, "gun", "Steel", 0.6f, teeth);
    // The next shell lies in the tube until it is one that is put in.
    bench_joint(b, "round", "gun", Q(250., 0., LOW));
    shell(b, "round", 222., LOW);
    // ---- the fore-end, ribbed for the fingers, on two bars that go into the body
    bench_joint(b, "pump", "gun", Q(380., 0., LOW));
    double a = 296.; double e = 462.;
    #define r(x_, k_) gun_ring(P((x_), LOW), 20.4 * (k_), 21.8 * (k_), 2.15, 90.)
    Shape body = bench_loft(b, gun_through(m, RINGS(r(a, 0.86), r(a + 12., 0.97), r(a + 34., 1.), r(e - 34., 1.), r(e - 12., 0.96), r(e, 0.84)), (b->fine.seg > 1 ? 4 : 2)), P(1.6, 1.6));
    Shapes t2 = SHAPES(bench_turned(b, PS(P(0., a - 20.), P(12.7, a - 20.), P(12.7, e + 20.), P(0., e + 20.)), Q(0., 0., LOW), TO_AHEAD), bench_turned(b, PS(P(0., a - 20.), P(13.9, a - 20.), P(13.9, e + 20.), P(0., e + 20.)), Q(0., 0., 0.), TO_AHEAD), bench_block(b, Q(a - 20., -40., -9.4), Q(e + 20., 40., 40.), 0.));
    size_t n2 = 13;
    for (size_t i = 0; i < n2; i++) { double x = a + 25. + (double)i * (e - a - 50.) / (double)((n2 - 1)); PUSH(m, t2, bench_turned(b, PS(P(19.3, x - 0.9), P(19.3, x + 0.9), P(20.4, x + 2.4), P(26., x + 3.6), P(26., x - 3.6), P(20.4, x - 2.4), P(19.3, x - 0.9)), Q(0., 0., LOW), TO_AHEAD)); }
    bench_rubbed(b, "pump", wood, 0.7f, gun_cut(m, body, t2));
    Shape nut = bench_turned(b, PS(P(12.4, e - 6.), P(15.6, e - 6.), P(15.6, e + 3.4), P(15., e + 4.), P(12.4, e + 4.), P(12.4, e - 6.)), Q(0., 0., LOW), TO_AHEAD);
    bench_rubbed(b, "pump", "Steel", 0.4f, nut);
    FOR(double, s, 1., -1.) { Shape bar = bench_block(b, Q(124., s * 12.7, LOW - 4.), Q(a + 20., s * 14.7, LOW + 4.), 0.5); bench_rubbed(b, "pump", "Bright", 0.5f, bar); }
    // ---- the stock: a wrist one closes the hand on, a comb, a butt with a pad
    bool shoulder = (like(g->stock, "classic") || like(g->stock, "fixed"));
    D3 back = (shoulder ? ({
            
            GunRings rings = gun_through(m, ({ const struct { double a, b, c, d, e; } row2[] = { { 1.2, 1.9, -36.4, 16.9, 5.2 }, { -24., -2.4, -38., 15.6, 2.7 }, { -54., -11.4, -47., 14.6, 2.3 }, { -82., -17., -60.4, 15.4, 2.2 }, { -108., -17.6, -65., 16.4, 2.2 }, { -138., -15.4, -66.6, 17.8, 2.3 }, { -190., -17., -79., 19.6, 2.3 }, { -270., -21.6, -102., 20.8, 2.4 }, { -344., -26., -124., 20.2, 2.5 } }; MANY_OF(GunRings, COUNT(row2), j_, ({ double x = row2[j_].a, hi = row2[j_].b, lo = row2[j_].c, w = row2[j_].d, s = row2[j_].e; gun_ring(P(x, (hi + lo) / 2.), (hi - lo) / 2., w, s, 90.); })); }), (b->fine.seg > 1 ? 6 : 3));
            Shape body2 = bench_loft(b, rings, P(0., 0.));
            bench_rubbed(b, "gun", (like(g->grip, "polymer") ? "Polymer" : gun_hand(g)), 0.6f, body2);
            bench_butt(b, AT(rings, rings.n - 1)); }) : ({
            bench_handle(b, g, P(22., -36.), 17., 98.);
            bench_stock(b, g, 1., -16., 17., 240., 1.); }));
    D3 hold = (shoulder ? Q(-70., 0., -36.) : Q(8., 0., -76.));
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "pump", Q((a + e) / 2., 0., LOW - 21.));
    bench_point(b, "muzzle", "gun", Q(l, 0., 0.));
    bench_point(b, "eject", "gun", Q(142., -17., 2.));
    bench_bump(b, Q(0., -17., -46.), Q(212., 17., 17.), 0.);
    bench_bump(b, Q(212., -15., -43.), Q(on2, 15., 14.), 0.);
    bench_bump(b, Q(a, -22., -48.), Q(e, 22., -8.), 0.);
    bench_bump(b, Q(on2, -12., -12.), Q(l, 12., 15.), 0.);
    if (!like(g->stock, "none")) { bench_bump(b, Q(-360., -20., -122.), Q(0., 20., -4.), -6.); }
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(60., 190.), P(16.6, 0.)}}, .muzzle = {"gun", P(l, 0.), 11.}, .under = {0}, .side = {0}, .sling = {true, {Q(on2 - 6., 0., LOW - 15.), back}}};
    #undef o
    #undef r
}
