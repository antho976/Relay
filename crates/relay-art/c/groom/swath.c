// See swath.h. A body is a grid: across it from line to line, along it from root to tip, a place and the way out at each point. All that is laid on it is a
// share across, a share along and a height, so that a strip lies on it over its whole width and never cuts through the next.
#include "groom/swath.h"
#include "groom/in.h"
#include "mesh/bvh.h"
#include "mesh/winding.h"

enum { KINDS = 8, HUES = 8, WIDE_PX = 256, HIGH_PX = 1024, FINE = 8, MOST_NA = 65, MOST_NT = 400, MOST_UN = 240, FEW_PTS = 8, MOST_PTS = 40 };
/// The pictures of one hue: the closed body, full strips, strips one sees through, few hairs, single ones.
enum { SOLID, DENSE, TIGHT, MID, MID2, THIN, THIN2, WISP };
#define WIDEST 0.018f                                           /* a strip as wide as this lies as high as is said below; a narrower one lower */
typedef struct {
    const GroomSwath *s;
    size_t na, nt, runs, ua, un;                                // points across and along; how often its picture is laid across the body; its own quads
    bool round_;
    float wid, long_, turns, pieces, strip, high;               // metres; radians; strips one behind another; how wide one is; how high they lie, 1 as said
    uint32_t id;
    bool crossed; V3 where;                                     // it goes through itself, and there
    Ids line;                                                   // the line nearest to each point across
    V3s at, up;
} Body;
LIST(Body, Bodies);
typedef struct { float c[6]; } Hue;
LIST(Hue, Hues);
typedef struct { V3 color; float high, a, tilt; } Dot_;
LIST(Dot_, Dots);
typedef struct { const GroomSwathed *o; const GroomSwathWith *with; const Bvh *skin; const V3s *ways; const Winding *round_; Bodies all; Hue mid[HUES]; size_t hues, sets; Ids hue; float hair_px; GroomSwathes *out; } Work;

static float bell(uint32_t seed, uint32_t i, uint32_t k) { return 2.f * chance(seed, i, k); }       // about as far from 0 as 1
static float among(float lo, float hi, uint32_t seed, uint32_t i, uint32_t k) { return lo + (hi - lo) * luck_of(seed, i, k); }

// ---- the body
static V3 round4(V3 a, V3 b, V3 c, V3 d, float t) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = b.c[k] + 0.5f * t * (c.c[k] - a.c[k] + t * (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k] + t * (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
    return o;
}
/// The way out of the skin at a place, and how far out it is, below 0 in it; far off where there is none.
static float ground_at(const Work *w, V3 p, V3 *up) {
    Near n;
    *up = v3(0.f, 0.f, 1.f);
    if (!w->ways->n || !bvh_nearest(w->skin, p, FLT_MAX, &n)) return 1e3f;
    const V3 face = AT(*w->ways, n.tri), off = sub(p, n.at);
    const float d = len(off);
    // Beside the rim of an open skin, under a neck, it is not in it; nor is a tail that hangs far below the sharp edge of a bust, where the nearest face looks anywhere.
    const bool out = dot(off, face) >= -0.5f * d || (d > 0.003f && !(winding_at(w->round_, p) > 0.5f));
    *up = d > 0.004f && out ? mul(off, 1.f / d) : face;
    return out ? d : -d;
}
#define ON(b, list, i, j) AT((b)->list, (i) * (b)->nt + (j))
static size_t beside(const Body *b, size_t i, int step) {
    if (b->round_) return step < 0 ? (i ? i - 1 : b->na - 2) : i + 1 < b->na ? i + 1 : 1;       // its last row lies on its first
    return step < 0 ? (i ? i - 1 : 0) : least_of(i + 1, b->na - 1);
}
static V3 way_at(const Body *b, size_t i, size_t j) {
    return unit(cross(sub(ON(b, at, beside(b, i, 1), j), ON(b, at, beside(b, i, -1), j)), sub(ON(b, at, i, least_of(j + 1, b->nt - 1)), ON(b, at, i, j ? j - 1 : 0))));
}
/// The ways evened out, `whole_` of what lies round each point added to its own.
static void evened(Mem *own, Body *b, int times) {
    V3s was = {0};
    SIZED(own, was, b->up.n);
    for (int turn = 0; turn < times; turn++) {
        copy(was.p, b->up.p, was.n * sizeof *was.p);
        for (size_t i = 0; i < b->na; i++) for (size_t j = 0; j < b->nt; j++) {
            V3 s = AT(was, i * b->nt + j);
            s = add(s, mul(add(AT(was, i * b->nt + (j ? j - 1 : 0)), AT(was, i * b->nt + least_of(j + 1, b->nt - 1))), 0.5f));
            s = add(s, mul(add(AT(was, beside(b, i, -1) * b->nt + j), AT(was, beside(b, i, 1) * b->nt + j)), 0.5f));
            AT(b->up, i * b->nt + j) = unit(s);
        }
    }
}
/// Broad waves across it, as hair falls into: each a crest of its own height that wanders a little.
static void waved(Body *b, float wide_) {
    const size_t n = between(place((double)(b->wid / wide_ + 0.5f)), 2, 60);
    for (size_t i = 0; i < b->na; i++) for (size_t j = 0; j < b->nt; j++) {
        const float a = (float)i / (float)(b->na - 1), t = (float)j / (float)(b->nt - 1);
        float sum = 0.f;
        for (uint32_t k = 0; k < n; k++) {
            float d = a - ((float)k + among(0.2f, 0.8f, b->id, k, 1)) / (float)n - 0.42f / (float)n * bell(b->id, k, 2) * (t - 0.3f);
            if (b->round_) d -= roundf(d);
            sum += among(0.5f, 1.f, b->id, k, 3) * expf(-sq(d * (float)n / 0.34f));
        }
        V3 *p = &ON(b, at, i, j);
        *p = add(*p, mul(ON(b, up, i, j), 0.13f * wide_ * sum * ease(t * 5.f)));
    }
    if (b->round_) for (size_t j = 0; j < b->nt; j++) ON(b, at, b->na - 1, j) = ON(b, at, 0, j);
}
static void body_some(void *of, size_t from, size_t to) {
    Work *w = of;
    for (size_t nth = from; nth < to; nth++) {
        Body *b = &AT(w->all, nth);
        const GroomSwath *s = b->s;
        const size_t k = s->lines, n = s->points, fine = (n - 1) * FINE + 1;
        const V3 *in = SPAN(w->o->at, s->first, k * n);
        Mem own;
        mem_open(&own);
        // Along each line first, evenly by its length.
        V3s l = {0}, row = {0};
        Floats sum = {0}, gone = {0};
        SIZED(&own, l, fine);
        SIZED(&own, row, k * b->nt);
        for (size_t i = 0; i < k; i++) {
            const V3 *p = in + i * n;
            for (size_t q = 0; q < fine; q++) {
                const size_t x = least_of(q / FINE, n - 2);
                AT(l, q) = round4(x ? p[x - 1] : sub(mul(p[0], 2.f), p[1]), p[x], p[x + 1], x + 2 < n ? p[x + 2] : sub(mul(p[x + 1], 2.f), p[x]), (float)(q - x * FINE) / (float)FINE);
            }
            groom_even(&own, &sum, l.p, fine, SPAN(row, i * b->nt, b->nt), b->nt);
        }
        // Then across, evenly by how far apart they are.
        PUSH(&own, gone, 0.f);
        for (size_t i = 1; i < k; i++) { float d = 0.f; for (size_t j = 0; j < b->nt; j++) d += len(sub(AT(row, i * b->nt + j), AT(row, (i - 1) * b->nt + j))) / (float)b->nt; PUSH(&own, gone, AT(gone, i - 1) + d); }
        for (size_t i = 0, x = 0; i < b->na; i++) {
            const float want = AT(gone, k - 1) * (float)i / (float)(b->na - 1);
            while (x + 2 < k && AT(gone, x + 1) <= want) x++;
            const float d = AT(gone, x + 1) - AT(gone, x), t = d > 0.f ? withinf((want - AT(gone, x)) / d, 0.f, 1.f) : 0.f;
            AT(b->line, i) = (uint32_t)(x + (t > 0.5f));
            for (size_t j = 0; j < b->nt; j++) {
                const V3 p1 = AT(row, x * b->nt + j), p2 = AT(row, (x + 1) * b->nt + j);
                const V3 p0 = x ? AT(row, (x - 1) * b->nt + j) : b->round_ ? AT(row, (k - 2) * b->nt + j) : sub(mul(p1, 2.f), p2), p3 = x + 2 < k ? AT(row, (x + 2) * b->nt + j) : b->round_ ? AT(row, b->nt + j) : sub(mul(p2, 2.f), p1);
                ON(b, at, i, j) = round4(p0, p1, p2, p3, t);
            }
        }
        // Lines that lie in no order: then the body goes through itself.
        double turned = 0., whole_ = 0.;
        V3 at = v3(0.f, 0.f, 0.f);
        // By how the ways of cells that are next to each other go; near a parting, or where they are gathered to be tied, lines come together and nothing is said by that.
        Floats across = {0};
        float widest = 0.f;
        for (size_t j = 0; j < b->nt; j++) { float d = 0.f; for (size_t i = 0; i + 1 < b->na; i++) d += len(sub(ON(b, at, i + 1, j), ON(b, at, i, j))); PUSH(&own, across, d); widest = mostf(widest, d); }
        for (size_t i = 0; i + 2 < b->na; i++) for (size_t j = b->nt / 4; j + 1 < b->nt; j++) {
            if (AT(across, j) < 0.3f * widest) continue;
            V3 way[2];
            for (size_t k = 0; k < 2; k++) way[k] = cross(sub(ON(b, at, i + k + 1, j), ON(b, at, i + k, j)), sub(ON(b, at, i + k, j + 1), ON(b, at, i + k, j)));
            const float a = len(way[0]), c = len(way[1]);
            whole_ += (double)a;
            if (dot(way[0], way[1]) < -0.5f * a * c) { if (turned <= 0.) at = ON(b, at, i + 1, j); turned += (double)a; }
        }
        b->crossed = !b->round_ && turned > 0.03 * whole_;
        b->where = at;
        // Out of the skin, a little over it but where it begins.
        const float clear = 0.0025f * leastf(b->high, 1.f);
        double side = 0.;
        for (int turn = 0; turn < 3; turn++) for (size_t i = 0; i < b->na; i++) for (size_t j = 0; j < b->nt; j++) {
            V3 up, *p = &ON(b, at, i, j);
            const float high = ground_at(w, *p, &up), least_ = clear * leastf(1.f, 0.3f + 6.f * (float)j / (float)(b->nt - 1));
            if (high < least_) *p = add(*p, mul(up, least_ - high));
        }
        // Its front looks away from its own middle where it is round, else away from the skin, by what of it is nearest to that.
        for (size_t j = 0; j < b->nt; j++) {
            V3 mid = v3(0.f, 0.f, 0.f);
            for (size_t i = 0; i + 1 < b->na; i++) mid = add(mid, mul(ON(b, at, i, j), 1.f / (float)(b->na - 1)));
            for (size_t i = 0; i < b->na; i++) {
                const V3 p = ON(b, at, i, j), n_ = way_at(b, i, j);
                V3 up;
                ON(b, up, i, j) = n_;
                if (b->round_) side += (double)dot(sub(p, mid), n_);
                else { const float high = ground_at(w, p, &up); side += (double)(dot(up, n_) / (fabsf(high) + 0.005f)); }
            }
        }
        if (side < 0.) for (size_t i = 0; i < b->up.n; i++) AT(b->up, i) = mul(AT(b->up, i), -1.f);
        evened(&own, b, 3);
        const float wave = s->lock < 0.f ? withinf(b->wid / 7.f, 0.44f * b->strip, 2.f * b->strip) : s->lock;
        if (wave > 1e-4f) {
            waved(b, wave);
            for (size_t i = 0; i < b->na; i++) for (size_t j = 0; j < b->nt; j++) {
                const V3 was = ON(b, up, i, j), now = way_at(b, i, j);
                AT(l, 0) = add(mul(now, dot(now, was) < 0.f ? -1.f : 1.f), mul(was, 0.35f));
                ON(b, up, i, j) = unit(AT(l, 0));
            }
        }
        mem_close(&own);
    }
}
/// How it is cut up, before it is laid: from the lines alone.
static void planned(Mem *m, const GroomSwathed *o, Body *b) {
    const GroomSwath *s = b->s;
    const V3 *p = SPAN(o->at, s->first, s->lines * s->points);
    const size_t n = s->points;
    float far = 0.f;
    for (size_t i = 0; i < s->lines; i++) b->long_ += groom_long(p + i * n, n) / (float)s->lines;
    for (size_t j = 0; j < n; j++) { for (size_t i = 1; i < s->lines; i++) b->wid += len(sub(p[i * n + j], p[(i - 1) * n + j])) / (float)n; far = mostf(far, len(sub(p[j], p[(s->lines - 1) * n + j]))); }
    b->round_ = s->lines > 3 && far < 0.02f * b->wid;
    const V3 *l = p + s->lines / 2 * n;
    for (size_t j = 2; j < n; j++) b->turns += acosf(withinf(dot(unit(sub(l[j], l[j - 1])), unit(sub(l[j - 1], l[j - 2]))), -1.f, 1.f));
    b->strip = withinf(0.12f * b->wid, 0.005f, 0.020f);
    b->high = b->strip / WIDEST;
    // One strip goes no farther than some three quarters of a turn: what winds is dressed by pieces.
    b->pieces = b->turns > 4.f ? b->turns / 2.6f : 1.f;
    const size_t seg = between(place((double)(3.f + b->turns / b->pieces / 0.24f + b->long_ / b->pieces / 0.06f)), 4, 16);
    b->na = between(place((double)(b->wid / 0.005f)), 12, MOST_NA - 1) + 1;
    b->nt = between(place((double)(24.f + 8.f * b->turns)), 24, MOST_NT);
    b->runs = b->round_ ? 2 * between(place((double)(b->wid / 0.038f + 0.5f)), 1, 20) : between(place((double)(b->wid / 0.019f + 0.5f)), 1, 40);
    b->ua = b->runs * (b->wid > 0.06f ? between(place(ceil((double)(b->wid / (float)b->runs / 0.009f))), 1, 4) : most_of(2, place(ceil(8. / (double)b->runs))));
    b->un = most_of(between(place((double)((float)seg * b->pieces + 0.5f)), 4, 120), least_of(place((double)(b->turns / 0.3f)), MOST_UN));
    SIZED(m, b->line, b->na);
    SIZED(m, b->at, b->na * b->nt);
    SIZED(m, b->up, b->na * b->nt);
}
static V3 of_grid(const Body *b, const V3s *l, float a, float t) {
    a = b->round_ ? a - floorf(a) : withinf(a, -0.15f, 1.15f);
    a *= (float)(b->na - 1);
    t = withinf(t, 0.f, 1.f) * (float)(b->nt - 1);
    const size_t i = least_of(place((double)a), b->na - 2), j = least_of(place((double)t), b->nt - 2);
    const float u = a - (float)i, v = t - (float)j;
    return lerp(lerp(AT(*l, i * b->nt + j), AT(*l, (i + 1) * b->nt + j), u), lerp(AT(*l, i * b->nt + j + 1), AT(*l, (i + 1) * b->nt + j + 1), u), v);
}
/// The same on the body as it is laid, in its flat pieces: what lies on those lies clear of it, which on the true round it would not.
static V3 of_flat(const Body *b, float a, float t) {
    a = b->round_ ? a - floorf(a) : a;
    const float x = a * (float)b->ua, y = withinf(t, 0.f, 1.f) * (float)b->un;
    const size_t i = least_of(place((double)x), b->ua - 1), j = least_of(place((double)y), b->un - 1);
    const float a0 = (float)i / (float)b->ua, a1 = b->round_ && i + 1 == b->ua ? 0.f : (float)(i + 1) / (float)b->ua, t0 = (float)j / (float)b->un, t1 = (float)(j + 1) / (float)b->un, u = x - (float)i, v = y - (float)j;
    return lerp(lerp(of_grid(b, &b->at, a0, t0), of_grid(b, &b->at, a1, t0), u), lerp(of_grid(b, &b->at, a0, t1), of_grid(b, &b->at, a1, t1), u), v);
}

// ---- colours
static float hue_far(const Hue *a, const Hue *b) { float s = 0.f; for (int k = 0; k < 6; k++) s += sq(a->c[k] - b->c[k]); return s; }
/// The colours of the lines in as few kinds as one does not tell from them, and which each is of.
static void hues(Mem *own, Work *w) {
    const size_t n = w->o->root.n;
    Hues all = {0};
    for (size_t i = 0; i < n; i++) { Hue h; for (int k = 0; k < 3; k++) { h.c[k] = sqrtf(AT(w->o->root, i).c[k]); h.c[k + 3] = sqrtf(AT(w->o->tip, i).c[k]); } PUSH(own, all, h); }
    SIZED(own, w->hue, n);
    w->mid[0] = AT(all, 0);
    for (w->hues = 1; w->hues < HUES; w->hues++) {
        float most_ = 0.f;
        size_t at = 0;
        for (size_t i = 0; i < n; i++) { float d = FLT_MAX; for (size_t j = 0; j < w->hues; j++) d = leastf(d, hue_far(&AT(all, i), &w->mid[j])); if (d > most_) { most_ = d; at = i; } }
        if (most_ < sq(0.05f)) break;
        SPOT(w->mid, w->hues) = AT(all, at);
    }
    for (int turn = 0; turn < 10; turn++) {
        double sum[HUES][7] = {{0.}};
        for (size_t i = 0; i < n; i++) {
            size_t best = 0;
            for (size_t k = 1; k < w->hues; k++) if (hue_far(&AT(all, i), &w->mid[k]) < hue_far(&AT(all, i), &w->mid[best])) best = k;
            AT(w->hue, i) = (uint32_t)best;
            for (int c = 0; c < 6; c++) SPOT(sum, best)[c] += (double)AT(all, i).c[c];
            SPOT(sum, best)[6] += 1.;
        }
        for (size_t k = 0; k < w->hues; k++) if (sum[k][6] > 0.) for (int c = 0; c < 6; c++) w->mid[k].c[c] = (float)(sum[k][c] / sum[k][6]);
    }
    // One hue alone has each of its pictures twice, so that the same one is not seen as often.
    w->sets = w->hues > 1 ? w->hues : 2;
}
/// Which set of pictures what lies at `a` across takes: that of a line beside it, or the other one of the same hue.
static size_t set_at(const Work *w, const Body *b, float a, float luck) {
    if (w->hues < 2) return luck < 0.5f ? 0 : 1;
    a = b->round_ ? a - floorf(a) : withinf(a, 0.f, 1.f);
    return AT(w->hue, b->s->nth + AT(b->line, least_of(place((double)(a * (float)(b->na - 1) + luck)), b->na - 1)));
}

// ---- the pictures: hairs laid straight, seen from above, each over those before it
static float screen(float x) { x = withinf(x, 0.f, 1.f); return x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - 0.055f; }
static uint8_t byte_of(float x) { return (uint8_t)place((double)(withinf(x, 0.f, 1.f) * 255.f + 0.5f)); }
static V3 along(const Hue *h, float u) { V3 o; const float t = ease(u * 1.25f); for (int k = 0; k < 3; k++) o.c[k] = mix(sq(h->c[k]), sq(h->c[k + 3]), t); return o; }
static void tile_some(void *of, size_t from, size_t to) {
    const Work *w = of;
    static const float MANY[KINDS] = {430.f, 290.f, 290.f, 150.f, 150.f, 60.f, 60.f, 13.f};
    const float W = (float)WIDE_PX;
    const size_t side = w->out->side;
    for (size_t tile = from; tile < to; tile++) {
        const size_t kind = tile % KINDS;
        const uint32_t id = 7919u * ((uint32_t)tile + 1u) + w->with->seed;
        const Hue *hue = &SPOT(w->mid, w->hues > 1 ? tile / KINDS : 0);
        const bool solid = kind == SOLID, full = kind == DENSE || kind == TIGHT;
        const float vary = 4.f * w->with->vary, thick = w->hair_px / 1.15f;
        const uint32_t many = (uint32_t)most_of(place((double)(SPOT(MANY, kind) / thick)), 5), bunches = many / 14 > 3 ? many / 14 : 3;
        Mem own;
        mem_open(&own);
        Dots dots = {0};
        Floats end = {0};
        SIZED(&own, dots, (size_t)WIDE_PX * HIGH_PX);
        for (uint32_t x = 0; x <= WIDE_PX / 3 + 1; x++) PUSH(&own, end, among(0.78f, 1.f, id, x, 5));
        for (size_t y = 0; y < HIGH_PX; y++) {
            const float v = ((float)y + 0.5f) / (float)HIGH_PX, half = 0.66f * sqrtf(ease((1.f - v) / 0.65f));
            const V3 c = mul(along(hue, v), 0.86f);
            for (size_t x = 0; x < WIDE_PX; x++) {
                Dot_ *p = &AT(dots, y * WIDE_PX + x);
                if (solid) p->a = v < mix(AT(end, x / 3), AT(end, x / 3 + 1), (float)(x % 3) / 3.f) ? 1.f : 0.f;
                else if (full) p->a = fabsf(((float)x + 0.5f) / W * 2.f - 1.f) < half ? 1.f : 0.f;
                p->color = c;
            }
        }
        for (uint32_t i = 0; i < many; i++) {
            const uint32_t g = (uint32_t)least_of(place((double)(luck_of(id, i, 10) * (float)bunches)), bunches - 1);
            const float mid = among(-0.86f, 0.86f, id, g, 11), goes = mid * (kind == TIGHT ? among(0.3f, 0.9f, id, g, 12) : among(0.75f, 1.05f, id, g, 12)) + 0.05f * bell(id, g, 13);
            const float x0 = solid ? among(-1.f, 1.f, id, i, 14) : withinf(mid + 0.2f * bell(id, i, 14), -0.96f, 0.96f), x1 = (solid ? x0 : goes) + 0.05f * bell(id, i, 15);
            const float last = 1.f - fabsf((solid ? 0.09f : full ? 0.14f : 0.22f) * bell(id, i, 16)), start = solid ? 0.f : fabsf((full ? 0.018f : 0.13f) * bell(id, i, 17));
            const float wide_ = among(0.8f, 1.5f, id, i, 18) * thick, z = (float)(i + 1) / (float)many, warm = 0.012f * bell(id, i, 19), tone = expf(0.075f * vary * bell(id, i, 20)) * (1.f + vary * (0.18f * z - 0.12f));
            const float w1 = among(4.f, 11.f, id, i, 21), p1 = TAU_ * luck_of(id, i, 22), w2 = among(14.f, 30.f, id, i, 23), p2 = TAU_ * luck_of(id, i, 24), w3 = among(5.f, 14.f, id, i, 25), p3 = TAU_ * luck_of(id, i, 26), own_ = luck_of(id, i, 27);
            for (size_t y = 0; y < HIGH_PX; y++) {
                const float v = ((float)y + 0.5f) / (float)HIGH_PX, t = powf(ease((v - 0.12f) / 0.88f), 1.2f);
                const float half = wide_ * powf(withinf((last - v) / 0.22f, 0.f, 1.f), 0.6f) * withinf((v - start) / (full || solid ? 0.01f : 0.08f), solid ? 1.f : 0.f, 1.f);
                if (half <= 0.05f) continue;
                const float x = withinf(mix(x0, x1, t) + 0.022f * sinf(v * w1 + p1) + 0.012f * sinf(v * w2 + p2), -0.985f, 0.985f), px = (0.5f * x + 0.5f) * (W - 4.f) + 2.f;
                const float tilt = tilt_of(own_, v, 3.f, 0.4f);      // it is combed: its light is a band
                V3 c = mul(along(hue, v), tone * (1.f + 0.06f * sinf(v * w3 + p3)));
                c.c[0] *= 1.f + warm;
                c.c[2] *= 1.f - warm;
                for (float at = mostf(floorf(px - half - 0.5f), 0.f); at < px + half + 0.5f && at < W; at += 1.f) {
                    const float off = fabsf(at + 0.5f - px), cover = withinf(half + 0.5f - off, 0.f, 1.f), round_ = withinf(1.f - sq(off / mostf(half, 0.35f)), 0.f, 1.f), high = 2.2f * z + 1.3f * round_;
                    if (cover <= 0.f) continue;
                    Dot_ *p = &AT(dots, y * WIDE_PX + place((double)at));
                    if (high <= p->high || (cover <= 0.45f && p->a >= 0.01f)) continue;
                    *p = (Dot_){mul(c, 0.92f + 0.08f * round_), high, mostf(p->a, cover), tilt};
                }
            }
        }
        const size_t cols = side / WIDE_PX, left = tile % cols * WIDE_PX, top = tile / cols * HIGH_PX;
        for (size_t y = 0; y < HIGH_PX; y++) for (size_t x = 0; x < WIDE_PX; x++) {
            const Dot_ *p = &AT(dots, y * WIDE_PX + x);
            const size_t at = (top + y) * side + left + x;
            uint8_t *q = SPAN(w->out->color, at * 4, 4), *way = SPAN(w->out->normal, at * 3, 3), *orm = SPAN(w->out->orm, at * 3, 3);
            const V3 n = unit(v3(0.075f * (AT(dots, y * WIDE_PX + (x ? x - 1 : 0)).high - AT(dots, y * WIDE_PX + least_of(x + 1, WIDE_PX - 1)).high), p->tilt, 1.f));
            for (int i = 0; i < 3; i++) { q[i] = byte_of(screen(p->color.c[i])); way[i] = byte_of(n.c[i] * 0.5f + 0.5f); }
            q[3] = !solid && (x == 0 || x == WIDE_PX - 1) ? 0 : byte_of(p->a);
            orm[0] = 255;
            orm[1] = byte_of(0.38f + 0.08f * (1.f - withinf(p->high / 3.4f, 0.f, 1.f)));
            orm[2] = 0;
        }
        mem_close(&own);
    }
}
static V2 in_tile(const Work *w, size_t set, size_t kind, float u, float v) {
    const size_t tile = set * KINDS + kind, cols = w->out->side / WIDE_PX;
    return (V2){{((float)(tile % cols) + u) * (float)WIDE_PX / (float)w->out->side, 1.f - ((float)(tile / cols) + withinf(v, 0.002f, 0.998f)) * (float)HIGH_PX / (float)w->out->high}};
}

// ---- the strips
typedef struct { V3s at, n; V2s uv; } Net;
/// A net of `rows` times `cols` points as triangles that look the way its points do.
static void netted(Mem *m, GroomSwathes *out, const Net *g, size_t rows, size_t cols) {
    const uint32_t first = (uint32_t)out->at.n;
    double side = 0.;
    for (size_t i = 0; i < rows * cols; i++) PUSH(m, out->at, AT(g->at, i));
    for (int turn = 0; turn < 2; turn++) for (size_t r = 0; r + 1 < rows; r++) for (size_t c = 0; c + 1 < cols; c++) for (int half = 0; half < 2; half++) {
        const size_t a = r * cols + c;
        size_t v[3] = {a, half ? a + cols + 1 : a + 1, half ? a + cols : a + cols + 1};
        if (!turn) { side += (double)dot(cross(sub(AT(g->at, v[1]), AT(g->at, v[0])), sub(AT(g->at, v[2]), AT(g->at, v[0]))), AT(g->n, v[0])); continue; }
        if (side < 0.) { const size_t was = v[1]; v[1] = v[2]; v[2] = was; }
        PUSH(m, out->tris, ((Tri){{first + (uint32_t)v[0], first + (uint32_t)v[1], first + (uint32_t)v[2]}}));
        for (int k = 0; k < 3; k++) { PUSH(m, out->n, AT(g->n, v[k])); PUSH(m, out->uv, AT(g->uv, v[k])); }
    }
}
/// The closed body under all, its picture back and forth over it, so that nothing dark is seen between the strips.
static void under(Mem *m, Mem *own, const Work *w, const Body *b) {
    Net g = {0};
    // To a row short of its end, where that is in fine tips.
    const size_t rows = b->s->ends > 0.5f ? most_of(b->un - most_of(b->un / 7, 1), 1) : b->un;
    const float last = (float)rows / (float)b->un, again = mostf(1.f, b->long_ / 0.25f);
    for (size_t j = 0; j <= rows; j++) for (size_t i = 0; i <= b->ua; i++) {
        const float a = leastf((float)i / (float)b->ua, 0.999999f), t = (float)j / (float)rows, run = (float)i * (float)b->runs / (float)b->ua;
        const V3 up = unit(of_grid(b, &b->up, a, t * last));
        PUSH(own, g.at, sub(of_grid(b, &b->at, a, t * last), mul(up, 0.0007f * b->high)));
        PUSH(own, g.n, up);
        const float back = fabsf(fmodf(t * again + 1.f, 2.f) - 1.f);
        PUSH(own, g.uv, in_tile(w, 0, SOLID, 0.03f + 0.94f * fabsf(fmodf(run + 1.f, 2.f) - 1.f), b->s->ends > 0.5f ? t : 0.08f + 0.62f * back));
    }
    if (w->hues < 2) { netted(m, w->out, &g, rows + 1, b->ua + 1); return; }
    // Of several hues each run has its own.
    const size_t per = b->ua / b->runs;
    for (size_t r = 0; r < b->runs; r++) {
        Net one = {0};
        const size_t set = set_at(w, b, ((float)r + 0.5f) / (float)b->runs, 0.5f);
        for (size_t j = 0; j <= rows; j++) for (size_t i = 0; i <= per; i++) {
            const size_t at = j * (b->ua + 1) + r * per + i;
            const V2 was = AT(g.uv, at), from = in_tile(w, 0, SOLID, 0.f, 0.f), to = in_tile(w, set, SOLID, 0.f, 0.f);
            PUSH(own, one.at, AT(g.at, at));
            PUSH(own, one.n, AT(g.n, at));
            PUSH(own, one.uv, ((V2){{was.c[0] - from.c[0] + to.c[0], was.c[1] - from.c[1] + to.c[1]}}));
        }
        netted(m, w->out, &one, rows + 1, per + 1);
    }
}
/// The layers from the body up: how many of the strips are of each, how wide and how high they lie, how much they wander, and how they end.
typedef struct { float share_, wide[2], high[2], ends[2], drift, wave, tail; int kinds[3]; bool late; size_t cols; } Layer_;
static const Layer_ LAYERS[] = {
    {0.20f, {0.80f, 1.30f}, {0.0001f, 0.0005f}, {0.82f, 0.96f}, 0.030f, 0.0012f, 0.35f, {DENSE, TIGHT, DENSE}, false, 3},
    {0.30f, {0.50f, 1.00f}, {0.00045f, 0.0012f}, {0.84f, 1.00f}, 0.030f, 0.0012f, 0.35f, {DENSE, TIGHT, MID}, false, 2},
    {0.38f, {0.35f, 0.80f}, {0.0009f, 0.0022f}, {0.80f, 1.00f}, 0.045f, 0.0016f, 0.75f, {MID2, THIN, THIN2}, true, 2},
    {0.12f, {0.30f, 0.80f}, {0.0018f, 0.0050f}, {0.85f, 1.00f}, 0.090f, 0.0040f, 0.75f, {WISP, WISP, WISP}, true, 2}};
enum { LAYS = sizeof LAYERS / sizeof *LAYERS };
/// Its rows are those of the body between its two ends: how many pieces that makes, and the first of them.
static size_t rows_of(const Body *b, float t0, float t1, size_t *from) {
    *from = place((double)(t0 * (float)b->un + 1.3f));
    return most_of(place(most(ceil((double)(t1 * (float)b->un - 0.3f)), 0.)), *from) - *from + 1;
}
static void strip_on(Mem *m, Mem *own, const Work *w, const Body *b, const Layer_ *l, uint32_t id, uint32_t i, float a0, float t0, float t1) {
    Net g = {0};
    const float wide_ = b->strip * among(l->wide[0], l->wide[1], id, i, 30), high = b->high * among(l->high[0], l->high[1], id, i, 31) * mix(0.6f, 1.f, b->s->ends);
    const float drift = l->drift * bell(id, i, 32), wave = b->high * l->wave / b->wid, w1 = among(3.f, 7.f, id, i, 33), p1 = TAU_ * luck_of(id, i, 34);
    const size_t kind = (size_t)SPOT(l->kinds, least_of(place((double)(3.f * luck_of(id, i, 35))), 2)), set = set_at(w, b, a0, luck_of(id, i, 36));
    const bool turned = luck_of(id, i, 37) < 0.5f, wisp = kind == WISP;
    size_t from;
    const size_t rows = rows_of(b, t0, t1, &from);
    for (size_t k = 0; k <= rows; k++) {
        const float t = !k ? t0 : k == rows ? t1 : (float)(from + k - 1) / (float)b->un, s = (t - t0) / (t1 - t0), a = a0 + drift * ease((s - 0.1f) / 0.9f) + wave * sinf(s * w1 + p1), ac = b->round_ ? a : withinf(a, 0.04f, 0.96f);
        // So wide in metres wherever it is, though the lines come together at a parting.
        const float room = len(sub(of_grid(b, &b->at, ac + 0.03f, t), of_grid(b, &b->at, ac - 0.03f, t))) / 0.06f;
        const float broad = wide_ * mix(0.5f, 1.f, ease(s * 4.f)) * mix(1.f, l->tail, ease((s - 0.6f) / 0.4f)) / mostf(room, leastf(0.02f, 0.2f * b->wid));
        const float over_ = high * (0.25f + 0.75f * ease(s / 0.18f)) * (wisp ? 1.f + 3.f * sq(s) : 1.f);
        V3 ends[2] = {{{0.f}}};
        const size_t row = g.at.n;
        // Broad waves rise between its two sides: it lies over them, not through them.
        V3 flat[5], out_ = unit(of_grid(b, &b->up, ac, t));
        float rise = 0.f;
        for (int c = 0; c < 5; c++) { const float at = a + 0.25f * (float)(c - 2) * broad; flat[c] = of_flat(b, b->round_ ? at : withinf(at, -0.04f, 1.04f), t); }
        if (l->cols == 2) for (int c = 1; c < 4; c++) rise = mostf(rise, dot(sub(flat[c], lerp(flat[0], flat[4], 0.25f * (float)c)), out_));
        else for (int c = 0; c < 2; c++) rise = mostf(rise, dot(sub(flat[2 * c + 1], lerp(flat[2 * c], flat[2 * c + 2], 0.5f)), out_));
        for (size_t c = 0; c < l->cols; c++) {
            const float x = 2.f * (float)c / (float)(l->cols - 1) - 1.f, at = b->round_ ? a + 0.5f * x * broad : withinf(a + 0.5f * x * broad, -0.04f, 1.04f);
            const V3 up = unit(of_grid(b, &b->up, at, t)), p = add(add(of_flat(b, at, t), mul(out_, rise)), mul(up, over_ + 0.025f * wide_ * (1.f - x * x)));
            if (!c) ends[0] = p;
            ends[1] = p;
            PUSH(own, g.at, p);
            PUSH(own, g.n, up);
            PUSH(own, g.uv, in_tile(w, set, kind, 0.5f + (turned ? -x : x) * 0.485f, s));
        }
        // Lit as the body is, and only a little as a thing of its own.
        const V3 side = unit(sub(ends[1], ends[0]));
        for (size_t c = 0; c < l->cols; c++) AT(g.n, row + c) = unit(add(AT(g.n, row + c), mul(side, 0.16f * (2.f * (float)c / (float)(l->cols - 1) - 1.f))));
    }
    netted(m, w->out, &g, rows + 1, l->cols);
}
/// How many corners what is under it has across and along when it is to do with less of them, 0 none less, 1 the least that holds.
static void spared(const Body *b, float less, size_t *ua, size_t *un) {
    const size_t per = b->ua / b->runs, few = b->round_ ? most_of(place(ceil(6. / (double)b->runs)), 1) : b->wid > 0.06f ? 2 : most_of(place(ceil(4. / (double)b->runs)), 1);
    *ua = b->runs * most_of(place((double)(mix((float)per, (float)least_of(few, per), less) + 0.5f)), 1);
    *un = most_of(place((double)((float)b->un * mix(1.f, b->pieces > 1.f && b->round_ ? 0.5f : 0.75f, less) + 0.5f)), 2);
}
static void strips(Mem *m, Mem *own, Work *w) {
    GroomSwathes *out = w->out;
    const double tris = (double)w->with->tris;
    double all = 0., under_ = 0.;
    // What is under goes before what lies on it: it is hair as well, in one piece, and where it is whole little else is missed. Where it would take more than its share it has
    // fewer corners, as far as those are not seen from an arm's length: half a radian from one to the next where it winds. What lies on a head has more: between two corners it would go into the skin.
    for (int less = 0; less <= 10; less++) {
        under_ = 0.;
        for (size_t i = 0; i < w->all.n; i++) { size_t ua, un; spared(&AT(w->all, i), 0.1f * (float)less, &ua, &un); under_ += 2. * (double)(ua * un); }
        if (under_ > 0.55 * tris && less < 10) continue;
        const double rest = least(0.85 * tris / most(under_, 1.), 1.);
        if (rest < 0.9) out->asks = place(ceil(under_ / 0.7));
        for (size_t i = 0; i < w->all.n; i++) { Body *b = &AT(w->all, i); spared(b, 0.1f * (float)less, &b->ua, &b->un); b->un = most_of(place((double)b->un * rest), 2); }
        break;
    }
    for (size_t i = 0; i < w->all.n; i++) {
        const Body *b = &AT(w->all, i);
        all += (double)(b->wid * b->long_) * (b->pieces > 1.f ? 0.3 : 1.);
    }
    for (size_t nth = 0; nth < w->all.n; nth++) { const Body *b = &AT(w->all, nth); if (out->tris.n + 2 * b->ua * b->un <= w->with->tris) under(m, own, w, b); }
    for (size_t nth = 0; nth < w->all.n; nth++) {
        const Body *b = &AT(w->all, nth);
        // Its share of what is left for it and those after it.
        const double weight = (double)(b->wid * b->long_) * (b->pieces > 1.f ? 0.3 : 1.), left = most(tris - (double)out->tris.n, 0.);
        double each = 0.;
        for (size_t l = 0; l < LAYS; l++) each += (double)LAYERS[l].share_ * 2. * (double)(LAYERS[l].cols - 1) * ((double)b->un / (double)b->pieces * (LAYERS[l].late && b->pieces <= 1.f ? 0.7 : 0.93) + 0.5);
        const double many = left * least(weight / most(all, 1e-30), 1.) / each;
        all -= weight;
        // Where there are few of them they are wider, as far as that is hair still.
        const float cover = (float)many * 0.6f * b->strip / b->wid / b->pieces;
        Body wide_ = *b;
        if (cover < 3.f && b->pieces <= 1.f) wide_.strip = leastf(b->strip * withinf(3.f / mostf(cover, 0.1f), 1.f, 3.f), mostf(b->strip, 0.3f * b->wid));
        for (uint32_t l = 0; l < LAYS; l++) {
            const Layer_ *y = &LAYERS[l];
            const uint32_t id = b->id + 131u * (l + 1u), n = (uint32_t)place(many * (double)y->share_ * (l + 1 == LAYS ? (double)b->s->fly : 1.) + (double)luck_of(id, 0, 40)), by = (uint32_t)(0.618 * (double)n) | 1u;
            for (uint32_t i = 0; i < n; i++) {
                float t0 = y->late ? 0.42f * luck_of(id, i, 41) : 0.03f * luck_of(id, i, 41), t1 = among(y->ends[0], y->ends[1], id, i, 42);
                if (b->pieces > 1.f) {
                    const float h = 1.f / b->pieces;
                    t0 = ((float)((uint64_t)i * by % n) + luck_of(id, i, 41)) / (float)n * (1.f + 0.6f * h) - 0.6f * h;
                    t1 = leastf(t0 + h, 1.f);
                    t0 = mostf(t0, 0.f);
                }
                if (b->s->ends < 0.5f) t1 = leastf(t1 + 0.1f, 1.f);
                size_t first;
                if (t1 - t0 < 0.02f || out->tris.n + 2 * (y->cols - 1) * rows_of(b, t0, t1, &first) > w->with->tris) continue;
                strip_on(m, own, w, l + 1 == LAYS ? b : &wide_, y, id, i, ((float)i + among(0.1f, 0.9f, id, i, 43)) / (float)n, t0, t1);
            }
        }
    }
}

// ---- each hair, for an engine that has them
typedef struct { size_t body, n; uint32_t id; } Whose;
LIST(Whose, Whoses);
LIST(size_t, Places);
typedef struct { const Work *w; Whoses of; Places from; V3s at, color; Floats wide_; } Hairs;
static void hair_some(void *of, size_t from, size_t to) {
    Hairs *h = of;
    for (size_t i = from; i < to; i++) {
        const Whose *x = &AT(h->of, i);
        const Body *b = &AT(h->w->all, x->body);
        const uint32_t id = b->id, j = x->id;
        // Some lie together, the more so the nearer their ends.
        const float n = mostf(roundf(b->wid / (0.4f * b->strip)), 1.f), a0 = luck_of(id, j, 60), cell = floorf(a0 * n), goes = (cell + among(0.3f, 0.7f, id, (uint32_t)cell, 61)) / n;
        const bool loose = luck_of(id, j, 62) < 0.04f * b->s->fly;
        const float high = b->high * (loose ? among(0.002f, 0.007f, id, j, 63) : among(-0.0006f, 0.0020f, id, j, 63)), drift = 0.02f * bell(id, j, 64), last = mix(1.f, 1.f - 0.2f * sq(luck_of(id, j, 65)), b->s->ends);
        const Hue *hue = &SPOT(h->w->mid, h->w->hues > 1 ? set_at(h->w, b, a0, luck_of(id, j, 66)) : 0);
        const float tone = expf(h->w->with->vary * 0.6f * bell(id, j, 67)), thin = among(0.75f, 1.25f, id, j, 68);
        V3 *at = SPAN(h->at, AT(h->from, i), x->n), *color = SPAN(h->color, AT(h->from, i), x->n);
        float *wide_ = SPAN(h->wide_, AT(h->from, i), x->n);
        for (size_t k = 0; k < x->n; k++) {
            const float s = (float)k / (float)(x->n - 1), t = s * last, a = mix(a0, goes, 0.6f * ease(t) * b->s->ends) + drift * t;
            at[k] = add(of_grid(b, &b->at, a, t), mul(unit(of_grid(b, &b->up, a, t)), high * ease(t * 5.f) * (loose ? 0.4f + s : 1.f)));
            color[k] = mul(along(hue, t), tone);
            for (int c = 0; c < 3; c++) color[k].c[c] = withinf(color[k].c[c], 0.f, 1.f);
            wide_[k] = b->s->wide * thin * mix(1.f, 0.25f, ease((s - 0.5f) / 0.5f));
        }
    }
}
static void hairs(Mem *m, Mem *own, const Work *w, size_t want) {
    Hairs h = {.w = w};
    Reals room = {0};
    double all = 0., sum = 0.;
    size_t at = 0;
    for (size_t i = 0; i < w->all.n; i++) { const Body *b = &AT(w->all, i); PUSH(own, room, (double)b->wid / (double)b->s->wide); all += AT(room, i); }
    if (!want) want = place(within(all * 5., 50. * (double)w->all.n, 600000.));
    for (size_t i = 0; i < w->all.n; i++) {
        const Body *b = &AT(w->all, i);
        const size_t before = place(sum + 0.5), n = between(place((double)(b->long_ / 0.022f + 5.f * b->turns)) + 4, 8, 160);
        sum += AT(room, i) / most(all, 1e-30) * (double)want;
        for (size_t j = before; j < place(sum + 0.5); j++) { PUSH(own, h.of, ((Whose){i, n, (uint32_t)(j - before)})); PUSH(own, h.from, at); PUSH(m, w->out->hairs.counts, (uint32_t)n); at += n; }
    }
    SIZED(m, h.at, at);
    SIZED(m, h.color, at);
    SIZED(m, h.wide_, at);
    share(h.of.n, 256, w->with->threads, hair_some, &h);
    w->out->many = h.of.n;
    w->out->hairs.at = h.at;
    w->out->hairs.color = h.color;
    w->out->hairs.wide = h.wide_;
}

/// Lines that run against the one beside them, or lie in no order.
static void looked_at(const GroomSwathed *o, const Bodies *all, GroomSwathes *out) {
    out->crossed = SIZE_MAX;
    for (size_t nth = 0; nth < all->n && out->crossed == SIZE_MAX; nth++) {
        const Body *b = &AT(*all, nth);
        const size_t n = b->s->points;
        for (size_t i = 1; i < b->s->lines; i++) {
            const V3 *p = SPAN(o->at, b->s->first + (i - 1) * n, 2 * n);
            float with_ = 0.f, against = 0.f;
            for (size_t j = 0; j < n; j++) { with_ += len(sub(p[j], p[n + j])); against += len(sub(p[j], p[2 * n - 1 - j])); }
            if (against < 0.4f * with_) { out->crossed = nth; out->backward = true; out->where = p[n]; break; }
        }
        if (out->crossed != SIZE_MAX) break;
        if (b->crossed) { out->crossed = nth; out->where = b->where; }
    }
}
void groom_swathes(Mem *m, const GroomSwathed *o, const Mesh *skin, const GroomSwathWith *with, GroomSwathes *out) {
    *out = (GroomSwathes){.crossed = SIZE_MAX};
    Mem own;
    mem_open(&own);
    const Tri3s tris = mesh_tri3s(&own, skin->at, skin->corners);
    const Bvh tree = bvh_on(&own, tris, with->threads);
    V3s ways = {0};
    SIZED(&own, ways, tris.n);
    for (size_t i = 0; i < tris.n; i++) { const Tri3 t = AT(tris, i); AT(ways, i) = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))); }
    const Winding round_ = winding_new(&own, tris, with->threads);
    Work w = {.o = o, .with = with, .skin = &tree, .ways = &ways, .round_ = &round_, .out = out};
    double strip = 0.;
    float wide_ = 0.f;
    for (size_t i = 0; i < o->of.n; i++) {
        Body b = {.s = &AT(o->of, i), .id = 0x9e3779b1u * (with->seed + 1u) ^ 0x85ebca77u * ((uint32_t)i + 1u)};
        planned(&own, o, &b);
        if (!(b.wid > 1e-5f) || !(b.long_ > 1e-5f)) continue;         // a line, or a point
        strip += (double)(b.strip * b.wid * b.long_);
        wide_ += b.s->wide * b.wid * b.long_;
        PUSH(&own, w.all, b);
    }
    if (w.all.n) {
        share(w.all.n, 1, with->threads, body_some, &w);
        looked_at(o, &w.all, out);
        hues(&own, &w);
        // As wide as a hair is on a strip of the middle width, but never narrower than shows.
        w.hair_px = (float)within(0.5 * (double)wide_ / strip * (double)WIDE_PX, 1.15, 0.12 * (double)WIDE_PX);
        out->side = w.sets * KINDS <= 32 ? 2048 : 4096;
        out->high = w.sets * KINDS <= 16 ? 2048 : 4096;
        SIZED(m, out->color, out->side * out->high * 4);
        SIZED(m, out->normal, out->side * out->high * 3);
        SIZED(m, out->orm, out->side * out->high * 3);
        FILL(out->color, 0);
        FILL(out->normal, 128);
        FILL(out->orm, 128);
        share(w.sets * KINDS, 1, with->threads, tile_some, &w);
        strips(m, &own, &w);
        if (with->hairs) hairs(m, &own, &w, with->strands);
    }
    mem_close(&own);
}
