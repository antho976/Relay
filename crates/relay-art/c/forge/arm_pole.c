// src/forge/arms/pole.rs in C: long weapons, spears and halberds with their kin. A socket on the pole, a blade with a ridge down its middle,
// and what stands out beside it.
#include "forge/arm.h"

static const char *const FEET[] = {"spike", "cap", NULL};
static void spear(const RArm *a, ArmMake *o);
static void halberd(const RArm *a, ArmMake *o);
const ArmTable arm_spear = {
    .weapon = "spear",
    .nums = {{"long", 0.6, 6.}, {"blade", 0.06, 0.9}, {"wide", 0.012, 0.2}, {"thick", 0.014, 0.05}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}, {"foot", FEET}},
    .sorts = (const ArmSort[]){
        {"leaf", {"spear", "hewing"}, {2.05, 0.30, 0.062, 0.029}, {"wood", "leather", "spike"}},
        {"winged", {"boar", "lugged"}, {1.95, 0.34, 0.066, 0.031}, {"wood", "cord", "cap"}},
        {"pike", {"long"}, {3.40, 0.17, 0.026, 0.031}, {"wood", "none", "spike"}},
        {"javelin", {"throwing"}, {1.30, 0.13, 0.036, 0.020}, {"wood", "cord", "cap"}},
        {"trident", {"fork"}, {1.85, 0.30, 0.200, 0.030}, {"wood", "leather", "spike"}},
        {0}},
    .make = spear,
};
const ArmTable arm_halberd = {
    .weapon = "halberd",
    .nums = {{"long", 0.9, 3.5}, {"blade", 0.1, 0.9}, {"wide", 0.03, 0.4}, {"spike", 0., 0.6}, {"thick", 0.018, 0.05}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}, {"foot", FEET}},
    .sorts = (const ArmSort[]){
        {"halberd", {"swiss"}, {2.05, 0.270, 0.175, 0.36, 0.033}, {"wood", "none", "spike"}},
        {"poleaxe", {"pollaxe"}, {1.75, 0.190, 0.135, 0.24, 0.032}, {"wood", "leather", "spike"}},
        {"glaive", {"naginata", "guandao"}, {2.10, 0.520, 0.072, 0., 0.032}, {"wood", "leather", "cap"}},
        {"partisan", {"spontoon"}, {2.05, 0.420, 0.110, 0., 0.031}, {"wood", "none", "cap"}},
        {"bill", {"hook", "voulge"}, {2.00, 0.330, 0.090, 0.24, 0.032}, {"wood", "none", "spike"}},
        {0}},
    .make = halberd,
};

V3 arm_same(const void *of, V3 p) { (void)of; return p; }

typedef struct { const ArmLeaf *l; float s; } Half;
static float broad(const Half *h, float u) { return mostf((h->s < 0.f ? h->l->left : h->l->right)(h->l->of, u), 1e-5f); }
static V2 leaf_at(const void *of, float u, float v) {
    const Half *h = of; const ArmLeaf *l = h->l; V2 m = l->mid(l->of, u), d = v2(1.f, 0.f);
    if (!l->level) { V2 a = l->mid(l->of, mostf(u - 0.004f, 0.f)), b = l->mid(l->of, leastf(u + 0.004f, 1.f)); float x = X(b) - X(a), z = Y(b) - Y(a), n = mostf(hypotf(x, z), 1e-9f); d = v2(z / n, -x / n); }
    float w = broad(h, u);
    return v2(X(m) + X(d) * h->s * w * v, Y(m) + Y(d) * h->s * w * v);
}
static float leaf_half(const void *of, float u, float v) {
    const Half *h = of; const ArmLeaf *l = h->l; float t = l->thick(l->of, u), end = h->s < 0.f && l->has_back ? l->back : 0.40f;
    return mostf(t * (1.f - (1.f - end) * v) - t * l->hollow * 0.42f * sinf(FPI * powf(v, 0.8f)), 0.0002f);
}
void arm_leaf(const ArmLeaf *l, ArmBody *o, size_t across) {
    Mem *m = o->m;
    SIDES(s) {
        Half h = {l, s}; ArmSide far = s < 0.f && l->has_back ? EASED(0.0007f) : SHARP(l->ground);
        arm_plate(&(ArmPlate){.at = leaf_at, .half = leaf_half, .of = &h, .us = l->us, .vs = arm_steps(m, 0.f, 1.f, across), .sides = {NO_SIDE, NO_SIDE, NO_SIDE, far}, .has_room = l->has_room, .room = l->room, .leaf = l->leaf, .kin = l->kin + (s > 0.f)}, o, AS_IS);
    }
}
Floats arm_along(Mem *m, size_t n) { return FLOATS(n + 1, i, 1.f - powf(1.f - (float)i / (float)n, 1.35f)); }

/// A leaf's outline: from `root` of its breadth, broadest at `at`, to a point.
static float leaf(float u, float root, float at, float full) { return u < at ? mix(root, 1.f, ease(u / at)) : mostf(1.f - powf((u - at) / (1.f - at), full), 0.f); }

/// Where a round socket goes over into a blade: a tongue that starts as round as that and ends in the ridge.
static void neck_at(ArmBody *b, float z, float r, float high, float thick, size_t n) {
    Mem *m = b->m;
    SWEEP(b, arm_line(m, v3(0.f, 0.f, z - 0.002f), v3(0.f, 0.f, z + high), 12), AXIS_X, k, SOFT(0), true, ({ float q = ease(k); arm_oval(m, mix(r, 0.0010f, ease(powf(k, 0.86f))), mix(r * 0.94f, thick * 0.90f, q), mix(1.f, 1.25f, q), n); }));
}

typedef struct { float x, s, root, top, broad, sweep, thick; } Barb;
static V2 barb_at(const void *of, float u, float v) { const Barb *b = of; return v2(b->x + b->s * (b->broad * powf(mostf(1.f - v, 0.f), 0.80f)) * u, mix(b->root, b->top, v) - b->sweep * powf(u, 1.25f) * sq(1.f - v)); }
static float barb_half(const void *of, float u, float v) { const Barb *b = of; return mix(b->thick, b->thick * 0.36f, u) * mix(1.f, 0.35f, v); }
/// A barbed head: two halves of one forging, each from the ridge to its edge and back to a barb, cut in at `root`, its point at `top`.
void arm_barbed(ArmBody *o, float x, float root, float top, float broad, float sweep, float thick, size_t n) {
    Mem *m = o->m;
    SIDES(s) {
        Barb b = {x, s, root, top, broad, sweep, thick};
        arm_plate(&(ArmPlate){.at = barb_at, .half = barb_half, .of = &b, .us = arm_steps(m, 0.f, 1.f, 4), .vs = arm_steps(m, 0.f, 1.f, n), .sides = {NO_SIDE, SHARP(mostf(broad * 0.24f, 0.0034f)), EASED(0.0006f), EASED(0.0002f)}, .kin = 3}, o, AS_IS);
    }
}

/// A socket on the pole from `z` up to where a blade begins, `h` high.
static void socket(ArmMake *o, const RArm *a, const Haft *h, float z, float high, float neck) {
    int fine = arm_fine(a); size_t n = arm_many(a, 48, 10); float q = h->rx + 0.0022f; ArmBody *b = arm_of(o, "Steel");
    b->held = 0.f;
    arm_turned(b, v3(0.f, 0.f, z), AXIS_Z, AXIS_X, THE(V2s, v2(q - 0.0016f, 0.f), v2(q + 0.0010f, 0.0006f), v2(q + 0.0016f, 0.003f), v2(q + 0.0010f, 0.0065f), v2(q, 0.008f), v2(mix(q, neck, 0.30f), high * 0.42f), v2(mix(q, neck, 0.72f), high * 0.70f), v2(neck, high * 0.90f), v2(neck, high)), n, 0.94f, BY_ANGLE);
    // The rivet through it.
    SIDES(s) arm_dome(arm_of(o, fine == 0 ? "Iron" : "Brass"), v3(0.f, s * q * 0.95f, z + high * 0.22f), v3(0.f, s, 0.f), 0.0042f, 0.0030f, arm_many(a, 12, 6));
    if (fine > 0) FOR(float, t, 0.44f, 0.92f) {
        if (fine == 1 && t < 0.9f) continue;
        float r = mix(q, neck, withinf((t - 0.05f) / 0.85f, 0.f, 1.f)) + 0.0004f;
        arm_turned(arm_of(o, "Brass"), v3(0.f, 0.f, z + high * t - 0.006f), AXIS_Z, AXIS_X, THE(V2s, v2(r - 0.002f, 0.f), v2(r + 0.0022f, 0.001f), v2(r + 0.0036f, 0.0035f), v2(r + 0.0022f, 0.006f), v2(r + 0.0052f, 0.0085f), v2(r + 0.0022f, 0.011f), v2(r - 0.002f, 0.012f)), n, 0.96f, BY_ANGLE);
    }
}

static Haft pole(Mem *m, const RArm *a, float low, float high, float head) {
    float length = arm_n(a, "long"), reach = leastf(length * 0.30f, 0.48f); Haft h = arm_haft(a, low, high, arm_n(a, "thick"));
    if (!IS(h.wrap, "none")) h.hold = length < 1.5f ? V2S(v2(-0.06f, 0.09f)) : V2S(v2(-reach - 0.10f, -reach + 0.10f), v2(-0.10f, 0.12f));
    h.head = head;
    return h;
}

/// What the shapes of a spear, and of a halberd, go by.
typedef struct { float z0, blade, wide, neck, t, at, full, root, tip, w, q, k, s, from, long_, x; bool bill; ArmWay held, edge, lo, hi; } Head;
static V2 up_mid(const void *of, float u) { const Head *h = of; return v2(0.f, h->z0 - 0.004f + (h->blade + 0.004f) * u); }
static float up_side(const void *of, float u) { const Head *h = of; return h->wide * mostf(leaf(u, h->root * h->neck / mostf(h->wide * h->root, h->neck), h->at, h->full), 0.f); }
static float up_thick(const void *of, float u) { const Head *h = of; return mix(h->t, 0.0012f, powf(u, 1.7f)); }
static V2 lug_at(const void *of, float u, float v) { const Head *h = of; float x = mix(h->q * 0.5f, 0.060f, u), c = h->x + 0.020f * powf(u, 1.8f), w = mix(0.026f, 0.0030f, powf(u, 0.62f)); return v2(h->s * x, c + (v - 0.5f) * 2.f * w); }
static float lug_half(const void *of, float u, float v) { const Head *h = of; (void)v; return mix(h->q * 0.62f, 0.0024f, powf(u, 0.45f)); }

static void trident(const RArm *a, ArmMake *o, ArmBody *b, const Head *h, int fine) {
    // One forging: a tine up the middle, and one bar bent up on either side of it, all drawn out to barbed points.
    Mem *m = o->m; float w = h->wide - 0.012f, head = 0.082f, deep = 0.046f, z0 = h->z0, side_top = h->tip - h->blade * 0.10f; size_t bow = arm_many(a, 16, 7), n = arm_many(a, 16, 8);
    #define R(k) v2(mix(0.0092f, 0.0052f, k), mix(0.0100f, 0.0050f, k))
    SIDES(s) {
        // A quarter of an oval out and up, then straight.
        V3s l = LINE(bow + 1, i, ({ float g = FPI / 2.f * (float)i / (float)bow; v3(s * w * powf(sinf(g), 0.92f), 0.f, z0 + 0.006f + deep * (1.f - cosf(g))); }));
        APPEND(l, EACH_OF(V3s, z, AFTER_FIRST(arm_steps(m, z0 + 0.006f + deep, side_top - head * 0.62f, arm_many(a, 7, 3))), v3(s * w, 0.f, z)));
        SWEEP(b, l, AXIS_Y, k, SOFT(0), true, ({ V2 r = R(k); arm_oval(m, Y(r), X(r) * mix(1.25f, 1.f, ease(k / 0.35f)), 0.86f, n); }));
    }
    SWEEP(b, arm_line(m, v3(0.f, 0.f, z0 - 0.004f), v3(0.f, 0.f, h->tip - head * 1.12f * 0.62f), arm_many(a, 10, 4)), AXIS_Y, k, SOFT(0), true, ({ V2 r = R(k); arm_oval(m, Y(r) * 1.06f, X(r) * mix(1.35f, 1.04f, ease(k / 0.2f)), 0.86f, n); }));
    #undef R
    FOR(V3, t, v3(0.f, h->tip, 1.12f), v3(-w, side_top, 1.f), v3(w, side_top, 1.f)) arm_barbed(b, X(t), Y(t) - head * Z(t) * 0.72f, Y(t), 0.0175f * Z(t), head * Z(t) * 0.28f, 0.0064f, arm_many(a, 14, 6));
    if (fine == 0) return;
    SIDES(s) arm_turned(arm_of(o, "Brass"), v3(0.f, 0.f, z0 + 0.004f), v3(0.f, s, 0.f), AXIS_Z, THE(V2s, v2(0.0140f, 0.006f), v2(0.0140f, 0.0098f), v2(0.0120f, 0.0112f), v2(0.0098f, 0.0112f)), arm_many(a, 24, 10), 1.f, BY_ANGLE);
    SIDES(s) { if (fine == 2) arm_gem(arm_of(o, "Gem"), v3(0.f, s * 0.0100f, z0 + 0.004f), v3(0.f, s, 0.f), v2(0.0096f, 0.0096f), 0.0052f, true); else arm_dome(arm_of(o, "Steel"), v3(0.f, s * 0.0098f, z0 + 0.004f), v3(0.f, s, 0.f), 0.0094f, 0.0034f, arm_many(a, 16, 8)); }
}

static void spear(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), blade = arm_n(a, "blade"), broad = arm_n(a, "wide") / 2.f, thick = arm_n(a, "thick"); int kind = WHICH(a->kind, "winged", "javelin", "trident", "pike"), fine = arm_fine(a);
    float low = -length * (length < 1.5f ? 0.48f : 0.44f), tip = low + length, sock = withinf(blade * 0.55f, 0.075f, 0.16f), z0 = tip - blade, foot = z0 - sock;
    Haft h = pole(m, a, low, foot + sock * 0.22f, foot - (fine > 0 ? 0.05f : 0.f) - (fine > 0 && kind != 1 ? 0.17f : 0.f));
    haft_draw(&h, a, o);
    haft_foot(&h, a, o, IS(arm_w(a, "foot"), "spike") ? 0.085f : 0.f);
    float neck = leastf(thick * 0.36f, broad * 0.9f), t = leastf(neck * 0.80f, 0.0085f);
    socket(o, a, &h, foot, sock, neck);
    if (kind < 2) neck_at(arm_of(o, "Steel"), z0, neck, blade * 0.24f, t * 0.94f, arm_many(a, 28, 10));
    ArmBody *b = arm_of(o, "Blade"); Head w = {.z0 = z0, .blade = blade, .wide = broad, .neck = neck, .t = t, .tip = tip, .at = kind == 0 ? 0.20f : kind == 1 ? 0.24f : 0.30f, .full = kind == 0 ? 1.75f : kind == 1 ? 1.5f : 1.9f, .root = kind == 0 ? 0.42f : kind == 1 ? 0.40f : 0.34f};
    if (kind == 2) trident(a, o, b, &w, fine);
    else if (kind == 3) {
        // Four-square from its shoulder to its point.
        SWEEP(b, arm_line(m, v3(0.f, 0.f, z0 - 0.002f), v3(0.f, 0.f, tip), arm_many(a, 26, 9)), AXIS_X, k, BY_ANGLE, true, ({
            float q = k < 0.20f ? mix(neck, broad * 1.04f, ease(k / 0.20f)) : broad * 1.04f * mostf(1.f - powf((k - 0.20f) / 0.80f, 1.5f), 0.006f), e = 1.f + ease((k - 0.02f) / 0.16f);
            LINE2(16, i, ({ float g = (float)i / 16.f * FPI * 2.f, s = sinf(g), c = cosf(g); v2(q * signum(c) * powf(fabsf(c), e), q * 0.94f * signum(s) * powf(fabsf(s), e)); })); }));
    } else arm_leaf(&(ArmLeaf){.mid = up_mid, .left = up_side, .right = up_side, .thick = up_thick, .of = &w, .level = true, .ground = leastf(broad * 0.30f, 0.0085f) * 1.f, .hollow = 0.6f, .us = arm_along(m, arm_many(a, 26, 8)), .has_room = fine == 2, .room = v2(0.12f, 0.62f), .leaf = 0.92f}, b, arm_many(a, 5, 3));
    if (kind == 0) SIDES(s) {
        // Two lugs on the socket that stop a boar: broad where they leave it, drawn out and up to a blunt point.
        w.x = foot + sock * 0.52f; w.q = h.rx; w.s = s;
        arm_plate(&(ArmPlate){.at = lug_at, .half = lug_half, .of = &w, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 14, 5)), .vs = arm_steps(m, 0.f, 1.f, arm_many(a, 6, 2)), .sides = {NO_SIDE, EASED(0.0010f), EASED(0.0022f), EASED(0.0022f)}, .kin = 1}, arm_of(o, "Steel"), AS_IS);
    }
    if (fine > 0 && kind != 1) {
        Stem s = haft_stem(&h);
        haft_langets(o, &s, a, foot + 0.006f, foot - 0.16f, h.rx * 0.55f);
        if (fine == 2) { haft_tassel(o, &s, a, foot - 0.013f, 0.15f); haft_band(arm_of(o, "Brass"), &s, foot - 0.176f, a, 2); }
    }
    arm_hands(o, length >= 1.5f, -leastf(length * 0.30f, 0.48f));
    arm_point(o, "tip", ROOT, v3(0.f, 0.f, tip), NO_AXIS);
}

// ---- a glaive: one edge, a back that is clipped to it, and a nib behind
static V2 glaive_mid(const void *of, float u) { const Head *h = of; return v2(-h->wide * 0.10f * ease(u / 0.14f) - h->wide * 0.55f * powf(u, 2.6f), h->z0 - 0.005f + h->blade * u); }
static float glaive_right(const void *of, float u) { const Head *h = of; return h->wide * mix(0.17f, 0.86f, ease(u / 0.17f)) * (1.f + 0.22f * ease((u - 0.3f) / 0.45f)) * mostf(1.f - powf(mostf((u - 0.60f) / 0.40f, 0.f), 2.1f), 0.f); }
static float glaive_left(const void *of, float u) { const Head *h = of; return h->wide * mix(0.17f, 0.26f, ease(u / 0.12f)) * mostf(1.f - powf(mostf((u - 0.80f) / 0.20f, 0.f), 1.6f), 0.f); }
static float glaive_thick(const void *of, float u) { (void)of; return mix(0.0056f, 0.0018f, powf(u, 1.2f)); }
static V2 nib_at(const void *of, float u, float v) {
    const Head *h = of; float k = mostf(h->blade * (0.066f * powf(1.f - u, 2.6f) + 0.022f * (1.f - powf(u, 1.5f))), 0.0005f);
    return v2(-h->wide * (0.16f + 0.74f * u), h->z0 + h->blade * (0.150f + 0.105f * powf(u, 2.2f)) + (v - 0.5f) * 2.f * k);
}
static float nib_half(const void *of, float u, float v) { (void)of; (void)v; return mix(0.0038f, 0.0014f, u); }
// ---- a partisan, its two wings curling up
static V2 partisan_mid(const void *of, float u) { const Head *h = of; return v2(0.f, h->z0 - 0.005f + h->blade * u); }
static float partisan_side(const void *of, float u) { const Head *h = of; float w = h->w; return mostf(w * 0.72f * mix(leastf(h->neck / (w * 0.72f), 0.45f), 1.f, ease((u - 0.02f) / 0.16f)) * (1.f - powf(u, 1.55f)), 0.f); }
static float partisan_thick(const void *of, float u) { (void)of; return mix(0.0062f, 0.0014f, powf(u, 1.3f)); }
static V2 between(const void *of, float u, float v) { const Head *h = of; return arm_between(&h->held, &h->edge, &h->lo, &h->hi, u, v); }
static float wing_half(const void *of, float u, float v) { (void)of; (void)v; return mix(0.0042f, 0.0016f, u); }
// ---- the axe, or the bill's hooked blade; and the point over it
static float axe_half(const void *of, float u, float v) {
    const Head *h = of; float q = h->q, x = X(between(h, u, v)), k = withinf((x - q) / h->wide, 0.f, 1.f);
    // Drawn out of the socket: as thick as that where it leaves it.
    float root = q * 0.72f * powf(1.f - withinf((x - q * 0.55f) / (q * 1.5f), 0.f, 1.f), 2.2f);
    return leastf(root + (h->bill ? mix(0.0058f, 0.0024f, u) : mix(0.0092f, 0.0030f, 1.f - powf(1.f - k, 2.6f))), q * 0.95f);
}
static V2 point_mid(const void *of, float u) { const Head *h = of; return v2(0.f, h->from + h->long_ * u); }
static float point_side(const void *of, float u) { const Head *h = of; return h->w * leaf(u, 0.72f, 0.16f, 1.35f); }
static float point_thick(const void *of, float u) { (void)of; return mix(0.0105f, 0.0012f, powf(u, 1.2f)); }

enum { HALBERD, POLEAXE, BILL, GLAIVE, PARTISAN };
static void headed(const RArm *a, ArmMake *o, Head *h, int kind, int fine, float foot, float sock, float spike) {
    Mem *m = o->m; float q = h->q, w = h->wide, blade = h->blade, c = foot + sock * 0.52f, e = sock * 0.42f, x0 = q * 0.4f; bool pol = kind == POLEAXE, bill = h->bill = kind == BILL; ArmBody *b;
    #define S(t, x, y) ((ArmStop){t, v2(x, y)})
    h->held = WAY(v2(x0, c - e), v2(x0, c + e));
    if (kind == HALBERD) {
        h->lo = STOPS(S(0.f, x0, c - e), S(0.16f, q * 1.3f, c - e), S(0.45f, w * 0.42f, c - e * 1.05f), S(0.75f, w * 0.70f, c - blade * 0.30f), S(1.f, w * 0.86f, c - blade * 0.50f));
        h->hi = STOPS(S(0.f, x0, c + e), S(0.16f, q * 1.3f, c + e), S(0.45f, w * 0.42f, c + e * 0.98f), S(0.75f, w * 0.72f, c + blade * 0.26f), S(1.f, w * 1.02f, c + blade * 0.50f));
        h->edge = WAY(v2(w * 0.86f, c - blade * 0.50f), v2(w * 0.87f, c - blade * 0.22f), v2(w * 0.90f, c + blade * 0.06f), v2(w * 0.955f, c + blade * 0.30f), v2(w * 1.02f, c + blade * 0.50f));
    } else if (pol) {
        h->lo = STOPS(S(0.f, x0, c - e), S(0.16f, q * 1.3f, c - e * 0.96f), S(0.50f, w * 0.46f, c - e * 0.72f), S(0.78f, w * 0.74f, c - blade * 0.26f), S(1.f, w * 0.92f, c - blade * 0.50f));
        h->hi = STOPS(S(0.f, x0, c + e), S(0.16f, q * 1.3f, c + e * 0.96f), S(0.50f, w * 0.46f, c + e * 0.72f), S(0.78f, w * 0.74f, c + blade * 0.26f), S(1.f, w * 0.92f, c + blade * 0.50f));
        h->edge = WAY(v2(w * 0.92f, c - blade * 0.50f), v2(w * 0.98f, c - blade * 0.22f), v2(w, c), v2(w * 0.98f, c + blade * 0.22f), v2(w * 0.92f, c + blade * 0.50f));
    } else {
        // A bill: a broad cutting blade whose top bends over into a hook.
        h->lo = STOPS(S(0.f, x0, c - e), S(0.14f, q * 1.3f, c - e), S(0.32f, w * 0.72f, c - e * 0.5f), S(0.58f, w * 0.92f, c + blade * 0.24f), S(0.82f, w * 1.16f, c + blade * 0.50f), S(1.f, w * 1.86f, c + blade * 0.50f));
        h->hi = STOPS(S(0.f, x0, c + e), S(0.14f, q * 0.9f, c + e * 1.2f), S(0.32f, w * 0.10f, c + blade * 0.26f), S(0.58f, w * 0.20f, c + blade * 0.52f), S(0.82f, w * 0.92f, c + blade * 0.70f), S(1.f, w * 1.88f, c + blade * 0.515f));
        h->edge = WAY(v2(w * 1.86f, c + blade * 0.50f), v2(w * 1.88f, c + blade * 0.515f));
    }
    #undef S
    arm_plate(&(ArmPlate){.at = between, .half = axe_half, .of = h, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 40, 8)), .vs = arm_steps(m, 0.f, 1.f, arm_many(a, 18, 4)),
        .sides = {NO_SIDE, bill ? NO_SIDE : SHARP(0.013f), bill ? SHARP(0.010f) : EASED(0.0012f), EASED(0.0012f)}, .has_room = fine == 2, .room = bill ? v2(0.16f, 0.90f) : v2(0.34f, 0.84f)}, arm_of(o, "Blade"), AS_IS);
    // ---- behind it: a hammer, or a beak
    if (pol) {
        // Out of the socket by a collar, a square neck, and a face as broad as that is.
        b = arm_of(o, "Steel");
        float f = 0.024f, row[10][2] = {{-q * 0.70f, 0.80f}, {-q - 0.0015f, 0.80f}, {-q - 0.0035f, 0.86f}, {-q - 0.0075f, 0.86f}, {-q - 0.0095f, 0.70f}, {-w * 0.42f, 0.66f}, {-w * 0.49f, 0.80f}, {-w * 0.54f, 1.f}, {-w * 0.635f, 1.f}, {-w * 0.66f, 0.90f}}, whole = row[0][0] - row[9][0];
        SWEEP(b, LINE(10, i, v3(row[i][0], 0.f, c)), AXIS_Y, k, BY_ANGLE, true, ({ float s = row[ROW_NEAR(row, 10, row[0][0] - k * whole)][1]; arm_boxed(m, f * s, f * s, f * 0.26f); }));
        FOR(V2, s, v2(1.f, 1.f), v2(-1.f, 1.f), v2(-1.f, -1.f), v2(1.f, -1.f)) arm_turned(b, v3(-w * 0.66f, X(s) * f * 0.44f, c + Y(s) * f * 0.44f), v3(-1.f, 0.f, 0.f), v3(0.f, 0.707f, 0.707f), THE(V2s, v2(f * 0.60f, -0.003f), v2(f * 0.60f, 0.f), v2(0.0006f, f * 0.62f)), 4, 1.f, ALL_HARD);
    } else {
        float t = bill ? w * 0.9f : w * 0.72f, zc = bill ? c + e * 0.10f : c + e * 0.18f, drop = bill ? -t * 0.10f : t * 0.42f, hh = bill ? 0.017f : e * 0.62f; size_t n = arm_many(a, 14, 5);
        // As thick as the socket where it leaves it.
        SWEEP(arm_of(o, "Blade"), LINE(n + 1, i, ({ float x = (float)i / (float)n; v3(-x0 - t * x, 0.f, zc - drop * powf(x, 2.2f)); })), AXIS_Y, k, BY_ANGLE, true, ({
            float g = mostf(1.f - powf(k, 1.25f), 0.004f), root = sq(1.f - leastf(k * t / (q * 1.7f), 1.f)), x = 0.0068f * g + q * 0.58f * root, y = hh * g * (1.f + 0.12f * root); arm_ridged(m, V2S(v2(x, 0.f), v2(0.f, y), v2(-x, 0.f), v2(0.f, -y)), 0.0009f); }));
    }
    // ---- the point over it
    if (spike > 0.02f) {
        h->from = h->z0 - 0.012f; h->long_ = h->tip - h->from; h->w = pol ? 0.0125f : 0.0165f;
        arm_leaf(&(ArmLeaf){.mid = point_mid, .left = point_side, .right = point_side, .thick = point_thick, .of = h, .level = true, .ground = 0.0035f, .hollow = 0.35f, .us = arm_along(m, arm_many(a, 20, 7)), .kin = 4}, arm_of(o, "Blade"), 3);
    }
    size_t n = arm_many(a, 48, 10);
    arm_turned(arm_of(o, "Steel"), v3(0.f, 0.f, foot + sock * 0.94f), AXIS_Z, AXIS_X, THE(V2s, v2(q + 0.0002f, -0.003f), v2(q + 0.0030f, -0.002f), v2(q + 0.0036f, 0.001f), v2(q + 0.0020f, 0.004f), v2(q * 0.80f, 0.010f), v2(q * 0.70f, 0.014f)), n, 0.94f, BY_ANGLE);
    if (fine > 0) FOR(float, z, foot + 0.004f, foot + sock * 0.94f) arm_turned(arm_of(o, "Brass"), v3(0.f, 0.f, z - 0.003f), AXIS_Z, AXIS_X, THE(V2s, v2(q, -0.001f), v2(q + 0.0042f, 0.f), v2(q + 0.0056f, 0.003f), v2(q + 0.0042f, 0.006f), v2(q, 0.007f)), n, 0.94f, SOFT(0));
    SIDES(s) {
        if (fine == 2) haft_set(o, a, v3(0.f, s * q * 0.96f, c), v3(0.f, s, 0.f), 0.0072f, 0.010f);
        else FOR(float, dz, -0.5f, 0.5f) arm_dome(arm_of(o, fine == 0 ? "Iron" : "Brass"), v3(0.f, s * q * 0.93f, c + dz * e), v3(0.f, s, 0.f), 0.0046f, 0.0032f, arm_many(a, 14, 6));
    }
}

static void halberd(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), blade = arm_n(a, "blade"), broad = arm_n(a, "wide"), spike = arm_n(a, "spike"); int kind = WHICH(a->kind, "halberd", "poleaxe", "bill", "glaive", "partisan"), fine = arm_fine(a);
    bool blades = kind >= GLAIVE; float low = -length * 0.44f, tip = low + length, reach = blades ? blade : blade * 0.62f + spike, sock = blades ? 0.13f : 0.10f, z0 = tip - reach, foot = z0 - sock, down = fine == 0 ? 0.20f : 0.30f;
    Haft h = pole(m, a, low, blades ? foot + sock * 0.22f : z0 - 0.01f, foot - down - 0.04f);
    haft_draw(&h, a, o);
    haft_foot(&h, a, o, IS(arm_w(a, "foot"), "spike") ? 0.09f : 0.f);
    float neck = h.rx * 0.78f, q = h.rx + 0.0025f; Floats us = arm_along(m, arm_many(a, 30, 9)); size_t n5 = arm_many(a, 5, 3); Head w = {.z0 = z0, .blade = blade, .wide = broad, .neck = neck, .q = q, .w = broad / 2.f, .tip = tip};
    if (blades) {
        float r = leastf(neck, broad * 0.45f);
        socket(o, a, &h, foot, sock, r);
        neck_at(arm_of(o, "Steel"), z0, r, blade * 0.20f, kind == GLAIVE ? 0.0054f : 0.0060f, arm_many(a, 28, 10));
    } else      // a square block that holds the axe, the beak and the point
        arm_turned(arm_of(o, "Steel"), v3(0.f, 0.f, foot), AXIS_Z, AXIS_X, THE(V2s, v2(q - 0.002f, 0.f), v2(q + 0.0012f, 0.0006f), v2(q + 0.0020f, 0.004f), v2(q + 0.0008f, 0.008f), v2(q, 0.010f), v2(q, sock * 0.96f)), arm_many(a, 48, 10), 0.94f, BY_ANGLE);
    if (kind == GLAIVE) {
        arm_leaf(&(ArmLeaf){.mid = glaive_mid, .left = glaive_left, .right = glaive_right, .thick = glaive_thick, .of = &w, .level = true, .ground = 0.011f, .hollow = 0.25f, .has_back = true, .back = 0.62f, .us = us, .has_room = fine == 2, .room = v2(0.14f, 0.66f), .leaf = 0.66f}, arm_of(o, "Blade"), n5);
        arm_plate(&(ArmPlate){.at = nib_at, .half = nib_half, .of = &w, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 16, 5)), .vs = arm_steps(m, 0.f, 1.f, 2), .sides = {NO_SIDE, SHARP(0.004f), SHARP(0.004f), SHARP(0.004f)}, .kin = 2}, arm_of(o, "Blade"), AS_IS);
    } else if (kind == PARTISAN) {
        arm_leaf(&(ArmLeaf){.mid = partisan_mid, .left = partisan_side, .right = partisan_side, .thick = partisan_thick, .of = &w, .level = true, .ground = 0.0075f, .hollow = 0.6f, .us = us, .has_room = fine == 2, .room = v2(0.24f, 0.74f), .leaf = 0.70f}, arm_of(o, "Blade"), n5);
        float t = w.w;
        SIDES(s) {
            #define P(x, y) v2(s * t * (x), z0 + blade * (y))
            w.held = WAY(P(0.30f, 0.015f), P(0.30f, 0.155f));
            w.edge = WAY(P(1.24f, 0.250f), P(1.26f, 0.255f));
            w.lo = WAY(P(0.30f, 0.015f), P(0.85f, 0.045f), P(1.20f, 0.130f), P(1.24f, 0.250f));
            w.hi = WAY(P(0.30f, 0.155f), P(0.78f, 0.125f), P(1.06f, 0.165f), P(1.26f, 0.255f));
            #undef P
            arm_plate(&(ArmPlate){.at = between, .half = wing_half, .of = &w, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 26, 7)), .vs = arm_steps(m, 0.f, 1.f, arm_many(a, 4, 2)), .sides = {NO_SIDE, NO_SIDE, SHARP(0.0065f), SHARP(0.0065f)}, .kin = 2}, arm_of(o, "Blade"), AS_IS);
        }
    } else headed(a, o, &w, kind, fine, foot, sock, spike);
    Stem s = haft_stem(&h);
    haft_langets(o, &s, a, foot + 0.005f, foot - down, h.rx * 0.58f);
    if (fine > 0) haft_band(arm_of(o, "Brass"), &s, foot - down - 0.018f, a, fine);
    if (fine == 2) haft_tassel(o, &s, a, foot - 0.014f, 0.16f);
    arm_hands(o, true, -leastf(length * 0.30f, 0.48f));
    arm_point(o, "tip", ROOT, v3(0.f, 0.f, tip), NO_AXIS);
}
