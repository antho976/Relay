// What lies level in any style: boards, beams, slabs, and how a floor is cut to a round corner.
#include "kit/in.h"

typedef struct { int axis; } Laying;
static D3 laid(const void *of, D3 p) { const Laying *l = of; return l->axis ? d3(-p.c[1], p.c[0], p.c[2]) : p; }        // along y: turned a quarter
void snug_boards(Bench *b, size_t mat, int axis, size_t n, double z0, double z1, double gap, double longest, Hew h, uint64_t id) {
    double c = b->c, wide = c / (double)n; Laying way = {axis};
    h.along = 0;
    for (size_t i = 0; i < n; i++) {
        // Turned a quarter, a cell from 0 to c across lies from -c to 0.
        double y0 = wide * (double)i + gap / 2. - (axis ? c : 0.), y1 = wide * (double)(i + 1) - gap / 2. - (axis ? c : 0.);
        Rolls d = rolls_new(b->set, id * 64 + i); double most_ = least(longest, c * 0.92), left = most_ * FROM(d, 0.13, 0.50), right = most_ * FROM(d, 0.30, 0.50);
        for (int e = 0; e < 2; e++) { double x = e ? c : 0.; snug_seed(b, id * 64 + i, SHARED); double lift = FROM(b->w.d, -h.rough, h.rough); snug_block(b, mat, d3(x - left + gap / 2., y0, z0), d3(x + right - gap / 2., y1, z1 + lift), h, MAP(laid, way)); }
        // Between them as many as are none longer than `longest`, their joints not in one line with the next row's.
        Rolls o = rolls_new(b->own, id * 64 + i); double a = right, z = c - left; size_t many = upper_n(many_of(ceil((z - a) / most_ - 1e-6)), 1);
        for (size_t e = 0; e < many; e++) {
            double q = e + 1 < many ? a + (z - a) / (double)(many - e) * FROM(o, 0.72, 1.18) : z;
            snug_seed(b, id * 64 * 16 + i * 16 + (e & 15), ITS_OWN); double lift = FROM(b->w.d, -h.rough, h.rough);
            snug_block(b, mat, d3(a + gap / 2., y0, z0), d3(q - gap / 2., y1, z1 + lift), h, MAP(laid, way));
            a = q;
        }
    }
}
void snug_beams(Bench *b, size_t mat, int axis, size_t n, double wide, double z0, double z1, Hew h, uint64_t id) {
    double c = b->c; Laying way = {axis};
    // Even all along, so that it goes on into the next cell.
    h.along = 0; h.rough = 0.; h.steps = 1;
    for (size_t i = 0; i < n; i++) {
        double y = c * ((double)i + 0.5) / (double)n - (axis ? c : 0.);
        snug_seed(b, id * 64 + i, SHARED);
        snug_block(b, mat, d3(-0.2, y - wide / 2., z0), d3(c + 0.2, y + wide / 2., z1), h, MAP(laid, way));
    }
}
void snug_slab(Bench *b, size_t mat, double z0, double z1) { snug_seed(b, 0x11, ITS_OWN); snug_block(b, mat, d3(0., 0., z0), d3(b->c, b->c, z1), (Hew){.along = 0}, FLAT_); }

/// A cell as it lies on the grid, seen from the corner a piece begins at that looks to that side.
static D3 from_corner(const void *of, D3 p) { const Bench *b = of; double c = b->c; return b->is == P_FLOOR_ROUND_E ? d3(c - p.c[1], p.c[0], p.c[2]) : b->is == P_FLOOR_ROUND_S ? d3(c - p.c[0], c - p.c[1], p.c[2]) : b->is == P_FLOOR_ROUND_W ? d3(p.c[1], c - p.c[0], p.c[2]) : p; }
void snug_quarter(Bench *b, const Mark *from) {
    snug_move(b, from, from_corner, b);
    size_t n = (size_t[]){16, 10, 6, 4}[lower_n(b->w.level, 3)];
    // As many flat sides as the wall round it has, each through the same two points of the circle.
    for (size_t i = 0; i < n; i++) { double a = HALF_PI * ((double)i + 0.5) / (double)n; snug_cut(b, from, d3(sin(a), cos(a), 0.), b->c * cos(HALF_PI / 2. / (double)n)); }
}
void snug_fascia(Bench *b, size_t mat, double y, double z, bool back) {
    // Aslant at its top and foot, so that two that meet in a corner of the stairwell are mitred by themselves.
    Mem *m = b->w.m; double t = 0.030, foot = snug_deep(b->s) + 0.012;
    snug_seed(b, 0x7f0, SHARED);
    snug_draw(b, mat, back ? D2S(d2(y - t, z - foot), d2(y - 0.001, z - foot - 0.008), d2(y - 0.001, z - 0.045), d2(y - t, z - 0.050)) : D2S(d2(y + 0.001, z - foot - 0.008), d2(y + t, z - foot), d2(y + t, z - 0.004), d2(y + 0.001, z + 0.005)), 0., b->c, true, FLAT_);
}
size_t snug_steps(const RSnap *s) { return within_n(many_of(round(s->size.c[2] / 0.185)), 4, 60); }
size_t snug_run(const RSnap *s) { double c = s->size.c[0]; return within_n(many_of(ceil(s->size.c[2] * 1.12 / c - 1e-6)), 1, 6); }
