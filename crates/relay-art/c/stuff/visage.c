#include <float.h>
#include "stuff/visage.h"
#include "stuff/luck.h"

const char *const visage_marks[VISAGE_MARKS] = {"face.x", "face.y", "face.z", "face.lip", "face.lid", "face.ear"};

/// `n`: the way out of the skin it lies on.
typedef struct { V3 a, b; float wide[2], much; V3 n; } Stroke;
LIST(Stroke, Strokes);
/// Strokes and, for each small block of space, those that come near it.
struct VisageStrokes { Strokes all; V3 lo; size_t n[3]; Ids from, of; };
#define BLOCK 0.2f

static float ease(float x) { x = fwithin(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static Box3 round_it(const Stroke *s) {
    float m = fmost(s->wide[0], s->wide[1]) * 0.5f + 0.16f;
    Box3 b;
    for (int k = 0; k < 3; k++) { b.lo.c[k] = fleast(s->a.c[k], s->b.c[k]) - m; b.hi.c[k] = fmost(s->a.c[k], s->b.c[k]) + m; }
    return b;
}
static void blocks_of(const VisageStrokes *s, const Stroke *one, size_t from[3], size_t to[3]) {
    Box3 b = round_it(one);
    for (int k = 0; k < 3; k++) {
        from[k] = place((double)((b.lo.c[k] - s->lo.c[k]) / BLOCK));
        to[k] = place((double)((b.hi.c[k] - s->lo.c[k]) / BLOCK));
        if (from[k] > s->n[k] - 1) from[k] = s->n[k] - 1;
        if (to[k] > s->n[k] - 1) to[k] = s->n[k] - 1;
    }
}
static void laid_out(Mem *m, VisageStrokes *s) {
    if (!s->all.n) { PUSH(m, s->from, 0); return; }
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < s->all.n; i++) { Box3 b = round_it(&AT(s->all, i)); for (int k = 0; k < 3; k++) { lo.c[k] = fleast(lo.c[k], b.lo.c[k]); hi.c[k] = fmost(hi.c[k], b.hi.c[k]); } }
    s->lo = lo;
    for (int k = 0; k < 3; k++) s->n[k] = place((double)((hi.c[k] - lo.c[k]) / BLOCK)) + 1;
    // A head is some 30 cm: 150 blocks each way.
    if (s->n[0] > 4096 || s->n[1] > 4096 || s->n[2] > 4096) give_up("hairs drawn far off their face");
    SIZED(m, s->from, s->n[0] * s->n[1] * s->n[2] + 1);
    FILL(s->from, 0);
    size_t a[3], b[3];
    for (size_t i = 0; i < s->all.n; i++) {
        blocks_of(s, &AT(s->all, i), a, b);
        for (size_t z = a[2]; z <= b[2]; z++) for (size_t y = a[1]; y <= b[1]; y++) for (size_t x = a[0]; x <= b[0]; x++) AT(s->from, (z * s->n[1] + y) * s->n[0] + x + 1)++;
    }
    for (size_t i = 1; i < s->from.n; i++) AT(s->from, i) += AT(s->from, i - 1);
    Ids next = {0};
    SIZED(m, next, s->from.n);
    copy(next.p, s->from.p, s->from.n * sizeof *next.p);
    SIZED(m, s->of, AT(s->from, s->from.n - 1));
    for (size_t i = 0; i < s->all.n; i++) {
        blocks_of(s, &AT(s->all, i), a, b);
        for (size_t z = a[2]; z <= b[2]; z++) for (size_t y = a[1]; y <= b[1]; y++) for (size_t x = a[0]; x <= b[0]; x++) {
            uint32_t *to = &AT(next, (z * s->n[1] + y) * s->n[0] + x);
            AT(s->of, *to) = (uint32_t)i;
            ++*to;
        }
    }
}
size_t visage_drawn(const VisageStrokes *s) { return s->all.n; }
float visage_stroke_at(const VisageStrokes *s, V3 q, float px) {
    size_t c[3];
    for (int k = 0; k < 3; k++) {
        float x = floorf((q.c[k] - s->lo.c[k]) / BLOCK);
        // What is no number is in the first block, as the Rust's cast has it.
        if (x < 0.f || x >= (float)s->n[k] || !s->n[k]) return 0.f;
        c[k] = place((double)x);
    }
    size_t at = (c[2] * s->n[1] + c[1]) * s->n[0] + c[0];
    float open = 1.f;
    for (uint32_t i = AT(s->from, at), end = AT(s->from, at + 1); i < end; i++) {
        const Stroke *o = &AT(s->all, AT(s->of, i));
        V3 d = sub(o->b, o->a), v = sub(q, o->a);
        float t = fwithin(dot(v, d) / at_least(dot(d, d), 1e-9f), 0.f, 1.f);
        // Few triangles cut across the round of the skin: what lies over or under them is on them.
        V3 w = sub(v, mul(d, t));
        float off = len(sub(w, mul(o->n, dot(w, o->n) * 0.97f))), broad = o->wide[0] + (o->wide[1] - o->wide[0]) * t;
        // A hair thinner than a pixel covers a share of it.
        float r = fmost(broad / 2.f, px * 0.5f), on = fwithin((r + px * 0.5f - off) / px, 0.f, 1.f) * (broad / 2.f / r) * o->much;
        open *= 1.f - at_most(on, 1.f);
    }
    return 1.f - open;
}

// ---- drawing them
#define DIE(i, k) noise_unit(noise_hash(i, k, 5, seed))
static void brows(Mem *m, const RDrawn *d, const GrowthGround *g, Strokes *all) {
    const float much = (float)d->much, masc = (float)d->masc, length = (float)d->long_;
    const uint32_t seed = d->seed;
    const V3 up = v3(0.f, -0.12f, 1.f);
    for (int left = 1; left >= 0; left--) {
        const float side = left ? 1.f : -1.f;
        for (int32_t n_ = 0, many = to_i32(640.f * much * (0.7f + 0.5f * masc)); n_ < many; n_++) {
            const int32_t i = plus(n_, left ? 0 : 5000);
            // More of them toward the middle of its length, fewest at its ends.
            float t = fwithin(DIE(i, 1) + 0.25f * (DIE(i, 2) - 0.5f), 0.f, 1.f), u = DIE(i, 3) * 2.f - 1.f;
            u = u * (0.75f + 0.35f * DIE(i, 4));
            // Its beginning is loose: hairs thin out toward the nose.
            if (DIE(i, 9) > 0.25f + 0.75f * ease(t / 0.16f + 0.1f * DIE(i, 10))) continue;
            V3 a = add(growth_brow_at(g, t, masc), mul(up, u * growth_brow_wide(t, masc)));
            V3 on = unit(sub(growth_brow_at(g, t + 0.04f, masc), growth_brow_at(g, t - 0.04f, masc)));
            // Up beside the nose, then along; those over the line bend down to it and those under it up.
            float rise = 0.80f * (1.f - ease(t / 0.36f)) - 0.10f - 0.52f * u * ease(t / 0.3f) + 0.35f * (DIE(i, 5) - 0.5f);
            float l = (0.62f + 0.38f * ease(t / 0.4f) - 0.25f * ease((t - 0.7f) / 0.3f)) * (0.75f + 0.5f * DIE(i, 6)) * (0.85f + 0.2f * masc) * length;
            float bent = rise - 0.28f - 0.1f * u, half = l * 0.5f;
            V3 b = add(a, add(mul(on, cosf(rise) * half), mul(up, sinf(rise) * half))), c = add(b, add(mul(on, cosf(bent) * half), mul(up, sinf(bent) * half)));
            V3 p[4] = {growth_front(g, a), growth_front(g, b), growth_front(g, c), growth_out(g, b)};
            for (int k = 0; k < 4; k++) p[k].c[0] *= side;
            float w = 0.019f * (0.75f + 0.5f * DIE(i, 7)), dark = 0.60f + 0.40f * DIE(i, 8);
            PUSH(m, *all, (Stroke){p[0], p[1], {w, w * 0.9f}, dark, p[3]});
            PUSH(m, *all, (Stroke){p[1], p[2], {w * 0.9f, w * 0.3f}, dark, p[3]});
        }
    }
}
static float thick_scalp(V3 q, V3 o) { return growth_scalp(q, o.c[2]); }
static float thick_beard(V3 q, V3 o) { return growth_beard(q, o.c[0], o.c[2]); }
static float thick_moles(V3 q, V3 o) { return q.c[2] < 5.f && q.c[2] > -15.f && q.c[1] < 2.f && o.c[0] > 1.4f && o.c[1] > 2.2f ? 0.22f : 0.f; }
static void hairs(Mem *m, const RDrawn *d, const GrowthGround *g, bool head, Strokes *all) {
    const uint32_t seed = d->seed;
    GrowthSpots s = growth_strewn(m, g, (head ? 110.f : 85.f) * at_most((float)d->much, 1.f), seed, head ? thick_scalp : thick_beard);
    for (size_t k = 0; k < s.n; k++) {
        GrowthSpot x = AT(s, k);
        float l = (float)d->long_ * (0.6f + 0.8f * DIE(x.own, 11)), turn = 0.9f * (luck_of(seed, (uint32_t)x.own, 12) - 0.5f);
        // Laid flat on the skin from its root, turned a little off the way it should go.
        V3 way = growth_way(x.at, head), flat = unit(sub(way, mul(x.out, dot(way, x.out)))), lies = add(mul(flat, cosf(turn)), mul(cross(x.out, flat), sinf(turn)));
        float w = (head ? 0.014f : 0.021f) * (0.75f + 0.5f * DIE(x.own, 13));
        PUSH(m, *all, (Stroke){x.at, add(x.at, mul(lies, l)), {w, w * 0.45f}, 0.7f + 0.3f * DIE(x.own, 14), x.out});
    }
}
static float square(float x) { return x * x; }
static void moles(Mem *m, const RDrawn *d, const GrowthGround *g, Strokes *all) {
    const uint32_t seed = d->seed;
    GrowthSpots s = growth_strewn(m, g, 0.10f * (float)d->much, seed, thick_moles);
    for (size_t k = 0; k < s.n; k++) {
        GrowthSpot x = AT(s, k);
        float r = DIE(x.own, 21), w = 0.055f + 0.15f * (r * square(square(r)));
        PUSH(m, *all, (Stroke){x.at, add(x.at, v3(0.01f, 0.f, 0.02f)), {w, w}, 0.28f + 0.52f * square(DIE(x.own, 22)), x.out});
    }
}
const VisageStrokes *visage_strokes(Mem *m, const RDrawn *said, const GrowthGround *g) {
    // A recipe asks for 0 to about 1; what asks for a million hairs would be drawing them for hours.
    const RDrawn held = {.what = said->what, .much = within(said->much, 0., 8.), .long_ = said->long_, .masc = within(said->masc, -2., 4.), .seed = said->seed, .cm = said->cm}, *d = &held;
    size_t cap = 0;
    VisageStrokes *s = mem_grow(m, NULL, &cap, 1, sizeof *s);
    switch (d->what) {
        case VISAGE_WHAT_BROW: brows(m, d, g, &s->all); break;
        case VISAGE_WHAT_STUBBLE: hairs(m, d, g, false, &s->all); break;
        case VISAGE_WHAT_SCALP: hairs(m, d, g, true, &s->all); break;
        case VISAGE_WHAT_MOLES: moles(m, d, g, &s->all); break;
    }
    laid_out(m, s);
    return s;
}

// ---- asked for every pixel
static float read(Floats of, const Round *r) { return AT(of, r->v[0]) * r->w[0] + AT(of, r->v[1]) * r->w[1] + AT(of, r->v[2]) * r->w[2]; }
void visage_run(const RVisage *v, const GrowthGround *g, const VisageStrokes *strokes, const Floats marks[VISAGE_MARKS], Rounds of, float px, Floats out) {
    FILL(out, 0.f);
    for (int k = 0; k < VISAGE_MARKS; k++) if (!marks[k].n) return;
    typedef struct { float at[3], r[3], much; } Egg;
    Egg eggs[32];
    size_t many = v->is == VISAGE_EGGS ? v->eggs.n : 0;
    if (many > 32) give_up("more eggs on a face than any has");
    for (size_t e = 0; e < many; e++) {
        const REgg *o = &AT(v->eggs, e);
        for (int k = 0; k < 3; k++) { SPOT(eggs, e).at[k] = (float)o->c[k]; SPOT(eggs, e).r[k] = (float)o->c[k + 3]; }
        SPOT(eggs, e).much = (float)o->c[6];
    }
    const bool brow = v->is == VISAGE_DRAWN && v->drawn.what == VISAGE_WHAT_BROW;
    const float cm = v->is == VISAGE_DRAWN ? px / (float)v->drawn.cm : 0.f;
    if (v->is == VISAGE_DRAWN && !strokes) give_up("hairs of a face that nobody drew");
    if ((v->is == VISAGE_BROW || brow) && !g) give_up("a brow on no head");
    for (size_t i = 0; i < of.n; i++) {
        const Round *r = &AT(of, i);
        V3 q = v3(read(marks[0], r), read(marks[1], r), read(marks[2], r));
        float o = 0.f;
        switch (v->is) {
            case VISAGE_EGGS:
                o = -0.f;
                for (size_t e = 0; e < many; e++) {
                    const Egg *x = &eggs[e];
                    float d = square((fabsf(q.c[0]) - x->at[0]) / x->r[0]) + square((q.c[1] - x->at[1]) / x->r[1]) + square((q.c[2] - x->at[2]) / x->r[2]);
                    o += d < 1.f ? (1.f - d) * (1.f - d) * x->much : 0.f;
                }
                o = fwithin(o, 0.f, 1.f);
                break;
            case VISAGE_LIP: o = read(marks[3], r); break;
            case VISAGE_LID: o = read(marks[4], r) + (q.c[2] < 0.05f * (fabsf(q.c[0]) - 3.2f) - 0.05f ? 10.f : 0.f); break;
            case VISAGE_EAR: o = read(marks[5], r); break;
            case VISAGE_BROW: o = growth_brow(g, q, (float)v->brow); break;
            case VISAGE_BEARD: o = growth_beard(q, read(marks[3], r), read(marks[5], r)); break;
            case VISAGE_SCALP: o = growth_scalp(q, read(marks[5], r)); break;
            case VISAGE_DRAWN:
                // A long triangle cuts under the round of the temple by more than a brow is wide there: what is drawn on the skin is
                // asked for at the skin over the place.
                if (brow && q.c[1] < -3.5f && q.c[2] > 0.f && q.c[2] < 4.5f) q = growth_onto(g, q);
                o = visage_stroke_at(strokes, q, cm);
                break;
        }
        AT(out, i) = o;
    }
}
