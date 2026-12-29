// What goes on a gun, and where: sights, a can on the mouth, a grip ahead, a light, two legs, a strap.
#include "forge/gun.h"

static void bench_clamp(Bench *b, const char *bone, double x, double z, double up, double r);

static const char *const TAKES[][8] = {{"reddot", "silencer", "torch", "longmag"}, {"scope", "reddot"}, {"scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"}, {"reddot", "sling"}, {"reddot", "sling", "longmag"},
    {"scope", "reddot", "silencer", "torch", "sling", "longmag"}, {"scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"}, {"scope", "reddot", "foregrip", "torch", "sling", "longmag"}};
size_t gun_takes(const char *kind, const char *const **out) {
    static const char *const KINDS[] = {"pistol", "revolver", "rifle", "shotgun", "pump", "smg", "sniper", "scifi"};
    for (size_t i = 0; i < COUNT(KINDS); i++) if (like(kind, KINDS[i])) { size_t n = 0; while (n < 8 && TAKES[i][n]) n++; *out = TAKES[i]; return n; }
    return 0;
}
bool gun_has(const Gun *g, const char *what) { for (size_t i = 0; i < g->fits; i++) if (like(SPOT(g->fit, i), what)) return true; return false; }

/// Where a thing can go on is there with or without it, so a game can put its own there.
void gun_points(const Mounts *on, Bench *b) {
    if (on->sight.is) bench_point(b, "mount_sight", on->sight.bone, Q((on->sight.at[0].c[0] + on->sight.at[0].c[1]) / 2., on->sight.at[1].c[1], on->sight.at[1].c[0]));
    bench_point(b, "mount_muzzle", on->muzzle.bone, Q(on->muzzle.at.c[0], 0., on->muzzle.at.c[1]));
    if (on->under.is) bench_point(b, "mount_under", on->under.bone, Q(on->under.at.c[0], 0., on->under.at.c[1]));
    if (on->side.is) bench_point(b, "mount_side", on->side.bone, on->side.at);
    if (on->sling.is) { bench_point(b, "sling_front", "gun", on->sling.at[0]); bench_point(b, "sling_back", "gun", on->sling.at[1]); }
}

/// Two rings on the rail, a tube with a bell at each end, drums to set it by, glass one looks into.
static void bench_scope(Bench *b, const char *bone, D2 x, double z, bool large) {
    Mem *m = b->m;
    double k = (large ? 1.16 : 1.);
    double mid = (x.c[0] + x.c[1]) / 2. - (large ? 6. : 0.);
    double room = least((x.c[1] - x.c[0]), 150.) * 0.36;
    double r = 12.7 * k;
    double bell = (large ? 27. : 20.);
    double up = z + most(bell, 18. * k) + (large ? 3. : 5.);
    double a = mid - 98. * k; double e = mid + (large ? 150. : 114.);
    D3 at = Q(0., 0., up);
    D2s tube = PS(P(0., a + 5.), P(15.4 * k, a + 5.), P(15.8 * k, a + 0.8), P(16.4 * k, a), P(18.4 * k, a + 0.6), P(18.6 * k, a + 8.), P(17.6 * k, a + 10.), P(17.6 * k, a + 32.), P(18.2 * k, a + 34.), P(18.2 * k, a + 46.), P(r + 1., a + 56.), P(r, a + 58.), P(r, mid - 21. * k), P(r + 2.4, mid - 19. * k), P(r + 2.4, mid + 19. * k), P(r, mid + 21. * k), P(r, e - 62.), P(bell - 1.4, e - 34.), P(bell, e - 30.), P(bell, e - 7.), P(bell + 0.9, e - 6.), P(bell + 0.9, e - 0.8), P(bell, e), P(bell - 2.4, e), P(bell - 3., e - 10.), P(0., e - 10.));
    Shape body = bench_turned_by(b, tube, at, TO_AHEAD, least_of(bench_sides(b, bell), (b->fine.seg > 1 ? 72 : 26)));
    bench_rubbed(b, bone, "Gear", 0.35f, body);
    // The ring one turns to come closer, ridged.
    Shape grip = gun_shift(m, bench_knurl(b, Q(0., 0., 0.), TO_AHEAD, 19.2 * k, 9.6, (b->fine.seg > 1 ? 36 : 18), 1.1), Q(a + 35.2, 0., up));
    bench_rubbed(b, bone, "Gear", 0.5f, grip);
    size_t around = (b->fine.seg > 1 ? 64 : 20);
    Shape back = bench_turned_by(b, PS(P(0., a + 2.6), P(8. * k, a + 3.), P(15.5 * k, a + 4.6), P(15.5 * k, a + 5.6), P(0., a + 5.6)), at, TO_AHEAD, around);
    bench_add(b, bone, "Glass", back);
    Shape front = bench_turned_by(b, PS(P(0., e - 10.4), P(bell - 2.9, e - 10.4), P(bell - 2.9, e - 8.), P(bell * 0.5, e - 5.6), P(0., e - 5.)), at, TO_AHEAD, around);
    bench_add(b, bone, "Glass", front);
    // Drums above and on the right, with their caps; one on the left for the depth.
    const struct { To a; double b; } row1[] = { { TO_UP, 17. }, { TO_RIGHT, 15. }, { TO_LEFT, 11. } };
    for (size_t i_ = 0; i_ < COUNT(row1); i_++) { To to = row1[i_].a; double h = row1[i_].b;
        Shape base = bench_turned(b, PS(P(0., 3.), P(9.6 * k, 3.), P(9.6 * k, r + 3.4), P(8.8 * k, r + 4.), P(8.8 * k, r + 5.6), P(0., r + 5.6)), Q(mid, 0., up), to);
        bench_rubbed(b, bone, "Gear", 0.4f, base);
        #define out(d_) (to == TO_UP ? Q(mid, 0., up + (d_)) : to == TO_RIGHT ? Q(mid, -(d_), up) : Q(mid, (d_), up))
        Shape teeth = bench_knurl(b, out(r + 5.2), to, 9.6 * k, h - 6.6, (b->fine.seg > 1 ? 28 : 16), 0.8);
        bench_rubbed(b, bone, "Gear", 0.5f, teeth);
        Shape cap = bench_turned(b, PS(P(0., 0.), P(8.9 * k, 0.), P(8.2 * k, 1.2), P(0., 1.2)), out(r + h - 1.6), to);
        bench_rubbed(b, bone, "Gear", 0.5f, cap);
    }
    // Each ring on the bare tube: clear of the drums, and of what is thicker than the ring at either end.
    bench_clamp(b, bone, mid - most(least(room, 98. * k - 67.), 30.), z, up, r);
    bench_clamp(b, bone, mid + most(least(room, e - mid - 71.), 30.), z, up, r);
    bench_point(b, "aim", bone, Q(a - 60., 0., up));
    #undef out
}

/// A ring that holds a tube over the rail: a split band, screws at its split, a foot with a nut.
static void bench_clamp(Bench *b, const char *bone, double x, double z, double up, double r) {
    Mem *m = b->m;
    double o = r + 3.4;
    double w = 8.;
    D3s band = QS(Q(-o, up, 3.), Q(-o * 0.72, up + o * 0.72, 5.), Q(0., up + o, 6.), Q(o * 0.72, up + o * 0.72, 5.), Q(o, up, 3.), Q(o * 0.8, up - o * 0.7, 5.), Q(10.6, z + 5., 2.), Q(12.6, z + 2., 1.), Q(12.6, z - 4.6, 1.), Q(9.4, z - 6.4, 1.), Q(9.4, z + 0.2, 0.), Q(-9.4, z + 0.2, 0.), Q(-9.4, z - 6.4, 1.), Q(-12.6, z - 4.6, 1.), Q(-12.6, z + 2., 1.), Q(-10.6, z + 5., 2.), Q(-o * 0.8, up - o * 0.7, 5.));
    // From afar its small corners are the easing alone.
    D3s band2 = EACH_OF(D3s, q1_, band, Q(q1_.c[0], q1_.c[1], (b->fine.seg > 1 || q1_.c[2] > 2. ? q1_.c[2] : 0.)));
    Shape hold = bench_drawn(b, band2, NONE, P(x - w, x + w), 0.8);
    Shapes ears = EACH_OF(Shapes, s, REALS(1., -1.), bench_block(b, Q(x - w, s * r, up - 3.6), Q(x + w, s * (o + 5.), up + 3.6), 0.));
    Shapes split = EACH_OF(Shapes, s, REALS(1., -1.), bench_block(b, Q(x - 20., s * (r - 0.2), up - 0.4), Q(x + 20., s * 60., up + 0.4), 0.));
    Shape bore = bench_turned_by(b, PS(P(0., x - 20.), P(r - 0.05, x - 20.), P(r - 0.05, x + 20.), P(0., x + 20.)), Q(0., 0., up), TO_AHEAD, (b->fine.seg > 1 ? 48 : 16));
    bench_rubbed(b, bone, "Gear", 0.3f, gun_cut(m, gun_cut(m, gun_join(m, hold, ears), SHAPES(bore)), split));
    FOR(double, s, 1., -1.) { bench_screw(b, bone, Q(x, s * (o + 2.2), up + 3.6), TO_UP, 2.3, true, 0.); }
    Shape nut = bench_prism(b, Q(x, -12.4, z - 1.6), TO_RIGHT, 4.2, 4., 6);
    bench_rubbed(b, bone, "Bright", 0.5f, nut);
}

/// A frame with a pane and a lit dot in it; `small`: one that sits on a slide.
static void bench_reddot(Bench *b, const char *bone, D2 x, double z, bool small) {
    Mem *m = b->m;
    double mid = (small ? x.c[0] + (x.c[1] - x.c[0]) * 0.36 : (x.c[0] + x.c[1]) / 2.);
    double w = (small ? 13. : 17.); double h = (small ? 25. : 35.); double base = (small ? 5. : 9.); double back = (small ? 21. : 26.);
    Shape foot = bench_mill(b, QS(Q(mid - back, z - 0.6, 0.), Q(mid + 17., z - 0.6, 0.), Q(mid + 17., z + base - 1., 2.), Q(mid + 14., z + base, 2.), Q(mid - back + 4., z + base, 2.4), Q(mid - back, z + base * 0.55, 0.8)), NONE, P(-w, w), (small ? 0.8 : 1.2));
    bench_rubbed(b, bone, "Gear", 0.4f, foot);
    double top = z + base + h;
    // The frame round the lens, an arch with thin walls; seen from the side it is drawn in from behind.
    double a = mid - 2.; double e = mid + (small ? 11. : 15.);
    double wall = (small ? 1.7 : 2.3);
    #define arch(o_, r_) QS(Q(-w + (o_), z + base - 3. + ((o_) > 0. ? 4.4 : 0.), ((o_) > 0. ? 2. : 0.)), Q(w - (o_), z + base - 3. + ((o_) > 0. ? 4.4 : 0.), ((o_) > 0. ? 2. : 0.)), Q(w - (o_), top - (o_), (r_)), Q(-w + (o_), top - (o_), (r_)))
    // It is looked through, a hand from the eye: rounder than the rest.
    Bench near = *b; if (b->fine.loft == 24) { near.fine.turn = 9.; near.fine.off = 0.03; }
    Shape hood = bench_drawn(&near, arch(0., w * 0.62), HOLES(arch(wall, w * 0.62 - wall)), P(a, e), (small ? 0.5 : 0.8));
    Shape behind = bench_mill(b, QS(Q(a - 2., z + base + h * 0.30, 0.), Q(a + 5., top + 2., 0.), Q(a - 2., top + 2., 0.)), NONE, P(-60., 60.), 0.);
    // Its nose leans back a little to the top in one plane.
    Shape ahead = bench_mill(b, QS(Q(e + 2., z + base + h * 0.30, 0.), Q(e + 2., top + 2., 0.), Q(e - 4., top + 2., 0.), Q(e, z + base + h * 0.30, 0.)), NONE, P(-60., 60.), 0.);
    bench_rubbed(b, bone, "Gear", 0.5f, gun_cut(m, hood, SHAPES(behind, ahead)));
    // A wing each side carries it down to the foot.
    FOR(double, s, 1., -1.) {
        Shape wing = bench_mill(b, QS(Q(a - 13., z + base - 2., 0.), Q(a + 4., z + base - 2., 0.), Q(a + 4., z + base + h * 0.62, 0.), Q(a + 1.6, z + base + h * 0.62, 1.), Q(a - 3., z + base + h * 0.22, 6.), Q(a - 13., z + base + 0.6, 3.)), NONE, (s > 0. ? P(w - wall, w - 0.1) : P(-w + 0.1, -w + wall)), 0.5);
        bench_rubbed(b, bone, "Gear", 0.4f, wing);
    }
    // The lens, tilted a little so that it throws the lamp's light back to the eye and nothing else.
    D3s lens = arch(wall - 0.3, w * 0.62 - wall + 0.3);
    Shape pane = bench_drawn(&near, lens, NONE, P(mid + 5.6, mid + 7.4), 0.25);
    bench_add(b, bone, "Glass", pane);
    double eye = z + base + h * 0.50;
    Shape dot_ = bench_turned_by(b, PS(P(0., 0.), P(0.75, 0.), P(0.75, 0.3), P(0., 0.3)), Q(mid + 5.5, 0., eye), TO_BACK, 12);
    bench_add(b, bone, "Dot", dot_);
    // What the light comes out of: a hump with a dark slot that looks at the lens.
    Shape lamp = bench_mill(b, QS(Q(mid - back + 6., z + base - 1., 0.), Q(mid - back + 17., z + base - 1., 0.), Q(mid - back + 17., z + base + 3.4, 0.8), Q(mid - back + 13., z + base + 3.8, 1.6), Q(mid - back + 6., z + base + 0.8, 0.6)), NONE, P(-4.4, 4.4), 0.5);
    bench_rubbed(b, bone, "Gear", 0.4f, lamp);
    Shape slot = bench_block(b, Q(mid - back + 16.6, -2.4, z + base + 0.6), Q(mid - back + 17.1, 2.4, z + base + 2.4), 0.);
    bench_add(b, bone, "Dark", slot);
    // Where it is set: a slotted screw above, one on the right.
    Shape screw = bench_turned(b, PS(P(0., -0.5), P(2.4, -0.5), P(2.4, 0.2), P(2., 0.5), P(0., 0.5)), Q(mid - back + 10., w - 5., z + base), TO_UP);
    bench_rubbed(b, bone, "Bright", 0.4f, gun_cut(m, screw, SHAPES(bench_block(b, Q(mid - back + 6., w - 5.3, z + base + 0.1), Q(mid - back + 14., w - 4.7, z + base + 2.), 0.))));
    FOR(double, s, 1., -1.) {
        Shape key = bench_turned(b, PS(P(0., 0.), P(3.2, 0.), P(3.2, 1.2), P(2.6, 1.7), P(0., 1.7)), Q(mid - back * 0.42, s * (w - 0.2), z + base * 0.5), (s > 0. ? TO_LEFT : TO_RIGHT));
        bench_rubbed(b, bone, "Rubber", 0.6f, key);
    }
    if (!small) {
        Shape jaw = bench_drawn(b, QS(Q(-12.6, z + 1., 1.), Q(-12.6, z - 4.6, 1.), Q(-9.6, z - 6., 0.6), Q(-9.6, z + 1., 0.)), NONE, P(mid - 18., mid + 12.), 0.6);
        Shape twin = gun_other(m, jaw);
        bench_rubbed(b, bone, "Gear", 0.4f, jaw);
        bench_rubbed(b, bone, "Gear", 0.4f, twin);
        FOR(double, d, -12., 6.) { Shape nut = bench_prism(b, Q(mid + d, -12., z - 1.8), TO_RIGHT, 4., 4.4, 6); bench_rubbed(b, bone, "Bright", 0.5f, nut); }
    }
    bench_point(b, "aim", bone, Q(mid - 160., 0., eye));
    #undef arch
}

/// A long can on the mouth, ridged where it is screwed on. Says how far ahead it ends.
static double bench_silencer(Bench *b, const char *bone, double x, double z, double r, double length) {
    Mem *m = b->m;
    double o = within((r * 1.75), 14., 20.);
    double a = x - 9.; double e = x + length;
    Shape can = bench_turned(b, PS(P(0., a), P(r + 2.2, a), P(r + 3., a + 0.8), P(r + 3., a + 5.), P(o - 1.2, a + 7.), P(o, a + 8.2), P(o, a + 34.), P(o - 0.9, a + 34.8), P(o - 0.9, a + 37.2), P(o, a + 38.), P(o, e - 9.), P(o - 0.9, e - 8.2), P(o - 0.9, e - 6.8), P(o, e - 6.), P(o, e - 1.6), P(o - 1.6, e), P(7.4, e), P(6., e - 1.6), P(6., e - 26.), P(0., e - 26.)), Q(0., 0., z), TO_AHEAD);
    bench_rubbed(b, bone, "Gear", 0.35f, can);
    Shape teeth = bench_knurl(b, Q(a + 11., 0., z), TO_AHEAD, o + 0.7, 20., (b->fine.seg > 1 ? 40 : 22), 0.9);
    bench_rubbed(b, bone, "Gear", 0.5f, teeth);
    Shape dark = bench_turned(b, PS(P(0., e - 26.4), P(5.95, e - 26.4), P(5.95, e - 25.6), P(0., e - 25.6)), Q(0., 0., z), TO_AHEAD);
    bench_add(b, bone, "Dark", dark);
    return e;
}

/// A short grip that stands under the fore-end on a piece of rail.
static void bench_foregrip(Bench *b, const Gun *g, const char *bone, double x, double z) {
    Mem *m = b->m;
    bench_rail(b, bone, "Gear", P(x - 26., x + 26.), P(0., z + 1.), TO_DOWN);
    double z2 = z - 6.6;
    Shape shoe = bench_mill(b, QS(Q(x - 19., z2 + 4., 1.), Q(x + 19., z2 + 4., 1.), Q(x + 18.4, z2 - 1.6, 2.4), Q(x + 14.4, z2 - 10., 7.), Q(x - 14.4, z2 - 10., 7.), Q(x - 18.4, z2 - 1.6, 2.4)), NONE, P(-13., 13.), 1.8);
    Shape slot = bench_drawn(b, QS(Q(-10.7, z2 + 0.6, 0.), Q(10.7, z2 + 0.6, 0.), Q(10.7, z2 + 9., 0.), Q(-10.7, z2 + 9., 0.)), NONE, P(x - 60., x + 60.), 0.);
    bench_rubbed(b, bone, "Polymer", 0.5f, gun_cut(m, shoe, SHAPES(slot)));
    GunRings k = RINGS(gun_ring(P(x, z2 - 6.), 14.6, 12.6, 2.4, 0.), gun_ring(P(x + 1., z2 - 22.), 13., 12.6, 2.3, 0.), gun_ring(P(x + 1.4, z2 - 46.), 14.8, 14., 2.3, 0.), gun_ring(P(x + 1., z2 - 68.), 14., 13.2, 2.3, 0.), gun_ring(P(x, z2 - 80.), 15., 14., 2.3, 0.));
    // Grooved right round, six times, for the fingers.
    GunRings smooth = gun_through(m, k, 6);
    #define on(a_, b1_) (a_) + ((b1_) - (a_)) * t_1
    #define at(d_) ({ size_t i_1 = ({ size_t w_ = 0; while (w_ < smooth.n && !(AT(smooth, w_).at.c[2] <= (d_))) w_++; most_of(w_ < smooth.n ? w_ : smooth.n - 1, 1); }); Ring p_1 = AT(smooth, i_1 - 1); Ring q_1 = AT(smooth, i_1); double t_1 = (p_1.at.c[2] - (d_)) / (p_1.at.c[2] - q_1.at.c[2]);  (Ring){.at = Q(on(p_1.at.c[0], q_1.at.c[0]), 0., (d_)), .length = on(p_1.length, q_1.length), .broad = on(p_1.broad, q_1.broad), .square = on(p_1.square, q_1.square), .lean = 0., .egg = 0.}; })
    GunRings rings = RINGS(AT(k, 0), at(z2 - 15.), at(z2 - 22.));
    for (size_t i = 0; i < 6; i++) { double d = z2 - 24. - (double)i * 8.4; APPEND(rings, RINGS(at(d), ring_out(at(d - 0.5), -1.1), ring_out(at(d - 1.9), -1.1), at(d - 2.4))); }
    PUSH(m, rings, AT(k, 4));
    Shape body = bench_loft(b, rings, P(0., 3.));
    bench_rubbed(b, bone, (like(g->grip, "wood") ? "Wood" : "Rubber"), 0.8f, body);
    { size_t n = 0; for (size_t i = 0; i < b->points.n; i++) if (!like(b->points.p[i].name, "grip_off")) b->points.p[n++] = b->points.p[i]; b->points.n = n; }
    bench_point(b, "grip_off", bone, Q(x + 1., 0., z2 - 46.));
    #undef on
    #undef at
}

/// A light in a clamp: on the side, or under a pistol's nose.
static void bench_torch(Bench *b, const char *bone, D3 at) {
    Mem *m = b->m;
    bool under = at.c[1] == 0.;
    double r = 10.4; double length = 74.;
    D3 c = (under ? Q(at.c[0], 0., at.c[2] - r - 3.4) : Q(at.c[0], at.c[1] + r + 4., at.c[2]));
    double a = c.c[0] - length * 0.5;
    double e = c.c[0] + length * 0.5;
    D3 o = Q(0., c.c[1], c.c[2]);
    D2s prof = PS(P(0., a), P(r - 2.2, a), P(r - 1.2, a + 1.), P(r - 1.2, a + 9.), P(r, a + 10.));
    for (size_t i = 0; i < 3; i++) { double x = a + 15. + (double)i * 5.; APPEND(prof, PS(P(r, x), P(r - 0.9, x + 0.4), P(r - 0.9, x + 1.8), P(r, x + 2.2))); }
    APPEND(prof, PS(P(r, e - 22.), P(r + 3.4, e - 14.), P(r + 3.4, e - 1.2), P(r + 2.4, e), P(r + 1.2, e), P(r * 0.5, e - 9.), P(0., e - 9.)));
    Shape body = bench_turned(b, prof, o, TO_AHEAD);
    Shapes t = MANY_OF(Shapes, 6, i, gun_swung(m, bench_block(b, Q(e - 9., c.c[1] - 2., c.c[2] + r + 2.4), Q(e + 1., c.c[1] + 2., c.c[2] + r + 6.), 0.), o, 0, (double)i * 60.));
    bench_rubbed(b, bone, "Gear", 0.4f, gun_cut(m, body, t));
    Shape glass = bench_turned(b, PS(P(0., e - 3.4), P(r + 1.6, e - 3.4), P(r + 1.6, e - 2.2), P(r * 0.6, e - 1.4), P(0., e - 1.1)), o, TO_AHEAD);
    bench_add(b, bone, "Glass", glass);
    Shape lamp = bench_turned(b, PS(P(0., e - 9.4), P(2.6, e - 9.4), P(2.4, e - 7.4), P(0., e - 6.6)), o, TO_AHEAD);
    bench_add(b, bone, "Mark", lamp);
    Shape press = bench_turned(b, PS(P(0., a + 0.4), P(5., a + 0.4), P(5., a - 1.6), P(4., a - 2.6), P(0., a - 2.6)), o, TO_AHEAD);
    bench_rubbed(b, bone, "Rubber", 0.6f, press);
    // Its clamp.
    double on2 = c.c[0] - 6.;
    Shape band = (under ? bench_drawn(b, QS(Q(-r - 2.4, c.c[2] - 3., 4.), Q(r + 2.4, c.c[2] - 3., 4.), Q(r + 2.4, at.c[2] + 6., 1.), Q(-r - 2.4, at.c[2] + 6., 1.)), NONE, P(on2 - 13., on2 + 13.), 1.) : bench_drawn(b, QS(Q(at.c[1] - 1.5, c.c[2] - 9., 1.), Q(c.c[1] + 2., c.c[2] - r - 2.6, 4.), Q(c.c[1] + 2., c.c[2] + r + 2.6, 4.), Q(at.c[1] - 1.5, c.c[2] + 9., 1.)), NONE, P(on2 - 10., on2 + 10.), 1.));
    Shape hole = bench_turned(b, PS(P(0., on2 - 40.), P(r - 0.05, on2 - 40.), P(r - 0.05, on2 + 40.), P(0., on2 + 40.)), o, TO_AHEAD);
    Shapes t2 = SHAPES(hole);
    if (under) { PUSH(m, t2, bench_block(b, Q(on2 - 40., -11.7, at.c[2] - 0.2), Q(on2 + 40., 11.7, at.c[2] + 20.), 0.)); }
    bench_rubbed(b, bone, "Polymer", 0.4f, gun_cut(m, band, t2));
    FOR(double, d, -6., 6.) { if (under) { bench_screw(b, bone, Q(on2 + d, r + 2.3, at.c[2] + 2.), TO_LEFT, 2.2, true, 0.); } else { bench_screw(b, bone, Q(on2 + d, c.c[1] - 3., c.c[2] + r + 2.), TO_UP, 2.2, true, 0.); } }
}

/// Two legs on a yoke, let down.
void bench_bipod(Bench *b, D3 at) {
    Mem *m = b->m;
    bench_joint(b, "bipod", "gun", at);
    double x = at.c[0], z = at.c[2];
    Shape yoke = bench_mill(b, QS(Q(x - 15., z + 3., 2.), Q(x + 15., z + 3., 2.), Q(x + 15., z - 7., 3.), Q(x + 8., z - 15., 4.), Q(x - 8., z - 15., 4.), Q(x - 15., z - 7., 3.)), NONE, P(-17., 17.), 1.8);
    bench_rubbed(b, "bipod", "Gear", 0.4f, yoke);
    FOR(double, s, 1., -1.) {
        #define set(b1_) gun_swung(m, (b1_), Q(x, s * 14., z - 8.), 0, s * 22.)
        Shape hub = bench_rod(b, Q(x - 8., s * 14., z - 8.), TO_AHEAD, 6.4, 16., 1.2);
        bench_rubbed(b, "bipod", "Gear", 0.4f, hub);
        Shape leg = bench_turned(b, PS(P(0., 0.), P(6.2, 0.), P(6.2, 88.), P(7.2, 89.), P(7.2, 99.), P(6.4, 100.), P(4.2, 100.), P(4.2, 168.), P(0., 168.)), Q(x, s * 14., z - 8.), TO_DOWN);
        Shapes length = MANY_OF(Shapes, 2, i, bench_block(b, Q(x - 1.4, s * 14. - 12. + (double)i * 17.4, z - 84.), Q(x + 1.4, s * 14. - 5.4 + (double)i * 17.4, z - 24.), 0.));
        bench_rubbed(b, "bipod", "Gear", 0.4f, set(gun_cut(m, leg, length)));
        Shape foot = bench_turned(b, PS(P(0., 163.), P(5.4, 163.), P(7.4, 172.), P(7.4, 178.), P(5.6, 181.), P(0., 181.)), Q(x, s * 14., z - 8.), TO_DOWN);
        bench_rubbed(b, "bipod", "Rubber", 0.6f, set(foot));
    }
    #undef set
}

/// A strap that hangs from a loop ahead to one behind, on the left of what stands under the gun.
static void bench_sling(Bench *b, const D3 ends[2]) {
    Mem *m = b->m;
    double length = fabs((ends[0].c[0] - ends[1].c[0]));
    size_t n = (b->fine.seg > 1 ? 40 : 18);
    double sag = length * 0.20;
    EACH(D3, p, QS(ends[0], ends[1])) {
        Shape loop_ = bench_wire(b, QS(Q(p.c[0], p.c[1] - 14., p.c[2] - 11.), Q(p.c[0], p.c[1] + 14., p.c[2] - 11.), Q(p.c[0], p.c[1] + 11., p.c[2] - 3.), Q(p.c[0], p.c[1] + 3., p.c[2] + 2.), Q(p.c[0], p.c[1] - 3., p.c[2] + 2.), Q(p.c[0], p.c[1] - 11., p.c[2] - 3.)), 1.5, true);
        bench_rubbed(b, "gun", "Gear", 0.5f, loop_);
    }
    D3s line = MANY_OF(D3s, n+1, i, ({ double t = (double)i / (double)n; double u = 4. * t * (1. - t); Q(ends[0].c[0] + (ends[1].c[0] - ends[0].c[0]) * t, ends[0].c[1] + (ends[1].c[1] - ends[0].c[1]) * t + (44. - ends[0].c[1] * 0.6) * pow(u, 0.45), ends[0].c[2] - 11. + (ends[1].c[2] - ends[0].c[2]) * t - sag * u); }));
    Rings loops = MANY_OF(Rings, n+1, i, ({ D3 p = AT(line, (i > 1 ? i - 1 : 0)); D3 q = AT(line, least_of((i + 1), n)); D2 d = P(q.c[0] - p.c[0], q.c[2] - p.c[2]); double k = most(hypot(d.c[0], d.c[1]), 1e-9); D2 o = P(-d.c[1] / k, d.c[0] / k); D3 c = AT(line, i); double turn = sin(((double)i / (double)n * DTAU)) * 0.16; EACH_OF(D3s, q1_, PS(P(-12.4, 0.), P(-11.6, 0.9), P(11.6, 0.9), P(12.4, 0.), P(11.6, -0.9), P(-11.6, -0.9)), ({ double h = q1_.c[1] + q1_.c[0] * turn; double y = q1_.c[0]; Q((c.c[0] + o.c[0] * h) * 0.001, (c.c[1] + y) * 0.001, (c.c[2] + o.c[1] * h) * 0.001); })); }));
    bench_add(b, "gun", "Strap", (Shape){.is = SHAPE_LOFT, .loft = {.loops = loops, .cap = {true, true}}});
    // Where it is let out: a buckle, a third of the way down.
    size_t i = n / 3;
    D3 p = AT(line, i); D3 q = AT(line, i + 1);
    double tilt = ddeg(atan2((q.c[2] - p.c[2]), q.c[0] - p.c[0]));
    Shape b1 = bench_flat(b, gun_rect(m, -9., -15.4, 9., 15.4, 3.), HOLES(gun_rect(m, -6., -12.6, -1.4, 12.6, 1.), gun_rect(m, 1.4, -12.6, 6., 12.6, 1.)), P(-1.9, 1.9), 0.7);
    bench_rubbed(b, "gun", "Gear", 0.6f, gun_shift(m, gun_swung(m, b1, Q(0., 0., 0.), 1, -tilt), p));
}


void gun_fit(const Gun *g, const Mounts *on, Bench *b) {
    if (on->sight.is) {
        const char *bone = on->sight.bone; D2 x = on->sight.at[0]; double z = on->sight.at[1].c[0];
        if (gun_has(g, "scope")) bench_scope(b, bone, x, z, like(g->kind, "sniper"));
        else if (gun_has(g, "reddot")) bench_reddot(b, bone, x, z, like(g->kind, "pistol") || like(g->kind, "revolver"));
    }
    if (gun_has(g, "silencer")) {
        double e = bench_silencer(b, on->muzzle.bone, on->muzzle.at.c[0], on->muzzle.at.c[1], on->muzzle.r, like(g->kind, "pistol") ? 128. : 172.);
        for (size_t i = 0; i < b->points.n; i++) if (like(b->points.p[i].name, "muzzle")) { b->points.p[i].at.c[0] = e; break; }
    }
    if (gun_has(g, "foregrip") && on->under.is) bench_foregrip(b, g, on->under.bone, on->under.at.c[0], on->under.at.c[1]);
    if (gun_has(g, "torch") && on->side.is) bench_torch(b, on->side.bone, on->side.at);
    if (gun_has(g, "bipod") && like(g->kind, "rifle") && on->under.is) bench_bipod(b, Q(on->under.at.c[0] + 40., 0., on->under.at.c[1]));
    if (gun_has(g, "sling") && on->sling.is) bench_sling(b, on->sling.at);
}
