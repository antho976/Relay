#include "safe.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/// `of`: whose it is. A list grown by another `Mem` than its own, or one that begins within somebody else's memory, would spoil the chain
/// of both and be freed twice: it stops the program here, before anything is written.
struct Block { Block *before, *after; Mem *of; size_t bytes; _Alignas(16) unsigned char room[]; };

// How much all of them hold, and the most they ever held at once: each thread tells of it by the megabyte, for a million small ones an instant.
static atomic_llong in_all, most_ever;
static _Thread_local long long untold;
static inline void counted(long long bytes) {
    untold += bytes;
    if (untold < 1 << 20 && untold > -(1 << 20)) return;
    long long now_ = atomic_fetch_add_explicit(&in_all, untold, memory_order_relaxed) + untold, was = atomic_load_explicit(&most_ever, memory_order_relaxed);
    untold = 0;
    while (now_ > was && !atomic_compare_exchange_weak_explicit(&most_ever, &was, now_, memory_order_relaxed, memory_order_relaxed)) {}
}
size_t mem_most(void) { const long long n = atomic_exchange(&most_ever, atomic_load(&in_all)); return n > 0 ? (size_t)n : 0; }

void mem_open(Mem *m) { m->all = NULL; if (pthread_mutex_init(&m->lock, NULL)) give_up("no lock to be had"); }

void mem_close(Mem *m) {
    for (Block *b = m->all; b;) { Block *next = b->after; counted(-(long long)b->bytes); free(b); b = next; }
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

size_t mem_held(Mem *m) {
    size_t n = 0;
    pthread_mutex_lock(&m->lock);
    for (const Block *b = m->all; b; b = b->after) n += b->bytes;
    pthread_mutex_unlock(&m->lock);
    return n;
}

typedef struct { Block **p; uint64_t *seen; size_t n; uintptr_t low, high; Block **todo; size_t left; } Sieve;
/// By where they lie: places have 47 bits, the lowest four nothing, so four rounds of twelve.
static void by_place(Block **p, Block **by, size_t n) {
    static const int BITS = 12;
    size_t many[1 << 12];
    for (int round = 0; round < 4; round++) {
        const int down = 4 + round * BITS;
        memset(many, 0, sizeof many);
        for (size_t i = 0; i < n; i++) many[(uintptr_t)p[i] >> down & 4095]++;
        for (size_t i = 0, sum = 0; i < 4096; i++) { const size_t k = many[i]; many[i] = sum; sum += k; }
        for (size_t i = 0; i < n; i++) by[many[(uintptr_t)p[i] >> down & 4095]++] = p[i];
        Block **t = p; p = by; by = t;
    }
}
/// Every word of a stretch that is a place in one of the blocks has that block looked through too. Words nobody wrote are read: they do no harm.
#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
__attribute__((no_sanitize("memory")))
#endif
#endif
static void reach(Sieve *s, const void *from, size_t bytes) {
    typedef uintptr_t __attribute__((may_alias)) Word;
    const uintptr_t start = ((uintptr_t)from + sizeof(Word) - 1) / sizeof(Word) * sizeof(Word), end = (uintptr_t)from + bytes;
    for (uintptr_t at = start; at + sizeof(Word) <= end; at += sizeof(Word)) {
        const uintptr_t w = *(const Word *)at;
        if (w - s->low > s->high - s->low) continue;
        size_t a = 0, b = s->n;
        while (b - a > 1) { const size_t mid = a + (b - a) / 2; if ((uintptr_t)s->p[mid]->room <= w) a = mid; else b = mid; }
        Block *is = s->p[a];
        if (w < (uintptr_t)is->room || w - (uintptr_t)is->room > is->bytes || s->seen[a / 64] >> a % 64 & 1) continue;
        s->seen[a / 64] |= (uint64_t)1 << a % 64;
        s->todo[s->left++] = is;
    }
}
void mem_sift(Mem *m, const MemRoot *roots, size_t n) {
    Sieve s = {0};
    for (Block *b = m->all; b; b = b->after) s.n++;
    if (!s.n) return;
    s.p = malloc(s.n * sizeof *s.p); s.todo = malloc(s.n * sizeof *s.todo); s.seen = calloc(s.n / 64 + 1, sizeof *s.seen);
    if (!s.p || !s.todo || !s.seen) give_up("out of memory");
    size_t i = 0;
    for (Block *b = m->all; b; b = b->after) s.p[i++] = b;
    by_place(s.p, s.todo, s.n);
    s.low = (uintptr_t)s.p[0]->room;
    s.high = (uintptr_t)s.p[s.n - 1]->room + s.p[s.n - 1]->bytes;
    for (i = 0; i < n; i++) reach(&s, roots[i].p, roots[i].bytes);
    while (s.left) { const Block *b = s.todo[--s.left]; reach(&s, b->room, b->bytes); }
    // What was reached is chained anew, the rest goes.
    Block *all = NULL;
    for (i = 0; i < s.n; i++) {
        Block *b = s.p[i];
        if (!(s.seen[i / 64] >> i % 64 & 1)) { counted(-(long long)b->bytes); free(b); continue; }
        b->before = NULL;
        b->after = all;
        if (all) all->before = b;
        all = b;
    }
    m->all = all;
    free(s.p); free(s.todo); free(s.seen);
}
void mem_keep(Mem *to, Mem *from, const MemRoot *roots, size_t n) {
    mem_sift(from, roots, n);
    mem_over(to, from);
    mem_close(from);
}

void *mem_grow(Mem *m, void *old, size_t *cap, size_t want, size_t size) {
    // Most lists are short and there are millions: a few to begin with, one of what is large.
    size_t more = *cap ? *cap * 2 : size <= 1024 ? 4 : 1, bytes;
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
    b->bytes = bytes;
    b->before = NULL;
    b->after = m->all;
    if (m->all) m->all->before = b;
    m->all = b;
    pthread_mutex_unlock(&m->lock);
    counted((long long)bytes - (was ? (long long)was->bytes : 0));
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
