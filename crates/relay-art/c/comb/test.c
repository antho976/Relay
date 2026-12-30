// Combing by itself, with no Rust and no recipe round it, for the tools check.sh has.
//   test made <n> <seed>   n made up askings on a ball, a box, a wavy sheet and a post, on one thread and on several: the same to the last bit, no more
//                          triangles than may be, every picture's place on the picture; it prints a number of what came out
//   test odd <n>           the same with numbers that are none, endless, nothing or huge: made or refused with a reason
//   test lies 1            hair goes along the line that was drawn, away from a parting, round a swirl; it hangs and does not go in; what cuts it
//                          leaves none in there; a ball is covered up to where its hair parts to all sides
//   test far 1             each version for farther off has fewer triangles, and none is empty
//   test drawn <picture>   its pictures on one thread and on several, a strand's place on them with no gap, a slice's sides alike
// run: made 60 1
// run: made 60 2
// run: odd 120
// run: lies 1
// run: far 1
// run: drawn 0
// run: drawn 1
// run: drawn 2
// run: drawn 3
// threads: made 12 3
#include <stdio.h>
#include <stdlib.h>
#include "comb/in.h"
#include "groom/strip.h"
#include "mesh/winding.h"

#define SAY(...) do { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); exit(1); } while (0)
static uint32_t dice = 1;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static float part(void) { return (float)die(10000) / 10000.f; }
static bool odd = false;
static float some(float a, float b) {
    static const float ODD[] = {0.f, NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1e-30f, -1.f, 1e6f};
    const float x = part();
    if (odd && die(9) == 0) return ODD[die(sizeof ODD / sizeof *ODD)];
    return a + (b - a) * x;
}
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static uint64_t floats(uint64_t h, const float *p, size_t n) { for (size_t i = 0; i < n; i++) { uint32_t b; float x = p[i] != p[i] ? 0.f : p[i]; memcpy(&b, &x, 4); h = hashed(h, &b, 4); } return h; }

// ---- what it grows on
static Mesh sheet_of(Mem *m, uint32_t nx, uint32_t ny, V3 (*at)(float u, float v)) {
    V3s p = {0};
    Tris t = {0};
    for (uint32_t j = 0; j <= ny; j++) for (uint32_t i = 0; i <= nx; i++) PUSH(m, p, at((float)i / (float)nx, (float)j / (float)ny));
    for (uint32_t j = 0; j < ny; j++) for (uint32_t i = 0; i < nx; i++) {
        uint32_t a = j * (nx + 1) + i;
        PUSH(m, t, (Tri){{a, a + 1, a + nx + 2}});
        PUSH(m, t, (Tri){{a, a + nx + 2, a + nx + 1}});
    }
    return mesh_of_tris(m, p, t);
}
static V3 ball_at(float u, float v) { float a = u * COMB_TURN, b = (v - 0.5f) * 3.14159265f; return v3(0.2f * cosf(a) * cosf(b), 0.2f * sinf(a) * cosf(b), 0.2f * sinf(b)); }
static V3 wavy_at(float u, float v) { return v3(u - 0.5f, v - 0.5f, 0.06f * sinf(u * 7.f) * cosf(v * 5.f)); }
static V3 post_at(float u, float v) { float a = u * COMB_TURN; return v3(0.05f * cosf(a), 0.05f * sinf(a), v); }
static Mesh box_of(Mem *m, V3 lo, V3 hi) {
    static const uint32_t F[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    V3s p = {0};
    Tris t = {0};
    for (int i = 0; i < 8; i++) PUSH(m, p, v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]));
    for (int i = 0; i < 12; i++) PUSH(m, t, (Tri){{F[i][0], F[i][1], F[i][2]}});
    return mesh_of_tris(m, p, t);
}
static Mesh on_what(Mem *m, uint32_t k) {
    switch (k) {
    case 0: return sheet_of(m, 24, 12, ball_at);
    case 1: return box_of(m, v3(-0.3f, -0.2f, 0.f), v3(0.3f, 0.2f, 0.05f));
    case 2: return sheet_of(m, 20, 20, wavy_at);
    default: return sheet_of(m, 12, 6, post_at);
    }
}
static V3s line_of(Mem *m) { V3s l = {0}; for (uint32_t i = 0, n = 2 + die(3); i < n; i++) { float x = some(-0.3f, 0.3f), y = some(-0.3f, 0.3f), z = some(0.f, 0.3f); PUSH(m, l, v3(x, y, z)); } return l; }
static CombAsk any_ask(Mem *m) {
    CombAsk a = comb_usual((CombSort)die(COMB_SORTS));
    if (die(2)) a.how = (CombHow)die(COMB_HOWS);
    a.length = some(0.01f, 0.2f);
    a.lock = some(0.005f, 0.05f);
    if (die(2)) a.n = 1 + die(2000);
    a.density = some(500.f, 50000.f);
    a.tris = 200 + die(9000);
    a.lift = some(0.f, 90.f);
    a.fall = some(0.f, 2.f);
    a.stiff = some(0.f, 1.f);
    a.frizz = some(0.f, 1.f);
    a.wave = some(0.f, 1.f);
    a.clump = some(-1.f, 1.f);
    a.wet = some(0.f, 1.f);
    if (die(3) == 0) a.curl = some(0.f, 0.02f);
    a.turns = some(5.f, 60.f);
    a.reach = die(2) ? some(0.05f, 0.3f) : 0.f;
    a.seed = die(1000);
    a.level = (uint8_t)die(4);
    if (die(3) == 0) PUSH(m, a.lines, line_of(m));
    if (die(4) == 0) PUSH(m, a.parts, line_of(m));
    if (die(4) == 0) { float x = some(-0.2f, 0.2f), t = some(-180.f, 180.f), r = some(0.05f, 0.4f); PUSH(m, a.swirls, (CombSwirl){v3(x, 0.f, 0.1f), t, r}); }
    if (die(5) == 0) { a.on = COMB_FACING; a.side = v3(0.f, 0.f, 1.f); }
    if (die(5) == 0) PUSH(m, a.cut, box_of(m, v3(-0.1f, -0.1f, -1.f), v3(0.1f, 0.1f, 1.f)));
    if (die(6) == 0) PUSH(m, a.within, box_of(m, v3(-0.2f, -0.2f, -1.f), v3(0.2f, 0.2f, 1.f)));
    if (die(5) == 0 && a.how != COMB_SHELLS) {
        PUSH(m, a.into, line_of(m));
        a.plait = die(2) ? 2 + die(4) : 0;
        a.thick = some(0.01f, 0.05f);
        if (die(2)) { float t = some(0.3f, 0.9f); PUSH(m, a.tied, t); }
    }
    return a;
}
static const char *grown(Mem *m, const Mesh *on, const CombAsk *asked, bool fields, unsigned threads, Mesh *out, CombCost *cost) {
    CombGround g;
    const CombAsk held = comb_counted(m, asked), *a = &held;
    Why why = comb_ground(m, on, a, true, threads, &g);
    if (why) return why;
    if (fields) for (size_t i = 0; i < g.at.n; i++) {
        AT(g.grows, i) = withinf(AT(g.at, i).c[0] * 4.f + 0.5f, 0.f, 1.f);
        AT(g.length, i) = 0.3f + 0.7f * withinf(AT(g.at, i).c[1] * 3.f + 0.5f, 0.f, 1.f);
        AT(g.mix, i) = withinf(AT(g.at, i).c[2] * 5.f, 0.f, 1.f);
    }
    comb_combed(m, a, &g, threads);
    return comb_grown(m, a, &g, threads, out, cost);
}
static uint64_t looked(const Mesh *o, uint64_t h) {
    const char *bad = mesh_wrong(o);
    if (bad) SAY("a mesh that is none: %s", bad);
    h = floats(h, o->at.p[0].c, o->at.n * 3);
    h = hashed(h, o->corners.p, o->corners.n * 4);
    const Layer *uv = mesh_layer(o, "uv");
    if (!uv) SAY("hair with no picture's places");
    for (size_t i = 0; i < uv->data.v2.n; i++) for (int k = 0; k < 2; k++) { float x = AT(uv->data.v2, i).c[k]; if (!(x >= 0.f && x <= 1.f)) SAY("a place off the picture: %g", (double)x); }
    return floats(h, uv->data.v2.p[0].c, uv->data.v2.n * 2);
}
static int made(uint32_t n, uint32_t seed) {
    uint64_t sum = 14695981039346656037u;
    size_t refused = 0, tris = 0;
    dice = seed * 7919 + 13;
    for (uint32_t i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Mesh on = on_what(&m, die(4)), one, two;
        CombAsk a = any_ask(&m);
        CombCost cost, again;
        bool fields = die(3) == 0;
        const char *why = grown(&m, &on, &a, fields, 1, &one, &cost), *same = grown(&m, &on, &a, fields, 3, &two, &again);
        if ((why == NULL) != (same == NULL)) SAY("%u: refused on one thread alone: %s", i, why ? why : same);
        if (why) { refused++; if (!*why) SAY("refused and not said why"); mem_close(&m); continue; }
        size_t t = faces_of(&one);
        for (size_t p = 0; p < one.at.n; p++) if (!isfinite(len(AT(one.at, p)))) SAY("%u: hair of %s has a point that is no place", i, comb_sorts[a.sort]);
        if (!odd) for (size_t p = 0; p < one.at.n; p++) if (!(len(AT(one.at, p)) < 10.f)) SAY("%u: hair of %s that is nowhere", i, comb_sorts[a.sort]);
        // A third more for what was still bare; slices are cut along their tiles.
        if (!odd && t > (size_t)a.tris * 2 + 6000) SAY("%u: %zu triangles of %s as %s, where %u may be", i, t, comb_sorts[a.sort], comb_hows[a.how], a.tris);
        uint64_t h = looked(&one, sum);
        if (h != looked(&two, sum)) SAY("%u: not the same on three threads", i);
        sum = h;
        tris += t;
        mem_close(&m);
    }
    if (!odd && refused * 3 > n) SAY("%zu of %u refused", refused, n);
    // Sines differ in their last bit from one compiler to the next, so what is printed is what does not hang on them.
    printf("%u made up, %zu refused, %s\n", n, refused, tris ? "hair on the rest" : "no hair");
    if (getenv("SAID")) fprintf(stderr, "%016llx, %zu triangles\n", (unsigned long long)sum, tris);
    return 0;
}

// ---- how it lies
/// How far hair goes along `way` for every metre of it, from the first points of each strip to its last: `points` to a side.
static float goes(const Mesh *o, V3 (*way)(V3 at)) {
    // Rows of three points, one after another, as a strip is laid.
    double sum = 0., all = 0.;
    for (size_t i = 0; i + 3 < o->at.n; i += 3) {
        V3 d = sub(AT(o->at, i + 4 < o->at.n ? i + 4 : i + 3), AT(o->at, i + 1));
        float l = len(d);
        if (l > 0.03f || l <= 0.f) continue;                    // from one strip to the next
        sum += (double)dot(d, way(AT(o->at, i + 1)));
        all += (double)l;
    }
    return all > 0. ? (float)(sum / all) : 0.f;
}
static V3 to_x(V3 at) { (void)at; return v3(1.f, 0.f, 0.f); }
static V3 from_middle(V3 at) { return v3(0.f, at.c[1] < 0.f ? -1.f : 1.f, 0.f); }
static V3 round_(V3 at) { return unit(v3(-at.c[1], at.c[0], 0.f)); }
static int lies(void) {
    Mem m;
    mem_open(&m);
    Mesh flat = box_of(&m, v3(-0.4f, -0.4f, 0.f), v3(0.4f, 0.4f, 0.02f)), ball = on_what(&m, 0), o;
    CombCost cost;
    CombAsk a = comb_usual(COMB_FUR);
    a.tris = 12000;
    a.length = 0.05f;
    a.on = COMB_FACING;
    a.side = v3(0.f, 0.f, 1.f);
    V3s line = {0};
    PUSH(&m, line, v3(-0.4f, 0.f, 0.02f));
    PUSH(&m, line, v3(0.4f, 0.f, 0.02f));
    CombAsk b = a;
    PUSH(&m, b.lines, line);
    const char *why = grown(&m, &flat, &b, false, 2, &o, &cost);
    if (why) SAY("%s", why);
    float along = goes(&o, to_x);
    b = a;
    PUSH(&m, b.parts, line);
    b.reach = 0.6f;
    if ((why = grown(&m, &flat, &b, false, 2, &o, &cost))) SAY("%s", why);
    float away = goes(&o, from_middle);
    b = a;
    PUSH(&m, b.swirls, ((CombSwirl){v3(0.f, 0.f, 0.02f), 90.f, 0.8f}));
    if ((why = grown(&m, &flat, &b, false, 2, &o, &cost))) SAY("%s", why);
    float turns = goes(&o, round_);
    if (!(along > 0.75f) || !(away > 0.6f) || !(turns > 0.55f)) SAY("hair does not go as it was combed: %.2f along a line, %.2f from a parting, %.2f round", (double)along, (double)away, (double)turns);
    // On a ball: none goes in, all of it is covered, and it hangs.
    a.on = COMB_ALL;
    CombGround g;
    if ((why = comb_ground(&m, &ball, &a, true, 2, &g))) SAY("%s", why);
    comb_combed(&m, &a, &g, 2);
    if ((why = comb_grown(&m, &a, &g, 2, &o, &cost))) SAY("%s", why);
    // Nor does any stand up where it parts to all sides: as high as it leans, and a little more.
    float high = 0.f;
    for (size_t i = 0; i < o.at.n; i++) if (AT(o.at, i).c[2] > 0.f) high = mostf(high, len(AT(o.at, i)));
    if (getenv("SAID")) fprintf(stderr, "highest %.4f\n", (double)high);
    if (!(high < 0.24f)) SAY("hair 5 cm long that lies stands %.3f off a ball of 0.2", (double)high - 0.2);
    size_t in = 0;
    for (size_t i = 0; i < o.at.n; i++) in += len(AT(o.at, i)) < 0.19f;
    if (in * 50 > o.at.n) SAY("%zu of %zu points are in the ball", in, o.at.n);
    // How much of it is under some strip: rays from outside inwards meet hair first.
    Tri3s tris = mesh_tri3s(&m, o.at, o.corners);
    Bvh hair = bvh_new(&m, tris, 2);
    size_t bare = 0, asked = 4000;
    for (uint32_t i = 0; i < asked; i++) {
        float u = comb_luck(5, i, 1), v = comb_side(5, i, 2), r = sqrtf(1.f - v * v);
        V3 d = v3(r * cosf(u * COMB_TURN), r * sinf(u * COMB_TURN), v);
        bare += !bvh_meets(&hair, mul(d, 0.6f), mul(d, -1.f), 0.402f);
    }
    if (bare * 50 > asked) SAY("%zu of %zu places of a furry ball are bare", bare, asked);
    // Nothing is left in what cuts it.
    b = a;
    b.sort = COMB_BRISTLE;
    b.how = COMB_STRANDS;
    b.stiff = 1.f;
    b.lift = 90.f;
    b.fall = b.frizz = 0.f;
    b.wide = 1e-4f;
    PUSH(&m, b.cut, box_of(&m, v3(-1.f, -1.f, 0.22f), v3(1.f, 1.f, 1.f)));
    if ((why = grown(&m, &ball, &b, false, 2, &o, &cost))) SAY("%s", why);
    float top = -1.f;
    for (size_t i = 0; i < o.at.n; i++) top = mostf(top, AT(o.at, i).c[2]);
    if (!(top < 0.235f)) SAY("hair at %.3f, cut at 0.22", (double)top);
    printf("along a line, from a parting, round a swirl; none goes in, a ball is covered, what is cut is gone\n");
    mem_close(&m);
    return 0;
}
static int far_off(void) {
    for (int s = 0; s < COMB_SORTS; s++) for (int h = 0; h < COMB_HOWS; h++) {
        size_t was = SIZE_MAX;
        for (uint8_t level = 0; level < 4; level++) {
            Mem m;
            mem_open(&m);
            Mesh on = on_what(&m, 0), o;
            CombAsk a = comb_usual((CombSort)s);
            a.how = (CombHow)h;
            a.length = 0.06f;
            a.tris = 12000;
            a.level = level;
            CombCost cost;
            const char *why = grown(&m, &on, &a, false, 2, &o, &cost);
            if (why) SAY("%s as %s, level %u: %s", comb_sorts[s], comb_hows[h], level, why);
            size_t t = faces_of(&o);
            if (getenv("SAID")) fprintf(stderr, "%s as %s, level %u: %zu triangles, %u hairs, %u locks\n", comb_sorts[s], comb_hows[h], level, t, cost.hairs, cost.locks);
            if (!t || t >= was) SAY("%s as %s: %zu triangles at level %u, %zu nearer", comb_sorts[s], comb_hows[h], t, level, was);
            was = t;
            mem_close(&m);
        }
    }
    printf("fewer each time, never none\n");
    return 0;
}
static int drawn(uint32_t of) {
    Mem m;
    mem_open(&m);
    CombDraw d = {.of = (CombPicture)of, .color = v3(0.3f, 0.2f, 0.1f), .root = v3(0.1f, 0.05f, 0.02f), .tip = v3(0.6f, 0.4f, 0.2f), .seed = 3, .curl = 0.4f, .clump = 0.5f};
    CombPictures one, two;
    comb_draw(&m, &d, 1, &one);
    comb_draw(&m, &d, 3, &two);
    const Bytes *a[3] = {&one.color, &one.way, &one.orm}, *b[3] = {&two.color, &two.way, &two.orm};
    for (int k = 0; k < 3; k++) if (!a[k]->n || a[k]->n != b[k]->n || memcmp(a[k]->p, b[k]->p, a[k]->n) != 0) SAY("picture %d is not the same on three threads", k);
    if (getenv("SAID")) { FILE *f = fopen(getenv("SAID"), "wb"); if (f) { fwrite(one.color.p, 1, one.color.n, f); fclose(f); } }
    // Tiles of a picture do not lie over each other.
    for (uint32_t i = 0; i < 16; i++) for (uint32_t k = 0; k < i && of == COMB_OF_SLICES; k++) {
        CombTile p = comb_tile(COMB_OF_SLICES, COMB_SHELLS, i), q = comb_tile(COMB_OF_SLICES, COMB_SHELLS, k);
        bool apart = p.c[0] >= q.c[0] + q.c[2] || q.c[0] >= p.c[0] + p.c[2] || p.c[1] >= q.c[1] + q.c[3] || q.c[1] >= p.c[1] + p.c[3];
        if (!apart) SAY("slices %u and %u lie over each other", i, k);
    }
    printf("three pictures of %d\n", (int)COMB_SIDE);
    mem_close(&m);
    return 0;
}
int main(int n, char **v) {
    const uint32_t a = n > 2 ? (uint32_t)atoi(v[2]) : 1, b = n > 3 ? (uint32_t)atoi(v[3]) : 1;
    if (n > 1 && !strcmp(v[1], "made")) return made(a, b);
    if (n > 1 && !strcmp(v[1], "odd")) { odd = true; return made(a, 5); }
    if (n > 1 && !strcmp(v[1], "lies")) return lies();
    if (n > 1 && !strcmp(v[1], "far")) return far_off();
    if (n > 1 && !strcmp(v[1], "drawn")) return drawn(a);
    fprintf(stderr, "test made <n> <seed> | odd <n> | lies 1 | far 1 | drawn <picture>\n");
    return 2;
}
