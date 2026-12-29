// A walker eight metres high: src/mech/walker.rs in C.
#include "mech/kit.h"

static const V3 AHEAD = {{0.f, -1.f, 0.f}};
static const V3 UP = {{0.f, 0.f, 1.f}};
static const V3 ASIDE = {{1.f, 0.f, 0.f}};
static const F4 WELL = ((F4){{0.355f, -0.34f, 1.92f, 3.02f}});
static V2 tube(size_t i);
static void hips(Kit *kit);
static void hull(Kit *kit, const char *number);
static void seat(Kit *kit, Fr f);
static void cockpit(Kit *kit);
static void turret(Kit *kit);
static void leg(Kit *kit);
static void foot(Kit *kit);
static void arm(Kit *kit, const char *number);
static void rotary(Kit *kit);
static void cannon(Kit *kit);
static void pod(Kit *kit);

/// Where each arm's barrel turns or slides, and which way.
void chassis_walker(Kit *kit, const char *number) {
    Mem *m = kit->m;
    chassis_bone(kit, "root", "", v3(0.f, 0.f, 0.f));
    chassis_bone(kit, "pelvis", "root", v3(0.f, 0.15f, 4.10f));
    chassis_bone(kit, "torso", "pelvis", v3(0.f, 0.10f, 4.66f));
    chassis_bone(kit, "cockpit", "torso", v3(0.f, -0.66f, 6.42f));
    chassis_bone(kit, "turret", "torso", v3(0.f, -1.62f, 4.92f));
    BOTH(kit) {
        chassis_bone(kit, "thigh_*", "pelvis", v3(0.92f, 0.18f, 4.08f));
        chassis_bone(kit, "calf_*", "thigh_*", v3(1.06f, -0.62f, 2.98f));
        chassis_bone(kit, "shank_*", "calf_*", v3(1.10f, 0.86f, 1.86f));
        chassis_bone(kit, "foot_*", "shank_*", v3(1.12f, -0.10f, 0.52f));
        chassis_bone(kit, "toe_in_*", "foot_*", v3(0.92f, -0.46f, 0.26f));
        chassis_bone(kit, "toe_out_*", "foot_*", v3(1.36f, -0.44f, 0.26f));
        chassis_bone(kit, "toe_back_*", "foot_*", v3(1.12f, 0.30f, 0.26f));
        chassis_bone(kit, "arm_*", "torso", v3(1.62f, 0.16f, 5.98f));
        chassis_bone(kit, "gun_*", "arm_*", v3(2.06f, 0.30f, 4.98f));
        chassis_bone(kit, "barrel_*", "gun_*", v3(2.06f, -1.18f, 4.92f));
        chassis_bone(kit, "pod_*", "torso", v3(1.06f, 0.62f, 6.72f));
        chassis_bone(kit, "hatch_*", "pod_*", v3(1.06f, -0.10f, 7.50f));
        for (size_t i = 0; i < 6; i++) {
            V2 of1 = tube(i);
            float x = X(of1);
            float z = Y(of1);
            chassis_bone(kit, rig_words(m, "missile_%zu_*", i + 1), "pod_*", v3(1.06f + x, 0.02f, 7.16f + z));
        }
    }
    hips(kit);
    hull(kit, number);
    cockpit(kit);
    turret(kit);
    BOTH(kit) {
        leg(kit);
        foot(kit);
        arm(kit, number);
        if (chassis_right(kit)) {
            rotary(kit);
        } else {
            cannon(kit);
        }
        pod(kit);
    }
}

/// Where the tubes of a pod are about its middle: three across, two up.
static V2 tube(size_t i) {
    return v2(((float)(i % 3) - 1.f) * 0.222f, (0.5f - (float)(i / 3)) * 0.262f);
}

static void hips(Kit *kit) {
    Mem *m = kit->m;
    chassis_on(kit, "pelvis");
    chassis_stuff(kit, MECH_FRAME);
    Fr f = fr_face(v3(0.f, 0.72f, 4.06f), AHEAD, UP);
    chassis_lined(kit, f, THE(Secs, {0.f, chassis_sect(m, 0.42f, 0.22f, 0.26f, 0.10f, 2)}, {0.20f, chassis_sect(m, 0.60f, 0.30f, 0.36f, 0.14f, 2)}, {0.95f, chassis_sect(m, 0.60f, 0.30f, 0.36f, 0.14f, 2)}, {1.18f, chassis_sect(m, 0.40f, 0.20f, 0.26f, 0.10f, 2)}), 0.04f, THE(Floats, 0.34f, 0.80f), 0.03f);
    // The ring its hull turns on.
    Fr r = fr_at(v3(0.f, 0.10f, 4.30f));
    chassis_turned(kit, r, THE(V2s, {{0.66f, 0.f}}, {{0.72f, 0.04f}}, {{0.72f, 0.13f}}, {{0.62f, 0.15f}}, {{0.62f, 0.20f}}, {{0.70f, 0.22f}}, {{0.70f, 0.30f}}, {{0.64f, 0.33f}}));
    if (chassis_small(kit)) {
        for (size_t i = 0; i < 16; i++) {
            float s = sinf((float)i / 16.f * FTAU), c = cosf((float)i / 16.f * FTAU);
            chassis_bolt(kit, fr_face(v3(0.72f * c, 0.10f + 0.72f * s, 4.385f), v3(c, s, 0.f), UP), 0.026f);
        }
    }
    Fr front = fr_face(v3(0.f, -0.44f, 4.03f), unit(v3(0.f, -1.f, -0.10f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, front, THE(V2s, {{-0.20f, -0.46f}}, {{0.20f, -0.46f}}, {{0.40f, -0.12f}}, {{0.44f, 0.22f}}, {{-0.44f, 0.22f}}, {{-0.40f, -0.12f}}), 0.13f, 0.035f, 0.085f, 0.012f);
    chassis_stripes(kit, fr_go(front, v3(0.f, 0.066f, 0.142f)), 0.44f, 0.085f, 5);
    chassis_bolts(kit, fr_go(front, v3(0.f, 0.f, 0.13f)), THE(V2s, {{-0.385f, 0.175f}}, {{0.385f, 0.175f}}, {{-0.165f, -0.415f}}, {{0.165f, -0.415f}}), 0.024f);
    Fr back = fr_face(v3(0.f, 0.70f, 4.04f), unit(v3(0.f, 1.f, -0.06f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, back, chassis_cut(m, 0.72f, 0.56f, 0.12f), 0.11f, 0.03f, 0.08f, -0.012f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, fr_go(back, v3(0.f, 0.f, 0.085f)), 0.44f, 0.30f, 5, 0.07f);
    BOTH(kit) {
        chassis_on(kit, "pelvis");
        Fr s = fr_face(v3(0.46f, 0.15f, 4.36f), unit(v3(0.55f, 0.f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, fr_go(s, v3(0.06f, 0.f, -0.04f)), chassis_corners(m, 0.34f, 0.86f, ((F4){{0.10f, 0.10f, 0.04f, 0.04f}})), 0.07f, 0.022f, 0.05f, 0.f);
        chassis_hose(kit, "pelvis", v3(0.34f, 0.80f, 4.16f), v3(0.35f, 1.f, 0.1f), "torso", v3(0.30f, 1.02f, 4.98f), v3(0.5f, 0.6f, -1.f), 0.20f, 0.040f);
    }
}

static void hull(Kit *kit, const char *number) {
    Mem *m = kit->m;
    chassis_on(kit, "torso");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_at(v3(0.f, 0.10f, 4.62f)), THE(V2s, {{0.56f, 0.f}}, {{0.62f, 0.04f}}, {{0.62f, 0.16f}}, {{0.54f, 0.20f}}, {{0.54f, 0.34f}}));
    // The hull itself runs from behind to its nose.
    Fr f = fr_face(v3(0.f, 1.24f, 5.66f), AHEAD, UP);
#define S_(w_b, t_b, b_b, c_b) chassis_sect(m, w_b, t_b, b_b, c_b, 2)
    F5s form = THE(F5s, ((F5){{0.0f, 0.62f, 0.44f, 0.46f, 0.16f}}), ((F5){{0.22f, 0.86f, 0.72f, 0.70f, 0.22f}}), ((F5){{0.80f, 0.98f, 0.86f, 0.78f, 0.26f}}), ((F5){{1.60f, 0.98f, 0.86f, 0.80f, 0.26f}}), ((F5){{2.10f, 0.86f, 0.72f, 0.80f, 0.24f}}), ((F5){{2.70f, 0.62f, 0.34f, 0.74f, 0.18f}}), ((F5){{3.16f, 0.42f, 0.04f, 0.64f, 0.12f}}), ((F5){{3.34f, 0.32f, -0.08f, 0.54f, 0.09f}}));
    Secs core = EACH_OF(Secs, e2, form, ({ float z = e2.c[0]; float w = e2.c[1]; float t = e2.c[2]; float b = e2.c[3]; float c = e2.c[4]; ((Sec){z, S_((w * 0.94f), (t - 0.05f * (0.4f + mostf(t, 0.f))), (b * 0.95f), c)}); }));
    // Cut out for the seat: its walls stand upright, its floor is level. No wider than the hull is there, which its nose is not: it
    // would lie folded over its own edge.
#define HOLED_(z_d, on_d) ({ V2s o_d = chassis_across(m, core, z_d); float h_d = leastf(WELL.c[0] - (z_d - WELL.c[2]) * 0.05f, X(AT(o_d, 2)) - 0.012f); float top_d = Y(AT(o_d, 2)); float low_d = on_d ? WELL.c[1] : top_d; FOR(V2, p_d, {{h_d, top_d}}, {{h_d - 0.02f, low_d}}, {{0.02f - h_d, low_d}}, {{-h_d, top_d}}) { o_d = chassis_put_in(m, o_d, 3 + p_d_i, p_d); } ((Sec){z_d, o_d}); })
    Secs all = {0};
    for (size_t i = 0; i < core.n; i++) if (core.p[i].z < WELL.c[2] || core.p[i].z > WELL.c[3]) PUSH(m, all, HOLED_(core.p[i].z, false));
    FOR(SecOn, cut, {WELL.c[2] - 0.003f, false}, {WELL.c[2], true}, {2.10f, true}, {2.70f, true}, {WELL.c[3], true}, {WELL.c[3] + 0.003f, false}) PUSH(m, all, HOLED_(cut.z, cut.on));
    chassis_sorted(all);
    chassis_shell(kit, f, all, 0.03f);
    seat(kit, f);
    // Laid over it: sheets over the haunch, the flank and down the nose, each with something let into it.
    if (chassis_small(kit)) {
        FOR(float, l, -1.f, 1.f) {
#define TURN_(a_e, b_e) (l > 0.f ? v2(a_e, b_e) : v2(180.f - b_e, 180.f - a_e))
            chassis_stuff(kit, MECH_ARMOR);
            Fr c = chassis_clad(kit, f, core, v2(0.26f, 0.98f), TURN_(24.f, 62.f), 0.045f, 0.015f);
            chassis_slots(kit, fr_go(c, v3(0.f, 0.10f, 0.002f)), 0.30f, 0.13f, 6);
            chassis_studs(kit, THE(V2s, {{0.08f, 0.2f}}, {{0.08f, 0.8f}}, {{0.92f, 0.2f}}, {{0.92f, 0.8f}}), 0.024f);
            chassis_stuff(kit, MECH_ARMOR);
            chassis_clad(kit, f, core, v2(1.06f, 1.66f), TURN_(22.f, 60.f), 0.045f, 0.015f);
            chassis_studs(kit, THE(V2s, {{0.10f, 0.2f}}, {{0.10f, 0.8f}}, {{0.90f, 0.2f}}, {{0.90f, 0.8f}}), 0.024f);
            chassis_stuff(kit, MECH_ARMOR);
            chassis_clad(kit, f, core, v2(2.42f, 3.02f), TURN_(-6.f, 30.f), 0.040f, 0.014f);
            chassis_stuff(kit, MECH_TRIM);
            chassis_clad(kit, f, core, v2(2.30f, 2.38f), TURN_(-20.f, 60.f), 0.030f, 0.010f);
        }
    }
    // Plates over it, sharp-edged, with gaps between.
    BOTH(kit) {
        chassis_on(kit, "torso");
        // Cheeks: from the shoulder down to the nose.
        Fr a = fr_face(v3(0.79f, -1.00f, 5.42f), unit(v3(1.f, -0.40f, 0.04f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, a, THE(V2s, {{-0.78f, -0.40f}}, {{0.30f, -0.56f}}, {{0.52f, -0.40f}}, {{0.54f, 0.34f}}, {{0.36f, 0.52f}}, {{-0.20f, 0.36f}}, {{-0.80f, -0.04f}}), 0.11f, 0.035f, 0.08f, 0.012f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_panel(kit, fr_go(a, v3(0.10f, -0.06f, 0.10f)), chassis_corners(m, 0.50f, 0.42f, ((F4){{0.05f, 0.08f, 0.05f, 0.08f}})), 0.045f, 0.014f, 0.05f, -0.012f);
        chassis_bolts(kit, fr_go(a, v3(0.f, 0.f, 0.11f)), THE(V2s, {{-0.70f, -0.34f}}, {{0.26f, -0.49f}}, {{0.46f, 0.28f}}, {{0.32f, 0.43f}}), 0.026f);
        if (chassis_right(kit)) {
            chassis_stripes(kit, fr_go(a, v3(-0.06f, -0.37f, 0.123f)), 0.34f, 0.085f, 5);
        }
        chassis_letters(kit, fr_go(a, v3(0.10f, -0.06f, 0.134f)), number, 0.195f);
        chassis_seam(kit, fr_go(a, v3(0.f, 0.f, 0.123f)), THE(V2s, {{-0.20f, 0.27f}}, {{-0.20f, -0.10f}}, {{-0.30f, -0.20f}}, {{-0.30f, -0.36f}}), 0.012f);
        chassis_seam(kit, fr_go(a, v3(0.f, 0.f, 0.123f)), THE(V2s, {{0.40f, -0.30f}}, {{0.40f, 0.33f}}), 0.012f);
        chassis_print(kit, fr_go(a, v3(-0.35f, 0.01f, 0.123f)), "UNIT 4", 0.040f);
        chassis_hatch(kit, fr_go(a, v3(-0.54f, -0.18f, 0.121f)), 0.20f, 0.18f);
        chassis_print(kit, fr_go(a, v3(0.26f, -0.40f, 0.123f)), "HYD 2", 0.032f);
        chassis_grab(kit, fr_go(a, v3(0.10f, 0.27f, 0.115f)), 0.22f, 0.06f, 0.012f);
        // Behind the arm: an intake, and what lies over it.
        Fr q = fr_face(v3(0.955f, 0.66f, 5.62f), unit(v3(1.f, 0.12f, 0.f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, q, chassis_corners(m, 0.86f, 1.02f, ((F4){{0.16f, 0.20f, 0.10f, 0.16f}})), 0.10f, 0.03f, 0.075f, 0.f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, fr_go(q, v3(0.02f, -0.04f, 0.075f)), 0.52f, 0.62f, 7, 0.11f);
        // Shoulders: a slab over the hull on either side of its spine.
        Fr t = fr_face(v3(0.50f, 0.36f, 6.50f), unit(v3(0.24f, 0.02f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, t, chassis_corners(m, 0.76f, 1.30f, ((F4){{0.12f, 0.18f, 0.06f, 0.06f}})), 0.11f, 0.032f, 0.08f, 0.012f);
        chassis_bolts(kit, fr_go(t, v3(0.f, 0.f, 0.11f)), THE(V2s, {{-0.33f, -0.60f}}, {{0.28f, -0.60f}}, {{-0.33f, 0.60f}}, {{0.24f, 0.56f}}), 0.026f);
        chassis_seam(kit, fr_go(t, v3(0.f, 0.f, 0.123f)), THE(V2s, {{-0.29f, -0.16f}}, {{0.10f, -0.16f}}, {{0.16f, -0.10f}}, {{0.28f, -0.10f}}), 0.012f);
        chassis_hatch(kit, fr_go(t, v3(-0.04f, 0.18f, 0.121f)), 0.34f, 0.32f);
        chassis_slots(kit, fr_go(t, v3(-0.04f, -0.38f, 0.123f)), 0.34f, 0.14f, 7);
        chassis_grab(kit, fr_turn(fr_go(t, v3(0.20f, 0.42f, 0.10f)), 2, 90.f), 0.24f, 0.07f, 0.013f);
        chassis_seam(kit, fr_go(t, v3(0.f, 0.f, 0.123f)), THE(V2s, {{-0.29f, 0.42f}}, {{0.10f, 0.42f}}), 0.010f);
        chassis_seam(kit, fr_go(t, v3(0.f, 0.f, 0.123f)), THE(V2s, {{0.10f, 0.55f}}, {{0.10f, 0.02f}}, {{0.20f, -0.02f}}), 0.010f);
        chassis_print(kit, fr_go(t, v3(-0.12f, 0.49f, 0.123f)), "LIFT HERE", 0.034f);
        // Brow plates beside the canopy.
        Fr b = fr_face(v3(0.60f, -0.98f, 6.17f), unit(v3(0.62f, -0.42f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, b, THE(V2s, {{-0.12f, -0.44f}}, {{0.22f, -0.44f}}, {{0.24f, 0.10f}}, {{0.02f, 0.62f}}, {{-0.10f, 0.62f}}), 0.08f, 0.024f, 0.055f, 0.008f);
        // Lamps under it.
        Fr l = fr_face(v3(0.36f, -1.98f, 5.36f), unit(v3(0.42f, -1.f, -0.05f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_steps(kit, l, chassis_cut(m, 0.26f, 0.30f, 0.05f), THE(V2s, {{0.012f, -0.05f}}, {{0.f, 0.f}}, {{0.f, 0.09f}}, {{0.016f, 0.105f}}, {{0.030f, 0.07f}}));
        FOR(float, y, 0.062f, -0.062f) {
            chassis_lens(kit, fr_go(l, v3(0.f, y, 0.085f)), 0.044f, 0.04f);
        }
        // Below: a belly in two.
        Fr u = fr_face(v3(0.36f, -0.72f, 4.88f), unit(v3(0.34f, -0.12f, -1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, u, chassis_corners(m, 0.56f, 1.10f, ((F4){{0.10f, 0.10f, 0.10f, 0.10f}})), 0.08f, 0.024f, 0.07f, 0.008f);
        // Outlets behind, one over the other.
        FOR(V2, of5, {{6.16f, 0.150f}}, {{5.74f, 0.120f}}) {
            float z = X(of5);
            float r = Y(of5);
            Fr e = fr_face(v3(0.42f, 1.24f, z), unit(v3(0.10f, 1.f, 0.34f)), UP);
            chassis_stuff(kit, MECH_STEEL);
            chassis_turned(kit, e, THE(V2s, {{r * 0.94f, -0.16f}}, {{r * 1.06f, -0.12f}}, {{r * 1.06f, 0.02f}}, {{r * 0.90f, 0.04f}}, {{r * 0.90f, 0.20f}}, {{r * 1.02f, 0.22f}}, {{r * 1.02f, 0.30f}}, {{r * 0.84f, 0.30f}}, {{r * 0.80f, 0.02f}}));
            chassis_sooty(kit, fr_p(e, v3(0.f, 0.f, 0.26f)), 0.42f);
        }
        chassis_stuff(kit, MECH_TRIM);
        chassis_panel(kit, fr_face(v3(0.42f, 1.21f, 5.32f), unit(v3(0.12f, 1.f, -0.05f)), UP), chassis_cut(m, 0.44f, 0.40f, 0.08f), 0.06f, 0.02f, 0.05f, -0.01f);
        // Rungs up its side, for whoever drives it: they say how large it is.
        for (size_t i = 0; i < 5; i++) {
            chassis_grab(kit, fr_face(v3(0.905f, 0.045f, 5.20f + 0.17f * (float)i), ASIDE, UP), 0.28f, 0.085f, 0.013f);
        }
    }
    chassis_on(kit, "torso");
    // Its spine, with cables on it.
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(v3(0.f, 0.42f, 6.52f)), v3(0.20f, 1.40f, 0.14f), 0.03f);
    FOR(float, x, -0.055f, 0.f, 0.055f) {
        chassis_cable(kit, THE(V3s, {{x, -0.22f, 6.60f}}, {{x * 1.2f, 0.20f, 6.625f}}, {{x, 0.80f, 6.625f}}, {{x * 0.8f, 1.14f, 6.50f}}, {{x * 0.8f, 1.26f, 6.24f}}), 0.022f);
    }
    Fr b = fr_face(v3(0.f, 1.22f, 5.56f), unit(v3(0.f, 1.f, 0.02f)), UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, b, 0.32f, 0.86f, 9, 0.10f);
    // Nose: a chin plate, and an eye over it.
    Fr n = fr_face(v3(0.f, -2.095f, 5.36f), unit(v3(0.f, -1.f, -0.24f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, n, THE(V2s, {{-0.13f, -0.26f}}, {{0.13f, -0.26f}}, {{0.24f, -0.10f}}, {{0.24f, 0.20f}}, {{0.16f, 0.27f}}, {{-0.16f, 0.27f}}, {{-0.24f, 0.20f}}, {{-0.24f, -0.10f}}), 0.09f, 0.026f, 0.055f, -0.012f);
    chassis_lens(kit, fr_go(n, v3(0.f, 0.045f, 0.082f)), 0.105f, 0.05f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, fr_go(n, v3(0.f, -0.155f, 0.072f)), 0.22f, 0.10f, 3, 0.04f);
    // Aerials.
    FOR(V2, of6, {{0.62f, 1.02f}}, {{0.50f, 0.62f}}) {
        float x = X(of6);
        float l = Y(of6);
        chassis_stuff(kit, MECH_FRAME);
        chassis_drum(kit, fr_at(v3(-x, 1.02f, 6.52f)), 0.040f, 0.10f, 0.01f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_tube(kit, THE(V3s, {{-x, 1.02f, 6.60f}}, {{-x - 0.03f, 1.10f, 6.60f + l}}), 0.016f, 0.010f, 6);
    }
#undef S_
#undef HOLED_
#undef TURN_
}

/// What is in the well: a seat with its straps, a panel with its screens, levers, and boxes down either wall.
static void seat(Kit *kit, Fr f) {
    if (!chassis_small(kit)) {
        if (!chassis_small(kit)) return;
    }
    chassis_on(kit, "torso");
#define AT_(x_b, y_b, z_b) fr_go(f, v3(x_b, y_b, z_b))
    float low = WELL.c[1];
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, AT_(0.f, (low + 0.06f), 2.24f), v3(0.26f, 0.14f, 0.30f), 0.02f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_block(kit, fr_turn(AT_(0.f, (low + 0.17f), 2.24f), 0, -6.f), v3(0.36f, 0.09f, 0.46f), 0.03f);
    Fr rest = fr_turn(AT_(0.f, (low + 0.48f), 2.035f), 0, 10.f);
    chassis_stuff(kit, MECH_TRIM);
    chassis_block(kit, rest, v3(0.40f, 0.66f, 0.05f), 0.02f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_block(kit, fr_go(rest, v3(0.f, -0.02f, 0.040f)), v3(0.32f, 0.54f, 0.07f), 0.03f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_go(rest, v3(0.f, 0.34f, 0.010f)), v3(0.10f, 0.10f, 0.03f), 0.006f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_block(kit, fr_go(rest, v3(0.f, 0.40f, 0.030f)), v3(0.22f, 0.14f, 0.09f), 0.03f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_block(kit, fr_go(rest, v3(0.f, -0.14f, 0.078f)), v3(0.21f, 0.035f, 0.014f), 0.004f);
    FOR(float, x, -0.085f, 0.085f) {
        chassis_stuff(kit, MECH_MARK);
        chassis_block(kit, fr_go(rest, v3(x, -0.01f, 0.074f)), v3(0.045f, 0.50f, 0.010f), 0.003f);
        chassis_stuff(kit, MECH_RUBBER);
        chassis_block(kit, AT_((x * 2.5f), (low + 0.30f), 2.30f), v3(0.055f, 0.045f, 0.34f), 0.014f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, AT_((x * 2.15f), (low + 0.21f), 2.16f), v3(0.05f, 0.18f, 0.05f), 0.01f);
        // A lever at the end of either arm.
        chassis_stuff(kit, MECH_STEEL);
        chassis_tube(kit, THE(V3s, fr_p(f, v3(x * 2.5f, low + 0.31f, 2.44f)), fr_p(f, v3(x * 2.5f, low + 0.44f, 2.47f))), 0.010f, 0.f, 8);
        chassis_stuff(kit, MECH_DARK);
        chassis_drum(kit, fr_face(fr_p(f, v3(x * 2.5f, low + 0.42f, 2.465f)), fr_v(f, v3(0.f, 1.f, 0.2f)), fr_v(f, v3(0.f, 0.f, 1.f))), 0.022f, 0.085f, 0.006f);
    }
    // The panel under the glass.
    Fr p = fr_face(fr_p(f, v3(0.f, low + 0.47f, 2.80f)), fr_v(f, v3(0.f, 0.55f, -1.f)), fr_v(f, v3(0.f, 1.f, 0.f)));
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_go(p, v3(0.f, -0.06f, -0.10f)), v3(0.56f, 0.34f, 0.20f), 0.03f);
    chassis_stuff(kit, MECH_DARK);
    chassis_block(kit, fr_go(p, v3(0.f, 0.115f, 0.02f)), v3(0.60f, 0.035f, 0.10f), 0.012f);
    FOR(V3, of2, {{-0.17f, 0.15f, 0.12f}}, {{0.f, 0.14f, 0.16f}}, {{0.17f, 0.15f, 0.12f}}) {
        float x = X(of2);
        float w = Y(of2);
        float h = Z(of2);
        chassis_stuff(kit, MECH_DARK);
        chassis_block(kit, fr_go(p, v3(x, 0.005f, 0.004f)), v3(w + 0.018f, h + 0.018f, 0.014f), 0.004f);
        chassis_glow(kit, mul(p.z, -0.05f));
        chassis_block(kit, fr_go(p, v3(x, 0.005f, 0.009f)), v3(w * 0.86f, h * 0.10f, 0.008f), 0.002f);
        chassis_glow(kit, mul(p.z, -0.05f));
        chassis_block(kit, fr_go(p, v3(x, 0.045f, 0.009f)), v3(w * 0.5f, h * 0.08f, 0.008f), 0.002f);
        chassis_glow(kit, mul(p.z, -0.05f));
        chassis_block(kit, fr_go(p, v3(x, -0.035f, 0.009f)), v3(w * 0.7f, h * 0.08f, 0.008f), 0.002f);
    }
    for (size_t i = 0; i < 7; i++) {
        chassis_stuff(kit, MECH_STEEL);
        chassis_block(kit, fr_go(p, v3(-0.21f + 0.07f * (float)i, -0.13f, 0.006f)), v3(0.026f, 0.020f, 0.024f), 0.004f);
    }
    BOTH(kit) {
        chassis_on(kit, "torso");
        float x = WELL.c[0] - 0.055f;
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, AT_((x - 0.005f), (low + 0.10f), 2.36f), v3(0.09f, 0.22f, 0.72f), 0.018f);
        Fr w = fr_face(fr_p(f, v3(x - 0.005f, low + 0.21f, 2.36f)), fr_v(f, v3(0.f, 1.f, 0.f)), fr_v(f, v3(0.f, 0.f, 1.f)));
        for (size_t i = 0; i < 6; i++) {
            chassis_stuff(kit, i % 3 == 1 ? MECH_MARK : MECH_STEEL);
            chassis_block(kit, fr_go(w, v3(0.f, -0.28f + 0.11f * (float)i, 0.008f)), v3(0.045f, 0.045f, 0.022f), 0.006f);
        }
        chassis_cable(kit, THE(V3s, fr_p(f, v3(x + 0.02f, low + 0.30f, 2.0f)), fr_p(f, v3(x + 0.005f, low + 0.34f, 2.3f)), fr_p(f, v3(x - 0.005f, low + 0.28f, 2.6f)), fr_p(f, v3(x - 0.03f, low + 0.30f, 2.80f))), 0.012f);
        FOR(float, y, 0.42f, 0.56f) {
            chassis_stuff(kit, MECH_FRAME);
            chassis_block(kit, AT_((x + 0.035f), (low + y), 2.22f), v3(0.02f, 0.09f, 0.42f), 0.006f);
        }
    }
#undef AT_
}

static void cockpit(Kit *kit) {
    Mem *m = kit->m;
    // Glass in a frame, over the slope of the nose; it opens on the hinge behind it.
    chassis_on(kit, "cockpit");
    Fr f = fr_face(v3(0.f, -0.62f, 5.66f), AHEAD, UP);
    // How far along, how wide, how high, and where it meets the hull.
    F4s form = THE(F4s, ((F4){{0.05f, 0.42f, 0.88f, 0.68f}}), ((F4){{0.36f, 0.44f, 0.91f, 0.55f}}), ((F4){{0.78f, 0.40f, 0.66f, 0.30f}}), ((F4){{1.24f, 0.31f, 0.24f, 0.02f}}));
#define L_(x_d, y_d) (x_d + (y_d - x_d) * t_b)
#define AT_(z_b) ({ size_t k_b = few(PARTED(form.n, q2, form.p[q2].c[0] <= z_b), 1, 3); F4 a_b = AT(form, k_b - 1); F4 b_b = AT(form, k_b); float t_b = (z_b - a_b.c[0]) / (b_b.c[0] - a_b.c[0]); v3(L_((a_b.c[1]), (b_b.c[1])), L_((a_b.c[2]), (b_b.c[2])), L_((a_b.c[3]), (b_b.c[3]))); })
    // An arch: up one side, over and down the other, `t` thick and standing `off` the glass.
#define LINE_(o_g) ({ V2s l_g = KEPT(V2s, {{w_e + o_g, low_e}}); APPEND(l_g, PART(chassis_sect(m, w_e + o_g, h_e + o_g, -low_e, 0.15f, 5), 0, 12)); PUSH(m, l_g, v2(-w_e - o_g, low_e)); l_g; })
#define ARCH_(z_e, off_e, t_e) ({ V3 of5 = AT_(z_e); float w_e = X(of5); float h_e = Y(of5); float low_e = Z(of5); V2s o_e = LINE_(off_e); APPEND(o_e, ({ V2s back_ = AGAIN(LINE_((off_e - t_e))); ROUND_AGAIN(back_); back_; })); ((Sec){z_e, o_e}); })
    Floats zs = THE(Floats, 0.05f, 0.20f, 0.36f, 0.57f, 0.78f, 1.01f, 1.24f);
    Secs glass = EACH_OF(Secs, e7, zs, ARCH_(e7, 0.f, 0.016f));
#define RAW_(l_w) chassis_rings(kit, EACH_OF(Rows, s_w, l_w, EACH_OF(V3s, p_w, s_w.o, fr_p(f, v3(X(p_w), Y(p_w), s_w.z)))), true, true)
    chassis_stuff(kit, MECH_GLASS);
    RAW_(glass);
    chassis_stuff(kit, MECH_TRIM);
    FOR(V2, of9, {{0.02f, 0.13f}}, {{0.36f, 0.43f}}, {{0.77f, 0.84f}}) {
        float a = X(of9);
        float b = Y(of9);
        RAW_(THE(Secs, ARCH_(a, 0.018f, 0.045f), ARCH_(a + 0.010f, 0.030f, 0.060f), ARCH_(b - 0.010f, 0.030f, 0.060f), ARCH_(b, 0.018f, 0.045f)));
    }
    // Its foot: a pane across, and a sill along either side.
#define END_(z_k, o_k) ({ V3 of11 = AT_(leastf(z_k, 1.24f)); float w_k = X(of11); float h_k = Y(of11); float low_k = Z(of11); ((Sec){z_k, chassis_sect(m, w_k + o_k, h_k + o_k, -low_k + 0.02f, 0.10f, 3)}); })
    chassis_stuff(kit, MECH_ARMOR);
    chassis_shell(kit, f, THE(Secs, END_(1.20f, 0.028f), END_(1.29f, 0.020f)), 0.012f);
    BOTH(kit) {
        chassis_on(kit, "cockpit");
        chassis_stuff(kit, MECH_TRIM);
        Rows l = EACH_OF(Rows, e12, zs, ({ V3 of13 = AT_(e12); float w = X(of13); float low = Z(of13); EACH_OF(V3s, e14, KEPT(V2s, {{w + 0.040f, low - 0.03f}}, {{w + 0.040f, low + 0.045f}}, {{w + 0.026f, low + 0.060f}}, {{w - 0.030f, low + 0.060f}}, {{w - 0.030f, low - 0.03f}}), fr_p(f, v3(X(e14), Y(e14), e12))); }));
        chassis_rings(kit, l, true, true);
        // A hinge, and a handle to shut it by.
        chassis_stuff(kit, MECH_STEEL);
        chassis_drum(kit, fr_face(v3(0.16f, -0.668f, 6.475f), ASIDE, UP), 0.042f, 0.20f, 0.008f);
        chassis_on(kit, "torso");
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(v3(0.26f, -0.630f, 6.43f)), v3(0.06f, 0.12f, 0.12f), 0.014f);
    }
    // And a bar down its middle.
    chassis_on(kit, "cockpit");
    chassis_stuff(kit, MECH_TRIM);
    V3s line = EACH_OF(V3s, e15, zs, fr_p(f, v3(0.f, AT_(e15).c[1], e15)));
    Rows rings = EACH_OF(Rows, e16, line, EACH_OF(V3s, e17, KEPT(V2s, {{0.034f, -0.035f}}, {{0.034f, 0.012f}}, {{0.020f, 0.026f}}, {{-0.020f, 0.026f}}, {{-0.034f, 0.012f}}, {{-0.034f, -0.035f}}), ({ float x = X(e17); float z = Y(e17); add(e16, add(mul(f.x, x), v3(0.f, 0.f, z))); })));
    chassis_rings(kit, rings, true, true);
#undef L_
#undef AT_
#undef LINE_
#undef ARCH_
#undef END_
}

static void turret(Kit *kit) {
    Mem *m = kit->m;
    // Two small guns under its chin.
    V3 t = chassis_of(kit, "turret");
    chassis_on(kit, "turret");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_at(add(t, v3(0.f, 0.f, -0.16f))), THE(V2s, {{0.10f, 0.f}}, {{0.17f, 0.03f}}, {{0.19f, 0.12f}}, {{0.19f, 0.20f}}, {{0.16f, 0.24f}}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, fr_face(add(t, v3(0.f, 0.22f, -0.10f)), AHEAD, UP), THE(Secs, {0.f, chassis_sect(m, 0.14f, 0.09f, 0.07f, 0.04f, 2)}, {0.12f, chassis_sect(m, 0.18f, 0.11f, 0.09f, 0.05f, 2)}, {0.38f, chassis_sect(m, 0.18f, 0.10f, 0.09f, 0.05f, 2)}, {0.50f, chassis_sect(m, 0.14f, 0.06f, 0.07f, 0.03f, 2)}), 0.014f, THE(Floats, 0.20f), 0.014f);
    BOTH(kit) {
        chassis_on(kit, "turret");
        Fr f = fr_face(add(t, v3(0.075f, -0.24f, -0.105f)), AHEAD, UP);
        chassis_stuff(kit, MECH_STEEL);
        chassis_turned(kit, f, THE(V2s, {{0.036f, 0.f}}, {{0.036f, 0.16f}}, {{0.028f, 0.17f}}, {{0.028f, 0.42f}}, {{0.040f, 0.43f}}, {{0.040f, 0.52f}}, {{0.034f, 0.53f}}, {{0.018f, 0.53f}}, {{0.018f, 0.46f}}));
    }
}

static void leg(Kit *kit) {
    Mem *m = kit->m;
    V3 h = chassis_of(kit, "thigh_*");
    V3 k = chassis_of(kit, "calf_*");
    V3 c = chassis_of(kit, "shank_*");
    V3 a = chassis_of(kit, "foot_*");
    // ---- hip to knee
    chassis_on(kit, "thigh_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(add(h, v3(-0.05f, 0.f, 0.f)), ASIDE, UP), 0.40f, 0.62f);
    Fr f = fr_along(h, k, AHEAD);
    float l = len(sub(k, h));
#define S_(w_b, f_b, b_b, c_b) chassis_sect(m, w_b, f_b, b_b, c_b, 2)
    chassis_shell(kit, f, THE(Secs, {0.05f, S_(0.22f, 0.26f, 0.26f, 0.08f)}, {l * 0.5f, S_(0.24f, 0.28f, 0.28f, 0.09f)}, {l * 0.94f, S_(0.20f, 0.22f, 0.24f, 0.07f)}), 0.03f);
    Secs sh = THE(Secs, {0.30f, S_(0.30f, 0.34f, 0.20f, 0.10f)}, {0.46f, S_(0.35f, 0.42f, 0.24f, 0.13f)}, {l * 0.70f, S_(0.34f, 0.40f, 0.22f, 0.12f)}, {l * 0.90f, S_(0.28f, 0.32f, 0.18f, 0.09f)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, sh, 0.03f, THE(Floats, l * 0.56f), 0.026f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, f, sh, v2(0.40f, l * 0.68f), v2(50.f, 130.f), 0.05f, 0.016f);
        chassis_hatch(kit, fr_go(c2, v3(0.06f, -0.02f, 0.f)), 0.20f, 0.26f);
        chassis_print(kit, fr_turn(fr_go(c2, v3(-0.10f, 0.17f, 0.002f)), 2, 180.f), "NO STEP", 0.045f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, f, sh, v2(0.38f, l * 0.80f), v2(146.f, 212.f), 0.045f, 0.015f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_clad(kit, f, sh, v2(0.42f, l * 0.80f), v2(232.f, 308.f), 0.035f, 0.012f);
    }
    Fr o = fr_side(f, v3(1.f, 0.f, 0.f), v3(0.345f, 0.05f, l * 0.50f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, o, chassis_corners(m, 0.46f, 0.56f, ((F4){{0.10f, 0.14f, 0.14f, 0.10f}})), 0.07f, 0.022f, 0.06f, -0.012f);
    chassis_bolts(kit, fr_go(o, v3(0.f, 0.f, 0.07f)), THE(V2s, {{-0.17f, -0.21f}}, {{0.17f, -0.21f}}, {{-0.15f, 0.21f}}, {{0.15f, 0.21f}}), 0.026f);
    // A guard that hangs over the hip.
    Fr g = fr_face(add(h, v3(0.31f, -0.02f, 0.10f)), unit(v3(1.f, 0.f, 0.10f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, g, THE(V2s, {{-0.44f, -0.10f}}, {{-0.26f, -0.44f}}, {{0.26f, -0.44f}}, {{0.44f, -0.10f}}, {{0.40f, 0.24f}}, {{0.20f, 0.42f}}, {{-0.20f, 0.42f}}, {{-0.40f, 0.24f}}), 0.09f, 0.028f, 0.075f, 0.012f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_go(g, v3(0.f, -0.02f, 0.09f)), 0.10f, 0.05f, 0.012f);
    chassis_bolts(kit, fr_go(g, v3(0.f, 0.f, 0.09f)), THE(V2s, {{-0.35f, 0.02f}}, {{0.35f, 0.02f}}, {{0.f, 0.35f}}, {{0.f, -0.38f}}), 0.026f);
    // ---- knee to hock
    chassis_on(kit, "calf_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(k, ASIDE, UP), 0.32f, 0.74f);
    Fr g2 = fr_along(k, c, UP);
    float n = len(sub(c, k));
    chassis_shell(kit, g2, THE(Secs, {0.04f, S_(0.20f, 0.22f, 0.24f, 0.07f)}, {n * 0.45f, S_(0.22f, 0.24f, 0.22f, 0.08f)}, {n * 0.96f, S_(0.17f, 0.19f, 0.18f, 0.06f)}), 0.03f);
    Secs sh2 = THE(Secs, {0.24f, S_(0.28f, 0.26f, 0.28f, 0.10f)}, {0.46f, S_(0.33f, 0.34f, 0.33f, 0.13f)}, {n * 0.56f, S_(0.32f, 0.33f, 0.29f, 0.12f)}, {n * 0.82f, S_(0.24f, 0.25f, 0.21f, 0.09f)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, g2, sh2, 0.03f, THE(Floats, n * 0.36f, n * 0.66f), 0.026f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, g2, sh2, v2(n * 0.40f, n * 0.74f), v2(56.f, 124.f), 0.045f, 0.015f);
        chassis_slots(kit, fr_go(c2, v3(0.f, 0.04f, 0.002f)), 0.26f, 0.12f, 6);
        chassis_studs(kit, THE(V2s, {{0.12f, 0.12f}}, {{0.12f, 0.88f}}, {{0.88f, 0.12f}}, {{0.88f, 0.88f}}), 0.024f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, g2, sh2, v2(n * 0.22f, n * 0.72f), v2(152.f, 208.f), 0.04f, 0.014f);
        chassis_stuff(kit, MECH_FRAME);
        Fr c3 = chassis_clad(kit, g2, sh2, v2(n * 0.26f, n * 0.70f), v2(232.f, 308.f), 0.04f, 0.014f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, c3, 0.30f, 0.44f, 5, 0.05f);
    }
    // Cheeks that run on over the hock, so that it is covered however far it opens.
    FOR(float, s, -1.f, 1.f) {
        Fr q = ((Fr){fr_p(g2, v3(s * 0.302f, 0.0f, n * 0.80f)), g2.y, mul(g2.z, -s), mul(g2.x, s)});
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, q, chassis_corners(m, 0.25f, 0.86f, ((F4){{0.10f, 0.07f, 0.07f, 0.10f}})), 0.065f, 0.02f, 0.045f, 0.008f);
        chassis_bolts(kit, fr_go(q, v3(0.f, 0.f, 0.065f)), THE(V2s, {{0.f, -0.35f}}, {{0.f, 0.35f}}), 0.024f);
    }
    Fr cap = fr_face(add(k, v3(0.f, -0.24f, 0.04f)), unit(v3(0.f, -1.f, 0.16f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, cap, THE(V2s, {{-0.16f, -0.42f}}, {{0.16f, -0.42f}}, {{0.31f, -0.20f}}, {{0.33f, 0.16f}}, {{0.20f, 0.38f}}, {{-0.20f, 0.38f}}, {{-0.33f, 0.16f}}, {{-0.31f, -0.20f}}), 0.14f, 0.045f, 0.08f, 0.014f);
    chassis_bolts(kit, fr_go(cap, v3(0.f, 0.f, 0.14f)), THE(V2s, {{-0.24f, 0.12f}}, {{0.24f, 0.12f}}, {{0.f, -0.34f}}), 0.028f);
    // The calf's own x looks inward: its outer side is the other.
    Fr o2 = fr_side(g2, v3(-1.f, 0.f, 0.f), v3(-0.322f, -0.03f, n * 0.50f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, o2, chassis_corners(m, 0.36f, 0.78f, ((F4){{0.08f, 0.10f, 0.10f, 0.08f}})), 0.06f, 0.02f, 0.055f, -0.012f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, fr_go(o2, v3(0.f, 0.06f, 0.044f)), 0.20f, 0.42f, 6, 0.05f);
    // ---- hock to ankle
    chassis_on(kit, "shank_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(c, ASIDE, UP), 0.27f, 0.62f);
    Fr q = fr_along(c, a, AHEAD);
    float u = len(sub(a, c));
    FOR(float, x, -0.15f, 0.15f) {
        chassis_stuff(kit, MECH_FRAME);
        chassis_shell(kit, fr_go(q, v3(x, 0.f, 0.f)), THE(Secs, {0.06f, S_(0.065f, 0.15f, 0.15f, 0.03f)}, {u * 0.5f, S_(0.070f, 0.13f, 0.13f, 0.03f)}, {u * 0.96f, S_(0.060f, 0.12f, 0.12f, 0.03f)}), 0.018f);
    }
    Secs sh3 = THE(Secs, {0.26f, S_(0.27f, 0.26f, -0.04f, 0.09f)}, {0.46f, S_(0.31f, 0.32f, -0.02f, 0.11f)}, {u * 0.62f, S_(0.28f, 0.28f, -0.03f, 0.10f)}, {u * 0.84f, S_(0.22f, 0.22f, -0.04f, 0.08f)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, q, sh3, 0.028f, THE(Floats, u * 0.46f), 0.024f);
    if (chassis_small(kit)) {
        FOR(V2, a2, {{-22.f, 48.f}}, {{132.f, 202.f}}) {
            chassis_stuff(kit, MECH_ARMOR);
            chassis_clad(kit, q, sh3, v2(0.36f, u * 0.74f), a2, 0.035f, 0.012f);
            chassis_studs(kit, THE(V2s, {{0.10f, 0.5f}}, {{0.90f, 0.5f}}), 0.022f);
        }
    }
    Fr z = fr_side(q, v3(0.f, 1.f, 0.f), v3(0.f, 0.315f, u * 0.40f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, z, chassis_corners(m, 0.28f, 0.44f, ((F4){{0.06f, 0.09f, 0.09f, 0.06f}})), 0.06f, 0.02f, 0.05f, -0.012f);
    chassis_stripes(kit, fr_go(z, v3(-0.012f, -0.02f, 0.05f)), 0.125f, 0.075f, 3);
    // ---- what moves them
    FOR(float, x, -0.20f, 0.20f) {
        const char *i = ((const char *[]){"in", "out"})[x_i];
        chassis_ram(kit, rig_words(m, "piston_thigh_%s_*", i), "thigh_*", fr_p(f, v3(x * 0.9f, -0.30f, l * 0.14f)), "calf_*", fr_p(g2, v3(x * 0.9f, 0.29f, n * 0.20f)), 0.075f);
        chassis_ram(kit, rig_words(m, "piston_hock_%s_*", i), "calf_*", fr_p(g2, v3(x * 0.72f, -0.24f, n * 0.08f)), "shank_*", fr_p(q, v3(x * 0.72f, 0.20f, u * 0.14f)), 0.070f);
    }
    chassis_ram(kit, "piston_ankle_*", "shank_*", fr_p(q, v3(0.f, -0.13f, u * 0.36f)), "foot_*", add(a, v3(0.f, 0.27f, 0.02f)), 0.070f);
    // Its lines go through the middle of the knee, by a union there: one end of them stays with the thigh, one with the calf.
    V3 mid = add(k, v3(0.385f, 0.f, 0.f));
    FOR(V2, of2, {{0.f, 0.034f}}, {{0.075f, 0.026f}}) {
        float d = X(of2);
        float r = Y(of2);
        chassis_on(kit, "thigh_*");
        chassis_cable(kit, THE(V3s, fr_p(f, v3(0.29f, -0.235f + d * 0.5f, l * 0.50f)), fr_p(f, v3(0.40f, -0.255f + d, l * 0.72f)), add(mid, v3(0.075f, 0.165f - d, 0.17f - d * 0.6f)), add(mid, v3(0.070f, 0.055f - d * 0.6f, 0.050f)), add(mid, v3(0.02f, 0.02f - d * 0.5f, 0.012f))), r);
        chassis_on(kit, "calf_*");
        chassis_cable(kit, THE(V3s, add(mid, v3(0.02f, 0.03f - d * 0.5f, -0.02f)), add(mid, v3(0.080f, 0.11f - d * 0.6f, -0.075f)), fr_p(g2, v3(-0.42f, 0.165f - d, 0.40f)), fr_p(g2, v3(-0.315f, 0.185f - d, 0.60f))), r);
    }
    chassis_on(kit, "thigh_*");
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_face(sub(mid, v3(0.03f, 0.f, 0.f)), ASIDE, UP), 0.085f, 0.075f, 0.012f);
    chassis_hose(kit, "calf_*", fr_p(g2, v3(-0.165f, -0.20f, n * 0.66f)), fr_v(g2, v3(-0.7f, -1.f, 0.7f)), "shank_*", fr_p(q, v3(0.185f, 0.02f, u * 0.40f)), fr_v(q, v3(1.f, -0.5f, -0.8f)), 0.42f, 0.032f);
#undef S_
}

static void foot(Kit *kit) {
    Mem *m = kit->m;
    V3 a = chassis_of(kit, "foot_*");
    chassis_on(kit, "foot_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(a, ASIDE, UP), 0.22f, 0.56f);
    chassis_steps(kit, fr_at(v3(X(a), Y(a) - 0.02f, 0.10f)), chassis_cut(m, 0.60f, 0.84f, 0.18f), THE(V2s, {{0.05f, 0.f}}, {{0.f, 0.05f}}, {{0.f, 0.20f}}, {{0.10f, 0.32f}}));
    chassis_stuff(kit, MECH_RUBBER);
    chassis_steps(kit, fr_at(v3(X(a), Y(a) - 0.02f, 0.f)), chassis_cut(m, 0.54f, 0.76f, 0.16f), THE(V2s, {{0.04f, 0.f}}, {{0.f, 0.03f}}, {{0.f, 0.09f}}, {{0.02f, 0.12f}}));
    Fr f = fr_face(v3(X(a), Y(a) - 0.34f, 0.42f), unit(v3(0.f, -1.f, 0.9f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, f, chassis_corners(m, 0.52f, 0.34f, ((F4){{0.08f, 0.12f, 0.12f, 0.08f}})), 0.09f, 0.028f, 0.06f, 0.01f);
    typedef struct { const char *a; V3 b; float c; } Row1;
    FOR(Row1, of1, {"toe_in_*", unit(v3(-0.24f, -1.f, 0.f)), 0.86f}, {"toe_out_*", unit(v3(0.40f, -1.f, 0.f)), 0.82f}, {"toe_back_*", v3(0.f, 1.f, 0.f), 0.60f}) {
        const char *name = of1.a;
        V3 way = of1.b;
        float long_ = of1.c;
        V3 t = chassis_of(kit, name);
        chassis_on(kit, name);
        V3 across = cross(way, UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_hub(kit, fr_face(t, across, UP), 0.13f, 0.34f);
        Fr g = fr_face(v3(X(t), Y(t), 0.f), way, UP);
#define O_(w_c, lo_c, hi_c, c_c) chassis_sect(m, w_c, hi_c, -lo_c, c_c, 2)
        chassis_stuff(kit, MECH_FRAME);
        chassis_shell(kit, g, THE(Secs, {0.02f, O_(0.15f, 0.07f, 0.30f, 0.05f)}, {long_ * 0.6f, O_(0.15f, 0.07f, 0.22f, 0.05f)}, {long_ * 0.92f, O_(0.10f, 0.07f, 0.15f, 0.03f)}), 0.02f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_lined(kit, g, THE(Secs, {0.10f, O_(0.20f, 0.10f, 0.40f, 0.08f)}, {0.26f, O_(0.22f, 0.10f, 0.40f, 0.09f)}, {long_ * 0.66f, O_(0.20f, 0.10f, 0.28f, 0.07f)}, {long_ * 0.86f, O_(0.15f, 0.10f, 0.20f, 0.04f)}), 0.025f, THE(Floats, long_ * 0.46f), 0.022f);
        chassis_stuff(kit, MECH_RUBBER);
        chassis_steps(kit, ((Fr){fr_p(g, v3(0.f, 0.f, long_ * 0.44f)), mul(across, 1.f), way, UP}), chassis_corners(m, 0.36f, long_ * 0.82f, ((F4){{0.04f, 0.10f, 0.10f, 0.04f}})), THE(V2s, {{0.025f, 0.f}}, {{0.f, 0.025f}}, {{0.f, 0.08f}}, {{0.02f, 0.10f}}));
        kit->rub = 0.8f;
        chassis_stuff(kit, MECH_STEEL);
        chassis_shell(kit, g, THE(Secs, {long_ * 0.78f, O_(0.115f, 0.012f, 0.165f, 0.03f)}, {long_ * 0.96f, O_(0.095f, 0.006f, 0.120f, 0.025f)}, {long_ * 1.10f, O_(0.050f, 0.002f, 0.045f, 0.012f)}), 0.012f);
        kit->rub = 0.f;
    }
#undef O_
}

static void arm(Kit *kit, const char *number) {
    Mem *m = kit->m;
    V3 s = chassis_of(kit, "arm_*");
    V3 e = chassis_of(kit, "gun_*");
    chassis_on(kit, "torso");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_face(v3(0.90f, Y(s), Z(s)), ASIDE, UP), THE(V2s, {{0.34f, 0.f}}, {{0.38f, 0.03f}}, {{0.38f, 0.24f}}, {{0.32f, 0.28f}}, {{0.32f, 0.40f}}));
    chassis_on(kit, "arm_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(s, ASIDE, UP), 0.36f, 0.60f);
    Fr f = fr_along(s, e, AHEAD);
    float l = len(sub(e, s));
#define K_(w_b, f_b, b_b, c_b) chassis_sect(m, w_b, f_b, b_b, c_b, 2)
    chassis_shell(kit, f, THE(Secs, {0.10f, K_(0.18f, 0.22f, 0.22f, 0.06f)}, {l * 0.94f, K_(0.15f, 0.19f, 0.19f, 0.05f)}), 0.03f);
    // A shield over the shoulder, in two that lap.
    Fr g = fr_face(add(s, v3(0.33f, -0.02f, 0.10f)), unit(v3(1.f, 0.f, 0.26f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, g, THE(V2s, {{-0.50f, -0.42f}}, {{0.50f, -0.42f}}, {{0.60f, -0.10f}}, {{0.54f, 0.30f}}, {{0.34f, 0.46f}}, {{-0.34f, 0.46f}}, {{-0.54f, 0.30f}}, {{-0.60f, -0.10f}}), 0.12f, 0.036f, 0.10f, 0.014f);
    chassis_bolts(kit, fr_go(g, v3(0.f, 0.f, 0.12f)), THE(V2s, {{-0.44f, -0.36f}}, {{0.44f, -0.36f}}, {{-0.46f, 0.27f}}, {{0.46f, 0.27f}}), 0.028f);
    chassis_letters(kit, fr_go(g, v3(0.f, 0.02f, 0.136f)), number, 0.34f);
    chassis_seam(kit, fr_go(g, v3(0.f, 0.f, 0.135f)), THE(V2s, {{-0.47f, -0.21f}}, {{-0.12f, -0.21f}}, {{-0.06f, -0.27f}}, {{0.47f, -0.27f}}), 0.012f);
    chassis_print(kit, fr_go(g, v3(0.20f, -0.235f, 0.135f)), "CAUTION", 0.036f);
    Fr t = fr_face(add(s, v3(0.10f, -0.02f, 0.46f)), unit(v3(0.40f, 0.f, 1.f)), AHEAD);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, t, chassis_corners(m, 0.56f, 1.00f, ((F4){{0.14f, 0.14f, 0.06f, 0.06f}})), 0.10f, 0.03f, 0.07f, 0.f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, THE(Secs, {l * 0.40f, K_(0.22f, 0.26f, 0.24f, 0.08f)}, {l * 0.56f, K_(0.25f, 0.29f, 0.27f, 0.09f)}, {l * 0.80f, K_(0.21f, 0.24f, 0.23f, 0.07f)}), 0.024f, THE(Floats, l * 0.68f), 0.02f);
    chassis_ram(kit, "piston_arm_*", "arm_*", fr_p(f, v3(0.f, -0.28f, l * 0.34f)), "gun_*", add(e, v3(0.f, 0.44f, -0.02f)), 0.062f);
    chassis_hose(kit, "arm_*", fr_p(f, v3(-0.10f, 0.235f, l * 0.34f)), fr_v(f, v3(-0.4f, 1.f, 0.3f)), "gun_*", add(e, v3(-0.12f, -0.34f, 0.17f)), v3(-0.3f, -0.1f, 1.f), 0.33f, 0.036f);
    // What is behind the barrel on either.
    chassis_on(kit, "gun_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(e, ASIDE, UP), 0.25f, 0.66f);
    Fr b = fr_face(v3(X(e), Y(e) + 0.52f, Z(e) - 0.06f), AHEAD, UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, b, THE(Secs, {0.f, K_(0.17f, 0.17f, 0.17f, 0.05f)}, {0.16f, K_(0.24f, 0.24f, 0.24f, 0.07f)}, {1.44f, K_(0.24f, 0.24f, 0.24f, 0.07f)}, {1.66f, K_(0.17f, 0.17f, 0.17f, 0.05f)}), 0.03f);
    Secs sh = THE(Secs, {0.66f, K_(0.30f, 0.31f, 0.12f, 0.10f)}, {0.80f, K_(0.34f, 0.35f, 0.14f, 0.12f)}, {1.40f, K_(0.33f, 0.33f, 0.13f, 0.12f)}, {1.58f, K_(0.25f, 0.25f, 0.10f, 0.08f)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, b, sh, 0.028f, THE(Floats, 1.20f), 0.024f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        Fr c = chassis_clad(kit, b, sh, v2(0.74f, 1.17f), v2(50.f, 130.f), 0.035f, 0.012f);
        chassis_hatch(kit, c, 0.24f, 0.26f);
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, b, sh, v2(1.23f, 1.50f), v2(40.f, 140.f), 0.030f, 0.010f);
        chassis_slots(kit, c2, 0.30f, 0.10f, 6);
        chassis_studs(kit, THE(V2s, {{0.5f, 0.06f}}, {{0.5f, 0.94f}}), 0.018f);
    }
    Fr o = fr_side(b, v3(1.f, 0.f, 0.f), v3(0.335f, 0.04f, 1.08f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, fr_go(((Fr){o.o, mul(o.y, -1.f), o.x, o.z}), v3(0.f, 0.f, 0.f)), chassis_corners(m, 0.40f, 0.30f, ((F4){{0.05f, 0.08f, 0.08f, 0.05f}})), 0.05f, 0.016f, 0.045f, -0.01f);
#undef K_
}

/// Six barrels that turn, fed from a drum.
static void rotary(Kit *kit) {
    Mem *m = kit->m;
    V3 b = chassis_of(kit, "barrel_*");
    Fr f = fr_face(b, AHEAD, UP);
    chassis_on(kit, "gun_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_go(f, v3(0.f, 0.f, -0.10f)), THE(V2s, {{0.17f, -0.28f}}, {{0.17f, 0.f}}, {{0.20f, 0.f}}, {{0.24f, 0.03f}}, {{0.24f, 0.16f}}, {{0.20f, 0.19f}}));
    chassis_stuff(kit, MECH_TRIM);
    chassis_turned(kit, fr_go(fr_face(add(b, v3(0.05f, 1.50f, -0.44f)), ASIDE, UP), v3(0.f, 0.f, -0.24f)), THE(V2s, {{0.27f, 0.f}}, {{0.30f, 0.03f}}, {{0.30f, 0.13f}}, {{0.28f, 0.14f}}, {{0.28f, 0.32f}}, {{0.30f, 0.33f}}, {{0.30f, 0.43f}}, {{0.27f, 0.46f}}));
    // A chute feeds it, link by link.
    V3s line = loft_curve(m, THE(V3s, add(b, v3(-0.02f, 1.24f, -0.52f)), add(b, v3(-0.06f, 1.00f, -0.62f)), add(b, v3(-0.05f, 0.62f, -0.52f)), add(b, v3(0.f, 0.34f, -0.26f))), 6);
    size_t n = chassis_small(kit) ? 15 : 8;
    V3s at = loft_even(m, line, n);
    for (size_t i = 0; i < n; i++) {
        V3 p = AT(at, (i ? i - 1 : 0));
        V3 q = AT(at, least_of((i + 1), n - 1));
        chassis_stuff(kit, i % 2 == 0 ? MECH_FRAME : MECH_STEEL);
        chassis_block(kit, fr_face(AT(at, i), sub(q, p), ASIDE), v3(0.075f, i % 2 == 0 ? 0.17f : 0.15f, 0.075f), 0.012f);
    }
    chassis_sooty(kit, fr_p(f, v3(0.f, 0.f, 1.74f)), 0.34f);
    chassis_on(kit, "barrel_*");
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, f, 0.055f, 1.30f, 0.01f);
    for (size_t i = 0; i < 6; i++) {
        float s = sinf((float)i / 6.f * FTAU), c = cosf((float)i / 6.f * FTAU);
        chassis_turned(kit, fr_go(f, v3(c * 0.125f, s * 0.125f, 0.04f)), THE(V2s, {{0.046f, 0.f}}, {{0.046f, 0.46f}}, {{0.040f, 0.48f}}, {{0.040f, 1.58f}}, {{0.048f, 1.59f}}, {{0.048f, 1.70f}}, {{0.044f, 1.71f}}, {{0.024f, 1.71f}}, {{0.024f, 1.60f}}));
    }
    FOR(float, z, 0.10f, 0.66f, 1.18f) {
        chassis_stuff(kit, MECH_FRAME);
        chassis_drum(kit, fr_go(f, v3(0.f, 0.f, z)), 0.190f, 0.07f, 0.014f);
    }
    chassis_stuff(kit, MECH_TRIM);
    chassis_pipe(kit, fr_go(f, v3(0.f, 0.f, 1.46f)), 0.196f, 0.165f, 0.10f, 0.012f);
}

/// One long barrel in a sleeve, with a brake at its mouth.
static void cannon(Kit *kit) {
    Mem *m = kit->m;
    V3 b = chassis_of(kit, "barrel_*");
    Fr f = fr_face(b, AHEAD, UP);
    chassis_on(kit, "gun_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_go(f, v3(0.f, 0.f, -0.10f)), THE(V2s, {{0.17f, -0.26f}}, {{0.17f, 0.f}}, {{0.20f, 0.f}}, {{0.25f, 0.04f}}, {{0.25f, 0.34f}}, {{0.21f, 0.38f}}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, fr_face(add(b, v3(0.f, 1.30f, -0.40f)), AHEAD, UP), THE(Secs, {0.f, chassis_sect(m, 0.20f, 0.16f, 0.14f, 0.05f, 2)}, {0.08f, chassis_sect(m, 0.24f, 0.19f, 0.17f, 0.06f, 2)}, {0.62f, chassis_sect(m, 0.24f, 0.19f, 0.17f, 0.06f, 2)}, {0.72f, chassis_sect(m, 0.18f, 0.14f, 0.13f, 0.05f, 2)}), 0.022f, THE(Floats, 0.24f, 0.46f), 0.02f);
    chassis_sooty(kit, fr_p(f, v3(0.f, 0.f, 1.96f)), 0.40f);
    // Its recoil is taken by two of these.
    FOR(float, x, -0.17f, 0.17f) {
        chassis_stuff(kit, MECH_STEEL);
        chassis_turned(kit, fr_go(f, v3(x, 0.17f, -0.30f)), THE(V2s, {{0.050f, 0.f}}, {{0.056f, 0.01f}}, {{0.056f, 0.62f}}, {{0.050f, 0.63f}}, {{0.030f, 0.63f}}, {{0.030f, 0.84f}}, {{0.044f, 0.85f}}, {{0.044f, 0.92f}}, {{0.034f, 0.94f}}));
    }
    chassis_on(kit, "barrel_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, fr_go(f, v3(0.f, 0.f, 0.f)), THE(V2s, {{0.150f, 0.f}}, {{0.170f, 0.02f}}, {{0.170f, 0.62f}}, {{0.150f, 0.66f}}, {{0.128f, 0.68f}}));
    chassis_stuff(kit, MECH_TRIM);
    chassis_turned(kit, f, THE(V2s, {{0.171f, 0.20f}}, {{0.182f, 0.21f}}, {{0.182f, 0.42f}}, {{0.171f, 0.43f}}));
    chassis_stuff(kit, MECH_STEEL);
    chassis_turned(kit, f, THE(V2s, {{0.110f, 0.40f}}, {{0.110f, 1.50f}}, {{0.098f, 1.54f}}, {{0.098f, 1.62f}}));
    chassis_stuff(kit, MECH_FRAME);
    chassis_turned(kit, f, THE(V2s, {{0.120f, 1.56f}}, {{0.150f, 1.58f}}, {{0.150f, 1.66f}}, {{0.122f, 1.68f}}, {{0.122f, 1.73f}}, {{0.150f, 1.75f}}, {{0.150f, 1.83f}}, {{0.122f, 1.85f}}, {{0.122f, 1.90f}}, {{0.150f, 1.92f}}, {{0.150f, 2.02f}}, {{0.138f, 2.04f}}, {{0.074f, 2.04f}}, {{0.074f, 1.80f}}));
}

/// Rockets on the shoulder, in tubes behind a lid.
static void pod(Kit *kit) {
    Mem *m = kit->m;
    V3 p = chassis_of(kit, "pod_*");
    V3 h = chassis_of(kit, "hatch_*");
    chassis_on(kit, "torso");
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(v3(X(p) - 0.06f, Y(p), 6.64f)), v3(0.40f, 0.56f, 0.26f), 0.05f);
    chassis_on(kit, "pod_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(v3(X(p), Y(p), Z(p) + 0.10f), ASIDE, UP), 0.17f, 0.74f);
    Fr f = fr_face(v3(X(p), 1.10f, 7.16f), AHEAD, UP);
#define K_(w_b, t_b, b_b, c_b) chassis_sect(m, w_b, t_b, b_b, c_b, 2)
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {0.f, K_(0.27f, 0.22f, 0.22f, 0.08f)}, {0.10f, K_(0.34f, 0.29f, 0.29f, 0.10f)}, {0.62f, K_(0.34f, 0.29f, 0.29f, 0.07f)}), 0.024f);
    Secs sh = THE(Secs, {0.14f, K_(0.38f, 0.33f, 0.33f, 0.12f)}, {0.24f, K_(0.41f, 0.36f, 0.36f, 0.13f)}, {1.02f, K_(0.41f, 0.36f, 0.36f, 0.11f)}, {1.18f, K_(0.40f, 0.35f, 0.35f, 0.09f)});
    // Open before: a wall all round, and what holds the tubes some way in.
    chassis_stuff(kit, MECH_ARMOR);
    chassis_tub(kit, f, sh, 0.026f, 0.045f, 0.40f);
    if (chassis_small(kit)) {
        // Sheets on its roof and its flank, a hatch to load it by, and a grille behind.
        chassis_stuff(kit, MECH_ARMOR);
        Fr c = chassis_clad(kit, f, sh, v2(0.28f, 0.80f), v2(52.f, 128.f), 0.030f, 0.010f);
        chassis_hatch(kit, c, 0.30f, 0.26f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, f, sh, v2(0.88f, 1.08f), v2(46.f, 134.f), 0.026f, 0.009f);
        chassis_studs(kit, THE(V2s, {{0.5f, 0.10f}}, {{0.5f, 0.90f}}), 0.022f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_clad(kit, f, sh, v2(0.28f, 1.06f), v2(228.f, 312.f), 0.026f, 0.009f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, fr_face(fr_p(f, v3(0.f, 0.f, 0.004f)), fr_v(f, v3(0.f, 0.f, -1.f)), UP), 0.30f, 0.24f, 4, 0.045f);
    }
    Fr o = fr_side(f, v3(1.f, 0.f, 0.f), v3(0.412f, 0.f, 0.66f));
    Fr o2 = ((Fr){o.o, mul(o.y, -1.f), o.x, o.z});
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, o2, chassis_corners(m, 0.32f, 0.36f, ((F4){{0.05f, 0.05f, 0.05f, 0.05f}})), 0.045f, 0.015f, 0.04f, -0.01f);
    chassis_stripes(kit, fr_go(o2, v3(0.f, 0.f, 0.036f)), 0.20f, 0.12f, 3);
    // Three across and two up: a plate, a tube through it with its lip, the dark at its end, and what stands in it.
    chassis_stuff(kit, MECH_FRAME);
    chassis_plate(kit, fr_go(f, v3(0.f, 0.f, 0.90f)), chassis_cut(m, 0.70f, 0.60f, 0.06f), 0.05f, 0.012f);
    for (size_t i = 0; i < 6; i++) {
        chassis_on(kit, "pod_*");
        V2 of2 = tube(i);
        float x = X(of2);
        float y = Y(of2);
        Fr t = fr_go(f, v3(x, y, 0.f));
        chassis_stuff(kit, MECH_STEEL);
        chassis_pipe(kit, fr_go(t, v3(0.f, 0.f, 0.79f)), 0.104f, 0.090f, 0.29f, 0.007f);
        chassis_stuff(kit, MECH_DARK);
        chassis_drum(kit, fr_go(t, v3(0.f, 0.f, 0.955f)), 0.092f, 0.005f, 0.001f);
        chassis_stuff(kit, MECH_DARK);
        chassis_turned(kit, t, THE(V2s, {{0.0895f, 0.96f}}, {{0.0895f, 1.06f}}));
        chassis_on(kit, rig_words(m, "missile_%zu_*", i + 1));
        // Its body, a band, and its nose; behind it a nozzle and fins that fold.
        chassis_stuff(kit, MECH_MARK);
        chassis_turned(kit, t, THE(V2s, {{0.058f, 0.44f}}, {{0.066f, 0.46f}}, {{0.066f, 0.985f}}, {{0.060f, 0.998f}}));
        chassis_stuff(kit, MECH_TRIM);
        chassis_turned(kit, t, THE(V2s, {{0.0665f, 0.985f}}, {{0.0675f, 0.990f}}, {{0.0675f, 1.015f}}, {{0.062f, 1.045f}}, {{0.046f, 1.085f}}, {{0.022f, 1.118f}}, {{0.f, 1.128f}}));
        chassis_stuff(kit, MECH_FRAME);
        chassis_turned(kit, t, THE(V2s, {{0.036f, 0.40f}}, {{0.050f, 0.41f}}, {{0.040f, 0.45f}}));
        if (chassis_small(kit)) {
            for (size_t q = 0; q < 4; q++) {
                Fr w = fr_turn(t, 2, 45.f + 90.f * (float)q);
                chassis_stuff(kit, MECH_FRAME);
                chassis_block(kit, fr_go(w, v3(0.072f, 0.f, 0.51f)), v3(0.030f, 0.006f, 0.09f), 0.002f);
            }
        }
    }
    chassis_on(kit, "hatch_*");
    chassis_stuff(kit, MECH_ARMOR);
    Fr g = fr_face(v3(X(h), Y(h) - 0.005f, 7.16f), AHEAD, UP);
    chassis_panel(kit, fr_go(g, v3(0.f, 0.f, -0.014f)), chassis_cut(m, 0.70f, 0.62f, 0.08f), 0.055f, 0.018f, 0.06f, 0.008f);
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, fr_go(g, v3(0.f, 0.f, 0.040f)), chassis_cut(m, 0.36f, 0.26f, 0.05f), 0.022f, 0.008f, 0.035f, -0.006f);
    chassis_stripes(kit, fr_go(g, v3(0.f, -0.215f, 0.049f)), 0.40f, 0.06f, 6);
    // Ribs on its inner side.
    FOR(float, y, -0.16f, 0.16f) {
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_go(g, v3(0.f, y, -0.026f)), v3(0.52f, 0.05f, 0.03f), 0.008f);
    }
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_face(v3(X(h) - 0.26f, Y(h) - 0.010f, Z(h) - 0.004f), ASIDE, UP), 0.034f, 0.52f, 0.006f);
    chassis_on(kit, "pod_*");
    FOR(float, x, -0.15f, 0.15f) {
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(v3(X(h) + x, Y(h) + 0.028f, Z(h) + 0.004f)), v3(0.09f, 0.10f, 0.074f), 0.012f);
    }
#undef K_
}
