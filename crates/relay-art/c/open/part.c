// Faces as a solid that knows where it came from, and a solid like that as skin again.
#include "open/in.h"
#include "solid/solid.h"

OpenMarks open_marks(const char *name, size_t step) {
    // By a sum of the name: a recipe's own marks have words, and two figures' parts may be in one solid.
    uint64_t h = 1469598103934665603u; OpenMarks o;
    for (const char *p = name; *p; p++) h = (h ^ (uint8_t)*p) * 1099511628211u;
    h = (h ^ (step + 1)) * 1099511628211u;
    static const char *const END[4] = {"", "x", "y", "z"};
    for (int k = 0; k < 4; k++) snprintf(o.is[k], sizeof o.is[k], "mark:taken%012llx%s", (unsigned long long)(h >> 16), END[k]);
    return o;
}

// ---- closed where it was cut
/// A ring filled with faces between its own points, places in it; false: it lies too askew for that, or has points in one line with no face to have.
bool open_filled(Mem *m, const V3s *ring, Tris *out) {
    Mem own; V3 mid = v3(0.f, 0.f, 0.f), n = mid; D2s flat = {0};
    mem_open(&own);
    for (size_t i = 0; i < ring->n; i++) mid = add(mid, mul(ring->p[i], 1.f / (float)ring->n));
    for (size_t i = 0; i < ring->n; i++) n = add(n, cross(sub(ring->p[i], mid), sub(AT(*ring, (i + 1) % ring->n), mid)));
    n = unit(n);
    const V3 x = unit(cross(fabsf(n.c[0]) < 0.8f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f), n)), y = cross(n, x);
    for (size_t i = 0; i < ring->n; i++) { const V3 d = sub(ring->p[i], mid); PUSH(&own, flat, ((D2){{(double)dot(d, x), (double)dot(d, y)}})); }
    const Tris cut = mesh_polygon(&own, flat, (Ids){0}); double all = 0.; const double area = loop_area2(flat); bool good = cut.n + 2 == ring->n;
    for (size_t i = 0; i < cut.n; i++) {
        const D2 a = AT(flat, cut.p[i].v[0]), b = AT(flat, cut.p[i].v[1]), c = AT(flat, cut.p[i].v[2]); const double s = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        all += s;
        good &= s > 1e-9 + 1e-5 * area;
    }
    good &= fabs(all - area) <= 1e-3 * fabs(area);
    for (size_t i = 0; good && i < cut.n; i++) PUSH(m, *out, cut.p[i]);
    mem_close(&own);
    return good;
}
typedef struct { V3s more; Tris tris; } Lid;                    // points put to those there are, and triangles of all
/// Over a ring, `ring` counter-clockwise as one looks at the lid from outside; `at`: the points it is of, `first`: the number of the next new one.
static void lid(Mem *m, V3s at, const Ids *ring, uint32_t first, Lid *out) {
    V3s is = {0}; Tris cut = {0}; V3 mid = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < ring->n; i++) { PUSH(m, is, AT(at, ring->p[i])); mid = add(mid, mul(is.p[i], 1.f / (float)ring->n)); }
    if (open_filled(m, &is, &cut)) { for (size_t i = 0; i < cut.n; i++) PUSH(m, out->tris, ((Tri){{AT(*ring, cut.p[i].v[0]), AT(*ring, cut.p[i].v[1]), AT(*ring, cut.p[i].v[2])}})); return; }
    const uint32_t c = first + (uint32_t)out->more.n;
    PUSH(m, out->more, mid);
    for (size_t i = 0; i < ring->n; i++) PUSH(m, out->tris, ((Tri){{ring->p[i], AT(*ring, (i + 1) % ring->n), c}}));
}
static Ids back_round(Mem *m, const Ids *ring) { Ids o = {0}; for (size_t i = ring->n; i--;) PUSH(m, o, ring->p[i]); return o; }
/// These faces closed at `rings`; see open.h.
Mesh open_lidded(Mem *m, const Mesh *g, const OpenRings *rings, Ids *like) {
    Mem own; Lid l = {0}; Ids from = {0}, at_of = {0}, corner_of = {0}, corner_at = {0}, face = {0}, face_of = {0}; OpenMids points = {0}, corners = {0}; const uint32_t n = (uint32_t)g->at.n;
    mem_open(&own);
    for (size_t i = 0; i < rings->n; i++) {
        Ids r = back_round(&own, &rings->p[i]);
        const size_t was = l.tris.n;
        lid(&own, g->at, &r, n, &l);
        for (size_t t = was; t < l.tris.n; t++) PUSH(&own, at_of, r.p[0]);
        while (from.n < l.more.n) PUSH(&own, from, r.p[0]);
    }
    // Which corner and which face a point is of, for the layers.
    SIZED(&own, corner_of, n);
    FILL(corner_of, 0);
    for (size_t t = 0; t < faces_of(g); t++) for (uint32_t c = g->from.p[t]; c < g->from.p[t + 1]; c++) { corner_of.p[AT(g->corners, c)] = c; PUSH(&own, face_of, (uint32_t)t); }
    for (uint32_t v = 0; v < n; v++) PUSH(&own, points, ((OpenMid){v, v, 0.f}));
    for (uint32_t c = 0; c < g->corners.n; c++) { PUSH(&own, corners, ((OpenMid){c, c, 0.f})); PUSH(m, corner_at, g->corners.p[c]); }
    for (uint32_t t = 0; t < faces_of(g); t++) PUSH(&own, face, t);
    for (size_t i = 0; i < l.more.n; i++) PUSH(&own, points, ((OpenMid){from.p[i], from.p[i], 0.f}));
    for (size_t t = 0; t < l.tris.n; t++) {
        const uint32_t c = AT(corner_of, AT(at_of, t));
        PUSH(&own, face, AT(face_of, c));
        for (int k = 0; k < 3; k++) { const uint32_t v = l.tris.p[t].v[k], cv = AT(corner_of, v < n ? v : from.p[v - n]); PUSH(m, corner_at, v); PUSH(&own, corners, ((OpenMid){cv, cv, 0.f})); }
    }
    Mesh o = open_made(m, g, points, corners, corner_at, face); Floats inner = {0}; const Layer *had = mesh_layer(&o, "inner"); const size_t first = faces_of(g);
    for (size_t i = 0; i < l.more.n; i++) { o.at.p[n + i] = l.more.p[i]; if (like) PUSH(m, *like, from.p[i]); }
    for (size_t t = 0; t < faces_of(&o); t++) PUSH(m, inner, t >= first ? 1.f : had && had->by == BY_FACE && had->data.kind == OF_F32 ? had->data.f32.p[t] : 0.f);
    open_layer(m, &o, "inner", BY_FACE, (Data){.kind = OF_F32, .f32 = inner});
    mem_close(&own);
    return o;
}

static float told_as(float x) { return withinf(x / (float)OPEN_ROOM + 0.5f, 0.f, 1.f); }
static float meant_by(float x) { return (x - 0.5f) * (float)OPEN_ROOM; }
Mesh open_part(Mem *m, const Figure *f, Flags in, const OpenMarks *marks) {
    const Mesh *g = &f->mesh; Mem own; Mesh o; Ids to = {0}; V3s at = {0}; Tris tris = {0}; V2s uv = {0}; Floats inner = {0}, none = {0}, is[4] = {{0}};
    const Layer *laid = mesh_layer(g, "uv"); const bool has = laid && laid->by == BY_CORNER && laid->data.kind == OF_V2;
    mem_open(&own);
    const Ids same = open_same(&own, g->at); const OpenRings rings = open_rings(&own, g, same, in);
    SIZED(&own, to, g->at.n);
    FILL(to, UINT32_MAX);
    #define OF(v) ({ const uint32_t s_ = AT(same, v); if (AT(to, s_) == UINT32_MAX) { to.p[s_] = (uint32_t)at.n; PUSH(m, at, AT(g->at, s_)); } to.p[s_]; })
    for (size_t t = 0; t < in.n; t++) {
        if (!in.p[t]) continue;
        const uint32_t a = OF(AT(g->corners, t * 3)), b = OF(AT(g->corners, t * 3 + 1)), c = OF(AT(g->corners, t * 3 + 2));
        if (a == b || b == c || a == c) continue;
        PUSH(m, tris, ((Tri){{a, b, c}}));
        PUSH(m, inner, 0.f);
        for (size_t k = 0; k < 3; k++) PUSH(m, uv, has ? AT(laid->data.v2, t * 3 + k) : ((V2){{0.f, 0.f}}));
    }
    const size_t skin = at.n; Lid l = {0};
    for (size_t i = 0; i < rings.n; i++) { Ids r = back_round(&own, &rings.p[i]); for (size_t k = 0; k < r.n; k++) r.p[k] = OF(r.p[k]); lid(&own, at, &r, (uint32_t)skin, &l); }
    #undef OF
    for (size_t i = 0; i < l.more.n; i++) PUSH(m, at, l.more.p[i]);
    for (size_t i = 0; i < l.tris.n; i++) { PUSH(m, tris, l.tris.p[i]); PUSH(m, inner, 1.f); for (int k = 0; k < 3; k++) { const V3 p = AT(at, l.tris.p[i].v[k]); PUSH(m, uv, ((V2){{p.c[0] + p.c[1], p.c[2]}})); } }
    o = mesh_of_tris(m, at, tris);
    SIZED(m, none, tris.n);
    FILL(none, 0.f);
    open_layer(m, &o, "uv", BY_CORNER, (Data){.kind = OF_V2, .v2 = uv});
    open_layer(m, &o, "wear", BY_FACE, (Data){.kind = OF_F32, .f32 = none});
    open_layer(m, &o, "inner", BY_FACE, (Data){.kind = OF_F32, .f32 = inner});
    for (size_t v = 0; v < at.n; v++) { PUSH(m, is[0], v < skin ? 1.f : 0.f); for (int k = 0; k < 3; k++) PUSH(m, is[k + 1], told_as(at.p[v].c[k])); }
    for (int k = 0; k < 4; k++) open_layer(m, &o, rig_words(m, "%s", marks->is[k]), BY_POINT, (Data){.kind = OF_F32, .f32 = is[k]});
    mem_close(&own);
    return o;
}

// ---- and back
/// How far a place is from a line of points that closes, and the nearest place on it.
float open_ring_far(const V3s *r, V3 p, V3 *at) {
    float far = FLT_MAX;
    for (size_t i = 0; i < r->n; i++) {
        const V3 a = r->p[i], b = AT(*r, (i + 1) % r->n); const ToLine l = to_segment(p, a, b);
        if (l.far < far) { far = l.far; *at = lerp(a, b, l.along); }
    }
    return far;
}
static V3 middle(const V3s *r) { V3 c = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < r->n; i++) c = add(c, mul(r->p[i], 1.f / (float)r->n)); return c; }
float open_ring_wide(const V3s *r) { const V3 c = middle(r); float s = 0.f; for (size_t i = 0; i < r->n; i++) s += len(sub(r->p[i], c)) / (float)r->n; return s; }
/// Points of a changed part drawn back to where they were, the nearer to the ring it was cut along the more, so that it meets the skin it came out of.
static void drawn(const V3s *ring, float reach, V3s was, Flags own, V3s *at) {
    if (!(reach > 0.f)) reach = 1.2f * open_ring_wide(ring);
    if (!(reach > 0.f)) return;
    for (size_t v = 0; v < was.n; v++) {
        V3 on = {{0}}; const float d = AT(own, v) ? open_ring_far(ring, was.p[v], &on) : FLT_MAX; V3 *p = &AT(*at, v);
        if (d >= reach) continue;
        const float x = d / reach;
        // On the ring itself it is the very point that is there; a mark tells a place to some thousandths of a millimetre.
        if (d < 3e-5f) { float far = 1e-4f; *p = on; for (size_t i = 0; i < ring->n; i++) { const float e = len(sub(ring->p[i], was.p[v])); if (e < far) { far = e; *p = ring->p[i]; } } }
        else *p = lerp(was.p[v], *p, x * x * (3.f - 2.f * x));
    }
}

static const Floats *told(const Mesh *g, const char *name) { const Layer *l = mesh_layer(g, name); return l && l->by == BY_POINT && l->data.kind == OF_F32 ? &l->data.f32 : NULL; }
/// Where on a triangle's plane a place is, by its corners.
static void on_plane(V3 p, const Tri3 *t, float w[3]) {
    const V3 u = sub(t->p[1], t->p[0]), v = sub(t->p[2], t->p[0]), d = sub(p, t->p[0]); const double uu = (double)dot(u, u), uv = (double)dot(u, v), vv = (double)dot(v, v), du = (double)dot(d, u), dv = (double)dot(d, v), k = uu * vv - uv * uv;
    if (!(k > 1e-30)) { w[0] = 1.f; w[1] = w[2] = 0.f; return; }
    w[1] = (float)((vv * du - uv * dv) / k);
    w[2] = (float)((uu * dv - uv * du) / k);
    w[0] = 1.f - w[1] - w[2];
}
static void inside(float w[3]) { float s = 0.f; for (int k = 0; k < 3; k++) { w[k] = w[k] > 0.f ? leastf(w[k], 1.f) : 0.f; s += w[k]; } for (int k = 0; k < 3; k++) w[k] = s > 0.f ? w[k] / s : k ? 0.f : 1.f; }
typedef struct { V3 x, y, z; } Ways;
/// The ways of a triangle: along its first side, out of it, and the third.
static bool ways_of(const Tri3 *t, Ways *o) { const V3 n = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); o->x = unit(sub(t->p[1], t->p[0])); o->z = unit(n); o->y = cross(o->z, o->x); return len(o->x) > 0.5f && len(o->z) > 0.5f; }
static V3 turned_by(const Ways *a, const Ways *b, V3 d) { return add(add(mul(b->x, dot(d, a->x)), mul(b->y, dot(d, a->y))), mul(b->z, dot(d, a->z))); }
typedef struct { uint32_t v[3], t; } Three;
LIST(Three, Threes);
static int by_three(const void *a, const void *b) { return memcmp(a, b, sizeof(Three)); }
static Three three_of(const Mesh *g, const Ids *same, size_t t) {
    Three o = {{AT(*same, AT(g->corners, t * 3)), AT(*same, AT(g->corners, t * 3 + 1)), AT(*same, AT(g->corners, t * 3 + 2))}, (uint32_t)t};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (o.v[k] > o.v[k + 1]) { const uint32_t x = o.v[k]; o.v[k] = o.v[k + 1]; o.v[k + 1] = x; }
    return o;
}
/// What all pieces of work on one part share. `from`'s triangles in a tree; `of`: by face of the solid, which of those it is.
typedef struct { const Mesh *g, *was_; const Bvh *tree; const Threes *threes; const Ids *same; V3s was; Flags own, fresh; Ids of; } Back;
static uint32_t twin(const Back *w, uint32_t t, V3 way) {
    // Two sheets on one another, one the back of the other: the one that looks as it does.
    if (dot(open_face(w->was_, t), way) >= 0.f) return t;
    const Three is = three_of(w->was_, w->same, t); size_t lo = 0, hi = w->threes->n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (memcmp(w->threes->p[mid].v, is.v, sizeof is.v) < 0) lo = mid + 1; else hi = mid; }
    for (; lo < w->threes->n && !memcmp(w->threes->p[lo].v, is.v, sizeof is.v); lo++) if (dot(open_face(w->was_, w->threes->p[lo].t), way) > 0.f) return w->threes->p[lo].t;
    return t;
}
static void find_some(void *of, size_t from, size_t to) {
    Back *w = of;
    for (size_t t = from; t < to; t++) {
        if (AT(w->fresh, t)) continue;
        const uint32_t *v = &AT(w->g->corners, t * 3 + 2) - 2; const V3 a = AT(w->was, v[0]), b = AT(w->was, v[1]), c = AT(w->was, v[2]); Near n;
        if (bvh_nearest(w->tree, mul(add(add(a, b), c), 1.f / 3.f), FLT_MAX, &n)) AT(w->of, t) = twin(w, n.tri, cross(sub(b, a), sub(c, a)));
    }
}
typedef struct { uint32_t t; float w[3]; } Spot;
typedef struct { const Back *b; const Mesh *now; Ids one; const Bvh *skin; const Ids *skin_of; Spot *at; } Spots;
static void spots_some(void *of, size_t from, size_t to) {
    Spots *w = of; const Mesh *g = w->b->was_;
    for (size_t v = from; v < to; v++) {
        Spot o = {0}; Near n; V3 p = AT(w->b->was, v); const uint32_t one = AT(w->one, v); bool found = false;
        if (one == UINT32_MAX) {
            // New skin hangs on what is nearest to it now.
            if (w->skin && bvh_nearest(w->skin, AT(w->now->at, v), FLT_MAX, &n)) {
                float k[3]; const Tri3 is = open_tri(w->now, AT(*w->skin_of, n.tri)); const uint32_t *c = &AT(w->now->corners, (size_t)AT(*w->skin_of, n.tri) * 3 + 2) - 2;
                on_plane(n.at, &is, k); inside(k);
                p = add(add(mul(AT(w->b->was, c[0]), k[0]), mul(AT(w->b->was, c[1]), k[1])), mul(AT(w->b->was, c[2]), k[2]));
            }
        } else {
            o.t = AT(w->b->of, one);
            const Tri3 is = open_tri(g, o.t);
            on_plane(p, &is, o.w);
            found = o.w[0] > -0.02f && o.w[1] > -0.02f && o.w[2] > -0.02f;
        }
        if (!found && bvh_nearest(w->b->tree, p, FLT_MAX, &n)) { const Tri3 is = open_tri(g, n.tri); o.t = n.tri; on_plane(n.at, &is, o.w); }
        inside(o.w);
        w->at[v] = o;
    }
}
OpenWhy open_back(Mem *m, const Mesh *solid, const Figure *from, const OpenMarks *marks, const Xf *by, const V3s *rings, size_t many, float reach, unsigned threads, OpenSkin *out) {
    Mem own; Mesh g = *solid; const Mesh *was = &from->mesh; const size_t tris_was = faces_of(was); const Floats *is[4]; V3s at = {0};
    *out = (OpenSkin){0};
    mem_open(&own);
    if (g.corners.n != faces_of(&g) * 3) g = mesh_triangulate(&own, &g);
    for (int k = 0; k < 4; k++) if (!(is[k] = told(&g, marks->is[k]))) { mem_close(&own); return "nothing of it was taken from this body"; }
    if (!faces_of(&g) || !tris_was || was->corners.n != tris_was * 3) { mem_close(&own); return "there is nothing left of it"; }
    const size_t tris = faces_of(&g), points = g.at.n; const Layer *cut = mesh_layer(&g, "inner"); const bool inner = cut && cut->by == BY_FACE && cut->data.kind == OF_F32;
    Back w = {.g = &g, .was_ = was}; const Ids same = open_same(&own, was->at); Threes threes = {0}; size_t old = 0;
    SIZED(m, w.was, points); SIZED(m, w.own, points); SIZED(m, w.fresh, tris); SIZED(&own, w.of, tris);
    for (size_t v = 0; v < points; v++) { w.own.p[v] = AT(*is[0], v) >= 0.5f; for (int k = 0; k < 3; k++) w.was.p[v].c[k] = meant_by(AT(*is[k + 1], v)); }
    g.at = COPY_OF(&own, g.at);
    if (by) for (size_t v = 0; v < points; v++) g.at.p[v] = xf_point(by, g.at.p[v]);
    for (size_t i = 0; i < many; i++) drawn(&rings[i], reach, w.was, w.own, &g.at);
    for (size_t t = 0; t < tris; t++) {
        int n = 0; for (size_t k = 0; k < 3; k++) n += AT(w.own, AT(g.corners, t * 3 + k));
        w.fresh.p[t] = (inner && AT(cut->data.f32, t) > 0.5f) || n < 2;
        w.of.p[t] = 0;
        old += !w.fresh.p[t];
    }
    if (!old) { mem_close(&own); return "nothing of its old skin is left"; }
    for (size_t t = 0; t < tris_was; t++) PUSH(&own, threes, three_of(was, &same, t));
    if (threes.n) qsort(threes.p, threes.n, sizeof *threes.p, by_three);
    const Bvh tree = bvh_new(&own, mesh_tri3s(&own, was->at, was->corners), threads);
    w.tree = &tree; w.threes = &threes; w.same = &same;
    share(tris, 512, threads, find_some, &w);

    // ---- by point: what holds it, which shapes move it
    Ids one = {0}, skin_of = {0}; Tri3s skin = {0}; Spot *spots; size_t cap = 0;
    SIZED(&own, one, points);
    FILL(one, UINT32_MAX);
    for (size_t t = 0; t < tris; t++) if (!w.fresh.p[t]) { PUSH(&own, skin_of, (uint32_t)t); PUSH(&own, skin, open_tri(&g, t)); for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(g.corners, t * 3 + k); if (AT(w.own, v) && AT(one, v) == UINT32_MAX) one.p[v] = (uint32_t)t; } }
    const Bvh now = bvh_new(&own, skin, threads);
    spots = mem_grow(&own, NULL, &cap, points, sizeof *spots);
    Spots s = {&w, &g, one, &now, &skin_of, spots};
    share(points, 1024, threads, spots_some, &s);
    SIZED(m, out->skin, points);
    for (size_t v = 0; v < points; v++) {
        const uint32_t *c = &AT(was->corners, (size_t)spots[v].t * 3 + 2) - 2; const float *k = spots[v].w; const float ab = k[0] + k[1];
        const Hang two = open_hang_mixed(&AT(from->skin, c[0]), &AT(from->skin, c[1]), ab > 0.f ? k[1] / ab : 0.f);
        out->skin.p[v] = open_hang_mixed(&two, &AT(from->skin, c[2]), k[2]);
    }
    // ---- how each face is turned since, and the ways of its corners
    Ways *a = NULL, *b = NULL; size_t ca = 0, cb = 0; Flags turns = {0}; V3s normal = {0}; V2s uv = {0};
    a = mem_grow(&own, NULL, &ca, tris, sizeof *a); b = mem_grow(&own, NULL, &cb, tris, sizeof *b);
    SIZED(&own, turns, tris);
    for (size_t t = 0; t < tris; t++) {
        const uint32_t *v = &AT(g.corners, t * 3 + 2) - 2; const Tri3 then = {{AT(w.was, v[0]), AT(w.was, v[1]), AT(w.was, v[2])}}, is_ = open_tri(&g, t);
        turns.p[t] = !w.fresh.p[t] && ways_of(&then, &a[t]) && ways_of(&is_, &b[t]);
    }
    const Layer *ln = mesh_layer(was, "normal"), *lu = mesh_layer(was, "uv"); const bool has_n = ln && ln->by == BY_CORNER && ln->data.kind == OF_V3, has_uv = lu && lu->by == BY_CORNER && lu->data.kind == OF_V2;
    SIZED(m, normal, tris * 3); SIZED(m, uv, tris * 3);
    V3s before = {0};                                         // as it faced then, by corner: like ones at a point go on being one
    SIZED(&own, before, tris * 3);
    for (size_t t = 0; t < tris; t++) {
        const uint32_t f0 = w.of.p[t], *v = &AT(g.corners, t * 3 + 2) - 2; const V3 out_ = open_face(&g, t); const float big = len(out_); const int side = fabsf(out_.c[0]) > fabsf(out_.c[1]) ? (fabsf(out_.c[0]) > fabsf(out_.c[2]) ? 0 : 2) : fabsf(out_.c[1]) > fabsf(out_.c[2]) ? 1 : 2;
        for (size_t k = 0; k < 3; k++) {
            const V3 p = AT(g.at, v[k]); V3 n = unit(out_);
            normal.p[t * 3 + k] = mul(n, big);
            before.p[t * 3 + k] = v3(0.f, 0.f, 0.f);
            uv.p[t * 3 + k] = (V2){{side == 0 ? p.c[1] : p.c[0], side == 2 ? p.c[1] : p.c[2]}};
            if (w.fresh.p[t]) continue;
            float x[3]; const Tri3 of = open_tri(was, f0);
            on_plane(AT(w.was, v[k]), &of, x);
            // A little past its edge its picture goes on as it does within, so that no seam is drawn together; farther off it is as at the edge.
            float y[3] = {x[0], x[1], x[2]};
            if (x[0] < -0.5f || x[1] < -0.5f || x[2] < -0.5f) inside(y);
            if (has_uv) for (int c = 0; c < 2; c++) { float u = 0.f; for (size_t j = 0; j < 3; j++) u += AT(lu->data.v2, (size_t)f0 * 3 + j).c[c] * y[j]; uv.p[t * 3 + k].c[c] = u; }
            if (!has_n || !turns.p[t]) continue;
            inside(x);
            V3 d = v3(0.f, 0.f, 0.f);
            for (size_t j = 0; j < 3; j++) d = add(d, mul(AT(ln->data.v3, (size_t)f0 * 3 + j), x[j]));
            d = unit(d);
            before.p[t * 3 + k] = d;
            normal.p[t * 3 + k] = mul(unit(turned_by(&a[t], &b[t], d)), big);
        }
    }
    // Corners of one point that faced alike do so again.
    Ids start = {0}, list = {0};
    SIZED(&own, start, points + 1);
    FILL(start, 0);
    for (size_t c = 0; c < tris * 3; c++) AT(start, AT(g.corners, c) + 1)++;
    for (size_t v = 0; v < points; v++) start.p[v + 1] += start.p[v];
    SIZED(&own, list, tris * 3);
    Ids next = COPY_OF(&own, start);
    for (size_t c = 0; c < tris * 3; c++) list.p[AT(next, g.corners.p[c])++] = (uint32_t)c;
    V3s even = {0};
    SIZED(m, even, tris * 3);
    for (size_t v = 0; v < points; v++) for (uint32_t i = start.p[v]; i < start.p[v + 1]; i++) {
        const uint32_t c = list.p[i]; V3 sum = v3(0.f, 0.f, 0.f); const bool fresh = w.fresh.p[c / 3] != 0, had = len(before.p[c]) > 0.5f;
        for (uint32_t j = start.p[v]; j < start.p[v + 1]; j++) {
            const uint32_t d = list.p[j];
            if (d == c || (!fresh && had && dot(before.p[c], before.p[d]) > 0.995f) || (fresh && w.fresh.p[d / 3] && dot(unit(normal.p[c]), unit(normal.p[d])) > 0.8f)) sum = add(sum, normal.p[d]);
        }
        even.p[c] = unit(sum);
    }
    // ---- its layers, those the body has
    OpenMids mids = {0}; Ids face = {0};
    for (size_t t = 0; t < tris; t++) {
        uint32_t f0 = w.of.p[t];
        if (w.fresh.p[t]) { const Spot *x = &spots[AT(g.corners, t * 3)]; f0 = x->t; }
        PUSH(&own, face, f0);
        for (size_t k = 0; k < 3; k++) {
            // The corner of its old face nearest to it, for what is not worked out below.
            size_t near = 0; float far = FLT_MAX;
            for (size_t j = 0; j < 3; j++) { const float d = len(sub(AT(was->at, AT(was->corners, (size_t)f0 * 3 + j)), AT(w.was, AT(g.corners, t * 3 + k)))); if (d < far) { far = d; near = j; } }
            PUSH(&own, mids, ((OpenMid){f0 * 3 + (uint32_t)near, f0 * 3 + (uint32_t)near, 0.f}));
        }
    }
    out->mesh.at = COPY_OF(m, g.at);
    out->mesh.corners = COPY_OF(m, g.corners);
    SIZED(m, out->mesh.from, tris + 1);
    for (size_t t = 0; t <= tris; t++) out->mesh.from.p[t] = (uint32_t)t * 3;
    for (size_t i = 0; i < was->layers.n; i++) {
        const Layer *l = &was->layers.p[i]; Layer n = {l->name, l->by, {0}};
        if (l == ln && has_n) n.data = (Data){.kind = OF_V3, .v3 = even};
        else if (l == lu && has_uv) n.data = (Data){.kind = OF_V2, .v2 = uv};
        else if (l->by == BY_FACE) {
            n.data = data_pick(m, &l->data, face);
            const uint32_t new_ = !strcmp(l->name, "mat") ? (uint32_t)from->mats.n : !strcmp(l->name, "named") ? (uint32_t)from->named.n : UINT32_MAX;
            if (new_ != UINT32_MAX && l->data.kind == OF_U32) for (size_t t = 0; t < tris; t++) if (w.fresh.p[t]) n.data.u32.p[t] = new_;
        } else if (l->by == BY_CORNER) {
            n.data = open_mixed(m, &l->data, mids);
            if (l->data.kind == OF_RGBA8) for (size_t c = 0; c < tris * 3; c++) if (!w.fresh.p[c / 3]) {
                float x[3]; const uint32_t f0 = w.of.p[c / 3]; const Tri3 of = open_tri(was, f0);
                on_plane(AT(w.was, g.corners.p[c]), &of, x); inside(x);
                for (int k = 0; k < 4; k++) { float y = 0.f; for (size_t j = 0; j < 3; j++) y += (float)AT(l->data.rgba, (size_t)f0 * 3 + j).c[k] * x[j]; n.data.rgba.p[c].c[k] = (uint8_t)withinf(roundf(y), 0.f, 255.f); }
            }
        } else {
            OpenMids two = {0}, three = {0};
            // Three corners mixed two at a time.
            for (size_t v = 0; v < points; v++) { const uint32_t *c = &AT(was->corners, (size_t)spots[v].t * 3 + 2) - 2; const float *k = spots[v].w, ab = k[0] + k[1]; PUSH(&own, two, ((OpenMid){c[0], c[1], ab > 0.f ? k[1] / ab : 0.f})); }
            const Data half = open_mixed(&own, &l->data, two); Data all = {.kind = half.kind}; Ids lone = {0};
            for (size_t v = 0; v < points; v++) PUSH(&own, lone, AT(was->corners, (size_t)spots[v].t * 3 + 2));
            const Data rest = data_pick(&own, &l->data, lone); Mesh pair = {0};
            (void)pair; (void)all;
            // `half` and `rest` one after another in one list, so that one is mixed with the other.
            Mesh x = {0}, y = {0};
            SIZED(&own, at, points);
            x.at = at; y.at = at;
            open_layer(&own, &x, "of", BY_POINT, half); open_layer(&own, &y, "of", BY_POINT, rest);
            mesh_add(&own, &x, &y);
            for (size_t v = 0; v < points; v++) PUSH(&own, three, ((OpenMid){(uint32_t)v, (uint32_t)(points + v), spots[v].w[2]}));
            n.data = open_mixed(m, &x.layers.p[0].data, three);
        }
        PUSH(m, out->mesh.layers, n);
    }
    // ---- the shapes of a face go as far and as they are turned now
    V3s moved = {0}; Ways *pa = NULL, *pb = NULL; size_t cp = 0, cq = 0; Flags pt = {0};
    pa = mem_grow(&own, NULL, &cp, points, sizeof *pa); pb = mem_grow(&own, NULL, &cq, points, sizeof *pb);
    SIZED(&own, pt, points);
    for (size_t v = 0; v < points; v++) { pt.p[v] = one.p[v] != UINT32_MAX && turns.p[one.p[v]]; if (pt.p[v]) { pa[v] = a[one.p[v]]; pb[v] = b[one.p[v]]; } }
    SIZED(&own, moved, was->at.n);
    double then = 0., since = 0.;
    for (size_t t = 0; t < tris; t++) if (!w.fresh.p[t]) { const uint32_t *v = &AT(g.corners, t * 3 + 2) - 2; const V3 x = AT(w.was, v[0]); then += (double)len(cross(sub(AT(w.was, v[1]), x), sub(AT(w.was, v[2]), x))); since += (double)len(open_face(&g, t)); }
    const float large = then > 0. ? (float)sqrt(since / then) : 1.f;
    for (size_t i = 0; i < from->morphs.n; i++) {
        Morph x = {from->morphs.p[i].name, {0}}; const MoveList *l = &from->morphs.p[i].moves;
        FILL(moved, v3(0.f, 0.f, 0.f));
        for (size_t k = 0; k < l->n; k++) AT(moved, l->p[k].v) = l->p[k].by;
        for (size_t v = 0; l->n && v < points; v++) {
            const uint32_t *c = &AT(was->corners, (size_t)spots[v].t * 3 + 2) - 2; const float *k = spots[v].w;
            V3 d = add(add(mul(AT(moved, c[0]), k[0]), mul(AT(moved, c[1]), k[1])), mul(AT(moved, c[2]), k[2]));
            if (pt.p[v]) d = turned_by(&pa[v], &pb[v], d);
            d = mul(d, large);
            if (len(d) > 1e-6f) PUSH(m, x.moves, ((Move){(uint32_t)v, d}));
        }
        PUSH(m, out->morphs, x);
    }
    out->was = w.was; out->own = w.own; out->fresh = w.fresh;
    mem_close(&own);
    return NULL;
}
OpenWhy open_thinned(Mem *m, const Mesh *from, Flags in, Mesh *solid) {
    const double finer = 4., few = 4000.;
    double had = 0., now = 0.; size_t n = 0; Mesh less; const char *why;
    for (size_t t = 0; t < in.n; t++) if (in.p[t]) { n++; had += (double)len(open_face(from, t)); }
    const Mesh g = mesh_triangulate(m, solid);
    for (size_t t = 0; t < faces_of(&g); t++) now += (double)len(open_face(&g, t));
    const double most_ = most((double)n * finer * (had > 0. ? now / had : 1.), few);
    if ((double)faces_of(&g) < 1.5 * most_) return NULL;
    if ((why = solid_fewer(m, &g, (size_t)most_, 0.f, &less))) return why;
    *solid = less;
    return NULL;
}
