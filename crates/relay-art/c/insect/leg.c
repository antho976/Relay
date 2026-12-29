// Legs: how one bends, and how its parts are drawn (kit.h).
#include "insect/kit.h"

static V2 end_of(const float *long_, const float *bend, size_t n, float f) { float a = 0.f; V2 e = {{0.f, 0.f}}; for (size_t i = 0; i < n; i++) { if (i) a -= bend[i] * f; X(e) += long_[i] * cosf(a); Y(e) += long_[i] * sinf(a); } return e; }
bool insect_reach(const float *long_, const float *bend, size_t n, V2 to, float *way) {
    // More bent is nearer, all the way until the joints are as far shut as they go.
    float want = hypotf(X(to), Y(to)), all = 0.f, shut = 0.f, sharp = 1e-6f; bool there = true;
    for (size_t i = 1; i < n; i++) { all += bend[i]; sharp = mostf(sharp, bend[i]); }
    shut = leastf(rad(158.f) / sharp, rad(290.f) / mostf(all, 1e-6f));
    float lo = 0.03f, hi = mostf(shut, 0.031f); V2 a = end_of(long_, bend, n, lo), z = end_of(long_, bend, n, hi);
    if (want >= hypotf(X(a), Y(a))) { hi = lo; there = want <= hypotf(X(a), Y(a)) * 1.0005f; } else if (want <= hypotf(X(z), Y(z))) { lo = hi; there = false; }
    for (int r = 0; r < 26 && lo < hi; r++) { float f = (lo + hi) / 2.f; V2 e = end_of(long_, bend, n, f); if (hypotf(X(e), Y(e)) > want) lo = f; else hi = f; }
    float f = (lo + hi) / 2.f; V2 e = end_of(long_, bend, n, f); float w = atan2f(Y(to), X(to)) - atan2f(Y(e), X(e));
    for (size_t i = 0; i < n; i++) { if (i) w -= bend[i] * f; way[i] = w; }
    return there;
}

static V3 off(V3 p, V3 out, float a, float far) { return add(p, add(mul(out, cosf(a) * far), v3(0.f, 0.f, sinf(a) * far))); }
/// Thorns in rows along part of a limb.
static void thorns(Bug *b, V3 p, V3 q, V3 up, V3 side, float r, float long_, size_t n, float from) {
    if (b->fine < 0.35f || long_ <= 0.f) return;
    n = most_of(place((double)((float)n * leastf(b->fine, 1.f) + 0.5f)), 1);
    V3 w = unit(sub(q, p)); InsectStuff was = b->stuff;
    b->stuff = INSECT_CLAW;
    for (size_t i = 0; i < n; i++) FOR(float, s, -1.f, 1.f) {
        float t = from + (0.96f - from) * ((float)i + (s > 0.f ? 0.5f : 0.f)) / (float)n; V3 way = unit(add(add(mul(side, s * 0.75f), mul(up, -0.55f)), mul(w, 0.75f)));
        insect_spike(b, mad(lerp(p, q, t), way, r * 0.55f), way, long_ * (0.7f + 0.5f * t), long_ * 0.10f, w);
    }
    b->stuff = was;
}
static void claws(Bug *b, V3 at, V3 way, V3 side, float long_, bool pad) {
    Mem *m = b->m; InsectStuff was = b->stuff;
    if (pad) { b->stuff = INSECT_JOINT; insect_ball(b, mad(at, way, long_ * 0.1f), v3(long_ * 0.28f, long_ * 0.34f, long_ * 0.16f), way, 4, 6); }
    b->stuff = INSECT_CLAW;
    // A pair of hooks that go out, forward and down to a point.
    FOR(float, s, -1.f, 1.f) {
        V3 out = mul(side, s), down = v3(0.f, 0.f, -1.f);
        insect_hook(b, KEPT(V3s, at, add(at, add(mul(way, long_ * 0.45f), add(mul(out, long_ * 0.34f), mul(down, long_ * 0.02f)))), add(at, add(mul(way, long_ * 0.85f), add(mul(out, long_ * 0.40f), mul(down, long_ * 0.20f)))), add(at, add(mul(way, long_ * 0.98f), add(mul(out, long_ * 0.30f), mul(down, long_ * 0.46f))))), v3(0.f, 0.f, 1.f), long_ * 0.13f, 0.f, 0.8f, 5);
    }
    b->stuff = was;
}

void insect_leg(Bug *b, LegPlan p, const char *body) {
    Mem *m = b->m; const RInsect *r = b->r; float k = s_of(r->legs), g = s_of(r->thick), spikes = s_of(r->spikes), a = atan2f(X(p.foot) - X(p.hip), Y(p.foot) - Y(p.hip));
    V3 out = v3(sinf(a), cosf(a), 0.f), side = v3(cosf(a), -sinf(a), 0.f), tip, hip = p.hip, knee, at[INSECT_LEG + 1]; InsectLeg l = {.pair = p.pair, .right = b->flip, .walks = !p.idle, .n = p.n};
    // A longer leg stands farther out.
    float far = hypotf(X(p.foot) - X(hip), Y(p.foot) - Y(hip)) * (0.35f + 0.65f * k), sole = p.sole * (0.4f + 0.6f * k), down = rad(p.slope);
    tip = add(v3(X(hip), Y(hip), -p.high), mul(out, far)); knee = off(hip, out, rad(-18.f), p.coxa);
    V3 ankle = off(tip, out, FPI - down, sole); float way[INSECT_LEG];
    for (size_t i = 0; i < p.n; i++) { l.long_[i] = p.long_[i] * k; l.bend[i] = rad(p.bend[i]); }
    insect_reach(l.long_, l.bend, p.n, v2(dot(sub(ankle, knee), out), Z(ankle) - Z(knee)), way);
    at[0] = knee; for (size_t i = 0; i < p.n; i++) at[i + 1] = off(at[i], out, way[i], l.long_[i]);
    // Where it could not reach that far the foot is where it came to, and the body stands lower: the ground is where the feet are.
    V3 end = at[p.n]; tip = add(end, sub(tip, ankle));
    static const char *const LIMB[4][INSECT_LEG] = {{"femur_%d_*", "tibia_%d_*"}, {"femur_%d_*", "knee_%d_*", "tibia_%d_*", "shin_%d_*"}, {"femur_%d_*", "knee_%d_*", "tibia_%d_*"}, {"femur_%d_*", "tibia_%d_*"}};
    const char *names[INSECT_LEG + 2];
    names[0] = insect_sided(b, rig_words(m, "coxa_%d_*", p.pair)); names[p.n + 1] = insect_sided(b, rig_words(m, "foot_%d_*", p.pair));
    for (size_t i = 0; i < p.n; i++) names[i + 1] = insect_sided(b, rig_words(m, LIMB[p.look][i], p.pair));
    insect_bone(b, names[0], body, hip);
    for (size_t i = 0; i <= p.n; i++) insect_bone(b, names[i + 1], names[i], at[i]);
#define SIDED(v) (b->flip ? v3(-X(v), Y(v), Z(v)) : (v))
    l.coxa = names[0]; l.foot = names[p.n + 1]; l.hip = SIDED(hip); l.knee = SIDED(knee); l.ankle = SIDED(end); l.tip = SIDED(tip);
    for (size_t i = 0; i < p.n; i++) { l.limb[i] = names[i + 1]; l.way[i] = way[i]; }
#undef SIDED
    PUSH(m, b->out->legs, l);

#define G(i) (p.girth[i] * g)
#define NORMAL(i) v3(-X(out) * sinf(way[i]), -Y(out) * sinf(way[i]), cosf(way[i]))
    bool hairy = r->hair > 0.75;
    insect_on(b, names[0], INSECT_LIMB);
    insect_limb(b, mad(hip, out, -p.coxa * 0.25f), knee, v3(0.f, 0.f, 1.f), (Girth[]){{0.08f, G(0) * 1.25f, G(0) * 1.25f}, {0.5f, G(0) * 1.20f, G(0) * 1.15f}, {0.96f, G(0) * 0.86f, G(0) * 0.86f}}, 3, 10, 0.f);
    for (size_t i = 0; i < p.n; i++) {
        V3 up = NORMAL(i); float a0 = G(i), a1 = G(i + 1); size_t sides = i ? 8 : 10;
        insect_on(b, names[i + 1], INSECT_LIMB); b->ring = (float)i / (float)p.n;
        if (p.look == LEG_HOPPER && i == 0) {
            // A thigh with the muscle for the leap at its upper end, and the ribs of it to be seen.
            insect_limb(b, at[i], at[i + 1], up, (Girth[]){{0.02f, a0 * 0.75f, a0 * 0.9f}, {0.14f, a0 * 1.15f, a0 * 1.95f}, {0.32f, a0 * 1.25f, a0 * 2.35f}, {0.55f, a0 * 0.95f, a0 * 1.55f}, {0.78f, a0 * 0.62f, a0 * 0.80f}, {0.93f, a0 * 0.62f, a0 * 0.72f}, {0.99f, a0 * 0.75f, a0 * 0.85f}}, 7, 14, 0.f);
            insect_ball(b, at[i + 1], v3(a0 * 0.86f, a0 * 0.95f, a0 * 0.95f), side, 5, 9);
        } else if (p.look == LEG_CRAB) {
            // Flat from side to side, with a keel along its top.
            insect_limb(b, at[i], at[i + 1], up, (Girth[]){{0.03f, a0 * 0.62f, a0 * 0.80f}, {0.25f, a0 * 0.70f, a0 * 1.25f}, {0.60f, a0 * 0.66f, a0 * 1.15f}, {0.90f, a1 * 0.72f, a1 * 1.05f}, {0.985f, a1 * 0.58f, a1 * 0.74f}}, 5, sides, 0.02f);
            thorns(b, at[i], at[i + 1], neg(up), side, a0, a0 * 0.8f * spikes, i ? 2 : 4, 0.3f);
        } else if (i == 0) {
            insect_limb(b, at[i], at[i + 1], up, (Girth[]){{0.02f, a0 * 0.62f, a0 * 0.66f}, {0.10f, a0 * 0.66f, a0 * 0.70f}, {0.16f, a0 * 0.90f, a0 * 0.95f}, {0.36f, a0 * 1.02f, a0 * 1.16f}, {0.65f, a0 * 0.80f, a0 * 0.88f}, {0.90f, a1 * 1.02f, a1 * 1.05f}, {0.985f, a1 * 1.18f, a1 * 1.12f}}, 7, sides, 0.015f);
            if (!hairy) thorns(b, at[i], at[i + 1], up, side, a0, a0 * 0.9f * mostf(spikes - 0.6f, 0.f), 4, 0.3f);
        } else {
            // Slender after its knee, wider again where the next is hung in it.
            float e = i + 1 == p.n && p.look != LEG_SPIDER ? 1.22f : 1.08f;
            insect_limb(b, at[i], at[i + 1], up, (Girth[]){{0.015f, a0 * 0.92f, a0 * 0.92f}, {0.07f, a0 * 0.74f, a0 * 0.78f}, {0.25f, a0 * 0.94f, a0 * 0.98f}, {0.62f, (a0 + a1) * 0.47f, (a0 + a1) * 0.48f}, {0.92f, a1 * e, a1 * e}, {0.985f, a1 * e * 0.95f, a1 * e * 0.95f}}, 6, sides, i == 1 && p.look != LEG_SPIDER ? -0.012f : 0.f);
            if (p.look != LEG_SPIDER || !hairy) thorns(b, at[i], at[i + 1], up, side, a0, a0 * (p.look == LEG_HOPPER ? 2.2f : 1.5f) * spikes, p.look == LEG_HOPPER ? 7 : 4, p.look == LEG_HOPPER ? 0.3f : 0.35f);
        }
    }
    V3 w = unit(sub(tip, end)), up = v3(-X(out) * sinf(-down), -Y(out) * sinf(-down), cosf(down)); float a0 = G(p.n); b->ring = 1.f;
    insect_on(b, names[p.n + 1], INSECT_LIMB);
    if (p.look == LEG_CRAB) {
        // One long nail.
        b->stuff = INSECT_CLAW;
        insect_hull(b, RINGS({mad(end, w, -a0 * 0.5f), 0.f, 0.f, 0.f}, {mad(end, w, a0 * 0.2f), a0 * 0.62f, a0 * 0.85f, a0 * 0.85f}, {mad(lerp(end, tip, 0.35f), up, sole * 0.05f), a0 * 0.50f, a0 * 0.70f, a0 * 0.62f}, {mad(lerp(end, tip, 0.75f), up, sole * 0.04f), a0 * 0.26f, a0 * 0.34f, a0 * 0.30f}, {tip, 0.f, 0.f, 0.f}), up, (Form){.rings = 9, .sides = 8});
    } else if (p.look == LEG_SPIDER) {
        V3 toe = mad(tip, w, -a0 * 0.8f);
        insect_limb(b, end, toe, up, (Girth[]){{0.02f, a0 * 0.92f, a0 * 0.92f}, {0.12f, a0 * 0.80f, a0 * 0.80f}, {0.6f, a0 * 0.82f, a0 * 0.76f}, {0.98f, a0 * 0.62f, a0 * 0.55f}}, 4, 7, 0.f);
        claws(b, mad(toe, w, a0 * 0.2f), unit(v3(X(w), Y(w), 0.f)), side, a0 * 1.5f, hairy);
    } else {
        // Beads that lie nearly flat, then the claws; the last bead is the longest.
        float c = sole * 0.20f; V3 toe = mad(tip, w, -c * 0.62f), mid = mad(lerp(end, toe, 0.55f), up, -sole * 0.02f);
        insect_beads(b, KEPT(V3s, end, mid, toe), up, a0 * 0.92f, a0 * 0.66f, 5, 7);
        claws(b, mad(toe, w, -c * 0.05f), unit(v3(X(w), Y(w), 0.f)), side, c, true);
    }
    b->ring = 0.f;
#undef G
#undef NORMAL
}
