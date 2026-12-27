#include "base/sort.h"
#include "render/in.h"
#include "render/light.h"

/// How many branches a place looks at.
enum { LOOKS = 14 };

Ids3 ids3_new(Mem *m, size_t most) {
    size_t room = 16;
    while (room < most * 2) room *= 2;
    Ids3 t = {0};
    SIZED(m, t.table, room);
    FILL(t.table, ((Seen3){.id = UINT32_MAX}));
    return t;
}
uint32_t ids3_of(Ids3 *t, const int64_t k[3]) {
    uint64_t h = 0;
    for (int i = 0; i < 3; i++) { h = (h ^ (uint64_t)k[i]) * 0x9e3779b97f4a7c15u; h ^= h >> 29; }
    size_t mask = t->table.n - 1, i = h & mask;
    for (;; i = (i + 1) & mask) {
        Seen3 *s = &AT(t->table, i);
        if (s->id == UINT32_MAX) {
            if (2 * t->n >= t->table.n) give_up("more things than were said");
            *s = (Seen3){{k[0], k[1], k[2]}, (uint32_t)t->n++}; return s->id;
        }
        if (s->k[0] == k[0] && s->k[1] == k[1] && s->k[2] == k[2]) return s->id;
    }
}

float lamp_worth(const LampNode *a, V3 p, const V3 *n) {
    V3 to = sub(a->mid, p);
    if (n && dot(to, *n) < -a->reach) return 0.f;
    // A quarter of it is seen from any side, more or less.
    return a->power * .25f / mostf(dot(to, to) + a->reach * a->reach * .25f, 1e-12f);
}

static uint32_t root(Ids *up, uint32_t x) { while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); } return x; }
/// A number to the nearest whole one within 32 bits, as the Rust's `round() as i32`.
static int64_t nearest32(float x) { x = roundf(x); return x >= 2147483648.f ? INT32_MAX : x <= -2147483648.f ? INT32_MIN : x == x ? (int64_t)x : 0; }

LampAts lamp_flames(Mem *m, Lits lit) {
    Ids3 at = ids3_new(m, lit.n * 3);
    Ids up = {0}, of = {0}, which = {0};
    for (size_t i = 0; i < lit.n; i++) {
        uint32_t c[3];
        for (int j = 0; j < 3; j++) {
            V3 p = AT(lit, i).corners.p[j];
            int64_t k[3] = {nearest32(p.c[0] * 2e4f), nearest32(p.c[1] * 2e4f), nearest32(p.c[2] * 2e4f)};
            c[j] = ids3_of(&at, k);
            if (c[j] == up.n) PUSH(m, up, c[j]);
        }
        for (int j = 1; j < 3; j++) { uint32_t a = root(&up, c[0]), b = root(&up, c[j]); AT(up, a > b ? a : b) = a < b ? a : b; }
        PUSH(m, of, c[0]);
    }
    // Each flame by the least number of its points, which is its root.
    typedef struct { V3 lo, hi; float area; } Ball;
    LIST(Ball, Balls);
    Balls all = {0};
    SIZED(m, which, up.n); FILL(which, UINT32_MAX);
    SIZED(m, all, up.n);
    for (size_t i = 0; i < up.n; i++) AT(all, i) = (Ball){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), 0.f};
    for (size_t i = 0; i < lit.n; i++) {
        uint32_t r = root(&up, AT(of, i));
        Ball *b = &AT(all, r);
        AT(which, r) = r;
        for (int j = 0; j < 3; j++) { b->lo = lower(b->lo, AT(lit, i).corners.p[j]); b->hi = upper(b->hi, AT(lit, i).corners.p[j]); }
        b->area += AT(lit, i).area;
    }
    LampAts out = {0};
    for (size_t i = 0; i < all.n; i++) {
        Ball b = AT(all, i);
        if (AT(which, i) == UINT32_MAX || !(b.area > 0.f)) continue;
        V3 d = sub(b.hi, b.lo);
        PUSH(m, out, (LampAt){mul(add(b.lo, b.hi), .5f), mostf(mostf(mostf(0.f, d.c[0]), d.c[1]), d.c[2]) * .53f, b.area / 4.f});
    }
    return out;
}

/// The longest of three, the last of those alike, by `total_cmp`.
static int longest(V3 d) { int k = 0; for (int i = 1; i < 3; i++) if (rank(d.c[i]) >= rank(d.c[k])) k = i; return k; }
/// In the order of a signed rank, and of like ones by a number of their own.
static uint64_t key_of(float x, uint32_t own) { return (uint64_t)((uint32_t)rank(x) ^ 0x80000000u) << 32 | own; }

static uint32_t grow(Mem *m, LampNodes *all, uint32_t *ids, uint64_t *spare, size_t n) {
    if (n == 1) return ids[0];
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < n; i++) { lo = lower(lo, AT(*all, ids[i]).mid); hi = upper(hi, AT(*all, ids[i]).mid); }
    int k = longest(sub(hi, lo));
    for (size_t i = 0; i < n; i++) spare[i] = key_of(AT(*all, ids[i]).mid.c[k], ids[i]);
    sort_numbers(spare, n);
    for (size_t i = 0; i < n; i++) ids[i] = (uint32_t)spare[i];
    uint32_t a = grow(m, all, ids, spare, n / 2), b = grow(m, all, ids + n / 2, spare, n - n / 2);
    LampNode x = AT(*all, a), y = AT(*all, b), o = {.kids = {a, b}, .up = LAMP_NONE};
    o.power = x.power + y.power;
    o.mid = o.power > 0.f ? mul(add(mul(x.mid, x.power), mul(y.mid, y.power)), 1.f / o.power) : x.mid;
    V3 dx = sub(x.mid, o.mid), dy = sub(y.mid, o.mid);
    o.reach = mostf(mostf(0.f, sqrtf(dot(dx, dx)) + x.reach), sqrtf(dot(dy, dy)) + y.reach);
    uint32_t i = (uint32_t)all->n;
    AT(*all, a).up = i; AT(*all, b).up = i;
    PUSH(m, *all, o);
    return i;
}

LampTree lamp_tree(Mem *m, LampAts lamps) {
    LampTree t = {0};
    LIST(uint64_t, Keys);
    Ids ids = {0}; Keys spare = {0};
    for (size_t i = 0; i < lamps.n; i++) { LampAt l = AT(lamps, i); PUSH(m, t.all, (LampNode){l.mid, l.reach, l.power, {LAMP_NONE, LAMP_NONE}, LAMP_NONE}); PUSH(m, ids, (uint32_t)i); }
    if (lamps.n < 2) return t;
    SIZED(m, spare, lamps.n);
    t.root = grow(m, &t.all, ids.p, spare.p, lamps.n);
    return t;
}

/// What a place looks at when there are too many lamps for it: the branches that count most there are opened first. `worth` is filled
/// beside them.
void lamp_cut(const LampTree *t, V3 p, const V3 *n, float *worth, size_t room, Odds *o) {
    size_t most = room < LOOKS ? room : LOOKS;
    for (int i = 0; i < LIGHT_MOST; i++) o->cut[i] = LAMP_NONE;
    o->cut[0] = t->root; o->cuts = 1;
    worth[0] = lamp_worth(&AT(t->all, t->root), p, n);
    while (o->cuts < most) {
        float best = 0.f;
        uint32_t i = LAMP_NONE;
        for (uint32_t k = 0; k < o->cuts; k++) {
            const LampNode *a = &AT(t->all, o->cut[k]);
            if (a->kids[0] == LAMP_NONE || worth[k] <= best) continue;
            V3 to = sub(a->mid, p);
            // Small for how far off it is: as good as one lamp.
            if (a->reach * a->reach > .05f * dot(to, to)) { best = worth[k]; i = k; }
        }
        if (i == LAMP_NONE) break;
        const uint32_t *kids = AT(t->all, o->cut[i]).kids;
        o->cut[i] = kids[0]; worth[i] = lamp_worth(&AT(t->all, kids[0]), p, n);
        o->cut[o->cuts] = kids[1]; worth[o->cuts] = lamp_worth(&AT(t->all, kids[1]), p, n);
        o->cuts++;
    }
}

/// How often the way down a branch goes to its first side.
static float first(const LampTree *t, uint32_t i, V3 p, const V3 *n) {
    const uint32_t *k = AT(t->all, i).kids;
    float a = lamp_worth(&AT(t->all, k[0]), p, n), b = lamp_worth(&AT(t->all, k[1]), p, n);
    return a > 0.f && b > 0.f ? withinf(a / (a + b), .05f, .95f) : a + b > 0.f ? a / (a + b) : .5f;
}
/// Down a branch to one lamp by a number of 0 to 1, and how likely that one was.
uint32_t lamp_down(const LampTree *t, uint32_t i, V3 p, const V3 *n, float u, float *by) {
    *by = 1.f;
    while (AT(t->all, i).kids[0] != LAMP_NONE) {
        float k = first(t, i, p, n);
        const uint32_t *kids = AT(t->all, i).kids;
        if (u < k) { i = kids[0]; *by = *by * k; u = u / k; } else { i = kids[1]; *by = *by * (1.f - k); u = leastf((u - k) / mostf(1.f - k, 1e-9f), .999999f); }
    }
    return i;
}
/// Which of what a place looked at a lamp is under, and how likely it was from there.
bool lamp_up(const LampTree *t, uint32_t lamp, const Odds *cut, V3 p, const V3 *n, size_t *k, float *by) {
    *by = 1.f;
    for (uint32_t i = lamp;;) {
        for (size_t c = 0; c < cut->cuts; c++) if (cut->cut[c] == i) { *k = c; return true; }
        uint32_t up = AT(t->all, i).up;
        if (up == LAMP_NONE) return false;
        float f = first(t, up, p, n);
        *by *= AT(t->all, up).kids[0] == i ? f : 1.f - f;
        i = up;
    }
}

static V3 middle(const Lit *t) { const V3 *c = t->corners.p; V3 o; for (int k = 0; k < 3; k++) o.c[k] = (c[0].c[k] + c[1].c[k] + c[2].c[k]) / 3.f; return o; }
/// How much emptier than a lamp the ball round it is, and along which way it is longest.
typedef struct { Lits ts; float loose; int k; } Heap;
static Heap heap_of(Lits ts) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    float area = 0.f;
    for (size_t i = 0; i < ts.n; i++) { const Lit *t = &AT(ts, i); area += t->area; for (int c = 0; c < 3; c++) { lo = lower(lo, t->corners.p[c]); hi = upper(hi, t->corners.p[c]); } }
    V3 d = sub(hi, lo);
    return (Heap){ts, ts.n < 2 ? 0.f : dot(d, d) * .25f * .15f - area, longest(d)};
}
LitLists lamp_apart(Mem *m, Lits tris, size_t most) {
    LIST(Heap, Heaps);
    Heaps out = {0};
    Keyeds keys = {0}, spare = {0};
    PUSH(m, out, heap_of(tris));
    while (out.n < most) {
        size_t i = SIZE_MAX;
        for (size_t j = 0; j < out.n; j++) if (AT(out, j).loose > 0.f && (i == SIZE_MAX || rank(AT(out, j).loose) > rank(AT(out, i).loose))) i = j;
        if (i == SIZE_MAX) break;
        Lits ts = AT(out, i).ts, sorted = {0};
        int k = AT(out, i).k;
        // Two of one number only come of a list that has a triangle twice; they stay in the order they had, as in the Rust.
        SIZED(m, keys, ts.n);
        for (size_t j = 0; j < ts.n; j++) AT(keys, j) = (Keyed){key_of(middle(&AT(ts, j)).c[k], AT(ts, j).tri), (uint32_t)j};
        sort_keyed(m, &keys, &spare, 1);
        SIZED(m, sorted, ts.n);
        for (size_t j = 0; j < ts.n; j++) AT(sorted, j) = AT(ts, AT(keys, j).v);
#define MID(j) middle(&AT(sorted, j)).c[k]
        float all = MID(ts.n - 1) - MID(0), gap = 0.f;
        size_t cut = ts.n / 2;
        // Where nothing is between them; else in the middle.
        for (size_t j = 0; j + 1 < ts.n; j++) { float g = MID(j + 1) - MID(j); if (!j || rank(g) > rank(gap)) { gap = g; cut = j + 1; } }
        if (!(gap > all * .12f)) cut = ts.n / 2;
        Lits a = {sorted.p, cut, cut}, b = {sorted.p + cut, ts.n - cut, ts.n - cut};
        AT(out, i) = heap_of(a);
        PUSH(m, out, heap_of(b));
    }
    LitLists o = {0};
    for (size_t j = 0; j < out.n; j++) PUSH(m, o, AT(out, j).ts);
    return o;
}
