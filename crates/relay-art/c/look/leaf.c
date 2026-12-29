// Leaves in another hand: not thousands of cards, but a few round clumps where they hang, or the tiers of a spruce.
#include "look/in.h"
#include "tex/noise.h"

/// Marks what is new with the slot it is of and the colour it has, which nothing near it could tell.
static void add_marked(Mem *m, Mesh *to, V3s at, Tris tris, uint32_t slot, V3 color, float up) {
    Mesh one = mesh_of_tris(m, at, tris);
    Data mat = {.kind = OF_U32}, tint = {.kind = OF_V3};
    mat.u32 = (Ids){0};
    tint.v3 = (V3s){0};
    Box3 b;
    if (!mesh_box(&one, &b)) return;
    for (size_t f = 0; f < tris.n; f++) {
        PUSH(m, mat.u32, slot);
        // Lighter to the sky, darker below: what the leaves above keep from those under them.
        const V3 way = unit(face_way(&one, f));
        const float by = 1.f + up * (.55f * way.c[2]) + .10f * (chance01((uint32_t)(f * 7 + to->at.n * 13 + 1)) - .5f);
        PUSH(m, tint.v3, v3(mostf(color.c[0] * by, 1e-4f), mostf(color.c[1] * by, 1e-4f), mostf(color.c[2] * by * (1.f - .15f * way.c[2]), 1e-4f)));
    }
    if (!mesh_set(m, &one, "mat", BY_FACE, &mat) || !mesh_set(m, &one, "tint", BY_FACE, &tint)) give_up("a leaf's colour that is not");
    mesh_add(m, to, &one);
}

// ---- a ball of twenty triangles, and each cut in four
typedef struct { V3s at; Tris tris; } Ball;
static uint32_t halfway(Mem *m, Ball *b, Ids *had, uint32_t i, uint32_t j) {
    const V3 p = unit(add(AT(b->at, i), AT(b->at, j)));
    for (size_t k = 0; k < had->n; k++) if (len(sub(AT(b->at, had->p[k]), p)) < 1e-4f) return had->p[k];
    const uint32_t at = (uint32_t)b->at.n;
    PUSH(m, b->at, p);
    PUSH(m, *had, at);
    return at;
}
static Ball ball(Mem *m, unsigned round) {
    const float t = 1.61803399f;
    static const uint32_t F[20][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    const V3 P[12] = {v3(-1, t, 0), v3(1, t, 0), v3(-1, -t, 0), v3(1, -t, 0), v3(0, -1, t), v3(0, 1, t), v3(0, -1, -t), v3(0, 1, -t), v3(t, 0, -1), v3(t, 0, 1), v3(-t, 0, -1), v3(-t, 0, 1)};
    Ball b = {0};
    for (int k = 0; k < 12; k++) PUSH(m, b.at, unit(SPOT(P, k)));
    for (int k = 0; k < 20; k++) PUSH(m, b.tris, ((Tri){{SPOT(F, k)[0], SPOT(F, k)[1], SPOT(F, k)[2]}}));
    for (unsigned r = 0; r < round; r++) {
        Tris finer = {0};
        Ids had = {0};
        for (size_t f = 0; f < b.tris.n; f++) {
            const Tri q = AT(b.tris, f);
            const uint32_t x = halfway(m, &b, &had, q.v[0], q.v[1]), y = halfway(m, &b, &had, q.v[1], q.v[2]), z = halfway(m, &b, &had, q.v[2], q.v[0]);
            PUSH(m, finer, ((Tri){{q.v[0], x, z}}));
            PUSH(m, finer, ((Tri){{q.v[1], y, x}}));
            PUSH(m, finer, ((Tri){{q.v[2], z, y}}));
            PUSH(m, finer, ((Tri){{x, y, z}}));
        }
        b.tris = finer;
    }
    return b;
}

typedef struct { V3 at; float area; } Leaf;
LIST(Leaf, Leafs);
typedef struct { V3 at, wide; float all; } Clump;
LIST(Clump, Clumps);
enum { SEEN = 6000 };                    // so many leaves say where all of them are
static Clumps gathered(Mem *m, const Leafs *l, size_t many) {
    Clumps o = {0};
    Ids own = {0};
    SIZED(m, own, l->n);
    FILL(own, 0);
    if (many > l->n) many = l->n;
    // The first anywhere, each next where it is farthest from those there are: no clump is left without leaves, and the same ones each time.
    Floats far = {0};
    SIZED(m, far, l->n);
    FILL(far, HUGE_VALF);
    size_t at = 0;
    for (size_t i = 0; i < l->n; i++) if (l->p[i].at.c[2] > l->p[at].at.c[2]) at = i;
    for (size_t k = 0; k < many; k++) {
        PUSH(m, o, ((Clump){.at = l->p[at].at}));
        for (size_t i = 0; i < l->n; i++) { const V3 d = sub(l->p[i].at, o.p[k].at); far.p[i] = leastf(far.p[i], dot(d, d)); }
        for (size_t i = 0; i < l->n; i++) if (far.p[i] > far.p[at]) at = i;
    }
    for (int turn = 0; turn < 10; turn++) {
        for (size_t i = 0; i < l->n; i++) {
            float best = HUGE_VALF;
            for (uint32_t k = 0; k < o.n; k++) { const V3 d = sub(l->p[i].at, o.p[k].at); const float x = dot(d, d); if (x < best) { best = x; own.p[i] = k; } }
        }
        Clumps now = {0};
        SIZED(m, now, o.n);
        FILL(now, ((Clump){0}));
        for (size_t i = 0; i < l->n; i++) { Clump *c = &AT(now, own.p[i]); c->at = add(c->at, mul(l->p[i].at, l->p[i].area)); c->all += l->p[i].area; }
        for (size_t k = 0; k < o.n; k++) if (now.p[k].all > 0.f) { o.p[k].at = mul(now.p[k].at, 1.f / now.p[k].all); o.p[k].all = now.p[k].all; }
    }
    for (size_t i = 0; i < l->n; i++) { Clump *c = &AT(o, own.p[i]); const V3 d = sub(l->p[i].at, c->at); for (int a = 0; a < 3; a++) c->wide.c[a] += d.c[a] * d.c[a] * l->p[i].area; }
    for (size_t k = 0; k < o.n; k++) for (int a = 0; a < 3; a++) o.p[k].wide.c[a] = sqrtf(o.p[k].wide.c[a] / mostf(o.p[k].all, 1e-12f));
    return o;
}
static V3 leaf_color(const Skin *s, uint32_t slot) {
    const Slot *x = &AT(s->slots, slot);
    V3 c = x->plain.color;
    if (x->stuff && x->stuff->other.is) c = lerp(c, v3((float)x->stuff->other.v.c[0], (float)x->stuff->other.v.c[1], (float)x->stuff->other.v.c[2]), .4f);
    return c;
}
/// A spruce or a pine: skirts of needles, each over the next, as wide as its branches are there.
static void tiers(Mem *m, const Leafs *l, uint32_t slot, V3 color, unsigned round, float rough, Mesh *out) {
    float lo = HUGE_VALF, hi = -HUGE_VALF, wide = 0.f;
    V3 mid = v3(0.f, 0.f, 0.f);
    float all = 0.f;
    for (size_t i = 0; i < l->n; i++) { lo = leastf(lo, l->p[i].at.c[2]); hi = mostf(hi, l->p[i].at.c[2]); mid = add(mid, mul(l->p[i].at, l->p[i].area)); all += l->p[i].area; }
    mid = mul(mid, 1.f / mostf(all, 1e-12f));
    enum { MOST = 8 };
    float reach[MOST + 1] = {0.f}, had[MOST + 1] = {0.f};
    const int n = (int)withinf((hi - lo) / 1.1f + 1.f, 3.f, round > 1 ? 7.f : 6.f);
    const float step = (hi - lo) / (float)n;
    for (size_t i = 0; i < l->n; i++) {
        const V3 d = sub(l->p[i].at, mid);
        const float r = sqrtf(d.c[0] * d.c[0] + d.c[1] * d.c[1]);
        const int k = (int)withinf((l->p[i].at.c[2] - lo) / step, 0.f, (float)n - 1.f);
        SPOT(reach, k) += r * r * l->p[i].area;
        SPOT(had, k) += l->p[i].area;
        wide = mostf(wide, r);
    }
    const unsigned sides = round > 1 ? 20 : 9;
    for (int k = 0; k < n; k++) {
        const float r = SPOT(had, k) > 0.f ? leastf(sqrtf(SPOT(reach, k) / SPOT(had, k)) * 1.45f, wide) : wide * (1.f - (float)k / (float)n);
        const float foot = lo + step * (float)k - step * .22f, top = k == n - 1 ? hi + step * .25f : foot + step * 1.75f, sag = step * .16f;
        V3s at = {0};
        Tris t = {0};
        PUSH(m, at, v3(mid.c[0], mid.c[1], top));
        PUSH(m, at, v3(mid.c[0], mid.c[1], foot + step * .30f));
        for (unsigned i = 0; i < sides; i++) {
            const float a = 6.2831853f * ((float)i + .37f * (float)k + .35f * (chance01(slot * 31 + (uint32_t)k * 97 + i) - .5f)) / (float)sides, by = r * (1.f + rough * (chance01((uint32_t)k * 131 + i * 7 + 5) - .5f) + (i % 2 ? -.10f : .05f));
            PUSH(m, at, v3(mid.c[0] + cosf(a) * by, mid.c[1] + sinf(a) * by, foot - (i % 2 ? 0.f : sag)));
        }
        for (unsigned i = 0; i < sides; i++) {
            const uint32_t a = 2 + i, b = 2 + (i + 1) % sides;
            PUSH(m, t, ((Tri){{0, a, b}}));
            PUSH(m, t, ((Tri){{1, b, a}}));
        }
        add_marked(m, out, at, t, slot, mul(color, .82f + .36f * (float)k / (float)n), .35f);
    }
}
void guise_leaf_clumps(Mem *m, const Skin *s, size_t many, unsigned round, float rough, Mesh *out) {
    *out = (Mesh){0};
    PUSH(m, out->from, 0);
    const Mesh *of = &s->g->mesh;
    for (uint32_t slot = 0; slot < s->slots.n; slot++) {
        if (s->slots.p[slot].is != SLOT_LEAF) continue;
        Mem own;
        mem_open(&own);
        Leafs l = {0};
        size_t n = 0, at = 0;
        for (uint32_t f = 0; f < faces_of(of); f++) n += guise_tone_slot(s, f) == slot;
        const size_t each = n / SEEN + 1;
        for (uint32_t f = 0; f < faces_of(of); f++) {
            if (guise_tone_slot(s, f) != slot || at++ % each) continue;
            const Tri3 t = guise_tone_tri(of, f);
            PUSH(&own, l, ((Leaf){mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f), mostf(len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))), 1e-9f)}));
        }
        if (l.n) {
            const V3 color = leaf_color(s, slot);
            const RLeafage kind = s->slots.p[slot].stuff->leaf.v;
            Box3 b = {l.p[0].at, l.p[0].at};
            for (size_t i = 0; i < l.n; i++) { b.lo = lower(b.lo, l.p[i].at); b.hi = upper(b.hi, l.p[i].at); }
            const V3 d = sub(b.hi, b.lo);
            Mesh made = {0};
            PUSH(m, made.from, 0);
            if (kind == LEAFAGE_SPRUCE && d.c[2] > 1.2f * mostf(d.c[0], d.c[1])) tiers(m, &l, slot, color, round, rough, &made);
            else {
                const float large = cbrtf(mostf(d.c[0], .05f) * mostf(d.c[1], .05f) * mostf(d.c[2], .05f));
                const size_t want = many ? many : (size_t)withinf(5.f + 2.6f * large, 4.f, 34.f);
                const Clumps all = gathered(&own, &l, want);
                const Ball one = ball(&own, round);
                for (uint32_t k = 0; k < all.n; k++) {
                    const Clump *c = &all.p[k];
                    if (c->all <= 0.f) continue;
                    V3s p = {0};
                    // Round, but as flat or as long as its leaves lie; wide enough that each runs into the next.
                    const float mean = (c->wide.c[0] + c->wide.c[1] + c->wide.c[2]) / 3.f;
                    V3 w;
                    for (int a = 0; a < 3; a++) w.c[a] = mostf(2.05f * (.55f * c->wide.c[a] + .45f * mean), .012f);
                    const float turn = 6.2831853f * chance01(k * 53 + slot + 3), x = cosf(turn), y = sinf(turn);
                    for (size_t i = 0; i < one.at.n; i++) {
                        const V3 q = one.at.p[i];
                        const V3 r = v3(q.c[0] * x - q.c[1] * y, q.c[0] * y + q.c[1] * x, q.c[2]);
                        const float by = 1.f + rough * (1.6f * noise_smooth(add(mul(r, 1.7f), v3((float)k * 3.1f, 0.f, 0.f)), 11, (Wrap){{0, 0, 0}}) - .8f) + rough * .35f * (chance01(k * 977 + (uint32_t)i) - .5f);
                        PUSH(m, p, add(c->at, v3(r.c[0] * w.c[0] * by, r.c[1] * w.c[1] * by, r.c[2] * w.c[2] * by)));
                    }
                    Tris t = {0};
                    for (size_t i = 0; i < one.tris.n; i++) PUSH(m, t, one.tris.p[i]);
                    const float high = d.c[2] > 0.f ? (c->at.c[2] - b.lo.c[2]) / d.c[2] : .5f;
                    add_marked(m, &made, p, t, slot, mul(color, .74f + .42f * high + .16f * (chance01(k * 13 + 7) - .5f)), .35f);
                }
            }
            mesh_add(m, out, &made);
        }
        mem_close(&own);
    }
}

void guise_leaf_round(Mem *m, const Skin *s, Mesh *io) {
    Data *n = &mesh_layer(io, "normal")->data;
    const Mesh *of = &s->g->mesh;
    if (n->kind != OF_V3 || faces_of(of) != faces_of(io)) return;
    for (uint32_t slot = 0; slot < s->slots.n; slot++) {
        if (s->slots.p[slot].is != SLOT_LEAF) continue;
        Mem own;
        mem_open(&own);
        Leafs l = {0};
        size_t many = 0, at = 0;
        for (uint32_t f = 0; f < faces_of(of); f++) many += guise_tone_slot(s, f) == slot;
        const size_t each = many / SEEN + 1;
        for (uint32_t f = 0; f < faces_of(of); f++) if (guise_tone_slot(s, f) == slot && at++ % each == 0) { const Tri3 t = guise_tone_tri(of, f); PUSH(&own, l, ((Leaf){mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f), 1.f})); }
        const Clumps all = l.n ? gathered(&own, &l, 16) : (Clumps){0};
        V3 mid = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < l.n; i++) mid = add(mid, mul(l.p[i].at, 1.f / (float)l.n));
        for (uint32_t f = 0; f < faces_of(of) && all.n; f++) {
            if (guise_tone_slot(s, f) != slot) continue;
            for (size_t k = 0; k < 3; k++) {
                const V3 p = AT(io->at, AT(io->corners, (size_t)f * 3 + k));
                size_t best = 0; float far = HUGE_VALF;
                for (size_t c = 0; c < all.n; c++) { const V3 d = sub(p, all.p[c].at); const float x = dot(d, d); if (x < far) { far = x; best = c; } }
                const V3 round_ = unit(add(mul(unit(sub(p, all.p[best].at)), 1.f), mul(unit(sub(p, mid)), .8f)));
                AT(n->v3, (size_t)f * 3 + k) = unit(add(mul(AT(n->v3, (size_t)f * 3 + k), .25f), round_));
            }
        }
        mem_close(&own);
    }
    (void)m;
}

/// Grass, straw, pebbles: thousands of small pieces are a game's grass in no such look. Some of them stay, larger, about where they stand.
void guise_leaf_fewer(Mem *m, Mesh *io, size_t many) {
    Ids piece;
    const size_t n = guise_form_pieces(m, io, &piece);
    if (n <= many || !many) return;
    // Bricks and tiles, which are numbered, are none of these: they were counted where they were laid.
    const Layer *bit = mesh_layer(io, "bit");
    Flags laid = {0};
    SIZED(m, laid, n);
    FILL(laid, 0);
    for (size_t f = 0; bit && f < faces_of(io); f++) if (AT(bit->data.u32, f)) AT(laid, piece.p[f]) = 1;
    size_t loose = 0;
    for (size_t i = 0; i < n; i++) loose += !laid.p[i];
    if (loose <= many) return;
    const float share = (float)many / (float)loose, by = leastf(sqrtf(1.f / share), 3.2f);
    Flags keep = {0}, on = {0};
    V3s foot = {0};
    Floats low = {0};
    SIZED(m, on, n);
    SIZED(m, foot, n);
    SIZED(m, low, n);
    FILL(foot, v3(0.f, 0.f, 0.f));
    FILL(low, HUGE_VALF);
    for (uint32_t i = 0; i < n; i++) on.p[i] = laid.p[i] || chance01(i * 2654435761u + 17) < share;
    SIZED(m, keep, faces_of(io));
    for (size_t f = 0; f < keep.n; f++) {
        keep.p[f] = AT(on, piece.p[f]);
        for (size_t k = 0; k < 3; k++) { const V3 p = AT(io->at, AT(io->corners, f * 3 + k)); if (p.c[2] < AT(low, piece.p[f])) { AT(low, piece.p[f]) = p.c[2]; AT(foot, piece.p[f]) = p; } }
    }
    Flags done = {0};
    SIZED(m, done, io->at.n);
    FILL(done, 0);
    for (size_t f = 0; f < keep.n; f++) for (size_t k = 0; k < 3; k++) {
        const uint32_t v = AT(io->corners, f * 3 + k);
        if (AT(done, v)) continue;
        AT(done, v) = 1;
        if (AT(laid, piece.p[f])) continue;
        const V3 at = AT(foot, piece.p[f]), d = sub(AT(io->at, v), at);
        AT(io->at, v) = add(at, v3(d.c[0] * by, d.c[1] * by, d.c[2] * sqrtf(by)));
    }
    *io = mesh_keep(m, io, keep);
}
