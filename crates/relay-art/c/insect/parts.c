// What bodies share: eyes, jaws, feelers, claws that pinch (kit.h).
#include "insect/parts.h"

void insect_eye(Bug *b, const char *on, V3 at, V3 r, V3 way, size_t sides) { insect_on(b, on, INSECT_EYE); insect_ball(b, at, r, way, sides * 3 / 5, sides); }

void insect_jaw(Bug *b, V3 at, V3 tip, float r, float bow, size_t teeth) {
    Mem *m = b->m; Grown was = insect_grown(b, at, b->r->jaws); V3 d = sub(tip, at), out = v3(1.f, 0.f, 0.f); float far = len(d), tooth = r;
    // Larger ones are longer more than they are thicker: a stag's are antlers.
    r *= powf(mostf(s_of(b->r->jaws), 1.f), -0.55f); tooth = (tooth + 2.f * r) / 3.f;
    insect_bone(b, "jaw_*", "head", at); insect_on(b, "jaw_*", INSECT_CLAW);
    V3s line = KEPT(V3s, mad(at, d, -0.08f), add(lerp(at, tip, 0.30f), mul(out, bow * far)), add(lerp(at, tip, 0.62f), mul(out, bow * far * 0.95f)), add(lerp(at, tip, 0.88f), mul(out, bow * far * 0.35f)), tip);
    insect_hook(b, line, v3(0.f, 0.f, 1.f), r, 0.f, 1.45f, 8);
    if (b->fine > 0.4f) for (size_t i = 0; i < teeth; i++) {
        float t = 0.34f + 0.46f * (float)i / (float)mostf((float)teeth - 1.f, 1.f), l = tooth * (1.7f - 0.9f * (float)(i % 2)) * (1.2f - t * 0.5f); V3 p = add(lerp(at, tip, t), mul(out, bow * far * (0.95f - 0.9f * wob(t, 1.f, 0.3f)) - r * 0.5f));
        insect_spike(b, p, unit(v3(-1.f, Y(d) / far * 0.35f, Z(d) / far * 0.35f)), l, r * 0.5f, v3(0.f, 0.f, 0.f));
    }
    insect_ungrown(b, was);
}

void insect_feeler(Bug *b, V3 at, V3 elbow, V3 mid, V3 tip, float r, float end, size_t beads, int like) {
    Mem *m = b->m; Grown was = insect_grown(b, at, b->r->feelers);
    insect_bone(b, "feeler_1_*", "head", at); insect_bone(b, "feeler_2_*", "feeler_1_*", elbow); insect_bone(b, "feeler_3_*", "feeler_2_*", mid);
    V3 up = v3(0.f, 0.f, 1.f), way = unit(sub(tip, mid)), side = unit(cross(way, up));
    insect_on(b, "feeler_1_*", INSECT_LIMB); insect_ball(b, at, v3(r * 1.7f, r * 1.7f, r * 1.7f), sub(elbow, at), 4, 7); insect_limb(b, at, elbow, up, (Girth[]){{0.04f, r * 0.85f, r * 0.85f}, {0.5f, r, r}, {0.97f, r * 1.15f, r * 1.15f}}, 3, 7, 0.02f);
    // Bowed as a rod is, through all three of its places.
    size_t half = most_of(beads / 2, 2); V3 bow = mul(sub(mid, lerp(elbow, tip, 0.5f)), 0.5f);
    insect_on(b, "feeler_2_*", INSECT_LIMB); insect_beads(b, KEPT(V3s, elbow, add(lerp(elbow, mid, 0.5f), mul(bow, 0.4f)), mid), up, r * 0.95f, (r + end) * 0.5f, half, 6);
    insect_on(b, "feeler_3_*", INSECT_LIMB); insect_beads(b, KEPT(V3s, mid, add(lerp(mid, tip, 0.5f), mul(bow, 0.4f)), tip), up, (r + end) * 0.5f, end, half, 6);
    if (like == FEELER_CLUB) { insect_ball(b, tip, v3(r * 2.1f, r * 6.f, r * 1.9f), way, 7, 8); }
    if (like == FEELER_FAN) for (int i = 0; i < 4; i++) {
        // Leaves that open as a hand does.
        V3 w = unit(add(mul(way, 0.9f), mul(side, 0.9f - 0.45f * (float)i))); insect_ball(b, mad(tip, w, r * 5.f), v3(r * 1.6f, r * 6.2f, r * 0.8f), w, 6, 6);
    }
    if (like == FEELER_FEATHER && b->fine > 0.35f) for (size_t part = 0; part < 2; part++) {
        // A comb to either side, longest at its middle.
        V3 p = part ? mid : elbow, q = part ? tip : mid; size_t n = 11; b->on = part ? "feeler_3_*" : "feeler_2_*";
        for (size_t i = 0; i < n; i++) FOR(float, s, -1.f, 1.f) {
            float t = ((float)i + 0.5f) / (float)n, all = ((float)part + t) / 2.f; V3 o = lerp(p, q, t), w = unit(add(mul(side, s), mul(unit(sub(q, p)), 0.75f)));
            float l = r * 17.f * powf(sinf(FPI * (0.10f + 0.86f * all)), 0.8f);
            insect_hull(b, RINGS({o, r * 0.40f, r * 0.55f, r * 0.55f}, {mad(o, w, l * 0.6f), r * 0.30f, r * 0.45f, r * 0.45f}, {mad(o, w, l), 0.f, 0.f, 0.f}), up, (Form){.rings = 3, .sides = 4});
        }
    }
    insect_ungrown(b, was);
}

void insect_hand(Bug *b, V3 at, V3 tip, V3 inner, V3 up, float w, float h, const char *parent, int teeth) {
    Mem *m = b->m; V3 d = sub(tip, at), way = unit(d); float far = len(d); inner = unit(sub(inner, mul(way, dot(inner, way))));
#define P_(t, i, u) add(add(mad(at, way, far * (t)), mul(inner, i)), mul(up, u))
    insect_bone(b, "hand_*", parent, at); insect_bone(b, "finger_*", "hand_*", P_(0.50f, w * 0.42f, 0.f));
    insect_on(b, "hand_*", INSECT_SHELL); b->ring = 0.f;
    insect_hull(b, RINGS({P_(-0.03f, 0.f, 0.f), 0.f, 0.f, 0.f}, {P_(0.05f, 0.f, 0.f), w * 0.36f, h * 0.40f, h * 0.40f}, {P_(0.20f, w * 0.04f, 0.f), w * 0.82f, h * 0.86f, h * 0.80f}, {P_(0.38f, w * 0.05f, 0.f), w, h, h * 0.92f}, {P_(0.52f, -w * 0.05f, 0.f), w * 0.78f, h * 0.80f, h * 0.74f}, {P_(0.62f, -w * 0.30f, 0.f), 0.f, 0.f, 0.f}), up, (Form){.rings = 13, .sides = 18, .square = 2.2f});
    // The finger that stands still, and the one that shuts on it: both bend to each other at their points.
    for (int k = 0; k < 2; k++) {
        float s = k ? 1.f : -1.f, base = k ? 0.48f : 0.44f, thick = w * (k ? 0.36f : 0.42f); V3 at_[5];
        const float along_[5] = {base, 0.62f, 0.76f, 0.90f, k ? 0.985f : 1.f}, off_[5] = {k ? 0.42f : -0.42f, k ? 0.66f : -0.52f, k ? 0.62f : -0.46f, k ? 0.36f : -0.24f, k ? 0.02f : 0.04f};
        for (int i = 0; i < 5; i++) at_[i] = P_(along_[i], w * off_[i], 0.f);
        b->on = k ? "finger_*" : "hand_*"; b->stuff = INSECT_SHELL; b->ring = 1.f;
        insect_hook(b, KEPT(V3s, at_[0], at_[1], at_[2], at_[3], at_[4]), up, thick, 0.f, 0.86f, 10);
        b->stuff = INSECT_CLAW;
        if (b->fine > 0.4f) for (int i = 0; i < teeth; i++) {
            // Blunt knobs, larger and smaller by turns.
            float t = 0.60f + 0.32f * (float)i / (float)teeth, x = (t - 0.62f) / 0.28f, o = k ? 0.66f - 0.30f * x * x : -0.52f + 0.28f * x * x, r = thick * (i % 3 == 1 ? 0.34f : 0.22f) * (1.15f - 0.5f * x);
            insect_ball(b, P_(t, w * o - s * thick * (1.f - powf(withinf((t - base) / (1.f - base), 0.f, 1.f), 1.35f)) * 0.80f, 0.f), v3(r, r, r), inner, 4, 6);
        }
    }
    b->ring = 0.f;
#undef P_
}

void insect_horned(Bug *b, V3 at, V3 way, float long_, float r) {
    if (b->r->horn <= 0.) return;
    Mem *m = b->m; float l = long_ * s_of(b->r->horn); V3 w = unit(way), up = v3(0.f, 0.f, 1.f), back = v3(0.f, 1.f, 0.f);
    b->stuff = INSECT_SHELL;
    insect_hook(b, KEPT(V3s, mad(at, w, -r), mad(at, w, l * 0.3f), add(mad(at, w, l * 0.66f), mul(up, l * 0.12f)), add(mad(at, w, l * 0.92f), add(mul(up, l * 0.34f), mul(back, l * 0.10f)))), back, r * sqrtf(s_of(b->r->horn)), 0.f, 0.85f, 10);
}

/// Thorns down the back of plates, for one that shall look worse than it is.
void insect_ridged(Bug *b, Rings r, V3 up, size_t plates, const char *name, float size, Floats cuts) {
    float much = s_of(b->r->spikes) - 1.25f; Mem *m = b->m;
    if (much <= 0.f) return;
    for (size_t i = 0; i < plates; i++) FOR(float, a, -34.f, 0.f, 34.f) {
        float u = X(v2(AT(cuts, i), 0.f)) * 0.25f + AT(cuts, i + 1) * 0.75f; Ring g = insect_ring(&r, u); V3 x = v3(1.f, 0.f, 0.f), out = add(mul(x, sinf(rad(a))), mul(up, cosf(rad(a))));
        insect_on(b, plates > 1 ? rig_words(m, name, i + 1) : name, INSECT_CLAW);
        insect_spike(b, add(g.at, add(mul(x, sinf(rad(a)) * g.w), mul(up, cosf(rad(a)) * g.up))), unit(add(out, v3(0.f, 0.7f, 0.f))), size * leastf(much, 2.f) * (a == 0.f ? 1.f : 0.65f) * (0.6f + g.w * 3.f), size * 0.20f, v3(0.f, 0.6f, 0.f));
    }
}
