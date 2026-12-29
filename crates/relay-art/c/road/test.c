// Lines on a land by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test lays          each land of said.h: raised on one thread and on four and as its bytes give it back, it is the same; its ground lies under what
//                      is laid on it and close to it; nothing climbs steeper than its kind may; bridges go clear over their water; no edge of a model
//                      is gone along twice the same way, near or far; no house stands on another, on a street or in water
//   test refused       what cannot be laid is said, with what would help
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or made
//   test race <n>      n threads at once, with one memory of what was raised
// run: lays
// run: refused
// run: spoilt 250
// threads: race 3
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "base/sort.h"
#include "road/road.h"
#include "world/world.h"

static const char *const SAID[] = {
#include "road/said.h"
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static bool land_of(Mem *m, const char *said, RLand *out) { return recipe_read(m, recipe_way_RLand(), (Text){said, strlen(said)}, out); }

/// One edge as it is gone along, by where its two places are to a tenth of a millimetre.
typedef struct { int32_t v[6]; } Side;
LIST(Side, Sides);
static int by_side(const void *a, const void *b) { return memcmp(a, b, sizeof(Side)); }
static size_t twice(Mem *m, const Mesh *x) {
    Sides all = {0}; size_t n = 0;
    for (size_t f = 0; f + 1 < x->from.n; f++) for (uint32_t a = x->from.p[f], c = a; c < x->from.p[f + 1]; c++) {
        const V3 p = AT(x->at, x->corners.p[c]), q = AT(x->at, x->corners.p[c + 1 < x->from.p[f + 1] ? c + 1 : a]); Side s;
        for (int k = 0; k < 3; k++) { s.v[k] = (int32_t)lrintf(p.c[k] * 1e4f); s.v[k + 3] = (int32_t)lrintf(q.c[k] * 1e4f); }
        if (memcmp(s.v, s.v + 3, 12)) PUSH(m, all, s);
    }
    if (all.n) qsort(all.p, all.n, sizeof(Side), by_side);
    for (size_t i = 1; i < all.n; i++) if (!by_side(&all.p[i - 1], &all.p[i]) && n++ < 3) printf("(%.4f, %.4f, %.4f) to (%.4f, %.4f, %.4f)\n", all.p[i].v[0] * 1e-4, all.p[i].v[1] * 1e-4, all.p[i].v[2] * 1e-4, all.p[i].v[3] * 1e-4, all.p[i].v[4] * 1e-4, all.p[i].v[5] * 1e-4);
    return n;
}
/// All its parts, from the `from`th distance on; `looks`: at their edges too.
static uint64_t meshes(const RLand *l, const WorldNeeds *needs, uint8_t from, bool looks, size_t *tris) {
    uint64_t h = 3;
    for (uint8_t level = from; level < 4; level++) for (uint8_t part = 0; part < ROAD_PARTS; part++) {
        Mem own; mem_open(&own);
        const RRoadwork of = {.of = *l, .seed = 1}; Mesh x = {0}; Why why = road_mesh(&own, &of, part, level, needs, &x);
        if (why) h = more(h, why, strlen(why));
        else {
            const char *wrong = mesh_wrong(&x);
            if (wrong) give_up(wrong);
            for (size_t i = 0; i < x.at.n; i++) for (int k = 0; k < 3; k++) { const float v = x.at.p[i].c[k]; if (!(fabsf(v) < 1e5f)) give_up("a road has places that are none"); h = more(h, &v, 4); }
            h = more(h, x.corners.p, x.corners.n * 4);
            if (tris && x.from.n) tris[level] += x.corners.n - 2 * (x.from.n - 1);
            if (looks) { const size_t n = twice(&own, &x); if (n) { printf("%zu edges of %s, from distance %d\n", n, recipe_road_parts[part], level); give_up("an edge is gone along twice the same way"); } }
        }
        mem_close(&own);
    }
    return h;
}
static uint64_t net_sum(const Ground *g) { Mem m; Bytes b = {0}; mem_open(&m); terra_pack(&m, &b, g); const uint64_t h = more(1, b.p, b.n); mem_close(&m); return h; }
static void lies(const Ground *g) {
    const RoadNet *net = &g->roads; const double edge = (double)g->step * (double)(g->n - 1) / 2. - 3.;
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i]; const float all = lane_long(w); const RoadKind *k = &road_kinds[w->is];
        if (road_line(w->is)) continue;
        for (float s = 0.f; s < all; s += 0.7f) {
            if (s + 4.f < all) { const double up = fabs((double)(lane_high(w, s + 4.f) - lane_high(w, s))) / 4.; if (up > k->grade * 2. + 0.05) { printf("%s %zu at %.1f of %.1f: %.3f\n", k->name, i, (double)s, (double)all, up); give_up("a way is steeper than its kind may be"); } }
            for (int e = -1; e < 2; e++) {
                const D3 p = lane_at(w, (double)s, (double)(w->half * 0.8f * (float)e), 0.); const double z = p.c[2] - (double)terra_at(g, p.c[0], p.c[1]);
                // Where one only ends it runs out into the ground.
                if ((w->knot[0] < 0 && s < 1.5f) || (w->knot[1] < 0 && s > all - 1.5f)) continue;
                if (fabs(p.c[0]) > edge || fabs(p.c[1]) > edge) continue;
                if (z < -0.02 || (!lane_over(w, s) && z > (w->is == ROAD_RAIL ? 1.8 : 1.1))) { printf("%s %zu at %.1f of %.1f, (%.1f, %.1f): %.3f over the ground\n", k->name, i, (double)s, (double)all, p.c[0], p.c[1], z); give_up("a road does not lie on its ground"); }
            }
        }
        for (size_t j = 0; j < w->over.n; j++) {
            const V2 p = lane_place(w, (w->over.p[j].from + w->over.p[j].to) * 0.5f);
            if (lane_high(w, (w->over.p[j].from + w->over.p[j].to) * 0.5f) - terra_at(g, (double)p.c[0], (double)p.c[1]) < 0.8f) give_up("a bridge lies on what it goes over");
        }
    }
}
static void lives(Mem *m, const Ground *g, size_t n[ROAD_GOODS]) {
    RoadFeet of[ROAD_GOODS] = {0};
    PUSH(m, of[ROAD_HOUSES], (RoadFoot){-3., 3., 0.2, 8.}); PUSH(m, of[ROAD_HOUSES], (RoadFoot){-3.6, 3.4, 0.2, 9.});
    for (int k = 1; k < ROAD_GOODS; k++) PUSH(m, of[k], (RoadFoot){-0.2, 0.2, 0.2, 0.2});
    const RoadSpots all = road_plots(m, g, of, 0.15, 24., 7);
    for (size_t i = 0; i < all.n; i++) {
        const RoadSpot *a = &all.p[i]; const double t = a->yaw * PI64 / 180.;
        n[a->of]++;
        if (a->of != ROAD_HOUSES) continue;
        // The middle of a house is on no way, and none of another house is in it.
        const D2 in = d2(a->at.c[0] - sin(t) * 4., a->at.c[1] + cos(t) * 4.); float s, x;
        for (size_t k = 0; k < g->roads.ways.n; k++) { const RoadWay *w = &g->roads.ways.p[k]; lane_seen(w, uv2((float)in.c[0], (float)in.c[1]), &s, &x); if (!road_line(w->is) && s > 0.f && s < lane_long(w) && fabsf(x) < lane_edge(w)) give_up("a house stands on a street"); }
        for (size_t k = 0; k < i; k++) if (all.p[k].of == ROAD_HOUSES) { const double u = all.p[k].yaw * PI64 / 180.; if (hypot(all.p[k].at.c[0] - sin(u) * 4. - in.c[0], all.p[k].at.c[1] + cos(u) * 4. - in.c[1]) < 4.) give_up("a house stands in another"); }
    }
}
static void lays(void) {
    WorldKept kept; uint64_t h = 1; size_t tris[4] = {0}, goods[ROAD_GOODS] = {0};
    wild_keep(&kept);
    for (int i = 0; i < MANY; i++) {
        Mem mem, *m = &mem; RLand l; const Ground *one, *four; int a = 0, b = 0;
        mem_open(m);
        if (!land_of(m, SAID[i], &l)) { printf("%d\n", i); give_up("one of said.h cannot be read"); }
        const WorldNeeds alone = {NULL, 1, NULL, NULL}, all = {NULL, 4, &kept, NULL};
        Why why = terra_of(m, &l, &alone, &one, &a);
        if (!why) why = terra_of(m, &l, &all, &four, &b);
        if (why) { printf("%d: %s\n", i, why); give_up("a land with roads is not raised"); }
        if (!one->roads.ways.n || net_sum(one) != net_sum(four)) give_up("one thread and four do not lay the same");
        Bytes bytes = {0}; Ground back = {0};
        terra_pack(m, &bytes, one);
        if (!terra_unpack(m, &(ShelfRead){bytes.p, bytes.n}, &back) || net_sum(&back) != net_sum(one)) give_up("roads do not come back from their bytes");
        for (size_t cut = 1; cut < 60; cut++) if (terra_unpack(m, &(ShelfRead){bytes.p, bytes.n - cut * 7}, &back)) give_up("half a land is taken for one");
        lies(one);
        lives(m, one, goods);
        const uint64_t x = meshes(&l, &all, 0, true, tris);
        if (meshes(&l, &alone, 2, false, NULL) != meshes(&l, &all, 2, false, NULL)) give_up("one thread and four do not make the same roads");
        h = more(h, &x, 8);
        mem_close(m);
    }
    wild_forget(&kept);
    if (!(tris[0] > tris[1] && tris[1] > tris[2] && tris[2] > tris[3])) give_up("roads are no lighter from afar");
    if (goods[ROAD_HOUSES] < 100 || goods[ROAD_LAMPS] < 20 || goods[ROAD_TREES] < 4 || goods[ROAD_SIGNS] < 4) { printf("%zu %zu %zu %zu\n", goods[0], goods[1], goods[2], goods[3]); give_up("a town stands empty"); }
    printf("%d lands, %zu %zu %zu %zu triangles, %zu houses %zu lamps %zu trees %zu signs: %016llx\n", MANY, tris[0], tris[1], tris[2], tris[3], goods[0], goods[1], goods[2], goods[3], (unsigned long long)h);
}
static void refused(void) {
    static const struct { const char *at, *width, *has; } BAD[] = {
        {"[0.0, 0.0]", "4.0", "two places"}, {"[0.0, 0.0], [900.0, 0.0]", "4.0", "off the land"}, {"[-40.0, 0.0], [40.0, 0.0]", "0.4", "res="}, {"[0.0, 0.0], [0.3, 0.0]", "4.0", "long"},
    };
    for (size_t i = 0; i < COUNT(BAD); i++) {
        Mem mem, *m = &mem; RLand l; const Ground *g; int held = 0; char t[1024];
        mem_open(m);
        snprintf(t, sizeof t, "Land { size: 100.0, high: 5.0, kind: \"hills\", seed: 1, res: 65, erode: 0.0, plan: None, pads: [], marks: Marks { streams: [], pools: [], paths: [], lake: None, roads: [Road { kind: \"gravel\", at: [%s], width: %s, long: 0.0, walk: 0.0, plots: 0.0, high: 0.0, bridge: \"none\", find: false, turn: 0.0, style: \"\", seed: 1 }] }, tris: 2000 }", BAD[i].at, BAD[i].width);
        if (!land_of(m, t, &l)) give_up("a land of the test cannot be read");
        const Why why = terra_of(m, &l, &(WorldNeeds){NULL, 1, NULL, NULL}, &g, &held);
        if (!why || !strstr(why, BAD[i].has)) { printf("%zu: %s\n", i, why ? why : "made"); give_up("what cannot be laid is not said"); }
        mem_close(m);
    }
    // An older land, whose words know of no roads, is still read.
    Mem m; RLand l; mem_open(&m);
    if (!land_of(&m, "Land { size: 100.0, high: 5.0, kind: \"hills\", seed: 1, res: 65, erode: 0.0, plan: None, pads: [], marks: Marks { streams: [], pools: [], paths: [], lake: None }, tris: 2000 }", &l) || l.marks.roads.n) give_up("a land without roads is not read");
    mem_close(&m);
    printf("%zu refused\n", COUNT(BAD));
}
/// Digits changed for others, a sign put before a number, words cut.
static void spoil(char *t, uint32_t *s) {
    const size_t n = strlen(t), many = 1 + next(s) % 4; char *from = strstr(t, "roads: ");
    for (size_t k = 0; k < many; k++) for (int tries = 0; tries < 60; tries++) {
        const size_t lo = from && next(s) % 5 ? (size_t)(from - t) : 1, i = lo + next(s) % (n - lo);
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] != '.' && next(s) % 3) { t[i] = (char)('1' + next(s) % 9); break; }
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] == ' ') { t[i] = "-0"[next(s) % 2]; break; }
        if (t[i] >= 'a' && t[i] <= 'z' && next(s) % 40 == 0) { t[i] = 'q'; break; }
    }
}
static void spoilt(int n) {
    uint64_t h = 1; size_t made = 0; static char t[8192];
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5; Mem mem, *m = &mem; RLand l; const Ground *g; int held = 0; const char *of = SAID[next(&s) % MANY];
        if (strlen(of) >= sizeof t) give_up("a land of said.h is too long");
        memcpy(t, of, strlen(of) + 1);
        spoil(t, &s);
        if (getenv("TELL")) fprintf(stderr, "%d %s\n", i, t);
        mem_open(m);
        const WorldNeeds needs = {NULL, 1, NULL, NULL};
        if (land_of(m, t, &l) && l.res < 400) {
            const Why why = terra_of(m, &l, &needs, &g, &held);
            if (why) h = more(h, why, strlen(why));
            else {
                size_t goods[ROAD_GOODS] = {0};
                lives(m, g, goods); made++;
                for (uint8_t part = 0; part < ROAD_PARTS; part++) { const RRoadwork w = {.of = l, .seed = s}; Mesh x = {0}; if (!road_mesh(m, &w, part, (uint8_t)(i % 4), &(WorldNeeds){NULL, 1, NULL, NULL}, &x)) { if (mesh_wrong(&x)) give_up(mesh_wrong(&x)); h = more(h, x.corners.p, x.corners.n * 4); } }
            }
        }
        mem_close(m);
    }
    printf("%d spoilt, %zu made: %016llx\n", n, made, (unsigned long long)h);
}
typedef struct { WorldKept *kept; uint64_t h; } Racer;
static void *run(void *of) {
    Racer *r = of;
    for (int i = 0; i < 2; i++) { Mem m; RLand l; mem_open(&m); if (!land_of(&m, SAID[i], &l)) give_up("one of said.h cannot be read"); const uint64_t a = meshes(&l, &(WorldNeeds){NULL, 2, r->kept, NULL}, 1, false, NULL); r->h = more(r->h, &a, 8); mem_close(&m); }
    return NULL;
}
static void race(int n) {
    WorldKept kept; pthread_t t[8]; Racer r[8];
    if (n > 8) n = 8;
    wild_keep(&kept);
    for (int i = 0; i < n; i++) { r[i] = (Racer){&kept, 1}; if (pthread_create(&t[i], NULL, run, &r[i])) give_up("no thread"); }
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (r[i].h != r[0].h) give_up("two threads did not make the same");
    wild_forget(&kept);
    printf("%d threads alike: %016llx\n", n, (unsigned long long)r[0].h);
}
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const int n = argc > 2 ? atoi(argv[2]) : 0;
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "lays")) lays(); else if (!strcmp(argv[1], "refused")) refused(); else if (!strcmp(argv[1], "spoilt")) spoilt(n); else if (!strcmp(argv[1], "race")) race(n); else return 2;
    return 0;
}
