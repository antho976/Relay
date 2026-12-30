// The head of a stylised person: its skull, face and ears as shapes under one skin, then what a skin alone cannot be: lids cut open round
// separate eyes, lips that part, teeth and a tongue behind them, lashes and brows, and the shapes a face makes. Numbers are centimetres on a
// head 23 cm tall, from the point between the eyes above the ears' openings: x to its left, y to its back, z up. The C of
// src/rig/human/head.rs; what is asked of a face alone is in stuff/face.c.
#include "base/sort.h"
#include "human/head.h"
#include "human/speak.h"

#define PI_ 3.14159265358979323846264338327950288f
#define ROT(a, b, c) d3(a, b, c)
static inline float square(float x) { return x * x; }
static V3 off_eye(const RHumanFace *f, V3 q) { float s = sinf(f->tilt), c = cosf(f->tilt); return add(f->eye, mul(v3(q.c[0] * c - q.c[1] * s, -q.c[2], q.c[1] * c + q.c[0] * s), f->lid)); }

typedef struct { RHumanFace of; float more[2]; } Pressed;
/// How far the lips stand out of the face at a place, `more` in centimetres above and below.
static float lip_out(const void *with, V3 p) {
    const Pressed *w = with;
    const RHumanFace *f = &w->of;
    float end = f->mouth.c[0].c[0], t = fabsf(p.c[0]) / end, v = p.c[2] - facial_lips_at(f, p.c[0]), a = fabsf(v);
    V2 red = facial_lip_high(f, p.c[0]);
    float high = red.c[v > 0.f ? 0 : 1], most_ = w->more[v > 0.f ? 0 : 1], round = powf(mostf(1.f - t * t, 0.f), 0.55f), roll;
    // Rolled out from the line between them, flatter toward the edge, which is a small ridge of its own.
    float s = a / mostf(high, f->cm * 0.05f);
    if (s < 1.f) { float up = leastf(s / 0.42f, 1.f); roll = 0.8f + 0.2f * (1.f - (1.f - up) * (1.f - up)) - 0.42f * square(mostf((s - 0.42f) / 0.58f, 0.f)); }
    else roll = 0.58f * (1.f - easef((a - high) / (0.5f * f->cm)));
    float part = 0.03f * expf(-square(a / (0.15f * f->cm))) * easef((1.12f - t) / 0.2f);
    return (most_ * round * roll - part) * f->cm;
}
/// The fold of the upper lid.
static float lid_fold(const void *with, V3 q) {
    const Pressed *w = with;
    const RHumanFace *f = &w->of;
    V3 e = facial_at_eye(f, q);
    if (e.c[2] < 0.f || fabsf(e.c[0]) > 1.25f) return 0.f;
    float over = (e.c[1] - facial_rims(f, e.c[0]).c[0] - 0.30f - 0.06f * (1.f - e.c[0] * e.c[0])) / 0.13f;
    return -w->more[0] * f->cm * expf(-over * over) * easef((1.25f - fabsf(e.c[0])) / 0.5f);
}
static FleshWhat press_of(Mem *m, PressAt at, const RHumanFace *f, float a, float b) {
    size_t cap = 0;
    Pressed *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
    *w = (Pressed){*f, {a, b}};
    return (FleshWhat){FLESH_PRESS, 0.f, at, w, false};
}
static FleshShape egg_in(V3 at, V3 r, const V3 turn[3]) { Form f = {.is = FORM_EGG, .a = at, .b = r}; copy(f.turn, turn, sizeof f.turn); return as_form(f); }
static FleshShape egg_of(V3 at, V3 r, D3 rot) { V3 t[3]; grow_rows(rot, t); return egg_in(at, r, t); }

/// The outer ear: a plate that stands off the head, its rolled rim, the ridge inside it, the hollow that leads in, and the lobe. Drawn out to
/// a point for those that have one.
typedef struct { BodyMake *m; V3 at, turn[3]; float k, point; } Ear;
static V3 ear_at(const Ear *e, float a, float b, float o) {
    // The point draws its upper half up and back.
    float t = withinf((b - 0.6f) / 2.6f, 0.f, 1.f), k = e->k;
    a = a * (1.f - 0.45f * e->point * t) + 1.6f * e->point * t * t;
    b = b + 3.4f * e->point * t * t;
    return add(e->at, add(mul(e->turn[0], a * k), add(mul(e->turn[1], b * k), mul(e->turn[2], o * k))));
}
static void plate(const Ear *e, V3 a, V3 r, float melt) { body_put(e->m, egg_in(a, mul(r, e->k), e->turn), flesh_join(melt * e->k), true); }
static void ears(BodyMake *m, V3 at, float k, float out, float point) {
    // Back and a little outward; up and a little back; out of the ear's face.
    float off = 0.42f + 0.32f * out, s = sinf(off), c = cosf(off);
    V3 back = v3(s, c, 0.f), up = unit(v3(0.10f, 0.16f + 0.35f * point, 1.f)), face = unit(cross(back, up));
    if (face.c[0] < 0.f) face = mul(face, -1.f);
    Ear own = {m, at, {back, up, face}, k, point}, *e = &own;
#define Q(a, b, o) ear_at(e, a, b, o)
    // The plate, a little cupped.
    plate(e, Q(0.55f, 0.55f, 0.0f), v3(1.55f, 2.45f, 0.34f), 0.35f);
    plate(e, Q(0.15f, -1.2f, 0.0f), v3(1.0f, 1.6f, 0.38f), 0.4f);
    if (point > 0.05f) body_bar(m, Q(0.5f, 1.9f, 0.f), Q(0.55f, 3.0f, 0.02f), 0.5f * k, 0.24f * k, 0.5f * k, true);
    // Where it joins the head.
    body_bar(m, Q(-0.45f, 1.3f, -0.35f), Q(-0.5f, -1.4f, -0.35f), 0.5f * k, 0.5f * k, 0.7f * k, true);
    static const float RIM[8][4] = {{-0.62f, 0.35f, 0.20f, 0.26f}, {-0.60f, 1.50f, 0.26f, 0.30f}, {-0.10f, 2.50f, 0.26f, 0.33f}, {0.75f, 2.90f, 0.26f, 0.34f}, {1.60f, 2.40f, 0.28f, 0.34f}, {1.98f, 1.30f, 0.30f, 0.33f}, {1.80f, 0.00f, 0.26f, 0.31f}, {1.25f, -1.20f, 0.18f, 0.32f}};
    for (int i = 0; i < 7; i++) { const float *a = RIM[i], *b = RIM[i + 1]; body_bar(m, Q(a[0], a[1], a[2]), Q(b[0], b[1], b[2]), a[3] * k, b[3] * k, 0.25f * k, true); }
    // The lobe, the ridge inside the rim, and the flap before the opening.
    plate(e, Q(0.20f, -2.25f, 0.08f), v3(0.85f, 0.85f, 0.42f), 0.5f);
    static const float RIDGE[3][3] = {{0.80f, 1.30f, 0.28f}, {0.98f, 0.10f, 0.30f}, {0.45f, -1.20f, 0.30f}};
    for (int i = 0; i < 2; i++) { const float *a = RIDGE[i], *b = RIDGE[i + 1]; body_bar(m, Q(a[0], a[1], 0.24f), Q(b[0], b[1], 0.26f), a[2] * k, b[2] * k, 0.3f * k, true); }
    body_egg(m, Q(-0.62f, -0.45f, 0.24f), all3(0.36f * k), ROT(0., 0., 0.), 0.35f * k, true);
    // The hollow.
    body_put(m, egg_in(Q(0.12f, -0.15f, 0.50f), v3(0.62f * k, 0.95f * k, 0.52f * k), e->turn), flesh_take(0.3f * k), true);
#undef Q
}

RHumanFace mien_pieces(BodyMake *m, const HumanRecipe *h, SkelBones b) {
    float masc = (float)h->masc, old = human_old(h), young = human_young(h), heavy = ((float)least(h->weight, 1.) - 0.5f) * 2.f, lean = mostf(-heavy, 0.f);
    heavy = mostf(heavy, 0.f);
#define F(n) human_face(h, n)
    m->part = part_of(PART_HEAD);
    // The template's head stands on its bone at the chin's height.
    V3 head = body_bone(b, "head");
    float cm = ((float)h->height - head.c[2]) / 23.2f;
    V3 at = v3(0.f, head.c[1] + 1.4f * cm, head.c[2] + 11.7f * cm);
#define P(x, y, z) add(at, v3((x) * cm, (y) * cm, (z) * cm))
#define R3(x, y, z) v3((x) * cm, (y) * cm, (z) * cm)

    // ---- skull
    float skull = 1.f + 0.09f * F("skull") + 0.05f * young, fore = F("forehead") + 0.35f * young;
    float jaw = 1.f + 0.16f * F("jaw_wide") + 0.17f * (masc - 0.5f) - 0.05f * young + 0.05f * heavy;
    // The lower face is longer or shorter from the eyes down.
    float down = 1.f + 0.12f * F("jaw_long") - 0.10f * young + 0.05f * (masc - 0.5f);
#define Z(z) ((z) * down)                                           /* only ever asked of what is under the eyes */
    body_egg(m, P(0.f, 0.9f, 2.9f), R3(7.4f * skull, 9.2f * skull, 8.6f * skull), ROT(0., 0., 0.), 1.5f * cm, false);
    body_egg(m, P(0.f, -2.9f, 3.2f + 0.4f * fore), R3(6.4f * skull, 6.45f * (1.f + 0.03f * fore), 6.2f * skull), ROT(0., 0., 0.), 2.0f * cm, false);
    // ---- face, from the brow to the chin
    float chinned = F("chin"), narrow = 0.45f + 0.55f * jaw;
#define RING(at, x, front, back, sq) (Ring){(at) * cm, {(x) * cm, (x) * cm, (front) * cm, (back) * cm}, {0.f, 0.f}, sq}
    RingList face_ = {0};
    PUSH(m->m, face_, RING(0.f, 6.45f, 5.35f, 4.f, 2.2f));
    PUSH(m->m, face_, RING(-Z(-2.0f) + 1.5f, 6.25f + 0.25f * F("cheekbones"), 5.05f, 4.f, 2.3f));
    PUSH(m->m, face_, RING(-Z(-4.5f) + 1.5f, 5.75f * narrow + 0.35f * heavy, 5.35f, 4.f, 2.25f));
    PUSH(m->m, face_, RING(-Z(-6.6f) + 1.5f, 4.95f * narrow + 0.45f * heavy, 5.60f, 3.8f, 2.2f));
    PUSH(m->m, face_, RING(-Z(-8.6f) + 1.5f, 3.95f * jaw + 0.45f * heavy, 5.55f, 3.0f, 2.1f));
    PUSH(m->m, face_, RING(-Z(-9.9f) + 1.5f, 2.75f * jaw + 0.35f * heavy, 5.2f + 0.25f * chinned, 1.6f, 2.1f));
#undef RING
    body_put(m, as_limb(limb_new(m->m, P(0.f, -3.5f, 1.5f), v3(0.f, 0.f, -1.f), v3(1.f, 0.f, 0.f), face_, (const float[2]){1.2f * cm, 1.1f * cm})), flesh_join(1.6f * cm), false);
    // The jaw's edge, from under the ear to the chin.
    V3 gonion = P(4.35f * jaw + 0.12f * masc, -1.5f, Z(-6.5f - 0.5f * masc)), chin = P(0.f, -8.25f - 0.5f * chinned - 0.2f * (masc - 0.5f) + 0.3f * young, Z(-10.0f - 0.35f * chinned));
    body_bar(m, gonion, P(1.25f * jaw, -7.5f - 0.3f * chinned, Z(-10.0f)), (0.85f + 0.25f * masc) * cm, 1.05f * cm, 2.2f * cm, true);
    body_bar(m, P(5.35f * (0.5f + 0.5f * jaw), -0.9f, -2.5f), gonion, 0.95f * cm, 0.95f * cm, 1.8f * cm, true);
    body_egg(m, chin, R3(1.45f + 0.75f * masc + 0.2f * chinned, 1.45f + 0.12f * chinned, 1.25f), ROT(0., 0., 0.), 1.7f * cm, false);
    if (heavy > 0.1f) body_egg(m, P(0.f, -5.0f, Z(-10.9f)), R3(3.6f, 3.2f, 1.6f + 1.2f * heavy), ROT(0., 0., 0.), 2.5f * cm, false);
    // ---- mouth: a mound, then the lips on it
    float out = F("mouth_out"), mw = (2.45f + 0.65f * F("mouth_wide") + 0.12f * masc - 0.25f * young) * 1.0f, my = -9.45f - 0.45f * out, mz = Z(-7.0f);
    body_egg(m, P(0.f, -6.9f - 0.4f * out, mz + 0.5f), R3(3.2f, 2.95f, 3.0f), ROT(0., 0., 0.), 1.6f * cm, false);
    float full = 1.f + 0.55f * F("lips") - 0.36f * (masc - 0.5f) - 0.35f * old, lips[2] = {0.74f * mostf(full, 0.25f), 0.94f * mostf(full, 0.25f)};
    V3 corner = P(mw, my + 1.35f, mz + 0.02f);

    // ---- nose
    float nl = F("nose_long") + 0.45f * (masc - 0.5f) - 0.55f * young + 0.12f * old, nw = 1.f + 0.32f * F("nose_wide") + 0.24f * (masc - 0.5f);
    float hump = F("nose_bridge") + 0.35f * (masc - 0.5f) - 0.8f * young, up = F("nose_tip") + 0.25f * (1.f - masc) + 0.5f * young;
    float tip_z = Z(-4.05f) - 0.45f * nl + 0.30f * up, tip_y = -11.35f - 0.95f * nl - 0.12f * (masc - 0.5f);
    // A wedge out of the face: narrow along its ridge, deeper and wider down to the tip.
    V3 root = P(0.f, -8.45f, 1.1f), foot = P(0.f, -9.15f, tip_z - 0.25f);
    float long_ = len(sub(foot, root)), deep_ = (-9.15f - tip_y) - 0.55f, slim = sqrtf(nw);
    const float wedge[5][3] = {{0.f, 0.80f, 0.42f + 0.10f * hump}, {0.22f, 0.78f, 0.60f + 0.30f * hump}, {0.5f, 0.92f * slim, 0.62f * deep_ + 0.36f * hump}, {0.8f, 1.0f * nw, 0.95f * deep_ + 0.08f * hump}, {1.f, 1.0f * nw, 0.98f * deep_}};
    RingList nose_ = {0};
    for (int i = 0; i < 5; i++) { const float *w = wedge[i]; PUSH(m->m, nose_, ((Ring){w[0] * long_, {w[1] * cm, w[1] * cm, mostf(w[2], 0.3f) * cm, 0.9f * cm}, {0.f, 0.f}, 1.8f})); }
    body_put(m, as_limb(limb_new(m->m, root, sub(foot, root), v3(1.f, 0.f, 0.f), nose_, (const float[2]){0.8f * cm, 0.35f * cm})), flesh_join(0.75f * cm), false);
    body_egg(m, P(0.f, tip_y + 0.75f, tip_z), R3(0.88f * slim, 0.85f, 0.78f), ROT(0., 0., 0.), 0.55f * cm, false);
    V3 tip = P(0.f, tip_y, tip_z);
    body_egg(m, P(1.02f * nw, tip_y * 0.45f - 9.3f * 0.55f, tip_z - 0.18f), R3(0.52f * slim, 0.95f, 0.58f), ROT(0., 0., -14.), 0.42f * cm, true);
    body_bar(m, P(0.f, tip_y + 0.6f, tip_z - 0.55f), P(0.f, tip_y + 1.9f + 0.5f * nl, tip_z - 0.95f), 0.34f * cm, 0.42f * cm, 0.4f * cm, false);

    // ---- ears
    float es = (1.f + 0.38f * F("ears") + 0.09f * old - 0.02f * young) * (0.86f + 0.08f * masc);
    V3 ear = P(6.75f * (0.45f + 0.55f * skull), 1.15f, -1.0f);
    ears(m, ear, es * cm, F("ears_out"), mostf(F("ears_point"), 0.f));

    // ---- eyes: sockets, then the lids as a ball that is cut open later
    float size = 1.f + 0.42f * F("eye_size") + 0.12f * young + 0.10f * (0.5f - masc), deep = F("eye_deep") + 0.3f * (masc - 0.5f) - 0.3f * young + 0.15f * old;
    float ball = 1.31f * size, lid = ball + 0.11f * (0.6f + 0.4f * size), ex = 3.15f + 0.42f * F("eye_wide") + 0.22f * (size - 1.f) * 3.f, ey = -8.42f + 0.35f * deep + lid * 0.98f;
    V3 eye = P(ex, ey, 0.f);
    body_raise(m, P(ex + 0.1f, -9.0f, -0.15f), R3(2.7f * sqrtf(size), 3.4f, 2.1f * sqrtf(size)), ROT(0., 0., 18.), -(0.52f + 0.30f * deep) * cm, true);
    // The inner corner lies deeper, beside the nose.
    body_raise(m, P(1.35f, -9.0f, 0.15f), R3(0.95f, 1.8f, 1.4f), ROT(0., 0., 0.), -0.34f * cm, true);
    body_egg(m, eye, all3(lid * cm), ROT(0., 0., 0.), 0.60f * cm, true);
    float open = 1.f + 0.38f * F("eye_open") - 0.16f * old;
    RHumanFace face = {.at = at, .cm = cm, .eye = eye, .ball = ball * cm, .lid = lid * cm, .open = v3(0.41f * open - 0.10f * F("lids"), 0.36f * open, 0.89f), .tilt = 0.07f + 0.16f * F("eye_tilt") - 0.05f * old,
        .mouth = {{corner, P(0.f, my, mz)}}, .lips = {{lips[0], lips[1]}}, .nose = tip, .nose_wide = nw, .cheek = P(4.5f, -7.6f, Z(-3.6f)), .ear = ear, .ear_size = es, .chin = chin,
        .hinge = P(5.6f, -0.6f, -1.8f), .jaw = 0.26f, .iris = FACE_IRIS};

    // ---- what is raised and dented
    float brow = 0.16f + 0.55f * mostf(F("brow"), -0.3f) + 0.36f * (masc - 0.5f) - 0.12f * young;
    body_raise(m, P(2.6f, -8.9f, 1.95f - 0.15f * masc), R3(2.5f, 2.4f, 1.15f), ROT(0., -4., 10.), brow * cm, true);
    body_raise(m, P(4.9f, -7.7f, 1.55f), R3(1.7f, 2.0f, 1.25f), ROT(0., 0., 0.), brow * 0.7f * cm, true);
    body_raise(m, P(0.f, -9.2f, 1.9f), R3(1.5f, 1.8f, 1.2f), ROT(0., 0., 0.), brow * 0.45f * cm, false);
    // Temples, cheek bones, the hollow and the fullness of the cheek.
    body_raise(m, P(6.6f, -4.6f, 2.4f), R3(2.2f, 3.2f, 3.0f), ROT(0., 0., 0.), -(0.28f + 0.2f * lean + 0.15f * old - 0.25f * young) * cm, true);
    float bones = 0.42f + 0.42f * F("cheekbones") + 0.12f * lean - 0.25f * young - 0.1f * heavy;
    body_raise(m, P(4.9f, -7.0f, Z(-2.7f)), R3(2.5f, 3.0f, 1.7f), ROT(0., -14., 30.), bones * cm, true);
    float full_cheek = 0.55f * F("cheeks") + 0.6f * heavy + 0.55f * young + 0.35f * (0.5f - masc) - 0.55f * lean - 0.25f * old - 0.06f;
    body_raise(m, P(4.35f, -7.2f, Z(-5.4f)), R3(2.6f, 3.2f, 2.6f), ROT(0., 0., 0.), full_cheek * 0.8f * cm, true);
    body_raise(m, P(5.3f, -5.4f, Z(-5.6f)), R3(2.0f, 3.0f, 2.4f), ROT(0., 0., 0.), -(0.20f + 0.2f * lean + 0.12f * F("cheekbones")) * (1.f - heavy) * (1.f - young) * cm, true);
    // From the wings of the nose past the mouth, deeper with age.
    float fold = 0.07f + 0.20f * old + 0.05f * heavy;
    body_ridge(m, (const V3[]){P(1.65f * nw, -9.9f, tip_z + 0.1f), P(2.75f, -9.4f, Z(-5.6f)), P(3.2f, -8.7f, mz + 0.1f)}, 3, 0.62f * cm, -fold * cm, true);
    if (old > 0.2f) {
        body_ridge(m, (const V3[]){P(2.9f, -8.6f, mz - 0.6f), P(2.9f, -8.3f, Z(-8.7f))}, 2, 0.6f * cm, -0.16f * old * cm, true);
        body_raise(m, P(3.9f, -6.6f, Z(-9.0f)), R3(1.6f, 2.4f, 1.5f), ROT(0., 0., 0.), 0.45f * old * cm, true);
        body_raise(m, P(ex, -8.6f, -1.75f), R3(1.8f, 1.6f, 0.8f), ROT(0., 0., 0.), 0.20f * old * cm, true);
    }
    // The groove under the nose, that under the lower lip, and the corners of the mouth.
    body_raise(m, P(0.f, my - 0.35f, (tip_z - 0.9f + mz + lips[0]) / 2.f), R3(0.45f, 1.2f, 0.95f), ROT(0., 0., 0.), -0.14f * cm, false);
    body_raise(m, P(0.f, my, mz - lips[1] - 0.55f), R3(2.3f, 1.9f, 0.95f), ROT(0., 0., 0.), -0.26f * cm, false);
    body_raise(m, P(mw + 0.12f, my + 1.2f, mz), R3(1.1f, 1.6f, 0.9f), ROT(0., 0., 0.), -0.12f * cm, true);
    body_put(m, egg_of(P(0.f, my, mz), R3(mw + 0.8f, 2.4f, 2.0f), ROT(0., 0., 0.)), press_of(m->m, lip_out, &face, 0.40f + 0.10f * full, 0.40f + 0.16f * full), false);
    body_raise(m, add(chin, v3(0.f, -1.2f * cm, 0.1f * cm)), R3(0.45f, 0.9f, 0.7f), ROT(0., 0., 0.), -0.10f * mostf(masc - 0.4f, 0.f) * cm, false);
    // The fold of the upper lid, and the lid's own fullness over it.
    body_put(m, egg_of(eye, all3(lid * 1.7f * cm), ROT(0., 0., 0.)), press_of(m->m, lid_fold, &face, 0.13f - 0.05f * old, 0.f), true);
    body_raise(m, P(ex + 0.35f, -8.75f, 1.3f * sqrtf(size)), R3(2.1f, 1.7f, 0.75f), ROT(0., 6., 0.), (0.13f + 0.25f * F("lids") + 0.22f * old) * cm, true);
    // Nostrils last: they go in from below.
    body_put(m, egg_of(P(0.60f * nw, tip_y * 0.55f - 9.3f * 0.45f, tip_z - 0.95f), R3(0.30f * nw, 0.52f, 0.52f), ROT(-18., 12., -14.)), flesh_take(0.22f * cm), true);

    static const float BROW[5][4] = {{1.35f, 1.72f, 0.f, -9.1f}, {2.4f, 1.98f, 0.6f, -9.0f}, {3.6f, 2.12f, 1.0f, -8.6f}, {4.65f, 1.88f, 0.75f, -8.0f}, {5.4f, 1.45f, 0.35f, -7.2f}};
    float arch = 0.24f * (1.f - masc) + 0.04f;
    for (int i = 0; i < 5; i++) { const float *q = BROW[i]; PUSH(m->m, face.brow, P(q[0] + (ex - 3.15f), q[3], q[1] + arch * q[2] + 0.15f * (size - 1.f) * 4.f - 0.25f * mostf(F("brow"), 0.f) - 0.16f)); }
#undef F
#undef P
#undef R3
#undef Z
    return face;
}

// ------------------------------------------------------------------ cut open
#define TRI(s, a, b, c) PUSH(m, (s)->tris, ((Tri){{a, b, c}}))
void mien_lids(Mem *m, Rind *s, MienMarks *marks, Edges rims, V3 eye, V3 ahead, float ball) {
    Map3 done = {0};
    for (size_t i = 0; i < rims.n; i++) {
        uint32_t at[2];
        for (int k = 0; k < 2; k++) {
            uint32_t v = AT(rims, i).v[k];
            at[k] = map_get(&done, v, 0, 0);
            if (at[k] != UINT32_MAX) continue;
            V3 p = AT(s->at, v), d = unit(sub(p, eye)), side = unit(sub(d, mul(ahead, dot(d, ahead))));
            at[k] = (uint32_t)s->at.n;
            map_set(m, &done, v, 0, 0, at[k]);
            PUSH(m, s->at, add(eye, mul(d, ball * 1.012f)));
            PUSH(m, s->at, add(eye, mul(unit(add(d, mul(side, 0.22f))), ball * 0.985f)));
            for (int j = 0; j < 2; j++) PUSH(m, *marks, ((MienMark){.has_lid = true, .lid = p}));
        }
        uint32_t a = AT(rims, i).v[0], b = AT(rims, i).v[1], x = at[0], y = at[1];
        TRI(s, b, a, x);
        TRI(s, b, x, y);
        TRI(s, y, x, x + 1);
        TRI(s, y, x + 1, y + 1);
    }
}
static float over_lips(const void *of, V3 p) {
    const RHumanFace *f = of;
    V3 end = f->mouth.c[0];
    return p.c[1] < end.c[1] + 0.8f * f->cm && p.c[0] < end.c[0] + 0.9f * f->cm && fabsf(p.c[2] - end.c[2]) < 1.5f * f->cm ? p.c[2] - facial_lips_at(f, p.c[0]) : NAN;
}
static float near_eye(const void *of, V3 p) { const RHumanFace *f = of; return len(sub(p, f->eye)) < f->lid * 1.5f ? facial_in_eye(f, p) : -f->lid; }
static uint32_t inner(Mem *m, Rind *s, MienMarks *marks, V3 p, float down) {
    PUSH(m, s->at, p);
    PUSH(m, *marks, ((MienMark){.has_inside = true, .inside = down}));
    return (uint32_t)s->at.n - 1;
}
/// Cuts the skin along the line between the lips and hangs the mouth's inside in the cut.
static void mouth(Mem *m, Rind *s, const RHumanFace *f, MienCut *cut, unsigned threads) {
    MienMarks *marks = &cut->at;
    V3 end = f->mouth.c[0];
    float cm = f->cm;
    PlaceNumber over = {over_lips, f};
    Flags up = {0}, on = {0}, of = {0};
    rind_score(m, s, over, cm * 0.09f, &up, &on, threads);
    while (marks->n < s->at.n) PUSH(m, *marks, ((MienMark){0}));
    // Only where a triangle over the line meets one under it: a point that lies on it by chance is one side's.
    Map3 met = {0};
#define SIDE_OF(t) (AT(up, t) ? 1u : 2u)
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3], lo = a < b ? a : b, hi = a < b ? b : a;
        if (!AT(on, a) || !AT(on, b)) continue;
        uint32_t was = map_get(&met, lo, hi, 0);
        map_set(m, &met, lo, hi, 0, (was == UINT32_MAX ? 0 : was) | SIDE_OF(t));
    }
    FILL(on, 0);
    for (size_t i = 0; i < met.slots.n; i++) if (AT(met.slots, i).v == 3) AT(on, AT(met.slots, i).k[0]) = AT(on, AT(met.slots, i).k[1]) = 1;
    // Which lip each point near the line is of: its triangles say, where it is by a hair does not. One with some of both is cut in two as the
    // line's own are.
    SIZED(m, of, s->at.n);
    FILL(of, 0);
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) AT(of, AT(s->tris, t).v[k]) |= (uint8_t)SIDE_OF(t);
#undef SIDE_OF
    for (size_t v = 0; v < of.n; v++) {
        V3 p = AT(s->at, v);
        if (!(p.c[0] < end.c[0] * 0.97f && fabsf(number_at(over, p)) < 0.35f * cm && p.c[1] < end.c[1] + 0.4f * cm)) continue;
        AT(on, v) |= AT(of, v) == 3;
        AT(*marks, v).lip = AT(of, v) == 1 ? -1 : AT(of, v) == 2 ? 1 : 0;
    }
    // Two of each point on the line but the last: one for each lip.
    Map3 low = {0};
    Edges found = {0}, line = {0};
    for (size_t t = 0; t < up.n; t++) if (!AT(up, t)) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(s->tris, t).v[k];
        // What was put there a moment ago is past the list: it is not asked for again, each corner is looked at once.
        if (!AT(on, v)) continue;
        V3 p = AT(s->at, v);
        if (!(p.c[0] < end.c[0] && p.c[1] < end.c[1] + 0.4f * cm)) continue;
        uint32_t to = map_get(&low, v, 0, 0);
        if (to == UINT32_MAX) {
            to = (uint32_t)s->at.n;
            PUSH(m, s->at, p);
            PUSH(m, *marks, ((MienMark){.lip = 1}));
            map_set(m, &low, v, 0, 0, to);
            PUSH(m, found, ((Edge){{v, to}}));
        }
        AT(s->tris, t).v[k] = to;
    }
    // By how far across, of like ones by their number.
    Keyeds key = {0}, spare = {0};
    for (uint32_t i = 0; i < found.n; i++) PUSH(m, key, ((Keyed){(uint64_t)((uint32_t)rank(AT(s->at, AT(found, i).v[0]).c[0]) ^ 0x80000000u) << 32 | AT(found, i).v[0], i}));
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 0; i < key.n; i++) PUSH(m, line, AT(found, AT(key, i).v));
    // One smooth line, whatever the triangles that were cut, and behind the lips' fronts.
    size_t n = line.n;
    Floats y = {0};
    SIZED(m, y, n);
#define UPPER(i) AT(s->at, AT(line, i).v[0])
#define LOWER(i) AT(s->at, AT(line, i).v[1])
    for (int t = 0; t < 3; t++) {
        for (size_t i = 0; i < n; i++) AT(y, i) = UPPER(i).c[1];
        for (size_t i = 0; i < n; i++) {
            float a = AT(y, i ? i - 1 : 0), b = AT(y, i + 1 < n ? i + 1 : n - 1);
            V3 p = UPPER(i);
            p = v3(p.c[0], 0.5f * p.c[1] + 0.25f * (a + b), facial_lips_at(f, p.c[0]));
            UPPER(i) = p;
            LOWER(i) = p;
        }
    }
    float gap = cm * 0.004f;
    for (size_t i = 0; i < n; i++) { V3 p = UPPER(i); UPPER(i).c[1] = LOWER(i).c[1] = p.c[1] + 0.12f * cm * easef((1.05f - p.c[0] / end.c[0]) / 0.25f); }
    for (size_t i = 0; i < n; i++) { AT(*marks, AT(line, i).v[0]).lip = -1; UPPER(i).c[2] += gap; LOWER(i).c[2] -= gap; }
    if (n < 3) return;
    // ---- inside: rings back from the lips, wide behind the teeth, closed at the throat: how far back, how far up and down from the line, how
    // wide, all in centimetres.
    static const float DEPTH[5][3] = {{0.30f, 0.02f, 0.95f}, {0.75f, 0.55f, 0.94f}, {1.5f, 1.35f, 0.96f}, {3.0f, 1.7f, 0.95f}, {4.6f, 1.2f, 0.7f}};
    size_t first = s->tris.n, e = n - 1;
    // The corner is one point for both lips: the skin's own at the end of the cut.
    uint32_t last_up = AT(line, e).v[0], side = UINT32_MAX;
    for (size_t t = 0; t < s->tris.n; t++) {
        const uint32_t *v = AT(s->tris, t).v;
        if (v[0] != last_up && v[1] != last_up && v[2] != last_up) continue;
        for (int k = 0; k < 3; k++) if (v[k] < on.n && AT(on, v[k]) && map_get(&low, v[k], 0, 0) == UINT32_MAX && AT(s->at, v[k]).c[0] > AT(s->at, last_up).c[0] && v[k] < side) side = v[k];
    }
    V3s base = {0};
    Edges last = {0}, next = {0};
    SIZED(m, next, n);
    for (size_t i = 0; i < n; i++) { PUSH(m, base, lerp(UPPER(i), LOWER(i), 0.5f)); PUSH(m, last, AT(line, i)); }
#undef UPPER
#undef LOWER
    for (int d = 0; d < 5; d++) {
        float back = DEPTH[d][0], half = DEPTH[d][1], wide_ = DEPTH[d][2];
        for (size_t i = 0; i < n; i++) {
            V3 p = AT(base, i);
            float t = p.c[0] / end.c[0], round = sqrtf(mostf(1.f - t * t, 0.04f)), yy = p.c[1] + back * cm;
            // How it follows the jaw is what the lips before it do.
            float part = 0.5f * powf(mostf(1.f - t * t, 0.f), 0.6f);
            uint32_t a = inner(m, s, marks, v3(p.c[0] * wide_, yy, p.c[2] + half * round * cm * 0.8f), 0.5f - part);
            uint32_t b = inner(m, s, marks, v3(p.c[0] * wide_, yy, p.c[2] - half * round * cm), 0.5f + part);
            AT(next, i) = (Edge){{a, b}};
        }
        for (size_t i = 0; i < e; i++) {
            // Seen from inside the mouth.
            Edge x = AT(last, i), z = AT(last, i + 1), a = AT(next, i), b = AT(next, i + 1);
            TRI(s, x.v[0], z.v[0], b.v[0]);
            TRI(s, x.v[0], b.v[0], a.v[0]);
            TRI(s, z.v[1], x.v[1], a.v[1]);
            TRI(s, z.v[1], a.v[1], b.v[1]);
        }
        V3 q = AT(base, e);
        uint32_t c = inner(m, s, marks, v3(q.c[0] * wide_ + 0.12f * cm, q.c[1] + (back + 0.1f) * cm, q.c[2]), 0.5f);
        Edge x = AT(last, e), a = AT(next, e);
        if (side != UINT32_MAX) {
            TRI(s, x.v[0], side, c);
            TRI(s, x.v[0], c, a.v[0]);
            TRI(s, side, x.v[1], a.v[1]);
            TRI(s, side, a.v[1], c);
        } else TRI(s, a.v[0], x.v[0], c);
        side = c;
        copy(last.p, next.p, n * sizeof *last.p);
    }
    // The throat.
    for (size_t i = 0; i < e; i++) { Edge x = AT(last, i), z = AT(last, i + 1); TRI(s, x.v[0], z.v[0], z.v[1]); TRI(s, x.v[0], z.v[1], x.v[1]); }
    TRI(s, AT(last, e).v[0], side, AT(last, e).v[1]);
    SIZED(m, cut->wet, s->tris.n);
    for (size_t t = 0; t < s->tris.n; t++) AT(cut->wet, t) = t >= first;
}
MienCut mien_open(Mem *m, Rind *s, const RHumanFace *f, unsigned threads) {
    MienCut out = {0};
    Flags over = {0}, on = {0};
    rind_score(m, s, (PlaceNumber){near_eye, f}, f->cm * 0.10f, &over, &on, threads);
    size_t n = 0;
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(over, t)) AT(s->tris, n++) = AT(s->tris, t);
    s->tris.n = n;
    rind_compact(m, s);
    Edges all = rind_rims(m, s), rims = {0};
    for (size_t i = 0; i < all.n; i++) {
        bool near = true;
        for (int k = 0; k < 2; k++) { V3 p = AT(s->at, AT(all, i).v[k]); near &= p.c[0] > 1e-6f && len(sub(p, f->eye)) < f->lid * 1.4f; }
        if (near) PUSH(m, rims, AT(all, i));
    }
    for (size_t v = 0; v < s->at.n; v++) PUSH(m, out.at, ((MienMark){0}));
    // Away from the middle of the opening.
    mien_lids(m, s, &out.at, rims, f->eye, unit(sub(off_eye(f, v3(0.f, 0.05f, 1.f)), f->eye)), f->ball);
    mouth(m, s, f, &out, threads);
    return out;
}

// ------------------------------------------------------------------ what is not skin
typedef float (*RoundAt)(float a);
static float clear_of_ball(float a) { return 1.f + 0.035f * powf(1.f - leastf(a / 0.5f, 1.f), 0.7f); }
/// A ball in rings about its pole ahead, each so many radians round and as far out as `out` says of it.
static Rind rings(Mem *m, V3 at, float big, uint32_t round, const float *rows, uint32_t many, RoundAt out) {
    Rind s = {0};
    PUSH(m, s.at, add(at, v3(0.f, -big * out(0.f), 0.f)));
    for (uint32_t i = 0; i < many; i++) for (uint32_t k = 0; k < round; k++) {
        float turn = (float)k / (float)round * (2.f * PI_), sn = sinf(turn), cs = cosf(turn), a = rows[i], r = big * out(a);
        PUSH(m, s.at, add(at, v3(sinf(a) * cs * r, -cosf(a) * r, sinf(a) * sn * r)));
    }
#define V(r, k) (1 + (r) * round + (k) % round)
    for (uint32_t k = 0; k < round; k++) {
        TRI(&s, 0, V(0, k), V(0, k + 1));
        for (uint32_t r = 0; r + 1 < many; r++) { TRI(&s, V(r, k), V(r + 1, k), V(r + 1, k + 1)); TRI(&s, V(r, k), V(r + 1, k + 1), V(r, k + 1)); }
    }
#undef V
    return s;
}
/// The front of the bare one is a smaller ball that stands out of the white.
static float clear_front(float a) { return 1.f + 0.052f * powf(mostf(1.f - square(a / 0.60f), 0.f), 1.35f); }
Rind mien_eye_plain(Mem *m, const RHumanFace *f, float fine) {
    uint32_t round = 12 + 2 * (uint32_t)place((double)(6.f * fine));
    if (f->iris < FACE_IRIS) {
        float k = f->iris / FACE_IRIS;
        return fine < 0.5f ? rings(m, f->eye, f->ball, round, (const float[]){0.16f * k, 0.34f * k, f->iris, 0.60f, 1.10f, 1.7f}, 6, skull_round)
                           : rings(m, f->eye, f->ball, round, (const float[]){0.10f * k, 0.21f * k, 0.32f * k, 0.42f * k, f->iris, 0.45f, 0.50f, 0.62f, 0.86f, 1.20f, 1.7f}, 11, skull_round);
    }
    return fine < 0.5f ? rings(m, f->eye, f->ball, round, (const float[]){0.16f, 0.34f, FACE_IRIS, 0.70f, 1.10f, 1.7f}, 6, clear_front)
                       : rings(m, f->eye, f->ball, round, (const float[]){0.10f, 0.21f, 0.32f, 0.42f, FACE_IRIS, 0.58f, 0.70f, 0.92f, 1.25f, 1.7f}, 10, clear_front);
}
size_t mien_eye_paid(const RHumanFace *f, float fine) { const size_t round = 12 + 2 * (size_t)place((double)(6.f * fine)), rows = fine < 0.5f ? 6 : f->iris < FACE_IRIS ? 11 : 10; return round * (2 * rows - 1); }
MienEye mien_eye(Mem *m, const RHumanFace *f, float fine, bool close) {
    const GlobeEye e = facial_globe(f);
    const GlobeStand at = facial_globe_at(f);
    const uint32_t round = fine < 0.5f ? 12 : close ? 32 : 24;
    GlobeMesh g[2] = {globe_ball(m, &e, round), globe_clear(m, &e, round)};
    for (int i = 0; i < 2; i++) globe_put(&g[i], &at);
    return (MienEye){{g[0].at, g[0].tris}, {g[1].at, g[1].tris}, g[0].uv, g[1].uv};
}
Rind mien_ball(Mem *m, V3 at, float big) { return rings(m, at, big, 20, (const float[]){0.09f, 0.2f, 0.34f, 0.5f, 0.72f, 1.0f, 1.35f, 1.75f}, 8, clear_of_ball); }

static void turn_over(Rind *s) { for (size_t i = 0; i < s->tris.n; i++) { Tri *t = &AT(s->tris, i); uint32_t a = t->v[1]; t->v[1] = t->v[2]; t->v[2] = a; } }
static V3 facing(const Rind *s, Tri t) { V3 a = AT(s->at, t.v[0]); return cross(sub(AT(s->at, t.v[1]), a), sub(AT(s->at, t.v[2]), a)); }
/// Four sides from each step of four points to the next.
static void sides_of(Mem *m, Rind *s, uint32_t steps) {
    for (uint32_t i = 0; i < steps; i++) for (uint32_t k = 0; k < 4; k++) { uint32_t a = i * 4 + k, b = i * 4 + (k + 1) % 4, c = i * 4 + 4 + (k + 1) % 4, d = i * 4 + 4 + k; TRI(s, a, b, c); TRI(s, a, c, d); }
}
Rind mien_lens(Mem *m, V3s line, V3s up, V3s out, Floats wide_, Floats thick) {
    Rind s = {0};
    if (!line.n) give_up("a strip along no line");
    uint32_t n = (uint32_t)line.n, e = (n - 1) * 4;
    for (uint32_t i = 0; i < n; i++) {
        V3 p = AT(line, i), u = mul(AT(up, i), AT(wide_, i)), o = mul(AT(out, i), AT(thick, i));
        PUSH(m, s.at, add(p, u));
        PUSH(m, s.at, add(p, o));
        PUSH(m, s.at, sub(p, u));
        PUSH(m, s.at, add(p, mul(o, -0.6f)));
    }
    sides_of(m, &s, n - 1);
    TRI(&s, 0, 2, 1);
    TRI(&s, 0, 3, 2);
    TRI(&s, e, e + 1, e + 2);
    TRI(&s, e, e + 2, e + 3);
    // Whichever way the line runs, its outside is outside.
    float vol = -0.f;
    V3 o = AT(s.at, 0);
    for (size_t i = 0; i < s.tris.n; i++) { Tri t = AT(s.tris, i); vol += dot(sub(AT(s.at, t.v[0]), o), cross(sub(AT(s.at, t.v[1]), o), sub(AT(s.at, t.v[2]), o))); }
    if (vol < 0.f) turn_over(&s);
    return s;
}
static V3 brow_of(const RHumanFace *f, float t) {
    size_t n = f->brow.n;
    float x = t * (float)(n - 1);
    size_t i = place((double)x);
    i = i < n - 2 ? i : n - 2;
    V3 a = AT(f->brow, i ? i - 1 : 0), b = AT(f->brow, i), c = AT(f->brow, i + 1), d = AT(f->brow, i + 2 < n ? i + 2 : n - 1), o;
    float u = x - (float)i;
#define G(p) p.c[k]
    for (int k = 0; k < 3; k++) o.c[k] = G(b) + 0.5f * u * (G(c) - G(a) + u * (2.f * G(a) - 5.f * G(b) + 4.f * G(c) - G(d) + u * (3.f * (G(b) - G(c)) + G(d) - G(a))));
#undef G
    return o;
}
/// The left brow, lying on the skin, and the upper lashes.
MienHairs mien_brow_and_lash(Mem *m, const RHumanFace *f, const FleshField *field, float masc, V3s rim) {
    MienHairs o = {0};
    float cm = f->cm;
    V3s line = {0}, up = {0}, out = {0};
    Floats wide_ = {0}, thick = {0};
    for (int i = 0; i <= 14; i++) {
        float t = (float)i / 14.f;
        V3 p = flesh_onto(field, brow_of(f, t), cm * 0.1f, cm, 3), x = unit(flesh_slope(field, p, cm * 0.15f));
        PUSH(m, line, add(p, mul(x, cm * 0.02f)));
        PUSH(m, up, unit(sub(v3(0.f, 0.f, 1.f), mul(x, x.c[2]))));
        PUSH(m, out, x);
        float shape = leastf(0.55f + 1.6f * t, 1.f) * (1.f - mostf(t - 0.45f, 0.f) / 0.55f * 0.82f);
        PUSH(m, wide_, cm * shape * (0.22f + 0.17f * masc));
        PUSH(m, thick, cm * (0.05f + 0.06f * shape));
    }
    o.brow = mien_lens(m, line, up, out, wide_, thick);
    // ---- lashes: a thin wedge out of the upper lid's rim
    Keyeds key = {0}, spare = {0};
    Floats edge = {0};
    V3s edge_at = {0};
    for (uint32_t i = 0; i < rim.n; i++) {
        V3 e = facial_at_eye(f, AT(rim, i));
        V2 r = facial_rims(f, e.c[0]);
        if (e.c[1] >= (r.c[0] + r.c[1]) / 2.f) PUSH(m, key, ((Keyed){(uint32_t)rank(e.c[0]) ^ 0x80000000u, i}));
    }
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 0; i < key.n; i++) {
        V3 p = AT(rim, AT(key, i).v);
        float x = facial_at_eye(f, p).c[0];
        if (edge.n && x - AT(edge, edge.n - 1) < 1e-4f) continue;
        PUSH(m, edge, x);
        PUSH(m, edge_at, p);
    }
    enum { N = 16 };
    for (int i = 0; i <= N; i++) {
        float t = -0.72f + 1.7f * (float)i / (float)N, x = t * f->open.c[2] * 0.985f, e = facial_rims(f, x).c[0];
        V3 q = v3(x, e, sqrtf(mostf(1.f - x * x - e * e, 0.01f))), p;
        // On the rim itself, which stands where the skin was cut.
        size_t k = 0, most_ = (edge.n > 2 ? edge.n : 2) - 1;
        while (k < edge.n && AT(edge, k) < x) k++;
        k = k < 1 ? 1 : k > most_ ? most_ : k;
        if (k < edge.n) p = lerp(AT(edge_at, k - 1), AT(edge_at, k), withinf((x - AT(edge, k - 1)) / mostf(AT(edge, k) - AT(edge, k - 1), 1e-6f), 0.f, 1.f));
        else p = off_eye(f, q);
        V3 d = unit(sub(p, f->eye));
        // Longer toward the outer corner, curling up.
        float a = fabsf(t), a2 = a * a;
        float l = cm * (0.12f + 0.18f * (t + 1.f) / 2.f) * (1.f - a2 * (a2 * a2) * 0.6f) * easef((t + 0.72f) / 0.4f + 0.15f);
        V3 tip = add(p, add(mul(d, l), v3(l * 0.35f * mostf(t, 0.f), 0.f, l * 0.42f))), root = add(p, mul(d, -0.05f * cm));
        PUSH(m, o.lash.at, add(root, v3(0.f, 0.f, 0.055f * cm)));
        PUSH(m, o.lash.at, add(root, v3(0.f, 0.f, -0.015f * cm)));
        PUSH(m, o.lash.at, tip);
        for (int j = 0; j < 3; j++) PUSH(m, o.with, p);
    }
    for (uint32_t i = 0; i < N; i++) {
        uint32_t k = i * 3;
        // Seen from above and from below.
        TRI(&o.lash, k, k + 2, k + 5);
        TRI(&o.lash, k, k + 5, k + 3);
        TRI(&o.lash, k + 1, k + 4, k + 5);
        TRI(&o.lash, k + 1, k + 5, k + 2);
    }
    if (facing(&o.lash, AT(o.lash.tris, N / 2 * 4)).c[2] < 0.f) turn_over(&o.lash);
    return o;
}
static float chance(uint32_t seed, uint32_t k) {                    // hide::marks::chance
    uint32_t h = seed * 0x9e3779b1u ^ k * 0x85ebca77u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return (float)(h >> 8) / 16777216.f;
}
static V3 peg_at(const RHumanFace *f, bool low, float a, float deep, float z) {
    float half = f->mouth.c[0].c[0] / f->cm * 0.92f, s = sinf(a), c = cosf(a);
    V3 mid = f->mouth.c[1];
    return v3(s * (half - deep) * f->cm, mid.c[1] + ((low ? 1.1f : 0.95f) + 3.0f * (1.f - c) + deep) * f->cm, mid.c[2] + z * f->cm);
}
static float squarish(float x) { return copysignf(1.f, x) * powf(fabsf(x), 0.65f); }
/// The left half of a great mouth's row: each tooth by itself, blunt, worn and set as it came, on the arch `arch` goes round.
static Rind pegs(Mem *m, const RHumanFace *f, float fine, bool low) {
    static const float ROWS[4][3] = {{0.f, 0.80f, 0.80f}, {0.42f, 1.0f, 1.0f}, {0.80f, 0.94f, 0.86f}, {0.97f, 0.72f, 0.52f}};
    enum { MANY = 5 };
    uint32_t round = fine < 0.5f ? 6 : 8;
    float wide_ = 1.42f / (float)MANY;
    Rind s = {0};
    for (uint32_t i = 0; i < MANY; i++) {
#define DIE(k) chance(0x7e3 + (k) + (low ? 17u : 0u), i)
        float a = ((float)i + 0.5f + 0.16f * (DIE(1) - 0.5f)) * wide_, r = wide_ * (0.50f - 0.07f * DIE(2));
        // From in the gum to its worn end; the broad ones are at the back.
        float root = low ? -0.98f : 0.62f, tip = low ? 0.02f - 0.26f * DIE(3) : -0.26f + 0.24f * DIE(3), lean = (DIE(4) - 0.5f) * 0.10f;
#undef DIE
        uint32_t base = (uint32_t)s.at.n, top = base + 3 * round;
        for (int n = 0; n < 4; n++) for (uint32_t j = 0; j < round; j++) {
            float t = ROWS[n][0], turn = (float)j / (float)round * (2.f * PI_), sn = sinf(turn), cs = cosf(turn);
            // Squarish across.
            PUSH(m, s.at, peg_at(f, low, mostf(a + lean * t + squarish(cs) * r * ROWS[n][1], 0.012f), 0.20f - squarish(sn) * 0.30f * ROWS[n][2], root + (tip - root) * t));
        }
        PUSH(m, s.at, peg_at(f, low, a + lean, 0.20f, tip));
        uint32_t end = (uint32_t)s.at.n - 1;
        for (uint32_t j = 0; j < round; j++) {
            uint32_t k = (j + 1) % round;
            for (uint32_t n = 0; n < 3; n++) { uint32_t x = base + n * round + j, y = base + n * round + k, z = base + (n + 1) * round + k, w = base + (n + 1) * round + j; TRI(&s, x, y, z); TRI(&s, x, z, w); }
            TRI(&s, top + j, top + k, end);
        }
    }
    // Faces out: its first tooth's first face looks away from the middle of that tooth.
    V3 mid = peg_at(f, low, 0.5f * wide_, 0.20f, 0.f);
    Tri t = AT(s.tris, 0);
    V3 o = sub(mul(add(add(AT(s.at, t.v[0]), AT(s.at, t.v[1])), AT(s.at, t.v[2])), 1.f / 3.f), mid);
    if (dot(facing(&s, t), v3(o.c[0], o.c[1], 0.f)) < 0.f) turn_over(&s);
    return s;
}
/// The left half of a band that goes round inside the lips, `high` over the line between them: half as wide up and down, and thick, and so far
/// further back than teeth stand, all in centimetres.
static Rind arch(Mem *m, const RHumanFace *f, float fine, bool low, float high, float tall, float deep, float back) {
    uint32_t n = 6 + (uint32_t)place((double)(6.f * fine)), e = n * 4;
    float half = f->mouth.c[0].c[0] / f->cm * 0.92f, cm = f->cm;
    V3 mid = f->mouth.c[1];
    Rind s = {0};
    for (uint32_t i = 0; i <= n; i++) {
        // An arch, from the middle back to the last tooth.
        float a = (float)i / (float)n * 1.45f, sn = sinf(a), c = cosf(a);
        V3 p = v3(sn * half * cm, mid.c[1] + ((low ? 1.1f : 0.95f) + back + 3.0f * (1.f - c)) * cm, mid.c[2] + high * cm);
        V3 u = mul(v3(0.f, 0.f, 1.f), tall * cm), o = mul(unit(v3(sn, -c * 0.9f, 0.f)), deep * cm);
        // Flat rather than a lens: teeth have edges.
        PUSH(m, s.at, add(add(p, u), mul(o, 0.6f)));
        PUSH(m, s.at, add(sub(p, u), mul(o, low ? 0.6f : 0.9f)));
        PUSH(m, s.at, sub(sub(p, u), mul(o, 0.4f)));
        PUSH(m, s.at, sub(add(p, u), mul(o, 0.8f)));
    }
    sides_of(m, &s, n);
    TRI(&s, e, e + 1, e + 2);
    TRI(&s, e, e + 2, e + 3);
    // The front of the middle faces ahead.
    if (facing(&s, AT(s.tris, 0)).c[1] > 0.f) turn_over(&s);
    return s;
}
MienTeeth mien_teeth(Mem *m, const RHumanFace *f, float fine, bool maw) {
    MienTeeth o = {0};
    o.upper = maw ? pegs(m, f, fine, false) : arch(m, f, fine, false, 0.10f, 0.42f, 0.20f, 0.f);
    o.lower = maw ? pegs(m, f, fine, true) : arch(m, f, fine, true, -0.60f, 0.42f, 0.20f, 0.f);
    // The tongue: a flat half egg.
    Rind *t = &o.tongue;
    uint32_t n = fine < 0.5f ? 4 : 6, k = fine < 0.5f ? 4 : 8;
    float cm = f->cm, back = maw ? 3.2f : 3.5f, high = maw ? -0.52f : -0.95f;
    V3 big = maw ? v3(mostf(f->mouth.c[0].c[0] / cm * 0.56f, 1.35f), 2.0f, 0.92f) : v3(1.35f, 2.0f, 0.45f), mid = add(f->mouth.c[1], v3(0.f, back * cm, high * cm));
    for (uint32_t i = 0; i <= n; i++) {
        float a = (float)i / (float)n * PI_, r = sinf(a);
        for (uint32_t j = 0; j <= k; j++) {
            // RingList from its tip to its root, each half way round; a groove down the middle of a thick one.
            float b = (float)j / (float)k * PI_, dip = maw && j == 0 ? 0.16f * r : 0.f;
            PUSH(m, t->at, add(mid, v3(sinf(b) * r * big.c[0] * cm, -cosf(a) * big.c[1] * cm, (cosf(b) * r * big.c[2] - dip) * cm)));
        }
    }
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < k; j++) {
        uint32_t a = i * (k + 1) + j, b = a + 1, c = (i + 1) * (k + 1) + j + 1, d = c - 1;
        if (len(facing(t, (Tri){{a, b, c}})) > 1e-10f) TRI(t, a, b, c);
        if (len(facing(t, (Tri){{a, c, d}})) > 1e-10f) TRI(t, a, c, d);
    }
    Tri q = AT(t->tris, t->tris.n / 2);
    if (dot(facing(t, q), sub(lerp(AT(t->at, q.v[0]), AT(t->at, q.v[1]), 0.5f), mid)) < 0.f) turn_over(t);
    return o;
}
/// Behind the teeth's own faces at their roots: a lip that draws in over them would be pierced.
Rind mien_gum(Mem *m, const RHumanFace *f, float fine, bool low) { return low ? arch(m, f, fine, true, -0.94f, 0.32f, 0.36f, 0.05f) : arch(m, f, fine, false, 0.66f, 0.30f, 0.32f, 0.12f); }

// ------------------------------------------------------------------ the shapes a face makes
const char *const mien_SHAPES[13] = {"blink", "blink_l", "blink_r", "smile", "smile_l", "smile_r", "frown", "jaw_open", "pucker", "brow_up", "brow_down", "squint", "sneer"};
typedef struct { V3 at, by; float reach; } Tug;
/// Pulls like those a recipe writes: whole at a place, nothing at its reach.
static V3 tugs(const RHumanFace *f, V3 q, const Tug *t, int n) {
    V3 sum = v3(0.f, 0.f, 0.f);
    for (int i = 0; i < n; i++) { float x = 1.f - square(leastf(len(sub(q, t[i].at)) / (t[i].reach * f->cm), 1.f)); sum = add(sum, mul(t[i].by, x * x * f->cm)); }
    return sum;
}
static float ahead_at(float x, float z) { return sqrtf(1.0f - leastf(x * x + z * z, 0.98f)); }
/// `false`: it does not go at all.
static bool blinks(const RHumanFace *f, V3 p, V3 q, const MienMark *w, float far, V3 *out_) {
    V3 e = facial_at_eye(f, w->has_lid ? w->lid : p);
    if (e.c[2] < -0.1f || len(e) > 1.75f || fabsf(e.c[0]) > 1.25f) return false;
    V2 r = facial_rims(f, e.c[0]);
    // Where they meet: near the lower lid.
    float up = r.c[0], low = r.c[1], meet = low + (up - low) * 0.12f, fold = up + 0.42f, to;
    if (e.c[1] >= (up + low) / 2.f) {
        float k = withinf((e.c[1] - up) / (fold - up), 0.f, 1.f);
        if (k >= 1.f) return false;
        to = meet + 0.015f + (fold - meet - 0.015f) * (k * 0.55f + 0.45f * k * k);
    } else {
        float k = withinf((low - e.c[1]) / 0.5f, 0.f, 1.f);
        if (k >= 1.f) return false;
        to = low - 0.5f * k + (meet - low) * (1.f - k);
    }
    // Over the ball, not through it: ahead by how far the ball is ahead there.
    float keep = 1.f - easef((len(e) - 1.12f) / 0.5f), edge = 1.f - easef((fabsf(e.c[0]) - f->open.c[2] * 0.96f) / 0.16f), k = keep * edge;
    float out = ((ahead_at(e.c[0], to) - ahead_at(e.c[0], e.c[1])) + 0.03f * (w->has_lid ? 0.f : 1.f)) * k, s = sinf(f->tilt), c = cosf(f->tilt), dz = (to - e.c[1]) * k;
    V3 by = mul(v3(-dz * s, -out, dz * c), f->lid * far);
    // Lashes turn down with the lid.
    if (w->has_lid) {
        V3 off = sub(q, v3(fabsf(w->lid.c[0]), w->lid.c[1], w->lid.c[2]));
        if (len(off) > 0.12f * f->cm && e.c[1] > 0.f) by.c[2] -= mostf(off.c[2], 0.f) * 1.7f * far;
    }
    *out_ = by;
    return true;
}
/// Turned about the hinge by the ears, what is under the lips whole.
static V3 opens(const RHumanFace *f, V3 q, const MienMark *mark) {
    V3 l = facial_cm(f, q), h = facial_cm(f, f->hinge), c = facial_cm(f, f->mouth.c[0]);
    // The line from the hinge to the mouth, and on from there level.
    float t = withinf((l.c[1] - h.c[1]) / (c.c[1] - h.c[1]), 0.f, 1.f), line = h.c[2] - 0.8f + (c.c[2] - h.c[2] + 0.8f) * t, below = line - l.c[2], soft = 3.4f - 1.9f * t;
    float w = mark->has_inside ? mark->inside : easef((below + soft * 0.5f) / soft);
    if (!mark->has_inside) {
        // Near the lips' ends both lips are one.
        float past = withinf((l.c[0] - c.c[0]) / 1.4f, 0.f, 1.f);
        w *= 1.f - 0.35f * past * (1.f - easef((below - 0.4f) / 2.f));
        // Between the corners a point goes with its own lip, and the lips part as an oval.
        float x = l.c[0] / c.c[0], back = 1.f - easef((l.c[1] - c.c[1] - 0.2f) / 2.2f);
        if (past < 1.f && back > 0.f) {
            bool low = mark->lip == 0 ? q.c[2] < facial_lips_at(f, q.c[0]) : mark->lip > 0;
            float round = 0.5f * powf(mostf(1.f - x * x, 0.f), 0.6f), own = low ? 0.5f + round : 0.5f - round, off = fabsf(q.c[2] - facial_lips_at(f, q.c[0])) / f->cm;
            w += (own - w) * (1.f - easef((off - 0.2f) / 2.2f)) * (1.f - easef(past)) * back;
        }
        // Fades out behind the jaw's corner and down the neck.
        w *= 1.f - easef((l.c[1] - h.c[1] + 2.0f) / 4.f);
        float under = facial_cm(f, f->chin).c[2] - 1.3f;
        w *= 1.f - easef((under - l.c[2] + mostf(l.c[1] + 7.5f, 0.f) * 0.25f) / 4.f);
    }
    V3 r = sub(q, f->hinge);
    float s = sinf(f->jaw), cs = cosf(f->jaw);
    return mul(sub(v3(r.c[0], r.c[1] * cs - r.c[2] * s, r.c[2] * cs + r.c[1] * s), r), w);
}
/// One of the recorded shapes, out of those above.
static V3 put_together(const RHumanFace *f, int shape, V3 p, const MienMark *mark) {
    const SpeakPart *of = speak_made(shape);
    bool right = speak_twin(shape) < shape;
    V3 d = v3(0.f, 0.f, 0.f), aside = mul(speak_aside(shape, 1.f), f->cm);
    for (int k = 0; k < 4 && of[k].name; k++) d = add(d, mul(mien_moved(f, of[k].name, p, mark), of[k].by * (of[k].side ? cast_sided(right ? "_r" : "_l", p.c[0], f->cm) : 1.f)));
    bool closes = !strcmp(speak_NAMES[shape], "mouthClose");
    if (!mark->has_inside) d = add(d, mul(speak_lips(shape, mul(sub(p, f->mouth.c[1]), 1.f / f->cm)), f->cm));
    if (!closes && len(aside) == 0.f) return d;
    V3 jaw = mien_moved(f, "jaw_open", p, mark), low = mien_moved(f, "jaw_open", f->mouth.c[1], &(MienMark){.lip = 1});
    if (!closes) return mul(aside, easef(leastf(len(jaw) / mostf(len(low) * 1.6f, 1e-6f), 1.f)));
    float off = p.c[2] - facial_lips_at(f, fabsf(p.c[0])), x = leastf(fabsf(p.c[0]) / f->mouth.c[0].c[0], 1.f);
    bool under = mark->lip ? mark->lip > 0 : mark->has_inside ? mark->inside > 0.5f : off < 0.f;
    off = fabsf(off) / f->cm;
    return under ? mul(jaw, -0.62f * 1.30f * (1.f - easef((off - 0.6f) / 2.6f))) : mul(low, 0.42f * 1.30f * (1.f - x * x) * (1.f - easef((off - 0.5f) / 1.9f)));
}
V3 mien_moved(const RHumanFace *f, const char *name, V3 p, const MienMark *mark) {
    V3 none = v3(0.f, 0.f, 0.f), q = v3(fabsf(p.c[0]), p.c[1], p.c[2]), corner = f->mouth.c[0], mid = f->mouth.c[1], d = none;
    float side = p.c[0] >= 0.f ? 1.f : -1.f, cm = f->cm, sealed = mark->has_inside ? 0.7f : 1.f;
    int said = speak_shape(name);
    if (said >= 0) return put_together(f, said, p, mark);
    size_t n = strlen(name);
    if (n > 1 && name[n - 2] == '_' && (name[n - 1] == 'l' || name[n - 1] == 'r')) {
        if (!(name[n - 1] == 'l' ? p.c[0] > -1e-6f : p.c[0] < 1e-6f)) return none;
        n -= 2;
    }
#define IS(word) (n == sizeof word - 1 && !memcmp(name, word, sizeof word - 1))
#define PULLS(...) tugs(f, q, (const Tug[]){__VA_ARGS__}, sizeof((const Tug[]){__VA_ARGS__}) / sizeof(Tug))
    if (IS("blink") || IS("squint")) { if (!blinks(f, p, q, mark, IS("blink") ? 1.f : 0.42f, &d)) return none; }
    else if (IS("jaw_open")) d = opens(f, q, mark);
    else if (IS("smile")) {
        d = mul(PULLS({add(corner, v3(0.1f * cm, 0.f, 0.f)), {{0.72f, 0.60f, 0.68f}}, 3.0f}, {f->cheek, {{0.10f, -0.20f, 0.50f}}, 3.2f}, {add(mid, v3(0.9f * cm, 0.f, 0.f)), {{0.12f, 0.18f, 0.04f}}, 1.5f}), sealed);
        float x = 1.f - square(leastf(len(sub(q, add(f->eye, v3(0.f, -f->lid, -f->lid * 0.75f)))) / (1.5f * cm), 1.f));
        d = add(d, mul(v3(0.f, 0.f, 0.10f * (mark->has_lid ? 0.f : 1.f)), x * x * cm));
    } else if (IS("frown")) d = mul(PULLS({add(corner, v3(0.1f * cm, 0.f, 0.f)), {{0.05f, 0.12f, -0.62f}}, 2.6f}, {add(f->chin, v3(0.f, -cm, 0.8f * cm)), {{0.f, -0.12f, 0.22f}}, 2.2f}), sealed);
    else if (IS("pucker")) d = mul(PULLS({corner, {{-0.65f, -0.55f, 0.f}}, 2.6f}, {add(mid, v3(0.8f * cm, 0.f, 0.f)), {{-0.12f, -0.55f, 0.f}}, 1.9f}), sealed);
    else if (IS("brow_up")) d = PULLS({AT(f->brow, 1), {{0.f, 0.05f, 0.42f}}, 2.7f}, {AT(f->brow, 2), {{0.f, 0.05f, 0.38f}}, 2.8f}, {AT(f->brow, 4), {{0.f, 0.f, 0.25f}}, 2.0f});
    else if (IS("brow_down")) d = PULLS({AT(f->brow, 0), {{-0.22f, -0.12f, -0.40f}}, 2.2f}, {AT(f->brow, 2), {{-0.08f, -0.05f, -0.30f}}, 2.4f});
    else if (IS("sneer")) d = mul(PULLS({add(f->nose, v3(1.3f * cm * f->nose_wide, 1.3f * cm, 0.f)), {{0.08f, 0.05f, 0.38f}}, 2.0f}, {add(mid, v3(1.3f * cm, 0.2f * cm, 0.4f * cm)), {{0.f, 0.02f, 0.36f * (mark->lip != 1 ? 1.f : 0.f)}}, 1.7f}), sealed);
#undef IS
#undef PULLS
    return v3(d.c[0] * side, d.c[1], d.c[2]);
}
