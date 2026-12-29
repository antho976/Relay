// src/forge/arms/staff.rs in C: wizards' staffs. A pole or a grown branch, and what is held at its head.
#include "forge/arm.h"

static void make(const RArm *a, ArmMake *o);
const ArmTable arm_staff = {
    .weapon = "staff",
    .nums = {{"long", 0.8, 2.6}, {"thick", 0.018, 0.07}, {"stone", 0.01, 0.12}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}},
    .sorts = (const ArmSort[]){
        {"gnarled", {"root", "druid"}, {1.75, 0.040, 0.036}, {"wood", "leather"}},
        {"crook", {"shepherd", "spiral"}, {1.80, 0.034, 0.030}, {"wood", "cord"}},
        {"orb", {"globe"}, {1.72, 0.030, 0.046}, {"wood", "leather"}},
        {"crystal", {"shard"}, {1.70, 0.032, 0.030}, {"wood", "leather"}},
        {"crescent", {"moon"}, {1.78, 0.029, 0.030}, {"wood", "wire"}},
        {"quarter", {"walking", "plain"}, {1.80, 0.032, 0.020}, {"wood", "leather"}},
        {0}},
    .make = make,
};
typedef enum { GNARLED, CROOK, ORB, CRYSTAL, CRESCENT, QUARTER } Sort;
/// What the maker of one goes by, and each of its heads.
typedef struct { const RArm *a; ArmMake *o; Sort kind; bool grown; int fine; float low, high, head, stone, r0; Haft h; Stem s; V3 top; size_t n; const char *trim; } Staff;

/// Wandering of a grown thing: -1 to 1, the same for the same place.
static float wander(float x, float k) { return sinf(x * 1.0f + k) * 0.55f + sinf(x * 2.3f + k * 1.7f) * 0.30f + sinf(x * 4.9f + k * 2.9f) * 0.15f; }
static V3 beside(V3 w) { return unit(cross(w, fabsf(Y(w)) < 0.9f ? AXIS_Y : AXIS_X)); }

static V2 mid_of(const void *of, float z) {
    const Staff *w = of; float wild = w->kind == GNARLED ? 0.016f : 0.007f;
    if (!w->grown) return v2(0.f, 0.f);
    float k = ease((z - w->low) / 0.3f) * 0.8f + 0.2f;
    return v2(wild * wander(z * 5.2f, 0.6f) * k, wild * 0.8f * wander(z * 4.6f, 2.9f) * k);
}
static float swell(const Staff *w, float z) {
    float k = withinf((z - w->low) / (w->high - w->low), 0.f, 1.f);
    if (w->kind == GNARLED) return 0.62f + 0.50f * k * k + 0.09f * wander(z * 19.f, 1.f) + 0.26f * ease((k - 0.86f) / 0.10f);
    return w->grown ? 0.86f + 0.16f * k + 0.05f * wander(z * 17.f, 1.f) : 1.04f - 0.10f * sinf(FPI * k) - 0.08f * k;
}
/// Under the roots that open there its own end is drawn in.
static float under(const void *of, float z) { const Staff *w = of; return swell(w, z) * (w->kind == GNARLED ? 1.f - 0.34f * ease((z - w->high + 0.050f) / 0.050f) : 1.f); }

/// A bar that grew: its line, its breadth along it, bark ridges that run round it slowly.
static void root(ArmBody *b, V3s l, Floats r, float half, size_t n, float twist) {
    Mem *m = b->m; Floats far = arm_far(m, l); Faces2 all = {0}; V2s mid = {0};
    for (size_t j = 0; j <= far.n; j++) {
        float k = j < far.n ? far.p[j] : 0.5f, q = j < far.n ? r.p[j] : half;
        V2s one = LINE2(n, i, ({ float t = (float)i / (float)n * FTAU, g = 1.f + 0.10f * sinf(t * 3.f + k * twist) + 0.06f * sinf(t * 5.f - k * twist * 1.4f); v2(cosf(t) * q * g, sinf(t) * q * g); }));
        if (j < far.n) PUSH(m, all, one); else mid = one;
    }
    arm_sweep(b, l, beside(unit(sub(AT(l, 1), l.p[0]))), all, mid, SOFT(0), true);
}
/// As ROD: `r` for each point of the line and half way.
#define ROOT_OF(b, line, many_, twist, k, ...) do { V3s line_ = (line); Floats r_ = arm_far(m, line_); PUSH(m, r_, 0.5f); for (size_t i_ = 0; i_ < r_.n; i_++) { float k = r_.p[i_]; float to_ = (__VA_ARGS__); r_.p[i_] = to_; } float half_ = r_.p[--r_.n]; root(b, line_, r_, half_, many_, twist); } while (0)

/// A crystal that grows from `at`: six-sided, with a point cut askew.
static void shard(ArmBody *o, V3 at, V3 way, float r, float length, float turn) {
    Mem *m = o->m; V3 w = unit(way), a = beside(w), b = cross(w, a), tip = add(at, add(mul(w, length), mul(a, r * 0.18f)));
    static const float ODD[6] = {1.f, 0.86f, 1.08f, 0.94f, 1.05f, 0.9f};
    #define RING(z, q_, tilt) LINE(6, i, ({ float t = turn + (float)i / 6.f * FTAU, q = (q_) * ODD[i]; add(at, add(mul(w, (z) + (tilt) * cosf(t)), add(mul(a, q * cosf(t)), mul(b, q * sinf(t))))); }))
    Rows rows = KEPT(Rows, RING(-r * 0.5f, r * 0.80f, 0.f), RING(length * 0.12f, r * 0.98f, 0.f), RING(length * 0.70f, r, r * 0.24f), V3S(tip, tip, tip, tip, tip, tip));
    #undef RING
    PATCH(o, rows, true, ALL_HARD, STRIPED, p, ({ V3 d = sub(p, at); float along = dot(d, w); add(sub(d, mul(w, along)), mul(w, along > length * 0.7f ? r * 0.3f : 0.f)); }));
    arm_cap(o, rows.p[0], mul(w, -1.f), ALL_HARD);
}

/// Knots and ridges that go round it as it grew.
static float bark(const Staff *w, float z, float t) {
    float deep = w->kind == GNARLED ? 0.0032f : 0.0010f, k = 1.f, knot = -0.f, in = 0.f;
    EACH(V2, h, w->h.hold) if (z > X(h) - 0.02f && z < Y(h) + 0.02f) k = 1.f - 0.8f * 1.f;
    float ridge = powf(fabsf(sinf(t * 3.f + z * 9.f)), 0.7f) - 0.6f + 0.5f * sinf(t * 5.f - z * 13.f);
    // A few knots, each at its place.
    for (int i = 0; i < 9; i++) {
        float at = (float)i * 0.618f + 0.21f, kz = mix(w->low, w->high, at - truncf(at)), kt = (float)i * 2.4f, dz = (z - kz) / 0.020f, dt = (euclid(t - kt + FPI, FTAU) - FPI) / 0.55f, q = sqrtf(dz * dz + dt * dt);
        knot += (1.f - ease(q / 1.6f)) * 1.6f - (1.f - ease(q / 0.55f)) * 1.3f;
    }
    // Its top goes in under what grows over it.
    if (w->kind == GNARLED) in = w->h.rx * 0.62f * ease((z - w->high + 0.085f) / 0.085f);
    if (w->kind == CROOK) in = w->h.rx * 0.40f * ease((z - w->high + 0.030f) / 0.026f);
    return k * (deep * ridge + (w->kind == GNARLED ? 0.0030f : 0.0014f) * knot) - in;
}
static void grow(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m;
    STEM(&w->s, arm_of(o, "Wood"), arm_steps(m, w->low, w->high, arm_many(a, 130, 24)), arm_many(a, w->kind == GNARLED ? 28 : 20, 8), z, t, bark(w, z, t));
    EACH(V2, q, w->h.hold) {
        ArmBody *g = arm_of(o, IS(w->h.wrap, "wire") ? "Wire" : "Grip");
        g->held = 0.75f;
        stem_grip(&w->s, g, q, w->h.wrap, arm_d(a));
        for (int i = 0; i < 2; i++) { if (w->fine == 0) { ArmBody *c = arm_of(o, "Grip"); SIDES(k) stem_bead(&w->s, c, q.c[i] + k * 0.0026f, 0.0026f, w->n); } else haft_band(arm_of(o, w->trim), &w->s, q.c[i], a, w->fine); }
    }
}

/// Roots climb the pole, wind round one another, and open into a hand that closes over a stone.
static V3 gnarled(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; V3 c = add(w->top, v3(0.f, 0.f, 0.088f)); const Haft *h = &w->h; float stone = w->stone, r0 = w->r0;
    static const float CLIMB[6] = {0.345f, 0.18f, 0.28f, 0.13f, 0.32f, 0.22f};
    for (int i = 0; i < 6; i++) {
        float t = (float)i / 6.f * FTAU + 0.35f, wild = wander((float)i * 3.1f, 0.4f), q = stone * 1.16f + 0.004f, climb = CLIMB[i], turn = 4.6f; V3s l = {0}; size_t many = arm_many(a, spot(climb / 0.022f), 4);
        for (size_t j = 0; j <= many; j++) {
            float k = (float)j / (float)many, z = w->high - climb * (1.f - k) - 0.006f, g = t - turn * (1.f - k) * climb * 2.2f + 0.25f * wander(z * 11.f, (float)i * 1.9f), on = mix(0.80f, 0.98f, ease(k * 3.f)) * mix(1.f, 0.72f, ease((k - 0.8f) / 0.2f)); V2 at = mid_of(w, z);
            PUSH(m, l, v3(X(at) + h->rx * swell(w, z) * on * cosf(g), Y(at) + h->ry * swell(w, z) * on * sinf(g), z));
        }
        V3 d = v3(cosf(t), sinf(t), 0.f), e = v3(-sinf(t), cosf(t), 0.f);
        #define P(out, by, up) add(c, add(mul(d, q * (out)), add(mul(e, by), v3(0.f, 0.f, up))))
        V3s hand = loft_curve(m, V3S(LAST(l), P(0.98f, 0.005f * wild, -stone * 0.95f), P(1.16f, 0.012f, -stone * 0.05f), P(0.98f, 0.019f, stone * (0.90f + 0.2f * wild)), P(0.52f + 0.2f * fabsf(wild), 0.018f, stone * (1.62f + 0.4f * wild)), P(0.42f + 0.45f * fabsf(wild), 0.004f, stone * (2.2f + 0.7f * wild))), arm_many(a, 7, 3));
        #undef P
        float before = climb / (climb + 0.18f);
        APPEND(l, AFTER_FIRST(hand));
        #define THICK(k) (r0 * ((k) < before ? mix(0.10f, 0.55f, ease((k) / before * 1.15f)) : ({ float x_ = ((k) - before) / (1.f - before); mix(0.55f, 0.035f, x_) * (1.f + 0.10f * sinf(x_ * 21.f + (float)i)); })))
        if (w->fine > 0) {
            // Shod in metal to their tips.
            size_t from = l.n - most_of(l.n / 5, 3); float sum = 0.f, upto = 0.f;
            for (size_t j = 1; j < l.n; j++) { sum += len(sub(l.p[j], l.p[j - 1])); if (j == from) upto = sum; }
            float from_k = upto / sum; V3s end = PART(l, from, l.n);
            ROD(arm_of(o, "Brass"), end, arm_many(a, 12, 6), k, ({ float g = mix(from_k, 1.f, k); THICK(g) * 1.10f + 0.0007f; }));
            V3 way = unit(sub(AT(end, 1), end.p[0]));
            ROD(arm_of(o, "Brass"), V3S(sub(end.p[0], mul(way, 0.0015f)), add(end.p[0], mul(way, 0.0035f))), arm_many(a, 14, 7), k, THICK(from_k) * 1.25f + 0.0010f);
        }
        ROOT_OF(arm_of(o, "Wood"), l, arm_many(a, 12, 6), 9.f, k, THICK(k));
        #undef THICK
    }
    // The heart of the wood between them.
    arm_turned(arm_of(o, "Wood"), add(w->top, v3(0.f, 0.f, -0.004f)), AXIS_Z, AXIS_X, THE(V2s, v2(r0 * 0.30f, -0.012f), v2(r0 * 0.52f, 0.004f), v2(r0 * 0.46f, 0.014f), v2(r0 * 0.24f, 0.019f), v2(0.f, 0.021f)), w->n, 1.f, SOFT(0));
    return c;
}

/// One turn and a half, thinner to its end.
static V3 crook(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float r0 = w->r0, rr = w->head * 0.46f, high = w->high; V3 c = add(w->top, v3(rr * 0.62f, 0.f, w->head - rr)); V2 p0 = mid_of(w, high - 0.050f), p1 = mid_of(w, high - 0.020f);
    V3s p = V3S(v3(X(p0), Y(p0), high - 0.050f), v3(X(p1), Y(p1), high - 0.020f), add(w->top, v3(-0.004f, 0.f, 0.020f)));
    for (int i = 0; i <= 20; i++) { float k = (float)i / 20.f, t = FPI * 1.10f - k * FTAU * 1.42f, q = rr * mix(1.f, 0.24f, powf(k, 0.85f)); PUSH(m, p, add(c, v3(q * cosf(t), 0.004f * sinf(k * 9.f), q * sinf(t)))); }
    V3s l = loft_curve(m, p, arm_many(a, 4, 2));
    // Buds and a ridge down its back, as a fern uncurls.
    ROOT_OF(arm_of(o, "Wood"), l, arm_many(a, 20, 8), 20.f, k, r0 * mix(1.04f, 0.24f, powf(mostf((k - 0.06f) / 0.94f, 0.f), 1.1f)) * mix(0.72f, 1.f, ease(k / 0.035f)) * (1.f + 0.035f * sinf(k * 43.f) * sinf(k * 17.f)));
    // Leaves of metal along its outer side.
    int many = w->fine == 2 ? 9 : 5;
    if (w->fine > 0) for (int i = 0; i < many; i++) {
        float at = 0.16f + 0.60f * (float)i / (float)(many - 1); size_t j = spot(at * (float)(l.n - 1)); V3 q = AT(l, j), way = unit(sub(AT(l, j + 1), AT(l, j - 1))), out = unit(sub(q, c)); float r = r0 * mix(1.04f, 0.24f, powf((at - 0.06f) / 0.94f, 1.1f)), length = r * 2.6f;
        Rows rows = ROWS(9, n, ({ float x = (float)n / 8.f, broad = r * 0.72f * mostf(sinf(FPI * (0.06f + 0.94f * powf(x, 1.25f))), 0.02f); V3 s = add(q, add(mul(way, length * x * 0.86f), mul(out, r * (0.62f + 0.55f * x + 0.55f * x * x)))); LINE(8, f, ({ float g = (float)f / 8.f * FTAU; add(s, add(mul(AXIS_Y, broad * cosf(g)), mul(out, 0.0016f * sinf(g) + 0.0016f * (1.f - fabsf(cosf(g)))))); })); }));
        ArmBody *b = arm_of(o, "Brass");
        PATCH(b, rows, true, BY_ANGLE, STRIPED, p, ({ V3 d = sub(p, q); float t = dot(d, way) / (length * 0.86f); V3 on = add(q, add(mul(way, dot(d, way)), mul(out, r * (0.62f + 0.55f * t + 0.55f * t * t) + 0.0006f))), v = sub(p, on); fabsf(X(v)) + fabsf(Y(v)) + fabsf(Z(v)) < 1e-7f ? out : v; }));
        arm_cap(b, rows.p[0], mul(way, -1.f), BY_ANGLE);
        arm_cap(b, rows.p[8], way, BY_ANGLE);
    }
    V3 e = LAST(l);
    arm_turned(arm_of(o, w->trim), e, unit(sub(e, AT(l, l.n - 3))), AXIS_Y, THE(V2s, v2(r0 * 0.30f, -0.010f), v2(r0 * 0.36f, -0.006f), v2(r0 * 0.36f, 0.002f), v2(r0 * 0.18f, 0.005f)), arm_many(a, 16, 8), 1.f, BY_ANGLE);
    FOR(float, z, high - 0.062f, high - 0.090f) haft_band(arm_of(o, w->trim), &w->s, z, a, w->fine);
    return add(e, v3(0.f, 0.f, -w->stone * 0.05f));
}

static void orb(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float q = w->r0, stone = w->stone; V3 c = add(w->top, v3(0.f, 0.f, 0.040f + stone)); ArmBody *b = arm_of(o, w->trim);
    arm_turned(b, w->top, AXIS_Z, AXIS_X, THE(V2s, v2(q * 0.98f, -0.034f), v2(q * 1.16f, -0.032f), v2(q * 1.24f, -0.026f), v2(q * 1.10f, -0.019f), v2(q * 1.06f, -0.006f), v2(q * 1.30f, 0.f), v2(q * 1.34f, 0.006f), v2(q * 0.94f, 0.014f), v2(q * 0.80f, 0.020f), v2(q * 1.20f, 0.030f), v2(stone * 0.50f, 0.0385f), v2(stone * 0.66f, 0.0440f), v2(stone * 0.68f, 0.0465f), v2(stone * 0.64f, 0.0482f), v2(stone * 0.30f, 0.0430f)), w->n, 1.f, BY_ANGLE);
    // Claws that close over it.
    int many = w->fine == 0 ? 4 : 6; size_t steps = arm_many(a, 16, 6), half = arm_many(a, 24, 10);
    for (int i = 0; i < many; i++) {
        float t = ((float)i + 0.5f) / (float)many * FTAU; V3 d = v3(cosf(t), sinf(t), 0.f);
        V3s l = LINE(steps + 1, j, ({ float k = (float)j / (float)steps, g = -1.46f + 2.20f * k, r = stone * (1.045f + 0.02f * powi(1.f - k, 4) + 0.22f * sq(mostf((k - 0.80f) / 0.20f, 0.f))); add(c, add(mul(d, r * cosf(g)), v3(0.f, 0.f, r * sinf(g)))); }));
        SWEEP(b, l, cross(d, AXIS_Z), k, SOFT(0), true, ({ float r = mix(0.0074f, 0.0012f, powf(k, 1.5f)) * (0.45f + 0.55f * ease(k / 0.22f)) * sqrtf(stone / 0.046f); V2S(v2(r, -r * 0.4f), v2(r, r * 0.2f), v2(0.f, r * 0.72f), v2(-r, r * 0.2f), v2(-r, -r * 0.4f)); }));
        if (w->fine == 2) arm_dome(b, LAST(l), unit(add(d, v3(0.f, 0.f, 0.8f))), 0.0044f, 0.0040f, 8);
    }
    // A ring round its middle.
    if (w->fine == 2) SWEEP(b, LINE(49, i, ({ float t = (float)i / 48.f * FTAU; add(c, v3(stone * 1.12f * cosf(t), stone * 1.12f * sinf(t), 0.f)); })), AXIS_Z, k, SOFT(0), false, arm_oval(m, 0.0040f, 0.0018f, 1.f, 8));
    arm_turned(arm_of_joint(o, "stone", "Gem"), c, AXIS_Z, AXIS_X, LINE2(half + 1, i, ({ float t = FPI * (float)i / (float)half; v2(i == 0 || i == half ? 0.f : stone * sinf(t), -stone * cosf(t)); })), arm_many(a, 44, 14), 1.f, SOFT(0));
    arm_joint(o, "stone", ROOT, c);
}

static void crystal(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float q = w->r0; V3 top = w->top; ArmBody *b = arm_of(o, w->trim);
    arm_turned(b, top, AXIS_Z, AXIS_X, THE(V2s, v2(q * 0.98f, -0.040f), v2(q * 1.18f, -0.038f), v2(q * 1.22f, -0.030f), v2(q * 1.08f, -0.024f), v2(q * 1.10f, -0.004f), v2(q * 1.42f, 0.004f), v2(q * 1.50f, 0.012f), v2(q * 1.34f, 0.018f), v2(q * 0.9f, 0.018f)), w->n, 1.f, BY_ANGLE);
    // Leaves of metal that open round the stones.
    int many = w->fine == 0 ? 3 : 4; float l = w->fine == 0 ? 0.085f : 0.110f; size_t high = arm_many(a, 14, 6);
    static const float ROUND[8][2] = {{-1.f, -0.0010f}, {-0.6f, 0.0014f}, {0.f, 0.0030f}, {0.6f, 0.0014f}, {1.f, -0.0010f}, {0.6f, -0.0024f}, {0.f, -0.0012f}, {-0.6f, -0.0024f}};
    #define OUT(k) (q * 1.06f + 0.026f * sinf(FPI * (k) * 0.75f) + 0.022f * powf(k, 4.f))
    for (int i = 0; i < many; i++) {
        float t = ((float)i + 0.5f) / (float)many * FTAU, s = sinf(t), c = cosf(t);
        Rows rows = ROWS(high + 1, j, ({ float k = (float)j / (float)high, broad = 0.0120f * (0.75f + 0.5f * sinf(FPI * (k * 0.9f + 0.1f))) * mostf(1.f - powf(k, 3.f), 0.03f), out = OUT(k), z = 0.004f + l * k; LINE(8, f, ({ float r = out + ROUND[f][1], e = ROUND[f][0] * broad; add(top, v3(r * c - e * s, r * s + e * c, z)); })); }));
        PATCH(b, rows, true, BY_ANGLE, STRIPED, p, ({ float z = withinf((Z(p) - Z(top) - 0.004f) / l, 0.f, 1.f), out = OUT(z); v3(X(p) - X(top) - out * c, Y(p) - Y(top) - out * s, 0.f); }));
        arm_cap(b, LAST(rows), AXIS_Z, BY_ANGLE);
    }
    #undef OUT
    ArmBody *g = arm_of_joint(o, "stone", "Gem"); V3 at = add(top, v3(0.f, 0.f, 0.010f)); float r = w->stone, head = w->head;
    shard(g, at, v3(0.03f, 0.02f, 1.f), r * 0.78f, head * 0.94f, 0.3f);
    // One between every two leaves, close to the great one.
    static const float ODD[4] = {0.62f, 0.50f, 0.57f, 0.44f};
    for (int i = 0; i < many * 2; i += 2) {
        float t = (float)i / (float)(many * 2) * FTAU, odd = ODD[i / 2 % 4], s = sinf(t), c = cosf(t);
        shard(g, add(at, v3(c * r * 0.52f, s * r * 0.52f, 0.f)), v3(c * 0.42f, s * 0.42f, 1.f), r * mix(0.36f, 0.50f, (odd - 0.44f) / 0.18f), head * odd, (float)i * 0.7f);
    }
    arm_joint(o, "stone", ROOT, at);
}

typedef struct { float rr, z; } Moon;
/// Two arcs that meet in points: thick at its foot.
static V2 moon_at(const void *of, float u, float v) {
    const Moon *w = of; float rr = w->rr, g = (u * 2.f - 1.f) * 2.58f, h = g * 1.045f, r = rr * 0.80f, tip = ease((fabsf(u * 2.f - 1.f) - 0.30f) / 0.70f) * 0.80f;
    V2 p = v2(rr * sinf(g), w->z + 0.f - rr * cosf(g)), q = v2(r * sinf(h), w->z + rr * 0.13f - r * cosf(h));
    return mix2(mix2(q, p, tip), p, v);
}
static float moon_half(const void *of, float u, float v) { (void)of; (void)v; return mix(0.0058f, 0.0016f, powf(fabsf(u * 2.f - 1.f), 1.6f)); }
static V3 crescent(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; float q0 = w->r0, stone = w->stone, rr = w->head * 0.48f; const char *mat = w->fine == 0 ? "Steel" : "Brass"; V3 c = add(w->top, v3(0.f, 0.f, 0.030f + rr)), g = add(c, v3(0.f, 0.f, rr * 0.10f)); Moon moon = {rr, Z(c)};
    arm_turned(arm_of(o, mat), w->top, AXIS_Z, AXIS_X, THE(V2s, v2(q0 * 0.98f, -0.044f), v2(q0 * 1.20f, -0.042f), v2(q0 * 1.26f, -0.034f), v2(q0 * 1.08f, -0.027f), v2(q0 * 1.02f, -0.008f), v2(q0 * 1.30f, 0.f), v2(q0 * 1.22f, 0.008f), v2(q0 * 0.74f, 0.016f), v2(q0 * 0.62f, 0.024f), v2(q0 * 0.92f, 0.030f), v2(q0 * 0.80f, 0.037f), v2(q0 * 0.4f, 0.040f)), w->n, 1.f, BY_ANGLE);
    arm_plate(&(ArmPlate){.at = moon_at, .half = moon_half, .of = &moon, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 56, 16)), .vs = arm_steps(m, 0.f, 1.f, arm_many(a, 4, 2)), .sides = {EASED(0.0008f), EASED(0.0008f), EASED(0.0018f), SHARP(0.0085f)}, .has_room = w->fine > 0, .room = v2(0.16f, 0.84f)}, arm_of(o, "Blade"), AS_IS);
    // Four thin claws come up from the foot of the moon and hold its stone.
    float foot = Z(c) - rr * 0.68f, up = Z(g);
    for (int i = 0; i < 4; i++) {
        float t = ((float)i + 0.5f) / 4.f * FTAU, s = sinf(t), q = cosf(t);
        V3s l = loft_curve(m, V3S(v3(0.004f * q, 0.004f * s, foot - 0.006f), v3(0.005f * q, 0.005f * s, foot + rr * 0.16f), v3(stone * 0.55f * q, stone * 0.55f * s, up - stone * 0.72f), v3(stone * 0.80f * q, stone * 0.80f * s, up - stone * 0.02f), v3(stone * 0.52f * q, stone * 0.52f * s, up + stone * 0.52f)), arm_many(a, 5, 2));
        ROD(arm_of(o, mat), l, arm_many(a, 9, 5), k, mix(0.0030f, 0.0011f, k));
    }
    arm_turned(arm_of(o, mat), v3(0.f, 0.f, foot - 0.004f), AXIS_Z, AXIS_X, THE(V2s, v2(0.0088f, 0.f), v2(0.0096f, 0.003f), v2(0.0070f, 0.007f), v2(0.0056f, 0.010f), v2(0.0072f, 0.013f), v2(0.0050f, 0.017f)), arm_many(a, 24, 10), 1.f, SOFT(0));
    return g;
}

/// A walker's: shod at both ends.
static void walker(const Staff *w) {
    const RArm *a = w->a; ArmMake *o = w->o; Mem *m = o->m; ArmBody *b = arm_of(o, w->trim); float high = w->high, q = w->r0 * 1.02f;
    stem_sleeve(&w->s, b, high - 0.034f, high - 0.004f, 0.0016f, w->n);
    if (w->fine == 2) stem_pearls(&w->s, b, high - 0.019f, 0.0019f, arm_many(a, 18, 8));
    if (w->fine > 0) arm_turned(b, v3(X(w->top), Y(w->top), high - 0.004f), AXIS_Z, AXIS_X, haft_knob(m, q, q * 2.2f), w->n, 1.f, SOFT(0));
    if (w->fine == 2) haft_set(o, a, v3(X(w->top), Y(w->top), high - 0.004f + q * 2.17f), AXIS_Z, q * 0.44f, 0.003f);
}

static void make(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), stone = arm_n(a, "stone"); Sort kind = (Sort)WHICH(a->kind, "gnarled", "crook", "orb", "crystal", "crescent", "quarter"); int fine = arm_fine(a);
    // The hand a little over its middle.
    float low = -length * 0.62f, head = kind == GNARLED ? 0.17f : kind == CROOK ? 0.24f : kind == ORB ? stone * 2.f + 0.055f : kind == QUARTER ? 0.02f : 0.20f, high = low + length - head;
    Staff w = {.a = a, .o = o, .kind = kind, .grown = kind <= CROOK, .fine = fine, .low = low, .high = high, .head = head, .stone = stone, .n = arm_many(a, 48, 10), .trim = fine == 0 ? "Iron" : "Brass"};
    w.h = arm_haft(a, low, high, arm_n(a, "thick"));
    w.h.mid = (ArmLine){mid_of, &w}; w.h.swell = under; w.h.swell_of = &w; w.h.head = high - (fine == 2 ? 0.07f : 0.f);
    if (!IS(w.h.wrap, "none")) w.h.hold = V2S(v2(-0.10f, 0.12f));
    w.s = haft_stem(&w.h);
    if (w.grown) grow(&w); else haft_draw(&w.h, a, o);
    haft_foot(&w.h, a, o, 0.f);
    V2 at = mid_of(&w, high); w.top = v3(X(at), Y(at), high); w.r0 = w.h.rx * swell(&w, high);
    V3 c = add(w.top, v3(0.f, 0.f, head * 0.6f)); bool gem = false;
    switch (kind) {
    case GNARLED: c = gnarled(&w); gem = true; break;
    case CROOK: c = crook(&w); gem = true; break;
    case ORB: orb(&w); break;
    case CRYSTAL: crystal(&w); break;
    case CRESCENT: c = crescent(&w); gem = true; break;
    case QUARTER: walker(&w);
    }
    if (gem) {
        // A stone cut to two points, or a rough one in a grown staff.
        ArmBody *g = arm_of_joint(o, "stone", "Gem"); float q = stone * (kind == CROOK ? 0.62f : 0.70f);
        if (kind == GNARLED) shard(g, add(c, v3(0.f, 0.f, -stone * 0.95f)), v3(0.08f, 0.05f, 1.f), stone * 0.78f, stone * 2.15f, 0.4f);
        else arm_turned(g, c, AXIS_Z, AXIS_X, THE(V2s, v2(0.f, -stone * 1.15f), v2(q * 0.92f, -stone * 0.24f), v2(q, 0.f), v2(q * 0.92f, stone * 0.24f), v2(0.f, stone * 1.15f)), 8, 1.f, ALL_HARD);
        arm_joint(o, "stone", ROOT, c);
        if (kind == CRESCENT) { ArmMotion t = {"Turn", 4., MANY_OF(ArmTurns, 5, i, (ArmTurn){(double)i, "stone", v3(0.f, 0.f, 90.f * (float)i)}), {0}, 0.}; PUSH(m, o->motions, t); }
        // Held by two caps on the end of the wood.
        if (kind == CROOK) SIDES(s) arm_turned(arm_of(o, w.trim), add(c, v3(0.f, 0.f, s * stone * 0.62f)), v3(0.f, 0.f, s), AXIS_X, THE(V2s, v2(stone * 0.36f, 0.f), v2(stone * 0.40f, 0.0018f), v2(stone * 0.20f, stone * 0.50f), v2(0.0010f, stone * 0.62f)), arm_many(a, 16, 8), 1.f, BY_ANGLE);
    }
    arm_hands(o, true, -0.42f);
    arm_point(o, "cast", ROOT, c, NO_AXIS);
}
