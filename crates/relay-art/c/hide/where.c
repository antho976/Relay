// src/hide/places.rs in C.
#include "hide/hide.h"
#include "hide/in.h"

const char *const hide_WORDS[HIDE_WORDS] = {
    "all", "head", "face", "brow", "eyes", "nose", "cheeks", "lips", "chin", "ears", "scalp", "neck", "nape", "shoulders", "chest", "belly", "back", "flanks", "trunk", "arms", "elbows", "forearms", "hands",
    "knuckles", "palms", "seat", "legs", "thighs", "knees", "shins", "feet", "toes", "soles", "joints",
};
// The same, in the same order.
enum { W_ALL, W_HEAD, W_FACE, W_BROW, W_EYES, W_NOSE, W_CHEEKS, W_LIPS, W_CHIN, W_EARS, W_SCALP, W_NECK, W_NAPE, W_SHOULDERS, W_CHEST, W_BELLY, W_BACK, W_FLANKS, W_TRUNK, W_ARMS, W_ELBOWS, W_FOREARMS, W_HANDS,
    W_KNUCKLES, W_PALMS, W_SEAT, W_LEGS, W_THIGHS, W_KNEES, W_SHINS, W_FEET, W_TOES, W_SOLES, W_JOINTS };

static bool same(const char *a, const char *b) { return !strcmp(a, b); }
bool hide_of_face(const char *w) {
    return same(w, "face") || same(w, "brow") || same(w, "eyes") || same(w, "nose") || same(w, "cheeks") || same(w, "lips") || same(w, "chin") || same(w, "ears") || same(w, "scalp");
}
const char *hide_no_face(Mem *m, const char *call, const char *at, bool head) {
    if (!head) return rig_words(m, "%s at %s: this body has no head to have that on", call, rig_quoted(m, at));
    return rig_words(m, "%s at %s: that is a place on a person's face, and this head is not one: say a place on its bone, such as at=\"head:.5@180\"", call, rig_quoted(m, at));
}
bool hide_back_of_hand(const HideGround *g, const char *side, V3 *out) {
    const HideBone *h = hide_bone_of(g, "hand_", side), *i = hide_bone_of(g, "index_01_", side), *p = hide_bone_of(g, "pinky_01_", side);
    if (!h || !i || !p) return false;
    V3 n = unit(cross(sub(i->at, h->at), sub(p->at, h->at)));
    *out = same(side, "r") ? v3(-n.c[0], -n.c[1], -n.c[2]) : n;
    return true;
}
float hide_at_joint(const HideGround *g, const HideFoot *f, const char *bone, float r) {
    const HideBone *b = hide_bone_of(g, bone, f->at.c[0] < 0.f ? "_r" : "_l");
    return b ? ease(1.6f * (1.f - len(sub(f->at, b->at)) / (r * g->s))) : 0.f;
}

#define OF(...) ({ static const char *const of_[] = {__VA_ARGS__}; hide_of(hang, of_, sizeof of_ / sizeof *of_); })
#define HAND "hand", "thumb", "index", "middle", "ring", "pinky"
#define FOOT "foot", "ball", "toe"
static float trunk(const HideHung *hang) { return OF("spine", "pelvis") + OF("clavicle"); }
static float head(const HideHung *hang) { return OF("head", "jaw", "eye"); }
static float up_it(const HideGround *g, const HideFoot *f) {
    const HideBone *p = hide_bone(g, "pelvis"), *n = hide_bone(g, "neck_01");
    float a = p ? p->at.c[2] : 0.f, b = n ? n->at.c[2] : 1.f;
    return (f->at.c[2] - a) / mostf(b - a, 1e-6f);
}
static float dorsal(const HideGround *g, const HideFoot *f) {
    V3 n;
    return hide_back_of_hand(g, f->at.c[0] < 0.f ? "r" : "l", &n) ? ease(0.5f + 1.4f * dot(n, f->up)) : 1.f;
}
/// Within an egg about `at` with the half sizes `r`.
static float egg(V3 l, V3 at, V3 r) {
    float sum = -0.f;
    for (int i = 0; i < 3; i++) sum += sq((l.c[i] - at.c[i]) / r.c[i]);
    return ease(1.5f * (1.f - sqrtf(sum)));
}
static float knuckles(const HideGround *g, const HideFoot *f, const HideHung *hang) {
    static const char *const at[15] = {"index_01", "index_02", "index_03", "middle_01", "middle_02", "middle_03", "ring_01", "ring_02", "ring_03", "pinky_01", "pinky_02", "pinky_03", "thumb_01", "thumb_02", "thumb_03"};
    if (OF(HAND) <= 0.f) return 0.f;
    float most_ = 0.f;
    for (int i = 0; i < 15; i++) most_ = mostf(most_, hide_at_joint(g, f, at[i], 0.016f));
    return most_ * dorsal(g, f);
}
static float word(const HideGround *g, size_t w, const HideFoot *f, const HideHung *hang) {
    float front = -f->up.c[1], up = f->up.c[2];
    const HideFace *k = g->face;
    V3 l = k ? hide_cm(k, v3(fabsf(f->at.c[0]), f->at.c[1], f->at.c[2])) : v3(0.f, 0.f, 0.f);
    if (w >= W_FACE && w <= W_SCALP && !k) return 0.f;
    switch (w) {
        case W_ALL: return 1.f;
        case W_HEAD: return head(hang);
        case W_FACE: return mostf(head(hang), ease((l.c[2] - hide_cm(k, k->chin).c[2] + 2.f) / 1.5f)) * ease((0.2f - l.c[1]) / 1.5f) * ease((-hide_hairline(k, f->at) + 0.4f) / 0.8f);
        case W_BROW: return ease((l.c[2] - 1.6f) / 0.8f) * ease((-l.c[1] - 2.f) / 1.5f) * ease((-hide_hairline(k, f->at) + 0.4f) / 0.8f);
        case W_EYES: return egg(l, hide_cm(k, k->eye), v3(3.4f, 5.f, 2.8f));
        case W_NOSE: return ease((1.9f * mostf(k->nose_wide, 0.8f) - l.c[0]) / 0.7f) * ease((l.c[2] - hide_cm(k, k->nose).c[2] + 1.6f) / 0.5f) * ease((1.2f - l.c[2]) / 0.8f) * ease((-7.6f - l.c[1]) / 0.8f);
        case W_CHEEKS: return egg(l, hide_cm(k, k->cheek), v3(3.6f, 5.f, 4.6f));
        case W_LIPS: { V3 m = hide_cm(k, k->mouth[0]); return egg(l, v3(0.f, m.c[1], m.c[2]), v3(m.c[0] + 0.9f, 4.f, 1.9f)); }
        case W_CHIN: return egg(l, hide_cm(k, k->chin), v3(3.4f, 4.f, 2.8f));
        case W_EARS: return egg(l, hide_cm(k, k->ear), v3(2.6f, 4.f, 4.4f * k->ear_size));
        case W_SCALP: return head(hang) * ease(hide_hairline(k, f->at) / 0.9f + 0.35f);
        case W_NECK: return OF("neck");
        case W_NAPE: return OF("neck") * ease(0.3f - 1.2f * front);
        case W_SHOULDERS: return leastf(OF("clavicle") + OF("upperarm") * hide_at_joint(g, f, "upperarm", 0.16f), 1.f) * ease(0.9f + up);
        case W_CHEST: return trunk(hang) * ease(0.4f + 1.3f * front) * ease((up_it(g, f) - 0.52f) / 0.12f);
        case W_BELLY: return trunk(hang) * ease(0.4f + 1.3f * front) * ease((0.62f - up_it(g, f)) / 0.12f);
        case W_BACK: return trunk(hang) * ease(0.25f - 1.3f * front);
        case W_FLANKS: return trunk(hang) * ease((fabsf(f->up.c[0]) - 0.35f) / 0.35f) * ease((0.85f - up_it(g, f)) / 0.15f);
        case W_TRUNK: return trunk(hang);
        case W_SEAT: return leastf(OF("pelvis", "thigh"), 1.f) * ease(0.1f - 1.3f * front) * ease((0.12f - up_it(g, f)) / 0.1f) * ease((up_it(g, f) + 0.3f) / 0.1f);
        case W_ARMS: return OF("upperarm", "lowerarm");
        case W_ELBOWS: return hide_at_joint(g, f, "lowerarm", 0.075f);
        case W_FOREARMS: return OF("lowerarm");
        case W_HANDS: return OF(HAND) * dorsal(g, f);
        case W_PALMS: return OF(HAND) * (1.f - dorsal(g, f));
        case W_KNUCKLES: return knuckles(g, f, hang);
        case W_LEGS: return OF("thigh", "calf") + OF(FOOT);
        case W_THIGHS: return OF("thigh");
        case W_KNEES: return hide_at_joint(g, f, "calf", 0.10f) * ease(0.6f + front);
        case W_SHINS: return OF("calf");
        case W_FEET: return OF(FOOT) * ease(1.2f + up * 1.5f);
        case W_TOES: return hide_at_joint(g, f, "ball", 0.075f) * OF(FOOT);
        case W_SOLES: return OF(FOOT) * ease(-0.2f - 1.2f * up);
        case W_JOINTS: {
            float most_ = withinf(knuckles(g, f, hang), 0.f, 1.f);
            most_ = mostf(most_, hide_at_joint(g, f, "lowerarm", 0.075f));
            most_ = mostf(most_, hide_at_joint(g, f, "calf", 0.10f));
            most_ = mostf(most_, hide_at_joint(g, f, "hand", 0.05f));
            return mostf(most_, hide_at_joint(g, f, "foot", 0.07f));
        }
        default: return 0.f;
    }
}
float hide_word(const HideGround *g, const char *w, const HideFoot *f, const HideHung *hang) {
    size_t i = 0;
    while (i < HIDE_WORDS && !same(hide_WORDS[i], w)) i++;
    return withinf(word(g, i, f, hang), 0.f, 1.f);
}
float hide_on(const HideWhere *w, const HideGround *g, const HideFoot *f, const HideHung *hang) {
    if (w->word) return hide_word(g, w->word, f, hang);
    // The far side of a limb is near and no part of it.
    if (dot(f->up, w->up) < -0.35f) return 0.f;
    return ease(1.5f * (1.f - mostf(len(sub(f->at, w->at)) - w->rim, 0.f) / w->r));
}
float hide_most(HideWheres w, const HideGround *g, const HideFoot *f, const HideHung *hang) {
    float most_ = 0.f;
    for (size_t i = 0; i < w.n; i++) most_ = mostf(most_, hide_on(&AT(w, i), g, f, hang));
    return most_;
}
