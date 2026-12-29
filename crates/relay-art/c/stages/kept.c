// All states of one thing, and the clip through them, are of one cut and one fall: that is made once and kept while others ask for the same.
#include "stages/in.h"
#include <pthread.h>

typedef struct { uint64_t a, b; } Key;
typedef struct { Key key; bool open, making; unsigned held; uint64_t when; Mem mem; StagesBits bits; StagesMoves moves; StagesWhy why; } Work;
enum { WORKS = 3 };
static Work works[WORKS];
static uint64_t asked;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t made = PTHREAD_COND_INITIALIZER;

static void told(Key *k, const void *p, size_t n) {
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i += 8) {
        uint64_t x = 0;
        for (size_t c = 0; c < 8 && i + c < n; c++) x |= (uint64_t)b[i + c] << (c * 8);
        k->a = stirred(k->a ^ x);
        k->b = stirred(k->b + x * 0x9E3779B97F4A7C15u);
    }
    k->a = stirred(k->a ^ n);
}
/// All that the cut and the fall look at; not the step, of which all are made, nor on how many threads.
static Key key_of(const StagesOf *of, const StagesHow *how) {
    Key k = {1, 2};
    const Mesh *w = of->whole;
    told(&k, w->at.p, w->at.n * sizeof *w->at.p);
    told(&k, w->corners.p, w->corners.n * sizeof *w->corners.p);
    told(&k, w->from.p, w->from.n * sizeof *w->from.p);
    for (size_t i = 0; i < w->layers.n; i++) {
        const Layer *l = &w->layers.p[i];
        const void *p = l->data.kind == OF_F32 ? (const void *)l->data.f32.p : l->data.kind == OF_V2 ? (const void *)l->data.v2.p : l->data.kind == OF_V3 ? (const void *)l->data.v3.p : l->data.kind == OF_RGBA8 ? (const void *)l->data.rgba.p : (const void *)l->data.u32.p;
        static const size_t WIDE[] = {[OF_F32] = 4, [OF_V2] = 8, [OF_V3] = 12, [OF_RGBA8] = 4, [OF_U32] = 4};
        told(&k, l->name, strlen(l->name));
        told(&k, &l->by, sizeof l->by);
        told(&k, p, data_len(&l->data) * WIDE[l->data.kind]);
    }
    for (size_t i = 0; i < of->mats.n; i++) told(&k, of->mats.p[i], strlen(of->mats.p[i]));
    for (size_t i = 0; i < of->parts.n; i++) told(&k, of->parts.p[i], strlen(of->parts.p[i]));
    told(&k, of->inner.p, of->inner.n * sizeof *of->inner.p);
    told(&k, of->what.p, of->what.n * sizeof *of->what.p);
    const uint64_t whole_[] = {of->more, (uint64_t)how->kind, how->steps, how->seed};
    const double real[] = {how->much, how->rubble, how->at.c[0], how->at.c[1], how->at.c[2], how->axis.c[0], how->axis.c[1], how->axis.c[2], how->slide.c[0], how->slide.c[1], how->slide.c[2], how->turn};
    told(&k, whole_, sizeof whole_);
    told(&k, real, sizeof real);
    return k;
}
/// A mesh of another memory in this one, its layers' names too.
static Mesh brought(Mem *m, const Mesh *of) {
    static const char *const NAMES[] = {"uv", "mat", "part", "wear", "rand", "normal", "inner"};
    Mesh o = mesh_copy(m, of);
    for (size_t i = 0; i < o.layers.n; i++) {
        const char *was = o.layers.p[i].name, *now = NULL;
        for (size_t k = 0; k < sizeof NAMES / sizeof *NAMES; k++) if (!strcmp(was, NAMES[k])) now = NAMES[k];
        if (!now) { struct { char *p; size_t n, cap; } b = {0}; for (size_t k = 0; k <= strlen(was); k++) PUSH(m, b, was[k]); now = b.p; }
        o.layers.p[i].name = now;
    }
    return o;
}
static void copied(Mem *m, const StagesBits *b, const StagesMoves *v, uint32_t steps, StagesBits *bits, StagesMoves *moves) {
    *bits = *b;
    bits->all = (StagesBitList){0};
    for (size_t i = 0; i < b->all.n; i++) { StagesBit one = b->all.p[i]; one.mesh = brought(m, &b->all.p[i].mesh); PUSH(m, bits->all, one); }
    for (uint32_t i = 0; i <= steps && i < STAGES_MOST + 2; i++) { bits->still[i] = brought(m, &b->still[i]); bits->metal[i] = brought(m, &b->metal[i]); }
    *moves = *v;
    moves->poses = (StagesPoses){0};
    SIZED(m, moves->poses, v->poses.n);
    copy(moves->poses.p, v->poses.p, v->poses.n * sizeof *v->poses.p);
}
StagesWhy stages_kept(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves, StagesWhy (*make)(Mem *, const StagesOf *, const StagesHow *, StagesBits *, StagesMoves *)) {
    const Key key = key_of(of, how);
    StagesHow all = *how;
    all.step = how->steps;
    int at;
    pthread_mutex_lock(&lock);
    for (;;) {
        at = -1;
        for (int i = 0; i < WORKS; i++) if (works[i].open && works[i].key.a == key.a && works[i].key.b == key.b) at = i;
        if (at < 0 || !works[at].making) break;
        pthread_cond_wait(&made, &lock);
    }
    if (at < 0) {
        // The one asked for longest ago goes first, and none that is being made or looked at.
        for (int i = 0; i < WORKS; i++) if (!works[i].held && (at < 0 || works[i].when < works[at].when)) at = i;
        if (at < 0) { pthread_mutex_unlock(&lock); return make(m, of, &all, bits, moves); }
        Work *w = &works[at];
        if (w->open) mem_close(&w->mem);
        mem_open(&w->mem);
        w->open = w->making = true;
        w->held = 1;
        w->key = key;
        pthread_mutex_unlock(&lock);
        StagesBits b;
        StagesMoves v;
        const StagesWhy why = make(&w->mem, of, &all, &b, &v);
        pthread_mutex_lock(&lock);
        w->bits = b; w->moves = v; w->why = why;
        w->making = false;
        pthread_cond_broadcast(&made);
    } else works[at].held++;
    Work *w = &works[at];
    w->when = ++asked;
    pthread_mutex_unlock(&lock);
    const StagesWhy why = w->why;
    if (!why) copied(m, &w->bits, &w->moves, how->steps, bits, moves);
    pthread_mutex_lock(&lock);
    w->held--;
    pthread_mutex_unlock(&lock);
    return why;
}
