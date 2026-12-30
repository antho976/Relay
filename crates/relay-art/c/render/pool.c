// Patches are filled in rounds, each reading only what the rounds before it left, and are summed in whole numbers, so any number of
// threads in any order gives the same light to the last bit.
#include "base/sort.h"
#include "render/blank.h"
#include "render/pool.h"

/// How wide a patch is near the subject, of the subject's own reach.
#define PATCH .06f
/// A patch met by fewer paths than this says nothing yet.
#define ENOUGH 12
/// Steps a unit of light is counted in.
#define STEPS 1048576.

static inline size_t mix(uint64_t k) { return (size_t)((k ^ k >> 31) * 0x9e3779b97f4a7c15u >> 20); }

float pool_wide(const LightPool *a, V3 p) {
    V3 d = sub(p, a->mid);
    float far = mostf(mostf(fabsf(d.c[0]), fabsf(d.c[1])), fabsf(d.c[2])) / (a->reach * 2.5f);
    return a->reach * PATCH * (far > 1.f ? ldexpf(1.f, (int)withinf(floorf(log2f(far)), -200.f, 200.f) + 1) : 1.f);
}
static uint64_t key_of(const LightPool *a, V3 p, V3 n) {
    float wide_ = pool_wide(a, p);
    uint64_t level = place((double)roundf(log2f(wide_ / (a->reach * PATCH)))), k;
    V3 d = sub(p, a->mid);
    k = (uint64_t)1 << 63 | (level < 63 ? level : 63) << 57;
    for (int i = 0; i < 3; i++) k |= ((uint64_t)whole((double)roundf(n.c[i] * 1.49f)) & 3) << (55 - 2 * i);
    for (int i = 0; i < 3; i++) k |= (((uint64_t)whole((double)floorf(d.c[i] / wide_)) + (1 << 16)) & 0x1ffff) << (34 - 17 * i);
    return k;
}
bool pool_at(const LightPool *a, V3 p, V3 n, const V3 across[2], V2 u, V3 *out) {
    if (!a->table.n) return false;
    // Read from a little to the side, by luck: patches run into each other and show no edges.
    float wide_ = pool_wide(a, p);
    V3 q = add(p, add(mul(across[0], (u.c[0] - .5f) * wide_), mul(across[1], (u.c[1] - .5f) * wide_)));
    uint64_t key = key_of(a, q, n);
    for (size_t i = mix(key) & a->mask;; i = (i + 1) & a->mask) {
        const PoolPatch *t = &AT(a->table, i);
        if (t->key == key) { *out = t->light; return true; }
        if (!t->key) return false;
    }
}

/// What each patch has got so far, and by how many paths: a table with room, `n` in it.
typedef struct { uint64_t key; int64_t l[3]; uint32_t n; } Sum;
LIST(Sum, Sums);
typedef struct { Sums table; size_t n; } Filling;
static Sum *sum_at(Sums *t, uint64_t key) {
    size_t mask = t->n - 1, i = mix(key) & mask;
    while (AT(*t, i).key && AT(*t, i).key != key) i = (i + 1) & mask;
    return &AT(*t, i);
}
static void sum_add(Mem *m, Filling *f, uint64_t key, V3 l) {
    if (f->n * 2 >= f->table.n) {
        Sums old = f->table, to = {0};
        SIZED(m, to, old.n ? old.n * 2 : 1024);
        for (size_t i = 0; i < old.n; i++) if (old.p[i].key) *sum_at(&to, old.p[i].key) = old.p[i];
        f->table = to;
    }
    Sum *s = sum_at(&f->table, key);
    if (!s->key) { s->key = key; f->n++; }
    for (int k = 0; k < 3; k++) s->l[k] += whole((double)leastf(l.c[k], 1e6f) * STEPS);
    s->n++;
}

static void set(Mem *m, LightPool *a, const Filling *f) {
    Keyeds keys = {0}, spare = {0};
    for (size_t i = 0; i < f->table.n; i++) if (f->table.p[i].n >= ENOUGH) PUSH(m, keys, (Keyed){f->table.p[i].key, (uint32_t)i});
    sort_keyed(m, &keys, &spare, 1);
    size_t room = 1;
    while (room < keys.n * 2 + 1) room *= 2;
    a->patches = keys.n; a->mask = room - 1;
    a->table = (PoolPatches){0};
    SIZED(m, a->table, room);
    for (size_t k = 0; k < keys.n; k++) {
        const Sum *s = &AT(f->table, keys.p[k].v);
        size_t i = mix(s->key) & a->mask;
        while (AT(a->table, i).key) i = (i + 1) & a->mask;
        PoolPatch *p = &AT(a->table, i);
        p->key = s->key;
        for (int c = 0; c < 3; c++) p->light.c[c] = (float)((double)s->l[c] / STEPS / (double)s->n);
    }
}

/// Four by four pixels, in an order that is spread out however soon it is left off.
static const uint8_t ORDER[16][2] = {{0, 0}, {2, 2}, {2, 0}, {0, 2}, {1, 1}, {3, 3}, {3, 1}, {1, 3}, {1, 0}, {3, 2}, {3, 0}, {1, 2}, {0, 1}, {2, 3}, {2, 1}, {0, 3}};
typedef struct { uint64_t key; V3 light; } Gift;
LIST(Gift, Gifts);
LIST(Gifts, GiftLists);
typedef struct { Mem *m; const RenderScene *s; const Eye *eye; const Shot *shot; size_t done, round; bool moves; GiftLists *found; const Blank *blank; } Round;
static void rows(void *of, size_t from, size_t to) {
    const Round *w = of;
    float wd = (float)w->shot->size[0], hd = (float)w->shot->size[1];
    Mattes places;
    for (uint32_t by = (uint32_t)from; by < to; by++) {
        // Many rows' lists grow at once: each thread fills one of its own and hands it over whole.
        Gifts found = {0};
        for (uint32_t bx = 0; bx < (w->shot->size[0] + 3) / 4; bx++) for (size_t k = w->done; k < w->done + w->round && k < 16; k++) {
            uint32_t x = bx * 4 + ORDER[k][0], y = by * 4 + ORDER[k][1];
            if (x < w->shot->size[0] && y < w->shot->size[1] && blank_at(w->blank, x, y)) continue;
            Sampler r = sampler(bx, by, sample_hash(w->shot->seed ^ 0x706f6f6cu), (uint32_t)k);
            if (w->moves) r = sampler_timed(r);
            V2 u = draw_two(&r);
            V3 o, d;
            eye_ray(w->eye, ((float)x + u.c[0]) / wd, ((float)y + u.c[1]) / hd, r.when, &r, &o, &d);
            places.n = 0;
            trace_scout(w->s, o, d, &w->shot->rules, &r, &places);
            for (size_t i = 0; i < places.n; i++) {
                V3 l = trace_falls(w->s, &places.p[i], &w->shot->rules, &r);
                if (isfinite(l.c[0]) && isfinite(l.c[1]) && isfinite(l.c[2])) PUSH(w->m, found, (Gift){key_of(w->s->pool, places.p[i].at, places.p[i].n), l});
            }
        }
        AT(*w->found, by) = found;
    }
}
void pool_fill(Mem *m, RenderScene *s, const Eye *eye, const Shot *shot, V3 mid, float reach, unsigned threads) {
    size_t cap = 0;
    LightPool *pool = mem_grow(m, NULL, &cap, 1, sizeof *pool);
    *pool = (LightPool){.mid = mid, .reach = reach};
    s->pool = pool;
    const Blank blank = blank_new(m, s, eye, shot->size, &shot->rules);
    Filling sums = {0};
    size_t done = 0;
    static const size_t rounds[5] = {1, 1, 2, 4, 8};
    for (int i = 0; i < 5; done += rounds[i], i++) {
        GiftLists found = {0};
        SIZED(m, found, (shot->size[1] + 3) / 4);
        Round w = {m, s, eye, shot, done, rounds[i], scene_moves(s) || eye->goes, &found, &blank};
        share(found.n, 1, threads, rows, &w);
        for (size_t y = 0; y < found.n; y++) { Gifts g = found.p[y]; for (size_t k = 0; k < g.n; k++) sum_add(m, &sums, g.p[k].key, g.p[k].light); }
        set(m, pool, &sums);
        if (shot->until > 0. && shoot_now() >= shot->until) return;
    }
}
