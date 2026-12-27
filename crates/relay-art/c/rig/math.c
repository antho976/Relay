// src/rig/math.rs in C.
#include "rig/rig.h"

Quat quat_axis(V3 a, float radians) {
    float s = sinf(radians / 2.f), c = cosf(radians / 2.f);
    a = unit(a);
    return (Quat){{a.c[0] * s, a.c[1] * s, a.c[2] * s, c}};
}

Quat quat_euler(D3 r) {
    Quat x = quat_axis(v3(1.f, 0.f, 0.f), to_radians((float)r.c[0])), y = quat_axis(v3(0.f, 1.f, 0.f), to_radians((float)r.c[1])), z = quat_axis(v3(0.f, 0.f, 1.f), to_radians((float)r.c[2]));
    return quat_norm(quat_mul(z, quat_mul(y, x)));
}

Quat quat_slerp(Quat a, Quat b, float t) {
    float d = quat_dot(a, b), p, q;
    if (d < 0.f) { d = -d; b = (Quat){{-b.c[0], -b.c[1], -b.c[2], -b.c[3]}}; }
    if (d > 0.9995f) { p = 1.f - t; q = t; }
    else { float w = acosf(leastf(d, 1.f)); p = sinf((1.f - t) * w) / sinf(w); q = sinf(t * w) / sinf(w); }
    Quat o;
    for (int k = 0; k < 4; k++) o.c[k] = a.c[k] * p + b.c[k] * q;
    return quat_norm(o);
}

Quat quat_between(V3 a, V3 b) {
    a = unit(a); b = unit(b);
    float d = dot(a, b);
    if (d < -0.99999f) return quat_axis(cross(a, fabsf(a.c[0]) < 0.9f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f)), 3.14159265358979323846f);
    V3 c = cross(a, b);
    return quat_norm((Quat){{c.c[0], c.c[1], c.c[2], 1.f + d}});
}

float quat_degrees(Quat q) {
    q = quat_norm(q);
    return 2.f * to_degrees(atan2f(hypotf(hypotf(q.c[0], q.c[1]), q.c[2]), fabsf(q.c[3])));
}

V3 quat_leant(V3 a, V3 b, V3 v) {
    float c = dot(a, b);
    if (c < -0.9f || dot(a, a) < 0.5f || dot(b, b) < 0.5f) return v;
    V3 x = cross(a, b);
    return add(add(mul(v, c), cross(x, v)), mul(x, dot(x, v) / (1.f + c)));
}

static V3 parted(V3 a, V3 b) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = fabsf(b.c[k]) > 1e-9f ? a.c[k] / b.c[k] : a.c[k];
    return o;
}
Trs trs_from(const Trs *a, const Trs *parent) {
    Quat back = quat_inv(parent->r);
    return (Trs){parted(quat_turn(back, sub(a->t, parent->t)), parent->s), quat_norm(quat_mul(back, a->r)), parted(a->s, parent->s)};
}
Trs trs_mix(const Trs *a, const Trs *b, float t) { return (Trs){lerp(a->t, b->t, t), quat_slerp(a->r, b->r, t), lerp(a->s, b->s, t)}; }

Xf trs_xf(const Trs *a) {
    Xf o;
    for (int k = 0; k < 3; k++) {
        V3 one = v3(0.f, 0.f, 0.f);
        one.c[k] = a->s.c[k];
        V3 c = quat_turn(a->r, one);
        for (int r = 0; r < 3; r++) o.m[r][k] = (double)c.c[r];
    }
    for (int r = 0; r < 3; r++) o.m[r][3] = (double)a->t.c[r];
    return o;
}

Trs trs_of(const Xf *x) {
    const double (*m)[4] = x->m;
    double s[3], r[3][3], q[4];
    for (int c = 0; c < 3; c++) s[c] = sqrt(m[0][c] * m[0][c] + m[1][c] * m[1][c] + m[2][c] * m[2][c]);
    if (xf_size(x) < 0.) s[0] = -s[0];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] = m[i][j] / (fabs(s[j]) > 1e-12 ? s[j] : 1.);
    double tr = r[0][0] + r[1][1] + r[2][2];
    if (tr > 0.) {
        double k = sqrt(tr + 1.) * 2.;
        q[0] = (r[2][1] - r[1][2]) / k; q[1] = (r[0][2] - r[2][0]) / k; q[2] = (r[1][0] - r[0][1]) / k; q[3] = k / 4.;
    } else {
        int i = r[0][0] > r[1][1] && r[0][0] > r[2][2] ? 0 : r[1][1] > r[2][2] ? 1 : 2, j = (i + 1) % 3, l = (i + 2) % 3;
        double k = sqrt(most(1. + r[i][i] - r[j][j] - r[l][l], 1e-12)) * 2.;
        q[i] = k / 4.;
        q[j] = (r[j][i] + r[i][j]) / k;
        q[l] = (r[l][i] + r[i][l]) / k;
        q[3] = (r[l][j] - r[j][l]) / k;
    }
    return (Trs){v3((float)m[0][3], (float)m[1][3], (float)m[2][3]), quat_norm((Quat){{(float)q[0], (float)q[1], (float)q[2], (float)q[3]}}), v3((float)s[0], (float)s[1], (float)s[2])};
}

Xf trs_invert(const Xf *x) {
    double n[3][3], t[3] = {x->m[0][3], x->m[1][3], x->m[2][3]};
    xf_ways(x, n);
    Xf o;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) o.m[r][c] = n[c][r];
        o.m[r][3] = -(n[0][r] * t[0] + n[1][r] * t[1] + n[2][r] * t[2]);
    }
    return o;
}
