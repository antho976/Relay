// How places and amounts are told, and many places near each other made one.
#include "base/sort.h"
#include "gauge/gauge.h"

const char *gauge_at(Mem *m, V3 p) {
    const char *t[3];
    for (int k = 0; k < 3; k++) { const double x = round((double)p.c[k] * 1000.) / 1000.; t[k] = jot_r64(m, x == 0. ? 0. : x); }
    return jot_fmt(m, "(%s, %s, %s)", t[0], t[1], t[2]);
}
static const char *figures(Mem *m, double x) { return x >= 100. ? jot_fmt(m, "%.0f", x) : x >= 10. ? jot_fmt(m, "%.3g", x) : jot_fmt(m, "%.2g", x); }
const char *gauge_mm(Mem *m, double metres) {
    const double a = fabs(metres);
    return a >= 1. ? jot_fmt(m, "%s m", figures(m, metres)) : a >= .1 ? jot_fmt(m, "%s cm", figures(m, metres * 100.)) : jot_fmt(m, "%s mm", figures(m, metres * 1000.));
}

typedef struct { int64_t c[3]; } Cell;
static uint64_t mixed(Cell c) {
    uint64_t h = 0x9e3779b97f4a7c15u;
    for (int k = 0; k < 3; k++) { h ^= (uint64_t)c.c[k]; h *= 0xbf58476d1ce4e5b9u; h ^= h >> 29; }
    return h;
}
static bool more(const GaugeSpot *a, const GaugeSpot *b) { return a->much > b->much || (a->much == b->much && a->many > b->many); }
/// The most first; those alike in the order they came in.
static void sorted(Mem *m, GaugeSpots *l) {
    GaugeSpots spare = {0};
    if (!l->n) return;
    SIZED(m, spare, l->n);
    for (size_t w = 1; w < l->n; w *= 2) {
        for (size_t a = 0; a < l->n; a += 2 * w) {
            const size_t mid = a + w < l->n ? a + w : l->n, end = a + 2 * w < l->n ? a + 2 * w : l->n;
            size_t i = a, j = mid;
            for (size_t k = a; k < end; k++) spare.p[k] = j < end && (i == mid || more(&l->p[j], &l->p[i])) ? l->p[j++] : l->p[i++];
        }
        const GaugeSpots t = *l;
        *l = spare;
        spare = t;
    }
}
static void into(GaugeSpot *a, const GaugeSpot *b) {
    const float n = (float)a->many + (float)b->many;
    a->at = lerp(a->at, b->at, n > 0.f ? (float)b->many / n : 0.f);
    if (!a->also) a->also = b->also;
    a->much += b->much;
    a->many += b->many;
}
GaugeSpots gauge_grouped(Mem *m, const GaugeSpots *l, float reach) {
    // First by cells, so that a hundred thousand bad faces cost what a few cells do; then those near each other.
    GaugeSpots cells = {0}, out = {0};
    Keyeds keyed = {0}, spare = {0};
    const float cell = mostf(reach * 0.3f, 1e-6f);
    for (size_t i = 0; i < l->n; i++) {
        Cell c;
        for (int k = 0; k < 3; k++) c.c[k] = whole(floor((double)(l->p[i].at.c[k] / cell)));
        PUSH(m, keyed, ((Keyed){mixed(c), (uint32_t)i}));
    }
    if (l->n) sort_keyed(m, &keyed, &spare, 1);
    for (size_t i = 0; i < keyed.n; i++) {
        const GaugeSpot *s = &AT(*l, keyed.p[i].v);
        if (i && keyed.p[i].key == keyed.p[i - 1].key && AT(cells, cells.n - 1).part == s->part) into(&AT(cells, cells.n - 1), s);
        else PUSH(m, cells, *s);
    }
    sorted(m, &cells);
    enum { SEEDS = 400 };
    for (size_t i = 0; i < cells.n; i++) {
        const GaugeSpot *s = &cells.p[i];
        size_t k = 0;
        while (k < out.n && len(sub(out.p[k].at, s->at)) > reach) k++;
        if (k < out.n) into(&out.p[k], s);
        else if (out.n < SEEDS) PUSH(m, out, *s);
    }
    sorted(m, &out);
    return out;
}
const char *gauge_where(Mem *m, const GaugeFile *f, const GaugeSpots *l, size_t most_, const char *(*each)(Mem *m, const GaugeSpot *s)) {
    const char *t = "";
    // Whose they are is said once when it is the same of all, and not at all when there is only one part.
    bool same = true;
    for (size_t i = 1; i < l->n; i++) same &= l->p[i].part == l->p[0].part;
    for (size_t i = 0; i < l->n && i < most_; i++) {
        const GaugeSpot *s = &l->p[i];
        const char *of = f->parts.n > 1 && !same && s->part < f->parts.n ? jot_fmt(m, " %s", f->parts.p[s->part].name) : "", *much = each ? each(m, s) : NULL;
        t = jot_fmt(m, "%s%s%s%s%s%s", t, i ? "; " : "", much ? much : "", much ? " at " : "", gauge_at(m, s->at), of);
    }
    if (l->n > most_) t = jot_fmt(m, "%s; %zu more place%s", t, l->n - most_, l->n - most_ == 1 ? "" : "s");
    return same && f->parts.n > 1 && l->n && l->p[0].part < f->parts.n ? jot_fmt(m, "%s, on %s", t, f->parts.p[l->p[0].part].name) : t;
}
