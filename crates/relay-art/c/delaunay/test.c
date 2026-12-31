// run: 1
// run: 2
// run: spoilt
// run: sheets
// run: sheets spoilt
// The triangles between points by themselves: every one the right way round, none with a point inside its circle, all of the hull
// covered; and points no triangle is to be had of.
#include <stdio.h>
#include "delaunay/delaunay.h"
#include "delaunay/sheet.h"

static uint64_t seed = 1;
static double chance(void) { seed = seed * 6364136223846793005u + 1442695040888963407u; return (double)(seed >> 34) / 1073741824.; }
static size_t bad = 0, made = 0;
static uint64_t sum = 0;
static void held(D2s at, bool sound) {
    Mem m;
    mem_open(&m);
    Tris t = delaunay_of(&m, at);
    made += t.n;
    for (size_t i = 0; i < t.n; i++) {
        for (int k = 0; k < 3; k++) sum = sum * 31 + AT(t, i).v[k];
        D2 a = AT(at, AT(t, i).v[0]), b = AT(at, AT(t, i).v[1]), c = AT(at, AT(t, i).v[2]);
        if (!sound) continue;
        // All one way round, whichever that is.
        if (delaunay_side(a, b, c) == 0.) bad++;
        for (size_t j = 0; j < at.n && at.n < 60; j++) {
            D2 p = AT(at, j);
            double ax = a.c[0] - p.c[0], ay = a.c[1] - p.c[1], bx = b.c[0] - p.c[0], by = b.c[1] - p.c[1], cx = c.c[0] - p.c[0], cy = c.c[1] - p.c[1];
            double in = (ax * ax + ay * ay) * (bx * cy - cx * by) - (bx * bx + by * by) * (ax * cy - cx * ay) + (cx * cx + cy * cy) * (ax * by - bx * ay);
            if (in * ((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0])) > 1e-9) bad++;
        }
    }
    mem_close(&m);
}
/// Sheets cut to outlines with holes, lines over them this way and that: as large as the outline is, every triangle the right way round, every line made of edges, the outline's with one
/// triangle beside them; on a form that is longer one way than the other too.
static void line(Mem *m, SheetAsk *k, uint8_t is) { PUSH(m, k->first, (uint32_t)k->at.n); PUSH(m, k->is, is); }
static double area_of(D2s at, size_t from, size_t to) { double s = 0.; for (size_t i = from, j = to - 1; i < to; j = i++) s += AT(at, j).c[0] * AT(at, i).c[1] - AT(at, j).c[1] * AT(at, i).c[0]; return fabs(s) / 2.; }
static int sheets(bool spoil) {
    size_t faces = 0, refused = 0, done = 0, slim = 0;
    for (int round = 0; round < 500; round++) {
        Mem m;
        mem_open(&m);
        SheetAsk k = {.cell = .02 + .1 * chance(), .turn = .27, .most = 50000, .lo = {{-1., -1.}}, .hi = {{1., 1.}}, .across = 9, .up = 7};
        Reals metric = {0};
        const double pull = 1. + 2. * chance() * (round % 3 == 0);
        for (size_t i = 0; i < k.across * k.up; i++) { const double x = 1. + (pull - 1.) * (double)(i % k.across) / 8.; PUSH(&m, metric, x * x); PUSH(&m, metric, .2 * x * (round % 5 == 0)); PUSH(&m, metric, 1.); }
        k.metric = metric.p;
        const int points = 3 + (int)(chance() * 60.), waves = 2 + (int)(chance() * 5.);
        const double deep = chance() * .5;
        for (int i = 0; i < points; i++) { const double a = 6.283185307 * (i + .3 * chance()) / points, r = .95 - deep * (.5 + .5 * sin(a * waves)); PUSH(&m, k.at, (D2){{r * cos(a), r * sin(a)}}); }
        const size_t outer = k.at.n;
        PUSH(&m, k.first, 0); PUSH(&m, k.is, SHEET_CLOSED | SHEET_RIM);
        double want = area_of(k.at, 0, outer);
        if (round % 2 && points > 12) {
            line(&m, &k, SHEET_CLOSED | SHEET_RIM);
            const double r = .1 + .15 * chance();
            const int n = 3 + (int)(chance() * 30.);
            for (int i = 0; i < n; i++) PUSH(&m, k.at, (D2){{r * cos(6.283185307 * i / n), r * sin(6.283185307 * i / n)}});
            want -= area_of(k.at, outer, k.at.n);
        }
        const int more = (int)(chance() * 6.);
        for (int l = 0; l < more; l++) {
            const bool ring = chance() < .3;
            line(&m, &k, ring ? SHEET_CLOSED : 0);
            const D2 a = {{2. * chance() - 1., 2. * chance() - 1.}}, b = {{2. * chance() - 1., 2. * chance() - 1.}};
            const int n = ring ? 12 : 2 + (int)(chance() * 30.);
            for (int i = 0; i < n; i++) {
                const double t = (double)i / (n - 1), w = .1 * sin(9. * t);
                PUSH(&m, k.at, ring ? (D2){{a.c[0] * .5 + .2 * cos(.5235988 * i), a.c[1] * .5 + .2 * sin(.5235988 * i)}} : (D2){{a.c[0] + (b.c[0] - a.c[0]) * t + w, a.c[1] + (b.c[1] - a.c[1]) * t - w}});
            }
        }
        PUSH(&m, k.first, (uint32_t)k.at.n);
        if (spoil) for (int i = 0; i < 3; i++) {
            const double ODD[] = {0., NAN, 1e300, -1e9, .5, .5, 1e-300};
            const size_t v = (size_t)(chance() * (double)k.at.n), q = (size_t)(chance() * 6.);
            if (q == 0) AT(k.at, v).c[i % 2] = SPOT(ODD, chance() * 7.);
            if (q == 1) AT(k.at, v) = AT(k.at, (size_t)(chance() * (double)k.at.n));
            if (q == 2) AT(k.first, (size_t)(chance() * (double)k.first.n)) = (uint32_t)(chance() * 80.);
            if (q == 3) AT(metric, (size_t)(chance() * (double)metric.n)) = SPOT(ODD, chance() * 7.);
            if (q == 4) AT(k.is, (size_t)(chance() * (double)k.is.n)) ^= 1;
            if (q == 5) for (size_t j = 0; j < k.at.n; j++) for (int c = 0; c < 2; c++) AT(k.at, j).c[c] = floor(AT(k.at, j).c[c] * 6.) / 6.;
        }
        SheetCut o;
        const char *why = delaunay_sheet(&m, &k, &o);
        if (spoil) { refused += why != NULL; done += !why; for (size_t i = 0; !why && i < o.tris.n; i++) for (int c = 0; c < 3; c++) bad += AT(o.tris, i).v[c] >= o.at.n; mem_close(&m); continue; }
        if (why) { refused++; if (refused < 6) printf("round %d: %s at %g %g, cell %g, %d lines\n", round, why, o.where.c[0], o.where.c[1], k.cell, more); mem_close(&m); continue; }
        done++;
        double is = 0.;
        for (size_t i = 0; i < o.tris.n; i++) {
            const Tri t = AT(o.tris, i);
            const D2 a = AT(o.at, t.v[0]), b = AT(o.at, t.v[1]), c = AT(o.at, t.v[2]);
            const double side = delaunay_side(a, b, c);
            is += side / 2.;
            if (!(side > 0.)) { bad++; printf("round %d: a triangle that is turned over\n", round); }
            const double l = most(most(hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]), hypot(b.c[0] - c.c[0], b.c[1] - c.c[1])), hypot(a.c[0] - c.c[0], a.c[1] - c.c[1]));
            slim += side < l * l * .05;
        }
        faces += o.tris.n;
        // Between points of a bend an edge goes straight: that much may be gone, and no more.
        if (fabs(is - want) > .02 * want + .3 * k.cell * k.cell) { bad++; printf("round %d: %g large, not %g\n", round, is, want); }
        for (size_t e = 0; e < o.edges.n; e++) {
            int beside = 0;
            const Edge q = AT(o.edges, e);
            for (size_t i = 0; i < o.tris.n; i++) { int on = 0; for (int c = 0; c < 3; c++) on += AT(o.tris, i).v[c] == q.v[0] || AT(o.tris, i).v[c] == q.v[1]; beside += on == 2; }
            if (beside != (AT(k.is, AT(o.of, e)) & SHEET_RIM ? 1 : 2)) { bad++; printf("round %d: %d triangles beside an edge of line %u, at %g %g, %zu of %zu; %s, pull %g\n", round, beside, AT(o.of, e), AT(o.at, q.v[0]).c[0], AT(o.at, q.v[0]).c[1], e, o.edges.n, round % 2 ? "hole" : "whole", pull); break; }
        }
        mem_close(&m);
    }
    printf("sheets: %zu cut, %zu triangles, %zu slim, %zu refused, %zu bad\n", done, faces, slim, refused, bad);
    return bad || (!spoil && refused);
}
int main(int n, char **words) {
    const char *what = n > 1 ? words[1] : "1";
    if (!strcmp(what, "sheets")) return sheets(n > 2);
    Mem m;
    mem_open(&m);
    if (!strcmp(what, "spoilt")) {
        const double ODD[] = {0., -0., 1., -1., NAN, INFINITY, -INFINITY, 1e308, -1e308, 5e-324, 1e-160, 1., 2.};
        held((D2s){0}, false);
        for (int round = 0; round < 6000; round++) {
            D2s at = {0};
            SIZED(&m, at, (size_t)(chance() * 40.));
            int kinds = round % 13 + 1;
            FILL(at, ((D2){{SPOT(ODD, chance() * kinds), SPOT(ODD, chance() * kinds)}}));
            if (round % 3 == 0) for (size_t i = 0; i < at.n; i++) if (chance() < 0.7) AT(at, i) = (D2){{chance(), chance()}};
            if (round % 7 == 0) for (size_t i = 0; i < at.n; i++) AT(at, i) = (D2){{(double)i, 2. * (double)i}};
            held(at, false);
        }
    } else {
        seed = (uint64_t)what[0];
        for (int round = 0; round < 400; round++) {
            D2s at = {0};
            SIZED(&m, at, 3 + (size_t)(chance() * (round % 50 ? 55. : 3000.)));
            double wide = round % 2 ? 9. : 0.;
            for (size_t i = 0; i < at.n; i++) AT(at, i) = wide > 0. ? (D2){{floor(chance() * wide), floor(chance() * wide)}} : (D2){{chance(), chance()}};
            held(at, true);
        }
    }
    mem_close(&m);
    printf("%zu triangles, %zu bad, %016llx\n", made, bad, (unsigned long long)sum);
    return bad != 0;
}
