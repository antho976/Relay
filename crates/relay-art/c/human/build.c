#include <stdio.h>
#include "human/make.h"
#include "human/words.h"
#include "tex/noise.h"

const char *const human_FACE[FACE_SLIDERS] = {
    "skull", "forehead", "brow", "eye_size", "eye_open", "eye_wide", "eye_tilt", "eye_deep", "lids", "nose_long", "nose_wide", "nose_bridge", "nose_tip", "cheekbones", "cheeks", "mouth_wide", "lips", "mouth_out",
    "jaw_wide", "jaw_long", "chin", "ears", "ears_out", "ears_point", "eye_fold", "nose_bend", "uneven",
    "face_wide", "profile", "skull_long", "crown", "temples", "brow_high", "jaw_angle", "chin_wide", "chin_long", "nose_root", "nose_ridge", "nose_ball", "nostrils", "lip_upper", "mouth_curve", "philtrum",
};
const char *const human_KINDS[HUMAN_KINDS] = {"human", "child", "elf", "dwarf", "goblin", "orc", "ogre", "troll", "giant", "toon"};
const BodySlider human_BODY[BODY_SLIDERS] = {
    {"masc", 0., 1.}, {"muscle", 0., 1.}, {"weight", 0., 2.}, {"age", 5., 95.}, {"legs", 0.4, 1.8}, {"arms", 0.5, 1.8}, {"shoulders", 0.6, 2.}, {"hips", 0.6, 2.}, {"head", 0.5, 2.5}, {"neck", 0.3, 2.}, {"hands", 0.5, 2.}, {"hunch", 0., 1.},
};
static bool same(const char *a, const char *b) { return !strcmp(a, b); }
static bool begins(const char *a, const char *with) { return !strncmp(a, with, strlen(with)); }
static size_t slider(const char *n) {
    for (size_t i = 0; i < FACE_SLIDERS; i++) if (same(human_FACE[i], n)) return i;
    return NO_BONE;
}

typedef struct { const char *kind; double height, weight, muscle, neck, legs, masc, head, shoulders, hips, hands, feet, arms, age, hunch; WordMove face[24]; } Usual;
static const Usual USUAL[HUMAN_KINDS] = {
    {"human", 1.75, .5, .5, 1., 1., .5, 1., 1., 1., 1., 1., 1., 30., 0., {{0}}},
    {"child", 1.28, .5, .5, 1., 1., .5, 1., 1., 1., 1., 1., 1., 8., 0., {{0}}},
    {"elf", 1.86, .3, .45, 1.05, 1.05, .4, 1., 1., 1., 1., 1., 1., 30., 0.,
        {{"ears_point", 0.75}, {"ears", 0.35}, {"eye_tilt", 0.6}, {"eye_size", 0.3}, {"cheekbones", 0.7}, {"jaw_wide", -0.5}, {"chin", -0.2}, {"nose_wide", -0.4}, {"cheeks", -0.5}}},
    {"dwarf", 1.32, 0.72, 0.8, 0.6, 0.72, 0.85, 1.28, 1.3, 1.25, 1.3, 1.3, 0.95, 30., 0.,
        {{"nose_wide", 0.8}, {"nose_long", 0.3}, {"brow", 0.7}, {"jaw_wide", 0.8}, {"cheeks", 0.4}, {"ears", 0.2}, {"cheekbones", 0.3}}},
    {"goblin", 1.15, 0.42, 0.5, 0.6, 0.82, 0.7, 1.5, 1.02, 0.95, 1.45, 1.4, 1.22, 45., 0.,
        {{"ears_point", 1.}, {"ears", 1.}, {"ears_out", 1.}, {"nose_long", 1.}, {"nose_bridge", 0.7}, {"nose_tip", -0.7}, {"nose_wide", 0.2}, {"eye_size", 0.8}, {"eye_open", 0.3}, {"brow", 0.8}, {"jaw_wide", -0.4}, {"chin", 0.7}, {"mouth_wide", 1.}, {"lips", -0.6}, {"cheekbones", 0.7}, {"cheeks", -0.8}, {"forehead", -0.6}, {"skull", -0.2}}},
    {"giant", 3.4, 0.72, 0.9, 0.6, 0.88, 1., 1.0, 1.34, 1.3, 1.25, 1.2, 1.12, 30., 0.,
        {{"brow", 1.}, {"eye_size", -0.5}, {"eye_deep", 0.7}, {"jaw_wide", 1.}, {"jaw_long", 0.3}, {"chin", 0.7}, {"nose_wide", 0.9}, {"nose_tip", -0.2}, {"mouth_wide", 0.5}, {"lips", -0.2}, {"forehead", -0.8}, {"skull", -0.4}, {"ears", -0.2}, {"cheekbones", 0.6}}},
    // These three are pressed further by brute.c. Each is known by its black outline alone: the orc upright, broad and hard, the ogre wide,
    // with a belly and a small head, the troll long, thin and stooped, its hands at its knees.
    {"orc", 1.98, 0.42, 1., 0.62, 0.92, 1., 1.02, 1.56, 1.12, 1.42, 1.30, 1.06, 38., 0.24,
        {{"brow", 1.}, {"eye_size", -0.6}, {"eye_deep", 0.8}, {"eye_open", -0.2}, {"eye_tilt", 0.5}, {"jaw_wide", 1.}, {"chin", 0.8}, {"nose_wide", 1.}, {"nose_long", -0.5}, {"nose_bridge", -1.}, {"nose_tip", 0.6}, {"mouth_wide", 0.9}, {"lips", 0.2}, {"forehead", -1.}, {"ears", 0.3}, {"ears_out", 0.5}, {"ears_point", 0.9}, {"cheekbones", 1.}, {"cheeks", -0.1}}},
    {"ogre", 2.7, 1.1, 0.85, 0.62, 0.78, 1., 1.10, 1.56, 1.24, 1.55, 1.50, 1.30, 48., 0.66,
        {{"brow", 0.9}, {"eye_size", -0.7}, {"eye_deep", 0.8}, {"eye_open", -0.2}, {"lids", 0.3}, {"eye_tilt", 0.5}, {"jaw_wide", 1.}, {"chin", 0.3}, {"nose_wide", 1.}, {"nose_long", -0.3}, {"nose_bridge", -1.}, {"nose_tip", 0.5}, {"mouth_wide", 1.}, {"lips", 0.3}, {"forehead", -1.}, {"ears", -0.5}, {"ears_out", 0.4}, {"cheekbones", 0.3}, {"cheeks", 0.6}}},
    {"troll", 3.0, 0.12, 0.75, 1.12, 0.98, 1., 0.95, 1.10, 0.94, 1.52, 1.36, 1.42, 58., 0.78,
        {{"brow", 1.}, {"eye_size", -0.4}, {"eye_deep", 1.}, {"jaw_wide", 0.2}, {"jaw_long", 0.8}, {"chin", 1.}, {"nose_wide", 0.5}, {"nose_long", 1.}, {"nose_bridge", 1.}, {"nose_tip", -1.}, {"mouth_wide", 1.}, {"lips", -0.5}, {"forehead", -1.}, {"ears", 1.}, {"ears_out", 0.8}, {"ears_point", 1.}, {"cheekbones", 1.}, {"cheeks", -1.}}},
    // Large head and eyes, small nose: a stylised game's friendly people.
    {"toon", 1.6, .5, .5, 0.8, 1., 0.45, 1.42, 1., 1., 1.2, 1.2, 1., 30., 0.,
        {{"eye_size", 1.}, {"eye_open", 0.6}, {"nose_long", -0.6}, {"nose_wide", -0.3}, {"nose_bridge", -0.6}, {"nose_tip", 0.6}, {"jaw_wide", -0.3}, {"jaw_long", -0.4}, {"cheeks", 0.4}, {"brow", -0.6}, {"skull", 0.4}, {"eye_deep", -0.5}}},
};
bool human_of(const char *kind, HumanRecipe *out) {
    for (size_t i = 0; i < HUMAN_KINDS; i++) {
        const Usual *u = &USUAL[i];
        if (!same(u->kind, kind)) continue;
        *out = (HumanRecipe){.kind = u->kind, .height = u->height, .masc = u->masc, .muscle = u->muscle, .weight = u->weight, .age = u->age, .legs = u->legs, .arms = u->arms, .shoulders = u->shoulders,
            .hips = u->hips, .head = u->head, .neck = u->neck, .hands = u->hands, .feet = u->feet, .hunch = u->hunch, .tris = 40000};
        for (size_t k = 0; k < 24 && u->face[k].name; k++) out->face[slider(u->face[k].name)] = u->face[k].by;
        // Hair hides none of the brow they are known by.
        out->brows = !brute_of(kind);
        return true;
    }
    return false;
}

bool human_lacks(const HumanRecipe *h, const char *part) {
    for (size_t i = 0; i < h->without.n; i++) if (same(AT(h->without, i), part)) return true;
    return false;
}
bool human_has(const HumanRecipe *h, const char *part) { return !human_lacks(h, part) && !human_lacks(h, "trunk"); }
bool human_keeps(const HumanRecipe *h, const char *bone) {
    static const char *const ARM[9] = {"clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"};
    size_t n = strlen(bone);
    while (n >= 2 && !memcmp(bone + n - 2, "_l", 2)) n -= 2;
    while (n >= 2 && !memcmp(bone + n - 2, "_r", 2)) n -= 2;
    bool leg = (n == 5 && !memcmp(bone, "thigh", 5)) || (n == 4 && (!memcmp(bone, "calf", 4) || !memcmp(bone, "foot", 4) || !memcmp(bone, "ball", 4)));
    bool arm = false, head = (n >= 4 && !memcmp(bone, "neck", 4)) || (n >= 4 && !memcmp(bone, "head", 4));
    for (int i = 0; i < 9; i++) arm |= n >= strlen(ARM[i]) && begins(bone, ARM[i]);
    bool top = n == 8 && (!memcmp(bone, "spine_04", 8) || !memcmp(bone, "spine_05", 8));
    return !((leg && human_lacks(h, "legs")) || (arm && !human_has(h, "arms")) || (head && !human_has(h, "head")) || (top && human_lacks(h, "trunk")));
}
float human_face(const HumanRecipe *h, const char *n) {
    size_t i = slider(n);
    return i == NO_BONE ? 0.f : (float)h->face[i];
}
static int32_t whole32(double x) { return x >= 2147483647. ? INT32_MAX : x >= -2147483648. ? (int32_t)x : x < 0. ? INT32_MIN : 0; }
uint32_t human_own(const HumanRecipe *h) {
    if (h->seed) return h->seed;
    // One that was given none has what its height and frame say, so that two people nobody told apart are two people. The usual one of all,
    // neither tall nor short nor of either frame, has 0.
    int32_t tall = whole32(round(h->height * 100.)), masc = whole32(round(h->masc * 20.));
    return tall == 175 && masc == 10 ? 0 : noise_hash(tall, masc, 41, 0) % 100000 + 1;
}
float human_born(const HumanRecipe *h, const char *n) {
    if (h->seed || !same(h->kind, "human")) return 0.f;
    uint32_t own = human_own(h);
    return own ? (float)human_off(n, 43, own) * 0.8f : 0.f;
}
float human_young(const HumanRecipe *h) { return (float)within((18. - h->age) / 13., 0., 1.); }
float human_old(const HumanRecipe *h) { return (float)within((h->age - 40.) / 40., 0., 1.2); }

static SkelBone *find(SkelBones b, const char *n) {
    for (size_t i = 0; i < b.n; i++) if (same(AT(b, i).name, n)) return &AT(b, i);
    return 0;
}
bool human_bones(Mem *m, const HumanRecipe *h, SkelBones *out, const char **why) {
    double y = (double)human_young(h);
    Build b = {.height = h->height, .legs = h->legs * (1. - 0.16 * y), .arms = h->arms * 1.12 * (1. - 0.1 * y), .width = h->shoulders * (0.92 + 0.17 * h->masc) * (1. - 0.12 * y),
        .head = h->head * (1. + 0.42 * y), .neck = h->neck * 0.86 * (1. - 0.2 * y), .length = 1., .fingers = true, .tail = 0};
    *out = (SkelBones){0};
    if (!skel_template(m, "biped", &b, (NearAsk){0}, out, why)) return false;
    // The hips have a width of their own.
    float w = (float)(h->hips * (1. - 0.08 * y) * (1.06 - 0.14 * h->masc) / (h->shoulders * (0.92 + 0.17 * h->masc)));
    // One of great weight stands with them apart.
    bool brute = brute_of(h->kind) != 0;
    for (size_t i = 0; i < out->n; i++) {
        SkelBone *j = &AT(*out, i);
        const char *n = j->name;
        if (!begins(n, "thigh_") && !begins(n, "calf_") && !begins(n, "foot_") && !begins(n, "ball_")) continue;
        // Legs run in toward the feet, as they do under a pelvis.
        j->at.c[0] *= w * (*n == 't' ? (brute ? 1.10f : 1.f) : *n == 'c' ? (brute ? 1.24f : 0.92f) : (brute ? 1.30f : 0.84f));
    }
    brute_bones(h, *out);
    for (int side = 0; side < 2; side++) {
        float s = side ? -1.f : 1.f;
        const SkelBone *w_ = find(*out, side ? "hand_r" : "hand_l"), *e = find(*out, side ? "lowerarm_r" : "lowerarm_l"), *mid = find(*out, side ? "middle_01_r" : "middle_01_l");
        if (!w_ || !e || !mid) continue;
        V3 wrist = w_->at, elbow = e->at, at[5][3];
        // How far its middle knuckle is says how large a hand it is.
        float k = len(sub(mid->at, wrist)) / 0.0855f * (float)h->hands;
        wrist.c[0] *= s;
        elbow.c[0] *= s;
        hand_joints(wrist, elbow, k, at);
        for (int f = 0; f < 5; f++) for (int i = 0; i < 3; i++) {
            SkelBone *x = find(*out, rig_words(m, "%s_0%d_%c", hand_NAMES[f], i + 1, side ? 'r' : 'l'));
            if (x) x->at = v3(at[f][i].c[0] * s, at[f][i].c[1], at[f][i].c[2]);
        }
    }
    return true;
}

// ---- words.rs
typedef struct { const char *word; double is; } Told;
static const Told AGES[8] = {{"child", 8.}, {"teenage", 16.}, {"young", 22.}, {"middle-aged", 48.}, {"ageing", 58.}, {"old", 70.}, {"elderly", 76.}, {"ancient", 90.}};
static const Told MUCH[8] = {{"slightly", 0.4}, {"a little", 0.5}, {"somewhat", 0.6}, {"rather", 0.8}, {"quite", 1.}, {"very", 1.45}, {"extremely", 1.8}, {"really", 1.45}};
enum { SAID = sizeof WORDS / sizeof *WORDS };

Words human_words(Mem *m) {
    Words w = {0};
    for (int i = 0; i < 8; i++) PUSH(m, w, AGES[i].word);
    for (int i = 0; i < SAID; i++) PUSH(m, w, WORDS[i].word);
    return w;
}
/// `text` with each `from` a `to`.
static const char *instead(Mem *m, const char *text, const char *from, const char *to) {
    Bytes o = {0};
    size_t n = strlen(from);
    while (*text) {
        if (!strncmp(text, from, n)) { bytes_put(m, &o, to, strlen(to)); text += n; } else bytes_put(m, &o, text++, 1);
    }
    bytes_put(m, &o, "", 1);
    return (const char *)o.p;
}
/// How many bytes the blank here takes, 0 if none is: a word may be set off by any blank there is (char::is_whitespace), a no-break space too.
static size_t blank(const char *s, size_t n) {
    const unsigned char *u = (const unsigned char *)s;
    if (n && (u[0] == ' ' || (u[0] >= 9 && u[0] <= 13))) return 1;
    if (n > 1 && u[0] == 0xc2 && (u[1] == 0x85 || u[1] == 0xa0)) return 2;
    if (n < 3 || u[0] < 0xe1 || u[0] > 0xe3) return 0;
    unsigned c = (u[0] & 15u) << 12 | (u[1] & 63u) << 6 | (u[2] & 63u);
    return c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 ? 3 : 0;
}
static const char *joined(Mem *m, Words w, size_t from, size_t n) {
    const char *o = "";
    for (size_t i = 0; i < n; i++) o = rig_words(m, "%s%s%s", o, i ? " " : "", AT(w, from + i));
    return o;
}
static const char *listed(Mem *m, Words w) {
    const char *o = "";
    for (size_t i = 0; i < w.n; i++) o = rig_words(m, "%s%s%s", o, i ? ", " : "", AT(w, i));
    return o;
}
static bool has_word(const char *in, const char *word) {
    size_t n = strlen(word);
    for (const char *p = in;; p++) {
        size_t l = strcspn(p, " -");
        if (l == n && !memcmp(p, word, n)) return true;
        p += l;
        if (!*p) return false;
    }
}
static const char *unknown(Mem *m, const char *rest, const char *word, const char *last, NearAsk near) {
    Words all = human_words(m), like = {0};
    // Those that share its noun or its first word say more than all of them.
    for (size_t i = 0; i < all.n; i++) if (has_word(AT(all, i), last) || has_word(AT(all, i), word)) PUSH(m, like, AT(all, i));
    const char *n = near.near ? near.near(near.of, rest, all.p, all.n) : 0;
    if (!n && near.near) n = near.near(near.of, word, all.p, all.n);
    if (n) return rig_words(m, "human() `face` does not know %s; did you mean %s?", rig_quoted(m, rest), rig_quoted(m, n));
    if (like.n) return rig_words(m, "human() `face` does not know %s; there are %s", rig_quoted(m, rest), listed(m, like));
    return rig_words(m, "human() `face` does not know %s; it knows %s", rig_quoted(m, rest), listed(m, all));
}
static const Told *told(Mem *m, const Told *of, Words w, size_t i, bool dashed, size_t *l) {
    for (*l = 2; *l; --*l) {
        if (i + *l > w.n) continue;
        const char *s = joined(m, w, i, *l), *d = dashed ? instead(m, s, " ", "-") : s;
        for (int k = 0; k < 8; k++) if (same(of[k].word, s) || same(of[k].word, d)) return &of[k];
    }
    return 0;
}
static const Said *said(Mem *m, Words w, size_t i, size_t *l) {
    for (*l = 3; *l; --*l) {
        if (i + *l > w.n) continue;
        const char *s = joined(m, w, i, *l), *nose = instead(m, s, "noses", "nose"), *d = instead(m, s, " ", "-");
        for (int k = 0; k < SAID; k++) if (same(WORDS[k].word, s) || same(WORDS[k].word, nose) || same(WORDS[k].word, d)) return &WORDS[k];
    }
    return 0;
}
bool human_say(Mem *m, HumanRecipe *h, const char *text, NearAsk near, bool *aged, const char **why) {
    static const char *const NOTHING[] = {"an", "the", "of", "his", "her", "their", "man", "woman", "person", "face,"};
    *aged = false;
    char *low = 0;
    size_t cap = 0, n = strlen(text);
    low = mem_grow(m, low, &cap, n + 1, 1);
    for (size_t i = 0; i < n; i++) low[i] = (char)(text[i] >= 'A' && text[i] <= 'Z' ? text[i] + 32 : text[i]);
    text = instead(m, instead(m, instead(m, instead(m, low, " and ", ","), " with ", ","), ".", ","), ";", ",");
    while (*text) {
        size_t end = strcspn(text, ",");
        Words w = {0};
        for (size_t i = 0; i < end;) {
            size_t k = i, gap = 0;
            while (k < end && !(gap = blank(text + k, end - k))) k++;
            if (k > i) {
                const char *word = rig_words(m, "%.*s", (int)(k - i), text + i);
                bool is = true;
                for (size_t x = 0; x < sizeof NOTHING / sizeof *NOTHING; x++) is &= !same(word, NOTHING[x]);       // an article says nothing
                if (is) PUSH(m, w, word);
            }
            i = k + gap;
        }
        text += end + (text[end] == ',');
        double much = 1.;
        for (size_t i = 0, l; i < w.n;) {
            const Told *t = told(m, MUCH, w, i, false, &l);
            if (t) { much = t->is; i += l; continue; }
            if (same(AT(w, i), "a")) { i++; continue; }
            t = told(m, AGES, w, i, true, &l);
            if (t) {
                h->age = t->is > 40. ? least(40. + (t->is - 40.) * much, 95.) : t->is;
                *aged = true;
                i += l;
                much = 1.;
                continue;
            }
            const Said *s = said(m, w, i, &l);
            if (!s) {
                if (same(AT(w, i), "face")) { i++; continue; }
                *why = unknown(m, joined(m, w, i, w.n - i), AT(w, i), AT(w, w.n - 1), near);
                return false;
            }
            for (size_t k = 0; k < s->n; k++) {
                double by = s->by[k].by * much;
                const char *of = s->by[k].name;
                size_t f = slider(of);
                if (same(of, "masc")) h->masc = within(h->masc + by, 0., 1.);
                else if (same(of, "weight")) h->weight = within(h->weight + by, 0., 1.);
                else if (f != NO_BONE) h->face[f] = within(h->face[f] + by, -1.5, 1.5);
            }
            i += l;
            much = 1.;
        }
    }
    return true;
}

static double die(int32_t k, int32_t i, int32_t of, uint32_t seed) { return (double)noise_unit(noise_hash(k, i, of, seed)) * 2. - 1.; }
double human_off(const char *n, int32_t of, uint32_t seed) {
    static const Told MOST[] = {{"ears_point", 0.}, {"eye_fold", 0.}, {"nose_bend", 0.}, {"uneven", 0.3}, {"skull", 0.5}, {"eye_size", 0.5}, {"eye_open", 0.5}, {"lip_upper", 0.5}, {"mouth_out", 0.35}, {"profile", 0.7},
        {"chin", 1.25}, {"lips", 0.7}, {"forehead", 0.7}, {"philtrum", 0.7}, {"eye_tilt", 0.7}, {"mouth_wide", 0.7}, {"mouth_curve", 0.7}};
    double most_ = 1.;
    for (size_t i = 0; i < sizeof MOST / sizeof *MOST; i++) if (same(MOST[i].word, n)) most_ = MOST[i].is;
    if (most_ == 0.) return 0.;
    size_t at = slider(n);
    int32_t k = at == NO_BONE ? 0 : (int32_t)at;
    // Three throws make a middling number likelier than an extreme one.
    double a = die(k, 0, of, seed), b = die(k, 1, of, seed), c = die(k, 2, of, seed), little = (a + b + c) / 3. * 0.9;
    return most_ * (fabs(die(k, 3, of, seed)) < 0.22 ? copysign(1., little) * (0.62 + 0.38 * fabs(die(k, 4, of, seed))) : little);
}
void human_someone(HumanRecipe *h, uint32_t seed) {
    for (size_t k = 0; k < FACE_SLIDERS; k++) h->face[k] = within(h->face[k] + human_off(human_FACE[k], 3, seed), -1.5, 1.5);
    // Few noses are bent, and those a good deal.
    size_t k = slider("nose_bend");
    double sum = -0.;
    for (int32_t i = 0; i < 3; i++) sum += (double)noise_unit(noise_hash(100, i, 3, seed)) * 2. - 1.;
    sum /= 3.;
    h->face[k] = within(h->face[k] + sum * sum * sum * 3., -1.5, 1.5);
    h->seed = seed;
}
