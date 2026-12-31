// Where strands go: from the guides as they stand in a pose, by the locks they are of. The C of what src/groom/mod.rs says of a Groom.
#include "groom/in.h"

V3 groom_drift(V3 p, uint32_t seed) {
    float base[3], f[3], out[3] = {0.f, 0.f, 0.f};
    for (int k = 0; k < 3; k++) { base[k] = floorf(p.c[k]); float t = p.c[k] - base[k]; f[k] = t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
    int32_t at[3] = {to_i32(base[0]), to_i32(base[1]), to_i32(base[2])};
    for (uint32_t c = 0; c < 8; c++) {
        uint32_t o[3] = {c & 1, c >> 1 & 1, c >> 2 & 1};
        float w = 1.f;
        for (int k = 0; k < 3; k++) w *= o[k] ? f[k] : 1.f - f[k];
        uint32_t h = ((uint32_t)at[0] + o[0]) * 73856093u ^ ((uint32_t)at[1] + o[1]) * 19349663u ^ ((uint32_t)at[2] + o[2]) * 83492791u;
        for (uint32_t k = 0; k < 3; k++) out[k] += w * (luck_of(seed, h, k) * 2.f - 1.f);
    }
    return v3(out[0], out[1], out[2]);
}
float groom_long(const V3 *p, size_t n) {
    float sum = -0.f;
    for (size_t i = 1; i < n; i++) sum += len(sub(p[i], p[i - 1]));
    return sum;
}

V3 groom_stir_by(const GroomStir *s, V3 root, V3 p) {
    float much = len(s->turn);
    if (much < 1e-6f) return s->go;
    V3 out = sub(p, root), on = mul(s->turn, 1.f / much);
    float si = sinf(much), c = cosf(much);
    V3 turned = add(add(mul(out, c), mul(cross(on, out), si)), mul(on, dot(on, out) * (1.f - c)));
    return add(s->go, sub(turned, out));
}

// ---- the guides in a pose
static V3 way_by(const Xf *x, V3 v) {
    V3 o;
    for (int r = 0; r < 3; r++) { double s = -0.; for (int c = 0; c < 3; c++) s += x->m[r][c] * (double)v.c[c]; o.c[r] = (float)s; }
    return o;
}
typedef struct { const Groom *g; Xfs moves; Floats amounts; GroomPosed *p; } Posing;
static void pose_some(void *of, size_t from, size_t to) {
    const Posing *a = of;
    const Groom *g = a->g;
    const size_t n = g->n, points = a->p->n;
    Mem own;
    mem_open(&own);
    V3s at = {0};
    V4s ground = {0};
    SIZED(&own, at, n);
    SIZED(&own, ground, n);
    for (size_t i = from; i < to; i++) {
        const V3 *guide = SPAN(g->guides, i * n, n);
        const float *roof = SPAN(g->roof, i * n, n);
        copy(at.p, guide, n * sizeof *guide);
        copy(ground.p, SPAN(g->ground, i * n, n), n * sizeof *ground.p);
        V33 turn = {{{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}};
        for (size_t s = 0; s < g->stir.n; s++) {
            const GroomShape *shape = &AT(g->stir, s);
            float much = shape->shape < a->amounts.n ? AT(a->amounts, shape->shape) : 0.f;
            if (much == 0.f) continue;
            for (size_t k = 0; k < n; k++) AT(at, k) = add(AT(at, k), mul(groom_stir_by(&AT(shape->by, i), guide[0], guide[k]), much));
        }
        if (a->moves.n) {
            const Hang *hang = SPAN(g->hang, i * n, n);
            for (size_t k = 0; k < n; k++) {
                Xf x = rig_blend(a->moves, &hang[k]);
                AT(at, k) = xf_point(&x, AT(at, k));
                V4 *u = &AT(ground, k);
                V3 up = unit(way_by(&x, v4_way(u)));
                *u = (V4){{up.c[0], up.c[1], up.c[2], u->c[3]}};
                if (k == 0) for (int r = 0; r < 3; r++) turn.c[r] = way_by(&x, turn.c[r]);
            }
        }
        // Rounder than the guide's own few points.
        V3 *ats = SPAN(a->p->at, i * points, points);
        V4 *grounds = SPAN(a->p->ground, i * points, points);
        float *roofs = SPAN(a->p->roof, i * points, points);
        for (size_t j = 0; j < points; j++) {
            float x = (float)j / (float)(points - 1) * (float)(n - 1);
            size_t k = least_of(place((double)x), n - 2);
            float t = x - (float)k;
            V3 p0 = AT(at, k ? k - 1 : 0), p1 = AT(at, k), p2 = AT(at, k + 1), p3 = AT(at, least_of(k + 2, n - 1));
            for (int c = 0; c < 3; c++) {
                float e = p0.c[c], f = p1.c[c], h = p2.c[c], l = p3.c[c];
                ats[j].c[c] = f + 0.5f * t * (h - e + t * (2.f * e - 5.f * f + 4.f * h - l + t * (3.f * (f - h) + l - e)));
            }
            V4 u = AT(ground, k), v = AT(ground, k + 1);
            for (int c = 0; c < 4; c++) grounds[j].c[c] = mix(u.c[c], v.c[c], t);
            // By the edge of a hat it is under it still.
            roofs[j] = leastf(roof[k], roof[k + 1]);
        }
        AT(a->p->turn, i) = turn;
        AT(a->p->root, i) = AT(at, 0);
    }
    mem_close(&own);
}
GroomPosed groom_posed(Mem *m, const Groom *g, Xfs moves, Floats amounts, size_t points, unsigned threads) {
    if (g->n < 2 || points < 2) give_up("a hair of fewer than two points");
    size_t many = g->guides.n / g->n;
    GroomPosed p = {.n = points};
    SIZED(m, p.at, many * points);
    SIZED(m, p.ground, many * points);
    SIZED(m, p.roof, many * points);
    SIZED(m, p.turn, many);
    SIZED(m, p.root, many);
    share(many, 64, threads, pose_some, &(Posing){g, moves, amounts, &p});
    return p;
}
size_t groom_points(const Groom *g) {
    const RStyle *s = &g->style;
    float turn = FLT_MAX;
    if (s->wave.c[0] > 0.02f) turn = leastf(turn, s->wave.c[1]);
    if (s->curl.c[0] > 0.02f) turn = leastf(turn, s->curl.c[1]);
    size_t x = place((double)mostf(s->long_ / turn * 9.f, s->long_ / 0.9f));
    // Of a maker's own waves: enough for the closest of them to be round.
    float turns = 0.f;
    for (size_t i = 0; i < g->waves.n; i++) turns = mostf(turns, AT(g->tie, i).c[2] / AT(g->waves, i));
    if (g->waves.n) x = between(place((double)(turns * 14.f)), 20, 72);
    if (g->n > 120) give_up("a guide of more points than a strand may have");
    return between(x, g->n, 120);
}

// ---- strands
/// A strand's root as its three guides have it in a pose: where each begins, and how far it stands from it.
typedef struct { const V3 *at[3]; const V4 *ground[3]; const float *roof[3]; float w[3]; V3 off[3]; size_t n; } Led;
static Led led_of(const Groom *g, const GroomPosed *p, const GroomRoot *r) {
    Led l = {.n = p->n};
    for (int k = 0; k < 3; k++) {
        size_t by = r->by[k];
        l.w[k] = r->w[k];
        l.at[k] = SPAN(p->at, by * p->n, p->n);
        l.ground[k] = SPAN(p->ground, by * p->n, p->n);
        l.roof[k] = SPAN(p->roof, by * p->n, p->n);
        V3 d = sub(r->at, AT(g->guides, by * g->n));
        const V33 *t = &AT(p->turn, by);
        for (int c = 0; c < 3; c++) l.off[k].c[c] = t->c[0].c[c] * d.c[0] + t->c[1].c[c] * d.c[1] + t->c[2].c[c] * d.c[2];
    }
    return l;
}
/// Its line by its guides alone, at a share of their length; `still`: as if it stood where they do.
static V3 led_at(const Led *l, float u, bool still) {
    Along x = along_of(withinf(u, 0.f, 1.f), l->n);
    V3 o = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) {
        if (l->w[k] <= 0.f) continue;
        V3 a = l->at[k][x.k], b = l->at[k][x.k + 1];
        for (int c = 0; c < 3; c++) o.c[c] += l->w[k] * (a.c[c] + (b.c[c] - a.c[c]) * x.t + (still ? 0.f : l->off[k].c[c]));
    }
    return o;
}
/// How strands of a root's place go: those of short fur stray no further than they are long.
static RStyle own_style(const Groom *g, const GroomRoot *r) {
    RStyle s = g->style;
    if (g->varied) {
        float k = leastf(AT(g->tie, r->by[0]).c[2] / (s.long_ * g->cm), 1.f);
        s.wave.c[0] *= k; s.curl.c[0] *= k; s.loose *= k; s.frizz *= k; s.stray *= k;
    }
    return s;
}
/// How closely a lock of either size holds together, of what is usual: some are ropes, others fall open.
static float held(const Groom *g, uint32_t size, uint32_t i) { return groom_scalp(&g->style) ? 0.62f + 0.68f * luck_of(g->seed, i, 18 + 3 * size) : 1.f; }
/// By a maker's own numbers: how much hair clumps at a root, how much it curls and how stiff it is.
static V3 own_of(const Groom *g, const GroomRoot *r) {
    V3 o = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) o = add(o, mul(AT(g->own, r->by[k]), r->w[k]));
    return o;
}
/// How far round its curl a small lock is, of the middle of the band.
float groom_behind(const Groom *g, uint32_t i) { return TAU_ * g->style.band * (luck_of(g->seed, i, 16) - 0.5f); }

/// The middles of the locks: raw by their guides alone, lie as they lie. coil, of a large one: its curl, across, up, and how far round.
typedef struct { V3s raw, lie, coil; } Lines;
typedef struct { const Groom *g; const GroomPosed *p; Lines *large, *small; } Lining;
#define SHARE(k) ((float)(k) / (float)(n - 1))
static void line_large(void *of, size_t from, size_t to) {
    const Lining *a = of;
    const Groom *g = a->g;
    const size_t n = a->p->n;
    const float cm = g->cm, long_ = g->style.long_ * cm;
    for (size_t at = from; at < to; at++) {
        const GroomRoot *r = &AT(g->locks[0], at);
        const RStyle own_s = own_style(g, r), *s = &own_s;
        const uint32_t i = (uint32_t)at;
        Led led = led_of(g, a->p, r);
        V3 *raw = SPAN(a->large->raw, at * n, n), *out = SPAN(a->large->lie, at * n, n), *coil = SPAN(a->large->coil, at * n * 3, n * 3);
        for (size_t k = 0; k < n; k++) out[k] = raw[k] = led_at(&led, SHARE(k), false);
        V3 across = unit(cross(sub(raw[1], raw[0]), v4_way(&led.ground[0][0])));
        if (len(across) < 0.5f) across = v3(1.f, 0.f, 0.f);
        // Neighbours wave alike, more or less.
        V3 near = groom_drift(mul(r->at, 1.f / (2.6f * cm)), g->seed + 5);
        // Curls each go their own way round; waves drift from lock to lock, or what crosses at every turn is a mat.
        float phase = TAU_ * (s->curl.c[0] > 0.f ? near.c[0] * (1.f - s->untidy * 0.6f) + luck_of(g->seed, i, 11) * s->untidy : near.c[0] + luck_of(g->seed, i, 11) * s->untidy * 0.15f);
        // No two wave as far.
        float swell = 0.62f + 0.72f * luck_of(g->seed, i, 19);
        float stand = chance(g->seed, i, 12) * 0.9f + 0.35f, side = chance(g->seed, i, 13);
        float hand = luck_of(g->seed, i, 14) < 0.5f ? -1.f : 1.f;
        // Of curls some are corkscrews and some are wide: one of another is as much wider as it is longer.
        float own = s->curl.c[0] > 0.f ? withinf(1.f + 0.75f * chance(g->seed, i, 15) * s->untidy, 0.6f, 1.7f) : 1.f + 0.35f * chance(g->seed, i, 15) * mostf(s->untidy, 0.3f);
        float gone = 0.f;
        for (size_t k = 1; k < n; k++) {
            V3 along = unit(sub(raw[least_of(k + 1, n - 1)], raw[k - 1]));
            gone += len(sub(raw[k], raw[k - 1]));
            // Turned with the line, never about it.
            across = unit(sub(across, mul(along, dot(across, along))));
            V3 up = cross(across, along);
            float u = SHARE(k), begun = ease(gone / leastf(3.2f * cm, long_ * 0.4f));
            // Its own weight draws a long hair straight where it grows: it waves from beside the face on.
            float waved = groom_scalp(s) && s->long_ > 14.f ? ease((gone / cm - 1.f) / leastf(0.32f * s->long_, 14.f)) : begun;
            float curled = s->curls > 0.f ? ease((u - s->curls + 0.12f) / 0.3f) : begun;
            V3 d = {{0.f, 0.f, 0.f}};
#define PUT(x, y) d = add(d, add(mul(across, (x) * cm), mul(up, (y) * cm)))
            if (s->wave.c[0] > 0.f) {
                // One that waves closer goes less far, or it is folded and not waved.
                float mine = 1.f + 0.65f * (own - 1.f), t = TAU_ * gone / (s->wave.c[1] * cm * mine) + phase;
                float far = waved * leastf(sq(mine), 1.2f) * swell;
                // A wave lies mostly in the hair's own sheet.
                PUT(s->wave.c[0] * far * sinf(t), s->wave.c[0] * 0.12f * far * sinf(t + 1.1f));
            }
            if (s->curl.c[0] > 0.f) {
                float t = hand * TAU_ * gone / (s->curl.c[1] * cm * own) + phase;
                float wide_ = s->curl.c[0] * cm * curled * own * (1.f + 0.15f * u) * (1.f + 0.22f * sinf(0.45f * t + 9.f * phase));
                coil[k * 3] = mul(across, wide_);
                coil[k * 3 + 1] = mul(up, wide_);
                coil[k * 3 + 2] = v3(t, 0.f, 0.f);
            }
            PUT(s->loose * side * ease(u * 1.6f), s->loose * stand * ease(u * 2.2f));
            out[k] = add(out[k], d);
        }
    }
}
static void line_small(void *of, size_t from, size_t to) {
    const Lining *a = of;
    const Groom *g = a->g;
    const RStyle *s = &g->style;
    const size_t n = a->p->n;
    for (size_t at = from; at < to; at++) {
        const GroomRoot *r = &AT(g->locks[1], at);
        const uint32_t i = (uint32_t)at;
        Led led = led_of(g, a->p, r);
        V3 *raw = SPAN(a->small->raw, at * n, n), *lie = SPAN(a->small->lie, at * n, n);
        const V3 *raws = SPAN(a->large->raw, r->lock[0] * n, n), *lies = SPAN(a->large->lie, r->lock[0] * n, n), *coil = SPAN(a->large->coil, r->lock[0] * n * 3, n * 3);
        // A curl is a band wound up: what is of it goes round behind one another, not all on one line. One that hangs in the face is only bent.
        float behind = groom_behind(g, i), wide_ = 1.08f - 0.34f * luck_of(g->seed, i, 17), own = held(g, 0, r->lock[0]) * (g->own.n ? own_of(g, r).c[0] : 1.f);
        if (AT(g->side, r->by[0]) >= GROOM_WISP) wide_ = 0.4f * wide_;
        for (size_t k = 0; k < n; k++) {
            raw[k] = led_at(&led, SHARE(k), false);
            V3 q = add(lies[k], mul(sub(raw[k], raws[k]), 1.f - leastf(groom_gathered(s, 0, SHARE(k)) * own, 0.985f)));
            if (s->curl.c[0] > 0.f) {
                float t = coil[k * 3 + 2].c[0] + behind;
                q = add(q, mul(add(mul(coil[k * 3], cosf(t)), mul(coil[k * 3 + 1], sinf(t))), wide_));
            }
            lie[k] = q;
        }
    }
}
static Lines lines_of(Mem *m, const Groom *g, const GroomPosed *p, unsigned threads) {
    Lines large = {0}, small = {0};
    size_t big = g->locks[0].n * p->n, little = g->locks[1].n * p->n;
    Mem own;
    mem_open(&own);
    SIZED(&own, large.raw, big);
    SIZED(&own, large.lie, big);
    // Memory that is new is zeroes: the first of each lock's, and all where nothing curls.
    SIZED(&own, large.coil, big * 3);
    SIZED(m, small.raw, little);
    SIZED(m, small.lie, little);
    Lining a = {g, p, &large, &small};
    share(g->locks[0].n, 16, threads, line_large, &a);
    share(g->locks[1].n, 64, threads, line_small, &a);
    mem_close(&own);
    return small;
}

V3s groom_lies(Mem *m, const Groom *g, const GroomPosed *p, unsigned threads);
V3s groom_lies(Mem *m, const Groom *g, const GroomPosed *p, unsigned threads) { return lines_of(m, g, p, threads).lie; }

/// What lies under a strand at a place, by its guides there: the way out, how far over it, and how far it is up to what presses on it.
typedef struct { V3 up; float over, roof; } Lies;
static Lies lies_at(const Led *l, Along x, V3 q) {
    Lies o = {{{0.f, 0.f, 0.f}}, 0.f, FLT_MAX};
    for (int j = 0; j < 3; j++) {
        float w = l->w[j];
        if (w <= 0.f) continue;
        const V4 *a = &l->ground[j][x.k], *b = a + 1;
        float v[4];
        for (int c = 0; c < 4; c++) v[c] = mix(a->c[c], b->c[c], x.t);
        for (int c = 0; c < 3; c++) o.up.c[c] += w * v[c];
        float high = dot(sub(q, lerp(l->at[j][x.k], l->at[j][x.k + 1], x.t)), v3(v[0], v[1], v[2]));
        o.over += w * (v[3] + high);
        if (w > 0.12f) o.roof = leastf(o.roof, leastf(l->roof[j][x.k], l->roof[j][x.k + 1]) - high);
    }
    return o;
}
/// Where a hair of a part goes: toward the middle of it, more so toward the tip, and with that middle its own way: a part has a bend, a height and an end
/// of its own, and the next lies over or under it.
static V3 in_part(const Groom *g, const Led *led, const Led *mid, uint32_t part, bool wool, float u, V3 q) {
    const float wide_ = AT(g->parts, part).wide, long_ = leastf(groom_long(led->at[0], led->n), 6.f * wide_), more = u * u * (wool ? 0.5f : 1.f);
    const V3 on = led_at(mid, u, false), way = unit(sub(led_at(mid, u + 0.05f, true), led_at(mid, u - 0.05f, true))), up = lies_at(mid, along_of(withinf(u, 0.f, 1.f), mid->n), on).up, across = unit(cross(way, up));
#define OWN(k) luck_of(g->seed, part, k)
    // Together at the tip as a brush is that was wet once: not to a point.
    const float gathers = 0.78f * ease((u - 0.12f) / 0.95f) * (0.75f + 0.25f * OWN(132)) * (wool ? 0.6f : 1.f);
    q = lerp(q, add(on, mul(up, dot(sub(q, on), up))), gathers);
    const float aside = 0.16f * long_ * (OWN(133) - 0.5f) + 0.035f * long_ * sinf(TAU_ * (0.8f * u + OWN(134)));
    return add(q, add(mul(across, aside * more), mul(up, 0.13f * long_ * (OWN(135) - 0.25f) * more)));
#undef OWN
}
/// A hair whose waves are as long as a maker said. It goes as a brook does: what swings to and fro is the way it goes, not how far it is off a line, so no hair
/// is longer for its waves, and the more it curls the nearer it comes to rings. The hairs of a lock swing together and drift apart toward its end; the next lock
/// swings elsewhere, in another sheet, wider or closer; and what is out of its lock swings by itself.
static void strand_waved(const Groom *g, const GroomPosed *p, const Lines *locks, uint32_t i, V3 *out) {
    const GroomRoot *r = &AT(g->roots, i);
    const size_t n = p->n;
    const uint32_t seed = g->seed, small = r->lock[1], lock = r->part ? r->part - 1 : r->lock[0], salt = r->part ? 140 : 160;
    const Led led = led_of(g, p, r), mid = r->part ? led_of(g, p, &AT(g->parts, r->part - 1)) : (Led){0};
    const bool locked = locks->lie.n > 0, loose = r->loose;
    const V3 *raws = locked ? SPAN(locks->raw, r->lock[1] * n, n) : NULL, *laid = locked ? SPAN(locks->lie, r->lock[1] * n, n) : NULL, mine = own_of(g, r);
    float wave = 0.f, all = 0.f, f[8];
    for (int k = 0; k < 3; k++) { wave += r->w[k] * AT(g->waves, r->by[k]); all += r->w[k] * groom_long(led.at[k], n); }
#define LOCK(k) luck_of(seed, lock, salt + (k))
    for (uint32_t k = 0; k < 8; k++) f[k] = luck_of(seed, i, 30 + k);
    const float end = r->long_ * (r->part && !loose ? 1.f - 0.22f * LOCK(0) : 1.f), long_ = all * end, clump = mine.c[0], curl = mine.c[1];
    // How far the hairs of a lock differ from one another: the less the more they clump.
    const float apart = 1.25f - clump;
    // How far the way swings, radians: at 1 past a right angle, where one wave touches the next. Over 0.7 it goes round and round as well.
    const float swing = 2.05f * leastf(curl, 0.8f) / 0.8f * (loose ? 0.25f + 0.65f * f[2] : (0.65f + 0.6f * LOCK(1)) * (1.f + 0.22f * apart * chance(seed, i, 45)));
    const float rings = ease((curl - 0.7f) / 0.3f), hand = LOCK(2) < 0.5f ? -1.f : 1.f;
    const float each = mostf(wave * (loose ? 0.9f + 1.1f * f[4] : (0.75f + 0.55f * LOCK(3)) * (1.f + 0.08f * apart * chance(seed, i, 46))), 1e-4f);
    const float begins = TAU_ * (loose ? f[5] : LOCK(4) + apart * (0.16f * (luck_of(seed, small, 47) - 0.5f) + 0.07f * chance(seed, i, 48)));
    // The sheet it swings in lies along the skin, more or less.
    const float tilt = (loose ? 2.4f * (f[6] - 0.5f) : 1.3f * (LOCK(5) - 0.5f) + 0.4f * apart * chance(seed, small, 49)), ct = cosf(tilt), st = sinf(tilt);
    const float gathers = loose ? 0.f : (r->under ? 0.45f : 1.f) * clump, close = loose ? 0.f : (r->under ? 0.3f : 1.f) * clump * held(g, 1, small);
    const float high = long_ * (loose ? 0.04f + 0.22f * f[0] * f[0] : r->under ? 0.05f * f[1] : (0.02f + 0.14f * f[0] * f[0]) * (1.f - 0.85f * clump)) + (r->part && !loose ? 0.16f * long_ * (LOCK(6) - 0.2f) : 0.f);
    const float aside = long_ * (loose ? 0.5f * (f[3] - 0.5f) : (0.20f - 0.15f * clump) * (f[3] - 0.5f)) + (r->part && !loose ? 0.30f * long_ * (LOCK(7) - 0.5f) : 0.f);
    const float step = long_ / (float)(n - 1);
    float at = 0.f, side = 0.f, up_ = 0.f;
    for (size_t j = 0; j < n; j++) {
        const float s = SHARE(j), u = withinf(at / mostf(all, 1e-6f), 0.f, 1.f), t = s * (2.f - s);
        const Along x = along_of(u, n);
        V3 q = led_at(&led, u, false);
        if (locked) q = add(lerp(laid[x.k], laid[x.k + 1], x.t), mul(sub(q, lerp(raws[x.k], raws[x.k + 1], x.t)), 1.f - 0.75f * ease(s * 1.1f) * leastf(close, 1.f)));
        Lies l = lies_at(&led, x, q);
        if (r->part) {
            // Together toward the end of the lock and flat on the way there: a ribbon that comes to a point, not a cone.
            const V3 on = led_at(&mid, u, false), away = sub(q, on);
            q = sub(q, mul(away, gathers * 0.92f * ease((s - 0.10f) / 1.02f)));
        }
        const V3 way = unit(sub(led_at(&led, u + 0.05f, true), led_at(&led, u - 0.05f, true))), across = unit(cross(way, l.up));
        q = add(q, add(mul(across, side * ct - up_ * st + aside * s * s), mul(l.up, mostf(side * st + up_ * ct, -0.02f * long_) + high * t)));
        l = lies_at(&led, x, q);
        const float least_ = long_ * 0.02f * ease(s * 8.f) * (0.3f + 1.7f * f[1]);
        if (l.over < least_) q = add(q, mul(l.up, leastf(least_ - l.over, 0.5f * long_)));
        if (l.roof < 2e-4f && s > 0.f) q = sub(q, mul(l.up, leastf(2e-4f - l.roof, mostf(l.over, 0.f) * 0.9f)));
        out[j] = q;
        // On to the next: where it grows a hair is straight, and it swings the more the farther out.
        const float gone = (s + 0.5f / (float)(n - 1)) * long_, much = ease(gone / (0.55f * leastf(each, 2.f * long_))) * (0.75f + 0.35f * s), round_ = TAU_ * gone / each + begins;
        const float turn = mix(swing * much * sinf(round_), hand * TAU_ * gone / each * ease(gone / each), rings), lift = 0.42f * swing * much * cosf(round_) * (1.f - rings);
        at += step * cosf(lift) * mostf(cosf(turn), rings > 0.f ? cosf(turn) + 0.30f * rings : -1.f);
        side += step * cosf(lift) * sinf(turn);
        up_ += step * sinf(lift) + step * 0.10f * rings;
        at = mostf(at, 0.f);
    }
    out[0] = led_at(&led, 0.f, false);
#undef LOCK
}
static void strand_make(const Groom *g, const GroomPosed *p, const Lines *locks, uint32_t i, V3 *out) {
    if (g->waves.n) { strand_waved(g, p, locks, i, out); return; }
    const GroomRoot *r = &AT(g->roots, i);
    const RStyle own_s = own_style(g, r), *s = &own_s;
    const float cm = g->cm;
    const size_t n = p->n;
    const Led led = led_of(g, p, r);
    const bool locked = locks->lie.n > 0;
    const V3 *raws = locked ? SPAN(locks->raw, r->lock[1] * n, n) : NULL, *laid = locked ? SPAN(locks->lie, r->lock[1] * n, n) : NULL;
    const float long_ = s->long_ * cm * r->long_;
    const Led mid = r->part ? led_of(g, p, &AT(g->parts, r->part - 1)) : (Led){0};
    // A hair's own small bends: two slow waves of its own each way, larger toward the tip.
    float f[8];
    for (uint32_t k = 0; k < 8; k++) f[k] = luck_of(g->seed, i, 30 + k);
    const V3 mine = g->own.n ? own_of(g, r) : v3(0.f, 0.f, 0.f);
    // Wool is crimped; a hair of a coat has a bend and a height of its own, or all of them lie like bristles of one brush.
    const float frizz = r->under ? 0.05f * long_ : s->frizz * cm, rises = g->own.n ? long_ * (r->under ? 0.10f * f[1] : (0.02f + 0.20f * f[0] * f[0]) * (1.f - 0.55f * mine.c[0]) + (r->loose ? 0.10f : 0.f)) : 0.f;
    const float bends = g->own.n ? long_ * (0.22f - 0.12f * mine.c[0]) * (f[3] - 0.5f) : 0.f, winds = g->own.n && !r->under ? mine.c[1] : 0.f;
    const float round_ = TAU_ * (0.75f + 3.f * winds) * r->long_;
    // One out of its lock goes wide, slowly.
    const float wide_ = r->loose ? s->stray * cm * (0.3f + 0.7f * luck_of(g->seed, i, 44)) : 0.f;
    const float stands = r->loose ? (0.1f + 0.5f * luck_of(g->seed, i, 40)) * s->stray * cm : 0.f;
    // One lock that hangs in the face is close, or its hairs are a net over the cheek.
    const bool alone = groom_scalp(&g->style) && AT(g->side, r->by[0]) >= GROOM_WISP && s->comb.is != COMB_ROWS;
    const float close = alone ? (r->loose ? 0.8f : 1.35f) : r->loose ? 0.25f : held(g, 1, r->lock[1]) * (g->own.n ? (r->under ? 0.25f : 1.f) * mine.c[0] : 1.f);
    const bool roped = s->rope > 0.f, knot = s->comb.is == COMB_KNOT;
    V3 row = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 3; k++) row = add(row, mul(AT(g->tie, r->by[k]), r->w[k]));
    // Its own place across the rope it is in, and which of three it is of.
    const float turn0 = TAU_ * luck_of(g->seed, i, 41), deep = sqrtf(luck_of(g->seed, i, 42)) * (r->loose ? 1.25f : 1.f), third = floorf(luck_of(g->seed, i, 43) * 3.f);
#define BEND(a, b) sinf(TAU_ * (u * long_ / cm * (0.16f + 0.34f * (a)) + (b)))
#define STRAY(a, b) (sinf(TAU_ * (u * mostf(long_ / cm / (16.f + 14.f * (a)), 0.25f) + (b))) - sinf(TAU_ * (b)))
    const float end = leastf(r->long_, 1.f) * (r->part ? 1.f - 0.16f * luck_of(g->seed, r->part - 1, 136) : 1.f);
    for (size_t j = 0; j < n; j++) {
        const float u = SHARE(j) * end, much = frizz * ease(u * 3.f) * (0.4f + 0.6f * u);
        const Along x = along_of(u, n);
        V3 q = led_at(&led, u, false);
        if (locked) {
            const Along y = along_of(withinf(u, 0.f, 1.f), n);
            q = add(lerp(laid[y.k], laid[y.k + 1], y.t), mul(sub(q, lerp(raws[y.k], raws[y.k + 1], y.t)), 1.f - leastf(groom_gathered(s, 1, u) * close, 0.985f)));
        }
        if (roped) {
            float gone = (u - row.c[0]) * row.c[2];
            float into = knot ? ease((u - row.c[0]) * row.c[2] / (1.2f * cm) + 0.5f) : ease(gone / ((1.6f * s->rope + 0.3f) * cm));
            if (into > 0.f) {
                V3 mid = led_at(&led, u, true);
                float e = 0.6f / (float)(n - 1);
                V3 along = unit(sub(led_at(&led, u + e, true), led_at(&led, u - e, true))), up = lies_at(&led, x, mid).up;
                up = unit(sub(up, mul(along, dot(up, along))));
                V3 across = cross(up, along);
                float far = gone + row.c[1], left = (1.f - u) * row.c[2];
                V2 o = groom_across(s, far / cm, left / cm, turn0, deep, third, groom_drift(v3(far / (1.1f * cm), (float)r->by[0] * 3.7f, 0.5f), g->seed + 6));
                q = lerp(q, add(mid, add(mul(across, o.c[0] * cm), mul(up, o.c[1] * cm))), into);
            }
        }
        q = add(q, v3(much * (BEND(f[0], f[1]) + 0.5f * BEND(f[2] + 1.f, f[3])), much * (BEND(f[4], f[5]) + 0.5f * BEND(f[1] + 1.f, f[6])), much * (BEND(f[6], f[7]) + 0.5f * BEND(f[3] + 1.f, f[4]))));
        if (wide_ > 0.f) {
            float far = wide_ * ease(u * 1.6f) * 0.7f;
            q = add(q, v3(far * STRAY(f[0], f[4]), far * STRAY(f[1], f[5]), 0.6f * far * STRAY(f[2], f[6])));
        }
        Lies l = lies_at(&led, x, q);
        if (g->own.n) {
            const V3 way = sub(led_at(&led, u + 0.05f, true), led_at(&led, u - 0.05f, true)), across = unit(cross(unit(way), l.up));
            q = add(q, add(mul(l.up, rises * u * (2.f - u) * 0.6f), mul(across, bends * u * u)));
            if (winds > 0.f) {
                // The hairs of a lock wind together, and the next lock begins elsewhere.
                const float t = round_ * u + TAU_ * luck_of(g->seed, r->lock[1], 16), far = 0.11f * winds * long_ * ease(u * 4.f);
                q = add(q, add(mul(across, far * (cosf(t) - 1.f)), mul(l.up, far * (0.8f + sinf(t)))));
            }
            if (r->part) q = in_part(g, &led, &mid, r->part - 1, r->under, u, q);
            l = lies_at(&led, x, q);
        }
        if (stands > 0.f) q = add(q, mul(l.up, stands * ease(u * 2.f)));
        // Never into what is under it, nor through what lies on it.
        float least_ = 0.012f * cm * ease(u * 12.f) * (0.5f + 1.5f * f[2]);
        if (l.over < least_) q = add(q, mul(l.up, leastf(least_ - l.over, 2.f * cm)));
        float room = 0.03f * cm;
        if (l.roof < room && u > 0.f) q = sub(q, mul(l.up, leastf(room - l.roof, mostf(l.over, 0.f) * 0.9f)));
        out[j] = q;
    }
    // Its root stays where it grows.
    out[0] = led_at(&led, 0.f, false);
}
typedef struct { const Groom *g; const GroomPosed *p; const Lines *locks; Ids picked; GroomStrands *out; } Making;
static void strands_some(void *of, size_t from, size_t to) {
    const Making *a = of;
    for (size_t i = from; i < to; i++) {
        uint32_t which = AT(a->picked, i);
        strand_make(a->g, a->p, a->locks, which, SPAN(a->out->at, i * a->p->n, a->p->n));
        AT(a->out->wide, i) = AT(a->g->roots, which).wide * a->g->style.wide * 1e-6f;
    }
}
GroomStrands groom_some(Mem *m, const Groom *g, const GroomPosed *p, Ids picked, unsigned threads) {
    GroomStrands o = {.n = p->n};
    SIZED(m, o.at, picked.n * p->n);
    SIZED(m, o.wide, picked.n);
    SIZED(m, o.which, picked.n);
    copy(o.which.p, picked.p, picked.n * sizeof *picked.p);
    Mem own;
    mem_open(&own);
    Lines locks = {0};
    if (g->locks[1].n) locks = lines_of(&own, g, p, threads);
    share(picked.n, 256, threads, strands_some, &(Making){g, p, &locks, picked, &o});
    mem_close(&own);
    return o;
}
typedef struct { const Groom *g; const GroomPosed *p; const Lines *locks; GroomEach each; void *of; } Telling;
static void each_some(void *of, size_t from, size_t to) {
    const Telling *a = of;
    Mem own;
    mem_open(&own);
    V3s line = {0};
    SIZED(&own, line, a->p->n);
    for (size_t i = from; i < to; i++) { strand_make(a->g, a->p, a->locks, (uint32_t)i, line.p); a->each(a->of, (uint32_t)i, line.p, line.n); }
    mem_close(&own);
}
void groom_each(const Groom *g, const GroomPosed *p, unsigned threads, GroomEach each, void *of) {
    Mem own;
    mem_open(&own);
    Lines locks = {0};
    if (g->locks[1].n) locks = lines_of(&own, g, p, threads);
    share(g->roots.n, 256, threads, each_some, &(Telling){g, p, &locks, each, of});
    mem_close(&own);
}
GroomStrands groom_strands(Mem *m, const Groom *g, const GroomPosed *p, size_t of, unsigned threads) {
    of = of ? of : 1;
    Mem own;
    mem_open(&own);
    Ids picked = {0};
    SIZED(&own, picked, (g->roots.n + of - 1) / of);
    for (size_t i = 0; i < picked.n; i++) AT(picked, i) = (uint32_t)(i * of);
    GroomStrands o = groom_some(m, g, p, picked, threads);
    mem_close(&own);
    return o;
}
GroomTint groom_tint(const Groom *g, uint32_t i) {
    GroomTint t = groom_tinted(&g->look, g->seed, i, AT(g->roots, i).lock[1]);
    if (i < g->tones.n) t.own = (RV3Opt){true, AT(g->tones, i)};
    if (i < g->tips.n) t.tip = (RV3Opt){true, AT(g->tips, i)};
    return t;
}
/// A coat is a finger deep and lies over skin: of the light that meets it more comes back from its first hairs than from a head's, so each has
/// to be darker than even a brow's for the whole to be seen in the colour it was painted.
float groom_thin(const Groom *g) {
    // By a maker's own numbers it has wool under it, and is a mass as a head of hair is.
    if (g->own.n) return 0.f;
    if (g->varied && !strcmp(g->kind, "fur")) return 2.4f;
    if (!strcmp(g->kind, "beard") || !strcmp(g->kind, "moustache") || !strcmp(g->kind, "goatee")) return 0.9f;
    // A crop of some centimetres is as thick as any head of hair; only what is shorn has the skin behind it.
    return groom_scalp(&g->style) ? 1.f - ease((g->style.long_ - 0.6f) / 7.f) : 1.f - ease((g->style.long_ - 2.f) / 18.f);
}
GroomLines groom_lines(Mem *m, const Groom *g, Xfs moves, Floats amounts, size_t of, unsigned threads) {
    Mem own;
    mem_open(&own);
    GroomPosed p = groom_posed(&own, g, moves, amounts, groom_points(g), threads);
    GroomLines o = {.s = groom_strands(m, g, &p, of, threads), .look = &g->look, .tones = g->tones, .tips = g->tips, .seed = g->seed, .thin = groom_thin(g)};
    mem_close(&own);
    SIZED(m, o.lock, o.s.which.n);
    for (size_t i = 0; i < o.lock.n; i++) AT(o.lock, i) = AT(g->roots, AT(o.s.which, i)).lock[0];
    return o;
}
void groom_places(Mem *m, const Groom *g, V3s *at, V3s *up) {
    *at = *up = (V3s){0};
    SIZED(m, *at, g->roots.n);
    SIZED(m, *up, g->roots.n);
    for (size_t i = 0; i < g->roots.n; i++) {
        const GroomRoot *r = &AT(g->roots, i);
        AT(*at, i) = r->at;
        AT(*up, i) = v4_way(&AT(g->ground, r->by[0] * g->n));
    }
}
void groom_painted(Groom *g, V3s tones) {
    g->tones = tones;
    // Of no strands at all it is black, as the Rust has it.
    if (!tones.n && g->roots.n) return;
    float n = (float)most_of(tones.n, 1);
    for (int k = 0; k < 3; k++) {
        float sum = -0.f;
        for (size_t i = 0; i < tones.n; i++) sum += AT(tones, i).c[k];
        g->look.color.c[k] = sum / n;
    }
}
/// What it takes to keep, bytes.
size_t groom_bytes(const Groom *g) { return (g->roots.n + g->locks[0].n + g->locks[1].n) * sizeof(GroomRoot) + g->guides.n * (12 + 16 + 4 + sizeof(Hang)); }
/// The box of its strands, by its guides.
Box3 groom_bounds(const Groom *g) {
    Box3 b = {{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}};
    for (size_t i = 0; i < g->guides.n; i++) { b.lo = lower(b.lo, AT(g->guides, i)); b.hi = upper(b.hi, AT(g->guides, i)); }
    return b;
}
