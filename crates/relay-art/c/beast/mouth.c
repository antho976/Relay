// src/rig/beast/mouth.rs in C: a beast's skin cut open at the eye and along the lips, and what is inside the mouth: gums, palate, throat,
// teeth and tongue. It is made of the half with x at 0 or more.
#include <stdlib.h>
#include "beast/work.h"

// ---- the edges of some faces, and the faces beside each
typedef struct { Map3 last; Ids face, before; } Beside;             // by edge the last face told of it, and for each telling the one before
static void beside_put(Mem *m, Beside *b, uint32_t a, uint32_t c, uint32_t face) {
    uint32_t was = map_set(m, &b->last, a < c ? a : c, a < c ? c : a, 0, (uint32_t)b->face.n);
    PUSH(m, b->face, face);
    PUSH(m, b->before, was);
}
static uint32_t beside_of_edge(const Beside *b, uint32_t a, uint32_t c) { return map_get(&b->last, a < c ? a : c, a < c ? c : a, 0); }

/// Of the faces `on`, only those in the largest piece that hangs together by its edges: where an opening runs out thin, a face or two past its
/// corner would be a hole of their own.
static void one_piece(Tris tris, Flags on) {
    Mem own;
    mem_open(&own);
    Beside b = {0};
    for (size_t i = 0; i < tris.n; i++) if (AT(on, i)) for (int k = 0; k < 3; k++) beside_put(&own, &b, AT(tris, i).v[k], AT(tris, i).v[(k + 1) % 3], (uint32_t)i);
    Flags seen = {0};
    SIZED(&own, seen, tris.n);
    FILL(seen, 0);
    Ids most = {0};
    for (size_t i = 0; i < tris.n; i++) {
        if (!AT(on, i) || AT(seen, i)) continue;
        Ids piece = {0};
        PUSH(&own, piece, (uint32_t)i);
        AT(seen, i) = 1;
        for (size_t k = 0; k < piece.n; k++) {
            Tri t = AT(tris, AT(piece, k));
            for (int e = 0; e < 3; e++) for (uint32_t j = beside_of_edge(&b, t.v[e], t.v[(e + 1) % 3]); j != UINT32_MAX; j = AT(b.before, j)) {
                uint32_t f = AT(b.face, j);
                if (!AT(seen, f)) { AT(seen, f) = 1; PUSH(&own, piece, f); }
            }
        }
        if (piece.n > most.n) most = piece;
    }
    FILL(on, 0);
    for (size_t i = 0; i < most.n; i++) AT(on, AT(most, i)) = 1;
    mem_close(&own);
}

typedef struct { const BeastHead *h; V3 eye; float r; } EyeCut;
static float over_lids(const void *of, V3 p) { const EyeCut *e = of; return len(sub(p, e->eye)) < e->r * 2.4f ? beast_in_eye(e->h, p) : -e->r; }
MienMarks mouth_eyes(Mem *m, Rind *s, const BeastHead *h, unsigned threads) {
    EyeCut e = {h, beast_eye(h), beast_ball(h)};
    Flags over = {0}, on = {0};
    rind_score(m, s, (PlaceNumber){over_lids, &e}, 0.07f * e.r, &over, &on, threads);
    one_piece(s->tris, over);
    size_t k = 0;
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(over, t)) { AT(s->tris, k) = AT(s->tris, t); k++; }
    s->tris.n = k;
    rind_compact(m, s);
    Edges all = rind_rims(m, s), rims = {0};
    for (size_t i = 0; i < all.n; i++) {
        bool in = true;
        for (int j = 0; j < 2; j++) { V3 p = AT(s->at, AT(all, i).v[j]); in = in && p.c[0] > 1e-6f && len(sub(p, e.eye)) < e.r * 2.3f; }
        if (in) PUSH(m, rims, AT(all, i));
    }
    MienMarks marks = {0};
    SIZED(m, marks, s->at.n);
    FILL(marks, (MienMark){0});
    mien_lids(m, s, &marks, rims, e.eye, beast_eye_axes(h).c[2], e.r);
    return marks;
}

// ---- the mouth
static float over_lips(const void *of, V3 p) {
    const BeastHead *h = of;
    V3 q = beast_of_place(h, p);
    // Under a trunk's root the line ends: what hangs lower is no lip.
    if (h->of.snout.n && q.c[1] > beast_front(h) + 0.09f) return NAN;
    return q.c[1] > beast_corner(h) && fabsf(q.c[2] - beast_lips_at(h, q.c[1])) < 0.2f ? (q.c[2] - beast_lips_at(h, q.c[1])) * h->long_ : NAN;
}
static float along_head(const BeastHead *h, const Rind *s, uint32_t v) { return beast_of_place(h, AT(s->at, v)).c[1]; }
typedef struct { uint32_t a, b; uint8_t side; } LipEdge;
LIST(LipEdge, LipEdges);
static int by_edge(const void *x, const void *y) {
    const LipEdge *p = x, *q = y;
    if (p->a != q->a) return p->a < q->a ? -1 : 1;
    return (p->b > q->b) - (p->b < q->b);
}
/// Which side of the lips' line each triangle is, and which points lie on it.
static void parted(Mem *m, Rind *s, const BeastHead *h, Flags *up, Flags *on, unsigned threads) {
    rind_score(m, s, (PlaceNumber){over_lips, h}, 0.0022f * h->long_, up, on, threads);
    // Where the cut ends in a triangle, by its own middle.
    for (size_t t = 0; t < s->tris.n; t++) {
        bool ends = false;
        V3 c = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) {
            V3 p = AT(s->at, AT(s->tris, t).v[k]);
            ends = ends || isnan(over_lips(h, p));
            c = add(c, p);
        }
        if (!ends) continue;
        c = beast_of_place(h, mul(c, 1.f / 3.f));
        AT(*up, t) = c.c[2] > beast_lips_at(h, c.c[1]);
    }
    // A sliver that lies on the line goes with the skin round it, or the line would fork at it.
    Beside b = {0};
    Ids level = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        const uint32_t *v = AT(s->tris, t).v;
        for (int k = 0; k < 3; k++) if (AT(*on, v[k]) && AT(*on, v[(k + 1) % 3])) beside_put(m, &b, v[k], v[(k + 1) % 3], (uint32_t)t);
        if (AT(*on, v[0]) && AT(*on, v[1]) && AT(*on, v[2])) PUSH(m, level, (uint32_t)t);
    }
    for (size_t i = 0; i < level.n; i++) {
        uint32_t t = AT(level, i);
        const uint32_t *v = AT(s->tris, t).v;
        int other = 0;
        for (int k = 0; k < 3; k++) for (uint32_t j = beside_of_edge(&b, v[k], v[(k + 1) % 3]); j != UINT32_MAX; j = AT(b.before, j)) if (AT(b.face, j) != t) other += AT(*up, AT(b.face, j)) ? 1 : -1;
        if (other) AT(*up, t) = other > 0;
    }
    // Each side is one piece. The line runs along a flat snout's under side as it likes: what it cuts off there, or between itself and the
    // middle, is not a lip. Left as it was, the two lips stayed one there, and it was drawn out into a rag as the jaw opened.
    one_piece(s->tris, *up);
    for (size_t t = 0; t < s->tris.n; t++) AT(*up, t) = !AT(*up, t);
    one_piece(s->tris, *up);
    for (size_t t = 0; t < s->tris.n; t++) AT(*up, t) = !AT(*up, t);
}
/// The points along the line between the lips, from the front to the corner. NULL, or why not.
static const char *lips_line(Mem *m, const Rind *s, const BeastHead *h, Flags up, Flags on, Ids *out) {
    // The line: edges with skin over them and under them.
    LipEdges met = {0};
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
        if (AT(on, a) && AT(on, b)) PUSH(m, met, (LipEdge){a < b ? a : b, a < b ? b : a, AT(up, t) ? 1 : 2});
    }
    if (met.n) qsort(met.p, met.n, sizeof *met.p, by_edge);
    LIST(Ids, IdLists);
    IdLists next = {0};
    SIZED(m, next, s->at.n);
    FILL(next, (Ids){0});
    for (size_t i = 0; i < met.n;) {
        LipEdge e = AT(met, i);
        uint8_t both = 0;
        for (; i < met.n && AT(met, i).a == e.a && AT(met, i).b == e.b; i++) both |= AT(met, i).side;
        if (both != 3) continue;
        PUSH(m, AT(next, e.a), e.b);
        PUSH(m, AT(next, e.b), e.a);
    }
    uint32_t first = UINT32_MAX, last = UINT32_MAX;
    for (uint32_t v = 0; v < s->at.n; v++) {
        if (!AT(next, v).n || !(AT(s->at, v).c[0] < 1e-6f)) continue;
        if (first == UINT32_MAX || rank(along_head(h, s, v)) >= rank(along_head(h, s, first))) first = v;
    }
    if (first == UINT32_MAX) return "the lips' line does not meet the middle of the face";
    // The shortest way along it from the place furthest back to its other end: under a flat snout the line comes to the middle more than once.
    Ids from = {0}, todo = {0};
    for (int way = 0; way < 2; way++) {
        const uint32_t begin = way ? last : first;
        SIZED(m, from, s->at.n);
        FILL(from, UINT32_MAX);
        AT(from, begin) = begin;
        todo.n = 0;
        PUSH(m, todo, begin);
        for (size_t i = 0; i < todo.n; i++) {
            uint32_t v = AT(todo, i);
            for (size_t k = 0; k < AT(next, v).n; k++) {
                uint32_t w = AT(AT(next, v), k);
                if (AT(from, w) == UINT32_MAX) { AT(from, w) = v; PUSH(m, todo, w); }
            }
        }
        if (way) { for (size_t i = todo.n; i-- > 0;) if (AT(s->at, AT(todo, i)).c[0] < 1e-6f) { first = AT(todo, i); break; } }
        else for (uint32_t v = 0; v < s->at.n; v++) if (AT(from, v) != UINT32_MAX && (last == UINT32_MAX || rank(along_head(h, s, v)) < rank(along_head(h, s, last)))) last = v;
    }
    for (uint32_t v = first; ; v = AT(from, v)) { PUSH(m, *out, v); if (AT(from, v) == v) break; }
    if (out->n < 8 || along_head(h, s, last) > beast_corner(h) + 0.1f)
        return rig_words(m, "the lips could not be parted: %zu places along them, the last %.2f of the head's length from its back", out->n, (double)along_head(h, s, last));
    return NULL;
}

/// How far along the gum the middle of a cheek tooth is.
static float cheek(int i, bool low) { return 0.36f + 0.105f * (float)i + (low ? 0.f : 0.03f); }

enum { ROWS = 7 };
/// The mouth's inside: a place of the lips' line for each step from the front to the corner, and how far along it is.
typedef struct { const BeastHead *h; V3s at; Floats share; bool hunts; } Inside;
static float at_root(float s, float t, float w) { return ease(1.f - fabsf((s - t) / w)); }
/// A hunter's gum is swollen over each tooth's root and goes down in a point between two.
static float rooted(const Inside *o, float s, bool low) {
    static const float FRONT[3] = {0.025f, 0.075f, 0.125f};
    if (!o->hunts) return 0.f;
    float front = 0.f;
    for (int i = 0; i < 3; i++) front = mostf(front, 0.7f * at_root(s, FRONT[i], 0.027f));
    front = mostf(front, at_root(s, low ? 0.185f : 0.225f, 0.048f) * 1.25f);
    for (int j = 0; j < 5; j++) front = mostf(front, at_root(s, cheek(j, low), 0.054f));
    return front;
}
/// How far in each row is, in shares of the head, or of the way to the middle when over 1; how far from the line, of the room there is.
static const float IN[ROWS][2] = {{0.012f, 0.03f}, {0.028f, 0.12f}, {0.034f, 0.62f}, {0.052f, 0.24f}, {0.070f, 0.70f}, {1.5f, 0.95f}, {2.f, 1.f}};
static V3 inside_at(const Inside *o, size_t i, int k, bool low) {
    const BeastHead *h = o->h;
    float share_ = AT(o->share, i), front = beast_front(h), corner = beast_corner(h), t = front - 0.10f + (corner - 0.05f - (front - 0.10f)) * share_;
    V3 p = AT(o->at, i), d = sub(v3(0.f, t, beast_lips_at(h, t)), p);
    d = v3(d.c[0], d.c[1], 0.f);
    float whole = mostf(len(d), 1e-5f), root = rooted(o, share_, low) - 0.45f, swell = o->hunts && (k == 2 || k == 3) ? 0.0085f * root : 0.f;
    float far = IN[k][0] > 1.f ? whole * (IN[k][0] - 1.f) : leastf(IN[k][0] - swell, whole * (0.1f + 0.8f * ((float)k + 1.f) / 6.f));
    V3 q = add(p, mul(d, far / whole));
    HeadLine line = beast_outline(h, q.c[1]);
    float m = beast_lips_at(h, q.c[1]), room = leastf(low ? (m - line.bottom) * 0.50f : (line.top - m) * 0.46f, 0.085f);
    // Shallow at the corner, where the cheek is.
    room = room * (0.35f + 0.65f * ease((1.f - share_) / 0.25f));
    return v3(q.c[0], q.c[1], m + (low ? -1.f : 1.f) * room * (IN[k][1] + (o->hunts && k == 3 ? 0.20f * root : 0.f)));
}
/// How much each goes with the jaw: as the skin beside it does, and the deeper it lies over the chin the more as the skin under it, which
/// further back stays with the throat: a horse's opened jaw came down through that.
static float inside_goes(const Inside *o, size_t i, int k, bool low, V3 q) {
    float on = 0.5f * ease((AT(o->at, i).c[1] - beast_corner(o->h)) / 0.14f), own = i + 1 == o->at.n ? 0.5f : low ? 0.5f + on : 0.5f - on;
    if (!low) return own;
    float under = beast_of_jaw(o->h, beast_head_p(o->h, q.c[0], q.c[1], beast_outline(o->h, q.c[1]).bottom));
    return own + (leastf(own, under) - own) * leastf(1.6f * SPOT(IN, k)[1], 1.f);
}
static uint32_t inside_put(Mem *m, Rind *s, MienMarks *marks, const BeastHead *h, V3 q, float jaw) {
    PUSH(m, s->at, beast_head_p(h, q.c[0], q.c[1], q.c[2]));
    PUSH(m, *marks, (MienMark){.has_inside = true, .inside = jaw});
    return (uint32_t)s->at.n - 1;
}
static void tri(Mem *m, Rind *s, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, s->tris, (Tri){{a, b, c}}); }
static bool thin(const Rind *s, Tri t) {
    if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[0] == t.v[2]) return true;
    V3 a = AT(s->at, t.v[0]), b = AT(s->at, t.v[1]), c = AT(s->at, t.v[2]);
    // One wholly in the middle has its mirror's lying on it.
    return (a.c[0] == 0.f && b.c[0] == 0.f && c.c[0] == 0.f) || len(cross(sub(b, a), sub(c, a))) < 1e-12f;
}

/// The skin parted along the lips' line, and the mouth behind it. A mark's `inside` then says how much a place goes with the jaw, its `lip`
/// which lip a place on the line is of.
const char *mouth_open(Mem *m, Rind *s, const BeastHead *h, MienCut *cut, Gums *out, unsigned threads) {
    float l = h->long_;
    MienMarks *marks = &cut->at;
    Flags up = {0}, on = {0};
    parted(m, s, h, &up, &on, threads);
    while (marks->n < s->at.n) PUSH(m, *marks, (MienMark){0});
    Ids chain = {0}, low = {0};
    const char *why = lips_line(m, s, h, up, on, &chain);
    if (why) return why;
    size_t n = chain.n - 1;
    uint32_t corner = AT(chain, n);
    // Two of each place but the corner.
    SIZED(m, low, s->at.n);
    FILL(low, UINT32_MAX);
    for (size_t i = 0; i < n; i++) {
        uint32_t v = AT(chain, i);
        AT(low, v) = (uint32_t)s->at.n;
        // By a hair apart: what is in the very same place becomes one.
        V3 q = add(AT(s->at, v), mul(h->up, -0.0002f * l));
        PUSH(m, s->at, q);
        AT(*marks, v).lip = -1;
        PUSH(m, *marks, (MienMark){.lip = 1});
    }
    // What is on the line and yet not on the way along it is of the lip whose skin it is in.
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(s->tris, t).v[k];
        if (AT(on, v) && !AT(*marks, v).lip && AT(low, v) == UINT32_MAX && v != corner) AT(*marks, v).lip = AT(up, t) ? -1 : 1;
    }
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(up, t)) for (int k = 0; k < 3; k++) {
        uint32_t *v = &AT(s->tris, t).v[k];
        if (AT(low, *v) != UINT32_MAX) *v = AT(low, *v);
    }
    // ---- inside, in rows from each lip to the middle
    Inside in = {.h = h, .hunts = h->of.fang >= 0.01f && h->of.ear_size[0] > 0.f};
    float far = 0.f;
    for (size_t i = 0; i <= n; i++) {
        PUSH(m, in.at, beast_of_place(h, AT(s->at, AT(chain, i))));
        if (i) far = far + len(sub(AT(in.at, i), AT(in.at, i - 1)));
        PUSH(m, in.share, far);
    }
    for (size_t i = 0; i <= n; i++) AT(in.share, i) = AT(in.share, i) / far;
    size_t begin = s->tris.n;
    uint32_t sides[2][ROWS + 1];
    for (int d = 0; d < 2; d++) {
        bool under = d;
        Ids last = {0};
        for (size_t i = 0; i <= n; i++) { uint32_t v = AT(chain, i); PUSH(m, last, under && AT(low, v) != UINT32_MAX ? AT(low, v) : v); }
        sides[d][0] = corner;
        for (int k = 0; k < ROWS; k++) {
            Ids row = {0};
            for (size_t i = 0; i <= n; i++) {
                V3 q = inside_at(&in, i, k, under);
                if (i == 0 || k + 1 == ROWS) q.c[0] = 0.f;
                uint32_t v = inside_put(m, s, marks, h, q, inside_goes(&in, i, k, under, q));
                PUSH(m, row, v);
            }
            if (k == 3) for (size_t i = 0; i <= n; i++) PUSH(m, *(under ? &out->low : &out->up), AT(s->at, AT(row, i)));
            for (size_t i = 0; i < n; i++) {
                uint32_t a = AT(last, i), b = AT(last, i + 1), c = AT(row, i + 1), e = AT(row, i);
                // The upper is seen from under it, the lower from over it.
                if (under) tri(m, s, a, b, e), tri(m, s, b, c, e);
                else tri(m, s, b, a, c), tri(m, s, c, a, e);
            }
            sides[d][k + 1] = AT(row, n);
            last = row;
        }
    }
    // The throat, between the two at the corner: it goes back, and half with the jaw.
    uint32_t back[ROWS + 1] = {corner};
    for (int k = 0; k < ROWS; k++) {
        V3 q = lerp(beast_of_place(h, AT(s->at, sides[0][k + 1])), beast_of_place(h, AT(s->at, sides[1][k + 1])), 0.5f);
        back[k + 1] = inside_put(m, s, marks, h, v3(q.c[0], q.c[1] - 0.10f * ((float)k / (float)(ROWS - 1)), q.c[2]), 0.5f);
    }
    for (int k = 0; k < ROWS; k++) {
        const uint32_t *u = sides[0], *v = sides[1];
        tri(m, s, back[k], u[k], back[k + 1]), tri(m, s, back[k + 1], u[k], u[k + 1]);
        tri(m, s, back[k + 1], v[k], back[k]), tri(m, s, v[k + 1], v[k], back[k + 1]);
    }
    // Rows that meet at the middle have triangles with nothing in them.
    size_t kept = begin;
    for (size_t t = begin; t < s->tris.n; t++) if (!thin(s, AT(s->tris, t))) { AT(s->tris, kept) = AT(s->tris, t); kept++; }
    s->tris.n = kept;
    cut->wet = (Flags){0};
    for (size_t t = 0; t < s->tris.n; t++) PUSH(m, cut->wet, t >= begin);
    return NULL;
}

// ---- teeth
/// A row of teeth: the gum's line, how far along it each place is, and which way its teeth grow.
typedef struct { V3s of; Floats far; V3 down; float l; } Gum;
/// By how far along the gum it is, from the front.
static V3 gum_at(const Gum *g, float t) {
    size_t n = g->of.n, k = 0;
    float x = t * AT(g->far, n - 1);
    while (k < n - 2 && !(x <= AT(g->far, k + 1))) k++;
    return lerp(AT(g->of, k), AT(g->of, k + 1), withinf((x - AT(g->far, k)) / mostf(AT(g->far, k + 1) - AT(g->far, k), 1e-9f), 0.f, 1.f));
}
static V3 gum_root(const Gum *g, float t) { return sub(gum_at(g, t), mul(g->down, 0.018f * g->l)); }
static V3 gum_way(const Gum *g, float from, float to) { return unit(sub(gum_at(g, to), gum_at(g, from))); }
static void spike(Mem *m, Rind *s, V3 at, V3 way, V3 bend, float long_, float ra, float rb, size_t rows, size_t sides) {
    Rind one = bits_spike(m, at, way, bend, long_, (Row2){{ra, rb}}, rows, sides);
    bits_join(m, s, &one);
}
static Rind row_of(Mem *m, const BeastHead *h, V3s of, bool low) {
    float l = h->long_, fang = h->of.fang * l;
    Rind s = {0};
    Gum g = {.of = of, .down = mul(h->up, low ? 1.f : -1.f), .l = l};
    if (of.n < 2) give_up("teeth on no gum");
    // A beak or a frog's mouth has none.
    if (h->of.fang < 0.f) return s;
    PUSH(m, g.far, 0.f);
    for (size_t i = 0; i + 1 < of.n; i++) PUSH(m, g.far, AT(g.far, i) + len(sub(AT(of, i + 1), AT(of, i))));
    if (fang < 0.01f * l) {
        // One who grazes: broad edges in front, a gap, then the cheek's in a row.
        static const float EDGES[3][2] = {{0.05f, 0.014f}, {0.15f, 0.014f}, {0.25f, 0.013f}};
        for (int i = 0; i < 3; i++) {
            float t = EDGES[i][0], w = EDGES[i][1];
            V3 along = gum_way(&g, t - 0.04f, t + 0.05f), root = gum_root(&g, t);
            V3 line[3] = {root, add(root, mul(g.down, 0.030f * l)), add(root, mul(g.down, 0.050f * l))};
            Row2 r[3] = {{{0.008f * l, w * l}}, {{0.008f * l, w * 1.15f * l}}, {{0.004f * l, w * l}}};
            Rind one = bits_tube(m, line, r, 3, along, 8);
            bits_join(m, &s, &one);
        }
        return s;
    }
    if (h->of.ear_size[0] <= 0.f) {
        // One with scales: a row of points that lean back, long and short by turns, the longest a quarter of the way in.
        static const float TURNS[3] = {1.f, 0.62f, 0.86f};
        for (int i = 0; i < 15; i++) {
            float t = 0.030f + 0.840f * ((float)i + (low ? 0.5f : 0.f)) / 15.f;
            float k = (0.42f + 0.58f * mostf(1.f - sq((t - 0.21f) / (t < 0.21f ? 0.24f : 0.95f)), 0.f)) * TURNS[i % 3] * (low ? 0.80f : 1.f), long_ = fang * k;
            V3 along = gum_way(&g, t - 0.02f, t + 0.02f);
            // A crocodile's stand in dents of its lips and show with its mouth shut.
            const V3 out = v3(h->of.bared * l * (low ? 0.75f : 1.f) * (0.86f + 0.50f * t), 0.f, 0.f);
            spike(m, &s, add(gum_root(&g, t), out), unit(add(add(g.down, mul(along, -0.10f)), mul(out, 3.f / l))), mul(along, 0.30f), long_ + 0.018f * l, 0.0050f * l + 0.055f * long_, 0.0066f * l + 0.105f * long_, 4, 6);
        }
        return s;
    }
    // Three small ones, the fang, then the cheek's: blades, the largest two thirds of the way back.
    static const float SMALL[3][2] = {{0.025f, 0.24f}, {0.075f, 0.26f}, {0.125f, 0.34f}};
    for (int i = 0; i < 3; i++) spike(m, &s, gum_root(&g, SMALL[i][0]), g.down, mul(h->ahead, 0.10f), fang * SMALL[i][1] + 0.018f * l, 0.0085f * l, 0.0075f * l, 3, 6);
    // A boar's fangs are its tusks, which stand outside its lips.
    if (h->of.nose[3] < 0.9f * h->of.nose[2])
        spike(m, &s, gum_root(&g, low ? 0.185f : 0.225f), unit(add(g.down, mul(h->ahead, 0.22f))), mul(h->ahead, -0.30f), fang * (low ? 0.88f : 1.f) + 0.018f * l, 0.0155f * l, 0.019f * l, 5, 8);
    for (int i = 0; i < 5; i++) {
        // The front ones stand apart and low, the one that shears is the largest, the last is a grinder.
        static const float HIGH[5] = {0.17f, 0.25f, 0.36f, 0.52f, 0.24f};
        // Long along the jaw and thin across it, each beside the next: a high point, a low one ahead of it and one behind.
        static const float POINTS[3][3] = {{0.f, 1.f, 0.024f}, {-0.020f, 0.52f, 0.014f}, {0.024f, 0.62f, 0.016f}};
        float t = cheek(i, low), k = HIGH[i];
        V3 along = gum_way(&g, t - 0.03f, t + 0.03f);
        for (int j = 0; j < 3; j++) {
            float high = POINTS[j][1], wide = POINTS[j][2];
            V3 foot = add(gum_root(&g, t), mul(along, POINTS[j][0] * l));
            V3 line[3] = {foot, add(foot, mul(g.down, 0.018f * l + fang * k * high * 0.45f)), add(foot, mul(g.down, 0.018f * l + fang * k * high))};
            Row2 r[3] = {{{0.0095f * l, wide * l}}, {{0.0075f * l, wide * 0.72f * l}}, {{0.0012f * l, 0.0022f * l}}};
            Rind one = bits_tube(m, line, r, 3, along, 6);
            bits_join(m, &s, &one);
        }
    }
    return s;
}
/// Teeth of the left side, the upper ones and the lower, and half the tongue.
void mouth_teeth(Mem *m, const BeastHead *h, const Gums *g, Rind *upper, Rind *lower, Rind *tongue) {
    enum { N = 7 };
    float l = h->long_, front = beast_front(h), corner = beast_corner(h);
    V3 line[N + 1];
    Row2 r[N + 1];
    for (int i = 0; i <= N; i++) {
        float t = corner - 0.06f + (front - 0.115f - corner + 0.06f) * (float)i / (float)N, on = beast_lips_at(h, t);
        // Low at its root, over the teeth's feet in its middle, its tip down again.
        line[i] = beast_head_p(h, 0.f, t, on - (on - beast_outline(h, t).bottom) * (0.34f - 0.13f * sinf(PI_F * ((float)i / (float)N))));
        float x = (float)i / (float)N, half = beast_outline(h, corner - 0.06f + (front - 0.055f - corner) * x).half, x2 = x * x;
        float w = leastf(half * 0.58f, 0.060f) * mostf(1.f - x2 * (x2 * x2), 0.15f) * (0.75f + 0.25f * ease(x * 4.f));
        r[i] = (Row2){{w * l, 0.019f * l * (1.f - 0.45f * x) * mostf(1.f - sq(sq(x2)), 0.2f)}};
    }
    // A furrow down its middle.
    *tongue = bits_tube(m, line, r, N + 1, h->up, 12);
    for (size_t v = 0; v < tongue->at.n; v++) {
        V3 p = AT(tongue->at, v), d = sub(p, line[0]);
        for (int i = 1; i <= N; i++) { V3 e = sub(p, line[i]); if (rank(len(e)) < rank(len(d))) d = e; }
        if (dot(d, h->up) > 0.f && fabsf(d.c[0]) < 0.004f * l) AT(tongue->at, v) = sub(p, mul(h->up, 0.0075f * l * ease((hypotf(d.c[1], d.c[2]) / l) / 0.012f)));
    }
    *upper = row_of(m, h, g->up, false);
    *lower = row_of(m, h, g->low, true);
}
