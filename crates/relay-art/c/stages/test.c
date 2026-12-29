// The states of a thing by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test kinds <n>    n things of boxes and barrels in every kind and step: the last step the same on one thread and on four, every piece closed where the whole was,
//                     none lost in the ground or far off, less that stands after each step, and what moves ends where the state lies
//   test odd <n>      n meshes no recipe would make (open, crossed, flat, a point, kilometres off): a state with places that are numbers, or a reason
//   test kept <n>     n threads at once that want states of five things, more than are kept: each has what it has alone
//   test scene        the scene for Godot names each state once
// run: kinds 1
// run: odd 40
// run: scene
// run: kept 4
// threads: kinds 1
// threads: kept 6
#include "stages/in.h"
#include "file/bytes.h"
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

// Of said.h, whose recipe has names of its own for what the solids call the same.
StagesWhy stages_worked(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves);
Bytes stages_scene(Mem *m, const char *name, const char *const *of, size_t n);

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double span(uint32_t *s, double lo, double hi) { return lo + (hi - lo) * (double)(next(s) % 10000) / 9999.; }

// ---- things
typedef struct { Mesh mesh; Ids part, mat; V2s uv; V3s normal; } Thing;
static void face(Mem *m, Thing *t, uint32_t a, uint32_t b, uint32_t c, uint32_t part) {
    const uint32_t p[3] = {a, b, c};
    if (!t->mesh.from.n) PUSH(m, t->mesh.from, 0);
    const V3 *at = t->mesh.at.p;
    const V3 n = unit(cross(sub(at[b], at[a]), sub(at[c], at[a])));
    for (int k = 0; k < 3; k++) { PUSH(m, t->mesh.corners, p[k]); PUSH(m, t->uv, ((V2){{at[p[k]].c[0], at[p[k]].c[2]}})); PUSH(m, t->normal, n); }
    PUSH(m, t->mesh.from, (uint32_t)t->mesh.corners.n);
    PUSH(m, t->part, part);
    PUSH(m, t->mat, part);
}
/// A box, or with more `sides` a barrel.
static void put(Mem *m, Thing *t, V3 lo, V3 hi, uint32_t sides, uint32_t part) {
    const uint32_t from = (uint32_t)t->mesh.at.n;
    const V3 mid = lerp(lo, hi, 0.5f), half = mul(sub(hi, lo), 0.5f);
    for (uint32_t k = 0; k < 2; k++) for (uint32_t i = 0; i < sides; i++) {
        static const float X[4] = {-1.f, 1.f, 1.f, -1.f}, Y[4] = {-1.f, -1.f, 1.f, 1.f};
        const float a = (float)i / (float)sides * 6.2831853f;
        PUSH(m, t->mesh.at, v3(mid.c[0] + half.c[0] * (sides == 4 ? X[i] : cosf(a)), mid.c[1] + half.c[1] * (sides == 4 ? Y[i] : sinf(a)), k ? hi.c[2] : lo.c[2]));
    }
    for (uint32_t i = 0; i < sides; i++) {
        const uint32_t a = from + i, b = from + (i + 1) % sides, c = b + sides, d = a + sides;
        face(m, t, a, b, c, part);
        face(m, t, a, c, d, part);
        if (i > 1) { face(m, t, from, from + i, from + i - 1, part); face(m, t, from + sides, from + sides + i - 1, from + sides + i, part); }
    }
}
static void done(Mem *m, Thing *t) {
    set_u32(m, &t->mesh, "mat", BY_FACE, t->mat);
    set_u32(m, &t->mesh, "part", BY_FACE, t->part);
    set_v2(m, &t->mesh, "uv", BY_CORNER, t->uv);
    set_v3(m, &t->mesh, "normal", BY_CORNER, t->normal);
}
static const char *const OF[] = {"Brick", "Oak", "Glass", "Steel", "Cloth", "Stone", "Lid", "Grain"};
enum { STUFFS = 8, SLOTS = STUFFS + 2 };
static const char *const SLOT[SLOTS] = {"Brick", "Oak", "Glass", "Steel", "Cloth", "Stone", "Lid", "Grain", "Broken_Wood", "Snow"};
static StagesOf of_(Mem *m, const Mesh *whole, unsigned threads) {
    StagesOf o = {.whole = whole, .mats = {SLOT, SLOTS}, .parts = {OF, STUFFS}, .more = 9, .threads = threads};
    for (uint32_t i = 0; i < STUFFS; i++) { PUSH(m, o.inner, i == 1 || i == 6 ? 8 : UINT32_MAX); PUSH(m, o.what, i > 5); }
    return o;
}
static StagesHow how_(StagesKind kind, uint32_t step, uint64_t seed, V3 at) {
    static const uint32_t MANY[STAGES_KINDS] = {3, 4, 2, 2, 2, 1, 2};
    return (StagesHow){.kind = kind, .step = step, .steps = MANY[kind], .seed = seed, .much = 1., .rubble = 1., .at = wide(at), .axis = d3(1., 0., 0.), .turn = -100., .slide = d3(0., 0., 0.)};
}

// ---- what a state has to be
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static uint64_t told(const Mesh *o) { return hashed(hashed(1469598103u, o->at.p, o->at.n * sizeof *o->at.p), o->corners.p, o->corners.n * sizeof *o->corners.p); }
static bool numbers(const Mesh *o) {
    for (size_t i = 0; i < o->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(o->at.p[i].c[k])) return false;
    for (size_t i = 0; i < o->corners.n; i++) if (o->corners.p[i] >= o->at.n) return false;
    const Ids *mat = u32s(o, "mat");
    for (size_t f = 0; mat && f < mat->n; f++) if (mat->p[f] >= SLOTS) return false;
    return true;
}
/// Edges that have not as many faces one way as the other.
static size_t open_edges(Mem *m, const Mesh *of) {
    const Mesh o = mesh_weld(m, of, 1e-6f, 1);
    Seen seen;
    LIST(int, Ints);
    Ints sum = {0};
    size_t n = 0;
    seen_open(&seen, m, o.corners.n);
    for (size_t f = 0; f < faces_of(&o); f++) for (size_t k = 0; k < 3; k++) {
        const uint32_t a = AT(o.corners, f * 3 + k), b = AT(o.corners, f * 3 + (k + 1) % 3);
        if (a == b) continue;
        uint32_t *p = solid_seen(&seen, a < b ? two(a, b) : two(b, a));
        if (*p == UINT32_MAX) { *p = (uint32_t)sum.n; PUSH(m, sum, 0); }
        sum.p[*p] += a < b ? 1 : -1;
    }
    for (size_t i = 0; i < sum.n; i++) n += sum.p[i] != 0;
    return n;
}
static double volume(const Mesh *o) { double v = 0.; for (size_t f = 0; f < faces_of(o); f++) { const Tri3 t = tri3_at(o, f); v += ddot(wide(t.p[0]), dcross(wide(t.p[1]), wide(t.p[2]))) / 6.; } return v; }

static void kinds(uint32_t n) {
    size_t states = 0, pieces = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem own;
        mem_open(&own);
        uint32_t s = i * 77 + 5;
        Thing t = {0};
        const double w = span(&s, 0.6, 3.), d = span(&s, 0.5, 2.), h = span(&s, 0.6, 2.5);
#define BOX_(x0, y0, z0, x1, y1, z1, sides, part) put(&own, &t, v3((float)(x0), (float)(y0), (float)(z0)), v3((float)(x1), (float)(y1), (float)(z1)), sides, part)
        BOX_(-w, -d, 0., -w + .15, d, h, 4, i % 2 ? 5 : 0);
        BOX_(-w + .2, d - .15, 0., w, d, h, 4, 0);
        for (int k = 0; k < 4; k++) BOX_(-w, -d + .3 * k, h + .01, w, -d + .25 + .3 * k, h + .05, 4, 1);
        BOX_(0., -d, .1, .5, -d + .01, .7, 4, 2);
        BOX_(w * .3, -d * .5, 0., w * .3 + .4, -d * .5 + .4, .6, 12, 3);
        BOX_(-.2, -.2, 0., .2, .2, .2, 4, 4);
        BOX_(-.6, -.2, h + .1, -.2, .2, h + .15, 4, 6);
        BOX_(-.55, -.15, .3, -.25, .15, .5, 6, 7);
#undef BOX_
        done(&own, &t);
        const double all = volume(&t.mesh);
        for (int kind = 0; kind < STAGES_KINDS; kind++) {
            double was = kind == STAGES_BUILD ? -1e-6 : all * 1.0001;
            const uint32_t steps = how_((StagesKind)kind, 1, 0, v3(0.f, 0.f, 0.f)).steps;
            for (uint32_t step = 1; step <= steps; step++) {
                Mem m;
                uint64_t before = 0;
                mem_open(&m);
                for (unsigned threads = 1; threads < (step == steps ? 5 : 2); threads += 3) {
                    const StagesOf of = of_(&m, &t.mesh, threads);
                    const StagesHow how = how_((StagesKind)kind, step, i + 1, v3((float)w, (float)-d, (float)h));
                    StagesBits bits;
                    StagesMoves moves;
                    const StagesWhy why = stages_worked(&m, &of, &how, &bits, &moves);
                    if (why) SAY("thing %u, %s %u: %s\n", i, stages_words[kind].name, step, why);
                    const Mesh o = stages_seen(&m, &of, &how, &bits, &moves);
                    Box3 box;
                    if (!numbers(&o) || !mesh_box(&o, &box)) SAY("thing %u, %s %u: places that are none\n", i, stages_words[kind].name, step);
                    const double size = bits.size;
                    if ((kind != STAGES_OPEN && box.lo.c[2] < -0.12f * (float)size) || len(sub(box.hi, box.lo)) > 6.f * (float)size) SAY("thing %u, %s %u: from %g %g %g to %g %g %g\n", i, stages_words[kind].name, step, (double)box.lo.c[0], (double)box.lo.c[1], (double)box.lo.c[2], (double)box.hi.c[0], (double)box.hi.c[1], (double)box.hi.c[2]);
                    const uint64_t now = told(&o);
                    if (threads > 1 && now != before) SAY("thing %u, %s %u: another on %u threads\n", i, stages_words[kind].name, step, threads);
                    before = now;
                    if (threads > 1) continue;
                    states++;
                    if (kind == STAGES_DAMAGE || kind == STAGES_BUILD) {
                        const Mesh *still = &bits.still[step];
                        if (faces_of(still) && open_edges(&m, still)) SAY("thing %u, %s %u: what stands is open at %zu edges\n", i, stages_words[kind].name, step, open_edges(&m, still));
                        for (size_t k = 0; k < bits.all.n; k++) if (faces_of(&bits.all.p[k].mesh) && !bits.all.p[k].dust && open_edges(&m, &bits.all.p[k].mesh)) SAY("thing %u, %s %u: piece %zu is open\n", i, stages_words[kind].name, step, k);
                        const double left = volume(still);
                        if (kind == STAGES_DAMAGE ? left > was * 1.0001 : left < was - 1e-6) SAY("thing %u, %s %u: %g m3 stand after %g\n", i, stages_words[kind].name, step, left, was);
                        was = left;
                        pieces += bits.all.n;
                    }
                    for (size_t k = 0; k < moves.poses.n; k++) for (int c = 0; c < 3; c++) if (!isfinite(moves.poses.p[k].x.c[c])) SAY("a pose that is none\n");
                    if (moves.poses.n != moves.frames * moves.bits || (stages_words[kind].moves && step == steps && SPOT(moves.ends, step) >= moves.frames)) SAY("thing %u, %s: %zu frames, and it ends at %zu\n", i, stages_words[kind].name, moves.frames, moves.ends[step]);
                }
                mem_close(&m);
            }
        }
        mem_close(&own);
    }
    printf("%zu states of %u things, %zu pieces\n", states, n, pieces);
}
static void odd(uint32_t n) {
    size_t good = 0, no = 0;
    for (uint32_t i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        uint32_t s = i * 131 + 9;
        Thing t = {0};
        const uint32_t many = 1 + next(&s) % 5, wrong = next(&s) % 6;
        const double far = wrong == 1 ? 9000. : 0., scale = wrong == 2 ? 1e-4 : wrong == 3 ? 400. : 1.;
        for (uint32_t k = 0; k < many; k++) {
            const double x = span(&s, -1., 1.), y = span(&s, -1., 1.), z = span(&s, 0., 1.), a = span(&s, 0.01, 1.), b = span(&s, 0.01, 1.), c = wrong == 4 ? 0. : span(&s, 0.01, 1.);
            const uint32_t sides = 4 + next(&s) % 5, part = next(&s) % STUFFS;
            put(&m, &t, v3((float)(x * scale + far), (float)(y * scale), (float)(z * scale)), v3((float)((x + a) * scale + far), (float)((y + b) * scale), (float)((z + c) * scale)), sides, part);
        }
        // Some faces less, or some turned over.
        Mesh all = t.mesh;
        if (wrong == 5 || wrong == 0) {
            Thing less = {.mesh = {.at = all.at}};
            const uint32_t every = 2 + next(&s) % 5;
            for (uint32_t f = 0; f < faces_of(&all); f++) { const uint32_t *c = &all.corners.p[f * 3], p = t.part.p[f]; if (f % every) face(&m, &less, c[0], c[1], c[2], p); else if (wrong) face(&m, &less, c[0], c[2], c[1], p); }
            t = less;
        }
        done(&m, &t);
        const StagesKind kind = (StagesKind)(i % STAGES_KINDS);
        StagesHow how = how_(kind, 1, i, v3((float)far, 0.f, 1.f));
        how.step = 1 + next(&s) % how.steps;
        how.much = span(&s, 0.1, 4.);
        how.rubble = span(&s, 0., 4.);
        const StagesOf of = of_(&m, &t.mesh, 2);
        StagesBits bits;
        StagesMoves moves;
        const StagesWhy why = stages_worked(&m, &of, &how, &bits, &moves);
        if (why) { if (!*why) SAY("refused without a reason\n"); no++; }
        else { const Mesh o = stages_seen(&m, &of, &how, &bits, &moves); if (!numbers(&o)) SAY("mesh %u, %s: places that are none\n", i, stages_words[kind].name); good++; }
        mem_close(&m);
    }
    printf("%zu states of odd meshes, %zu refused\n", good, no);
}
/// Boards one on the other, higher or lower: quickly broken.
static uint64_t small(uint32_t which, uint32_t step) {
    Mem m;
    mem_open(&m);
    Thing t = {0};
    const float h = 0.3f + 0.05f * (float)which;
    for (int i = 0; i < 4; i++) put(&m, &t, v3(-.3f, -.05f, h * (float)i / 4.f), v3(.3f, .05f, h * ((float)i + .9f) / 4.f), 4, 1);
    put(&m, &t, v3(-.4f, -.1f, h), v3(.4f, .1f, h + .03f), 4, 1);
    done(&m, &t);
    const StagesOf of = of_(&m, &t.mesh, 2);
    const StagesHow how = how_(STAGES_DAMAGE, step, 3, v3(.3f, 0.f, h));
    StagesBits bits;
    StagesMoves moves;
    if (stages_worked(&m, &of, &how, &bits, &moves)) SAY("boards are refused\n");
    const Mesh o = stages_seen(&m, &of, &how, &bits, &moves);
    const uint64_t is = told(&o);
    mem_close(&m);
    return is;
}
enum { PILES = 5 };
static uint64_t alone_[PILES][3];
static void *asks(void *of) {
    uint32_t s = *(const uint32_t *)of;
    for (int i = 0; i < 12; i++) { const uint32_t w = next(&s) % PILES, k = next(&s) % 3; if (small(w, k + 1) != alone_[w][k]) SAY("pile %u, step %u, is another beside others\n", w, k + 1); }
    return NULL;
}
static void kept(uint32_t n) {
    pthread_t t[16];
    uint32_t seed[16];
    if (n > 16) n = 16;
    for (uint32_t w = 0; w < PILES; w++) for (uint32_t k = 0; k < 3; k++) alone_[w][k] = small(w, k + 1);
    for (uint32_t i = 0; i < n; i++) { seed[i] = i * 77 + 1; if (pthread_create(&t[i], NULL, asks, &seed[i])) SAY("no thread\n"); }
    for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    printf("%u threads had what each has alone\n", n);
}
static void scene(void) {
    static const char *const ALL[] = {"SM_A", "SM_A_Hurt", "SM_A_Broken"};
    Mem m;
    mem_open(&m);
    Bytes b = stages_scene(&m, "SM_A_damage", ALL, 3);
    PUSH(&m, b, 0);
    for (int i = 0; i < 3; i++) {
        char say[64];
        snprintf(say, sizeof say, "path=\"%s.glb\"", ALL[i]);
        const char *at = strstr((const char *)b.p, say);
        if (!at || strstr(at + 1, say)) SAY("%s is not there once\n%s\n", ALL[i], (const char *)b.p);
    }
    size_t quotes = 0;
    for (size_t i = 0; i < b.n; i++) quotes += b.p[i] == '"' && b.p[i - 1] != '\\';
    if (quotes % 2) SAY("a quote is left open\n%s\n", (const char *)b.p);
    mem_close(&m);
    puts("the scene names each state once");
}
int main(int argc, char **argv) {
    const uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 1;
    if (argc > 1 && !strcmp(argv[1], "kinds")) kinds(n);
    else if (argc > 1 && !strcmp(argv[1], "odd")) odd(n);
    else if (argc > 1 && !strcmp(argv[1], "kept")) kept(n);
    else if (argc > 1 && !strcmp(argv[1], "scene")) scene();
    else return 2;
    return 0;
}
