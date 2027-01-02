// A sleeve, a trouser leg: a mesh that goes round and is open at two ends, as cloth that was cut straight. Its lengths cannot be taken from how it lies: bent, it has less room along the
// inside of the bend, where a straight piece has as much cloth as elsewhere, and that is what its folds there are made of. So which way is along it, and how far along each point was cut, is found here.
#include "drape/in.h"

/// Which end each point is on, 1 or 2, and how many ends the mesh has; an edge of three triangles, or a second piece, makes it none.
static size_t ends_of(Mem *m, const DrapeCloth *c, Ids *end) {
    const SideList s = cloth_sides_of(m, c->tris);
    Ids up = {0}, rim = {0};
    Flags used = {0};
    SIZED(m, up, c->at.n);
    SIZED(m, rim, c->at.n);
    ZEROED(m, used, c->at.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = AT(rim, i) = (uint32_t)i;
    #define TOP(l, v) ({ uint32_t v_ = (v); while (AT(l, v_) != v_) v_ = AT(l, v_) = AT(l, AT(l, v_)); v_; })
    Flags open = {0};
    ZEROED(m, open, c->at.n);
    for (size_t e = 0; e < s.ends.n; e++) {
        const Edge q = AT(s.ends, e);
        const uint32_t faces = AT(s.from, e + 1) - AT(s.from, e);
        if (faces > 2) return 0;
        AT(used, q.v[0]) = AT(used, q.v[1]) = 1;
        AT(up, TOP(up, q.v[0])) = TOP(up, q.v[1]);
        if (faces == 1) { AT(open, q.v[0]) = AT(open, q.v[1]) = 1; AT(rim, TOP(rim, q.v[0])) = TOP(rim, q.v[1]); }
    }
    size_t many = 0, pieces = 0;
    uint32_t first = NOT_ONE;
    ZEROED(m, *end, c->at.n);
    for (size_t i = 0; i < c->at.n; i++) {
        if (AT(used, i) && TOP(up, (uint32_t)i) == i) pieces++;
        if (!AT(open, i)) continue;
        const uint32_t r = TOP(rim, (uint32_t)i);
        if (r == i) many++;
        if (first == NOT_ONE) first = r;
        AT(*end, i) = r == first ? 1 : 2;
    }
    #undef TOP
    return pieces == 1 ? many : 0;
}
/// 0 at one end and 1 at the other, and between them as even as heat would be: the mean of what is round each point, each side by the two angles it faces. By conjugate gradients, on one thread.
static Reals between(Mem *m, const DrapeCloth *c, Ids end) {
    const size_t n = c->at.n;
    Reals u = {0}, d = {0}, r = {0}, p = {0}, q = {0};
    Book sides = book_of(m, c->tris.n * 2);
    LIST(Tie, Pulls);
    Pulls by = {0};
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t o = AT(c->tris, t).v[k], a = AT(c->tris, t).v[(k + 1) % 3], b = AT(c->tris, t).v[(k + 2) % 3];
        const D3 x = dsub(AT(c->at, a), AT(c->at, o)), y = dsub(AT(c->at, b), AT(c->at, o));
        uint32_t *s = book_at(&sides, side_key(a, b));
        if (*s == NOT_ONE) { *s = (uint32_t)by.n; PUSH(m, by, ((Tie){{a, b}, 0., 0.})); }
        AT(by, *s).k += within(ddot(x, y) / most(dlen(dcross(x, y)), 1e-18), -20., 20.) / 2.;
    }
    ZEROED(m, u, n); ZEROED(m, d, n); ZEROED(m, r, n); ZEROED(m, q, n);
    SIZED(m, p, n);
    for (size_t i = 0; i < n; i++) AT(u, i) = AT(end, i) == 2 ? 1. : AT(end, i) ? 0. : 0.5;
    for (size_t i = 0; i < by.n; i++) {
        Tie *s = &AT(by, i);
        s->k = most(s->k, 1e-3);
        const double f = s->k * (AT(u, s->v[1]) - AT(u, s->v[0]));
        for (int k = 0; k < 2; k++) { AT(d, s->v[k]) += s->k; AT(r, s->v[k]) += k ? -f : f; }
    }
    double was = 0., first = 0.;
    for (size_t i = 0; i < n; i++) { if (AT(end, i) || !(AT(d, i) > 0.)) AT(r, i) = 0.; AT(p, i) = AT(d, i) > 0. ? AT(r, i) / AT(d, i) : 0.; was += AT(r, i) * AT(p, i); }
    first = was;
    for (size_t turn = 0; turn < 20000 && was > first * 1e-14 && was > 0.; turn++) {
        FILL(q, 0.);
        for (size_t i = 0; i < by.n; i++) { const Tie *s = &AT(by, i); const double f = s->k * (AT(p, s->v[0]) - AT(p, s->v[1])); AT(q, s->v[0]) += f; AT(q, s->v[1]) -= f; }
        double on = 0., now = 0.;
        for (size_t i = 0; i < n; i++) { if (AT(end, i)) AT(q, i) = 0.; on += AT(p, i) * AT(q, i); }
        if (!(on > 0.)) break;
        for (size_t i = 0; i < n; i++) { AT(u, i) += was / on * AT(p, i); AT(r, i) -= was / on * AT(q, i); if (AT(d, i) > 0.) now += AT(r, i) * AT(r, i) / AT(d, i); }
        for (size_t i = 0; i < n; i++) AT(p, i) = (AT(d, i) > 0. ? AT(r, i) / AT(d, i) : 0.) + now / was * AT(p, i);
        was = now;
    }
    return u;
}
static int by_much(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }

bool drape_tube(Mem *m, DrapeCloth *c) {
    Ids end = {0};
    if (ends_of(m, c, &end) != 2) return false;
    const size_t n = c->at.n;
    const Reals u = between(m, c, end);
    // By triangle how far one goes along it there from the one end's 0 to the other's 1, as steep as it is in that place.
    Reals far = {0}, mid = {0};
    SIZED(m, far, c->tris.n);
    SIZED(m, mid, c->tris.n);
    ZEROED(m, c->way, n);
    double long_ = 0., wide_ = 0.;
    for (size_t t = 0; t < c->tris.n; t++) {
        const Tri v = AT(c->tris, t);
        const D3 a = AT(c->at, v.v[0]), x = dsub(AT(c->at, v.v[1]), a), y = dsub(AT(c->at, v.v[2]), a), up = dcross(x, y);
        const double area2 = ddot(up, up), fx = AT(u, v.v[1]) - AT(u, v.v[0]), fy = AT(u, v.v[2]) - AT(u, v.v[0]);
        const D3 steep = area2 > 1e-30 ? dmul(dcross(up, dsub(dmul(x, fy), dmul(y, fx))), 1. / area2) : d3(0., 0., 0.);
        const double by = dlen(steep);
        AT(mid, t) = AT(u, v.v[0]) + (fx + fy) / 3.;
        AT(far, t) = by > 1e-9 ? 1. / by : 0.;
        long_ += by * sqrt(area2) / 2.;
        wide_ += sqrt(area2) / 2.;
        for (int k = 0; k < 3; k++) AT(c->way, v.v[k]) = dadd(AT(c->way, v.v[k]), dmul(steep, sqrt(area2)));
    }
    for (size_t i = 0; i < n; i++) AT(c->way, i) = dunit(AT(c->way, i));
    // Rings of it, each as long as half of it is there, and as the longest side of it is: round a bend the outer one. Of no more of them than have some triangles each.
    const size_t rings = place(within(sqrt((double)c->tris.n) / 4., 1., 64.));
    Reals half = {0}, most_ = {0};
    for (size_t k = 0; k < rings; k++) {
        Reals l = {0};
        for (size_t t = 0; t < far.n; t++) if (AT(far, t) > 0. && fabs(AT(mid, t) * (double)rings - 0.5 - (double)k) < 1.) PUSH(m, l, AT(far, t));
        qsort(l.p, l.n, sizeof *l.p, by_much);
        PUSH(m, half, l.n ? AT(l, l.n / 2) : wide_ / most(long_, 1e-12));
        PUSH(m, most_, l.n ? AT(l, l.n * 9 / 10) : wide_ / most(long_, 1e-12));
    }
    Reals to = {0};
    PUSH(m, to, 0.);
    for (size_t k = 0; k < rings; k++) PUSH(m, to, AT(to, k) + AT(half, k) / (double)rings);
    SIZED(m, c->along, n);
    for (size_t i = 0; i < n; i++) {
        const double at = within(AT(u, i), 0., 1.) * (double)rings;
        const size_t k = place(least(floor(at), (double)rings - 1.));
        AT(c->along, i) = AT(to, k) + AT(half, k) / (double)rings * (at - (double)k);
        // It never was cut shorter than its longest side is now: there it is tight, and has to spare on all others.
        const double other = within(at - 0.5, 0., (double)rings - 1.);
        const size_t j = place(floor(other)), e = j + 1 < rings ? j + 1 : j;
        const double f = other - (double)j, need = within(AT(most_, j) / most(AT(half, j), 1e-12), 1., 4.) * (1. - f) + within(AT(most_, e) / most(AT(half, e), 1e-12), 1., 4.) * f;
        AT(c->slack[0], i) = most(AT(c->slack[0], i), need - 1.);
    }
    return true;
}
