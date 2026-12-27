// Guns for one hand: the pistol, the revolver, the flintlock.
#include "forge/gun.h"

static void bench_rod_under(Bench *b, double l, double fore);

/// A slide on a frame, a magazine in the grip. The barrel's line is z = 0, the slide's back x = 0.
Mounts gun_pistol(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 64. + 122. * g->length;
    bool hand = !like(g->grip, "polymer");
    // A frame of steel with scales, or all of one moulding.
    const char *frame = (hand ? "Steel" : "Polymer");
    bench_joint(b, "slide", "gun", Q(92., 0., 4.));
    // ---- the slide
    D3s side = QS(Q(-12.8, -10.6, 0.7), Q(12.8, -10.6, 0.7), Q(12.8, 5.2, 1.5), Q(9.9, 11.6, 2.), Q(7.4, 13.6, 1.5), Q(-7.4, 13.6, 1.5), Q(-9.9, 11.6, 2.), Q(-12.8, 5.2, 1.5));
    Shape whole = bench_drawn(b, side, NONE, P(0., l), 0.9);
    Shapes tools = SHAPES(bench_flat(b, QS(Q(l - 30., 13.2, 0.), Q(l + 2., 13.2, 0.), Q(l + 2., 10.0, 0.)), NONE, P(-20., 20.), 0.), bench_flat(b, QS(Q(l - 30., -13.2, 0.), Q(l + 2., -10.0, 0.), Q(l + 2., -13.2, 0.)), NONE, P(-20., 20.), 0.), bench_mill(b, QS(Q(l - 13., 14.4, 0.), Q(l + 2., 14.4, 0.), Q(l + 2., 7.5, 0.)), NONE, P(-20., 20.), 0.), bench_mill(b, QS(Q(92., 1.6, 2.2), Q(128., 1.6, 2.2), Q(128., 20., 0.), Q(92., 20., 0.)), NONE, P(-20., 4.2), 0.), bench_block(b, Q(-2., -4.6, -12.), Q(8., 4.6, 7.), 0.), bench_turned(b, PS(P(0., l - 4.), P(8.6, l - 4.), P(8.6, l + 2.), P(0., l + 2.)), Q(0., 0., 0.), TO_AHEAD));
    // Its nose drawn in from both sides and from above.
    // The port on the right, open above.
    // Where the hammer lies.
    // Room for the barrel and what is under it.
    FOR(double, s, 1., -1.) {
        // A long relief along its foot, stepped up at the front.
        PUSH(m, tools, bench_mill(b, QS(Q(50., -7.2, 0.8), Q(l - 40., -7.2, 0.8), Q(l - 32., -3.6, 0.8), Q(l + 2., -3.6, 0.), Q(l + 2., -12., 0.), Q(50., -12., 0.)), NONE, P((s > 0. ? 12.2 : -14.5), (s > 0. ? 14.5 : -12.2)), 0.));
    }
    APPEND(tools, bench_ridges(b, P(8., 42.), P(-8.2, 9.8), 12.8, 4.2, 4.6, 0.9));
    APPEND(tools, bench_ridges(b, P(l - 58., l - 40.), P(-6., 9.8), 12.8, 4.2, 4.6, 0.8));
    bench_rubbed(b, "slide", "Steel", 0.35f, gun_cut(m, whole, tools));
    bench_sights(b, "slide", Q(9., 13.4, 5.4), Q(l - 19., 13.2, 5.0), 20., true);
    // The extractor beside the port, let in.
    Shape e = bench_mill(b, QS(Q(66., 2.6, 0.8), Q(91., 2.6, 0.4), Q(91., 6.4, 0.4), Q(66., 6.4, 0.8)), NONE, P(-13.1, -11.), 0.4);
    bench_rubbed(b, "slide", "Bright", 0.4f, e);
    // ---- the barrel, which shows in the port and at the nose
    bench_joint(b, "barrel", "gun", Q(100., 0., 0.));
    Shape hood = bench_block(b, Q(93., -11.0, -6.), Q(127.2, 9., 12.0), 1.4);
    bench_rubbed(b, "barrel", "Bright", 0.6f, hood);
    const char *look = (gun_has(g, "silencer") ? "plain" : g->barrel);
    bench_barrel(b, "barrel", (Barrel){.from = 120., .to = l + (like(look, "plain") ? 2.6 : 17.), .r = 7.4, .bore = 4.6, .y = 0., .z = 0.}, (like(look, "heavy") ? "plain" : look));
    if (like(look, "heavy")) {
        // A weight on its end that carries the slide's lines on.
        Shape w = bench_drawn(b, QS(Q(-10.2, -10., 1.5), Q(10.2, -10., 1.5), Q(10.2, 4., 2.), Q(7., 9., 2.), Q(-7., 9., 2.), Q(-10.2, 4., 2.)), NONE, P(l + 0.6, l + 26.), 1.2);
        Shapes cuts = CHAINED(MANY_OF(Shapes, 3, i, bench_mill(b, gun_rect(m, l + 6. + (double)i * 6., 1., l + 9.4 + (double)i * 6., 12., 0.), NONE, P(-20., 20.), 0.)), SHAPES(bench_turned(b, PS(P(0., l - 2.), P(6., l - 2.), P(6., l + 30.), P(0., l + 30.)), Q(0., 0., 0.), TO_AHEAD)));
        bench_add(b, "barrel", "Barrel", gun_cut(m, w, cuts));
    }
    // ---- the frame
    GunRings rings = bench_grip_rings(b, P(47., -15.), 17.5, 101., P(25.5, 14.2), 3.0, 3);
    Shape grip = bench_loft(b, rings, P(0., 0.));
    Shape top = bench_mill(b, QS(Q(-4., -10.4, 1.8), Q(l - 3., -10.4, 0.6), Q(l - 3., -21., 3.), Q(l - 9., -26., 3.), Q(120., -26., 4.), Q(112., -29., 4.), Q(80., -29., 4.), Q(66., -34., 6.), Q(22., -44., 3.), Q(17., -31., 16.), Q(9., -22.5, 13.), Q(-5.6, -17.6, 2.8), Q(-6.6, -13., 2.4)), NONE, P(-12.3, 12.3), 1.5);
    Shapes tools2 = (Shapes){0};
    // A rail for a light under the nose, short: a groove each side and slots across.
    FOR(double, s, -1., 1.) { PUSH(m, tools2, bench_mill(b, QS(Q(126., -21.6, 0.6), Q(l + 2., -21.6, 0.), Q(l + 2., -18.4, 0.), Q(126., -18.4, 0.6)), NONE, (s > 0. ? P(9., 14.) : P(-14., -9.)), 0.)); }
    for (size_t i = 0; i < place(most(floor(((l - 136.) / 11.)), 1.)); i++) { double x = 133. + (double)i * 11.; PUSH(m, tools2, bench_block(b, Q(x, -20., -30.), Q(x + 5.2, 20., -23.2), 0.)); }
    // A well for the magazine, and the way it goes up.
    Ring foot = AT(rings, rings.n - 1);
    #define well(k_, o_) (Ring){.at = ({ double s_1 = sin(drad(17.5)), c_1 = cos(drad(17.5)); Q(foot.at.c[0] + s_1 * (k_), 0., foot.at.c[2] + c_1 * (k_)); }), .length = 18.4 + (o_), .broad = 9.6 + (o_), .square = 5., .lean = -17.5, .egg = 0.}
    PUSH(m, tools2, bench_loft(b, RINGS(well(-2., 2.2), well(0.6, 1.6), well(2.6, 0.), well(34., 0.)), P(0., 0.)));
    Shape body = gun_cut(m, gun_join(m, top, SHAPES(grip)), tools2);
    bench_rubbed(b, "gun", frame, 0.45f, body);
    Shape bottom = bench_loft(b, RINGS(well(33.4, 0.2), well(34.2, 0.2)), P(0., 0.));
    bench_add(b, "gun", "Dark", bottom);
    bench_guard(b, "gun", frame, QS(Q(127., -22., 2.), Q(126.5, -40., 14.), Q(121., -58., 9.), Q(104., -63.5, 14.), Q(74., -62., 10.), Q(58., -52., 4.), Q(58., -22., 2.)), QS(Q(118.5, -28.6, 5.), Q(118.5, -42., 12.), Q(113., -54.5, 8.), Q(100., -58.2, 14.), Q(80., -57.5, 10.), Q(70., -46., 12.), Q(73., -28.6, 6.)), 5.6);
    if (hand) {
        bench_scales(b, "gun", g, rings, 1.7, QS(Q(30., -36., 5.), Q(57., -33., 6.), Q(62.5, -48., 8.), Q(47., -108., 5.), Q(6., -106., 5.), Q(4.5, -96., 8.), Q(19., -58., 14.)));
        FOR(double, s, 1., -1.) { bench_screw(b, "gun", Q(31., 16.4 * s, -74.), (s > 0. ? TO_LEFT : TO_RIGHT), 3.2, false, 25.); }
    } else {
        // Raised pads the hand has hold of, one over each side and one down the front and the back.
        bench_scales(b, "gun", g, rings, 0.7, QS(Q(29., -40., 5.), Q(58., -38., 4.), Q(61., -52., 6.), Q(45., -106., 4.), Q(5., -104., 4.), Q(4., -94., 6.), Q(18., -60., 12.)));
    }
    // ---- what the thumb finds
    Shape stop = bench_mill(b, QS(Q(52., -13., 1.5), Q(82., -13., 1.5), Q(90., -16.5, 1.5), Q(90., -19., 1.), Q(68., -18.6, 2.), Q(52., -17., 1.5)), NONE, P(11., 14.4), 0.6);
    bench_rubbed(b, "gun", "Steel", 0.7f, gun_cut(m, stop, MANY_OF(Shapes, 4, i, bench_block(b, Q(54. + (double)i * 2.6, 13.6, -20.), Q(55.2 + (double)i * 2.6, 15., -10.), 0.))));
    Shape safe = bench_mill(b, QS(Q(10., -14.5, 3.), Q(27., -12., 1.2), Q(28., -15.4, 1.2), Q(16., -21., 3.), Q(9., -20., 3.)), NONE, P(11., 14.6), 0.7);
    bench_rubbed(b, "gun", "Steel", 0.7f, safe);
    Shape press = bench_turned(b, PS(P(0., 0.), P(4.2, 0.), P(4.2, 2.6), P(3.5, 3.2), P(2.4, 2.8), P(0., 2.6)), Q(71., 11.4, -36.5), TO_LEFT);
    bench_rubbed(b, "gun", "Steel", 0.8f, press);
    Shape lever = bench_mill(b, QS(Q(100., -14.2, 1.4), Q(112., -14.2, 1.4), Q(112., -18.4, 1.4), Q(100., -18.4, 1.4)), NONE, P(11., 12.9), 0.5);
    bench_add(b, "gun", "Steel", lever);
    bench_pins(b, "gun", 12.3, QS(Q(88., -23., 1.9), Q(63., -26., 1.7), Q(20., -17.5, 1.6)));
    bench_trigger(b, "gun", P(96., -28.), 22., "bladed");
    bench_stamp(b, "gun", (hand && !like(g->finish, "blued") ? "Dark" : "Mark"), "P-207731", P(84., -16.6), -12.3, 2.6);
    bench_joint(b, "hammer", "gun", Q(5., 0., -15.));
    Shape h = bench_mill(b, QS(Q(1., -19., 3.), Q(10., -18., 3.), Q(7., -8., 3.), Q(2., 1., 3.), Q(-3.4, 5.2, 3.), Q(-9.4, 4.4, 3.4), Q(-10.2, -1.6, 3.4), Q(-4.4, -5.6, 3.), Q(-1., -11., 4.)), HOLES(MANY_OF(D3s, 10, i, ({ double turn1 = ((double)i * 0.62832), s = sin(turn1), c = cos(turn1); Q(-4.6 + 2.1 * c, 0.2 + 2.1 * s, 0.); }))), P(-3.6, 3.6), 0.8);
    bench_rubbed(b, "hammer", "Steel", 0.8f, gun_cut(m, h, MANY_OF(Shapes, 3, i, bench_block(b, Q(-12., -5., -1.2 + (double)i * 1.7), Q(-9.1, 5., -0.4 + (double)i * 1.7), 0.))));
    // ---- the magazine
    double length = (gun_has(g, "longmag") ? 158. : 94.4);
    double s = sin(drad(17.5)), c = cos(drad(17.5));
    D2 head = P(foot.at.c[0] + s * 94., foot.at.c[2] + c * 94.);
    #define on(d_) gun_ring(P(head.c[0] - s * (d_), head.c[1] - c * (d_)), 17.8, 9.1, 5., -17.5)
    GunRings rings2 = EACH_OF(GunRings, d, REALS(0., 6., length * 0.5, length - 8., length - 1.), on(d));
    bench_magazine(b, "gun", rings2, P(4.6, 29.), Q(6.5, 5.4, 2.6), "Steel", true);
    // ---- its places
    D3 grip2 = Q(30., 0., -62.);
    bench_point(b, "grip_main", "gun", grip2);
    bench_point(b, "grip_off", "gun", Q(38., 12., -66.));
    bench_point(b, "muzzle", "barrel", Q(l + 2.6, 0., 0.));
    bench_point(b, "eject", "gun", Q(110., -13., 8.));
    bench_bump(b, Q(-10., -13., -28.), Q(l, 13., 14.), 0.);
    bench_bump(b, Q(10., -14., -122.), Q(60., 14., -26.), -17.5);
    return (Mounts){.hold = grip2, .sight = {true, "slide", {P(24., 74.), P(13.6, 0.)}}, .muzzle = {"barrel", P(l + 2.6, 0.), 7.4}, .under = {0}, .side = {true, "gun", Q(l - 34., 0., -27.)}, .sling = {0}};
    #undef well
    #undef on
}

/// A cylinder that swings out to the left on its arm. Its back is x = 0, the barrel's line z = 0.
Mounts gun_revolver(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 50. + 104. * g->length;
    double AXIS = -14.6;
    #define side(s_) ((s_) > 0. ? TO_LEFT : TO_RIGHT)
    // ---- the frame round its window, down to the line the grip meets it at
    D3s seam = QS(Q(-7., -48., 0.8), Q(-22., -41., 14.), Q(-37., -37.5, 0.8));
    D3s outline = QS(Q(53., 11.8, 5.), Q(53., -40.8, 13.), Q(4., -41., 5.), AT(seam, 0), AT(seam, 1), AT(seam, 2), Q(-36., -21., 9.), Q(-23., -10., 16.), Q(-14., 6., 12.), Q(-6., 11.8, 5.));
    Shape frame = bench_mill(b, outline, HOLES(QS(Q(0.6, 6.4, 1.5), Q(45., 6.4, 1.5), Q(45., -36.4, 3.), Q(0.6, -36.4, 3.))), P(-9.4, 9.4), 1.7);
    Shape shield = bench_turned(b, gun_dome(m, 20.4, 13., 0.), Q(0., 0., AXIS), TO_AHEAD);
    Shape shield2 = gun_cut(m, shield, SHAPES(bench_block(b, Q(-20., -30., 3.), Q(5., 30., 20.), 0.), bench_turned_by(b, PS(P(0., -20.), P(7., -20.), P(7., 2.), P(0., 2.)), Q(0., -24., AXIS + 6.), TO_AHEAD, 16)));
    Shape slot = bench_mill(b, QS(Q(-2.8, -19., 0.), Q(-2.8, 30., 0.), Q(-50., 30., 0.), Q(-24., -8., 0.), Q(-19., -19., 0.)), NONE, P(-4.7, 4.7), 0.);
    Shape line = bench_block(b, Q(-7., -1.4, 9.8), Q(60., 1.4, 14.), 0.);
    // The line of the plate let into its right side, and what holds that.
    D3s plate = QS(Q(-1., -12., 5.), Q(-1., -37., 5.), Q(-8., -42.6, 4.), Q(-20., -37.6, 9.), Q(-32., -34., 3.), Q(-30., -23., 4.), Q(-16., -12., 6.));
    D3s within = EACH_OF(D3s, q1_, plate, Q(-16. + (q1_.c[0] + 16.) * 0.945, -29.5 + (q1_.c[1] + 29.5) * 0.95, q1_.c[2] * 0.95));
    Shape frame2 = gun_cut(m, frame, SHAPES(gun_cut(m, bench_mill(b, plate, NONE, P(-20., -8.8), 0.), SHAPES(bench_mill(b, within, NONE, P(-30., 0.), 0.)))));
    bench_rubbed(b, "gun", "Steel", 0.3f, gun_cut(m, gun_join(m, frame2, SHAPES(shield2)), SHAPES(slot, line)));
    const struct { double a, b, c; } row1[] = { { -26., -31., 20. }, { -6., -17.5, 75. }, { -10., -40., 130. } };
    for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, z = row1[i_].b, t = row1[i_].c; bench_screw(b, "gun", Q(x, -9.2, z), TO_RIGHT, 2.4, false, t); }
    Shape latch = bench_mill(b, QS(Q(-19., -14., 2.), Q(-5., -13., 2.5), Q(-5., -20.5, 2.5), Q(-16., -22., 3.)), NONE, P(9., 13.4), 0.9);
    bench_rubbed(b, "gun", "Steel", 0.8f, gun_cut(m, latch, MANY_OF(Shapes, 4, i, bench_block(b, Q(-16.6 + (double)i * 2.4, 12.7, -30.), Q(-15.4 + (double)i * 2.4, 15., -5.), 0.))));
    // ---- the barrel: one with a rib, slots under it, and a lug below that the rod lies in all along; or a slender one with
    // no more below it than keeps the rod
    const char *look = g->barrel;
    bool full = (like(look, "ribbed") || like(look, "heavy"));
    bench_barrel(b, "gun", (Barrel){.from = 45.4, .to = l, .r = (full ? 8.6 : 7.9), .bore = 4.7, .y = 0., .z = 0.}, (full ? "plain" : look));
    double low = (full ? 0. : -4.2);
    double n = most(floor(((l - 72.) / 21.)), 1.);
    double each = (l - 68.) / n;
    Rings slots = MANY_OF(Rings, place(n), i, ({ double x = 62. + (double)i * each; QS(Q(x, 7.4, 1.), Q(x + each - 5., 7.4, 1.), Q(x + each - 5., 9.2, 1.), Q(x, 9.2, 1.)); }));
    if (full) {
        Shape rib = bench_mill(b, QS(Q(48., 5., 0.), Q(l - 1.5, 5., 0.), Q(l - 2.5, 12.4, 1.2), Q(48., 12.4, 0.)), (like(look, "ribbed") ? slots : (Rings){0}), P(-3.7, 3.7), 0.5);
        bench_rubbed(b, "gun", "Steel", 0.2f, rib);
    }
    double rod = least((l - 17.), (full ? 112. : 92.));
    double end = (full ? l - 3. : rod + 14.);
    Shape lug = bench_drawn(b, QS(Q(-6., -4., 0.), Q(-6.4, -21.6, 6.), Q(6.4, -21.6, 6.), Q(6., -4., 0.)), NONE, P(50., end), 1.2);
    // Slanted off ahead of the bed, so that the slant never opens it.
    Shape nose = bench_mill(b, QS(Q(end - 11., -23., 0.), Q(end + 6., -23., 0.), Q(end + 6., -6., 0.)), NONE, P(-20., 20.), 0.);
    Shape bed = bench_loft(b, RINGS((Ring){.at = Q(48., 3., AXIS), .length = 4.6, .broad = 7.5, .square = 4., .lean = 90., .egg = 0.}, (Ring){.at = Q(rod + 3., 3., AXIS), .length = 4.6, .broad = 7.5, .square = 4., .lean = 90., .egg = 0.}), P(0., 2.));
    bench_rubbed(b, "gun", "Steel", 0.3f, gun_cut(m, lug, SHAPES(nose, bed)));
    // ---- sights
    Shape ramp = bench_mill(b, QS(Q(l - 32., 11.6 + low, 0.), Q(l - 5., 11.6 + low, 0.), Q(l - 6., 19.2 + low, 0.8), Q(l - 12., 19.6 + low, 0.8)), NONE, P(-1.7, 1.7), 0.35);
    bench_rubbed(b, "gun", "Steel", 0.6f, ramp);
    Shape dot_ = bench_mill(b, QS(Q(l - 19., 16.6, 0.), Q(l - 12.6, 18.9, 0.), Q(l - 11.8, 17.9, 0.), Q(l - 18.2, 15.4, 0.)), NONE, P(-1.2, 1.2), 0.);
    bench_add(b, "gun", "Mark", gun_shift(m, dot_, Q(-0.35, 0., 0.7 + low)));
    Shape leaf = gun_cut(m, bench_mill(b, QS(Q(-8., 10.5, 0.), Q(22., 10.5, 0.), Q(20., 12.8, 1.), Q(-0.5, 14., 1.), Q(-1., 18., 0.6), Q(-5., 18., 0.6), Q(-8., 13., 2.)), NONE, P(-6.4, 6.4), 0.5), SHAPES(bench_block(b, Q(-10., -1.6, 14.4), Q(3., 1.6, 22.), 0.), bench_block(b, Q(4., -1.9, 11.), Q(30., 1.9, 20.), 0.)));
    bench_rubbed(b, "gun", "Steel", 0.4f, leaf);
    // ---- what swings out, and turns
    bench_joint(b, "crane", "gun", Q(48., 3.5, -33.));
    Shape arm = bench_mill(b, QS(Q(45.2, -8., 1.6), Q(50.8, -8., 1.6), Q(50.8, -39.4, 1.6), Q(45.2, -39.4, 1.6)), NONE, P(-6.6, 6.6), 0.8);
    bench_rubbed(b, "crane", "Steel", 0.3f, arm);
    Shape push = bench_turned(b, PS(P(0., 40.), P(3.1, 40.), P(3.1, rod - 12.), P(2.4, rod - 11.5), P(2.4, rod - 10.5), P(3.5, rod - 10.), P(3.5, rod - 1.), P(2.6, rod), P(0., rod)), Q(0., 0., AXIS), TO_AHEAD);
    bench_rubbed(b, "crane", "Bright", 0.6f, push);
    bench_joint(b, "cylinder", "crane", Q(22., 0., AXIS));
    #define around(i_, r_, off_) ({ double turn1 = drad((60. * (double)((i_)) + (off_))), s_2 = sin(turn1), c_2 = cos(turn1); Q(0., s_2 * (r_), AXIS + c_2 * (r_)); })
    Shape drum = bench_turned_by(b, PS(P(0., 1.), P(19.4, 1.), P(20.5, 2.), P(20.5, 39.6), P(18.4, 43.6), P(0., 43.6)), Q(0., 0., AXIS), TO_AHEAD, gun_multiple(most_of(bench_sides(b, 20.5), 36), 12));
    Shapes tools = MANY_OF(Shapes, 6, i, bench_turned(b, PS(P(0., -2.), P(4.75, -2.), P(4.75, 46.), P(0., 46.)), around(i, 14.6, 0.), TO_AHEAD));
    APPEND(tools, MANY_OF(Shapes, 6, i, bench_turned(b, PS(P(0., 15.), P(2.6, 15.8), P(4.9, 18.4), P(5.7, 21.5), P(5.7, 50.), P(0., 50.)), around(i, 23.2, 30.), TO_AHEAD)));
    APPEND(tools, MANY_OF(Shapes, 6, i, gun_swung(m, bench_block(b, Q(6., -2., AXIS + 19.5), Q(11.5, 2., AXIS + 24.), 0.), Q(0., 0., AXIS), 0, 60. * (double)i + 14.)));
    bench_rubbed(b, "cylinder", "Steel", 0.5f, gun_cut(m, drum, tools));
    bench_joint(b, "shells", "cylinder", Q(2., 0., AXIS));
    for (size_t i = 0; i < 6; i++) {
        D3 at = around(i, 14.6, 0.);
        Shape shell = bench_turned(b, PS(P(0., 0.35), P(1.9, 0.35), P(2.1, 0.1), P(5.3, 0.1), P(5.6, 0.4), P(5.6, 1.3), P(4.65, 1.5), P(4.65, 33.), P(4.4, 35.5), P(3., 38.6), P(0., 39.8)), at, TO_AHEAD);
        bench_add(b, "shells", "Brass", shell);
    }
    Shape star = bench_turned_by(b, PS(P(0., 0.5), P(8.6, 0.5), P(8.6, 1.6), P(0., 1.6)), Q(0., 0., AXIS), TO_AHEAD, 6);
    bench_add(b, "shells", "Bright", star);
    // ---- grip, on a steel strap that shows along its back and its front
    GunRings k = RINGS(gun_ring(P(-21., -34.), 15.6, 11.2, 2.5, -30.), gun_ring(P(-26., -49.), 15.6, 12.6, 2.5, -24.), gun_ring(P(-34., -68.), 18.2, 15.2, 2.6, -19.), gun_ring(P(-42.5, -90.), 19.8, 15.8, 2.6, -15.), gun_ring(P(-48., -106.), 22.4, 15.6, 2.6, -9.), gun_ring(P(-49.5, -114.), 23.6, 14.8, 2.6, -6.));
    GunRings rings = gun_through(m, k, (b->fine.seg > 1 ? 6 : 3));
    bench_inlet(b, "gun", gun_hand(g), "Steel", 0.8f, rings, seam, 4.8);
    FOR(double, s, 1., -1.) {
        Shape badge = bench_turned(b, PS(P(0., -4.), P(5.4, -4.), P(5.4, 0.6), P(4.6, 1.2), P(3.9, 0.7), P(0., 0.9)), Q(-28.5, s * 13.2, -52.5), side(s));
        bench_rubbed(b, "gun", "Brass", 0.6f, badge);
        bench_screw(b, "gun", Q(-38.5, s * 15.3, -80.), side(s), 2.8, false, 35.);
    }
    bench_guard(b, "gun", "Steel", QS(Q(47., -36., 2.), Q(46., -56., 14.), Q(35., -69.5, 14.), Q(12., -69., 16.), Q(-9., -52., 5.), Q(-12., -38., 2.)), QS(Q(38.5, -43., 5.), Q(38., -54., 11.), Q(29., -63.6, 10.), Q(13., -63., 14.), Q(0.5, -50., 6.), Q(3., -43., 3.)), 4.8);
    bench_trigger(b, "gun", P(20., -40.), 22., "hooked");
    bench_joint(b, "hammer", "gun", Q(-12., 0., -24.));
    Shape h = bench_mill(b, QS(Q(-18., -26., 4.), Q(-6., -27., 4.), Q(-4., -8., 6.), Q(-3.2, 3.4, 0.8), Q(-7., 8.6, 2.), Q(-16., 11.4, 4.), Q(-26., 16.4, 1.6), Q(-28.6, 13.6, 1.6), Q(-20., 5., 6.), Q(-15., -6., 8.)), NONE, P(-4., 4.), 0.8);
    bench_rubbed(b, "hammer", "Steel", 0.8f, gun_cut(m, h, MANY_OF(Shapes, 4, i, gun_swung(m, bench_block(b, Q(-26. + (double)i * 2.2, -6., 14.6), Q(-25. + (double)i * 2.2, 6., 20.), 0.), Q(-24., 0., 15.), 1, 26.))));
    // ---- its places
    D3 hold = Q(-31., 0., -64.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(-24., 14., -70.));
    bench_point(b, "muzzle", "gun", Q(l, 0., 0.));
    bench_point(b, "eject", "cylinder", Q(0., 0., AXIS));
    bench_bump(b, Q(-30., -20., -40.), Q(54., 20., 12.), 0.);
    bench_bump(b, Q(50., -9., -22.), Q(l, 9., 14.), 0.);
    bench_bump(b, Q(-56., -15., -116.), Q(-20., 15., -34.), -17.);
    return (Mounts){.hold = hold, .sight = {true, "gun", {P(-2., 58.), P(12.4, 0.)}}, .muzzle = {"gun", P(l, 0.), 8.6}, .under = {0}, .side = {0}, .sling = {0}};
    #undef side
    #undef around
}

/// A pistol that is lit by a flint: a stock drawn out along a bow, its lock on the right side. The barrel's line is z = 0,
/// its closed end x = 0.
Mounts gun_flintlock(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 40. + 190. * g->length;
    const char *wood = (like(g->grip, "polymer") ? "Wood" : gun_hand(g));
    // ---- the stock: under the barrel to near its end, round over the wrist and down to a bulb
    double fore = l - 34.;
    GunRings k = RINGS(gun_ring(P(fore, -9.5), 6.4, 10.4, 2.6, 90.), gun_ring(P(fore * 0.55, -10.5), 8.4, 11.6, 2.6, 90.), gun_ring(P(40., -11.5), 11.5, 13.6, 2.7, 91.), gun_ring(P(4., -12.5), 14.6, 14.2, 2.8, 95.), gun_ring(P(-26., -16.5), 14.6, 12.8, 2.5, 108.), gun_ring(P(-50., -28.), 14.4, 12., 2.3, 128.), gun_ring(P(-67., -46.), 14.4, 12.4, 2.2, 146.), gun_ring(P(-78., -68.), 15.4, 13.2, 2.2, 158.), gun_ring(P(-86., -90.), 18.4, 15.2, 2.2, 164.), gun_ring(P(-90., -104.), 20.8, 17., 2.2, 167.));
    GunRings rings = gun_through(m, k, (b->fine.seg > 1 ? 7 : 4));
    Shape body = bench_loft(b, rings, P(3., 1.));
    Shape bed = bench_turned(b, PS(P(0., -7.), P(12.1, -7.), P(9.6, l), P(0., l)), Q(0., 0., 0.4), TO_AHEAD);
    Shape flat = bench_mill(b, QS(Q(-19., -6., 4.), Q(-13., -17., 7.), Q(40., -20., 6.), Q(53., -12., 4.), Q(44., -4.4, 4.), Q(-12., -3., 4.)), NONE, P(-40., -11.6), 0.);
    Shape open = bench_block(b, Q(-16., -30., 0.2), Q(l, 30., 40.), 0.);
    bench_rubbed(b, "gun", wood, 0.55f, gun_cut(m, body, SHAPES(bed, flat, open)));
    // ---- the barrel: eight-sided for its first third, a ring, then round and thinner to its mouth
    #define oct(x_, a_, e_) ({ double k_1 = (a_) * tan((DPI / 8.)); bench_drawn(b, QS(Q((a_), -k_1, 0.3), Q((a_), k_1, 0.3), Q(k_1, (a_), 0.3), Q(-k_1, (a_), 0.3), Q(-(a_), k_1, 0.3), Q(-(a_), -k_1, 0.3), Q(-k_1, -(a_), 0.3), Q(k_1, -(a_), 0.3)), NONE, (x_), (e_)); })
    double third = l * 0.36;
    Shape first = oct(P(-6., third), 11.4, 0.7);
    // Its tang is let into the wood behind it.
    Shape tang = gun_keep(m, bench_loft(b, EACH_OF(GunRings, r, rings, ring_out(r, 0.7)), P(0., 0.)), bench_flat(b, QS(Q(2., -5.6, 0.), Q(2., 5.6, 0.), Q(-44., 4.4, 3.5), Q(-51., 0., 1.), Q(-44., -4.4, 3.5)), NONE, P(-24., 30.), 0.));
    bench_rubbed(b, "gun", "Steel", 0.3f, first);
    bench_rubbed(b, "gun", "Steel", 0.4f, tang);
    bench_screw(b, "gun", Q(-32., 0., -3.2), TO_UP, 2.6, false, 90.);
    double bore = 6.6;
    if (like(g->barrel, "octagon")) {
        Shape rest = gun_cut(m, oct(P(third + 3., l), 10.2, 0.8), SHAPES(bench_turned(b, PS(P(0., l - 46.), P(bore, l - 46.), P(bore, l - 1.), P(bore + 1.4, l + 0.6), P(0., l + 0.6)), Q(0., 0., 0.), TO_AHEAD)));
        bench_rubbed(b, "gun", "Steel", 0.3f, rest);
    } else {
        Shape tube = bench_turned(b, PS(P(0., third - 2.), P(10.8, third - 2.), P(10.6, third + 6.), P(9.0, l - 16.), P(9.0, l - 11.), P(10.4, l - 8.), P(10.4, l - 2.), P(9.2, l), P(bore + 1., l - 0.4), P(bore, l - 1.6), P(bore, l - 46.), P(0., l - 46.)), Q(0., 0., 0.), TO_AHEAD);
        bench_rubbed(b, "gun", "Steel", 0.3f, tube);
    }
    Shape dark = bench_turned(b, PS(P(0., l - 46.4), P(bore - 0.05, l - 46.4), P(bore - 0.05, l - 45.6), P(0., l - 45.6)), Q(0., 0., 0.), TO_AHEAD);
    bench_add(b, "gun", "Dark", dark);
    Shape band = bench_turned(b, PS(P(10., third + 3.2), P(10., third - 2.), P(12.2, third - 1.4), P(12.6, third + 0.6), P(12.2, third + 2.6), P(10., third + 3.2)), Q(0., 0., 0.), TO_AHEAD);
    bench_rubbed(b, "gun", "Brass", 0.4f, band);
    Shape bead = bench_mill(b, QS(Q(l - 25., 8., 0.), Q(l - 14., 8., 0.), Q(l - 16., 13., 1.5), Q(l - 21., 12.4, 3.)), NONE, P(-1.3, 1.3), 0.5);
    bench_rubbed(b, "gun", "Brass", 0.6f, bead);
    // ---- brass: the cap over the bulb, the bow, the pipes of the rod, a nose, a shield over the wrist
    Ring end = AT(rings, rings.n - 1);
    Shape cap = bench_loft(b, RINGS(({ Ring z_ = ring_out(end, 0.6); z_.at = Q(end.at.c[0] + 1.2, 0., end.at.c[2] + 6.); z_; }), ({ Ring z_ = ring_out(end, 1.2); z_.at = Q(end.at.c[0] - 0.6, 0., end.at.c[2] - 2.); z_; }), ({ Ring z_ = end; z_.at = Q(end.at.c[0] - 1.8, 0., end.at.c[2] - 7.5); z_.length = 17.4; z_.broad = 14.4; z_; }), ({ Ring z_ = end; z_.at = Q(end.at.c[0] - 2.4, 0., end.at.c[2] - 10.5); z_.length = 9.; z_.broad = 8.; z_; })), P(0.7, 2.));
    bench_rubbed(b, "gun", "Brass", 0.8f, cap);
    Shape nose = bench_loft(b, RINGS(gun_ring(P(fore - 7., -9.3), 7., 11., 2.6, 90.), gun_ring(P(fore + 2., -9.3), 6.8, 10.8, 2.6, 90.)), P(0.5, 2.));
    bench_rubbed(b, "gun", "Brass", 0.6f, gun_cut(m, nose, SHAPES(bench_turned(b, PS(P(0., 0.), P(9.9, 0.), P(9.9, l), P(0., l)), Q(0., 0., 0.4), TO_AHEAD), bench_block(b, Q(0., -30., 0.4), Q(l, 30., 30.), 0.))));
    bench_rod_under(b, l, fore);
    bench_guard(b, "gun", "Brass", QS(Q(58., -20., 0.), Q(66., -21.6, 1.), Q(66., -26.6, 1.), Q(40., -29.5, 10.), Q(34., -50., 16.), Q(10., -56., 18.), Q(-12., -46., 14.), Q(-24., -32., 8.), Q(-44., -40., 3.), Q(-46., -36., 2.), Q(-28., -22., 12.)), QS(Q(31., -26.5, 5.), Q(29., -44., 13.), Q(9., -51.6, 15.), Q(-8., -43., 11.), Q(-13., -28., 6.)), 5.2);
    bench_trigger(b, "gun", P(6., -24.), 19., "thin");
    // ---- the lock on the right side
    double r = -12.2;
    Shape plate = bench_mill(b, QS(Q(-24., -9.5, 5.), Q(-14., -17.6, 7.), Q(38., -20.6, 6.), Q(55., -12.4, 3.), Q(44., -3.6, 5.), Q(30., -2., 4.), Q(-12., -2.2, 4.)), NONE, P(r - 3.2, r), 0.8);
    bench_rubbed(b, "gun", "Steel", 0.3f, plate);
    const struct { double a, b, c; } row1[] = { { -15., -9.6, 10. }, { 46., -11.6, 100. } };
    for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, z = row1[i_].b, t = row1[i_].c; bench_screw(b, "gun", Q(x, r - 3.0, z), TO_RIGHT, 2.7, false, t); }
    // The pan, its bridle, the spring below.
    Shape pan = gun_cut(m, bench_mill(b, QS(Q(22., -1., 1.), Q(41., -1., 1.), Q(38., -8., 3.), Q(27., -9., 3.)), NONE, P(r - 10., r - 2.), 1.), SHAPES(bench_turned(b, PS(P(0., -3.), P(3.4, -3.), P(4.6, 1.), P(0., 1.)), Q(31., r - 6., -1.), TO_UP)));
    bench_rubbed(b, "gun", "Brass", 0.4f, pan);
    Shape spring = bench_wire(b, QS(Q(44., r - 5.4, -8.6), Q(30., r - 5.4, -12.4), Q(20., r - 5.4, -13.6), Q(17., r - 5.4, -15.2), Q(20., r - 5.4, -16.8), Q(36., r - 5.4, -16.)), 1.3, false);
    bench_add(b, "gun", "Bright", spring);
    // The steel the flint strikes, on its own screw; it also covers the pan.
    bench_joint(b, "frizzen", "gun", Q(45., r - 5., -2.6));
    Shape steel = bench_mill(b, QS(Q(47., -5.6, 2.), Q(41., -5., 1.), Q(40., -1.2, 0.), Q(22.6, -0.8, 0.), Q(22.6, 1.8, 0.8), Q(28., 2.6, 5.), Q(27.4, 13., 9.), Q(21.6, 24., 1.4), Q(25.6, 25., 1.4), Q(32.4, 13., 9.), Q(34.6, 3.4, 5.), Q(48., 1., 2.5)), NONE, P(r - 9.6, r - 2.6), 0.6);
    bench_rubbed(b, "frizzen", "Bright", 0.7f, steel);
    bench_screw(b, "frizzen", Q(45.2, r - 9.4, -2.4), TO_RIGHT, 2.2, false, 60.);
    // The cock with a flint in its jaws, wrapped in leather.
    bench_joint(b, "hammer", "gun", Q(2., r - 4., -9.));
    Shape neck = bench_mill(b, QS(Q(-6., -13., 5.), Q(6., -15., 5.), Q(9., -6., 5.), Q(4., 3., 8.), Q(-3., 9., 8.), Q(2., 15.4, 4.), Q(13., 16.4, 1.), Q(13., 19.4, 1.), Q(-1., 19.8, 5.), Q(-10.6, 12., 8.), Q(-5., 2., 9.), Q(-8., -5., 6.)), NONE, P(r - 9., r - 3.4), 1.3);
    bench_rubbed(b, "hammer", "Steel", 0.7f, neck);
    Shape post = bench_mill(b, QS(Q(-4., 18., 0.), Q(1.4, 18., 0.), Q(1.0, 31., 1.), Q(-4.6, 35., 2.4), Q(-9.4, 33., 1.4), Q(-5., 29., 3.)), NONE, P(r - 8., r - 4.4), 0.8);
    bench_rubbed(b, "hammer", "Steel", 0.8f, post);
    Shape jaw = bench_mill(b, QS(Q(-1.6, 25.6, 0.8), Q(13., 25.0, 1.), Q(12.4, 28.2, 1.4), Q(-1.6, 28.8, 0.8)), NONE, P(r - 9.6, r - 2.8), 0.8);
    bench_rubbed(b, "hammer", "Steel", 0.5f, jaw);
    Shape vice = bench_turned(b, PS(P(0., 16.), P(1.7, 16.), P(1.7, 28.), P(3.2, 28.4), P(3.4, 30.4), P(2., 31.6), P(2.6, 33.4), P(1.8, 35.2), P(0., 35.8)), Q(6.2, r - 6.2, 0.), TO_UP);
    bench_rubbed(b, "hammer", "Bright", 0.7f, vice);
    Shape hide = bench_block(b, Q(2.6, r - 9.9, 19.0), Q(13.8, r - 2.5, 25.7), 1.2);
    bench_add(b, "hammer", "Strap", hide);
    Shape flint = bench_flat(b, QS(Q(4., r - 9.2, 0.), Q(20.4, r - 8.4, 0.), Q(21.4, r - 6., 0.), Q(20.6, r - 3.4, 0.), Q(4., r - 3.2, 0.)), NONE, P(20.8, 24.2), 1.1);
    bench_add(b, "hammer", "Dark", flint);
    bench_screw(b, "hammer", Q(1.6, r - 8.8, -7.6), TO_RIGHT, 3.6, false, 35.);
    // ---- the plate on the other side, with the two screws that go through
    Shape back = bench_mill(b, QS(Q(-16., -9.6, 4.), Q(-8., -15., 5.), Q(10., -12., 9.), Q(28., -15.4, 5.), Q(36., -9.6, 4.), Q(28., -4.6, 5.), Q(10., -8., 9.), Q(-8., -4.4, 5.)), NONE, P(12.4, 14.8), 0.8);
    bench_rubbed(b, "gun", "Brass", 0.4f, back);
    const struct { double a, b; } row2[] = { { -6., 15. }, { 27., 70. } };
    for (size_t i_ = 0; i_ < COUNT(row2); i_++) { double x = row2[i_].a, t = row2[i_].b; bench_screw(b, "gun", Q(x, 14.6, -9.8), TO_LEFT, 2.8, false, t); }
    D3 hold = Q(-60., 0., -40.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(40., 10., -16.));
    bench_point(b, "muzzle", "gun", Q(l, 0., 0.));
    bench_point(b, "eject", "gun", Q(31., r - 6., 2.));
    bench_bump(b, Q(-10., -22., -22.), Q(l, 14., 12.), 0.);
    bench_bump(b, Q(-92., -15., -112.), Q(-46., 15., -14.), -30.);
    return (Mounts){.hold = hold, .sight = {0}, .muzzle = {"gun", P(l, 0.), 10.}, .under = {0}, .side = {0}, .sling = {0}};
    #undef oct
}

/// The rod that rams a ball home, in its pipes under the barrel.
static void bench_rod_under(Bench *b, double l, double fore) {
    Mem *m = b->m;
    bench_joint(b, "rod", "gun", Q(l, 0., -15.5));
    Shape rod = bench_turned(b, PS(P(0., 40.), P(2.3, 40.), P(2.5, l - 14.), P(3.4, l - 12.), P(4., l - 5.), P(3.2, l - 3.), P(0., l - 3.)), Q(0., 0., -16.8), TO_AHEAD);
    bench_rubbed(b, "rod", "Wood", 0.4f, rod);
    Shape tip = bench_turned(b, PS(P(0., l - 5.4), P(4.2, l - 5.4), P(4.4, l - 1.), P(3.6, l), P(0., l)), Q(0., 0., -16.8), TO_AHEAD);
    bench_rubbed(b, "rod", "Brass", 0.5f, tip);
    FOR(double, x, fore * 0.42, fore * 0.86) {
        Shape pipe = bench_turned(b, PS(P(2.7, x - 7.), P(4.3, x - 7.), P(4.8, x - 6.), P(4.2, x - 4.6), P(4.2, x + 4.6), P(4.8, x + 6.), P(4.3, x + 7.), P(2.7, x + 7.), P(2.7, x - 7.)), Q(0., 0., -16.8), TO_AHEAD);
        bench_add(b, "gun", "Brass", pipe);
    }
}
