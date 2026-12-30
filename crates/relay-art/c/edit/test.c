// The steps on boxes, tubes and bodies that were cut, by what must come of them: closed, turned right, as large as reckoned, and named.
// run: known
// run: words
// run: wild 1 400
// threads: wild 9 40
#include "edit/in.h"
#include <stdio.h>
#include <stdlib.h>

static int bad;
#define SAY(...) do { printf(__VA_ARGS__); printf("\n"); bad++; } while (0)
#define WORDS(...) {(const char *[]){__VA_ARGS__}, sizeof((const char *[]){__VA_ARGS__}) / sizeof(char *), sizeof((const char *[]){__VA_ARGS__}) / sizeof(char *)}
#define OF(...) {.of = WORDS(__VA_ARGS__)}
static const Makers PLAIN = {.threads = 1};

static Shape a_box(double x, double y, double z) { return (Shape){.is = SHAPE_BOX, .box = {{{x, y, z}}, 0., 1}}; }
static EditMesh opened(Mem *m, const Shape *s) {
    Mesh mesh;
    EditMesh e = {0};
    Why why = shape_mesh(m, s, &PLAIN, &mesh);
    if (!why) why = edit_open(m, &mesh, &e);
    if (why) SAY("not opened: %s", why);
    return e;
}
static Report told(Mem *m, const EditMesh *e) { const Mesh mesh = edit_closed(m, e); const Mesh one = mesh_weld(m, &mesh, 0.f, 1); return mesh_report(&one, 1); }
/// By its points as they are numbered: two bodies that lie on each other are two.
static Report by_number(Mem *m, const EditMesh *e) { const Mesh mesh = edit_closed(m, e); return mesh_report(&mesh, 1); }
static bool done(Mem *m, EditMesh *e, const char *what, EditStep s) {
    s.line = 7;
    Why why = edit_step(m, e, &s);
    if (why) SAY("%s: %s", what, why);
    return !why;
}
static void is(Mem *m, const EditMesh *e, const char *what, size_t faces, double volume) {
    const Report r = told(m, e);
    if (!r.closed || r.crowded || r.flipped) SAY("%s: open %zu crowded %zu flipped %zu", what, r.open, r.crowded, r.flipped);
    if (r.inside_out) SAY("%s: inside out", what);
    if (faces && e->f.n != faces) SAY("%s: %zu faces, not %zu", what, e->f.n, faces);
    if (volume > 0. && fabs(r.volume - volume) > volume * 2e-5) SAY("%s: volume %.7g, not %.7g", what, r.volume, volume);
}
static size_t many(Mem *m, const EditMesh *e, const char *word, uint32_t want) {
    const EditChoice c = OF(word);
    EditSeens l = {0};
    uint32_t kind = 9;
    Why why = edit_list(m, e, &c, &kind, &l);
    if (why) { SAY("%s: %s", word, why); return 0; }
    if (kind != want) SAY("%s is of kind %u, not %u", word, kind, want);
    return l.n;
}
#define MANY(word, kind, n) do { const size_t got_ = many(&m, &e, word, kind); if (got_ != (n)) SAY("line %d: %s is %zu, not %zu", __LINE__, word, got_, (size_t)(n)); } while (0)

static void known(void) {
    Mem m;
    mem_open(&m);
    const Shape box = a_box(1., 1., 1.);
    EditMesh e = opened(&m, &box);
    is(&m, &e, "box", 6, 1.);
    // Drawn out, set in, down again.
    done(&m, &e, "extrude", (EditStep){.is = EDIT_EXTRUDE, .what = OF("top"), .by = .5, .size = 1., .name = "neck"});
    is(&m, &e, "extrude", 10, 1.5);
    MANY("neck", 0, 1); MANY("neck.side", 0, 4); MANY("neck.rim", 1, 4); MANY("neck.foot", 1, 4); MANY("last", 0, 1); MANY("all", 0, 10); MANY("edges", 1, 20); MANY("points", 2, 12); MANY("sharp", 1, 16);
    done(&m, &e, "inset", (EditStep){.is = EDIT_INSET, .what = OF("neck"), .by = .1, .deep = .3, .name = "well"});
    is(&m, &e, "inset", 18, 1.5 - .64 * .3);
    MANY("well", 0, 1); MANY("well.ring", 0, 4); MANY("well.side", 0, 4); MANY("neck", 0, 5);
    // Tapered and bent.
    e = opened(&m, &box);
    done(&m, &e, "taper", (EditStep){.is = EDIT_EXTRUDE, .what = OF("top"), .by = 1., .size = .5, .n = 4});
    is(&m, &e, "taper", 6 + 16, 0.);
    e = opened(&m, &box);
    D3 way[4] = {{{0., 0., 1.}}, {{0., 0., 2.}}, {{1., 0., 2.}}, {{2., 0., 2.}}};
    done(&m, &e, "path", (EditStep){.is = EDIT_EXTRUDE, .what = OF("top"), .path = {way, 4, 4}, .size = 1.});
    is(&m, &e, "path", 6 + 16, 1. + 3.5);           // the way is 3.5 long from the top's middle, and a mitre takes nothing
    // Each by itself, and all of one body along its normals.
    e = opened(&m, &box);
    done(&m, &e, "each", (EditStep){.is = EDIT_EXTRUDE, .what = OF("all"), .by = .25, .size = 1., .each = true});
    is(&m, &e, "each", 0, 1. + 6. * .25);
    e = opened(&m, &box);
    done(&m, &e, "two sides", (EditStep){.is = EDIT_EXTRUDE, .what = OF("top", "x"), .by = .5, .size = 1.});
    is(&m, &e, "two sides", 0, 2.25);
    // Rounded: one edge, an edge loop, all.
    const double q = 1. - PI64 / 4.;
    for (uint32_t seg = 1; seg < 7; seg++) {
        char what[40];
        // A many-cornered round takes a little more than the round itself: what lies between its corners.
        const double less = .01 * (1. - .5 * (double)seg * sin(PI64 / 2. / seg));
        (void)q;
        snprintf(what, sizeof what, "one edge in %u", seg);
        e = opened(&m, &box);
        D3 at[1] = {{{.5, .5, 0.}}};
        done(&m, &e, what, (EditStep){.is = EDIT_BEVEL, .what = {.of = WORDS("edges"), .near = {at, 1, 1}}, .by = .1, .n = seg, .name = "r"});
        is(&m, &e, what, 6 + seg, 1. - less);
        MANY("r", 0, seg);
        snprintf(what, sizeof what, "a rim in %u", seg);
        e = opened(&m, &box);
        done(&m, &e, what, (EditStep){.is = EDIT_BEVEL, .what = OF("top"), .by = .1, .n = seg});
        is(&m, &e, what, 6 + 4 * seg, 0.);
        snprintf(what, sizeof what, "all in %u", seg);
        e = opened(&m, &box);
        done(&m, &e, what, (EditStep){.is = EDIT_BEVEL, .what = OF("sharp"), .by = .1, .n = seg});
        is(&m, &e, what, 0, 0.);
        // Its corners lie on a ball about (.4, .4, .4).
        double off = 0.;
        for (size_t v = 0; v < e.at.n; v++) { D3 p = e.at.p[v], o; for (int k = 0; k < 3; k++) o.c[k] = most(fabs(p.c[k]) - .4, 0.); off = most(off, fabs(dlen(o) - .1)); }
        if (off > 1e-6) SAY("%s: a corner lies %.3g off its round", what, off);
        snprintf(what, sizeof what, "three edges in %u", seg);
        e = opened(&m, &box);
        D3 corner[3] = {{{.5, .5, 0.}}, {{.5, 0., .5}}, {{0., .5, .5}}};
        done(&m, &e, what, (EditStep){.is = EDIT_BEVEL, .what = {.of = WORDS("edges"), .near = {corner, 3, 3}}, .by = .1, .n = seg});
        is(&m, &e, what, 0, 0.);
    }
    // Loops and planes.
    e = opened(&m, &box);
    D3 up[1] = {{{.5, .5, 0.}}};
    double thirds[2] = {.25, .5}, level[2] = {-.2, .3};
    done(&m, &e, "loop", (EditStep){.is = EDIT_LOOP, .what = {.of = WORDS("edges"), .near = {up, 1, 1}}, .at = {thirds, 2, 2}, .name = "belt"});
    is(&m, &e, "loop", 14, 1.);
    MANY("belt", 1, 8);
    { const EditChoice c = {.of = WORDS("belt"), .near = {(D3[]){{{0., .5, -.25}}}, 1, 1}}; EditSeens l = {0}; uint32_t kind; if (edit_list(&m, &e, &c, &kind, &l) || l.n != 1 || fabs(l.p[0].at.c[2] + .25) > 1e-9) SAY("a loop a quarter up is not there"); }
    // Said from the top down, and one of them twice, it is the same.
    {
        EditMesh o = opened(&m, &box);
        double down[3] = {.5, .25, .5}, all = 0.;
        done(&m, &o, "loop, down", (EditStep){.is = EDIT_LOOP, .what = {.of = WORDS("edges"), .near = {up, 1, 1}}, .at = {down, 3, 3}, .name = "belt"});
        is(&m, &o, "loop, down", 14, 1.);
        const Mesh x = edit_closed(&m, &o);
        for (size_t f = 0; f < faces_of(&x); f++) all += (double)len(face_way(&x, f));
        if (fabs(all - 6.) > 1e-5) SAY("loop, down: %.3f of skin, not 6", all);
    }
    done(&m, &e, "dissolve", (EditStep){.is = EDIT_DISSOLVE, .what = OF("belt")});
    is(&m, &e, "dissolve", 6, 1.);
    done(&m, &e, "cut", (EditStep){.is = EDIT_CUT, .what = OF("all"), .way = {{0., 0., 1.}}, .at = {level, 2, 2}, .name = "ring"});
    is(&m, &e, "cut", 14, 1.);
    MANY("ring", 1, 8);
    done(&m, &e, "slide", (EditStep){.is = EDIT_SLIDE, .what = OF("ring"), .way = {{0., 0., 1.}}, .by = .1});
    is(&m, &e, "slide", 14, 1.);
    done(&m, &e, "swell", (EditStep){.is = EDIT_MOVE, .what = OF("ring"), .xf = xf_scale(d3(1.2, 1.2, 1.))});
    is(&m, &e, "swell", 14, 0.);
    e = opened(&m, &box);
    done(&m, &e, "all loops", (EditStep){.is = EDIT_LOOP, .what = OF("top"), .at = {thirds, 2, 2}});
    is(&m, &e, "all loops", 0, 1.);
    // Split, and rounded off.
    e = opened(&m, &box);
    done(&m, &e, "split", (EditStep){.is = EDIT_SPLIT, .what = OF("top"), .n = 3, .name = "tile"});
    is(&m, &e, "split", 5 + 9, 1.);
    MANY("tile", 0, 9);
    e = opened(&m, &box);
    done(&m, &e, "crease", (EditStep){.is = EDIT_CREASE, .what = OF("all"), .by = 1.});
    done(&m, &e, "smooth held", (EditStep){.is = EDIT_SMOOTH, .n = 2});
    is(&m, &e, "smooth held", 96, 1.);
    e = opened(&m, &box);
    done(&m, &e, "crease the top", (EditStep){.is = EDIT_CREASE, .what = OF("top"), .by = 1.});
    done(&m, &e, "smooth", (EditStep){.is = EDIT_SMOOTH, .n = 3});
    is(&m, &e, "smooth", 384, 0.);
    { double top = -1.; for (size_t v = 0; v < e.at.n; v++) top = most(top, e.at.p[v].c[2]); if (fabs(top - .5) > 1e-9) SAY("a creased top is at %g", top); }
    // Bridges: a hole through, an arch over.
    const Shape plate = a_box(2., 2., .5);
    e = opened(&m, &plate);
    done(&m, &e, "top set in", (EditStep){.is = EDIT_INSET, .what = OF("top"), .by = .5, .name = "a"});
    done(&m, &e, "bottom set in", (EditStep){.is = EDIT_INSET, .what = OF("bottom"), .by = .5, .name = "b"});
    done(&m, &e, "a hole", (EditStep){.is = EDIT_BRIDGE, .what = OF("a"), .to = OF("b"), .round = 1., .n = 1, .name = "hole"});
    is(&m, &e, "a hole", 0, 2. - .5);
    MANY("hole", 0, 4);
    if (told(&m, &e).genus != 1) SAY("a hole does not go through");
    e = opened(&m, &plate);
    double halves[1] = {0.};
    done(&m, &e, "in two", (EditStep){.is = EDIT_CUT, .what = OF("top"), .way = {{1., 0., 0.}}, .at = {halves, 1, 1}});
    done(&m, &e, "feet", (EditStep){.is = EDIT_INSET, .what = OF("top"), .by = .3, .each = true, .name = "foot"});
    done(&m, &e, "an arch", (EditStep){.is = EDIT_BRIDGE, .what = {.of = WORDS("foot"), .near = {(D3[]){{{-.5, 0., .3}}}, 1, 1}}, .to = {.of = WORDS("foot"), .near = {(D3[]){{{.5, 0., .3}}}, 1, 1}}, .round = 1., .n = 8});
    is(&m, &e, "an arch", 0, 0.);
    if (told(&m, &e).genus != 1) SAY("an arch is no handle");
    { double top = -1.; for (size_t v = 0; v < e.at.n; v++) top = most(top, e.at.p[v].c[2]); if (fabs(top - .25 - .7) > .02) SAY("an arch 1.4 wide is %g high", top - .25); }
    // Two bodies of unlike rims made one.
    const Shape tube = {.is = SHAPE_TUBE, .tube = {.pts = {(D3[]){{{0., 0., 1.}}, {{0., 0., 2.}}}, 2, 2}, .radii = {(double[]){.3}, 1, 1}, .seg = 12, .cap = true}};
    const EditMesh pipe = opened(&m, &tube);
    e = opened(&m, &box);
    done(&m, &e, "beside", (EditStep){.is = EDIT_ADD, .with = &pipe, .name = "pipe"});
    done(&m, &e, "joined", (EditStep){.is = EDIT_BRIDGE, .what = {.of = WORDS("top"), .boxed = true, .lo = {{-1., -1., 0.}}, .hi = {{1., 1., .6}}}, .to = {.of = WORDS("pipe"), .faces = true, .facing = {{0., 0., -1.}}, .lean = 5.}, .round = 1., .n = 3});
    is(&m, &e, "joined", 0, 0.);
    if (told(&m, &e).shells != 1) SAY("bridged, and still two");
    // Two pipes of very many points, the one numbered from the other side: straight across, wherever each begins.
    {
        enum { N = 1200 };
        Mesh two = {0};
        PUSH(&m, two.from, 0);
        for (uint32_t i = 0; i < 4 * N; i++) { const uint32_t at = i % N + (i / N > 1 ? N / 2 : 0); const double t = 2. * PI64 * (double)at / (double)N; PUSH(&m, two.at, v3((float)cos(t), (float)sin(t), (const float[]){0.f, .1f, 1.f, 1.1f}[i / N])); }
        for (uint32_t i = 0; i < 2 * N; i++) {
            const uint32_t from = i / N * 2 * N, a = from + i % N, b = from + (i + 1) % N;
            PUSH(&m, two.corners, a); PUSH(&m, two.corners, b); PUSH(&m, two.corners, b + N); PUSH(&m, two.corners, a + N);
            PUSH(&m, two.from, (uint32_t)two.corners.n);
        }
        Why why = edit_open(&m, &two, &e);
        if (why) SAY("two pipes: %s", why);
        const EditStep across = {.is = EDIT_BRIDGE, .what = {.of = WORDS("open"), .near = {(D3[]){{{1., 0., .1}}}, 1, 1}, .loop = true}, .to = {.of = WORDS("open"), .near = {(D3[]){{{1., 0., 1.}}}, 1, 1}, .loop = true}, .n = 1};
        done(&m, &e, "two pipes", across);
        const Mesh all = edit_closed(&m, &e);
        double longest = 0.;
        for (size_t f = 0; f + 1 < all.from.n; f++) for (uint32_t c = all.from.p[f]; c < all.from.p[f + 1]; c++) longest = most(longest, (double)len(sub(all.at.p[all.corners.p[c]], all.at.p[all.corners.p[c + 1 < all.from.p[f + 1] ? c + 1 : all.from.p[f]]])));
        if (longest > .91) SAY("two pipes: a side %.2f long, across .9", longest);
    }
    // Taken out and shut again; half and its mirror; copies.
    e = opened(&m, &box);
    done(&m, &e, "delete", (EditStep){.is = EDIT_DELETE, .what = OF("top"), .name = "mouth"});
    MANY("mouth", 1, 4); MANY("open", 1, 4);
    done(&m, &e, "a lip", (EditStep){.is = EDIT_EXTRUDE, .what = OF("mouth"), .by = .2, .size = 1., .name = "lip"});
    MANY("lip", 1, 4); MANY("lip.side", 0, 4);
    done(&m, &e, "fill", (EditStep){.is = EDIT_FILL, .what = OF("open"), .name = "lid"});
    is(&m, &e, "fill", 10, 1.2);
    MANY("lid", 0, 1);
    e = opened(&m, &box);
    done(&m, &e, "horn", (EditStep){.is = EDIT_EXTRUDE, .what = OF("x"), .by = .5, .size = .5, .name = "horn"});
    done(&m, &e, "mirror", (EditStep){.is = EDIT_MIRROR, .axis = 0, .above = true});
    MANY("horn", 0, 2);
    is(&m, &e, "mirror", 0, 1. + 2. * (.5 / 3. * (1. + .5 + .25)));
    done(&m, &e, "array", (EditStep){.is = EDIT_ARRAY, .what = OF("all"), .n = 3, .xf = xf_move(d3(0., 2., 0.)), .name = "more"});
    is(&m, &e, "array", 0, 3. * (1. + 2. * (.5 / 3. * 1.75)));
    e = opened(&m, &box);
    done(&m, &e, "a tip", (EditStep){.is = EDIT_MERGE, .what = OF("top")});
    is(&m, &e, "a tip", 5, 1. / 3.);
    done(&m, &e, "twist", (EditStep){.is = EDIT_WARP, .what = OF("all"), .warp = WARP_TWIST, .axis = 2, .by = 30.});
    is(&m, &e, "twist", 5, 0.);
    e = opened(&m, &box);
    done(&m, &e, "set in", (EditStep){.is = EDIT_INSET, .what = OF("top"), .by = .2, .name = "eye"});
    done(&m, &e, "split round", (EditStep){.is = EDIT_SPLIT, .what = OF("eye"), .n = 2});
    done(&m, &e, "round", (EditStep){.is = EDIT_ROUND, .what = OF("eye"), .size = .25});
    is(&m, &e, "round", 0, 1.);
    // A body that was cut is faces again, each with as many sides as it has.
    const Shape bore = {.is = SHAPE_BOX, .box = {{{.4, .4, 3.}}, 0., 1}}, hollow = {.is = SHAPE_MIX, .of = &box, .mix = {MIX_CUT, {(Shape *)(uintptr_t)&bore, 1, 1}}};
    e = opened(&m, &hollow);
    is(&m, &e, "cut", 4 + 4 + 2 * 2, 1. - .16);
    const Shape corner = {.is = SHAPE_MOVED, .of = &box, .moved = xf_move(d3(.5, .5, .5))}, notched = {.is = SHAPE_MIX, .of = &box, .mix = {MIX_CUT, {(Shape *)(uintptr_t)&corner, 1, 1}}};
    e = opened(&m, &notched);
    is(&m, &e, "notched", 9, .875);
    for (uint32_t seg = 1; seg < 5; seg++) {
        e = opened(&m, &notched);
        done(&m, &e, "notched and rounded", (EditStep){.is = EDIT_BEVEL, .what = OF("sharp"), .by = .08, .n = seg});
        is(&m, &e, "notched and rounded", 0, 0.);
    }
    e = opened(&m, &notched);
    done(&m, &e, "notched, set in", (EditStep){.is = EDIT_INSET, .what = OF("top"), .by = .08, .deep = .05, .each = true});
    is(&m, &e, "notched, set in", 0, 0.);
    // An outline with short edges goes farther in than they are long, and one with a neck no farther than that lets it.
    e = opened(&m, &box);
    done(&m, &e, "corners off", (EditStep){.is = EDIT_BEVEL, .what = {.of = WORDS("edges"), .runs = true, .along = {{0., 0., 1.}}}, .by = .05, .n = 3});
    done(&m, &e, "far in", (EditStep){.is = EDIT_INSET, .what = OF("top"), .by = .3, .deep = .2, .name = "deep"});
    is(&m, &e, "far in", 0, 0.);
    if (e.f.n) { const EditChoice c = OF("deep"); EditSeens l = {0}; uint32_t kind; const Why why2 = edit_list(&m, &e, &c, &kind, &l); if (why2 || l.n != 1 || l.p[0].n != 4 || fabs(l.p[0].size - .16) > 1e-6) SAY("far in: %s, %zu faces of %u sides, %g", why2 ? why2 : "", l.n, l.n ? l.p[0].n : 0, l.n ? l.p[0].size : 0.); }
    {
        const Shape bite = {.is = SHAPE_BOX, .box = {{{.4, .45, 3.}}, 0., 1}}, up = {.is = SHAPE_MOVED, .of = &bite, .moved = xf_move(d3(0., .275, 0.))}, down = {.is = SHAPE_MOVED, .of = &bite, .moved = xf_move(d3(0., -.275, 0.))};
        const Shape neck = {.is = SHAPE_MIX, .of = &box, .mix = {MIX_CUT, {(Shape[]){up, down}, 2, 2}}};
        e = opened(&m, &neck);
        const EditStep in = {.is = EDIT_INSET, .what = OF("top"), .by = .06};
        const Why why = edit_step(&m, &e, &in);
        if (!why || !strstr(why, "runs into itself")) SAY("a neck: %s", why ? why : "goes through");
    }
    // Two put side by side and welded are one, without the wall between them.
    e = opened(&m, &box);
    const Shape beside = {.is = SHAPE_MOVED, .of = &box, .moved = xf_move(d3(1., 0., 0.))};
    const EditMesh next = opened(&m, &beside);
    done(&m, &e, "add beside", (EditStep){.is = EDIT_ADD, .with = &next, .name = "more"});
    done(&m, &e, "weld", (EditStep){.is = EDIT_WELD, .what = OF("points"), .by = .001});
    is(&m, &e, "two welded", 10, 2.);
    // A bore's rim is one loop however the face round it is parted, and is cut off whole; the corners beside it round without a point left over.
    const Shape drill = {.is = SHAPE_LATHE, .lathe = {.prof = {(D2[]){{{0., -1.}}, {{.2, -1.}}, {{.2, 1.}}, {{0., 1.}}}, 4, 4}, .seg = 24}}, bored = {.is = SHAPE_MIX, .of = &box, .mix = {MIX_CUT, {(Shape *)(uintptr_t)&drill, 1, 1}}};
    e = opened(&m, &bored);
    done(&m, &e, "rim", (EditStep){.is = EDIT_PICK, .what = {.of = WORDS("sharp"), .near = {(D3[]){{{.2, 0., .5}}}, 1, 1}, .loop = true}, .name = "rim"});
    MANY("rim", EDGES, 24);
    const double hole = 12. * .04 * sin(PI64 / 12.);
    is(&m, &e, "bored", 0, 1. - hole);
    done(&m, &e, "bevel of a rim", (EditStep){.is = EDIT_BEVEL, .what = OF("rim"), .by = .05, .n = 1});
    is(&m, &e, "bevel of a rim", 0, 0.);
    done(&m, &e, "corners", (EditStep){.is = EDIT_BEVEL, .what = {.of = WORDS("sharp"), .runs = true, .along = {{0., 0., 1.}}, .boxed = true, .lo = {{-9., -9., -9.}}, .hi = {{9., 9., 9.}}}, .by = .1, .n = 4});
    is(&m, &e, "corners", 0, 0.);
    {
        const Mesh seen = edit_closed(&m, &e);
        Box3 b;
        if (!mesh_box(&seen, &b) || (double)b.hi.c[0] > .5 + 1e-6 || (double)b.lo.c[1] < -.5 - 1e-6) SAY("corners: it sticks out");
        for (size_t i = 0; i < seen.at.n; i++) if (fabsf(seen.at.p[i].c[0]) > .4999f && fabsf(seen.at.p[i].c[1]) > .4999f) SAY("corners: a point of a corner that is gone stands at %g %g %g", (double)seen.at.p[i].c[0], (double)seen.at.p[i].c[1], (double)seen.at.p[i].c[2]);
    }
    // A mark is 1 on its faces and 0 on all others, and stays with what a later step makes of them.
    e = opened(&m, &box);
    done(&m, &e, "mark", (EditStep){.is = EDIT_MARK, .what = OF("top"), .name = "lid"});
    done(&m, &e, "split", (EditStep){.is = EDIT_SPLIT, .what = OF("all"), .n = 2});
    is(&m, &e, "marked", 24, 1.);
    {
        const Mesh seen = edit_closed(&m, &e);
        const Layer *l = mesh_layer(&seen, "face:lid"), *p = mesh_layer(&seen, "mark:lid");
        size_t on = 0;
        if (!l || !p || l->data.f32.n != faces_of(&seen) || p->data.f32.n != seen.at.n) SAY("mark: there is none");
        else for (size_t f = 0; f < l->data.f32.n; f++) if (l->data.f32.p[f] > .5f) {
            on++;
            for (uint32_t i = AT(seen.from, f); i < AT(seen.from, f + 1); i++) if (AT(seen.at, AT(seen.corners, i)).c[2] < .4999f || AT(p->data.f32, AT(seen.corners, i)) < .5f) SAY("mark: it runs over");
        }
        if (on != 4) SAY("mark: %zu faces, not 4", on);
    }
    const EditMesh same = edit_copy(&m, &e);
    if (same.f.n != e.f.n || same.names.n != e.names.n) SAY("a copy is not the same");
    mem_close(&m);
    printf("known: %d wrong\n", bad);
}

/// What a wrong step is told: each has to hold those words.
static void words(void) {
    const struct { EditStep s; const char *says; } ALL[] = {
        {{.is = EDIT_EXTRUDE, .what = OF("nek"), .by = 1., .size = 1.}, "did you mean \"neck\"? named so far: \"neck\""},
        {{.is = EDIT_EXTRUDE, .what = OF("tpo"), .by = 1., .size = 1.}, "did you mean \"top\""},
        {{.is = EDIT_BEVEL, .what = {.of = WORDS("edges"), .boxed = true, .lo = {{2., 2., 2.}}, .hi = {{3., 3., 3.}}}, .by = .1, .n = 1}, "sticks out by"},
        {{.is = EDIT_INSET, .what = {.of = WORDS("sides"), .faces = true, .facing = {{0., 0., 1.}}, .lean = 20.}, .by = .1}, "90 degrees off"},
        {{.is = EDIT_BEVEL, .what = {.of = WORDS("top"), .runs = true, .along = {{0., 0., 1.}}}, .by = .1, .n = 1}, "runs along (0, 0, 1)"},
        {{.is = EDIT_INSET, .what = OF("neck"), .by = .6}, "less than 0.5"},
        {{.is = EDIT_BEVEL, .what = OF("neck"), .by = .6, .n = 2}, "less than 0.5"},
        {{.is = EDIT_INSET, .what = OF("neck.rim"), .by = .1}, "it takes faces"},
        {{.is = EDIT_INSET, .what = OF("sharp"), .by = .1}, "it takes faces"},
        {{.is = EDIT_FILL, .what = OF("open")}, "nothing is open"},
        {{.is = EDIT_CUT, .what = OF("all"), .way = {{0., 0., 1.}}, .at = {(double[]){9.}, 1, 1}}, "lies from -0.5 to 1.5"},
        {{.is = EDIT_SLIDE, .what = OF("neck.rim"), .way = {{0., 0., -1.}}, .by = 2.}, "less than 1"},
        {{.is = EDIT_EXTRUDE, .what = OF("top", "bottom"), .path = {(D3[]){{{0., 0., 3.}}}, 1, 1}, .size = 1.}, "2 apart from each other"},
        {{.is = EDIT_EXTRUDE, .what = OF("all"), .by = 1., .size = 1.}, "all there is of the body"},
        {{.is = EDIT_BRIDGE, .what = OF("top"), .to = OF("neck.side")}, "2 outlines"},
        {{.is = EDIT_WELD, .what = OF("points"), .by = .01}, "no two of its points"},
        {{.is = EDIT_DELETE, .what = OF("all")}, "nothing of it"},
        {{.is = EDIT_PICK, .what = {.ids = {(uint32_t[]){99}, 1, 1}}}, "0 to 9 here"},
    };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        const Shape box = a_box(1., 1., 1.);
        EditMesh e = opened(&m, &box);
        done(&m, &e, "neck", (EditStep){.is = EDIT_EXTRUDE, .what = OF("top"), .by = 1., .size = 1., .name = "neck"});
        EditStep s = ALL[i].s;
        s.line = 12;
        const Why why = edit_step(&m, &e, &s);
        if (!why) SAY("%zu goes through", i);
        else if (strncmp(why, "line 12, ", 9) || !strstr(why, ALL[i].says)) SAY("%zu: %s", i, why);
        if (getenv("SHOW") && why) printf("%s\n", why);
        mem_close(&m);
    }
    printf("words: %d wrong\n", bad);
}

// ---- steps at random: what is closed stays closed whatever is done to it, and nothing stops
static uint64_t state;
static uint32_t dice(uint32_t n) { state = state * 6364136223846793005u + 1442695040888963407u; return (uint32_t)(state >> 33) % n; }
static double from(double a, double b) { return a + (b - a) * (double)dice(100001) / 100000.; }
static void wild(uint32_t seed, uint32_t times) {
    static const char *const W[] = {"all", "top", "bottom", "x", "-x", "sides", "sharp", "open", "edges", "points", "last", "last.side", "last.rim", "a", "a.side", "b", "b.ring", "a.rim", "nobody", "last.points"};
    size_t went = 0, not = 0;
    for (uint32_t t = 0; t < times; t++) {
        state = (uint64_t)seed * 1000003u + t;
        Mem m;
        mem_open(&m);
        const Shape one = a_box(from(.5, 2.), from(.5, 2.), from(.5, 2.)), other = {.is = SHAPE_BOX, .box = {{{.3, .3, 9.}}, 0., 1}}, both = {.is = SHAPE_MIX, .of = &one, .mix = {MIX_CUT, {(Shape *)(uintptr_t)&other, 1, 1}}},
            ball = {.is = SHAPE_LATHE, .lathe = {.prof = {(D2[]){{{0., -1.}}, {{.7, -.7}}, {{1., 0.}}, {{.7, .7}}, {{0., 1.}}}, 5, 5}, .seg = 3 + dice(9)}};
        const uint32_t which = dice(3);
        EditMesh e = opened(&m, which == 0 ? &one : which == 1 ? &both : &ball);
        bool shut = by_number(&m, &e).closed;
        const EditMesh with = edit_copy(&m, &e);
        for (uint32_t k = 0; k < 9 && e.f.n < 4000; k++) {
            D3 near[2], path[3];
            double at[2] = {from(-.5, 1.), from(-.5, 1.)};
            for (int i = 0; i < 2; i++) { const double x = from(-1., 1.), y = from(-1., 1.), z = from(-1., 1.); near[i] = d3(x, y, z); }
            for (int i = 0; i < 3; i++) { const double x = from(-3., 3.), y = from(-3., 3.), z = from(-3., 3.); path[i] = d3(x, y, z); }
            EditStep s = {.is = (EditIs)dice(EDIT_KINDS), .line = k, .size = 1.};
            const char *w1[2] = {W[dice(20)], W[dice(20)]}, *w2[1] = {W[dice(20)]}, *w3[1] = {W[dice(20)]};
            s.what.of = (EditWords){w1, 1 + (dice(4) == 0), 2};
            s.to.of = (EditWords){w2, 1, 1};
            if (!dice(4)) s.what.near = (D3s){near, 1 + dice(2), 2};
            if (!dice(9)) s.what.but = (EditWords){w3, 1, 1};
            if (!dice(9)) { s.what.boxed = true; s.what.lo = d3(-9., -9., 0.); s.what.hi = d3(9., 9., 9.); }
            if (!dice(9)) { s.what.faces = true; s.what.facing = near[0]; s.what.lean = from(5., 120.); }
            if (!dice(9)) s.what.loop = true;
            if (!dice(12)) s.what.ring = true;
            if (!dice(9)) s.what.grow = dice(3);
            s.to.near = (D3s){near + 1, dice(2), 1};
            s.name = dice(3) ? dice(2) ? "a" : "b" : NULL;
            s.by = from(-.3, .5); s.n = 1 + dice(4); s.axis = dice(3); s.each = dice(3) == 0; s.round = from(0., 1.); s.twist = (int32_t)dice(5) - 2; s.above = dice(2);
            if (s.is == EDIT_INSET || s.is == EDIT_BEVEL || s.is == EDIT_SLIDE || s.is == EDIT_WELD || s.is == EDIT_CREASE) s.by = from(.001, .2);
            if (s.is == EDIT_INSET && dice(2)) s.deep = from(-.2, .2);
            if (s.is == EDIT_EXTRUDE) { s.size = from(.2, 1.4); s.turn = dice(2) ? from(-60., 60.) : 0.; if (!dice(4)) s.path = (D3s){path, 1 + dice(3), 3}; if (!dice(3)) { s.has_way = true; } }
            s.way = dway(near[1]);
            if (s.is == EDIT_FLATTEN) s.has_way = dice(2);
            if (s.is == EDIT_LOOP) { at[0] = .3; at[1] = .8; }
            s.at = (Reals){at, 1 + dice(2), 2};
            if (s.is == EDIT_LOOP || s.is == EDIT_CUT || dice(2)) { } else s.at.n = 0;
            s.xf = xf_at(dmul(near[0], .3), d3(from(-20., 20.), 0., 0.));
            if (s.is == EDIT_MOVE) s.soft = dice(3) ? 0. : from(.1, 1.);
            if (s.is == EDIT_WARP) { s.warp = (WarpHow)dice(3); s.by = s.warp == WARP_TAPER ? from(.2, 1.) : from(-60., 60.); }
            if (s.is == EDIT_SMOOTH) s.n = 1;
            if (s.is == EDIT_ADD) s.with = &with;
            if (getenv("SHOW")) printf("%u.%u %s %s%s by %g n %u\n", t, k, EDIT_NAMES[s.is], w1[0], s.each ? " each" : "", s.by, s.n);
            // What does not go leaves nothing to go on with: it is tried on a copy.
            EditMesh now = edit_copy(&m, &e);
            const Why why = edit_step(&m, &now, &s);
            if (why) { not++; continue; }
            went++;
            const bool opens = s.is == EDIT_DELETE || s.is == EDIT_KEEP || s.is == EDIT_WELD || s.is == EDIT_MERGE || s.is == EDIT_MIRROR || s.is == EDIT_ARRAY || s.is == EDIT_FILL;
            const Report r = by_number(&m, &now);
            if (opens) shut = r.closed && !r.crowded;
            else if (shut && (r.open || r.flipped)) { SAY("%u.%u %s of %s%s%s opens what was closed: %zu open, %zu flipped, %zu crowded", t, k, EDIT_NAMES[s.is], w1[0], s.each ? ", each" : "", s.path.n ? ", path" : "", r.open, r.flipped, r.crowded); break; }
            if (!r.closed || r.crowded) shut = false;
            const Mesh out = edit_closed(&m, &now);
            const char *wrong = mesh_wrong(&out);
            if (wrong) { SAY("%u.%u %s: %s", t, k, EDIT_NAMES[s.is], wrong); break; }
            e = now;
        }
        mem_close(&m);
    }
    printf("wild: %zu went, %zu did not, %d wrong\n", went, not, bad);
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "words")) words();
    else if (n > 3 && !strcmp(a[1], "wild")) wild((uint32_t)atoi(a[2]), (uint32_t)atoi(a[3]));
    else known();
    return bad != 0;
}
