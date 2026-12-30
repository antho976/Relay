// src/physics/hang.rs in C: chains, ropes and what hangs on them, put on a figure at rest, then swung through each of its clips against its
// body. Bones are put in, one a few links, and keyed; a loop still closes.
#include "physics/work.h"

/// How far one link is from the next, by the length of a link: they lie in each other by two wires.
#define PITCH 0.62
#define WIRE 0.1
/// So many degrees from hanging a load is flying, in a clip that goes round.
#define FLIES 75.

void phys_wrong(PhWrong *w, RSpan at, const char *why, const char *fix) { *w = (PhWrong){at, why, fix}; }
PhMade phys_made(Mem *m, const RMade *of) { return (PhMade){of->mass.is, of->mass.v, of->of.is ? plain_text(m, of->of.v) : NULL}; }
Hang phys_shifted(Hang h, size_t by) {
    for (int k = 0; k < HANGS; k++) h.c[k] = h.c[k].by > 0.f ? (Share){(uint16_t)(h.c[k].bone + by), h.c[k].by} : (Share){0, 0.f};
    return h;
}
static void half_round(Mem *m, D3s *to, double round_, double a0, double z, int n) { for (int i = 0; i <= n; i++) { double a = a0 + PI_ * (double)i / (double)n; PUSH(m, *to, d3(round_ * cos(a), 0., z + round_ * sin(a))); } }
bool phys_link(Mem *m, const RLinks *of, double long_, LinkTube *out) {
    *out = (LinkTube){0};
    if (of->is == LINKS_ASSET) return false;
    if (of->is == LINKS_RING) {
        double l = of->ring, r = l * WIRE, round_ = l * 0.35 - r, half = l / 2. - r; int n = l < 0.03 ? 3 : 5;
        half_round(m, &out->pts, round_, 0., half - round_, n);
        half_round(m, &out->pts, round_, PI_, round_ - half, n);
        out->r = r; out->seg = l < 0.03 ? 6 : 8; out->closed = true;
        return true;
    }
    size_t n = place(within(ceil(long_ / 0.015), 8., 200.));
    for (size_t i = 0; i <= n; i++) PUSH(m, out->pts, d3(0., 0., -long_ * (double)i / (double)n));
    out->r = of->rope; out->seg = 8;
    return true;
}

// ---- how bones go through a clip: between its frames, and on past its ends when it loops
typedef struct { DPosesList frames; bool looped; DPose lap; } Path;
static Path way_new(Mem *m, const Figure *f, const Clip *c, const Ats *bones) {
    Path w = {.lap = DPOSE_HERE}; DPose first = DPOSE_HERE, end = DPOSE_HERE;
    for (size_t i = 0; i < c->frames.n; i++) {
        DPoses g = flop_poses(m, &f->joints, c->frames.p[i]), own = {0};
        end = AT(g, 0);
        if (!i) first = end;
        for (size_t b = 0; b < bones->n; b++) PUSH(m, own, AT(g, bones->p[b]));
        PUSH(m, w.frames, own);
    }
    if (!w.frames.n) give_up("a chain in a clip without frames");
    // A lap ends so far on from where it began, when the root goes with it.
    if (c->looped && w.frames.n > 1) { DPose back = dpose_undo(&first); w.lap = dpose_then(&end, &back); }
    w.looped = c->looped && w.frames.n > 2;
    return w;
}
static DPose laps(const Path *w, int64_t n) {
    DPose one = n < 0 ? dpose_undo(&w->lap) : w->lap, p = DPOSE_HERE;
    for (int64_t i = n < 0 ? -n : n; i > 0; i--) p = dpose_then(&p, &one);
    return p;
}
static DPose way_frame(const Path *w, int64_t i, size_t b) {
    int64_t last = (int64_t)w->frames.n - 1;
    if (!w->looped) return AT(w->frames.p[i < 0 ? 0 : i > last ? last : i], b);
    int64_t rest = i % last, n = i / last;
    if (rest < 0) { rest += last; n--; }
    DPose p = AT(w->frames.p[rest], b);
    if (!n) return p;
    DPose l = laps(w, n);
    return dpose_then(&l, &p);
}
/// At a time in frames, smooth through them.
static DPose way_at(const Path *w, double t, size_t b) {
    double i = floor(t), u = t - i; DPose p[4];
    for (int k = 0; k < 4; k++) p[k] = way_frame(w, (int64_t)i + k - 1, b);
    if (u < 1e-9) return p[1];
    double by[4] = {((2. - u) * u - 1.) * u / 2., ((3. * u - 5.) * u * u + 2.) / 2., ((4. - 3. * u) * u + 1.) * u / 2., (u - 1.) * u * u / 2.};
    D3 x = D0; Dq q = {{0., 0., 0., 0.}};
    for (int k = 0; k < 4; k++) x = dmad(x, p[k].x, by[k]);
    for (int k = 0; k < 4; k++) {
        double same = -0.;
        for (int c = 0; c < 4; c++) same += p[k].q.c[c] * p[1].q.c[c];
        double s = same < 0. ? -by[k] : by[k];
        for (int c = 0; c < 4; c++) q.c[c] += p[k].q.c[c] * s;
    }
    return (DPose){x, dq_norm(q)};
}
/// Sent from where it is to where it is next in one step.
static void send(PhBody *b, const DPose *from, const DPose *to, double dt) {
    b->at = *from;
    b->v = dmul(dsub(to->x, from->x), 1. / dt);
    b->w = dmul(dq_log(dq_mul(to->q, dq_inv(from->q))), 1. / dt);
}

// ---- a chain as bodies, at rest on the figure at rest
typedef struct { size_t body, bone; D3 at; } Held;                       // a body, and a bone's place in the way with where on it
LIST(Held, Helds);
typedef struct {
    World w;
    Helds holds, limbs;                 // what holds it; the figure's own bodies, whose `at` says nothing
    size_t strands, each;               // so many strands of so many bodies,
    Ats links;                          // one strand after another
    Ats all;                            // everything that moves, the load last
    bool loaded; size_t load; D3 origin;        // the load, with its own origin from its middle
    double step;                        // how long each strand's bodies are
    Ats bones;
    size_t seen;                        // the bone it is all seen from, when it lies on the body; NO_BONE
    bool skinned; Bvh skin;             // and the skin it lies on
    double thick, held;                 // held: how much of its speed past the body's own goes in a second,
    size_t body;                        // and which bone says the body's
    DPoses lay; D3s off;                // how it lay at rest, and the way off the skin there
    double long_;
} Line;

/// How high a triangle is over a place on the floor, if it is there.
static bool over(const D3 t[3], double x, double y, double *z) {
#define SIDE(a, b) ((b.c[0] - a.c[0]) * (y - a.c[1]) - (b.c[1] - a.c[1]) * (x - a.c[0]))
    double k[3] = {SIDE(t[1], t[2]), SIDE(t[2], t[0]), SIDE(t[0], t[1])}, all = k[0] + k[1] + k[2];
    if (!(fabs(all) > 1e-14)) return false;
    for (int i = 0; i < 3; i++) if (!(k[i] / all >= -1e-9)) return false;
    *z = -0.;
    for (int i = 0; i < 3; i++) *z += k[i] / all * t[i].c[2];
    return true;
}
/// What a load is held by, in its own space, a place a strand.
static D3s grips(Mem *m, const RHung *h, const PhAsset *b) {
    D3s p = {0}, out = {0}; D3 lo, hi; const Mesh *mesh = b->mesh;
    for (size_t i = 0; i < mesh->at.n; i++) PUSH(m, p, wide(mesh->at.p[i]));
    convex_bounds(p, &lo, &hi);
    D3 c = h->load_at.is ? h->load_at.v : d3((lo.c[0] + hi.c[0]) / 2., (lo.c[1] + hi.c[1]) / 2., hi.c[2]);
    size_t n = h->strands > 1 ? h->strands : 1;
    if (n < 2) { PUSH(m, out, c); return out; }
    double wide_ = 0.;
    for (size_t i = 0; i < p.n; i++) wide_ = most(wide_, hypot(p.p[i].c[0] - c.c[0], p.p[i].c[1] - c.c[1]));
    double r = h->spread.is ? h->spread.v : wide_ * 0.85;
    for (size_t k = 0; k < n; k++) {
        double a = -(PI_ / 2.) + TAU_ * (double)k / (double)n, x = c.c[0] + r * cos(a), y = c.c[1] + r * sin(a), z = c.c[2];
        // On its top there, or, where there is a hole, as high as what is near.
        if (!h->load_at.is) {
            z = -MOST_D;
            for (size_t i = 0; i + 2 < mesh->corners.n; i += 3) {
                D3 t[3] = {AT(p, mesh->corners.p[i]), AT(p, mesh->corners.p[i + 1]), AT(p, mesh->corners.p[i + 2])}; double top;
                if (over(t, x, y, &top)) z = most(z, top);
            }
            if (!(z > -MOST_D)) for (size_t i = 0; i < p.n; i++) if (hypot(p.p[i].c[0] - x, p.p[i].c[1] - y) < wide_ * 0.25) z = most(z, p.p[i].c[2]);
        }
        PUSH(m, out, d3(x, y, z > -MOST_D ? z : hi.c[2]));
    }
    return out;
}
static bool spot(Mem *m, const Figure *f, Pose rest, const RSpot *s, const char *what, const PhShop *shop, size_t *bone, D3 *at, const char **why) {
    if (s->is == SPOT_ON) {
        const char *n = plain_text(m, s->on); V3 p; const bool mounted = strchr(n, '@') != NULL;
        if (mounted) {
            // On the outermost of what is worn there, a wire's width off it.
            OnSkin on;
            if (!shop->places) { *why = rig_words(m, "%s: nothing here knows what is worn at %s", what, n); return false; }
            const Bvh tree = bvh_new(m, mesh_tri3s(m, f->mesh.at, f->mesh.corners), 1);
            if (!mount_point(m, shop->places, &tree, n, NULL, &on, why)) return false;
            p = add(on.at, mul(on.out, 0.003f));
        } else if (!member_place(m, f, rest, rest, n, shop->near, &p, why)) return false;
        const char *only = rig_words(m, "%.*s", (int)strcspn(n, mounted ? "+:@" : "+"), n);
        *bone = rig_joint(f, only);
        if (*bone == NO_BONE) { *why = rig_words(m, "%s: no bone %s", what, only); return false; }
        *at = wide(p);
        return true;
    }
    // The bone the skin nearest it hangs on most.
    size_t best = NO_BONE; int64_t d = 0;
    for (size_t v = 0; v < f->skin.n; v++) { int64_t x = drank(dlen(dsub(wide(AT(f->mesh.at, v)), s->at))); if (best == NO_BONE || x < d) { best = v; d = x; } }
    *bone = best == NO_BONE ? 0 : f->skin.p[best].c[0].bone;
    *at = s->at;
    return true;
}
/// Places a step apart from one end to the other, hanging down between them, or so far round to the side.
static D3s slung(Mem *m, D3 a, D3 b, size_t n, double step, double aside) {
    D3 d = dsub(b, a); double far = dlen(d), long_ = step * (double)n; D3s out = {0};
    if (far >= long_ * 0.999) { for (size_t i = 0; i <= n; i++) PUSH(m, out, dlerp(a, b, (double)i / (double)n)); return out; }
    // On a round arc whose corners are a step apart: how far each turns from the last.
    double lo = 1e-6, hi = TAU_ / (double)n;
    for (int i = 0; i < 60; i++) { double t = (lo + hi) / 2.; if (step * sin((double)n * t / 2.) / sin(t / 2.) > far) lo = t; else hi = t; }
    double t = (lo + hi) / 2.; D3 along = far > 1e-6 ? dunit(d) : d3(1., 0., 0.), g = dmad(DUP(-1.), along, along.c[2]), down = dlen(g) > 1e-3 ? dunit(g) : daside(along);
    if (aside > 0.) down = dadd(dmul(down, cos(aside)), dmul(dcross(along, down), sin(aside)));
    PUSH(m, out, a);
    for (size_t i = 0; i < n; i++) {
        double k = t * ((double)i + 0.5 - (double)n / 2.); D3 last = out.p[out.n - 1];
        PUSH(m, out, dmad(dmad(last, along, step * cos(k)), down, -step * sin(k)));
    }
    return out;
}

static double lowest(const D3s *l) { double z = MOST_D; for (size_t i = 0; i < l->n; i++) z = least(z, l->p[i].c[2]); return z; }

/// How far one link is from the next, or how finely a rope is cut.
static double pitch(const RLinks *of, const PhAsset *link, double long_) {
    if (of->is == LINKS_RING) return of->ring * PITCH;
    if (of->is == LINKS_ROPE) return most(of->rope * 3., long_ / 60.);
    Box3 b;
    return link && mesh_box(link->mesh, &b) ? most((double)(b.hi.c[2] - b.lo.c[2]), 1e-3) : 0.01;
}
/// How thick a strand is, and what a stretch of it weighs.
typedef struct { double thick, step, each, friction; } Stretch;
static Stretch stretch(Mem *m, const RLinks *of, const PhAsset *link, size_t links, size_t n, double step) {
    PhMade made = {0}; const PhThing *l = thing_of(m, link, &made, 1); double x = l->hi.c[0] - l->lo.c[0], y = l->hi.c[1] - l->lo.c[1];
    Stretch s = {.step = step, .friction = l->stuff.friction};
    if (of->is == LINKS_ROPE) { s.thick = of->rope; s.each = l->heft.mass / (double)n; }
    else { s.thick = most(least(x, y) / 2., most(x, y) * 0.3); s.each = l->heft.mass * (double)links / (double)n; }
    s.thick = least(s.thick, step * 0.49);
    return s;
}
static PhBody segment(Mem *m, const Stretch *s, const char *name, D3 a, D3 b) {
    double r = most(s->step / 2. - s->thick, 0.), i = s->each * (s->step * s->step / 12. + s->thick * s->thick / 4.);
    // A thing so thin about its own length would spin at nothing: held to be a little thicker.
    double own = s->each * square(most(s->thick, s->step * 0.15)) * 0.5; Convexes *shape = FRESH(m, Convexes);
    PUSH(m, *shape, convex_capsule(m, DUP(-r), DUP(r), s->thick));
    Heft h = {most(s->each, 1e-5), D0, {{{{most(i, own), 0., 0.}}, {{0., most(i, own), 0.}}, {{0., 0., own}}}}};
    PhBody o = phbody_new(m, name, shape, &h, (DPose){dlerp(a, b, 0.5), dq_between(DUP(1.), dunit(dsub(a, b)))});
    o.friction = s->friction; o.bounce = 0.05; o.damp = 0.3; o.group = 1;
    return o;
}

static const D2 BEND[3] = {{{-1.3, 1.3}}, {{-1.3, 1.3}}, {{-0.5, 0.5}}};
/// Its frame is each body's own: straight on when it hangs straight.
static PhJoint join(const World *w, size_t a, size_t b, D3 pa, D3 pb, const D2 *ang) {
    PhJoint j = phworld_joint(w, a, b, DPOSE_HERE);
    j.fa = (DPose){pa, DQ_STILL}; j.fb = (DPose){pb, DQ_STILL};
    for (int k = 0; k < 3; k++) j.ang[k] = ang ? ang[k] : PH_FREE;       // a joint from what turns otherwise than the chain has no limits
    return j;
}
typedef struct { const RHung *h; const PhAsset *load, *link; size_t links; double one, tall; const char *name; PhMade made; size_t bone, bone_to; D3 at, to; bool two; } Asked;
static const Convexes NOTHING = {0};
static bool line_new(Mem *m, const Asked *q, const Figure *f, const DPoses *rest, const Limbs *flesh, const Words *plains, Line *o, const char **why) {
    const RHung *h = q->h; size_t strands = h->worn || q->two || h->strands < 2 ? 1 : h->strands, many = h->worn ? 24 : strands == 1 ? 16 : strands == 2 ? 12 : 9;
    if (h->bones.is) many = h->bones.v / strands > 1 ? h->bones.v / strands : 1;
    if (many < (h->worn ? 8 : 1)) many = h->worn ? 8 : 1;
    size_t n = q->links < many ? q->links : many; double long_ = q->one * (double)q->links, step = long_ / (double)n;
    if (!n) n = 1;
    *o = (Line){.w = phworld_new(m, 1), .strands = strands, .each = n, .step = step, .seen = NO_BONE, .long_ = long_};
    World *w = &o->w;
    w->has_floor = false; w->sleeps = false; w->loud = INFINITY;
    Stretch s = stretch(m, &h->of, q->link, q->links, n, step);
    o->thick = s.thick;
    PUSH(m, o->bones, q->bone);
    DPose up = AT(*rest, q->bone), back = dpose_undo(&up);
    PUSH(m, o->holds, (Held){phworld_add(w, phbody_fixed(m, "hold", &NOTHING, up)), 0, dpose_point(&back, q->at)});
    if (h->worn) {
        // It lies on the skin itself, seen from the chest under it.
        size_t chest = NO_BONE;
        for (size_t i = 0; i < flesh->n; i++) {
            const Limb *l = &flesh->p[i]; size_t top = NO_BONE;
            if (!starts(l->plain, "spine")) continue;
            for (size_t b = 0; b < l->bones.n; b++) if (starts(AT(*plains, l->bones.p[b]), "spine") && (top == NO_BONE || l->bones.p[b] > top)) top = l->bones.p[b];
            if (top == NO_BONE) top = l->bone;
            if (chest == NO_BONE || top > chest) chest = top;
        }
        if (chest == NO_BONE) chest = q->bone;
        static const char *const ON[] = {"spine", "neck", "clavicle", "upperarm", "pelvis"};
        Flags of = {0}; SIZED(m, of, f->joints.n);
        for (size_t j = 0; j < of.n; j++) { of.p[j] = 0; for (int k = 0; k < 5; k++) of.p[j] |= starts(AT(*plains, j), ON[k]); }
        DPose here = dpose_undo(&AT(*rest, chest)); const Ids *swing = member_layer(&f->mesh, "swing"); PhTris tris = {0}; Tri3s flat = {0};
        for (size_t t = 0; t < faces_of(&f->mesh); t++) {
            if (swing && AT(*swing, t)) continue;
            const uint32_t *v = &f->mesh.corners.p[AT(f->mesh.from, t)]; bool is = true; PhTri tri; Tri3 thin_;
            for (uint32_t k = 0, all = f->mesh.from.p[t + 1] - f->mesh.from.p[t]; k < all; k++) is = is && of.p[AT(f->skin, v[k]).c[0].bone];
            if (!is) continue;
            for (int k = 0; k < 3; k++) { tri.p[k] = dpose_point(&here, wide(AT(f->mesh.at, v[k]))); thin_.p[k] = thin(tri.p[k]); }
            PUSH(m, tris, tri);
            PUSH(m, flat, thin_);
        }
        if (tris.n) {
            PhGround *g = FRESH(m, PhGround); *g = terrain_new(m, tris);
            PUSH(m, w->ground, (PhLand){g, 0.45, 0.});
            o->skin = bvh_new(m, flat, 1); o->skinned = true;
        }
        o->seen = chest;
        o->bones.p[0] = chest;
        o->holds.n = 0;
    } else {
        // What it hangs in, a fist or a belt's own hip, it passes through near there; all else it meets.
        for (size_t i = 0; i < flesh->n; i++) {
            const Limb *l = &flesh->p[i]; Convexes *shape = FRESH(m, Convexes);
            PUSH(m, *shape, l->shape);
            PhBody b = phbody_fixed(m, l->plain, shape, AT(*rest, l->bone));
            b.friction = 0.35;
            PUSH(m, o->bones, l->bone);
            PUSH(m, o->limbs, (Held){phworld_add(w, b), o->bones.n - 1, D0});
        }
    }
    D3s grip = {0};
    if (q->load) grip = grips(m, h, q->load);
    LIST(D3s, Ends);
    Ends ends = {0};
    if (h->worn) {
        DPose see = dpose_undo(&AT(*rest, o->bones.p[0])); double r = step / (2. * sin(PI_ / (double)n)); D3s ring = {0};
        // Round the neck at half its height, first link in front.
        for (size_t i = 0; i <= n; i++) { double a = -(PI_ / 2.) + TAU_ * (double)(i % n) / (double)n; PUSH(m, ring, dpose_point(&see, dadd(q->at, d3(r * cos(a), r * sin(a), 0.02)))); }
        PUSH(m, ends, ring);
    } else if (q->two) {
        double far = dlen(dsub(q->to, q->at));
        if (far > long_ * 1.001) { *why = rig_words(m, "its ends are %.2f m apart and it is %.2f m long: long=%.2f reaches", far, long_, far * 1.1); return false; }
        PUSH(m, o->bones, q->bone_to);
        DPose there = AT(*rest, q->bone_to), undo = dpose_undo(&there);
        PUSH(m, o->holds, (Held){phworld_add(w, phbody_fixed(m, "hold", &NOTHING, there)), o->bones.n - 1, dpose_point(&undo, q->to)});
        // A leash longer than its way lies on the floor its figure stands on, as it does in every clip.
        D3s way = slung(m, q->at, q->to, n, step, 0.);
        if (least(q->at.c[2], q->to.c[2]) >= s.thick && lowest(&way) < s.thick) {
            double hangs = 0., flat = PI_ / 2.;
            for (int i = 0; i < 30; i++) { const double mid = (hangs + flat) / 2.; way = slung(m, q->at, q->to, n, step, mid); if (lowest(&way) < s.thick) hangs = mid; else flat = mid; }
            way = slung(m, q->at, q->to, n, step, flat);
            w->has_floor = true; w->floor = 0.; w->floor_friction = 0.5; w->floor_bounce = 0.05;
        }
        PUSH(m, ends, way);
    } else {
        D3 mid = D0;
        for (size_t i = 0; i < grip.n; i++) mid = dadd(mid, grip.p[i]);
        if (grip.n) mid = dmul(mid, 1. / (double)grip.n);
        for (size_t k = 0; k < strands; k++) {
            D3 out = k < grip.n ? dsub(grip.p[k], mid) : D0; double flat = hypot(out.c[0], out.c[1]); D3s line = {0};
            if (flat >= long_) { *why = rig_words(m, "its strands are %.2f m long and must reach %.2f m out: long=%.2f", long_, flat, flat * 2.5); return false; }
            D3 end = dadd(q->at, d3(out.c[0], out.c[1], -sqrt(long_ * long_ - flat * flat)));
            for (size_t i = 0; i <= n; i++) PUSH(m, line, dlerp(q->at, end, (double)i / (double)n));
            PUSH(m, ends, line);
        }
    }
    for (size_t e = 0; e < ends.n; e++) for (size_t i = 0; i < n; i++) PUSH(m, o->links, phworld_add(w, segment(m, &s, "link", AT(ends.p[e], i), AT(ends.p[e], i + 1))));
#define LINK(e, i) AT(o->links, (e) * n + (i))
    double half = step / 2.; PhJoints more = {0};
    for (size_t e = 0; e < ends.n; e++) {
        if (o->holds.n) PUSH(m, more, join(w, o->holds.p[0].body, LINK(e, 0), o->holds.p[0].at, DUP(half), NULL));
        for (size_t k = 1; k < n; k++) PUSH(m, more, join(w, LINK(e, k - 1), LINK(e, k), DUP(-half), DUP(half), BEND));
    }
    if (h->worn) PUSH(m, more, join(w, LINK(0, n - 1), LINK(0, 0), DUP(-half), DUP(half), BEND));
    if (o->holds.n > 1 && q->two) PUSH(m, more, join(w, o->holds.p[1].body, LINK(0, n - 1), o->holds.p[1].at, DUP(-half), NULL));
    if (q->load) {
        const PhThing *t = thing_of(m, q->load, &q->made, 1); D3 c = t->heft.at, mean = D0, at = D0;
        for (size_t i = 0; i < grip.n; i++) mean = dadd(mean, grip.p[i]);
        mean = dmul(mean, 1. / (double)grip.n);
        // From the middle of its strands' ends, or in front where it is worn, or midway.
        if (h->worn) at = AT(ends.p[0], 0);
        else if (q->two) at = AT(ends.p[0], n / 2);
        else { for (size_t e = 0; e < ends.n; e++) at = dadd(at, AT(ends.p[e], n)); at = dmul(at, 1. / (double)ends.n); }
        Dq turned = h->worn ? dq_inv(AT(*rest, o->bones.p[0]).q) : DQ_STILL;
        PhBody body = thing_body(m, t, "load", (DPose){dsub(at, dq_turn(turned, mean)), turned});
        body.damp = 0.3; body.group = 1;
        size_t i = phworld_add(w, body);
        if (h->worn) PUSH(m, more, join(w, LINK(0, 0), i, DUP(half), dsub(mean, c), NULL));
        else if (q->two) PUSH(m, more, join(w, LINK(0, n / 2 < n - 1 ? n / 2 : n - 1), i, DUP(half), dsub(mean, c), NULL));
        else for (size_t e = 0; e < ends.n && e < grip.n; e++) {
            PhJoint j = join(w, LINK(e, n - 1), i, DUP(-half), dsub(grip.p[e], c), NULL), rope = join(w, o->holds.p[0].body, i, o->holds.p[0].at, dsub(grip.p[e], c), NULL);
            // It turns with its chain, a little behind.
            if (strands == 1) j.ang[2] = (D2){{-0.8, 0.8}};
            PUSH(m, more, j);
            // However heavy it is, it hangs no farther than the chain is long.
            rope.is_rope = true; rope.rope = (D2){{0., long_ * 1.005}};
            PUSH(m, more, rope);
        }
        o->loaded = true; o->load = i; o->origin = dmul(c, -1.);
    }
    w->joints = more;
    // Swung by a walk's own beat it would go round and round: a hand gives, and so does this.
    Box3 box; double far = long_ + (q->load && mesh_box(q->load->mesh, &box) ? (double)(box.hi.c[2] - box.lo.c[2]) / 2. : 0.);
    o->held = 0.45 / most(h->swing, 0.05) * sqrt(9.81 / most(far, 0.02));
    PUSH(m, o->bones, flesh->n ? flesh->p[0].bone : 0);
    o->body = o->bones.n - 1;
    // It leaves a fist, or what else holds it, without being pushed out of it.
    for (size_t a = 0; a < o->holds.n; a++) {
        const Held *hold = &o->holds.p[a]; D3 at = dpose_point(&AT(w->bodies, hold->body).at, hold->at);
        for (size_t b = 0; b < o->limbs.n; b++) {
            size_t i = o->limbs.p[b].body; const Limb *l = NULL;
            for (size_t k = 0; k < flesh->n && !l; k++) if (flesh->p[k].bone == o->bones.p[o->limbs.p[b].bone]) l = &flesh->p[k];
            DPose undo = dpose_undo(&AT(w->bodies, i).at);
            if (!l || !convex_holds(&l->shape, dpose_point(&undo, at), 0.015 + l->shape.r)) continue;
            size_t near = place(ceil(0.09 / step)) + 1;
            for (size_t e = 0; e < ends.n; e++) for (size_t k = 0; k < n; k++) if (k < near || (hold->body != o->holds.p[0].body && k + near >= n)) phworld_pass(w, i, LINK(e, k));
            // A hand holds what hangs from it clear of itself.
            if (starts(l->plain, "hand") || starts(l->plain, "lowerarm")) { for (size_t k = 0; k < o->links.n; k++) phworld_pass(w, i, o->links.p[k]); if (o->loaded) phworld_pass(w, i, o->load); }
        }
    }
    for (size_t i = 0; i < o->links.n; i++) PUSH(m, o->all, o->links.p[i]);
    if (o->loaded) PUSH(m, o->all, o->load);
    return true;
}
#undef LINK
/// Where the bones it puts in stand: each at its upper end, the load at its own origin.
static DPoses now(Mem *m, const Line *o) {
    DPoses out = {0};
    for (size_t i = 0; i < o->links.n; i++) PUSH(m, out, phys_top(&AT(o->w.bodies, o->links.p[i]).at, o->step));
    if (o->loaded) { DPose p = AT(o->w.bodies, o->load).at; PUSH(m, out, (DPose){dpose_point(&p, o->origin), p.q}); }
    return out;
}
static D3 out_of(const Bvh *skin, uint32_t t) {                          // the way out of a triangle of the skin
    const Tri3 *k = &AT(skin->tris, t); D3 a = wide(k->p[0]), b = wide(k->p[1]), c = wide(k->p[2]);
    return dunit(dcross(dsub(b, a), dsub(c, a)));
}
/// What was pulled through the skin all the same is put back on it: so thin a chain has little to stop it.
static void put_out(Line *l) {
    if (!l->skinned) return;
    for (size_t i = 0; i < l->all.n; i++) {
        size_t b = l->all.p[i]; PhBody *o = &AT(l->w.bodies, b); double r = l->thick; Near at;
        if (l->loaded && b == l->load) { r = 0.; for (size_t s = 0; s < o->shapes->n; s++) { D3 d = dsub(o->shapes->p[s].hi, o->shapes->p[s].lo); r = most(r, least(least(d.c[0], d.c[1]), d.c[2]) / 2.); } }
        if (!bvh_nearest(&l->skin, thin(o->at.x), 0.05f, &at)) continue;
        D3 n = out_of(&l->skin, at.tri); double up = ddot(dsub(o->at.x, wide(at.at)), n);
        if (up >= r * 0.6 || up != up) continue;
        o->at.x = dmad(o->at.x, n, r - up);
        double v = ddot(o->v, n);
        if (v < 0.) o->v = dmad(o->v, n, -v);
    }
}
/// Left to hang in one pose.
static void calm(Mem *m, Line *l, double seconds) {
    World *w = &l->w; Reals was = {0};
    for (size_t b = 0; b < w->bodies.n; b++) { PhBody *o = &w->bodies.p[b]; PUSH(m, was, o->damp); o->damp = most(o->damp, 5.); o->v = o->w = D0; }
    size_t steps = place(seconds / w->dt);
    for (size_t i = 0; i < steps; i++) {
        phworld_step(w);
        put_out(l);
        bool still = i > 30;
        for (size_t k = 0; k < l->all.n && still; k++) still = dlen(w->bodies.p[l->all.p[k]].v) < 0.008;
        if (still) break;
    }
    for (size_t b = 0; b < was.n; b++) w->bodies.p[b].damp = was.p[b];
}
static D3 at_most(D3 v, double top) { double l = dlen(v); return l > top ? dmul(v, top / l) : v; }
/// One step, everything that holds it or that it meets sent on its way from one time to the next, in frames.
static void step(Line *l, const Path *way, double from, double to) {
    World *w = &l->w; double dt = w->dt;
    if (l->seen == NO_BONE) {
        for (int k = 0; k < 2; k++) { const Helds *all = k ? &l->limbs : &l->holds; for (size_t i = 0; i < all->n; i++) { DPose a = way_at(way, from, all->p[i].bone), b = way_at(way, to, all->p[i].bone); send(&w->bodies.p[all->p[i].body], &a, &b, dt); } }
        D3 own = dmul(dsub(way_at(way, to, l->body).x, way_at(way, from, l->body).x), 1. / dt);
        for (size_t i = 0; i < l->all.n; i++) { const PhBody *o = &w->bodies.p[l->all.p[i]]; PUSH(w->mem, w->force, (PhForce){l->all.p[i], dmul(dsub(o->v, own), -l->held * o->mass), D0}); }
        phworld_step(w);
        return;
    }
    // Seen from the chest, all that moves with it stands still, and what the chest does pulls the other way.
    double h = 0.5, per = (to - from) / dt, t = (from + to) / 2., k = per / h; DPose p[3];
    for (int i = 0; i < 3; i++) p[i] = way_at(way, t + ((double)i - 1.) * h, 0);
    // What a blow or a landing does to it in one frame would tear it through the skin.
    D3 gone = at_most(dmul(dadd(dsub(p[2].x, p[1].x), dsub(p[0].x, p[1].x)), k * k), 25.);
    D3 w0 = dmul(dq_log(dq_mul(p[1].q, dq_inv(p[0].q))), k), w1 = dmul(dq_log(dq_mul(p[2].q, dq_inv(p[1].q))), k); Dq own = dq_inv(p[1].q);
    D3 spin = dq_turn(own, at_most(dmul(dadd(w0, w1), 0.5), 7.)), a = dq_turn(own, at_most(dmul(dsub(w1, w0), k), 50.));
    w->gravity = dq_turn(own, dsub(DUP(-9.81), gone));
    for (size_t i = 0; i < l->all.n; i++) {
        const PhBody *o = &w->bodies.p[l->all.p[i]]; D3 r = o->at.x, pull = dadd(dadd(dcross(spin, dcross(spin, r)), dmul(dcross(spin, o->v), 2.)), dcross(a, r));
        PUSH(w->mem, w->force, (PhForce){l->all.p[i], dmul(dadd(pull, dmul(o->v, l->held)), -o->mass), D0});
    }
    phworld_step(w);
    put_out(l);
    // However it is thrown it stays on: each link so far at most from where it lay, those at the nape hardly, those in front as far as they
    // swing out when one bends down.
    double n = (double)l->each;
    for (size_t i = 0; i < l->all.n; i++) {
        size_t b = l->all.p[i]; PhBody *o = &w->bodies.p[b]; double front = l->loaded && b == l->load ? 1. : (1. + cos(TAU_ * ((double)i + 0.5) / n)) / 2., top = l->long_ * (0.06 + 0.36 * front);
        DPose lay = AT(l->lay, i); D3 d = dsub(o->at.x, lay.x), off = i < l->off.n ? l->off.p[i] : D0; double far = dlen(d), deep = ddot(d, off) + 0.05 * l->long_;
        // Nor does it go through the body to its other side, or over a shoulder.
        if (deep < 0.) {
            o->at.x = dmad(o->at.x, off, -deep);
            double v = ddot(o->v, off);
            if (v < 0.) o->v = dmad(o->v, off, -v);
            continue;
        }
        if (!isfinite(far)) { o->at = lay; o->v = o->w = D0; continue; }
        if (far > top) {
            D3 u = dmul(d, 1. / far);
            o->at.x = dmad(lay.x, u, top);
            double v = ddot(o->v, u);
            if (v > 0.) o->v = dmad(o->v, u, -v);
        }
    }
}

/// One strand's faces where its `n` bones stand, `step` apart: its links each on the bone it is of, a rope bent as they are. `off`: the first
/// bone's number.
static PhDress dressed(Mem *m, const RLinks *of, const PhAsset *link, size_t links, double one, const DPose *bones, size_t n, double step, size_t off) {
    PhDress o = {.built = link}; const Mesh *mesh = link->mesh; double last = (double)n - 1.;
    if (of->is == LINKS_ROPE) {
        // Laid straight, then bent, each point by the two nearest.
        Figure flat = {.name = "", .mesh = *mesh}; Pose to = {0}; Shares by = {0};
        for (size_t v = 0; v < mesh->at.n; v++) {
            double d = within(-(double)mesh->at.p[v].c[2] / step - 0.5, 0., last), k = least(floor(d), last), u = d - trunc(d);
            u = u * u * (3. - 2. * u);
            by.n = 0;
            if (k < (double)n) PUSH(m, by, (Share){(uint16_t)k, (float)(1. - u)});
            if (k + 1. < (double)n) PUSH(m, by, (Share){(uint16_t)(k + 1.), (float)u});
            PUSH(m, flat.skin, rig_hang_on(by, 4));
        }
        for (size_t k = 0; k < n; k++) { PUSH(m, flat.joints, (Joint){"", NO_BONE, {v3(0.f, 0.f, (float)(-step * (double)k)), STILL, v3(1.f, 1.f, 1.f)}}); PUSH(m, to, flop_trs(bones[k].x, bones[k].q)); }
        o.mesh = rig_posed_mesh(m, &flat, to, (Floats){0}, 1);
        for (size_t v = 0; v < flat.skin.n; v++) PUSH(m, o.hangs, phys_shifted(flat.skin.p[v], off));
        return o;
    }
    Box3 box; D3 c = D0; bool quarter = of->is == LINKS_RING;
    if (mesh_box(mesh, &box)) c = dmul(dadd(wide(box.lo), wide(box.hi)), -0.5); else c = dmul(D0, -0.5);
    for (size_t i = 0; i < links; i++) {
        double d = ((double)i + 0.5) * one; size_t k = place(d / step);
        if (k > n - 1) k = n - 1;
        DPose turned = {DUP((double)k * step - d), quarter && i % 2 ? dq_exp(DUP(PI_ / 2.)) : DQ_STILL}, moved = {d3(quarter ? c.c[0] : 0., quarter ? c.c[1] : 0., c.c[2]), DQ_STILL};
        turned = dpose_then(&bones[k], &turned);
        turned = dpose_then(&turned, &moved);
        Mesh piece = mesh_copy(m, mesh); Xf xf = dpose_xf(&turned);
        mesh_move(m, &piece, &xf);
        for (size_t v = 0; v < piece.at.n; v++) PUSH(m, o.hangs, rig_whole(off + k));
        mesh_add(m, &o.mesh, &piece);
    }
    return o;
}
bool phys_between(Mem *m, const RLinks *of, const PhAsset *link, D3 a, D3 b, double long_, PhSlung *out, const char **why) {
    double one = pitch(of, link, long_), many = most(round(long_ / one), 1.);
    *out = (PhSlung){0};
    if (many > 600.) { *why = rig_words(m, "a rope() of %s links of %.1f mm: longer links, or thick= for a rope", solid_real(m, many), one * 1e3); return false; }
    size_t links = place(many), n = links < 14 ? links : 14; DPoses bones = {0};
    one = long_ / (double)links;
    out->step = long_ / (double)n;
    Stretch s = stretch(m, of, link, links, n, out->step); D3s p = slung(m, a, b, n, out->step, 0.);
    for (size_t i = 0; i < n; i++) { PhBody k = segment(m, &s, "link", AT(p, i), AT(p, i + 1)); PUSH(m, out->bodies, k); PUSH(m, bones, phys_top(&k.at, out->step)); }
    out->look = dressed(m, of, link, links, one, bones.p, n, out->step, 0);
    return true;
}

// ---- one thing that hangs, made ready: its bodies at rest and its links
typedef struct { Mem mem; Asked ask; Line line; DPoses rest; PhDresses look; bool is; PhWrong wrong; } Ready;
typedef struct { Mem *m; const Figure *f; Pose rest; DPoses stands; Limbs flesh; Words plains; const PhShop *shop; RHungs hung; Ready *all; struct Swing *moves; } Job1;
static void refuse(Mem *m, Ready *r, const char *why, const char *fix) { phys_wrong(&r->wrong, r->ask.h->span, rig_words(m, "%s: %s", r->ask.name, why), fix); }
static const PhAsset *asset(const Job1 *j, Ready *r, Text name) {
    const char *n = plain_text(j->m, name); const PhAsset *a = j->shop->built ? j->shop->built(j->shop->of, n) : NULL;
    if (!a) refuse(j->m, r, rig_words(j->m, "no asset %s in the recipe", rig_quoted(j->m, n)), "give it an asset that ends with .done()");
    return a;
}
/// What is asked of the engine and the figure, on one thread.
static bool asked(const Job1 *j, Ready *r, const RHung *h) {
    Mem *m = j->m; Asked *q = &r->ask; const char *why = NULL;
    *q = (Asked){.h = h, .name = plain_text(m, h->name), .made = phys_made(m, &h->made), .two = h->to != NULL};
    if (h->load.is && !(q->load = asset(j, r, h->load.v))) return false;
    if (!spot(m, j->f, j->rest, &h->at, "at", j->shop, &q->bone, &q->at, &why) || (q->two && !spot(m, j->f, j->rest, h->to, "to", j->shop, &q->bone_to, &q->to, &why))) {
        refuse(m, r, why, "a bone of the figure, or one with an offset: \"hand_l+0,0,-0.05\"");
        return false;
    }
    Box3 box; double far = q->two ? dlen(dsub(q->to, q->at)) : 0.; q->tall = most(mesh_box(&j->f->mesh, &box) ? (double)(box.hi.c[2] - box.lo.c[2]) : 1.8, 0.05);
    double long_ = h->long_.is ? h->long_.v : h->worn ? q->tall * 0.33 : q->two ? most(far * 1.2, 0.02) : q->tall * 0.22;
    if (h->of.is == LINKS_ASSET && !(q->link = asset(j, r, h->of.asset))) return false;
    q->one = pitch(&h->of, q->link, long_);
    double links = most(round(long_ / q->one), 1.);
    if (links > 600.) { refuse(m, r, rig_words(m, "%s links of %.1f mm", solid_real(m, links), q->one * 1e3), "longer links (link=.02) or a rope (rope=.004)"); return false; }
    q->links = place(links);
    // A rope is as long as was asked; links as many as come nearest.
    if (h->of.is == LINKS_ROPE) q->one = long_ / (double)q->links;
    long_ = q->one * (double)q->links;
    LinkTube tube;
    if (!q->link && phys_link(m, &h->of, long_, &tube)) {
        r->wrong = (PhWrong){h->span, "a chain's links cannot be made here", NULL};
        q->link = j->shop->link ? j->shop->link(j->shop->of, h, &tube, &r->wrong) : NULL;
        if (!q->link) return false;
    }
    if (h->worn) {
        double neck = q->tall * 0.033;
        for (size_t i = 0; i < j->flesh.n; i++) if (starts(j->flesh.p[i].plain, "neck")) { neck = most(j->flesh.p[i].shape.r, q->tall * 0.025); break; }
        if (long_ < neck * TAU_ * 1.12) { refuse(m, r, rig_words(m, "%.0f cm does not go round this neck", long_ * 100.), rig_words(m, "long=%.2f", neck * 8.5)); return false; }
    }
    return true;
}
static void ready(void *of, size_t from, size_t to) {
    const Job1 *j = of;
    for (size_t i = from; i < to; i++) {
        Ready *r = &j->all[i]; Mem *m = &r->mem; Line *l = &r->line; const char *why = NULL;
        r->is = line_new(m, &r->ask, j->f, &j->stands, &j->flesh, &j->plains, l, &why);
        if (!r->is) { refuse(m, r, why, "see art_spec(\"physics\")"); continue; }
        calm(m, l, 2.5);
        for (size_t k = 0; k < l->all.n; k++) PUSH(m, l->lay, l->w.bodies.p[l->all.p[k]].at);
        if (l->skinned) for (size_t k = 0; k < l->lay.n; k++) { Near at; PUSH(m, l->off, bvh_nearest(&l->skin, thin(l->lay.p[k].x), 1.f, &at) ? out_of(&l->skin, at.tri) : D0); }
        // ---- its links where they hang, each on the bone it is of
        DPose see = l->seen == NO_BONE ? DPOSE_HERE : AT(j->stands, l->seen); DPoses bones = now(m, l);
        for (size_t k = 0; k < bones.n; k++) PUSH(m, r->rest, dpose_then(&see, &bones.p[k]));
        for (size_t s = 0; s < l->strands; s++) PUSH(m, r->look, dressed(m, &r->ask.h->of, r->ask.link, r->ask.links, r->ask.one, &AT(r->rest, s * l->each), l->each, l->step, s * l->each));
        if (r->ask.load) {
            PhDress d = {mesh_copy(m, r->ask.load->mesh), {0}, r->ask.load}; Xf xf = dpose_xf(&r->rest.p[r->rest.n - 1]);
            mesh_move(m, &d.mesh, &xf);
            for (size_t v = 0; v < d.mesh.at.n; v++) PUSH(m, d.hangs, rig_whole(bones.n - 1));
            PUSH(m, r->look, d);
        }
    }
}

// ---- its bones through one clip, in the figure's space
typedef struct Swing { DPosesList poses; double closes; Mem mem; } Swing;
/// How far from hanging what is carried flies up at most, against where it is held, in degrees, and in which frame.
static double flies(Mem *m, const Ready *r, const Figure *f, const Clip *c, const DPosesList *poses, size_t *when) {
    const Line *l = &r->line; const Held *hold = &AT(l->holds, 0); size_t holder = AT(l->bones, hold->bone); double high = 0.;
    *when = 0;
    for (size_t i = 0; i < poses->n && i < c->frames.n; i++) {
        DPoses g = flop_poses(m, &f->joints, c->frames.p[i]); const DPoses *p = &poses->p[i];
        D3 d = dsub(AT(*p, p->n - 1).x, dpose_point(&AT(g, holder), hold->at)); double up = in_degrees(acos(within(-d.c[2] / most(dlen(d), 1e-9), -1., 1.)));
        if (up > high) { high = up; *when = i; }
    }
    return high;
}
static DPosesList frames(Mem *m, Line *l, const Path *way, int64_t from, size_t count, size_t every) {
    DPosesList out = {0}; int64_t last = (int64_t)way->frames.n - 1;
    // Where it is is said from the start of its own lap.
    DPose lap = laps(way, way->looped ? from / last : 0), base = dpose_undo(&lap);
    for (size_t i = 0; i < count; i++) {
        double f0 = (double)from + (double)i; DPoses p = now(m, l);
        if (l->seen == NO_BONE) for (size_t k = 0; k < p.n; k++) p.p[k] = dpose_then(&base, &p.p[k]);
        PUSH(m, out, p);
        if (i + 1 < count) for (size_t s = 0; s < every; s++) step(l, way, f0 + (double)s / (double)every, f0 + (double)(s + 1) / (double)every);
    }
    return out;
}
/// With the sway of what is carried `held` back so much, where the clip goes round. `closes`: how far from closing a loop was.
static DPosesList swung(Mem *m, const Ready *r, const Figure *f, const Clip *c, const DPoses *rest, double held, double *closes) {
    Line own = r->line, *l = &own; Path way = way_new(m, f, c, &l->bones); size_t n = way.frames.n, every = place(most(ceil(120. / (double)c->fps), 1.)); World *w = &l->w;
    const Stage *stage = stage_of(c);
    l->w = phworld_copy(m, &r->line.w);
    w->dt = 1. / ((double)c->fps * (double)every);
    if (l->seen == NO_BONE) {
        // A flail drags on the floor, and what a body falls over is there for its chains too.
        w->has_floor = stage->floored; w->floor = (double)stage->floor; w->floor_friction = 0.5; w->floor_bounce = 0.05;
        for (size_t i = 0; i < stage->things.n; i++) { PhGround *g = FRESH(m, PhGround); *g = terrain_new(m, phys_soup(m, &stage->things.p[i]->mesh, NULL)); PUSH(m, w->ground, (PhLand){g, 0.5, 0.05}); }
        // Carried to where the clip has what holds it, then left to hang there.
        DPose first = way_at(&way, 0., 0), was = AT(*rest, l->bones.p[0]); D3 hold = l->holds.p[0].at;
        // Round with the body, not with the hand.
        DPoses g = flop_poses(m, &f->joints, c->frames.p[0]); Dq root = AT(g, 0).q, spin = dq_exp(DUP(dq_log(dq_mul(root, dq_inv(AT(*rest, 0).q))).c[2]));
        D3 from = dpose_point(&was, hold), to = dpose_point(&first, hold);
        for (size_t i = 0; i < l->all.n; i++) { PhBody *o = &w->bodies.p[l->all.p[i]]; o->at = (DPose){dadd(to, dq_turn(spin, dsub(o->at.x, from))), dq_mul(spin, o->at.q)}; }
        for (int k = 0; k < 2; k++) { const Helds *all = k ? &l->limbs : &l->holds; for (size_t i = 0; i < all->n; i++) w->bodies.p[all->p[i].body].at = way_at(&way, 0., all->p[i].bone); }
        calm(m, l, way.looped ? 0.6 : 2.);
    }
    DPosesList out;
    *closes = 0.;
    if (!way.looped) out = frames(m, l, &way, 0, n, every);
    else {
        l->held *= held;
        // Round and round until a lap ends as it began, then the last bit led into the lap before's.
        size_t one = n - 1; double few = most(ceil(1.5 * (double)c->fps / (double)one), 2.), many = within(ceil((l->seen != NO_BONE ? 3.5 : 6.) * (double)c->fps / (double)one), few, 60.); DPosesList last = {0};
        for (size_t lap = 0; ; lap++) {
            out = frames(m, l, &way, (int64_t)(lap * one), n, every);
            *closes = 0.;
            for (size_t k = 0; k < out.p[0].n; k++) *closes = most(*closes, dlen(dsub(out.p[0].p[k].x, out.p[one].p[k].x)));
            if (last.n && (((double)lap + 1. >= few && *closes < 0.004) || (double)lap + 1. >= many)) break;
            last = out;
        }
        double over_ = most((double)one * 0.45, 1.);
        for (size_t i = 0; i < out.n; i++) {
            double k = smooth(((double)i - ((double)one - over_)) / over_);
            for (size_t b = 0; b < out.p[i].n; b++) out.p[i].p[b] = dpose_mix(&out.p[i].p[b], &last.p[i].p[b], k);
        }
    }
    if (l->seen != NO_BONE) for (size_t i = 0; i < out.n; i++) {
        DPose see = way_frame(&way, (int64_t)i, 0);
        for (size_t b = 0; b < out.p[i].n; b++) {
            DPose *p = &out.p[i].p[b];
            *p = dpose_then(&see, p);
            // Under one who lies on it, it lies on the floor and not in it.
            if (stage->floored) p->x.c[2] = most(p->x.c[2], (double)stage->floor + l->thick);
        }
    }
    if (way.looped && out.n) { DPoses end = {0}; for (size_t b = 0; b < out.p[0].n; b++) PUSH(m, end, dpose_then(&way.lap, &out.p[0].p[b])); out.p[out.n - 1] = end; }
    return out;
}
static void swing(void *of, size_t from, size_t to) {
    const Job1 *j = of; size_t clips = j->f->clips.n;
    for (size_t i = from; i < to; i++) {
        const Ready *r = &j->all[i / clips]; const Clip *c = &j->f->clips.p[i % clips]; Swing *o = &j->moves[i]; Mem *m = &o->mem;
        o->poses = swung(m, r, j->f, c, &j->stands, 1.4, &o->closes);
        if (!c->looped || !r->line.loaded || r->line.seen != NO_BONE || r->line.strands > 1) continue;
        // Swung by an arm in step with its own sway, a load goes higher with each lap, till it would fly over the hand: who walks with one
        // stills it.
        size_t when; double high = flies(m, r, j->f, c, &o->poses, &when);
        static const double HELD[] = {2.2, 3.4};
        for (int k = 0; k < 2 && high > FLIES; k++) {
            double closes; DPosesList calmer = swung(m, r, j->f, c, &j->stands, HELD[k], &closes); double up = flies(m, r, j->f, c, &calmer, &when);
            if (up < high) { high = up; o->poses = calmer; o->closes = closes; }
        }
    }
}

/// Each hangs on the one above it, a load on its first strand; what lies on a chest all on the chest: NO_BONE for what holds it.
static size_t on_which(const Ready *r, size_t i) {
    const Line *l = &r->line; size_t n = l->each; bool seen = l->seen != NO_BONE;
    if (seen && i < n) return NO_BONE;
    if (i == n * l->strands) return seen ? 0 : r->ask.two ? n / 2 : n - 1;
    return i % n ? i - 1 : NO_BONE;
}
static DPose local(const Ready *r, size_t holder, size_t i, const DPoses *all, const DPoses *up) {
    size_t p = on_which(r, i); DPose back = dpose_undo(p == NO_BONE ? &AT(*up, holder) : &AT(*all, p));
    return dpose_then(&back, &AT(*all, i));
}
static float tenth(double x) { return (float)(round(x * 1e4) / 10.); }
static void hung_on(Mem *m, const Job1 *j, const Ready *r, const Swing *moves, PhHanged *out) {
    const Figure *f = j->f; const Line *l = &r->line; const RHung *h = r->ask.h; const char *name = r->ask.name;
    size_t at = out->joints.n, first = f->joints.n, n = l->each, many = r->rest.n, holder = l->seen != NO_BONE ? l->bones.p[0] : AT(l->bones, AT(l->holds, 0).bone); Words names = {0}; DPoses still = {0};
    for (size_t i = 0; i < many; i++) {
        PUSH(m, names, i == n * l->strands ? rig_words(m, "%s_load", name) : l->strands > 1 ? rig_words(m, "%s_%c%02zu", name, (int)('a' + i / n), i % n + 1) : rig_words(m, "%s_%02zu", name, i + 1));
        PUSH(m, still, local(r, holder, i, &r->rest, &j->stands));
        size_t p = on_which(r, i);
        PUSH(m, out->joints, (Joint){names.p[i], p == NO_BONE ? holder : first + at + p, flop_trs(still.p[i].x, still.p[i].q)});
    }
    // Held at one end, a link is never farther from the next than it is long.
    bool exact = l->strands == 1 && !r->ask.two && l->seen == NO_BONE; double far = 0., off = 0.;
    DPose undo = dpose_undo(&AT(j->stands, holder)), end = dpose_then(&undo, &AT(r->rest, many - 1));
    for (size_t c = 0; c < f->clips.n; c++) {
        const Clip *clip = &f->clips.p[c]; const DPosesList *poses = &moves[c].poses; Mem own; mem_open(&own);
        off = most(off, moves[c].closes);
        // How far from hanging what it carries flies up, against where it is held.
        if (l->loaded && !h->worn && !r->ask.two) {
            size_t when; double up = flies(&own, r, f, clip, poses, &when);
            if (clip->looped && up > 80.) PUSH(m, out->notes.p[c], rig_words(m, "%s flies up to %.0f degrees from hanging, at %.2f s", name, up, (double)when / (double)clip->fps));
        }
        for (size_t i = 0; i < clip->frames.n && i < poses->n; i++) {
            DPoses up = flop_poses(&own, &f->joints, clip->frames.p[i]); const DPoses *all = &poses->p[i];
            for (size_t k = 0; k < still.n; k++) {
                DPose p = local(r, holder, k, all, &up);
                if (exact) p.x = still.p[k].x;
                PUSH(m, out->clips.p[c].p[i], flop_trs(p.x, p.q));
            }
            far = most(far, dlen(dsub(AT(*all, all->n - 1).x, dpose_then(&AT(up, holder), &end).x)));
        }
        mem_close(&own);
    }
    const char *mat = plain_text(m, h->mat);
    for (size_t s = 0; s < l->strands; s++) {
        Words bones = {0}; struct Chain *k = FRESH(m, struct Chain);
        for (size_t i = 0; i < n; i++) PUSH(m, bones, names.p[s * n + i]);
        if (!s && l->loaded) PUSH(m, bones, names.p[names.n - 1]);
        *k = (struct Chain){mat, f->joints.p[holder].name, h->of.is == LINKS_ROPE ? (float)h->of.rope : h->of.is == LINKS_RING ? (float)(h->of.ring * 0.35) : 0.01f};
        PUSH(m, out->chains, (ChainOf){bones, k});
    }
    for (size_t i = 0; i < r->look.n; i++) {
        PhDress d = {mesh_copy(m, &r->look.p[i].mesh), {0}, r->look.p[i].built};
        for (size_t v = 0; v < r->look.p[i].hangs.n; v++) PUSH(m, d.hangs, phys_shifted(r->look.p[i].hangs.p[v], at));
        PUSH(m, out->looks, d);
    }
    PUSH(m, out->said, (struct Swung){.of = rig_words(m, "%s, %zu links", name, r->ask.links * l->strands), .bones = many, .swings_mm = tenth(far), .loop_mm = tenth(off)});
}
bool phys_hanged(Mem *m, const Figure *f, const Figure *flesh, RHungs hung, const PhShop *shop, unsigned threads, PhHanged *out, PhWrong *w) {
    Mem own_, *own = &own_; mem_open(own);
    LIST(Ready, Readies); LIST(Swing, Swings);
    Readies all = {0}; Swings moves = {0}; bool is = true;
    *out = (PhHanged){0};
    Job1 j = {.m = own, .f = f, .rest = rig_stands(own, f), .stands = flop_poses(own, &f->joints, rig_rest(own, f)), .flesh = flop_limbs(own, flesh), .plains = moved_plains(own, f), .shop = shop, .hung = hung};
    SIZED(own, all, hung.n);
    for (size_t i = 0; i < hung.n; i++) { all.p[i] = (Ready){0}; mem_open(&all.p[i].mem); }
    j.all = all.p;
    for (size_t i = 0; i < hung.n && is; i++) if (!asked(&j, &all.p[i], &hung.p[i])) { is = false; *w = all.p[i].wrong; }
    if (is) share(hung.n, 1, threads, ready, &j);
    for (size_t i = 0; i < hung.n && is; i++) if (!all.p[i].is) { is = false; *w = all.p[i].wrong; }
    if (is) {
        SIZED(own, moves, hung.n * f->clips.n);
        for (size_t i = 0; i < moves.n; i++) { moves.p[i] = (Swing){0}; mem_open(&moves.p[i].mem); }
        j.moves = moves.p;
        share(moves.n, 1, threads, swing, &j);
        SIZED(m, out->clips, f->clips.n); SIZED(m, out->notes, f->clips.n);
        for (size_t c = 0; c < f->clips.n; c++) { out->notes.p[c] = (Words){0}; out->clips.p[c] = (Poses){0}; for (size_t i = 0; i < f->clips.p[c].frames.n; i++) PUSH(m, out->clips.p[c], (Pose){0}); }
        for (size_t i = 0; i < hung.n; i++) hung_on(m, &j, &all.p[i], &moves.p[i * f->clips.n], out);
    }
    if (!is) { w->why = rig_words(m, "%s", w->why ? w->why : ""); if (w->fix) w->fix = rig_words(m, "%s", w->fix); }
    for (size_t i = 0; i < moves.n; i++) mem_close(&moves.p[i].mem);
    for (size_t i = 0; i < hung.n; i++) mem_close(&all.p[i].mem);
    mem_close(own);
    return is;
}
void phys_onto(Mem *m, const PhHanged *h, Figure *f, const PhShop *shop) {
    size_t first = f->joints.n;
    OWNED(m, f->joints); OWNED(m, f->skin); OWNED(m, f->mats); OWNED(m, f->parts); OWNED(m, f->named); OWNED(m, f->chains); OWNED(m, f->swung); OWNED(m, f->clips); OWNED(m, f->look.materials);
    f->mesh = mesh_copy(m, &f->mesh);
    for (size_t i = 0; i < h->joints.n; i++) PUSH(m, f->joints, h->joints.p[i]);
    for (size_t c = 0; c < f->clips.n && c < h->clips.n; c++) {
        Clip *k = &f->clips.p[c];
        if (h->notes.p[c].n) {
            PhSaid *said = FRESH(m, PhSaid); struct Baked *b = FRESH(m, struct Baked);
            *said = phys_said(k); *b = k->physics ? *k->physics : (struct Baked){0};
            OWNED(m, said->notes);
            for (size_t i = 0; i < h->notes.p[c].n; i++) PUSH(m, said->notes, h->notes.p[c].p[i]);
            b->more = said;
            k->physics = b;
        }
        OWNED(m, k->frames);
        for (size_t i = 0; i < k->frames.n && i < h->clips.p[c].n; i++) { OWNED(m, k->frames.p[i]); for (size_t b = 0; b < h->clips.p[c].p[i].n; b++) PUSH(m, k->frames.p[i], h->clips.p[c].p[i].p[b]); }
    }
    for (size_t i = 0; i < h->looks.n; i++) {
        const PhDress *l = &h->looks.p[i]; Hangs hangs = {0};
        for (size_t v = 0; v < l->hangs.n; v++) PUSH(m, hangs, phys_shifted(l->hangs.p[v], first));
        phys_put_on(m, f, mesh_copy(m, &l->mesh), l->built, hangs, shop);
    }
    for (size_t i = 0; i < h->chains.n; i++) PUSH(m, f->chains, h->chains.p[i]);
    for (size_t i = 0; i < h->said.n; i++) PUSH(m, f->swung, h->said.p[i]);
}
