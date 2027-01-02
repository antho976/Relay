// Ornament by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test true         what must hold of a panel and of what is drawn on it; one thread and eight the same
//   test spoilt <n>   n panels and designs of numbers and words that make no sense: refused, or drawn whole
//   test made <n>     n pieces of openwork
//   test race <n>     n threads at once, each drawing its own on one panel
// run: true
// run: spoilt 60
// run: made 4
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "orn/orn.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t sum_of(const float *p, size_t n) { uint64_t h = 7; for (size_t i = 0; i < n; i++) { uint32_t b = 1; if (p[i] == p[i]) memcpy(&b, &p[i], 4); h = (h ^ b) * 0x100000001B3u; h ^= h >> 29; } return h; }
static uint64_t sum_drawn(const Drawn *d) { return sum_of(d->off.p, d->off.n) ^ sum_of(d->crest.p, d->crest.n) * 3 ^ sum_of(d->ground.p, d->ground.n) * 5; }
static uint64_t sum_strokes(const Strokes *s) { uint64_t h = s->n; for (size_t i = 0; i < s->n; i++) h = h * 31 ^ sum_of((const float *)AT(*s, i).at.p, AT(*s, i).at.n * 3); return h; }
static V2 v2_at(float x, float y) { return (V2){{x, y}}; }
#define ONE_OF(list, s) (list)[next(s) % (sizeof(list) / sizeof *(list))]

static Design some_design(Mem *mem, uint32_t *s) {
    Design d = orn_usual(mem);
    d.fill = next(s) % 6 ? ONE_OF(ORN_FILLS, s) : next(s) % 2 ? NULL : "no such";
    d.centre = next(s) % 3 ? ONE_OF(ORN_ROUNDS, s) : NULL;
    d.border = (Words){0};
    for (uint32_t k = next(s) % 4; k; k--) PUSH(mem, d.border, next(s) % 9 ? ONE_OF(ORN_BANDS, s) : "");
    d.line = 0.0006 + (double)real(s) * 0.002; d.size = 0.01 + (double)real(s) * 0.03; d.wide = 0.004 + (double)real(s) * 0.01;
    d.high = (double)real(s) * 1.4 - 0.3; d.seed = next(s);
    d.every = next(s) % 2;
    return d;
}

static uint64_t all_true(void) {
    Mem mem; mem_open(&mem);
    uint64_t h = 0;
    Panel p = panel_rect(&mem, 0.2f, 0.3f), r = panel_round(&mem, 0.2f, 0.2f);
    if (!(panel_deep(&p, v2_at(0.f, 0.f)) > 0.05f)) give_up("the middle of a panel is not on it");
    if (!p.even || !r.even) give_up("a rectangle is not even");
    uint32_t s = 11;
    for (int i = 0; i < 24; i++) {
        Design d = some_design(&mem, &s);
        const Panel *on = i % 3 ? &p : &r;
        Strokes one = {0}, many = {0};
        bool a = false, b = false;
        Drawn x = orn_draw(&mem, &d, on, 0.0006f, &one, &a, 1), y = orn_draw(&mem, &d, on, 0.0006f, &many, &b, 8);
        if (a != b || sum_drawn(&x) != sum_drawn(&y) || sum_strokes(&one) != sum_strokes(&many)) give_up("eight threads draw something else than one");
        h = h * 31 ^ sum_drawn(&x) ^ sum_strokes(&one);
    }
    // A band next to nothing wide would be repeated without end: it is none.
    for (size_t i = 0; i < sizeof ORN_BANDS / sizeof *ORN_BANDS; i++) {
        Strokes none = {0};
        motif_band(&mem, ORN_BANDS[i], (V2s){(V2[2]){v2_at(0.f, 0.f), v2_at(1.f, 0.f)}, 2, 2}, false, 1e-9f, 0.0008f, 1, &none);
        if (none.n) give_up("a band of no width has lines");
    }
    mem_close(&mem);
    return h;
}

/// A number that may be anything.
static float odd(uint32_t *s, float size) {
    switch (next(s) % 24) {
        case 0: return NAN;
        case 1: return INFINITY;
        case 2: return -INFINITY;
        case 3: return 0.f;
        case 4: return size * 1e6f;
        case 5: return size * 1e-6f;
        default: return (real(s) - 0.5f) * size;
    }
}
static uint64_t spoilt(uint32_t n) {
    uint64_t h = 0;
    uint32_t s = 5, taken = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem mem; mem_open(&mem);
        Panel p;
        bool is;
        bool wild = next(&s) % 2;
        if (next(&s) % 2) {
            Flat3s t = {0}; Sides seams = {0};
            for (uint32_t k = next(&s) % 40; k; k--) { Flat3 f; for (int j = 0; j < 6; j++) f.p[j / 2].c[j % 2] = wild ? odd(&s, 0.2f) : (real(&s) - 0.5f) * 0.2f; PUSH(&mem, t, f); }
            for (uint32_t k = next(&s) % 3; k; k--) { Side q; for (int j = 0; j < 2; j++) { q.a.c[j] = odd(&s, 0.2f); q.b.c[j] = odd(&s, 0.2f); } PUSH(&mem, seams, q); }
            is = panel_sewn(&mem, t, next(&s) % 4 == 0, seams, &p);
        } else {
            Loops l = {0};
            for (uint32_t k = next(&s) % 4; k; k--) { V2s o = {0}; for (uint32_t j = next(&s) % 12; j; j--) { float x = wild ? odd(&s, 0.2f) : real(&s) * 0.2f, y = wild ? odd(&s, 0.2f) : real(&s) * 0.2f; PUSH(&mem, o, v2_at(x, y)); } PUSH(&mem, l, o); }
            is = panel_outline(&mem, l, &p);
        }
        if (is) {
            taken++;
            Design d = some_design(&mem, &s), got;
            Strokes lines = {0};
            bool whole_ = false;
            float size = mostf(p.hi.c[0] - p.lo.c[0], p.hi.c[1] - p.lo.c[1]);
            Drawn x = orn_draw(&mem, &d, &p, size / 200.f, &lines, &whole_, 1);
            h = h * 31 ^ sum_drawn(&x) ^ sum_strokes(&lines);
            for (int r = 0; r < 3; r++) { float share_ = real(&s), room = real(&s); if (rank_of(&mem, &d, &p, share_, room, (Rank)r, &got)) { x = orn_draw(&mem, &got, &p, size / 200.f, NULL, NULL, 1); h = h * 31 ^ sum_drawn(&x); } }
        }
        mem_close(&mem);
    }
    printf("%u of %u panels taken, ", taken, n);
    return h;
}

/// The mesh as it is: here only what is round the thinning is tried.
static bool as_it_is(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out, OrnWrong *w) {
    if (*(int *)of && tris % 2) { copy(w->why, "no", 3); return false; }
    *out = mesh_weld(mem, m, 1e-7f, 1);
    return true;
}
static uint64_t made(uint32_t n) {
    uint64_t h = 0;
    uint32_t s = 3;
    for (uint32_t i = 0; i < n; i++) {
        Mem mem; mem_open(&mem);
        Panel p = i % 2 ? panel_rect(&mem, 0.06f, 0.09f) : panel_round(&mem, 0.07f, 0.07f);
        Design d = some_design(&mem, &s);
        d.line = 0.002;
        Mesh m; OrnWrong w = {{0}};
        int refuse = i % 3 == 2;
        if (openwork_made(&mem, &d, &p, 0.003f, i % 3 ? 5001 : 1000000, as_it_is, &refuse, 1, &m, &w)) {
            // Its outside out: a game draws no other side.
            double holds = 0.;
            for (size_t k = 0; k + 2 < m.corners.n; k += 3) holds += ddot(wide(AT(m.at, m.corners.p[k])), dcross(wide(AT(m.at, m.corners.p[k + 1])), wide(AT(m.at, m.corners.p[k + 2])))) / 6.;
            if (!(holds > 0.)) give_up("a piece of openwork is inside out");
            h = h * 31 ^ sum_of((const float *)m.at.p, m.at.n * 3) ^ m.corners.n;
        } else { if (!w.why[0]) give_up("refused, and no reason"); h = h * 31 + strlen(w.why); }
        mem_close(&mem);
    }
    return h;
}

static Panel shared;
static uint64_t drawn_by[64];
static void *racer(void *of) {
    Mem mem; mem_open(&mem);
    uint32_t s = 77;
    for (int i = 0; i < 3; i++) { Design d = some_design(&mem, &s); Drawn x = orn_draw(&mem, &d, &shared, 0.001f, NULL, NULL, 3); *(uint64_t *)of = *(uint64_t *)of * 31 ^ sum_drawn(&x); }
    mem_close(&mem);
    return NULL;
}
static uint64_t race(uint32_t n) {
    Mem mem; mem_open(&mem);
    shared = panel_rect(&mem, 0.2f, 0.2f);
    pthread_t t[64];
    if (n > 64) n = 64;
    for (uint32_t i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racer, &drawn_by[i])) give_up("no thread");
    for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (uint32_t i = 1; i < n; i++) if (drawn_by[i] != drawn_by[0]) give_up("two threads drew different things");
    mem_close(&mem);
    return drawn_by[0];
}

int main(int n, char **a) {
    uint32_t many = n > 2 ? (uint32_t)strtoul(a[2], NULL, 10) : 1;
    const char *what = n > 1 ? a[1] : "true";
    uint64_t h = !strcmp(what, "spoilt") ? spoilt(many) : !strcmp(what, "made") ? made(many) : !strcmp(what, "race") ? race(many) : all_true();
    printf("%016llx\n", (unsigned long long)h);
    return 0;
}
