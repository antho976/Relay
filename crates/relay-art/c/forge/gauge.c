// src/forge/gauge.rs in C: dials with their numbers, clocks, knobs with their scale, switches, plates with writing.
#include <stdio.h>
#include "forge/in.h"
#include "forge/forge.h"

float gauge_rivet(float wide, float tall) { return withinf(leastf(wide * 0.022f, tall * 0.1f), 0.0007f, 0.004f); }
static const float INK = 0.00012f;         // so much over what it is printed on, metres

static void flat(Loft *k, const Lie *w, V2s pts, Ids holes, float h) {
    Mem *m = k->m;
    Tris tris = mesh_polygon(m, MANY_OF(D2s, pts.n, i, (D2){{(double)X(pts.p[i]), (double)Y(pts.p[i])}}), holes);
    loft_flat(k, EACH_OF(V3s, q, pts, lie_put(w, q, h)), pts, tris, lie_out(w), false);
}
static void quad(Loft *k, const Lie *w, V2 a, V2 b, V2 c, V2 d, float h) { flat(k, w, THE(V2s, a, b, c, d), (Ids){0}, h); }

/// Whether there is anything but what no eye sees: the Rust's `trim`.
static bool blank(const char *s) {
    const uint8_t *p = (const uint8_t *)s;
    while (*p) {
        uint32_t c = *p; int more = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        if (more) { c &= 0x3fu >> more; for (int i = 0; i < more; i++) { if (!p[1]) return false; c = c << 6 | (*++p & 0x3fu); } }
        p++;
        if (!((c >= 9 && c <= 13) || c == 32 || c == 0x85 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000)) return false;
    }
    return true;
}
static const char *ended(Mem *m, Text t) { size_t cap = 0; char *s = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(s, t.p, t.n); s[t.n] = 0; return s; }

static void range(const ForgeLetters *l, int c, double *a, double *b) {
    *a = 1.7976931348623157e308; *b = -1.7976931348623157e308;
    for (size_t i = 0; i < l->n; i++) for (size_t j = 0; j < l->p[i].outer.n; j++) { *a = least(*a, l->p[i].outer.p[j].c[c]); *b = most(*b, l->p[i].outer.p[j].c[c]); }
}

/// Printed: a line of text about `at`, no wider than `wide`.
static void print(Loft *k, const ForgeNeeds *by, const Lie *w, V2 at, float h, const char *what, float size, float wide, const char *font) {
    if (blank(what)) return;
    Mem *m = k->m;
    ForgeLetters l = {0}, x = {0};
    if (by->written(by->of, m, what, (double)size, font, 1., 0.5, 0.11, &l)) return;
    double a, b, lo, hi;
    range(&l, 0, &a, &b);
    if (b - a > (double)wide && !by->written(by->of, m, what, (double)size * (double)wide / (b - a), font, 1., 0.5, 0.11, &x)) l = x;
    range(&l, 0, &a, &b); range(&l, 1, &lo, &hi);
    double mx = (a + b) / 2., my = (lo + hi) / 2.;
    EACH(ForgeLetter, e, l) {
        V2s pts = {0}; Ids starts = {0};
        for (size_t j = 0; j <= e.holes.n; j++) {
            D2s o = j ? e.holes.p[j - 1] : e.outer;
            if (j) PUSH(m, starts, (uint32_t)pts.n);
            for (size_t i = 0; i < o.n; i++) PUSH(m, pts, v2(X(at) + (float)(o.p[i].c[0] - mx), Y(at) + (float)(o.p[i].c[1] - my)));
        }
        flat(k, w, pts, starts, h);
    }
}

/// How a number is written: with no more behind the point than its step has.
static const char *said(Mem *m, double v, double every) {
    int n = 0;
    for (; n < 4; n++) { double k = dpowi(10., n); if (fabs(round(every * k) - every * k) < 1e-6) break; }
    if (n == 4) n = 3;
    int many = snprintf(NULL, 0, "%.*f", n, v); size_t cap = 0;
    char *s = mem_grow(m, NULL, &cap, (size_t)many + 1, 1), *p = s;
    snprintf(s, (size_t)many + 1, "%.*f", n, v);
    while (*p == '-') p++;
    return p[strspn(p, "0.")] ? s : p;
}

size_t gauge_many(const RScale *s) { return place(most(round((s->to - s->from) / s->every), 1.)); }

/// Where a number stands: the angle from the right, over the top.
static float at_of(const RScale *s, double v) { double k = within((v - s->from) / (s->to - s->from), -0.02, 1.02); return rad((float)(90. + s->sweep / 2. - s->sweep * k)); }

/// Its strokes between two radii, and its numbers outside or inside of them.
static void scale_print(const RScale *g, const ForgeNeeds *by, Loft *k, const Lie *w, float h, float r0, float r1, float num, float size, const char *font) {
    Mem *m = k->m;
    size_t n = gauge_many(g), minor = g->minor ? g->minor : 1, all = n * minor;
    for (size_t i = 0; i <= all; i++) {
        bool great = i % minor == 0, half = g->minor % 2 == 0 && g->minor > 2 && i % (g->minor / 2) == 0;
        float a = at_of(g, g->from + (g->to - g->from) * (double)i / (double)all), s = sinf(a), c = cosf(a);
        float from = great ? r0 : half ? r0 + (r1 - r0) * 0.28f : r0 + (r1 - r0) * 0.45f, t = (r1 - r0) * (great ? 0.095f : 0.05f);
        #define P(r, q) v2(c * (r) - s * (q), s * (r) + c * (q))
        quad(k, w, P(from, -t), P(r1, -t), P(r1, t), P(from, t), h);
        #undef P
    }
    // Every one of them, or every second, as there is room.
    float gap = mostf((float)drad(g->sweep) * num / (float)n, 1e-6f); size_t most_ = 0;
    for (size_t i = 0; i <= n; i++) most_ = most_of(most_, strlen(said(m, g->from + g->every * (double)i, g->every)));
    float wide = (float)most_ * size * 0.78f;
    static const size_t SKIPS[] = {1, 2, 5, 10, 20, 50}; size_t skip = 100;
    for (size_t i = COUNT(SKIPS); i-- > 0;) if (gap * (float)SKIPS[i] > leastf(wide, size * 2.2f) * 1.12f) skip = SKIPS[i];
    for (size_t i = 0; i <= n; i += skip) {
        double v = g->from + g->every * (double)i; float a = at_of(g, v), s = sinf(a), c = cosf(a);
        print(k, by, w, v2(c * num, s * num), h, said(m, v, g->every), size, size * 4.f, font);
    }
}

/// The side of a knob, one ring of it: `cut` of its radius taken out `n` times round.
static V3s fluted(Mem *m, const Lie *w, float r, float h, size_t n, float cut, bool sharp) {
    size_t each = sharp ? 4 : 10, all = n * each;
    return LINE(all, i, ({
        float t = (float)(i % each) / (float)each, k = sharp ? 1.f - cut * (2.f * fabsf(t - 0.5f)) : 1.f - cut * powf(mostf(1.f - sq(2.f * t - 1.f), 0.f), 0.8f);
        float a = (float)i / (float)all * FTAU, s = sinf(a), c = cosf(a);
        lie_put(w, v2(c * r * k, s * r * k), h); }));
}
static V3s ring_on(Mem *m, const Lie *w, float r, float k, float h, size_t n) { return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); lie_put(w, v2(c * r * k, s * r * k), h); })); }

size_t gauge_mats(const RGauge *g, const char *const **out) {
    static const char *const DIAL[] = {"Case", "Face", "Ink", "Needle", "Glass"}, *const CLOCK[] = {"Brass", "Face", "Ink", "Needle", "Glass"}, *const KNOB[] = {"Knob", "White"}, *const SWITCH[] = {"Steel", "White"}, *const PLATE[] = {"Brass", "Ink"};
    switch (g->is) {
    case GAUGE_DIAL: *out = DIAL; return 5;
    case GAUGE_CLOCK: *out = CLOCK; return 5;
    case GAUGE_KNOB: *out = KNOB; return 2;
    case GAUGE_SWITCH: *out = SWITCH; return g->switch_.name.n ? 2 : 1;
    default: *out = PLATE; return 2;
    }
}

static float dome(float k, float r) { return (1.f - k * k) * r * 0.13f; }
static void pane(Loft *glass, Floats ks, float inner, float r, float g, float t, size_t n) {
    Mem *m = glass->m;
    V2s line = EACH_OF(V2s, k, ks, v2(k * inner * 1.004f, g - t + dome(k, r)));
    for (size_t i = ks.n; i-- > 0;) { float k = ks.p[i]; PUSH(m, line, v2(k * inner * 1.004f, g + dome(k, r))); }
    loft_turned(glass, NO_AXIS, TO_US, AXIS_X, line, n, 1.f, PLAIN);
}

static void dial(const RGaugeDial *g, const ForgeNeeds *by, Loft o[5]) {
    Mem *m = o->m; Loft *shell = &o[0], *face = &o[1], *ink = &o[2], *needle = &o[3];
    float r = (float)g->r, d = (float)g->deep, inner = r * 0.90f; size_t n = most_of(fit_steps(r), 72);
    const char *font = ended(m, g->font); Lie w = WALL; V3 up = TO_US, x = AXIS_X;
    // A flange on the panel, a wall, a rolled lip that comes in over the glass and down to the face.
    loft_turned(shell, NO_AXIS, up, x, THE(V2s, v2(r * 1.12f, 0.f), v2(r * 1.12f, d * 0.14f), v2(r * 1.10f, d * 0.20f), v2(r * 1.035f, d * 0.22f), v2(r * 1.01f, d * 0.28f), v2(r, d * 0.80f), v2(r * 0.985f, d * 0.93f), v2(r * 0.955f, d), v2(r * 0.925f, d * 0.97f), v2(inner, d * 0.86f), v2(inner, d * 0.12f)), n, 1.f, PLAIN);
    for (int i = 0; i < 3; i++) { float a = FPI / 2.f + (float)i * FTAU / 3.f + FPI / 3.f; fit_head(shell, lie_put(&w, v2(cosf(a) * r * 1.068f, sinf(a) * r * 1.068f), d * 0.2f), up, v3(sinf(a), 0.f, cosf(a)), r * 0.022f, W("slot")); }
    float f = d * 0.30f;
    Lie low = w; low.at = mul(up, f - d * 0.1f);
    fit_plate(face, &low, fit_round(m, v2(0.f, 0.f), inner * 1.004f, n), (Faces2){0}, d * 0.1f, r * 0.001f, LEVEL);
    scale_print(&g->scale, by, ink, &w, f + INK, r * 0.72f, r * 0.85f, r * 0.57f, r * 0.125f, font);
    // Its name in the gap below, or under the hub where the scale goes all the way round.
    bool round_ = g->scale.sweep > 290.;
    print(ink, by, &w, v2(0.f, -r * (round_ ? 0.26f : 0.63f)), f + INK, ended(m, g->name), r * 0.092f, r * (round_ ? 0.62f : 0.80f), font);
    // The needle: long to its point, short behind, on a hub.
    float a = at_of(&g->scale, g->scale.reads);
    Lie own = {mul(up, f + d * 0.17f), v3(cosf(a), 0.f, sinf(a)), v3(-sinf(a), 0.f, cosf(a))};
    fit_plate(needle, &own, THE(V2s, v2(-r * 0.20f, -r * 0.026f), v2(r * 0.02f, -r * 0.019f), v2(r * 0.66f, -r * 0.008f), v2(r * 0.79f, 0.f), v2(r * 0.66f, r * 0.008f), v2(r * 0.02f, r * 0.019f), v2(-r * 0.20f, r * 0.026f)), (Faces2){0}, mostf(d * 0.03f, 0.0003f), 0.0001f, LEVEL);
    loft_turned(needle, mul(up, f), up, x, THE(V2s, v2(r * 0.075f, 0.f), v2(r * 0.075f, d * 0.22f), v2(r * 0.055f, d * 0.30f), v2(0.f, d * 0.32f)), 32, 1.f, PLAIN);
    // A pane a little domed, seen from both sides.
    pane(&o[4], THE(Floats, 0.f, 0.12f, 0.25f, 0.37f, 0.5f, 0.6f, 0.7f, 0.78f, 0.86f, 0.93f, 1.f), inner, r, d * 0.82f, withinf(r * 0.02f, 0.0006f, 0.003f), n);
}

static void hand(Loft *k, float r, float turn, float length, float broad, float high) {
    Mem *m = k->m;
    float a = FPI / 2.f - turn * FTAU, l = r * length, b = r * broad;
    Lie own = {mul(TO_US, high), v3(sinf(a), 0.f, -cosf(a)), v3(cosf(a), 0.f, sinf(a))};
    V2s right = V2S(v2(b * 0.32f, -r * 0.030f), v2(b * 0.28f, l * 0.10f), v2(b * 0.22f, l * 0.56f), v2(b * 0.34f, l * 0.585f), v2(b * 0.24f, l * 0.61f), v2(b * 0.62f, l * 0.645f), v2(b * 0.96f, l * 0.690f), v2(b, l * 0.725f), v2(b * 0.84f, l * 0.765f), v2(b * 0.46f, l * 0.81f), v2(b * 0.20f, l * 0.86f), v2(b * 0.10f, l * 0.94f), v2(b * 0.03f, l));
    for (size_t i = 13; i-- > 0;) PUSH(m, right, v2(-X(right.p[i]), Y(right.p[i])));
    float t = mostf(r * 0.009f, 0.0003f);
    fit_plate(k, &own, right, (Faces2){0}, t, t * 0.3f, LEVEL);
    fit_plate(k, &own, fit_round(m, v2(0.f, 0.f), mostf(b, r * 0.045f) * 0.95f, 32), (Faces2){0}, t * 1.2f, t * 0.3f, LEVEL);
}

static void clock_of(const RGaugeClock *g, const ForgeNeeds *by, Loft o[5]) {
    Mem *m = o->m; Loft *shell = &o[0], *face = &o[1], *ink = &o[2], *needle = &o[3];
    float r = (float)g->r, d = (float)g->deep, inner = r * 0.86f; size_t n = most_of(fit_steps(r), 96);
    const char *font = ended(m, g->font); Lie w = WALL; V3 up = TO_US, x = AXIS_X;
    // A bezel cast with a bead, a hollow and a round lip, that comes down inside to the dial.
    V2s l = V2S(v2(r * 1.04f, -d * 0.1f), v2(r * 1.04f, d * 0.14f), v2(r * 1.035f, d * 0.24f), v2(r * 1.018f, d * 0.30f), v2(r * 1.005f, d * 0.32f), v2(r * 1.005f, d * 0.40f), v2(r * 0.995f, d * 0.50f));
    for (int i = 0; i <= 8; i++) { float a = FPI / 2.f * (float)i / 8.f; PUSH(m, l, v2(r * (0.995f - 0.060f * sinf(a)), d * (0.50f + 0.36f * (1.f - cosf(a))))); }
    for (int i = 0; i <= 8; i++) { float a = FPI * (float)i / 8.f; PUSH(m, l, v2(r * (0.910f + 0.022f * cosf(a)), d * (0.88f + 0.12f * sinf(a)))); }
    PUSH(m, l, v2(inner, d * 0.70f)); PUSH(m, l, v2(inner, d * 0.05f));
    loft_turned(shell, NO_AXIS, up, x, l, n, 1.f, PLAIN);
    // A dial with a sunk middle, and a ring for the hours that lies on it, a fine edge at both its sides.
    float f = d * 0.16f;
    loft_turned(face, NO_AXIS, up, x, THE(V2s, v2(inner * 1.004f, f - d * 0.12f), v2(inner * 1.004f, f), v2(r * 0.500f, f), v2(r * 0.492f, f - r * 0.004f), v2(0.f, f - r * 0.004f)), n, 1.f, PLAIN);
    FOR(V2, q, v2(0.505f, 0.512f), v2(0.752f, 0.757f), v2(0.800f, 0.805f), v2(0.520f, 0.523f)) for (size_t i = 0; i < n; i++) {
        float a = r * X(q), b = r * Y(q), u = (float)i / (float)n * FTAU, v = (float)(i + 1) / (float)n * FTAU, s0 = sinf(u), c0 = cosf(u), s1 = sinf(v), c1 = cosf(v);
        quad(ink, &w, v2(c0 * a, s0 * a), v2(c0 * b, s0 * b), v2(c1 * b, s1 * b), v2(c1 * a, s1 * a), f + INK);
    }
    for (int i = 0; i < 60; i++) {
        float e = FPI / 2.f - (float)i * FTAU / 60.f, s = sinf(e), c = cosf(e), a = i % 5 ? 0.757f : 0.752f, t = i % 5 ? 0.0032f : 0.0085f;
        #define P(k, t) v2((c * (k) - s * (t)) * r, (s * (k) + c * (t)) * r)
        quad(ink, &w, P(a, -t), P(0.803f, -t), P(0.803f, t), P(a, t), f + INK);
        #undef P
    }
    // Its numbers stand round it with their feet to the middle, as they do on a dial of its kind; plain ones stand upright.
    static const char *const ROMAN[12] = {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"}, *const DIGITS[12] = {"12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"};
    for (int i = 0; i < 12; i++) {
        float a = FPI / 2.f - (float)i * FTAU / 12.f, s = sinf(a), c = cosf(a);
        if (g->roman) { Lie own = {v3(c * r * 0.632f, 0.f, s * r * 0.632f), v3(s, 0.f, -c), v3(c, 0.f, s)}; print(ink, by, &own, v2(0.f, 0.f), f + INK, ROMAN[i], r * 0.150f, r * 0.27f, font); }
        else print(ink, by, &w, v2(c * r * 0.632f, s * r * 0.632f), f + INK, DIGITS[i], r * 0.150f, r * 0.3f, font);
    }
    print(ink, by, &w, v2(0.f, r * 0.25f), f - r * 0.004f + INK, ended(m, g->name), r * 0.060f, r * 0.56f, font);
    // The hands: a spade each, the hour's the shorter and broader, one over the other on a post with a brass cap.
    hand(needle, r, euclid((float)g->hour / 12.f, 1.f), 0.50f, 0.050f, f + d * 0.13f);
    hand(needle, r, euclid((float)g->hour, 1.f), 0.74f, 0.036f, f + d * 0.25f);
    loft_turned(shell, mul(up, f), up, x, THE(V2s, v2(r * 0.022f, 0.f), v2(r * 0.022f, d * 0.33f), v2(r * 0.034f, d * 0.335f), v2(r * 0.033f, d * 0.38f), v2(r * 0.022f, d * 0.42f), v2(0.f, d * 0.43f)), 32, 1.f, PLAIN);
    // Two holes to wind it by, each in a brass eye.
    SIDES(s) {
        V3 at = lie_put(&w, v2(s * r * 0.24f, -r * 0.20f), f - r * 0.004f);
        loft_turned(shell, at, up, x, THE(V2s, v2(r * 0.040f, -r * 0.001f), v2(r * 0.040f, r * 0.022f), v2(r * 0.033f, r * 0.026f), v2(r * 0.026f, r * 0.021f), v2(r * 0.026f, -r * 0.002f)), 32, 1.f, PLAIN);
        loft_turned(ink, at, up, x, THE(V2s, v2(r * 0.027f, INK), v2(0.f, INK)), 24, 1.f, PLAIN);
    }
    // The pane, domed, well over the hands.
    pane(&o[4], FLOATS(15, i, powf((float)i / 14.f, 0.8f)), inner, r, d * 0.80f, withinf(r * 0.014f, 0.0006f, 0.003f), n);
}

static void knob_of(const RGaugeKnob *g, const ForgeNeeds *by, Loft o[2]) {
    Mem *m = o->m; Loft *knob = &o[0], *mark = &o[1];
    float r = (float)g->r, h = (float)g->high, a = g->scale ? at_of(g->scale, g->scale->reads) : FPI / 2.f, foot = h * 0.16f;
    bool pointer = IS(g->kind, "pointer"), wing = IS(g->kind, "wing"), bar = pointer || wing;
    const char *font = ended(m, g->font); V3 up = TO_US, x = AXIS_X;
    Lie w = WALL, own = {NO_AXIS, v3(sinf(a), 0.f, -cosf(a)), v3(cosf(a), 0.f, sinf(a))};
    size_t sides = most_of(fit_steps(r), 64);
    loft_touched(knob, 0.55f);
    if (bar) {
        // A round foot with a bar over it, one end of it drawn to a point. A skirt goes out under that, down on the panel, and carries
        // the line one reads: a scale read against the bar's top is another number from every side.
        V2s f = pointer ? V2S(v2(r * 1.22f, 0.0003f), v2(r * 1.22f, h * 0.05f), v2(r * 1.18f, h * 0.09f), v2(r, h * 0.12f)) : V2S(v2(r, 0.0003f));
        APPEND(f, THE(V2s, v2(r, h * 0.30f), v2(r * 0.96f, h * 0.38f), v2(r * 0.4f, h * 0.42f)));
        loft_turned(knob, NO_AXIS, up, x, f, sides, 1.f, PLAIN);
        float b = r * (wing ? 0.27f : 0.34f), tip = r * (wing ? 1.02f : 1.0f);
        V2s l = LINE2(15, i, ({ float t = FPI + FPI * (float)i / 14.f; v2(b * cosf(t), -(r * 0.80f - b) + b * sinf(t)); }));
        if (wing) for (int i = 0; i <= 14; i++) { float t = FPI * (float)i / 14.f; PUSH(m, l, v2(b * cosf(t), r * 0.80f - b + b * sinf(t))); }
        else APPEND(l, THE(V2s, v2(b, r * 0.4f), v2(r * 0.08f, tip), v2(-r * 0.08f, tip), v2(-b, r * 0.4f)));
        fit_plate(knob, &own, l, (Faces2){0}, h, leastf(r * 0.09f, h * 0.2f), LEVEL);
    } else {
        bool sharp = IS(g->kind, "knurled");
        size_t n = sharp ? few(spot(FTAU * r / 0.0013f), 24, 90) : few(spot(roundf(FTAU * r / 0.0065f)), 8, 24);
        float cut = sharp ? leastf(0.0006f / r, 0.08f) : 0.085f;
        loft_turned(knob, NO_AXIS, up, x, THE(V2s, v2(r * 1.16f, 0.0003f), v2(r * 1.16f, foot * 0.7f), v2(r * 1.12f, foot), v2(r * 0.98f, foot * 1.12f)), sides, 1.f, PLAIN);
        #define RING(k, y) fluted(m, &own, r * (k), y, n, cut, sharp)
        Rows rings = THE(Rows, RING(0.98f, foot * 0.9f), RING(1.0f, foot * 1.2f), RING(0.955f, h * 0.93f), RING(0.93f, h * 0.975f));
        #undef RING
        loft_rings(knob, rings, true, false, PLAIN);
        // Its top is round, dished a little, with the flutes run out under it.
        V3s one = sharp ? ring_on(m, &own, r, 0.865f, h, n * 4) : fluted(m, &own, r * 0.865f, h, n, 0.f, false);
        loft_rings(knob, THE(Rows, rings.p[3], one), true, false, PLAIN);
        Rows dish = THE(Rows, ring_on(m, &own, r, 0.866f, h, sides), ring_on(m, &own, r, 0.80f, h, sides), ring_on(m, &own, r, 0.75f, h * 0.968f, sides), ring_on(m, &own, r, 0.70f, h * 0.955f, sides));
        loft_rings(knob, dish, true, false, PLAIN);
        loft_cap(knob, dish.p[3], up, PLAIN);
    }
    // The white line one reads it by, over its top and down its side.
    float t = mostf(r * 0.045f, 0.0004f), top = bar ? h + INK : h * 0.955f + INK;
    float y0 = pointer ? r * 0.30f : wing ? r * 0.20f : r * 0.24f, y1 = pointer ? r * 0.92f : wing ? r * 0.86f : r * 0.68f;
    flat(mark, &own, EACH_OF(V2s, p, fit_slab(m, t * 2.f, y1 - y0, t * 0.8f), v2(X(p), Y(p) + (y0 + y1) / 2.f)), (Ids){0}, top);
    if (!bar) quad(mark, &own, v2(-t, r * 1.02f), v2(t, r * 1.02f), v2(t, r * 1.145f), v2(-t, r * 1.145f), foot * 1.02f + INK);
    if (pointer) quad(mark, &own, v2(-t, r * 1.02f), v2(t, r * 1.02f), v2(t, r * 1.175f), v2(-t, r * 1.175f), h * 0.12f + INK);
    // Its scale and its name on the panel, clear of all of it.
    float out = r * (pointer ? 1.30f : wing ? 1.12f : 1.24f), size = mostf(r * 0.26f, 0.0021f), low = out;
    if (g->scale) {
        float r1 = out + r * 0.24f;
        // The long strokes reach out to their numbers.
        scale_print(g->scale, by, mark, &w, INK, r1, out, r1 + size * 0.95f, size, font);
        low = (r1 + size * 1.5f) * mostf(fabsf(leastf(sinf(at_of(g->scale, g->scale->from)), 0.f)), 0.72f);
    }
    // One looks down on a panel, and there a knob stands before what is under it: over it, or as far below as it hides.
    float at = g->scale ? -(mostf(low, out + h * 0.36f) + size) : out + size;
    print(mark, by, &w, v2(0.f, at), INK, ended(m, g->name), size * 1.06f, r * 4.2f, font);
}

static void switch_of(const RGaugeSwitch *g, const ForgeNeeds *by, Loft o[2]) {
    Mem *m = o->m; Loft *k = &o[0];
    float r = (float)g->r; Lie w = WALL, nut = WALL; V3 up = TO_US, x = AXIS_X;
    // A washer, a nut, a collar, and the lever in it.
    loft_turned(k, NO_AXIS, up, x, THE(V2s, v2(r * 1.5f, 0.f), v2(r * 1.5f, r * 0.12f), v2(r * 1.42f, r * 0.18f), v2(r * 0.7f, r * 0.18f)), 48, 1.f, PLAIN);
    nut.at = mul(up, r * 0.18f);
    fit_plate(k, &nut, fit_round(m, v2(0.f, 0.f), r * 1.22f, 6), (Faces2){0}, r * 0.55f, r * 0.10f, LEVEL);
    loft_turned(k, mul(up, r * 0.6f), up, x, THE(V2s, v2(r * 0.72f, 0.f), v2(r * 0.72f, r * 0.62f), v2(r * 0.64f, r * 0.74f), v2(r * 0.46f, r * 0.74f), v2(r * 0.40f, r * 0.55f), v2(0.f, r * 0.5f)), 36, 1.f, PLAIN);
    loft_touched(k, 0.8f);
    float t = rad(22.f) * (g->up ? 1.f : -1.f);
    loft_turned(k, mul(up, r * 0.95f), v3(0.f, -cosf(t), sinf(t)), x, THE(V2s, v2(r * 0.26f, 0.f), v2(r * 0.26f, r * 0.5f), v2(r * 0.40f, r * 2.3f), v2(r * 0.40f, r * 2.55f), v2(r * 0.28f, r * 2.78f), v2(0.f, r * 2.86f)), 28, 1.f, SMOOTH);
    // Over it: one looks down on a panel, and there the lever stands before what is under it.
    print(&o[1], by, &w, v2(0.f, r * 2.5f), INK, ended(m, g->name), mostf(r * 0.62f, 0.0021f), r * 5.2f, ended(m, g->font));
}

static void plate_of(const RGaugePlate *g, const ForgeNeeds *by, Loft o[2]) {
    Mem *m = o->m; Loft *k = &o[0], *ink = &o[1];
    float wide = (float)g->wide, tall = (float)g->tall, size = (float)g->size, t = withinf(tall * 0.06f, 0.0006f, 0.002f), r = gauge_rivet(wide, tall); Lie w = WALL;
    fit_plate(k, &w, fit_slab(m, wide, tall, tall * 0.12f), (Faces2){0}, t, t * 0.35f, LEVEL);
    SIDES(s) fit_head(k, lie_put(&w, v2(s * (wide / 2.f - r * 2.4f), 0.f), t), TO_US, v3(0.8f, 0.f, 0.6f), r, g->head);
    // A line printed along its edge, broken by nothing, and what it says between its two rivets.
    float rim = tall * 0.075f, line = mostf(tall * 0.018f, 0.00022f);
    #define RING(d) ({ float d_ = (d); fit_slab(m, wide - 2.f * d_, tall - 2.f * d_, tall * 0.12f - d_ * 0.6f); })
    V2s a = RING(rim), b = RING(rim + line);
    #undef RING
    size_t n = least_of(a.n, b.n);
    for (size_t i = 0; i < n; i++) { size_t j = (i + 1) % n; quad(ink, &w, a.p[i], a.p[j], b.p[j], b.p[i], t + INK); }
    float step = size * 1.62f;
    for (size_t i = 0; i < g->lines.n; i++) print(ink, by, &w, v2(0.f, ((float)(g->lines.n - 1) / 2.f - (float)i) * step), t + INK, ended(m, g->lines.p[i]), size, wide - r * 8.4f, ended(m, g->font));
}

void gauge_parts(const RGauge *g, const ForgeNeeds *by, Loft o[5]) {
    switch (g->is) {
    case GAUGE_DIAL: dial(&g->dial, by, o); return;
    case GAUGE_CLOCK: clock_of(&g->clock, by, o); return;
    case GAUGE_KNOB: knob_of(&g->knob, by, o); return;
    case GAUGE_SWITCH: switch_of(&g->switch_, by, o); return;
    default: plate_of(&g->plate, by, o);
    }
}
