// The old single-action revolver of a western: a round barrel with the ejector's housing beside it, a frame that is shut all
// round its cylinder, a gate on the right to load by, and a grip that curves away behind it.
#include "forge/gun.h"

/// The cylinder's back is x = 0, the barrel's line z = 0.
Mounts gun_western(const Gun *g, Bench *b) {
    Mem *m = b->m;
    double l = 56. + 132. * g->length;
    double AXIS = -13.4;
    double HALF = 9.2;
    // ---- the frame, down to the line the grip meets it at
    D3s seam = QS(Q(-8., -44.5, 0.8), Q(-20., -33.5, 14.), Q(-33., -27.5, 0.8));
    // Square to the barrel ahead, drawn back below the pin and round to the foot; the strap over the cylinder thin.
    D3s outline = gun_concat(m, HOLES(QS(Q(58., 12.4, 3.4), Q(58., -20.6, 5.), Q(48., -37., 13.), Q(35., -41., 9.), Q(-1., -41., 5.)), seam, QS(Q(-21.5, -12., 16.), Q(-12.4, 4.6, 16.), Q(-5., 12.4, 6.))));
    Shape frame = bench_mill(b, outline, HOLES(QS(Q(-0.4, 8.4, 1.6), Q(42.9, 8.2, 1.6), Q(42.9, -34.9, 3.), Q(-0.4, -34.9, 3.))), P(-HALF, HALF), 1.1);
    // What stands over the cylinder is round and narrower than the sides under it.
    Shape crown = bench_drawn(b, QS(Q(-HALF - 1., -60., 0.), Q(HALF + 1., -60., 0.), Q(HALF + 1., 3.4, 0.), Q(7.4, 12.5, 4.6), Q(-7.4, 12.5, 4.6), Q(-HALF - 1., 3.4, 0.)), NONE, P(-60., 70.), 0.);
    Shape frame2 = gun_keep(m, frame, crown);
    #define dome(o_) gun_dome(m, 20.9 + (o_), 15. + (o_), -0.4)
    // The gate is a piece of the round shield behind the cylinder, on the right; it swings out and down.
    #define room(o_) bench_mill(b, QS(Q(-30., AXIS - 9. - (o_), 0.), Q(8., AXIS - 9. - (o_), 0.), Q(8., AXIS + 11. + (o_), 4.), Q(-10., AXIS + 11. + (o_), 7.), Q(-30., AXIS + 4. + (o_), 0.)), NONE, P(-40., -7.6 + (o_)), 0.)
    Shape shield = gun_cut(m, bench_turned(b, dome(0.), Q(0., 0., AXIS), TO_AHEAD), SHAPES(bench_block(b, Q(-20., -30., 3.4), Q(5., 30., 20.), 0.), room(0.22)));
    Shape slot = bench_block(b, Q(-60., -5.1, -17.), Q(-2.2, 5.1, 40.), 0.);
    Shape line = bench_block(b, Q(-12., -1.1, 11.9), Q(62., 1.1, 15.), 0.);
    bench_rubbed(b, "gun", "Alloy", 0.3f, gun_cut(m, gun_join(m, frame2, SHAPES(shield)), SHAPES(slot, line, room(0.22))));
    const struct { double a, b, c; } row1[] = { { 8., -38.4, 25. }, { 32., -38.4, 100. }, { -9., -26., 60. } };
    for (size_t i_ = 0; i_ < COUNT(row1); i_++) { double x = row1[i_].a, z = row1[i_].b, t = row1[i_].c; BOTH(s, to) { bench_screw(b, "gun", Q(x, HALF * s, z), to, 2.3, false, t * s); } }
    // What holds the pin the cylinder turns on.
    BOTH(s, to) { Shape p = bench_turned(b, PS(P(0., -0.5), P(2.6, -0.5), P(2.6, 0.5), P(2., 1.1), P(0., 1.1)), Q(51.5, HALF * s, AXIS), to); bench_rubbed(b, "gun", "Bright", 0.4f, p); }
    Shape pin = bench_turned(b, PS(P(0., 40.), P(3., 40.), P(3., 62.6), P(3.3, 62.9), P(3.3, 64.), P(3., 64.4), P(3.8, 65.), P(3.8, 69.4), P(3., 70.4), P(0., 70.4)), Q(0., 0., AXIS), TO_AHEAD);
    bench_rubbed(b, "gun", "Bright", 0.5f, pin);
    bench_joint(b, "gate", "gun", Q(-7., -13.5, AXIS - 9.));
    Shape gate = gun_keep(m, bench_turned(b, dome(0.5), Q(0., 0., AXIS), TO_AHEAD), room(0.));
    bench_rubbed(b, "gate", "Alloy", 0.6f, gate);
    Shape lip = bench_block(b, Q(-13., -20.4, AXIS + 0.6), Q(-8.6, -14., AXIS + 8.), 1.6);
    bench_rubbed(b, "gate", "Alloy", 0.8f, gun_swung(m, lip, Q(-10., -15., AXIS + 4.), 0, -14.));
    // ---- the barrel, a thin blade on it, and beside it below the tube the ejector runs in
    // It is screwed into the frame by a round end, and what one sees of it begins at the frame's face.
    bench_barrel(b, "gun", (Barrel){.from = 57.9, .to = l, .r = (like(g->barrel, "octagon") ? 8.1 : 9.), .bore = 5., .y = 0., .z = 0.}, g->barrel);
    Shape shank = bench_turned(b, PS(P(0., 45.), P(7.6, 45.), P(7.6, 58.6), P(0., 58.6)), Q(0., 0., 0.), TO_AHEAD);
    bench_add(b, "gun", "Barrel", shank);
    Shape blade = bench_mill(b, QS(Q(l - 19., 7.4, 0.), Q(l - 4., 7.4, 0.), Q(l - 4.6, 13.2, 2.4), Q(l - 8., 16.2, 4.), Q(l - 14., 12.8, 8.)), NONE, P(-1.1, 1.1), 0.35);
    bench_rubbed(b, "gun", "Barrel", 0.7f, blade);
    double e = 56. + least((l - 78.), 92.);
    double y = -8.6; double z = -8.6;
    Shape tube = bench_turned(b, PS(P(0., 54.4), P(3.6, 54.4), P(4.9, 55.8), P(4.9, e - 3.6), P(4.3, e - 1.4), P(2.8, e), P(0., e)), Q(0., y, z), TO_AHEAD);
    // The slot looks out and a little down.
    Shape way = gun_swung(m, bench_flat(b, QS(Q(68., -1.35, 1.3), Q(e - 6., -1.35, 1.3), Q(e - 6., 1.35, 1.3), Q(68., 1.35, 1.3)), NONE, P(1.2, 20.), 0.), Q(0., 0., 0.), 0, 112.);
    bench_rubbed(b, "gun", "Barrel", 0.45f, gun_cut(m, tube, SHAPES(gun_shift(m, way, Q(0., y, z)))));
    bench_screw(b, "gun", Q(e - 3.6, y - 3.9, z), TO_RIGHT, 1.7, false, 40.);
    bench_joint(b, "rod", "gun", Q(e - 9., y, z));
    Shape button = bench_turned(b, PS(P(0., e - 11.), P(4.3, e - 11.), P(4.8, e - 10.4), P(4.8, e - 8.4), P(4.3, e - 7.8), P(0., e - 7.8)), Q(0., y - 4.5, z - 1.8), TO_AHEAD);
    bench_rubbed(b, "rod", "Bright", 0.7f, button);
    // ---- the cylinder and what is in it
    bench_joint(b, "cylinder", "gun", Q(21., 0., AXIS));
    #define around(i_, r_, off_) ({ double turn1 = drad((60. * (double)((i_)) + (off_))), s_3 = sin(turn1), c_3 = cos(turn1); Q(0., s_3 * (r_), AXIS + c_3 * (r_)); })
    Shape drum = bench_turned_by(b, PS(P(0., 1.), P(19.6, 1.), P(20.6, 2.), P(20.6, 37.6), P(19.4, 40.4), P(18., 41.4), P(6.4, 41.4), P(6.4, 42.6), P(0., 42.6)), Q(0., 0., AXIS), TO_AHEAD, gun_multiple(most_of(bench_sides(b, 20.6), 36), 12));
    Shapes tools = MANY_OF(Shapes, 6, i, bench_turned(b, PS(P(0., -2.), P(5., -2.), P(5., 46.), P(0., 46.)), around(i, 13.4, 0.), TO_AHEAD));
    APPEND(tools, MANY_OF(Shapes, 6, i, bench_turned(b, PS(P(0., 14.6), P(2.4, 15.2), P(4.8, 17.6), P(5.8, 21.), P(5.8, 50.), P(0., 50.)), around(i, 23.8, 30.), TO_AHEAD)));
    APPEND(tools, MANY_OF(Shapes, 6, i, gun_swung(m, bench_block(b, Q(5.6, -1.7, AXIS + 19.4), Q(10.4, 1.7, AXIS + 24.), 0.), Q(0., 0., AXIS), 0, 60. * (double)i + 12.)));
    bench_rubbed(b, "cylinder", "Steel", 0.5f, gun_cut(m, drum, tools));
    for (size_t i = 0; i < 6; i++) {
        Shape shell = bench_turned(b, PS(P(0., 0.35), P(1.9, 0.35), P(2.1, 0.1), P(5.5, 0.1), P(5.8, 0.4), P(5.8, 1.3), P(4.9, 1.5), P(4.9, 31.), P(4.6, 34.), P(3.2, 37.), P(0., 38.2)), around(i, 13.4, 0.), TO_AHEAD);
        bench_add(b, "cylinder", "Brass", shell);
    }
    // ---- brass: the bow with the plate it is screwed on by, the straps; wood let in between them
    Shape foot = bench_mill(b, QS(Q(34.6, -40.2, 0.), Q(35.4, -43.2, 1.), Q(1., -43.4, 6.), Q(-9., -47., 1.), Q(-7.4, -40.6, 0.)), NONE, P(-HALF + 0.2, HALF - 0.2), 0.8);
    bench_rubbed(b, "gun", "Brass", 0.35f, foot);
    bench_guard(b, "gun", "Brass", QS(Q(38., -37.6, 0.), Q(38.8, -53., 9.), Q(32.6, -65., 14.), Q(17., -69.6, 17.), Q(0., -64., 15.), Q(-9., -52., 7.), Q(-13., -40., 0.)), QS(Q(33.4, -44., 0.), Q(34.2, -53., 8.), Q(29.2, -62., 12.), Q(17., -66.2, 15.), Q(3.4, -61., 13.), Q(-4., -51., 7.), Q(-5., -44., 0.)), 4.2);
    GunRings k = RINGS(gun_ring(P(-13., -25.), 13.4, 9.6, 2.7, -42.), gun_ring(P(-21.5, -36.), 13.4, 10.2, 2.5, -40.), gun_ring(P(-28.5, -47.5), 13., 11.8, 2.4, -37.), gun_ring(P(-38., -64.), 13.4, 14., 2.4, -30.), gun_ring(P(-45.5, -81.), 15., 15.4, 2.4, -17.), gun_ring(P(-47.6, -96.), 18.2, 15.8, 2.4, -3.), gun_ring(P(-45.6, -105.), 21.4, 14.8, 2.4, 5.));
    GunRings rings = gun_through(m, k, (b->fine.seg > 1 ? 7 : 3));
    bench_inlet(b, "gun", gun_hand(g), "Brass", 0.75f, rings, seam, 4.8);
    BOTH(s, to) { bench_screw(b, "gun", Q(-44.5, s * 15.1, -80.), to, 2.6, false, 20.); }
    bench_trigger(b, "gun", P(15., -41.), 21., "curved");
    bench_joint(b, "hammer", "gun", Q(-9., 0., -26.));
    Shape h = bench_mill(b, QS(Q(-15., -29., 4.), Q(-5., -29., 4.), Q(-3., -12., 6.), Q(-1.6, -2., 0.8), Q(-1.6, 5.4, 0.8), Q(-4., 9.4, 3.), Q(-12., 10.4, 8.), Q(-25., 14., 1.4), Q(-26., 10.2, 1.4), Q(-22., 6.6, 7.), Q(-20.4, -2., 10.), Q(-20., -13., 9.)), NONE, P(-4.4, 4.4), 0.9);
    // The spur swells out of it to both sides, bends down a little at its tip, and is cut across for the thumb.
    size_t per = (b->fine.seg > 1 ? 6 : 3);
    Shape spur = bench_loft(b, gun_through(m, RINGS(gun_ring(P(-10.6, 7.1), 3.1, 3., 2.6, 81.), gun_ring(P(-18.5, 10.4), 3., 5.4, 2.6, 74.), gun_ring(P(-25., 12.2), 2.3, 6.4, 2.7, 78.), gun_ring(P(-30.6, 13.), 1.8, 5.4, 2.7, 92.), gun_ring(P(-34., 12.6), 1.2, 3.4, 2.4, 100.)), per), P(0., 0.8));
    Shapes lines = MANY_OF(Shapes, 7, i, gun_swung(m, bench_block(b, Q(-32.6 + (double)i * 1.6, -8., 14.1), Q(-32. + (double)i * 1.6, 8., 22.), 0.), Q(-28., 0., 14.), 1, 4.));
    bench_rubbed(b, "hammer", "Bright", 0.6f, h);
    bench_rubbed(b, "hammer", "Bright", 0.6f, (b->fine.seg > 1 ? gun_cut(m, spur, lines) : spur));
    bench_stamp(b, "gun", "Mark", "41873", P(26., -39.2), HALF, 1.9);
    // ---- its places
    D3 hold = Q(-38., 0., -70.);
    bench_point(b, "grip_main", "gun", hold);
    bench_point(b, "grip_off", "gun", Q(-30., 14., -76.));
    bench_point(b, "muzzle", "gun", Q(l, 0., 0.));
    bench_point(b, "eject", "gun", Q(-2., -14., AXIS));
    bench_bump(b, Q(-22., -20., -42.), Q(58., 20., 12.), 0.);
    bench_bump(b, Q(58., -13., -14.), Q(l, 9., 14.), 0.);
    bench_bump(b, Q(-62., -15., -116.), Q(-24., 15., -34.), -14.);
    return (Mounts){.hold = hold, .sight = {0}, .muzzle = {"gun", P(l, 0.), 8.1}, .under = {0}, .side = {0}, .sling = {0}};
    #undef dome
    #undef room
    #undef around
}
