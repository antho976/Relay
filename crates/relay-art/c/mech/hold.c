// What follows of itself in a robot's clips, whatever moved the rest: a ram's two halves lie along the line between their ends, and a hose
// hangs between its two with the length it has. src/mech/hold.rs and what src/mech/mod.rs asks of a figure, in C.
#include "insect/insect.h"
#include "mech/kit.h"

typedef struct { size_t a, b; } Ram;
LIST(Ram, Rams);
/// Which way it leaves either end, how long it is and where its bones would be by that alone.
typedef struct { size_t links[KIT_LINKS]; V3 ways[2]; float long_; V3s line; } Hose;
LIST(Hose, Hoses);
/// The pairs and the hoses of a skeleton, and how they are at rest.
typedef struct { const Joints *j; Pose rest; Rams rams; Hoses hoses; } Held;

static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static bool any_of(const char *s, const char *const *with, size_t n) { for (size_t i = 0; i < n; i++) if (starts(s, with[i])) return true; return false; }
static size_t found(const Joints *j, const char *n) { for (size_t i = 0; i < j->n; i++) if (!strcmp(j->p[i].name, n)) return i; return NO_BONE; }
static V3 leaving(V3 a, V3 b, V3 c) { return unit(sub(sub(mul(b, 4.f), mul(a, 3.f)), c)); }
static float chords(const V3 *p) { float far = -0.f; for (size_t i = 1; i < KIT_LINKS; i++) far += len(sub(p[i], p[i - 1])); return far; }

static Held held_of(Mem *m, const Figure *f) {
    const Joints *j = &f->joints; Held h = {.j = j, .rest = rig_stands(m, f)}; enum { M = KIT_LINKS };
    for (size_t i = 0; i < j->n; i++) {
        const char *n = j->p[i].name; if (!starts(n, "piston_")) continue;
        n += 7; size_t l = strlen(n), k = NO_BONE; const char *other;
        if (l >= 2 && !strcmp(n + l - 2, "_a")) other = rig_words(m, "piston_%.*s_b", (int)(l - 2), n);
        else {
            for (size_t q = 0; q + 3 <= l; q++) if (!strncmp(n + q, "_a_", 3)) k = q;
            if (k == NO_BONE) continue;
            other = rig_words(m, "piston_%.*s_b_%s", (int)k, n, n + k + 3);
        }
        k = found(j, other);
        if (k != NO_BONE) PUSH(m, h.rams, ((Ram){i, k}));
    }
    for (size_t i = 0; i < j->n; i++) {
        uint32_t n, which; if (!chassis_hosed(j->p[i].name, &n, &which) || which != 1) continue;
        Hose o; bool all = true; V3 p[M];
        for (uint32_t k = 0; k < M; k++) { o.links[k] = found(j, rig_words(m, "hose_%u_%u", n, k + 1)); all = all && o.links[k] != NO_BONE; }
        if (!all) continue;
        for (int k = 0; k < M; k++) p[k] = AT(h.rest, o.links[k]).t;
        o.ways[0] = leaving(p[0], p[1], p[2]); o.ways[1] = leaving(p[M - 1], p[M - 2], p[M - 3]); o.long_ = chords(p);
        // The ways and the length that lay it where its bones are.
        for (int r = 0; r < 24; r++) {
            V3s l = chassis_bow(m, p[0], o.ways[0], p[M - 1], o.ways[1], o.long_, M); if (l.n < M) give_up("a hose of too few places");
            o.ways[0] = unit(add(o.ways[0], sub(unit(sub(p[1], p[0])), unit(sub(l.p[1], l.p[0])))));
            o.ways[1] = unit(add(o.ways[1], sub(unit(sub(p[M - 2], p[M - 1])), unit(sub(l.p[M - 2], l.p[M - 1])))));
            o.long_ *= chords(p) / chords(l.p);
        }
        o.line = chassis_bow(m, p[0], o.ways[0], p[M - 1], o.ways[1], o.long_, M); if (o.line.n < M) give_up("a hose of too few places");
        PUSH(m, h.hoses, o);
    }
    return h;
}

static V3 way(const V3 *l, size_t i) { return unit(sub(l[least_of(i + 1, KIT_LINKS - 1)], l[i ? i - 1 : 0])); }
static void along(const V3 *l, Quat out[KIT_LINKS]) { Quat q = STILL; for (size_t i = 0; i < KIT_LINKS; i++) { if (i) q = quat_norm(quat_mul(quat_between(way(l, i - 1), way(l, i)), q)); out[i] = q; } }
/// A pose with all of them laid as they must be.
static void lay(Mem *m, const Held *h, Pose p) {
    Pose g = {0}; rig_globals(m, h->j, p, &g); const Joints *j = h->j; enum { M = KIT_LINKS };
    for (size_t k = 0; k < h->rams.n; k++) for (int turn = 0; turn < 2; turn++) {
        size_t i = turn ? h->rams.p[k].b : h->rams.p[k].a, o = turn ? h->rams.p[k].a : h->rams.p[k].b, up = j->p[i].parent; V3 was = sub(h->rest.p[o].t, h->rest.p[i].t), now = sub(g.p[o].t, g.p[i].t);
        if (up == NO_BONE || !(len(was) > 1e-6f) || !(len(now) > 1e-6f)) continue;
        // As it would stand with its bone, then the shortest way round to the other end.
        Trs own = trs_then(&g.p[up], &j->p[i].rest); Quat carried = quat_norm(quat_mul(own.r, quat_inv(h->rest.p[i].r)));
        own.r = quat_norm(quat_mul(quat_between(unit(quat_turn(carried, was)), unit(now)), own.r));
        p.p[i] = trs_from(&own, &g.p[up]);
    }
    for (size_t k = 0; k < h->hoses.n; k++) {
        const Hose *s = &h->hoses.p[k]; Trs on[2]; Quat by[2], was[M], now[M];
        // Its first and last bone go with what they are on.
        for (int e = 0; e < 2; e++) { size_t b = s->links[e ? M - 1 : 0], u = j->p[b].parent; on[e] = u == NO_BONE ? j->p[b].rest : trs_then(&g.p[u], &j->p[b].rest); by[e] = quat_norm(quat_mul(on[e].r, quat_inv(h->rest.p[b].r))); }
        V3s line = chassis_bow(m, on[0].t, quat_turn(by[0], s->ways[0]), on[1].t, quat_turn(by[1], s->ways[1]), s->long_, M); if (line.n < M) give_up("a hose of too few places");
        // How it is turned at each bone: carried along it from its first end, as it is at rest and as it is now, with what is left to its
        // other end's own turn shared out about it.
        along(s->line.p, was); along(line.p, now);
        Quat start = quat_norm(quat_mul(quat_between(quat_turn(by[0], way(s->line.p, 0)), way(line.p, 0)), by[0]));
#define CARRIED(i) quat_norm(quat_mul(now[i], quat_mul(start, quat_inv(was[i]))))
        V3 axis = way(line.p, M - 1); Quat left = quat_norm(quat_mul(by[1], quat_inv(CARRIED(M - 1))));
        float twist = 2.f * atan2f(left.c[0] * X(axis) + left.c[1] * Y(axis) + left.c[2] * Z(axis), left.c[3]); twist = twist - roundf(twist / FTAU) * FTAU;
        for (size_t i = 0; i < M; i++) {
            size_t b = s->links[i], u = j->p[b].parent; Trs to = i == M - 1 ? on[1] : on[0];
            if (i && i < M - 1) { Quat q = quat_norm(quat_mul(quat_axis(way(line.p, i), twist * (float)i / (float)(M - 1)), CARRIED(i))); to.t = add(line.p[i], quat_turn(q, sub(h->rest.p[b].t, s->line.p[i]))); to.r = quat_norm(quat_mul(q, h->rest.p[b].r)); }
            p.p[b] = u == NO_BONE ? to : trs_from(&to, &g.p[u]);
            g.p[b] = to;
        }
#undef CARRIED
    }
}

static bool lights(const Figure *f) { for (size_t i = 0; i < f->joints.n; i++) if (starts(f->joints.p[i].name, "light_")) return true; return false; }
void mech_rams(Mem *m, const Figure *f, Clip *c) {
    static const char *const AWAY[] = {"light_", "barrel", "hose_", "missile_"};
    if (!lights(f)) { insect_borne(m, f, c); return; }
    // What slides on purpose, a barrel, a hose or a light drawn in, is not a bone pulled off its length.
    Ats away = AGAIN(c->roam.away);
    for (size_t i = 0; i < f->joints.n; i++) if (any_of(f->joints.p[i].name, AWAY, COUNT(AWAY))) PUSH(m, away, i);
    c->roam.away = away;
    Held h = held_of(m, f);
    for (size_t i = 0; i < c->frames.n; i++) lay(m, &h, c->frames.p[i]);
}

/// Whether robot() made it, or insect(): the ones whose every part is stiff on its bone.
static bool stiff(const Figure *f) { return lights(f) || (rig_joint(f, "trunk") != NO_BONE && rig_joint(f, "coxa_2_l") != NO_BONE && rig_joint(f, "femur_3_r") != NO_BONE); }

MechBoxes mech_boxes(Mem *m, const Figure *f) {
    static const char *const OTHERS[] = {"piston_", "light_", "aerial_", "hose_", "missile_"};
    Pose rest = rig_stands(m, f); V3s lo = {0}, hi = {0}; MechBoxes out = {0}; float big = 3.40282347e+38f, size = 1.f; size_t n = f->joints.n; V3 a = v3(big, big, big), b = v3(-big, -big, -big);
    for (size_t j = 0; j < n; j++) { PUSH(m, lo, a); PUSH(m, hi, b); }
    for (size_t i = 0; i < least_of(f->mesh.at.n, f->skin.n); i++) {
        V3 p = f->mesh.at.p[i]; Share h = f->skin.p[i].c[0]; if (!(h.by > 0.99f)) continue;
        // A ram, a light: what they hang on has them in its own.
        size_t j = h.bone;
        while (j != NO_BONE && any_of(AT(f->joints, j).name, OTHERS, COUNT(OTHERS))) j = starts(f->joints.p[j].name, "piston_") ? NO_BONE : f->joints.p[j].parent;
        if (j >= n) continue;
        for (int k = 0; k < 3; k++) { float x = p.c[k] - rest.p[j].t.c[k]; lo.p[j].c[k] = leastf(lo.p[j].c[k], x); hi.p[j].c[k] = mostf(hi.p[j].c[k], x); }
    }
    for (size_t i = 0; i < f->mesh.at.n; i++) for (int k = 0; k < 3; k++) { a.c[k] = leastf(a.c[k], f->mesh.at.p[i].c[k]); b.c[k] = mostf(b.c[k], f->mesh.at.p[i].c[k]); }
    if (f->mesh.at.n) size = len(sub(b, a));
    for (size_t j = 0; j < n; j++) if (X(lo.p[j]) < X(hi.p[j]) && len(sub(hi.p[j], lo.p[j])) > size * 0.035f) PUSH(m, out, ((MechBox){f->joints.p[j].name, mul(add(lo.p[j], hi.p[j]), 0.5f), mul(sub(hi.p[j], lo.p[j]), 0.5f)}));
    return out;
}
void mech_collision(Mem *m, const Figure *f, JsonOut *o) {
    if (!stiff(f)) { json_word(o, "null"); return; }
    MechBoxes all = mech_boxes(m, f);
    json_open(o, '[');
    for (size_t i = 0; i < all.n; i++) {
        const MechBox *b = &all.p[i]; json_open(o, '{'); json_key(o, "bone"); json_say(o, b->bone);
        for (int half = 0; half < 2; half++) { json_key(o, half ? "half" : "at"); json_open(o, '['); for (int k = 0; k < 3; k++) json_real32(o, (half ? b->half : b->at).c[k]); json_close(o, ']'); }
        json_close(o, '}');
    }
    json_close(o, ']');
}
