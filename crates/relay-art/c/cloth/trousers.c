// What makes a tube round two legs a pair of trousers: pockets that open on a curve from the waistband to the side seam, a fly, a yoke across
// the back and loops for a belt. All are laid out round the hips, by the way a place faces from their middle and how far under the waist it
// is, so they come out alike on any body. src/cloth/trim/trousers.rs in C.
#include "cloth/make.h"

/// Which way a place faces from the middle: 0 in front, half a turn behind, more than 0 on the wearer's left.
static float way_of(const TrimHips *h, V3 p) { return atan2f(p.c[0] - h->mid.c[0], h->mid.c[1] - p.c[1]); }
static float out_by(const TrimHips *h, V3 p) { return hypotf(p.c[0] - h->mid.c[0], p.c[1] - h->mid.c[1]); }
/// How far a place is under the waist.
static float under(const TrimHips *h, V3 p) {
    float a = way_of(h, p);
    size_t n = h->waist.n, i = 0;
    while (i < n && AT(h->waist, i).way < a) i++;
    HipSpot l = AT(h->waist, (i + n - 1) % n), r = AT(h->waist, i % n);
    float k = withinf((a - l.way) / (r.way - l.way), 0.f, 1.f);
    return l.z + (r.z - l.z) * (isfinite(k) ? k : 0.f) - p.c[2];
}
Why trim_hips(const TrimSheet *s, const TrimBones *b, TrimHips *o) {
    V3 l, r;
    *o = (TrimHips){0};
    PLACED(trim_bone(b, "thigh_l", &l));
    PLACED(trim_bone(b, "thigh_r", &r));
    o->mid = mul(add(l, r), 0.5f);
    PLACED(trim_size(b, &o->size));
    TrimLines all = trim_lines(s, "waist");
    for (size_t i = 0; i < all.n; i++) for (size_t k = 0; k < AT(all, i).n; k++) {
        V3 p = AT(AT(all, i), k);
        HipSpot one = {way_of(o, p), p.c[2]};
        size_t at = o->waist.n;
        PUSH(s->m, o->waist, one);
        while (at && rank(one.way) < rank(AT(o->waist, at - 1).way)) { AT(o->waist, at) = AT(o->waist, at - 1); at--; }
        AT(o->waist, at) = one;
    }
    return o->waist.n < 4 ? "a fly, a yoke, loops and front pockets hang from a waist, and this garment has none" : NULL;
}
/// The piece of cloth that faces one way so far under the waist.
static Why piece_at(const TrimSheet *s, const TrimHips *h, float way, float under_, const char *what, uint32_t *out) {
    V3 d = v3(sinf(way), -cosf(way), 0.f);
    float z = -0.f;
    for (size_t i = 0; i < h->waist.n; i++) z += AT(h->waist, i).z;
    z = z / (float)h->waist.n - under_;
    Spot at;
    if (!trim_hit(s, add(v3(h->mid.c[0], h->mid.c[1], z), d), mul(d, -1.f), &at)) return cloth_why(s->m, "there is nothing of the garment where its %s goes", what);
    *out = AT(s->piece, at.tri);
    return NULL;
}

/// Its sides, by number; over 0 on the patch.
typedef struct { const TrimHips *h; float side, seam, far, a, b, w, long_, turn, high, edge; } Sewn;
typedef float (*SideOf)(const Sewn *s, V3 p);
typedef struct { const Sewn *of; SideOf side; const SideOf *sides; size_t n; float (*lift)(const Sewn *s, V3 p, float in); } Cutter;
static float cutter(const void *of, V3 at, V2 u) { const Cutter *c = of; (void)u; return c->side(c->of, at); }
static float lifter(const void *of, V3 at, V2 u) {
    const Cutter *c = of;
    (void)u;
    float in = 3.40282347e38f;
    for (size_t i = 0; i < c->n; i++) in = leastf(in, c->sides[i](c->of, at));
    return c->lift(c->of, at, in);
}
/// A patch of one piece from the triangles near, cut by each of its sides, and lifted.
static void patch(const TrimSheet *s, uint32_t piece, Cutter c, Mesh *out) {
    Flags keep = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        bool near = AT(s->piece, t) == piece;
        if (near) {
            V3 p[3];
            float long_ = 0.f;
            for (int k = 0; k < 3; k++) p[k] = AT(s->l->sheet->at, AT(s->tris, t).v[k]);
            for (int k = 0; k < 3; k++) long_ = mostf(long_, len(sub(p[k], p[(k + 1) % 3])));
            for (size_t i = 0; i < c.n && near; i++) near = c.sides[i](c.of, p[0]) > -long_ || c.sides[i](c.of, p[1]) > -long_ || c.sides[i](c.of, p[2]) > -long_;
        }
        PUSH(s->m, keep, near);
    }
    TrimPatch p = trim_patch(s, keep);
    for (size_t i = 0; i < c.n; i++) { c.side = c.sides[i]; trim_cut(s->m, &p, cutter, &c, 0.f, true); }
    for (size_t i = 0; i < c.n; i++) { c.side = c.sides[i]; trim_cut(s->m, &p, cutter, &c, s->edge, false); }
    trim_lift(&p, lifter, &c);
    if (!p.tris.n) return;
    Mesh one = trim_mesh(s->m, &p, s->l->t);
    cloth_joined(s->m, out, &one);
}

static float from_curve(const Sewn *s, V3 p) {
    float u = mostf((s->seam - way_of(s->h, p) * s->side) * s->far, 0.f) / s->a, v = mostf(under(s->h, p), 0.f) / s->b, q = mostf(hypotf(u, v), 1e-3f);
    return (q - 1.f) / mostf(hypotf(u / (q * s->a), v / (q * s->b)), 1e-3f);
}
static float past_curve(const Sewn *s, V3 p) { return s->w - from_curve(s, p); }
static float pocket_high(const Sewn *s, V3 p, float in) {
    (void)in;
    float d = from_curve(s, p);
    // It gapes a little: the hand goes in there.
    return s->high * 0.8f * trim_rounded(d, s->edge) * withinf((s->w - d) / (s->w * 0.4f), 0.f, 1.f) + 0.0016f * s->h->size * withinf(1.f - d / s->w, 0.f, 1.f);
}
/// The cloth by the opening of a front pocket, turned in along a curve from the waist to the side seam and sewn twice.
Why trim_front_pockets(const TrimSheet *s, const TrimHips *h, float high, Mesh *out) {
    static const SideOf SIDES[2] = {from_curve, past_curve};
    for (int i = 0; i < 2; i++) {
        Sewn w = {.h = h, .side = i ? -1.f : 1.f, .high = high, .edge = s->edge, .a = 0.105f * h->size, .b = 0.125f * h->size, .w = 0.017f * h->size};
        uint32_t piece = 0;
        PLACED(piece_at(s, h, 0.6f * w.side, 0.09f * h->size, "front pocket", &piece));
        // Where the front ends, at the side.
        V3s of = {0};
        for (size_t t = 0; t < s->tris.n; t++) if (AT(s->piece, t) == piece) for (int k = 0; k < 3; k++) {
            V3 p = AT(s->l->sheet->at, AT(s->tris, t).v[k]);
            float x = under(h, p) / h->size;
            if (x >= 0.03f && x < 0.2f) PUSH(s->m, of, p);
        }
        for (size_t k = 0; k < of.n; k++) w.seam = mostf(w.seam, way_of(h, AT(of, k)) * w.side);
        w.seam = leastf(w.seam, 2.2f);
        for (size_t k = 0; k < of.n; k++) if (way_of(h, AT(of, k)) * w.side > w.seam - 0.15f) w.far = mostf(w.far, out_by(h, AT(of, k)));
        w.far = mostf(w.far, 0.05f);
        patch(s, piece, (Cutter){&w, NULL, SIDES, 2, pocket_high}, out);
    }
    return NULL;
}
static float fly_side(const Sewn *s, V3 p) {
    float x = p.c[0] - s->h->mid.c[0], down = under(s->h, p) - (s->long_ - s->turn);
    if (down <= 0.f) return s->w - x;
    float u = mostf(x, 0.f) / s->w, v = down / s->turn, q = mostf(hypotf(u, v), 1e-3f);
    return (1.f - q) / mostf(hypotf(u / (q * s->w), v / (q * s->turn)), 1e-3f);
}
static float fly_high(const Sewn *s, V3 p, float in) { (void)p; return s->high * 0.6f * trim_rounded(in, s->edge); }
/// The flap over the zip, on the wearer's left, sewn down along a line that bends in at its foot.
Why trim_fly(const TrimSheet *s, const TrimHips *h, float high, Mesh *out) {
    static const SideOf SIDES[1] = {fly_side};
    Sewn w = {.h = h, .high = high, .edge = s->edge, .w = 0.036f * h->size, .long_ = 0.165f * h->size, .turn = 0.06f * h->size};
    uint32_t piece = 0;
    PLACED(piece_at(s, h, 0.12f, 0.07f * h->size, "fly", &piece));
    patch(s, piece, (Cutter){&w, NULL, SIDES, 1, fly_high}, out);
    return NULL;
}
static float above_seam(const Sewn *s, V3 p) { return s->h->size * (0.092f - 0.030f * withinf((PIF - fabsf(way_of(s->h, p))) / 1.3f, 0.f, 1.f)) - under(s->h, p); }
static float yoke_high(const Sewn *s, V3 p, float in) { (void)p; return s->high * 0.4f * trim_rounded(in, s->edge); }
/// The cloth across the back over a seam that comes to a point in the middle.
Why trim_yoke(const TrimSheet *s, const TrimHips *h, float high, Mesh *out) {
    static const SideOf SIDES[1] = {above_seam};
    for (int i = 0; i < 2; i++) {
        Sewn w = {.h = h, .high = high, .edge = s->edge};
        uint32_t piece = 0;
        PLACED(piece_at(s, h, (PIF - 0.35f) * (i ? -1.f : 1.f), 0.06f * h->size, "yoke", &piece));
        patch(s, piece, (Cutter){&w, NULL, SIDES, 1, yoke_high}, out);
    }
    return NULL;
}
static bool lies_at(const TrimSheet *s, V3 p, float dz, float high, V3 *out) {
    Spot q;
    float half;
    if (!trim_nearest(s, v3(p.c[0], p.c[1], p.c[2] + dz), &q)) return false;
    V3 n = trim_out(s, &q, &half);
    *out = add(q.at, mul(n, half + high + 0.0006f));
    return true;
}
/// Strips at the waist that a belt goes through, wide enough to stand over it.
Why trim_loops(const TrimSheet *s, const TrimBones *b, const TrimHips *h, float high, Mesh *out) {
    // As the outside of a belt goes.
    Rounds ring = {0};
    PLACED(trim_waist(s, b, 0.036f * h->size, high + 0.0066f, &ring));
    static const float WAYS[7] = {0.62f, 1.55f, 2.45f, 3.14159265358979323846f, -2.45f, -1.55f, -0.62f};
    static const int CUT[2][3] = {{0, 1, 2}, {0, 2, 3}};
    Mem *m = s->m;
    for (int i = 0; i < 7; i++) {
        size_t k = 0;
        float best = 0.f;
        for (size_t r = 0; r < ring.n; r++) {
            float d = fabsf(way_of(h, AT(ring, r).at[1]) - WAYS[i]);
            d = leastf(d, 2.f * PIF - d);
            if (!r || rank(d) < rank(best)) { best = d; k = r; }
        }
        V3 low = AT(ring, k).at[0], mid = AT(ring, k).at[1], top = AT(ring, k).at[2], d = sub(mid, h->mid), x = cross(v3(0.f, 0.f, 1.f), unit(v3(d.c[0], d.c[1], 0.f))), q;
        V3s line = {0}, grid = {0};
        if (lies_at(s, low, -0.016f, high, &q)) PUSH(m, line, q);
        if (lies_at(s, low, -0.0085f, high, &q)) PUSH(m, line, q);
        PUSH(m, line, add(low, v3(0.f, 0.f, -0.004f)));
        PUSH(m, line, low);
        PUSH(m, line, mid);
        PUSH(m, line, top);
        PUSH(m, line, add(top, v3(0.f, 0.f, 0.003f)));
        if (lies_at(s, top, 0.006f, high, &q)) PUSH(m, line, q);
        if (lies_at(s, top, 0.010f, high, &q)) PUSH(m, line, q);
        float half = 0.0055f * h->size, run = 0.f, off = s->off + 2.f;
        Floats far = {0};
        for (size_t r = 0; r < line.n; r++) {
            if (r) run += len(sub(AT(line, r), AT(line, r - 1)));
            PUSH(m, far, run);
            const float side[3] = {-half, 0.f, half};
            for (int c = 0; c < 3; c++) PUSH(m, grid, add(AT(line, r), mul(x, side[c])));
        }
        Tris tris = {0};
        V2s uv = {0};
        for (size_t r = 0; r + 1 < line.n; r++) for (size_t c = 0; c < 2; c++) {
            const size_t at[4][2] = {{r, c}, {r, c + 1}, {r + 1, c + 1}, {r + 1, c}};
            for (int t = 0; t < 2; t++) {
                Tri v;
                for (int e = 0; e < 3; e++) { const size_t *g = at[CUT[t][e]]; v.v[e] = (uint32_t)(g[0] * 3 + g[1]); PUSH(m, uv, ((V2){{off + 0.1f * (float)i + (float)g[1] * half, AT(far, g[0])}})); }
                PUSH(m, tris, v);
            }
        }
        Mesh sheet = mesh_of_tris(m, grid, tris);
        cloth_uv(m, &sheet, uv);
        Mesh one = cloth_thick(m, &sheet, high * 0.9f, (Floats){0}, false, 0.f, s->l->threads);
        cloth_on_it(m, &one, 1);
        cloth_joined(m, out, &one);
    }
    return NULL;
}
