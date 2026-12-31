// See sunk.h. A line is where the skin on both sides of a place stands higher within a short way and no longer rises after it: a cut or a crease in a
// surface that goes on. Where two limbs meet it rises on and on, and nobody misses that under a coat. Between hairs one looks as far as they leave room:
// how wide they are together, in cells along ways out of the line, says how much of its bottom is seen, and where the coat over it seems to be.
// Most of what a coat hides nobody misses. A line counts when its maker cared for it: the coat is shorter towards it, or it is painted otherwise than beside
// it and the hairs are not; and when hairs rooted close by hide it, no long lock that hangs over it from elsewhere.
#include "groom/sunk.h"
#include "mesh/bvh.h"
#include <float.h>
#include <stdlib.h>

enum { STEPS = 5, WAYS = 8, BINS = 4, LOOKS = 7, HIGH_ = 64, PLACES = 48, MOST_LINES = 60, MOST_WORK = 250000 };
static const float SCALES[STEPS] = {0.0027f, 0.004f, 0.006f, 0.009f, 0.0135f};       // of how large the skin is
static const float NEAR_[BINS - 1] = {1.5f, 2.75f, 4.5f};                                             // hairs rooted so many times as far from the line as it is deep, or its rims are away
#define STEEP 0.35f                                            /* it is at least so deep, of how far its rims are */
#define BROAD 0.02f                                           /* metres from the bottom of a line to its rim */
#define ON 1.9f                                                /* two and a half times as far away the skin is at most so many times as high: a fold is 2.5 */

typedef struct { V3 up, across; float deep, far; } Spot;        // deep 0: none
LIST(Spot, Spots);
LIST(Ids, Groups);
typedef struct { const Mesh *skin; const Bvh *tree; const V3s *up; const Flags *hollow; float size; Spot *spot; } Seek;

/// How high the skin is over `p` at `r` to each side; false: at one of them there is none.
static bool ring(const Seek *s, V3 p, V3 up, V3 x, V3 y, float r, float high[WAYS], V3 *mean) {
    *mean = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < WAYS; k++) {
        const float a = 6.2831853f * (float)k / (float)WAYS;
        const V3 o = add(add(p, mul(up, 3.f * r)), add(mul(x, r * cosf(a)), mul(y, r * sinf(a))));
        Hit h;
        if (!bvh_ray(s->tree, o, mul(up, -1.f), 6.f * r, &h)) return false;
        high[k] = 3.f * r - h.t;
        const Tri3 *t = &AT(s->tree->tris, h.tri);
        *mean = add(*mean, unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))));
    }
    *mean = unit(*mean);
    return true;
}
static void frame(V3 up, V3 *x, V3 *y) {
    *x = unit(cross(fabsf(up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), up));
    *y = cross(up, *x);
}
/// The lower side of the best way across, and which it is.
static float valley(const float high[WAYS], int *way) {
    float best = -1.f;
    for (int k = 0; k < WAYS / 2; k++) { const float h = leastf(high[k], high[k + WAYS / 2]); if (h > best) { best = h; *way = k; } }
    return best;
}
static void seek_some(void *of, size_t from, size_t to) {
    const Seek *s = of;
    for (size_t i = from; i < to; i++) {
        s->spot[i] = (Spot){0};
        if (!AT(*s->hollow, i)) continue;
        const V3 p = AT(s->skin->at, i);
        for (int k = 0; k < STEPS; k++) {
            const float r = SPOT(SCALES, k) * s->size;
            V3 up = AT(*s->up, i), x, y, mean, none;
            float high[WAYS], wide_[WAYS];
            int way = 0, w2 = 0;
            frame(up, &x, &y);
            if (!ring(s, p, up, x, y, r, high, &mean) || dot(mean, up) < 0.5f) continue;
            up = mean;
            frame(up, &x, &y);
            if (!ring(s, p, up, x, y, r, high, &none)) continue;
            const float deep = valley(high, &way);
            if (deep < STEEP * r) continue;
            if (!ring(s, p, up, x, y, 2.5f * r, wide_, &none) || valley(wide_, &w2) > ON * deep) continue;
            const float a = 6.2831853f * (float)way / (float)WAYS;
            s->spot[i] = (Spot){up, add(mul(x, cosf(a)), mul(y, sinf(a))), deep, r};
            break;
        }
    }
}

// ---- hairs in cells along ways out of a line
typedef struct { uint64_t key; float sum[BINS]; } Cell;
LIST(Cell, CellsOf);
typedef struct { V3 p, up; float deep; } Place;
LIST(Place, PlacesOf);
typedef struct { GroomSunk is; PlacesOf at; V3s side; Box3 box; float cell, far, hidden, marked; double sum[3]; V3 color[2]; size_t n[3], dyed[2]; CellsOf cells; } Line;
// sum, color, n: how long the hairs are that are rooted at it, of what colour, and how many; and those beside, to its one side and to its other
LIST(Line, Lines_);
static uint64_t key_of(V3 p, float cell) {
    uint64_t k = 1;
    for (int c = 0; c < 3; c++) k = k << 21 | ((uint64_t)(int64_t)floorf(p.c[c] / cell) & 0x1fffff);
    return k;
}
static Cell *cell_at(CellsOf *c, uint64_t key, bool put) {
    size_t i = (size_t)((key * 0x9e3779b97f4a7c15u) >> 20) & (c->n - 1);
    while (AT(*c, i).key && AT(*c, i).key != key) i = (i + 1) & (c->n - 1);
    if (!AT(*c, i).key) { if (!put) return NULL; AT(*c, i).key = key; }
    return &AT(*c, i);
}
static V3 look_way(const Place *q, int k) {
    if (!k) return q->up;
    V3 x, y;
    frame(q->up, &x, &y);
    const float a = 6.2831853f * (float)k / (float)(LOOKS - 1);
    return add(mul(q->up, 0.88f), add(mul(x, 0.475f * cosf(a)), mul(y, 0.475f * sinf(a))));
}
static V3 step_at(const Line *l, V3 p, V3 way, int k) { return add(p, mul(way, l->cell * ((float)k + 0.6f))); }
/// What lies along a way from outside in: how many times over it is hidden, by where the hairs are rooted; and how high that is once.
static void through(Line *l, V3 p, V3 way, float hides[BINS], float *thick) {
    float all = 0.f;
    *thick = 0.f;
    for (int b = 0; b < BINS; b++) hides[b] = 0.f;
    for (int k = HIGH_ - 1; k >= 0; k--) {
        const Cell *c = cell_at(&l->cells, key_of(step_at(l, p, way, k), l->cell), false);
        if (!c) continue;
        for (int b = 0; b < BINS; b++) { const float x = c->sum[b] * l->cell; hides[b] += x; all += x; }
        if (all >= 1.f && *thick == 0.f) *thick = l->cell * ((float)k + 1.f);
    }
}
static bool apart(const Box3 *a, V3 lo, V3 hi) { for (int c = 0; c < 3; c++) if (lo.c[c] > a->hi.c[c] || hi.c[c] < a->lo.c[c]) return true; return false; }
typedef struct { Lines_ *lines; const GroomOver *hair; const Ids *first; } Lay;
static void lay_line(void *of, size_t from, size_t to) {
    const Lay *w = of;
    const GroomOver *h = w->hair;
    for (size_t j = from; j < to; j++) {
        Line *l = &AT(*w->lines, j);
        const float cube = l->cell * l->cell * l->cell;
        for (size_t i = 0; i < h->many; i++) {
            const size_t a = AT(*w->first, i), n = h->counts[i];
            const V3 *p = h->at + a;
            V3 lo = p[0], hi = p[0];
            float long_ = 0.f;
            for (size_t k = 1; k < n; k++) { lo = lower(lo, p[k]); hi = upper(hi, p[k]); long_ += len(sub(p[k], p[k - 1])); }
            const V3 wide4 = v3(4.f * l->far, 4.f * l->far, 4.f * l->far);
            if (apart(&l->box, lo, hi) && apart(&(Box3){sub(l->box.lo, wide4), add(l->box.hi, wide4)}, p[0], p[0])) continue;
            float near = FLT_MAX;                               // its root to the line
            size_t by_ = 0;
            for (size_t k = 0; k < l->at.n; k++) { const V3 d = sub(p[0], AT(l->at, k).p); if (dot(d, d) < near) { near = dot(d, d); by_ = k; } }
            near = sqrtf(near);
            const int by = near < 0.4f * l->far ? 0 : near > 2.f * l->far && near < 4.f * l->far ? 1 + (dot(sub(p[0], AT(l->at, by_).p), sub(AT(l->side, 2 * by_), AT(l->side, 2 * by_ + 1))) > 0.f) : 3;
            if (by < 3) { l->sum[by] += (double)long_; l->n[by]++; }
            const int hue = near < 0.4f * l->far ? 0 : near > l->far && near < 2.f * l->far ? 1 : 2;
            if (hue < 2) { l->color[hue] = add(l->color[hue], add(h->color[a + n / 2], h->color[a + n - 1])); l->dyed[hue]++; }
            int bin = 0;
            while (bin < BINS - 1 && near > SPOT(NEAR_, bin) * mostf(l->is.deep, l->far)) bin++;
            for (size_t k = 0; k + 1 < n; k++) {
                const V3 d = sub(p[k + 1], p[k]);
                const float is = len(d);
                if (!(is > 0.f) || apart(&l->box, lower(p[k], p[k + 1]), upper(p[k], p[k + 1]))) continue;
                const size_t steps = (size_t)leastf(1.f + 2.f * is / l->cell, 4096.f);
                const float wide_ = 0.5f * (h->wide[a + k] + h->wide[a + k + 1]), much = 0.785f * wide_ * is / (float)steps / cube;
                for (size_t q = 0; q < steps; q++) {
                    Cell *c = cell_at(&l->cells, key_of(add(p[k], mul(d, ((float)q + 0.5f) / (float)steps)), l->cell), false);
                    if (c) c->sum[bin] += much;
                }
            }
        }
    }
}
static int upward(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static float middle(Floats *x) { if (!x->n) return 0.f; qsort(x->p, x->n, sizeof *x->p, upward); return AT(*x, x->n / 2); }
/// What is left of a line under its hair.
static void judge(Mem *m, Line *l) {
    Floats thick = {0};
    float seen = 0.f, by[BINS] = {0.f};
    size_t lost = 0;
    for (size_t i = 0; i < l->at.n; i++) {
        const Place *q = &AT(l->at, i);
        float open[BINS] = {0.f}, hides[BINS], high = 0.f, t;
        for (int k = 0; k < LOOKS; k++) {
            through(l, q->p, look_way(q, k), hides, &t);
            if (!k) high = t;
            float past = 0.f;
            for (int b = BINS - 1; b >= 0; b--) { past += hides[b]; open[b] += expf(-past) / (float)LOOKS; }
        }
        float rim[2];
        for (size_t k = 0; k < 2; k++) through(l, AT(l->side, 2 * i + k), q->up, hides, &rim[k]);
        const float groove = q->deep + leastf(rim[0], rim[1]) - high;       // how deep the coat itself is there
        lost += open[0] < 0.45f && high >= 0.7f * q->deep && groove < 0.5f * q->deep;
        seen += open[0];
        for (int b = 0; b < BINS; b++) by[b] += open[b];
        PUSH(m, thick, high);
    }
    const float n = (float)l->at.n;
    l->is.thick = middle(&thick);
    l->is.seen = seen / n; l->hidden = (float)lost / n;
    for (int b = 1; b < BINS && l->is.reach == 0.f; b++) if (by[b] / n > 0.75f) l->is.reach = SPOT(NEAR_, b - 1) * mostf(l->is.deep, l->far);
}
/// How far a colour is from another, as an eye takes it: 1 from black to white.
static float hue_far(V3 a, V3 b) { return len(sub(a, b)) / 1.7320508f; }
static bool missed(const Line *l) {
    const GroomSunk *s = &l->is;
    const double here = l->n[0] ? l->sum[0] / (double)l->n[0] : 0., one_ = l->n[1] ? l->sum[1] / (double)l->n[1] : 0., other = l->n[2] ? l->sum[2] / (double)l->n[2] : 0.;
    // Shorter than on both sides of it: where a coat grows longer over a fold of the body it is shorter than on one, and nobody cut that.
    const double beside = l->n[1] && l->n[2] ? least(one_, other) : most(one_, other);
    V3 c[2];
    for (int k = 0; k < 2; k++) for (int x = 0; x < 3; x++) c[k].c[x] = l->dyed[k] ? sqrtf(mostf(l->color[k].c[x], 0.f) / (2.f * (float)l->dyed[k])) : 0.f;
    // Hairs of the colour that is painted there draw it still, and longer ones over it than beside it are meant to cover it.
    // And what is a hand's breadth across is a fold of the body, whatever grows in it, unless somebody painted it.
    const bool cared = (here < 0.8 * beside && l->far < BROAD) || (l->marked > 0.1f && here < 1.1 * beside && hue_far(c[0], c[1]) < 0.06f);
    return cared && l->hidden > 0.35f && s->seen < 0.3f && s->thick > 0.8f * s->deep && s->reach > 0.f && s->long_ > 5.f * s->deep;
}
static uint32_t head(Ids *of, uint32_t i) { while (AT(*of, i) != i) { AT(*of, i) = AT(*of, AT(*of, i)); i = AT(*of, i); } return i; }
static int longer(const void *a, const void *b) { const GroomSunk *x = a, *y = b; return x->long_ != y->long_ ? x->long_ < y->long_ ? 1 : -1 : memcmp(&x->from, &y->from, sizeof x->from); }

GroomSunks groom_sunk(Mem *m, const Mesh *whole_, const GroomOver *hair, unsigned threads) {
    GroomSunks out = {0};
    Box3 box;
    Mem own;
    if (!mesh_box(whole_, &box) || !hair->many) return out;
    mem_open(&own);
    const float size = len(sub(box.hi, box.lo));
    Mesh bare = mesh_bare(&own, whole_, "hue");
    const Mesh skin = mesh_weld(&own, &bare, 1e-6f * size, threads);
    const size_t n = skin.at.n;
    // Which way is out at each point, and where the skin about it is higher.
    V3s up = {0}, about = {0};
    Floats many = {0}, edge = {0};
    Flags hollow = {0};
    SIZED(&own, up, n); SIZED(&own, about, n); SIZED(&own, many, n); SIZED(&own, edge, n); SIZED(&own, hollow, n);
    FILL(up, v3(0.f, 0.f, 0.f)); FILL(about, v3(0.f, 0.f, 0.f)); FILL(many, 0.f); FILL(edge, 0.f);
    for (size_t f = 0; f * 3 < skin.corners.n; f++) {
        const uint32_t *c = SPAN(skin.corners, f * 3, 3);
        const V3 p[3] = {AT(skin.at, c[0]), AT(skin.at, c[1]), AT(skin.at, c[2])}, w = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        for (int k = 0; k < 3; k++) {
            const V3 to = sub(p[(k + 1) % 3], p[k]);
            AT(up, c[k]) = add(AT(up, c[k]), w); AT(about, c[k]) = add(AT(about, c[k]), to); AT(many, c[k]) += 1.f; AT(edge, c[k]) += len(to);
        }
    }
    size_t some = 0;
    for (size_t i = 0; i < n; i++) {
        AT(up, i) = unit(AT(up, i));
        AT(hollow, i) = AT(many, i) > 0.f && dot(AT(about, i), AT(up, i)) > -0.03f * AT(edge, i);
        some += AT(hollow, i);
    }
    if (!some || some > MOST_WORK) { mem_close(&own); return out; }
    const Tri3s tris = mesh_tri3s(&own, skin.at, skin.corners);
    const Bvh tree = bvh_on(&own, tris, threads);
    Spots spot = {0};
    SIZED(&own, spot, n);
    share(n, 256, threads, seek_some, &(Seek){&skin, &tree, &up, &hollow, size, spot.p});
    // Places beside each other are one line; between two of them one that is none may lie.
    Ids of = {0};
    Flags on = {0};
    SIZED(&own, of, n); SIZED(&own, on, n);
    for (size_t i = 0; i < n; i++) { AT(of, i) = (uint32_t)i; AT(on, i) = AT(spot, i).deep > 0.f; }
    for (size_t e = 0; e < skin.corners.n; e++) {
        const uint32_t a = AT(skin.corners, e), b = AT(skin.corners, e % 3 == 2 ? e - 2 : e + 1);
        if (!AT(on, a) && !AT(on, b)) continue;
        const uint32_t x = head(&of, a), y = head(&of, b);
        AT(of, x > y ? x : y) = x > y ? y : x;
    }
    Ids to = {0}, count = {0};
    SIZED(&own, to, n); SIZED(&own, count, n);
    FILL(to, UINT32_MAX); FILL(count, 0);
    Groups groups = {0};
    for (size_t i = 0; i < n; i++) if (AT(on, i)) AT(count, head(&of, (uint32_t)i))++;
    for (size_t i = 0; i < n; i++) if (AT(on, i)) {
        const uint32_t h = head(&of, (uint32_t)i);
        if (AT(count, h) < 6) continue;
        if (AT(to, h) == UINT32_MAX) { AT(to, h) = (uint32_t)groups.n; PUSH(&own, groups, ((Ids){0})); }
        PUSH(&own, AT(groups, AT(to, h)), (uint32_t)i);
    }
    const Layer *hue = mesh_layer(&skin, "hue");
    Lines_ lines = {0};
    for (size_t g = 0; g < groups.n; g++) {
        const Ids *in = &AT(groups, g);
        Line l = {0};
        // Its ends: the farthest from any of it, and the farthest from that.
        uint32_t end[3] = {AT(*in, 0), AT(*in, 0), AT(*in, 0)};
        for (int turn = 0; turn < 2; turn++) {
            const V3 from = AT(skin.at, end[turn ? 1 : 0]);
            float far = -1.f;
            for (size_t i = 0; i < in->n; i++) { const float d = len(sub(AT(skin.at, AT(*in, i)), from)); if (d > far) { far = d; end[turn ? 2 : 1] = AT(*in, i); } }
        }
        const V3 a = AT(skin.at, end[1]), b = AT(skin.at, end[2]);
        Floats deep = {0}, far = {0};
        float best = FLT_MAX;
        for (size_t i = 0; i < in->n; i++) {
            const Spot *s = &AT(spot, AT(*in, i));
            const V3 p = AT(skin.at, AT(*in, i));
            const float to_a = len(sub(p, a)), to_b = len(sub(p, b)), d = fabsf(to_a - to_b);
            PUSH(&own, deep, s->deep); PUSH(&own, far, s->far);
            if (d < best) { best = d; l.is.over = p; }
        }
        l.is.from = a; l.is.to = b;
        l.is.long_ = len(sub(l.is.over, a)) + len(sub(b, l.is.over));
        const float r = middle(&far);
        if (l.is.long_ < 3.f * r) continue;
        l.cell = r / 5.f;
        l.far = r;
        // Of what lies across it the lowest places are its bottom.
        Floats marks = {0};
        for (size_t t = 0; t < PLACES; t++) {
            uint32_t low = UINT32_MAX;
            const float want = ((float)t + 0.5f) / (float)PLACES * len(sub(b, a));
            for (size_t i = 0; i < in->n; i++) {
                const uint32_t q = AT(*in, i);
                if (fabsf(dot(sub(AT(skin.at, q), a), unit(sub(b, a))) - want) > 0.7f * r) continue;
                if (AT(spot, q).far > r) continue;
                if (low == UINT32_MAX || AT(spot, q).deep > AT(spot, low).deep) low = q;
            }
            if (low == UINT32_MAX) continue;
            const Spot *s = &AT(spot, low);
            const V3 p = AT(skin.at, low);
            Hit h[2];
            V3 rim[2];
            bool whole = true;
            for (int k = 0; k < 2; k++) {
                const V3 o = add(p, add(mul(s->up, 2.f * s->far), mul(s->across, (k ? -1.3f : 1.3f) * s->far)));
                whole &= bvh_ray(&tree, o, mul(s->up, -1.f), 4.f * s->far, &h[k]);
                if (whole) rim[k] = add(o, mul(s->up, -h[k].t));
            }
            if (!whole) continue;
            if (hue) {
                float most_ = 0.f;                              // paint is often wider than what it lies in
                for (int far_ = 1; far_ < 4; far_++) {
                    V3 on[2] = {AT(hue->data.v3, low), AT(hue->data.v3, low)};
                    for (int k = 0; k < 2; k++) {
                        Hit at;
                        const V3 o = add(p, add(mul(s->up, 3.f * s->far), mul(s->across, (k ? -1.3f : 1.3f) * (float)far_ * s->far)));
                        if (!bvh_ray(&tree, o, mul(s->up, -1.f), 9.f * s->far, &at)) continue;
                        const uint32_t *c = SPAN(skin.corners, (size_t)at.tri * 3, 3);
                        on[k] = mul(add(AT(hue->data.v3, c[0]), add(AT(hue->data.v3, c[1]), AT(hue->data.v3, c[2]))), 1.f / 3.f);
                    }
                    const float is = leastf(hue_far(AT(hue->data.v3, low), on[0]), hue_far(AT(hue->data.v3, low), on[1]));
                    if (hue_far(on[0], on[1]) < 0.4f * is) most_ = mostf(most_, is);        // else it is where one spot ends
                }
                PUSH(&own, marks, most_);
            }
            PUSH(&own, l.at, ((Place){p, s->up, s->deep}));
            PUSH(&own, l.side, rim[0]); PUSH(&own, l.side, rim[1]);
        }
        if (l.at.n < 4) continue;
        deep.n = 0;                                             // from here on that of its bottom
        for (size_t i = 0; i < l.at.n; i++) PUSH(&own, deep, AT(l.at, i).deep);
        l.is.deep = middle(&deep);
        l.marked = middle(&marks);
        PUSH(&own, lines, l);
        if (lines.n > MOST_LINES) break;
    }
    // So many are a pattern and no face.
    if (!lines.n || lines.n > MOST_LINES) { mem_close(&own); return out; }
    for (size_t j = 0; j < lines.n; j++) {
        Line *l = &AT(lines, j);
        size_t room = 1;
        while (room < 2 * l->at.n * (LOOKS + 2) * HIGH_) room *= 2;
        SIZED(&own, l->cells, room);
        FILL(l->cells, (Cell){0});
        l->box = (Box3){AT(l->at, 0).p, AT(l->at, 0).p};
        for (size_t i = 0; i < l->at.n; i++) for (int w = 0; w < LOOKS + 2; w++) for (int k = 0; k < HIGH_; k++) {
            const Place *q = &AT(l->at, i);
            const V3 p = step_at(l, w < LOOKS ? q->p : AT(l->side, 2 * i + (size_t)(w - LOOKS)), w < LOOKS ? look_way(q, w) : q->up, k);
            (void)cell_at(&l->cells, key_of(p, l->cell), true);
            l->box.lo = lower(l->box.lo, p); l->box.hi = upper(l->box.hi, p);
        }
    }
    Ids first = {0};
    size_t sum = 0;
    SIZED(&own, first, hair->many);
    for (size_t i = 0; i < hair->many; i++) { AT(first, i) = (uint32_t)sum; sum += hair->counts[i]; }
    share(lines.n, 1, threads, lay_line, &(Lay){&lines, hair, &first});
    for (size_t j = 0; j < lines.n; j++) {
        judge(&own, &AT(lines, j));
        if (missed(&AT(lines, j))) PUSH(m, out, AT(lines, j).is);
    }
    if (out.n > 1) qsort(out.p, out.n, sizeof *out.p, longer);
    mem_close(&own);
    return out;
}
