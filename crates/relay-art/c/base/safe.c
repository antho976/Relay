#include "safe.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/// `of`: whose it is. A list grown by another `Mem` than its own, or one that begins within somebody else's memory, would spoil the chain
/// of both and be freed twice: it stops the program here, before anything is written.
struct Block { Block *before, *after; Mem *of; _Alignas(16) unsigned char room[]; };

void mem_open(Mem *m) { m->all = NULL; if (pthread_mutex_init(&m->lock, NULL)) give_up("no lock to be had"); }

void mem_close(Mem *m) {
    for (Block *b = m->all; b;) { Block *next = b->after; free(b); b = next; }
    m->all = NULL;
    pthread_mutex_destroy(&m->lock);
}

void mem_over(Mem *to, Mem *from) {
    Block *all = from->all, *last = NULL;
    from->all = NULL;
    for (Block *b = all; b; b = b->after) { b->of = to; last = b; }
    if (!last) return;
    pthread_mutex_lock(&to->lock);
    last->after = to->all;
    if (to->all) to->all->before = last;
    to->all = all;
    pthread_mutex_unlock(&to->lock);
}

void *mem_grow(Mem *m, void *old, size_t *cap, size_t want, size_t size) {
    size_t more = *cap < 8 ? 16 : *cap * 2, bytes;
    if (more < want) more = want;
    if (__builtin_mul_overflow(more, size, &bytes) || bytes > SIZE_MAX / 2) give_up("a list longer than memory");
    Block *was = old ? (Block *)((unsigned char *)old - offsetof(Block, room)) : NULL;
    if (was && was->of != m) give_up("a list grown in another memory than its own");
    // The new one is made and known before the old one goes, so a list is never without its memory.
    // With nothing to carry over the zeroes come from the system, which for a long list has them ready.
    Block *b = was ? malloc(sizeof(Block) + bytes) : calloc(1, sizeof(Block) + bytes);
    if (!b) give_up("out of memory");
    if (was) {
        size_t had = *cap * size;
        memcpy(b->room, was->room, had);
        memset(b->room + had, 0, bytes - had);
    }
    pthread_mutex_lock(&m->lock);
    if (was) {
        if (was->before) was->before->after = was->after; else m->all = was->after;
        if (was->after) was->after->before = was->before;
    }
    b->of = m;
    b->before = NULL;
    b->after = m->all;
    if (m->all) m->all->before = b;
    m->all = b;
    pthread_mutex_unlock(&m->lock);
    free(was);
    *cap = more;
    return b->room;
}

void out_of_list(const char *file, int line, size_t at, size_t n) {
    fprintf(stderr, "%s:%d: place %zu of a list of %zu\n", file, line, at, n);
    abort();
}
void give_up(const char *why) { fprintf(stderr, "relay-art, C: %s\n", why); abort(); }

// ---- threads: one set for the program. Who finds it at work does their own alone, so calls side by side never wait.
enum { MOST = 64, SPIN = 3000 };
static pthread_mutex_t turn = PTHREAD_MUTEX_INITIALIZER, lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER, done = PTHREAD_COND_INITIALIZER;
static atomic_ulong count;
static unsigned workers;
static struct { Job job; void *of; size_t n, grain, pieces; unsigned free, busy; bool open; } now;
static atomic_size_t next;

static void pieces(Job job, void *of, size_t n, size_t grain, size_t all) {
    for (size_t i; (i = atomic_fetch_add(&next, 1)) < all;) { size_t to = (i + 1) * grain; job(of, i * grain, to < n ? to : n); }
}

static void *work(void *none) {
    (void)none;
    unsigned long seen = 0;
    for (;;) {
        for (int i = 0; i < SPIN && atomic_load(&count) == seen; i++) __builtin_ia32_pause();
        pthread_mutex_lock(&lock);
        while (atomic_load(&count) == seen) pthread_cond_wait(&wake, &lock);
        seen = atomic_load(&count);
        bool mine = now.open && now.free;
        __typeof__(now) w = now;
        if (mine) { now.free--; now.busy++; }
        pthread_mutex_unlock(&lock);
        if (!mine) continue;
        pieces(w.job, w.of, w.n, w.grain, w.pieces);
        pthread_mutex_lock(&lock);
        if (!--now.busy) pthread_cond_signal(&done);
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

void share(size_t n, size_t grain, unsigned threads, Job job, void *of) {
    if (!n) return;
    if (!grain) grain = 1;
    size_t all = (n - 1) / grain + 1;
    if (threads > MOST) threads = MOST;
    if (all < 2 || threads < 2 || pthread_mutex_trylock(&turn)) {
        for (size_t i = 0; i < n; i += grain) job(of, i, n - i < grain ? n : i + grain);
        return;
    }
    pthread_mutex_lock(&lock);
    while (workers < threads - 1) {
        pthread_t t;
        if (pthread_create(&t, NULL, work, NULL)) break;
        pthread_detach(t);
        workers++;
    }
    now.job = job; now.of = of; now.n = n; now.grain = grain; now.pieces = all;
    now.free = threads - 1 < all - 1 ? threads - 1 : (unsigned)(all - 1);
    now.busy = 0; now.open = true;
    atomic_store(&next, 0);
    atomic_fetch_add(&count, 1);
    pthread_cond_broadcast(&wake);
    pthread_mutex_unlock(&lock);
    pieces(job, of, n, grain, all);
    pthread_mutex_lock(&lock);
    now.open = false;
    while (now.busy) pthread_cond_wait(&done, &lock);
    pthread_mutex_unlock(&lock);
    pthread_mutex_unlock(&turn);
}

#ifdef MEM_STRICT
void mem_whose(const Mem *m, const void *p, const char *file, int line) {
    if (((const Block *)((const unsigned char *)p - offsetof(Block, room)))->of == m) return;
    fprintf(stderr, "%s:%d: ", file, line);
    give_up("a list of another memory than the one it is grown in");
}
#endif
