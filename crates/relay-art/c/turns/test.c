// A part led past another, by itself for the checkers (check.sh), against what a pencil says.
//   test known         a bar that swings down on a table, a pin in its hole, a bolt in a groove too short, a hand that reaches and one that does not
//   test sheets        a table with a leaf on it, a leaf through a table, and what is too far off to be looked for
//   test many          the same on one thread and on three
//   test odd <n>       n pairs of spoilt bodies led along ways nobody would go: nothing is said that is no number, and no step that was not asked for
//   test long <n>      two balls of about n triangles each, one led through the other: for a clock
// run: known
// run: sheets
// run: odd 40
// threads: many
#include <stdio.h>
#include <stdlib.h>
#include "turns/turns.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static const double DEG = 3.14159265358979323846 / 180.;
static Mesh box(Mem *m, V3 lo, V3 hi) {
    static const uint32_t F[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    V3s p = {0}; Tris f = {0};
    for (int q = 0; q < 8; q++) PUSH(m, p, v3(q & 1 ? hi.c[0] : lo.c[0], q & 2 ? hi.c[1] : lo.c[1], q & 4 ? hi.c[2] : lo.c[2]));
    for (int t = 0; t < 12; t++) PUSH(m, f, ((Tri){{F[t * 3], F[t * 3 + 1], F[t * 3 + 2]}}));
    return mesh_of_tris(m, p, f);
}
/// A tube from -half to half along x, its ends closed.
static Mesh rod(Mem *m, float half, float r, uint32_t round_) {
    V3s p = {0}; Tris f = {0};
    for (uint32_t i = 0; i < round_; i++) for (int s = 0; s < 2; s++) { const double a = 360. * DEG * i / round_; PUSH(m, p, v3(s ? half : -half, r * (float)cos(a), r * (float)sin(a))); }
    PUSH(m, p, v3(-half, 0.f, 0.f)); PUSH(m, p, v3(half, 0.f, 0.f));
    for (uint32_t i = 0; i < round_; i++) {
        const uint32_t a = 2 * i, b = 2 * ((i + 1) % round_);
        PUSH(m, f, ((Tri){{a, a + 1, b + 1}})); PUSH(m, f, ((Tri){{a, b + 1, b}})); PUSH(m, f, ((Tri){{2 * round_, a, b}})); PUSH(m, f, ((Tri){{2 * round_ + 1, b + 1, a + 1}}));
    }
    for (size_t t = 0; t < f.n; t++) { const uint32_t w = f.p[t].v[1]; f.p[t].v[1] = f.p[t].v[2]; f.p[t].v[2] = w; }
    return mesh_of_tris(m, p, f);
}
static Mesh ball(Mem *m, V3 at, float r, uint32_t n) {
    V3s p = {0}; Tris f = {0};
    for (uint32_t i = 0; i <= n; i++) for (uint32_t k = 0; k < 2 * n; k++) { const double a = 180. * DEG * i / n, b = 180. * DEG * k / n; PUSH(m, p, v3(at.c[0] + r * (float)(sin(a) * cos(b)), at.c[1] + r * (float)(sin(a) * sin(b)), at.c[2] + r * (float)cos(a))); }
    for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < 2 * n; k++) {
        const uint32_t a = i * 2 * n + k, b = i * 2 * n + (k + 1) % (2 * n), c = a + 2 * n, d = b + 2 * n;
        if (i) PUSH(m, f, ((Tri){{a, c, b}}));
        if (i + 1 < n) PUSH(m, f, ((Tri){{b, c, d}}));
    }
    return mesh_of_tris(m, p, f);
}
/// Turned about a line along x through (0, y, z), and then moved.
static Xf swung(double degrees, double y, double z, V3 by) {
    const double c = cos(degrees * DEG), s = sin(degrees * DEG);
    return (Xf){{{1., 0., 0., (double)by.c[0]}, {0., c, -s, y - c * y + s * z + (double)by.c[1]}, {0., s, c, z - s * y - c * z + (double)by.c[2]}}};
}
static TurnsWay way(Mem *m, size_t steps, double degrees, double y, double z, V3 by) {
    TurnsWay o = {0};
    for (size_t i = 0; i < steps; i++) { const double t = (double)i / (double)(steps - 1); PUSH(m, o, swung(degrees * t, y, z, mul(by, (float)t))); }
    return o;
}
static TurnsPair led(Mem *m, const Mesh *a, const Mesh *b, TurnsWay w, float fine, unsigned what, unsigned threads) {
    const TurnsBody x = turns_body(m, a, fine, threads), y = turns_body(m, b, fine, threads);
    return turns_pair(m, &x, &y, w, .0002f, INFINITY, what, threads);
}
static void near_to(const char *what, double is, double want, double by) { if (!(fabs(is - want) <= by)) SAY("%s: %g, and it is %g\n", what, is, want); printf("%s %.4g\n", what, is); }

static void known(void) {
    Mem m;
    mem_open(&m);
    // A bar 20 mm thick, 400 long, its pin at its end 100 over a table: its lower edge meets that where .4 sin a + .01 cos a = .1.
    const Mesh bar = box(&m, v3(-.02f, 0.f, -.01f), v3(.02f, .4f, .01f)), table = box(&m, v3(-.5f, .05f, -.2f), v3(.5f, 1.f, -.1f));
    TurnsPair o = led(&m, &bar, &table, way(&m, 901, -45., 0., 0., v3(0.f, 0.f, 0.f)), .004f, TURNS_HITS, 1);
    if (!o.first.any || !o.worst.any || o.near.any || o.reach.any) SAY("a bar that meets a table does not\n");
    near_to("meets at", o.first.step * .05, 13.04, .15);
    near_to("its end goes in first", (double)o.first.a.c[1], .4, .001);
    // The table is 100 thick: nothing is deeper in it than 50, and the bar's end is there when .4 sin a + .01 cos a = .15.
    near_to("deepest", (double)o.worst.far, .05, .0003);
    near_to("is deepest at", o.worst.step * .05, 20.62, .8);
    for (size_t i = 0; i < 901; i++) if (o.in.p[i] != (i >= o.first.step)) SAY("step %zu: %d\n", i, o.in.p[i]);
    // No farther than that it comes near, and how near is known.
    o = led(&m, &bar, &table, way(&m, 201, -10., 0., 0., v3(0.f, 0.f, 0.f)), .004f, TURNS_HITS | TURNS_REACH, 1);
    if (o.first.any || o.worst.any || !o.near.any || !o.reach.any) SAY("a bar over a table meets it\n");
    near_to("stays off", (double)o.near.far, .1 - .4 * sin(10. * DEG) - .01 * cos(10. * DEG), 1e-4);
    near_to("the same as its reach", (double)o.reach.far, (double)o.near.far, 1e-4);
    // A pin in a block it fills, and goes on turning in: what was there from the start is no news. Drawn out of it neither; but led across it is.
    const Mesh pin = rod(&m, .05f, .005f, 48), block = box(&m, v3(-.03f, -.03f, -.03f), v3(.03f, .03f, .03f));
    o = led(&m, &pin, &block, way(&m, 361, 360., 0., 0., v3(0.f, 0.f, 0.f)), .001f, TURNS_HITS, 1);
    if (o.worst.any) SAY("a pin that turns in its hole is news, %g deep\n", (double)o.worst.far);
    o = led(&m, &pin, &block, way(&m, 361, 0., 0., 0., v3(.1f, 0.f, 0.f)), .001f, TURNS_HITS, 1);
    if (o.worst.any) SAY("a pin that is drawn out of its hole is news, %g deep\n", (double)o.worst.far);
    o = led(&m, &pin, &block, way(&m, 361, 0., 0., 0., v3(0.f, .02f, 0.f)), .001f, TURNS_HITS, 1);
    if (!o.worst.any) SAY("a pin led across its block is not\n");
    // As far from the block's side as from where the pin was: .03 - y = sqrt(y y + .005 .005) - .005.
    near_to("across the block", (double)o.worst.far, .012857, .0002);
    // A thing that is not there has no nearest place.
    const Mesh none = {0};
    o = led(&m, &none, &block, way(&m, 9, 90., 0., 0., v3(0.f, 0.f, 0.f)), .001f, 3, 1);
    if (o.first.any || o.worst.any || o.near.any || o.reach.any) SAY("nothing meets something\n");
    o = led(&m, &block, &none, way(&m, 9, 90., 0., 0., v3(0.f, 0.f, 0.f)), .001f, 3, 1);
    if (o.first.any || o.worst.any || o.near.any || o.reach.any) SAY("something meets nothing\n");
    mem_close(&m);
}
/// Sheets with an open edge: what is closed beside them is judged as without them, and what of them goes through a wall is told by itself.
static void sheets(void) {
    Mem m;
    mem_open(&m);
    const Mesh bar = box(&m, v3(-.02f, 0.f, -.01f), v3(.02f, .4f, .01f)), table = box(&m, v3(-.5f, .05f, -.2f), v3(.5f, 1.f, -.1f));
    const V3 at[4] = {v3(-.45f, .1f, -.06f), v3(.45f, .1f, -.05f), v3(.45f, .9f, -.18f), v3(-.45f, .9f, -.06f)};
    V3s p = {0}; Tris f = {0};
    for (int i = 0; i < 4; i++) PUSH(&m, p, at[i]);
    PUSH(&m, f, ((Tri){{0, 1, 2}})); PUSH(&m, f, ((Tri){{0, 2, 3}}));
    const Mesh leaf = mesh_of_tris(&m, p, f), *both[2] = {&table, &leaf};
    Mesh leafy = {0};
    for (int i = 0; i < 2; i++) mesh_add(&m, &leafy, both[i]);
    const TurnsWay w = way(&m, 401, -20., 0., 0., v3(0.f, 0.f, 0.f));
    const TurnsPair o = led(&m, &bar, &table, w, .004f, TURNS_HITS, 1), q = led(&m, &bar, &leafy, w, .004f, TURNS_HITS, 1);
    if (!o.worst.any || !q.worst.any) SAY("a bar that meets a table with a leaf on it does not\n");
    near_to("as deep beside a leaf", (double)q.worst.far, (double)o.worst.far, 1e-4);
    near_to("from the same step", q.first.step, o.first.step, 1.);
    if (!q.cross[1].any || o.cross[1].any || q.cross[0].any) SAY("a bar led through a leaf: %d %d %d\n", q.cross[1].any, o.cross[1].any, q.cross[0].any);
    // The leaf alone, led down through the table's top: no hit, and it is in from where its lowest corner is.
    const TurnsPair c = led(&m, &leaf, &table, way(&m, 201, 0., 0., 0., v3(0.f, 0.f, .2f)), .004f, TURNS_HITS, 1);
    if (c.worst.any || c.first.any || !c.cross[0].any) SAY("a leaf that crosses a table: %d %d %d\n", c.worst.any, c.first.any, c.cross[0].any);
    // What stays farther off than is asked is not looked for.
    const TurnsWay down = way(&m, 101, -10., 0., 0., v3(0.f, 0.f, 0.f));
    const TurnsBody x = turns_body(&m, &bar, .004f, 1), y = turns_body(&m, &table, .004f, 1);
    const TurnsPair near_ = turns_pair(&m, &x, &y, down, .0002f, .05f, TURNS_HITS, 1), far_ = turns_pair(&m, &x, &y, down, .0002f, .01f, TURNS_HITS, 1);
    if (!near_.near.any || far_.near.any || far_.worst.any) SAY("near within .05: %d, within .01: %d\n", near_.near.any, far_.near.any);
    near_to("over the table", (double)near_.near.far, .1 - .4 * sin(10. * DEG) - .01 * cos(10. * DEG), 1e-4);
    mem_close(&m);
}
static bool alike(const TurnsPair *a, const TurnsPair *b) {
    const TurnsAt *x[4] = {&a->first, &a->worst, &a->near, &a->reach}, *y[4] = {&b->first, &b->worst, &b->near, &b->reach};
    for (int i = 0; i < 4; i++) if (x[i]->any != y[i]->any || (x[i]->any && (x[i]->step != y[i]->step || x[i]->far != y[i]->far || memcmp(&x[i]->a, &y[i]->a, sizeof(V3)) || memcmp(&x[i]->b, &y[i]->b, sizeof(V3))))) return false;
    return a->in.n == b->in.n && !memcmp(a->in.p, b->in.p, a->in.n);
}
static void many(void) {
    Mem m;
    mem_open(&m);
    const Mesh a = ball(&m, v3(0.f, 0.f, 0.f), .1f, 30), b = ball(&m, v3(0.f, .3f, 0.f), .1f, 30);
    for (int k = 0; k < 3; k++) {
        const TurnsWay w = way(&m, 200, k == 1 ? 80. : 170., 0., .2, v3(0.f, k == 2 ? .1f : 0.f, 0.f));
        const TurnsPair one = led(&m, &a, &b, w, .004f, 3, 1), three = led(&m, &a, &b, w, .004f, 3, 3);
        if (!alike(&one, &three)) SAY("way %d is not the same on three threads\n", k);
    }
    mem_close(&m);
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static void odd(uint32_t n) {
    static const float OF[6] = {0.f, 1e-30f, 3.f, -2.f, NAN, INFINITY};
    uint32_t s = 5, hit = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Mesh of[2];
        for (int k = 0; k < 2; k++) {
            of[k] = next(&s) % 2 ? box(&m, v3(-.1f, -.1f, -.1f), v3(.1f, .1f, .1f)) : ball(&m, v3(0.f, .1f, 0.f), .1f, 3 + next(&s) % 5);
            for (uint32_t j = next(&s) % 4; j--;) { const uint32_t v = next(&s) % (uint32_t)of[k].at.n, c = next(&s) % 3; of[k].at.p[v].c[c] = next(&s) % 20 ? OF[next(&s) % 6] : 1e5f; }
            if (next(&s) % 4 == 0) of[k].corners.n -= 3 * (next(&s) % (uint32_t)(of[k].corners.n / 3 + 1));
        }
        const size_t steps = 2 + next(&s) % 60;
        // One number a statement: the two compilers take a call's arguments in different order.
        const double by = (double)(next(&s) % 800) - 400.;
        const double y = (double)(next(&s) % 100) * .01;
        const float along = (float)(next(&s) % 100) * .01f - .5f;
        const float up = next(&s) % 20 ? 0.f : 1e5f;
        const float fine = next(&s) % 2 ? .1f : .02f;
        const unsigned what = 1 + next(&s) % 3;
        const TurnsPair o = led(&m, &of[0], &of[1], way(&m, steps, by, y, 0., v3(0.f, along, up)), fine, what, 1);
        const TurnsAt *x[4] = {&o.first, &o.worst, &o.near, &o.reach};
        for (int k = 0; k < 4; k++) if (x[k]->any && (x[k]->step >= steps || !(x[k]->far >= 0.f) || !isfinite(x[k]->far))) SAY("%u: %d at step %u, %g\n", i, k, x[k]->step, (double)x[k]->far);
        hit += o.worst.any;
        mem_close(&m);
    }
    printf("%u pairs, %u of them meet\n", n, hit);
}
static void long_(uint32_t n) {
    Mem m;
    mem_open(&m);
    const uint32_t k = (uint32_t)sqrt(n / 4.);
    const Mesh a = ball(&m, v3(0.f, 0.f, 0.f), .1f, k), b = ball(&m, v3(0.f, .3f, 0.f), .1f, k);
    const TurnsPair o = led(&m, &a, &b, way(&m, 900, 180., .15, 0., v3(0.f, 0.f, 0.f)), .001f, 1, 3);
    printf("%zu triangles each, %g deep\n", a.corners.n / 3, (double)o.worst.far);
    mem_close(&m);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "known";
    if (!strcmp(what, "many")) many(); else if (!strcmp(what, "odd")) odd(argc > 2 ? (uint32_t)atoi(argv[2]) : 50); else if (!strcmp(what, "long")) long_(argc > 2 ? (uint32_t)atoi(argv[2]) : 100000); else if (!strcmp(what, "sheets")) sheets(); else known();
    printf("good\n");
    return 0;
}
