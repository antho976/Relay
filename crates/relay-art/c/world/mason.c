// Stones, boards, slabs, straps and turned pieces put together: `Works` of src/world/kit.rs.
#include "world/in.h"

void wild_sorted(Reals l) { for (size_t i = 1; i < l.n; i++) { double x = l.p[i]; size_t j = i; for (; j && before64(x, l.p[j - 1]); j--) l.p[j] = l.p[j - 1]; l.p[j] = x; } }
D2s wild_dedup(D2s l, double near) {
    size_t n = 0;
    for (size_t i = 0; i < l.n; i++) if (!n || !(fabs(l.p[i].c[0] - l.p[n - 1].c[0]) < near && fabs(l.p[i].c[1] - l.p[n - 1].c[1]) < near)) l.p[n++] = l.p[i];
    l.n = n;
    return l;
}
D2s wild_split(Mem *m, D2s runs, double a, double b, double least_) {
    D2s out = {0};
    for (size_t i = 0; i < runs.n; i++) {
        D2 r = runs.p[i], x = d2(r.c[0], least(r.c[1], a)), y = d2(most(r.c[0], b), r.c[1]);
        if (x.c[1] - x.c[0] > least_) PUSH(m, out, x);
        if (y.c[1] - y.c[0] > least_) PUSH(m, out, y);
    }
    return out;
}

/// Triangles over an outline that leave out none of its points: one that lies on a line between two others is dropped by the cutting,
/// and the side wall that still has it no longer meets the face. Moved by next to nothing, none does.
Tris mason_whole(Mem *m, D2s points, Ids holes) {
    Tris flat = mesh_polygon(m, points, holes);
    if (flat.n + 2 >= points.n + 2 * holes.n) return flat;
    double far = 0.;
    for (size_t i = 0; i < points.n; i++) for (int k = 0; k < 2; k++) far = most(far, fabs(points.p[i].c[k]));
    Rolls d = rolls_new(points.n, 0xF1A7);
    D2s moved = {0};
    for (size_t i = 0; i < points.n; i++) { double x = FROM(d, -1e-7, 1e-7), y = FROM(d, -1e-7, 1e-7); PUSH(m, moved, d2(points.p[i].c[0] + far * x, points.p[i].c[1] + far * y)); }
    Tris new = mesh_polygon(m, moved, holes);
    return new.n > flat.n ? new : flat;
}

Works mason_new(Mem *m, uint64_t seed, uint64_t k, uint8_t level, size_t parts) {
    Works w = {.m = m, .d = rolls_new(seed, k), .cut = rolls_new(seed, k ^ 0xC07), .n = parts, .level = level};
    size_t cap[3] = {0, 0, 0};
    w.parts = mem_grow(m, NULL, &cap[0], parts, sizeof *w.parts);
    w.own = mem_grow(m, NULL, &cap[1], parts, sizeof *w.own);
    w.seen = mem_grow(m, NULL, &cap[2], parts, sizeof *w.seen);
    return w;
}
Skin *mason_part(Works *w, size_t part) { if (part >= w->n) give_up("a part that a piece of work has not"); return &w->parts[part]; }

void mason_one(Works *w, size_t part) {
    Skin *k = mason_part(w, part);
    float x = (float)NEXT(w->cut);
    while (w->own[part].n < k->tris.n) PUSH(w->m, w->own[part], x);
    w->own[part].n = k->tris.n;
    if (w->apart > 0.) {
        V3 by;
        for (int c = 0; c < 3; c++) by.c[c] = (float)((NEXT(w->cut) - 0.5) * 2. * w->apart);
        for (size_t i = w->seen[part]; i < k->p.n; i++) for (int c = 0; c < 3; c++) k->p.p[i].c[c] += by.c[c];
        w->seen[part] = k->p.n;
    }
}
static void turned_over(Skin *k, size_t from) {
    for (size_t i = from; i < k->tris.n; i++) {
        Tri *t = &AT(k->tris, i); uint32_t v = t->v[1]; t->v[1] = t->v[2]; t->v[2] = v;
        V2 u = AT(k->uv, i * 3 + 1); AT(k->uv, i * 3 + 1) = AT(k->uv, i * 3 + 2); AT(k->uv, i * 3 + 2) = u;
    }
}
/// Turned right side out, when where it was put is a mirror's; and made one piece.
void mason_settle(Works *w, size_t part, size_t from, D3 about, Map at) {
    D3 o = map_at(at, about), way[3];
    for (int k = 0; k < 3; k++) { D3 p = about; p.c[k] += 1e-4; way[k] = dsub(map_at(at, p), o); }
    if (ddot(dcross(way[0], way[1]), way[2]) < 0.) turned_over(mason_part(w, part), from);
    mason_one(w, part);
}

/// A pane at `y`, from `lo` to `hi` over x and z: one sheet, seen from both sides.
void mason_pane(Works *w, size_t part, D2 lo, D2 hi, double y, Map at) {
    Skin *k = mason_part(w, part);
    const D2 p[4] = {lo, d2(hi.c[0], lo.c[1]), hi, d2(lo.c[0], hi.c[1])};
    uint32_t id[4]; V2 uv[4];
    for (int i = 0; i < 4; i++) { id[i] = skin_point(w->m, k, small(map_at(at, d3(p[i].c[0], y, p[i].c[1])))); uv[i] = uv2((float)p[i].c[0], (float)p[i].c[1]); }
    skin_quad(w->m, k, id, uv);
    mason_one(w, part);
}

/// One face of a block: which way it looks before it is put in its place lays its UVs.
typedef struct { Mem *m; Skin *k; D3 mid; double shift[2]; int grain; Map at; } Facing;
static void face_put(const Facing *f, const D3 *given, int n, bool worn, D3 face) {
    D3 poly[4];
    bool back = ddot(dcross(dsub(given[1], given[0]), dsub(given[2], given[0])), face) < 0.;
    for (int i = 0; i < n; i++) poly[i] = given[back ? n - 1 - i : i];
    int ax = 0;
    for (int a = 1; a < 3; a++) if (!before64(fabs(face.c[a]), fabs(face.c[ax]))) ax = a;
    int u = ax == f->grain ? (ax + 1) % 3 : f->grain, v = 3 - ax - u;
    uint32_t id[4]; V2 uv[4];
    for (int i = 0; i < n; i++) {
        id[i] = skin_point(f->m, f->k, small(map_at(f->at, dadd(poly[i], f->mid))));
        uv[i] = uv2((float)(poly[i].c[u] + f->shift[0]), (float)(poly[i].c[v] + f->shift[1]));
    }
    for (int i = 1; i < n - 1; i++) {
        skin_tri(f->m, f->k, (uint32_t[]){id[0], id[i], id[i + 1]}, (V2[]){uv[0], uv[i], uv[i + 1]});
        if (worn) LAST(f->k->wear) = 1.f;
    }
}
static double sign_of(int i, int a) { return i >> a & 1 ? 1. : -1.; }
/// The point of a corner on the face across `a`.
static D3 on_face(const D3 *corner, const double *off, int i, int a) { D3 o; for (int k = 0; k < 3; k++) o.c[k] = corner[i].c[k] - (k == a ? 0. : sign_of(i, k) * off[i]); return o; }
/// A stone or a board from `lo` to `hi`, put where `at` says.
void mason_block(Works *w, size_t part, D3 lo, D3 hi, const Cut *c, Map at) {
    static const int ROUND[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}}, EDGES[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    D3 h, mid;
    for (int k = 0; k < 3; k++) h.c[k] = (hi.c[k] - lo.c[k]) / 2.;
    if (h.c[0] <= 1e-5 || h.c[1] <= 1e-5 || h.c[2] <= 1e-5) return;
    for (int k = 0; k < 3; k++) mid.c[k] = (hi.c[k] + lo.c[k]) / 2.;
    double small_ = least(least(least(1.7976931348623157e308, h.c[0]), h.c[1]), h.c[2]);
    double bevel = least(c->bevel, small_ * 0.45), rough = least(c->rough, small_ * 0.35) * (w->level > 0 ? 0.5 : 1.);
    Facing f = {.m = w->m, .k = mason_part(w, part), .mid = mid, .grain = c->grain, .at = at};
    f.shift[0] = NEXT(w->cut) * 7.;
    f.shift[1] = NEXT(w->cut) * 7.;
    // Its corners, and how much is off each.
    D3 corner[8]; double off[8];
    for (int i = 0; i < 8; i++) {
        for (int k = 0; k < 3; k++) corner[i].c[k] = (i >> k & 1 ? h.c[k] : -h.c[k]) + FROM(w->cut, -rough, rough);
        off[i] = bevel * FROM(w->cut, 0.7, 1.3);
        if (NEXT(w->cut) < c->knock) off[i] = most(small_ * FROM(w->cut, 0.15, 0.30 + c->knock), bevel);
    }
    double bulge = c->bulge * FROM(w->cut, 0.5, 1.3);
    size_t from = f.k->tris.n;
    if (w->level > 0 || bevel < 1e-5) {
        for (int a = 0; a < 3; a++) for (int s = 0; s < 2; s++) {
            int u = (a + 1) % 3, v = (a + 2) % 3;
            D3 q[4], face = {{0., 0., 0.}};
            for (int i = 0; i < 4; i++) q[i] = corner[s << a | ROUND[i][0] << u | ROUND[i][1] << v];
            face.c[a] = s ? 1. : -1.;
            face_put(&f, q, 4, false, face);
        }
    } else {
        for (int a = 0; a < 3; a++) {
            int u = (a + 1) % 3, v = (a + 2) % 3;
            for (int s = 0; s < 2; s++) {
                D3 q[4], face = {{0., 0., 0.}};
                for (int i = 0; i < 4; i++) q[i] = on_face(corner, off, s << a | ROUND[i][0] << u | ROUND[i][1] << v, a);
                face.c[a] = s ? 1. : -1.;
                if (bulge > 0. && !(c->joined >> a & 1)) {
                    D3 m;
                    for (int k = 0; k < 3; k++) m.c[k] = (q[0].c[k] + q[1].c[k] + q[2].c[k] + q[3].c[k]) / 4.;
                    m.c[a] += face.c[a] * bulge;
                    for (int i = 0; i < 4; i++) face_put(&f, (D3[]){q[i], q[(i + 1) % 4], m}, 3, false, face);
                } else face_put(&f, q, 4, false, face);
            }
            // The four edges that run along it.
            for (int e = 0; e < 4; e++) {
                int i = EDGES[e][0] << u | EDGES[e][1] << v, j = i | 1 << a;
                D3 face = {{0., 0., 0.}};
                face.c[u] = sign_of(i, u) * 1.01;
                face.c[v] = sign_of(i, v);
                face_put(&f, (D3[]){on_face(corner, off, i, u), on_face(corner, off, j, u), on_face(corner, off, j, v), on_face(corner, off, i, v)}, 4, true, face);
            }
        }
        for (int i = 0; i < 8; i++) face_put(&f, (D3[]){on_face(corner, off, i, 0), on_face(corner, off, i, 1), on_face(corner, off, i, 2)}, 3, true, d3(sign_of(i, 0), sign_of(i, 1), sign_of(i, 2) * 1.01));
    }
    mason_settle(w, part, from, mid, at);
}

/// A flat outline with its holes, from `y0` to `y1`: x and z are the outline's.
void mason_slab(Works *w, size_t part, const D2s *loops, size_t n, double y0, double y1, Map at) {
    Mem *m = w->m; D2s points = {0}; Ids holes = {0};
    for (size_t i = 0; i < n; i++) { if (points.n) PUSH(m, holes, (uint32_t)points.n); for (size_t j = 0; j < loops[i].n; j++) PUSH(m, points, loops[i].p[j]); }
    Tris flat = mason_whole(m, points, holes);
    Skin *k = mason_part(w, part);
    size_t from = k->tris.n;
    // All of them go one way round; a sliver alone cannot say which.
    double all = -0.;
    for (size_t i = 0; i < flat.n; i++) {
        D2 a = AT(points, flat.p[i].v[0]), b = AT(points, flat.p[i].v[1]), c = AT(points, flat.p[i].v[2]);
        all += (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]);
    }
    bool ccw = all > 0.;
    for (int side = 0; side < 2; side++) {
        uint32_t first = (uint32_t)k->p.n;
        for (size_t i = 0; i < points.n; i++) skin_point(m, k, small(map_at(at, d3(points.p[i].c[0], side ? y1 : y0, points.p[i].c[1]))));
        for (size_t i = 0; i < flat.n; i++) {
            const uint32_t *t = flat.p[i].v; bool as = ccw == !side; const uint32_t v[3] = {t[0], as ? t[1] : t[2], as ? t[2] : t[1]};
            uint32_t id[3]; V2 uv[3];
            for (int c = 0; c < 3; c++) { D2 p = AT(points, v[c]); id[c] = first + v[c]; uv[c] = uv2((float)p.c[0], (float)p.c[1]); }
            skin_tri(m, k, id, uv);
        }
    }
    for (size_t li = 0; li < n; li++) {
        D2s l = loops[li]; double area = -0., run = 0.;
        for (size_t i = 0; i < l.n; i++) { D2 a = l.p[i], b = l.p[(i + 1) % l.n]; area += a.c[0] * b.c[1] - b.c[0] * a.c[1]; }
        for (size_t i = 0; i < l.n; i++) {
            D2 a = l.p[i], b = l.p[(i + 1) % l.n]; double far = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
            const D3 p[4] = {d3(a.c[0], y0, a.c[1]), d3(b.c[0], y0, b.c[1]), d3(b.c[0], y1, b.c[1]), d3(a.c[0], y1, a.c[1])};
            uint32_t id[4];
            for (int c = 0; c < 4; c++) id[c] = skin_point(m, k, small(map_at(at, p[c])));
            const V2 uv[4] = {uv2((float)run, (float)y0), uv2((float)(run + far), (float)y0), uv2((float)(run + far), (float)y1), uv2((float)run, (float)y1)};
            if ((area > 0.) != (li == 0)) skin_quad(m, k, id, uv);
            else skin_quad(m, k, (uint32_t[]){id[0], id[3], id[2], id[1]}, (V2[]){uv[0], uv[3], uv[2], uv[1]});
            run += far;
        }
    }
    D2 p = points.n ? points.p[0] : d2(0., 0.);
    mason_settle(w, part, from, d3(p.c[0], (y0 + y1) / 2., p.c[1]), at);
}

static D3 middle(const Section *s) { D3 o; for (int c = 0; c < 3; c++) { double x = -0.; for (int i = 0; i < 4; i++) x += s->p[i].c[c]; o.c[c] = x / 4.; } return o; }
/// A strap: a four-cornered section led along a line of them, closed at both ends.
void mason_strap(Works *w, size_t part, Sections at, Reals u) {
    Mem *m = w->m; V3Rows rings = {0}; Floats us = {0}, vs = {0};
    for (size_t i = 0; i < at.n; i++) { V3s r = v3s_of(m, 4); for (int j = 0; j < 4; j++) r.p[j] = small(at.p[i].p[j]); PUSH(m, rings, r); }
    PUSH(m, vs, 0.f);
    const Section *a = &AT(at, 0);
    for (int i = 0; i < 4; i++) PUSH(m, vs, vs.p[i] + (float)dlen(dsub(a->p[(i + 1) % 4], a->p[i])));
    for (size_t i = 0; i < u.n; i++) PUSH(m, us, (float)u.p[i]);
    Skin *k = mason_part(w, part);
    size_t from = k->tris.n;
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    D2s flat = D2S(d2(0., 0.), d2(0.01, 0.), d2(0.01, 0.01), d2(0., 0.01));
    skin_cap(m, k, AT(rings, 0), flat, false);
    skin_cap(m, k, LAST(rings), flat, true);
    // Whichever way round it was drawn, it is right side out.
    double turn = ddot(dcross(dsub(a->p[1], a->p[0]), dsub(a->p[2], a->p[0])), dsub(middle(&AT(at, 1)), middle(a)));
    if (turn > 0.) turned_over(k, from);
    mason_one(w, part);
}

/// A profile turned round z: `seg` sides, each row's points put out by `out(angle, row)` times.
void mason_turned(Works *w, size_t part, D2s prof, size_t seg, Swell out, Map at) {
    Mem *m = w->m; V3Rows rings = {0}; Floats us = {0}, vs = {0}; double wide_ = 0.;
    seg = upper_n(seg >> w->level, 6);
    for (size_t i = 0; i < prof.n; i++) {
        double r = prof.p[i].c[0], z = prof.p[i].c[1]; bool tip = r < 1e-6; V3s ring = v3s_of(m, tip ? 1 : seg);
        if (tip) ring.p[0] = small(map_at(at, d3(0., 0., z)));
        else for (size_t j = 0; j < seg; j++) { double a = -TAU64 * (double)j / (double)seg, q = r * (out.f ? out.f(out.of, a, i) : 1.); ring.p[j] = small(map_at(at, d3(q * cos(a), q * sin(a), z))); }
        PUSH(m, rings, ring);
        wide_ = most(wide_, r);
        PUSH(m, us, i ? LAST(us) + (float)hypot(prof.p[i].c[0] - prof.p[i - 1].c[0], prof.p[i].c[1] - prof.p[i - 1].c[1]) : 0.f);
    }
    for (size_t j = 0; j <= seg; j++) PUSH(m, vs, (float)(TAU64 * wide_ * (double)j / (double)seg));
    Skin *k = mason_part(w, part);
    size_t from = k->tris.n;
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    mason_settle(w, part, from, d3(wide_ * 0.1, 0., AT(prof, 0).c[1]), at);
}

Mesh mason_lent(Works *w, size_t part) {
    Skin *k = mason_part(w, part), was = *k; Floats own = w->own[part]; bool any = false; Mem *m = w->m;
    *k = (Skin){0};
    w->own[part] = (Floats){0};
    while (own.n < was.tris.n) PUSH(m, own, 0.5f);
    own.n = was.tris.n;
    // The number of a piece goes with its faces, which `skin_mesh` welds.
    Mesh o = mesh_of_tris(m, was.p, was.tris);
    set_v2(m, &o, "uv", BY_CORNER, was.uv);
    set_f32(m, &o, "wear", BY_FACE, was.wear);
    for (size_t i = 0; i < was.softs.n; i++) any |= was.softs.p[i] != 0.f;
    if (any) set_f32(m, &o, "soft", BY_FACE, was.softs);
    set_f32(m, &o, "phase", BY_FACE, own);
    return mesh_weld(m, &o, 1e-7f, 1);
}
