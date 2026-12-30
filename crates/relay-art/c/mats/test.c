// The ready materials by themselves, with no Rust round them, for the checkers:
//   test all          every name, kind, weave and stuff under paint, as it is and with looks made up; what they are, in one number
//   test fuzz <n>     n looks of any numbers and any words: coats, or none; never a crash
//   test seen         what the ten worst were seen to be wrong in, 0.3 m off (c/cloud/6.md), as far as their coats tell it
// run: all
// run: seen
// run: fuzz 3000
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mats/mats.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static uint64_t hashed(uint64_t h, const char *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)p[i]) * 1099511628211u; return h; }

/// Water on what lies out of doors is there, and not on snow; and without it they are what they were.
static void wet(void) {
    static const char *const OUT[] = {"sand", "mud", "turf", "crag", "cobbles", "litter", "pine bark", "snowfield"};
    for (size_t i = 0; i < sizeof OUT / sizeof *OUT; i++) {
        Mem m;
        mem_open(&m);
        RLayers dry = {0}, damp = {0};
        MatsLook l = mats_usual();
        const bool one = mats_made(&m, recipe_words(OUT[i]), &l, &dry);
        l.damp = 0.8;
        if (!one || !mats_made(&m, recipe_words(OUT[i]), &l, &damp) || (damp.n > dry.n) != (i < 7)) { printf("damp %s: %zu coats, dry %zu\n", OUT[i], damp.n, dry.n); exit(1); }
        mem_close(&m);
    }
}
/// Smooth sheets: nothing woven in them, no metal, their shine that of their kind, and lines only where the shape says that it is pulled.
static void sheets(void) {
    static const struct { const char *name, *kind; double rough; bool woven; } ALL[] = {{"latex", "polished", 0.13, false}, {"latex", "satin", 0.34, false}, {"latex", "powdered", 0.60, false}, {"vinyl", "gloss", 0.10, false}, {"vinyl", "matt", 0.46, false},
        {"neoprene", "smooth", 0.38, false}, {"neoprene", "jersey", 0.80, true}, {"spandex", NULL, 0.44, true}, {"wetcloth", NULL, 0.42, true}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        RLayers v = {0}, wet_ = {0};
        MatsLook l = mats_usual();
        if (ALL[i].kind) l.kind = (RTextOpt){true, recipe_words(ALL[i].kind)};
        const bool one = mats_made(&m, recipe_words(ALL[i].name), &l, &v);
        l.damp = 1.;
        const bool two = mats_made(&m, recipe_words(ALL[i].name), &l, &wet_);
        if (!one || !two || wet_.n <= v.n) { printf("%s: %zu coats, wet %zu\n", ALL[i].name, v.n, wet_.n); exit(1); }
        const RLayer *x = &AT(v, 0);
        const Text said = recipe_debug(&m, recipe_way_RLayers(), &v);
        const bool woven = x->grain.is && (x->grain.v.a == mats_tile(&m, T("knit")) || x->grain.v.a == mats_tile(&m, T("cotton")));
        if (!x->metal || x->metal->is != FIELD_NUM || x->metal->num != 0. || woven != ALL[i].woven || !memmem(said.p, said.n, "\"taut\"", 6) || memmem(said.p, said.n, "Weave", 5)) { printf("%s %s: metal, woven, or not pulled\n", ALL[i].name, ALL[i].kind ? ALL[i].kind : ""); exit(1); }
        mem_close(&m);
    }
}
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

// ---- seen
static Text said_of(Mem *m, const RLayers *v, size_t from, size_t to) { RLayers some = {.p = v->p + from, .n = to - from, .cap = to - from}; return recipe_debug(m, recipe_way_RLayers(), &some); }
static bool has(Text t, const char *w) { return memmem(t.p, t.n, w, strlen(w)); }
/// The largest feature of the finest pattern in these words, metres.
static double finest(Text t) {
    double least_ = 1e9;
    static const char KEY[] = ", size: ";
    for (const char *p = t.p, *end = t.p + t.n; (p = memmem(p, (size_t)(end - p), KEY, sizeof KEY - 1)); ) { p += sizeof KEY - 1; least_ = least(least_, strtod(p, NULL)); }
    return least_;
}
/// A red or brown that is no metal, as rust is: light enough to be seen, and its blue less than half its red.
static bool rusty(const RLayer *x) {
    if (x->multiply || !x->color || !x->metal || x->metal->is != FIELD_NUM || x->metal->num != 0.) return false;
    const D3 *c = x->color->is == PAINT_ONE ? &x->color->one : x->color->is == PAINT_RAMP ? x->color->ramp.b.p : NULL;
    for (size_t i = 0, n = x->color->is == PAINT_ONE ? 1 : c ? x->color->ramp.b.n : 0; i < n; i++) if (c[i].c[0] > 0.012 && c[i].c[0] > 2.3 * c[i].c[2]) return true;
    return false;
}
static int wrong_ones;
static void want(bool right, const char *name, const char *what) { if (!right) { printf("%s: %s\n", name, what); wrong_ones++; } }
static void seen(void) {
    Mem m;
    mem_open(&m);
    MatsLook usual = mats_usual(), old = usual;
    old.wear = old.dirt = old.age = 0.9;
#define COATS(name, look) ({ RLayers v_ = {0}; if (!mats_paint(&m, recipe_words(name), look, &v_)) { puts("no such stuff"); exit(1); } v_; })
#define SAID(v) said_of(&m, &(v), 0, (v).n)
    static const char *const SOUND[] = {"aluminium", "aluminum", "titanium", "silver", "chrome", "tin", "lead"};
    for (size_t i = 0; i < sizeof SOUND / sizeof *SOUND; i++) for (int k = 0; k < 2; k++) {
        RLayers v = COATS(SOUND[i], k ? &old : &usual);
        bool bad = false;
        for (size_t j = 0; j < v.n; j++) bad |= rusty(&v.p[j]);
        want(!bad, SOUND[i], "it rusts");
    }
    static const char *const STEEL[] = {"brushed", "plate"};
    for (int i = 0; i < 2; i++) {
        MatsLook l = usual;
        l.kind = (RTextOpt){true, recipe_words(STEEL[i])};
        RLayers v = COATS("steel", &l);
        double fine = 1e9;
        for (size_t j = 0; j < v.n; j++) if (rusty(&v.p[j]) && v.p[j].color->is == PAINT_RAMP) fine = least(fine, finest(said_of(&m, &v, j, j + 1)));
        want(fine < 0.003, STEEL[i], "its rust is patches with a smooth edge and nothing finer in them");
    }
    RLayers v = COATS("bread", &usual);
    want(!has(SAID(v), "kind: Ridge"), "bread", "veins, as marble has them");
    v = COATS("lava", &usual);
    double fine = 1e9;
    for (size_t j = 0; j < v.n; j++) if (v.p[j].glow) fine = least(fine, finest(said_of(&m, &v, j, j + 1)));
    want(fine < 0.01, "lava", "the edge of a crack is as smooth as a tube");
    v = COATS("crystal", &usual);
    want(has(SAID(v), "kind: Facets"), "crystal", "clouds and no planes");
    v = COATS("cork", &usual);
    bool grown = false;
    for (size_t j = 0; j < v.n; j++) grown |= v.p[j].grain.is && v.p[j].grain.v.a == mats_tile(&m, T("moss"));
    want(!grown, "cork", "moss grows on it");
    want(has(SAID(v), "kind: Crystals"), "cork", "it is not pressed of grains");
    v = COATS("asphalt", &usual);
    want(has(SAID(v), "kind: Cells"), "asphalt", "no stones in it");
    static const char *const BARE[] = {"masonry", "sand", "dripstone"};
    for (size_t i = 0; i < sizeof BARE / sizeof *BARE; i++) { v = COATS(BARE[i], &usual); want(v.p[0].grain.is && v.p[0].grain.v.a, BARE[i], "no fine tile: its last millimetre is noise"); }
    // The palest coat is the hide showing through.
    v = COATS("leather", &usual);
    size_t palest = 0;
    double light = 0.;
    for (size_t j = 0; j < v.n; j++) if (v.p[j].color && v.p[j].color->is == PAINT_RAMP) { D3 c = AT(v.p[j].color->ramp.b, v.p[j].color->ramp.b.n - 1); if (c.c[1] > light) { light = c.c[1]; palest = j; } }
    want(has(said_of(&m, &v, palest, palest + 1), "size: 0.095"), "leather", "every edge is worn alike, from end to end");
    mem_close(&m);
    if (wrong_ones) exit(1);
    puts("seen: 10 stuffs as they were mended");
}

int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "seen")) { seen(); return 0; }
    uint32_t none = 0, s = 7;
    uint64_t sum = 1;
    wet();
    sheets();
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
