// Things with weight by themselves, with no Rust round them, for the checkers:
//   test worlds <threads>   heaps, chains, joints of each kind, wind and water, stepped: every place at every step, in one number
//   test asked <threads>    what a recipe asks: levels let go of, clips of what falls and breaks, what hangs on a body, a body let go
//   test bad <n>            n of all that spoilt: numbers that are none, sizes of nothing, names nobody has, meshes of one point
//   test piles <threads>    coins, rings and bowls let fall into a chest, a pot that breaks where it lands: nothing lies in another or hangs in the
//                           air, measured here from the triangles themselves
//   test rolls 1          a ball rolls on as a ball does, with a seam on it too; a cube and a pebble with a knob are none
//   test motors 1           a motor lifts what it has the strength for, as fast as it is told, along a slide and about a hinge; too weak a one does not
//   test heap <threads> <n> n bricks, stones and corners of wall poured before a wall (heap.h): none in the ground or in the wall, few in each other, as steep as told
// run: worlds 1
// run: motors 1
// run: rolls 1
// run: asked 1
// run: bad 48
// run: piles 1
// run: heap 1 300
// run: heap 4 1500
// threads: worlds 8
// threads: asked 8
// threads: piles 8
// threads: heap 8 400
#include <stdio.h>
#include <stdlib.h>
#include "solid/layers.h"
#include "physics/work.h"
#include "rig/motion.h"
#include "physics/heap.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static double from(uint32_t *s, double a, double b) { return a + real(s) * (b - a); }
static uint64_t sum = 14695981039346656037u;
static size_t good, refused, steps;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(double x) { uint64_t b; if (x != x) x = 0.; memcpy(&b, &x, 8); put(&b, 8); }          // a NaN has a sign that two compilers may not agree on
static void nums(const double *x, size_t n) { for (size_t i = 0; i < n; i++) num(x[i]); }
static void hear(const char *w) { put(w, strlen(w)); }
/// Now and then no number at all, or none that anything can be.
static bool spoil;
static double sp(uint32_t *s, double x) { static const double BAD[8] = {0., -1., 1e30, -1e30, NAN, INFINITY, -INFINITY, 1e-30}; return spoil && next(s) % 40 == 0 ? BAD[next(s) % 8] : x; }
static D3 sp3(uint32_t *s, double x, double y, double z) { x = sp(s, x); y = sp(s, y); z = sp(s, z); return d3(x, y, z); }
static D3 some(uint32_t *s, double r) { double x = from(s, -r, r), y = from(s, -r, r), z = from(s, -r, r); return sp3(s, x, y, z); }
static DPose posed(uint32_t *s, D3 at) { D3 a = some(s, 1.); double t = from(s, 0., 3.); return (DPose){at, dq_exp(dmul(a, t))}; }

// ---- worlds
static Heft weighed(Convexes c, double density) {
    Heft h = {0};
    for (size_t i = 0; i < c.n; i++) {
        double v = most(convex_volume(&c.p[i]), 1e-6) * density, r = most(c.p[i].reach, 1e-3); Heft o = {v, c.p[i].middle, {{{{0}}}}};
        for (int k = 0; k < 3; k++) o.inertia.r[k].c[k] = v * r * r * .2;
        h = i ? heft_with(&h, &o) : o;
    }
    return h;
}
static size_t thrown(World *w, uint32_t *s, D3 at, uint32_t kind) {
    Mem *m = w->mem; Convexes *c = FRESH(m, Convexes); *c = (Convexes){0};
    double r = sp(s, from(s, .05, .25)); Convex k;
    switch (kind % 6) {
        case 0: PUSH(m, *c, convex_ball(m, D0, r)); break;
        case 1: PUSH(m, *c, convex_capsule(m, d3(0., 0., -r), d3(0., 0., r), r * .4)); break;
        case 2: PUSH(m, *c, convex_block(m, d3(-r, -r * .7, -r * .5), d3(r, r * .7, r * .5))); break;
        case 3: { D3s p = {0}; for (int i = 0; i < 24; i++) PUSH(m, p, dmul(some(s, 1.), r)); if (convex_hull(m, p, &k)) PUSH(m, *c, k); break; }
        case 4: { D3s p = {0}; for (int i = 0; i < 6; i++) { double x = from(s, -r, r), y = from(s, -r, r); PUSH(m, p, d3(x, y, 0.)); } if (convex_hull(m, p, &k)) PUSH(m, *c, k); break; }
        default: for (int i = 0; i < 3; i++) PUSH(m, *c, convex_block(m, d3((double)i * r, -r, -r), d3((double)(i + 1) * r, r, r)));
    }
    Heft h = weighed(*c, sp(s, 600.));
    PhBody b = phbody_new(m, "thing", c, &h, posed(s, at));
    b.bounce = .2; b.roll = kind % 6 < 2 ? .01 : 0.; b.wide = r * r; b.v = some(s, 2.); b.w = some(s, 20.);
    if (kind % 6 == 5) {
        Bonds *o = FRESH(m, Bonds); *o = (Bonds){.breaks = 3.};
        for (uint32_t i = 0; i < 3; i++) { Convexes one = {&c->p[i], 1, 1}; PUSH(m, o->piece, i); PUSH(m, o->own, weighed(one, 600.)); if (i) PUSH(m, o->held, (PhBond){i - 1, i, 4. * r * r, d3((double)i * r, 0., 0.)}); }
        b.bonds = o;
    }
    return phworld_add(w, b);
}
static void told(const World *w) {
    for (size_t i = 0; i < w->bodies.n; i++) { const PhBody *b = &w->bodies.p[i]; nums(b->at.x.c, 3); nums(b->at.q.c, 4); nums(b->v.c, 3); nums(b->w.c, 3); }
    for (size_t i = 0; i < w->hits.n; i++) { num(w->hits.p[i].t); num(w->hits.p[i].push); }
    put(&w->touches.n, sizeof w->touches.n);
}
static PhGround hills(Mem *m, uint32_t *s) {
    PhTris t = {0}; double z[7][7];
    for (int i = 0; i < 7; i++) for (int k = 0; k < 7; k++) z[i][k] = sp(s, from(s, -.15, .15));
#define AT_(i, k) d3((double)(i) - 3., (double)(k) - 3., z[i][k])
    for (int i = 0; i < 6; i++) for (int k = 0; k < 6; k++) { PUSH(m, t, ((PhTri){{AT_(i, k), AT_(i + 1, k), AT_(i + 1, k + 1)}})); PUSH(m, t, ((PhTri){{AT_(i, k), AT_(i + 1, k + 1), AT_(i, k + 1)}})); }
#undef AT_
    return terrain_new(m, t);
}
static void world(uint32_t *s, size_t n, int many, unsigned threads) {
    Mem own, *m = &own; mem_open(m);
    World w = phworld_new(m, threads);
    if (next(s) % 2) { PhGround *g = FRESH(m, PhGround); *g = hills(m, s); PUSH(m, w.ground, ((PhLand){g, .6, .1})); w.has_floor = next(s) % 2; }
    if (next(s) % 3 == 0) { w.has_water = true; w.water = sp(s, .4); }
    w.wind = some(s, next(s) % 2 ? 6. : 0.);
    for (size_t i = 0; i < n; i++) { double x = from(s, -.8, .8), y = from(s, -.8, .8), z = from(s, .3, 1.) + (double)i * .12; D3 at = sp3(s, x, y, z); uint32_t kind = next(s); thrown(&w, s, at, kind); }
    // A chain from a hook, and pairs held in each way.
    size_t up = phworld_add(&w, phbody_fixed(m, "hook", FRESH(m, Convexes), (DPose){d3(2., 0., 2.), DQ_STILL}));
    for (size_t i = 0; i < 6; i++) {
        D3 at = d3(2. + (double)i * .1, 0., 2.); size_t b = thrown(&w, s, at, 1);
        PhJoint j = phworld_joint(&w, up, b, (DPose){at, DQ_STILL});
        if (i % 2) for (int k = 0; k < 3; k++) j.ang[k] = (D2){{-.5, .5}};
        j.snaps = i == 4 ? sp(s, 400.) : INFINITY;
        PUSH(m, w.joints, j); phworld_pass(&w, up, b); up = b;
    }
    if (n > 5) {
        PhJoint j = phworld_joint(&w, 0, 1, posed(s, d3(0., 0., 1.))); j.is_rope = true; j.rope = (D2){{0., sp(s, .5)}}; PUSH(m, w.joints, j);
        j = phworld_joint(&w, 2, 3, posed(s, AT(w.bodies, 2).at.x)); for (int k = 0; k < 3; k++) j.ang[k] = k ? PH_LOCK : PH_FREE;
        j.motor = (PhMotor){.is = true, .speed = sp(s, 3.), .most = 20.}; PUSH(m, w.joints, j);
        j = phworld_joint(&w, 4, 5, posed(s, AT(w.bodies, 4).at.x)); for (int k = 0; k < 3; k++) j.ang[k] = PH_FREE;
        j.drive = (PhDrive){true, dq_exp(d3(sp(s, .4), 0., 0.)), 3., 1., 50.}; PUSH(m, w.joints, j);
    }
    for (int i = 0; i < many; i++) {
        if (i == many / 3) { D3 at = some(s, 1.); double speed = sp(s, 5.), r = sp(s, 2.); phworld_blast(&w, at, speed, r); }
        if (i == many / 2) { size_t who = next(s) % w.bodies.n; D3 v = some(s, 3.), turn = some(s, 1.); phworld_kick(&w, who, v, turn); }
        if (i % 7 == 0) PUSH(m, w.force, ((PhForce){next(s) % w.bodies.n, some(s, 40.), some(s, 2.)}));
        phworld_step(&w); told(&w); steps++;
    }
    World o = phworld_copy(m, &w);
    num(phworld_settle(&o, .5) ? 1. : 0.); told(&o); num(phworld_deepest(&w));
    PhLeans l = phworld_leaning(m, &w); put(&l.n, sizeof l.n);
    mem_close(m);
}

// ---- what a recipe asks
static Mesh box(Mem *m, uint32_t *s, D3 lo, D3 hi, uint32_t part) {
    V3s at = {0}; Tris t = {0}; static const uint32_t SIDE[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    for (int i = 0; i < 8; i++) { D3 q = sp3(s, i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]); PUSH(m, at, thin(q)); }
    for (int i = 0; i < 6; i++) for (int k = 1; k < 3; k++) PUSH(m, t, ((Tri){{SIDE[i][0], SIDE[i][k], SIDE[i][k + 1]}}));
    Mesh o = mesh_of_tris(m, at, t); Data mat = {.kind = OF_U32}, of = {.kind = OF_U32}, n = {.kind = OF_V3};
    for (size_t i = 0; i < t.n; i++) { PUSH(m, mat.u32, part % 2); PUSH(m, of.u32, part); }
    for (size_t i = 0; i < o.corners.n; i++) PUSH(m, n.v3, v3(0.f, 0.f, 1.f));
    mesh_set(m, &o, "mat", BY_FACE, &mat); mesh_set(m, &o, "part", BY_FACE, &of); mesh_set(m, &o, "normal", BY_CORNER, &n);
    return o;
}
enum { KINDS = 6 };
static const char *const NAMES[KINDS] = {"SM_Crate", "SM_Table", "SM_Book", "SM_Lamp", "SM_Floor", "SM_Dot"};
typedef struct { PhAsset all[KINDS]; Mem *m; uint32_t s; } Store;
static void stock(Mem *m, uint32_t *s, Store *o) {
    *o = (Store){.m = m, .s = *s};
    for (int k = 0; k < KINDS; k++) {
        Mesh *mesh = FRESH(m, Mesh); PhAsset *a = &o->all[k];
        switch (k) {
            case 0: *mesh = (Mesh){0}; for (uint32_t i = 0; i < 4; i++) { Mesh b = box(m, s, d3((double)i * .1 - .2, -.2, 0.), d3((double)i * .1 - .101, .2, .3), i); mesh_add(m, mesh, &b); } break;
            case 1: *mesh = box(m, s, d3(-.6, -.4, .6), d3(.6, .4, .7), 0); for (uint32_t i = 0; i < 4; i++) { double x = i & 1 ? .5 : -.5, y = i & 2 ? .3 : -.3; Mesh b = box(m, s, d3(x - .04, y - .04, 0.), d3(x + .04, y + .04, .6), i + 1); mesh_add(m, mesh, &b); } break;
            case 2: *mesh = box(m, s, d3(-.08, -.11, 0.), d3(.08, .11, .04), 0); break;
            case 3: *mesh = box(m, s, d3(-.05, -.05, 0.), d3(.05, .05, .16), 0); break;
            case 4: *mesh = box(m, s, d3(-3., -3., -.1), d3(3., 3., 0.), 0); break;
            default: *mesh = (Mesh){0}; PUSH(m, mesh->at, v3(0.f, 0.f, 0.f)); PUSH(m, mesh->from, 0);
        }
        *a = (PhAsset){.name = NAMES[k], .mesh = mesh, .level = k == 4, .of = a};
        PUSH(m, a->mats, k == 2 ? "Leather" : "PinePlanks"); PUSH(m, a->mats, "Zorp");
        Box3 b; if (mesh_box(mesh, &b)) { a->lo = b.lo; a->hi = b.hi; }
        if (k == 0) for (int i = 0; i < 4; i++) { Mesh *p = FRESH(m, Mesh); *p = box(m, s, d3(-.05, -.2, -.15), d3(.05, .2, .15), 0); PUSH(m, a->pieces, ((PhPiece){p, a->mats, v3((float)i * .1f - .15f, 0.f, .15f)})); }
    }
}
static const PhAsset *built(void *of, const char *name) { Store *o = of; for (int k = 0; k < KINDS; k++) if (!strcmp(NAMES[k], name)) return &o->all[k]; return NULL; }
static const PhAsset *linked(void *of, const RHung *h, const LinkTube *t, PhWrong *w) {
    Store *o = of; Mem *m = o->m;
    if (!t->pts.n) { *w = (PhWrong){h->span, "no link", NULL}; return NULL; }
    D3 lo, hi; convex_bounds(t->pts, &lo, &hi);
    for (int k = 0; k < 3; k++) { lo.c[k] -= t->r; hi.c[k] += t->r; }
    PhAsset *a = FRESH(m, PhAsset); Mesh *mesh = FRESH(m, Mesh); *mesh = box(m, &o->s, lo, hi, 0);
    *a = (PhAsset){.name = "link", .mesh = mesh}; PUSH(m, a->mats, "Iron"); Box3 b; if (mesh_box(mesh, &b)) { a->lo = b.lo; a->hi = b.hi; }
    return a;
}
static const char *nearest(void *of, const char *name, const char *const *names, size_t n) { (void)of; (void)name; return n ? names[0] : NULL; }
static PhShop shop_of(Store *o) { return (PhShop){.of = o, .built = built, .link = linked, .near = {NULL, nearest}}; }
static Text named(uint32_t *s, int k) { return recipe_words(spoil && next(s) % 12 == 0 ? "SM_Nobody" : NAMES[k]); }
static RRealOpt opt(double x) { return (RRealOpt){true, x}; }
static void hear_no(const PhWrong *w) { hear(w->why); if (w->fix) hear(w->fix); refused++; }
static void clips_told(const Figure *f) {
    for (size_t c = 0; c < f->clips.n; c++) { const Clip *k = &f->clips.p[c]; for (size_t i = 0; i < k->frames.n; i++) for (size_t j = 0; j < k->frames.p[i].n; j++) { const Trs *t = &k->frames.p[i].p[j]; for (int q = 0; q < 4; q++) num((double)t->r.c[q]); for (int q = 0; q < 3; q++) num((double)t->t.c[q]); }
        PhSaid said = phys_said(k); put(&said.hits.n, sizeof said.hits.n); for (size_t i = 0; i < said.notes.n; i++) hear(said.notes.p[i]); }
    for (size_t i = 0; i < f->mats.n; i++) hear(f->mats.p[i]);
}
static void level(uint32_t *s, unsigned threads) {
    Mem own, *m = &own; mem_open(m);
    Store o; stock(m, s, &o); PhShop shop = shop_of(&o);
    RPlaceds placed = {0}; RFalls falls = {0}; PhWrong w = {0}; PhLevel out;
    for (int k = 0; k < 4; k++) PUSH(m, placed, ((RPlaced){.mesh = named(s, k == 0 ? 4 : k), .at = sp3(s, (double)k * .9 - .9, 0., k ? .02 : 0.), .rot = sp3(s, 0., 0., (double)k * 20.), .kind = T("Static")}));
    for (int k = 0; k < 4; k++) {
        RFall f = {.how = (RFallHow)k, .n = k == 3 ? 0 : 3 + next(s) % 3, .at = sp3(s, 1.5, (double)k, 0.), .tumble = next(s) % 2, .floor = k % 2 ? opt(sp(s, 0.)) : (RRealOpt){0}, .seed = next(s), .kind = T("Static")};
        if (k < 3) { PUSH(m, f.things, named(s, k)); PUSH(m, f.things, named(s, 3)); }
        if (k == 2) { f.on = (RTextOpt){true, named(s, 1)}; f.wide = (RD2Opt){true, {{sp(s, .5), .3}}}; }
        if (k == 1) f.made.mass = opt(sp(s, 2.));
        if (k == 3) PUSH(m, f.push, ((RTextD3){named(s, 2), some(s, 2.)}));
        PUSH(m, falls, f);
    }
    if (phys_level(m, placed, falls, &shop, threads, &out, &w)) {
        good++;
        for (size_t i = 0; i < out.placed.n; i++) { nums(out.placed.p[i].at.c, 3); nums(out.placed.p[i].rot.c, 3); }
        Json h = phys_holds(m, out.placed, &shop, .4, threads); JsonOut j = json_out(m, false); json_put(&j, &h); put(j.to.p, j.to.n);
    } else hear_no(&w);
    for (int k = 0; k < KINDS; k++) { PhMade made = {.has_mass = k == 2, .mass = sp(s, 2.), .of = k == 3 ? "lead" : NULL}; Json h = phys_thing(m, &o.all[k], &made, threads); JsonOut j = json_out(m, false); json_put(&j, &h); put(j.to.p, j.to.n); }
    mem_close(m);
}
static void clip_of(uint32_t *s, unsigned threads) {
    static const char *const KIND[6] = {"hinge", "slide", "ball", "weld", "rope", "rope"};
    Mem own, *m = &own; mem_open(m);
    Store o; stock(m, s, &o); PhShop shop = shop_of(&o);
    RSim sim = {.seconds = opt(sp(s, .8)), .fps = 30., .floor = opt(0.), .wind = some(s, 2.)}; PhWrong w = {0}; Figure f;
    if (next(s) % 2) sim.water = opt(sp(s, .3));
    static const char *const BODY[5] = {"Crate", "Table", "Book", "Lamp", "Ground"};
    for (int k = 0; k < 5; k++) PUSH(m, sim.bodies, ((RSimBody){.name = recipe_words(BODY[k]), .asset = named(s, k), .at = sp3(s, (double)k * .9, 0., k == 4 ? 0. : 1.), .rot = some(s, 20.), .fixed = k == 4, .breaks = k == 0 ? opt(sp(s, 2.)) : (RRealOpt){0}, .start = k == 1 ? sp(s, .2) : 0.}));
    for (int k = 0; k < 6; k++) {
        RSimJoint j = {.kind = recipe_words(KIND[k]), .a = recipe_words(BODY[k % 4]), .at = sp3(s, (double)(k % 4) * .9, 0., 1.3), .axis = d3(0., 0., 1.), .snaps = k == 0 ? opt(sp(s, 300.)) : (RRealOpt){0}, .until = k > 3 ? opt(sp(s, .5)) : (RRealOpt){0}};
        if (k == 3) j.b = (RTextOpt){true, T("Book")};
        if (k == 0) { j.limits = (RD2Opt){true, {{-20., sp(s, 60.)}}}; j.motor = (RD2Opt){true, {{sp(s, 90.), 5.}}}; }
        if (k == 1) j.limits = (RD2Opt){true, {{-.1, .3}}};
        if (k > 3) j.to = (RD3Opt){true, sp3(s, (double)(k % 4) * .9, .1, 1.8)};
        if (k == 5) { RHung *h = FRESH(m, RHung); *h = (RHung){.name = T("rope"), .of = {.is = next(s) % 2 ? LINKS_RING : LINKS_ROPE, .ring = sp(s, .02)}, .mat = T("Iron"), .strands = 1, .swing = 1.}; j.seen = h; }
        PUSH(m, sim.joints, j);
    }
    PUSH(m, sim.forces, ((RForce){.is = FORCE_BLAST, .blast = {some(s, 1.), sp(s, 4.), sp(s, 2.), .3}}));
    PUSH(m, sim.forces, ((RForce){.is = FORCE_PUSH, .push = {.body = T("Lamp"), .by = some(s, 3.), .start = .1}}));
    PUSH(m, sim.forces, ((RForce){.is = FORCE_THRUST, .thrust = {.body = T("Book"), .force = some(s, 9.), .own = true}}));
    if (phys_figure(m, T("AN_S"), (RSpan){0}, &sim, &shop, threads, &f, &w)) { good++; clips_told(&f); } else hear_no(&w);
    mem_close(m);
}
static Figure body(Mem *m, uint32_t *s) {
    Build b = {1.75, 1., 1., 1., 1., 1., 1., false, 0}; SkelBones bones; Figure f = {.name = "SK_Man"}; const char *why; Tris t = {0}; V3s at = {0};
    if (!skel_template(m, "human", &b, (NearAsk){NULL, nearest}, &bones, &why) || !skel_hang(m, bones, (NearAsk){NULL, nearest}, &f.joints, &why)) give_up(why);
    Pose g = rig_stands(m, &f);
    for (size_t j = 1; j < f.joints.n; j++) {
        size_t up = f.joints.p[j].parent; uint32_t first = (uint32_t)at.n;
        for (uint32_t r = 0; r < 3; r++) for (uint32_t k = 0; k < 6; k++) {
            float a = (float)k * 1.0472f; V3 p = add(lerp(g.p[up].t, g.p[j].t, (float)r / 2.f), v3(cosf(a) * .05f, sinf(a) * .05f, 0.f));
            for (int q = 0; q < 3; q++) p.c[q] = (float)sp(s, (double)p.c[q]);
            PUSH(m, at, p); Share h[2] = {{(uint16_t)up, .8f}, {(uint16_t)j, .2f}}; PUSH(m, f.skin, rig_hang((Shares){h, 2, 2}));
            if (r) { uint32_t i = first + r * 6 + k, n = first + r * 6 + (k + 1) % 6; PUSH(m, t, ((Tri){{i - 6, n, i}})); PUSH(m, t, ((Tri){{i - 6, n - 6, n}})); }
        }
    }
    f.mesh = mesh_of_tris(m, at, t);
    Data mat = {.kind = OF_U32}, part = {.kind = OF_U32}; for (size_t i = 0; i < t.n; i++) { PUSH(m, mat.u32, 0); PUSH(m, part.u32, 0); }
    mesh_set(m, &f.mesh, "mat", BY_FACE, &mat); mesh_set(m, &f.mesh, "part", BY_FACE, &part);
    PUSH(m, f.mats, "Skin"); PUSH(m, f.parts, "");
    for (int c = 0; c < 2; c++) {
        Clip k = {.name = c ? "Walk" : "Stand", .fps = 30.f, .looped = c, .stage = &stage_NONE};
        for (size_t i = 0; i < 13; i++) { Pose p = rig_rest(m, &f); for (size_t j = 1; j < p.n; j++) p.p[j].r = quat_norm(quat_mul(quat_axis(v3(1.f, 0.f, 0.f), (float)sp(s, (double)(sinf((float)i * .5236f + (float)j) * .15f))), p.p[j].r)); PUSH(m, k.frames, p); }
        PUSH(m, f.clips, k);
    }
    return f;
}
/// A man with a tail falls with one that bends: each bone of it a body that weighs something, and his pelvis no longer than he is.
static bool tailed(void) {
    Mem own, *m = &own; mem_open(m); uint32_t s = 3; Figure f = body(m, &s); const size_t on = rig_joint(&f, "pelvis"); const V3 from_ = rig_stands(m, &f).p[on].t; size_t up = on; V3s at = f.mesh.at; Tris t = {0};
    for (size_t i = 0; i + 1 < f.mesh.from.n; i++) { const uint32_t *q = &f.mesh.corners.p[f.mesh.from.p[i]]; PUSH(m, t, ((Tri){{q[0], q[1], q[2]}})); }
    static const char *const TAIL[4] = {"tail_01", "tail_02", "tail_03", "tail_04"};
    for (int j = 0; j < 4; j++) {
        PUSH(m, f.joints, ((Joint){.name = TAIL[j], .parent = up, .rest = {v3(0.f, .2f, 0.f), STILL, {{1.f, 1.f, 1.f}}}})); up = f.joints.n - 1; const uint32_t first = (uint32_t)at.n;
        for (uint32_t r = 0; r < 3; r++) for (uint32_t k = 0; k < 6; k++) {
            const float a = (float)k * 1.0472f, thin = j == 3 ? .004f : .04f; PUSH(m, at, add(from_, v3(cosf(a) * thin, .2f * (float)(j + 1) + .09f * (float)r, sinf(a) * thin))); PUSH(m, f.skin, rig_whole(up));
            if (r) { const uint32_t i = first + r * 6 + k, n = first + r * 6 + (k + 1) % 6; PUSH(m, t, ((Tri){{i - 6, n, i}})); PUSH(m, t, ((Tri){{i - 6, n - 6, n}})); }
        }
    }
    f.mesh = mesh_of_tris(m, at, t); FleshSaid o; size_t tails = 0; double wide_ = 0., least_ = 1e9;
    if (!flop_said(m, &f, &o)) give_up("a man with a tail has no bodies");
    for (size_t i = 0; i < o.bodies.n; i++) { const FleshBody *b = &o.bodies.p[i]; if (!strncmp(b->bone, "tail_", 5)) { tails++; least_ = least(least_, b->mass_kg); } if (!strcmp(b->bone, "pelvis")) wide_ = b->b.c[1]; }
    const bool good_ = tails == 4 && least_ > 0. && wide_ < .25;
    printf("a man's tail: %zu bodies of 4, the least of %.5f kg, his pelvis %.2f m to either side%s\n", tails, least_, wide_, good_ ? "" : ", and that is wrong"); mem_close(m);
    return good_;
}
static void worn(uint32_t *s, unsigned threads) {
    Mem own, *m = &own; mem_open(m);
    Store o; stock(m, s, &o); PhShop shop = shop_of(&o); Figure f = body(m, s); const char *why = "";
    static const char *const AT_WHAT[4] = {"hand_l", "hand_r+0,0,-.03", "pelvis", "neck_01"};
    for (int k = 0; k < 5; k++) {
        RHungs all = {0}; PhHanged out; PhWrong w = {0}; Figure to = f; RSpot end = {.is = SPOT_ON, .on = T("thigh_l")};
        RHung h = {.name = T("Chain"), .at = {.is = SPOT_ON, .on = recipe_words(spoil && next(s) % 9 == 0 ? "hand_x" : AT_WHAT[k % 4])}, .mat = T("Iron"), .strands = k == 1 ? 3 : 1, .swing = sp(s, 1.), .long_ = opt(sp(s, k == 3 ? .7 : .4)), .worn = k == 3};
        h.of = k % 2 ? (RLinks){.is = LINKS_RING, .ring = sp(s, .02)} : (RLinks){.is = LINKS_ROPE, .rope = sp(s, .004)};
        if (k == 4) h.of = (RLinks){.is = LINKS_ASSET, .asset = named(s, 2)};
        if (k == 0 || k == 1) h.load = (RTextOpt){true, named(s, 3)};
        if (k == 2) { h.to = &end; h.long_ = opt(sp(s, .5)); }
        PUSH(m, all, h);
        if (phys_hanged(m, &f, &f, all, &shop, threads, &out, &w)) { good++; phys_onto(m, &out, &to, &shop); clips_told(&to); } else hear_no(&w);
    }
    for (int k = 0; k < 3; k++) {
        Clip c = f.clips.p[1]; Figure one = f; Clips own_ = {0};
        RRagdoll r = {.start = sp(s, .1), .push = some(s, 2.), .fade = sp(s, .3), .strong = sp(s, 1.), .seconds = opt(sp(s, .6))};
        if (k) { r.at = (RTextOpt){true, T("head")}; }
        if (k == 2) { r.only = (RTextOpt){true, T("spine_01")}; r.back = opt(sp(s, .2)); }
        if (phys_ragdoll(m, &f, &f, &c, &r, shop.near, NULL, threads, &why)) { good++; PUSH(m, own_, c); one.clips = own_; clips_told(&one); } else { hear(why); refused++; }
    }
    mem_close(m);
}

/// A box of 8 dm3 half a metre beside a post, held to it by a slide that goes up or by a hinge across; its motor has `much` times what holds the box.
static bool motor_is(bool hinge, double much, bool goes) {
    Mem own, *m = &own; mem_open(m);
    World w = phworld_new(m, 1);
    w.has_floor = false;
    Convexes *c = FRESH(m, Convexes); *c = (Convexes){0};
    PUSH(m, *c, convex_block(m, DUP(-.1), DUP(.1)));
    const Heft h = weighed(*c, 500.);
    const size_t post = phworld_add(&w, phbody_fixed(m, "post", FRESH(m, Convexes), (DPose){D0, DQ_STILL}));
    const size_t box = phworld_add(&w, phbody_new(m, "box", c, &h, (DPose){d3(.5, 0., 0.), DQ_STILL}));
    PhJoint j = phworld_joint(&w, post, box, (DPose){D0, hinge ? dq_between(DUP(1.), d3(0., -1., 0.)) : DQ_STILL});
    j.ang[0] = j.ang[1] = PH_LOCK;
    const double need = h.mass * 9.81;
    if (hinge) { j.ang[2] = PH_FREE; j.motor = (PhMotor){.is = true, .axis = 2, .speed = .5, .most = need * .5 * much}; }
    else { j.ang[2] = j.lin[0] = j.lin[1] = PH_LOCK; j.lin[2] = PH_FREE; j.motor = (PhMotor){.is = true, .along = true, .axis = 2, .speed = .5, .most = need * much}; }
    PUSH(m, w.joints, j);
    for (int i = 0; i < 120; i++) phworld_step(&w);
    const double high = AT(w.bodies, box).at.x.c[2], want = hinge ? sin(.5) * .5 : .5;
    const bool good_ = goes ? fabs(high - want) < .03 : high < -.2;
    printf("%s with %.1f of its load: %.3f m after a second%s\n", hinge ? "a hinge" : "a slide", much, high, good_ ? "" : goes ? ", and should be as far as its speed says" : ", and should sink");
    mem_close(m);
    return good_;
}
/// A ball of triangles, `knob` metres of one point drawn out; or a cube.
static Mesh lump(Mem *m, double r, double knob, bool cube) {
    enum { ROUND = 32, UP = 16 };
    V3s at = {0}; Tris t = {0};
    if (cube) {
        for (int i = 0; i < 8; i++) PUSH(m, at, v3((float)(i & 1 ? r : -r), (float)(i & 2 ? r : -r), (float)(i & 4 ? r : -r)));
        static const Tri OF[12] = {{{0, 2, 1}}, {{1, 2, 3}}, {{4, 5, 6}}, {{5, 7, 6}}, {{0, 1, 4}}, {{1, 5, 4}}, {{2, 6, 3}}, {{3, 6, 7}}, {{0, 4, 2}}, {{2, 4, 6}}, {{1, 3, 5}}, {{3, 7, 5}}};
        for (int i = 0; i < 12; i++) PUSH(m, t, OF[i]);
        return mesh_of_tris(m, at, t);
    }
    PUSH(m, at, v3(0.f, 0.f, (float)-r));
    for (int i = 1; i < UP; i++) for (int k = 0; k < ROUND; k++) { const double a = PI_ * i / (int)UP - PI_ / 2., b = 2. * PI_ * k / (int)ROUND; PUSH(m, at, v3((float)(r * cos(a) * cos(b)), (float)(r * cos(a) * sin(b)), (float)(r * sin(a)))); }
    PUSH(m, at, v3(0.f, 0.f, (float)(r + knob)));
    const uint32_t top = (uint32_t)at.n - 1;
    for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t e = (k + 1) % ROUND, last = 1 + (UP - 2) * ROUND;
        PUSH(m, t, ((Tri){{0, 1 + e, 1 + k}})); PUSH(m, t, ((Tri){{top, last + k, last + e}}));
        for (uint32_t i = 0; i + 2 < UP; i++) { const uint32_t a = 1 + i * ROUND; PUSH(m, t, ((Tri){{a + k, a + e, a + ROUND + e}})); PUSH(m, t, ((Tri){{a + k, a + ROUND + e, a + ROUND + k}})); }
    }
    return mesh_of_tris(m, at, t);
}
static bool rolls(void) {
    Mem own, *m = &own; mem_open(m);
    bool all = true; Words mats = {0}; PUSH(m, mats, "Glass");
    for (int i = 0; i < 4; i++) {
        const Mesh mesh = lump(m, .02, i == 1 ? .0005 : i == 2 ? .004 : 0., i == 3); const PhMade made = {.of = "glass"};
        PhThing *t = thing_new(m, "Ball", &mesh, mats, &made, 32, 1);
        const bool ball = t->shapes.n == 1 && t->shapes.p[0].p.n == 1, want = i < 2;
        World w = phworld_new(m, 1); w.has_floor = true;
        const size_t b = phworld_add(&w, thing_body(m, t, "Ball", (DPose){d3(0., 0., .02), DQ_STILL}));
        w.bodies.p[b].v = d3(1., 0., 0.);
        for (int k = 0; k < 360 && i < 2; k++) phworld_step(&w);
        const double far = AT(w.bodies, b).at.x.c[0]; const bool good_ = ball == want && (!want || far > 1.4);
        printf("%s: %s, %.2f m\n", (const char *[]){"a ball", "one with a seam", "one with a knob", "a cube"}[i], ball ? "a ball" : "no ball", far);
        all &= good_;
    }
    mem_close(m);
    return all;
}
// ---- what lies: measured from the triangles
static Mesh skinned(Mem *m, V3s at, Tris t) {
    Mesh o = mesh_of_tris(m, at, t); Ids mat = {0};
    for (size_t i = 0; i < t.n; i++) PUSH(m, mat, 0);
    set_u32(m, &o, "mat", BY_FACE, mat);
    return mesh_weld(m, &o, 1e-7f, 1);
}
/// Turned about z, round and round (`loop`) or from the axis to the axis.
static Mesh spun(Mem *m, const double (*rz)[2], uint32_t n, uint32_t sides, bool loop) {
    V3s at = {0}; Tris t = {0};
    for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < sides; k++) { const double a = (double)k / sides * 6.28318530717958648; PUSH(m, at, v3((float)(cos(a) * rz[i][0]), (float)(sin(a) * rz[i][0]), (float)rz[i][1])); }
    for (uint32_t i = 0; i < n - !loop; i++) for (uint32_t k = 0; k < sides; k++) {
        const uint32_t j = (k + 1) % sides, u = (i + 1) % n, p = i * sides + k, q = i * sides + j, r = u * sides + j, o = u * sides + k;
        if (rz[i][0] > 0.) PUSH(m, t, ((Tri){{p, q, r}}));
        if (rz[u][0] > 0.) PUSH(m, t, ((Tri){{p, r, o}}));
    }
    return skinned(m, at, t);
}
/// The `k`-th of `of` slices of what is turned round the axis, its points the one side up and the other side down.
static Mesh sliced(Mem *m, const double (*rz)[2], uint32_t n, uint32_t k, uint32_t of) {
    enum { STEPS = 3 };
    V3s at = {0}; Tris t = {0};
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j <= STEPS; j++) { const double a = (k + (double)j / (double)STEPS) / of * 6.28318530717958648; PUSH(m, at, v3((float)(cos(a) * rz[i][0]), (float)(sin(a) * rz[i][0]), (float)rz[i][1])); }
    for (uint32_t i = 0; i + 1 < n; i++) for (uint32_t j = 0; j < STEPS; j++) {
        const uint32_t p = i * (STEPS + 1) + j, o = p + STEPS + 1;
        if (rz[i][0] > 0.) PUSH(m, t, ((Tri){{p, p + 1, o + 1}}));
        if (rz[i + 1][0] > 0.) PUSH(m, t, ((Tri){{p, o + 1, o}}));
    }
    for (uint32_t i = 0; i + 1 < n / 2; i++) for (int end = 0; end < 2; end++) {
        const uint32_t by = end ? STEPS : 0, a = i * (STEPS + 1) + by, b = (i + 1) * (STEPS + 1) + by, c = (n - 2 - i) * (STEPS + 1) + by, d = (n - 1 - i) * (STEPS + 1) + by;
        PUSH(m, t, end ? ((Tri){{a, c, b}}) : ((Tri){{a, b, c}})); PUSH(m, t, end ? ((Tri){{a, d, c}}) : ((Tri){{a, c, d}}));
    }
    return skinned(m, at, t);
}
static Tri3 corners_of(const Mesh *m, size_t f) { const uint32_t *t = &AT(m->corners, f * 3 + 2) - 2; return (Tri3){{AT(m->at, t[0]), AT(m->at, t[1]), AT(m->at, t[2])}}; }
/// How far a place is from a mesh, and whether it is within, by how often a way out of it goes through.
static double off_from(const Mesh *of, D3 p, bool *in) {
    double least_ = INFINITY; int through = 0; const D3 way = d3(.5773, .1234, .8071);
    for (size_t f = 0; f < faces_of(of); f++) {
        const Tri3 t = corners_of(of, f); const D3 a = wide(t.p[0]), ab = dsub(wide(t.p[1]), a), ac = dsub(wide(t.p[2]), a), ap = dsub(p, a);
        const D3 h = dcross(way, ac); const double det = ddot(ab, h);
        if (fabs(det) > 1e-18) { const double u = ddot(ap, h) / det; const D3 q = dcross(ap, ab); const double v = ddot(way, q) / det, far = ddot(ac, q) / det; through += u >= 0. && v >= 0. && u + v <= 1. && far > 0.; }
        const D3 n = dcross(ab, ac); const double nn = ddot(n, n); double d2 = INFINITY;
        if (nn > 0.) { const double w = ddot(dcross(ab, ap), n) / nn, v = ddot(dcross(ap, ac), n) / nn; if (v >= 0. && w >= 0. && v + w <= 1.) d2 = ddot(ap, n) * ddot(ap, n) / nn; }
        if (!(d2 < INFINITY)) for (int k = 0; k < 3; k++) { const D3 e = wide(t.p[k]), g = dsub(wide(t.p[(k + 1) % 3]), e), x = dsub(p, e); const double gg = ddot(g, g), s = gg > 0. ? within(ddot(x, g) / gg, 0., 1.) : 0.; const D3 y = dsub(x, dmul(g, s)); d2 = least(d2, ddot(y, y)); }
        least_ = least(least_, d2);
    }
    *in = through % 2 == 1;
    return sqrt(least_);
}
typedef struct { Mesh mesh; Box3 box; double size; bool still; } AtRest;
LIST(AtRest, AtRests);
/// The deepest one is in another as a share of the smaller one's size, and the widest gap under one.
static void truth(const AtRests *all, double *deep, double *gap) {
    enum { FINE = 3 };
    *deep = *gap = 0.;
    for (size_t i = 0; i < all->n; i++) {
        const AtRest *a = &all->p[i]; double near = fabs((double)a->box.lo.c[2]);
if (getenv("SAY")) printf("%zu %g %g %g\n", i, (double)a->box.lo.c[0], (double)a->box.lo.c[1], (double)a->box.lo.c[2]);
        if (a->still) continue;
        *deep = most(*deep, -(double)a->box.lo.c[2] / a->size);
        for (size_t k = 0; k < all->n; k++) {
            const AtRest *b = &all->p[k]; bool far = k == i;
            for (int c = 0; c < 3; c++) far |= a->box.lo.c[c] > b->box.hi.c[c] + .01f || b->box.lo.c[c] > a->box.hi.c[c] + .01f;
            if (far) continue;
            // Each of the two is looked at from the other: a corner of the one and an edge of the other are seen from one side alone.
            for (int way = 0; way < 2; way++) {
                const Mesh *of = way ? &b->mesh : &a->mesh, *in_ = way ? &a->mesh : &b->mesh; const Box3 lie = way ? a->box : b->box;
                for (size_t f = 0; f < faces_of(of); f++) for (int u = 0; u <= FINE; u++) for (int v = 0; u + v <= FINE; v++) {
                    const Tri3 t = corners_of(of, f); const D3 p = dadd(dadd(dmul(wide(t.p[0]), (double)(FINE - u - v) / (double)FINE), dmul(wide(t.p[1]), (double)u / (double)FINE)), dmul(wide(t.p[2]), (double)v / (double)FINE)); bool in, out = false;
                    for (int c = 0; c < 3; c++) out |= p.c[c] < (double)lie.lo.c[c] - .01 || p.c[c] > (double)lie.hi.c[c] + .01;
                    if (out) continue;
                    const double d = off_from(in_, p, &in);
                    near = least(near, d);
                    if (in) *deep = most(*deep, d / least(a->size, b->size));
                }
            }
        }
        *gap = most(*gap, near / a->size);
    }
}
enum { PILED = 5 };
static const char *const PILE[PILED] = {"SM_Coin", "SM_Ring", "SM_Bowl", "SM_Chest", "SM_Pot"};
static const PhAsset *piled(void *of, const char *name) { PhAsset *o = of; for (int k = 0; k < PILED; k++) if (!strcmp(PILE[k], name)) return &o[k]; return NULL; }
static bool piles(unsigned threads) {
    static const double COIN[][2] = {{0., 0.}, {.012, 0.}, {.012, .002}, {0., .002}}, BOWL[][2] = {{0., 0.}, {.03, 0.}, {.06, .03}, {.07, .06}, {.066, .061}, {.056, .033}, {.028, .004}, {0., .004}},
        POT[][2] = {{0., 0.}, {.05, 0.}, {.09, .1}, {.085, .23}, {.045, .28}, {.06, .33}, {.055, .332}, {.039, .28}, {.079, .228}, {.084, .102}, {.045, .012}, {0., .012}};
    Mem own, *m = &own; mem_open(m); uint32_t s = 7; bool well = true;
    PhAsset all[PILED]; Mesh mesh[PILED]; double RING[8][2];
    for (int i = 0; i < 8; i++) { RING[i][0] = .02 + cos(i * .785398163397448) * .004; RING[i][1] = sin(i * .785398163397448) * .004; }
    mesh[0] = spun(m, COIN, 4, 24, false); mesh[1] = spun(m, (const double (*)[2])RING, 8, 24, true); mesh[2] = spun(m, BOWL, 8, 24, false); mesh[4] = spun(m, POT, 12, 24, false); mesh[3] = (Mesh){0};
    for (uint32_t i = 0; i < 5; i++) {
        static const double B[5][6] = {{-.2, -.14, 0., .2, .14, .015}, {-.2, -.14, .015, -.185, .14, .2}, {.185, -.14, .015, .2, .14, .2}, {-.185, -.14, .015, .185, -.125, .2}, {-.185, .125, .015, .185, .14, .2}};
        const Mesh b = box(m, &s, d3(B[i][0], B[i][1], B[i][2]), d3(B[i][3], B[i][4], B[i][5]), i); mesh_add(m, &mesh[3], &b);
    }
    for (int k = 0; k < PILED; k++) { all[k] = (PhAsset){.name = PILE[k], .mesh = &mesh[k], .of = &all[k]}; PUSH(m, all[k].mats, "Bronze"); PUSH(m, all[k].mats, "Bronze"); Box3 b; if (mesh_box(&mesh[k], &b)) { all[k].lo = b.lo; all[k].hi = b.hi; } }
    struct { Mesh *p; size_t n, cap; } bits = {0};
    for (uint32_t i = 0; i < 9; i++) {
        Mesh one = sliced(m, POT, 12, i, 9); Box3 b;
        if (!mesh_box(&one, &b)) return false;
        const V3 mid = lerp(b.lo, b.hi, .5f);
        for (size_t v = 0; v < one.at.n; v++) one.at.p[v] = sub(one.at.p[v], mid);
        PUSH(m, bits, one); PUSH(m, all[4].pieces, ((PhPiece){NULL, all[4].mats, mid}));
    }
    for (size_t i = 0; i < bits.n; i++) all[4].pieces.p[i].mesh = &bits.p[i];
    const PhShop shop = {.of = all, .built = piled, .near = {NULL, nearest}};
    for (int round = 0; round < 2; round++) {
        RPlaceds placed = {0}; RFalls falls = {0}; PhWrong w = {0}; PhLevel out;
        if (!round) {
            PUSH(m, placed, ((RPlaced){.mesh = recipe_words("SM_Chest"), .kind = T("Static")}));
            RFall f = {.how = FALL_HOW_PILE, .n = 24, .on = {true, recipe_words("SM_Chest")}, .tumble = true, .floor = opt(0.), .seed = 5, .kind = T("Static")};
            for (int k = 0; k < 3; k++) PUSH(m, f.things, recipe_words(PILE[k]));
            PUSH(m, falls, f);
        } else {
            RFall f = {.how = FALL_HOW_DROP, .n = 1, .at = d3(0., 0., 1.2), .rot = {true, d3(70., 10., 0.)}, .breaks = opt(2.), .floor = opt(0.), .seed = 4, .kind = T("Static")};
            PUSH(m, f.things, recipe_words("SM_Pot")); PUSH(m, falls, f);
        }
        if (!phys_level(m, placed, falls, &shop, threads, &out, &w)) { printf("%s\n", w.why); return false; }
        AtRests lie = {0};
        for (size_t i = 0; i < out.placed.n; i++) {
            const RPlaced *p = &out.placed.p[i]; const Mesh *of = NULL; const DPose at = {p->at, dq_euler(p->rot)}; Box3 b;
            for (int k = 0; k < PILED; k++) if (recipe_is(p->mesh, PILE[k])) of = &mesh[k];
            for (size_t k = 0; k < bits.n; k++) if (recipe_is(p->mesh, rig_words(m, "SM_Pot_S%02zu", k))) of = &bits.p[k];
            if (!of || (round && of == &mesh[4])) { printf("%.*s lies there\n", (int)p->mesh.n, p->mesh.p); return false; }
            AtRest one = {.mesh = mesh_copy(m, of), .still = !round && !i};
            for (size_t v = 0; v < one.mesh.at.n; v++) one.mesh.at.p[v] = thin(dpose_point(&at, wide(one.mesh.at.p[v])));
            if (mesh_box(of, &b)) one.size = (double)len(sub(b.hi, b.lo));
            if (mesh_box(&one.mesh, &one.box)) PUSH(m, lie, one);
            nums(p->at.c, 3); nums(p->rot.c, 3);
        }
        double deep, gap; truth(&lie, &deep, &gap);
        if (lie.n < (round ? 9u : 25u)) well = false;
        if (deep > .01 || gap > .02) { printf("%zu lie: %.2f %% in another, %.2f %% over what is under it\n", lie.n, deep * 100., gap * 100.); well = false; }
    }
    mem_close(m);
    return well;
}
// ---- a heap
static void block_on(Mem *m, V3s *at, Tris *tris, D3 lo, D3 hi) {
    static const uint32_t F[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    const uint32_t from_ = (uint32_t)at->n;
    for (int k = 0; k < 8; k++) PUSH(m, *at, thin(d3((k & 1 ? hi : lo).c[0], (k & 2 ? hi : lo).c[1], (k & 4 ? hi : lo).c[2])));
    for (int k = 0; k < 12; k++) PUSH(m, *tris, ((Tri){{from_ + F[k][0], from_ + F[k][1], from_ + F[k][2]}}));
}
/// A box in a closed box is not seen; of one on the ground every side but the lowest is, and of an open sheet both.
static bool shows(unsigned threads) {
    Mem own, *m = &own; mem_open(m);
    PhTris all = {0}, ground = {0}; Tri3s t = {0}; const D3 a = d3(-5., -5., 0.), b = d3(5., -5., 0.), c = d3(0., 9., 0.);
    PUSH(m, ground, ((PhTri){{a, b, c}}));
    for (int k = 0; k < 3; k++) {
        const D3 lo = k == 0 ? d3(-1., -1., 0.) : k == 1 ? d3(-.5, -.5, .3) : d3(2., 0., .5), hi = k == 0 ? d3(1., 1., 2.) : k == 1 ? d3(.5, .5, 1.) : d3(3., 1., .5);
        for (int f = 0; f < (k == 2 ? 1 : 6); f++) {
            const int x = k == 2 ? 2 : f / 2, y = (x + 1) % 3, z = (x + 2) % 3; const bool up = f & 1; D3 p[4];
            for (int i = 0; i < 4; i++) { p[i].c[x] = up ? hi.c[x] : lo.c[x]; const bool u = i == 1 || i == 2, v = i >= 2; p[i].c[y] = u ? hi.c[y] : lo.c[y]; p[i].c[z] = v ? hi.c[z] : lo.c[z]; }
            for (int i = 0; i < 2; i++) { const PhTri q = {{p[0], p[up ? 1 + i : 2 + i], p[up ? 2 + i : 1 + i]}}; PUSH(m, all, i && !up ? ((PhTri){{p[0], p[3], p[2]}}) : i ? q : up ? q : ((PhTri){{p[0], p[2], p[1]}})); }
        }
    }
    for (size_t i = 0; i < all.n; i++) PUSH(m, t, ((Tri3){{thin(all.p[i].p[0]), thin(all.p[i].p[1]), thin(all.p[i].p[2])}}));
    Ids open = {0}; for (size_t i = 0; i < t.n; i++) PUSH(m, open, i >= 24);
    const Flags is = heap_shown(m, t, threads & 1 ? NULL : &open, ground, threads); bool right = is.n == 26;
    for (size_t i = 0; i < is.n; i++) { const bool want = i >= 24 || (i < 12 && i / 2 != 4); if (is.p[i] != want) { printf("triangle %zu: seen %d\n", i, is.p[i]); right = false; } }
    mem_close(m);
    return right;
}
static bool heaped(unsigned threads, size_t n) {
    Mem own_, *m = &own_; mem_open(m); V3s at[4] = {{0}}; Tris tris[4] = {{0}}; Mesh of[4]; bool well = true;
    block_on(m, &at[0], &tris[0], d3(-.12, -.0575, -.0355), d3(.12, .0575, .0355));
    block_on(m, &at[1], &tris[1], d3(-.05, -.04, -.03), d3(.05, .04, .03));
    block_on(m, &at[2], &tris[2], d3(-.4, -.3, -.1), d3(.4, 0., .1)); block_on(m, &at[2], &tris[2], d3(-.4, 0., -.1), d3(-.1, .3, .1));
    block_on(m, &at[3], &tris[3], d3(-8., -8., -.5), d3(8., 8., 0.)); block_on(m, &at[3], &tris[3], d3(-3., 1., -.1), d3(3., 1.4, 2.5));
    for (int k = 0; k < 4; k++) of[k] = mesh_of_tris(m, at[k], tris[k]);
    HeapAsk ask = {.on = phys_soup(m, &of[3], NULL), .steep = 35., .core = true, .seed = 3, .threads = threads, .stuff = "brick"}; Heap h;
    PUSH(m, ask.of, ((HeapKind){&of[0], n / 2, .8, 1.1, false, 1.})); PUSH(m, ask.of, ((HeapKind){&of[1], n / 2, .6, 1.4, false, 1.})); PUSH(m, ask.of, ((HeapKind){&of[2], 1 + n / 100, .7, 1.2, false, 1.}));
    PUSH(m, ask.at, ((HeapSpot){.at = d3(0., 0., 1.8), .high = true, .wide = 1.5, .much = 1.}));
    const char *why = heap_pour(m, &ask, &h);
    if (why) { printf("%s\n", why); return false; }
    size_t low = 0, in = 0; double high = 0.;
    for (size_t i = 0; i < h.lie.n; i++) {
        const HeapPiece *p = &h.lie.p[i]; const DPose is = p->at; const V3s *v = &at[p->of]; double down = MOST_D; bool walled = false;
        for (size_t k = 0; k < v->n; k++) { const D3 q = dpose_point(&is, dmul(wide(v->p[k]), p->size)); down = least(down, q.c[2]); high = most(high, q.c[2]); walled = walled || (fabs(q.c[0]) < 2.98 && q.c[1] > 1.02 && q.c[1] < 1.38 && q.c[2] < 2.48); }
        low += down < -.012; in += walled;
        nums(p->at.x.c, 3); nums(p->at.q.c, 4); num((double)p->seen);
    }
    for (size_t i = 0; i < h.core.n; i++) { const D3 q = wide(h.core.p[i]); nums(q.c, 3); }
    printf("%zu lie, %zu in the core, %zu lost, %zu rock, as high as %.2f, %.0f s of falling\n", h.lie.n, h.under, h.lost, h.rock, high, h.seconds);
    if (h.lie.n + h.under + h.lost != n / 2 * 2 + 1 + n / 100 || low || in || h.lost || h.rock > n / 100 + 1 || !(high > .1)) { printf("%zu in the ground, %zu in the wall\n", low, in); well = false; }
    if (getenv("WHERE")) for (size_t i = 0; i < h.lie.n; i++) { const HeapPiece *p = &h.lie.p[i]; const DPose is = p->at; double far = -9., z = 0.; const V3s *v = &at[p->of]; for (size_t k = 0; k < v->n; k++) { const D3 q = dpose_point(&is, dmul(wide(v->p[k]), p->size)); if (q.c[1] < 1.2 && q.c[1] > far) { far = q.c[1]; z = q.c[2]; } } if (far > 1.02) printf("%zu of %u: y %.3f at z %.3f, size %.2f\n", i, p->of, far, z, p->size); }
    mem_close(m);
    return well;
}
int main(int n, char **a) {
    if (n < 3) return 1;
    unsigned threads = (unsigned)atoi(a[2]); uint32_t s = 7;
    if (!strcmp(a[1], "heap")) { if (!shows(threads) || !heaped(threads, n > 3 ? (size_t)atoi(a[3]) : 300)) return 1; printf("%016llx\n", (unsigned long long)sum); return 0; }
    if (!strcmp(a[1], "rolls")) return !rolls();
    if (!strcmp(a[1], "piles")) { if (!piles(threads)) return 1; printf("%016llx\n", (unsigned long long)sum); return 0; }
    if (!strcmp(a[1], "motors")) {
        const bool all[] = {motor_is(false, 1.5, true), motor_is(false, .5, false), motor_is(true, 1.5, true), motor_is(true, .5, false)};
        return !(all[0] && all[1] && all[2] && all[3] && tailed());
    }
    if (!strcmp(a[1], "worlds")) for (size_t i = 0; i < 6; i++) world(&s, 6 + i * 3, 60, threads);
    else if (!strcmp(a[1], "asked")) { level(&s, threads); for (int i = 0; i < 2; i++) clip_of(&s, threads); worn(&s, threads); }
    else if (!strcmp(a[1], "bad")) {
        spoil = true;
        for (int i = n > 3 ? atoi(a[3]) : 0, many = atoi(a[2]); i < many; i++) { s = 1000u + (uint32_t)i; if (i % 4 == 0) world(&s, 8, 25, 1); else if (i % 4 == 1) level(&s, 1); else if (i % 4 == 2) clip_of(&s, 1); else if (i % 12 == 3) worn(&s, 1); }
    } else return 1;
    printf("%zu steps, %zu made, %zu refused, %016llx\n", steps, good, refused, (unsigned long long)sum);
    return 0;
}
