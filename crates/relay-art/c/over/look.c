// What a camera sees of a dressed body in a pose: from ten sides, drawn small, which face is in front at each point, and whether it came
// through the cloth that covered it as it was made. src/rig/look.rs in C.
#include <xmmintrin.h>
#include "over/in.h"
#include "tex/eight.h"

#define DEEP 0.06f                                           // further than this under a garment nothing is covered by it, nor by what swings
#define SWINGS 0.25f
#define FAR 0.15f                                            // further before it than this it is something else that is there
#define LIP 0.012f                                           // a garment's edge is this wide
#define POINT 0.004f                                         // how large a point of the picture is
#define ACROSS 900.f                                         // the most points a picture is across
#define THIN 0.0015f                                         // what is through by less than this does not show: a thread's thickness
#define NONE UINT32_MAX

LookSide seem_side(size_t i) {
    float turn = i < 8 ? (float)i * 45.f : i == 8 ? 25.f : 205.f, tilt = i < 8 ? 8.f : 48.f;
    float s = sinf(to_radians(turn)), c = cosf(to_radians(turn)), u = sinf(to_radians(tilt)), v = cosf(to_radians(tilt));
    V3 way = v3(s * v, c * v, -u), right = unit(cross(way, v3(0.f, 0.f, 1.f)));
    return (LookSide){right, cross(right, way), way};
}

// ---- which points are within `far` of one of those marked
typedef struct { int32_t c[3]; } Cell;
static Cell cell_of(V3 p, float far) { Cell o; for (int k = 0; k < 3; k++) { double x = floor((double)(p.c[k] / far)); o.c[k] = x >= 2147483647. ? INT32_MAX : x > -2147483648. ? (int32_t)x : x < 0. ? INT32_MIN : 0; } return o; }
/// Cells as one key: two far apart may share one, and that costs a look and no more, for each point of it is measured.
static uint64_t cell_key(Cell c, int32_t x, int32_t y, int32_t z) {
    const uint64_t low = (1u << 21) - 1;
    return (((uint32_t)c.c[0] + (uint32_t)x) & low) | (((uint32_t)c.c[1] + (uint32_t)y) & low) << 21 | (((uint32_t)c.c[2] + (uint32_t)z) & low) << 42;
}
typedef struct { V3s at; Flags marked, lip; float far; Book held; Ids next; } Lipping;
static void lip_some(void *of, size_t from, size_t to) {
    Lipping *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->at, v);
        bool is = AT(w->marked, v);
        Cell c = cell_of(p, w->far);
        for (int i = 0; !is && i < 27; i++)
            for (uint32_t k = book_has(&w->held, cell_key(c, i % 3 - 1, i / 3 % 3 - 1, i / 9 - 1)); !is && k != NONE; k = AT(w->next, k)) { V3 d = sub(AT(w->at, k), p); is = dot(d, d) < w->far * w->far; }
        AT(w->lip, v) = is;
    }
}
static Flags near_marked(Mem *m, V3s at, Flags marked, float far, unsigned threads) {
    Lipping w = {.at = at, .marked = marked, .far = far, .held = book_of(m, 1024)};
    SIZED(m, w.next, at.n);
    SIZED(m, w.lip, at.n);
    for (size_t v = 0; v < at.n; v++) if (marked.p[v]) { uint32_t *is = book_at(&w.held, cell_key(cell_of(at.p[v], far), 0, 0, 0)); w.next.p[v] = *is; *is = (uint32_t)v; }
    share(at.n, 512, threads, lip_some, &w);
    return w.lip;
}

// ---- where a garment ends, by its outer side: its hems, not the edge of a pocket, a band or a fly that is sewn on it, past which its cloth goes on
typedef struct { V3s at; Tris own; const Bvh *tree; float k; Keyeds once; Flags ends; } Ending;
static void ends_some(void *of, size_t from, size_t to) {
    Ending *w = of;
    for (size_t i = from; i < to; i++) {
        Keyed e = AT(w->once, i);
        Tri3 f = tri_at(w->at, AT(w->own, e.v));
        V3 n = unit(side_out(&f)), a = AT(w->at, e.key >> 32), b = AT(w->at, (uint32_t)e.key), mid = mul(add(a, b), 0.5f), out = unit(cross(sub(b, a), n));
        if (dot(out, sub(mid, middle3(&f))) < 0.f) out = mul(out, -1.f);
        Hit h;
        AT(w->ends, i) = !(bvh_ray(w->tree, add(mid, add(mul(out, 0.004f * w->k), mul(n, 0.004f * w->k))), mul(n, -1.f), 0.013f * w->k, &h) && dot(unit(side_out(&AT(w->tree->tris, h.tri))), n) > 0.3f);
    }
}
Edges seem_ends(Mem *m, V3s at, Tris own, float k, unsigned threads) {
    Keyeds sides = {0}, spare = {0};
    SIZED(m, sides, own.n * 3);
    for (size_t t = 0; t < own.n; t++) for (size_t i = 0; i < 3; i++) sides.p[t * 3 + i] = (Keyed){side_key(own.p[t].v[i], own.p[t].v[(i + 1) % 3]), (uint32_t)t};
    sort_keyed(m, &sides, &spare, threads);
    Ending w = {.at = at, .own = own, .k = k};
    for (size_t i = 0; i < sides.n; i++) if (!(i && sides.p[i - 1].key == sides.p[i].key) && !(i + 1 < sides.n && sides.p[i + 1].key == sides.p[i].key)) PUSH(m, w.once, sides.p[i]);
    Edges o = {0};
    if (!w.once.n) return o;
    Bvh tree = tree_of(m, at, own, threads);
    w.tree = &tree;
    SIZED(m, w.ends, w.once.n);
    share(w.once.n, 256, threads, ends_some, &w);
    for (size_t i = 0; i < w.once.n; i++) if (w.ends.p[i]) PUSH(m, o, (Edge){{(uint32_t)(w.once.p[i].key >> 32), (uint32_t)w.once.p[i].key}});
    return o;
}

// ---- what is under what: straight out from each face, the garment there that faces the same way
LIST(Bvh, Bvhs);
typedef struct { const LookWorn *w; V3s at, normal; Ids worn, swing; IdsList over; Bvhs trees; } Laying;
static uint32_t under_of(const Laying *w, size_t t) {
    uint32_t worn = AT(w->worn, t);
    size_t l = worn / 2;
    // Inner sides cover nothing and are covered by all; what hangs over it as hair does is not under it.
    if (l >= w->trees.n || (worn == 0 && w->swing.n && AT(w->swing, t) > 0)) return 0;
    Tri v = AT(w->w->tris, t);
    Tri3 at = tri_at(w->at, v);
    V3 p = middle3(&at), n = unit(add(add(add(v3(0.f, 0.f, 0.f), AT(w->normal, v.v[0])), AT(w->normal, v.v[1])), AT(w->normal, v.v[2])));
    // A lining is under what its outer side is under.
    if (worn % 2 == 1) n = mul(n, -1.f);
    float k = w->w->k;
    for (int i = 0; i < 2; i++) {
        Hit h;
        if (!bvh_ray(&w->trees.p[l], sub(p, mul(n, 0.001f * k)), n, (i ? SWINGS : DEEP) * k, &h)) continue;
        uint32_t of = AT(w->w->of, AT(w->over.p[l], h.tri));
        if (dot(n, side_out(&AT(w->trees.p[l].tris, h.tri))) > 0.f && (h.t < DEEP * k || AT(w->w->swings, of))) return of;
    }
    return 0;
}
static void under_some(void *of, size_t from, size_t to) { Laying *w = of; for (size_t t = from; t < to; t++) AT(w->w->under, t) = under_of(w, t); }
bool seem_worn(Mem *m, const Figure *f, LookWorn *o, unsigned threads) {
    *o = (LookWorn){0};
    Ids worn = dress_layer(&f->mesh, "worn"), swing = dress_layer(&f->mesh, "swing");
    bool any = false;
    for (size_t t = 0; t < worn.n; t++) any |= worn.p[t] > 1;
    if (!any) return false;
    V3s at = f->mesh.at;
    o->k = dress_size(m, f);
    o->tris = dress_tris(m, &f->mesh);
    size_t n = o->tris.n;
    uint32_t most_ = 0;
    SIZED(m, o->of, n);
    for (size_t t = 0; t < n; t++) { uint32_t w = AT(worn, t); o->of.p[t] = w % 2 == 0 ? w / 2 : 0; most_ = high_of(most_, o->of.p[t]); }
    ZEROES(m, o->swings, (size_t)most_ + 1);
    for (size_t t = 0; t < n && t < swing.n; t++) if (swing.p[t] > 0) o->swings.p[o->of.p[t]] = 1;
    o->swings.p[0] = 0;
    // ---- its edges
    Flags edge = {0};
    ZEROES(m, edge, at.n);
    {
        // The faces of each garment, by one walk over them.
        Keyeds by = {0}, spare = {0};
        for (size_t t = 0; t < n; t++) if (o->of.p[t]) PUSH(m, by, (Keyed){o->of.p[t], (uint32_t)t});
        sort_keyed(m, &by, &spare, threads);
        for (size_t from = 0, to; from < by.n; from = to) {
            Tris own = {0};
            for (to = from; to < by.n && by.p[to].key == by.p[from].key; to++) PUSH(m, own, o->tris.p[by.p[to].v]);
            Edges e = seem_ends(m, at, own, o->k, threads);
            for (size_t i = 0; i < e.n; i++) AT(edge, e.p[i].v[0]) = AT(edge, e.p[i].v[1]) = 1;
        }
    }
    // The lip of a boot is many small faces wide.
    Flags lip = near_marked(m, at, edge, LIP * o->k, threads);
    SIZED(m, o->rim, n);
    SIZED(m, o->own, n);
    SIZED(m, o->under, n);
    for (size_t t = 0; t < n; t++) {
        Tri v = o->tris.p[t];
        o->rim.p[t] = o->of.p[t] > 0 && (AT(lip, v.v[0]) || AT(lip, v.v[1]) || AT(lip, v.v[2]));
        o->own.p[t] = worn.p[t] == 0 ? !swing.n || AT(swing, t) == 0 : worn.p[t] % 2 == 0;
    }
    Laying w = {.w = o, .at = at, .normal = rig_smooth_normals(m, &f->mesh), .worn = worn, .swing = swing};
    ZEROES(m, w.over, most_);
    ZEROES(m, w.trees, most_);
    for (size_t l = 0; l < most_; l++) {
        Tris own = {0};
        for (size_t t = 0; t < n; t++) if (o->of.p[t] > l) { PUSH(m, w.over.p[l], (uint32_t)t); PUSH(m, own, o->tris.p[t]); }
        w.trees.p[l] = tree_of(m, at, own, threads);
    }
    share(n, 512, threads, under_some, &w);
    return true;
}

// ---- drawn from one side
typedef struct { float z; uint32_t t; } Front;
LIST(Front, Fronts);
typedef struct {
    const LookWorn *w; V3s at, flat; V3 way; float lo[2], px;      // flat: where each point lies in the picture, and how deep
    size_t wide, high, garments;
    Fronts front;
    FloatsList cloth, back;                                  // by garment: how near its outside is at each point, and the nearest side that looks away
    Floats deep;
    size_t t, met;                                           // the face being drawn, and how much of it was counted
} Drawn;
/// Which of eight are all ones.
HOT unsigned bits8(const I8 *x) { __m128 h[2]; memcpy(h, x, sizeof h); return (unsigned)_mm_movemask_ps(h[0]) | (unsigned)_mm_movemask_ps(h[1]) << 4; }
typedef void (*OnPoint)(Drawn *d, size_t i, float z, bool away);
/// The first whole number from `x` on, and the last up to it, as places in a picture: below 0 is 0.
HOT size_t next_of(float x) { return !(x > 0.f) ? 0 : x < 1e6f ? (size_t)(int32_t)x + ((float)(int32_t)x < x) : place((double)ceilf(x)); }
HOT size_t last_of(float x) { return !(x > 0.f) ? 0 : x < 1e6f ? (size_t)(int32_t)x : place((double)floorf(x)); }
/// Each point of the picture a face lies on, how deep it is there, and whether the face looks away.
HOT void draw(Drawn *d, size_t t, OnPoint on) {
    const Tri v = AT(d->w->tris, t);
    const V3 p[3] = {AT(d->flat, v.v[0]), AT(d->flat, v.v[1]), AT(d->flat, v.v[2])};
    size_t from[2], to[2], side[2] = {d->wide - 1, d->high - 1};
    for (int k = 0; k < 2; k++) {
        from[k] = next_of(leastf(leastf(p[0].c[k], p[1].c[k]), p[2].c[k]));
        to[k] = last_of(mostf(mostf(p[0].c[k], p[1].c[k]), p[2].c[k]));
        if (to[k] > side[k]) to[k] = side[k];
        if (from[k] > to[k]) return;
    }
    float whole_ = (p[1].c[0] - p[0].c[0]) * (p[2].c[1] - p[0].c[1]) - (p[2].c[0] - p[0].c[0]) * (p[1].c[1] - p[0].c[1]);
    // What faces away counts too: a lining whose outer side was cut away shows its back, in a picture and in cloth of two sides.
    bool away = whole_ < 0.f;
    if (fabsf(whole_) <= 1e-6f) return;
    d->t = t;
    // Eight points of a row at once, those past the face's box left out.
    const F8 all = ALL8(whole_), z0 = ALL8(p[0].c[2]), z1 = ALL8(p[1].c[2]), z2 = ALL8(p[2].c[2]);
    const F8 x0 = ALL8(p[0].c[0]), x1 = ALL8(p[1].c[0]), up0 = ALL8(p[1].c[1] - p[0].c[1]), up1 = ALL8(p[2].c[1] - p[1].c[1]);
    for (size_t y = from[1]; y <= to[1]; y++) {
        const F8 row0 = ALL8((p[1].c[0] - p[0].c[0]) * ((float)y - p[0].c[1])), row1 = ALL8((p[2].c[0] - p[1].c[0]) * ((float)y - p[1].c[1]));
        for (size_t x = from[0]; x <= to[0]; x += LANES) {
            const F8 at = ALL8((float)x) + (F8){0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f};
            const F8 c = (row0 - (at - x0) * up0) / all, a = (row1 - (at - x1) * up1) / all, b = 1.f - a - c;
            const I8 off = (a < 0.f) | (b < 0.f) | (c < 0.f);
            unsigned in = ~bits8(&off) & 0xffu;
            if (to[0] - x < LANES - 1) in &= (2u << (to[0] - x)) - 1u;
            if (!in) continue;
            const F8 z = a * z0 + b * z1 + c * z2;
            for (; in; in &= in - 1) { int l = __builtin_ctz(in); on(d, y * d->wide + x + (size_t)l, z[l], away); }
        }
    }
}
HOT void first_on(Drawn *d, size_t i, float z, bool away) {
    size_t g = d->w->of.p[d->t];
    if (away && d->w->own.p[d->t]) for (size_t b = g ? g - 1 : 0; b < d->garments; b++) { float *x = &AT(d->back.p[b], i); if (z < *x) *x = z; }
    if (g > 0 && !away) { float *x = &AT(AT(d->cloth, g - 1), i); if (z < *x) *x = z; }
    Front *f = &AT(d->front, i);
    if (z < f->z || (z == f->z && d->t < f->t)) *f = (Front){z, (uint32_t)d->t};
}
HOT void behind_on(Drawn *d, size_t i, float z, bool away) {
    (void)away;
    size_t g = d->w->under.p[d->t] - 1;
    float c = AT(d->cloth.p[g], i), b = AT(d->back.p[g], i);
    uint32_t f = AT(d->front, i).t;
    if (f != d->t && c - z > THIN && c - z < FAR * d->w->k && !(b > z && b < c) && AT(d->w->under, f) > 0) d->met++;
}
HOT void seem_fronts_body(Drawn *d) { for (size_t t = 0; t < d->w->tris.n; t++) draw(d, t, first_on); }
HOT void seem_behind_body(Drawn *d, Ids met) {
    for (size_t t = 0; t < d->w->tris.n; t++) if (AT(d->w->under, t)) { d->met = 0; draw(d, t, behind_on); AT(met, t) = (uint32_t)d->met; }
}
TWICE(seem_fronts, (Drawn *d), (d))
TWICE(seem_behind, (Drawn *d, Ids met), (d, met))
static Tri3 face_at(const Drawn *d, uint32_t t) { return tri_at(d->at, AT(d->w->tris, t)); }
/// The outside of a garment as one looks at it: of one sheet, at whose inner side one looks up a hem, one sees the back.
static bool outside(const Drawn *d, uint32_t t, uint32_t g) {
    if (t == NONE || AT(d->w->of, t) != g || AT(d->w->rim, t)) return false;
    Tri3 f = face_at(d, t);
    return dot(side_out(&f), d->way) < 0.f;
}
static float deep_of(const Drawn *d, size_t i) {
    Front f = d->front.p[i];
    if (f.t == NONE) return 0.f;
    uint32_t g = AT(d->w->under, f.t);
    if (!g) return 0.f;
    float c = AT(d->cloth.p[g - 1], i), b = AT(d->back.p[g - 1], i), deep = c - f.z;
    // With the far side of the leg between them, as a shin before the toe of its own shoe, it is not through it; nor with that of the garment,
    // when one looks in at its hem.
    if (b > f.z && b < c) return 0.f;
    // Below nothing: through it by so little that it does not show, and yet no place where it shows of its own right.
    if (deep > THIN && deep < FAR * d->w->k) { Tri3 t = face_at(d, f.t); return deep * mostf(fabsf(dot(unit(side_out(&t)), d->way)), 0.05f); }
    return deep > 0.f && deep <= THIN ? -1.f : 0.f;
}
/// What hangs together from a point on: of what garment covers it (`deep`: only where it came through that), and how much of its edge is met
/// by that garment.
typedef struct { Ats all; size_t met, round; } Isle;
static void isle_of(Mem *m, Drawn *d, size_t i, uint32_t g, bool deep, Flags *done, Ats *todo, Isle *o) {
    o->all.n = todo->n = 0;
    o->met = o->round = 0;
    AT(*done, i) = 1;
    PUSH(m, *todo, i);
    while (todo->n) {
        i = todo->p[--todo->n];
        PUSH(m, o->all, i);
        // An empty border is all round the picture.
        size_t by[4] = {i - 1, i + 1, i - d->wide, i + d->wide};
        for (int k = 0; k < 4; k++) {
            size_t j = by[k];
            Front f = AT(d->front, j);
            bool same = f.t != NONE && AT(d->w->under, f.t) == g;
            if (same && (!deep || AT(d->deep, j) > 0.f)) { if (!AT(*done, j)) { done->p[j] = 1; PUSH(m, *todo, j); } continue; }
            o->round++;
            if (deep && same && d->deep.p[j] < 0.f) { o->met++; continue; }
            // Where it comes out the cloth behind it goes on beside it; past a hem it does not.
            if (outside(d, f.t, g) && (deep ? fabsf(f.z - AT(d->cloth.p[g - 1], i)) < 0.015f * d->w->k : fabsf(f.z - d->front.p[i].z) < 0.03f * d->w->k)) o->met++;
        }
    }
}
/// Whether a face has the garment over it, straight out.
static bool within_it(const Drawn *d, const Bvh *tree, uint32_t t) {
    Tri3 f = face_at(d, t);
    V3 n = unit(side_out(&f));
    Hit h;
    return bvh_ray(tree, add(middle3(&f), mul(n, 5e-4f)), n, DEEP * d->w->k, &h) && dot(n, side_out(&AT(tree->tris, h.tri))) > 0.f;
}
LookSight seem_from(Mem *out_m, const LookWorn *w, V3s at, const LookSide *side, bool peel) {
    LookSight o = {0};
    Mem own_, *m = &own_;
    mem_open(m);
    Drawn d = {.w = w, .at = at, .way = side->way, .garments = w->swings.n ? w->swings.n - 1 : 0};
    float hi[2] = {-FLT_MAX, -FLT_MAX};
    d.lo[0] = d.lo[1] = FLT_MAX;
    SIZED(m, d.flat, at.n);
    for (size_t v = 0; v < at.n; v++) {
        V3 p = v3(dot(at.p[v], side->right), dot(at.p[v], side->up), dot(at.p[v], side->way));
        d.flat.p[v] = p;
        for (int k = 0; k < 2; k++) { d.lo[k] = leastf(d.lo[k], p.c[k]); hi[k] = mostf(hi[k], p.c[k]); }
    }
    float wide_ = mostf(hi[0] - d.lo[0], hi[1] - d.lo[1]), k_ = w->k;
    if (!(isfinite(wide_) && wide_ > 0.f)) { mem_close(m); return o; }
    d.px = mostf(POINT * leastf(k_, 1.f), wide_ / ACROSS);
    d.wide = place((double)((hi[0] - d.lo[0]) / d.px)) + 3;
    d.high = place((double)((hi[1] - d.lo[1]) / d.px)) + 3;
    size_t n = d.wide * d.high;
    float area = d.px;
    SIZED(m, d.front, n);
    FILL(d.front, ((Front){FLT_MAX, NONE}));
    ZEROES(m, d.cloth, d.garments);
    ZEROES(m, d.back, d.garments);
    for (size_t g = 0; g < d.garments; g++) { SIZED(m, d.cloth.p[g], n); FILL(d.cloth.p[g], FLT_MAX); SIZED(m, d.back.p[g], n); FILL(d.back.p[g], FLT_MAX); }
    for (size_t v = 0; v < at.n; v++) for (int k = 0; k < 2; k++) d.flat.p[v].c[k] = (d.flat.p[v].c[k] - d.lo[k]) / d.px + 1.f;
    seem_fronts(&d);
    // ---- what is in front of the cloth that was over it
    SIZED(m, d.deep, n);
    for (size_t i = 0; i < n; i++) d.deep.p[i] = deep_of(&d, i);
    // What lies behind something else that came through shows as soon as that is cut away.
    if (peel) {
        Ids met = {0};
        ZEROES(m, met, w->tris.n);
        seem_behind(&d, met);
        for (size_t t = 0; t < met.n; t++) if (met.p[t]) PUSH(out_m, o.behind, (SeenFace){(uint32_t)t, (float)met.p[t] * area * area});
    }
    // ---- islands of what is covered in the midst of what covers it: no place where it shows of its own right, how little of it is through
    Flags island = {0}, done = {0}, legal = {0};
    ZEROES(m, island, n);
    ZEROES(m, done, n);
    ZEROES(m, legal, n);
    Ats todo = {0};
    Isle a = {0};
    for (size_t i = 0; i < n; i++) {
        uint32_t t = d.front.p[i].t;
        if (done.p[i] || t == NONE || AT(w->under, t) == 0) continue;
        isle_of(m, &d, i, w->under.p[t], false, &done, &todo, &a);
        if (a.met * 2 > a.round) for (size_t k = 0; k < a.all.n; k++) island.p[a.all.p[k]] = 1;
    }
    FILL(done, 0);
    Bvhs trees = {0};
    ZEROES(m, trees, d.garments);
    Ids faces = {0};
    for (size_t i = 0; i < n; i++) {
        uint32_t t = d.front.p[i].t;
        if (t == NONE) continue;
        if (d.deep.p[i] <= 0.f) { legal.p[i] = d.deep.p[i] == 0.f && !island.p[i]; continue; }
        if (done.p[i]) continue;
        // A patch, by what garment it came through.
        uint32_t g = AT(w->under, t);
        isle_of(m, &d, i, g, true, &done, &todo, &a);
        float depth = 0.f;
        for (size_t k = 0; k < a.all.n; k++) depth = mostf(depth, d.deep.p[a.all.p[k]]);
        // Hardly met by it, it is bare skin beside a hem; a speck, or one half met, is told as neither.
        if (a.met * 12 < a.round) { for (size_t k = 0; k < a.all.n; k++) legal.p[a.all.p[k]] = !island.p[a.all.p[k]]; continue; }
        // A belly that hangs over a waistband meets it below only; what came through has cloth most of the way round.
        if (a.met * 2 < a.round || depth < THIN || a.all.n < 2) continue;
        size_t worst = a.all.p[0];
        faces.n = 0;
        for (size_t k = 0; k < a.all.n; k++) {
            size_t j = a.all.p[k];
            int32_t x = rank(d.deep.p[j]), y = rank(d.deep.p[worst]);
            if (x > y || (x == y && j < worst)) worst = j;
            PUSH(m, faces, d.front.p[j].t);
        }
        qsort(faces.p, faces.n, sizeof *faces.p, by_id_);
        // An ankle that one sees by looking up a hem has its cloth over it all the same.
        Bvh *tree = &AT(trees, g - 1);
        if (!tree->nodes.n) { Tris own = {0}; for (size_t q = 0; q < w->tris.n; q++) if (w->of.p[q] == g) PUSH(m, own, w->tris.p[q]); *tree = tree_of(m, at, own, 1); }
        LookPatch p = {.garment = g, .deep = depth, .area = (float)a.all.n * area * area, .worst = d.front.p[worst].t};
        float covered = -0.f, all = -0.f;
        for (size_t from = 0, to; from < faces.n; from = to) {
            for (to = from; to < faces.n && faces.p[to] == faces.p[from]; to++) {}
            SeenFace f = {faces.p[from], (float)(to - from) * area * area};
            PUSH(m, p.faces, f);
            all += f.area;
            if (within_it(&d, tree, f.face)) covered += f.area;
        }
        if (covered * 2.f > all) continue;
        p.faces = SAME_OF(out_m, p.faces);
        PUSH(out_m, o.through, p);
    }
    Ids many = {0};
    ZEROES(m, many, w->tris.n);
    for (size_t i = 0; i < n; i++) if (legal.p[i]) AT(many, d.front.p[i].t)++;
    for (size_t t = 0; t < many.n; t++) if (many.p[t]) PUSH(out_m, o.shown, (SeenFace){(uint32_t)t, (float)many.p[t] * area * area});
    mem_close(m);
    return o;
}

Tris seem_beside(Mem *m, const LookWorn *w) {
    Keyeds sides = {0}, spare = {0};
    SIZED(m, sides, w->tris.n * 3);
    for (size_t t = 0; t < w->tris.n; t++) for (size_t i = 0; i < 3; i++) sides.p[t * 3 + i] = (Keyed){side_key(w->tris.p[t].v[i], w->tris.p[t].v[(i + 1) % 3]), (uint32_t)t};
    sort_keyed(m, &sides, &spare, 1);
    Tris o = {0};
    SIZED(m, o, w->tris.n);
    FILL(o, ((Tri){{NONE, NONE, NONE}}));
    for (size_t i = 0; i + 1 < sides.n; i++) {
        if (sides.p[i].key != sides.p[i + 1].key) continue;
        uint32_t ab[2] = {sides.p[i].v, sides.p[i + 1].v};
        for (int e = 0; e < 2; e++) for (int k = 0; k < 3; k++) { uint32_t *x = &AT(o, ab[e]).v[k]; if (*x == NONE) { *x = ab[1 - e]; break; } }
    }
    return o;
}
size_t seem_first(const LookWorn *w, uint32_t garment) { for (size_t t = 0; t < w->of.n; t++) if (w->of.p[t] == garment) return t; return NO_BONE; }

static SeenFaces shown_of(const void *of, Mem *m, V3s at, size_t side) { LookSide s = seem_side(side); return seem_from(m, of, at, &s, false).shown; }
TearLook seem_asked(const LookWorn *w) { return (TearLook){.of = w, .has = w != NULL, .sides = LOOK_SIDES, .shown = shown_of}; }
