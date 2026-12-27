// Water as a thing to be seen: the top of what a land's streams and pools hold, falls that come down a rock as water does (thrown out, met by
// a ledge, thrown out again), terraces of round pools, and water over steps. The C of src/world/water.rs.
//
// What a point's colour says here is not wear and dirt but, in red, how white the water is there (on a fall: how much of it there is), and
// in blue how fast it goes. UVs are metres: u across it, v the way it flows, so that one moving picture serves all of it.
#include "mesh/bvh.h"
#include "world/course.h"

#define TAUF ((float)TAU64)
/// How small water so many metres wide is.
static float small_of(float wide_) { return 0.5f - 0.5f * grid_smoothstep(3.f, 18.f, wide_); }
uint32_t sheet_put(Sheet *s, V3 p, V2 uv, float white, float fast) {
    PUSH(s->m, s->p, p);
    PUSH(s->m, s->uv, uv);
    PUSH(s->m, s->white, withinf(white, 0.f, 1.f));
    PUSH(s->m, s->fast, withinf(fast, 0.f, 1.f));
    return (uint32_t)s->p.n - 1;
}
static void small_here(Sheet *s, float small_) { PUSH(s->m, s->small, (SmallFrom){s->p.n, small_}); }
static void tri(Sheet *s, uint32_t a, uint32_t b, uint32_t c) { PUSH(s->m, s->tris, (Tri){{a, b, c}}); }
void sheet_rows(Sheet *s, uint32_t first, size_t rows, size_t across) {
    for (size_t i = 0; i + 1 < rows; i++) for (size_t j = 0; j + 1 < across; j++) { uint32_t a = first + (uint32_t)(i * across + j), c = a + (uint32_t)across; tri(s, a, c, a + 1); tri(s, a + 1, c, c + 1); }
}
static Mesh sheet_mesh(Sheet *s) {
    Mem *m = s->m; Mesh o = mesh_of_tris(m, s->p, s->tris); V2s uv = {0}; Floats small_ = {0}, wear = {0}, soft = {0};
    for (size_t i = 0; i < s->tris.n; i++) for (int k = 0; k < 3; k++) PUSH(m, uv, AT(s->uv, s->tris.p[i].v[k]));
    floats_to(m, &small_, s->p.n, 0.f);
    for (size_t i = 0; i < s->small.n; i++) for (size_t j = s->small.p[i].from; j < small_.n; j++) small_.p[j] = s->small.p[i].much;
    floats_to(m, &wear, s->tris.n, 0.f);
    floats_to(m, &soft, s->tris.n, 1.f);
    set_v2(m, &o, "uv", BY_CORNER, uv);
    set_f32(m, &o, "wear", BY_FACE, wear);
    set_f32(m, &o, "soft", BY_FACE, soft);
    set_f32(m, &o, "mark:own_r", BY_POINT, s->white);
    set_f32(m, &o, "mark:own_g", BY_POINT, small_);
    set_f32(m, &o, "mark:own_b", BY_POINT, s->fast);
    return o;
}

/// A still top: a middle and rings out to past its shore.
static void still_put(Sheet *s, const Still *w, float over, float cell) {
    float x = w->at.c[0], y = w->at.c[1], z = w->at.c[2], r = -0.f;
    for (size_t i = 0; i < w->rim.n; i++) r += w->rim.p[i];
    r = r / (float)w->rim.n;
    uint32_t seg = (uint32_t)within_n(place((double)(r * TAUF / cell)), 24, 160), rings = (uint32_t)within_n(place((double)(r / cell / 2.f)), 4, 40), mid, first;
    small_here(s, small_of(2.f * r));
    mid = sheet_put(s, v3(x, y, z), uv2(x, y), 0.f, 0.f);
    first = (uint32_t)s->p.n;
    for (uint32_t i = 1; i <= rings; i++) {
        float t = (float)i / (float)rings;
        for (uint32_t j = 0; j < seg; j++) { float a = TAUF * (float)j / (float)seg, q = still_out(w, a) * over * t, px = x + cosf(a) * q, py = y + sinf(a) * q; sheet_put(s, v3(px, py, z), uv2(px, py), 0.30f * grid_smoothstep(0.90f, 1.f, t), 0.f); }
    }
    for (uint32_t j = 0; j < seg; j++) tri(s, mid, first + j, first + (j + 1) % seg);
    for (uint32_t i = 0; i + 1 < rings; i++) for (uint32_t j = 0; j < seg; j++) { uint32_t a = first + i * seg + j, b = first + i * seg + (j + 1) % seg; tri(s, a, a + seg, b + seg); tri(s, a, b + seg, b); }
}
/// How white it is about the stones that stand out of the water there.
static float about(V3 p, V2 way, Boulders near, float wide_) {
    float o = 0.f;
    for (size_t i = 0; i < near.n; i++) {
        const Boulder *s = &near.p[i];
        if (!(s->at.c[2] + s->half.c[2] > p.c[2])) continue;
        // A ring before it, and a tail that goes off with the water.
        float x = p.c[0] - s->at.c[0], y = p.c[1] - s->at.c[1], r = mostf(s->half.c[0], s->half.c[1]) * 0.9f, along = x * way.c[0] + y * way.c[1], d = along > 0.f ? sqrtf(squaref(along * 0.32f) + squaref(x * way.c[1] - y * way.c[0])) : hypotf(x, y);
        o = mostf(o, 0.44f * expf(-squaref(mostf(d - r, 0.f) / (0.13f * leastf(wide_, 4.f) * leastf(0.3f + r / wide_ * 4.f, 1.f)))));
    }
    return o;
}
/// One stretch of a stream: from where each thread landed to where it leaves the next lip, and down that.
typedef struct { Floats xs, from, to, run, fell; float wide, ds, less; uint32_t seed; size_t rows; } Stretch;
static void stretch_put(Sheet *s, const Ground *g, const Course *c, Stretch *q, size_t i, const Spill *leap) {
    size_t across = q->xs.n, mid = across / 2, n; float wide_ = q->wide, ds = q->ds, far = 0.f; Boulders near = {0};
    for (size_t j = 0; j < across; j++) far = mostf(far, q->to.p[j] - q->from.p[j]);
    n = place((double)mostf(ceilf(far / ds), 1.f));
    for (size_t r = i ? 1 : 0; r <= n; r++) {
        float u = (float)r / (float)n; V2 o = course_place(c, AT(q->from, mid) + (AT(q->to, mid) - AT(q->from, mid)) * u);
        near.n = 0;
        for (size_t k = 0; k < g->stones.n; k++) { const Boulder *b = &g->stones.p[k]; if (b->kind < 6 && hypotf(b->at.c[0] - o.c[0], b->at.c[1] - o.c[1]) < wide_ * 1.4f + b->half.c[0] * 3.f) PUSH(s->m, near, *b); }
        for (size_t j = 0; j < across; j++) {
            float x = q->xs.p[j], from = q->from.p[j], to = q->to.p[j], at = from + (to - from) * u, h = course_half(c, at) * COURSE_OVER, since = at - from; V2 e = course_across(c, at, x * h); V3 p = v3(e.c[0], e.c[1], course_flat(c, at, i));
            // White where it fell in, for some way after; and it goes faster to the next lip.
            float foam = q->fell.p[j] * expf(-since / (wide_ * 0.30f)), lump = noise2(p.c[0] / wide_ * 9.f, p.c[1] / wide_ * 9.f, since / wide_ * 3.f, q->seed);
            p.c[2] += wide_ * 0.014f * foam * lump;
            float pull = leap ? AT(leap->wet, j) * expf(-(to - at) / (wide_ * 0.16f)) : 0.f, shore = 0.15f * grid_smoothstep(0.70f, 0.90f, fabsf(x)) * mostf(0.6f + 0.8f * noise2(at / wide_ * 2.6f, signumf(x), 0.7f, q->seed ^ 3), 0.f);
            q->run.p[j] += r ? (to - from) / (float)n : 0.f;
            float steep = c->leaps.n ? 0.f : grid_smoothstep(0.02f, 0.25f, (course_high(c, at) - course_high(c, at + ds)) / ds), white = mostf(mostf(mostf(mostf(foam * 0.95f, shore), about(p, course_way(c, at), near, wide_)), steep * 0.35f), pull * 0.10f);
            sheet_put(s, p, uv2(x * h, q->run.p[j]), white, leastf(0.24f + 0.30f * foam + 0.32f * pull + 0.3f * steep, 1.f));
        }
        q->rows++;
    }
    if (!leap) return;
    n = within_n(place((double)ceilf(leap->high / (ds * 0.6f))), 4, 24);
    for (size_t r = 1; r <= n; r++) {
        float u = (float)r / (float)n;
        for (size_t j = 0; j < across; j++) { float white; V3 p = spill_clear(leap, j, u, &white); q->run.p[j] += leap->high / (float)n; sheet_put(s, p, uv2(q->xs.p[j] * (course_half(c, AT(leap->from, j)) * COURSE_OVER), q->run.p[j]), white, 0.56f + 0.44f * grid_smoothstep(0.f, 0.4f, u)); }
        q->rows++;
    }
}
static Why ground_water(Mem *m, const RLand *l, const Ground *g, uint8_t part, uint8_t level, unsigned threads, Mesh *out) {
    float less = raisedf(1.8f, level < 4 ? level : 4); Sheet s = {.m = m};
    if (part == 2) return spill_pile(m, g->stones, level, threads, out);
    if (!part) for (size_t i = 0; i < g->stills.n; i++) still_put(&s, &g->stills.p[i], 1.12f, withinf(AT(g->stills.p[i].rim, 0) / 14.f, 0.15f, 3.f) * less);
    for (size_t k = 0; k < g->lines.n; k++) {
        const Course *c = &g->lines.p[k]; float long_ = course_long(c), wide_ = 0.f; size_t across = upper_n(place((double)(25.f / less)), 5) | 1; uint32_t first;
        for (size_t i = 0; i < c->half.n; i++) wide_ = mostf(wide_, c->half.p[i]);
        wide_ = wide_ * 2.f;
        Stretch q = {.wide = wide_, .ds = withinf(wide_ / 19.f, 0.08f, 4.f) * less, .less = less, .seed = (uint32_t)l->seed ^ ((uint32_t)k * 977) ^ 0x3a7e};
        for (size_t j = 0; j < across; j++) PUSH(m, q.xs, 2.f * (float)j / (float)(across - 1) - 1.f);
        if (long_ / q.ds > 60000.f) return "a stream this long and narrow would be millions of triangles: make it wider or shorter";
        // It is laid from the right of the way it runs to its left, a stretch and a leap in turn: each thread leaves a lip where the lip is on its side.
        floats_to(m, &q.from, across, 0.f); floats_to(m, &q.run, across, 0.f); floats_to(m, &q.fell, across, 0.f);
        small_here(&s, small_of(wide_));
        first = (uint32_t)s.p.n;
        for (size_t i = 0; i <= c->leaps.n; i++) {
            Spill leap; bool is = i < c->leaps.n;
            if (is) { leap = spill_of(m, c, g, i, q.xs, q.from, q.seed); q.to = leap.from; } else { q.to = (Floats){0}; floats_to(m, &q.to, across, long_); }
            if (is && part == 1) spill_white(&leap, &s, 2.f * course_half(c, c->leaps.p[i].at) * COURSE_OVER, less);
            if (!part) stretch_put(&s, g, c, &q, i, is ? &leap : NULL);
            if (is) { q.fell = leap.wet; q.from = leap.to; }
        }
        if (!part) sheet_rows(&s, first, q.rows, across);
    }
    if (!part && g->lake) {
        float h = (float)l->size / 2.f; uint32_t first;
        small_here(&s, 0.f);
        first = (uint32_t)s.p.n;
        for (int i = 0; i < 24; i++) for (int j = 0; j < 24; j++) { float x = 2.f * h * (float)j / 23.f - h, y = h - 2.f * h * (float)i / 23.f; sheet_put(&s, v3(x, y, g->level), uv2(x, y), 0.f, 0.05f); }
        sheet_rows(&s, first, 24, 24);
    }
    if (!part && !s.tris.n) return "world.water(land): the land has none; world.terrain(streams=[(x, y)], pools=[(x, y, r)], lake=z) makes some";
    *out = sheet_mesh(&s);
    return NULL;
}

// ---- falls
/// How one thread of water came down: where it was, how long it had been under way, and how hard it had just been met.
typedef struct { D3 p; double t, hard; } Came;
LIST(Came, Cames);
LIST(Cames, Threads);
static bool all_seen(void *of, const Met *q) { (void)of; (void)q; return true; }
/// What a fall comes down: its rock, if any, and which way is out of it.
typedef struct { bool is; Wide tree; Mesh of; Box3 box; D3 out, side; double mx, my, far; } Rocky;
static bool met_at(const Rocky *q, D3 o, D3 d, float far, Met *hit) { return wide_first(&q->tree, 0, small(o), small(d), far, all_seen, NULL, hit); }
/// How far out its rock is, seen from `o` before it.
static bool face_of(const Rocky *q, D3 o, double *r) { Met hit; if (!met_at(q, o, dmul(q->out, -1.), 2.f * (float)q->far, &hit)) return false; *r = q->far - (double)hit.t; return true; }
static bool face_at(const Rocky *q, double x, double z, double *r) { return face_of(q, d3(q->mx + q->out.c[0] * q->far + q->side.c[0] * x, q->my + q->out.c[1] * q->far + q->side.c[1] * x, z), r); }
static Rocky rocky(const RWaterFalls *f) { double a = radians(f->face), sn = sin(a), cs = cos(a); return (Rocky){.is = f->on != NULL, .out = d3(sn, -cs, 0.), .side = d3(cs, sn, 0.)}; }

static Why falls_start(Mem *m, const RWaterFalls *f, const WorldNeeds *needs, Reals xs, double ds, double gap, Rocky *q, D3s *starts) {
    Mesh s; Reals out = {0}, was = {0}; double z, r, step = (f->high - f->low) * 0.01;
    if (!q->is) { for (size_t j = 0; j < xs.n; j++) PUSH(m, *starts, d3(xs.p[j] * q->side.c[0], xs.p[j] * q->side.c[1], f->high)); return NULL; }
    Why why = needs->thinned(needs->of, m, f->on, 120000, &s);
    if (why) return why;
    s = mesh_weld(m, &s, 1e-6f, needs->threads);
    q->of = mesh_triangulate(m, &s);
    Bvh tree = bvh_new(m, mesh_tri3s(m, q->of.at, q->of.corners), needs->threads);
    q->tree = bvh_wide(m, &tree, needs->threads);
    if (!mesh_box(&q->of, &q->box)) return "world.falls(on=) is of nothing";
    const float *lo = q->box.lo.c, *hi = q->box.hi.c;
    q->far = (double)(hi[0] - lo[0]) + (double)(hi[1] - lo[1]) + f->wide;
    q->mx = (double)(lo[0] + hi[0]) / 2.;
    q->my = (double)(lo[1] + hi[1]) / 2.;
    // Its middle first, lower and lower until there is rock; the rest no farther in or out than it can be thrown.
    z = least(f->high, (double)hi[2] - ds);
    while (!face_at(q, 0., z, &r)) { z -= step; if (z < f->low) return world_why(m, "world.falls(on=): there is no rock at %s degrees round it; face= is counted from -y, as rock's hollows are", world_shown(m, f->face)); }
    for (size_t j = 0; j < xs.n; j++) { double o; if (!face_at(q, xs.p[j], z, &o)) o = r - f->wide; PUSH(m, out, within(o, r - f->wide * 0.6, r + f->wide * 0.6)); }
    SIZED(m, was, out.n);
    for (int round = 0; round < 2; round++) { copy(was.p, out.p, out.n * sizeof(double)); for (size_t j = 1; j + 1 < out.n; j++) out.p[j] = (was.p[j - 1] + 2. * was.p[j] + was.p[j + 1]) / 4.; }
    for (size_t j = 0; j < xs.n; j++) PUSH(m, *starts, d3(q->mx + q->out.c[0] * (out.p[j] + gap) + q->side.c[0] * xs.p[j], q->my + q->out.c[1] * (out.p[j] + gap) + q->side.c[1] * xs.p[j], z));
    return NULL;
}
/// One step of a thread among the rock: where it goes instead of `to`, and how hard it was met.
static D3 falls_meet(const Rocky *q, D3 p, D3 next, D3 *v, double ds, double gap, double *hard) {
    D3 to = dsub(next, p); double l = dlen(to), face; Met h;
    if (l > 1e-9 && met_at(q, p, dmul(to, 1. / l), (float)(l + gap), &h)) {
        D3 c[3], n, at = dadd(p, dmul(to, (double)h.t / l)); double into;
        for (size_t k = 0; k < 3; k++) c[k] = wide(AT(q->of.at, AT(q->of.corners, (size_t)h.tri * 3 + k)));
        n = dway(dcross(dsub(c[1], c[0]), dsub(c[2], c[0])));
        if (ddot(n, to) > 0.) n = dmul(n, -1.);
        into = -ddot(*v, n);
        // What came in goes on along the rock, some of it thrown off.
        if (into > 0.) { *hard = into; *v = dmul(dadd(*v, dmul(n, into * 1.12)), 0.80); }
        next = dadd(at, dmul(n, gap));
    }
    // On a ledge it runs to the edge of it. In the air nothing carries it: what goes out from there goes out ever farther.
    if (next.c[2] > p.c[2] - ds * 0.12 && met_at(q, next, d3(0., 0., -1.), (float)(gap * 2.5 + ds), &h)) { *v = dadd(dmul(*v, 0.7), dmul(q->out, 1.3)); if (ddot(*v, q->out) < 0.8) *v = dadd(*v, dmul(q->out, 1.)); }
    // It is never behind the face of the rock, whatever it slid into: seen from before it, it is before it.
    D3 mid = d3(q->mx, q->my, next.c[2]), from = dsub(next, mid);
    if (face_of(q, dadd(mid, dadd(dmul(q->out, q->far), dmul(q->side, ddot(from, q->side)))), &face)) {
        double deep = face + gap * 0.5 - ddot(from, q->out);
        if (deep > 0.) { next = dadd(next, dmul(q->out, deep + gap * 0.5)); if (ddot(*v, q->out) < 0.4) *v = dadd(*v, dmul(q->out, 0.4)); }
    }
    return next;
}
/// What a fall is made of: its threads from side to side, and where it lands or is thrown up.
static Why fall(Mem *m, const RWaterFalls *f, const WorldNeeds *needs, Threads *out, Splashes *feet) {
    size_t across = within_n(many_of(f->wide / most(f->high * 0.012, 0.12)), 7, 33) | 1; double ds = within(f->high / 320., 0.02, 1.), gap = within(f->wide * 0.05, 0.03, 0.6), r; Rocky q = rocky(f); D3s starts = {0}; Reals xs = {0}; Cames met = {0}; Why why;
    Rolls d = rolls_new(f->seed, 0xFA11); float wild = (float)FROM(d, 0., 100.); uint32_t seed = (uint32_t)f->seed; D3 mid = d3(0., 0., 0.);
    for (size_t j = 0; j < across; j++) PUSH(m, xs, ((double)j / (double)(across - 1) - 0.5) * f->wide);
    if ((why = falls_start(m, f, needs, xs, ds, gap, &q, &starts))) return why;
    for (size_t j = 0; j < starts.n; j++) {
        D3 p = starts.p[j], from = p, v = dadd(dmul(q.out, f->out * (0.85 + 0.3 * (double)noise2((float)j * 0.35f + wild, 0.2f, 0.7f, seed))), dmul(q.side, 0.25 * f->out * (xs.p[j] / f->wide * 2.))); Cames line = {0}; double t = 0.;
        PUSH(m, line, (Came){p, 0., 0.});
        for (int i = 0; i < 4000; i++) {
            if (p.c[2] <= f->low) break;
            double fast = most(dlen(v), 0.6), dt = ds / fast, aside, hard = 0.; D3 next;
            t += dt;
            v.c[2] -= 9.81 * dt;
            // The air holds back what falls far: it breaks into threads and then hangs.
            v = dmul(v, 1. - least(0.022 * fast * dt, 0.5));
            // It holds together: what goes off to a side is drawn back in.
            aside = ddot(dsub(p, from), q.side);
            v = dadd(v, dmul(q.side, (-aside * 1.2 - ddot(v, q.side) * 1.6) * dt));
            next = dadd(p, dmul(v, dt));
            if (q.is) next = falls_meet(&q, p, next, &v, ds, gap, &hard);
            p = next;
            PUSH(m, line, (Came){p, t, hard});
            if (hard > 3.5) PUSH(m, met, (Came){p, 0., hard});
        }
        LAST(line).p.c[2] = most(LAST(line).p.c[2], f->low);
        PUSH(m, *out, line);
    }
    // Where it lands, and the ledges that throw it.
    for (size_t j = 0; j < out->n; j++) mid = dadd(mid, LAST(out->p[j]).p);
    PUSH(m, *feet, (Splash){small(dmul(mid, 1. / (double)out->n)), (float)(f->wide * 0.9 + f->high * 0.06), 1.7f});
    r = f->wide * 0.55 + f->high * 0.012;
    // The hardest first, of two as hard the lower one; what is as hard and as high stays as it came.
    for (Flags done = {0}; feet->n <= 6;) {
        size_t best = met.n;
        while (done.n < met.n) PUSH(m, done, 0);
        for (size_t i = 0; i < met.n; i++) if (!done.p[i] && (best == met.n || before64(met.p[best].hard, met.p[i].hard) || (!before64(met.p[i].hard, met.p[best].hard) && before64(met.p[i].p.c[2], met.p[best].p.c[2])))) best = i;
        if (best == met.n) break;
        done.p[best] = 1;
        bool near = false;
        for (size_t i = 0; i < feet->n; i++) near |= dlen(dsub(wide(feet->p[i].at), met.p[best].p)) < r * 2.5 + f->high * 0.05;
        if (!near) PUSH(m, *feet, (Splash){small(met.p[best].p), (float)r, (float)least(met.p[best].hard / 14., 0.7)});
    }
    return NULL;
}
Why falls_feet(Mem *m, const RWaterFalls *f, const WorldNeeds *needs, Splashes *out) { Threads t = {0}; return fall(m, f, needs, &t, out); }

static Came came_between(const Came *a, const Came *b, double u, double hard) { return (Came){dadd(a->p, dmul(dsub(b->p, a->p), u)), a->t + (b->t - a->t) * u, hard}; }
static Why falls_mesh(Mem *m, const RWaterFalls *f, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    static const double LOTS[3][2] = {{1., 0.}, {0.78, 0.09}, {0.5, 0.20}}; Threads t = {0}; Splashes feet = {0}; Cames at = {0}; Rocky q = rocky(f); Sheet s = {.m = m}; Why why = fall(m, f, needs, &t, &feet);
    if (why) return why;
    size_t across = t.n, rows; double less = raised(1.7, level < 4 ? level : 4), high = 0., w = f->wide; uint32_t seed = (uint32_t)f->seed ^ 0xFA;
    for (size_t j = 0; j < across; j++) high = most(high, t.p[j].p[0].p.c[2]);
    high = high - f->low;
    rows = within_n(many_of(high / within(w * 0.10, high / 260., high / 24.) / less), 8, 260);
    // Each thread by height: where it is at each of the rows, and how long it took.
    for (size_t j = 0; j < across; j++) {
        const Cames *l = &t.p[j]; double top = l->p[0].p.c[2];
        for (size_t i = 0, k = 0; i < rows; i++) {
            double z = top + (f->low - top) * (double)i / (double)(rows - 1), hard = 0., u;
            while (k + 1 < l->n && l->p[k + 1].p.c[2] > z) k++;
            const Came *a = &AT(*l, k), *b = &AT(*l, lower_n(k + 1, l->n - 1));
            u = a->p.c[2] - b->p.c[2] > 1e-9 ? within((a->p.c[2] - z) / (a->p.c[2] - b->p.c[2]), 0., 1.) : 0.;
            for (size_t h = k < 3 ? 0 : k - 3; h < lower_n(k + 1, l->n); h++) hard = most(hard, l->p[h].hard);
            PUSH(m, at, came_between(a, b, u, hard));
        }
    }
#define N(x, y, k) (double)noise2((float)(x), (float)(y), (float)(k) * 1.7f + 0.3f, seed)
    for (uint32_t k = 0; k < (level > 1 ? 1 : 3); k++) {
        uint32_t first = (uint32_t)s.p.n; double narrow_ = LOTS[k][0], off = LOTS[k][1], shift = k ? w * 0.18 * N((double)k, 9.1, 3) : 0.;
        for (size_t i = 0; i < rows; i++) {
            double down = (double)i / (double)(rows - 1);
            for (size_t j = 0; j < across; j++) {
                // Narrower ones in front are read off the same threads.
                double x = (double)j / (double)(across - 1) * 2. - 1., y = (within(x * narrow_ + shift / w * 2., -1., 1.) + 1.) / 2. * (double)(across - 1); size_t a = lower_n(place(y), across - 2);
                const Came *p = &AT(at, a * rows + i), *o = &AT(at, (a + 1) * rows + i); Came c = came_between(p, o, y - (double)a, most(p->hard, o->hard));
                // It wanders and swells as it goes down, and spreads after it was met.
                double e = y / (double)(across - 1) * w, loose = (double)grid_smoothstep(0.f, 0.12f, (float)down), wave = w * 0.10 * loose * (N(e / w * 2., c.t * 1.7, k + 1) + 0.5 * N(e / w * 5., c.t * 4., k + 5));
                D3 pos = dadd(c.p, dadd(dmul(q.out, off * w * loose + fabs(wave) * 0.6 + 0.02 * w * least(c.hard / 6., 1.)), dmul(q.side, wave * 0.8 + x * w * 0.09 * down)));
                double edge = 1. - (double)grid_smoothstep(0.55f + 0.25f * (float)N(c.t * 1.3, (double)k + (x < 0. || (x == 0. && signbit(x)) ? -1. : 1.), 8), 1.f, (float)fabs(x));
                double there = edge * (0.72 + 0.35 * N(c.t * 0.9, e / w * 1.3, 11 + k)) * (1. - 0.35 * down) + 0.35 * least(c.hard / 8., 1.) * edge;
                if (!i && q.is) there = there * 0.4;
                // Its end is torn into its own spray, not cut off.
                there = there * (1. - 0.75 * (double)grid_smoothstep(0.90f, 1.f, (float)(down + 0.05 * N(e / w * 6., 0.4, 17))));
                sheet_put(&s, small(pos), uv2((float)(e + (double)k * 1.37), (float)(c.t * 6. + (double)k * 2.9)), (float)within(there, 0., 1.), (float)(0.5 + 0.5 * down));
            }
        }
        // Seen from in front its first point is on the left.
        sheet_rows(&s, first, rows, across);
    }
#undef N
    *out = sheet_mesh(&s);
    return NULL;
}

// ---- terraces
/// A round pool of the terraces: its middle at the height of its rim, how far out, how high it stands.
typedef struct { D3 at; double r; float wild; } Dish;
LIST(Dish, Dishes);
static double dish_out(const Dish *o, double a) { float y = (float)sin(a), x = (float)cos(a); return o->r * (1. + 0.15 * (double)noise2(x * 1.2f + o->wild, y * 1.2f, 0.2f, 71) + 0.06 * (double)noise2(x * 3.6f + o->wild, y * 3.6f, 0.8f, 72)); }
/// Round pools down a slope, the last of them at the origin and the rest behind it and higher, along +y.
static Dishes dishes(Mem *m, const RTerraces *t) {
    Rolls d = rolls_new(t->seed, 0x7E44); Dishes all = {0}; size_t n = t->n; double step = most(t->drop / most(t->run / t->size, 1.), t->size * 0.05);
    // The large ones first, then smaller ones into what is left between them, brim to brim.
    const struct { size_t upto; double least, most; int tries; } LOTS[] = {{n / 4 + 1, 0.40, 0.62, 4000}, {n * 2 / 3 + 1, 0.24, 0.40, 8000}, {n, 0.10, 0.24, 16000}};
    for (int k = 0; k < 3; k++) for (int left = LOTS[k].tries; all.n < LOTS[k].upto && left > 0; left--) {
        double v = NEXT(d), wide_ = t->wide / 2. * (0.80 + 0.20 * sin(v * 5.3 + (double)t->seed)), x = FROM(d, -1., 1.) * wide_, y = v * t->run, r = t->size * FROM(d, LOTS[k].least, LOTS[k].most), z; bool on = false, by = !all.n;
        for (size_t i = 0; i < all.n; i++) {
            const Dish *o = &all.p[i]; double off = hypot(o->at.c[0] - x, o->at.c[1] - y);
            on |= off < (o->r + r) * 0.90;
            // A small one hangs on another: none stands by itself.
            by |= off < (o->r + r) * (LOTS[k].least > 0.3 ? 1.35 : 1.06);
        }
        if (on || !by) continue;
        z = t->drop * v + step * FROM(d, -0.10, 0.10);
        Dish o = {.at = d3(x, y, most(z, 0.) + r * 0.08 + 0.05 * t->size), .r = r};
        o.wild = (float)FROM(d, 0., 100.);
        PUSH(m, all, o);
    }
    return all;
}
/// The ground they grew on, down to under the land at its rim.
static void terraces_ground(Sheet *s, const RTerraces *t, Dishes all, double less, double slope) {
    size_t nx = upper_n(many_of(56. / less), 10), ny = upper_n(many_of(48. / less), 10); double reach = t->size * 1.1, wide_ = t->wide + 2. * reach, cell = wide_ / (double)nx * 0.8;
    uint32_t first = (uint32_t)s->p.n;
    for (size_t i = 0; i < ny; i++) for (size_t j = 0; j < nx; j++) {
        double u = (double)j / (double)(nx - 1), v = (double)i / (double)(ny - 1), x = (u - 0.5) * wide_, y = t->run + reach - v * (t->run + 2. * reach), off = 1.7976931348623157e308, w, z;
        // Under the pools it is a little lower than they are, and away from them it goes down into the land.
        for (size_t k = 0; k < all.n; k++) off = least(off, hypot(all.p[k].at.c[0] - x, all.p[k].at.c[1] - y) - all.p[k].r);
        off = most(off, 0.) / t->size;
        w = noise3(x / t->size * 1.1, y / t->size * 1.1, 0.4, (uint32_t)t->seed);
        z = slope * within(y, -reach, t->run) + t->size * 0.07 * w * (1. + 3. * off) - t->size * (0.45 * off + 1.9 * off * off) - 0.02 * t->size;
        // No pool has it stand in its water.
        for (size_t k = 0; k < all.n; k++) if (hypot(all.p[k].at.c[0] - x, all.p[k].at.c[1] - y) < all.p[k].r + cell) z = least(z, all.p[k].at.c[2] - all.p[k].r * 0.36);
        sheet_put(s, small(d3(x, y, z)), uv2((float)x, (float)y), 0.f, 0.f);
    }
    sheet_rows(s, first, ny, nx);
}
/// A pad that grew outward at its brim, hollow under it; its foot is under the ground behind and in front of it.
static void dish_pad(Sheet *s, const Dish *o, size_t seg, double lip, double slope, Floats *wear) {
    double foot = -(slope * o->r * 2.2 + o->r * 0.35 + 0.2), deep = o->r * 0.30; uint32_t first = (uint32_t)s->p.n, n = (uint32_t)seg + 1;
    const double SHAPE[13][2] = {{0.80, foot}, {0.80, foot * 0.62}, {0.84, foot * 0.36}, {0.93, foot * 0.18 - lip * 2.2}, {1.045, -lip * 2.4}, {1.075, -lip * 1.0}, {1.05, -lip * 0.1}, {1.012, lip * 0.30}, {0.985, lip * 0.22}, {0.955, -lip * 0.5}, {0.90, -deep * 0.40}, {0.62, -deep * 0.9}, {0.0, -deep}};
    for (size_t i = 0; i < 13; i++) for (size_t j = 0; j <= seg; j++) {
        double f = SHAPE[i][0], z = SHAPE[i][1], a = TAU64 * (double)j / (double)seg, y = sin(a), x = cos(a);
        // Water left flutes down its side and a wavy brim.
        double flute = i < 6 ? 0.11 * (double)noise2((float)(x * 12.) + o->wild, (float)(y * 12.), (float)z * 0.4f, 73) * most(1. - (double)i / 6., 0.35) : 0., r = dish_out(o, a) * (f + flute), brim = i >= 4 && i < 10 ? lip * 0.5 * (double)noise2((float)(x * 2.5) + o->wild, (float)(y * 2.5), 0.5f, 74) : 0.;
        sheet_put(s, small(d3(o->at.c[0] + x * r, o->at.c[1] + y * r, o->at.c[2] + z + brim)), uv2((float)(a * o->r), (float)(z + f * o->r)), 0.f, 0.f);
    }
    // Up its outside and in over its brim: the outside looks out.
    for (uint32_t i = 0; i < 12; i++) for (uint32_t j = 0; j < seg; j++) {
        uint32_t a = first + i * n + j;
        tri(s, a, a + 1, a + n);
        tri(s, a + 1, a + n + 1, a + n);
        for (int k = 0; k < 2; k++) PUSH(s->m, *wear, i >= 5 && i < 8 ? 0.7f : 0.f);
    }
}
static void dish_spills(Sheet *s, const Dish *o, uint64_t seed, size_t k, double lip, double slope, double less) {
    Rolls d = rolls_new(seed ^ (uint64_t)k * 31, 0x0F); size_t many = 2 + many_of(NEXT(d) * 3.), rows = upper_n(many_of(12. / less), 4), across = 5;
    for (size_t q = 0; q < many; q++) {
        // Over its brim on the low side.
        double a = -TAU64 / 4. + FROM(d, -1.1, 1.1), half = FROM(d, 0.08, 0.26), down = o->r * FROM(d, 0.35, 0.6) + slope * o->r; uint32_t first = (uint32_t)s->p.n;
        for (size_t i = 0; i < rows; i++) for (size_t j = 0; j < across; j++) {
            double u = (double)i / (double)(rows - 1), x = (double)j / (double)(across - 1) * 2. - 1., e = a + half * x * (1. - 0.35 * u), y = sin(e), c = cos(e), r = dish_out(o, e) * (0.985 + 0.105 * least(u * 5., 1.) - 0.02 * u), z = o->at.c[2] + lip * 0.2 - down * most(u - 0.06, 0.) * (0.4 + 0.6 * u), there = (1. - raised(fabs(x), 3)) * (0.85 - 0.45 * u);
            sheet_put(s, small(d3(o->at.c[0] + c * r, o->at.c[1] + y * r, z)), uv2((float)(x * half * o->r + (double)q * 1.7 + (double)k), (float)(u * down * 1.4 + (double)k * 0.7)), (float)there, 0.5f);
        }
        sheet_rows(s, first, rows, across);
    }
}
static Why terraces_mesh(Mem *m, const RTerraces *t, uint8_t part, uint8_t level, unsigned threads, Mesh *out) {
    Dishes all = dishes(m, t); double less = raised(1.7, level < 4 ? level : 4), slope = t->drop / most(t->run, 1e-6); Sheet s = {.m = m}; Floats wear = {0}; size_t kept = 0;
    if (!all.n) return "world.terraces() came to nothing: larger, or with smaller pools (size=)";
    if (!part) { terraces_ground(&s, t, all, less, slope); floats_to(m, &wear, s.tris.n, 0.f); }
    for (size_t k = 0; k < all.n; k++) {
        const Dish *o = &all.p[k]; size_t seg = upper_n(many_of(72. / less), 12); double lip = within(o->r * 0.055, 0.02, 0.35);
        if (!part) dish_pad(&s, o, seg, lip, slope, &wear);
        else if (part == 1) {
            Still w = {.at = small(d3(o->at.c[0], o->at.c[1], o->at.c[2] - lip * 0.10))};
            for (int j = 0; j < 64; j++) PUSH(m, w.rim, (float)(dish_out(o, TAU64 * (double)j / 64.) * 0.975));
            still_put(&s, &w, 1.f, mostf((float)o->r / 8.f, 0.05f) * (float)less);
        } else dish_spills(&s, o, t->seed, k, lip, slope, less);
    }
    *out = sheet_mesh(&s);
    if (part) return NULL;
    for (size_t i = 0; i < out->layers.n; i++) if (strncmp(out->layers.p[i].name, "mark:own_", 9)) out->layers.p[kept++] = out->layers.p[i];
    out->layers.n = kept;
    set_f32(m, out, "wear", BY_FACE, wear);
    *out = mesh_weld(m, out, 1e-6f, threads);
    return NULL;
}

// ---- water over steps
/// The stone about it, dark with wet: a skin over treads and risers, a hand to two feet wider than the water, its edge as uneven as where
/// spray and seeping stop.
static float wet_edge(const RDown *d, float side, float gone, float wider, float down, uint32_t seed) {
#define W(x, o) noise2(gone * (x), side * 3.1f, 0.7f, seed ^ (o))
    // Wider the farther down, where more of it has been thrown about.
    return withinf((float)d->at + side * ((float)d->wide * 0.5f + 0.08f * wider + wider * (0.10f + 0.14f * down) * mostf(0.8f + W(1.7f, 1) + 0.7f * W(5.3f, 2) + 0.55f * W(17.f, 3), 0.f)), 0.005f, (float)d->size.c[0] - 0.005f);
#undef W
}
static Mesh wet_mesh(Mem *m, const RDown *d, uint8_t level) {
    size_t n = d->n ? d->n : 1, each = level > 1 ? 1 : 14, across = level > 1 ? 9 : 33; float ly = (float)d->size.c[1], lz = (float)d->size.c[2], rise = lz / (float)n, run = ly / (float)n, off = 0.006f, gone = 0.f; uint32_t seed = (uint32_t)d->seed ^ 0x3e7; V2s line = {0}; Floats wider = {0}; Sheet s = {.m = m};
    // On a tread it is no wider than the sheet that lies there: what stands on a level beside water is a dark slab. Down a riser it spreads.
    for (size_t i = n; i > 0; i--) {
        float z = rise * (float)i + off, back = run * (float)i, nose = run * (float)(i - 1) - 0.012f - off, foot = i == 1 ? -(float)d->low : z - rise + 0.002f;
        for (size_t k = 0; k <= each; k++) { PUSH(m, wider, k == each || level > 1 ? 1.f : 0.12f + 0.3f * raisedf((float)k / (float)each, 6)); PUSH(m, line, uv2(back + (nose - back) * (float)k / (float)each, z)); }
        for (size_t k = 1; k < each; k++) PUSH(m, line, uv2(nose, z + (foot - z) * (float)k / (float)each));
        if (i == 1) PUSH(m, line, uv2(nose, foot));
        floats_to(m, &wider, line.n, 1.f);
    }
    for (size_t k = 0; k < line.n; k++) {
        V2 p = line.p[k]; float down = (float)k / (float)line.n;
        if (k) gone += hypotf(p.c[0] - line.p[k - 1].c[0], p.c[1] - line.p[k - 1].c[1]);
        float a = wet_edge(d, -1.f, gone, wider.p[k], down, seed), b = wet_edge(d, 1.f, gone, wider.p[k], down, seed);
        for (size_t j = 0; j < across; j++) { float x = a + (b - a) * (float)j / (float)(across - 1); sheet_put(&s, v3(x, p.c[0], p.c[1]), uv2(x, gone), 0.f, 0.f); }
    }
    sheet_rows(&s, 0, line.n, across);
    return sheet_mesh(&s);
}
/// Water over steps: a film on each tread, drawn thin over its nose, thrown clear of the riser, white where it lands and for a hand's breadth
/// after. It does not cover all: threads run where a tread lies low, and stone stands out between them.
static float wave(uint32_t seed, float x, float y, uint32_t k) { return noise2(x, y, 0.4f, seed ^ k); }
#define WAVE(x, y, k) wave(seed, x, y, k)
/// Its sides stand where each lip lets them: no two steps are wetted equally wide.
static float aside(uint32_t seed, float wide_, float y, float e) { float s = signumf(e); return wide_ * fabsf(e) * (0.07f * WAVE(y * 1.3f, s * 7.f, 1) + 0.06f * WAVE(y * 4.7f, s * 7.f, 11)) - 0.10f * wide_ * e * grid_smoothstep(-0.1f, 0.7f, WAVE(y * 2.9f, s * 3.f, 12)); }
/// Much of it goes over a lip in some breadths and little in others, elsewhere on the next step.
static float broad(uint32_t seed, float x, float y) { return grid_smoothstep(-0.38f, 0.30f, WAVE(x * 1.9f + y * 0.6f, y * 3.7f, 13) + 0.35f * WAVE(x * 5.1f, y * 3.7f, 14)); }
/// Its threads keep their way from step to step, and wander a little.
static float thread_at(uint32_t seed, float x, float y) { return WAVE(x * 5.5f + 0.25f * WAVE(y * 2.1f, x, 2), y * 0.9f, 3) + 0.5f * WAVE(x * 15.f, y * 2.2f, 4); }
static Mesh down_mesh(Mem *m, const RDown *d, uint8_t level) {
    size_t n = d->n ? d->n : 1, rows = 0; float ly = (float)d->size.c[1], lz = (float)d->size.c[2], rise = lz / (float)n, run = ly / (float)n, less = raisedf(1.8f, level < 4 ? level : 4), wide_ = (float)d->wide, mid = (float)d->at, low = (float)d->low, gone = 0.f; uint32_t seed = (uint32_t)d->seed ^ 0xd0; Sheet s = {.m = m};
    // Thrown as far as it goes while it falls so far.
    float clear = leastf(0.75f * sqrtf(2.f * rise / 9.81f), run * 0.45f);
    size_t across = within_n(place((double)(wide_ / 0.035f / less)), 9, 260), flat = within_n(place((double)(run / 0.05f / less)), 3, 24), falls = within_n(place((double)(rise / 0.03f / less)), 3, 14);
    small_here(&s, 1.f);
    for (size_t i = n;; i--) {
        // From the back of a tread, or where the water lands on it, to its nose; the last stretch is the ground before the steps. Down a wall
        // under its foot it falls as far as that goes.
        float top = i ? rise * (float)i : -low, drop = i == 1 ? rise + low : rise, from = i == n ? ly : run * (float)i - 0.018f - clear, to = i ? run * (float)(i - 1) - 0.018f : -clear - mostf(0.9f, run); size_t fall_ = i == 1 ? lower_n(place((double)((float)falls * drop / rise)), 80) : falls;
        for (size_t r = 0; r <= flat; r++, rows++) {
            float u = (float)r / (float)flat, y = from + (to - from) * u, since = mostf(from - y, 0.f);
            for (size_t j = 0; j < across; j++) {
                float e = 2.f * (float)j / (float)(across - 1) - 1.f, x = mid + e * wide_ / 2.f + aside(seed, wide_, y, e), thread = thread_at(seed, x, y);
                // One sheet from side to side: thinner here and there, nowhere dry.
                float thick = 0.020f + 0.012f * mostf(thread, -0.9f) - 0.045f * grid_smoothstep(0.80f, 1.f, fabsf(e)) - (i ? 0.f : 0.05f * grid_smoothstep(0.35f, 1.f, u));
                float foam = i == n ? 0.f : expf(-since / 0.10f) * (0.75f + 0.5f * WAVE(x * 24.f, y * 24.f, 5)) * (0.25f + 0.75f * broad(seed, x, from + clear)), nose = i ? grid_smoothstep(0.82f, 1.f, u) : 0.f, z = top + thick + 0.012f * foam * (0.6f + WAVE(x * 31.f, y * 31.f, 6)) - 0.006f * nose;
                sheet_put(&s, v3(x, y, z), uv2(x, gone + since), mostf(foam * 0.95f, 0.06f * nose), 0.34f + 0.26f * nose + 0.20f * foam);
            }
        }
        gone += from - to;
        if (!i) break;
        for (size_t r = 1; r < fall_; r++, rows++) {
            float u = (float)r / (float)fall_;
            for (size_t j = 0; j < across; j++) {
                float e = 2.f * (float)j / (float)(across - 1) - 1.f, lip = mid + e * wide_ / 2.f + aside(seed, wide_, to, e), thread = thread_at(seed, lip, to);
                // Where there is little it clings to the stone; where there is much it is thrown.
                float much = grid_smoothstep(-0.55f, 0.35f, thread) * (0.15f + 0.85f * broad(seed, lip, to)), y = to - clear * sqrtf(u) * (0.25f + 0.75f * much + 0.25f * much * (u - u * u)), streak;
                y = y + (to - clear - y) * grid_smoothstep(0.7f, 1.f, u);
                // Its sides close into the stone: nobody looks behind it.
                y = y + (to + 0.035f - y) * grid_smoothstep(0.84f, 1.f, fabsf(e));
                streak = 0.5f + 0.5f * WAVE(lip * 38.f, gone + u * drop * 3.f, 7);
                sheet_put(&s, v3(lip, y, top - drop * u + 0.010f * (1.f - u)), uv2(lip, gone + drop * u), (0.06f + 0.68f * u * streak) * (0.12f + 0.88f * much), 0.6f + 0.4f * u);
            }
        }
        gone += drop;
    }
    sheet_rows(&s, 0, rows, across);
    if (d->pool.is) {
        // Where it goes into still water that is white all along, and what is white drifts off, thins and is gone.
        size_t many = upper_n(place((double)(26.f / less)), 6), cols = within_n(place((double)(wide_ / 0.06f / less)), 9, 120); float pool = (float)d->pool.v, far = leastf(0.5f + 0.55f * wide_, 2.6f + rise * 2.f);
        // The front of the riser at that height: the water stands before the step it comes up to.
        float from = leastf(mostf(floorf(pool / rise), 0.f) * run - clear * 0.7f, ly); uint32_t first = (uint32_t)s.p.n;
        small_here(&s, 0.5f);
        for (size_t r = 0; r < many; r++) for (size_t j = 0; j < cols; j++) {
            float u = (float)r / (float)(many - 1), e = 2.f * (float)j / (float)(cols - 1) - 1.f, x = mid + e * (wide_ / 2.f + 0.05f + far * 0.42f * powf(u, 0.8f)), y = from - far * u * (1.f - 0.30f * e * e), lump = WAVE(x * 7.f, y * 7.f, 8) * 0.6f + WAVE(x * 19.f, y * 19.f, 9) * 0.4f, side = 1.f - grid_smoothstep(0.62f, 1.f, fabsf(e));
            float white = mostf(expf(-u * 2.1f) * (1.30f + 0.45f * lump) + 0.35f * WAVE(x * 2.3f, y * 2.3f, 10) * (1.f - u), 0.f) * side * (1.f - grid_smoothstep(0.7f, 1.f, u));
            sheet_put(&s, v3(x, y, pool + 0.012f + 0.035f * white * mostf(0.5f + 0.5f * lump, 0.f)), uv2(x, gone - y), white, 0.35f * (1.f - u));
        }
        sheet_rows(&s, first, many, cols);
    }
    return sheet_mesh(&s);
}

Why water_mesh(Mem *m, const RGrownWater *w, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    switch (w->is) {
        case GROWN_WATER_OF: {
            const Ground *g; int held; Why why = ground_of(m, &w->of, needs, &g, &held);
            if (why) return why;
            why = ground_water(m, &w->of, g, part, level, needs->threads, out);
            ground_done(needs, held);
            return why;
        }
        case GROWN_WATER_FALLS: return falls_mesh(m, &w->falls, level, needs, out);
        case GROWN_WATER_TERRACES: return terraces_mesh(m, &w->terraces, part, level, needs->threads, out);
        case GROWN_WATER_DOWN: *out = part == 1 ? wet_mesh(m, &w->down, level) : down_mesh(m, &w->down, level); return NULL;
        default: return "no such water";
    }
}
