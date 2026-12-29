// src/forge/arms/bow.rs in C, its second half: crossbows that lock and loose.
#include "forge/arm.h"

static const char *const BOLTS[] = {"none", "bolt", NULL}, *const PRODS[] = {"steel", "wood", NULL};
static void make(const RArm *a, ArmMake *o);
const ArmTable arm_crossbow = {
    .weapon = "crossbow",
    .nums = {{"long", 0.25, 1.4}, {"span", 0.2, 1.2}, {"cocked", 0., 1.}},
    .words = {{"bolt", BOLTS}, {"prod", PRODS}},
    .sorts = (const ArmSort[]){
        {"hunting", {"light"}, {0.78, 0.62, 1.}, {"bolt", "wood"}},
        {"heavy", {"arbalest", "siege", "windlass"}, {0.96, 0.74, 1.}, {"bolt", "steel"}},
        {"hand", {"pistol", "small"}, {0.34, 0.34, 1.}, {"bolt", "steel"}},
        {0}},
    .make = make,
};
/// The trigger hand is the origin; the tiller runs from the butt at -x to the prod at +x, its top at z = t. `k`: how large all of it is.
/// `tip`, `nx`: where the string's end and its middle are; `c`: how far it is spanned.
typedef struct { const RArm *a; ArmMake *o; bool hand, hunting, heavy, steel; int fine; float length, span, cocked, k, front, back, t, nut, nr, nz, px, pz, rope, c, nx; V3 tip; const char *trim; size_t n; } Cross;

/// Its under side: deep at the lock, slim before it, a stock behind.
static float low(const Cross *w, float x) {
    float q = (x - w->back) / w->length, k = w->k, stock = w->hand ? 0.f : 0.030f * k * (1.f - ease(q / 0.26f)), lock = 0.012f * k * mostf(1.f - sq((x - 0.045f) / 0.10f), 0.f) * (w->hand ? 0.6f : 1.f);
    // Slim where the hand goes round it, behind the lock.
    float wrist = w->hand ? 0.f : 0.013f * k * mostf(1.f - sq((x + 0.035f) / 0.075f), 0.f);
    return 0.036f * k + stock + lock - wrist - 0.008f * k * ease((x - 0.14f) / 0.1f);
}
static float high(const Cross *w, float x) { float q = (x - w->back) / w->length; return w->hand ? w->t : w->t - 0.022f * w->k * (1.f - ease((q - 0.05f) / 0.28f)); }
static float half(const Cross *w, float x) { float q = (x - w->back) / w->length; return 0.0185f * w->k * (1.f - 0.10f * sinf(FPI * q)); }
static float middle(const Cross *w, float x) { return (high(w, x) + high(w, x) - low(w, x)) / 2.f; }
static V3 bend(const Cross *w, float c, float u) {
    float s = w->span * u, b = 0.10f + 0.62f * c;
    return v3(w->px + 0.014f * w->k - w->span * b * powf(fabsf(u), 1.9f) * 0.50f, s * (1.f - 0.10f * c * u * u), w->pz);
}
/// Where the string's end is, and its middle: it is as long when it is spanned as when it is not.
static float drawn(const Cross *w, float c, V3 *tip) { *tip = bend(w, c, 0.965f); return X(*tip) - sqrtf(mostf(w->rope * w->rope - Y(*tip) * Y(*tip), 0.f)); }
static V2 prod_half(const Cross *w, float u) { float q = fabsf(u), k = w->k; return w->steel ? v2(0.0052f * k * (1.f - 0.35f * q), 0.0165f * k * (1.f - 0.42f * q)) : v2(0.0125f * k * (1.f - 0.48f * q), 0.0175f * k * (1.f - 0.42f * q)); }

static void tiller(const Cross *w) {
    ArmMake *o = w->o; Mem *m = o->m; float k = w->k, t = w->t; Floats xs = arm_steps(m, w->back, w->front, arm_many(w->a, 34, 10)), far = {0}; V3s pts = EACH_OF(V3s, x, xs, v3(x, 0.f, middle(w, x))); ArmBody *b = arm_of(o, "Wood"); float sum = 0.f;
    b->held = 0.4f;
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < pts.n; i++) { sum += len(sub(pts.p[i], pts.p[i - 1])); PUSH(m, far, sum); }
    SWEEP(b, pts, AXIS_Y, q, BY_ANGLE, true, ({
        size_t i = 0;
        while (i < far.n && far.p[i] < q * sum) i++;
        i = few(i, 1, far.n - 1);
        float x = xs.p[i - 1] + (xs.p[i] - xs.p[i - 1]) * withinf((q * sum - far.p[i - 1]) / mostf(far.p[i] - far.p[i - 1], 1e-9f), 0.f, 1.f), h = half(w, x), v = low(w, x) / 2.f, c = 0.006f * k, r = c * 1.9f;
        V2S(v2(h, -v + r), v2(h, v - c), v2(h - c, v), v2(-h + c, v), v2(-h, v - c), v2(-h, -v + r), v2(-h + r * 0.3f, -v + r * 0.3f), v2(-h + r, -v), v2(h - r, -v), v2(h - r * 0.3f, -v + r * 0.3f)); }));
    // The groove a bolt lies in, inlaid along the top.
    SIDES(s) SWEEP(arm_of(o, w->fine == 0 ? "Horn" : "Brass"), arm_line(m, v3(w->nut + 0.022f * k, s * 0.0078f * k, t - 0.0005f), v3(w->front - 0.004f, s * 0.0078f * k, t - 0.0005f), 6), AXIS_Y, q, BY_ANGLE, true, arm_boxed(m, 0.0030f * k, 0.0022f, 0.0009f));
}

/// The prod: a bent bar across the front, bound on, and half the string on each side of it.
static void prod(const Cross *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float k = w->k, c = w->c, px = w->px, pz = w->pz, thin = 0.0021f * k; bool steel = w->steel; size_t round = arm_many(a, 8, 5);
    SIDES(s) {
        const char *name = s < 0.f ? "limb_r" : "limb_l", *string = s < 0.f ? "string_r" : "string_l";
        V3s l = EACH_OF(V3s, u, arm_steps(m, 0.001f, 1.f, arm_many(a, 22, 8)), bend(w, c, s * u));
        SWEEP(arm_of_joint(o, name, steel ? "Steel" : "Block"), l, AXIS_X, u, steel ? BY_ANGLE : SOFT(0), true, ({ V2 z = prod_half(w, u); steel ? arm_boxed(m, X(z), Y(z), X(z) * 0.5f) : arm_oval(m, X(z), Y(z), 0.8f, arm_many(a, 14, 8)); }));
        // Nocks that hold the string.
        V3 e = bend(w, c, s * 0.965f), end = v3(w->nx, s * 0.0002f, w->t + 0.0044f * k), way = unit(sub(end, e)); V2 q = prod_half(w, 0.965f); float length = len(sub(end, e));
        SIDES(d) {
            V3 p = bend(w, c, s * (0.965f + 0.016f * d)), u = unit(sub(bend(w, c, s * (0.965f + 0.016f * d + 0.004f)), p));
            SWEEP(arm_of_joint(o, name, steel ? "Steel" : "Horn"), V3S(sub(p, mul(u, 0.0028f)), add(p, mul(u, 0.0028f))), AXIS_X, z, BY_ANGLE, true, arm_boxed(m, X(q) + 0.0024f, Y(q) + 0.0020f, 0.0016f));
        }
        arm_joint(o, name, ROOT, v3(px, s * 0.018f * k, pz));
        ArmBody *b = arm_of_joint(o, string, "String");
        ROD(b, arm_line(m, e, end, 8), round, z, thin);
        SWEEP(b, LINE(15, i, ({ float g = (float)i / 14.f * FTAU; add(e, v3((X(q) + thin * 0.8f) * cosf(g), 0.f, (Y(q) + thin * 0.8f) * sinf(g))); })), AXIS_Y, z, SOFT(0), false, arm_oval(m, thin, thin, 1.f, 6));
        ROD(arm_of_joint(o, string, "Thread"), V3S(add(e, mul(way, 0.010f * k)), add(e, mul(way, 0.045f * k))), round, z, thin * 1.35f);
        ROD(arm_of_joint(o, string, "Thread"), V3S(add(e, mul(way, length - 0.060f * k)), end), round, z, thin * 1.3f);
        arm_joint(o, string, name, e);
    }
    // Cords that bind it: from a hole in the wood behind it, over and under it on both sides, drawn tight.
    V2 q = prod_half(w, 0.f); ArmBody *bind = arm_of(o, w->fine == 2 ? "Wire" : "Thread"); float mx = px + 0.014f * k, h = half(w, px), r = 0.0019f * k, hx = X(q) + r * 0.7f, hz = Y(q) + r * 0.7f;
    SIDES(s) {
        arm_turned(bind, v3(mx - 0.040f * k, s * (h - 0.001f), pz), v3(0.f, s, 0.f), AXIS_Z, THE(V2s, v2(0.0062f * k, 0.f), v2(0.0062f * k, 0.0022f), v2(0.0034f * k, 0.0030f), v2(0.0030f * k, 0.0012f)), 14, 1.f, SOFT(0));
        for (int i = 0; i < 5; i++) {
            // Each turn a little further out and a little over the last.
            float y1 = s * (h + 0.0024f * k + 0.0038f * k * (float)i), y0 = s * (h + r) + 0.6f * (y1 - s * (h + r)); V3 hole = v3(mx - 0.040f * k, s * (h - 0.002f), pz);
            ROD(bind, V3S(hole, v3(mx - hx - 0.010f * k, y0, pz + hz * 0.90f), v3(mx - hx * 0.6f, y1, pz + hz), v3(mx + hx * 0.6f, y1, pz + hz), v3(mx + hx, y1, pz + hz * 0.6f), v3(mx + hx, y1, pz - hz * 0.6f), v3(mx + hx * 0.6f, y1, pz - hz), v3(mx - hx * 0.6f, y1, pz - hz), v3(mx - hx - 0.010f * k, y0, pz - hz * 0.90f), hole), round, z, r);
        }
    }
    if (w->hand) return;
    // ---- a stirrup for the foot
    r = 0.052f * k;
    V3s l = EACH_OF(V3s, u, arm_steps(m, 0.f, 1.f, arm_many(a, 30, 12)), ({ float g = (u - 0.5f) * FPI * 1.62f, sx = 0.010f + r * 0.92f + r * 0.92f * cosf(g); v3(w->front + sx - 0.012f, r * 0.92f * sinf(g), pz - 0.004f); })); ArmBody *b = arm_of(o, "Iron");
    SWEEP(b, l, AXIS_Z, u, SOFT(0), true, arm_oval(m, 0.0058f * k * (1.f + 0.5f * sq(1.f - fabsf(2.f * u - 1.f))), 0.0038f * k, 0.9f, arm_many(a, 12, 6)));
    SIDES(s) SWEEP(b, V3S(s < 0.f ? l.p[0] : LAST(l), v3(w->front - 0.004f, s * 0.012f * k, pz - 0.004f)), AXIS_Z, u, SOFT(0), true, arm_oval(m, 0.0054f * k, 0.0040f * k, 1.f, 8));
}

typedef struct { float nut, k, z, s, h; } Side;
static V2 side_at(const void *of, float u, float v) { const Side *w = of; return v2(mix(w->nut - 0.034f * w->k, w->nut + 0.040f * w->k, u), w->z + (v - 0.5f) * 2.f * (0.0115f * w->k * (1.f - 0.45f * powf(fabsf(2.f * u - 1.f), 3.f)))); }
static float side_half(const void *of, float u, float v) { (void)of; (void)u; (void)v; return 0.0014f; }
static V3 side_to(const void *of, V3 p) { const Side *w = of; return v3(X(p), Y(p) + w->s * (w->h + 0.0004f), Z(p)); }

/// The lock: a round nut that turns in a slot, two claws that hold the string and let the bolt's tail between them; and what looses it.
static void locked(const Cross *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float k = w->k, t = w->t, nr = w->nr, nut = w->nut, nz = w->nz, turn = rad(w->cocked > 0.5f ? 0.f : -78.f), ns = sinf(turn), nc = cosf(turn), broad = 0.0105f * k; int fine = w->fine; ArmBody *b = arm_body(m);
    // Its body, flat on top where the string lies; the claws stand up before that.
    V2s drum = LINE2(21, i, ({ float g = rad(155.f + (385.f - 155.f) * (float)i / 20.f); v2(nr * cosf(g), -nr * sinf(g)); }));
    V2s claw = V2S(v2(nr * 0.16f, -0.f), v2(nr * 0.10f, -(nr * 0.62f)), v2(nr * 0.02f, -(nr * 1.02f)), v2(nr * 0.30f, -(nr * 1.12f)), v2(nr * 0.66f, -(nr * 0.94f)), v2(nr * 0.92f, -(nr * 0.50f)), v2(nr * 0.99f, -0.f));
    SWEEP(b, V3S(v3(0.f, -broad, 0.f), v3(0.f, broad, 0.f)), AXIS_X, q, BY_ANGLE, true, drum);
    SIDES(s) SWEEP(b, V3S(v3(0.f, s * broad * 0.42f, 0.f), v3(0.f, s * broad, 0.f)), AXIS_X, q, BY_ANGLE, true, claw);
    PUT_IN(arm_of_joint(o, "nut", fine == 0 ? "Horn" : "Steel"), b, false, p, v3(nut + X(p) * nc + Z(p) * ns, Y(p), nz - X(p) * ns + Z(p) * nc));
    arm_joint(o, "nut", ROOT, v3(nut, 0.f, nz));
    // The slot it stands in, shod.
    SIDES(s) SWEEP(arm_of(o, w->trim), arm_line(m, v3(nut - nr * 1.5f, s * (broad + 0.0022f * k), t + 0.0002f), v3(nut + nr * 1.5f, s * (broad + 0.0022f * k), t + 0.0002f), 2), AXIS_Y, q, BY_ANGLE, true, arm_boxed(m, 0.0016f * k, 0.0014f * k, 0.0005f));
    SIDES(s) {
        // A plate each side for its pin.
        Side plate = {nut, k, nz - 0.004f * k, s, half(w, nut)};
        arm_plate(&(ArmPlate){.at = side_at, .half = side_half, .of = &plate, .us = arm_steps(m, 0.f, 1.f, 12), .vs = arm_steps(m, 0.f, 1.f, 2), .sides = {EASED(0.0006f), EASED(0.0006f), EASED(0.0006f), EASED(0.0006f)}, .has_room = fine == 2, .room = v2(0.04f, 0.96f)}, arm_of(o, fine == 0 ? "Iron" : "Steel"), (ArmTo){side_to, &plate});
        FOR(V2, d, v2(0.f, 0.0046f), v2(-0.024f, 0.0026f), v2(0.029f, 0.0026f)) arm_dome(arm_of(o, w->trim), v3(nut + X(d) * k, s * (plate.h + 0.0016f), nz - 0.004f * k), v3(0.f, s, 0.f), Y(d) * k, Y(d) * 0.55f * k, arm_many(a, 12, 6));
    }
    float tx = 0.030f * k, tz = t - low(w, 0.03f) + 0.004f, pull = 0.150f, q = 0.052f * (w->hand ? 0.8f : 1.f); bool small = w->hand || w->hunting;
    V3s l = loft_curve(m, small ? V3S(v3(tx, 0.f, tz + 0.012f), v3(tx - 0.002f, 0.f, tz - 0.008f), v3(tx + 0.004f, 0.f, tz - 0.022f), v3(tx + 0.012f, 0.f, tz - 0.036f))
        : V3S(v3(tx + 0.01f, 0.f, tz + 0.010f), v3(tx + 0.002f, 0.f, tz - 0.010f), v3(tx - pull * 0.35f, 0.f, tz - 0.030f), v3(tx - pull * 0.75f, 0.f, tz - 0.034f), v3(tx - pull, 0.f, tz - 0.044f)), 5);
    SWEEP(arm_of_joint(o, "trigger", "Iron"), l, AXIS_Y, u, SOFT(0), true, arm_oval(m, 0.0044f * k * (1.f + 0.5f * u), 0.0036f * k * (1.f - 0.3f * u), 0.8f, arm_many(a, 10, 6)));
    arm_joint(o, "trigger", ROOT, v3(tx, 0.f, tz + 0.006f));
    // A guard round it.
    if (small) SWEEP(arm_of(o, w->trim), EACH_OF(V3s, u, arm_steps(m, 0.f, 1.f, 18), ({ float g = FPI * u; v3(tx + 0.006f + q * 0.72f * cosf(g), 0.f, tz + 0.004f - q * 0.86f * powf(mostf(sinf(g), 0.f), 0.7f)); })), AXIS_Y, u, BY_ANGLE, true, arm_boxed(m, 0.0058f * k * (1.f + 0.35f * sinf(FPI * u)), 0.0015f, 0.0007f));
}

static void stocked(const Cross *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float k = w->k, back = w->back, front = w->front; int fine = w->fine;
    if (w->hand) {
        // A grip like a pistol's, under and behind the lock; it flares into the wood over it.
        V3s l = loft_curve(m, V3S(v3(-0.014f, 0.f, 0.004f), v3(-0.022f, 0.f, -0.026f), v3(-0.036f, 0.f, -0.058f), v3(-0.052f, 0.f, -0.088f)), 6); ArmBody *g = arm_of(o, "Block");
        g->held = 0.5f;
        SWEEP(g, l, AXIS_Y, u, SOFT(0), true, arm_oval(m, 0.0130f * (1.f + 0.10f * sinf(FPI * u)), 0.0175f * (1.f + 0.16f * powi(u, 3)) + 0.0085f * (1.f - ease(u / 0.30f)), 0.85f, arm_many(a, 24, 10)));
        arm_turned(arm_of(o, w->trim), LAST(l), v3(-0.5f, 0.f, -0.86f), AXIS_Y, THE(V2s, v2(0.0150f, -0.003f), v2(0.0162f, 0.f), v2(0.0158f, 0.004f), v2(0.0110f, 0.0068f), v2(0.f, 0.0075f)), w->n, 1.28f, BY_ANGLE);
    } else {
        // Its butt, shod.
        float h = half(w, back), z = middle(w, back), v = low(w, back) / 2.f;
        SWEEP(arm_of(o, w->trim), V3S(v3(back - 0.004f, 0.f, z), v3(back - 0.003f, 0.f, z), v3(back + 0.010f, 0.f, z), v3(back + 0.011f, 0.f, z)), AXIS_Y, u, BY_ANGLE, true, ({ float e = u < 0.05f || u > 0.95f ? 0.0002f : 0.0018f; arm_boxed(m, h + e, v + e, 0.0065f * k); }));
    }
    Floats belts = w->hand ? KEPT(Floats, front * 0.62f) : KEPT(Floats, 0.115f * k, front * 0.72f, back + w->length * 0.20f);
    if (fine > 0) EACH(float, x, belts) {
        // Round the sides and under, not over the groove.
        float h = half(w, x), v = low(w, x) / 2.f, z = middle(w, x), e = 0.0014f;
        #define P(p, q) v3(x, p, z + (q))
        SWEEP(arm_of(o, "Brass"), V3S(P(-h - e, v * 0.72f), P(-h - e, 0.f), P(-h - e, -v + 0.010f), P(-h + 0.009f, -v - e), P(0.f, -v - e), P(h - 0.009f, -v - e), P(h + e, -v + 0.010f), P(h + e, 0.f), P(h + e, v * 0.72f)), AXIS_X, u, BY_ANGLE, true, arm_boxed(m, 0.0055f * k, 0.0012f, 0.0005f));
        #undef P
        if (fine == 2) SIDES(s) arm_gem(arm_of(o, "Gem"), v3(x, s * (h + e + 0.0006f), z + v * 0.18f), v3(0.f, s, 0.f), v2(0.0044f * k, 0.0044f * k), 0.0030f, true);
    }
}

static V2 drum_half(const void *of, float z) { (void)of; (void)z; return v2(0.0092f, 0.0092f); }
/// A windlass on the butt of a heavy one.
static void windlass(const Cross *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; V3 c = v3(w->back + 0.040f, 0.f, high(w, w->back + 0.04f) + 0.021f), hook = v3(w->nut - 0.052f * w->k, 0.f, w->t + 0.0075f); float x = X(c), z = Z(c), h = half(w, x), out = h + 0.016f; ArmBody *iron = arm_of(o, "Iron");
    SIDES(s) SWEEP(iron, V3S(v3(x, s * (h + 0.0022f), z - 0.055f), v3(x, s * (h + 0.0022f), z + 0.010f)), AXIS_Y, u, BY_ANGLE, true, arm_boxed(m, 0.0022f, 0.0100f, 0.0008f));
    arm_joint(o, "windlass", ROOT, c);
    ArmBody *wood = arm_of_joint(o, "windlass", "Wood");
    arm_turned(wood, v3(0.f + x, -h + 0.001f, z), AXIS_Y, AXIS_X, THE(V2s, v2(0.0125f, 0.f), v2(0.0095f, 0.006f), v2(0.0090f, h), v2(0.0095f, h * 2.f - 0.008f), v2(0.0125f, h * 2.f - 0.002f)), w->n, 1.f, SOFT(0));
    ArmBody *b = arm_of_joint(o, "windlass", "Iron");
    ROD(b, V3S(v3(x, -out, z), v3(x, out, z)), 10, u, 0.0042f);
    SIDES(s) {
        SWEEP(b, V3S(v3(x, s * out, z), v3(x + s * 0.034f, s * (out + 0.001f), z + s * 0.050f), v3(x + s * 0.036f, s * (out + 0.002f), z + s * 0.053f)), AXIS_Y, u, BY_ANGLE, true, arm_boxed(m, 0.0030f, 0.0056f, 0.0012f));
        ROD(b, V3S(v3(x + s * 0.034f, s * out, z + s * 0.050f), v3(x + s * 0.034f, s * (out + 0.050f), z + s * 0.050f)), 8, u, 0.0036f);
    }
    SIDES(s) arm_turned(wood, v3(x + s * 0.034f, s * (out + 0.012f), z + s * 0.050f), v3(0.f, s, 0.f), AXIS_X, THE(V2s, v2(0.0068f, 0.f), v2(0.0088f, 0.004f), v2(0.0094f, 0.019f), v2(0.0084f, 0.034f), v2(0.0060f, 0.038f)), arm_many(a, 18, 8), 1.f, SOFT(0));
    // Its two ropes to a double hook, stowed behind the nut.
    float hx = X(hook), hz = Z(hook);
    SIDES(s) {
        float y = s * 0.0085f;
        ROD(arm_of(o, "String"), loft_curve(m, V3S(v3(x + 0.004f, y, z + 0.0118f), v3((x + hx) / 2.f, y, (z + hz) / 2.f + 0.0045f), v3(hx - 0.004f, y, hz)), 6), 6, u, 0.0021f);
        ROD(iron, V3S(v3(hx - 0.006f, y, hz), v3(hx + 0.012f, y, hz), v3(hx + 0.017f, y, hz + 0.0030f), v3(hx + 0.016f, y, hz + 0.0075f), v3(hx + 0.011f, y, hz + 0.0085f)), 8, u, 0.0024f);
    }
    ROD(iron, V3S(v3(hx - 0.003f, -0.013f, hz), v3(hx - 0.003f, 0.013f, hz)), 10, u, 0.0030f);
    // Its rope, wound on.
    Stem s = {{0}, {drum_half, NULL}, 1.f}; b = arm_body(m);
    stem_wound(&s, b, v2(-0.0115f, 0.0115f), 0.0042f, arm_many(a, 14, 8), V2S(v2(0.f, 0.f), v2(0.12f, 0.0028f), v2(0.5f, 0.0042f), v2(0.88f, 0.0028f), v2(1.f, 0.f)), 0.f, 1.f);
    PUT_IN(arm_of_joint(o, "windlass", "String"), b, false, p, add(c, v3(X(p), Z(p), -Y(p))));
}

static float angle(float px, float py, float qx, float qy) { return deg(atan2f(py - qy, px - qx)); }
/// The limbs spring forward by their own turn, the string to straight across.
static void shoots(const Cross *w) {
    Mem *m = w->o->m; V3 t1; drawn(w, 0.f, &t1);
    float bx = w->px, by = 1.f * 0.018f * w->k, tx = X(w->tip), ty = Y(w->tip), nx = w->nx, all = angle(X(t1), Y(t1), bx, by) - angle(tx, ty, bx, by), qx = tx - bx, qy = ty - by, length = len(sub(v3(nx, 0.f, 0.f), v3(tx, ty, 0.f)));
    // As far as they go before the string is straight.
    float open = UNTIL(0.f, 1.6f, h, ({ float d = rad(all * h); by + qx * sinf(d) + qy * cosf(d) < length; })), last = 0.f; ArmTurns turns = {0}, slides = {0};
    static const struct { double t; float how; } KEYS[] = {{0., 0.f}, {0.05, 0.f}, {0.060, 0.12f}, {0.070, 0.40f}, {0.078, 0.72f}, {0.084, 0.92f}, {0.09, 1.f}, {0.105, 0.90f}, {0.12, 0.97f}, {0.14, 0.92f}, {0.17, 0.96f}, {0.22, 0.95f}, {0.40, 0.95f}};
    #define TURN(list, t, part, x, y, z) PUSH(m, list, ((ArmTurn){t, part, v3(x, y, z)}))
    for (size_t i = 0; i < COUNT(KEYS); i++) {
        // The string stays a string: at each moment it leans so that its halves meet in the middle.
        double t = KEYS[i].t; float d = all * (KEYS[i].how * open), s = sinf(rad(d)), c = cosf(rad(d)), ex = bx + qx * c - qy * s, ey = by + qx * s + qy * c, x = ex - sqrtf(mostf(length * length - ey * ey, 0.f)), e = angle(x, 0.f, ex, ey) - angle(nx, 0.f, tx, ty) - d;
        SIDES(q) { TURN(turns, t, q < 0.f ? "limb_r" : "limb_l", 0.f, 0.f, q * d); TURN(turns, t, q < 0.f ? "string_r" : "string_l", 0.f, 0.f, q * e); }
        // The bolt goes with the string till that is straight, and leaves it there.
        if (t <= 0.09) { last = x - nx; TURN(slides, t, "bolt", last, 0.f, 0.f); }
    }
    TURN(slides, 0.40, "bolt", last + 15.f, 0.f, 0.f);
    TURN(turns, 0., "trigger", 0.f, 0.f, 0.f); TURN(turns, 0.05, "trigger", 0.f, -14.f, 0.f); TURN(turns, 0.20, "trigger", 0.f, -14.f, 0.f); TURN(turns, 0.40, "trigger", 0.f, 0.f, 0.f);
    TURN(turns, 0., "nut", 0.f, 0.f, 0.f); TURN(turns, 0.05, "nut", 0.f, 0.f, 0.f); TURN(turns, 0.08, "nut", 0.f, 78.f, 0.f); TURN(turns, 0.40, "nut", 0.f, 78.f, 0.f);
    if (IS(arm_w(w->a, "bolt"), "none")) slides = (ArmTurns){0};
    PUSH(m, w->o->motions, ((ArmMotion){"Shoot", 0.4, turns, slides, 0.}));
    if (w->heavy) { turns = (ArmTurns){0}; for (int i = 0; i <= 8; i++) TURN(turns, (double)i * 0.25, "windlass", 0.f, 90.f * (float)i, 0.f); PUSH(m, w->o->motions, ((ArmMotion){"Wind", 2., turns, {0}, 0.})); }
    #undef TURN
}

static V3 laid(const void *of, V3 p) { const V3 *at = of; return v3(X(*at) + Z(p), X(p), Z(*at) + Y(p)); }

static void make(const RArm *a, ArmMake *o) {
    float length = arm_n(a, "long"); int kind = WHICH(a->kind, "hunting", "heavy", "hand"), fine = arm_fine(a); bool hand = kind == 2;
    Cross w = {.a = a, .o = o, .hand = hand, .hunting = kind == 0, .heavy = kind == 1, .steel = IS(arm_w(a, "prod"), "steel"), .fine = fine, .length = length, .span = arm_n(a, "span") / 2.f, .cocked = arm_n(a, "cocked"), .k = hand ? 0.72f : kind == 1 ? 1.12f : 1.f, .front = hand ? length - 0.044f : length * 0.58f, .trim = fine == 0 ? "Iron" : "Brass", .n = arm_many(a, 26, 10)};
    float k = w.k, t = w.t = 0.030f * k, front = w.front;
    w.back = front - length;
    // As far behind the bow as its string can be drawn.
    float nut = w.nut = front - 0.016f * k - w.span * (w.steel ? 0.62f : 0.66f), nr = w.nr = 0.0135f * k;
    w.nz = t - nr * 0.40f; w.px = front - 0.030f * k; w.pz = t - 0.013f * k;
    tiller(&w);
    w.rope = Y(bend(&w, 0.f, 0.965f)) * 1.0f;
    // So far that it lies behind the nut.
    float need = nut - nr * 0.05f; V3 tip;
    w.c = UNTIL(0.f, 1.6f, x, drawn(&w, x, &tip) > need) * w.cocked;
    float nx = w.nx = drawn(&w, w.c, &w.tip);
    prod(&w);
    locked(&w);
    stocked(&w);
    if (w.heavy) windlass(&w);
    if (w.cocked >= 1.f) shoots(&w);
    if (!IS(arm_w(a, "bolt"), "none")) {
        float from = w.cocked > 0.5f ? nx + 0.0030f * k : nut + 0.03f; V3 at = v3(from, 0.f, t + 0.0062f * k);
        arm_shaft(a, o, "bolt", BOLT, mostf(front - from + 0.055f * k, 0.12f), 0.0055f * leastf(k, 1.05f), 0.0165f * k, (ArmTo){laid, &at});
        arm_joint(o, "bolt", ROOT, at);
    }
    V3 along = v3(0.f, 90.f, 0.f);
    arm_point(o, "grip_r", ROOT, hand ? v3(-0.040f, 0.f, -0.064f) : v3(-0.030f, 0.f, t - low(&w, -0.03f) * 0.55f), hand ? v3(0.f, 28.f, 0.f) : along);
    if (!hand) { float x = mix(nut, front, 0.46f); arm_point(o, "grip_l", ROOT, v3(x, 0.f, t - low(&w, x) * 0.6f), along); }
    arm_point(o, "nock", "string_r", v3(nx, 0.f, t + 0.0044f * k), along);
    arm_point(o, "muzzle", ROOT, v3(front, 0.f, t + 0.0062f * k), along);
}
