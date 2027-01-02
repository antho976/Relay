// The door by itself for the checkers (check.sh): arrays in, a job, arrays back. That the whole call answers over its socket: cloud/80, and by hand.
//   test jobs            every job on two balls: what comes back is what was asked, the same on one thread and on four
//   test wrong           arrays that cannot be: refused with the row and the number
//   test boned           bones, a clip and a shape into a file, and colours by place through a cut
//   test told            what a bake and an unwrap say is wrong: of each fault its line, of a sound one nothing
//   test drawn           a ball drawn to the outline of an egg on a photograph whose camera is kept, on one thread and on four; a photograph of something else is left out
//   test coated          a coat of two hues has both where they were said; one of too few triangles says so, a sound one nothing
//   test furred          a ball in fur, thinned for far away: its skin is closed, its fur whole strips
//   test whiskers        a ball with sticks and blades thinner than a pixel on it: far off they are as long, of a few triangles each, and enough of them
//   test sunken          a lid under a coat: said when nothing of it is seen, and only then
//   test sheets          a sheet cut to a leaf with a hole: its edges lie along its lines, and stay there in fewer triangles; what cannot be is refused
//   test facing          a band over a sheet on a body lies alike whichever way that sheet looks; one that floats is said to, one that lies is not
//   test spoilt <n>      n asks with bytes and numbers of their arrays spoilt: refused with a reason or done, and no memory touched but their own
//   test race <n>        n threads, each with all of it
// run: jobs
// run: wrong
// run: boned
// run: told
// run: drawn
// run: coated
// run: furred
// run: whiskers
// run: sunken
// run: sheets
// run: facing
// run: spoilt 120
// threads: race 3
// threads: coated
// threads: whiskers
// threads: sunken
// threads: facing
#define _GNU_SOURCE
#include "door/door.h"
#include "make/make.h"
#include "photo/in.h"
#include "review/see.h"
#include <sys/stat.h>
#include <unistd.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define SAY(...) do { printf(__VA_ARGS__); puts(""); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

enum { ROUND = 24, HIGH = 12 };
/// How long the hair of a ball is, of its radius: low on it, and on the rest.
static float LONG_[2] = {.16f, .16f};
/// A ball of `r` at `at` with a flower's edge, its points shared; uv by corner and colours by point.
static V3 plus(V3 a, V3 b) { return v3(a.c[0] + b.c[0], a.c[1] + b.c[1], a.c[2] + b.c[2]); }
LIST(uint8_t, Shades);
typedef struct { Mem *m; V3s v; Tris f; V2s uv; Shades c, tip; Floats length; ImportArrays all; } Ball;
static void lay(Ball *b, const char *name, const void *p, size_t rows, size_t deep, size_t each, char kind, size_t size) {
    ImportArray a = {.p = p, .rows = rows, .deep = deep, .each = each, .kind = kind, .size = size};
    snprintf(a.name, sizeof a.name, "%s", name);
    PUSH(b->m, b->all, a);
}
static Ball ball(Mem *m, float r, V3 at) {
    Ball b = {.m = m};
    for (int i = 1; i < HIGH; i++) for (int j = 0; j < ROUND; j++) {
        const float a = 6.2831853f * (float)j / (float)ROUND, t = 3.1415927f * (float)i / (float)HIGH, w = r * (1.f + .08f * cosf(6.f * a) * sinf(t));
        PUSH(m, b.v, plus(v3(w * sinf(t) * cosf(a), w * sinf(t) * sinf(a), w * cosf(t)), at));
    }
    const uint32_t top = (uint32_t)b.v.n, end = top + 1, last = (HIGH - 2) * ROUND;
    PUSH(m, b.v, plus(v3(0.f, 0.f, r), at)); PUSH(m, b.v, plus(v3(0.f, 0.f, -r), at));
    for (uint32_t j = 0; j < ROUND; j++) {
        const uint32_t k = (j + 1) % ROUND;
        PUSH(m, b.f, ((Tri){{top, j, k}})); PUSH(m, b.f, ((Tri){{end, last + k, last + j}}));
        for (uint32_t i = 0; i < HIGH - 2; i++) { const uint32_t p = i * ROUND; PUSH(m, b.f, ((Tri){{p + j, p + ROUND + j, p + ROUND + k}})); PUSH(m, b.f, ((Tri){{p + j, p + ROUND + k, p + k}})); }
    }
    for (size_t i = 0; i < b.f.n; i++) for (size_t k = 0; k < 3; k++) { const float x = (float)(i % 24), y = (float)(i / 24); PUSH(m, b.uv, ((V2){{(x + .1f + (k == 1 ? .8f : 0.f)) / 24.f, (y + .1f + (k == 2 ? .8f : 0.f)) / 24.f}})); }
    for (size_t i = 0; i < b.v.n * 3; i++) PUSH(m, b.c, (uint8_t)(i * 7));
    // The numbers of a coat: blue above, orange below.
    for (size_t i = 0; i < b.v.n; i++) { static const uint8_t HUE[2][3] = {{230, 120, 30}, {40, 70, 220}}; PUSH(m, b.length, LONG_[AT(b.v, i).c[2] > at.c[2] - .4f * r] * r); for (int k = 0; k < 3; k++) PUSH(m, b.tip, HUE[AT(b.v, i).c[2] > at.c[2]][k]); }
    lay(&b, "v", b.v.p, b.v.n, 1, 3, 'f', 4);
    lay(&b, "length", b.length.p, b.v.n, 1, 1, 'f', 4);
    lay(&b, "tip", b.tip.p, b.v.n, 1, 3, 'u', 1);
    lay(&b, "f", b.f.p, b.f.n, 1, 3, 'u', 4);
    lay(&b, "uv", b.uv.p, b.f.n, 3, 2, 'f', 4);
    lay(&b, "c", b.c.p, b.v.n, 1, 3, 'u', 1);
    return b;
}
/// What is said of each two of n parts: how round their joint is.
static Ball both(Mem *m, uint32_t n) {
    Ball b = {.m = m};
    Floats r = {0};
    SIZED(m, r, n * n);
    for (uint32_t i = 0; i < n * n; i++) r.p[i] = .04f;
    lay(&b, "r", r.p, n, 1, n, 'f', 4);
    return b;
}
/// It hangs on two bones, the more on the second the higher it is; `poses`: the second goes up and turns, three times. `odd` is what one point says of its bone.
static void hang(Ball *b, bool poses, uint32_t odd) {
    Ids j = {0};
    Floats w = {0}, at = {0};
    for (size_t i = 0; i < b->v.n; i++) { const float up = leastf(mostf(b->v.p[i].c[2] * 2.f + .5f, 0.f), 1.f); for (uint32_t k = 0; k < 4; k++) { PUSH(b->m, j, k == 1); PUSH(b->m, w, k ? k == 1 ? up : 0.f : 1.f - up); } }
    j.p[8] = odd;
    for (int i = 0; i < 6; i++) { const float a = i & 1 ? (float)i * .1f : 0.f, c = cosf(a), s = sinf(a); const float m[12] = {c, -s, 0.f, 0.f, s, c, 0.f, 0.f, 0.f, 0.f, 1.f, a * .1f}; for (int k = 0; k < 12; k++) PUSH(b->m, at, m[k]); }
    lay(b, "j", j.p, b->v.n, 1, 4, 'u', 4);
    lay(b, "w", w.p, b->v.n, 1, 4, 'f', 4);
    if (poses) lay(b, "poses", at.p, 6, 3, 4, 'f', 4);
}
static ImportArray *of(Ball *b, const char *name) { for (size_t i = 0; i < b->all.n; i++) if (!strcmp(b->all.p[i].name, name)) return &b->all.p[i]; return NULL; }

typedef struct { const char *why; Door d; Bytes out, glb; } Done;
/// One ask: `req` as JSON, `n` files.
/// The edges between what lies above its middle and below, as `cut`.
static void cut_round(Mem *m, Ball *b, Ids *cut) {
    for (size_t i = 0; i < b->f.n; i++) for (size_t k = 0; k < 3; k++) {
        const uint32_t x = AT(b->f, i).v[k], y = AT(b->f, i).v[(k + 1) % 3];
        if (x < y && x < b->v.n && y < b->v.n && fabsf(AT(b->v, x).c[2]) < 1e-5f && fabsf(AT(b->v, y).c[2]) < 1e-5f) { PUSH(m, *cut, x); PUSH(m, *cut, y); }
    }
    lay(b, "cut", cut->p, cut->n / 2, 1, 2, 'u', 4);
}
/// Who asks. Whatever wants to know whether he still waits has to ask with him, and with nothing else of its own.
static struct Waits { uint32_t is; bool gone; _Atomic unsigned times; } WHO = {.is = 0x57414954u};
static bool waits(void *of) { struct Waits *w = of; if (w != &WHO || w->is != 0x57414954u) SAY("whether anybody waits was asked with something else than who asked"); w->times++; return !w->gone; }
static Done asked(Mem *m, MakeTool *t, unsigned threads, const char *req, const Bytes *files, size_t n) {
    static const char *const NAME[] = {"one.npz", "two.npz", "three.npz"};
    JsonWrong w;
    Text job;
    Done o = {0};
    const Tree *q = jot_read(m, jot_t(req), &w);
    if (!q || !jot_word(jot_get(q, "do"), &job)) SAY("%s: %s", req, w.why);
    DoorNames names = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, names, NAME[i]);
    o.d = (Door){.m = m, .req = q, .tool = t, .threads = threads, .say = jot_object(m), .go_on = waits, .of = &WHO};
    o.why = door_do(&o.d, jot_word_of(m, job), &names, files, &o.glb);
    if (o.why && !*o.why) SAY("%s: refused without a reason", req);
    if (!o.why) o.out = o.d.glb.n ? o.d.glb : import_npz_of(m, o.d.out.p, o.d.out.n);
    return o;
}
static const ImportArray *got(const Done *o, const char *name) { for (size_t i = 0; i < o->d.out.n; i++) if (!strcmp(o->d.out.p[i].name, name)) return &o->d.out.p[i]; return NULL; }
/// What came back is a mesh whose triangles have points.
static size_t sound(const Done *o, const char *req) {
    const ImportArray *v = got(o, "v"), *f = got(o, "f");
    if (!v || !f || !v->rows || !f->rows) SAY("%s: no mesh came back", req);
    const uint32_t *c = (const uint32_t *)(const void *)f->p;
    const float *p = (const float *)(const void *)v->p;
    for (size_t i = 0; i < f->rows * 3; i++) if (c[i] >= v->rows) SAY("%s: a corner is no point", req);
    for (size_t i = 0; i < v->rows * 3; i++) if (!isfinite(p[i])) SAY("%s: a point is no number", req);
    return f->rows;
}
/// Each point of what hangs has a place on the body, all of one ball the same where it goes as one.
static void held(const Done *o, const char *req, size_t points, bool whole) {
    const ImportArray *t = got(o, "tri"), *s = got(o, "share");
    size_t other = 0;
    if (t->rows != points || s->rows != points) SAY("%s: %zu places for %zu points", req, t->rows, points);
    for (size_t i = 0; i < points; i++) {
        const double sum = import_at(s, i, 0, 0) + import_at(s, i, 0, 1) + import_at(s, i, 0, 2);
        if (!(fabs(sum - 1.) < 1e-5)) SAY("%s: point %zu has %g of its place", req, i, sum);
        other += import_at(t, i, 0, 0) != import_at(t, 0, 0, 0);
    }
    if (whole ? other != 0 : other < points / 4) SAY("%s: %zu of %zu points elsewhere than the first", req, other, points);
}
typedef struct { const char *req; size_t files; const char *gives[4]; size_t least_, most_; } Asked;
static const Asked JOBS[] = {
    {"{\"do\": \"make\", \"say\": \"a.add(m0.cut(m1), 'Oak')\", \"whence\": true}", 2, {"v", "from", "pfrom", "pshare"}, 200, 1500},
    {"{\"do\": \"make\", \"say\": \"a.add(m0.fewer(tris=100), 'Oak')\"}", 1, {"v", "f", "mat"}, 60, 100},
    {"{\"do\": \"fewer\", \"tris\": 100}", 1, {"v", "f", "from", "pshare"}, 60, 100},
    {"{\"do\": \"fewer\", \"tris\": 90}", 1, {"v", "f", "from", "pshare"}, 60, 90},
    {"{\"do\": \"make\", \"say\": \"a.add(solid.blend([m0, m1], r=.05), 'Oak')\"}", 2, {"v"}, 200, 100000},
    {"{\"do\": \"make\", \"say\": \"a.box((.1, .1, .1), mat='Oak'); a.add(m0, 'Iron')\"}", 1, {"v", "mat"}, 540, 700},
    {"{\"do\": \"unwrap\", \"size\": 256}", 1, {"uv", "piece"}, 0, 0},
    {"{\"do\": \"bake\", \"size\": 64, \"want\": [\"normal\", \"color\", \"height\", \"p\"]}", 2, {"by", "color", "height", "p"}, 0, 0},
    {"{\"do\": \"bake\", \"size\": 48, \"want\": [\"ao\", \"edge=.01\", \"n\", \"p\"]}", 1, {"ao", "edge=.01", "by", "p"}, 0, 0},
    {"{\"do\": \"bake\", \"size\": 48, \"want\": [\"face\", \"mat\", \"thin\", \"cavity\"], \"cage\": 0.1}", 2, {"face", "mat", "thin", "cavity"}, 0, 0},
    {"{\"do\": \"normals\", \"sharp\": 30}", 1, {"n", "t"}, 0, 0},
    {"{\"do\": \"far\", \"tris\": [0.5, 100]}", 1, {"v", "each", "pfrom", "pshare"}, 300, 400},
    {"{\"do\": \"collide\", \"how\": \"convex\", \"pieces\": 4}", 1, {"v", "each"}, 20, 600},
    {"{\"do\": \"collide\", \"how\": \"box\"}", 1, {"v", "each"}, 12, 12},
    {"{\"do\": \"heap\", \"n\": [30], \"sizes\": [[0.1, 0.4]], \"at\": [[0.1, 0.05, null, 0.2, 1.0]], \"core\": true, \"stuff\": \"brick\", \"mats\": [\"A\"]}", 1, {"of", "at", "turn", "seen"}, 0, 0},
    {"{\"do\": \"heap\", \"sizes\": [[1, 1]], \"core\": false}", 1, {"of", "at", "turn", "size"}, 0, 0},
    // Halved by what the test lays into it as its cut.
    {"{\"do\": \"tailored\"}", 1, {"uv", "piece", "pull"}, 0, 0},
    {"{\"do\": \"shown\"}", 2, {"shown"}, 0, 0},
    {"{\"do\": \"hung\"}", 2, {"tri", "share", "far"}, 0, 0},
    {"{\"do\": \"hung\", \"whole\": true, \"strips\": true}", 2, {"tri", "share", "far"}, 0, 0},
    {"{\"do\": \"worn\"}", 2, {"seen", "deep", "by", "when"}, 0, 0},
    {"{\"do\": \"worn\", \"bones\": 2}", 2, {"seen", "deep", "by", "when"}, 0, 0},
    {"{\"do\": \"taut\", \"through\": [[0.3, 0, 0], [0, 0.3, 0], [-0.3, 0, 0], [0, -0.3, 0]], \"closed\": true, \"wide\": 0.06, \"deep\": 0.01}", 1, {"p", "n", "press", "into"}, 0, 0},
    {"{\"do\": \"taut\", \"through\": [[0.3, 0, 0], [-0.3, 0, 0.1]], \"wide\": 0.03}", 2, {"off", "along", "press", "under"}, 0, 0},
    {"{\"do\": \"broken\", \"stuff\": \"brick\", \"along\": [[0.05, 0, -1], [0, 0, 1]], \"bite\": 0.15, \"brick\": [[0.1, 0.05, 0.03]], \"joint\": 0.004, \"slot\": 1}", 1, {"v", "each", "fell", "lump"}, 300, 60000},
    {"{\"do\": \"broken\", \"stuff\": \"stone\", \"at\": [[0, -0.3, 0]], \"bite\": 0.3, \"slot\": 1}", 1, {"v", "each", "fell", "mat"}, 300, 120000},
    {"{\"do\": \"broken\", \"stuff\": \"plaster\", \"much\": 0.3, \"bite\": 0.2, \"out\": [[0, -1, 0]]}", 1, {"v", "each", "fell", "mat"}, 300, 60000},
    {"{\"do\": \"broken\", \"stuff\": \"plaster\", \"much\": 0.3, \"bite\": 0.2, \"out\": [[0, -1, 0]], \"seed\": 3}", 2, {"v", "each", "fell", "mat"}, 0, 60000},
    {"{\"do\": \"coat\", \"tris\": 3000, \"strands\": 6000}", 1, {"v", "uv", "color", "orm"}, 1000, 4500},
    {"{\"do\": \"onebody\", \"names\": [\"trunk\", \"head\"]}", 3, {"uv", "rows", "seam", "joint"}, 300, 9000},
    {"{\"do\": \"grasp\", \"chains\": [{\"at\": [[-0.4, 0, 0.35], [-0.2, 0, 0.36], [0, 0, 0.37], [0.2, 0, 0.38]], \"r\": [0.03, 0.03, 0.02, 0.02], \"hinge\": [[0, 1, 0], [0, 1, 0], [0, 1, 0]], \"lo\": [-60, 0, 0], \"hi\": [90, 90, 90]}, "
     "{\"at\": [[-0.4, 0.05, 0.35], [-0.2, 0.05, 0.36], [0, 0.05, 0.37]], \"r\": [0.03, 0.03, 0.02], \"hinge\": [[0, 1, 0], [0, 1, 0]], \"lo\": [-60, 0], \"hi\": [90, 90], \"swing\": 20, \"over\": true}], \"still\": [{\"at\": [[-0.5, 0, 0.3], [-0.4, 0, 0.35]], \"r\": [0.02, 0.02]}]}", 2, {"p", "off", "turn", "still"}, 0, 0},
};
static void jobs(unsigned most_) {
    MakeTool *t = make_open(&(MakeSet){.threads = most_});
    for (size_t i = 0; i < sizeof JOBS / sizeof *JOBS; i++) {
        Bytes was = {0};
        Mem keep;
        mem_open(&keep);
        for (unsigned threads = 1; threads <= most_; threads += 3) {
            Mem m;
            mem_open(&m);
            Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f)), b = ball(&m, .2f, v3(.25f, 0.f, .05f));
            // What is read into the pictures of the first lies close about it.
            if (strstr(JOBS[i].req, "bake")) b = ball(&m, .31f, v3(0.f, 0.f, 0.f));
            if (strstr(JOBS[i].req, "\"p\"")) { Ball *read_ = JOBS[i].files > 1 ? &b : &a; lay(read_, "by", read_->v.p, read_->v.n, 1, 3, 'f', 4); }
            if (strstr(JOBS[i].req, "heap") || strstr(JOBS[i].req, "broken")) { Ids each = {0}; PUSH(&m, each, (uint32_t)a.v.n); PUSH(&m, each, (uint32_t)a.f.n); lay(&a, "each", each.p, 1, 1, 2, 'u', 4); }
            // Where every triangle lies by itself in the picture no two can become one.
            if (strstr(JOBS[i].req, "fewer") || strstr(JOBS[i].req, "far")) of(&a, "uv")->name[0] = 'x';
            Ids cut = {0};
            if (strstr(JOBS[i].req, "tailored")) cut_round(&m, &a, &cut);
            if (strstr(JOBS[i].req, "\"bones\": 2")) { hang(&a, true, 1); hang(&b, false, 0); }
            const Ball said = both(&m, 2);
            Floats keep_ = {0};
            for (size_t k = 0; k < a.v.n; k++) PUSH(&m, keep_, a.v.p[k].c[2] > .1f ? 6.f : 1.f);
            if (strstr(JOBS[i].req, "\"fewer\"") && JOBS[i].most_ == 100) lay(&a, "keep", keep_.p, keep_.n, 1, 1, 'f', 4);
            const Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, b.all.p, b.all.n), import_npz_of(&m, said.all.p, said.all.n)};
            const Done o = asked(&m, t, threads, JOBS[i].req, files, JOBS[i].files);
            if (o.why) SAY("%s: %s", JOBS[i].req, o.why);
            for (size_t k = 0; k < 4 && JOBS[i].gives[k]; k++) if (!got(&o, JOBS[i].gives[k])) SAY("%s: no `%s` came back", JOBS[i].req, JOBS[i].gives[k]);
            if (JOBS[i].least_) { const size_t n = sound(&o, JOBS[i].req); if (n < JOBS[i].least_ || n > JOBS[i].most_) SAY("%s: %zu triangles", JOBS[i].req, n); }
            // A maker's own numbers, here where each point is, are where the pixels are.
            const ImportArray *by = got(&o, "by"), *p = got(&o, "p");
            for (size_t k = 0; by && p && k < by->rows * by->deep * 3; k++) {
                const double x = import_at(by, k / (by->deep * 3), k / 3 % by->deep, k % 3), y = import_at(p, k / (by->deep * 3), k / 3 % by->deep, k % 3);
                if (!(fabs(x - y) < 1e-4)) { SAY("%s: by[%zu] is %g, and the pixel is at %g", JOBS[i].req, k, x, y); break; }
            }
            if (strstr(JOBS[i].req, "hung")) held(&o, JOBS[i].req, b.v.n, strstr(JOBS[i].req, "whole"));
            if (was.n && (was.n != o.out.n || memcmp(was.p, o.out.p, was.n))) SAY("%s: another answer on %u threads", JOBS[i].req, threads);
            if (!was.n) bytes_put(&keep, &was, o.out.p, o.out.n);
            mem_close(&m);
        }
        mem_close(&keep);
    }
    make_close(t);
}

/// A line that nobody waits for any more is not made, and one after it is.
static void nobody(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (int i = 0; i < 3; i++) {
        Mem m;
        mem_open(&m);
        const Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f));
        const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
        WHO.gone = i == 1;
        WHO.times = 0;
        const Done o = asked(&m, t, 2, "{\"do\": \"make\", \"say\": \"a.add(m0.fewer(tris=100), 'Oak')\"}", &file, 1);
        if (!WHO.times) SAY("nobody asked whether anybody waits");
        if (WHO.gone ? !o.why || !strstr(o.why, "nobody waits") : !!o.why) SAY("nobody, %d: %s", i, o.why ? o.why : "it was made for nobody");
        mem_close(&m);
    }
    make_close(t);
}

static void refused(void) {
    enum { NAN_AT, FAR_CORNER, SHORT_UV, HOLED, INSIDE, NO_F, NO_COLOUR, BAD_BY, KINDS, BODY, BODY_OPEN };
    static const struct { int how; const char *req, *says; } ALL[] = {
        {NAN_AT, "{\"do\": \"normals\"}", "`v`[17, 2] is NaN"}, {FAR_CORNER, "{\"do\": \"far\", \"tris\": [0.5]}", "`f`[40, 1] is 99999"}, {SHORT_UV, "{\"do\": \"bake\"}", "`uv` is (5, 3, 2)"},
        {HOLED, "{\"do\": \"make\", \"say\": \"a.add(m0.cut(m1), 'Oak')\"}", "m0 has 3 edges open"}, {INSIDE, "{\"do\": \"unwrap\"}", "m0 is inside out"}, {NO_F, "{\"do\": \"unwrap\"}", "no array `f`"},
        {KINDS, "{\"do\": \"unwrap\", \"size\": 3}", "size is"}, {KINDS, "{\"do\": \"bake\", \"want\": [\"colour\"]}", "no picture \"colour\""}, {KINDS, "{\"do\": \"make\", \"say\": \"m0.fewr(3)\"}", "no attribute `fewr`"},
        {KINDS, "{\"do\": \"make\", \"say\": \"m0\"}", "gives no solid"}, {KINDS, "{\"do\": \"collide\", \"how\": \"soft\"}", "not \"soft\""}, {KINDS, "{\"do\": \"far\"}", "how many triangles"}, {KINDS, "{\"do\": \"tailored\"}", "does not lie flat"}, {KINDS, "{\"do\": \"taut\"}", "it goes through 0 places"}, {KINDS, "{\"do\": \"taut\", \"through\": [[0, 0, 1], [1, 2]]}", "place 1 of what the strap"}, {KINDS, "{\"do\": \"fold\"}", "not \"fold\""},
        {KINDS, "{\"do\": \"bones\", \"at\": {\"arm\": [1, 2]}}", "arm is a place"},
        {BODY, "{\"do\": \"onebody\", \"detail\": 9}", "detail is"}, {BODY_OPEN, "{\"do\": \"onebody\", \"names\": [\"trunk\", \"head\"]}", "trunk is open"},
        {BODY, "{\"do\": \"turns\"}", "turns wants the array `pose`"},
        {BAD_BY, "{\"do\": \"cracks\"}", "cracks wants the array `at`"}, {KINDS, "{\"do\": \"cracks\"}", "what its layer is in"},
        {KINDS, "{\"do\": \"onebody\"}", "part"}, {KINDS, "{\"do\": \"grasp\"}", "chains is a list"}, {KINDS, "{\"do\": \"cords\"}", "cords takes at (n, 3)"}, {KINDS, "{\"do\": \"grasp\", \"chains\": [{\"at\": [[0, 0, 1], [1, 2]]}]}", "chain 0: at is"},
        {KINDS, "{\"do\": \"grasp\", \"chains\": [{\"at\": [[0, 0, 1], [0, 0, 2]], \"r\": [0.1, 0.1], \"hinge\": [[0, 1, 0]], \"lo\": [5], \"hi\": [-5]}]}", "which is no way"},
        // Said after the trees of the high one were made, these were never given back.
        {BAD_BY, "{\"do\": \"bake\", \"size\": 16, \"want\": [\"p\"]}", "by[2, 1] is no number"},
        {NO_COLOUR, "{\"do\": \"bake\", \"size\": 16, \"want\": [\"normal\", \"color\"]}", "color is read from the colours"},
    };
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f)), b = ball(&m, .2f, v3(.25f, 0.f, .05f));
        if (ALL[i].how == NAN_AT) AT(a.v, 17).c[2] = NAN;
        if (ALL[i].how == FAR_CORNER) AT(a.f, 40).v[1] = 99999;
        if (ALL[i].how == SHORT_UV) of(&a, "uv")->rows = 5;
        if (ALL[i].how == HOLED || ALL[i].how == BODY_OPEN) { of(&a, "f")->rows--; of(&a, "uv")->rows--; }
        if (ALL[i].how == INSIDE) for (size_t k = 0; k < a.f.n; k++) { const uint32_t x = a.f.p[k].v[1]; a.f.p[k].v[1] = a.f.p[k].v[2]; a.f.p[k].v[2] = x; }
        if (ALL[i].how == NO_F) of(&a, "f")->name[0] = 'g';
        if (ALL[i].how == BAD_BY) { b.v.p[2].c[1] = NAN; float *x = memcpy(mem_grow(&m, NULL, &(size_t){0}, b.v.n * 3, sizeof(float)), b.v.p, b.v.n * sizeof(V3)); lay(&b, "by", x, b.v.n, 1, 3, 'f', 4); b.v.p[2].c[1] = .1f; }
        if (ALL[i].how == NO_COLOUR) of(&b, "c")->name[0] = 'x';
        const Ball said = both(&m, 2);
        const Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, b.all.p, b.all.n), import_npz_of(&m, said.all.p, said.all.n)};
        const Done o = asked(&m, t, 2, ALL[i].req, files, ALL[i].how >= BODY ? 3 : ALL[i].how == NO_COLOUR || ALL[i].how == BAD_BY || strstr(ALL[i].req, "m1") ? 2 : 1);
        if (!o.why || !strstr(o.why, ALL[i].says)) SAY("%s: it is to say %s, not: %s", ALL[i].req, ALL[i].says, o.why ? o.why : "nothing");
        mem_close(&m);
    }
    make_close(t);
}

/// What stands on two bones, moved and with a second shape; its picture; and a still one with sockets, a material's words and what it is collided with.
static void boned(unsigned threads) {
    static const char *const STILL_ = "{\"do\": \"write\", \"name\": \"SM_It\", \"mats\": [\"Oak\"], \"materials\": \"material(\\\"Oak\\\", coat=.5)\\n\", \"sockets\": {\"grip\": [0, 0, 1]}}";
    static const char *const MOVES_ = "{\"do\": \"write\", \"name\": \"SK_It\", \"mats\": [\"Oak\"], \"bones\": [\"root\", \"top\"], \"clips\": [\"Nod\"], \"clip\": [{\"fps\": 10, \"loop\": true}], \"shapes\": [\"wide\"]}";
    MakeTool *t = make_open(&(MakeSet){.threads = threads});
    Mem m;
    mem_open(&m);
    Ball a = ball(&m, .3f, v3(0.f, 0.f, .3f)), b = {.m = &m};
    const Bytes on = import_npz_of(&m, a.all.p, a.all.n);
    Done o = asked(&m, t, threads, "{\"do\": \"bones\"}", &on, 1);
    if (o.why || !got(&o, "w") || got(&o, "w")->rows != a.v.n) SAY("bones: %s", o.why ? o.why : "no weights");
    static const int32_t up[2] = {-1, 0};
    static const float at[6] = {0.f, 0.f, 0.f, 0.f, 0.f, .3f}, turn[8] = {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
    static const uint8_t color[12] = {9, 9, 9, 99, 99, 99, 200, 0, 0, 0, 200, 0};
    float moves[24], *w = mem_grow(&m, NULL, &(size_t){0}, a.v.n * 4, sizeof(float)), *wide_ = mem_grow(&m, NULL, &(size_t){0}, a.v.n * 3, sizeof(float));
    uint32_t *j = mem_grow(&m, NULL, &(size_t){0}, a.v.n * 4, sizeof(uint32_t));
    for (int i = 0; i < 6; i++) { const float x = .1f * (float)i; moves[i * 4] = i & 1 ? sinf(x) : 0.f; moves[i * 4 + 1] = moves[i * 4 + 2] = 0.f; moves[i * 4 + 3] = i & 1 ? cosf(x) : 1.f; }
    for (size_t i = 0; i < a.v.n; i++) for (size_t k = 0; k < 4; k++) { j[i * 4 + k] = k == 1; w[i * 4 + k] = k > 1 ? 0.f : .5f; if (k < 3) wide_[i * 3 + k] = .01f; }
    lay(&b, "color0", color, 2, 2, 3, 'u', 1);
    lay(&b, "up", up, 2, 1, 1, 'i', 4); lay(&b, "at", at, 2, 1, 3, 'f', 4); lay(&b, "turn", turn, 2, 1, 4, 'f', 4);
    lay(&b, "j", j, a.v.n, 1, 4, 'u', 4); lay(&b, "w", w, a.v.n, 1, 4, 'f', 4);
    lay(&b, "turn0", moves, 3, 2, 4, 'f', 4); lay(&b, "shape0", wide_, a.v.n, 1, 3, 'f', 4);
    const Bytes files[] = {on, import_npz_of(&m, b.all.p, b.all.n)};
    o = asked(&m, t, threads, MOVES_, files, 2);
    if (o.why || o.glb.n < 1000 || memcmp(o.glb.p, "glTF", 4) || !memmem(o.glb.p, o.glb.n, "Nod", 3) || !memmem(o.glb.p, o.glb.n, "wide", 4)) SAY("with bones: %s", o.why ? o.why : "another file");
    if (memmem(o.glb.p, o.glb.n, "COLOR_0", 7)) SAY("with bones: colours by point that nobody gave");
    // How clear it is by a picture, and seen through: without bones and with them.
    for (int k = 0; k < 2; k++) {
        static const char *const CLEAR_[2] = {"{\"do\": \"write\", \"name\": \"SM_It\", \"mats\": [\"Oak\"], \"materials\": \"material(\\\"Oak\\\", glass=1)\\n\", \"fades\": [\"Elm\", \"Oak\"]}",
            "{\"do\": \"write\", \"name\": \"SK_It\", \"mats\": [\"Oak\"], \"materials\": \"material(\\\"Oak\\\", glass=1)\\n\", \"bones\": [\"root\", \"top\"], \"fades\": [\"Oak\"]}"};
        static const uint8_t dots[12] = {255, 255, 255, 0, 0, 0, 90, 90, 90, 255, 255, 255};
        Ball c = {.m = &m};
        if (k) { lay(&c, "up", up, 2, 1, 1, 'i', 4); lay(&c, "at", at, 2, 1, 3, 'f', 4); lay(&c, "turn", turn, 2, 1, 4, 'f', 4); lay(&c, "j", j, a.v.n, 1, 4, 'u', 4); lay(&c, "w", w, a.v.n, 1, 4, 'f', 4); }
        lay(&c, "clear0", dots, 2, 2, 3, 'u', 1);
        const Bytes with[] = {on, import_npz_of(&m, c.all.p, c.all.n)};
        o = asked(&m, t, threads, CLEAR_[k], with, 2);
        if (o.why || !memmem(o.glb.p, o.glb.n, "transmissionTexture", 19) || !memmem(o.glb.p, o.glb.n, "\"BLEND\"", 7)) SAY("clear by a picture, %d: %s", k, o.why ? o.why : "not in the file");
    }
    // How far the shape goes by frame; and for a clip of another length that is said.
    static const float much[4] = {0.f, .5f, 1.f, 0.f};
    lay(&b, "amount0", much, 3, 1, 1, 'f', 4);
    const Bytes goes[] = {on, import_npz_of(&m, b.all.p, b.all.n)};
    o = asked(&m, t, threads, MOVES_, goes, 2);
    if (o.why || !memmem(o.glb.p, o.glb.n, "\"weights\"", 9) || !memmem(o.glb.p, o.glb.n, "\"sparse\"", 8)) SAY("a clip of a shape: %s", o.why ? o.why : "without weights");
    b.all.n--;
    lay(&b, "amount0", much, 4, 1, 1, 'f', 4);
    const Bytes longer[] = {on, import_npz_of(&m, b.all.p, b.all.n)};
    if (!asked(&m, t, threads, MOVES_, longer, 2).why) SAY("a shape goes for four frames in a clip of three, and nothing is said");
    b.all.n--;
    // What an engine is told by point: four numbers each, and for all of them.
    for (int few = 0; few < 2; few++) {
        Ball c = {.m = &m};
        float *says = mem_grow(&m, NULL, &(size_t){0}, a.v.n * 4, sizeof(float));
        for (size_t i = 0; i < a.v.n * 4; i++) says[i] = i & 1 ? 2.f : -1.f;
        lay(&c, "up", up, 2, 1, 1, 'i', 4); lay(&c, "at", at, 2, 1, 3, 'f', 4); lay(&c, "turn", turn, 2, 1, 4, 'f', 4);
        lay(&c, "j", j, a.v.n, 1, 4, 'u', 4); lay(&c, "w", w, a.v.n, 1, 4, 'f', 4); lay(&c, "says", says, few ? a.v.n / 2 : a.v.n, 1, 4, 'f', 4);
        const Bytes with[] = {on, import_npz_of(&m, c.all.p, c.all.n)};
        o = asked(&m, t, threads, "{\"do\": \"write\", \"name\": \"SK_It\", \"mats\": [\"Oak\"], \"bones\": [\"root\", \"top\"]}", with, 2);
        if (few ? !o.why : o.why || !memmem(o.glb.p, o.glb.n, "COLOR_0", 7)) SAY("told by point, %d: %s", few, o.why ? o.why : "not as it was given");
    }
    // A bone that is none, then one that hangs on itself.
    j[7] = 2; w[7] = .5f;
    const Bytes odd[] = {on, import_npz_of(&m, b.all.p, b.all.n)};
    if (!asked(&m, t, threads, MOVES_, odd, 2).why) SAY("a point hangs on a bone that is not there, and nothing is said");
    ImportArrays pics = {b.all.p, 1, b.all.cap};
    const Bytes still[] = {on, import_npz_of(&m, pics.p, 1)};
    o = asked(&m, t, threads, STILL_, still, 2);
    if (o.why || !memmem(o.glb.p, o.glb.n, "SOCKET_grip", 11) || !memmem(o.glb.p, o.glb.n, "clearcoat", 9) || !memmem(o.glb.p, o.glb.n, "IHDR", 4)) SAY("a still one: %s", o.why ? o.why : "another file");
    // Two materials that share a picture have it once.
    Ball both = {.m = &m};
    lay(&both, "color0", color, 2, 2, 3, 'u', 1); lay(&both, "color1", color, 2, 2, 3, 'u', 1);
    const Bytes twice[] = {on, import_npz_of(&m, both.all.p, both.all.n)};
    o = asked(&m, t, threads, "{\"do\": \"write\", \"name\": \"SM_It\", \"mats\": [\"Oak\", \"Elm\"]}", twice, 2);
    size_t held = 0;
    for (const uint8_t *p = o.glb.p; !o.why && (p = memmem(p, o.glb.n - (size_t)(p - o.glb.p), "IHDR", 4)); p++) held++;
    if (o.why || held != 1) SAY("one picture for two materials: %s, %zu in the file", o.why ? o.why : "written", held);
    mem_close(&m);
    make_close(t);
}

/// Every edge of `e` (k, each) is a side of a triangle of `f`.
static bool sides(Mem *m, const ImportArray *f, const ImportArray *e) {
    Flags is = {0};
    size_t many = 0;
    SIZED(m, is, e->rows); FILL(is, 0);
    for (size_t t = 0; t < f->rows; t++) for (size_t c = 0; c < 3; c++) for (size_t i = 0; i < e->rows; i++) {
        const double a = import_at(f, t, 0, c), b = import_at(f, t, 0, (c + 1) % 3), x = import_at(e, i, 0, 0), y = import_at(e, i, 0, 1);
        if (((a == x && b == y) || (a == y && b == x)) && !is.p[i]) { is.p[i] = 1; many++; }
    }
    return many == e->rows;
}
static void sheets(void) {
    static const char *const ASK = "{\"do\": \"sheet\", \"cell\": 0.05, \"box\": [0, 0, 1, 1], \"uv\": [2, 1, 0, 0]}";
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (int bad = 0; bad < 5; bad++) {
        Mem m;
        mem_open(&m);
        Ball b = {.m = &m};
        double at[52][2], metric[3 * 2 * 2];
        uint32_t first[4] = {0, 24, 48, 52};
        uint8_t is[3] = {3, 3, 0};
        for (int i = 0; i < 24; i++) { const double a = 6.283185307 * i / 24., r = .3 + .15 * cos(2. * a); at[i][0] = .5 + r * cos(a); at[i][1] = .5 + r * sin(a); at[24 + i][0] = .6 + .05 * cos(a); at[24 + i][1] = .5 + .05 * sin(a); }
        for (int i = 0; i < 4; i++) { at[48 + i][0] = .2 + .08 * i; at[48 + i][1] = .47 + .01 * i; }
        for (int i = 0; i < 4; i++) { metric[i * 3] = metric[i * 3 + 2] = 1.; metric[i * 3 + 1] = 0.; }
        if (bad == 1) at[7][1] = NAN;
        if (bad == 2) first[1] = 90;
        if (bad == 3) { at[4][0] = .5; at[4][1] = .02; at[20][0] = .5; at[20][1] = .98; }           // the outline goes across itself: within is where one is in it an odd number of times
        if (bad == 4) is[1] = 9;
        lay(&b, "at", at, 52, 1, 2, 'f', 8); lay(&b, "first", first, 4, 1, 1, 'u', 4); lay(&b, "is", is, 3, 1, 1, 'u', 1); lay(&b, "metric", metric, 2, 2, 3, 'f', 8);
        const Bytes file = import_npz_of(&m, b.all.p, b.all.n);
        const Done o = asked(&m, t, 2, ASK, &file, 1);
        if (bad == 3 && (o.why || !sides(&m, got(&o, "f"), got(&o, "e")))) SAY("sheets, across itself: %s", o.why ? o.why : "a line goes across triangles");
        if (bad) { if (!o.why && bad != 3) SAY("sheets: %d was done", bad); mem_close(&m); continue; }
        if (o.why) SAY("sheets: %s", o.why);
        const ImportArray *p = got(&o, "at"), *f = got(&o, "f"), *e = got(&o, "e"), *of_ = got(&o, "of");
        if (!sides(&m, f, e)) SAY("sheets: a line goes across triangles");
        // Bent, and with half as many triangles: its lines are still lines of edges, as long as they were.
        Ball c = {.m = &m};
        Ids lines = {0}, mat = {0};
        for (size_t i = 0; i < p->rows; i++) { const float x = (float)import_at(p, i, 0, 0), y = (float)import_at(p, i, 0, 1); PUSH(&m, c.v, v3(x, .3f * x * x, y)); }
        for (size_t i = 0; i < f->rows; i++) { PUSH(&m, c.f, ((Tri){{(uint32_t)import_at(f, i, 0, 0), (uint32_t)import_at(f, i, 0, 1), (uint32_t)import_at(f, i, 0, 2)}})); PUSH(&m, mat, 0); }
        double was[3] = {0.}, now[3] = {0.};
        for (size_t i = 0; i < e->rows; i++) {
            const uint32_t x = (uint32_t)import_at(e, i, 0, 0), y = (uint32_t)import_at(e, i, 0, 1), l = (uint32_t)import_at(of_, i, 0, 0);
            if (l > 2) SAY("sheets: an edge of line %u", l);
            PUSH(&m, lines, x); PUSH(&m, lines, y); PUSH(&m, lines, l);
            was[l] += (double)len(sub(AT(c.v, x), AT(c.v, y)));
        }
        lay(&c, "v", c.v.p, c.v.n, 1, 3, 'f', 4); lay(&c, "f", c.f.p, c.f.n, 1, 3, 'u', 4); lay(&c, "mat", mat.p, mat.n, 1, 1, 'u', 4); lay(&c, "lines", lines.p, lines.n / 3, 1, 3, 'u', 4);
        const Bytes full = import_npz_of(&m, c.all.p, c.all.n);
        const Done q = asked(&m, t, 2, jot_fmt(&m, "{\"do\": \"fewer\", \"tris\": %zu, \"mats\": [\"A\"]}", c.f.n / 2), &full, 1);
        if (q.why) SAY("sheets, fewer: %s", q.why);
        const ImportArray *v = got(&q, "v"), *g = got(&q, "f"), *l = got(&q, "lines");
        if (!l || g->rows > c.f.n / 2 + 1 || !sides(&m, g, l)) SAY("sheets, fewer: %zu triangles, a line goes across them or is gone", g->rows);
        for (size_t i = 0; i < l->rows; i++) { double d = 0.; for (size_t k = 0; k < 3; k++) { const double x = import_at(v, (size_t)import_at(l, i, 0, 0), 0, k) - import_at(v, (size_t)import_at(l, i, 0, 1), 0, k); d += x * x; } now[(size_t)import_at(l, i, 0, 2)] += sqrt(d); }
        for (int i = 0; i < 3; i++) if (!(fabs(now[i] - was[i]) < .03 * was[i])) SAY("sheets, fewer: line %d is %g long, and was %g", i, now[i], was[i]);
        AT(lines, 4) = 99999;
        const Bytes far = import_npz_of(&m, c.all.p, c.all.n);
        const Done r = asked(&m, t, 2, "{\"do\": \"fewer\", \"tris\": 100, \"mats\": [\"A\"]}", &far, 1);
        if (!r.why || !strstr(r.why, "has point 99999")) SAY("sheets, fewer: a point that is none: %s", r.why ? r.why : "done");
        mem_close(&m);
    }
    make_close(t);
}
static void facing(unsigned threads) {
    static const char *const OVER = "{\"do\": \"taut\", \"through\": [[-0.32, 0, 0], [0, 0, 0.32], [0.32, 0, 0]], \"wide\": 0.06}";
    MakeTool *t = make_open(&(MakeSet){.threads = threads});
    float high[2] = {0.f, 0.f};
    // A cap over the ball's top: looking out, looking in, and torn into triangles that look either way.
    for (int how = 0; how < 3; how++) {
        Mem m;
        mem_open(&m);
        Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f)), b = ball(&m, .31f, v3(0.f, 0.f, 0.f)), c = {.m = &m};
        Ids mat = {0};
        for (size_t i = 0; i < b.f.n; i++) {
            Tri x = AT(b.f, i);
            if (AT(b.v, x.v[0]).c[2] < .1f || AT(b.v, x.v[1]).c[2] < .1f || AT(b.v, x.v[2]).c[2] < .1f) continue;
            if (how == 1 || (how == 2 && c.f.n % 2)) { const uint32_t k = x.v[1]; x.v[1] = x.v[2]; x.v[2] = k; }
            PUSH(&m, c.f, x); PUSH(&m, mat, 0);
        }
        lay(&c, "v", b.v.p, b.v.n, 1, 3, 'f', 4); lay(&c, "f", c.f.p, c.f.n, 1, 3, 'u', 4); lay(&c, "mat", mat.p, mat.n, 1, 1, 'u', 4);
        const Bytes files[2] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, c.all.p, c.all.n)};
        const Done o = asked(&m, t, threads, OVER, files, 2);
        if (o.why) SAY("facing: %s", o.why);
        const ImportArray *p = got(&o, "p");
        float far = 0.f;
        for (size_t i = 0; i < p->rows; i++) far = mostf(far, len(v3((float)import_at(p, i, 0, 0), (float)import_at(p, i, 0, 1), (float)import_at(p, i, 0, 2))));
        const Text said = jot_text(&m, o.d.say, false);
        const bool wrong = memmem(said.p, said.n, "taut: ", 6) != NULL;
        if (how < 2) high[how] = far;
        if (wrong != (how == 2)) SAY("facing: sheet %d, up to %g from the middle: %.*s", how, (double)far, (int)said.n, said.p);
        mem_close(&m);
    }
    if (fabsf(high[0] - high[1]) > .001f) SAY("facing: %g from the middle over a sheet that looks out, %g over one that looks in", (double)high[0], (double)high[1]);
    make_close(t);
}

static void spoilt(uint32_t many) {
    static const char *const MORE[] = {"{\"do\": \"write\", \"mats\": [\"A\", \"B\"]}", "{\"do\": \"bones\", \"at\": {\"arm\": [[0, 0, 0], [0.1, 0, 0]]}}", "{\"do\": \"make\", \"say\": \"a.add(m0.join(m1), 'Oak')\", \"whence\": true}", "{\"do\": \"collide\", \"how\": \"mesh\"}"};
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    uint32_t s = 7;
    size_t done = 0;
    for (uint32_t i = 0; i < many; i++) {
        Mem m;
        mem_open(&m);
        Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f)), b = ball(&m, .2f, v3(.25f, 0.f, .05f));
        const size_t k = next(&s) % (sizeof JOBS / sizeof *JOBS + 4);
        const char *req = k < 4 ? MORE[k] : JOBS[k - 4].req;
        for (uint32_t n = next(&s) % 4; n; n--) switch (next(&s) % 5) {
            case 0: AT(a.v, next(&s) % a.v.n).c[next(&s) % 3] = next(&s) & 1 ? 1e8f : -.3f; break;
            case 1: AT(a.f, next(&s) % a.f.n).v[next(&s) % 3] = next(&s) % (uint32_t)a.v.n; break;
            case 2: AT(b.f, next(&s) % b.f.n) = AT(b.f, next(&s) % b.f.n); break;
            case 3: AT(a.uv, next(&s) % a.uv.n).c[0] = (float)(next(&s) % 100) - 50.f; break;
            default: of(&a, "f")->rows -= next(&s) % 5; of(&a, "uv")->rows = of(&a, "f")->rows; }
        // Lines along its edges, and between points that no edge joins.
        Ids lines = {0};
        if (strstr(req, "\"fewer\"")) {
            for (uint32_t n = next(&s) % 60; n; n--) { const Tri x = AT(a.f, next(&s) % a.f.n); PUSH(&m, lines, x.v[0]); PUSH(&m, lines, next(&s) % 9 ? x.v[1] : next(&s) % (uint32_t)a.v.n); PUSH(&m, lines, next(&s) % 3); }
            of(&a, "uv")->name[0] = 'x';
            lay(&a, "lines", lines.p, lines.n / 3, 1, 3, 'u', 4);
        }
        Ids cut = {0};
        if (strstr(req, "tailored")) { cut_round(&m, &a, &cut); if (cut.n && next(&s) % 2) AT(cut, next(&s) % cut.n) = next(&s) % (uint32_t)a.v.n; }
        if (strstr(req, "\"bones\": 2")) { hang(&a, true, next(&s) % 3); hang(&b, false, 0); }
        const Ball said = both(&m, 2);
        Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, b.all.p, b.all.n), import_npz_of(&m, said.all.p, said.all.n)};
        if (next(&s) % 4 == 0) for (int n = 0; n < 3; n++) files[0].p[next(&s) % files[0].n] = (uint8_t)next(&s);
        done += !asked(&m, t, 2, req, files, k < 4 ? k == 2 ? 2 : 1 : JOBS[k - 4].files).why;
        mem_close(&m);
    }
    make_close(t);
    if (many > 50 && (done < many / 5 || done == many)) SAY("%zu of %u were done", done, many);
}

/// Every fault a bake can have has its line in `wrong`, and a sound one has none.
static void told(void) {
    enum { SOUND, AWAY, GIANT, TWICE, LONE };
    static const struct { int how; const char *req, *tells, *also; } TRY[] = {
        {SOUND, "{\"do\": \"bake\", \"size\": 256, \"want\": [\"normal\", \"ao\"]}", NULL, NULL},
        {SOUND, "{\"do\": \"unwrap\", \"size\": 256}", NULL, NULL},
        {AWAY, "{\"do\": \"bake\", \"size\": 128, \"want\": [\"normal\"]}", "bake_apart", "both in one place"},
        {GIANT, "{\"do\": \"bake\", \"size\": 128, \"want\": [\"normal\"]}", "bake_apart", "100 times as large"},
        {TWICE, "{\"do\": \"bake\", \"size\": 128, \"want\": [\"normal\"]}", "bake_twice", ""},
        {LONE, "{\"do\": \"bake\", \"size\": 256, \"want\": [\"edge=.0001\"]}", "bake_thin", "or a larger size"},
        {LONE, "{\"do\": \"bake\", \"size\": 256, \"want\": [\"cavity\", \"ao\"]}", NULL, NULL},
    };
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY; i++) {
        Mem m;
        mem_open(&m);
        const float by = TRY[i].how == GIANT ? 100.f : 1.f;
        Ball a = ball(&m, .3f, v3(0.f, 0.f, 0.f)), b = ball(&m, .3f * by, v3(TRY[i].how == AWAY ? 3.f : 0.f, 0.f, 0.f));
        if (TRY[i].how == TWICE) for (size_t k = 0; k < a.uv.n; k++) a.uv.p[k].c[1] = a.uv.p[k].c[1] < .5f ? a.uv.p[k].c[1] : a.uv.p[k].c[1] * .73f - .2f;
        const Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, b.all.p, b.all.n)};
        const Done o = asked(&m, t, 2, TRY[i].req, files, strstr(TRY[i].req, "bake") && TRY[i].how != LONE ? 2 : 1);
        if (o.why) SAY("%s: %s", TRY[i].req, o.why);
        const Tree *l = jot_get(o.d.say, "wrong");
        const char *said = l && !jot_none(l) ? jot_word_of(&m, jot_text(&m, l, false)) : "";
        if (!TRY[i].tells ? *said != 0 : !strstr(said, TRY[i].tells) || !strstr(said, TRY[i].also) || !strstr(said, ". Fix: ")) SAY("%s, %d: said \"%s\"", TRY[i].req, TRY[i].how, said);
        mem_close(&m);
    }
    make_close(t);
}

/// A coat of two hues by point has both where they were said, in its picture; and of one with too few triangles its maker hears.
static void coated(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (int few = 0; few < 2; few++) {
        Mem m;
        mem_open(&m);
        const char *req = few ? "{\"do\": \"coat\", \"tris\": 1000, \"strands\": 40000}" : "{\"do\": \"coat\", \"tris\": 60000, \"strands\": 40000}";
        for (int k = 0; k < 2; k++) LONG_[k] = few ? .08f : .16f;
        Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f));
        const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
        const Done o = asked(&m, t, 2, req, &file, 1);
        if (o.why) SAY("%s: %s", req, o.why);
        const size_t n = sound(&o, req);
        const ImportArray *v = got(&o, "v"), *f = got(&o, "f"), *uv = got(&o, "uv"), *c = got(&o, "color");
        if (!uv || !c || uv->rows != n || c->each != 4) SAY("%s: without its picture", req);
        size_t all = 0, right = 0;
        for (size_t i = 0; i < n; i++) {
            double z = 0., x = 0., y = 0.;
            for (size_t k = 0; k < 3; k++) { z += import_at(v, (size_t)import_at(f, i, 0, k), 0, 2) / 3.; x += import_at(uv, i, k, 0) / 3.; y += import_at(uv, i, k, 1) / 3.; }
            // Hair hangs over the edge between them.
            if (fabs(z) < .02) continue;
            const size_t row = (size_t)((1. - y) * (double)c->rows), col = (size_t)(x * (double)c->deep);
            if (row >= c->rows || col >= c->deep) SAY("%s: off its picture", req);
            all++;
            right += (import_at(c, row, col, 2) > import_at(c, row, col, 0)) == (z > 0.);
        }
        if (all < 200 || right * 100 < all * (few ? 90 : 98)) SAY("%s: %zu of %zu triangles have the colour said there", req, right, all);
        const Tree *l = jot_get(o.d.say, "wrong");
        const char *said = l && !jot_none(l) ? jot_word_of(&m, jot_text(&m, l, false)) : "";
        if (few ? !strstr(said, "tris=1000 are few") : *said != 0) SAY("%s: said \"%s\"", req, said);
        mem_close(&m);
    }
    for (int k = 0; k < 2; k++) LONG_[k] = .16f;
    make_close(t);
}

/// Each hair by itself: as many as were asked for come back, go into a file an engine reads, and what is broken on the way is refused with its reason.
static void haired(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    Mem m;
    mem_open(&m);
    Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f));
    const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
    const Done o = asked(&m, t, 2, "{\"do\": \"coat\", \"tris\": 60000, \"strands\": 9000, \"real\": true}", &file, 1);
    if (o.why) SAY("real hair: %s", o.why);
    static const char *const OF[] = {"hair_many", "hair_at", "hair_wide", "hair_color"};
    struct { ImportArray *p; size_t n, cap; } all = {0};
    for (int k = 0; k < 4; k++) { const ImportArray *x = got(&o, OF[k]); if (!x) SAY("real hair without %s", OF[k]); PUSH(&m, all, *x); }
    const size_t many = AT(all, 0).rows;
    if (many < 8500 || many > 9500) SAY("%zu real hairs of 9000", many);
    Ids group = {0};
    SIZED(&m, group, many);
    FILL(group, 0);
    ImportArray g = {.p = (const uint8_t *)group.p, .rows = many, .deep = 1, .each = 1, .kind = 'u', .size = 4};
    snprintf(g.name, sizeof g.name, "hair_group");
    PUSH(&m, all, g);
    static const char REQ[] = "{\"do\": \"groom\"}";
    const Bytes hair = import_npz_of(&m, all.p, all.n);
    const Done whole = asked(&m, t, 2, REQ, &hair, 1);
    if (whole.why || whole.glb.n < 9000 * 12 || memcmp(whole.glb.p, "Ogawa", 5)) SAY("real hair as a file: %s, %zu bytes", whole.why ? whole.why : "", whole.glb.n);
    // One array fewer; one hair fewer; a point that is no number; none at all.
    for (int k = 0; k < 4; k++) {
        const ImportArray was = AT(all, 1);
        const size_t n = all.n;
        float *at = (float *)(void *)(uintptr_t)was.p;
        const float x = at[7];
        if (k == 0) all.n--;
        if (k == 1) AT(all, 0).rows = AT(all, 4).rows = many - 1;
        if (k == 2) at[7] = NAN;
        const Bytes b = k == 3 ? file : import_npz_of(&m, all.p, all.n);
        const Done d = asked(&m, t, 2, REQ, &b, 1);
        if (!d.why) SAY("broken hair %d is written", k);
        printf("%d: %s\n", k, d.why);
        all.n = n; at[7] = x; AT(all, 0).rows = AT(all, 4).rows = many;
    }
    mem_close(&m);
    make_close(t);
}
/// Where a coat ends the skin is painted with it, the more the nearer, and nothing further out; what does not fit is refused.
static void undercoated(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    Bytes was = {0};
    Mem keep;
    mem_open(&keep);
    for (unsigned threads = 1; threads < 5; threads += 3) for (int wrong = 0; wrong < 4; wrong++) {
        Mem m;
        mem_open(&m);
        for (int k = 0; k < 2; k++) LONG_[k] = k ? .08f : 0.f;
        Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f));
        const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
        const Done c = asked(&m, t, threads, "{\"do\": \"coat\", \"tris\": 6000, \"strands\": 20000, \"edge\": 0.01}", &file, 1);
        if (c.why) { SAY("a coat with an edge: %s", c.why); break; }
        const ImportArray *in = got(&c, "edge_in"), *over = got(&c, "edge_over"), *like = got(&c, "edge_like");
        if (!in || !over || !like) { SAY("a coat does not say %s", "where it ends"); break; }
        Floats i_ = {0}, o_ = {0};
        Ids l_ = {0};
        for (size_t v = 0; v < a.v.n; v++) { PUSH(&m, i_, (float)import_at(in, v, 0, 0)); PUSH(&m, o_, (float)import_at(over, v, 0, 0)); PUSH(&m, l_, wrong == 1 ? 1u << 30 : (uint32_t)import_at(like, v, 0, 0)); }
        lay(&a, "edge_in", i_.p, i_.n, 1, 1, 'f', 4);
        lay(&a, "edge_over", o_.p, o_.n, 1, 1, 'f', 4);
        if (wrong != 2) lay(&a, "edge_like", l_.p, l_.n, 1, 1, 'u', 4);
        Ball b = {.m = &m};
        V3s at = {0};
        for (int k = 0; k < 4000; k++) { const float z = 1.f - 2.f * ((float)k + .5f) / 4000.f, r = sqrtf(1.f - z * z), f = 2.399963f * (float)k; PUSH(&m, at, mul(v3(r * cosf(f), r * sinf(f), z), .1f)); }
        if (wrong == 3) AT(at, 7).c[1] = NAN;
        lay(&b, "at", at.p, at.n, 1, 3, 'f', 4);
        const Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n), import_npz_of(&m, b.all.p, b.all.n)};
        const Done o = asked(&m, t, threads, "{\"do\": \"under\", \"px\": 0.0004}", files, 2);
        if (wrong & 1) { if (!o.why) SAY("under takes %s", wrong == 1 ? "a point that is none" : "a place that is no number"); mem_close(&m); continue; }
        if (o.why) { SAY("under: %s", o.why); break; }
        const ImportArray *much = got(&o, "much"), *hue = got(&o, "hue"), *high = got(&o, "high");
        if (!much || !hue || !high || much->rows != at.n) { SAY("under gives %s", "not all"); break; }
        double hair = 0., bare = 0.;
        size_t hairs = 0, bares = 0;
        Bytes all = {0};
        for (size_t k = 0; k < at.n; k++) {
            const double x = import_at(much, k, 0, 0), h = import_at(high, k, 0, 0);
            if (!(x >= 0. && x <= 1.) || !(h >= 0. && h < 1e-3)) SAY("under: place %zu is painted %g", k, x);
            const float f = (float)x;
            for (size_t q = 0; q < sizeof f; q++) PUSH(&keep, all, ((const uint8_t *)&f)[q]);
            if (AT(at, k).c[2] > .03f) { hair += x; hairs++; } else if (AT(at, k).c[2] < -.09f) { bare += x; bares++; }
        }
        if (hair / (double)hairs < .8 || bare / (double)bares > .001) SAY("under: %.2f of the hue under the hair, %.3f far from it", hair / (double)hairs, bare / (double)bares);
        if (!wrong) { if (was.n && (was.n != all.n || memcmp(was.p, all.p, all.n))) SAY("under is not alike on %s", "one thread and on many"); was = all; }
        // Among so many far off, over and under it, that its down is made in two goes, with the cut through the hair: the same.
        if (!wrong && threads > 1) {
            enum { FAR_ = 2100000 };
            Mem own;
            mem_open(&own);
            V3s most = {0};
            for (size_t k = 0; k < at.n; k++) PUSH(&own, most, AT(at, k));
            for (size_t k = 0; k < 2 * FAR_; k++) PUSH(&own, most, v3(.5f, .5f, k & 1 ? .6f : -.6f));
            Ball far_ = {.m = &own};
            lay(&far_, "at", most.p, most.n, 1, 3, 'f', 4);
            const Bytes those[] = {files[0], import_npz_of(&own, far_.all.p, far_.all.n)};
            const Done w = asked(&own, t, threads, "{\"do\": \"under\", \"px\": 0.0004}", those, 2);
            const ImportArray *again = w.why ? NULL : got(&w, "much"), *dyed = w.why ? NULL : got(&w, "hue");
            size_t other = 0;
            for (size_t k = 0; again && dyed && k < at.n; k++) other += import_at(again, k, 0, 0) != import_at(much, k, 0, 0) || import_at(dyed, k, 0, 1) != import_at(hue, k, 0, 1);
            if (!again || !dyed || other) SAY("under among many places: %s, %zu others", w.why ? w.why : "answered", other);
            mem_close(&own);
        }
        mem_close(&m);
    }
    for (int k = 0; k < 2; k++) LONG_[k] = .16f;
    mem_close(&keep);
    make_close(t);
}
/// Few triangles are said to be few where strips lie apart, each by itself (looked at on a red ball): soon of hair of 6 mm, and of long hair, which wears its hairs on wider strips, late.
static void few(void) {
    static const struct { float long_[2]; int tris; bool says; } TRY[] = {{{.06f, .06f}, 2000, true}, {{.06f, .06f}, 6000, false}, {{.06f, .06f}, 20000, false}, {{.24f, .06f}, 1000, true}, {{.24f, .06f}, 3000, false}, {{.2f, .2f}, 3000, false}, {{.24f, .24f}, 200, true}};
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY; i++) {
        Mem m;
        mem_open(&m);
        for (int k = 0; k < 2; k++) LONG_[k] = TRY[i].long_[k];
        Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f));
        const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
        char req[80];
        snprintf(req, sizeof req, "{\"do\": \"coat\", \"tris\": %d, \"strands\": 120000}", TRY[i].tris);
        const Done o = asked(&m, t, 2, req, &file, 1);
        if (o.why) SAY("%zu: %s", i, o.why);
        const Tree *l = jot_get(o.d.say, "wrong");
        const char *said = l && !jot_none(l) ? jot_word_of(&m, jot_text(&m, l, false)) : "";
        if (getenv("SAID")) printf("%zu: %s\n", i, said);
        if (!strstr(said, " are few for so much coat") != !TRY[i].says) SAY("%zu: said \"%s\"", i, said);
        mem_close(&m);
    }
    for (int k = 0; k < 2; k++) LONG_[k] = .16f;
    make_close(t);
}

static void *one(void *_) { (void)_; jobs(1); boned(1); return NULL; }
static void put_file(const char *dir, const char *name, const Bytes *b) {
    char at[200];
    snprintf(at, sizeof at, "%s/%s", dir, name);
    FILE *f = fopen(at, "wb");
    if (!f || fwrite(b->p, 1, b->n, f) != b->n || fclose(f)) SAY("%s is not written", at);
}
/// A dark egg on a light ground: `wide` and `high` its halves in pixels.
static Bytes egg(Mem *m, float wide, float high, float beside) {
    SeePaper p = see_paper(m, 240, 240);
    for (size_t y = 0; y < 240; y++) for (size_t x = 0; x < 240; x++) {
        const float a = ((float)x + .5f - 120.f - beside) / wide, b = ((float)y + .5f - 120.f) / high;
        see_dot(&p, (int64_t)x, (int64_t)y, a * a + b * b < 1.f ? (Rgba){{60, 40, 30, 255}} : (Rgba){{225, 225, 230, 255}});
    }
    return see_png(m, &p);
}
static void drawn(void) {
    char dir[] = "/tmp/relay-art-drawn-XXXXXX", at[200];
    if (!mkdtemp(dir)) SAY("no folder to be had");
    snprintf(at, sizeof at, "%s/.relay-art", dir);
    if (mkdir(at, 0700)) SAY("no folder in it");
    Mem m;
    mem_open(&m);
    // 1,000 pixels a metre: a ball of .06 is 60 of them, the egg 72 by 55.
    const Bytes one = egg(&m, 72.f, 55.f, 0.f), two = egg(&m, 20.f, 20.f, 80.f);
    put_file(dir, "egg.png", &one);
    put_file(dir, "else.png", &two);
    PhotoKept k = {.name = "egg", .photo = "egg.png", .hash = "0", .cam = {{.deep = .02f, .size = 1000.f / 240.f}, {{0.f, 0.f, 0.f}}, .1f}, .wide = 1.f};
    const AimShape shape = {.mid = k.cam.mid, .reach = k.cam.reach};
    k.eye = aim_eye(&k.cam.aim, &shape, 1.f);
    const char *why;
    if (!photo_put(&m, dir, &k, 240, &why)) SAY("%s", why);
    k.name = "else"; k.photo = "else.png";
    if (!photo_put(&m, dir, &k, 240, &why)) SAY("%s", why);
    static const struct { const char *req, *tells; } TRY[] = {
        {"{\"do\": \"drawn\", \"photos\": [\"egg\"], \"far\": 0.02}", NULL}, {"{\"do\": \"drawn\", \"photos\": [\"egg\", \"photo:else\"], \"far\": 0.02}", "left out"}};
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY; i++) {
        const float *was = NULL;
        for (unsigned threads = 1; threads < 5; threads += 3) {
            Ball a = ball(&m, .06f, v3(0.f, 0.f, 0.f));
            const Bytes files[] = {import_npz_of(&m, a.all.p, a.all.n)};
            JsonWrong w;
            Text job;
            const Tree *q = jot_read(&m, jot_t(TRY[i].req), &w);
            Door d = {.m = &m, .req = q, .root = dir, .threads = threads, .say = jot_object(&m)};
            DoorNames names = {0};
            Bytes glb = {0};
            PUSH(&m, names, "a.npz");
            if (!jot_word(jot_get(q, "do"), &job)) SAY("an ask that is none");
            if ((why = door_do(&d, jot_word_of(&m, job), &names, files, &glb))) SAY("%s: %s", TRY[i].req, why);
            const float *v = (const float *)(const void *)d.out.p[0].p;
            float hi[3] = {0.f, 0.f, 0.f};
            if (d.out.p[0].rows != a.v.n) SAY("%zu points of %zu", d.out.p[0].rows, a.v.n);
            for (size_t p = 0; p < a.v.n * 3; p++) hi[p % 3] = mostf(hi[p % 3], fabsf(v[p]));
            if (fabsf(hi[0] - .072f) > .0015f || fabsf(hi[2] - .055f) > .0015f) SAY("%s: it is %.4f wide and %.4f high, the egg .072 and .055", TRY[i].req, (double)hi[0], (double)hi[2]);
            const Tree *l = jot_get(d.say, "wrong");
            const char *said = l && !jot_none(l) ? jot_word_of(&m, jot_text(&m, l, false)) : "";
            if (TRY[i].tells ? !strstr(said, TRY[i].tells) : *said != 0) SAY("%s: told %s", TRY[i].req, said);
            if (was && memcmp(was, v, a.v.n * 3 * sizeof *v)) SAY("%s: not the same on four threads", TRY[i].req);
            was = v;
        }
    }
    // Where its points are on the photograph: 1,000 pixels a metre from its middle, those behind hidden, and one that is no number nowhere.
    {
        Ball b = ball(&m, .06f, v3(.0011f, 0.f, .0017f));             // not even: no line of sight goes through two corners
        const float bad = NAN;
        Floats all = {0};
        SIZED(&m, all, b.v.n * 3 + 3);
        float *p = all.p;
        for (size_t i = 0; i < b.v.n; i++) for (int q = 0; q < 3; q++) p[i * 3 + (size_t)q] = b.v.p[i].c[q];
        for (int q = 0; q < 3; q++) p[b.v.n * 3 + (size_t)q] = bad;
        PUSH(&m, b.all, ((ImportArray){.name = "p", .kind = 'f', .size = 4, .rows = b.v.n + 1, .deep = 1, .each = 3, .p = (const uint8_t *)p}));
        const Bytes file = import_npz_of(&m, b.all.p, b.all.n);
        JsonWrong w;
        const Tree *q = jot_read(&m, jot_t("{\"do\": \"onto\", \"photos\": [\"egg\"]}"), &w);
        Door d = {.m = &m, .req = q, .root = dir, .threads = 3, .say = jot_object(&m)};
        DoorNames names = {0};
        Bytes glb = {0};
        PUSH(&m, names, "a.npz");
        if ((why = door_do(&d, "onto", &names, &file, &glb))) SAY("onto: %s", why);
        const float *o = (const float *)(const void *)d.out.p[0].p;
        for (size_t i = 0; i < b.v.n; i++) {
            const V3 v = b.v.p[i];
            if (fabsf(o[i * 3] - 120.f - v.c[0] * 1000.f) > 2.f || fabsf(o[i * 3 + 1] - 120.f + v.c[2] * 1000.f) > 2.f) SAY("onto: point %zu is at %.1f, %.1f", i, (double)o[i * 3], (double)o[i * 3 + 1]);
            if (v.c[1] < -.03f ? o[i * 3 + 2] < .1f : v.c[1] > .01f && o[i * 3 + 2] > 0.f) SAY("onto: point %zu, %.3f behind the middle, is seen by %.2f", i, (double)v.c[1], (double)o[i * 3 + 2]);
        }
        if (o[b.v.n * 3 + 2] != 0.f) SAY("onto: what is no number is seen");
    }
    static const char *const LEFT[] = {"egg.png", "else.png", ".relay-art/cameras.json"};
    for (size_t i = 0; i < 3; i++) { snprintf(at, sizeof at, "%s/%s", dir, LEFT[i]); unlink(at); }
    snprintf(at, sizeof at, "%s/.relay-art", dir);
    if (rmdir(at) || rmdir(dir)) SAY("something is left in %s", dir);
    mem_close(&m);
}
/// A ball in fur, thinned: its skin stays closed and has its share, the fur is of whole strips that show about as much, each point says where on the near one
/// it is, and one thread says what four say.
static void furred(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 4});
    Mem m;
    mem_open(&m);
    Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f));
    const Bytes skin = import_npz_of(&m, a.all.p, a.all.n);
    const Done c = asked(&m, t, 4, "{\"do\": \"coat\", \"tris\": 6000, \"strands\": 40000}", &skin, 1);
    if (c.why) SAY("a coat: %s", c.why);
    const ImportArray *v = got(&c, "v"), *f = got(&c, "f"), *uv = got(&c, "uv");
    Ball b = {.m = &m};
    Ids mat = {0};
    for (size_t i = 0; i < a.v.n; i++) PUSH(&m, b.v, a.v.p[i]);
    for (size_t i = 0; i < a.f.n; i++) { PUSH(&m, b.f, a.f.p[i]); PUSH(&m, mat, 0u); for (int k = 0; k < 3; k++) { const V3 p = AT(a.v, a.f.p[i].v[k]); PUSH(&m, b.uv, ((V2){{p.c[0], p.c[2]}})); } }
    for (size_t i = 0; i < v->rows; i++) PUSH(&m, b.v, v3((float)import_at(v, i, 0, 0), (float)import_at(v, i, 0, 1), (float)import_at(v, i, 0, 2)));
    for (size_t i = 0; i < f->rows; i++) {
        Tri x;
        for (size_t k = 0; k < 3; k++) { x.v[k] = (uint32_t)import_at(f, i, 0, k) + (uint32_t)a.v.n; PUSH(&m, b.uv, ((V2){{(float)import_at(uv, i, k, 0), (float)import_at(uv, i, k, 1)}})); }
        PUSH(&m, b.f, x); PUSH(&m, mat, 1u);
    }
    lay(&b, "v", b.v.p, b.v.n, 1, 3, 'f', 4);
    lay(&b, "f", b.f.p, b.f.n, 1, 3, 'u', 4);
    lay(&b, "uv", b.uv.p, b.f.n, 3, 2, 'f', 4);
    lay(&b, "mat", mat.p, mat.n, 1, 1, 'u', 4);
    const Bytes file = import_npz_of(&m, b.all.p, b.all.n);
    const char *req = "{\"do\": \"far\", \"tris\": [0.5, 0.2], \"mats\": [\"Skin\", \"Fur\"]}";
    const Done o = asked(&m, t, 4, req, &file, 1), one = asked(&m, t, 1, req, &file, 1);
    if (o.why) SAY("%s: %s", req, o.why);
    if (o.out.n != one.out.n || memcmp(o.out.p, one.out.p, o.out.n)) SAY("%s: another answer on one thread", req);
    (void)sound(&o, req);
    if (!jot_none(jot_get(o.d.say, "wrong"))) SAY("%s: something is said of a sound one", req);
    const ImportArray *w = got(&o, "v"), *g = got(&o, "f"), *is = got(&o, "mat"), *each = got(&o, "each"), *from = got(&o, "pfrom"), *share_ = got(&o, "pshare");
    if (!is || !each || !from || !share_ || from->rows != w->rows || share_->rows != w->rows) SAY("%s: a point does not say where it is", req);
    double near = 0.;
    for (size_t i = a.f.n; i < b.f.n; i++) { const uint32_t *x = b.f.p[i].v; near += (double)len(cross(sub(AT(b.v, x[1]), AT(b.v, x[0])), sub(AT(b.v, x[2]), AT(b.v, x[0])))); }
    for (size_t l = 0, first = 0; l < 2; l++) {
        const size_t n = (size_t)import_at(each, l, 0, 1), want = b.f.n / (l ? 5 : 2);
        V3s at = {0};
        Tris tris = {0};
        double area = 0.;
        for (size_t i = 0; i < w->rows; i++) PUSH(&m, at, v3((float)import_at(w, i, 0, 0), (float)import_at(w, i, 0, 1), (float)import_at(w, i, 0, 2)));
        for (size_t i = first; i < first + n; i++) {
            Tri x;
            for (size_t k = 0; k < 3; k++) {
                x.v[k] = (uint32_t)import_at(g, i, 0, k);
                const size_t q = (size_t)import_at(from, x.v[k], 0, 0);
                if (q >= b.f.n || (q < a.f.n) != (import_at(is, i, 0, 0) < .5)) SAY("%s: a point of the %s says it is on the other", req, import_at(is, i, 0, 0) < .5 ? "skin" : "fur");
                const double sum = import_at(share_, x.v[k], 0, 0) + import_at(share_, x.v[k], 0, 1) + import_at(share_, x.v[k], 0, 2);
                if (!(fabs(sum - 1.) < 1e-5)) SAY("%s: a point has %g of its place", req, sum);
            }
            if (import_at(is, i, 0, 0) < .5) PUSH(&m, tris, x);
            else area += (double)len(cross(sub(AT(at, x.v[1]), AT(at, x.v[0])), sub(AT(at, x.v[2]), AT(at, x.v[0]))));
        }
        const Mesh s = mesh_of_tris(&m, at, tris), whole_ = mesh_weld(&m, &s, 1e-7f, 1);
        const Report r = mesh_report(&whole_, 1);
        if (!r.closed) SAY("%s: LOD%zu: %zu edges of the skin lie open", req, l + 1, r.open);
        if (tris.n * 10 < a.f.n * (l ? 1 : 3)) SAY("%s: LOD%zu: %zu triangles of the skin's %zu are left", req, l + 1, tris.n, a.f.n);
        if (n * 10 > want * 11 || n * 10 < want * 8) SAY("%s: LOD%zu: %zu triangles, not %zu", req, l + 1, n, want);
        if (area < near * .5 || area > near * 1.5) SAY("%s: LOD%zu: %.0f%% of the fur is seen", req, l + 1, area / near * 100.);
        first += n;
    }
    mem_close(&m);
    make_close(t);
}
/// Hairs thinner than a pixel on a ball, every third a blade and the rest closed sticks, bent: near the first switch each is there, later some, all of them as long as they were and of few triangles, and
/// one thread says what four say. One in ten is a knot that no few pieces follow, and one is a point and no more: they may be as they were, or go.
static void whiskers(void) {
    enum { MANY = 60, RINGS = 9, SIDES = 5 };
    MakeTool *t = make_open(&(MakeSet){.threads = 4});
    Mem m;
    mem_open(&m);
    Ball a = ball(&m, .1f, v3(0.f, 0.f, 0.f)), b = {.m = &m};
    Ids mat = {0};
    for (size_t i = 0; i < a.v.n; i++) PUSH(&m, b.v, a.v.p[i]);
    for (size_t i = 0; i < a.f.n; i++) { PUSH(&m, b.f, a.f.p[i]); PUSH(&m, mat, 0u); for (int k = 0; k < 3; k++) PUSH(&m, b.uv, AT(a.uv, i * 3 + (size_t)k)); }
    const size_t body = b.f.n;
    size_t plain = 0;
    for (uint32_t h = 0; h < MANY; h++) {
        const bool blade = h % 3 == 2, knot = h % 10 == 9, point = h == 5;
        plain += !knot && !point;
        const float way = (float)h * 6.2831853f / (float)MANY;
        const V3 out = v3(cosf(way), sinf(way), 0.f), side = v3(-sinf(way), cosf(way), 0.f), up = v3(0.f, 0.f, 1.f);
        const uint32_t first = (uint32_t)b.v.n, sides = blade ? 2 : SIDES;
        for (uint32_t r = 0; r < RINGS; r++) for (uint32_t k = 0; k < sides; k++) {
            const float s = (float)r / (float)(RINGS - 1), turn = 6.2831853f * (float)k / (float)sides, wide_ = 1e-4f * (1.f - .7f * s);
            const V3 mid = add(mul(out, .098f + .08f * s), add(mul(up, -.02f * s * s), knot ? mul(up, .02f * sinf(s * 30.f)) : v3(0.f, 0.f, 0.f)));
            PUSH(&m, b.v, point ? mul(out, .1f) : add(mid, mul(add(mul(side, cosf(turn)), mul(up, blade ? 0.f : sinf(turn))), wide_)));
        }
        for (uint32_t r = 0; r + 1 < RINGS; r++) for (uint32_t k = 0; k < (blade ? 1u : sides); k++) {
            const uint32_t p = first + r * sides + k, q = first + r * sides + (k + 1) % sides;
            PUSH(&m, b.f, ((Tri){{p, q, q + sides}})); PUSH(&m, b.f, ((Tri){{p, q + sides, p + sides}}));
        }
        for (uint32_t k = 1; !blade && k + 1 < sides; k++) { PUSH(&m, b.f, ((Tri){{first, first + k + 1, first + k}})); const uint32_t l = first + (RINGS - 1) * sides; PUSH(&m, b.f, ((Tri){{l, l + k, l + k + 1}})); }
    }
    for (size_t i = body; i < b.f.n; i++) { PUSH(&m, mat, 1u); for (int k = 0; k < 3; k++) PUSH(&m, b.uv, ((V2){{.5f, .5f}})); }
    lay(&b, "v", b.v.p, b.v.n, 1, 3, 'f', 4);
    lay(&b, "f", b.f.p, b.f.n, 1, 3, 'u', 4);
    lay(&b, "uv", b.uv.p, b.f.n, 3, 2, 'f', 4);
    lay(&b, "mat", mat.p, mat.n, 1, 1, 'u', 4);
    const Bytes file = import_npz_of(&m, b.all.p, b.all.n);
    const char *req = "{\"do\": \"far\", \"tris\": [0.5, 0.1], \"mats\": [\"Skin\", \"Whisker\"]}";
    const Done o = asked(&m, t, 4, req, &file, 1), one = asked(&m, t, 1, req, &file, 1);
    if (o.why) SAY("%s: %s", req, o.why);
    if (o.out.n != one.out.n || memcmp(o.out.p, one.out.p, o.out.n)) SAY("%s: another answer on one thread", req);
    const ImportArray *w = got(&o, "v"), *g = got(&o, "f"), *is = got(&o, "mat"), *each = got(&o, "each");
    for (size_t l = 0, first = 0; l < 2; l++) {
        const size_t n = (size_t)import_at(each, l, 0, 1);
        // Where each ends, by the way it goes out.
        float end[MANY] = {0};
        size_t hairs = 0, there = 0;
        for (size_t i = first; i < first + n; i++) {
            if (import_at(is, i, 0, 0) < .5) continue;
            hairs++;
            for (size_t k = 0; k < 3; k++) {
                const size_t p = (size_t)import_at(g, i, 0, k);
                const float x = (float)import_at(w, p, 0, 0), y = (float)import_at(w, p, 0, 1), turn = atan2f(y, x) / 6.2831853f * (float)MANY + (float)MANY + .5f;
                float *e = &SPOT(end, (size_t)turn % MANY);
                *e = mostf(*e, hypotf(x, y));
            }
        }
        for (size_t h = 0; h < MANY; h++) {
            if (h % 10 == 9 || h == 5) continue;
            if (end[h] > 0.f && end[h] < .174f) SAY("%s: LOD%zu: hair %zu ends at %.3f m, and did at .178", req, l + 1, h, (double)end[h]);
            there += end[h] > 0.f;
        }
        if (there < (l ? 6 : plain)) SAY("%s: LOD%zu: %zu of %zu hairs are left", req, l + 1, there, plain);
        if (hairs * (l ? 5 : 2) > (b.f.n - body) * (l ? 2 : 1)) SAY("%s: LOD%zu: %zu triangles of hair of %zu", req, l + 1, hairs, b.f.n - body);
        first += n;
    }
    mem_close(&m);
    make_close(t);
}
/// A furred ball with a lid cut into it and painted dark: said while plain hair lies over it, and not when that is short beside it, is itself dark
/// there, or nothing was painted, nor where a mane begins at a fold: that is shorter than the hair on its one side alone. Then the same of hairs handed over, and those spoilt.
static void sunken(void) {
    enum { ACROSS = 260, UP_ = 160, PLAIN = 0, CLEAR, DYED, BARE_PAINT, MANE, CASES };
    MakeTool *t = make_open(&(MakeSet){.threads = 4});
    for (int how = 0; how < CASES; how++) {
        Mem m;
        mem_open(&m);
        Ball a = {.m = &m};
        V3s hue = {0};
        Shades dye = {0};
        const float r = .05f;
        for (int i = 0; i <= UP_; i++) for (int j = 0; j < ACROSS; j++) {
            const float x = 2.f * (float)j / (float)ACROSS - 1.f, y = 2.f * (float)i / (float)UP_ - 1.f;            // closer together by the lid
            const float u = 4.712389f + 3.1415927f * x * (.25f + .75f * x * x), z = 1.5707963f + 1.5f * y * (.25f + .75f * y * y);
            const float along = (u - 4.712389f) * r, over_ = (z - 1.5707963f) * r + 20.f * along * along, end = mostf(fabsf(along) - .012f, 0.f), d = sqrtf(over_ * over_ + end * end);
            const float in = r - .0011f * mostf(1.f - d * d / (.0013f * .0013f), 0.f), dark = d < .0016f ? .15f : .7f;
            PUSH(&m, a.v, v3(in * sinf(z) * cosf(u), in * sinf(z) * sinf(u), in * cosf(z)));
            PUSH(&m, hue, how == BARE_PAINT || how == MANE ? v3(.7f, .7f, .7f) : v3(dark, dark, dark));
            PUSH(&m, a.length, how == CLEAR ? leastf(.006f, .5f * mostf(d - .002f, 0.f)) : how == MANE ? (over_ > .001f ? .012f : .006f) : .006f);
            for (int k = 0; k < 3; k++) PUSH(&m, dye, (uint8_t)(how == DYED ? (d < .0025f ? 20 : 200) : 180));
            if (i == UP_) continue;
            const uint32_t p = (uint32_t)(i * ACROSS + j), q = (uint32_t)(i * ACROSS + (j + 1) % ACROSS);
            PUSH(&m, a.f, ((Tri){{p, p + ACROSS, q + ACROSS}})); PUSH(&m, a.f, ((Tri){{p, q + ACROSS, q}}));
        }
        lay(&a, "v", a.v.p, a.v.n, 1, 3, 'f', 4);
        lay(&a, "f", a.f.p, a.f.n, 1, 3, 'u', 4);
        lay(&a, "hue", hue.p, hue.n, 1, 3, 'f', 4);
        lay(&a, "length", a.length.p, a.v.n, 1, 1, 'f', 4);
        lay(&a, "root", dye.p, a.v.n, 1, 3, 'u', 1);
        lay(&a, "tip", dye.p, a.v.n, 1, 3, 'u', 1);
        const Bytes file = import_npz_of(&m, a.all.p, a.all.n);
        const char *req = "{\"do\": \"coat\", \"tris\": 4000, \"strands\": 60000, \"real\": true}", *tells = "a line cut into the skin is hidden";
        const Done o = asked(&m, t, 4, req, &file, 1);
        if (o.why) SAY("a coat over a lid: %s", o.why);
        const Text said = jot_text(&m, o.d.say, false);
        if (!strstr(jot_word_of(&m, said), tells) != (how != PLAIN)) SAY("a coat over a lid, %d: %.900s", how, jot_word_of(&m, said));
        if (how == PLAIN) {
            Ball h = {.m = &m};
            static const char *const OF[] = {"hair_many", "hair_at", "hair_wide", "hair_color"};
            for (int k = 0; k < 4; k++) { const ImportArray *x = got(&o, OF[k]); PUSH(&m, h.all, *x); }
            const Bytes two[2] = {file, import_npz_of(&m, h.all.p, h.all.n)};
            const Done many = asked(&m, t, 4, "{\"do\": \"sunk\"}", two, 2), one_ = asked(&m, t, 1, "{\"do\": \"sunk\"}", two, 2);
            if (many.why || one_.why) SAY("sunk: %s", many.why ? many.why : one_.why);
            const char *x = jot_word_of(&m, jot_text(&m, many.d.say, false)), *y = jot_word_of(&m, jot_text(&m, one_.d.say, false));
            if (!strstr(x, tells) || strcmp(x, y)) SAY("sunk: %.400s, and on one thread %.400s", x, y);
            if (!asked(&m, t, 2, "{\"do\": \"sunk\"}", two, 1).why) SAY("sunk: done without hairs");
            uint32_t s = 5;
            for (int turn = 0; turn < 12; turn++) {
                const int k = turn % 4;
                ImportArray *x_ = &AT(h.all, k), kept = *x_;
                if (turn < 4) x_->rows -= 1 + next(&s) % 3;
                else {
                    const size_t size = kept.rows * kept.each * kept.size;
                    Shades odd = {0};
                    for (size_t n = 0; n < size; n++) PUSH(&m, odd, ((const uint8_t *)kept.p)[n]);
                    for (int n = 0; n < 40; n++) AT(odd, next(&s) % size) = (uint8_t)next(&s);
                    x_->p = odd.p;
                }
                const Bytes bad[2] = {file, import_npz_of(&m, h.all.p, h.all.n)};
                const Done b = asked(&m, t, 2, "{\"do\": \"sunk\"}", bad, 2);
                if (turn < 4 && !b.why) SAY("sunk: done with %s too short", OF[k]);
                *x_ = kept;
            }
        }
        mem_close(&m);
    }
    make_close(t);
}
int main(int argc, char **argv) {
    const int n = argc > 2 ? atoi(argv[2]) : 0;
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "jobs")) { jobs(4); nobody(); }
    else if (!strcmp(argv[1], "wrong")) refused();
    else if (!strcmp(argv[1], "boned")) boned(2);
    else if (!strcmp(argv[1], "told")) told();
    else if (!strcmp(argv[1], "drawn")) drawn();
    else if (!strcmp(argv[1], "coated")) { coated(); few(); undercoated(); haired(); }
    else if (!strcmp(argv[1], "furred")) furred();
    else if (!strcmp(argv[1], "whiskers")) whiskers();
    else if (!strcmp(argv[1], "sunken")) sunken();
    else if (!strcmp(argv[1], "sheets")) sheets();
    else if (!strcmp(argv[1], "facing")) facing(4);
    else if (!strcmp(argv[1], "spoilt")) spoilt((uint32_t)n);
    else if (!strcmp(argv[1], "race") && n > 0 && n < 9) {
        pthread_t t[8];
        for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, one, NULL)) return 1;
        for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    } else return 2;
    printf("%s: as it is to be\n", argv[1]);
}
