// A machine on four, six or eight legs: a head full of eyes, a body between the legs, and behind it a back in lapping plates.
// src/mech/spider.rs in C.
#include "mech/kit.h"

static const V3 AHEAD = {{0.f, -1.f, 0.f}};
static const V3 UP = {{0.f, 0.f, 1.f}};
static void body(Kit *kit);
static void head(Kit *kit);
static void back(Kit *kit, const char *number);
static void leg(Kit *kit, size_t i, const char *number);

/// Which way each leg of the left goes from the body, degrees from ahead.
Floats chassis_ways(uint32_t legs) {
    static float four[] = {48.f, 134.f}, six[] = {40.f, 90.f, 142.f}, eight[] = {32.f, 68.f, 108.f, 148.f};
    return legs == 4 ? (Floats){four, 2, 2} : legs == 6 ? (Floats){six, 3, 3} : (Floats){eight, 4, 4};
}

void chassis_spider(Kit *kit, const char *number, uint32_t legs) {
    Mem *m = kit->m;
    chassis_bone(kit, "root", "", v3(0.f, 0.f, 0.f));
    chassis_bone(kit, "hull", "root", v3(0.f, 0.f, 0.56f));
    chassis_bone(kit, "abdomen", "hull", v3(0.f, 0.190f, 0.585f));
    chassis_bone(kit, "head", "hull", v3(0.f, -0.262f, 0.545f));
    BOTH(kit) {
        chassis_bone(kit, "jaw_*", "head", v3(0.060f, -0.392f, 0.470f));
    }
    EACH(float, w, chassis_ways(legs)) {
        size_t i = w_i + 1;
        float s = sinf(rad(w)), c = cosf(rad(w));
        V3 d = v3(s, -c, 0.f);
        // Longer to the front and the back, where they reach past the others.
        float k = 1.f + 0.16f * (fabsf(c) - 0.35f);
        V3 h = add(v3(0.132f + 0.050f * s, -0.010f - c * 0.232f, 0.545f), mul(d, 0.03f));
#define AT_(r_b, z_b) v3(X(h) + X(d) * r_b * k, Y(h) + Y(d) * r_b * k, z_b)
        BOTH(kit) {
            chassis_bone(kit, rig_words(m, "coxa_%zu_*", i), "hull", h);
            chassis_bone(kit, rig_words(m, "femur_%zu_*", i), rig_words(m, "coxa_%zu_*", i), AT_(0.120f, 0.560f));
            chassis_bone(kit, rig_words(m, "tibia_%zu_*", i), rig_words(m, "femur_%zu_*", i), AT_(0.400f, 0.850f));
            chassis_bone(kit, rig_words(m, "foot_%zu_*", i), rig_words(m, "tibia_%zu_*", i), AT_(0.720f, 0.215f));
        }
    }
    body(kit);
    head(kit);
    back(kit, number);
    for (size_t i = 1; i <= chassis_ways(legs).n; i++) {
        BOTH(kit) {
            leg(kit, i, number);
        }
    }
#undef AT_
}

static void body(Kit *kit) {
    Mem *m = kit->m;
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_FRAME);
    Fr f = fr_face(v3(0.f, 0.215f, 0.555f), AHEAD, UP);
#define S_(w_b, t_b, b_b, c_b) chassis_sect(m, w_b, t_b, b_b, c_b, 3)
    chassis_lined(kit, f, THE(Secs, {0.f, S_(0.105f, 0.062f, 0.070f, 0.04f)}, {0.05f, S_(0.150f, 0.085f, 0.092f, 0.05f)}, {0.20f, S_(0.168f, 0.092f, 0.098f, 0.05f)}, {0.36f, S_(0.150f, 0.082f, 0.088f, 0.05f)}, {0.445f, S_(0.100f, 0.058f, 0.066f, 0.04f)}), 0.010f, THE(Floats, 0.10f, 0.30f), 0.008f);
    // The plate over it, in two halves about a ridge.
    BOTH(kit) {
        chassis_on(kit, "hull");
        Fr t = fr_face(v3(0.074f, -0.004f, 0.648f), unit(v3(0.42f, 0.f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, t, THE(V2s, {{-0.066f, -0.190f}}, {{0.040f, -0.190f}}, {{0.082f, -0.120f}}, {{0.090f, 0.060f}}, {{0.050f, 0.170f}}, {{-0.066f, 0.205f}}), 0.022f, 0.006f, 0.016f, 0.002f);
        chassis_bolts(kit, fr_go(t, v3(0.f, 0.f, 0.022f)), THE(V2s, {{-0.052f, -0.176f}}, {{0.036f, -0.174f}}, {{0.076f, 0.052f}}, {{0.040f, 0.156f}}, {{-0.052f, 0.186f}}), 0.0055f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_panel(kit, fr_go(t, v3(0.010f, -0.050f, 0.020f)), chassis_corners(m, 0.086f, 0.150f, ((F4){{0.018f, 0.018f, 0.010f, 0.010f}})), 0.010f, 0.003f, 0.012f, -0.003f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, fr_go(t, v3(0.010f, -0.050f, 0.026f)), 0.058f, 0.110f, 6, 0.012f);
        // Under it, where its legs are fed from.
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, fr_face(v3(0.062f, 0.000f, 0.462f), unit(v3(0.30f, 0.f, -1.f)), AHEAD), chassis_cut(m, 0.110f, 0.300f, 0.030f), 0.014f, 0.004f, 0.014f, 0.001f);
    }
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_TRIM);
    chassis_shell(kit, fr_face(v3(0.f, 0.190f, 0.672f), AHEAD, UP), THE(Secs, {0.f, chassis_sect(m, 0.013f, 0.004f, 0.03f, 0.004f, 1)}, {0.06f, chassis_sect(m, 0.017f, 0.012f, 0.03f, 0.005f, 1)}, {0.30f, chassis_sect(m, 0.017f, 0.012f, 0.03f, 0.005f, 1)}, {0.385f, chassis_sect(m, 0.010f, 0.002f, 0.03f, 0.004f, 1)}), 0.004f);
    // A dome that looks about, and its aerials.
    Fr t = fr_at(v3(0.f, 0.060f, 0.676f));
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, t, THE(V2s, {{0.040f, 0.f}}, {{0.040f, 0.014f}}, {{0.034f, 0.020f}}, {{0.030f, 0.020f}}));
    chassis_stuff(kit, MECH_LENS);
    chassis_turned(kit, t, THE(V2s, {{0.030f, 0.018f}}, {{0.029f, 0.028f}}, {{0.024f, 0.038f}}, {{0.014f, 0.045f}}, {{0.f, 0.047f}}));
    BOTH(kit) {
        chassis_on(kit, "hull");
        V3 a = v3(0.036f, 0.135f, 0.672f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_drum(kit, fr_at(a), 0.010f, 0.016f, 0.002f);
        float long_ = chassis_right(kit) ? 0.20f : 0.12f;
        chassis_stuff(kit, MECH_STEEL);
        chassis_tube(kit, THE(V3s, a, add(a, v3(0.012f, 0.030f, long_))), 0.0036f, 0.0018f, 6);
    }
    BOTH(kit) {
        chassis_hose(kit, "hull", v3(0.052f, -0.176f, 0.606f), v3(0.1f, -1.f, 1.f), "head", v3(0.044f, -0.268f, 0.600f), v3(0.1f, 0.8f, 1.f), 0.22f, 0.009f);
    }
    chassis_on(kit, "hull");
    // The joint to the back: ribs round a hub.
    chassis_stuff(kit, MECH_RUBBER);
    size_t n = chassis_small(kit) ? 4 : 2;
    Fr g = fr_face(v3(0.f, 0.200f, 0.575f), unit(v3(0.f, 1.f, 0.08f)), UP);
    V2s p = {0};
    for (size_t i = 0; i < n; i++) {
        float z = (float)i * 0.052f / (float)n;
        float q = 0.052f / (float)n;
        APPEND(p, KEPT(V2s, {{0.062f, z}}, {{0.074f, z + q * 0.3f}}, {{0.074f, z + q * 0.7f}}, {{0.062f, z + q}}));
    }
    p = chassis_apart(p);
    chassis_turned(kit, g, p);
#undef S_
}

static void head(Kit *kit) {
    Mem *m = kit->m;
    V3 h = chassis_of(kit, "head");
    chassis_on(kit, "head");
    Fr f = fr_face(v3(0.f, Y(h) + 0.020f, Z(h)), AHEAD, UP);
#define S_(w_b, t_b, b_b, c_b) chassis_sect(m, w_b, t_b, b_b, c_b, 2)
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_go(f, v3(0.f, 0.f, -0.012f)), THE(V2s, {{0.066f, 0.f}}, {{0.070f, 0.004f}}, {{0.070f, 0.030f}}, {{0.064f, 0.034f}}));
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {0.010f, S_(0.078f, 0.056f, 0.056f, 0.03f)}, {0.050f, S_(0.112f, 0.070f, 0.070f, 0.04f)}, {0.120f, S_(0.110f, 0.056f, 0.074f, 0.04f)}, {0.168f, S_(0.086f, 0.030f, 0.062f, 0.03f)}), 0.007f);
    // Brow over the eyes, in three plates and a ridge.
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, THE(Secs, {0.014f, S_(0.086f, 0.066f, -0.026f, 0.024f)}, {0.055f, S_(0.124f, 0.084f, -0.024f, 0.032f)}, {0.125f, S_(0.126f, 0.074f, -0.024f, 0.030f)}, {0.196f, S_(0.104f, 0.046f, -0.024f, 0.016f)}), 0.006f, THE(Floats, 0.090f), 0.006f);
    Fr top = fr_face(fr_p(f, v3(0.f, 0.0785f, 0.086f)), fr_v(f, v3(0.f, 1.f, 0.14f)), fr_v(f, v3(0.f, 0.f, 1.f)));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, fr_go(top, v3(0.f, 0.f, -0.001f)), THE(V2s, {{-0.030f, -0.052f}}, {{0.030f, -0.052f}}, {{0.044f, -0.018f}}, {{0.026f, 0.044f}}, {{-0.026f, 0.044f}}, {{-0.044f, -0.018f}}), 0.009f, 0.003f, 0.009f, -0.002f);
    chassis_slots(kit, fr_go(top, v3(0.f, -0.020f, 0.0062f)), 0.040f, 0.018f, 5);
    Fr brow = fr_face(fr_p(f, v3(0.f, 0.0600f, 0.166f)), fr_v(f, v3(0.f, 1.f, 0.40f)), fr_v(f, v3(0.f, 0.f, 1.f)));
    chassis_stuff(kit, MECH_FRAME);
    chassis_plate(kit, fr_go(brow, v3(0.f, 0.f, -0.003f)), chassis_cut(m, 0.070f, 0.026f, 0.006f), 0.008f, 0.002f);
    chassis_glow(kit, mul(brow.z, -0.014f));
    chassis_plate(kit, fr_go(brow, v3(0.f, 0.f, 0.0045f)), chassis_cut(m, 0.044f, 0.005f, 0.0015f), 0.0018f, 0.0006f);
    // The large eye in a housing of its own, and those round it.
    Fr e = fr_face(v3(0.f, Y(f.o) - 0.186f, Z(h) - 0.020f), unit(v3(0.f, -1.f, -0.08f)), UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_steps(kit, fr_go(e, v3(0.f, 0.f, -0.036f)), chassis_cut(m, 0.100f, 0.088f, 0.024f), THE(V2s, {{0.004f, 0.f}}, {{0.f, 0.006f}}, {{0.f, 0.020f}}, {{0.010f, 0.030f}}));
    chassis_lens(kit, e, 0.035f, 0.030f);
    BOTH(kit) {
        chassis_on(kit, "head");
        chassis_lens(kit, fr_face(v3(0.066f, Y(e.o) + 0.012f, Z(h) + 0.004f), unit(v3(0.46f, -1.f, 0.04f)), UP), 0.0190f, 0.030f);
        chassis_lens(kit, fr_face(v3(0.062f, Y(e.o) + 0.010f, Z(h) - 0.044f), unit(v3(0.42f, -1.f, -0.16f)), UP), 0.0125f, 0.026f);
        chassis_lens(kit, fr_face(v3(0.102f, Y(e.o) + 0.054f, Z(h) - 0.002f), unit(v3(1.f, -0.62f, 0.04f)), UP), 0.0140f, 0.026f);
        Fr c = fr_face(v3(0.108f, Y(f.o) - 0.076f, Z(h) - 0.036f), unit(v3(1.f, -0.08f, -0.24f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, c, chassis_corners(m, 0.124f, 0.062f, ((F4){{0.016f, 0.010f, 0.010f, 0.026f}})), 0.013f, 0.0035f, 0.010f, 0.001f);
        chassis_bolts(kit, fr_go(c, v3(0.f, 0.f, 0.013f)), THE(V2s, {{-0.048f, 0.018f}}, {{0.048f, 0.018f}}), 0.0040f);
        chassis_slots(kit, fr_go(c, v3(0.006f, -0.004f, 0.014f)), 0.044f, 0.018f, 4);
        // A jaw: an upper arm in a fork, and a toothed hook.
        V3 j = chassis_of(kit, "jaw_*");
        chassis_on(kit, "jaw_*");
        chassis_stuff(kit, MECH_FRAME);
        chassis_hub(kit, fr_face(j, UP, AHEAD), 0.022f, 0.052f);
        V3 a = v3(X(j) + 0.040f, Y(j) - 0.052f, Z(j) - 0.012f);
        Fr g = fr_along(j, a, UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_shell(kit, g, THE(Secs, {0.012f, chassis_sect(m, 0.015f, 0.018f, 0.018f, 0.006f, 2)}, {0.040f, chassis_sect(m, 0.018f, 0.020f, 0.020f, 0.007f, 2)}, {0.066f, chassis_sect(m, 0.012f, 0.014f, 0.014f, 0.005f, 2)}), 0.003f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_drum(kit, fr_face(v3(X(a), Y(a), Z(a) - 0.019f), UP, AHEAD), 0.0125f, 0.038f, 0.002f);
        V3s hook = THE(V3s, {{0.f, 0.f, 0.f}}, {{0.016f, -0.036f, -0.006f}}, {{0.012f, -0.076f, -0.016f}}, {{-0.010f, -0.110f, -0.030f}}, {{-0.030f, -0.130f, -0.042f}}, {{-0.052f, -0.144f, -0.054f}});
        V3s line = loft_curve(m, hook, chassis_small(kit) ? 3 : 1);
        size_t last = line.n - 1;
        // A blade: thick and round at its back, ground to an edge within, and drawn out to a point.
        Rows rings = ({ __auto_type of2 = line; MANY_OF(Rows, of2.n, i3, ({ V3 p = of2.p[i3]; ({ float t = (float)i3 / (float)last; V3 w = unit(sub(AT(line, least_of((i3 + 1), last)), AT(line, (i3 ? i3 - 1 : 0)))); Fr fr = fr_face(add(a, p), w, UP); float wide_ = 0.0195f * powf(1.f - t, 0.62f) + 0.0004f; float thick = 0.0125f * powf(1.f - t, 0.75f) + 0.0003f; EACH_OF(V3s, e4, KEPT(V2s, {{0.80f, 0.f}}, {{0.62f, 0.62f}}, {{0.10f, 0.78f}}, {{-0.45f, 0.42f}}, {{-1.15f, 0.f}}, {{-0.45f, -0.42f}}, {{0.10f, -0.78f}}, {{0.62f, -0.62f}}), ({ float x = X(e4); float y = Y(e4); fr_p(fr, v3(x * wide_, y * thick, 0.f)); })); }); })); });
        kit->rub = 0.7f;
        chassis_stuff(kit, MECH_STEEL);
        chassis_rings(kit, rings, true, true);
        kit->rub = 0.f;
        // What it is held in, and the ram that shuts it.
        V3 w = unit(sub(AT(line, 1), AT(line, 0)));
        chassis_stuff(kit, MECH_FRAME);
        chassis_shell(kit, fr_face(add(a, mul(w, -0.006f)), w, UP), THE(Secs, {0.f, chassis_sect(m, 0.017f, 0.014f, 0.014f, 0.005f, 2)}, {0.016f, chassis_sect(m, 0.019f, 0.0145f, 0.0145f, 0.005f, 2)}, {0.026f, chassis_sect(m, 0.0175f, 0.0125f, 0.0125f, 0.005f, 2)}), 0.002f);
        kit->rod = 0.50f;
        chassis_ram(kit, "piston_jaw_*", "head", add(j, v3(0.036f, 0.078f, 0.004f)), "jaw_*", add(a, v3(0.013f, 0.004f, 0.004f)), 0.0068f);
        kit->rod = 0.685f;
        chassis_on(kit, "jaw_*");
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(add(a, v3(0.008f, 0.004f, 0.004f))), v3(0.018f, 0.016f, 0.014f), 0.003f);
        chassis_on(kit, "head");
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(add(j, v3(0.028f, 0.078f, 0.004f))), v3(0.030f, 0.018f, 0.016f), 0.003f);
    }
#undef S_
}

static void back(Kit *kit, const char *number) {
    Mem *m = kit->m;
    V3 p = chassis_of(kit, "abdomen");
    chassis_on(kit, "abdomen");
    chassis_stuff(kit, MECH_FRAME);
    // Tilted up a little to its end; eight-sided, so that flat plates lie on it.
    Fr f = fr_face(v3(0.f, Y(p) + 0.045f, Z(p)), unit(v3(0.f, 1.f, 0.17f)), UP);
    F4s form = THE(F4s, ((F4){{0.0f, 0.090f, 0.070f, 0.070f}}), ((F4){{0.10f, 0.176f, 0.132f, 0.104f}}), ((F4){{0.25f, 0.214f, 0.172f, 0.120f}}), ((F4){{0.41f, 0.196f, 0.160f, 0.112f}}), ((F4){{0.53f, 0.142f, 0.112f, 0.084f}}), ((F4){{0.61f, 0.086f, 0.064f, 0.054f}}));
#define AT_(z_b) ({ size_t k_b = few(PARTED(form.n, q2, form.p[q2].c[0] <= z_b), 1, 5); F4 a_b = AT(form, k_b - 1); F4 b_b = AT(form, k_b); float t_b = (z_b - a_b.c[0]) / (b_b.c[0] - a_b.c[0]); v3(a_b.c[1] + (b_b.c[1] - a_b.c[1]) * t_b, a_b.c[2] + (b_b.c[2] - a_b.c[2]) * t_b, a_b.c[3] + (b_b.c[3] - a_b.c[3]) * t_b); })
    // Round it from low on its left over the top: seven corners of one section, `up` metres out.
#define AROUND_(z_d, up_d) ({ V3 of4 = AT_(z_d); float w_d = X(of4); float t_d = Y(of4); float w_d2 = w_d + up_d; float t_d2 = t_d + up_d; EACH_OF(V3s, e5, KEPT(V2s, {{w_d2 * 0.90f, -0.052f}}, {{w_d2, 0.006f}}, {{w_d2 * 0.62f, t_d2 * 0.80f}}, {{w_d2 * 0.22f, t_d2}}, {{-w_d2 * 0.22f, t_d2}}, {{-w_d2 * 0.62f, t_d2 * 0.80f}}), ({ float x_d = X(e5); float y_d = Y(e5); fr_p(f, v3(x_d, y_d, z_d)); })); })
    chassis_shell(kit, f, EACH_OF(Secs, e6, form, ({ float z = e6.c[0]; float w = e6.c[1]; float t = e6.c[2]; float b = e6.c[3]; ((Sec){z, chassis_sect(m, w * 0.80f, t * 0.80f, b, w * 0.40f, 2)}); })), 0.012f);
    chassis_on(kit, "abdomen");
    chassis_stuff(kit, MECH_DARK);
    chassis_shell(kit, f, THE(Secs, {0.05f, chassis_sect(m, 0.10f, 0.075f, 0.08f, 0.05f, 2)}, {0.06f, chassis_sect(m, 0.11f, 0.08f, 0.08f, 0.05f, 2)}), 0.002f);
    // What each row of them is screwed to.
    FOR(float, z, 0.045f, 0.126f, 0.190f, 0.280f, 0.342f, 0.420f, 0.480f, 0.545f) {
        V3 of7 = AT_(z);
        float w = X(of7);
        float t = Y(of7);
        V2s o = EACH_OF(V2s, e8, THE(V2s, {{w * 0.90f, -0.050f}}, {{w, 0.006f}}, {{w * 0.62f, t * 0.80f}}, {{w * 0.22f, t}}, {{-w * 0.22f, t}}, {{-w * 0.62f, t * 0.80f}}, {{-w, 0.006f}}, {{-w * 0.90f, -0.050f}}), ({ float x = X(e8); float y = Y(e8); v2(x * 1.045f, y > 0.01f ? y * 1.045f : y); }));
        chassis_on(kit, "abdomen");
        chassis_stuff(kit, MECH_FRAME);
        chassis_shell(kit, f, THE(Secs, {z - 0.007f, o}, {z + 0.007f, o}), 0.002f);
    }
    // Four rows of plates, each row a little over the next, with light in the gaps between them.
    V2s rows = THE(V2s, {{0.022f, 0.150f}}, {{0.166f, 0.302f}}, {{0.319f, 0.442f}}, {{0.458f, 0.566f}});
    EACH(V2, of9, rows) {
        float z0 = X(of9);
        float z1 = Y(of9);
        V3s a = AROUND_(z0, 0.004f);
        V3s b = AROUND_(z1, 0.013f);
        V3 back = fr_v(f, v3(0.f, 0.f, -1.f));
        // The top one, its middle let in.
        V2s o; Fr t = chassis_quad(m, (const V3[4]){AT(a, 3), AT(a, 4), AT(b, 4), AT(b, 3)}, back, 0.003f, &o);
        chassis_on(kit, "abdomen");
        chassis_stuff(kit, of9_i == 1 ? MECH_TRIM : MECH_ARMOR);
        chassis_panel(kit, t, o, 0.020f, 0.006f, 0.014f, of9_i == 1 ? -0.003f : 0.002f);
        if (of9_i == 0) {
            chassis_slots(kit, fr_go(t, v3(0.f, 0.f, 0.022f)), 0.030f, 0.034f, 3);
        } else if (of9_i == 1) {
            chassis_letters(kit, fr_go(t, v3(0.f, 0.002f, 0.017f)), number, 0.031f);
        } else if (of9_i == 2) {
            chassis_stripes(kit, fr_go(t, v3(-0.004f, 0.f, 0.022f)), 0.034f, 0.016f, 3);
        } else {
            chassis_bolts(kit, fr_go(t, v3(0.f, 0.f, 0.022f)), THE(V2s, {{0.f, -0.028f}}, {{0.f, 0.028f}}), 0.0046f);
        }
        BOTH(kit) {
            chassis_on(kit, "abdomen");
            // Shoulder.
            V2s o2; Fr q = chassis_quad(m, (const V3[4]){AT(a, 2), AT(a, 3), AT(b, 3), AT(b, 2)}, back, 0.004f, &o2);
            chassis_stuff(kit, MECH_ARMOR);
            chassis_panel(kit, q, o2, 0.022f, 0.007f, 0.014f, 0.002f);
            float w = ({ float sum10 = 0.f; EACH(V2, e11, o2) sum10 = mostf(sum10, fabsf(X(e11))); sum10; });
            float h = ({ float sum12 = 0.f; EACH(V2, e13, o2) sum12 = mostf(sum12, fabsf(Y(e13))); sum12; });
            chassis_bolts(kit, fr_go(q, v3(0.f, 0.f, 0.022f)), EACH_OF(V2s, e14, THE(V2s, {{-w * 0.62f, -h * 0.66f}}, {{w * 0.62f, -h * 0.66f}}, {{w * 0.62f, h * 0.66f}}, {{-w * 0.62f, h * 0.66f}}), ({ float x = X(e14); float y = Y(e14); of9_i == 0 ? v2(x * 0.6f, y * 0.8f) : v2(x * 0.9f, y); })), 0.0040f);
            if (of9_i == 1) {
                chassis_stuff(kit, MECH_FRAME);
                chassis_louvres(kit, fr_go(q, v3(0.f, 0.f, 0.016f)), w * 1.0f, h * 1.0f, 5, 0.014f);
            }
            if (of9_i == 2) {
                chassis_stuff(kit, MECH_ARMOR);
                chassis_hatch(kit, fr_go(q, v3(0.f, 0.f, 0.023f)), w * 0.9f, h * 0.9f);
            }
            // Side: hung lower, cut away toward the ground.
            V2s o3; Fr q2 = chassis_quad(m, (const V3[4]){AT(a, 0), AT(a, 1), AT(b, 1), AT(b, 0)}, back, 0.003f, &o3);
            chassis_stuff(kit, MECH_TRIM);
            chassis_plate(kit, fr_go(q2, v3(0.f, 0.f, -0.004f)), o3, 0.014f, 0.004f);
            V2s o4; Fr q3 = chassis_quad(m, (const V3[4]){AT(a, 1), AT(a, 2), AT(b, 2), AT(b, 1)}, back, 0.004f, &o4);
            if (of9_i == 3) {
                o4 = chassis_inset(m, o4, 0.002f);
            }
            chassis_stuff(kit, MECH_ARMOR);
            chassis_panel(kit, q3, o4, 0.024f, 0.007f, 0.015f, -0.003f);
            float w2 = ({ float sum15 = 0.f; EACH(V2, e16, o4) sum15 = mostf(sum15, fabsf(X(e16))); sum15; });
            if (of9_i == 0 || of9_i == 2) {
                chassis_slots(kit, fr_go(q3, v3(0.f, 0.010f, 0.0225f)), w2 * 0.8f, 0.040f, 5);
            }
            if (of9_i == 1) {
                chassis_print(kit, fr_turn(fr_go(q3, v3(0.f, 0.f, 0.0225f)), 2, 90.f), "HV 400", 0.016f);
            }
        }
        if (of9_i < 3) {
            float z = (z1 + AT(rows, of9_i + 1).c[0]) / 2.f;
            V3 of17 = AT_(z);
            float w = X(of17);
            float t2 = Y(of17);
            chassis_on(kit, "abdomen");
            chassis_glow(kit, fr_v(f, v3(0.f, -0.045f, 0.f)));
            chassis_shell(kit, f, THE(Secs, {z - 0.004f, chassis_sect(m, w * 0.60f, t2 * 0.985f, 0.f, w * 0.40f, 2)}, {z + 0.004f, chassis_sect(m, w * 0.60f, t2 * 0.985f, 0.f, w * 0.40f, 2)}), 0.001f);
        }
    }
    chassis_on(kit, "abdomen");
    chassis_stuff(kit, MECH_ARMOR);
    Fr u = fr_face(fr_p(f, v3(0.f, -0.106f, 0.27f)), fr_v(f, v3(0.f, -1.f, 0.f)), fr_v(f, v3(0.f, 0.f, -1.f)));
    chassis_panel(kit, u, chassis_corners(m, 0.200f, 0.300f, ((F4){{0.05f, 0.05f, 0.05f, 0.05f}})), 0.020f, 0.006f, 0.018f, 0.002f);
    // What drives it: an outlet between fins at the end.
    Fr e = fr_go(f, v3(0.f, 0.004f, 0.590f));
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, e, THE(V2s, {{0.060f, -0.02f}}, {{0.066f, 0.f}}, {{0.066f, 0.014f}}, {{0.058f, 0.020f}}, {{0.058f, 0.032f}}, {{0.052f, 0.060f}}, {{0.046f, 0.060f}}, {{0.040f, 0.030f}}));
    chassis_glow(kit, mul(e.z, -0.035f));
    chassis_turned(kit, e, THE(V2s, {{0.041f, 0.030f}}, {{0.030f, 0.034f}}, {{0.f, 0.036f}}));
    BOTH(kit) {
        chassis_on(kit, "abdomen");
        Fr g = fr_turn(fr_go(f, v3(0.090f, 0.050f, 0.520f)), 2, -38.f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_plate(kit, fr_side(g, v3(0.f, -1.f, 0.f), v3(0.f, 0.004f, 0.05f)), THE(V2s, {{-0.012f, -0.055f}}, {{0.060f, -0.010f}}, {{0.060f, 0.050f}}, {{0.020f, 0.066f}}, {{-0.012f, 0.050f}}), 0.009f, 0.003f);
        V3 b = chassis_of(kit, "hull");
        V3 a = chassis_of(kit, "abdomen");
        chassis_ram(kit, "piston_back_*", "hull", add(b, v3(0.108f, 0.150f, 0.034f)), "abdomen", add(a, v3(0.128f, 0.118f, 0.040f)), 0.0115f);
    }
#undef AT_
#undef AROUND_
}

static void leg(Kit *kit, size_t i, const char *number) {
    Mem *m = kit->m;
    V3 c = chassis_of(kit, rig_words(m, "%s_%zu_*", "coxa", i));
    V3 f = chassis_of(kit, rig_words(m, "%s_%zu_*", "femur", i));
    V3 t = chassis_of(kit, rig_words(m, "%s_%zu_*", "tibia", i));
    V3 a = chassis_of(kit, rig_words(m, "%s_%zu_*", "foot", i));
#define ON_(n_b) rig_words(m, "%s_%zu_*", n_b, i)
    // Its plane stands upright; the hinges go across it.
    V3 d = unit(v3(X(f) - X(c), Y(f) - Y(c), 0.f));
    V3 across = cross(UP, d);
    // The first pair is the heaviest: it strikes.
    float big = i == 1 ? 1.17f : 1.f;
#define SECT_(w_c, f_c, b_c, c_c, n_c) chassis_sect(m, w_c * big, f_c * big, b_c * big, c_c * big, n_c)
    // ---- what holds it to the hull, and the hip that turns it
    chassis_on(kit, "hull");
    chassis_stuff(kit, MECH_FRAME);
    chassis_tube(kit, THE(V3s, {{X(c) * 0.40f, Y(c) * 0.86f, Z(c) - 0.004f}}, {{X(c), Y(c), Z(c)}}), 0.032f, 0.f, 8);
    chassis_on(kit, ON_("coxa"));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_at(c), 0.050f, 0.136f);
    // A cap over it, screwed down.
    chassis_stuff(kit, MECH_ARMOR);
    chassis_turned(kit, fr_at(add(c, v3(0.f, 0.f, 0.064f))), THE(V2s, {{0.043f, 0.f}}, {{0.043f, 0.006f}}, {{0.039f, 0.010f}}, {{0.026f, 0.011f}}, {{0.024f, 0.009f}}, {{0.017f, 0.009f}}, {{0.015f, 0.012f}}, {{0.f, 0.013f}}));
    if (chassis_small(kit)) {
        for (size_t q = 0; q < 6; q++) {
            float s = sinf((float)q / 6.f * FTAU), k = cosf((float)q / 6.f * FTAU);
            chassis_bolt(kit, fr_at(add(c, v3(k * 0.0325f, s * 0.0325f, 0.0742f))), 0.0036f);
        }
    }
    Fr g = fr_along(c, f, UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_shell(kit, g, THE(Secs, {0.030f, SECT_(0.0429f, 0.0482f, 0.0509f, 0.0161f, 2)}, {0.070f, SECT_(0.0482f, 0.0536f, 0.0563f, 0.0188f, 2)}, {0.094f, SECT_(0.0402f, 0.0429f, 0.0456f, 0.0134f, 2)}), 0.005f);
    FOR(float, s, -1.f, 1.f) {
        chassis_stuff(kit, MECH_FRAME);
        chassis_plate(kit, fr_face(add(f, mul(across, s * 0.036f)), mul(across, s), UP), chassis_cut(m, 0.086f, 0.080f, 0.022f), 0.014f, 0.004f);
    }
    // ---- up to the knee
    chassis_on(kit, ON_("femur"));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(f, across, UP), 0.038f, 0.068f);
    Fr g2 = fr_along(f, t, UP);
    float l = len(sub(t, f));
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, g2, THE(Secs, {0.014f, SECT_(0.0241f, 0.0322f, 0.0322f, 0.0107f, 2)}, {l * 0.5f, SECT_(0.0281f, 0.0348f, 0.0348f, 0.0121f, 2)}, {l - 0.016f, SECT_(0.0228f, 0.0295f, 0.0295f, 0.0094f, 2)}), 0.004f);
    Secs sh = THE(Secs, {0.044f, SECT_(0.0402f, 0.0509f, 0.0268f, 0.0174f, 3)}, {0.090f, SECT_(0.0509f, 0.0697f, 0.0295f, 0.0228f, 3)}, {l * 0.60f, SECT_(0.0482f, 0.0670f, 0.0295f, 0.0214f, 3)}, {l * 0.86f, SECT_(0.0362f, 0.0456f, 0.0241f, 0.0161f, 3)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, g2, sh, 0.005f, THE(Floats, l * 0.68f), 0.0045f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, g2, sh, v2(0.062f, l * 0.63f), v2(50.f, 130.f), 0.007f, 0.0024f);
        // No two of them were mended alike.
        if (i == 1) {
            chassis_letters(kit, fr_turn(fr_go(c2, v3(0.f, 0.014f, 0.0004f)), 2, 180.f), number, 0.0215f);
        } else if (i == 2) {
            chassis_slots(kit, fr_go(c2, v3(0.f, 0.020f, 0.0004f)), 0.040f, 0.026f, 5);
        } else if (i == 3) {
            chassis_hatch(kit, fr_go(c2, v3(0.f, 0.010f, 0.f)), 0.036f, 0.050f);
        } else {
            chassis_stripes(kit, fr_go(c2, v3(0.f, 0.040f, 0.0004f)), 0.040f, 0.014f, 4);
            chassis_slots(kit, fr_go(c2, v3(0.f, 0.010f, 0.0004f)), 0.040f, 0.018f, 5);
        }
        chassis_studs(kit, THE(V2s, {{0.10f, 0.25f}}, {{0.10f, 0.75f}}, {{0.92f, 0.25f}}, {{0.92f, 0.75f}}), 0.0036f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_clad(kit, g2, sh, v2(0.060f, l * 0.62f), v2(222.f, 318.f), 0.005f, 0.002f);
    }
    FOR(float, s, -1.f, 1.f) {
        Fr q = fr_side(g2, v3(s, 0.f, 0.f), v3(s * 0.0495f * big, 0.018f, l * 0.42f));
        chassis_stuff(kit, MECH_TRIM);
        chassis_panel(kit, q, chassis_corners(m, 0.064f, 0.150f, ((F4){{0.016f, 0.018f, 0.018f, 0.016f}})), 0.010f, 0.003f, 0.010f, -0.002f);
        chassis_bolts(kit, fr_go(q, v3(0.f, 0.f, 0.010f)), THE(V2s, {{0.f, -0.062f}}, {{0.f, 0.062f}}), 0.0044f);
        if (i == 1) {
            chassis_stuff(kit, MECH_ARMOR);
            chassis_panel(kit, fr_go(q, v3(0.f, 0.f, 0.009f)), chassis_corners(m, 0.044f, 0.094f, ((F4){{0.010f, 0.014f, 0.014f, 0.010f}})), 0.009f, 0.003f, 0.008f, 0.001f);
        }
    }
    // ---- down to the foot
    chassis_on(kit, ON_("tibia"));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(t, across, UP), 0.047f, 0.098f);
    Fr h = fr_along(t, a, d);
    float n = len(sub(a, t));
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, h, THE(Secs, {0.010f, SECT_(0.0268f, 0.0348f, 0.0348f, 0.0107f, 2)}, {n * 0.4f, SECT_(0.0268f, 0.0322f, 0.0322f, 0.0107f, 2)}, {n - 0.010f, SECT_(0.0174f, 0.0214f, 0.0214f, 0.0067f, 2)}), 0.004f);
    Secs sh2 = THE(Secs, {0.030f, SECT_(0.0402f, 0.0563f, 0.0134f, 0.0174f, 3)}, {0.085f, SECT_(0.0482f, 0.0750f, 0.0214f, 0.0214f, 3)}, {n * 0.44f, SECT_(0.0402f, 0.0590f, 0.0214f, 0.0188f, 3)}, {n * 0.76f, SECT_(0.0268f, 0.0362f, 0.0174f, 0.0121f, 3)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, h, sh2, 0.005f, THE(Floats, n * 0.30f, n * 0.56f), 0.0045f);
    if (chassis_small(kit)) {
        // Shin: a plate down either side, one below them round its front, and rings where the lower leg slides in.
        FOR(V2, a2, {{-20.f, 56.f}}, {{124.f, 200.f}}) {
            chassis_stuff(kit, i == 3 ? MECH_TRIM : MECH_ARMOR);
            chassis_clad(kit, h, sh2, v2(0.075f, n * 0.42f), a2, 0.006f, 0.0022f);
            chassis_studs(kit, THE(V2s, {{0.08f, 0.5f}}, {{0.92f, 0.5f}}), 0.0036f);
        }
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, h, sh2, v2(n * 0.45f, n * 0.545f), v2(30.f, 150.f), 0.006f, 0.0022f);
        chassis_slots(kit, c2, 0.034f, 0.018f, 4);
        chassis_stuff(kit, MECH_TRIM);
        chassis_clad(kit, h, sh2, v2(n * 0.60f, n * 0.70f), v2(20.f, 160.f), 0.004f, 0.0015f);
        FOR(float, z, 0.79f, 0.835f) {
            chassis_stuff(kit, MECH_STEEL);
            chassis_pipe(kit, fr_go(h, v3(0.f, 0.f, n * z)), 0.0285f, 0.018f, 0.012f, 0.003f);
        }
    }
    Fr q = fr_side(h, v3(0.f, 1.f, 0.f), v3(0.f, 0.0745f * big, n * 0.17f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, fr_go(q, v3(0.f, -0.030f, -0.006f)), chassis_corners(m, 0.050f, 0.118f, ((F4){{0.012f, 0.016f, 0.016f, 0.012f}})), 0.012f, 0.004f, 0.007f, -0.002f);
    chassis_glow(kit, mul(q.z, -0.014f));
    chassis_plate(kit, fr_go(q, v3(0.f, -0.030f, 0.003f)), chassis_cut(m, 0.008f, 0.052f, 0.003f), 0.0035f, 0.001f);
    // A guard over the knee, and a fin behind the shin.
    Fr kn = fr_face(add(t, add(mul(d, 0.040f * big), v3(0.f, 0.f, 0.034f * big))), unit(add(mul(d, 1.f), v3(0.f, 0.f, 0.8f))), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, kn, THE(V2s, {{-0.026f, -0.052f}}, {{0.026f, -0.052f}}, {{0.042f, -0.014f}}, {{0.036f, 0.034f}}, {{0.018f, 0.052f}}, {{-0.018f, 0.052f}}, {{-0.036f, 0.034f}}, {{-0.042f, -0.014f}}), 0.016f, 0.005f, 0.010f, 0.002f);
    chassis_bolts(kit, fr_go(kn, v3(0.f, 0.f, 0.018f)), THE(V2s, {{0.f, -0.034f}}, {{0.f, 0.032f}}), 0.0044f);
    chassis_ram(kit, rig_words(m, "piston_lift_%zu_*", i), ON_("coxa"), add(c, add(mul(d, 0.074f), v3(0.f, 0.f, -0.064f))), ON_("femur"), fr_p(g2, v3(0.f, -0.040f, l * 0.40f)), 0.0135f);
    chassis_ram(kit, rig_words(m, "piston_knee_%zu_*", i), ON_("femur"), fr_p(g2, v3(0.f, -0.046f, l * 0.10f)), ON_("tibia"), fr_p(h, v3(0.f, -0.040f, n * 0.115f)), 0.0125f);
    chassis_on(kit, ON_("tibia"));
    chassis_cable(kit, THE(V3s, fr_p(h, v3(0.019f, -0.030f, n * 0.10f)), fr_p(h, v3(0.023f, -0.040f, n * 0.35f)), fr_p(h, v3(0.020f, -0.032f, n * 0.62f)), fr_p(h, v3(0.010f, -0.010f, n * 0.84f))), 0.0045f);
    chassis_cable(kit, THE(V3s, fr_p(h, v3(-0.019f, -0.030f, n * 0.10f)), fr_p(h, v3(-0.023f, -0.040f, n * 0.35f)), fr_p(h, v3(-0.020f, -0.032f, n * 0.62f)), fr_p(h, v3(-0.010f, -0.010f, n * 0.84f))), 0.0045f);
    // ---- the foot: a short shank, a pad, and three thick claws that arch over and down
    chassis_on(kit, ON_("foot"));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(a, across, UP), 0.028f, 0.062f);
    V3 mid = add(a, add(mul(d, 0.036f), v3(0.f, 0.f, -Z(a))));
    Fr k = fr_along(a, add(mid, v3(0.f, 0.f, 0.050f)), d);
    float n2 = len(sub(add(mid, v3(0.f, 0.f, 0.050f)), a));
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, k, THE(Secs, {0.010f, SECT_(0.0190f, 0.0220f, 0.0220f, 0.0080f, 2)}, {n2, SECT_(0.0190f, 0.0210f, 0.0210f, 0.0080f, 2)}), 0.003f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, k, THE(Secs, {0.022f, SECT_(0.0240f, 0.0310f, 0.0200f, 0.0094f, 2)}, {0.058f, SECT_(0.0300f, 0.0430f, 0.0230f, 0.0121f, 2)}, {n2 * 0.78f, SECT_(0.0240f, 0.0310f, 0.0200f, 0.0094f, 2)}), 0.004f, THE(Floats, 0.050f), 0.004f);
    Fr end = ((Fr){v3(X(mid), Y(mid), 0.f), mul(across, -1.f), d, UP});
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, end, THE(V2s, {{0.026f, 0.016f}}, {{0.031f, 0.020f}}, {{0.036f, 0.034f}}, {{0.036f, 0.054f}}, {{0.028f, 0.066f}}));
    chassis_stuff(kit, MECH_RUBBER);
    chassis_turned(kit, end, THE(V2s, {{0.022f, 0.f}}, {{0.0265f, 0.004f}}, {{0.0280f, 0.017f}}));
    chassis_ram(kit, rig_words(m, "piston_ankle_%zu_*", i), ON_("tibia"), fr_p(h, v3(0.f, -0.026f, len(sub(a, t)) * 0.70f)), ON_("foot"), fr_p(end, v3(0.f, -0.032f, 0.078f)), 0.0072f);
    chassis_on(kit, ON_("foot"));
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, ((Fr){fr_p(end, v3(0.f, -0.024f, 0.076f)), end.x, end.y, end.z}), v3(0.014f, 0.026f, 0.016f), 0.003f);
    FOR(V2, of3, {{-36.f, 1.22f}}, {{36.f, 1.22f}}, {{180.f, 1.02f}}) {
        float deg_ = X(of3);
        float long_ = Y(of3);
        Fr q2 = fr_turn(end, 2, deg_);
#define AT_(r_e, z_e) fr_p(q2, v3(0.f, 0.020f + (r_e - 0.020f) * long_, z_e))
        V3 p0 = AT_(0.016f, 0.040f);
        V3 p1 = AT_(0.066f, 0.056f);
        V3 p2 = AT_(0.116f, 0.f);
        Fr up = fr_along(p0, p1, UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_shell(kit, up, THE(Secs, {0.f, SECT_(0.0165f, 0.0150f, 0.0150f, 0.0055f, 2)}, {len(sub(p1, p0)) * 0.6f, SECT_(0.0190f, 0.0185f, 0.0160f, 0.0062f, 2)}, {len(sub(p1, p0)) - 0.008f, SECT_(0.0160f, 0.0145f, 0.0140f, 0.0050f, 2)}), 0.0025f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_drum(kit, fr_face(sub(p1, mul(q2.x, 0.021f)), q2.x, UP), 0.0185f, 0.042f, 0.003f);
        if (chassis_small(kit)) {
            chassis_stuff(kit, MECH_STEEL);
            chassis_drum(kit, fr_face(sub(p1, mul(q2.x, 0.0225f)), q2.x, UP), 0.0085f, 0.045f, 0.0015f);
        }
        // The claw: a hook with a round back and a flat sole.
        kit->rub = 0.6f;
        V3s line = loft_curve(m, THE(V3s, p1, AT_(0.092f, 0.047f), AT_(0.109f, 0.022f), p2), chassis_small(kit) ? 3 : 1);
        size_t last = line.n - 1;
        Rows rings = ({ __auto_type of5 = line; MANY_OF(Rows, of5.n, i6, ({ V3 p = of5.p[i6]; ({ float t2 = (float)i6 / (float)last; V3 w = unit(sub(AT(line, least_of((i6 + 1), last)), AT(line, (i6 ? i6 - 1 : 0)))); Fr fr = ((Fr){p, q2.x, cross(w, q2.x), w}); float a2 = 0.0160f * powf(1.f - t2, 0.55f) + 0.0012f; float b = 0.0175f * powf(1.f - t2, 0.55f) + 0.0012f; EACH_OF(V3s, e7, chassis_sect(m, a2, b, b * 0.8f, a2 * 0.55f, 1), ({ float x = X(e7); float y = Y(e7); fr_p(fr, v3(x, y, 0.f)); })); }); })); });
        chassis_stuff(kit, MECH_STEEL);
        chassis_rings(kit, rings, true, true);
        kit->rub = 0.f;
    }
#undef ON_
#undef SECT_
#undef AT_
}
