// src/forge/works.rs in C: a lamp's burner with the knob that turns its wick, the guard of bars round its glass, the type bars of a
// typewriter, a turned column with its blocks, the handle a case is carried by.
#include "forge/in.h"
#include "forge/forge.h"

/// About `up`, from `at`, with a round no eye finds a corner in.
static void lathe(Loft *k, V3 at, V3 up, V2s prof) {
    float most_ = 0.f;
    for (size_t i = 0; i < prof.n; i++) most_ = mostf(most_, X(prof.p[i]));
    loft_turned(k, at, up, fabsf(X(up)) < 0.9f ? AXIS_X : AXIS_Y, prof, fit_steps(most_), 1.f, PLAIN);
}

/// A band with fine teeth round it, from `a` to `b` along `up`: a thumb turns it.
static void knurled(Loft *k, V3 at, V3 up, float r, float a, float b) {
    Mem *m = k->m;
    V3 x = unit(cross(up, fabsf(Z(up)) < 0.9f ? AXIS_Z : AXIS_X)), y = cross(up, x);
    size_t n = few(spot(FTAU * r / 0.0011f), 18, 72) * 4;
    static const float TOOTH[4] = {0.f, 0.3f, 1.f, 0.3f};
    float e = (b - a) * 0.12f; V2 at_[4] = {v2(0.93f, a), v2(1.f, a + e), v2(1.f, b - e), v2(0.93f, b)};
    loft_rings(k, ROWS(4, j, LINE(n, i, ({ float t = (float)i / (float)n * FTAU, s = sinf(t), c = cosf(t), q = X(at_[j]) * (r - TOOTH[i % 4] * leastf(r * 0.055f, 0.0005f)); add(at, add(mul(up, Y(at_[j])), add(mul(x, c * q), mul(y, s * q)))); }))), true, false, PLAIN);
}

/// A flat bar with its long side on edge.
#define FLAT_BAR(k, line, side, thick, t, ...) do { V3s flat_ = (line); V3 side_ = (side); BAND(k, flat_, LINE(flat_.n, f_, side_), thick, true, t, __VA_ARGS__); } while (0)

/// A rectangle with round corners, of as many points however small they are.
static V2s block(Mem *m, float w, float h, float r) {
    static const float WAY[4][2] = {{1.f, 1.f}, {-1.f, 1.f}, {-1.f, -1.f}, {1.f, -1.f}};
    return LINE2(28, k, ({ size_t q = k / 7, i = k % 7; float a = ((float)q + (float)i / 6.f) * FPI / 2.f, s = sinf(a), c = cosf(a); v2(WAY[q][0] * (w / 2.f - r) + c * r, WAY[q][1] * (h / 2.f - r) + s * r); }));
}

size_t works_mats(const RWorks *w, const char *const **out) {
    static const char *const BURNER[] = {"Brass", "Wick", "Flame"}, *const CAGE[] = {"Brass"}, *const TYPEBARS[] = {"Steel", "Bright", "Felt"}, *const COLUMN[] = {"Wood"}, *const GRIP[] = {"Steel", "Leather", "Thread"};
    switch (w->is) {
    case WORKS_BURNER: *out = BURNER; return 3;
    case WORKS_CAGE: *out = CAGE; return 1;
    case WORKS_TYPEBARS: *out = TYPEBARS; return 3;
    case WORKS_COLUMN: *out = COLUMN; return 1;
    default: *out = GRIP; return 3;
    }
}

/// It stands on a tank at z = 0: a screwed collar, the cup with its air holes, the dome with the slot, the wick a finger's breadth out of
/// it; the rod that turns the wick comes out to -Y through a gland that fits it, a small knob on its end.
static void burner(Loft o[3], float r, float flame, float knob) {
    Mem *m = o->m; Loft *brass = &o[0], *wick = &o[1], *fire = &o[2]; V3 up = AXIS_Z;
    #define P(...) EACH_OF(V2s, q, THE(V2s, __VA_ARGS__), v2(X(q) * r, Y(q) * r))
    // The collar soldered on the tank, its ring of teeth, the neck.
    lathe(brass, NO_AXIS, up, P(v2(0.92f, -0.04f), v2(0.92f, 0.03f), v2(0.86f, 0.07f), v2(0.78f, 0.08f), v2(0.78f, 0.12f)));
    knurled(brass, NO_AXIS, up, r * 0.80f, r * 0.10f, r * 0.24f);
    lathe(brass, NO_AXIS, up, P(v2(0.70f, 0.20f), v2(0.70f, 0.52f), v2(0.74f, 0.56f), v2(0.90f, 0.60f), v2(0.985f, 0.64f), v2(1.0f, 0.67f), v2(0.985f, 0.70f), v2(0.93f, 0.71f), v2(0.93f, 0.86f), v2(0.96f, 0.88f), v2(0.96f, 0.91f), v2(0.90f, 0.93f), v2(0.80f, 1.02f), v2(0.64f, 1.12f), v2(0.46f, 1.19f), v2(0.34f, 1.21f), v2(0.30f, 1.20f)));
    // Air comes in through a row of holes, each with a drawn lip.
    for (int i = 0; i < 20; i++) {
        float a = (float)i / 20.f * FTAU; V3 way = v3(cosf(a), sinf(a), 0.f);
        lathe(brass, add(mul(way, r * 0.925f), v3(0.f, 0.f, r * 0.785f)), way, P(v2(0.045f, 0.f), v2(0.045f, 0.016f), v2(0.036f, 0.020f), v2(0.028f, 0.012f), v2(0.020f, -0.004f), v2(0.f, -0.006f)));
    }
    #undef P
    // The flat tube the wick comes up in, and the wick: woven, its corners cut, charred at its end.
    #define TUBE(w, d, z) MOVED(q, block(m, (w) * r, (d) * r, (d) * r * 0.42f), v3(X(q), Y(q), (z) * r))
    loft_rings(brass, THE(Rows, TUBE(0.56f, 0.17f, 1.05f), TUBE(0.56f, 0.17f, 1.30f), TUBE(0.51f, 0.12f, 1.31f), TUBE(0.51f, 0.12f, 1.31f), TUBE(0.50f, 0.11f, 1.24f), TUBE(0.50f, 0.11f, 1.24f)), true, false, PLAIN);
    float high = r * 1.42f;
    Rows w = THE(Rows, TUBE(0.47f, 0.085f, 1.15f), TUBE(0.47f, 0.085f, 1.36f), MOVED(q, block(m, 0.44f * r, 0.07f * r, 0.03f * r), v3(X(q), Y(q), high - leastf(powi(X(q) / (0.22f * r), 4), 1.f) * r * 0.04f)));
    #undef TUBE
    loft_rings(wick, w, true, false, PLAIN);
    loft_cap(wick, w.p[2], up, PLAIN);
    // The rod, its gland: a boss on the neck, a six-sided nut, a ring.
    V3 way = TO_US, at = v3(0.f, 0.f, r * 0.36f); float rod = mostf(r * 0.055f, 0.0011f);
    lathe(brass, at, way, THE(V2s, v2(rod * 3.6f, r * 0.55f), v2(rod * 3.6f, r * 0.74f), v2(rod * 3.2f, r * 0.78f), v2(rod * 2.1f, r * 0.80f)));
    #define SIX(k, y) LINE(6, i, ({ float a = (float)i / 6.f * FTAU, s = sinf(a), c = cosf(a); v3(c * rod * (k), -(y), Z(at) + s * rod * (k)); }))
    Rows nut = THE(Rows, SIX(3.1f, r * 0.78f), SIX(3.1f, r * 0.90f), SIX(2.7f, r * 0.925f));
    #undef SIX
    loft_rings(brass, nut, true, false, HARD);
    loft_cap(brass, nut.p[2], way, HARD);
    lathe(brass, at, way, THE(V2s, v2(rod * 1.7f, r * 0.90f), v2(rod * 1.7f, r * 0.96f), v2(rod, r * 0.965f), v2(rod, knob)));
    float k = r * 0.27f, t = k * 0.52f;
    lathe(brass, at, way, THE(V2s, v2(rod * 1.7f, knob - t * 0.7f), v2(rod * 1.8f, knob), v2(k * 0.93f, knob + t * 0.02f)));
    knurled(brass, at, way, k, knob, knob + t);
    lathe(brass, at, way, THE(V2s, v2(k * 0.93f, knob + t * 0.99f), v2(k * 0.84f, knob + t * 1.02f), v2(k * 0.80f, knob + t * 0.94f), v2(k * 0.72f, knob + t * 1.02f), v2(k * 0.45f, knob + t * 1.20f), v2(k * 0.2f, knob + t * 1.27f), v2(0.f, knob + t * 1.28f)));
    // A flat flame: as broad as the wick at its foot, drawn to a point that no edge shows on.
    if (flame > 0.f) {
        Rows l = ROWS(31, j, ({
            float t = (float)j / 30.f, e = mostf(1.f - t, 0.f), broad = r * (0.23f * powf(e, 0.75f) + 0.10f * sinf(t * FPI) * e) + 0.0001f;
            float deep = r * (0.05f + 0.17f * mostf(sinf(t * FPI), 0.f) * powf(e, 0.4f)) * (1.f - powi(t, 6)) + 0.0001f;
            LINE(40, i, ({ float a = (float)i / 40.f * FTAU, s = sinf(a), c = cosf(a); v3(c * broad + sinf(t * 2.6f) * t * r * 0.03f, s * deep, high - r * 0.05f + t * flame); })); }));
        loft_rings(fire, l, true, false, SMOOTH);
        loft_cap(fire, l.p[0], v3(0.f, 0.f, -1.f), SMOOTH);
        loft_cap(fire, l.p[30], up, SMOOTH);
    }
}

static V3s round_at(Mem *m, float r, float z) { size_t n = fit_steps(r); return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v3(c * r, s * r, z); })); }

/// Bars from the hoop round the tank (its middle at z = 0) to the hoop under the hood, each beaten flat at both ends and riveted on.
static void cage(Loft *k, const RWorksCage *g) {
    Mem *m = k->m;
    float r = (float)g->r, high = (float)g->high, foot = (float)g->foot, top = (float)g->top, wire = (float)g->wire, tall = wire * 4.2f, thin = wire * 0.55f; uint32_t bars = g->bars; V3 up = AXIS_Z;
    for (int i = 0; i < 2; i++) {
        float h = tall / 2.f, e = thin * 0.5f;
        loft_hoop(k, round_at(m, i ? top : foot, i ? high : 0.f), up, THE(V2s, v2(0.f, -h), v2(thin - e * 0.5f, -h), v2(thin, -h + e), v2(thin, h - e), v2(thin - e * 0.5f, h), v2(0.f, h)), PLAIN);
    }
    // Seen from the side: up from the foot, out round the glass, in to the top.
    float gap = wire * 0.35f + thin;
    V3s side = loft_curve(m, V3S(v3(foot + gap, 0.f, -tall * 0.35f), v3(foot + gap, 0.f, tall * 0.35f), v3(foot + gap + (r - foot - gap) * 0.55f, 0.f, high * 0.13f + tall * 0.3f), v3(r, 0.f, high * 0.36f), v3(r, 0.f, high * 0.60f), v3(top + gap + (r - top - gap) * 0.55f, 0.f, high * 0.86f - tall * 0.2f), v3(top + gap, 0.f, high - tall * 0.35f), v3(top + gap, 0.f, high + tall * 0.35f)), 10);
    size_t n = side.n;
    for (uint32_t b = 0; b < bars; b++) {
        float a = ((float)b + 0.5f) / (float)bars * FTAU, s = sinf(a), c = cosf(a); V3 out = v3(c, s, 0.f), across = v3(-s, c, 0.f);
        #define Q(x) (signum(x) * powf(fabsf(x), 1.f - 0.45f * f))
        Rows l = ROWS(n, i, ({
            V3 p = side.p[i], w = sub(side.p[least_of(i + 1, n - 1)], side.p[i ? i - 1 : 0]); w = unit(v3(X(w), 0.f, Z(w)));
            // Out of the bar in the plane it is bent in.
            V3 q0 = add(mul(out, Z(w)), v3(0.f, 0.f, -X(w)));
            // How flat it is there: 1 at the feet, none where it stands free.
            float d = leastf(Z(p), high - Z(p)), f = sq(1.f - withinf((d - tall * 0.42f) / (tall * 0.75f), 0.f, 1.f));
            // Its end is round, as a hammer leaves it.
            float end = leastf((float)least_of(i, n - 1 - i) / 3.f, 1.f), wide = wire * (1.f + 1.15f * f) * (0.45f + 0.55f * sqrtf(1.f - (1.f - end) * (1.f - end))), deep = wire * (1.f - 0.62f * f);
            V3s one = LINE(16, j, ({ float t = (float)j / 16.f * FTAU, s = sinf(t), c = cosf(t);
                add(add(mul(out, X(p)), v3(0.f, 0.f, Z(p))), add(mul(across, Q(c) * wide), mul(q0, Q(s) * deep))); }));
            ROUND_AGAIN(one);                       // outward whichever way it is wound
            one; }));
        #undef Q
        loft_rings(k, l, true, false, SMOOTH);
        loft_cap(k, l.p[0], v3(0.f, 0.f, -1.f), PLAIN);
        loft_cap(k, l.p[n - 1], up, PLAIN);
        for (int i = 0; i < 2; i++) { float z = i ? high : 0.f, q = (z == 0.f ? foot : top) + gap; join_rivet(k, add(mul(out, q + wire * 0.36f), v3(0.f, 0.f, z)), out, wire * 0.72f, false); }
    }
    // Rings round the outside of the bars, each soldered where it goes over one: a bead of solder fills the corner.
    for (uint32_t j = 0; j < g->rings; j++) {
        float z = high * ((float)j + 1.f) / ((float)g->rings + 1.f);
        size_t i = few(PARTED(n, y, Z(side.p[y]) <= z), 1, n - 1); V3 a = side.p[i - 1], b = side.p[i];
        float r1 = X(a) + (X(b) - X(a)) * withinf((z - Z(a)) / mostf(Z(b) - Z(a), 1e-6f), 0.f, 1.f) + wire * 1.7f;
        loft_hoop(k, round_at(m, r1, z), up, join_wire(m, wire * 0.85f, 16), SMOOTH);
        for (uint32_t q = 0; q < bars; q++) {
            float t = ((float)q + 0.5f) / (float)bars * FTAU, s = sinf(t), c = cosf(t); V3 mid = v3(c * (r1 - wire * 0.85f), s * (r1 - wire * 0.85f), z);
            loft_rings(k, ROWS(9, i, ({
                float a = -FPI / 2.f + FPI * (float)i / 8.f, z = sinf(a) * wire * 1.7f, w = cosf(a) * wire * 1.75f + wire * 0.05f;
                LINE(16, j, ({ float e = (float)j / 16.f * FTAU, y = sinf(e), x = cosf(e); add(mid, v3(c * x * w * 0.62f - s * y * w, s * x * w * 0.62f + c * y * w, z)); })); })), true, false, SMOOTH);
        }
    }
}

/// Half a ring of any outline (out, up), its two ends shut. Seen along the way it goes round, out is to the right: its points run so
/// that they face away from it.
static V3 on_arc(float r, float a, float k, float z) { return v3(cosf(a) * k * r, sinf(a) * k * r, z * r); }
static void arc(Loft *k, float r, float from, float to, V2s l, size_t n) {
    Mem *m = k->m;
    Rows rings = ROWS(n + 1, i, ({ float a = from + (to - from) * (float)i / (float)n; MOVED(p, l, on_arc(r, a, X(p), Y(p))); }));
    loft_rings(k, rings, true, false, PLAIN);
    #define W_(a, k) v3(-sinf(a) * (k), cosf(a) * (k), 0.f)
    loft_cap(k, rings.p[0], W_(from, -1.f), PLAIN);
    loft_cap(k, rings.p[n], W_(to, 1.f), PLAIN);
    #undef W_
}

/// The middle of a text's outlines, one way.
static double middle(const ForgeLetters *l, int c) {
    double a = 1.7976931348623157e308, b = -1.7976931348623157e308;
    for (size_t i = 0; i < l->n; i++) for (size_t j = 0; j < l->p[i].outer.n; j++) { a = least(a, l->p[i].outer.p[j].c[c]); b = most(b, l->p[i].outer.p[j].c[c]); }
    return (a + b) / 2.;
}

/// The basket of a typewriter: a half round casting with a slot for each bar, the bars on edge in those, fanned out to the one who types
/// (-Y), a block with two letters soldered on each one's end, all lying on a felt rest. The middle of the half round is the origin, its
/// bars lie a little under z = 0; a bar thrown up strikes at `r` over it.
static void typebars(Loft o[3], const ForgeNeeds *by, float r, size_t many) {
    Mem *m = o->m; Loft *steel = &o[0], *bright = &o[1], *felt = &o[2]; V3 up = AXIS_Z;
    float a0 = rad(188.f), a1 = rad(352.f), step = (a1 - a0) / (float)(many - 1), past = step * 1.6f;
    #define ON(a, k, z) on_arc(r, a, k, z)
    arc(steel, r, a0 - past, a1 + past, THE(V2s, v2(0.30f, -0.24f), v2(0.30f, -0.115f), v2(0.47f, -0.115f), v2(0.49f, -0.135f), v2(0.49f, -0.19f), v2(0.60f, -0.21f), v2(0.60f, -0.24f)), 96);
    // Between two slots a tooth is left, thinner toward the middle.
    float slot = leastf(step * 0.40f, 0.030f);
    for (size_t i = 0; i <= many; i++) {
        float a = a0 + ((float)i - 0.5f) * step, h = (step - slot) / 2.f;
        arc(steel, r, a - h, a + h, THE(V2s, v2(0.305f, -0.13f), v2(0.305f, -0.055f), v2(0.32f, -0.040f), v2(0.45f, -0.040f), v2(0.465f, -0.055f), v2(0.465f, -0.13f)), 2);
    }
    // The wire all bars turn on goes round through the teeth; its cover is held by three screws.
    FOR(float, x, -0.8f, 0.f, 0.8f) { float a = 1.5f * FPI + x; fit_head(steel, ON(a, 0.55f, -0.208f), up, ON(a, 1.f, 0.f), r * 0.030f, W("slot")); }
    arc(felt, r, a0 - past, a1 + past, THE(V2s, v2(0.80f, -0.20f), v2(0.80f, -0.128f), v2(0.815f, -0.118f), v2(0.885f, -0.118f), v2(0.90f, -0.128f), v2(0.90f, -0.20f)), 64);
    arc(steel, r, a0 - past, a1 + past, THE(V2s, v2(0.78f, -0.24f), v2(0.78f, -0.165f), v2(0.797f, -0.165f), v2(0.797f, -0.20f), v2(0.903f, -0.20f), v2(0.903f, -0.165f), v2(0.92f, -0.165f), v2(0.92f, -0.24f)), 64);
    // Two arms hold the rest on the casting.
    FOR(float, a, a0 - step, 1.5f * FPI, a1 + step) FLAT_BAR(steel, V3S(ON(a, 0.50f, -0.226f), ON(a, 0.85f, -0.226f)), up, r * 0.026f, t, r * 0.10f);
    float thick = withinf(step * 0.36f * r * 0.40f, 0.0005f, 0.0014f);
    for (size_t i = 0; i < many; i++) {
        float a = a0 + (float)i * step, s = sinf(a), c = cosf(a); V3 out = v3(c, s, 0.f), side = v3(-s, c, 0.f);
        // From its pin in the slot, straight, waisted, up over the rest to the type.
        FLAT_BAR(bright, V3S(ON(a, 0.32f, -0.075f), ON(a, 0.40f, -0.075f), ON(a, 0.52f, -0.082f), ON(a, 0.68f, -0.092f), ON(a, 0.84f, -0.092f), ON(a, 0.965f, -0.082f)), side, thick, t, r * (0.060f - 0.020f * leastf(t * 1.3f, 1.f)));
        // The link that pulls it: hooked in its heel, down out of sight.
        BAR(bright, V3S(ON(a, 0.36f, -0.085f), ON(a, 0.345f, -0.16f), ON(a, 0.30f, -0.34f), ON(a, 0.28f, -0.50f)), 8, t, thick * 0.42f);
        // The block: a saddle over the bar's end, and on its face two letters, one over the other, mirrored as type is.
        float wide = leastf(step * r * 0.33f, 0.0021f), all = r * 0.034f;
        Lie way = {add(ON(a, 0.985f, -0.082f), mul(up, -r * 0.050f)), side, neg(out)};
        // Its x and y are chosen so that out of it is up.
        if (Z(cross(way.x, way.y)) < 0.f) way.x = neg(side);
        V2s box = fit_slab(m, wide * 2.f, all * 2.f, wide * 0.3f);
        fit_plate(bright, &way, box, (Faces2){0}, r * 0.105f, wide * 0.35f, LEVEL);
        Lie back = way, face = way; back.x = neg(way.x);
        fit_plate(bright, &back, box, (Faces2){0}, r * 0.004f, wide * 0.1f, LEVEL);
        face.at = add(way.at, mul(up, r * 0.105f - 0.00002f));
        static const char SAID[] = "QAZWSXEDCRFVTGBYHNUJMIKOLP1234567890";
        char one = SAID[i % (sizeof SAID - 1)];
        for (int j = 0; j < 2; j++) {
            char w[2] = {j && one >= 'A' ? (char)(one + 32) : one, 0}; float y = j ? -0.46f : 0.46f; ForgeLetters l = {0};
            if (by->written(by->of, m, w, (double)(all * 0.80f), "serif", 1., 0.5, 0.11, &l)) continue;
            double mx = middle(&l, 0), my = middle(&l, 1);
            #define TO(loop) EACH_OF(V2s, p, loop, v2((float)-(p.c[0] - mx), (float)(p.c[1] - my) + y * all))
            EACH(ForgeLetter, e, l) fit_plate(bright, &face, TO(e.outer), EACH_OF(Faces2, h, e.holes, TO(h)), 0.00035f, 0.00005f, LEVEL);
            #undef TO
        }
    }
    #undef ON
}

/// The handle a case is carried by: two brackets, each a plate held by four screws and a loop that stands on it, and a body of leather
/// folded round both loops, padded where the hand has it, sewn along its edges and riveted where the fold comes back.
static void grip(Loft o[3], float wide, float broad, float high) {
    Mem *m = o->m; Loft *steel = &o[0], *hide = &o[1], *thread = &o[2];
    float w = wide / 2.f, b = broad / 2.f, rod = broad * 0.085f, thick = broad * 0.10f, round = rod + thick, stand = round + broad * 0.12f, end = b * 0.86f; Lie wall = WALL; V3 out = TO_US;
    SIDES(s) {
        float x = s * w, pw = broad * 0.80f, ph = broad * 1.62f, t = broad * 0.075f;
        fit_plate(steel, &wall, EACH_OF(V2s, p, fit_slab(m, pw, ph, broad * 0.13f), v2(X(p) + x, Y(p))), (Faces2){0}, t, t * 0.35f, LEVEL);
        FOR(V2, k, v2(-1.f, -1.f), v2(1.f, -1.f), v2(-1.f, 1.f), v2(1.f, 1.f)) {
            float a = 0.5f + (float)k_i * 1.9f;
            fit_head(steel, lie_put(&wall, v2(x + X(k) * pw * 0.32f, Y(k) * ph * 0.415f), t), out, v3(cosf(a), 0.f, sinf(a)), broad * 0.062f, W("slot"));
        }
        // The loop: up from its foot, over, and down, its corners round.
        float h = end + rod * 1.8f, c = rod * 2.2f; V3s l = {0};
        PUSH(m, l, v3(x, 0.f, -h));
        for (int q = 0; q < 2; q++) for (int i = 0; i <= 8; i++) { float a = ((float)q + (float)i / 8.f) * FPI / 2.f, z = q ? 1.f : -1.f; PUSH(m, l, v3(x, -(stand - c + sinf(a) * c), z * (h - c) - cosf(a) * c)); }
        PUSH(m, l, v3(x, 0.f, h));
        BAR(steel, l, 20, k, rod);
        SIDES(z) lathe(steel, lie_put(&wall, v2(x, z * h), t * 0.9f), out, THE(V2s, v2(rod * 1.9f, 0.f), v2(rod * 1.85f, rod * 0.3f), v2(rod * 1.2f, rod * 0.75f), v2(rod * 0.9f, rod * 0.8f)));
        // The fold round it.
        float e = thick * 0.3f;
        loft_turned(hide, v3(x, -stand, 0.f), AXIS_Z, AXIS_X, THE(V2s, v2(rod * 1.04f, -end), v2(round - e, -end), v2(round, -end + e), v2(round, end - e), v2(round - e, end), v2(rod * 1.04f, end)), 40, 1.f, PLAIN);
    }
    // The body, from the one fold to the other: flat and narrow there, broad and full in the middle.
    V3s line = loft_curve(m, V3S(v3(-w, -stand - thick * 0.15f, 0.f), v3(-w * 0.86f, -stand - (high - stand) * 0.52f, 0.f), v3(-w * 0.55f, -high * 0.955f, 0.f), v3(0.f, -high, 0.f), v3(w * 0.55f, -high * 0.955f, 0.f), v3(w * 0.86f, -stand - (high - stand) * 0.52f, 0.f), v3(w, -stand - thick * 0.15f, 0.f)), 14);
    size_t n = line.n; enum { MANY = 48 };
    #define SIZE(k) ({ float m_ = powf(mostf(sinf(FPI * (k)), 0.f), 0.75f); v2(end + (b - end) * m_, round * 0.92f + (broad * 0.27f - round * 0.92f) * m_); })
    #define GOES(i) ({ size_t g_ = (i); unit(add(line.p[least_of(g_ + 1, n - 1)], neg(line.p[g_ ? g_ - 1 : 0]))); })
    #define UP(way) unit(cross(AXIS_Z, way))
    Rows rings = ROWS(n, i, ({
        V3 up = UP(GOES(i)); V2 q = SIZE((float)i / (float)(n - 1));
        // Two layers pressed together at the edge, full between.
        LINE(MANY, j, ({ float a = (float)j / (float)MANY * FTAU, s = sinf(a), c = cosf(a), sz = signum(s) * powf(fabsf(s), 0.55f), sh = signum(c) * powf(fabsf(c), 0.80f); add(line.p[i], add(v3(0.f, 0.f, sz * X(q)), mul(up, sh * Y(q)))); })); }));
    V3 d = GOES(n / 2), mid = line.p[n / 2]; V3s r = rings.p[n / 2];
    V3 c = cross(add(r.p[0], neg(mid)), add(r.p[MANY / 4], neg(mid)));
    if (!(-0.f + X(c) * X(d) + Y(c) * Y(d) + Z(c) * Z(d) > 0.f)) for (size_t i = 0; i < n; i++) ROUND_AGAIN(rings.p[i]);
    loft_touched(hide, 0.8f);
    loft_rings(hide, rings, true, true, SMOOTH);
    loft_touched(hide, 0.f);
    // A seam along both edges, above and below, each stitch let into the leather; and the rivet that holds the fold.
    Floats far = {0}; float all = 0.f;
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < n; i++) { V3 e = add(line.p[i], neg(line.p[i - 1])); all += sqrtf(X(e) * X(e) + Y(e) * Y(e) + Z(e) * Z(e)); PUSH(m, far, all); }
    #define PLACE(d) size_t i1 = few(PARTED(n, y, far.p[y] < (d)), 1, n - 1); float k1 = ((d) - far.p[i1 - 1]) / mostf(far.p[i1] - far.p[i1 - 1], 1e-9f); \
        V3 t = GOES(i1), up = UP(t), p = add(line.p[i1 - 1], mul(add(line.p[i1], neg(line.p[i1 - 1])), k1)); V2 q = SIZE((d) / all)
    float pitch = withinf(broad * 0.16f, 0.0026f, 0.006f); size_t count = spot((all - round * 5.f) / pitch);
    for (size_t i = 0; i < count; i++) {
        float at = all / 2.f + ((float)i - (float)(count - 1) / 2.f) * pitch;
        PLACE(at);
        FOR(V2, k, v2(-1.f, 1.f), v2(1.f, 1.f), v2(-1.f, -1.f), v2(1.f, -1.f)) {
            // Where the skin is 0.8 of the way out.
            float su = Y(k), r = pitch * 0.13f; V3 on = add(p, add(v3(0.f, 0.f, X(k) * X(q) * 0.80f), mul(up, su * Y(q) * powf(sqrtf(mostf(1.f - sq(powf(0.80f, 1.f / 0.55f)), 0.f)), 0.80f))));
            #define S(a, b) add(on, add(mul(t, a), mul(up, b)))
            BAR(thread, V3S(S(-pitch * 0.40f, -su * r * 0.8f), S(-pitch * 0.18f, su * r * 0.35f), S(pitch * 0.18f, su * r * 0.35f), S(pitch * 0.40f, -su * r * 0.8f)), 6, u, r);
            #undef S
        }
    }
    FOR(float, at, round * 1.9f, all - round * 1.9f) { PLACE(at); (void)t; SIDES(s) fit_head(steel, add(p, mul(up, s * Y(q) * 0.96f)), mul(up, s), AXIS_Z, broad * 0.085f, W("dome")); }
    #undef PLACE
    #undef SIZE
    #undef GOES
    #undef UP
}

/// A round bead, half a turn of it.
static void bead(Mem *m, V2s *l, float r, float z, float t) { for (int i = 0; i <= 10; i++) { float a = -FPI / 2.f + FPI * (float)i / 10.f; PUSH(m, *l, v2(r - t + t * cosf(a), z + t + t * sinf(a))); } }

/// A turned column that stands on a square block at z = 0 and carries another at `high`: what is under and over it bears on wood.
static void column(Loft *k, Text kind, float r, float high) {
    Mem *m = k->m;
    float wide = r * 1.42f, tall = leastf(r * 0.62f, high * 0.09f);
    V2s sq_ = fit_slab(m, wide * 2.f, wide * 2.f, r * 0.06f);
    FOR(float, z, 0.f, high - tall) {
        Lie way = {v3(0.f, 0.f, z), AXIS_X, AXIS_Y}, below = {v3(0.f, 0.f, z), v3(-1.f, 0.f, 0.f), AXIS_Y};
        fit_plate(k, &way, sq_, (Faces2){0}, tall, r * 0.08f, LEVEL);
        fit_plate(k, &below, sq_, (Faces2){0}, 0.0001f, 0.00004f, LEVEL);
    }
    float z0 = tall, z1 = high - tall, h = z1 - z0, u = leastf(r, h * 0.09f);
    V2s foot = {0}, head = {0};
    bead(m, &foot, r * 1.34f, z0, u * 0.30f);
    PUSH(m, foot, v2(r * 1.10f, z0 + u * 0.62f));
    for (int i = 0; i <= 8; i++) { float a = FPI / 2.f * (float)i / 8.f; PUSH(m, foot, v2(r * (1.10f - 0.14f * sinf(a)), z0 + u * (0.66f + 0.26f * (1.f - cosf(a))))); }
    bead(m, &foot, r * 1.10f, z0 + u * 0.98f, u * 0.15f);
    PUSH(m, foot, v2(r * 0.92f, z0 + u * 1.32f));
    PUSH(m, head, v2(r * 0.80f, z1 - u * 1.75f));
    bead(m, &head, r * 0.98f, z1 - u * 1.70f, u * 0.13f);
    APPEND(head, THE(V2s, v2(r * 0.82f, z1 - u * 1.36f), v2(r * 0.82f, z1 - u * 0.98f), v2(r * 0.90f, z1 - u * 0.96f)));
    for (int i = 0; i <= 8; i++) { float a = FPI / 2.f * (float)i / 8.f; PUSH(m, head, v2(r * (0.92f + 0.40f * sinf(a)), z1 - u * (0.90f - 0.62f * (1.f - cosf(a))))); }
    APPEND(head, THE(V2s, v2(r * 1.34f, z1 - u * 0.24f), v2(r * 1.34f, z1)));
    V2 a = LAST(foot), b = head.p[0];
    lathe(k, NO_AXIS, AXIS_Z, foot);
    lathe(k, NO_AXIS, AXIS_Z, head);
    // The shaft: swelling as columns do, or a vase, wound or fluted.
    static const float VASE[][2] = {{0.f, 0.92f}, {0.05f, 0.70f}, {0.12f, 0.80f}, {0.26f, 1.12f}, {0.38f, 1.02f}, {0.55f, 0.74f}, {0.80f, 0.62f}, {0.93f, 0.66f}, {1.f, 0.80f}};
    int is = WHICH(kind, "vase", "twist", "fluted");
    size_t many = is > 0 ? 128 : fit_steps(r);
    Rows rings = ROWS(49, j, ({
        float t = (float)j / 48.f, z = Y(a) + (Y(b) - Y(a)) * t, wide_;
        // Cut in with a stop at each end.
        float c = eased(leastf(t, 1.f - t) / 0.06f);
        if (is) wide_ = X(a) + (X(b) - X(a)) * t + r * 0.05f * sinf(t * FPI);
        else { size_t i = few(PARTED(COUNT(VASE), y, VASE[y][0] <= t), 1, COUNT(VASE) - 1); const float *p = VASE[i - 1], *q = VASE[i]; float x = withinf((t - p[0]) / (q[0] - p[0]), 0.f, 1.f); wide_ = r * (p[1] + (q[1] - p[1]) * x * x * (3.f - 2.f * x)); }
        LINE(many, i, ({
            float f = (float)i / (float)many * FTAU, cut = 0.f;
            if (is == 1) cut = 0.24f * c * powf(0.5f - 0.5f * cosf(f * 2.f - t * h / r * 1.25f), 0.7f);
            else if (is == 2) { float x = f * 16.f / FTAU; x = (x - truncf(x)) * 2.f - 1.f; cut = 0.085f * c * sqrtf(mostf(1.f - sq(x / 0.80f), 0.f)); }
            float q = wide_ * (1.f - cut);
            v3(cosf(f) * q, sinf(f) * q, z); })); }));
    loft_rings(k, rings, true, false, is == 2 ? PLAIN : SMOOTH);
}

void works_parts(const RWorks *w, const ForgeNeeds *by, Loft o[3]) {
    switch (w->is) {
    case WORKS_BURNER: burner(o, (float)w->burner.r, (float)w->burner.flame, (float)w->burner.knob); return;
    case WORKS_CAGE: cage(o, &w->cage); return;
    case WORKS_TYPEBARS: typebars(o, by, (float)w->typebars.r, w->typebars.many); return;
    case WORKS_COLUMN: column(o, w->column.kind, (float)w->column.r, (float)w->column.high); return;
    default: grip(o, (float)w->grip.wide, (float)w->grip.broad, (float)w->grip.high);
    }
}
