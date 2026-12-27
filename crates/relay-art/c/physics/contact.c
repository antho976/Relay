// Where two convex pieces meet: how far apart they are (GJK), how deep one is in the other, and up to four points that hold them off each other.
#include "physics/shape.h"

typedef struct { uint32_t a, b; } Two;
typedef struct { D3 w, a, b; Two i; } Corner;
/// The second seen from the first.
typedef struct { const Convex *a, *b; D33 m; D3 x; } Pair;

static inline Corner corner(const Pair *p, D3 d, Two from) {
    size_t i = convex_far(p->a, d, from.a), j = convex_far(p->b, dmul(d33_back(&p->m, d), -1.), from.b);
    D3 a = AT(p->a->p, i), b = dadd(d33_on(&p->m, AT(p->b->p, j)), p->x);
    return (Corner){dsub(a, b), a, b, {(uint32_t)i, (uint32_t)j}};
}
/// How deep they are in each other along `n`; below zero, apart.
static double deep(const Pair *p, D3 n, Two from, Two *at) { Corner c = corner(p, n, from); *at = c.i; return ddot(c.w, n); }

typedef struct { bool keep[4]; double k[4]; } Near;
static void line(const Corner *s, int i, int j, Near *o) {
    D3 a = s[i].w, b = s[j].w, d = dsub(b, a);
    double t = -ddot(a, d) / most(ddot(d, d), 1e-300);
    if (t <= 0.) { o->keep[i] = true; o->k[i] = 1.; } else if (t >= 1.) { o->keep[j] = true; o->k[j] = 1.; }
    else { o->keep[i] = o->keep[j] = true; o->k[i] = 1. - t; o->k[j] = t; }
}
static void triangle(const Corner *s, int i, int j, int l, Near *o) {
    D3 a = s[i].w, b = s[j].w, c = s[l].w, ab = dsub(b, a), ac = dsub(c, a);
    double d1 = -ddot(ab, a), d2 = -ddot(ac, a);
    if (d1 <= 0. && d2 <= 0.) { o->keep[i] = true; o->k[i] = 1.; return; }
    double d3_ = -ddot(ab, b), d4 = -ddot(ac, b);
    if (d3_ >= 0. && d4 <= d3_) { o->keep[j] = true; o->k[j] = 1.; return; }
    double vc = d1 * d4 - d3_ * d2;
    if (vc <= 0. && d1 >= 0. && d3_ <= 0.) { line(s, i, j, o); return; }
    double d5 = -ddot(ab, c), d6 = -ddot(ac, c);
    if (d6 >= 0. && d5 <= d6) { o->keep[l] = true; o->k[l] = 1.; return; }
    double vb = d5 * d2 - d1 * d6;
    if (vb <= 0. && d2 >= 0. && d6 <= 0.) { line(s, i, l, o); return; }
    double va = d3_ * d6 - d5 * d4;
    if (va <= 0. && d4 - d3_ >= 0. && d5 - d6 >= 0.) { line(s, j, l, o); return; }
    double t = 1. / (va + vb + vc);
    if (!isfinite(t)) { line(s, i, j, o); return; }
    o->keep[i] = o->keep[j] = o->keep[l] = true;
    o->k[j] = vb * t; o->k[l] = vc * t;
    o->k[i] = 1. - o->k[j] - o->k[l];
}
/// The point of a line, triangle or tetrahedron nearest nothing: the corners it lies between and their shares. False when the tetrahedron holds it.
static bool nearest(const Corner *s, size_t n, Near *o) {
    *o = (Near){0};
    if (n == 2) { line(s, 0, 1, o); return true; }
    if (n == 3) { triangle(s, 0, 1, 2, o); return true; }
    static const int F[4][4] = {{0, 1, 2, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {1, 3, 2, 0}};
    double best = MOST_D; bool out = false;
    for (int f = 0; f < 4; f++) {
        D3 a = s[F[f][0]].w, b = s[F[f][1]].w, c = s[F[f][2]].w, d = s[F[f][3]].w, w = dcross(dsub(b, a), dsub(c, a));
        double own = -ddot(a, w), other = ddot(dsub(d, a), w);
        // Flat ones hold nothing: every side is looked at.
        if (own * other > 0. && fabs(other) > 1e-13 * dlen(w) * dlen(dsub(d, a))) continue;
        out = true;
        Near one = {0};
        triangle(s, F[f][0], F[f][1], F[f][2], &one);
        D3 p = D0;
        for (int i = 0; i < 4; i++) p = dmad(p, s[i].w, one.k[i]);
        double far = ddot(p, p);
        if (far < best) { best = far; *o = one; }
    }
    return out;
}

typedef struct { double d; D3 a, b; Two i; } Apart;
/// How far apart; false when they overlap.
static bool apart(const Pair *p, D3 way, Two from, Apart *out) {
    Corner s[4]; size_t n = 1; double k[4] = {1., 0., 0., 0.};
    s[0] = corner(p, way, from);
    D3 v = s[0].w;
    double tiny = square(1e-9 * (p->a->reach + p->b->reach)), last = MOST_D;
    for (int turn = 0; turn < 48; turn++) {
        double vv = ddot(v, v);
        // No nearer than before: as near as the digits go.
        if (vv <= tiny) return false;
        if (vv >= last * (1. - 1e-13)) break;
        last = vv;
        Corner c = corner(p, dmul(v, -1.), from);
        from = c.i;
        bool had = vv - ddot(v, c.w) <= 1e-11 * vv;
        for (size_t i = 0; i < n && !had; i++) had = s[i].i.a == c.i.a && s[i].i.b == c.i.b;
        if (had) break;
        SPOT(s, n) = c;
        n++;
        Near o;
        if (!nearest(s, n, &o)) return false;
        size_t m = 0;
        for (size_t i = 0; i < n; i++) if (o.keep[i]) { s[m] = s[i]; k[m] = o.k[i]; m++; }
        n = m;
        v = D0;
        for (size_t i = 0; i < n; i++) v = dmad(v, s[i].w, k[i]);
    }
    D3 a = D0, b = D0;
    for (size_t i = 0; i < n; i++) { a = dmad(a, s[i].a, k[i]); b = dmad(b, s[i].b, k[i]); }
    *out = (Apart){dlen(v), a, b, from};
    return true;
}

typedef struct { double d; D3 w; Two i; } Out;
typedef struct { const Pair *p; Two from; Out ways[4]; } Ways;
static void try_way(Ways *s, D3 w) {
    Two i; double d = deep(s->p, w, s->from, &i); Out *o = s->ways;
    if (d >= o[3].d - 1e-12) return;
    // The best few that look different ways.
    int k = 0;
    while (k < 4 && !(o[k].d < MOST_D && ddot(o[k].w, w) > 0.9)) k++;
    if (k < 4 && o[k].d <= d + 1e-12) return;
    o[k < 4 ? k : 3] = (Out){d, w, i};
    for (int a = 1; a < 4; a++) { Out x = o[a]; int j = a; for (; j && drank(o[j - 1].d) > drank(x.d); j--) o[j] = o[j - 1]; o[j] = x; }
}
/// How the cores of two pieces stand, in the first's space. False beyond `most_`.
static bool gap(const Pair *p, PhHint *hint, double most_, PhGap *out) {
    Two from = {hint->a, hint->b};
    bool known = ddot(hint->n, hint->n) > 0.5;
    D3 c = dsub(dadd(d33_on(&p->m, p->b->middle), p->x), p->a->middle);
    D3 way = known ? hint->n : ddot(c, c) > 1e-20 ? dunit(c) : d3(0., 0., 1.);
    if (known) {
        // Still well apart the way they were.
        Two i; double d = deep(p, way, from, &i);
        if (-d > most_) { hint->a = (uint16_t)i.a; hint->b = (uint16_t)i.b; return false; }
    }
    Apart far;
    if (apart(p, way, from, &far)) {
        hint->a = (uint16_t)far.i.a; hint->b = (uint16_t)far.i.b;
        hint->n = dunit(dsub(far.b, far.a));
        *out = (PhGap){far.d, hint->n, far.a, far.b};
        return far.d <= most_;
    }
    // One in the other: the way out that is shortest, from the last one known, the middles, and the sides of both.
    Ways s = {.p = p, .from = from};
    for (int i = 0; i < 4; i++) s.ways[i] = (Out){MOST_D, way, from};
    try_way(&s, way);
    try_way(&s, dunit(c));
    for (int k = 0; k < 3; k++) for (int j = 0; j < 2; j++) { D3 w = D0; w.c[k] = j ? -1. : 1.; try_way(&s, w); }
    size_t na = p->a->sides.n, nb = p->b->sides.n, ea = (na + 47) / 48, eb = (nb + 47) / 48;
    for (size_t i = 0; i < na; i += ea) try_way(&s, p->a->sides.p[i].n);
    for (size_t i = 0; i < nb; i += eb) try_way(&s, dmul(d33_on(&p->m, p->b->sides.p[i].n), -1.));
    // Moved apart that way, the nearest points show a shorter one, until none is. Deep ones have several such, so the best few are followed.
    double size = least(p->a->reach, p->b->reach), hair = 2e-4 * most(size, 1e-4);
    int follow = s.ways[0].d > 0.05 * size ? 4 : 1;
    Out best = s.ways[0];
    for (int f = 0; f < follow; f++) {
        Out own = s.ways[f];
        if (!(own.d < MOST_D)) continue;
        for (int turn = 0; turn < 12; turn++) {
            Pair q = *p;
            q.x = dmad(p->x, own.w, own.d + hair);
            if (!apart(&q, own.w, own.i, &far)) break;
            D3 w = dunit(dsub(far.b, far.a)); Two i; double d = deep(p, w, far.i, &i);
            if (d >= own.d - 1e-9) break;
            own = (Out){d, w, i};
        }
        if (own.d < best.d - 1e-12) best = own;
    }
    hint->n = best.w;
    hint->a = (uint16_t)best.i.a; hint->b = (uint16_t)best.i.b;
    D3 a = AT(p->a->p, best.i.a);
    *out = (PhGap){-best.d, best.w, a, dmad(a, best.w, -best.d)};
    return true;
}
bool phmeet_gap(const Convex *a, const Convex *b, const D33 *turned, D3 x, PhHint *hint, double most_, PhGap *out) {
    Pair p = {a, b, *turned, x};
    return gap(&p, hint, most_, out);
}

/// The part of `p`, a flat shape (or a line), over a flat side.
static void inside(Mem *m, D3s *p, D3s *next, D3s side, D3 n) {
    bool whole_ = p->n > 2;
    for (size_t i = 0; i < side.n; i++) {
        D3 a = side.p[i], b = side.p[(i + 1) % side.n], out = dcross(dsub(b, a), n);
        double l = dlen(out);
        if (l < 1e-12) continue;
        next->n = 0;
        for (size_t j = 0; j < p->n; j++) {
            D3 q = p->p[j], r = p->p[(j + 1) % p->n];
            double dq = ddot(dsub(q, a), out) / l, dr = ddot(dsub(r, a), out) / l;
            if (dq <= 1e-9) PUSH(m, *next, q);
            if ((whole_ || j + 1 < p->n) && ((dq < -1e-9 && dr > 1e-9) || (dq > 1e-9 && dr < -1e-9))) PUSH(m, *next, dlerp(q, r, dq / (dq - dr)));
        }
        D3s t = *p; *p = *next; *next = t;
        if (!p->n) break;
    }
}
static bool is_edge(const Convex *c, D3 w) { return c->p.n == 2 && fabs(ddot(dunit(dsub(c->p.p[1], c->p.p[0])), w)) < 0.2; }
static void ring(Mem *m, D3s *out, const ConvexSide *s, const Convex *c, D3 w, const Pair *to) {
    out->n = 0;
    if (s) for (uint32_t i = 0; i < s->many; i++) PUSH(m, *out, AT(c->p, AT(c->ring, s->from + i)));
    else if (is_edge(c, w)) for (int i = 0; i < 2; i++) PUSH(m, *out, c->p.p[i]);
    if (to) for (size_t i = 0; i < out->n; i++) out->p[i] = dadd(d33_on(&to->m, out->p[i]), to->x);
}
/// What holds the two apart along a way known.
static void points(Mem *m, MeetRoom *room, const Pair *p, const PhGap *g, double most_, PhMeeting *out) {
    const Convex *a = p->a, *b = p->b;
    double skin = a->r + b->r, flat = 0.;
    D3 n = g->n, way = dmul(d33_back(&p->m, n), -1.);
    out->n = n;
    PhPoint one = {dmul(dadd(dmad(g->a, n, a->r), dmad(g->b, n, -b->r)), 0.5), g->d - skin};
    // The flat of each that looks at the other.
    const ConvexSide *sa = convex_side(a, n), *sb = convex_side(b, way);
    if (sa && !(ddot(sa->n, n) > 0.9)) sa = NULL;
    if (sb && !(ddot(sb->n, way) > 0.9)) sb = NULL;
    // The one that looks straightest is what the other's corners are measured from.
    bool first = sa && sb ? ddot(sa->n, n) >= ddot(sb->n, way) - 1e-6 : sa != NULL;
    PhPoints *found = &room->found;
    found->n = 0;
    if (sa || sb) {
        D3 side = first ? sa->n : d33_on(&p->m, sb->n);
        ring(m, first ? &room->base : &room->other, sa, a, n, NULL);
        ring(m, first ? &room->other : &room->base, sb, b, way, p);
        flat = ddot(side, first ? n : dmul(n, -1.));
        double ra = first ? a->r : b->r, rb = first ? b->r : a->r;
        if (room->other.n >= 2) {
            inside(m, &room->other, &room->next, room->base, side);
            for (size_t i = 0; i < room->other.n; i++) {
                D3 q = room->other.p[i]; double d = ddot(side, dsub(q, AT(room->base, 0)));
                if (d - ra - rb <= most_) PUSH(m, *found, (PhPoint){dmad(q, side, (ra - rb - d) * 0.5), d - ra - rb});
            }
            if (flat > 0.9999 && found->n) out->n = first ? side : dmul(side, -1.);
        }
    } else if (is_edge(a, n) && is_edge(b, way)) {
        // Two capsules side by side.
        D3 e0 = dadd(d33_on(&p->m, b->p.p[0]), p->x), e1 = dadd(d33_on(&p->m, b->p.p[1]), p->x), u = dsub(a->p.p[1], a->p.p[0]), v = dsub(e1, e0);
        if (dlen(dcross(dunit(u), dunit(v))) < 0.1) {
            double l = ddot(u, u), t0 = ddot(dsub(e0, a->p.p[0]), u) / l, t1 = ddot(dsub(e1, a->p.p[0]), u) / l;
            double at[2] = {most(least(t0, t1), 0.), least(most(t0, t1), 1.)};
            for (int i = 0; i < 2; i++) {
                double c = at[i];
                D3 pa = dmad(a->p.p[0], u, c), pb = dlerp(e0, e1, fabs(t1 - t0) > 1e-9 ? within((c - t0) / (t1 - t0), 0., 1.) : 0.5);
                double d = ddot(dsub(pb, pa), n) - skin;
                if (c >= 0. && c <= 1. && d <= most_) PUSH(m, *found, (PhPoint){dmul(dadd(dmad(pa, n, a->r), dmad(pb, n, -b->r)), 0.5), d});
            }
        }
    }
    // The nearest points themselves, unless what was found is as near.
    double near = MOST_D, size = least(a->reach, b->reach) * 0.02 + 1e-5;
    for (size_t i = 0; i < found->n; i++) near = least(near, found->p[i].d);
    bool missing = !found->n;
    if (!missing && near > one.d + size * 0.1) {
        missing = true;
        if (!(flat < 0.9999)) for (size_t i = 0; i < found->n && missing; i++) missing = dlen(dsub(found->p[i].at, one.at)) > size;
    }
    if (missing) {
        if (flat < 0.98 && one.d < near - size) found->n = 0;
        PUSH(m, *found, one);
    }
    out->count = phmeet_few(*found, out->n, out->p);
}
bool phmeet_pieces(Mem *m, MeetRoom *room, const Convex *a, const Convex *b, const D33 *turned, D3 x, PhHint *hint, double most_, PhMeeting *out) {
    Pair p = {a, b, *turned, x}; PhGap g;
    if (!gap(&p, hint, most_ + a->r + b->r, &g)) return false;
    points(m, room, &p, &g, most_, out);
    return true;
}
bool phmeet_side(Mem *m, MeetRoom *room, const Convex *t, const Convex *b, const D33 *turned, D3 x, double most_, PhMeeting *out) {
    Pair p = {t, b, *turned, x};
    D3 own = AT(t->sides, 0).n, mid = dadd(d33_on(turned, b->middle), x), c = dsub(mid, t->middle);
    double middle = ddot(own, dsub(mid, AT(t->p, 0)));
    D3 way = ddot(c, c) > 1e-20 ? dunit(c) : own;
    Apart far; Two i = {0, 0}; PhGap g;
    if (apart(&p, way, i, &far)) {
        D3 n = dunit(dsub(far.b, far.a));
        if (!(far.d <= most_ + b->r && ddot(n, own) > -0.05)) return false;
        g = (PhGap){far.d, n, far.a, far.b};
    } else {
        // Through it: back out the way it came, unless most of it is past.
        if (middle < 0.) return false;
        double d = deep(&p, own, i, &i);
        D3 q = dadd(d33_on(turned, AT(b->p, i.b)), x);
        // Only what is over the triangle itself is let up by it.
        g = (PhGap){-d, own, dmad(q, own, d), q};
    }
    points(m, room, &p, &g, most_, out);
    return true;
}

typedef struct { D3 mid, a, b, c, n; double least, far, sign; } FewBy;
static double by_how(const FewBy *f, int turn, const PhPoint *q) {
    switch (turn) {
        case 0: return dlen(dsub(q->at, f->mid)) - (q->d - f->least) * 30.;
        case 1: return dlen(dsub(q->at, f->a)) - (q->d - f->least) * 10.;
        case 2: return fabs(ddot(dcross(dsub(f->b, f->a), dsub(q->at, f->a)), f->n)) - (q->d - f->least) * 3. * f->far;
        default: {
            // Farthest out over any edge of the three.
            double e0 = -ddot(dcross(dsub(f->b, f->a), dsub(q->at, f->a)), f->n) * f->sign, e1 = -ddot(dcross(dsub(f->c, f->b), dsub(q->at, f->b)), f->n) * f->sign, e2 = -ddot(dcross(dsub(f->a, f->c), dsub(q->at, f->c)), f->n) * f->sign;
            return most(most(e0, e1), e2) - (q->d - f->least) * 3. * f->far;
        }
    }
}
size_t phmeet_few(PhPoints p, D3 n, PhPoint out[4]) {
    if (p.n <= 4) { copy(out, p.p, p.n * sizeof *out); return p.n; }
    FewBy f = {.n = n, .far = 1e-9, .least = MOST_D, .mid = D0};
    for (size_t i = 0; i < p.n; i++) {
        f.far = most(f.far, dlen(dsub(p.p[i].at, p.p[0].at)));
        f.least = least(f.least, p.p[i].d);
        f.mid = dadd(f.mid, p.p[i].at);
    }
    // Of those about as deep, the farthest from the middle.
    f.mid = dmul(f.mid, 1. / (double)p.n);
    for (int turn = 0; turn < 4; turn++) {
        size_t best = 0; int64_t most_ = INT64_MIN;
        for (size_t i = 0; i < p.n; i++) { int64_t x = drank(by_how(&f, turn, &p.p[i])); if (!i || x > most_) { most_ = x; best = i; } }
        out[turn] = p.p[best];
        p.p[best] = p.p[--p.n];
        if (turn == 0) f.a = out[0].at;
        if (turn == 1) f.b = out[1].at;
        if (turn == 2) { f.c = out[2].at; f.sign = dsign(ddot(dcross(dsub(f.b, f.a), dsub(f.c, f.a)), n)); }
    }
    return 4;
}
