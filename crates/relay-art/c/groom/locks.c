// See locks.h. A lock is a line with a frame at each point: along, across, and up from what lies under it. A hair is a place in that frame, which moves
// with how far along it is: at the root where it grows, then in its small lock, its bunch of some hairs, and at the end all but on their middle.
#include "groom/locks.h"
#include "groom/in.h"

enum { ROWS = 24, SMALL = 9, BUNCHES = 12, MOST_PTS = 40, FEW_PTS = 7, USUAL = 14, BESIDE = 6 };
typedef struct { V3 at, along, side, up, ground; float high; } Row;                     // ground: the way out of what lies under it; high: how far it is over that
typedef struct {
    Row rows[ROWS];
    float long_, half, deep, clump, curl, wave, phase, fly, under, wide;
    float broad;        // how much wider it is than hair so long falls together, 0 to 1
    V3 root, tip;
    uint32_t id;
} Lock;
LIST(Lock, Locks);
LIST(size_t, Places);
typedef struct { const GroomOwn *o; const GroomLocksWith *with; const Bvh *skin; const V3s *up; Locks locks; Ids many, first, counts; Places points; V3s at, color; Floats wide_; Ids beside; V3s round; bool alike; } Work;    // beside: of each lock the BESIDE nearest ones, itself where there are fewer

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
        *l = (Lock){.long_ = long_, .half = 0.5f * of_line(&o->lock, i, withinf(0.12f * long_, 0.004f, 0.05f)), .clump = of_line(&o->clump, i, 0.5f), .curl = of_line(&o->curl, i, 0.f), .wave = of_line(&o->wave, i, mostf(0.4f * long_, 0.01f)),
            .fly = of_line(&o->fly, i, 0.1f), .under = of_line(&o->under, i, 0.2f), .wide = of_line(&o->wide, i, 8e-5f), .id = dice(w->with->seed, (uint32_t)i)};
        // One width said for all is that of most: hair falls into slim locks and broad ones. Said one by one they are as their maker has them.
        const float said = l->half;
        if (w->alike) l->half *= mix(0.6f, 1.6f, sq(luck_of(l->id, 0, 4)));
        // Broad is by what was said, or less: a long lock that luck made wider runs out to a point as its neighbours do.
        l->broad = ease((2.f * leastf(said, l->half) / mostf(long_, 1e-5f) - 0.25f) / 0.35f);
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
/// loose: it goes its own way; under: short, below the rest.
typedef struct { V2 small, bunch, own, to, stray, start; float long_, phase, light, warm, thin, bend, roam, turn; bool loose, under; } Hair;
static V2 in_disc(uint32_t seed, uint32_t i, uint32_t k) { const float r = sqrtf(luck_of(seed, i, k)), t = TAU_ * luck_of(seed, i, k + 1); return (V2){{r * cosf(t), r * sinf(t)}}; }
static Hair hair_of(const Lock *l, uint32_t j, float vary) {
    // A narrow lock is of few small ones: each some 7 mm.
    const uint32_t many = (uint32_t)between(place((double)(2.f * l->half / 0.007f)), 2, SMALL), s = (uint32_t)least_of(place((double)(sqrtf(luck_of(l->id, j, 10)) * (float)many)), many - 1);
    const uint32_t b = s * BUNCHES + (uint32_t)least_of(place((double)(luck_of(l->id, j, 11) * (float)BUNCHES)), BUNCHES - 1);
    Hair h = {.small = in_disc(l->id, s, 20), .bunch = in_disc(l->id, b, 24), .own = in_disc(l->id, j, 28), .to = in_disc(l->id, s, 32), .start = in_disc(l->id, j, 36)};
    const bool under = h.under = luck_of(l->id, j, 40) < l->under;
    h.loose = luck_of(l->id, j, 41) < l->fly;
    h.long_ = (s + 1 == many ? 1.f : 0.60f + 0.36f * luck_of(l->id, s, 42)) * (0.86f + 0.14f * luck_of(l->id, b, 43)) * (1.f - 0.5f * powf(luck_of(l->id, j, 44), 1.4f));
    // What is at the side of a lock ends sooner, so that it runs out to a point.
    h.long_ *= 1.f - 0.22f * sq(h.small.c[0]) - 0.12f * sq(h.bunch.c[0]);
    if (under) h.long_ *= 0.35f + 0.35f * luck_of(l->id, j, 45);
    h.phase = 1.1f * chance(l->id, s, 46) + 0.5f * chance(l->id, b, 47) + 0.25f * chance(l->id, j, 48);
    h.light = expf(vary * (0.8f * chance(l->id, s, 50) + 0.7f * chance(l->id, b, 51) + 0.8f * chance(l->id, j, 52)));
    h.warm = vary * 0.35f * (chance(l->id, s, 53) + chance(l->id, j, 54));
    h.thin = 0.75f + 0.5f * luck_of(l->id, j, 55);
    h.bend = chance(l->id, j, 56);
    // No hair runs beside the next all the way: each goes over and under those round it, or a lock is a blade.
    h.roam = l->long_ * (0.008f + 0.042f * sq(luck_of(l->id, j, 64))) * (1.f - 0.4f * l->clump);
    h.turn = TAU_ * luck_of(l->id, j, 65);
    const float far = l->long_ * (0.03f + 0.10f * sq(luck_of(l->id, j, 57)));
    if (h.loose) h.stray = (V2){{1.6f * far * chance(l->id, j, 58), far * (0.25f + luck_of(l->id, j, 59))}};
    return h;
}
/// Where it is beside the middle of its lock a share `u` along that: across and up, metres.
static V2 beside_at(const Lock *l, const Hair *h, float u) {
    const float close = l->clump * (h->loose ? 0.45f : 1.f) * (1.f - 0.5f * l->broad);
    // The lock is fullest near its root; its small ones fall together from there on, their bunches a little later.
    const float whole_ = mix(1.f, 0.58f, l->clump * (1.f - l->broad) * ease(u * 1.1f)), small = mix(0.62f, 0.15f, close * ease(u * 1.15f + 0.05f)), bunch = mix(0.34f, 0.06f, close * ease(u * 1.25f)), swing = sq(u);
    V2 o;
    for (int c = 0; c < 2; c++) o.c[c] = l->half * (whole_ * h->small.c[c] * 0.72f + small * h->bunch.c[c] + bunch * h->own.c[c] + swing * (1.f + 0.8f * l->broad) * h->to.c[c]) + h->stray.c[c] * u * sqrtf(u);
    o.c[0] += l->half * 0.10f * h->bend * sinf(3.f * u + 5.f * h->bend);
    o.c[0] += h->roam * ease(3.f * u) * (sinf(h->turn + (4.f + 3.f * h->bend) * u) - sinf(h->turn));
    o.c[1] += 0.6f * h->roam * ease(3.f * u) * sinf(1.7f * h->turn + 5.f * u);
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
/// of: the lock whose colour it has.
static V3 tinted(const Lock *of, const Hair *h, float u) {
    V3 c = mul(lerp(of->root, of->tip, ease(u * 1.25f)), h->light);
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
            // Its colour is half its own and half that of those round it. Hairs of neighbours lie among each other: a lock all of one colour beside one all of another is a blade of grass.
            const Lock *hue = luck_of(l->id, j, 62) < 0.45f ? &AT(w->locks, AT(w->beside, i * BESIDE + least_of(place((double)(luck_of(l->id, j, 63) * (float)BESIDE)), BESIDE - 1))) : l;
            Lock hued = *hue;
            hued.root = lerp(hue->root, AT(w->round, 2 * i), 0.65f);
            hued.tip = lerp(hue->tip, AT(w->round, 2 * i + 1), 0.65f);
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
                color[k] = tinted(&hued, &h, t);
                wide_[k] = l->wide * h.thin * thin_at(t);
            }
        }
    }
}

// ---- the same hairs for strips
typedef struct { const Work *w; GroomHairs *out; } Evenly;
static void even_some(void *of, size_t from, size_t to) {
    const Evenly *e = of;
    const Work *w = e->w;
    const size_t k = e->out->n;
    for (size_t l = from; l < to; l++) for (uint32_t j = 0; j < AT(w->many, l); j++) {
        const size_t i = AT(w->first, l) + j, n = AT(w->counts, i), begin = AT(w->points, i);
        const V3 *p = SPAN(w->at, begin, n), *color = SPAN(w->color, begin, n);
        V3 *at = SPAN(e->out->at, i * k, k);
        for (size_t q = 0; q < k; q++) at[q] = rounded(p, n, (float)q / (float)(k - 1) * (float)(n - 1));
        AT(e->out->root, i) = color[0];
        AT(e->out->tip, i) = color[n - 1];
        AT(e->out->up, i) = AT(w->locks, l).rows[0].ground;
        AT(e->out->wide, i) = AT(w->wide_, begin);
        const Hair h = hair_of(&AT(w->locks, l), j, 0.f);
        // Under locks that are wide for how long they are lies hair that is of none: on strips of its own it hides the skin where they part.
        const bool none = h.under && luck_of(AT(w->locks, l).id, j, 69) < AT(w->locks, l).broad;
        AT(e->out->lock, i) = none ? UINT32_MAX : (uint32_t)l;
        AT(e->out->ask, i) = none ? 1.2f : 1.f;
    }
}

void groom_locks(Mem *m, const GroomOwn *o, const Mesh *skin, const GroomLocksWith *with, GroomLocked *out) {
    *out = (GroomLocked){0};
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
    w.alike = n > 1;
    for (size_t i = 1; i < o->lock.n; i++) w.alike &= AT(o->lock, i) == AT(o->lock, 0);
    share(n, 64, with->threads, lock_some, &w);
    // One that stands off by itself is a spike as thick as it was drawn to be among others: alone it is a wisp.
    Floats lone = {0};
    GroomNear mids = near_new(0.03f);
    for (uint32_t i = 0; i < n; i++) groom_near_put(&own, &mids, AT(w.locks, i).rows[ROWS * 2 / 3].at, i);
    for (uint32_t i = 0; i < n; i++) {
        GroomFound few[4];
        const Lock *l = &AT(w.locks, i);
        const size_t some = groom_near_few(&mids, l->rows[ROWS * 2 / 3].at, 4, NULL, NULL, 0, few);
        PUSH(&own, lone, n < 8 ? 0.f : ease((few[some - 1].d / (2.f * l->half) - 1.5f) / 1.5f) * ease((l->rows[ROWS * 2 / 3].high / l->long_ - 0.15f) / 0.2f));
    }
    for (size_t i = 0; i < n; i++) AT(w.locks, i).half *= 1.f - 0.55f * AT(lone, i);
    // How many hairs each gets: by how much room it takes.
    Reals room = {0};
    double all = 0., cover = 0., sum = 0.;
    float wide_ = 0.f;
    for (size_t i = 0; i < n; i++) {
        const Lock *l = &AT(w.locks, i);
        const float much = of_line(&o->density, i, 1.f);
        PUSH(&own, room, (double)(l->half * l->long_ * much * (1.f - 0.5f * AT(lone, i))));
        all += AT(room, i);
        wide_ += 2.f * l->half;
        cover += (double)(l->half * much / l->wide);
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
    if (out->many) {
        SIZED(m, w.counts, out->many);
        share(n, 64, with->threads, count_some, &w);
        size_t at = 0;
        for (size_t i = 0; i < out->many; i++) { PUSH(&own, w.points, at); at += AT(w.counts, i); }
        SIZED(m, w.at, at);
        SIZED(m, w.color, at);
        SIZED(m, w.wide_, at);
        GroomNear near = near_new(mostf(wide_ / (float)n, 1e-3f));
        for (uint32_t i = 0; i < n; i++) groom_near_put(&own, &near, AT(w.locks, i).rows[0].at, i);
        for (uint32_t i = 0; i < n; i++) {
            GroomFound few[BESIDE];
            const size_t some = groom_near_few(&near, AT(w.locks, i).rows[0].at, BESIDE, NULL, NULL, 0, few);
            for (size_t q = 0; q < BESIDE; q++) PUSH(&own, w.beside, q < some ? few[q].i : i);
            V3 root = {{0.f, 0.f, 0.f}}, tip = root;
            for (size_t q = 0; q < BESIDE; q++) { const Lock *l = &AT(w.locks, AT(w.beside, (size_t)i * BESIDE + q)); root = add(root, mul(l->root, 1.f / (float)BESIDE)); tip = add(tip, mul(l->tip, 1.f / (float)BESIDE)); }
            PUSH(&own, w.round, root);
            PUSH(&own, w.round, tip);
        }
        share(n, 16, with->threads, hair_some, &w);
        size_t k = USUAL;
        for (size_t i = 0; i < w.counts.n; i++) k = most_of(k, AT(w.counts, i));
        GroomHairs *e = &out->even;
        *e = (GroomHairs){.n = k, .full = o->wide.n ? 0.f : 1.f};
        SIZED(m, e->at, out->many * k); SIZED(m, e->root, out->many); SIZED(m, e->tip, out->many); SIZED(m, e->up, out->many); SIZED(m, e->wide, out->many); SIZED(m, e->lock, out->many); SIZED(m, e->ask, out->many);
        share(n, 16, with->threads, even_some, &(Evenly){&w, e});
        out->hairs = (GroomBunch){.counts = w.counts, .at = w.at, .color = w.color, .wide = w.wide_};
    }
    mem_close(&own);
}
