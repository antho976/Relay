#include "base/vec.h"

Xf xf_none(void) { return (Xf){{{1., 0., 0., 0.}, {0., 1., 0., 0.}, {0., 0., 1., 0.}}}; }
Xf xf_move(D3 t) { return (Xf){{{1., 0., 0., t.c[0]}, {0., 1., 0., t.c[1]}, {0., 0., 1., t.c[2]}}}; }
Xf xf_scale(D3 s) { return (Xf){{{s.c[0], 0., 0., 0.}, {0., s.c[1], 0., 0.}, {0., 0., s.c[2], 0.}}}; }

Xf xf_turn(int axis, double degrees) {
    double a = degrees * (3.14159265358979323846 / 180.), s = sin(a), c = cos(a);
    switch (axis) {
        case 0: return (Xf){{{1., 0., 0., 0.}, {0., c, -s, 0.}, {0., s, c, 0.}}};
        case 1: return (Xf){{{c, 0., s, 0.}, {0., 1., 0., 0.}, {-s, 0., c, 0.}}};
        default: return (Xf){{{c, -s, 0., 0.}, {s, c, 0., 0.}, {0., 0., 1., 0.}}};
    }
}

Xf xf_after(const Xf *a, const Xf *b) {
    Xf o;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++)
        o.m[r][c] = a->m[r][0] * b->m[0][c] + a->m[r][1] * b->m[1][c] + a->m[r][2] * b->m[2][c] + (c == 3 ? a->m[r][3] : 0.);
    return o;
}

Xf xf_at(D3 at, D3 turned) {
    Xf o = xf_move(at);
    for (int axis = 2; axis >= 0; axis--) { Xf t = xf_turn(axis, turned.c[axis]); o = xf_after(&o, &t); }
    return o;
}

V3 xf_point(const Xf *a, V3 p) {
    double x = (double)p.c[0], y = (double)p.c[1], z = (double)p.c[2];
    V3 o;
    for (int r = 0; r < 3; r++) o.c[r] = (float)(a->m[r][0] * x + a->m[r][1] * y + a->m[r][2] * z + a->m[r][3]);
    return o;
}

double xf_size(const Xf *a) {
    const double (*m)[4] = a->m;
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

void xf_ways(const Xf *a, double out[3][3]) {
    const double (*m)[4] = a->m;
    double d = xf_size(a);
    if (fabs(d) < 1e-300) d = 1.;
#define C(r0, c0, r1, c1) (m[r0][c0] * m[r1][c1] - m[r0][c1] * m[r1][c0])
    out[0][0] = C(1, 1, 2, 2) / d; out[0][1] = -C(1, 0, 2, 2) / d; out[0][2] = C(1, 0, 2, 1) / d;
    out[1][0] = -C(0, 1, 2, 2) / d; out[1][1] = C(0, 0, 2, 2) / d; out[1][2] = -C(0, 0, 2, 1) / d;
    out[2][0] = C(0, 1, 1, 2) / d; out[2][1] = -C(0, 0, 1, 2) / d; out[2][2] = C(0, 0, 1, 1) / d;
#undef C
}
