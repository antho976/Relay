// What a stranger would find wrong, by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
// How often it is right over many models: tune/tune.py. Here: that each fault is told where it is put in, and nothing where none is.
//   test told <a> <b>  the spoilt things from the a-th up to the b-th, each made here with one fault: that fault is told, on one thread and on three alike
//   test still         the same things with nothing spoilt: nothing is told
//   test through      a magazine, a strap, a pin and an axle put through and into things: only what has no business there is told, by both names, how deep and where
//   test eyes         a head with two eyes painted on balls: told, and silent with a clear or smooth layer, without a pupil, on one alone and on buttons
//   test seats         a claw put into a skin: told, and silent with a fold round it, as a rivet, or in steel; one whose root is out of the skin: told, by how far
//   test odd <n>       n heaps with points that are no numbers, no pictures, no ways, glass, nothing at all: no answer but words, places and numbers
//   test sheet         the call itself in a folder of its own: its answer, its picture, and an answer with neither
//   test race          two looks at once
// run: told 0 5
// run: told 5 10
// run: told 10 13
// run: told 13 15
// run: told 15 17
// run: still
// run: through
// run: eyes
// run: seats
// run: turned
// run: odd 12
// run: sheet
// threads: race
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "eye/eye.h"
#include "review/bones.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }

// ---- paint
#define SIDE 512
enum { STUFFS = 3 };
static float dot_of(int x, int y, uint32_t seed) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 1442695041u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xffff) / 65535.f; }
static float cloud(float x, float y, uint32_t seed) {
    const int i = (int)floorf(x), j = (int)floorf(y);
    float u = x - (float)i, v = y - (float)j;
    u = u * u * (3.f - 2.f * u);
    v = v * v * (3.f - 2.f * v);
    return (dot_of(i, j, seed) * (1.f - u) + dot_of(i + 1, j, seed) * u) * (1.f - v) + (dot_of(i, j + 1, seed) * (1.f - u) + dot_of(i + 1, j + 1, seed) * u) * v;
}
static float clouds(float x, float y, uint32_t seed) { float o = 0.f, a = .5f; for (int k = 0; k < 6; k++) { o += a * cloud(x, y, seed + (uint32_t)k); a *= .68f; x *= 2.f; y *= 2.f; } return o / 1.4f; }
/// How a stuff is painted: worked at, or with one of the faults of paint. `v` runs across a board, `u` along it.
typedef enum { WORKED, GRAINED, CROSSED, PLAIN, BLOTCHED, LINED, BLACK, SAME, THREADS } Paint;
static Picture painted(Mem *m, Paint how, V3 color, uint32_t seed) {
    Rgbas px = {0};
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        const float u = ((float)x + .5f) / (float)SIDE, v = ((float)y + .5f) / (float)SIDE, edge = leastf(leastf(u, 1.f - u), leastf(v, 1.f - v));
        float l = 1.f;
        V3 c = color;
        switch (how) {
            case WORKED: l = .55f + .9f * clouds(u * 12.f, v * 12.f, seed); break;
            case GRAINED: l = .6f + .8f * clouds(u * 3.f, v * 60.f, seed); break;
            case CROSSED: l = .6f + .8f * clouds(u * 60.f, v * 3.f, seed); break;
            case PLAIN: break;
            case BLOTCHED: l = .7f + .6f * cloud(u * 18.f, v * 18.f, seed); break;
            case LINED: l = .8f + .4f * clouds(u * 12.f, v * 12.f, seed) + (edge < .05f ? .8f : 0.f); break;
            case BLACK: c = v3(.03f, .03f, .035f); l = .6f + .8f * clouds(u * 12.f, v * 12.f, seed); break;
            case THREADS: l = (.55f + .9f * clouds(u * 12.f, v * 12.f, seed)) * (x * 2 % 5 < 2 ? .6f : 1.2f); break;
            case SAME: c = v3(.55f, .54f, .5f); l = .99f + .02f * clouds(u * 12.f, v * 12.f, seed); break;
        }
        Rgba o = {{0, 0, 0, 255}};
        for (int k = 0; k < 3; k++) o.c[k] = (uint8_t)withinf(c.c[k] * l * 255.f, 0.f, 255.f);
        PUSH(m, px, o);
    }
    return (Picture){.wide = SIDE, .high = SIDE, .px = px.p};
}

// ---- shapes
/// `tight`: each side has the whole picture, drawn out or not; else a metre of it is a metre whichever way.
typedef struct { Mem *m; Tris tris; V3s at, way; V2s uv; Ids mat; bool tight; } Heap;
static void side(Heap *h, const V3 *p, const V2 *uv, const V3 *way, size_t n, uint32_t mat) {
    for (size_t i = 2; i < n; i++) {
        const size_t c[3] = {0, i - 1, i};
        const uint32_t from = (uint32_t)h->at.n;
        const V3 out = unit(cross(sub(p[i - 1], p[0]), sub(p[i], p[0])));
        PUSH(h->m, h->tris, ((Tri){{from, from + 1, from + 2}}));
        PUSH(h->m, h->mat, mat);
        for (int k = 0; k < 3; k++) { PUSH(h->m, h->at, p[c[k]]); PUSH(h->m, h->uv, uv[c[k]]); PUSH(h->m, h->way, way ? way[c[k]] : out); }
    }
}
typedef struct { float half[3], b; V3 mid, off[8]; } Cut;
/// Corner `i` of a board as its side across way `k` has it: drawn in by the cut along the two others.
static V3 corner(const Cut *c, int i, int k) {
    V3 q;
    for (int a = 0; a < 3; a++) q.c[a] = (i >> a & 1 ? 1.f : -1.f) * (a == k ? c->half[a] : c->half[a] - c->b) + c->off[i].c[a];
    return q;
}
/// A side of a board, turned to look out, its picture along `u` and `w`.
static void face(Heap *h, const Cut *c, V3 *p, size_t n, int u, int w, uint32_t mat) {
    V2 uv[4];
    V3 all = {{0.f, 0.f, 0.f}};
    for (size_t i = 0; i < n; i++) all = add(all, p[i]);
    if (dot(cross(sub(p[1], p[0]), sub(p[2], p[0])), all) < 0.f) { const V3 x = p[1]; p[1] = p[n - 1]; p[n - 1] = x; }
    const float wide_ = h->tight ? c->half[u] : 1.f, high = h->tight ? c->half[w] : 1.f;
    for (size_t i = 0; i < n; i++) {
        uv[i] = (V2){{withinf(p[i].c[u] / wide_ / 2.f + .5f, 0.f, 1.f), withinf(p[i].c[w] / high / 2.f + .5f, 0.f, 1.f)}};
        p[i] = add(p[i], c->mid);
    }
    side(h, p, uv, NULL, n, mat);
}
/// A board with its edges cut by `b`; `wild`: its corners moved, each its own way and the same for one `seed`. The picture's u runs along its longest way.
static void board(Heap *h, V3 size, V3 mid, float b, uint32_t mat, float wild, uint32_t seed) {
    Cut c = {.half = {size.c[0] / 2.f, size.c[1] / 2.f, size.c[2] / 2.f}, .b = b, .mid = mid};
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) c.off[i].c[k] = (real(&seed) - .5f) * wild;
    const int longest_ = c.half[0] >= c.half[1] && c.half[0] >= c.half[2] ? 0 : c.half[1] >= c.half[2] ? 1 : 2;
    for (int k = 0; k < 3; k++) {
        const int i = (k + 1) % 3, j = (k + 2) % 3, u = j == longest_ ? j : i, w = u == i ? j : i;
        for (int s = 0; s < 2; s++) {
            const int o = s << k;
            V3 p[4] = {corner(&c, o, k), corner(&c, o | 1 << i, k), corner(&c, o | 1 << i | 1 << j, k), corner(&c, o | 1 << j, k)};
            face(h, &c, p, 4, u, w, mat);
        }
        for (int s = 0; s < 4 && b > 0.f; s++) {
            const int o = (s & 1) << i | (s >> 1) << j;
            V3 p[4] = {corner(&c, o, i), corner(&c, o | 1 << k, i), corner(&c, o | 1 << k, j), corner(&c, o, j)};
            face(h, &c, p, 4, k == longest_ ? k : j, k == longest_ ? j : k, mat);
        }
        for (int o = 0; o < 8 && b > 0.f && !k; o++) {
            V3 p[3] = {corner(&c, o, 0), corner(&c, o, 1), corner(&c, o, 2)};
            face(h, &c, p, 3, 0, 1, mat);
        }
    }
}
/// A round thing, standing: rings of a radius at a height, lit smoothly from ring to ring where `soft` has it.
static void round_of(Heap *h, const V2 *ring, size_t n, V3 mid, size_t sides, uint32_t mat) {
    for (size_t r = 1; r < n; r++) for (size_t i = 0; i < sides; i++) {
        V3 p[4], way[4];
        V2 uv[4];
        const float lean = atan2f(ring[r - 1].c[0] - ring[r].c[0], ring[r].c[1] - ring[r - 1].c[1]);
        for (int c = 0; c < 4; c++) {
            const V2 q = ring[c < 2 ? r - 1 : r];
            const float share_ = (float)(i + (c == 1 || c == 2)) / (float)sides, turn = share_ * 6.2831853f;
            p[c] = add(mid, v3(cosf(turn) * q.c[0], sinf(turn) * q.c[0], q.c[1]));
            way[c] = v3(cosf(turn) * cosf(lean), sinf(turn) * cosf(lean), sinf(lean));
            uv[c] = (V2){{share_, (float)(c < 2 ? r - 1 : r) / (float)(n - 1)}};
        }
        side(h, p, uv, way, 4, mat);
    }
}

// ---- one in another
/// `says`: what is told of the oak in the pine, or NULL where all is well.
typedef struct { const char *is, *says; } Put;
static const Put PUT[] = {
    {"a magazine that leans out through the front of its pouch", "comes out through the face of Pine (blue)"},
    {"the same, upright in it", NULL},
    {"a strap through a magazine", "goes in at one side of Pine (blue)"},
    {"a strap through its keeper", NULL},
    {"a strap that ends in a pouch", NULL},
    {"a pin through a plate", NULL},
    {"an axle through a wheel", NULL},
    {"a strap that lies on a pouch", NULL},
    {"a beam through a wall of a house", NULL},
    {"a pole whose end comes up through a cloth", "goes through Pine (blue) here, and its end stands"},
    {"a pole that ends under a cloth", NULL},
    {"a pole that ends in front of a cloth", NULL},
};
enum { PUTS = sizeof PUT / sizeof *PUT, PUT_AT = 20 };       // PUT_AT: its shapes in `thing`
static void leaned(Heap *h, size_t from, V3 about, float by) {
    for (size_t i = from; i < h->at.n; i++) for (int k = 0; k < 2; k++) {
        V3 *p = k ? &h->way.p[i] : &h->at.p[i];
        const V3 q = k ? *p : sub(*p, about), r = v3(q.c[0], q.c[1] * cosf(by) - q.c[2] * sinf(by), q.c[1] * sinf(by) + q.c[2] * cosf(by));
        *p = k ? r : add(r, about);
    }
}
static void put(Heap *h, int which) {
    static const V2 WHEEL[] = {{{0.f, -.04f}}, {{.2f, -.04f}}, {{.2f, .04f}}, {{0.f, .04f}}}, AXLE[] = {{{0.f, -.09f}}, {{.02f, -.09f}}, {{.02f, .09f}}, {{0.f, .09f}}};
    const V3 mid = v3(0.f, 0.f, .4f);
    board(h, v3(1.f, .04f, .8f), v3(0.f, .4f, .4f), .004f, 2, 0.f, 1);
    if (which == 6) { round_of(h, WHEEL, 4, mid, 32, 1); round_of(h, AXLE, 4, mid, 16, 0); return; }
    if (which == 5) { board(h, v3(.3f, .02f, .3f), mid, .002f, 1, 0.f, 1); board(h, v3(.03f, .04f, .03f), mid, .002f, 0, 0.f, 1); return; }
    if (which < 2) {
        board(h, v3(.16f, .1f, .2f), v3(0.f, 0.f, .3f), .004f, 1, 0.f, 1);
        const size_t from = h->at.n;
        board(h, v3(.08f, .04f, .3f), v3(0.f, 0.f, .4f), .002f, 0, 0.f, 1);
        if (!which) leaned(h, from, v3(0.f, 0.f, .42f), .32f);
        return;
    }
    if (which >= 9) {
        // A cloth that sags a little, upright, and a pole that leans: its top end a hand out of it, short of it, or all before it.
        enum { ROWS = 24 };
        for (int i = 0; i < ROWS; i++) for (int j = 0; j < ROWS; j++) {
            V3 p[4];
            V2 uv[4];
            for (int c = 0; c < 4; c++) { const float u = (float)(i + (c == 1 || c == 2)) / (float)ROWS, v = (float)(j + (c > 1)) / (float)ROWS; uv[c] = (V2){{u, v}}; p[c] = v3(u - .5f, .02f * cosf(u * 9.f), v * .8f + .02f); }
            side(h, p, uv, NULL, 4, 1);
        }
        const size_t from = h->at.n;
        const float by = which == 9 ? .25f : which == 10 ? .5f : -.5f;
        board(h, v3(.03f, .03f, .7f), v3(.13f, 0.f, .4f), .003f, 0, 0.f, 1);
        leaned(h, from, v3(.13f, 0.f, .4f), .5f);
        for (size_t i = from; i < h->at.n; i++) h->at.p[i].c[1] += by * .48f;
        return;
    }
    if (which == 3) board(h, v3(.03f, .05f, .09f), mid, .003f, 1, 0.f, 1); else board(h, v3(.12f, .08f, .3f), mid, .003f, 1, 0.f, 1);
    if (which == 8) {
        // As the strap through a magazine, eight times as large.
        board(h, v3(.6f, .01f, .05f), mid, .001f, 0, 0.f, 1);
        for (size_t i = 0; i < h->at.n; i++) h->at.p[i] = mul(h->at.p[i], 8.f);
        return;
    }
    board(h, v3(.6f, .01f, .05f), which == 4 ? v3(.3f, 0.f, .4f) : which == 7 ? v3(0.f, -.046f, .4f) : mid, .001f, 0, 0.f, 1);
}

// ---- the things
typedef struct { const char *is; Paint paint; int shape; } Spoilt;
static const Spoilt SPOILT[] = {{"blank", PLAIN, 5}, {"blotches", BLOTCHED, 5}, {"edge lines", LINED, 0}, {"dark", BLACK, 0}, {"one colour", SAME, 0},
    {"ignores form", CROSSED, 0}, {"sharp", WORKED, 1}, {"corners", WORKED, 2}, {"enters", WORKED, 3}, {"twins", WORKED, 4},
    {"open", WORKED, 6}, {"open", WORKED, 7}, {"in the air", WORKED, 8}, {"too fine", THREADS, 5}, {"stretched", WORKED, 9}, {"feet", WORKED, 10}, {"feet", WORKED, 11}};
enum { SPOILTS = sizeof SPOILT / sizeof *SPOILT };
/// The thing of a shape: 0 and 1 a bench, 2 a pot, 3 a pipe with a branch, 4 a row of stones, 5 a chest; and that chest with a side turned in (6) or gone (7), with two pegs that touch nothing (8), its picture drawn out (9); a bench with a leg that is short (10) or goes under the floor (11). `bad`: spoilt in its shape.
static BodyOf *thing(Mem *m, int shape, bool bad, Paint paint) {
    static const char *const NAMES[STUFFS] = {"Oak", "Pine", "Stone"};
    static const float DYE[STUFFS][3] = {{.62f, .45f, .3f}, {.45f, .3f, .2f}, {.5f, .52f, .55f}};
    Heap h = {.m = m, .tight = paint == LINED};
    if (shape < 2 || shape == 10 || shape == 11) {
        const float b = shape == 1 && bad ? 0.f : .008f;
        for (int k = 0; k < 3; k++) board(&h, v3(1.2f, .13f, .05f), v3(0.f, (float)(k - 1) * .14f, .45f), b, 0, 0.f, 1);
        for (int s = 0; s < 2; s++) {
            board(&h, v3(.07f, .4f, .06f), v3(s ? .45f : -.45f, 0.f, .39f), b, 1, 0.f, 1);
            for (int t = 0; t < 2; t++) {
                const float by = !bad || s || t ? 0.f : shape == 10 ? .01f : shape == 11 ? -.01f : 0.f;
                board(&h, v3(.08f, .08f, .36f - by), v3(s ? .45f : -.45f, t ? .13f : -.13f, .18f + .5f * by), b, 2, 0.f, 1);
            }
        }
    } else if (shape == 2) {
        static const V2 POT[] = {{{0.f, 0.f}}, {{.1f, 0.f}}, {{.15f, .08f}}, {{.17f, .16f}}, {{.15f, .25f}}, {{.1f, .31f}}, {{.12f, .34f}}, {{.1f, .34f}}, {{.08f, .3f}}, {{0.f, .28f}}};
        round_of(&h, POT, sizeof POT / sizeof *POT, v3(0.f, 0.f, 0.f), bad ? 9 : 48, 0);
    } else if (shape == 3) {
        static const V2 LARGE[] = {{{0.f, 0.f}}, {{.1f, 0.f}}, {{.1f, .3f}}, {{.1f, .6f}}, {{0.f, .6f}}}, SMALL[] = {{{0.f, 0.f}}, {{.08f, 0.f}}, {{.08f, .2f}}, {{.08f, .4f}}, {{0.f, .4f}}}, RIM[] = {{{.07f, 0.f}}, {{.105f, 0.f}}, {{.105f, .05f}}, {{.07f, .05f}}};
        round_of(&h, LARGE, 5, v3(0.f, 0.f, 0.f), 40, 0);
        const size_t from = h.at.n;
        round_of(&h, SMALL, 5, v3(0.f, 0.f, 0.f), 40, 0);
        if (!bad) round_of(&h, RIM, 4, v3(0.f, 0.f, .085f), 40, 2);
        // The branch lies: up is its way out of the large one.
        for (size_t i = from; i < h.at.n; i++) { V3 *p = &h.at.p[i], *w = &h.way.p[i]; *p = v3(p->c[2], p->c[1], .4f - p->c[0]); *w = v3(w->c[2], w->c[1], -w->c[0]); }
    } else if (shape >= PUT_AT) put(&h, shape - PUT_AT);
    else if (shape >= 5) {
        board(&h, v3(1.f, .6f, .6f), v3(0.f, 0.f, .4f), .01f, 0, 0.f, 1);
        board(&h, v3(1.06f, .66f, .06f), v3(0.f, 0.f, .08f), .008f, 1, 0.f, 1);
        for (int k = 0; k < 2 && shape == 8; k++) board(&h, v3(.2f, .06f, .06f), v3(k ? -.25f : .1f, -.31f - (bad ? .1f : 0.f), .5f), .01f, 2, 0.f, 1);
        for (size_t t = 0; t < h.tris.n && bad; t++) {
            const V3 *w = &h.way.p[t * 3];
            V3 *p = &h.at.p[t * 3];
            // The large side in front.
            const bool is = w->c[1] < -.99f && len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) > .3f;
            if (is && shape == 6) { const V3 x = p[1]; const V2 u = h.uv.p[t * 3 + 1]; p[1] = p[2]; p[2] = x; h.uv.p[t * 3 + 1] = h.uv.p[t * 3 + 2]; h.uv.p[t * 3 + 2] = u; }
            if (is && shape == 7) p[1] = p[2] = p[0];
            if (shape == 9) for (size_t k = 0; k < 3; k++) h.uv.p[t * 3 + k].c[0] *= .15f;
        }
    } else for (int k = 0; k < 4; k++) board(&h, v3(.3f, .28f, .25f), v3((float)k * .38f, 0.f, .12f), .03f, 2, .16f, bad ? 3u : 3u + (uint32_t)k * 77u);
    LIST(Mesh, Shapes);
    LIST(Picture, Pictures);
    LIST(BodyOf, Bodies);
    Shapes room = {0};
    Pictures pics = {0};
    Bodies out = {0};
    PUSH(m, room, mesh_of_tris(m, h.at, h.tris));
    mesh_set(m, room.p, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = h.way});
    mesh_set(m, room.p, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = h.uv});
    mesh_set(m, room.p, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    mesh_set(m, room.p, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    PUSH(m, out, review_asset(m, "SM_Thing", room.p, NAMES, STUFFS, NULL, (Text){"", 0}));
    // As a file has it, and no recipe: which stuffs are seen from both sides.
    if (shape > 5 && shape < PUT_AT) for (int k = 0; k < STUFFS; k++) PUSH(m, out.p->more, ((BodyMore){.both = false}));
    SIZED(m, pics, STUFFS);
    for (uint32_t k = 0; k < STUFFS; k++) {
        // Worked at, wood has a grain that runs along it.
        pics.p[k] = painted(m, paint == WORKED && k < 2 && (shape < 2 || shape >= 5) ? GRAINED : paint == CROSSED && k == 2 ? WORKED : paint, v3(SPOT(DYE, k)[0], SPOT(DYE, k)[1], SPOT(DYE, k)[2]), 5 + k * 31);
        Material x = material_plain();
        x.name = SPOT(NAMES, k);
        x.color = v3(1.f, 1.f, 1.f);
        x.rough = .7f;
        x.color_map = material_laid(&pics.p[k], 1.f);
        material_ready(m, &x, 1);
        PUSH(m, out.p->looks, x);
    }
    return out.p;
}
static bool among(const Faults *l, const char *is) { for (size_t i = 0; i < l->n && i < 3; i++) if (!strcmp(l->p[i].check, is)) return true; return false; }
static int told(int from, int to) {
    for (int i = from; i < to && i < SPOILTS; i++) {
        Mem m;
        GlanceNumber is[2][GLANCE_KINDS];
        Faults l[2];
        const Spoilt *s = &SPOT(SPOILT, i);
        mem_open(&m);
        const BodyOf *b = thing(&m, s->shape, true, s->paint);
        for (int k = 0; k < 2; k++) l[k] = glance_look(&m, b, k ? 3 : 1, is[k]);
        if (l[0].n != l[1].n) SAY("%s: three threads find another number\n", s->is);
        for (size_t k = 0; k < l[0].n; k++) if (strcmp(l[0].p[k].text, l[1].p[k].text)) SAY("%s: three threads say another: %s, %s\n", s->is, l[0].p[k].text, l[1].p[k].text);
        for (int k = 0; k < GLANCE_KINDS; k++) if (!(is[0][k].is == is[1][k].is)) SAY("%s: three threads measure another\n", s->is);
        if (!among(&l[0], s->is)) {
            printf("%s is not told; it was:", s->is);
            for (size_t k = 0; k < l[0].n; k++) printf(" %s (%.2f): %s;", l[0].p[k].check, (double)l[0].p[k].worth, l[0].p[k].text);
            for (int k = 0; k < GLANCE_KINDS; k++) printf(" %s %.3f of %.3f", glance_words[k], (double)is[0][k].is, (double)is[0][k].most);
            SAY("\n");
        }
        for (size_t k = 0; k < l[0].n; k++) if (s->shape == 8 && !strcmp(AT(l[0], k).check, s->is) && !strstr(AT(l[0], k).text, "; so do Stone [")) SAY("one of two pegs is not named: %s\n", AT(l[0], k).text);
        mem_close(&m);
    }
    printf("the faults %d to %d are told\n", from, to);
    return 0;
}
static int still(void) {
    for (int shape = 1; shape < 10; shape++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        mem_open(&m);
        const Faults l = glance_look(&m, thing(&m, shape, false, WORKED), 2, is);
        if (l.n) SAY("shape %d has nothing wrong, and is told: %s: %s\n", shape, l.p[0].check, l.p[0].text);
        mem_close(&m);
    }
    printf("nothing is told of what is well\n");
    return 0;
}

static int through(void) {
    for (int i = 0; i < PUTS; i++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        GlanceShown shown = {.side = 60};
        mem_open(&m);
        const Faults l = glance_shown(&m, thing(&m, PUT_AT + i, false, WORKED), 2, is, &shown);
        const Fault *f = NULL;
        const Put *p = &SPOT(PUT, i);
        size_t n = 0;
        for (size_t k = 0; k < l.n; k++) if (strstr(l.p[k].text, "(orange)")) { n++; if (!f) f = &l.p[k]; }
        if (!p->says && (n || shown.n || shown.more)) SAY("%s is as it should be, and is told: %s: %s\n", p->is, f ? f->part : "", f ? f->text : "");
        if (p->says && (n != 1 || shown.n != 1 || !strstr(f->text, p->says) || strcmp(f->part, "Oak"))) SAY("%s: %zu told, %s: %s; the measure is %.2f\n", p->is, n, f ? f->part : "", f ? f->text : "nothing", (double)is[GLANCE_ENTERS].is);
        // What its number is of outlives the look.
        if (p->says && !strstr(is[GLANCE_ENTERS].what, "the worst of")) SAY("%s: its number is \"%s\"\n", p->is, is[GLANCE_ENTERS].what);
        // It is told where the cloth is crossed, by its middle, not at the pole's end.
        if (i == 9 && f && !(fabsf(f->at.at.c[1]) < .06f)) SAY("%s: told at %.3f %.3f %.3f\n", p->is, (double)f->at.at.c[0], (double)f->at.at.c[1], (double)f->at.at.c[2]);
        if (p->says) {
            // The picture has both colours in it.
            size_t orange = 0, blue = 0;
            for (size_t k = 0; k < shown.photo[0].px.n; k++) { const Rgba c = shown.photo[0].px.p[k]; orange += c.c[0] > c.c[2] + 60; blue += c.c[2] > c.c[0] + 60; }
            if (orange < 20 || blue < 20) SAY("%s: a picture with %zu of the one and %zu of the other\n", p->is, orange, blue);
            printf("%s: %s\n", p->is, f->text);
        }
        mem_close(&m);
    }
    printf("what goes through a wall is told, and nothing of what sits in it\n");
    return 0;
}

// ---- odd ones
static int odd(int n) {
    size_t found = 0;
    uint32_t s = 91;
    for (int i = 0; i < n; i++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        mem_open(&m);
        V3s at = {0};
        Tris tris = {0};
        const size_t points = i % 7 == 6 ? 0 : 3 + next(&s) % 90, faces = points ? next(&s) % 200 : 0;
        for (size_t k = 0; k < points; k++) {
            V3 p;
            for (int j = 0; j < 3; j++) p.c[j] = real(&s) * (i % 5 == 4 ? 1e30f : i % 5 == 3 ? 1e-30f : 1.f);
            if (next(&s) % 40 == 0) { const uint32_t of = next(&s) % 3; p.c[of] = next(&s) % 2 ? NAN : -INFINITY; }
            PUSH(&m, at, p);
        }
        for (size_t k = 0; k < faces; k++) { Tri t; for (int j = 0; j < 3; j++) t.v[j] = next(&s) % (uint32_t)points; PUSH(&m, tris, t); }
        const Mesh a = mesh_of_tris(&m, at, tris);
        static const char *const MATS[] = {"Glass", ""};
        BodyOf b = review_asset(&m, "x", &a, MATS, 2, NULL, (Text){"", 0});
        for (int k = 0; k < i % 3; k++) { Material x = material_plain(); if (!k) x.glass = 1.f; x.color.c[0] = i % 4 == 3 ? NAN : .4f; material_ready(&m, &x, 1); PUSH(&m, b.looks, x); }
        const Faults l = glance_look(&m, &b, 1 + (unsigned)i % 3, is);
        for (size_t k = 0; k < l.n; k++) if (!*l.p[k].text || !l.p[k].at.is || !isfinite(l.p[k].worth)) SAY("a finding with no words, place or number\n");
        for (int k = 0; k < GLANCE_KINDS; k++) if (!isfinite(is[k].is)) SAY("%s is no number\n", glance_words[k]);
        found += l.n;
        mem_close(&m);
    }
    printf("%d odd ones looked at, %zu things told\n", n, found);
    return 0;
}
static int sheet(void) {
    char top[] = "/tmp/relay-eye-XXXXXX", at[96];
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    Mem m;
    mem_open(&m);
    Star *s = star_open(&m, NULL);
    JsonOut o = json_out(&m, false);
    stuff_doc_put(&o, glance_call(&m, s, top, "a/Thing.v2.glb", thing(&m, 5, true, PLAIN), true, false, 2));
    PUSH(&m, o.to, 0);
    const char *said = (const char *)o.to.p;
    if (!strstr(said, "\"wrong\":\"blank\"") || !strstr(said, "\"path\":\".relay-art/eye/Thing.v2.png\"") || !strstr(said, "told from")) SAY("another answer: %s\n", said);
    snprintf(at, sizeof at, "%s/.relay-art/eye/Thing.v2.png", top);
    if (access(at, R_OK)) SAY("no picture at %s\n", at);
    unlink(at);
    o = json_out(&m, false);
    stuff_doc_put(&o, glance_call(&m, s, top, "b.glb", thing(&m, 1, false, WORKED), false, false, 2));
    PUSH(&m, o.to, 0);
    said = (const char *)o.to.p;
    if (!strstr(said, "nothing stands out") || strstr(said, "path") || strstr(said, "numbers")) SAY("something is said of nothing: %s\n", said);
    snprintf(at, sizeof at, "%s/.relay-art/eye", top); rmdir(at);
    snprintf(at, sizeof at, "%s/.relay-art", top); rmdir(at);
    rmdir(top);
    mem_close(&m);
    printf("a sheet where there is something, and words alone where there is nothing\n");
    return 0;
}
/// A head and two balls before it. `is`: 0 paint alone, 1 a clear ball over each, 2 smooth, 3 no pupil, 4 one alone, 5 called buttons, 6 without a name, 7 a cornea that is not clear, 8 three without a name: beads, 9 the skin of the head between a clear ball and its eye,
/// 10 a line of tears that lies half in the skin, 11 as 9 and the wall looks the other way: the front lies in flesh.
static const BodyOf *staring(Mem *m, int is) {
    enum { ROUND = 32, HIGH = 16 };
    static const char *const OF[3] = {"Skin", "Eye", "Cornea"}, *const SEWN[3] = {"Skin", "Button", "Cornea"}, *const NONE[3] = {"Skin", "Mat_4", "Mat_5"};
    const bool away = is == 11;
    if (away) is = 9;
    const char *const *names = is == 5 ? SEWN : is == 6 || is == 8 ? NONE : OF;
    Heap h = {.m = m};
    for (int b = 0; b < 6; b++) {
        // 9: the eyes lie deeper, and the head goes through them behind their clear skin.
        const float r = !b ? is == 9 ? .1145f : .1f : is == 9 && b > 2 ? .015f : b < 3 || b == 5 ? .012f : .0125f;
        const V3 mid = !b ? v3(0.f, 0.f, 0.f) : b == 5 ? v3(0.f, -.075f, .08f) : v3(b % 2 ? .03f : -.03f, -.095f, .02f);
        if ((is == 4 && b % 2) || (b == 5 ? is != 8 : b > 2 && is != 1 && is != 7 && is < 9)) continue;
        // Its pole looks ahead, where the middle of the picture is.
        for (int i = 0; i < HIGH; i++) for (int k = 0; k < ROUND; k++) {
            V3 p[4], w[4];
            V2 uv[4];
            for (int c = 0; c < 4; c++) {
                const float a = (float)(i + (c == 1 || c == 2)) / (float)HIGH * 3.14159265f, t = (float)(k + (c > 1)) / (float)ROUND * 6.28318531f, far = a / 3.14159265f * .49f;
                w[c] = v3(sinf(a) * cosf(t), -cosf(a), sinf(a) * sinf(t));
                p[c] = add(mid, mul(w[c], r));
                uv[c] = (V2){{.5f + far * cosf(t), .5f + far * sinf(t)}};
            }
            if (away && !b) { const V3 x = p[0]; p[0] = p[3]; p[3] = x; const V3 y = p[1]; p[1] = p[2]; p[2] = y; }
            if (i) side(&h, (V3[3]){p[0], p[1], p[3]}, (V2[3]){uv[0], uv[1], uv[3]}, (V3[3]){w[0], w[1], w[3]}, 3, !b ? 0 : b < 3 || b == 5 ? 1 : 2);
            if (i < HIGH - 1) side(&h, (V3[3]){p[1], p[2], p[3]}, (V2[3]){uv[1], uv[2], uv[3]}, (V3[3]){w[1], w[2], w[3]}, 3, !b ? 0 : b < 3 || b == 5 ? 1 : 2);
        }
    }
    // Before each eye a strip of what the clear ball is of, and a lid's edge close behind it.
    for (int k = 0; k < (is == 10 ? 80 : 0); k++) {
        const float mid = k < 40 ? .03f : -.03f, x = mid + .0008f * (float)(k % 20 - 10), to = mid + .0008f * (float)(k % 20 - 9), y = k % 40 < 20 ? -.1085f : -.108f, z = .014f;
        const V3 p[4] = {v3(x, y, z), v3(to, y, z), v3(to, y, z + .001f), v3(x, y, z + .001f)};
        const V2 none[4] = {{{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}};
        side(&h, p, none, NULL, 4, k % 40 < 20 ? 2 : 0);
    }
    LIST(Mesh, Shapes);
    LIST(Picture, Pictures);
    LIST(BodyOf, Bodies);
    Shapes room = {0};
    Pictures pics = {0};
    Bodies out = {0};
    PUSH(m, room, mesh_of_tris(m, h.at, h.tris));
    mesh_set(m, room.p, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = h.way});
    mesh_set(m, room.p, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = h.uv});
    mesh_set(m, room.p, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    mesh_set(m, room.p, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    PUSH(m, out, review_asset(m, is == 5 ? "SM_Bear" : "SM_Head", room.p, names, 3, NULL, (Text){"", 0}));
    Rgbas px = {0};
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        const float q = hypotf((float)x - 255.5f, (float)y - 255.5f) / (float)SIDE;
        PUSH(m, px, q < .045f && is != 3 ? ((Rgba){{6, 6, 6, 255}}) : q < .12f ? ((Rgba){{110, 140, 90, 255}}) : ((Rgba){{225, 215, 205, 255}}));
    }
    PUSH(m, pics, ((Picture){.wide = SIDE, .high = SIDE, .px = px.p}));
    for (int k = 0; k < 3; k++) {
        Material x = material_plain();
        x.name = names[k];
        x.rough = k == 1 && is == 2 ? .05f : k == 2 ? 0.f : .45f;
        if (k == 1) { x.color = v3(1.f, 1.f, 1.f); x.color_map = material_laid(&pics.p[0], 1.f); }
        if (k == 2 && is != 7) { x.glass = 1.f; x.ior = 1.34f; }
        material_ready(m, &x, 1);
        PUSH(m, out.p->looks, x);
    }
    return out.p;
}
static int eyes(void) {
    static const char *const SAYS[12] = {"one painted ball: no clear layer over it, roughness 0.45", NULL, NULL, NULL, NULL, NULL, "one painted ball", "no light goes through Cornea", NULL, "Skin goes through the eye between Cornea and its iris", NULL, NULL};
    for (int i = 0; i < 12; i++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        const Fault *f = NULL;
        mem_open(&m);
        // One alone goes by its name as well as two; without one it is a ball with a spot.
        const Faults l = glance_look(&m, staring(&m, i), 2, is);
        for (size_t k = 0; k < l.n; k++) if (!strcmp(l.p[k].check, glance_words[GLANCE_EYES])) f = &l.p[k];
        const char *want = i == 4 ? SAYS[0] : SAYS[i];
        if (!want != !f) SAY("eyes %d: %s\n", i, f ? f->text : "nothing is told");
        if (f && !strstr(f->text, want)) SAY("eyes %d: it says %s\n", i, f->text);
        if (f && (fabsf(f->way[0]) > (i == 9 ? 30.f : 2.f) || fabsf(f->way[1]) > (i == 9 ? 30.f : 2.f) || !(f->at.at.c[1] < -.1f))) SAY("eyes %d: it is seen from %.1f, %.1f at %.3f\n", i, (double)f->way[0], (double)f->way[1], (double)f->at.at.c[1]);
        mem_close(&m);
    }
    printf("painted eyes are told, and none that is well\n");
    return 0;
}
static bool is_face(V3 a, V3 b, V3 c) { return len(cross(sub(b, a), sub(c, a))) > 1e-12f; }
/// A ball of skin and a claw upright on it. `is`: 0 only put in, 1 a fold of skin round it, 2 called a rivet, 3 the ball of steel, 4 its root out of the skin on one side, 5 short and wide: a scale, 6 a whisker of the same horn, 7 bent over, with a keel on its back, only put in.
static const BodyOf *clawed(Mem *m, int is) {
    enum { ROUND = 48, RINGS = 60 };
    const int UPS = is == 7 ? 28 : 14;
    static const char *const NAMES[8][2] = {{"Skin", "Horn"}, {"Skin", "Horn"}, {"Skin", "Rivet"}, {"Steel", "Horn"}, {"Skin", "Horn"}, {"Skin", "Horn"}, {"Skin", "Horn"}, {"Skin", "Horn"}};
    const float r = is == 6 ? .0006f : .008f, high = is == 5 ? .01f : .05f, root = is == 4 ? .0985f : .09f;
    Heap h = {.m = m};
    const V2 none[4] = {{{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}};
    for (int b = 0; b < 2; b++) for (int i = 0; i < (b ? UPS : RINGS); i++) for (int k = 0; k < ROUND; k++) {
        V3 p[4];
        for (int c = 0; c < 4; c++) {
            const float q = (float)(i + (c == 1 || c == 2)) / (float)(b ? UPS : RINGS), t = (float)((k + (c > 1)) % ROUND) / (float)ROUND * 6.28318531f;
            // The ball's rings lie closer at its top, where the claw is; the claw closes at its root and at its point.
            const float a = powf(q, 2.f) * 3.14159265f, w = .1f * a - r, fold = is == 1 ? .0016f * expf(-(w - .001f) * (w - .001f) / 2e-6f) : 0.f;
            const float wide = b ? r * (q < .05f ? 0.f : 1.f - .95f * (q - 1.f / (float)UPS)) : (.1f + fold) * sinf(a), z = b ? root + (q < .05f ? 0.f : (q - 1.f / (float)UPS)) * high * 1.1f : (.1f + fold) * cosf(a);
            if (is == 7 && b) {
                // Bent over till its tip looks down, with a keel all along its back.
                const float turn_ = 2.7f * mostf(0.f, q - .1f), to = 1.f - fabsf(t - 3.14159265f) / .5f, own = q < .01f ? 0.f : .006f * (1.f - .95f * q);
                const V3 mid = v3(.12f * (1.f - cosf(turn_)) / 2.7f, 0.f, .082f + .12f * (leastf(q, .1f) + sinf(turn_) / 2.7f));
                const float x = to > 0.f ? -.8775826f - .27f * to : cosf(t), y = to > 0.f ? .4794255f * (1.f - to) * (t < 3.14159265f ? 1.f : -1.f) : sinf(t);
                p[c] = add(mid, v3(own * x * cosf(turn_), own * y, -own * x * sinf(turn_)));
                continue;
            }
            p[c] = v3(wide * cosf(t), wide * sinf(t), z + (is == 4 && b ? wide * cosf(t) * .35f : 0.f));
        }
        // Outward: rings go down the ball and up the claw.
        if (b) { const V3 x = p[1]; p[1] = p[3]; p[3] = x; }
        if (is_face(p[0], p[1], p[2])) side(&h, (V3[3]){p[0], p[1], p[2]}, none, NULL, 3, (uint32_t)b);
        if (is_face(p[0], p[2], p[3])) side(&h, (V3[3]){p[0], p[2], p[3]}, none, NULL, 3, (uint32_t)b);
    }
    LIST(Mesh, Forms);
    LIST(BodyOf, Whole);
    Forms room = {0};
    Whole out = {0};
    PUSH(m, room, mesh_of_tris(m, h.at, h.tris));
    mesh_set(m, room.p, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    mesh_set(m, room.p, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
    PUSH(m, out, review_asset(m, "SM_Paw", room.p, NAMES[is], 2, NULL, (Text){"", 0}));
    for (int k = 0; k < 2; k++) { Material x = material_plain(); x.name = NAMES[is][k]; x.rough = .5f; material_ready(m, &x, 1); PUSH(m, out.p->looks, x); }
    return out.p;
}
/// Boxes in a row, the first so many of them inside out: one is told of as one, of more how many they are and where.
static int inside_out(void) {
    for (size_t bad = 0; bad < 6; bad++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        const Fault *f = NULL;
        mem_open(&m);
        Heap h = {.m = &m};
        LIST(Mesh, Forms);
        LIST(BodyOf, Whole);
        Forms room = {0};
        Whole out = {0};
        static const char *const NAMES[1] = {"Wood"};
        for (size_t i = 0; i < 6; i++) {
            const size_t from = h.tris.n;
            board(&h, v3(.1f, .1f, .1f), v3(.2f * (float)i, 0.f, .05f), .004f, 0, 0.f, 1);
            for (size_t t = from; i < bad && t < h.tris.n; t++) { const uint32_t v = h.tris.p[t].v[1]; h.tris.p[t].v[1] = h.tris.p[t].v[2]; h.tris.p[t].v[2] = v; }
        }
        PUSH(&m, room, mesh_of_tris(&m, h.at, h.tris));
        mesh_set(&m, room.p, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
        mesh_set(&m, room.p, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = h.mat});
        PUSH(&m, out, review_asset(&m, "SM_Row", room.p, NAMES, 1, NULL, (Text){"", 0}));
        Material x = material_plain();
        x.name = NAMES[0];
        material_ready(&m, &x, 1);
        PUSH(&m, out.p->looks, x);
        PUSH(&m, out.p->more, ((BodyMore){.both = false}));
        const Faults l = glance_look(&m, out.p, 2, is);
        for (size_t k = 0; k < l.n; k++) if (strstr(l.p[k].text, "inside out")) f = &l.p[k];
        static const char *const IS[6][2] = {{NULL, ""}, {"a closed piece of it", ""}, {"2 closed pieces are inside out", ", the other ("}, {"3 closed pieces are inside out", ", the others ("}, {"4 closed pieces", ", the others ("}, {"5 closed pieces", ", the next ("}};
        if (!IS[bad][0] != !f || (f && (!strstr(f->text, IS[bad][0]) || !strstr(f->text, IS[bad][1])))) SAY("%zu inside out: %s\n", bad, f ? f->text : "nothing is told");
        if (f) printf("%s\n", f->text);
        mem_close(&m);
    }
    printf("pieces inside out are counted\n");
    return 0;
}
static int seats(void) {
    static const char *const SAYS[8] = {"1 of 1 pieces of Horn are only put into the skin", NULL, NULL, NULL, "1 of 1 pieces of Horn that grow out of the skin stands out of it", NULL, NULL, "1 of 1 pieces of Horn are only put into the skin"};
    for (int i = 0; i < 8; i++) {
        Mem m;
        GlanceNumber is[GLANCE_KINDS];
        const Fault *f = NULL;
        mem_open(&m);
        const Faults l = glance_look(&m, clawed(&m, i), 2, is);
        for (size_t k = 0; k < l.n; k++) if (!strcmp(l.p[k].check, glance_words[GLANCE_SEAT])) f = &l.p[k];
        if (!SAYS[i] != !f || (f && !strstr(f->text, SAYS[i]))) SAY("claw %d: %s; the measure is %.3f\n", i, f ? f->text : "nothing is told", (double)is[GLANCE_SEAT].is);
        if (f) printf("%s\n", f->text);
        mem_close(&m);
    }
    printf("a claw without a seat is told, and none that has one\n");
    return 0;
}
static void *racer(void *of) { *(int *)of = told(6, 7); return NULL; }
int main(int n, char **v) {
    const char *is = n > 1 ? v[1] : "";
    if (!strcmp(is, "told") && n > 3) return told(atoi(v[2]), atoi(v[3]));
    if (!strcmp(is, "still")) return still();
    if (!strcmp(is, "through")) return through();
    if (!strcmp(is, "eyes")) return eyes();
    if (!strcmp(is, "seats")) return seats();
    if (!strcmp(is, "turned")) return inside_out();
    if (!strcmp(is, "odd") && n > 2) return odd(atoi(v[2]));
    if (!strcmp(is, "sheet")) return sheet();
    if (!strcmp(is, "race")) {
        pthread_t t[2];
        int end[2] = {1, 1};
        for (int i = 0; i < 2; i++) if (pthread_create(&t[i], NULL, racer, &end[i])) SAY("no thread to be had\n");
        for (int i = 0; i < 2; i++) pthread_join(t[i], NULL);
        return end[0] | end[1];
    }
    printf("see the head of test.c\n");
    return 2;
}
