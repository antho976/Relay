// A stream where it goes down: the stones about its lips, its feet and its shores, and its water from a lip to where it lands. Water leaves
// a lip as fast as it came, falls as anything does, is met by the ground and by the stones that stand in its way, and goes on over them;
// what was thrown lies in torn sheets before it. The C of src/world/spill.rs.
#include "world/course.h"

/// How high a stone's top is over a place, where it is over it at all.
static bool top_of(const Boulder *s, V2 p, float *z) {
    float x = p.c[0] - s->at.c[0], y = p.c[1] - s->at.c[1], sn = sinf(s->yaw), cs = cosf(s->yaw), e = squaref((cs * x + sn * y) / s->half.c[0]) + squaref((cs * y - sn * x) / s->half.c[1]);
    if (!(e < 0.9f)) return false;
    *z = s->at.c[2] + s->half.c[2] * 0.93f * sqrtf(1.f - e * e);
    return true;
}
enum { STONES = 2600 };                     // few enough that they never outweigh the land they lie on
typedef struct { Mem *m; const Course *c; Rolls d; Boulders *out; size_t was; } Laying;
static float drawn(Laying *q, float a, float b) { return (float)rolls_from(&q->d, (double)a, (double)b); }
static float draw(Laying *q, double a, double b) { return (float)rolls_from(&q->d, a, b); }
static void lay(Laying *q, float s, float x, float z, float r, float tall, float wet) {
    V2 p = course_across(q->c, s, x * course_half(q->c, s)); Boulder b = {.at = v3(p.c[0], p.c[1], z), .wet = wet};
    b.half.c[0] = r * draw(q, 0.85, 1.25);
    b.half.c[1] = r * draw(q, 0.75, 1.1);
    b.half.c[2] = mostf(r * draw(q, 0.55, 0.9), tall);
    b.yaw = draw(q, 0., TAU64);
    b.kind = (uint8_t)rolls_below(&q->d, 6);
    PUSH(q->m, *q->out, b);
}
/// The stones of one stream. `much`: 1 is a usual lot.
void spill_stones(Mem *m, const Course *c, const Ground *g, float much, uint32_t seed, Boulders *out) {
    Laying q = {.m = m, .c = c, .d = rolls_new(seed, 0x5707), .out = out, .was = out->n}; float w = c->width, long_ = course_long(c), s;
    for (size_t k = 0; k < c->leaps.n; k++) {
        const Leap *l = &c->leaps.p[k]; float h = course_half(c, l->at), high = l->high, up = course_flat(c, l->at, k), down = course_flat(c, l->at + l->run, k + 1);
        // Great ones on both sides, which the stream could not move: it goes between them.
        for (int j = 0; j < 2; j++) for (int i = 0; i < 3; i++) {
            float side = j ? 1.f : -1.f, r = withinf(0.42f * high, 0.11f * w, 0.30f * w) * drawn(&q, 0.75f, 1.3f) * withinf(much, 0.4f, 1.4f);
            // The first as high as the fall, where its end would hang in the air.
            if (!i) { float x = side * drawn(&q, 1.02f, 1.10f); lay(&q, l->at + l->run + 0.1f * high, x, down + 0.45f * high, mostf(r, 0.15f * w), 0.68f * high, up + 0.04f * w); continue; }
            s = l->at + l->run * 0.5f + high * drawn(&q, -0.35f, 0.7f) + w * ((float)i - 1.f) * 0.10f;
            float x = side * drawn(&q, 1.02f, 1.20f + 0.10f * (float)i), z = down + high * drawn(&q, 0.10f, 0.80f);
            lay(&q, s, x, z, r, 0.f, up);
        }
        // Some stand in its lip and part it, some are ledges it falls on, and more lie where it lands.
        static const struct { float per, odds, from, to, z[2], sizes[2]; } LOTS[] = {{0.24f, 0.60f, 0.00f, 0.10f, {-0.45f, -0.05f}, {0.05f, 0.10f}}, {0.22f, 0.75f, 0.05f, 0.30f, {-0.70f, -0.45f}, {0.08f, 0.15f}}, {0.15f, 0.85f, 0.40f, 1.00f, {-1.05f, -0.98f}, {0.05f, 0.13f}}};
        for (size_t j = 0; j < COUNT(LOTS); j++) {
            __auto_type o = LOTS[j]; size_t many = place((double)withinf(roundf((2.f * h / (o.per * w)) * much), 0.f, 12.f));
            for (size_t i = 0; i < many; i++) {
                float luck = (float)NEXT(q.d), x = drawn(&q, 0.1f, 0.9f), r, at;
                x = (((float)i + x) / (float)many * 2.f - 1.f) * 1.02f;
                r = leastf(w * drawn(&q, o.sizes[0], o.sizes[1]), high * 0.40f + 0.06f);
                s = l->at + l->run * 0.5f + (0.5f * high + 0.22f * w) * drawn(&q, o.from, o.to);
                at = up + mostf(o.z[0], -1.f) * high + (o.z[1] - o.z[0]) * high * (float)NEXT(q.d) - r * (o.z[0] < -0.9f ? 0.25f : 0.45f);
                if (luck < o.odds) lay(&q, s, x, at, r, 0.f, up + 0.05f * w);
            }
        }
    }
    // Along its course: most by its shores, a few in the middle of it.
    for (s = w * 0.6f; s < long_ - w * 0.3f;) {
        float near = 3.40282347e38f, r, level, at; double x;
        s += w * draw(&q, 0.18, 0.75) / mostf(much, 0.05f);
        for (size_t i = 0; i < c->leaps.n; i++) near = leastf(near, fabsf(s - c->leaps.p[i].at) - c->leaps.p[i].high * 0.6f);
        if (near < w * 0.35f) continue;
        if (NEXT(q.d) < 0.24) x = FROM(q.d, -0.6, 0.6);
        else { x = FROM(q.d, 0.70, 1.22); x *= NEXT(q.d) < 0.5 ? -1. : 1.; }
        r = w * (0.022f + 0.085f * raisedf((float)NEXT(q.d), 3));
        level = course_flat(c, s, course_after(c, s));
        at = level - r * draw(&q, -0.15, 0.55);
        lay(&q, s, (float)x, at, r, 0.f, level + 0.05f + r * 0.25f);
    }
    // And pebbles where it dropped them, in banks.
    for (s = 0.f; s < long_ && out->n - q.was < STONES;) {
        s += 0.11f / mostf(much, 0.05f) * mostf(long_ / 160.f, 1.f);
        float side = NEXT(q.d) < 0.5 ? -1.f : 1.f, bank = noise2(s / (w * 1.1f), side * 3.1f, 0.4f, seed ^ 77), luck = (float)NEXT(q.d), off = draw(&q, -0.10, 0.24) * (1.f + mostf(bank, 0.f)), r = 0.025f + 0.11f * raisedf((float)NEXT(q.d), 4);
        V2 p = course_across(c, s, side * (course_half(c, s) + off * w)); float yaw = draw(&q, 0., TAU64), flat = draw(&q, 0.45, 0.8), wide_ = draw(&q, 0.7, 1.); uint8_t kind = (uint8_t)(6 + rolls_below(&q.d, 4));
        if (luck > 0.42f + 0.75f * bank) continue;
        PUSH(m, *out, (Boulder){v3(p.c[0], p.c[1], ground_at(g, (double)p.c[0], (double)p.c[1]) + r * 0.22f), v3(r, r * wide_, r * flat), yaw, course_flat(c, s, course_after(c, s)) + 0.10f, kind});
    }
}

/// One of a few stones within one metre each way, its triangles and how its points look: six broken ones, and four that water rounded.
typedef struct { uint8_t kind; uint32_t fine; V3s p, n; Tris t; } Shape_;
LIST(Shape_, Shapes_);
static Why shape_of(Mem *m, Shape_ *o, unsigned threads) {
    if (o->kind < 6) {
        RRock r = {.size = d3(2., 2., 2.), .kind = recipe_words("boulder"), .seed = 11 + (uint64_t)o->kind * 7, .rough = 0.45, .fine = o->fine}; Mesh q; Why why = rock_mesh(m, &r, threads, &q);
        if (why) return why;
        q = mesh_triangulate(m, &q);
        for (size_t i = 0; i < q.at.n; i++) PUSH(m, o->p, v3(q.at.p[i].c[0], q.at.p[i].c[1], q.at.p[i].c[2] - 1.f));
        for (size_t i = 0; i + 2 < q.corners.n; i += 3) PUSH(m, o->t, (Tri){{q.corners.p[i], q.corners.p[i + 1], q.corners.p[i + 2]}});
    } else {
        // Eight sides, each in four, and those in four again.
        static const V3 SIX[] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{-1.f, 0.f, 0.f}}, {{0.f, -1.f, 0.f}}, {{0.f, 0.f, 1.f}}, {{0.f, 0.f, -1.f}}};
        for (size_t i = 0; i < 6; i++) PUSH(m, o->p, SIX[i]);
        for (uint32_t i = 0; i < 4; i++) { PUSH(m, o->t, (Tri){{i, (i + 1) % 4, 4}}); PUSH(m, o->t, (Tri){{(i + 1) % 4, i, 5}}); }
        for (int round = 0; round < (o->fine > 12 ? 2 : 1); round++) {
            Edges had = {0}; size_t first = o->p.n; Tris t = {0};
            for (size_t i = 0; i < o->t.n; i++) {
                const uint32_t *v = o->t.p[i].v; uint32_t mid[3];
                for (int k = 0; k < 3; k++) {
                    uint32_t a = v[k], b = v[(k + 1) % 3], lo = a < b ? a : b, hi = a < b ? b : a; size_t j = 0;
                    while (j < had.n && (had.p[j].v[0] != lo || had.p[j].v[1] != hi)) j++;
                    if (j == had.n) { V3 p = unit(add(AT(o->p, a), AT(o->p, b))); PUSH(m, had, (Edge){{lo, hi}}); PUSH(m, o->p, p); }
                    mid[k] = (uint32_t)(first + j);
                }
                PUSH(m, t, (Tri){{v[0], mid[0], mid[2]}}); PUSH(m, t, (Tri){{mid[0], v[1], mid[1]}}); PUSH(m, t, (Tri){{mid[2], mid[1], v[2]}}); PUSH(m, t, (Tri){{mid[0], mid[1], mid[2]}});
            }
            o->t = t;
        }
        for (size_t i = 0; i < o->p.n; i++) { V3 *q = &o->p.p[i]; *q = mul(*q, 1.f + 0.30f * noise_smooth(add(mul(*q, 0.9f), v3((float)o->kind * 5.3f, 0.4f, 0.2f)), 5, (Wrap){0})); }
    }
    SIZED(m, o->n, o->p.n); FILL(o->n, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < o->t.n; i++) {
        const uint32_t *t = o->t.p[i].v; V3 a = AT(o->p, t[0]), k = cross(add(AT(o->p, t[1]), mul(a, -1.f)), add(AT(o->p, t[2]), mul(a, -1.f)));
        for (int j = 0; j < 3; j++) o->n.p[t[j]] = add(o->n.p[t[j]], k);
    }
    return NULL;
}
/// All stones of a land's streams as one mesh, coarser with `level`.
Why spill_pile(Mem *m, Boulders all, uint8_t level, unsigned threads, Mesh *out) {
    static const float LEAST[] = {0.f, 0.07f, 0.18f, 0.4f, 0.7f}; Shapes_ made = {0}; V3s p = {0}, n = {0}; Tris t = {0}; Floats wet = {0}, none = {0}, also = {0}, wear = {0}, soft = {0}; V2s uv = {0}; Why why;
    for (size_t i = 0; i < all.n; i++) {
        const Boulder *s = &all.p[i]; float r = s->half.c[0]; size_t j = 0;
        if (!(r > SPOT(LEAST, level < 4 ? level : 4))) continue;
        uint32_t fine = s->kind >= 6 ? (r > 0.06f && !level ? 16 : 12) : (r > 0.7f ? 34 : r > 0.3f ? 24 : 15) >> (level ? 1 : 0), first = (uint32_t)p.n;
        if (fine < 12) fine = 12;
        while (j < made.n && (made.p[j].kind != s->kind || made.p[j].fine != fine)) j++;
        if (j == made.n) { Shape_ o = {.kind = s->kind, .fine = fine}; if ((why = shape_of(m, &o, threads))) return why; PUSH(m, made, o); }
        const Shape_ *o = &made.p[j]; float sn = sinf(s->yaw), cs = cosf(s->yaw);
#define TURN(v) v3(cs * (v).c[0] - sn * (v).c[1], sn * (v).c[0] + cs * (v).c[1], (v).c[2])
        for (size_t k = 0; k < o->p.n; k++) {
            V3 a = o->p.p[k], b = o->n.p[k];
            for (int c = 0; c < 3; c++) { a.c[c] = a.c[c] * s->half.c[c]; b.c[c] = b.c[c] / s->half.c[c]; }
            a = add(s->at, TURN(a));
            PUSH(m, p, a);
            PUSH(m, n, unit(TURN(b)));
            PUSH(m, wet, 1.f - grid_smoothstep(s->wet - 0.06f, s->wet + 0.16f, a.c[2] + 0.10f * noise_smooth(mul(a, 2.3f), 9, (Wrap){0})));
        }
#undef TURN
        for (size_t k = 0; k < o->t.n; k++) { const uint32_t *v = o->t.p[k].v; PUSH(m, t, (Tri){{v[0] + first, v[1] + first, v[2] + first}}); }
    }
    *out = mesh_of_tris(m, p, t);
    SIZED(m, uv, t.n * 3); FILL(uv, uv2(0.f, 0.f));
    floats_to(m, &wear, t.n, 0.f);
    floats_to(m, &soft, t.n, 1.f);
    floats_to(m, &none, p.n, 0.f);
    floats_to(m, &also, p.n, 0.f);
    set_v2(m, out, "uv", BY_CORNER, uv);
    set_f32(m, out, "wear", BY_FACE, wear);
    set_f32(m, out, "soft", BY_FACE, soft);
    set_v3(m, out, "normal", BY_POINT, n);
    set_f32(m, out, "mark:own_r", BY_POINT, none);
    set_f32(m, out, "mark:own_g", BY_POINT, also);
    set_f32(m, out, "mark:own_b", BY_POINT, wet);
    return NULL;
}

typedef struct { const Ground *g; Boulders near; } Under;
static float under(const Under *q, float x, float y) { float o = ground_at(q->g, (double)x, (double)y), z; for (size_t i = 0; i < q->near.n; i++) if (top_of(&q->near.p[i], uv2(x, y), &z)) o = mostf(o, z); return o; }
/// One leap from side to side: its threads, each where it leaves the lip and where it lands along the stream, and whether water goes there at all.
Spill spill_of(Mem *m, const Course *c, const Ground *g, size_t k, Floats xs, Floats after, uint32_t seed) {
    const Leap *l = &AT(c->leaps, k); float w = c->width, high = l->high; V2 way = course_way(c, l->at + l->run), mid = course_place(c, l->at); Under u = {.g = g}; Flecks path = {0}; Floats run = {0};
    Spill o = {.n = xs.n, .seed = seed ^ ((uint32_t)k * 101), .way = way, .high = high};
    for (size_t i = 0; i < g->stones.n; i++) { const Boulder *s = &g->stones.p[i]; if (s->kind < 6 && hypotf(s->at.c[0] - mid.c[0], s->at.c[1] - mid.c[1]) < w * 2.2f + high * 2.f) PUSH(m, u.near, *s); }
    for (size_t j = 0; j < xs.n; j++) {
        // Where the lip is on its side of the stream: no lip is a straight line across.
        float x = xs.p[j], reach = c->ragged * 1.7f + 0.01f, s0 = l->at + reach;
#define ACROSS(s) course_across(c, s, x * course_half(c, s) * COURSE_OVER)
        for (int i = 0; i <= 40; i++) { float s = l->at - reach + 2.f * reach * (float)i / 40.f; if (s + course_shift(c, ACROSS(s)) >= l->at) { s0 = s; break; } }
        s0 = mostf(s0, AT(after, j) + 0.02f * w);
        float z0 = course_flat(c, s0, k); V2 q0 = ACROSS(s0);
#undef ACROSS
#define N(a, b) noise2(a, b, 0.3f, o.seed)
        bool blocked = under(&u, q0.c[0], q0.c[1]) > z0 - 0.01f * w || fabsf(x) * COURSE_OVER > 1.02f + 0.10f * N(s0 * 0.7f, 3.3f);
        float fast = 0.75f + 0.35f * sqrtf(high) + 0.55f * N((float)j * 0.23f, 0.7f), ds = withinf(high / 60.f, 0.01f, 0.2f), t = 0.f, gone = 0.f;
#undef N
        V3 v = v3(way.c[0] * fast, way.c[1] * fast, 0.f), p = v3(q0.c[0], q0.c[1], z0);
        path.n = run.n = 0;
        PUSH(m, path, (Fleck){p, t, 0.f});
        for (int i = 0; i < 600; i++) {
            if (p.c[2] <= course_flat(c, s0 + gone, k + 1) + 1e-3f) break;
            float dt = ds / mostf(sqrtf(dot(v, v)), 0.5f), hard = 0.f;
            t += dt;
            v.c[2] -= 9.81f * dt;
            V3 q = add(p, mul(v, dt)); float top = under(&u, q.c[0], q.c[1]) + 0.02f;
            if (!blocked && q.c[2] < top) {
                if (top > p.c[2] + 0.10f + 0.05f * w) blocked = true;
                else {
                    float e = 0.05f + 0.01f * w, sx = (under(&u, q.c[0] + e, q.c[1] + 0.f) - under(&u, q.c[0] - e, q.c[1] - 0.f)) / (2.f * e), sy = (under(&u, q.c[0] + 0.f, q.c[1] + e) - under(&u, q.c[0] - 0.f, q.c[1] - e)) / (2.f * e); V3 up = unit(v3(-sx, -sy, 1.f)); float into = -dot(v, up), on;
                    if (into > 0.f) { hard = into; v = mul(add(v, mul(up, into * 1.08f)), 0.86f); }
                    // It never lies still on a ledge.
                    on = v.c[0] * way.c[0] + v.c[1] * way.c[1];
                    if (on < 0.8f) v = add(v, v3(way.c[0] * (0.8f - on), way.c[1] * (0.8f - on), 0.f));
                    q.c[2] = top;
                }
            }
            gone += mostf((q.c[0] - p.c[0]) * way.c[0] + (q.c[1] - p.c[1]) * way.c[1], 0.f);
            if (gone > high * 1.1f + w * 0.6f) v = v3(0.f, 0.f, leastf(v.c[2], -0.5f));
            p = q;
            PUSH(m, path, (Fleck){p, t, hard});
        }
        LAST(path).p.c[2] = course_flat(c, s0 + gone, k + 1);
        // At places as far from each other down it.
        PUSH(m, run, 0.f);
        for (size_t i = 0; i + 1 < path.n; i++) { V3 e = add(path.p[i + 1].p, mul(path.p[i].p, -1.f)); float r = run.p[i] + sqrtf(dot(e, e)); PUSH(m, run, r); }
        float long_ = mostf(LAST(run), 1e-6f);
        for (size_t i = 0, a = 0; i < SPILL_DOWN; i++) {
            float to = long_ * (float)i / (float)(SPILL_DOWN - 1), f, hard = 0.f;
            while (a + 2 < path.n && run.p[a + 1] < to) a++;
            size_t b = lower_n(a + 1, path.n - 1); Fleck e = path.p[a], d = path.p[b];
            f = withinf((to - run.p[a]) / mostf(run.p[b] - run.p[a], 1e-6f), 0.f, 1.f);
            for (size_t h = a < 4 ? 0 : a - 4; h <= a; h++) hard = mostf(hard, path.p[h].hard);
            PUSH(m, o.at, (Fleck){add(e.p, mul(add(d.p, mul(e.p, -1.f)), f)), e.t + (d.t - e.t) * f, hard});
        }
        PUSH(m, o.from, s0);
        PUSH(m, o.to, s0 + gone);
        PUSH(m, o.wet, blocked ? 0.f : 1.f);
    }
    // It is one sheet: what one thread does its neighbours do a little too.
    for (int round = 0; round < 2; round++) {
        Flecks t = {0}; Floats wet = {0};
        SIZED(m, t, o.at.n); copy(t.p, o.at.p, t.n * sizeof(Fleck));
        SIZED(m, wet, o.wet.n); copy(wet.p, o.wet.p, wet.n * sizeof(float));
        for (size_t j = 1; j + 1 < xs.n; j++) {
            for (size_t i = j * SPILL_DOWN; i < (j + 1) * SPILL_DOWN; i++) {
                const Fleck *a = &AT(t, i - SPILL_DOWN), *b = &AT(t, i), *d = &AT(t, i + SPILL_DOWN); Fleck *r = &AT(o.at, i);
                for (int e = 0; e < 3; e++) r->p.c[e] = (a->p.c[e] + 2.f * b->p.c[e] + d->p.c[e]) / 4.f;
                r->t = (a->t + 2.f * b->t + d->t) / 4.f;
            }
            o.wet.p[j] = (wet.p[j - 1] + 2.f * wet.p[j] + wet.p[j + 1]) / 4.f;
        }
    }
    return o;
}
static Fleck along(const Fleck *a, const Fleck *b, float e) { return (Fleck){add(mul(a->p, 1.f - e), mul(b->p, e)), a->t * (1.f - e) + b->t * e, mostf(a->hard, b->hard)}; }
static Fleck spill_at(const Spill *s, float y, float u) {
    size_t a = lower_n(place((double)y), s->n - 2) , k; float i = withinf(u, 0.f, 1.f) * (float)(SPILL_DOWN - 1), b = y - (float)a, e;
    k = lower_n(place((double)i), SPILL_DOWN - 2);
    e = i - (float)k;
    const Fleck *t = &AT(s->at, a * SPILL_DOWN + k), *o = &AT(s->at, (a + 1) * SPILL_DOWN + k); Fleck p = along(t, t + 1, e), q = along(o, &AT(s->at, (a + 1) * SPILL_DOWN + k + 1), e);
    return along(&p, &q, b);
}
/// The clear water of it `u` of the way down thread `j`: where it is, and how white.
V3 spill_clear(const Spill *s, size_t j, float u, float *white) {
    Fleck d = spill_at(s, (float)j, u);
    *white = AT(s->wet, j) * (0.10f + 0.55f * grid_smoothstep(0.05f, 0.6f, u) + 0.4f * leastf(d.hard / 4.f, 1.f));
    return d.p;
}
/// The white of it: sheets one before the other, torn, that run out over the water they fall into.
void spill_white(const Spill *s, Sheet *to, float wide_, float less) {
    static const float LOTS[3][2] = {{1.f, 0.f}, {0.97f, 0.05f}, {0.92f, 0.12f}}; size_t across = upper_n(place((double)(withinf(wide_ / 0.16f, 17.f, 57.f) / less)), 7) | 1, rows = upper_n(place((double)(withinf(s->high / 0.09f, 12.f, 60.f) / less)), 6), more = upper_n(rows / 4, 2); float over = (float)more, high = s->high;
#define N(a, b, k) noise2(a, b, (float)(k) * 1.7f + 0.3f, s->seed ^ 0xFA)
    for (uint32_t k = 0; k < (less > 2.f ? 1 : 3); k++) {
        uint32_t first = (uint32_t)to->p.n; float narrow_ = LOTS[k][0], off = LOTS[k][1];
        for (size_t i = 0; i < rows + more; i++) {
            float u = (float)i / (float)(rows - 1), past = mostf(((float)i - (float)(rows - 1)) / over, 0.f);
            for (size_t j = 0; j < across; j++) {
                float x = (float)j / (float)(across - 1) * 2.f - 1.f, y = withinf((x * narrow_ + 1.f) / 2.f * (float)(s->n - 1), 0.f, (float)(s->n - 1)); Fleck d = spill_at(s, y, u); size_t a = lower_n(place((double)y), s->n - 2);
                float wet = AT(s->wet, a) + (AT(s->wet, a + 1) - AT(s->wet, a)) * (y - (float)a), m = x * wide_ / 2.f, loose = grid_smoothstep(0.02f, 0.35f, u);
                // Before the clear water, swelling as it goes; thrown up a little where it lands.
                float swell = 0.012f + loose * sqrtf(high) * (off + 0.05f * mostf(N(m * 1.1f, d.t * 3.1f, k + 1) + 0.6f * N(m * 3.1f, d.t * 7.f, k + 5), -0.4f)), run = past * (0.35f + 0.22f * high + 0.25f * N(m * 0.9f, 4.4f, k + 9));
                float rise = past > 0.f ? 0.10f * sqrtf(high) * sinf((float)PI64 * leastf(past, 1.f)) * mostf(0.6f + 0.6f * N(m * 2.3f, past * 2.f, k + 13), 0.f) : 0.f;
                V3 p = v3(d.p.c[0] + s->way.c[0] * (swell + run), d.p.c[1] + s->way.c[1] * (swell + run), d.p.c[2] + swell * 0.35f + rise + 0.015f);
                // Thick in some places from the lip to the foot, thin in others; more of it below and where rock met it.
                float thick = 0.62f + 0.48f * N(m * 0.8f, d.t * 0.5f, k + 21) + 0.22f * N(m * 2.6f, d.t * 0.9f, k + 25), there = thick * (0.04f + 0.96f * grid_smoothstep(0.02f, 0.42f, u)) + 0.35f * leastf(d.hard / 5.f, 1.f) + 0.18f * u - 0.10f * (float)k;
                float edge = 1.f - grid_smoothstep(0.90f, 1.f, fabsf(x) + 0.05f * N(d.t * 4.f, signumf(x), 31));
                there = withinf(there * edge * grid_smoothstep(0.15f, 0.85f, wet), 0.f, 1.f) * mostf(1.f - past * past * 1.05f, 0.f);
                sheet_put(to, p, uv2(m * 1.2f + (float)k * 1.37f, d.t * 2.6f + past * 0.7f + (float)k * 2.9f), there, 0.5f + 0.5f * u);
            }
        }
        sheet_rows(to, first, rows + more, across);
    }
#undef N
}
