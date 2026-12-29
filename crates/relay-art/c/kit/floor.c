// What lies level in any style: boards, beams, slabs, and how a floor is cut to a round corner.
#include "kit/in.h"

typedef struct { int axis; } Laying;
static D3 laid(const void *of, D3 p) { const Laying *l = of; return l->axis ? d3(-p.c[1], p.c[0], p.c[2]) : p; }        // along y: turned a quarter
void snap_boards(Bench *b, size_t mat, int axis, size_t n, double z0, double z1, double gap, Hew h, uint64_t id) {
    double c = b->c, wide = c / (double)n; Laying way = {axis};
    h.along = 0;
    for (size_t i = 0; i < n; i++) {
        // Turned a quarter, a cell from 0 to c across lies from -c to 0.
        double y0 = wide * (double)i + gap / 2. - (axis ? c : 0.), y1 = wide * (double)(i + 1) - gap / 2. - (axis ? c : 0.);
        Rolls d = rolls_new(b->set, id * 64 + i); double left = c * FROM(d, 0.12, 0.46), right = c * FROM(d, 0.12, 0.46);
        for (int e = 0; e < 2; e++) { double x = e ? c : 0.; snap_seed(b, id * 64 + i, SHARED); double lift = FROM(b->w.d, -h.rough, h.rough); snap_block(b, mat, d3(x - left + gap / 2., y0, z0), d3(x + right - gap / 2., y1, z1 + lift), h, MAP(laid, way)); }
        Rolls o = rolls_new(b->own, id * 64 + i); double a = right, z = c - left, mid = z - a > c * 0.62 ? a + (z - a) * FROM(o, 0.35, 0.65) : z;
        for (int e = 0; e < 1 + (mid < z); e++) { snap_seed(b, id * 64 + i * 2 + (size_t)e, ITS_OWN); double lift = FROM(b->w.d, -h.rough, h.rough); snap_block(b, mat, d3((e ? mid : a) + gap / 2., y0, z0), d3((e ? z : mid) - gap / 2., y1, z1 + lift), h, MAP(laid, way)); }
    }
}
void snap_beams(Bench *b, size_t mat, int axis, size_t n, double wide, double z0, double z1, Hew h, uint64_t id) {
    double c = b->c; Laying way = {axis};
    h.along = 0;
    for (size_t i = 0; i < n; i++) {
        double y = c * ((double)i + 0.5) / (double)n - (axis ? c : 0.);
        snap_seed(b, id * 64 + i, SHARED);
        snap_block(b, mat, d3(-c * 0.5, y - wide / 2., z0), d3(c * 1.5, y + wide / 2., z1), h, MAP(laid, way));
    }
}
void snap_slab(Bench *b, size_t mat, double z0, double z1) { snap_seed(b, 0x11, ITS_OWN); snap_block(b, mat, d3(0., 0., z0), d3(b->c, b->c, z1), (Hew){.along = 0}, FLAT_); }

void snap_quarter(Bench *b, const Mark *from) {
    size_t n = (size_t[]){20, 12, 8, 6}[lower_n(b->w.level, 3)];
    // As many flat sides as the wall round it has, each through the same two points of the circle.
    for (size_t i = 0; i < n; i++) { double a = HALF_PI * ((double)i + 0.5) / (double)n; snap_cut(b, from, d3(sin(a), cos(a), 0.), b->c * cos(HALF_PI / 2. / (double)n)); }
}
size_t snap_steps(const RSnap *s) { return within_n(many_of(round(s->size.c[2] / 0.185)), 4, 60); }
size_t snap_run(const RSnap *s) { double c = s->size.c[0]; return within_n(many_of(ceil(s->size.c[2] * 1.12 / c - 1e-6)), 1, 6); }
