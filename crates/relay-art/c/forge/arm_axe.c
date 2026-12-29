// src/forge/arms/axe.rs in C: a haft through an eye, cheeks drawn thin to a crescent, and an edge ground on both sides.
#include "forge/arm.h"

static const char *const POLLS[] = {"flat", "hammer", "spike", "none", NULL};
const char *const arm_tops[] = {"none", "cap", "spike", NULL};
static void make(const RArm *a, ArmMake *o);
const ArmTable arm_axe = {
    .weapon = "axe",
    .nums = {{"long", 0.2, 2.2}, {"edge", 0.04, 0.5}, {"reach", 0.04, 0.4}, {"thick", 0.016, 0.06}, {"ground", 0.002, 0.04}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}, {"poll", POLLS}, {"top", arm_tops}},
    .sorts = (const ArmSort[]){
        {"hatchet", {"hand"}, {0.40, 0.092, 0.105, 0.030, 0.011}, {"wood", "none", "hammer", "none"}},
        {"bearded", {"viking", "skeggox"}, {0.72, 0.185, 0.135, 0.032, 0.013}, {"wood", "leather", "flat", "none"}},
        {"francisca", {"throwing"}, {0.44, 0.120, 0.140, 0.029, 0.011}, {"wood", "none", "none", "none"}},
        {"broad", {"dane", "danish"}, {1.25, 0.270, 0.190, 0.033, 0.014}, {"wood", "leather", "none", "none"}},
        {"double", {"labrys", "battle"}, {0.92, 0.250, 0.150, 0.034, 0.014}, {"wood", "leather", "none", "spike"}},
        {"felling", {"woodcutter", "lumber"}, {0.84, 0.115, 0.145, 0.034, 0.016}, {"wood", "none", "hammer", "none"}},
        {0}},
    .make = make,
};
enum { HATCHET, BEARDED, FRANCISCA, BROAD, DOUBLE, FELLING };

/// The outline of a blade for an eye that is half `e` high: low, top (each at its share from the back of the eye to the edge) and the edge.
typedef struct { ArmWay low, top, edge; } Cut;
static Cut cut(Mem *m, int kind, float back, float x0, float r, float h, float e) {
    // Its cheeks begin at the side of the eye.
    float eye = 0.36f, q = r - x0;
    #define S(t, x, y) ((ArmStop){t, v2(x, y)})
    #define E(x, y) v2(r * (x), h * (y))
    switch (kind) {
    case HATCHET: return (Cut){
        STOPS(S(0.f, -back, -e), S(eye * 0.5f, 0.f, -e * 1.12f), S(eye, x0, -e * 0.92f), S(0.62f, x0 + q * 0.42f, -h * 0.30f), S(1.f, r * 0.955f, -h * 0.60f)),
        STOPS(S(0.f, -back, e), S(eye * 0.5f, 0.f, e * 1.04f), S(eye, x0, e), S(0.62f, x0 + q * 0.42f, e * 1.02f), S(1.f, r * 0.965f, h * 0.40f)),
        WAY(E(0.955f, -0.60f), E(0.995f, -0.36f), E(1.008f, -0.10f), E(0.998f, 0.17f), E(0.965f, 0.40f))};
    case BEARDED: return (Cut){
        STOPS(S(0.f, -back, -e), S(eye * 0.5f, 0.f, -e * 1.42f), S(eye, x0, -e * 0.92f), S(0.56f, x0 + q * 0.30f, -e * 0.60f), S(0.74f, x0 + q * 0.47f, -h * 0.26f), S(0.88f, x0 + q * 0.60f, -h * 0.53f), S(1.f, r * 0.80f, -h * 0.70f)),
        STOPS(S(0.f, -back, e), S(eye * 0.5f, 0.f, e * 1.30f), S(eye, x0, e * 0.92f), S(0.62f, x0 + q * 0.38f, e * 0.80f), S(0.84f, x0 + q * 0.72f, e * 1.02f), S(1.f, r * 0.985f, h * 0.30f)),
        WAY(E(0.80f, -0.70f), E(0.905f, -0.46f), E(0.975f, -0.20f), E(1.0f, 0.06f), E(0.985f, 0.30f))};
    case FRANCISCA: return (Cut){
        STOPS(S(0.f, -back, -e), S(eye * 0.5f, 0.f, -e * 1.1f), S(eye, x0, -e * 0.80f), S(0.62f, x0 + q * 0.40f, e * 0.05f), S(0.84f, x0 + q * 0.72f, -h * 0.02f), S(1.f, r * 0.90f, -h * 0.20f)),
        STOPS(S(0.f, -back, e), S(eye * 0.5f, 0.f, e * 1.05f), S(eye, x0, e * 1.10f), S(0.62f, x0 + q * 0.42f, e * 1.9f), S(0.84f, x0 + q * 0.76f, h * 0.56f), S(1.f, r * 0.99f, h * 0.80f)),
        WAY(E(0.90f, -0.20f), E(0.975f, 0.06f), E(1.0f, 0.32f), E(1.005f, 0.57f), E(0.99f, 0.80f))};
    case BROAD: return (Cut){
        STOPS(S(0.f, -back, -e), S(eye * 0.5f, 0.f, -e * 1.45f), S(eye, x0, -e * 0.90f), S(0.58f, x0 + q * 0.34f, -e * 0.95f), S(0.80f, x0 + q * 0.62f, -h * 0.25f), S(1.f, r * 0.76f, -h * 0.52f)),
        STOPS(S(0.f, -back, e), S(eye * 0.5f, 0.f, e * 1.30f), S(eye, x0, e * 0.90f), S(0.58f, x0 + q * 0.34f, e * 0.92f), S(0.80f, x0 + q * 0.64f, h * 0.20f), S(1.f, r * 0.86f, h * 0.48f)),
        WAY(E(0.76f, -0.52f), E(0.90f, -0.33f), E(0.985f, -0.08f), E(0.985f, 0.18f), E(0.93f, 0.36f), E(0.86f, 0.48f))};
    case DOUBLE: return (Cut){
        STOPS(S(0.f, 0.f, -e * 1.25f), S(0.16f, x0 * 0.6f, -e * 1.12f), S(0.26f, x0, -e * 0.86f), S(0.52f, x0 + q * 0.30f, -e * 0.86f), S(0.78f, x0 + q * 0.56f, -h * 0.26f), S(1.f, r * 0.74f, -h * 0.50f)),
        STOPS(S(0.f, 0.f, e * 1.25f), S(0.16f, x0 * 0.6f, e * 1.12f), S(0.26f, x0, e * 0.86f), S(0.52f, x0 + q * 0.30f, e * 0.86f), S(0.78f, x0 + q * 0.56f, h * 0.26f), S(1.f, r * 0.74f, h * 0.50f)),
        arm_way(m, LINE2(11, i, ({ float s = (float)i / 5.f - 1.f; v2(r * (1.f - 0.26f * s * s), h * 0.50f * s); })))};
    default: return (Cut){
        STOPS(S(0.f, -back, -e), S(eye * 0.5f, 0.f, -e * 1.16f), S(eye, x0, -e * 0.98f), S(0.62f, x0 + q * 0.42f, -e * 1.12f), S(1.f, r * 0.975f, -h * 0.54f)),
        STOPS(S(0.f, -back, e), S(eye * 0.5f, 0.f, e * 1.02f), S(eye, x0, e), S(0.62f, x0 + q * 0.42f, e * 1.04f), S(1.f, r * 0.975f, h * 0.46f)),
        WAY(E(0.975f, -0.54f), E(1.0f, -0.28f), E(1.008f, -0.04f), E(1.0f, 0.22f), E(0.975f, 0.46f))};
    }
    #undef E
    #undef S
}

/// A four-sided spike along a line: broad at its root, `r` half its breadth.
void arm_spike(ArmBody *b, V3s line, V3 side, V2 r, float belly) {
    Mem *m = b->m;
    SWEEP(b, line, side, k, BY_ANGLE, true, ({ float w = mostf(k < 0.12f ? mix(0.86f, 1.f, k / 0.12f) : mostf(1.f - powf((k - 0.12f) / 0.88f, 1.0f + belly), 0.f), 0.004f); V2S(v2(X(r) * w, 0.f), v2(0.f, Y(r) * w), v2(-X(r) * w, 0.f), v2(0.f, -Y(r) * w)); }));
}

typedef struct { float low, length, rx, ry, wall, x0, back, reach, thin, c0, at; bool swing, wedge; Cut c; ArmWay held; } Axe;
static V2 mid_of(const void *of, float z) {
    const Axe *w = of;
    if (!w->swing) return v2(0.f, 0.f);
    // A woodman's haft: a long bow forward, then back to a fawn's foot.
    float k = withinf((z - w->low) / w->length, 0.f, 1.f);
    return v2(w->length * (0.020f * sinf(FPI * k) - 0.030f * (1.f - ease(k / 0.24f))) * ease((1.f - k) / 0.2f + 0.0f), 0.f);
}
static float swell(const void *of, float z) {
    const Axe *w = of; float k = (z - w->low) / w->length;
    return w->swing ? 1.f + 0.26f * (1.f - ease(k / 0.10f)) - 0.10f * sinf(FPI * withinf((k - 0.08f) / 0.8f, 0.f, 1.f)) + 0.10f * ease((k - 0.75f) / 0.2f) : 1.f + 0.10f * (1.f - ease(k / 0.06f)) - 0.06f * sinf(FPI * withinf(k, 0.f, 1.f));
}
static V2 at_uv(const void *of, float u, float v) { const Axe *w = of; return arm_between(&w->held, &w->c.edge, &w->c.low, &w->c.top, u, v); }
static float eye_at(const Axe *w, float x) { float k = x / (w->x0 + 0.0015f); return (w->ry + w->wall) * powf(mostf(1.f - k * k, 0.f), 0.42f); }
static float cheek_at(const Axe *w, float x) {
    float q = withinf((x - w->rx * 0.6f) / (w->reach - w->rx * 0.6f), 0.f, 1.f), neck = w->wedge ? w->ry + w->wall * 0.25f : w->ry * 0.62f + 0.0022f;
    return mix(neck, w->thin, w->wedge ? 1.f - powf(1.f - q, 1.9f) : 1.f - powf(1.f - q, 3.2f));
}
static float both(float eye, float body) { return powf(powi(eye, 6) + powi(body, 6), 1.f / 6.f); }
static float half(const void *of, float u, float v) {
    const Axe *w = of; float x = X(at_uv(w, u, v)), hind = 0.f;
    // A poll nearly as broad as the eye, with a waist before its face.
    if (x < 0.f && w->back > w->x0 + 0.004f) { float s = withinf(-x / w->back, 0.f, 1.f); hind = (w->ry + w->wall) * (0.74f + 0.20f * ease((s - 0.70f) / 0.2f)); }
    return mostf(both(eye_at(w, x), x < 0.f ? hind : cheek_at(w, x)), 0.0012f);
}
static V3 there(const void *of, V3 p) { const Axe *w = of; return v3(X(p) + w->c0, Y(p), Z(p) + w->at); }
static V3 behind(const void *of, V3 p) { const Axe *w = of; return v3(w->c0 - X(p), Y(p), Z(p) + w->at); }

static void make(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), thick = arm_n(a, "thick"), edge = arm_n(a, "edge"), reach = arm_n(a, "reach"), d = arm_d(a);
    int kind = WHICH(a->kind, "hatchet", "bearded", "francisca", "broad", "double"), fine = arm_fine(a); bool two = length > 0.8f, swing = IS(a->kind, "felling") || kind == HATCHET;
    // The hand is a little over the foot; with two hands the upper one is at the origin.
    float low = two ? -length * 0.26f : -length * 0.17f, high = low + length, e = withinf(edge * 0.5f, 0.022f, 0.034f + thick * 0.1f);
    Axe w = {.low = low, .length = length, .reach = reach, .swing = swing, .wedge = swing}; Text top = arm_w(a, "top"), poll = arm_w(a, "poll"); Haft h = arm_haft(a, low, high, thick);
    // Its head sits a finger under the end of the haft.
    float at = w.at = high - e * (kind == BEARDED || kind == BROAD ? 1.30f : kind == DOUBLE ? 1.25f : 1.05f) - 0.0045f;
    h.mid = (ArmLine){mid_of, &w}; h.swell = swell; h.swell_of = &w;
    h.head = fine == 0 ? at - e * 1.5f : fine == 1 ? at - e * 1.05f - length * 0.15f : at - e * 1.05f - length * 0.20f + 0.001f;
    if (!IS(h.wrap, "none")) h.hold = two ? V2S(v2(low + 0.05f, low + 0.05f + length * 0.13f), v2(-0.06f, length * 0.16f)) : V2S(v2(-0.055f, leastf(0.085f, at - e * 2.4f)));
    haft_draw(&h, a, o);
    haft_foot(&h, a, o, 0.f);

    // ---- its head
    float rx = w.rx = h.rx * swell(&w, at), ry = w.ry = h.ry * swell(&w, at), wall = w.wall = swing ? 0.0070f : 0.0052f, x0 = w.x0 = rx + wall;
    w.back = IS(poll, "hammer") ? x0 + thick * 0.85f : x0 + 0.001f;
    w.c = cut(m, kind, w.back, x0, reach, edge, e);
    w.held = arm_way(m, V2S(arm_on(&w.c.low, 0.f), arm_on(&w.c.top, 0.f)));       // the back of the eye is a straight line up
    w.thin = kind == BROAD ? 0.0019f : swing ? 0.0052f : 0.0028f;
    #define TIMES(n) most_of(spot(roundf((n) * d)), 3)
    float start = kind == DOUBLE ? 0.26f : 0.36f; Floats us = arm_steps(m, 0.f, start, TIMES(12.f));
    APPEND(us, AFTER_FIRST(arm_steps(m, start, 1.f, TIMES(26.f))));
    ArmPlate plate = {.at = at_uv, .half = half, .of = &w, .us = us, .vs = arm_steps(m, 0.f, 1.f, TIMES(20.f)), .sides = {kind == DOUBLE ? NO_SIDE : EASED(0.0016f), SHARP(arm_n(a, "ground")), EASED(0.0011f), EASED(0.0011f)},
        .has_room = fine == 2, .room = swing ? v2(0.52f, 0.93f) : v2(0.60f, 0.95f)};
    #undef TIMES
    float c0 = w.c0 = X(mid_of(&w, at)); ArmBody *b = arm_of(o, "Blade");
    b->held = 0.f;
    arm_plate(&plate, b, (ArmTo){there, &w});
    if (kind == DOUBLE) arm_plate(&plate, b, (ArmTo){behind, &w});
    // ---- its back
    if (IS(poll, "hammer")) {
        // A struck face, rounded over.
        static const float ROW[6][2] = {{0.004f, 0.90f}, {0.0005f, 1.0f}, {-0.0045f, 1.03f}, {-0.0075f, 0.97f}, {-0.0090f, 0.82f}, {-0.0094f, 0.50f}};
        float y = (ry + wall) * 0.92f, z = e * 0.96f, whole = ROW[0][0] - ROW[5][0];
        SWEEP(b, LINE(6, i, v3(c0 - w.back + ROW[i][0], 0.f, at)), AXIS_Y, k, SOFT(20), true, ({
            float x = ROW[0][0] - k * whole; int is = 0;
            for (int i = 1; i < 6; i++) if (rank(fabsf(ROW[i][0] - x)) < rank(fabsf(ROW[is][0] - x))) is = i;
            arm_oval(m, y * ROW[is][1], z * ROW[is][1], 0.42f, arm_many(a, 40, 12)); }));
    }
    if (IS(poll, "spike")) arm_spike(b, LINE(11, i, ({ float x = (float)i / 10.f; v3(c0 - x0 * 0.7f - reach * 0.62f * x, 0.f, at - edge * 0.16f * x * x); })), AXIS_Y, v2(0.0085f, e * 0.72f), 0.2f);
    // A nib on the back of the eye.
    if (IS(poll, "none") && kind != DOUBLE) arm_turned(b, v3(c0 - x0 + 0.001f, 0.f, at), v3(-1.f, 0.f, 0.f), AXIS_Z, THE(V2s, v2(e * 1.02f, -0.006f), v2(e * 0.98f, -0.0015f), v2(e * 0.86f, 0.0030f), v2(e * 0.62f, 0.0070f), v2(e * 0.30f, 0.0098f), v2(0.f, 0.0106f)), arm_many(a, 32, 10), (ry + wall) * 0.80f / e, SOFT(20));
    // ---- over it
    Stem s = haft_stem(&h); size_t n = arm_many(a, 24, 10);
    if (fine > 0) haft_langets(o, &s, a, at - e * 1.05f, at - e * 1.05f - length * (fine == 2 ? 0.20f : 0.15f), rx * 0.58f);
    if (IS(top, "spike")) {
        float z = high - 0.002f;
        arm_turned(b, v3(c0, 0.f, z), AXIS_Z, AXIS_X, THE(V2s, v2(rx * 1.16f, -0.004f), v2(rx * 1.20f, 0.f), v2(rx * 1.05f, 0.004f), v2(rx * 0.72f, 0.009f), v2(rx * 0.66f, 0.014f)), n, h.ry / h.rx, BY_ANGLE);
        arm_spike(b, arm_line(m, v3(c0, 0.f, z + 0.010f), v3(c0, 0.f, z + 0.010f + edge * 0.44f), 10), AXIS_X, v2(rx * 0.62f, ry * 0.66f), 0.25f);
    } else if (IS(top, "cap")) arm_turned(arm_of(o, fine == 0 ? "Iron" : "Brass"), v3(c0, 0.f, high - 0.001f), AXIS_Z, AXIS_X, THE(V2s, v2(rx * 1.10f, -0.004f), v2(rx * 1.16f, 0.001f), v2(rx * 1.02f, 0.006f), v2(rx * 0.55f, 0.012f), v2(0.f, 0.014f)), n, h.ry / h.rx, BY_ANGLE);
    else if (IS(h.stuff, "wood")) { float z = high - 0.0006f; SWEEP(arm_of(o, "Iron"), V3S(v3(c0, 0.f, z - 0.004f), v3(c0, 0.f, z + 0.0012f)), AXIS_X, k, BY_ANGLE, true, arm_boxed(m, rx * 0.62f, 0.0014f, 0.0003f)); }  // a wedge driven into the end of the wood
    if (fine == 2) {
        // A stone in the eye's own side, set in brass, on the highest of what is under it.
        SIDES(side) {
            float r = leastf(e * 0.34f, 0.0092f), up = 0.f;
            for (int i = 0; i <= 8; i++) { float x = r * 1.3f * ((float)i / 4.f - 1.f); up = mostf(up, both(eye_at(&w, x), x < 0.f ? 0.f : cheek_at(&w, x))); }
            haft_set(o, a, v3(c0, side * up, at), v3(0.f, side, 0.f), r, 0.012f);
        }
        haft_band(arm_of(o, "Brass"), &s, at - e * 1.05f - length * 0.20f - 0.018f, a, 2);
    }
    arm_hands(o, two, low + 0.05f + length * 0.065f);
    arm_point(o, "edge", ROOT, v3(c0 + reach, 0.f, at), NO_AXIS);
}
