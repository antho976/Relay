// Beasts by themselves, with no Rust round them, for the tools check.sh has: some made whole, their hides asked and strewn on, and then what
// nobody should say of a beast.
//   test made <threads> <from> <to>   those kinds      test odd <threads> <n>   n of them with sliders past their ends
// run: made 1 0 2
// run: made 2 2 4
// run: made 1 4 6
// run: made 2 6 8
// run: made 1 8 10
// run: made 2 10 12
// run: odd 1 5
// threads: made 4 4 6
#include <stdio.h>
#include <stdlib.h>
#include "beast/pelt.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(float x) { uint32_t b; if (x != x) x = 0.f; copy(&b, &x, 4); put(&b, 4); }          // a NaN has a sign that two compilers may not agree on
static void nums(const float *x, size_t n) { for (size_t i = 0; i < n; i++) num(x[i]); }
static uint32_t dice = 7;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static double part(void) { return (double)die(10000) / 10000.; }

static void coat(Mem *m, const RBeastRecipe *r, V3s at, Tris tris, unsigned threads) {
    RBeast b;
    LooksBeast k;
    const char *why = "";
    if (!beast_painted(m, r, &b, &why)) { put(why, strlen(why)); return; }
    const Pelt *h = beast_pelt(NULL, &b);
    bool ok = beast_looks(&b, &k);
    put(&ok, sizeof ok);
    V3s p = {0}, n = {0};
    for (size_t i = 0; i < at.n; i += 1 + at.n / 300) { PUSH(m, p, AT(at, i)); PUSH(m, n, unit(v3(AT(at, i).c[0], .1f, (float)(i % 3) - .8f))); }
    Floats px = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, px, .004f);
    struct { PeltSaid *p; size_t n, cap; } out = {0};
    SIZED(m, out, p.n);
    for (int row = PELT_LIES; row <= PELT_NAP; row++) {
        if (row == 1) continue;                     // no row has that number
        const void *laid = beast_strew(NULL, m, &b, (PeltRow)row, at, tris, px, threads);
        pelt_rows(h, (PeltRow)row, laid, p, n, .002f, out.p);
        for (size_t i = 0; i < p.n; i++) nums(AT(out, i).v, 8);
    }
}
static void made(const RBeastRecipe *r, HumanMores more, unsigned threads, bool may_fail) {
    Mem own, *m = &own;
    mem_open(m);
    Human o;
    const char *why = "";
    if (!beast_make(m, r, more, threads, &o, &why)) {
        if (!may_fail) { printf("%.*s: %s\n", (int)r->kind.n, r->kind.p, why); exit(1); }
        put(why, strlen(why));
        mem_close(m);
        return;
    }
    size_t tris = 0;
    for (size_t i = 0; i < o.parts.n; i++) {
        const HumanGroup *g = &AT(o.parts, i);
        tris += g->tris.n;
        for (size_t v = 0; v < g->at.n; v++) nums(AT(g->at, v).c, 3);
        put(g->tris.p, g->tris.n * sizeof *g->tris.p);
        if (g->hang.n != g->at.n || g->mats.n != g->tris.n || g->moves.n != r->shapes.n) { puts("a group that lacks some"); exit(1); }
        for (size_t v = 0; v < g->hang.n; v++) for (size_t k = 0; k < AT(g->hang, v).n; k++) if (AT(AT(g->hang, v), k).bone >= o.names.n) { puts("a bone that is not there"); exit(1); }
    }
    if (o.parts.n) coat(m, r, AT(o.parts, 0).at, AT(o.parts, 0).tris, threads);
    printf("%.*s: %zu triangles in %zu groups, %016llx\n", (int)r->kind.n, r->kind.p, tris, o.parts.n, (unsigned long long)sum);
    mem_close(m);
}
int main(int n, char **a) {
    if (n < 4) return 1;
    unsigned threads = (unsigned)atoi(a[2]);
    Mem own, *m = &own;
    mem_open(m);
    RBeastRecipe r;
    if (beast_of("nobody", &r)) return 1;
    if (!strcmp(a[1], "made")) for (int k = atoi(a[3]); k < atoi(a[4]); k++) {
        if (!beast_of(beast_KINDS[k].name, &r)) return 1;
        r.tris = 6000;
        r.strands = k % 2;
        for (int s = 0; s < BEAST_SHAPES; s++) PUSH(m, r.shapes, ((Text){beast_SHAPES[s], strlen(beast_SHAPES[s])}));
        made(&r, (HumanMores){0}, threads, false);
    } else for (int i = 0; i < atoi(a[3]); i++) {
        if (!beast_of(beast_KINDS[die(BEAST_KINDS)].name, &r)) return 1;
        double *const all[13] = {&r.bulk, &r.muscle, &r.age, &r.legs, &r.neck, &r.head, &r.muzzle, &r.ears, &r.tail, &r.claws, &r.fur, &r.horns, &r.wings};
        for (int k = 0; k < 13; k++) if (die(2)) *all[k] = .3 + part() * 2.2;
        if (!die(3)) *all[die(13)] = (double[]){0., -1., 4., 1e-9}[die(4)];
        r.height *= .1 + part() * 3.;
        r.tris = (uint32_t[]){0, 700, 6000}[die(3)];
        r.seed = die(1000);
        r.strands = die(2);
        r.solid = die(2);
        PUSH(m, r.shapes, ((Text){"no such", 7}));
        if (!die(5)) r.kind = (Text){"wulf", 4};
        HumanMores more = {0};
        if (i % 2) PUSH(m, more, ((HumanMore){.at = {{0.f, 0.f, (float)r.height}}, .r = {{.05f, .05f, .05f}}, .turn = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, .bone = i % 4 == 1 ? "spine_02" : "nobone", .melt = .01f, .mat = "Skin"}));
        made(&r, more, threads, true);
    }
    mem_close(m);
    return 0;
}
