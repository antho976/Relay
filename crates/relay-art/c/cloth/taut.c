// A garment that is stretched over a body, and one with more cloth than there is body, bunched up in places. New in the C.
//
// Stretched stuff spans what is hollow and lies on what stands out: it is the shortest skin that has the body inside it, so each point goes to the
// middle of those round it until the body is in its way. How far it gets is how taut it is.
//
// Bunched cloth starts in its folds. Pushed together from its whole length by a solver it buckles into even little rings; laid in folds that run
// part of the way round, taper out and lie between those beside them, as a pushed up sleeve does, it only has to settle.
#include "cloth/in.h"
#define PI (TAU / 2.)

// ------------------------------------------------------------------ stretched
typedef struct { D3 asked, at, way; double d; uint8_t is; } Touch;
LIST(Touch, Touches);
typedef struct { D3s was, at; Ids from, next; Reals much; const ClothWall *wall; double off; Flags fixed; Touches last; size_t turn; } Taut;
static void tighter(void *of, size_t from, size_t to) {
    Taut *s = of;
    for (size_t v = from; v < to; v++) {
        const uint32_t a = AT(s->from, v), n = AT(s->from, v + 1) - a;
        const double k = AT(s->much, v);
        D3 p = AT(s->was, v), sum = d3(0., 0., 0.);
        if (AT(s->fixed, v) || !n || k <= 0.) { AT(s->at, v) = p; continue; }
        for (uint32_t i = 0; i < n; i++) sum = dadd(sum, AT(s->was, AT(s->next, a + i)));
        p = dadd(dmul(p, 1. - 0.9 * k), dmul(sum, 0.9 * k / (double)n));
        // Asked again only where it may have come to the body since, or has slid along it.
        Touch *t = &AT(s->last, v);
        const double gone = dlen(dsub(p, t->asked));
        if (!t->is || t->d - gone < s->off) {
            const double by = ddot(dsub(p, t->at), t->way);
            if (t->is && t->d < s->off + 0.004 && gone < 0.0015 && s->turn % 4) { if (by < s->off) p = dadd(p, dmul(t->way, s->off - by)); AT(s->at, v) = p; continue; }
            t->is = 1; t->asked = p;
            if (!cloth_wall_look(s->wall, p, (float)(s->off + 0.06), &t->d, &t->at, &t->way)) t->d = s->off + 0.06;
            else if (t->d < s->off) { p = dadd(p, dmul(t->way, s->off - t->d)); t->asked = p; t->d = s->off; }
        }
        AT(s->at, v) = p;
    }
}
void cloth_taut(Mem *mem, Shell *s, const ClothWall *wall, double off, size_t times, Reals much, const ClothGaps *gaps) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const size_t n = s->at.n;
    const SideList e = cloth_sides_of(m, s->tris);
    Taut o = {.at = s->at, .much = much, .wall = wall, .off = off};
    Reals was = {0};
    ZEROED(m, o.from, n + 1);
    ZEROED(m, o.fixed, n);
    ZEROED(m, o.last, n);
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) { const uint32_t v = AT(e.ends, i).v[k]; AT(o.from, v + 1)++; if (AT(e.from, i + 1) - AT(e.from, i) == 1) AT(o.fixed, v) = 1; }
    for (size_t i = 0; i < n; i++) AT(o.from, i + 1) += AT(o.from, i);
    Ids put = COPY_OF(m, o.from);
    SIZED(m, o.next, AT(o.from, n));
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(o.next, AT(put, AT(e.ends, i).v[k])++) = AT(e.ends, i).v[1 - k];
    if (gaps->has_legs) for (size_t v = 0; v < n; v++) PUSH(m, was, AT(s->at, v).c[0] - gaps->legs.x);
    o.was = COPY_OF(m, s->at);
    for (o.turn = 0; o.turn < times; o.turn++) {
        copy(o.was.p, o.at.p, n * sizeof *o.at.p);
        share(n, 512, s->threads, tighter, &o);
        if (gaps->has_legs) for (size_t v = 0; v < n; v++) cloth_side(&gaps->legs, &AT(s->at, v), AT(was, v), 0.003);
    }
    (void)mem;
    mem_close(&own);
}

/// The grain of the grid it was made on taken out, its shape kept: to and fro by turns, which leaves all but what is a few points wide.
/// A seam between two pieces goes only along itself.
void cloth_even_out(Mem *mem, Shell *s, Ids piece, int times) {
    Mem own;
    mem_open(&own);
    const size_t n = s->at.n;
    const SideList e = cloth_sides_of(&own, s->tris);
    Flags rim = {0}, seam = {0};
    Ids sewn = {0};
    ZEROED(&own, sewn, n);
    Reals many = {0};
    D3s sum = {0};
    ZEROED(&own, rim, n);
    ZEROED(&own, many, n);
    ZEROED(&own, sum, n);
    for (size_t i = 0; i < e.ends.n; i++) { const Edge v = AT(e.ends, i); const uint32_t f = AT(e.from, i), of = AT(e.from, i + 1) - f; PUSH(&own, seam, of == 2 && AT(piece, AT(e.faces, f)) != AT(piece, AT(e.faces, f + 1)));
        for (int k = 0; k < 2; k++) { if (of == 1) AT(rim, v.v[k]) = 1; if (AT(seam, i)) AT(sewn, v.v[k])++; } }
    // Where three pieces meet it stays.
    for (size_t v = 0; v < n; v++) if (AT(sewn, v) && AT(sewn, v) != 2) AT(rim, v) = 1;
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) { const uint32_t v = AT(e.ends, i).v[k]; if (AT(seam, i) || !AT(sewn, v)) AT(many, v) += 1.; }
    for (int turn = 0; turn < times * 2; turn++) {
        FILL(sum, d3(0., 0., 0.));
        for (size_t i = 0; i < e.ends.n; i++) { const Edge v = AT(e.ends, i); for (int k = 0; k < 2; k++) if (AT(seam, i) || !AT(sewn, v.v[k])) AT(sum, v.v[k]) = dadd(AT(sum, v.v[k]), AT(s->at, v.v[1 - k])); }
        const double k = turn & 1 ? -0.53 : 0.5;
        for (size_t v = 0; v < n; v++) if (!AT(rim, v) && AT(many, v) > 0.) AT(s->at, v) = dadd(AT(s->at, v), dmul(dsub(dmul(AT(sum, v), 1. / AT(many, v)), AT(s->at, v)), k));
    }
    (void)mem;
    mem_close(&own);
}

/// What was evened out may have gone into the body where that stands out: it lies `least` off it again.
void cloth_lifted(Shell *s, const ClothWall *wall, double least) {
    for (size_t v = 0; v < s->at.n; v++) {
        double d;
        D3 at, way;
        const D3 p = AT(s->at, v);
        if (cloth_wall_look(wall, p, (float)least + 0.01f, &d, &at, &way) && d < least) AT(s->at, v) = dadd(p, dmul(way, least - d));
    }
}

// ------------------------------------------------------------------ bunched up
typedef struct { double t, much, round, r; const GatherAt *of; } OnGather;
static double line_long(const GatherAt *g) { double l = 0.; for (int i = 0; i < g->many - 1; i++) l += dlen(dsub(SPOT(g->line, i + 1), SPOT(g->line, i))); return l; }
/// Where on a gather a place is: none of it has `of` NULL.
static OnGather on_gather(const Gathers *all, D3 p, bool sleeve) {
    OnGather o = {0};
    double near = MOST;
    for (size_t i = 0; i < all->n; i++) {
        const GatherAt *g = &AT(*all, i);
        if (g->sleeve != sleeve) continue;
        double before = 0., best = MOST, at = 0.;
        D3 from = p, way = d3(0., 0., 1.);
        for (int k = 0; k < g->many - 1; k++) {
            const D3 a = SPOT(g->line, k), d = dsub(SPOT(g->line, k + 1), a);
            const double l = most(dlen(d), 1e-9);
            // Past either end of its line it goes on as the line does there.
            double s = ddot(dsub(p, a), d) / l;
            if (k) s = most(s, 0.);
            if (k + 2 < g->many) s = least(s, l);
            const D3 q = dadd(a, dmul(d, s / l));
            const double off = dlen(dsub(p, q));
            if (off < best) { best = off; at = before + s; from = q; way = dmul(d, 1. / l); }
            before += l;
        }
        const double t = (at - g->from) / (g->to - g->from), in = 1. - eased((best - g->wide * 0.72) / (g->wide * 0.28));
        if (!(in > 0.) || t < -0.02 || t > 1.02 || best >= near) continue;
        near = best;
        const D3 d = dsub(p, from), x = dunit(dcross(way, fabs(way.c[1]) < 0.8 ? d3(0., 1., 0.) : d3(1., 0., 0.))), y = dcross(way, x);
        o = (OnGather){within(t, 0., 1.), in, atan2(ddot(d, y), ddot(d, x)), best, g};
    }
    return o;
}
static double ends_in(const GatherAt *g, double t) { const double a = 0.2; return eased(t / a) * (g->open ? 0.2 + 0.8 * eased((1. - t) / 0.16) : eased((1. - t) / a)); }

/// How much longer a line through folds `high` times as high as they are apart is than the way straight on.
static double longer(double high) {
    double l = 0., was = 0.;
    for (int i = 1; i <= 32; i++) { const double y = high * pow(0.5 - 0.5 * cos(TAU * i / 32.), 0.8); l += hypot(1. / 32., y - was); was = y; }
    return l;
}
static double how_high(double more) { double lo = 0., hi = 6.; for (int i = 0; i < 40; i++) { const double x = (lo + hi) / 2.; if (longer(x) < more) lo = x; else hi = x; } return lo; }

/// The folds' height at a place, metres.
static double fold_at(const GatherAt *g, const OnGather *o) {
    enum { MOST_ROUND = 9 };
    const double s = o->t * (g->to - g->from);
    const int n = (int)within(round(TAU * g->r / (g->loose ? 0.11 : 0.075)), 3., MOST_ROUND);
    double sum = 0., all = 0.;
    for (int i = 0; i < n; i++) {
        #define LUCK(k) ((double)luck(g->seed, (uint32_t)i, k) - 0.5)
        const double span = TAU / n, at = ((double)i + 0.4 * LUCK(1)) * span;
        double d = fmod(o->round - at + 3. * TAU + PI, TAU) - PI;
        d /= span * 0.95;
        if (fabs(d) >= 1.) continue;
        const double w = 1. - eased(fabs(d));
        // Each goes round slantwise and a little bent, higher or lower than the one beside it by about half.
        const double u = s / (g->apart * (1. + 0.3 * LUCK(2))) + (i & 1 ? 0.5 : 0.) + 0.5 * LUCK(3) + 0.7 * LUCK(4) * d + 0.25 * d * d * LUCK(5);
        const double k = floor(u), own = 0.62 + 0.55 * (double)luck(g->seed + 17, (uint32_t)(int64_t)(k + 64.), (uint32_t)i);
        sum += w * own * pow(0.5 - 0.5 * cos(TAU * (u - k)), 0.8);
        all += w;
        #undef LUCK
    }
    return all > 0. ? g->high * sum / all : 0.;
}

/// How high its folds have to be is known once it is known how far it is round.
static void measured(const Shell *s, Gathers *all, Flags sleeve) {
    for (size_t i = 0; i < all->n; i++) {
        GatherAt *g = &AT(*all, i);
        const Gathers one = {g, 1, 1};
        double r = 0., n = 0.;
        for (size_t v = 0; v < s->at.n; v++) { const OnGather o = on_gather(&one, AT(s->at, v), AT(sleeve, v)); if (o.of && o.much > 0.99) { r += o.r; n += 1.; } }
        g->r = n > 0. ? r / n : g->wide * 0.5;
        const double more = within(1.15 * g->more / (g->to - g->from), 0.05, 2.);
        g->apart = within((0.014 + 0.15 * g->r) * (0.85 + 0.2 * more) * (g->loose ? 1.7 : 1.), 0.016, 0.06);
        g->high = how_high(1. + more) * g->apart;
    }
}

/// Each triangle there cut until its sides are a sixth of a fold: four in one, or two or three where only some of its sides are.
static void finer_there(Mem *m, Shell *s, Ids *piece, const Gathers *all, Flags *sleeve) {
    for (int turn = 0; turn < 3; turn++) {
        Mem own;
        mem_open(&own);
        const SideList e = cloth_sides_of(&own, s->tris);
        Book mid = book_of(&own, 1024);
        bool any = false;
        for (size_t i = 0; i < e.ends.n; i++) {
            const Edge v = AT(e.ends, i);
            const D3 a = AT(s->at, v.v[0]), b = AT(s->at, v.v[1]);
            const OnGather o = on_gather(all, dmul(dadd(a, b), 0.5), AT(*sleeve, v.v[0]) && AT(*sleeve, v.v[1]));
            if (!o.of || !(dlen(dsub(a, b)) > o.of->apart / 5.)) continue;
            const char *x = AT(s->rim, v.v[0]), *y = AT(s->rim, v.v[1]);
            *book_at(&mid, side_key(v.v[0], v.v[1])) = (uint32_t)s->at.n;
            PUSH(m, s->at, dmul(dadd(a, b), 0.5));
            PUSH(m, *sleeve, AT(*sleeve, v.v[0]) && AT(*sleeve, v.v[1]));
            PUSH(m, s->rim, x && named(x, y) && AT(e.from, i + 1) - AT(e.from, i) == 1 ? x : NULL);
            any = true;
        }
        if (any) {
            const Tris old = s->tris; const Ids was = *piece;
            s->tris = (Tris){0}; *piece = (Ids){0};
            #define PUT(a, b, c) do { PUSH(m, s->tris, (Tri){{a, b, c}}); PUSH(m, *piece, AT(was, t)); } while (0)
            for (size_t t = 0; t < old.n; t++) {
                const Tri v = AT(old, t);
                uint32_t h[3]; int many = 0, k = 0;
                for (int i = 0; i < 3; i++) { h[i] = book_has(&mid, side_key(v.v[i], v.v[(i + 1) % 3])); many += h[i] != NOT_ONE; }
                if (!many) { PUT(v.v[0], v.v[1], v.v[2]); continue; }
                if (many == 3) { PUT(v.v[0], h[0], h[2]); PUT(h[0], v.v[1], h[1]); PUT(h[2], h[1], v.v[2]); PUT(h[0], h[1], h[2]); continue; }
                // Turned until the one side cut, or the one that is not, is the first.
                while ((h[k] != NOT_ONE) != (many == 1)) k++;
                const uint32_t a = v.v[k], b = v.v[(k + 1) % 3], c = v.v[(k + 2) % 3];
                if (many == 1) { PUT(a, h[k], c); PUT(h[k], b, c); continue; }
                const uint32_t p = h[(k + 1) % 3], q = h[(k + 2) % 3];
                PUT(p, c, q);
                if (dlen(dsub(AT(s->at, a), AT(s->at, p))) < dlen(dsub(AT(s->at, b), AT(s->at, q)))) { PUT(a, b, p); PUT(a, p, q); } else { PUT(a, b, q); PUT(b, p, q); }
            }
            #undef PUT
        }
        mem_close(&own);
        if (!any) break;
    }
}
void cloth_gather_fine(Mem *m, Shell *s, Ids *piece, Gathers *all, Flags *sleeve) { measured(s, all, *sleeve); finer_there(m, s, piece, all, sleeve); }

/// The garment as long as it is cut: what is past a gather goes on by as much as there is to spare in it.
D3s cloth_gather_long(Mem *m, const Shell *s, const Gathers *all, Flags sleeve) {
    D3s o = COPY_OF(m, s->at);
    for (size_t v = 0; v < o.n; v++) {
        const D3 p = AT(s->at, v);
        for (size_t i = 0; i < all->n; i++) {
            const GatherAt *g = &AT(*all, i);
            const D3 a = SPOT(g->line, 0), b = SPOT(g->line, g->many - 1), way = dunit(dsub(b, SPOT(g->line, g->many - 2)));
            const Gathers one = {&AT(*all, i), 1, 1};
            const OnGather on = on_gather(&one, p, AT(sleeve, v));
            const D3 end = dadd(a, dmul(dsub(b, a), g->to / most(line_long(g), 1e-9)));
            double by = on.of ? on.t * on.much : 0.;
            if (!on.of && g->sleeve == !!AT(sleeve, v) && ddot(dsub(p, end), way) > 0. && dlen(dsub(p, end)) < g->past) by = 1.;
            if (by > 0.) AT(o, v) = dadd(AT(o, v), dmul(way, by * g->more));
        }
    }
    return o;
}

void cloth_gather_fold(Mem *m, Shell *s, const Gathers *all, Flags sleeve, Flags *loose) {
    Mem own;
    mem_open(&own);
    D3s up = {0};
    Reals high = {0};
    ZEROED(&own, up, s->at.n);
    for (size_t t = 0; t < s->tris.n; t++) { const Tri v = AT(s->tris, t); const D3 a = AT(s->at, v.v[0]), n = dcross(dsub(AT(s->at, v.v[1]), a), dsub(AT(s->at, v.v[2]), a)); for (int k = 0; k < 3; k++) AT(up, v.v[k]) = dadd(AT(up, v.v[k]), n); }
    ZEROED(m, *loose, s->at.n);
    for (size_t v = 0; v < s->at.n; v++) {
        const OnGather o = on_gather(all, AT(s->at, v), AT(sleeve, v));
        const double e = o.of ? ends_in(o.of, o.t) * o.much : 0.;
        if (e > 0.02) AT(*loose, v) = 1;
        PUSH(&own, high, o.of && e > 0. ? e * fold_at(o.of, &o) : 0.);
    }
    for (size_t v = 0; v < s->at.n; v++) if (AT(high, v) > 0.) {
        const double h = AT(high, v);
        AT(s->at, v) = dadd(dadd(AT(s->at, v), dmul(dunit(AT(up, v)), h)), d3(0., 0., -0.3 * h));
    }
    mem_close(&own);
}
