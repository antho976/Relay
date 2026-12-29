// Trees, rocks, land, water and what is built, by themselves, with no Rust round them, for the tools that find memory errors and threads
// that clash (check.sh).
//   test kinds         one of each kind and each word (said.h), each from two distances, on one thread and on four
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or made
//   test masons        what holds a wall's stones lies behind them at its ends and in its doors; a brick house is of bricks all round; one can walk
//                      into a castle; a chimney's cap lies on its stack; a twisted column winds
//   test race <n>      n threads at once, with one memory of what was raised
//   test looks         what a picture showed to be wrong once, by a number that says it (c/cloud/17.md)
// run: kinds
// run: looks
// run: masons
// run: spoilt 500
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "world/course.h"
#include "call/house.h"
#include "world/tree.h"
#include "world/world.h"

static const char *const SAID[] = {
#include "world/said.h"
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { float x = AT(m->at, i).c[k]; if (x != x) x = 0.f; h = more(h, &x, 4); }
    return more(more(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
}
/// What ivy climbs, a castle stands on or a ruin was: a box, whatever is asked for.
static Why thinned(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) {
    (void)of; (void)s; (void)most_;
    static const uint32_t FACES[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    V3s at = {0}; Ids from = {0}, corners = {0};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? 2.f : -2.f, i & 2 ? 1.f : -1.f, i & 4 ? 3.f : 0.f));
    PUSH(m, from, 0u);
    for (int f = 0; f < 6; f++) { for (int k = 0; k < 4; k++) PUSH(m, corners, FACES[f][k]); PUSH(m, from, (uint32_t)corners.n); }
    *out = mesh_of_faces(m, at, from, corners);
    return NULL;
}
static uint64_t grown(const char *said, int level, unsigned threads, WorldKept *kept, bool may_refuse, size_t *made) {
    Mem m; mem_open(&m);
    RGrown g; Mesh out = {0}; uint64_t h = 7; Text t = {said, strlen(said)};
    if (!recipe_read(&m, recipe_way_RGrown(), t, &g)) { if (!may_refuse) give_up("one of said.h cannot be read"); mem_close(&m); return 1; }
    if (level >= 0) g.level = (uint8_t)level;
    WorldNeeds needs = {NULL, threads, kept, thinned};
    Why why = wild_grow(&m, &g, &needs, &out);
    if (why) h = more(h, why, strlen(why)); else { h = sum_mesh(h, &out); if (made) ++*made; }
    mem_close(&m);
    return h;
}
static void kinds(void) {
    uint64_t h = 1; size_t made = 0; WorldKept kept;
    wild_keep(&kept);
    for (int i = 0; i < MANY; i++) for (int level = 1; level < 3; level++) {
        if (getenv("TELL")) fprintf(stderr, "%ld %.60s\n", (long)(clock() / 1000), SAID[i]);
        uint64_t a = grown(SAID[i], level, 1, NULL, false, &made), b = grown(SAID[i], level, 4, &kept, false, NULL);
        if (a != b) { printf("%s\n", SAID[i]); give_up("one thread and four do not make the same"); }
        h = more(h, &a, 8);
    }
    wild_forget(&kept);
    printf("%d kinds from two distances, %zu made: %016llx\n", MANY, made, (unsigned long long)h);
}
/// A land another call raised lies on the disk: what is read back grows the same.
static void laid(void) {
    char dir[] = "/tmp/art-land-XXXXXX", in[64];
    if (!mkdtemp(dir)) give_up("no folder to be had");
    Shelf shelf = {.dir = dir, .cap = 1 << 30};
    WorldKept had[2];
    uint64_t freed = 0;
    int many = 0;
    for (int k = 0; k < 2; k++) { wild_keep(&had[k]); had[k].shelf = &shelf; }
    for (int i = 0; i < MANY; i++) if (strstr(SAID[i], "Land")) { if (grown(SAID[i], 1, 2, &had[0], false, NULL) != grown(SAID[i], 1, 2, &had[1], false, NULL)) { printf("%s\n", SAID[i]); give_up("a land from the disk is another"); } many++; }
    for (int k = 0; k < 2; k++) wild_forget(&had[k]);
    shelf_trim(dir, 0, &freed);
    // What went so soon after it was used is written down as well (shelf_went).
    snprintf(in, sizeof in, "%s/short", dir);
    unlink(in);
    snprintf(in, sizeof in, "%s/land", dir);
    if (!freed || rmdir(in)) give_up("no land was kept");
    // A store that lets go of what is hours old at most leaves a note of it (paint/shelf.c, shelf_went).
    snprintf(in, sizeof in, "%s/short", dir);
    unlink(in);
    if (rmdir(dir)) give_up("a store leaves more than its note");
    printf("%d on the disk; ", many);
}
/// Digits changed for others, a sign put before a number, words cut: what is read of it is odd, but not so large that it takes for ever.
static void spoil(char *t, uint32_t *s) {
    size_t n = strlen(t), many = 1 + next(s) % 4;
    for (size_t k = 0; k < many; k++) for (int tries = 0; tries < 50; tries++) {
        size_t i = 1 + next(s) % (n - 1);
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] != '.' && next(s) % 3) { t[i] = (char)('1' + next(s) % 9); break; }
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] == ' ') { t[i] = "-0"[next(s) % 2]; break; }
        if (t[i] >= 'a' && t[i] <= 'z' && next(s) % 40 == 0) { t[i] = 'q'; break; }
    }
}
static void spoilt(int n) {
    uint64_t h = 1; size_t made = 0; static char t[4096];
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5;
        const char *of = SAID[next(&s) % MANY];
        if (strlen(of) >= sizeof t) continue;
        memcpy(t, of, strlen(of) + 1);
        spoil(t, &s);
        if (getenv("TELL")) { fprintf(stderr, "%d %s\n", i, t); }
        uint64_t a = grown(t, 1 + (int)(next(&s) % 2), 1, NULL, true, &made);
        h = more(h, &a, 8);
    }
    printf("%d spoilt, %zu made: %016llx\n", n, made, (unsigned long long)h);
}
typedef struct { WorldKept *kept; uint64_t h; } Racer;
static void *run(void *of) { Racer *r = of; for (int i = 0; i < MANY; i++) { uint64_t a = grown(SAID[i], 2, 3, r->kept, false, NULL); r->h = more(r->h, &a, 8); } return NULL; }
static void race(int n) {
    WorldKept kept; pthread_t t[16]; Racer r[16];
    if (n > 16) n = 16;
    wild_keep(&kept);
    for (int i = 0; i < n; i++) { r[i] = (Racer){&kept, 1}; if (pthread_create(&t[i], NULL, run, &r[i])) give_up("no thread"); }
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (r[i].h != r[0].h) give_up("two threads did not make the same");
    wild_forget(&kept);
    printf("%d threads alike: %016llx\n", n, (unsigned long long)r[0].h);
}
/// The roots of a flat crown's rolls are those `pow` gives, as in the Rust: these three are not what `sqrt` gives.
static void rooted(void) {
    static const double ROLLS[] = {0x1.1eaeec862c1b5p-1, 0x1.e6830444a3a82p-1, 0x1.5e00f754e59ap-3};
    volatile double half = 0.5;
    for (size_t i = 0; i < COUNT(ROLLS); i++) if (grove_out(ROLLS[i], false) != pow(ROLLS[i], half)) give_up("a flat crown's roll is not rooted as the Rust roots it");
}
/// A flat crown with no bare trunk under it had a trunk of no height, and places that were 0 / 0.
static void bare(void) {
    static const char *const FLAT[] = {"umbrella", "giant"};
    for (size_t i = 0; i < COUNT(FLAT); i++) for (uint8_t part = 0; part < (i ? 1 : 2); part++) {
        Mem mem, *m = &mem;
        mem_open(m);
        const RGrown g = {.what = {.is = GROWN_KIND_TREE, .tree = {.kind = recipe_words(FLAT[i]), .high = 14., .wide = 18.9, .seed = 6, .leaves = 1., .own.clear = {true, 0.}}}, .part = part, .level = 1};
        const WorldNeeds needs = {NULL, 2, NULL, thinned};
        Mesh out = {0};
        if (wild_grow(m, &g, &needs, &out)) give_up("no tree without a bare trunk");
        for (size_t p = 0; p < out.at.n; p++) if (!(len(AT(out.at, p)) < 100.f)) give_up("a tree has places that are none");
        mem_close(m);
    }
}
// ---- looks
static Mesh one(Mem *m, RGrownKind what, uint8_t part) {
    const RGrown g = {.what = what, .part = part, .level = 0};
    const WorldNeeds needs = {NULL, 4, NULL, thinned};
    Mesh out = {0}; Why why = wild_grow(m, &g, &needs, &out);
    if (why) give_up(why);
    return out;
}
static Mesh a_tree(Mem *m, const char *kind, double high, double wide_, uint8_t part) { return one(m, (RGrownKind){.is = GROWN_KIND_TREE, .tree = {.kind = recipe_words(kind), .high = high, .wide = wide_, .seed = 3, .leaves = 1.}}, part); }
static Mesh a_plant(Mem *m, const char *kind, double high, double wide_, uint32_t n, uint8_t part) { return one(m, (RGrownKind){.is = GROWN_KIND_PLANT, .plant = {.kind = recipe_words(kind), .high = high, .wide = wide_, .n = n, .seed = 2}}, part); }
static Mesh a_rock(Mem *m, const char *kind, double x, double y, double z, uint64_t seed) { return one(m, (RGrownKind){.is = GROWN_KIND_ROCK, .rock = {.size = d3(x, y, z), .kind = recipe_words(kind), .seed = seed, .rough = 0.5, .fine = 110}}, 0); }
static bool good = true;
static void held(const char *what, double is, double lo, double hi) { const bool ok = is >= lo && is <= hi; good &= ok; printf("%s%s %.3f, wanted %g to %g\n", ok ? "" : "BAD ", what, is, lo, hi); }
/// How long a valley keeps to one row or column of the map: the mean of the 40 longest, in places.
static double ruled(Mem *m, const char *kind, double size, double high) {
    const RLand l = {.size = size, .high = high, .kind = recipe_words(kind), .seed = 7, .res = 513, .erode = 1.}; const WorldNeeds needs = {NULL, 4, NULL, thinned}; const Ground *g; int kept; Ids longest = {0};
    Why why = terra_of(m, &l, &needs, &g, &kept);
    if (why) give_up(why);
    const size_t n = g->n, d = 4;
    for (int turned = 0; turned < 2; turned++) for (size_t x = d; x + d < n; x++) {
#define H(x, y) (turned ? AT(g->h, (x) * n + (y)) : AT(g->h, (y) * n + (x)))
        uint32_t run_ = 0;
        for (size_t y = 0; y <= n; y++) {
            if (y < n) { const float z = H(x, y); if (z < H(x - d, y) && z < H(x + d, y) && z <= H(x - 1, y) && z <= H(x + 1, y)) { run_++; continue; } }
            if (run_) PUSH(m, longest, run_);
            run_ = 0;
        }
#undef H
    }
    double sum = 0.;
    for (int k = 0; k < 40; k++) { size_t best = 0; for (size_t i = 0; i < longest.n; i++) if (longest.p[i] > longest.p[best]) best = i; sum += (double)AT(longest, best); longest.p[best] = 0; }
    return sum / 40.;
}
static uint32_t root_of(Ids up, uint32_t i) { while (AT(up, i) != i) i = up.p[i] = AT(up, up.p[i]); return i; }
/// How much of all its cracks is one net round every block of it: `low` of what a stone is painted by, the most that hangs together of all there is.
static double netted(Mem *m, const char *kind) {
    double all = 0., one_ = 0.;
    for (uint64_t seed = 1; seed < 7; seed++) {
        const Mesh o = a_rock(m, kind, 1.5, 1.3, 1.1, seed); const Layer *l = mesh_layer(&o, MARK "low"); Ids up = {0}, many = {0}; uint32_t most_ = 0;
        for (size_t i = 0; i < o.at.n; i++) { PUSH(m, up, (uint32_t)i); PUSH(m, many, 0u); }
        for (size_t f = 0; f < faces_of(&o); f++) for (uint32_t c = AT(o.from, f); c + 1 < AT(o.from, f + 1); c++) { const uint32_t a = AT(o.corners, c), b = AT(o.corners, c + 1); if (l->data.f32.p[a] > 0.45f && l->data.f32.p[b] > 0.45f) up.p[root_of(up, a)] = root_of(up, b); }
        for (size_t i = 0; i < o.at.n; i++) if (l->data.f32.p[i] > 0.45f) { const uint32_t r = root_of(up, (uint32_t)i); all += 1.; if (++many.p[r] > most_) most_ = many.p[r]; }
        one_ += most_;
    }
    return one_ / most(all, 1.);
}
/// How many blades are lit from behind some of the way up and from before for the rest.
static double blades(Mem *m, const char *kind) {
    const Mesh o = a_plant(m, kind, 0.4, 1., 90, 0); const Layer *l = mesh_layer(&o, "normal"); double wrong = 0.;
    for (size_t f = 0; f < faces_of(&o); f++) {
        const uint32_t *c = &AT(o.corners, AT(o.from, f)); const V3 a = AT(o.at, c[0]), b = AT(o.at, c[1]), d = AT(o.at, c[2]), n = cross(sub(b, a), sub(d, a));
        V3 lit = add(add(l->data.v3.p[c[0]], l->data.v3.p[c[1]]), l->data.v3.p[c[2]]);
        wrong += dot(n, lit) <= 0.f;
    }
    return wrong / (double)faces_of(&o);
}
/// How thick a stem is between two heights, as the mean way of its skin from its middle there; `most_`: what is farther out is a limb.
static double thick(const Mesh *o, double from, double to, double most_) {
    double x = 0., y = 0., n = 0., r = 0.;
    for (int turn = 0; turn < 2; turn++) {
        double sx = 0., sy = 0., k = 0., sum = 0.;
        for (size_t i = 0; i < o->at.n; i++) { const V3 p = o->at.p[i]; const double far = hypot((double)p.c[0] - x, (double)p.c[1] - y); if ((double)p.c[2] < from || (double)p.c[2] > to || far > most_) continue; sx += (double)p.c[0]; sy += (double)p.c[1]; k += 1.; sum += far; }
        if (!(k > 8.)) give_up("no stem there");
        x = sx / k; y = sy / k; n = k; r = sum / n;
    }
    return r;
}
/// How bare the barest twelfth of a crown is against its mean.
static double slabs(Mem *m, const char *kind, double high, double wide_, double from, double to) {
    const Mesh o = a_tree(m, kind, high, wide_, 1); double all[12] = {0.}, sum = 0., least_ = 1e30;
    for (size_t i = 0; i < o.at.n; i++) { const double t = ((double)o.at.p[i].c[2] / high - from) / (to - from) * 12.; if (t >= 0. && t < 12.) all[(int)t] += 1.; }
    for (int i = 0; i < 12; i++) { sum += all[i]; least_ = least(least_, all[i]); }
    return least_ / (sum / 12.);
}
static double lowest(const Mesh *o) { Box3 b; if (!mesh_box(o, &b)) give_up("nothing"); return (double)b.lo.c[2]; }
/// Of a thin cliff's points, those of its largest piece: the least of eight.
static double unbroken(Mem *m) {
    double least_ = 1.;
    for (uint64_t seed = 1; seed < 9; seed++) {
        const Mesh o = one(m, (RGrownKind){.is = GROWN_KIND_ROCK, .rock = {.size = d3(1.5, 1.4, 6.5), .kind = recipe_words("cliff"), .seed = seed, .rough = 0.8, .fine = 110}}, 0);
        Ids up = {0}, many = {0}; uint32_t most_ = 0;
        for (size_t i = 0; i < o.at.n; i++) { PUSH(m, up, (uint32_t)i); PUSH(m, many, 0u); }
        for (size_t f = 0; f < faces_of(&o); f++) for (uint32_t c = AT(o.from, f); c + 1 < AT(o.from, f + 1); c++) up.p[root_of(up, AT(o.corners, c))] = root_of(up, AT(o.corners, c + 1));
        for (size_t i = 0; i < o.at.n; i++) if (++many.p[root_of(up, (uint32_t)i)] > most_) most_ = many.p[root_of(up, (uint32_t)i)];
        least_ = least(least_, (double)most_ / most((double)o.at.n, 1.));
    }
    return least_;
}
static void looks(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    held("a thin cliff is one piece, of its points", unbroken(m), 0.97, 1.);
    held("a valley's streams keep to the map's rows for", ruled(m, "valley", 1600., 340.), 0., 24.);
    held("a mountain's", ruled(m, "mountains", 4000., 1100.), 0., 24.);
    held("an island's", ruled(m, "island", 900., 120.), 0., 24.);
    held("a crag's cracks, how much of them is one net", netted(m, "crag"), 0., 0.18);
    held("a boulder's", netted(m, "boulder"), 0., 0.125);
    { const Mesh o = a_rock(m, "pebble", 0.3, 0.2, 0.12, 7); double w = 0.; for (size_t i = 0; i < o.at.n; i++) if (fabsf(o.at.p[i].c[0]) > 0.129f) w = most(w, fabs((double)o.at.p[i].c[1])); held("a pebble near its end, of its width", w / 0.1, 0.8, 1.); }
    held("blades of grass lit from behind", blades(m, "grass"), 0., 0.);
    held("of reed", blades(m, "reed"), 0., 0.);
    { const Mesh o = a_tree(m, "pine", 16., 6.7, 0); held("a pine's stem under its crown, of its foot", thick(&o, 5.6, 6.8, 0.6) / thick(&o, 2.2, 3.2, 0.6), 0.5, 0.93); held("how far it goes into the ground", -lowest(&o), 0.15, 1.); }
    { const Mesh o = a_tree(m, "oak", 11., 11.9, 1); const Layer *uv = mesh_layer(&o, "uv"); double lobed = 0., all = 0.; for (size_t i = 0; i < o.corners.n; i++) { const float v = 1.f - uv->data.v2.p[i].c[1]; all += 1.; lobed += v > 1.f / 3.f && v < 2.f / 3.f; } held("an oak's lobed leaves", lobed / all, 0.99, 1.); }
    held("a birch's barest height, of the mean", slabs(m, "birch", 13., 6., 0.32, 0.92), 0.4, 1.);
    { const Mesh o = a_plant(m, "moss", 0.07, 0.35, 2600, 0); double n = 0.; for (size_t i = 0; i < o.at.n; i++) n += o.at.p[i].c[2] < -0.006f && o.at.p[i].c[2] > -0.038f; held("shoots down a moss's edge", n, 400., 1e9); }
    {
        // Its middle against its rim, where it is broken: a funnel goes in as far as it is wide.
        const Mesh o = a_plant(m, "log", 0.7, 4., 6, 1); double x = 0., y = 0., z = 0., n = 0., in = 0., k = 0.;
#define ENDS(p) ((p).c[0] > 1.4f && (p).c[2] < 0.8f)
        for (size_t i = 0; i < o.at.n; i++) { const V3 p = o.at.p[i]; if (ENDS(p)) { x = most(x, (double)p.c[0]); y += (double)p.c[1]; z += (double)p.c[2]; n += 1.; } }
        for (size_t i = 0; i < o.at.n; i++) { const V3 p = o.at.p[i]; if (ENDS(p) && hypot((double)p.c[1] - y / n, (double)p.c[2] - z / n) < 0.05) { in += (double)p.c[0]; k += 1.; } }
        held("how far a log's end goes in, of its thickness", (x - in / most(k, 1.)) / 0.7, 0., 0.55);
#undef ENDS
    }
    { const Mesh o = a_tree(m, "palm", 10., 5., 0); double in = 1e9, out = 0.; for (size_t i = 0; i < o.at.n; i++) { const V3 p = o.at.p[i]; if (fabsf(p.c[2]) > 0.02f) continue; const double r = (double)hypotf(p.c[0], p.c[1]); in = least(in, r); out = most(out, r); } held("a palm's foot, its farthest side of its nearest", out / in, 1., 1.3); }
    mem_close(m);
    fflush(stdout);
    if (!good) give_up("something looks as it did");
    printf("looks: as they should\n");
}
// ---- what masons make
static Mesh made(Mem *m, RGrown *g) {
    const WorldNeeds needs = {NULL, 2, NULL, thinned}; Mesh out = {0}; Why why = wild_grow(m, g, &needs, &out);
    if (why) give_up(why);
    return out;
}
typedef struct { float lo[3], hi[3]; } Boxed;
static Boxed room_of(const Mesh *of) {
    Boxed r = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
    for (size_t i = 0; i < of->at.n; i++) for (int k = 0; k < 3; k++) { r.lo[k] = leastf(r.lo[k], AT(of->at, i).c[k]); r.hi[k] = mostf(r.hi[k], AT(of->at, i).c[k]); }
    return r;
}
static void walls(void) {
    static const char *const KINDS[] = {"brick", "rubble", "ashlar"};
    for (size_t i = 0; i < COUNT(KINDS) * 2; i++) {
        Mem mem, *m = &mem; mem_open(m);
        RReal4 open[] = {{{1.6, 1., 2.1, 0.}}, {{3.3, 0.9, 1.1, 1.}}};
        RGrown g = {.what = {.is = GROWN_KIND_KIT, .kit = {.what = recipe_words("wall"), .kind = recipe_words(KINDS[i / 2]), .size = d3(4.4, 0.4, 2.9), .seed = 3, .age = 0.2, .open = {open, 2, 0}, .round = i % 2, .end = true}}};
        Mesh stones = made(m, &g); g.part = 1; Mesh core = made(m, &g); Boxed a = room_of(&stones), b = room_of(&core); const char *wrong = NULL; const Layer *held = mesh_layer(&core, "mark:held");
        // Its points lie in the dark behind them, and are marked so that the joints one sees are not painted as dark.
        if (!held || held->data.f32.n != core.at.n || AT(held->data.f32, 0) != 1.f || mesh_layer(&stones, "mark:held")) wrong = "dark: it is not marked as what lies behind";
        if (b.lo[0] < 0.003f || b.hi[0] > 4.397f || b.hi[2] > 2.897f) wrong = "at its ends or its top";
        if (a.lo[0] > 0.012f || a.hi[0] < 4.388f) wrong = "since no stone reaches its ends";
        for (size_t p = 0; p < core.at.n; p++) {
            V3 at = AT(core.at, p);
            for (int o = 0; o < 2; o++) if (fabs((double)at.c[0] - open[o].c[0]) < open[o].c[1] / 2. + 0.003 && at.c[2] > (float)open[o].c[3] + 0.02f && at.c[2] < (float)(open[o].c[3] + open[o].c[2] - (i % 2 ? open[o].c[1] / 2. : 0.)) - 0.02f) wrong = o ? "in its window" : "in its door";
        }
        if (wrong) { fprintf(stderr, "%s%s: its mortar shows %s\n", KINDS[i / 2], i % 2 ? ", round" : "", wrong); give_up("a wall's mortar is before its stones"); }
        mem_close(m);
    }
}
/// Stones laid behind each other are paid for where they are seen, at ends and in doors: a town's gate must stay within what one may cost.
static void thick_walls(void) {
    Mem mem, *m = &mem; mem_open(m);
    size_t many[2];
    for (int i = 0; i < 2; i++) {
        RReal4 open = {{4., 3., 3.6, 0.}};
        RGrown g = {.what = {.is = GROWN_KIND_KIT, .kit = {.what = recipe_words("wall"), .kind = recipe_words("ashlar"), .size = d3(8., i ? 1.4 : 0.4, 6.), .seed = 3, .age = 0.2, .open = {&open, 1, 0}, .round = true, .end = true}}};
        many[i] = made(m, &g).from.n - 1;
    }
    if (many[1] <= many[0]) give_up("a thick wall is of single stones where one sees its end");
    if (many[1] * 100 > many[0] * 115) { fprintf(stderr, "%zu faces, a thin one %zu\n", many[1], many[0]); give_up("a thick wall costs far more than a thin one"); }
    mem_close(m);
}
static void houses(void) {
    static const char *const KINDS[] = {"brick", "stone", "timber"};
    for (size_t i = 0; i < 6; i++) {
        Mem mem, *m = &mem; mem_open(m);
        const RHouse h = {.kind = recipe_words(KINDS[i / 2]), .roof = recipe_words("slate"), .front = recipe_words(i % 2 ? "gable" : "eaves"), .size = d3(6.5, 8., 2.9), .storeys = 2, .ridge = 3.2, .lit = 0.5, .age = 0.3, .seed = 7 + i};
        CallPieces of = call_house(m, &h); const CallPiece *stack = NULL; size_t sides = 0;
        for (size_t k = 0; k < of.n; k++) {
            const CallPiece *p = &of.p[k];
            if (!recipe_is(p->kit.what, "wall")) continue;
            if (recipe_is(p->kit.kind, "brick") && p->kit.size.c[0] < 1. && p->kit.size.c[2] > 2.) { stack = p; continue; }
            if (i >= 2 || p->kit.size.c[0] < 4. || p->kit.kind.n == 6) continue;     // a brick house's walls, not its doors
            if (!recipe_is(p->kit.kind, "brick")) give_up("a brick house has a wall that is not of bricks");
            RGrown g = {.what = {.is = GROWN_KIND_KIT, .kit = p->kit}}; Mesh wall = made(m, &g); double bricks = p->kit.size.c[0] * p->kit.size.c[2] / (0.23 * 0.075);
            if ((double)(wall.from.n - 1) < bricks * 2.) give_up("a wall of a brick house has no bricks laid in it");
            sides++;
        }
        if (i < 2 && sides < 6) give_up("a brick house has too few walls");
        if (!stack) give_up("a house has no chimney");
        // What lies highest of the house's own parts is the cap and its pots.
        double mid[2] = {0., 0.}, top = 0.; const double (*t)[4] = stack->xf.m; D3 s = stack->kit.size;
        for (int k = 0; k < 2; k++) mid[k] = t[k][0] * s.c[0] / 2. + t[k][3];
        top = t[2][3] + s.c[2];
        Boxed cap = {{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (uint8_t part = 0; part < 8; part++) {
            RGrown g = {.what = {.is = GROWN_KIND_HOUSE, .house = h}, .part = part}; const WorldNeeds needs = {NULL, 2, NULL, thinned}; Mesh one = {0};
            if (wild_grow(m, &g, &needs, &one)) break;
            for (size_t p = 0; p < one.at.n; p++) if ((double)AT(one.at, p).c[2] > top) for (int k = 0; k < 3; k++) { cap.lo[k] = leastf(cap.lo[k], AT(one.at, p).c[k]); cap.hi[k] = mostf(cap.hi[k], AT(one.at, p).c[k]); }
        }
        for (int k = 0; k < 2; k++) if (!(fabs((double)(cap.lo[k] + cap.hi[k]) / 2. - mid[k]) < 0.03)) { fprintf(stderr, "%s: the cap is %.3f off along %c\n", KINDS[i / 2], (double)(cap.lo[k] + cap.hi[k]) / 2. - mid[k], "xy"[k]); give_up("a chimney's cap does not lie on its stack"); }
        mem_close(m);
    }
}
/// Whether a way along +y, there, meets any of it between two places.
static bool barred(const Mesh *of, double x, double z, double y0, double y1) {
    for (size_t f = 0; f + 1 < of->from.n; f++) for (uint32_t c = of->from.p[f] + 1; c + 1 < of->from.p[f + 1]; c++) {
        const V3 v[3] = {AT(of->at, of->corners.p[of->from.p[f]]), AT(of->at, of->corners.p[c]), AT(of->at, of->corners.p[c + 1])}; double w[3], sum = 0., y = 0.;
        for (int k = 0; k < 3; k++) { const float *a = v[(k + 1) % 3].c, *b = v[(k + 2) % 3].c; w[k] = ((double)a[0] - x) * ((double)b[2] - z) - ((double)b[0] - x) * ((double)a[2] - z); sum += w[k]; }
        if (!((w[0] >= 0. && w[1] >= 0. && w[2] >= 0.) || (w[0] <= 0. && w[1] <= 0. && w[2] <= 0.)) || fabs(sum) < 1e-12) continue;
        for (int k = 0; k < 3; k++) y += w[k] / sum * (double)v[k].c[1];
        if (y > y0 && y < y1) return true;
    }
    return false;
}
static void gates(void) {
    for (uint64_t seed = 1; seed < 7; seed++) {
        Mem mem, *m = &mem; mem_open(m);
        RCastle c = {.what = recipe_words("castle"), .size = d3(60., 50., 45.), .seed = seed, .n = 9, .roof = recipe_words("spire"), .root = 1., .point = 0.8, .lit = 0.3};
        RGrown g = {.what = {.is = GROWN_KIND_CASTLE, .castle = &c}};
        Mesh all[5]; size_t parts = 0; const WorldNeeds needs = {NULL, 2, NULL, thinned};
        for (; parts < COUNT(all); parts++) { g.part = (uint8_t)parts; if (wild_grow(m, &g, &needs, &all[parts])) break; }
        // Somewhere along its front one gets in: past the outer wall, as high as a head and as wide as shoulders.
        Boxed r = room_of(&all[0]); bool in = false;
        for (double x = -20.; x < 20. && !in; x += 0.25) {
            // Through the wall, not past its corner: there is wall over it.
            bool free_ = false;
            for (size_t p = 0; p < parts && !free_; p++) free_ = barred(&all[p], x, 4.6, (double)r.lo[1] - 1., (double)r.lo[1] + 6.);
            for (int k = 0; k < 6 && free_; k++) for (size_t p = 0; p < parts && free_; p++) free_ = !barred(&all[p], x + 0.4 * (k % 3 - 1), k / 3 ? 1.8 : 0.5, (double)r.lo[1] - 1., (double)r.lo[1] + 6.);
            in = free_;
        }
        if (!in) { fprintf(stderr, "seed %llu\n", (unsigned long long)seed); give_up("nobody can get into a castle"); }
        mem_close(m);
    }
}
static void winds(void) {
    Mem mem, *m = &mem; mem_open(m);
    RGrown g = {.what = {.is = GROWN_KIND_KIT, .kit = {.what = recipe_words("column"), .kind = recipe_words("twisted"), .size = d3(0.6, 0.6, 3.2), .seed = 3, .age = 0.1}}};
    Mesh all = made(m, &g); double far = 0.; int ways = 0;
    // Its middle goes round, a slice at a time; and nowhere is it wider than the foot it stands on.
    for (int i = 0; i < 40; i++) {
        double z = 0.8 + 1.6 * i / 40., mid[2] = {0., 0.}; int n = 0;
        for (size_t p = 0; p < all.at.n; p++) if (fabs((double)AT(all.at, p).c[2] - z) < 0.022) { n++; for (int k = 0; k < 2; k++) mid[k] += (double)AT(all.at, p).c[k]; }
        if (n < 12) continue;
        double x = mid[0] / n, y = mid[1] / n;
        far = most(far, hypot(x, y)); ways |= 1 << ((x > 0.) + 2 * (y > 0.));
    }
    Boxed r = room_of(&all);
    if (far < 0.02 || ways != 15) { fprintf(stderr, "its middle goes %.4f out, ways %d\n", far, ways); give_up("a twisted column does not wind"); }
    if (r.hi[0] - r.lo[0] > 0.62f) give_up("a twisted column stands out over its foot");
    mem_close(m);
}
static void masons(void) { walls(); thick_walls(); houses(); gates(); winds(); printf("walls, houses, castles and columns as masons make them\n"); }
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "kinds"; int n = argc > 2 ? atoi(argv[2]) : 100;
    if (!strcmp(what, "kinds")) { rooted(); bare(); laid(); kinds(); } else if (!strcmp(what, "looks")) looks(); else if (!strcmp(what, "masons")) masons(); else if (!strcmp(what, "spoilt")) spoilt(n); else race(n);
    return 0;
}
