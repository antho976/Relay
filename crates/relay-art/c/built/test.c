// Finished assets as bytes and back, and made in a process of their own, for the tools that find memory errors and threads that clash (check.sh).
//   test back <recipe> <n>    each asset written and read again, the same; and n times spoilt: refused, or a mesh whose places are all there
//   test apart <recipe>       made here and by programs of their own, the same; one that stops says so, and the others are not hurt
//   test asked <n>            n times nonsense for such a program
//   test worker | bang        what `apart` starts: one asset; the same, but the first asset stops it
// run: back ../tests/whole/small.star 150
// run: apart ../tests/whole/small.star
// run: asked 60
// threads: apart ../tests/whole/small.star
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
static const char *stopped(void *of, Mem *m, const BuiltRecipe *r, const char *asset, const char *how) { (void)r; atomic_fetch_add((_Atomic int *)of, 1); return tree_fmt(m, "stopped: %s: %s", asset ? asset : "the recipe", how); }
static bool all(All *a, const char *path, const char *const *worker, _Atomic int *stops) {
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
    BuiltHow how = {.worker = worker, .stopped = stopped, .of = stops};
    return built_make(a->t, &a->m, &a->r, "../tests/whole", NULL, 0, &how, &a->ones, &a->w);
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
    _Atomic int stops = 0;
    uint32_t s = 9;
    size_t good = 0, assets = 0;
    if (!all(&a, path, NULL, &stops)) SAY("%u: %s\n", a.w.line, a.w.message);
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
/// Its bytes, without how long its pictures took.
static Bytes bytes_of(Mem *m, const Built *b) {
    Built o = *b;
    Bytes to = {0};
    o.maps.said.uv_ms = o.maps.said.bake_ms = o.maps.said.paint_ms = 0.f;
    if (o.maps.others.n || o.pieces.n) {
        MapsList l = {0};
        BuiltPieces p = {0};
        for (size_t i = 0; i < o.maps.others.n; i++) { Maps x = AT(o.maps.others, i); x.said.uv_ms = x.said.bake_ms = x.said.paint_ms = 0.f; PUSH(m, l, x); }
        for (size_t i = 0; i < o.pieces.n; i++) {
            Built *x = NEW(m, Built, *AT(o.pieces, i).is);
            x->maps.said.uv_ms = x->maps.said.bake_ms = x->maps.said.paint_ms = 0.f;
            PUSH(m, p, (BuiltPiece){x, AT(o.pieces, i).at});
        }
        o.maps.others = l;
        o.pieces = p;
    }
    built_write(m, &to, &o);
    return to;
}
static void apart(const char *path) {
    static const char *const WORKS[] = {"/proc/self/exe", "worker", NULL}, *const BANGS[] = {"/proc/self/exe", "bang", NULL}, *const NOBODY[] = {"/nowhere/at/all", NULL};
    All here, there, bang;
    _Atomic int stops = 0;
    if (!all(&here, path, NULL, &stops)) SAY("not made here: %s\n", here.w.message);
    if (!all(&there, path, WORKS, &stops)) SAY("not made there: %s\n", there.w.message);
    if (stops || here.ones.n != there.ones.n || !here.ones.n) SAY("%zu here, %zu there\n", here.ones.n, there.ones.n);
    for (size_t i = 0; i < here.ones.n; i++) {
        const Bytes a = bytes_of(&here.m, AT(here.ones, i).built), b = bytes_of(&there.m, AT(there.ones, i).built);
        if (a.n != b.n || memcmp(a.p, b.p, a.n)) SAY("%s is another when a program of its own makes it\n", AT(here.ones, i).name);
    }
    if (all(&bang, path, BANGS, &stops) || !stops || !strstr(bang.w.message, "stopped: ") || !strstr(bang.w.message, "a place that is not there")) SAY("one that stops is not told of: %s\n", bang.w.message ? bang.w.message : "nothing");
    done(&bang);
    const char *why = built_tried(here.t, &here.m, "small.star", here.r.text, &(BuiltHow){.worker = NOBODY});
    if (!why || !strstr(why, "No such file")) SAY("a program that is not there: %s\n", why ? why : "nothing");
    printf("%zu made apart, the same; one that stops is told of\n", here.ones.n);
    done(&here);
    done(&there);
}
static void asked(int many) {
    uint32_t s = 21;
    int refused = 0;
    for (int i = 0; i < many; i++) {
        int in = memfd_create("in", 0), out = memfd_create("out", 0);
        if (in < 0 || out < 0) SAY("no file in memory\n");
        Mem m;
        Bytes b = {0};
        mem_open(&m);
        static const char *const SAID[] = {"relay-art: make one asset 1", "a.star", "a = Asset(\"SM_A\")\na.box((1, 1, 1))\na.done()\n", "", ""};
        for (int k = 0; k < 5; k++) shelf_list(&m, &b, SAID[k], strlen(SAID[k]), 1);
        uint64_t which = i % 3 ? 0 : UINT64_MAX;
        uint32_t threads = 1;
        SHELF_ONE(&m, &b, which);
        SHELF_ONE(&m, &b, threads);
        if (i) for (uint32_t k = 1 + next(&s) % 3; k; k--) b.p[next(&s) % b.n] = (uint8_t)next(&s);
        if (i % 5 == 4) b.n = next(&s) % b.n;
        if (write(in, b.p, b.n) != (ssize_t)b.n) SAY("not written\n");
        lseek(in, 0, SEEK_SET);
        if (built_work(in, out)) refused++;
        close(in);
        close(out);
        mem_close(&m);
    }
    if (!refused || refused == many) SAY("%d of %d refused\n", refused, many);
    printf("%d asked, %d of them nonsense\n", many, refused);
}
/// What makes assets, and stops at one of them as a mistake in it would.
static int bang(void) {
    int in = memfd_create("in", 0);
    uint8_t last[12] = {0}, b[65536];
    size_t held = 0;
    for (ssize_t n; (n = read(0, b, sizeof b)) > 0;) {
        // Which asset it is stands before the threads, at the end.
        for (ssize_t i = n > 12 ? n - 12 : 0; i < n; i++) { memmove(last, last + 1, 11); last[11] = b[i]; }
        held += (size_t)n;
        if (write(in, b, (size_t)n) != n) return 3;
    }
    uint64_t which;
    memcpy(&which, last, 8);
    if (held >= 12 && !which) give_up("a place that is not there");
    lseek(in, 0, SEEK_SET);
    return built_work(in, 1);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "worker")) return built_work(0, 1);
    if (argc == 2 && !strcmp(argv[1], "bang")) return bang();
    if (argc == 4 && !strcmp(argv[1], "back")) back(argv[2], atoi(argv[3]));
    else if (argc == 3 && !strcmp(argv[1], "apart")) apart(argv[2]);
    else if (argc == 3 && !strcmp(argv[1], "asked")) asked(atoi(argv[2]));
    else return 2;
    return 0;
}
