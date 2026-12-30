#include "motion/move.h"

#define X_ v3(1.f, 0.f, 0.f)
static size_t bone(Mem *m, Words names, const char *n) { return moved_find(names, moved_plain(m, n)); }
static Ats line(Mem *m, Words names, const char *n) {
    Ats o = {0};
    for (int i = 1; i <= 30; i++) { size_t j = bone(m, names, rig_words(m, "%s_%02d", n, i)); if (j != NO_BONE) PUSH(m, o, j); }
    return o;
}
static const char *lowered(Mem *m, const char *s) {
    char *o = NULL;
    size_t cap = 0, n = strlen(s);
    o = mem_grow(m, o, &cap, n + 1, 1);
    for (size_t i = 0; i < n; i++) o[i] = s[i] >= 'A' && s[i] <= 'Z' ? (char)(s[i] + 32) : s[i];
    o[n] = 0;
    return o;
}
static bool ends_with(const char *s, size_t n, const char *with) { size_t k = strlen(with); return n >= k && !memcmp(s + n - k, with, k); }

/// Each bone of a wing with the way it points when the wing is shut: the arm back and up, the forearm ahead again to over the shoulder, the
/// fingers back from there along the flank.
static Wings folded(Mem *m, const Gear *g, const Figure *f) {
    static const float TO[4][3] = {{0.15f, 0.95f, -0.36f}, {0.12f, 0.96f, -0.22f}, {0.09f, 0.97f, -0.08f}, {0.05f, 0.97f, 0.05f}},
        TIP[4][3] = {{0.02f, 0.93f, -0.46f}, {0.02f, 0.95f, -0.34f}, {0.02f, 0.97f, -0.20f}, {0.02f, 0.99f, -0.08f}}, UPPER[3] = {0.24f, 0.80f, 0.50f}, FORE[3] = {0.02f, -0.95f, 0.20f};
    Wings out = {0};
    Quats lie = {0};
    SIZED(m, lie, f->joints.n);
    for (size_t j = 0; j < f->joints.n; j++) {
        AT(lie, j) = AT(g->rest, j).r;
        const char *n = lowered(m, f->joints.p[j].name);
        if (!starts_with(n, "wing_")) continue;
        size_t l = strlen(n), next = NO_BONE, p = f->joints.p[j].parent;
        float side = ends_with(n, l, "_r") ? -1.f : 1.f;
        n += 5;
        l -= 5;
        while (ends_with(n, l, "_l")) l -= 2;
        while (ends_with(n, l, "_r")) l -= 2;
        int c = l ? (uint8_t)n[0] - 'a' : 0, i = c < 0 ? 0 : c > 3 ? 3 : c;
        WingPart part = l == 2 && !memcmp(n, "01", 2) ? WING_UPPER : l == 2 && !memcmp(n, "02", 2) ? WING_FORE : ends_with(n, l, "2") ? WING_TIP : WING_FINGER;
        // The way it points: to the bone after it, or on as the one before it does.
        float far = 0.f;
        for (size_t k = 0; k < f->joints.n; k++) {
            if (f->joints.p[k].parent != j) continue;
            float d = len(sub(AT(g->rest, k).t, AT(g->rest, j).t));
            if (next == NO_BONE || rank(d) >= rank(far)) { next = k; far = d; }
        }
        V3 way = next != NO_BONE ? sub(AT(g->rest, next).t, AT(g->rest, j).t) : p != NO_BONE ? sub(AT(g->rest, j).t, AT(g->rest, p).t) : YWAY;
        const float *to = part == WING_UPPER ? UPPER : part == WING_FORE ? FORE : part == WING_FINGER ? TO[i] : TIP[i];
        const V3 goes = unit(v3(to[0] * side, to[1], to[2]));
        Quat turned = quat_between(way, goes);
        // What was the upper side of the skin between them looks out from the flank: fingers that only swung back lay side by side, and the skin turned over.
        if (part == WING_FINGER || part == WING_TIP) {
            const V3 w = unit(way), up = quat_turn(turned, sub(ZWAY, mul(w, w.c[2]))), outward = v3(side, 0.f, 0.f), flat = sub(outward, mul(goes, dot(outward, goes)));
            if (len(up) > 0.1f && len(flat) > 0.1f) turned = quat_mul(quat_axis(goes, atan2f(dot(cross(up, flat), goes), dot(up, flat))), turned);
        }
        Quat q = quat_norm(quat_mul(turned, AT(g->rest, j).r)), above = p == NO_BONE ? STILL : AT(lie, p);
        lie.p[j] = q;
        PUSH(m, out, (Wing){j, side, part, quat_norm(quat_mul(quat_inv(above), q))});
    }
    return out;
}
Gear wings_new(Mem *m, const Figure *f) {
    Gear g = {.rest = rig_stands(m, f), .blades = {NO_BONE, NO_BONE}};
    Words names = moved_plains(m, f);
    for (int k = 0; k < 2; k++) {
        static const char *const LEG[4] = {"scapula", "foreleg_upper", "foreleg_lower", "forefoot"};
        size_t j[4];
        bool all = true;
        for (int i = 0; i < 4; i++) { j[i] = bone(m, names, rig_words(m, "%s_%c", LEG[i], "lr"[k])); all &= j[i] != NO_BONE; }
        if (!all || AT(f->joints, j[1]).parent != j[0]) continue;
        g.blades[k] = j[0];
        g.under[k] = len(sub(AT(g.rest, j[1]).t, AT(g.rest, j[2]).t)) + len(sub(AT(g.rest, j[2]).t, AT(g.rest, j[3]).t));
    }
    g.spine = line(m, names, "spine");
    g.neck = line(m, names, "neck");
    g.tail = line(m, names, "tail");
    g.trunk = line(m, names, "trunk");
    g.head = bone(m, names, "head");
    if (g.head != NO_BONE) for (size_t k = 0; k < names.n; k++) if (starts_with(names.p[k], "ear")) PUSH(m, g.ears, (Ear){k, signf(AT(g.rest, k).t.c[0] - AT(g.rest, g.head).t.c[0])});
    for (int k = 0; k < 2; k++) { size_t j = bone(m, names, k ? "upperarm_r" : "upperarm_l"); if (j != NO_BONE) PUSH(m, g.arms, j); }
    for (size_t i = 0; i < f->mats.n; i++) g.stiff |= !strcmp(f->mats.p[i], "Hoof");
    for (size_t i = 0; i < f->named.n; i++) g.stiff |= !strcmp(f->named.p[i], "Hoof");
    g.wings = folded(m, &g, f);
    return g;
}
/// The wings shut, `open` of the way to how they were made: 0 along its flanks, 1 spread.
void wings_fold(const Gear *g, const Figure *f, Pose p, float open) {
    for (size_t i = 0; i < g->wings.n; i++) { const Wing *w = &g->wings.p[i]; AT(p, w->j).r = quat_slerp(w->folded, AT(f->joints, w->j).rest.r, open); }
}
/// The blades turned toward where the forefeet go, before the legs are bent to them. `to`: how far behind its place under the body each forefoot
/// is, and how high over the floor, in metres.
void wings_ride(const Gear *g, const Figure *f, Pose p, float to[2][2]) {
    for (int k = 0; k < 2; k++) {
        size_t j = g->blades[k];
        if (j == NO_BONE) continue;
        float long_ = g->under[k], a = withinf(24.f * to[k][0] / long_, -17.f, 17.f);
        Trs own = AT(f->joints, j).rest;
        Quat r = AT(g->rest, j).r;
        AT(p, j).r = quat_norm(quat_mul(own.r, quat_mul(quat_inv(r), quat_mul(turn_by(X_, a), r))));
        // The body hangs between them: the one that bears it stands up over the back.
        float on = 1.f - clamp01f(to[k][1] / (0.12f * long_));
        size_t up = f->joints.p[j].parent;
        p.p[j].t = add(own.t, quat_turn(quat_inv(up == NO_BONE ? STILL : AT(g->rest, up).r), v3(0.f, 0.f, (0.045f * on - 0.018f) * long_)));
    }
}
/// Neck, tail, ears and wings in a stride, at `beat` of the cycle (0 to TAU), over what the stride gave them. `dives`: how far its chest is
/// pitched down, in degrees; its neck makes up for most of it, so that it sees where it goes.
void wings_follow(const Gear *g, const Figure *f, Pose p, float beat, bool run, bool gallop, float dives) {
    float n = (float)(g->neck.n ? g->neck.n : 1);
    float nod = gallop ? (g->stiff ? 9.f : 13.f) + 7.f * sinf(beat - 2.2f) - 0.75f * dives : run ? 5.f + 1.5f * cosf(2.f * beat) : 3.f + 3.2f * cosf(2.f * beat + 0.6f);
    for (size_t k = 0; k < g->neck.n; k++) member_give(g->rest, p, g->neck.p[k], turn_by(X_, nod / n * (k == 0 ? 1.4f : 0.8f)));
    if (g->head != NO_BONE) member_give(g->rest, p, g->head, turn_by(X_, -(nod + 0.75f * dives) * 0.7f - 0.25f * dives));
    n = (float)(g->tail.n ? g->tail.n : 1);
    // It streams behind one that runs, and swings against the hips of one that walks.
    float lift = gallop ? 34.f : run ? 16.f : 3.f, wag = gallop ? 5.f : run ? 7.f : 11.f, wave = gallop ? 10.f : run ? 4.f : 1.5f;
    for (size_t k = 0; k < g->tail.n; k++) {
        float late = beat - 0.75f * (float)k * leastf(4.f / n, 1.f), share_ = (k == 0 ? 1.7f : mostf(n - 1.7f, 0.3f) / mostf(n - 1.f, 1.f)) / n, long_ = mostf(n / 4.f, 1.f);
        member_give(g->rest, p, g->tail.p[k], quat_mul(turn_by(ZWAY, wag * long_ * sinf(late) * 1.6f / n), turn_by(X_, (n > 6.f ? 0.25f : 1.f) * lift * share_ + wave * cosf(gallop ? late : 2.f * late) * 2.f / n)));
    }
    // Arms are drawn up as it runs, and bob a little late.
    for (size_t k = 0; k < g->arms.n; k++) member_give(g->rest, p, g->arms.p[k], turn_by(X_, (run ? -14.f : 0.f) + 4.f * cosf(2.f * beat - 0.9f)));
    float back = gallop ? 30.f : run ? 10.f : 2.f + 3.f * sinf(2.f * beat);
    for (size_t k = 0; k < g->ears.n; k++) member_give(g->rest, p, g->ears.p[k].j, quat_mul(turn_by(X_, -back), turn_by(ZWAY, back * 0.3f * g->ears.p[k].side)));
    if (g->wings.n) wings_fold(g, f, p, gallop ? 0.05f + 0.03f * sinf(beat - 1.f) : 0.012f * mostf(sinf(2.f * beat), 0.f));
}
bool wings_two(Mem *m, const Figure *f) {
    static const char *const ALL[5] = {"foot_l", "ball_l", "pelvis", "neck_01", "tail_01"};
    Words names = moved_plains(m, f);
    size_t j[5];
    for (int i = 0; i < 5; i++) if ((j[i] = moved_find(names, ALL[i])) == NO_BONE) return false;
    if (moved_find(names, "forefoot_l") != NO_BONE) return false;
    Pose rest = rig_stands(m, f);
    V3 foot = sub(AT(rest, j[0]).t, AT(rest, j[1]).t), back = sub(AT(rest, j[3]).t, AT(rest, j[2]).t);
    return foot.c[2] > fabsf(foot.c[1]) && fabsf(back.c[1]) > fabsf(back.c[2]);
}
