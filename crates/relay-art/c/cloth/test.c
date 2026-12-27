// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test falls        cloths of several kinds on one thread and on eight: the same to the last bit
//   test fuzz <n>     n cloths spoilt at random: each falls, or is refused, or bursts, and no memory is touched that is not its own
//   test race <n>     n falls at once from as many threads
// run: falls
// run: fuzz 600
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cloth/cloth.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return next(s) / 16777216.; }

/// A ball and a slab, as the tool's bodies answer.
static bool look(void *of, size_t wall, const D3 *p, float far, double *d, D3 *at, D3 *way) {
    (void)of;
    D3 c = wall % 2 ? d3(0.12, 0.05, 0.1) : d3(0., 0., 0.), from = dsub(*p, c);
    double l = dlen(from), r = 0.15;
    if (l < 1e-9 || fabs(l - r) > (double)far) return false;
    *way = dmul(from, 1. / l); *d = l - r; *at = dadd(c, dmul(*way, r));
    return true;
}
static bool on(void *of) { (void)of; return true; }
static bool soon_not(void *of) { return --*(int *)of > 0; }
/// Reads all it is handed; a cloth that has burst is handed over too, as the Rust does.
static void mark(void *of, const D3 *at, size_t n) { (void)of; volatile double s = 0.; for (size_t i = 0; i < n; i++) s = s + at[i].c[0]; }

LIST(Tie, Ties); LIST(Bend, Bends); LIST(Tether, Tethers);
typedef struct { Mem mem; ClothBody b; ClothRules r; D3s at; Tris tris; Ties ties; Bends bends; Reals mass; Flags held; Edges seams; Tethers tethers; int asked; } Case;

/// `layers` squares of `m` cells a side, one over another, each crumpled a little.
static void lay(Case *c, size_t m, int layers, uint32_t seed, unsigned threads, bool more) {
    memset(c, 0, sizeof *c);
    mem_open(&c->mem);
    double step = 0.5 / (double)m;
    for (int l = 0; l < layers; l++) {
        uint32_t from = (uint32_t)c->at.n, w = (uint32_t)m + 1;
        for (uint32_t j = 0; j < w; j++) for (uint32_t i = 0; i < w; i++) {
            PUSH(&c->mem, c->at, d3(i * step - 0.25 + l * 0.003, j * step - 0.25, 0.2 + l * 0.02 + real(&seed) * step * 0.1));
            PUSH(&c->mem, c->mass, 0.2 * step * step);
            PUSH(&c->mem, c->held, more && l == 0 && j == 0 && i % 8 == 0);
        }
        for (uint32_t j = 0; j < w; j++) for (uint32_t i = 0; i < w; i++) {
            uint32_t v = from + j * w + i;
            if (i < m) PUSH(&c->mem, c->ties, (Tie){{v, v + 1}, step, 4000.});
            if (j < m) PUSH(&c->mem, c->ties, (Tie){{v, v + w}, step, 4000.});
            if (i < m && j < m) {
                PUSH(&c->mem, c->ties, (Tie){{v, v + w + 1}, step * sqrt(2.), 400.});
                PUSH(&c->mem, c->tris, (Tri){{v, v + 1, v + w + 1}});
                PUSH(&c->mem, c->tris, (Tri){{v, v + w + 1, v + w}});
            }
            if (i + 2 < w) PUSH(&c->mem, c->bends, (Bend){{v, v + 1, v + 2, v + 1}, {1., -1., 1., -1.}, 0.02});
            if (more && l && j == m) PUSH(&c->mem, c->seams, (Edge){{v, v - w * w}});
            if (more && !l && j) PUSH(&c->mem, c->tethers, (Tether){v, i / 8 * 8, 0.8});
        }
    }
    c->b = (ClothBody){.n = c->at.n, .at = c->at.p, .n_tris = c->tris.n, .tris = c->tris.p, .n_ties = c->ties.n, .ties = c->ties.p, .n_bends = c->bends.n, .bends = c->bends.p,
        .mass = c->mass.p, .held = c->held.p, .n_seams = c->seams.n, .seams = c->seams.p, .n_tethers = c->tethers.n, .tethers = c->tethers.p, .step = step, .blown = more && layers == 2, .air = 0.01};
    c->r = (ClothRules){.look = look, .go_on = on, .mark = mark, .walls = more ? 2 : 1, .every = 3, .floor = -0.1, .gap = 0.004, .least = 0.002, .apart = 0.005, .friction = 0.4, .gravity = 9.81,
        .wind = more ? d3(1., 0.5, 0.) : d3(0., 0., 0.), .air = 0.5, .time = 1.2, .rate = 1000., .easy = 1., .threads = threads, .floored = true};
}

static int falls(void) {
    for (int kind = 0; kind < 4; kind++) {
        size_t m = kind < 2 ? 16 : 40;
        Case a, b;
        lay(&a, m, 1 + kind % 2 * 2, 7, 1, kind % 2);
        lay(&b, m, 1 + kind % 2 * 2, 7, 8, kind % 2);
        a.r.time = b.r.time = kind < 2 ? 1.2 : 0.4;
        ClothFell f = cloth_fall(&a.b, &a.r), g = cloth_fall(&b.b, &b.r);
        bool same = f.what == g.what && f.steps == g.steps && !memcmp(a.at.p, b.at.p, a.at.n * sizeof(D3));
        printf("kind %d: %zu points, %zu steps, ended %u, one thread and eight %s\n", kind, a.at.n, f.steps, f.what, same ? "the same" : "NOT THE SAME");
        mem_close(&a.mem); mem_close(&b.mem);
        if (!same || f.what != FELL) return 1;
    }
    return 0;
}

static double odd(uint32_t *s) {
    static const double O[] = {0., -1., 1e300, -1e300, 1e-300, 1e9, NAN, INFINITY, -INFINITY, 0.5};
    return O[next(s) % 10];
}
static int fuzz(unsigned n) {
    unsigned ended[5] = {0};
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 5;
        Case c;
        // One after another: in which order a call's arguments are worked out is not told, and compilers differ.
        size_t m = 2 + next(&s) % 9;
        int layers = 1 + (int)(next(&s) % 3);
        unsigned threads = 1 + next(&s) % 4;
        bool more = next(&s) % 2;
        lay(&c, m, layers, s, threads, more);
        c.r.time = 0.15;
        for (uint32_t k = next(&s) % 4; k; k--) {
            uint32_t at = next(&s);
            switch (next(&s) % 14) {
                case 0: AT(c.at, at % c.at.n).c[at % 3] = odd(&s); break;
                case 1: AT(c.tris, at % c.tris.n).v[at % 3] = next(&s) % 2 ? next(&s) : next(&s) % (uint32_t)c.at.n; break;
                case 2: AT(c.ties, at % c.ties.n).v[at % 2] = next(&s) % 2 ? next(&s) : next(&s) % (uint32_t)c.at.n; break;
                case 3: if (c.bends.n) AT(c.bends, at % c.bends.n).v[at % 4] = next(&s) % 2 ? UINT32_MAX : next(&s) % (uint32_t)c.at.n; break;
                case 4: AT(c.ties, at % c.ties.n).rest = odd(&s); break;
                case 5: AT(c.mass, at % c.mass.n) = odd(&s); break;
                case 6: AT(c.ties, at % c.ties.n).k = odd(&s); break;
                case 7: c.r.gap = odd(&s); break;
                case 8: c.r.apart = odd(&s); break;
                case 9: c.r.gravity = odd(&s); break;
                case 10: c.b.step = odd(&s); break;
                case 11: c.b.n_tris = at % (c.tris.n + 1); break;
                case 12: c.r.wind.c[at % 3] = odd(&s); break;
                case 13: for (size_t v = 0; v < c.at.n; v++) c.at.p[v].c[at % 3] = 0.; break;
            }
        }
        if (next(&s) % 8 == 0) { c.asked = (int)(next(&s) % 100); c.r.of = &c.asked; c.r.go_on = soon_not; }
        ClothFell f = cloth_fall(&c.b, &c.r);
        if (f.what > NOT_CLOTH) return 1;
        ended[f.what]++;
        mem_close(&c.mem);
    }
    printf("%u spoilt cloths: %u fell, %u burst, %u tore, %u were stopped, %u refused\n", n, ended[0], ended[1], ended[2], ended[3], ended[4]);
    return 0;
}

static void *one(void *of) {
    Case *c = of;
    c->r.time = 0.3;
    cloth_fall(&c->b, &c->r);
    return NULL;
}
static int race(unsigned n) {
    static Case c[16];
    pthread_t t[16];
    if (n > 16) n = 16;
    for (unsigned i = 0; i < n; i++) lay(&c[i], 70, 2, 7, 4, false);
    for (unsigned i = 0; i < n; i++) if (pthread_create(&t[i], NULL, one, &c[i])) return 1;
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    bool same = true;
    for (unsigned i = 1; i < n; i++) same &= !memcmp(c[0].at.p, c[i].at.p, c[0].at.n * sizeof(D3));
    for (unsigned i = 0; i < n; i++) mem_close(&c[i].mem);
    printf("%u falls at once: %s\n", n, same ? "all the same" : "NOT THE SAME");
    return !same;
}

int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "falls")) return falls();
    if (n > 2 && !strcmp(arg[1], "fuzz")) return fuzz((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    return 2;
}
