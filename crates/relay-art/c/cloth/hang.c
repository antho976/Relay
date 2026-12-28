// Cloth hung from a line of places on a body, and a ring of it bunched up round a neck or a waist: src/cloth/hang.rs in C.
#include <stdlib.h>
#include "cloth/in.h"

typedef struct { ClothWalls walls; double far; } Things;
/// How deep a place is in the nearest thing, or how far out of it.
static double deep(const Things *t, D3 p) {
    double all = MOST, d;
    D3 at, way;
    for (size_t i = 0; i < t->walls.n; i++) if (cloth_wall_look(t->walls.p[i], p, (float)t->far, &d, &at, &way)) all = least(all, d);
    return all;
}
/// The first place in a rising list that is not below `x`.
static size_t not_below(Reals l, double x) {
    size_t a = 0, b = l.n;
    while (a < b) { size_t c = a + (b - a) / 2; if (AT(l, c) < x) a = c + 1; else b = c; }
    return a;
}
static size_t between(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }

/// How far along a line each of its places is, by the length of its steps, or by how far they go on the ground.
static Reals run_of(Mem *m, D3s line, bool flat) {
    Reals o = {0};
    double s = 0.;
    PUSH(m, o, 0.);
    for (size_t i = 0; i + 1 < line.n; i++) {
        D3 a = AT(line, i), b = AT(line, i + 1);
        s += flat ? hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]) : dlen(dsub(b, a));
        PUSH(m, o, s);
    }
    return o;
}
/// What is beside something moved follows it at a slant.
static Reals slant(Mem *m, Reals along, Reals by, double k) {
    Reals o = {0};
    for (size_t i = 0; i < along.n; i++) {
        double x = 0.;
        for (size_t j = 0; j < by.n; j++) x = most(x, AT(by, j) - k * fabs(AT(along, i) - AT(along, j)));
        PUSH(m, o, x);
    }
    return o;
}

typedef struct { D3s at, out; double used; } Top;

static bool in_spine(const char *name) {
    static const char *const of[4] = {"pelvis", "spine", "neck", "head"};
    for (int k = 0; k < 4; k++) for (const char *s = name; *s; s++) {
        size_t i = 0;
        while (of[k][i] && (s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i]) == of[k][i]) i++;
        if (!of[k][i]) return true;
    }
    return false;
}
/// The middle of the body at a height, by its spine, which rises.
static D3 middle(D3s spine, double z) {
    size_t i = 0;
    while (i < spine.n && AT(spine, i).c[2] < z) i++;
    if (i == 0) return AT(spine, 0);
    if (i == spine.n) return AT(spine, i - 1);
    D3 a = AT(spine, i - 1), b = AT(spine, i);
    return dadd(a, dmul(dsub(b, a), (z - a.c[2]) / most(b.c[2] - a.c[2], 1e-6)));
}

/// The line its top follows, `n` + 1 places evenly along it and off what is there, the way out from the body at each, and how long it is.
static Why top(Mem *m, const RHang *h, const Figure *body, const Things *things, size_t n, double gap, double w, const ClothAsk *ask, Top *to) {
    Pose g = rig_stands(m, body);
    D3s at = {0}, line = {0}, spine = {0}, away = {0};
    for (size_t i = 0; i < h->along.n; i++) {
        V3 p;
        Why why = ask->place(ask->of, m, body, g, AT(h->along, i), &p);
        if (why) return why;
        PUSH(m, at, wide(p));
    }
    if (!at.n) return "the line it hangs from has no length: along= is two places or more";
    // Through all of them without corners.
    for (size_t i = 0; i + 1 < at.n; i++) for (int k = 0; k < 24; k++) {
        double t = k / 24., t3 = t * t * t;
        double by[4] = {-t3 + 2. * t * t - t, 3. * t3 - 5. * t * t + 2., -3. * t3 + 4. * t * t + t, t3 - t * t};
        D3 s = d3(0., 0., 0.);
        for (size_t c = 0; c < 4; c++) s = dadd(s, dmul(AT(at, i + c ? between(i + c - 1, 0, at.n - 1) : 0), by[c] / 2.));
        PUSH(m, line, s);
    }
    PUSH(m, line, AT(at, at.n - 1));
    for (size_t j = 0; j < body->joints.n && j < g.n; j++) if (in_spine(AT(body->joints, j).name)) {
        D3 p = wide(AT(g, j).t);
        PUSH(m, spine, p);
        for (size_t i = spine.n - 1; i > 0 && order64(AT(spine, i - 1).c[2], p.c[2]) > 0; i--) { AT(spine, i) = AT(spine, i - 1); AT(spine, i - 1) = p; }
    }
    if (!spine.n) {
        D3 s = d3(0., 0., 0.);
        for (size_t i = 0; i < line.n; i++) s = dadd(s, AT(line, i));
        PUSH(m, spine, dmul(s, 1. / (double)line.n));
    }
    for (size_t i = 0; i < line.n; i++) {
        D3 a = AT(line, i ? i - 1 : 0), b = AT(line, i + 1 < line.n ? i + 1 : line.n - 1), p = AT(line, i);
        D3 d = dsub(b, a), from = dsub(p, middle(spine, p.c[2])), side = d3(d.c[1], -d.c[0], 0.);
        side = dlen(side) < 1e-6 ? d3(from.c[0], from.c[1], 0.) : dunit(side);
        D3 face = h->face.is ? h->face.v : from;
        PUSH(m, away, dmul(side, side.c[0] * face.c[0] + side.c[1] * face.c[1] < 0. ? -1. : 1.));
    }
    // Its turns eased, that threads beside each other run down beside each other.
    for (int k = 0; k < 12; k++) {
        D3s was = COPY_OF(m, away);
        for (size_t i = 1; i + 1 < away.n; i++) {
            D3 s = dadd(dadd(AT(was, i - 1), AT(was, i + 1)), AT(was, i));
            if (dlen(s) > 1e-6) AT(away, i) = dunit(s);
        }
    }
    // Places given inside come out on top or outward, whichever is nearer, all of them the same way unless that is far for one. Below 0:
    // not that way at all; `none`: it need not go anywhere.
    typedef struct { double w[2]; bool none; } Ways;
    LIST(Ways, WayList);
    WayList ways = {0};
    double sum[2] = {0., 0.};
    for (size_t i = 0; i < line.n; i++) {
        Ways w_ = {0};
        for (int c = 0; c < 2; c++) {
            D3 d = c ? AT(away, i) : d3(0., 0., 1.);
            double far = c ? 0.3 : 0.16, last = -1.;
            for (size_t k = place(far / 0.0025) + 1; k-- > 0;) if (deep(things, dadd(AT(line, i), dmul(d, (double)k * 0.0025))) < gap) { last = (double)k * 0.0025; break; }
            w_.w[c] = last < 0. ? 0. : last > far - 0.004 ? -1. : last + 0.0025;
        }
        w_.none = w_.w[0] == 0. || w_.w[1] == 0.;
        if (!w_.none) for (int c = 0; c < 2; c++) sum[c] += w_.w[c] < 0. ? 1. : w_.w[c];
        PUSH(m, ways, w_);
    }
    int first = sum[1] < sum[0];
    Reals moved[2] = {{0}, {0}};
    ZEROED(m, moved[0], line.n);
    ZEROED(m, moved[1], line.n);
    for (size_t i = 0; i < line.n; i++) {
        Ways w_ = AT(ways, i);
        if (w_.none) continue;
        double a = w_.w[first], b = w_.w[1 - first];
        int k = first;
        double d = a;
        if (a >= 0. && b >= 0. && a > b * 3. && a > 0.05) { k = 1 - first; d = b; }
        else if (a < 0.) {
            if (b < 0.) { D3 p = AT(line, i); return cloth_why(m, "the line it hangs from is deep inside the body at (%.2f, %.2f, %.2f): give those places an offset, \"spine_05+0,.12,0\"", p.c[0], p.c[1], p.c[2]); }
            k = 1 - first; d = b;
        }
        AT(moved[k], i) = d;
    }
    Reals along = run_of(m, line, false), up = slant(m, along, moved[0], 0.7), aside = slant(m, along, moved[1], 0.7);
    for (size_t i = 0; i < line.n; i++) AT(line, i) = dadd(AT(line, i), dadd(d3(0., 0., AT(up, i)), dmul(AT(away, i), AT(aside, i))));
    // Drawn taut over what is there, as a string would be, so that no belt or buckle makes it longer.
    D3s was = COPY_OF(m, line);
    for (int k = 0; k < 60; k++) {
        copy(was.p, line.p, line.n * sizeof *line.p);
        for (size_t i = 1; i + 1 < line.n; i++) {
            D3 q = dmul(dadd(dadd(AT(was, i - 1), AT(was, i + 1)), dmul(AT(was, i), 2.)), 0.25);
            if (deep(things, q) >= gap) AT(line, i) = q;
        }
    }
    // Nowhere steeper than cloth shears: the lower side of a drop is held up, off what is there.
    Reals round = run_of(m, line, true);
    double steep = 0.8 + fabs(AT(line, 0).c[2] - AT(line, line.n - 1).c[2]) / most(AT(round, round.n - 1), 0.02);
    copy(was.p, line.p, line.n * sizeof *line.p);
    ZEROED(m, aside, line.n);
    for (size_t i = 0; i < line.n; i++) {
        double z = -MOST;
        for (size_t j = 0; j < was.n; j++) z = most(z, AT(was, j).c[2] - steep * fabs(AT(round, j) - AT(round, i)));
        if (z <= AT(line, i).c[2] + 1e-6) continue;
        AT(line, i).c[2] = z;
        for (int k = 0; k < 120; k++) if (deep(things, dadd(AT(line, i), dmul(AT(away, i), k * 0.0025))) >= gap) { AT(aside, i) = k * 0.0025; break; }
    }
    aside = slant(m, along, aside, 0.7);
    for (size_t i = 0; i < line.n; i++) AT(line, i) = dadd(AT(line, i), dmul(AT(away, i), AT(aside, i)));
    Reals far = run_of(m, line, false);
    double whole_ = AT(far, far.n - 1);
    if (whole_ < 0.02) return "the line it hangs from has no length: along= is two places or more";
    double used = w > 0. ? least(whole_, w / 1.02) : whole_;
    D3s p = {0}, o = {0};
    for (size_t i = 0; i <= n; i++) {
        double d = (whole_ - used) / 2. + used * (double)i / (double)n;
        size_t k = between(not_below(far, d), 1, far.n - 1);
        double t = (d - AT(far, k - 1)) / most(AT(far, k) - AT(far, k - 1), 1e-9);
        PUSH(m, p, dadd(AT(line, k - 1), dmul(dsub(AT(line, k), AT(line, k - 1)), t)));
        PUSH(m, o, dunit(dadd(AT(away, k - 1), dmul(dsub(AT(away, k), AT(away, k - 1)), t))));
    }
    // Where the line bends in, ways out of it meet a little further on: eased until all stay beside each other as far out as anything worn goes.
    D3s old = COPY_OF(m, o);
    for (size_t turn = 0; turn < 4 * n * n; turn++) {
        bool meet = false;
        for (size_t i = 0; i < n && !meet; i++) {
            D3 e = dsub(AT(p, i + 1), AT(p, i));
            meet = ddot(dadd(e, dmul(dsub(AT(o, i + 1), AT(o, i)), 0.15)), e) < 0.8 * ddot(e, e);
        }
        if (!meet) break;
        copy(old.p, o.p, o.n * sizeof *o.p);
        for (size_t i = 0; i <= n; i++) {
            D3 s = dadd(dadd(AT(old, i ? i - 1 : 0), AT(old, i < n ? i + 1 : n)), AT(old, i));
            if (dlen(s) > 1e-6) AT(o, i) = dunit(s);
        }
    }
    *to = (Top){p, o, used};
    return NULL;
}

/// How far out a thread has to be at each height below its top, by the outermost thing there.
typedef struct { const Things *things; const Top *top; Reals far; size_t rows; double fine, gap; } Outward;
static const double REACH = 0.4;
static void outward(void *of, size_t from, size_t to) {
    const Outward *o = of;
    double *row = SPAN(o->far, from * o->rows, (to - from) * o->rows);
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < o->rows; k++) {
        D3 out = AT(o->top->out, i), q = dadd(AT(o->top->at, i), d3(0., 0., -(double)k * o->fine)), n;
        double all = 0., t;
        for (size_t w = 0; w < o->things->walls.n; w++)
            if (cloth_wall_ray(o->things->walls.p[w], dadd(q, dmul(out, REACH)), dmul(out, -1.), REACH + 0.02, &t, &n)) all = most(all, REACH - t + o->gap / most(fabs(ddot(n, out)), 0.35));
        row[(i - from) * o->rows + k] = all;
    }
}
/// How far something at `p` can go `way`, no further than `far`, and stay clear of all there is.
static double free_way(const Things *t, D3 p, D3 way, double far, double gap) {
    double n = ceil(far / 0.001), last = 0.;
    for (size_t k = 1; k <= place(n); k++) {
        double d = far * (double)k / n;
        // No number is not clear of anything, nor is it nearer than the gap: only what is seen counts.
        D3 q = dadd(p, dmul(way, d)), at, out;
        for (size_t w = 0; w < t->walls.n; w++) { double l; if (cloth_wall_look(t->walls.p[w], q, (float)t->far, &l, &at, &out) && !(l >= gap)) return last; }
        last = d;
    }
    return last;
}

/// How much longer than its middle a cloak's side is at most.
static const double MORE = 1.4;
/// The cloth cut and put where it starts.
Why cloth_hung(Mem *m, const RHang *h, const Figure *body, ClothWalls walls, double step, double gap, const ClothAsk *ask, ClothPattern *out) {
    if (!body) return "cloth.hang() finds its places by bones: on= is a Figure, or a list with the Figure first (a tent is world.prop(\"tent\"))";
    Things things = {walls, 0.25};
    Top t;
    Why why = top(m, h, body, &things, 2, gap, h->w, ask, &t);
    if (why) return why;
    double line = t.used, w = h->w > 0. ? h->w : line * 1.12;
    // A cloak is part of a round, not a sheet: it is cut so that its foot hangs level, and has threads enough for that foot.
    const bool round_ = h->flare >= 1.;
    const double broad_ = round_ ? 1. + h->flare * 0.6 : 1.;
    size_t many[2];
    Why large = cloth_too_large(m, w * broad_, h->h, step);
    if (large) return large;
    ClothPattern p = cloth_rect(m, w * broad_, h->h, step, many);
    for (size_t i = 0; round_ && i < p.flat.n; i++) for (int k = 0; k < 3; k++) AT(p.flat, i).p[k].c[0] /= broad_;
    size_t nx = many[0], ny = many[1];
    if ((why = top(m, h, body, &things, nx, gap, h->w, ask, &t))) return why;
    // Its right side is out, whichever end was said first.
    size_t mid = nx / 2;
    if (ddot(dcross(dsub(AT(t.at, mid + 1), AT(t.at, mid - (mid > 0))), d3(0., 0., 1.)), AT(t.out, mid)) < 0.) { TURNED(t.at); TURNED(t.out); }
    // What is wider than its line stands in folds, wider ones lower down.
    double folds = most(round(line / 0.085), 2.);
    double fine = step * 0.5;
    size_t rows = place((round_ ? MORE : 1.) * h->h / fine) + 2;
    Outward o = {.things = &things, .top = &t, .rows = rows, .fine = fine, .gap = gap};
    SIZED(m, o.far, (nx + 1) * rows);
    share(nx + 1, 1, ask->threads, outward, &o);
    #define FAR(i, k) AT(o.far, (i) * rows + (k))
    // Then no thread goes back in under what it fell over, and it comes to a ledge below at a slant.
    for (size_t i = 0; i <= nx; i++) {
        FAR(i, 0) = 0.;
        for (size_t k = 1; k < rows; k++) FAR(i, k) = most(FAR(i, k), FAR(i, k - 1));
        for (size_t k = rows - 1; k-- > 1;) FAR(i, k) = most(FAR(i, k), FAR(i, k + 1) - fine * 1.4);
        FAR(i, 0) = 0.;
    }
    // Threads beside each other are as far out, or nearly.
    Reals was = COPY_OF(m, o.far);
    for (int turn = 0; turn < 4; turn++) {
        copy(was.p, o.far.p, was.n * sizeof *was.p);
        for (size_t i = 1; i < nx; i++) for (size_t k = 1; k < rows; k++) FAR(i, k) = most(AT(was, i * rows + k), (AT(was, (i - 1) * rows + k) + AT(was, (i + 1) * rows + k)) / 2.);
    }
    // Where one goes out past a shoulder those next to it follow at a slant.
    double slope = line / (double)nx * 0.5;
    for (size_t i = 1; i <= nx; i++) for (size_t k = 1; k < rows; k++) FAR(i, k) = most(FAR(i, k), FAR(i - 1, k) - slope);
    for (size_t i = nx; i-- > 0;) for (size_t k = 1; k < rows; k++) FAR(i, k) = most(FAR(i, k), FAR(i + 1, k) - slope);
    #define DOWN(k) dadd(dadd(from, dmul(way, FAR(i, k))), d3(0., 0., -(double)(k) * fine))
    Reals long_ = {0};
    for (size_t i = 0; i <= nx; i++) PUSH(m, long_, h->h);
    if (round_) {
        double foot = 0.;
        for (int turn = 0; turn < 2; turn++) for (size_t i = turn ? 0 : mid; i <= (turn ? nx : mid); i++) {
            const D3 from = AT(t.at, i), way = AT(t.out, i);
            double past = 0.;
            size_t k = 1;
            for (; k < rows && (turn ? DOWN(k).c[2] > foot : past < h->h); k++) past += dlen(dsub(DOWN(k), DOWN(k - 1)));
            if (turn) AT(long_, i) = within(past, h->h / MORE, h->h * MORE); else foot = DOWN(k - 1).c[2];
        }
        long_ = slant(m, run_of(m, t.at, true), long_, 1.5);
        for (int turn = 0; turn < 8; turn++) {
            Reals old = COPY_OF(m, long_);
            for (size_t i = 0; i <= nx; i++) AT(long_, i) = (AT(old, i ? i - 1 : 0) + AT(old, i) * 2. + AT(old, i < nx ? i + 1 : nx)) / 4.;
        }
    }
    D3s thread = {0};
    for (size_t i = 0; i <= nx; i++) {
        D3 from = AT(t.at, i), way = AT(t.out, i);
        const double tall = AT(long_, i);
        thread.n = 0;
        PUSH(m, thread, from);
        double past = 0.;
        size_t row = 1;
        for (size_t k = 1; k < rows; k++) {
            D3 a = DOWN(k - 1), b = DOWN(k);
            double l = dlen(dsub(b, a));
            while (row <= ny && past + l >= tall * (double)row / (double)ny) { PUSH(m, thread, dadd(a, dmul(dsub(b, a), (tall * (double)row / (double)ny - past) / l))); row++; }
            past += l;
        }
        while (thread.n <= ny) PUSH(m, thread, DOWN(rows - 1));
        double wave = 0.5 - 0.5 * cos((double)i / (double)nx * folds * TAU);
        for (size_t j = 0; j <= ny; j++) {
            double down = 1. - (double)j / (double)ny, broad = w * (1. + h->flare * down);
            double fold = sqrt(most(broad / line - 1., 0.)) * (line / folds) / 3.14159265358979323846264338327950288 * wave * least(0.25 + down * 3., 1.);
            // The line it is held by lies before a plate or a cape's own shoulder: a fold there goes out no further than to what is next.
            if (j == ny) fold = free_way(&things, AT(thread, 0), way, fold, gap);
            AT(p.at, j * (nx + 1) + i) = dadd(AT(thread, ny - j), dmul(way, fold));
        }
    }
    #undef DOWN
    #undef FAR
    // The middle of the round it is part of is so far over its top.
    const double over = h->h / h->flare;
    for (size_t i = 0; i < p.flat.n; i++) for (int k = 0; k < 3; k++) {
        D2 *q = &AT(p.flat, i).p[k];
        if (round_ && w / over < 5.5) {
            const double x = q->c[0] / w * (double)nx, a = (q->c[0] - w / 2.) / over;
            const size_t i0 = place(x) < nx ? place(x) : nx - 1;
            const double tall = AT(long_, i0) + (AT(long_, i0 + 1) - AT(long_, i0)) * (x - (double)i0), r = over + tall * (1. - q->c[1] / h->h);
            *q = d2(r * sin(a), h->h + over - r * cos(a));
        } else q->c[0] = (q->c[0] - w / 2.) * (1. + h->flare * (1. - q->c[1] / h->h));
    }
    Ids ends = {0};
    for (size_t i = 0; i < p.lines.n; i++) if (!strcmp(AT(p.lines, i).name, "top")) {
        Ids l = AT(p.lines, i).v;
        PUSH(m, ends, AT(l, 0));
        PUSH(m, ends, AT(l, l.n - 1));
        break;
    }
    add_line(m, &p, "ends", ends, false);
    *out = p;
    return NULL;
}

// ------------------------------------------------------------------ a ring round a neck or a waist

enum { WAYS = 64 };
typedef struct { double c[WAYS]; } Ring;
typedef struct { Things things; D3 mid; double lean[2], gap; } Neck;
static D3 way_round(double i) { double a = i / 64. * TAU; return d3(sin(a), -cos(a), 0.); }
static D3 at_height(const Neck *n, double z) { return d3(n->mid.c[0] + n->lean[0] * (z - n->mid.c[2]), n->mid.c[1] + n->lean[1] * (z - n->mid.c[2]), z); }
/// Past the last thing there: what is free for less than 4 cm is a gap between plates.
static double past_all(const Neck *n, double z, D3 d) {
    double k = 0.02;
    int free = 0;
    while (k < 0.6 && free < 20) { if (deep(&n->things, dadd(at_height(n, z), dmul(d, k))) < n->gap) free = 0; else free++; k += 0.002; }
    return k - free * 0.002;
}
static double turn2(D3 a, D3 b) { return a.c[0] * b.c[1] - a.c[1] * b.c[0]; }
/// A ring drawn round it goes straight over every hollow.
static Ring taut(const Neck *n, double z) {
    D3 p[WAYS];
    Ring o;
    for (int i = 0; i < WAYS; i++) p[i] = dmul(way_round(i), past_all(n, z, way_round(i)));
    for (int i = 0; i < WAYS; i++) {
        D3 d = way_round(i);
        double far = dlen(p[i]);
        for (int a = 1; a < WAYS / 2; a++) for (int b = 1; b < WAYS / 2 - a; b++) {
            D3 s = p[(i + WAYS - a) % WAYS], along = dsub(p[(i + b) % WAYS], s);
            double over = turn2(d, along);
            if (fabs(over) > 1e-9) far = most(far, turn2(s, along) / over);
        }
        o.c[i] = far;
    }
    return o;
}
static double total(const Ring *r) { double s = -0.; for (int i = 0; i < WAYS; i++) s += r->c[i]; return s; }
static double round_by(const Ring *r, double more) {
    double s = -0.;
    for (int i = 0; i < WAYS; i++) s += dlen(dsub(dmul(way_round(i), r->c[i] + more), dmul(way_round(i + 1.), r->c[(i + 1) % WAYS] + more)));
    return s;
}
static double far_at(const Ring *neck, double i, double off) {
    double k = fmod(i, 64.);
    if (k < 0.) k += 64.;
    size_t a = place(k) % WAYS;
    double t = k - trunc(k);
    return SPOT(neck->c, a) * (1. - t) + SPOT(neck->c, (a + 1) % WAYS) * t + off;
}
static bool stands_free(const Neck *n, const Ring *neck, int i, double off, double z) { return deep(&n->things, dadd(at_height(n, z), dmul(way_round(i), far_at(neck, i, off)))) > n->gap + 0.004; }
static Ring evened(const Ring *of, bool up) {
    Ring v = *of;
    for (int turn = 0; turn < 10; turn++) {
        Ring was = v;
        for (int i = 0; i < WAYS; i++) {
            double x = (was.c[(i + WAYS - 1) % WAYS] + was.c[i] * 2. + was.c[(i + 1) % WAYS]) / 4.;
            v.c[i] = up ? most(x, of->c[i]) : least(x, of->c[i]);
        }
    }
    return v;
}
/// How long one fold of a depth is, going round once in `one` of height.
static double fold_long(double d, double one) {
    double s = -0.;
    for (int k = 0; k < 32; k++) {
        double a = cos((k + 1.) / 32. * TAU) * d / 2., b = cos(k / 32. * TAU) * d / 2., x = a - b, y = one / 32.;
        s += sqrt(x * x + y * y);
    }
    return s;
}

Why cloth_scarf(Mem *m, const RScarf *s, const Figure *body, ClothWalls walls, double step, double gap, uint64_t seed, const ClothAsk *ask, ClothPattern *out) {
    if (!body) return "cloth.scarf() finds its place by a bone: on= is a Figure, or a list with the Figure first";
    Pose g = rig_stands(m, body);
    V3 at;
    Why why = ask->place(ask->of, m, body, g, s->at, &at);
    if (why) return why;
    Neck n = {.things = {walls, 0.3}, .mid = wide(at), .gap = gap};
    // Up the body as it goes on from there: a neck leans.
    size_t long_ = 0;
    while (long_ < s->at.n && s->at.p[long_] != 0x3a && s->at.p[long_] != 0x2b) long_++;
    char *bone = mem_grow(m, NULL, &(size_t){0}, long_ + 1, 1);
    copy(bone, s->at.p, long_);
    size_t j = rig_joint(body, bone);
    if (j == NO_BONE) {
        Words names = {0};
        for (size_t i = 0; i < body->joints.n; i++) PUSH(m, names, AT(body->joints, i).name);
        const char *near = ask->near.near ? ask->near.near(ask->near.of, bone, names.p, names.n) : NULL;
        return near ? cloth_why(m, "no bone named %s; did you mean %s?", bone, near) : cloth_why(m, "no bone named %s", bone);
    }
    D3 up = {0};
    bool any = false;
    for (size_t k = 0; k < body->joints.n; k++) if (AT(body->joints, k).parent == j) {
        D3 d = dsub(wide(AT(g, k).t), wide(AT(g, j).t));
        if (!any || order64(up.c[2], d.c[2]) <= 0) up = d;
        any = true;
    }
    if (any && up.c[2] > 0.01) for (int k = 0; k < 2; k++) n.lean[k] = within(up.c[k] / up.c[2], -0.6, 0.6);
    double mid = n.mid.c[2];
    Ring neck = taut(&n, mid);
    // The narrowest there is a little above, where a neck is a neck.
    for (int k = 1; k <= 6; k++) { Ring b = taut(&n, mid + k * 0.01); if (total(&b) < total(&neck)) neck = b; }
    double skin = round_by(&neck, 0.);
    // What widens under it, a neck, holds a loose ring; on a waist it has to be drawn tight.
    bool loose = strstr(bone, "neck") || strstr(bone, "head");
    double w = s->w > 0. ? s->w : loose ? skin * 1.45 + 0.08 : skin * 1.03;
    if (w < skin * 1.02) return cloth_why(m, "a ring %.2f m round does not go round what is %.2f m there: w= is how far round the cloth is", w, skin);
    // So far off the skin that its middle is as long as the cloth.
    double off = 0., hi = 1.;
    for (int k = 0; k < 40; k++) { double x = (off + hi) / 2.; if (round_by(&neck, x) < w) off = x; else hi = x; }
    // Where it can stand each way round: on what it will lie on, under a chin.
    Ring low, high, was;
    for (int i = 0; i < WAYS; i++) {
        double from = mid;
        for (int k = 0; k < 30; k++) if (stands_free(&n, &neck, i, off, mid + k * 0.005)) { from = mid + k * 0.005; break; }
        low.c[i] = high.c[i] = from;
        for (int k = 0; k < 60 && stands_free(&n, &neck, i, off, from - k * 0.004); k++) low.c[i] = from - k * 0.004;
        for (int k = 0; k < 60 && stands_free(&n, &neck, i, off, from + k * 0.004); k++) high.c[i] = from + k * 0.004;
        // Under the chin, not over the mouth.
        if (loose) high.c[i] = most(least(high.c[i], mid + 0.1), low.c[i] + 0.03);
    }
    low = evened(&low, true);
    high = evened(&high, false);
    // Where it stands out past the shoulders its foot does not drop down the back.
    #define APART(i, j) ((double)(abs(i - j) < WAYS - abs(i - j) ? abs(i - j) : WAYS - abs(i - j)) * w / 64.)
    was = low;
    for (int i = 0; i < WAYS; i++) for (int k = 0; k < WAYS; k++) low.c[i] = most(low.c[i], was.c[k] - 0.5 * APART(i, k));
    was = high;
    for (int i = 0; i < WAYS; i++) {
        for (int k = 0; k < WAYS; k++) high.c[i] = least(high.c[i], was.c[k] + 0.5 * APART(i, k));
        high.c[i] = most(high.c[i], low.c[i] + 0.03);
    }
    #undef APART
    size_t nx = place(round(w / step)), ny = place(round(s->h / step));
    if (nx < 12) nx = 12;
    if (ny < 4) ny = 4;
    double dx = w / (double)nx, dy = s->h / (double)ny, folds = s->folds, turn = (double)seed * 1.7;
    ClothPattern p = {.woven = true};
    for (size_t i = 0; i < nx; i++) {
        double u = (double)i / (double)nx * 64., t = u - trunc(u);
        size_t c = place(u) % WAYS, d = (place(u) + 1) % WAYS;
        double bottom = SPOT(low.c, c) * (1. - t) + SPOT(low.c, d) * t, top_ = SPOT(high.c, c) * (1. - t) + SPOT(high.c, d) * t;
        double a = u / 64. * TAU;
        // As tall as it can stand, but no more than half unfolded.
        double tall = within(top_ - bottom, 0.03, s->h * 0.4), one = tall / folds, need = s->h / folds;
        // How far a fold goes in and out for its cloth to fit in its height.
        double lo = 0., most_ = need;
        for (int k = 0; k < 30; k++) { double x = (lo + most_) / 2.; if (fold_long(x, one) < need) lo = x; else most_ = x; }
        // How long the cloth is to each point of a fold: its threads start as long as they are.
        double upto[65] = {0.};
        for (int k = 0; k < 64; k++) {
            double x = cos((k + 1) / 64. * TAU) * lo / 2. - cos(k / 64. * TAU) * lo / 2., y = one / 64.;
            upto[k + 1] = upto[k] + sqrt(x * x + y * y);
        }
        double all = upto[64];
        // The folds climb as they go round, as if it were wound, and are not all as deep.
        double begin = a + 0.5 * sin(2. * a + turn), b1 = fmod(begin / TAU, 1.), length;
        if (b1 < 0.) b1 += 1.;
        {
            double f = b1 * 64.;
            size_t k = place(f) < 63 ? place(f) : 63;
            length = floor(begin / TAU) * all + SPOT(upto, k) + (SPOT(upto, k + 1) - SPOT(upto, k)) * (f - (double)k);
        }
        for (size_t v_ = 0; v_ <= ny; v_++) {
            double l = length + (double)v_ / (double)ny * folds * all, k = floor(l / all), r1 = fmod(l, all);
            if (r1 < 0.) r1 += fabs(all);
            size_t q = 0;
            while (q < 65 && SPOT(upto, q) <= r1) q++;
            q = between(q, 1, 64);
            double turned_ = (k + ((double)q - 1. + (r1 - SPOT(upto, q - 1)) / (SPOT(upto, q) - SPOT(upto, q - 1))) / 64.) * TAU;
            double v = (turned_ - begin) / (folds * TAU), in = lo * (1. + 0.22 * sin(3. * a + turn + v * 5.)), z = bottom + tall * v;
            double far = far_at(&neck, u, off), r = far + in / 2. * (1. - cos(turned_)) - lo * 0.2;
            D3 at_ = dadd(at_height(&n, z), dmul(d3(sin(a), -cos(a), 0.), most(r, far - off * 0.8)));
            // Lower edges lie out over what slopes away under them.
            at_.c[2] -= 0.15 * lo * (1. - cos(turned_)) * (1. - v);
            PUSH(m, p.at, at_);
        }
    }
    #define ID(i, j) (uint32_t)(((i) % nx) * (ny + 1) + (j))
    static const int CUT[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 1, 3}, {1, 2, 3}}};
    for (size_t i = 0; i < nx; i++) for (size_t v = 0; v < ny; v++) {
        uint32_t q[4] = {ID(i, v), ID(i + 1, v), ID(i + 1, v + 1), ID(i, v + 1)};
        double x0 = (double)i * dx, x1 = (double)(i + 1) * dx, y0 = (double)v * dy, y1 = (double)(v + 1) * dy;
        D2 f[4] = {d2(x0, y0), d2(x1, y0), d2(x1, y1), d2(x0, y1)};
        for (int c = 0; c < 2; c++) {
            const int *k = CUT[(i + v) % 2][c];
            PUSH(m, p.tris, (Tri){{q[k[0]], q[k[1]], q[k[2]]}});
            PUSH(m, p.flat, (Flat3){{f[k[0]], f[k[1]], f[k[2]]}});
        }
    }
    Ids hem = {0}, upper_ = {0};
    for (size_t i = 0; i < nx; i++) { PUSH(m, hem, ID(i, 0)); PUSH(m, upper_, ID(i, ny)); }
    #undef ID
    add_line(m, &p, "hem", hem, true);
    add_line(m, &p, "top", upper_, true);
    *out = p;
    return NULL;
}
