// Finished assets as bytes and back, for the tools that find memory errors and threads that clash (check.sh).
//   test back <recipe> <n>    each asset written and read again, the same; and n times spoilt: refused, or a mesh whose places are all there
//   test within               a ball in a ball, hundreds of metres and kilometres out: it is in it, and that is found in the end
// run: back ../tests/whole/small.star 150
// run: within
// threads: back ../tests/whole/small.star 5
#define _GNU_SOURCE
#include "built/built.h"
#include "paint/shelf.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
typedef struct { Mem m; MakeTool *t; BuiltRecipe r; BuiltOnes ones; MakeWrong w; } All;
static bool all(All *a, const char *path) {
    Bytes b = {0};
    Wrong w;
    mem_open(&a->m);
    a->ones = (BuiltOnes){0};
    a->w = (MakeWrong){0};
    a->t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&a->m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&a->m, b, 0);
    b.n--;
    if (!built_read(a->t, &a->m, "small.star", (const char *)b.p, b.n, &a->r, &a->w)) SAY("%u: %s\n", a->w.line, a->w.message);
    return built_make(a->t, &a->m, &a->r, "../tests/whole", NULL, 0, NULL, &a->ones, &a->w);
}
static void done(All *a) { make_close(a->t); mem_close(&a->m); }
/// Everything of it is there to be used.
static size_t used(Mem *m, const Built *b) {
    size_t n = b->glb.n;
    for (size_t i = 0; i < b->mesh.corners.n; i++) n += (size_t)(AT(b->mesh.at, AT(b->mesh.corners, i)).c[0] < 0.f);
    for (size_t f = 0; f < faces_of(&b->mesh); f++) n += AT(b->mesh.from, f + 1) - AT(b->mesh.from, f);
    BuiltLooks l = built_looks(m, &b->mesh);
    return n + l.n;
}
static void back(const char *path, int many) {
    All a;
    uint32_t s = 9;
    size_t good = 0, assets = 0;
    if (!all(&a, path)) SAY("%u: %s\n", a.w.line, a.w.message);
    for (size_t i = 0; i < a.ones.n; i++) {
        const Built *b = AT(a.ones, i).built;
        Mem m;
        Bytes said = {0}, again = {0};
        mem_open(&m);
        built_write(&m, &said, b);
        Built *o = NEW(&m, Built, {0});
        if (!built_back(&m, said.p, said.n, &b->stuffs, 2, o)) SAY("%s does not come back\n", b->name);
        built_write(&m, &again, o);
        if (again.n != said.n || memcmp(again.p, said.p, said.n) || used(&m, o) != used(&m, b)) SAY("%s comes back as another\n", b->name);
        assets++;
        for (int k = 0; k < many; k++) {
            Mem own;
            Bytes x = {0};
            mem_open(&own);
            size_t n = k % 3 == 2 ? next(&s) % (said.n + 1) : said.n;
            SIZED(&own, x, n);
            copy(x.p, said.p, n);
            for (uint32_t c = 1 + next(&s) % 4; n && c; c--) x.p[next(&s) % (next(&s) % 2 && n > 400 ? 400 : n)] = (uint8_t)(next(&s) % 2 ? 255 : next(&s));
            Built *z = NEW(&own, Built, {0});
            if (built_back(&own, x.p, n, &b->stuffs, 1, z)) { good++; used(&own, z); }
            mem_close(&own);
        }
        mem_close(&m);
    }
    if (!assets) SAY("nothing was made\n");
    done(&a);
    printf("%zu assets come back, %zu of %zu spoilt ones are taken\n", assets, good, assets * (size_t)many);
}
static void within_(void) {
    size_t n = 0;
    for (int out = 0; out < 6; out++) for (int turn = 0; turn < 40; turn++) {
        static const float FAR[6] = {0.f, 600.f, 1500.f, 3000.f, 5000.f, 9000.f};
        enum { ROUND = 9, HIGH = 6 };
        Mem m;
        Mesh o = {0};
        Ids part = {0};
        mem_open(&m);
        PUSH(&m, o.from, 0);
        for (uint32_t b = 0; b < 2; b++) {
            const float r = b ? 1.f : 3.f, by = (float)turn * .037f;
            const uint32_t first = (uint32_t)o.at.n;
            for (int j = 0; j <= HIGH; j++) for (int i = 0; i < ROUND; i++) {
                const float a = ((float)i + by) / (float)ROUND * 6.2831853f, e = (float)j / (float)HIGH * 3.14159265f;
                PUSH(&m, o.at, v3(r * sinf(e) * cosf(a) + FAR[out], r * sinf(e) * sinf(a) - FAR[out] * .3f, r * cosf(e) + by + FAR[out]));
            }
            for (uint32_t j = 0; j < HIGH; j++) for (uint32_t i = 0; i < ROUND; i++) {
                const uint32_t a = first + j * ROUND + i, c = first + j * ROUND + (i + 1) % ROUND;
                PUSH(&m, o.corners, a); PUSH(&m, o.corners, a + ROUND); PUSH(&m, o.corners, c + ROUND); PUSH(&m, o.corners, c);
                PUSH(&m, o.from, (uint32_t)o.corners.n);
                PUSH(&m, part, b);
            }
        }
        BuiltParts p = built_parts(&m, &o, &part, 2);
        alarm(20);
        const float gap = built_gap(&m, &p, 0, 1, 0.f);
        alarm(0);
        if (gap != 0.f) SAY("a ball in a ball, %g m out, turn %d, is %g m off it\n", (double)FAR[out], turn, (double)gap);
        n++;
        mem_close(&m);
    }
    printf("%zu balls are in their balls\n", n);
}
/// Its bytes, without how long its pictures took.
int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "back")) back(argv[2], atoi(argv[3]));
    else if (argc == 2 && !strcmp(argv[1], "within")) within_();
    else return 2;
    return 0;
}
