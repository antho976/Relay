// Lines drawn tight by themselves, with no Rust and no door round them (check.sh).
//   test lies          a cord and a strap round a pole, a loop, two that cross, one with slack, one with a free end: where each lies is reckoned here anew, and it is the same on one thread and on five
//   test wrongs        what cannot be is said, each by its own name, and what can be is not
//   test spoilt <n>    n bundles of lines at random over, in and through things: each comes back with numbers in it, and nothing is touched that is not its own
//   test race <n>      n bundles at once from as many threads
// run: lies
// run: wrongs
// run: spoilt 24
// threads: race 4
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cord/cord.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return next(s) / 16777216.; }
static void must(bool ok, const char *what) { if (!ok) { printf("BAD: %s\n", what); exit(1); } }
enum { ROUND = 48 };
static void face(Mem *m, Mesh *o, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, o->corners, a); PUSH(m, o->corners, b); PUSH(m, o->corners, c); PUSH(m, o->from, (uint32_t)o->corners.n); }
/// A pole along z about (x, y), closed.
static const Mesh *pole(Mem *m, double x, double y, double r, double long_) {
    LIST(Mesh, Meshes);
    Meshes one = {0};
    PUSH(m, one, ((Mesh){0}));
    Mesh *o = &AT(one, 0);
    PUSH(m, o->from, 0);
    for (int e = 0; e < 2; e++) for (uint32_t k = 0; k < ROUND; k++) { const double w = k * 2. * 3.14159265358979 / 48.; PUSH(m, o->at, v3((float)(x + r * cos(w)), (float)(y + r * sin(w)), (float)((e - .5) * long_))); }
    PUSH(m, o->at, v3((float)x, (float)y, (float)(-.5 * long_))); PUSH(m, o->at, v3((float)x, (float)y, (float)(.5 * long_)));
    for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t l = (k + 1) % ROUND;
        face(m, o, k, l, ROUND + l); face(m, o, k, ROUND + l, ROUND + k);
        face(m, o, l, k, 2 * ROUND); face(m, o, ROUND + k, ROUND + l, 2 * ROUND + 1);
    }
    return o;
}
static CordThing thing(Mem *m, const Mesh *of) { CordThing t = {.of = of}; for (size_t i = 0; i + 1 < of->from.n; i++) PUSH(m, t.piece, 0); return t; }
static CordLine wound(Mem *m, double R, double turns, double pitch, double phase, double r) {
    CordLine l = {.r = r};
    const size_t n = place(turns * 10.);
    for (size_t k = 0; k <= n; k++) { const double t = (double)k / (double)n * turns, w = t * 2. * 3.14159265358979 + phase; PUSH(m, l.at, d3(R * cos(w), R * sin(w), (t - turns / 2.) * pitch)); PUSH(m, l.pin, !k || k == n); }
    return l;
}
static CordLine ring(Mem *m, double x, double R, double r) {
    CordLine l = {.r = r, .closed = true};
    for (int k = 0; k < 12; k++) { const double w = k * 2. * 3.14159265358979 / 12.; PUSH(m, l.at, d3(x + R * cos(w), R * sin(w), 0.)); PUSH(m, l.pin, 0); }
    return l;
}
static CordLine two(Mem *m, D3 a, D3 b, double r, int pins) { CordLine l = {.r = r}; PUSH(m, l.at, a); PUSH(m, l.at, b); PUSH(m, l.pin, (pins & 1) > 0); PUSH(m, l.pin, pins > 1); return l; }
static CordRun laid(Mem *m, const CordLines *l, const CordThings *on, unsigned threads, CordWrongs *wrong) {
    CordRun o;
    must(!cord_lay(m, l, on, &(CordHow){.stiff = 1., .grip = .5, .press = .05, .threads = threads}, &o, wrong), "refused");
    must(o.first.n == l->n + 1 && AT(o.first, l->n) == o.at.n && o.out.n == o.at.n && o.side.n == o.at.n && o.along.n == o.at.n && o.press.n == o.at.n && o.off.n == o.at.n && o.on.n == o.at.n, "lists of unlike length");
    for (size_t i = 0; i < o.at.n; i++) must(isfinite(dlen(o.at.p[i])) && fabs(dlen(wide(o.out.p[i])) - 1.) < 1e-3 && fabs(dlen(wide(o.side.p[i])) - 1.) < 1e-3 && isfinite(o.press.p[i]) && isfinite(o.along.p[i]) && !isnan(o.off.p[i]), "what is no number");
    return o;
}
/// The same on one thread and on five.
static CordRun twice(Mem *m, const CordLines *l, const CordThings *on, CordWrongs *wrong) {
    const CordRun a = laid(m, l, on, 1, wrong), b = laid(m, l, on, 5, wrong);
    must(a.at.n == b.at.n && !memcmp(a.at.p, b.at.p, a.at.n * sizeof(D3)) && !memcmp(a.press.p, b.press.p, a.at.n * sizeof(double)), "another answer on more threads");
    return a;
}
static double far_from_axis(D3 p) { return sqrt(p.c[0] * p.c[0] + p.c[1] * p.c[1]); }
static void lies(void) {
    Mem own, *m = &own;
    mem_open(m);
    const double R = .03, r = .0025;
    CordThings on = {0};
    CordWrongs wrong;
    PUSH(m, on, thing(m, pole(m, 0., 0., R, .3)));
    {   // round a pole: on it all the way, as far as the pins let it, and its turns beside each other
        CordLines l = {0};
        PUSH(m, l, wound(m, .036, 5., .0052, 0., r));
        const CordRun o = twice(m, &l, &on, &wrong);
        must(!wrong.n, "a good winding is found fault with");
        size_t touch = 0;
        double near_ = 1.;
        for (size_t i = 0; i < o.at.n; i++) {
            const double d = far_from_axis(o.at.p[i]) - R - r;
            must(d > -.15 * r, "in the pole");
            touch += d < .1 * r;
            for (size_t j = 0; j < i; j++) if (fabs(o.along.p[i] - o.along.p[j]) > 4. * r) near_ = least(near_, dlen(dsub(o.at.p[i], o.at.p[j])));
        }
        must((double)touch > .93 * (double)o.at.n, "off the pole");
        must(near_ > 1.75 * r, "turns in each other");
        printf("%zu places, %zu on the pole, turns %.2f r apart\n", o.at.n, touch, near_ / r);
    }
    {   // a strap: its broad side on the pole
        CordLines l = {0};
        CordLine a = wound(m, .036, 3., .03, 0., .001);
        a.wide = .02;
        PUSH(m, l, a);
        const CordRun o = twice(m, &l, &on, &wrong);
        must(!wrong.n, "a good strap is found fault with");
        for (size_t i = 20; i + 20 < o.at.n; i++) for (int k = -1; k < 2; k++) {
            const double d = far_from_axis(dadd(o.at.p[i], dmul(wide(o.side.p[i]), k * .009))) - R - .001;
            must(d > -.0003 && d < .0008, "a strap on its edge");
        }
    }
    {   // a loop closes on it
        CordLines l = {0};
        PUSH(m, l, ring(m, .004, .05, r));
        const CordRun o = twice(m, &l, &on, &wrong);
        must(!wrong.n, "a good loop is found fault with");
        const double long_ = AT(o.along, o.at.n - 1);
        must(fabs(long_ / (2. * 3.14159265358979 * (R + r)) - 1.) < .03, "a loop that is not tight");
    }
    {   // two across each other: the one laid outside is outside where they cross
        CordLines l = {0};
        CordLine a = wound(m, .034, 1.5, .02, 0., r), b = wound(m, .041, 1.5, -.02, .8, r);
        PUSH(m, l, a); PUSH(m, l, b);
        const CordRun o = twice(m, &l, &on, &wrong);
        must(!wrong.n, "two that cross are found fault with");
        size_t over = 0, under = 0;
        for (size_t i = 0; i < AT(o.first, 1); i++) for (size_t j = AT(o.first, 1); j < o.at.n; j++) {
            const double d = dlen(dsub(o.at.p[i], o.at.p[j]));
            must(d > 1.75 * r, "two lines in each other");
            if (d < 2.1 * r && fabs(far_from_axis(o.at.p[i]) - far_from_axis(o.at.p[j])) > r) *(far_from_axis(o.at.p[j]) > far_from_axis(o.at.p[i]) ? &over : &under) += 1;
        }
        must(over && !under, "what was laid over lies under");
    }
    {   // slack hangs, as much longer as was asked, its middle lowest; a free end hangs down
        const CordThings none = {0};
        CordLines l = {0};
        CordLine a = two(m, d3(0., 0., 1.), d3(1., 0., 1.), .004, 3);
        a.slack = .1;
        PUSH(m, l, a);
        const CordRun o = twice(m, &l, &none, &wrong);
        must(!wrong.n && fabs(AT(o.along, o.at.n - 1) - 1.1) < .01, "not as long as was asked");
        double low = 1.;
        size_t where = 0;
        for (size_t i = 0; i < o.at.n; i++) if (o.at.p[i].c[2] < low) { low = o.at.p[i].c[2]; where = i; }
        must(low < .87 && low > .7 && where > o.at.n * 2 / 5 && where < o.at.n * 3 / 5, "it does not hang as a rope does");
        CordLines f = {0};
        PUSH(m, f, two(m, d3(0., 0., 1.), d3(.4, 0., 1.), .004, 1));
        const CordRun q = twice(m, &f, &none, &wrong);
        must(!wrong.n && q.at.p[q.at.n - 1].c[2] < .65, "a free end that does not hang");
        printf("slack hangs %.3f deep, a free end %.3f\n", 1. - low, 1. - q.at.p[q.at.n - 1].c[2]);
    }
    mem_close(m);
}
static void says(Mem *m, CordLine l, const CordThings *on, int kind, const char *what) {
    CordLines all = {0};
    CordWrongs w;
    PUSH(m, all, l);
    (void)laid(m, &all, on, 2, &w);
    must(kind < 0 ? !w.n : w.n == 1 && w.p[0].kind == (CordKind)kind, what);
}
static void wrongs(void) {
    Mem own, *m = &own;
    mem_open(m);
    CordThings one = {0}, gap = {0};
    PUSH(m, one, thing(m, pole(m, 0., 0., .03, .3)));
    PUSH(m, gap, AT(one, 0)); PUSH(m, gap, thing(m, pole(m, 0., .061, .03, .3)));
    says(m, two(m, d3(-.1, 0., 0.), d3(.1, 0., 0.), .0025, 3), &one, CORD_THROUGH, "through the middle and not told");
    says(m, two(m, d3(-.1, .005, 0.), d3(.1, .005, 0.), .0025, 3), &one, -1, "beside the middle and told");
    says(m, two(m, d3(-.1, .0305, 0.), d3(.1, .0305, 0.), .0025, 3), &gap, CORD_IN, "no room and not told");
    says(m, two(m, d3(-.1, .0305, 0.), d3(.1, .0305, 0.), .0005, 3), &gap, -1, "room enough and told");
    says(m, ring(m, .3, .05, .0025), &one, CORD_NOTHING, "a loop round nothing and not told");
    says(m, two(m, d3(.2, 0., 0.), d3(.3, 0., 0.), .0025, 0), &one, CORD_LOST, "held by nothing and not told");
    // Ends within the wood, tucked in, are no fault.
    CordLine in = wound(m, .036, 2., .006, 0., .0025);
    in.at.p[0] = d3(.02, 0., -.006); in.at.p[in.at.n - 1] = d3(.02, 0., .006);
    says(m, in, &one, -1, "tucked ends are told");
    printf("each is told, and no more\n");
    mem_close(m);
}
static void spoilt(uint32_t seed, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    CordThings on = {0};
    CordLines l = {0};
    for (size_t k = next(&seed) % 3; k > 0; k--) PUSH(m, on, thing(m, pole(m, real(&seed) * .1, real(&seed) * .1, .01 + .03 * real(&seed), .1)));
    for (size_t k = 1 + next(&seed) % 3; k > 0; k--) {
        CordLine a = {.r = .002 + .006 * real(&seed), .wide = next(&seed) % 3 ? 0. : .03 * real(&seed), .slack = next(&seed) % 3 ? 0. : .5 * real(&seed), .closed = next(&seed) % 4 == 0};
        for (size_t n = 3 + next(&seed) % 6; n > 0; n--) { PUSH(m, a.at, d3(real(&seed) * .2 - .05, real(&seed) * .2 - .05, real(&seed) * .1 - .05)); PUSH(m, a.pin, next(&seed) % 4 == 0); }
        PUSH(m, l, a);
    }
    CordWrongs w;
    (void)laid(m, &l, &on, threads, &w);
    mem_close(m);
}
static void *raced(void *of) { for (uint32_t i = 0; i < 6; i++) spoilt(i * 7u + 1u, 2); return of; }
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "lies";
    const size_t n = argc > 2 ? (size_t)atoi(argv[2]) : 100;
    if (!strcmp(what, "lies")) lies();
    else if (!strcmp(what, "wrongs")) wrongs();
    else if (!strcmp(what, "spoilt")) { for (size_t i = 0; i < n; i++) spoilt((uint32_t)i, 1 + (unsigned)(i % 3)); printf("%zu bundles\n", n); }
    else if (!strcmp(what, "race")) {
        pthread_t t[16];
        const size_t k = n < 16 ? n : 16;
        for (size_t i = 0; i < k; i++) must(!pthread_create(&t[i], NULL, raced, NULL), "no thread");
        for (size_t i = 0; i < k; i++) pthread_join(t[i], NULL);
        printf("%zu at once\n", k);
    } else return 2;
    return 0;
}
