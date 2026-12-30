// How shut in every place of a model is, asked again only where something near it changed. Rays from hundreds of thousands of points
// are most of what finishing a figure costs, and another helmet shuts in no knee: what was found at a point is known again by the
// point, its way out and all the triangles as near as its rays go. src/hollows.rs in C.
#include <float.h>
#include "model/finish.h"

/// A model of fewer points is asked as a whole; how many points are remembered, 12 bytes each; the most cells its room is told apart in.
enum { FEW = 4096, KEPT = 2000000, CELLS = 2000000, SLOTS = KEPT / FEW + 64 };

/// What one model was told: a number for each point and all that is near it, in order, and how shut in it is.
typedef struct { Mem mem; U64s of; Floats much; uint32_t reach, readers; bool is, old; } Told;      // `old`: goes once nobody reads it
struct Hollows { pthread_mutex_t lock; size_t n; uint32_t order[SLOTS]; Told told[SLOTS]; };        // `order`: the newest first

Hollows *hollow_open(Mem *mem) {
    size_t cap = 0;
    Hollows *h = mem_grow(mem, NULL, &cap, 1, sizeof *h);
    if (pthread_mutex_init(&h->lock, NULL)) give_up("no lock to be had");
    return h;
}
static void let_go(Told *t) { if (t->is && t->old && !t->readers) { mem_close(&t->mem); t->is = false; } }
void hollow_close(Hollows *h) {
    for (int i = 0; i < SLOTS; i++) { SPOT(h->told, i).old = true; let_go(&SPOT(h->told, i)); }
    pthread_mutex_destroy(&h->lock);
}

static uint64_t mix(uint64_t h, uint64_t x) {
    __extension__ typedef unsigned __int128 Large;
    Large m = (Large)(h ^ 0x9e3779b97f4a7c15u) * (x ^ 0xd6e8feb86659fd93u);
    return (uint64_t)m ^ (uint64_t)(m >> 64) ^ (h << 23 | h >> 41);
}
static uint64_t hashed(uint64_t h, V3 p) { for (int k = 0; k < 3; k++) h = mix(h, bits(p.c[k])); return h; }

/// The room a model is in, in cells that lie where they do whatever else is in it.
typedef struct { double cell; int64_t low[3]; size_t n[3], wide; } Room;
static Room room_of(V3s at, float reach) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < at.n; i++) { lo = lower(lo, AT(at, i)); hi = upper(hi, AT(at, i)); }
    // A ray starts a hair's breadth off its point.
    double far = (double)reach + 5e-4;
    Room r = {.cell = (double)reach / 4.};
    for (int i = 0; i < 200; i++) {
        double n[3];
        for (int k = 0; k < 3; k++) { r.low[k] = whole(floor((double)lo.c[k] / r.cell)); n[k] = floor((double)hi.c[k] / r.cell) - (double)r.low[k] + 1.; }
        if (n[0] * n[1] * n[2] <= (double)CELLS) { for (int k = 0; k < 3; k++) r.n[k] = upper_n(place(n[k]), 1); r.wide = place(ceil(far / r.cell)); return r; }
        r.cell *= 2.;
    }
    // Of what has no bounds everything is near.
    return (Room){.cell = r.cell, .n = {1, 1, 1}, .wide = 1};
}
static size_t many(const Room *r) { return r->n[0] * r->n[1] * r->n[2]; }
static void place_in(const Room *r, V3 p, size_t out[3]) {
    for (int k = 0; k < 3; k++) {
        int64_t c = whole(floor((double)p.c[k] / r->cell));
        // As many cells as there may be are far fewer than a whole number holds; what lies before the first is in it.
        out[k] = c <= r->low[k] ? 0 : lower_n((size_t)((uint64_t)c - (uint64_t)r->low[k]), r->n[k] - 1);
    }
}
static size_t cell_of(const Room *r, V3 p) { size_t c[3]; place_in(r, p, c); return (c[2] * r->n[1] + c[1]) * r->n[0] + c[0]; }
typedef struct { size_t a[3], b[3]; } Cells;
static Cells cells_of(const Room *r, const Tri3 *t) { Cells c; place_in(r, lower(lower(t->p[0], t->p[1]), t->p[2]), c.a); place_in(r, upper(upper(t->p[0], t->p[1]), t->p[2]), c.b); return c; }
#define EACH_CELL(r, c, i) for (size_t z_ = (c).a[2]; z_ <= (c).b[2]; z_++) for (size_t y_ = (c).a[1]; y_ <= (c).b[1]; y_++) for (size_t i = (z_ * (r)->n[1] + y_) * (r)->n[0] + (c).a[0], e_ = i + (c).b[0] - (c).a[0]; i <= e_; i++)
/// In each cell the sum of all as near as a ray goes.
static void spread(Mem *mem, const Room *r, U64s *of) {
    const size_t step[3] = {1, r->n[0], r->n[0] * r->n[1]};
    U64s line = {0};
    for (int k = 0; k < 3; k++) {
        size_t n = r->n[k], wide_ = r->wide, s = step[k];
        SIZED(mem, line, n + 1);
        for (size_t block = 0; block < of->n; block += s * n) for (size_t first = block; first < block + s; first++) {
            AT(line, 0) = 0;
            for (size_t i = 0; i < n; i++) AT(line, i + 1) = AT(line, i) + AT(*of, first + i * s);
            for (size_t i = 0; i < n; i++) AT(*of, first + i * s) = AT(line, wide_ >= n - i ? n : i + wide_ + 1) - AT(line, i > wide_ ? i - wide_ : 0);
        }
    }
}

typedef struct { const Room *room; V3s at, vn; const U64s *near; U64s of; Told *const *kept; size_t n; Floats out; Flags had; } Asking;
static void known(void *of, size_t from, size_t to) {
    Asking *a = of;
    for (size_t i = from; i < to; i++) {
        uint64_t k = hashed(hashed(AT(*a->near, cell_of(a->room, AT(a->at, i))), AT(a->at, i)), AT(a->vn, i));
        AT(a->of, i) = k;
        for (size_t t = 0; t < a->n && !AT(a->had, i); t++) {
            const U64s *l = &a->kept[t]->of;
            size_t lo = 0, hi = l->n;
            while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(*l, mid) < k) lo = mid + 1; else hi = mid; }
            if (lo < l->n && AT(*l, lo) == k) { AT(a->out, i) = AT(a->kept[t]->much, lo); AT(a->had, i) = 1; }
        }
    }
}
/// The same by what is `kept`; the points' own numbers are left in `of`.
static Floats again(Mem *mem, const Mesh *tri, V3s vn, float reach, Told *const *kept, size_t n, unsigned threads, U64s *of) {
    // Each goes as soon as the next is made of it: of a great oak they are ten times the oak itself.
    Mem cells, corners;
    mem_open(&cells);
    mem_open(&corners);
    Tri3s tris = mesh_tri3s(&corners, tri->at, tri->corners);
    Room room = room_of(tri->at, reach);
    U64s near = {0}, asks = {0};
    SIZED(&cells, near, many(&room));
    FILL(near, 0);
    for (size_t t = 0; t < tris.n; t++) {
        uint64_t h = 1;
        for (int k = 0; k < 3; k++) h = hashed(h, AT(tris, t).p[k]);
        Cells c = cells_of(&room, &AT(tris, t));
        EACH_CELL(&room, c, i) AT(near, i) += h;
    }
    spread(&cells, &room, &near);
    Asking a = {.room = &room, .at = tri->at, .vn = vn, .near = &near, .kept = kept, .n = n, .out = zeroes(mem, tri->at.n), .had = flags(mem, tri->at.n)};
    SIZED(mem, a.of, tri->at.n);
    share(tri->at.n, 4096, threads, known, &a);
    *of = a.of;
    Ids left = {0};
    for (size_t i = 0; i < a.had.n; i++) if (!AT(a.had, i)) PUSH(mem, left, (uint32_t)i);
    mem_close(&cells);
    if (!left.n) { mem_close(&corners); return a.out; }
    mem_open(&cells);
    // Only what their rays can meet.
    SIZED(&cells, asks, many(&room));
    FILL(asks, 0);
    for (size_t i = 0; i < left.n; i++) AT(asks, cell_of(&room, AT(tri->at, AT(left, i)))) = 1;
    spread(&cells, &room, &asks);
    size_t some = 0;
    for (size_t t = 0; t < tris.n; t++) {
        bool any = false;
        Cells c = cells_of(&room, &AT(tris, t));
        EACH_CELL(&room, c, i) any |= AT(asks, i) > 0;
        if (any) { const Tri3 its = AT(tris, t); AT(tris, some) = its; some++; }
    }
    mem_close(&cells);
    V3s from = {0}, up = {0};
    for (size_t i = 0; i < left.n; i++) { PUSH(mem, from, AT(tri->at, AT(left, i))); PUSH(mem, up, AT(vn, AT(left, i))); }
    Wide wide_ = bvh_wide_over(mem, (Tri3s){tris.p, some, some}, threads);
    mem_close(&corners);
    Floats new = finish_asked(mem, &wide_, from, up, reach, threads);
    for (size_t i = 0; i < left.n; i++) AT(a.out, AT(left, i)) = AT(new, i);
    return a.out;
}
/// Keeps what was found, and lets go what is too much.
static void keep_told(Mem *mem, Hollows *h, uint32_t reach, const U64s *of, const Floats *much, unsigned threads) {
    Keyeds all = {0}, spare = {0};
    for (size_t i = 0; i < of->n; i++) PUSH(mem, all, (Keyed){AT(*of, i), (uint32_t)i});
    sort_keyed(mem, &all, &spare, threads);
    pthread_mutex_lock(&h->lock);
    // The same model asked again, or by another at the same time: the newer one is kept.
    size_t kept = 0, points = of->n;
    for (size_t i = 0; i < h->n; i++) {
        Told *t = &SPOT(h->told, SPOT(h->order, i));
        bool same = t->reach == reach && t->of.n == all.n;
        for (size_t j = 0; j < all.n && same; j++) same = AT(t->of, j) == AT(all, j).key;
        points += same ? 0 : t->of.n;
        if (same || points > KEPT) { t->old = true; let_go(t); } else { uint32_t own = SPOT(h->order, i); SPOT(h->order, kept) = own; kept++; }
    }
    h->n = kept;
    uint32_t free_ = 0;
    while (free_ < SLOTS && SPOT(h->told, free_).is) free_++;
    if (free_ < SLOTS && h->n < SLOTS) {
        Told *t = &SPOT(h->told, free_);
        *t = (Told){.reach = reach, .is = true};
        mem_open(&t->mem);
        SIZED(&t->mem, t->of, all.n);
        SIZED(&t->mem, t->much, all.n);
        for (size_t i = 0; i < all.n; i++) { AT(t->of, i) = AT(all, i).key; AT(t->much, i) = AT(*much, AT(all, i).v); }
        for (size_t i = h->n; i > 0; i--) { uint32_t own = SPOT(h->order, i - 1); SPOT(h->order, i) = own; }
        SPOT(h->order, 0) = free_;
        h->n++;
    }
    pthread_mutex_unlock(&h->lock);
}
Floats hollow_all(Mem *mem, const Mesh *tri, V3s vn, float reach, Hollows *h, unsigned threads) {
    Mem own;
    mem_open(&own);
    Floats out = {0}, found;
    if (tri->at.n < FEW) {
        Bvh tree = solid_tree(&own, tri, threads);
        Wide wide_ = bvh_wide(&own, &tree, threads);
        out = finish_asked(mem, &wide_, tri->at, vn, reach, threads);
        mem_close(&own);
        return out;
    }
    Told *kept[SLOTS];
    size_t n = 0;
    U64s of = {0};
    if (h) {
        pthread_mutex_lock(&h->lock);
        for (size_t i = 0; i < h->n; i++) { Told *t = &SPOT(h->told, SPOT(h->order, i)); if (t->reach != bits(reach)) continue; t->readers++; SPOT(kept, n) = t; n++; }
        pthread_mutex_unlock(&h->lock);
    }
    found = again(&own, tri, vn, reach, kept, n, threads, &of);
    if (h) {
        pthread_mutex_lock(&h->lock);
        for (size_t i = 0; i < n; i++) { Told *t = SPOT(kept, i); t->readers--; let_go(t); }
        pthread_mutex_unlock(&h->lock);
        if (of.n <= KEPT) keep_told(&own, h, bits(reach), &of, &found, threads);
    }
    SIZED(mem, out, found.n);
    copy(out.p, found.p, found.n * sizeof *found.p);
    mem_close(&own);
    return out;
}
