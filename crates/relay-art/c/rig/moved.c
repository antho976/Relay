// src/rig/moved.rs in C: a clip of one body put on another. Bones are paired by what they are, whoever named them, each turned as the other's
// turned from its own rest, the ways the two stand at rest allowed for.
#include <float.h>
#include <stdlib.h>
#include "rig/motion.h"

static bool one_of(const char *w, const char *const *of) { for (; *of; of++) if (!strcmp(w, *of)) return true; return false; }
#define IS(...) one_of(word, (const char *const[]){__VA_ARGS__, NULL})
static bool is_lower(char c) { return c >= 'a' && c <= 'z'; }
static bool is_digit(char c) { return c >= '0' && c <= '9'; }

const char *moved_plain(Mem *m, const char *name) {
    const char *n = name, *side = "";
    for (const char *p = name; *p; p++) if (*p == ':' || *p == '|') n = p + 1;
    if (!strncmp(n, "mixamorig", 9)) n += 9;
    // Rigify has one run from the hips to the head, VRM a word for each side and one for the middle.
    if (!strncmp(n, "DEF-spine", 9)) {
        static const char *const RUN[7] = {"pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "neck_02", "head"};
        if (!n[9]) return RUN[0];
        if (n[9] == '.' && n[10] == '0' && n[11] == '0' && n[12] > '0' && n[12] < '7' && !n[13]) return RUN[n[12] - '0'];
    }
    if (!strncmp(n, "J_Bip_", 6)) n += !strncmp(n + 6, "C_", 2) ? 8 : 6;
    size_t long_ = strlen(n), cap = 0, k = 0, o = 0, from = 0;
    char *low = mem_grow(m, NULL, &cap, 2 * long_ + 2, 1);
    for (size_t i = 0; i < long_; i++) {
        // LeftArm, left_arm and Left.Arm are the same words.
        char c = n[i];
        bool up = c >= 'A' && c <= 'Z';
        if (up && i && is_lower(n[i - 1])) low[k++] = '_';
        low[k++] = up ? (char)(c + 32) : is_lower(c) || is_digit(c) ? c : '_';
    }
    low[k++] = '_';
    // The words one after another, without what tells the side or only that it is a bone; its digits apart.
    uint64_t number = 0;
    bool has = false, much = false;
    char *word = low;
    for (size_t i = 0; i < k; i++) {
        if (low[i] != '_') continue;
        low[i] = 0;
        const char *w = low + from;
        size_t end = i;
        if (!strcmp(w, "l") || !strcmp(w, "left")) side = "_l";
        else if (!strcmp(w, "r") || !strcmp(w, "right")) side = "_r";
        else if (strcmp(w, "def") && strcmp(w, "bip01") && strcmp(w, "bip001")) for (size_t j = from; j < end; j++) {
            if (is_digit(low[j])) { number = number * 10 + (uint64_t)(low[j] - '0'); has = true; if (number > UINT32_MAX) { much = true; number = UINT32_MAX; } }
            else low[o++] = low[j];
        }
        from = i + 1;
    }
    word[o] = 0;
    if (much) has = false;
    unsigned nr = has ? (unsigned)number : 1;
    if (IS("hips", "hip", "pelvis", "cog")) return "pelvis";
    if (IS("spine", "torso", "abdomen", "body")) return rig_words(m, "spine_%02u%s", nr ? nr : 1, side);
    if (IS("chest", "upperchest", "ribcage")) return rig_words(m, "spine_%02u%s", !strcmp(word, "chest") ? 2u : 3u, side);
    if (IS("neck")) return rig_words(m, "neck_%02u%s", nr ? nr : 1, side);
    if (IS("head")) return "head";
    const char *is = IS("shoulder", "clavicle", "collar", "collarbone") ? "clavicle"
        : IS("arm", "upperarm", "uparm", "armupper") ? "upperarm"
        : IS("forearm", "lowerarm", "lowarm", "armlower", "elbow") ? "lowerarm"
        : IS("hand", "wrist") ? "hand"
        : IS("upleg", "thigh", "upperleg", "legupper") ? "thigh"
        : IS("leg", "shin", "calf", "lowerleg", "leglower", "knee") ? "calf"
        : IS("foot", "ankle") ? "foot"
        : IS("toebase", "toe", "toes", "ball") ? "ball" : NULL;
    if (is) return rig_words(m, "%s%s", is, side);
    static const char *const digit[5] = {"thumb", "index", "middle", "ring", "pinky"};
    if (!strcmp(word, "little")) return rig_words(m, "pinky_%02u%s", nr, side);
    for (int i = 0; i < 5; i++) if (!strcmp(word, digit[i]) || (!strncmp(word, "hand", 4) && !strcmp(word + 4, digit[i])) || (*word == 'f' && !strcmp(word + 1, digit[i]))) return rig_words(m, "%s_%02u%s", digit[i], nr, side);
    return has ? rig_words(m, "%s_%02u%s", word, nr, side) : rig_words(m, "%s%s", word, side);
}
Words moved_plains(Mem *m, const Figure *f) {
    Words o = {0};
    SIZED(m, o, f->joints.n);
    for (size_t j = 0; j < o.n; j++) o.p[j] = moved_plain(m, f->joints.p[j].name);
    return o;
}
size_t moved_find(Words plains, const char *name) {
    for (size_t j = 0; j < plains.n; j++) if (!strcmp(plains.p[j], name)) return j;
    return NO_BONE;
}
/// The bones of a run such as `spine_01`, `spine_02`.
static Ats run_of(Mem *m, Words names, const char *run) {
    Ats o = {0};
    size_t n = strlen(run);
    for (size_t j = 0; j < names.n; j++) if (!strncmp(names.p[j], run, n) && strlen(names.p[j]) == n + 2) PUSH(m, o, j);
    return o;
}
static const char *const RUNS[2] = {"spine_", "neck_"};

Ats moved_matched(Mem *m, const Figure *from, const Figure *to, Pair2s map) {
    Words theirs = moved_plains(m, to), ours = moved_plains(m, from);
    // Sides are paired by where they are when one of the two names them the wrong way round.
    bool across = moved_swapped(m, from) != moved_swapped(m, to);
    for (size_t j = 0; across && j < ours.n; j++) {
        size_t n = strlen(ours.p[j]);
        if (n < 2 || ours.p[j][n - 2] != '_' || (ours.p[j][n - 1] != 'l' && ours.p[j][n - 1] != 'r')) continue;
        ours.p[j] = rig_words(m, "%.*s_%c", (int)(n - 2), ours.p[j], ours.p[j][n - 1] == 'l' ? 'r' : 'l');
    }
    Ats out = {0};
    SIZED(m, out, from->joints.n);
    for (size_t j = 0; j < out.n; j++) {
        size_t k = 0, at = NO_BONE;
        while (k < map.n && strcmp(map.p[k].theirs, from->joints.p[j].name)) k++;
        if (k < map.n) { out.p[j] = rig_joint(to, map.p[k].ours); continue; }
        if (!across) at = rig_joint(to, from->joints.p[j].name);
        out.p[j] = at == NO_BONE ? moved_find(theirs, ours.p[j]) : at;
    }
    for (int r = 0; r < 2 && !map.n; r++) {
        Ats a = run_of(m, ours, RUNS[r]), b = run_of(m, theirs, RUNS[r]);
        // As many here as there may be others of the run: 01 02 03 are 01 03 05.
        bool same = a.n == b.n;
        for (size_t i = 0; i < a.n && same; i++) same = AT(out, a.p[i]) != NO_BONE;
        if (!same && a.n && b.n) for (size_t i = 0; i < a.n; i++) AT(out, a.p[i]) = AT(b, ((i + 1) * b.n + a.n - 1) / a.n - 1);
    }
    return out;
}

/// How long a body's legs are, or how tall its bones stand when it has none: what steps scale by.
static float reach(Words names, Pose g) {
    size_t a = moved_find(names, "thigh_l"), b = moved_find(names, "calf_l"), c = moved_find(names, "foot_l");
    if (a != NO_BONE && b != NO_BONE && c != NO_BONE) return len(sub(AT(g, a).t, AT(g, b).t)) + len(sub(AT(g, b).t, AT(g, c).t));
    float hi = -FLT_MAX, lo = FLT_MAX;
    for (size_t i = 0; i < g.n; i++) { hi = mostf(hi, g.p[i].t.c[2]); lo = leastf(lo, g.p[i].t.c[2]); }
    return mostf(hi - lo, 0.01f);
}
static bool long_of(Pose g, const size_t b[3], float *out) {
    if (b[0] == NO_BONE || b[1] == NO_BONE || b[2] == NO_BONE) return false;
    *out = len(sub(AT(g, b[0]).t, AT(g, b[1]).t)) + len(sub(AT(g, b[1]).t, AT(g, b[2]).t));
    return true;
}
static size_t of_pair(Ats pairs, size_t j) { for (size_t i = 0; j != NO_BONE && i < pairs.n; i++) if (pairs.p[i] == j) return i; return NO_BONE; }
static float low_at(Pose g, Pose rs, size_t hips, float more) {
    float z = FLT_MAX;
    for (size_t i = 0; i < g.n; i++) z = leastf(z, g.p[i].t.c[2]);
    return z + (more - 1.f) * (AT(g, hips).t.c[2] - AT(rs, hips).t.c[2]);
}
static int by_rank(const void *a, const void *b) { float x, y; memcpy(&x, a, 4); memcpy(&y, b, 4); int32_t p = rank(x), q = rank(y); return (p > q) - (p < q); }
static float off_floor(Floats d) { qsort(d.p, d.n, sizeof *d.p, by_rank); return AT(d, d.n * 4 / 5); }

/// How much larger `to` is for the way it goes: its legs against theirs. Theirs are the bones that move ours, whatever a file calls them.
static float size_of(Mem *m, const Figure *from, const Clip *clip, const Figure *to, Pose rs, Pose rt, Ats pairs) {
    static const char *const leg[3] = {"thigh_l", "calf_l", "foot_l"};
    Words mine = moved_plains(m, to);
    float named = reach(mine, rt) / reach(moved_plains(m, from), rs), a, b;
    size_t ours[3], theirs[3];
    for (int k = 0; k < 3; k++) { ours[k] = moved_find(mine, leg[k]); theirs[k] = of_pair(pairs, ours[k]); }
    if (!long_of(rt, ours, &a) || !long_of(rs, theirs, &b) || !(b > 1e-4f)) return named;
    float legs = a / b;
    size_t hips = of_pair(pairs, moved_find(mine, "pelvis"));
    if (hips == NO_BONE || !(fabsf(legs / named - 1.f) > 0.03f)) return named;
    // A file may be made to come out right with the other: then its own body leaves the floor as it kneels, and does not once its way is taken
    // as much less as the two differ.
    float floor_ = low_at(rs, rs, hips, 1.f), less = named / legs;
    size_t step = (clip->frames.n + 199) / 200;
    if (!step) give_up("a clip of no frames");
    Floats with = {0}, as = {0};
    Pose g = {0};
    for (size_t i = 0; i < clip->frames.n; i += step) {
        rig_globals(m, &from->joints, clip->frames.p[i], &g);
        PUSH(m, with, fabsf(low_at(g, rs, hips, less) - floor_));
        PUSH(m, as, fabsf(low_at(g, rs, hips, 1.f) - floor_));
    }
    return off_floor(with) < off_floor(as) * 0.7f ? named : legs;
}

bool moved_ahead(Mem *m, const Figure *f, V2 *out) {
    Pose g = rig_stands(m, f);
    Ats feet = motion_feet(m, f);
    float x = 0.f, y = 0.f, all = 0.f;
    // Six feet and more point all round, and say nothing of where it looks.
    if (feet.n > 4) return false;
    for (size_t i = 0; i < feet.n; i++) {
        size_t foot = feet.p[i], toe = NO_BONE;
        for (size_t k = 0; k < f->joints.n && toe == NO_BONE; k++) if (f->joints.p[k].parent == foot && !strncmp(moved_plain(m, f->joints.p[k].name), "ball", 4)) toe = k;
        V3 to;
        if (toe != NO_BONE) to = AT(g, toe).t;
        else {
            // The middle of its reach: points crowd where a mesh is fine, not where a foot is long.
            float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
            bool any = false;
            for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
                if (!(f->skin.p[v].c[0].by > 0.5f) || f->skin.p[v].c[0].bone != foot) continue;
                any = true;
                for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], f->mesh.at.p[v].c[k]); hi[k] = mostf(hi[k], f->mesh.at.p[v].c[k]); }
            }
            if (!any) continue;
            to = v3((lo[0] + hi[0]) / 2.f, (lo[1] + hi[1]) / 2.f, 0.f);
        }
        x = x + to.c[0] - AT(g, foot).t.c[0];
        y = y + to.c[1] - AT(g, foot).t.c[1];
        all = all + hypotf(to.c[0] - AT(g, foot).t.c[0], to.c[1] - AT(g, foot).t.c[1]);
    }
    float l = hypotf(x, y);
    if (!(l > 0.01f)) return false;
    // So do four, where two look ahead and two behind.
    if (feet.n > 2 && l < 0.35f * all) return false;
    *out = (V2){{x / l, y / l}};
    return true;
}
/// Which way its bones named left are, on the ground.
static bool left_of(Mem *m, const Figure *f, V2 *out) {
    static const char *const pairs[4][2] = {{"thigh_l", "thigh_r"}, {"upperarm_l", "upperarm_r"}, {"foot_l", "foot_r"}, {"forelegupper_l", "forelegupper_r"}};
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    for (int i = 0; i < 4; i++) {
        size_t a = moved_find(names, pairs[i][0]), b = moved_find(names, pairs[i][1]);
        if (a == NO_BONE || b == NO_BONE) continue;
        V3 d = sub(AT(g, a).t, AT(g, b).t);
        float l = hypotf(d.c[0], d.c[1]);
        if (l > 1e-3f) { *out = (V2){{d.c[0] / l, d.c[1] / l}}; return true; }
    }
    return false;
}
bool moved_swapped(Mem *m, const Figure *f) {
    V2 a, l;
    return moved_ahead(m, f, &a) && left_of(m, f, &l) && -a.c[1] * l.c[0] + a.c[0] * l.c[1] < -0.5f;
}
static bool way_of(Mem *m, const Figure *f, V2 *out) {
    V2 l;
    if (moved_ahead(m, f, out)) return true;
    if (!left_of(m, f, &l)) return false;
    *out = (V2){{l.c[1], -l.c[0]}};
    return true;
}
float moved_facing(Mem *m, const Figure *from, const Figure *to) {
    V2 a, b;
    if (!way_of(m, from, &a) || !way_of(m, to, &b)) return 0.f;
    float d = to_degrees(atan2f(a.c[0] * b.c[1] - a.c[1] * b.c[0], a.c[0] * b.c[0] + a.c[1] * b.c[1])), q = roundf(d / 90.f) * 90.f;
    return fabsf(d - q) < 20.f ? q : d;
}

static bool among(Ats of, size_t j) { for (size_t i = 0; i < of.n; i++) if (of.p[i] == j) return true; return false; }

/// How each of our bones is first turned to stand as theirs does at rest: an arm held out in one body and down in the other. Only limbs are: a
/// back, a neck and a shoulder keep this body's own way of standing, and a foot stays flat, turned out as theirs is.
static Quats stood(Mem *m, const Figure *from, const Figure *to, Pose rs, Pose rt, Ats by) {
    Words names = moved_plains(m, to);
    Ats feet = motion_feet(m, to);
    Quats out = {0};
    SIZED(m, out, to->joints.n);
    FILL(out, STILL);
    for (size_t j = 0; j < out.n; j++) {
        const char *n = names.p[j];
        size_t up = to->joints.p[j].parent, best = NO_BONE, i = AT(by, j);
        if (!rig_twin(m, to->joints.p[j].name) || !strncmp(n, "clavicle", 8) || !strncmp(n, "scapula", 7) || !strncmp(n, "ball", 4) || (up != NO_BONE && among(feet, up))) continue;
        // The way it points: to the longest bone on it that both bodies have.
        float long_ = 0.f;
        for (size_t k = 0; i != NO_BONE && k < out.n; k++) {
            if (to->joints.p[k].parent != j || AT(by, k) == NO_BONE || AT(from->joints, by.p[k]).parent != i) continue;
            float l = len(sub(AT(rt, k).t, AT(rt, j).t));
            if (best == NO_BONE || rank(l) >= rank(long_)) { best = k; long_ = l; }
        }
        bool foot = among(feet, j);
        if (best != NO_BONE) {
            V3 a = sub(AT(rs, by.p[best]).t, AT(rs, i).t), b = sub(rt.p[best].t, rt.p[j].t);
            if (foot) a.c[2] = b.c[2] = 0.f;
            if (len(a) > 1e-4f && len(b) > 1e-4f) { out.p[j] = quat_between(b, a); continue; }
        }
        // A hand with no fingers stands as its forearm does; a foot with no toes as it did.
        out.p[j] = foot || up == NO_BONE ? STILL : AT(out, up);
    }
    return out;
}

double rig_worn(float pitch, double t) {
    if (pitch == 0.f) return t;
    double p = (double)pitch, up = most(1. - p / 60., 0.25);
    // With its toes up, as one who lies has them, it is as it hangs.
    if (t < 0.) return t + least(-t, 24.) * (1. - most(1. - p / 45., 0.2)) * (1. - within((-t - 40.) / 50., 0., 1.));
    return t <= 70. ? t * up : 70. * up + (t - 70.) / 80. * (150. - 0.75 * p - 70. * up);
}
double rig_shod(double t, float from, float to) {
    if (from == to || fabs(t) > 150.) return t;
    double a = -150., b = 150.;
    if (from == 0.f) a = t;
    else for (int i = 0; i < 40; i++) { double h = (a + b) / 2.; if (rig_worn(from, h) < t) a = h; else b = h; }
    return rig_worn(to, a);
}
static Quat shod(const Figure *from, const Figure *to, Ats feet, size_t j, Quat q) {
    bool is = false;
    for (size_t i = 0; i < feet.n; i++) is |= feet.p[i] == j || to->joints.p[j].parent == feet.p[i];
    if (!is) return q;
    Quat yaw = quat_yaw(q), own = quat_mul(quat_inv(yaw), q);
    float t = remf(2.f * to_degrees(atan2f(own.c[0], own.c[3])) + 180.f, 360.f) - 180.f, d = (float)rig_shod((double)t, from->pitch, to->pitch) - t;
    return quat_norm(quat_mul(yaw, quat_mul(quat_axis(v3(1.f, 0.f, 0.f), to_radians(d)), own)));
}

static bool alike(const Figure *a, const Figure *b) {
    if (a->joints.n != b->joints.n) return false;
    for (size_t j = 0; j < a->joints.n; j++) {
        const Joint *x = &a->joints.p[j], *y = &b->joints.p[j];
        if (strcmp(x->name, y->name) || x->parent != y->parent || !(len(sub(x->rest.t, y->rest.t)) < 1e-4f) || !(fabsf(quat_dot(x->rest.r, y->rest.r)) > 0.99999f)) return false;
    }
    return true;
}
bool moved_onto(Mem *m, const Figure *from, const Clip *clip, const Figure *to, float fps, Pair2s map, Clip *out, const char **why) {
    Ats pairs = moved_matched(m, from, to, map), by = {0};
    size_t many = to->joints.n, hit = 0;
    Words mine = moved_plains(m, to), its = moved_plains(m, from);
    // The other way: which of theirs moves each of ours. Of a long spine's bones the last to match.
    SIZED(m, by, many);
    FILL(by, NO_BONE);
    for (size_t i = 0; i < pairs.n; i++) if (pairs.p[i] != NO_BONE) AT(by, pairs.p[i]) = i;
    // A shorter spine's bones move a longer one's too, a share each.
    for (int r = 0; r < 2 && !map.n; r++) {
        Ats a = run_of(m, its, RUNS[r]), b = run_of(m, mine, RUNS[r]);
        if (a.n < b.n && a.n) for (size_t i = 0; i < b.n; i++) AT(by, b.p[i]) = AT(a, i * a.n / b.n);
    }
    for (size_t j = 0; j < many; j++) hit += by.p[j] != NO_BONE;
    if (hit < (many < 2 ? many : 2) || (hit * 5 < (from->joints.n < many ? from->joints.n : many) && hit < 8)) {
        const char *some = "";
        for (size_t j = 0; j < 6 && j < from->joints.n; j++) some = rig_words(m, "%s%s%s", some, j ? ", " : "", from->joints.p[j].name);
        *why = rig_words(m, "only %zu bones of %s are ones this figure has (its are %s, ...); pair them with map={\"theirs\": \"ours\"}", hit, from->name, some);
        return false;
    }
    float long_ = clip_length(clip);
    size_t n = place((double)roundf(long_ * fps));
    // The Rust asks for more memory than there is, and stops.
    if (n > 1u << 24) { *why = rig_words(m, "%s has no length that frames can be counted in", clip->name); return false; }
    n = (n > 1 ? n : 1) + 1;
    float step = long_ / (float)(n - 1);
    *out = (Clip){.name = clip->name, .fps = fps, .looped = clip->looped};
    if (clip->morphs.n && to->morphs.n) {
        Ats of = {0};
        SIZED(m, of, to->morphs.n);
        for (size_t k = 0; k < of.n; k++) { of.p[k] = NO_BONE; for (size_t i = from->morphs.n; i-- > 0;) if (!strcmp(from->morphs.p[i].name, to->morphs.p[k].name)) of.p[k] = i; }
        SIZED(m, out->morphs, n);
        for (size_t i = 0; i < n; i++) {
            size_t k = place((double)roundf((float)i * step * clip->fps));
            Floats v = {0}, w = AT(clip->morphs, k < clip->morphs.n - 1 ? k : clip->morphs.n - 1);
            SIZED(m, v, of.n);
            for (size_t q = 0; q < of.n; q++) v.p[q] = of.p[q] == NO_BONE ? 0.f : AT(w, of.p[q]);
            out->morphs.p[i] = v;
        }
    }
    SIZED(m, out->frames, n);
    FILL(out->frames, (Pose){0});
    if (alike(from, to)) {
        for (size_t i = 0; i < n; i++) clip_at(m, clip, (float)i * step, &out->frames.p[i]);
        return true;
    }
    Pose rs = rig_stands(m, from), rt = rig_stands(m, to), at = {0}, gs = {0}, g = {0};
    float size = size_of(m, from, clip, to, rs, rt, pairs), up = reach(its, rs);
    Quats stand = stood(m, from, to, rs, rt, by);
    // A foot in a high heel is tipped less than one that is flat, and its toes as it is.
    Ats feet = {0}, low = {0};
    if (from->pitch != to->pitch) feet = motion_feet(m, to);
    // What high heels give the hips they give while the body is on its feet: on a knee or its seat it is as low as any.
    for (size_t i = 0; i < its.n; i++) if (!strncmp(its.p[i], "calf_", 5) || !strcmp(its.p[i], "pelvis")) PUSH(m, low, i);
    SIZED(m, g, many);
    for (size_t i = 0; i < n; i++) {
        clip_at(m, clip, (float)i * step, &at);
        rig_globals(m, &from->joints, at, &gs);
        float less = 0.f;
        if (feet.n && low.n) {
            float z = FLT_MAX;
            for (size_t k = 0; k < low.n; k++) z = leastf(z, AT(gs, low.p[k]).t.c[2]);
            float x = withinf((0.30f - z / up) / 0.16f, 0.f, 1.f);
            less = (size * from->high - to->high) * x * x * (3.f - 2.f * x);
        }
        for (size_t j = 0; j < many; j++) {
            const Joint *o = &to->joints.p[j];
            Trs kept = o->parent == NO_BONE ? o->rest : trs_then(&AT(g, o->parent), &o->rest);
            size_t k = by.p[j];
            if (k != NO_BONE) {
                Quat q = shod(from, to, feet, j, quat_mul(AT(gs, k).r, quat_inv(AT(rs, k).r)));
                if (o->parent == NO_BONE || !strcmp(mine.p[j], "pelvis")) {
                    kept.t = add(rt.p[j].t, mul(sub(gs.p[k].t, rs.p[k].t), size));
                    kept.t.c[2] += o->parent != NO_BONE ? less : 0.f;
                }
                kept.r = quat_norm(quat_mul(q, quat_mul(stand.p[j], rt.p[j].r)));
                kept.s = v3(1.f, 1.f, 1.f);
            }
            g.p[j] = kept;
        }
        rig_locals(m, &to->joints, g, &out->frames.p[i]);
    }
    return true;
}

Footings moved_footing(Mem *m, const Figure *from, const Clip *clip, const Figure *to, Pair2s map) {
    Ats pairs = moved_matched(m, from, to, map), feet = motion_feet(m, from);
    Pose rs = rig_stands(m, from), rt = rig_stands(m, to), g = {0};
    float size = size_of(m, from, clip, to, rs, rt, pairs);
    Footings out = {0};
    for (size_t k = 0; k < feet.n; k++) if (AT(pairs, feet.p[k]) != NO_BONE) PUSH(m, out, (Footing){pairs.p[feet.p[k]], {0}});
    for (size_t i = 0; i < clip->frames.n; i++) {
        rig_globals(m, &from->joints, clip->frames.p[i], &g);
        for (size_t k = 0, o = 0; k < feet.n; k++) {
            size_t a = feet.p[k], b = pairs.p[a];
            if (b != NO_BONE) { PUSH(m, AT(out, o).to, add(AT(rt, b).t, mul(sub(AT(g, a).t, AT(rs, a).t), size))); o++; }
        }
    }
    return out;
}

static float lowest(Pose g, OnBones sole) {
    float z = FLT_MAX;
    for (size_t i = 0; i < sole.n; i++) z = leastf(z, trs_point(&AT(g, sole.p[i].bone), sole.p[i].at).c[2]);
    return z;
}
static size_t frame_of(size_t i, size_t last, const Clip *c, float fps, size_t n) {
    size_t k = i == last ? n - 1 : place((double)roundf((float)i / c->fps * fps));
    return k < n - 1 ? k : n - 1;
}
Stands moved_standing(Mem *m, const Figure *from, const Clip *clip, const Figure *to, float fps, size_t n, Pair2s map, V3 *way) {
    Ats pairs = moved_matched(m, from, to, map);
    Pose rest = rig_stands(m, from);
    float size = size_of(m, from, clip, to, rest, rig_stands(m, to), pairs);
    V3 w;
    Stands stands = motion_stands(m, from, clip, true, NULL, &w), out = {0};
    if (!clip->frames.n || !n) give_up("a clip of no frames");
    size_t last = clip->frames.n - 1;
    Poses frames = {0};
    for (size_t i = 0; i <= last; i++) PUSH(m, frames, rig_where(m, from, clip->frames.p[i]));
    for (size_t s = 0; s < stands.n; s++) {
        Stand *o = &stands.p[s];
        OnBones sole = motion_soles(m, from, o->foot, rest, FLT_MAX, 200);
        float floor_ = lowest(rest, sole);
        Floats high = {0};
        for (size_t i = 0; i <= last; i++) PUSH(m, high, (lowest(frames.p[i], sole) - floor_) * size);
        if (AT(pairs, o->foot) == NO_BONE) continue;
        Stand t = {.foot = pairs.p[o->foot]};
        for (size_t i = 0; i < o->runs.n; i++) { FromTo r = {frame_of(o->runs.p[i].from, last, clip, fps, n), frame_of(o->runs.p[i].to, last, clip, fps, n)}; if (r.from < r.to) PUSH(m, t.runs, r); }
        for (size_t i = 0; i < n; i++) {
            float x = leastf((float)i / fps * clip->fps, (float)last);
            size_t k = place((double)floorf(x)), top = last ? last - 1 : 0;
            if (k > top) k = top;
            float a = AT(high, k), b = AT(high, k + 1 < last ? k + 1 : last);
            PUSH(m, t.high, a + (b - a) * (x - (float)k));
        }
        PUSH(m, out, t);
    }
    *way = v3(w.c[0] * size, w.c[1] * size, w.c[2]);
    return out;
}
