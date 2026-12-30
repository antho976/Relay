#include <float.h>
#include "stuff/face.h"
#include "tex/noise.h"
#include "stuff/luck.h"

static float ease(float x) { x = fwithin(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float square(float x) { return x * x; }
static float positive(float x) { return at_least(x, 0.f); }
/// Through points of (x, y), straight between them.
static float along(float x, const V2 *p, int n) {
    int k = 0;
    while (k < n - 2 && !(x < p[k + 1].c[0])) k++;
    return p[k].c[1] + (p[k + 1].c[1] - p[k].c[1]) * fwithin((x - p[k].c[0]) / (p[k + 1].c[0] - p[k].c[0]), 0.f, 1.f);
}

// ---- src/rig/human/head.rs
V3 facial_cm(const RHumanFace *f, V3 p) { return mul(sub(p, f->at), 1.f / f->cm); }
GlobeEye facial_globe(const RHumanFace *f) {
    GlobeEye e;
    if (!globe_kind("human", &e)) give_up("a man has no eye");
    globe_fit(&e, f->ball, sinf(f->iris), 1.048f);
    return e;
}
GlobeStand facial_globe_at(const RHumanFace *f) { return (GlobeStand){f->eye, {v3(1.f, 0.f, 0.f), v3(0.f, 0.f, 1.f), v3(0.f, -1.f, 0.f)}}; }
V3 facial_at_eye(const RHumanFace *f, V3 p) {
    V3 d = mul(sub(v3(fabsf(p.c[0]), p.c[1], p.c[2]), f->eye), 1.f / f->lid);
    float s = sinf(f->tilt), c = cosf(f->tilt);
    return v3(d.c[0] * c + d.c[2] * s, d.c[2] * c - d.c[0] * s, -d.c[1]);
}
float facial_read(V2s l, float x) {
    if (!l.n) return 0.f;
    if (x <= AT(l, 0).c[0]) return AT(l, 0).c[1];
    size_t from = 0, to = l.n;
    while (from < to) { size_t mid = from + (to - from) / 2; if (AT(l, mid).c[0] < x) from = mid + 1; else to = mid; }
    // What is no number is before none of them, and has none before it.
    if (from >= l.n) return AT(l, l.n - 1).c[1];
    if (!from) give_up("a line of a face read at no number");
    V2 a = AT(l, from - 1), b = AT(l, from);
    return a.c[1] + (b.c[1] - a.c[1]) * (x - a.c[0]) / at_least(b.c[0] - a.c[0], 1e-9f);
}
V2 facial_rims(const RHumanFace *f, float x) {
    if (f->lines) return (V2){{facial_read(f->lines->lids.c[0], x), facial_read(f->lines->lids.c[1], x)}};
    float t = fwithin(x / f->open.c[2], -1.f, 1.f);
    // Highest a little toward the nose, lowest a little away from it.
    float up = positive(1.f - powf(fabsf(t + 0.12f * (1.f - t * t)), 2.2f)), low = positive(1.f - powf(fabsf(t - 0.15f * (1.f - t * t)), 2.2f));
    return (V2){{f->open.c[0] * up, -f->open.c[1] * low}};
}
float facial_in_eye(const RHumanFace *f, V3 p) {
    V3 q = facial_at_eye(f, p);
    if (q.c[2] < 0.f || len(q) > 1.6f) return -f->lid;
    V2 rims = facial_rims(f, q.c[0]);
    float side = f->open.c[2] - fabsf(q.c[0]);
    return fleast(fleast(rims.c[0] - q.c[1], q.c[1] - rims.c[1]), side * 1.5f) * f->lid * 0.8f;
}
float facial_lips_at(const RHumanFace *f, float x) {
    if (f->lines) return facial_read(f->lines->line, fabsf(x));
    V3 mid = f->mouth.c[1], end = f->mouth.c[0];
    float t = at_most(fabsf(x) / at_least(end.c[0], 1e-6f), 1.6f);
    // Low in the middle, up beside it, down to the corner.
    float bow = 0.07f * at_least(1.f - square(t * 2.6f - 0.9f), -0.6f) - 0.02f;
    return mid.c[2] + (end.c[2] - mid.c[2]) * t * t + bow * f->cm * positive(1.f - t);
}
V2 facial_lip_high(const RHumanFace *f, float x) {
    if (f->lines) {
        float m = facial_read(f->lines->line, fabsf(x)), up = facial_read(f->lines->red.c[0], fabsf(x)), low = facial_read(f->lines->red.c[1], fabsf(x));
        return (V2){{positive(up - m), positive(m - low)}};
    }
    float t = at_most(fabsf(x) / at_least(f->mouth.c[0].c[0], 1e-6f), 1.f), round = positive(1.f - t * t);
    // Two peaks with a dip between them above, one full curve below.
    float bow = 1.f + 0.10f * expf(-square((t - 0.24f) / 0.16f)) - 0.20f * expf(-square(t / 0.11f));
    return (V2){{f->lips.c[0] * powf(round, 0.75f) * bow * f->cm, f->lips.c[1] * powf(round, 0.62f) * f->cm}};
}
float facial_on_lips(const RHumanFace *f, V3 p) {
    float v = p.c[2] - facial_lips_at(f, p.c[0]);
    V2 high = facial_lip_high(f, p.c[0]);
    return v / fmost(v > 0.f ? high.c[0] : high.c[1], f->cm * 0.02f);
}
float facial_hairline(V3 l) {
    // Round the head from the forehead: high in front, in at the temples, down before the ear, over it, and to the nape.
    static const V2 LINE[10] = {{{0.f, 6.9f}}, {{0.35f, 7.0f}}, {{0.62f, 5.8f}}, {{0.85f, 3.8f}}, {{1.12f, 2.6f}}, {{1.30f, 0.2f}}, {{1.55f, 1.8f}}, {{1.95f, -0.6f}}, {{2.4f, -4.4f}}, {{3.2f, -5.6f}}};
    float round = atan2f(l.c[0], 1.f - l.c[1]);
    int k = 0;
    while (k < 8 && !(round < LINE[k + 1].c[0])) k++;
    float t = fwithin((round - LINE[k].c[0]) / (LINE[k + 1].c[0] - LINE[k].c[0]), 0.f, 1.f);
    return l.c[2] - (LINE[k].c[1] + (LINE[k + 1].c[1] - LINE[k].c[1]) * t * t * (3.f - 2.f * t));
}

// ---- src/tex/skin.rs
static float brow_at(const RHumanFace *f, V3 q, V3 l) {
    float best = FLT_MAX, at = 0.f;
    if (f->brow.n < 2) give_up("a face whose brow is no line");
    for (size_t i = 0; i + 1 < f->brow.n; i++) {
        V3 a = AT(f->brow, i), d = sub(AT(f->brow, i + 1), a), v = sub(q, a);
        d.c[1] = 0.f;
        float t = fwithin(dot(v3(v.c[0], 0.f, v.c[2]), d) / dot(d, d), 0.f, 1.f), off = hypotf(v.c[0] - d.c[0] * t, v.c[2] - d.c[2] * t);
        if (off < best) { best = off; at = ((float)i + t) / (float)(f->brow.n - 1); }
    }
    float broad = f->cm * 0.46f * at_most(0.6f + 1.4f * at, 1.f) * (1.f - positive((at - 0.5f) / 0.5f) * 0.75f);
    return l.c[1] > -4.f ? 0.f : ease((broad - best) / (0.3f * f->cm) + 0.5f);
}
static float lips_is(const RHumanFace *f, V3 q) {
    V3 end = f->mouth.c[0];
    float high = fabsf(facial_on_lips(f, q));
    if (q.c[1] > end.c[1] + f->cm || high > 2.f) return 0.f;
    return ease((1.08f - high) / 0.16f) * ease((end.c[0] + 0.05f * f->cm - q.c[0]) / (0.25f * f->cm));
}
static float beard_is(const RHumanFace *f, V3 q, V3 l) {
    // Its upper edge: under the nose, down round the mouth, up the cheek to the ear.
    float nose = facial_cm(f, f->nose).c[2] - 1.15f;
    V3 c = facial_cm(f, f->mouth.c[0]);
    const V2 edge[6] = {{{0.f, nose}}, {{c.c[0] * 0.85f, nose - 0.2f}}, {{c.c[0] + 0.9f, c.c[2] + 0.9f}}, {{4.4f, -4.6f}}, {{5.4f, -3.0f}}, {{6.4f, -0.6f}}};
    float top = along(l.c[0], edge, 6), chin = facial_cm(f, f->chin).c[2], low = chin - 1.4f + positive(l.c[1] + 6.f) * 0.35f, front = ease((-0.7f - l.c[1]) / 1.0f);
    // Up the cheek it grows ever thinner; what is under the nose has an edge.
    const V2 soft[4] = {{{0.f, 0.6f}}, {{c.c[0], 0.7f}}, {{c.c[0] + 1.4f, 2.6f}}, {{6.4f, 1.8f}}};
    float broad = along(l.c[0], soft, 4);
    return ease((top - l.c[2]) / broad + 0.14f / broad) * ease((l.c[2] - low) / 1.2f) * front * (1.f - lips_is(f, q)) * ease((fabsf(facial_on_lips(f, q)) - 1.f) / 0.35f + 5.f * fwithin((l.c[0] - c.c[0]) / 0.3f, 0.f, 1.f));
}
static float threads_is(const RHumanFace *f, V3 q) {
    static const int32_t MANY[3] = {46, 97, 171};
    static const float MUCH[3] = {0.5f, 0.3f, 0.2f};
    V3 d = mul(sub(q, f->eye), 1.f / f->ball);
    float a = atan2f(d.c[2], d.c[0]) + 3.14159265358979323846f, r = hypotf(d.c[0], d.c[2]) / sinf(f->iris), sum = -0.f;
    // Finer and finer threads round it, each wandering a little on its way in.
    for (int32_t o = 0; o < 3; o++) {
        float x = a / 6.28318530717958647692f * (float)MANY[o] + 0.8f * sinf(r * 5.f + (float)o * 2.1f + a * 3.f) * 0.5f;
        int32_t i = to_i32(floorf(x)), ring = to_i32(r * 3.f) / 2;
        float t = ease(x - floorf(x)), one = noise_unit(noise_hash(rest(i, MANY[o]), o, ring, 9)), two = noise_unit(noise_hash(rest(plus(i, 1), MANY[o]), o, ring, 9));
        sum += (one * (1.f - t) + two * t) * MUCH[o];
    }
    return sum;
}
float facial_is(const RHumanFace *f, RFaceIs is, V3 p) {
    V3 q = v3(fabsf(p.c[0]), p.c[1], p.c[2]), l = facial_cm(f, q);
    switch (is) {
        case FACE_IS_LIPS: return lips_is(f, q);
        case FACE_IS_PARTING: return q.c[0] < f->mouth.c[0].c[0] + 0.2f * f->cm && q.c[1] < f->mouth.c[0].c[1] + f->cm ? fabsf(q.c[2] - facial_lips_at(f, q.c[0])) : 1.f;
        case FACE_IS_IRIS: { V3 d = mul(sub(q, f->eye), 1.f / f->ball); return atan2f(hypotf(d.c[0], d.c[2]), -d.c[1]); }
        case FACE_IS_LID: case FACE_IS_UPPER: {
            V3 e = facial_at_eye(f, q);
            if (e.c[2] < 0.f || len(e) > 2.f) return 1.f;
            V2 rims = facial_rims(f, e.c[0]);
            if (is == FACE_IS_UPPER && e.c[1] < (rims.c[0] + rims.c[1]) / 2.f) return 1.f;
            // What is turned in to the eye is the edge itself.
            return len(e) < 0.985f ? 0.f : positive(-facial_in_eye(f, q));
        }
        case FACE_IS_BROW: return brow_at(f, q, l);
        case FACE_IS_BEARD: return beard_is(f, q, l);
        case FACE_IS_SCALP: return ease(facial_hairline(facial_cm(f, q)) / 0.9f + 0.35f) * ease((facial_cm(f, f->ear).c[0] + 0.95f - l.c[0]) / 0.3f + (l.c[2] > 2.4f * f->ear_size || fabsf(l.c[1] - 1.6f) > 2.8f ? 9.f : 0.f));
        case FACE_IS_THREADS: return threads_is(f, q);
        case FACE_IS_UNDER: {
            V3 e = facial_at_eye(f, q);
            V2 rims = facial_rims(f, e.c[0]);
            float over = ease((e.c[1] - rims.c[0] + 0.62f) / 0.62f), below = 0.55f * ease((rims.c[1] - e.c[1] + 0.16f) / 0.16f), side = 0.75f * ease((fabsf(e.c[0]) / f->open.c[2] - 0.62f) / 0.36f);
            return 1.f - (1.f - over) * (1.f - below) * (1.f - side);
        }
        case FACE_IS_INNER: return ease((-facial_at_eye(f, q).c[0] - f->open.c[2] * 0.66f) / (f->open.c[2] * 0.26f));
        case FACE_IS_TEETH: {
            // Real ones stand each by itself.
            if (f->iris < FACE_IRIS) return 1.f;
            V3 c = facial_cm(f, f->mouth.c[1]);
            float half = f->mouth.c[0].c[0] / f->cm * 0.92f;
            // Round the arch from its middle, a tooth every .72 cm or so.
            float a = atan2f(l.c[0] / half, at_least(3.95f - (l.c[1] - c.c[1]), 0.1f) / 3.f), t = a * half * 1.05f / 0.74f;
            t = t - truncf(t);
            return 1.f - fabsf(2.f * t - 1.f);
        }
    }
    return 0.f;
}
void facial_run(const RHumanFace *f, RFaceIs is, V3s p, Floats out) { for (size_t i = 0; i < p.n; i++) AT(out, i) = facial_is(f, is, AT(p, i)); }

static float hairs_at(const RHumanFace *f, float much, float length, uint32_t seed, V3 p, V3 n, float px) {
    float here = facial_is(f, FACE_IS_BEARD, p);
    if (here <= 0.f) return 0.f;
    float s = f->cm / 0.01f, cell = 1.15e-3f * s, best = 0.f;
    V3 down = v3(p.c[0] * 1.2f / f->cm * 0.05f, 0.12f, -1.f);
    down = unit(sub(down, mul(n, dot(down, n))));
    int32_t at[3];
    for (int k = 0; k < 3; k++) at[k] = to_i32(floorf(p.c[k] / cell));
    for (int k = 0; k < 27; k++) {
        const int32_t c[3] = {plus(at[0], k % 3 - 1), plus(at[1], k / 3 % 3 - 1), plus(at[2], k / 9 - 1)};
        uint32_t i = (uint32_t)c[0] * 73856093u ^ (uint32_t)c[1] * 19349663u ^ (uint32_t)c[2] * 83492791u;
        V3 d = sub(p, v3(((float)c[0] + luck_of(seed, i, 0)) * cell, ((float)c[1] + luck_of(seed, i, 1)) * cell, ((float)c[2] + luck_of(seed, i, 2)) * cell));
        // One of each cell the skin goes through.
        float off = dot(d, n);
        if (fabsf(off) > 0.5f * cell || luck_of(seed, i, 3) > here * much) continue;
        V3 way = unit(add(down, mul(cross(down, n), 0.7f * (luck_of(seed, i, 4) - 0.5f))));
        float own = length * s * (0.5f + luck_of(seed, i, 5)), half = 0.06e-3f * s;
        V3 q = sub(sub(d, mul(n, off)), mul(way, fwithin(dot(d, way), 0.f, own)));
        best = fmost(best, fwithin((half - len(q)) / px + 0.5f, 0.f, 1.f) * at_most(2.f * half / px, 1.f));
    }
    return best;
}
void facial_hairs(const RHumanFace *f, float much, float length, uint32_t seed, V3s p, V3s n, float px, Floats out) {
    for (size_t i = 0; i < p.n; i++) AT(out, i) = hairs_at(f, much, length, seed, AT(p, i), AT(n, i), px);
}

/// How far a point is from a line between two.
static float off_line(V3 p, V3 a, V3 b) {
    V3 v = sub(p, a), d = sub(b, a);
    return len(sub(v, mul(d, fwithin(dot(v, d) / at_least(dot(d, d), 1e-9f), 0.f, 1.f))));
}
static float under_at(const RUnder *u, V3 p) {
    // The side the left bones are on.
    V3 q = v3(fabsf(p.c[0]) * (u->hip.c[0] == u->hip.c[0] ? copysignf(1.f, u->hip.c[0]) : u->hip.c[0]), p.c[1], p.c[2]), leg = sub(u->knee, u->hip);
    // A hand hangs beside the hips and is not of them.
    float arm = off_line(q, u->thumb.c[0], u->thumb.c[1]);
    for (int i = 0; i < 3; i++) arm = fleast(arm, off_line(q, u->limb.c[i], u->limb.c[i + 1]));
    float own = fleast(off_line(q, u->hip, u->knee), off_line(q, v3(0.f, u->hip.c[1], u->hip.c[2]), v3(0.f, u->hip.c[1], u->neck.c[2])));
    if (arm < own - u->thick) return -1.f;
    float hem = len(leg) * 0.34f - dot(sub(q, u->hip), leg) / len(leg);
    if (!u->top) {
        float on = fleast(hem, u->waist - q.c[2]);
        if (!u->lap) return on;
        // Its edge runs from the flank down under what hangs in front.
        float up = at_least((q.c[2] - u->hip.c[2]) / at_least(u->waist - u->hip.c[2], 1e-3f), -1.f);
        return fleast(on, q.c[1] - u->hip.c[1] + (0.135f - 0.15f * up) * u->s);
    }
    // Lower at the throat than at the nape, and up over the shoulders.
    float x = fabsf(q.c[0]), broad = fabsf(u->arm.c[0]), low = (q.c[1] < u->neck.c[1] ? 0.095f : 0.03f) * u->s;
    float neck = off_line(v3(x, 0.f, q.c[2]), v3(0.f, 0.f, u->neck.c[2] - low + 0.075f * u->s), v3(0.f, 0.f, u->neck.c[2] + 0.2f * u->s)) - 0.075f * u->s;
    // The arm holes, let go below the armpit.
    return fleast(fleast(hem, neck), broad * 0.86f - x + positive(u->arm.c[2] - 0.07f * u->s - q.c[2]) * 2.f);
}
void facial_under(const RUnder *u, V3s p, Floats out) { for (size_t i = 0; i < p.n; i++) AT(out, i) = under_at(u, AT(p, i)); }
