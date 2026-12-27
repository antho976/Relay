#include "motion/move.h"

bool palm_way(const char *word, bool fingers, bool left, D3 *out) {
    static const struct { const char *word; bool palm, side; D3 way; } WAYS[] = {
        {"up", true, false, {{0., 0., 1.}}}, {"down", true, false, {{0., 0., -1.}}}, {"in", true, true, {{-1., 0., 0.}}},
        {"front", true, false, {{0., -1., 0.}}}, {"out", false, true, {{1., 0., 0.}}}, {"back", false, false, {{0., 1., 0.}}},
    };
    for (size_t i = 0; i < sizeof WAYS / sizeof *WAYS; i++) {
        if (strcmp(word, WAYS[i].word) || !(fingers || WAYS[i].palm)) continue;
        *out = WAYS[i].way;
        if (WAYS[i].side && !left) out->c[0] = -out->c[0];
        return true;
    }
    return false;
}
static V3 narrow(D3 v) { return unit(v3((float)v.c[0], (float)v.c[1], (float)v.c[2])); }

/// A hand told only where its palm looks: its fingers go on the way the forearm (`arm`) comes, as a raised hand's do.
RHeld palm_eased(const RHeld *how, V3 arm) {
    RHeld o = *how;
    if (!how->palm.is || how->fingers.is) return o;
    V3 look = narrow(how->palm.v), a = flat_on(unit(arm), look), up = flat_on(ZWAY, look), to;
    for (int k = 0; k < 3; k++) to.c[k] = a.c[k] + up.c[k] * mostf((0.55f - len(a)) * 2.5f, 0.f);
    if (len(to) < 0.15f) return o;
    o.fingers = (RD3Opt){true, wide(to)};
    return o;
}

/// The least turn from one way to another; half round, it goes about `by`.
static Quat over(V3 from, V3 to, V3 by) { return dot(from, to) < -0.9999f ? quat_axis(unit(by), PIf) : quat_between(from, to); }

bool palm_held(Mem *m, const Figure *f, Pose rest, const Trs *now, size_t j, const RHeld *how, Quat *out, const char **why) {
    const char *name = AT(f->joints, j).name, *plain = moved_plain(m, name);
    V3 palm, mid = v3(0.f, 0.f, -1.f);
    if (!starts_with(plain, "hand") || (plain[4] && plain[4] != '_') || !rest_palm(m, f, rest, j, &palm)) {
        *why = rig_words(m, "palm= and fingers= are of a hand with fingers, and %s is none: rot= turns any bone", name);
        return false;
    }
    const char *side = rig_is_left(name) ? "_l" : "_r";
    static const char *const FIRST[3] = {"middle_01", "index_01", "ring_01"};
    Words names = moved_plains(m, f);
    for (int k = 0; k < 3; k++) {
        size_t i = moved_find(names, rig_words(m, "%s%s", FIRST[k], side));
        if (i != NO_BONE) { mid = sub(AT(rest, i).t, AT(rest, j).t); break; }
    }
    V3 ahead = unit(sub(mid, mul(palm, dot(mid, palm))));
    // Both as the hand's own bone has them.
    Quat back = quat_inv(AT(rest, j).r);
    palm = quat_turn(back, palm);
    ahead = quat_turn(back, ahead);
    if (!how->palm.is) {
        *out = how->fingers.is ? quat_norm(quat_mul(over(quat_turn(now->r, ahead), narrow(how->fingers.v), quat_turn(now->r, palm)), now->r)) : now->r;
        return true;
    }
    V3 look = narrow(how->palm.v);
    Quat q = quat_norm(quat_mul(over(quat_turn(now->r, palm), look, quat_turn(now->r, ahead)), now->r));
    *out = q;
    if (!how->fingers.is) return true;
    // What of it lies across the way the palm looks.
    V3 flat = flat_on(narrow(how->fingers.v), look);
    if (len(flat) < 0.1f) {
        *why = rig_words(m, "%s: its fingers cannot point the way its palm looks, or away from it: another fingers=, or leave it out", name);
        return false;
    }
    V3 a = quat_turn(q, ahead), b = unit(flat);
    *out = quat_norm(quat_mul(quat_axis(look, atan2f(dot(look, cross(a, b)), dot(a, b))), q));
    return true;
}
