// Bodies like a person's that are no man's painted green: an ogre, a troll, an orc. Sliders go as far as a person does; from there on this
// presses the cage of the head (a small skull behind a shelf of bone, a jaw wider than it, the lower lip out past the upper), hangs the
// head ahead of the chest, makes the forearms long and heavy, and grows tusks from the lower gum, out between the lips. Numbers of a head
// are the cage's centimetres.
#include "human/make.h"

static const Brute BRUTES[3] = {
    {
        .skull = {0.72f, 0.82f, 0.96f, 1.7f}, .brow = {0.68f, 0.46f}, .frown = 0.70f, .jaw = {0.46f, 0.44f, 0.22f}, .bite = {0.9f, 1.4f}, .mouth = 0.46f, .nose = {0.50f, 0.7f, -1.1f, 1.5f}, .bulb = 1.0f, .eyes = {0.15f, 0.1f}, .small = 0.74f,
        .tusk = {3.3f, 0.86f, 0.62f, 0.20f}, .forearm = 1.12f, .arm = {1.72f, 1.80f}, .leg = {1.50f, 1.56f}, .neck = 1.28f, .hump = 0.062f, .gut = 0.150f, .slope = 0.034f,
    }, {
        .skull = {0.76f, 0.83f, 0.98f, 2.4f}, .brow = {0.74f, 0.40f}, .frown = 0.55f, .jaw = {0.10f, 0.20f, 0.26f}, .bite = {0.5f, 0.9f}, .mouth = 0.30f, .nose = {0.25f, 2.3f, 2.6f, -0.8f}, .bulb = 0.2f, .eyes = {0.15f, 0.f}, .small = 0.84f,
        .tusk = {2.4f, 0.50f, 0.70f, 0.40f}, .forearm = 1.30f, .arm = {1.04f, 1.26f}, .leg = {1.04f, 1.18f}, .neck = 0.98f, .hump = 0.078f, .gut = 0.f, .slope = 0.f,
    }, {
        .skull = {0.72f, 0.87f, 1.0f, 2.3f}, .brow = {0.72f, 0.40f}, .frown = 0.85f, .jaw = {0.36f, 0.38f, 0.09f}, .bite = {0.65f, 1.1f}, .mouth = 0.34f, .nose = {0.55f, 0.35f, -0.1f, 0.45f}, .bulb = 0.80f, .eyes = {0.20f, 0.05f}, .small = 0.80f,
        .tusk = {2.9f, 0.66f, 0.62f, 0.14f}, .forearm = 1.16f, .arm = {1.28f, 1.50f}, .leg = {1.34f, 1.42f}, .neck = 1.62f, .hump = 0.024f, .gut = 0.f, .slope = 0.056f,
    },
};
const Brute *brute_of(const char *kind) { return !strcmp(kind, "ogre") ? &BRUTES[0] : !strcmp(kind, "troll") ? &BRUTES[1] : !strcmp(kind, "orc") ? &BRUTES[2] : 0; }

/// A push about a place: whole in the middle of an egg, nothing at its rim.
static float about(V3 p, float x, float y, float z, float rx, float ry, float rz) {
    float a = (p.c[0] - x) / rx, b = (p.c[1] - y) / ry, c = (p.c[2] - z) / rz, d = a * a + b * b + c * c;
    return d >= 1.f ? 0.f : (1.f - d) * (1.f - d);
}
static float mix(float a, float b, float t) { return a + (b - a) * t; }

V3 brute_press(const Brute *b, V3 p) {
    float x = p.c[0], y = p.c[1], z = p.c[2], q[3] = {x, y, z}, ahead = easef((2.f - y) / 8.f);
#define ABOUT(...) about(p, __VA_ARGS__)
    // ---- over the brow
    float w = easef((z - 0.2f) / 4.5f);
    q[2] = z - mostf(z - 1.2f, 0.f) * (1.f - b->skull[0]) * w;
    q[0] *= mix(1.f, b->skull[1], w);
    if (y > -2.f) q[1] = -2.f + (y + 2.f) * mix(1.f, b->skull[2], w);
    q[1] += b->skull[3] * powf(withinf((z - 2.f) / 9.f, 0.f, 1.f), 1.2f) * ahead;
    // The shelf is round: it swells from the forehead and turns under into the socket.
    float on = mostf(ABOUT(2.6f, -9.0f, 2.9f, 6.0f, 4.6f, 4.0f), ABOUT(0.f, -9.4f, 2.7f, 3.4f, 4.0f, 3.6f) * 0.9f);
    q[1] -= b->brow[0] * on;
    // And over it the bone is thick a good way up, so that it is a brow and no peak of a cap.
    q[1] -= 1.15f * b->brow[0] * ABOUT(2.2f, -7.8f, 5.4f, 6.5f, 5.5f, 5.2f);
    q[2] -= b->brow[1] * ABOUT(2.4f, -9.2f, 2.0f, 5.4f, 4.f, 2.8f);
    q[0] += 0.35f * b->brow[0] * ABOUT(6.f, -6.4f, 1.8f, 2.8f, 4.f, 2.4f);
    q[2] += b->frown * (0.55f * ABOUT(5.6f, -7.6f, 2.4f, 3.0f, 4.f, 2.6f) - 0.95f * ABOUT(1.5f, -9.6f, 2.1f, 2.2f, 3.4f, 2.2f));
    // Drawn together over the nose it stands in two folds.
    q[1] -= 0.36f * b->frown * ABOUT(1.15f, -10.f, 2.0f, 1.1f, 3.f, 1.8f);
    // The root of the nose comes out from under them, not from the back of a cleft.
    q[1] -= 0.55f * ABOUT(0.f, -9.8f, 0.4f, 2.0f, 3.2f, 2.2f);
    // ---- the jaw, as wide at its corners as the skull and more; it is widest low
    float low = easef((-0.5f - z) / 7.5f), chin = easef((-6.5f - z) / 4.f) * ahead;
    q[0] *= 1.f + b->jaw[0] * low * easef((4.5f - y) / 5.f) + b->jaw[1] * chin * (1.f - 0.5f * low);
    if (z < -1.f) q[2] += (z + 1.f) * b->jaw[2] * ahead;
    // ---- the mouth ahead, the lower jaw past it
    float round_ = 1.f - 0.55f * easef((x - 3.f) / 4.f);
    q[1] -= b->bite[0] * easef((-3.6f - z) / 3.f) * ahead * round_;
    q[1] -= b->bite[1] * easef((-7.0f - z) / 1.8f) * ahead * round_;
    q[0] *= 1.f + b->mouth * ABOUT(2.6f, -9.4f, -7.0f, 5.4f, 5.f, 3.6f);
    // The red of the lower lip rolls out, and hangs a little.
    q[1] -= 0.22f * b->bite[1] * ABOUT(0.f, -10.f, -8.1f, 4.4f, 2.4f, 1.1f);
    // ---- the cheek: the bone's arch, the hollow under it, the muscle that shuts such a jaw, and the fold from the wing of the nose round
    // the corner of the mouth, with the flesh that hangs over it
    float k = mostf(b->jaw[0], 0.2f) / 0.36f;
    q[0] += 0.95f * ABOUT(5.8f, -5.4f, -1.5f, 2.8f, 4.6f, 2.2f) + 0.60f * k * ABOUT(6.4f, -2.6f, -6.2f, 2.8f, 3.4f, 3.6f);
    q[0] -= 0.75f * ABOUT(5.6f, -5.8f, -4.7f, 2.4f, 2.8f, 2.2f);
    q[1] -= 0.85f * ABOUT(4.3f, -8.0f, -1.8f, 2.3f, 3.4f, 1.9f) + 0.62f * k * ABOUT(5.0f, -7.4f, -6.2f, 1.9f, 3.4f, 2.8f);
    q[1] += 0.50f * ABOUT(2.9f, -9.4f, -4.9f, 1.15f, 3.2f, 1.9f) + 0.42f * ABOUT(4.1f, -8.6f, -8.2f, 1.2f, 3.2f, 1.7f);
    // Under the lower lip it is drawn in, over a chin that is a knob of its own.
    q[1] += 0.55f * ABOUT(0.f, -9.6f, -9.0f, 3.4f, 3.f, 0.95f);
    q[1] -= 0.50f * ABOUT(0.9f, -9.6f, -10.6f, 2.0f, 3.f, 1.5f);
    // The nape goes on into the hump: it does not tuck in under the skull as if the head were set on.
    q[1] += 0.7f * ABOUT(0.f, 7.5f, -5.5f, 6.0f, 5.0f, 5.0f);
    q[0] += 0.8f * ABOUT(4.6f, 4.5f, -6.0f, 3.4f, 5.0f, 4.4f);
    // ---- the nose
    float bulb = b->bulb;
    q[0] += leastf(x, 2.2f) * b->nose[0] * sqrtf(ABOUT(1.0f, -10.4f, -3.9f, 2.9f, 3.4f, 2.6f));
    float tip = ABOUT(0.f, -11.6f, -4.0f, 2.6f, 3.4f, 3.4f);
    q[1] -= b->nose[1] * tip;
    q[2] -= b->nose[2] * tip;
    q[1] += b->nose[3] * ABOUT(0.f, -10.4f, -1.2f, 1.9f, 3.2f, 3.4f);
    q[1] -= bulb * (ABOUT(1.7f, -10.0f, -3.9f, 1.5f, 2.8f, 1.7f) + 0.6f * ABOUT(0.f, -11.6f, -3.6f, 1.3f, 2.6f, 1.6f));
    // The bone ends half way down and the gristle begins: a step in the ridge, wider there than over it.
    q[1] -= 0.55f * bulb * ABOUT(0.f, -10.8f, -0.9f, 1.5f, 2.8f, 1.2f);
    q[0] += leastf(x, 1.4f) * 0.45f * bulb * ABOUT(0.8f, -10.2f, -0.9f, 2.0f, 3.f, 1.5f);
    // The wing curls round its hole, with a groove behind it.
    q[0] += 0.40f * bulb * ABOUT(2.0f, -9.8f, -4.2f, 1.4f, 2.0f, 1.2f);
    q[2] -= 0.30f * bulb * ABOUT(0.f, -11.4f, -4.3f, 1.2f, 2.4f, 1.3f);
    // Between nose and cheek the skin runs on: no step where one ends.
    q[1] -= 0.45f * bulb * ABOUT(2.9f, -8.6f, -3.2f, 2.2f, 3.4f, 3.2f);
    return v3(q[0], q[1], q[2]);
}

/// The length of a head's centimetre on such a body, whose head is not as high as the template has it.
bool brute_cm(const HumanRecipe *h, SkelBones b, float *out) {
    if (!brute_of(h->kind)) return false;
    float y = human_young(h);
    *out = body_bone(b, "pelvis").c[2] / (0.96f * (float)h->legs * (1.f - 0.16f * y)) * 0.235f * (float)h->head * (1.f + 0.42f * y) / 23.2f;
    return true;
}
static bool begins(const char *a, const char *with) { return !strncmp(a, with, strlen(with)); }
static bool any_of(const char *a, const char *const *with, int n) {
    for (int i = 0; i < n; i++) if (begins(a, with[i])) return true;
    return false;
}
static bool ends(const char *a, const char *with) { size_t n = strlen(a), k = strlen(with); return n >= k && !strcmp(a + n - k, with); }
/// Its bones, from a person's: the head hung ahead, the forearms long, and all of it as tall as was asked for.
void brute_bones(const HumanRecipe *h, SkelBones b) {
    static const char *const LINE[9] = {"pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"};
    static const char *const ARM[9] = {"clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"};
    // How many degrees each stretch of the back leans ahead, from the hips to the skull, on one bent as far as it goes.
    static const float LEAN[8] = {-6.f, 4.f, 20.f, 40.f, 58.f, 72.f, 60.f, 40.f};
    const Brute *x = brute_of(h->kind);
    if (!x) return;
    // Each stretch of the back leans so much further ahead than the one under it, and is as long as it was.
    float k = (float)h->hunch;
    V3 was[9], now[9];
    for (int i = 0; i < 9; i++) now[i] = was[i] = body_bone(b, LINE[i]);
    for (int i = 0; i < 8; i++) {
        V3 d = sub(was[i + 1], was[i]);
        float r = to_radians(LEAN[i]) * k, sn = sinf(r), cs = cosf(r);
        now[i + 1] = add(now[i], v3(0.f, d.c[1] * cs - d.c[2] * sn, d.c[2] * cs + d.c[1] * sn));
    }
    // The hips go back under it, and the weight stays over the feet.
    float back = 0.30f * (now[6].c[1] - was[6].c[1]);
    for (int i = 0; i < 9; i++) {
        now[i].c[1] -= back;
        for (size_t j = 0; j < b.n; j++) if (!strcmp(AT(b, j).name, LINE[i])) { AT(b, j).at = now[i]; break; }
    }
    // The arms go with the top of the ribs, and roll ahead round them.
    V3 by = sub(lerp(now[5], now[6], 0.35f), lerp(was[5], was[6], 0.35f));
    for (size_t i = 0; i < b.n; i++) {
        SkelBone *j = &AT(b, i);
        if (any_of(j->name, ARM, 9)) j->at = add(j->at, v3(0.f, by.c[1] - 0.012f * k * (was[6].c[2] - was[0].c[2]) / 0.5f, by.c[2]));
        if (begins(j->name, "thigh_")) j->at.c[1] -= back;
        if (begins(j->name, "calf_")) j->at.c[1] -= 0.25f * back;
    }
    for (int side = 0; side < 2; side++) {
        V3 far = mul(sub(body_bone(b, side ? "hand_r" : "hand_l"), body_bone(b, side ? "lowerarm_r" : "lowerarm_l")), x->forearm - 1.f);
        for (size_t i = 0; i < b.n; i++) { SkelBone *j = &AT(b, i); if (ends(j->name, side ? "_r" : "_l") && any_of(j->name, ARM + 3, 6)) j->at = add(j->at, far); }
    }
    float cm;
    if (!brute_cm(h, b, &cm)) return;
    // The top of its skull over the middle of its head.
    float top = brute_press(x, v3(0.f, 0.5f, 11.4f)).c[2], tall = body_bone(b, "head").c[2] + (11.7f + top) * cm;
    for (size_t i = 0; i < b.n; i++) AT(b, i).at = mul(AT(b, i).at, (float)h->height / tall);
}
