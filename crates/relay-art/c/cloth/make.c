// The mesh of a cloth that lies: thinned, given two sides and a hem, a cord along one of its lines, and marked where a body wears it. The
// second half of src/cloth/mod.rs in C.
#include "cloth/make.h"

void cloth_by_face(Mem *m, Mesh *o, const char *name, Floats v) { Data d = {.kind = OF_F32, .f32 = v}; (void)mesh_set(m, o, name, BY_FACE, &d); }
void cloth_all_faces(Mem *m, Mesh *o, const char *name, float x) { Floats v = {0}; SIZED(m, v, faces_of(o)); FILL(v, x); cloth_by_face(m, o, name, v); }
void cloth_on_it(Mem *m, Mesh *o, uint32_t x) { Ids v = {0}; SIZED(m, v, faces_of(o)); FILL(v, x); Data d = {.kind = OF_U32, .u32 = v}; (void)mesh_set(m, o, "worn", BY_FACE, &d); }
void cloth_uv(Mem *m, Mesh *o, V2s uv) { Data d = {.kind = OF_V2, .v2 = uv}; (void)mesh_set(m, o, "uv", BY_CORNER, &d); }
void cloth_joined(Mem *m, Mesh *to, const Mesh *more) { if (to->at.n || faces_of(to)) mesh_add(m, to, more); else *to = mesh_copy(m, more); }
static void only(Mesh *o, const char *a, const char *b, const char *c) {
    size_t n = 0;
    for (size_t i = 0; i < o->layers.n; i++) { Layer l = AT(o->layers, i); if (named(l.name, a) || (b && named(l.name, b)) || (c && named(l.name, c))) AT(o->layers, n++) = l; }
    o->layers.n = n;
}
static Tri tri_of(const Mesh *m, size_t f) { const uint32_t *c = SPAN(m->corners, f * 3, 3); return (Tri){{c[0], c[1], c[2]}}; }
static float half_of(float t, Floats border, size_t v) { return t * 0.5f * (1.f + 0.8f * (v < border.n ? AT(border, v) : 0.f)); }

// ------------------------------------------------------------------ the one sheet it is made from

static Mesh whole_of(Mem *m, const ClothPattern *p) {
    V3s at = {0};
    V2s uv = {0};
    for (size_t i = 0; i < p->at.n; i++) PUSH(m, at, thin3(AT(p->at, i)));
    for (size_t t = 0; t < p->flat.n; t++) for (int c = 0; c < 3; c++) { D2 q = AT(p->flat, t).p[c]; PUSH(m, uv, ((V2){{(float)q.c[0], (float)q.c[1]}})); }
    Mesh o = mesh_of_tris(m, at, p->tris);
    cloth_uv(m, &o, uv);
    return o;
}
static V2 mid2(V2 a, V2 b) { return (V2){{(a.c[0] + b.c[0]) / 2.f, (a.c[1] + b.c[1]) / 2.f}}; }

typedef struct { V3 at[2]; size_t n; } Beside;
LIST(Beside, Besides);
/// Each triangle cut in four and its points moved onto the smooth surface they are near (Loop's rule), its border onto the smooth line that
/// runs round it, but for the corners of that.
static Mesh rounded(Mem *mem, const Mesh *m, unsigned threads) {
    EdgeMap e = edges_of(mem, m, threads);
    size_t n = m->at.n, many = e.ends.n;
    Flags open = {0};
    for (size_t i = 0; i < many; i++) PUSH(mem, open, edge_kind(&e, m, i) != EDGE_WHOLE);
    V3s sum = {0}, to = {0};
    Ids count = {0};
    Besides round = {0};
    ZEROED(mem, sum, n);
    ZEROED(mem, count, n);
    ZEROED(mem, round, n);
    for (size_t i = 0; i < many; i++) for (int k = 0; k < 2; k++) {
        uint32_t a = AT(e.ends, i).v[k];
        V3 b = AT(m->at, AT(e.ends, i).v[1 - k]);
        AT(sum, a) = add(AT(sum, a), b);
        AT(count, a)++;
        if (AT(open, i)) { Beside *r = &AT(round, a); if (r->n < 2) r->at[r->n] = b; r->n++; }
    }
    for (size_t v = 0; v < n; v++) {
        V3 p = AT(m->at, v);
        Beside r = AT(round, v);
        uint32_t c = AT(count, v);
        if (!r.n && c >= 3) {
            float k = (float)c, b = c == 3 ? 3.f / 16.f : 3.f / (8.f * k);
            p = add(mul(p, 1.f - b * k), mul(AT(sum, v), b));
        } else if (r.n == 2 && dot(unit(sub(p, r.at[0])), unit(sub(r.at[1], p))) > 0.5f) p = add(mul(p, 0.75f), mul(add(r.at[0], r.at[1]), 0.125f));
        PUSH(mem, to, p);
    }
    for (size_t i = 0; i < many; i++) {
        V3 a = AT(m->at, AT(e.ends, i).v[0]), b = AT(m->at, AT(e.ends, i).v[1]), across = v3(0.f, 0.f, 0.f);
        if (AT(open, i)) { PUSH(mem, to, lerp(a, b, 0.5f)); continue; }
        for (size_t k = AT(e.start, i); k < AT(e.start, i + 1); k++) { size_t c = AT(e.corners, k); across = add(across, AT(m->at, AT(m->corners, c / 3 * 3 + (c + 2) % 3))); }
        PUSH(mem, to, add(mul(add(a, b), 0.375f), mul(across, 0.125f)));
    }
    Tris tris = {0};
    V2s flat = {0};
    V2s uv = uv_of(m);
    for (size_t f = 0; f < faces_of(m); f++) {
        Tri v = tri_of(m, f), mid;
        for (size_t k = 0; k < 3; k++) mid.v[k] = (uint32_t)n + AT(e.corner_edge, f * 3 + k);
        V2 u[3] = {AT(uv, f * 3), AT(uv, f * 3 + 1), AT(uv, f * 3 + 2)}, h[3] = {mid2(u[0], u[1]), mid2(u[1], u[2]), mid2(u[2], u[0])};
        const Tri four[4] = {{{v.v[0], mid.v[0], mid.v[2]}}, {{mid.v[0], v.v[1], mid.v[1]}}, {{mid.v[2], mid.v[1], v.v[2]}}, mid};
        const V2 on[12] = {u[0], h[0], h[2], h[0], u[1], h[1], h[2], h[1], u[2], h[0], h[1], h[2]};
        for (int k = 0; k < 4; k++) PUSH(mem, tris, four[k]);
        for (int k = 0; k < 12; k++) PUSH(mem, flat, on[k]);
    }
    Mesh o = mesh_of_tris(mem, to, tris);
    cloth_uv(mem, &o, flat);
    return o;
}

typedef struct { uint32_t by[2]; size_t n; } NextTo;
LIST(NextTo, NextTos);
/// The next one along a border past `v`, coming from `from`, but past a corner.
static bool next_on(const Mesh *m, const NextTos *round, uint32_t v, uint32_t from, V3 *out) {
    NextTo r = AT(*round, v);
    if (r.n != 2) return false;
    *out = AT(m->at, r.by[r.by[0] == from]);
    return dot(unit(sub(AT(m->at, v), AT(m->at, from))), unit(sub(*out, AT(m->at, v)))) > 0.6f;
}
/// The long sides of a thinned sheet's border cut in two and brought onto the round line that goes through its points: a cuff is looked at
/// from near, and its corners show there before any others.
static Mesh rims(Mem *mem, const Mesh *m, Floats *border, float long_, unsigned threads) {
    EdgeMap e = edges_of(mem, m, threads);
    NextTos round = {0};
    ZEROED(mem, round, m->at.n);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, m, i) == EDGE_OPEN) for (int k = 0; k < 2; k++) {
        NextTo *r = &AT(round, AT(e.ends, i).v[k]);
        if (r->n < 2) r->by[r->n] = AT(e.ends, i).v[1 - k];
        r->n++;
    }
    V3s to = COPY_OF(mem, m->at);
    Floats edge = COPY_OF(mem, *border);
    Ids mid = {0};
    SIZED(mem, mid, e.ends.n);
    FILL(mid, NOT_ONE);
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, m, i) != EDGE_OPEN) continue;
        uint32_t a = AT(e.ends, i).v[0], b = AT(e.ends, i).v[1];
        V3 p = AT(m->at, a), q = AT(m->at, b), s, t, one;
        if (len(sub(p, q)) < long_) continue;
        bool before = next_on(m, &round, a, b, &s), after = next_on(m, &round, b, a, &t);
        if (before && after) one = sub(mul(add(p, q), 9.f / 16.f), mul(add(s, t), 1.f / 16.f));
        else if (before) one = sub(add(mul(p, 0.75f), mul(q, 0.375f)), mul(s, 0.125f));
        else if (after) one = sub(add(mul(q, 0.75f), mul(p, 0.375f)), mul(t, 0.125f));
        else one = lerp(p, q, 0.5f);
        AT(mid, i) = (uint32_t)to.n;
        PUSH(mem, to, one);
        if (border->n) PUSH(mem, edge, leastf(AT(*border, a), AT(*border, b)));
    }
    V2s uv = uv_of(m);
    Tris tris = {0};
    V2s flat = {0};
    for (size_t f = 0; f < faces_of(m); f++) {
        // Its corners and the new points on its sides, in order round it: cut into a fan from a new one.
        Tri v = tri_of(m, f);
        uint32_t ring[6];
        V2 at[6];
        size_t n = 0, first = 0;
        bool any = false;
        for (size_t k = 0; k < 3; k++) {
            V2 u = AT(uv, f * 3 + k), w = AT(uv, f * 3 + (k + 1) % 3);
            uint32_t new_ = AT(mid, AT(e.corner_edge, f * 3 + k));
            ring[n] = v.v[k];
            at[n++] = u;
            if (new_ == NOT_ONE) continue;
            if (!any) first = n;
            any = true;
            ring[n] = new_;
            at[n++] = mid2(u, w);
        }
        for (size_t i = 1; i + 1 < n; i++) {
            size_t c[3] = {first, (first + i) % n, (first + i + 1) % n};
            PUSH(mem, tris, ((Tri){{ring[c[0]], ring[c[1]], ring[c[2]]}}));
            for (int k = 0; k < 3; k++) PUSH(mem, flat, at[c[k]]);
        }
    }
    Mesh o = mesh_of_tris(mem, to, tris);
    cloth_uv(mem, &o, flat);
    *border = edge;
    return o;
}
/// 1 for each point no further in from the border than `hem`, along the cloth; 0 for the others.
static Floats from_border(Mem *mem, const Mesh *m, float hem, unsigned threads) {
    EdgeMap e = edges_of(mem, m, threads);
    Floats far = {0}, l = {0};
    SIZED(mem, far, m->at.n);
    FILL(far, 3.40282347e38f);
    for (size_t i = 0; i < e.ends.n; i++) {
        const uint32_t *v = AT(e.ends, i).v;
        if (edge_kind(&e, m, i) == EDGE_OPEN) AT(far, v[0]) = AT(far, v[1]) = 0.f;
        PUSH(mem, l, len(sub(AT(m->at, v[0]), AT(m->at, v[1]))));
    }
    for (int turn = 0; turn < 24; turn++) for (size_t i = 0; i < e.ends.n; i++) {
        float *a = &AT(far, AT(e.ends, i).v[0]), *b = &AT(far, AT(e.ends, i).v[1]);
        *a = leastf(*a, *b + AT(l, i));
        *b = leastf(*b, *a + AT(l, i));
    }
    for (size_t v = 0; v < far.n; v++) AT(far, v) = AT(far, v) <= hem ? 1.f : 0.f;
    return far;
}

typedef struct { uint32_t v, of[2]; } Mid;
/// A mesh whose sides below `under` are no longer than `most_`: src/rig/swing.rs's `finer`.
static Mesh finer(Mem *mem, const Mesh *was, float most_, float under, unsigned threads) {
    Mesh m = mesh_triangulate(mem, was);
    for (int turn = 0; turn < 6; turn++) {
        EdgeMap e = edges_of(mem, &m, threads);
        Flags long_ = {0};
        bool any = false;
        for (size_t i = 0; i < e.ends.n; i++) {
            V3 a = AT(m.at, AT(e.ends, i).v[0]), b = AT(m.at, AT(e.ends, i).v[1]);
            bool is = len(sub(a, b)) > most_ && leastf(a.c[2], b.c[2]) < under;
            any |= is;
            PUSH(mem, long_, is);
        }
        if (!any) break;
        V3s at = COPY_OF(mem, m.at);
        Ids new_ = {0}, of = {0};
        for (size_t i = 0; i < e.ends.n; i++) {
            if (!AT(long_, i)) { PUSH(mem, new_, NOT_ONE); continue; }
            V3 a = AT(at, AT(e.ends, i).v[0]), b = AT(at, AT(e.ends, i).v[1]);
            PUSH(mem, new_, (uint32_t)at.n);
            PUSH(mem, at, lerp(a, b, 0.5f));
        }
        Tris tris = {0};
        // Each new corner by the two old ones it is between, the same twice when it is one of them.
        Edges from = {0};
        for (size_t f = 0; f < faces_of(&m); f++) {
            uint32_t o = (uint32_t)f * 3;
            Mid round[6];
            size_t n = 0, first = 0, sets[4][3], many = 0;
            for (uint32_t k = 0; k < 3; k++) {
                round[n++] = (Mid){AT(m.corners, o + k), {o + k, o + k}};
                uint32_t v = AT(new_, AT(e.corner_edge, o + k));
                if (v == NOT_ONE) continue;
                first = n;
                round[n++] = (Mid){v, {o + k, o + (k + 1) % 3}};
            }
            #define SET(a, b, c) do { sets[many][0] = (a); sets[many][1] = (b); sets[many][2] = (c); many++; } while (0)
            if (n == 3) SET(0, 1, 2);
            else if (n == 6) { SET(0, 1, 5); SET(1, 2, 3); SET(3, 4, 5); SET(1, 3, 5); }
            // One side cut: from there to the corner across.
            else if (n == 4) { SET(first, (first + 1) % 4, (first + 2) % 4); SET(first, (first + 2) % 4, (first + 3) % 4); }
            else {
                // Two: the corner between them, and the rest across its shorter way.
                size_t c = 0;
                #define OLD(i) (round[(i) % 5].of[0] == round[(i) % 5].of[1])
                for (size_t i = 5; i-- > 0;) if (OLD(i) && !OLD(i + 1) && !OLD(i + 4)) c = i;
                #undef OLD
                #define I(k) ((c + (k)) % 5)
                #define P(k) AT(at, round[I(k)].v)
                SET(I(0), I(1), I(4));
                if (len(sub(P(1), P(3))) < len(sub(P(4), P(2)))) { SET(I(1), I(2), I(3)); SET(I(1), I(3), I(4)); }
                else { SET(I(1), I(2), I(4)); SET(I(2), I(3), I(4)); }
                #undef I
                #undef P
            }
            #undef SET
            for (size_t s = 0; s < many; s++) {
                Tri t;
                for (int k = 0; k < 3; k++) { t.v[k] = round[sets[s][k]].v; PUSH(mem, from, ((Edge){{round[sets[s][k]].of[0], round[sets[s][k]].of[1]}})); }
                PUSH(mem, tris, t);
                PUSH(mem, of, (uint32_t)f);
            }
        }
        Mesh o = mesh_of_tris(mem, at, tris);
        for (size_t i = 0; i < m.layers.n; i++) {
            Layer l = AT(m.layers, i);
            Data d = {.kind = l.data.kind};
            if (l.by == BY_FACE) d = data_pick(mem, &l.data, of);
            else if (l.by == BY_CORNER && l.data.kind == OF_V2) { V2s v = {0}; for (size_t k = 0; k < from.n; k++) PUSH(mem, v, mid2(AT(l.data.v2, AT(from, k).v[0]), AT(l.data.v2, AT(from, k).v[1]))); d.v2 = v; }
            else if (l.by == BY_CORNER) { Ids one = {0}; for (size_t k = 0; k < from.n; k++) PUSH(mem, one, AT(from, k).v[0]); d = data_pick(mem, &l.data, one); }
            else if (l.by == BY_POINT && l.data.kind == OF_F32) {
                Floats v = COPY_OF(mem, l.data.f32);
                for (size_t k = 0; k < e.ends.n; k++) if (AT(long_, k)) PUSH(mem, v, leastf(AT(l.data.f32, AT(e.ends, k).v[0]), AT(l.data.f32, AT(e.ends, k).v[1])));
                d.f32 = v;
            } else continue;
            (void)mesh_set(mem, &o, l.name, l.by, &d);
        }
        m = o;
    }
    return m;
}

/// The one sheet a cloth is made from, thinned, and which of its points are where it is folded over.
static Why sheet_of(Mem *mem, const RCloth *c, const ClothPattern *p, unsigned threads, Mesh *out, Floats *border) {
    Mesh m = whole_of(mem, p);
    bool worn = c->fall.cut.is == CUT_WEAR;
    // A sheet fell in triangles as wide as its narrowest folds: rounded off, it has the same number where it bends.
    size_t most_ = c->tris, sides = p->aired || c->t <= 0. ? 1 : 2;
    if (!worn && !p->aired) {
        // Asked for more, it has them: up to four times as many are there to keep.
        if (!most_) most_ = faces_of(&m) * (c->t > 0. ? 2 : 1);
        // Folds that were worked out are as round as they were made.
        if (c->fall.cut.is != CUT_SEWN) m = rounded(mem, &m, threads);
    }
    *border = (Floats){0};
    if (c->hem > 0. && !p->aired) *border = from_border(mem, &m, (float)c->hem, threads);
    if (most_ > 0 && faces_of(&m) * sides > most_) {
        Ids own = COPY_OF(mem, m.corners);
        Data was = {.kind = OF_U32, .u32 = own};
        (void)mesh_set(mem, &m, "was", BY_CORNER, &was);
        Mesh thin = {0};
        PLACED(cloth_fewer(mem, &m, most_ / sides, worn || p->aired, &thin));
        m = mesh_compact(mem, &thin);
        if (border->n) {
            const Layer *l = mesh_layer(&m, "was");
            if (!l || l->data.kind != OF_U32) return "the cloth lost its points";
            Floats b = {0};
            ZEROED(mem, b, m.at.n);
            for (size_t i = 0; i < m.corners.n; i++) AT(b, AT(m.corners, i)) = AT(*border, AT(l->data.u32, i));
            *border = b;
        }
        only(&m, "uv", NULL, NULL);
        if (worn) for (int i = 0; i < 2; i++) m = rims(mem, &m, border, 0.006f, threads);
    }
    if (c->fine.is) {
        // On the sheet, so that both of its sides are cut alike.
        if (border->n) { Data d = {.kind = OF_F32, .f32 = *border}; (void)mesh_set(mem, &m, "border", BY_POINT, &d); }
        m = finer(mem, &m, (float)c->fine.v.c[0], (float)c->fine.v.c[1], threads);
        const Layer *l = mesh_layer(&m, "border");
        *border = (Floats){0};
        if (l && l->data.kind == OF_F32) *border = COPY_OF(mem, l->data.f32);
        only(&m, "uv", NULL, NULL);
    }
    *out = m;
    return NULL;
}

// ------------------------------------------------------------------ how it lies flat

static float area_of(const V2 t[3]) { return ((t[1].c[0] - t[0].c[0]) * (t[2].c[1] - t[0].c[1]) - (t[1].c[1] - t[0].c[1]) * (t[2].c[0] - t[0].c[0])) / 2.f; }
/// Whether a flat piece covers no place twice, but for a hair: garments laid flat by force may.
static bool lies_flat(V2s uv, Ids of) {
    float all = 0.f, up = 0.f, lo[2] = {3.40282347e38f, 3.40282347e38f}, hi[2] = {-3.40282347e38f, -3.40282347e38f};
    for (size_t i = 0; i < of.n; i++) {
        const V2 *t = SPAN(uv, (size_t)AT(of, i) * 3, 3);
        float x = area_of(t);
        all += fabsf(x);
        up += x;
        for (int c = 0; c < 3; c++) for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], t[c].c[k]); hi[k] = mostf(hi[k], t[c].c[k]); }
    }
    if (all <= 0.f || fabsf(up) < all * 0.99f) return false;
    float cell = mostf(sqrtf(all) / 220.f, 1e-5f);
    size_t n[2];
    for (int k = 0; k < 2; k++) { n[k] = place((double)((hi[k] - lo[k]) / cell)) + 1; if (n[k] > 4000000) return false; }
    if (n[0] * n[1] > 4000000) return false;
    Mem own;
    mem_open(&own);
    Flags seen = {0};
    ZEROED(&own, seen, n[0] * n[1]);
    for (size_t i = 0; i < of.n; i++) {
        const V2 *t = SPAN(uv, (size_t)AT(of, i) * 3, 3);
        float whole_ = area_of(t) * 2.f;
        if (fabsf(whole_) < 1e-14f) continue;
        int64_t from[2], to[2];
        for (int k = 0; k < 2; k++) {
            float a = 3.40282347e38f, b = -3.40282347e38f;
            for (int c = 0; c < 3; c++) { a = leastf(a, t[c].c[k]); b = mostf(b, t[c].c[k]); }
            from[k] = whole((double)mostf(ceilf((a - lo[k]) / cell - 0.5f), 0.f));
            to[k] = whole((double)mostf(floorf((b - lo[k]) / cell - 0.5f), -1.f));
            if (to[k] > (int64_t)n[k] - 1) to[k] = (int64_t)n[k] - 1;
        }
        for (int64_t y = from[1]; y <= to[1]; y++) for (int64_t x = from[0]; x <= to[0]; x++) {
            float p[2] = {lo[0] + ((float)x + 0.5f) * cell, lo[1] + ((float)y + 0.5f) * cell};
            bool in = true;
            for (int c = 0; c < 3 && in; c++) { V2 a = t[c], b = t[(c + 1) % 3]; in = ((b.c[0] - a.c[0]) * (p[1] - a.c[1]) - (b.c[1] - a.c[1]) * (p[0] - a.c[0])) / whole_ > 0.f; }
            uint8_t *s = &AT(seen, (size_t)y * n[0] + (size_t)x);
            if (in && *s < 255) ++*s;
        }
    }
    size_t once = 0, twice = 0;
    for (size_t i = 0; i < seen.n; i++) { once += AT(seen, i) > 0; twice += AT(seen, i) > 1; }
    mem_close(&own);
    return twice * 200 < once;
}
static uint32_t root_of(Ids w, uint32_t i) { while (AT(w, i) != i) { AT(w, i) = AT(w, AT(w, i)); i = AT(w, i); } return i; }
static float mid_by(V2s uv, uint32_t f, int x) { const V2 *t = SPAN(uv, (size_t)f * 3, 3); return -0.f + t[0].c[x] + t[1].c[x] + t[2].c[x]; }
static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
typedef struct { Ids f; uint32_t times; } Panel;
LIST(Panel, Panels);
typedef struct { V2 at[2]; } Ends2;
LIST(Ends2, Ends2s);
/// How a cloth's two sides and its rim lie flat, for its paint and its ornament (src/ornament's STRIP). Each piece as it was cut; `sewn` ones
/// have edges that are no hems. None of a piece that lies over itself. `rim`: the triangles of it, two a step.
static bool panels(Mem *m, const Mesh *sheet, V2s uv, bool sewn, const Tri *rim, size_t rims_, float t, Floats border, V3s *out) {
    size_t n = faces_of(sheet);
    if (!n || uv.n != n * 3) return false;
    // Faces of one piece have an edge at the same place on it.
    Ids whose = {0}, of = {0}, met = {0}, number = {0};
    Ends2s first = {0};
    Book edge = book_of(m, n * 2);
    for (size_t f = 0; f < n; f++) PUSH(m, whose, (uint32_t)f);
    for (size_t c = 0; c < n * 3; c++) {
        size_t d = c / 3 * 3 + (c + 1) % 3;
        bool turn = !(AT(sheet->corners, c) < AT(sheet->corners, d));
        size_t a = turn ? d : c, b = turn ? c : d;
        uint32_t *k = book_at(&edge, way_key(AT(sheet->corners, a), AT(sheet->corners, b)));
        if (*k == NOT_ONE) { *k = (uint32_t)first.n; PUSH(m, first, ((Ends2){{AT(uv, a), AT(uv, b)}})); PUSH(m, met, (uint32_t)c / 3); continue; }
        Ends2 o = AT(first, *k);
        const V2 own[2] = {AT(uv, a), AT(uv, b)};
        bool same = true;
        for (int i = 0; i < 2; i++) for (int x = 0; x < 2; x++) same &= fabsf(o.at[i].c[x] - own[i].c[x]) < 1e-5f;
        if (!same) continue;
        uint32_t p = root_of(whose, AT(met, *k)), q = root_of(whose, (uint32_t)c / 3);
        AT(whose, high_of(p, q)) = low_of(p, q);
    }
    Panels faces = {0};
    SIZED(m, number, n);
    FILL(number, NOT_ONE);
    for (size_t f = 0; f < n; f++) {
        uint32_t r = root_of(whose, (uint32_t)f), *k = &AT(number, r);
        if (*k == NOT_ONE) { *k = (uint32_t)faces.n; PUSH(m, faces, ((Panel){0})); }
        PUSH(m, of, *k);
        PUSH(m, AT(faces, *k).f, (uint32_t)f);
    }
    // One that lies over itself is cut across, and its halves again, until none does.
    Flags flat = {0};
    bool any = false;
    while (flat.n < faces.n) {
        size_t k = flat.n;
        Panel own = AT(faces, k);
        bool ok = lies_flat(uv, own.f);
        if (ok || own.times >= 4 || own.f.n < 40) { any |= ok; PUSH(m, flat, ok); continue; }
        float a[2] = {3.40282347e38f, 3.40282347e38f}, b[2] = {-3.40282347e38f, -3.40282347e38f};
        for (size_t i = 0; i < own.f.n; i++) for (int x = 0; x < 2; x++) { float mid = mid_by(uv, AT(own.f, i), x); a[x] = leastf(a[x], mid); b[x] = mostf(b[x], mid); }
        int x = b[1] - a[1] > b[0] - a[0];
        Floats all = {0};
        for (size_t i = 0; i < own.f.n; i++) PUSH(m, all, mid_by(uv, AT(own.f, i), x));
        qsort(all.p, all.n, sizeof *all.p, by_rank);
        float half = AT(all, all.n / 2);
        Panel low = {{0}, own.times + 1}, rest = low;
        for (size_t i = 0; i < own.f.n; i++) if (mid_by(uv, AT(own.f, i), x) < half) PUSH(m, low.f, AT(own.f, i)); else PUSH(m, rest.f, AT(own.f, i));
        if (!low.f.n || !rest.f.n) { AT(faces, k) = (Panel){low.f.n ? low.f : rest.f, 4}; continue; }
        AT(faces, k) = low;
        PUSH(m, faces, rest);
    }
    for (size_t k = 0; k < faces.n; k++) for (size_t i = 0; i < AT(faces, k).f.n; i++) AT(of, AT(AT(faces, k).f, i)) = (uint32_t)k;
    if (!any) return false;
    // The share after a panel's number says that what it is sewn to goes on with it.
    float mark = sewn ? 0.25f : 0.f;
    static const int BACK[3] = {0, 2, 1};
    for (int side = 0; side < 2; side++) for (size_t f = 0; f < n; f++) {
        float k = AT(flat, AT(of, f)) ? -((float)(AT(of, f) + (side ? faces.n : 0)) + 1.f + mark) : 0.f;
        for (int c = 0; c < 3; c++) { V2 u = AT(uv, f * 3 + (size_t)(side ? BACK[c] : c)); PUSH(m, *out, v3(u.c[0], u.c[1], k)); }
    }
    // The rim: round each edge in lengths of a metre at most.
    uint32_t count = (uint32_t)sheet->at.n;
    size_t base = out->n, left = 0;
    Ids next = {0}, step = {0}, into = {0};
    SIZED(m, next, count);
    FILL(next, NOT_ONE);
    ZEROED(m, step, count);
    ZEROED(m, into, count);
    for (size_t i = 0; i + 1 < rims_; i += 2) {
        uint32_t a = rim[i].v[1], b = rim[i].v[0];
        if (AT(next, a) != NOT_ONE) AT(into, AT(next, a))--; else left++;
        AT(next, a) = b;
        AT(step, a) = (uint32_t)i / 2;
        AT(into, b)++;
    }
    for (size_t i = 0; i < rims_ * 3; i++) PUSH(m, *out, v3(0.f, 0.f, 0.f));
    float strip = 1.f;
    while (left) {
        uint32_t a = NOT_ONE;
        for (uint32_t v = 0; v < count && a == NOT_ONE; v++) if (AT(next, v) != NOT_ONE && !AT(into, v)) a = v;
        for (uint32_t v = 0; v < count && a == NOT_ONE; v++) if (AT(next, v) != NOT_ONE) a = v;
        float s = 0.f;
        while (AT(next, a) != NOT_ONE) {
            uint32_t b = AT(next, a);
            size_t i = AT(step, a);
            AT(next, a) = NOT_ONE;
            AT(into, b)--;
            left--;
            float l = len(sub(AT(sheet->at, b), AT(sheet->at, a)));
            for (size_t k = 0; k < 2; k++) for (size_t c = 0; c < 3; c++) {
                uint32_t v = rim[i * 2 + k].v[c];
                AT(*out, base + (i * 2 + k) * 3 + c) = v3(v % count == b ? s + l : s, v < count ? half_of(t, border, a) * 2.f : 0.f, strip);
            }
            s += l;
            a = b;
            if (s > 1.f) { s = 0.f; strip += 1.f; }
        }
        strip += 1.f;
    }
    return true;
}

/// Both sides of a sheet, `t` apart, twice that where it is folded over, and its rim.
Mesh cloth_thick(Mem *m, const Mesh *sheet, float t, Floats border, bool sewn, float hem, unsigned threads) {
    V3s n = rig_smooth_normals(m, sheet), at = {0};
    uint32_t count = (uint32_t)sheet->at.n;
    for (int side = 0; side < 2; side++) for (size_t v = 0; v < count; v++) { float h = half_of(t, border, v); PUSH(m, at, add(AT(sheet->at, v), mul(AT(n, v), side ? -h : h))); }
    V2s uv = uv_of(sheet);
    Tris tris = {0};
    V2s u = {0};
    size_t front = faces_of(sheet), back = front * 2;
    for (size_t f = 0; f < front; f++) { PUSH(m, tris, tri_of(sheet, f)); for (size_t c = 0; c < 3; c++) PUSH(m, u, AT(uv, f * 3 + c)); }
    for (size_t f = 0; f < front; f++) {
        Tri v = tri_of(sheet, f);
        PUSH(m, tris, ((Tri){{v.v[0] + count, v.v[2] + count, v.v[1] + count}}));
        PUSH(m, u, AT(uv, f * 3));
        PUSH(m, u, AT(uv, f * 3 + 2));
        PUSH(m, u, AT(uv, f * 3 + 1));
    }
    EdgeMap e = edges_of(m, sheet, threads);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, sheet, i) == EDGE_OPEN) {
        size_t c = AT(e.corners, AT(e.start, i)), d = c / 3 * 3 + (c + 1) % 3;
        uint32_t a = AT(sheet->corners, c), b = AT(sheet->corners, d);
        PUSH(m, tris, ((Tri){{b, a, a + count}}));
        PUSH(m, tris, ((Tri){{b, a + count, b + count}}));
        const size_t on[6] = {d, c, c, d, c, d};
        for (int k = 0; k < 6; k++) PUSH(m, u, AT(uv, on[k]));
    }
    size_t faces = tris.n;
    V3s strips = {0};
    bool laid = panels(m, sheet, uv, sewn, tris.p ? tris.p + back : NULL, faces - back, t, border, &strips);
    Mesh o = mesh_of_tris(m, at, tris);
    if (laid) { Data d = {.kind = OF_V3, .v3 = strips}; (void)mesh_set(m, &o, "strip", BY_CORNER, &d); }
    cloth_uv(m, &o, u);
    // A hem is stitched near its inner edge; what has none, close to where it was turned in.
    float deep = hem > 0.f ? leastf(hem * 0.85f, 0.045f) : 0.005f;
    Floats wear = {0}, inner = {0}, work = {0}, soft = {0};
    for (size_t f = 0; f < faces; f++) {
        PUSH(m, wear, f >= back ? 1.f : 0.f);
        PUSH(m, inner, f >= front && f < back ? 1.f : 0.f);
        PUSH(m, work, f < back ? SHEET + deep : 0.f);
        // A fold is round where two of its triangles meet sharply too, and a sheet lies in one piece for its paint; the rim has its edge.
        PUSH(m, soft, f < back ? 1.f : 2.f);
    }
    cloth_by_face(m, &o, "wear", wear);
    cloth_by_face(m, &o, "inner", inner);
    cloth_by_face(m, &o, SEWN, work);
    cloth_by_face(m, &o, "soft", soft);
    return o;
}

// ------------------------------------------------------------------ cords

/// A round cord along a line drawn on the cloth as it was cut, smooth through its places, wherever that fell.
static Why drawn_cord(Mem *m, const ClothPattern *p, D2s line, double r, unsigned threads, D3s *laid, Mesh *out) {
    D2s on = {0};
    D3s found = {0};
    Flags is = {0};
    #define G(i) AT(line, (i) < 0 ? 0 : (i) > (int64_t)line.n - 1 ? line.n - 1 : (size_t)(i))
    for (int64_t i = 0; i + 1 < (int64_t)line.n; i++) {
        D2 a = G(i - 1), b = G(i), c = G(i + 1), d = G(i + 2);
        size_t n = place(within(ceil(hypot(c.c[0] - b.c[0], c.c[1] - b.c[1]) / 0.004), 1., 2000.));
        for (size_t k = 0; k < n + (i + 2 == (int64_t)line.n); k++) {
            double t = (double)k / (double)n;
            D2 q;
            for (int x = 0; x < 2; x++) q.c[x] = 0.5 * (2. * b.c[x] + (c.c[x] - a.c[x]) * t + (2. * a.c[x] - 5. * b.c[x] + 4. * c.c[x] - d.c[x]) * t * t + (3. * b.c[x] - a.c[x] - 3. * c.c[x] + d.c[x]) * t * t * t);
            PUSH(m, on, q);
        }
    }
    #undef G
    // The triangle it is in, looked for from the one before it on: a line stays near where it was.
    size_t last = 0, n = p->tris.n, from = on.n, to = 0;
    for (size_t i = 0; i < on.n; i++) {
        D2 q = AT(on, i);
        D3 at = d3(0., 0., 0.);
        bool in = false;
        for (size_t k = 0; k < n && !in; k++) {
            size_t t = (last + k) % n;
            D2 a = AT(p->flat, t).p[0], b = AT(p->flat, t).p[1], c = AT(p->flat, t).p[2];
            double all = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
            double v = ((q.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (q.c[1] - a.c[1]) * (c.c[0] - a.c[0])) / all, w = ((b.c[0] - a.c[0]) * (q.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (q.c[0] - a.c[0])) / all;
            in = v >= -1e-6 && w >= -1e-6 && v + w <= 1. + 1e-6;
            if (!in) continue;
            last = t;
            const double by[3] = {1. - v - w, v, w};
            for (int c_ = 0; c_ < 3; c_++) at = dadd(at, dmul(AT(p->at, AT(p->tris, t).v[c_]), by[c_]));
        }
        PUSH(m, is, in);
        PUSH(m, found, at);
        if (in) { if (from == on.n) from = i; to = i + 1; }
    }
    if (from == on.n) from = 0;
    // Past the cloth at its ends it is cut off; over a hole it would hang in the air.
    for (size_t k = from; k < to; k++) if (!AT(is, k)) return cloth_why(m, "cord(): the line leaves the cloth at (%.2f, %.2f), over a hole or past its edge, and comes back: draw it in pieces, a cord for each", AT(on, k).c[0], AT(on, k).c[1]);
    D3s pts = {0};
    for (size_t k = from; k < to; k++) PUSH(m, pts, AT(found, k));
    if (pts.n < 2) {
        double lo[2] = {MOST, MOST}, hi[2] = {-MOST, -MOST};
        for (size_t t = 0; t < p->flat.n; t++) for (int c = 0; c < 3; c++) for (int k = 0; k < 2; k++) { double x = AT(p->flat, t).p[c].c[k]; lo[k] = least(lo[k], x); hi[k] = most(hi[k], x); }
        return cloth_why(m, "cord(): the line is beside the cloth, which as it was cut goes from (%.2f, %.2f) to (%.2f, %.2f)", lo[0], lo[1], hi[0], hi[1]);
    }
    // A garment is thinned: laid on what is left of it.
    if (laid) { for (size_t i = 0; i < pts.n; i++) if (i % 5 == 0 || i + 1 == pts.n) PUSH(m, *laid, AT(pts, i)); return NULL; }
    for (int turn = 0; turn < 2; turn++) {
        D3s was = COPY_OF(m, pts);
        for (size_t i = 1; i + 1 < pts.n; i++) AT(pts, i) = dmul(dadd(dadd(AT(was, i - 1), AT(was, i)), AT(was, i + 1)), 1. / 3.);
    }
    return cloth_tube(m, pts, r, 7, false, threads, out);
}
/// A round cord along each of a cloth's lines of that name; "hem" of a rectangle is its four sides.
static Why cord_of(Mem *m, const ClothPattern *p, const RCordOn *on, double r, unsigned threads, Mesh *out) {
    if (on->is == CORD_ON_DRAWN) return drawn_cord(m, p, on->drawn, r, threads, NULL, out);
    Text name = on->named;
    ClothLines of = {0};
    bool open = p->lines.n == 4;
    for (size_t i = 0; i < p->lines.n; i++) { ClothLine l = AT(p->lines, i); open &= !l.closed; if (recipe_is(name, l.name) && l.v.n > 2) PUSH(m, of, l); }
    if (!of.n && recipe_is(name, "hem") && open) {
        Ids round = COPY_OF(m, AT(p->lines, 0).v);
        for (size_t i = 1; i < 4; i++) {
            Ids l = AT(p->lines, i).v;
            if (AT(l, 0) == AT(round, round.n - 1)) for (size_t k = 1; k < l.n; k++) PUSH(m, round, AT(l, k));
            else for (size_t k = l.n; k-- > 1;) PUSH(m, round, AT(l, k - 1));
        }
        round.n--;
        PUSH(m, of, ((ClothLine){"hem", round, true}));
    }
    if (!of.n) return cloth_why(m, "this cloth has no line named %s; it has %s", rig_quoted(m, cloth_why(m, "%.*s", (int)name.n, name.p)), cloth_line_names(m, p));
    *out = (Mesh){0};
    for (size_t k = 0; k < of.n; k++) {
        ClothLine l = AT(of, k);
        D3s pts = {0};
        size_t n = l.v.n;
        for (size_t i = 0; i < n; i++) PUSH(m, pts, AT(p->at, AT(l.v, i)));
        for (int turn = 0; turn < 2; turn++) {
            D3s was = COPY_OF(m, pts);
            for (size_t i = 0; i < n; i++) if (l.closed || (i && i != n - 1)) AT(pts, i) = dmul(dadd(dadd(AT(was, (i + n - 1) % n), AT(was, i)), AT(was, (i + 1) % n)), 1. / 3.);
        }
        Mesh one;
        PLACED(cloth_tube(m, pts, r, 7, l.closed, threads, &one));
        cloth_joined(m, out, &one);
    }
    return NULL;
}

// ------------------------------------------------------------------ where a body wears it

typedef struct { V3 at[2]; size_t n; } Pair3;
static float near_to(V3 p, V3 c, float r, float k) { float x = withinf(1.f - len(sub(p, c)) / (r * k), 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float most_near(const Pair3 *of, V3 p, float r, float k) { float o = 0.f; for (size_t i = 0; i < of->n; i++) o = mostf(o, near_to(p, of->at[i], r, k)); return o; }
static Pair3 both_of(Words names, Pose g, const char *l, const char *r) {
    Pair3 o = {0};
    size_t a = moved_find(names, l), b = moved_find(names, r);
    if (a != NO_BONE) o.at[o.n++] = AT(g, a).t;
    if (b != NO_BONE) o.at[o.n++] = AT(g, b).t;
    return o;
}
/// Rubbed at elbow, knee and seat (`use`), creased where a limb bends (`bend`), damp under the arms, down the back and at the neck (`sweat`).
static void used(Mem *m, Mesh *o, const RWear *w, const Figure *f) {
    if (!f) return;
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    size_t a = moved_find(names, "neck_01"), b = moved_find(names, "pelvis"), c = moved_find(names, "foot_l");
    if (a == NO_BONE || b == NO_BONE || c == NO_BONE) return;
    V3 neck = AT(g, a).t, hip = AT(g, b).t, foot = AT(g, c).t;
    float k = withinf((neck.c[2] - foot.c[2]) / 1.4f, 0.2f, 4.f);
    Pair3 elbows = both_of(names, g, "lowerarm_l", "lowerarm_r"), knees = both_of(names, g, "calf_l", "calf_r"), arms = both_of(names, g, "upperarm_l", "upperarm_r"), hips = both_of(names, g, "thigh_l", "thigh_r"), behind = elbows, before = knees;
    for (size_t i = 0; i < arms.n; i++) { V3 p = arms.at[i]; arms.at[i] = v3(p.c[0] + (neck.c[0] - p.c[0]) * 0.12f, p.c[1], p.c[2] - 0.075f * k); }
    for (size_t i = 0; i < hips.n; i++) { V3 p = hips.at[i]; hips.at[i] = v3(p.c[0], p.c[1] + 0.10f * k, p.c[2] - 0.02f * k); }
    // The outer side of an elbow is behind it, that of a knee before it.
    for (size_t i = 0; i < behind.n; i++) behind.at[i].c[1] += 1.f * 0.045f * k;
    for (size_t i = 0; i < before.n; i++) before.at[i].c[1] += -1.f * 0.045f * k;
    bool hangs = w->skirt.is;
    Floats rub = {0}, bend = {0}, sweat = {0};
    for (size_t i = 0; i < o->at.n; i++) {
        V3 p = AT(o->at, i);
        float e = most_near(&behind, p, 0.115f, k), n = hangs ? 0.f : most_near(&before, p, 0.135f, k), spine = 0.f;
        PUSH(m, rub, mostf(mostf(e, n), most_near(&hips, p, 0.13f, k) * 0.8f));
        PUSH(m, bend, mostf(most_near(&elbows, p, 0.13f, k), hangs ? 0.f : most_near(&knees, p, 0.16f, k)));
        if (p.c[1] > neck.c[1]) spine = near_to(v3(p.c[0] * 1.6f - neck.c[0] * 0.6f, p.c[1], (p.c[2] - neck.c[2]) * 0.6f + neck.c[2]), v3(neck.c[0], neck.c[1] + 0.09f * k, neck.c[2] - 0.10f * k), 0.20f, k);
        PUSH(m, sweat, mostf(mostf(mostf(most_near(&arms, p, 0.165f, k), near_to(p, neck, 0.135f, k) * 0.8f), spine), near_to(p, v3(hip.c[0], hip.c[1] + 0.11f * k, hip.c[2] + 0.13f * k), 0.12f, k) * 0.7f));
    }
    const struct { const char *name; Floats v; } all[3] = {{"mark:use", rub}, {"mark:bend", bend}, {"mark:sweat", sweat}};
    for (int i = 0; i < 3; i++) { Data d = {.kind = OF_F32, .f32 = all[i].v}; (void)mesh_set(m, o, all[i].name, BY_POINT, &d); }
}

/// 0 between two folds to 1 on one, `x` in folds; not all as high.
static float ridge(float x, uint32_t seed) { const float k = floorf(x), u = x - k; return powf(0.5f - 0.5f * cosf(TAUF * u), 1.6f) * (0.45f + 0.55f * luck(seed, (uint32_t)(int32_t)k + 64u, 3)); }
/// What is drawn tight has no folds but where the body bends: pressed together on the inner side of an elbow and a knee, fanned out from there;
/// drawn from the fork up over the groin; and out from under the arm over the breast and the back. For the picture of it, a millimetre or two.
static void creased(Mem *m, Mesh *sheet, const RWear *w, const Figure *f) {
    if (!f) return;
    const Pose g = rig_stands(m, f);
    const Words names = moved_plains(m, f);
    const size_t a = moved_find(names, "neck_01"), c = moved_find(names, "foot_l");
    if (a == NO_BONE || c == NO_BONE) return;
    const float k = withinf((AT(g, a).t.c[2] - AT(g, c).t.c[2]) / 1.4f, 0.2f, 4.f);
    static const char *const LIMB[4][3] = {{"upperarm_l", "lowerarm_l", "hand_l"}, {"upperarm_r", "lowerarm_r", "hand_r"}, {"thigh_l", "calf_l", "foot_l"}, {"thigh_r", "calf_r", "foot_r"}};
    const V3s n = rig_smooth_normals(m, sheet);
    Floats high = {0};
    ZEROED(m, high, sheet->at.n);
    for (int i = 0; i < 4; i++) {
        size_t j[3];
        for (int q = 0; q < 3; q++) j[q] = moved_find(names, LIMB[i][q]);
        if (j[0] == NO_BONE || j[1] == NO_BONE || j[2] == NO_BONE) continue;
        const bool leg = i > 1;
        if (leg && w->skirt.is) continue;
        const uint32_t seed = 31u * (uint32_t)i + 5u;
        const V3 top = AT(g, j[0]).t, mid = AT(g, j[1]).t, way = unit(sub(AT(g, j[2]).t, top));
        const float r = (leg ? 0.055f : 0.04f) * k, out = top.c[0] < 0.f ? -1.f : 1.f;
        // The crook of an arm is before it, the hollow of a knee behind it.
        V3 in = v3(0.f, leg ? 1.f : -1.f, 0.f);
        in = unit(sub(in, mul(way, dot(in, way))));
        const V3 pit = leg ? v3(top.c[0] * 0.25f, top.c[1], top.c[2] - 0.09f * k) : v3(top.c[0] - out * 0.02f * k, top.c[1], top.c[2] - 0.07f * k);
        for (size_t v = 0; v < sheet->at.n; v++) {
            const V3 p = AT(sheet->at, v), d = sub(p, mid);
            const float s = dot(d, way), wander = 0.6f * sinf(p.c[2] * 41.f / k + (float)i) + 0.4f * sinf(p.c[0] * 67.f / k);
            if (fabsf(s) < 4.f * r) {
                const V3 off = sub(d, mul(way, s));
                const float far = len(off), by = dot(off, in) / mostf(far, 1e-5f), side = 1.f - by;
                if (far < 2.6f * r && side < 1.5f) {
                    // Close together in the hollow, further apart and lower round to the sides.
                    const float t = 0.4f + s / (0.024f * k * (1.f + 0.9f * side)) + 0.8f * sinf(s * 23.f / k + (float)i * 2.f), fade = 1.f - side / 1.5f, e = s / (r * 1.5f);
                    AT(high, v) += 0.0022f * k * ridge(t + 0.5f * wander, seed) * fade * fade * (0.6f + 0.4f * wander) * expf(-e * e);
                }
            }
            const V3 q = sub(p, pit);
            const float l = hypotf(q.c[0], q.c[2]);
            if (l < 0.17f * k && l > 0.01f * k && fabsf(q.c[1]) < 0.2f * k) {
                // Rays from there: up and out over the groin, in and up over the breast.
                const float turn = atan2f(q.c[2], q.c[0] * (leg ? out : -out)), to = leg ? 0.75f : 0.25f, e = (turn - to) / 0.6f, x = l / (0.075f * k), start = (float)eased((double)((l / k - 0.01f) / 0.03f));
                AT(high, v) += 0.0016f * k * ridge(turn * 4.2f + 0.3f * wander, seed + 9u) * expf(-e * e - x * x) * start;
            }
        }
    }
    for (size_t v = 0; v < sheet->at.n; v++) if (AT(high, v) > 0.f) AT(sheet->at, v) = add(AT(sheet->at, v), mul(AT(n, v), AT(high, v)));
}

// ------------------------------------------------------------------ all of it

/// The pattern as it lies: elsewhere, where a figure is dressed in more over it.
static ClothPattern lies(Mem *m, const ClothMake *a) {
    ClothPattern p = *a->p;
    if (a->c->under && a->c->under->n == p.at.n) {
        D3s at = {0};
        for (size_t i = 0; i < p.at.n; i++) PUSH(m, at, wide(AT(*a->c->under, i)));
        p.at = at;
    }
    return p;
}
static TrimOn laid_on(Mem *m, const ClothMake *a, const ClothPattern *p, const Mesh *sheet, Floats border) {
    TrimOn l = {.wear = a->c->fall.cut.is == CUT_WEAR ? a->c->fall.cut.wear : NULL, .pattern = p, .sheet = sheet, .t = (float)a->c->t, .body = a->body, .near = a->near, .threads = a->threads};
    for (size_t v = 0; v < sheet->at.n; v++) PUSH(m, l.half, half_of(l.t, border, v));
    return l;
}
static const char NOT_WORN[] = "only a garment, cloth.wear(..), takes this";
static Why made_of(Mem *m, const ClothMake *a, Mesh *out) {
    const RCloth *c = a->c;
    const RWear *w = c->fall.cut.is == CUT_WEAR ? c->fall.cut.wear : NULL;
    ClothPattern p = lies(m, a);
    const RCordOn *cord = &c->cord.v.a;
    if (c->cord.is && (cord->is == CORD_ON_LAID || (w && cord->is == CORD_ON_DRAWN))) {
        D3s by = {0};
        if (cord->is == CORD_ON_LAID) by = cord->laid; else PLACED(drawn_cord(m, &p, cord->drawn, c->cord.v.b, a->threads, &by, out));
        Mesh on = {0};
        Floats rim, half = {0};
        PLACED(sheet_of(m, c, &p, a->threads, &on, &rim));
        for (size_t v = 0; v < on.at.n; v++) PUSH(m, half, half_of((float)c->t, rim, v));
        return cloth_laid_along(m, &on, half, by, c->cord.v.b, c->wide, a->threads, out);
    }
    if (c->cord.is) return cord_of(m, &p, &c->cord.v.a, c->cord.v.b, a->threads, out);
    Mesh sheet = {0}, more = {0};
    Floats border;
    PLACED(sheet_of(m, c, &p, a->threads, &sheet, &border));
    TrimOn l = laid_on(m, a, &p, &sheet, border);
    if (c->extra) {
        if (c->extra->is == EXTRA_ROW || c->extra->is == EXTRA_RIBBON || c->extra->is == EXTRA_STRAP) return cloth_row(m, a, &(RowOn){&p, &sheet, l.half, l.t}, out);
        if (!w) return NOT_WORN;
        return trim_extra(m, c->extra, c->trim, &l, out);
    }
    if (!(c->t > 0.) || p.aired) { *out = sheet; cloth_all_faces(m, out, "wear", 0.f); return NULL; }
    Mesh o = cloth_thick(m, &sheet, l.t, border, w != NULL, (float)c->hem, a->threads);
    if (w || c->fall.cut.is == CUT_SEWN) {
        // Which side of it a face is on, for what is worn over and under it.
        Ids side = {0};
        for (size_t f = 0; f < faces_of(&o); f++) PUSH(m, side, f >= faces_of(&sheet));
        Data d = {.kind = OF_U32, .u32 = side};
        (void)mesh_set(m, &o, "worn", BY_FACE, &d);
        if (w && recipe_is(w->kind, "apron")) { PLACED(cloth_tied(m, w, &p, a->body, c->t, a->threads, &more)); mesh_add(m, &o, &more); }
        else if (w && (recipe_is(w->kind, "neckcloth") || recipe_is(w->kind, "neckerchief"))) { PLACED(cloth_neck_ends(m, w, &p, a->body, c->t, a->threads, &more)); mesh_add(m, &o, &more); }
        if (c->trim) { if (!w) return NOT_WORN; PLACED(trim_add_all(m, c->trim, &l, &more)); if (trim_any(&more)) mesh_add(m, &o, &more); }
        if (c->holes.is) { if (!w) return NOT_WORN; PLACED(trim_holes(m, c->trim, &l, c->holes.v.a, (float)c->holes.v.b, &more)); if (trim_any(&more)) mesh_add(m, &o, &more); }
    }
    if (w) used(m, &o, w, a->body);
    *out = o;
    return NULL;
}
static Why handed(Mem *mem, Mem *own, Why why, const Mesh *o, Mesh *out) {
    if (why) why = cloth_why(mem, "%s", why); else *out = mesh_copy(mem, o);
    mem_close(own);
    return why;
}
Why cloth_made(Mem *mem, const ClothMake *a, Mesh *out) {
    Mem own;
    mem_open(&own);
    Mesh o = {0};
    *out = (Mesh){0};
    Why why = made_of(&own, a, &o);
    return handed(mem, &own, why, &o, out);
}

static Why detailed(Mem *m, const ClothMake *a, Mesh *out) {
    const RCloth *c = a->c;
    ClothPattern p = lies(m, a);
    Mesh thin = {0}, rest = {0};
    Floats border;
    PLACED(sheet_of(m, c, &p, a->threads, &thin, &border));
    size_t front = faces_of(&thin);
    Mesh was = whole_of(m, &p), sheet = rounded(m, &was, a->threads);
    if (c->fall.cut.wear->taut > 0.) creased(m, &sheet, c->fall.cut.wear, a->body);
    V3s n = rig_smooth_normals(m, &sheet), at = {0}, by = {0};
    float half = (float)c->t * 0.5f;
    Tris tris = {0};
    for (size_t t = 0; t < faces_of(&sheet); t++) PUSH(m, tris, tri_of(&sheet, t));
    for (size_t i = 0; i < sheet.at.n; i++) PUSH(m, at, add(AT(sheet.at, i), mul(AT(n, i), half)));
    Mesh o = mesh_of_tris(m, at, tris);
    V2s uv = {0};
    V2s own_uv = uv_of(&sheet);
    for (size_t i = 0; i < sheet.corners.n; i++) { PUSH(m, uv, AT(own_uv, i)); PUSH(m, by, AT(n, AT(o.corners, i))); }
    cloth_uv(m, &o, uv);
    Data way = {.kind = OF_V3, .v3 = by};
    (void)mesh_set(m, &o, "normal", BY_CORNER, &way);
    cloth_all_faces(m, &o, SEWN, SHEET);
    PLACED(made_of(m, a, &rest));
    Flags keep = {0};
    for (size_t t = 0; t < faces_of(&rest); t++) PUSH(m, keep, t >= front);
    rest = mesh_keep(m, &rest, keep);
    // What is whole all round, as the thread of a buttonhole, stays so; all else is sewn down by its edge.
    Floats work = {0};
    const Layer *l = mesh_layer(&rest, SEWN);
    for (size_t t = 0; t < faces_of(&rest); t++) PUSH(m, work, l && l->data.kind == OF_F32 && AT(l->data.f32, t) == WHOLE ? WHOLE : PATCH);
    cloth_by_face(m, &rest, SEWN, work);
    only(&rest, "uv", "soft", SEWN);
    rest = mesh_compact(m, &rest);
    V3s smooth = rig_smooth_normals(m, &rest), normal = {0};
    const Layer *soft = mesh_layer(&rest, "soft");
    for (size_t i = 0; i < rest.corners.n; i++) PUSH(m, normal, soft && soft->data.kind == OF_F32 && AT(soft->data.f32, i / 3) == 1.f ? AT(smooth, AT(rest.corners, i)) : unit(face_way(&rest, i / 3)));
    way = (Data){.kind = OF_V3, .v3 = normal};
    (void)mesh_set(m, &rest, "normal", BY_CORNER, &way);
    only(&rest, "uv", "normal", SEWN);
    mesh_add(m, &o, &rest);
    *out = o;
    return NULL;
}
Why cloth_detailed(Mem *mem, const ClothMake *a, Mesh *out) {
    const RCloth *c = a->c;
    *out = (Mesh){0};
    if (c->cord.is || c->extra || c->t <= 0. || c->fall.cut.is != CUT_WEAR || !c->fall.cut.wear->fit) return NULL;
    Mem own;
    mem_open(&own);
    Mesh o = {0};
    Why why = detailed(&own, a, &o);
    return handed(mem, &own, why, &o, out);
}
