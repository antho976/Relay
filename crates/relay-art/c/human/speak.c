// The shapes faces are recorded in (speak.h).
#include "human/files.h"
#include "human/head.h"
#include "human/speak.h"
#include "tex/noise.h"
#include <float.h>

static inline float square(float x) { return x * x; }
static inline V3 none3(void) { return v3(0.f, 0.f, 0.f); }

#define L(x) x "Left"
#define R(x) x "Right"
#define LR(x) L(x), R(x)
const char *const speak_NAMES[SPEAK_SHAPES] = {
    L("eyeBlink"), L("eyeLookDown"), L("eyeLookIn"), L("eyeLookOut"), L("eyeLookUp"), L("eyeSquint"), L("eyeWide"),
    R("eyeBlink"), R("eyeLookDown"), R("eyeLookIn"), R("eyeLookOut"), R("eyeLookUp"), R("eyeSquint"), R("eyeWide"),
    "jawForward", R("jaw"), L("jaw"), "jawOpen", "mouthClose", "mouthFunnel", "mouthPucker", R("mouth"), L("mouth"),
    LR("mouthSmile"), LR("mouthFrown"), LR("mouthDimple"), LR("mouthStretch"), "mouthRollLower", "mouthRollUpper", "mouthShrugLower", "mouthShrugUpper",
    LR("mouthPress"), LR("mouthLowerDown"), LR("mouthUpperUp"), LR("browDown"), "browInnerUp", LR("browOuterUp"), "cheekPuff", LR("cheekSquint"), LR("noseSneer"), "tongueOut",
    "tongueUp"};
int speak_shape(const char *name) { for (int i = 0; i < SPEAK_SHAPES; i++) if (!strcmp(speak_NAMES[i], name)) return i; return -1; }
/// A name without its side: how long that is, and which side: 'L', 'R' or 0.
static size_t bare_of(const char *name, char *side) {
    size_t n = strlen(name);
    *side = n > 4 && !strcmp(name + n - 4, "Left") ? 'L' : n > 5 && !strcmp(name + n - 5, "Right") ? 'R' : 0;
    return n - (*side == 'L' ? 4 : *side == 'R' ? 5 : 0);
}
const char *speak_also(const char *old, int k) {
    static const struct { const char *old, *is[4]; } ALSO[9] = {{"blink", {"eyeBlinkLeft", "eyeBlinkRight"}}, {"smile", {"mouthSmileLeft", "mouthSmileRight"}}, {"frown", {"mouthFrownLeft", "mouthFrownRight"}}, {"jaw_open", {"jawOpen"}}, {"pucker", {"mouthPucker"}},
        {"brow_up", {"browInnerUp", "browOuterUpLeft", "browOuterUpRight"}}, {"brow_down", {"browDownLeft", "browDownRight"}}, {"squint", {"eyeSquintLeft", "eyeSquintRight"}}, {"sneer", {"noseSneerLeft", "noseSneerRight"}}};
    size_t n = strlen(old);
    char side, want = n > 2 && !strcmp(old + n - 2, "_l") ? 'L' : n > 2 && !strcmp(old + n - 2, "_r") ? 'R' : 0;
    if (want) n -= 2;
    for (int i = 0; i < 9; i++) if (strlen(ALSO[i].old) == n && !memcmp(ALSO[i].old, old, n)) for (int j = 0; j < 4 && ALSO[i].is[j]; j++) {
        bare_of(ALSO[i].is[j], &side);
        if ((!want || !side || side == want) && !k--) return ALSO[i].is[j];
    }
    return NULL;
}
int speak_twin(int shape) {
    char side, other;
    size_t n = bare_of(speak_NAMES[shape], &side);
    if (side) for (int i = 0; i < SPEAK_SHAPES; i++) if (i != shape && bare_of(speak_NAMES[i], &other) == n && other && !memcmp(speak_NAMES[i], speak_NAMES[shape], n)) return i;
    return shape;
}
const char *speak_across(const char *name) { int i = speak_shape(name); return i < 0 ? name : speak_NAMES[speak_twin(i)]; }
bool speak_close(const HumanRecipe *h) { for (size_t i = 0; i < h->shapes.n; i++) if (speak_shape(AT(h->shapes, i)) >= 0) return true; return false; }

// ---- the file, as assets/scan/make_face.py packs it; it is the program's own
typedef struct { const unsigned char *p; size_t n; } Reads;
static const unsigned char *took(Reads *r, size_t n) { if (n > r->n) give_up("the file of the face's shapes ends too soon"); const unsigned char *p = r->p; r->p += n; r->n -= n; return p; }
static uint32_t number(Reads *r) { const unsigned char *b = took(r, 4); return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
/// How far the points of one list go, onto `by`; NULL passes over it.
static void block(Reads *r, V3s *by) {
    uint32_t runs = number(r), many = number(r), step = number(r);
    float unit_;
    memcpy(&unit_, &step, 4);
    const unsigned char *at = took(r, 8 * (size_t)runs), *v = took(r, 6 * (size_t)many);
    took(r, (4 - 6 * (size_t)many % 4) % 4);
    if (!by) return;
    Reads run = {at, 8 * (size_t)runs};
    size_t k = 0;
    for (uint32_t i = 0; i < runs; i++) {
        size_t from = number(&run), n = number(&run);
        if (n > many - k || from > by->n || n > by->n - from) give_up("the file of the face's shapes has a point that is not there");
        for (size_t j = 0; j < n; j++, k++) for (int c = 0; c < 3; c++) AT(*by, from + j).c[c] = (float)(int16_t)(uint16_t)(v[k * 6 + (size_t)c * 2] | v[k * 6 + (size_t)c * 2 + 1] << 8) * unit_;
    }
}
V3s speak_scanned(Mem *m, const Scan *s, int shape) {
    V3s out = {0};
    SIZED(m, out, s->is.n);
    FILL(out, none3());
    char side, has;
    const char *name = speak_NAMES[shape];
    size_t n = bare_of(name, &side);
    Reads r = {human_face_file.p, human_face_file.n};
    took(&r, 8);
    uint32_t points = number(&r), many = number(&r);
    if (points != s->is.n) give_up("the file of the face's shapes is of other heads than the scans'");
    for (uint32_t i = 0; i < many; i++) {
        const char *is = (const char *)took(&r, 16);
        bool over = number(&r) != 0, both = false;
        took(&r, 12);
        // `jawLeft` has its side in the file, `eyeBlink` has none there and both here.
        char own[17] = {0};
        memcpy(own, is, 16);
        size_t l = bare_of(own, &has);
        both = l == n && !memcmp(own, name, n) && (has || side || !name[n]);
        block(&r, both && side != 'R' ? &out : NULL);
        if (over) block(&r, both && side == 'R' ? &out : NULL);
        if (both) break;
    }
    return out;
}

// ---- lips
enum { ACROSS = 24 };
/// How far the lips stand apart over places across, `a` and `b` laid on.
static void apart(const Scan *s, V3s on, const V3 *a, const V3 *b, float gap[ACROSS]) {
    float up[ACROSS], low[ACROSS], own[ACROSS];
    for (int i = 0; i < ACROSS; i++) { up[i] = FLT_MAX; low[i] = -FLT_MAX; }
    for (size_t i = 0; i < on.n; i++) {
        uint8_t l = AT(s->lip, i);
        bool u = AT(s->upper, i);
        if (AT(s->is, i) || !(u ? l >= 5 && l <= 9 : l >= 4 && l <= 8)) continue;
        V3 p = AT(on, i);
        // By where it is at rest: the two lips are not drawn aside alike.
        size_t c = place((double)(p.c[0] / 0.15f));
        float z = p.c[2] + (a ? a[i].c[2] + b[i].c[2] : 0.f);
        for (size_t k = c ? c - 1 : 0; k <= c + 1 && k < ACROSS; k++) { if (u) up[k] = leastf(up[k], z); else low[k] = mostf(low[k], z); }
    }
    for (int i = 0; i < ACROSS; i++) own[i] = fabsf(up[i]) < 1e3f && fabsf(low[i]) < 1e3f ? withinf(up[i] - low[i], -2.f, 2.f) : 0.f;
    for (int i = 0; i < ACROSS; i++) gap[i] = 0.25f * own[i ? i - 1 : 0] + 0.5f * own[i] + 0.25f * own[i + 1 < ACROSS ? i + 1 : i];
}
/// Each lip half of the way to where the two stand `want` apart.
static void drawn(const Scan *s, V3s on, V3s by, const float now[ACROSS], const float want[ACROSS]) {
    for (size_t i = 0; i < on.n; i++) {
        float k = (float)AT(s->lip, i), x = AT(on, i).c[0] / 0.15f - 0.5f;
        if (k > 20.f || AT(s->is, i) & 2) continue;
        size_t c = place((double)mostf(x, 0.f));
        c = c < ACROSS - 2 ? c : ACROSS - 2;
        float t = withinf(x - (float)c, 0.f, 1.f), g = (now[c] - want[c]) * (1.f - t) + (now[c + 1] - want[c + 1]) * t, w = easef(k / 3.f) * (1.f - easef((k - 9.f) / 9.f));
        AT(by, i).c[2] -= 0.5f * g * w * (AT(s->upper, i) ? 1.f : -1.f);
    }
}
void speak_meet(const Scan *s, V3s on, V3s open, V3s by) {
    if (on.n != s->is.n || open.n != on.n || by.n != on.n) give_up("a scanned head of other points than the scans'");
    float rest[ACROSS], now[ACROSS];
    apart(s, on, NULL, NULL, rest);
    for (int time = 0; time < 3; time++) { apart(s, on, open.p, by.p, now); drawn(s, on, by, now, rest); }
}
void speak_seal(const Scan *s, V3s on) {
    if (on.n != s->is.n) give_up("a scanned head of other points than the scans'");
    float now[ACROSS], want[ACROSS];
    for (int time = 0; time < 4; time++) {
        apart(s, on, NULL, NULL, now);
        // Where there are lips; one that lies over the other further than that is let be.
        for (int i = 0; i < ACROSS; i++) want[i] = now[i] == 0.f ? 0.f : leastf(now[i], -0.045f);
        drawn(s, on, on, now, want);
    }
}

// ---- where skin that is drawn together folds: lines on the usual head, how deep, and how wide a groove. A face is read by these, and a
// shape that only slides its skin about looks like rubber.
typedef struct { int shape; int n; V3 at[4]; float deep, wide; } Crease;
enum { BROW_DOWN, BROW_IN, BROW_OUT, SNEER, SMILE, CHEEK, SQUINT, DIMPLE, FROWN, STRETCH, UPPER, PUCKER, FUNNEL, PRESS, FOLDED };
static const char *const FOLDS[FOLDED] = {"browDownLeft", "browInnerUp", "browOuterUpLeft", "noseSneerLeft", "mouthSmileLeft", "cheekSquintLeft", "eyeSquintLeft", "mouthDimpleLeft", "mouthFrownLeft", "mouthStretchLeft", "mouthUpperUpLeft", "mouthPucker", "mouthFunnel", "mouthPressLeft"};
#define AT3(x, y, z) {{x, y, z}}
static const Crease CREASES[] = {
    // Between the brows, and across the root of the nose.
    {BROW_DOWN, 3, {AT3(0.62f, -9.3f, 0.9f), AT3(0.70f, -9.5f, 2.0f), AT3(0.95f, -9.4f, 3.3f)}, 0.085f, 0.20f},
    {BROW_DOWN, 2, {AT3(-0.8f, -9.2f, 0.55f), AT3(0.8f, -9.2f, 0.55f)}, 0.050f, 0.17f},
    // The forehead.
    {BROW_IN, 3, {AT3(-3.2f, -8.9f, 3.75f), AT3(0.f, -9.6f, 3.45f), AT3(3.2f, -8.9f, 3.75f)}, 0.050f, 0.20f},
    {BROW_IN, 3, {AT3(-3.0f, -8.8f, 4.85f), AT3(0.f, -9.5f, 4.55f), AT3(3.0f, -8.8f, 4.85f)}, 0.055f, 0.20f},
    {BROW_IN, 3, {AT3(-2.6f, -8.6f, 5.95f), AT3(0.f, -9.2f, 5.70f), AT3(2.6f, -8.6f, 5.95f)}, 0.040f, 0.20f},
    {BROW_OUT, 3, {AT3(1.2f, -9.4f, 3.60f), AT3(3.4f, -8.8f, 3.85f), AT3(5.2f, -7.2f, 3.35f)}, 0.050f, 0.20f},
    {BROW_OUT, 3, {AT3(1.2f, -9.3f, 4.70f), AT3(3.4f, -8.6f, 4.95f), AT3(5.0f, -7.2f, 4.45f)}, 0.045f, 0.20f},
    // Beside the nose, high up; and where the cheek is pushed up against it.
    {SNEER, 2, {AT3(0.25f, -9.6f, -0.1f), AT3(1.35f, -8.9f, -0.75f)}, 0.050f, 0.16f},
    {SNEER, 2, {AT3(0.30f, -10.0f, -0.75f), AT3(1.45f, -9.0f, -1.45f)}, 0.050f, 0.16f},
    {SNEER, 3, {AT3(1.95f, -9.6f, -3.3f), AT3(2.35f, -9.7f, -4.4f), AT3(2.9f, -9.4f, -5.5f)}, 0.075f, 0.26f},
    // From the nose's wing past the mouth's corner.
    {SMILE, 4, {AT3(1.95f, -9.7f, -3.8f), AT3(2.55f, -9.7f, -4.8f), AT3(3.30f, -9.2f, -5.9f), AT3(3.75f, -8.6f, -7.3f)}, 0.105f, 0.27f},
    {UPPER, 3, {AT3(1.95f, -9.7f, -3.6f), AT3(2.45f, -9.7f, -4.7f), AT3(3.05f, -9.3f, -5.9f)}, 0.075f, 0.26f},
    // Out from the eye's corner, and under it.
    {CHEEK, 2, {AT3(5.05f, -7.3f, 0.15f), AT3(6.35f, -5.9f, 0.85f)}, 0.048f, 0.15f},
    {CHEEK, 2, {AT3(5.10f, -7.2f, -0.25f), AT3(6.60f, -5.6f, -0.25f)}, 0.055f, 0.15f},
    {CHEEK, 2, {AT3(5.00f, -7.3f, -0.70f), AT3(6.30f, -6.0f, -1.40f)}, 0.048f, 0.15f},
    {CHEEK, 3, {AT3(1.80f, -9.0f, -1.25f), AT3(3.20f, -9.0f, -1.75f), AT3(4.60f, -8.0f, -1.35f)}, 0.050f, 0.18f},
    {SQUINT, 3, {AT3(1.80f, -9.0f, -0.95f), AT3(3.20f, -9.0f, -1.35f), AT3(4.60f, -8.0f, -1.00f)}, 0.050f, 0.16f},
    {SQUINT, 2, {AT3(5.05f, -7.3f, -0.10f), AT3(6.20f, -6.1f, 0.10f)}, 0.035f, 0.15f},
    // Round the corners of the mouth.
    {DIMPLE, 3, {AT3(3.45f, -8.9f, -6.1f), AT3(3.75f, -8.6f, -7.0f), AT3(3.50f, -8.7f, -7.9f)}, 0.090f, 0.22f},
    {FROWN, 3, {AT3(2.95f, -9.0f, -7.5f), AT3(3.20f, -8.8f, -8.5f), AT3(3.10f, -8.5f, -9.6f)}, 0.075f, 0.24f},
    {STRETCH, 3, {AT3(3.55f, -8.8f, -6.0f), AT3(3.95f, -8.4f, -7.2f), AT3(3.85f, -8.2f, -8.6f)}, 0.065f, 0.24f},
    {STRETCH, 2, {AT3(4.45f, -8.0f, -6.4f), AT3(4.60f, -7.7f, -8.4f)}, 0.045f, 0.24f},
    {PRESS, 2, {AT3(3.20f, -9.0f, -6.5f), AT3(3.35f, -8.8f, -7.6f)}, 0.040f, 0.20f},
    // Lips drawn together stand in small upright folds.
    {PUCKER, 2, {AT3(0.42f, -10.8f, -6.35f), AT3(0.52f, -10.6f, -5.35f)}, 0.034f, 0.13f}, {PUCKER, 2, {AT3(0.98f, -10.6f, -6.45f), AT3(1.20f, -10.3f, -5.45f)}, 0.038f, 0.14f},
    {PUCKER, 2, {AT3(1.60f, -10.2f, -6.60f), AT3(1.95f, -9.9f, -5.75f)}, 0.038f, 0.15f}, {PUCKER, 2, {AT3(0.50f, -10.5f, -7.7f), AT3(0.60f, -10.0f, -8.6f)}, 0.030f, 0.14f},
    {PUCKER, 2, {AT3(1.15f, -10.2f, -7.6f), AT3(1.40f, -9.8f, -8.5f)}, 0.032f, 0.15f},
    {FUNNEL, 2, {AT3(0.70f, -10.8f, -6.30f), AT3(0.85f, -10.5f, -5.35f)}, 0.020f, 0.15f}, {FUNNEL, 2, {AT3(1.45f, -10.4f, -6.45f), AT3(1.75f, -10.0f, -5.55f)}, 0.022f, 0.15f},
};
static float crease_at(const Crease *c, V3 q, V3 up) {
    float near = FLT_MAX, end = 0.f;
    for (int k = 0; k + 1 < c->n; k++) {
        V3 v = sub(c->at[k + 1], c->at[k]), o = sub(q, c->at[k]);
        // On the skin, not through the air: how far over or under the line's own height it lies does not count.
        v = sub(v, mul(up, dot(v, up)));
        o = sub(o, mul(up, dot(o, up)));
        float t = dot(o, v) / mostf(dot(v, v), 1e-6f), in = withinf(t, 0.f, 1.f), l = len(sub(o, mul(v, in)));
        if (l < near) { near = l; end = ((float)k + in) / (float)(c->n - 1); }
    }
    float x = near / c->wide;
    if (x > 4.f) return 0.f;
    // Shallow at its ends; and the skin it is made of stands up on both sides of it.
    float run = c->shape == BROW_IN ? 1.f - square(2.f * end - 1.f) * 0.8f : easef(leastf(end, 1.f - end) / 0.28f + 0.12f);
    return c->deep * run * (0.62f * expf(-square((x - 2.05f) / 0.95f)) - expf(-x * x));
}
float speak_deep(const HumanRecipe *h) { return (0.75f + 0.95f * leastf(human_old(h), 1.2f)) * (1.f - 0.75f * human_young(h)); }
float speak_fold(int shape, V3 q, V3 up, float deep) {
    char side;
    const char *name = speak_NAMES[shape];
    size_t n = bare_of(name, &side);
    float by = 0.f;
    if (q.c[1] > -3.f || q.c[2] < -12.f) return 0.f;
    // A right one's folds are on the other half, but for what of them comes over the middle.
    if (side == 'R') { q.c[0] = -q.c[0]; up.c[0] = -up.c[0]; }
    for (size_t i = 0; i < sizeof CREASES / sizeof *CREASES; i++) {
        const Crease *c = &CREASES[i];
        const char *of = FOLDS[c->shape];
        char left;
        size_t l = bare_of(of, &left);
        if (l != n || memcmp(of, name, n) || !left != !side) continue;
        by += crease_at(c, q, up);
    }
    // A chin that is pushed up is all pits.
    if (!strcmp(name, "mouthShrugLower")) {
        float w = 1.f - leastf(square(q.c[0] / 2.1f) + square((q.c[2] + 10.1f) / 1.45f), 1.f);
        if (w > 0.f && q.c[1] < -7.f) by += 0.09f * w * (noise_smooth(v3(q.c[0] * 2.3f + 7.f, q.c[1] * 2.3f, q.c[2] * 2.3f), 41, (Wrap){{0, 0, 0}}) - 0.5f);
    }
    return by * deep;
}

// ---- heads that were never scanned
#define NONE {NULL, 0.f, 0}
#define TWO(...) {__VA_ARGS__}, {__VA_ARGS__}
const SpeakPart *speak_made(int shape) {
    // By the left one; 'l' becomes 'r' for the right.
    static const struct { const char *of; SpeakPart by[4]; } MADE[] = {
        {"eyeBlink", {{"blink", 1.f, 'l'}, NONE, NONE, NONE}}, {"eyeLookDown", {{"blink", 0.42f, 'l'}, NONE, NONE, NONE}}, {"eyeLookIn", {NONE, NONE, NONE, NONE}}, {"eyeLookOut", {NONE, NONE, NONE, NONE}},
        {"eyeLookUp", {{"blink", -0.14f, 'l'}, {"brow_up", 0.10f, 'l'}, NONE, NONE}}, {"eyeSquint", {{"squint", 1.f, 'l'}, NONE, NONE, NONE}}, {"eyeWide", {{"blink", -0.20f, 'l'}, NONE, NONE, NONE}},
        {"jawForward", {NONE, NONE, NONE, NONE}}, {"jawOpen", {{"jaw_open", 1.30f, 0}, NONE, NONE, NONE}}, {"mouthClose", {NONE, NONE, NONE, NONE}},
        {"mouthFunnel", {{"pucker", 0.55f, 0}, {"sneer", 0.35f, 0}, {"jaw_open", 0.12f, 0}, NONE}}, {"mouthPucker", {{"pucker", 1.f, 0}, NONE, NONE, NONE}},
        {"mouthSmile", {{"smile", 1.15f, 'l'}, NONE, NONE, NONE}}, {"mouthFrown", {{"frown", 1.f, 'l'}, NONE, NONE, NONE}}, {"mouthDimple", {{"smile", 0.40f, 'l'}, NONE, NONE, NONE}},
        {"mouthStretch", {{"smile", 0.45f, 'l'}, {"frown", 0.55f, 'l'}, NONE, NONE}}, {"mouthRollLower", {{"pucker", -0.12f, 0}, NONE, NONE, NONE}}, {"mouthRollUpper", {{"pucker", -0.10f, 0}, NONE, NONE, NONE}},
        {"mouthShrugLower", {{"frown", 0.45f, 0}, {"pucker", 0.15f, 0}, NONE, NONE}}, {"mouthShrugUpper", {{"sneer", 0.22f, 0}, {"pucker", 0.12f, 0}, NONE, NONE}},
        {"mouthPress", {{"smile", 0.12f, 'l'}, NONE, NONE, NONE}}, {"mouthLowerDown", {{"jaw_open", 0.14f, 'l'}, NONE, NONE, NONE}}, {"mouthUpperUp", {{"sneer", 0.70f, 'l'}, NONE, NONE, NONE}},
        {"browDown", {{"brow_down", 1.f, 'l'}, NONE, NONE, NONE}}, {"browInnerUp", {{"brow_up", 0.75f, 0}, NONE, NONE, NONE}}, {"browOuterUp", {{"brow_up", 0.90f, 'l'}, NONE, NONE, NONE}},
        {"cheekPuff", {{"pucker", 0.20f, 0}, NONE, NONE, NONE}}, {"cheekSquint", {{"squint", 0.55f, 'l'}, NONE, NONE, NONE}}, {"noseSneer", {{"sneer", 1.f, 'l'}, NONE, NONE, NONE}},
    };
    static const SpeakPart NOTHING[4] = {NONE, NONE, NONE, NONE};
    char side;
    size_t n = bare_of(speak_NAMES[shape], &side);
    for (size_t i = 0; i < sizeof MADE / sizeof *MADE; i++) if (strlen(MADE[i].of) == n && !memcmp(MADE[i].of, speak_NAMES[shape], n)) return MADE[i].by;
    return NOTHING;
}
V3 speak_aside(int shape, float jaw) {
    char side;
    size_t n = bare_of(speak_NAMES[shape], &side);
    float by = side == 'R' ? -1.f : 1.f;
#define OF(word) (n == sizeof word - 1 && !memcmp(speak_NAMES[shape], word, n))
    if (OF("jawForward")) return v3(0.f, -0.80f * jaw, -0.10f * jaw);
    if (OF("jaw") && side) return v3(0.64f * by * jaw, 0.f, 0.f);
#undef OF
    return none3();
}

V3 speak_lips(int shape, V3 off) {
    char side;
    if (bare_of(speak_NAMES[shape], &side) != 5 || strncmp(speak_NAMES[shape], "mouth", 5) || !side) return none3();
    float far = len(v3(off.c[0] * 0.75f, off.c[1] * 0.6f, off.c[2]));
    return v3((side == 'R' ? -0.62f : 0.62f) * (1.f - easef((far - 0.7f) / 2.9f)), 0.f, 0.f);
}

// ---- inside
/// How much of the tongue's a point is and not of the gum it is of one piece with: how far it is outside the tongue on the usual mouth, whose half
/// width and lowest are read here by how far back.
float speak_tongue(V3 q) {
    static const V2 WIDE[8] = {{{-9.06f, 0.f}}, {{-8.9f, 0.66f}}, {{-8.6f, 0.92f}}, {{-8.2f, 1.13f}}, {{-7.6f, 1.43f}}, {{-7.f, 1.62f}}, {{-6.2f, 1.90f}}, {{-5.4f, 2.10f}}};
    static const V2 LOW[6] = {{{-9.04f, -7.71f}}, {{-8.9f, -7.76f}}, {{-8.6f, -8.02f}}, {{-8.2f, -8.16f}}, {{-7.f, -8.21f}}, {{-6.2f, -8.36f}}};
    float y = q.c[1], off = mostf(fabsf(q.c[0]) - skull_read(WIDE, 8, y), skull_read(LOW, 6, y) - q.c[2]) + mostf(-9.04f - y, 0.f);
    return 1.f - easef(off / (0.07f + 0.28f * easef((y + 9.04f) / 1.2f)));
}
V3 speak_inside(int shape, V3 q, float down, const V3 *usual, float jaw, V3 hinge) {
    const char *name = speak_NAMES[shape];
    if (!strcmp(name, "jawOpen")) {
        V3 r = sub(q, hinge);
        float s = sinf(jaw), c = cosf(jaw);
        return mul(sub(v3(r.c[0], r.c[1] * c - r.c[2] * s, r.c[2] * c + r.c[1] * s), r), down);
    }
    bool out = !strcmp(name, "tongueOut"), up = !strcmp(name, "tongueUp");
    if (!out && !up) return mul(speak_aside(shape, 1.f), down);
    if (!usual) return none3();
    // Whole at its tip, nothing at its root.
    float t = withinf(1.f - (usual->c[1] + 9.06f) / 4.9f, 0.f, 1.f);
    if (up) return v3(0.f, 0.02f, 1.45f * t * t * (0.35f + 0.65f * t));
    // Out over the lower teeth and the lip, by where each point comes to lie, and down a little past them.
    float go = 3.3f * powf(t, 1.15f), y = usual->c[1] - go;
    return v3(0.16f * q.c[0] * t * t, -go, 0.86f * easef((-7.4f - y) / 1.9f) - 0.75f * easef((-10.9f - y) / 1.9f));
}
/// A tongue by itself, its left half, on the usual head: that of a scan is grown to what lies under it and cannot come out.
Rind speak_own_tongue(Mem *m, uint32_t rows, uint32_t round) {
    static const V2 WIDE[9] = {{{-9.06f, 0.f}}, {{-9.02f, 0.25f}}, {{-8.92f, 0.47f}}, {{-8.65f, 0.80f}}, {{-8.2f, 1.13f}}, {{-7.6f, 1.48f}}, {{-7.f, 1.66f}}, {{-6.2f, 1.86f}}, {{-3.9f, 1.9f}}};
    static const V2 TOP[7] = {{{-9.06f, -7.58f}}, {{-8.88f, -7.32f}}, {{-8.62f, -7.15f}}, {{-8.07f, -6.90f}}, {{-7.43f, -6.74f}}, {{-6.f, -6.66f}}, {{-3.9f, -6.95f}}};
    static const V2 DEEP[5] = {{{-9.06f, 0.1f}}, {{-8.98f, 0.30f}}, {{-8.6f, 0.52f}}, {{-7.6f, 0.95f}}, {{-3.9f, 1.3f}}};
    Rind out = {0};
    PUSH(m, out.at, v3(0.f, -9.06f, -7.6f));
    for (uint32_t i = 1; i <= rows; i++) {
        // Closer together at the tip.
        float s = (float)i / (float)rows, y = -9.06f + 5.16f * powf(s, 1.9f);
        float w = skull_read(WIDE, 9, y), top = skull_read(TOP, 7, y), deep = skull_read(DEEP, 5, y);
        for (uint32_t j = 0; j <= round; j++) {
            float a = 3.14159265f * (float)j / (float)round, x = j == 0 || j == round ? 0.f : w * powf(sinf(a), 0.8f);
            // The furrow down its middle.
            float in = a < 1.2f ? 0.075f * easef((s - 0.25f) / 0.3f) * expf(-square(x / 0.26f)) : 0.f;
            PUSH(m, out.at, v3(x, y, top - in - deep * 0.5f * (1.f - cosf(a))));
        }
    }
    for (uint32_t j = 0; j < round; j++) PUSH(m, out.tris, ((Tri){{0, 2 + j, 1 + j}}));
    for (uint32_t i = 0; i + 1 < rows; i++) for (uint32_t j = 0; j < round; j++) {
        uint32_t a = 1 + i * (round + 1) + j, b = a + round + 1;
        PUSH(m, out.tris, ((Tri){{a, a + 1, b}}));
        PUSH(m, out.tris, ((Tri){{a + 1, b + 1, b}}));
    }
    return out;
}

// ---- where an eye looks
bool speak_look(int shape, bool left, float *yaw, float *up) {
    const char *name = shape < 0 ? "" : speak_NAMES[shape];
    size_t n = strlen(name);
    *yaw = *up = 0.f;
    if (strncmp(name, "eyeLook", 7) || (name[n - 1] == 't' && name[n - 2] == 'f') != left) return false;
    const char *way = name + 7;
    if (!strncmp(way, "Up", 2)) *up = 25.f;
    else if (!strncmp(way, "Down", 4)) *up = -30.f;
    else *yaw = (!strncmp(way, "Out", 3)) == left ? 30.f : -30.f;
    return true;
}

// ---- the wet of an eye
Rind speak_tear(Mem *m, V3s low, V3 mid, float cm, float fine) {
    V3s line = {0}, up = {0}, out = {0};
    Floats wide = {0}, thick = {0};
    if (low.n < 3) return (Rind){0};
    uint32_t n = fine < 0.5f ? 10 : 22;
    for (uint32_t i = 0; i <= n; i++) {
        float t = (float)i / (float)n, x = t * (float)(low.n - 1);
        size_t k = place((double)x);
        k = k < low.n - 2 ? k : low.n - 2;
        V3 p = lerp(AT(low, k), AT(low, k + 1), x - (float)k), o = unit(sub(p, mid));
        V3 along = unit(sub(AT(low, k + 1), AT(low, k))), over = unit(cross(o, along));
        if (over.c[2] < 0.f) over = mul(over, -1.f);
        float round = powf(mostf(1.f - square(2.f * t - 1.f), 0.f), 0.35f);
        // In the corner between the lid's edge and the ball, a little fuller toward the nose.
        PUSH(m, line, add(p, add(mul(over, 0.030f * cm), mul(o, -0.012f * cm))));
        PUSH(m, up, over);
        PUSH(m, out, o);
        PUSH(m, wide, cm * (0.012f + 0.042f * round * (1.15f - 0.3f * t)));
        PUSH(m, thick, cm * (0.006f + 0.022f * round));
    }
    return mien_lens(m, line, up, out, wide, thick);
}
