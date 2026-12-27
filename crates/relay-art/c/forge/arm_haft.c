// src/forge/arms/haft.rs in C: hafts, and what goes on them. Wraps, collars, langets, a cap at the foot.
#include "forge/arm.h"

const char *const arm_stuffs[] = {"wood", "iron", NULL}, *const arm_wraps[] = {"leather", "cord", "wire", "none", NULL};

Haft arm_haft(const RArm *a, float low, float high, float thick) {
    return (Haft){.low = low, .high = high, .rx = thick * 0.56f, .ry = thick * 0.46f, .stuff = arm_w(a, "haft"), .wrap = arm_w(a, "wrap"), .head = high};
}
static V2 half_of(const void *of, float z) {
    const Haft *h = of; float over = h->dome > 0.f ? withinf((z - h->high + h->dome) / h->dome, 0.f, 1.f) : 0.f, k = (h->swell ? h->swell(h->swell_of, z) : 1.f) * powf(mostf(1.f - powf(over, 2.4f), 0.f), 0.5f);
    return v2(h->rx * k, h->ry * k);
}
Stem haft_stem(const Haft *h) { return (Stem){h->mid, {half_of, h}, 0.92f}; }

static const char *trim_of(int fine) { return fine == 0 ? "Iron" : "Brass"; }
/// Without those between two heights, or at and past one.
static void without(Floats *l, float a, float b) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] < a || l->p[i] > b) l->p[n++] = l->p[i]; l->n = n; }
static float whole_of(const RArm *a, float x, size_t least) { return (float)arm_many(a, spot(x), least); }

/// All of it: the pole, what is wound on it, its bands and its foot.
void haft_draw(const Haft *h, const RArm *a, ArmMake *o) {
    Mem *m = o->m; int fine = arm_fine(a); size_t n = arm_many(a, fine == 2 ? 40 : 20, 8); bool wire = IS(h->wrap, "wire"); const char *trim = trim_of(fine);
    // Between what is wound and what is under the head there is room to carve.
    float top = h->low;
    for (size_t i = 0; i < h->hold.n; i++) top = mostf(top, Y(h->hold.p[i]));
    float f0 = top + 0.045f, f1 = h->head - 0.05f, p0 = 0.f, p1 = 0.f; bool carved = fine == 2 && f1 - f0 > 0.08f;
    if (carved) { p0 = f1 - f0 > 0.75f ? f1 - 0.42f : f0; p1 = f1; }
    Floats zs = arm_steps(m, h->low, h->high, (size_t)whole_of(a, (h->high - h->low) / 0.035f, 6));
    if (h->dome > 0.f) {
        size_t k = 0;
        for (size_t i = 0; i < zs.n; i++) if (zs.p[i] < h->high - h->dome - 0.002f) zs.p[k++] = zs.p[i];
        zs.n = k;
        for (int i = 0; i <= 8; i++) PUSH(m, zs, h->high - h->dome + h->dome * sinf(FPI / 2.f * (float)i / 8.f) * 0.9995f);
    }
    if (carved) { without(&zs, p0 - 0.004f, p1 + 0.004f); APPEND(zs, arm_steps(m, p0, p1, (size_t)whole_of(a, (p1 - p0) / 0.0062f, 10))); loft_sort(zs); }
    float turn = FTAU / 0.085f; Stem s = haft_stem(h); ArmBody *w = arm_of(o, IS(h->stuff, "iron") ? "Iron" : "Wood");
    w->held = 0.f;
    STEM(&s, w, zs, n, z, t, ({
        float l = 0.f;
        if (carved && !(z < p0) && !(z > p1)) {
            // Five rounded strands that go up round it, a groove between two.
            float k = ease((z - p0) / 0.018f) * ease((p1 - z) / 0.018f), x = euclid(t * 5.f / FTAU + z * turn / FTAU * 2.f, 1.f);
            l = -0.0040f * k * (1.f - powf(mostf(sinf(FPI * x), 0.f), 0.62f)) + 0.0011f * k;
        }
        l; }));
    EACH(V2, q, h->hold) {
        if (IS(h->wrap, "none")) continue;
        ArmBody *g = arm_of(o, wire ? "Wire" : "Grip"); float length = Y(q) - X(q);
        g->held = 0.75f;
        stem_grip(&s, g, q, h->wrap, arm_d(a));
        if (wire) stem_collar(&s, arm_of(o, "Grip"), X(q), THE(V2s, v2(-0.0002f, 0.f), v2(0.0003f, 0.002f), v2(0.0003f, length - 0.002f), v2(-0.0002f, length)), n, SOFT(3));
        // What keeps its ends: a turn of thong, a ring, a ring with pearls.
        for (int e = 0; e < 2; e++) {
            float z = q.c[e], up = e ? 1.f : -1.f;
            if (fine == 0) { ArmBody *c = arm_of(o, "Grip"); for (int k = 0; k < 2; k++) stem_bead(&s, c, z + up * (0.0008f - (float)k * 0.0052f), 0.0028f, arm_many(a, 20, 8)); }
            else haft_band(arm_of(o, trim), &s, z, a, fine);
        }
    }
    if (carved) FOR(float, z, p0, p1) haft_band(arm_of(o, trim), &s, z, a, 1);
}

#define KINDS_ARE(...) (WHICH(a->kind, __VA_ARGS__) >= 0)
/// Its foot: a ferrule and a knob, a spike or only the end of the wood.
void haft_foot(const Haft *h, const RArm *a, ArmMake *o, float spike) {
    Mem *m = o->m; int fine = arm_fine(a); size_t n = arm_many(a, 44, 10); Stem s = haft_stem(h); float z = h->low; ArmBody *b = arm_of(o, trim_of(fine));
    b->held = 0.5f;
    V2 r = half_of(h, z), mid = arm_mid(&s, z); float flat = Y(r) / X(r), q = X(r); V3 at = v3(X(mid), Y(mid), z), down = v3(0.f, 0.f, -1.f);
    if (spike > 0.f) {
        stem_sleeve(&s, b, z - 0.001f, z + 0.05f, 0.0016f, n);
        b = arm_of(o, fine == 0 ? "Iron" : "Steel");
        b->held = 0.7f;
        q = q + 0.001f;
        arm_turned(b, at, down, AXIS_X, THE(V2s, v2(q, 0.f), v2(q * 1.05f, 0.003f), v2(q * 0.8f, 0.010f), v2(q * 0.62f, 0.014f), v2(q * 0.70f, 0.020f), v2(q * 0.55f, 0.020f + spike * 0.35f), v2(0.0006f, 0.020f + spike)), 8, flat, BY_ANGLE);
        return;
    }
    if (fine == 0) { stem_sleeve(&s, b, z + 0.004f, z + 0.026f, 0.0014f, n); return; }
    if (fine == 1) {
        stem_sleeve(&s, b, z - 0.001f, z + 0.028f, 0.0016f, n);
        arm_turned(b, at, down, AXIS_X, THE(V2s, v2(q * 1.10f, 0.f), v2(q * 1.16f, 0.0025f), v2(q * 1.02f, 0.007f), v2(q * 0.62f, 0.0115f), v2(0.f, 0.013f)), n, flat, BY_ANGLE);
        return;
    }
    stem_sleeve(&s, b, z - 0.001f, z + 0.034f, 0.0016f, n);
    stem_pearls(&s, b, z + 0.017f, 0.0019f, arm_many(a, 18, 8));
    // What it ends in is its own kind's: a knob with a stone, an acorn, an onion, a flat wheel.
    if (KINDS_ARE("hatchet", "flanged", "maul", "leaf", "glaive", "gnarled")) {
        arm_turned(b, at, down, AXIS_X, haft_knob(m, q * 0.86f, q * 1.85f), n, 0.94f, BY_ANGLE);
        arm_gem(arm_of(o, "Gem"), add(at, v3(0.f, 0.f, -q * 1.80f)), down, v2(q * 0.46f, q * 0.46f), q * 0.36f, true);
        return;
    }
    V2s p = KINDS_ARE("bearded", "morningstar", "war", "winged", "club") ? V2S(v2(1.04f, 0.f), v2(1.18f, 0.03f), v2(1.20f, 0.12f), v2(1.08f, 0.17f), v2(0.92f, 0.19f), v2(1.02f, 0.30f), v2(1.02f, 0.55f), v2(0.88f, 0.90f), v2(0.62f, 1.22f), v2(0.30f, 1.42f), v2(0.16f, 1.52f), v2(0.f, 1.55f))
        : KINDS_ARE("francisca", "broad", "ball", "javelin", "quarter") ? V2S(v2(1.02f, 0.f), v2(1.12f, 0.03f), v2(1.10f, 0.10f), v2(0.70f, 0.18f), v2(0.62f, 0.28f), v2(0.84f, 0.42f), v2(1.10f, 0.64f), v2(1.14f, 0.84f), v2(0.96f, 1.06f), v2(0.60f, 1.22f), v2(0.30f, 1.36f), v2(0.20f, 1.52f), v2(0.12f, 1.62f), v2(0.f, 1.64f))
        : V2S(v2(1.02f, 0.f), v2(1.12f, 0.03f), v2(1.10f, 0.10f), v2(0.82f, 0.17f), v2(0.80f, 0.24f), v2(1.10f, 0.32f), v2(1.34f, 0.46f), v2(1.38f, 0.58f), v2(1.30f, 0.72f), v2(1.02f, 0.84f), v2(0.70f, 0.90f), v2(0.62f, 0.98f), v2(0.36f, 1.10f), v2(0.f, 1.13f));
    arm_turned(b, at, down, AXIS_X, EACH_OF(V2s, x, p, v2(X(x) * q, Y(x) * q)), n, 0.94f, SOFT(0));
}

/// A turned knob from a neck `r` broad down to a flat end, `h` high.
V2s haft_knob(Mem *m, float r, float h) {
    V2s p = V2S(v2(1.f, 0.f), v2(1.12f, 0.03f), v2(1.12f, 0.08f), v2(0.86f, 0.13f), v2(0.72f, 0.20f), v2(0.80f, 0.27f), v2(1.10f, 0.36f), v2(1.30f, 0.50f), v2(1.34f, 0.62f), v2(1.22f, 0.76f), v2(0.98f, 0.86f), v2(0.74f, 0.91f), v2(0.74f, 0.97f), v2(0.62f, 1.f));
    for (size_t i = 0; i < p.n; i++) p.p[i] = v2(X(p.p[i]) * r, Y(p.p[i]) * h);
    return p;
}

/// A stone in a gold setting: its wall reaching `deep` under a place, so that it stands on whatever is there.
void haft_set(ArmMake *o, const RArm *a, V3 at, V3 out, float r, float deep) {
    arm_turned(arm_of(o, "Brass"), at, out, fabsf(Z(out)) < 0.9f ? AXIS_Z : AXIS_X, THE(V2s, v2(r * 1.44f, -deep), v2(r * 1.40f, r * 0.06f), v2(r * 1.30f, r * 0.22f), v2(r * 1.12f, r * 0.28f), v2(r * 0.98f, r * 0.20f), v2(r * 0.96f, r * 0.02f)), arm_many(a, 32, 14), 1.f, SOFT(0));
    arm_gem(arm_of(o, "Gem"), add(at, mul(unit(out), r * 0.10f)), out, v2(r, r), r * 0.52f, true);
}

/// A band round a haft: a ring between two lines, with pearls on a rich one.
void haft_band(ArmBody *b, const Stem *s, float z, const RArm *a, int fine) {
    size_t n = arm_many(a, 40, 10);
    b->held = 0.4f;
    stem_collar(s, b, z - 0.0055f, THE(V2s, v2(-0.0006f, 0.f), v2(0.0014f, 0.0002f), v2(0.0021f, 0.0012f), v2(0.0014f, 0.0023f), v2(0.0013f, 0.0030f), v2(0.0030f, 0.0040f), v2(0.0036f, 0.0055f), v2(0.0030f, 0.0070f), v2(0.0013f, 0.0080f), v2(0.0014f, 0.0087f), v2(0.0021f, 0.0098f), v2(0.0014f, 0.0108f), v2(-0.0006f, 0.0110f)), n, SOFT(0));
    if (fine == 2) SIDES(q) stem_pearls(s, b, z + q * 0.0086f, 0.0018f, arm_many(a, 18, 8));
}

/// A strap of steel down the side of a haft from a head, with a pointed end and its rivets, on both flats.
void haft_langets(ArmMake *o, const Stem *s, const RArm *a, float from, float to, float broad) {
    static const float Q[9] = {-1.f, -0.985f, -0.80f, -0.35f, 0.f, 0.35f, 0.80f, 0.985f, 1.f};
    Mem *m = o->m; const char *trim = trim_of(arm_fine(a)); float length = from - to, t = 0.0019f;
    SIDES(side) {
        ArmBody *b = arm_of(o, "Steel"); size_t many = arm_many(a, 26, 8);
        // A clean taper to a pointed end.
        float point = leastf(broad * 1.5f / length, 0.3f); Floats xs = arm_steps(m, 0.f, 1.f - point, many - 7);
        APPEND(xs, AFTER_FIRST(arm_steps(m, 1.f - point, 1.f, 7)));
        size_t n = xs.n - 1;
        Rows rows = ROWS(n + 1, i, ({
            float x = xs.p[i], z = from - length * x, w = broad * mix(1.18f, 0.84f, leastf(x, 1.f - point) / (1.f - point)) * (x > 1.f - point ? mostf(1.f - powf((x - 1.f + point) / point, 1.6f), 0.f) : 1.f), rx = X(arm_half(s, z));
            LINE(9, j, ({ float c = withinf(Q[j] * w / rx, -0.98f, 0.98f), lift = j == 0 || j == 8 ? -0.0008f : j == 1 || j == 7 ? t * 0.45f : t; stem_at(s, z, side * (FPI / 2.f + asinf(c)), lift * (i == n ? -0.4f : 1.f)); })); }));
        PATCH(b, rows, false, BY_ANGLE, FLATLY(v3(-side, 0.f, 0.f), AXIS_Z), p, v3(0.f, side, 0.f));
        size_t rivets = few(spot(length / 0.055f), 2, 5);
        for (size_t i = 0; i < rivets; i++) { float z = from - length * (0.12f + 0.70f * (float)i / (float)(rivets - 1)); arm_dome(arm_of(o, trim), stem_at(s, z, side * FPI / 2.f, t), v3(0.f, side, 0.f), 0.0034f, 0.0022f, arm_many(a, 12, 6)); }
    }
}

/// A tassel hung from a ring round the pole: threads that fall in locks, no two as long.
void haft_tassel(ArmMake *o, const Stem *s, const RArm *a, float z, float length) {
    Mem *m = o->m; size_t n = arm_many(a, 70, 16); V3 top = stem_at(s, z, 0.f, 0.f);
    PUSH(m, o->lies, (ArmLies){"Cloth", v3(0.f, 0.f, Z(top)), v3(0.f, 0.f, -1.f)});
    ArmBody *c = arm_of(o, "Cloth");
    stem_collar(s, c, z, THE(V2s, v2(-0.0004f, 0.f), v2(0.0034f, 0.001f), v2(0.0044f, 0.006f), v2(0.0034f, 0.011f), v2(-0.0004f, 0.012f)), arm_many(a, 28, 10), SOFT(0));
    for (size_t i = 0; i < n; i++) {
        #define ODD(k) ((float)((i * (k)) % 97) / 97.f)
        float t = (float)i / (float)n * FTAU, wild = ODD(7919), lean = ODD(31) - 0.5f, part = ODD(57), lock = (float)((i / 5) * 37 % 11) / 11.f - 0.5f, l = length * (0.66f + 0.36f * wild);
        #undef ODD
        V3 p = stem_at(s, z + 0.004f, t, 0.0012f + 0.0016f * part), out = unit(sub(stem_at(s, z + 0.004f, t, 0.012f), p)), side = v3(-Y(out), X(out), 0.f);
        V3s line = LINE(7, k, ({ float x = (float)k / 6.f, r = 0.0040f * sinf(FPI * leastf(x * 1.3f, 1.f)) + 0.009f * x * part + 0.0022f * sinf(x * 5.f + 6.f * wild) * x, w = 0.010f * lock * x * x + 0.004f * lean * x + 0.0018f * sinf(x * 7.f + 9.f * part) * x; add(add(add(p, mul(out, r)), mul(side, w)), v3(0.f, 0.f, -l * x)); }));
        ROD(c, line, 4, k, 0.00135f * (1.f - 0.55f * k));
    }
}
