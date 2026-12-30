// The made half of start/, made whole by the engine and measured (start/test.c takes this in):
//   test sizes <n>      each n-th kind as it is left unsaid, and in three other sizes: as large as its `size` says, shut, the right way out, its walls no
//                       thinner than told; each of its places on it, looking away from it
//   test spun <n>       n kinds with sliders, sizes and walls at random, at their ends too: refused in words, or shut and inside its box
//   test followed       a place found again after all that is done to a solid is where the mesh has it
//   test hung           what is meant for each other, hung there
//   test worked <n> [i] each n-th kind (from the i-th) bevelled, cut, joined to another, made clay and weathered
#include "make/in.h"
#include "mesh/mesh.h"
#include "start/seen.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define HOW_MANY(a) (sizeof(a) / sizeof *(a))

typedef struct { MakeTool *tool; const CallHelp *help; size_t bad; bool list; } Bench;
static uint32_t made_next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double made_real(uint32_t *s) { return (double)made_next(s) / 16777216.; }
#define TELL(...) do { printf(__VA_ARGS__); printf("\n"); b->bad++; } while (0)
/// NULL: refused, and `why` says it.
static CallStore *asked(Bench *b, Mem *m, const char *text, Text *why) {
    size_t cap = 0; CallStore *said_ = mem_grow(m, NULL, &cap, 1, sizeof *said_); CallWrong wrong_ = {0}; StarRules rules = star_rules(); rules.file = "made.star";
    if (call_eval(m, &rules, text, strlen(text), b->help, said_, &wrong_)) return said_;
    *why = wrong_.message;
    return NULL;
}
static Why meshed(Bench *b, Mem *m, const RPart *p, Mesh *out) {
    MakeNeeds needs; Mesh one = {0};
    make_needs(&needs, b->tool, 2);
    const Shape shape = make_shape(m, &p->shape, &needs.kit); const Why why = shape_mesh(m, &shape, &needs.by, &one);
    make_needs_done(&needs);
    if (why) return why;
    for (size_t q = 0; q < one.at.n; q++) one.at.p[q] = xf_point(&p->xf, one.at.p[q]);
    *out = mesh_weld(m, &one, 1e-7f, 2);
    return NULL;
}
/// Whether it is a body one can hold: shut, the right way out. Two that touch along an edge are still each shut.
static bool sound(Bench *b, const char *what, const Mesh *mesh, Report *r) {
    const char *w = mesh_wrong(mesh);
    if (w) { TELL("%s: %s", what, w); return false; }
    *r = mesh_report(mesh, 2);
    if (r->open || r->flipped || !(r->volume > 0.)) { TELL("%s: %zu open edges, %zu turned over, volume %g, the first near (%.4f, %.4f, %.4f)", what, r->open, r->flipped, r->volume, (double)r->leak.c[0], (double)r->leak.c[1], (double)r->leak.c[2]); return false; }
    return true;
}
static Tri3s tri3s(Mem *m, const Mesh *mesh) { const Mesh t = mesh_triangulate(m, mesh); return mesh_tri3s(m, t.at, t.corners); }

// ---- the kinds, from the book itself
static const StartMadeKind *kinds(Mem *m, Bench *b, size_t *n) {
    Text why; CallStore *c = asked(b, m, "start(\"box\")\n", &why);
    if (!c) give_up("start(\"box\") is refused");
    const StartMadeKind *k = start_seen_kinds(c, n);
    if (*n < 40) give_up("another number of kinds than there may be");
    return k;
}
static bool is_one(const char *name, const char *const *of) { for (; *of; of++) if (!strcmp(name, *of)) return true; return false; }
/// How much of its skin has less than `most_` behind it, 0 to 1: a wall that is thinner than told, or none.
static double thin_part(Mem *m, const Bvh *tree, const Mesh *mesh, double most_) {
    const Tri3s t = tri3s(m, mesh); double all = 0., thin = 0.; Hit hit;
    for (size_t i = 0; i < t.n; i++) {
        const V3 a = t.p[i].p[0], n = cross(sub(t.p[i].p[1], a), sub(t.p[i].p[2], a)); const float l = len(n);
        if (!(l > 0.f)) continue;
        const V3 mid = mul(add(a, add(t.p[i].p[1], t.p[i].p[2])), 1.f / 3.f), in = mul(n, -1.f / l); const float skip = (float)most_ * 1e-3f;
        all += (double)l;
        if (bvh_ray(tree, add(mid, mul(in, skip)), in, (float)most_, &hit)) thin += (double)l;
    }
    return all > 0. ? thin / all : 1.;
}
// Whose shank goes below; whose middle is the origin; what says of itself that it is not as large as its box to the last hundredth.
static const char *const BELOW[] = {"screw", NULL}, *const MIDDLE[] = {"wheel", "tyre", "gear", NULL}, *const NEAR_[] = {"gear", "spring", "chain", "buckle", "spout", "bail", "handle", "pipe", "valve", "hull", "pouch", "shoe", "guard", NULL};

// With parts thinner than what is told as their wall: panes, bars, a loop, a flap that lies in its bag's back; or a mouth narrower than the root.
static const char *const LESS[] = {"window", "latch", "pouch", "spout", NULL};

static void sizes(Bench *b, size_t every) {
    Mem all; mem_open(&all); size_t n; const StartMadeKind *k = kinds(&all, b, &n); size_t done = 0, places = 0; uint32_t dice = 3;
    for (size_t i = every / 2; i < n; i += every) for (int turn = 0; turn < 4; turn++) {
        Mem m; mem_open(&m); char text_[300], what[200]; double f[3] = {1., 1., 1.}; Text why = {0}; Mesh mesh; Report r;
        if (turn == 1) f[0] = f[1] = f[2] = 3.;
        if (turn > 1) for (int q = 0; q < 3; q++) f[q] = .75 + made_real(&dice) * .6;
        if (turn > 1 && is_one(k[i].name, (const char *const[]){"wheel", "tyre", "gear", "chain", "valve", "spring", "screw", NULL})) f[1] = f[0];
        const D3 z = d3(k[i].size.c[0] * f[0], k[i].size.c[1] * f[1], k[i].size.c[2] * f[2]);
        snprintf(what, sizeof what, "%s %.4g by %.4g by %.4g", k[i].name, z.c[0], z.c[1], z.c[2]);
        snprintf(text_, sizeof text_, turn ? "a = Asset(\"SM_A\")\na.add(start(\"%s\", size=(%.9g, %.9g, %.9g)), \"A\")\na.done()\n" : "a = Asset(\"SM_A\")\na.add(start(\"%s\"), \"A\")\na.done()\n", k[i].name, z.c[0], z.c[1], z.c[2]);
        CallStore *c = asked(b, &m, text_, &why);
        if (!c) { TELL("%s: %.*s", what, (int)why.n, why.p); mem_close(&m); continue; }
        const RPart *p = &c->recipe.assets.p[0].parts.p[0]; const Why bad = meshed(b, &m, p, &mesh); Box3 box;
        if (bad) { TELL("%s: %s", what, bad); mem_close(&m); continue; }
        done++;
        if (sound(b, what, &mesh, &r) && mesh_box(&mesh, &box)) {
            const double slack = is_one(k[i].name, NEAR_) ? .06 : .012;
            for (int q = 0; q < 3; q++) { const double is = (double)(box.hi.c[q] - box.lo.c[q]); if (fabs(is - z.c[q]) > slack * z.c[q] && !(turn < 2 && !strcmp(k[i].name, "guard"))) TELL("%s: %.4g along %c", what, is, "xyz"[q]); }
            const double foot = (double)box.lo.c[2], tall = z.c[2];
            if (is_one(k[i].name, MIDDLE) ? fabs(foot + tall / 2.) > .03 * tall : !is_one(k[i].name, BELOW) && fabs(foot) > .03 * tall) TELL("%s: its foot is at %.4g", what, foot);
        }
        // Its places: on its skin or in its opening, and out of it.
        size_t many; const StartMadePlace *names = start_seen_places(c, &p->shape, &many); const Bvh tree = bvh_new(&m, tri3s(&m, &mesh), 1); const double large = most(z.c[0], most(z.c[1], z.c[2])), small = least(z.c[0], least(z.c[1], z.c[2]));
        if (!many) TELL("%s has no place", what);
        const double wall = k[i].wall * most(f[0], most(f[1], f[2])), thin = wall > 0. ? thin_part(&m, &tree, &mesh, least(k[i].wall * least(f[0], least(f[1], f[2])), small * .3) * .6) : 0.;
        if (thin > (is_one(k[i].name, LESS) ? .16 : .02)) TELL("%s: %.1f in 100 of its skin has less than three fifths of its wall behind it", what, thin * 100.);
        for (size_t q = 0; q < many; q++) {
            const StartMadePlace o = names[q]; Near near; Hit hit;
            const V3 at = xf_point(&p->xf, v3((float)o.at.m[0][3], (float)o.at.m[1][3], (float)o.at.m[2][3])), out = v3((float)o.at.m[0][2], (float)o.at.m[1][2], (float)o.at.m[2][2]); const bool open_ = o.wide.c[0] > 0. && o.wide.c[1] > 0.;
            places++;
            if (!bvh_nearest(&tree, at, 1e9f, &near)) continue;
            const double off = (double)near.d; const float eps = (float)(small * .02 + 1e-5);
            // An opening's middle is as far from its rim as it is wide.
            const bool rim = open_ && off < most(o.wide.c[0], o.wide.c[1]) * 1.25 + small * .05;
            if (off > small * .06 + 1e-4 && !rim) TELL("%s: %.*s is %.4g off its skin", what, (int)o.name.n, o.name.p, off);
            const bool in = bvh_ray(&tree, add(at, mul(out, eps)), out, (float)(large * .01), &hit);
            if (in && off < small * .03 && b->list) printf("  %s: %.*s looks into it\n", what, (int)o.name.n, o.name.p);
            if (b->list) printf("  %s: %.*s (%.4g, %.4g, %.4g) out (%.2f, %.2f, %.2f) off %.4g wide %.4g %.4g\n", k[i].name, (int)o.name.n, o.name.p, (double)at.c[0], (double)at.c[1], (double)at.c[2], (double)out.c[0], (double)out.c[1], (double)out.c[2], off, o.wide.c[0], o.wide.c[1]);
        }
        mem_close(&m);
    }
    mem_close(&all);
    if (b->bad) give_up("start shapes that are not as they say");
    printf("%zu shapes of %zu kinds as large as they say, shut, with %zu places on them\n", done, n, places);
}

static void spun(Bench *b, size_t many) {
    Mem all; mem_open(&all); size_t n; const StartMadeKind *k = kinds(&all, b, &n); uint32_t dice = 77; size_t made_ = 0, refused = 0;
    for (size_t i = 0; i < many; i++) {
        Mem m; mem_open(&m); const StartMadeKind *is = &k[i % n]; char t[900]; int at; Text why = {0}; Mesh mesh; Report r; double f[3];
        for (int c = 0; c < 3; c++) f[c] = exp((made_real(&dice) - .5) * 2.2);
        at = snprintf(t, sizeof t, "a = Asset(\"SM_A\")\na.add(start(\"%s\", size=(%.5g, %.5g, %.5g)", is->name, is->size.c[0] * f[0], is->size.c[1] * f[1], is->size.c[2] * f[2]);
        if (is->wall > 0. && made_next(&dice) % 3 == 0) at += snprintf(t + at, sizeof t - (size_t)at, ", wall=%.5g", is->wall * exp((made_real(&dice) - .5) * 3.));
        for (size_t c = 0; c < is->n; c++) {
            const StartMadeSlider q = is->sliders[c]; const uint32_t end = made_next(&dice) % 5;
            if (made_next(&dice) % 3 == 0) continue;
            if (q.n_words) { at += snprintf(t + at, sizeof t - (size_t)at, ", %s=\"%s\"", q.name, q.words[made_next(&dice) % q.n_words]); continue; }
            double v = end == 0 ? q.lo : end == 1 ? q.hi : q.lo + (q.hi - q.lo) * made_real(&dice);
            if (q.count) { if (q.hi - q.lo > 12. && end > 1) v = q.lo + (q.hi - q.lo) * .1 * made_real(&dice); v = least(round(v), 40.); }
            at += snprintf(t + at, sizeof t - (size_t)at, ", %s=%.5g", q.name, v);
        }
        snprintf(t + at, sizeof t - (size_t)at, "), \"A\")\na.done()\n");
        const char *what = t + sizeof "a = Asset(\"SM_A\")\na.add(" - 1; char say[700]; snprintf(say, sizeof say, "%.*s", (int)strcspn(what, "\n") - 6, what);
        CallStore *c = asked(b, &m, t, &why);
        if (!c) { refused++; if (why.n < 8 || memcmp(why.p, "start() ", 8) != 0 || memmem(why.p, why.n, "line ", 5)) TELL("%s: %.*s", say, (int)why.n, why.p); else if (b->list) printf("  %s: %.*s\n", say, (int)why.n, why.p); mem_close(&m); continue; }
        const Why bad = meshed(b, &m, &c->recipe.assets.p[0].parts.p[0], &mesh);
        if (bad) TELL("%s: %s", say, bad); else if (sound(b, say, &mesh, &r)) made_++;
        mem_close(&m);
    }
    mem_close(&all);
    if (b->bad) give_up("start shapes that come out broken, or are refused without a reason");
    printf("%zu made and shut, %zu refused in words\n", made_, refused);
}

static void followed(Bench *b) {
    static const struct { const char *how, *name; } ON[] = {
        {"start(\"box\")", "front"}, {"start(\"box\").move((1, 2, 3), (20, 30, 40), 2)", "front"}, {"start(\"box\").mirror(\"x\")", "left"}, {"start(\"box\").cut(solid.cyl(.01, 1))", "back"}, {"solid.box((.1, .1, .1), at=(0, 0, .05)).join(start(\"box\"))", "left"},
        {"start(\"box\").bevel(.002)", "front"}, {"start(\"handle\").bend(70, axis=\"y\")", "end"}, {"start(\"blade\").dense(.02).bend(60, axis=\"z\")", "front"}, {"start(\"blade\").dense(.02).twist(90)", "middle front"}, {"start(\"box\").taper(.5)", "front"}, {"start(\"box\").fit(size=2)", "right"}, {"start(\"box\").fit(height=1, pivot=\"centre\")", "front"},
        {"start(\"knob\").around(5, r=.3)", "end 4"}, {"start(\"knob\").array(3, step=(.1, 0, 0), scale=1.4)", "end 3"}, {"solid.clay().meld(start(\"box\"), at=(0, 1, 0), join=0)", "front"}, {"start(\"box\", wall=.03).inset(.02, .003, side=\"back\").grooves(every=.043, deep=.002).weather(\"wood\")", "left"},
        {"start(\"box\").add(start(\"knob\", at=(0, 0, 1)))", "end"}, {"start(\"lid\", to=(start(\"jar\", at=(1, 0, 0)), \"rim\"))", "top"}, {"start(\"box\").move(scale=(1, 3, 1)).move(rot=(0, 0, 45))", "front"}};
    for (size_t i = 0; i < HOW_MANY(ON); i++) {
        Mem m; mem_open(&m); char t[500]; Text why = {0}; Mesh mesh; StartMadePlace o; Near near; Hit hit;
        const char *name = !strcmp(ON[i].name, "middle front") ? "front" : ON[i].name;
        snprintf(t, sizeof t, "a = Asset(\"SM_A\")\na.add(%s, \"A\")\na.done()\n", ON[i].how);
        CallStore *c = asked(b, &m, t, &why);
        if (!c) { TELL("%s: %.*s", ON[i].how, (int)why.n, why.p); mem_close(&m); continue; }
        const RPart *p = &c->recipe.assets.p[0].parts.p[0]; const Why bad = meshed(b, &m, p, &mesh);
        if (bad || !start_seen_place(c, &p->shape, name, &o, &why)) { TELL("%s: %.*s", ON[i].how, bad ? (int)strlen(bad) : (int)why.n, bad ? bad : why.p); mem_close(&m); continue; }
        const Bvh tree = bvh_new(&m, tri3s(&m, &mesh), 1); const V3 at = v3((float)o.at.m[0][3], (float)o.at.m[1][3], (float)o.at.m[2][3]), out = v3((float)o.at.m[0][2], (float)o.at.m[1][2], (float)o.at.m[2][2]);
        const V3 up = v3((float)o.at.m[0][1], (float)o.at.m[1][1], (float)o.at.m[2][1]), x = v3((float)o.at.m[0][0], (float)o.at.m[1][0], (float)o.at.m[2][0]);
        if (fabsf(len(out) - 1.f) > 1e-5f || fabsf(dot(out, up)) > 1e-5f || len(sub(cross(up, out), x)) > 1e-5f) TELL("%s: %s is askew", ON[i].how, name);
        if (bvh_nearest(&tree, at, 1e9f, &near) && near.d > .0035f) TELL("%s: %s is %.4g off", ON[i].how, name, (double)near.d);
        // From without, looking back along its way, that is where the skin is; a hair to the side, not down the seam of two triangles.
        const bool met = bvh_ray(&tree, add(add(at, mul(out, .03f)), add(mul(x, .0007f), mul(up, .0003f))), mul(out, -1.f), 1.f, &hit);
        if (!met || fabsf(hit.t - .03f) > .006f) TELL("%s: %s at (%.4f, %.4f, %.4f) does not look away from it, (%.3f, %.3f, %.3f): %.4f", ON[i].how, name, (double)at.c[0], (double)at.c[1], (double)at.c[2], (double)out.c[0], (double)out.c[1], (double)out.c[2], met ? (double)hit.t : -1.);
        mem_close(&m);
    }
    // What cannot be followed says so; what is not there says what is.
    static const char *const NO[][3] = {{"start(\"box\").lattice(lambda x, y, z: (0, 0, x * .01))", "front", "is not known after .lattice()"}, {"start(\"box\").fit(size=1, up=\"y\")", "front", "is not known after .fit(up=)"}, {"start(\"box\")", "frunt", "did you mean \"front\"?"}, {"solid.box((1, 1, 1))", "front", "has no place by name"}, {"start(\"box\")", "front 2", "there is no \"front 2\""}};
    for (size_t i = 0; i < HOW_MANY(NO); i++) for (int as = 0; as < 2; as++) {
        Mem m; mem_open(&m); char t[300]; Text why = {0};
        snprintf(t, sizeof t, "print(%s.%s(\"%s\"))\n", NO[i][0], as ? "seat" : "place", NO[i][1]);
        if (asked(b, &m, t, &why) || !memmem(why.p, why.n, NO[i][2], strlen(NO[i][2]))) TELL("%s should say: %s; it says: %.*s", t, NO[i][2], (int)why.n, why.n ? why.p : "");
        mem_close(&m);
    }
    if (b->bad) give_up("places that are not where the solid has them");
    printf("%zu places followed, %zu refused in words\n", HOW_MANY(ON), HOW_MANY(NO) * 2);
}

static void worked(Bench *b, size_t every, size_t from) {
    static const char *const HOW[] = {"s.bevel(small * .02)", "s.cut(solid.box((9, 9, 9), at=(4.5 + (lo[0] + hi[0]) / 2, 0, 0)))", "s.join(solid.ball(small * .3, at=lo))", "solid.clay(fine=thin).meld(s, join=0)", "s.weather(\"wood\", fine=thin)", "b.join(start(kind, to=(b, \"front\")))"};
    Mem all; mem_open(&all); size_t n; const StartMadeKind *k = kinds(&all, b, &n); size_t done = 0;
    for (size_t i = from; i < n; i += every) for (size_t h = 0; h < HOW_MANY(HOW); h++) {
        // Links and leaves that lie beside each other are no one body to work on: join() them first, or take a part.
        const bool loose = k[i].loose; Mem m; mem_open(&m); char t[600], what[200]; Text why = {0}; Mesh mesh; Report r;
        snprintf(what, sizeof what, "%s, %s", k[i].name, HOW[h]);
        snprintf(t, sizeof t, "kind = \"%s\"\ns = start(kind)\nlo, hi = s.bounds()\nsmall = min(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2])\nlarge = max(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2])\nthin = min(small * .4, %.9g * .4, large / 90)\nb = start(\"box\", size=(large * 1.3, large, large * 1.1), wall=small * .2)\na = Asset(\"SM_A\")\na.add(%s, \"A\")\na.done()\n", k[i].name, k[i].wall > 0. ? k[i].wall : 1., HOW[h]);
        CallStore *c = asked(b, &m, t, &why);
        if (!c) TELL("%s: %.*s", what, (int)why.n, why.p);
        else {
            const Why bad = meshed(b, &m, &c->recipe.assets.p[0].parts.p[0], &mesh);
            if (bad) TELL("%s: %s", what, bad); else if (r = mesh_report(&mesh, 2), loose || sound(b, what, &mesh, &r)) { done++; if (b->list && (r.crowded || r.flat)) printf("  %s: %zu edges of three faces, %zu flat\n", what, r.crowded, r.flat); }
        }
        mem_close(&m);
    }
    mem_close(&all);
    if (b->bad) give_up("start shapes that cannot be worked on");
    printf("%zu worked on\n", done);
}

/// What is meant for each other, hung and made one, and hung and left a part of its own: neither shares an edge with the other.
static void hung(Bench *b) {
    static const char *const ON[][3] = {{"blade", "shoulder", "guard"}, {"guard", "end", "grip"}, {"grip", "end", "knob"}, {"haft", "head", "blade"}, {"haft", "end", "knob"}, {"jar", "rim", "lid"}, {"bottle", "rim", "lid"}, {"vase", "left", "handle"}, {"jar", "right", "spout"}, {"cup", "left", "handle"}, {"bucket", "rim", "bail"}, {"lid", "top", "knob"},
        {"box", "front", "latch"}, {"box", "back edge", "hinge"}, {"drawer", "front", "knob"}, {"book", "front", "latch"}, {"wheel", "rim", "tyre"}, {"wheel", "axle", "screw"}, {"gear", "axle", "wheel"}, {"pipe", "end", "valve"}, {"pipe", "base", "pipe"}, {"door", "handle", "handle"}, {"door", "top hinge", "hinge"}, {"door", "handle", "latch"},
        {"hinge", "hole", "screw"}, {"table", "top", "lamp"}, {"table", "back left foot", "wheel"}, {"chair", "seat", "book"}, {"column", "top", "arch"}, {"column", "base", "box"}, {"stair", "top", "door"}, {"roof", "ridge", "wing"}, {"hull", "left side", "handle"}, {"hull", "stern", "wing"}, {"cabin", "roof", "lamp"},
        {"strap", "end", "buckle"}, {"pouch", "flap", "buckle"}, {"pouch", "back", "strap"}, {"shoe", "front", "buckle"}, {"hat", "band", "buckle"}, {"helmet", "top", "wing"}, {"helmet", "left side", "wing"}, {"spring", "end", "box"}, {"chain", "end", "bucket"}};
    static const char *const HOW[] = {"a.add(s.join(q), \"A\")", "a.add(s, \"A\")\na.add(q, \"B\")"};
    size_t done = 0;
    for (size_t i = 0; i < HOW_MANY(ON); i++) for (size_t h = 0; h < 2; h++) {
        Mem m; mem_open(&m); char t[400], what[100]; Text why = {0}; Mesh sum = {0}; bool bad = false; Report r;
        snprintf(what, sizeof what, "%s on the %s of a %s, %s", ON[i][2], ON[i][1], ON[i][0], h ? "a part of its own" : "made one");
        snprintf(t, sizeof t, "s = start(\"%s\")\nq = start(\"%s\", to=(s, \"%s\"))\na = Asset(\"SM_A\")\n%s\na.done()\n", ON[i][0], ON[i][2], ON[i][1], HOW[h]);
        CallStore *c = asked(b, &m, t, &why);
        if (!c) { TELL("%s: %.*s", what, (int)why.n, why.p); mem_close(&m); continue; }
        const RParts parts = c->recipe.assets.p[0].parts;
        for (size_t k = 0; k < parts.n; k++) { Mesh one; const Why w = meshed(b, &m, &parts.p[k], &one); if (w) { TELL("%s: %s", what, w); bad = true; break; } mesh_add(&m, &sum, &one); }
        if (!bad) {
            sum = mesh_weld(&m, &sum, 1e-7f, 2); r = mesh_report(&sum, 2);
            if (r.open || r.flipped || r.crowded > 0) TELL("%s: %zu open edges, %zu turned, %zu of three faces, the first near (%.4f, %.4f, %.4f)", what, r.open, r.flipped, r.crowded, (double)r.leak.c[0], (double)r.leak.c[1], (double)r.leak.c[2]); else done++;
        }
        mem_close(&m);
    }
    if (b->bad) give_up("start shapes that do not hang together");
    printf("%zu hung\n", done);
}

static bool test_made(int n, char **a) {
    Bench b = {.tool = make_open(&(MakeSet){.threads = 2}), .list = getenv("TELL") != NULL}; const char *what = n > 1 ? a[1] : ""; const size_t k = n > 2 && atoi(a[2]) > 0 ? (size_t)atoi(a[2]) : 1; bool is = true;
    b.help = make_helped(b.tool);
    if (!strcmp(what, "sizes")) sizes(&b, k); else if (!strcmp(what, "spun")) spun(&b, k); else if (!strcmp(what, "followed")) followed(&b); else if (!strcmp(what, "worked")) worked(&b, k, n > 3 ? (size_t)atoi(a[3]) : k / 2); else if (!strcmp(what, "hung")) hung(&b); else is = false;
    make_close(b.tool);
    return is;
}
