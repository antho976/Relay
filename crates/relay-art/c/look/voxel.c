// A thing of cubes. Every thing of a game has cubes of one size, or twice, four times as large where it is a house or a hill, and they lie on
// one net. What moves is as many stiff pieces as it has limbs, each closed where it meets the next.
#include "look/in.h"

enum { EMPTY = 0, SOLID_AT = 1, CLEAR_AT = 1 + 4 * HUES };    // what is in a cell: 0, a swatch and its finish, or a stuff that is seen through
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
typedef struct { const Guised *g; const Skin *s; const Cells *c; const Hues *h; const Flags *open; Cubes *out; Floats *dark; } Coloring;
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
        for (int k = 0; k < 7; k++) {
            V3 p = mid;
            if (k) p.c[(k - 1) / 2] += (k & 1 ? .3f : -.3f) * c->cell;
            Near near;
            if (!bvh_nearest(&q->s->tree, p, 2.f * c->cell, &near)) continue;
            const uint32_t f = AT(q->s->face, near.tri);
            const Tri3 t = guise_tone_tri(&q->g->mesh, f);
            const Tone tone = guise_tone_at(q->s, f, guise_tone_share(near.at, &t), c->cell * .6f);
            const Lab one = guise_hue_lab(tone.color);
            // One cube, one stuff: the middle's own says which, and what differs much from it is another's.
            if (k == 0 || n == 0.f) keep = tone;
            else if (guise_hue_far(one, guise_hue_lab(keep.color)) > .03f) continue;
            const float w = k ? .5f : 1.f;
            all.l += one.l * w; all.a += one.a * w; all.b += one.b * w;
            n += w;
        }
        if (n <= 0.f) { AT(q->out->is, at) = SOLID_AT; continue; }
        Lab o = {all.l / n, all.a / n * 1.15f, all.b / n * 1.15f};
        o.l = withinf(o.l * (.80f + .20f * keep.shade) * (1.f - .13f * AT(*q->dark, at)), .08f, 1.f);
        // A field of one colour is not one colour.
        o.l += .028f * (chance01((uint32_t)at * 2654435761u + 99) - .5f);
        AT(q->out->is, at) = SOLID_AT + (uint32_t)guise_hue_nearest(q->h, o) + HUES * (uint32_t)finish(&keep);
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
static void faces(Mem *m, const Cubes *c, uint32_t limb, bool hung, const Ids *slots, Faces *o) {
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
                quad(m, o, p, n, uv, clear ? AT(*slots, is - CLEAR_AT) : 0, limb, hung);
            }
        }
    }
    mem_close(&own);
}

const char *guise_voxel(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, float share_, unsigned threads, Guised *out) {
    Mem own;
    mem_open(&own);
    // Leaves count as much as they shade: a cell with enough of them is full.
    float cell = guise_cells_wide(&g->mesh, (float)look->cell, g->hangs.n ? 160 : 76);
    while (share_ < .75f) { cell *= 2.f; share_ *= 4.f; }
    Box3 box;
    if (!mesh_box(&g->mesh, &box)) { mem_close(&own); return "there is nothing of it"; }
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
        if (!g->hangs.n) {
            // One cube that stands out alone, or a hole or slit of one, is chance: it lay so on the net.
            for (int turn = 0; turn < 3; turn++) {
            Ids was = {0};
            SIZED(&own, was, part.is.n);
            copy(was.p, part.is.p, part.is.n * sizeof *was.p);
            const Cubes before = {.n = {part.n[0], part.n[1], part.n[2]}, .is = was};
            for (size_t at = 0; at < was.n; at++) {
                const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
                int by = 0;
                bool full[6];
                for (int k = 0; k < 6; k++) by += full[k] = is_at(&before, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2]) != EMPTY;
                if (was.p[at] && by <= 1) part.is.p[at] = EMPTY;
                if (!was.p[at] && (by >= 4 || (by == 3 && ((full[0] && full[1]) || (full[2] && full[3]) || (full[4] && full[5]))))) part.is.p[at] = SOLID_AT;
            }
            }
            for (size_t at = 0; at < in.in.n; at++) AT(in.in, at) = part.is.p[at] != EMPTY;
        }
        for (size_t at = 0; at < in.in.n; at++) {
            if (!part.is.p[at]) continue;
            const int64_t x = (int64_t)(at % in.n[0]), y = (int64_t)(at / in.n[0] % in.n[1]), z = (int64_t)(at / in.n[0] / in.n[1]);
            int round_ = 0;
            for (int k = 0; k < 6; k++) if (!is_at(&part, x + SIDE[k][0], y + SIDE[k][1], z + SIDE[k][2])) open.p[at] = 1;
            if (!open.p[at]) continue;
            // How deep it lies among others: the darker for it.
            for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) round_ += is_at(&part, x + dx, y + dy, z + dz) != EMPTY;
            dark.p[at] = round_ > 20 ? 1.f : round_ > 18 ? .5f : 0.f;
        }
        Coloring q = {g, s, &in, h, &open, &part, &dark};
        share(in.in.n, 1024, threads, color_some, &q);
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
    }
    // Leaves, and what is seen through.
    Floats much = {0};
    Ids whose = {0};
    SIZED(&own, much, all);
    SIZED(&own, whose, all);
    FILL(much, 0.f);
    FILL(whose, UINT32_MAX);
    Ids clear = {0};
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
            while (k < clear.n && clear.p[k] != slot) k++;
            if (k == clear.n) PUSH(&own, clear, slot);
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
    Faces o = {0};
    Ids slots = {0};
    *out = (Guised){.name = g->name, .joints = g->joints, .parents = g->parents, .stiff = g->stiff};
    PUSH(m, out->mats, "M_Palette");
    for (size_t k = 0; k < clear.n; k++) { PUSH(&own, slots, (uint32_t)out->mats.n); PUSH(m, out->mats, AT(g->mats, clear.p[k])); }
    if (!g->hangs.n) faces(m, &c, 0, false, &slots, &o);
    else {
        Ids limbs = {0};
        for (size_t at = 0; at < all; at++) { if (!c.is.p[at]) continue; size_t k = 0; while (k < limbs.n && limbs.p[k] != c.limb.p[at]) k++; if (k == limbs.n) PUSH(&own, limbs, c.limb.p[at]); }
        for (size_t k = 0; k < limbs.n; k++) faces(m, &c, limbs.p[k], true, &slots, &o);
    }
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
