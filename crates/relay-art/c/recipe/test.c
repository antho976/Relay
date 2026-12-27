// Descriptions of every kind there is, made up from the tables themselves, for the tools that find memory errors (check.sh).
//   test made <n>    n of them printed, read back, written as JSON, held against each other and made keys of
//   test spoil <n>   what is printed of them, spoilt: it reads as something, or is refused
//   test race <n>    n threads that do so
// run: made 1500
// run: spoil 6000
// threads: race 4
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "recipe/recipe.h"

typedef struct { uint64_t s; Mem *m; bool none; } Dice;         // none: there is something in it that is not read back: JSON, or what has no C yet
static uint32_t roll(Dice *d, uint32_t n) { d->s = d->s * 6364136223846793005u + 1442695040888963407u; return (uint32_t)(d->s >> 33) % n; }

// How deep the least of a kind is, so that what is made up ends.
enum { MOST = 2048 };
typedef struct { const Way *of[MOST]; uint32_t deep[MOST]; size_t n; } Depths;
static size_t place_of(Depths *t, const Way *w) { size_t i = 0; while (i < t->n && t->of[i] != w) i++; if (i == t->n) { if (i == MOST) give_up("more kinds than the test has room for"); t->of[i] = w; t->deep[i] = 1000; t->n++; } return i; }
static uint32_t depth(Depths *t, const Way *w) { return t->deep[place_of(t, w)]; }
static uint32_t larger(uint32_t a, uint32_t b) { return a > b ? a : b; }
static uint32_t least_of(Depths *t, const Way *w) {
    uint32_t d = 0;
    switch (w->is) {
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP: for (size_t i = 0; i < w->n; i++) d = larger(d, depth(t, w->parts[i].of())); return d + 1;
        case WAY_ENUM: d = 1000; for (size_t i = 0; i < w->n; i++) { uint32_t x = w->parts[i].of ? depth(t, w->parts[i].of()) : 0; if (x < d) d = x; } return d + 1;
        case WAY_ROW: case WAY_BOX: return depth(t, w->of()) + 1;
        case WAY_LIST: case WAY_MAP: case WAY_MAY: case WAY_OPT: (void)depth(t, w->of()); return 1;
        default: return 1;
    }
}
static Depths depths(void) {
    Depths t = {.n = 0};
    (void)depth(&t, recipe_way_RRecipe()); (void)depth(&t, recipe_way_RStuffs());
    for (bool more = true; more;) {
        size_t had = t.n; more = false;
        for (size_t i = 0; i < t.n; i++) { uint32_t d = least_of(&t, t.of[i]); if (d < t.deep[i]) { t.deep[i] = d; more = true; } }
        more |= t.n != had;
    }
    return t;
}
static void *room(Dice *d, size_t bytes) { size_t cap = 0; void *p = mem_grow(d->m, NULL, &cap, bytes + 1, 1); memset(p, 0, bytes + 1); return p; }
static void make(Dice *d, Depths *t, const Way *w, uint32_t deep, void *out) {
    static const char *const WORD[] = {"", "Steel", "a \"b\"\n", "\xc3\xa9\xe2\x82\xac", "\x01\x7f", "none", "x\\y", "models/a.glb"}; static const double REAL[] = {0., -0., 1., .1, 1e16, 1e-7, -2.5, 1e300, 123456.789, (double)INFINITY, (double)NAN};
    char *o = out;
    switch (w->is) {
        case WAY_F64: { double x = REAL[roll(d, (uint32_t)(sizeof REAL / sizeof *REAL))]; memcpy(o, &x, sizeof x); break; }
        case WAY_F32: { float x = (float)REAL[roll(d, 7)]; memcpy(o, &x, sizeof x); break; }
        case WAY_UINT: case WAY_INT: { uint64_t x = roll(d, 2); if (x) x = roll(d, 9); else { x = roll(d, 0x7fffffff); x <<= roll(d, 34); } memcpy(o, &x, w->size); break; }
        case WAY_BOOL: { bool x = roll(d, 2); memcpy(o, &x, sizeof x); break; }
        case WAY_TEXT: { Text x = recipe_words(WORD[roll(d, (uint32_t)(sizeof WORD / sizeof *WORD))]); memcpy(o, &x, sizeof x); break; }
        case WAY_JSON: { d->none = true; Json x = {.kind = JSON_NULL}; memcpy(o, &x, sizeof x); break; }
        case WAY_JSON_MAP: { d->none = true; Json x = {.kind = JSON_OBJECT}; memcpy(o, &x, sizeof x); break; }
        case WAY_XF: { uint32_t a = roll(d, 90), b = roll(d, 90); Xf x = xf_at(d3(1., 2., 3.), d3(a, 0., b)); memcpy(o, &x, sizeof x); break; }
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP: for (size_t i = 0; i < w->n; i++) make(d, t, w->parts[i].of(), deep ? deep - 1 : 0, o + w->parts[i].at); break;
        case WAY_WORDS: { uint32_t x = roll(d, (uint32_t)w->n); memcpy(o, &x, sizeof x); break; }
        case WAY_ENUM: {
            uint32_t x = roll(d, (uint32_t)w->n), low = 0;
            for (uint32_t i = 0; i < w->n; i++) if ((w->parts[i].of ? depth(t, w->parts[i].of()) : 0) < (w->parts[low].of ? depth(t, w->parts[low].of()) : 0)) low = i;
            if (w->parts[x].of && depth(t, w->parts[x].of()) > deep) x = low;
            memcpy(o, &x, sizeof x);
            if (w->parts[x].of) make(d, t, w->parts[x].of(), deep ? deep - 1 : 0, o + w->parts[x].at);
            break;
        }
        case WAY_LIST: case WAY_MAP: {
            const Way *in = w->of(); struct { char *p; size_t n, cap; } l = {0};
            if (deep > depth(t, in)) l.n = roll(d, 3);
            l.cap = l.n; if (l.n) l.p = room(d, l.n * in->size);
            for (size_t i = 0; i < l.n; i++) make(d, t, in, deep - 1, l.p + i * in->size);
            memcpy(o, &l, sizeof l); break;
        }
        case WAY_ROW: for (size_t i = 0; i < w->n; i++) make(d, t, w->of(), deep ? deep - 1 : 0, o + i * w->of()->size); break;
        case WAY_BOX: case WAY_MAY: {
            const Way *in = w->of(); char *p = NULL;
            if (w->is == WAY_BOX || (deep > depth(t, in) && roll(d, 2))) { p = room(d, in->size); make(d, t, in, deep ? deep - 1 : 0, p); }
            memcpy(o, &p, sizeof p); break;
        }
        case WAY_OPT: { bool is = deep > depth(t, w->of()) && roll(d, 2); memcpy(o, &is, sizeof is); if (is) make(d, t, w->of(), deep - 1, o + w->v); break; }
        case WAY_KEYED: for (int i = 0; i < 32; i++) o[i] = (char)roll(d, 256); d->none = true; break;
        case WAY_MADE: { void *p = NULL; if (roll(d, 4)) { p = room(d, w->of()->size); make(d, t, w->of(), deep ? deep - 1 : 0, p); } memcpy(o, &p, sizeof p); d->none = true; break; }
        case WAY_LATER: d->none = true; break;
    }
}
static bool alike(Text a, Text b) { return recipe_alike(a, b); }
static Text as_json(Mem *m, const Way *w, const void *of) { JsonOut o = json_out(m, false); recipe_json(&o, w, of); return (Text){(const char *)o.to.p, o.to.n}; }

/// One of each kind in turn. How much was read back.
static size_t made(Depths *t, uint32_t seed, size_t n, bool spoil) {
    size_t good = 0;
    for (size_t i = 0; i < n; i++) {
        Mem m; mem_open(&m);
        Dice d = {.s = seed + i * 977, .m = &m}; const Way *w = t->of[(i + seed) % t->n];
        for (int k = 0; k < 4; k++) (void)roll(&d, 2);
        void *a = room(&d, w->size), *b = room(&d, w->size);
        make(&d, t, w, 3 + roll(&d, 8), a);
        Text said = recipe_debug(&m, w, a);
        if (spoil) {
            char *p = room(&d, said.n * 2 + 64); memcpy(p, said.p, said.n); size_t long_ = said.n;
            for (uint32_t k = 1 + roll(&d, 3); k && long_; k--) {
                size_t at = roll(&d, (uint32_t)long_), some = roll(&d, 12);
                if (some > long_ - at) some = long_ - at;
                if (roll(&d, 3) == 0) long_ = at; else if (roll(&d, 2)) { memmove(p + at, p + at + some, long_ - at - some); long_ -= some; } else p[at] = "\"\\{}[](),:0u-9N"[roll(&d, 15)];
            }
            if (recipe_read(&m, w, (Text){p, long_}, b)) { (void)recipe_debug(&m, w, b); (void)as_json(&m, w, b); good++; }
        } else {
            Text j = as_json(&m, w, a); (void)recipe_nothing(w, a);
            if (!memmem(said.p, said.n, "NaN", 3) && !recipe_same(w, a, a)) give_up("a thing is not itself");
            if (recipe_read(&m, w, said, b)) { good++; if (!alike(recipe_debug(&m, w, b), said) || !alike(as_json(&m, w, b), j)) give_up("read back as another thing"); }
            else if (!d.none) { printf("not read back: %.*s\n", (int)(said.n > 300 ? 300 : said.n), said.p); exit(1); }
        }
        RAssetRecipe *x = room(&d, sizeof *x); RecipeKey k[8] = {0};
        make(&d, t, recipe_way_RAssetRecipe(), 9, x);
        for (size_t p = 0; p < x->parts.n && p < 8; p++) {
            const RShape *s = &x->parts.p[p].shape; RU32Opt tris; const RecipeFile file = {recipe_words("models/a.glb"), {{7}}};
            k[p] = recipe_part_key(&m, x->name, (uint32_t)p, 1, (uint32_t)p, &x->parts.p[p], &file, 1);
            (void)recipe_grown(s); (void)recipe_open(s); (void)recipe_leafy(s); (void)recipe_shade(s); (void)recipe_uv(s); (void)recipe_is_fine(s); (void)recipe_said(s); (void)recipe_fine(s, &tris); (void)recipe_shape_name(s);
            RShape other = recipe_shared(&m, s, 3); (void)recipe_debug(&m, recipe_way_RShape(), &other);
        }
        (void)recipe_asset_key(&m, x, k, x->parts.n < 8 ? x->parts.n : 8);
        mem_close(&m);
    }
    return good;
}
static void *runs(void *of) { Depths t = depths(); size_t *seed = of; *seed = made(&t, (uint32_t)*seed, 300, false); return NULL; }

int main(int n, char **a) {
    size_t many = n > 2 ? (size_t)atoi(a[2]) : 0; Depths t = depths();
    if (n < 3) return 1;
    if (!strcmp(a[1], "race")) {
        pthread_t on[16]; size_t seed[16];
        for (size_t i = 0; i < many && i < 16; i++) { seed[i] = i * 131; if (pthread_create(&on[i], NULL, runs, &seed[i])) return 1; }
        for (size_t i = 0; i < many && i < 16; i++) pthread_join(on[i], NULL);
        printf("%zu threads\n", many); return 0;
    }
    size_t good = made(&t, 1, many, !strcmp(a[1], "spoil"));
    printf("%zu kinds, %zu made, %zu read\n", t.n, many, good);
    return 0;
}
