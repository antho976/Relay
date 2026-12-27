// A small flier: a hull between four ducted fans that tilt, an eye in a gimbal under its nose, a gun to either side of that, legs that
// fold. src/mech/drone.rs in C.
#include "mech/kit.h"

static const V3 AHEAD = {{0.f, -1.f, 0.f}};
static const V3 UP = {{0.f, 0.f, 1.f}};
static const V3 ASIDE = {{1.f, 0.f, 0.f}};
static const float HIGH = 0.215f;
static void hull(Kit *kit, const char *number);
static void eye(Kit *kit);
static void gun(Kit *kit);
static void duct(Kit *kit, const char *n);
static void gear(Kit *kit, const char *n);

void chassis_drone(Kit *kit, const char *number) {
    Mem *m = kit->m;
    chassis_bone(kit, "root", "", v3(0.f, 0.f, 0.f));
    chassis_bone(kit, "hull", "root", v3(0.f, 0.f, HIGH));
    chassis_bone(kit, "gimbal", "hull", v3(0.f, -0.205f, HIGH - 0.052f));
    chassis_bone(kit, "eye", "gimbal", v3(0.f, -0.205f, HIGH - 0.092f));
    BOTH(kit) {
        typedef struct { const char *a; float b; } Row1;
        FOR(Row1, of1, {"front", -0.205f}, {"rear", 0.215f}) {
            const char *n = of1.a;
            float y = of1.b;
            chassis_bone(kit, rig_words(m, "duct_%s_*", n), "hull", v3(0.170f, y * 0.86f, HIGH + 0.012f));
            chassis_bone(kit, rig_words(m, "rotor_%s_*", n), rig_words(m, "duct_%s_*", n), v3(0.300f, y, HIGH + 0.020f));
            chassis_bone(kit, rig_words(m, "gear_%s_*", n), "hull", v3(0.074f, y * 0.52f, HIGH - 0.052f));
        }
        chassis_bone(kit, "aerial_*", "hull", v3(0.046f, 0.190f, HIGH + 0.050f));
        chassis_bone(kit, "gun_*", "hull", v3(0.069f, -0.030f, HIGH - 0.066f));
        chassis_bone(kit, "barrel_*", "gun_*", v3(0.069f, -0.108f, HIGH - 0.090f));
    }
    hull(kit, number);
    eye(kit);
    BOTH(kit) {
        gun(kit);
        FOR(KitName, n, "front", "rear") {
            duct(kit, n);
            gear(kit, n);
        }
    }
}

static void hull(Kit *kit, const char *number) {
    Mem *m = kit->m;
    chassis_on(kit, "hull");
    Fr f = fr_face(v3(0.f, 0.265f, HIGH), AHEAD, UP);
#define S_(w_b, t_b, b_b, c_b) chassis_sect(m, w_b, t_b, b_b, c_b, 4)
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {0.f, S_(0.050f, 0.026f, 0.030f, 0.022f)}, {0.05f, S_(0.082f, 0.040f, 0.044f, 0.03f)}, {0.24f, S_(0.096f, 0.046f, 0.050f, 0.035f)}, {0.42f, S_(0.082f, 0.038f, 0.046f, 0.03f)}, {0.52f, S_(0.048f, 0.018f, 0.034f, 0.018f)}), 0.006f);
    // The upper shell in three, and the light at its seams.
#define TOP_(k_c) EACH_OF(Secs, e3, k_c, ({ float z_c = X(e3); float w_c = Y(e3); float t_c = Z(e3); ((Sec){z_c, chassis_sect(m, w_c, t_c, -0.004f, leastf(0.042f, w_c * 0.5f), 5)}); }))
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, TOP_(KEPT(V3s, {{0.250f, 0.108f, 0.062f}}, {{0.330f, 0.108f, 0.060f}}, {{0.420f, 0.096f, 0.050f}}, {{0.490f, 0.074f, 0.034f}}, {{0.535f, 0.050f, 0.018f}})), 0.005f, THE(Floats, 0.300f, 0.445f), 0.0035f);
    chassis_stuff(kit, MECH_TRIM);
    chassis_shell(kit, f, TOP_(KEPT(V3s, {{0.165f, 0.106f, 0.060f}}, {{0.205f, 0.107f, 0.0605f}}, {{0.240f, 0.107f, 0.0605f}})), 0.004f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, TOP_(KEPT(V3s, {{-0.006f, 0.060f, 0.034f}}, {{0.040f, 0.090f, 0.050f}}, {{0.090f, 0.102f, 0.058f}}, {{0.155f, 0.106f, 0.0615f}})), 0.005f, THE(Floats, 0.070f), 0.0035f);
    chassis_glow(kit, v3(0.f, -0.0125f, 0.f));
    chassis_shell(kit, f, TOP_(KEPT(V3s, {{0.156f, 0.1025f, 0.0575f}}, {{0.164f, 0.1025f, 0.0575f}})), 0.0006f);
    chassis_glow(kit, v3(0.f, 0.0125f, 0.f));
    chassis_shell(kit, f, TOP_(KEPT(V3s, {{0.241f, 0.1040f, 0.0580f}}, {{0.249f, 0.1040f, 0.0580f}})), 0.0006f);
    // A battery that slides out behind, with its handle; what cools it.
    Fr b = fr_face(v3(0.f, 0.262f, HIGH - 0.004f), unit(v3(0.f, 1.f, 0.f)), UP);
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, b, chassis_cut(m, 0.078f, 0.036f, 0.008f), 0.022f, 0.003f, 0.006f, -0.002f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_tube(kit, loft_curve(m, THE(V3s, fr_p(b, v3(-0.026f, 0.f, 0.020f)), fr_p(b, v3(-0.022f, 0.f, 0.036f)), fr_p(b, v3(0.022f, 0.f, 0.036f)), fr_p(b, v3(0.026f, 0.f, 0.020f))), 4), 0.0032f, 0.f, 8);
    Fr v = fr_face(v3(0.f, 0.150f, HIGH + 0.0585f), UP, AHEAD);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, v, 0.082f, 0.056f, 6, 0.010f);
    Fr t = fr_face(v3(0.f, -0.055f, HIGH + 0.0605f), unit(v3(0.f, -0.02f, 1.f)), AHEAD);
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, fr_go(t, v3(0.f, -0.010f, -0.003f)), chassis_corners(m, 0.076f, 0.084f, ((F4){{0.012f, 0.022f, 0.022f, 0.012f}})), 0.007f, 0.002f, 0.007f, -0.0015f);
    chassis_letters(kit, fr_go(t, v3(0.f, -0.012f, 0.0025f)), number, 0.034f);
    // Belly.
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, fr_face(v3(0.f, 0.150f, HIGH - 0.043f), v3(0.f, 0.f, -1.f), AHEAD), chassis_cut(m, 0.110f, 0.150f, 0.026f), 0.012f, 0.003f, 0.010f, 0.001f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(v3(0.f, -0.180f, HIGH - 0.038f)), v3(0.080f, 0.086f, 0.022f), 0.008f);
    BOTH(kit) {
        chassis_on(kit, "hull");
        Fr q = fr_face(v3(0.0915f, 0.020f, HIGH - 0.018f), unit(v3(1.f, 0.f, -0.35f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, q, chassis_corners(m, 0.150f, 0.036f, ((F4){{0.012f, 0.008f, 0.008f, 0.012f}})), 0.009f, 0.0025f, 0.007f, 0.001f);
        chassis_bolts(kit, fr_go(q, v3(0.f, 0.f, 0.009f)), THE(V2s, {{-0.060f, 0.f}}, {{0.060f, 0.f}}), 0.0028f);
        chassis_stripes(kit, fr_go(q, v3(0.f, 0.f, 0.0095f)), 0.060f, 0.012f, 5);
        chassis_grab(kit, fr_turn(fr_face(v3(0.086f, 0.150f, HIGH + 0.046f), unit(v3(0.8f, 0.f, 0.7f)), v3(0.f, 0.f, 1.f)), 2, 0.f), 0.040f, 0.011f, 0.0018f);
        chassis_hatch(kit, fr_face(v3(0.030f, -0.150f, HIGH + 0.0503f), unit(v3(0.f, -0.13f, 1.f)), AHEAD), 0.030f, 0.036f);
        // What shuts the battery in: a latch over either end of it, and lines where its door is.
        Fr e = fr_face(v3(0.034f, 0.2685f, HIGH + 0.020f), unit(v3(0.f, 1.f, 0.3f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, e, v3(0.016f, 0.022f, 0.012f), 0.002f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_block(kit, fr_go(e, v3(0.f, -0.006f, 0.007f)), v3(0.010f, 0.022f, 0.004f), 0.0012f);
        // Steps up from the band to the roof before it, and what cools the drives in its flank.
        Fr v4 = fr_face(v3(0.1035f, 0.075f, HIGH + 0.026f), unit(v3(1.f, 0.f, 0.18f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, v4, 0.056f, 0.022f, 4, 0.006f);
        Fr r = fr_face(v3(0.052f, 0.055f, HIGH + 0.0605f), unit(v3(0.10f, 0.f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, r, chassis_corners(m, 0.052f, 0.060f, ((F4){{0.012f, 0.006f, 0.006f, 0.006f}})), 0.006f, 0.0015f, 0.007f, -0.001f);
        chassis_bolts(kit, fr_go(r, v3(0.f, 0.f, 0.0060f)), THE(V2s, {{-0.021f, -0.024f}}, {{0.021f, -0.024f}}, {{-0.021f, 0.024f}}, {{0.016f, 0.020f}}), 0.0019f);
        if (chassis_small(kit)) {
            // Thin sheets laid along its flank, one before the band and one behind it.
            Secs nose = EACH_OF(Secs, e4, THE(V3s, {{0.250f, 0.108f, 0.062f}}, {{0.330f, 0.108f, 0.060f}}, {{0.420f, 0.096f, 0.050f}}, {{0.490f, 0.074f, 0.034f}}), ({ float z = X(e4); float w = Y(e4); float t2 = Z(e4); ((Sec){z, chassis_sect(m, w, t2, -0.004f, leastf(0.042f, w * 0.5f), 5)}); }));
            Secs tail = EACH_OF(Secs, e5, THE(V3s, {{0.040f, 0.090f, 0.050f}}, {{0.090f, 0.102f, 0.058f}}, {{0.155f, 0.106f, 0.0615f}}), ({ float z = X(e5); float w = Y(e5); float t2 = Z(e5); ((Sec){z, chassis_sect(m, w, t2, -0.004f, 0.042f, 5)}); }));
            Fr hull = fr_face(v3(0.f, 0.265f, HIGH), AHEAD, UP);
            chassis_stuff(kit, MECH_ARMOR);
            chassis_clad(kit, hull, nose, v2(0.312f, 0.432f), v2(6.f, 36.f), 0.0042f, 0.0014f);
            chassis_studs(kit, THE(V2s, {{0.08f, 0.5f}}, {{0.92f, 0.5f}}), 0.0022f);
            chassis_stuff(kit, MECH_ARMOR);
            chassis_clad(kit, hull, tail, v2(0.012f, 0.062f), v2(10.f, 40.f), 0.0040f, 0.0014f);
            chassis_studs(kit, THE(V2s, {{0.5f, 0.18f}}, {{0.5f, 0.82f}}), 0.0019f);
        }
        // Lamps at its nose.
        Fr l = fr_face(v3(0.052f, -0.246f, HIGH + 0.004f), unit(v3(0.45f, -1.f, 0.1f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_steps(kit, l, chassis_cut(m, 0.034f, 0.016f, 0.005f), THE(V2s, {{0.001f, -0.012f}}, {{0.f, -0.011f}}, {{0.f, 0.008f}}, {{0.002f, 0.010f}}, {{0.003f, 0.006f}}));
        chassis_glow(kit, mul(l.z, -0.014f));
        chassis_plate(kit, fr_go(l, v3(0.f, 0.f, 0.006f)), chassis_cut(m, 0.027f, 0.0095f, 0.003f), 0.002f, 0.0006f);
        // Aerials that lie back.
        V3 a = chassis_of(kit, "aerial_*");
        chassis_on(kit, "aerial_*");
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(a), v3(0.012f, 0.022f, 0.014f), 0.003f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_tube(kit, THE(V3s, a, add(a, v3(0.010f, 0.060f, 0.090f))), 0.0024f, 0.0010f, 6);
        chassis_stuff(kit, MECH_RUBBER);
        chassis_drum(kit, fr_face(add(a, v3(0.010f, 0.060f, 0.090f)), unit(v3(0.010f, 0.060f, 0.090f)), ASIDE), 0.0034f, 0.010f, 0.001f);
    }
#undef S_
#undef TOP_
}

static void eye(Kit *kit) {
    Mem *m = kit->m;
    V3 g = chassis_of(kit, "gimbal");
    V3 e = chassis_of(kit, "eye");
    chassis_on(kit, "gimbal");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_at(add(g, v3(0.f, 0.f, -0.010f))), THE(V2s, {{0.030f, 0.f}}, {{0.036f, 0.004f}}, {{0.036f, 0.016f}}, {{0.032f, 0.020f}}));
    // A fork, and the ball in it.
    FOR(float, s, -1.f, 1.f) {
        Fr f = fr_face(v3(s * 0.040f, Y(e), Z(e) + 0.018f), v3(s, 0.f, 0.f), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_plate(kit, f, THE(V2s, {{-0.016f, -0.030f}}, {{0.016f, -0.030f}}, {{0.020f, -0.010f}}, {{0.018f, 0.026f}}, {{-0.018f, 0.026f}}, {{-0.020f, -0.010f}}), 0.008f, 0.002f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_drum(kit, fr_go(f, v3(0.f, -0.018f, 0.006f)), 0.009f, 0.005f, 0.001f);
    }
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(add(g, v3(0.f, 0.f, -0.010f))), v3(0.086f, 0.030f, 0.010f), 0.003f);
    chassis_on(kit, "eye");
    chassis_stuff(kit, MECH_ARMOR);
    Fr f = fr_face(e, AHEAD, UP);
    size_t n = 10;
    V2s ball = MANY_OF(V2s, n + 1, i1, ({ float a = rad(-82.f + 118.f * (float)i1 / (float)n); v2(0.0370f * cosf(a), 0.0370f * sinf(a)); }));
    chassis_turned(kit, f, ball);
    chassis_stuff(kit, MECH_TRIM);
    chassis_turned(kit, f, THE(V2s, {{0.0372f, -0.006f}}, {{0.0385f, -0.004f}}, {{0.0385f, 0.004f}}, {{0.0372f, 0.006f}}));
    chassis_lens(kit, fr_go(f, v3(0.f, 0.f, 0.030f)), 0.0215f, 0.016f);
    BOTH(kit) {
        chassis_on(kit, "eye");
        chassis_lens(kit, fr_face(fr_p(f, v3(0.0230f, 0.0200f, 0.0230f)), fr_v(f, unit(v3(0.42f, 0.42f, 1.f))), UP), 0.0052f, 0.006f);
    }
}

/// One of its two guns: it hangs on a post that comes down out of the hull, its mouth ahead of the eye.
static void gun(Kit *kit) {
    Mem *m = kit->m;
    V3 g = chassis_of(kit, "gun_*");
    V3 b = chassis_of(kit, "barrel_*");
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_at(v3(X(g), Y(g), HIGH - 0.062f)), THE(V2s, {{0.013f, 0.f}}, {{0.0165f, 0.002f}}, {{0.0165f, 0.014f}}, {{0.0145f, 0.018f}}, {{0.0145f, 0.040f}}));
    chassis_on(kit, "gun_*");
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_at(v3(X(g), Y(g), Z(b) + 0.010f)), 0.0085f, 0.052f, 0.001f);
    Fr f = fr_face(v3(X(g), 0.048f, Z(b)), AHEAD, UP);
#define S_(w_b, t_b, b_b) chassis_sect(m, w_b, t_b, b_b, 0.005f, 2)
    chassis_stuff(kit, MECH_FRAME);
    chassis_lined(kit, f, THE(Secs, {0.f, S_(0.0105f, 0.012f, 0.012f)}, {0.014f, S_(0.0135f, 0.015f, 0.015f)}, {0.150f, S_(0.0135f, 0.015f, 0.014f)}, {0.164f, S_(0.0105f, 0.011f, 0.011f)}), 0.002f, THE(Floats, 0.030f), 0.0022f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_shell(kit, f, THE(Secs, {0.040f, S_(0.0155f, 0.0170f, 0.004f)}, {0.050f, S_(0.0165f, 0.0185f, 0.005f)}, {0.120f, S_(0.0165f, 0.0185f, 0.005f)}, {0.138f, S_(0.0150f, 0.0150f, 0.003f)}), 0.0018f);
    chassis_bolts(kit, fr_side(f, v3(1.f, 0.f, 0.f), v3(0.0160f, 0.006f, 0.085f)), THE(V2s, {{0.f, -0.028f}}, {{0.f, 0.028f}}), 0.0019f);
    // Its magazine, and the lead that fires it.
    chassis_stuff(kit, MECH_TRIM);
    chassis_block(kit, fr_go(f, v3(0.f, -0.0225f, 0.058f)), v3(0.019f, 0.024f, 0.044f), 0.003f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_block(kit, fr_go(f, v3(0.f, -0.0215f, 0.082f)), v3(0.010f, 0.010f, 0.006f), 0.0012f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_go(f, v3(0.f, -0.017f, 0.128f)), v3(0.012f, 0.012f, 0.030f), 0.002f);
    chassis_glow(kit, v3(0.f, 0.f, -0.010f));
    chassis_block(kit, fr_go(f, v3(0.0f, 0.0182f, 0.070f)), v3(0.0040f, 0.0020f, 0.014f), 0.0005f);
    Fr a = fr_face(v3(X(b), Y(b) + 0.012f, Z(b)), AHEAD, UP);
    chassis_on(kit, "barrel_*");
    chassis_stuff(kit, MECH_STEEL);
    chassis_turned(kit, a, THE(V2s, {{0.0070f, 0.f}}, {{0.0070f, 0.052f}}, {{0.0058f, 0.054f}}, {{0.0058f, 0.162f}}));
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, a, THE(V2s, {{0.0059f, 0.060f}}, {{0.0082f, 0.062f}}, {{0.0082f, 0.104f}}, {{0.0059f, 0.106f}}));
    if (chassis_small(kit)) {
        for (size_t i = 0; i < 4; i++) {
            chassis_stuff(kit, MECH_DARK);
            chassis_turned(kit, fr_go(a, v3(0.f, 0.f, 0.066f + 0.009f * (float)i)), THE(V2s, {{0.0083f, 0.f}}, {{0.0086f, 0.001f}}, {{0.0086f, 0.004f}}, {{0.0083f, 0.005f}}));
        }
    }
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, a, THE(V2s, {{0.0058f, 0.150f}}, {{0.0100f, 0.152f}}, {{0.0100f, 0.160f}}, {{0.0080f, 0.162f}}, {{0.0080f, 0.167f}}, {{0.0100f, 0.169f}}, {{0.0100f, 0.181f}}, {{0.0092f, 0.183f}}, {{0.0045f, 0.183f}}, {{0.0045f, 0.166f}}));
    chassis_sooty(kit, fr_p(a, v3(0.f, 0.f, 0.180f)), 0.020f);
#undef S_
}

static void duct(Kit *kit, const char *n) {
    Mem *m = kit->m;
    V3 d = chassis_of(kit, rig_words(m, "duct_%s_*", n));
    V3 r = chassis_of(kit, rig_words(m, "rotor_%s_*", n));
    V3 out = unit(v3(X(r) - X(d), Y(r) - Y(d), 0.f));
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_FRAME);
    // Out from the hull to where it tilts.
    V3 from = v3(0.070f, Y(d) * 0.92f, HIGH + 0.006f);
    chassis_shell(kit, fr_along(from, d, UP), THE(Secs, {0.f, chassis_sect(m, 0.024f, 0.014f, 0.016f, 0.006f, 2)}, {0.050f, chassis_sect(m, 0.020f, 0.012f, 0.013f, 0.005f, 2)}, {0.098f, chassis_sect(m, 0.015f, 0.011f, 0.012f, 0.005f, 2)}), 0.003f);
    // Leads along it, and a clamp round its end.
    V3 across = cross(UP, unit(sub(d, from)));
    if (chassis_small(kit)) {
        FOR(V2, of1, {{0.013f, 0.014f}}, {{0.006f, 0.0165f}}) {
            float x = X(of1);
            float z = Y(of1);
#define AT_(t_c, up_c) add(lerp(from, d, t_c), add(mul(across, x), v3(0.f, 0.f, up_c)))
            chassis_cable(kit, THE(V3s, AT_(0.10f, (z + 0.002f)), AT_(0.35f, z), AT_(0.62f, (z - 0.002f)), AT_(0.80f, (z - 0.003f))), 0.0021f);
        }
        FOR(float, t, 0.45f, 0.72f) {
            chassis_stuff(kit, MECH_STEEL);
            chassis_block(kit, fr_along(lerp(from, d, t), d, UP), v3(0.040f - 0.012f * t, 0.029f - 0.002f * t, 0.006f), 0.0012f);
        }
    }
    // The joint it tilts in: a hub between two cheeks.
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_face(add(d, mul(out, -0.004f)), out, UP), v3(0.036f, 0.034f, 0.010f), 0.003f);
    chassis_on(kit, rig_words(m, "duct_%s_*", n));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(add(d, mul(out, 0.008f)), out, UP), 0.0185f, 0.022f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_face(add(d, mul(out, -0.018f)), out, UP), 0.0145f, 0.040f, 0.002f);
    float rin = 0.1080f;
    float rout = 0.1215f;
    Fr c = fr_at(v3(X(r), Y(r), Z(r) - 0.028f));
    size_t k = most_of(chassis_seg(kit, rout), kit->fine >= 0.9f ? 56 : kit->fine >= 0.6f ? 36 : 8);
    // A lipped ring, darker inside.
#define WALL_(s, ...) do { V2s p_w = V2S(__VA_ARGS__); Rows rings_w = EACH_OF(Rows, e_w, p_w, FLAT_RING_(X(e_w), Y(e_w))); chassis_stuff(kit, s); chassis_rings(kit, rings_w, false, false); } while (0)
#define FLAT_RING_(r_w, z_w) ({ float up_w = (z_w); EACH_OF(V3s, q_w, chassis_ring(m, r_w, k), fr_p(c, v3(X(q_w), Y(q_w), up_w))); })
    WALL_(MECH_ARMOR, {{rin + 0.003f, -0.002f}}, {{rout - 0.004f, -0.002f}}, {{rout, 0.002f}}, {{rout, 0.012f}}, {{rout - 0.0015f, 0.0135f}}, {{rout - 0.0015f, 0.0165f}}, {{rout, 0.018f}}, {{rout + 0.001f, 0.044f}}, {{rout - 0.001f, 0.051f}}, {{rout - 0.006f, 0.055f}}, {{rin + 0.004f, 0.055f}}, {{rin + 0.001f, 0.052f}});
    WALL_(MECH_DARK, {{rin + 0.001f, 0.052f}}, {{rin, 0.044f}}, {{rin, 0.004f}}, {{rin + 0.003f, -0.002f}});
    chassis_stuff(kit, MECH_TRIM);
    chassis_plate(kit, fr_face(add(v3(X(r), Y(r), Z(r) - 0.002f), mul(out, -rout + 0.004f)), mul(out, -1.f), UP), chassis_corners(m, 0.062f, 0.040f, ((F4){{0.010f, 0.006f, 0.006f, 0.010f}})), 0.012f, 0.003f);
    // Screws round its lip, and what it is, in small print.
    if (chassis_small(kit)) {
        for (size_t i = 0; i < 8; i++) {
            float a = ((float)i + 0.5f) / 8.f * FTAU;
            chassis_stuff(kit, MECH_STEEL);
            chassis_bolt(kit, fr_face(v3(X(r) + cosf(a) * (rout - 0.0062f), Y(r) + sinf(a) * (rout - 0.0062f), Z(r) + 0.0265f), UP, AHEAD), 0.0024f);
        }
        FOR(float, i, -1.f, 1.f) {
            float a = atan2f(Y(out), X(out)) + i * 0.75f;
            V3 w = v3(cosf(a), sinf(a), 0.f);
            chassis_stuff(kit, MECH_FRAME);
            chassis_block(kit, fr_face(add(v3(X(r), Y(r), Z(r) - 0.004f), mul(w, rout + 0.0015f)), w, UP), v3(0.020f, 0.046f, 0.006f), 0.0018f);
            chassis_bolts(kit, fr_face(add(v3(X(r), Y(r), Z(r) - 0.004f), mul(w, rout + 0.0045f)), w, UP), THE(V2s, {{0.f, -0.017f}}, {{0.f, 0.017f}}), 0.0022f);
        }
    }
    // Vanes that hold the motor.
    chassis_stuff(kit, MECH_FRAME);
    for (size_t i = 0; i < 5; i++) {
        float a = ((float)i / 5.f) * FTAU + 0.3f;
        V3 w = v3(cosf(a), sinf(a), 0.f);
        Fr g = fr_along(fr_p(c, v3(X(w) * 0.018f, Y(w) * 0.018f, 0.012f)), fr_p(c, v3(X(w) * (rin + 0.004f), Y(w) * (rin + 0.004f), 0.012f)), UP);
        chassis_shell(kit, g, THE(Secs, {0.f, chassis_sect(m, 0.0022f, 0.012f, 0.009f, 0.001f, 1)}, {rin - 0.016f, chassis_sect(m, 0.0022f, 0.010f, 0.006f, 0.001f, 1)}), 0.0006f);
    }
    chassis_drum(kit, fr_go(c, v3(0.f, 0.f, 0.000f)), 0.023f, 0.026f, 0.003f);
    // Its light, in a housing on the rim.
    Fr l = fr_face(add(v3(X(r), Y(r), Z(r) + 0.004f), mul(out, rout - 0.004f)), out, UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_steps(kit, l, chassis_cut(m, 0.050f, 0.018f, 0.005f), THE(V2s, {{0.f, 0.f}}, {{0.f, 0.009f}}, {{0.002f, 0.011f}}, {{0.0045f, 0.011f}}, {{0.0050f, 0.0075f}}));
    chassis_glow(kit, mul(out, -0.009f));
    chassis_plate(kit, fr_go(l, v3(0.f, 0.f, 0.0070f)), chassis_cut(m, 0.038f, 0.0070f, 0.002f), 0.0022f, 0.0006f);
    chassis_on(kit, rig_words(m, "rotor_%s_*", n));
    Fr h = fr_at(v3(X(r), Y(r), Z(r) + 0.001f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_turned(kit, h, THE(V2s, {{0.020f, -0.004f}}, {{0.0215f, -0.002f}}, {{0.0215f, 0.012f}}, {{0.017f, 0.019f}}, {{0.008f, 0.023f}}, {{0.f, 0.024f}}));
    size_t blades = 5;
    // Blades that twist as they go out; the other way round on every second one.
    float turn = (!strcmp(n, "front")) == chassis_right(kit) ? 1.f : -1.f;
    for (size_t i = 0; i < blades; i++) {
        float a = (float)i / (float)blades * FTAU;
        Fr q = fr_turn(h, 2, deg(a));
        Floats ts = THE(Floats, 0.f, 0.18f, 0.36f, 0.54f, 0.72f, 0.86f, 1.f);
        Rows rings = EACH_OF(Rows, e4, ts, ({ float t = e4; float r2 = 0.016f + (rin - 0.0025f - 0.016f) * t; float w = 0.0125f * (1.f + 0.75f * sinf(t * 3.1f)) * (1.f - 0.22f * t); float tilt = rad(40.f - 25.f * t) * turn; float s = sinf(tilt), c2 = cosf(tilt); EACH_OF(V3s, e5, KEPT(V2s, {{-1.f, 0.f}}, {{0.f, -0.04f}}, {{1.f, 0.f}}, {{0.f, 0.13f}}), ({ float x = X(e5); float y = Y(e5); ({ float x2 = x * w; float y2 = y * w; fr_p(q, v3(r2, x2 * c2 - y2 * s + 0.004f * t * turn, 0.008f + x2 * s + y2 * c2)); }); })); }));
        // Dark, for the eye not to be drawn to it, and a painted tip that shows how far it reaches.
        chassis_stuff(kit, MECH_DARK);
        chassis_rings(kit, PART(rings, 0, 6), true, true);
        chassis_stuff(kit, MECH_TRIM);
        chassis_rings(kit, PART(rings, 5, rings.n), true, true);
    }
#undef AT_
}

static void gear(Kit *kit, const char *n) {
    Mem *m = kit->m;
    V3 g = chassis_of(kit, rig_words(m, "gear_%s_*", n));
    float y = !strcmp(n, "front") ? -1.f : 1.f;
    chassis_on(kit, rig_words(m, "gear_%s_*", n));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(g, v3(0.f, 1.f, 0.f), UP), 0.013f, 0.026f);
    V3 foot = v3(X(g) + 0.062f, Y(g) + y * 0.030f, 0.0f);
    V3 k = lerp(g, foot, 0.55f);
    V3 k2 = v3(X(k) + 0.014f, Y(k), Z(k) + 0.004f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_shell(kit, fr_along(g, k2, AHEAD), THE(Secs, {0.008f, chassis_sect(m, 0.007f, 0.010f, 0.010f, 0.003f, 2)}, {0.040f, chassis_sect(m, 0.0085f, 0.012f, 0.012f, 0.003f, 2)}, {len(sub(k2, g)) + 0.004f, chassis_sect(m, 0.006f, 0.008f, 0.008f, 0.002f, 2)}), 0.0015f);
    kit->rub = 0.5f;
    chassis_stuff(kit, MECH_STEEL);
    chassis_tube(kit, THE(V3s, lerp(g, k2, 0.86f), k2, add(foot, v3(0.f, 0.f, 0.012f))), 0.0048f, 0.f, 8);
    kit->rub = 0.f;
    chassis_stuff(kit, MECH_RUBBER);
    chassis_steps(kit, fr_at(foot), chassis_sect(m, 0.011f, 0.020f, 0.020f, 0.008f, 2), THE(V2s, {{0.003f, 0.f}}, {{0.f, 0.003f}}, {{0.f, 0.009f}}, {{0.004f, 0.015f}}));
}
