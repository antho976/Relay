// Flat outlines by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test asked <n>    n lots of outlines, crossing, nested and close by, each thing done to them; what comes out is closed and all numbers
//   test spoilt <n>   the same with points that are no numbers, beyond all measure, on each other, or none
//   test slices <n>   n bodies, some of them none, cut at heights of all kinds, by one thread and by four the same
//   test tangled <n>  arcs laid over each other by the hundred (what the fuzz found in an SVG's path, n times over): in seconds, and of far more the reason why not
//   test race <n>     n threads at once, each with outlines of its own: as when each is alone
// run: asked 1200
// run: spoilt 1200
// run: slices 60
// run: tangled 4
// threads: slices 12
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include "flat/flat.h"
#include "file/bytes.h"

static uint32_t next(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    uint32_t x = (*s ^ *s >> 15) * 2246822519u;
    return (x ^ x >> 13) >> 8;
}
static double real(uint32_t *s, double a, double b) { return a + (b - a) * ((double)next(s) / 16777216.); }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum(uint64_t h, Flats f) {
    h = more(h, &f.n, sizeof f.n);
    for (size_t i = 0; i < f.n; i++) {
        D2s l = AT(f, i);
        h = more(h, &l.n, sizeof l.n);
        for (size_t k = 0; k < l.n; k++) for (int j = 0; j < 2; j++) {
            double x = l.p[k].c[j];
            if (x != x) give_up("a point that is no number came out");
            if (x == 0.) x = 0.;
            h = more(h, &x, sizeof x);
        }
    }
    return h;
}

static double odd(uint32_t *s) {
    static const double ODD[] = {NAN, INFINITY, -INFINITY, 1e300, -1e300, 1.7179869184e10, -1.7179869184e10, 1e18, 5e-324, -0., 1e10, 4e9};
    return ODD[next(s) % 12];
}
static Flats outlines(Mem *mem, uint32_t *s, bool wild) {
    static const double STEPS[] = {0x1p-27, 0x1p-27, 1e-8, 0.25, 1., 1e-3};
    Flats o = {0};
    uint32_t kind = next(s) % 4, loops = 1 + next(s) % (next(s) % 3 ? 5 : 30), many = next(s) % 6 ? 12 : loops > 5 ? 30 : 150;
    double step = STEPS[next(s) % 6];
    if (wild && next(s) % 20 == 0) return o;
    for (uint32_t i = 0; i < loops; i++) {
        D2s l = {0};
        uint32_t n = 3 + next(s) % many;
        double x = real(s, -2., 2.), y = real(s, -2., 2.), r = real(s, 0.05, 2.), way = next(s) % 3 ? 1. : -1.;
        if (wild && next(s) % 9 == 0) n = next(s) % 3;
        for (uint32_t k = 0; k < n; k++) {
            double a = way * 2. * M_PI * k / n;
            D2 p = {{x + r * cos(a), y + r * sin(a)}};                          // rings
            if (kind == 1) { p.c[0] = real(s, -1., 1.); p.c[1] = real(s, -1., 1.); }                                      // crossing itself
            if (kind == 2) { p.c[0] = (double)(next(s) % 40) * step; p.c[1] = (double)(next(s) % 40) * step; }            // on the grid
            if (kind == 3) { double q = (1. - i * 0.03) * (k % 2 ? 1. : 0.8); p.c[0] = q * cos(a); p.c[1] = q * sin(a); }     // one in another
            if (wild && next(s) % 200 == 0) { uint32_t j = next(s) % 2; p.c[j] = odd(s); }
            PUSH(mem, l, p);
            if (next(s) % 30 == 0) PUSH(mem, l, p);
        }
        PUSH(mem, o, l);
    }
    return o;
}
static uint64_t all_asked(uint32_t seed, bool wild) {
    uint32_t s = seed * 2654435761u + 7;
    uint64_t h = seed;
    Mem mem;
    mem_open(&mem);
    Flatwork w = flat_work(1);
    Flats a = outlines(&mem, &s, wild), b = outlines(&mem, &s, wild), tidy = w.clean(w.of, &mem, a);
    double by = real(&s, -0.2, 0.2), miter = real(&s, 1., 5.), near = real(&s, 0., 0.05);
    if (next(&s) % 4 == 0) by *= 1e-6;
    if (wild && next(&s) % 5 == 0) by = odd(&s);
    if (wild && next(&s) % 5 == 0) miter = odd(&s);
    if (wild && next(&s) % 5 == 0) near = odd(&s);
    h = sum(h, tidy);
    if (!wild && w.less(w.of, &mem, tidy, tidy).n) give_up("less itself, and something is left");
    for (int k = 0; k < 2; k++) {
        Flats of = k ? tidy : a;
        h = sum(h, w.less(w.of, &mem, of, b));
        // A round corner is made with the machine's own cosine, alike in every build.
        h = by == 0. && wild ? h : sum(h, w.grown(w.of, &mem, of, by, next(&s) % 2, miter));
        h = sum(h, w.plain(w.of, &mem, of, near));
        Regions r = of.n > 1 || !wild ? w.apart(w.of, &mem, of) : (Regions){0};      // one loop alone is given back as it is, spoilt or not
        for (size_t i = 0; i < r.n; i++) h = sum(h, AT(r, i));
    }
    mem_close(&mem);
    return h;
}

// ---- bodies
static Mesh ball(Mem *mem, uint32_t *s) {
    V3s at = {0};
    Tris t = {0};
    uint32_t n = 3 + next(s) % 20, m = 2 + next(s) % 9;
    bool torn = next(s) % 6 == 0;
    for (uint32_t i = 0; i <= m; i++) for (uint32_t k = 0; k < (i % m ? n : 1); k++) {
        double a = M_PI * i / m, b = 2. * M_PI * k / n, r = real(s, 0.5, 1.);
        PUSH(mem, at, ((V3){{(float)(r * sin(a) * cos(b)), (float)(r * sin(a) * sin(b)), (float)(r * cos(a))}}));
    }
#define ON(i, k) ((i) == 0 ? 0 : (i) == m ? 1 + (m - 1) * n : 1 + ((i) - 1) * n + (k) % n)
    for (uint32_t i = 0; i < m; i++) for (uint32_t k = 0; k < n; k++) {
        if (torn && next(s) % 9 == 0) continue;
        if (i) PUSH(mem, t, ((Tri){{ON(i, k), ON(i + 1, k), ON(i, k + 1)}}));
        if (i + 1 < m) PUSH(mem, t, ((Tri){{ON(i, k + 1), ON(i + 1, k), ON(i + 1, k + 1)}}));
    }
    return mesh_of_tris(mem, at, t);
}
static uint64_t sliced(uint32_t seed, unsigned threads, size_t *refused) {
    uint32_t s = seed * 2654435761u + 11;
    uint64_t h = 0;
    Mem mem;
    mem_open(&mem);
    Mesh m = ball(&mem, &s);
    double at[24];
    Flats out[24];
    for (int i = 0; i < 24; i++) at[i] = i % 3 == 0 ? (double)AT(m.at, next(&s) % m.at.n).c[2] : i == 7 ? odd(&s) : real(&s, -1.1, 1.1);
    Flatwork w = flat_work(threads);
    Why bad = w.slices(w.of, &mem, &m, at, 24, out);
    if (bad) { h = more(h, bad, strlen(bad)); *refused += 1; }
    else for (int i = 0; i < 24; i++) h = sum(h, out[i]);
    mem_close(&mem);
    return h;
}

typedef struct { uint32_t seed; uint64_t h; } Racer;
static void *raced(void *of) {
    Racer *r = of;
    r->h = 0;
    for (uint32_t i = 0; i < 30; i++) { uint64_t x = all_asked(r->seed * 100 + i, i % 2); r->h = more(r->h, &x, 8); }
    return NULL;
}
static uint64_t tangled(uint32_t many, size_t *refused) {
    Mem m;
    mem_open(&m);
    Bytes b = {0}, d = {0};
    Wrong w;
    if (!file_load(&m, "../tests/fuzz/svg/2a7b07c79c96", 1 << 20, &b, &w) || b.n < 9) give_up("the path that was found is not there");
    for (uint32_t i = 0; i < 60; i++) bytes_put(&m, &d, b.p + 1, b.n - 1);
    Flats l = {0};
    const Flatwork flat = flat_work(1);
    const clock_t from = clock();
    Why why = letter_svg_n(&m, (const char *)d.p, (b.n - 1) * many, NULL, &l);
    if (why) give_up(why);
    const Letters o = letter_regions(&m, l, &flat);
    uint64_t h = 0;
    for (size_t i = 0; i < o.n; i++) h = sum(more(h, o.p[i].outer.p, o.p[i].outer.n * sizeof(D2)), o.p[i].holes);
    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
    const char *slow = getenv("LONG");                       // check.sh's word for a slow machine
    if (took > 20. * (slow && atof(slow) > 300. ? atof(slow) / 300. : 1.)) { printf("%u times over took %.0f s\n", many, took); exit(1); }
    why = letter_svg_n(&m, (const char *)d.p, d.n, NULL, &l);
    if (!why || !strstr(why, "million is the most")) give_up("sixty times over, and it was not refused");
    ++*refused;
    fprintf(stderr, "%.1f s; %s\n", took, why);
    mem_close(&m);
    return h;
}
int main(int n, char **word) {
    const char *what = n > 1 ? word[1] : "asked";
    uint32_t many = n > 2 ? (uint32_t)atoi(word[2]) : 10;
    uint64_t h = 0;
    size_t refused = 0;
    if (!strcmp(what, "asked") || !strcmp(what, "spoilt")) for (uint32_t i = 0; i < many; i++) { uint64_t x = all_asked(i, what[0] == 's'); h = more(h, &x, 8); }
    else if (!strcmp(what, "slices")) for (uint32_t i = 0; i < many; i++) {
        size_t no = 0;
        uint64_t x = sliced(i, 1, &refused);
        if (x != sliced(i, 4, &no)) give_up("four threads cut otherwise than one");
        h = more(h, &x, 8);
    }
    else if (!strcmp(what, "tangled")) h = tangled(many, &refused);
    else if (!strcmp(what, "race")) {
        Racer r[16], alone;
        pthread_t t[16];
        if (many > 16) many = 16;
        for (uint32_t i = 0; i < many; i++) { r[i].seed = i / 2; if (pthread_create(&t[i], NULL, raced, &r[i])) give_up("no thread"); }
        for (uint32_t i = 0; i < many; i++) pthread_join(t[i], NULL);
        for (uint32_t i = 0; i < many; i++) { alone.seed = i / 2; raced(&alone); if (alone.h != r[i].h) give_up("not as when alone"); h = more(h, &alone.h, 8); }
    } else give_up("what?");
    printf("%s %u: %016llx, %zu refused\n", what, many, (unsigned long long)h, refused);
    return 0;
}
