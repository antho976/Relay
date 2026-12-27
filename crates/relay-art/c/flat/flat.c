// The six things done with flat outlines (manifold-rust's cross_section_ops.rs, over clipper2-rust's clipper.rs): put on a grid, swept, put back.
#include "flat/flat.h"
#include "flat/in.h"
#include "solid/body.h"

#define FINE 0x1p27                              // steps to one of what is joined, cut and taken apart
#define GROWS 1e8                                // and of what is grown
typedef struct { Mem own; Clip c; Loops a, b, out; } Work;

/// False: a point is off the grid, and then none is there.
static bool gridded(Mem *mem, Flats of, double steps, Loops *to) {
    double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX};
    size_t all = 0;
    for (size_t i = 0; i < of.n; i++) {
        D2s l = AT(of, i);
        all += l.n;
        for (size_t k = 0; k < l.n; k++) for (int j = 0; j < 2; j++) {
            double x = l.p[k].c[j];
            if (x < lo[j]) lo[j] = x;
            if (x > hi[j]) hi[j] = x;
        }
    }
    for (int j = 0; j < 2; j++) if (lo[j] * steps < -0x1p61 || hi[j] * steps > 0x1p61) return false;
    if (all >= NONE) give_up("outlines of more points than can be numbered");
    SIZED(mem, to->at, all);
    SIZED(mem, to->end, of.n);
    size_t n = 0;
    for (size_t i = 0; i < of.n; i++) {
        D2s l = of.p[i];
        for (size_t k = 0; k < l.n; k++) AT(to->at, n++) = (Pt){near_away(l.p[k].c[0] * steps), near_away(l.p[k].c[1] * steps)};
        AT(to->end, i) = (uint32_t)n;
    }
    return true;
}
static void put_back(Mem *mem, const Pts *at, size_t from, size_t n, double step, Flats *to) {
    D2s l = {0};
    SIZED(mem, l, n);
    const Pt *p = SPAN(*at, from, n);
    for (size_t i = 0; i < n; i++) l.p[i] = (D2){{(double)p[i].x * step, (double)p[i].y * step}};
    PUSH(mem, *to, l);
}
static Flats all_back(Mem *mem, const Loops *r, double step) {
    Flats o = {0};
    for (size_t i = 0; i < r->end.n; i++) { size_t from = ring_from(r, i); put_back(mem, &r->at, from, AT(r->end, i) - from, step, &o); }
    return o;
}
/// The loops of `a`, those of `b` taken away. Close `w->own` after.
static bool worked(Work *w, Flats a, const Flats *b, bool tree) {
    mem_open(&w->own);
    w->c = (Clip){.mem = &w->own, .keeps = true, .tree = tree, .minus = b};
    w->a = w->b = w->out = (Loops){0};
    if (gridded(&w->own, a, FINE, &w->a)) flat_put(&w->c, &w->a, false);
    if (b && gridded(&w->own, *b, FINE, &w->b)) flat_put(&w->c, &w->b, true);
    return flat_run(&w->c, &w->out);
}
static void ring_back(Mem *mem, const Work *w, uint32_t node, Flats *to) {
    const Ring *r = &AT(w->c.ring, AT(w->c.node, node).ring);
    put_back(mem, &w->c.drawn, r->from, r->n, 1. / FINE, to);
}

static Flats clean(void *of, Mem *mem, Flats loops) {
    (void)of;
    Work w;
    Flats o = {0};
    if (worked(&w, loops, NULL, false)) o = all_back(mem, &w.out, 1. / FINE);
    mem_close(&w.own);
    return o;
}
static Flats less(void *of, Mem *mem, Flats a, Flats b) {
    (void)of;
    Work w;
    Flats o = {0};
    if (worked(&w, a, &b, false)) o = all_back(mem, &w.out, 1. / FINE);
    mem_close(&w.own);
    return o;
}
static Flats copied(Mem *mem, Flats a) {
    Flats o = {0};
    for (size_t i = 0; i < a.n; i++) {
        D2s l = {0};
        SIZED(mem, l, AT(a, i).n);
        copy(l.p, a.p[i].p, l.n * sizeof *l.p);
        PUSH(mem, o, l);
    }
    return o;
}
static Regions apart(void *of, Mem *mem, Flats a) {
    (void)of;
    Regions o = {0};
    if (a.n < 2) { PUSH(mem, o, copied(mem, a)); return o; }
    Work w;
    if (worked(&w, a, NULL, true)) {
        const Nodes *t = &w.c.node;
        Ids wait = {0};
        for (uint32_t i = AT(*t, 0).first; i != NONE; i = AT(*t, i).next) PUSH(&w.own, wait, i);
        while (wait.n) {
            uint32_t i = wait.p[--wait.n];
            Flats one = {0};
            ring_back(mem, &w, i, &one);
            for (uint32_t h = AT(*t, i).first; h != NONE; h = AT(*t, h).next) {
                ring_back(mem, &w, h, &one);
                for (uint32_t k = AT(*t, h).first; k != NONE; k = AT(*t, k).next) PUSH(&w.own, wait, k);
            }
            PUSH(mem, o, one);
        }
    }
    mem_close(&w.own);
    return o;
}

// ---- simpler
static double area_of(D2s l) {
    if (l.n < 3) return 0.;
    double a = 0.;
    D2 p = l.p[l.n - 1];
    for (size_t i = 0; i < l.n; i++) {
        D2 q = l.p[i];
        a += (p.c[1] + q.c[1]) * (p.c[0] - q.c[0]);
        p = q;
    }
    return a * 0.5;
}
static size_t next_left(const Flags *gone, size_t i) {
    do i = i + 1 == gone->n ? 0 : i + 1; while (AT(*gone, i));
    return i;
}
static size_t left_before(const Flags *gone, size_t i) {
    do i = i ? i - 1 : gone->n - 1; while (AT(*gone, i));
    return i;
}
/// Points nearer than `near` to the line from the one before to the one after go, the nearer of two neighbours first.
static D2s simpler(Mem *own, D2s l, double near) {
    size_t n = l.n;
    if (n < 4) return l;
    double end = sqr(near);
    Flags gone = {0};
    Reals far = {0};
    SIZED(own, gone, n);
    FILL(gone, 0);
    SIZED(own, far, n);
    far.p[0] = paper2(l.p[0], l.p[n - 1], l.p[1]);
    far.p[n - 1] = paper2(l.p[n - 1], l.p[0], l.p[n - 2]);
    for (size_t i = 1; i < n - 1; i++) far.p[i] = paper2(l.p[i], l.p[i - 1], l.p[i + 1]);
    for (size_t i = 0;;) {
        if (AT(far, i) > end) {
            size_t start = i;
            do i = next_left(&gone, i); while (i != start && AT(far, i) > end);
            if (i == start) break;
        }
        size_t before = left_before(&gone, i), next = next_left(&gone, i), before2;
        if (next == before) break;
        if (AT(far, next) < AT(far, i)) {
            before2 = before;
            before = i;
            i = next;
            next = next_left(&gone, next);
        } else before2 = left_before(&gone, before);
        AT(gone, i) = 1;
        i = next;
        next = next_left(&gone, next);
        AT(far, i) = paper2(AT(l, i), AT(l, before), AT(l, next));
        AT(far, before) = paper2(AT(l, before), AT(l, before2), AT(l, i));
    }
    D2s o = {0};
    for (size_t i = 0; i < n; i++) if (!gone.p[i]) PUSH(own, o, l.p[i]);
    return o;
}
static Flats plain(void *of, Mem *mem, Flats a, double near) {
    (void)of;
    Work w;
    Flats o = {0}, all = {0};
    if (worked(&w, a, NULL, true)) {
        const Nodes *t = &w.c.node;
        Ids wait = {0}, seen = {0};                                   // `seen` backwards: what is in a ring, then the ring
        PUSH(&w.own, wait, 0);
        while (wait.n) {
            uint32_t i = wait.p[--wait.n];
            if (i) PUSH(&w.own, seen, i);
            for (uint32_t k = AT(*t, i).first; k != NONE; k = AT(*t, k).next) PUSH(&w.own, wait, k);
        }
        for (size_t i = seen.n; i-- > 0;) ring_back(&w.own, &w, seen.p[i], &all);
        for (size_t i = 0; i < all.n; i++) {
            D2s l = all.p[i];
            D2 lo = {{INFINITY, INFINITY}}, hi = {{-INFINITY, -INFINITY}};
            for (size_t k = 0; k < l.n; k++) for (int j = 0; j < 2; j++) { lo.c[j] = least(lo.c[j], l.p[k].c[j]); hi.c[j] = most(hi.c[j], l.p[k].c[j]); }
            if (!(fabs(area_of(l)) > most(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]) * near)) continue;
            D2s s = simpler(&w.own, l, near), to = {0};
            SIZED(mem, to, s.n);
            copy(to.p, s.p, s.n * sizeof *s.p);
            PUSH(mem, o, to);
        }
    }
    mem_close(&w.own);
    return o;
}

// ---- grown
static bool turned(D2s l) {                                           // clockwise, and by more than the grid
    if (!l.n) return false;
    double round = 0.;
    for (size_t i = 0, k = l.n - 1; i < l.n; k = i++) { double x = l.p[i].c[0] - l.p[k].c[0], y = l.p[i].c[1] - l.p[k].c[1]; round += sqrt(x * x + y * y); }
    return area_of(l) < -(round * (1. / GROWS));
}
/// How far a round corner may be from round: the crate's own number of sides for a circle that large, and its own cosine.
static double arc_of(double by) {
    double sides = 2. * fabs(by) * M_PI / 1.;
    int n = (sides < 36. ? (int)sides : sides != sides ? 0 : 36) + 3;
    n -= n % 4;
    if (n < 4) n = 4;
    double x = M_PI / n, z = x * x, y = z * z, h = 0.5 * z, a = 1. - h;
    double r = z * (4.16666666666666019037e-02 + z * (-1.38888888888741095749e-03 + z * 2.48015872894767294178e-05)) + y * y * (-2.75573143513906633035e-07 + z * (2.08757232129817482790e-09 + z * -1.13596475577881948265e-11));
    return (a + (((1. - a) - h) + (z * r - x * 0.)) - 1.) * -fabs(by);
}
static Flats grown(void *of, Mem *mem, Flats a, double by, bool round, double miter) {
    (void)of;
    Flats o = {0};
    size_t i = 0;
    while (i < a.n && turned(a.p[i])) i++;
    if (i == a.n) return o;
    if (by == 0.) return copied(mem, a);
    Mem own;
    mem_open(&own);
    Loops in = {0}, out = {0};
    if (gridded(&own, a, GROWS, &in)) {
        flat_grow(&own, &in, by * GROWS, round, round ? 2. : miter, round ? arc_of(by) * GROWS : 0., &out);
        o = all_back(mem, &out, 1. / GROWS);
    }
    mem_close(&own);
    return o;
}

// ---- a body cut level
typedef struct { Mem *mem; Flats *raw, *out; } Slices;
static void some_clean(void *of, size_t from, size_t to) {
    Slices *s = of;
    for (size_t i = from; i < to; i++) s->out[i] = clean(NULL, s->mem, s->raw[i]);
}
static Why slices(void *of, Mem *mem, const Mesh *m, const double *at, size_t n, Flats *out) {
    unsigned threads = (unsigned)(uintptr_t)of;
    Mem own;
    mem_open(&own);
    Shop *shop = shop_open(&own, threads);
    Body b;
    Why bad = shop_body(shop, m, false, "the solid", &b);
    if (bad) {
        size_t cap = 0, len = strlen(bad) + 1;
        char *why = mem_grow(mem, NULL, &cap, len, 1);
        copy(why, bad, len);
        bad = why;
    } else {
        size_t cap = 0;
        Slices s = {mem, mem_grow(&own, NULL, &cap, n ? n : 1, sizeof(Flats)), out};
        shop_slices(shop, &own, b, at, n, s.raw);
        share(n, 1, threads, some_clean, &s);
    }
    shop_close(shop);
    mem_close(&own);
    return bad;
}

Flatwork flat_work(unsigned threads) { return (Flatwork){(void *)(uintptr_t)threads, clean, grown, plain, less, apart, slices}; }
