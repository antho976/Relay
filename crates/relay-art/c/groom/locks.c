// See locks.h. A lock is a line with a frame at each point: along, across, and up from what lies under it. A hair is a place in that frame, which moves
// with how far along it is: at the root where it grows, then in its small lock, its bunch of some hairs, and at the end all but on their middle.
#include "groom/locks.h"
#include "groom/in.h"

enum { ROWS = 24, SMALL = 9, BUNCHES = 12, TILES = 16, KINDS = TILES / 2, ACROSS = 8, WIDE_PX = 256, HIGH_PX = 1024, SIDE_PX = 2048, MOST_PTS = 40, FEW_PTS = 7, MOST_PIECES = 7 };
#define MARGIN 1.30f                                            /* a picture of a lock goes so much farther than the lock is wide */
typedef struct { V3 at, along, side, up, ground; float high; } Row;                     // ground: the way out of what lies under it; high: how far it is over that
typedef struct {
    Row rows[ROWS];
    float long_, half, deep, clump, curl, wave, phase, fly, under, wide;
    V3 root, tip;
    uint32_t id;
} Lock;
LIST(Lock, Locks);
LIST(size_t, Places);
typedef struct { const GroomOwn *o; const GroomLocksWith *with; const Bvh *skin; const V3s *up; Locks locks; Ids many, first, counts; Places points; V3s at, color; Floats wide_; } Work;

static uint32_t dice(uint32_t a, uint32_t b) { uint32_t x = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static float of_line(const Floats *f, size_t i, float usual) { return f->n ? AT(*f, i) : usual; }

// ---- the lock
/// What lies under a place: the way out there, and how far out it is, below 0 in it.
static float ground_at(const Work *w, V3 p, V3 *up) {
    Near n;
    if (!w->up->n || !bvh_nearest(w->skin, p, FLT_MAX, &n)) { *up = v3(0.f, 0.f, 1.f); return FLT_MAX; }
    const V3 face = AT(*w->up, n.tri), off = sub(p, n.at);
    const float d = len(off);
    const bool out = dot(off, face) >= 0.f;
    *up = d > 0.004f && out ? mul(off, 1.f / d) : face;
    return out ? d : -d;
}
static V3 rounded(const V3 *l, size_t n, float x) {
    const size_t k = least_of(place((double)x), n - 2);
    const float t = x - (float)k;
    const V3 p1 = l[k], p2 = l[k + 1], p0 = k ? l[k - 1] : sub(mul(p1, 2.f), p2), p3 = k + 2 < n ? l[k + 2] : sub(mul(p2, 2.f), p1);
    V3 o;
    for (int c = 0; c < 3; c++) o.c[c] = p1.c[c] + 0.5f * t * (p2.c[c] - p0.c[c] + t * (2.f * p0.c[c] - 5.f * p1.c[c] + 4.f * p2.c[c] - p3.c[c] + t * (3.f * (p1.c[c] - p2.c[c]) + p3.c[c] - p0.c[c])));
    return o;
}
/// Its frame along the line: up as the skin is, turned over evenly where that turns fast.
static void framed(Lock *l) {
    for (int turn = 0; turn < 3; turn++) {
        V3 was = l->rows[0].ground;
        for (size_t k = 1; k + 1 < ROWS; k++) {
            const V3 now = l->rows[k].ground;
            l->rows[k].ground = unit(add(mul(now, 0.5f), mul(add(was, l->rows[k + 1].ground), 0.25f)));
            was = now;
        }
    }
    V3 before = {{0.f, 0.f, 0.f}};
    const float roll = 0.55f * chance(l->id, 1, 1);
    for (size_t k = 0; k < ROWS; k++) {
        Row *r = &l->rows[k];
        r->along = unit(sub(l->rows[least_of(k + 1, ROWS - 1)].at, l->rows[k ? k - 1 : 0].at));
        V3 side = cross(r->along, r->ground);
        side = len(side) > 0.15f ? unit(side) : k ? before : unit(cross(r->along, fabsf(r->along.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        if (k) side = add(mul(side, dot(side, before) < 0.f ? -0.4f : 0.4f), mul(before, 0.6f));
        side = unit(flat_on(side, r->along));
        before = side;
        const V3 up = cross(side, r->along);
        const float a = roll * ease((float)k / (float)(ROWS - 1) * 1.4f), c = cosf(a), s = sinf(a);
        r->side = add(mul(side, c), mul(up, s));
        r->up = sub(mul(up, c), mul(side, s));
    }
}
static void lock_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomOwn *o = w->o;
    for (size_t i = from; i < to; i++) {
        Lock *l = &AT(w->locks, i);
        const V3 *line = SPAN(o->lines, i * o->points, o->points);
        const float long_ = groom_long(line, o->points);
        *l = (Lock){.long_ = long_, .half = 0.5f * of_line(&o->lock, i, withinf(0.12f * long_, 0.004f, 0.05f)), .clump = of_line(&o->clump, i, 0.75f), .curl = of_line(&o->curl, i, 0.f), .wave = of_line(&o->wave, i, mostf(0.4f * long_, 0.01f)),
            .fly = of_line(&o->fly, i, 0.05f), .under = of_line(&o->under, i, 0.2f), .wide = of_line(&o->wide, i, 8e-5f), .id = dice(w->with->seed, (uint32_t)i)};
        l->deep = 0.5f + 0.25f * luck_of(l->id, 0, 2);
        l->phase = TAU_ * luck_of(l->id, 0, 3);
        l->root = o->root.n ? AT(o->root, i) : v3(0.2f, 0.15f, 0.1f);
        l->tip = o->tip.n ? AT(o->tip, i) : l->root;
        // Evenly along it, whatever its own points are.
        enum { FINE = ROWS * 4 + 1 };
        float gone[FINE] = {0.f};
        V3 fine[FINE];
        for (size_t k = 0; k < FINE; k++) {
            fine[k] = rounded(line, o->points, (float)k / (float)(FINE - 1) * (float)(o->points - 1));
            if (k) gone[k] = gone[k - 1] + len(sub(fine[k], fine[k - 1]));
        }
        size_t at = 0;
        for (size_t k = 0; k < ROWS; k++) {
            const float want = gone[FINE - 1] * (float)k / (float)(ROWS - 1);
            while (at + 2 < FINE && gone[at + 1] < want) at++;
            const float d = gone[at + 1] - gone[at];
            l->rows[k].at = lerp(fine[at], fine[at + 1], d > 0.f ? withinf((want - gone[at]) / d, 0.f, 1.f) : 0.f);
            l->rows[k].high = leastf(ground_at(w, l->rows[k].at, &l->rows[k].ground), 1e3f);
        }
        framed(l);
    }
}
static Row row_at(const Lock *l, float u) {
    const Along x = along_of(withinf(u, 0.f, 1.f), ROWS);
    const Row *a = &l->rows[x.k], *b = a + 1;
    return (Row){lerp(a->at, b->at, x.t), lerp(a->along, b->along, x.t), lerp(a->side, b->side, x.t), lerp(a->up, b->up, x.t), unit(lerp(a->ground, b->ground, x.t)), mix(a->high, b->high, x.t)};
}

// ---- a hair of it
/// All that is a hair's own. small, bunch, own: where its small lock, its bunch and itself are, of half the width; to: where its small lock goes off to.
typedef struct { V2 small, bunch, own, to, stray, start; float long_, phase, light, warm, thin, bend; bool loose; } Hair;
static V2 in_disc(uint32_t seed, uint32_t i, uint32_t k) { const float r = sqrtf(luck_of(seed, i, k)), t = TAU_ * luck_of(seed, i, k + 1); return (V2){{r * cosf(t), r * sinf(t)}}; }
static Hair hair_of(const Lock *l, uint32_t j, float vary) {
    // A narrow lock is of few small ones: each some 7 mm.
    const uint32_t many = (uint32_t)between(place((double)(2.f * l->half / 0.007f)), 2, SMALL), s = (uint32_t)least_of(place((double)(sqrtf(luck_of(l->id, j, 10)) * (float)many)), many - 1);
    const uint32_t b = s * BUNCHES + (uint32_t)least_of(place((double)(luck_of(l->id, j, 11) * (float)BUNCHES)), BUNCHES - 1);
    Hair h = {.small = in_disc(l->id, s, 20), .bunch = in_disc(l->id, b, 24), .own = in_disc(l->id, j, 28), .to = in_disc(l->id, s, 32), .start = in_disc(l->id, j, 36)};
    const bool under = luck_of(l->id, j, 40) < l->under;
    h.loose = luck_of(l->id, j, 41) < l->fly;
    h.long_ = (s + 1 == many ? 1.f : 0.60f + 0.36f * luck_of(l->id, s, 42)) * (0.86f + 0.14f * luck_of(l->id, b, 43)) * (1.f - 0.24f * sq(luck_of(l->id, j, 44)));
    // What is at the side of a lock ends sooner, so that it runs out to a point.
    h.long_ *= 1.f - 0.22f * sq(h.small.c[0]) - 0.12f * sq(h.bunch.c[0]);
    if (under) h.long_ *= 0.35f + 0.35f * luck_of(l->id, j, 45);
    h.phase = 1.1f * chance(l->id, s, 46) + 0.5f * chance(l->id, b, 47) + 0.25f * chance(l->id, j, 48);
    h.light = expf(vary * (0.8f * chance(l->id, s, 50) + 0.7f * chance(l->id, b, 51) + 0.8f * chance(l->id, j, 52)));
    h.warm = vary * 0.35f * (chance(l->id, s, 53) + chance(l->id, j, 54));
    h.thin = 0.75f + 0.5f * luck_of(l->id, j, 55);
    h.bend = chance(l->id, j, 56);
    const float far = l->long_ * (0.03f + 0.10f * sq(luck_of(l->id, j, 57)));
    if (h.loose) h.stray = (V2){{1.6f * far * chance(l->id, j, 58), far * (0.25f + luck_of(l->id, j, 59))}};
    return h;
}
/// Where it is beside the middle of its lock a share `u` along that: across and up, metres.
static V2 beside_at(const Lock *l, const Hair *h, float u) {
    const float close = l->clump * (h->loose ? 0.45f : 1.f);
    // The lock is fullest near its root; its small ones fall together from there on, their bunches a little later.
    const float whole_ = mix(1.f, 0.58f, l->clump * ease(u * 1.1f)), small = mix(0.62f, 0.07f, close * ease(u * 1.15f + 0.05f)), bunch = mix(0.34f, 0.025f, close * ease(u * 1.25f)), swing = sq(u);
    V2 o;
    for (int c = 0; c < 2; c++) o.c[c] = l->half * (whole_ * h->small.c[c] * 0.72f + small * h->bunch.c[c] + bunch * h->own.c[c] + 0.75f * swing * h->to.c[c]) + h->stray.c[c] * u * sqrtf(u);
    o.c[0] += l->half * 0.10f * h->bend * sinf(3.f * u + 5.f * h->bend);
    if (l->curl > 0.f) {
        const float t = TAU_ * u * l->long_ / l->wave + l->phase + h->phase, far = l->curl * leastf(0.17f * l->wave, 0.25f * l->long_) * ease(u * 1.1f + 0.08f) * mix(0.45f, 1.f, u);
        o.c[0] += far * sinf(t);
        o.c[1] += 0.45f * far * sinf(t + 1.3f);
    }
    o.c[1] *= l->deep;
    return o;
}
static size_t points_of(const Lock *l, const Hair *h) {
    const float turns = l->curl > 0.02f ? l->long_ * h->long_ / l->wave : 0.f;
    return between(most_of(place((double)(l->long_ * h->long_ / 0.022f)) + 4, place((double)(turns * 9.f))), FEW_PTS, MOST_PTS);
}
static V3 tinted(const Lock *l, const Hair *h, float u) {
    V3 c = mul(lerp(l->root, l->tip, ease(u * 1.25f)), h->light);
    c.c[0] *= 1.f + h->warm;
    c.c[2] *= 1.f - h->warm;
    for (int k = 0; k < 3; k++) c.c[k] = withinf(c.c[k], 0.f, 1.f);
    return c;
}
static float thin_at(float t) { return mix(1.f, 0.22f, ease((t - 0.45f) / 0.55f)); }
static void count_some(void *of, size_t from, size_t to) {
    Work *w = of;
    for (size_t i = from; i < to; i++) for (uint32_t j = 0; j < AT(w->many, i); j++) { const Hair h = hair_of(&AT(w->locks, i), j, 0.f); AT(w->counts, AT(w->first, i) + j) = (uint32_t)points_of(&AT(w->locks, i), &h); }
}
static void hair_some(void *of, size_t from, size_t to) {
    Work *w = of;
    for (size_t i = from; i < to; i++) {
        const Lock *l = &AT(w->locks, i);
        const Row *foot = &l->rows[0];
        for (uint32_t j = 0; j < AT(w->many, i); j++) {
            const Hair h = hair_of(l, j, w->with->vary);
            const size_t nth = AT(w->first, i) + j, n = AT(w->counts, nth), begin = AT(w->points, nth);
            V3 *at = SPAN(w->at, begin, n), *color = SPAN(w->color, begin, n);
            float *wide_ = SPAN(w->wide_, begin, n);
            // It grows on the skin itself, in a round place wider than the lock, a little sunk in.
            const V3 flat = unit(flat_on(foot->along, foot->ground)), root = add(foot->at, add(mul(foot->side, 1.25f * l->half * h.start.c[0]), mul(flat, 1.25f * l->half * h.start.c[1])));
            Near near;
            V3 start = root;
            if (w->up->n && bvh_nearest(w->skin, root, FLT_MAX, &near) && near.d < 4.f * l->half + 0.05f) start = sub(near.at, mul(AT(*w->up, near.tri), 0.0015f));
            const V2 b0 = beside_at(l, &h, 0.f);
            const V3 off = sub(start, add(foot->at, add(mul(foot->side, b0.c[0]), mul(foot->up, b0.c[1]))));
            for (size_t k = 0; k < n; k++) {
                const float t = (float)k / (float)(n - 1), u = t * h.long_;
                const Row r = row_at(l, u);
                const V2 b = beside_at(l, &h, u);
                V3 q = add(add(r.at, add(mul(r.side, b.c[0]), mul(r.up, b.c[1]))), mul(off, 1.f - ease(u / 0.38f)));
                // Not into what lies under it: put out as far as it would be in, and a little more, each its own.
                const float high = r.high + dot(sub(q, r.at), r.ground), clear = 0.0012f + 0.004f * ease(u * 3.f);
                if (k && high < clear) q = add(q, mul(r.ground, clear - high + 0.004f * luck_of(l->id, j, 60)));
                at[k] = q;
                color[k] = tinted(l, &h, t);
                wide_[k] = l->wide * h.thin * thin_at(t);
            }
        }
    }
}

// ---- the pictures of the strips: locks laid straight, seen from above
typedef struct { float c[6]; } Hue;
LIST(Hue, Hues);
typedef struct { const Work *w; uint32_t like[KINDS][2]; V3 root[KINDS], tip[KINDS]; GroomLocked *out; } Drawing;
typedef struct { float by; uint32_t i; } Turn;
LIST(Turn, Turns);
static int in_turn(const void *a, const void *b) { const Turn *x = a, *y = b; return x->by < y->by ? -1 : x->by > y->by ? 1 : x->i < y->i ? -1 : x->i > y->i; }
static float screen(float x) { x = withinf(x, 0.f, 1.f); return x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - 0.055f; }
static uint8_t byte_of(float x) { return (uint8_t)place((double)(withinf(x, 0.f, 1.f) * 255.f + 0.5f)); }
typedef struct { V3 color, n; float a, deep; } Dot_;
LIST(Dot_, Dots);
static void tile_some(void *of, size_t from, size_t to) {
    const Drawing *d = of;
    for (size_t tile = from; tile < to; tile++) {
        Mem own;
        mem_open(&own);
        // Every other picture is of a lock with fewer hairs, to lie over the full ones.
        const bool open_ = tile % 2;
        Lock l = AT(d->w->locks, SPOT(SPOT(d->like, tile / 2), tile % 2));
        l.root = SPOT(d->root, tile / 2);
        l.tip = SPOT(d->tip, tile / 2);
        l.under = 0.10f;
        l.id = dice(l.id, 77 + (uint32_t)open_);
        l.curl *= 0.35f;
        l.clump = mostf(l.clump, 0.8f);
        // A hair of a picture is no thinner than shows; a pixel is some .2 mm.
        const float px = (float)WIDE_PX / (2.f * MARGIN * l.half), hair_px = mostf(l.wide * px, 1.5f);
        const uint32_t many = (uint32_t)place((double)((open_ ? 1.0f : 1.9f) * (float)WIDE_PX / hair_px));
        Turns order = {0};
        for (uint32_t j = 0; j < many; j++) { const Hair h = hair_of(&l, j, 0.f); PUSH(&own, order, ((Turn){beside_at(&l, &h, 0.45f).c[1] + (h.loose ? l.half : 0.f), j})); }
        if (order.n) qsort(order.p, order.n, sizeof *order.p, in_turn);
        Dots dots = {0};
        SIZED(&own, dots, (size_t)WIDE_PX * HIGH_PX);
        for (size_t r = 0; r < order.n; r++) {
            const uint32_t j = AT(order, r).i;
            Hair h = hair_of(&l, j, 1.4f * d->w->with->vary);
            h.stray.c[0] *= 0.35f;
            h.warm *= 0.5f;
            const float up = (float)r / (float)most_of(order.n - 1, 1), shade = mix(0.70f, 1.18f, sqrtf(up));
            const float begin = 0.15f * luck_of(l.id, j, 81);
            float was = -1.f;
            for (size_t y = 0; y < HIGH_PX; y++) {
                const float u = ((float)y + 0.5f) / (float)HIGH_PX;
                // It ends nowhere at once, at its root as little as at its tip.
                if (u < begin) continue;
                if (u > h.long_) break;
                const float t = u / h.long_, x = (beside_at(&l, &h, u).c[0] + 0.5f * l.half * h.start.c[0] * (1.f - ease(u / 0.3f))) * px + 0.5f * (float)WIDE_PX;
                // Where it goes aslant it is wider across the picture.
                const float lean = was >= 0.f ? fabsf(x - was) : 0.f, half = 0.5f * hair_px * h.thin * mix(1.f, 0.40f, ease((t - 0.4f) / 0.6f)) + 0.5f * leastf(lean, 3.f);
                was = x;
                // Light goes from hair to hair and comes out pale; a flat strip has none of that, so it is painted in.
                const V3 hue = tinted(&l, &h, sqrtf(t));
                const float gray = (hue.c[0] + hue.c[1] + hue.c[2]) / 3.f;
                const V3 c = mul(lerp(hue, v3(gray, gray, gray), 0.28f), shade * mix(0.80f, 1.f, ease(u * 5.f)));
                for (float at = mostf(floorf(x - half), 0.f); at < x + half && at < (float)WIDE_PX; at += 1.f) {
                    const float cover = withinf(leastf(at + 1.f, x + half) - mostf(at, x - half), 0.f, 1.f);
                    if (cover <= 0.f) continue;
                    Dot_ *p = &AT(dots, y * WIDE_PX + place((double)at));
                    const float by = p->a > 0.f ? cover : 1.f, round_ = withinf((at + 0.5f - x) / mostf(half, 0.75f), -1.f, 1.f), wide_ = withinf((x / (float)WIDE_PX - 0.5f) * 2.f, -1.f, 1.f);
                    p->color = lerp(p->color, c, by);
                    p->n = lerp(p->n, v3(0.42f * round_ + 0.20f * wide_, 0.f, 1.f), by);
                    p->deep = mix(p->deep, up, by);
                    p->a += cover * (1.f - p->a);
                }
            }
        }
        const size_t left = (tile % ACROSS) * WIDE_PX, top = (tile / ACROSS) * HIGH_PX;
        for (size_t y = 0; y < HIGH_PX; y++) {
            // What is let through has the colour of the hair beside it, or edges are pale from afar.
            const V3 mean = mul(lerp(l.root, l.tip, ease((float)y / (float)HIGH_PX * 1.25f)), 0.75f);
            for (size_t x = 0; x < WIDE_PX; x++) {
                const Dot_ *p = &AT(dots, y * WIDE_PX + x);
                const size_t at = (top + y) * SIDE_PX + left + x;
                const V3 c = p->a > 0.02f ? p->color : mean, n = p->a > 0.02f ? unit(p->n) : v3(0.f, 0.f, 1.f);
                uint8_t *q = SPAN(d->out->color, at * 4, 4), *way = SPAN(d->out->normal, at * 3, 3), *orm = SPAN(d->out->orm, at * 3, 3);
                for (int i = 0; i < 3; i++) { q[i] = byte_of(screen(c.c[i])); way[i] = byte_of(n.c[i] * 0.5f + 0.5f); }
                q[3] = x == 0 || x == WIDE_PX - 1 || y == HIGH_PX - 1 ? 0 : byte_of(p->a * 1.15f);
                orm[0] = byte_of(0.55f + 0.45f * p->deep);
                orm[1] = byte_of(0.50f);
                orm[2] = 0;
            }
        }
        mem_close(&own);
    }
}
static float hue_far(const Hue *a, const Hue *b) { float s = 0.f; for (int k = 0; k < 6; k++) s += sq(a->c[k] - b->c[k]); return s; }
typedef struct { const Locks *locks; const GroomNear *near; const Hues *own; Hues *to; } Beside;
static void blend_some(void *of, size_t from, size_t to) {
    const Beside *b = of;
    for (size_t i = from; i < to; i++) {
        GroomFound few[7];
        const size_t n = groom_near_few(b->near, AT(*b->locks, i).rows[0].at, 7, NULL, NULL, 0, few);
        Hue sum = AT(*b->own, i);
        for (int c = 0; c < 6; c++) {
            for (size_t k = 0; k < n; k++) sum.c[c] += AT(*b->own, few[k].i).c[c];
            sum.c[c] /= (float)(n + 1);
        }
        AT(*b->to, i) = sum;
    }
}
/// Colours of locks in as many kinds as there are pairs of pictures; which each is of.
static void hues(Mem *m, const Locks *locks, unsigned threads, Ids *of, Hue mid[KINDS]) {
    const size_t n = locks->n;
    Hues own = {0}, all = {0};
    SIZED(m, *of, n);
    float room = 0.f;
    for (size_t i = 0; i < n; i++) {
        const Lock *l = &AT(*locks, i);
        Hue h;
        for (int k = 0; k < 3; k++) { h.c[k] = sqrtf(l->root.c[k]); h.c[k + 3] = 1.4f * sqrtf(l->tip.c[k]); }
        PUSH(m, own, h);
        room += 2.f * l->half / (float)n;
    }
    // Hairs of neighbours lie among each other, and strips do not: each has something of the colour of those round it, or they stand apart as paddles do.
    GroomNear near = near_new(mostf(room, 1e-3f));
    for (uint32_t i = 0; i < n; i++) groom_near_put(m, &near, AT(*locks, i).rows[0].at, i);
    SIZED(m, all, n);
    share(n, 256, threads, blend_some, &(Beside){locks, &near, &own, &all});
    // Each next one is what is least like those there are.
    mid[0] = AT(all, 0);
    for (size_t k = 1; k < KINDS; k++) {
        float most_ = -1.f;
        for (size_t i = 0; i < n; i++) {
            float d = FLT_MAX;
            for (size_t j = 0; j < k; j++) d = leastf(d, hue_far(&AT(all, i), &mid[j]));
            if (d > most_) { most_ = d; mid[k] = AT(all, i); }
        }
    }
    for (int turn = 0; turn < 12; turn++) {
        double sum[KINDS][7] = {{0.}};
        for (size_t i = 0; i < n; i++) {
            size_t best = 0;
            for (size_t k = 1; k < KINDS; k++) if (hue_far(&AT(all, i), &mid[k]) < hue_far(&AT(all, i), &mid[best])) best = k;
            AT(*of, i) = (uint32_t)best;
            for (int c = 0; c < 6; c++) sum[best][c] += (double)AT(all, i).c[c];
            sum[best][6] += 1.;
        }
        for (size_t k = 0; k < KINDS; k++) if (sum[k][6] > 0.) for (int c = 0; c < 6; c++) mid[k].c[c] = (float)(sum[k][c] / sum[k][6]);
    }
}

// ---- the strips
static size_t pieces_of(const Lock *l) {
    float turn = 0.f;
    for (size_t k = 1; k < ROWS; k++) turn += acosf(withinf(dot(l->rows[k].along, l->rows[k - 1].along), -1.f, 1.f));
    return between(2 + place((double)(l->long_ / 0.22f)) + place((double)(turn / 0.9f)), 3, MOST_PIECES);
}
/// Where along a lock the `k`th of so many cuts is: they lie closer where it bends, or a bend shows as corners.
static float cut_at(const Lock *l, size_t k, size_t pieces) {
    if (!k || k >= pieces) return k ? 1.f : 0.f;
    float each[ROWS], all = 0.f, sum = 0.f;
    each[0] = 0.f;
    for (size_t i = 1; i < ROWS; i++) { SPOT(each, i) = 1.f / (float)(ROWS - 1) + 0.45f * acosf(withinf(dot(l->rows[i].along, l->rows[i - 1].along), -1.f, 1.f)); all += SPOT(each, i); }
    const float want = all * (float)k / (float)pieces;
    for (size_t i = 1; i < ROWS; i++) {
        if (sum + SPOT(each, i) >= want) return ((float)(i - 1) + (want - sum) / SPOT(each, i)) / (float)(ROWS - 1);
        sum += SPOT(each, i);
    }
    return 1.f;
}
/// A strip along a lock: `aside` and `above` its middle, of half its width, `turned` round its own line, so much of its width and its length.
typedef struct { size_t tile, pieces; float aside, above, turned, slim, long_; bool mirrored; } Strip_;
static void strip_on(Mem *m, GroomLocked *out, const Lock *l, const Strip_ *x) {
    enum { SIDES = 2 * (MOST_PIECES + 1) };
    const uint32_t first = (uint32_t)out->at.n;
    V3 ways[SIDES];
    V2 uvs[SIDES];
    const float u0 = (float)(x->tile % ACROSS) / (float)ACROSS, v0 = (float)(x->tile / ACROSS * HIGH_PX) / (float)SIDE_PX;
    for (size_t k = 0; k <= x->pieces; k++) {
        const float t = cut_at(l, k, x->pieces), half = MARGIN * l->half * x->slim * mix(0.40f, 1.f, ease(t * 2.6f)), a = x->turned * mix(0.3f, 1.f, t), c = cosf(a), s = sinf(a);
        const Row r = row_at(l, t * x->long_);
        const V3 up = unit(r.up), flat = unit(r.side), side = add(mul(flat, c), mul(up, s)), away = sub(mul(up, c), mul(flat, s));
        const V3 mid = add(r.at, add(mul(flat, x->aside * l->half * ease(t * 2.f + 0.2f)), mul(up, x->above * l->half * l->deep * ease(t * 3.f))));
        for (size_t e = 0; e < 2; e++) {
            const float way = e ? 1.f : -1.f;
            V3 q = add(mid, mul(side, way * half));
            // Its root is in the skin, the rest lies on it.
            const float high = r.high + dot(sub(q, r.at), r.ground), clear = k ? 0.003f : -0.004f;
            if (r.high < 1e2f && (k ? high < clear : high > clear)) q = add(q, mul(r.ground, clear - high));
            PUSH(m, out->at, q);
            // It is lit as the round lock it stands for, and as the coat it is of.
            SPOT(ways, 2 * k + e) = unit(add(add(mul(away, 0.22f), mul(r.ground, 0.85f)), mul(side, way * 0.30f)));
            SPOT(uvs, 2 * k + e) = (V2){{u0 + ((e == 1) != x->mirrored ? 0.996f : 0.004f) / (float)ACROSS, 1.f - (v0 + (0.002f + 0.996f * t) * (float)HIGH_PX / (float)SIDE_PX)}};
        }
    }
    for (uint32_t k = 0; k < x->pieces; k++) for (uint32_t t = 0; t < 2; t++) {
        uint32_t c[3] = {2 * k, 2 * k + 1 + 2 * t, 2 * k + 3 - t};
        const V3 a = AT(out->at, first + c[0]), n = cross(sub(AT(out->at, first + c[1]), a), sub(AT(out->at, first + c[2]), a));
        // Its front is the side that looks away from the skin.
        if (dot(n, add(SPOT(ways, c[0]), add(SPOT(ways, c[1]), SPOT(ways, c[2])))) < 0.f) { const uint32_t was = c[1]; c[1] = c[2]; c[2] = was; }
        PUSH(m, out->tris, ((Tri){{first + c[0], first + c[1], first + c[2]}}));
        for (int i = 0; i < 3; i++) { PUSH(m, out->n, SPOT(ways, c[i])); PUSH(m, out->uv, SPOT(uvs, c[i])); }
    }
}
static void strips(Mem *m, Mem *own, const Work *w, const Ids *hue, GroomLocked *out) {
    const size_t n = w->locks.n;
    size_t all = 0, left = w->with->tris, bare = 0;
    Turns order = {0};
    for (size_t i = 0; i < n; i++) { all += 2 * pieces_of(&AT(w->locks, i)); PUSH(own, order, ((Turn){luck_of(AT(w->locks, i).id, 0, 70), (uint32_t)i})); }
    if (order.n) qsort(order.p, order.n, sizeof *order.p, in_turn);
    const float kept = leastf(1.f, (float)left / (float)most_of(all, 1)), wider = leastf(1.f / sqrtf(kept), 1.8f);
    for (size_t k = 0; k < n; k++) {
        const uint32_t i = AT(order, k).i;
        const Lock *l = &AT(w->locks, i);
        const size_t p = pieces_of(l);
        if (2 * p > left) { bare++; continue; }
        left -= 2 * p;
        strip_on(m, out, l, &(Strip_){AT(*hue, i) * 2, p, 0.f, -0.25f, 0.f, wider, 1.f, luck_of(l->id, 0, 71) < 0.5f});
    }
    // More of them over those where there are triangles left, slimmer, each a little beside the last and turned on its edge.
    for (uint32_t turn = 0; turn < 4; turn++) for (size_t k = 0; k < n; k++) {
        const uint32_t i = AT(order, k).i;
        const Lock *l = &AT(w->locks, i);
        const size_t p = most_of(pieces_of(l) - 1, 3);
        if (2 * p > left) continue;
        left -= 2 * p;
        const float side = (turn % 2 ? -1.f : 1.f) * (luck_of(l->id, 0, 72) < 0.5f ? -1.f : 1.f);
        strip_on(m, out, l, &(Strip_){AT(*hue, i) * 2 + 1, p, side * (0.25f + 0.45f * luck_of(l->id, turn, 73)), 0.5f + 0.8f * luck_of(l->id, turn, 74), side * (0.15f + 0.5f * luck_of(l->id, turn, 75)),
            0.62f + 0.3f * luck_of(l->id, turn, 76), 0.80f + 0.2f * luck_of(l->id, turn, 77), luck_of(l->id, turn, 78) < 0.5f});
    }
    out->bare = (float)bare / (float)most_of(n, 1);
}

void groom_locks(Mem *m, const GroomOwn *o, const Mesh *skin, const GroomLocksWith *with, GroomLocked *out) {
    *out = (GroomLocked){.side = SIDE_PX};
    if (o->points < 2 || !o->lines.n) return;
    Mem own;
    mem_open(&own);
    const size_t n = o->lines.n / o->points;
    const Tri3s tris = mesh_tri3s(&own, skin->at, skin->corners);
    const Bvh tree = bvh_on(&own, tris, with->threads);
    V3s up = {0};
    SIZED(&own, up, tris.n);
    for (size_t i = 0; i < tris.n; i++) { const Tri3 t = AT(tris, i); AT(up, i) = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))); }
    Work w = {.o = o, .with = with, .skin = &tree, .up = &up};
    SIZED(&own, w.locks, n);
    share(n, 64, with->threads, lock_some, &w);
    // How many hairs each gets: by how much room it takes.
    Reals room = {0};
    double all = 0., cover = 0., sum = 0.;
    for (size_t i = 0; i < n; i++) {
        const Lock *l = &AT(w.locks, i);
        const float much = of_line(&o->density, i, 1.f);
        PUSH(&own, room, (double)(l->half * l->long_ * much));
        all += AT(room, i);
        cover += (double)(l->half * much / l->wide);
        out->wide = mostf(out->wide, 1.25f * l->wide);
    }
    // Side by side they cover their lock some four times.
    const double want = with->strands ? (double)with->strands : within(cover * 8., (double)n * 6., 600000.);
    SIZED(&own, w.many, n);
    SIZED(&own, w.first, n);
    for (size_t i = 0; i < n; i++) {
        const size_t before = place(sum + 0.5);
        sum += all > 0. ? AT(room, i) / all * want : 0.;
        AT(w.first, i) = (uint32_t)before;
        AT(w.many, i) = (uint32_t)(place(sum + 0.5) - before);
    }
    out->many = place(sum + 0.5);
    if (with->hairs && out->many) {
        SIZED(m, w.counts, out->many);
        share(n, 64, with->threads, count_some, &w);
        size_t at = 0;
        for (size_t i = 0; i < out->many; i++) { PUSH(&own, w.points, at); at += AT(w.counts, i); }
        SIZED(m, w.at, at);
        SIZED(m, w.color, at);
        SIZED(m, w.wide_, at);
        share(n, 16, with->threads, hair_some, &w);
        out->hairs = (GroomBunch){.counts = w.counts, .at = w.at, .color = w.color, .wide = w.wide_};
    }
    // What the pictures show: of each kind of colour the lock that is most like the middle one in how it is made.
    Ids hue = {0};
    Hue mid[KINDS];
    hues(&own, &w.locks, with->threads, &hue, mid);
    Drawing d = {.w = &w, .out = out};
    for (size_t kind = 0; kind < KINDS; kind++) {
        double half = 0., long_ = 0., some = 0.;
        for (size_t i = 0; i < n; i++) if (AT(hue, i) == kind) { half += (double)AT(w.locks, i).half; long_ += (double)AT(w.locks, i).long_; some += 1.; }
        for (size_t t = 0; t < 2; t++) {
            double far = DBL_MAX;
            for (size_t i = 0; i < n; i++) {
                if (AT(hue, i) != kind) continue;
                const Lock *l = &AT(w.locks, i);
                const double x = fabs((double)l->half * some / half - 1.) + fabs((double)l->long_ * some / long_ - 1.) + (t ? 0.3 * (double)luck_of(l->id, 0, 80) : 0.);
                if (x < far) { far = x; d.like[kind][t] = (uint32_t)i; }
            }
        }
        for (int k = 0; k < 3; k++) { d.root[kind].c[k] = sq(mid[kind].c[k]); d.tip[kind].c[k] = sq(mid[kind].c[k + 3] / 1.4f); }
    }
    SIZED(m, out->color, (size_t)SIDE_PX * SIDE_PX * 4);
    SIZED(m, out->normal, (size_t)SIDE_PX * SIDE_PX * 3);
    SIZED(m, out->orm, (size_t)SIDE_PX * SIDE_PX * 3);
    share(TILES, 1, with->threads, tile_some, &d);
    strips(m, &own, &w, &hue, out);
    mem_close(&own);
}
