// Many places against the few leaves near all of them (close.h).
//
// The same bits as one search of the tree for each place: a search finds the least of all triangles' distances that it comes to, and it comes to every
// leaf whose box is no farther than that. So the least of all is what it answers when the box of a leaf that has it is no farther off than it; that
// is asked of each (`sure`). By rounding a triangle can be a hair nearer than its own box; whether a search comes to it then hangs on
// what it found before, and the place is `odd`.
#include <float.h>
#include "base/eight.h"
#include "mesh/close.h"

void close_leaf(CloseLeaf *to, const Tri3 *tris, uint32_t many, V3 lo, V3 hi) {
    memset(to, 0, sizeof *to);
    to->many = many;
    for (int k = 0; k < 3; k++) { to->lo[k] = lo.c[k]; to->hi[k] = hi.c[k]; }
    for (uint32_t t = 0; t < many; t++) {
        const V3 *p = tris[t].p, ab = sub(p[1], p[0]), ac = sub(p[2], p[0]);
        for (int k = 0; k < 3; k++) { SPOT(to->a, t)[k] = p[0].c[k]; SPOT(to->b, t)[k] = p[1].c[k]; SPOT(to->c, t)[k] = p[2].c[k]; SPOT(to->ab, t)[k] = ab.c[k]; SPOT(to->ac, t)[k] = ac.c[k]; }
    }
}
void close_of(Mem *mem, const Bvh *b, CloseLeafs *leaves, Ids *leaf) {
    size_t n = 0;
    SIZED(mem, *leaf, b->nodes.n);
    // A leaf as deep as a tree may go has more than four: it is several here, one after another, each with the whole box.
    for (size_t i = 0; i < b->nodes.n; i++) { leaf->p[i] = (uint32_t)n; n += (b->nodes.p[i].count + 3) / 4; }
    SIZED(mem, *leaves, n);
    for (size_t i = 0; i < b->nodes.n; i++) {
        const BvhNode *x = &b->nodes.p[i];
        for (uint32_t k = 0; k < x->count; k += 4) {
            Tri3 t[4];
            uint32_t many = x->count - k < 4 ? x->count - k : 4;
            for (uint32_t l = 0; l < many; l++) SPOT(t, l) = AT(b->tris, AT(b->order, x->first + k + l));
            close_leaf(&AT(*leaves, leaf->p[i] + k / 4), t, many, x->lo, x->hi);
        }
    }
}
/// How far two boxes are from each other, squared.
static inline float apart2(V3 alo, V3 ahi, V3 blo, V3 bhi) {
    float s = 0.f;
    for (int k = 0; k < 3; k++) { float g = mostf(mostf(alo.c[k] - bhi.c[k], blo.c[k] - ahi.c[k]), 0.f); s += g * g; }
    return s;
}
void close_find(Mem *mem, const Bvh *b, const Ids *leaf, V3 lo, V3 hi, float far, Ids *near) {
    uint32_t stack[128];
    size_t n = 1;
    near->n = 0;
    if (!b->tris.n) return;
    // A hair more, for what the numbers round to.
    float far2 = far * far * 1.00001f;
    stack[0] = 0;
    while (n) {
        n--;
        uint32_t i = SPOT(stack, n);
        const BvhNode *x = &AT(b->nodes, i);
        if (apart2(lo, hi, x->lo, x->hi) > far2) continue;
        if (x->count) { for (uint32_t k = 0; k * 4 < x->count; k++) PUSH(mem, *near, AT(*leaf, i) + k); continue; }
        SPOT(stack, n) = x->right; n++;
        SPOT(stack, n) = x->first; n++;
    }
}

#define ANY(m) ({ U8 m_ = (U8)(m); uint64_t w_[4]; memcpy(w_, &m_, sizeof w_); (w_[0] | w_[1] | w_[2] | w_[3]) != 0; })
#define DOT8(a, b) ((a)[0] * (b)[0] + (a)[1] * (b)[1] + (a)[2] * (b)[2])

/// How far eight places are from one triangle, squared: `nearest_on` with every way out of it worked out, the first that holds taken.
HOT void tri_on(const P8 *p, const CloseLeaf *l, uint32_t t, F8 *out) {
    const F8 none = {0}, one = ALL8(1.f);
    F8 ap[3], bp[3], cp[3], ab[3], ac[3];
    for (int k = 0; k < 3; k++) { ab[k] = ALL8(l->ab[t][k]); ac[k] = ALL8(l->ac[t][k]); ap[k] = p->c[k] - l->a[t][k]; bp[k] = p->c[k] - l->b[t][k]; cp[k] = p->c[k] - l->c[t][k]; }
    F8 d1 = DOT8(ab, ap), d2 = DOT8(ac, ap), d3_ = DOT8(ab, bp), d4 = DOT8(ac, bp), d5 = DOT8(ab, cp), d6 = DOT8(ac, cp);
    F8 vc = d1 * d4 - d3_ * d2, vb = d5 * d2 - d1 * d6, va = d3_ * d6 - d5 * d4;
    U8 at_a = (U8)((d1 <= none) & (d2 <= none)), left = ~at_a;
    U8 at_b = (U8)((d3_ >= none) & (d4 <= d3_)) & left; left &= ~at_b;
    U8 on_ab = (U8)((vc <= none) & (d1 >= none) & (d3_ <= none)) & left; left &= ~on_ab;
    U8 at_c = (U8)((d6 >= none) & (d5 <= d6)) & left; left &= ~at_c;
    U8 on_ac = (U8)((vb <= none) & (d2 >= none) & (d6 <= none)) & left; left &= ~on_ac;
    U8 on_bc = (U8)((va <= none) & (d4 - d3_ >= none) & (d5 - d6 >= none)) & left; left &= ~on_bc;
    // One division for all: of one along a side, or of 1 by the three shares together.
    F8 by = PICK(left, one, PICK(on_ab, d1, PICK(on_ac, d2, d4 - d3_)));
    F8 of = PICK(left, va + vb + vc, PICK(on_ab, d1 - d3_, PICK(on_ac, d2 - d6, (d4 - d3_) + (d5 - d6))));
    F8 q = by / of, s = {0};
    F8 v = PICK(left, vb * q, (F8)((U8)q & (on_ab | on_bc))), w = PICK(left, vc * q, (F8)((U8)q & on_ac));
    U8 from_b = at_b | on_bc;
    for (int k = 0; k < 3; k++) {
        F8 from = PICK(from_b, ALL8(l->b[t][k]), PICK(at_c, ALL8(l->c[t][k]), ALL8(l->a[t][k])));
        F8 way = PICK(on_bc, ALL8(l->c[t][k]) - l->b[t][k], ab[k]);
        F8 d = (from + (way * v + ac[k] * w)) - p->c[k];
        s = k ? s + d * d : d * d;
    }
    *out = s;
}
/// The same as human/stand.c has it.
HOT void tri_off(const P8 *p, const CloseLeaf *l, uint32_t t, F8 *out) {
    const F8 none = {0}, one = ALL8(1.f);
    F8 ap[3], bp[3], cp[3], ab[3], ac[3];
    for (int k = 0; k < 3; k++) { ab[k] = ALL8(l->ab[t][k]); ac[k] = ALL8(l->ac[t][k]); ap[k] = p->c[k] - l->a[t][k]; bp[k] = p->c[k] - l->b[t][k]; cp[k] = p->c[k] - l->c[t][k]; }
    F8 d1 = DOT8(ab, ap), d2 = DOT8(ac, ap), d3_ = DOT8(ab, bp), d4 = DOT8(ac, bp), d5 = DOT8(ab, cp), d6 = DOT8(ac, cp);
    F8 vc = d1 * d4 - d3_ * d2, vb = d5 * d2 - d1 * d6, va = d3_ * d6 - d5 * d4, all = va + vb + vc;
    U8 at_a = (U8)((d1 <= none) & (d2 <= none)), left = ~at_a;
    U8 at_b = (U8)((d3_ >= none) & (d4 <= d3_)) & left; left &= ~at_b;
    U8 on_ab = (U8)((vc <= none) & (d1 >= none) & (d3_ <= none)) & left; left &= ~on_ab;
    U8 at_c = (U8)((d6 >= none) & (d5 <= d6)) & left; left &= ~at_c;
    U8 on_ac = (U8)((vb <= none) & (d2 >= none) & (d6 <= none)) & left; left &= ~on_ac;
    U8 on_bc = (U8)((va <= none) & (d4 - d3_ >= none) & (d5 - d6 >= none)) & left; left &= ~on_bc;
    left &= ~(U8)(all <= none);
    F8 of = PICK(left, all, PICK(on_ab, d1 - d3_, PICK(on_ac, d2 - d6, PICK(on_bc, (d4 - d3_) + (d5 - d6), one))));
    F8 v = PICK(left, vb, (F8)(((U8)d1 & on_ab) | ((U8)one & at_b))), w = PICK(left, vc, PICK(on_ac, d2, PICK(on_bc, d4 - d3_, (F8)((U8)one & at_c)))), s = {0};
    v = v / of;
    w = w / of;
    v = PICK(on_bc, one - w, v);
    for (int k = 0; k < 3; k++) { F8 d = ap[k] - (ab[k] * v + ac[k] * w); s = k ? s + d * d : d * d; }
    *out = s;
}

/// The boxes of the leaves in `near`, eight by eight: six numbers of each. `large` grows to the largest there is.
static const float *boxes_of(Mem *mem, CloseLeafs leaves, const Ids *near, Floats *box, float *large) {
    size_t eights = (near->n + LANES - 1) / LANES;
    SIZED(mem, *box, eights * 6 * LANES);
    float *b = SPAN(*box, 0, eights * 6 * LANES);
    for (size_t i = 0; i < eights * LANES; i++) for (int k = 0; k < 3; k++) {
        // What an eight has too little of is nowhere near.
        const CloseLeaf *l = i < near->n ? &AT(leaves, near->p[i]) : NULL;
        b[(i / LANES * 6 + (size_t)k) * LANES + i % LANES] = l ? l->lo[k] : FLT_MAX;
        b[(i / LANES * 6 + 3 + (size_t)k) * LANES + i % LANES] = l ? l->hi[k] : FLT_MAX;
        if (l) *large = mostf(*large, mostf(-l->lo[k], l->hi[k]));
    }
    return b;
}
/// One leaf looked at for eight places. `lim`: past it nothing is worth a look.
HOT bool leaf_look(const P8 *p, const CloseLeaf *l, CloseHow how, float hair, F8 *all, F8 *sure, F8 *lim) {
    F8 g = {0};
    for (int k = 0; k < 3; k++) {
        F8 a = p->c[k] - l->hi[k], b = l->lo[k] - p->c[k], c = PICK(a > b, a, b);
        c = PICK(c > 0.f, c, ALL8(0.f));
        g = k ? g + c * c : c * c;
    }
    if (!ANY(g <= *lim)) return false;
    F8 was = *all;
    for (uint32_t t = 0; t < l->many && t < 4; t++) {
        F8 d;
        if (how == CLOSE_ON) tri_on(p, l, t, &d); else tri_off(p, l, t, &d);
        *all = PICK(d < *all, d, *all);
        *sure = PICK((g <= d) & (d < *sure), d, *sure);
    }
    U8 nearer = (U8)(*all < was);
    if (!ANY(nearer)) return false;
    F8 more = *all * 1.00001f + hair;
    *lim = PICK(more < *lim, more, *lim);
    return true;
}
HOT void close_lattice_run_body(CloseLeafs leaves, const Ids *near, const float *box, CloseAt at, float far, float hair, CloseHow how, float *out, uint8_t *odd, bool *any) {
    size_t eights = (near->n + LANES - 1) / LANES;
    uint32_t last = 0;
    *any = false;
    // Two by two by two; at an odd end the last once more.
    for (size_t z = 0; z < at.nz; z += 2) for (size_t y = 0; y < at.ny; y += 2) for (size_t x = 0; x < at.nx; x += 2) {
        size_t x1 = x + 1 < at.nx ? x + 1 : x, y1 = y + 1 < at.ny ? y + 1 : y, z1 = z + 1 < at.nz ? z + 1 : z;
        const float X = at.x[x], X1 = at.x[x1], Y = at.y[y], Y1 = at.y[y1], Z = at.z[z], Z1 = at.z[z1];
        const P8 p = {{{X, X1, X, X1, X, X1, X, X1}, {Y, Y, Y1, Y1, Y, Y, Y1, Y1}, {Z, Z, Z, Z, Z1, Z1, Z1, Z1}}};
        const float lo[3] = {leastf(X, X1), leastf(Y, Y1), leastf(Z, Z1)}, hi[3] = {mostf(X, X1), mostf(Y, Y1), mostf(Z, Z1)};
        F8 all = ALL8(FLT_MAX), sure = all, lim = ALL8(far * far * 1.00001f + hair);
        float most_ = lim[0];
        // First the one that was nearest to the places beside these.
        if (last < near->n && leaf_look(&p, &AT(leaves, near->p[last]), how, hair, &all, &sure, &lim)) { most_ = lim[0]; for (int l = 1; l < LANES; l++) most_ = lim[l] > most_ ? lim[l] : most_; }
        const uint32_t first = last;
        for (size_t e = 0; e < eights; e++) {
            const float *b = box + e * 6 * LANES;
            F8 g = {0};
            for (int k = 0; k < 3; k++) {
                F8 l, h;
                load8(b + k * LANES, &l);
                load8(b + (3 + k) * LANES, &h);
                F8 u = l - hi[k], v = lo[k] - h, c = PICK(u > v, u, v);
                c = PICK(c > 0.f, c, ALL8(0.f));
                g = k ? g + c * c : c * c;
            }
            U8 in = (U8)(g <= most_);
            if (!ANY(in)) continue;
            for (uint32_t l = 0; l < LANES; l++) {
                uint32_t i = (uint32_t)e * LANES + l;
                if (!in[l] || i == first || i >= near->n || g[l] > most_) continue;
                if (!leaf_look(&p, &AT(leaves, near->p[i]), how, hair, &all, &sure, &lim)) continue;
                last = i;
                most_ = lim[0];
                for (int k = 1; k < LANES; k++) most_ = lim[k] > most_ ? lim[k] : most_;
            }
        }
        const size_t to[8] = {(z * at.ny + y) * at.nx + x, (z * at.ny + y) * at.nx + x1, (z * at.ny + y1) * at.nx + x, (z * at.ny + y1) * at.nx + x1,
            (z1 * at.ny + y) * at.nx + x, (z1 * at.ny + y) * at.nx + x1, (z1 * at.ny + y1) * at.nx + x, (z1 * at.ny + y1) * at.nx + x1};
        for (int l = 0; l < LANES; l++) { out[to[l]] = all[l]; bool o = all[l] < sure[l]; odd[to[l]] = o; *any |= o; }
    }
}
TWICE(close_lattice_run, (CloseLeafs leaves, const Ids *near, const float *box, CloseAt at, float far, float hair, CloseHow how, float *out, uint8_t *odd, bool *any), (leaves, near, box, at, far, hair, how, out, odd, any))

bool close_lattice(Mem *mem, CloseLeafs leaves, CloseAt at, float far, CloseHow how, CloseRoom *r) {
    const size_t MOST = 10000;
    if (at.nx > MOST || at.ny > MOST || at.nz > MOST) give_up("a lattice too large to be asked at once");
    size_t n = at.nx * at.ny * at.nz;
    SIZED(mem, r->out, n);
    SIZED(mem, r->odd, n);
    if (!n) return false;
    // What a sum can be off by where the numbers are as large as these: a triangle is found nearer than its box by that much at most.
    float large = 0.f;
    const float ends[6] = {at.x[0], at.x[at.nx - 1], at.y[0], at.y[at.ny - 1], at.z[0], at.z[at.nz - 1]};
    for (int k = 0; k < 6; k++) large = mostf(large, fabsf(ends[k]));
    const float *box = boxes_of(mem, leaves, &r->near, &r->box, &large);
    float e = (large + far) * 1e-6f, hair = 2.f * far * e + e * e;
    bool any = false;
    close_lattice_run(leaves, &r->near, box, at, far, hair, how, r->out.p, r->odd.p, &any);
    return any;
}
