// A world of bodies stepped through time: gravity, wind and water, contacts with friction, joints with limits and muscles, things that break
// and things that come to rest (Catto's soft steps). One thread solves, in one order.
#include "base/sort.h"
#include "physics/physics.h"
#include "physics/skin.h"
#include "physics/lying.h"

// Slower than this for a while, a thing is at rest.
#define STILL_V 0.02
#define STILL_W 0.06
#define STILL_FOR 0.35
enum { FLOOR = 1 << 30, PARTS = 64, WHOLES = 16, ALONE = 32 };        // less than ALONE to look at is done by one thread

typedef struct { uint32_t key[4], at; } Row;
LIST(Row, Rows);
LIST(D33, Mats);
typedef struct { size_t joint; D3 ra, rb; D33 give; } Held;
LIST(Held, Helds);
/// How two stood to each other when they were last looked at whole, what was looked for up to `most`, and which touches came of it.
typedef struct { uint64_t pair; DPose rel; double most; uint32_t from, many; } Look;
LIST(Look, Looks);
/// Where a touch holds, in the spaces of both, how far apart they were there and which way.
typedef struct { D3 a[4], b[4], n; double d[4]; } Anchor;
LIST(Anchor, Anchors);
/// What one part of the bodies is looked through with.
typedef struct { MeetRoom meet; PhTouches out; PhPoints over, all, seen; PhLongs hit; Ids of; D3s ways; SkinRoom skin; Looks looks; Anchors anchors; } Work;
struct WorldRoom {
    // Things that lie on their own skins (lying.h): how thick the air is between two at rest, 0 where bodies are the hulls they are made of.
    double hair, out, fastest; bool alone; Worns worn; Looks looks, looks_was; Anchors anchors, anchors_was;
    PhTouches old, kept; PhBodies bodies; PhJoints joints;
    PhLongs pairs; Ids live, up, moving; Keyeds order, spare; Mats turns, backs; Rows rows, rows2; Reals least;
    PhNows now; Flags alive; Helds ready; PhHits met; Work work[PARTS];
};
typedef struct { double bias, mass, impulse; } Soft;
static inline double scaled(const World *w, double x) { return w->room->hair > 0. ? x * (w->room->hair / PH_SKIN) : x; }
typedef struct { size_t body; Flags cut; } Cut;
LIST(Cut, Cuts);

// ---- weights and bodies
/// Its inertia about another point.
static D33 about(const Heft *h, D3 p) {
    D3 d = dsub(h->at, p); double l = ddot(d, d); D33 o;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o.r[i].c[j] = h->inertia.r[i].c[j] + h->mass * ((i == j ? l : 0.) - d.c[i] * d.c[j]);
    return o;
}
Heft heft_with(const Heft *a, const Heft *b) {
    double mass = a->mass + b->mass;
    if (mass <= 0.) return *a;
    D3 at = dmul(dadd(dmul(a->at, a->mass), dmul(b->at, b->mass)), 1. / mass);
    D33 x = about(a, at), y = about(b, at);
    return (Heft){mass, at, d33_add(&x, &y)};
}
PhBody phbody_new(Mem *m, const char *name, const Convexes *shapes, const Heft *heft, DPose at) {
    D3 c = heft->at;
    if (dlen(c) > 0.) {
        size_t cap = 0; Convexes *own = mem_grow(m, NULL, &cap, 1, sizeof *own); DPose by = {dmul(c, -1.), DQ_STILL};
        SIZED(m, *own, shapes->n);
        for (size_t i = 0; i < shapes->n; i++) own->p[i] = convex_moved(m, &shapes->p[i], &by);
        shapes = own;
    }
    double wide_ = 0.;
    for (size_t i = 0; i < shapes->n; i++) { D3 d = dsub(shapes->p[i].hi, shapes->p[i].lo); wide_ = most(wide_, (d.c[0] * d.c[1] + d.c[1] * d.c[2] + d.c[2] * d.c[0]) / 3. * 0.8); }
    return (PhBody){.name = name, .shapes = shapes, .at = {dpose_point(&at, c), at.q}, .mass = heft->mass, .inertia = heft->inertia, .friction = 0.5, .bounce = 0.1, .wide = wide_, .damp = 0.02};
}
PhBody phbody_fixed(Mem *m, const char *name, const Convexes *shapes, DPose at) { Heft none = {0}; return phbody_new(m, name, shapes, &none, at); }

static void shape_box(const Convex *s, const D33 *m, D3 x, D3 *lo, D3 *hi) {
    D3 c = dmul(dadd(s->lo, s->hi), 0.5), h = dmul(dsub(s->hi, s->lo), 0.5), at = dadd(d33_on(m, c), x), e;
    for (int i = 0; i < 3; i++) e.c[i] = fabs(m->r[i].c[0]) * h.c[0] + fabs(m->r[i].c[1]) * h.c[1] + fabs(m->r[i].c[2]) * h.c[2];
    *lo = dsub(at, e); *hi = dadd(at, e);
}
static void boxed(const Convexes *shapes, const D33 *m, D3 x, D3 *lo, D3 *hi) {
    *lo = d3(MOST_D, MOST_D, MOST_D); *hi = d3(-MOST_D, -MOST_D, -MOST_D);
    for (size_t i = 0; i < shapes->n; i++) { D3 a, b; shape_box(&shapes->p[i], m, x, &a, &b); *lo = dlower(*lo, a); *hi = dupper(*hi, b); }
}
double phbody_far(const PhBody *b) { double o = 0.; for (size_t i = 0; i < b->shapes->n; i++) { const Convex *s = &b->shapes->p[i]; o = most(o, dlen(s->middle) + s->reach); } return o; }
double phbody_high(const PhBody *b) {
    D3 up = dq_mat(b->at.q).r[2]; double o = -MOST_D;
    for (size_t i = 0; i < b->shapes->n; i++) { const Convex *s = &b->shapes->p[i]; for (size_t k = 0; k < s->p.n; k++) o = most(o, ddot(up, s->p.p[k]) + s->r); }
    return o + b->at.x.c[2];
}
double phbody_low(const PhBody *b) {
    D3 up = dq_mat(b->at.q).r[2]; double o = MOST_D;
    for (size_t i = 0; i < b->shapes->n; i++) { const Convex *s = &b->shapes->p[i]; for (size_t k = 0; k < s->p.n; k++) o = least(o, ddot(up, s->p.p[k]) - s->r); }
    return o + b->at.x.c[2];
}

// ---- the world
World phworld_new(Mem *m, unsigned threads) {
    size_t cap = 0;
    return (World){.mem = m, .threads = threads, .gravity = DUP(-9.81), .has_floor = true, .floor_friction = 0.6, .floor_bounce = 0.15, .dt = 1. / 120., .steps = 4, .sleeps = true, .loud = 0.25,
        .room = mem_grow(m, NULL, &cap, 1, sizeof(struct WorldRoom))};
}
#define COPIED(m, list) do { __auto_type was_ = (list); (list).p = NULL; (list).cap = 0; SIZED(m, list, was_.n); copy((list).p, was_.p, was_.n * sizeof *was_.p); } while (0)
World phworld_copy(Mem *m, const World *w) {
    World o = *w; size_t cap = 0;
    o.mem = m;
    COPIED(m, o.bodies); COPIED(m, o.joints); COPIED(m, o.ground); COPIED(m, o.hits); COPIED(m, o.broke); COPIED(m, o.snapped); COPIED(m, o.apart); COPIED(m, o.force); COPIED(m, o.touches); COPIED(m, o.heard);
    o.room = mem_grow(m, NULL, &cap, 1, sizeof(struct WorldRoom));
    return o;
}
size_t phworld_add(World *w, PhBody b) { PUSH(w->mem, w->bodies, b); return w->bodies.n - 1; }
static uint64_t pair_of(size_t a, size_t b) { return a < b ? (uint64_t)(uint32_t)a << 32 | (uint32_t)b : (uint64_t)(uint32_t)b << 32 | (uint32_t)a; }
/// Where a pair is among those in order, or would be.
static size_t pair_at(const PhLongs *of, uint64_t x) { size_t lo = 0, hi = of->n; while (lo < hi) { size_t mid = (lo + hi) / 2; if (of->p[mid] < x) lo = mid + 1; else hi = mid; } return lo; }
void phworld_pass(World *w, size_t a, size_t b) {
    uint64_t x = pair_of(a, b); size_t at = pair_at(&w->apart, x);
    if (at < w->apart.n && w->apart.p[at] == x) return;
    PUSH(w->mem, w->apart, x);
    memmove(w->apart.p + at + 1, w->apart.p + at, (w->apart.n - 1 - at) * sizeof x);
    w->apart.p[at] = x;
}
void phworld_wake(World *w, size_t i) { PhBody *b = &AT(w->bodies, i); b->asleep = false; b->still = 0.; }
bool phworld_rests(const World *w) { for (size_t i = 0; i < w->bodies.n; i++) if (phbody_moves(&w->bodies.p[i]) && !w->bodies.p[i].asleep) return false; return true; }
void phworld_kick(World *w, size_t i, D3 push, D3 at) {
    PhBody *b = &AT(w->bodies, i);
    if (!phbody_moves(b)) return;
    b->v = dmad(b->v, push, 1. / b->mass);
    D33 r = dq_mat(b->at.q), in = d33_inverse(&b->inertia), ii = d33_seen(&r, &in);
    b->w = dadd(b->w, d33_on(&ii, dcross(dsub(at, b->at.x), push)));
    phworld_wake(w, i);
}
void phworld_blast(World *w, D3 at, double speed, double reach) {
    Mem own; mem_open(&own); Cuts broken = {0};
    for (size_t i = 0; i < w->bodies.n; i++) {
        const PhBody *b = &w->bodies.p[i];
        if (!phbody_moves(b) || !b->bonds) continue;
        D33 m = dq_mat(b->at.q); Flags cut = {0}; bool any = false;
        SIZED(&own, cut, b->bonds->held.n);
        for (size_t k = 0; k < cut.n; k++) {
            double d = dlen(dsub(dadd(d33_on(&m, b->bonds->held.p[k].at), b->at.x), at));
            cut.p[k] = speed * pow(within(1. - d / reach, 0., 1.), 1.5) > b->bonds->breaks * 0.6;
            any = any || cut.p[k];
        }
        if (any) PUSH(&own, broken, (Cut){i, cut});
    }
    for (size_t i = 0; i < broken.n; i++) phworld_split(w, broken.p[i].body, broken.p[i].cut);
    mem_close(&own);
    for (size_t i = 0; i < w->bodies.n; i++) {
        const PhBody *b = &w->bodies.p[i];
        if (!phbody_moves(b)) continue;
        D33 m = dq_mat(b->at.q); D3 near = b->at.x; int64_t best = 0;
        // Where its nearest side is, a third of the way back to its middle.
        for (size_t k = 0; k < b->shapes->n; k++) {
            const Convex *s = &b->shapes->p[k]; D3 d = d33_back(&m, dsub(b->at.x, at)), p = dadd(d33_on(&m, AT(s->p, convex_far(s, dmul(d, -1.), 0))), b->at.x);
            int64_t far = drank(dlen(dsub(p, at)));
            if (!k || far < best) { best = far; near = p; }
        }
        D3 p = dlerp(near, b->at.x, 0.66), d = dsub(b->at.x, at);
        double v = speed * pow(within(1. - least(dlen(dsub(near, at)), dlen(d)) / reach, 0., 1.), 1.5);
        if (v > 1e-3) phworld_kick(w, i, dmul(dlen(d) > 1e-6 ? dunit(d) : DUP(1.), v * b->mass), p);
    }
}

// ---- what meets
static int by_key(const uint32_t a[4], const uint32_t b[4]) { for (int i = 0; i < 4; i++) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1; return 0; }
/// The first touch that does not come before a key.
static size_t touch_at(const PhTouches *t, const uint32_t key[4]) { size_t lo = 0, hi = t->n; while (lo < hi) { size_t mid = (lo + hi) / 2; if (by_key(t->p[mid].key, key) < 0) lo = mid + 1; else hi = mid; } return lo; }
static const PhTouch *found(const PhTouches *t, const uint32_t key[4]) { size_t i = touch_at(t, key); return i < t->n && !by_key(t->p[i].key, key) ? &t->p[i] : NULL; }

static void find_pairs(World *w) {
    struct WorldRoom *o = w->room; PhBody *all = w->bodies.p;
    o->live.n = 0; o->pairs.n = 0;
    double sum[3] = {0.}, sums[3] = {0.};
    for (size_t i = 0; i < w->bodies.n; i++) {
        PhBody *b = &all[i];
        if (b->gone) continue;
        D33 m = dq_mat(b->at.q);
        boxed(b->shapes, &m, b->at.x, &b->lo, &b->hi);
        double far = scaled(w, 0.004) + least(dlen(b->v) * w->dt, 1.);
        for (int k = 0; k < 3; k++) { b->lo.c[k] -= far; b->hi.c[k] += far; }
        if (!b->shapes->n) continue;
        PUSH(w->mem, o->live, (uint32_t)i);
        if (phbody_moves(b)) for (int k = 0; k < 3; k++) { double x = b->at.x.c[k]; sum[k] += x; sums[k] += x * x; }
    }
    // Along the way they are spread the most.
    double n = (double)(o->live.n ? o->live.n : 1); int k = 0; int64_t best = INT64_MIN;
    for (int i = 0; i < 3; i++) { int64_t v = drank(sums[i] / n - square(sum[i] / n)); if (v >= best) { best = v; k = i; } }
    SIZED(w->mem, o->order, o->live.n);
    for (size_t i = 0; i < o->live.n; i++) o->order.p[i] = (Keyed){dkey(all[o->live.p[i]].lo.c[k]), o->live.p[i]};
    sort_keyed(w->mem, &o->order, &o->spare, 1);
    size_t next = 0; o->moving.n = 0;
    for (size_t i = 0; i < o->order.n; i++) if (phbody_moves(&all[o->order.p[i].v])) PUSH(w->mem, o->moving, (uint32_t)i);
    for (size_t i = 0; i < o->order.n; i++) {
        uint32_t ia = o->order.p[i].v; const PhBody *a = &all[ia];
        // What lies still meets only what moves.
        const bool still = !phbody_moves(a);
        while (next < o->moving.n && o->moving.p[next] <= i) next++;
        for (size_t at_ = still ? next : i + 1; at_ < (still ? o->moving.n : o->order.n); at_++) {
            const size_t j = still ? o->moving.p[at_] : at_;
            uint32_t ib = o->order.p[j].v; const PhBody *b = &all[ib];
            if (b->lo.c[k] > a->hi.c[k]) break;
            if (a->lo.c[0] > b->hi.c[0] || b->lo.c[0] > a->hi.c[0] || a->lo.c[1] > b->hi.c[1] || b->lo.c[1] > a->hi.c[1] || a->lo.c[2] > b->hi.c[2] || b->lo.c[2] > a->hi.c[2]) continue;
            if (a->group && a->group == b->group) continue;
            uint64_t x = pair_of(ia, ib);
            if (w->apart.n) { size_t at = pair_at(&w->apart, x); if (at < w->apart.n && w->apart.p[at] == x) continue; }
            PUSH(w->mem, o->pairs, x);
        }
    }
    sort_numbers(o->pairs.p, o->pairs.n);
}

static PhTouch touch_new(const uint32_t key[4], const PhMeeting *g, const PhBody *a, const D33 *ma, const PhBody *b, const D33 *mb, PhHint hint, const PhTouch *was, double friction, double bounce, double roll, double near, double skin) {
    PhTouch o = {.n = a ? d33_on(ma, g->n) : g->n, .count = g->count, .friction = friction, .bounce = bounce, .roll = roll, .hint = hint, .old = was ? was->old + 1. : 0.};
    memcpy(o.key, key, sizeof o.key);
    o.t[0] = daside(o.n); o.t[1] = dcross(o.n, o.t[0]);
    bool taken[4] = {0};
    bool held = was && ddot(was->n, o.n) > 0.9;
    for (size_t i = 0; i < g->count; i++) {
        D3 at = a ? dadd(d33_on(ma, g->p[i].at), a->at.x) : g->p[i].at;
        PhHeld *p = &o.p[i];
        p->ra = a ? dsub(at, a->at.x) : at; p->rb = dsub(at, b->at.x);
        p->lb = d33_back(mb, p->rb);
        p->s0 = g->p[i].d - skin;
        // What held it in the last step holds it from the start of this one.
        if (!held) continue;
        size_t best = 4; int64_t least_ = 0;
        for (size_t k = 0; k < was->count; k++) {
            if (taken[k]) continue;
            double d = dlen(dsub(was->p[k].lb, p->lb));
            if (d < near && (best == 4 || drank(d) < least_)) { best = k; least_ = drank(d); }
        }
        if (best == 4) continue;
        const PhHeld *h = &was->p[best];
        taken[best] = true;
        p->jn = h->jn;
        D3 f = dadd(dmul(was->t[0], h->jt[0]), dmul(was->t[1], h->jt[1]));
        p->jt[0] = ddot(f, o.t[0]); p->jt[1] = ddot(f, o.t[1]);
    }
    if (was) o.jr = was->jr;
    return o;
}
/// Of a side whose places are others than before, what held it in all goes on: the new ones share what the lost ones bore.
static void shared(PhTouch *t, const PhTouch *was) {
    double had = 0., has = 0.; size_t bare = 0;
    for (size_t i = 0; i < was->count; i++) had += was->p[i].jn;
    for (size_t i = 0; i < t->count; i++) { has += t->p[i].jn; bare += t->p[i].jn == 0. && t->p[i].s0 < was->p[0].s0 + 1.; }
    if (bare && had > has) for (size_t i = 0; i < t->count; i++) if (t->p[i].jn == 0.) t->p[i].jn = (had - has) / (double)bare;
}
/// A piece over the floor at nothing.
static bool on_floor(Mem *m, PhPoints *p, const Convex *c, const D33 *t, D3 x, double most_, PhMeeting *out) {
    D3 mid = dadd(d33_on(t, c->middle), x);
    if (mid.c[2] - c->reach > most_) return false;
    p->n = 0;
    for (size_t i = 0; i < c->p.n; i++) {
        double z = ddot(t->r[2], c->p.p[i]) + x.c[2] - c->r;
        if (z < most_) { D3 w = dadd(d33_on(t, c->p.p[i]), x); PUSH(m, *p, (PhPoint){d3(w.c[0], w.c[1], z * 0.5), z}); }
    }
    if (!p->n) return false;
    out->n = DUP(1.);
    out->count = phmeet_few(*p, out->n, out->p);
    return true;
}

/// How near a place of the last step is to be the same one, for a piece of `b`.
static double same_by(const PhBody *b, uint32_t piece) { return AT(*b->shapes, piece).reach * 0.04 + 0.002; }
static double near_by(const PhBody *b, D3 x, double dt) { return 0.003 + (dlen(dsub(b->v, x)) + dlen(b->w) * 0.1) * dt * 1.2; }
static bool lies_still(const PhBody *b) { return b->asleep || !phbody_moves(b); }
static bool boxes_off(const Convex *c, D3 lo, D3 hi, double most_) {
    return c->lo.c[0] > hi.c[0] + most_ || c->hi.c[0] < lo.c[0] - most_ || c->lo.c[1] > hi.c[1] + most_ || c->hi.c[1] < lo.c[1] - most_ || c->lo.c[2] > hi.c[2] + most_ || c->hi.c[2] < lo.c[2] - most_;
}
static void look_pair(World *w, Work *k, uint32_t i, uint32_t j) {
    struct WorldRoom *o = w->room; const PhBody *a = &w->bodies.p[i], *b = &w->bodies.p[j];
    if (lies_still(a) && lies_still(b)) {
        uint32_t from[4] = {i, 0, j, 0};
        for (size_t t = touch_at(&o->old, from); t < o->old.n && o->old.p[t].key[0] == i; t++) if (o->old.p[t].key[2] == j) PUSH(w->mem, k->out, o->old.p[t]);
        return;
    }
    const D33 *ma = &AT(o->turns, i), *mb = &AT(o->turns, j);
    D33 back = d33_flip(ma), m = d33_mul(&back, mb);
    D3 x = d33_back(ma, dsub(b->at.x, a->at.x)), la = D0, ha = D0;
    double most_ = near_by(a, b->v, w->dt), friction = sqrt(a->friction * b->friction), bounce = most(a->bounce, b->bounce), roll = most(a->roll, b->roll);
    bool many = a->shapes->n * b->shapes->n > 1;
    if (many) boxed(b->shapes, &m, x, &la, &ha);
    for (size_t sa = 0; sa < a->shapes->n; sa++) {
        const Convex *ca = &a->shapes->p[sa];
        if (many && boxes_off(ca, la, ha, most_)) continue;
        for (size_t sb = 0; sb < b->shapes->n; sb++) {
            const Convex *cb = &b->shapes->p[sb];
            if (many) {
                D3 c = dsub(dadd(d33_on(&m, cb->middle), x), ca->middle), lo, hi;
                if (ddot(c, c) > square(ca->reach + cb->reach + most_)) continue;
                shape_box(cb, &m, x, &lo, &hi);
                if (boxes_off(ca, lo, hi, most_)) continue;
            }
            uint32_t key[4] = {i, (uint32_t)sa, j, (uint32_t)sb};
            const PhTouch *was = found(&o->old, key);
            PhHint hint = {0}; PhMeeting g;
            if (was) hint = was->hint;
            if (phmeet_pieces(w->mem, &k->meet, ca, cb, &m, x, &hint, most_, &g)) PUSH(w->mem, k->out, touch_new(key, &g, a, ma, b, mb, hint, was, friction, bounce, roll, same_by(b, (uint32_t)sb), PH_SKIN));
        }
    }
}
static void look_ground(World *w, Work *k, size_t gi, const PhBody *b, const D33 *mb, uint32_t j, uint32_t sb, double most_) {
    Mem *m = w->mem; const PhLand *land = &w->ground.p[gi]; const PhGround *g = land->g; const Convex *cb = &b->shapes->p[sb];
    D3 lo, hi, x = b->at.x;
    shape_box(cb, mb, x, &lo, &hi);
    for (int c = 0; c < 3; c++) if (g->lo.c[c] > hi.c[c] + most_ || g->hi.c[c] < lo.c[c] - most_) return;
    k->hit.n = k->ways.n = k->all.n = k->of.n = 0;
    terrain_near(m, g, d3(lo.c[0] - most_, lo.c[1] - most_, lo.c[2] - most_), d3(hi.c[0] + most_, hi.c[1] + most_, hi.c[2] + most_), &k->hit);
    sort_numbers(k->hit.p, k->hit.n);
    // Met triangles that push the same way are one flat side.
    for (size_t i = 0; i < k->hit.n; i++) {
        size_t t = k->hit.p[i]; PhMeeting met;
        if (!phmeet_side(m, &k->meet, &g->tris.p[t], cb, mb, x, most_, &met) || !met.count) continue;
        if (!terrain_meets(g, t, dmad(met.p[0].at, met.n, -met.p[0].d * 0.5), met.n)) continue;
        size_t way = 0;
        while (way < k->ways.n && !(ddot(k->ways.p[way], met.n) > 0.996)) way++;
        if (way == k->ways.n) PUSH(m, k->ways, met.n);
        for (size_t p = 0; p < met.count; p++) { PUSH(m, k->all, met.p[p]); PUSH(m, k->of, (uint32_t)way); }
    }
    for (size_t way = 0; way < k->ways.n; way++) {
        k->seen.n = 0;
        for (size_t i = 0; i < k->all.n; i++) {
            if (k->of.p[i] != way) continue;
            bool fresh = true;
            for (size_t q = 0; q < k->seen.n && fresh; q++) fresh = dlen(dsub(k->all.p[i].at, k->seen.p[q].at)) > 1e-4;
            if (fresh) PUSH(m, k->seen, k->all.p[i]);
        }
        PhMeeting met = {.n = k->ways.p[way]};
        met.count = phmeet_few(k->seen, met.n, met.p);
        uint32_t key[4] = {FLOOR + 1 + (uint32_t)gi, (uint32_t)way, j, sb};
        PUSH(m, k->out, touch_new(key, &met, NULL, NULL, b, mb, (PhHint){0}, found(&w->room->old, key), sqrt(land->friction * b->friction), most(land->bounce, b->bounce), b->roll, same_by(b, sb), PH_SKIN));
    }
}
static void look_body(World *w, Work *k, uint32_t j) {
    struct WorldRoom *o = w->room; const PhBody *b = &w->bodies.p[j];
    if (!phbody_moves(b)) return;
    if (b->asleep) {
        for (uint32_t g = 0; g <= w->ground.n; g++) {
            uint32_t from[4] = {FLOOR + g, 0, j, 0};
            for (size_t t = touch_at(&o->old, from); t < o->old.n && o->old.p[t].key[0] == FLOOR + g && o->old.p[t].key[2] == j; t++) PUSH(w->mem, k->out, o->old.p[t]);
        }
        return;
    }
    const D33 *mb = &AT(o->turns, j);
    double most_ = near_by(b, D0, w->dt);
    for (uint32_t sb = 0; sb < b->shapes->n; sb++) {
        PhMeeting g;
        if (w->has_floor && on_floor(w->mem, &k->over, &b->shapes->p[sb], mb, dsub(b->at.x, DUP(w->floor)), most_, &g)) {
            uint32_t key[4] = {FLOOR, 0, j, sb};
            for (size_t i = 0; i < g.count; i++) g.p[i].at = dadd(g.p[i].at, DUP(w->floor));
            PUSH(w->mem, k->out, touch_new(key, &g, NULL, NULL, b, mb, (PhHint){0}, found(&o->old, key), sqrt(w->floor_friction * b->friction), most(w->floor_bounce, b->bounce), b->roll, same_by(b, sb), o->hair > 0. ? o->hair : PH_SKIN));
        }
        for (size_t gi = 0; gi < w->ground.n; gi++) look_ground(w, k, gi, b, mb, j, sb, most_);
    }
}
// ---- things that lie on their own skins (lying.h)
void phworld_lying(World *w, double hair, double out) { w->room->hair = hair; w->room->out = out; }
void phworld_alone(World *w, bool alone) { w->room->alone = alone; }
void phworld_slow(World *w, double fastest) { w->room->fastest = fastest; }
void phworld_wear(World *w, size_t i, Worn as) {
    Worns *o = &w->room->worn; const size_t had = o->n;
    if (o->n < w->bodies.n) { SIZED(w->mem, *o, w->bodies.n); for (size_t k = had; k < o->n; k++) o->p[k] = (Worn){0}; }
    AT(*o, i) = as;
}
static const Worn *worn(const World *w, size_t i) { static const Worn NONE_ = {0}; return i < w->room->worn.n ? &w->room->worn.p[i] : &NONE_; }
static double angle_of(Dq q) { return 2. * sqrt(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]); }
/// One touch goes on from where it was last looked at: its places stay where they are on both.
static void carried(PhTouch *t, const Anchor *h, const PhBody *a, const D33 *ma, const PhBody *b, const D33 *mb, double hair) {
    const D3 n = d33_on(ma, h->n), t0 = daside(n), t1 = dcross(n, t0), apart = dsub(b->at.x, a->at.x);
    for (size_t k = 0; k < t->count; k++) {
        PhHeld *p = &t->p[k];
        const D3 f = dadd(dmul(t->t[0], p->jt[0]), dmul(t->t[1], p->jt[1]));
        p->ra = d33_on(ma, h->a[k]); p->rb = d33_on(mb, h->b[k]); p->lb = h->b[k];
        p->s0 = h->d[k] + ddot(n, dsub(dadd(apart, p->rb), p->ra)) - hair;
        p->jt[0] = ddot(f, t0); p->jt[1] = ddot(f, t1);
    }
    t->n = n; t->t[0] = t0; t->t[1] = t1; t->old += 1.;
}
static void look_skins(World *w, Work *k, uint64_t pair) {
    struct WorldRoom *o = w->room; const uint32_t i = (uint32_t)(pair >> 32), j = (uint32_t)pair; const PhBody *a = &w->bodies.p[i], *b = &w->bodies.p[j];
    const Looks *had = &o->looks_was; size_t lo = 0, hi = had->n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (had->p[mid].pair < pair) lo = mid + 1; else hi = mid; }
    const Look *was = lo < had->n && had->p[lo].pair == pair ? &had->p[lo] : NULL;
    const uint32_t from = (uint32_t)k->out.n;
    if (lies_still(a) && lies_still(b)) {
        if (!was) return;
        for (uint32_t t = 0; t < was->many; t++) { PUSH(w->mem, k->out, AT(o->old, was->from + t)); PUSH(w->mem, k->anchors, AT(o->anchors_was, was->from + t)); }
        PUSH(w->mem, k->looks, ((Look){pair, was->rel, was->most, from, was->many}));
        return;
    }
    const D33 *ma = &AT(o->turns, i), *mb = &AT(o->turns, j); const Worn *wa = worn(w, i), *wb = worn(w, j);
    const DPose rel = {d33_back(ma, dsub(b->at.x, a->at.x)), dq_mul(dq_inv(a->at.q), b->at.q)};
    const double size = least(wa->skin ? wa->skin->size : 1., wb->skin ? wb->skin->size : 1.), reach = wb->far, dt = w->dt * 1.2;
    // How much nearer they may come in this step.
    const double comes = scaled(w, 0.001) + (dlen(dsub(a->v, b->v)) + dlen(b->w) * reach + dlen(a->w) * least(wa->far, dlen(rel.x) + reach)) * dt;
    if (was) {
        const double went = dlen(dsub(rel.x, was->rel.x)) + angle_of(dq_mul(dq_inv(was->rel.q), rel.q)) * reach;
        if (went + least(comes, 0.25 * size) <= was->most && (!was->many || went < 0.002 * size)) {
            for (uint32_t t = 0; t < was->many; t++) {
                PhTouch c = AT(o->old, was->from + t); const Anchor *h = &AT(o->anchors_was, was->from + t);
                carried(&c, h, a, ma, b, mb, o->hair);
                PUSH(w->mem, k->out, c); PUSH(w->mem, k->anchors, *h);
            }
            PUSH(w->mem, k->looks, ((Look){pair, was->rel, was->most, from, was->many}));
            return;
        }
    }
    const double most_ = least(comes, 0.25 * size) + least(scaled(w, 0.004), 0.02 * size), friction = sqrt(a->friction * b->friction), bounce = most(a->bounce, b->bounce), roll = most(a->roll, b->roll);
    const D33 back = d33_flip(ma), m = d33_mul(&back, mb); PhMeeting met[SKIN_WAYS]; size_t many = 0; PhHint hint = {0};
    if ((wa->full && wb->full) || !wa->skin || !wb->skin) {
        const uint32_t first[4] = {i, 0, j, 0}; const PhTouch *t = was && was->many ? &AT(o->old, was->from) : NULL;
        if (t && !by_key(t->key, first)) hint = t->hint;
        many = phmeet_pieces(w->mem, &k->meet, &AT(*a->shapes, 0), &AT(*b->shapes, 0), &m, rel.x, &hint, most_, &met[0]);
    } else {
        many = husk_meet(w->mem, &k->skin, wa->skin, wb->skin, &m, dadd(dsub(rel.x, d33_on(&m, wb->middle)), wa->middle), most_, met);
        for (size_t s = 0; s < many; s++) for (size_t q = 0; q < met[s].count; q++) met[s].p[q].at = dsub(met[s].p[q].at, wa->middle);
    }
    for (uint32_t s = 0; s < many; s++) {
        const uint32_t key[4] = {i, 0, j, s}; const PhTouch *best = NULL; double like = 0.9;
        // The side of the last look that pushed the same way.
        const D3 n = d33_on(ma, met[s].n);
        for (uint32_t t = 0; was && t < was->many; t++) { const PhTouch *x = &AT(o->old, was->from + t); if (ddot(x->n, n) > like) { like = ddot(x->n, n); best = x; } }
        PhTouch t = touch_new(key, &met[s], a, ma, b, mb, hint, best, friction, bounce, roll, 0.08 * reach, o->hair);
        if (best) shared(&t, best);
        Anchor h = {.n = met[s].n};
        for (size_t q = 0; q < t.count; q++) { h.a[q] = met[s].p[q].at; h.b[q] = t.p[q].lb; h.d[q] = met[s].p[q].d; }
        PUSH(w->mem, k->out, t); PUSH(w->mem, k->anchors, h);
    }
    PUSH(w->mem, k->looks, ((Look){pair, rel, most_, from, (uint32_t)many}));
}
/// What one part looked at, behind what those before it did: `had` touches.
static void looks_added(World *w, const Work *k, size_t had) {
    struct WorldRoom *o = w->room; const size_t n = o->looks.n;
    SIZED(w->mem, o->looks, n + k->looks.n); SIZED(w->mem, o->anchors, had + k->anchors.n);
    copy(o->anchors.p + had, k->anchors.p, k->anchors.n * sizeof *k->anchors.p);
    for (size_t i = 0; i < k->looks.n; i++) { o->looks.p[n + i] = k->looks.p[i]; o->looks.p[n + i].from += (uint32_t)had; }
}
typedef struct { World *w; size_t n, part; bool pairs; } Looked;
static void look(void *of, size_t from, size_t to) {
    Looked *s = of;
    for (size_t p = from; p < to; p++) {
        Work *k = &SPOT(s->w->room->work, p);
        k->out.n = k->looks.n = k->anchors.n = 0;
        for (size_t i = p * s->part, end = i + s->part < s->n ? i + s->part : s->n; i < end; i++) {
            uint64_t x = s->pairs ? s->w->room->pairs.p[i] : i;
            if (!s->pairs) look_body(s->w, k, (uint32_t)x); else if (s->w->room->hair > 0.) look_skins(s->w, k, x); else look_pair(s->w, k, (uint32_t)(x >> 32), (uint32_t)x);
        }
    }
}
/// In as many parts as there are threads, each with lists of its own; what they found is put behind each other.
static void looked(World *w, size_t n, bool pairs) {
    if (!n) return;
    size_t parts = n < ALONE || w->threads < 2 ? 1 : w->threads < WHOLES ? w->threads : WHOLES;
    // On skins one pair may take a hundred times what another does.
    if (parts > 1 && w->room->hair > 0.) parts = n / 8 < PARTS ? n / 8 : PARTS;
    Looked s = {w, n, (n - 1) / parts + 1, pairs};
    parts = (n - 1) / s.part + 1;
    share(parts, 1, w->threads, look, &s);
    for (size_t p = 0; p < parts; p++) {
        const PhTouches *t = &w->room->work[p].out; size_t had = w->touches.n;
        SIZED(w->mem, w->touches, had + t->n);
        copy(w->touches.p + had, t->p, t->n * sizeof *t->p);
        if (pairs && w->room->hair > 0.) looks_added(w, &w->room->work[p], had);
    }
}
static void in_order(World *w) {
    PhTouches *t = &w->touches; struct WorldRoom *o = w->room; bool is = true;
    for (size_t i = 1; i < t->n && is; i++) is = by_key(t->p[i - 1].key, t->p[i].key) < 0;
    if (is) return;
    size_t n = t->n;
    SIZED(w->mem, o->rows, n); SIZED(w->mem, o->rows2, n);
    for (size_t i = 0; i < n; i++) { memcpy(o->rows.p[i].key, t->p[i].key, sizeof o->rows.p[i].key); o->rows.p[i].at = (uint32_t)i; }
    Row *a = o->rows.p, *b = o->rows2.p;
    for (size_t run = 1; run < n; run *= 2) {
        for (size_t from = 0; from < n; from += run * 2) {
            size_t mid = from + run < n ? from + run : n, to = mid + run < n ? mid + run : n, i = from, j = mid;
            for (size_t k = from; k < to; k++) b[k] = i < mid && (j >= to || by_key(a[i].key, a[j].key) <= 0) ? a[i++] : a[j++];
        }
        Row *c = a; a = b; b = c;
    }
    // The old ones are looked at no more: their list takes these in order.
    SIZED(w->mem, o->old, n);
    for (size_t i = 0; i < n; i++) o->old.p[i] = AT(*t, a[i].at);
    PhTouches c = *t; *t = o->old; o->old = c;
}
static void touching(World *w) {
    struct WorldRoom *o = w->room;
    PhTouches t = o->old; o->old = w->touches; w->touches = t; w->touches.n = 0;
    Looks l = o->looks_was; o->looks_was = o->looks; o->looks = l; o->looks.n = 0;
    Anchors h = o->anchors_was; o->anchors_was = o->anchors; o->anchors = h; o->anchors.n = 0;
    find_pairs(w);
    SIZED(w->mem, o->turns, w->bodies.n);
    for (size_t i = 0; i < w->bodies.n; i++) o->turns.p[i] = dq_mat(w->bodies.p[i].at.q);
    looked(w, o->pairs.n, true);
    looked(w, w->bodies.n, false);
    in_order(w);
}

static uint32_t root(Ids *up, uint32_t i) { while (AT(*up, i) != i) { up->p[i] = AT(*up, up->p[i]); i = up->p[i]; } return i; }
static void join(Ids *up, uint32_t a, uint32_t b) { a = root(up, a); b = root(up, b); if (a != b) up->p[a > b ? a : b] = a < b ? a : b; }
/// Each for itself: one that has been still is held where it is until something that moves touches it. Whether all of a heap then holds is to be
/// asked by waking it whole.
static void rest_alone(World *w) {
    const size_t n = w->bodies.n; PhBody *all = w->bodies.p;
    for (size_t i = 0; i < w->touches.n; i++) {
        const PhTouch *t = &w->touches.p[i]; const uint32_t a = t->key[0], b = t->key[2];
        if (a >= n || !phbody_moves(&all[a]) || !phbody_moves(&all[b]) || all[a].asleep == all[b].asleep) continue;
        PhBody *up = all[a].asleep ? &all[b] : &all[a], *down = all[a].asleep ? &all[a] : &all[b];
        if (ddot(up->v, up->v) > square(0.06)) { down->asleep = false; down->still = 0.; }
    }
    for (size_t i = 0; i < n; i++) { PhBody *b = &all[i]; if (phbody_moves(b) && !b->asleep && b->still >= 0.4 * STILL_FOR) { b->asleep = true; b->v = b->w = D0; } }
}
/// What leans on what, one lot at a time, all awake or all asleep.
static void rest(World *w) {
    if (!w->sleeps) return;
    if (w->room->alone) { rest_alone(w); return; }
    struct WorldRoom *o = w->room; size_t n = w->bodies.n; PhBody *all = w->bodies.p;
    SIZED(w->mem, o->up, n); SIZED(w->mem, o->least, n);
    for (size_t i = 0; i < n; i++) { o->up.p[i] = (uint32_t)i; o->least.p[i] = MOST_D; }
    for (size_t i = 0; i < w->touches.n; i++) {
        const PhTouch *t = &w->touches.p[i]; uint32_t a = t->key[0], b = t->key[2];
        if (a >= n || !phbody_moves(&all[a]) || !phbody_moves(&all[b])) continue;
        for (size_t k = 0; k < t->count; k++) if (t->p[k].jn > 0. || t->p[k].s0 < scaled(w, 0.001)) { join(&o->up, a, b); break; }
    }
    for (size_t i = 0; i < w->joints.n; i++) { const PhJoint *j = &w->joints.p[i]; if (j->on && phbody_moves(&AT(w->bodies, j->a)) && phbody_moves(&AT(w->bodies, j->b))) join(&o->up, (uint32_t)j->a, (uint32_t)j->b); }
    for (uint32_t i = 0; i < n; i++) if (phbody_moves(&all[i])) { double *l = &o->least.p[root(&o->up, i)]; *l = least(*l, all[i].still); }
    for (uint32_t i = 0; i < n; i++) {
        PhBody *b = &all[i];
        if (!phbody_moves(b)) continue;
        bool quiet = o->least.p[root(&o->up, i)] >= STILL_FOR;
        if (quiet && !b->asleep) { b->asleep = true; b->v = b->w = D0; }
        if (!quiet && b->asleep) { b->asleep = false; b->still = 0.; }
    }
}

// ---- the small steps
static Soft soft(double hertz, double damp, double h) {
    if (hertz <= 0.) return (Soft){0., 1., 0.};
    double w = TAU_ * hertz, a1 = 2. * damp + h * w, a2 = h * w * a1, a3 = 1. / (1. + a2);
    return (Soft){w / a1, a2 * a3, a3};
}
static inline void push(PhNow *a, PhNow *b, D3 ra, D3 rb, D3 j) {
    if (a->im > 0.) { a->v = dmad(a->v, j, -a->im); a->w = dsub(a->w, d33_on(&a->ii, dcross(ra, j))); }
    if (b->im > 0.) { b->v = dmad(b->v, j, b->im); b->w = dadd(b->w, d33_on(&b->ii, dcross(rb, j))); }
}
static inline void spin(PhNow *a, PhNow *b, D3 j) { a->w = dsub(a->w, d33_on(&a->ii, j)); b->w = dadd(b->w, d33_on(&b->ii, j)); }
static inline D3 speed_of(const PhNow *a, const PhNow *b, D3 ra, D3 rb) { return dsub(dadd(b->v, dcross(b->w, rb)), dadd(a->v, dcross(a->w, ra))); }

static void touch_warm(const PhTouch *t, PhNow *a, PhNow *b) {
    for (size_t i = 0; i < t->count; i++) { const PhHeld *p = &t->p[i]; push(a, b, p->ra, p->rb, dadd(dmul(t->n, p->jn), dadd(dmul(t->t[0], p->jt[0]), dmul(t->t[1], p->jt[1])))); }
    if (t->roll > 0.) spin(a, b, t->jr);
}
static void grip(PhTouch *t, PhNow *a, PhNow *b) {
    double all = 0.;
    for (size_t i = 0; i < t->count; i++) {
        PhHeld *p = &t->p[i];
        all += p->jn;
        D3 v = speed_of(a, b, p->ra, p->rb);
        double w0 = p->jt[0], w1 = p->jt[1], j0 = w0 - p->mt[0] * ddot(v, t->t[0]), j1 = w1 - p->mt[1] * ddot(v, t->t[1]), most_ = t->friction * p->jn, l = hypot(j0, j1);
        if (l > most_) { double k = l > 0. ? most_ / l : 0.; j0 = j0 * k; j1 = j1 * k; }
        p->jt[0] = j0; p->jt[1] = j1;
        push(a, b, p->ra, p->rb, dadd(dmul(t->t[0], j0 - w0), dmul(t->t[1], j1 - w1)));
    }
    if (!(t->roll > 0.)) return;
    D3 was = t->jr, j = dmad(was, dsub(b->w, a->w), -t->mr);
    double most_ = t->roll * all, l = dlen(j);
    if (l > most_) j = dmul(j, l > 0. ? most_ / l : 0.);
    t->jr = j;
    spin(a, b, dsub(j, was));
}
static void hold(PhTouch *t, PhNow *a, PhNow *b, double ih, const Soft *k, double out) {
    // Neither moves on or turns while this goes on.
    D3 dxa = a->dx, dxb = b->dx; D33 dra = a->dr, drb = b->dr;
    for (size_t i = 0; i < t->count; i++) {
        PhHeld *p = &t->p[i];
        D3 gone = dsub(dadd(dxb, dsub(d33_on(&drb, p->rb), p->rb)), dadd(dxa, dsub(d33_on(&dra, p->ra), p->ra)));
        double s = p->s0 + ddot(gone, t->n), bias = 0., mass = 1., impulse = 0.;
        if (s > 0.) bias = s * ih; else if (k) { bias = most(k->bias * s, -out); mass = k->mass; impulse = k->impulse; }
        double vn = ddot(speed_of(a, b, p->ra, p->rb), t->n), was = p->jn;
        p->jn = most(was - p->mn * mass * (vn + bias) - impulse * was, 0.);
        p->top = most(p->top, p->jn);
        if (!k) p->sum += p->jn;
        push(a, b, p->ra, p->rb, dmul(t->n, p->jn - was));
    }
}
static void bounce_off(PhTouch *t, PhNow *a, PhNow *b) {
    for (size_t i = 0; i < t->count; i++) {
        PhHeld *p = &t->p[i];
        // Slower than this it only settles.
        if (p->v0 > -0.5 || p->top <= 0.) continue;
        double vn = ddot(speed_of(a, b, p->ra, p->rb), t->n), was = p->jn;
        p->jn = most(was - p->mn * (vn + t->bounce * p->v0), 0.);
        p->sum += most(p->jn - was, 0.);
        push(a, b, p->ra, p->rb, dmul(t->n, p->jn - was));
    }
}

/// How the turn `exp(v)` grows with a small turn on top of it: rows of the inverse of the left Jacobian, each the way a number of `v` changes.
static D33 grows(D3 v) {
    double l = dlen(v), c = l < 1e-3 ? 1. / 12. : 1. / (l * l) - 1. / (2. * l * tan(l / 2.));
    D33 k = d33_skew(v), kk = d33_mul(&k, &k), o;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o.r[i].c[j] = (i == j ? 1. : 0.) - 0.5 * k.r[i].c[j] + c * kk.r[i].c[j];
    return o;
}
static bool is_free(D2 r) { return r.c[0] <= -1e8 && r.c[1] >= 1e8; }
static double row(PhNow *a, PhNow *b, D3 ra, D3 rb, double ih, const Soft *k, D3 u, double c, double sign, bool both, double own) {
    double v = ddot(speed_of(a, b, ra, rb), u) * sign;
    D3 x = dcross(ra, u), y = dcross(rb, u);
    double m = a->im + b->im + ddot(x, d33_on(&a->ii, x)) + ddot(y, d33_on(&b->ii, y));
    if (m <= 0.) return own;
    double bias = 0., mass = 1., impulse = 0., was = own * sign;
    if (!both && c > 0.) bias = c * ih; else if (k) { bias = k->bias * c; mass = k->mass; impulse = k->impulse; }
    double j = was - mass * (v + bias) / m - impulse * was;
    if (!both) j = most(j, 0.);
    push(a, b, ra, rb, dmul(u, (j - was) * sign));
    return j * sign;
}
static D3 motor_way(const PhJoint *o, const PhNow *a) {
    D3 e = D0; SPOT(e.c, o->motor.axis) = 1.;
    return dq_turn(dq_mul(a->q, o->fa.q), e);
}
static void joint_turns(PhJoint *o, PhNow *a, PhNow *b, double h, double ih, const Soft *k, bool held) {
    Dq qa = dq_mul(a->q, o->fa.q), qb = dq_mul(b->q, o->fb.q), rel = dq_mul(dq_inv(qa), qb);
    D3 v = dq_log(rel); D33 frame = dq_mat(qa), ii = d33_add(&a->ii, &b->ii);
    if (o->drive.is) {
        // Towards its pose as a spring would, with no more than its strength.
        Soft s = soft(o->drive.hertz, o->drive.damp, h);
        D3 e = d33_on(&frame, dq_log(dq_mul(rel, dq_inv(o->drive.to)))), w = dsub(b->w, a->w), was = o->jd, want = d33_solve(&ii, dadd(w, dmul(e, s.bias)));
        D3 j = dsub(dmul(was, 1. - s.impulse), dmul(want, s.mass));
        double l = dlen(j), most_ = o->drive.most * h;
        if (l > most_) j = dmul(j, most_ / l);
        o->jd = j;
        spin(a, b, dsub(j, was));
    }
    if (o->motor.is && !o->motor.along) {
        const D3 u = motor_way(o, a);
        double w = ddot(dsub(b->w, a->w), u), was = o->jm;
        o->jm = within(was - (w - o->motor.speed) / most(ddot(u, d33_on(&ii, u)), 1e-300), -o->motor.most * h, o->motor.most * h);
        spin(a, b, dmul(u, o->jm - was));
    }
    if (!held) return;
    D33 rows = grows(v);
    for (int x = 0; x < 3; x++) {
        double lo = o->ang[x].c[0], hi = o->ang[x].c[1];
        D3 u = d33_on(&frame, rows.r[x]);
        if (is_free(o->ang[x])) continue;
        double was = o->ja.c[x], m = ddot(u, d33_on(&ii, u));
        if (m <= 0.) continue;
        double w = ddot(dsub(b->w, a->w), u);
        bool both = hi - lo < 1e-9, low = both || v.c[x] - lo < hi - v.c[x];
        // How far inside its limit it still is; below zero, past it.
        double c = low ? v.c[x] - lo : hi - v.c[x], sign = low ? 1. : -1., bias = 0., mass = 1., impulse = 0.;
        if (!both && c > 0.) bias = c * ih; else if (k) { bias = both ? k->bias * c : most(k->bias * c, -4.); mass = k->mass; impulse = k->impulse; }
        double own = was * sign, j = own - mass * (w * sign + bias) / m - impulse * own;
        if (!both) j = most(j, 0.);
        o->ja.c[x] = j * sign; o->ways.r[x] = u;
        spin(a, b, dmul(u, j * sign - was));
    }
}
static void joint_solve(PhJoint *o, PhNow *a, PhNow *b, const Held *at, double h, const Soft *k) {
    double ih = 1. / h; D3 ra = at->ra, rb = at->rb;
    bool held = !is_free(o->ang[0]) || !is_free(o->ang[1]) || !is_free(o->ang[2]);
    if (o->drive.is || (o->motor.is && !o->motor.along) || held) joint_turns(o, a, b, h, ih, k, held);
    // From the first place to the second.
    D3 far = dadd(dsub(rb, ra), dadd(dsub(b->dx, a->dx), o->between));
    bool locked = !o->is_rope;
    for (int x = 0; x < 3; x++) locked = locked && o->lin[x].c[0] == 0. && o->lin[x].c[1] == 0.;
    if (locked) {
        D3 v = speed_of(a, b, ra, rb);
        double bias = k ? k->bias : 0., mass = k ? k->mass : 1., impulse = k ? k->impulse : 0.;
        D3 j = dsub(dmul(d33_on(&at->give, dmad(v, far, bias)), -mass), dmul(o->jl, impulse));
        o->jl = dadd(o->jl, j);
        push(a, b, ra, rb, j);
        return;
    }
    if (o->is_rope) {
        double near = o->rope.c[0], most_ = o->rope.c[1], l = dlen(far);
        D3 u = l > 1e-9 ? dmul(far, 1. / l) : DUP(1.);
        double own = ddot(o->jl, u), j;
        if (most_ - near < 1e-9) j = row(a, b, ra, rb, ih, k, u, l - near, 1., true, own);
        else if (l - near < most_ - l && near > 0.) j = row(a, b, ra, rb, ih, k, u, l - near, 1., false, most(own, 0.));
        else j = row(a, b, ra, rb, ih, k, u, most_ - l, -1., false, least(own, 0.));
        // What was along another way is let go.
        push(a, b, ra, rb, dsub(dmul(u, own), o->jl));
        o->jl = dmul(u, j);
        return;
    }
    if (o->motor.is && o->motor.along) {
        const D3 u = motor_way(o, a), x = dcross(ra, u), y = dcross(rb, u);
        const double m = a->im + b->im + ddot(x, d33_on(&a->ii, x)) + ddot(y, d33_on(&b->ii, y)), was = o->jm;
        o->jm = within(was - (ddot(speed_of(a, b, ra, rb), u) - o->motor.speed) / most(m, 1e-300), -o->motor.most * h, o->motor.most * h);
        push(a, b, ra, rb, dmul(u, o->jm - was));
    }
    D33 frame = dq_mat(dq_mul(a->q, o->fa.q)); D3 all = D0;
    for (int x = 0; x < 3; x++) {
        double lo = o->lin[x].c[0], hi = o->lin[x].c[1];
        if (is_free(o->lin[x])) continue;
        D3 e = D0; e.c[x] = 1.;
        D3 u = d33_on(&frame, e);
        double p = ddot(far, u), own = ddot(o->jl, u), j; bool both = hi - lo < 1e-9;
        if (both || p - lo < hi - p) j = row(a, b, ra, rb, ih, k, u, p - lo, 1., both, both ? own : most(own, 0.));
        else j = row(a, b, ra, rb, ih, k, u, hi - p, -1., false, least(own, 0.));
        all = dmad(all, u, j);
    }
    o->jl = all;
}
static D33 gives(const PhNow *s, D3 r) {
    D33 k = d33_skew(r), a = d33_mul(&k, &s->ii), t = d33_flip(&k), m = d33_mul(&a, &t), d = D33_NONE;
    for (int i = 0; i < 3; i++) d.r[i].c[i] = s->im;
    return d33_add(&m, &d);
}
/// What pulls on each through the whole step.
static void pulled(World *w, PhNows *now) {
    for (size_t i = 0; i < w->bodies.n; i++) {
        PhBody *b = &w->bodies.p[i]; PhNow *s = &now->p[i];
        if (s->im == 0.) continue;
        s->fv = w->gravity;
        double air = 1.2;
        if (w->has_water && b->lo.c[2] < w->water) {
            D33 r = dq_mat(b->at.q); double all = 0.; D3 at = D0;
            for (size_t k = 0; k < b->shapes->n; k++) { D3 p; double v = convex_under(&b->shapes->p[k], &r, b->at.x, w->water, &p); all += v; at = dmad(at, p, v); }
            if (all > 0.) {
                D3 up = dmul(w->gravity, -1000. * all);
                s->fv = dmad(s->fv, up, s->im);
                s->fw = dadd(s->fw, d33_on(&s->ii, dcross(dsub(dmul(at, 1. / all), b->at.x), up)));
                double whole_ = -0.;
                for (size_t k = 0; k < b->shapes->n; k++) whole_ += convex_volume(&b->shapes->p[k]);
                double part = least(all / most(whole_, 1e-12), 1.);
                air = 1.2 + 998. * part;
                s->thin += 2.5 * part;
            }
        }
        D3 d = dsub(b->v, w->wind);
        // Half the air's weight by the square of the speed, taken off at most what there is.
        double k = 0.5 * air * 1.05 * b->wide * dlen(d) * s->im;
        s->fv = dmad(s->fv, d, -k / (1. + k * w->dt));
    }
    for (size_t i = 0; i < w->force.n; i++) {
        const PhForce *f = &w->force.p[i]; PhNow *s = &AT(*now, f->body);
        s->fv = dmad(s->fv, f->pull, s->im);
        s->fw = dadd(s->fw, d33_on(&s->ii, f->turn));
    }
}
static double eased(const PhNow *a, const PhNow *b, const PhHeld *p, D3 d) {
    D3 x = dcross(p->ra, d), y = dcross(p->rb, d);
    double m = a->im + b->im + ddot(x, d33_on(&a->ii, x)) + ddot(y, d33_on(&b->ii, y));
    return m > 0. ? 1. / m : 0.;
}
/// On by one small step, and turned.
static void goes(PhNow *s, const PhBody *b, const D33 *back, double h, double fastest) {
    // Faster than anything but a bullet: something has gone wrong, and stays in sight.
    double l = dlen(s->v);
    if (l > 200.) s->v = dmul(s->v, 200. / l);
    l = dlen(s->w);
    if (l > 120.) s->w = dmul(s->w, 120. / l);
    if (fastest > 0.) {
        const double all = dlen(s->v) + dlen(s->w) * phbody_far(b);
        if (all > fastest) { s->v = dmul(s->v, fastest / all); s->w = dmul(s->w, fastest / all); }
    }
    s->dx = dmad(s->dx, s->v, h);
    D33 was = dq_mat(s->q);
    s->q = dq_norm(dq_mul(dq_exp(dmul(s->w, h)), s->q));
    D33 r = dq_mat(s->q), first = dq_mat(b->at.q), away = d33_flip(&first);
    s->dr = d33_mul(&r, &away);
    if (!(s->im > 0.)) return;
    s->ii = d33_seen(&r, back);
    // A thing longer one way than another tumbles: what it turns with is kept as it turns, and it never gains by it.
    D3 turns = d33_on(&was, d33_on(&b->inertia, d33_back(&was, s->w))), w = d33_on(&s->ii, turns);
    double e = ddot(s->w, turns), f = ddot(w, turns);
    s->w = f > e && f > 0. ? dmul(w, sqrt(e / f)) : w;
}
static void solve(World *w) {
    struct WorldRoom *o = w->room; Mem *m = w->mem; size_t n = w->bodies.n; PhBody *all = w->bodies.p;
    double h = w->dt / (double)w->steps, ih = 1. / h;
    SIZED(m, o->now, n + 1); SIZED(m, o->backs, n);
    PhNow *now = o->now.p;
    for (size_t i = 0; i < n; i++) {
        const PhBody *b = &all[i]; bool on = phbody_moves(b) && !b->asleep;
        o->backs.p[i] = phbody_moves(b) ? d33_inverse(&b->inertia) : D33_NONE;
        now[i] = (PhNow){.v = b->asleep ? D0 : b->v, .w = b->asleep ? D0 : b->w, .dr = D33_ONE, .im = on ? 1. / b->mass : 0., .q = b->at.q, .thin = b->damp};
        if (on) { D33 r = dq_mat(b->at.q); now[i].ii = d33_seen(&r, &o->backs.p[i]); }
    }
    pulled(w, &o->now);
    // The last one stands for what never moves.
    now[n] = (PhNow){.dr = D33_ONE, .q = DQ_STILL};
    PhTouches *touches = &w->touches;
    SIZED(m, o->alive, touches->n);
#define A_OF(t) (&now[(t)->key[0] < n ? (t)->key[0] : n])
#define B_OF(t) (&now[(t)->key[2]])
    for (size_t i = 0; i < touches->n; i++) {
        PhTouch *t = &touches->p[i]; const PhNow *a = A_OF(t), *b = B_OF(t);
        o->alive.p[i] = a->im + b->im > 0.;
        if (!o->alive.p[i]) continue;
        for (size_t k = 0; k < t->count; k++) {
            PhHeld *p = &t->p[k];
            p->mn = eased(a, b, p, t->n);
            p->mt[0] = eased(a, b, p, t->t[0]); p->mt[1] = eased(a, b, p, t->t[1]);
            p->v0 = ddot(speed_of(a, b, p->ra, p->rb), t->n);
            p->top = p->sum = 0.;
        }
        D33 s = d33_add(&a->ii, &b->ii);
        t->mr = 3. / most(s.r[0].c[0] + s.r[1].c[1] + s.r[2].c[2], 1e-300);
    }
    PhJoints *joints = &w->joints;
    o->ready.n = 0;
    for (size_t i = 0; i < joints->n; i++) {
        PhJoint *j = &joints->p[i];
        j->pull = 0.;
        if (!j->on) { j->jl = j->ja = j->jd = D0; j->jm = 0.; }
        j->between = dsub(AT(w->bodies, j->b).at.x, AT(w->bodies, j->a).at.x);
        if (j->on && now[j->a].im + now[j->b].im > 0.) PUSH(m, o->ready, (Held){.joint = i});
    }
    // As stiff as so small a step can be: a stack does not sag into itself.
    const double out = o->hair > 0. ? o->out : 1.5;        // no quicker out of each other than this, or a heap bursts
    Soft hard = soft(0.25 * ih, 10., h), stiff = soft(least(0.25 * ih, 120.), 4., h);
#define JOINTS(what) for (size_t i = 0; i < o->ready.n; i++) { Held *r = &o->ready.p[i]; PhJoint *j = &joints->p[r->joint]; PhNow *a = &now[j->a], *b = &now[j->b]; what; }
#define TOUCHES(what) for (size_t i = 0; i < touches->n; i++) if (o->alive.p[i]) { PhTouch *t = &touches->p[i]; PhNow *a = A_OF(t), *b = B_OF(t); what; }
    for (size_t step = 0; step < w->steps; step++) {
        for (size_t i = 0; i < n; i++) {
            PhNow *s = &now[i];
            if (!(s->im > 0.)) continue;
            s->v = dmul(dmad(s->v, s->fv, h), 1. / (1. + h * s->thin));
            s->w = dmul(dmad(s->w, s->fw, h), 1. / (1. + h * s->thin * 2.5));
        }
        // How two places give to a push, as they lie by now: a chain under weight would be driven by arms a moment old.
        JOINTS({
            r->ra = d33_on(&a->dr, dq_turn(all[j->a].at.q, j->fa.x)); r->rb = d33_on(&b->dr, dq_turn(all[j->b].at.q, j->fb.x));
            D33 x = gives(a, r->ra); D33 y = gives(b, r->rb); D33 s = d33_add(&x, &y);
            r->give = d33_inverse(&s);
        })
        JOINTS({
            push(a, b, r->ra, r->rb, j->jl); spin(a, b, dadd(d33_back(&j->ways, j->ja), j->jd));
            // A motor too goes on as hard as it was, or one at its full strength would find that it has given all and give no more.
            if (j->motor.is) { const D3 by = dmul(motor_way(j, a), j->jm); if (j->motor.along) push(a, b, r->ra, r->rb, by); else spin(a, b, by); }
        })
        TOUCHES(touch_warm(t, a, b))
        JOINTS(joint_solve(j, a, b, r, h, &stiff))
        // What keeps things out of each other has the last word; but what has only just met is held off first, or it would slide a moment without grip.
        TOUCHES({ hold(t, a, b, ih, &hard, out); grip(t, a, b); })
        for (size_t i = 0; i < n; i++) {
            const PhBody *b = &all[i];
            if (now[i].im == 0. && (b->mass > 0. || ddot(b->v, b->v) + ddot(b->w, b->w) == 0.)) continue;
            goes(&now[i], b, &o->backs.p[i], h, o->hair > 0. ? o->fastest : 0.);
        }
        JOINTS(joint_solve(j, a, b, r, h, NULL))
        TOUCHES({ grip(t, a, b); hold(t, a, b, ih, NULL, out); })
    }
    // What springs back.
    TOUCHES(if (t->bounce > 0.) bounce_off(t, a, b))
    JOINTS({ (void)a; (void)b; j->pull = dlen(j->jl) * ih; })
    for (size_t i = 0; i < n; i++) {
        PhBody *b = &all[i]; const PhNow *s = &now[i];
        if (b->gone || b->asleep) continue;
        if (!dfinite(s->dx) || !dfinite(s->v) || !dfinite(s->w)) { b->v = b->w = D0; continue; }
        b->at.x = dadd(b->at.x, s->dx);
        b->at.q = s->q;
        if (b->mass <= 0.) continue;
        b->v = s->v; b->w = s->w;
        b->still = dlen(b->v) < STILL_V && dlen(b->w) < most(STILL_W, STILL_V / most(phbody_far(b), 0.02) * 0.6) ? b->still + w->dt : 0.;
    }
}

// ---- what breaks
/// The bonds each breakable body's hits are too much for.
static Cuts strained(const World *w, Mem *m) {
    Cuts out = {0};
    for (size_t i = 0; i < w->bodies.n; i++) {
        const PhBody *b = &w->bodies.p[i];
        if (!b->bonds || !phbody_moves(b)) continue;
        double work = 0., area = -0.; D3 at = D0;
        for (size_t k = 0; k < w->touches.n; k++) {
            const PhTouch *t = &w->touches.p[k];
            if (t->key[0] != i && t->key[2] != i) continue;
            for (size_t c = 0; c < t->count; c++) {
                const PhHeld *p = &t->p[c];
                double e = 0.5 * p->sum * most(-p->v0, 0.);
                if (p->v0 > -0.35 * b->bonds->breaks) continue;
                work += e;
                D33 r = dq_mat(b->at.q);
                at = dmad(at, t->key[2] == i ? p->lb : d33_back(&r, p->ra), e);
            }
        }
        double need = 0.5 * b->mass * b->bonds->breaks * b->bonds->breaks;
        if (work <= 0.02 * need) continue;
        at = dmul(at, 1. / work);
        const PhBonds *held = &b->bonds->held; Keyeds order = {0}, spare = {0}; Flags cut = {0}; bool any = false;
        SIZED(m, order, held->n); SIZED(m, cut, held->n); FILL(cut, 0);
        for (size_t k = 0; k < held->n; k++) { area += held->p[k].area; order.p[k] = (Keyed){dkey(dlen(dsub(held->p[k].at, at))), (uint32_t)k}; }
        // Nearest first, until the work is spent.
        sort_keyed(m, &order, &spare, 1);
        double left = work / need * area;
        for (size_t k = 0; k < order.n; k++) { left -= held->p[order.p[k].v].area; if (left < 0.) break; cut.p[order.p[k].v] = 1; any = true; }
        if (any) PUSH(m, out, (Cut){i, cut});
    }
    return out;
}
Ids phworld_split(World *w, size_t i, Flags cut) {
    Mem *m = w->mem; Ids made = {0}, up = {0}; Flags used = {0}; PhBonds kept = {0}; size_t cap = 0;
    const PhBody old = AT(w->bodies, i); const Bonds *bonds = old.bonds;
    if (!bonds) return made;
    size_t n = bonds->own.n, lots = 0;
    SIZED(m, up, n); SIZED(m, used, n); FILL(used, 0);
    for (size_t k = 0; k < n; k++) up.p[k] = (uint32_t)k;
    for (size_t k = 0; k < bonds->held.n; k++) {
        const PhBond *h = &bonds->held.p[k];
        if (k < cut.n && cut.p[k]) continue;
        // One not spoken of is neither cut nor held (the Rust pairs the two lists).
        if (k >= cut.n) break;
        join(&up, h->a, h->b);
        PUSH(m, kept, *h);
    }
    for (size_t k = 0; k < bonds->piece.n; k++) { uint8_t *u = &AT(used, root(&up, bonds->piece.p[k])); lots += !*u; *u = 1; }
    if (lots < 2) {
        Bonds *own = mem_grow(m, NULL, &cap, 1, sizeof *own);
        *own = *bonds; own->held = kept;
        w->bodies.p[i].bonds = own;
        return made;
    }
    for (uint32_t r = 0; r < n; r++) {
        if (!used.p[r]) continue;
        Heft heft = {0}; Convexes mine = {0}; size_t cap2 = 0, cap3 = 0;
        Bonds *own = mem_grow(m, NULL, &cap2, 1, sizeof *own);
        own->breaks = bonds->breaks;
        for (uint32_t p = 0; p < n; p++) if (root(&up, p) == r) heft = heft_with(&heft, &bonds->own.p[p]);
        for (size_t s = 0; s < bonds->piece.n; s++) if (root(&up, bonds->piece.p[s]) == r) { PUSH(m, mine, AT(*old.shapes, s)); PUSH(m, own->piece, bonds->piece.p[s]); }
        Convexes *shapes = mem_grow(m, NULL, &cap3, 1, sizeof *shapes); *shapes = mine;
        PhBody b = phbody_new(m, old.name, shapes, &heft, old.at);
        b.v = dadd(old.v, dcross(old.w, dsub(b.at.x, old.at.x))); b.w = old.w;
        b.friction = old.friction; b.bounce = old.bounce; b.roll = old.roll; b.damp = old.damp; b.group = old.group; b.tag = old.tag;
        for (size_t k = 0; k < kept.n; k++) if (root(&up, kept.p[k].a) == r) { PhBond h = kept.p[k]; h.at = dsub(h.at, heft.at); PUSH(m, own->held, h); }
        // Its pieces keep their numbers, so whoever draws them knows which is which.
        for (size_t p = 0; p < n; p++) { Heft h = bonds->own.p[p]; h.at = dsub(h.at, heft.at); PUSH(m, own->own, h); }
        b.bonds = own;
        PUSH(m, made, (uint32_t)phworld_add(w, b));
    }
    w->bodies.p[i].gone = true;
    size_t to = 0;
    for (size_t k = 0; k < w->touches.n; k++) {
        const PhTouch *t = &w->touches.p[k];
        if (t->key[0] == i || t->key[2] == i) { for (int e = 0; e < 4; e += 2) if (t->key[e] < w->bodies.n) phworld_wake(w, t->key[e]); continue; }
        if (to != k) w->touches.p[to] = *t;
        to++;
    }
    w->touches.n = to;
    // What it hung on goes with the lot nearest.
    for (size_t k = 0; k < w->joints.n; k++) for (int side = 0; side < 2; side++) {
        PhJoint *j = &w->joints.p[k]; size_t *body = side ? &j->b : &j->a; DPose *f = side ? &j->fb : &j->fa;
        if (*body != i) continue;
        D3 p = dpose_point(&old.at, f->x); size_t best = i; int64_t far = 0;
        for (size_t q = 0; q < made.n; q++) { int64_t d = drank(dlen(dsub(w->bodies.p[made.p[q]].at.x, p))); if (!q || d < far) { far = d; best = made.p[q]; } }
        DPose there = dpose_then(&old.at, f), back = dpose_undo(&w->bodies.p[best].at);
        *f = dpose_then(&back, &there);
        *body = best;
    }
    PUSH(m, w->broke, (PhBroke){i, w->time, made});
    return made;
}

/// Meetings that began in this step, or struck again.
static void heard(World *w) {
    PhHits *met = &w->room->met;
    met->n = 0;
    for (size_t i = 0; i < w->touches.n; i++) {
        const PhTouch *t = &w->touches.p[i]; double push_ = 0., speed = 0.; D3 at = D0;
        for (size_t k = 0; k < t->count; k++) {
            const PhHeld *p = &t->p[k];
            push_ += p->sum;
            if (p->sum > 0.) speed = most(speed, -p->v0);
            at = dmad(at, dadd(w->bodies.p[t->key[2]].at.x, p->rb), p->sum);
        }
        if (push_ <= 0. || speed < w->loud) continue;
        // In the order of who met whom.
        uint64_t x = (uint64_t)t->key[0] << 32 | t->key[2]; size_t to = met->n;
        while (to && ((uint64_t)met->p[to - 1].a << 32 | met->p[to - 1].b) > x) to--;
        if (!to || met->p[to - 1].a != t->key[0] || met->p[to - 1].b != t->key[2]) {
            PUSH(w->mem, *met, (PhHit){0});
            memmove(met->p + to + 1, met->p + to, (met->n - 1 - to) * sizeof *met->p);
            met->p[to] = (PhHit){.t = w->time, .a = t->key[0], .b = t->key[2], .sa = t->key[1], .sb = t->key[3]};
            to++;
        }
        PhHit *e = &met->p[to - 1];
        e->at = dadd(e->at, at);
        e->push += push_;
        if (speed > e->speed) { e->speed = speed; e->sa = t->key[1]; e->sb = t->key[3]; }
    }
    for (size_t i = 0; i < met->n; i++) {
        PhHit h = met->p[i]; uint64_t x = (uint64_t)h.a << 32 | h.b; size_t lo = 0, hi = w->heard.n;
        h.at = dmul(h.at, 1. / h.push);
        while (lo < hi) { size_t mid = (lo + hi) / 2; if (w->heard.p[mid].pair < x) lo = mid + 1; else hi = mid; }
        // A thing that rattles is one sound.
        bool had = lo < w->heard.n && w->heard.p[lo].pair == x;
        if (h.t - (had ? w->heard.p[lo].t : -1.) < 0.08) continue;
        if (!had) { PUSH(w->mem, w->heard, (PhHeard){0}); memmove(w->heard.p + lo + 1, w->heard.p + lo, (w->heard.n - 1 - lo) * sizeof *w->heard.p); }
        w->heard.p[lo] = (PhHeard){x, h.t};
        PUSH(w->mem, w->hits, h);
    }
}

#define AGAIN(to, from) do { SIZED(w->mem, to, (from).n); copy((to).p, (from).p, (from).n * sizeof *(from).p); } while (0)
void phworld_step(World *w) {
    struct WorldRoom *o = w->room; bool breaks = false;
    for (size_t i = 0; i < w->bodies.n; i++) { const PhBody *b = &w->bodies.p[i]; breaks = breaks || (b->bonds && phbody_moves(b) && !b->asleep); }
    // What breaks does so before it stops what it hit: the step is made again with the pieces.
    for (int again = 0; again < 4; again++) {
        if (breaks) { AGAIN(o->bodies, w->bodies); AGAIN(o->joints, w->joints); AGAIN(o->kept, w->touches); }
        touching(w);
        rest(w);
        solve(w);
        if (!breaks || again == 3) break;
        Mem own; mem_open(&own);
        Cuts cuts = strained(w, &own);
        if (cuts.n) { AGAIN(w->bodies, o->bodies); AGAIN(w->joints, o->joints); AGAIN(w->touches, o->kept); }
        for (size_t i = 0; i < cuts.n; i++) phworld_split(w, cuts.p[i].body, cuts.p[i].cut);
        size_t many = cuts.n;
        mem_close(&own);
        if (!many) break;
    }
    heard(w);
    w->force.n = 0;
    w->time += w->dt;
    for (size_t i = 0; i < w->joints.n; i++) {
        PhJoint *j = &w->joints.p[i];
        if (j->on && j->pull > j->snaps) { j->on = false; PUSH(w->mem, w->snapped, (PhSnapped){i, w->time}); AT(w->bodies, j->a).still = 0.; AT(w->bodies, j->b).still = 0.; }
    }
}
bool phworld_settle(World *w, double most_) {
    size_t n = place(ceil(most_ / w->dt));
    for (size_t i = 0; i < n; i++) { phworld_step(w); if (phworld_rests(w)) return true; }
    return false;
}
double phworld_deepest(const World *w) {
    double o = 0.;
    for (size_t i = 0; i < w->touches.n; i++) for (size_t k = 0; k < w->touches.p[i].count; k++) o = most(o, -(w->touches.p[i].p[k].s0 + PH_SKIN));
    return o;
}
PhLeans phworld_leaning(Mem *m, const World *w) {
    PhLeans o = {0};
    for (size_t i = 0; i < w->touches.n; i++) {
        const PhTouch *t = &w->touches.p[i]; bool any = false;
        for (size_t k = 0; k < t->count; k++) any = any || t->p[k].jn > 0.;
        if (any) PUSH(m, o, (PhLean){t->key[0], t->key[2], dadd(w->bodies.p[t->key[2]].at.x, t->p[0].rb)});
    }
    return o;
}
PhJoint phworld_joint(const World *w, size_t a, size_t b, DPose frame) {
    DPose ua = dpose_undo(&AT(w->bodies, a).at), ub = dpose_undo(&AT(w->bodies, b).at);
    return (PhJoint){.name = "", .a = a, .b = b, .fa = dpose_then(&ua, &frame), .fb = dpose_then(&ub, &frame), .lin = {PH_LOCK, PH_LOCK, PH_LOCK}, .ang = {PH_FREE, PH_FREE, PH_FREE}, .snaps = INFINITY, .on = true, .ways = D33_ONE};
}
static double deeper(double deep, const PhMeeting *p) { for (size_t i = 0; i < p->count; i++) deep = most(deep, -p->p[i].d); return deep; }
double phworld_sunk(World *w, size_t i, const Ats *others) {
    const PhBody *b = &AT(w->bodies, i); D33 m = dq_mat(b->at.q); double deep = 0.; Work *k = &w->room->work[0]; PhMeeting met;
    for (size_t n = 0; n < b->shapes->n; n++) {
        const Convex *s = &b->shapes->p[n];
        if (w->has_floor) {
            double low = -MOST_D;
            for (size_t p = 0; p < s->p.n; p++) low = most(low, w->floor - (ddot(m.r[2], s->p.p[p]) + b->at.x.c[2] - s->r));
            deep = most(deep, low);
        }
        D3 c = dadd(d33_on(&m, s->middle), b->at.x);
        for (size_t g = 0; g < w->ground.n; g++) {
            const PhGround *land = w->ground.p[g].g;
            k->hit.n = 0;
            terrain_near(w->mem, land, d3(c.c[0] - s->reach, c.c[1] - s->reach, c.c[2] - s->reach), d3(c.c[0] + s->reach, c.c[1] + s->reach, c.c[2] + s->reach), &k->hit);
            for (size_t t = 0; t < k->hit.n; t++) if (phmeet_side(w->mem, &k->meet, &AT(land->tris, k->hit.p[t]), s, &m, b->at.x, 0., &met)) deep = deeper(deep, &met);
        }
        for (size_t j = 0; j < others->n && !(w->room->hair > 0.); j++) {
            const PhBody *o = &AT(w->bodies, others->p[j]); D33 mo = dq_mat(o->at.q), back = d33_flip(&mo), rel = d33_mul(&back, &m); D3 x = d33_back(&mo, dsub(b->at.x, o->at.x));
            for (size_t t = 0; t < o->shapes->n; t++) {
                const Convex *a = &o->shapes->p[t]; PhHint hint = {0};
                if (dlen(dsub(dadd(d33_on(&rel, s->middle), x), a->middle)) > s->reach + a->reach) continue;
                if (phmeet_pieces(w->mem, &k->meet, a, s, &rel, x, &hint, 0., &met)) deep = deeper(deep, &met);
            }
        }
    }
    // On its own skin.
    for (size_t j = 0; j < others->n && w->room->hair > 0.; j++) {
        const PhBody *o = &AT(w->bodies, others->p[j]); const Worn *a = worn(w, others->p[j]), *c = worn(w, i); D33 mo = dq_mat(o->at.q), back = d33_flip(&mo), rel = d33_mul(&back, &m); const D3 x = d33_back(&mo, dsub(b->at.x, o->at.x)); PhHint hint = {0};
        if (dlen(x) > a->far + c->far) continue;
        if ((a->full && c->full) || !a->skin || !c->skin) { if (phmeet_pieces(w->mem, &k->meet, &AT(*o->shapes, 0), &AT(*b->shapes, 0), &rel, x, &hint, 0., &met)) deep = deeper(deep, &met); }
        else deep = most(deep, husk_deep(a->skin, c->skin, &rel, dadd(dsub(x, d33_on(&rel, c->middle)), a->middle), 0., NULL));
    }
    return deep;
}
typedef struct { const World *w; double part; Reals out; } Deeps;
static void deep_some(void *of, size_t from, size_t to) {
    const Deeps *s = of; const World *w = s->w;
    for (size_t n = from; n < to; n++) {
        const uint64_t x = AT(w->room->pairs, n); const size_t i = x >> 32, j = (uint32_t)x; const Worn *a = worn(w, i), *b = worn(w, j);
        s->out.p[n] = 0.;
        if (!a->skin || !b->skin) continue;
        const PhBody *p = &AT(w->bodies, i), *q = &AT(w->bodies, j); const D33 ma = dq_mat(p->at.q), mb = dq_mat(q->at.q), back = d33_flip(&ma), rel = d33_mul(&back, &mb);
        const double deep = husk_deep(a->skin, b->skin, &rel, dadd(dsub(d33_back(&ma, dsub(q->at.x, p->at.x)), d33_on(&rel, b->middle)), a->middle), 0., NULL);
        if (deep > s->part * least(a->skin->size, b->skin->size)) s->out.p[n] = deep;
    }
}
PhDepths phworld_depths(Mem *m, World *w, double part) {
    PhDepths o = {0}; Deeps s = {.w = w, .part = part}; Mem own; mem_open(&own);
    find_pairs(w);
    SIZED(&own, s.out, w->room->pairs.n);
    share(s.out.n, 8, w->threads, deep_some, &s);
    for (size_t n = 0; n < s.out.n; n++) if (s.out.p[n] > 0.) {
        const uint64_t x = w->room->pairs.p[n]; const PhDepth one = {x >> 32, (uint32_t)x, s.out.p[n]}; size_t at = o.n;
        PUSH(m, o, one);
        for (; at && o.p[at - 1].deep < one.deep; at--) o.p[at] = o.p[at - 1];
        o.p[at] = one;
    }
    mem_close(&own);
    return o;
}
