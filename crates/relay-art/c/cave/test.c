// Caves, mines and dungeons by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test cave          a cave with a room, a pool, a hole to the sky and a blind way: every piece and part, near and far, on one thread and on three;
//                      pieces side by side share the very points of their rims
//                      (with `rims` that alone, and without it the rest)
//   test mine          the same of a mine, with its lamps
//   test crypt         every piece of a dungeon there is, near and far
//   test walk          one gets through a cave from its mouth to its end on what it collides with; not through a wall that is put across; a missing
//                      floor is said, and what is too low or narrow
//   test told          how high, wide and steep a cave is, of ways that are known; what the ends are
//   test spoilt <n>    n of them with their numbers changed: refused with a reason, or made
//   test race <n>      n threads at once
// run: cave
// run: cave rims
// run: mine
// run: mine rims
// run: crypt
// run: walk
// run: told
// run: spoilt 60
// threads: race 3
#include <float.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "cave/cave.h"
#include "cave/tread.h"
#include "solid/hull.h"

LIST(uint64_t, U64s);
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { const float x = AT(m->at, i).c[k]; if (!isfinite(x)) give_up("a point nowhere"); h = more(h, &x, 4); }
    return more(more(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
}
static Why none(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) { (void)of; (void)m; (void)s; (void)most_; (void)out; return "a cave asks for no other shape"; }
static RCaveSpot spot(double x, double y, double z, double wide, double high) { return (RCaveSpot){.at = d3(x, y, z), .wide = wide, .high = high}; }
static RCave cave(Mem *m, bool mine) {
    RCave c = {.what = recipe_words(mine ? "mine" : "cave"), .long_ = 9., .cell = 0.16, .rough = 0.5, .drip = mine ? 0. : 0.8, .pools = 1., .props = mine ? 1.8 : 0., .rails = mine, .lamps = mine ? 4. : 0., .seed = 7}; RCaveWay a = {.from = true}, b = {0};
    PUSH(m, a.spots, spot(0., 0., 0., 2.6, 2.6)); PUSH(m, a.spots, spot(0.5, 7., -0.3, 2.4, 2.5));
    RCaveSpot hall = spot(0., 14., -0.8, 2.6, 2.6);
    hall.room = 7.; hall.tall = 4.2; hall.sky = mine ? 0. : 1.6;
    PUSH(m, a.spots, hall); PUSH(m, a.spots, spot(-5., 21., -2.4, 2.2, 2.4));
    PUSH(m, b.spots, spot(0.5, 7., -0.3, 2.4, 2.4)); PUSH(m, b.spots, spot(8., 7.5, -0.3, 2.2, 2.4));
    PUSH(m, c.ways, a); PUSH(m, c.ways, b);
    return c;
}
static Mesh made(Mem *m, const RCave *c, uint32_t piece, uint8_t part, uint8_t level, unsigned threads) {
    RCave one = *c; Mesh o = {0}; const WorldNeeds needs = {NULL, threads, NULL, none};
    one.piece = piece;
    Why why = cavern_mesh(m, &one, part, level, &needs, &o);
    if (why) give_up(why);
    return o;
}
typedef struct { V3 at; uint32_t v; } Placed_;
static int by_key(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
static int by_place(const void *a, const void *b) { return memcmp(a, b, sizeof(V3)); }
/// The points at a side of a mesh that only one triangle has, in order.
static V3s rim(Mem *m, const Mesh *o) {
    // Points that lie on each other are one: a triangle between them is as thin as nothing, and may be left out.
    LIST(Placed_, Places); Places at = {0}; U64s sides = {0}; V3s out = {0}; Ids first = {0};
    for (size_t v = 0; v < o->at.n; v++) { V3 p = o->at.p[v]; for (int k = 0; k < 3; k++) p.c[k] += 0.f; PUSH(m, at, ((Placed_){p, (uint32_t)v})); PUSH(m, first, 0); }       // + 0: no -0
    qsort(at.p, at.n, sizeof *at.p, by_place);
    for (size_t i = 0; i < at.n; i++) first.p[at.p[i].v] = i && !by_place(&at.p[i], &at.p[i - 1]) ? first.p[at.p[i - 1].v] : at.p[i].v;
    for (size_t c = 0; c < o->corners.n; c++) {
        const uint32_t a = first.p[o->corners.p[c]], b = first.p[o->corners.p[c - c % 3 + (c + 1) % 3]];
        if (a != b) PUSH(m, sides, (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a));
    }
    qsort(sides.p, sides.n, sizeof *sides.p, by_key);
    for (size_t i = 0; i < sides.n;) {
        size_t k = i;
        while (k < sides.n && sides.p[k] == sides.p[i]) k++;
        if (k == i + 1) { PUSH(m, out, o->at.p[sides.p[i] >> 32]); PUSH(m, out, o->at.p[(uint32_t)sides.p[i]]); }
        i = k;
    }
    for (size_t i = 0; i < out.n; i++) for (int k = 0; k < 3; k++) out.p[i].c[k] += 0.f;
    qsort(out.p, out.n, sizeof *out.p, by_place);
    return out;
}
static uint64_t all_of(bool mine, unsigned threads, size_t *tris) {
    Mem m; mem_open(&m);
    const RCave c = cave(&m, mine); const CavernPlan p = cavern_plan(&m, &c); uint64_t h = 1;
    for (uint32_t i = 0; i < p.seats.n; i++) for (uint8_t part = 0; part < CAVERN_PARTS; part++) {
        const uint8_t level = (uint8_t)((i + part) % 4); const Mesh o = made(&m, &c, i, part, level, threads);
        h = sum_mesh(h, &o);
        *tris += o.corners.n / 3;
        if (part == CAVERN_ROCK && !o.corners.n) give_up("a piece without rock");
        // Whoever asks before is told what comes.
        V3s lamps = {0}, ways = {0}; const bool drips = cavern_dripping(&m, &p, &c, i); const uint32_t timber = cavern_timbered(&m, &p, &c, i, &lamps, &ways);
        if (part == CAVERN_DRIP && level < 2 && drips != (o.corners.n > 0)) give_up("dripstone where none was told, or none where it was");
        if (part >= CAVERN_WOOD && part <= CAVERN_LAMP && level < 3 && (timber >> part & 1) != (o.corners.n > 0)) give_up("timber where none was told, or none where it was");
        if (lamps.n != ways.n) give_up("a lamp without its way");
    }
    if (mine) for (uint8_t level = 0; level < 4; level++) for (uint8_t part = CAVERN_IRON; part <= CAVERN_LAMP; part++) { RCave one = c; one.what = recipe_words("lantern"); const Mesh o = made(&m, &one, 0, part, level, 1); if (!o.corners.n) give_up("a lantern without a part"); h = sum_mesh(h, &o); }
    mem_close(&m);
    return h;
}
static void all_whole(bool mine) {
    size_t tris = 0, again = 0; const uint64_t a = all_of(mine, 1, &tris), b = all_of(mine, 3, &again);
    if (a != b) give_up("not the same on three threads");
    printf("%zu triangles, %016llx\n", tris, (unsigned long long)a);
}
static void rims_meet(bool mine) {
    // What one piece ends with the next begins with, near by and far off.
    size_t shared = 0, alone = 0;
    for (int level = 1; level < 4; level += 2) {
        Mem m; mem_open(&m);
        const RCave c = cave(&m, mine); const CavernPlan p = cavern_plan(&m, &c); LIST(V3s, Rims); Rims rims = {0};
        for (uint32_t i = 0; i < p.seats.n; i++) { const Mesh o = made(&m, &c, i, CAVERN_ROCK, (uint8_t)level, 2); PUSH(&m, rims, rim(&m, &o)); }
        for (size_t i = 0; i < rims.n; i++) for (size_t k = 0; k < rims.p[i].n; k++) {
            bool there = false;
            for (size_t j = 0; j < rims.n && !there; j++) there = j != i && rims.p[j].n && bsearch(&rims.p[i].p[k], rims.p[j].p, rims.p[j].n, sizeof(V3), by_place);
            // Where a rounding fell the other way, half a millimetre.
            for (size_t j = 0; j < rims.n && !there; j++) for (size_t q = 0; j != i && q < rims.p[j].n && !there; q++) there = len(sub(rims.p[j].p[q], rims.p[i].p[k])) < 1e-3f;
            shared += there; alone += !there;
            if (!there) printf("level %d piece %zu alone %.3f %.3f %.3f\n", level, i, (double)rims.p[i].p[k].c[0], (double)rims.p[i].p[k].c[1], (double)rims.p[i].p[k].c[2]);
        }
        mem_close(&m);
    }
    if (!shared || alone) { printf("%zu points of rims are another's too, %zu are not\n", shared, alone); exit(1); }
    printf("%zu points of rims shared, %zu not\n", shared, alone);
}

static const char *const PIECES[] = {"floor", "vault", "wall", "pier", "doorway", "door", "gate", "bars", "wicket", "stairs", "channel", "water"};
static uint64_t crypts(size_t *tris) {
    uint64_t h = 1;
    for (size_t i = 0; i < COUNT(PIECES); i++) for (uint8_t level = 0; level < 4; level++) {
        Mem m; mem_open(&m); size_t before = 0;
        const RCrypt c = {.what = recipe_words(PIECES[i]), .size = d3(3., 3., 3.2), .drop = 1.65, .age = 0.4, .seed = 5 + i}; const uint32_t has_ = crypt_parts(c.what);
        if (!has_) give_up("a piece that is of nothing");
        for (uint8_t part = 0; part < CRYPT_PARTS; part++) {
            const Mesh o = crypt_mesh(&m, &c, part, level);
            h = sum_mesh(h, &o);
            if ((has_ >> part & 1) != (o.corners.n > 0)) { printf("%s, %s: %zu triangles\n", PIECES[i], crypt_mats[part], o.corners.n / 3); exit(1); }
            before += o.corners.n / 3;
            // None is far larger than its bay.
            for (size_t k = 0; k < o.at.n; k++) if (fabsf(o.at.p[k].c[0]) > 2.2f || fabsf(o.at.p[k].c[1]) > 2.2f || fabsf(o.at.p[k].c[2]) > 4.f) give_up("a stone out of its bay");
        }
        *tris += before;
        mem_close(&m);
    }
    return h;
}

// ---- walking
static void block(Mem *m, TreadBlocks *to, V3 lo, V3 hi) {
    static const uint32_t SIDES[36] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5}; V3s at = {0}; Tris tris = {0}; size_t cap = 0;
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]));
    for (int i = 0; i < 36; i += 3) PUSH(m, tris, (Tri){{SIDES[i], SIDES[i + 1], SIDES[i + 2]}});
    Mesh *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = mesh_of_tris(m, at, tris);
    PUSH(m, *to, (TreadBlock){o, xf_none()});
}
static const TreadBody BODY = {.wide = 0.6f, .high = 1.8f, .step = 0.45f, .slope = 45.f};
static void walk(void) {
    Mem m; mem_open(&m);
    // Of boxes, where all is known: a floor of 10 by 4, a step up of 0.3, a gate 0.9 wide and 1.9 high, a hole.
    TreadBlocks b = {0};
    block(&m, &b, v3(0.f, 0.f, -0.5f), v3(6.f, 4.f, 0.f)); block(&m, &b, v3(6.f, 0.f, -0.5f), v3(12.f, 4.f, 0.3f)); block(&m, &b, v3(13.f, 0.f, -0.5f), v3(16.f, 4.f, 0.3f));
    block(&m, &b, v3(3.f, 0.f, 0.f), v3(3.3f, 1.5f, 3.f)); block(&m, &b, v3(3.f, 2.4f, 0.f), v3(3.3f, 4.f, 3.f)); block(&m, &b, v3(3.f, 1.5f, 1.9f), v3(3.3f, 2.4f, 3.f));
    block(&m, &b, v3(9.f, 0.f, 0.3f), v3(9.3f, 4.f, 1.2f));
    const V3 to[] = {v3(5.f, 2.f, 0.f), v3(8.f, 2.f, 0.3f), v3(11.f, 2.f, 0.3f)}; TreadTold t = cavern_tread(&m, b.p, b.n, &BODY, v3(1.f, 2.f, 1.f), to, 3);
    if (t.why) give_up(t.why);
    if (!t.ways.p[0].there || !t.ways.p[1].there || t.ways.p[2].there) give_up("a gate that is a wall, or a wall that is none");
    if (fabsf(t.ways.p[0].high - 1.9f) > 0.02f || fabsf(t.ways.p[0].wide - 0.9f) > 0.2f || fabsf(t.step - 0.3f) > 0.01f || !t.falls.n) { printf("high %f wide %f step %f falls %zu\n", (double)t.ways.p[0].high, (double)t.ways.p[0].wide, (double)t.step, t.falls.n); exit(1); }
    const TreadBody wide_ = {.wide = 1.3f, .high = 1.8f, .step = 0.45f, .slope = 45.f}, tall = {.wide = 0.6f, .high = 2.1f, .step = 0.45f, .slope = 45.f}, stiff = {.wide = 0.6f, .high = 1.8f, .step = 0.2f, .slope = 45.f};
    if (cavern_tread(&m, b.p, b.n, &wide_, v3(1.f, 2.f, 1.f), to, 1).ways.p[0].there || cavern_tread(&m, b.p, b.n, &tall, v3(1.f, 2.f, 1.f), to, 1).ways.p[0].there) give_up("too wide or too tall, and through all the same");
    if (cavern_tread(&m, b.p, b.n, &stiff, v3(1.f, 2.f, 1.f), to, 2).ways.p[1].there) give_up("up a step that is too high");
    if (!cavern_tread(&m, b.p, b.n, &BODY, v3(50.f, 2.f, 1.f), to, 1).why || !cavern_tread(&m, b.p, b.n, &BODY, v3(3.15f, 0.5f, 1.f), to, 1).why || !cavern_tread(&m, NULL, 0, &BODY, to[0], to, 1).why) give_up("one begins where nobody stands");
    // And a cave, on what an engine is given of it.
    const RCave c = cave(&m, false); const CavernPlan p = cavern_plan(&m, &c); TreadBlocks l = {0};
    for (uint32_t i = 0; i < p.seats.n; i++) {
        const Mesh o = made(&m, &c, i, CAVERN_ROCK, 0, 2); size_t k; const Mesh *all = slab_pieces(&m, &o, &k);
        if (k < 8 || k > 1500) { printf("%zu hulls\n", k); exit(1); }
        for (size_t j = 0; j < k; j++) PUSH(&m, l, (TreadBlock){&all[j], xf_none()});
    }
    const V3 ends[] = {v3(0.f, 14.f, -0.8f), v3(-5.f, 21.f, -2.4f), v3(8.f, 7.5f, -0.3f)}; const size_t hulls = l.n;
    t = cavern_tread(&m, l.p, l.n, &BODY, v3(0.f, 0.f, 0.8f), ends, 3);
    if (t.why) give_up(t.why);
    for (int i = 0; i < 3; i++) if (!t.ways.p[i].there) { printf("one does not get to end %d; %.1f m2, farthest %.2f %.2f %.2f, high %f\n", i, (double)t.area, (double)t.far.c[0], (double)t.far.c[1], (double)t.far.c[2], (double)t.high); exit(1); }
    for (size_t i = 0; i < t.falls.n; i++) if (!(t.deep.p[i] > 0.f)) { printf("no floor at %.2f %.2f %.2f\n", (double)t.falls.p[i].c[0], (double)t.falls.p[i].c[1], (double)t.falls.p[i].c[2]); exit(1); }
    const float far = t.ways.p[1].long_, area = t.area;
    block(&m, &l, v3(-6.f, 3.f, -4.f), v3(6.f, 3.4f, 6.f));
    if (cavern_tread(&m, l.p, l.n, &BODY, v3(0.f, 0.f, 0.8f), ends, 1).ways.p[0].there) give_up("through a wall");
    mem_close(&m);
    printf("through %zu hulls, %.1f m to its end, %.0f m2 of floor\n", hulls, (double)far, (double)area);
}
static void told(void) {
    Mem m; mem_open(&m);
    RCave c = cave(&m, true);
    c.ways.p[0].spots.n = 2; c.ways.p[0].spots.p[1] = spot(0., 12., -1.2, 2.6, 2.6); c.ways.n = 1; c.rough = 0.;
    const CavernPlan p = cavern_plan(&m, &c); const CavernTold t = cavern_told(&m, &p);
    if (fabsf(t.high - 2.55f) > 0.2f || fabsf(t.wide - 2.6f) > 0.3f || fabsf(t.steep - 5.7f) > 2.5f || fabsf(t.length - 12.f) > 0.6f || fabsf(t.drop - 1.2f) > 0.2f || t.ends.n != 1) { printf("high %f wide %f steep %f long %f drop %f, %zu ends\n", (double)t.high, (double)t.wide, (double)t.steep, (double)t.length, (double)t.drop, t.ends.n); exit(1); }
    printf("high %.2f, wide %.2f, steep %.1f\n", (double)t.high, (double)t.wide, (double)t.steep);
    mem_close(&m);
}
static void spoilt(uint32_t n) {
    static const double ODD[] = {0., -1., 0.001, 1e6, 0.7, 20., -2000., 2000.}; uint32_t s = 3; size_t made_ = 0, refused = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem m; mem_open(&m);
        if (i % 3) {
            RCave c = cave(&m, i % 2); const uint32_t what = next(&s) % 9; const double x = ODD[next(&s) % COUNT(ODD)]; RCaveWay *w = &c.ways.p[next(&s) % c.ways.n]; RCaveSpot *q = &w->spots.p[next(&s) % w->spots.n];
            c.cell = 0.35;
            if (what < 3) q->at.c[what] = within(x, -60., 60.); else if (what == 3) q->wide = within(x, 0.7, 20.); else if (what == 4) q->high = within(x, 0.9, 20.); else if (what == 5) q->room = within(x, 0., 40.), q->tall = within(x, 2., 25.); else if (what == 6) w->spots.n = next(&s) % 3; else if (what == 7) c.water = (RRealOpt){true, x}; else c.long_ = within(x, 5., 60.);
            const CavernPlan p = cavern_plan(&m, &c); const CavernTold t = cavern_told(&m, &p); (void)t;
            for (uint32_t k = 0; k < p.seats.n && k < 2; k++) for (uint8_t part = 0; part < CAVERN_PARTS; part++) { RCave one = c; Mesh o = {0}; const WorldNeeds needs = {NULL, 2, NULL, none}; one.piece = k * 7; if (cavern_mesh(&m, &one, part, 3, &needs, &o)) refused++; else { sum_mesh(1, &o); made_++; } }
        } else {
            RCrypt c = {.what = recipe_words(PIECES[next(&s) % COUNT(PIECES)]), .size = d3(within(ODD[next(&s) % COUNT(ODD)], 2.4, 6.), 3., 0.), .age = (double)(next(&s) % 5) / 4., .seed = next(&s)};
            c.size.c[2] = c.size.c[0] / 2. + 1.3 + (double)(next(&s) % 4); c.drop = 0.3 + c.size.c[0] * 0.5 * (double)(next(&s) % 100) / 100.;
            for (uint8_t part = 0; part < CRYPT_PARTS; part++) { const Mesh o = crypt_mesh(&m, &c, part, (uint8_t)(i % 4)); sum_mesh(1, &o); made_++; }
        }
        mem_close(&m);
    }
    printf("%zu made, %zu refused\n", made_, refused);
}
static void *racer(void *of) { size_t n = 0; *(uint64_t *)of = all_of(*(uint64_t *)of & 1, 2, &n) ^ crypts(&n); return NULL; }
int main(int n, char **a) {
    if (n < 2) return 2;
    if (!strcmp(a[1], "cave") || !strcmp(a[1], "mine")) (n > 2 ? rims_meet : all_whole)(!strcmp(a[1], "mine"));
    else if (!strcmp(a[1], "crypt")) { size_t tris = 0, again = 0; const uint64_t x = crypts(&tris); if (x != crypts(&again)) give_up("not the same twice"); printf("%zu pieces near and far, %zu triangles, %016llx\n", COUNT(PIECES), tris, (unsigned long long)x); }
    else if (!strcmp(a[1], "walk")) walk();
    else if (!strcmp(a[1], "told")) told();
    else if (!strcmp(a[1], "spoilt") && n > 2) spoilt((uint32_t)strtoul(a[2], NULL, 10));
    else if (!strcmp(a[1], "race") && n > 2) {
        enum { MOST = 16 }; pthread_t t[MOST]; uint64_t of[MOST]; const size_t many = lower_n(strtoul(a[2], NULL, 10), MOST);
        for (size_t i = 0; i < many; i++) { of[i] = i & 1; if (pthread_create(&t[i], NULL, racer, &of[i])) return 1; }
        for (size_t i = 0; i < many; i++) pthread_join(t[i], NULL);
        for (size_t i = 2; i < many; i++) if (of[i] != of[i - 2]) give_up("threads that do not say the same");
        printf("%zu at once\n", many);
    } else return 2;
    return 0;
}
