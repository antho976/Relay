// What hangs from a belt swings: a scabbard, a pouch, a flask. Each is a stiff thing on a strap, so it lags behind the hips, goes on when they
// stop and comes to rest under its own weight. src/rig/pend.rs in C.
#include "over/in.h"
#define rank64 move_rank64                                   // cloth/in.h has one too
#include "motion/move.h"
#undef rank64

#define PULL 9.81f
#define GAP 0.003f                                           // how near what is under it comes, metres
#define OUT 0.28f                                            // how far out one looks for what would be over it
#define LIFT 0.4f                                            // how far up out of a thing it is lifted at most
#define GIVE 0.035f                                          // how far its straps let it off the belt
#define FURTHEST 1.45f                                       // how far it swings from the way it hangs on the belt, about
/// So many places all over it are asked of the seat and the floor: with 28 the edge of a bench went 28 mm into it between two.
enum { EVERY = 220, SLICES = 14, STEPS = 8, SETTLES = 1000000 };

typedef struct { V3 at; float made; } Inner;
LIST(Inner, Inners);
/// One thing that hangs, as it was made, from where it is hung: `out` away from the body; places on its inner side with how deep each lay when
/// it was made, and some all over it; how fast it swings by itself, radians a second, squared; the triangles it keeps clear of, and their points.
typedef struct { bool is; size_t joint, base; Trs rest; V3 out; Inners inner; V3s all; float quick; Tris tris; Ids pts; } Thing;
LIST(Thing, Things);

/// So many of the points, each as far from the others as can be.
static V3s some_of(Mem *m, V3s of, size_t n) {
    V3s o = {0};
    if (!of.n) return o;
    size_t low = 0;
    for (size_t i = 1; i < of.n; i++) if (rank(of.p[i].c[2]) < rank(of.p[low].c[2])) low = i;
    PUSH(m, o, of.p[low]);
    Floats far = {0};
    SIZED(m, far, of.n);
    for (size_t i = 0; i < of.n; i++) far.p[i] = len(sub(of.p[i], of.p[low]));
    while (o.n < n) {
        size_t i = 0;
        for (size_t k = 1; k < far.n; k++) if (rank(far.p[k]) >= rank(far.p[i])) i = k;
        if (far.p[i] < 1e-3f) break;
        V3 p = of.p[i];
        PUSH(m, o, p);
        for (size_t k = 0; k < far.n; k++) far.p[k] = leastf(far.p[k], len(sub(of.p[k], p)));
    }
    return o;
}
/// How deep a place is under what lies outside of it.
static float deep_of(const Bvh *tree, V3 p, V3 out) { Hit h; return bvh_ray(tree, add(p, mul(out, OUT)), mul(out, -1.f), OUT, &h) ? OUT - h.t : 0.f; }

static Thing thing_of(Mem *m, const Figure *f, const PendOf *h, Pose rest, Words names, unsigned threads) {
    Thing o = {.joint = h->joint, .base = h->base, .rest = AT(rest, h->joint), .out = unit(cross(v3(0.f, 0.f, 1.f), h->along))};
    Trs at = o.rest;
    // It and all that hangs on its bone; and arms, which go past it and are not in its way.
    static const char *const ARMS[6] = {"clavicle", "upperarm", "lowerarm", "hand", "head", "neck"};
    Flags own = {0}, arm = {0}, seen = {0};
    SIZED(m, own, f->joints.n);
    SIZED(m, arm, f->joints.n);
    for (size_t j = 0; j < own.n; j++) {
        size_t p = f->joints.p[j].parent;
        own.p[j] = j == h->joint || (p != NO_BONE && AT(own, p));
        arm.p[j] = p != NO_BONE && AT(arm, p);
        for (int w = 0; w < 6; w++) arm.p[j] |= begins(AT(names, j), ARMS[w]);
    }
    ZEROES(m, seen, f->mesh.at.n);
    for (size_t c = 0; c < f->mesh.corners.n; c++) AT(seen, f->mesh.corners.p[c]) = 1;
    V3s pts = {0}, spread = {0};
    float far = 0.f, lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t v = 0; v < seen.n; v++) if (seen.p[v] && AT(own, most_of(&AT(f->skin, v)))) {
        V3 p = sub(f->mesh.at.p[v], at.t);
        PUSH(m, pts, p);
        far = mostf(far, len(p)); lo = leastf(lo, p.c[2]); hi = mostf(hi, p.c[2]);
        if (len(p) > 0.07f) PUSH(m, spread, p);
    }
    if (pts.n < 4) return o;
    // Its straps hold it at the slope it has, so it is as if its weight were straight under where it hangs. Where that is, is told slice by
    // slice: a mesh has most of its points where its detail is, not its weight.
    Box3 slices[SLICES];
    for (int s = 0; s < SLICES; s++) slices[s] = (Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t i = 0; i < pts.n; i++) {
        size_t s = place((double)((pts.p[i].c[2] - lo) / mostf(hi - lo, 1e-6f) * (float)SLICES));
        Box3 *b = &SPOT(slices, s < SLICES ? s : SLICES - 1);
        b->lo = lower(b->lo, pts.p[i]); b->hi = upper(b->hi, pts.p[i]);
    }
    float n = 0.f, depth = -0.f, turns = -0.f;
    for (int s = 0; s < SLICES; s++) if (slices[s].lo.c[0] <= slices[s].hi.c[0]) { V3 p = mul(add(slices[s].lo, slices[s].hi), 0.5f); n += 1.f; depth += -p.c[2]; turns += dot(p, p); }
    depth = mostf(depth / n, 0.03f);
    turns = mostf(turns / n, 1e-3f);
    o.quick = leastf(PULL * depth / turns, 220.f);
    Ids part = dress_layer(&f->mesh, "part");
    Tris all = dress_tris(m, &f->mesh);
    Keyeds by = {0}, spare = {0};
    for (size_t t = 0; t < all.n; t++) {
        bool in_way = true, off = true;
        for (int k = 0; k < 3; k++) {
            size_t j = most_of(&AT(f->skin, all.p[t].v[k]));
            in_way = in_way && !AT(own, j) && !AT(arm, j);
            // Nothing further off than it and a leg are long comes to it.
            off = off && len(sub(AT(f->mesh.at, all.p[t].v[k]), at.t)) > far + 0.75f;
        }
        if (in_way && !off) PUSH(m, by, (Keyed){part.n ? AT(part, t) : 0, (uint32_t)t});
    }
    sort_keyed(m, &by, &spare, threads);
    V3s inner = {0};
    for (size_t i = 0; i < h->inner.n; i++) if (h->inner.p[i].c[2] < -0.05f && len(h->inner.p[i]) > 0.07f) PUSH(m, inner, h->inner.p[i]);
    for (size_t from = 0, to; from < by.n; from = to) {
        Tris own_ = {0};
        for (to = from; to < by.n && by.p[to].key == by.p[from].key; to++) PUSH(m, own_, all.p[by.p[to].v]);
        // What lay over it when it was made, a cloak, is not to be over it by a mistake.
        Bvh tree = tree_of(m, f->mesh.at, own_, threads);
        size_t over = 0;
        for (size_t i = 0; i < inner.n; i++) over += deep_of(&tree, trs_point(&at, inner.p[i]), o.out) > 0.012f;
        if (over * 4 <= inner.n) for (size_t t = 0; t < own_.n; t++) PUSH(m, o.tris, own_.p[t]);
    }
    if (!o.tris.n) return o;
    Bvh tree = tree_of(m, f->mesh.at, o.tris, threads);
    for (size_t i = 0; i < inner.n; i++) { float d = deep_of(&tree, trs_point(&at, inner.p[i]), o.out); if (d < 0.012f) PUSH(m, o.inner, (Inner){inner.p[i], d}); }
    Ids place_ = {0};
    ZEROES(m, place_, f->mesh.at.n);
    for (size_t t = 0; t < o.tris.n; t++) for (int k = 0; k < 3; k++) AT(place_, o.tris.p[t].v[k]) = 1;
    for (size_t v = 0; v < place_.n; v++) if (place_.p[v]) { place_.p[v] = (uint32_t)o.pts.n; PUSH(m, o.pts, (uint32_t)v); }
    for (size_t t = 0; t < o.tris.n; t++) for (int k = 0; k < 3; k++) o.tris.p[t].v[k] = AT(place_, o.tris.p[t].v[k]);
    o.all = some_of(m, spread, EVERY);
    o.is = true;
    return o;
}

/// How it is at a moment: turned, turning, and off its belt.
typedef struct { Quat r; V3 w; float off; } Now;
LIST(Now, Nows);
/// What it hangs from at either end of a step: how it would hang, and what is round it.
typedef struct { const Trs *hang[2]; const Bvh *tree[2]; } Ends;
static V3 flat_to(V3 v, V3 a) { return sub(v, mul(a, dot(v, a))); }
static Quat turned_by(Quat r, V3 by) { float a = len(by); return a < 1e-9f ? r : quat_norm(quat_mul(quat_axis(by, a), r)); }
static Quat as_made(const Thing *t, Quat r) { return quat_norm(quat_mul(r, quat_inv(t->rest.r))); }
/// Away from the body, as that stands now.
static V3 way_of(const Thing *t, const Trs *hang) { return quat_turn(as_made(t, hang->r), t->out); }

/// Turned out of all it is in.
static void clear_of(const Thing *t, Now *now, Ends e, float u, float h, const Stage *stage) {
    Trs hang = trs_mix(e.hang[0], e.hang[1], u), here = TRS_HERE, back = trs_from(&here, &hang), to[2];
    V3 out = way_of(t, &hang), ways[2];
    // A place of now, as it lies to the body at either end of the step.
    for (int k = 0; k < 2; k++) { to[k] = trs_then(e.hang[k], &back); ways[k] = way_of(t, e.hang[k]); }
    // Between a leg and the seat beside it each turns it back into the other, less every time: where it is out of both takes a few turns.
    // Where it never is, the strap gives: it goes off the leg, and the seat has the turning of it.
    bool given = false;
    for (int turns = 0; turns < 16; turns++) {
        V3 from = add(hang.t, mul(out, now->off)), r = from, n = from;
        float d = 0.f;
        bool any = false;
        for (size_t i = 0; !given && i < t->inner.n; i++) {
            V3 a = quat_turn(now->r, t->inner.p[i].at), q = add(from, a);
            #define DEEP_AT(k) deep_of(e.tree[k], trs_point(&to[k], q), ways[k])
            float x = u >= 1.f ? DEEP_AT(1) : DEEP_AT(0) * (1.f - u) + DEEP_AT(1) * u;
            if (x <= 0.f) continue;
            x = x + GAP - t->inner.p[i].made;
            if (x > 1e-4f && (!any || x > d)) { any = true; d = x; r = a; n = out; }
        }
        for (size_t i = 0; i < t->all.n; i++) {
            V3 a = quat_turn(now->r, t->all.p[i]), p = add(from, a);
            Off o;
            if (!stage_off(stage, p, 0.02f, &o)) continue;
            // It hangs from above, so up is the way out of what it is in: the nearest side of a bench is this one for its middle and that
            // one for its end, and it would stay in it between the two.
            Hit hit;
            bool over = o.of != 0 && !(o.far > 0.f) && bvh_ray(&AT(stage->things, o.of - 1)->tree, add(p, v3(0.f, 0.f, LIFT)), v3(0.f, 0.f, -1.f), LIFT, &hit);
            float x = over ? GAP + LIFT - hit.t : GAP - o.far;
            if (x > 1e-4f && (!any || x > d)) { any = true; d = x; r = a; n = over ? v3(0.f, 0.f, 1.f) : o.out; }
        }
        if (!any) break;
        V3 about = cross(r, n);
        float arm = len(about), by;
        bool off_leg = n.c[0] == out.c[0] && n.c[1] == out.c[1] && n.c[2] == out.c[2];
        if (off_leg && (arm < 0.05f || (turns > 5 && now->off < GIVE))) {
            if (now->off >= GIVE) given = true; else now->off = leastf(now->off + d, GIVE);
            continue;
        }
        if (!off_leg && arm < 0.3f * len(r)) {
            // It stands on its end: it tips over the way it leans, or away from the body, as far as makes it so much shorter.
            about = unit(arm > 0.01f ? about : cross(r, out));
            by = leastf(sqrtf(2.f * d / mostf(len(r), 0.05f)), 0.35f);
        } else { about = mul(about, 1.f / arm); by = leastf(d / arm, 0.2f); }
        now->r = turned_by(now->r, mul(about, by));
        // It is carried along by what pushes it, and does not spring off.
        float goes = leastf(by / h * 0.12f, 3.f), has = dot(now->w, about);
        if (has < goes) now->w = add(now->w, mul(about, goes - has));
    }
}
static void step_of(const Thing *t, Now *now, Ends e, float u, V3 pull, V3 spun, float h, float thick, const Stage *stage) {
    Trs hang = trs_mix(e.hang[0], e.hang[1], u);
    Quat mine = as_made(t, now->r), belt = as_made(t, hang.r);
    V3 down = quat_turn(mine, v3(0.f, 0.f, -1.f)), gain = mul(cross(down, pull), t->quick / PULL), up = mul(down, -1.f);
    // Its strap turns it round with the belt, looser than a hand would.
    V3 a = flat_to(quat_turn(mine, t->out), up), b = flat_to(quat_turn(belt, t->out), up);
    if (len(a) > 0.1f && len(b) > 0.1f) gain = add(gain, mul(up, atan2f(dot(cross(unit(a), unit(b)), up), dot(unit(a), unit(b))) * 90.f));
    // It rubs on what it lies on, which goes with the belt.
    float slows = 2.f * 0.32f * sqrtf(t->quick) * thick;
    gain = sub(gain, mul(sub(now->w, mul(spun, 0.55f)), slows));
    float turns = dot(now->w, up);
    gain = sub(gain, mul(up, (turns - dot(spun, up)) * 7.f));
    now->w = add(now->w, mul(gain, h));
    now->w = mul(now->w, leastf(14.f / mostf(len(now->w), 1e-6f), 1.f));
    now->r = turned_by(now->r, mul(now->w, h));
    now->off = mostf(now->off - 0.25f * h, 0.f);
    // As far as its strap lets it.
    down = quat_turn(as_made(t, now->r), v3(0.f, 0.f, -1.f));
    V3 held = quat_turn(belt, v3(0.f, 0.f, -1.f));
    float past = acosf(withinf(dot(down, held), -1.f, 1.f)) - FURTHEST;
    if (past > 0.f) {
        V3 about = unit(cross(down, held));
        now->r = turned_by(now->r, mul(about, past));
        now->w = sub(now->w, mul(about, leastf(dot(now->w, about), 0.f)));
    }
    clear_of(t, now, e, u, h, stage);
}

LIST(Bvh, Bvhs);
typedef struct { const Thing *t; const Figure *f; Poses frames; Mem *m; const Bvh *first; Pose base; Bvhs trees; } Moving1;
static void moved_some(void *of, size_t from, size_t to) {
    Moving1 *w = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        Pose p = AT(w->frames, i);
        V3s at = rig_points(&own, w->f, p, w->t->pts);
        Tri3s tris = {0};
        SIZED(&own, tris, w->t->tris.n);
        for (size_t t = 0; t < tris.n; t++) tris.p[t] = tri_at(at, w->t->tris.p[t]);
        Bvh b = {SAME_OF(w->m, w->first->nodes), w->first->order, SAME_OF(w->m, w->first->tris)};
        bvh_moved(&b, tris);
        AT(w->trees, i) = b;
        Pose g = rig_where(&own, w->f, p);
        AT(w->base, i) = AT(g, w->t->base);
        mem_close(&own);
    }
}
typedef struct { const Thing *t; Nows out; Pose hangs; const Moving1 *w; float h; const Stage *stage; } Clearing;
static void clear_some(void *of, size_t from, size_t to) {
    Clearing *w = of;
    for (size_t i = from; i < to; i++) {
        const Trs *g = &AT(w->hangs, i);
        const Bvh *b = &AT(w->w->trees, i);
        clear_of(w->t, &AT(w->out, i), (Ends){{g, g}, {b, b}}, 1.f, w->h, w->stage);
    }
}
static V3 at_of(V3s v, int64_t i, bool round_) {
    int64_t n = (int64_t)v.n;
    i = round_ ? ((i % (n - 1)) + (n - 1)) % (n - 1) : i < 0 ? 0 : i > n - 1 ? n - 1 : i;
    return AT(v, i);
}
static Pose frames_of(Mem *out_m, const Thing *t, const Figure *f, const Clip *c, unsigned threads) {
    Mem own_, *m = &own_;
    mem_open(m);
    size_t n = c->frames.n;
    bool round_ = clip_round(c) && n > 4;
    V3s at = rig_points(m, f, c->frames.p[0], t->pts);
    Bvh first = tree_of(m, at, t->tris, threads);
    Moving1 w = {.t = t, .f = f, .frames = c->frames, .m = m, .first = &first};
    SIZED(m, w.base, n);
    ZEROES(m, w.trees, n);
    share(n, 4, threads, moved_some, &w);
    Trs own = AT(f->joints, t->joint).rest;
    Pose hangs = {0};
    SIZED(m, hangs, n);
    for (size_t i = 0; i < n; i++) hangs.p[i] = trs_then(&w.base.p[i], &own);
    // How what it hangs from gathers speed, evened out: keys are not that exact. One whose root goes on in a round goes on past its end.
    V3 gone = round_ ? sub(hangs.p[n - 1].t, hangs.p[0].t) : v3(0.f, 0.f, 0.f);
    V3s way = {0}, next = {0}, pull = {0};
    SIZED(m, way, n); SIZED(m, next, n); SIZED(m, pull, n);
    for (size_t i = 0; i < n; i++) way.p[i] = sub(hangs.p[i].t, mul(gone, (float)i / (float)(n > 1 ? n - 1 : 1)));
    for (int r = 0; r < 2; r++) {
        for (int64_t i = 0; i < (int64_t)n; i++) next.p[i] = mul(add(add(at_of(way, i - 1, round_), at_of(way, i + 1, round_)), mul(at_of(way, i, round_), 2.f)), 0.25f);
        V3s x = way; way = next; next = x;
    }
    for (int64_t i = 0; i < (int64_t)n; i++) {
        V3 a = mul(sub(add(at_of(way, i - 1, round_), at_of(way, i + 1, round_)), mul(at_of(way, i, round_), 2.f)), c->fps * c->fps);
        a = mul(a, leastf(18.f / mostf(len(a), 1e-6f), 1.f));
        pull.p[i] = sub(v3(0.f, 0.f, -PULL), a);
    }
    const Stage *stage = stage_of(c);
    float h = 1.f / (c->fps * (float)STEPS);
    Now now = {hangs.p[0].r, v3(0.f, 0.f, 0.f), 0.f};
    // It hangs as it would before anything begins.
    size_t settles = place((double)(1.5f / h));
    Ends e = {{&hangs.p[0], &hangs.p[0]}, {&w.trees.p[0], &w.trees.p[0]}};
    for (size_t i = 0; i < settles && i < SETTLES; i++) step_of(t, &now, e, 0.f, v3(0.f, 0.f, -PULL), v3(0.f, 0.f, 0.f), h, 2.5f, stage);
    size_t laps = round_ ? place((double)mostf(ceilf(3.5f / mostf(clip_length(c), 0.1f)), 2.f)) : 1;
    Nows out = {0};
    SIZED(m, out, n);
    FILL(out, now);
    for (size_t lap = 0; lap < laps; lap++) {
        if (lap + 1 == laps) out.p[0] = now;
        for (size_t i = 1; i < n; i++) {
            const Trs *a = &hangs.p[i - 1], *b = &hangs.p[i];
            Quat q = quat_norm(quat_mul(b->r, quat_inv(a->r)));
            float s = q.c[3] < 0.f ? -1.f : 1.f;
            V3 spun = mul(v3(q.c[0], q.c[1], q.c[2]), 2.f * s * c->fps);
            e = (Ends){{a, b}, {&w.trees.p[i - 1], &w.trees.p[i]}};
            for (int k = 1; k <= STEPS; k++) {
                float u = (float)k / (float)STEPS;
                step_of(t, &now, e, u, add(mul(pull.p[i - 1], 1.f - u), mul(pull.p[i], u)), spun, h, 1.f, stage);
            }
            if (lap + 1 == laps) out.p[i] = now;
        }
    }
    // Where a round meets itself again what is left between its ends goes over all of it.
    if (round_) {
        Quat by = quat_norm(quat_mul(out.p[0].r, quat_inv(out.p[n - 1].r)));
        float off = out.p[0].off - out.p[n - 1].off;
        for (size_t i = 0; i < n; i++) {
            float u = (float)i / (float)(n - 1);
            out.p[i].r = quat_norm(quat_mul(quat_slerp(STILL, by, u), out.p[i].r));
            out.p[i].off += off * u;
        }
        // That has turned it back into the coat where it only just lay clear of it. Both ends are one pose, and stay so.
        Clearing l = {t, out, hangs, &w, h, stage};
        share(n, 4, threads, clear_some, &l);
    }
    Pose o = {0};
    SIZED(out_m, o, n);
    for (size_t i = 0; i < n; i++) {
        Trs x = {add(hangs.p[i].t, mul(way_of(t, &hangs.p[i]), out.p[i].off)), out.p[i].r, hangs.p[i].s};
        o.p[i] = trs_from(&x, &w.base.p[i]);
        o.p[i].s = own.s;
    }
    mem_close(m);
    return o;
}

typedef struct { const Thing *t; const Clip *c; PendBone *to; } One;
LIST(One, Ones);
typedef struct { Mem *m; const Figure *f; Ones all; unsigned threads; } Swinging;
static void swung_some(void *of, size_t from, size_t to) { Swinging *w = of; for (size_t i = from; i < to; i++) { One o = AT(w->all, i); *o.to = (PendBone){o.t->joint, frames_of(w->m, o.t, w->f, o.c, w->threads)}; } }
PendSwung pend_swung(Mem *m, const Figure *f, PendOfs hung, unsigned threads) {
    Pose rest = rig_stands(m, f);
    Words names = moved_plains(m, f);
    Things things = {0};
    for (size_t i = 0; i < hung.n; i++) { Thing t = thing_of(m, f, &hung.p[i], rest, names, threads); if (t.is) PUSH(m, things, t); }
    PendSwung o = {0};
    ZEROES(m, o, f->clips.n);
    Swinging w = {.m = m, .f = f, .threads = 1};
    for (size_t k = 0; k < f->clips.n; k++) {
        const Clip *c = &f->clips.p[k];
        bool good = c->frames.n >= 2 && !baked_whole(c);
        for (size_t i = 0; good && i < c->frames.n; i++) good = c->frames.p[i].n == f->joints.n;
        if (!good) continue;
        ZEROES(m, o.p[k], things.n);
        for (size_t i = 0; i < things.n; i++) PUSH(m, w.all, (One){&things.p[i], c, &o.p[k].p[i]});
    }
    // One alone shares out its own frames.
    if (w.all.n < threads) { w.threads = threads; threads = 1; }
    share(w.all.n, 1, threads, swung_some, &w);
    return o;
}
void pend_onto(const PendSwung *s, Clips clips) {
    for (size_t k = 0; k < s->n && k < clips.n; k++) for (size_t i = 0; i < s->p[k].n; i++) {
        const PendBone *b = &s->p[k].p[i];
        for (size_t n = 0; n < b->at.n && n < clips.p[k].frames.n; n++) AT(clips.p[k].frames.p[n], b->joint) = b->at.p[n];
    }
}
