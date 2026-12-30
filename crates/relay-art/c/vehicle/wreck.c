// What becomes of a vehicle that was run into something, burnt and left: sheet pushed in and creased, glass gone but for its shards,
// tyres flat, doors hanging, planks stove in, sails in rags. The C of src/vehicle/wreck.rs.
#include <stdlib.h>
#include <float.h>
#include "vehicle/fly.h"
#include "vehicle/keel.h"
#include "vehicle/parts.h"
#include "vehicle/crash.h"
#include "vehicle/roll.h"

typedef const char *Name;
LIST(Name, Names);

static uint64_t rolled(uint64_t x, int by) { return x << by | x >> (64 - by); }
static double dice(const int64_t p[3], uint64_t seed) {
    static const uint64_t K[3] = {0x9E3779B97F4A7C15u, 0xC2B2AE3D27D4EB4Fu, 0x165667B19E3779F9u};
    uint64_t h = seed * 0x9E3779B97F4A7C15u;
    for (int i = 0; i < 3; i++) h = rolled(h ^ (uint64_t)p[i] * K[i], 27) * 0x9FB21C651E98DF25u;
    return (double)((h ^ h >> 29) >> 11) / 9007199254740992.;
}
/// -1 to 1, smooth, one hill about every `size` metres.
static double noise(D3 p, double size, uint64_t seed) {
    double i[3], f[3], v = 0.;
    for (int k = 0; k < 3; k++) { double q = p.c[k] / size; i[k] = floor(q); double t = q - i[k]; f[k] = t * t * (3. - 2. * t); }
    for (int c = 0; c < 8; c++) {
        int64_t at[3];
        double w = 1.;
        for (int k = 0; k < 3; k++) { int o = c >> k & 1; w *= o ? f[k] : 1. - f[k]; at[k] = (int64_t)((uint64_t)whole(i[k]) + (uint64_t)o); }
        v += w * dice(at, seed);
    }
    return v * 2. - 1.;
}
static double rags(D3 p, double size, uint64_t seed) { return noise(p, size, seed) + 0.55 * noise(p, size * 0.43, seed + 1) + 0.30 * noise(p, size * 0.19, seed + 2); }

// ---- finer triangles, and fewer
typedef struct { uint64_t key; uint32_t mid; } Halved;
LIST(Halved, Halveds);
/// The point in the middle of an edge, made when it is first asked for. The table has room for twice as many edges as there are.
static uint32_t middle(Shell *s, Halveds table, uint32_t a, uint32_t b, D3 mid) {
    uint64_t key = (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a);
    size_t i = (key * 0x9E3779B97F4A7C15u >> 20) % table.n;
    while (AT(table, i).mid != UINT32_MAX) { if (AT(table, i).key == key) return AT(table, i).mid; i = i + 1 < table.n ? i + 1 : 0; }
    D3 n = dadd(AT(s->n, a), AT(s->n, b));
    AT(table, i) = (Halved){key, shell_own(s, mid, dlen(n) > 1e-9 ? dunit(n) : d3(0., 0., 0.))};
    return AT(table, i).mid;
}
/// Edges longer than `longest` halved until none is, where `there` says so of an edge's middle.
static void finer(Shell *s, double longest, Which there) {
    // By which of its edges are halved: the triangles it becomes, from its corners 0 to 2 and the middles 3 to 5 of its edges.
    static const int8_t CUT[8][4][3] = {{{0, 1, 2}, {-1}}, {{0, 3, 2}, {3, 1, 2}, {-1}}, {{0, 1, 4}, {0, 4, 2}, {-1}}, {{0, 3, 2}, {3, 4, 2}, {3, 1, 4}, {-1}},
        {{0, 1, 5}, {5, 1, 2}, {-1}}, {{0, 3, 5}, {3, 1, 5}, {5, 1, 2}, {-1}}, {{0, 1, 4}, {0, 4, 5}, {5, 4, 2}, {-1}}, {{0, 3, 5}, {3, 1, 4}, {5, 4, 2}, {3, 4, 5}}};
    for (int go = 0; go < 7; go++) {
        Mem own;
        mem_open(&own);
        Halveds table = {0};
        SIZED(&own, table, s->t.n * 6 + 1);
        FILL(table, ((Halved){0, UINT32_MAX}));
        Tris tris = AGAIN(&own, s->t);
        Flags soft = AGAIN(&own, s->soft);
        s->t.n = s->soft.n = 0;
        bool any = false;
        for (size_t i = 0; i < tris.n; i++) {
            Tri t = AT(tris, i);
            uint32_t at[6] = {t.v[0], t.v[1], t.v[2], 0, 0, 0};
            unsigned halved = 0;
            for (int k = 0; k < 3; k++) {
                uint32_t a = t.v[k], b = t.v[(k + 1) % 3];
                D3 p = AT(s->p, a), q = AT(s->p, b), mid = d3((p.c[0] + q.c[0]) / 2., (p.c[1] + q.c[1]) / 2., (p.c[2] + q.c[2]) / 2.);
                if (!(dlen(dsub(p, q)) > longest) || !there.f(there.of, mid)) continue;
                at[3 + k] = middle(s, table, a, b, mid);
                halved |= 1u << k;
                any = true;
            }
            for (int j = 0; j < 4 && CUT[halved][j][0] >= 0; j++) {
                const int8_t *c = CUT[halved][j];
                PUSH(s->mem, s->t, ((Tri){{SPOT(at, c[0]), SPOT(at, c[1]), SPOT(at, c[2])}}));
                PUSH(s->mem, s->soft, AT(soft, i));
            }
        }
        mem_close(&own);
        if (!any) break;
    }
}
/// Only the triangles whose middle it says so of.
static void keep(Shell *s, Which f) {
    size_t n = 0;
    for (size_t i = 0; i < s->t.n; i++) {
        Tri t = AT(s->t, i);
        if (!f.f(f.of, dmul(dadd(dadd(AT(s->p, t.v[0]), AT(s->p, t.v[1])), AT(s->p, t.v[2])), 1. / 3.))) continue;
        AT(s->t, n) = t;
        AT(s->soft, n) = AT(s->soft, i);
        n++;
    }
    s->t.n = s->soft.n = n;
}
static bool anywhere(const void *of, D3 p) { (void)of; (void)p; return true; }
// ---- what is done to it
/// All that is on some bones, or on all when none are named, moved by one rule: sheets, bones and points alike.
static bool among(const Names *only, const char *n) { if (!only) return true; EACH(Name, x, *only) if (craft_is(x, n)) return true; return false; }
static void moved(Craft *b, const Names *only, Bend3 f) {
    for (size_t i = 0; i < b->parts.n; i++) if (among(only, AT(b->parts, i)->bone)) shell_bent(&AT(b->parts, i)->s, f);
    for (size_t i = 0; i < b->bones.n; i++) { VehicleBone *k = &AT(b->bones, i); if (among(only, k->name)) k->at = f.f(f.of, k->at); }
    for (size_t i = 0; i < b->points.n; i++) { VehiclePoint *k = &AT(b->points, i); if (among(only, k->bone)) k->at = f.f(f.of, k->at); }
}

typedef struct { D3 at; double r; } Ball;
static bool in_ball(const void *of, D3 p) { const Ball *k = of; return dlen(dsub(p, k->at)) < k->r; }
typedef struct { Blows blows; uint64_t seed; } Pushed;
static D3 pushed(const void *of, D3 p) {
    const Pushed *k = of;
    uint64_t seed = k->seed;
    D3 q = p;
    EACH(Blow, b, k->blows) {
        double d = dlen(dsub(p, b.at)) / b.r;
        if (d >= 1.) continue;
        double w = power(1. - d * d, 2), far = dlen(b.push);
        // Sheet folds rather than flows: sharp ridges across the push, fewer the further from the middle.
        double ridge = 1. - fabs(noise(p, b.r * 0.30, seed + 5)) * 2., small = 1. - fabs(noise(p, b.r * 0.13, seed + 9)) * 2.;
        double much = w * (1. + 0.30 * noise(p, b.r * 0.5, seed));
        D3 side = d3(noise(p, b.r * 0.35, seed + 11), noise(p, b.r * 0.35, seed + 12), noise(p, b.r * 0.35, seed + 13));
        q = dadd(dmad(q, b.push, much), dmul(dadd(dmul(dunit(b.push), 0.22 * ridge + 0.10 * small), dmul(side, 0.16)), far * sqrt(w) * (1. - 0.3 * d)));
    }
    return q;
}
/// `fold`: how long the edges are in what was hit, by how wide the blow was.
static void hit_by(Craft *b, uint64_t seed, Blows blows, double fold) {
    EACH(PartAt, p, b->parts) {
        if (p->of == RUBBER || p->of == ROPE || p->of == SAIL || p->of == GLOW) continue;
        EACH(Blow, w, blows) { Ball near = {w.at, w.r * 1.05}; finer(&p->s, most(w.r * fold, 0.05) * b->coarse, (Which){in_ball, &near}); }
    }
    Pushed of = {blows, seed};
    moved(b, NULL, (Bend3){pushed, &of});
}
static void hit(Craft *b, uint64_t seed, Blows blows) { hit_by(b, seed, blows, 0.11); }

typedef struct { Stand from, to; } Swung;
static D3 swung(const void *of, D3 p) {
    const Swung *k = of;
    D3 d = dsub(p, k->from.o);
    return stand_of(k->to, d3(ddot(d, k->from.x), ddot(d, k->from.y), ddot(d, k->from.z)));
}
/// What hangs on a bone turned about its hinge, or about `about`, with all that hangs on that.
static void turn(Craft *b, const char *bone, const D3 *about, double deg) {
    const VehicleBone *k = NULL;
    for (size_t i = 0; i < b->bones.n && !k; i++) if (craft_is(AT(b->bones, i).name, bone)) k = &AT(b->bones, i);
    if (!k) return;
    Names all = {0};
    PUSH(b->mem, all, bone);
    for (size_t i = 0; i < all.n; i++) EACH(VehicleBone, x, b->bones) if (craft_is(x.parent, AT(all, i))) PUSH(b->mem, all, x.name);
    Stand f = stand_along(k->at, about ? *about : k->about, d3(0.31, 0.92, 0.23));
    Swung of = {f, stand_turn(f, 2, deg)};
    moved(b, &all, (Bend3){swung, &of});
}
static void swing(Craft *b, const char *bone, double deg) { turn(b, bone, NULL, deg); }
static void none_of(Shell *s) { *s = (Shell){.mem = s->mem}; }
/// `of`: NO_STUFF for all that is on it.
static void gone(Craft *b, const char *bone, Stuff of) { EACH(PartAt, p, b->parts) if (craft_is(p->bone, bone) && (of == NO_STUFF || of == p->of)) none_of(&p->s); }

typedef struct { D3 at; double r; uint64_t seed; } Hole;
static bool past_hole(const void *of, D3 p) { const Hole *k = of; return dlen(dsub(p, k->at)) > k->r * (1. + 0.42 * rags(p, k->r * 0.6, k->seed)); }
/// Broken through: nothing of those stuffs left within about `r` of a place.
static void hole(Craft *b, uint64_t seed, unsigned stuffs, D3 at, double r) {
    Ball near = {at, r * 1.4};
    Hole h = {at, r, seed};
    EACH(PartAt, p, b->parts) if (stuffs >> p->of & 1) { finer(&p->s, r * 0.30, (Which){in_ball, &near}); keep(&p->s, (Which){past_hole, &h}); }
}
typedef struct { double share; uint64_t seed; } Shards;
static bool shard(const void *of, D3 p) { const Shards *k = of; return noise(p, 0.42, k->seed + 31) + 0.7 * noise(p, 0.11, k->seed + 32) < k->share; }
/// Glass: here a pane gone, there its corners still in the frame.
static void glass(Craft *b, uint64_t seed, double share) {
    Shards of = {share, seed};
    EACH(PartAt, p, b->parts) if (p->of == GLASS) { finer(&p->s, 0.11 * b->coarse, (Which){anywhere, NULL}); keep(&p->s, (Which){shard, &of}); }
}

typedef struct { Lower lower; const D3 *wheel; bool rubber; } Sunk;
static D3 sunk(const void *of, D3 p) {
    const Sunk *k = of;
    double z = p.c[2] - (k->wheel ? k->lower(k->wheel->c[0], k->wheel->c[1]) : k->lower(p.c[0], p.c[1]));
    if (!k->rubber || z > 0.05) return d3(p.c[0], p.c[1], z < 0.004 && p.c[2] > -0.001 ? 0.004 : z);
    double press = 0.05 - z;
    // It bulges by a third, no more: rubber, not dough.
    return d3(p.c[0] + (p.c[0] - k->wheel->c[0]) * 0.33 * ease(0., 0.10, press), p.c[1] + (p.c[1] - k->wheel->c[1]) * press * 0.6, most(0.05 - press * 0.45, 0.002));
}
/// It stands lower; tyres are pressed flat on the floor and bulge there.
static void sink(Craft *b, Lower f) {
    EACH(PartAt, p, b->parts) {
        const D3 *w = NULL;
        for (size_t i = 0; i < b->bones.n && !w; i++) { const VehicleBone *k = &AT(b->bones, i); if (!strncmp(k->name, "wheel", 5) && craft_is(k->name, p->bone)) w = &k->at; }
        Sunk of = {f, w, p->of == RUBBER && w};
        shell_bent(&p->s, (Bend3){sunk, &of});
    }
    for (size_t i = 0; i < b->bones.n; i++) { D3 *at = &AT(b->bones, i).at; at->c[2] -= f(at->c[0], at->c[1]); }
    for (size_t i = 0; i < b->points.n; i++) { D3 *at = &AT(b->points, i).at; at->c[2] -= f(at->c[0], at->c[1]); }
}
static double car_low(double x, double y) { return 0.085 + 0.035 * x + (y > 0. ? 0.022 * y * (1. + x) : 0.); }
static double pickup_low(double x, double y) { return 0.085 - 0.04 * x + (y < 0. ? -0.018 * y * (1. - x) : 0.); }
static double truck_low(double x, double y) { return 0.10 - 0.035 * x + (y < 0. ? -0.016 * y * (1. - 0.6 * x) : 0.); }
static double carrier_low(double x, double y) { return 0.11 + (y < 0. ? -0.03 * y * (1. + 0.45 * x) : 0.); }
static double bike_low(double x, double y) { (void)x; (void)y; return 0.045; }

static D3 framed(const void *of, D3 p) { return stand_of(*(const Stand *)of, p); }
static D3 lowered(const void *of, D3 p) { return d3(p.c[0], p.c[1], p.c[2] - *(const double *)of); }
/// Laid over by degrees about y and x, and down on the floor again.
static void lay(Craft *b, double over, double fore) {
    Stand f = stand_turn(stand_turn(HERE, 1, over), 0, fore);
    moved(b, NULL, (Bend3){framed, &f});
    double low = DBL_MAX;
    EACH(PartAt, p, b->parts) for (size_t i = 0; i < p->s.t.n; i++) for (int k = 0; k < 3; k++) low = least(low, AT(p->s.p, AT(p->s.t, i).v[k]).c[2]);
    moved(b, NULL, (Bend3){lowered, &low});
}

/// Where fire was, for the paint: a place, how far it reached.
Fires wreck_burnt(const char *kind) {
    static const struct { const char *kind; size_t n; Fire at[2]; } FIRES[] = {
        {"car", 1, {{{{0.2, -1.7, 0.8}}, 1.25}}}, {"pickup", 2, {{{{0.1, -2.0, 1.0}}, 1.35}, {{{0., 1.9, 0.8}}, 0.9}}},
        {"truck", 2, {{{{0.6, -3.4, 1.5}}, 1.7}, {{{0.2, 3.0, 2.0}}, 1.3}}}, {"armoured", 2, {{{{0., -0.2, 2.2}}, 1.6}, {{{0.9, 2.4, 1.6}}, 1.3}}},
        {"motorbike", 1, {{{{0., 0.0, 0.55}}, 0.55}}}, {"ship", 2, {{{{-3.0, -5.0, 6.8}}, 3.6}, {{{2.0, 8.0, 7.5}}, 3.0}}},
        {"hovercraft", 2, {{{{-0.5, 1.9, 1.3}}, 1.7}, {{{0.9, 3.0, 1.9}}, 0.9}}}, {"spaceship", 2, {{{{1.6, 2.6, 1.4}}, 1.9}, {{{-0.6, -3.8, 1.7}}, 1.0}}}};
    for (size_t i = 0; i < sizeof FIRES / sizeof *FIRES; i++) if (craft_is(FIRES[i].kind, kind)) return (Fires){FIRES[i].at, FIRES[i].n};
    Fires f = fly_burnt(kind);
    return f.n ? f : wreck_scorched(kind);
}

// ---- the same for others
double crash_noise(D3 p, double size, uint64_t seed) { return noise(p, size, seed); }
void crash_hit(Craft *b, uint64_t seed, Knocks all) {
    Blows blows = {0};
    EACH(Knock, k, all) PUSH(b->mem, blows, ((Blow){k.at, k.r, k.push}));
    hit(b, seed, blows);
}
void crash_turn(Craft *b, const char *bone, const D3 *about, double deg) { turn(b, bone, about, deg); }
void crash_gone(Craft *b, const char *bone, Stuff of) { gone(b, bone, of); }
void crash_hole(Craft *b, uint64_t seed, unsigned stuffs, D3 at, double r) { hole(b, seed, stuffs, at, r); }
void crash_glass(Craft *b, uint64_t seed, double share) { glass(b, seed, share); }
void crash_lay(Craft *b, double over, double fore) { lay(b, over, fore); }
void crash_bent(Craft *b, const char *const *bones, size_t n, Bend3 f) {
    Names only = {0};
    for (size_t i = 0; i < n; i++) PUSH(b->mem, only, bones[i]);
    moved(b, n ? &only : NULL, f);
}
typedef struct { D3 at, way; double rag; uint64_t seed; double near, reach; } Snapped;
static bool by_snap(const void *of, D3 p) { const Snapped *k = of; return fabs(ddot(dsub(p, k->at), k->way)) < k->near; }
static bool this_side(const void *of, D3 p) { const Snapped *k = of; return (k->reach > 0. && dlen(dsub(p, k->at)) > k->reach) || ddot(dsub(p, k->at), k->way) < k->rag * rags(p, k->rag * 2.4, k->seed); }
void crash_off(Craft *b, uint64_t seed, const char *bone, D3 at, D3 way, double rag, double reach) {
    Snapped of = {at, dunit(way), rag, seed, 0., reach};
    EACH(PartAt, p, b->parts) if (!bone || craft_is(p->bone, bone)) {
        // Long triangles first, whose middles lie far from the break though they cross it.
        FOR(D2, by, {{16., 40.}}, {{4., 10.}}, {{0.8, 3.}}) { of.near = rag * by.c[1]; finer(&p->s, rag * by.c[0], (Which){by_snap, &of}); }
        keep(&p->s, (Which){this_side, &of});
    }
}
void crash_finer(Craft *b, const char *bone, double longest) { EACH(PartAt, p, b->parts) if (craft_is(p->bone, bone)) finer(&p->s, longest, (Which){anywhere, NULL}); }

// ---- each kind
static void car(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{0.62, -2.05, 0.62}}, 1.25, {{-0.16, 0.40, 0.02}}}, {{{-0.98, 0.35, 0.62}}, 0.62, {{0.17, 0.03, 0.}}}, {{{0.25, 0.25, 1.45}}, 0.75, {{0., 0., -0.13}}},
        {{{-0.55, 2.0, 0.70}}, 0.55, {{0.05, -0.14, 0.}}}));
    swing(b, "bonnet", -13.);
    swing(b, "door_front_l", -47.);
    swing(b, "tailgate", 9.);
    gone(b, "wheel_rear_l", NO_STUFF);
    glass(b, seed, -0.12);
    sink(b, car_low);
}
static void pickup(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{-0.5, -2.55, 0.85}}, 1.3, {{0.12, 0.42, -0.03}}}, {{{0.95, 1.6, 0.85}}, 0.70, {{-0.17, 0., 0.03}}}, {{{-0.2, 0.1, 1.78}}, 0.8, {{0., 0., -0.14}}},
        {{{-0.95, -0.4, 0.8}}, 0.6, {{0.13, 0., 0.}}}));
    swing(b, "bonnet", -20.);
    swing(b, "door_rear_l", -55.);
    swing(b, "tailgate", -96.);
    gone(b, "wheel_front_r", NO_STUFF);
    glass(b, seed, -0.12);
    sink(b, pickup_low);
}
static void truck(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{0.75, -3.65, 1.25}}, 1.35, {{-0.14, 0.42, 0.04}}}, {{{-1.2, 1.2, 2.3}}, 1.5, {{0.26, 0., 0.}}}, {{{1.25, 2.6, 1.7}}, 1.0, {{-0.20, 0., 0.05}}},
        {{{-0.3, -2.7, 2.95}}, 0.9, {{0., 0., -0.14}}}));
    hole(b, seed, ON_SECOND | ON_PAINT | ON_WOOD, d3(-1.25, 0.9, 2.5), 0.42);
    swing(b, "door_l", -38.);
    swing(b, "cargo_door_l", 74.);
    gone(b, "wheel_front_r", NO_STUFF);
    glass(b, seed, -0.10);
    sink(b, truck_low);
}
static void carrier(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{1.35, 0.6, 1.3}}, 0.9, {{-0.18, 0., 0.02}}}, {{{-0.7, -3.0, 1.25}}, 0.9, {{0.05, 0.20, 0.03}}}, {{{0.7, 0.2, 2.3}}, 0.6, {{-0.10, 0.03, -0.03}}}));
    hole(b, seed, ON_PAINT, d3(1.40, 0.75, 1.40), 0.42);
    hole(b, seed, ON_PAINT, d3(0.95, 0.3, 2.35), 0.17);
    hole(b, seed, ON_PAINT | ON_STEEL, d3(1.30, 2.75, 1.25), 0.30);
    gone(b, "wheel_middle_r", RUBBER);
    gone(b, "wheel_rear_l", RUBBER);
    swing(b, "turret", 34.);
    turn(b, "turret", &(D3){{0.4, 1., 0.}}, 7.);
    swing(b, "gun", 9.);
    swing(b, "hatch_commander", 105.);
    swing(b, "hatch_driver", 118.);
    swing(b, "ramp", -112.);
    gone(b, "wheel_front_l", NO_STUFF);
    sink(b, carrier_low);
}
static void motorbike(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{0.10, -0.95, 0.45}}, 0.55, {{-0.09, 0.16, 0.}}}, {{{0.16, -0.18, 0.82}}, 0.24, {{-0.055, 0., -0.01}}}, {{{-0.12, 0.85, 0.70}}, 0.32, {{0.06, -0.06, -0.05}}}));
    hit(b, seed, THE(Blows, {{{0., -0.78, 0.33}}, 0.40, {{0.07, 0.10, 0.}}}, {{{0.30, -0.5, 1.02}}, 0.30, {{-0.05, 0.12, -0.06}}}));
    swing(b, "fork", 27.);
    gone(b, "chassis", SEAT);
    gone(b, "wheel_rear", RUBBER);
    hole(b, seed, ON_PAINT, d3(0., 0.86, 0.72), 0.17);
    hole(b, seed, ON_LAMP, d3(0., -0.72, 0.85), 0.2);
    glass(b, seed, -0.3);
    sink(b, bike_low);
}
static void rowboat(Craft *b, uint64_t seed) {
    unsigned skin = ON_PAINT | ON_SECOND | ON_WOOD;
    hole(b, seed, skin, d3(0.60, -0.55, 0.30), 0.21);
    hole(b, seed, skin, d3(-0.50, 0.95, 0.22), 0.17);
    hole(b, seed, skin, d3(0.42, -1.25, 0.52), 0.13);
    hole(b, seed, ON_DECK, d3(0.16, -0.62, 0.35), 0.13);
    gone(b, "oar_r", NO_STUFF);
    gone(b, "rowlock_r", NO_STUFF);
    turn(b, "oar_l", &(D3){{0., 0., 1.}}, -52.);
    swing(b, "rudder", 31.);
    lay(b, 11., 0.);
}

typedef struct { uint64_t seed; bool rope; } Masts;
static bool still_stands(const void *of, D3 p) {
    const Masts *k = of;
    double x = p.c[1], z = p.c[2];
    return !(z > 20.4 + 0.5 * noise(p, 0.3, k->seed) && x > -3. && x < 4.) && !(k->rope && z > 17. && x > -6.5 && x < 7.) && !(z > 24.4 + 0.3 * noise(p, 0.3, k->seed) && x < -5.);
}
typedef struct { uint64_t seed; double lo, hi; } Torn;
static bool still_hangs(const void *of, D3 p) {
    const Torn *k = of;
    double t = (p.c[2] - k->lo) / (k->hi - k->lo);
    return rags(d3(p.c[0], p.c[1] * 0.15, p.c[2] * 0.42), 1.15, k->seed + 77) + 0.55 < 0.35 + 1.15 * pow(t, 0.8);
}
static void ship(Craft *b, uint64_t seed) {
    ship_liner(b);
    unsigned skin = ON_PAINT | ON_SECOND | ON_WOOD | ON_TRIM;
    Keel h = ship_hull(b->mem);
    FOR(D3, q, {{-5.4, 4.7, 1.25}}, {{1.6, 2.6, 0.95}}, {{6.6, 5.4, 0.80}}, {{-1.4, 6.2, 0.65}}) {
        double y = q.c[0], z = q.c[1], r = q.c[2];
        hole(b, seed, skin, d3(keel_reach(&h, y, z), y, z), r);
        hole(b, seed, skin, d3(-keel_reach(&h, y + 1.3, z - 0.5), y + 1.3, z - 0.5), r * 0.8);
    }
    // The mainmast is gone above its first yard's head, and with it all that hung there.
    EACH(PartAt, p, b->parts) {
        const char *n = p->bone;
        if (craft_is(n, "yard_main_topgallant") || craft_is(n, "yard_main_top") || craft_is(n, "jib_3") || craft_is(n, "yard_fore_topgallant")) { none_of(&p->s); continue; }
        if (craft_is(n, "hull")) { Masts of = {seed, p->of == ROPE}; keep(&p->s, (Which){still_stands, &of}); }
        if (p->of != SAIL) continue;
        finer(&p->s, 0.34, (Which){anywhere, NULL});
        Torn of = {seed, DBL_MAX, -DBL_MAX};
        for (size_t i = 0; i < p->s.t.n; i++) for (int k = 0; k < 3; k++) { double z = AT(p->s.p, AT(p->s.t, i).v[k]).c[2]; of.lo = least(of.lo, z); of.hi = most(of.hi, z); }
        keep(&p->s, (Which){still_hangs, &of});
    }
    turn(b, "yard_main_lower", &(D3){{0., 1., 0.}}, 17.);
    turn(b, "yard_mizzen_top", &(D3){{0., 1., 0.}}, -12.);
    swing(b, "spanker", 24.);
    swing(b, "rudder", 22.);
    lay(b, 8., -1.5);
}

static const double DOWN = 0.50;
static D3 limp(const void *of, D3 p) {
    uint64_t seed = *(const uint64_t *)of;
    double x = p.c[0], y = p.c[1], z = p.c[2];
    if (z > 0.90) return d3(x, y, z - DOWN);
    double t = z / 0.89, k = sin(PI * t), r = most(hypot(x, y), 1e-6);
    double o = 0.10 * (1. - t) + 0.05 * k * noise(p, 0.45, seed) + 0.035 * k * noise(d3(x, y, z * 2.), 0.16, seed + 3);
    return d3(x + x / r * o, y + y / r * o, most(z - DOWN * pow(t, 1.5) - 0.10 * k * (1. + 0.5 * noise(p, 0.6, seed + 1)), 0.004));
}
static void hovercraft(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{-1.0, -2.6, 1.9}}, 1.0, {{0.12, 0.26, -0.04}}}, {{{1.7, 3.0, 2.3}}, 0.75, {{-0.20, 0.03, -0.03}}}, {{{1.3, 0.2, 1.7}}, 0.7, {{-0.14, 0., 0.}}}));
    // The air is out of it: it lies on its hull with the skirt in folds about it.
    EACH(PartAt, p, b->parts) shell_bent(&p->s, craft_is(p->bone, "hull") && p->of == RUBBER ? (Bend3){limp, &seed} : (Bend3){lowered, &DOWN});
    for (size_t i = 0; i < b->bones.n; i++) AT(b->bones, i).at.c[2] -= DOWN;
    for (size_t i = 0; i < b->points.n; i++) AT(b->points, i).at.c[2] -= DOWN;
    hole(b, seed, ON_RUBBER, d3(1.9, -1.2, 0.18), 0.30);
    hole(b, seed, ON_RUBBER, d3(-1.95, 1.4, 0.15), 0.24);
    swing(b, "vane_1_l", 28.);
    swing(b, "vane_2_l", -17.);
    swing(b, "vane_3_l", 40.);
    swing(b, "vane_2_r", 12.);
    turn(b, "radar", &(D3){{0., 1., 0.}}, 21.);
    glass(b, seed, -0.10);
}

static bool at_the_break(const void *of, D3 p) { (void)of; return fabs(p.c[0] + 4.05) < 0.5; }
static bool inside_break(const void *of, D3 p) { return p.c[0] > -4.05 + 0.22 * rags(p, 0.5, *(const uint64_t *)of); }
static void spaceship(Craft *b, uint64_t seed) {
    hit(b, seed, THE(Blows, {{{-0.3, -5.6, 1.7}}, 0.95, {{0.16, 0.20, 0.08}}}, {{{1.7, 4.4, 3.6}}, 0.8, {{-0.26, 0.05, -0.12}}}, {{{4.4, 3.0, 1.65}}, 1.1, {{-0.06, 0.05, 0.34}}},
        {{{1.9, 1.0, 2.2}}, 0.55, {{-0.10, 0., -0.12}}}));
    FOR(D4, q, {{0.75, -3.2, 2.0, 0.26}}, {{-0.8, 0.4, 2.3, 0.34}}, {{2.0, 1.6, 2.25, 0.30}}, {{3.1, 1.9, 1.85, 0.36}}, {{-3.4, 2.4, 1.8, 0.42}}, {{-1.1, 3.6, 2.9, 0.22}})
        hole(b, seed, ON_PAINT | ON_SECOND, d3(q.c[0], q.c[1], q.c[2]), q.c[3]);
    // One wing is off short of its tip.
    EACH(PartAt, p, b->parts) if (craft_is(p->bone, "hull") || craft_is(p->bone, "flap_r")) { finer(&p->s, 0.16, (Which){at_the_break, NULL}); keep(&p->s, (Which){inside_break, &seed}); }
    swing(b, "canopy", -34.);
    glass(b, seed, -0.05);
    swing(b, "flap_l", 24.);
    swing(b, "nozzle_l", -9.);
    gone(b, "gear_l", NO_STUFF);
    swing(b, "gear_door_l", -30.);
    lay(b, 12.5, 0.);
}

// ---- backs
/// What is seen of it from one place, as a picture: how near the nearest thing is at each of its pixels, which triangle that is.
typedef struct { size_t w, h; double lo[2], pixel; Floats near; Ids of; } Picture;
static void drawn_in(Picture *to, const D3 *at, uint32_t which) {
    double x0 = DBL_MAX, x1 = -DBL_MAX, y0 = DBL_MAX, y1 = -DBL_MAX, x[3], y[3];
    for (int k = 0; k < 3; k++) {
        SPOT(x, k) = (at[k].c[0] - to->lo[0]) / to->pixel; SPOT(y, k) = (at[k].c[1] - to->lo[1]) / to->pixel;
        x0 = least(x0, x[k]); x1 = most(x1, x[k]); y0 = least(y0, y[k]); y1 = most(y1, y[k]);
    }
    double all = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
    if (fabs(all) < 1e-9) return;
    // How fast each of its three shares changes along a row: what of a row is in it is found, not looked for.
    const double grow[3] = {(y[2] - y[0]) / all, (y[0] - y[1]) / all, (y[1] - y[2]) / all};
    for (size_t j = place(most(ceil(y0 - 0.5), 0.)); (double)j + 0.5 <= y1 && j < to->h; j++) {
        double py = (double)j + 0.5, from = x0, last = x1;
        const double rest[3] = {(-x[0] * (y[2] - y[0]) - (py - y[0]) * (x[2] - x[0])) / all, ((x[1] - x[0]) * (py - y[0]) + (y[1] - y[0]) * x[0]) / all, 0.};
        for (int k = 0; k < 3; k++) {
            double at0 = k < 2 ? rest[k] : 1. - rest[0] - rest[1], g = grow[k];
            if (g > 0.) from = most(from, -at0 / g - 1.); else if (g < 0.) last = least(last, -at0 / g + 1.);
        }
        for (size_t i = place(most(ceil(from - 0.5), 0.)); (double)i + 0.5 <= last && i < to->w; i++) {
            double px = (double)i + 0.5;
            double b = ((px - x[0]) * (y[2] - y[0]) - (py - y[0]) * (x[2] - x[0])) / all, c = ((x[1] - x[0]) * (py - y[0]) - (y[1] - y[0]) * (px - x[0])) / all;
            if (b < -1e-9 || c < -1e-9 || b + c > 1. + 1e-9) continue;
            float z = (float)(at[0].c[2] + b * (at[1].c[2] - at[0].c[2]) + c * (at[2].c[2] - at[0].c[2]));
            float *near = &AT(to->near, j * to->w + i);
            if (z > *near) { *near = z; AT(to->of, j * to->w + i) = which; }
        }
    }
}
Ids crash_foremost(Mem *mem, const D3s *at, double pixels, double finest) {
    double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX};
    EACH(D3, q, *at) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], q.c[k]); hi[k] = most(hi[k], q.c[k]); }
    Picture pic = {.lo = {lo[0], lo[1]}, .pixel = most(most(hi[0] - lo[0], hi[1] - lo[1]) / pixels, finest)};
    pic.w = place((hi[0] - lo[0]) / pic.pixel) + 1; pic.h = place((hi[1] - lo[1]) / pic.pixel) + 1;
    SIZED(mem, pic.near, pic.w * pic.h);
    SIZED(mem, pic.of, pic.w * pic.h);
    FILL(pic.near, -FLT_MAX);
    FILL(pic.of, UINT32_MAX);
    for (size_t i = 0; i < at->n / 3; i++) drawn_in(&pic, &AT(*at, i * 3), (uint32_t)i);
    return pic.of;
}
/// Which corners of triangles lie at one place: a number for each corner, the same for those in one cell, `fine` of them to a metre.
typedef struct { int64_t at[3]; size_t of; } Corner;
LIST(Corner, Corners);
static int by_place(const void *a, const void *b) {
    const Corner *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->at[k] != y->at[k]) return x->at[k] < y->at[k] ? -1 : 1;
    return (x->of > y->of) - (x->of < y->of);
}
static Ids places(Mem *mem, const D3s *all, double fine) {
    Corners c = {0};
    for (size_t i = 0; i < all->n; i++) PUSH(mem, c, ((Corner){{(int64_t)round(AT(*all, i).c[0] * fine), (int64_t)round(AT(*all, i).c[1] * fine), (int64_t)round(AT(*all, i).c[2] * fine)}, i}));
    if (c.n) qsort(c.p, c.n, sizeof *c.p, by_place);
    Ids to = {0};
    SIZED(mem, to, all->n);
    uint32_t n = 0;
    for (size_t i = 0; i < c.n; i++) { if (i && memcmp(AT(c, i).at, AT(c, i - 1).at, sizeof c.p->at)) n++; AT(to, AT(c, i).of) = n; }
    return to;
}
/// Sheet that is bent over, holed or gone shows its other side. Every triangle whose back is seen from one of `views` places round the thing
/// gets one, a little behind it; no other does, for each costs triangles and room in the picture. `wide`: and those beside one that lie the same
/// way, for in what is torn small many a one is thinner than a pixel; and closer behind it, for past the
/// edge of a long roof seen flat a centimetre of the other's back would show.
static void backs(Craft *b, size_t views, bool wide) {
    static const double FROM[16][2] = {{0., 8.}, {45., 25.}, {90., 8.}, {135., 25.}, {180., 8.}, {225., 25.}, {270., 8.}, {315., 25.}, {20., 62.}, {200., -20.}, {75., 45.}, {165., 50.}, {255., 45.}, {345., 50.}, {110., 75.}, {290., 75.}};
    Mem own;
    mem_open(&own);
    D3s all = {0};
    EACH(PartAt, p, b->parts) EACH(Tri, t, p->s.t) for (int k = 0; k < 3; k++) PUSH(&own, all, AT(p->s.p, t.v[k]));
    Flags seen = {0};
    SIZED(&own, seen, all.n / 3);
    FILL(seen, false);
    Ids corner = {0};
    Flags near = {0};
    if (wide) { corner = places(&own, &all, 2e4); SIZED(&own, near, all.n); }
    for (size_t v = 0; v < views && all.n; v++) {
        Mem one;
        mem_open(&one);
        // Roofs and floors seen flat show their other side in slits a millimetre high and metres long: from there the picture is finer upward.
        const double t = radians(FROM[v][0]), up = radians(FROM[v][1]), tall = wide && FROM[v][1] == 8. ? 6. : 1.;
        D3 to = d3(sin(t) * cos(up), -cos(t) * cos(up), sin(up)), x = dunit(dcross(d3(0., 0., 1.), to)), y = dcross(to, x);
        D3s at = {0};
        double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX};
        EACH(D3, p, all) {
            D3 q = d3(ddot(p, x), ddot(p, y) * tall, ddot(p, to));
            PUSH(&one, at, q);
            for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], q.c[k]); hi[k] = most(hi[k], q.c[k]); }
        }
        Picture pic = {.lo = {lo[0], lo[1]}, .pixel = most(most(hi[0] - lo[0], (hi[1] - lo[1]) / tall) / 2400., 0.002)};
        pic.w = place((hi[0] - lo[0]) / pic.pixel) + 1; pic.h = place((hi[1] - lo[1]) / pic.pixel) + 1;
        SIZED(&one, pic.near, pic.w * pic.h);
        SIZED(&one, pic.of, pic.w * pic.h);
        FILL(pic.near, -FLT_MAX);
        FILL(pic.of, UINT32_MAX);
        for (size_t i = 0; i < seen.n; i++) drawn_in(&pic, &AT(at, i * 3), (uint32_t)i);
        if (wide) FILL(near, false);
        EACH(uint32_t, i, pic.of) {
            if (i == UINT32_MAX || (AT(seen, i) && !wide)) continue;
            D3 a = AT(at, i * 3), n = dcross(dsub(AT(at, i * 3 + 1), a), dsub(AT(at, i * 3 + 2), a));
            if (n.c[2] >= 0.) continue;
            AT(seen, i) = true;
            if (wide) for (size_t k = 0; k < 3; k++) AT(near, AT(corner, i * 3 + k)) = true;
        }
        if (wide) for (size_t i = 0; i < seen.n; i++) {
            int touch = 0;
            for (size_t k = 0; k < 3; k++) touch += AT(near, AT(corner, i * 3 + k));
            D3 a = AT(at, i * 3), n = dcross(dsub(AT(at, i * 3 + 1), a), dsub(AT(at, i * 3 + 2), a));
            if (touch > 1 && n.c[2] < 0.) AT(seen, i) = true;
        }
        mem_close(&one);
    }
    size_t which = 0;
    EACH(PartAt, part, b->parts) {
        Shell *s = &part->s;
        size_t n = s->t.n, first = which;
        which += n;
        for (size_t i = 0; i < n; i++) {
            if (!AT(seen, first + i)) continue;
            Tri t = AT(s->t, i);
            D3 a = AT(s->p, t.v[0]), w = dunit(dcross(dsub(AT(s->p, t.v[1]), a), dsub(AT(s->p, t.v[2]), a)));
            uint32_t to[3];
            for (int k = 0; k < 3; k++) {
                D3 way = AT(s->n, t.v[k]);
                to[k] = shell_own(s, dmad(AT(s->p, t.v[k]), w, wide ? -0.0004 : -0.0015), dmul(dlen(way) < 1e-9 ? w : way, -1.));
            }
            PUSH(s->mem, s->t, ((Tri){{to[0], to[2], to[1]}}));
            PUSH(s->mem, s->soft, AT(s->soft, i));
        }
    }
    mem_close(&own);
}

bool wreck_of(Craft *b, const char *kind, uint64_t seed) {
    static const struct { const char *kind; void (*to)(Craft *, uint64_t); } HOW[] = {{"car", car}, {"pickup", pickup}, {"truck", truck}, {"armoured", carrier}, {"motorbike", motorbike},
        {"rowboat", rowboat}, {"ship", ship}, {"hovercraft", hovercraft}, {"spaceship", spaceship}};
    for (size_t i = 0; i < sizeof HOW / sizeof *HOW; i++) if (craft_is(HOW[i].kind, kind)) HOW[i].to(b, seed);
    if (fly_wreck(b, kind, seed)) { fly_backs(b); b->fallen = true; return true; }
    bool rolls = wreck_rolling(b, kind, seed);
    b->torn = rolls;
    backs(b, rolls ? 16 : 10, rolls);
    return false;
}

static uint32_t root(Ids of, uint32_t i) { while (AT(of, i) != i) i = AT(of, i) = AT(of, AT(of, i)); return i; }
Flags wreck_boxes(Mem *mem, const Mesh *m) {
    Mem own;
    mem_open(&own);
    D3s at = {0};
    EACH(V3, p, m->at) PUSH(&own, at, d3((double)p.c[0], (double)p.c[1], (double)p.c[2]));
    Ids corner = places(&own, &at, 2e5), of = {0}, many = {0};
    for (size_t i = 0; i < at.n; i++) { PUSH(&own, of, (uint32_t)i); PUSH(&own, many, 0); }
    const size_t n = faces_of(m);
    #define PIECE(f, k) AT(corner, AT(m->corners, AT(m->from, f) + (k)))
    for (size_t f = 0; f < n; f++) for (uint32_t k = 1; k < 3; k++) { uint32_t a = root(of, PIECE(f, 0)), b = root(of, PIECE(f, k)); AT(of, a) = b; }
    for (size_t f = 0; f < n; f++) AT(many, root(of, PIECE(f, 0)))++;
    Flags is = {0};
    for (size_t f = 0; f < n; f++) PUSH(mem, is, AT(many, root(of, PIECE(f, 0))) <= 12);
    #undef PIECE
    mem_close(&own);
    return is;
}
/// Torn sheet that is thinned lies turned over on itself here and there: of two faces that go along their edge the same way, the later is left out, or the smaller.
Mesh wreck_sound(Mem *mem, const Mesh *m, bool smaller) {
    Mem own;
    mem_open(&own);
    D3s at = {0};
    const size_t n = faces_of(m);
    for (size_t f = 0; f < n; f++) for (uint32_t k = 0; k < 3; k++) { V3 p = AT(m->at, AT(m->corners, AT(m->from, f) + k)); PUSH(&own, at, d3((double)p.c[0], (double)p.c[1], (double)p.c[2])); }
    Ids corner = places(&own, &at, 2e5);
    // Each edge from its lower place to its higher, which way the face goes along it, and the face.
    Corners edges = {0};
    for (size_t f = 0; f < n; f++) for (size_t k = 0; k < 3; k++) {
        int64_t a = AT(corner, f * 3 + k), c = AT(corner, f * 3 + (k + 1) % 3);
        if (a != c) PUSH(&own, edges, ((Corner){{a < c ? a : c, a < c ? c : a, a < c}, f}));
    }
    if (edges.n) qsort(edges.p, edges.n, sizeof *edges.p, by_place);
    Flags keep = {0};
    SIZED(mem, keep, n);
    FILL(keep, true);
    // Of three at an edge one left out leaves two, so again until none is.
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < edges.n;) {
            size_t end = i, left = 0, last = 0, first = 0;
            int64_t same = 0;
            for (; end < edges.n && AT(edges, end).at[0] == AT(edges, i).at[0] && AT(edges, end).at[1] == AT(edges, i).at[1]; end++) {
                if (!AT(keep, AT(edges, end).of)) continue;
                if (!left++) first = AT(edges, end).of;
                same += AT(edges, end).at[2]; last = AT(edges, end).of;
            }
            if (left == 2 && same != 1) { AT(keep, smaller && len(face_way(m, first)) < len(face_way(m, last)) ? first : last) = false; more = true; }
            i = end;
        }
    }
    mem_close(&own);
    // With nothing to leave out it is the same to the byte.
    bool all = smaller;
    EACH(bool, k, keep) all &= k;
    return all ? *m : mesh_keep(mem, m, keep);
}

// ---- for the vehicles of other files (clips.h)
/// Long triangles that only pass by a place are cut there too, though the middle of no edge of theirs is near it.
static void cut_near(Craft *b, D3 at, double r) {
    EACH(PartAt, p, b->parts) for (double l = 8.; l > r * 0.45; l /= 2.) { Ball near = {at, r + l}; finer(&p->s, l, (Which){in_ball, &near}); }
}
void wreck_hit(Craft *b, uint64_t seed, Blows blows) { EACH(Blow, w, blows) cut_near(b, w.at, w.r); hit_by(b, seed, blows, 0.18); }
void wreck_turn(Craft *b, const char *bone, const D3 *about, double deg) { turn(b, bone, about, deg); }
void wreck_put(Craft *b, const char *bone, Stand from, Stand to) {
    Names all = {0};
    PUSH(b->mem, all, bone);
    Swung of = {from, to};
    moved(b, &all, (Bend3){swung, &of});
}
void wreck_gone(Craft *b, const char *bone, Stuff of) { gone(b, bone, of); }
void wreck_hole(Craft *b, uint64_t seed, unsigned stuffs, D3 at, double r) { cut_near(b, at, r); hole(b, seed, stuffs, at, r); }
void wreck_glass(Craft *b, uint64_t seed, double share) { glass(b, seed, share); }
void wreck_sink(Craft *b, Lower f) { sink(b, f); }
void wreck_lay(Craft *b, double over, double fore) { lay(b, over, fore); }
