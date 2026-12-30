// A thing of cubes. Every thing of a game has cubes of one size, or twice, four times as large where it is a house or a hill, and they lie on
// one net. What moves is as many stiff pieces as it has limbs, each closed where it meets the next.
#include "look/in.h"

enum { EMPTY = 0, SOLID_AT = 1, CLEAR_AT = 1 + 4 * HUES };    // what is in a cell: 0, a swatch and its finish, or a stuff that is seen through
#define CLEARER 1.3f        // how much stronger a colour is than life
typedef struct { size_t n[3]; V3 lo; float cell; Ids is; Ids limb; } Cubes;
static size_t at_(const Cubes *c, size_t x, size_t y, size_t z) { return (z * c->n[1] + y) * c->n[0] + x; }
static uint32_t is_at(const Cubes *c, int64_t x, int64_t y, int64_t z) {
    if (x < 0 || y < 0 || z < 0 || (size_t)x >= c->n[0] || (size_t)y >= c->n[1] || (size_t)z >= c->n[2]) return EMPTY;
    return AT(c->is, at_(c, (size_t)x, (size_t)y, (size_t)z));
}
static const int64_t SIDE[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};

// ---- which limb a place of a body goes with
static uint32_t limb_of(const Guised *g, uint32_t bone) {
    for (int k = 0; k < 512; k++) {
        if (bone >= g->joints.n) return 0;
        if (g->stiff.n && AT(g->stiff, bone)) return bone;
        const uint32_t up = AT(g->parents, bone);
        if (up == UINT32_MAX) return bone;
        bone = up;
    }
    return bone;
}
static uint32_t limb_at(const Guised *g, uint32_t f) {
    if (!g->hangs.n) return 0;
    // The bone that holds most of the face, told of the limb it is of: several bones of one limb count as one.
    uint32_t limb[24]; float by[24]; size_t n = 0;
    for (size_t k = 0; k < 3; k++) {
        const GuiseHang *h = &AT(g->hangs, AT(g->mesh.corners, (size_t)f * 3 + k));
        for (int j = 0; j < GUISE_HANGS; j++) {
            if (h->c[j].by <= 0.f) continue;
            const uint32_t l = limb_of(g, h->c[j].bone);
            size_t i = 0;
            while (i < n && SPOT(limb, i) != l) i++;
            if (i == n) { SPOT(limb, n) = l; SPOT(by, n) = 0.f; n++; }
            SPOT(by, i) += h->c[j].by;
        }
    }
    size_t best = 0;
    for (size_t i = 1; i < n; i++) if (SPOT(by, i) > SPOT(by, best)) best = i;
    return n ? SPOT(limb, best) : 0;
}

// ---- what colour each cube on the outside has
/// Of each face the eye it is of, from 1: a part of a head that is two small round things side by side.
static size_t eyes_of(Mem *m, const Skin *s, Ids *out, V3s *mid) {
    const Guised *g = s->g;
    const size_t n = faces_of(&g->mesh);
    SIZED(m, *out, n);
    FILL(*out, 0);
    if (!g->fine.n || !s->part) return 0;
    enum { PARTS = 64 };                                        // a face's own come first
    Box3 all[PARTS], half[PARTS][2];
    uint32_t many[PARTS] = {0};
    static const Box3 NONE = {{{HUGE_VALF, HUGE_VALF, HUGE_VALF}}, {{-HUGE_VALF, -HUGE_VALF, -HUGE_VALF}}};
    for (int p = 0; p < PARTS; p++) SPOT(all, p) = SPOT(half, p)[0] = SPOT(half, p)[1] = NONE;
    for (int turn = 0; turn < 2; turn++) for (uint32_t f = 0; f < n; f++) {
        const uint32_t p = AT(*s->part, f);
        if (p >= PARTS) continue;
        if (guise_tone_fine(g, AT(g->mesh.corners, (size_t)f * 3)) < .5f) { SPOT(many, p) = UINT32_MAX; continue; }
        const Tri3 t = guise_tone_tri(&g->mesh, f);
        Box3 *b = &SPOT(all, p);
        if (turn) b = &SPOT(half, p)[t.p[0].c[0] > (b->lo.c[0] + b->hi.c[0]) * .5f];
        else if (SPOT(many, p) != UINT32_MAX) SPOT(many, p)++;
        for (int k = 0; k < 3; k++) { b->lo = lower(b->lo, SPOT(t.p, k)); b->hi = upper(b->hi, SPOT(t.p, k)); }
    }
    uint32_t eyes = 0;
    for (uint32_t p = 0; p < PARTS && !eyes; p++) {
        if (many[p] == UINT32_MAX || many[p] < 48) continue;
        bool round_ = true;
        for (int k = 0; k < 2; k++) {
            const V3 d = sub(half[p][k].hi, half[p][k].lo);
            const float a = mostf(d.c[0], mostf(d.c[1], d.c[2]));
            round_ &= leastf(d.c[0], leastf(d.c[1], d.c[2])) > .5f * a && a < .45f * (all[p].hi.c[0] - all[p].lo.c[0]);
        }
        if (!round_) continue;
        for (int k = 0; k < 2; k++) PUSH(m, *mid, mul(add(half[p][k].lo, half[p][k].hi), .5f));
        eyes = 2;
        for (uint32_t f = 0; f < n; f++) if (AT(*s->part, f) == p) out->p[f] = 1 + (AT(g->mesh.at, AT(g->mesh.corners, (size_t)f * 3)).c[0] > (all[p].lo.c[0] + all[p].hi.c[0]) * .5f);
    }
    return eyes;
}
/// `eye`: of each cube which eye is seen through it, and how much of it; what is of an eye says nothing of the colour.
typedef struct { uint32_t is, much; } Seen;
LIST(Seen, Seens);
typedef struct { const Guised *g; const Skin *s; const Cells *c; const Hues *h; const Flags *open; Cubes *out; Floats *dark; Labs *lab; const Ids *eyes; Seens *eye; const Parts *part; } Coloring;
/// A cube of a body as it is seen from outside, through each side that is open: a shirt, and not the chest that is nearer to its middle.
static bool seen_through(const Coloring *q, size_t x, size_t y, size_t z, V3 mid, Lab *out, Tone *keep, Seen *eye) {
    const Cells *c = q->c;
    Lab one[30]; Tone tone[30];
    size_t n = 0;
    for (int k = 0; k < 6; k++) {
        if (is_at(q->out, (int64_t)x + SIDE[k][0], (int64_t)y + SIDE[k][1], (int64_t)z + SIDE[k][2])) continue;
        const V3 way = v3((float)SIDE[k][0], (float)SIDE[k][1], (float)SIDE[k][2]);
        uint32_t here = 0;
        for (int j = 0; j < 5; j++) {
            V3 from = add(mid, mul(way, 1.1f * c->cell));
            const int u = (k / 2 + 1) % 3, v = (k / 2 + 2) % 3;
            if (j) { from.c[u] += (j & 1 ? .3f : -.3f) * c->cell; from.c[v] += (j & 2 ? .3f : -.3f) * c->cell; }
            Hit h;
            float left = 1.9f * c->cell;
            uint32_t f = UINT32_MAX;
            for (int turn = 0; turn < 6 && left > 0.f && bvh_ray(&q->s->tree, from, mul(way, -1.f), left, &h); turn++) {
                f = AT(q->s->face, h.tri);
                const uint32_t p = q->s->part ? AT(*q->s->part, f) : UINT32_MAX;
                if (p >= q->part->crumb.n || !AT(q->part->crumb, p) || AT(*q->eyes, f) || guise_tone_fine(q->g, AT(q->g->mesh.corners, (size_t)f * 3)) > .5f) break;
                f = UINT32_MAX;
                left -= h.t + 1e-4f;
                from = add(from, mul(way, -h.t - 1e-4f));
            }
            if (f == UINT32_MAX) continue;
            const uint32_t e = AT(*q->eyes, f);
            if (e) { if (!eye->is) eye->is = e; here += eye->is == e; if (here > eye->much) eye->much = here; continue; }
            const Tri3 t = guise_tone_tri(&q->g->mesh, f);
            SPOT(tone, n) = guise_tone_at(q->s, f, guise_tone_share(add(from, mul(way, -h.t)), &t), c->cell * .8f);
            Lab o = guise_hue_lab(SPOT(tone, n).color);
            o = guise_tone_calm(q->s, q->part, f, o);
            SPOT(one, n) = o;
            n++;
        }
    }
    if (!n) return false;
    // The one the others are most like, and what is much like it.
    size_t best = 0; float least_ = HUGE_VALF;
    for (size_t i = 0; i < n; i++) { float far = 0.f; for (size_t k = 0; k < n; k++) far += sqrtf(guise_hue_far(one[i], one[k])); if (far < least_) { least_ = far; best = i; } }
    Lab all = {0.f, 0.f, 0.f}; float w = 0.f;
    for (size_t i = 0; i < n; i++) if (guise_hue_far(one[i], one[best]) < .0015f) { all.l += one[i].l; all.a += one[i].a; all.b += one[i].b; w += 1.f; }
    *out = (Lab){all.l / w, all.a / w, all.b / w};
    *keep = tone[best];
    return true;
}
static Finish_ finish(const Tone *t) {
    if (.2126f * t->glow.c[0] + .7152f * t->glow.c[1] + .0722f * t->glow.c[2] > .12f) return FINISH_GLOW;
    return t->metal > .5f ? FINISH_METAL : t->rough < .30f ? FINISH_GLOSS : FINISH_MATTE;
}
static void color_some(void *of, size_t from, size_t to) {
    const Coloring *q = of;
    const Cells *c = q->c;
    for (size_t at = from; at < to; at++) {
        if (!AT(c->in, at)) continue;
        const size_t x = at % c->n[0], y = at / c->n[0] % c->n[1], z = at / c->n[0] / c->n[1];
        if (!AT(*q->open, at)) { AT(q->out->is, at) = SOLID_AT; continue; }
        const V3 mid = add(c->lo, v3(((float)x + .5f) * c->cell, ((float)y + .5f) * c->cell, ((float)z + .5f) * c->cell));
        // What the skin says there: in the middle, and a little to each side of it.
        Lab all = {0.f, 0.f, 0.f};
        float n = 0.f;
        Tone keep = {0};
        if (q->s->g->hangs.n && seen_through(q, x, y, z, mid, &all, &keep, &AT(*q->eye, at))) n = 1.f;
        else for (int k = 0; k < 7; k++) {
            V3 p = mid;
            if (k) p.c[(k - 1) / 2] += (k & 1 ? .3f : -.3f) * c->cell;
            Near near;
            if (!bvh_nearest(&q->s->tree, p, (q->s->g->hangs.n ? 24.f : 2.f) * c->cell, &near)) continue;
            const uint32_t f = AT(q->s->face, near.tri);
            const Tri3 t = guise_tone_tri(&q->g->mesh, f);
            const Tone tone = guise_tone_at(q->s, f, guise_tone_share(near.at, &t), c->cell * (q->s->g->hangs.n ? 1.1f : .6f));
            const Lab one = guise_hue_lab(tone.color);
            // One cube, one stuff: the middle's own says which, and what differs much from it is another's.
            if (k == 0 || n == 0.f) keep = tone;
            else if (guise_hue_far(one, guise_hue_lab(keep.color)) > .03f) continue;
            const float w = k ? .5f : 1.f;
            all.l += one.l * w; all.a += one.a * w; all.b += one.b * w;
            n += w;
        }
        if (n <= 0.f) { AT(q->out->is, at) = SOLID_AT; continue; }
        Lab o = {all.l / n, all.a / n * CLEARER, all.b / n * CLEARER};
        o.l = withinf(o.l * (q->s->g->hangs.n ? 1.f : .80f + .20f * keep.shade) * (1.f - .13f * AT(*q->dark, at)), .08f, 1.f);
        AT(*q->lab, at) = o;
        AT(q->out->is, at) = SOLID_AT + HUES * (uint32_t)finish(&keep);
    }
}

// ---- its faces, those side by side of one kind as one
typedef struct { V3s at; Tris tris; V2s uv; V3s normal; Ids mat; GuiseHangs hangs; } Faces;
static void quad(Mem *m, Faces *o, const V3 p[4], V3 n, V2 uv, uint32_t mat, uint32_t limb, bool hung) {
    const uint32_t a = (uint32_t)o->at.n;
    for (int k = 0; k < 4; k++) { PUSH(m, o->at, p[k]); if (hung) { GuiseHang h = {0}; h.c[0].bone = (uint16_t)limb; h.c[0].by = 1.f; PUSH(m, o->hangs, h); } }
    PUSH(m, o->tris, ((Tri){{a, a + 1, a + 2}}));
    PUSH(m, o->tris, ((Tri){{a, a + 2, a + 3}}));
    for (int k = 0; k < 6; k++) { PUSH(m, o->uv, uv); PUSH(m, o->normal, n); }
    PUSH(m, o->mat, mat); PUSH(m, o->mat, mat);
}
static void faces(Mem *m, const Cubes *c, uint32_t limb, bool hung, Faces *o) {
    Mem own;
    mem_open(&own);
    Ids mask = {0};
    // Only where this limb is.
    size_t lo[3] = {SIZE_MAX, SIZE_MAX, SIZE_MAX}, hi[3] = {0, 0, 0};
    for (size_t i = 0; i < c->is.n; i++) {
        if (!AT(c->is, i) || (hung && AT(c->limb, i) != limb)) continue;
        const size_t p[3] = {i % c->n[0], i / c->n[0] % c->n[1], i / c->n[0] / c->n[1]};
        for (int k = 0; k < 3; k++) { if (p[k] < lo[k]) lo[k] = p[k]; if (p[k] + 1 > hi[k]) hi[k] = p[k] + 1; }
    }
    if (lo[0] == SIZE_MAX) { mem_close(&own); return; }
    for (int s = 0; s < 6; s++) {
        const int a = s / 2, u = (a + 1) % 3, v = (a + 2) % 3;
        const size_t nu = hi[u] - lo[u], nv = hi[v] - lo[v];
        SIZED(&own, mask, nu * nv);
        for (size_t d = lo[a]; d < hi[a]; d++) {
            bool any = false;
            for (size_t j = 0; j < nv; j++) for (size_t i = 0; i < nu; i++) {
                size_t p[3];
                p[a] = d; p[u] = lo[u] + i; p[v] = lo[v] + j;
                const uint32_t is = AT(c->is, at_(c, p[0], p[1], p[2]));
                uint32_t to = EMPTY;
                if (is && (!hung || AT(c->limb, at_(c, p[0], p[1], p[2])) == limb)) {
                    const int64_t q[3] = {(int64_t)p[0] + SPOT(SIDE, s)[0], (int64_t)p[1] + SPOT(SIDE, s)[1], (int64_t)p[2] + SPOT(SIDE, s)[2]};
                    uint32_t by = is_at(c, q[0], q[1], q[2]);
                    // Between two limbs both are closed: bent, one would look into the other.
                    if (by && hung && AT(c->limb, at_(c, (size_t)q[0], (size_t)q[1], (size_t)q[2])) != limb) by = EMPTY;
                    if (is < CLEAR_AT ? !by || by >= CLEAR_AT : !by) to = is;
                }
                mask.p[j * nu + i] = to;
                any |= to != EMPTY;
            }
            if (!any) continue;
            for (size_t j = 0; j < nv; j++) for (size_t i = 0; i < nu; i++) {
                const uint32_t is = mask.p[j * nu + i];
                if (!is) continue;
                size_t w = 1, h = 1;
                while (i + w < nu && mask.p[j * nu + i + w] == is) w++;
                for (; j + h < nv; h++) { size_t k = 0; while (k < w && mask.p[(j + h) * nu + i + k] == is) k++; if (k < w) break; }
                for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) mask.p[(j + y) * nu + i + x] = EMPTY;
                V3 p[4], n = v3(0.f, 0.f, 0.f);
                n.c[a] = s & 1 ? 1.f : -1.f;
                for (int k = 0; k < 4; k++) {
                    const size_t x = i + (k == 1 || k == 2 ? w : 0), y = j + (k >= 2 ? h : 0);
                    SPOT(p, k).c[a] = c->lo.c[a] + (float)(d + (s & 1 ? 1 : 0)) * c->cell;
                    SPOT(p, k).c[u] = c->lo.c[u] + (float)(lo[u] + x) * c->cell;
                    SPOT(p, k).c[v] = c->lo.c[v] + (float)(lo[v] + y) * c->cell;
                }
                if (!(s & 1)) { const V3 t = p[1]; p[1] = p[3]; p[3] = t; }
                const bool clear = is >= CLEAR_AT;
                const V2 uv = clear ? (V2){{.5f, .5f}} : guise_hue_place((is - SOLID_AT) % HUES, (Finish_)((is - SOLID_AT) / HUES));
                quad(m, o, p, n, uv, clear ? is - CLEAR_AT + 1 : 0, limb, hung);
            }
        }
    }
    mem_close(&own);
}

/// A body is of one piece and has no hollows: what is shut in is filled, and crumbs that hang by themselves, a finger's tip, go.
static void of_one_piece(Mem *m, Cubes *c) {
    const size_t all = c->is.n;
    Ids of = {0}, todo = {0}, many = {0};
    SIZED(m, of, all);
    FILL(of, 0);
    PUSH(m, many, 0);
    for (size_t first = 0; first < all; first++) {
        if (of.p[first]) continue;
        const bool full = c->is.p[first] != EMPTY;
        const uint32_t me = (uint32_t)many.n;
        bool rim = false;
        uint32_t n = 0;
        todo.n = 0;
        PUSH(m, todo, (uint32_t)first);
        of.p[first] = me;
        while (todo.n) {
            const uint32_t at = todo.p[--todo.n];
            const size_t p[3] = {at % c->n[0], at / c->n[0] % c->n[1], at / c->n[0] / c->n[1]};
            n++;
            for (int k = 0; k < 6; k++) {
                const int64_t x = (int64_t)p[0] + SIDE[k][0], y = (int64_t)p[1] + SIDE[k][1], z = (int64_t)p[2] + SIDE[k][2];
                if (x < 0 || y < 0 || z < 0 || (size_t)x >= c->n[0] || (size_t)y >= c->n[1] || (size_t)z >= c->n[2]) { rim = true; continue; }
                const size_t to = at_(c, (size_t)x, (size_t)y, (size_t)z);
                if (AT(of, to) || (c->is.p[to] != EMPTY) != full) continue;
                of.p[to] = me;
                PUSH(m, todo, (uint32_t)to);
            }
        }
        PUSH(m, many, full ? n : rim ? UINT32_MAX : 0);
    }
    uint32_t most_ = 0;
    for (size_t i = 0; i < many.n; i++) if (many.p[i] != UINT32_MAX && many.p[i] > most_) most_ = many.p[i];
    for (size_t at = 0; at < all; at++) {
        const uint32_t n = AT(many, of.p[at]);
        if (c->is.p[at] == EMPTY) { if (!n) c->is.p[at] = SOLID_AT; }
        else if (n < most_ / 40 && n < 40) c->is.p[at] = EMPTY;
    }
}
/// The colour most of the cubes round one have that are seen, how many of them, and how many have its own.
static uint32_t most_round(const Cubes *of, int64_t x, int64_t y, int64_t z, int *many, int *own) {
    uint32_t is[27]; int by[27]; size_t n = 0;
    for (int64_t dz = -1; dz <= 1; dz++) for (int64_t dy = -1; dy <= 1; dy++) for (int64_t dx = -1; dx <= 1; dx++) {
        const uint32_t v = is_at(of, x + dx, y + dy, z + dz);
        if (v <= SOLID_AT) continue;
        size_t i = 0;
        while (i < n && SPOT(is, i) != v) i++;
        if (i == n) { SPOT(is, n) = v; SPOT(by, n) = 0; n++; }
        SPOT(by, i)++;
    }
    size_t best = 0;
    for (size_t i = 1; i < n; i++) if (SPOT(by, i) > SPOT(by, best)) best = i;
    *many = n ? by[best] : 0;
    *own = 0;
    for (size_t i = 0; i < n; i++) if (SPOT(is, i) == is_at(of, x, y, z)) *own = SPOT(by, i);
    return n ? is[best] : EMPTY;
}
/// How a limb was laid so that it runs along the net.
typedef struct { V3 to[3]; V3 at; bool is; V3 by; } Lying;  // to: where each of the three ways goes; about `at`, and then moved by `by`
static V3 laid(const Lying *l, V3 p) { const V3 d = sub(p, l->at); return add(add(l->at, l->by), v3(dot(l->to[0], d), dot(l->to[1], d), dot(l->to[2], d))); }
static V3 unlaid_way(const Lying *l, V3 d) { return add(add(mul(l->to[0], d.c[0]), mul(l->to[1], d.c[1])), mul(l->to[2], d.c[2])); }
static V3 unlaid(const Lying *l, V3 p) { return add(l->at, unlaid_way(l, sub(sub(p, l->by), l->at))); }
/// The limb on the other side of the body, or itself.
static uint32_t mirrored(const Guised *g, uint32_t limb) {
    const V3 p = AT(g->joints, limb);
    for (uint32_t i = 0; i < g->joints.n; i++) if (i != limb && AT(g->stiff, i) && len(sub(AT(g->joints, i), v3(-p.c[0], p.c[1], p.c[2]))) < .012f) return i;
    return limb;
}
/// A thing in cubes, their faces put to `o`. `only`: of a body the limbs that are asked for, by bone; `clear`: the stuffs that are seen through, by their number.
static void cubed(Mem *m, const Guised *g, const Skin *s, const Hues *h, float cell, unsigned threads, const Flags *only, const Lying *way, bool rows, Mem *kept, Ids *clear_, Faces *o) {
    Mem own;
    mem_open(&own);
    Box3 box;
    if (!mesh_box(&g->mesh, &box)) { mem_close(&own); return; }
    Cubes c = {.cell = cell};
    for (int k = 0; k < 3; k++) {
        const float first = floorf(box.lo.c[k] / cell + 1e-3f), last = ceilf(box.hi.c[k] / cell - 1e-3f);
        c.lo.c[k] = first * cell;
        c.n[k] = (size_t)mostf(last - first, 1.f);
    }
    const size_t all = c.n[0] * c.n[1] * c.n[2];
    SIZED(&own, c.is, all);
    SIZED(&own, c.limb, all);
    FILL(c.is, EMPTY);
    FILL(c.limb, 0);
    if (s->tris.n) {
        Cells in = guise_cells_of(&own, s, cell, 0, .5f, threads);
        Cubes part = {.cell = cell, .lo = in.lo, .n = {in.n[0], in.n[1], in.n[2]}};
        Flags open = {0};
        Floats dark = {0};
        SIZED(&own, part.is, in.in.n);
        SIZED(&own, open, in.in.n);
        SIZED(&own, dark, in.in.n);
        FILL(part.is, EMPTY);
        FILL(open, 0);
        FILL(dark, 0.f);
        for (size_t at = 0; at < in.in.n; at++) if (AT(in.in, at)) part.is.p[at] = SOLID_AT;
        {
            // One cube that stands out alone, or a hole or slit of one, is chance: it lay so on the net.
            for (int turn = 0; turn < 3; turn++) {
            Ids was = {0};
            SIZED(&own, was, part.is.n);
            copy(was.p, part.is.p, part.is.n * sizeof *was.p);
            const Cubes before = {.n = {part.n[0], part.n[1], part.n[2]}, .is = was};
            for (size_t at = 0; at < was.n; at++) {
                const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
                int by = 0;
                bool full[6], ends = false;
                for (int k = 0; k < 6; k++) by += full[k] = is_at(&before, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2]) != EMPTY;
                // (The end of a row of single cubes is an arm's.)
                for (int k = 0; k < 6 && rows && by == 1; k++) if (full[k]) { int next = 0; for (int q = 0; q < 6; q++) next += is_at(&before, x + SIDE[k][0] + SIDE[q][0], y + SIDE[k][1] + SIDE[q][1], z + SIDE[k][2] + SIDE[q][2]) != EMPTY; ends = next <= 2; }
                if (was.p[at] && by <= 1 && !ends) part.is.p[at] = EMPTY;
                if (g->hangs.n && by >= 2) {
                    // Cloth has folds, and cubes of folds are crumbs: a body goes with what there is round each cube of it.
                    int round_ = 0;
                    for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) round_ += is_at(&before, x + dx, y + dy, z + dz) != EMPTY;
                    if (!was.p[at] && round_ >= 14) part.is.p[at] = SOLID_AT;
                }
                if (!was.p[at] && (by >= 4 || (!g->hangs.n && by == 3 && ((full[0] && full[1]) || (full[2] && full[3]) || (full[4] && full[5]))))) part.is.p[at] = SOLID_AT;
            }
            }
            if (g->hangs.n) of_one_piece(&own, &part);
            // Two cubes that meet in nothing but an edge are joined by a third: an edge of four faces is none to an engine.
            else for (int turn = 0; turn < 3; turn++) for (size_t at = 0; at < part.is.n; at++) {
                if (!part.is.p[at]) continue;
                const int64_t p[3] = {(int64_t)(at % in.n[0]), (int64_t)(at / in.n[0] % in.n[1]), (int64_t)(at / in.n[0] / in.n[1])};
                for (int a = 0; a < 3; a++) for (int d = -1; d <= 1; d += 2) {
                    // In the plane across way `a`, the corner beyond; the lower of the two between them, or the first.
                    const int u = a == 2 ? 0 : 2, v = a == 0 ? 1 : a == 1 ? 0 : 1;
                    int64_t one[3] = {p[0], p[1], p[2]}, two[3] = {p[0], p[1], p[2]}, far[3] = {p[0], p[1], p[2]};
                    one[u] -= 1; two[v] += d; far[u] -= 1; far[v] += d;
                    if (is_at(&part, one[0], one[1], one[2]) || is_at(&part, two[0], two[1], two[2]) || !is_at(&part, far[0], far[1], far[2])) continue;
                    AT(part.is, at_(&part, (size_t)one[0], (size_t)one[1], (size_t)one[2])) = SOLID_AT;
                }
            }
            for (size_t at = 0; at < in.in.n; at++) AT(in.in, at) = part.is.p[at] != EMPTY;
        }
        for (size_t at = 0; at < in.in.n; at++) {
            if (!part.is.p[at]) continue;
            const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
            int round_ = 0;
            for (int k = 0; k < 6; k++) if (!is_at(&part, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2])) open.p[at] = 1;
            if (!open.p[at]) { open.p[at] = g->hangs.n > 0; continue; }          // inside a body too: where a limb bends away it is seen
            // How deep it lies among others: the darker for it.
            for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) round_ += is_at(&part, x + dx, y + dy, z + dz) != EMPTY;
            dark.p[at] = round_ > 20 ? 1.f : round_ > 18 ? .5f : 0.f;
        }
        Labs lab = {0}, even = {0};
        SIZED(&own, lab, in.in.n);
        SIZED(&own, even, in.in.n);
        FILL(lab, ((Lab){-1.f, 0.f, 0.f}));
        Ids eyes = {0};
        Seens eye = {0};
        V3s pupil = {0};
        const size_t looks = eyes_of(&own, s, &eyes, &pupil);
        SIZED(&own, eye, in.in.n);
        FILL(eye, ((Seen){0, 0}));
        const Parts mean = g->hangs.n ? guise_tone_parts(&own, s, h, CLEARER) : (Parts){0};
        Coloring q = {g, s, &in, h, &open, &part, &dark, &lab, &eyes, &eye, &mean};
        share(in.in.n, 1024, threads, color_some, &q);
        // Evened out with those beside it that are nearly of its colour, then to the nearest there is: else a field between two colours is a speckle of both.
        for (int turn = 0; turn < (g->hangs.n ? 1 : 3); turn++) {
            for (size_t at = 0; at < lab.n; at++) {
                even.p[at] = lab.p[at];
                if (lab.p[at].l < 0.f) continue;
                const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
                Lab sum = lab.p[at]; float w = 1.f;
                for (int64_t dz = -1; dz <= 1; dz++) for (int64_t dy = -1; dy <= 1; dy++) for (int64_t dx = -1; dx <= 1; dx++) {
                    if (!is_at(&part, x + dx, y + dy, z + dz)) continue;
                    const Lab b = AT(lab, at_(&part, (size_t)(x + dx), (size_t)(y + dy), (size_t)(z + dz)));
                    if (b.l < 0.f || guise_hue_far(b, lab.p[at]) > (g->hangs.n ? .0012f : .003f)) continue;
                    sum.l += b.l; sum.a += b.a; sum.b += b.b; w += 1.f;
                }
                even.p[at] = (Lab){sum.l / w, sum.a / w, sum.b / w};
            }
            const Labs last = lab;
            lab = even; even = last;
        }
        for (size_t at = 0; at < lab.n; at++) if (lab.p[at].l >= 0.f) {
            part.is.p[at] += (uint32_t)guise_hue_nearest(h, lab.p[at]);
        }
        // One cube alone of its colour among others of another is a speck.
        Ids was = {0};
        SIZED(&own, was, part.is.n);
        copy(was.p, part.is.p, part.is.n * sizeof *was.p);
        const Cubes before = {.n = {part.n[0], part.n[1], part.n[2]}, .is = was};
        for (size_t at = 0; at < was.n; at++) {
            if (!was.p[at] || !open.p[at] || g->hangs.n) continue;
            const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
            uint32_t by[6], n = 0; bool same = false;
            for (int k = 0; k < 6; k++) { const uint32_t v = is_at(&before, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2]); if (v > SOLID_AT) { SPOT(by, n) = v; n++; same |= v == was.p[at]; } }
            for (uint32_t i = 0; !same && i < n; i++) { uint32_t many = 0; for (uint32_t k = 0; k < n; k++) many += by[k] == by[i]; if (many >= 3) { part.is.p[at] = by[i]; break; } }
        }
        // A field of one colour is not one colour: here and there two cubes side by side are a tone lighter or darker, in courses as things are laid.
        for (size_t at = 0; at < was.n && !g->hangs.n; at++) {
            if (part.is.p[at] < SOLID_AT || !open.p[at] || lab.p[at].l < 0.f) continue;
            const uint32_t x = (uint32_t)(at % in.n[0]), y = (uint32_t)(at / in.n[0] % in.n[1]), z = (uint32_t)(at / in.n[0] / in.n[1]), v = part.is.p[at] - SOLID_AT;
            const float by = .085f * (chance01(((x + z) / 2 * 73856093u) ^ ((y + z) / 2 * 19349663u) ^ (z * 83492791u)) - .5f);
            part.is.p[at] = SOLID_AT + v - v % HUES + (uint32_t)guise_hue_beside(h, SPOT(h->c, v % HUES), by);
        }
        if (g->hangs.n) for (int turn = 0; turn < 2; turn++) {
            copy(was.p, part.is.p, part.is.n * sizeof *was.p);
            for (size_t at = 0; at < was.n; at++) {
                if (was.p[at] <= SOLID_AT) continue;
                int many, same;
                const uint32_t v = most_round(&before, (int64_t)(at % in.n[0]), (int64_t)(at / in.n[0] % in.n[1]), (int64_t)(at / in.n[0] / in.n[1]), &many, &same);
                if (many >= 9) part.is.p[at] = v;
            }
        }
        // An eye is one cube, dark, whatever else there is in it: by two of them a face is one.
        for (uint32_t e = 1; e <= looks; e++) {
            size_t best = SIZE_MAX;
            float most_ = 0.f;
            for (size_t at = 0; at < eye.n; at++) {
                if (eye.p[at].is != e) continue;
                const V3 mid = add(in.lo, v3(((float)(at % in.n[0]) + .5f) * cell, ((float)(at / in.n[0] % in.n[1]) + .5f) * cell, ((float)(at / in.n[0] / in.n[1]) + .5f) * cell));
                const float good = (float)eye.p[at].much + 4.f / (1.f + len(sub(mid, AT(pupil, e - 1))) / cell);
                if (good > most_) { most_ = good; best = at; }
            }
            if (best != SIZE_MAX) part.is.p[best] = SOLID_AT + HUES * (uint32_t)FINISH_GLOSS + (uint32_t)guise_hue_nearest(h, (Lab){.20f, .008f, .012f});
        }
        for (size_t at = 0; at < in.in.n; at++) {
            if (!part.is.p[at]) continue;
            size_t p[3] = {at % in.n[0], at / in.n[0] % in.n[1], at / in.n[0] / in.n[1]};
            bool fits = true;
            for (int k = 0; k < 3; k++) { p[k] = (size_t)((int64_t)p[k] + (int64_t)lroundf((in.lo.c[k] - c.lo.c[k]) / cell)); fits &= p[k] < c.n[k]; }
            if (!fits) continue;
            const size_t to = at_(&c, p[0], p[1], p[2]);
            AT(c.is, to) = part.is.p[at];
            AT(c.limb, to) = g->hangs.n && AT(in.face, at) != UINT32_MAX ? limb_at(g, AT(in.face, at)) : UINT32_MAX;
        }
        // What lies deep in a body goes with whatever is nearest to it.
        if (g->hangs.n) for (int turn = 0; turn < 64; turn++) {
            bool left = false;
            Ids now = {0};
            SIZED(&own, now, c.limb.n);
            copy(now.p, c.limb.p, now.n * sizeof *now.p);
            for (size_t at = 0; at < all; at++) {
                if (!c.is.p[at] || c.limb.p[at] != UINT32_MAX) continue;
                const int64_t x = (int64_t)(at % c.n[0]), y = (int64_t)(at / c.n[0] % c.n[1]), z = (int64_t)(at / c.n[0] / c.n[1]);
                for (int k = 0; k < 6 && now.p[at] == UINT32_MAX; k++) if (is_at(&c, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2])) now.p[at] = AT(c.limb, at_(&c, (size_t)(x + SIDE[k][0]), (size_t)(y + SIDE[k][1]), (size_t)(z + SIDE[k][2])));
                left |= now.p[at] == UINT32_MAX;
            }
            c.limb = now;
            if (!left) break;
        }
        for (size_t at = 0; at < all; at++) if (c.limb.p[at] == UINT32_MAX) c.limb.p[at] = 0;
        // One of an arm's among the chest's would leave a hole there and go with the arm.
        if (g->hangs.n) for (int turn = 0; turn < 2; turn++) {
            Cubes was = c;
            was.is = (Ids){0};
            SIZED(&own, was.is, all);
            for (size_t at = 0; at < all; at++) was.is.p[at] = c.is.p[at] ? c.limb.p[at] + 2 : EMPTY;
            for (size_t at = 0; at < all; at++) {
                if (!c.is.p[at]) continue;
                int many, same;
                const uint32_t v = most_round(&was, (int64_t)(at % c.n[0]), (int64_t)(at / c.n[0] % c.n[1]), (int64_t)(at / c.n[0] / c.n[1]), &many, &same);
                if (many >= 9 && same <= 4) c.limb.p[at] = v - 2;
            }
        }
        // Between two thighs a cube is of the one on its own side.
        if (g->hangs.n && g->stiff.n) for (size_t at = 0; at < all; at++) {
            if (!c.is.p[at]) continue;
            const float side = AT(g->joints, c.limb.p[at]).c[0];
            V3 p = add(c.lo, v3(((float)(at % c.n[0]) + .5f) * cell, ((float)(at / c.n[0] % c.n[1]) + .5f) * cell, ((float)(at / c.n[0] / c.n[1]) + .5f) * cell));
            if (way && way->is) p = unlaid(way, p);
            if (fabsf(side) > .01f && side * p.c[0] < 0.f) c.limb.p[at] = mirrored(g, c.limb.p[at]);
        }
    }
    // Leaves, and what is seen through: a cell with enough of them is full.
    Floats much = {0};
    Ids whose = {0};
    SIZED(&own, much, all);
    SIZED(&own, whose, all);
    FILL(much, 0.f);
    FILL(whose, UINT32_MAX);
    for (uint32_t f = 0; f < faces_of(&g->mesh); f++) {
        const uint32_t slot = guise_tone_slot(s, f);
        const SlotIs is = AT(s->slots, slot).is;
        if (is == SLOT_SOLID) continue;
        const Tri3 t = guise_tone_tri(&g->mesh, f);
        const float area = len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))) * .5f;
        const float long_ = mostf(len(sub(t.p[1], t.p[0])), mostf(len(sub(t.p[2], t.p[0])), len(sub(t.p[2], t.p[1]))));
        const int n = (int)withinf(ceilf(long_ / (cell * .45f)), 1.f, 400.f);
        const float each = area * 2.f / (float)((n + 1) * (n + 2));
        for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++) {
            const float a = (float)i / (float)n, b = (float)j / (float)n;
            const V3 p = add(add(mul(t.p[0], 1.f - a - b), mul(t.p[1], a)), mul(t.p[2], b));
            size_t q[3]; bool fits = true;
            for (int k = 0; k < 3; k++) { const float x = floorf((p.c[k] - c.lo.c[k]) / cell); fits &= x >= 0.f && x < (float)c.n[k]; q[k] = fits ? (size_t)x : 0; }
            if (!fits) continue;
            const size_t at = at_(&c, q[0], q[1], q[2]);
            much.p[at] += each;
            if (whose.p[at] == UINT32_MAX || is == SLOT_CLEAR) whose.p[at] = f;
        }
    }
    // A crown is lumps, not a mist of single cubes: what stands alone goes, and what is nearly shut in is filled.
    Flags leaf = {0}, then = {0};
    SIZED(&own, leaf, all);
    SIZED(&own, then, all);
    uint32_t some = UINT32_MAX;
    for (size_t at = 0; at < all; at++) {
        leaf.p[at] = !c.is.p[at] && whose.p[at] != UINT32_MAX && AT(s->slots, guise_tone_slot(s, whose.p[at])).is == SLOT_LEAF && much.p[at] >= .30f * cell * cell;
        if (leaf.p[at]) some = whose.p[at];
    }
    for (int turn = 0; turn < 3 && some != UINT32_MAX; turn++) {
        for (size_t at = 0; at < all; at++) {
            const size_t p[3] = {at % c.n[0], at / c.n[0] % c.n[1], at / c.n[0] / c.n[1]};
            int by = 0;
            for (int k = 0; k < 6; k++) {
                const int64_t x = (int64_t)p[0] + SIDE[k][0], y = (int64_t)p[1] + SIDE[k][1], z = (int64_t)p[2] + SIDE[k][2];
                if (x >= 0 && y >= 0 && z >= 0 && (size_t)x < c.n[0] && (size_t)y < c.n[1] && (size_t)z < c.n[2]) by += AT(leaf, at_(&c, (size_t)x, (size_t)y, (size_t)z));
            }
            then.p[at] = c.is.p[at] ? 0 : leaf.p[at] ? by >= 2 : by >= 3 + (turn == 2);
        }
        const Flags was = leaf;
        leaf = then; then = was;
    }
    for (size_t at = 0; at < all; at++) {
        if (leaf.p[at] && whose.p[at] == UINT32_MAX) whose.p[at] = some;
        if (whose.p[at] == UINT32_MAX || c.is.p[at]) continue;
        const uint32_t slot = guise_tone_slot(s, whose.p[at]);
        const Slot *x = &AT(s->slots, slot);
        if (x->is == SLOT_CLEAR ? much.p[at] < .30f * cell * cell : !leaf.p[at]) continue;
        if (x->is == SLOT_CLEAR) {
            uint32_t k = 0;
            while (k < clear_->n && clear_->p[k] != slot) k++;
            if (k == clear_->n) PUSH(kept, *clear_, slot);
            c.is.p[at] = CLEAR_AT + k;
        } else {
            const float high = (float)(at / c.n[0] / c.n[1]) / (float)c.n[2];
            Lab o = guise_hue_lab(x->plain.color);
            // Two cubes and two are of one tone: a leaf's own would be noise.
            const uint32_t lump = (uint32_t)((at / c.n[0] / c.n[1] / 2 * 4099 + at / c.n[0] % c.n[1] / 2) * 4099 + at % c.n[0] / 2);
            if (x->stuff && x->stuff->other.is && chance01(lump * 31u + 5u) > .75f) o = guise_hue_lab(v3((float)x->stuff->other.v.c[0], (float)x->stuff->other.v.c[1], (float)x->stuff->other.v.c[2]));
            o.l = withinf(o.l * (.90f + .18f * high) + .06f * floorf(chance01(lump * 2654435761u + 7u) * 3.f - 1.f), .08f, 1.f);
            c.is.p[at] = SOLID_AT + (uint32_t)guise_hue_nearest(h, o);
        }
        if (g->hangs.n) c.limb.p[at] = limb_at(g, whose.p[at]);
    }
    if (!g->hangs.n) faces(m, &c, 0, false, o);
    else {
        Ids limbs = {0};
        for (size_t at = 0; at < all; at++) { if (!c.is.p[at] || (only && !AT(*only, c.limb.p[at]))) continue; size_t k = 0; while (k < limbs.n && limbs.p[k] != c.limb.p[at]) k++; if (k == limbs.n) PUSH(&own, limbs, c.limb.p[at]); }
        for (size_t k = 0; k < limbs.n; k++) faces(m, &c, limbs.p[k], true, o);
    }
    mem_close(&own);
}

// ---- limbs that lie aslant: cut into cubes along themselves, not into stairs
LIST(Lying, Lyings);
/// How each limb of a stiff body is laid so that it runs along a way of the net: not at all where it nearly does, stands on the ground or is no limb.
static Lyings lyings(Mem *m, const Guised *g, Box3 box, bool rows) {
    const float as_ = rows ? .995f : .94f;                  // a limb of single cubes goes its own way: a little aslant it leaves its row
    Lyings all = {0};
    V3s mid = {0}; Floats many = {0}, low = {0};
    const size_t n = g->joints.n;
    SIZED(m, all, n); SIZED(m, mid, n); SIZED(m, many, n); SIZED(m, low, n);
    FILL(all, ((Lying){{{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, {{0.f, 0.f, 0.f}}, false, {{0.f, 0.f, 0.f}}}));
    FILL(mid, v3(0.f, 0.f, 0.f)); FILL(many, 0.f); FILL(low, HUGE_VALF);
    for (uint32_t f = 0; f < faces_of(&g->mesh); f++) {
        const uint32_t l = limb_at(g, f);
        const Tri3 t = guise_tone_tri(&g->mesh, f);
        const float w = len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
        AT(mid, l) = add(AT(mid, l), mul(t.p[0], w));
        AT(many, l) += w;
        AT(low, l) = leastf(AT(low, l), t.p[0].c[2]);
    }
    const float ground = box.lo.c[2] + .03f * (box.hi.c[2] - box.lo.c[2]);
    for (uint32_t i = 0; i < n; i++) {
        if (many.p[i] <= 0.f || AT(g->parents, i) == UINT32_MAX || low.p[i] < ground) continue;
        const uint32_t up = limb_of(g, AT(g->parents, i));
        const Lying *was = &AT(all, up);
        const V3 d = unit(sub(mul(mid.p[i], 1.f / many.p[i]), AT(g->joints, i)));
        if (was->is && (dot(unlaid_way(was, v3(0.f, 0.f, 1.f)), d) < -as_ || dot(unlaid_way(was, v3(0.f, 0.f, 1.f)), d) > as_ || (g->fine.n && AT(g->fine, i)))) { all.p[i] = *was; continue; }
        // A trunk and a head stay as they are, and what is thick is no limb.
        if ((g->fine.n && AT(g->fine, i)) || fabsf(d.c[0]) < .10f || fabsf(d.c[2]) > .97f || fabsf(d.c[0]) > .97f) continue;
        // Its own length goes down; which side is before stays.
        const V3 down = d.c[2] > 0.f ? d : mul(d, -1.f), fore = unit(sub(v3(0.f, 1.f, 0.f), mul(down, down.c[1])));
        all.p[i] = (Lying){{cross(fore, down), fore, down}, AT(g->joints, i), true, {{0.f, 0.f, 0.f}}};
    }
    return all;
}
/// Ground is raised or lowered by less than a cube, so that the height most of its level places have is the top of one: what stands there would
/// else be up to its ankles in it. 0 for what is no ground.
static float levelled(Mem *m, const Mesh *of, float cell) {
    V3 way = v3(0.f, 0.f, 0.f);
    float area = 0.f, most_ = 0.f, at = 0.f;
    Box3 box;
    if (!mesh_box(of, &box)) return 0.f;
    enum { STEPS = 512 };
    Floats by = {0}, high = {0};
    SIZED(m, by, STEPS);
    SIZED(m, high, STEPS);
    FILL(by, 0.f);
    FILL(high, 0.f);
    for (uint32_t f = 0; f < faces_of(of); f++) {
        const V3 w = face_way(of, f);
        const float a = len(w);
        way = add(way, w); area += a;
        if (w.c[2] < .985f * a) continue;
        const Tri3 t = guise_tone_tri(of, f);
        const float z = (t.p[0].c[2] + t.p[1].c[2] + t.p[2].c[2]) / 3.f;
        const size_t k = (size_t)withinf((z - box.lo.c[2]) / mostf(box.hi.c[2] - box.lo.c[2], 1e-6f) * (float)STEPS, 0.f, (float)(STEPS - 1));
        AT(by, k) += a; AT(high, k) += a * z;
    }
    if (area < 60.f || way.c[2] < .5f * area) return 0.f;
    for (size_t k = 0; k < STEPS; k++) if (by.p[k] > most_) { most_ = by.p[k]; at = high.p[k] / by.p[k]; }
    if (most_ < .02f * area) return 0.f;
    const float to = at / cell + .03f;
    return (ceilf(to) - to) * cell;
}
const char *guise_voxel(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, float share_, unsigned threads, Guised *out) {
    // A body has cubes half as large: at a house's size a face would be two of them.
    float cell = guise_cells_wide(&g->mesh, (float)look->cell * (g->hangs.n ? .5f : 1.f), g->hangs.n ? 160 : 76);
    bool rows = false;                                      // one of a crowd from afar
    for (size_t i = 0; i < s->slots.n && share_ < .75f; i++) rows |= s->slots.p[i].tint;
    while (share_ < .75f) { cell *= 2.f; share_ *= 4.f; }
    Box3 box;
    if (!mesh_box(&g->mesh, &box)) return "there is nothing of it";
    Mem own;
    mem_open(&own);
    Ids clear = {0};
    Faces o = {0};
    const float lift = g->hangs.n ? 0.f : levelled(&own, &g->mesh, cell);
    if (lift > 0.f) {
        Guised up = *g;
        Skin skin = *s;
        up.mesh = mesh_copy(&own, &g->mesh);
        for (size_t k = 0; k < up.mesh.at.n; k++) up.mesh.at.p[k].c[2] += lift;
        skin.g = &up;
        skin.tris = (Tri3s){0};
        for (size_t k = 0; k < s->face.n; k++) PUSH(&own, skin.tris, guise_tone_tri(&up.mesh, s->face.p[k]));
        if (skin.tris.n) skin.tree = bvh_new(&own, skin.tris, threads);
        cubed(m, &up, &skin, h, cell, threads, NULL, NULL, false, &own, &clear, &o);
        for (size_t k = 0; k < o.at.n; k++) o.at.p[k].c[2] -= lift;
    } else if (!g->hangs.n) cubed(m, g, s, h, cell, threads, NULL, NULL, false, &own, &clear, &o);
    else {
        const Lyings ways = lyings(&own, g, box, rows);
        Flags done = {0}, now = {0};
        SIZED(&own, done, ways.n); SIZED(&own, now, ways.n);
        FILL(done, 0);
        for (size_t i = 0; i < ways.n; i++) {
            if (done.p[i]) continue;
            const Lying *l = &ways.p[i]; Lying mid = *l;
            for (size_t k = 0; k < ways.n; k++) { now.p[k] = !done.p[k] && !memcmp(&ways.p[k], l, sizeof *l); done.p[k] |= now.p[k]; }
            if (!l->is) { cubed(m, g, s, h, cell, threads, &now, NULL, rows, &own, &clear, &o); continue; }
            // From afar an arm is thinner than a cube: it runs through the middle of a row of them, not where four rows meet.
            if (rows) { for (int k = 0; k < 2; k++) mid.by.c[k] = (floorf(l->at.c[k] / cell) + .5f) * cell - l->at.c[k]; l = &mid; }
            Mem one;
            mem_open(&one);
            Guised turned_ = *g;
            Skin skin = *s;
            turned_.mesh = mesh_copy(&one, &g->mesh);
            for (size_t k = 0; k < turned_.mesh.at.n; k++) turned_.mesh.at.p[k] = laid(l, turned_.mesh.at.p[k]);
            skin.g = &turned_;
            skin.tris = (Tri3s){0};
            for (size_t k = 0; k < s->face.n; k++) PUSH(&one, skin.tris, guise_tone_tri(&turned_.mesh, s->face.p[k]));
            if (skin.tris.n) skin.tree = bvh_new(&one, skin.tris, threads);
            const size_t from = o.at.n, corners = o.normal.n;
            cubed(m, &turned_, &skin, h, cell, threads, &now, l, rows, &own, &clear, &o);
            for (size_t k = from; k < o.at.n; k++) o.at.p[k] = unlaid(l, o.at.p[k]);
            for (size_t k = corners; k < o.normal.n; k++) o.normal.p[k] = unlaid_way(l, o.normal.p[k]);
            mem_close(&one);
        }
    }
    *out = (Guised){.name = g->name, .joints = g->joints, .parents = g->parents, .stiff = g->stiff, .fine = g->fine};
    PUSH(m, out->mats, "M_Palette");
    for (size_t k = 0; k < clear.n; k++) PUSH(m, out->mats, AT(g->mats, clear.p[k]));
    mem_close(&own);
    if (!o.tris.n) return "nothing of it fills a single cube: say a smaller cell= for look()";
    out->mesh = mesh_of_tris(m, o.at, o.tris);
    out->hangs = o.hangs;
    const bool ok = mesh_set(m, &out->mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = o.normal}) && mesh_set(m, &out->mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = o.uv}) && mesh_set(m, &out->mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = o.mat});
    if (!ok) give_up("cubes without colours");
    PUSH(m, out->sheets, guise_hue_sheet(m, h, "M_Palette"));
    for (size_t k = 0; k < g->worn.n; k++) for (size_t i = 1; i < out->mats.n; i++) if (recipe_is(g->worn.p[k].name, out->mats.p[i])) PUSH(m, out->worn, g->worn.p[k]);
    return NULL;
}
