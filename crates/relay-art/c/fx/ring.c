// Light on a flat place or round one: a ring with what is written in it, that turns; the trail behind what moves; and a shield. The C of
// src/fx/ring.rs.
#include "fx/in.h"

typedef struct { float at[2][2]; } Stroke;
enum { STROKES = 16 };
static uint32_t pick(uint32_t seed, uint32_t k, uint32_t n) { return to_u32(luck(seed, 5, k) * (float)n); }
/// The strokes of a sign, from -1 to 1 across and up: a stem, and what branches off or closes on it.
static int rune(uint32_t seed, Stroke out[STROKES]) {
    static const float across[3] = {-0.6f, 0.f, 0.6f}, short_[2] = {1.f, 0.2f}, ups[5] = {-0.8f, -0.35f, 0.1f, 0.55f, 1.f}, wides[2] = {0.6f, 1.2f}, falls[4] = {-0.45f, 0.f, 0.45f, 0.9f};
    int n = 0;
    float x = SPOT(across, pick(seed, 0, 3));
    out[n++] = (Stroke){{{x, -1.f}, {x, 1.f}}};
    if (luck(seed, 5, 1) < 0.4f) {
        float z = x == 0.f ? 0.6f : -x;
        out[n++] = (Stroke){{{z, -1.f}, {z, SPOT(short_, pick(seed, 2, 2))}}};
    }
    float side = x > 0.f ? -1.f : 1.f;
    for (uint32_t i = 0, some = 1 + pick(seed, 3, 3); i < some; i++) {
        float y = SPOT(ups, pick(seed, 4 + i * 3, 5)), dx = SPOT(wides, pick(seed, 5 + i * 3, 2)) * side, dy = SPOT(falls, pick(seed, 6 + i * 3, 4));
        float ex = withinf(x + dx, -0.8f, 0.8f), ey = withinf(y - dy, -1.f, 1.f);
        out[n++] = (Stroke){{{x, y}, {ex, ey}}};
        if (luck(seed, 5, 20 + i) < 0.35f) out[n++] = (Stroke){{{ex, ey}, {x, withinf(y - 2.f * dy, -1.f, 1.f)}}};
    }
    if (luck(seed, 5, 30) < 0.3f) {
        float cy = pick(seed, 31, 2) ? 0.4f : -0.4f, r = 0.42f, p[4][2] = {{0.f, cy + r}, {r, cy}, {0.f, cy - r}, {-r, cy}};
        for (int i = 0; i < 4; i++) { const float *a = p[i], *b = p[(i + 1) % 4]; out[n++] = (Stroke){{{a[0], a[1]}, {b[0], b[1]}}}; }
    }
    return n;
}

/// How a ring lies, turns and is lit at one moment.
typedef struct { V3 mid, x, y, up; float r, t, wild; bool still; const FxNoise *noise, *fast; const V3 *ramp; } Lying;
static V3 put(const Lying *w, float rad, float ang, float high) {
    Turn t = turn_of(ang);
    return add(w->mid, add(add(mul(w->x, t.c * rad * w->r), mul(w->y, t.s * rad * w->r)), mul(w->up, high * w->r)));
}
/// Light runs round it, and some of it always gutters.
static float sweep(const Lying *w, float ang, float way) {
    if (w->still) return 1.f;
    float q = frest(ang / TAU_F + w->t * way, 1.f);
    return 0.45f + 0.75f * expf(-(q * 3.2f)) + 0.2f * fx_noise_at(w->noise, v3(cosf(ang) * 1.5f, sinf(ang) * 1.5f, way)) * w->wild;
}
static V3 hot(const Lying *w, float h, float k) { return mul(heat(w->ramp, h), k); }
static void hoop(Mem *mem, const Lying *w, FxLines *out, float rad, float thin, float h, float k, float way, float rough) {
    V3 o = NOUGHT, oc = NOUGHT;
    for (int i = 0; i <= 128; i++) {
        float g = TAU_F * (float)i / 128.f, jig = rough > 0.f && !w->still ? rough * fx_noise_at(w->fast, v3(cosf(g) * 5.f, sinf(g) * 5.f, rad * 9.f)) : 0.f;
        V3 p = put(w, rad + jig, g, 0.f), c = hot(w, h, k * sweep(w, g, way));
        if (i) LINE(o, p, thin * w->r, thin * w->r, oc, c);
        o = p;
        oc = c;
    }
}
static float star_lit(const Lying *w, int j, uint32_t i, float often) {
    return w->still ? 1.f : 0.55f + 0.6f * step(0.2f, 1.f, sinf(TAU_F * ((float)j / 14.f - w->t * often + (float)i * 0.37f)));
}

FxLines fx_signs(Mem *mem, const FxNow *n, size_t k, bool still, size_t parts[5]) {
    const FxAsk *a = n->ask;
    float r = a->size / 2.f, phase = fx_phase(n), off = fx_off(n, k);
    uint32_t seed = a->seed * 7919u ^ 0x71a6;
    Mem own;
    mem_open(&own);
    if (k >= n->moments) out_of_list(__FILE__, __LINE__, k, n->moments);
    V3 mid = AT(n->here[k].at, 0), up = a->to_eye ? fx_to_eye(n, mid) : a->facing;
    // Its top is up, or away from the front when it lies flat.
    V3 y0 = fabsf(up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(0.f, 1.f, 0.f), y = unit(sub(y0, mul(up, dot(y0, up)))), x = cross(y, up);
    Lying w = {mid, x, y, up, r, phase + off / a->round, a->wild, still, fx_noise(&own, seed, phase, times_of(n, 0.5f)), fx_noise(&own, seed ^ 9, phase, times_of(n, 1.5f)), a->ramp};
    FxLines lines = {0}, *out = &lines;
    float one = times_of(n, 0.12f), two = -times_of(n, 0.2f), t = w.t, turn = times_of(n, 0.06f);
#define TURN(k) (TAU_F * t * turn * (k))
    // A soft band of light under the whole of it.
    for (int i = 0; i < 64; i++) for (int e = 0; e < 2; e++) {
        float rad = e ? 0.8f : 0.97f, wide_ = e ? 0.16f : 0.075f, lit = e ? 0.16f : 0.42f, g0 = TAU_F * (float)i / 64.f, g1 = TAU_F * (float)(i + 1) / 64.f;
        LINE(put(&w, rad, g0, 0.f), put(&w, rad, g1, 0.f), wide_ * r, wide_ * r, mul(a->ramp[1], lit * sweep(&w, g0, one)), mul(a->ramp[1], lit * sweep(&w, g1, one)));
    }
    parts[0] = out->n;
    hoop(mem, &w, out, 1.f, 0.0065f, 0.9f, 1.5f, one, 0.f);
    hoop(mem, &w, out, 0.965f, 0.0028f, 0.7f, 1.f, one, 0.f);
    hoop(mem, &w, out, 1.012f, 0.003f, 0.7f, 0.8f, two, 0.012f * a->wild);
    // What is written between the first ring and the next, a sign after another.
    const float inner = 0.8f;
    if (a->rings > 1) {
        hoop(mem, &w, out, inner, 0.0045f, 0.8f, 1.2f, two, 0.f);
        parts[1] = out->n;
        uint32_t many = to_u32(roundf(26.f * a->runes));
        for (uint32_t i = 0; i < many; i++) {
            float g0 = TAU_F * (float)i / (float)many + TURN(1.f), across = leastf(0.034f, 1.2f / (float)many);
            float lit = still ? 1.f : 0.45f + 0.75f * step(-0.1f, 0.6f, fx_noise_at(w.noise, v3((float)i * 1.7f, 3.3f, 0.5f))) + 0.35f * sweep(&w, g0, one);
            Stroke s[STROKES];
            for (int j = 0, some = rune(strewn(seed ^ i * 0x51d7u), s); j < some; j++) {
                // Written with their feet to the middle.
                V3 p[2], c = hot(&w, 0.8f, 1.3f * lit);
                for (int e = 0; e < 2; e++) p[e] = put(&w, 0.883f + s[j].at[e][1] * 0.045f, g0 - s[j].at[e][0] * across / 0.883f, 0.f);
                LINE(p[0], p[1], 0.0042f * r, 0.0042f * r, c, c);
            }
        }
    }
    parts[2] = out->n;
    if (!(a->rings > 1)) parts[1] = parts[2];
    for (uint32_t i = 2; i < a->rings; i++) {
        float rad = 0.8f * power(0.62f, (int)i - 1);
        hoop(mem, &w, out, rad, 0.0035f, 0.75f, 1.f, i % 2 == 0 ? one : two, 0.f);
        // Marks round it, long and short.
        uint32_t many = 72 / i;
        for (uint32_t j = 0; j < many; j++) {
            float g = TAU_F * (float)j / (float)many - TURN(1.6f / (float)i), high = j % 6 == 0 ? 0.055f : 0.022f;
            V3 c = hot(&w, 0.65f, 0.9f * sweep(&w, g, two));
            LINE(put(&w, rad, g, 0.f), put(&w, rad + high, g, 0.f), 0.0024f * r, 0.0024f * r, c, c);
        }
    }
    parts[3] = out->n;
    // A star, each of its points to one some way on, and a small ring at each.
    if (a->points > 2 && a->rings > 1) {
        uint32_t m = a->points, on = m < 5 ? 1 : (m - 1) / 2;
        float rad = inner - 0.012f, turned = -TURN(1.f), often = times_of(n, 0.5f);
        for (uint32_t i = 0; i < m; i++) {
            V3 p = put(&w, rad, TAU_F * (float)i / (float)m + turned + PI_F / 2.f, 0.f), q = put(&w, rad, TAU_F * (float)(i + on) / (float)m + turned + PI_F / 2.f, 0.f);
            for (int j = 0; j < 14; j++)
                LINE(add(p, mul(sub(q, p), (float)j / 14.f)), add(p, mul(sub(q, p), (float)(j + 1) / 14.f)), 0.0038f * r, 0.0038f * r, hot(&w, 0.75f, 1.05f * star_lit(&w, j, i, often)), hot(&w, 0.75f, 1.05f * star_lit(&w, j + 1, i, often)));
            const float small = 0.055f;
            for (int j = 0; j < 20; j++) {
                V3 h[2], c = hot(&w, 0.8f, 1.2f);
                for (int e = 0; e < 2; e++) { Turn s = turn_of(TAU_F * (float)(j + e) / 20.f); h[e] = add(p, add(mul(x, s.s * small * r), mul(y, s.c * small * r))); }
                LINE(h[0], h[1], 0.0036f * r, 0.0036f * r, c, c);
            }
            V3 c = hot(&w, 1.f, 1.3f);
            DOT(p, p, 0.019f * r, c, c);
        }
    }
    parts[4] = out->n;
    // A curtain of light that stands on it, and motes that go up in it.
    for (uint32_t i = 0; i < 96; i++) {
#define U(k) luck(seed ^ 0xc7, i, k)
        float g = TAU_F * ((float)i + U(0)) / 96.f + TURN(1.f);
        float high = (0.1f + 0.34f * step(-0.4f, 0.8f, fx_noise_at(w.fast, v3(cosf(g) * 2.4f, sinf(g) * 2.4f, t * 0.f))) * (0.4f + 0.6f * U(1))) * sqrtf(a->wild);
        V3 c = mul(a->ramp[1], 0.2f * (0.5f + 0.5f * U(2)) * sweep(&w, g, one));
#undef U
        LINE(put(&w, 0.99f, g, 0.f * high), put(&w, 0.99f, g, 0.35f * high), 0.02f * r, 0.028f * r, mul(c, 1.f), mul(c, 0.6f));
        LINE(put(&w, 0.99f, g, 0.35f * high), put(&w, 0.99f, g, 1.f * high), 0.02f * r, 0.028f * r, mul(c, 0.6f), mul(c, 0.f));
    }
    for (uint32_t i = 0, some = to_u32(130.f * a->sparks); i < some; i++) {
#define U(k) luck(seed ^ 0xe0, i, k)
        float rate = times_of(n, 0.25f + 0.45f * U(0)), age = part_of(phase * rate + U(1)) + off / a->round * rate, g = TAU_F * U(2) + TURN(1.f) + 0.5f * age;
        float rad = i % 4 == 0 ? 0.95f * sqrtf(U(3)) : 0.9f + 0.12f * U(3), lit = step(0.f, 0.1f, age) * step(1.f, 0.4f, age) * (0.4f + 0.6f * (0.5f + 0.5f * sinf(TAU_F * (age * 5.f + U(5)))));
        V3 p = put(&w, rad + 0.05f * fx_noise_at(w.fast, v3((float)i, age * 3.f, 0.f)), g, (0.12f + 0.75f * U(4)) * age);
        DOT(p, add(p, mul(up, 0.012f * r * U(7))), r * (0.0025f + 0.007f * p3(U(6))), hot(&w, 0.9f, 2.4f * lit), hot(&w, 0.7f, 1.4f * lit));
#undef U
    }
#undef TURN
    mem_close(&own);
    return lines;
}
FxGlow fx_ring(Mem *mem, const FxNow *n) {
    FxGlow g = {0};
    size_t parts[5];
    for (size_t k = 0; k < n->moments; k++) PUSH(mem, g.lines, fx_signs(mem, n, k, false, parts));
    return g;
}

/// Where an end was, `x` (0 to 1) of the time back: smoothly between the places it is known at.
static V3 was_at(const V3s *p, float x) {
    if (p->n < 2) give_up("a trail behind what was only once anywhere");
    float t = x * (float)(p->n - 1);
    size_t i = whole_of(t);
    i = i < p->n - 2 ? i : p->n - 2;
    float f = t - (float)i, f2 = f * f, f3 = f * f * f;
    V3 a = AT(*p, i ? i - 1 : 0), b = AT(*p, i), c = AT(*p, i + 1), d = AT(*p, i + 2 < p->n ? i + 2 : p->n - 1), o;
    for (int k = 0; k < 3; k++) o.c[k] = 0.5f * (2.f * b.c[k] + (c.c[k] - a.c[k]) * f + (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k]) * f2 + (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k]) * f3);
    return o;
}
static float brightest(V3 c) { return mostf(mostf(c.c[0], c.c[1]), c.c[2]); }

/// What is left hanging behind something that moves: a sheet of fine threads from its near end to its far one, brightest at the edge and
/// where it has only just been.
FxGlow fx_trail(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    uint32_t seed = a->seed * 7919u ^ 0x7a11;
    enum { FINE = 72 };
    FxGlow g = {0};
    for (size_t h = 0; h < n->moments; h++) {
        const FxHere *here = &n->here[h];
        FxLines lines = {0}, *out = &lines;
        Mem own;
        mem_open(&own);
        V3s near = {0}, far = {0};
        for (size_t i = 0; i < here->pasts; i++) { V3s p = here->past[i]; PUSH(&own, near, AT(p, 0)); PUSH(&own, far, AT(p, p.n - 1)); }
        // How far its far end went: what stands still leaves nothing.
        float gone = 0.f;
        for (size_t i = 1; i < far.n; i++) gone += len(sub(AT(far, i), AT(far, i - 1)));
        float blade = mostf(len(sub(AT(near, 0), AT(far, 0))), 1e-3f), there = step(0.02f, 0.25f, gone / blade), size = a->size;
        size_t threads = whole_of(mostf(roundf(56.f * a->many), 8.f));
        // Its two ends by time, not by length: they go at different speeds. It is the cut that shines: the wind-up before it, slow or the
        // other way, does not.
        float cut[FINE + 1], top = 1e-6f, left = 1.f;
        for (int i = 0; i <= FINE; i++) { float x = (float)i / (float)FINE; cut[i] = len(sub(was_at(&far, leastf(x + 0.02f, 1.f)), was_at(&far, mostf(x - 0.02f, 0.f)))); }
        for (int i = 0; i < FINE / 2; i++) top = mostf(top, cut[i]);
        for (int i = 0; i <= FINE; i++) { if (i > 3) left = leastf(left, step(0.12f, 0.55f, cut[i] / top)); cut[i] = left; }
        // Its threads run out before the cut began, or they would all end on one line.
        int last = FINE;
        while (last >= 0 && !(cut[last] > 0.5f)) last--;
        float end = mostf((float)(last < 0 ? FINE : last) / (float)FINE, 0.15f);
        for (size_t j = 0; j < threads; j++) {
#define U(k) luck(seed, (uint32_t)j, k)
            // Threads of a stroke of paint: each as long and as bright as it happens to be.
            float v = ((float)j + 0.5f) / (float)threads, long_ = end * (0.35f + 0.65f * mostf(0.75f * U(0), v * v));
            float bright = (0.12f + 0.88f * p3(U(1))) * (0.1f + 0.9f * powf(v, 1.7f)), wide_ = blade * size / (float)threads * (0.55f + 0.9f * U(2));
            V3 o = NOUGHT, oc = NOUGHT;
            for (int i = 0; i <= FINE; i++) {
                float x = (float)i / (float)FINE;
                V3 p = was_at(&near, x), q = was_at(&far, x);
                // It curls in on itself a little as it ages.
                float w = 1.f - (1.f - v) * leastf(size, 1.f) - 0.06f * x * x * U(3) * a->wild;
                V3 place_ = add(p, mul(sub(q, p), w));
                float k = 0.75f * cut[i] * there * bright * powf(mostf(1.f - x / long_, 0.f), 1.5f) * (0.75f + 0.25f * sinf(TAU_F * (x * 3.f * (1.f + U(4)) + U(5))));
                V3 c = mul(heat(a->ramp, 0.95f * mostf(1.f - x / long_, 0.f) * (0.45f + 0.55f * v) + 0.1f), 1.05f * k);
                if (i) LINE(o, place_, wide_, wide_, oc, c);
                o = place_;
                oc = c;
            }
#undef U
        }
        // The edge it was drawn with, and the blade's own.
        V3 o = NOUGHT, oc = NOUGHT;
        for (int i = 0; i <= FINE; i++) {
            float x = (float)i / (float)FINE, thin = blade * 0.0045f * (1.3f - x);
            V3 p = was_at(&far, x), c = mul(a->ramp[0], 5.5f * cut[i] * there * powf(mostf(1.f - x / end, 0.f), 1.8f));
            if (i) {
                LINE(o, p, thin, thin, oc, c);
                LINE(o, p, blade * 0.03f, blade * 0.03f, mul(a->ramp[1], 0.16f * brightest(oc)), mul(a->ramp[1], 0.16f * brightest(c)));
            }
            o = p;
            oc = c;
        }
        LINE(AT(near, 0), AT(far, 0), blade * 0.03f, blade * 0.03f, mul(a->ramp[1], 0.35f * there), mul(a->ramp[1], 0.9f * there));
        for (uint32_t i = 0, some = to_u32(70.f * a->sparks); i < some; i++) {
#define U(k) luck(seed ^ 0x5b, i, k)
            float x = powf(U(0), 1.4f) * end, v = 1.f - 0.5f * U(1) * U(1);
            V3 p = was_at(&near, x), q = was_at(&far, x), on = sub(was_at(&far, mostf(x - 0.02f, 0.f)), was_at(&far, leastf(x + 0.02f, 1.f)));
            p = add(add(p, mul(sub(q, p), v)), mul(way_of(seed, i, 2), blade * 0.12f * x * U(5)));
            float k = SPOT(cut, whole_of(x * (float)FINE)) * there * powf(mostf(1.f - x / end, 0.f), 1.2f) * U(6);
            DOT(p, sub(p, mul(on, 0.5f * U(7))), blade * (0.002f + 0.004f * U(8)), mul(heat(a->ramp, 0.9f), 2.4f * k), mul(heat(a->ramp, 0.6f), k));
#undef U
        }
        mem_close(&own);
        PUSH(mem, g.lines, lines);
    }
    return g;
}

// ---- cells
/// Which box of a grid something is in, and what was put there first; the next one after it is in a list of its own.
typedef struct { int32_t at[3]; uint32_t first; } Slot;
LIST(Slot, Slots);
typedef struct { Slots slots; Ids next; } Grid;          // slots: a power of two of them; `first` is one more than what it is, 0 for none
static Slot *slot_of(const Grid *g, const int32_t at[3]) {
    size_t mask = g->slots.n - 1, i = strewn((uint32_t)at[0] * 0x9e3779b1u ^ (uint32_t)at[1] * 0x85ebca77u ^ (uint32_t)at[2] * 0xc2b2ae3du) & mask;
    for (;; i = (i + 1) & mask) {
        Slot *s = &AT(g->slots, i);
        if (!s->first || (s->at[0] == at[0] && s->at[1] == at[1] && s->at[2] == at[2])) return s;
    }
}
static Grid grid_of(Mem *mem, size_t most_) {
    Grid g = {0};
    size_t n = 64;
    while (n < 2 * most_) n *= 2;
    SIZED(mem, g.slots, n);
    return g;
}
/// Points all over a ball, each with six beside it but twelve: what is nearest each is a six-sided cell.
static V3s spread(Mem *mem, uint32_t many) {
    float g = (1.f + sqrtf(5.f)) / 2.f;
    const V3 raw[12] = {v3(-1.f, g, 0.f), v3(1.f, g, 0.f), v3(-1.f, -g, 0.f), v3(1.f, -g, 0.f), v3(0.f, -1.f, g), v3(0.f, 1.f, g), v3(0.f, -1.f, -g), v3(0.f, 1.f, -g), v3(g, 0.f, -1.f), v3(g, 0.f, 1.f), v3(-g, 0.f, -1.f), v3(-g, 0.f, 1.f)};
    static const uint8_t faces[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    V3s p = {0};
    Mem own;
    mem_open(&own);
    Grid seen = grid_of(&own, 20 * (many + 1) * (many + 2) / 2);
    // Each side of a face cut in so many, its points pushed out onto the ball.
    for (int f = 0; f < 20; f++) {
        V3 a = unit(raw[faces[f][0]]), b = unit(raw[faces[f][1]]), c = unit(raw[faces[f][2]]);
        for (uint32_t i = 0; i <= many; i++) for (uint32_t j = 0; j <= many - i; j++) {
            V3 q = unit(add(add(mul(a, (float)i), mul(b, (float)j)), mul(c, (float)(many - i - j))));
            int32_t key[3];
            for (int k = 0; k < 3; k++) key[k] = to_i32(roundf(q.c[k] * 4096.f));
            Slot *s = slot_of(&seen, key);
            if (s->first) continue;
            memcpy(s->at, key, sizeof key);
            s->first = 1;
            PUSH(mem, p, q);
        }
    }
    mem_close(&own);
    return p;
}
static void key_of(const FxCells *c, V3 q, int32_t out[3]) { for (int k = 0; k < 3; k++) out[k] = to_i32(floorf(q.c[k] / c->wide)); }
typedef struct { FxCells *c; const Grid *g; } Nearest;
static void nearest_some(void *of, size_t from, size_t to) {
    const Nearest *w = of;
    for (size_t j = from; j < to; j++) {
        V3 q = fx_skin_way(NEAR, j);
        int32_t k[3];
        float best[3] = {-2.f, -2.f, -2.f};
        Near3 is = {{0, 0, 0}};
        key_of(w->c, q, k);
        for (int d = 0; d < 27; d++) {
            const int32_t at[3] = {k[0] + d % 3 - 1, k[1] + d / 3 % 3 - 1, k[2] + d / 9 - 1};
            for (uint32_t i = slot_of(w->g, at)->first; i; i = AT(w->g->next, i - 1)) {
                float c = dot(q, AT(w->c->points, i - 1));
                for (int s = 0; s < 3; s++) {
                    if (!(c > best[s])) continue;
                    for (int e = 2; e > s; e--) { best[e] = best[e - 1]; is.v[e] = is.v[e - 1]; }
                    best[s] = c;
                    is.v[s] = i - 1;
                    break;
                }
            }
        }
        AT(w->c->near, j) = is;
    }
}
FxCells *fx_cells(Mem *mem, float many, unsigned threads) {
    FxCells *c = one_of(mem, sizeof *c);
    c->times = to_u32(roundf(9.f * many));
    c->times = c->times < 24 ? c->times : 24;
    c->wide = 1.25f / (float)(c->times ? c->times : 1);
    if (!c->times) return c;
    c->points = spread(mem, c->times);
    Mem own;
    mem_open(&own);
    Grid g = grid_of(&own, c->points.n);
    SIZED(&own, g.next, c->points.n);
    // From the last to the first, so that each box tells its own from the first on.
    for (size_t i = c->points.n; i-- > 0;) {
        int32_t k[3];
        key_of(c, AT(c->points, i), k);
        Slot *s = slot_of(&g, k);
        AT(g.next, i) = s->first;
        memcpy(s->at, k, sizeof k);
        s->first = (uint32_t)i + 1;
    }
    SIZED(mem, c->near, NEAR * NEAR);
    share(NEAR * NEAR, 256, threads, nearest_some, &(Nearest){c, &g});
    mem_close(&own);
    return c;
}
float fx_cells_at(const FxCells *c, V3 q, uint32_t *who_) {
    float best = -2.f, next = -2.f;
    uint32_t who = 0;
    if (c->times) {
        size_t at[2];
        float on[2];
        skin_place(NEAR, q, at, on);
        const Near3 *near = SPAN(c->near, at[0] + NEAR * at[1], NEAR + 2);
        for (int j = 0; j < 4; j++) for (int e = 0; e < 3; e++) {
            uint32_t i = near[(j & 1) + (j >> 1) * NEAR].v[e];
            float d = dot(q, AT(c->points, i));
            if (d > best) { next = best; best = d; who = i; } else if (d > next && i != who) next = d;
        }
    }
    *who_ = who;
    return (acosf(withinf(next, -1.f, 1.f)) - acosf(withinf(best, -1.f, 1.f))) * (float)(c->times ? c->times : 1) * 0.9f;
}

// ---- a shield
typedef struct { V3 at; float age; } Struck;
LIST(Struck, Strucks);
typedef struct { const FxNoise *slow; float rise; const Strucks *hits; } Skinning;
/// What has no edge is read off a table; the walls between the cells are worked out where they are looked at, sharp from anywhere.
static Cell4 skinned(const void *of, V3 q) {
    const Skinning *w = of;
    float cloud = fx_noise_cloudy(w->slow, v3(q.c[0] * 1.7f, q.c[1] * 1.7f, q.c[2] * 1.7f - w->rise), 3), hit = 0.f, hurt = 0.f;
    // Slow bands that go round it and up.
    float flow = fx_noise_cloudy(w->slow, v3(q.c[0] * 0.9f + 5.1f, q.c[1] * 0.9f, q.c[2] * 2.1f - w->rise * 2.f), 2);
    for (size_t i = 0; i < w->hits->n; i++) {
        Struck h = AT(*w->hits, i);
        float age = h.age, far = acosf(withinf(dot(q, h.at), -1.f, 1.f)), front = 0.12f + 1.5f * powf(age, 0.7f), k = p2(1.f - age);
        hurt += p2(1.f - age) * expf(-p2(far / (0.22f + 0.34f * sqrtf(age))));
        hit += k * (expf(-p2((far - front) / 0.06f)) + 0.45f * expf(-p2((far - front * 0.8f) / 0.12f)) + 1.3f * expf(-far * far / 0.02f / (0.3f + age)) * (1.f - age) * (1.f - age));
    }
    return (Cell4){{cloud, hit, flow, leastf(hurt, 1.f)}};
}
typedef struct { V3 ramp[3]; float px, thin; const FxCells *cells; Floats own; const FxSkin *skin; } Shield;
/// All but clear where one looks straight through it: its pattern is seen at its rim and where it is struck.
static void paint(const void *of, const FxPass *p, float to[4]) {
    const Shield *w = of;
    const V3 *ramp = w->ramp;
    V3 out = NOUGHT;
    float ts[2];
    if (pass_through(p, 1.f, ts)) {
        float cos_ = sqrtf(mostf(1.f - p->off * p->off, 0.f)), rim = p3(1.f - cos_);
        for (int back = 0; back < 2; back++) {
            // It thins out before what it goes into, so that it ends nowhere in a line.
            float t = ts[back], on = pass_shows(p, t, 0.004f) * (back ? 0.4f : 1.f);
            if (on <= 0.f) continue;
            float deep = p->far < 1e20f ? p->far - t : 4.f, end = 0.2f + 0.8f * step(0.f, 0.16f, deep), line = 0.f, cell = 0.f;
            V3 q = pass_at(p, t);
            Cell4 s = skin_at(w->skin, q);
            if (w->cells->times) {
                uint32_t who;
                float edge = fx_cells_at(w->cells, q, &who);
                line = expf(-p2(edge / w->thin)) * 0.05f / w->thin + 0.2f * expf(-p2(edge / 0.2f));
                cell = AT(w->own, who);
            }
            float c = step(-0.7f, 0.9f, s.c[0]), flow = step(0.05f, 0.6f, s.c[2]), struck = s.c[3];
            // How much of its pattern is seen here. It clears where one looks straight in, and before what stands in it: a face is seen, not
            // a net over it.
            float clear = step(0.08f, 0.34f, 1.f - cos_) * (back ? 1.f : 0.3f + 0.7f * step(0.95f, 1.7f, deep)), hit = s.c[1] * (0.06f + 0.94f * clear);
            float show = leastf(step(0.35f, 0.95f, 1.f - cos_) * (0.3f + 0.7f * c) + struck * struck * clear * (0.3f + 0.7f * c), 1.2f) * end;
            // Light streams up and round in it, seen the more the more slantwise one looks.
            float stream = step(0.16f, 0.75f, 1.f - cos_) * flow * (0.25f + 0.75f * c) * end, along = leastf(1.f / mostf(cos_, 0.22f), 2.5f);
            put_on(&out, ramp[2], on * stream * 0.30f);
            put_on(&out, ramp[1], on * (0.002f + 0.07f * stream + (0.03f + 0.1f * cell) * show * (0.3f + c)) * along);
            put_on(&out, heat(ramp, 0.55f), on * line * show * (0.55f + 0.7f * rim + 0.35f * cell));
            put_on(&out, heat(ramp, 0.5f), on * rim * end * (0.2f + 0.75f * c * c));
            put_on(&out, heat(ramp, 0.8f), on * hit * (0.2f + 1.3f * line));
            // Where it goes into what stands there it is brighter, in shreds.
            if (deep < 3.f) put_on(&out, heat(ramp, 0.7f), (back ? 0.4f : 1.f) * (1.3f * expf(-p2(deep / 0.014f)) * c * c + 0.26f * expf(-p2(deep / 0.07f)) * (0.2f + c * flow)));
        }
        // Its edge, there more and there less.
        if (p->near > 0.f && p->far > p->near && p->off > 0.9f) {
            float wide_ = mostf(0.0035f, w->px * 0.6f), c = step(-0.6f, 0.7f, skin_at(w->skin, pass_at(p, p->near)).c[0]);
            put_on(&out, heat(ramp, 0.75f), 0.8f * c * c * expf(-p2((p->off - 0.998f) / wide_)) * 0.0035f / wide_);
        }
    }
    if (p->near > 0.f && p->far > p->near && fabsf(p->off - 1.f) < 0.1f) put_on(&out, ramp[1], 0.12f * expf(-fabsf(p->off - 0.998f) / 0.02f));
    memcpy(to, out.c, sizeof out);
    to[3] = 0.f;
}

/// A ball of cells round a place: hardly there where one looks through it, bright at its rim, where it stands on something, and where
/// something has just struck it.
FxGlow fx_shield(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    float r = a->size / 2.f, phase = fx_phase(n);
    uint32_t seed = a->seed * 7919u ^ 0x5d1e;
    V3 at = AT(mid_of(n)->at, 0);
    Shield *w = one_of(mem, sizeof *w);
    memcpy(w->ramp, a->ramp, sizeof w->ramp);
    w->px = pixel_at(n, at) / r;
    Mem own;
    mem_open(&own);
    const FxNoise *slow = fx_noise(&own, seed, phase, times_of(n, 0.4f));
    FxCells *cells = fx_cells(mem, a->cells, n->threads);
    // What strikes it: rings that go out from a place and die.
    Strucks hits = {0};
    float often = times_of(n, 0.45f);
    for (uint32_t i = 0; i < a->rings; i++) {
        float t = phase * often + luck(seed, i, 0);
        uint32_t mine = seed ^ which_of(t, often) << 5;
        // On the side one sees, but off to one side of what stands in it and not before its face.
        V3 d = way_of(mine, i, 1), to = fx_to_eye(n, at), over = sub(d, mul(to, dot(d, to)));
        V3 aside = unit(add(v3(over.c[0], over.c[1], over.c[2] * 0.45f), mul(n->eye->right, 0.5f * signum(luck(mine, i, 7) * 2.f - 1.f))));
        PUSH(&own, hits, (Struck){unit(add(mul(to, 0.62f), mul(aside, 0.85f))), part_of(t)});
    }
    w->thin = mostf(0.05f, w->px * (float)cells->times * 0.55f);
    w->cells = cells;
    // Some cells light up by themselves.
    SIZED(mem, w->own, cells->points.n);
    for (size_t i = 0; i < cells->points.n; i++) AT(w->own, i) = step(0.45f, 0.8f, fx_noise_at(slow, v3((float)i * 0.731f, (float)i * 0.417f, 2.f)));
    w->skin = fx_skin_for(mem, 0.5f / w->px, skinned, &(Skinning){slow, (float)FX_WRAP * phase * times_of(n, 0.05f), &hits}, n->threads);
    mem_close(&own);
    FxGlow g = {0};
    PUSH(mem, g.balls, (FxBall){.at = at, .speed = fx_speed(n, 0), .r = r, .reach = 1.1f, .paint = paint, .of = w, .by = 1.f});
    for (size_t k = 0; k < n->moments; k++) {
        V3 mid = AT(n->here[k].at, 0);
        float off = fx_off(n, k);
        FxLines lines = {0}, *out = &lines;
        for (uint32_t i = 0, some = to_u32(110.f * a->sparks); i < some; i++) {
#define U(k) luck(seed ^ 0x8a, i, k)
            float rate = times_of(n, 0.2f + 0.3f * U(0)), age = part_of(phase * rate + U(1)) + off / a->round * rate;
            V3 d = way_of(seed, i, 2), s = beside(d);
            V3 p = add(mid, mul(add(mul(unit(add(d, mul(s, 0.5f * age))), 1.01f + 0.06f * age * U(6)), v3(0.f, 0.f, 0.12f * age)), r));
            V3 c = mul(heat(a->ramp, 0.85f), 1.8f * (step(0.f, 0.15f, age) * step(1.f, 0.5f, age)));
            DOT(p, p, r * (0.0015f + 0.003f * p2(U(5))), c, c);
#undef U
        }
        PUSH(mem, g.lines, lines);
    }
    return g;
}

/// Of what an orb has its `wild` is how wide a wall is, its `rims` how many cells there are along a side.
bool fx_ring_told(Mem *mem, const FxBall *b, GpuBall *out) {
    if (b->paint != paint) return false;
    const Shield *w = b->of;
    out->kind = GPU_SHIELD;
    memcpy(out->ramp, w->ramp, sizeof w->ramp);
    out->px = w->px; out->wild = w->thin; out->rims = w->cells->times;
    out->skins[0] = (GpuSkin){w->skin->n, w->skin->v.p, w->skin->v.n};
    if (!w->cells->times) return true;
    Cell4s cells = {0};
    SIZED(mem, cells, w->cells->points.n);
    for (size_t i = 0; i < cells.n; i++) { V3 p = AT(w->cells->points, i); cells.p[i] = (Cell4){{p.c[0], p.c[1], p.c[2], AT(w->own, i)}}; }
    out->celled = true;
    out->side = NEAR; out->nears = w->cells->near.n; out->cells = cells.n;
    out->near = &w->cells->near.p[0].v;
    out->cell = cells.p;
    return true;
}
