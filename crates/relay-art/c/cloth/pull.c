// What holds a cloth together, eight at a time: its threads' lengths and how it bends (XPBD: Macklin and others 2016, "Small Steps" 2019; the bend of
// Bergou and others 2006). All of a step's turns happen here, on places in single precision about the cloth's own middle.
#include <stdlib.h>
#include <string.h>
#include "base/sort.h"
#include "cloth/cloth.h"
#include "tex/eight.h"

/// Eights as they lie in a list: a list's room begins at sixteen, not at thirty-two.
typedef float L8 __attribute__((vector_size(32), aligned(4)));
/// Points from `n` on are nobody's, LANES of them for each part: they fill the last eight of a group, held fast.
typedef struct { uint32_t v[2][LANES]; L8 rest, a; } Tie8;
/// `set`: how bent it lies when nothing bends it.
typedef struct { uint32_t v[4][LANES]; L8 w[4], a, s, most, set; } Bend8;
typedef struct { float c[4]; } P4;                                          // x y z, and one over its mass
LIST(Tie8, Tie8s);
LIST(Bend8, Bend8s);
LIST(P4, P4s);
/// Some of the eights, which one thread turns. Those of one round share no point with each other, nor with any that would have gone before them and do
/// not: so the rounds one after another, in whatever order the parts of each, come to the same bits as all eights one after another.
typedef struct { size_t ties[2], bends[2]; } PullPart;
LIST(PullPart, PullParts);
enum { ROUNDS = 3, SLABS = 6, IN_SLAB = 3000, SPARES = (SLABS * 2 + 2) * LANES };
struct ClothPull { Tie8s ties; Bend8s bends; P4s x, was, v, down, home; const D3 *homes; PullParts parts[ROUNDS]; size_t n, turns; unsigned threads; float dt, slow, most; bool creased, set; };

/// Each thing's group, of which no two touch one point; what finds none within 64 goes alone, and so does what has one point twice.
enum { ALONE = 64 };
static void grouped(Mem *m, const uint32_t *v, size_t n, size_t stride, size_t points, size_t cloth, Ids *order, size_t count[ALONE + 2]) {
    LIST(uint64_t, Masks);
    Masks used = {0};
    Flags group = {0};
    SIZED(m, used, cloth);
    memset(used.p, 0, cloth * sizeof *used.p);
    SIZED(m, group, n);
    memset(count, 0, (ALONE + 2) * sizeof *count);
    for (size_t i = 0; i < n; i++) {
        const uint32_t *p = v + i * stride;
        uint64_t taken = 0;
        bool twice = false;
        for (size_t k = 0; k < points; k++) { taken |= AT(used, p[k]); for (size_t j = 0; j < k; j++) twice |= p[j] == p[k]; }
        const int g = twice || !~taken ? ALONE : __builtin_ctzll(~taken);
        if (g < ALONE) for (size_t k = 0; k < points; k++) AT(used, p[k]) |= (uint64_t)1 << g;
        AT(group, i) = (uint8_t)g;
        count[g + 1]++;
    }
    for (int g = 1; g < ALONE + 2; g++) count[g] += count[g - 1];
    size_t at[ALONE + 2];
    memcpy(at, count, sizeof at);
    SIZED(m, *order, n);
    for (size_t i = 0; i < n; i++) AT(*order, at[AT(group, i)]++) = (uint32_t)i;
}

/// Which slab across the cloth's longest way each point lies in, `at[1]` of slabs half a slab further on: what is left between two of the first lies within one of the second.
typedef struct { Flags at[2]; size_t many; } Slabs;
static Slabs slabs_of(Mem *m, const ClothBody *b) {
    Slabs o = {.many = b->n / IN_SLAB < SLABS ? b->n / IN_SLAB : SLABS};
    if (o.many < 2) { o.many = 0; return o; }
    D3 lo = b->at[0], hi = lo;
    for (size_t i = 0; i < b->n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], b->at[i].c[k]); hi.c[k] = most(hi.c[k], b->at[i].c[k]); }
    int way = 0;
    for (int k = 1; k < 3; k++) if (hi.c[k] - lo.c[k] > hi.c[way] - lo.c[way]) way = k;
    Keyeds by = {0}, spare = {0};
    SIZED(m, by, b->n);
    for (size_t i = 0; i < b->n; i++) AT(by, i) = (Keyed){(uint64_t)within((b->at[i].c[way] - lo.c[way]) / most(hi.c[way] - lo.c[way], 1e-30) * 4e9, 0., 4e9), (uint32_t)i};
    sort_keyed(m, &by, &spare, 1);
    for (int k = 0; k < 2; k++) {
        SIZED(m, o.at[k], b->n);
        for (size_t i = 0; i < b->n; i++) AT(o.at[k], AT(by, i).v) = (uint8_t)((i * 2 * o.many / b->n + (size_t)k) / 2);
    }
    return o;
}
/// The part each thing goes in, 0 to `many` - 1 for the first round and so on, and `many` * 2 + 1 for what is alone; `after`: which points something left for a later round has had.
static uint8_t part_of(const Slabs *s, Flags after[2], const uint32_t *p, size_t points, bool alone) {
    for (size_t round = 0; round < 2 && s->many; round++) {
        const uint8_t at = AT(s->at[round], p[0]);
        bool own = !alone;
        for (size_t k = 0; k < points; k++) own &= AT(s->at[round], p[k]) == at && !AT(after[round], p[k]);
        if (own) return (uint8_t)(round * s->many + at);
        for (size_t k = 0; k < points; k++) AT(after[round], p[k]) = true;
    }
    return (uint8_t)(s->many * 2 + 1);
}
static void bends_set(Mem *m, ClothPull *o, const ClothBody *b);
ClothPull *cloth_pull_new(Mem *m, const ClothBody *b, Reals w, D3s pull, double gravity, double dt, size_t turns, unsigned threads) {
    size_t cap = 0, count[ALONE + 2];
    ClothPull *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (ClothPull){.n = b->n, .turns = turns, .threads = threads, .dt = (float)dt};
    Mem own;
    mem_open(&own);
    Ids order = {0};
    SIZED(m, o->x, b->n + SPARES);
    for (size_t i = 0; i < o->x.n; i++) AT(o->x, i) = (P4){{0.f, 0.f, 0.f, i < b->n ? (float)AT(w, i) : 0.f}};
    const Slabs slabs = threads > 1 ? slabs_of(&own, b) : (Slabs){0};
    Flags after[2] = {{0}, {0}}, in = {0};
    for (int k = 0; k < 2; k++) { SIZED(&own, after[k], b->n); FILL(after[k], false); }
    const size_t all = slabs.many * 2 + 2;
    PullParts parts = {0};
    SIZED(&own, parts, all);
    FILL(parts, ((PullPart){{0, 0}, {0, 0}}));
    #define FILLED(eights, T, own_, points, set) do { \
        SIZED(&own, in, order.n); \
        for (size_t g = 0; g <= ALONE; g++) for (size_t i = count[g]; i < count[g + 1]; i++) AT(in, i) = part_of(&slabs, after, (const uint32_t *)(const void *)&own_[AT(order, i)], points, g == ALONE); \
        for (size_t part = 0; part < all; part++) { \
            AT(parts, part).eights[0] = o->eights.n; \
            for (size_t g = 0; g <= ALONE; g++) for (size_t i = count[g]; i < count[g + 1]; ) { \
                T t = {0}; \
                size_t l = 0; \
                t.a = ALL8(1.f); \
                for (size_t q_ = 0; q_ < LANES; q_++) for (int k = 0; k < points; k++) t.v[k][q_] = (uint32_t)(b->n + part * LANES + q_); \
                for (; l < (g == ALONE ? 1 : LANES) && i < count[g + 1]; i++) if (AT(in, i) == part) { const size_t e = AT(order, i); set l++; } \
                if (l) PUSH(m, o->eights, t); \
            } \
            AT(parts, part).eights[1] = o->eights.n; \
        } } while (0)
    if (b->n_ties) {
        grouped(&own, b->ties->v, b->n_ties, sizeof(Tie) / 4, 2, b->n, &order, count);
        FILLED(ties, Tie8, b->ties, 2, { const Tie *q = &b->ties[e]; t.v[0][l] = q->v[0]; t.v[1][l] = q->v[1]; t.rest[l] = (float)q->rest; t.a[l] = (float)(1. / (q->k * dt * dt)); });
    }
    if (b->n_bends) {
        grouped(&own, b->bends->v, b->n_bends, sizeof(Bend) / 4, 4, b->n, &order, count);
        FILLED(bends, Bend8, b->bends, 4, {
            const Bend *q = &b->bends[e];
            double s = 0.;
            for (int k = 0; k < 4; k++) { t.v[k][l] = q->v[k]; t.w[k][l] = (float)q->w[k]; s += q->w[k] * q->w[k] * AT(w, q->v[k]); }
            t.a[l] = (float)(1. / (q->k * dt * dt)); t.s[l] = (float)s;
            t.most[l] = (float)(q->crease * q->k * dt * dt);
            o->creased |= q->crease > 0.; });
    }
    #undef FILLED
    for (size_t part = 0; part < all; part++) {
        const PullPart *q = &AT(parts, part);
        if (q->ties[0] < q->ties[1] || q->bends[0] < q->bends[1]) PUSH(m, o->parts[part + 1 == all ? 2 : part >= slabs.many], *q);
    }
    if (b->n_set) bends_set(&own, o, b);
    mem_close(&own);
    SIZED(m, o->was, o->x.n);
    SIZED(m, o->v, o->x.n);
    SIZED(m, o->down, o->x.n);
    for (size_t i = 0; i < b->n; i++) if (AT(w, i) > 0.) for (int k = 0; k < 3; k++) AT(o->down, i).c[k] = (float)(i < pull.n ? AT(pull, i).c[k] * gravity * dt : k == 2 ? -gravity * dt : 0.);
    if (b->n_hold) {
        o->homes = b->home;
        SIZED(m, o->home, b->n);
        for (size_t i = 0; i < b->n; i++) { const double k = b->hold[i] * dt * dt * AT(w, i); AT(o->home, i) = (P4){{0.f, 0.f, 0.f, (float)(k / (1. + k))}}; }
    }
    return o;
}

HOT void take8(const P4 *x, const uint32_t *v, F8 out[4]) {
    F8 r[4];
    for (int k = 0; k < 4; k++) { memcpy(&r[k], x[v[k]].c, 16); memcpy((char *)&r[k] + 16, x[v[k + 4]].c, 16); }
    const F8 a = __builtin_shufflevector(r[0], r[1], 0, 8, 1, 9, 4, 12, 5, 13), b = __builtin_shufflevector(r[2], r[3], 0, 8, 1, 9, 4, 12, 5, 13);
    const F8 c = __builtin_shufflevector(r[0], r[1], 2, 10, 3, 11, 6, 14, 7, 15), d = __builtin_shufflevector(r[2], r[3], 2, 10, 3, 11, 6, 14, 7, 15);
    out[0] = __builtin_shufflevector(a, b, 0, 1, 8, 9, 4, 5, 12, 13); out[1] = __builtin_shufflevector(a, b, 2, 3, 10, 11, 6, 7, 14, 15);
    out[2] = __builtin_shufflevector(c, d, 0, 1, 8, 9, 4, 5, 12, 13); out[3] = __builtin_shufflevector(c, d, 2, 3, 10, 11, 6, 7, 14, 15);
}
HOT void give8(P4 *x, const uint32_t *v, const F8 in[4]) {
    const F8 a = __builtin_shufflevector(in[0], in[1], 0, 8, 1, 9, 4, 12, 5, 13), b = __builtin_shufflevector(in[2], in[3], 0, 8, 1, 9, 4, 12, 5, 13);
    const F8 c = __builtin_shufflevector(in[0], in[1], 2, 10, 3, 11, 6, 14, 7, 15), d = __builtin_shufflevector(in[2], in[3], 2, 10, 3, 11, 6, 14, 7, 15);
    const F8 r[4] = {__builtin_shufflevector(a, b, 0, 1, 8, 9, 4, 5, 12, 13), __builtin_shufflevector(a, b, 2, 3, 10, 11, 6, 7, 14, 15),
        __builtin_shufflevector(c, d, 0, 1, 8, 9, 4, 5, 12, 13), __builtin_shufflevector(c, d, 2, 3, 10, 11, 6, 7, 14, 15)};
    for (int k = 0; k < 4; k++) { memcpy(x[v[k]].c, &r[k], 16); memcpy(x[v[k + 4]].c, (const char *)&r[k] + 16, 16); }
}
HOT void bent_of(const Bend8 *t, const F8 p[4][4], F8 by[3]) { for (int c = 0; c < 3; c++) by[c] = p[0][c] * t->w[0] + p[1][c] * t->w[1] + p[2][c] * t->w[2] + p[3][c] * t->w[3]; }
/// The roots of eight.
HOT void root8(const F8 *x, F8 *out) { for (int l = 0; l < LANES; l++) (*out)[l] = __builtin_sqrtf((*x)[l]); }

/// The way out of the cloth at a bend: across its edge, and across the line between the two corners beside it. None where it is folded flat.
HOT void bend_out(const F8 p[4][4], F8 n[3]) {
    F8 e[3], f[3], l = ALL8(0.f);
    for (int c = 0; c < 3; c++) { e[c] = p[1][c] - p[0][c]; f[c] = p[3][c] - p[2][c]; }
    for (int c = 0; c < 3; c++) n[c] = e[(c + 1) % 3] * f[(c + 2) % 3] - e[(c + 2) % 3] * f[(c + 1) % 3];
    const F8 l2 = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
    root8(&l2, &l);
    for (int c = 0; c < 3; c++) n[c] = PICK(l > 1e-12f, n[c] / PICK(l > 1e-12f, l, ALL8(1.f)), ALL8(0.f));
}
/// How bent each bend is where the cloth was laid, and the share of that it keeps.
static void bends_set(Mem *m, ClothPull *o, const ClothBody *b) {
    P4s laid = {0};
    SIZED(m, laid, b->n + SPARES);
    for (size_t i = 0; i < laid.n; i++) AT(laid, i) = (P4){{0.f, 0.f, 0.f, 0.f}};
    for (size_t i = 0; i < b->n; i++) for (int k = 0; k < 3; k++) AT(laid, i).c[k] = (float)(b->laid[i].c[k] - b->laid[0].c[k]);
    for (size_t i = 0; i < o->bends.n; i++) {
        Bend8 *t = &AT(o->bends, i);
        F8 p[4][4], n[3], h[3];
        for (int k = 0; k < 4; k++) take8(laid.p, t->v[k], p[k]);
        bend_out(p, n);
        bent_of(t, p, h);
        const F8 s = h[0] * n[0] + h[1] * n[1] + h[2] * n[2];
        for (int l = 0; l < LANES; l++) t->set[l] = t->v[0][l] < b->n ? s[l] * (float)((b->set[t->v[0][l]] + b->set[t->v[1][l]]) / 2.) : 0.f;
    }
    o->set = true;
}
typedef float F4 __attribute__((vector_size(16)));
// Every place in `v` was looked at when the eights were made (cloth.c, `sound`).
/// Points on their way, and drawn back to where they were laid; `went`: how fast the turn before had them go comes first.
HOT void cloth_turn_goes_body(const ClothPull *o, size_t from, size_t to, bool went, bool goes) {
    P4 *x = o->x.p, *was = o->was.p, *v = o->v.p;
    const float dt = o->dt, over_dt = 1.f / dt, most_ = o->most;
    for (size_t i = from; i < to && went; i++) for (int k = 0; k < 3; k++) v[i].c[k] = (x[i].c[k] - was[i].c[k]) * over_dt;
    if (!goes) return;
    for (size_t i = from; i < to; i++) {
        F4 at, m, d;
        memcpy(&at, x[i].c, 16); memcpy(&m, v[i].c, 16); memcpy(&d, o->down.p[i].c, 16);
        memcpy(was[i].c, &at, 16);
        m = (m + d) * o->slow;
        m[3] = 0.f;
        const F4 q = m * m;
        const float l2 = q[0] + q[1] + q[2];
        if (l2 > most_ * most_) m *= most_ / __builtin_sqrtf(l2);
        at += m * dt;
        memcpy(x[i].c, &at, 16);
    }
    // Drawn back to where it was laid.
    for (size_t i = from; i < to && o->home.n; i++) {
        F4 at, h;
        memcpy(&at, x[i].c, 16); memcpy(&h, o->home.p[i].c, 16);
        const float by = h[3];
        h[3] = at[3];
        at += (h - at) * by;
        memcpy(x[i].c, &at, 16);
    }
}
HOT void cloth_turn_part_body(const ClothPull *o, const PullPart *part) {
    P4 *x = o->x.p;
    for (size_t i = part->ties[0]; i < part->ties[1]; i++) {
        const Tie8 *t = &o->ties.p[i];
        F8 a[4], b[4], l = ALL8(0.f);
        take8(x, t->v[0], a);
        take8(x, t->v[1], b);
        const F8 dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2], s = a[3] + b[3], d2 = dx * dx + dy * dy + dz * dz;
        root8(&d2, &l);
        const I8 is = (s > 0.f) & (l > 1e-9f);
        const F8 k = PICK(is, (t->rest - l) / ((s + t->a) * l), ALL8(0.f)), ka = k * a[3], kb = k * b[3];
        a[0] += dx * ka; a[1] += dy * ka; a[2] += dz * ka;
        b[0] -= dx * kb; b[1] -= dy * kb; b[2] -= dz * kb;
        give8(x, t->v[0], a);
        give8(x, t->v[1], b);
    }
    for (size_t i = part->bends[0]; i < part->bends[1]; i++) {
        const Bend8 *t = &o->bends.p[i];
        F8 p[4][4], by[3];
        for (int k = 0; k < 4; k++) take8(x, t->v[k], p[k]);
        const F8 over = PICK(t->s > 0.f, -1.f / (t->s + t->a), ALL8(0.f));
        bent_of(t, p, by);
        if (o->set) {
            F8 n[3];
            bend_out(p, n);
            for (int c = 0; c < 3; c++) by[c] -= n[c] * t->set;
        }
        for (int c = 0; c < 3; c++) by[c] *= over;
        if (o->creased) {
            F8 l = ALL8(0.f);
            const F8 l2 = by[0] * by[0] + by[1] * by[1] + by[2] * by[2];
            root8(&l2, &l);
            const F8 less = PICK((t->most > 0.f) & (l > t->most), t->most / l, ALL8(1.f));
            for (int c = 0; c < 3; c++) by[c] *= less;
        }
        for (int k = 0; k < 4; k++) {
            const F8 w = t->w[k] * p[k][3];
            for (int c = 0; c < 3; c++) p[k][c] += by[c] * w;
            give8(x, t->v[k], p[k]);
        }
    }
}
TWICE(cloth_turn_goes, (const ClothPull *o, size_t from, size_t to, bool went, bool goes), (o, from, to, went, goes))
TWICE(cloth_turn_part, (const ClothPull *o, const PullPart *part), (o, part))

/// One call's points as they are handed in and back: what is there one by one is done where its points are.
typedef struct { ClothPull *o; D3s x, v; D3 mid; size_t turn; const PullParts *parts; } Pulling;
static void parts_in(void *of, size_t from, size_t to) { const Pulling *p = of; for (size_t i = from; i < to; i++) cloth_turn_part(p->o, &AT(*p->parts, i)); }
static void goes_in(void *of, size_t from, size_t to) {
    const Pulling *p = of;
    ClothPull *o = p->o;
    if (!p->turn) for (size_t i = from; i < to; i++) {
        for (int k = 0; k < 3; k++) { AT(o->x, i).c[k] = (float)(AT(p->x, i).c[k] - p->mid.c[k]); AT(o->v, i).c[k] = (float)AT(p->v, i).c[k]; }
        if (o->home.n) for (int k = 0; k < 3; k++) AT(o->home, i).c[k] = (float)(o->homes[i].c[k] - p->mid.c[k]);
    }
    cloth_turn_goes(o, from, to, p->turn > 0, p->turn < o->turns);
    // What is held stays to the last bit where it was.
    if (p->turn == o->turns) for (size_t i = from; i < to; i++) if (AT(o->x, i).c[3] > 0.f) for (int k = 0; k < 3; k++) AT(p->x, i).c[k] = (double)AT(o->x, i).c[k] + p->mid.c[k];
}
void cloth_pulled(ClothPull *o, D3s x, D3s v, double slow, double fastest) {
    D3 mid = d3(0., 0., 0.);
    for (size_t i = 0; i < x.n; i++) mid = dadd(mid, AT(x, i));
    mid = dmul(mid, 1. / (double)x.n);
    o->slow = (float)slow;
    o->most = (float)fastest;
    Pulling p = {.o = o, .x = x, .v = v, .mid = mid};
    for (; p.turn <= o->turns; p.turn++) {
        share(x.n, 4096, o->parts[0].n ? o->threads : 1, goes_in, &p);
        for (int round = 0; round < ROUNDS && p.turn < o->turns; round++) { p.parts = &o->parts[round]; share(p.parts->n, 1, o->threads, parts_in, &p); }
    }
}
