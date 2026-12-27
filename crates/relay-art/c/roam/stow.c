#include <float.h>
#include "roam/aloft.h"

// What a hand has in it while that hand has to climb: across the back, its handle up over the shoulder of that hand, as a sword is worn, and off
// the skin and all that is worn there. It goes there and comes from there over that shoulder.
static float ease(float x) { return soft01f(clamp01f(x)); }
/// The turn that takes one pair of ways that are square to each other to another.
static Quat framed(V3 a, V3 b, V3 x, V3 y) {
    Quat first = quat_between(a, x);
    b = quat_turn(first, b);
    return quat_norm(quat_mul(quat_axis(x, atan2f(dot(cross(b, y), x), dot(b, y))), first));
}
typedef struct { float lo, hi; } Span;
static Span span_of(V3s all, V3 from, V3 v) {
    Span o = {FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < all.n; i++) { float x = dot(sub(all.p[i], from), v); o.lo = leastf(o.lo, x); o.hi = mostf(o.hi, x); }
    return o;
}
static Span span(V3s all, V3 v) {
    Span o = {FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < all.n; i++) { float x = dot(all.p[i], v); o.lo = leastf(o.lo, x); o.hi = mostf(o.hi, x); }
    return o;
}
static float breadth(V3s own, V3 v) { Span s = span(own, v); return s.hi - s.lo; }
/// `bones`: those that things in the hand hang on; `on_it`: what is there already. None where it has no back or nothing to put there.
Stowed stow_of(Mem *m, const Doll *d, int k, Ats bones, const Stowed *on_it) {
    const Figure *f = d->f;
    const float size = d->size, g = SIDE_OF(k);
    Stowed none = {0}, o = {.is = true, .bone = NO_BONE};
    if (!d->has_arm[k]) return none;
    const size_t hand = d->arms[k][2];
    // The bone nearest the hand holds all of it.
    for (size_t i = 0; i < bones.n && o.bone == NO_BONE; i++) if (rig_under(f, bones.p[i], hand) && bones.p[i] != hand) o.bone = bones.p[i];
    if (o.bone == NO_BONE) return none;
    for (size_t p; (p = AT(f->joints, o.bone).parent) != NO_BONE && p != hand && rig_under(f, p, hand);) o.bone = p;
    if (!d->spine.n) return none;
    o.on = d->spine.p[d->spine.n - 1];
    Mesh hung;
    if (!hold_hung(m, f, o.bone, &hung)) return none;
    const Trs own_at = AT(d->rest, o.bone);
    V3s own = {0}, at = {0};
    for (size_t i = 0; i < hung.at.n; i++) PUSH(m, own, quat_turn(quat_inv(own_at.r), sub(hung.at.p[i], own_at.t)));
    if (!own.n) return none;
    // Its long way from the hand, and across that the way it is thinnest.
    V3 far = own.p[0];
    for (size_t i = 1; i < own.n; i++) if (rank(len(own.p[i])) >= rank(len(far))) far = own.p[i];
    const V3 long_ = unit(far), side = unit(cross(long_, fabsf(long_.c[0]) < 0.8f ? XWAY : YWAY));
    V3 thin = side;
    for (int i = 0; i < 18; i++) { V3 v = quat_turn(turn_by(long_, (float)i * 10.f), side); if (!i || rank(breadth(own, v)) < rank(breadth(own, thin))) thin = v; }
    // Its tip down past the other hip, flat on the back.
    const V3 down = unit(v3(-g * 0.42f, 0.f, -0.91f));
    const Quat first = framed(long_, thin, down, YWAY), from = quat_inv(own_at.r);
    // Of its two flat sides, or of any where it is round, the one that has the hand there with its fingers to the neck.
    const int ways = breadth(own, thin) > 0.8f * breadth(own, cross(long_, thin)) ? 12 : 2;
    Quat r = first;
    float best = 0.f;
    for (int i = 0; i < ways; i++) {
        Quat q = quat_norm(quat_mul(quat_axis(down, TAUf * (float)i / (float)ways), first));
        float to = -g * quat_turn(quat_norm(quat_mul(q, from)), d->hands[k].ahead).c[0];
        if (!i || rank(to) >= rank(best)) { r = q; best = to; }
    }
    const V3 shoulder = AT(d->rest, d->arms[k][0]).t;
    V3 grip = v3(g * 0.10f * size, 0.f, shoulder.c[2] + 0.13f * size);
    // What is held by its middle, a staff or a shield, has that on the middle of the back.
    const Span l = span(own, long_);
    if (-l.lo > 0.5f * l.hi) grip = sub(v3(0.f, 0.f, shoulder.c[2] - 0.12f * size), mul(down, (l.lo + l.hi) * 0.5f));
    // As far back as what is there of the body asks, all along it.
    for (size_t i = 0; i < own.n; i++) PUSH(m, at, add(grip, quat_turn(r, own.p[i])));
    const V3 across = cross(down, YWAY);
    const Span a = span_of(at, grip, down), w = span_of(at, grip, across);
    float front = FLT_MAX, rear = -FLT_MAX, back = -FLT_MAX;
    for (size_t i = 0; i < at.n; i++) { front = leastf(front, at.p[i].c[1]); rear = mostf(rear, at.p[i].c[1]); }
    for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
        const V3 p = f->mesh.at.p[i], v = sub(p, grip);
        const float x = dot(v, down), y = dot(v, across);
        if (!(x >= a.lo - 0.02f * size && x <= a.hi && y >= w.lo - 0.03f * size && y <= w.hi + 0.03f * size)) continue;
        bool arm = false;
        for (int s = 0; s < 2; s++) arm |= d->has_arm[s] && rig_under(f, f->skin.p[i].c[0].bone, d->arms[s][0]);
        if (!arm) back = mostf(back, p.c[1]);
    }
    if (back == -FLT_MAX) return none;
    back = on_it && on_it->is ? mostf(on_it->rear, back + 0.03f * size) + 0.005f * size : back + 0.03f * size;
    const Trs place_ = {add(grip, v3(0.f, back - front, 0.f)), r, {{1.f, 1.f, 1.f}}}, on = {AT(d->rest, o.on).t, AT(d->rest, o.on).r, {{1.f, 1.f, 1.f}}};
    o.at = trs_from(&place_, &on);
    o.rear = back - front + rear;
    o.long_ = quat_turn(quat_inv(on.r), down);
    o.tip = quat_turn(own_at.r, far);
    const size_t j = rig_joint(f, "head");
    if (j != NO_BONE) {
        V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        const Trs its = AT(d->rest, j);
        for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
            if (f->skin.p[i].c[0].bone != j) continue;
            V3 p = quat_turn(quat_inv(its.r), sub(f->mesh.at.p[i], its.t));
            for (int q = 0; q < 3; q++) { lo.c[q] = leastf(lo.c[q], p.c[q]); hi.c[q] = mostf(hi.c[q], p.c[q]); }
            o.has_head = true;
        }
        // Half as large as it is, and half as wide as a blade.
        float half = 0.f;
        for (int q = 0; q < 3; q++) half = mostf(half, (hi.c[q] - lo.c[q]) * 0.5f);
        o.head = j;
        o.mid = mul(add(lo, hi), 0.5f);
        o.room = leastf(half + 0.03f * size, 0.2f * size);
    }
    return o;
}
/// A hand's turn that takes the thing's long way through the head, less so that it goes by it on the side `over`, always that one: by the nearest
/// it would leap across. `v`: the head's middle from the hand.
static Quat past(const Stowed *s, Quat q, V3 v, float room, V3 over) {
    const V3 way = unit(quat_turn(q, s->tip)), to = unit(v);
    const float along = dot(way, to);
    if (along <= 0.f) return q;
    const V3 side = unit(sub(over, mul(to, dot(over, to))));
    V3 off = sub(way, mul(to, along));
    const float near = leastf(room / len(v), 0.95f), by = dot(off, side), aside = len(sub(off, mul(side, by))), least_ = sqrtf(mostf(near * near - aside * aside, 0.f));
    if (aside >= near || by >= least_) return q;
    off = add(off, mul(side, least_ - by));
    V3 new_ = add(off, mul(to, sqrtf(mostf(1.f - dot(off, off), 0.f))));
    return quat_norm(quat_mul(quat_between(way, unit(new_)), q));
}
static void set(Mem *m, const Stowed *s, const Doll *d, Pose p, const Trs *to) {
    const size_t u = AT(d->f->joints, s->bone).parent;
    if (u == NO_BONE) return;
    Pose g = rig_where(m, d->f, p);
    Trs o = trs_from(to, &AT(g, u));
    o.s = AT(p, s->bone).s;
    p.p[s->bone] = o;
}
static Trs plain(Trs t) { t.s = v3(1.f, 1.f, 1.f); return t; }
/// Put there in a pose.
void stow_onto(Mem *m, const Stowed *s, const Doll *d, Pose p) {
    Pose g = rig_where(m, d->f, p);
    Trs on = plain(AT(g, s->on)), to = trs_then(&on, &s->at);
    set(m, s, d, p, &to);
}
/// Back in the hand as it is at rest.
Pose stow_held(Mem *m, const Stowed *s, const Doll *d, int k, Pose p) {
    Pose o = member_copy(m, p);
    if (!d->has_arm[k]) return o;
    const size_t hand = d->arms[k][2];
    for (size_t j = 0; j < o.n; j++) if (j != hand && rig_under(d->f, j, hand) && rig_under(d->f, s->bone, j)) o.p[j] = AT(d->f->joints, j).rest;
    return o;
}
#define UP 0.33f
#define ON 0.50f
#define OFF 0.56f
#define CLEAR 0.74f
/// How the hand is turned at a moment of it, once its forearm is known.
typedef struct { const Stowed *s; const Doll *d; int k; float u; V3 fore, head, over; Quat from, to, hangs, last; } Turned;
static Quat hand_turned(const void *of, V3 ahead) {
    static const float EASY[3] = {8.f, 0.f, 14.f};
    const Turned *t = of;
    const float u = t->u;
    // Between the two the hand goes with its forearm: the short way round, however it hung.
    Quat own = doll_wrist(t->d, t->k, ahead, t->fore, EASY), q;
    if (u < UP) q = quat_slerp(quat_slerp(t->from, own, ease(u / UP / 0.6f)), t->hangs, ease((u / UP - 0.25f) / 0.75f));
    else if (u < OFF) q = quat_slerp(t->hangs, t->last, ease((u - UP) / (ON - UP)));
    else if (u < CLEAR) q = quat_slerp(t->last, own, ease((u - OFF) / (CLEAR - OFF)));
    else q = quat_slerp(own, t->to, ease((u - CLEAR) / (1.f - CLEAR)));
    // Up there it hangs behind, as it has to; and from the back the hand comes with nothing in it.
    if (t->s->has_head && u < UP) return quat_slerp(q, past(t->s, q, t->head, t->s->room, t->over), ease((UP - u) / (0.3f * UP)));
    return q;
}
/// Put away by one who stands, from `held` with it in the hand to `then` without: the hand goes out and up with the point hanging behind, in over
/// the shoulder until it lies on the back, lets go and comes back the way it went.
Poses stow_goes(Mem *m, const Stowed *s, const Doll *d, int k, Pose held, Pose then, size_t n, Floats *let) {
    Poses all = {0};
    *let = (Floats){0};
    if (!d->has_arm[k]) return all;
    const Figure *f = d->f;
    const size_t *arm = d->arms[k];
    const float size = d->size, g_ = SIDE_OF(k);
    // Where the thing is from the hand, and the hand from it.
    const Trs seen = plain(trs_from(&AT(d->rest, s->bone), &AT(d->rest, arm[2]))), here = TRS_HERE, back = trs_from(&here, &seen);
    held = member_copy(m, held);
    AT(held, 0) = AT(then, 0);
    const Trs from = member_at(f, held, arm[2]), to = member_at(f, then, arm[2]);
    const Quat unrest = quat_inv(AT(d->rest, arm[2]).r);
#define OF(q) quat_norm(quat_mul(q, unrest))
#define FROM_IT(x, y, z) add(shoulder, quat_turn(chest, mul(v3(g_ * (x), y, z), size)))
#define WAY(x, y, z) quat_turn(chest, unit(v3(g_ * (x), y, z)))
    for (size_t i = 0; i < n; i++) {
        const float u = (float)i / (float)n;
        Pose o = member_copy(m, held);
        for (size_t j = 0; j < o.n; j++) o.p[j] = trs_mix(&held.p[j], &AT(then, j), ease(u));
        AT(o, 0) = AT(then, 0);
        // The chest gives way to it.
        const float lean = ease(u / UP) * (1.f - ease((u - OFF) / (1.f - OFF)));
        member_give(d->rest, o, s->on, quat_norm(quat_mul(turn_by(ZWAY, -g_ * 9.f * lean), turn_by(XWAY, 7.f * lean))));
        Pose g = rig_where(m, f, o);
        const Quat chest = quat_norm(quat_mul(AT(g, s->on).r, quat_inv(AT(d->rest, s->on).r)));
        const V3 shoulder = AT(g, arm[0]).t;
        const Trs on = plain(AT(g, s->on)), lies = trs_then(&on, &s->at), last = trs_then(&lies, &back);
        const V3 over = FROM_IT(0.20f, 0.05f, 0.30f);
        const Quat hangs = quat_norm(quat_mul(quat_between(quat_turn(on.r, s->long_), WAY(0.10f, 0.62f, -0.78f)), last.r));
        // Off it a little up and out before it comes down. Up and down it goes before the shoulder and out from it, never close by it, where an
        // arm has no side to bend to.
        const V3 clear = FROM_IT(0.21f, -0.05f, 0.19f), rising = FROM_IT(0.29f, -0.20f, -0.02f), sinking = FROM_IT(0.24f, -0.18f, -0.08f);
        const float T[8] = {0.f, 0.55f * UP, UP, ON, OFF, CLEAR, CLEAR + 0.45f * (1.f - CLEAR), 1.f};
        const V3 P[8] = {from.t, rising, over, last.t, last.t, clear, sinking, to.t};
        Keys way = {0}, bends = {0};
        for (int q = 0; q < 8; q++) KEYV(way, (double)T[q], P[q].c);
        for (size_t q = 0; q < way.n; q++) if (way.p[q].t == 0. || way.p[q].t == 1.) way.p[q].ease = EASE_STOP;
        // Elbow behind as it hangs, under the hand as that goes by the shoulder, ahead as it is over it and up beside the ear as it is on the back.
        const V3 v = sub(limb_along3(way, (double)u, -1.), shoulder);
        const float far = leastf(len(v), doll_long(d, k) * 0.998f);
        const V3 w = unit(sub(AT(g, arm[2]).t, shoulder)), e = sub(AT(g, arm[1]).t, shoulder), was = sub(e, mul(w, dot(e, w)));
        const V3 own = unit(add(was, mul(quat_turn(chest, v3(g_ * 0.3f, 0.6f, 0.f)), 0.02f * size)));
        const V3 low = WAY(0.35f, 0.35f, -0.87f), ahead = WAY(0.65f, -0.72f, 0.10f), high = WAY(0.60f, -0.35f, 0.72f), B[8] = {own, low, ahead, high, high, ahead, low, own};
        for (int q = 0; q < 8; q++) KEYV(bends, (double)T[q], B[q].c);
        const V3 along = unit(v);
        V3 out = unit(limb_along3(bends, (double)u, -1.)), fore, side;
        out = unit(sub(out, mul(along, dot(out, along))));
        airborne_fore(d, k, along, far, out, &fore, &side);
        const V3 hand = add(shoulder, mul(along, far));
        Turned t = {.s = s, .d = d, .k = k, .u = u, .fore = side, .over = quat_turn(chest, v3(g_ * 0.5f, 0.f, 1.f)), .from = OF(from.r), .to = OF(to.r), .hangs = OF(hangs), .last = OF(last.r)};
        if (s->has_head) t.head = sub(trs_point(&AT(g, s->head), s->mid), hand);
        doll_reach(d, o, k, hand, out, side, (Turning){&t, hand_turned});
        const float gone = ease((u - ON) / (OFF - ON));
        // Where the hand does not quite get it there, it is slid the rest.
        Pose there = member_copy(m, o);
        stow_onto(m, s, d, there);
        o = stow_held(m, s, d, k, o);
        if (gone > 0.f && gone < 1.f) {
            Trs a = member_at(f, o, s->bone), b = member_at(f, there, s->bone), x = trs_mix(&a, &b, gone);
            set(m, s, d, there, &x);
        }
        PUSH(m, all, gone <= 0.f ? o : there);
        PUSH(m, *let, gone);
    }
    return all;
}
