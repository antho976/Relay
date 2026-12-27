// No face is the same on both sides. A head is made even, half by half, and then pushed about by a millimetre or two: a brow higher, the nose
// a little to one side, a mouth that hangs lower at one end, one lid further down. A number says which; a broken nose is bent by the same
// means. The C of src/rig/human/uneven.rs.
#include "human/head.h"
#include "tex/noise.h"

/// Which way, and never nothing at all.
static float die(const HumanRecipe *h, int k, float much) { float v = noise_unit(noise_hash(k, 5, 17, human_own(h))) * 2.f - 1.f; return much * copysignf(1.f, v) * (0.35f + 0.65f * fabsf(v)); }
/// The places are the usual head's; this one's may be a little elsewhere.
static V3 moved(const RHumanFace *f, V3 q, V3 to) { return add(q, mul(sub(sub(to, f->at), mul(q, f->cm)), 1.f / f->cm)); }
#define PULL(q, ...) do { u.pull[n][0] = q; copy(&u.pull[n][1], (const V3[2]){__VA_ARGS__}, 2 * sizeof(V3)); n++; } while (0)
/// The middle of an egg, its half sizes and how far that goes, on the usual head in centimetres, both sides told apart.
bool uneven_new(const HumanRecipe *h, const RHumanFace *f, Uneven *out) {
    float x = human_face(h, "uneven"), bend = human_face(h, "nose_bend");
    float much = (x < 0.f ? 1.f + mostf(x, -1.f) : 1.f + 1.6f * x) * (brute_of(h->kind) ? 2.2f : 1.f);
    if (much < 1e-3f && fabsf(bend) < 1e-3f) return false;
#define DIE(k) die(h, k, much)
    V3 nose = moved(f, v3(0.f, -11.2f, -3.9f), f->nose), mouth = moved(f, v3(0.f, -9.8f, -7.2f), f->mouth.c[1]), ear = moved(f, v3(6.9f, 0.8f, -1.f), f->ear), chin = moved(f, v3(0.f, -9.f, -11.f), f->chin);
    V3 corner = moved(f, v3(2.6f, -8.9f, -7.2f), f->mouth.c[0]), brow = v3(3.3f, -9.f, 2.4f), cheek = v3(4.8f, -7.f, -3.4f);
    float up = DIE(1), tip = DIE(2), hang = DIE(3), jaw = DIE(4), lid = DIE(13);
    Uneven u = {.at = f->at, .cm = f->cm, .eye = f->eye, .ball = f->ball, .lids = {0.075f * mostf(lid, 0.f), 0.075f * mostf(-lid, 0.f)}};
    int n = 0;
    PULL(brow, {{3.2f, 3.2f, 1.9f}}, {{0.f, 0.f, 0.12f * up}});
    PULL(over_x(brow), {{3.2f, 3.2f, 1.9f}}, {{0.f, 0.f, -0.07f * up}});
    // The nose leans, and where it was broken it goes out and comes back.
    PULL(nose, {{2.6f, 3.4f, 3.4f}}, {{0.10f * tip - 0.20f * bend, 0.f, 0.f}});
    PULL(v3(0.f, -10.4f, nose.c[2] + 2.5f), {{1.9f, 2.8f, 2.0f}}, {{0.36f * bend, 0.10f * fabsf(bend), 0.f}});
    PULL(v3(0.f, -10.2f, nose.c[2] + 2.0f), {{1.1f, 1.6f, 1.1f}}, {{0.f, -0.16f * fabsf(bend), 0.f}});
    PULL(corner, {{2.3f, 2.6f, 1.7f}}, {{0.f, 0.f, 0.10f * hang}});
    PULL(over_x(corner), {{2.3f, 2.6f, 1.7f}}, {{0.f, 0.f, -0.06f * hang}});
    PULL(mouth, {{4.4f, 3.6f, 2.6f}}, {{0.05f * tip, 0.f, 0.f}});
    PULL(v3(chin.c[0], chin.c[1] + 2.f, chin.c[2] + 1.f), {{6.5f, 7.0f, 4.6f}}, {{0.14f * jaw, 0.f, 0.f}});
    PULL(v3(5.4f, -2.4f, -7.2f), {{3.f, 4.f, 3.4f}}, {{0.11f * DIE(5), 0.f, 0.f}});
    PULL(v3(-5.4f, -2.4f, -7.2f), {{3.f, 4.f, 3.4f}}, {{0.11f * DIE(6), 0.f, 0.f}});
    PULL(cheek, {{3.f, 3.4f, 2.8f}}, {{0.f, -0.11f * DIE(7), 0.05f * DIE(8)}});
    PULL(over_x(cheek), {{3.f, 3.4f, 2.8f}}, {{0.f, 0.09f * DIE(7), 0.f}});
    PULL(ear, {{3.6f, 3.8f, 5.6f}}, {{0.10f * DIE(9), 0.08f * DIE(10), 0.13f * DIE(11)}});
    PULL(over_x(ear), {{3.6f, 3.8f, 5.6f}}, {{0.10f * DIE(12), 0.f, -0.05f * DIE(11)}});
#undef DIE
    *out = u;
    return true;
}
/// Where a place of the even head goes.
V3 uneven_on(const Uneven *u, V3 p) {
    V3 q = mul(sub(p, u->at), 1.f / u->cm), d = v3(0.f, 0.f, 0.f);
    for (int i = 0; i < 15; i++) {
        const V3 *w = u->pull[i];
        float k = -0.f;
        for (int j = 0; j < 3; j++) { float x = (q.c[j] - w[0].c[j]) / w[1].c[j]; k += x * x; }
        if (k < 1.f) d = add(d, mul(w[2], (1.f - k) * (1.f - k)));
    }
    bool left = p.c[0] >= 0.f;
    V3 eye = v3(left ? u->eye.c[0] : -u->eye.c[0], u->eye.c[1], u->eye.c[2]), e = sub(p, eye);
    float off = len(e) / u->ball;
    // The eyes stay as they are, and what lies on them.
    V3 to = add(p, mul(d, u->cm * easef((off - 1.18f) / 0.9f)));
    float turn = u->lids[!left] * (1.f - easef((off - 1.15f) / 0.55f)) * easef((e.c[2] / u->ball + 0.05f) / 0.35f);
    if (turn > 1e-5f) {
        // Round the ball, down.
        float s = sinf(turn), c = cosf(turn);
        V3 o = sub(to, eye);
        to = add(eye, v3(o.c[0], o.c[1] * c - o.c[2] * s, o.c[2] * c + o.c[1] * s));
    }
    return to;
}
/// And how it faces there.
V3 uneven_up(const Uneven *u, V3 p, V3 n) {
    if (n.c[0] == 0.f && n.c[1] == 0.f && n.c[2] == 0.f) return n;
    float e = 0.02f * u->cm;
    V3 t[3], x = v3(1.f, 0.f, 0.f), y = v3(0.f, 1.f, 0.f), z = v3(0.f, 0.f, 1.f);
    for (int k = 0; k < 3; k++) { V3 a = p, b = p; a.c[k] += e; b.c[k] -= e; t[k] = mul(sub(uneven_on(u, a), uneven_on(u, b)), 0.5f / e); }
    if (len(sub(t[0], x)) + len(sub(t[1], y)) + len(sub(t[2], z)) < 1e-4f) return n;
    return unit(add(mul(cross(t[1], t[2]), n.c[0]), add(mul(cross(t[2], t[0]), n.c[1]), mul(cross(t[0], t[1]), n.c[2]))));
}
