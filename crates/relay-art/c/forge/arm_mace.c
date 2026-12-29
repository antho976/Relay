// src/forge/arms/mace.rs in C: what breaks what it does not cut. Maces and war hammers.
#include "forge/arm.h"

static void mace(const RArm *a, ArmMake *o);
static void hammer(const RArm *a, ArmMake *o);
const ArmTable arm_mace = {
    .weapon = "mace",
    .nums = {{"long", 0.25, 1.8}, {"head", 0.03, 0.2}, {"thick", 0.014, 0.06}, {"flanges", 4., 12.}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}},
    .sorts = (const ArmSort[]){
        {"flanged", {"gothic", "pernach"}, {0.64, 0.052, 0.024, 7.}, {"iron", "leather"}},
        {"morningstar", {"spiked"}, {0.70, 0.048, 0.031, 8.}, {"wood", "leather"}},
        {"ball", {"round", "knobbed"}, {0.60, 0.046, 0.028, 8.}, {"wood", "leather"}},
        {"club", {"studded", "cudgel"}, {0.78, 0.040, 0.034, 6.}, {"wood", "cord"}},
        {0}},
    .make = mace,
};
const ArmTable arm_hammer = {
    .weapon = "hammer",
    .nums = {{"long", 0.3, 2.3}, {"head", 0.05, 0.4}, {"face", 0.016, 0.16}, {"beak", 0., 0.3}, {"thick", 0.016, 0.06}},
    .words = {{"haft", arm_stuffs}, {"wrap", arm_wraps}, {"top", arm_tops}},
    .sorts = (const ArmSort[]){
        {"war", {"warhammer", "horseman"}, {0.68, 0.075, 0.036, 0.115, 0.027}, {"wood", "leather", "spike"}},
        {"maul", {"great", "sledge"}, {1.12, 0.230, 0.105, 0., 0.036}, {"wood", "leather", "cap"}},
        {"lucerne", {"pronged", "beak"}, {1.75, 0.078, 0.046, 0.135, 0.034}, {"wood", "none", "spike"}},
        {"mallet", {"wooden"}, {0.95, 0.250, 0.125, 0., 0.037}, {"wood", "cord", "none"}},
        {0}},
    .make = hammer,
};
/// Turned about the pole.
typedef struct { float s, c; } Round;
static V3 round_it(const void *of, V3 p) { const Round *r = of; return v3(X(p) * r->c - Y(p) * r->s, X(p) * r->s + Y(p) * r->c, Z(p)); }
/// A pyramid that stands on a face, its foot let in, hollow a little on its way to the point.
static void pyramid(ArmBody *b, V3 at, V3 out, V3 side, float r, float high, size_t n) {
    arm_turned(b, at, out, side, THE(V2s, v2(r, -r * 0.5f), v2(r, 0.f), v2(r * 0.76f, high * 0.24f), v2(r * 0.42f, high * 0.62f), v2(r * 0.09f, high * 0.95f), v2(0.f, high)), n, 1.f, ALL_HARD);
}

typedef struct { bool club, block; float low, length, thick, r, core, z0, z1; } Head;
static float share_at(const Head *w, float z) { return withinf((z - w->low) / w->length, 0.f, 1.f); }
static float mace_swell(const void *of, float z) {
    const Head *w = of; float k = share_at(w, z);
    if (!w->club) return 1.f + 0.12f * (1.f - ease(k / 0.05f)) - 0.08f * sinf(FPI * k);
    return mix(1.10f - 0.18f * ease(k / 0.12f), w->r / (w->thick * 0.52f), ease((k - 0.22f) / 0.62f)) * (1.f + ease((k - 0.25f) / 0.2f) * (0.028f * sinf(k * 31.f) + 0.020f * sinf(k * 53.f + 1.f)));
}
static V2 mace_mid(const void *of, float z) { const Head *w = of; if (!w->club) return v2(0.f, 0.f); float k = share_at(w, z); return v2(0.007f * sinf(k * 7.f) * k, 0.005f * sinf(k * 5.f + 1.f) * k); }
static V2 flange_at(const void *of, float u, float v) {
    // Out in a hollow to a shoulder, a point, and back.
    const Head *w = of; float d = fabsf(v - 0.52f) / 0.5f, peak = 1.f - 0.52f * powf(d, 0.72f) - 0.10f * sinf(FPI * leastf(d * 1.5f, 1.f)), out = w->core + (w->r - w->core) * withinf(peak, 0.08f, 1.f);
    return v2(mix(w->core * 0.8f, out, u), mix(w->z0, w->z1, 0.5f + (v - 0.5f) * mix(1.f, 0.94f, u)));
}
static float flange_half(const void *of, float u, float v) { const Head *w = of; (void)v; return mix(0.0058f, 0.0032f, powf(u, 0.6f)) * mostf(w->r / 0.052f, 0.6f); }

static void flanged(const RArm *a, ArmMake *o, Head *w, float q, float foot, float tall, size_t n, int fine) {
    Mem *m = o->m; float core = w->core = q * 1.16f, r = w->r; ArmBody *b = arm_of(o, "Steel"); V3 at = v3(0.f, 0.f, foot);
    arm_turned(b, at, AXIS_Z, AXIS_X, THE(V2s, v2(q * 0.98f, -0.016f), v2(core * 1.02f, -0.015f), v2(core * 1.16f, -0.011f), v2(core * 1.02f, -0.006f), v2(core, -0.004f), v2(core, 0.004f), v2(core * 1.22f, 0.007f), v2(core * 1.22f, 0.011f), v2(core, 0.014f), v2(core, tall - 0.010f), v2(core * 1.22f, tall - 0.007f), v2(core * 1.22f, tall - 0.002f), v2(core * 0.94f, tall + 0.002f)), n, 1.f, BY_ANGLE);
    // What it ends in.
    V2s k = V2S(v2(0.92f, -0.0006f), v2(0.62f, 0.004f), v2(0.56f, 0.007f), v2(0.80f, 0.011f), v2(0.92f, 0.016f), v2(0.78f, 0.021f), v2(0.40f, 0.0245f), v2(0.f, 0.0255f));
    arm_turned(arm_of(o, fine == 2 ? "Brass" : "Steel"), at, AXIS_Z, AXIS_X, EACH_OF(V2s, p, k, v2(X(p) * core, tall + 0.002f + Y(p) * core / 0.0155f)), n, 1.f, BY_ANGLE);
    size_t many = spot(roundf(arm_n(a, "flanges")));
    w->z0 = foot + 0.012f; w->z1 = foot + tall - 0.008f;
    // One of its places down is its point, and they lie closer toward it, where it turns: between two of even ones the point was cut off.
    size_t down = arm_many(a, 24, 6) / 2; Floats vs = FLOATS(2 * down + 1, i, ({ float x = (float)i / (float)down - 1.f; 0.52f + (x < 0.f ? -0.52f : 0.48f) * powf(fabsf(x), 1.4f); }));
    ArmPlate p = {.at = flange_at, .half = flange_half, .of = w, .us = arm_steps(m, 0.f, 1.f, arm_many(a, 6, 2)), .vs = vs, .sides = {NO_SIDE, {true, (r - core) * 0.40f, 0.0006f}, EASED(0.0014f), EASED(0.0014f)}};
    for (size_t i = 0; i < many; i++) { float g = (float)i / (float)many * FTAU; Round t = {sinf(g), cosf(g)}; arm_plate(&p, b, (ArmTo){round_it, &t}); }
    // Beads down between them.
    if (fine == 2) for (size_t i = 0; i < many; i++) {
        float g = ((float)i + 0.5f) / (float)many * FTAU, s = sinf(g), c = cosf(g);
        for (int j = 0; j < 5; j++) arm_dome(arm_of(o, "Brass"), v3(c * core * 0.99f, s * core * 0.99f, foot + tall * (0.20f + 0.15f * (float)j)), v3(c, s, 0.f), 0.0028f, 0.0024f, 7);
    }
}

static void club(const RArm *a, ArmMake *o, const Stem *s, float foot, float tall, float high, size_t n, int fine, const char *trim) {
    // Where its branches were: knots that stand out of it.
    Mem *m = o->m;
    FOR(V2, k, v2(0.20f, 0.7f), v2(0.50f, 5.0f), v2(0.70f, 2.6f)) {
        float z = foot + tall * X(k), t = Y(k), g = 0.0125f + 0.004f * sinf(t * 3.f); V3 p = stem_at(s, z, t, -0.004f), q = stem_at(s, z, t, 0.01f);
        arm_turned(arm_of(o, "Wood"), p, unit(sub(q, p)), AXIS_Z, THE(V2s, v2(g * 2.1f, 0.f), v2(g * 1.7f, 0.0026f), v2(g * 1.2f, 0.0050f), v2(g * 0.7f, 0.0062f), v2(g * 0.4f, 0.0055f), v2(0.f, 0.0049f)), arm_many(a, 20, 7), 0.62f, SOFT(0));
    }
    ArmBody *b = arm_of(o, trim); Floats zs = fine == 0 ? KEPT(Floats, foot + tall * 0.42f, foot + tall * 0.86f) : KEPT(Floats, foot + tall * 0.30f, foot + tall * 0.58f, foot + tall * 0.88f), ends = KEPT(Floats, foot + tall * 0.12f);
    for (size_t i = 0; i < zs.n; i++) stem_sleeve(s, b, zs.p[i] - 0.011f, zs.p[i] + 0.011f, 0.0022f, n);
    ArmBody *f = arm_of(o, fine == 2 ? "Steel" : "Iron"); size_t many = spot(roundf(arm_n(a, "flanges"))), rows = zs.n + 1;
    APPEND(ends, zs);
    PUSH(m, ends, high + 0.006f);
    for (size_t k = 0; k < rows; k++) {
        float z = (ends.p[k] + ends.p[k + 1]) / 2.f;
        if (ends.p[k + 1] - ends.p[k] < 0.04f || k + 1 == rows) continue;
        for (size_t i = 0; i < many; i++) {
            float t = ((float)i + 0.5f * (float)(k % 2)) / (float)many * FTAU; V3 p = stem_at(s, z, t, 0.f), out = unit(sub(stem_at(s, z, t, 0.01f), p));
            if (fine == 0) { arm_dome(f, p, out, 0.0062f, 0.0046f, arm_many(a, 10, 6)); continue; }
            arm_turned(f, p, out, AXIS_Z, THE(V2s, v2(0.0088f, -0.001f), v2(0.0088f, 0.0012f), v2(0.0070f, 0.0026f)), arm_many(a, 14, 8), 1.f, BY_ANGLE);
            pyramid(f, add(p, mul(out, 0.0022f)), out, AXIS_Z, 0.0062f, fine == 2 ? 0.026f : 0.017f, 4);
        }
    }
    for (size_t k = 0; k < zs.n; k++) for (int i = 0; i < 6; i++) { float t = ((float)i + 0.5f) / 6.f * FTAU; V3 p = stem_at(s, zs.p[k], t, 0.002f); arm_dome(arm_of(o, fine == 0 ? "Iron" : "Steel"), p, sub(stem_at(s, zs.p[k], t, 0.01f), p), 0.0030f, 0.0020f, 7); }
}

/// A ball on a collar, and what stands on it.
static void ball(const RArm *a, ArmMake *o, float q, float r, float c, size_t n, bool star, int fine, const char *trim) {
    Mem *m = o->m; ArmBody *b = arm_of(o, "Steel"); const char *set = fine == 2 ? "Brass" : "Steel"; float k = asinf(leastf(q * 1.15f / r, 0.9f)), zk = r - r * cosf(k); size_t steps = arm_many(a, 20, 8);
    V2s prof = V2S(v2(q * 0.98f, -0.026f), v2(q * 1.20f, -0.025f), v2(q * 1.30f, -0.021f), v2(q * 1.18f, -0.016f), v2(q * 1.12f, -0.012f));
    for (size_t i = 0; i <= steps; i++) { float t = k + (FPI - k) * (float)i / (float)steps; PUSH(m, prof, v2(r * sinf(t), r - r * cosf(t) - zk)); }
    LAST(prof).c[0] = 0.f;
    V3 mid = v3(0.f, 0.f, c);
    arm_turned(b, v3(0.f, 0.f, c - r + zk), AXIS_Z, AXIS_X, prof, n, 1.f, BY_ANGLE);
    #define ROUND_BALL(up, t) v3(cosf(up) * cosf(t), cosf(up) * sinf(t), sinf(up))
    if (star) {
        // Rows of them that take turns, and one on top.
        FOR(V2, row, v2(-0.50f, 6.f), v2(0.f, 8.f), v2(0.50f, 6.f)) for (int i = 0; i < (int)Y(row); i++) {
            float t = ((float)i + 0.5f * (float)(row_i % 2)) / Y(row) * FTAU; V3 d = ROUND_BALL(X(row), t), p = add(mid, mul(d, r * 0.985f));
            arm_turned(arm_of(o, set), p, d, AXIS_Z, THE(V2s, v2(r * 0.29f, -r * 0.075f), v2(r * 0.29f, -r * 0.018f), v2(r * 0.265f, r * 0.030f), v2(r * 0.215f, r * 0.072f), v2(r * 0.17f, r * 0.090f)), arm_many(a, 24, 8), 1.f, SOFT(0));
            pyramid(b, add(p, mul(d, r * 0.06f)), d, AXIS_Z, r * 0.215f, r * 0.80f, fine == 0 ? 6 : 4);
        }
        arm_turned(arm_of(o, set), v3(0.f, 0.f, c + r * 0.985f), AXIS_Z, AXIS_X, THE(V2s, v2(r * 0.36f, -r * 0.09f), v2(r * 0.36f, -r * 0.02f), v2(r * 0.32f, r * 0.04f), v2(r * 0.26f, r * 0.085f), v2(r * 0.20f, r * 0.10f)), arm_many(a, 28, 8), 1.f, SOFT(0));
        pyramid(b, v3(0.f, 0.f, c + r * 1.02f), AXIS_Z, AXIS_X, r * 0.22f, r * 1.35f, fine == 0 ? 6 : 4);
        return;
    }
    // Lobes in relief, and knobs where they cross.
    size_t many = spot(roundf(arm_n(a, "flanges")));
    FOR(V2, row, v2(0.f, 0.f), v2(0.72f, 0.5f), v2(-0.72f, 0.5f)) for (size_t i = 0; i < many; i++) {
        float t = ((float)i + Y(row)) / (float)many * FTAU, g = r * (X(row) == 0.f ? 0.27f : 0.21f); V3 d = ROUND_BALL(X(row), t), p = add(mid, mul(d, r * 0.98f));
        if (fine == 0) { pyramid(b, p, d, AXIS_Z, g, g * 0.80f, 4); continue; }
        float sag = r - sqrtf(mostf(r * r - sq(g * 1.16f), 0.f));
        arm_turned(arm_of(o, set), p, d, AXIS_Z, THE(V2s, v2(g * 1.16f, -sag - 0.002f), v2(g * 1.17f, -sag * 0.75f + 0.0012f), v2(g * 1.08f, -sag * 0.4f + 0.0026f), v2(g * 0.94f, 0.0034f), v2(g * 0.80f, 0.0030f)), arm_many(a, 28, 8), 1.f, SOFT(0));
        pyramid(b, add(p, mul(d, 0.0016f)), d, AXIS_Z, g * 0.82f, g * 0.95f, 4);
    }
    // Ribs from its collar to its crown, between the studs of its middle row.
    if (fine > 0) { ArmBody *s = arm_of(o, set); for (size_t i = 0; i < many; i++) { float t = ((float)i + 0.5f) / (float)many * FTAU; ROD(s, EACH_OF(V3s, u, arm_steps(m, -1.30f, 1.30f, arm_many(a, 18, 7)), add(mid, mul(ROUND_BALL(u, t), r * 1.004f))), 6, k, r * 0.045f); } }
    #undef ROUND_BALL
    arm_turned(arm_of(o, fine == 0 ? "Steel" : trim), v3(0.f, 0.f, c + r * 0.975f), AXIS_Z, AXIS_X, haft_knob(m, r * 0.22f, r * 0.62f), arm_many(a, 44, 8), 1.f, BY_ANGLE);
}

static void mace(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), thick = arm_n(a, "thick"), r = arm_n(a, "head"); int kind = WHICH(a->kind, "flanged", "club", "morningstar"), fine = arm_fine(a); bool clubbed = kind == 1;
    float low = -length * 0.15f, high = low + length, tall = kind == 0 ? r * 2.3f : clubbed ? length * 0.42f : r * 1.9f, foot = high - tall - (clubbed ? 0.f : 0.012f), banded = kind == 0 ? 0.03f : length * 0.15f + 0.030f;
    Head w = {.club = clubbed, .low = low, .length = length, .thick = thick, .r = r}; Haft h = arm_haft(a, low, clubbed ? high : foot + tall * 0.9f, thick);
    h.swell = mace_swell; h.swell_of = &w; h.mid = (ArmLine){mace_mid, &w}; h.dome = clubbed ? 0.034f : 0.f;
    if (!IS(h.wrap, "none")) h.hold = V2S(v2(-0.055f, 0.075f));
    h.head = foot - (clubbed || fine == 0 ? 0.f : fine == 1 ? 0.05f : banded - 0.017f);
    haft_draw(&h, a, o);
    haft_foot(&h, a, o, 0.f);
    size_t n = arm_many(a, 56, 12); const char *trim = fine == 0 ? "Iron" : "Brass"; float q = h.rx, c = foot + tall * 0.5f; Stem s = haft_stem(&h);
    // A thong from a hole over the foot would hang here: a ring keeps the hand from sliding.
    if (!clubbed) { if (fine > 0) haft_band(arm_of(o, trim), &s, 0.105f, a, fine); else stem_bead(&s, arm_of(o, "Iron"), 0.095f, 0.0032f, n); }
    if (kind == 0) flanged(a, o, &w, q, foot, tall, n, fine);
    else if (clubbed) club(a, o, &s, foot, tall, high, n, fine, trim);
    else { ball(a, o, q, r, c, n, kind == 2, fine, trim); if (fine > 0) haft_langets(o, &s, a, c - r - 0.010f, c - r - 0.010f - length * 0.15f, q * 0.55f); }
    if (fine == 2 && !clubbed) haft_band(arm_of(o, "Brass"), &s, foot - banded, a, 2);
    arm_hands(o, length > 0.95f, -length * 0.12f);
    arm_point(o, "strike", ROOT, v3(r, 0.f, c), NO_AXIS);
}

static float hammer_swell(const void *of, float z) { const Head *w = of; float k = share_at(w, z); return 1.f + 0.12f * (1.f - ease(k / 0.05f)) - 0.06f * sinf(FPI * k); }
typedef struct { float x, y, z, c; } Row;                                   // where along x, half through, half up, corner
LIST(Row, RowList);
/// Sections along x, each step an edge by its angle.
static void body(ArmBody *b, RowList rows, float at) {
    Mem *m = b->m; Floats far = {0}; float s = 0.f; PUSH(m, far, 0.f);
    for (size_t i = 1; i < rows.n; i++) { s += fabsf(rows.p[i].x - rows.p[i - 1].x); PUSH(m, far, s); }
    float whole = s;
    SWEEP(b, EACH_OF(V3s, r, rows, v3(r.x, 0.f, at)), AXIS_Y, k, BY_ANGLE, true, ({
        size_t is = 0;
        for (size_t i = 1; i < far.n; i++) if (rank(fabsf(far.p[i] / whole - k)) < rank(fabsf(far.p[is] / whole - k))) is = i;
        arm_boxed(m, rows.p[is].y, rows.p[is].z, rows.p[is].c); }));
}
#define BODY(b, ...) body(b, THE(RowList, __VA_ARGS__), at)
#define EVEN(x, y, c) {x, y, y, c}

typedef struct { float sx, x0, x1, hz, at, s, f; } Plaque;
static V2 plaque_at(const void *of, float u, float v) { const Plaque *p = of; return v2(p->sx * mix(p->x0, p->x1, u), p->at + (v - 0.5f) * 2.f * p->hz); }
static float plaque_half(const void *of, float u, float v) { (void)of; (void)u; (void)v; return 0.0022f; }
static V3 plaque_to(const void *of, V3 p) { const Plaque *q = of; return v3(X(p), Y(p) + q->s * (q->f * 0.86f + 0.0012f), Z(p)); }

static void block(const RArm *a, ArmMake *o, float head, float f, float at, float rx, float ry, bool wood, int fine) {
    Mem *m = o->m; ArmBody *b = arm_of(o, wood ? "Block" : "Steel"); const char *trim = fine == 0 ? "Iron" : "Brass"; float l = head / 2.f, c = f * (wood ? 0.42f : 0.24f), e = 0.005f, w = f * 0.86f;
    // A barrel of wood, its ends beaten round; how thick it is there.
    #define BARREL(x) (f * (1.04f - 0.04f * sq((x) / l)))
    if (wood) {
        RowList r = KEPT(RowList, EVEN(-l, f - e * 2.2f, c), EVEN(-l + e * 0.5f, f - e * 0.9f, c));
        EACH(float, x, arm_steps(m, -l + e * 1.6f, l - e * 1.6f, 12)) PUSH(m, r, (Row)EVEN(x, BARREL(x), c));
        PUSH(m, r, (Row)EVEN(l - e * 0.5f, f - e * 0.9f, c)); PUSH(m, r, (Row)EVEN(l, f - e * 2.2f, c));
        body(b, r, at);
    } else  // two broad faces, a waist cut in between them and the eye
        BODY(b, EVEN(-l, f * 0.90f, c), EVEN(-l + f * 0.12f, f, c), EVEN(-l + f * 0.62f, f, c), EVEN(-l + f * 0.74f, w, c), EVEN(-l * 0.18f - f * 0.22f, w, c), EVEN(l * 0.18f + f * 0.22f, w, c), EVEN(l - f * 0.74f, w, c), EVEN(l - f * 0.62f, f, c), EVEN(l - f * 0.12f, f, c), EVEN(l, f * 0.90f, c));
    // Bands of iron or brass round it.
    float t = 0.0042f; Floats belts = {0};
    if (wood) belts = fine == 0 ? KEPT(Floats, -l * 0.74f, l * 0.74f) : KEPT(Floats, -l * 0.80f, -l * 0.34f, l * 0.34f, l * 0.80f);
    EACH(float, x, belts) {
        float g = BARREL(fabsf(x) - 0.014f);
        BODY(arm_of(o, trim), EVEN(x - 0.0142f, g - 0.003f, c), EVEN(x - 0.014f, g + t * 0.7f, c), EVEN(x - 0.0125f, g + t, c), EVEN(x + 0.0125f, g + t, c), EVEN(x + 0.014f, g + t * 0.7f, c), EVEN(x + 0.0142f, g - 0.003f, c));
        FOR(V2, s, v2(1.f, 0.f), v2(-1.f, 0.f), v2(0.f, 1.f), v2(0.f, -1.f)) FOR(float, d, -0.45f, 0.45f)
            arm_dome(arm_of(o, fine == 0 ? "Iron" : "Steel"), v3(x, X(s) * (g + t) + (X(s) == 0.f ? d * f : 0.f), at + Y(s) * (g + t) + (Y(s) == 0.f ? d * f : 0.f)), v3(0.f, X(s), Y(s)), 0.0052f, 0.0034f, arm_many(a, 10, 6));
    }
    #undef BARREL
    // Studs or stones on its cheeks.
    if (!wood && fine > 0) SIDES(s) {
        V3 out = v3(0.f, s, 0.f);
        arm_turned(arm_of(o, "Brass"), v3(0.f, s * w, at), out, AXIS_Z, THE(V2s, v2(f * 0.46f, -0.002f), v2(f * 0.46f, 0.0026f), v2(f * 0.41f, 0.0044f), v2(f * 0.33f, 0.0044f), v2(f * 0.30f, 0.0020f)), arm_many(a, 36, 14), 1.f, BY_ANGLE);
        if (fine == 2) arm_gem(arm_of(o, "Gem"), v3(0.f, s * (w + 0.0012f), at), out, v2(f * 0.29f, f * 0.29f), f * 0.20f, true);
        else arm_turned(arm_of(o, "Steel"), v3(0.f, s * w, at), out, AXIS_Z, THE(V2s, v2(f * 0.31f, 0.f), v2(f * 0.30f, 0.0024f), v2(f * 0.18f, 0.0052f), v2(0.f, 0.0062f)), arm_many(a, 28, 12), 1.f, SOFT(0));
        SIDES(sx) FOR(float, dz, 0.5f, -0.5f) arm_dome(arm_of(o, "Brass"), v3(sx * (l - f * 0.37f), s * f, at + dz * f * 0.62f), out, f * 0.055f, f * 0.035f, arm_many(a, 12, 6));
    }
    if (wood) SWEEP(arm_of(o, "Iron"), arm_line(m, v3(0.f, 0.f, at - f * 1.12f), v3(0.f, 0.f, at - f * 0.98f), 1), AXIS_Y, k, BY_ANGLE, true, arm_boxed(m, ry * 2.0f, rx * 2.0f, 0.004f));
    if (wood || fine < 2) return;
    // Plaques to engrave on its cheeks, and a brass line round each end.
    SIDES(s) SIDES(sx) {
        Plaque p = {sx, f * 0.50f, l - f * 0.80f, w * 0.66f, at, s, f}; ArmSide eased_ = EASED(0.0014f);
        arm_plate(&(ArmPlate){.at = plaque_at, .half = plaque_half, .of = &p, .us = arm_steps(m, 0.f, 1.f, 4), .vs = arm_steps(m, 0.f, 1.f, 4), .sides = {eased_, eased_, eased_, eased_}, .has_room = true, .room = v2(0.f, 1.f)}, arm_of(o, "Blade"), (ArmTo){plaque_to, &p});
    }
    FOR(float, x, -l + f * 0.37f, l - f * 0.37f) BODY(arm_of(o, "Brass"), EVEN(x - 0.010f, f * 1.00f, c), EVEN(x - 0.009f, f * 1.035f, c), EVEN(x + 0.009f, f * 1.035f, c), EVEN(x + 0.010f, f * 1.00f, c));
}

static void pick(const RArm *a, ArmMake *o, float head, float f, float at, float rx, float ry, bool lucerne, int fine) {
    // A square neck that spreads to its face, with a groove its band lies in.
    Mem *m = o->m; float eye = ry + 0.0058f, g = mostf(f * 0.60f, eye * 0.92f), c = f * 0.20f, x0 = rx + 0.0055f, beak = arm_n(a, "beak"); ArmBody *b = arm_of(o, "Steel");
    BODY(b, {-x0, eye * 0.90f, f * 0.92f, c}, {-x0 + 0.0015f, eye, f, c}, {x0 - 0.0015f, eye, f, c}, {x0, eye * 0.92f, f * 0.94f, c}, EVEN(x0 + 0.004f, g, g * 0.28f), EVEN(head * 0.60f, g * 0.96f, g * 0.28f), EVEN(head * 0.625f, g * 0.88f, g * 0.28f), EVEN(head * 0.70f, g * 0.88f, g * 0.30f), EVEN(head * 0.725f, g * 1.00f, g * 0.30f), EVEN(head * 0.80f, f * 0.98f, f * 0.24f), EVEN(head * 0.95f, f, f * 0.24f), EVEN(head, f * 0.90f, f * 0.24f));
    // Teeth that fill it; or four prongs that part from it, each to a chisel's edge.
    FOR(V2, s, v2(1.f, 1.f), v2(-1.f, 1.f), v2(-1.f, -1.f), v2(1.f, -1.f)) {
        if (lucerne) {
            float t = head * 0.66f;
            V3s l = EACH_OF(V3s, k, arm_steps(m, 0.f, 1.f, arm_many(a, 14, 5)), ({ float q = f * (0.50f + 0.30f * sinf(FPI * k * 0.62f)); v3(head * 0.82f + t * k, X(s) * q, at + Y(s) * q); }));
            SWEEP(b, l, AXIS_Y, k, BY_ANGLE, true, ({ float w = f * mix(0.50f, 0.30f, k) * (k > 0.72f ? 1.f - 0.45f * (k - 0.72f) / 0.28f : 1.f), thin = k > 0.72f ? mix(1.f, 0.10f, (k - 0.72f) / 0.28f) : 1.f; arm_boxed(m, w, w * thin, leastf(w * thin * 0.3f, w * 0.24f)); }));
        } else { float q = f * 0.455f; arm_turned(b, v3(head - 0.0004f, X(s) * q, at + Y(s) * q), AXIS_X, unit(v3(0.f, 1.f, 1.f)), THE(V2s, v2(q * 1.36f, -0.004f), v2(q * 1.36f, 0.f), v2(q * 0.16f, f * 0.62f), v2(0.f, f * 0.68f)), 4, 1.f, ALL_HARD); }
    }
    // Its beak: four-sided, bent a little down.
    if (beak > 0.01f) {
        size_t n = arm_many(a, 14, 5);
        SWEEP(b, LINE(n + 1, i, ({ float x = (float)i / (float)n; v3(-x0 * 0.7f - beak * x, 0.f, at + f * 0.10f - beak * 0.26f * powf(x, 2.1f)); })), AXIS_Y, k, BY_ANGLE, true, ({ float w = mostf(1.f - powf(k, 1.25f), 0.012f), p = eye * 0.80f * w, q = f * 0.80f * w; arm_ridged(m, V2S(v2(p, 0.f), v2(p * 0.2f, q), v2(-p * 0.2f, q), v2(-p, 0.f), v2(-p * 0.2f, -q), v2(p * 0.2f, -q)), 0.0009f); }));
        if (fine > 0) SWEEP(arm_of(o, "Brass"), V3S(v3(-x0 - 0.010f, 0.f, at + f * 0.10f), v3(-x0 - 0.003f, 0.f, at + f * 0.10f)), AXIS_Y, k, BY_ANGLE, true, arm_boxed(m, eye * 0.92f, f * 0.94f, f * 0.24f));
    }
    if (fine > 0) BODY(arm_of(o, "Brass"), EVEN(head * 0.626f, g * 0.86f, g * 0.28f), EVEN(head * 0.630f, g * 1.03f, g * 0.31f), EVEN(head * 0.640f, g * 1.09f, g * 0.33f), EVEN(head * 0.686f, g * 1.09f, g * 0.33f), EVEN(head * 0.696f, g * 1.03f, g * 0.31f), EVEN(head * 0.699f, g * 0.86f, g * 0.28f));
    if (fine == 2) SIDES(s) haft_set(o, a, v3(0.f, s * eye, at), v3(0.f, s, 0.f), f * 0.40f, 0.006f);
}

static void hammer(const RArm *a, ArmMake *o) {
    Mem *m = o->m; float length = arm_n(a, "long"), thick = arm_n(a, "thick"), head = arm_n(a, "head"), face = arm_n(a, "face") / 2.f; int kind = WHICH(a->kind, "maul", "mallet", "lucerne"), fine = arm_fine(a);
    bool two = length > 0.85f, blocky = kind == 0 || kind == 1; Text top = arm_w(a, "top"); const char *trim = fine == 0 ? "Iron" : "Brass";
    float low = two ? -length * 0.27f : -length * 0.17f, high = low + length, tall = blocky ? face : face * 1.05f, z_at = high - tall - (blocky ? 0.022f : 0.012f), down = length * (fine == 0 ? 0.13f : fine == 1 ? 0.19f : 0.22f);
    Head w = {.low = low, .length = length}; Haft h = arm_haft(a, low, IS(top, "none") ? high : z_at + tall * 0.6f, thick);
    h.swell = hammer_swell; h.swell_of = &w;
    if (!IS(h.wrap, "none")) h.hold = two ? V2S(v2(low + 0.05f, low + 0.05f + length * 0.14f), v2(-0.07f, length * 0.13f)) : V2S(v2(-0.055f, 0.080f));
    h.head = z_at - tall - (kind == 1 ? 0.f : leastf(down, 0.3f) - (fine == 2 ? 0.002f : 0.f));
    haft_draw(&h, a, o);
    haft_foot(&h, a, o, kind == 2 ? 0.09f : 0.f);
    float rx = h.rx * hammer_swell(&w, z_at), ry = h.ry * hammer_swell(&w, z_at); size_t n = arm_many(a, 48, 10);
    if (blocky) block(a, o, head, face, z_at, rx, ry, kind == 1, fine); else pick(a, o, head, face, z_at, rx, ry, kind == 2, fine);
    Stem s = haft_stem(&h);
    if (kind != 1) {
        haft_langets(o, &s, a, z_at - tall * 0.94f, z_at - tall * 0.94f - leastf(down, 0.30f), rx * 0.60f);
        if (fine == 2) haft_band(arm_of(o, "Brass"), &s, z_at - tall - leastf(down, 0.30f) - 0.016f, a, 2);
    }
    float z = blocky ? z_at + tall : z_at + face; V3 at = v3(0.f, 0.f, z);
    if (IS(top, "spike")) {
        ArmBody *b = arm_of(o, "Steel");
        arm_turned(b, at, AXIS_Z, AXIS_X, THE(V2s, v2(rx * 1.18f, -0.002f), v2(rx * 1.24f, 0.002f), v2(rx * 1.10f, 0.006f), v2(rx * 0.74f, 0.011f), v2(rx * 0.70f, 0.016f)), n, ry / rx, BY_ANGLE);
        arm_spike(b, arm_line(m, v3(0.f, 0.f, z + 0.012f), v3(0.f, 0.f, z + 0.012f + (kind == 2 ? 0.24f : 0.085f)), 12), AXIS_X, v2(rx * 0.66f, ry * 0.72f), 0.15f);
    } else if (IS(top, "cap")) {
        float r = rx * 1.35f;
        arm_turned(arm_of(o, trim), at, AXIS_Z, AXIS_X, THE(V2s, v2(r * 1.12f, -0.004f), v2(r * 1.18f, 0.003f), v2(r, 0.008f), v2(r * 0.9f, 0.013f), v2(r * 0.95f, 0.018f), v2(r * 0.62f, 0.025f), v2(0.f, 0.028f)), n, 0.9f, BY_ANGLE);
        if (fine == 2) arm_gem(arm_of(o, "Gem"), v3(0.f, 0.f, z + 0.0265f), AXIS_Z, v2(r * 0.42f, r * 0.42f), r * 0.34f, true);
    }
    arm_hands(o, two, low + 0.05f + length * 0.07f);
    arm_point(o, "strike", ROOT, v3(blocky ? head / 2.f : head, 0.f, z_at), NO_AXIS);
}
