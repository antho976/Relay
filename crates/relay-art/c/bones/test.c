// Bones for bodies nobody planned, by themselves with no recipe round them, for the checkers:
//   test found <threads>  bodies of tubes whose joints are known: every limb is found, by its name, its joints near where they are, both sides alike; what
//                         holds each point is whole and of the right limb; every joint bent, and nothing tears; all of it in one number
//   test given            joints of the maker's own, kept by name, place and what hangs on what; those that are none, refused
//   test wrong <threads>  a wart, a sleeve and two bars held as they should be, and each way to hold them wrong told
//   test said             places, numbers, limbs left out and roots as a recipe says them, and what is wrong with them told
//   test bad <n>          n bodies of any triangles at all, open, flat, crossed, tiny, far off or no numbers: bones that hang together, or a reason
// run: found 3
// run: said
// run: given
// run: wrong 3
// run: bad 60
// threads: found 8
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "bones/bones.h"

static uint64_t sum = 14695981039346656037u;
static size_t made, amiss;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
#define SAY(...) do { printf("%s: ", what); printf(__VA_ARGS__); printf("\n"); amiss++; } while (0)

// ---- bodies
/// A closed tube through some places, so thick at each.
static void tube(Mem *m, Mesh *o, size_t n, const V3 *at, const float *wide) {
    enum { ROUND = 12, STEPS = 6 };
    const uint32_t first = (uint32_t)o->at.n; size_t rings = 0;
    if (!o->from.n) PUSH(m, o->from, 0);
    V3 side = unit(cross(sub(at[1], at[0]), v3(0.31f, 0.87f, 0.4f)));
    for (size_t i = 0; i + 1 < n; i++) for (int s = 0; s < STEPS + (i + 2 == n); s++) {
        const float t = (float)s / (float)STEPS; const V3 p = lerp(at[i], at[i + 1], t), way = unit(sub(at[i + 1], at[i])); const float w = wide[i] + (wide[i + 1] - wide[i]) * t;
        side = unit(sub(side, mul(way, dot(side, way)))); const V3 up = cross(way, side);
        for (int k = 0; k < ROUND; k++) { const float a = 6.2831853f * (float)k / (float)ROUND; PUSH(m, o->at, add(p, add(mul(side, w * cosf(a)), mul(up, w * sinf(a))))); }
        rings++;
    }
    for (size_t r = 0; r + 1 < rings; r++) for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t a = first + (uint32_t)r * ROUND + k, b = first + (uint32_t)r * ROUND + (k + 1) % ROUND;
        PUSH(m, o->corners, a); PUSH(m, o->corners, b); PUSH(m, o->corners, b + ROUND); PUSH(m, o->corners, a + ROUND); PUSH(m, o->from, (uint32_t)o->corners.n);
    }
    for (uint32_t k = 0; k < ROUND; k++) PUSH(m, o->corners, first + ROUND - 1 - k);
    PUSH(m, o->from, (uint32_t)o->corners.n);
    for (uint32_t k = 0; k < ROUND; k++) PUSH(m, o->corners, first + (uint32_t)(rings - 1) * ROUND + k);
    PUSH(m, o->from, (uint32_t)o->corners.n);
}
#define TUBE(o, wide, ...) do { const V3 at_[] = {__VA_ARGS__}; float w_[8]; for (size_t i_ = 0; i_ < 8; i_++) w_[i_] = wide; tube(m, o, sizeof at_ / sizeof *at_, at_, w_); } while (0)
static void both(Mem *m, Mesh *o, float wide, V3 a, V3 b, V3 c) { TUBE(o, wide, a, b, c); TUBE(o, wide, v3(-a.c[0], a.c[1], a.c[2]), v3(-b.c[0], b.c[1], b.c[2]), v3(-c.c[0], c.c[1], c.c[2])); }
/// On four legs with a neck and a tail: the knees are at (.16, -+.33, .33).
static Mesh beast(Mem *m) {
    Mesh o = {0};
    TUBE(&o, 0.14f, v3(0.f, 0.42f, 0.7f), v3(0.f, -0.42f, 0.7f));
    both(m, &o, 0.05f, v3(0.09f, -0.33f, 0.68f), v3(0.16f, -0.4f, 0.33f), v3(0.13f, -0.3f, 0.f));
    both(m, &o, 0.05f, v3(0.09f, 0.33f, 0.68f), v3(0.16f, 0.26f, 0.33f), v3(0.13f, 0.38f, 0.f));
    TUBE(&o, 0.06f, v3(0.f, -0.36f, 0.72f), v3(0.f, -0.55f, 1.05f), v3(0.f, -0.85f, 1.05f));
    TUBE(&o, 0.03f, v3(0.f, 0.38f, 0.75f), v3(0.f, 0.7f, 0.8f), v3(0.f, 0.95f, 0.5f));
    return o;
}
/// Upright, with arms that hang down and touch the hips: they begin at the shoulders all the same.
static Mesh upright(Mem *m) {
    Mesh o = {0};
    TUBE(&o, 0.14f, v3(0.f, 0.f, 0.8f), v3(0.f, 0.f, 1.42f));
    both(m, &o, 0.07f, v3(0.08f, 0.f, 0.85f), v3(0.1f, -0.03f, 0.45f), v3(0.1f, 0.f, 0.f));
    both(m, &o, 0.045f, v3(0.1f, 0.f, 1.36f), v3(0.26f, 0.03f, 1.1f), v3(0.21f, 0.f, 0.82f));
    TUBE(&o, 0.09f, v3(0.f, 0.f, 1.38f), v3(0.f, 0.f, 1.75f));
    return o;
}
/// A pot with a handle that goes round from one side to the other.
static Mesh pot(Mem *m) {
    Mesh o = {0};
    TUBE(&o, 0.2f, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 0.3f));
    TUBE(&o, 0.02f, v3(-0.17f, 0.f, 0.25f), v3(-0.16f, 0.f, 0.5f), v3(0.f, 0.f, 0.62f), v3(0.16f, 0.f, 0.5f), v3(0.17f, 0.f, 0.25f));
    return o;
}

// ---- what is asked of all of them
static size_t limbs(const BonesFound *b, const char *kind) { size_t n = 0; for (size_t i = 1; i < b->rows.n; i++) n += !strncmp(b->rows.p[i].name, kind, strlen(kind)); return n; }
static float nearest_joint(Mem *m, const BonesFound *b, V3 p) {
    const Figure f = {.joints = b->joints}; const Pose g = rig_stands(m, &f); float o = FLT_MAX;
    for (size_t j = 1; j < g.n; j++) o = leastf(o, len(sub(g.p[j].t, p)));
    return o;
}
static void sound(const char *what, const BonesFound *b, const Mesh *mesh, Hangs h) {
    for (size_t j = 0; j < b->joints.n; j++) {
        const Joint *x = &b->joints.p[j];
        if (j ? x->parent >= j : x->parent != NO_BONE) SAY("%s hangs on none before it", x->name);
        for (size_t k = 0; k < j; k++) if (!strcmp(b->joints.p[k].name, x->name)) SAY("two bones %s", x->name);
        for (int k = 0; k < 3; k++) if (!isfinite(x->rest.t.c[k])) SAY("%s is nowhere", x->name);
        put(&x->rest.t, sizeof x->rest.t); put(x->name, strlen(x->name));
    }
    if (h.n != mesh->at.n) SAY("%zu points held of %zu", h.n, mesh->at.n);
    for (size_t v = 0; v < h.n; v++) {
        float all = 0.f; size_t n = 0;
        for (int k = 0; k < HANGS; k++) { const Share *s = &h.p[v].c[k]; all += s->by; n += s->by > 0.f; if (s->by > 0.f && s->bone >= b->joints.n) SAY("a point is held by no bone"); if (!(s->by >= 0.f)) SAY("a point is held by less than nothing"); }
        if (fabsf(all - 1.f) > 1e-4f || n > 4) { SAY("point %zu is held by %zu bones, %.4f in all", v, n, (double)all); break; }
    }
    put(h.p, h.n * sizeof *h.p);
    made++;
}
static bool find(const char *what, Mem *m, const Mesh *mesh, const BonesAsk *ask, unsigned threads, BonesFound *b, Hangs *h) {
    const char *why = NULL;
    if (!bones_find(m, mesh, ask, threads, b, &why)) { SAY("%s", why ? why : "no reason"); return false; }
    *h = bones_hold(m, b, mesh, (Flags){0}, threads);
    sound(what, b, mesh, *h);
    return true;
}
static BonesBent bend(Mem *m, const BonesFound *b, const Mesh *mesh, Hangs h, unsigned threads) { const Figure f = {.name = "SK_Test", .joints = b->joints, .mesh = mesh_triangulate(m, mesh), .skin = h}; return bones_bend(m, &f, 60.f, threads); }
static const char *const KINDS[] = {"off", "drawn", "through", "thin", "folded", "rolled"};
static void bent(const char *what, Mem *m, const BonesFound *b, const Mesh *mesh, Hangs h, unsigned threads) {
    const BonesBent t = bend(m, b, mesh, h, threads);
    if (t.clip.frames.n != t.of.n + 1 || !t.of.n) SAY("%zu joints in %zu frames", t.of.n, t.clip.frames.n);
    for (size_t i = 0; i < t.of.n; i++) { const BonesBend *x = &t.of.p[i]; for (size_t k = 0; k < x->faults.n; k++) SAY("%s bent: %s, %.3f, on %.4f", b->joints.p[x->joint].name, KINDS[x->faults.p[k].kind], (double)x->faults.p[k].much, (double)x->faults.p[k].area); put(&x->stretch, sizeof x->stretch); put(&x->room, sizeof x->room); }
}
/// Whether something of that kind is told of any joint.
static bool told_of(const BonesBent *t, BonesAmiss kind) { for (size_t i = 0; i < t->of.n; i++) for (size_t k = 0; k < t->of.p[i].faults.n; k++) if (t->of.p[i].faults.p[k].kind == kind) return true; return false; }
static void found(unsigned threads) {
    const BonesAsk plain = {0}; Mem own, *m = &own; BonesFound b; Hangs h; const char *what = "beast";
    mem_open(m);
    Mesh x = beast(m);
    if (find(what, m, &x, &plain, threads, &b, &h)) {
        if (limbs(&b, "leg") != 4 || limbs(&b, "head") != 1 || limbs(&b, "tail") != 1 || b.rows.n != 7) SAY("%zu legs, %zu heads, %zu tails of %zu limbs", limbs(&b, "leg"), limbs(&b, "head"), limbs(&b, "tail"), b.rows.n - 1);
        const V3 knees[] = {{{0.16f, -0.4f, 0.33f}}, {{-0.16f, -0.4f, 0.33f}}, {{0.16f, 0.26f, 0.33f}}, {{-0.16f, 0.26f, 0.33f}}};
        for (int k = 0; k < 4; k++) if (nearest_joint(m, &b, knees[k]) > 0.07f) SAY("knee %d is %.3f m off", k, (double)nearest_joint(m, &b, knees[k]));
        // What is far down a leg is that leg's.
        for (size_t v = 0; v < x.at.n; v++) if (x.at.p[v].c[2] < 0.4f && fabsf(x.at.p[v].c[0]) > 0.06f) for (int k = 0; k < HANGS; k++) if (h.p[v].c[k].by > 0.02f && strncmp(b.joints.p[h.p[v].c[k].bone].name, "leg", 3)) { SAY("a foot is held by %s", b.joints.p[h.p[v].c[k].bone].name); v = x.at.n - 1; break; }
        bent(what, m, &b, &x, h, threads);
    }
    what = "upright"; x = upright(m);
    if (find(what, m, &x, &plain, threads, &b, &h)) {
        if (limbs(&b, "leg") != 2 || limbs(&b, "arm") != 2) SAY("%zu legs and %zu arms", limbs(&b, "leg"), limbs(&b, "arm"));
        for (size_t i = 1; i < b.rows.n; i++) { const BonesRow *r = &b.rows.p[i]; if (!strncmp(r->name, "arm", 3) && r->at.p[0].c[2] < 1.15f) SAY("an arm begins at %.2f, not at the shoulder", (double)r->at.p[0].c[2]); }
        bent(what, m, &b, &x, h, threads);
    }
    what = "pot"; x = pot(m);
    if (find(what, m, &x, &plain, threads, &b, &h)) {
        if (limbs(&b, "arm") != 2) SAY("a handle of %zu halves", limbs(&b, "arm"));
        for (size_t i = 1; i < b.rows.n; i++) if (fabsf(b.rows.p[i].tip.c[0]) > 0.05f) SAY("half a handle ends at x %.2f", (double)b.rows.p[i].tip.c[0]);
    }
    what = "stiff"; x = beast(m); { const BonesAsk stiff = {.parts = true}; if (find(what, m, &x, &stiff, threads, &b, &h)) for (size_t v = 0; v < h.n; v++) if (h.p[v].c[0].by < 0.999f) { SAY("a stiff piece is held by two bones"); break; } }
    // Bigger, smaller and elsewhere it is the same body.
    what = "beast"; x = beast(m); if (find(what, m, &x, &plain, threads, &b, &h)) { const size_t n = b.joints.n; Mesh y = beast(m); for (size_t v = 0; v < y.at.n; v++) y.at.p[v] = mul(y.at.p[v], 16.f); if (find("large beast", m, &y, &plain, threads, &b, &h) && b.joints.n != n) SAY("%zu bones, and %zu when it is large", n, b.joints.n); }
    mem_close(m);
}

// ---- as said
static bool refused(const char *what, Mem *m, const Mesh *x, const BonesAsk *ask, const char *with) {
    BonesFound b; const char *why = NULL;
    if (bones_find(m, x, ask, 2, &b, &why)) { SAY("is taken"); return false; }
    if (!why || !strstr(why, with)) SAY("says %s", why ? why : "nothing");
    made++;
    return true;
}
static BonesSaid word(Mem *m, const char *name, size_t n, const V3 *at) { BonesSaid o = {.name = name}; for (size_t i = 0; i < n; i++) PUSH(m, o.at, at[i]); return o; }
static bool named(const BonesFound *b, const char *name) { for (size_t j = 0; j < b->joints.n; j++) if (!strcmp(b->joints.p[j].name, name)) return true; return false; }
static void said(void) {
    Mem own, *m = &own; BonesFound b; Hangs h; const char *what = "said";
    mem_open(m);
    const Mesh x = beast(m); const V3 knee[] = {{{0.16f, -0.4f, 0.36f}}}, horn[] = {{{0.f, -0.8f, 1.08f}}, {{0.f, -0.84f, 1.1f}}}, off[] = {{{3.f, 0.f, 0.f}}};
    BonesAsk ask = {0};
    PUSH(m, ask.said, word(m, "knee_l", 1, knee)); PUSH(m, ask.said, word(m, "horn", 2, horn)); PUSH(m, ask.drop, "tail"); PUSH(m, ask.many, ((BonesMany){"leg", 4})); PUSH(m, ask.many, ((BonesMany){"body", 2}));
    if (find(what, m, &x, &ask, 2, &b, &h)) {
        if (!named(&b, "knee_l") || !named(&b, "horn")) SAY("what was named is not there");
        if (nearest_joint(m, &b, knee[0]) > 0.005f) SAY("the knee is %.3f m from where it was said", (double)nearest_joint(m, &b, knee[0]));
        if (limbs(&b, "tail")) SAY("the tail is there still");
        if (!named(&b, "body_02") || named(&b, "body_03")) SAY("the body is not of 2");
    }
    what = "only"; ask = (BonesAsk){.only = true, .has_root = true, .root = v3(0.f, 0.f, 0.7f)}; PUSH(m, ask.said, word(m, "horn", 2, horn));
    if (find(what, m, &x, &ask, 2, &b, &h) && b.rows.n != 2) SAY("%zu limbs, one was said", b.rows.n - 1);
    // A lid that floats over its pot opens whole, and the pot stays.
    { Mesh pan = {0}; const V3 hinge[] = {{{0.f, 0.18f, 0.35f}}, {{0.f, -0.18f, 0.37f}}}; Mesh *o = &pan;
      TUBE(o, 0.2f, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 0.3f)); TUBE(o, 0.2f, v3(0.f, 0.f, 0.33f), v3(0.f, 0.f, 0.4f));
      what = "lid"; ask = (BonesAsk){0}; PUSH(m, ask.said, word(m, "lid", 2, hinge));
      if (find(what, m, &pan, &ask, 2, &b, &h) && b.rows.n != 2) { SAY("%zu limbs, one was said", b.rows.n - 1); for (size_t i = 1; i < b.rows.n; i++) for (size_t k = 0; k < b.rows.p[i].at.n; k++) printf("%s %.3f %.3f %.3f wide %.3f\n", b.rows.p[i].name, (double)b.rows.p[i].at.p[k].c[0], (double)b.rows.p[i].at.p[k].c[1], (double)b.rows.p[i].at.p[k].c[2], (double)b.rows.p[i].wide.p[k]); }
      for (size_t v = 0; v < h.n; v++) {
          // By the lid or what grows on it.
          float on = 0.f; for (int k = 0; k < HANGS; k++) { size_t q = h.p[v].c[k].bone; while (h.p[v].c[k].by > 0.f && q != NO_BONE && strcmp(b.joints.p[q].name, "lid")) q = b.joints.p[q].parent; if (h.p[v].c[k].by > 0.f && q != NO_BONE) on += h.p[v].c[k].by; }
          if (pan.at.p[v].c[2] > 0.31f ? on < 0.95f : on > 0.05f) { SAY("a point at (%.2f, %.2f, %.3f): %.2f of it goes with the lid", (double)pan.at.p[v].c[0], (double)pan.at.p[v].c[1], (double)pan.at.p[v].c[2], (double)on); } } }
    // Stiff pieces one on another, and the last said to be a limb of its own: it goes with that limb, and those before it, whose row that was, do not.
    { Mesh post = {0}; const V3 lid[] = {{{0.f, 0.65f, 1.1f}}, {{0.f, 0.85f, 1.1f}}, {{0.f, 1.05f, 1.1f}}}; Mesh *o = &post;
      TUBE(o, 0.1f, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 0.5f)); TUBE(o, 0.05f, v3(0.f, 0.f, 0.5f), v3(0.f, 0.f, 0.66f)); TUBE(o, 0.05f, v3(0.f, 0.05f, 0.62f), v3(0.f, 0.6f, 0.62f));
      TUBE(o, 0.05f, v3(0.f, 0.6f, 0.62f), v3(0.f, 0.6f, 1.1f)); TUBE(o, 0.05f, v3(0.f, -0.05f, 0.62f), v3(0.f, -0.7f, 0.62f)); TUBE(o, 0.05f, v3(0.f, 0.6f, 1.1f), v3(0.f, 1.1f, 1.1f));
      const size_t each = post.at.n / 6;
      what = "stiff, and a limb of its own"; ask = (BonesAsk){.parts = true}; PUSH(m, ask.said, word(m, "lid", 3, lid));
      if (find(what, m, &post, &ask, 2, &b, &h)) for (size_t i = 0; i < 6; i++) {
          const char *with = AT(b.joints, h.p[i * each].c[0].bone).name;
          if (strstr(with, "_tip") || !strncmp(with, "lid", 3) != (i == 5) || (!i && strcmp(with, "body"))) SAY("piece %zu goes with %s", i, with);
      } }
    ask = (BonesAsk){0}; PUSH(m, ask.said, word(m, "knee", 1, off)); refused("a joint far off", m, &x, &ask, "outside");
    ask = (BonesAsk){0}; PUSH(m, ask.drop, "wing"); refused("a limb that is none", m, &x, &ask, "wing");
    ask = (BonesAsk){0}; PUSH(m, ask.many, ((BonesMany){"wing", 2})); refused("bones of a limb that is none", m, &x, &ask, "wing");
    ask = (BonesAsk){.has_root = true, .root = off[0]}; refused("a root far off", m, &x, &ask, "root");
    const Mesh none = {0}; ask = (BonesAsk){0}; refused("nothing", m, &none, &ask, "no shape");
    mem_close(m);
}

// ---- his own joints
static void given(void) {
    static const struct { const char *name, *on; float at[3]; } OWN[] = {
        {"origin", NULL, {0.f, 0.f, 0.f}}, {"knee_l", "hip_l", {0.16f, -0.4f, 0.33f}}, {"trunk", "origin", {0.f, 0.3f, 0.7f}}, {"hip_l", "trunk", {0.09f, -0.33f, 0.68f}}, {"hip_r", "trunk", {-0.09f, -0.33f, 0.68f}}, {"knee_r", "hip_r", {-0.16f, -0.4f, 0.33f}},
        {"neck", "trunk", {0.f, -0.36f, 0.72f}}, {"skull", "neck", {0.f, -0.55f, 1.05f}}};
    Mem own, *m = &own; BonesFound b; Hangs h; const char *what = "given", *why = NULL; BonesJoints all = {0};
    mem_open(m);
    const Mesh x = beast(m);
    for (size_t i = 0; i < sizeof OWN / sizeof *OWN; i++) PUSH(m, all, ((BonesJoint){OWN[i].name, OWN[i].on, v3(OWN[i].at[0], OWN[i].at[1], OWN[i].at[2])}));
    if (!bones_given(m, &x, all, 2, &b, &why)) SAY("%s", why ? why : "no reason");
    else {
        h = bones_hold(m, &b, &x, (Flags){0}, 2);
        sound(what, &b, &x, h);
        if (b.joints.n != all.n) SAY("%zu bones of %zu", b.joints.n, all.n);
        const Figure f = {.joints = b.joints}; const Pose g = rig_stands(m, &f);
        for (size_t i = 0; i < all.n; i++) {
            size_t j = 0; while (j < b.joints.n && strcmp(b.joints.p[j].name, all.p[i].name)) j++;
            if (j == b.joints.n) { SAY("%s is gone", all.p[i].name); continue; }
            if (len(sub(g.p[j].t, all.p[i].at)) > 1e-4f) SAY("%s was moved", all.p[i].name);
            if (all.p[i].on && strcmp(b.joints.p[b.joints.p[j].parent].name, all.p[i].on)) SAY("%s hangs on %s", all.p[i].name, b.joints.p[b.joints.p[j].parent].name);
        }
        // The last bone of a limb holds all that follows, as far as it goes; and what is of no limb of his is the trunk's.
        for (size_t v = 0; v < x.at.n; v++) if (x.at.p[v].c[2] < 0.2f && x.at.p[v].c[1] < 0.f) { const char *by = b.joints.p[h.p[v].c[0].bone].name; if (strncmp(by, "knee", 4) || (by[5] == 'l') != (x.at.p[v].c[0] > 0.f)) { SAY("a foot is held by %s", by); break; } }
        bent(what, m, &b, &x, h, 2);
    }
    static const struct { size_t at; BonesJoint is; const char *with; } BAD[] = {{1, {"knee_l", "hop", {{0.16f, -0.4f, 0.33f}}}, "hop"}, {1, {"trunk", "origin", {{0.f, 0.f, 0.7f}}}, "two"}, {1, {"knee_l", NULL, {{0.16f, -0.4f, 0.33f}}}, "nothing"}, {2, {"trunk", "hip_l", {{0.f, 0.3f, 0.7f}}}, "itself"},
        {1, {"knee_l", "hip_l", {{3.f, 0.f, 0.f}}}, "outside"}, {1, {"knee_l", "hip_l", {{NAN, 0.f, 0.f}}}, "nowhere"}};
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) { BonesJoints some = {0}; for (size_t k = 0; k < all.n; k++) PUSH(m, some, k == BAD[i].at ? BAD[i].is : all.p[k]); why = NULL; if (bones_given(m, &x, some, 1, &b, &why)) SAY("%s is taken", BAD[i].with); else if (!why || !strstr(why, BAD[i].with)) SAY("%s: says %s", BAD[i].with, why ? why : "nothing"); else made++; }
    if (bones_given(m, &x, (BonesJoints){0}, 1, &b, &why)) SAY("none are taken");
    mem_close(m);
}
// ---- what is wrong is told, each by its name, and nothing where all is well
static void single(Hangs *h, size_t v, uint16_t bone) { h->p[v] = (typeof(*h->p)){0}; h->p[v].c[0] = (Share){bone, 1.f}; }
static size_t bone_of(const BonesFound *b, const char *name) { size_t j = 0; while (j < b->joints.n && strcmp(b->joints.p[j].name, name)) j++; if (j == b->joints.n) { printf("no bone %s\n", name); amiss++; return 0; } return j; }
static Hangs again(Mem *m, Hangs h) { Hangs o = {0}; for (size_t v = 0; v < h.n; v++) PUSH(m, o, h.p[v]); return o; }
static void wrong(unsigned threads) {
    Mem own, *m = &own; BonesFound b; Hangs h; const char *what = "wart"; const BonesAsk plain = {0};
    mem_open(m);
    // A wart beside a knee that bends, on skin that two bones hold: all of it goes as that skin does. A sleeve lies over the other leg.
    Mesh x = beast(m); const size_t bare = x.at.n;
    TUBE(&x, 0.012f, v3(0.205f, -0.4f, 0.33f), v3(0.225f, -0.4f, 0.33f));
    const size_t wart = x.at.n;
    TUBE(&x, 0.062f, v3(-0.1f, 0.32f, 0.62f), v3(-0.16f, 0.26f, 0.33f), v3(-0.145f, 0.32f, 0.16f));
    if (find(what, m, &x, &plain, threads, &b, &h)) {
        for (size_t v = bare + 1; v < wart; v++) if (memcmp(&h.p[v], &h.p[bare], sizeof *h.p)) { SAY("bends in itself"); break; }
        if (!(h.p[bare].c[1].by > 0.05f)) SAY("hangs on one bone, on skin that hangs on two");
        bent(what, m, &b, &x, h, threads);
        Hangs y = again(m, h); BonesBent t;
        for (size_t v = bare; v < wart; v++) single(&y, v, (uint16_t)bone_of(&b, "leg_2_01_l"));
        t = bend(m, &b, &x, y, threads); if (!told_of(&t, BONES_OFF)) SAY("comes off, and that is not told");
        what = "sleeve"; y = again(m, h);
        for (size_t v = wart; v < x.at.n; v++) single(&y, v, (uint16_t)bone_of(&b, "leg_2_01_r"));
        t = bend(m, &b, &x, y, threads); if (!told_of(&t, BONES_THROUGH)) SAY("a leg goes through it, and that is not told");
        what = "patch"; y = again(m, h);
        for (size_t v = 0; v < bare; v++) if (len(sub(x.at.p[v], v3(0.f, 0.3f, 0.84f))) < 0.09f) single(&y, v, (uint16_t)bone_of(&b, "leg_2_02_l"));
        t = bend(m, &b, &x, y, threads); if (!told_of(&t, BONES_DRAWN)) SAY("skin of the back hangs on a leg, and that is not told");
        what = "hard"; y = again(m, h);
        for (size_t v = 0; v < y.n; v++) { size_t k = 0; for (size_t q = 1; q < HANGS; q++) if (y.p[v].c[q].by > y.p[v].c[k].by) k = q; single(&y, v, y.p[v].c[k].bone); }
        t = bend(m, &b, &x, y, threads); if (!t.broken) SAY("each point on one bone, and nothing is told");
        what = "mush"; y = again(m, h);
        for (size_t v = 0; v < y.n; v++) { const uint16_t j = y.p[v].c[0].bone; const size_t p = b.joints.p[j].parent; if (p && p != NO_BONE) { y.p[v].c[0] = (Share){j, 0.5f}; y.p[v].c[1] = (Share){(uint16_t)p, 0.5f}; for (size_t q = 2; q < HANGS; q++) y.p[v].c[q].by = 0.f; } }
        t = bend(m, &b, &x, y, threads); if (!t.broken) SAY("half of each bone's skin on the one before it, and nothing is told");
        made += 5;
    }
    // Two bars side by side are one arm: they go together, and each point of a bar with the bar.
    what = "bars"; Mesh lamp = {0}; Mesh *o = &lamp;
    TUBE(o, 0.16f, v3(0.f, 0.f, 0.f), v3(0.f, 0.f, 0.03f)); both(m, o, 0.012f, v3(0.03f, 0.f, 0.02f), v3(0.03f, 0.f, 0.25f), v3(0.03f, 0.f, 0.5f)); TUBE(o, 0.02f, v3(-0.05f, 0.f, 0.5f), v3(0.05f, 0.f, 0.5f)); both(m, o, 0.012f, v3(0.045f, 0.f, 0.5f), v3(0.045f, -0.2f, 0.56f), v3(0.045f, -0.4f, 0.62f)); TUBE(o, 0.09f, v3(0.f, -0.4f, 0.64f), v3(0.f, -0.44f, 0.52f));
    if (find(what, m, &lamp, &(BonesAsk){.parts = true}, threads, &b, &h)) {
        size_t bend_ = 0; const BonesBent t = bend(m, &b, &lamp, h, threads);
        for (size_t j = 1; j < b.joints.n; j++) bend_ += !strstr(b.joints.p[j].name, "tip");
        if (bend_ > 5) SAY("%zu bones for a foot, two arms and a shade", bend_);
        if (told_of(&t, BONES_OFF)) SAY("a part comes off");
        for (size_t v = 0; v < h.n; v++) if (h.p[v].c[0].by < 0.999f) { SAY("a bar bends"); break; }
    }
    mem_close(m);
}
// ---- anything at all
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float any(uint32_t *s) { return (float)(next(s) % 20001) / 10000.f - 1.f; }
static void bad(size_t n) {
    for (size_t i = 0; i < n; i++) {
        Mem own, *m = &own; uint32_t s = (uint32_t)i * 7919u + 3u; Mesh x = {0}; const char *why = NULL, *what = "any"; BonesFound b; BonesAsk ask = {.parts = i % 5 == 4, .each = i % 7 == 3 ? next(&s) % 70 : 0, .floor = i % 3 == 0, .cubes = i % 8 ? 6000 : 0};
        mem_open(m);
        if (i % 4 == 0) x = beast(m); else PUSH(m, x.from, 0);
        const uint32_t faces = next(&s) % (i % 4 == 0 ? 4 : 60);
        for (uint32_t f = 0; f < faces; f++) {
            const float by = i % 6 == 5 ? 1e5f : i % 6 == 4 ? 1e-7f : 1.f; const uint32_t to = 3 + next(&s) % 3, had = (uint32_t)x.at.n;
            for (uint32_t k = 0; k < to; k++) { V3 p; p.c[0] = any(&s) * by; p.c[1] = any(&s) * by; p.c[2] = i % 3 == 1 ? 0.f : any(&s) * by; if (had && next(&s) % 3 == 0) p = x.at.p[next(&s) % had]; PUSH(m, x.at, p); PUSH(m, x.corners, had + k); }
            PUSH(m, x.from, (uint32_t)x.corners.n);
        }
        if (i % 11 == 7 && x.at.n) x.at.p[next(&s) % (uint32_t)x.at.n].c[i % 3] = i % 2 ? NAN : INFINITY;
        if (i % 9 == 2) { V3 p; p.c[0] = any(&s); p.c[1] = any(&s); p.c[2] = any(&s); PUSH(m, ask.said, word(m, "it", 1, &p)); }
        if (bones_find(m, &x, &ask, 2, &b, &why)) {
            const Hangs h = bones_hold(m, &b, &x, (Flags){0}, 2);
            sound(what, &b, &x, h);
            const Figure f = {.name = "SK_Any", .joints = b.joints, .mesh = mesh_triangulate(m, &x), .skin = h};
            bones_bend(m, &f, 90.f, 2);
        } else if (!why || !*why) SAY("refused without a reason");
        else made++;
        mem_close(m);
    }
}
int main(int n, char **a) {
    const char *how = n > 1 ? a[1] : "found"; const int many = n > 2 ? atoi(a[2]) : 3;
    if (!strcmp(how, "found")) found((unsigned)many); else if (!strcmp(how, "said")) said(); else if (!strcmp(how, "given")) given(); else if (!strcmp(how, "wrong")) wrong((unsigned)many); else if (!strcmp(how, "bad")) bad((size_t)many); else return 2;
    printf("%zu bodies, %zu amiss, %016llx\n", made, amiss, (unsigned long long)sum);
    return amiss != 0;
}
