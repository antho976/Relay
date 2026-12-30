#include "motion/move.h"

// ---- where one bone is, by those above it alone: what `rig_globals` says of it
Trs member_at(const Figure *f, Pose p, size_t j) {
    size_t line[64], n = 0, up = j;
    for (; up != NO_BONE && n < 64; up = AT(f->joints, up).parent) line[n++] = up;
    // One that hangs on more than that is met half way.
    Trs t = up == NO_BONE ? AT(p, line[--n]) : member_at(f, p, up);
    while (n-- > 0) t = trs_then(&t, &AT(p, line[n]));
    return t;
}
Quat member_above(const Figure *f, Pose p, size_t j) { size_t up = AT(f->joints, j).parent; return up == NO_BONE ? STILL : member_at(f, p, up).r; }
void member_global(const Figure *f, Pose p, size_t j, const Trs *to) {
    size_t up = AT(f->joints, j).parent;
    if (up == NO_BONE) { AT(p, j) = *to; return; }
    Trs above = member_at(f, p, up);
    AT(p, j) = trs_from(to, &above);
}
Pose member_copy(Mem *m, Pose p) { Pose o = {0}; SIZED(m, o, p.n); copy(o.p, p.p, p.n * sizeof(Trs)); return o; }
Poses member_still(Mem *m, const Figure *f, size_t n) {
    Poses o = {0};
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) o.p[i] = rig_rest(m, f);
    return o;
}
Poses member_copies(Mem *m, Poses p) {
    Poses o = {0};
    SIZED(m, o, p.n);
    for (size_t i = 0; i < p.n; i++) o.p[i] = member_copy(m, p.p[i]);
    return o;
}
FloatsList member_faces(Mem *m, FloatsList v) {
    FloatsList o = {0};
    SIZED(m, o, v.n);
    for (size_t i = 0; i < v.n; i++) { o.p[i] = (Floats){0}; SIZED(m, o.p[i], v.p[i].n); copy(o.p[i].p, v.p[i].p, v.p[i].n * sizeof(float)); }
    return o;
}
Clip member_clip(Mem *m, const Clip *c) {
    Clip o = *c;
    o.frames = member_copies(m, c->frames);
    o.morphs = member_faces(m, c->morphs);
    o.props = (Props){0};
    for (size_t i = 0; i < c->props.n; i++) PUSH(m, o.props, c->props.p[i]);
    return o;
}
size_t member_find(Words plains, const char *name) { return moved_find(plains, name); }
const char *member_text(Mem *m, Text t) {
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, t.n + 1, 1);
    copy(o, t.p, t.n);
    o[t.n] = 0;
    return o;
}
bool member_of(const Figure *f, size_t end, size_t out[3]) {
    out[2] = end;
    out[1] = AT(f->joints, end).parent;
    if (out[1] == NO_BONE) return false;
    out[0] = AT(f->joints, out[1]).parent;
    return out[0] != NO_BONE;
}

// ---- a value along its keys
/// The i-th key, a loop's going on past both ends; and when it is.
static const Key *key_at(Keys k, int64_t i, double round, double *t) {
    int64_t n = (int64_t)k.n;
    if (round >= 0. && (n > 1 || round > 0.)) {
        int64_t in = remi(i, n);
        const Key *o = &AT(k, in);
        *t = o->t + (double)((i - in) / n) * round;
        return o;
    }
    const Key *o = &AT(k, i < 0 ? 0 : i > n - 1 ? n - 1 : i);
    *t = o->t;
    return o;
}
static void slope(Keys k, int64_t i, double round, size_t wide, float *out) {
    double tp, tq, tr;
    const Key *p = key_at(k, i - 1, round, &tp), *q = key_at(k, i, round, &tq), *r = key_at(k, i + 1, round, &tr);
    double h = tq - tp, g = tr - tq;
    for (size_t c = 0; c < wide; c++) out[c] = 0.f;
    if (q->ease == EASE_STOP || h < 1e-9 || g < 1e-9) return;
    for (size_t c = 0; c < wide; c++) {
        float s = (q->c[c] - p->c[c]) / (float)h, u = (r->c[c] - q->c[c]) / (float)g;
        if (s * u <= 0.f) continue;
        // Through the key as steep as its neighbours are, never past them.
        float m = (s * (float)g + u * (float)h) / (float)(h + g);
        out[c] = signf(m) * leastf(leastf(fabsf(m), 3.f * fabsf(s)), 3.f * fabsf(u));
    }
}
void member_along(Keys k, size_t wide, double t, double round, float *out) {
    if (wide > 7) give_up("keys of more than seven numbers");
    int64_t n = (int64_t)k.n, i = -1;
    for (size_t j = 0; j < k.n; j++) i += k.p[j].t <= t + 1e-9;
    double ta, tb;
    if (round < 0. && (i < 0 || i == n - 1)) { copy(out, key_at(k, i < 0 ? 0 : i, round, &ta)->c, wide * sizeof *out); return; }
    const Key *a = key_at(k, i, round, &ta), *b = key_at(k, i + 1, round, &tb);
    double span = tb - ta;
    if (span < 1e-9) { copy(out, b->c, wide * sizeof *out); return; }
    float x = (float)((t - ta) / span), by = x;
    switch (a->ease) {
        case EASE_HOLD: copy(out, a->c, wide * sizeof *out); return;
        case EASE_IN: by = x * x * x; break;
        case EASE_OUT: by = 1.f - (1.f - x) * (1.f - x) * (1.f - x); break;
        // A tenth past its mark at two thirds of the time, as much drawn back at one third, and dropped onto it with three falls, each lower.
        case EASE_PAST: by = 1.f + (x - 1.f) * (x - 1.f) * (2.70158f * (x - 1.f) + 1.70158f); break;
        case EASE_BACK: by = x * x * (2.70158f * x - 1.70158f); break;
        case EASE_BOUNCE: { const float q = x < 0.4f ? x / 0.4f : x < 0.72f ? (x - 0.56f) / 0.16f : x < 0.9f ? (x - 0.81f) / 0.09f : (x - 0.95f) / 0.05f; by = x < 0.4f ? q * q : 1.f - (x < 0.72f ? 0.16f : x < 0.9f ? 0.05f : 0.015f) * (1.f - q * q); break; }
        default: break;
    }
    if (a->ease == EASE_LINEAR || a->ease == EASE_IN || a->ease == EASE_OUT || a->ease >= EASE_PAST) {
        for (size_t c = 0; c < wide; c++) out[c] = a->c[c] + (b->c[c] - a->c[c]) * by;
        return;
    }
    float m[7], w[7], x2 = x * x, x3 = x * x * x, s = (float)span;
    slope(k, i, round, wide, m);
    slope(k, i + 1, round, wide, w);
    for (size_t c = 0; c < wide; c++) out[c] = (2.f * x3 - 3.f * x2 + 1.f) * a->c[c] + (x3 - 2.f * x2 + x) * s * m[c] + (3.f * x2 - 2.f * x3) * b->c[c] + (x3 - x2) * s * w[c];
}

// ---- reaching
static V3 beside(V3 v, V3 dir) { return sub(v, mul(dir, dot(v, dir))); }

/// Which way a joint bends that is all but straight: as it does at rest, or as such a joint does.
static V3 bends_at_rest(const Figure *f, Pose pose, const size_t limb[3], float la, V3 dir) {
    Mem own;
    mem_open(&own);
    Pose r = rig_stands(&own, f);
    size_t up = limb[0], mid = limb[1], end = limb[2], over = AT(f->joints, up).parent;
    V3 l = unit(sub(AT(r, end).t, AT(r, up).t)), knee = sub(AT(r, mid).t, AT(r, up).t);
    V3 at_rest = sub(knee, mul(l, dot(knee, l)));
    V3 guess = starts_with(moved_plain(&own, f->joints.p[mid].name), "calf") ? v3(0.f, -1.f, 0.f) : v3(0.f, 1.f, 0.f);
    Quat base = over == NO_BONE ? STILL : quat_mul(member_at(f, pose, over).r, quat_inv(AT(r, over).r));
    V3 out = beside(quat_turn(base, len(at_rest) > la * 0.02f ? at_rest : guess), dir);
    mem_close(&own);
    return out;
}
void member_bend(const Figure *f, Pose pose, const size_t limb[3], V3 to, const V3 *pole, float by, float soft) {
    if (by <= 0.f) return;
    size_t up = limb[0], mid = limb[1], end = limb[2];
    Trs gu = member_at(f, pose, up), gm = member_at(f, pose, mid), ge = member_at(f, pose, end);
    V3 a = gu.t, b = gm.t, c = ge.t;
    float la = len(sub(b, a)), lb = len(sub(c, b));
    if (la < 1e-5f || lb < 1e-5f) return;
    to = lerp(c, to, by);
    V3 way = sub(to, a);
    float full = (la + lb) * 0.9995f, far = len(way), from = full * (1.f - soft);
    if (soft > 0.f && far > from) far = from + (full - from) * (1.f - expf(-(far - from) / (full - from)));
    // Never quite straight: the last degrees of a knee jump.
    float d = withinf(far, fabsf(la - lb) + 1e-4f, full);
    V3 dir = unit(way), line = unit(sub(c, a)), ab = sub(b, a);
    // As it bends now; nearly straight, as it bends at rest, or as such a joint does.
    V3 off = sub(ab, mul(line, dot(ab, line)));
    V3 out = len(off) > la * 0.02f ? beside(quat_turn(quat_between(line, dir), off), dir) : bends_at_rest(f, pose, limb, la, dir);
    if (pole) {
        V3 p = beside(sub(*pole, a), dir);
        if (len(p) > 1e-5f) {
            // Turned to the pole as far as it reaches, about the line of the limb.
            float x = dot(unit(out), unit(p)), y = dot(cross(unit(out), unit(p)), dir);
            out = len(out) > 1e-5f ? quat_turn(quat_axis(dir, atan2f(y, x) * by), out) : p;
        }
    }
    if (len(out) < 1e-5f) out = beside(v3(0.f, -1.f, 0.01f), dir);
    float x = (la * la - lb * lb + d * d) / (2.f * d);
    V3 knee = add(a, add(mul(dir, x), mul(unit(out), sqrtf(mostf(la * la - x * x, 0.f)))));
    Quat first = quat_norm(quat_mul(quat_between(ab, sub(knee, a)), gu.r)), moved = quat_mul(first, quat_inv(gu.r));
    V3 swung = quat_turn(moved, sub(c, b)), goal = add(a, mul(dir, d));
    Quat carried = quat_norm(quat_mul(moved, gm.r)), second = quat_norm(quat_mul(quat_between(swung, sub(goal, knee)), carried));
    // Bones between the three, if any, ride along unturned.
    AT(pose, up).r = quat_norm(quat_mul(quat_inv(member_above(f, pose, up)), first));
    AT(pose, mid).r = quat_norm(quat_mul(quat_inv(member_above(f, pose, mid)), second));
    AT(pose, end).r = quat_norm(quat_mul(quat_inv(member_above(f, pose, end)), ge.r));
}
void member_curl(const Figure *f, Pose pose, Ats chain, V3 to, float by) {
    size_t end = AT(chain, 0);
    to = lerp(member_at(f, pose, end).t, to, by);
    for (int round = 0; round < 24; round++) for (size_t i = 1; i < chain.n; i++) {
        size_t j = chain.p[i];
        V3 e = member_at(f, pose, end).t;
        Trs g = member_at(f, pose, j);
        if (len(sub(e, to)) < 1e-4f) return;
        Quat q = quat_slerp(STILL, quat_between(sub(e, g.t), sub(to, g.t)), 0.6f);
        AT(pose, j).r = quat_norm(quat_mul(quat_inv(member_above(f, pose, j)), quat_mul(q, g.r)));
    }
}
void member_turned(const Figure *f, Pose pose, size_t j, Quat to, float by) {
    Trs g = member_at(f, pose, j);
    AT(pose, j).r = quat_norm(quat_mul(quat_inv(member_above(f, pose, j)), quat_slerp(g.r, to, by)));
}
void member_give(Pose rest, Pose p, size_t j, Quat q) { Quat r = AT(rest, j).r; AT(p, j).r = quat_norm(quat_mul(AT(p, j).r, quat_mul(quat_inv(r), quat_mul(q, r)))); }

void member_hinged(const Figure *f, Pose rest, Pose o, const size_t arm[3], V3 thumb, V3 pole) {
    Trs g[3];
    for (int i = 0; i < 3; i++) g[i] = member_at(f, o, arm[i]);
    V3 a = g[0].t, b = g[1].t, c = g[2].t, hinge = cross(sub(c, a), sub(pole, a));
    Quat hand = g[2].r;
    if (len(hinge) < 1e-6f * len(sub(pole, a))) return;
    hinge = unit(hinge);
    for (int j = 0; j < 2; j++) {
        V3 now = unit(sub(g[j + 1].t, g[j].t)), was = unit(sub(AT(rest, arm[j + 1]).t, AT(rest, arm[j]).t));
        Quat q = quat_between(was, now);
        V3 u = quat_turn(q, flat_on(thumb, was)), v = flat_on(cross(now, hinge), now);
        if (len(u) < 1e-3f || len(v) < 1e-3f) return;
        u = unit(u);
        v = unit(v);
        member_turned(f, o, arm[j], quat_norm(quat_mul(quat_mul(quat_axis(now, atan2f(dot(cross(u, v), now), dot(u, v))), q), AT(rest, arm[j]).r)), 1.f);
    }
    Quat fore = member_at(f, o, arm[1]).r;
    // How the hand is turned past where the forearm alone would have it, about the forearm's line.
    Quat r = quat_norm(quat_mul(quat_inv(quat_norm(quat_mul(fore, quat_inv(AT(rest, arm[1]).r)))), quat_norm(quat_mul(hand, quat_inv(AT(rest, arm[2]).r)))));
    float t = 2.f * atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), unit(sub(AT(rest, arm[2]).t, AT(rest, arm[1]).t))), r.c[3]);
    t = remf(t + PIf, TAUf) - PIf;
    // As it is up to two thirds of a half turn, and from there back to none at the half: that one has two ways back.
    float far = fabsf(t), most = PIf * 2.f / 3.f;
    if (!(far <= most)) t = signf(t) * most * mostf(PIf - far, 0.f) / (PIf - most);
    member_turned(f, o, arm[1], quat_norm(quat_mul(quat_axis(unit(sub(c, b)), t * 0.5f), fore)), 1.f);
    member_turned(f, o, arm[2], hand, 1.f);
}
bool member_knee_back(const size_t limb[3], Pose rest) {
    V3 up = AT(rest, limb[0]).t, l = unit(sub(AT(rest, limb[2]).t, up)), knee = sub(AT(rest, limb[1]).t, up);
    return sub(knee, mul(l, dot(knee, l))).c[1] > 0.005f;
}

// ---- told
void member_tell(Mem *m, JsonPairs *o, const char *key, Json is) { PUSH(m, *o, (JsonPair){key, strlen(key), is}); }
static Json number(Mem *m, const char *t, size_t n) {
    Bytes b = {0};
    SIZED(m, b, n);
    copy(b.p, t, n);
    return (Json){.kind = JSON_NUMBER, .n = n, .text = (const char *)b.p};
}
Json member_real(Mem *m, double x) {
    char t[REAL_ROOM];
    if (!isfinite(x)) return (Json){.kind = JSON_NULL};
    return number(m, t, real_text(x, t));
}
Json member_real32(Mem *m, float x) {
    char t[REAL_ROOM];
    if (!isfinite(x)) return (Json){.kind = JSON_NULL};
    return number(m, t, real32_text(x, t));
}
Json member_whole(Mem *m, uint64_t x) { const char *t = rig_words(m, "%llu", (unsigned long long)x); return number(m, t, strlen(t)); }
void member_did(Mem *m, Clip *c, const char *what, Json is) {
    JsonPairs o = {0};
    member_tell(m, &o, what, is);
    ADDED(m, c->did, limb_object(o));
}

// ---- names and places
bool member_has(const char *name, const char *word) {
    for (; ; name++) {
        size_t i = 0;
        while (word[i] && (name[i] >= 'A' && name[i] <= 'Z' ? name[i] + 32 : name[i]) == word[i]) i++;
        if (!word[i]) return true;
        if (!*name) return false;
    }
}
bool member_has_any(const char *name, const char *const *words, size_t n) { for (size_t i = 0; i < n; i++) if (member_has(name, words[i])) return true; return false; }
const Ids *member_layer(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
bool member_place(Mem *m, const Figure *f, Pose g, Pose rest, const char *what, NearAsk near, V3 *out, const char **why) {
    const char *up = strchr(what, '^'), *off = strchr(what, '+');
    V3 v;
    if (up) {
        if (!member_place(m, f, g, rest, rig_words(m, "%.*s", (int)(up - what), what), near, out, why)) return false;
        if (!rig_upright(up + 1, &v)) { *why = rig_words(m, "%s: after ^ go three numbers, in metres", what); return false; }
        *out = add(*out, v);
        return true;
    }
    const char *bone = off ? rig_words(m, "%.*s", (int)(off - what), what) : what;
    size_t j = rig_joint(f, bone), many = 0;
    if (j == NO_BONE) {
        Words all = {0};
        for (size_t i = 0; i < f->joints.n; i++) PUSH(m, all, f->joints.p[i].name);
        const char *is = near.near ? near.near(near.of, bone, all.p, all.n) : NULL;
        *why = rig_words(m, "no bone named %s%s%s%s", bone, is ? "; did you mean " : "", is ? is : "", is ? "?" : "");
        return false;
    }
    if (!off) { *out = AT(g, j).t; return true; }
    // What is no number is passed over, and three are left or it is no place.
    for (off++; ; off++) {
        size_t n = strcspn(off, ",");
        float x;
        if (rig_number(off, n, &x)) { if (many < 3) v.c[many] = x; many++; }
        off += n;
        if (!*off) break;
    }
    if (many != 3) { *why = rig_words(m, "%s: after + go three numbers, in metres", what); return false; }
    *out = trs_point(&AT(g, j), quat_turn(quat_inv(AT(rest, j).r), v));
    return true;
}
bool member_target(Mem *m, const Figure *f, Pose rest, Pose pose, RRealSpots keys, double t, NearAsk near, V3 *out, const char **why) {
    Pose g = rig_where(m, f, pose);
    Keys at = {0};
    for (size_t i = 0; i < keys.n; i++) {
        const RSpot *s = &keys.p[i].b;
        V3 p;
        if (s->is == SPOT_AT) p = v3((float)s->at.c[0], (float)s->at.c[1], (float)s->at.c[2]);
        else if (!member_place(m, f, g, rest, member_text(m, s->on), near, &p, why)) return false;
        PUSH(m, at, (Key){keys.p[i].a, EASE_SMOOTH, {p.c[0], p.c[1], p.c[2]}});
    }
    *out = limb_along3(at, t, -1.);
    return true;
}
