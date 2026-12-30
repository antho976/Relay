// What a mould gives a part: outlines pressed into a face or raised on it, a wall of one thickness round a hollow, walls that lean so that it comes out.
#include "model/form.h"

/// The way from the middle of the body a place on the skin is seen from, and the two axes that way does not look along.
static uint32_t axis_of(V3 w) { const V3 a = v3(fabsf(w.c[0]), fabsf(w.c[1]), fabsf(w.c[2])); return a.c[0] > a.c[1] && a.c[0] > a.c[2] ? 0 : a.c[1] > a.c[2] ? 1 : 2; }
static const char *axes_said(uint32_t k) { return k == 0 ? "y, z" : k == 1 ? "x, z" : "x, y"; }
static V3 one(uint32_t k) { V3 v = v3(0.f, 0.f, 0.f); v.c[k] = 1.f; return v; }

/// An outline moved in by `by` (out below 0), each side as far; false when it closes.
static bool moved_in(Mem *mem, D2s a, double by, D2s *out) {
    out->n = 0;
    const size_t n = a.n;
    for (size_t i = 0; i < n; i++) {
        const D2 p = AT(a, (i + n - 1) % n), q = AT(a, i), r = AT(a, (i + 1) % n);
        double ux = q.c[0] - p.c[0], uy = q.c[1] - p.c[1], vx = r.c[0] - q.c[0], vy = r.c[1] - q.c[1];
        const double ul = most(hypot(ux, uy), 1e-300), vl = most(hypot(vx, vy), 1e-300);
        ux /= ul; uy /= ul; vx /= vl; vy /= vl;
        // Counter-clockwise: in is to the left of both.
        const double k = 1. + ux * vx + uy * vy, m = by / most(k, .2);
        PUSH(mem, *out, d2(q.c[0] - (uy + vy) * m, q.c[1] + (ux + vx) * m));
    }
    for (size_t i = 0; i < n; i++) {
        const D2 p = AT(a, i), q = AT(a, (i + 1) % n), x = AT(*out, i), y = AT(*out, (i + 1) % n);
        if (!((q.c[0] - p.c[0]) * (y.c[0] - x.c[0]) + (q.c[1] - p.c[1]) * (y.c[1] - x.c[1]) > 0.)) return false;
    }
    return true;
}
typedef struct { V3 at, n, u, v; } Seat;                    // a place on the skin: its way out, and where the outline's two axes lie
LIST(Seat, Seats);
/// A body between an outline at height `a` and one at height `b` over a seat.
static Mesh frustum(Mem *mem, const Seat *s, D2s low, D2s high, double a, double b) {
    V3s at = {0};
    Ids from = {0}, corners = {0};
    const uint32_t n = (uint32_t)low.n;
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < n; i++) {
        const D2 p = k ? AT(high, i) : AT(low, i);
        PUSH(mem, at, add(s->at, add(add(mul(s->u, (float)p.c[0]), mul(s->v, (float)p.c[1])), mul(s->n, (float)(k ? b : a)))));
    }
    PUSH(mem, from, 0);
    for (uint32_t i = n; i-- > 0;) PUSH(mem, corners, i);
    PUSH(mem, from, (uint32_t)corners.n);
    for (uint32_t i = 0; i < n; i++) PUSH(mem, corners, n + i);
    PUSH(mem, from, (uint32_t)corners.n);
    for (uint32_t i = 0; i < n; i++) { const uint32_t j = (i + 1) % n, q[4] = {i, j, n + j, n + i}; for (int k = 0; k < 4; k++) PUSH(mem, corners, q[k]); PUSH(mem, from, (uint32_t)corners.n); }
    Mesh raw = mesh_of_faces(mem, at, from, corners), m = mesh_triangulate(mem, &raw);
    if (dot(cross(s->u, s->v), s->n) < 0.f) mesh_flip(mem, &m);
    set_v2(mem, &m, "uv", BY_CORNER, ({ V2s uv = {0}; SIZED(mem, uv, m.corners.n); FILL(uv, uv2(0.f, 0.f)); uv; }));
    set_f32(mem, &m, "wear", BY_FACE, zeroes(mem, faces_of(&m)));
    return m;
}
static Why seats_of(Mem *mem, const Press *s, const Mesh *t, const Bvh *tree, const Box3 *box, Seats *out) {
    const V3 way = unit(s->way), mid = lerp(box->lo, box->hi, .5f);
    const uint32_t k = axis_of(way), i = k == 0 ? 1 : 0, j = k == 2 ? 1 : 2;
    const float far = len(sub(box->hi, box->lo)) * 1.01f + 1e-4f;
    const size_t n = s->at.n ? s->at.n : 1;
    for (size_t q = 0; q < n; q++) {
        V3 p = mid;
        if (s->at.n) { const D3 a = AT(s->at, q); if (s->near) p = small(a); else { p.c[i] = (float)a.c[0]; p.c[j] = (float)a.c[1]; } }
        // From outside in; a place given by three numbers is on the skin that is nearest to it on that line.
        const V3 o = add(p, mul(way, far + (s->near ? len(sub(p, mid)) : 0.f)));
        Hit h, best = {0};
        bool is = false;
        for (float past = 0.f; bvh_next(tree, o, mul(way, -1.f), past, far * 3.f, &h); past = h.t) {
            if (dot(face_way(t, h.tri), way) <= 0.f) continue;
            const float full = dot(sub(o, p), way);
            if (!is || (s->near && fabsf(h.t - full) < fabsf(best.t - full))) { best = h; is = true; }
            if (!s->near) break;
        }
        if (!is) return solid_why(mem, "%s() meets nothing at (%.4g, %.4g) from that side: `at` is (%s) in the solid's own metres, and it goes from (%.4g, %.4g) to (%.4g, %.4g) there; its middle may be open", s->name,
            (double)p.c[i], (double)p.c[j], axes_said(k), (double)box->lo.c[i], (double)box->lo.c[j], (double)box->hi.c[i], (double)box->hi.c[j]);
        Seat x = {.at = sub(o, mul(way, best.t)), .n = unit(face_way(t, best.tri))};
        // The two axes laid into the face.
        x.u = unit(sub(one(i), mul(x.n, dot(one(i), x.n))));
        x.v = cross(x.n, x.u);
        if (dot(x.v, one(j)) < 0.f) x.v = mul(x.v, -1.f);
        PUSH(mem, *out, x);
    }
    return NULL;
}
Why form_press(Mem *mem, const Press *s, const Mesh *m, const Mesh *seat, unsigned threads, Mesh *out) {
    Box3 box;
    const Mesh t = solid_plain(mem, m, threads);
    if (!mesh_box(&t, &box) || !(len(sub(box.hi, box.lo)) < 1e6f)) return solid_why(mem, "%s() has nothing to work on", s->name);
    const Bvh tree = solid_tree(mem, &t, threads);
    Seats seats = {0};
    Why why = seats_of(mem, s, &t, &tree, &box, &seats);
    if (why) return why;
    if (s->seats) {
        Mesh all = {0};
        for (size_t q = 0; q < seats.n; q++) {
            const Seat *x = &AT(seats, q);
            // Seen from outside its x goes the way of the first axis, or against it where the two are the other way round.
            const V3 v = x->v, u = cross(v, x->n);
            Xf at = {{{0.}}}; const Xf turn = xf_turn(2, s->turn);
            for (int r = 0; r < 3; r++) { at.m[r][0] = (double)u.c[r]; at.m[r][1] = (double)v.c[r]; at.m[r][2] = (double)x->n.c[r]; at.m[r][3] = (double)x->at.c[r]; }
            at = xf_after(&at, &turn);
            Mesh c = mesh_copy(mem, seat);
            mesh_move(mem, &c, &at);
            mesh_add(mem, &all, &c);
        }
        *out = all;
        return NULL;
    }
    // The outline counter-clockwise about its own place, turned.
    D2s flat = {0}, wide_ = {0}, end = {0};
    const double c = cos(turned_deg64(s->turn)), d = sin(turned_deg64(s->turn));
    for (size_t i = 0; i < s->outline.n; i++) { const D2 p = AT(s->outline, i); PUSH(mem, flat, d2(p.c[0] * c - p.c[1] * d, p.c[0] * d + p.c[1] * c)); }
    if (flat.n < 3 || !(fabs(loop_area2(flat)) > 1e-14)) return solid_why(mem, "%s() has an outline of no area", s->name);
    if (loop_area2(flat) < 0.) for (size_t i = 0; i < flat.n / 2; i++) { const D2 x = AT(flat, i); AT(flat, i) = AT(flat, flat.n - 1 - i); AT(flat, flat.n - 1 - i) = x; }
    const double size = (double)len(sub(box.hi, box.lo)), lean = tan(turned_deg64(s->draft));
    Shop *shop = shop_open(mem, threads);
    Body first;
    Bodies tools = {0};
    why = shop_body(shop, &t, false, "the solid", &first);
    for (size_t q = 0; q < seats.n && !why; q++) {
        const Seat *x = &AT(seats, q);
        // How far the skin rises over the face's plane, or falls under it, within the outline: a round one does both.
        double high = 0., low = 0.;
        const float up = (float)most(fabs(s->deep), size * .02);
        for (size_t i = 0; i < flat.n; i++) for (int half = 1; half <= 2; half++) {
            const D2 p = AT(flat, i);
            const V3 at = add(x->at, add(mul(x->u, (float)p.c[0] * .5f * (float)half), mul(x->v, (float)p.c[1] * .5f * (float)half)));
            Hit h;
            if (!bvh_ray(&tree, add(at, mul(x->n, up)), mul(x->n, -1.f), up * 3.f, &h) || dot(face_way(&t, h.tri), x->n) <= 0.f) continue;
            const double z = (double)(up - h.t);
            high = most(high, z); low = least(low, z);
        }
        const double over = size * 1e-3 + 1e-6;
        Mesh tool;
        if (s->deep >= 0.) {
            const double deep = s->deep > 0. ? s->deep : size * 1.1;
            if (!moved_in(mem, flat, -(high + over) * lean, &wide_) || !moved_in(mem, flat, deep * lean, &end)) { why = solid_why(mem, "%s() `draft` of %s degrees closes the outline before it is %s m deep: lean its walls less, or go less deep", s->name, solid_real(mem, s->draft), solid_real(mem, deep)); break; }
            tool = frustum(mem, x, end, wide_, -deep, high + over);
        } else {
            // Its foot stands in the body, no deeper than the wall there is.
            const double foot = -low + over;
            if (!moved_in(mem, flat, -foot * lean, &wide_) || !moved_in(mem, flat, -s->deep * lean, &end)) { why = solid_why(mem, "%s() `draft` of %s degrees closes the outline before it is %s m high: lean its walls less", s->name, solid_real(mem, s->draft), solid_real(mem, -s->deep)); break; }
            tool = frustum(mem, x, wide_, end, -foot, -s->deep);
        }
        Body b;
        why = shop_body(shop, &tool, s->deep >= 0., "its outline (does it cross itself?)", &b);
        if (!why) PUSH(mem, tools, b);
    }
    if (!why) {
        const Body all = shop_mix(shop, first, shop_mix_all(shop, tools.p, tools.n, BODY_JOIN), s->deep >= 0. ? BODY_CUT : BODY_JOIN);
        why = shop_empty(shop, all) ? solid_why(mem, "%s() leaves nothing of the solid", s->name) : shop_mesh(shop, mem, all, out);
    }
    if (why) why = solid_why(mem, "%s", why);
    shop_close(shop);
    if (!why && net_marked(&t)) { const Mesh *of = &t; net_carry(mem, &of, 1, out, .02f, threads); }
    return why;
}

// ---- faces moved, each as far as is said of it, and the points go where they meet
/// `far`: how far along its own way out each triangle's plane goes, at a point.
typedef double (*FarOf)(const void *of, size_t tri, V3 n, V3 p);
static V3s faces_moved(Mem *mem, const Mesh *t, FarOf far, const void *of) {
    typedef struct { double a[6], b[3]; } Sums;             // of n nT, and of n times how far
    LIST(Sums, AllSums);
    AllSums sums = {0};
    V3s out = {0};
    SIZED(mem, sums, t->at.n);
    memset(sums.p, 0, sums.n * sizeof *sums.p);
    for (size_t f = 0; f < faces_of(t); f++) {
        const V3 raw = face_way(t, f), n = unit(raw);
        if (!(len(raw) > 1e-14f)) continue;
        for (size_t k = 0; k < 3; k++) {
            // By the angle it has there, so that a face counts the same however it is cut.
            const V3 p = corner_at(t, f * 3 + k), a = unit(sub(corner_at(t, f * 3 + (k + 1) % 3), p)), b = unit(sub(corner_at(t, f * 3 + (k + 2) % 3), p));
            const double w = acos((double)withinf(dot(a, b), -1.f, 1.f)), d = far(of, f, n, p);
            Sums *s = &AT(sums, AT(t->corners, f * 3 + k));
            const D3 q = wide(n);
            s->a[0] += w * q.c[0] * q.c[0]; s->a[1] += w * q.c[0] * q.c[1]; s->a[2] += w * q.c[0] * q.c[2]; s->a[3] += w * q.c[1] * q.c[1]; s->a[4] += w * q.c[1] * q.c[2]; s->a[5] += w * q.c[2] * q.c[2];
            for (int c = 0; c < 3; c++) s->b[c] += w * d * q.c[c];
        }
    }
    for (size_t v = 0; v < t->at.n; v++) {
        const Sums *s = &AT(sums, v);
        const double e = (s->a[0] + s->a[3] + s->a[5]) * 1e-4 + 1e-12;
        const D3 r0 = d3(s->a[0] + e, s->a[1], s->a[2]), r1 = d3(s->a[1], s->a[3] + e, s->a[4]), r2 = d3(s->a[2], s->a[4], s->a[5] + e), b = d3(s->b[0], s->b[1], s->b[2]);
        const D3 c0 = dcross(r1, r2), c1 = dcross(r2, r0), c2 = dcross(r0, r1);
        const double det = ddot(r0, c0);
        PUSH(mem, out, add(AT(t->at, v), small(dmul(dadd(dadd(dmul(c0, b.c[0]), dmul(c1, b.c[1])), dmul(c2, b.c[2])), 1. / det))));
    }
    return out;
}
/// The first triangle that a move turned over, or UINT32_MAX.
static uint32_t turned_over(const Mesh *was, const Mesh *now) {
    for (uint32_t f = 0; f < faces_of(was); f++) { const V3 a = face_way(was, f), b = face_way(now, f); if (dot(a, b) < 0.f && len(b) > len(a) * 1e-3f && len(b) > 1e-12f) return f; }
    return UINT32_MAX;
}
static double hollow_far(const void *of, size_t tri, V3 n, V3 p) { const Reals *d = of; (void)n; (void)p; return AT(*d, tri); }
Why form_hollow(Mem *mem, const FormHollow *s, const Mesh *m, unsigned threads, Mesh *out) {
    Box3 box;
    Mesh w = mesh_weld(mem, m, 1e-6f, threads), t = mesh_triangulate(mem, &w);
    if (!mesh_box(&t, &box) || !(len(sub(box.hi, box.lo)) < 1e6f)) return "hollow() has nothing to work on";
    const float size = len(sub(box.hi, box.lo));
    const V3 way = unit(s->open);
    const Bvh tree = solid_tree(mem, &t, threads);
    Reals far = {0};
    bool any = false;
    for (size_t f = 0; f < faces_of(&t); f++) {
        double d = -s->wall;
        const V3 n = unit(face_way(&t, f)), mid = mul(add(add(corner_at(&t, f * 3), corner_at(&t, f * 3 + 1)), corner_at(&t, f * 3 + 2)), 1.f / 3.f);
        // Open where a face looks that way and nothing of the solid is before it.
        if (s->has_open && dot(n, way) > .8f && !bvh_meets(&tree, add(mid, mul(n, size * 1e-5f)), way, size * 2.f)) { d = (double)size * .01; any = true; }
        PUSH(mem, far, d);
    }
    if (s->has_open && !any) return "hollow() finds no face that looks to the open side: `open` is a side such as \"top\", or None for a hollow that is shut";
    Mesh in = mesh_copy(mem, &t);
    in.at = faces_moved(mem, &t, hollow_far, &far);
    const uint32_t bad = turned_over(&t, &in);
    if (bad != UINT32_MAX) {
        const V3 p = corner_at(&t, (size_t)bad * 3);
        return solid_why(mem, "hollow() has no room for walls of %s m at (%.4f, %.4f, %.4f): what lies there is thinner than two of them, or rounded tighter. hollow() before edges(), or thinner walls", solid_real(mem, s->wall), (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    }
    Shop *shop = shop_open(mem, threads);
    Body a, b;
    Why why = shop_body(shop, &t, false, "the solid", &a);
    if (!why) why = shop_body(shop, &in, true, "the hollow", &b);
    if (!why) { a = shop_mix(shop, a, b, BODY_CUT); why = shop_empty(shop, a) ? "hollow() leaves nothing" : shop_mesh(shop, mem, a, out); }
    if (why) why = solid_why(mem, "%s", why);
    shop_close(shop);
    if (!why && net_marked(&t)) { const Mesh *of = &t; net_carry(mem, &of, 1, out, .02f, threads); }
    return why;
}

typedef struct { V3 way; float low; double lean; } Leaning;
static double lean_far(const void *of, size_t tri, V3 n, V3 p) {
    const Leaning *l = of;
    (void)tri;
    const double up = (double)dot(n, l->way);
    return fabs(up) > .5 ? 0. : -(double)(dot(p, l->way) - l->low) * l->lean * sqrt(1. - up * up);
}
Why form_lean(Mem *mem, const FormLean *s, const Mesh *m, unsigned threads, Mesh *out) {
    Mesh w = mesh_weld(mem, m, 1e-6f, threads), t = mesh_triangulate(mem, &w);
    if (!faces_of(&t)) return "draft() has nothing to work on";
    Leaning l = {.way = unit(s->way), .low = INFINITY, .lean = tan(turned_deg64(s->deg))};
    for (size_t i = 0; i < t.at.n; i++) l.low = leastf(l.low, dot(AT(t.at, i), l.way));
    Mesh to = mesh_copy(mem, &t);
    to.at = faces_moved(mem, &t, lean_far, &l);
    const uint32_t bad = turned_over(&t, &to);
    if (bad != UINT32_MAX) {
        const V3 p = corner_at(&t, (size_t)bad * 3);
        return solid_why(mem, "draft() of %s degrees leaves no width at (%.4f, %.4f, %.4f): lean less; draft() before edges()", solid_real(mem, s->deg), (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    }
    *out = to;
    return NULL;
}
