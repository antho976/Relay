// What is sewn along a line on a cloth as it lies: a cord, piping, a tape or a strap laid over its folds. It goes from triangle to triangle of the
// cloth there is in the end, thinned, so it is neither under it nor in the air. New in the C.
#include "cloth/make.h"

typedef struct { D3 at, out; } On;
LIST(On, Ons);
LIST(Near, Nears);
typedef struct { Mem *m; const Mesh *sheet; V3s n; Bvh tree; Floats half; SideList sides; Book side; } Ground;

static Tri tri(const Ground *g, size_t t) { const uint32_t *c = SPAN(g->sheet->corners, t * 3, 3); return (Tri){{c[0], c[1], c[2]}}; }
static D3 spot(const Ground *g, uint32_t v) { return wide(AT(g->sheet->at, v)); }
static D3 out_at(const Ground *g, size_t t, D3 p, double *half) {
    const Tri v = tri(g, t);
    const D3 a = spot(g, v.v[0]), b = spot(g, v.v[1]), c = spot(g, v.v[2]), n = dcross(dsub(b, a), dsub(c, a));
    const double all = most(ddot(n, n), 1e-24), x = ddot(dcross(dsub(b, p), dsub(c, p)), n) / all, y = ddot(dcross(dsub(c, p), dsub(a, p)), n) / all, by[3] = {x, y, 1. - x - y};
    D3 o = d3(0., 0., 0.);
    double h = 0.;
    for (int k = 0; k < 3; k++) { o = dadd(o, dmul(wide(AT(g->n, v.v[k])), by[k])); h += (double)AT(g->half, v.v[k]) * by[k]; }
    if (half) *half = h;
    return dunit(o);
}
static bool onto(const Ground *g, D3 p, double far, Near *o) { return bvh_nearest(&g->tree, thin3(p), (float)far, o); }

/// Where each place of a line drawn by eye, some way off the cloth, comes down on it. All go the way the cloth looks round there as a whole: each
/// straight to what is nearest to it, a line would lean from fold to fold. `ways` are those ways, nothing where it looks every way at once.
static Why down_on(const Ground *g, D3s line, Nears *o, D3s *ways) {
    D3s out = {0};
    for (size_t i = 0; i < line.n; i++) {
        Near q;
        const D3 p = AT(line, i);
        if (!onto(g, p, 0.12, &q)) {
            if (!onto(g, p, 100., &q)) return "cord(): its line is nowhere near the cloth";
            return cloth_why(g->m, "cord(): (%.2f, %.2f, %.2f) of its line is %.0f cm off the cloth, which is nearest at (%.2f, %.2f, %.2f)", p.c[0], p.c[1], p.c[2], (double)q.d * 100., (double)q.at.c[0], (double)q.at.c[1], (double)q.at.c[2]);
        }
        PUSH(g->m, *o, q);
        PUSH(g->m, out, out_at(g, q.tri, wide(q.at), NULL));
    }
    for (size_t i = 0; i < line.n; i++) {
        const D3 p = AT(line, i);
        D3 way = d3(0., 0., 0.);
        // As far round as it still looks one way: down a front half a metre, round a wrist a few centimetres.
        for (double wide_ = 0.5; wide_ > 0.02; wide_ /= 2.) {
            double all = 0.;
            way = d3(0., 0., 0.);
            for (size_t k = 0; k < line.n; k++) { const double w = 1. - eased(dlen(dsub(AT(line, k), p)) / wide_); way = dadd(way, dmul(AT(out, k), w)); all += w; }
            if (dlen(way) > 0.85 * all) break;
            way = d3(0., 0., 0.);
        }
        if (dlen(way) > 0.) way = dunit(way);
        PUSH(g->m, *ways, way);
        if (AT(*o, i).d < 0.003f || !(dlen(way) > 0.)) continue;
        float far = 0.12f;
        for (int k = 0; k < 2; k++) {
            const D3 to = dmul(way, k ? 1. : -1.);
            Hit h;
            if (!bvh_ray(&g->tree, thin3(p), thin3(to), far, &h)) continue;
            far = h.t;
            AT(*o, i) = (Near){h.t, thin3(dadd(p, dmul(to, (double)h.t))), h.tri};
        }
    }
    return NULL;
}

/// From one place on the cloth to another as a plane through both cuts it, over every fold on the way. False: that way does not lead there.
static bool walk(const Ground *g, Near from, Near to, D3 up_, Ons *o) {
    const D3 a = wide(from.at), b = wide(to.at), way = dsub(b, a), up = dlen(up_) > 0.5 ? up_ : dunit(dadd(out_at(g, from.tri, a, NULL), out_at(g, to.tri, b, NULL))), across = dunit(dcross(way, up));
    const double far = 3. * dlen(way) + 0.03;
    uint32_t t = from.tri, came = NOT_ONE;
    double gone = 0.;
    D3 at = a;
    const size_t began = o->n;
    PUSH(g->m, *o, ((On){a, out_at(g, t, a, NULL)}));
    for (int turn = 0; turn < 4000 && t != to.tri; turn++) {
        const Tri v = tri(g, t);
        uint32_t best = NOT_ONE;
        D3 next = at;
        double ahead = -MOST;
        for (int k = 0; k < 3; k++) {
            const uint32_t x = v.v[k], y = v.v[(k + 1) % 3], s = book_has(&g->side, side_key(x, y));
            const double p = ddot(dsub(spot(g, x), a), across), q = ddot(dsub(spot(g, y), a), across);
            if (s == came || s == NOT_ONE || (p > 0.) == (q > 0.)) continue;
            const D3 c = dadd(spot(g, x), dmul(dsub(spot(g, y), spot(g, x)), p / (p - q)));
            if (ddot(dsub(c, at), way) > ahead) { ahead = ddot(dsub(c, at), way); best = s; next = c; }
        }
        if (best == NOT_ONE) break;
        gone += dlen(dsub(next, at));
        at = next;
        PUSH(g->m, *o, ((On){at, out_at(g, t, at, NULL)}));
        const uint32_t f = AT(g->sides.from, best);
        if (AT(g->sides.from, best + 1) - f != 2 || gone > far) break;
        t = AT(g->sides.faces, f) == t ? AT(g->sides.faces, f + 1) : AT(g->sides.faces, f);
        came = best;
    }
    if (t == to.tri) return true;
    o->n = began;
    return false;
}

/// The line a step at a time, evened out so that it goes over a crease and not down into it, and never under the cloth: `high` off its middle.
static Ons course(const Ground *g, const Ons *was, double step, double high, bool closed) {
    Ons o = {0};
    double left = 0.;
    for (size_t i = 0; i + 1 < was->n; i++) {
        const On a = AT(*was, i), b = AT(*was, i + 1);
        const double l = dlen(dsub(b.at, a.at));
        for (; left < l; left += step) { const double t = left / l; PUSH(g->m, o, ((On){dadd(dmul(a.at, 1. - t), dmul(b.at, t)), dunit(dadd(dmul(a.out, 1. - t), dmul(b.out, t)))})); }
        left -= l;
    }
    if (closed) { while (o.n > 3 && dlen(dsub(AT(o, o.n - 1).at, AT(o, 0).at)) < step * 0.6) o.n--; } else PUSH(g->m, o, AT(*was, was->n - 1));
    const size_t n = o.n;
    for (size_t i = 0; i < n; i++) AT(o, i).at = dadd(AT(o, i).at, dmul(AT(o, i).out, high));
    for (int turn = 0; turn < 8; turn++) {
        const Ons last = COPY_OF(g->m, o);
        for (size_t i = 0; i < n; i++) {
            if (!closed && (!i || i + 1 == n)) continue;
            const On a = AT(last, (i + n - 1) % n), b = AT(last, i), c = AT(last, (i + 1) % n);
            On *x = &AT(o, i);
            x->out = dunit(dadd(dadd(a.out, c.out), b.out));
            x->at = dadd(dmul(b.at, 0.5), dmul(dadd(a.at, c.at), 0.25));
        }
        for (size_t i = 0; i < n; i++) {
            On *x = &AT(o, i);
            Near q;
            if (!onto(g, x->at, high * 3. + 0.01, &q)) continue;
            const D3 d = dsub(x->at, wide(q.at)), out = out_at(g, q.tri, wide(q.at), NULL);
            const double by = dlen(d) * (ddot(d, out) < 0. ? -1. : 1.);
            if (by < high) x->at = dadd(x->at, dmul(out, high - by));
        }
    }
    return o;
}
static D3 along(const Ons *l, size_t i, bool closed) {
    const size_t n = l->n, a = i ? i - 1 : closed ? n - 1 : 0, b = i + 1 < n ? i + 1 : closed ? 0 : n - 1;
    return dunit(dsub(AT(*l, b).at, AT(*l, a).at));
}

/// A flat tape: each of its rows laid sideways on the cloth from its middle out, its edges turned down onto it.
static Mesh tape(const Ground *g, const Ons *mid, double w, double t, bool closed) {
    Mem *m = g->m;
    const int each = (int)within(ceil(w / 0.012), 1., 12.), many = 2 * each + 3;
    const size_t n = mid->n;
    D3s at = {0}, up = {0};
    SIZED(m, at, n * (size_t)many);
    SIZED(m, up, n * (size_t)many);
    for (size_t i = 0; i < n; i++) {
        const On o = AT(*mid, i);
        const D3 fore = along(mid, i, closed);
        AT(at, i * (size_t)many + (size_t)each + 1) = o.at;
        AT(up, i * (size_t)many + (size_t)each + 1) = o.out;
        for (int side = -1; side < 2; side += 2) {
            D3 p = o.at, out = o.out;
            for (int k = 1; k <= each; k++) {
                D3 to = dadd(p, dmul(dunit(dcross(out, fore)), -side * w / 2. / each));
                Near q;
                double half = 0.;
                if (onto(g, to, 0.02 + t, &q)) {
                    const D3 way = out_at(g, q.tri, wide(q.at), &half);
                    // Over the brink of a fold it goes on straight.
                    if (ddot(way, out) > 0.3) { out = dunit(dadd(way, out)); to = dadd(wide(q.at), dmul(way, half + t)); }
                }
                const size_t x = i * (size_t)many + (size_t)(each + 1 + side * k);
                AT(at, x) = p = to;
                AT(up, x) = out;
            }
        }
    }
    // Stiffer than what it is on.
    for (int turn = 0; turn < 3; turn++) {
        const D3s was = COPY_OF(m, at);
        for (size_t i = 0; i < n; i++) for (int k = 1; k <= 2 * each + 1; k++) {
            if (!closed && (!i || i + 1 == n)) continue;
            const size_t x = i * (size_t)many + (size_t)k, a = (i + n - 1) % n * (size_t)many + (size_t)k, b = (i + 1) % n * (size_t)many + (size_t)k;
            const D3 to = dmul(dadd(AT(was, a), AT(was, b)), 0.5);
            const double by = ddot(dsub(to, AT(was, x)), AT(up, x));
            AT(at, x) = dadd(dadd(AT(was, x), dmul(dsub(dsub(to, AT(was, x)), dmul(AT(up, x), by)), 0.5)), dmul(AT(up, x), most(by, 0.) * 0.5));
        }
    }
    for (size_t i = 0; i < n; i++) for (int side = 0; side < 2; side++) {
        const size_t x = i * (size_t)many + (side ? (size_t)many - 1 : 0), y = side ? x - 1 : x + 1;
        AT(at, x) = dsub(AT(at, y), dmul(AT(up, y), t * 1.6));
    }
    Tris tris = {0};
    V2s uv = {0};
    V3s place_ = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, place_, thin3(AT(at, i)));
    double gone = 0.;
    for (size_t i = 0; i + (closed ? 0 : 1) < n; i++) {
        const size_t j = (i + 1) % n;
        const double l = dlen(dsub(AT(*mid, j).at, AT(*mid, i).at));
        for (int k = 0; k + 1 < many; k++) {
            const uint32_t a = (uint32_t)(i * (size_t)many) + (uint32_t)k, b = a + 1, c = (uint32_t)(j * (size_t)many) + (uint32_t)k, d = c + 1;
            const float u = (float)(w * k / (many - 1)), v = (float)(w * (k + 1) / (many - 1)), y = (float)gone, z = (float)(gone + l);
            const V2 p[4] = {{{u, y}}, {{v, y}}, {{u, z}}, {{v, z}}};
            PUSH(m, tris, (Tri){{a, b, c}}); PUSH(m, uv, p[0]); PUSH(m, uv, p[1]); PUSH(m, uv, p[2]);
            PUSH(m, tris, (Tri){{b, d, c}}); PUSH(m, uv, p[1]); PUSH(m, uv, p[3]); PUSH(m, uv, p[2]);
        }
        gone += l;
    }
    if (!closed) for (int end = 0; end < 2; end++) for (int k = 1; k + 2 < many; k++) {
        const uint32_t row = end ? (uint32_t)((n - 1) * (size_t)many) : 0;
        PUSH(m, tris, end ? ((Tri){{row, row + (uint32_t)k, row + (uint32_t)k + 1}}) : ((Tri){{row, row + (uint32_t)k + 1, row + (uint32_t)k}}));
        for (int c = 0; c < 3; c++) PUSH(m, uv, ((V2){{(float)(w * (c ? k : 0) / many), 0.f}}));
    }
    Mesh o = mesh_of_tris(m, place_, tris);
    // Out is where the cloth's own side is.
    double sum = 0.;
    for (size_t i = 0; i < tris.n; i++) { const Tri v = AT(tris, i); sum += ddot(dcross(dsub(AT(at, v.v[1]), AT(at, v.v[0])), dsub(AT(at, v.v[2]), AT(at, v.v[0]))), AT(up, v.v[0])); }
    if (sum < 0.) {
        for (size_t i = 0; i < tris.n; i++) { Tri *v = &AT(tris, i); const uint32_t x = v->v[1]; v->v[1] = v->v[2]; v->v[2] = x; const V2 y = AT(uv, i * 3 + 1); AT(uv, i * 3 + 1) = AT(uv, i * 3 + 2); AT(uv, i * 3 + 2) = y; }
        o = mesh_of_tris(m, place_, tris);
    }
    cloth_uv(m, &o, uv);
    return o;
}

Why cloth_laid_along(Mem *m, const Mesh *sheet, Floats half, D3s places, double r, double w, unsigned threads, Mesh *out) {
    Ground g = {.m = m, .sheet = sheet, .n = rig_smooth_normals(m, sheet), .half = half, .side = book_of(m, sheet->at.n * 3)};
    Tris tris = {0};
    double mean = 0.;
    if (!faces_of(sheet)) return "cord(): there is no cloth to lay it on";
    for (size_t t = 0; t < faces_of(sheet); t++) PUSH(m, tris, tri(&g, t));
    g.sides = cloth_sides_of(m, tris);
    for (size_t i = 0; i < g.sides.ends.n; i++) *book_at(&g.side, side_key(AT(g.sides.ends, i).v[0], AT(g.sides.ends, i).v[1])) = (uint32_t)i;
    g.tree = bvh_new(m, mesh_tri3s(m, sheet->at, sheet->corners), threads);
    for (size_t i = 0; i < half.n; i++) mean += (double)AT(half, i) / (double)half.n;
    const size_t n = places.n;
    const bool closed = n > 3 && dlen(dsub(AT(places, 0), AT(places, n - 1))) < 1e-3;
    // A smooth line through the places, first in the air.
    D3s line = {0};
    for (size_t i = 0; i + 1 < n; i++) {
        const D3 b = AT(places, i), c = AT(places, i + 1), a = i ? AT(places, i - 1) : closed ? AT(places, n - 2) : b, d = i + 2 < n ? AT(places, i + 2) : closed ? AT(places, 1) : c;
        const int k = (int)within(ceil(dlen(dsub(c, b)) / 0.03), 1., 400.);
        for (int j = 0; j < k; j++) {
            const double t = (double)j / k;
            D3 q;
            for (int x = 0; x < 3; x++) q.c[x] = 0.5 * (2. * b.c[x] + (c.c[x] - a.c[x]) * t + (2. * a.c[x] - 5. * b.c[x] + 4. * c.c[x] - d.c[x]) * t * t + (3. * b.c[x] - a.c[x] - 3. * c.c[x] + d.c[x]) * t * t * t);
            PUSH(m, line, q);
        }
    }
    PUSH(m, line, AT(places, n - 1));
    Ons on = {0};
    Nears down = {0};
    D3s ways = {0};
    const Why off = down_on(&g, line, &down, &ways);
    if (off) return off;
    Near was = {0};
    for (size_t i = 0; i < line.n; i++) {
        const Near q = AT(down, i);
        if (i && !walk(&g, was, q, AT(ways, i), &on)) for (int k = 0; k < 8; k++) {
            Near x;
            if (onto(&g, dadd(dmul(wide(was.at), 1. - k / 8.), dmul(wide(q.at), k / 8.)), 0.12, &x)) PUSH(m, on, ((On){wide(x.at), out_at(&g, x.tri, wide(x.at), NULL)}));
        }
        was = q;
    }
    PUSH(m, on, ((On){wide(was.at), out_at(&g, was.tri, wide(was.at), NULL)}));
    double l = 0.;
    for (size_t i = 0; i + 1 < on.n; i++) l += dlen(dsub(AT(on, i + 1).at, AT(on, i).at));
    const double step = most(w > 0. ? within(w * 0.3, 0.003, 0.008) : within(r * 1.4, 0.002, 0.008), l / 4000.);
    if (l < step * 3.) return "cord(): its line is shorter than it is thick";
    const Ons mid = course(&g, &on, step, mean + (w > 0. ? r : r * 0.7), closed);
    if (w > 0.) { *out = tape(&g, &mid, w, r, closed); cloth_all_faces(m, out, "wear", 0.f); return NULL; }
    D3s pts = {0};
    for (size_t i = 0; i < mid.n; i++) PUSH(m, pts, AT(mid, i).at);
    return cloth_tube(m, pts, r, 8, closed, threads, out);
}
