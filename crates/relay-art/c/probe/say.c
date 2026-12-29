// How places and amounts are told, and many places near each other made one.
#include "base/sort.h"
#include "probe/probe.h"

const char *probe_at(Mem *m, V3 p) {
    const char *t[3];
    for (int k = 0; k < 3; k++) { const double x = round((double)p.c[k] * 1000.) / 1000.; t[k] = jot_r64(m, x == 0. ? 0. : x); }
    return jot_fmt(m, "(%s, %s, %s)", t[0], t[1], t[2]);
}
static const char *figures(Mem *m, double x) { return x >= 100. ? jot_fmt(m, "%.0f", x) : x >= 10. ? jot_fmt(m, "%.3g", x) : jot_fmt(m, "%.2g", x); }
const char *probe_mm(Mem *m, double metres) {
    const double a = fabs(metres);
    return a >= 1. ? jot_fmt(m, "%s m", figures(m, metres)) : a >= .1 ? jot_fmt(m, "%s cm", figures(m, metres * 100.)) : jot_fmt(m, "%s mm", figures(m, metres * 1000.));
}

typedef struct { int64_t c[3]; } Cell;
static uint64_t mixed(Cell c) {
    uint64_t h = 0x9e3779b97f4a7c15u;
    for (int k = 0; k < 3; k++) { h ^= (uint64_t)c.c[k]; h *= 0xbf58476d1ce4e5b9u; h ^= h >> 29; }
    return h;
}
static bool more(const ProbeSpot *a, const ProbeSpot *b) { return a->much > b->much || (a->much == b->much && a->many > b->many); }
/// The most first; those alike in the order they came in.
static void sorted(Mem *m, ProbeSpots *l) {
    ProbeSpots spare = {0};
    if (!l->n) return;
    SIZED(m, spare, l->n);
    for (size_t w = 1; w < l->n; w *= 2) {
        for (size_t a = 0; a < l->n; a += 2 * w) {
            const size_t mid = a + w < l->n ? a + w : l->n, end = a + 2 * w < l->n ? a + 2 * w : l->n;
            size_t i = a, j = mid;
            for (size_t k = a; k < end; k++) spare.p[k] = j < end && (i == mid || more(&l->p[j], &l->p[i])) ? l->p[j++] : l->p[i++];
        }
        const ProbeSpots t = *l;
        *l = spare;
        spare = t;
    }
}
static void into(ProbeSpot *a, const ProbeSpot *b) {
    const float n = (float)a->many + (float)b->many;
    a->at = lerp(a->at, b->at, n > 0.f ? (float)b->many / n : 0.f);
    if (!a->also) a->also = b->also;
    a->much += b->much;
    a->many += b->many;
}
/// Those near none of the first groups: each goes to one that began near it, found by the cell it began in, for a hundred thousand of them are not held
/// against each other. Not left out: how many places there are is told.
static void scattered(Mem *m, const ProbeSpots *l, float reach, ProbeSpots *out) {
    size_t room = 1;
    const size_t first = out->n;
    Ids head = {0}, after = {0};
    V3s began = {0};
    while (room < 2 * l->n) room *= 2;
    SIZED(m, head, room);
    FILL(head, PROBE_NONE);
    for (size_t i = 0; i < l->n; i++) {
        const ProbeSpot *s = &l->p[i];
        Cell c = {{0}};
        uint32_t at = PROBE_NONE;
        for (int k = 0; k < 3 && reach > 0.f; k++) c.c[k] = whole(floor((double)(s->at.c[k] / reach)));
        for (int64_t x = 0; x < 27 && reach > 0.f && at == PROBE_NONE; x++) {
            const Cell by = {{c.c[0] + x % 3 - 1, c.c[1] + x / 3 % 3 - 1, c.c[2] + x / 9 - 1}};
            for (uint32_t k = AT(head, mixed(by) & (room - 1)); k != PROBE_NONE && at == PROBE_NONE; k = AT(after, k)) if (len(sub(AT(began, k), s->at)) <= reach) at = k;
        }
        if (at != PROBE_NONE) { into(&AT(*out, first + at), s); continue; }
        uint32_t *in = &AT(head, mixed(c) & (room - 1));
        PUSH(m, after, *in);
        *in = (uint32_t)began.n;
        PUSH(m, began, s->at);
        PUSH(m, *out, *s);
    }
}
ProbeSpots probe_grouped(Mem *m, const ProbeSpots *l, float reach) {
    // First by cells, so that a hundred thousand bad faces cost what a few cells do; then those near each other.
    ProbeSpots cells = {0}, out = {0}, rest = {0};
    Keyeds keyed = {0}, spare = {0};
    const float cell = mostf(reach * 0.3f, 1e-6f);
    for (size_t i = 0; i < l->n; i++) {
        Cell c;
        for (int k = 0; k < 3; k++) c.c[k] = whole(floor((double)(l->p[i].at.c[k] / cell)));
        PUSH(m, keyed, ((Keyed){mixed(c), (uint32_t)i}));
    }
    if (l->n) sort_keyed(m, &keyed, &spare, 1);
    for (size_t i = 0; i < keyed.n; i++) {
        const ProbeSpot *s = &AT(*l, keyed.p[i].v);
        if (i && keyed.p[i].key == keyed.p[i - 1].key && AT(cells, cells.n - 1).part == s->part) into(&AT(cells, cells.n - 1), s);
        else PUSH(m, cells, *s);
    }
    sorted(m, &cells);
    enum { SEEDS = 400 };
    for (size_t i = 0; i < cells.n; i++) {
        const ProbeSpot *s = &cells.p[i];
        size_t k = 0;
        while (k < out.n && len(sub(out.p[k].at, s->at)) > reach) k++;
        if (k < out.n) into(&out.p[k], s);
        else if (out.n < SEEDS) PUSH(m, out, *s);
        else PUSH(m, rest, *s);
    }
    scattered(m, &rest, reach, &out);
    sorted(m, &out);
    return out;
}
const char *probe_where(Mem *m, const ProbeFile *f, const ProbeSpots *l, size_t most_, const char *(*each)(Mem *m, const ProbeSpot *s)) {
    const char *t = "";
    // Whose they are is said once when it is the same of all, and not at all when there is only one part.
    bool same = true;
    for (size_t i = 1; i < l->n; i++) same &= l->p[i].part == l->p[0].part;
    for (size_t i = 0; i < l->n && i < most_; i++) {
        const ProbeSpot *s = &l->p[i];
        const char *of = f->parts.n > 1 && !same && s->part < f->parts.n ? jot_fmt(m, " %s", f->parts.p[s->part].name) : "", *much = each ? each(m, s) : NULL;
        t = jot_fmt(m, "%s%s%s%s%s%s", t, i ? "; " : "", much ? much : "", much ? " at " : "", probe_at(m, s->at), of);
    }
    if (l->n > most_) t = jot_fmt(m, "%s; %zu more place%s", t, l->n - most_, l->n - most_ == 1 ? "" : "s");
    return same && f->parts.n > 1 && l->n && l->p[0].part < f->parts.n ? jot_fmt(m, "%s, on %s", t, f->parts.p[l->p[0].part].name) : t;
}
