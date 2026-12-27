#include <float.h>
#include "motion/move.h"

typedef struct { const Settling *j; const Clip *c; RestParts parts; const Stage *stage; bool fine; Mem *m; Lies out; } Lying;
static void lying(void *of, size_t from, size_t to) {
    const Lying *o = of;
    float most_ = 0.5f * o->j->size;
    Mem own, *m = &own;
    mem_open(m);
    for (size_t i = from; i < to; i++) {
        Xfs by = settle_moves(m, o->j, rig_where(m, o->j->f, o->c->frames.p[i]));
        Lie *l = &o->out.p[i];
        for (size_t p = 0; p < o->parts.n; p++) {
            const RestPart *part = &o->parts.p[p];
            V3s at = rest_at(o->m, o->fine ? part->all : (SkinAts){part->skin.p, part->can, part->can}, by);
            Lowest low = {0};
            for (size_t k = 0; k < at.n; k++) { Off is; if (stage_off(o->stage, at.p[k], most_, &is) && (!low.is || rank(is.far) < rank(low.far))) low = (Lowest){true, is.far, is.of, k, is.out}; }
            PUSH(o->m, l->low, low);
            PUSH(o->m, l->at, at);
        }
    }
    mem_close(m);
}
/// `fine`: by all of its skin, to say how it is; else by the points that are moved.
Lies touch_lie(Mem *m, const Settling *j, const Clip *c, RestParts parts, const Stage *stage, bool fine, unsigned threads) {
    Lying o = {.j = j, .c = c, .parts = parts, .stage = stage, .fine = fine, .m = m};
    SIZED(m, o.out, c->frames.n);
    FILL(o.out, (Lie){0});
    share(c->frames.n, 1, threads, lying, &o);
    return o.out;
}

/// How the points of a part that touch in two frames went over the surface: the way of their middle, the turn about the way out (radians),
/// and that middle in the second.
typedef struct { V3 by; float turn; V3 mid; } Slipped;
static Slipped slipped(V3s a, V3s b, const Stage *stage, size_t on, V3 out, float size) {
    Mem own, *m = &own;
    mem_open(m);
    float low = FLT_MAX, near = 0.004f * size, all = -0.f;
    Floats both = {0}, by = {0};
    Ats which = {0};
    for (size_t i = 0; i < a.n && i < b.n; i++) {
        Off o;
        float x = stage_from(stage, on, a.p[i], 0.6f * size, &o) ? o.far : FLT_MAX, y = stage_from(stage, on, b.p[i], 0.6f * size, &o) ? o.far : FLT_MAX;
        PUSH(m, both, mostf(x, y));
        low = leastf(low, both.p[i]);
    }
    for (size_t i = 0; i < both.n; i++) { float d = both.p[i], u = (d - low) / near; if (d < low + near * 3.f) { PUSH(m, which, i); PUSH(m, by, expf(-(u * u))); } }
    if (!which.n) { PUSH(m, which, 0); PUSH(m, by, 1.f); }
    V3 p = v3(0.f, 0.f, 0.f), q = p;
    for (size_t i = 0; i < which.n; i++) { all += by.p[i]; p = add(p, mul(AT(a, which.p[i]), by.p[i])); q = add(q, mul(AT(b, which.p[i]), by.p[i])); }
    p = mul(p, 1.f / all);
    q = mul(q, 1.f / all);
    // Turned about there: told only where enough of it touches.
    float t = 0.f, wide_ = 0.012f * size, r = wide_ * wide_ * all;
    for (size_t i = 0; i < which.n; i++) {
        V3 u = flat_on(sub(a.p[which.p[i]], p), out), v = flat_on(sub(b.p[which.p[i]], q), out);
        t += dot(cross(u, v), out) * by.p[i];
        r += dot(u, u) * by.p[i];
    }
    mem_close(m);
    return (Slipped){flat_on(sub(q, p), out), t / r, q};
}
static size_t wrap(size_t i, size_t n) { return i < n ? i : i - (n - 1); }

/// How fast a part goes over what it is on, a frame.
static Floats paces(Mem *m, Lies lies, const Stage *stage, size_t part, float size, float fps) {
    Floats step = {0}, out = {0};
    for (size_t i = 1; i < lies.n; i++) {
        const Lowest *l = &AT(lies.p[i].low, part);
        if (!l->is) l = &AT(lies.p[i - 1].low, part);
        PUSH(m, step, l->is ? len(slipped(AT(lies.p[i - 1].at, part), AT(lies.p[i].at, part), stage, l->of, l->out, size).by) * fps : FLT_MAX);
    }
    for (size_t i = 0; i < lies.n; i++) { size_t a = i ? i - 1 : 0, b = i; if (a > step.n - 1) a = step.n - 1; if (b > step.n - 1) b = step.n - 1; PUSH(m, out, leastf(step.p[a], step.p[b])); }
    return out;
}
static size_t voted(Ats votes) { size_t k = 0; for (size_t i = 1; i < votes.n; i++) if (votes.p[i] > votes.p[k]) k = i; return k; }
typedef struct { Lies lies; size_t part; Floats pace; float near, slow, fps; } Resting;
static float far_of(const Resting *o, size_t i) { const Lowest *l = &AT(AT(o->lies, i).low, o->part); return l->is ? l->far : FLT_MAX; }
static bool rests(const Resting *o, size_t i, float more) {
    size_t n = o->lies.n;
    // Coming down or going up is not resting.
    return far_of(o, i) < o->near * more && AT(o->pace, i) < o->slow * more && fabsf(far_of(o, i + 1 < n ? i + 1 : n - 1) - far_of(o, i ? i - 1 : 0)) * o->fps / 2.f < o->slow * 1.2f * more;
}
static bool stands_up(const Resting *o, const Stage *stage, float size, size_t i) {
    const Lie *l = &AT(o->lies, wrap(i, o->lies.n));
    if (AT(l->low, o->part).is && AT(l->low, o->part).out.c[2] > 0.5f) return true;
    V3s at = AT(l->at, o->part);
    for (size_t k = 0; k < at.n; k++) { Off is; if (stage_off(stage, at.p[k], 0.016f * size, &is) && is.out.c[2] > 0.5f) return true; }
    return false;
}
/// When each part rests on something: near its surface or in it, and hardly moving. `loose`: 1 for a clip made for another body, whose rests
/// are only roughly where they should be, 0 for one that is right.
Stays touch_stays(Mem *mem, Lies lies, RestParts parts, const Stage *stage, float size, float fps, float loose, bool round) {
    size_t n = lies.n;
    Stays out = {0};
    if (n < 3) return out;
    Mem own, *m = &own;
    mem_open(m);
    for (size_t k = 0; k < parts.n; k++) {
        RestKind kind = parts.p[k].kind;
        // A shoulder blade, a neck and a thigh hang low over what others lie on: only what is all but there counts.
        float far = kind == REST_SEAT || kind == REST_BACK || kind == REST_HEAD ? 0.03f : kind == REST_KNEE || kind == REST_FOOT ? 0.075f : 0.05f;
        Resting o = {lies, k, paces(m, lies, stage, k, size, fps), size * (0.012f + (far - 0.012f) * loose), sqrtf(size) * (0.16f + 0.06f * loose), fps};
        Flags on = {0};
        SIZED(m, on, n);
        FILL(on, 0);
        for (size_t i = 0; i < n;) {
            if (!rests(&o, i, 1.f) || on.p[i]) { i++; continue; }
            // What is surely a rest goes on as long as it is roughly one.
            size_t a = i, b = i;
            while (a > 0 && rests(&o, a - 1, 1.4f)) a--;
            while (b + 1 < n && rests(&o, b + 1, 1.4f)) b++;
            for (size_t q = a; q <= b; q++) on.p[q] = 1;
            i = b + 1;
        }
        // A moment's break is none.
        size_t gap = place((double)roundf(fps * 0.12f));
        for (size_t i = 0; i < n;) {
            if (on.p[i]) { i++; continue; }
            size_t from = i;
            bool close = true;
            for (; i < n && !on.p[i]; i++) close &= far_of(&o, i) < o.near * 1.6f;
            if (from > 0 && i < n && i - from <= gap && close) for (size_t q = from; q < i; q++) on.p[q] = 1;
        }
        size_t least_ = place((double)mostf(roundf(fps * (kind == REST_FOOT ? 0.12f : 0.2f)), 2.f));
        FromTos runs = {0};
        for (size_t i = 0; i < n;) {
            if (!on.p[i]) { i++; continue; }
            size_t from = i;
            while (i < n && on.p[i]) i++;
            PUSH(m, runs, (FromTo){from, i - 1});
        }
        if (round && runs.n > 1 && runs.p[0].from == 0 && runs.p[runs.n - 1].to == n - 1) { runs.p[0] = (FromTo){runs.p[runs.n - 1].from, runs.p[0].to + n - 1}; runs.n--; }
        // A foot that steps back to a riser goes up beside that, off what it stood on, and comes down again: by a face like that alone it does
        // not stand, but where it has had no other, as one that climbs.
        if (kind == REST_FOOT) {
            FromTos all = {0};
            for (size_t r = 0; r < runs.n; r++) {
                FromTo w = runs.p[r];
                bool any = false;
                for (size_t i = w.from; i <= w.to && !any; i++) { const Lowest *l = &AT(AT(lies, wrap(i, n)).low, k); any = l->is && l->out.c[2] > 0.5f; }
                if (!any) { PUSH(m, all, w); continue; }
                bool open = false;
                for (size_t i = w.from; i <= w.to; i++) {
                    bool is = stands_up(&o, stage, size, i);
                    if (is && open) all.p[all.n - 1].to = i;
                    else if (is) PUSH(m, all, (FromTo){i, i});
                    open = is;
                }
            }
            runs = all;
        }
        for (size_t r = 0; r < runs.n; r++) {
            FromTo w = runs.p[r];
            if (w.to - w.from + 1 < least_) continue;
            // What it is on: what it is nearest to most of the time.
            Ats votes = {0};
            SIZED(m, votes, stage->things.n + 1);
            FILL(votes, 0);
            for (size_t i = w.from; i <= w.to; i++) { const Lowest *l = &AT(AT(lies, wrap(i, n)).low, k); if (l->is) AT(votes, l->of)++; }
            PUSH(mem, out, (Stay){k, voted(votes), w.from, w.to});
        }
    }
    mem_close(m);
    return out;
}

/// Where along its surface each frame of a stay is to be, from where it is: moved and turned about its touching middle so that nothing
/// slides, and as little as can be over the whole stay. `low`: how high its lowest is over the surface in the clip.
typedef struct { V3s middle, by; Floats turn, low, deep; V3 out; } Path;
LIST(Path, Paths);
static V3 spun(V3 out, float a, V3 v) { return quat_turn(quat_axis(out, a), v); }
static bool nearest_off(const Stage *stage, size_t on, V3s at, float most_, Off *out) {
    bool is = false;
    Off o;
    for (size_t k = 0; k < at.n; k++) if (stage_from(stage, on, at.p[k], most_, &o) && (!is || rank(o.far) < rank(out->far))) { is = true; *out = o; }
    return is;
}
static float mean(Floats v, float k) { float s = -0.f; for (size_t i = 0; i < v.n; i++) s += v.p[i]; return s / k; }
static V3 mean3(V3s v, float k) { V3 s = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < v.n; i++) s = add(s, v.p[i]); return mul(s, 1.f / k); }
typedef struct { V3 way; float fps; } Drift;
static Path path_of(Mem *mem, const Stay *s, Lies lies, const Stage *stage, float size, bool round, const Drift *drift) {
    size_t n = lies.n;
    Path o = {0};
    Mem own, *m = &own;
    mem_open(m);
    V3 out = v3(0.f, 0.f, 0.f);
#define OF(i) (AT(AT(lies, wrap((i), n)).at, s->part))
    for (size_t i = s->from; i <= s->to; i++) {
        Off is;
        bool any = nearest_off(stage, s->on, OF(i), 0.6f * size, &is);
        out = add(out, any ? is.out : v3(0.f, 0.f, 0.f));
        // Its lowest, by the plain order of numbers.
        PUSH(mem, o.low, any && is.far != FLT_MAX ? is.far : 0.f);
    }
    out = unit(out);
    if (len(out) < 0.5f) out = ZWAY;
    // Where the first frame's place would have it, had it not slid: middle, moved, turned.
    V3s to = {0};
    Floats turn = {0};
    V3 first = slipped(OF(s->from), OF(s->from), stage, s->on, out, size).mid;
    PUSH(mem, o.middle, first);
    PUSH(m, to, first);
    PUSH(m, turn, 0.f);
    for (size_t i = s->from; i < s->to; i++) {
        Slipped d = slipped(OF(i), OF(i + 1), stage, s->on, out, size);
        V3 last = o.middle.p[o.middle.n - 1], at = to.p[to.n - 1];
        float r = turn.p[turn.n - 1];
        // The middle of what touches goes on over the part as it rolls: that is no slide.
        V3 was = sub(d.mid, d.by), p = sub(was, mul(out, dot(sub(was, last), out))), kept = add(at, spun(out, r, sub(p, last)));
        PUSH(mem, o.middle, d.mid);
        PUSH(m, to, add(kept, v3((drift->way.c[0] - d.mid.c[1] * drift->way.c[2]) / drift->fps, (drift->way.c[1] + d.mid.c[0] * drift->way.c[2]) / drift->fps, 0.f)));
        PUSH(m, turn, round ? r - d.turn : 0.f);
    }
#undef OF
    float k = (float)o.middle.n, rm = mean(turn, k);
    V3 tm = mean3(to, k), mm = mean3(o.middle, k);
    for (size_t i = 0; i < to.n; i++) {
        PUSH(mem, o.by, flat_on(sub(add(mm, spun(out, -rm, sub(to.p[i], tm))), o.middle.p[i]), out));
        PUSH(mem, o.turn, turn.p[i] - rm);
    }
    o.out = out;
    mem_close(m);
    return o;
}

/// How high a part is to be on its way from one stay to the next, each frame between: over the floor and not along it, higher the further it
/// goes. Below 0 where it goes hardly anywhere.
static Floats steps_of(Mem *m, size_t part, Stays runs, Paths paths, size_t n, size_t turns, float size, float fade) {
    Floats out = {0};
    Ats own = {0};
    SIZED(m, out, n);
    FILL(out, -1.f);
    for (size_t i = 0; i < runs.n; i++) if (runs.p[i].part == part) PUSH(m, own, i);
    for (size_t i = 0; i < own.n; i++) {
        if (i + 1 >= own.n && !(turns && own.n > 1)) continue;
        size_t x = own.p[i], y = own.p[i + 1 < own.n ? i + 1 : 0];
        const Stay *a = &runs.p[x], *b = &runs.p[y];
        const Path *p = &AT(paths, x), *q = &AT(paths, y);
        size_t to = b->from > a->to ? b->from : b->from + turns, last = p->by.n - 1;
        float far = len(sub(add(AT(q->middle, 0), AT(q->by, 0)), add(AT(p->middle, last), AT(p->by, last))));
        if (to <= a->to + 1 || far < 0.05f * size || (float)(to - a->to) > fade * 12.f) continue;
        float high = leastf(far * 0.16f, 0.07f * size);
        for (size_t k = a->to + 1; k < to; k++) AT(out, wrap(k, n)) = high * powf(sinf(PIf * ((float)(k - a->to) / (float)(to - a->to))), 0.8f);
    }
    return out;
}

// ---- the whole of it
typedef struct { size_t k, at; float by; } Lead;                            // a stay, the frame of it that is nearest, and how much of that one there is
typedef struct { Lead c[2]; size_t n; } Leading;
LIST(Leading, Leadings);
LIST(SettleAsk, SettleAsks);
LIST(Xfs, XfLists);
typedef struct {
    Mem *m;                                                                 // for one time over
    Clip *c; const Settling *j; RestParts parts; const Stage *stage; Stays runs; const TouchAsk *ask;
    size_t n, turns; float size, fade; bool named; Drift drift;
    Poses start, from; Floats clear;
    Leadings leads;                                                         // a frame, a part
    int time; int64_t wide;
    Lies lies; Paths paths; FloatsList beside, steps;
    Floats in, out, shift, x; size_t across;                                // rows of numbers, a frame each
    XfLists by; SettleAsks asks;
    bool first;
} Touching;
static float easef(float x) { return soft01f(clamp01f(x)); }
static const Leading *led_by(const Touching *o, size_t i, size_t p) { return &AT(o->leads, i * o->parts.n + p); }
static Leading leading(const Touching *o, size_t i, size_t p) {
    Leading out = {0};
    size_t t = o->turns, before = NO_BONE, after = NO_BONE, a = 0, b = 0;
    for (size_t k = 0; k < o->runs.n; k++) {
        const Stay *s = &o->runs.p[k];
        if (s->part != p) continue;
        for (int again = 0; again < (t ? 2 : 1); again++) { size_t at = again ? i + t : i; if (at >= s->from && at <= s->to) { out.n = 1; out.c[0] = (Lead){k, at - s->from, 1.f}; return out; } }
        size_t back = s->to < i ? i - s->to : t && i + t > s->to ? i + t - s->to : 0, on = s->from > i ? s->from - i : t && s->from + t > i ? s->from + t - i : 0;
        if (back && (before == NO_BONE || back < a)) { before = k; a = back; }
        if (on && (after == NO_BONE || on < b)) { after = k; b = on; }
    }
    float x = easef(1.f - (float)a / (o->fade + 0.5f)), y = easef(1.f - (float)b / (o->fade + 0.5f)), near = mostf(before == NO_BONE ? 0.f : x, after == NO_BONE ? 0.f : y), all = -0.f;
    if (before != NO_BONE && after != NO_BONE) {
        float u = easef((float)a / (float)(a + b));
        x = x * (1.f - u);
        y = y * u;
    }
    if (before != NO_BONE) { out.c[out.n++] = (Lead){before, o->runs.p[before].to - o->runs.p[before].from, x}; all += x; }
    if (after != NO_BONE) { out.c[out.n++] = (Lead){after, 0, y}; all += y; }
    // How near the nearer of them is, whatever the other has of it.
    if (all <= 1e-4f || near <= 1e-3f) return (Leading){0};
    for (size_t k = 0; k < out.n; k++) out.c[k].by *= near / all;
    return out;
}
static void make_path(void *of, size_t from, size_t to) {
    Touching *o = of;
    const Settling *j = o->j;
    size_t n = o->n;
    for (size_t r = from; r < to; r++) {
        const Stay *s = &o->runs.p[r];
        RestKind kind = AT(o->parts, s->part).kind;
        // A hand or a sole is flat and does not turn where it lies; a knee, a seat and a back roll.
        Path w = path_of(o->m, s, o->lies, o->stage, o->size, kind == REST_FOOT || kind == REST_HAND, &o->drift);
        if (kind == REST_HAND) {
            Mem own, *m = &own;
            mem_open(m);
            Poses g = {0};
            for (size_t i = s->from; i <= s->to; i++) PUSH(m, g, rig_where(m, j->f, AT(o->c->frames, wrap(i, n))));
            if (w.out.c[2] > 0.7f) {
                // Laid down inside a knee it would be pushed about for as long as it lies there: the whole stay goes beside it.
                size_t every = (s->to - s->from) / 12, many = 0;
                if (!every) every = 1;
                for (size_t i = 0; i < g.n; i += every) many++;
                V3 go = v3(0.f, 0.f, 0.f);
                for (int time = 0; time < 12; time++) {
                    V3 push = v3(0.f, 0.f, 0.f);
                    for (size_t i = 0; i < g.n; i += every) push = add(push, settle_flesh(j, g.p[i], AT(AT(o->lies, wrap(s->from + i, n)).at, s->part), add(AT(w.by, i), go)));
                    push = mul(push, 1.f / (float)many);
                    if (len(push) < 0.001f * o->size) break;
                    go = add(go, mul(push, 1.1f));
                }
                // Legs that go through where it lies are not gone round.
                if (len(go) < 0.2f * o->size) for (size_t i = 0; i < w.by.n; i++) w.by.p[i] = add(w.by.p[i], go);
            }
            // How much in them each frame then still is.
            for (size_t i = 0; i < g.n; i++) {
                size_t k = wrap(s->from + i, n);
                PUSH(o->m, w.deep, len(settle_flesh(j, g.p[i], AT(AT(o->lies, k).at, s->part), AT(w.by, k >= s->from ? k - s->from : k + n - 1 - s->from))));
            }
            mem_close(m);
        }
        o->paths.p[r] = w;
    }
}
/// How far a stay has a place of a part moved, from where the clip has it.
static V3 moved_by(const Touching *o, const Lead *l, V3 p) {
    const Path *w = &AT(o->paths, l->k);
    V3 mid = AT(w->middle, l->at), d = sub(add(add(mid, AT(w->by, l->at)), spun(w->out, AT(w->turn, l->at), sub(p, mid))), p);
    return add(sub(d, mul(w->out, dot(d, w->out))), mul(w->out, -AT(w->low, l->at)));
}
/// Each number evened out over the frames round it: a tenth of a second either way for a person, longer for what is larger.
static void evening(void *of, size_t from, size_t to) {
    Touching *o = of;
    size_t w = o->across;
    int64_t last = (int64_t)o->n - 1;
    for (size_t i = from; i < to; i++) {
        float *s = SPAN(o->out, i * w, w), all = 0.f;
        for (size_t k = 0; k < w; k++) s[k] = 0.f;
        for (int64_t k = -2 * o->wide; k <= 2 * o->wide; k++) {
            int64_t at = (int64_t)i + k;
            at = o->turns ? remi(at, (int64_t)o->turns) : at < 0 ? 0 : at > last ? last : at;
            float u = (float)k / (float)o->wide, by = expf(-(u * u) / 2.f);
            const float *v = SPAN(o->in, (size_t)at * w, w);
            for (size_t q = 0; q < w; q++) s[q] += v[q] * by;
            all += by;
        }
        for (size_t k = 0; k < w; k++) s[k] = s[k] / all;
    }
}
static Floats evened(Touching *o, Floats in, size_t across, unsigned threads) {
    o->in = in;
    o->across = across;
    o->out = (Floats){0};
    SIZED(o->m, o->out, in.n);
    share(o->n, 4, threads, evening, o);
    return o->out;
}
static V3 goes(const Touching *o, const Leading *own, V3 base, V3 p) { for (size_t k = 0; k < own->n; k++) base = add(base, mul(moved_by(o, &own->c[k], p), own->c[k].by)); return base; }
static bool ends_so(const char *name, const char *with) { size_t n = strlen(name), k = strlen(with); return n >= k && !strcmp(name + n - k, with); }
/// What a part is asked at a frame.
static bool rest_asked(const Touching *o, size_t i, size_t p, V3 d, SettleRest *out) {
    const Leading *own = led_by(o, i, p);
    const RestPart *part = &AT(o->parts, p);
    float size = o->size, much = -0.f, low = FLT_MAX, under = FLT_MAX;
    size_t best = 0;
    for (size_t k = 0; k < own->n; k++) { much += own->c[k].by; if (rank(own->c[k].by) >= rank(own->c[best].by)) best = k; }
    size_t run = own->c[best].k, on = AT(o->runs, run).on, lowest = 0;
    V3 way = AT(o->paths, run).out, base = mul(d, 1.f - much);
    V3s at = AT(AT(o->lies, i).at, p);
    Mem mine, *m = &mine;
    mem_open(m);
    Floats far = {0};
    for (size_t k = 0; k < at.n; k++) { Off is; PUSH(m, far, stage_from(o->stage, on, at.p[k], 0.6f * size, &is) ? is.far : FLT_MAX); low = leastf(low, far.p[k]); }
    if (low == FLT_MAX) { mem_close(m); return false; }
    bool knee = false;
    if (part->kind == REST_FOOT) for (size_t q = 0; q < o->parts.n; q++) if (o->parts.p[q].kind == REST_KNEE && ends_so(o->parts.p[q].name, part->name + 4)) { knee = led_by(o, i, q)->n > 0; break; }
    float laid = o->named ? (part->kind == REST_HAND ? 1.f : 0.f) : settle_flat(part, settle_looks(part, o->j, AT(o->start, i), way));
    // The points that touch, few and apart; of a hand that is laid down its palm's, as the fingers open.
    Flags palm = {0};
    for (size_t v = 0; v < far.n; v++) { PUSH(m, palm, laid < 0.5f || AT(part->skin, v).on.c[0].bone == part->bone); if (palm.p[v]) under = leastf(under, far.p[v]); }
    SettleRest r = {.part = p, .on = on, .by = easef(much / 0.3f), .flat = laid * much, .grip = knee ? 0.2f : 1.f};
    while (r.many < 3) {
        size_t next = NO_BONE;
        float most_ = 0.f;
        for (size_t v = 0; v < far.n; v++) {
            if (!palm.p[v] || !(far.p[v] < under + 0.012f * size)) continue;
            float a = r.many ? FLT_MAX : 1.f - far.p[v];
            for (size_t k = 0; k < r.many; k++) a = leastf(a, len(sub(at.p[r.pins[k].at], at.p[v])));
            if (next == NO_BONE || rank(a) >= rank(most_)) { next = v; most_ = a; }
        }
        bool apart = next != NO_BONE;
        for (size_t k = 0; k < r.many && apart; k++) apart = len(sub(at.p[r.pins[k].at], at.p[next])) > 0.02f * size;
        if (!apart) break;
        r.pins[r.many++].at = next;
    }
    while (lowest + 1 < far.n && far.p[lowest] != low) lowest++;
    float step = AT(AT(o->steps, p), i);
    r.high = much > 0.9999f ? 0.f : mostf(low + dot(goes(o, own, base, at.p[lowest]), way), step < 0.f ? 0.f : step);
    for (size_t k = 0; k < r.many; k++) { V3 q = at.p[r.pins[k].at]; r.pins[k].to = add(q, goes(o, own, base, q)); }
    // The finest of the skin against the points looked at, once they are nearly there.
    if (o->time > 0) {
        V3s all = rest_at(m, part->all, AT(o->by, i));
        float fine = FLT_MAX;
        for (size_t k = 0; k < all.n; k++) { Off is; if (stage_from(o->stage, on, all.p[k], 0.6f * size, &is)) fine = leastf(fine, is.far); }
        r.less = withinf(low - fine, 0.f, 0.01f * size);
    }
    mem_close(m);
    *out = r;
    return true;
}
/// What each frame asks: each part where its stay has it, and on its way between two as far off from where the clip has it as the one it
/// leaves and then the one it comes to.
static void asking(void *of, size_t from, size_t to) {
    Touching *o = of;
    Mem *m = o->m;
    for (size_t i = from; i < to; i++) {
        SettleAsk a = {.clear = AT(o->clear, i)};
        V3 d = v3(AT(o->shift, i * 3), AT(o->shift, i * 3 + 1), AT(o->shift, i * 3 + 2));
        for (size_t p = 0; p < o->parts.n; p++) {
            const Lowest *l = &AT(AT(o->lies, i).low, p);
            float step = AT(AT(o->steps, p), i), beside = AT(AT(o->beside, p), i);
            RestKind kind = o->parts.p[p].kind;
            SettleRest r;
            // A part far from everything is not looked at.
            if (led_by(o, i, p)->n || step >= 0.f || (l->is && l->far < 0.15f * o->size)) PUSH(m, a.near, p);
            if (led_by(o, i, p)->n && rest_asked(o, i, p, d, &r)) PUSH(m, a.rests, r);
            if (step >= 0.f && (kind == REST_FOOT || kind == REST_KNEE || kind == REST_HAND)) PUSH(m, a.lift, (Much){p, step});
            if (beside > 0.f) PUSH(m, a.beside, (Much){p, beside});
        }
        for (size_t k = 0; k < o->ask->held.n; k++) {
            const TouchHeld *h = &o->ask->held.p[k];
            Trs was = AT(AT(o->start, i), h->bone);
            if (AT(h->by, i) > 0.f) PUSH(m, a.hold, (Kept){h->bone, was.t, was.r, h->by.p[i]});
        }
        o->asks.p[i] = a;
    }
}
static void moving(void *of, size_t from, size_t to) {
    Touching *o = of;
    Mem own, *m = &own;
    mem_open(m);
    for (size_t i = from; i < to; i++) o->by.p[i] = settle_moves(o->m, o->j, rig_where(m, o->j->f, o->c->frames.p[i]));
    mem_close(m);
}
static void searching(void *of, size_t from, size_t to) {
    Touching *o = of;
    size_t w = o->j->n;
    for (size_t i = from; i < to; i++) {
        const SettleAsk *a = &AT(o->asks, i);
        float *x = SPAN(o->x, i * w, w);
        if (o->first) {
            bool busy = a->rests.n || a->hold.n;
            Lowests low = AT(o->lies, i).low;
            for (size_t p = 0; p < low.n; p++) busy |= low.p[p].is && low.p[p].far < 0.f;
            if (busy) settle_least(o->j, AT(o->from, i), x, o->parts, o->stage, a, NULL, 0.f, 30);
        } else {
            // From what those round it have, so that all find the same way of doing it.
            const float *near = SPAN(o->in, i * w, w);
            copy(x, near, w * sizeof *x);
            settle_least(o->j, AT(o->from, i), x, o->parts, o->stage, a, near, 5.f, 10);
        }
    }
}
/// The body moved, all frames, so that every stay of `runs` holds. `times`: each looks again at what touches once the last has put it there.
void touch_settle(Mem *mem, Clip *c, const Settling *j, RestParts parts, const Stage *stage, Stays runs, const TouchAsk *ask, int times, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    size_t n = c->frames.n, feet = 0, w = j->n;
    float fps = c->fps, size = j->size, from = ask->start * fps, to = ask->end * fps;
    Touching o = {.m = m, .c = c, .j = j, .parts = parts, .stage = stage, .runs = runs, .ask = ask, .n = n, .turns = c->looped ? n - 1 : 0, .size = size, .fade = mostf(ask->fade * fps, 1.f),
        // A hand that is told to rest is laid down; one that was found there keeps to how it is held.
        .named = ask->parts.n > 0, .drift.fps = fps, .wide = whole((double)mostf(roundf(fps * 0.09f * sqrtf(size)), 1.f))};
    for (size_t i = 0; i < n; i++) {
        PUSH(m, o.start, rig_where(m, j->f, c->frames.p[i]));
        float x = (float)i, a = from < 0.5f ? 1.f : easef(1.f - (from - x) / o.fade), b = to > (float)n - 1.5f ? 1.f : easef(1.f - (x - to) / o.fade);
        PUSH(m, o.clear, leastf(a, b));
    }
    // A walk on the spot: the ground goes by under it.
    for (size_t i = 0; i < runs.n; i++) feet += AT(parts, runs.p[i].part).kind == REST_FOOT;
    if (feet) ground_stands(m, j->f, c, false, &o.drift.way);
    for (size_t i = 0; i < n; i++) for (size_t p = 0; p < parts.n; p++) PUSH(m, o.leads, leading(&o, i, p));
    for (int time = 0; time < times; time++) {
        Mem once;
        mem_open(&once);
        o.m = &once;
        o.time = time;
        o.lies = touch_lie(&once, j, c, parts, stage, false, threads);
        o.paths = (Paths){0};
        o.beside = o.steps = (FloatsList){0};
        SIZED(&once, o.paths, runs.n);
        share(runs.n, 1, threads, make_path, &o);
        // A leg that goes through where a hand rests is let through: the hand would leap to its other side.
        for (size_t p = 0; p < parts.n; p++) { Floats v = {0}; SIZED(&once, v, n); FILL(v, 0.f); PUSH(&once, o.beside, v); }
        for (size_t r = 0; r < runs.n; r++) for (size_t k = 0; k < o.paths.p[r].deep.n; k++) AT(AT(o.beside, runs.p[r].part), wrap(runs.p[r].from + k, n)) = 1.f - easef(o.paths.p[r].deep.p[k] / (0.03f * size));
        size_t soft = place((double)roundf(o.fade));
        for (size_t p = 0; p < parts.n; p++) {
            Floats *v = &o.beside.p[p], low = {0};
            bool any = false;
            for (size_t i = 0; i < n; i++) any |= v->p[i] > 0.f;
            if (!any) continue;
            for (size_t i = 0; i < n; i++) { float x = 1.f; for (size_t k = i > soft ? i - soft : 0; k < n && k <= i + soft; k++) x = leastf(x, v->p[k]); PUSH(&once, low, x); }
            for (size_t i = 0; i < n; i++) { float x = -0.f; size_t many = 0; for (size_t k = i > soft ? i - soft : 0; k < n && k <= i + soft; k++) { x += low.p[k]; many++; } v->p[i] = x / (float)many; }
        }
        for (size_t p = 0; p < parts.n; p++) PUSH(&once, o.steps, steps_of(&once, p, runs, o.paths, n, o.turns, size, o.fade));
        // The whole body first goes where its rests have it on average, legs and seat before hands.
        Floats shift = {0};
        for (size_t i = 0; i < n; i++) {
            V3 s = v3(0.f, 0.f, 0.f);
            float all = 0.02f;
            for (size_t p = 0; p < parts.n; p++) {
                const Leading *l = led_by(&o, i, p);
                RestKind kind = parts.p[p].kind;
                for (size_t k = 0; k < l->n; k++) {
                    float by = l->c[k].by * (kind == REST_HAND || kind == REST_ELBOW || kind == REST_HEAD ? 0.12f : 1.f);
                    s = add(s, mul(moved_by(&o, &l->c[k], AT(AT(o.paths, l->c[k].k).middle, l->c[k].at)), by));
                    all += by;
                }
            }
            s = mul(s, 1.f / all);
            for (int k = 0; k < 3; k++) PUSH(&once, shift, s.c[k]);
        }
        o.shift = evened(&o, shift, 3, threads);
        o.by = (XfLists){0};
        o.asks = (SettleAsks){0};
        o.from = (Poses){0};
        o.x = (Floats){0};
        SIZED(&once, o.by, n);
        SIZED(&once, o.asks, n);
        share(n, 1, threads, moving, &o);
        share(n, 1, threads, asking, &o);
        Floats first = {0};
        SIZED(&once, first, w);
        for (size_t i = 0; i < n; i++) {
            Pose p = {0};
            SIZED(&once, p, c->frames.p[i].n);
            FILL(first, 0.f);
            for (size_t k = 0; k < 3; k++) AT(first, k) = AT(o.shift, i * 3 + k);
            settle_pose(j, c->frames.p[i], first.p, p);
            PUSH(&once, o.from, p);
        }
        SIZED(&once, o.x, n * w);
        FILL(o.x, 0.f);
        o.first = true;
        share(n, 1, threads, searching, &o);
        o.first = false;
        for (int turn = 0; turn < 6; turn++) {
            Floats near = evened(&o, o.x, w, threads), last = o.x;
            o.in = near;
            o.x = (Floats){0};
            SIZED(&once, o.x, n * w);
            share(n, 1, threads, searching, &o);
            // Done once none moves by half a tenth of a millimetre or a hundredth of a degree.
            bool done = true;
            for (size_t i = 0; i < n * w && done; i++) done = fabsf(last.p[i] - o.x.p[i]) < 2e-4f;
            if (done) break;
        }
        // A finger in the floor may come out of it straight or curled: from one frame that found the one to the next that found the other it
        // goes over a few. What of it that leaves in there is laid flat with the other fingers of a clip, `loose_lay`.
        Floats even = evened(&o, o.x, w, threads);
        for (size_t k = 0; k < w; k++) {
            if (!AT(j->finger, k)) continue;
            Ats leaps = {0};
            for (size_t i = 1; i < n; i++) if (fabsf(o.x.p[i * w + k] - o.x.p[(i - 1) * w + k]) > 0.17f) PUSH(&once, leaps, i);
            for (size_t i = 0; i < n; i++) {
                float far = FLT_MAX;
                for (size_t q = 0; q < leaps.n; q++) far = leastf(far, fabsf((float)i + 0.5f - (float)leaps.p[q]));
                float much = easef(2.f - far / (float)o.wide / 2.f), *x = &AT(o.x, i * w + k);
                if (much > 0.f) *x += (AT(even, i * w + k) - *x) * much;
            }
        }
        if (o.turns) copy(SPAN(o.x, o.turns * w, w), o.x.p, w * sizeof(float));
        Poses frames = {0};
        for (size_t i = 0; i < n; i++) {
            Pose p = {0};
            SIZED(mem, p, c->frames.p[i].n);
            settle_pose(j, o.from.p[i], SPAN(o.x, i * w, w), p);
            PUSH(mem, frames, p);
        }
        c->frames = frames;
        mem_close(&once);
    }
    mem_close(m);
}

/// How far off a rest was, in millimetres, and the frames it was deepest, highest and began to slide.
typedef struct { float sunk, floats, slid; size_t at[3]; } Told;
LIST(Told, Tolds);
static Tolds told_of(Mem *m, Lies lies, Stays runs, const Stage *stage, float size) {
    size_t n = lies.n;
    Tolds out = {0};
    for (size_t r = 0; r < runs.n; r++) {
        const Stay *s = &runs.p[r];
        Told o = {.at = {s->from, s->from, s->from}};
        V3 slid = v3(0.f, 0.f, 0.f);
        for (size_t i = s->from; i <= s->to; i++) {
            V3s at = AT(AT(lies, wrap(i, n)).at, s->part);
            Off low;
            if (!nearest_off(stage, s->on, at, 0.6f * size, &low)) continue;
            if (-low.far * 1e3f > o.sunk) { o.sunk = -low.far * 1e3f; o.at[0] = wrap(i, n); }
            if (low.far * 1e3f > o.floats) { o.floats = low.far * 1e3f; o.at[1] = wrap(i, n); }
            if (i >= s->to) continue;
            slid = add(slid, slipped(at, AT(AT(lies, wrap(i + 1, n)).at, s->part), stage, s->on, low.out, size).by);
            if (len(slid) * 1e3f > o.slid) { o.slid = len(slid) * 1e3f; o.at[2] = wrap(i, n); }
        }
        PUSH(m, out, o);
    }
    return out;
}
static float when_in(size_t i, float fps) { return roundf((float)i / fps * 100.f) / 100.f; }
static Json two(Mem *m, float a, float b) {
    LIST(Json, Two);
    Two v = {0};
    PUSH(m, v, member_real32(m, roundf(a * 10.f) / 10.f));
    PUSH(m, v, member_real32(m, roundf(b * 10.f) / 10.f));
    return (Json){.kind = JSON_LIST, .n = 2, .list = v.p};
}
/// Puts what rests where it rests. Says when and how far off it was, before and after.
bool touch_lay(Mem *mem, const Figure *f, Clip *c, const TouchAsk *ask, unsigned threads, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    bool ok = false;
    RestParts parts = rest_parts(m, f);
    Settling j;
    const char *bad = NULL;
    if (!parts.n || c->frames.n < 2) { *why = "touch() needs a body with bones named as a person's: a pelvis, thighs, hands"; goto end; }
    if (!settle_new(m, f, parts, &j, &bad)) { *why = rig_words(mem, "touch(): %s", bad); goto end; }
    Stage stage = stage_copy(m, stage_of(c));
    Flags asked = {0};
    for (size_t p = 0; p < parts.n; p++) PUSH(m, asked, !ask->parts.n);
    for (size_t k = 0; k < ask->parts.n; k++) {
        bool any = false;
        for (size_t p = 0; p < parts.n; p++) if (rest_is(&parts.p[p], ask->parts.p[k])) { any = true; asked.p[p] = 1; }
        if (any) continue;
        const char *all = "";
        for (size_t p = 0; p < parts.n; p++) all = rig_words(m, "%s%s%s", all, p ? ", " : "", parts.p[p].name);
        *why = rig_words(mem, "touch() knows no part named %s; this body has %s", ask->parts.p[k], all);
        goto end;
    }
    size_t n = c->frames.n, a = place((double)roundf(ask->start * c->fps)), b = place((double)roundf(ask->end * c->fps));
    if (b > n - 1) b = n - 1;
    c->frames = member_copies(mem, c->frames);
    rig_drive(m, f, c);
    Lies first = touch_lie(m, &j, c, parts, &stage, true, threads);
    Stays runs = {0}, found = touch_stays(m, first, parts, &stage, j.size, c->fps, ask->parts.n ? 0.f : 1.f, c->looped);
    if (!ask->parts.n) {
        for (size_t i = 0; i < found.n; i++) {
            Stay s = found.p[i];
            if (a != 0 || b != n - 1) { if (s.from < a) s.from = a; if (s.to > b) s.to = b; if (s.from >= s.to) continue; }
            PUSH(m, runs, s);
        }
    } else {
        for (size_t p = 0; p < parts.n && a < b; p++) {
            if (!asked.p[p]) continue;
            Ats votes = {0};
            SIZED(m, votes, stage.things.n + 1);
            FILL(votes, 0);
            for (size_t i = a; i <= b; i++) { const Lowest *l = &AT(AT(first, i).low, p); if (l->is) AT(votes, l->of)++; }
            PUSH(m, runs, (Stay){p, voted(votes), a, b});
        }
        // What else bears it stays where it is.
        for (size_t i = 0; i < found.n; i++) if (!asked.p[found.p[i].part]) PUSH(m, runs, found.p[i]);
    }
    bool sunk = false;
    for (size_t i = 0; i < n; i++) for (size_t p = 0; p < parts.n; p++) { const Lowest *l = &first.p[i].low.p[p]; sunk |= l->is && l->far < -0.002f * j.size; }
    if (!runs.n && !sunk) { *why = "touch() found nothing that rests on the floor or on what is in the clip: name what should, such as [\"knees\", \"hand_l\"]"; goto end; }
    for (size_t i = 1; i < runs.n; i++) for (size_t k = i; k > 0; k--) {
        Stay x = runs.p[k - 1], y = runs.p[k];
        if (x.part < y.part || (x.part == y.part && x.from <= y.from)) break;
        runs.p[k - 1] = y;
        runs.p[k] = x;
    }
    Tolds before = told_of(m, first, runs, &stage, j.size);
    touch_settle(mem, c, &j, parts, &stage, runs, ask, 3, threads);
    Tolds after = told_of(m, touch_lie(m, &j, c, parts, &stage, true, threads), runs, &stage, j.size);
    Jsons all = {0};
    for (size_t i = 0; i < runs.n; i++) {
        const Stay *s = &runs.p[i];
        JsonPairs o = {0};
        member_tell(mem, &o, "part", limb_said(rig_words(mem, "%s", parts.p[s->part].name)));
        member_tell(mem, &o, "on", limb_said(rig_words(mem, "%s", stage_name(&stage, s->on))));
        member_tell(mem, &o, "from", member_real32(mem, when_in(s->from, c->fps)));
        member_tell(mem, &o, "to", member_real32(mem, when_in(s->to < n - 1 ? s->to : n - 1, c->fps)));
        member_tell(mem, &o, "sank_mm", two(mem, before.p[i].sunk, after.p[i].sunk));
        member_tell(mem, &o, "floated_mm", two(mem, before.p[i].floats, after.p[i].floats));
        member_tell(mem, &o, "slid_mm", two(mem, before.p[i].slid, after.p[i].slid));
        PUSH(mem, all, limb_object(o));
    }
    member_did(mem, c, "touch", (Json){.kind = JSON_LIST, .n = all.n, .list = all.p});
    sole_helpers(m, f, c);
    ok = true;
end:
    mem_close(m);
    return ok;
}

// ---- how a finished clip's body meets what is round it
bool prop_busy(const Clip *c, Ats bones, size_t of, float t) {
    size_t at = place((double)roundf(t * c->fps));
    for (size_t i = 0; i < c->props.n; i++) {
        const Prop *p = &c->props.p[i];
        if (p->thing == NO_BONE || p->thing + 1 != of) continue;
        for (size_t k = 0; k < p->led.n; k++) for (size_t b = 0; b < bones.n; b++) if (bones.p[b] == p->led.p[k].limb[0] && at < p->led.p[k].by.n && p->led.p[k].by.p[at] > 0.f) return true;
    }
    return false;
}
#define FIX_TOUCH "touch() puts what rests on its surface and keeps it there"
typedef struct { Mem *m; const Figure *f; const Clip *c; RestParts parts; const Settling *j; Lies lies; Stays runs; Tolds told; float big; RigFindings out; } Amiss;
static void found(Amiss *w, bool error, const char *said, const char *fix) { PUSH(w->m, w->out, (RigFinding){.check = "touch", .error = error, .message = said, .fix = fix}); }
static bool on_top(const Amiss *w, const Stay *s, size_t i, float far) {
    V3s at = AT(AT(w->lies, wrap(i, w->lies.n)).at, s->part);
    for (size_t k = 0; k < at.n; k++) { Off o; if (stage_from(stage_of(w->c), s->on, at.p[k], far, &o) && o.out.c[2] > 0.5f) return true; }
    return false;
}
static int limb_named(const char *name) { static const char *const L[4] = {"hand_l", "hand_r", "foot_l", "foot_r"}; for (int k = 0; k < 4; k++) if (!strcmp(L[k], name)) return k; return -1; }
/// A stay cut down to when it is one. False: it is none.
static bool cut_down(const Amiss *w, Stay *s) {
    const Clip *c = w->c;
    size_t n = w->lies.n;
    float size = w->j->size;
    RestKind kind = AT(w->parts, s->part).kind;
    // What rolls or falls slides by intent.
    for (size_t i = s->from; i <= s->to; i++) if (clip_tossed(c, i)) return false;
    // Borne by its hands, or crawling flat, a seat or a knee goes along what it is on: only the rest before that or after it counts.
    if (kind == REST_KNEE || kind == REST_ELBOW || kind == REST_SEAT || kind == REST_BACK) {
        size_t from = s->from;
        while (from <= s->to && clip_borne(c, wrap(from, n)) != BORNE_NONE) from++;
        if (from > s->to) return false;
        size_t to = from;
        while (to < s->to && clip_borne(c, wrap(to + 1, n)) == BORNE_NONE) to++;
        s->from = from;
        s->to = to;
    }
    if (s->to <= s->from) return false;
    if (!s->on) return true;
    // A foot that goes by the side of a step does not stand on it.
    if (kind == REST_FOOT && !on_top(w, s, (s->from + s->to) / 2, 0.03f * mostf(size, 0.4f))) return false;
    // Nor does a knee by the side of a bench rest on it, once its body has got up from there; nor one that comes down onto a step, or a hand
    // onto a rail, before it is on it. The face of the next step, a hair before the toes, is not what a foot comes down on.
    if (kind != REST_KNEE && kind != REST_FOOT && kind != REST_HAND) return true;
    float near = 0.012f * size;
#define OFF_IT(i) ({ const Lowest *l_ = &AT(AT(w->lies, wrap((i), n)).low, s->part); kind == REST_FOOT ? !on_top(w, s, (i), near) : !l_->is || (kind == REST_KNEE ? l_->out.c[2] < 0.5f : l_->far > near); })
    while (s->from < s->to && OFF_IT(s->from)) s->from++;
    while (s->to > s->from && OFF_IT(s->to)) s->to--;
#undef OFF_IT
    // One that catches an edge slaps onto it and is drawn to the lip: it rests from when it has hold.
    int limb = kind == REST_KNEE ? -1 : limb_named(AT(w->parts, s->part).name);
    for (size_t k = 0; k < c->roam.grips.n && limb >= 0 && limb < 2; k++) {
        const GripTime *g = &c->roam.grips.p[k];
        float a = g->from * c->fps, b = g->to * c->fps;
        if (g->limb != (size_t)limb || !(a <= (float)s->to && b >= (float)s->from)) continue;
        size_t from = place((double)ceilf(a)), to = place((double)b);
        if (from < s->from) from = s->from;
        if (to > s->to) to = s->to;
        s->from = from;
        s->to = to > from ? to : from;
        break;
    }
    return true;
}
static bool busy_with(const Amiss *w, Ats bones, size_t p, size_t on, size_t i) { return w->parts.p[p].kind == REST_HAND && w->c->props.n && prop_busy(w->c, bones, on, (float)i / w->c->fps); }
static void part_wrong(Amiss *w, Mem *own, size_t p) {
    const RestPart *part = &w->parts.p[p];
    const Clip *c = w->c;
    const Stage *stage = stage_of(c);
    Mem *m = w->m;
    float big = w->big;
    bool foot = part->kind == REST_FOOT;
    // What a hand has hold of it is in by a hair, and runs along as it comes and goes.
    Ats bones = {0};
    if (part->kind == REST_HAND && c->props.n) for (size_t k = 0; k < part->skin.n; k++) { size_t b = part->skin.p[k].on.c[0].bone, up = AT(w->f->joints, b).parent; PUSH(own, bones, b); if (up != NO_BONE) PUSH(own, bones, up); }
    // The deepest it ever is, resting or not.
    size_t deep = NO_BONE;
    float least_ = 0.f;
    for (size_t i = 0; i < w->lies.n; i++) {
        const Lowest *l = &w->lies.p[i].low.p[p];
        if (!l->is || (foot && !l->of) || busy_with(w, bones, p, l->of, i)) continue;
        if (deep == NO_BONE || rank(l->far) < rank(least_)) { deep = i; least_ = l->far; }
    }
    if (deep != NO_BONE && least_ < -0.012f * big) {
        // Of a hand, the finger.
        const Lowest *l = &w->lies.p[deep].low.p[p];
        const char *bone = AT(w->f->joints, AT(part->skin, l->at).on.c[0].bone).name, *which = part->kind == REST_HAND && !starts_with(bone, "hand") ? rig_words(m, "%s (%s)", part->name, bone) : part->name;
        found(w, l->far < -0.03f * big, rig_words(m, "%s is %.1f cm into %s at %s s", which, (double)(-l->far * 100.f), stage_name(stage, l->of), rig_num(m, when_in(deep, c->fps))), FIX_TOUCH);
    }
    // What has hold of a rung or an edge is on it, all the while.
    int limb = limb_named(part->name);
    size_t off = NO_BONE;
    float most_ = 0.f;
    for (size_t k = 0; k < c->roam.grips.n && limb >= 0; k++) {
        const GripTime *g = &c->roam.grips.p[k];
        if (g->limb != (size_t)limb) continue;
        size_t to = place((double)floorf(g->to * c->fps));
        for (size_t i = place((double)ceilf(g->from * c->fps)); i <= to && i < w->lies.n; i++) { const Lowest *l = &w->lies.p[i].low.p[p]; float far = l->is ? l->far : 0.5f * w->j->size; if (off == NO_BONE || rank(far) >= rank(most_)) { off = i; most_ = far; } }
    }
    if (off != NO_BONE && most_ > 0.02f * big)
        found(w, most_ > 0.05f * big, rig_words(m, "%s is %.1f cm beside what it holds at %s s", part->name, (double)(most_ * 100.f), rig_num(m, when_in(off, c->fps))),
            "out of its reach, or moved by what came after: a lower `rung`, `high`, a slower or shorter move; or leave that limb out of what is keyed on top");
    size_t slid = NO_BONE, over = NO_BONE;
    for (size_t r = 0; r < w->runs.n; r++) {
        const Stay *s = &w->runs.p[r];
        if (s->part != p || (foot && !s->on) || busy_with(w, bones, p, s->on, (s->from + s->to) / 2)) continue;
        if (slid == NO_BONE || rank(w->told.p[r].slid) >= rank(w->told.p[slid].slid)) slid = r;
        if (over == NO_BONE || rank(w->told.p[r].floats) >= rank(w->told.p[over].floats)) over = r;
    }
    if (slid == NO_BONE) return;
    const Stay *s = &w->runs.p[slid];
    const Told *t = &w->told.p[slid];
    if (t->slid > (part->kind == REST_ELBOW || part->kind == REST_BACK || part->kind == REST_SEAT ? 60.f : 30.f) * big)
        found(w, t->slid > 80.f * big, rig_words(m, "%s slides %.1f cm on %s while it rests, from %s s", part->name, (double)(t->slid / 10.f), stage_name(stage, s->on), rig_num(m, when_in(s->from, c->fps))), FIX_TOUCH);
    s = &w->runs.p[over];
    t = &w->told.p[over];
    if ((part->kind == REST_KNEE || part->kind == REST_SEAT) && c->roam.under == UNDER_NONE && t->floats > 20.f * big)
        found(w, false, rig_words(m, "%s is %.1f cm over %s at %s s, where it should rest", part->name, (double)(t->floats / 10.f), stage_name(stage, s->on), rig_num(m, when_in(t->at[1], c->fps))), FIX_TOUCH);
}
/// What is wrong with it: hands, knees and the rest in a surface, over it while they rest on it, or sliding on it.
RigFindings touch_wrong(Mem *mem, const Figure *f, const Clip *c, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Amiss w = {.m = mem, .f = f, .c = c, .parts = rest_parts(m, f)};
    Settling j;
    const char *why;
    if (!settle_new(m, f, w.parts, &j, &why) || !w.parts.n || c->frames.n < 3) { mem_close(m); return w.out; }
    w.j = &j;
    w.big = mostf(j.size, 0.4f);
    w.lies = touch_lie(m, &j, c, w.parts, stage_of(c), false, threads);
    Stays all = touch_stays(m, w.lies, w.parts, stage_of(c), j.size, c->fps, 0.5f, c->looped);
    for (size_t i = 0; i < all.n; i++) if (cut_down(&w, &all.p[i])) PUSH(m, w.runs, all.p[i]);
    w.told = told_of(m, w.lies, w.runs, stage_of(c), j.size);
    // How high it is while it comes down and gets up says nothing: only the time between counts.
    size_t edge = place((double)roundf(c->fps * 0.2f * sqrtf(j.size)));
    for (size_t r = 0; r < w.runs.n; r++) {
        const Stay *s = &w.runs.p[r];
        Told *t = &w.told.p[r];
        t->floats = 0.f;
        t->at[1] = s->from;
        for (size_t i = s->from + edge; i + edge < s->to + 1; i++) { const Lowest *l = &AT(AT(w.lies, wrap(i, w.lies.n)).low, s->part); if (l->is && l->far * 1e3f > t->floats) { t->floats = l->far * 1e3f; t->at[1] = wrap(i, w.lies.n); } }
    }
    for (size_t p = 0; p < w.parts.n; p++) part_wrong(&w, m, p);
    // Names of this figure's parts go with its own list.
    mem_close(m);
    return w.out;
}
V2Lists touch_carriers(Mem *mem, const Figure *f, const Clip *c, float near, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    RestParts all = rest_parts(m, f), parts = {0};
    V2Lists out = {0};
    Settling j;
    const char *why;
    for (size_t i = 0; i < all.n; i++) if (all.p[i].kind != REST_FOOT) PUSH(m, parts, all.p[i]);
    if (settle_new(m, f, parts, &j, &why) && parts.n && faces_of(&f->mesh)) {
        Lies lies = touch_lie(m, &j, c, parts, stage_of(c), false, threads);
        for (size_t i = 0; i < lies.n; i++) {
            V2s o = {0};
            for (size_t p = 0; p < parts.n; p++) {
                const Lowest *l = &lies.p[i].low.p[p];
                V3s at = lies.p[i].at.p[p];
                Off is;
                if (l->is && l->far < near) for (size_t k = 0; k < at.n; k++) if (stage_off(stage_of(c), at.p[k], near, &is)) PUSH(mem, o, (V2){{at.p[k].c[0], at.p[k].c[1]}});
            }
            PUSH(mem, out, o);
        }
    }
    mem_close(m);
    return out;
}
