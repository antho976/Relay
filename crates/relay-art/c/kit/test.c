// Pieces that snap together, by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test pieces            each piece of each style at each of its four levels: sound, nothing flat, never more triangles farther off, light enough for a game;
//                          its boxes and sockets
//   test fits <style> [cell thick high seed]    every two that may stand side by side do meet: no gap, no step, no two faces in one place, no open end
//   test wrong             that this is seen where it is not so: a wall 3 mm out, 4 mm away, a corner with no post, one wall twice, a piece of one's own
//   test seen              whole buildings looked at from outside and from their rooms: no face from behind
//   test spoilt <n>        n sets and plans with numbers and letters of any kind: refused with a reason, or made
//   test race <n>          n threads at once
// run: pieces
// run: fits castle
// run: fits station
// run: fits townhouse
// run: fits castle 3 .5 3.2 3
// run: wrong
// run: seen
// run: spoilt 400
// threads: race 4
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kit/kit.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static RSnap usual(size_t style, const char *what) {
    Text t = recipe_words(snug_STYLES[style]); SnugUsual u = snug_usual(t);
    return (RSnap){.style = t, .what = recipe_words(what), .size = {{u.cell, u.thick, u.high}}, .rise = u.rise, .age = u.age, .seed = 1};
}
static uint64_t grown(const RSnap *s, uint8_t level, size_t *tris, bool strict) {
    Mem m; mem_open(&m); uint64_t h = 3;
    for (uint8_t part = 0; part < 9; part++) {
        Mesh o; Why why = snug_grow(&m, s, part, level, &o);
        if (why) { if (strict) give_up(why); h = more(h, why, strlen(why)); break; }
        const char *wrong = mesh_wrong(&o);
        if (wrong) give_up(wrong);
        for (size_t i = 0; i < o.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(o.at, i).c[k])) give_up("a point that is nowhere");
        for (size_t f = 0; strict && f < faces_of(&o); f++) if (len(face_way(&o, f)) < 1e-10f) give_up("a triangle with no area");
        *tris += mesh_tris(&o); h = more(more(h, o.at.p, o.at.n * sizeof *o.at.p), o.corners.p, o.corners.n * 4);
    }
    mem_close(&m);
    return h;
}
static void pieces(void) {
    uint64_t h = 1; size_t many = 0, all[4] = {0}, big = 0; const char *biggest = "";
    for (size_t st = 0; st < 3; st++) for (size_t p = 0; p < snug_many(); p++) {
        RSnap s = usual(st, snug_piece(p)->name); size_t last = 0;
        if (!snug_has(s.style, p)) continue;
        many++;
        for (uint8_t l = 0; l < 4; l++) {
            size_t tris = 0, again = 0; uint64_t a = grown(&s, l, &tris, true);
            if (l < 2 && a != grown(&s, l, &again, true)) give_up("one piece came out two ways");
            if (!tris) give_up("a piece of nothing");
            if (l && tris > last) { printf("%s %s: %zu triangles at level %d, %zu before\n", snug_STYLES[st], s.what.p, tris, l, last); give_up("more triangles farther off"); }
            last = tris; h = more(h, &a, sizeof a); all[l] += tris;
            if (!l && tris > big) { big = tris; biggest = snug_piece(p)->name; }
        }
        if (last > 700) { printf("%s %s: %zu\n", snug_STYLES[st], snug_piece(p)->name, last); give_up("too many triangles for what is far off"); }
        Mem m; mem_open(&m);
        SnugBoxes b = snug_boxes(&m, &s); SnugSockets o = snug_sockets(&m, &s);
        for (size_t i = 0; i < b.n; i++) for (int k = 0; k < 3; k++) if (!(b.p[i].size.c[k] > 0.)) give_up("a box with no size");
        if (snug_piece(p)->is == SNUG_WALL && (!b.n || o.n < 4)) give_up("a wall without a body, or without its sockets");
        mem_close(&m);
    }
    if (big > 30000) give_up("too many triangles for one piece");
    printf("%zu pieces, %zu %zu %zu %zu triangles at their four levels, at most %zu (%s) %016llx\n", many, all[0], all[1], all[2], all[3], big, biggest, (unsigned long long)h);
}
static size_t style_at(const char *name) { for (size_t i = 0; i < 3; i++) if (!strcmp(snug_STYLES[i], name)) return i; give_up("no such style"); }
static void said(const SnugFit *f) { for (size_t i = 0; i < f->faults.n && i < 12; i++) { const SnugFault *x = &f->faults.p[i]; printf("  %s: %s and %s, %.1f mm at (%.3f, %.3f, %.3f), %s\n", x->wrong, x->a, x->b, x->mm, (double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2], x->how); } }
static void fits(int argc, char **argv) {
    RSnap s = usual(style_at(argc > 2 ? argv[2] : "castle"), ""); Mem m;
    if (argc > 6) { double c = atof(argv[3]); s.rise *= c / s.size.c[0]; s.size = d3(c, atof(argv[4]), atof(argv[5])); s.seed = strtoull(argv[6], NULL, 10); }
    mem_open(&m);
    SnugFit f = snug_fit(&m, &s, (SnugOfs){0}, 4);
    if (f.faults.n) { said(&f); give_up("pieces that do not meet"); }
    if (f.pairs < 100 || f.places < 100000) give_up("hardly looked at");
    printf("%zu pairs meet, %zu places, the largest step %.1f mm\n", f.pairs, f.places, ceil(f.worst * 5.) / 5.);
    mem_close(&m);
}
static size_t place_of(const char *name) { return snug_which(recipe_words(name)); }
static void expect(const RSnap *s, SnugOfs of, const SnugPuts *puts, const char *what, const char *wrong) {
    Mem m; mem_open(&m); SnugFit f = snug_fit_placed(&m, s, of, puts, 2); bool found = !*wrong && !f.faults.n;
    for (size_t i = 0; i < f.faults.n; i++) found |= !strcmp(f.faults.p[i].wrong, wrong);
    if (!found) { printf("%s: wanted %s\n", what, *wrong ? wrong : "nothing"); said(&f); give_up("the check does not see it"); }
    mem_close(&m);
}
static void faults(void) {
    size_t seen = 0;
    for (size_t st = 0; st < 3; st++) {
        RSnap s = usual(st, ""); Mem m; mem_open(&m); double c = s.size.c[0]; size_t wall = place_of("Wall"), other = place_of("Wall2"); SnugOfs none = {0};
        #define ROW_(...) ({ SnugPuts p = {0}; const SnugPut q[] = {__VA_ARGS__}; for (size_t i = 0; i < sizeof q / sizeof *q; i++) PUSH(&m, p, q[i]); p; })
        // Four in a row, so that the two amid it have a neighbour at each end.
        SnugPuts good = ROW_({wall, {{0., 0., 0.}}, 0.}, {other, {{c, 0., 0.}}, 0.}, {wall, {{2. * c, 0., 0.}}, 0.}, {place_of("EndLeft"), {{0., 0., 0.}}, 0.}, {place_of("EndRight"), {{3. * c, 0., 0.}}, 0.});
        expect(&s, none, &good, "a row", "");
        SnugPuts out = ROW_({wall, {{0., 0., 0.}}, 0.}, {other, {{c, 0.003, 0.}}, 0.}, {wall, {{2. * c, 0., 0.}}, 0.});
        expect(&s, none, &out, "3 mm out", "step");
        SnugPuts apart = ROW_({wall, {{0., 0., 0.}}, 0.}, {other, {{c + 0.004, 0., 0.}}, 0.});
        expect(&s, none, &apart, "4 mm apart", "gap");
        SnugPuts bare = ROW_({wall, {{0., c, 0.}}, 0.}, {wall, {{c, c, 0.}}, -90.});
        expect(&s, none, &bare, "a corner with no post", "open");
        SnugPuts posted = ROW_({wall, {{0., c, 0.}}, 0.}, {wall, {{c, c, 0.}}, -90.}, {place_of("CornerOut"), {{c, c, 0.}}, 0.}, {place_of("EndLeft"), {{0., c, 0.}}, 0.}, {place_of("EndRight"), {{c, 0., 0.}}, -90.});
        expect(&s, none, &posted, "a corner with one", "");
        SnugPuts twice = ROW_({wall, {{0., 0., 0.}}, 0.}, {wall, {{0., 0., 0.}}, 0.});
        expect(&s, none, &twice, "one wall twice", "double");
        // Somebody's own: a plain slab as thick as the wall. And the wall itself under another name.
        Mesh slab = {0}, same = {0};
        const double y1 = s.size.c[1], z1 = s.size.c[2];
        for (int i = 0; i < 8; i++) PUSH(&m, slab.at, v3((float)(i & 1 ? c : 0.), (float)(i & 2 ? y1 : 0.), (float)(i & 4 ? z1 : 0.)));
        static const uint32_t FACES[4][4] = {{0, 1, 5, 4}, {3, 2, 6, 7}, {4, 5, 7, 6}, {2, 3, 1, 0}};
        PUSH(&m, slab.from, 0u);
        for (int f = 0; f < 4; f++) for (int t = 0; t < 2; t++) { for (int k = 0; k < 3; k++) PUSH(&m, slab.corners, FACES[f][(const int[2][3]){{0, 1, 2}, {0, 2, 3}}[t][k]]); PUSH(&m, slab.from, (uint32_t)slab.corners.n); }
        RSnap one = s; one.what = recipe_words("Wall"); PUSH(&m, same.from, 0u);
        for (uint8_t p = 0; p < 9; p++) { Mesh x; if (snug_grow(&m, &one, p, 0, &x)) break; if (!x.corners.n) continue; if (!same.corners.n) same = mesh_copy(&m, &x); else mesh_add(&m, &same, &x); }
        SnugOfs mine = {0}; PUSH(&m, mine, ((SnugOf){"Slab", &slab, wall})); PUSH(&m, mine, ((SnugOf){"Same", &same, wall}));
        SnugPuts ill = ROW_({wall, {{0., 0., 0.}}, 0.}, {snug_many(), {{c, 0., 0.}}, 0.}, {wall, {{2. * c, 0., 0.}}, 0.}), well = ROW_({wall, {{0., 0., 0.}}, 0.}, {snug_many() + 1, {{c, 0., 0.}}, 0.}, {other, {{2. * c, 0., 0.}}, 0.}, {place_of("EndLeft"), {{0., 0., 0.}}, 0.}, {place_of("EndRight"), {{3. * c, 0., 0.}}, 0.});
        SnugFit f = snug_fit_placed(&m, &s, mine, &ill, 2);
        if (!f.faults.n) give_up("a plain slab passes for a wall");
        expect(&s, mine, &well, "one's own that fits", "");
        mem_close(&m); seen += 8;
    }
    printf("%zu told right\n", seen);
}
static void seen(void) {
    static const struct { const char *rows[4], *roof; uint32_t storeys; } P[3][2] = {{{{"####", "####", "#S##", "####"}, "gable", 2}, {{"##..", "####", "####", "o##o"}, "flat", 2}}, {{{"####", "####", "#S##", "####"}, "flat", 2}, {{"##..", "####", "####", "o##o"}, "flat", 2}}, {{{"####", "####", "#S##", "####"}, "gable", 3}, {{"##..", "##..", "####", "####"}, "hip", 2}}};
    size_t met = 0, behind = 0;
    for (size_t st = 0; st < 3; st++) for (int i = 0; i < 2; i++) {
        RSnap s = usual(st, ""); Mem m; mem_open(&m); SnugPlan p = {.storeys = P[st][i].storeys, .roof = recipe_words(P[st][i].roof), .windows = 0.5, .seed = 3};
        for (int y = 0; y < 4; y++) PUSH(&m, p.rows, recipe_words(P[st][i].rows[y]));
        SnugSeen o = snug_seen(&m, &s, (SnugOfs){0}, &p, 12000, 4);
        if (o.met < 8000) give_up("looks that met nothing");
        if (o.behind * 500 > o.met) { printf("%s, %s: %zu of %zu, most of them of %s\n", snug_STYLES[st], P[st][i].roof, o.behind, o.met, o.worst); give_up("faces seen from behind"); }
        met += o.met; behind += o.behind; mem_close(&m);
    }
    printf("%zu looks, %s a face from behind\n", met, behind * 1000 > met ? "one in 1000 at" : "fewer than one in 1000 at");
}
static double any(uint32_t *s, double usual_) {
    static const double ODD[] = {0., -1., 1e-9, 1e9, 1e300, -1e300, INFINITY, -INFINITY, NAN, 0.1, 1., 2.4, 12., 12.0001, 64.};
    uint32_t r = next(s) % 10;
    return r < 6 ? usual_ * (0.5 + (double)(next(s) % 1000) / 1000.) : r < 7 ? usual_ : ODD[next(s) % (sizeof ODD / sizeof *ODD)];
}
static uint64_t spoilt_one(uint32_t s, size_t *made) {
    static const char *const ROOFS[] = {"flat", "gable", "hip", "cone", "none", "dome", ""}; uint64_t h = s; Mem m; mem_open(&m);
    size_t st = next(&s) % 3; size_t p = next(&s) % snug_many(); RSnap a = usual(st, next(&s) % 40 ? snug_piece(p)->name : "Wal");
    if (next(&s) % 30 == 0) a.style = T("cottage");
    for (int k = 0; k < 3; k++) if (next(&s) % 3 == 0) a.size.c[k] = any(&s, a.size.c[k]);
    if (next(&s) % 3 == 0) a.rise = any(&s, a.rise);
    if (next(&s) % 3 == 0) a.age = any(&s, a.age);
    if (next(&s) % 5) a.seed = next(&s); else a.seed = UINT64_MAX;
    size_t tris = 0; uint64_t g = grown(&a, (uint8_t)(next(&s) % 6), &tris, false); h = more(h, &g, 8);
    SnugPlan plan = {.windows = any(&s, 0.5)}; uint32_t z = next(&s); plan.storeys = z % 9 ? z / 9 % 4 : z; plan.roof = recipe_words(ROOFS[next(&s) % 7]); plan.seed = next(&s); SnugPuts puts = {0}; const bool tidy = next(&s) % 2; const size_t wide = 2 + next(&s) % 4;
    for (uint32_t i = 0, n = next(&s) % 7; i < n; i++) { size_t w = tidy ? wide : next(&s) % 7; Bytes b = {0}; for (size_t k = 0; k < w; k++) { uint32_t odd = next(&s) % 9 ? 8 : 9; PUSH(&m, b, (uint8_t)(tidy ? "##o"[next(&s) % (i && k ? 1 : 3)] : "##o#S. #x"[next(&s) % odd])); } PUSH(&m, plan.rows, ((Text){(const char *)b.p, w})); }
    for (uint32_t i = 0, n = tidy ? 0 : next(&s) % 4; i < n; i++) { uint32_t r[5]; for (int k = 0; k < 5; k++) r[k] = next(&s); PUSH(&m, plan.marks, ((SnugMark){(int32_t)(r[0] % 8) - 1, (int32_t)(r[1] % 8) - 1, "neswq"[r[2] % 5], r[3] % 4, r[4] % (snug_many() + 1)})); }
    Why why = snug_lay(&m, &a, &plan, &puts);
    if (why) h = more(h, why, strlen(why)); else { h = more(h, &puts.n, sizeof puts.n); *made += puts.n > 0; }
    mem_close(&m);
    return h;
}
static void spoilt(size_t n) { uint64_t h = 1; size_t made = 0; for (size_t i = 0; i < n; i++) { uint64_t x = spoilt_one((uint32_t)i * 7919u + 1u, &made); h = more(h, &x, 8); } printf("%zu tried, %zu buildings among them\n", n, made); }
static void *racer(void *of) {
    (void)of; size_t tris = 0; Mem m; mem_open(&m); uint64_t *h = malloc(8);
    if (!h) give_up("no memory");
    RSnap s = usual(1, "Door"); *h = grown(&s, 0, &tris, true); s = usual(0, "CornerOut"); *h ^= grown(&s, 0, &tris, true);
    s = usual(1, ""); SnugPlan p = {.storeys = 1, .roof = T("flat"), .seed = 1}; PUSH(&m, p.rows, T("##")); SnugPuts puts = {0};
    if (snug_lay(&m, &s, &p, &puts)) give_up("a plan of two cells is refused");
    SnugFit f = snug_fit_placed(&m, &s, (SnugOfs){0}, &puts, 3); *h += f.places;
    mem_close(&m);
    return h;
}
static void race(size_t n) {
    pthread_t t[16]; uint64_t first = 0;
    if (n > 16) n = 16;
    for (size_t i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racer, NULL)) give_up("no thread");
    for (size_t i = 0; i < n; i++) { void *h; pthread_join(t[i], &h); if (!i) first = *(uint64_t *)h; if (*(uint64_t *)h != first) give_up("threads that do not agree"); free(h); }
    printf("%zu threads agree\n", n);
}
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *what = argc > 1 ? argv[1] : ""; size_t n = argc > 2 ? strtoull(argv[2], NULL, 10) : 4;
    if (!strcmp(what, "pieces")) pieces(); else if (!strcmp(what, "fits")) fits(argc, argv); else if (!strcmp(what, "wrong")) faults(); else if (!strcmp(what, "seen")) seen();
    else if (!strcmp(what, "spoilt")) spoilt(n); else if (!strcmp(what, "race")) race(n); else give_up("test pieces | fits <style> | wrong | seen | spoilt <n> | race <n>");
}
