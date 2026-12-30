#include "paint/shore.h"
#include "base/sort.h"

/// A number within bounds, the lower one if it is none.
static float sound(double x, float low, float high) { return x > (double)low ? x < (double)high ? (float)x : high : low; }
static bool known_place(V3 p) { return isfinite(p.c[0]) && isfinite(p.c[1]) && isfinite(p.c[2]); }
// ---- the line itself
typedef struct { const ShorePic *pic; Ids first; Shores *out; } Lining;
static uint32_t piece_at(const ShorePic *s, size_t i) { return s->faces[i] == NONE ? NONE : s->pieces ? s->pieces[s->faces[i]] : 0; }
/// Whether it crosses between two pixels of one piece, and where.
static bool crosses(const ShorePic *s, size_t i, size_t j, bool round, Shore *o) {
    const float a = s->v.p[i], b = s->v.p[j];
    if ((a > .5f) == (b > .5f) || isnan(a) || isnan(b) || piece_at(s, i) != piece_at(s, j)) return false;
    if (!o) return true;
    const float t = withinf((.5f - a) / (b - a), 0.f, 1.f);
    V3 p = s->p.p[i], q = s->p.p[j];
    if (round) for (int k = 0; k < 2; k++) q.c[k] += p.c[k] - q.c[k] > s->tile / 2.f ? s->tile : q.c[k] - p.c[k] > s->tile / 2.f ? -s->tile : 0.f;
    const V3 way = unit(sub(q, p));
    *o = (Shore){lerp(p, q, t), unit(add(s->n.p[i], s->n.p[j])), a > b ? way : mul(way, -1.f)};
    return true;
}
static size_t line_row(const ShorePic *s, size_t y, Shore *to) {
    const size_t side = s->side;
    size_t n = 0;
    Shore one;
    for (size_t x = 0; x < side; x++) {
        const size_t i = y * side + x;
        if (s->faces[i] == NONE || isnan(s->v.p[i])) continue;
        if ((x + 1 < side || s->tiled) && crosses(s, i, x + 1 < side ? i + 1 : i + 1 - side, x + 1 == side, to ? &one : NULL)) { if (to) to[n] = one; n++; }
        if ((y + 1 < side || s->tiled) && crosses(s, i, y + 1 < side ? i + side : x, y + 1 == side, to ? &one : NULL)) { if (to) to[n] = one; n++; }
    }
    return n;
}
static void line_count(void *of, size_t from, size_t to) { Lining *w = of; for (size_t y = from; y < to; y++) AT(w->first, y + 1) = (uint32_t)line_row(w->pic, y, NULL); }
static void line_put(void *of, size_t from, size_t to) {
    Lining *w = of;
    for (size_t y = from; y < to; y++) { const size_t a = AT(w->first, y), n = AT(w->first, y + 1) - a; if (n) line_row(w->pic, y, SPAN(*w->out, a, n)); }
}
Shores shore_line(Mem *m, const ShorePic *s) {
    const size_t all = s->side * s->side;
    if (s->v.n != all || s->p.n != all || s->n.n != all) give_up("a line on a picture that is not as large as it says");
    Mem own;
    mem_open(&own);
    Shores out = {0};
    Lining w = {.pic = s, .out = &out};
    SIZED(&own, w.first, s->side + 1);
    w.first.p[0] = 0;
    share(s->side, 16, s->threads, line_count, &w);
    for (size_t y = 0; y < s->side; y++) w.first.p[y + 1] += w.first.p[y];
    SIZED(m, out, w.first.p[s->side]);
    share(s->side, 16, s->threads, line_put, &w);
    mem_close(&own);
    return out;
}

// ---- how far it is: a tree of boxes over its places, eight in each, put in the order of a curve that fills the room
enum { LEAF = 8, FOUR = 4, DEEP = 16 };
typedef struct { V3 p, e, n; } Mooring;                                                    // from `p`, `e` long
LIST(Mooring, Moorings);
typedef struct { Moorings at; Box3s boxes; size_t first[DEEP + 1], floors; } Harbour;        // `first`: of each floor's boxes, the leaves' floor first
static uint64_t spread3(uint64_t x) {
    x &= 0x1fffff;
    x = (x | x << 32) & 0x1f00000000ffffull; x = (x | x << 16) & 0x1f0000ff0000ffull; x = (x | x << 8) & 0x100f00f00f00f00full;
    x = (x | x << 4) & 0x10c30c30c30c30c3ull; return (x | x << 2) & 0x1249249249249249ull;
}
/// The line from crossing to crossing, not only the places where it crosses: seen from between two of those it is no farther off than from beside one, and an
/// edge that runs aslant has no beads.
static void quay_row(Mem *m, const ShorePic *s, size_t y, Moorings *to) {
    const size_t side = s->side, y1 = y + 1 < side ? y + 1 : 0;
    if (!y1 && !s->tiled) return;
    for (size_t x = 0; x < side; x++) {
        const size_t x1 = x + 1 < side ? x + 1 : 0;
        if (!x1 && !s->tiled) continue;
        // Round the four pixels: the first of a side and the next, and whether that goes over the rim of a sheet.
        const size_t at[4][2] = {{y * side + x, y * side + x1}, {y * side + x1, y1 * side + x1}, {y1 * side + x, y1 * side + x1}, {y * side + x, y1 * side + x}};
        const bool over[4] = {!x1, !y1, !x1, !y1};
        const float a = s->v.p[at[0][0]], b = s->v.p[at[0][1]], c = s->v.p[at[2][0]], d = s->v.p[at[2][1]];
        const int more_ = (a > .5f) + (b > .5f) + (c > .5f) + (d > .5f);
        if (!more_ || (more_ == 4 && !isnan(a + b + c + d))) continue;
        Shore got[4];
        size_t n = 0;
        for (int k = 0; k < 4; k++) if (crosses(s, at[k][0], at[k][1], over[k], &got[n])) n++;
        if (n % 2) { for (size_t k = 0; k < n; k++) PUSH(m, *to, ((Mooring){got[k].p, {{0.f, 0.f, 0.f}}, got[k].n})); continue; }
        for (size_t k = 0; k < n; k += 2) {
            V3 e = sub(got[k + 1].p, got[k].p);
            if (s->tiled) for (int j = 0; j < 2; j++) e.c[j] += e.c[j] > s->tile / 2.f ? -s->tile : e.c[j] < -s->tile / 2.f ? s->tile : 0.f;
            PUSH(m, *to, ((Mooring){got[k].p, e, unit(add(got[k].n, got[k + 1].n))}));
        }
    }
}
static Harbour harbour_of(Mem *m, const ShorePic *s, const Shores *line, float reach) {
    Harbour h = {0};
    Moorings all = {0}, ends = {0};
    if (line->n) for (size_t y = 0; y < s->side; y++) quay_row(m, s, y, &ends);
    for (size_t i = 0; i < ends.n; i++) {
        const Mooring one = ends.p[i];
        PUSH(m, all, one);
        // What repeats has the other side's beside it.
        if (s->tiled) for (int k = 1; k < 9; k++) {
            Mooring o = one;
            const float by[2] = {(float)(k % 3 - (k % 3 == 2 ? 3 : 0)) * s->tile, (float)(k / 3 - (k / 3 == 2 ? 3 : 0)) * s->tile};
            bool near = true;
            for (int j = 0; j < 2; j++) { o.p.c[j] += by[j]; near &= by[j] == 0.f || (by[j] > 0.f ? one.p.c[j] : s->tile - one.p.c[j]) < reach; }
            if (near) PUSH(m, all, o);
        }
    }
    if (!all.n) return h;
    V3 lo = all.p[0].p, hi = lo;
    for (size_t i = 1; i < all.n; i++) { lo = lower(lo, all.p[i].p); hi = upper(hi, all.p[i].p); }
    const V3 d = sub(hi, lo);
    const double by = 2097151. / most((double)mostf(d.c[0], mostf(d.c[1], d.c[2])), 1e-9);
    Keyeds keys = {0}, spare = {0};
    SIZED(m, keys, all.n);
    for (size_t i = 0; i < all.n; i++) {
        uint64_t k = 0;
        for (int c = 0; c < 3; c++) k |= spread3(place((double)(all.p[i].p.c[c] - lo.c[c]) * by)) << c;
        keys.p[i] = (Keyed){k, (uint32_t)i};
    }
    sort_keyed(m, &keys, &spare, s->threads);
    SIZED(m, h.at, all.n);
    for (size_t i = 0; i < all.n; i++) h.at.p[i] = AT(all, keys.p[i].v);
    for (size_t i = 0; i < all.n; i += LEAF) {
        Box3 b = {h.at.p[i].p, h.at.p[i].p};
        for (size_t k = i; k < all.n && k < i + LEAF; k++) { const V3 p = h.at.p[k].p, q = add(p, h.at.p[k].e); b.lo = lower(b.lo, lower(p, q)); b.hi = upper(b.hi, upper(p, q)); }
        PUSH(m, h.boxes, b);
    }
    for (h.floors = 1; h.boxes.n - h.first[h.floors - 1] > 1; h.floors++) {
        const size_t from = h.first[h.floors - 1], end = h.boxes.n;
        if (h.floors == DEEP) give_up("a line of more places than there are pixels");
        h.first[h.floors] = end;
        for (size_t i = from; i < end; i += FOUR) {
            Box3 b = h.boxes.p[i];
            for (size_t k = i; k < end && k < i + FOUR; k++) { b.lo = lower(b.lo, h.boxes.p[k].lo); b.hi = upper(b.hi, h.boxes.p[k].hi); }
            PUSH(m, h.boxes, b);
        }
    }
    h.first[h.floors] = h.boxes.n;
    return h;
}
static float off_box(const Box3 *b, V3 p) {
    float sum = 0.f;
    for (int k = 0; k < 3; k++) { const float d = mostf(mostf(b->lo.c[k] - p.c[k], p.c[k] - b->hi.c[k]), 0.f); sum += d * d; }
    return sum;
}
static inline float off_quay(const Mooring *q, V3 p) {
    const V3 d = sub(p, q->p);
    const float t = withinf(dot(d, q->e) / mostf(dot(q->e, q->e), 1e-20f), 0.f, 1.f);
    const V3 e = sub(d, mul(q->e, t));
    return dot(e, e);
}
/// The square of how far the nearest is, `best` where none is nearer than that.
static float nearest(const Harbour *h, V3 p, V3 n, float best) {
    struct { uint32_t floor, i; float d; } stack[DEEP * FOUR];
    size_t many = 0;
    if (!h->floors) return best;
    SPOT(stack, many).floor = (uint32_t)h->floors - 1; stack[many].i = 0; stack[many++].d = off_box(&AT(h->boxes, h->first[h->floors - 1]), p);
    while (many) {
        many--;
        const uint32_t floor = stack[many].floor, i = stack[many].i;
        if (!(stack[many].d < best)) continue;
        if (!floor) {
            for (size_t k = (size_t)i * LEAF; k < h->at.n && k < (size_t)i * LEAF + LEAF; k++) {
                const Mooring *q = &h->at.p[k];
                const float d = off_quay(q, p);
                if (d < best && dot(n, q->n) > -.2f) best = d;
            }
            continue;
        }
        // The nearest of the four is looked at first: it lies on top.
        const size_t from = h->first[floor - 1], end = h->first[floor], began = many;
        for (size_t k = from + (size_t)i * FOUR; k < end && k < from + (size_t)i * FOUR + FOUR; k++) {
            const float d = off_box(&AT(h->boxes, k), p);
            if (!(d < best)) continue;
            size_t at = many++;
            SPOT(stack, at).d = d;
            while (at > began && stack[at - 1].d < d) { stack[at] = stack[at - 1]; at--; }
            stack[at].floor = floor - 1; stack[at].i = (uint32_t)(k - from); stack[at].d = d;
        }
    }
    return best;
}
typedef struct { const ShorePic *pic; const Harbour *h; bool plain; float reach; Shorts *out; } Marging;
static void margin_rows(void *of, size_t from, size_t to) {
    const Marging *w = of;
    const ShorePic *s = w->pic;
    const float far = w->reach * w->reach;
    for (size_t y = from; y < to; y++) {
        float last = w->reach;
        V3 was = {{0.f, 0.f, 0.f}};
        bool had = false;
        for (size_t x = 0; x < s->side; x++) {
            const size_t i = y * s->side + x;
            AT(*w->out, i) = -32767;
            if (s->faces[i] == NONE || isnan(s->v.p[i])) { had = false; continue; }
            const V3 p = s->p.p[i], n = s->n.p[i];
            float d = far;
            if (w->plain) {
                for (size_t k = 0; k < w->h->at.n; k++) { const Mooring *a = &w->h->at.p[k]; const float q = off_quay(a, p); if (q < d && dot(n, a->n) > -.2f) d = q; }
            } else {
                // From one pixel to the next it changes by no more than the way between them; where it does, what was near faces away here.
                const float guess = had ? (last + len(sub(p, was))) * 1.001f + 1e-6f : w->reach;
                const float try = guess < w->reach ? guess * guess : far;
                d = nearest(w->h, p, n, try);
                if (!(d < try) && try < far) d = nearest(w->h, p, n, far);
            }
            last = sqrtf(leastf(d, far)); was = p; had = true;
            const float share_ = last / w->reach * 32767.f + .5f;
            w->out->p[i] = (int16_t)(s->v.p[i] > .5f ? (int)share_ : -(int)share_);
        }
    }
}
static Shorts margin(Mem *m, const ShorePic *s, const Shores *line, float reach_, bool plain) {
    const float reach = sound((double)reach_, 1e-6f, 1e3f);
    Mem own;
    mem_open(&own);
    Shorts out = {0};
    SIZED(m, out, s->side * s->side);
    const Harbour h = harbour_of(&own, s, line, reach);
    share(s->side, 8, s->threads, margin_rows, &(Marging){s, &h, plain, reach, &out});
    mem_close(&own);
    return out;
}
Shorts shore_margin(Mem *m, const ShorePic *s, const Shores *line, float reach) { return margin(m, s, line, reach, false); }
Shorts shore_margin_plain(Mem *m, const ShorePic *s, const Shores *line, float reach) { return margin(m, s, line, reach, true); }

// ---- what runs down
enum { STEPS = 80, RUNS_MOST = 12000 };
static uint64_t cell_of(V3 p, float by) {
    uint64_t k = 0;
    for (int c = 0; c < 3; c++) k |= (uint64_t)((int64_t)sound((double)floorf(p.c[c] * by), -1048576.f, 1048575.f) + 1048576) << (21 * c);
    return k;
}
static float luck(uint64_t cell, int32_t which, uint32_t seed) { return noise_unit(noise_hash((int32_t)(uint32_t)cell, (int32_t)(uint32_t)(cell >> 32), which, seed)); }
typedef struct { uint64_t cell; uint32_t many; } Bare;
LIST(Bare, Bares);
/// How much bare ground lies round a place, 0 to 1: a chip has little to weep, a large patch much.
static float supply(const Bares *b, uint64_t cell, float full) {
    size_t lo = 0, hi = b->n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (b->p[mid].cell < cell) lo = mid + 1; else hi = mid; }
    return lo < b->n && b->p[lo].cell == cell ? leastf((float)b->p[lo].many / full, 1.f) : 0.f;
}
/// Down: the world's; on a sheet, which lies in x and y, its foot. The nearest of the surface to a place; a sheet is where it is.
static V3 down_of(const Bvh *tree) { return tree ? v3(0.f, 0.f, -1.f) : v3(0.f, -1.f, 0.f); }
static bool ground(const Bvh *tree, V3 p, float far, V3 *at, V3 *n) {
    Near on;
    if (!tree) { *at = v3(p.c[0], p.c[1], 0.f); *n = v3(0.f, 0.f, 1.f); return true; }
    if (!bvh_nearest(tree, p, far, &on)) return false;
    const Tri3 *t = &AT(tree->tris, on.tri);
    *at = on.at;
    *n = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])));
    return true;
}
typedef struct { V3 p; float much, length; uint32_t seed; } Spring;
LIST(Spring, Springs);
typedef struct { const Springs *from; const Bvh *tree; const RunsAsk *ask; float px; RunSeg *segs; Ids many; } Running;
static void run_some(void *of, size_t from, size_t to) {
    const Running *w = of;
    for (size_t i = from; i < to; i++) {
        const Spring *s = &AT(*w->from, i);
        AT(w->many, i) = 0;
        const float step = mostf(s->length / (float)(STEPS - 4), 1.5f * w->px), wide_ = sound(w->ask->wide, 1e-5f, 10.f) * .5f * (.45f + .75f * s->much * luck(s->seed, 3, 1));
        const V3 g = down_of(w->tree);
        V3 p, n, on, next;
        if (!ground(w->tree, s->p, step * 4.f, &p, &n)) continue;
        float gone = 0.f, lean = 0.f, held = 1.f;
        for (uint32_t k = 0; k < STEPS && gone < s->length; k++) {
            const V3 down = sub(g, mul(n, dot(g, n)));
            const float steep = len(down);
            // On the level it stands still, and from what hangs over it drips.
            if (!(steep >= .17f)) break;
            if (dot(g, n) > .35f) held *= .7f;
            lean = lean * .8f + (luck(s->seed, 10 + (int32_t)k, 2) - .5f) * .12f;
            const V3 way = unit(add(mul(down, 1.f / steep), mul(cross(n, down), lean / steep)));
            const V3 q = add(p, mul(way, step));
            if (!ground(w->tree, q, step * 2.f, &on, &next)) break;
            const V3 d = sub(on, p);
            if (!(dot(d, way) >= step * .35f) || !known_place(on) || !known_place(p)) break;
            const float t0 = gone / s->length, t1 = leastf((gone + step) / s->length, 1.f);
#define FADES(x) (held * s->much * powf(1.f - (x), .8f))
#define THINS(x) (wide_ * (1.f - .55f * (x)))
            w->segs[i * STEPS + k] = (RunSeg){p, on, n, THINS(t0), THINS(t1), FADES(t0), FADES(t1), (uint32_t)i};
#undef FADES
#undef THINS
            w->many.p[i] = k + 1;
            p = on;
            n = next;
            gone += step;
        }
    }
}
static float step_most(RunSeg s) { return len(sub(s.b, s.a)); }
RunSegs shore_runs(Mem *m, const ShorePic *s, const RunsAsk *ask, const Shores *line, const Bvh *tree) {
    Mem own;
    mem_open(&own);
    RunSegs out = {0};
    Springs from = {0};
    const float wide_ = sound(ask->wide, 1e-5f, 10.f), length = sound(ask->length, 1e-5f, 1e3f);
    const V3 g = down_of(tree);
    for (size_t i = 0; i < ask->at.n; i++) {
        const On *o = &ask->at.p[i];
        const V3 at = narrow(o->at);
        const Box3 box = tree ? bvh_box(tree) : (Box3){0};
        V3 p, n;
        if (tree && (o->out || o->seen)) { if (!(o->seen ? way_seen : way_leaves)(tree, o->at, o->dir, &p, &n)) continue; }
        else if (!ground(tree, at, len(sub(box.hi, box.lo)) * 2.f + len(sub(at, box.lo)), &p, &n)) continue;
        const uint32_t seed = noise_hash((int32_t)i, 7, 3, ask->seed);
        PUSH(&own, from, ((Spring){p, 1.f, length * (.75f + .25f * noise_unit(seed)), seed}));
    }
    if (line && line->n) {
        // How much is bare, by cubes a few runs wide; every other pixel of every other row speaks for four.
        const float by = 1.f / mostf(wide_ * 4.f, .012f), full = mostf(.35f / (by * by * s->px * s->px * 4.f), 1.f);
        Keyeds keys = {0}, spare = {0};
        for (size_t y = 0; y < s->side; y += 2) for (size_t x = 0; x < s->side; x += 2) { const size_t i = y * s->side + x; if (s->faces[i] != NONE && s->v.p[i] > .5f) PUSH(&own, keys, ((Keyed){cell_of(s->p.p[i], by), 0})); }
        sort_keyed(&own, &keys, &spare, s->threads);
        Bares bare = {0};
        for (size_t i = 0; i < keys.n; i++) { if (!bare.n || bare.p[bare.n - 1].cell != keys.p[i].key) PUSH(&own, bare, ((Bare){keys.p[i].key, 0})); bare.p[bare.n - 1].many++; }
        // One at most in a cube as wide as a run: the lowest place there of an edge that has nothing bare below it.
        const float each = 1.f / (wide_ * 1.4f);
        keys.n = 0;
        for (size_t i = 0; i < line->n; i++) {
            const Shore *e = &line->p[i];
            const V3 down = sub(g, mul(e->n, dot(g, e->n)));
            const float steep = len(down);
            if (steep > .25f && dot(e->to, down) > .35f * steep) PUSH(&own, keys, ((Keyed){cell_of(e->p, each), (uint32_t)i}));
        }
        sort_keyed(&own, &keys, &spare, s->threads);
        for (size_t i = 0, end; i < keys.n; i = end) {
            uint32_t low = keys.p[i].v;
            for (end = i; end < keys.n && keys.p[end].key == keys.p[i].key; end++) if (dot(line->p[keys.p[end].v].p, g) > dot(line->p[low].p, g)) low = keys.p[end].v;
            const uint64_t cell = keys.p[i].key;
            const Shore *e = &line->p[low];
            const float much = supply(&bare, cell_of(sub(e->p, mul(e->to, s->px)), by), full), u = luck(cell, 1, ask->seed), v = luck(cell, 2, ask->seed);
            if (luck(cell, 0, ask->seed) >= (float)ask->share * (.15f + .85f * much)) continue;
            PUSH(&own, from, ((Spring){sub(e->p, mul(e->to, 2.f * s->px)), (.25f + .75f * u) * (.3f + .7f * much), length * (.12f + .88f * v * v) * (.25f + .75f * much), noise_hash((int32_t)low, 5, 9, ask->seed)}));
        }
    }
    if (from.n > RUNS_MOST) {
        // Too many for all: every so many of them, so that none of the surface is left out.
        for (size_t i = 0; i < RUNS_MOST; i++) from.p[i] = from.p[i * from.n / RUNS_MOST];
        from.n = RUNS_MOST;
    }
    if (from.n) {
        RunSegs room = {0};
        SIZED(&own, room, from.n * STEPS);
        Running w = {.from = &from, .tree = tree, .ask = ask, .px = s->px, .segs = room.p};
        SIZED(&own, w.many, from.n);
        share(from.n, 16, s->threads, run_some, &w);
        for (size_t i = 0; i < from.n; i++) for (size_t k = 0; k < w.many.p[i]; k++) {
            const RunSeg one = AT(room, i * STEPS + k);
            if (!s->tiled) { PUSH(m, out, one); continue; }
            // Back onto the sheet, and beside it too where it lies over its rim.
            const float to[2] = {floorf(one.a.c[0] / s->tile) * s->tile, floorf(one.a.c[1] / s->tile) * s->tile}, r = mostf(one.wa, one.wb) + step_most(one);
            for (int j = 0; j < 9; j++) {
                const V3 by = v3((float)(j % 3 - 1) * s->tile - to[0], (float)(j / 3 - 1) * s->tile - to[1], 0.f);
                RunSeg o = one;
                o.a = add(o.a, by); o.b = add(o.b, by);
                if (o.a.c[0] > -r && o.a.c[1] > -r && o.a.c[0] < s->tile + r && o.a.c[1] < s->tile + r) PUSH(m, out, o);
            }
        }
    }
    mem_close(&own);
    return out;
}

typedef struct { const ShorePic *pic; const RunSegs *segs; const Keyeds *in; float by; Shorts *out; } Wetting;
static void wet_rows(void *of, size_t from, size_t to) {
    enum { AT_ONCE = 24 };
    const Wetting *w = of;
    const ShorePic *s = w->pic;
    uint64_t was = UINT64_MAX;
    size_t a = 0, b = 0;
    for (size_t i = from * s->side; i < to * s->side; i++) {
        AT(*w->out, i) = 0;
        if (s->faces[i] == NONE || isnan(s->v.p[i])) continue;
        const V3 p = s->p.p[i], n = s->n.p[i];
        const uint64_t cell = cell_of(p, w->by);
        if (cell != was) {
            size_t lo = 0, hi = w->in->n;
            while (lo < hi) { const size_t mid = (lo + hi) / 2; if (w->in->p[mid].key < cell) lo = mid + 1; else hi = mid; }
            for (a = b = lo; b < w->in->n && w->in->p[b].key == cell;) b++;
            was = cell;
        }
        // The strongest of each run, and those of several over one another.
        struct { uint32_t run; float v; } got[AT_ONCE];
        size_t many = 0;
        for (size_t k = a; k < b; k++) {
            const RunSeg *g = &w->segs->p[w->in->p[k].v];
            const V3 e = sub(g->b, g->a), d = sub(p, g->a);
            const float t = withinf(dot(d, e) / mostf(dot(e, e), 1e-14f), 0.f, 1.f), wide_ = mostf(g->wa + (g->wb - g->wa) * t, s->px * .75f);
            const V3 q = sub(d, mul(e, t));
            const float x = dot(q, q) / (wide_ * wide_);
            if (x >= 1.f || dot(n, g->n) < .2f) continue;
            // A dark thread in its middle, a thin wash to its sides.
            const float core = mostf(1.f - x * 7.f, 0.f), v = (g->sa + (g->sb - g->sa) * t) * (.55f * (1.f - x) * (1.f - x) + .45f * core);
            size_t j = 0;
            while (j < many && got[j].run != g->run) j++;
            if (j == many) { if (many == AT_ONCE) continue; got[many].run = g->run; got[many++].v = 0.f; }
            got[j].v = mostf(got[j].v, v);
        }
        float left = 1.f;
        for (size_t j = 0; j < many; j++) left *= 1.f - leastf(got[j].v, 1.f);
        w->out->p[i] = (int16_t)((1.f - left) * 32767.f);
    }
}
Shorts shore_wet(Mem *m, const ShorePic *s, const RunSegs *runs) {
    Mem own;
    mem_open(&own);
    Shorts out = {0};
    SIZED(m, out, s->side * s->side);
    float large = s->px;
    for (size_t i = 0; i < runs->n; i++) { const RunSeg *g = &runs->p[i]; large = mostf(large, mostf(mostf(g->wa, g->wb) * 2.f, len(sub(g->b, g->a)))); }
    const float by = 1.f / (large * 1.5f);
    Keyeds in = {0}, spare = {0};
    for (size_t i = 0; i < runs->n; i++) {
        const RunSeg *g = &runs->p[i];
        const float r = mostf(mostf(g->wa, g->wb), s->px);
        const V3 lo = lower(g->a, g->b), hi = upper(g->a, g->b);
        for (float z = floorf((lo.c[2] - r) * by); z <= (hi.c[2] + r) * by; z++) for (float y = floorf((lo.c[1] - r) * by); y <= (hi.c[1] + r) * by; y++) for (float x = floorf((lo.c[0] - r) * by); x <= (hi.c[0] + r) * by; x++)
            PUSH(&own, in, ((Keyed){cell_of(v3((x + .5f) / by, (y + .5f) / by, (z + .5f) / by), by), (uint32_t)i}));
    }
    sort_keyed(&own, &in, &spare, s->threads);
    share(s->side, 8, s->threads, wet_rows, &(Wetting){s, runs, &in, by, &out});
    mem_close(&own);
    return out;
}
