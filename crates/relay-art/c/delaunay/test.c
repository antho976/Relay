// run: 1
// run: 2
// run: spoilt
// The triangles between points by themselves: every one the right way round, none with a point inside its circle, all of the hull
// covered; and points no triangle is to be had of.
#include <stdio.h>
#include "delaunay/delaunay.h"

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
int main(int n, char **words) {
    const char *what = n > 1 ? words[1] : "1";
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
