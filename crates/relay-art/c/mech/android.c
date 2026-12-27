// A machine built like a person, on the bones of Unreal's mannequin: src/mech/android.rs in C.
#include "mech/kit.h"

static const V3 AHEAD = {{0.f, -1.f, 0.f}};
static const V3 UP = {{0.f, 0.f, 1.f}};
static const V3 ASIDE = {{1.f, 0.f, 0.f}};
static void bellows(Kit *kit, Fr fr, V2s o, float long_, size_t ribs);
static void hips(Kit *kit);
static void waist(Kit *kit);
static void chest(Kit *kit, const char *number);
static void head(Kit *kit);
static void arm(Kit *kit, const char *number);
static void hand(Kit *kit);
static void leg(Kit *kit, const char *number);
static void foot(Kit *kit);

void chassis_android(Kit *kit, const char *number) {
    Mem *m = kit->m;
    Build b = {.height = 1.8, .legs = 1.03, .arms = 1.04, .width = 1.16, .head = 0.92, .neck = 0.8, .length = 1., .fingers = true, .tail = 0}; SkelBones body = {0}; const char *why = NULL;
    if (!skel_template(m, "biped", &b, (NearAsk){0}, &body, &why)) give_up(why);
    for (size_t i = 0; i < body.n; i++) chassis_bone(kit, body.p[i].name, body.p[i].on ? body.p[i].on : "", body.p[i].at);
    hips(kit);
    waist(kit);
    chest(kit, number);
    head(kit);
    BOTH(kit) {
        arm(kit, number);
        hand(kit);
        leg(kit, number);
        foot(kit);
    }
}

/// A stack of ribs, round as `o` is, from the one height to the other.
static void bellows(Kit *kit, Fr fr, V2s o, float long_, size_t ribs) {
    Mem *m = kit->m;
    Secs s = {0};
    size_t ribs2 = kit->fine < 0.6f ? (ribs + 2 - 1) / 2 : ribs;
    for (size_t i = 0; i < ribs2; i++) {
        FOR(V2, of1, {{0.08f, 0.12f}}, {{0.3f, 0.f}}, {{0.6f, 0.f}}, {{0.84f, 0.12f}}) {
            float k = X(of1);
            float d = Y(of1);
            float t = ((float)i + k) / (float)ribs2;
            
            float r = 0.f; EACH(V2, q, o) r = mostf(r, hypotf(X(q), Y(q)));
            PUSH(m, s, ((Sec){t * long_, chassis_inset(m, o, d * r)}));
        }
    }
    chassis_stuff(kit, MECH_RUBBER);
    chassis_shell(kit, fr, s, 0.001f);
}

static void hips(Kit *kit) {
    Mem *m = kit->m;
    V3 p = chassis_of(kit, "pelvis");
    chassis_on(kit, "pelvis");
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(add(p, v3(0.f, 0.005f, -0.01f))), v3(0.19f, 0.13f, 0.10f), 0.022f);
    chassis_block(kit, fr_at(add(p, v3(0.f, 0.004f, -0.065f))), v3(0.09f, 0.10f, 0.05f), 0.018f);
    // What shields the front, the back and the sides.
    Fr front = fr_face(add(p, v3(0.f, -0.060f, -0.012f)), unit(v3(0.f, -1.f, -0.12f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, front, THE(V2s, {{-0.028f, -0.085f}}, {{0.028f, -0.085f}}, {{0.062f, -0.012f}}, {{0.070f, 0.046f}}, {{-0.070f, 0.046f}}, {{-0.062f, -0.012f}}), 0.020f, 0.005f, 0.014f, 0.002f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_go(front, v3(0.f, 0.012f, 0.018f)), 0.013f, 0.008f, 0.002f);
    chassis_bolts(kit, fr_go(front, v3(0.f, 0.f, 0.020f)), THE(V2s, {{-0.052f, 0.034f}}, {{0.052f, 0.034f}}), 0.0042f);
    Fr back = fr_face(add(p, v3(0.f, 0.066f, 0.0f)), unit(v3(0.f, 1.f, 0.05f)), UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, back, chassis_cut(m, 0.15f, 0.11f, 0.028f), 0.020f, 0.005f, 0.014f, -0.002f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, fr_go(back, v3(0.f, 0.f, 0.016f)), 0.085f, 0.052f, 4, 0.012f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_steps(kit, fr_at(add(p, v3(0.f, 0.004f, 0.030f))), chassis_sect(m, 0.105f, 0.075f, 0.075f, 0.04f, 3), THE(V2s, {{0.006f, 0.f}}, {{0.f, 0.006f}}, {{0.f, 0.026f}}, {{0.006f, 0.032f}}));
    BOTH(kit) {
        chassis_on(kit, "pelvis");
        Fr f = fr_face(add(p, v3(0.112f, 0.002f, 0.030f)), unit(v3(1.f, 0.f, 0.24f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, f, chassis_corners(m, 0.142f, 0.100f, ((F4){{0.034f, 0.024f, 0.024f, 0.034f}})), 0.020f, 0.0055f, 0.013f, 0.002f);
        chassis_bolts(kit, fr_go(f, v3(0.f, 0.f, 0.020f)), THE(V2s, {{-0.054f, 0.032f}}, {{0.054f, 0.032f}}), 0.004f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_plate(kit, fr_go(f, v3(0.f, -0.014f, 0.0205f)), chassis_corners(m, 0.070f, 0.016f, ((F4){{0.005f, 0.005f, 0.005f, 0.005f}})), 0.005f, 0.0015f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(add(p, v3(0.098f, 0.004f, 0.018f))), v3(0.05f, 0.09f, 0.05f), 0.010f);
    }
}

static void waist(Kit *kit) {
    Mem *m = kit->m;
    V3s at = EACH_OF(V3s, e1, THE(Words, "spine_01", "spine_02", "spine_03", "spine_04"), chassis_of(kit, e1));
    for (size_t i = 0; i < 3; i++) {
        const char *name = ((const char *[]){"spine_01", "spine_02", "spine_03"})[i];
        V3 a = AT(at, i);
        float z = Z(AT(at, i + 1)) - Z(AT(at, i));
        Fr low = fr_face(v3(0.f, Y(a) + 0.004f, Z(a) - z * 0.42f), UP, AHEAD);
        chassis_on(kit, name);
        float w = ((const float[]){0.100f, 0.094f, 0.100f})[i];
        bellows(kit, low, chassis_sect(m, w, 0.072f, 0.066f, 0.05f, 3), z * 1.12f, 3);
        // A link of its back, and a plate before.
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(v3(0.f, Y(a) + 0.074f, Z(a))), v3(0.052f, 0.034f, z * 0.66f), 0.008f);
        chassis_stuff(kit, MECH_STEEL);
        chassis_drum(kit, fr_face(v3(-0.034f, Y(a) + 0.078f, Z(a)), ASIDE, UP), 0.010f, 0.068f, 0.002f);
        Fr f = fr_face(v3(0.f, Y(a) - 0.066f, Z(a) + 0.002f), unit(v3(0.f, -1.f, 0.03f)), UP);
        chassis_stuff(kit, i == 1 ? MECH_TRIM : MECH_ARMOR);
        chassis_plate(kit, f, chassis_corners(m, 0.112f - 0.006f * (float)i, z * 0.74f, ((F4){{0.014f, 0.010f, 0.010f, 0.014f}})), 0.016f, 0.005f);
        // And one down either flank, that laps the next.
        FOR(float, s, -1.f, 1.f) {
            Fr q = fr_face(v3(s * (w - 0.004f), Y(a) + 0.006f, Z(a)), unit(v3(s, -0.08f, 0.10f)), UP);
            chassis_stuff(kit, i == 1 ? MECH_TRIM : MECH_ARMOR);
            chassis_plate(kit, q, chassis_corners(m, 0.062f, z * 0.80f, ((F4){{0.012f, 0.012f, 0.012f, 0.012f}})), 0.013f, 0.004f);
        }
    }
    BOTH(kit) {
        V3 p = chassis_of(kit, "pelvis");
        V3 c = chassis_of(kit, "spine_04");
        chassis_ram(kit, "piston_waist_*", "pelvis", add(p, v3(0.088f, 0.050f, 0.052f)), "spine_04", add(c, v3(0.108f, 0.048f, -0.004f)), 0.0105f);
        chassis_hose(kit, "pelvis", add(p, v3(0.076f, -0.050f, 0.052f)), v3(0.5f, -0.5f, 1.f), "spine_04", add(c, v3(0.090f, -0.060f, -0.014f)), v3(0.5f, -0.5f, -1.f), 0.10f, 0.0085f);
    }
}

static void chest(Kit *kit, const char *number) {
    Mem *m = kit->m;
    V3 c = chassis_of(kit, "spine_05");
    float z0 = Z(chassis_of(kit, "spine_04")) - 0.028f;
    chassis_on(kit, "spine_04");
    chassis_stuff(kit, MECH_FRAME);
    chassis_steps(kit, fr_face(v3(0.f, 0.012f, z0), UP, AHEAD), chassis_sect(m, 0.112f, 0.078f, 0.078f, 0.045f, 3), THE(V2s, {{0.010f, 0.f}}, {{0.f, 0.010f}}, {{0.f, 0.040f}}, {{0.010f, 0.050f}}));
    chassis_on(kit, "spine_05");
    // The frame everything is hung on.
    Fr up = fr_face(v3(0.f, 0.010f, z0 + 0.030f), UP, AHEAD);
#define S_(w_b, f_b, b_b, c_b) chassis_sect(m, w_b, f_b, b_b, c_b, 3)
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, up, THE(Secs, {0.f, S_(0.108f, 0.072f, 0.080f, 0.04f)}, {0.05f, S_(0.142f, 0.098f, 0.098f, 0.05f)}, {0.11f, S_(0.165f, 0.112f, 0.104f, 0.05f)}, {0.165f, S_(0.150f, 0.092f, 0.096f, 0.05f)}, {0.205f, S_(0.085f, 0.060f, 0.070f, 0.04f)}), 0.006f);
    // The middle of it: a housing with the light of its core, and what it breathes through.
    Fr mid = fr_face(v3(0.f, -0.1015f, Z(c) + 0.002f), unit(v3(0.f, -1.f, 0.06f)), UP);
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, mid, THE(V2s, {{-0.022f, -0.050f}}, {{0.022f, -0.050f}}, {{0.036f, -0.022f}}, {{0.036f, 0.030f}}, {{0.022f, 0.056f}}, {{-0.022f, 0.056f}}, {{-0.036f, 0.030f}}, {{-0.036f, -0.022f}}), 0.024f, 0.005f, 0.009f, -0.004f);
    chassis_lens(kit, fr_go(mid, v3(0.f, 0.004f, 0.020f)), 0.0165f, 0.012f);
    Fr low = fr_face(v3(0.f, -0.066f, Z(c) - 0.080f), unit(v3(0.f, -1.f, -0.42f)), UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, low, 0.125f, 0.046f, 4, 0.018f);
    // Leads from under the collar to the breast.
    FOR(float, x, -1.f, 1.f) {
        chassis_cable(kit, THE(V3s, {{x * 0.050f, -0.046f, Z(c) + 0.100f}}, {{x * 0.072f, -0.078f, Z(c) + 0.092f}}, {{x * 0.076f, -0.104f, Z(c) + 0.068f}}, {{x * 0.070f, -0.106f, Z(c) + 0.040f}}), 0.0052f);
    }
    Fr collar = fr_face(v3(0.f, 0.006f, Z(c) + 0.088f), UP, AHEAD);
    chassis_stuff(kit, MECH_TRIM);
    chassis_pipe(kit, collar, 0.066f, 0.050f, 0.022f, 0.004f);
    BOTH(kit) {
        chassis_on(kit, "spine_05");
        // Breast: a large plate that turns round the side, a smaller one let into it.
        Fr f = fr_face(v3(0.086f, -0.094f, Z(c) + 0.010f), unit(v3(0.42f, -1.f, 0.10f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, f, THE(V2s, {{-0.050f, -0.052f}}, {{0.040f, -0.066f}}, {{0.074f, -0.030f}}, {{0.080f, 0.022f}}, {{0.058f, 0.060f}}, {{-0.026f, 0.066f}}, {{-0.050f, 0.044f}}), 0.026f, 0.0065f, 0.013f, 0.002f);
        // The mark of its kind: a yoke that comes to a point over its heart.
        chassis_stuff(kit, MECH_TRIM);
        chassis_panel(kit, fr_go(f, v3(0.f, 0.f, 0.025f)), THE(V2s, {{-0.044f, -0.026f}}, {{-0.020f, 0.002f}}, {{0.074f, 0.006f}}, {{0.071f, 0.030f}}, {{0.054f, 0.054f}}, {{-0.024f, 0.060f}}, {{-0.044f, 0.042f}}), 0.0075f, 0.0022f, 0.0055f, 0.0005f);
        chassis_bolts(kit, fr_go(f, v3(0.f, 0.f, 0.026f)), THE(V2s, {{0.066f, -0.020f}}, {{-0.038f, -0.044f}}, {{0.034f, -0.056f}}), 0.0042f);
        chassis_bolts(kit, fr_go(f, v3(0.f, 0.f, 0.0328f)), THE(V2s, {{-0.034f, 0.044f}}, {{0.050f, 0.044f}}), 0.0034f);
        if (chassis_right(kit)) {
            chassis_letters(kit, fr_go(f, v3(0.014f, 0.029f, 0.0330f)), number, 0.030f);
        } else {
            chassis_slots(kit, fr_go(f, v3(0.012f, 0.030f, 0.0330f)), 0.044f, 0.020f, 5);
        }
        chassis_seam(kit, fr_go(f, v3(0.f, 0.f, 0.0282f)), THE(V2s, {{-0.010f, -0.050f}}, {{-0.010f, -0.024f}}, {{0.004f, -0.012f}}, {{0.066f, -0.012f}}), 0.0020f);
        // Over the shoulder.
        Fr t = fr_face(v3(0.092f, 0.006f, Z(c) + 0.092f), unit(v3(0.50f, -0.10f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, t, chassis_corners(m, 0.098f, 0.140f, ((F4){{0.024f, 0.024f, 0.018f, 0.018f}})), 0.020f, 0.005f, 0.012f, 0.0015f);
        chassis_hatch(kit, fr_go(t, v3(0.004f, -0.020f, 0.0215f)), 0.044f, 0.050f);
        chassis_slots(kit, fr_go(t, v3(0.004f, 0.038f, 0.0217f)), 0.046f, 0.018f, 5);
        // Ribs, and a duct under the arm.
        Fr r = fr_face(v3(0.138f, 0.006f, Z(c) - 0.050f), unit(v3(1.f, 0.f, -0.32f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, r, chassis_corners(m, 0.130f, 0.070f, ((F4){{0.026f, 0.012f, 0.012f, 0.026f}})), 0.016f, 0.004f, 0.011f, -0.002f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, fr_go(r, v3(0.f, -0.002f, 0.012f)), 0.070f, 0.036f, 3, 0.010f);
        // Back: a pack in two halves, its outlets above.
        Fr k = fr_face(v3(0.062f, 0.100f, Z(c) + 0.006f), unit(v3(0.16f, 1.f, 0.04f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, k, chassis_corners(m, 0.098f, 0.168f, ((F4){{0.026f, 0.020f, 0.026f, 0.010f}})), 0.056f, 0.008f, 0.014f, -0.003f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_louvres(kit, fr_go(k, v3(0.f, -0.024f, 0.050f)), 0.060f, 0.078f, 6, 0.016f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_plate(kit, fr_go(k, v3(0.f, 0.048f, 0.054f)), chassis_cut(m, 0.058f, 0.024f, 0.006f), 0.006f, 0.002f);
        chassis_bolts(kit, fr_go(k, v3(0.f, 0.048f, 0.060f)), THE(V2s, {{-0.021f, 0.f}}, {{0.021f, 0.f}}), 0.0036f);
        chassis_seam(kit, fr_go(k, v3(0.f, 0.f, 0.0532f)), THE(V2s, {{-0.034f, 0.030f}}, {{0.034f, 0.030f}}), 0.0020f);
        chassis_bolts(kit, fr_go(k, v3(0.f, 0.f, 0.056f)), THE(V2s, {{-0.040f, -0.074f}}, {{0.032f, -0.074f}}, {{-0.040f, 0.062f}}, {{0.036f, 0.066f}}), 0.0036f);
        Fr e = fr_face(v3(0.066f, 0.140f, Z(c) + 0.078f), unit(v3(0.10f, 0.30f, 1.f)), AHEAD);
        chassis_stuff(kit, MECH_STEEL);
        chassis_turned(kit, e, THE(V2s, {{0.017f, -0.02f}}, {{0.019f, 0.f}}, {{0.019f, 0.006f}}, {{0.0165f, 0.008f}}, {{0.0165f, 0.034f}}, {{0.019f, 0.036f}}, {{0.019f, 0.044f}}, {{0.0145f, 0.044f}}, {{0.0145f, 0.02f}}));
    }
    // Where the leads to its head come out.
    float up2 = Z(chassis_of(kit, "neck_01")) - 0.018f;
    FOR(float, x, -0.050f, 0.050f) {
        chassis_on(kit, "spine_05");
        chassis_stuff(kit, MECH_FRAME);
        chassis_block(kit, fr_at(v3(x, 0.088f, up2)), v3(0.030f, 0.034f, 0.056f), 0.006f);
    }
    chassis_on(kit, "spine_05");
    chassis_stuff(kit, MECH_FRAME);
    chassis_block(kit, fr_at(v3(0.f, 0.128f, Z(c) - 0.004f)), v3(0.030f, 0.050f, 0.150f), 0.008f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_cable(kit, THE(V3s, {{-0.012f, 0.158f, Z(c) + 0.06f}}, {{-0.012f, 0.166f, Z(c)}}, {{-0.012f, 0.150f, Z(c) - 0.08f}}), 0.005f);
    chassis_cable(kit, THE(V3s, {{0.012f, 0.158f, Z(c) + 0.06f}}, {{0.012f, 0.166f, Z(c)}}, {{0.012f, 0.150f, Z(c) - 0.08f}}), 0.005f);
#undef S_
}

static void head(Kit *kit) {
    Mem *m = kit->m;
    V3 n = chassis_of(kit, "neck_01");
    V3 n2 = chassis_of(kit, "neck_02");
    V3 h = chassis_of(kit, "head");
    chassis_on(kit, "neck_01");
    bellows(kit, fr_face(sub(n, v3(0.f, 0.f, 0.018f)), sub(n2, n), AHEAD), chassis_ring(m, 0.043f, 16), Z(n2) - Z(n) + 0.020f, 3);
    chassis_on(kit, "neck_02");
    bellows(kit, fr_face(n2, sub(h, n2), AHEAD), chassis_ring(m, 0.040f, 16), Z(h) - Z(n2) + 0.012f, 2);
    chassis_on(kit, "head");
    Fr f = fr_face(v3(0.f, Y(h) + 0.004f, Z(h) - 0.004f), UP, AHEAD);
#define S_(w_b, f_b, b_b, c_b) chassis_sect(m, w_b, f_b, b_b, c_b, 6)
    // The skull under its plates.
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {0.f, S_(0.040f, 0.050f, 0.046f, 0.03f)}, {0.03f, S_(0.054f, 0.076f, 0.066f, 0.035f)}, {0.09f, S_(0.066f, 0.086f, 0.084f, 0.04f)}, {0.16f, S_(0.062f, 0.076f, 0.084f, 0.04f)}, {0.20f, S_(0.036f, 0.040f, 0.056f, 0.03f)}), 0.004f);
    // Cap, over brow and back.
    Secs round_ = chassis_rounder(kit, THE(Secs, {0.128f, S_(0.075f, 0.106f, 0.094f, 0.040f)}, {0.150f, S_(0.075f, 0.104f, 0.096f, 0.042f)}, {0.178f, S_(0.068f, 0.088f, 0.090f, 0.042f)}, {0.203f, S_(0.050f, 0.058f, 0.070f, 0.036f)}, {0.216f, S_(0.026f, 0.026f, 0.040f, 0.02f)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, round_, 0.004f, THE(Floats, 0.164f), 0.0035f);
    // The band it sees through, and the light in it.
    chassis_stuff(kit, MECH_LENS);
    chassis_shell(kit, f, THE(Secs, {0.082f, S_(0.068f, 0.092f, 0.020f, 0.036f)}, {0.105f, S_(0.070f, 0.098f, 0.020f, 0.036f)}, {0.130f, S_(0.070f, 0.099f, 0.020f, 0.036f)}), 0.002f);
    chassis_glow(kit, v3(0.f, 0.018f, 0.f));
    chassis_clad(kit, f, THE(Secs, {0.082f, S_(0.068f, 0.092f, 0.020f, 0.036f)}, {0.105f, S_(0.070f, 0.098f, 0.020f, 0.036f)}, {0.130f, S_(0.070f, 0.099f, 0.020f, 0.036f)}), v2(0.1015f, 0.1105f), v2(48.f, 132.f), 0.0014f, 0.0005f);
    // Jaw and cheeks.
    Secs round_2 = chassis_rounder(kit, THE(Secs, {0.006f, S_(0.036f, 0.070f, 0.010f, 0.022f)}, {0.030f, S_(0.052f, 0.092f, 0.010f, 0.028f)}, {0.066f, S_(0.063f, 0.100f, 0.012f, 0.034f)}, {0.080f, S_(0.066f, 0.098f, 0.014f, 0.036f)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_shell(kit, f, round_2, 0.004f);
    Fr chin = fr_face(v3(0.f, Y(f.o) - 0.094f, Z(h) + 0.036f), unit(v3(0.f, -1.f, -0.22f)), UP);
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, chin, 0.044f, 0.036f, 3, 0.011f);
    // The back of it.
    Fr back = fr_face(v3(0.f, Y(f.o) + 0.080f, Z(h) + 0.080f), unit(v3(0.f, 1.f, 0.f)), UP);
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, back, chassis_cut(m, 0.080f, 0.090f, 0.022f), 0.018f, 0.004f, 0.010f, -0.002f);
    // A crest from its brow back over the cap, and a hood that shades what it sees through.
    float o = Y(f.o);
    V2s crest = THE(V2s, {{-0.108f, 0.146f}}, {{-0.092f, 0.180f}}, {{-0.056f, 0.212f}}, {{-0.006f, 0.226f}}, {{0.046f, 0.216f}}, {{0.080f, 0.184f}}, {{0.092f, 0.146f}});
    Rows rings = ({ __auto_type of2 = crest; MANY_OF(Rows, of2.n, i3, ({ float y = X(of2.p[i3]); float z = Y(of2.p[i3]); ({ float w = ((const float[]){0.0075f, 0.0115f, 0.0125f, 0.0120f, 0.0110f, 0.0095f, 0.0070f})[i3]; V2 a = AT(crest, (i3 ? i3 - 1 : 0)); V2 b = AT(crest, least_of((i3 + 1), 6)); V3 way = unit(v3(0.f, X(b) - X(a), Y(b) - Y(a))); V3 out = v3(0.f, -Z(way), Y(way)); EACH_OF(V3s, e4, ({ V2s back_ = AGAIN(KEPT(V2s, {{w, -0.016f}}, {{w, 0.004f}}, {{w * 0.55f, 0.0095f}}, {{-w * 0.55f, 0.0095f}}, {{-w, 0.004f}}, {{-w, -0.016f}})); ROUND_AGAIN(back_); back_; }), ({ float x = X(e4); float u = Y(e4); add(v3(x, o + y, Z(h) - 0.004f + z), mul(out, u)); })); }); })); });
    chassis_stuff(kit, MECH_TRIM);
    chassis_rings(kit, rings, true, true);
    Secs hood = chassis_rounder(kit, THE(Secs, {0.126f, S_(0.0755f, 0.107f, -0.020f, 0.040f)}, {0.138f, S_(0.0760f, 0.109f, -0.020f, 0.040f)}, {0.152f, S_(0.0755f, 0.105f, -0.020f, 0.042f)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_clad(kit, f, hood, v2(0.127f, 0.151f), v2(30.f, 150.f), 0.0045f, 0.0016f);
    BOTH(kit) {
        chassis_on(kit, "head");
        Fr e = fr_face(v3(0.062f, Y(f.o) + 0.012f, Z(h) + 0.092f), ASIDE, UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_turned(kit, e, THE(V2s, {{0.034f, 0.f}}, {{0.034f, 0.014f}}, {{0.030f, 0.018f}}, {{0.026f, 0.018f}}, {{0.024f, 0.014f}}, {{0.018f, 0.014f}}));
        chassis_stuff(kit, MECH_STEEL);
        chassis_turned(kit, e, THE(V2s, {{0.014f, 0.010f}}, {{0.014f, 0.020f}}, {{0.011f, 0.023f}}));
        chassis_stuff(kit, MECH_TRIM);
        chassis_block(kit, fr_turn(fr_go(e, v3(-0.022f, 0.030f, 0.010f)), 2, 18.f), v3(0.016f, 0.052f, 0.012f), 0.003f);
        // Its cheek: a guard that sweeps back from the jaw to the ear.
        Fr g = fr_face(v3(0.0635f, o - 0.040f, Z(h) + 0.050f), unit(v3(1.f, -0.42f, -0.10f)), UP);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_panel(kit, g, ({ V2s back_ = AGAIN(EACH_OF(V2s, e5, THE(V2s, {{-0.046f, -0.020f}}, {{-0.010f, -0.036f}}, {{0.024f, -0.030f}}, {{0.034f, -0.012f}}, {{0.020f, 0.018f}}, {{-0.040f, 0.022f}}), ({ float x = X(e5); float y = Y(e5); v2(-x, y); }))); ROUND_AGAIN(back_); back_; }), 0.009f, 0.003f, 0.006f, -0.001f);
        // Round its cap: a rail with a screw at either end, and a sensor at the temple of one side.
        Fr q = fr_face(v3(0.071f, Y(f.o) + 0.006f, Z(h) + 0.152f), unit(v3(1.f, 0.f, 0.12f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_plate(kit, q, chassis_corners(m, 0.090f, 0.018f, ((F4){{0.004f, 0.006f, 0.006f, 0.004f}})), 0.007f, 0.002f);
        chassis_bolts(kit, fr_go(q, v3(0.f, 0.f, 0.007f)), THE(V2s, {{-0.036f, 0.f}}, {{0.036f, 0.f}}), 0.0030f);
        chassis_slots(kit, fr_go(q, v3(0.f, 0.f, 0.0072f)), 0.044f, 0.007f, 6);
        Fr u = fr_face(v3(0.0600f, Y(f.o) - 0.058f, Z(h) + 0.042f), unit(v3(0.72f, -1.f, -0.1f)), UP);
        chassis_stuff(kit, MECH_FRAME);
        chassis_turned(kit, u, THE(V2s, {{0.0125f, -0.006f}}, {{0.0125f, 0.005f}}, {{0.0110f, 0.0065f}}, {{0.0085f, 0.0065f}}, {{0.0080f, 0.003f}}));
        chassis_stuff(kit, MECH_DARK);
        chassis_turned(kit, u, THE(V2s, {{0.0082f, 0.002f}}, {{0.0082f, 0.0042f}}, {{0.f, 0.0042f}}));
        float long_ = chassis_right(kit) ? 0.100f : 0.042f;
        Fr a = fr_go(e, v3(-0.028f, 0.050f, 0.010f));
        chassis_stuff(kit, MECH_STEEL);
        chassis_tube(kit, THE(V3s, a.o, fr_p(a, v3(-0.010f, long_, 0.f))), 0.0028f, 0.0012f, 6);
        chassis_hose(kit, "head", v3(0.034f, Y(f.o) + 0.078f, Z(h) + 0.044f), v3(0.2f, 1.f, -0.5f), "spine_05", v3(0.050f, 0.098f, Z(n) + 0.010f), v3(0.f, 0.5f, 1.f), 0.30f, 0.0062f);
    }
#undef S_
}

static void arm(Kit *kit, const char *number) {
    Mem *m = kit->m;
    V3 c = chassis_of(kit, "clavicle_*");
    V3 s = chassis_of(kit, "upperarm_*");
    V3 e = chassis_of(kit, "lowerarm_*");
    V3 w = chassis_of(kit, "hand_*");
    chassis_on(kit, "clavicle_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_tube(kit, THE(V3s, add(c, v3(0.05f, 0.01f, -0.01f)), sub(s, v3(0.02f, 0.f, 0.f))), 0.036f, 0.f, 12);
    chassis_hub(kit, fr_face(s, AHEAD, UP), 0.050f, 0.112f);
    Fr f = fr_along(s, e, AHEAD);
    float l = len(sub(e, s));
    chassis_on(kit, "upperarm_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {-0.030f, chassis_sect(m, 0.030f, 0.034f, 0.034f, 0.012f, 2)}, {l * 0.3f, chassis_sect(m, 0.032f, 0.034f, 0.034f, 0.012f, 2)}, {l * 0.90f, chassis_sect(m, 0.026f, 0.028f, 0.028f, 0.010f, 2)}), 0.005f);
    // The shoulder's guard, in two that lap.
#define G_(x_b, w_b, d_b, c_b) EACH_OF(V2s, e2, chassis_sect(m, w_b, d_b, d_b, c_b, 5), v2(X(e2) + x_b, Y(e2)))
    Secs round_ = chassis_rounder(kit, THE(Secs, {-0.060f, G_(0.012f, 0.032f, 0.042f, 0.022f)}, {-0.038f, G_(0.012f, 0.050f, 0.062f, 0.026f)}, {0.008f, G_(0.012f, 0.054f, 0.068f, 0.026f)}, {0.078f, G_(0.010f, 0.047f, 0.058f, 0.022f)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, round_, 0.005f, THE(Floats, 0.034f), 0.004f);
    Fr top = fr_side(f, v3(1.f, 0.f, 0.f), v3(0.063f, 0.f, -0.004f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, top, THE(V2s, {{-0.044f, -0.040f}}, {{0.044f, -0.040f}}, {{0.044f, 0.020f}}, {{0.024f, 0.044f}}, {{-0.024f, 0.044f}}, {{-0.044f, 0.020f}}), 0.010f, 0.003f, 0.008f, -0.002f);
    chassis_bolts(kit, fr_go(top, v3(0.f, 0.f, 0.010f)), THE(V2s, {{-0.035f, -0.032f}}, {{0.035f, -0.032f}}), 0.0036f);
    if (!chassis_right(kit)) {
        chassis_letters(kit, fr_turn(fr_go(top, v3(0.f, 0.f, 0.008f)), 2, 180.f), number, 0.034f);
    }
    Secs sh = THE(Secs, {0.094f, chassis_sect(m, 0.044f, 0.046f, 0.042f, 0.016f, 3)}, {l * 0.6f, chassis_sect(m, 0.046f, 0.048f, 0.044f, 0.016f, 3)}, {l * 0.80f, chassis_sect(m, 0.037f, 0.039f, 0.036f, 0.014f, 3)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, sh, 0.004f, THE(Floats, l * 0.70f), 0.0035f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, f, sh, v2(0.104f, l * 0.68f), v2(-38.f, 62.f), 0.007f, 0.0022f);
        chassis_slots(kit, fr_go(c2, v3(0.f, -0.004f, 0.0004f)), 0.030f, 0.022f, 4);
        chassis_stuff(kit, MECH_TRIM);
        chassis_clad(kit, f, sh, v2(0.112f, l * 0.72f), v2(76.f, 150.f), 0.005f, 0.0018f);
    }
    // Elbow.
    chassis_on(kit, "lowerarm_*");
    Fr g = fr_along(e, w, AHEAD);
    float k = len(sub(w, e));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_side(fr_go(f, v3(0.f, 0.f, l)), v3(1.f, 0.f, 0.f), v3(0.f, 0.f, 0.f)), 0.034f, 0.084f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, g, THE(Secs, {0.010f, chassis_sect(m, 0.024f, 0.028f, 0.028f, 0.010f, 2)}, {k * 0.5f, chassis_sect(m, 0.030f, 0.032f, 0.032f, 0.012f, 2)}, {k * 0.96f, chassis_sect(m, 0.021f, 0.024f, 0.024f, 0.010f, 2)}), 0.004f);
    Secs sh2 = THE(Secs, {0.042f, chassis_sect(m, 0.040f, 0.036f, 0.040f, 0.014f, 3)}, {0.085f, chassis_sect(m, 0.050f, 0.046f, 0.050f, 0.018f, 3)}, {k * 0.62f, chassis_sect(m, 0.047f, 0.044f, 0.046f, 0.017f, 3)}, {k * 0.88f, chassis_sect(m, 0.034f, 0.034f, 0.034f, 0.013f, 3)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, g, sh2, 0.005f, THE(Floats, k * 0.74f), 0.0035f);
    if (chassis_small(kit)) {
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, g, sh2, v2(0.060f, k * 0.60f), v2(66.f, 168.f), 0.007f, 0.0022f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, g, sh2, v2(k * 0.62f, k * 0.84f), v2(58.f, 176.f), 0.005f, 0.002f);
        chassis_studs(kit, THE(V2s, {{0.5f, 0.12f}}, {{0.5f, 0.88f}}), 0.0032f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_clad(kit, g, sh2, v2(0.075f, k * 0.66f), v2(196.f, 300.f), 0.004f, 0.0015f);
    }
    Fr o = fr_side(g, v3(1.f, 0.f, 0.f), v3(0.049f, 0.f, k * 0.48f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, o, chassis_corners(m, 0.050f, 0.100f, ((F4){{0.012f, 0.016f, 0.016f, 0.012f}})), 0.012f, 0.003f, 0.008f, -0.002f);
    chassis_glow(kit, mul(o.z, -0.014f));
    chassis_plate(kit, fr_go(o, v3(0.f, 0.0f, 0.009f)), chassis_cut(m, 0.006f, 0.052f, 0.002f), 0.002f, 0.0006f);
    chassis_bolts(kit, fr_go(o, v3(0.f, 0.f, 0.012f)), THE(V2s, {{-0.016f, -0.036f}}, {{0.016f, -0.036f}}, {{-0.013f, 0.038f}}, {{0.013f, 0.038f}}), 0.0030f);
    chassis_stuff(kit, MECH_STEEL);
    chassis_pipe(kit, fr_go(g, v3(0.f, 0.f, k * 0.90f)), 0.030f, 0.018f, 0.014f, 0.003f);
    chassis_ram(kit, "piston_elbow_*", "upperarm_*", fr_p(f, v3(0.f, -0.050f, l * 0.52f)), "lowerarm_*", fr_p(g, v3(0.f, -0.046f, 0.052f)), 0.0105f);
    chassis_hose(kit, "upperarm_*", fr_p(f, v3(0.036f, 0.012f, l * 0.77f)), fr_v(f, v3(1.f, 0.1f, 0.8f)), "lowerarm_*", fr_p(g, v3(0.044f, 0.014f, k * 0.27f)), fr_v(g, v3(1.f, 0.1f, -0.8f)), 0.20f, 0.0068f);
#undef G_
}

static void hand(Kit *kit) {
    Mem *m = kit->m;
    V3 h = chassis_of(kit, "hand_*");
    V3 k = chassis_of(kit, "middle_01_*");
    Fr f = fr_along(h, k, AHEAD);
    float l = len(sub(k, h));
    chassis_on(kit, "hand_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_drum(kit, fr_go(f, v3(0.f, 0.f, -0.012f)), 0.021f, 0.022f, 0.003f);
    chassis_shell(kit, f, THE(Secs, {0.004f, chassis_sect(m, 0.014f, 0.026f, 0.026f, 0.008f, 2)}, {l * 0.4f, chassis_sect(m, 0.016f, 0.042f, 0.042f, 0.010f, 2)}, {l * 0.98f, chassis_sect(m, 0.013f, 0.044f, 0.044f, 0.008f, 2)}), 0.003f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_panel(kit, fr_side(f, v3(1.f, 0.f, 0.f), v3(0.014f, 0.f, l * 0.54f)), chassis_corners(m, 0.066f, l * 0.78f, ((F4){{0.008f, 0.016f, 0.016f, 0.008f}})), 0.009f, 0.003f, 0.008f, 0.001f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_plate(kit, fr_side(f, v3(-1.f, 0.f, 0.f), v3(-0.014f, 0.f, l * 0.56f)), chassis_cut(m, 0.062f, l * 0.66f, 0.012f), 0.006f, 0.002f);
    FOR(KitName, d, "thumb", "index", "middle", "ring", "pinky") {
        V3s at = MANY_OF(V3s, 3 + 1 - 1, i1, chassis_of(kit, rig_words(m, "%s_%02zu_*", d, (i1 + 1))));
        V3 tip = add(AT(at, 2), mul(unit(sub(AT(at, 2), AT(at, 1))), 0.024f));
        float r = !strcmp(d, "thumb") ? 0.0112f : !strcmp(d, "pinky") ? 0.0088f : 0.0100f;
        for (size_t i = 0; i < 3; i++) {
            V3 a = AT(at, i);
            V3 b = i < 2 ? AT(at, i + 1) : tip;
            Fr g = fr_along(a, b, AHEAD);
            float l2 = len(sub(b, a));
            chassis_on(kit, rig_words(m, "%s_%02zu_*", d, i + 1));
            float r2 = r * (1.f - 0.07f * (float)i);
            size_t n = chassis_small(kit) ? 10 : 6;
            chassis_stuff(kit, MECH_STEEL);
            chassis_turned_by(kit, fr_side(g, v3(0.f, 1.f, 0.f), v3(0.f, -r2 * 0.98f, 0.f)), THE(V2s, {{r2 * 0.72f, 0.f}}, {{r2 * 0.80f, r2 * 0.1f}}, {{r2 * 0.80f, r2 * 1.86f}}, {{r2 * 0.72f, r2 * 1.96f}}), n);
#define S_(k_c) chassis_sect(m, r2 * k_c, r2 * k_c * 0.94f, r2 * k_c * 0.94f, r2 * 0.34f, 1)
            chassis_stuff(kit, i == 2 ? MECH_RUBBER : MECH_FRAME);
            chassis_shell(kit, g, THE(Secs, {r2 * 0.45f, S_(0.74f)}, {l2 * 0.42f, S_(0.92f)}, {l2 * (i == 2 ? 0.7f : 0.86f), S_(0.86f)}, {l2 * (i == 2 ? 1.12f : 0.97f), S_((i == 2 ? 0.5f : 0.74f))}), r2 * 0.10f);
            if (i < 2) {
                chassis_stuff(kit, MECH_ARMOR);
                chassis_plate(kit, fr_side(g, v3(1.f, 0.f, 0.f), v3(r2 * 0.80f, 0.f, l2 * 0.50f)), chassis_cut(m, r2 * 1.35f, l2 * 0.62f, r2 * 0.3f), r2 * 0.34f, r2 * 0.14f);
            }
        }
    }
#undef S_
}

static void leg(Kit *kit, const char *number) {
    Mem *m = kit->m;
    V3 h = chassis_of(kit, "thigh_*");
    V3 k = chassis_of(kit, "calf_*");
    V3 a = chassis_of(kit, "foot_*");
    Fr f = fr_along(h, k, AHEAD);
    float l = len(sub(k, h));
    chassis_on(kit, "thigh_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(add(h, v3(0.014f, 0.f, 0.f)), ASIDE, UP), 0.056f, 0.086f);
    chassis_shell(kit, f, THE(Secs, {0.0f, chassis_sect(m, 0.036f, 0.038f, 0.038f, 0.014f, 2)}, {l * 0.5f, chassis_sect(m, 0.040f, 0.042f, 0.042f, 0.016f, 2)}, {l * 0.93f, chassis_sect(m, 0.030f, 0.034f, 0.034f, 0.012f, 2)}), 0.006f);
    Secs sh = chassis_rounder(kit, THE(Secs, {0.066f, chassis_sect(m, 0.056f, 0.060f, 0.046f, 0.024f, 3)}, {0.115f, chassis_sect(m, 0.072f, 0.082f, 0.062f, 0.032f, 3)}, {l * 0.44f, chassis_sect(m, 0.071f, 0.084f, 0.062f, 0.032f, 3)}, {l * 0.74f, chassis_sect(m, 0.056f, 0.064f, 0.050f, 0.025f, 3)}, {l * 0.905f, chassis_sect(m, 0.048f, 0.050f, 0.038f, 0.020f, 3)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, sh, 0.006f, THE(Floats, 0.140f, l * 0.66f), 0.004f);
    if (chassis_small(kit)) {
        // Laid over its front in two, and round its back.
        chassis_stuff(kit, MECH_ARMOR);
        Fr c = chassis_clad(kit, f, sh, v2(0.096f, l * 0.50f), v2(52.f, 148.f), 0.009f, 0.003f);
        chassis_print(kit, fr_turn(fr_go(c, v3(-0.004f, -0.050f, 0.0004f)), 2, 180.f), "R-19", 0.009f);
        chassis_studs(kit, THE(V2s, {{0.10f, 0.14f}}, {{0.10f, 0.86f}}, {{0.90f, 0.14f}}, {{0.90f, 0.86f}}), 0.0040f);
        chassis_stuff(kit, MECH_ARMOR);
        Fr c2 = chassis_clad(kit, f, sh, v2(l * 0.525f, l * 0.76f), v2(58.f, 142.f), 0.007f, 0.0025f);
        chassis_slots(kit, fr_go(c2, v3(0.f, -0.006f, 0.0004f)), 0.044f, 0.026f, 5);
        chassis_stuff(kit, MECH_TRIM);
        chassis_clad(kit, f, sh, v2(0.130f, l * 0.60f), v2(166.f, 206.f), 0.006f, 0.002f);
        chassis_stuff(kit, MECH_FRAME);
        chassis_clad(kit, f, sh, v2(0.110f, l * 0.70f), v2(226.f, 314.f), 0.005f, 0.002f);
    }
    Fr o = fr_side(f, v3(1.f, 0.f, 0.f), v3(0.069f, 0.006f, l * 0.42f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, o, chassis_corners(m, 0.066f, 0.150f, ((F4){{0.018f, 0.022f, 0.022f, 0.018f}})), 0.012f, 0.0035f, 0.010f, -0.002f);
    chassis_bolts(kit, fr_go(o, v3(0.f, 0.f, 0.012f)), THE(V2s, {{-0.024f, -0.050f}}, {{0.024f, -0.050f}}, {{-0.022f, 0.054f}}, {{0.022f, 0.054f}}), 0.0040f);
    if (chassis_right(kit)) {
        chassis_stripes(kit, fr_go(o, v3(0.f, 0.f, 0.010f)), 0.036f, 0.020f, 4);
    } else {
        chassis_letters(kit, fr_turn(fr_go(o, v3(0.f, 0.f, 0.010f)), 2, 180.f), number, 0.020f);
    }
    // Knee.
    chassis_on(kit, "calf_*");
    Fr g = fr_along(k, a, AHEAD);
    float n = len(sub(a, k));
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(k, ASIDE, UP), 0.043f, 0.106f);
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, g, THE(Secs, {0.010f, chassis_sect(m, 0.030f, 0.034f, 0.034f, 0.012f, 2)}, {n * 0.35f, chassis_sect(m, 0.036f, 0.036f, 0.044f, 0.014f, 2)}, {n * 0.93f, chassis_sect(m, 0.024f, 0.028f, 0.028f, 0.010f, 2)}), 0.005f);
    // Its cap goes round the front of the joint, on a bracket to either side.
    Secs cup = THE(Secs, {-0.066f, chassis_sect(m, 0.044f, 0.048f, 0.040f, 0.026f, 6)}, {-0.030f, chassis_sect(m, 0.050f, 0.060f, 0.040f, 0.034f, 6)}, {0.022f, chassis_sect(m, 0.050f, 0.061f, 0.040f, 0.034f, 6)}, {0.076f, chassis_sect(m, 0.042f, 0.050f, 0.040f, 0.026f, 6)});
    chassis_stuff(kit, MECH_ARMOR);
    chassis_clad(kit, g, cup, v2(-0.060f, 0.072f), v2(24.f, 156.f), 0.011f, 0.0035f);
    chassis_studs(kit, THE(V2s, {{0.86f, 0.5f}}), 0.0040f);
    chassis_stuff(kit, MECH_TRIM);
    chassis_clad(kit, g, EACH_OF(Secs, e1, cup, ({ float z = e1.z; V2s o2 = e1.o; ((Sec){z, chassis_inset(m, o2, -0.0105f)}); })), v2(-0.034f, 0.030f), v2(62.f, 118.f), 0.005f, 0.0018f);
    FOR(float, s, -1.f, 1.f) {
        chassis_stuff(kit, MECH_STEEL);
        chassis_drum(kit, fr_face(add(k, mul(ASIDE, s * 0.052f)), mul(ASIDE, s), UP), 0.020f, 0.010f, 0.002f);
    }
    Secs sh2 = chassis_rounder(kit, THE(Secs, {0.052f, chassis_sect(m, 0.042f, 0.042f, 0.046f, 0.020f, 3)}, {0.118f, chassis_sect(m, 0.057f, 0.050f, 0.080f, 0.032f, 3)}, {n * 0.40f, chassis_sect(m, 0.057f, 0.050f, 0.082f, 0.032f, 3)}, {n * 0.70f, chassis_sect(m, 0.042f, 0.044f, 0.052f, 0.020f, 3)}, {n * 0.925f, chassis_sect(m, 0.035f, 0.038f, 0.037f, 0.016f, 3)}));
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, g, sh2, 0.006f, THE(Floats, n * 0.60f), 0.004f);
    if (chassis_small(kit)) {
        // Calves: a plate to either side of the back, with a line of light between them.
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, g, sh2, v2(0.092f, n * 0.60f), v2(196.f, 262.f), 0.008f, 0.0028f);
        chassis_stuff(kit, MECH_ARMOR);
        chassis_clad(kit, g, sh2, v2(0.092f, n * 0.60f), v2(278.f, 344.f), 0.008f, 0.0028f);
        chassis_glow(kit, fr_v(g, v3(0.f, 0.014f, 0.f)));
        chassis_clad(kit, g, sh2, v2(0.120f, n * 0.40f), v2(267.f, 273.f), 0.002f, 0.0006f);
        chassis_stuff(kit, MECH_TRIM);
        chassis_clad(kit, g, sh2, v2(n * 0.63f, n * 0.735f), v2(150.f, 390.f), 0.004f, 0.0015f);
        chassis_studs(kit, THE(V2s, {{0.5f, 0.36f}}, {{0.5f, 0.64f}}), 0.0034f);
    }
    Fr shin = fr_side(g, v3(0.f, 1.f, 0.f), v3(0.f, 0.045f, n * 0.50f));
    chassis_stuff(kit, MECH_TRIM);
    chassis_panel(kit, shin, chassis_corners(m, 0.048f, 0.190f, ((F4){{0.014f, 0.016f, 0.016f, 0.014f}})), 0.016f, 0.005f, 0.009f, 0.002f);
    chassis_bolts(kit, fr_go(shin, v3(0.f, 0.f, 0.018f)), THE(V2s, {{0.f, -0.070f}}, {{0.f, 0.070f}}), 0.0042f);
    Fr o2 = fr_side(g, v3(1.f, 0.f, 0.f), v3(0.054f, -0.010f, n * 0.36f));
    chassis_stuff(kit, MECH_FRAME);
    chassis_louvres(kit, o2, 0.050f, 0.064f, 4, 0.010f);
    kit->rod = 0.52f;
    chassis_ram(kit, "piston_knee_*", "thigh_*", fr_p(f, v3(0.f, -0.066f, l * 0.28f)), "calf_*", fr_p(g, v3(0.f, -0.068f, 0.066f)), 0.0125f);
    kit->rod = 0.685f;
    chassis_ram(kit, "piston_ankle_*", "calf_*", fr_p(g, v3(0.f, -0.060f, n * 0.66f)), "foot_*", add(a, v3(0.f, 0.056f, -0.022f)), 0.0090f);
    chassis_hose(kit, "thigh_*", fr_p(f, v3(0.050f, -0.016f, l * 0.80f)), fr_v(f, v3(1.f, -0.3f, 0.8f)), "calf_*", fr_p(g, v3(0.052f, -0.022f, 0.100f)), fr_v(g, v3(1.f, -0.3f, -0.8f)), 0.12f, 0.0075f);
}

static void foot(Kit *kit) {
    Mem *m = kit->m;
    V3 a = chassis_of(kit, "foot_*");
    V3 t = chassis_of(kit, "ball_*");
    chassis_on(kit, "foot_*");
    chassis_stuff(kit, MECH_FRAME);
    chassis_hub(kit, fr_face(a, ASIDE, UP), 0.031f, 0.080f);
    // Along the floor, heel to ball: its y is up.
    float x = (X(a) + X(t)) / 2.f;
    float heel = 0.094f;
    Fr f = fr_face(v3(x, heel, 0.f), AHEAD, UP);
    float long_ = heel - Y(t);
#define O_(w_b, lo_b, hi_b, c_b) chassis_sect(m, w_b, hi_b, -lo_b, c_b, 2)
    chassis_stuff(kit, MECH_FRAME);
    chassis_shell(kit, f, THE(Secs, {0.004f, O_(0.034f, 0.012f, 0.056f, 0.012f)}, {0.06f, O_(0.038f, 0.012f, 0.070f, 0.014f)}, {long_ - 0.004f, O_(0.044f, 0.012f, 0.040f, 0.012f)}), 0.005f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, THE(Secs, {-0.002f, O_(0.036f, 0.020f, 0.056f, 0.014f)}, {0.026f, O_(0.042f, 0.020f, 0.062f, 0.015f)}, {0.044f, O_(0.042f, 0.020f, 0.054f, 0.014f)}), 0.005f, THE(Floats, ), 0.f);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, f, THE(Secs, {0.092f, O_(0.044f, 0.020f, 0.078f, 0.018f)}, {0.130f, O_(0.050f, 0.020f, 0.064f, 0.018f)}, {long_ - 0.006f, O_(0.052f, 0.020f, 0.048f, 0.016f)}), 0.005f, THE(Floats, 0.140f), 0.0035f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_steps(kit, fr_at(v3(x, (heel + Y(t)) / 2.f, 0.f)), chassis_corners(m, 0.094f, long_ + 0.004f, ((F4){{0.012f, 0.022f, 0.022f, 0.012f}})), THE(V2s, {{0.004f, 0.f}}, {{0.f, 0.004f}}, {{0.f, 0.013f}}, {{0.003f, 0.016f}}));
    chassis_on(kit, "ball_*");
    Fr g = fr_face(v3(x, Y(t) - 0.004f, 0.f), AHEAD, UP);
    chassis_stuff(kit, MECH_ARMOR);
    chassis_lined(kit, g, THE(Secs, {0.002f, O_(0.052f, 0.018f, 0.047f, 0.015f)}, {0.040f, O_(0.051f, 0.018f, 0.042f, 0.015f)}, {0.078f, O_(0.036f, 0.018f, 0.030f, 0.010f)}), 0.005f, THE(Floats, 0.018f), 0.0035f);
    chassis_stuff(kit, MECH_RUBBER);
    chassis_steps(kit, fr_at(v3(x, Y(t) - 0.045f, 0.f)), chassis_corners(m, 0.102f, 0.080f, ((F4){{0.034f, 0.008f, 0.008f, 0.034f}})), THE(V2s, {{0.004f, 0.f}}, {{0.f, 0.004f}}, {{0.f, 0.013f}}, {{0.003f, 0.016f}}));
    chassis_stuff(kit, MECH_STEEL);
    chassis_drum(kit, fr_face(v3(x - 0.046f, Y(t), 0.024f), ASIDE, UP), 0.011f, 0.092f, 0.002f);
#undef O_
}
