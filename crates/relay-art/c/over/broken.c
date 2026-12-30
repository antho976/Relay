// What is broken to the eye in a posed body: skin in shards, cloth drawn out between two legs, a layer that shows through a hole in the one
// over it, a seam come open, a piece that hangs in the air. The body is drawn from round it, a face's number a pixel, in the poses of a clip
// that differ, and what is counted is the area those pictures show. src/rig/broken.rs in C.
#include <emmintrin.h>
#include "base/eight.h"
#include "over/in.h"
#define rank64 move_rank64                                   // cloth/in.h has one too
#include "motion/move.h"
#undef rank64

#define PIXEL 0.004f                                         // a pixel, in metres of a person's body
/// From where it is looked at: degrees round it and down on it; what each is called, and how much of what is seen from there counts: few look
/// from the ceiling, and nobody who stands from the floor.
static const struct { float turn, tilt; const char *name; float counts; } FROM[BROKEN_VIEWS] = {
    {0.f, 8.f, "the front", 1.f}, {45.f, 25.f, "its front left", 1.f}, {90.f, 8.f, "its left", 1.f}, {135.f, 25.f, "its back left", 1.f}, {180.f, 8.f, "behind", 1.f},
    {225.f, 25.f, "its back right", 1.f}, {270.f, 8.f, "its right", 1.f}, {315.f, 25.f, "its front right", 1.f}, {20.f, 62.f, "above", 0.4f}, {200.f, -20.f, "below", 0.08f},
};
#define DRAWN 4.f                                            // drawn out so many times its length a face is a smear or a web
#define LEAST 3.f                                            // so many square centimetres are told of,
#define MUCH 5.f                                             // and so many a person sees at two metres
#define FOLD 0.05f                                           // how near behind a fold's inside its own outside lies when the two went through each other, metres
#define WALL 0.016f                                          // how far through a wing's skin, both its sides, one sees at most, slantwise too
#define OUTSIDE 0.2f                                         // so much of the border of what came through a cloth is that cloth's outside, at the least
/// So many blades side by side are a crumple, fewer are where a crease ends; of so many findings of a clip the worst are told; poses looked at.
enum { CRUMPLED = 6, TOLD = 4, TIMES = 16 };

bool name_has(const char *name, const char *const *all, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t l = strlen(all[i]);
        for (const char *s = name; *s; s++) {
            size_t k = 0;
            const char *p = s;
            for (; k < l; k++) {
                // Of letters past the plain ones one is written small as a plain one is: the K of a temperature.
                if (!strncmp(p, "\xe2\x84\xaa", 3) && all[i][k] == 'k') { p += 3; continue; }
                char c = *p >= 'A' && *p <= 'Z' ? (char)(*p + 32) : *p;
                if (!c || c != all[i][k]) break;
                p++;
            }
            if (k == l) return true;
        }
    }
    return false;
}
static bool hairy(const char *name) { static const char *const ALL[7] = {"hair", "beard", "mane", "fur", "brow", "lash", "moustache"}; return name_has(name, ALL, 7); }
/// By its name it holds something, so both its ends are on something.
static bool strap(const char *name) { static const char *const ALL[8] = {"strap", "belt", "sling", "harness", "thong", "suspender", "brace", "tether"}; return name_has(name, ALL, 8); }

static V3 normal(Tri t, V3s at) { Tri3 p = tri_at(at, t); return cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0])); }
/// How far the points of a piece go from its first one.
static float reach_of(Ids l, V3s at) { float o = 0.f; for (size_t i = 0; i < l.n; i++) o = mostf(o, len(sub(AT(at, l.p[i]), AT(at, l.p[0])))); return o; }
const char *broken_name(const BrokenWhole *w, size_t t) {
    const Figure *f = w->f;
    uint32_t p = AT(w->part, t);
    if (p < f->parts.n && f->parts.p[p][0]) return f->parts.p[p];
    Ids named = dress_layer(&f->mesh, "named"), mats = dress_layer(&f->mesh, "mat");
    if (named.n && AT(named, t) < f->named.n) return f->named.p[named.p[t]];
    return mats.n && AT(mats, t) < f->mats.n ? f->mats.p[mats.p[t]] : "";
}

// ---- how the faces hang together
static uint32_t root(Ids up, uint32_t x) { while (AT(up, x) != x) { up.p[x] = AT(up, up.p[x]); x = up.p[x]; } return x; }
static void join(Ids up, uint32_t a, uint32_t b) { a = root(up, a); b = root(up, b); up.p[high_of(a, b)] = low_of(a, b); }
/// An open edge by the places of its ends, its points in that order, and its face.
typedef struct { int32_t at[2][3]; uint32_t e[2], t; } Placed;
LIST(Placed, Placeds);
static int cell_cmp(const int32_t *a, const int32_t *b) { for (int k = 0; k < 3; k++) if (a[k] != b[k]) return a[k] < b[k] ? -1 : 1; return 0; }
static int places_cmp(const Placed *a, const Placed *b) { int o = cell_cmp(a->at[0], b->at[0]); return o ? o : cell_cmp(a->at[1], b->at[1]); }
static int by_places(const void *p, const void *q) {
    const Placed *a = p, *b = q;
    int o = places_cmp(a, b);
    return o ? o : a->e[0] != b->e[0] ? (a->e[0] < b->e[0] ? -1 : 1) : a->e[1] != b->e[1] ? (a->e[1] < b->e[1] ? -1 : 1) : (a->t > b->t) - (a->t < b->t);
}
/// Whether another edge of those that lie on this one hangs as it does, both its ends: it has its own seam, and goes nowhere without it.
static bool has_own(const BrokenWhole *w, const Placed *all, size_t n, size_t at) {
    const Hangs skin = w->f->skin;
    for (size_t i = 0; i < n; i++) {
        float off = 0.f;
        if (i == at) continue;
        for (int s = 0; s < 2; s++) {
            const Hang *a = &AT(skin, all[at].e[s]), *b = &AT(skin, all[i].e[s]);
            for (size_t j = 0; j < HANGS; j++) {
                float same = 0.f;
                for (size_t k = 0; k < HANGS; k++) if (b->c[k].bone == a->c[j].bone) same += b->c[k].by;
                if (a->c[j].by > 0.f) off = mostf(off, fabsf(a->c[j].by - same));
            }
        }
        if (off < 0.02f) return true;
    }
    return false;
}
static void joined(Mem *m, BrokenWhole *w, Keyeds sides) {
    V3s at = w->f->mesh.at;
    size_t n = w->tris.n;
    Ids up = {0}, shut = {0}, all = {0}, edge = {0};
    SIZED(m, up, n); ZEROES(m, shut, n); ZEROES(m, all, n); ZEROES(m, edge, n);
    for (uint32_t t = 0; t < n; t++) up.p[t] = t;
    Placeds placed = {0};
    Ids open = {0};
    for (size_t i = 0, to; i < sides.n; i = to) {
        for (to = i + 1; to < sides.n && sides.p[to].key == sides.p[i].key; to++) join(up, sides.p[to - 1].v, sides.p[to].v);
        if (to - i > 1) continue;
        PUSH(m, open, sides.p[i].v);
        Placed p = {.e = {(uint32_t)(sides.p[i].key >> 32), (uint32_t)sides.p[i].key}, .t = sides.p[i].v};
        for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) p.at[s][k] = whole32((double)roundf(AT(at, p.e[s]).c[k] / (2e-4f * w->k)));
        int o = cell_cmp(p.at[0], p.at[1]);
        // Open edges that lie on one another, by the places of their ends.
        if (o > 0) { Placed q = p; for (int s = 0; s < 2; s++) { p.e[s] = q.e[1 - s]; memcpy(p.at[s], q.at[1 - s], sizeof p.at[s]); } }
        if (o) PUSH(m, placed, p);
    }
    if (placed.n) qsort(placed.p, placed.n, sizeof *placed.p, by_places);
    for (size_t i = 0, to; i < placed.n; i = to) {
        for (to = i + 1; to < placed.n && !places_cmp(&placed.p[to], &placed.p[i]); to++) join(up, placed.p[to - 1].t, placed.p[to].t);
        for (size_t j = i + 1; j < to; j++) {
            const Placed *a = &placed.p[j - 1], *b = &placed.p[j];
            // Four in one place are two seams: a shut mouth's lips, each with the lining behind it, part when it bites.
            if (to - i > 2 && has_own(w, placed.p + i, to - i, j - 1 - i) && has_own(w, placed.p + i, to - i, j - i)) continue;
            PUSH(m, w->seams, (BrokenSeam){{{a->e[0], a->e[1]}, {b->e[0], b->e[1]}}});
        }
        if (to - i > 1) for (size_t j = i; j < to; j++) AT(shut, placed.p[j].t)++;
    }
    SIZED(m, w->piece, n);
    SIZED(m, w->leafy, n);
    for (uint32_t t = 0; t < n; t++) { w->piece.p[t] = root(up, t); all.p[w->piece.p[t]]++; }
    for (size_t i = 0; i < open.n; i++) edge.p[w->piece.p[open.p[i]]]++;
    for (size_t t = 0; t < n; t++) edge.p[w->piece.p[t]] -= shut.p[t];
    for (size_t t = 0; t < n; t++) w->leafy.p[t] = edge.p[w->piece.p[t]] * 6 > all.p[w->piece.p[t]];
}
/// The sides of some faces, in order, each with its face.
static Keyeds sides_of(Mem *m, Tris tris, const Ids *some, unsigned threads) {
    Keyeds o = {0}, spare = {0};
    size_t n = some ? some->n : tris.n;
    SIZED(m, o, n * 3);
    for (size_t i = 0; i < n; i++) { uint32_t t = some ? some->p[i] : (uint32_t)i; Tri v = AT(tris, t); for (int k = 0; k < 3; k++) o.p[i * 3 + (size_t)k] = (Keyed){side_key(v.v[k], v.v[(k + 1) % 3]), t}; }
    sort_keyed(m, &o, &spare, threads);
    return o;
}

// ---- pictures
typedef struct { V3 eye, right; } Eye;
/// The way to the eye, and to its right, of a turn and a tilt in degrees.
static Eye eye_of(size_t view) {
    float turn = to_radians(SPOT(FROM, view).turn), tilt = to_radians(FROM[view].tilt), ts = sinf(turn), tc = cosf(turn), us = sinf(tilt), uc = cosf(tilt);
    return (Eye){v3(ts * uc, -tc * uc, us), v3(tc, ts, 0.f)};
}
/// Of all faces, or (`part` given) of those of one part that are seen from before.
static BrokenPicture picture_of(Mem *m, Tris tris, V3s at, size_t view, float px, const Ids *part, uint32_t of) {
    // Where the eye is, to its right, and up.
    Eye e = eye_of(view);
    V3 up = cross(e.eye, e.right);
    // Four floats a place, the fourth nothing: most faces of a figure are smaller than a pixel, and which of them have none is seen at once.
    LIST(__m128, Wides);
    Wides q = {0};
    SIZED(m, q, at.n);
    for (size_t i = 0; i < at.n; i++) q.p[i] = _mm_setr_ps(dot(at.p[i], e.right) / px, dot(at.p[i], up) / px, dot(at.p[i], e.eye), 0.f);
    __m128 low = _mm_set1_ps(FLT_MAX), high = _mm_set1_ps(-FLT_MAX);
    for (size_t t = 0; t < tris.n; t++) for (int c = 0; c < 3; c++) { const __m128 x = AT(q, tris.p[t].v[c]); low = _mm_min_ps(x, low); high = _mm_max_ps(x, high); }
    float lo[4], hi[4];
    _mm_storeu_ps(lo, low);
    _mm_storeu_ps(hi, high);
    size_t w = place((double)withinf(ceilf(hi[0] - lo[0]), 1.f, 4000.f)) + 3, h = place((double)withinf(ceilf(hi[1] - lo[1]), 1.f, 4000.f)) + 3;
    BrokenPicture out = {.w = w, .h = h, .px = px};
    ZEROES(m, out.id, w * h);
    SIZED(m, out.z, w * h);
    FILL(out.z, -FLT_MAX);
    const __m128 by = _mm_setr_ps(lo[0], lo[1], 0.f, 0.f), one_on = _mm_setr_ps(1.f, 1.f, 0.f, 0.f), half = _mm_set1_ps(0.5f), past = _mm_set1_ps(8000.f);
    for (size_t i = 0; i < at.n; i++) q.p[i] = _mm_add_ps(_mm_sub_ps(q.p[i], by), one_on);
    for (size_t n = 0; n < tris.n; n++) {
        const uint32_t *v3_ = tris.p[n].v;
        const __m128 A = q.p[v3_[0]], B = q.p[v3_[1]], C = q.p[v3_[2]];
        // The first pixel whose middle is not before it, and the last not past it: no place is below 1, so what is cut off is rounded down.
        const __m128 l_ = _mm_min_ps(_mm_sub_ps(_mm_min_ps(_mm_min_ps(A, B), C), half), past), g_ = _mm_min_ps(_mm_sub_ps(_mm_max_ps(_mm_max_ps(A, B), C), half), past);
        const __m128i a_ = _mm_cvttps_epi32(l_), first = _mm_sub_epi32(a_, _mm_castps_si128(_mm_cmplt_ps(_mm_cvtepi32_ps(a_), l_))), last = _mm_cvttps_epi32(g_);
        if (_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpgt_epi32(first, last))) & 3) continue;
        float p[3][4];
        _mm_storeu_ps(p[0], A);
        _mm_storeu_ps(p[1], B);
        _mm_storeu_ps(p[2], C);
        const float *a = p[0], *b = p[1], *c = p[2];
        float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if (fabsf(area) < 1e-9f || (part && (area < 0.f || AT(*part, n) != of))) continue;
        float one = 1.f / area;
        int32_t from[4], to[4];
        _mm_storeu_si128((__m128i *)from, first);
        _mm_storeu_si128((__m128i *)to, last);
        for (int k = 0; k < 2; k++) {
            const int32_t most = (int32_t)(k ? h : w);
            from[k] = from[k] < 0 ? 0 : from[k];
            to[k] = to[k] < most ? to[k] + 1 : most;
        }
        const uint32_t name = (uint32_t)(n + 1) * 2 + (area < 0.f);
        const V3 by_u = v3(c[1] - a[1], c[0] - a[0], 0.f), by_v = v3(b[0] - a[0], b[1] - a[1], 0.f);
        const float zu = b[2] - a[2], zv = c[2] - a[2];
        // A back that begins at an edge upright in the picture lies as near as the front beside it, all along a column of pixels: the front has
        // them, and goes a thousandth past its own edge. Of what is large, whose pixels are wider than its bars; a body's own are fine enough.
        const bool large = px > 0.006f;
        const float az = large && area < 0.f ? a[2] - 0.02f * px : a[2], low_ = large && area > 0.f ? -1e-3f : 0.f, high_ = 1.f - low_;
        for (size_t y = (size_t)from[1]; y < (size_t)to[1]; y++) {
            const float sy = (float)y + 0.5f, up_u = (sy - a[1]) * by_u.c[1], up_v = by_v.c[0] * (sy - a[1]);
            // Eight pixels side by side while the row has so many.
            size_t x = (size_t)from[0];
            for (; x < (size_t)to[0] && x + LANES <= w; x += LANES) {
                const F8 sx = (F8){0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f} + (float)x + 0.5f;
                const F8 u = ((sx - a[0]) * by_u.c[0] - up_u) * one, v = (up_v - by_v.c[1] * (sx - a[0])) * one;
                U8 in = ~((U8)(u < low_) | (U8)(v < low_) | (U8)(u + v > high_)) & (U8)((U8){0, 1, 2, 3, 4, 5, 6, 7} < (uint32_t)(to[0] - (int32_t)x));
                const F8 z = az + zu * u + zv * v;
                float *zs = SPAN(out.z, y * w + x, LANES);
                uint32_t *ids = SPAN(out.id, y * w + x, LANES);
                F8 had;
                U8 id;
                memcpy(&had, zs, sizeof had);
                memcpy(&id, ids, sizeof id);
                in &= (U8)(z > had);
                had = PICK(in, z, had);
                id = (in & name) | (~in & id);
                memcpy(zs, &had, sizeof had);
                memcpy(ids, &id, sizeof id);
            }
            for (; x < (size_t)to[0]; x++) {
                const float sx = (float)x + 0.5f, u = ((sx - a[0]) * by_u.c[0] - up_u) * one, v = (up_v - by_v.c[1] * (sx - a[0])) * one;
                if (u < low_ || v < low_ || u + v > high_) continue;
                const float z = az + zu * u + zv * v;
                const size_t i = y * w + x;
                if (z > AT(out.z, i)) { out.z.p[i] = z; AT(out.id, i) = name; }
            }
        }
    }
    return out;
}
BrokenPicture broken_picture(Mem *m, Tris tris, V3s at, size_t view, float px) { return picture_of(m, tris, at, view, px, NULL, 0); }
#define FACE(p, i) ((size_t)(AT((p)->id, i) / 2) - 1)

/// Pixels that touch, one heap after another in `at`; which heap each pixel is of, from 1.
typedef struct { Ats at, from; Ids of; } Heaps;
static size_t beside(const BrokenPicture *p, size_t i, size_t *out) {
    size_t n = 0;
    if (i >= 1) out[n++] = i - 1;
    if (i + 1 < p->id.n) out[n++] = i + 1;
    if (i >= p->w) out[n++] = i - p->w;
    if (i + p->w < p->id.n) out[n++] = i + p->w;
    return n;
}
static Heaps heaps_of(Mem *m, const BrokenPicture *p, Flags left) {
    Heaps o = {0};
    ZEROES(m, o.of, left.n);
    PUSH(m, o.from, 0);
    for (size_t i = 0; i < left.n; i++) {
        if (!left.p[i]) continue;
        size_t n = o.at.n;
        uint32_t own = (uint32_t)o.from.n;
        left.p[i] = 0;
        o.of.p[i] = own;
        PUSH(m, o.at, i);
        for (; n < o.at.n; n++) {
            size_t by[4], many = beside(p, o.at.p[n], by);
            for (size_t k = 0; k < many; k++) if (AT(left, by[k])) { left.p[by[k]] = 0; o.of.p[by[k]] = own; PUSH(m, o.at, by[k]); }
        }
        PUSH(m, o.from, o.at.n);
    }
    return o;
}
static Ats heap_at(const Heaps *h, size_t i) { size_t a = AT(h->from, i), b = AT(h->from, i + 1); return (Ats){h->at.p + a, b - a, b - a}; }

// ---- what stays the same of a body
typedef struct { BrokenWhole *w; Ids worn; V3s up; uint32_t layer; const Bvh *tree, *edge; float near; Flags hit; } Covering;
static V3 mid_of(const BrokenWhole *w, size_t t) { Tri3 p = tri_at(w->f->mesh.at, AT(w->tris, t)); return middle3(&p); }
static void cover_some(void *of, size_t from, size_t to) {
    Covering *c = of;
    float k = c->w->k;
    for (size_t t = from; t < to; t++) {
        AT(c->hit, t) = 0;
        if (AT(c->w->layer, t) == c->layer || (c->worn.n && AT(c->worn, t) % 2 == 1)) continue;
        V3 p = mid_of(c->w, t), out = v3(0.f, 0.f, 0.f);
        for (int i = 0; i < 3; i++) out = add(out, AT(c->up, c->w->tris.p[t].v[i]));
        out = unit(out);
        Hit h;
        Near q;
        if (bvh_ray(c->tree, sub(p, mul(out, 0.001f * k)), out, 0.08f * k, &h) && dot(out, side_out(&AT(c->tree->tris, h.tri))) > 0.f && !bvh_nearest(c->edge, add(p, mul(out, h.t)), c->near * k, &q)) c->hit.p[t] = 1;
    }
}
/// Which layer is over each face at rest: straight out from it, near, and not by an edge of it. And which faces of the plates are by their own edge.
static void covered(Mem *m, BrokenWhole *w, Ids worn, Ids plate, uint32_t layers, unsigned threads) {
    V3s at = w->f->mesh.at;
    float k = w->k;
    ZEROES(m, w->over, w->tris.n);
    ZEROES(m, w->hem, w->tris.n);
    V3s up = rig_smooth_normals(m, &w->f->mesh);
    for (uint32_t l = 1; l <= layers && l; l++) {
        Mem own_;
        mem_open(&own_);
        Ids own = {0};
        Tris tris = {0};
        for (uint32_t t = 0; t < w->tris.n; t++) if (w->layer.p[t] == l && !(worn.n && worn.p[t] % 2) && !(plate.n && plate.p[t] == UINT32_MAX)) { PUSH(&own_, own, t); PUSH(&own_, tris, w->tris.p[t]); }
        if (own.n) {
            Keyeds sides = sides_of(&own_, w->tris, &own, threads);
            // A hem goes up an arm by some; a plate stays as it is.
            bool iron = plate.n && plate.p[own.p[0]] > 0;
            float near = iron ? 0.012f : 0.05f;
            Bvh tree = tree_of(&own_, at, tris, threads);
            Tri3s lines = {0};
            for (size_t i = 0, to; i < sides.n; i = to) {
                for (to = i + 1; to < sides.n && sides.p[to].key == sides.p[i].key;) to++;
                if (to - i > 1) continue;
                V3 a = AT(at, sides.p[i].key >> 32), b = AT(at, (uint32_t)sides.p[i].key);
                uint32_t t = sides.p[i].v;
                // Where a lame's edge lies on the next lame the plate goes on.
                bool on = false;
                V3 n = unit(normal(w->tris.p[t], at));
                for (int s = 0; iron && !on && s < 2; s++) {
                    V3 d = s ? mul(n, -1.f) : n;
                    Hit h;
                    on = bvh_ray(&tree, add(mul(add(a, b), 0.5f), mul(d, 5e-4f * k)), d, 0.015f * k, &h) && AT(plate, AT(own, h.tri)) != plate.p[t];
                }
                if (!on) PUSH(&own_, lines, (Tri3){{a, b, b}});
            }
            Bvh edge = bvh_new(&own_, lines, threads);
            Near q;
            if (iron) for (size_t t = 0; t < w->tris.n; t++) if (w->layer.p[t] == l) w->hem.p[t] = bvh_nearest(&edge, mid_of(w, t), near * k, &q);
            Covering c = {w, worn, up, l, &tree, &edge, near, {0}};
            SIZED(&own_, c.hit, w->tris.n);
            share(w->tris.n, 512, threads, cover_some, &c);
            for (size_t t = 0; t < c.hit.n; t++) if (c.hit.p[t]) w->over.p[t] = l;
        }
        mem_close(&own_);
    }
}
typedef struct { const BrokenWhole *w; Ids *sums; } Backs;
static void back_some(void *of, size_t from, size_t to) {
    Backs *b = of;
    for (size_t v = from; v < to; v++) {
        Mem own;
        mem_open(&own);
        BrokenPicture p = broken_picture(&own, b->w->tris, b->w->f->mesh.at, v, b->w->px);
        for (size_t i = 0; i < p.id.n; i++) if (p.id.p[i]) AT(b->sums[v], AT(b->w->piece, FACE(&p, i)) * (size_t)2 + p.id.p[i] % 2)++;
        mem_close(&own);
    }
}
static int by_number(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static size_t distinct(Ids l) {
    if (!l.n) return 0;
    qsort(l.p, l.n, sizeof *l.p, by_number);
    size_t n = 1;
    for (size_t i = 1; i < l.n; i++) if (l.p[i] != l.p[n - 1]) l.p[n++] = l.p[i];
    return n;
}
static Ids layer_or(Mem *m, const Mesh *mesh, const char *name, size_t n) {
    Ids l = dress_layer(mesh, name), o = {0};
    ZEROES(m, o, n);
    for (size_t t = 0; l.n && t < n; t++) o.p[t] = AT(l, t);
    return o;
}
/// A body read from a file, made by whoever by whatever: no part of it is one of a recipe, so no word of a recipe mends it.
static bool strange(const Figure *f) { return !f->parts.n; }
bool broken_thin(const Json *material) { return json_get(json_get(json_get(material, "extras"), "relay"), "tint")->kind == JSON_TRUE; }
/// Drawn on both its sides. Of a thing without bones that is its maker's word that one may see into it: an engine shows a wall there and no hole.
static bool two_sided(const Json *material) { return json_get(material, "doubleSided")->kind == JSON_TRUE; }
/// Cards with a shape cut out of them, drawn on both sides: hair, fur, leaves, whatever they are called. Nobody looks into those, and each is by itself.
static bool cards(const Json *material) { return two_sided(material) && json_is(json_get(material, "alphaMode"), "MASK"); }
FileLook broken_look(Mem *m, const FileLook *of) {
    static const char CARDS[] = "{\"doubleSided\":true,\"alphaMode\":\"MASK\"}", THIN[] = "{\"extras\":{\"relay\":{\"tint\":true}}}", TWO[] = "{\"doubleSided\":true}"; FileLook o = {0}; bool any = false; Json thin, two, card; JsonWrong w;
    for (size_t i = 0; i < of->materials.n; i++) any |= broken_thin(&of->materials.p[i]) || two_sided(&of->materials.p[i]);
    if (!any) return o;
    if (!json_read(m, THIN, sizeof THIN - 1, &thin, &w) || !json_read(m, TWO, sizeof TWO - 1, &two, &w) || !json_read(m, CARDS, sizeof CARDS - 1, &card, &w)) give_up("a material that was written cannot be read");
    for (size_t i = 0; i < of->materials.n; i++) PUSH(m, o.materials, broken_thin(&of->materials.p[i]) ? thin : cards(&of->materials.p[i]) ? card : two_sided(&of->materials.p[i]) ? two : (Json){0});
    return o;
}
/// Marks the pieces that are sheets, by how long their rim is for what they cover (probe/form.c has the same measure), and are drawn from both sides.
static void sheets(BrokenWhole *w, V3s at, Ids slots) {
    const size_t n = w->tris.n;
    bool any = false;
    for (size_t i = 0; i < w->f->look.materials.n; i++) any |= two_sided(&w->f->look.materials.p[i]);
    if (!any) return;
    Mem own;
    mem_open(&own);
    // Points that lie in one place are one: a file has two of them at each cut of its UVs.
    Ids same_ = {0};
    Keyeds edges = {0}, spare = {0};
    SIZED(&own, same_, at.n);
    SIZED(&own, edges, at.n);
    for (size_t v = 0; v < at.n; v++) {
        uint64_t key = 0;
        for (int k = 0; k < 3; k++) key = (key ^ (uint32_t)whole32((double)roundf(at.p[v].c[k] / (2e-4f * w->k)))) * 0x9E3779B97F4A7C15u;
        edges.p[v] = (Keyed){key, (uint32_t)v};
    }
    sort_keyed(&own, &edges, &spare, 1);
    for (size_t i = 0, first = 0; i < edges.n; i++) { if (edges.p[i].key != edges.p[first].key) first = i; AT(same_, edges.p[i].v) = edges.p[first].v; }
    edges = spare = (Keyeds){0};
    Floats rim = {0}, area = {0};
    ZEROES(&own, rim, n);
    ZEROES(&own, area, n);
    for (size_t t = 0; t < n; t++) {
        const Tri v = w->tris.p[t];
        const Tri3 x = tri_at(at, v);
        area.p[w->piece.p[t]] += len(side_out(&x)) * .5f;
        for (int k = 0; k < 3; k++) { const uint32_t a = AT(same_, v.v[k]), b = AT(same_, v.v[(k + 1) % 3]); if (a != b) PUSH(&own, edges, ((Keyed){side_key(a, b), (uint32_t)t})); }
    }
    sort_keyed(&own, &edges, &spare, 1);
    for (size_t i = 0; i < edges.n; i++) {
        if ((i && edges.p[i - 1].key == edges.p[i].key) || (i + 1 < edges.n && edges.p[i + 1].key == edges.p[i].key)) continue;
        rim.p[AT(w->piece, edges.p[i].v)] += len(sub(AT(at, edges.p[i].key >> 32), AT(at, (uint32_t)edges.p[i].key)));
    }
    for (size_t t = 0; t < n; t++) {
        const uint32_t p = w->piece.p[t];
        if (AT(slots, t) < w->f->look.materials.n && two_sided(&w->f->look.materials.p[slots.p[t]]) && rim.p[p] * rim.p[p] > 8.f * area.p[p]) w->thin.p[p] = 1;
    }
    mem_close(&own);
}
BrokenWhole broken_whole(Mem *m, const Figure *f, unsigned threads) {
    V3s at = f->mesh.at;
    BrokenWhole w = {.f = f, .tris = dress_tris(m, &f->mesh), .hows = advice_hows(m, f)};
    size_t n = w.tris.n;
    // A door on two bones is as large as its mesh is, whatever is between them.
    V3 lo = at.n ? at.p[0] : v3(0.f, 0.f, 0.f), hi = lo;
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], at.p[i].c[k]); hi.c[k] = mostf(hi.c[k], at.p[i].c[k]); }
    float long_ = 0.f;
    for (int k = 0; k < 3; k++) long_ = mostf(long_, hi.c[k] - lo.c[k]);
    w.k = mostf(dress_size(m, f), leastf(long_ * 0.28f, 1.f));
    w.px = mostf(PIXEL * w.k, long_ / 1500.f);
    Ids worn = layer_or(m, &f->mesh, "worn", n), plate = layer_or(m, &f->mesh, "plate", n), plates = {0};
    w.part = layer_or(m, &f->mesh, "part", n);
    // A garment by its number, a plate by its own after them.
    for (size_t t = 0; t < n; t++) { w.garments = high_of(w.garments, worn.p[t] / 2); if (plate.p[t] > 0) PUSH(m, plates, w.part.p[t]); }
    plates.n = distinct(plates);
    SIZED(m, w.layer, n);
    SIZED(m, w.flat, n);
    for (size_t t = 0; t < n; t++) {
        size_t i = 0;
        if (plate.p[t] > 0) while (i < plates.n && plates.p[i] != w.part.p[t]) i++;
        w.layer.p[t] = plate.p[t] > 0 ? w.garments + 1 + (uint32_t)i : worn.p[t] / 2;
        Tri3 p = tri_at(at, w.tris.p[t]);
        V3 e = sub(p.p[1], p.p[0]), g = sub(p.p[2], p.p[0]);
        float l = len(e), x = dot(e, g) / mostf(l, 1e-9f);
        w.flat.p[t] = v3(mostf(l, 5e-4f * w.k), x, mostf(sqrtf(mostf(dot(g, g) - x * x, 0.f)), 5e-4f * w.k));
    }
    // ---- which faces meet
    Keyeds sides = sides_of(m, w.tris, NULL, threads);
    // A splinter of a face, as a thinned body has them, turns with the least move of a corner, and no one sees it.
    Flags sliver = {0};
    ZEROES(m, sliver, n);
    for (size_t t = 0; t < n; t++) { float a = len(normal(w.tris.p[t], at)); for (int i = 0; i < 3; i++) { V3 e = sub(AT(at, w.tris.p[t].v[(i + 1) % 3]), AT(at, w.tris.p[t].v[i])); sliver.p[t] |= a < 0.12f * dot(e, e); } }
    for (size_t i = 1; i < sides.n; i++) if (sides.p[i].key == sides.p[i - 1].key) {
        uint32_t a = sides.p[i - 1].v, b = sides.p[i].v;
        if (!sliver.p[a] && !sliver.p[b] && dot(unit(normal(w.tris.p[a], at)), unit(normal(w.tris.p[b], at))) > 0.5f) PUSH(m, w.level, (Edge){{a, b}});
    }
    joined(m, &w, sides);
    Flags outer = {0};
    ZEROES(m, outer, n);
    ZEROES(m, w.inside, n);
    for (size_t t = 0; t < n; t++) if (worn.p[t] > 0 && worn.p[t] % 2 == 0) outer.p[w.piece.p[t]] = 1;
    for (size_t t = 0; t < n; t++) w.inside.p[t] = worn.p[t] % 2 == 1 && outer.p[w.piece.p[t]];
    ZEROES(m, w.sides, f->joints.n);
    for (size_t j = 0; j < w.sides.n; j++) if (rig_twin(m, f->joints.p[j].name)) w.sides.p[j] = rig_is_left(f->joints.p[j].name) ? 1 : 2;
    covered(m, &w, worn, plate, w.garments + (uint32_t)plates.n, threads);
    // Pieces that are seen at rest, and of them those whose back is a good part of it.
    Ids sums[BROKEN_VIEWS] = {0};
    for (size_t v = 0; v < BROKEN_VIEWS; v++) ZEROES(m, sums[v], n * 2);
    Backs b = {&w, sums};
    share(BROKEN_VIEWS, 1, threads, back_some, &b);
    ZEROES(m, w.shown, n);
    ZEROES(m, w.thin, n);
    if (f->backs) {
        // Two faces back to back: which of the two is a hair nearer is nothing to who sees them, for an engine draws the right one.
        ZEROES(m, w.backed, n);
        for (size_t a = 0; a < n; a++) {
            const Tri3 x = tri_at(at, w.tris.p[a]);
            for (size_t b = 0; b < a && !w.backed.p[a]; b++) {
                const Tri3 y = tri_at(at, w.tris.p[b]);
                const V3 d = sub(add(x.p[0], add(x.p[1], x.p[2])), add(y.p[0], add(y.p[1], y.p[2])));
                if (dot(d, d) < 1e-6f && dot(unit(normal(w.tris.p[a], at)), unit(normal(w.tris.p[b], at))) < -.9f) w.backed.p[a] = w.backed.p[b] = 1;
            }
        }
    }
    for (size_t p = 0; p < n; p++) {
        size_t front = 0, back = 0;
        for (size_t v = 0; v < BROKEN_VIEWS; v++) { front += sums[v].p[p * 2]; back += sums[v].p[p * 2 + 1]; }
        w.shown.p[p] = front + back > 0;
        w.thin.p[p] = back * 12 > front;
    }
    // A crowd's cloth is of one thickness, in a material that is drawn on both its sides: its back is meant to be seen. A file does not say what is cloth.
    const Ids slots = layer_or(m, &f->mesh, "mat", n);
    for (size_t s = 0; s < f->look.materials.n; s++) if (broken_thin(&f->look.materials.p[s])) for (size_t t = 0; t < n; t++) if (slots.p[t] == s && (worn.p[t] > 0 || !mesh_layer(&f->mesh, "worn"))) w.thin.p[w.piece.p[t]] = 1;
    for (size_t s = 0; f->joints.n < 2 && s < f->look.materials.n; s++) if (two_sided(&f->look.materials.p[s])) for (size_t t = 0; t < n; t++) if (slots.p[t] == s) w.thin.p[w.piece.p[t]] = 1;
    // A fin, a wing, a leaf of a file: an open sheet in a material drawn on both sides. A sleeve or a boot has as open an end, and is no sheet: into that one sees.
    if (strange(f)) sheets(&w, at, slots);
    // Within a lock of hair is hair, and what is cut out of cards is as hair is.
    Flags card = {0};
    ZEROES(m, card, n);
    for (size_t s = 0; s < f->look.materials.n; s++) if (cards(&f->look.materials.p[s])) for (size_t t = 0; t < n; t++) card.p[w.piece.p[t]] |= slots.p[t] == s;
    Ids of = {0};
    ZEROES(m, of, n);
    for (uint32_t t = 0; t < n; t++) if (w.piece.p[t] == t && (card.p[t] || hairy(broken_name(&w, t)))) {
        BrokenLock l = {.piece = t};
        for (int k = 0; k < 3; k++) PUSH(m, l.points, w.tris.p[t].v[k]);
        PUSH(m, w.locks, l);
        of.p[t] = (uint32_t)w.locks.n;
        w.thin.p[t] = 1;
    }
    for (size_t t = 0; w.locks.n && t < n; t++) { uint32_t i = of.p[w.piece.p[t]]; if (i) for (int k = 0; k < 3; k++) PUSH(m, w.locks.p[i - 1].points, w.tris.p[t].v[k]); }
    // Two strips that lie edge on edge as they stand are no seam: they part when the skin under them bends, and no gap is there.
    if (w.locks.n) {
        Flags lock = {0};
        ZEROES(m, lock, at.n);
        for (size_t i = 0; i < w.locks.n; i++) for (size_t k = 0; k < w.locks.p[i].points.n; k++) AT(lock, w.locks.p[i].points.p[k]) = 1;
        size_t kept = 0;
        for (size_t i = 0; i < w.seams.n; i++) if (!AT(lock, w.seams.p[i].v[0][0]) || !AT(lock, w.seams.p[i].v[1][0])) w.seams.p[kept++] = w.seams.p[i];
        w.seams.n = kept;
    }
    for (size_t i = 0; i < w.locks.n; i++) w.locks.p[i].long_ = mostf(reach_of(w.locks.p[i].points, at), 1e-3f * w.k);
    return w;
}

Floats broken_drawn(Mem *m, const BrokenWhole *w, V3s at) {
    Floats o = {0}, own = {0};
    SIZED(m, o, w->tris.n);
    for (size_t t = 0; t < o.n; t++) {
        V3 f = AT(w->flat, t);
        Tri3 c = tri_at(at, w->tris.p[t]);
        V3 e = mul(sub(c.p[1], c.p[0]), 1.f / f.c[0]), g = sub(c.p[2], c.p[0]);
        g = mul(sub(g, mul(e, f.c[1])), 1.f / f.c[2]);
        float p = dot(e, e), q = dot(g, g), r = dot(e, g);
        o.p[t] = sqrtf((p + q) / 2.f + hypotf((p - q) / 2.f, r));
    }
    if (!w->locks.n) return o;
    // A tuft of fur is a blade a millimetre wide at its root, of which the least move makes ten: that is as long as all of it is.
    SIZED(m, own, w->tris.n);
    FILL(own, -1.f);
    for (size_t i = 0; i < w->locks.n; i++) AT(own, w->locks.p[i].piece) = reach_of(w->locks.p[i].points, at) / w->locks.p[i].long_;
    for (size_t t = 0; t < o.n; t++) { float x = own.p[w->piece.p[t]]; if (!(x < 0.f)) o.p[t] = x; }
    return o;
}
Flags broken_folded(Mem *m, const BrokenWhole *w, V3s at) {
    V3s n = {0};
    Flags o = {0};
    SIZED(m, n, w->tris.n);
    ZEROES(m, o, w->tris.n);
    for (size_t t = 0; t < n.n; t++) n.p[t] = unit(normal(w->tris.p[t], at));
    // Outwards only: a crease, where skin meets skin at a bent elbow, is as it should be.
    for (size_t i = 0; i < w->level.n; i++) {
        const uint32_t *p = w->level.p[i].v;
        float c = dot(AT(n, p[0]), AT(n, p[1]));
        if (c > 0.5f) continue;
        Tri3 a = tri_at(at, w->tris.p[p[0]]), b = tri_at(at, w->tris.p[p[1]]);
        bool blade = c < -0.34f && dot(n.p[p[0]], sub(middle3(&b), middle3(&a))) < 0.f;
        for (int k = 0; k < 2; k++) o.p[p[k]] |= (uint8_t)(2 | blade);
    }
    return o;
}
/// All of a face hangs on one bone: no joint draws it out, only a shape does, and beside the corners of a mouth that opens wide skin is drawn out far.
static bool one_bone(const BrokenWhole *w, size_t t) {
    const size_t b = most_of(&AT(w->f->skin, AT(w->tris, t).v[0]));
    for (int k = 0; k < 3; k++) { const Hang *h = &AT(w->f->skin, w->tris.p[t].v[k]); for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.02f && h->c[i].bone != b) return false; }
    return true;
}
Flags broken_marks(Mem *m, const BrokenWhole *w, V3s at, Floats drawn) {
    Flags folded = broken_folded(m, w, at), fur = {0}, o = {0};
    ZEROES(m, fur, w->tris.n);
    SIZED(m, o, w->tris.n);
    // Fur bends as cloth does not: only how long it is counts.
    for (size_t i = 0; i < w->locks.n; i++) fur.p[w->locks.p[i].piece] = 1;
    // Behind shut lips a mouth's walls lie pressed together: they open by being drawn out, in folds, and nothing of that is torn.
    bool opens = false;
    for (size_t i = 0; i < w->f->morphs.n; i++) opens |= !strcmp(w->f->morphs.p[i].name, "jawOpen");
    for (size_t t = 0; t < o.n; t++) {
        uint32_t p = w->piece.p[t], far = AT(drawn, t) > (opens && one_bone(w, t) ? 3.f : 1.f) * DRAWN;
        // A face's back should not be seen but where it is a leaf or of one thickness.
        o.p[t] = (uint8_t)(w->leafy.p[t] || (opens && !strcmp(broken_name(w, t), "Mouth")) ? 0 : fur.p[p] ? far : far | (uint32_t)(folded.p[t] & 1) << 1 | (uint32_t)(!w->thin.p[p] && !(w->backed.n && w->backed.p[t])) << 2 | (uint32_t)(folded.p[t] & 2) << 2);
    }
    return o;
}

/// The bones a face hangs on are of both sides of the body.
static bool both(const BrokenWhole *w, size_t t) {
    uint32_t on = 0;
    for (int k = 0; k < 3; k++) { const Hang *h = &AT(w->f->skin, AT(w->tris, t).v[k]); for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.08f) on |= AT(w->sides, h->c[i].bone); }
    return on == 3;
}
/// The skin between a wing's fingers and arm, thin and of two sides: shut it lies in folds as a cloth does, and they pass through one another.
/// Its two sides change places where it is bent far, which nobody sees: an engine draws the one that looks this way, a hair behind the other.
static bool webbed(const BrokenWhole *w, size_t t) { return !strcmp(broken_name(w, t), "Membrane"); }
static bool hangs_free(const BrokenWhole *w, uint32_t part) { return part < w->hows.n && (w->hows.p[part] == ON_SKIRT || w->hows.p[part] == ON_SWINGS); }
static size_t first_of(const BrokenWhole *w, uint32_t layer) { for (size_t t = 0; layer && t < w->layer.n; t++) if (w->layer.p[t] == layer) return t; return NO_BONE; }

/// What is asked of what borders a heap: the layer it came through; how many sides there are, how many of them are that layer, as near as it, its
/// outside, and of any garment's outer side seen from before.
typedef struct { size_t n, own, near, out, dressed; } Border;
static Border border_of(const BrokenWhole *w, const BrokenPicture *p, const Heaps *h, size_t which, uint32_t l, Ids worn) {
    Border o = {0};
    Ats heap = heap_at(h, which);
    for (size_t q = 0; q < heap.n; q++) {
        size_t i = heap.p[q], by[4], many = beside(p, i, by), t = FACE(p, i);
        for (size_t k = 0; k < many; k++) {
            size_t j = by[k];
            if (AT(h->of, j) == which + 1) continue;
            o.n++;
            if (!AT(p->id, j)) continue;
            size_t u = FACE(p, j);
            // A plate that lies over another with its own edge goes through nothing.
            if (AT(w->layer, u) == l && !(l > w->garments && AT(w->hem, t))) {
                o.own++;
                o.near += p->z.p[i] > p->z.p[j] - 1.25f * w->px;
                o.out += !w->inside.p[u];
            }
            o.dressed += p->id.p[j] % 2 == 0 && worn.n && AT(worn, u) > 1 && worn.p[u] % 2 == 0;
        }
    }
    return o;
}
static int by_float(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
typedef struct { Mem *m; const BrokenWhole *w; V3s at; size_t frame; Floats drawn; Flags marks; Ids worn; BrokenSpots out[BROKEN_VIEWS]; } Seeing;
/// Backs of a wing's skin with its own front a wall behind them are taken off `on`.
static void sides_changed(const BrokenWhole *w, V3s at, size_t view, const BrokenPicture *p, Flags on) {
    for (size_t first = 0; first < on.n; first++) {
        if (!AT(on, first) || !(p->id.p[first] % 2) || !webbed(w, FACE(p, first))) continue;
        Mem own_;
        mem_open(&own_);
        const uint32_t part = w->part.p[FACE(p, first)];
        const BrokenPicture own = picture_of(&own_, w->tris, at, view, p->px, &w->part, part);
        for (size_t i = first; i < on.n; i++) {
            if (!on.p[i] || !(p->id.p[i] % 2) || w->part.p[FACE(p, i)] != part || !AT(own.id, i) || p->z.p[i] - own.z.p[i] >= WALL * w->k) continue;
            if (dot(unit(normal(w->tris.p[FACE(p, i)], at)), unit(normal(w->tris.p[FACE(&own, i)], at))) < -0.8f) on.p[i] = 0;
        }
        mem_close(&own_);
        return;                     // all of a wing's skin is one part
    }
}
static void see_one(Seeing *s, size_t view, Mem *m) {
    const BrokenWhole *w = s->w;
    float px = w->px, wide = px / w->k;
    BrokenPicture p = broken_picture(m, w->tris, s->at, view, px);
    #define SPOTTED(h, kind_, layer_, times_) (BrokenSpot){.kind = kind_, .cm2 = (float)(h).n * (wide * wide) * 1e4f * FROM[view].counts, .face = FACE(&p, (h).p[(h).n / 2]), .layer = layer_, .view = view, .frame = s->frame, .often = 1, .times = times_}
    Ids layers = {0};
    Flags has = {0}, on = {0};
    ZEROES(m, has, w->tris.n + 2);
    SIZED(m, on, p.id.n);
    for (size_t i = 0; i < p.id.n; i++) if (p.id.p[i]) { uint32_t l = AT(w->over, FACE(&p, i)); if (l && !AT(has, l)) { has.p[l] = 1; PUSH(m, layers, l); } }
    layers.n = distinct(layers);
    for (size_t q = 0; q < layers.n; q++) {
        uint32_t l = layers.p[q];
        size_t first = first_of(w, l);
        bool swings = first != NO_BONE && hangs_free(w, w->part.p[first]);
        for (size_t i = 0; i < on.n; i++) on.p[i] = p.id.p[i] && p.id.p[i] % 2 == 0 && w->over.p[FACE(&p, i)] == l;
        Heaps heaps = heaps_of(m, &p, on);
        for (size_t i = 0; i + 1 < heaps.from.n; i++) {
            Ats h = heap_at(&heaps, i);
            if (h.n <= 3) continue;
            Border b = border_of(w, &p, &heaps, i, l, s->worn);
            float n = (float)(b.n ? b.n : 1), all = (float)b.own / n;
            // What comes through is as near as what it comes through: what lies deeper is seen past an edge, as through a slit. And it has the
            // outside of that beside it: a thigh under a lifted hem lies amid the inside of the skirt and its lip, all of it farther back.
            bool through = all > 0.7f && (float)b.near / n > 0.3f * all && (float)b.out / n > OUTSIDE;
            // Skin well in from every edge of what covers it is seen past none of them: what shows of it amid clothes, of whichever of them,
            // shows through a slit or a gap, however deep in it lies. Beside the inside of a cuff it is seen up that, as it may be.
            bool gap = !swings && l <= w->garments && w->layer.p[FACE(&p, h.p[h.n / 2])] == 0 && (float)b.dressed / n > 0.85f;
            if (through || gap) PUSH(s->m, s->out[view], SPOTTED(h, BROKEN_THROUGH, l, 1.f));
        }
    }
    #define MARK(i) (AT(s->marks, FACE(&p, i)) & (p.id.p[i] % 2 ? 7 : 3))
    for (size_t i = 0; i < on.n; i++) on.p[i] = p.id.p[i] && MARK(i);
    sides_changed(w, s->at, view, &p, on);
    Heaps heaps = heaps_of(m, &p, on);
    for (size_t q = 0; q + 1 < heaps.from.n; q++) {
        Ats h = heap_at(&heaps, q);
        if (h.n <= 3) continue;
        // By what most of it is.
        static const uint8_t BITS[3] = {4, 1, 2};
        size_t many[3] = {0}, most = 0;
        for (size_t i = 0; i < h.n; i++) for (int k = 0; k < 3; k++) many[k] += (MARK(h.p[i]) & BITS[k]) != 0;
        for (size_t k = 1; k < 3; k++) if (many[k] > many[most]) most = k;
        Floats far = {0};
        SIZED(m, far, h.n);
        for (size_t i = 0; i < h.n; i++) far.p[i] = AT(s->drawn, FACE(&p, h.p[i]));
        qsort(far.p, far.n, sizeof *far.p, by_float);
        // Skin that lies smooth however far it is drawn is no shard, and two faces at an armpit no crumpled cloth.
        if (most == 1) {
            size_t rough = 0;
            for (size_t i = 0; i < h.n; i++) { size_t t = FACE(&p, h.p[i]); uint8_t a = s->marks.p[t]; float d = s->drawn.p[t]; rough += (a & 1) && (((a & 8) && d > 1.25f * DRAWN) || d > 2.f * DRAWN || both(w, t)); }
            if (rough * 4 < many[1]) continue;
        } else if (most == 2) {
            Ids f = {0};
            for (size_t i = 0; i < h.n; i++) { size_t t = FACE(&p, h.p[i]); if (s->marks.p[t] & 2) PUSH(m, f, (uint32_t)t); }
            if (distinct(f) < CRUMPLED) continue;
        }
        // The inside of a cloth that swings, with its own outside close behind: a fold went through the next one, and there is no hole.
        uint32_t part = w->part.p[FACE(&p, h.p[h.n / 2])];
        const bool web = webbed(w, FACE(&p, h.p[h.n / 2]));
        if (web && most == 2) continue;
        bool crossed = most == 0 && (web || hangs_free(w, part));
        if (crossed && !web) {
            Mem own_;
            mem_open(&own_);
            BrokenPicture own = picture_of(&own_, w->tris, s->at, view, px, &w->part, part);
            size_t n = 0;
            for (size_t i = 0; i < h.n; i++) n += AT(own.id, h.p[i]) > 0 && p.z.p[h.p[i]] - own.z.p[h.p[i]] < FOLD * w->k;
            crossed = n * 3 >= h.n * 2;
            mem_close(&own_);
        }
        BrokenKind kind = crossed ? BROKEN_CROSSED : most == 0 ? BROKEN_BACK : most == 1 ? BROKEN_DRAWN : BROKEN_FOLDED;
        PUSH(s->m, s->out[view], SPOTTED(h, kind, 0, far.p[far.n * 9 / 10]));
    }
}
static void see_some(void *of, size_t from, size_t to) { for (size_t v = from; v < to; v++) { Mem own; mem_open(&own); see_one(of, v, &own); mem_close(&own); } }
/// Seams that only lay edge on edge and have come apart: how large the gap is, a hand's breadth of it at a time.
typedef struct { int32_t at[3]; uint32_t v; float area; } Gap;
LIST(Gap, Gaps);
static int by_cell(const void *a, const void *b) { return cell_cmp(((const Gap *)a)->at, ((const Gap *)b)->at); }
static void opened(Mem *out_m, Mem *m, const BrokenWhole *w, V3s at, size_t frame, BrokenSpots *out) {
    V3s rest = w->f->mesh.at;
    Gaps sum = {0};
    for (size_t s = 0; s < w->seams.n; s++) {
        const uint32_t *a = w->seams.p[s].v[0], *b = w->seams.p[s].v[1];
        float gap = -0.f;
        for (int i = 0; i < 2; i++) gap += len(sub(AT(at, a[i]), AT(at, b[i])));
        gap = gap / 2.f;
        if (gap < 0.003f * w->k) continue;
        Gap g = {.v = a[0]};
        for (int k = 0; k < 3; k++) g.at[k] = whole32((double)floorf(AT(rest, a[0]).c[k] / (0.1f * w->k)));
        size_t i = 0;
        while (i < sum.n && cell_cmp(sum.p[i].at, g.at)) i++;
        if (i == sum.n) PUSH(m, sum, g);
        sum.p[i].area += gap * len(sub(at.p[a[0]], at.p[a[1]]));
    }
    if (!sum.n || w->f->blocks) return;
    qsort(sum.p, sum.n, sizeof *sum.p, by_cell);
    for (size_t i = 0; i < sum.n; i++) {
        // The last face that has it.
        size_t t = w->tris.n;
        while (t-- > 0) if (w->tris.p[t].v[0] == sum.p[i].v || w->tris.p[t].v[1] == sum.p[i].v || w->tris.p[t].v[2] == sum.p[i].v) break;
        PUSH(out_m, *out, (BrokenSpot){.kind = BROKEN_OPEN, .cm2 = sum.p[i].area / (w->k * w->k) * 1e4f, .face = t, .view = BROKEN_VIEWS, .frame = frame, .often = 1, .times = 1.f});
    }
}
BrokenSpots broken_seen(Mem *m, const BrokenWhole *w, V3s at, size_t frame, unsigned threads) {
    Mem own;
    mem_open(&own);
    Seeing s = {.m = &own, .w = w, .at = at, .frame = frame, .worn = dress_layer(&w->f->mesh, "worn")};
    s.drawn = broken_drawn(&own, w, at);
    s.marks = broken_marks(&own, w, at, s.drawn);
    share(BROKEN_VIEWS, 1, threads, see_some, &s);
    BrokenSpots o = {0};
    for (size_t v = 0; v < BROKEN_VIEWS; v++) for (size_t i = 0; i < s.out[v].n; i++) PUSH(m, o, s.out[v].p[i]);
    opened(m, &own, w, at, frame, &o);
    mem_close(&own);
    return o;
}

// ---- what needs no pose
/// A limb's bone and the same one of the other side: where each is and where it goes.
typedef struct { bool is; V3 own[2], other[2]; } Limb;
LIST(Limb, Limbs);
static void line_of(const Figure *f, Pose at, size_t j, V3 *out) {
    out[0] = out[1] = AT(at, j).t;
    for (size_t c = 0; c < f->joints.n; c++) if (f->joints.p[c].parent == j && len(sub(at.p[c].t, out[0])) > 1e-4f) { out[1] = at.p[c].t; return; }
    // The last of a limb goes on the way it came.
    size_t p = f->joints.p[j].parent;
    if (p != NO_BONE) out[1] = add(out[0], mul(sub(out[0], AT(at, p).t), 0.5f));
}
static Limbs limbs_of(Mem *m, const Figure *f) {
    static const char *const ALL[7] = {"thigh", "calf", "foot", "ball", "upperarm", "lowerarm", "hand"};
    Pose at = rig_stands(m, f);
    Limbs o = {0};
    ZEROES(m, o, f->joints.n);
    for (size_t j = 0; j < o.n; j++) {
        const char *name = f->joints.p[j].name;
        bool limb = false;
        for (int w = 0; w < 7; w++) { size_t k = 0; while (ALL[w][k] && (char)(name[k] >= 'A' && name[k] <= 'Z' ? name[k] + 32 : name[k]) == ALL[w][k]) k++; limb |= !ALL[w][k]; }
        const char *twin = limb ? rig_twin(m, name) : NULL;
        size_t other = twin ? rig_joint(f, twin) : NO_BONE;
        if (other == NO_BONE) continue;
        o.p[j].is = true;
        line_of(f, at, j, o.p[j].own);
        line_of(f, at, other, o.p[j].other);
    }
    return o;
}
/// How far a point is from a line between two.
static float off(V3 p, const V3 *l) { V3 d = sub(l[1], l[0]), g = sub(p, l[0]); float t = withinf(dot(d, g) / mostf(dot(d, d), 1e-12f), 0.f, 1.f); return len(sub(g, mul(d, t))); }

typedef struct { uint64_t d; size_t v; } Path;
LIST(Path, Paths);
static bool sooner(const Path *a, const Path *b) { return a->d != b->d ? a->d < b->d : a->v > b->v; }
static void way_in(Mem *m, Paths *h, Path w) {
    PUSH(m, *h, w);
    for (size_t i = h->n - 1; i && sooner(&h->p[i], &h->p[(i - 1) / 2]); i = (i - 1) / 2) { Path x = h->p[i]; h->p[i] = h->p[(i - 1) / 2]; h->p[(i - 1) / 2] = x; }
}
static Path way_out(Paths *h) {
    Path o = h->p[0];
    h->p[0] = h->p[--h->n];
    for (size_t i = 0;;) {
        size_t b = i;
        for (size_t c = 2 * i + 1; c < 2 * i + 3 && c < h->n; c++) if (sooner(&h->p[c], &h->p[b])) b = c;
        if (b == i) return o;
        Path x = h->p[i]; h->p[i] = h->p[b]; h->p[b] = x;
        i = b;
    }
}
typedef struct { V3s at; Ids points; IdsList next; } Net;
static Floats walk(Mem *m, const Net *n, size_t from) {
    Floats far = {0};
    SIZED(m, far, n->points.n);
    FILL(far, FLT_MAX);
    Paths heap = {0};
    way_in(m, &heap, (Path){0, from});
    AT(far, from) = 0.f;
    while (heap.n) {
        size_t v = way_out(&heap).v;
        Ids next = AT(n->next, v);
        for (size_t i = 0; i < next.n; i++) {
            size_t to = next.p[i];
            float d = far.p[v] + len(sub(AT(n->at, n->points.p[v]), AT(n->at, AT(n->points, to))));
            if (d < far.p[to] - 1e-7f) {
                float x = d * 1e6f;
                far.p[to] = d;
                way_in(m, &heap, (Path){x >= 18446744073709551616.f ? UINT64_MAX : x > 0.f ? (uint64_t)x : 0, to});
            }
        }
    }
    return far;
}
static size_t furthest(Floats far) { size_t b = NO_BONE; for (size_t i = 0; i < far.n; i++) if (far.p[i] < FLT_MAX && (b == NO_BONE || rank(far.p[i]) > rank(far.p[b]))) b = i; return b == NO_BONE ? 0 : b; }
static float wide_of(V3s at, Ids set) {
    V3 c = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < set.n; i++) c = add(c, AT(at, set.p[i]));
    c = mul(c, 1.f / (float)(set.n ? set.n : 1));
    float o = 0.f;
    for (size_t i = 0; i < set.n; i++) o = mostf(o, len(sub(at.p[set.p[i]], c)));
    return o;
}
/// A point of a piece by where it is, to a hundredth of a millimetre.
typedef struct { int64_t at[3]; uint32_t i; } Same;
LIST(Same, Sames);
static int same_cmp(const Same *a, const Same *b) { for (int k = 0; k < 3; k++) if (a->at[k] != b->at[k]) return a->at[k] < b->at[k] ? -1 : 1; return 0; }
static int by_same(const void *a, const void *b) { int o = same_cmp(a, b); uint32_t x = ((const Same *)a)->i, y = ((const Same *)b)->i; return o ? o : (x > y) - (x < y); }
static int64_t whole64(double x) { return x >= 9223372036854775808. ? INT64_MAX : x > -9223372036854775808. ? (int64_t)x : x < 0. ? INT64_MIN : 0; }
static uint32_t rank_in(Ids points, uint32_t v) { size_t lo = 0, hi = points.n; while (lo < hi) { size_t mid = (lo + hi) / 2; if (points.p[mid] < v) lo = mid + 1; else hi = mid; } return (uint32_t)lo; }
/// The points at each end of a long thin piece, by how far they are along it; none of one that goes round.
static bool ends_of(Mem *m, const BrokenWhole *w, Ids ts, Ids points, Ids out[2]) {
    V3s at = w->f->mesh.at;
    // Sides that only lie edge on edge are one all the same.
    Sames same = {0};
    Ids first = {0};
    SIZED(m, same, points.n);
    SIZED(m, first, points.n);
    for (uint32_t i = 0; i < points.n; i++) { same.p[i].i = i; for (int k = 0; k < 3; k++) same.p[i].at[k] = whole64(round((double)AT(at, points.p[i]).c[k] * 1e5)); }
    if (same.n) qsort(same.p, same.n, sizeof *same.p, by_same);
    for (size_t i = 0; i < same.n; i++) AT(first, same.p[i].i) = i && !same_cmp(&same.p[i - 1], &same.p[i]) ? first.p[same.p[i - 1].i] : same.p[i].i;
    Net net = {.at = at, .points = points};
    ZEROES(m, net.next, points.n);
    for (size_t i = 0; i < ts.n; i++) for (int k = 0; k < 3; k++) {
        Tri t = AT(w->tris, ts.p[i]);
        uint32_t a = AT(first, rank_in(points, t.v[k])), b = AT(first, rank_in(points, t.v[(k + 1) % 3]));
        PUSH(m, AT(net.next, a), b);
        PUSH(m, AT(net.next, b), a);
    }
    size_t a = furthest(walk(m, &net, 0));
    Floats from = walk(m, &net, a);
    size_t b = furthest(from);
    Floats back = walk(m, &net, b);
    float long_ = AT(from, b), near = 0.01f * w->k + long_ * 0.01f;
    // One that goes round has no end: a point half way is as far from both by either way, and what lies past the ends is wide.
    Ids middle = {0};
    out[0] = out[1] = (Ids){0};
    for (size_t i = 0; i < points.n; i++) {
        if (from.p[i] < near) PUSH(m, out[0], points.p[i]);
        if (back.p[i] < near) PUSH(m, out[1], points.p[i]);
        if (fabsf(from.p[i] - long_ / 2.f) < 0.01f * w->k) PUSH(m, middle, points.p[i]);
    }
    return !(long_ < 0.05f * w->k || !middle.n || wide_of(at, middle) > 0.25f * long_ || wide_of(at, out[0]) > 0.25f * long_);
}
static float area_of(const BrokenWhole *w, size_t t) { return len(normal(AT(w->tris, t), w->f->mesh.at)) / 2.f / (w->k * w->k) * 1e4f; }
static BrokenSpot spot_of(BrokenKind kind, float cm2, size_t face) { return (BrokenSpot){.kind = kind, .cm2 = cm2, .face = face, .view = BROKEN_VIEWS, .often = 1, .times = 1.f}; }
typedef struct { const BrokenWhole *w; Bvh tree; IdsList own; BrokenSpots found; Flags is; } Loosening;
/// The faces whose own box comes into this one, in the order they lie in: a foreign file has a hundred thousand crumbs, and all its faces were gone through for each.
static Ids faces_about(Mem *m, const Bvh *b, V3 lo, V3 hi) {
    Ids o = {0};
    uint32_t stack[128] = {0};
    for (size_t n = 1; n;) {
        const BvhNode *x = &AT(b->nodes, SPOT(stack, --n));
        bool in = true;
        for (int i = 0; in && i < 3; i++) in = x->hi.c[i] > lo.c[i] && x->lo.c[i] < hi.c[i];
        if (!in) continue;
        if (!x->count) { SPOT(stack, n) = x->first; n++; SPOT(stack, n) = x->right; n++; continue; }
        for (uint32_t k = x->first; k < x->first + x->count; k++) {
            const uint32_t t = AT(b->order, k);
            const Tri3 c = AT(b->tris, t);
            for (int i = 0; in && i < 3; i++) in = (c.p[0].c[i] > lo.c[i] || c.p[1].c[i] > lo.c[i] || c.p[2].c[i] > lo.c[i]) && (c.p[0].c[i] < hi.c[i] || c.p[1].c[i] < hi.c[i] || c.p[2].c[i] < hi.c[i]);
            if (in) PUSH(m, o, t);
            in = true;
        }
    }
    o.n = distinct(o);
    return o;
}
static bool loose_one(const BrokenWhole *w, const Bvh *tree, Ids ts, Mem *m, BrokenSpot *out) {
    V3s at = w->f->mesh.at;
    float k = w->k;
    Ids points = {0};
    for (size_t i = 0; i < ts.n; i++) for (int c = 0; c < 3; c++) PUSH(m, points, AT(w->tris, ts.p[i]).v[c]);
    points.n = distinct(points);
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < points.n; i++) { V3 p = AT(at, points.p[i]); lo = lower(lo, p); hi = upper(hi, p); }
    // What else there is about it.
    float reach = 0.03f * k;
    uint32_t mine = w->piece.p[ts.p[0]];
    Tri3s near_ = {0};
    const V3 wide_ = v3(reach, reach, reach);
    const Ids about = faces_about(m, tree, sub(lo, wide_), add(hi, wide_));
    for (size_t i = 0; i < about.n; i++) if (AT(w->piece, about.p[i]) != mine) PUSH(m, near_, tri_at(at, w->tris.p[about.p[i]]));
    Bvh near = bvh_new(m, near_, 1);
    Floats gap = {0};
    SIZED(m, gap, points.n);
    float least = FLT_MAX, size = len(sub(hi, lo));
    for (size_t i = 0; i < points.n; i++) { Near q; gap.p[i] = bvh_nearest(&near, at.p[points.p[i]], reach, &q) ? q.d : FLT_MAX; least = leastf(least, gap.p[i]); }
    // Nor do its sides go through anything where no point of it is; and what no one sees may lie as it likes.
    bool loose = least > 0.01f * k && size < 0.6f * k && w->shown.p[mine];
    for (size_t i = 0; loose && i < ts.n; i++) for (int c = 0; c < 3; c++) { Tri t = w->tris.p[ts.p[i]]; Hit h; loose = loose && !bvh_between(&near, at.p[t.v[c]], at.p[t.v[(c + 1) % 3]], &h); }
    if (loose) {
        float sum = -0.f;
        for (size_t i = 0; i < ts.n; i++) sum += area_of(w, ts.p[i]);
        *out = spot_of(BROKEN_LOOSE, sum, ts.p[0]);
        return true;
    }
    Ids ends[2];
    if (!strap(broken_name(w, ts.p[0])) || !ends_of(m, w, ts, points, ends)) return false;
    // One end may hang; with both in the air it holds nothing.
    size_t free_ = 0, face = 0;
    Bvh all = {0};
    for (int e = 0; e < 2; e++) {
        float far = FLT_MAX;
        for (size_t i = 0; i < ends[e].n; i++) far = leastf(far, AT(gap, rank_in(points, ends[e].p[i])));
        if (!(far > 0.012f * k)) continue;
        // Nor is one in the air that nobody sees: it is in the body, or under a coat.
        if (!all.nodes.n) { Tris t = {0}; for (size_t i = 0; i < w->tris.n; i++) if (w->piece.p[i] != mine) PUSH(m, t, w->tris.p[i]); all = tree_of(m, at, t, 1); }
        uint32_t v = AT(ends[e], 0);
        bool bare = false;
        for (size_t q = 0; !bare && q < BROKEN_VIEWS; q++) { Hit h; bare = !bvh_ray(&all, AT(at, v), eye_of(q).eye, 1e3f, &h); }
        if (!bare || free_++) continue;
        face = ts.p[0];
        for (size_t i = 0; i < ts.n; i++) { Tri t = w->tris.p[ts.p[i]]; if (t.v[0] == v || t.v[1] == v || t.v[2] == v) { face = ts.p[i]; break; } }
    }
    if (free_) *out = spot_of(BROKEN_END, free_ > 1 ? 2.f * MUCH : LEAST, face);
    return free_ > 0;
}
static void loose_some(void *of, size_t from, size_t to) {
    Loosening *l = of;
    for (size_t p = from; p < to; p++) {
        Ids ts = AT(l->own, p);
        AT(l->is, p) = 0;
        const BrokenWhole *w = l->w;
        // A hand out of a wide sleeve is on its arm, though that was left out under the cloth.
        if (!ts.n || ts.n * 2 >= w->tris.n || w->leafy.p[ts.p[0]] || (w->garments > 0 && w->part.p[ts.p[0]] == 0 && w->layer.p[ts.p[0]] == 0 && (!w->f->parts.n || !w->f->parts.p[0][0]))) continue;
        Mem own;
        mem_open(&own);
        l->is.p[p] = loose_one(w, &l->tree, ts, &own, &AT(l->found, p));
        mem_close(&own);
    }
}
/// Weights that go to the other limb, pieces with nothing near them, straps that end in the air.
BrokenSpots broken_still(Mem *m, const BrokenWhole *w, unsigned threads) {
    const Figure *f = w->f;
    BrokenSpots o = {0};
    size_t n = w->tris.n;
    // ---- weights
    Limbs limbs = limbs_of(m, f);
    Flags wrong = {0};
    ZEROES(m, wrong, f->mesh.at.n);
    for (size_t v = 0; v < wrong.n; v++) for (int i = 0; i < HANGS; i++) {
        Share s = AT(f->skin, v).c[i];
        if (!(s.by > 0.25f) || !AT(limbs, s.bone).is) continue;
        float a = off(f->mesh.at.p[v], limbs.p[s.bone].own), b = off(f->mesh.at.p[v], limbs.p[s.bone].other);
        wrong.p[v] |= a > 0.08f * w->k && a > 2.5f * b;
    }
    LIST(BrokenLock, Parts);
    Parts sum = {0};                                         // of each part its first such face, and how much
    for (size_t t = 0; t < n; t++) if (wrong.p[w->tris.p[t].v[0]] || wrong.p[w->tris.p[t].v[1]] || wrong.p[w->tris.p[t].v[2]]) {
        size_t i = 0;
        while (i < sum.n && w->part.p[sum.p[i].piece] != w->part.p[t]) i++;
        if (i == sum.n) PUSH(m, sum, (BrokenLock){.piece = (uint32_t)t});
        sum.p[i].long_ += area_of(w, t);
    }
    for (size_t i = 1; i < sum.n; i++) for (size_t j = i; j && w->part.p[sum.p[j].piece] < w->part.p[sum.p[j - 1].piece]; j--) { BrokenLock x = sum.p[j]; sum.p[j] = sum.p[j - 1]; sum.p[j - 1] = x; }
    for (size_t i = 0; i < sum.n; i++) PUSH(m, o, spot_of(BROKEN_LIMB, sum.p[i].long_, sum.p[i].piece));
    // ---- pieces
    Loosening l = {.w = w};
    Ids slot = {0};
    ZEROES(m, slot, n);
    for (uint32_t t = 0; t < n; t++) { uint32_t p = w->piece.p[t]; if (p == t) { PUSH(m, l.own, (Ids){0}); slot.p[t] = (uint32_t)l.own.n; } PUSH(m, AT(l.own, slot.p[p] - 1), t); }
    if (l.own.n < 2) return o;
    l.tree = tree_of(m, f->mesh.at, w->tris, threads);
    SIZED(m, l.found, l.own.n);
    SIZED(m, l.is, l.own.n);
    share(l.own.n, 1, threads, loose_some, &l);
    for (size_t p = 0; p < l.own.n; p++) if (l.is.p[p]) PUSH(m, o, l.found.p[p]);
    return o;
}

// ---- what is told
typedef struct { uint32_t votes; size_t k; } Vote;
LIST(Vote, Votes);
static int by_votes(const void *a, const void *b) { const Vote *x = a, *y = b; return x->votes != y->votes ? (x->votes < y->votes) - (x->votes > y->votes) : (x->k > y->k) - (x->k < y->k); }
static int by_at(const void *a, const void *b) { size_t x = *(const size_t *)a, y = *(const size_t *)b; return (x > y) - (x < y); }
/// Poses of a clip that are looked at: evenly apart, and those where most joints are bent furthest.
Ats broken_times(Mem *m, const Figure *f, const Clip *c) {
    size_t n = c->frames.n, step = every_of(n, TIMES);
    Ats o = {0};
    for (size_t i = 0; i < n; i += step) PUSH(m, o, i);
    if (step < 2) return o;
    Votes votes = {0};
    SIZED(m, votes, n);
    for (size_t k = 0; k < n; k++) votes.p[k] = (Vote){0, k};
    for (size_t j = 0; j < f->joints.n; j++) {
        size_t b = 0;
        float most = 0.f;
        for (size_t k = 0; k < n; k++) {
            Quat q = AT(c->frames.p[k], j).r, r = f->joints.p[j].rest.r;
            float d = -0.f;
            for (int i = 0; i < 4; i++) d += q.c[i] * r.c[i];
            d = 1.f - fabsf(d);
            if (!k || rank(d) > rank(most)) { most = d; b = k; }
        }
        if (most > 0.03f) votes.p[b].votes++;
    }
    size_t left = 0;
    for (size_t k = 0; k < n; k++) if (votes.p[k].votes && k % step) votes.p[left++] = votes.p[k];
    if (left) qsort(votes.p, left, sizeof *votes.p, by_votes);
    for (size_t i = 0; i < left && i < 4; i++) PUSH(m, o, votes.p[i].k);
    if (o.n) qsort(o.p, o.n, sizeof *o.p, by_at);
    return o;
}
/// Whether a person sees it at two metres; what no picture was needed for is as wrong as one finds it.
static bool bad(const BrokenWhole *w, const BrokenSpot *s) {
    if (s->kind == BROKEN_LOOSE) return false;
    if (s->kind == BROKEN_CROSSED) return s->cm2 >= 40.f * MUCH;
    if (s->kind == BROKEN_LIMB) return s->cm2 >= 4.f * MUCH;
    // A thing without bones may have a slit, and an eye at one sees a little of the inside: told, but it stops nothing.
    if (s->kind == BROKEN_BACK && w->f->joints.n < 2 && s->cm2 * w->k * w->k < 1.f) return false;
    if (s->kind == BROKEN_DRAWN && both(w, s->face)) return s->cm2 >= MUCH && s->times > 2.f * DRAWN;
    // A lip or a cheek that a shape rolls in lies in small folds.
    if (s->kind == BROKEN_FOLDED && w->f->morphs.n && one_bone(w, s->face)) return s->cm2 >= 4.f * MUCH;
    return s->cm2 >= MUCH;
}
/// The back of a face is seen: whether the eye looks in through an opening, and at which rim, or the face is turned round, or its piece has no opening at all: a skin that goes
/// through itself. Of a body as it stands.
typedef enum { INTO_UNKNOWN, INTO_OPENING, INTO_TURNED, INTO_CROSSED } Into;
static Into seen_into(const BrokenWhole *w, const BrokenSpot *s, V3 *rim) {
    if (s->view >= BROKEN_VIEWS) return INTO_UNKNOWN;
    Mem own;
    mem_open(&own);
    const V3s at = w->f->mesh.at;
    const Tri3 face = tri_at(at, AT(w->tris, s->face));
    const V3 mid = middle3(&face), front = unit(normal(w->tris.p[s->face], at)), eye = eye_of(s->view).eye;
    // The edges of one face alone: the one nearest to the way from it to the eye.
    const Keyeds sides = sides_of(&own, w->tris, NULL, 1);
    float near = FLT_MAX;
    for (size_t i = 0; i < sides.n; i++) {
        if ((i && sides.p[i - 1].key == sides.p[i].key) || (i + 1 < sides.n && sides.p[i + 1].key == sides.p[i].key)) continue;
        const Tri t = w->tris.p[sides.p[i].v];
        for (int k = 0; k < 3; k++) {
            if (side_key(t.v[k], t.v[(k + 1) % 3]) != sides.p[i].key) continue;
            const V3 p = mul(add(at.p[t.v[k]], at.p[t.v[(k + 1) % 3]]), 0.5f), to = sub(p, mid);
            const float along = dot(to, eye), off_ = len(sub(to, mul(eye, along)));
            if (along > 0.f && off_ < near) { near = off_; *rim = p; }
        }
    }
    // Nothing before its front: that is the outside, so what is seen is the inside of a wall that is as it should be. Its front looks at another wall
    // behind it: it is the outside that is seen, turned round. (A plate close under another has it before its front too, and tells nothing.)
    V3 lo = mid, hi = mid;
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], at.p[i].c[k]); hi.c[k] = mostf(hi.c[k], at.p[i].c[k]); }
    const float size = len(sub(hi, lo));
    const Bvh all = tree_of(&own, at, w->tris, 1);
    Hit h;
    const bool shut = bvh_ray(&all, add(mid, mul(front, 1e-3f * size)), front, 2.f * size, &h);
    // The piece it is of, by its points: whether an edge of it is open.
    Ids up = {0};
    SIZED(&own, up, at.n);
    for (size_t i = 0; i < at.n; i++) up.p[i] = (uint32_t)i;
    for (size_t t = 0; t < w->tris.n; t++) { join(up, w->tris.p[t].v[0], w->tris.p[t].v[1]); join(up, w->tris.p[t].v[1], w->tris.p[t].v[2]); }
    const uint32_t piece = root(up, w->tris.p[s->face].v[0]);
    bool open = false;
    for (size_t i = 0, j; i < sides.n && !open; i = j) {
        for (j = i + 1; j < sides.n && sides.p[j].key == sides.p[i].key;) j++;
        const Tri t = w->tris.p[sides.p[i].v];
        if (root(up, t.v[0]) != piece) continue;
        // Two faces of one skin run their edge each the other way.
        int runs = 0;
        for (size_t q = i; q < j; q++) { const Tri x = w->tris.p[sides.p[q].v]; for (int k = 0; k < 3; k++) if (side_key(x.v[k], x.v[(k + 1) % 3]) == sides.p[i].key) runs += x.v[k] < x.v[(k + 1) % 3] ? 1 : -1; }
        open = runs != 0;
    }
    double volume = 0.;
    for (size_t t = 0; t < w->tris.n; t++) if (root(up, w->tris.p[t].v[0]) == piece) { const Tri3 x = tri_at(at, w->tris.p[t]); volume += ddot(wide(sub(x.p[0], mid)), dcross(wide(sub(x.p[1], mid)), wide(sub(x.p[2], mid)))); }
    const Into o = !open && volume > 0. ? INTO_CROSSED : shut && h.t > 0.1f * size && near > 0.02f * size ? INTO_TURNED : near < (shut ? 0.02f : 0.15f) * size ? INTO_OPENING : INTO_UNKNOWN;
    mem_close(&own);
    return o;
}
/// What left out a piece of the same thing within 5 cm of a face, as it stood when it was dressed: its name, or NULL. "" for one not known.
static const char *hider_of(const BrokenWhole *w, size_t face) {
    const Tri3 t = tri_at(w->f->mesh.at, AT(w->tris, face));
    const V3 mid = middle3(&t);
    const RigHid *best = NULL;
    float near = 0.05f * mostf(w->k, 0.2f);
    for (size_t i = 0; i < w->f->hid.n; i++) {
        const RigHid *h = &w->f->hid.p[i];
        const float d = len(sub(h->at, mid));
        if (h->of == w->part.p[face] && d < near) { near = d; best = h; }
    }
    if (!best) return NULL;
    for (size_t i = 0; i < w->part.n; i++) if (w->part.p[i] + 1 == best->by) return broken_name(w, i);
    return "";
}
/// The finding, with where, when, seen from where, why, and what to do.
static RigFinding finding_of(Mem *m, const BrokenWhole *w, const BrokenSpot *s, const char *also, const Clip *c, size_t poses) {
    const Figure *f = w->f;
    size_t b = most_of(&AT(f->skin, AT(w->tris, s->face).v[0])), cover = first_of(w, s->layer);
    const char *name = broken_name(w, s->face), *bone = b < f->joints.n ? f->joints.p[b].name : "", *over = cover != NO_BONE ? broken_name(w, cover) : NULL;
    uint32_t v = w->tris.p[s->face].v[0], part = w->part.p[s->face];
    V3 p = c && s->frame < c->frames.n ? rig_there(m, f, c->frames.p[s->frame], v) : AT(f->mesh.at, v);
    float counts = s->view < BROKEN_VIEWS ? FROM[s->view].counts : 1.f;
    // `cm2` is as of a person that size; told is what it is on the thing itself.
    const double real = (double)(s->cm2 / counts * w->k * w->k);
    const char *cm2 = rig_words(m, real < 9.5 ? "%.2g cm2" : "%.0f cm2", real);
    double times = (double)s->times;
    // What hangs over all else, a tabard or a cape, is of no layer either, and no skin.
    bool skin = w->layer.p[s->face] == 0 && !(f->sewn && part >= f->sewn), twisted = f->driven.n > 0, hand = false;
    AdviceHow how = part < w->hows.n ? w->hows.p[part] : ON_OTHER, wide = cover != NO_BONE && w->part.p[cover] < w->hows.n ? w->hows.p[w->part.p[cover]] : ON_OTHER;
    static const char *const HAND[6] = {"hand", "thumb", "index", "middle", "ring", "pinky"};
    for (int i = 0; i < 6; i++) hand |= begins(bone, HAND[i]);
    const char *what = "", *fix = "", *by;
    Into into = INTO_UNKNOWN;
    V3 rim = v3(0.f, 0.f, 0.f);
    switch (s->kind) {
        case BROKEN_THROUGH: what = rig_words(m, "%s shows through %s, %s of it", name, over ? over : "what is over it", cm2); fix = advice_room(m, wide, over ? over : ""); break;
        case BROKEN_DRAWN:
            if (both(w, s->face)) {
                what = rig_words(m, "%s is one web from one side of the body to the other, drawn out %.0f times, %s", name, times, cm2);
                fix = how == ON_SKIRT ? advice_torn(m, how, twisted) : "the two legs or arms are one piece there: more room between them (legs further apart, plates that stand out less, a narrower wide=), then see it again";
            } else if (hand) {
                what = rig_words(m, "%s is torn out in shards, %.0f times its length, %s", name, times, cm2);
                fix = "the hand is bent further than its skin goes: a thicker or thinner thing to hold, roll= or seat= of the grip, or fingers less closed";
            } else { what = rig_words(m, "%s is drawn out to %.0f times its length, %s", name, times, cm2); fix = skin && w->f->morphs.n && one_bone(w, s->face) ? "no joint bends there, a shape of the face draws it out: less of what f.face() or f.express() asks for at that time" : skin && how != ON_SKIN ? advice_skin(m, twisted, "") : advice_torn(m, how, twisted); }
            break;
        case BROKEN_FOLDED: what = rig_words(m, "%s lies folded in blades, %s", name, cm2); fix = skin && w->f->morphs.n && one_bone(w, s->face) ? "no joint bends there, a shape of the face folds it: less of what f.face() or f.express() asks for at that time" : skin ? advice_skin(m, twisted, "more tris=, ") : "the cloth lies crumpled into itself: less wide= or long=, fewer things under it, or a smaller step="; break;
        case BROKEN_BACK:
            into = c ? INTO_UNKNOWN : seen_into(w, s, &rim);
            what = rig_words(m, into == INTO_TURNED ? "faces of %s are turned round, their back is seen, %s" : into == INTO_OPENING ? "through an opening of %s one sees the back of a wall, %s" : into == INTO_CROSSED ? "one sees into %s though none of it is open there: its skin goes through itself, %s" : "one sees into %s, its wrong side out or a hole in it, %s", name, cm2);
            by = w->f->joints.n < 2 ? NULL : hider_of(w, s->face);
            fix = by && by[0] ? rig_words(m, "%s covers it and left out what lay under it there: hide=False where %s is put on, or a longer one", by, by)
                : skin ? "nothing was left out of it there, so hide= does not help: more room or length in what lies over it, or bend that joint less" : how == ON_SKIRT || how == ON_SWINGS ? advice_torn(m, how, twisted) : "it is turned inside out there or crosses itself: more ease=, less in its way, or bend that joint less";
            if (skin && w->f->joints.n < 2) fix = "it is turned inside out there, or its wall has a hole or no inside: thicken(), mend()";
            if (into == INTO_TURNED) fix = "turn the order of the corners of those faces, or mend(); a piece mirrored by hand has all of them round";
            if (into == INTO_CROSSED) fix = "where two walls meet at a line, as at the foot of a ridge, keep them apart, or make them one: a.join(b), .remesh()";
            if (into == INTO_OPENING) fix = rig_words(m, "a slit or a mouth that is meant is no fault, but give such a wall an inside (thicken(), a lining); else close the gap whose rim is at (%.3f, %.3f, %.3f)", (double)rim.c[0], (double)rim.c[1], (double)rim.c[2]);
            break;
        case BROKEN_CROSSED: what = rig_words(m, "a fold of %s goes through the next one, %s of its inside seen", name, cm2); fix = advice_torn(m, how, twisted); break;
        case BROKEN_OPEN: what = rig_words(m, "a seam of %s has come open, %s of gap", name, cm2); fix = "its two edges hang on different bones: weld them (mend()), or make it one piece"; break;
        case BROKEN_LOOSE: what = rig_words(m, "a piece of %s hangs in the air, a centimetre or more from anything", name); fix = "sink it into what holds it, or add what it hangs by; one meant to float is an asset of its own, or accept it"; break;
        case BROKEN_END: what = rig_words(m, s->cm2 > MUCH ? "both ends of %s stop in the air" : "an end of %s stops in the air", name); fix = "carry its last point into what it is fixed to: a buckle, a seam, a belt, or join both ends to a ring"; break;
        case BROKEN_LIMB: what = rig_words(m, "%s hangs on a bone of the other limb, %s of it", name, cm2); fix = "bone= on that part, or more room between the limbs where it is made"; break;
        default: give_up("a kind of what is broken");
    }
    if (strange(w->f)) switch (s->kind) {
        case BROKEN_DRAWN: fix = "its points go with bones that part there: share the bend out over more of them, a bone half way (a twist), more triangles across it, or bend it less"; break;
        case BROKEN_FOLDED: fix = "smoother weights and more triangles across the bend, or bend it less"; break;
        case BROKEN_BACK:
            fix = into == INTO_TURNED ? "turn the order of the corners of those faces" : into == INTO_CROSSED ? "where two walls meet at a line keep them apart, or make them one"
                : into == INTO_OPENING ? rig_words(m, "a slit or a mouth that is meant is no fault, but give such a wall an inside; else close the gap whose rim is at (%.3f, %.3f, %.3f)", (double)rim.c[0], (double)rim.c[1], (double)rim.c[2])
                : "carry the end one looks into on under what lies next to it, close it, or give it an inside";
            break;
        case BROKEN_CROSSED: fix = "keep the two folds apart, or bend it less"; break;
        case BROKEN_OPEN: fix = "its two edges hang on different bones: give both the same weights"; break;
        case BROKEN_LIMB: fix = "give those points the weights of their own limb, or more room between the limbs"; break;
        case BROKEN_THROUGH: case BROKEN_LOOSE: case BROKEN_END: default: break;
    }
    // To a millimetre of what is no larger than a helmet.
    const int fine = w->k < 0.35f ? 3 : 2;
    const char *place_ = rig_words(m, "near %s at (%.*f, %.*f, %.*f)", bone, fine, (double)p.c[0], fine, (double)p.c[1], fine, (double)p.c[2]), *when = c ? rig_words(m, "at %.2f s", (double)((float)s->frame / c->fps)) : "standing";
    bool still = s->kind == BROKEN_LOOSE || s->kind == BROKEN_END || s->kind == BROKEN_LIMB, seen = s->view < BROKEN_VIEWS;
    RigFinding o = {.check = s->kind == BROKEN_THROUGH ? "shows" : s->kind == BROKEN_LOOSE || s->kind == BROKEN_END ? "loose" : "torn", .error = bad(w, s), .fix = fix};
    o.message = still ? rig_words(m, "%s, %s", what, place_) : rig_words(m, "%s, %s, %s%s%s%s", what, place_, when, poses > 1 && s->often * 2 >= poses ? ", and most of the time" : "", seen ? ", seen from " : "", seen ? FROM[s->view].name : "");
    o.message = rig_words(m, "%s%s", o.message, also);
    const char *of[3] = {over ? over : "", name, bone};
    for (int i = 0; i < 3; i++) if (of[i][0] && (!o.of.n || strcmp(o.of.p[o.of.n - 1], of[i]))) PUSH(m, o.of, of[i]);
    return o;
}
RigFinding broken_finding(Mem *m, const BrokenWhole *w, const BrokenSpot *s, const Clip *c, size_t poses) { return finding_of(m, w, s, "", c, poses); }
static V3 corner_of(const BrokenWhole *w, size_t t) { return w->f->mesh.at.p[w->tris.p[t].v[0]]; }
/// Those that are of a whole piece, not of a place on one.
static bool of_piece(const BrokenSpot *s) { return s->kind == BROKEN_LOOSE || s->kind == BROKEN_END; }
/// The piece a face is of, to find it by where one material holds many: how large it is, and its middle.
static const char *piece_said(Mem *m, const BrokenWhole *w, size_t face) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t t = 0; t < w->tris.n; t++) if (AT(w->piece, t) == AT(w->piece, face)) for (int k = 0; k < 3; k++) { const V3 p = AT(w->f->mesh.at, w->tris.p[t].v[k]); lo = lower(lo, p); hi = upper(hi, p); }
    const V3 size = mul(sub(hi, lo), 100.f), mid = mul(add(lo, hi), .5f);
    return rig_words(m, "the piece of %.1f x %.1f x %.1f cm round (%.3f, %.3f, %.3f)", (double)size.c[0], (double)size.c[1], (double)size.c[2], (double)mid.c[0], (double)mid.c[1], (double)mid.c[2]);
}
static bool near_of(const BrokenWhole *w, const BrokenSpot *a, const BrokenSpot *b) { return a->kind == b->kind && (!of_piece(a) || AT(w->piece, a->face) == AT(w->piece, b->face)) && a->layer == b->layer && w->part.p[a->face] == w->part.p[b->face] && len(sub(corner_of(w, a->face), corner_of(w, b->face))) < 0.12f * w->k; }
static void most_first(BrokenSpots *l) { for (size_t i = 1; i < l->n; i++) { BrokenSpot x = l->p[i]; size_t j = i; for (; j && rank(l->p[j - 1].cm2) < rank(x.cm2); j--) l->p[j] = l->p[j - 1]; l->p[j] = x; } }
LIST(BrokenSpots, BrokenSpotsList);
typedef struct { Mem *m; const BrokenWhole *w; const Clip *c; Ats at; BrokenSpotsList poses; } Checking;
static void check_some(void *of, size_t from, size_t to) {
    Checking *k = of;
    for (size_t p = from; p < to; p++) {
        Mem own;
        mem_open(&own);
        size_t i = AT(k->at, p);
        AT(k->poses, p) = broken_seen(k->m, k->w, rig_posed(&own, k->w->f, k->c->frames.p[i], morphs_at(k->c, i), 1), i, 1);
        mem_close(&own);
    }
}
/// What is wrong in a clip, or at rest: of what is wrong in the same place, its worst.
BrokenSpots broken_check(Mem *m, const BrokenWhole *w, const Clip *c, unsigned threads) {
    Checking k = {.m = m, .w = w, .c = c};
    if (c) { k.at = broken_times(m, w->f, c); ZEROES(m, k.poses, k.at.n); share(k.at.n, 1, threads, check_some, &k); }
    else { PUSH(m, k.poses, broken_seen(m, w, w->f->mesh.at, 0, threads)); PUSH(m, k.poses, broken_still(m, w, threads)); }
    BrokenSpots o = {0};
    for (size_t p = 0; p < k.poses.n; p++) {
        size_t first = o.n;
        Flags hit = {0};
        ZEROES(m, hit, first);
        for (size_t q = 0; q < k.poses.p[p].n; q++) {
            BrokenSpot s = k.poses.p[p].p[q];
            size_t i = 0;
            while (i < o.n && !near_of(w, &o.p[i], &s)) i++;
            if (i == o.n) { PUSH(m, o, s); continue; }
            size_t often = o.p[i].often;
            if (i < first && !hit.p[i]) { hit.p[i] = 1; often++; }
            if (s.cm2 > o.p[i].cm2) o.p[i] = s;
            o.p[i].often = often;
        }
    }
    most_first(&o);
    return o;
}
static RigFindings told(Mem *m, const BrokenWhole *w, const Clip *c, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t poses = c ? broken_times(&own, w->f, c).n : 1;
    BrokenSpots all = broken_check(&own, w, c, threads), have = {0};
    // As seen: a kind of fault once for each thing it is in.
    for (size_t i = 0; i < all.n; i++) {
        BrokenSpot s = all.p[i];
        #define KIND(s) ((s).kind == BROKEN_FOLDED || (s).kind == BROKEN_BACK ? BROKEN_DRAWN : (s).kind)
        size_t j = 0;
        if (!(s.cm2 >= LEAST)) continue;
        // Ten square millimetres of the inside at a slit of a helmet are nobody's fault.
        if (s.kind == BROKEN_BACK && w->f->joints.n < 2 && s.cm2 * w->k * w->k < 0.1f) continue;
        while (j < have.n && !(KIND(have.p[j]) == KIND(s) && w->part.p[have.p[j].face] == w->part.p[s.face] && have.p[j].layer == s.layer)) j++;
        if (j == have.n) PUSH(&own, have, s);
    }
    RigFindings o = {0};
    for (size_t i = 0; i < have.n && i < TOLD; i++) {
        // Where else one sees into a thing that stands: each place, for one mended hides the next.
        const char *also = "";
        V3s far_ = {0};
        const bool lone = !c && w->f->joints.n < 2, whole = !c && of_piece(&have.p[i]);
        if (whole || (lone && have.p[i].kind == BROKEN_BACK)) also = rig_words(m, ", of %s", piece_said(m, w, have.p[i].face));
        // The others that hang so, each a piece of its own.
        size_t others = 0;
        for (size_t k = 0; whole && k < all.n; k++) {
            const BrokenSpot *x = &all.p[k];
            if (x->kind != have.p[i].kind || w->part.p[x->face] != w->part.p[have.p[i].face] || x->layer != have.p[i].layer || x->face == have.p[i].face || !(x->cm2 >= LEAST)) continue;
            const V3 p = corner_of(w, x->face);
            if (others++ < 4) also = rig_words(m, "%s; also%s at (%.3f, %.3f, %.3f), %s", also, x->kind == BROKEN_END ? x->cm2 > MUCH ? " both ends" : " an end" : "", (double)p.c[0], (double)p.c[1], (double)p.c[2], piece_said(m, w, x->face));
        }
        for (size_t k = 0; lone && have.p[i].kind == BROKEN_BACK && k < all.n; k++) {
            const BrokenSpot *x = &all.p[k];
            if (x->kind != BROKEN_BACK || w->part.p[x->face] != w->part.p[have.p[i].face] || x->view >= BROKEN_VIEWS || !(x->cm2 >= LEAST) || x->cm2 * w->k * w->k < 0.1f || (x->face == have.p[i].face && x->view == have.p[i].view)) continue;
            // The same place from another side is no other place.
            const V3 p = corner_of(w, x->face);
            bool same = len(sub(p, corner_of(w, have.p[i].face))) < 0.5f * w->k;
            for (size_t q = 0; q < far_.n; q++) same |= len(sub(p, far_.p[q])) < 0.5f * w->k;
            if (same) continue;
            PUSH(&own, far_, p);
            if (others++ < 4) also = rig_words(m, "%s; also %.2g cm2 at (%.3f, %.3f, %.3f), seen from %s, %s", also, (double)(x->cm2 / FROM[x->view].counts * w->k * w->k), (double)p.c[0], (double)p.c[1], (double)p.c[2], FROM[x->view].name, piece_said(m, w, x->face));
        }
        if (others > 4) also = rig_words(m, "%s; and %zu more", also, others - 4);
        PUSH(m, o, finding_of(m, w, &have.p[i], also, c, poses));
    }
    mem_close(&own);
    return o;
}
RigFindings broken_all(Mem *m, const Figure *f, RigFindingsList *moving, unsigned threads) {
    *moving = (RigFindingsList){0};
    ZEROES(m, *moving, f->clips.n);
    // Things let go are no body, and what is not seen is not looked at.
    bool none = !(f->mesh.from.n > 1) || !f->joints.n;
    for (size_t k = 0; k < f->clips.n; k++) none |= baked_whole(&f->clips.p[k]);
    if (none) return (RigFindings){0};
    BrokenWhole w = broken_whole(m, f, threads);
    RigFindings o = told(m, &w, NULL, threads);
    // One after another: each has its own poses shared out.
    for (size_t k = 0; k < f->clips.n; k++) moving->p[k] = told(m, &w, &f->clips.p[k], threads);
    return o;
}
RigFindings broken_one(Mem *m, const Figure *f, const Clip *c, unsigned threads) {
    if (!(f->mesh.from.n > 1) || baked_whole(c)) return (RigFindings){0};
    BrokenWhole w = broken_whole(m, f, threads);
    return told(m, &w, c, threads);
}
Words broken_posed(Mem *m, const Figure *f, const Clip *c, float time, unsigned threads) {
    Words o = {0};
    if (!(f->mesh.from.n > 1) || f->joints.n < 2 || (c && (baked_whole(c) || !c->frames.n))) return o;
    BrokenWhole w = broken_whole(m, f, threads);
    size_t i = c ? place((double)mostf(roundf(time * c->fps), 0.f)) : 0;
    if (c && i > c->frames.n - 1) i = c->frames.n - 1;
    BrokenSpots all = broken_seen(m, &w, c ? rig_posed(m, f, c->frames.p[i], morphs_at(c, i), threads) : f->mesh.at, i, threads), have = {0};
    most_first(&all);
    for (size_t k = 0; k < all.n && o.n < 2; k++) {
        const BrokenSpot *s = &all.p[k];
        size_t j = 0;
        if (!bad(&w, s)) continue;
        while (j < have.n && !(w.part.p[have.p[j].face] == w.part.p[s->face] && have.p[j].layer == s->layer)) j++;
        if (j < have.n) continue;
        PUSH(m, have, *s);
        RigFinding r = broken_finding(m, &w, s, c, 1);
        PUSH(m, o, rig_words(m, "%s: %s: %s", f->name, r.message, r.fix));
    }
    return o;
}

/// How soon somebody who looks at the model sees what a check found, 0 first.
static uint32_t soon_seen(const char *check) {
    static const char *const ALL[3][15] = {
        {"torn", "shows", "poke", "plate", "inside_out", "flipped", "clip", "held", "hinge", "facing", "brief"},
        {"loose", "cloth", "jump", "stretch", "slide", "ground", "balance", "floats", "open", "loop", "expect"},
        {"weights", "uv_overlap", "uv_outside", "uv_stretch", "black", "white", "weight", "lifeless", "size", "bake_miss", "scale", "reach"},
    };
    for (uint32_t i = 0; i < 3; i++) for (int k = 0; k < 15 && ALL[i][k]; k++) if (!strcmp(ALL[i][k], check)) return i;
    return 3;
}
void broken_sort(Mem *m, RigFindings *l) {
    Keyeds k = {0}, spare = {0};
    SIZED(m, k, l->n);
    for (uint32_t i = 0; i < l->n; i++) k.p[i] = (Keyed){(l->p[i].error ? 0u : 4u) + soon_seen(l->p[i].check), i};
    sort_keyed(m, &k, &spare, 1);
    RigFindings was = SAME_OF(m, *l);
    for (size_t i = 0; i < l->n; i++) l->p[i] = AT(was, k.p[i].v);
}
static bool same_of(const RigFinding *o, const RigFinding *f) {
    if (!strcmp(f->check, "torn")) return !strcmp(o->check, "torn") && o->of.n && f->of.n && !strcmp(o->of.p[0], f->of.p[0]);
    return !strcmp(o->check, "poke") && o->of.n > 1 && f->of.n > 1 && !strcmp(o->of.p[0], f->of.p[0]) && !strcmp(o->of.p[1], f->of.p[1]);
}
/// What is found is put with what else was: of one thing through another the worse word stands, not both.
void broken_with(Mem *m, RigFindings *own, RigFindings found) {
    RigFindings new_ = {0};
    for (size_t k = 0; k < found.n; k++) {
        const RigFinding *f = &found.p[k];
        if (!strcmp(f->check, "shows") || !strcmp(f->check, "torn")) {
            // A garment that is drawn out is measured there too: dress/tear.c.
            bool have = false;
            for (size_t i = 0; i < own->n; i++) have |= own->p[i].error && same_of(&own->p[i], f);
            if (have) continue;
            size_t n = 0;
            for (size_t i = 0; i < own->n; i++) if (!same_of(&own->p[i], f)) own->p[n++] = own->p[i];
            own->n = n;
        }
        PUSH(m, new_, *f);
    }
    // A list of its own: `own` may be one that cannot grow.
    RigFindings all = {0};
    for (size_t i = 0; i < own->n; i++) PUSH(m, all, own->p[i]);
    for (size_t i = 0; i < new_.n; i++) PUSH(m, all, new_.p[i]);
    broken_sort(m, &all);
    *own = all;
}
