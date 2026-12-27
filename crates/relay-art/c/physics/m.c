#include "physics/m.h"

D33 d33_inverse(const D33 *m) {
    D3 c[3] = {dcross(m->r[1], m->r[2]), dcross(m->r[2], m->r[0]), dcross(m->r[0], m->r[1])};
    double d = ddot(m->r[0], c[0]);
    if (fabs(d) < 1e-300) return D33_NONE;
    D33 o;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o.r[i].c[j] = c[j].c[i] / d;
    return o;
}
Dq dq_exp(D3 v) {
    double l = dlen(v);
    if (l < 1e-9) return dq_norm((Dq){{v.c[0] / 2., v.c[1] / 2., v.c[2] / 2., 1.}});
    double s = sin(l / 2.), c = cos(l / 2.), k = s / l;
    return (Dq){{v.c[0] * k, v.c[1] * k, v.c[2] * k, c}};
}
D3 dq_log(Dq q) {
    if (q.c[3] < 0.) q = (Dq){{-q.c[0], -q.c[1], -q.c[2], -q.c[3]}};
    double s = sqrt(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]), k = s < 1e-9 ? 2. : 2. * atan2(s, q.c[3]) / s;
    return d3(q.c[0] * k, q.c[1] * k, q.c[2] * k);
}
Dq dq_slerp(Dq a, Dq b, double t) { return dq_norm(dq_mul(dq_exp(dmul(dq_log(dq_mul(b, dq_inv(a))), t)), a)); }
Dq dq_of(const D33 *m) {
    double r[3][3]; memcpy(r, m, sizeof r);
    double tr = r[0][0] + r[1][1] + r[2][2];
    if (tr > 0.) {
        double k = sqrt(tr + 1.) * 2.;
        return dq_norm((Dq){{(r[2][1] - r[1][2]) / k, (r[0][2] - r[2][0]) / k, (r[1][0] - r[0][1]) / k, k / 4.}});
    }
    int i = r[0][0] > r[1][1] && r[0][0] > r[2][2] ? 0 : r[1][1] > r[2][2] ? 1 : 2, j = (i + 1) % 3, l = (i + 2) % 3;
    double k = sqrt(most(1. + r[i][i] - r[j][j] - r[l][l], 1e-12)) * 2.;
    Dq q;
    q.c[i] = k / 4.;
    q.c[j] = (r[j][i] + r[i][j]) / k;
    q.c[l] = (r[l][i] + r[i][l]) / k;
    q.c[3] = (r[l][j] - r[j][l]) / k;
    return dq_norm(q);
}
Dq dq_between(D3 a, D3 b) {
    a = dunit(a); b = dunit(b);
    double d = ddot(a, b);
    if (d < -0.9999999) return dq_exp(dmul(daside(a), PI_));
    D3 c = dcross(a, b);
    return dq_norm((Dq){{c.c[0], c.c[1], c.c[2], 1. + d}});
}
Dq dq_euler(D3 rot) {
    Dq q[3];
    for (int k = 0; k < 3; k++) { D3 v = D0; v.c[k] = in_radians(rot.c[k]); q[k] = dq_exp(v); }
    return dq_norm(dq_mul(q[2], dq_mul(q[1], q[0])));
}
D3 dq_degrees(Dq q) {
    D33 m = dq_mat(q);
    double y = asin(within(-m.r[2].c[0], -1., 1.)), x, z;
    if (fabs(m.r[2].c[0]) < 0.9999999) { x = atan2(m.r[2].c[1], m.r[2].c[2]); z = atan2(m.r[1].c[0], m.r[0].c[0]); }
    else { x = 0.; z = atan2(-m.r[0].c[1], m.r[1].c[1]); }         // looking straight along: X and Z are one turn, given to Z
    return d3(in_degrees(x), in_degrees(y), in_degrees(z));
}
Xf dpose_xf(const DPose *a) {
    D33 m = dq_mat(a->q); Xf o;
    for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) o.m[r][k] = m.r[r].c[k]; o.m[r][3] = a->x.c[r]; }
    return o;
}
Dq phdice_turn(PhDice *d) {
    double a = phdice_one(d), b = phdice_one(d) * TAU_, c = phdice_one(d) * TAU_, s = sqrt(1. - a), t = sqrt(a);
    return (Dq){{s * sin(b), s * cos(b), t * sin(c), t * cos(c)}};
}
