// Bodies taken apart and put back, for the tools that find memory errors and threads that clash (check.sh). Whole recipes of it: fig/test.c, call/test.c.
//   test whole          a body of three bones cut at a bone, a box and a ball: nothing is lost, a part is closed, and one put back untouched is what it was
//   test broken <n>     n bodies and solids with holes, faces twice, faces of no size, pieces in one another and points far out: done, or refused with a reason
//   test pieces         what hangs together, the largest first; the nearest; cut in two
//   test race <n>       n threads, each with all of it
// run: whole
// run: pieces
// run: broken 400
// threads: race 4
#include "open/in.h"
#include <pthread.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float some(uint32_t *s) { return (float)(next(s) % 65536) / 65535.f; }
/// Three, one after another: as arguments of one call each compiler draws them in its own order.
static V3 some3(uint32_t *s) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = some(s); return o; }
static double volume(const Mesh *g) { double v = 0.; for (size_t t = 0; t < faces_of(g); t++) { const Tri3 x = open_tri(g, t); v += (double)dot(x.p[0], cross(x.p[1], x.p[2])) / 6.; } return v; }
static double area(const Mesh *g) { double a = 0.; for (size_t t = 0; t < faces_of(g); t++) a += (double)len(open_face(g, t)) / 2.; return a; }

enum { ROUND = 16, HIGH = 31 };
/// A post on three bones, one on the other, with pictures' places, stuffs and one face shape: along x and y a little off round.
static Figure post(Mem *m) {
    Figure f = {0}; V3s at = {0}; Tris tris = {0}; V2s uv = {0}; Ids mat = {0}; V3s ways = {0};
    static const char *const NAME[] = {"root", "mid", "top"};
    for (int i = 0; i < 3; i++) PUSH(m, f.joints, ((Joint){NAME[i], i ? (size_t)i - 1 : NO_BONE, {{{0.f, 0.f, i ? 0.5f : 0.f}}, STILL, {{1.f, 1.f, 1.f}}}}));
    for (int z = 0; z < HIGH; z++) for (int k = 0; k < ROUND; k++) {
        const float a = 6.2831853f * (float)k / (float)ROUND, h = 1.5f * (float)z / (float)(HIGH - 1), up = leastf(h / 0.5f, 2.f), t = up - floorf(up); const uint16_t b = (uint16_t)up;
        Hang g = {0};
        PUSH(m, at, v3(cosf(a) * (0.1f + 0.01f * sinf(h * 9.f)), sinf(a) * 0.12f, h));
        g.c[0] = (Share){b, 1.f - t}; if (t > 0.f) g.c[1] = (Share){(uint16_t)(b + 1), t};
        if (g.c[1].by > g.c[0].by) { const Share x = g.c[0]; g.c[0] = g.c[1]; g.c[1] = x; }
        PUSH(m, f.skin, g);
    }
    for (uint32_t z = 0; z + 1 < HIGH; z++) for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t a = z * ROUND + k, b = z * ROUND + (k + 1) % ROUND;
        PUSH(m, tris, ((Tri){{a, b, b + ROUND}})); PUSH(m, tris, ((Tri){{a, b + ROUND, a + ROUND}}));
    }
    for (uint32_t k = 1; k + 1 < ROUND; k++) { const uint32_t e = (HIGH - 1) * ROUND; PUSH(m, tris, ((Tri){{0, k + 1, k}})); PUSH(m, tris, ((Tri){{e, e + k, e + k + 1}})); }
    f.mesh = mesh_of_tris(m, at, tris);
    for (size_t c = 0; c < f.mesh.corners.n; c++) { const V3 p = f.mesh.at.p[f.mesh.corners.p[c]]; PUSH(m, uv, ((V2){{p.c[0] + 0.5f, p.c[2] / 1.5f}})); PUSH(m, ways, unit(v3(p.c[0], p.c[1], 0.01f))); }
    for (size_t t = 0; t < tris.n; t++) PUSH(m, mat, t % 7 == 0);
    PUSH(m, f.mats, "Skin"); PUSH(m, f.mats, "Horn");
    if (!mesh_set(m, &f.mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv}) || !mesh_set(m, &f.mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = ways}) || !mesh_set(m, &f.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat})) SAY("the post is wrong\n");
    // Two things told by point, as a person has: how each is mixed must not touch what the other is made in.
    for (int k = 0; k < 2; k++) {
        Floats by = {0};
        for (size_t v = 0; v < at.n; v++) PUSH(m, by, k ? 1.f - at.p[v].c[2] / 1.5f : at.p[v].c[2]);
        if (!mesh_set(m, &f.mesh, k ? "damp" : "high", BY_POINT, &(Data){.kind = OF_F32, .f32 = by})) SAY("the post is wrong\n");
    }
    Morph swell = {"swell", {0}};
    for (uint32_t v = 0; v < at.n; v += 3) PUSH(m, swell.moves, ((Move){v, {{0.f, 0.01f, 0.f}}}));
    PUSH(m, f.morphs, swell);
    return f;
}
/// Every number of it points at something, and every place is one.
static void sound(const Figure *f, const char *when) {
    const Mesh *g = &f->mesh; const size_t t = faces_of(g);
    if (g->corners.n != t * 3 || f->skin.n != g->at.n) SAY("%s: %zu faces, %zu corners, %zu points, %zu held\n", when, t, g->corners.n, g->at.n, f->skin.n);
    for (size_t c = 0; c < g->corners.n; c++) if (g->corners.p[c] >= g->at.n) SAY("%s: a corner of no point\n", when);
    for (size_t v = 0; v < g->at.n; v++) {
        float all = 0.f;
        if (!(len(g->at.p[v]) < 1e9f)) SAY("%s: a point nowhere\n", when);
        for (int k = 0; k < HANGS; k++) { if (f->skin.p[v].c[k].bone >= f->joints.n) SAY("%s: held by no bone\n", when); all += f->skin.p[v].c[k].by; }
        if (fabsf(all - 1.f) > 1e-3f) SAY("%s: held %g times\n", when, (double)all);
    }
    for (size_t i = 0; i < g->layers.n; i++) { const Layer *l = &g->layers.p[i]; if (data_len(&l->data) != (l->by == BY_POINT ? g->at.n : l->by == BY_FACE ? t : g->corners.n)) SAY("%s: %s has %zu values\n", when, l->name, data_len(&l->data)); }
    for (size_t i = 0; i < f->morphs.n; i++) for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) if (f->morphs.p[i].moves.p[k].v >= g->at.n) SAY("%s: a face shape moves no point\n", when);
}
static size_t open_edges_of(Mem *m, const Mesh *g) { const OpenRings r = open_borders(m, g, open_same(m, g->at)); size_t n = 0; for (size_t i = 0; i < r.n; i++) n += r.p[i].n; return n; }

static void taken(unsigned threads, bool tell) {
    static const char *const SAID[] = {"a bone", "the last bone", "a box", "a ball", "a stuff in a box"};
    for (int way = 0; way < 5; way++) {
        Mem m; OpenWhat w = {.parts = UINT32_MAX}; Flags in; OpenWhy why; OpenSkin back; const OpenMarks marks = open_marks("test", 1);
        mem_open(&m);
        Figure f = post(&m); const double skin = area(&f.mesh), all = volume(&f.mesh);
        if (way == 0) PUSH(&m, w.names, "mid"); else if (way == 1) PUSH(&m, w.names, "top"); else if (way == 4) PUSH(&m, w.names, "Horn");
        if (way == 2 || way == 4) { w.boxed = true; w.box = (Box3){{{-1.f, -1.f, 0.42f}}, {{1.f, 1.f, 0.87f}}}; }
        if (way == 3) { w.round = true; w.at = v3(0.1f, 0.f, 0.7f); w.r = 0.09f; }
        if ((why = open_split(&m, &f, &w, threads, &in))) SAY("%s: %s\n", SAID[way], why);
        sound(&f, SAID[way]);
        if (fabs(area(&f.mesh) - skin) > 1e-5 || fabs(volume(&f.mesh) - all) > 1e-6) SAY("%s: cut, and its skin is %g, not %g\n", SAID[way], area(&f.mesh), skin);
        if (open_edges_of(&m, &f.mesh)) SAY("%s: cutting opened it\n", SAID[way]);
        const Mesh part = open_part(&m, &f, in, &marks);
        if (way < 4 && open_edges_of(&m, &part)) SAY("%s: what was taken is open\n", SAID[way]);
        if (way < 3 && !(volume(&part) > 0. && volume(&part) < all)) SAY("%s: it holds %g of %g\n", SAID[way], volume(&part), all);
        if ((why = open_back(&m, &part, &f, &marks, NULL, NULL, 0, 0.f, threads, &back))) SAY("%s: %s\n", SAID[way], why);
        // Untouched it is what it was: each point in its place, held as it was, each corner with its place on the pictures.
        Figure g = {.mesh = back.mesh, .skin = back.skin, .joints = f.joints, .morphs = back.morphs};
        const Layer *uv = mesh_layer(&back.mesh, "uv"); double off = 0., slid = 0.; size_t kept = 0;
        sound(&g, "back");
        for (size_t v = 0; v < back.was.n; v++) if (back.own.p[v]) off = most(off, (double)len(sub(back.was.p[v], back.mesh.at.p[v])));
        for (size_t t = 0; t < back.fresh.n; t++) {
            if (back.fresh.p[t]) continue;
            kept++;
            for (size_t c = t * 3; c < t * 3 + 3; c++) { const V3 p = back.mesh.at.p[back.mesh.corners.p[c]]; const V2 u = AT(uv->data.v2, c); slid = most(slid, (double)(fabsf(u.c[0] - p.c[0] - 0.5f) + fabsf(u.c[1] - p.c[2] / 1.5f))); }
        }
        const Layer *high = mesh_layer(&back.mesh, "high"), *damp = mesh_layer(&back.mesh, "damp");
        for (size_t v = 0; v < back.own.n; v++) if (back.own.p[v]) { const float z = back.mesh.at.p[v].c[2]; if (fabsf(AT(high->data.f32, v) - z) > 1e-3f || fabsf(AT(damp->data.f32, v) - 1.f + z / 1.5f) > 1e-3f) SAY("%s: what its points were told is mixed up\n", SAID[way]); }
        size_t meant = 0;
        for (size_t t = 0; t < in.n; t++) meant += in.p[t];
        if (off > 1e-5 || slid > 1e-3 || kept < meant * 9 / 10) SAY("%s: back it is %g m off, its pictures %g, %zu of %zu faces are its own\n", SAID[way], off, slid, kept, meant);
        // Twice: bones of its own, each going as the first.
        if (way < 2) {
            Figure two = f; Ats to; Words names = {0}; const size_t had = f.joints.n;
            PUSH(&m, names, way ? "top" : "mid");
            const Flags limb = open_limb(&m, &f, names);
            if ((why = open_twice(&m, &two, &f, limb, open_went(&m, &f, &back, limb), 0, "_b", &to))) SAY("%s: %s\n", SAID[way], why);
            if (two.joints.n != had + (way ? 1 : 2) || strcmp(two.joints.p[had].name, way ? "top_b" : "mid_b") || two.joints.p[had].parent != 0 || f.joints.n != had) SAY("%s: a second one has %zu bones\n", SAID[way], two.joints.n - had);
        }
        // A copy that stands out of its side, sewn on.
        if (way == 1) {
            const Xf by = {{{0.f, 0.f, 0.8f, -0.75f}, {0.f, 0.8f, 0.f, 0.f}, {-0.8f, 0.f, 0.f, 0.6f}}}; Ids from = {0};
            if ((why = open_back(&m, &part, &f, &marks, &by, NULL, 0, 0.f, threads, &back))) SAY("a copy: %s\n", why);
            for (size_t t = 0; t < faces_of(&f.mesh); t++) PUSH(&m, from, 0);
            open_layer(&m, &f.mesh, "copy", BY_FACE, (Data){.kind = OF_U32, .u32 = from});
            from = (Ids){0};
            for (size_t t = 0; t < back.fresh.n; t++) PUSH(&m, from, 1);
            open_layer(&m, &back.mesh, "copy", BY_FACE, (Data){.kind = OF_U32, .u32 = from});
            const double alone = volume(&back.mesh);
            open_added(&m, &f, &back);
            why = open_sewn(&m, &f, "copy", 0.03f, threads);
            if (tell) printf("sewn: %s, %zu faces, %zu open edges, holds %.5f of %.5f and %.5f\n", why ? why : "yes", faces_of(&f.mesh), open_edges_of(&m, &f.mesh), volume(&f.mesh), all, alone);
            sound(&f, "sewn");
        }
        if (tell) printf("%s: %zu faces of %zu, %zu of them its own again\n", SAID[way], meant, in.n, kept);
        mem_close(&m);
    }
    // What is not there is refused, and told what is.
    Mem m; Flags in; OpenWhat w = {.parts = UINT32_MAX}; mem_open(&m);
    Figure f = post(&m);
    PUSH(&m, w.names, "tip");
    const char *why = open_split(&m, &f, &w, threads, &in);
    if (!why || !strstr(why, "top")) SAY("a bone there is not: %s\n", why ? why : "taken");
    mem_close(&m);
}
static void box(Mem *m, V3s *at, Tris *t, V3 lo, V3 hi) {
    static const uint32_t C[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    const uint32_t n = (uint32_t)at->n;
    for (int k = 0; k < 8; k++) PUSH(m, *at, v3(k & 1 ? hi.c[0] : lo.c[0], k & 2 ? hi.c[1] : lo.c[1], k & 4 ? hi.c[2] : lo.c[2]));
    for (int k = 0; k < 12; k++) PUSH(m, *t, ((Tri){{n + C[k][0], n + C[k][1], n + C[k][2]}}));
}
static void pieces(unsigned threads, bool tell) {
    Mem m; V3s at = {0}; Tris t = {0}; OpenBoxes boxes = {0}; Mesh out; OpenWhy why; mem_open(&m);
    box(&m, &at, &t, v3(0.f, 0.f, 0.f), v3(.1f, .1f, .1f)); box(&m, &at, &t, v3(1.f, 0.f, 0.f), v3(1.4f, .4f, .4f)); box(&m, &at, &t, v3(0.f, 1.f, 0.f), v3(.2f, 1.2f, .2f));
    const Mesh g = mesh_of_tris(&m, at, t); const Ids of = open_shells(&m, &g, &boxes);
    if (boxes.n != 3 || of.n != 36 || of.p[0] != 2 || of.p[12] != 0 || of.p[24] != 1) SAY("three boxes are %zu pieces\n", boxes.n);
    if (open_nearest(&boxes, v3(-.1f, 0.f, 0.f)) != 2 || open_nearest(&boxes, v3(1.2f, .2f, .2f)) != 0) SAY("another is nearer\n");
    Ids which = {0}; PUSH(&m, which, 1);
    if ((why = open_pieces(&m, &g, which, NULL, false, threads, &out)) || faces_of(&out) != 12 || fabs(volume(&out) - .008) > 1e-6) SAY("one of them: %s\n", why ? why : "not whole");
    if ((why = open_pieces(&m, &g, which, NULL, true, threads, &out)) || faces_of(&out) != 24 || fabs(volume(&out) - .065) > 1e-6) SAY("all but one: %s\n", why ? why : "not whole");
    const OpenWhat half = {.parts = UINT32_MAX, .boxed = true, .box = {{{1.f, -1.f, -1.f}}, {{1.3f, 2.f, 2.f}}}}; double both = 0.;
    for (int rest = 0; rest < 2; rest++) {
        if ((why = open_pieces(&m, &g, (Ids){0}, &half, rest, threads, &out)) || open_edges_of(&m, &out)) SAY("cut in two: %s\n", why ? why : "open");
        both += volume(&out);
    }
    if (fabs(both - .073) > 1e-5) SAY("the two halves hold %g, not .073\n", both);
    // A bite out of the middle of a side, where there is no point near.
    const OpenWhat bite = {.parts = UINT32_MAX, .round = true, .at = {{1.2f, 0.f, .2f}}, .r = .06f}; double most_ = 0.;
    for (int rest = 0; rest < 2; rest++) {
        if ((why = open_pieces(&m, &g, (Ids){0}, &bite, rest, threads, &out)) || open_edges_of(&m, &out)) SAY("bitten: %s\n", why ? why : "open");
        most_ += volume(&out);
    }
    if (fabs(most_ - .073) > 1e-4) SAY("with a bite out of it, both hold %g\n", most_);
    if (tell) printf("three pieces, two halves of %g\n", both);
    mem_close(&m);
}
static void broken(size_t times) {
    uint32_t s = 3; size_t good = 0, refused = 0;
    for (size_t i = 0; i < times; i++) {
        Mem m; mem_open(&m);
        Figure f = post(&m); const uint32_t kind = next(&s) % 6; OpenWhat w = {.parts = UINT32_MAX}; Flags in, keep = {0}; OpenWhy why; OpenSkin back; Mesh out;
        const size_t faces = faces_of(&f.mesh);
        for (uint32_t k = 0; k < 12; k++) {
            uint32_t *c = &f.mesh.corners.p[next(&s) % f.mesh.corners.n], *v = &f.mesh.corners.p[next(&s) % faces * 3];
            if (kind == 0) *c = next(&s) % (uint32_t)f.mesh.at.n;                                                     // a face to somewhere else
            else if (kind == 1) v[1] = v[0];                                                                          // of no size
            else if (kind == 2) { const uint32_t *o = &f.mesh.corners.p[next(&s) % faces * 3]; for (int j = 0; j < 3; j++) v[j] = o[j]; }       // there twice
            else if (kind == 3) { const uint32_t o = v[1]; v[1] = v[2]; v[2] = o; }                                  // looks in
            else if (kind == 4) { const size_t at = next(&s) % f.mesh.at.n; const V3 o = some3(&s); f.mesh.at.p[at] = v3(o.c[0] * 40.f - 20.f, o.c[1] * 40.f - 20.f, o.c[2]); }      // far out, further than a mark tells
        }
        for (size_t t = 0; t < faces; t++) PUSH(&m, keep, kind != 5 || next(&s) % 5 != 0);                             // holes
        if (kind == 5) { const Mesh g = mesh_keep(&m, &f.mesh, keep); Hangs held = {0}; for (size_t v = 0; v < g.at.n; v++) PUSH(&m, held, ((Hang){{{(uint16_t)(next(&s) % 3), 1.f}}})); f.mesh = g; f.skin = held; f.morphs = (Morphs){0}; }
        const uint32_t way = next(&s) % 4;
        if (way < 2) PUSH(&m, w.names, way ? "top" : "Horn");
        if (way == 2) { w.boxed = true; const V3 o = some3(&s); w.box = (Box3){v3(-.3f, -.3f, o.c[0]), v3(.3f, o.c[1] - .5f, 1.f + o.c[2])}; }
        if (way == 3) { w.round = true; const V3 o = some3(&s); w.at = v3(o.c[0] * .2f, 0.f, o.c[1] * 1.5f); w.r = o.c[2] * .3f + .01f; }
        const OpenMarks marks = open_marks("test", i);
        if ((why = open_split(&m, &f, &w, 1, &in))) { if (!*why) SAY("refused without a reason\n"); refused++; mem_close(&m); continue; }
        sound(&f, "broken, cut");
        const Mesh part = open_part(&m, &f, in, &marks); const V3 by_ = some3(&s); const Xf by = {{{1.f, 0.f, 0.f, by_.c[0] * .3f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, by_.c[1] * -.5f}}};
        if ((why = open_back(&m, &part, &f, &marks, next(&s) % 2 ? &by : NULL, NULL, 0, 0.f, 1, &back))) { if (!*why) SAY("refused without a reason\n"); refused++; }
        else {
            Ids from = {0};
            for (size_t t = 0; t < faces_of(&f.mesh); t++) PUSH(&m, from, 0);
            open_layer(&m, &f.mesh, "copy", BY_FACE, (Data){.kind = OF_U32, .u32 = from});
            from = (Ids){0};
            for (size_t t = 0; t < back.fresh.n; t++) PUSH(&m, from, 1);
            open_layer(&m, &back.mesh, "copy", BY_FACE, (Data){.kind = OF_U32, .u32 = from});
            open_added(&m, &f, &back);
            if ((why = open_sewn(&m, &f, "copy", .02f, 1)) && !*why) SAY("refused without a reason\n");
            good += !why;
            sound(&f, "broken, sewn");
        }
        const OpenWhat cut = {.parts = UINT32_MAX, .boxed = true, .box = {{{-.05f, -1.f, .3f}}, {{1.f, 1.f, .8f}}}};
        if ((why = open_pieces(&m, &f.mesh, (Ids){0}, &cut, i % 2, 1, &out)) && !*why) SAY("refused without a reason\n");
        mem_close(&m);
    }
    printf("%zu broken, %zu sewn all the same, %zu refused\n", times, good, refused);
}
static void *runs(void *of) { (void)of; taken(2, false); pieces(2, false); return NULL; }
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : ""; const size_t many = n > 2 ? strtoul(a[2], NULL, 10) : 0;
    if (!strcmp(what, "whole")) { taken(1, true); taken(8, false); }
    else if (!strcmp(what, "pieces")) pieces(1, true);
    else if (!strcmp(what, "broken")) broken(many);
    else if (!strcmp(what, "race")) {
        pthread_t t[16];
        for (size_t i = 0; i < many && i < 16; i++) if (pthread_create(&t[i], NULL, runs, NULL)) return 1;
        for (size_t i = 0; i < many && i < 16; i++) pthread_join(t[i], NULL);
        printf("%zu threads\n", many);
    } else return 2;
    return 0;
}
