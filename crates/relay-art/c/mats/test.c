// The ready materials by themselves, with no Rust round them, for the checkers:
//   test all          every name, kind, weave and stuff under paint, as it is and with looks made up; what they are, in one number
//   test fuzz <n>     n looks of any numbers and any words: coats, or none; never a crash
// run: all
// run: fuzz 3000
#include <stdio.h>
#include <stdlib.h>
#include "mats/mats.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static uint64_t hashed(uint64_t h, const char *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)p[i]) * 1099511628211u; return h; }

static uint64_t made(const char *name, const MatsLook *l, uint32_t *none) {
    Mem m;
    mem_open(&m);
    RLayers out = {0};
    if (!mats_made(&m, recipe_words(name), l, &out)) { ++*none; if (out.n) { puts("coats of nothing"); exit(1); } }
    Text said = recipe_debug(&m, recipe_way_RLayers(), &out);
    uint64_t h = hashed(14695981039346656037u, said.p, said.n);
    mem_close(&m);
    return h;
}
static double num(uint32_t *s, bool bad, double x) {
    static const double BAD[8] = {0., -1., 1e300, -1e300, NAN, INFINITY, -INFINITY, 1e-300};
    return bad && next(s) % 3 == 0 ? BAD[next(s) % 8] : x;
}
static MatsLook look(uint32_t *s, bool bad) {
    MatsLook l = mats_usual();
    l.seed = next(s);
    l.wear = num(s, bad, real(s)); l.dirt = num(s, bad, real(s)); l.age = num(s, bad, real(s)); l.damp = next(s) % 3 ? 0. : num(s, bad, real(s));
    l.heat = num(s, bad, real(s)); l.scale = num(s, bad, 0.1 + real(s));
    if (next(s) % 2) { l.moss.is = true; l.moss.v = num(s, bad, real(s)); }
    if (next(s) % 2) { l.rust.is = true; l.rust.v = num(s, bad, real(s)); }
    if (next(s) % 2) { l.rough.is = true; l.rough.v = num(s, bad, real(s)); }
    if (next(s) % 2) { l.boards.is = true; l.boards.v = num(s, bad, real(s)); }
    if (next(s) % 2) { l.color.is = true; for (int k = 0; k < 3; k++) l.color.v.c[k] = num(s, bad, real(s)); }
    if (next(s) % 2) { const MatsKinds *k = &mats_kinds[next(s) % MATS_KINDS]; const char *w = k->kinds[next(s) % 5]; l.kind.is = true; l.kind.v = recipe_words(w ? w : "none such"); }
    l.weave = recipe_words(mats_weaves[next(s) % MATS_WEAVES]);
    l.under = recipe_words(mats_names[next(s) % MATS_NAMES]);
    if (bad && next(s) % 9 == 0) l.under = l.weave = (Text){0};
    return l;
}

/// A word there may be, or one like it, or letters.
static Text word(Mem *m, uint32_t *s, const RTexts *all) {
    Bytes b = {0};
    Text w = all->p[next(s) % all->n];
    static const char *const ENDS[8] = {"_8e2622", "_laced_c9a24a", "_c9a24a", "\xe2\x84\xaa", " ", "\xc3", "_", "#a1b2c3"};
    if (next(s) % 8) bytes_put(m, &b, w.p, w.n);
    for (uint32_t k = next(s) % 3; k > 0; k--) { const char *e = ENDS[next(s) % 8]; bytes_put(m, &b, e, strlen(e)); }
    if (b.n && next(s) % 4 == 0) b.p[next(s) % b.n] = (uint8_t)(next(s) % 128);
    if (b.n && next(s) % 9 == 0) b.n--;
    // As a text from outside is before it comes here: good UTF-8.
    return (Text){(const char *)b.p, utf8_good(b.p, b.n)};
}
static uint64_t words(uint32_t *s, uint32_t times, bool bad) {
    uint64_t h = 1;
    Mem m;
    mem_open(&m);
    RTexts all = mats_all(&m);
    RTextMats told = mats_stock(&m);
    Star *star = star_open(&m, &(StarRules){.steps = 1000, .bytes = (size_t)1 << 26, .calls = 50, .deep = 50, .nest = 50, .stack = (size_t)1 << 19, .file = "x"});
    for (uint32_t i = 0; i < times; i++) {
        Mem own;
        mem_open(&own);
        Text w = i < all.n ? all.p[i] : word(&own, s, &all);
        MatsLook l = look(s, bad);
        RLayers out = {0};
        RStuff stuff;
        mats_paint(&own, w, &l, &out);
        mats_named(&own, w, &told, &out);
        Text said = recipe_debug(&own, recipe_way_RLayers(), &out);
        h = hashed(h, said.p, said.n);
        if (mats_stuff(&own, w, &stuff)) { said = recipe_debug(&own, recipe_way_RStuff(), &stuff); h = hashed(h, said.p, said.n); }
        RTextOpt dye = mats_dyed(&own, w);
        if (dye.is) h = hashed(h, dye.v.p, dye.v.n);
        const MatsFabric *f = mats_fabric(&own, w);
        h = h * 31 + (uint64_t)(mats_tile(&own, w) + 1) + (f ? (uint64_t)(f - mats_fabrics) + 300 : 0);
        if (!f) { said = mats_no_fabric(star, &own, w, "`fabric`: "); h = hashed(h, said.p, said.n); }
        mem_close(&own);
    }
    mem_close(&m);
    return h;
}

int main(int n, char **a) {
    uint32_t none = 0, s = 7;
    uint64_t sum = 1;
    MatsLook usual = mats_usual();
    bool fuzz = n > 2 && !strcmp(a[1], "fuzz");
    uint32_t times = fuzz ? (uint32_t)atoi(a[2]) : 12;
    if (fuzz) for (uint32_t i = 0; i < times; i++) {
        MatsLook l = look(&s, true);
        sum = sum * 31 + made(next(&s) % 40 ? mats_names[i % MATS_NAMES] : "nothing", &l, &none);
    } else for (int i = 0; i < MATS_NAMES; i++) {
        sum = sum * 31 + made(mats_names[i], &usual, &none);
        for (uint32_t k = 0; k < times; k++) { MatsLook l = look(&s, false); sum = sum * 31 + made(mats_names[i], &l, &none); }
    }
    for (uint32_t i = 0; i < 20; i++) {
        Mem m;
        mem_open(&m);
        RLayers out = {0};
        MatsLook l = look(&s, fuzz);
        static const char *const GROWN[6] = {"flesh", "fang", "horn", "bone", "eyeball", "nail"};
        mats_years(&m, &l, &out);
        mats_burnt(&m, l.seed, &out);
        mats_lace(&m, l.color.v, i % 2, &out);
        mats_crusted(&m, l.color, l.seed, &out);
        if (mats_grown(&m, recipe_words(GROWN[i % 6]), &l, &out) != (i % 6 < 5)) { puts("grown wrong"); return 1; }
        Text said = recipe_debug(&m, recipe_way_RLayers(), &out);
        sum = hashed(sum, said.p, said.n);
        mem_close(&m);
    }
    sum = sum * 31 + words(&s, fuzz ? times : 400, fuzz);
    printf("%u were none: %016llx\n", none, (unsigned long long)sum);
    return 0;
}
