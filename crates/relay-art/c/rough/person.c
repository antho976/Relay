// A person to begin from: made by c/human, in its own stance or another, whole, or its head, hand or foot alone; and its places named.
#include <stdio.h>
#include "rough/in.h"
#include "human/make.h"
#include "human/head.h"

static const char *const PARTS[] = {"head", "hand", "foot", NULL};
static RoughSliders sliders(Mem *m, const char *kind) {
    HumanRecipe h;
    RoughSliders o = {0};
    if (!human_of(kind, &h)) return o;
    const struct { const char *name; double v; } own[] = {{"masc", h.masc}, {"muscle", h.muscle}, {"weight", h.weight}, {"age", h.age}, {"legs", h.legs}, {"arms", h.arms}, {"shoulders", h.shoulders}, {"hips", h.hips}, {"head", h.head}, {"neck", h.neck}, {"hands", h.hands}, {"feet", h.feet}};
    for (size_t i = 0; i < sizeof own / sizeof *own; i++) {
        RoughSlider s = {own[i].name, 0.5f, 2.f, (float)own[i].v};
        for (size_t k = 0; k < BODY_SLIDERS; k++) if (!strcmp(human_BODY[k].name, s.name)) s.least = (float)human_BODY[k].least, s.most = (float)human_BODY[k].most;
        PUSH(m, o, s);
    }
    return o;
}
static RoughNames poses(Mem *m, const char *kind) {
    static const char *const ALL[] = {"stand", "open", "sit", "walk"};
    RoughNames o = {0};
    (void)kind;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) PUSH(m, o, ALL[i]);
    return o;
}
typedef struct { HumanRecipe h; RoughPose b; } Person;

// ---- stances: ahead is -Y, a way in the side view as degrees over straight ahead
static V3 way(float degrees, float out) { float a = to_radians(degrees); return v3(out, -cosf(a), sinf(a)); }
static size_t bone(const RoughPose *b, const char *name, int left) {
    char n[40];
    snprintf(n, sizeof n, "%s%s", name, left ? "_l" : "_r");
    return limber_bone(b, n);
}
static void leg(RoughPose *b, int left, float thigh, float shin, float foot, float out) {
    float s = left ? out : -out;
    limber_point(b, bone(b, "thigh", left), bone(b, "calf", left), way(thigh, s));
    limber_point(b, bone(b, "calf", left), bone(b, "foot", left), way(shin, s * 0.2f));
    limber_turn(b, bone(b, "foot", left), limber_pitch(foot));
    limber_turn(b, bone(b, "ball", left), limber_pitch(foot < 0.f ? 0.f : foot));
}
/// The hand goes on from the forearm; the palm of one that hangs faces the thigh.
static void arm(RoughPose *b, int left, float upper, float fore, float out, float in) {
    float s = left ? 1.f : -1.f;
    limber_point(b, bone(b, "upperarm", left), bone(b, "lowerarm", left), way(upper, s * out));
    limber_point(b, bone(b, "lowerarm", left), bone(b, "hand", left), way(fore, -s * in));
}
static void stood(RoughPose *b, const char *pose) {
    if (!strcmp(pose, "open")) return;
    if (!strcmp(pose, "stand")) for (int l = 0; l < 2; l++) arm(b, l, -93.f, -80.f, 0.17f, 0.f);
    if (!strcmp(pose, "walk")) {
        leg(b, 1, -64.f, -80.f, 14.f, 0.03f); leg(b, 0, -104.f, -122.f, -38.f, 0.03f);
        arm(b, 1, -112.f, -86.f, 0.18f, 0.f); arm(b, 0, -72.f, -46.f, 0.18f, 0.05f);
    }
    if (!strcmp(pose, "sit")) for (int l = 0; l < 2; l++) { leg(b, l, -2.f, -90.f, 0.f, 0.22f); arm(b, l, -76.f, -22.f, 0.20f, 0.10f); }
    // Down until what it stands on is on the floor: a toe, or a heel.
    float low = 1e9f;
    for (int l = 0; l < 2; l++) {
        size_t foot = bone(b, "foot", l), ball = bone(b, "ball", l);
        V3 f = AT(b->bones, foot).at, t = AT(b->bones, ball).at;
        low = leastf(low, leastf(limber_at(b, foot, v3(f.c[0], f.c[1] + 0.25f * f.c[2], 0.f)).c[2], limber_at(b, foot, v3(t.c[0], t.c[1], 0.f)).c[2]));
    }
    limber_shift(b, v3(0.f, 0.f, -low));
}
static bool someone(Mem *m, const RoughAsk *a, Person *o, const char **why) {
    bool aged = false;
    SkelBones b = {0};
    if (!human_of(a->kind, &o->h)) { *why = "there is no such person"; return false; }
    if (a->seed) human_someone(&o->h, a->seed);
    if (a->like[0] && !human_say(m, &o->h, a->like, (NearAsk){0}, &aged, why)) return false;
    HumanRecipe *h = &o->h;
    #define S(field_) h->field_ = (double)rough_set(a, #field_, (float)h->field_)
    S(masc); S(muscle); S(weight); S(age); S(legs); S(arms); S(shoulders); S(hips); S(head); S(neck); S(hands); S(feet);
    #undef S
    if (h->age < 18.) h->height = least(0.76 + 0.063 * h->age, 1.7);
    if (a->height > 0.f) h->height = (double)a->height;
    h->tris = 120000, h->brows = false, h->has_hair = false;
    if (!human_bones(m, h, &b, why)) return false;
    o->b = limber_still(m, b);
    // A part of it is had as it was made, straight.
    stood(&o->b, a->part[0] ? "open" : a->pose);
    limber_turned(&o->b, &a->turns);
    return true;
}

// ---- where things are
static void spots(Mem *m, const Person *p, RoughSpots *out, const char *name, const char *on, V3 left) {
    for (int l = 1; l >= 0; l--) {
        char n[48];
        snprintf(n, sizeof n, "%s_%c", name, l ? 'l' : 'r');
        size_t b = bone(&p->b, on, l);
        V3 q = l ? left : v3(-left.c[0], left.c[1], left.c[2]);
        rough_spot_on(m, out, rig_words(m, "%s", n), b == NO_BONE ? q : limber_at(&p->b, b, q), &p->b, b);
    }
}
static void spot(Mem *m, const Person *p, RoughSpots *out, const char *name, const char *on, V3 at) {
    size_t b = limber_bone(&p->b, on);
    rough_spot_on(m, out, name, b == NO_BONE ? at : limber_at(&p->b, b, at), &p->b, b);
}
static void named(Mem *m, const Person *p, RoughSpots *out, unsigned threads) {
    const HumanRecipe *h = &p->h;
    SkelBones b = p->b.bones;
    float cm, s = (float)h->height / 1.8f;
    V3 at = cast_place(h, b, &cm);
    // In centimetres from the head's middle: across, ahead (below 0), up.
    #define FACE(name, x, y, z) spot(m, p, out, name, "head", add(at, mul(v3(x, y, z), cm)))
    #define FACES(name, x, y, z) for (int l_ = 1; l_ >= 0; l_--) FACE(l_ ? name "_l" : name "_r", l_ ? x : -(x), y, z)
    FACES("eye", 3.2f, -8.2f, 0.6f); FACES("brow", 3.4f, -9.0f, 2.4f); FACE("nose", 0.f, -11.6f, -2.8f); FACES("nostril", 1.0f, -10.0f, -3.7f);
    FACE("lips", 0.f, -10.0f, -6.4f); FACES("mouth", 2.6f, -8.6f, -6.4f); FACE("chin", 0.f, -9.2f, -10.0f); FACES("cheek", 5.3f, -6.6f, -2.4f); FACES("jaw", 5.6f, -0.4f, -7.0f);
    FACES("ear", 7.6f, 1.4f, -1.2f); FACES("temple", 6.8f, -4.0f, 2.8f); FACE("forehead", 0.f, -9.4f, 5.4f); FACE("crown", 0.f, 0.6f, 11.6f); FACE("nape", 0.f, 6.6f, -7.0f);
    #undef FACE
    #undef FACES
    #define AT_BONE(name) body_bone(b, name)
    V3 neck = AT_BONE("neck_01"), chest = AT_BONE("spine_04"), waist = AT_BONE("spine_02"), pelvis = AT_BONE("pelvis"), arm_ = AT_BONE("upperarm_l"), elbow = AT_BONE("lowerarm_l"), wrist = AT_BONE("hand_l");
    V3 hip = AT_BONE("thigh_l"), knee = AT_BONE("calf_l"), ankle = AT_BONE("foot_l");
    spot(m, p, out, "neck", "neck_01", neck);          // its middle, as the skeleton has it
    spot(m, p, out, "throat", "neck_01", add(neck, v3(0.f, -0.07f * s, 0.02f * s)));
    spots(m, p, out, "shoulder", "upperarm", add(arm_, v3(0.045f * s, 0.f, 0.03f * s)));
    spot(m, p, out, "chest", "spine_04", v3(0.f, chest.c[1] - 0.13f * s, chest.c[2]));
    spots(m, p, out, "breast", "spine_04", v3(0.10f * s, chest.c[1] - 0.14f * s, chest.c[2] - 0.02f * s));
    spot(m, p, out, "back", "spine_04", v3(0.f, chest.c[1] + 0.09f * s, chest.c[2]));
    spot(m, p, out, "belly", "spine_02", v3(0.f, waist.c[1] - 0.12f * s, waist.c[2]));
    spots(m, p, out, "waist", "spine_02", v3(0.135f * s, waist.c[1], waist.c[2] + 0.02f * s));
    spots(m, p, out, "hip", "pelvis", v3(hip.c[0] + 0.075f * s, pelvis.c[1], hip.c[2] + 0.02f * s));
    spots(m, p, out, "seat", "pelvis", v3(hip.c[0], pelvis.c[1] + 0.11f * s, hip.c[2] - 0.02f * s));
    spots(m, p, out, "elbow", "lowerarm", add(elbow, v3(0.f, 0.035f * s, 0.f)));
    spots(m, p, out, "wrist", "hand", wrist);
    Digits d = hand_digits(h, b);
    HandFrame f = hand_frame(b);
    static const char *const TIPS[5] = {"thumb", "index", "middle", "ring", "pinky"};
    spots(m, p, out, "palm", "hand", hand_place(&f, v3(0.050f, 0.f, -0.016f)));
    for (int i = 0; i < 5; i++) {
        char on[24];
        snprintf(on, sizeof on, "%s_03", TIPS[i]);
        spots(m, p, out, rig_words(m, "%s_tip", TIPS[i]), on, d.c[i].at[3]);
        snprintf(on, sizeof on, "%s_01", TIPS[i]);
        spots(m, p, out, TIPS[i], on, d.c[i].at[0]);
    }
    spots(m, p, out, "knee", "calf", add(knee, v3(0.f, -0.055f * s, 0.f)));
    spots(m, p, out, "ankle", "foot", add(ankle, v3(0.035f * s, 0.f, 0.f)));
    spots(m, p, out, "heel", "foot", v3(ankle.c[0], ankle.c[1] + 0.05f * s, 0.02f * s));
    FootFrame t = foot_frame(m, h, b, foot_size(h, b, body_scale(b)), threads);
    spots(m, p, out, "toe", "ball", t.toes[0][3]);
    spots(m, p, out, "little_toe", "ball", t.toes[4][3]);
    #undef AT_BONE
}

/// Where a part is cut from the rest: a place, the way into the part, and the box round it.
typedef struct { V3 at, way; Box3 in; } Cut;
static Cut cut_of(const Person *p, const char *part) {
    SkelBones b = p->b.bones;
    float s = (float)p->h.height / 1.8f;
    V3 none = v3(1e6f, 1e6f, 1e6f);
    if (!strcmp(part, "hand")) {
        HandFrame f = hand_frame(b);
        V3 at = hand_place(&f, v3(-0.035f, 0.f, 0.f)), far = hand_place(&f, v3(0.10f, 0.f, 0.f)), r = mul(v3(0.17f, 0.17f, 0.17f), f.k);
        return (Cut){at, f.long_, {sub(far, r), add(far, r)}};
    }
    if (!strcmp(part, "foot")) {
        V3 k = body_bone(b, "foot_l"), at = v3(k.c[0], k.c[1], k.c[2] + 0.07f * s);
        return (Cut){at, v3(0.f, 0.f, -1.f), {v3(0.005f, -1e6f, -1.f), v3(1e6f, 1e6f, at.c[2] + 0.05f * s)}};
    }
    V3 n = body_bone(b, "neck_01"), h = body_bone(b, "head"), at = add(n, mul(sub(h, n), 0.10f)), up = unit(sub(h, n));
    return (Cut){at, up, {v3(-1e6f, -1e6f, at.c[2] - 0.10f * s), none}};
}
/// Where the head's skin is laid on the body's the neck has a step, and the collar bones a ragged edge, which a figure's clothes hide: evened out.
static void necked(Mem *m, const Person *p, HumanGroup *skin, unsigned threads) {
    SkelBones b = p->b.bones;
    float s = (float)p->h.height / 1.8f;
    V3 n = body_bone(b, "neck_01"), h = body_bone(b, "head"), c = body_bone(b, "clavicle_l");
    float l = mostf(h.c[2] - n.c[2], 0.01f * s);
    Floats neck = {0}, collar = {0};
    // As wide as it is half way up, the throat stands no farther out than that: over it is only the step.
    float half = 0.04f * s;
    for (size_t i = 0; i < skin->at.n; i++) { V3 q = AT(skin->at, i); float t = (q.c[2] - n.c[2]) / l; if (t > 0.6f && t < 0.8f && fabsf(q.c[0]) < 0.09f * s) half = mostf(half, fabsf(q.c[0])); }
    for (size_t i = 0; i < skin->at.n; i++) {
        V3 q = AT(skin->at, i);
        float t = (q.c[2] - n.c[2]) / l, ahead = n.c[1] + (h.c[1] - n.c[1]) * t - q.c[1], most_ = 0.92f * half + 0.012f * s * easef((1.0f - t) / 0.6f) + 0.055f * s * easef((0.40f - t) / 0.8f);
        // Up to the chin over it, which is at the head's own bone.
        float in = easef((t + 0.55f) / 0.35f) * easef((1.05f - t) / 0.06f) * easef((0.13f * s - fabsf(q.c[0])) / (0.03f * s)) * easef((0.17f * s - fabsf(ahead)) / (0.03f * s));
        if (ahead > most_) AT(skin->at, i).c[1] += (ahead - most_) * 0.92f * in * easef((t + 0.25f) / 0.4f);
        PUSH(m, neck, in);
        PUSH(m, collar, easef(1.4f - fabsf(q.c[2] - c.c[2] + 0.015f * s) / (0.05f * s)) * easef((0.20f * s - fabsf(q.c[0])) / (0.04f * s)));
    }
    limber_even(skin, &collar, 9, threads);
    limber_even(skin, &neck, 100, threads);
}
static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    Person p;
    if (!someone(m, a, &p, why)) return false;
    bool part = a->part[0] != 0, hand = !strcmp(a->part, "hand");
    Cut c = part ? cut_of(&p, a->part) : (Cut){0};
    // A part lies with the middle of its cut at (0, 0, 0), a foot on the floor, a hand with its fingers ahead and its palm down.
    Quat q = STILL;
    V3 off = mul(c.at, -1.f);
    if (hand) {
        HandFrame f = hand_frame(p.b.bones);
        Quat first = quat_between(f.long_, v3(0.f, -1.f, 0.f));
        V3 up = quat_turn(first, f.up);
        q = quat_mul(quat_axis(v3(0.f, 1.f, 0.f), atan2f(-up.c[0], up.c[2])), first);
        off = quat_turn(q, off);
    } else if (!strcmp(a->part, "foot")) off.c[2] = 0.f;
    if (out) {
        named(m, &p, out, threads);
        if (part) {
            RoughSpots all = *out;
            *out = (RoughSpots){0};
            for (size_t i = 0; i < all.n; i++) {
                V3 at = AT(all, i).at;
                bool in = dot(sub(at, c.at), c.way) > 0.f;
                for (int k = 0; k < 3; k++) in = in && at.c[k] > c.in.lo.c[k] && at.c[k] < c.in.hi.c[k];
                if (in) PUSH(m, *out, AT(all, i));
            }
            rough_moved(out, q, off, 1.f);
        }
    }
    if (pose) *pose = limber_laid(m, &p.b, part ? q : STILL, part ? off : v3(0.f, 0.f, 0.f), 1.f);
    if (!steps) return true;
    static const char OPEN[] = "jaw_open";
    if (a->jaw > 0.f) PUSH(m, p.h.shapes, &OPEN[0]);
    if (part) p.h.tris = 280000;
    Human body = {0};
    if (!whole_make(m, skull_lore(m, threads), &p.h, (HumanMores){0}, threads, &body, why)) return false;
    // The bones of its groups go by its own list of names.
    RoughPose still = {0};
    for (size_t i = 0; i < body.names.n; i++) {
        size_t b = limber_bone(&p.b, AT(body.names, i));
        if (b == NO_BONE) { PUSH(m, still.bones, ((SkelBone){AT(body.names, i), NULL, v3(0.f, 0.f, 0.f)})); PUSH(m, still.turn, STILL); PUSH(m, still.at, v3(0.f, 0.f, 0.f)); continue; }
        PUSH(m, still.bones, AT(p.b.bones, b)); PUSH(m, still.turn, AT(p.b.turn, b)); PUSH(m, still.at, AT(p.b.at, b));
    }
    for (size_t g = 0; g < body.parts.n; g++) {
        HumanGroup *x = &AT(body.parts, g);
        if (a->jaw > 0.f) for (size_t j = 0; j < x->moves.n; j++) for (size_t i = 0; i < x->at.n; i++) AT(x->at, i) = add(AT(x->at, i), mul(AT(AT(x->moves, j).by, i), a->jaw));
        if (!g) necked(m, &p, x, threads);
        limber_skin(&still, x, threads);
        knead_group(m, steps, x, a->jaw > 0.f, part ? &c.in : NULL);
    }
    if (part) knead_keep(m, steps, c.at, c.way, 1.f * (float)p.h.height);
    if (part) { knead_turn(steps, q); knead_move(steps, off); }
    return true;
}
static RoughNames bones(Mem *m, const char *kind) {
    HumanRecipe h;
    SkelBones b = {0};
    const char *why = NULL;
    RoughNames o = {0};
    if (human_of(kind, &h) && human_bones(m, &h, &b, &why)) for (size_t i = 1; i < b.n; i++) PUSH(m, o, AT(b, i).name);
    return o;
}
const RoughWay rough_PERSON = {.sliders = sliders, .poses = poses, .parts = PARTS, .bones = bones, .make = make};
