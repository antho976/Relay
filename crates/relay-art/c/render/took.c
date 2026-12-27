// See took.h.
#include "render/took.h"
#include "base/vec.h"
#include <stdio.h>
#include <stdlib.h>

/// A picture that is there sooner than this says nothing of its time.
#define SLOW 5.
LIST(char, Chars);

static int64_t order(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static int by_name(Text a, Text b) {
    size_t n = a.n < b.n ? a.n : b.n;
    int c = n ? memcmp(a.p, b.p, n) : 0;
    return c ? c : a.n < b.n ? -1 : a.n > b.n;
}
static int most_first(const void *a, const void *b) {
    const Spent *p = a, *q = b;
    int64_t x = order(p->seconds), y = order(q->seconds);
    return x != y ? (x > y ? -1 : 1) : by_name(p->name, q->name);
}
static void put_n(Mem *m, Chars *to, const char *p, size_t n) { size_t at = to->n; SIZED(m, *to, at + n); copy(to->p + at, p, n); }
static void put(Mem *m, Chars *to, const char *p) { put_n(m, to, p, strlen(p)); }
/// So many seconds, short; or a share.
static void put_time(Mem *m, Chars *to, double x) { char c[400]; snprintf(c, sizeof c, x >= 9.95 ? "%.0f" : "%.1f", x); put(m, to, c); }
static void put_part(Mem *m, Chars *to, double x) { char c[400]; snprintf(c, sizeof c, "%.0f%%", x * 100.); put(m, to, c); }

void took_open(Took *t, Mem *m) { *t = (Took){.m = m}; if (pthread_mutex_init(&t->lock, NULL)) give_up("no lock"); }
void took_close(Took *t) { pthread_mutex_destroy(&t->lock); }
void took_add(Took *t, Lap lap, double seconds) {
    pthread_mutex_lock(&t->lock);
    SPOT(t->laps, lap) += seconds;
    SPOT(t->has, lap) = true;
    pthread_mutex_unlock(&t->lock);
}
void took_met(Took *t, const double *spent, const Text *names, size_t n) {
    pthread_mutex_lock(&t->lock);
    for (size_t i = 0; i < n; i++) if (spent[i] > 0.) {
        Text name = i ? names[i - 1] : (Text){"what is behind it all", 21};
        size_t at = 0;
        int c = 1;
        while (at < t->by.n && (c = by_name(t->by.p[at].name, name)) < 0) at++;
        if (at == t->by.n || c) {
            Chars own = {0};
            put_n(t->m, &own, name.p, name.n);
            PUSH(t->m, t->by, (Spent){0});
            for (size_t k = t->by.n - 1; k > at; k--) AT(t->by, k) = AT(t->by, k - 1);
            AT(t->by, at) = (Spent){{own.p, own.n}, 0.};
        }
        AT(t->by, at).seconds += spent[i];
    }
    pthread_mutex_unlock(&t->lock);
}

/// The three most of many, each with how much, and none that is nothing much. False: there is none.
static bool put_most(Mem *m, Chars *to, const char *before, Spents all, double least_, void (*say)(Mem *, Chars *, double)) {
    size_t n = 0;
    for (size_t i = 0; i < all.n; i++) if (all.p[i].seconds >= least_) all.p[n++] = all.p[i];
    if (!n) return false;
    qsort(all.p, n, sizeof *all.p, most_first);
    for (size_t i = 0; i < n && i < 3; i++) {
        put(m, to, i ? ", " : before);
        put_n(m, to, all.p[i].name.p, all.p[i].name.n);
        put(m, to, " ");
        say(m, to, all.p[i].seconds);
    }
    return true;
}
bool took_said(Mem *m, Took *t, double all, double made, const Spent *things, size_t n, bool draft, Text *out) {
    static const char *const words[TOOK_LAPS] = {"setting up", "light and air", "metering", "drawing", "on the card", "cleaning", "finishing"};
    if (all < SLOW) return false;
    Mem own;
    mem_open(&own);
    Chars o = {0};
    put_time(m, &o, all);
    put(m, &o, " s: ");
    bool first = true;
    if (made > all * .02) {
        Spents who = {0};
        for (size_t i = 0; i < n; i++) PUSH(&own, who, things[i]);
        put_time(m, &o, made);
        put(m, &o, " making things");
        if (put_most(m, &o, " (", who, made * .05, put_time)) put(m, &o, ": kept, not made again until changed)");
        first = false;
    }
    pthread_mutex_lock(&t->lock);
    double whole_ = 0.;
    for (size_t i = 0; i < t->by.n; i++) whole_ += t->by.p[i].seconds;
    whole_ = most(whole_, 1e-9);
    for (int i = 0; i < TOOK_LAPS; i++) if (t->has[i] && t->laps[i] > all * .02) {
        if (!first) put(m, &o, ", ");
        first = false;
        put_time(m, &o, t->laps[i]);
        put(m, &o, " ");
        put(m, &o, words[i]);
        if (i != TOOK_RAYS) continue;
        Spents who = {0};
        for (size_t k = 0; k < t->by.n; k++) PUSH(&own, who, (Spent){t->by.p[k].name, t->by.p[k].seconds / whole_});
        if (put_most(m, &o, " (", who, .05, put_part)) put(m, &o, ")");
    }
    pthread_mutex_unlock(&t->lock);
    if (!draft) put(m, &o, ". draft=True is a quick look");
    mem_close(&own);
    *out = (Text){o.p, o.n};
    return true;
}
