// What a tailor puts on a garment once it is sewn: cuffs, a waistband, a placket, pockets and their flaps, a collar folded over, a hood let
// down. Each is worked out on the garment as it lies, after it fell, and lies on it exactly: a pocket is cut out of the garment's own
// triangles. src/cloth/trim.rs in C; stuff.c has what is of a material of its own.
#include "cloth/make.h"

static const float MOSTF = 3.40282347e38f, RAMP = 0.012f;

// ------------------------------------------------------------------ the body's own measures, for where things go

Why trim_bones(Mem *m, const TrimOn *l, TrimBones *o) {
    if (!l->body) return "pockets, a hood and a belt find their places by the body's bones, and what this is worn on has none";
    Pose g = rig_stands(m, l->body);
    D3 neck, head;
    *o = (TrimBones){.m = m, .names = COPY_OF(m, moved_plains(m, l->body))};
    for (size_t i = 0; i < o->names.n; i++) PUSH(m, o->at, AT(g, i).t);
    // A body with no bone for its neck has it where the garment was cut by. Of two of one name it is the last here.
    if (moved_find(o->names, "neck_01") == NO_BONE && cloth_throat(o->names, g, &neck, &head)) { PUSH(m, o->names, "neck_01"); PUSH(m, o->at, thin3(neck)); }
    return NULL;
}
Why trim_bone(const TrimBones *b, const char *name, V3 *out) {
    for (size_t i = b->names.n; i-- > 0;) if (named(AT(b->names, i), name)) { *out = AT(b->at, i); return NULL; }
    return cloth_why(b->m, "this needs the bone %s, and the body has none by that name or a like one", name);
}
/// How large it is beside a grown person.
Why trim_size(const TrimBones *b, float *out) {
    V3 neck, foot;
    PLACED(trim_bone(b, "neck_01", &neck));
    PLACED(trim_bone(b, "foot_l", &foot));
    *out = withinf((neck.c[2] - foot.c[2]) / 1.4f, 0.2f, 4.f);
    return NULL;
}

// ------------------------------------------------------------------ a patch

TrimPatch trim_patch(const TrimSheet *s, Flags keep) {
    Mem *m = s->m;
    TrimPatch p = {0};
    Ids to = {0};
    SIZED(m, to, s->n.n);
    FILL(to, NOT_ONE);
    for (size_t t = 0; t < s->tris.n; t++) if (AT(keep, t)) {
        Tri own;
        for (int k = 0; k < 3; k++) {
            uint32_t v = AT(s->tris, t).v[k];
            if (AT(to, v) == NOT_ONE) {
                AT(to, v) = (uint32_t)p.at.n;
                PUSH(m, p.at, AT(s->l->sheet->at, v));
                PUSH(m, p.n, AT(s->n, v));
                PUSH(m, p.base, AT(s->l->half, v));
                PUSH(m, p.high, 0.f);
                PUSH(m, p.rim, AT(s->rim, v));
            }
            own.v[k] = AT(to, v);
        }
        PUSH(m, p.tris, own);
        PUSH(m, p.uv, ((Uv3){{AT(s->uv, t * 3), AT(s->uv, t * 3 + 1), AT(s->uv, t * 3 + 2)}}));
    }
    return p;
}
typedef struct { uint32_t v; V2 u; } Corner;
static V2 between2(V2 a, V2 b, float x) { return (V2){{a.c[0] + (b.c[0] - a.c[0]) * x, a.c[1] + (b.c[1] - a.c[1]) * x}}; }
void trim_cut(Mem *m, TrimPatch *p, TrimAsk ask, const void *of, float less, bool drop) {
    Tris old = p->tris;
    Uv3s uvs = p->uv;
    p->tris = (Tris){0};
    p->uv = (Uv3s){0};
    Book new_ = book_of(m, 64);
    Floats share_ = {0};
    size_t first = p->at.n;
    for (size_t t = 0; t < old.n; t++) {
        Tri v = AT(old, t);
        Uv3 u = AT(uvs, t);
        float d[3];
        for (int k = 0; k < 3; k++) { d[k] = ask(of, AT(p->at, v.v[k]), u.p[k]) - less; if (fabsf(d[k]) < 2e-5f) d[k] = 0.f; }
        bool up = d[0] >= 0.f && d[1] >= 0.f && d[2] >= 0.f, down = d[0] <= 0.f && d[1] <= 0.f && d[2] <= 0.f;
        if (up || down) {
            if (!drop || d[0] > 0.f || d[1] > 0.f || d[2] > 0.f) { PUSH(m, p->tris, v); PUSH(m, p->uv, u); }
            continue;
        }
        Corner part[2][6];
        size_t n[2] = {0, 0};
        for (int k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            if (d[k] >= 0.f) part[0][n[0]++] = (Corner){v.v[k], u.p[k]};
            if (d[k] <= 0.f) part[1][n[1]++] = (Corner){v.v[k], u.p[k]};
            if (!(d[k] * d[j] < 0.f)) continue;
            bool flip = v.v[k] > v.v[j];
            uint32_t a = v.v[flip ? j : k], b = v.v[flip ? k : j], *is = book_at(&new_, way_key(a, b));
            V2 ua = u.p[flip ? j : k], ub = u.p[flip ? k : j];
            if (*is == NOT_ONE) {
                // Where along it: what is measured need not be straight.
                V3 pa = AT(p->at, a), pb = AT(p->at, b);
                bool low = ask(of, pa, ua) - less < 0.f;
                float lo = 0.f, hi = 1.f;
                for (int i = 0; i < 14; i++) { float x = (lo + hi) / 2.f; if ((ask(of, lerp(pa, pb, x), between2(ua, ub, x)) - less < 0.f) == low) lo = x; else hi = x; }
                float x = (lo + hi) / 2.f, base = AT(p->base, a) + (AT(p->base, b) - AT(p->base, a)) * x, high = AT(p->high, a) + (AT(p->high, b) - AT(p->high, a)) * x;
                V3 n_ = lerp(AT(p->n, a), AT(p->n, b), x);
                uint8_t rim = AT(p->rim, a) && AT(p->rim, b);
                *is = (uint32_t)p->at.n;
                PUSH(m, p->at, lerp(pa, pb, x));
                PUSH(m, p->n, n_);
                PUSH(m, p->base, base);
                PUSH(m, p->high, high);
                PUSH(m, p->rim, rim);
                PUSH(m, share_, x);
            }
            Corner c = {*is, between2(ua, ub, AT(share_, *is - first))};
            part[0][n[0]++] = c;
            part[1][n[1]++] = c;
        }
        for (int i = 0; i < (drop ? 1 : 2); i++) for (size_t k = 2; k < n[i]; k++) {
            const Corner *c = part[i];
            PUSH(m, p->tris, ((Tri){{c[0].v, c[k - 1].v, c[k].v}}));
            PUSH(m, p->uv, ((Uv3){{c[0].u, c[k - 1].u, c[k].u}}));
        }
    }
}
void trim_lift(TrimPatch *p, TrimAsk ask, const void *of) {
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) { uint32_t v = AT(p->tris, t).v[k]; AT(p->high, v) = ask(of, AT(p->at, v), AT(p->uv, t).p[k]); }
}
typedef struct { uint32_t v[2]; V2 u[2]; size_t n; } Side;
LIST(Side, Sides);
static bool none3(V3 a) { return a.c[0] == 0.f && a.c[1] == 0.f && a.c[2] == 0.f; }
/// Its outer side and the wall round it, down into the garment, or over the garment's own edge.
Mesh trim_mesh(Mem *m, const TrimPatch *p, float t) {
    Sides all = {0};
    Book sides = book_of(m, p->tris.n * 2);
    for (size_t i = 0; i < p->tris.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(p->tris, i).v[k], b = AT(p->tris, i).v[(k + 1) % 3], *is = book_at(&sides, side_key(a, b));
        if (*is == NOT_ONE) { *is = (uint32_t)all.n; PUSH(m, all, ((Side){{a, b}, {AT(p->uv, i).p[k], AT(p->uv, i).p[(k + 1) % 3]}, 0})); }
        AT(all, *is).n++;
    }
    // Past the garment's edge by a hair, so that the two do not flicker.
    V3s out = {0}, at = {0};
    ZEROED(m, out, p->at.n);
    for (size_t e = 0; e < all.n; e++) {
        Side s = AT(all, e);
        uint32_t i = s.v[0], j = s.v[1];
        if (s.n != 1 || !AT(p->rim, i) || !AT(p->rim, j)) continue;
        V3 d = cross(sub(AT(p->at, j), AT(p->at, i)), AT(p->n, i));
        AT(out, i) = add(AT(out, i), d);
        AT(out, j) = add(AT(out, j), d);
    }
    for (size_t v = 0; v < p->at.n; v++) PUSH(m, at, add(add(AT(p->at, v), mul(unit(AT(p->n, v)), AT(p->base, v) + AT(p->high, v))), mul(unit(AT(out, v)), none3(AT(out, v)) ? 0.f : 0.001f)));
    Tris tris = COPY_OF(m, p->tris);
    V2s uv = {0};
    for (size_t i = 0; i < p->uv.n; i++) for (int k = 0; k < 3; k++) PUSH(m, uv, AT(p->uv, i).p[k]);
    size_t front = tris.n;
    Ids low = {0};
    SIZED(m, low, p->at.n);
    FILL(low, NOT_ONE);
    for (size_t e = 0; e < all.n; e++) {
        Side s = AT(all, e);
        if (s.n != 1) continue;
        uint32_t c[2];
        for (int k = 0; k < 2; k++) {
            uint32_t i = s.v[k];
            if (AT(low, i) == NOT_ONE) {
                bool edge = !none3(AT(out, i));
                float deep = edge ? -AT(p->base, i) - 0.0006f : AT(p->base, i) - t * 0.4f;
                AT(low, i) = (uint32_t)at.n;
                PUSH(m, at, add(add(AT(p->at, i), mul(unit(AT(p->n, i)), deep)), mul(unit(AT(out, i)), edge ? 0.001f : 0.f)));
            }
            c[k] = AT(low, i);
        }
        PUSH(m, tris, ((Tri){{s.v[1], s.v[0], c[0]}}));
        PUSH(m, tris, ((Tri){{s.v[1], c[0], c[1]}}));
        const int on[6] = {1, 0, 0, 1, 0, 1};
        for (int k = 0; k < 6; k++) PUSH(m, uv, s.u[on[k]]);
    }
    Mesh raw = mesh_of_tris(m, at, tris), o = mesh_compact(m, &raw);
    cloth_uv(m, &o, uv);
    Floats wear = {0}, soft = {0}, work = {0};
    Ids worn = {0};
    for (size_t f = 0; f < tris.n; f++) {
        PUSH(m, wear, f >= front ? 1.f : 0.f);
        PUSH(m, soft, f < front ? 1.f : 2.f);
        PUSH(m, work, f < front ? PATCH + 0.0025f : 0.f);
        PUSH(m, worn, f >= front);
    }
    cloth_by_face(m, &o, "wear", wear);
    cloth_all_faces(m, &o, "inner", 0.f);
    cloth_by_face(m, &o, "soft", soft);
    cloth_by_face(m, &o, SEWN, work);
    Data d = {.kind = OF_U32, .u32 = worn};
    (void)mesh_set(m, &o, "worn", BY_FACE, &d);
    return o;
}
/// From 0.3 at a patch's edge to 1 a rounded edge's width in; from nothing for a ramp.
float trim_rounded(float inside, float edge) { float x = withinf(inside / edge, 0.f, 1.f); return edge > TRIM_EDGE ? x : 0.3f + 0.7f * (x * (2.f - x)); }
float trim_from_line(V3s l, V3 p) {
    float o = MOSTF;
    for (size_t i = 0; i + 1 < l.n; i++) {
        V3 a = AT(l, i), d = sub(AT(l, i + 1), a);
        float x = withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f);
        o = leastf(o, len(sub(p, add(a, mul(d, x)))));
    }
    return o;
}
TrimLines trim_lines(const TrimSheet *s, const char *name) {
    TrimLines o = {0};
    const ClothPattern *p = s->l->pattern;
    for (size_t i = 0; i < p->lines.n; i++) {
        ClothLine l = AT(p->lines, i);
        if (!named(l.name, name) || l.v.n < 2) continue;
        V3s at = {0};
        for (size_t k = 0; k < l.v.n + l.closed; k++) PUSH(s->m, at, thin3(AT(p->at, AT(l.v, k % l.v.n))));
        PUSH(s->m, o, at);
    }
    return o;
}

// ------------------------------------------------------------------ the sheet

typedef struct { int32_t k[4]; uint32_t v; bool is; } Place4;
LIST(Place4, Place4s);
static size_t place4(const Place4s *t, const int32_t k[4]) {
    uint64_t h = 0;
    for (int i = 0; i < 4; i++) h = (h ^ (uint32_t)k[i]) * 0x9E3779B97F4A7C15u;
    size_t at = (size_t)(h >> 20) & (t->n - 1);
    while (AT(*t, at).is && memcmp(AT(*t, at).k, k, sizeof(int32_t) * 4)) at = (at + 1) & (t->n - 1);
    return at;
}
static int32_t whole32(float x) { int64_t w = whole((double)x); return w > INT32_MAX ? INT32_MAX : w < INT32_MIN ? INT32_MIN : (int32_t)w; }
static uint32_t root_of(Ids w, uint32_t i) { while (AT(w, i) != i) { AT(w, i) = AT(w, AT(w, i)); i = AT(w, i); } return i; }
TrimSheet trim_sheet(Mem *m, const TrimOn *l, float edge) {
    const Mesh *sheet = l->sheet;
    TrimSheet s = {.m = m, .l = l, .uv = uv_of(sheet), .edge = edge, .off = -MOSTF};
    size_t n = faces_of(sheet), room = 16;
    for (size_t t = 0; t < n; t++) PUSH(m, s.tris, ((Tri){{AT(sheet->corners, t * 3), AT(sheet->corners, t * 3 + 1), AT(sheet->corners, t * 3 + 2)}}));
    for (size_t c = 0; c < n * 3; c++) s.off = mostf(s.off, AT(s.uv, c).c[0]);
    // Triangles that share a side in the flat pattern are of one piece.
    Ids up = {0};
    Place4s met = {0};
    while (room < n * 6) room *= 2;
    ZEROED(m, met, room);
    for (size_t t = 0; t < n; t++) PUSH(m, up, (uint32_t)t);
    for (size_t t = 0; t < n; t++) for (size_t k = 0; k < 3; k++) {
        V2 a = AT(s.uv, t * 3 + k), b = AT(s.uv, t * 3 + (k + 1) % 3);
        const int32_t q[6] = {whole32(roundf(a.c[0] * 1e4f)), whole32(roundf(a.c[1] * 1e4f)), whole32(roundf(b.c[0] * 1e4f)), whole32(roundf(b.c[1] * 1e4f)), whole32(roundf(a.c[0] * 1e4f)), whole32(roundf(a.c[1] * 1e4f))};
        const Place4 *o = &AT(met, place4(&met, q + 2));
        if (o->is) { uint32_t x = root_of(up, (uint32_t)t), y = root_of(up, o->v); AT(up, high_of(x, y)) = low_of(x, y); continue; }
        Place4 *own = &AT(met, place4(&met, q));
        memcpy(own->k, q, sizeof own->k);
        own->v = (uint32_t)t;
        own->is = true;
    }
    for (size_t t = 0; t < n; t++) PUSH(m, s.piece, root_of(up, (uint32_t)t));
    s.n = rig_smooth_normals(m, sheet);
    s.tree = bvh_new(m, mesh_tri3s(m, sheet->at, sheet->corners), l->threads);
    ZEROED(m, s.rim, sheet->at.n);
    EdgeMap e = edges_of(m, sheet, l->threads);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, sheet, i) == EDGE_OPEN) AT(s.rim, AT(e.ends, i).v[0]) = AT(s.rim, AT(e.ends, i).v[1]) = 1;
    return s;
}
static Tri3 tri_at(const TrimSheet *s, size_t t) { Tri v = AT(s->tris, t); return (Tri3){{AT(s->l->sheet->at, v.v[0]), AT(s->l->sheet->at, v.v[1]), AT(s->l->sheet->at, v.v[2])}}; }
static void shares(const Tri3 *v, V3 p, float o[3]) {
    V3 a = v->p[0], b = v->p[1], c = v->p[2], n = cross(sub(b, a), sub(c, a));
    float all = mostf(dot(n, n), 1e-20f);
    o[0] = dot(cross(sub(b, p), sub(c, p)), n) / all;
    o[1] = dot(cross(sub(c, p), sub(a, p)), n) / all;
    o[2] = dot(cross(sub(a, p), sub(b, p)), n) / all;
}
Spot trim_place(const TrimSheet *s, size_t tri, V3 p) {
    Tri3 v = tri_at(s, tri);
    float by[3];
    shares(&v, p, by);
    Spot o = {tri, p, {{0.f, 0.f}}};
    const V2 *u = SPAN(s->uv, tri * 3, 3);
    for (int k = 0; k < 2; k++) o.uv.c[k] = -0.f + u[0].c[k] * by[0] + u[1].c[k] * by[1] + u[2].c[k] * by[2];
    return o;
}
/// Where a ray meets its outer side first.
bool trim_hit(const TrimSheet *s, V3 o, V3 d, Spot *out) {
    for (int i = 0; i < 8; i++) {
        Hit h;
        if (!bvh_ray(&s->tree, o, d, 3.f, &h)) return false;
        V3 p = add(o, mul(d, h.t));
        const Tri3 *t = &AT(s->tree.tris, h.tri);
        if (dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), d) < 0.f) { *out = trim_place(s, h.tri, p); return true; }
        o = add(p, mul(d, 1e-4f));
    }
    return false;
}
bool trim_nearest(const TrimSheet *s, V3 p, Spot *out) {
    Near n;
    if (!bvh_nearest(&s->tree, p, 1.f, &n)) return false;
    *out = trim_place(s, n.tri, n.at);
    return true;
}
/// How the flat cloth lies about a place: the way that goes up in space, in its own two numbers.
V2 trim_upright(const TrimSheet *s, const Spot *p) {
    float sum[2] = {0.f, 0.f};
    for (size_t t = 0; t < s->tris.n; t++) {
        if (AT(s->piece, t) != AT(s->piece, p->tri)) continue;
        Tri3 v = tri_at(s, t);
        if (len(sub(mul(add(add(v.p[0], v.p[1]), v.p[2]), 1.f / 3.f), p->at)) > 0.07f) continue;
        V2 i = AT(s->uv, t * 3), j = AT(s->uv, t * 3 + 1), k = AT(s->uv, t * 3 + 2);
        // The slope of the height over the flat cloth.
        float e[2] = {j.c[0] - i.c[0], j.c[1] - i.c[1]}, f[2] = {k.c[0] - i.c[0], k.c[1] - i.c[1]}, area = e[0] * f[1] - e[1] * f[0];
        if (fabsf(area) < 1e-10f) continue;
        float x = v.p[1].c[2] - v.p[0].c[2], y = v.p[2].c[2] - v.p[0].c[2], slope[2] = {(x * f[1] - y * e[1]) / area, (y * e[0] - x * f[0]) / area};
        for (int c = 0; c < 2; c++) sum[c] = sum[c] + slope[c] * fabsf(area);
    }
    float l = hypotf(sum[0], sum[1]);
    return l < 1e-9f ? (V2){{0.f, 1.f}} : (V2){{sum[0] / l, sum[1] / l}};
}
static float twice(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
/// The place of a flat point of a piece, when there is cloth there.
bool trim_flat(const TrimSheet *s, uint32_t piece, V2 q, Spot *out) {
    for (size_t t = 0; t < s->tris.n; t++) {
        if (AT(s->piece, t) != piece) continue;
        V2 a = AT(s->uv, t * 3), b = AT(s->uv, t * 3 + 1), c = AT(s->uv, t * 3 + 2);
        float all = twice(a, b, c), by[3] = {twice(q, b, c) / all, twice(a, q, c) / all, twice(a, b, q) / all};
        if (!(by[0] >= -1e-4f && by[1] >= -1e-4f && by[2] >= -1e-4f)) continue;
        Tri3 v = tri_at(s, t);
        *out = (Spot){t, add(add(mul(v.p[0], by[0]), mul(v.p[1], by[1])), mul(v.p[2], by[2])), q};
        return true;
    }
    return false;
}
/// Out from the cloth there, and how far its own side is.
V3 trim_out(const TrimSheet *s, const Spot *p, float *half) {
    Tri v = AT(s->tris, p->tri);
    Tri3 at = tri_at(s, p->tri);
    float by[3], h = -0.f;
    V3 n = v3(0.f, 0.f, 0.f);
    shares(&at, p->at, by);
    for (int k = 0; k < 3; k++) { n = add(n, mul(AT(s->n, v.v[k]), by[k])); h += AT(s->l->half, v.v[k]) * by[k]; }
    if (half) *half = h;
    return unit(n);
}
/// Those of one piece that come within `r` of a place.
Flags trim_round(const TrimSheet *s, const Spot *p, float r) {
    Flags o = {0};
    for (size_t t = 0; t < s->tris.n; t++) PUSH(s->m, o, AT(s->piece, t) == AT(s->piece, p->tri) && len(sub(nearest_on(p->at, &AT(s->tree.tris, t)), p->at)) < r);
    return o;
}
Flags trim_by(const TrimSheet *s, V3s line, float far) {
    Floats d = {0};
    Flags o = {0};
    for (size_t v = 0; v < s->n.n; v++) PUSH(s->m, d, trim_from_line(line, AT(s->l->sheet->at, v)));
    for (size_t t = 0; t < s->tris.n; t++) { Tri v = AT(s->tris, t); PUSH(s->m, o, AT(d, v.v[0]) < far || AT(d, v.v[1]) < far || AT(d, v.v[2]) < far); }
    return o;
}

// ------------------------------------------------------------------ cuffs, bands, plackets

/// Cloth `w` wide along a line, seen by how far in from its edge a place is.
typedef struct { V3s line; float w, high, edge; } Band;
static float band_in(const void *of, V3 at, V2 u) { const Band *b = of; (void)u; return b->w - trim_from_line(b->line, at); }
static float band_high(const void *of, V3 at, V2 u) { const Band *b = of; return b->high * trim_rounded(band_in(of, at, u), b->edge); }
static const char *lines_named(const TrimSheet *s) { return cloth_line_names(s->m, s->l->pattern); }
static Why band(const TrimSheet *s, const char *name, float w, float high, Mesh *out) {
    TrimLines of = trim_lines(s, name);
    if (!of.n) return cloth_why(s->m, "this garment has no %s to put a band on; it has %s", name, lines_named(s));
    for (size_t i = 0; i < of.n; i++) {
        Band b = {AT(of, i), w, high, s->edge};
        TrimPatch p = trim_patch(s, trim_by(s, b.line, w * 1.6f));
        trim_cut(s->m, &p, band_in, &b, 0.f, true);
        trim_cut(s->m, &p, band_in, &b, s->edge, false);
        trim_lift(&p, band_high, &b);
        Mesh one = trim_mesh(s->m, &p, s->l->t);
        cloth_joined(s->m, out, &one);
    }
    return NULL;
}
static float slant_at(V3 at) { return 0.006f * sinf(at.c[1] * 38.f + at.c[2] * 9.f) + 0.003f * sinf(at.c[1] * 90.f + at.c[0] * 60.f); }
static float roll_in(const void *of, V3 at, V2 u) { const Band *b = of; (void)u; return b->w + slant_at(at) * 0.6f - trim_from_line(b->line, at); }
static float roll_turn(const void *of, V3 at, V2 u) { const Band *b = of; (void)u; return b->w * 0.60f + slant_at(at) - trim_from_line(b->line, at); }
static float roll_from(const void *of, V3 at, V2 u) { const Band *b = of; (void)u; return trim_from_line(b->line, at); }
static float fat(float x, float r) { x = 1.f - withinf(x / r, 0.f, 1.f); return sqrtf(mostf(1.f - x * x, 0.f)); }
static float roll_high(const void *of, V3 at, V2 u) {
    const Band *b = of;
    float d = trim_from_line(b->line, at), in = fat(roll_in(of, at, u), 0.006f);
    return b->high * (0.55f + 1.45f * in + 1.5f * withinf(roll_turn(of, at, u) / 0.0025f, 0.f, 1.f)) * (0.45f + 0.55f * fat(d, 0.005f)) + 0.0012f * mostf(sinf(at.c[2] * 75.f + at.c[1] * 60.f), 0.f) * in;
}
/// A sleeve rolled up over itself three times: thick, round at both its edges, the last turn not quite over the one before it.
static Why rolled(const TrimSheet *s, float w, float high, Mesh *out) {
    TrimLines of = trim_lines(s, "cuff");
    if (!of.n) return cloth_why(s->m, "this garment has no cuff to roll up; it has %s", lines_named(s));
    for (size_t i = 0; i < of.n; i++) {
        Band b = {AT(of, i), w, mostf(high, 0.0019f), s->edge};
        TrimPatch p = trim_patch(s, trim_by(s, b.line, w * 1.6f));
        trim_cut(s->m, &p, roll_in, &b, 0.f, true);
        trim_cut(s->m, &p, roll_in, &b, 0.002f, false);
        trim_cut(s->m, &p, roll_in, &b, 0.006f, false);
        trim_cut(s->m, &p, roll_turn, &b, 0.f, false);
        trim_cut(s->m, &p, roll_turn, &b, 0.0025f, false);
        trim_cut(s->m, &p, roll_from, &b, 0.005f, false);
        trim_lift(&p, roll_high, &b);
        Mesh one = trim_mesh(s->m, &p, s->l->t);
        cloth_joined(s->m, out, &one);
    }
    return NULL;
}
typedef struct { float w, u0, k, high, edge, less; } Strip;
static float strip_side(const void *of, V3 at, V2 u) { const Strip *b = of; (void)at; return b->w / 2.f - b->less - (u.c[0] - b->u0) * b->k; }
static float strip_high(const void *of, V3 at, V2 u) { const Strip *b = of; (void)at; return b->high * trim_rounded(b->w / 2.f - fabsf(u.c[0] - b->u0), b->edge); }
/// The strip down the front: along both edges of an open one, down the middle of a closed one.
static Why placket(const TrimSheet *s, float w, float high, Mesh *out) {
    if (s->l->wear->open.is) return band(s, "front", w, high, out);
    TrimFront f;
    PLACED(trim_front(s, &f));
    Flags keep = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        bool near = false, below = false, over = false;
        for (size_t k = 0; k < 3; k++) { float x = AT(s->uv, t * 3 + k).c[0] - f.u0; near |= fabsf(x) < w * 1.5f; below |= x < 0.f; over |= x > 0.f; }
        PUSH(s->m, keep, AT(s->piece, t) == f.piece && (near || (below && over)));
    }
    TrimPatch p = trim_patch(s, keep);
    // One side at a time: the middle of a wide triangle may be in it and no corner.
    for (int i = 0; i < 4; i++) { Strip b = {.w = w, .u0 = f.u0, .k = i % 2 ? -1.f : 1.f, .less = i < 2 ? 0.f : s->edge}; trim_cut(s->m, &p, strip_side, &b, 0.f, i < 2); }
    Strip b = {.w = w, .u0 = f.u0, .high = high, .edge = s->edge};
    trim_lift(&p, strip_high, &b);
    Mesh one = trim_mesh(s->m, &p, s->l->t);
    cloth_joined(s->m, out, &one);
    return NULL;
}
/// The front piece of a closed garment, where its middle is on the flat cloth, and from where to where that goes.
Why trim_front(const TrimSheet *s, TrimFront *out) {
    static const char NONE[] = "a placket goes down the front from a neckline, and this garment has none";
    V3s neck = {0};
    for (int i = 0; i < 2; i++) { TrimLines l = trim_lines(s, i ? "waist" : "neck"); for (size_t k = 0; k < l.n; k++) APPEND(s->m, neck, AT(l, k)); }
    float lo = MOSTF, hi = -MOSTF;
    for (size_t i = 0; i < neck.n; i++) { lo = leastf(lo, AT(neck, i).c[0]); hi = mostf(hi, AT(neck, i).c[0]); }
    float x = (lo + hi) / 2.f;
    const V3 *top = NULL;
    for (size_t i = 0; i < neck.n; i++) { const V3 *p = &AT(neck, i); if (fabsf(p->c[0] - x) < 0.03f && (!top || rank(p->c[1]) < rank(top->c[1]))) top = p; }
    if (!top) return NONE;
    Spots hits = {0};
    for (int i = 1; i < 12; i++) { Spot h; if (trim_hit(s, v3(x, top->c[1] - 1.f, top->c[2] - 0.04f * (float)i), v3(0.f, 1.f, 0.f), &h)) PUSH(s->m, hits, h); }
    if (!hits.n) return NONE;
    // The piece most of them are on: of a coat with a hood the first is the hood's own, under the chin.
    size_t of = 0, most_ = 0, best = 0;
    for (size_t i = 0; i < hits.n; i++) { size_t n = 0; for (size_t k = 0; k < hits.n; k++) n += AT(s->piece, hits.p[k].tri) == AT(s->piece, hits.p[i].tri); if (n > most_) { most_ = n; best = i; } }
    TrimFront f = {AT(s->piece, AT(hits, best).tri), -0.f, {MOSTF, -MOSTF}};
    for (size_t i = 0; i < hits.n; i++) if (AT(s->piece, AT(hits, i).tri) == f.piece) { f.u0 += AT(hits, i).uv.c[0]; of++; }
    f.u0 /= (float)of;
    for (size_t t = 0; t < s->tris.n; t++) if (AT(s->piece, t) == f.piece) for (size_t k = 0; k < 3; k++) {
        V2 a = AT(s->uv, t * 3 + k), b = AT(s->uv, t * 3 + (k + 1) % 3);
        if ((a.c[0] - f.u0) * (b.c[0] - f.u0) <= 0.f && a.c[0] != b.c[0]) {
            float v = a.c[1] + (b.c[1] - a.c[1]) * (f.u0 - a.c[0]) / (b.c[0] - a.c[0]);
            f.ends[0] = leastf(f.ends[0], v);
            f.ends[1] = mostf(f.ends[1], v);
        }
    }
    *out = f;
    return NULL;
}
static float middle_x(V3s l) { float x = -0.f; for (size_t i = 0; i < l.n; i++) x += AT(l, i).c[0]; return x / (float)l.n; }
/// The two edges of an open front, each from the top down, the wearer's right first.
TrimLines trim_edges(const TrimSheet *s) {
    TrimLines all = {0}, of = trim_lines(s, "front");
    for (size_t i = 0; i < of.n; i++) {
        // One line down one edge and up the other is two.
        V3s l = AT(of, i), part[2] = {l, {0}};
        #define Z(i) AT(l, i).c[2]
        size_t a = 0, b = 0;
        for (size_t k = 0; k < l.n; k++) { if (Z(k) < Z(a)) a = k; if (Z(k) > Z(b)) b = k; }
        if (!(fabsf(Z(0) - Z(l.n - 1)) > (Z(b) - Z(a)) * 0.5f)) {
            size_t to_a = l.n - 1 - a < a ? l.n - 1 - a : a, to_b = l.n - 1 - b < b ? l.n - 1 - b : b, turn = to_a > to_b ? a : b;
            part[0] = (V3s){0};
            for (size_t k = 0; k < l.n; k++) PUSH(s->m, part[k >= turn], AT(l, k));
        }
        #undef Z
        for (int k = 0; k < 2; k++) if (part[k].n > 4) {
            if (AT(part[k], 0).c[2] < AT(part[k], part[k].n - 1).c[2]) TURNED(part[k]);
            // By its middle, those that came first before others alike.
            size_t at = all.n;
            PUSH(s->m, all, part[k]);
            while (at && rank(middle_x(part[k])) < rank(middle_x(AT(all, at - 1)))) { AT(all, at) = AT(all, at - 1); at--; }
            AT(all, at) = part[k];
        }
    }
    return all;
}

// ------------------------------------------------------------------ pockets

/// Where a pocket is looked at from and which way, and how wide and tall it is, metres.
Why trim_pouch(const TrimSheet *s, const TrimBones *b, Text name, bool flaps, bool yoke, TrimPouch *o) {
    float size;
    V3 hip, knee, neck, arm;
    PLACED(trim_size(b, &size));
    PLACED(trim_bone(b, "thigh_l", &hip));
    PLACED(trim_bone(b, "calf_l", &knee));
    const ClothPattern *p = s->l->pattern;
    bool legs = false, long_ = false;
    for (size_t i = 0; i < p->lines.n; i++) legs |= named(AT(p->lines, i).name, "waist");
    if (recipe_is(name, "chest")) {
        PLACED(trim_bone(b, "neck_01", &neck));
        PLACED(trim_bone(b, "upperarm_l", &arm));
        *o = (TrimPouch){v3((arm.c[0] - neck.c[0]) * (flaps ? 0.66f : 0.58f) + neck.c[0], 0.f, neck.c[2] - (neck.c[2] - hip.c[2]) * 0.33f), v3(0.f, 1.f, 0.f), 0.105f, 0.125f};
    } else if (recipe_is(name, "hip") && legs) *o = (TrimPouch){v3(hip.c[0] * 1.25f, 0.f, hip.c[2] - 0.03f * size), v3(-0.35f, 1.f, 0.f), 0.12f, 0.14f};
    else if (recipe_is(name, "hip")) {
        // Below the waist on a long garment, where a belt may go; a jacket's are higher.
        for (size_t i = 0; i < p->at.n && !long_; i++) long_ = (float)AT(p->at, i).c[2] < hip.c[2] - 0.25f * size;
        *o = (TrimPouch){v3(hip.c[0] * 1.2f, 0.f, hip.c[2] + (long_ ? -0.02f : 0.08f) * size), v3(-0.15f, 1.f, 0.f), 0.15f, 0.16f};
    } else if (recipe_is(name, "back")) *o = (TrimPouch){v3(hip.c[0], 0.f, hip.c[2] - (yoke ? 0.045f : 0.01f) * size), v3(0.f, -1.f, 0.f), 0.13f, 0.145f};
    else *o = (TrimPouch){v3(hip.c[0], (hip.c[1] + knee.c[1]) / 2.f, hip.c[2] * 0.55f + knee.c[2] * 0.45f), v3(-1.f, 0.f, 0.f), 0.16f, 0.18f};
    o->w = o->w * size;
    o->h = o->h * size;
    return NULL;
}
/// A bag or its flap by its sides, in the flat cloth's numbers about its middle.
typedef struct { Spot at; V2 up; float w, h, size, corner, high, edge, sewn, full, top, tall, slope; int side; } Bag;
static V2 on_bag(const Bag *b, V2 u) { float d[2] = {u.c[0] - b->at.uv.c[0], u.c[1] - b->at.uv.c[1]}; return (V2){{d[0] * b->up.c[1] - d[1] * b->up.c[0], d[0] * b->up.c[0] + d[1] * b->up.c[1]}}; }
static float bag_by(const Bag *b, int side, V2 p) {
    float q = p.c[0], r = p.c[1], w = b->w, h = b->h, root = sqrtf(2.f);
    switch (side) {
        case 0: return w / 2.f - q;
        case 1: return w / 2.f + q;
        case 2: return h / 2.f - r;
        case 3: return h / 2.f + r;
        case 4: return (r + h / 2.f - q + w / 2.f) / root - b->corner;
        default: return (r + h / 2.f + q + w / 2.f) / root - b->corner;
    }
}
static float bag_side(const void *of, V3 at, V2 u) { const Bag *b = of; (void)at; return bag_by(b, b->side, on_bag(b, u)); }
static float bag_mid(const void *of, V3 at, V2 u) { const Bag *b = of; (void)at; return on_bag(b, u).c[0]; }
static float bag_sewn(const void *of, V3 at, V2 u) { const Bag *b = of; (void)at; return on_bag(b, u).c[1] - b->sewn; }
static float bulge(const Bag *b, V2 q) { float x = 2.f * q.c[0] / b->w; return b->full * mostf(1.f - x * x, 0.f) * withinf(0.5f + q.c[1] / b->h, 0.f, 1.f); }
static float bag_high(const void *of, V3 at, V2 u) {
    const Bag *b = of;
    (void)at;
    V2 q = on_bag(b, u);
    float in = MOSTF;
    for (int i = 0; i < 6; i++) in = leastf(in, bag_by(b, i, q));
    float r = trim_rounded(in, b->edge);
    return b->high * r + bulge(b, q) + b->high * 0.5f * withinf((q.c[1] - b->sewn) / b->edge, 0.f, 1.f) * r;
}
static float flap_by(const Bag *b, int side, V2 p) {
    float q = p.c[0], r = p.c[1], w = b->w + 0.008f * b->size;
    switch (side) {
        case 0: return w / 2.f - q;
        case 1: return w / 2.f + q;
        case 2: return b->top - r;
        case 3: return r - b->top + b->tall - q * b->slope;
        default: return r - b->top + b->tall + q * b->slope;
    }
}
static float flap_side(const void *of, V3 at, V2 u) { const Bag *b = of; (void)at; return flap_by(b, b->side, on_bag(b, u)); }
static float flap_high(const void *of, V3 at, V2 u) {
    // Over what it covers, and down to the cloth at its seam.
    const Bag *b = of;
    (void)at;
    V2 q = on_bag(b, u);
    float in = MOSTF;
    for (int i = 0; i < 5; i++) in = leastf(in, flap_by(b, i, q));
    return b->high * (0.4f + 0.6f * trim_rounded(in, b->edge)) + (b->high * 1.6f + bulge(b, (V2){{q.c[0], b->h / 2.f}})) * withinf((b->top - q.c[1]) / (0.018f * b->size), 0.f, 1.f);
}
/// The pockets of one name, both sides of the body.
static Why pocket(const TrimSheet *s, const TrimBones *body, Text name, bool flaps, bool yoke, float high, Mesh *out) {
    float size;
    TrimPouch a;
    V3 l, r;
    PLACED(trim_size(body, &size));
    PLACED(trim_pouch(s, body, name, flaps, yoke, &a));
    PLACED(trim_bone(body, "thigh_l", &l));
    PLACED(trim_bone(body, "thigh_r", &r));
    float middle = (l.c[0] + r.c[0]) / 2.f;
    V3 p = sub(a.p, mul(unit(a.way), 1.f)), d = unit(a.way);
    // A chest has one, on the left, as a shirt does; with flaps it has two.
    for (int side = 0; side < 2; side++) {
        if (side && recipe_is(name, "chest") && !flaps) continue;
        Bag b = {.w = a.w, .h = a.h, .size = size, .high = high, .edge = s->edge};
        if (!trim_hit(s, side ? v3(2.f * middle - p.c[0], p.c[1], p.c[2]) : p, side ? v3(-d.c[0], d.c[1], d.c[2]) : d, &b.at)) return cloth_why(s->m, "there is nothing of the garment where its %.*s pocket goes", (int)name.n, name.p);
        b.up = trim_upright(s, &b.at);
        Flags near = trim_round(s, &b.at, hypotf(a.w, a.h) * 0.75f);
        // Its sides: two up and down, top, bottom, and the corners below cut off.
        b.corner = 0.022f * size / sqrtf(2.f);
        b.full = 0.004f * size;
        TrimPatch one = trim_patch(s, near);
        for (b.side = 0; b.side < 6; b.side++) trim_cut(s->m, &one, bag_side, &b, 0.f, true);
        for (b.side = 0; b.side < 6; b.side++) trim_cut(s->m, &one, bag_side, &b, s->edge, false);
        // The opening is turned in and sewn.
        b.sewn = b.h / 2.f - 0.02f * size;
        trim_cut(s->m, &one, bag_sewn, &b, 0.f, false);
        trim_cut(s->m, &one, bag_sewn, &b, s->edge, false);
        trim_cut(s->m, &one, bag_mid, &b, 0.f, false);
        trim_lift(&one, bag_high, &b);
        if (!one.tris.n) return cloth_why(s->m, "there is no room for a %.*s pocket", (int)name.n, name.p);
        Mesh made = trim_mesh(s->m, &one, s->l->t);
        cloth_joined(s->m, out, &made);
        if (!flaps) continue;
        b.top = b.h / 2.f + 0.012f * size;
        b.tall = 0.055f * size;
        b.slope = 0.012f * size / ((b.w + 0.008f * size) / 2.f);
        one = trim_patch(s, near);
        for (b.side = 0; b.side < 5; b.side++) trim_cut(s->m, &one, flap_side, &b, 0.f, true);
        for (b.side = 0; b.side < 5; b.side++) trim_cut(s->m, &one, flap_side, &b, s->edge, false);
        trim_cut(s->m, &one, bag_mid, &b, 0.f, false);
        trim_lift(&one, flap_high, &b);
        made = trim_mesh(s->m, &one, s->l->t);
        cloth_joined(s->m, out, &made);
    }
    return NULL;
}

// ------------------------------------------------------------------ a collar, a hood

enum { N = 56, DOWN = 9, WIDE = 7 + DOWN };
typedef struct { V3 at, up, n; } Neck;
LIST(Neck, Necks);
static Neck neck_between(Neck a, Neck b, float x) { return (Neck){lerp(a.at, b.at, x), lerp(a.up, b.up, x), lerp(a.n, b.n, x)}; }
static V3 thirds(V3 a, V3 b, V3 c) { return mul(add(add(a, mul(b, 2.f)), c), 0.25f); }
/// Cloth from the neckline up, folded over and down again round it: a collar `w` wide, or a `hood` that is not up (0: none). Over lapels
/// `lapel` thick it is cut back at its ends, which leaves their notch.
static Why collar(const TrimSheet *s, float w, float hood, float lapel, Mesh *out) {
    Mem *m = s->m;
    const ClothPattern *p = s->l->pattern;
    const ClothLine *own = NULL;
    for (size_t i = 0; i < p->lines.n; i++) { const ClothLine *l = &AT(p->lines, i); if (named(l->name, "neck") && l->v.n > 6 && (!own || l->v.n >= own->v.n)) own = l; }
    if (!own) return "a collar and a hood go on a neckline, and this garment has none";
    bool closed = own->closed, down = hood > 0.f;
    V3s at = {0}, sum = {0};
    Floats many = {0};
    for (size_t i = 0; i < p->at.n; i++) PUSH(m, at, thin3(AT(p->at, i)));
    Mesh whole_ = mesh_of_tris(m, at, p->tris);
    V3s normals = rig_smooth_normals(m, &whole_);
    // Away from the cloth, at each point of the line: from the middle of what is round it.
    ZEROED(m, sum, at.n);
    ZEROED(m, many, at.n);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t *v = AT(p->tris, t).v;
        AT(sum, v[k]) = add(AT(sum, v[k]), add(AT(at, v[(k + 1) % 3]), AT(at, v[(k + 2) % 3])));
        AT(many, v[k]) += 2.f;
    }
    Necks pts = {0};
    for (size_t i = 0; i < own->v.n; i++) { uint32_t v = AT(own->v, i); PUSH(m, pts, ((Neck){AT(at, v), sub(AT(at, v), mul(AT(sum, v), 1.f / mostf(AT(many, v), 1.f))), AT(normals, v)})); }
    if (closed) {
        // From the front, all the way round.
        size_t i = 0;
        Necks turned_ = {0};
        for (size_t k = 1; k < pts.n; k++) if (rank(AT(pts, k).at.c[1]) < rank(AT(pts, i).at.c[1])) i = k;
        for (size_t k = 0; k <= pts.n; k++) PUSH(m, turned_, AT(pts, (i + k) % pts.n));
        pts = turned_;
    } else if (AT(pts, 0).at.c[0] < AT(pts, pts.n - 1).at.c[0]) {
        // The same way round as a closed one.
        V3 c = v3(0.f, 0.f, 0.f);
        float turns = -0.f;
        for (size_t i = 0; i < pts.n; i++) c = add(c, AT(pts, i).at);
        c = mul(c, 1.f / (float)pts.n);
        for (size_t i = 0; i + 1 < pts.n; i++) { V3 a = sub(AT(pts, i).at, c), b = sub(AT(pts, i + 1).at, c); turns += a.c[0] * b.c[1] - a.c[1] * b.c[0]; }
        if (turns < 0.f) TURNED(pts);
    }
    // Evenly along it.
    Floats far = {0};
    PUSH(m, far, 0.f);
    for (size_t i = 0; i + 1 < pts.n; i++) { float d = AT(far, i) + len(sub(AT(pts, i + 1).at, AT(pts, i).at)); PUSH(m, far, d); }
    float long_ = AT(far, far.n - 1);
    // Buttoned at the throat its two ends meet.
    float gap = closed && down ? 0.004f / long_ : closed ? 0.0004f / long_ : 0.f;
    Neck row[N + 1], was_[N + 1];
    for (size_t i = 0; i <= N; i++) {
        float d = long_ * (gap + (1.f - 2.f * gap) * (float)i / (float)N);
        size_t k = 0;
        while (k < far.n && AT(far, k) < d) k++;
        k = k < 1 ? 1 : k > far.n - 1 ? far.n - 1 : k;
        row[i] = neck_between(AT(pts, k - 1), AT(pts, k), withinf((d - AT(far, k - 1)) / mostf(AT(far, k) - AT(far, k - 1), 1e-9f), 0.f, 1.f));
    }
    // The corner a neckline ends in has cloth on one side only: it goes as the line beside it does.
    if (!closed) for (int i = 0; i < 3; i++) { row[i].up = row[3].up; row[i].n = row[3].n; row[N - i].up = row[N - 3].up; row[N - i].n = row[N - 3].n; }
    for (int turn = 0; turn < 10; turn++) {
        memcpy(was_, row, sizeof row);
        for (size_t i = 1; i < N; i++) row[i] = (Neck){lerp(was_[i].at, thirds(was_[i - 1].at, was_[i].at, was_[i + 1].at), 0.5f), thirds(unit(was_[i - 1].up), unit(was_[i].up), unit(was_[i + 1].up)), thirds(unit(was_[i - 1].n), unit(was_[i].n), unit(was_[i + 1].n))};
    }
    float t = down ? mostf(s->l->t, 0.0015f) * 1.3f : mostf(s->l->t, 0.0008f) * 0.85f;
    // How far off the garment its middle lies.
    float lies = down ? 0.002f + t : 0.0009f + t * 0.6f;
    static const V3 UP = {{0.f, 0.f, 0.8f}};
    V3 grid[N + 1][WIDE], was[N + 1][WIDE];
    for (size_t i = 0; i <= N; i++) {
        V3 from = row[i].at, n = unit(row[i].n), up = row[i].up;
        float a = (float)i / (float)N;
        // 0 at the front, 1 at the back; and how near an end.
        float back = 0.5f - 0.5f * cosf(TAUF * a), end = leastf(a, 1.f - a) * long_;
        up = unit(sub(up, mul(n, dot(up, n))));
        // More upright than the cloth runs at the neck: a collar stands.
        up = unit(add(up, UP));
        // Over lapels it comes down to nothing where it is sewn to them.
        float low = 1.f, stand, fall, loose = 0.f;
        if (!closed && !down) { float x = leastf(end / 0.07f, 1.f); low = 0.12f + 0.88f * x * x * (3.f - 2.f * x); }
        if (down) { stand = (0.018f + 0.022f * back) * hood; fall = (0.06f + 0.17f * (back * back)) * hood; loose = (0.012f + 0.045f * back) * hood; }
        else { float x = end / 0.045f; stand = (0.020f + 0.010f * back) * low; fall = w * (1.f + (lapel > 0.f ? -0.45f : 0.32f) * expf(-(x * x))); }
        float r = down ? 0.0035f + t + loose * 0.5f : (0.0012f + t * 0.9f) * (0.5f + 0.5f * low);
        // From the button at the throat its two points go apart, each its own way round.
        V3 round = mul(unit(sub(row[i < N ? i + 1 : N].at, row[i ? i - 1 : 0].at)), i * 2 < N ? 1.f : -1.f);
        // Over lapels it is cut slanting back from where it meets them: straight down it would end in a square flap.
        float x05 = end / 0.05f, part = down ? 0.f : closed ? 0.34f * expf(-(x05 * x05)) : lapel > 0.f ? 0.55f * expf(-(x05 * x05)) : 0.f;
        V3 *l = grid[i];
        *l++ = add(add(from, mul(up, -0.004f)), mul(n, s->l->t * 0.4f));
        *l++ = add(from, mul(up, stand * 0.5f));
        *l++ = add(from, mul(up, stand));
        for (int k = 1; k <= 3; k++) { float x = PIF * (float)k / 4.f; *l++ = add(add(from, mul(up, stand + r * sinf(x))), mul(n, r * (1.f - cosf(x)))); }
        V3 q = add(add(from, mul(up, stand)), mul(n, 2.f * r)), way = mul(up, -1.f);
        *l++ = q;
        for (int k = 0; k < DOWN; k++) {
            q = add(q, add(mul(way, fall / (float)DOWN), mul(round, part * fall / (float)DOWN)));
            // It lies on the garment, or hangs off it where it is full.
            float x = (float)(k + 1) / (float)DOWN, off = lies + lapel * 1.4f * (1.f - leastf(end / 0.12f, 1.f)) + loose * mostf(sinf(PIF * x), 0.f) * 1.3f;
            Near c;
            if (bvh_nearest(&s->tree, q, 0.12f, &c)) {
                Spot at_ = trim_place(s, c.tri, c.at);
                float half;
                V3 o = trim_out(s, &at_, &half);
                float deep = off + half - dot(sub(q, c.at), o);
                // The lower half of a hood that is down is a full bag, gathered back in to the garment.
                if (deep > 0.f) q = add(q, mul(o, deep));
                if (deep < 0.f && down && x > 0.5f) q = add(q, mul(o, deep * (x * 2.f - 1.f)));
                if (deep > -0.01f) way = unit(sub(way, mul(o, dot(way, o))));
            }
            way = unit(add(way, v3(0.f, 0.f, -0.18f)));
            *l++ = q;
        }
    }
    // What was put out of the garment point by point is smoothed, and put out again.
    for (int turn = 0; turn < 6; turn++) {
        memcpy(was, grid, sizeof grid);
        for (size_t i = 1; i < N; i++) for (size_t k = 1; k < WIDE; k++) {
            V3 q = lerp(grid[i][k], mul(add(was[i - 1][k], was[i + 1][k]), 0.5f), 0.5f);
            if (k + 1 < WIDE && k > 6) q = lerp(q, mul(add(was[i][k - 1], was[i][k + 1]), 0.5f), 0.25f);
            Near c;
            if (k > 5 && bvh_nearest(&s->tree, q, 0.03f, &c)) {
                Spot at_ = trim_place(s, c.tri, c.at);
                float half, end = (float)(i < N - i ? i : N - i) / (float)N * long_;
                V3 o = trim_out(s, &at_, &half);
                float deep = lies + lapel * 1.4f * (1.f - leastf(end / 0.12f, 1.f)) + half - dot(sub(q, c.at), o);
                if (deep > 0.f) q = add(q, mul(o, deep));
            }
            grid[i][k] = q;
        }
    }
    // Between its points too: a fold under it came through it from crest to crest, and its edge was a saw's.
    for (int turn = 0; turn < 4; turn++) {
        memcpy(was, grid, sizeof grid);
        for (size_t i = 0; i <= N; i++) for (size_t k = 7; k < WIDE; k++) for (int way = 0; way < 2; way++) {
            const size_t j = i + (way == 0), h = k + (way == 1);
            if (j > N || h >= WIDE) continue;
            const V3 q = mul(add(was[i][k], was[j][h]), 0.5f);
            Near c;
            if (!bvh_nearest(&s->tree, q, 0.03f, &c)) continue;
            Spot at_ = trim_place(s, c.tri, c.at);
            float half;
            const V3 o = trim_out(s, &at_, &half);
            const float deep = lies + half - dot(sub(q, c.at), o);
            if (deep <= 0.f) continue;
            grid[i][k] = add(grid[i][k], mul(o, deep * 0.7f));
            grid[j][h] = add(grid[j][h], mul(o, deep * 0.7f));
        }
    }
    // It is stiff: from one fold of the garment to the next it goes straight over, and never down between them.
    V3 out_[N + 1][WIDE];
    for (size_t i = 0; i <= N; i++) for (size_t k = 7; k < WIDE; k++) {
        Near c;
        Spot at_;
        float half;
        out_[i][k] = bvh_nearest(&s->tree, grid[i][k], 0.03f, &c) ? (at_ = trim_place(s, c.tri, c.at), trim_out(s, &at_, &half)) : v3(0.f, 0.f, 0.f);
    }
    for (int turn = 0; turn < 30; turn++) {
        memcpy(was, grid, sizeof grid);
        for (size_t i = 1; i < N; i++) for (size_t k = 7; k < WIDE; k++) {
            const float up = dot(sub(mul(add(was[i - 1][k], was[i + 1][k]), 0.5f), was[i][k]), out_[i][k]);
            // Round the neck it curves, and is let.
            if (up > 0.0002f) grid[i][k] = add(grid[i][k], mul(out_[i][k], up * 0.7f));
        }
    }
    float off = s->off + 0.03f, run[WIDE] = {0.f};
    for (size_t k = 1; k < WIDE; k++) run[k] = run[k - 1] + len(sub(grid[N / 2][k], grid[N / 2][k - 1]));
    V3s pts_ = {0};
    Tris tris = {0};
    V2s uv = {0};
    for (size_t i = 0; i <= N; i++) for (size_t k = 0; k < WIDE; k++) PUSH(m, pts_, grid[i][k]);
    for (size_t i = 0; i < N; i++) for (size_t k = 0; k < WIDE - 1; k++) {
        const size_t q[4][2] = {{i, k}, {i, k + 1}, {i + 1, k + 1}, {i + 1, k}};
        static const int CUT[2][3] = {{0, 1, 2}, {0, 2, 3}};
        for (int c = 0; c < 2; c++) {
            Tri v;
            for (int e = 0; e < 3; e++) { const size_t *x = q[CUT[c][e]]; v.v[e] = (uint32_t)(x[0] * WIDE + x[1]); PUSH(m, uv, ((V2){{off + long_ * (float)x[0] / (float)N, run[x[1]]}})); }
            PUSH(m, tris, v);
        }
    }
    Mesh sheet = mesh_of_tris(m, pts_, tris);
    cloth_uv(m, &sheet, uv);
    Mesh o = cloth_thick(m, &sheet, t, (Floats){0}, false, 0.f, s->l->threads);
    // Neither side of it is over the body: it is no part of what hides skin or lets it through.
    cloth_on_it(m, &o, 1);
    cloth_joined(m, out, &o);
    return NULL;
}

// ------------------------------------------------------------------ all of it

/// Everything a garment's `trim` asks for, one mesh, each part closed down onto the garment; no points when that is nothing.
Why trim_add_all(Mem *m, const RGarmentTrim *t, const TrimOn *l, Mesh *out) {
    TrimSheet sheet = trim_sheet(m, l, t->under ? RAMP : TRIM_EDGE), *s = &sheet;
    *out = (Mesh){0};
    float high = mostf(l->t, 0.0016f) * 1.1f;
    TrimBones body = {0};
    if (t->cuffs > 0. && !t->faced) PLACED(t->rolled ? rolled(s, (float)t->cuffs, high, out) : band(s, "cuff", (float)t->cuffs, high, out));
    if (t->band > 0.) {
        bool waist = false;
        for (size_t i = 0; i < l->pattern->lines.n; i++) waist |= named(AT(l->pattern->lines, i).name, "waist");
        // A shirt over trousers is caught at the edge of their waist as it is, and more so by a thicker one.
        if (!(t->under && waist)) PLACED(band(s, waist ? "waist" : "hem", (float)t->band, high, out));
    }
    if (t->placket > 0.) {
        PLACED(placket(s, (float)t->placket, high, out));
        // What holds a shirt shut, in its own colour, where `c.buttons()` puts others over them.
        if (recipe_is(l->wear->kind, "shirt")) {
            Mesh b;
            PLACED(trim_buttons(s, t, 6, 0.0054f, &b));
            b = trim_plainly(s, &b);
            cloth_joined(m, out, &b);
        }
    }
    TrimHips h;
    if (t->pockets.n) {
        PLACED(trim_bones(m, l, &body));
        for (size_t i = 0; i < t->pockets.n; i++) {
            if (recipe_is(AT(t->pockets, i), "front")) { PLACED(trim_hips(s, &body, &h)); PLACED(trim_front_pockets(s, &h, high, out)); continue; }
            PLACED(pocket(s, &body, AT(t->pockets, i), t->flaps, t->yoke, high, out));
        }
    }
    if (t->fly || t->yoke || t->loops) {
        PLACED(trim_bones(m, l, &body));
        PLACED(trim_hips(s, &body, &h));
        if (t->fly) PLACED(trim_fly(s, &h, high, out));
        if (t->yoke) PLACED(trim_yoke(s, &h, high, out));
        // Another cloth over it would hang on them.
        if (t->loops && !t->under) PLACED(trim_loops(s, &body, &h, high, out));
    }
    if (t->lapels > 0. && !t->faced) PLACED(trim_lapels(s, (float)t->lapels, high, out));
    if (t->collar > 0. && !t->faced) PLACED(collar(s, (float)t->collar, 0.f, t->lapels > 0. ? high : 0.f, out));
    if (t->hood) {
        float size;
        PLACED(trim_bones(m, l, &body));
        PLACED(trim_size(&body, &size));
        PLACED(collar(s, 0.f, size, 0.f, out));
    }
    return NULL;
}
