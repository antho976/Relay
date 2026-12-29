// What a camera sees of a dressed body in a pose: from ten sides, drawn small, which face is in front at each point, and whether it came
// through the cloth that covered it as it was made. src/rig/look.rs in C.
#include <immintrin.h>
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
typedef struct {
    const LookWorn *w; V3s at; V3 way; float lo[2], px;
    Floats flat[3];                                          // where each point lies in the picture, and how deep
    size_t wide, high, garments, all;                        // all: the places of a picture, and some past its end, for blocks of sixteen reach over it
    // The front face at each point and how deep it is there, what covers that face at rest, and how far it is through that.
    Ids front, under;
    Floats z, deep;
    // By garment, a picture each, one after another: how near its outside is at each point (`cloth_of`), then the nearest side that looks away of it
    // and of all that is under it (`back_of`).
    Floats sides;
} Drawn;
static size_t cloth_of(const Drawn *d, uint32_t g) { return (size_t)(g - 1) * d->all; }
static size_t back_of(const Drawn *d, uint32_t g) { return (d->garments + g - 1) * d->all; }
/// Which of eight are all ones.
HOT unsigned bits8(const I8 *x) { __m128 h[2]; memcpy(h, x, sizeof h); return (unsigned)_mm_movemask_ps(h[0]) | (unsigned)_mm_movemask_ps(h[1]) << 4; }
// Sixteen points of the picture side by side: four of each of four rows, or eight of each of two.
enum { POINTS = 16 };
typedef float F16 __attribute__((vector_size(4 * POINTS)));
typedef int32_t I16 __attribute__((vector_size(4 * POINTS)));
typedef uint32_t U16 __attribute__((vector_size(4 * POINTS)));
#define ALL16(x) ((x) - (F16){0})
#define PICK16(m, a, b) ((F16)(((U16)(m) & (U16)(a)) | (~(U16)(m) & (U16)(b))))
HOT unsigned bits16(const I16 *x) {
#ifdef __AVX512DQ__
    return _mm512_movepi32_mask((__m512i)*x);
#else
    __m128 h[4];
    memcpy(h, x, sizeof h);
    return (unsigned)_mm_movemask_ps(h[0]) | (unsigned)_mm_movemask_ps(h[1]) << 4 | (unsigned)_mm_movemask_ps(h[2]) << 8 | (unsigned)_mm_movemask_ps(h[3]) << 12;
#endif
}
HOT void take16(const void *from, size_t wide, size_t each, void *out) { for (size_t r = 0; r < POINTS / each; r++) memcpy((float *)out + r * each, (const float *)from + r * wide, each * 4); }
HOT void give16(const void *from, size_t wide, size_t each, void *out) { for (size_t r = 0; r < POINTS / each; r++) memcpy((float *)out + r * wide, (const float *)from + r * each, each * 4); }
/// Eight faces at once as they are drawn: their box in the picture, and by corner and side what a point of it is told by.
typedef struct { float x0[LANES], x1[LANES], y0[LANES], y1[LANES], ax[LANES], bx[LANES], up0[LANES], up1[LANES], all[LANES], z[3][LANES]; int32_t from[2][LANES], to[2][LANES]; } Eights;
/// Each point of the picture face `l` of eight lies on, and how deep it is there. behind: counted where it is before its cover with another before it,
/// for which it has to be under one; else it is the front where it is the nearest, and the nearest of its own `side` (NO_SIDE: it has none).
/// each: how many points of a row are done at once, 4 for one no wider than that, or most of the sixteen would be past the face.
#define NO_SIDE SIZE_MAX
HOT size_t draw(Drawn *d, const Eights *e, size_t l, uint32_t t, size_t side, uint32_t g, size_t each, bool behind) {
    const size_t x0 = (size_t)e->from[0][l], x1 = (size_t)e->to[0][l], y0 = (size_t)e->from[1][l], y1 = (size_t)e->to[1][l], wide = d->wide, rows = POINTS / each;
    // All it can reach, looked at once: the rows of the last block, and as far to the right.
    const size_t first = y0 * wide + x0, reach = (y1 - y0 + rows - 1) * wide + (x1 - x0) + each;
    float *z = SPAN(d->z, first, reach);
    uint32_t *front = SPAN(d->front, first, reach);
    float *own = !behind && side != NO_SIDE ? SPAN(d->sides, side + first, reach) : NULL;
    const float *cloth = behind ? SPAN(d->sides, cloth_of(d, g) + first, reach) : NULL, *back = behind ? SPAN(d->sides, back_of(d, g) + first, reach) : NULL;
    const uint32_t *under = behind ? SPAN(d->under, first, reach) : NULL;
    const F16 all = ALL16(e->all[l]), z0 = ALL16(e->z[0][l]), z1 = ALL16(e->z[1][l]), z2 = ALL16(e->z[2][l]), px0 = ALL16(e->x0[l]), px1 = ALL16(e->x1[l]);
    const F16 up0 = ALL16(e->up0[l]), up1 = ALL16(e->up1[l]), ax = ALL16(e->ax[l]), bx = ALL16(e->bx[l]), py0 = ALL16(e->y0[l]), py1 = ALL16(e->y1[l]);
    const F16 right = each == 4 ? (F16){0.f, 1.f, 2.f, 3.f, 0.f, 1.f, 2.f, 3.f, 0.f, 1.f, 2.f, 3.f, 0.f, 1.f, 2.f, 3.f} : (F16){0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f};
    const F16 down = each == 4 ? (F16){0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, 2.f, 2.f, 2.f, 2.f, 3.f, 3.f, 3.f, 3.f} : (F16){0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f};
    const F16 last_x = ALL16((float)x1), last_y = ALL16((float)y1), far = ALL16(FAR * d->w->k);
    const U16 self = t | (U16){0};
    size_t met = 0;
    for (size_t y = y0; y <= y1; y += rows) {
        const F16 at_y = ALL16((float)y) + down, row0 = ax * (at_y - py0), row1 = bx * (at_y - py1);
        const I16 in_y = at_y <= last_y;
        for (size_t x = x0; x <= x1; x += each) {
            const F16 at = ALL16((float)x) + right, c = (row0 - (at - px0) * up0) / all, a = (row1 - (at - px1) * up1) / all, b = 1.f - a - c;
            const I16 in = ~((a < 0.f) | (b < 0.f) | (c < 0.f)) & (at <= last_x) & in_y;
            if (each > 4 && !bits16(&in)) continue;
            const F16 deep = a * z0 + b * z1 + c * z2;
            const size_t i = (y - y0) * wide + (x - x0);
            U16 f;
            take16(front + i, wide, each, &f);
            if (behind) {
                F16 o, k;
                U16 u;
                take16(cloth + i, wide, each, &o);
                take16(back + i, wide, each, &k);
                take16(under + i, wide, each, &u);
                const I16 is = in & (f != self) & (o - deep > THIN) & (o - deep < far) & ~((k > deep) & (k < o)) & (u > 0u);
                met += (size_t)__builtin_popcount(bits16(&is));
                continue;
            }
            F16 was;
            take16(z + i, wide, each, &was);
            const I16 nearer = in & ((deep < was) | ((deep == was) & (self < f)));
            was = PICK16(nearer, deep, was);
            f = ((U16)nearer & self) | (~(U16)nearer & f);
            give16(&was, wide, each, z + i);
            give16(&f, wide, each, front + i);
            if (!own) continue;
            take16(own + i, wide, each, &was);
            was = PICK16(in & (deep < was), deep, was);
            give16(&was, wide, each, own + i);
        }
    }
    return met;
}
/// Eight faces from `t` on made ready to be drawn. The bits of those with a point of the picture in their box, and in `away` of those that look away:
/// what faces away counts too, for a lining whose outer side was cut away shows its back, in a picture and in cloth of two sides.
HOT unsigned ready8(const Drawn *d, size_t t, size_t many, Eights *e, unsigned *away) {
    const Tri *v = SPAN(d->w->tris, t, many);
    F8 p[3][3];
    for (int c = 0; c < 3; c++) {
        U8 at = {0};
        for (size_t l = 0; l < many; l++) at[l] = v[l].v[c];
        const I8 past = at >= (uint32_t)d->at.n;
        if (bits8(&past)) give_up("a face of what is worn has a corner that is not there");
        for (int k = 0; k < 3; k++) { const float *from = d->flat[k].p; p[c][k] = (F8){from[at[0]], from[at[1]], from[at[2]], from[at[3]], from[at[4]], from[at[5]], from[at[6]], from[at[7]]}; }
    }
    const float side[2] = {(float)(d->wide - 1), (float)(d->high - 1)};
    I8 none = {0};
    for (int k = 0; k < 2; k++) {
        // The first whole number from the least on and the last up to the most. What is no number is nowhere.
        F8 lo = LEAST8(LEAST8(p[0][k], p[1][k]), p[2][k]), hi = MOST8(MOST8(p[0][k], p[1][k]), p[2][k]);
        lo = PICK(lo > 0.f, lo, ALL8(0.f));
        hi = PICK(hi > 0.f, PICK(hi < side[k], hi, ALL8(side[k])), ALL8(0.f));
        lo = PICK(lo < side[k] + 1.f, lo, ALL8(side[k] + 1.f));
        const I8 low = __builtin_convertvector(lo, I8), to = __builtin_convertvector(hi, I8), from = low - (__builtin_convertvector(low, F8) < lo);
        none |= from > to;
        memcpy(e->from[k], &from, sizeof from);
        memcpy(e->to[k], &to, sizeof to);
    }
    const F8 ax = p[1][0] - p[0][0], up0 = p[1][1] - p[0][1], whole_ = ax * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * up0, bx = p[2][0] - p[1][0], up1 = p[2][1] - p[1][1];
    const I8 is = ~none & (ABS8(whole_) > 1e-6f), turned = whole_ < 0.f;
    store8(&p[0][0], e->x0); store8(&p[1][0], e->x1); store8(&p[0][1], e->y0); store8(&p[1][1], e->y1);
    store8(&ax, e->ax); store8(&bx, e->bx); store8(&up0, e->up0); store8(&up1, e->up1); store8(&whole_, e->all);
    for (int c = 0; c < 3; c++) store8(&p[c][2], e->z[c]);
    *away = bits8(&turned);
    return bits8(&is) & ((1u << many) - 1u);
}
HOT void seem_fronts_body(Drawn *d) {
    const size_t n = d->w->tris.n;
    const uint32_t *of = SPAN(d->w->of, 0, n);
    const uint8_t *owned = SPAN(d->w->own, 0, n);
    for (size_t t = 0; t < n; t += LANES) {
        Eights e;
        unsigned away;
        for (unsigned is = ready8(d, t, n - t < LANES ? n - t : LANES, &e, &away); is; is &= is - 1) {
            const size_t l = (size_t)__builtin_ctz(is);
            const uint32_t g = of[t + l];
            const bool turned = away >> l & 1;
            const size_t side = !turned ? g ? cloth_of(d, g) : NO_SIDE : owned[t + l] && d->garments ? back_of(d, g ? g : 1) : NO_SIDE;
            if (e.to[0][l] - e.from[0][l] < 4) draw(d, &e, l, (uint32_t)(t + l), side, 0, 4, false); else draw(d, &e, l, (uint32_t)(t + l), side, 0, 8, false);
        }
    }
    // A side that looks away counts for all that is worn over it.
    for (uint32_t g = 2; g <= d->garments; g++) {
        const float *a = SPAN(d->sides, back_of(d, g - 1), d->all);
        float *b = SPAN(d->sides, back_of(d, g), d->all);
        for (size_t i = 0; i < d->all; i++) b[i] = a[i] < b[i] ? a[i] : b[i];
    }
}
HOT void seem_behind_body(Drawn *d, Ids met) {
    const size_t n = d->w->tris.n;
    const uint32_t *under = SPAN(d->w->under, 0, n);
    uint32_t *out = SPAN(met, 0, n);
    for (size_t t = 0; t < n; t += LANES) {
        const size_t many = n - t < LANES ? n - t : LANES;
        unsigned any = 0, away;
        for (size_t l = 0; l < many; l++) any |= (unsigned)(under[t + l] > 0) << l;
        if (!any) continue;
        Eights e;
        for (unsigned is = ready8(d, t, many, &e, &away) & any; is; is &= is - 1) {
            const size_t l = (size_t)__builtin_ctz(is);
            out[t + l] = (uint32_t)(e.to[0][l] - e.from[0][l] < 4 ? draw(d, &e, l, (uint32_t)(t + l), NO_SIDE, under[t + l], 4, true) : draw(d, &e, l, (uint32_t)(t + l), NO_SIDE, under[t + l], 8, true));
        }
    }
}
/// Where each point lies in the picture, but for where that begins and how large its points are, and the least and most of it.
HOT void seem_flat_body(Drawn *d, const LookSide *s, float hi[2]) {
    const V3 *at = SPAN(d->at, 0, d->at.n);
    const V3 *const by[3] = {&s->right, &s->up, &s->way};
    F8 lo8[2] = {ALL8(FLT_MAX), ALL8(FLT_MAX)}, hi8[2] = {ALL8(-FLT_MAX), ALL8(-FLT_MAX)};
    for (size_t v = 0; v < d->at.n; v += LANES) {
        P8 p;
        const size_t many = d->at.n - v < LANES ? d->at.n - v : LANES;
        eight(at, v, d->at.n, &p);
        for (int k = 0; k < 3; k++) {
            F8 x = p.c[0] * by[k]->c[0] + p.c[1] * by[k]->c[1] + p.c[2] * by[k]->c[2];
            put(&x, SPAN(d->flat[k], v, many), 0, many);
            if (k == 2) continue;
            // Past the end there is nothing: the first of the eight again.
            for (size_t l = many; l < LANES; l++) x[l] = x[0];
            lo8[k] = LEAST8(lo8[k], x);
            hi8[k] = MOST8(hi8[k], x);
        }
    }
    for (int k = 0; k < 2; k++) for (int l = 0; l < LANES; l++) { d->lo[k] = leastf(d->lo[k], lo8[k][l]); hi[k] = mostf(hi[k], hi8[k][l]); }
}
TWICE(seem_fronts, (Drawn *d), (d))
TWICE(seem_behind, (Drawn *d, Ids met), (d, met))
TWICE(seem_flat, (Drawn *d, const LookSide *s, float hi[2]), (d, s, hi))
static Tri3 face_at(const Drawn *d, uint32_t t) { return tri_at(d->at, AT(d->w->tris, t)); }
/// The outside of a garment as one looks at it: of one sheet, at whose inner side one looks up a hem, one sees the back.
static bool outside(const Drawn *d, uint32_t t, uint32_t g) {
    if (t == NONE || AT(d->w->of, t) != g || AT(d->w->rim, t)) return false;
    Tri3 f = face_at(d, t);
    return dot(side_out(&f), d->way) < 0.f;
}
static float deep_of(const Drawn *d, size_t i) {
    const uint32_t g = d->under.p[i];
    if (!g) return 0.f;
    const float z = d->z.p[i], c = AT(d->sides, cloth_of(d, g) + i), b = AT(d->sides, back_of(d, g) + i), deep = c - z;
    // With the far side of the leg between them, as a shin before the toe of its own shoe, it is not through it; nor with that of the garment,
    // when one looks in at its hem.
    if (b > z && b < c) return 0.f;
    // Below nothing: through it by so little that it does not show, and yet no place where it shows of its own right.
    if (deep > THIN && deep < FAR * d->w->k) { Tri3 t = face_at(d, d->front.p[i]); return deep * mostf(fabsf(dot(unit(side_out(&t)), d->way)), 0.05f); }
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
            const uint32_t f = AT(d->front, j);
            const float z = d->z.p[j];
            const bool same = d->under.p[j] == g;
            if (same && (!deep || AT(d->deep, j) > 0.f)) { if (!AT(*done, j)) { done->p[j] = 1; PUSH(m, *todo, j); } continue; }
            o->round++;
            if (deep && same && d->deep.p[j] < 0.f) { o->met++; continue; }
            // Where it comes out the cloth behind it goes on beside it; past a hem it does not.
            if (outside(d, f, g) && (deep ? fabsf(z - AT(d->sides, cloth_of(d, g) + i)) < 0.015f * d->w->k : fabsf(z - d->z.p[i]) < 0.03f * d->w->k)) o->met++;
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
    for (int k = 0; k < 3; k++) SIZED(m, d.flat[k], at.n);
    seem_flat(&d, side, hi);
    float wide_ = mostf(hi[0] - d.lo[0], hi[1] - d.lo[1]), k_ = w->k;
    if (!(isfinite(wide_) && wide_ > 0.f)) { mem_close(m); return o; }
    d.px = mostf(POINT * leastf(k_, 1.f), wide_ / ACROSS);
    d.wide = place((double)((hi[0] - d.lo[0]) / d.px)) + 3;
    d.high = place((double)((hi[1] - d.lo[1]) / d.px)) + 3;
    size_t n = d.wide * d.high;
    float area = d.px;
    d.all = n + 3 * d.wide + 8;
    SIZED(m, d.z, d.all);
    FILL(d.z, FLT_MAX);
    SIZED(m, d.front, d.all);
    FILL(d.front, NONE);
    SIZED(m, d.sides, 2 * d.garments * d.all);
    FILL(d.sides, FLT_MAX);
    for (int k = 0; k < 2; k++) for (size_t v = 0; v < at.n; v++) d.flat[k].p[v] = (d.flat[k].p[v] - d.lo[k]) / d.px + 1.f;
    seem_fronts(&d);
    // ---- what is in front of the cloth that was over it
    ZEROES(m, d.under, d.all);
    ZEROES(m, d.deep, d.all);
    for (size_t i = 0; i < n; i++) if (d.front.p[i] != NONE) { d.under.p[i] = AT(w->under, d.front.p[i]); d.deep.p[i] = deep_of(&d, i); }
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
        if (!d.under.p[i] || done.p[i]) continue;
        isle_of(m, &d, i, d.under.p[i], false, &done, &todo, &a);
        if (a.met * 2 > a.round) for (size_t k = 0; k < a.all.n; k++) island.p[a.all.p[k]] = 1;
    }
    FILL(done, 0);
    Bvhs trees = {0};
    ZEROES(m, trees, d.garments);
    Ids faces = {0};
    for (size_t i = 0; i < n; i++) {
        if (d.front.p[i] == NONE) continue;
        if (d.deep.p[i] <= 0.f) { legal.p[i] = d.deep.p[i] == 0.f && !island.p[i]; continue; }
        if (done.p[i]) continue;
        // A patch, by what garment it came through.
        uint32_t g = d.under.p[i];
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
            PUSH(m, faces, d.front.p[j]);
        }
        qsort(faces.p, faces.n, sizeof *faces.p, by_id_);
        // An ankle that one sees by looking up a hem has its cloth over it all the same.
        Bvh *tree = &AT(trees, g - 1);
        if (!tree->nodes.n) { Tris own = {0}; for (size_t q = 0; q < w->tris.n; q++) if (w->of.p[q] == g) PUSH(m, own, w->tris.p[q]); *tree = tree_of(m, at, own, 1); }
        LookPatch p = {.garment = g, .deep = depth, .area = (float)a.all.n * area * area, .worst = d.front.p[worst]};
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
    for (size_t i = 0; i < n; i++) if (legal.p[i]) AT(many, d.front.p[i])++;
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
