// How long a cloth is as it was cut. A pattern lies flat, and where two of its places are sewn into one point that point has two places in it: a tube's
// seam is at 0 and at 0.7 m of its pattern at once. So lengths are taken by the triangle, and between two far points of it through the seam.
#include "drape/in.h"

/// A place of the pattern that a point of the cloth has, and which piece of it that is: what hangs together without a seam.
typedef struct { D3 at; uint32_t piece; } Copy;
LIST(Copy, Copies);
/// `twice`: the points where a piece is sewn to itself, as a sleeve is along its long seam.
struct DrapePattern { const DrapeCloth *c; Ids from, sewn, first, by, twice; Copies all; double loose; };

double drape_cut_side(const DrapeCloth *c, size_t t, int k) {
    const int n = (k + 1) % 3;
    if (c->cuts.n) return dlen(dsub(AT(c->cuts, t * 3 + (size_t)n), AT(c->cuts, t * 3 + (size_t)k)));
    const D3s cut = c->rest.n ? c->rest : c->at;
    const Tri v = AT(c->tris, t);
    return dlen(dsub(AT(cut, v.v[n]), AT(cut, v.v[k])));
}
static uint32_t top_of(Ids up, uint32_t v) { while (AT(up, v) != v) v = AT(up, v) = AT(up, AT(up, v)); return v; }
const DrapePattern *drape_pattern(Mem *m, const DrapeCloth *c, const DrapeFew *few) {
    if (!c->cuts.n) return NULL;
    DrapePattern *o = ONE(m, DrapePattern);
    *o = (DrapePattern){.c = c};
    const size_t n = c->at.n;
    double cut = 0., laid = 0.;
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) {
        const Tri v = AT(c->tris, t);
        cut += drape_cut_side(c, t, k);
        laid += dlen(dsub(AT(c->at, v.v[(k + 1) % 3]), AT(c->at, v.v[k])));
    }
    o->loose = laid > 0. ? cut / laid : 1.;
    const double same = cut / most((double)c->tris.n * 3., 1.) * 1e-3;
    // Which triangles are one piece: those whose common side lies in one place of the pattern, they on either side of it. Pieces may lie over each other there.
    Ids up = {0};
    SIZED(m, up, c->tris.n);
    for (size_t t = 0; t < up.n; t++) AT(up, t) = (uint32_t)t;
    const SideList s = cloth_sides_of(m, c->tris);
    for (size_t e = 0; e < s.ends.n; e++) for (uint32_t i = AT(s.from, e) + 1; i < AT(s.from, e + 1); i++) {
        D3 p[2][3];                                        // both ends, and the third corner
        const uint32_t two[2] = {AT(s.faces, i - 1), AT(s.faces, i)};
        for (int f = 0; f < 2; f++) for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(c->tris, two[f]).v[k]; p[f][v == AT(s.ends, e).v[0] ? 0 : v == AT(s.ends, e).v[1] ? 1 : 2] = AT(c->cuts, two[f] * (size_t)3 + k); }
        if (dlen(dsub(p[0][0], p[1][0])) > same || dlen(dsub(p[0][1], p[1][1])) > same) continue;
        const D3 along = dunit(dsub(p[0][1], p[0][0]));
        D3 out[2];
        for (int f = 0; f < 2; f++) { const D3 d = dsub(p[f][2], p[f][0]); out[f] = dsub(d, dmul(along, ddot(d, along))); }
        if (ddot(out[0], out[1]) < 0.) AT(up, top_of(up, two[0])) = top_of(up, two[1]);
    }
    // Every triangle at its points, then each place once.
    Ids many = {0}, next = {0}, had = {0};
    ZEROED(m, many, n + 1);
    for (size_t t = 0; t < c->tris.n; t++) for (int k = 0; k < 3; k++) AT(many, AT(c->tris, t).v[k] + 1)++;
    for (size_t i = 0; i < n; i++) AT(many, i + 1) += AT(many, i);
    next = COPY_OF(m, many);
    SIZED(m, had, c->tris.n * 3);
    for (size_t t = 0; t < c->tris.n; t++) for (size_t k = 0; k < 3; k++) AT(had, AT(next, AT(c->tris, t).v[k])++) = (uint32_t)(t * 3 + k);
    for (size_t i = 0; i < n; i++) {
        const size_t first = o->all.n;
        PUSH(m, o->from, (uint32_t)first);
        for (uint32_t j = AT(many, i); j < AT(many, i + 1); j++) {
            const Copy p = {AT(c->cuts, AT(had, j)), top_of(up, AT(had, j) / 3)};
            size_t q = first;
            while (q < o->all.n && (AT(o->all, q).piece != p.piece || dlen(dsub(AT(o->all, q).at, p.at)) > same)) q++;
            if (q == o->all.n) PUSH(m, o->all, p);
        }
        if (o->all.n > first + 1) PUSH(m, o->sewn, (uint32_t)i);
        bool own = false;
        for (size_t q = first + 1; q < o->all.n && !own; q++) for (size_t r = first; r < q; r++) own |= AT(o->all, q).piece == AT(o->all, r).piece;
        if (own) PUSH(m, o->twice, (uint32_t)i);
    }
    PUSH(m, o->from, (uint32_t)o->all.n);
    // Whose each sewn point is.
    ZEROED(m, o->first, few->from.n + 1);
    for (size_t i = 0; i < o->sewn.n; i++) { const uint32_t l = AT(few->label, AT(o->sewn, i)); if (l != NOT_ONE) AT(o->first, l + 1)++; }
    for (size_t i = 0; i < few->from.n; i++) AT(o->first, i + 1) += AT(o->first, i);
    next = COPY_OF(m, o->first);
    SIZED(m, o->by, AT(o->first, few->from.n));
    for (size_t i = 0; i < o->sewn.n; i++) { const uint32_t l = AT(few->label, AT(o->sewn, i)); if (l != NOT_ONE) AT(o->by, AT(next, l)++) = AT(o->sewn, i); }
    return o;
}
/// Straight from the one to the other in one piece: the least of the ways there are, or MOST.
static double straight(const DrapePattern *o, uint32_t a, uint32_t b) {
    double far = MOST;
    for (uint32_t i = AT(o->from, a); i < AT(o->from, a + 1); i++) for (uint32_t j = AT(o->from, b); j < AT(o->from, b + 1); j++)
        if (AT(o->all, i).piece == AT(o->all, j).piece) far = least(far, dlen(dsub(AT(o->all, i).at, AT(o->all, j).at)));
    return far;
}
uint32_t drape_cut_piece(const DrapePattern *o, uint32_t a, uint32_t b, uint32_t c) {
    for (uint32_t i = AT(o->from, a); i < AT(o->from, a + 1); i++) {
        const uint32_t p = AT(o->all, i).piece;
        bool in[2] = {false, false};
        for (uint32_t j = AT(o->from, b); j < AT(o->from, b + 1); j++) in[0] |= AT(o->all, j).piece == p;
        for (uint32_t j = AT(o->from, c); j < AT(o->from, c + 1); j++) in[1] |= AT(o->all, j).piece == p;
        if (in[0] && in[1]) return p;
    }
    return NOT_ONE;
}
/// Straight from the one to the other within that piece, or MOST.
static double within_it(const DrapePattern *o, uint32_t piece, uint32_t a, uint32_t b) {
    double far = MOST;
    for (uint32_t i = AT(o->from, a); i < AT(o->from, a + 1); i++) for (uint32_t j = AT(o->from, b); j < AT(o->from, b + 1); j++)
        if (AT(o->all, i).piece == piece && AT(o->all, j).piece == piece) far = least(far, dlen(dsub(AT(o->all, i).at, AT(o->all, j).at)));
    return far;
}
double drape_cut_in(const DrapePattern *o, uint32_t piece, uint32_t a, uint32_t b) {
    double far = MOST;
    size_t other = 0;
    for (uint32_t i = AT(o->from, a); i < AT(o->from, a + 1); i++) for (uint32_t j = AT(o->from, b); j < AT(o->from, b + 1); j++) {
        if (AT(o->all, i).piece != AT(o->all, j).piece) continue;
        if (AT(o->all, i).piece == piece) far = least(far, dlen(dsub(AT(o->all, i).at, AT(o->all, j).at))); else other++;
    }
    if (!other || !(far < MOST)) return 0.;
    // On either side of the seam by which the piece is sewn to itself they are far apart in it, and a step in the cloth.
    for (size_t i = 0; i < o->twice.n; i++) {
        const double x = within_it(o, piece, a, AT(o->twice, i));
        if (x < far) far = least(far, x + within_it(o, piece, AT(o->twice, i), b));
    }
    return far;
}
double drape_cut_far(const DrapePattern *o, uint32_t a, uint32_t b, uint32_t la, uint32_t lb) {
    double far = straight(o, a, b);
    const uint32_t of[2] = {la, lb};
    for (int k = 0; k < 2; k++) if (of[k] != NOT_ONE) for (uint32_t i = AT(o->first, of[k]); i < AT(o->first, of[k] + 1); i++) {
        const double x = straight(o, a, AT(o->by, i));
        if (x < far) far = least(far, x + straight(o, AT(o->by, i), b));
    }
    const double laid = dlen(dsub(AT(o->c->at, a), AT(o->c->at, b))) * o->loose;
    // Where the seams of a sleeve and of a side come to the armhole near each other, the way goes over two of them: a long way round is held against those.
    if (far > laid * 2. && la != NOT_ONE && lb != NOT_ONE) for (size_t i = 0; i < o->sewn.n; i++) {
        const uint32_t p = AT(o->sewn, i);
        const double x = straight(o, a, p);
        if (!(x < far)) continue;
        far = least(far, x + straight(o, p, b));
        for (size_t j = 0; j < o->sewn.n; j++) {
            const uint32_t q = AT(o->sewn, j);
            const double y = straight(o, q, b);
            if (x + y < far) far = least(far, x + y + straight(o, p, q));
        }
    }
    return far < MOST ? far : laid;
}
