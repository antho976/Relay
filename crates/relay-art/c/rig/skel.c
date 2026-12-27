// src/rig/skeleton.rs in C: skeletons ready to use. Bones stand unturned, so a key's turn is about the model's own axes.
#include "rig/rig.h"

const char *const skel_KINDS[4] = {"biped", "human", "giant", "quadruped"};
static const char *near_of(NearAsk n, const char *name, const char *const *names, size_t many) { return n.near ? n.near(n.of, name, names, many) : NULL; }

bool skel_hang(Mem *m, SkelBones bones, NearAsk near, Joints *out, const char **why) {
    V3s at = {0};
    *out = (Joints){0};
    for (size_t i = 0; i < bones.n; i++) {
        const SkelBone *b = &bones.p[i];
        size_t up = NO_BONE;
        for (size_t j = 0; j < i; j++) {
            if (!strcmp(out->p[j].name, b->name)) { *why = rig_words(m, "two bones are named %s", b->name); return false; }
            if (b->on && up == NO_BONE && !strcmp(out->p[j].name, b->on)) up = j;
        }
        if (b->on && up == NO_BONE) {
            Words names = {0};
            for (size_t j = 0; j < i; j++) PUSH(m, names, out->p[j].name);
            const char *n = near_of(near, b->on, names.p, names.n);
            *why = rig_words(m, "%s hangs on %s, which is not a bone yet%s%s%s", b->name, b->on, n ? "; did you mean " : "", n ? n : "", n ? "?" : "");
            return false;
        }
        PUSH(m, *out, (Joint){b->name, up, trs_at(up == NO_BONE ? b->at : sub(b->at, AT(at, up)))});
        PUSH(m, at, b->at);
    }
    return true;
}

typedef struct { Mem *m; SkelBones *out; double k; } Maker;
static void bone(Maker *b, const char *name, const char *on, D3 p) { PUSH(b->m, *b->out, (SkelBone){name, on, v3((float)(p.c[0] * b->k), (float)(p.c[1] * b->k), (float)(p.c[2] * b->k))}); }
/// Both sides: `*` in the names is l or r, the left on +x.
static const char *sided(Mem *m, const char *s, char side) { const char *at = strchr(s, '*'); return at ? rig_words(m, "%.*s%c%s", (int)(at - s), s, side, at + 1) : s; }
static void pair(Maker *b, const char *name, const char *on, D3 p) {
    bone(b, sided(b->m, name, 'l'), sided(b->m, on, 'l'), d3(p.c[0] * 1., p.c[1], p.c[2]));
    bone(b, sided(b->m, name, 'r'), sided(b->m, on, 'r'), d3(p.c[0] * -1., p.c[1], p.c[2]));
}
static void tail(Maker *b, uint32_t n, D3 from, D3 step) {
    const char *up = "pelvis";
    for (uint32_t i = 0; i < n; i++) {
        const char *name = rig_words(b->m, "tail_%02u", i + 1);
        bone(b, name, up, d3(from.c[0] + step.c[0] * i, from.c[1] + step.c[1] * i, from.c[2] + step.c[2] * i));
        up = name;
    }
}

/// A person of 1.8 m, arms out and down (A-pose), made to `b`.
static void biped(Mem *m, const Build *b, SkelBones *out) {
    double leg = 0.96 * b->legs, trunk = 0.50, neck = 0.085 * b->neck, head = 0.235 * b->head, w = b->width;
    // The template is of whatever height its parts add up to; the whole is then scaled to size.
    double tall = leg + trunk + neck + head;
    Maker k = {m, out, b->height / tall};
    bone(&k, "root", NULL, d3(0., 0., 0.));
    bone(&k, "pelvis", "root", d3(0., 0.01, leg));
    static const char *const spine[6] = {"pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05"};
    static const double back[5][2] = {{0.005, 0.05}, {-0.002, 0.13}, {0.0, 0.21}, {0.015, 0.30}, {0.03, 0.39}};
    for (int i = 0; i < 5; i++) bone(&k, spine[i + 1], spine[i], d3(0., back[i][0], leg + back[i][1]));
    bone(&k, "neck_01", "spine_05", d3(0., 0.02, leg + trunk));
    bone(&k, "neck_02", "neck_01", d3(0., 0.005, leg + trunk + neck * 0.5));
    bone(&k, "head", "neck_02", d3(0., -0.01, leg + trunk + neck));
    double s = leg + trunk - 0.055, a = b->arms, sx = 0.175 * w, sz = s + 0.005;
    pair(&k, "clavicle_*", "spine_05", d3(0.02 * w, 0.0, s));
    // Down from the shoulder at 45 degrees, the forearm a little forward.
    D3 el = d3(sx + 0.19 * a, 0.035, sz - 0.19 * a), wr = d3(el.c[0] + 0.165 * a, -0.005, el.c[2] - 0.165 * a);
    pair(&k, "upperarm_*", "clavicle_*", d3(sx, 0.025, sz));
    pair(&k, "lowerarm_*", "upperarm_*", el);
    pair(&k, "hand_*", "lowerarm_*", wr);
    if (b->fingers) {
        const double d = 0.707106781186547524400844362104849039, h = 0.085 * sqrt(a);
        static const struct { const char *f; double y, long_; } digit[4] = {{"index", -0.03, 0.95}, {"middle", -0.008, 1.}, {"ring", 0.013, 0.94}, {"pinky", 0.032, 0.78}};
        static const double bit[3] = {0.042, 0.026, 0.02}, thumb[3][3] = {{0.02, -0.03, -0.012}, {0.042, -0.052, -0.03}, {0.058, -0.066, -0.046}};
        for (int f = 0; f < 4; f++) {
            D3 p = d3(wr.c[0] + h * d, wr.c[1] + digit[f].y, wr.c[2] - h * d);
            const char *up = "hand_*";
            for (int i = 0; i < 3; i++) {
                const char *n = rig_words(m, "%s_%02d_*", digit[f].f, i + 1);
                pair(&k, n, up, p);
                up = n;
                p = d3(p.c[0] + bit[i] * digit[f].long_ * d, p.c[1], p.c[2] - bit[i] * digit[f].long_ * d);
            }
        }
        for (int i = 0; i < 3; i++) pair(&k, rig_words(m, "thumb_%02d_*", i + 1), i ? rig_words(m, "thumb_%02d_*", i) : "hand_*", d3(wr.c[0] + thumb[i][0], wr.c[1] + thumb[i][1], wr.c[2] + thumb[i][2]));
    }
    pair(&k, "thigh_*", "pelvis", d3(0.095 * w, 0.01, leg - 0.035));
    pair(&k, "calf_*", "thigh_*", d3(0.105 * w, 0.0, leg * 0.525));
    pair(&k, "foot_*", "calf_*", d3(0.11 * w, 0.03, 0.085));
    pair(&k, "ball_*", "foot_*", d3(0.115 * w, -0.10, 0.022));
    tail(&k, b->tail, d3(0., 0.10, leg + 0.02), d3(0., 0.12, -0.03));
}

/// A four-legged animal 0.7 m at the shoulder; its `height` is to the shoulder.
static void quadruped(Mem *m, const Build *b, SkelBones *out) {
    double leg = 0.62 * b->legs, w = b->width, l = b->length, back = 0.30 * l;
    Maker k = {m, out, b->height / (leg + 0.08)};
    bone(&k, "root", NULL, d3(0., 0., 0.));
    bone(&k, "pelvis", "root", d3(0., back, leg));
    bone(&k, "spine_01", "pelvis", d3(0., back - 0.13 * l, leg + 0.02));
    bone(&k, "spine_02", "spine_01", d3(0., back - 0.29 * l, leg + 0.02));
    bone(&k, "spine_03", "spine_02", d3(0., back - 0.45 * l, leg + 0.01));
    double front = back - 0.60 * l;
    bone(&k, "neck_01", "spine_03", d3(0., front - 0.03, leg + 0.03));
    bone(&k, "neck_02", "neck_01", d3(0., front - 0.03 - 0.09 * b->neck, leg + 0.03 + 0.09 * b->neck));
    D3 h = d3(0., front - 0.03 - 0.17 * b->neck, leg + 0.03 + 0.17 * b->neck);
    bone(&k, "head", "neck_02", h);
    bone(&k, "jaw", "head", d3(0., h.c[1] - 0.04 * b->head, h.c[2] - 0.035 * b->head));
    pair(&k, "scapula_*", "spine_03", d3(0.055 * w, front + 0.05, leg + 0.03));
    pair(&k, "foreleg_upper_*", "scapula_*", d3(0.085 * w, front - 0.02, leg - 0.12));
    pair(&k, "foreleg_lower_*", "foreleg_upper_*", d3(0.085 * w, front + 0.045, leg * 0.53));
    pair(&k, "forefoot_*", "foreleg_lower_*", d3(0.085 * w, front + 0.01, 0.085));
    pair(&k, "foretoe_*", "forefoot_*", d3(0.085 * w, front - 0.03, 0.02));
    pair(&k, "thigh_*", "pelvis", d3(0.075 * w, back + 0.02, leg - 0.05));
    pair(&k, "calf_*", "thigh_*", d3(0.085 * w, back - 0.045, leg * 0.56));
    pair(&k, "foot_*", "calf_*", d3(0.085 * w, back + 0.10, 0.165));
    pair(&k, "ball_*", "foot_*", d3(0.085 * w, back + 0.055, 0.02));
    tail(&k, b->tail, d3(0., back + 0.09, leg + 0.01), d3(0., 0.09, -0.02));
}

bool skel_template(Mem *m, const char *kind, const Build *b, NearAsk near, SkelBones *out, const char **why) {
    *out = (SkelBones){0};
    if (!strcmp(kind, "biped") || !strcmp(kind, "human")) { biped(m, b, out); return true; }
    if (!strcmp(kind, "giant")) {
        // The same bones, so a person's clips move onto it by name: broad, long-armed, small-headed.
        Build g = *b;
        g.legs = b->legs * 0.9; g.arms = b->arms * 1.15; g.width = b->width * 1.5; g.head = b->head * 0.72; g.neck = b->neck * 0.75;
        biped(m, &g, out);
        return true;
    }
    if (!strcmp(kind, "quadruped")) { quadruped(m, b, out); return true; }
    const char *n = near_of(near, kind, skel_KINDS, 4);
    *why = rig_words(m, "no skeleton named %s%s%s%s: it is \"biped\", \"human\", \"giant\", \"quadruped\", or make bones with bone()", rig_quoted(m, kind), n ? "; did you mean \"" : "", n ? n : "", n ? "\"?" : "");
    return false;
}
double skel_tall(const char *kind) { return !strcmp(kind, "giant") ? 3.6 : !strcmp(kind, "quadruped") ? 0.7 : 1.8; }
