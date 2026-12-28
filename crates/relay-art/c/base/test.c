// What of a step's memory is kept: base/safe.h `mem_keep`; and work shared out within work that is shared out: `share`.
// run: 1
// run: 7
// threads: 3
#include "base/safe.h"
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>

typedef struct Node { struct Node *next; const char *word; uint32_t *in; size_t n; float salt[5]; } Node;
LIST(Node *, Nodes);
LIST(char, Chars);
LIST(uint32_t, Counts);
static _Thread_local uint64_t roll;
static uint32_t dice(uint32_t n) { roll = roll * 6364136223846793005u + 1442695040888963407u; return (uint32_t)(roll >> 33) % n; }
static void want(bool is, const char *what) { if (!is) { printf("not so: %s\n", what); exit(1); } }

static const char *word(Mem *m, uint32_t i) { Chars c = {0}; do PUSH(m, c, (char)('a' + i % 26)); while (i /= 26); PUSH(m, c, 0); return c.p; }
/// A chain of `n`, each with a word, and a place in the midst of a long list; and as much again that nobody is to have.
static Node *chain(Mem *m, uint32_t n) {
    Node *head = NULL; Counts all = {0};
    for (uint32_t i = 0; i < n * 4; i++) PUSH(m, all, i);
    for (uint32_t i = 0; i < n; i++) {
        size_t cap = 0, waste = 0; Node *x = mem_grow(m, NULL, &cap, 1, sizeof *x);
        *x = (Node){head, word(m, i), all.p + i * 4, 4, {(float)i, .5f, -1.f, 0.f, 3e30f}};
        head = x;
        char *w = mem_grow(m, NULL, &waste, 1 + dice(5000), 1);
        w[0] = 1;
    }
    return head;
}
static void look(const Node *x, uint32_t n) {
    Mem m; mem_open(&m);
    uint32_t many = 0;
    for (; x; x = x->next, many++) {
        const uint32_t i = n - 1 - many;
        want(!strcmp(x->word, word(&m, i)), "a word");
        want(x->in[0] == i * 4 && x->in[3] == i * 4 + 3 && x->salt[0] == (float)i, "what it points at");
    }
    want(many == n, "all of the chain");
    mem_close(&m);
}
typedef struct { Mem *m; Node *made[64]; } Many;
static void one(void *of, size_t from, size_t to) {
    Many *o = of;
    for (size_t i = from; i < to; i++) { Mem own; mem_open(&own); Node *x = chain(&own, 20); MEM_KEEP(o->m, &own, MEM_ROOT(x)); o->made[i] = x; }
}
/// Work within work: each piece adds what it is to its own place, `deep` levels down, on so many threads.
typedef struct { unsigned deep, threads; uint64_t sum[24]; } Level;
static void level(void *of, size_t from, size_t to) {
    Level *l = of;
    for (size_t i = from; i < to; i++) {
        l->sum[i] += i + 1;
        if (!l->deep || i % 3 == 1) continue;
        Level in = {.deep = l->deep - 1, .threads = l->threads};
        const size_t n = 5 + i % 19;
        share(n, 1 + i % 3, l->threads, level, &in);
        for (size_t k = 0; k < n; k++) l->sum[i] += in.sum[k];
    }
}
/// Two that wait for each other, so two threads have to be at them; shared out by the last of the work, when whoever did the rest has nothing to do.
typedef struct { atomic_int here; } Meet;
static void meets(void *of, size_t from, size_t to) {
    (void)from; (void)to;
    Meet *q = of;
    const time_t start = time(NULL);
    atomic_fetch_add(&q->here, 1);
    while (atomic_load(&q->here) < 2) want(time(NULL) - start < 60, "what a piece shares out is helped with");
}
static void last_long(void *of, size_t from, size_t to) { (void)of; (void)to; if (from != 1) return; Meet q = {0}; share(2, 1, 2, meets, &q); }

/// A list that is new to a large block holds nothing but zeroes, and one that grows into it what it had and then zeroes. Under the checkers no block waits;
/// this very part under them: `clang -std=gnu11 -DMEM_WAITS -O1 -g -fsanitize=thread -I. base/test.c base/safe.c -lm -pthread`, and address,undefined.
static void large(void *none, size_t from, size_t to) {
    (void)none;
    uint32_t x = (uint32_t)from * 7919 + 3;
    for (size_t round = from; round < to; round++) {
        Mem m;
        mem_open(&m);
        Counts new_ = {0}, grows = {0};
        const size_t n = (200000 + (x = x * 1664525u + 1013904223u) % 900000) * (round % 3 + 1);
        SIZED(&m, new_, n);
        for (size_t i = 0; i < n; i++) want(new_.p[i] == 0, "a large list begins with nothing in it");
        FILL(new_, UINT32_MAX);
        for (uint32_t i = 0; i < 300000; i++) PUSH(&m, grows, ~i);
        for (uint32_t i = 0; i < 300000; i++) want(AT(grows, i) == ~i, "a large list keeps what it had");
        const size_t had = grows.n;
        SIZED(&m, grows, had + n);
        for (size_t i = had; i < grows.n; i++) want(grows.p[i] == 0, "and has nothing beyond it");
        FILL(grows, UINT32_MAX);
        mem_close(&m);
        if (round % 8 == 7) mem_rest();
    }
}
int main(int many, char **words) {
    roll = many > 1 ? strtoull(words[1], NULL, 10) : 1;
    Mem m, own; mem_open(&m);
    Nodes all = {0}; Counts sizes = {0};
    for (int round = 0; round < 40; round++) {
        mem_open(&own);
        const uint32_t n = 1 + dice(round < 3 ? 3000 : 60); const char *why = word(&own, n); Node *x = chain(&own, n);
        const size_t was = mem_held(&m), had = mem_held(&own);
        MEM_KEEP(&m, &own, MEM_ROOT(x), MEM_ROOT(why));
        want(!strcmp(why, word(&m, n)), "the second root");
        want(mem_held(&m) - was < had || n < 2, "something goes");
        want(mem_held(&m) - was < (size_t)n * 300 + 700, "and all that nobody has");
        PUSH(&m, all, x);
        PUSH(&m, sizes, n);
        for (size_t i = 0; i < all.n; i++) look(all.p[i], sizes.p[i]);
    }
    // What was kept is the other's own: it grows there.
    mem_open(&own);
    Counts c = {0};
    for (uint32_t i = 0; i < 100; i++) PUSH(&own, c, i);
    MEM_KEEP(&m, &own, MEM_ROOT(c));
    for (uint32_t i = 100; i < 1000; i++) PUSH(&m, c, i);
    for (uint32_t i = 0; i < 1000; i++) want(AT(c, i) == i, "a list goes on");
    // Large blocks are used again, by one thread after another too.
    large(NULL, 0, 24);
    share(16, 1, 4, large, NULL);
    // In the midst of work: what is there still grows, by the one it began in.
    mem_open(&own);
    Counts d = {0};
    for (uint32_t round = 0; round < 30; round++) { for (uint32_t i = 0; i < 50; i++) PUSH(&own, d, round * 50 + i); chain(&own, 30); MEM_SIFT(&own, MEM_ROOT(d)); }
    for (uint32_t i = 0; i < 1500; i++) want(AT(d, i) == i, "a list goes on after");
    want(mem_held(&own) <= 4 * 1500 * 2, "and nothing else is there");
    mem_close(&own);
    // Nothing made, nothing kept, and a place just past the end.
    mem_open(&own); MEM_KEEP(&m, &own, MEM_ROOT(c));
    size_t had = mem_held(&m), cap = 0; uint32_t *end; const void *none = NULL;
    mem_open(&own); mem_grow(&own, NULL, &cap, 9, 4); MEM_KEEP(&m, &own, MEM_ROOT(none));
    want(mem_held(&m) == had, "nothing kept");
    mem_open(&own); cap = 0; end = mem_grow(&own, NULL, &cap, 8, 4); end += cap; MEM_KEEP(&m, &own, MEM_ROOT(end));
    want(end[-1] == 0, "the end of a list");
    // The most at once is told, whatever went since, and then counted anew.
    mem_most(); mem_open(&own); cap = 0; mem_grow(&own, NULL, &cap, 40 << 20, 1); mem_close(&own);
    want(mem_most() >= 40 << 20, "the most there was");
    want(mem_most() < 40 << 20, "counted anew");
    Many o = {.m = &m};
    share(64, 1, 4, one, &o);
    for (int i = 0; i < 64; i++) look(o.made[i], 20);
    mem_close(&m);
    Level sums = {.deep = 3, .threads = 1};
    share(24, 1, 1, level, &sums);
    for (int round = 0; round < 20; round++) {
        Level l = {.deep = 3, .threads = 2 + dice(6)};
        share(24, 1, l.threads, level, &l);
        for (int i = 0; i < 24; i++) want(l.sum[i] == sums.sum[i], "each piece once, however deep");
        share(2, 1, 2, last_long, NULL);
    }
    puts("base: what is reached stays, the rest goes; work within work is done once, and helped with");
    return 0;
}
