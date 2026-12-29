// src/rig/face.rs in C (talk.h).
#include <float.h>
#include "talk/in.h"
#include "talk/take.h"

typedef struct { const char *shape; float by; } Part;
const char *const talk_FEELINGS[30] = {"joy", "smile", "smirk", "sad", "anger", "fear", "surprise", "disgust", "pain", "effort", "doubt", "tired",
    "laugh", "tender", "proud", "hope", "shy", "guilt", "grief", "worry", "terror", "rage", "contempt", "bored", "confused", "curious", "determined", "awe", "suspicion", "calm"};     // these as close.c has them
/// The first twelve, as shapes of a face that has the nine.
static const Part PARTS[12][5] = {
    {{"smile", 1.f}, {"squint", 0.4f}, {"brow_up", 0.15f}},
    {{"smile", 0.6f}, {"squint", 0.15f}},
    {{"smile_r", 0.75f}, {"squint", 0.2f}, {"brow_up", 0.1f}},
    {{"frown", 0.85f}, {"brow_up", 0.45f}, {"blink", 0.18f}},
    {{"brow_down", 1.f}, {"squint", 0.35f}, {"sneer", 0.35f}, {"frown", 0.4f}},
    {{"brow_up", 1.f}, {"jaw_open", 0.2f}, {"frown", 0.35f}},
    {{"brow_up", 1.f}, {"jaw_open", 0.42f}, {"pucker", 0.2f}},
    {{"sneer", 1.f}, {"squint", 0.45f}, {"brow_down", 0.45f}, {"frown", 0.4f}},
    {{"squint", 0.9f}, {"brow_down", 0.85f}, {"sneer", 0.7f}, {"jaw_open", 0.16f}},
    {{"brow_down", 0.7f}, {"squint", 0.45f}, {"sneer", 0.5f}, {"jaw_open", 0.12f}},
    {{"brow_down", 0.4f}, {"squint", 0.3f}, {"pucker", 0.3f}},
    {{"blink", 0.32f}, {"frown", 0.3f}, {"jaw_open", 0.05f}},
};
/// The mouth's shapes for the sounds of speech: jaw, pucker, smile, upper lip; and how long it takes in plain speech.
static const struct { const char *name; float to[4], long_; } MOUTH[MOUTHS + 1] = {
    {"rest", {0.f, 0.f, 0.f, 0.f}, 0.10f}, {"aa", {0.62f, 0.f, 0.10f, 0.05f}, 0.125f}, {"eh", {0.36f, 0.f, 0.34f, 0.08f}, 0.11f}, {"ih", {0.20f, 0.f, 0.45f, 0.05f}, 0.09f},
    {"oh", {0.44f, 0.60f, 0.f, 0.f}, 0.13f}, {"oo", {0.18f, 0.95f, 0.f, 0.f}, 0.12f}, {"er", {0.22f, 0.42f, 0.f, 0.05f}, 0.10f}, {"mbp", {0.f, 0.12f, 0.f, 0.f}, 0.075f},
    {"fv", {0.07f, 0.f, 0.05f, 0.32f}, 0.085f}, {"l", {0.24f, 0.f, 0.12f, 0.05f}, 0.065f}, {"tdn", {0.13f, 0.f, 0.14f, 0.05f}, 0.06f}, {"sz", {0.06f, 0.f, 0.36f, 0.10f}, 0.09f},
    {"sh", {0.10f, 0.62f, 0.f, 0.12f}, 0.10f}, {"kg", {0.20f, 0.f, 0.08f, 0.f}, 0.065f},
    {"tdn", {0.13f, 0.f, 0.14f, 0.05f}, 0.06f},
};
static bool vowel(int m) { return m >= M_AA && m <= M_ER; }     // two letters, the first an a, e, i or o

static int sound_of(Mem *m, Text s) {
    static const struct { const char *said; int m; } ALL[] = {
        {"", M_REST}, {"sil", M_REST}, {"sp", M_REST}, {"pau", M_REST}, {"_", M_REST},
        {"ao", M_AA}, {"ah", M_AA}, {"a", M_AA}, {"ay", M_AA}, {"aw", M_AA}, {"hh", M_AA}, {"h", M_AA}, {"ae", M_EH}, {"ey", M_EH}, {"e", M_EH}, {"iy", M_IH}, {"y", M_IH}, {"i", M_IH},
        {"ow", M_OH}, {"oy", M_OH}, {"o", M_OH}, {"uw", M_OO}, {"uh", M_OO}, {"w", M_OO}, {"u", M_OO}, {"r", M_ER}, {"m", M_MBP}, {"b", M_MBP}, {"p", M_MBP}, {"f", M_FV}, {"v", M_FV},
        {"t", M_TDN}, {"d", M_TDN}, {"n", M_TDN}, {"th", M_TH}, {"dh", M_TH}, {"dx", M_TDN}, {"s", M_SZ}, {"z", M_SZ}, {"ch", M_SH}, {"jh", M_SH}, {"zh", M_SH},
        {"k", M_KG}, {"g", M_KG}, {"ng", M_KG}, {"x", M_KG}, {"q", M_KG}, {"c", M_KG},
    };
    Ids t = talk_letters(m, s);
    size_t a = 0, b = t.n;
    while (a < b && is_space(t.p[a])) a++;
    while (b > a && is_space(t.p[b - 1])) b--;
    while (b > a && t.p[b - 1] >= '0' && t.p[b - 1] <= '9') b--;
    Ids low = talk_small(m, (Ids){t.p + a, b - a, b - a});
    char is[8];
    if (low.n >= sizeof is) return NO_MOUTH;
    for (size_t i = 0; i < low.n; i++) { if (low.p[i] >= 0x80 || !low.p[i]) return NO_MOUTH; is[i] = (char)low.p[i]; }
    is[low.n] = 0;
    for (int i = 0; i < MOUTHS; i++) if (!strcmp(MOUTH[i].name, is)) return i;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (!strcmp(ALL[i].said, is)) return ALL[i].m;
    return NO_MOUTH;
}
const char *talk_sound(Mem *m, Text s) { int i = sound_of(m, s); return i == NO_MOUTH ? NULL : MOUTH[i].name; }

/// One mouth: which, how long, and how hard it is said.
typedef struct { int m; float long_, hard; } Spelt;
LIST(Spelt, Spelts);
/// A text as mouths and how long each takes, in the time of plain speech; one that begins a word is said harder.
static Spelts spell(Mem *m, Text text) {
    static const struct { const char *p; int m[4]; } PAIRS[30] = {
        #define E NO_MOUTH
        {"tion", {M_SH, M_ER, M_TDN, E}}, {"ough", {M_OH, E}}, {"igh", {M_AA, M_IH, E}}, {"eau", {M_OH, E}}, {"sch", {M_SH, E}},
        {"th", {M_TH, E}}, {"sh", {M_SH, E}}, {"ch", {M_SH, E}}, {"ph", {M_FV, E}}, {"wh", {M_OO, E}}, {"ck", {M_KG, E}}, {"ng", {M_KG, E}}, {"qu", {M_KG, M_OO, E}},
        {"ee", {M_IH, E}}, {"ea", {M_IH, E}}, {"ie", {M_IH, E}}, {"oo", {M_OO, E}}, {"ou", {M_AA, M_OO, E}}, {"ow", {M_AA, M_OO, E}}, {"oa", {M_OH, E}}, {"oi", {M_OH, M_IH, E}}, {"oy", {M_OH, M_IH, E}},
        {"ai", {M_EH, M_IH, E}}, {"ay", {M_EH, M_IH, E}}, {"ey", {M_EH, M_IH, E}}, {"au", {M_OH, E}}, {"aw", {M_OH, E}}, {"er", {M_ER, E}}, {"ir", {M_ER, E}}, {"ur", {M_ER, E}},
        #undef E
    };
    static const struct { uint32_t c; int m; } ONE[] = {
        {'a', M_AA}, {0xE0, M_AA}, {0xE2, M_AA}, {0xE4, M_AA}, {'e', M_EH}, {0xE9, M_EH}, {0xE8, M_EH}, {0xEA, M_EH}, {'i', M_IH}, {'y', M_IH}, {0xEE, M_IH}, {'o', M_OH}, {0xF4, M_OH}, {0xF6, M_OH},
        {'u', M_OO}, {0xF9, M_OO}, {0xFB, M_OO}, {0xFC, M_OO}, {'w', M_OO}, {'m', M_MBP}, {'b', M_MBP}, {'p', M_MBP}, {'f', M_FV}, {'v', M_FV}, {'l', M_L}, {'t', M_TDN}, {'d', M_TDN}, {'n', M_TDN},
        {'s', M_SZ}, {'z', M_SZ}, {'c', M_SZ}, {0xE7, M_SZ}, {'j', M_SH}, {'r', M_ER},
        {'0', M_OH}, {'1', M_AA}, {'2', M_OO}, {'3', M_IH}, {'4', M_OH}, {'5', M_AA}, {'6', M_IH}, {'7', M_EH}, {'8', M_EH}, {'9', M_AA},
    };
    Spelts out = {0};
    #define SAY(which, k, h) PUSH(m, out, (Spelt){which, MOUTH[which].long_ * (k), h})
    Ids own = talk_letters(m, text), low = talk_small(m, own), l = {0};
    for (size_t a = 0, b = 0; a < low.n && b < own.n;) {
        // A word and the space after it, of both.
        size_t from = a, big = 0, all = 0, upper = 0;
        while (a < low.n && !is_space(low.p[a])) a++;
        size_t stop = a;
        a += a < low.n;
        for (bool on = true; on && b < own.n; b++) { uint32_t c = own.p[b]; on = !is_space(c); if (is_alpha(c)) { all++; upper += talk_large(c); } }
        big = all > 1 && upper == all;
        l.n = 0;
        for (size_t i = from; i < a; i++) if (is_alpha(low.p[i]) || is_numeric(low.p[i])) PUSH(m, l, low.p[i]);
        float hard = big ? 1.35f : l.n < 4 ? 0.75f : 1.12f;
        for (size_t i = 0; i < l.n;) {
            bool end = i + 1 == l.n, had = false;
            for (int p = 0; !had && p < 30; p++) {
                size_t n = 0;
                while (PAIRS[p].p[n] && i + n < l.n && l.p[i + n] == (uint32_t)PAIRS[p].p[n]) n++;
                if (PAIRS[p].p[n]) continue;
                bool open = false;
                for (int k = 0; PAIRS[p].m[k] != NO_MOUTH; k++) { int w = PAIRS[p].m[k]; SAY(w, vowel(w) ? hard : 1.f, hard); open |= vowel(w); }
                if (open) hard = 0.8f;
                i += n;
                had = true;
            }
            if (had) continue;
            // A last e is not said, and two alike are one.
            uint32_t c = l.p[i++];
            if ((c == 'e' && end && l.n > 2) || (i > 1 && l.p[i - 2] == c)) continue;
            int w = M_KG;
            for (size_t k = 0; k < sizeof ONE / sizeof *ONE; k++) if (ONE[k].c == c) { w = ONE[k].m; break; }
            bool open = vowel(w) && w != M_ER;
            SAY(w, open ? mostf(hard, 0.8f) : 1.f, hard);
            if (open) hard = 0.8f;
        }
        // Its space may be of more than one letter only at the end of the text, where there is none.
        while (stop > from && is_space(low.p[stop - 1])) stop--;
        uint32_t c = stop > from ? low.p[stop - 1] : 0;
        if (c == '.' || c == '!' || c == '?' || c == ':' || c == ';' || c == 0x2026) SAY(M_REST, 3.8f, 1.f);
        else if (c == ',' || c == '-' || c == 0x2013 || c == 0x2014) SAY(M_REST, 2.2f, 1.f);
    }
    return out;
}
double talk_seconds(Mem *m, Text said) { Spelts s = spell(m, said); double o = -0.; for (size_t i = 0; i < s.n; i++) o += (double)s.p[i].long_; return o + 0.25; }

// ---- shapes over time
static size_t morph_of(const Figure *f, const char *name) { for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, name)) return i; return NO_BONE; }
Ats talk_shapes(Mem *m, const Figure *f, const char *name) {
    Ats o = {0};
    size_t i = morph_of(f, name);
    if (i != NO_BONE) { PUSH(m, o, i); return o; }
    for (int s = 0; s < 2; s++) if ((i = morph_of(f, rig_words(m, "%s%s", name, s ? "_r" : "_l"))) != NO_BONE) PUSH(m, o, i);
    return o.n || !talk_close(f) ? o : talk_also(m, f, name);
}
const char *talk_none(Mem *m, const Figure *f, const char *want) {
    const char *has = "";
    for (size_t i = 0; i < f->morphs.n; i++) has = rig_words(m, "%s%s%s", has, i ? ", " : "", f->morphs.p[i].name);
    return rig_words(m, "the face has no shape for %s%s%s%s: f.eyes() gives a human() all of them, and f.face(\"jaw_open\", pulls) makes one on another body", want, f->morphs.n ? " (it has " : "", has, f->morphs.n ? ")" : "");
}
/// Shapes of its own for every frame.
static void shaped(Mem *m, const Figure *f, Clip *c) {
    FloatsList o = {0};
    bool new_ = !c->morphs.n && f->morphs.n;
    SIZED(m, o, new_ ? c->frames.n : c->morphs.n);
    for (size_t i = 0; i < o.n; i++) {
        o.p[i] = (Floats){0};
        SIZED(m, o.p[i], new_ ? f->morphs.n : c->morphs.p[i].n);
        for (size_t k = 0; k < o.p[i].n; k++) o.p[i].p[k] = new_ ? 0.f : c->morphs.p[i].p[k];
    }
    c->morphs = o;
}

/// One blink at a time: shut in 0.07 s, open again in twice that.
void talk_blink(const Clip *c, Ats lids, double at, float much) {
    Clip own = *c;
    double whole = (double)clip_length(c);
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i) - at;
        if (c->looped) t = remd(t + whole / 2., whole) - whole / 2.;
        float v = (t < 0. ? quick((float)(t / 0.075) + 1.f) : t < 0.03 ? 1.f : quick(1.f - (float)((t - 0.03) / 0.15))) * much;
        if (v > 0.f) for (size_t l = 0; l < lids.n; l++) raise_to(&own, i, lids.p[l], v);
    }
}
size_t talk_bone(Mem *m, const Figure *f, const char *name) { for (size_t j = 0; j < f->joints.n; j++) if (!strcmp(moved_plain(m, f->joints.p[j].name), name)) return j; return NO_BONE; }
LIST(double, Doubles);
enum { BLINKS = 100000 };                                    // no clip has more: the Rust would go on for as long as it is told to
/// Blinks by themselves: some seventeen a minute, never evenly, now and then two; and with a quick turn of the head.
static void blinks(Mem *m, const Figure *f, Clip *c, double from, double to, double much, uint64_t seed) {
    Chance dice = chance_new(seed ^ 0xB11);
    size_t head = talk_bone(m, f, "head");
    Doubles done = {0};
    double t = from + (double)chance_within(&dice, 0.5f, 2.2f) / most(much, 0.05);
    while (t < to - 0.12 && done.n < BLINKS) {
        PUSH(m, done, t);
        if (chance_roll(&dice) < 0.12f) PUSH(m, done, t + 0.27);
        t += least(1.3 - 3.2 * (double)logf(1.f - leastf(chance_roll(&dice), 0.93f)), 7.5) / most(much, 0.05);
    }
    if (head != NO_BONE && c->frames.n > 3) {
        Floats speed = {0};
        SIZED(m, speed, c->frames.n - 1);
        Quat was = member_at(f, c->frames.p[0], head).r;
        for (size_t i = 0; i < speed.n; i++) { Quat is = member_at(f, c->frames.p[i + 1], head).r; speed.p[i] = quat_degrees(quat_mul(is, quat_inv(was))) * c->fps; was = is; }
        for (size_t i = 1; i + 1 < speed.n; i++) if (speed.p[i] > 110.f && speed.p[i] >= speed.p[i - 1] && speed.p[i] > speed.p[i + 1]) {
            t = at_frame(c, i);
            bool far = t >= from && t < to;
            for (size_t d = 0; far && d < done.n; d++) far = fabs(done.p[d] - t) > 0.7;
            if (far) PUSH(m, done, t);
        }
    }
    Ats lids = talk_shapes(m, f, "blink");
    for (size_t i = 0; i < done.n; i++) talk_blink(c, lids, done.p[i], 1.f);
}
/// A feeling's shapes come up in `fade`, live a little, and go.
static bool feel(Mem *m, const Figure *f, Clip *c, const char *name, float much, double from, double to, double fade, uint64_t seed) {
    size_t which = 0;
    while (which < 30 && strcmp(talk_FEELINGS[which], name)) which++;
    if (which == 30) return false;
    if (which >= 12 || talk_close(f)) return talk_mood(m, f, c, which, much, from, to, fade, seed);
    double whole = (double)clip_length(c);
    Chance dice = chance_new(seed ^ 0xFACE);
    bool any = false;
    for (int k = 0; k < 5 && PARTS[which][k].shape; k++) {
        Part part = PARTS[which][k];
        // The brows first, then the mouth; no two on one frame.
        double late = (starts_with(part.shape, "brow") || !strcmp(part.shape, "squint") ? 0. : 0.05) + 0.02 * (double)k;
        float p = chance_roll(&dice) * TAUf, q = chance_within(&dice, 0.35f, 0.6f);
        Ats all = talk_shapes(m, f, part.shape);
        for (size_t s = 0; s < all.n; s++) {
            any = true;
            for (size_t i = 0; i < c->frames.n; i++) {
                double t = at_frame(c, i);
                float on = from <= 0. ? 1.f : quick((float)((t - from - late) / fade)), off = to >= whole ? 1.f : quick((float)((to + fade - t) / (fade * 1.5)));
                float lives = c->looped ? 1.f : 1.f - 0.08f * (0.5f + 0.5f * sinf((float)t * q * TAUf + p));
                raise_to(c, i, all.p[s], part.by * much * on * off * lives);
            }
        }
    }
    return any;
}

/// The mouth through a list of sounds: each led into before it is heard, and none quite reached where they are quick.
static bool speak(Mem *m, const Figure *f, Clip *c, Saids said, float much, const char **why) {
    if (talk_close(f)) { talk_speak(m, f, c, said, much); return true; }
    static const char *const SHAPE[4] = {"jaw_open", "pucker", "smile", "sneer"};
    Ats of[4];
    for (int k = 0; k < 4; k++) of[k] = talk_shapes(m, f, SHAPE[k]);
    if (!of[0].n) { *why = talk_none(m, f, "a mouth that speaks (jaw_open)"); return false; }
    if (!said.n) return true;
    const Said *a = &said.p[0], *z = &said.p[said.n - 1];
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i);
        if (t < a->from - 0.15 || t > z->to + 0.2) continue;
        // Lips are there some 50 ms before the sound.
        t = t + 0.05;
        float v[4] = {0}, w = 0.f, shut = 0.f;
        for (size_t s = 0; s < said.n; s++) {
            const Said *o = &said.p[s];
            double mid = (o->from + o->to) / 2., half = (o->to - o->from) / 2. + 0.045;
            float x = (float)((t - mid) / half);
            if (fabsf(x) >= 1.6f) continue;
            float g = expf(-x * x * 1.7f);
            // Lips that must meet do, whatever is round them.
            if (o->m == M_MBP) shut = mostf(shut, quick(1.35f - fabsf(x)));
            for (int k = 0; k < 4; k++) v[k] += g * MOUTH[o->m].to[k] * (k ? leastf(o->hard, 1.1f) : o->hard);
            w += g;
        }
        float edge = quick((float)((t - a->from + 0.1) / 0.1)) * quick((float)((z->to + 0.15 - t) / 0.15));
        for (int k = 0; k < 4; k++) {
            float x = v[k] / mostf(w, 0.6f) * edge * (k ? 1.f - 0.3f * shut : 1.f - 0.96f * shut);
            for (size_t s = 0; s < of[k].n; s++) raise_to(c, i, of[k].p[s], x * much);
        }
    }
    return true;
}

// ---- eyes
static Ats eyes_of(Mem *m, const Figure *f) { Ats o = {0}; for (int s = 0; s < 2; s++) { size_t j = talk_bone(m, f, s ? "eye_r" : "eye_l"); if (j != NO_BONE) PUSH(m, o, j); } return o; }
static float soft_to(float x, float most_) { return most_ * tanhf(x / most_); }
/// The very angle up to `whole`, and past it no more than `more` of it.
static float eased_to(float x, float whole, float more) { float a = fabsf(x); return a <= whole ? x : copysignf(whole + soft_to(a - whole, more), x); }
/// Eyes that go where the head will be a moment later, and stay on what they look at while it catches up; or on a place (`at`, NULL for none).
bool talk_aim(NearAsk near, Mem *m, const Figure *f, Clip *c, const RSpot *at, double from, double to, double fade, float much, uint64_t seed, const char **why) {
    Ats all = eyes_of(m, f);
    size_t head = all.n ? f->joints.p[all.p[0]].parent : NO_BONE, n = c->frames.n;
    if (head == NO_BONE) { *why = "the body has no eye bones: f.eyes() gives a human() two, and mat= names what they are made of on another"; return false; }
    if (!n) return true;
    Pose rest = rig_stands(m, f);
    double whole = (double)clip_length(c);
    // Of eyes seen close every jump is seen: on a point they keep still, all but a tremble.
    const bool close = talk_close(f);
    const float jump = !close ? 1.f : at ? 0.10f : 0.55f;
    const char *on_ = at && at->is == SPOT_ON ? member_text(m, at->on) : NULL;
    Poses g = {0};
    SIZED(m, g, n);
    for (size_t i = 0; i < n; i++) g.p[i] = rig_where(m, f, c->frames.p[i]);
    Chance dice = chance_new(seed ^ 0xE7E5);
    // Small jumps about what is looked at, a few a second.
    V2s darts = {0};
    SIZED(m, darts, n);
    for (size_t k = 0; k < n;) {
        size_t hold = place((double)(chance_within(&dice, 0.35f, 1.6f) * c->fps)) + 1;
        float x = chance_within(&dice, -1.6f, 1.6f), y = chance_within(&dice, -1.f, 1.f);
        for (size_t e = k + hold; k < e && k < n; k++) darts.p[k] = (V2){{x * jump, y * jump}};
    }
    if (c->looped) darts.p[n - 1] = darts.p[0];
    #define AHEAD(g) quat_turn(quat_mul(AT(g, head).r, quat_inv(AT(rest, head).r)), v3(0.f, -1.f, 0.f))
    for (size_t i = 0; i < n; i++) {
        double t = at_frame(c, i);
        float on = (from <= 0. ? 1.f : quick((float)((t - from) / fade) + 0.5f)) * (to >= whole ? 1.f : quick((float)((to - t) / fade) + 0.5f)) * much;
        // Thrown about, the eyes stay in the middle.
        for (size_t w = 0; w < c->tossed.n; w++) on = on * quick(mostf(c->tossed.p[w].c[0] - (float)t, (float)t - c->tossed.p[w].c[1]) / 0.2f);
        if (on <= 0.f) continue;
        Pose now = g.p[i];
        Quat back = quat_inv(quat_mul(AT(now, head).r, quat_inv(rest.p[head].r)));
        for (size_t e = 0; e < all.n; e++) {
            size_t j = all.p[e];
            V3 want;
            if (on_) { if (!member_place(m, f, now, rest, on_, near, &want, why)) return false; want = sub(want, AT(now, j).t); }
            else if (at) want = sub(v3((float)at->at.c[0], (float)at->at.c[1], (float)at->at.c[2]), AT(now, j).t);
            else {
                // Where the head will face in a sixth of a second. A loop shorter than that goes round once more.
                size_t k = i + place((double)roundf(0.17f * c->fps));
                want = AHEAD(g.p[k < n ? k : c->looped ? (k - (n - 1)) % n : n - 1]);
            }
            V3 d = quat_turn(back, want);
            if (len(d) < 1e-5f) continue;
            float yaw = to_degrees(atan2f(d.c[0], -d.c[1])), up = to_degrees(atan2f(d.c[2], hypotf(d.c[0], d.c[1])));
            // As far as an eye goes with ease; what is behind the head is not looked at.
            if (fabsf(yaw) > 100.f) yaw = up = 0.f; else { yaw = (close ? eased_to(yaw, 22.f, 14.f) : soft_to(yaw, 34.f)) + darts.p[i].c[0]; up = (close ? eased_to(up, 16.f, 10.f) : soft_to(up, 24.f)) + darts.p[i].c[1]; }
            Quat q = close ? talk_look(c, f, i, starts_with(moved_plain(m, f->joints.p[j].name), "eye_l"), yaw * on, up * on) : quat_mul(quat_axis(ZWAY, to_radians(yaw * on)), quat_axis(XWAY, to_radians(-up * on))), r = AT(rest, j).r;
            AT(c->frames.p[i], j).r = quat_norm(quat_mul(f->joints.p[j].rest.r, quat_mul(quat_inv(r), quat_mul(q, r))));
        }
    }
    return true;
}

/// The head and the brows go along with what is said harder.
static void nods(Mem *m, const Figure *f, Clip *c, Saids said) {
    size_t head = talk_bone(m, f, "head");
    if (head == NO_BONE) return;
    Pose rest = rig_stands(m, f);
    Ats brows = talk_shapes(m, f, "brow_up");
    Saids beats = {0};
    for (size_t i = 0; i < said.n; i++) { Said s = said.p[i]; if (s.hard > 1.f && (!beats.n || s.from - beats.p[beats.n - 1].from > 0.45)) { s.hard -= 0.85f; PUSH(m, beats, s); } }
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = at_frame(c, i);
        float v = -0.f;
        for (size_t b = 0; b < beats.n; b++) { float x = (float)((t - beats.p[b].from) / 0.16); v += beats.p[b].hard * expf(-x * x); }
        if (v < 1e-3f) continue;
        member_give(rest, c->frames.p[i], head, quat_axis(XWAY, to_radians(6.f * leastf(v, 1.f))));
        if (i < c->morphs.n) for (size_t b = 0; b < brows.n; b++) { float *x = &AT(c->morphs.p[i], brows.p[b]); *x = mostf(*x, leastf(v * 0.5f, 0.5f)); }
    }
}

Saids talk_said(Mem *m, Text text, double from, const double *to) {
    Saids said = {0};
    Spelts all = spell(m, text);
    float long_ = -0.f;
    for (size_t i = 0; i < all.n; i++) long_ += all.p[i].long_;
    float k = to ? mostf((float)(*to - from) / mostf(long_, 0.01f), 0.05f) : 1.f;
    double t = from + 0.05;
    for (size_t i = 0; i < all.n; i++) { double d = (double)(all.p[i].long_ * k); PUSH(m, said, (Said){t, t + d, all.p[i].m, all.p[i].hard}); t += d; }
    return said;
}
bool talk_act(void *of, Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const char **why) {
    NearAsk near = of ? *(const NearAsk *)of : (NearAsk){0};
    double whole = (double)clip_length(c), from = a->start, to = a->end.is ? a->end.v : DBL_MAX;
    if (from > whole) { *why = rig_words(m, "it starts at %s s and the clip is %.2f s long", member_num(m, from), whole); return false; }
    shaped(m, f, c);
    switch (a->how) {
        case FACE_HOW_EXPRESS: {
            const char *name = member_text(m, a->text);
            if (!feel(m, f, c, name, (float)a->much, from, to, most(a->fade, 0.02), a->seed)) { *why = talk_none(m, f, name); return false; }
            return true;
        }
        case FACE_HOW_BLINK:
            if (!talk_shapes(m, f, "blink").n) { *why = talk_none(m, f, "a blink"); return false; }
            blinks(m, f, c, from, least(to, whole), a->much, a->seed);
            return true;
        case FACE_HOW_EYES: return talk_aim(near, m, f, c, a->at, from, to, most(a->fade, 0.02), (float)a->much, a->seed, why);
        case FACE_HOW_HEAR: return talk_hears(near, m, f, c, a, why);
        case FACE_HOW_SAY: break;
        default: give_up("an act of a face");
    }
    Saids said = {0};
    if (!a->sounds.n) said = talk_said(m, a->text, from, a->end.is ? &a->end.v : NULL);
    else for (size_t i = 0; i < a->sounds.n; i++) {
        Text s = a->sounds.p[i].b;
        double t = a->sounds.p[i].a;
        int w = sound_of(m, s);
        if (w == NO_MOUTH) {
            const char *all = "";
            for (int k = 0; k < MOUTHS; k++) all = rig_words(m, "%s%s%s", all, k ? ", " : "", MOUTH[k].name);
            *why = rig_words(m, "say() has no mouth for the sound %s: use the ARPAbet (\"AA\", \"M\", \"SH\") or %s", rig_quoted(m, member_text(m, s)), all);
            return false;
        }
        double end = i + 1 < a->sounds.n ? least(a->sounds.p[i + 1].a, t + 0.4) : t + (double)MOUTH[w].long_;
        PUSH(m, said, (Said){from + t, from + end, w, 1.f});
    }
    double end = said.n ? said.p[said.n - 1].to : from;
    if (end > whole + 0.3 && !c->looped) ADDED(m, c->notes, rig_words(m, "say() goes on until %.1f s and the clip ends at %.1f s: end= says it quicker, or give the clip %.1f s", end, whole, end + 0.3));
    if (!speak(m, f, c, said, (float)a->much, why)) return false;
    nods(m, f, c, said);
    JsonPairs o = {0};
    member_tell(m, &o, "from", member_real(m, limb_near(from, 100.)));
    member_tell(m, &o, "to", member_real(m, limb_near(end, 100.)));
    member_did(m, c, "say", limb_object(o));
    return true;
}

bool talk_took(Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const Take *take, const char **why) {
    double whole = (double)clip_length(c);
    if (a->start > whole) { *why = rig_words(m, "it starts at %s s and the clip is %.2f s long", member_num(m, a->start), whole); return false; }
    shaped(m, f, c);
    return take_play(m, f, c, a, take, why);
}

void talk_lives(void *of, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, Jsons did, double begin) {
    double whole = (double)clip_length(c);
    bool falls = false;
    for (size_t i = 0; i < n; i++) falls |= plays[i].what == PLAY_WHAT_FALL;
    if (f->morphs.n) {
        shaped(m, f, c);
        Ats lids = talk_shapes(m, f, "blink");
        for (size_t i = 0; i < n && i < did.n; i++) {
            const RPlay *p = &plays[i];
            double a, z, hit = DBL_MAX, from, to, fade;
            if (!json_f64(json_get(&did.p[i], "from"), &a)) a = 0.;
            if (!json_f64(json_get(&did.p[i], "to"), &z)) z = whole;
            a = begin + a; z = begin + z;
            for (size_t e = 0; e < c->events.n; e++) { double t = (double)c->events.p[e].t; if (t >= a && t < z) hit = least(hit, t); }
            const char *name;
            float much;
            #define KIND(word) (p->kind.n == sizeof(word) - 1 && !memcmp(p->kind.p, word, sizeof(word) - 1))
            #define FEELS(n_, m_, f_, t_, d_) do { name = n_; much = m_; from = f_; to = t_; fade = d_; } while (0)
            if (p->what == PLAY_WHAT_HIT) FEELS("pain", 0.7f * (float)p->power, most(a, 0.02), a + 0.35 + 0.25 * p->power, 0.07);
            else if (p->what == PLAY_WHAT_STRIKE && hit < z) FEELS("effort", 0.5f + 0.35f * (float)p->power, most(most(hit - 0.22, a), 0.02), hit + 0.18, 0.12);
            else if (p->what == PLAY_WHAT_BLOCK) FEELS("effort", 0.6f, a + 0.05, z - 0.2, 0.12);
            else if (p->what == PLAY_WHAT_FALL) FEELS("pain", 0.8f, a + 0.03, a + 0.9, 0.1);
            else if (p->what != PLAY_WHAT_GESTURE) continue;
            else if (KIND("laugh") || KIND("cheer")) FEELS("joy", 1.f, a + 0.05, z - 0.25, 0.2);
            else if (KIND("wave") || KIND("clap")) FEELS("smile", 0.9f, a + 0.05, z - 0.2, 0.25);
            else if (KIND("taunt")) FEELS("smirk", 0.9f, a + 0.1, z - 0.2, 0.2);
            else if (KIND("push") || KIND("pull") || KIND("throw")) FEELS("effort", 0.8f, a + 0.15, z - 0.3, 0.2);
            else if (KIND("think")) FEELS("doubt", 0.9f, a + 0.2, z - 0.3, 0.25);
            else continue;
            if (to > from) feel(m, f, c, name, leastf(much, 1.f), from, to, fade, p->seed);
            // The eyes close, and stay so.
            if (p->what == PLAY_WHAT_FALL) for (size_t k = 0; k < c->frames.n; k++) { float v = quick((float)((at_frame(c, k) - a - 0.75) / 0.5)) * 0.92f; if (v > 0.f) for (size_t l = 0; l < lids.n; l++) raise_to(c, k, lids.p[l], v); }
        }
        if (lids.n && n && !falls && whole - begin > 0.9) blinks(m, f, c, begin, whole, 1., plays[0].seed);
    }
    const char *why;
    if (n && !falls && eyes_of(m, f).n) talk_aim(of ? *(const NearAsk *)of : (NearAsk){0}, m, f, c, NULL, begin, DBL_MAX, 0.1, 1.f, plays[0].seed, &why);
}

// ---- eyes made
/// The middle of the ball that points lie on, by least squares.
static bool ball(const Figure *f, Ids own, V3 *out) {
    size_t n = own.n;
    if (n < 6) return false;
    #define P(i) AT(f->mesh.at, own.p[i])
    V3 mid = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) mid = add(mid, P(i));
    mid = mul(mid, 1.f / (float)n);
    double a[4][4] = {{0}}, b[4] = {0};
    for (size_t i = 0; i < n; i++) {
        V3 s = sub(P(i), mid);
        double q[3];
        for (int k = 0; k < 3; k++) q[k] = (double)s.c[k] * 100.;
        double row[4] = {2. * q[0], 2. * q[1], 2. * q[2], 1.}, r = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
        for (int y = 0; y < 4; y++) { b[y] += row[y] * r; for (int x = 0; x < 4; x++) a[y][x] += row[y] * row[x]; }
    }
    *out = mid;
    for (int i = 0; i < 4; i++) {
        int k = i;
        for (int y = i + 1; y < 4; y++) if (rank64(fabs(a[y][i])) >= rank64(fabs(a[k][i]))) k = y;
        if (fabs(a[k][i]) < 1e-9) return true;
        for (int x = 0; x < 4; x++) { double t = a[i][x]; a[i][x] = a[k][x]; a[k][x] = t; }
        double t = b[i]; b[i] = b[k]; b[k] = t;
        for (int r = 0; r < 4; r++) if (r != i) { double by = a[r][i] / a[i][i]; for (int x = 0; x < 4; x++) a[r][x] -= by * a[i][x]; b[r] -= by * b[i]; }
    }
    V3 c;
    for (int i = 0; i < 3; i++) c.c[i] = (float)(b[i] / a[i][i] / 100.);
    float far = 0.f;
    for (size_t i = 0; i < n; i++) far = mostf(far, len(sub(P(i), mid)));
    // What is nearly flat has a middle far off: then its own will do.
    if (len(c) < 1.5f * far) *out = add(mid, c);
    return true;
}
bool talk_eyes(Mem *m, Figure *f, const char *mat, const char **why) {
    if (eyes_of(m, f).n) return true;
    size_t head = talk_bone(m, f, "head"), slot = 0;
    if (head == NO_BONE) { *why = "eyes() needs a head bone"; return false; }
    while (slot < f->mats.n && strcmp(f->mats.p[slot], mat)) slot++;
    if (slot == f->mats.n) {
        const char *all = "";
        for (size_t i = 0; i < f->mats.n; i++) all = rig_words(m, "%s%s%s", all, i ? ", " : "", f->mats.p[i]);
        *why = rig_words(m, "eyes(): nothing is made of %s; say what they are of with mat=: %s", mat, all);
        return false;
    }
    Trs top = member_at(f, rig_rest(m, f), head);
    const Ids *mats = member_layer(&f->mesh, "mat");
    Flags is = {0};
    SIZED(m, is, f->mesh.at.n);
    FILL(is, 0);
    for (size_t t = 0; mats && t < mats->n; t++) if (mats->p[t] == slot) for (uint32_t c = AT(f->mesh.from, t); c < AT(f->mesh.from, t + 1); c++) AT(is, AT(f->mesh.corners, c)) = 1;
    Hangs skin = {0};
    Joints joints = {0};
    SIZED(m, skin, f->skin.n);
    copy(skin.p, f->skin.p, f->skin.n * sizeof *skin.p);
    for (size_t j = 0; j < f->joints.n; j++) PUSH(m, joints, f->joints.p[j]);
    for (int s = 0; s < 2; s++) {
        Ids own = {0};
        Trs at = TRS_HERE;
        for (uint32_t v = 0; v < is.n; v++) if (is.p[v] && (f->mesh.at.p[v].c[0] > top.t.c[0]) == !s) PUSH(m, own, v);
        if (!ball(f, own, &at.t)) { *why = "eyes(): there is no ball on each side of the head"; return false; }
        for (size_t i = 0; i < own.n; i++) AT(skin, own.p[i]) = rig_whole(joints.n);
        PUSH(m, joints, (Joint){.name = s ? "eye_r" : "eye_l", .parent = head, .rest = trs_from(&at, &top)});
    }
    f->skin = skin;
    f->joints = joints;
    return true;
}
