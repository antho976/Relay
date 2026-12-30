// src/forge/wood.rs in C: what a joiner makes of boards, each sawn from a tree of its own.
#include "forge/in.h"

/// One board, about its middle: along `x`, across `y`, out from its face by their cross.
typedef struct {
    V3 at, x, y;
    float length, wide, thick;
    float cant;                 // how much narrower it is at its back, each side: a barrel's stave
    bool has_crown, has_round, has_gone;
    float crown;                // its face is of a round so large: a stave's, dressed after it was joined
    float round, low;           // its upper edge is of a round so large, whose middle is so far below its own
    float worn;
    float step;                 // how close its rings are along it; 0: as for what one holds in one's hands
    float gone[2];              // where a piece is gone from it, from and to along it, metres from its middle
    uint32_t seed;
} Board;
LIST(Board, Boards);

static Board board(V3 at, V3 x, V3 y, float length, float wide, float thick, float worn, uint32_t seed) { return (Board){.at = at, .x = x, .y = y, .length = length, .wide = wide, .thick = thick, .worn = worn, .seed = seed}; }
static V3 out_of(const Board *b) { return cross(b->x, b->y); }
static V3 on(const Board *b, float u, float y, float z) { return add(b->at, add(mul(b->x, u), add(mul(b->y, y), mul(out_of(b), z)))); }
/// Its lower and its upper edge there.
static V2 span(const Board *b, float u) { float h = b->wide / 2.f; return v2(-h, b->has_round ? leastf(sqrtf(mostf(b->round * b->round - u * u, 0.f)) - b->low, h) : h); }

/// How far its face rises there: it was planed by hand and has moved since.
static float rise(const Board *b, float u, float y) {
    uint32_t s = b->seed;
    float far = lucky(3, 1, 4, s) - 0.5f, way = leastf(b->thick, 0.03f) * 0.03f, crown = 0.f;
    if (b->has_crown) { float r = b->crown, h = b->wide / 2.f; crown = sqrtf(mostf(r * r - y * y, 0.f)) - sqrtf(mostf(r * r - h * h, 0.f)); }
    return crown + smooth(v3(u / 0.11f, y / 0.05f, 7.f), s) * 0.00018f + (lucky(1, 5, 9, s) - 0.5f) * way * sq(2.f * y / b->wide) + far * way * (2.f * y / b->wide) * (2.f * u / b->length);
}
static V3 put(const Board *b, float u, V2 p) { float y = X(p), z = Y(p); return on(b, u, y - signum(y) * b->cant * (0.5f - z / b->thick), z + rise(b, u, y)); }

static float edge(const Board *b, float u, int k, float t, float lo, float hi) {
    #define N(per, k2) smooth(v3(u / (per), (float)(k * 7 + (k2)) * 3.7f, 1.5f), b->seed ^ 77)
    // Rubbed round, more here than there; and a chip now and then.
    float r = 0.0010f + 0.0036f * b->worn * mostf(0.55f + 0.95f * N(0.09f, 0) + 0.30f * N(0.014f, 1), 0.f);
    // More of them toward its ends, where a board is knocked and splits.
    float end = 1.f - withinf((b->length / 2.f - fabsf(u)) / 0.05f, 0.f, 1.f);
    return leastf(withinf(r + b->worn * (0.034f * mostf(N(0.022f, 2) - 0.44f, 0.f) + 0.0045f * end * mostf(0.5f + N(0.017f, 3), 0.f)), 0.0005f, t * 0.8f), (hi - lo) * 0.4f);
    #undef N
}

/// Its outline there, turning from its upper edge to its face.
static V3s ring(Mem *m, const Board *b, float u, float less) {
    V2 h = span(b, u); float lo = X(h), hi = Y(h), t = b->thick / 2.f, sway[2];
    for (int k = 0; k < 2; k++) sway[k] = smooth(v3(u / 0.19f, (float)k * 9.f, 4.f), b->seed ^ 5) * 0.0005f;
    V2s p = {0};
    static const float WAY[4][2] = {{1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}, {-1.f, -1.f}};
    for (int k = 0; k < 4; k++) {
        float sy = WAY[k][0], sz = WAY[k][1], r = edge(b, u, k, t, lo, hi), side = (sy > 0.f ? hi + sway[1] : lo + sway[0]) - sy * less, cy = side - sy * r, cz = sz * (t - less - r);
        for (int i = 0; i <= 4; i++) { float a = ((float)k - 1.f + (float)i / 4.f) * FPI / 2.f; PUSH(m, p, v2(cy + cosf(a) * r, cz + sinf(a) * r)); }
        // Across its face and its back, so that these are not dead flat.
        if (k == 1 || k == 3) {
            float q = edge(b, u, (k + 1) % 4, t, lo, hi), to = sy > 0.f ? lo + sway[0] + q + less : hi + sway[1] - q - less;
            for (int i = 1; i <= 9; i++) PUSH(m, p, v2(cy + (to - cy) * (float)i / 10.f, sz * (t - less)));
        }
    }
    return EACH_OF(V3s, q, p, put(b, u, q));
}

/// From here to there along it, whole; its ends sawn.
static void sawn(const Board *o, Loft *k, float a, float b) {
    Mem *m = k->m;
    size_t n = spot(withinf(ceilf((b - a) / (o->step > 0.f ? o->step : 0.007f)), 4.f, 400.f));
    V2s us = V2S(v2(0.f, 0.0011f), v2(0.0004f, 0.0004f), v2(0.0012f, 0.f));
    for (size_t i = 1; i < n; i++) { float x = (b - a) * (float)i / (float)n; if (x > 0.004f && x < b - a - 0.004f) PUSH(m, us, v2(x, 0.f)); }
    APPEND(us, THE(V2s, v2(b - a - 0.0012f, 0.f), v2(b - a - 0.0004f, 0.0004f), v2(b - a, 0.0011f)));
    Rows rings = EACH_OF(Rows, q, us, ring(m, o, a + X(q), Y(q)));
    loft_rings(k, rings, true, false, PLAIN);
    loft_cap(k, rings.p[0], neg(o->x), PLAIN);
    loft_cap(k, LAST(rings), o->x, PLAIN);
}

/// How far its fibres go there before they gave, 0 to 1.
static float rip(const Board *b, float y, float z, uint32_t s) {
    float a[2], t[2];
    for (int k = 0; k < 2; k++) {
        float w = k ? 0.0028f : 0.0085f, q = y / w + 0.35f * smooth(v3(z / 0.006f, y / 0.03f, (float)(k + 1)), s), i = floorf(q);
        a[k] = lucky(intf(i), k ? 0 : intf(z / b->thick * 2.99f + 9.f), k + 1, s); t[k] = 1.f - fabsf(2.f * (q - i) - 1.f);
    }
    float broad = 0.5f + 0.5f * smooth(v3(y / 0.045f, z / 0.03f, 2.5f), s);
    return withinf(0.10f + 0.34f * broad + 0.40f * a[0] * a[0] * (0.25f + 0.75f * t[0]) + 0.16f * a[1] * t[1], 0.04f, 1.f);
}

/// Where on a splintered end, a hair off square at its corners.
typedef struct { float lo, hi, w, t; size_t ny, nz; } Torn_;
static float corner(float x, float half) { return cube(mostf(fabsf(x) * half - half + 0.004f, 0.f) / 0.004f); }
static V2 torn_on(const Board *b, const Torn_ *o, size_t i, size_t j) {
    float a = (float)i / (float)o->ny * 2.f - 1.f, c = (float)j / (float)o->nz * 2.f - 1.f;
    float k = corner(a, o->w / 2.f) * corner(c, o->t / 2.f) * 0.0014f * (0.4f + b->worn);
    return v2((o->lo + o->hi) / 2.f + a * (o->w / 2.f) - signum(a) * k, c * (o->t / 2.f) - signum(c) * k);
}

/// Its splintered end: from `from`, a little inside of what is whole, by about `far` toward `way`.
static void torn(const Board *b, Loft *k, float from, float far, float way) {
    Mem *m = k->m;
    uint32_t s = b->seed ^ (way > 0.f ? 0x51 : 0x9d);
    V2 h = span(b, from); Torn_ o = {X(h), Y(h), Y(h) - X(h) - 0.0004f, b->thick - 0.0004f, 0, 0};
    o.ny = few(spot(roundf(o.w / 0.0013f)), 8, 260); o.nz = few(spot(roundf(o.t / 0.0016f)), 5, 40);
    #define END(i, j) ({ V2 e_ = torn_on(b, &o, i, j); from + way * (0.004f + far * rip(b, X(e_), Y(e_), s)); })
    // Round it, so that the inside is on the left as one goes the way it broke.
    LIST(struct { size_t i; size_t j; }, Spots); Spots round = {0};
    #define AT_(a, b) ({ __typeof__(*round.p) q_ = {a, b}; q_; })
    for (size_t i = 0; i < o.ny; i++) PUSH(m, round, AT_(i, 0));
    for (size_t j = 0; j < o.nz; j++) PUSH(m, round, AT_(o.ny, j));
    for (size_t i = 0; i < o.ny; i++) PUSH(m, round, AT_(o.ny - i, o.nz));
    for (size_t j = 0; j < o.nz; j++) PUSH(m, round, AT_(0, o.nz - j));
    #undef AT_
    if (way < 0.f) ROUND_AGAIN(round);
    enum { STEPS = 5 };
    Rows rings = ROWS(STEPS + 1, r, ({ float q = 1.f - sq(1.f - (float)r / (float)STEPS); LINE(round.n, e, ({ size_t i = round.p[e].i, j = round.p[e].j; put(b, from + (END(i, j) - from) * q, torn_on(b, &o, i, j)); })); }));
    size_t first = k->pts.n, wide = o.ny + 1;
    loft_rings(k, rings, true, false, PLAIN);
    loft_broken(k, first + rings.p[0].n * STEPS);
    V3 up = mul(b->x, way);
    V2s flat = LINE2(wide * (o.nz + 1), e, torn_on(b, &o, e % wide, e / wide));
    V3s pts = LINE(flat.n, e, put(b, END(e % wide, e / wide), flat.p[e]));
    Tris tris = {0};
    for (size_t j = 0; j < o.nz; j++) for (size_t i = 0; i < o.ny; i++) {
        uint32_t v = (uint32_t)(j * wide + i), w = v + (uint32_t)wide;
        // All one way round, as they lie beside each other: at a corner that is rubbed off one of them leans back over the next, and turned by itself
        // toward `up` it would be the one with its back to the others.
        if (way > 0.f) { PUSH(m, tris, (Tri){{v, v + 1, w + 1}}); PUSH(m, tris, (Tri){{v, w + 1, w}}); }
        else { PUSH(m, tris, (Tri){{v, w + 1, v + 1}}); PUSH(m, tris, (Tri){{v, w, w + 1}}); }
    }
    loft_laid(k, pts, flat, tris, PLAIN);
    loft_whole(k);
    loft_cap(k, rings.p[0], neg(up), PLAIN);
    #undef END
}

static Loft worked(Mem *m, const Board *b) {
    Loft k = loft_new(m); float h = b->length / 2.f;
    if (!b->has_gone) { sawn(b, &k, -h, h); return k; }
    float from = b->gone[0], to = b->gone[1];
    #define FAR(n) (0.030f + 0.055f * lucky(n, 8, 2, b->seed))
    // Each end of what is left splinters into the gap.
    if (from > -h + 0.01f) { sawn(b, &k, -h, from); torn(b, &k, from - 0.002f, FAR(1), 1.f); }
    if (to < h - 0.01f) { sawn(b, &k, to, h); torn(b, &k, to + 0.002f, FAR(2), -1.f); }
    #undef FAR
    return k;
}

/// Everything of a thing of wood before it is made: its boards, and its iron and brass.
typedef struct { Boards boards; Loft iron, brass; } Joined;

/// Breaks so many of them, never two beside each other, somewhere in their middle.
static void hurt(Mem *m, Board *of, size_t n, float much, uint32_t seed) {
    if (much <= 0.f || !n) return;
    size_t many = few(spot(roundf((float)n * much)), 1, (n + 1) / 2);
    LIST(size_t, Places); Places by = MANY_OF(Places, n, i, i), took = {0};
    #define KEY(i) hash((int32_t)(i), 6, 6, seed)
    for (size_t i = 1; i < n; i++) { size_t x = by.p[i], j = i; while (j && KEY(by.p[j - 1]) > KEY(x)) { by.p[j] = by.p[j - 1]; j--; } by.p[j] = x; }
    #undef KEY
    for (size_t q = 0; q < n && took.n != many; q++) {
        size_t i = by.p[q]; bool near = false;
        for (size_t t = 0; t < took.n; t++) near |= took.p[t] + 1 == i || i + 1 == took.p[t];
        if (near) continue;
        Board *b = &of[i];
        #define U(k) lucky((int32_t)i, k, 17, seed)
        float wide = mostf(b->length * (0.10f + 0.22f * U(1)), 0.09f), mid = (U(2) - 0.5f) * (b->length - wide) * 0.75f;
        #undef U
        b->has_gone = true; b->gone[0] = mid - wide / 2.f; b->gone[1] = mid + wide / 2.f;
        PUSH(m, took, i);
    }
}

/// So many boards that fill a height, no two quite as wide: each its middle and its width.
static V2s rows_of(Mem *m, float tall, size_t many, float gap, uint32_t seed) {
    Floats w = FLOATS(many, i, 1.f + 0.62f * (lucky((int32_t)i, 2, 3, seed) - 0.5f));
    float sum = -0.f, z = 0.f; for (size_t i = 0; i < many; i++) sum += w.p[i];
    float k = (tall - gap * (float)(many - 1)) / sum;
    return LINE2(many, i, ({ float lo = z, b = w.p[i] * k; z += b + gap; v2(lo + b / 2.f, b); }));
}

/// A band of iron along a line with a nail at each of these places of it.
static void banded(Loft *iron, Outs line, float wide, float thick, Outs nails, Text kind) {
    Mem *m = iron->m;
    BAND(iron, EACH_OF(V3s, o, line, add(o.p, mul(o.n, thick / 2.f))), EACH_OF(V3s, o, line, o.n), thick, true, t, wide);
    for (size_t i = 0; i < nails.n; i++) {
        V3 p = nails.p[i].p, n = nails.p[i].n, side = fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X;
        float a = lucky((int32_t)i, intf(X(p) * 1e3f), intf(Z(p) * 1e3f), 3) * 0.9f;
        V3 x = unit(cross(side, n));
        x = add(mul(x, cosf(a)), mul(cross(n, x), sinf(a)));
        fit_head(iron, add(p, mul(n, thick)), n, x, withinf(wide * 0.17f, 0.003f, 0.009f) * (0.94f + 0.12f * lucky(intf(Y(p) * 1e3f), (int32_t)i, 5, 8)), kind);
    }
}

#define FITTED(o, f, p, ...) do { Loft two_[2] = {loft_new(m), loft_new(m)}; fit_parts(f, two_); ADD(&(o)->iron, &two_[0], p, __VA_ARGS__); ADD(&(o)->brass, &two_[1], p, __VA_ARGS__); } while (0)
static void turn_if(Board *b, float to) { if (to < 0.f) b->x = neg(b->x); }

/// Nailed up in a hurry over a hole so wide and tall: each past its sides by its own much, none level, gaps between, every third one across the others.
/// They lie on a wall whose face is y = 0, before it.
static void nailed_up(Mem *m, const RWoodBoards *w, Joined *o) {
    const float t = (float)w->thick, how = (float)w->crooked, worn = (float)w->worn; const uint32_t s = w->seed; const bool up = w->upright; const float length = (float)(up ? w->tall : w->wide), across = (float)(up ? w->wide : w->tall);
    const size_t over = w->many / 3, flat = w->many - over; const float row = across / (float)flat; size_t first = o->boards.n;
    for (size_t i = 0; i < w->many; i++) {
        const bool top = i >= flat; const int32_t n = (int32_t)i; const float side = lucky(n, 1, 41, s) - 0.5f, turn = lucky(n, 2, 41, s) - 0.5f, far = lucky(n, 3, 41, s), off = lucky(n, 4, 41, s) - 0.5f, wide = lucky(n, 5, 41, s);
        const float a = (top ? (n % 2 ? 1.f : -1.f) * (0.18f + 0.30f * fabsf(turn) * 2.f) : 0.22f * turn) * how, c = cosf(a), q = sinf(a), b = leastf(top ? row * 0.55f : row * (0.62f + 0.26f * wide), 0.24f);
        const float mid = top ? across * (0.30f + 0.40f * ((float)(i - flat) + 0.5f) / (float)over) - across / 2.f + 0.12f * row * side : ((float)i + 0.5f) * row - across / 2.f + 0.16f * row * side * how;
        const float reach = length * 0.5f + 0.05f + 0.10f * far, l = 2.f * reach / c, y = -(top ? 1.5f : 0.5f) * t - (top ? 0.0008f : 0.0004f);
        // Along it and across it, turned in the wall's own plane.
        V3 x = up ? v3(q, 0.f, c) : v3(c, 0.f, q), z = up ? v3(c, 0.f, -q) : v3(-q, 0.f, c), at = up ? v3(mid, y, (float)w->tall / 2.f + 0.06f * off * how) : v3(0.06f * off * how, y, (float)w->tall / 2.f + mid);
        if (Y(cross(x, z)) > 0.f) x = neg(x);
        Board one = board(at, x, z, l, b, t, worn, hash(n, 3, 41, s));
        one.step = 0.024f;                                                      // it is a wall that is seen
        PUSH(m, o->boards, one);
    }
    hurt(m, o->boards.p + first, flat, (float)w->broken, s);
    // Two nails at each end, one of them gone now and then.
    for (size_t i = first; i < o->boards.n; i++) {
        const Board *b = &o->boards.p[i];
        FOR(float, e, -1.f, 1.f) FOR(float, q, -0.24f, 0.24f) {
            const int32_t k = (int32_t)(i - first) * 4 + (e > 0.f ? 2 : 0) + (q > 0.f ? 1 : 0); const float in = 0.028f + 0.022f * lucky(k, 6, 41, s), v = q * b->wide + 0.006f * (lucky(k, 7, 41, s) - 0.5f);
            if (lucky(k, 8, 41, s) < 0.12f * how) continue;
            fit_head(&o->iron, on(b, e * (b->length / 2.f - in), v, b->thick / 2.f + 0.0004f), TO_US, v3(1.f, 0.f, 0.4f), withinf(b->thick * 0.2f, 0.0032f, 0.006f), w->head);
        }
    }
}
static void boards_of(Mem *m, const RWoodBoards *w, Joined *o) {
    if (w->crooked > 0.) { nailed_up(m, w, o); return; }
    float wd = (float)w->wide, h = (float)w->tall, t = (float)w->thick, worn = (float)w->worn; uint32_t s = w->seed; bool up = w->upright;
    float length = up ? h : wd, across = up ? wd : h;
    V2s list = rows_of(m, across, w->many, (float)w->gap, s);
    for (size_t i = 0; i < list.n; i++) {
        float c = X(list.p[i]), b = Y(list.p[i]), j = lucky((int32_t)i, 4, 4, s) - 0.5f;
        V3 x = up ? AXIS_Z : AXIS_X, y = up ? AXIS_X : AXIS_Z, at = up ? v3(c - wd / 2.f, t / 2.f + j * 0.0012f, h / 2.f) : v3(0.f, t / 2.f + j * 0.0012f, c);
        // Its face looks to -Y, whichever way it runs.
        if (Y(cross(x, y)) > 0.f) x = neg(x);
        PUSH(m, o->boards, board(at, x, y, length - 0.003f * lucky((int32_t)i, 5, 4, s), b, t, worn, hash((int32_t)i, 1, 1, s)));
    }
    hurt(m, o->boards.p, o->boards.n, (float)w->broken, s);
    // What holds them together lies across their backs, with a nail through each.
    for (uint32_t k = 0; k < w->battens; k++) {
        float n = (float)w->battens, u = w->battens == 1 ? 0.f : ((float)k / (n - 1.f) - 0.5f) * length * (1.f - 0.30f / mostf(n, 2.f)) * 0.92f;
        V3 at = up ? v3(0.f, t * 1.5f + 0.0008f, h / 2.f + u) : v3(u, t * 1.5f + 0.0008f, h / 2.f), x = up ? v3(-1.f, 0.f, 0.f) : AXIS_Z, y = up ? AXIS_Z : AXIS_X;
        float wide = leastf(withinf(across * 0.14f, 0.05f, 0.11f), length / n * 0.6f);
        Board b = board(at, x, y, across * 0.97f, wide, t, worn, hash((int32_t)k, 1, 2, s));
        turn_if(&b, Y(out_of(&b)));
        for (size_t i = 0; i < list.n; i++) FOR(float, q, -0.26f, 0.26f) {
            float v = u + q * wide + 0.004f * (lucky((int32_t)i, (int32_t)k, intf(q * 10.f), s) - 0.5f);
            const Board *of = &o->boards.p[i];
            if (of->has_gone) { float e = Z(of->x) < 0.f || X(of->x) < 0.f ? -v : v; if (e > of->gone[0] - 0.01f && e < of->gone[1] + 0.01f) continue; }
            fit_head(&o->iron, up ? v3(X(list.p[i]) - wd / 2.f, -0.0004f, h / 2.f + v) : v3(v, -0.0004f, X(list.p[i])), TO_US, v3(signum(q), 0.f, 0.8f), withinf(t * 0.2f, 0.0028f, 0.007f), w->head);
        }
        PUSH(m, o->boards, b);
    }
}

static const float GAP = 0.0012f, OUT_ = 0.0009f;
typedef struct { float w, d, h, t, worn, foot, iron, strap, rim, rail, hung; uint32_t s; Floats at; bool covers; Text nail; } Chest;
static float jog(const Chest *c, int a, int b) { return (lucky(a, b, 21, c->s) - 0.5f) * 0.0012f; }
static uint32_t of_(const Chest *c, int k) { return hash(k, 7, 7, c->s); }
/// Under what shuts it: no nail of its band is there.
static bool covered(const Chest *c, V3 p) { return c->covers && Y(p) < 0.f && fabsf(X(p)) < c->hung * 0.3f && Z(p) > c->rim - c->hung * 1.05f && Z(p) < c->rim + c->hung * 1.02f; }

static void chest_body(Mem *m, const RWoodChest *q, const Chest *c, Joined *o) {
    float w = c->w, d = c->d, h = c->h, t = c->t, worn = c->worn, foot = c->foot, iron = c->iron, strap = c->strap;
    V2s list = rows_of(m, h, q->rows, GAP, c->s);
    Boards walls = {0};
    // Row by row the one wall goes past the other's end, then the other past the one's: that is what holds a corner.
    for (int e = 0; e < 4; e++) for (size_t i = 0; i < list.n; i++) {
        float side = e % 2 ? 1.f : -1.f, mid = X(list.p[i]), b = Y(list.p[i]); int n = (int)i;
        float a = i % 2 == 0 ? w : w - 2.f * t - 0.0008f, r = i % 2 == 0 ? d - 2.f * t - 0.0008f : d;
        Board x = e < 2 ? board(v3(0.f, side * (d / 2.f - t / 2.f) + jog(c, n, e), foot + mid), v3(-side, 0.f, 0.f), AXIS_Z, a - 0.0022f * lucky(n, e, 31, c->s), b, t, worn, of_(c, n * 4 + e))
            : board(v3(side * (w / 2.f - t / 2.f) + jog(c, n, e), 0.f, foot + mid), v3(0.f, side, 0.f), AXIS_Z, r, b, t, worn, of_(c, n * 4 + e));
        V3 out = out_of(&x);
        turn_if(&x, X(out) * X(x.at) + Y(out) * Y(x.at));
        PUSH(m, walls, x);
    }
    hurt(m, walls.p, walls.n, (float)q->broken, c->s);
    APPEND(o->boards, walls);
    // Its floor, and the two it stands on.
    float deep = d - 2.f * t - 0.002f;
    V2s floor_ = rows_of(m, deep, few(spot(roundf(d / 0.14f)), 2, 8), GAP, c->s ^ 9);
    for (size_t i = 0; i < floor_.n; i++) PUSH(m, o->boards, board(v3(0.f, X(floor_.p[i]) - deep / 2.f, foot + 0.0085f), AXIS_X, AXIS_Y, w - 2.f * t - 0.002f, Y(floor_.p[i]), 0.016f, worn * 0.4f, of_(c, 200 + (int)i)));
    SIDES(side) PUSH(m, o->boards, board(v3(side * (w / 2.f - 0.06f - w * 0.03f), 0.f, foot / 2.f - 0.0002f), AXIS_Y, v3(-1.f, 0.f, 0.f), d - 0.012f, withinf(w * 0.08f, 0.03f, 0.09f), foot - 0.0006f, worn, of_(c, 300 + (int)side)));
    EACH(float, x, c->at) SIDES(side) {
        #define P(z) ((Out){v3(x, side * (d / 2.f + OUT_), z), v3(0.f, side, 0.f)})
        Outs nails = {0};
        for (size_t i = 0; i < list.n; i++) { Out p = P(foot + X(list.p[i])); if (!covered(c, p.p)) PUSH(m, nails, p); }
        banded(&o->iron, MANY_OF(Outs, 25, i, P(foot + 0.003f + (h - 0.006f) * (float)i / 24.f)), strap, iron, nails, c->nail);
        #undef P
    }
    // An angle of iron round each corner, low and high.
    float leg = withinf(leastf(w, d) * 0.17f, 0.03f, 0.12f), tall = strap * 0.86f, cx = w / 2.f + OUT_, cy = d / 2.f + OUT_, lift = q->bands > 0 ? iron * 1.02f : 0.f, r = 0.003f;
    FOR(V2, k, v2(-1.f, -1.f), v2(1.f, -1.f), v2(1.f, 1.f), v2(-1.f, 1.f)) FOR(float, z, foot + tall * 0.62f, c->rim - tall * 0.62f) {
        float sx = X(k), sy = Y(k); Outs line = {0}, nails = {0};
        for (int i = 0; i <= 8; i++) PUSH(m, line, (Out){v3(sx * (cx - r - leg * (1.f - (float)i / 8.f)), sy * (cy + lift), z), v3(0.f, sy, 0.f)});
        for (int i = 1; i < 6; i++) { float a = (float)i / 6.f * FPI / 2.f; PUSH(m, line, (Out){v3(sx * (cx - r + (r + lift) * sinf(a)), sy * (cy - r + (r + lift) * cosf(a)), z), v3(sx * sinf(a), sy * cosf(a), 0.f)}); }
        for (int i = 0; i <= 8; i++) PUSH(m, line, (Out){v3(sx * (cx + lift), sy * (cy - r - leg * (float)i / 8.f), z), v3(sx, 0.f, 0.f)});
        FOR(float, g, 0.32f, 0.80f) {
            PUSH(m, nails, (Out){v3(sx * (cx - leg * g), sy * (cy + lift), z), v3(0.f, sy, 0.f)});
            PUSH(m, nails, (Out){v3(sx * (cx + lift), sy * (cy - leg * g), z), v3(sx, 0.f, 0.f)});
        }
        if (sx * sy > 0.f) ROUND_AGAIN(line);
        banded(&o->iron, line, tall, iron, nails, c->nail);
    }
    if (q->handles) {
        float reach = withinf(d * 0.30f, 0.05f, 0.16f);
        RFitting f = {.is = FITTING_HANDLE, .handle = {.kind = W("drop"), .wide = (double)reach, .bar = (double)(reach * 0.045f), .open = 4., .head = q->head}};
        SIDES(side) FITTED(o, &f, p, v3(-side * Y(p) + side * (w / 2.f + OUT_), side * X(p), Z(p) + foot + h * 0.66f));
    }
}

/// Its lid, shut; how far out its front goes.
static float chest_lid(Mem *m, const RWoodChest *q, const Chest *c, float low, Joined *l) {
    float w = c->w, d = c->d, t = c->t, worn = c->worn, rail = c->rail;
    if (!IS(q->lid, "round")) {
        float past = 0.012f;
        V2s list = rows_of(m, d + 0.024f, few(spot(roundf(d / 0.13f)), 2, 10), GAP, c->s ^ 6);
        for (size_t i = 0; i < list.n; i++) PUSH(m, l->boards, board(v3(0.f, X(list.p[i]) - d / 2.f - past, low + t / 2.f + jog(c, (int)i, 50)), AXIS_X, AXIS_Y, w + 2.f * past, Y(list.p[i]), t, worn, of_(c, 400 + (int)i)));
        hurt(m, l->boards.p, l->boards.n, (float)q->broken * 0.6f, c->s ^ 4);
        EACH(float, x, c->at) {
            // Over it, and down over its front and its back edge.
            float z = low + t + OUT_, y = d / 2.f + past + OUT_, r = 0.003f; Outs line = {0};
            PUSH(m, line, (Out){v3(x, -y, low + 0.003f), TO_US}); PUSH(m, line, (Out){v3(x, -y, z - r), TO_US});
            for (int i = 1; i < 6; i++) { float a = (float)i / 6.f * FPI / 2.f; PUSH(m, line, (Out){v3(x, -y + r - r * cosf(a), z - r + r * sinf(a)), v3(0.f, -cosf(a), sinf(a))}); }
            for (int i = 0; i <= 20; i++) PUSH(m, line, (Out){v3(x, (-y + r) * (1.f - (float)i / 10.f), z), AXIS_Z});
            for (int i = 1; i < 6; i++) { float a = (float)i / 6.f * FPI / 2.f; PUSH(m, line, (Out){v3(x, y - r + r * sinf(a), z - r + r * cosf(a)), v3(0.f, sinf(a), cosf(a))}); }
            PUSH(m, line, (Out){v3(x, y, z - r), AXIS_Y}); PUSH(m, line, (Out){v3(x, y, low + 0.003f), AXIS_Y});
            banded(&l->iron, line, c->strap, c->iron, EACH_OF(Outs, p, list, (Out){v3(x, X(p) - d / 2.f - past, z), AXIS_Z}), c->nail);
        }
        return d / 2.f + past + OUT_;
    }
    // Under its round a lid has a rail all round, as high as what hangs and shuts it.
    SIDES(side) {
        int k = (int)side;
        Board a = board(v3(0.f, side * (d / 2.f - t / 2.f) + jog(c, 60, k), low + rail / 2.f), v3(-side, 0.f, 0.f), AXIS_Z, w, rail - 0.001f, t, worn, of_(c, 600 + k));
        Board b = board(v3(side * (w / 2.f - t / 2.f) + jog(c, 61, k), 0.f, low + rail / 2.f), v3(0.f, side, 0.f), AXIS_Z, d - 2.f * t - 0.0008f, rail - 0.001f, t, worn, of_(c, 610 + k));
        turn_if(&a, Y(out_of(&a)) * side); turn_if(&b, X(out_of(&b)) * side);
        PUSH(m, l->boards, a); PUSH(m, l->boards, b);
    }
    low = low + rail;
    float up = leastf((float)q->rise, d / 2.f), r = (d * d / 4.f + up * up) / (2.f * up), half = asinf(d / 2.f / r);
    if (up > r) half = FPI - half;
    size_t n = few(spot(roundf(2.f * half * r / 0.075f)), 5, 18) | 1;
    float mid = low + up - r, turn = 2.f * half / (float)n; V3 heart = v3(0.f, 0.f, mid);
    // Its line over the staves, front to back, flat on each.
    #define EDGE(y, z) ((Out){v3(0.f, (y) * (d / 2.f + OUT_), z), v3(0.f, y, 0.f)})
    Outs line = KEPT(Outs, EDGE(-1.f, low - rail + 0.003f), EDGE(-1.f, low - rail * 0.5f), EDGE(-1.f, low - 0.004f)), nails = KEPT(Outs, EDGE(-1.f, low - rail * 0.55f), EDGE(1.f, low - rail * 0.55f));
    for (size_t i = 0; i < n; i++) {
        float a = -half + turn * ((float)i + 0.5f), flat = r * cosf(turn / 2.f), w0 = 2.f * r * sinf(turn / 2.f);      // the corners of its face lie on the round
        V3 out = v3(0.f, sinf(a), cosf(a)), v = v3(0.f, cosf(a), -sinf(a));
        Board b = board(add(heart, mul(out, flat - t / 2.f + jog(c, (int)i, 50))), AXIS_X, v, w + 0.007f * lucky((int)i, 9, 9, c->s), w0 - 0.0008f, t, worn, of_(c, 400 + (int)i));
        turn_if(&b, dot(out_of(&b), out));
        b.cant = t * tanf(turn / 2.f); b.has_crown = true; b.crown = r;
        PUSH(m, l->boards, b);
        FOR(float, k, -0.45f, -0.3f, -0.15f, 0.f, 0.15f, 0.3f, 0.45f) { float e = a + turn * k; V3 o = v3(0.f, sinf(e), cosf(e)); PUSH(m, line, (Out){add(heart, mul(o, r + OUT_)), o}); }
        if (i % 2 == 0 || n < 8) PUSH(m, nails, (Out){add(heart, mul(out, r + OUT_)), out});
    }
    PUSH(m, line, EDGE(1.f, low - 0.004f)); PUSH(m, line, EDGE(1.f, low - rail * 0.5f)); PUSH(m, line, EDGE(1.f, low - rail + 0.003f));
    #undef EDGE
    hurt(m, l->boards.p + 4, l->boards.n - 4, (float)q->broken * 0.6f, c->s ^ 4);
    // Its ends: boards that lie, sawn round to what the staves leave them.
    float inner = r * cosf(turn / 2.f) - t - 0.001f, tall = inner - (r - up);
    V2s ends = rows_of(m, tall, spot(withinf(ceilf((up - t) / 0.11f), 1.f, 4.f)), GAP, c->s ^ 6);
    for (size_t i = 0; i < ends.n; i++) {
        float o = X(ends.p[i]), b0 = Y(ends.p[i]), floor_ = low + o - b0 / 2.f, length = 2.f * sqrtf(mostf(inner * inner - sq(floor_ + 0.004f - mid), 0.f));
        SIDES(side) {
            Board b = board(v3(side * (w / 2.f - t / 2.f - 0.004f), 0.f, low + o), v3(0.f, side, 0.f), AXIS_Z, length, b0, t, worn, of_(c, 500 + (int)i * 2 + (int)side));
            b.has_round = true; b.round = inner; b.low = low + o - mid;
            turn_if(&b, X(out_of(&b)) * side);
            PUSH(m, l->boards, b);
        }
    }
    EACH(float, x, c->at) {
        Outs near = {0};
        EACH(Out, p, nails) { Out q1 = {v3(x, Y(p.p), Z(p.p)), p.n}; if (!covered(c, q1.p)) PUSH(m, near, q1); }
        banded(&l->iron, EACH_OF(Outs, p, line, (Out){v3(x, Y(p.p), Z(p.p)), p.n}), c->strap, c->iron, near, c->nail);
    }
    return d / 2.f + OUT_;
}

static void chest(Mem *m, const RWoodChest *q, Joined *o) {
    float w = (float)q->wide, d = (float)q->deep, h = (float)q->tall, foot = 0.028f; bool body = !IS(q->only, "lid"), top = !IS(q->only, "body"), rounded = IS(q->lid, "round");
    Chest c = {.w = w, .d = d, .h = h, .t = (float)q->thick, .worn = (float)q->worn, .foot = foot, .s = q->seed, .nail = q->head};
    c.iron = withinf(0.0022f + 0.0012f * w, 0.002f, 0.004f); c.strap = withinf(w * 0.055f, 0.02f, 0.06f);
    // Where the bands go: one near each end, the others evenly between.
    uint32_t n = q->bands;
    if (n == 1) PUSH(m, c.at, 0.f);
    else for (uint32_t i = 0; i < n; i++) PUSH(m, c.at, ((float)i / (float)(n - 1) * 2.f - 1.f) * (w / 2.f - c.strap * 0.75f - (n > 2 ? 0.f : w * 0.16f)));
    c.rim = foot + h; c.rail = withinf(h * 0.19f, 0.03f, 0.09f);
    // What shuts it covers the band it hangs on, so that no nail of that band is under it.
    c.hung = rounded ? c.rail * 1.25f : withinf(h * 0.30f, 0.04f, 0.14f) * 0.92f;
    c.covers = !IS(q->lock, "none") && !IS(q->lock, "key") && q->open <= 0.;
    if (body) chest_body(m, q, &c, o);
    // ---- its lid
    Joined l = {{0}, loft_new(m), loft_new(m)};
    float low = c.rim + 0.0022f, over = chest_lid(m, q, &c, low, &l), a = rad((float)q->open), si = sinf(-a), co = cosf(-a); V3 hinge = v3(0.f, d / 2.f, low);
    #define TURNED(p) ({ V3 q_ = sub(p, hinge); add(hinge, v3(X(q_), Y(q_) * co - Z(q_) * si, Y(q_) * si + Z(q_) * co)); })
    if (top) {
        V3 o0 = TURNED(NO_AXIS);
        EACH(Board, b, l.boards) { b.at = TURNED(b.at); b.x = sub(TURNED(b.x), o0); b.y = sub(TURNED(b.y), o0); PUSH(m, o->boards, b); }
        ADD(&o->iron, &l.iron, p, TURNED(p));
        ADD(&o->brass, &l.brass, p, TURNED(p));
    }
    #undef TURNED
    // ---- what shuts it, and what it turns on
    float front = d / 2.f + OUT_, rim = c.rim;
    if (!IS(q->lock, "none")) {
        float size = withinf(h * 0.30f, 0.04f, 0.14f);
        if (IS(q->lock, "key")) {
            if (body) {
                RFitting f = {.is = FITTING_KEYHOLE, .keyhole = {.wide = (double)size * 0.72, .tall = (double)size * 1.05, .thick = 0.0024, .head = q->head}};
                FITTED(o, &f, p, v3(X(p), Y(p) - front, Z(p) + rim - size * 0.78f));
                float k = size * 0.72f * 0.2f;          // dark behind the hole
                loft_turned(&o->iron, v3(0.f, -front + 0.0002f, rim - size * 0.78f), TO_US, AXIS_X, THE(V2s, v2(k, 0.f), v2(k, 0.0004f)), 24, 1.f, PLAIN);
            }
        } else if (body && top && q->open <= 0.) {
            float reach = c.hung;
            RFitting f = {.is = FITTING_HASP, .hasp = {.long_ = (double)reach, .wide = (double)(reach * 0.46f), .thick = 0.0026, .open = 0., .lock = q->lock, .head = q->head}};
            FITTED(o, &f, p, v3(X(p), Y(p) - mostf(front, over) - (n % 2 == 1 || IS(q->lid, "flat") ? c.iron : 0.f), Z(p) + rim - reach * 0.62f));
        }
    }
    if (body && top && q->open <= 0. && rounded) {
        float reach = c.rail * 0.86f;
        RFitting f = {.is = FITTING_HINGE, .hinge = {.kind = W("leaf"), .long_ = (double)reach, .wide = (double)(reach * 0.80f), .thick = 0.0026, .open = 0., .knuckles = 5, .head = q->head}};
        SIDES(side) { float x = side * w * 0.24f; FITTED(o, &f, p, v3(x - X(p), front - Y(p), Z(p) + low - 0.0012f)); }
    }
}

static Joined made(Mem *m, const RWood *w) {
    Joined o = {{0}, loft_new(m), loft_new(m)};
    if (w->is == WOOD_BOARDS) boards_of(m, &w->boards, &o); else chest(m, &w->chest, &o);
    return o;
}

size_t wood_boards(const RWood *w, bool has[2]) {
    Mem own; mem_open(&own);                                                // the whole of it is made to know
    Joined o = made(&own, w); size_t n = o.boards.n;
    has[0] = !loft_none(&o.iron); has[1] = !loft_none(&o.brass);
    mem_close(&own);
    return n;
}

Loft wood_part(Mem *m, const RWood *w, size_t i) { Joined o = made(m, w); return i < o.boards.n ? worked(m, &o.boards.p[i]) : i == o.boards.n ? o.iron : o.brass; }
