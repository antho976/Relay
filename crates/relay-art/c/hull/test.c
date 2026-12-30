// First rough shapes from pictures by themselves, for the tools that find memory errors and threads that clash (check.sh). The things are formulas, so that their pictures and how far the volume is off are known.
//   test shapes        a ball, a post, a box, a ring, a beast on four legs, from one to four pictures: how much of the two bodies is the same, no less than it was; each outline is covered; what is
//                      guessed is said; closed, and the same on one thread and on three
//   test cameras       pictures of another size and place, from near by, aslant, from above: laid over each other all the same; cameras that are given
//   test said          sizes, sides that contradict each other, a picture cut off at its edge, two of the same side: told
//   test spoilt <n>    n bodies with their numbers changed: refused with a reason, or made
//   test race <n>      n threads at once
// run: shapes
// run: cameras
// run: said
// run: spoilt 60
// threads: race 3
#include <float.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "hull/in.h"
#include "ask/look.h"
#include "file/png.h"
#include "photo/photo.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
#define LOST(...) do { printf(__VA_ARGS__); printf("\n"); exit(1); } while (0)
static double ball(D3 p, D3 at, D3 r) { double s = 0.; for (int k = 0; k < 3; k++) s += (p.c[k] - at.c[k]) * (p.c[k] - at.c[k]) / r.c[k] / r.c[k]; return s; }
static bool box_(D3 p, D3 lo, D3 hi) { bool in = true; for (int k = 0; k < 3; k++) in = in && p.c[k] >= lo.c[k] && p.c[k] <= hi.c[k]; return in; }
static bool a_ball(D3 p) { return ball(p, d3(0., 0., .5), d3(.5, .5, .5)) <= 1.; }
static bool a_post(D3 p) { return p.c[0] * p.c[0] + p.c[1] * p.c[1] <= .0225 && p.c[2] >= 0. && p.c[2] <= 1.; }
static bool a_box(D3 p) { return box_(p, d3(-.3, -.2, 0.), d3(.3, .2, .5)); }
static bool a_ring(D3 p) { const double r = hypot(p.c[0], p.c[2] - .5) - .4; return r * r + p.c[1] * p.c[1] <= .01; }
static bool a_beast(D3 p) {
    if (ball(p, d3(0., 0., .55), d3(.16, .45, .17)) <= 1. || ball(p, d3(0., -.5, .8), d3(.1, .2, .11)) <= 1.) return true;
    for (int k = 0; k < 4; k++) {
        const double x = k % 2 ? .1 : -.1, y = k / 2 ? .3 : -.3;
        if (hypot(p.c[0] - x, p.c[1] - y) <= .04 && p.c[2] >= 0. && p.c[2] <= .5) return true;
        if (box_(p, d3(x - .04, y - .12, 0.), d3(x + .04, y + .04, .06))) return true;
    }
    return false;
}
/// A picture of it, `side` pixels, seen from there; `near`: a lens so many of its sizes off, 0: from far. `at`: the middle in shares of the picture, `large`: how much of it a metre is.
typedef bool (*Is)(D3 p);
typedef struct { const char *name, *side; double turn, tilt, near, at[2], large; } Seen_;
static Bytes drawn(Mem *m, Is is, const Seen_ *s, size_t side) {
    enum { DEEP = 160 };
    Bytes px = {0};
    SIZED(m, px, side * side * 4);
    const double a = s->turn * M_PI / 180., b = s->tilt * M_PI / 180., large = s->large > 0. ? s->large : .6, u0 = s->at[0] > 0. ? s->at[0] : .5, v0 = s->at[1] > 0. ? s->at[1] : .5;
    const D3 r = d3(cos(a), sin(a), 0.), back = d3(sin(a) * cos(b), -cos(a) * cos(b), sin(b)), up = d3(-sin(a) * sin(b), cos(a) * sin(b), cos(b)), mid = d3(0., 0., .5);
    for (size_t i = 0; i < side * side; i++) {
        const double x = (((double)(i % side) + .5) / (double)side - u0) / large, y = (v0 - ((double)(i / side) + .5) / (double)side) / large;
        bool in = false;
        for (int k = 0; k < DEEP && !in; k++) {
            const double z = ((double)k + .5) / (double)DEEP * 2. - 1., by = s->near > 0. ? (s->near - z) / s->near : 1.;
            in = is(dadd(mid, dadd(dmul(back, z), dadd(dmul(r, x * by), dmul(up, y * by)))));
        }
        const uint8_t c[4] = {in ? 200 : 0, in ? 120 : 0, in ? 60 : 0, in ? 255 : 0};
        copy(&AT(px, i * 4), c, 4);
    }
    Bytes o = {0}; Wrong w;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)side, .high = (uint32_t)side, .kind = PNG_RGBA, .bits = 8}, px.p, px.n, &o, &w)) give_up("a test's own picture");
    return o;
}
static const Json *says(Mem *m, const char *t) { Json *j = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *j); JsonWrong w; if (!json_read(m, t, strlen(t), j, &w)) give_up("a test's own JSON"); return j; }
static HewnPic pic(Mem *m, Is is, const Seen_ *s, size_t side) {
    const Bytes f = drawn(m, is, s, side);
    const char *lens = s->near > 0. ? SAY(", \"lens\": %.17g", s->near * (s->large > 0. ? s->large : .6) * 36.) : "";
    return (HewnPic){.name = s->name, .path = s->name, .file = f.p, .n = f.n, .says = says(m, s->side ? SAY("{\"turn\": \"%s\"%s}", s->side, lens) : SAY("{\"turn\": %g, \"tilt\": %g%s}", s->turn, s->tilt, lens))};
}
static HewnAsk ask_of(Mem *m, Is is, const Seen_ *s, size_t n, double high) {
    HewnAsk a = {.size = {0., 0., high}, .mirror = -1, .round = -1.};
    for (size_t i = 0; i < n; i++) { const HewnPic p = pic(m, is, &s[i], 160 + 24 * i); PUSH(m, a.pics, p); }
    return a;
}
static double value(const Grid *g, D3 p) { return (double)grid_value(g, v3((float)p.c[0], (float)p.c[1], (float)p.c[2])); }
/// What they share of all that either has, their middles along y laid on each other. `slide`: how far apart they may still lie, which two slanted pictures leave open.
static double same(Mem *m, const RHewn *h, Is is, double slide) {
    const Grid g = hewn_grid(m, h, 1. / 80., 200., 2, NULL);
    double best = 0., lo = 9., hi = -9.;
    for (double x = -.79; x < .8; x += .02) for (double y = -.79; y < .8; y += .01) for (double z = -.09; z < 1.1; z += .02) if (is(d3(x, y, z))) { lo = least(lo, y); hi = most(hi, y); }
    const double its = (h->lo.c[1] + h->hi.c[1]) / 2. - (lo + hi) / 2.;
    for (double by = its - slide; by <= its + slide + 1e-9; by += .02) {
        double both = 0., any = 0.;
        for (double x = -.79; x < .8; x += .02) for (double y = -.79; y < .8; y += .02) for (double z = -.09; z < 1.1; z += .02) {
            const D3 p = d3(x, y, z);
            bool in = true;
            for (int k = 0; k < 3; k++) { const double q = (p.c[k] + (k == 1 ? by : 0.) - (double)g.lo.c[k]) / (double)g.cell; in = in && q > 1. && q < (double)g.n[k] - 2.; }
            in = in && value(&g, d3(x, y + by, z)) < 0.;
            const bool t = is(p);
            both += in && t; any += in || t;
        }
        best = most(best, any > 0. ? both / any : 0.);
    }
    return best;
}
static uint64_t sum(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t made(Mem *m, const RHewn *h, unsigned threads) {
    Mesh o = {0};
    Why why = hewn_made(m, h, threads, &o);
    if (why) LOST("not made: %s", why);
    if ((why = mesh_wrong(&o))) LOST("a wrong mesh: %s", why);
    for (size_t i = 0; i < o.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(o.at.p[i].c[k])) LOST("a point nowhere");
    const Net n = net_of(m, &o, 1);
    V3 where;
    if (!net_closed(&n, 1, &where)) LOST("open at %g %g %g", (double)where.c[0], (double)where.c[1], (double)where.c[2]);
    return sum(sum(1, o.at.p, o.at.n * sizeof *o.at.p), o.corners.p, o.corners.n * sizeof *o.corners.p);
}
static RHewn seen(Mem *m, const HewnAsk *a, HewnSaid *said) {
    RHewn h; const char *why = NULL;
    if (!hewn_seen(m, a, 2, &h, said, &why)) LOST("not seen: %s", why);
    return h;
}
static bool told(const HewnSaid *s, const char *word) { for (size_t i = 0; i < s->notes.n; i++) if (strstr(s->notes.p[i], word)) return true; return false; }

static const Seen_ FRONT = {.name = "front", .side = "front"}, RIGHT = {.name = "right", .side = "right", .turn = -90.}, TOP = {.name = "top", .side = "top", .tilt = 90.}, HALF = {.name = "half", .turn = 45.};
typedef struct { const char *name; Is is; double least_[4]; } Known;      // by front; front and right; those and top; and 45 degrees
static const Known THINGS[] = {{"ball", a_ball, {.8, .95, .95, .95}}, {"post", a_post, {.7, .9, .9, .9}}, {"box", a_box, {.57, .76, .95, .95}}, {"ring", a_ring, {.79, .87, .77, .9}}, {"beast", a_beast, {.15, .82, .81, .85}}};
static void shapes(void) {
    const Seen_ all[4] = {FRONT, RIGHT, TOP, HALF};
    for (size_t t = 0; t < sizeof THINGS / sizeof *THINGS; t++) for (size_t n = 1; n <= 4; n++) {
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        const HewnAsk a = ask_of(m, THINGS[t].is, all, n, THINGS[t].is == a_box ? .5 : THINGS[t].is == a_beast ? .91 : 1.);
        HewnSaid said;
        RHewn h = seen(m, &a, &said);
        const double is = same(m, &h, THINGS[t].is, 0.);
        h.fine = .012;
        printf("%s, %zu: %.2f\n", THINGS[t].name, n, floor(is * 50.) / 50.);
        if (getenv("NOTES")) for (size_t i = 0; i < said.notes.n; i++) printf("   %s\n", said.notes.p[i]);
        if (is < THINGS[t].least_[n - 1]) LOST("%s of %zu pictures: only %.3f of it is right", THINGS[t].name, n, is);
        const Grid g = hewn_grid(m, &h, 1. / 80., 200., 2, NULL);
        for (size_t i = 0; i < h.views.n; i++) { double past; const double c = hewn_covers(m, &g, &h.views.p[i], &past); if (c < .97 || past > .03) LOST("%s of %zu pictures: %.3f of outline %zu is covered, %.3f past it", THINGS[t].name, n, c, i, past); }
        if (n == 1 && !told(&said, "depth")) LOST("a guessed depth is not said");
        if (n == 2 && !told(&said, "oval")) LOST("a guessed roundness is not said");
        if (n > 2 && THINGS[t].is == a_box && h.round > .55) LOST("a box is round=%g by its top", h.round);
        if (n == 3 && THINGS[t].is == a_post && h.round < .9) LOST("a post is round=%g by its top", h.round);
        if (made(m, &h, 1) != made(m, &h, 3)) LOST("not the same on one thread and on three");
        mem_close(&own);
    }
}
static void cameras(void) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    // Each picture has the thing as large and where it likes.
    const Seen_ odd[3] = {{.name = "front", .side = "front", .at = {.4, .55}, .large = .5}, {.name = "right", .side = "right", .turn = -90., .at = {.55, .45}, .large = .62}, {.name = "top", .side = "top", .tilt = 90., .at = {.5, .5}, .large = .7}};
    HewnAsk a = ask_of(m, a_beast, odd, 3, .91);
    HewnSaid said;
    RHewn h = seen(m, &a, &said);
    double is = same(m, &h, a_beast, 0.);
    printf("moved: %.2f\n", floor(is * 50.) / 50.);
    if (is < .75) LOST("pictures of other sizes: only %.3f of it is right", is);
    // From four of its sizes off, as a photograph is taken.
    const Seen_ near[2] = {{.name = "front", .side = "front", .near = 4.}, {.name = "right", .side = "right", .turn = -90., .near = 4.}};
    a = ask_of(m, a_post, near, 2, 1.);
    h = seen(m, &a, &said);
    is = same(m, &h, a_post, 0.);
    printf("near: %.2f\n", floor(is * 50.) / 50.);
    if (is < .9) LOST("from near by: only %.3f of it is right", is);
    // Aslant: from the side and from above.
    const Seen_ slant[2] = {FRONT, {.name = "slant", .turn = 50., .tilt = 25.}};
    a = ask_of(m, a_ball, slant, 2, 1.);
    h = seen(m, &a, &said);
    is = same(m, &h, a_ball, .1);
    printf("aslant: %.2f\n", floor(is * 50.) / 50.);
    if (is < .85) LOST("aslant: only %.3f of it is right", is);
    // One alone, its mirror image beside it.
    const Seen_ one = {.name = "slant", .turn = 40.};
    a = ask_of(m, a_box, &one, 1, .5); a.mirror = 1;
    h = seen(m, &a, &said);
    if (h.views.n != 2 || h.first == h.second) LOST("a slanted picture has no mirror image");
    // Given cameras: those that were found before, and no size.
    const Seen_ two[2] = {FRONT, RIGHT};
    a = ask_of(m, a_beast, two, 2, .91);
    const RHewn was = seen(m, &a, &said);
    for (size_t i = 0; i < 2; i++) { a.pics.p[i].has = true; a.pics.p[i].eye = was.views.p[i]; a.pics.p[i].eye.loops = (RD2sList){0}; a.pics.p[i].says = NULL; }
    a.size[2] = 0.;
    h = seen(m, &a, &said);
    is = same(m, &h, a_beast, 0.);
    printf("given: %.2f\n", floor(is * 50.) / 50.);
    if (is < .6) LOST("given cameras: only %.3f of it is right", is);
    (void)made(m, &h, 2);
    // Nowhere farther out than its named places are, where the outlines ask for no more.
    for (size_t i = 0; i < 2; i++) { a.pics.p[i].lo = d3(-.14, -.7, 0.); a.pics.p[i].hi = d3(.14, .45, .91); }
    h = seen(m, &a, &said);
    if (h.hi.c[1] - h.lo.c[1] > 1.4) LOST("it is %g long, though its named places are 1.15 apart", h.hi.c[1] - h.lo.c[1]);
    // Wherever it lies since, its picture is laid over it.
    RAssetRecipe asset = {.name = recipe_words("SM_A")};
    ROp *op = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *op);
    RSolid *solid = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *solid);
    *op = (ROp){.is = OP_HEWN, .hewn = was};
    *solid = (RSolid){.is = SOLID_MODEL, .model = op};
    RPart part = {.shape = {.is = SHAPE_SOLID, .solid = solid}, .xf = xf_none()};
    part.xf.m[0][0] = part.xf.m[1][1] = 0.; part.xf.m[0][1] = -2.; part.xf.m[1][0] = 2.; part.xf.m[2][2] = 2.; part.xf.m[0][3] = 5.;
    PUSH(m, asset.parts, part);
    PhotoClay by;
    if (!photo_by_clay(&asset, "right", 184., 184., NULL, &by) || !by.made || photo_by_clay(&asset, "left", 184., 184., NULL, &by)) LOST("a picture it was made from is not known by its name");
    (void)photo_by_clay(&asset, "right", 184., 184., NULL, &by);
    Mesh o = {0};
    if (hewn_made(m, &was, 2, &o)) LOST("not made");
    double lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    for (size_t i = 0; i < o.at.n; i++) { float q[2]; eye_saw(&by.eye, xf_point(&part.xf, o.at.p[i]), q); for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], (double)q[k] * 184.); hi[k] = most(hi[k], (double)q[k] * 184.); } }
    for (size_t l = 0; l < was.views.p[1].loops.n; l++) for (size_t i = 0; i < was.views.p[1].loops.p[l].n; i++) for (int k = 0; k < 2; k++) { const double x = was.views.p[1].loops.p[l].p[i].c[k]; if (x < lo[k] - 1.5 || x > hi[k] + 1.5) LOST("its picture does not lie over it: %g is not within %g to %g", x, lo[k], hi[k]); }
    mem_close(&own);
}
static void refused(Mem *m, const HewnAsk *a, const char *word) {
    RHewn h; HewnSaid said; const char *why = NULL;
    if (hewn_seen(m, a, 1, &h, &said, &why)) LOST("not refused: %s", word);
    if (!why || !strstr(why, word)) LOST("refused for another reason than \"%s\": %s", word, why ? why : "none");
}
static void sayings(void) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    HewnSaid said;
    const Seen_ two[2] = {FRONT, RIGHT};
    HewnAsk a = ask_of(m, a_ball, two, 2, 0.);
    (void)seen(m, &a, &said);
    if (!told(&said, "its size")) LOST("a guessed size is not said");
    // The same side twice, a side nobody knows, a size that no picture shows, nothing in the picture.
    const Seen_ again[2] = {FRONT, FRONT};
    a = ask_of(m, a_ball, again, 2, 1.);
    refused(m, &a, "the same side");
    a = ask_of(m, a_ball, &FRONT, 1, 1.);
    a.pics.p[0].says = says(m, "{\"turn\": \"north\"}");
    refused(m, &a, "turn is the side");
    a = ask_of(m, a_ball, &TOP, 1, 1.);
    refused(m, &a, "does not show height");
    a = ask_of(m, a_ball, &FRONT, 1, 1.);
    a.pics.p[0].n = 40;
    refused(m, &a, "front");
    a = ask_of(m, a_ball, two, 2, 1.);
    a.pics.p[1].says = says(m, "{}");
    refused(m, &a, "which side");
    // A side that is not of the same thing, and one that runs out of its picture.
    a = ask_of(m, a_beast, two, 2, .91);
    const Seen_ ring = {.name = "right", .side = "right", .turn = -90.};
    a.pics.p[1] = pic(m, a_ring, &ring, 200);
    const Seen_ other = {.name = "top", .side = "top", .tilt = 90.};
    const HewnPic top = pic(m, a_beast, &other, 200);
    PUSH(m, a.pics, top);
    (void)seen(m, &a, &said);
    if (!told(&said, "than the others") && !told(&said, "no room")) LOST("sides that do not go together are not said");
    const Seen_ cut = {.name = "front", .side = "front", .at = {.5, .25}};
    a = ask_of(m, a_ball, &cut, 1, 1.);
    (void)seen(m, &a, &said);
    if (!told(&said, "runs out")) LOST("a picture that cuts it off is not said");
    mem_close(&own);
    printf("all said\n");
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static void spoilt(size_t many) {
    static const double ODD[] = {0., -1., 1e-9, 1e9, -1e9, 1e300, NAN, INFINITY, .5, 3.};
    size_t refused_ = 0;
    uint32_t s = 7;
    Mem own;
    mem_open(&own);
    const Seen_ all[3] = {FRONT, RIGHT, TOP};
    HewnSaid said;
    const HewnAsk a = ask_of(&own, a_beast, all, 3, .91);
    const RHewn was = seen(&own, &a, &said);
    for (size_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        RHewn h = was;
        h.views = (RHewnViews){0};
        for (size_t v = 0; v < was.views.n; v++) {
            RHewnView o = was.views.p[v];
            o.loops = (RD2sList){0};
            for (size_t l = 0; l < was.views.p[v].loops.n; l++) { D2s q = {0}; for (size_t k = 0; k < was.views.p[v].loops.p[l].n; k++) PUSH(m, q, was.views.p[v].loops.p[l].p[k]); PUSH(m, o.loops, q); }
            PUSH(m, h.views, o);
        }
        for (uint32_t times = 1 + next(&s) % 2; times--;) {
            RHewnView *v = &h.views.p[next(&s) % h.views.n];
            const double x = ODD[next(&s) % (sizeof ODD / sizeof *ODD)];
            const uint32_t k = next(&s) % 3;
            switch (next(&s) % 13) {
                case 0: v->right.c[k] = x; break; case 1: v->back.c[k] = x; break; case 2: v->from.c[k] = x; break; case 3: v->f = x; break; case 4: v->away = x; break;
                case 5: v->mid.c[k % 2] = x; break; case 6: h.lo.c[k] = x; break; case 7: h.hi.c[k] = x; break; case 8: h.round = x; break; case 9: h.fine = x; break;
                case 10: h.first = next(&s) % 5; break; case 11: h.second = h.first; h.deep = x; break;
                default: { D2s *l = &v->loops.p[next(&s) % v->loops.n]; l->p[next(&s) % l->n].c[k % 2] = x; }
            }
        }
        Mesh o = {0};
        const char *why = hewn_made(m, &h, 1, &o);
        if (why) refused_++; else if (mesh_wrong(&o)) LOST("a wrong mesh: %s", mesh_wrong(&o));
        mem_close(m);
    }
    mem_close(&own);
    printf("%zu spoilt, %zu refused\n", many, refused_);
}
static void *racing(void *of) {
    Mem own;
    mem_open(&own);
    const Seen_ two[2] = {FRONT, RIGHT};
    const HewnAsk a = ask_of(&own, a_beast, two, 2, .91);
    HewnSaid said;
    const RHewn h = seen(&own, &a, &said);
    *(uint64_t *)of = made(&own, &h, 3);
    mem_close(&own);
    return NULL;
}
static void race(size_t n) {
    enum { MOST = 8 };
    pthread_t t[MOST]; uint64_t is[MOST];
    if (n > MOST) n = MOST;
    for (size_t i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racing, &is[i])) give_up("no thread");
    for (size_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (size_t i = 1; i < n; i++) if (is[i] != is[0]) LOST("threads do not make the same");
    printf("%zu at once\n", n);
}
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : "shapes";
    const size_t many = n > 2 ? strtoul(a[2], NULL, 10) : 3;
    if (!strcmp(what, "shapes")) shapes(); else if (!strcmp(what, "cameras")) cameras(); else if (!strcmp(what, "said")) sayings();
    else if (!strcmp(what, "spoilt")) spoilt(many); else if (!strcmp(what, "race")) race(many); else return 1;
    return 0;
}
