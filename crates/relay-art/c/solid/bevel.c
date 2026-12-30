// A rounded strip taken off every sharp outward edge, by cutting: for each run of such edges a bar whose section is what lies between
// the corner and an arc that meets both faces. And a mesh broken in pieces. From src/solid.rs.
#include "solid/in.h"

/// A sharp outward edge, along the way its first face runs it. `d`: into each face, across the edge.
typedef struct { uint32_t v[2]; V3 n[2], d[2], along; } Edge2;
LIST(Edge2, Edges2);
typedef struct { uint32_t edge, end; } End;
LIST(End, Ends);
typedef struct { Edges2 all; Ids start; Ends at; const Mesh *t; float half; uint32_t seg; } Work;

/// The edge a run goes on with past end `k` of edge `i`, where two sharp edges meet nearly straight; UINT32_MAX: none.
static uint32_t next(const Work *w, uint32_t i, uint32_t k) {
    uint32_t v = AT(w->all, i).v[k], from = AT(w->start, v), to = AT(w->start, v + 1);
    for (uint32_t x = from; x < to; x++) {
        End e = AT(w->at, x);
        if (e.edge == i) continue;
        return to - from == 2 && e.end == 1 - k && dot(AT(w->all, i).along, AT(w->all, e.edge).along) > 0.5f ? e.edge : UINT32_MAX;
    }
    return UINT32_MAX;
}

/// The section at one edge, from a point on it: `seg` + 4 points.
static void section(Mem *mem, const Work *w, uint32_t i, V3 o, V3s *q) {
    const Edge2 *s = &AT(w->all, i);
    float wide_ = acosf(withinf(dot(s->d[0], s->d[1]), -1.f, 1.f));
    // An arc that touches both faces `half` from the edge.
    float r = w->half * tanf(wide_ / 2.f);
    V3 mid = unit(add(s->d[0], s->d[1])), c = add(o, mul(mid, w->half / cosf(wide_ / 2.f)));
    V3 a = add(o, mul(s->d[0], w->half)), b = add(o, mul(s->d[1], w->half));
    V3 ra = mul(sub(a, c), 1.f / r), rb = mul(sub(b, c), 1.f / r);
    float turn = acosf(withinf(dot(ra, rb), -1.f, 1.f));
    q->n = 0;
    for (uint32_t k = 0; k <= w->seg; k++) {
        float x = (float)k / (float)w->seg;
        if (turn < 1e-3f) { PUSH(mem, *q, lerp(a, b, x)); continue; }
        float l = sinf((1.f - x) * turn) / sinf(turn), h = sinf(x * turn) / sinf(turn);
        PUSH(mem, *q, add(c, mul(add(mul(ra, l), mul(rb, h)), r)));
    }
    float off = w->half * 0.05f + 1e-5f;
    PUSH(mem, *q, add(b, mul(s->n[1], off)));
    PUSH(mem, *q, add(o, mul(unit(add(s->n[0], s->n[1])), off * 1.5f)));
    PUSH(mem, *q, add(a, mul(s->n[0], off)));
}
static void slid(Mem *mem, const Work *w, uint32_t i, V3 o, V3 mitre, V3s *q) {
    V3 a = AT(w->all, i).along;
    section(mem, w, i, o, q);
    for (size_t k = 0; k < q->n; k++) { V3 x = AT(*q, k); AT(*q, k) = add(x, mul(a, dot(sub(o, x), mitre) / dot(a, mitre))); }
}

/// Rings of `k` points each skinned into a closed bar, worn all over.
static Mesh bar(Mem *mem, V3s at, uint32_t k, bool round) {
    Mem own;
    mem_open(&own);
    uint32_t n = (uint32_t)(at.n / k);
    Ids from = {0}, corners = {0};
    PUSH(&own, from, 0);
    for (uint32_t i = 0; i < (round ? n : n - 1); i++) {
        uint32_t j = (i + 1) % n;
        for (uint32_t a = 0; a < k; a++) {
            uint32_t b = (a + 1) % k, q[4] = {i * k + a, i * k + b, j * k + b, j * k + a};
            for (int c = 0; c < 4; c++) PUSH(&own, corners, q[c]);
            PUSH(&own, from, (uint32_t)corners.n);
        }
    }
    if (!round) {
        for (uint32_t a = k; a-- > 0;) PUSH(&own, corners, a);
        PUSH(&own, from, (uint32_t)corners.n);
        for (uint32_t a = 0; a < k; a++) PUSH(&own, corners, (n - 1) * k + a);
        PUSH(&own, from, (uint32_t)corners.n);
    }
    Mesh raw = mesh_of_faces(&own, at, from, corners), m = mesh_triangulate(mem, &raw);
    V3 c = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < at.n; i++) c = add(c, at.p[i]);
    c = mul(c, 1.f / (float)(k * n));
    float v = -0.f;
    for (size_t f = 0; f < faces_of(&m); f++) v += dot(sub(corner_at(&m, f * 3), c), face_way(&m, f));
    if (v < 0.f) mesh_flip(mem, &m);
    Floats wear = {0};
    SIZED(&own, wear, faces_of(&m));
    FILL(wear, 1.f);
    set_f32(mem, &m, "wear", BY_FACE, wear);
    mem_close(&own);
    return m;
}

static bool in_box(const ShapeBevel *b, V3 v) {
    if (!b->boxed) return true;
    for (int k = 0; k < 3; k++) if (!((double)v.c[k] >= b->lo.c[k] - 1e-6 && (double)v.c[k] <= b->hi.c[k] + 1e-6)) return false;
    return true;
}

static void sharp_edges(Mem *mem, Work *w, const ShapeBevel *b, unsigned threads) {
    const Mesh *t = w->t;
    EdgeMap e = edges_of(mem, t, threads);
    float least_ = cosf((float)turned_deg64(b->sharp));
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, t, i) != EDGE_WHOLE) continue;
        Edge2 s;
        uint32_t c[2] = {AT(e.corners, AT(e.start, i)), AT(e.corners, AT(e.start, i) + 1)};
        V3 raw[2];
        for (int k = 0; k < 2; k++) { raw[k] = face_way(t, AT(e.corner_face, c[k])); s.n[k] = unit(raw[k]); s.v[k] = AT(t->corners, c[k]); }
        if (dot(s.n[0], s.n[1]) > least_ || len(raw[0]) < 1e-12f || len(raw[1]) < 1e-12f) continue;
        s.along = unit(sub(AT(t->at, s.v[1]), AT(t->at, s.v[0])));
        s.d[0] = unit(cross(s.n[0], s.along));
        s.d[1] = unit(cross(s.along, s.n[1]));
        // Outward: the second face falls away from the first.
        if (dot(s.d[1], s.n[0]) < -1e-4f && in_box(b, AT(t->at, s.v[0])) && in_box(b, AT(t->at, s.v[1]))) PUSH(mem, w->all, s);
    }
    // The ends at each point.
    w->start = zeroes_u32(mem, t->at.n + 1);
    for (size_t i = 0; i < w->all.n; i++) for (int k = 0; k < 2; k++) AT(w->start, w->all.p[i].v[k] + 1)++;
    for (size_t v = 0; v < t->at.n; v++) AT(w->start, v + 1) += AT(w->start, v);
    Ids put = {0};
    SIZED(mem, put, w->start.n);
    copy(put.p, w->start.p, put.n * sizeof *put.p);
    SIZED(mem, w->at, w->all.n * 2);
    for (size_t i = 0; i < w->all.n; i++) for (uint32_t k = 0; k < 2; k++) AT(w->at, AT(put, w->all.p[i].v[k])++) = (End){(uint32_t)i, k};
}

static bool solid_at(const Bvh *tree, const Mesh *t, V3 q) {
    V3 way = unit(v3(0.31f, 0.17f, 0.93f));
    Hit h;
    return bvh_ray(tree, q, way, 1e6f, &h) && dot(unit(face_way(t, h.tri)), way) > 0.f;
}

/// The bar of one run of edges.
static Mesh bar_of(Mem *mem, Mem *own, const Work *w, const Bvh *tree, Ids run, bool round) {
    size_t n = run.n;
    V3s rings = {0}, q = {0}, r = {0};
    for (size_t k = 0; k < (round ? n : n + 1); k++) {
        bool before = k > 0 || round, after = k < n;
        uint32_t i = before ? AT(run, k ? k - 1 : n - 1) : 0, j = after ? AT(run, k) : 0;
        if (before && after) {
            V3 o = AT(w->t->at, AT(w->all, j).v[0]), mitre = unit(add(AT(w->all, i).along, AT(w->all, j).along));
            slid(own, w, i, o, mitre, &q);
            slid(own, w, j, o, mitre, &r);
            for (size_t x = 0; x < q.n; x++) PUSH(own, rings, lerp(AT(q, x), AT(r, x), 0.5f));
            continue;
        }
        // An end: on past the corner, unless there is solid there.
        uint32_t e = before ? i : j;
        const Edge2 *s = &AT(w->all, e);
        V3 o = AT(w->t->at, s->v[before ? 1 : 0]), out = mul(s->along, before ? 1.f : -1.f);
        V3 probe = add(add(o, mul(out, w->half * 0.05f)), mul(unit(add(s->d[0], s->d[1])), w->half * 0.05f));
        float past = solid_at(tree, w->t, probe) ? 0.f : w->half * 1.5f;
        section(own, w, e, add(o, mul(out, past)), &q);
        for (size_t x = 0; x < q.n; x++) PUSH(own, rings, AT(q, x));
    }
    return bar(mem, rings, w->seg + 4, round);
}

Why solid_bevel(Mem *mem, const Mesh *m, const ShapeBevel *b, unsigned threads, Mesh *out) {
    if (b->seg > 1 << 16) return "a bevel in more steps than can be made";
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Mesh t = solid_plain(&own, m, threads);
    Work w = {.t = &t, .half = (float)b->r, .seg = b->seg};
    sharp_edges(&own, &w, b, threads);
    if (!w.all.n) bad = solid_why(mem, "bevel() found no outward edge sharper than %s degrees%s", solid_real(mem, b->sharp), b->boxed ? " in that box" : "");
    else {
        Bvh tree = solid_tree(&own, &t, threads);
        Flags used = flags(&own, w.all.n);
        Meshes bars = {0};
        for (uint32_t start = 0; start < w.all.n; start++) {
            if (AT(used, start)) continue;
            uint32_t first = start, j;
            while ((j = next(&w, first, 0)) != UINT32_MAX && j != start) first = j;
            bool round = j != UINT32_MAX;
            Ids run = {0};
            PUSH(&own, run, first);
            AT(used, first) = 1;
            while ((j = next(&w, AT(run, run.n - 1), 1)) != UINT32_MAX && !AT(used, j)) { AT(used, j) = 1; PUSH(&own, run, j); }
            Mesh made = bar_of(&own, &own, &w, &tree, run, round);
            PUSH(&own, bars, made);
        }
        Shop *shop = shop_open(&own, threads);
        Body body, tool, left;
        Bodies cutters = {0};
        bad = shop_body(shop, &t, false, "the solid", &body);
        for (size_t i = 0; i < bars.n && !bad; i++) { Body c; bad = shop_body(shop, &AT(bars, i), false, "a bevel", &c); if (!bad) PUSH(&own, cutters, c); }
        if (!bad) {
            tool = shop_mix_all(shop, cutters.p, cutters.n, BODY_JOIN);
            left = shop_mix(shop, body, tool, BODY_CUT);
            bad = shop_empty(shop, left) ? solid_why(mem, "a bevel of %s m takes the whole thing away; use a smaller one", solid_real(mem, b->r)) : shop_mesh(shop, mem, left, out);
        }
        if (bad) bad = solid_why(mem, "%s", bad); else solid_unslivered(mem, out, threads);
        shop_close(shop);
    }
    mem_close(&own);
    return bad;
}

// ---- broken pieces
typedef struct { Body body; uint32_t part; float rand; } Whole;
LIST(Whole, Wholes);
typedef struct { Mesh m; V3 at; bool is; } Piece;
LIST(Piece, Pieces);
typedef struct { Mem *mem; Shop *shop; Wholes of; V3s seeds, tilt; V3 stretch; uint32_t slot; Pieces out; } Breaking;

static double drawn(uint64_t *state) { *state += 0x9E3779B97F4A7C15u; return (double)(stirred(*state) >> 11) / 9007199254740992.; }

/// Lays the UVs of the faces in `slot` by the way each faces, in metres.
static void broken_uv(Mesh *m, Ids mats, uint32_t slot) {
    V2s *uv = v2s(m, "uv");
    if (!uv) give_up("a piece without its picture");
    for (size_t f = 0; f < mats.n; f++) {
        if (AT(mats, f) != slot) continue;
        size_t s = solid_side(unit(face_way(m, f))), a = s == 0 ? 1 : 0, b = s == 2 ? 1 : 2;
        for (size_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) { V3 p = corner_at(m, c); AT(*uv, c) = (V2){{p.c[a], p.c[b]}}; }
    }
}

/// A piece without its closed shells that face inward: hollows that a break left shut in it, and the thin leavings of parts that ran through
/// each other. Nobody sees either.
static Mesh outward(Mem *m, const Mesh *was) {
    const size_t n = was->at.n, faces = faces_of(was);
    Ids up = {0};
    Reals holds = {0};
    Flags keep = {0};
    SIZED(m, up, n); SIZED(m, holds, n);
    FILL(holds, 0.);
    for (size_t v = 0; v < n; v++) up.p[v] = (uint32_t)v;
    #define TOP(v) ({ uint32_t t_ = (v); while (AT(up, t_) != t_) { uint32_t o_ = AT(up, AT(up, t_)); AT(up, t_) = o_; t_ = o_; } t_; })
    for (size_t f = 0; f < faces; f++) for (uint32_t c = AT(was->from, f) + 1; c < AT(was->from, f + 1); c++) {
        const uint32_t a = TOP(AT(was->corners, AT(was->from, f))), b = TOP(AT(was->corners, c));
        if (a != b) AT(up, a < b ? b : a) = a < b ? a : b;
    }
    if (!n) return *was;
    const V3 o = AT(was->at, 0);
    for (size_t f = 0; f < faces; f++) {
        const uint32_t from = AT(was->from, f);
        const V3 a = sub(AT(was->at, AT(was->corners, from)), o);
        for (uint32_t c = from + 1; c + 1 < AT(was->from, f + 1); c++) AT(holds, TOP(AT(was->corners, from))) += (double)dot(a, cross(sub(AT(was->at, AT(was->corners, c)), o), sub(AT(was->at, AT(was->corners, c + 1)), o)));
    }
    bool any = false;
    for (size_t f = 0; f < faces; f++) { const bool in = AT(holds, TOP(AT(was->corners, AT(was->from, f)))) < 0.; any = any || in; PUSH(m, keep, !in); }
    #undef TOP
    return any ? mesh_keep(m, was, keep) : *was;
}

void solid_piece_said(Mem *mem, Mesh *m, uint32_t part_, float rand_, uint32_t slot) {
    const size_t faces = faces_of(m);
    Ids mat = {0}, part = {0};
    Floats rand = {0};
    const Floats *inner = f32s(m, "inner");
    if (!inner) give_up("a body whose faces say not where they come from");       // shop_mesh tells it always
    SIZED(mem, mat, faces); SIZED(mem, part, faces); SIZED(mem, rand, faces);
    for (size_t f = 0; f < faces; f++) { float x = AT(*inner, f); mat.p[f] = x > 0.5f ? slot : u32_of((double)-x); }
    FILL(part, part_);
    FILL(rand, rand_);
    broken_uv(m, mat, slot);
    set_u32(mem, m, "mat", BY_FACE, mat);
    set_u32(mem, m, "part", BY_FACE, part);
    set_f32(mem, m, "rand", BY_FACE, rand);
}
static void break_off(void *of, size_t from, size_t to) {
    Breaking *w = of;
    size_t n = w->seeds.n;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        Mesh out = {0};
        for (size_t k = 0; k < w->of.n; k++) {
            const Whole *whole_ = &AT(w->of, k);
            Body b = whole_->body;
            for (size_t j = 0; j < n; j++) {
                if (i == j || shop_empty(w->shop, b)) continue;
                V3 s = AT(w->seeds, i), t = AT(w->seeds, j), d;
                // Nearest in a space squeezed along the grain, so pieces come out long.
                for (int c = 0; c < 3; c++) d.c[c] = (t.c[c] - s.c[c]) * w->stretch.c[c] * w->stretch.c[c];
                // The two sides of one break share its tilt.
                V3 lean = AT(w->tilt, (i < j ? i : j) * n + (i < j ? j : i)), q = unit(d);
                q = unit(add(q, i < j ? lean : mul(lean, -1.f)));
                float o = dot(q, lerp(s, t, 0.5f));
                Body was = b;
                b = shop_trim(w->shop, b, d3((double)-q.c[0], (double)-q.c[1], (double)-q.c[2]), (double)-o);
                if (was.i != whole_->body.i) shop_drop(w->shop, was);
            }
            Mesh m;
            bool none = shop_empty(w->shop, b) || shop_volume(w->shop, b) < 1e-12 || shop_mesh(w->shop, &own, b, &m);
            if (b.i != whole_->body.i) shop_drop(w->shop, b);
            if (none) continue;
            m = outward(&own, &m);
            if (!faces_of(&m)) continue;
            solid_piece_said(&own, &m, whole_->part, whole_->rand, w->slot);
            mesh_add(&own, &out, &m);
        }
        Box3 box;
        if (faces_of(&out) && mesh_box(&out, &box)) {
            V3 c = lerp(box.lo, box.hi, 0.5f);
            Xf by = xf_move(d3((double)-c.c[0], (double)-c.c[1], (double)-c.c[2]));
            mesh_move(&own, &out, &by);
            Mesh kept = mesh_copy(w->mem, &out);
            AT(w->out, i) = (Piece){kept, c, true};
        }
        mem_close(&own);
    }
}

Why solid_shatter(Mem *mem, const Mesh *const *parts, size_t many, size_t n, uint64_t seed, D3 along, const D3 *hit, uint32_t slot, unsigned threads, Meshes *out, V3s *middles) {
    if (n > 4096) return "shatter() into more pieces than can be made";
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    Shop *shop = NULL;
    uint64_t state = seed ^ 0x5851F42D4C957F2Du;
    Mesh all = solid_joined(&own, parts, many);
    Box3 box;
    Breaking w = {.mem = mem, .slot = slot};
    if (!mesh_box(&all, &box)) bad = "nothing to break";
    else {
        Mesh tris = mesh_triangulate(&own, &all);
        Bvh tree = solid_tree(&own, &tris, threads);
        V3 up = unit(v3(0.23f, 0.11f, 0.96f));
        // From where it was hit rings of pieces go out, each longer than the one within; in a pane round the way through it, in a block every way.
        const V3 size = sub(box.hi, box.lo), mid = hit ? v3((float)hit->c[0], (float)hit->c[1], (float)hit->c[2]) : v3(0.f, 0.f, 0.f);
        const int thin = size.c[0] < size.c[1] && size.c[0] < size.c[2] ? 0 : size.c[1] < size.c[2] ? 1 : 2, u = (thin + 1) % 3, v = (thin + 2) % 3;
        const float room = len(size);
        const size_t sides = (size_t)withinf(roundf(sqrtf((float)n) * 1.5f), 5.f, 14.f);
        for (size_t i = 0; hit && i < n * 40 && w.seeds.n < n; i++) {
            const float ring = (float)(i / sides), turn = ((float)(i % sides) + (float)drawn(&state) * .7f + .5f * (float)(i / sides % 2)) / (float)sides * 6.2831853f;
            const float r = room * .035f * powf(1.55f, ring) * (.8f + .4f * (float)drawn(&state)), deep = (float)drawn(&state);
            if (r > room) break;
            V3 p = mid;
            p.c[u] += r * cosf(turn); p.c[v] += r * sinf(turn); p.c[thin] = size.c[thin] < .25f * leastf(size.c[u], size.c[v]) ? box.lo.c[thin] + size.c[thin] * deep : mid.c[thin] + r * (deep * 2.f - 1.f);
            Hit h;
            if (!bvh_ray(&tree, p, up, 1e6f, &h)) continue;
            const Tri3 *t = &AT(tree.tris, h.tri);
            if (dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), up) > 0.f) PUSH(&own, w.seeds, p);
        }
        for (size_t i = 0; i < n * 400 && w.seeds.n < n; i++) {
            V3 p;
            for (int k = 0; k < 3; k++) { float x = (float)drawn(&state); p.c[k] = box.lo.c[k] + (box.hi.c[k] - box.lo.c[k]) * x; }
            Hit h;
            if (!bvh_ray(&tree, p, up, 1e6f, &h)) continue;
            const Tri3 *t = &AT(tree.tris, h.tri);
            if (dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), up) > 0.f) PUSH(&own, w.seeds, p);
        }
        if (w.seeds.n < 2) bad = "shatter() found no inside to break: the asset should be closed and thicker than a sheet";
    }
    if (!bad) {
        for (int k = 0; k < 3; k++) w.stretch.c[k] = 1.f / (float)most(along.c[k], 1e-3);
        for (size_t i = 0; i < w.seeds.n * w.seeds.n; i++) {
            V3 t;
            for (int k = 0; k < 3; k++) { double a = drawn(&state), b = drawn(&state); a += b; b = drawn(&state); t.c[k] = (float)(a + b - 1.5) * (hit ? 0.03f : 0.2f); }
            PUSH(&own, w.tilt, t);
        }
        shop = shop_open(&own, threads);
        w.shop = shop;
        for (size_t k = 0; k < many && !bad; k++) {
            // Each face takes its own material through the breaks as `inner`, at or under 0; a break's is 1.
            Mesh part = mesh_copy(&own, parts[k]);
            const Ids *mat = u32s(&part, "mat"), *who = u32s(&part, "part");
            const Floats *rand = f32s(&part, "rand");
            Floats inner = {0};
            for (size_t f = 0; f < faces_of(&part); f++) PUSH(&own, inner, mat ? -(float)AT(*mat, f) : 0.f);
            Whole one = {.part = who && who->n ? AT(*who, 0) : 0, .rand = rand && rand->n ? AT(*rand, 0) : 0.f};
            set_f32(&own, &part, "inner", BY_FACE, inner);
            bad = shop_body(shop, &part, false, "a part", &one.body);
            if (!bad) PUSH(&own, w.of, one);
        }
        if (bad) bad = solid_why(mem, "%s", bad);
    }
    if (!bad) {
        SIZED(&own, w.out, w.seeds.n);
        memset(w.out.p, 0, w.out.n * sizeof *w.out.p);
        share(w.seeds.n, 1, threads, break_off, &w);
        for (size_t i = 0; i < w.out.n; i++) if (w.out.p[i].is) { PUSH(mem, *out, w.out.p[i].m); PUSH(mem, *middles, w.out.p[i].at); }
    }
    if (shop) shop_close(shop);
    mem_close(&own);
    return bad;
}
