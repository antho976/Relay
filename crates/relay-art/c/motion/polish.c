#include <float.h>
#include "motion/move.h"

/// From 0 to 1, slow at both ends, and no further.
static double ease(double x) { return soft01(clamp01(x)); }
/// A turn as an arrow along its axis, as long as it turns.
static V3 arrow(Quat q) {
    if (q.c[3] < 0.f) for (int k = 0; k < 4; k++) q.c[k] = -q.c[k];
    V3 v = v3(q.c[0], q.c[1], q.c[2]);
    float l = len(v);
    return l < 1e-7f ? mul(v, 2.f) : mul(v, 2.f * atan2f(l, q.c[3]) / l);
}
static Quat unarrow(V3 v) { float l = len(v); return l < 1e-8f ? STILL : quat_axis(v, l); }

/// All that the ways below are asked about: the figure, its bones' plain names, the clip as it was given.
typedef struct {
    Mem *m;                     // for as long as one thing is done
    const Figure *f; Words plain; const RPolish *p; const PolishHelp *help;
    Clip given; Pose rest; float scale;
} Making;

/// How much of an op there is at a frame: whole between its ends and faded in inside them; whole at either end of the clip.
static float window(const RPolish *p, const Clip *c, size_t i) {
    double t = (double)i / (double)c->fps, whole_ = (double)clip_length(c), z = p->end.is ? p->end.v : whole_;
    if (t < p->start - 1e-6 || t > z + 1e-6) return 0.f;
    double a = p->start <= 1e-6 ? 1. : ease((t - p->start) / most(p->fade, 1e-3)), b = z >= whole_ - 1e-6 ? 1. : ease((z - t) / most(p->fade, 1e-3));
    return (float)clamp01(least(a, b));
}
/// How far into a clip that is played once a frame is from either end: nothing there, so it still joins its neighbours.
static float calm(const Clip *c, size_t i, float seconds) {
    if (c->looped) return 1.f;
    float t = (float)i / c->fps;
    return (float)ease((double)(leastf(t, clip_length(c) - t) / mostf(seconds, 1e-3f)));
}
/// Frames round one, by how near they are, over a loop's end or held at a clip's.
typedef struct { int64_t r; float sigma; int64_t n; bool looped; } Round;
static Round round_of(const Clip *c, float sigma) {
    int64_t r = whole((double)ceilf(3.f * sigma));
    return (Round){r < 1 ? 1 : r > 240 ? 240 : r, sigma, (int64_t)c->frames.n, c->looped && c->frames.n > 2};
}
static size_t round_at(const Round *o, size_t i, int64_t k) { int64_t j = (int64_t)i + k, last = o->n - 1; return (size_t)(o->looped ? remi(j, last) : j < 0 ? 0 : j > last ? last : j); }
static float round_by(const Round *o, int64_t k) { float u = (float)k / o->sigma; return expf(-0.5f * (u * u)); }
/// A joint's turn and place averaged over the time round a frame.
static Trs smooth(const Clip *c, size_t j, size_t i, float sigma) {
    Trs at = AT(c->frames.p[i], j);
    Round o = round_of(c, sigma);
    float r[4] = {0.f, 0.f, 0.f, 0.f}, all = 0.f;
    V3 t = v3(0.f, 0.f, 0.f);
    for (int64_t k = -o.r; k <= o.r; k++) {
        Trs p = AT(c->frames.p[round_at(&o, i, k)], j);
        float w = round_by(&o, k), same = -0.f;
        for (int q = 0; q < 4; q++) same += p.r.c[q] * at.r.c[q];
        same = same < 0.f ? -w : w;
        for (int q = 0; q < 4; q++) r[q] += p.r.c[q] * same;
        t = add(t, mul(p.t, w));
        all += w;
    }
    return (Trs){mul(t, 1.f / all), quat_norm((Quat){{r[0], r[1], r[2], r[3]}}), at.s};
}

static bool is_any(const Making *k, size_t j, const char *const *all, size_t n) {
    const char *own = AT(k->plain, j);
    if (strstr(own, "ik")) return false;
    for (size_t i = 0; i < n; i++) if (starts_with(own, all[i])) return true;
    return false;
}
#define IS(k, j, ...) is_any((k), (j), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static size_t named(Making *k, Text name, const char **why) {
    const char *n = member_text(k->m, name);
    size_t j = rig_joint(k->f, n);
    if (j != NO_BONE) return j;
    Words all = {0};
    for (size_t i = 0; i < k->f->joints.n; i++) PUSH(k->m, all, k->f->joints.p[i].name);
    const char *is = k->help->near.near ? k->help->near.near(k->help->near.of, n, all.p, all.n) : NULL;
    *why = rig_words(k->m, "no bone named %s%s%s%s", n, is ? "; did you mean " : "", is ? is : "", is ? "?" : "");
    return NO_BONE;
}
static bool all_named(Making *k, Ats *out, const char **why) {
    for (size_t i = 0; i < k->p->bones.n; i++) { size_t j = named(k, k->p->bones.p[i], why); if (j == NO_BONE) return false; PUSH(k->m, *out, j); }
    return true;
}
/// Legs of two joints and the foot.
typedef struct { size_t c[3]; } Limb3;
LIST(Limb3, Limb3s);
static Limb3s legs_of(Mem *m, const Figure *f) {
    Limb3s o = {0};
    Ats feet = motion_feet(m, f);
    for (size_t i = 0; i < feet.n; i++) { Limb3 l; if (member_of(f, feet.p[i], l.c)) PUSH(m, o, l); }
    return o;
}

// ---- how it moves
/// Every joint down an arm, the neck and a tail a little later than the one before it, and a little past its mark.
typedef struct { const Making *k; Ats which; const uint32_t *deep; float size; Quats out; } Trailing;
static void trail(void *of, size_t from, size_t to) {
    Trailing *o = of;
    const Clip *c = &o->k->given;
    size_t n = c->frames.n;
    enum { STEPS = 8 };
    float dt = 1.f / c->fps / (float)STEPS, loose = 0.55f;
    // As a joint is moved by the one above, what trails is its own turn: each a weight on a spring to where the clip has it.
    for (size_t q = from; q < to; q++) {
        size_t j = AT(o->which, q);
        Quat *out = SPAN(o->out, q * n, n), x = AT(c->frames.p[0], j).r;
        uint32_t deep = o->deep[j] < 5 ? o->deep[j] : 5;
        float late = mostf(0.028f * (float)deep * (float)o->k->p->much * o->size, 1e-3f), w = leastf(2.f * loose / late, 0.7f / dt);
        V3 v = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < n; i++) out[i] = x;
        for (int round = 0; round < (c->looped ? 3 : 1); round++) {
            for (size_t i = 1; i < n; i++) {
                for (int s = 0; s < STEPS; s++) {
                    Quat aim = quat_slerp(c->frames.p[i - 1].p[j].r, c->frames.p[i].p[j].r, (float)(s + 1) / (float)STEPS);
                    V3 off = arrow(quat_mul(aim, quat_inv(x)));
                    v = add(v, mul(sub(mul(off, w * w), mul(v, 2.f * loose * w)), dt));
                    x = quat_norm(quat_mul(unarrow(mul(v, dt)), x));
                }
                out[i] = x;
            }
            if (c->looped && round > 0) out[0] = x;
        }
    }
}
static bool has_tail(const char *name) {
    for (; *name; name++) { int i = 0; while (i < 4 && (name[i] | 32) == "tail"[i] && ((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= 'A' && name[i] <= 'Z'))) i++; if (i == 4) return true; }
    return false;
}
static bool overlap(Making *k, Clip *c, const char **why) {
    const Figure *f = k->f;
    Ats tops = {0};
    if (!k->p->bones.n) {
        for (size_t j = 0; j < f->joints.n; j++) {
            size_t up = f->joints.p[j].parent;
            if (IS(k, j, "upperarm", "neck_01", "ear", "tail_01") || (has_tail(f->joints.p[j].name) && (up == NO_BONE || !has_tail(AT(f->joints, up).name)))) PUSH(k->m, tops, j);
        }
    } else if (!all_named(k, &tops, why)) return false;
    if (!tops.n) { *why = "overlap() finds no arms, neck or tail: name the bones its chains begin at"; return false; }
    // How far down its chain each joint is.
    Ids deep = {0};
    Trailing t = {.k = k, .size = sqrtf(mostf(k->scale, 0.05f))};
    for (size_t j = 0; j < f->joints.n; j++) {
        size_t up = f->joints.p[j].parent;
        uint32_t d = up == NO_BONE || !AT(deep, up) ? 0 : AT(deep, up) + 1;
        for (size_t i = 0; i < tops.n; i++) if (tops.p[i] == j) d = 1;
        if (IS(k, j, "ik_", "eye", "jaw")) d = 0;
        PUSH(k->m, deep, d);
        if (d) PUSH(k->m, t.which, j);
    }
    size_t n = c->frames.n;
    t.deep = deep.p;
    SIZED(k->m, t.out, t.which.n * n);
    share(t.which.n, 1, k->help->threads, trail, &t);
    for (size_t i = 0; i < n; i++) {
        // It is where it was told to be at the end: the last of it is caught up.
        float left = (float)(n - 1 - i) / c->fps, by = window(k->p, c, i) * (c->looped ? 1.f : (float)ease((double)(left / (0.10f * t.size))));
        for (size_t q = 0; q < t.which.n; q++) { size_t j = t.which.p[q]; c->frames.p[i].p[j].r = quat_slerp(k->given.frames.p[i].p[j].r, AT(t.out, q * n + i), by); }
    }
    return true;
}

/// A hand's way through the air without its kinks: short turns back are rounded, a blow's end is not.
static bool arcs(Making *k, Clip *c, const char **why) {
    const Figure *f = k->f;
    Mem *m = k->m;
    Ats ends = {0};
    if (!k->p->bones.n) { for (size_t j = 0; j < f->joints.n; j++) if (IS(k, j, "hand_l", "hand_r")) PUSH(m, ends, j); }
    else if (!all_named(k, &ends, why)) return false;
    size_t n = c->frames.n, from = 0;
    float sigma = mostf(0.045f * (float)k->p->much * c->fps, 0.3f);
    Round o = round_of(c, sigma);
    // Seen from the trunk that carries it, or a walk's own way would be smoothed too.
    for (size_t j = 0; j < f->joints.n; j++) if (IS(k, j, "spine_03", "spine_02", "spine")) { from = j; break; }
    for (size_t e = 0; e < ends.n; e++) {
        size_t j = ends.p[e], limb[3];
        if (!member_of(f, j, limb)) { *why = rig_words(m, "%s needs two bones above it for arcs()", f->joints.p[j].name); return false; }
        V3s own = {0};
        Pose at = {0}, trunk = {0};
        for (size_t i = 0; i < n; i++) {
            Trs a = member_at(f, k->given.frames.p[i], j), b = member_at(f, k->given.frames.p[i], from);
            PUSH(m, at, a);
            PUSH(m, trunk, b);
            PUSH(m, own, trs_from(&a, &b).t);
        }
        for (size_t i = 0; i < n; i++) {
            float t = (float)i / c->fps, hit = 1.f, all = 0.f;
            for (size_t q = 0; q < c->events.n; q++) {
                const char *w = c->events.p[q].name;
                if (!strcmp(w, "hit") || !strcmp(w, "release") || !strcmp(w, "grab") || !strcmp(w, "clap")) hit = leastf(hit, (float)ease((double)(fabsf(t - c->events.p[q].t) / 0.12f)));
            }
            float by = window(k->p, c, i) * calm(c, i, 0.15f) * hit;
            if (by <= 0.f) continue;
            V3 s = v3(0.f, 0.f, 0.f);
            for (int64_t q = -o.r; q <= o.r; q++) { float w = round_by(&o, q); s = add(s, mul(own.p[round_at(&o, i, q)], w)); all += w; }
            V3 to = trs_point(&trunk.p[i], lerp(own.p[i], mul(s, 1.f / all), by));
            member_bend(f, c->frames.p[i], limb, to, NULL, 1.f, 0.f);
            member_turned(f, c->frames.p[i], j, at.p[i].r, 1.f);
        }
    }
    return true;
}

/// Each pose further from what is round it in time: further back before, further past after, bigger where it is big. Feet stay.
typedef struct { Making *k; Clip *c; Flags on; Limb3s legs; float sigma, more; } Pushing;
static void push_on(void *of, size_t from, size_t to) {
    const Pushing *o = of;
    const Making *k = o->k;
    const Figure *f = k->f;
    Mem own, *m = &own;
    mem_open(m);
    Pose was = {0};
    for (size_t i = from; i < to; i++) {
        float all = o->more * window(k->p, &k->given, i) * calm(&k->given, i, 0.12f);
        if (all == 0.f) continue;
        Pose p = o->c->frames.p[i];
        rig_globals(m, &f->joints, p, &was);
        for (size_t j = 0; j < p.n; j++) {
            if (!AT(o->on, j)) continue;
            Trs s = smooth(&k->given, j, i, o->sigma);
            V3 d = arrow(quat_mul(p.p[j].r, quat_inv(s.r)));
            // No joint goes more than so much further, and one that carries others less.
            float most_ = IS(k, j, "pelvis", "hips", "spine") ? 0.10f : IS(k, j, "neck", "head", "clavicle") ? 0.14f : 0.38f, by = all, hinge = 1.f;
            // An arm that is straight goes no straighter: past that its elbow would turn over.
            if (IS(k, j, "lowerarm", "forearm")) {
                V3 at = was.p[j].t, up = f->joints.p[j].parent == NO_BONE ? at : AT(was, f->joints.p[j].parent).t, hand = at;
                for (size_t q = 0; q < p.n; q++) if (f->joints.p[q].parent == j && IS(k, q, "hand", "forefoot")) { hand = was.p[q].t; break; }
                hinge = leastf(to_degrees(acosf(withinf(dot(unit(sub(at, up)), unit(sub(hand, at))), -1.f, 1.f))) / 30.f, 1.f);
            }
            by = by * hinge;
            float l = len(d) * fabsf(by);
            d = mul(d, by * (l > most_ ? most_ / l : 1.f));
            p.p[j].r = quat_norm(quat_mul(unarrow(d), p.p[j].r));
            V3 t = sub(p.p[j].t, s.t);
            if (len(t) > 1e-5f) p.p[j].t = add(p.p[j].t, mul(t, by));
        }
        // The legs brought back to feet as they were in the world.
        for (size_t q = 0; q < o->legs.n; q++) {
            const size_t *l = o->legs.p[q].c;
            member_bend(f, p, l, AT(was, l[2]).t, NULL, 1.f, 0.f);
            member_turned(f, p, l[2], AT(was, l[2]).r, 1.f);
        }
    }
    mem_close(m);
}
static bool exaggerate(Making *k, Clip *c, const char **why) {
    const Figure *f = k->f;
    Mem *m = k->m;
    Ats tops = {0};
    if (!all_named(k, &tops, why)) return false;
    Pushing o = {.k = k, .c = c, .legs = legs_of(m, f), .sigma = 0.24f * sqrtf(mostf(k->scale, 0.05f)) * c->fps, .more = (float)k->p->much - 1.f};
    for (size_t j = 0; j < f->joints.n; j++) {
        bool on = !k->p->bones.n && f->joints.p[j].parent != NO_BONE && !IS(k, j, "ik_", "root");
        for (size_t i = 0; i < tops.n; i++) on |= rig_under(f, j, tops.p[i]);
        for (size_t i = 0; i < o.legs.n; i++) on &= !rig_under(f, j, o.legs.p[i].c[0]);
        PUSH(m, o.on, on);
    }
    share(c->frames.n, 1, k->help->threads, push_on, &o);
    // What goes further does not go through itself.
    bool both = false;
    for (size_t i = 0; i < f->holds.n; i++) both |= f->holds.p[i]->has_on && f->holds.p[i]->follows;
    clear_hands(m, f, c->frames, c->fps, c->looped, (bool[2]){both, both}, false, (MuchAsk){0}, k->help->threads);
    return true;
}

/// Breath and small drift where a body holds still, and none where it moves. From the hips up: its feet stand as they stood.
static void alive(Making *k, Clip *c) {
    const Figure *f = k->f;
    Mem *m = k->m;
    size_t n = c->frames.n, spine = 0;
    double long_ = (double)clip_length(c), slow = (double)sqrtf(mostf(k->scale, 0.05f));
    Ats body = {0};
    Flags kind = {0};
    // The spine, the neck and head, what carries the arms, and those.
    for (int q = 0; q < 4; q++) for (size_t j = 0; j < f->joints.n; j++) {
        if (!(q == 0 ? IS(k, j, "spine") : q == 1 ? IS(k, j, "neck", "head") : q == 2 ? IS(k, j, "clavicle", "scapula") : IS(k, j, "upperarm", "lowerarm"))) continue;
        PUSH(m, body, j);
        PUSH(m, kind, (uint8_t)q);
        spine += q == 0;
    }
    Floats pace = {0}, still = {0};
    for (size_t i = 0; i < n; i++) {
        size_t a = i + 1 < n ? i : i ? i - 1 : 0, b = i + 1 < n ? i + 1 : i;
        float far = 0.f;
        for (size_t q = 0; q < body.n; q++) far = mostf(far, quat_degrees(quat_mul(quat_inv(c->frames.p[a].p[body.p[q]].r), c->frames.p[b].p[body.p[q]].r)));
        PUSH(m, pace, far * c->fps);
    }
    Round o = round_of(c, 0.12f * c->fps);
    for (size_t i = 0; i < n; i++) {
        float s = 0.f, all = 0.f;
        for (int64_t q = -o.r; q <= o.r; q++) { float w = round_by(&o, q); s += w * clamp01f(1.f - (pace.p[round_at(&o, i, q)] - 6.f) / 40.f); all += w; }
        PUSH(m, still, s / all);
    }
    LIST(Waves, WaveList);
    WaveList waves = {0};
    Chance dice = chance_new(k->p->seed);
    for (size_t i = 0; i < body.n * 3; i++) PUSH(m, waves, chance_waves(&dice, long_, 5.5 * slow, 1.4 * slow));
    double beats = most(round(long_ * 0.24 / slow), 1.);
    static const float SMALL[4] = {0.45f, 0.8f, 0.3f, 0.9f};
    for (size_t i = 0; i < n; i++) {
        float by = (float)k->p->much * still.p[i] * window(k->p, &k->given, i) * calm(&k->given, i, 0.25f);
        if (by <= 0.f) continue;
        double b = fractd((double)i / (double)(n - 1) * (c->looped ? beats : long_ * 0.24 / slow));
        float u = (float)i / (float)(n - 1), breath = (float)(b < 0.4 ? ease(b / 0.4) : 1. - ease((b - 0.4) / 0.6)) * by, up = (float)(spine ? spine : 1);
        Pose p = c->frames.p[i];
        for (size_t q = 0; q < body.n; q++) {
            V3 v;
            for (size_t a = 0; a < 3; a++) v.c[a] = to_radians(chance_wave(&waves.p[q * 3 + a], u) * SMALL[kind.p[q]] * by);
            member_give(k->rest, p, body.p[q], unarrow(v));
        }
        for (size_t q = 0; q < body.n; q++) if (kind.p[q] == 0) member_give(k->rest, p, body.p[q], turn_by(XWAY, -1.3f * breath / up));
        for (size_t q = 0; q < body.n; q++) {
            if (kind.p[q] != 2) continue;
            const char *name = f->joints.p[body.p[q]].name;
            size_t l = strlen(name);
            member_give(k->rest, p, body.p[q], turn_by(YWAY, -1.1f * breath * SIDE_OF(l >= 2 && !strcmp(name + l - 2, "_r"))));
        }
    }
}

// ---- when it moves
typedef struct { AgainAsk at; double from, to, seconds, whole; } Again;
/// When of the new an old time is.
static double when_of(const Again *g, double t) {
    double a = 0., b = g->seconds;
    for (int i = 0; i < 40; i++) { double mid = (a + b) / 2.; if (g->at.at(g->at.of, mid) < t) a = mid; else b = mid; }
    return (a + b) / 2.;
}
static bool again_when(const void *of, const float in[2], float out[2]) {
    const Again *g = of;
    if (!((double)in[1] > g->from && (double)in[0] < g->to)) return false;
    out[0] = (float)when_of(g, (double)in[0]);
    out[1] = (double)in[1] >= g->whole ? (float)g->seconds : (float)when_of(g, (double)in[1]);
    return true;
}
void polish_again(Mem *m, Clip *c, double seconds, AgainAsk at) {
    Clip old = *c;
    size_t n = place(round(seconds * (double)c->fps));
    n = (n < 1 ? 1 : n) + 1;
    double step = seconds / (double)(n - 1), whole_ = (double)clip_length(&old), fps = (double)old.fps;
    Again g = {at, at.at(at.of, 0.), at.at(at.of, seconds), seconds, whole_};
    c->frames = (Poses){0};
    c->before = (Pose){0};
    c->morphs = (FloatsList){0};
    c->free = (Frees){0};
    c->props = (Props){0};
    c->events = (Events){0};
    c->tossed = c->lap = (V2s){0};
    c->physics = NULL;
    Ats from = {0};
    for (size_t i = 0; i < n; i++) {
        double t = at.at(at.of, (double)i * step);
        size_t k = place(most(round(t * fps), 0.));
        PUSH(m, from, k < old.frames.n ? k : old.frames.n - 1);
        Pose p = {0};
        clip_at(m, &old, (float)t, &p);
        PUSH(m, c->frames, p);
        if (old.morphs.n) { size_t q = from.p[i] < old.morphs.n ? from.p[i] : old.morphs.n - 1; Floats v = {0}; SIZED(m, v, old.morphs.p[q].n); copy(v.p, old.morphs.p[q].p, v.n * sizeof(float)); PUSH(m, c->morphs, v); }
    }
    for (size_t k = 0; k < old.free.n; k++) {
        Free o = {.side = old.free.p[k].side};
        for (size_t i = 0; i < n; i++) PUSH(m, o.by, from.p[i] < old.free.p[k].by.n ? old.free.p[k].by.p[from.p[i]] : 0.f);
        PUSH(m, c->free, o);
    }
    for (size_t k = 0; k < old.props.n; k++) {
        Prop o = old.props.p[k];
        Pose was = o.at;
        o.at = (Pose){0};
        for (size_t i = 0; was.n && i < n; i++) PUSH(m, o.at, was.p[from.p[i] < was.n ? from.p[i] : was.n - 1]);
        // How much an arm is led to it is told for each frame too.
        o.led = (PropLeds){0};
        for (size_t q = 0; q < old.props.p[k].led.n; q++) {
            PropLed l = old.props.p[k].led.p[q]; const Floats by = l.by;
            l.by = (Floats){0};
            for (size_t i = 0; i < n; i++) PUSH(m, l.by, from.p[i] < by.n ? by.p[from.p[i]] : 0.f);
            PUSH(m, o.led, l);
        }
        PUSH(m, c->props, o);
    }
    for (size_t k = 0; k < old.events.n; k++) {
        Event e = old.events.p[k];
        if (!((double)e.t >= g.from - 1e-3 && (double)e.t <= g.to + 1e-3)) continue;
        double t = when_of(&g, (double)e.t);
        if (e.long_ >= 0.f) e.long_ = mostf((float)(when_of(&g, least((double)(e.t + e.long_), whole_)) - t), 0.f);
        e.t = (float)t;
        PUSH(m, c->events, e);
    }
    for (size_t k = 0; k < old.tossed.n; k++) {
        V2 w = old.tossed.p[k];
        if ((double)w.c[1] > g.from && (double)w.c[0] < g.to) PUSH(m, c->tossed, (V2){{(float)when_of(&g, (double)w.c[0]), (double)w.c[1] >= whole_ ? w.c[1] : (float)when_of(&g, (double)w.c[1])}});
    }
    // How far it goes in all is so much of what it was as there is of it left.
    float part = whole_ > 0. ? (float)((least(g.to, whole_) - most(g.from, 0.)) / whole_) : 1.f;
    c->roam = roamed_timed(m, &old.roam, (WhenAsk){&g, again_when});
    c->roam.goes = mul(old.roam.goes, part);
    // Cut off before its end it is not where that is.
    if (g.to < whole_ - 0.5 / fps) { c->roam.has_edge = false; if (c->roam.has_stands) c->roam.stands = AT(c->frames.p[n - 1], 0).t.c[2]; }
}

#define CREEP_ 0.08                                     // never quite still
typedef struct { double hit, stop, lost; } Beaten;
static double beaten(const void *of, double u) { const Beaten *b = of; return u <= b->hit ? u : u <= b->hit + b->stop ? b->hit + (u - b->hit) * CREEP_ : u - b->lost; }
/// All of it nearly stops for a moment as a blow lands, and what comes before is held a little longer.
static bool beat(Making *k, Mem *mem, Clip *c, const char **why) {
    const RPolish *p = k->p;
    double hit = p->at.v, whole_ = (double)clip_length(c);
    bool is = p->at.is;
    for (size_t i = 0; !is && i < c->events.n; i++) if (!strcmp(c->events.p[i].name, "hit")) { hit = (double)(c->events.p[i].t + 0.03f); is = true; }
    if (!is) { *why = "beat() needs `at`, the time it lands: this clip has no hit of its own"; return false; }
    if (!(hit >= 0. && hit <= whole_)) { *why = rig_words(k->m, "beat() `at` is %s s and the clip %.2f s long", member_num(k->m, hit), whole_); return false; }
    Beaten b = {hit, p->seconds, p->seconds * (1. - CREEP_)};
    polish_again(mem, c, whole_ + b.lost, (AgainAsk){&b, beaten});
    JsonPairs did = {0};
    member_tell(mem, &did, "at", member_real(mem, limb_near(hit, 100.)));
    member_tell(mem, &did, "stop", member_real(mem, b.stop));
    member_did(mem, c, "beat", limb_object(did));
    return true;
}
typedef struct { double a, z, by; int how; } Slowed;    // how: 0 in, 1 out, 2 both or what else is said
static double slowed_at(const void *of, double u) {
    const Slowed *s = of;
    if (u <= s->a || u >= s->z) return u;
    double long_ = s->z - s->a, x = (u - s->a) / long_, y = s->how == 0 ? x * x : s->how == 1 ? 1. - (1. - x) * (1. - x) : ease(x);
    return s->a + long_ * (x + (y - x) * s->by);
}
/// A stretch of it slow at its start (in), at its end (out) or at both, in the same time.
static void slowed(Making *k, Mem *mem, Clip *c) {
    const RPolish *p = k->p;
    const char *how = p->names.n ? member_text(k->m, p->names.p[0]) : "both";
    double whole_ = (double)clip_length(c), much = clamp01(p->much);
    Slowed s = {p->start, p->end.is ? p->end.v : whole_, strcmp(how, "both") ? 0.65 * much : much, !strcmp(how, "in") ? 0 : !strcmp(how, "out") ? 1 : 2};
    polish_again(mem, c, whole_, (AgainAsk){&s, slowed_at});
}

/// Stands nearly still, is somewhere else in a tenth of a second, and stands again. `at`: when one ends and the next begins; `waits`: for how much of it.
typedef struct { const double *at; const float *waits; size_t n; double much; } Jerked;
static double jerked_at(const void *of, double u) {
    const Jerked *s = of; size_t i = 0;
    while (i + 1 < s->n && u >= s->at[i + 1]) i++;
    if (i + 1 >= s->n || u < s->at[0]) return u;
    const double long_ = s->at[i + 1] - s->at[i], x = (u - s->at[i]) / long_, w = (double)s->waits[i], y = x < w ? x * CREEP_ : w * CREEP_ + (1. - w * CREEP_) * ease((x - w) / (1. - w));
    return u + (s->at[i] + long_ * y - u) * least(s->much, 1.);
}
/// Whether its feet step under it, or it goes somewhere.
static bool it_walks(Making *k, const Clip *c) {
    V3 lo[2] = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(FLT_MAX, FLT_MAX, FLT_MAX)}, hi[2] = {v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}; const Ats feet = motion_feet(k->m, k->f);
    if (!feet.n) return false;
    for (size_t n = 0; n < c->frames.n; n++) {
        const Pose at = rig_where(k->m, k->f, c->frames.p[n]);
        for (int q = 0; q < 2; q++) { V3 p = AT(at, q ? feet.p[0] : AT(k->f->joints, feet.p[0]).parent != NO_BONE && at.n > 1 ? 1 : 0).t; lo[q] = lower(lo[q], p); hi[q] = upper(hi[q], p); }
    }
    const V3 body = sub(hi[0], lo[0]), foot = sub(hi[1], lo[1]);
    const float goes = hypotf(body.c[0], body.c[1]);
    return goes > 0.3f * k->scale || hypotf(foot.c[0], foot.c[1]) > 0.12f * k->scale + 2.f * goes;
}
/// What is not right with a body: it goes by fits and starts, and its head is thrown aside at some of them.
static bool jerked(Making *k, Mem *mem, Clip *c, const char **why) {
    static const struct { const char *bone; float far; } THROWN[] = {{"head", 24.f}, {"neck_01", 9.f}, {"spine_03", 6.f}, {"upperarm_l", 9.f}, {"upperarm_r", 9.f}, {"lowerarm_l", 14.f}, {"lowerarm_r", 14.f}};
    const RPolish *p = k->p; const double whole_ = (double)clip_length(c), z = p->end.is ? least(p->end.v, whole_) : whole_, every = most(p->seconds, 0.05); Chance d = chance_new(p->seed); Reals at = {0}; Floats waits = {0};
    // Stretches of no one length that end with it, so that a loop still closes.
    double t = p->start;
    PUSH(k->m, at, t);
    while (z - t > every * 1.5) { t += every * (double)(0.55f + 0.9f * chance_roll(&d)); PUSH(k->m, at, t); }
    if (z > t) PUSH(k->m, at, z);
    for (size_t i = 0; i + 1 < at.n; i++) { double long_ = at.p[i + 1] - at.p[i], snap = 0.10 + 0.05 * (double)chance_roll(&d); PUSH(k->m, waits, (float)within(1. - snap / long_, 0.2, 0.95)); }
    const Jerked s = {at.p, waits.p, at.n, p->much}; const Clip was = *c; const bool walks = it_walks(k, c);
    polish_again(mem, c, whole_, (AgainAsk){&s, jerked_at});
    if (walks) {
        // A game moves it evenly over the ground, and its feet stand still on that: its hips and legs go on as they went, what they carry does not.
        static const char *const LEGS[] = {"root", "pelvis", "thigh", "scapula"}; Flags legs = {0};
        for (size_t j = 0; j < k->plain.n; j++) {
            const size_t up = k->f->joints.p[j].parent; bool is = up != NO_BONE && up < j && legs.p[up] && strcmp(k->plain.p[up], "pelvis") && strcmp(k->plain.p[up], "root");
            for (size_t q = 0; q < sizeof LEGS / sizeof *LEGS; q++) is |= !strncmp(k->plain.p[j], LEGS[q], strlen(LEGS[q]));
            PUSH(k->m, legs, is);
            for (size_t n = 0; is && n < c->frames.n && n < was.frames.n; n++) AT(c->frames.p[n], j) = AT(was.frames.p[n], j);
        }
        c->events = was.events; c->free = was.free; c->roam = was.roam; c->tossed = was.tossed; c->lap = was.lap;
    }
    Ats bones = {0};
    if (!all_named(k, &bones, why)) return false;
    for (size_t q = 0; q < sizeof THROWN / sizeof *THROWN; q++) for (size_t j = 0; j < k->plain.n; j++) {
        bool asked = !bones.n;
        for (size_t i = 0; i < bones.n; i++) asked |= bones.p[i] == j;
        if (strcmp(k->plain.p[j], THROWN[q].bone) || !asked) continue;
        for (size_t i = 0; i + 1 < at.n; i++) {
            const float turn = chance_roll(&d), nod = chance_roll(&d), lean = chance_roll(&d), is = chance_roll(&d), far = THROWN[q].far * (float)p->much * PIf / 180.f;
            // Now and then only: thrown over in a tenth of a second, and slower back.
            if (is > (q ? 0.35f : 0.6f)) continue;
            const V3 to = mul(v3(0.5f * (nod - 0.35f), lean - 0.5f, turn - 0.5f), 2.f * far);
            const double hit = at.p[i] + (at.p[i + 1] - at.p[i]) * (double)waits.p[i];
            for (size_t n = 0; n < c->frames.n; n++) {
                const double u = ((double)n / (double)c->fps - hit) / 0.10, by = u < 0. ? 0. : u < 1. ? ease(u) : exp(-(u - 1.) * 0.45), last = c->looped ? ease((whole_ - (double)n / (double)c->fps) / 0.12) : 1.;
                if (by * last < 1e-3) continue;
                Trs *b = &AT(c->frames.p[n], j);
                b->r = quat_norm(quat_mul(unarrow(mul(to, (float)(by * last))), b->r));
            }
        }
    }
    JsonPairs did = {0};
    member_tell(mem, &did, "jerks", member_whole(mem, at.n - 1));
    member_did(mem, c, "jerk", limb_object(did));
    return true;
}

// ---- of other clips
static const Clip *earlier(Making *k, const char **why) {
    if (!k->p->names.n || !k->help->earlier.get) { *why = "it needs the name of a clip"; return NULL; }
    return k->help->earlier.get(k->help->earlier.of, k->m, member_text(k->m, k->p->names.p[0]), why);
}
/// A pose of another clip, held over this one.
static bool copied(Making *k, Clip *c, const char **why) {
    const RPolish *p = k->p;
    const Clip *from = earlier(k, why);
    if (!from) return false;
    double at = p->at.is ? p->at.v : 0.;
    if (!(at >= -1e-6 && at <= (double)clip_length(from) + 1e-3)) { *why = rig_words(k->m, "copy() `at` is %s s and %s %.2f s long", member_num(k->m, at), member_text(k->m, p->names.p[0]), (double)clip_length(from)); return false; }
    Pose q = {0};
    Ats tops = {0};
    clip_at(k->m, from, (float)at, &q);
    if (!all_named(k, &tops, why)) return false;
    for (size_t i = 0; i < c->frames.n; i++) {
        float by = window(p, c, i) * (float)p->much;
        if (!(by > 0.f)) continue;
        for (size_t j = 0; j < q.n; j++) {
            bool on = !tops.n;
            for (size_t t = 0; t < tops.n; t++) on |= rig_under(k->f, j, tops.p[t]);
            if (on) { Trs *o = &AT(c->frames.p[i], j); *o = trs_mix(o, &q.p[j], by); }
        }
    }
    return true;
}

/// When in a loop each of two feet lands and leaves, as shares of it, in order from the first landing; none unless each does so once.
static bool beats_of(Mem *m, const Figure *f, const Clip *c, double out[4]) {
    V3 way;
    Stands s = ground_stands(m, f, c, false, &way);
    size_t n = c->frames.n - 1;
    if (s.n != 2 || n < 4) return false;
    double at[2][2];
    for (int k = 0; k < 2; k++) {
        FromTos r = s.p[k].runs;
        size_t a, z;
        // One stand may go over the loop's end.
        if (r.n == 2 && r.p[0].from == 0 && r.p[1].to >= n) { a = r.p[1].from; z = r.p[0].to + n; }
        else if (r.n == 1) { a = r.p[0].from; z = r.p[0].to; }
        else return false;
        at[k][0] = (double)a / (double)n;
        at[k][1] = (double)z / (double)n;
    }
    out[0] = at[0][0];
    out[1] = remd(at[0][1] - out[0], 1.);
    out[2] = remd(at[1][0] - out[0], 1.);
    out[3] = remd(at[1][1] - out[0], 1.);
    return true;
}
/// A share of the new, as one of either: the first landing at 0, the others in between.
static double share_at(const double of[4], const double mean[4], double u) {
    double own[5][2] = {{0., 0.}, {mean[1], of[1]}, {mean[2], of[2]}, {mean[3], of[3]}, {1., 1.}};
    for (int i = 1; i < 5; i++) for (int k = i; k > 0 && rank64(own[k - 1][0]) > rank64(own[k][0]); k--) for (int q = 0; q < 2; q++) { double t = own[k][q]; own[k][q] = own[k - 1][q]; own[k - 1][q] = t; }
    int k = 0;
    while (k < 3 && !(u <= own[k + 1][0])) k++;
    return own[k][1] + (own[k + 1][1] - own[k][1]) * clamp01((u - own[k][0]) / most(own[k + 1][0] - own[k][0], 1e-9));
}
static void in_order(const double of[4], int out[3]) {
    for (int i = 0; i < 3; i++) out[i] = i + 1;
    for (int i = 1; i < 3; i++) for (int k = i; k > 0 && rank64(of[out[k - 1]]) > rank64(of[out[k]]); k--) { int t = out[k]; out[k] = out[k - 1]; out[k - 1] = t; }
}
typedef struct { const Clip *a, *b; Poses out; bool synced; double p[4], q[4], mean[4]; float much; } Blending;
static void blended(void *of, size_t from, size_t to) {
    const Blending *o = of;
    double la = (double)clip_length(o->a), lb = (double)clip_length(o->b);
    Mem own, *m = &own;
    mem_open(m);
    Pose p = {0}, q = {0};
    for (size_t i = from; i < to; i++) {
        double u = (double)i / (double)(o->out.n - 1), ta = u * la, tb = u * lb;
        if (o->synced) {
            // It begins where the first begins.
            double s = remd(u - o->mean[0], 1.);
            ta = remd(o->p[0] + share_at(o->p, o->mean, s), 1.) * la;
            tb = remd(o->q[0] + share_at(o->q, o->mean, s), 1.) * lb;
        }
        clip_at(m, o->a, (float)ta, &p);
        clip_at(m, o->b, (float)tb, &q);
        Pose to_ = o->out.p[i];
        for (size_t j = 0; j < to_.n; j++) to_.p[j] = trs_mix(&AT(p, j), &AT(q, j), o->much);
    }
    mem_close(m);
}
static bool walks(Mem *m, const Figure *f, const Clip *c) {
    V3 way;
    Stands s = ground_stands(m, f, c, false, &way);
    size_t many = 0;
    for (size_t i = 0; i < s.n; i++) { bool is = false; for (size_t k = 0; k < s.p[i].runs.n; k++) is |= s.p[i].runs.p[k].from > 0; many += is; }
    return many >= 2;
}
/// A clip between two of the same figure: their feet brought in step first, then so much of the second.
bool polish_blend(Mem *mem, const Figure *f, const Clip *a, const Clip *b, float much, float fps, bool looped, unsigned threads, Clip *out, const char **why) {
    if (a->frames.n < 2 || b->frames.n < 2) { *why = "blend() needs two clips that move"; return false; }
    Mem own, *m = &own;
    mem_open(m);
    double x = (double)much, long_ = pow((double)clip_length(a), 1. - x) * pow((double)clip_length(b), x);
    size_t n = place(round(long_ * (double)fps));
    n = (n < 2 ? 2 : n) + 1;
    Blending o = {.a = a, .b = b, .much = much};
    if (a->looped && b->looped && beats_of(m, f, a, o.p) && beats_of(m, f, b, o.q)) {
        int p[3], q[3];
        in_order(o.p, p);
        in_order(o.q, q);
        o.synced = p[0] == q[0] && p[1] == q[1] && p[2] == q[2];
        for (int k = 0; k < 4; k++) o.mean[k] = o.p[k] + (o.q[k] - o.p[k]) * x;
    }
    o.out = member_still(mem, f, n);
    share(n, 1, threads, blended, &o);
    Clip c = {.name = "", .fps = fps, .looped = looped && a->looped && b->looped, .frames = o.out};
    if (c.looped) copy(o.out.p[n - 1].p, o.out.p[0].p, f->joints.n * sizeof(Trs));
    for (size_t i = 0; f->morphs.n && i < n; i++) { Floats v = {0}; SIZED(mem, v, f->morphs.n); FILL(v, 0.f); PUSH(mem, c.morphs, v); }
    V3 way;
    Stands stands = ground_stands(m, f, &c, false, &way);
    bool any = false;
    for (size_t i = 0; i < stands.n; i++) any |= stands.p[i].runs.n > 0;
    if (any) sole_hold(m, f, &c, stands, way);
    sole_helpers(m, f, &c);
    // Two walks that could not be brought in step: their feet are half of one and half of the other.
    if (!o.synced && a->looped && b->looped && walks(m, f, a) && walks(m, f, b)) PUSH(mem, c.notes, OUT_OF_STEP ": they land in another order, or more than once, in the two clips blended");
    JsonPairs did = {0};
    member_tell(mem, &did, "much", member_real32(mem, much));
    member_tell(mem, &did, "in_step", limb_flag(o.synced));
    member_did(mem, &c, "blend", limb_object(did));
    mem_close(m);
    *out = c;
    return true;
}

// ---- one after another
typedef struct { double k; } Resampled;
static double resampled(const void *of, double t) { return t * ((const Resampled *)of)->k; }
typedef struct { OnBones *soles; float size; } Soled;
static bool is_on(const Soled *s, Pose g, size_t k, float floor_) {
    float low = FLT_MAX;
    for (size_t i = 0; i < s->soles[k].n; i++) low = leastf(low, trs_point(&AT(g, s->soles[k].p[i].bone), s->soles[k].p[i].at).c[2]);
    return low < floor_ + 0.025f * s->size;
}
static V3 spot_of(Pose g, Ats both, Limb3s legs, size_t hips) {
    if (!both.n) return AT(g, hips).t;
    V3 s = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < both.n; i++) s = add(s, AT(g, legs.p[both.p[i]].c[2]).t);
    return mul(s, 1.f / (float)both.n);
}
/// Another clip after this one: put down where this one ends and facing as it does, the body led over with what way it still had, and a foot
/// that must stand elsewhere stepped there.
static bool then(Making *k_, Mem *mem, Clip *c, const char **why) {
    const Figure *f = k_->f;
    const RPolish *p = k_->p;
    Mem *m = k_->m;
    const Clip *said = earlier(k_, why);
    if (!said) return false;
    Clip next = *said;
    if (fabsf(next.fps - c->fps) > 0.01f) {
        double l = (double)clip_length(&next);
        next.fps = c->fps;
        Resampled r = {(double)(next.frames.n - 1) / most(l, 1e-6) / (double)c->fps};
        polish_again(m, &next, l, (AgainAsk){&r, resampled});
    }
    if (!c->frames.n) { *why = "then() follows a clip that has something in it"; return false; }
    if (next.frames.n < 2) { *why = "then() needs a clip that moves"; return false; }
    Pose rest = k_->rest, last = c->frames.p[c->frames.n - 1], before = c->frames.n > 1 ? c->frames.p[c->frames.n - 2] : last;
    float size = mostf(k_->scale, 0.05f);
    size_t hips = 0;
    for (size_t j = 0; j < f->joints.n; j++) if (IS(k_, j, "pelvis", "hips")) { hips = j; break; }
    Pose g = rig_where(m, f, last), h = rig_where(m, f, next.frames.p[0]);
    Quat back = quat_inv(AT(rest, hips).r), round = quat_norm(quat_mul(quat_yaw(quat_mul(AT(g, hips).r, back)), quat_inv(quat_yaw(quat_mul(AT(h, hips).r, back)))));
    Limb3s legs = legs_of(m, f);
    LIST(OnBones, SoleList);
    SoleList soles = {0};
    for (size_t k = 0; k < legs.n; k++) PUSH(m, soles, motion_soles(m, f, legs.p[k].c[2], rest, 0.012f, 24));
    Soled on = {soles.p, size};
    // Each on what is under it: one may end up on a ledge, and the other begins on the floor.
    const Stage *there_ = stage_of(&next);
    float floor_ = roamed_stands(c), begins = there_->floored ? there_->floor : 0.f;
    // By the feet that stand in both, or the hips.
    Ats both = {0}, tops = {0}, steps = {0};
    for (size_t k = 0; k < legs.n; k++) if (is_on(&on, g, k, floor_) && is_on(&on, h, k, begins)) PUSH(m, both, k);
    V3 at = sub(spot_of(g, both, legs, hips), quat_turn(round, spot_of(h, both, legs, hips)));
    bool air = !both.n && (clip_borne(c, c->frames.n - 1) != BORNE_NONE || clip_borne(&next, 0) != BORNE_NONE);
    Trs put = {v3(at.c[0], at.c[1], air ? at.c[2] : floor_ - begins), round, v3(1.f, 1.f, 1.f)};
    for (size_t j = 0; j < f->joints.n; j++) if (f->joints.p[j].parent == NO_BONE) PUSH(m, tops, j);
    Poses moves = member_copies(mem, next.frames);
    for (size_t i = 0; i < moves.n; i++) for (size_t t = 0; t < tops.n; t++) { Trs *o = &AT(moves.p[i], tops.p[t]); *o = trs_then(&put, o); }
    // Which feet have to step, and how long that wants.
    Pose there = rig_where(m, f, moves.p[0]);
    Floats off = {0};
    for (size_t k = 0; k < legs.n; k++) {
        Trs a = AT(there, legs.p[k].c[2]), b = AT(g, legs.p[k].c[2]);
        V3 d = sub(a.t, b.t);
        PUSH(m, off, hypotf(d.c[0], d.c[1]) / size + quat_degrees(quat_mul(a.r, quat_inv(b.r))) / 400.f);
        if (!(off.p[k] > 0.022f && is_on(&on, g, k, floor_) && is_on(&on, there, k, floor_))) continue;
        PUSH(m, steps, k);
        for (size_t i = steps.n - 1; i > 0 && rank(off.p[steps.p[i]]) > rank(off.p[steps.p[i - 1]]); i--) { size_t t = steps.p[i]; steps.p[i] = steps.p[i - 1]; steps.p[i - 1] = t; }
    }
    float fade = leastf(mostf((float)p->fade, (steps.n ? 0.30f + 0.16f * (float)steps.n : 0.05f) * sqrtf(size)), mostf(clip_length(&next), 0.05f));
    size_t k = place((double)roundf(fade * c->fps));
    if (k < 1) k = 1;
    if (k > moves.n - 1) k = moves.n - 1;
    // A loop on its spot is the game's to go on with: only what leads up to its first moment, and that.
    bool stays = true;
    for (size_t t = 0; t <= tops.n; t++) { size_t j = t < tops.n ? tops.p[t] : hips; stays &= len(sub(AT(next.frames.p[0], j).t, AT(next.frames.p[next.frames.n - 1], j).t)) < 0.01f * size; }
    if (p->much <= 0. && next.looped && !c->looped && stays && !next.roam.borne.n && !next.roam.away.n && !next.roam.grips.n) {
        size_t many = next.frames.n - 1;
        Poses to = {0}, own = {0};
        Frees frees = {0};
        FloatsList morphs = {0};
        for (size_t i = 0; i < next.free.n; i++) PUSH(m, frees, (Free){.side = next.free.p[i].side});
        for (size_t i = 0; i <= k; i++) {
            size_t q = i == k ? 0 : (i + many - k % many) % many;
            PUSH(mem, to, member_copy(mem, moves.p[q]));
            PUSH(m, own, next.frames.p[q]);
            for (size_t e = 0; e < frees.n; e++) PUSH(m, frees.p[e].by, q < next.free.p[e].by.n ? next.free.p[e].by.p[q] : 0.f);
            if (next.morphs.n) PUSH(m, morphs, AT(next.morphs, q));
        }
        moves = to;
        next.frames = own;
        next.free = frees;
        next.morphs = morphs;
        next.events = (Events){0};
        next.tossed = (V2s){0};
    }
    Pose old = {0}, to = {0};
    for (size_t i = 0; i < moves.n && i <= k; i++) {
        Pose pose = moves.p[i];
        float u = (float)i / (float)k, x = (float)ease((double)u), far = 2.5f * (1.f - expf(-(float)i / 2.5f));
        rig_globals(m, &f->joints, pose, &to);
        // On the way it had for a moment, less and less.
        SIZED(m, old, pose.n);
        for (size_t j = 0; j < pose.n; j++) {
            Trs l = AT(last, j), b = AT(before, j);
            old.p[j] = (Trs){add(l.t, mul(sub(l.t, b.t), far)), quat_norm(quat_mul(unarrow(mul(arrow(quat_mul(l.r, quat_inv(b.r))), far)), l.r)), l.s};
            pose.p[j] = trs_mix(&old.p[j], &pose.p[j], x);
        }
        for (size_t q = 0; q < legs.n; q++) {
            const size_t *l = legs.p[q].c;
            Trs a = AT(g, l[2]), z = AT(to, l[2]);
            size_t nth = 0;
            while (nth < steps.n && steps.p[nth] != q) nth++;
            V3 where;
            Quat turned;
            if (nth < steps.n) {
                // One after the other, each in its own part of the time.
                float part = 1.f / (float)steps.n, v = clamp01f((u - (float)nth * part) / part), e = (float)ease((double)v), d = leastf(off.p[q], 0.6f);
                float high = (0.045f + 0.10f * d) * size * mostf(sinf(PIf * powf(v, 0.85f)), 0.f);
                where = add(lerp(a.t, z.t, e), v3(0.f, 0.f, high));
                turned = quat_slerp(a.r, z.r, e);
            } else if (is_on(&on, g, q, floor_)) { where = lerp(a.t, z.t, x); turned = quat_slerp(a.r, z.r, x); }
            else continue;
            member_bend(f, pose, l, where, NULL, 1.f, 0.f);
            member_turned(f, pose, l[2], turned, 1.f);
        }
    }
    size_t base = c->frames.n - 1;
    float begin = (float)base / c->fps;
    Events events = {0};
    V2s tossed = {0};
    for (size_t i = 0; i < c->events.n; i++) PUSH(mem, events, c->events.p[i]);
    for (size_t i = 0; i < next.events.n; i++) { Event e = next.events.p[i]; e.t = e.t + begin; PUSH(mem, events, e); }
    for (size_t i = 0; i < c->tossed.n; i++) { V2 w = c->tossed.p[i]; w.c[1] = leastf(w.c[1], begin); PUSH(mem, tossed, w); }
    for (size_t i = 0; i < next.tossed.n; i++) { V2 w = next.tossed.p[i]; PUSH(mem, tossed, (V2){{w.c[0] + begin, w.c[1] + begin}}); }
    for (size_t i = 0; i < steps.n; i++) PUSH(mem, events, (Event){"footstep", begin + fade * (float)(i + 1) / (float)steps.n, -1.f, f->joints.p[legs.p[steps.p[i]].c[2]].name});
    c->events = events;
    c->tossed = tossed;
    roamed_with(mem, f, c, &next, &put, begin);
    Poses frames = {0};
    for (size_t i = 0; i < base; i++) PUSH(mem, frames, c->frames.p[i]);
    for (size_t i = 0; i < moves.n; i++) PUSH(mem, frames, moves.p[i]);
    c->frames = frames;
    // The clip that follows says nothing of what was held in this one: it lies where it was left, and no arm goes there.
    Props props = {0};
    for (size_t i = 0; i < c->props.n; i++) {
        Prop o = c->props.p[i]; const PropLeds leds = o.led;
        o.at = member_copy(mem, o.at); o.led = (PropLeds){0};
        while (o.at.n && o.at.n < frames.n) { const Trs left = o.at.p[o.at.n - 1]; PUSH(mem, o.at, left); }
        for (size_t q = 0; q < leds.n; q++) {
            PropLed l = leds.p[q]; const Floats by = l.by;
            l.by = (Floats){0};
            for (size_t n = 0; n < frames.n; n++) PUSH(mem, l.by, n < by.n ? by.p[n] : 0.f);
            PUSH(mem, o.led, l);
        }
        PUSH(mem, props, o);
    }
    c->props = props;
    for (size_t side = 0; side < 2; side++) {
        const Free *a = NULL, *b = NULL;
        for (size_t i = c->free.n; i-- > 0;) if (c->free.p[i].side == side) a = &c->free.p[i];
        for (size_t i = next.free.n; i-- > 0;) if (next.free.p[i].side == side) b = &next.free.p[i];
        if (!a && !b) continue;
        Free v = {.side = side};
        for (size_t i = 0; i < base; i++) PUSH(mem, v.by, a && i < a->by.n ? a->by.p[i] : 0.f);
        for (size_t i = 0; i < (b ? b->by.n : next.frames.n); i++) PUSH(mem, v.by, b ? b->by.p[i] : 0.f);
        Frees kept = {0};
        for (size_t i = 0; i < c->free.n; i++) if (c->free.p[i].side != side) PUSH(mem, kept, c->free.p[i]);
        PUSH(mem, kept, v);
        c->free = kept;
    }
    if (c->morphs.n || next.morphs.n) {
        Floats none = {0}, was;
        FloatsList morphs = {0};
        SIZED(mem, none, f->morphs.n);
        FILL(none, 0.f);
        for (size_t i = 0; i < base; i++) PUSH(mem, morphs, i < c->morphs.n ? c->morphs.p[i] : none);
        was = base < c->morphs.n ? c->morphs.p[base] : none;
        size_t many = next.morphs.n ? next.morphs.n : next.frames.n;
        for (size_t i = 0; i < many; i++) {
            Floats a = next.morphs.n ? next.morphs.p[i] : none, v = {0};
            float x = (float)ease((double)((float)i / (float)k));
            for (size_t q = 0; q < a.n && q < was.n; q++) PUSH(mem, v, was.p[q] + (a.p[q] - was.p[q]) * x);
            PUSH(mem, morphs, v);
        }
        c->morphs = member_faces(mem, morphs);
    }
    JsonPairs did = {0};
    member_tell(mem, &did, "then", limb_said(member_text(mem, p->names.p[0])));
    member_tell(mem, &did, "from", member_real32(mem, roundf(begin * 100.f) / 100.f));
    member_tell(mem, &did, "steps", member_whole(mem, steps.n));
    ADDED(mem, c->did, limb_object(did));
    return true;
}

static bool applied(Making *k, Mem *mem, Clip *c, const char **why) {
    const RPolish *p = k->p;
    double whole_ = (double)clip_length(c);
    if (p->start > whole_ + 1e-3 || (p->end.is && p->end.v <= p->start)) {
        *why = rig_words(k->m, "it is from %s to %s s, the clip %.2f s long", member_num(k->m, p->start), member_num(k->m, p->end.is ? p->end.v : whole_), whole_);
        return false;
    }
    RPolishHow how = p->how;
    if (c->frames.n < 3 && how != POLISH_HOW_CUE && how != POLISH_HOW_THEN) return true;
    if (how == POLISH_HOW_OVERLAP || how == POLISH_HOW_ARCS || how == POLISH_HOW_EXAGGERATE || how == POLISH_HOW_ALIVE) { k->given = *c; k->given.frames = member_copies(k->m, c->frames); }
    switch (how) {
    case POLISH_HOW_OVERLAP: if (!overlap(k, c, why)) return false; break;
    case POLISH_HOW_ARCS: if (!arcs(k, c, why)) return false; break;
    case POLISH_HOW_EXAGGERATE: if (!exaggerate(k, c, why)) return false; break;
    case POLISH_HOW_ALIVE: alive(k, c); break;
    case POLISH_HOW_BEAT: return beat(k, mem, c, why);
    case POLISH_HOW_EASE: slowed(k, mem, c); return true;
    case POLISH_HOW_JERK: if (!jerked(k, mem, c, why)) return false; break;
    case POLISH_HOW_COPY: if (!copied(k, c, why)) return false; break;
    case POLISH_HOW_THEN: if (!then(k, mem, c, why)) return false; break;
    case POLISH_HOW_CUE: {
        Event e = {.t = (float)p->start, .long_ = p->end.is ? (float)(p->end.v - p->start) : -1.f};
        if (p->bones.n) { size_t j = named(k, p->bones.p[0], why); if (j == NO_BONE) return false; e.bone = k->f->joints.p[j].name; }
        e.name = p->names.n ? member_text(mem, p->names.p[0]) : "";
        ADDED(mem, c->events, e);
        return true;
    }
    default: *why = "blend() makes a clip: let it be the first thing of its own"; return false;
    }
    sole_helpers(k->m, k->f, c);
    return true;
}
bool polish_apply(Mem *mem, const Figure *f, Clip *c, const RPolish *p, const PolishHelp *help, const char **why) {
    Mem own;
    mem_open(&own);
    Making k = {.m = &own, .f = f, .plain = moved_plains(&own, f), .p = p, .help = help, .rest = rig_stands(&own, f)};
    k.scale = motion_scale(k.f, k.rest);
    const char *said = NULL;
    bool ok = applied(&k, mem, c, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    return ok;
}
