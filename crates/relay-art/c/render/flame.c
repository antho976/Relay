#include "base/sort.h"
#include "render/flame.h"
#include "render/sample.h"

typedef struct { size_t i; V3 glow; } Some;
LIST(Some, Somes);
typedef struct { V3 lo; float wide; const size_t *n; } Box;
static V3 at(const Box *b, size_t i) {
    size_t q[3] = {i % b->n[0], i / b->n[0] % b->n[1], i / (b->n[0] * b->n[1])};
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = b->lo.c[k] + (float)q[k] * b->wide;
    return o;
}
/// By where they are along `k`, then by which they are: no two are alike, so any sort gives the one order.
static void sorted(Mem *mem, const Box *b, Some *p, size_t n, int k) {
    Keyeds a = {0}, spare = {0};
    Somes was = {0};
    SIZED(mem, a, n);
    SIZED(mem, was, n);
    for (size_t i = 0; i < n; i++) {
        AT(was, i) = p[i];
        AT(a, i) = (Keyed){(uint64_t)((uint32_t)rank(at(b, p[i].i).c[k]) ^ 0x80000000u) << 32 | (uint32_t)p[i].i, (uint32_t)i};
    }
    sort_keyed(mem, &a, &spare, 1);
    for (size_t i = 0; i < n; i++) p[i] = AT(was, AT(a, i).v);
}

Flame *flame_new(Mem *mem, V3 lo, float wide_, const size_t n[3], V3s burns) {
    if (burns.n != n[0] * n[1] * n[2] || burns.n > UINT32_MAX) give_up("a fire that is no box of places");
    Box box = {lo, wide_, n};
    double all = 0.;
    for (size_t i = 0; i < burns.n; i++) all += (double)lum(AT(burns, i));
    // What hardly burns is left out: no path would aim there once in all its samples.
    float least_ = (float)(all / (double)(burns.n ? burns.n : 1) * 1e-4);
    Mem own;
    mem_open(&own);
    Somes some = {0};
    for (size_t i = 0; i < burns.n; i++) if (lum(AT(burns, i)) > least_) PUSH(&own, some, (Some){i, AT(burns, i)});
    if (!some.n) { mem_close(&own); return NULL; }
    // Halved where it is longest, so that each half gives as much, three times over.
    size_t cuts[2 * FLAME_PARTS + 3] = {0, some.n}, many = 2;
    while (many <= FLAME_PARTS) {
        size_t next[2 * FLAME_PARTS + 3] = {0}, more = 1;
        for (size_t c = 0; c + 1 < many; c++) {
            size_t from = SPOT(cuts, c), len_ = SPOT(cuts, c + 1) - from;
            Some *part = SPAN(some, from, len_);
            // Never more parts than can be aimed for: a fire that burns mostly in one place, which cannot be halved, came to 9 and more.
            if (len_ > 1 && more + (many - 1 - c) <= FLAME_PARTS) {
                V3 a = v3(FLT_MAX, FLT_MAX, FLT_MAX), b = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
                for (size_t i = 0; i < len_; i++) { V3 q = at(&box, part[i].i); a = lower(a, q); b = upper(b, q); }
                int k = 0;
                for (int j = 1; j < 3; j++) if (rank(b.c[j] - a.c[j]) >= rank(b.c[k] - a.c[k])) k = j;
                sorted(&own, &box, part, len_, k);
                double half = 0., sum = 0.;
                for (size_t i = 0; i < len_; i++) half += (double)lum(part[i].glow);
                half /= 2.;
                size_t i = 0;
                for (; i < len_; i++) { sum += (double)lum(part[i].glow); if (sum >= half) break; }
                if (i == len_) i = 0;
                SPOT(next, more) = from + (i + 1 < len_ - 1 ? i + 1 : len_ - 1);
                more++;
            }
            SPOT(next, more) = SPOT(cuts, c + 1);
            more++;
        }
        if (more == many) break;
        memcpy(cuts, next, sizeof cuts);
        many = more;
    }
    float room = wide_ * wide_ * wide_;
    void *p = NULL;
    size_t cap = 0;
    Flame *f = p = mem_grow(mem, p, &cap, 1, sizeof *f);
    *f = (Flame){.lo = lo, .wide = wide_, .n = {n[0], n[1], n[2]}};
    SIZED(mem, f->odds, burns.n);
    FILL(f->odds, ((FlameOdds){0.f, 0}));
    SIZED(mem, f->places, some.n);
    for (size_t k = 0; k + 1 < many; k++) {
        size_t from = SPOT(cuts, k), to = SPOT(cuts, k + 1);
        double gives = 0., mid[3], r2 = 0., sum = 0.;
        for (size_t i = from; i < to; i++) gives += (double)lum(AT(some, i).glow);
        V3 m;
        for (int a = 0; a < 3; a++) {
            mid[a] = 0.;
            for (size_t i = from; i < to; i++) mid[a] += (double)(at(&box, AT(some, i).i).c[a] + wide_ / 2.f) * (double)lum(AT(some, i).glow);
            m.c[a] = (float)(mid[a] / gives);
        }
        float h = wide_ / 2.f;
        for (size_t i = from; i < to; i++) { V3 d = sub(add(at(&box, AT(some, i).i), v3(h, h, h)), m); r2 += (double)dot(d, d) * (double)lum(AT(some, i).glow); }
        r2 /= gives;
        for (size_t i = from; i < to; i++) {
            Some s = AT(some, i);
            sum += (double)lum(s.glow);
            AT(f->odds, s.i) = (FlameOdds){(float)((double)lum(s.glow) / gives) / room, (uint8_t)k};
            AT(f->places, i) = (FlamePlace){at(&box, s.i), s.glow, (float)(sum / gives)};
        }
        SPOT(f->part, k) = (FlamePart){m, (float)r2 + wide_ * wide_ * 0.25f, (float)gives * room, from, to};
        f->parts = k + 1;
    }
    float deep = 0.f;
    for (size_t k = 0; k < f->parts; k++) deep += sqrtf(f->part[k].r2);
    f->deep = deep / (float)f->parts * 2.f;
    V3 glow = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < f->places.n; i++) glow = add(glow, AT(f->places, i).glow);
    f->glow = mul(glow, room);
    mem_close(&own);
    return f;
}
size_t flame_bytes(const Flame *f) { return f->odds.n * 8 + f->places.n * sizeof(FlamePlace); }

float flame_worth(const Flame *f, V3 p, const V3 *n) {
    float all = 0.f;
    for (size_t k = 0; k < f->parts; k++) {
        const FlamePart *q = &f->part[k];
        V3 to = sub(q->at, p);
        float d2 = dot(to, to), faces = n ? withinf((dot(to, *n) + 2.f * sqrtf(q->r2)) / sqrtf(d2 + q->r2), 0.f, 1.f) : 1.f;
        all += q->gives / (d2 + q->r2) * faces;
    }
    return all;
}
FlamePicks flame_picks(const Flame *f, V3 p) {
    FlamePicks o = {{0}};
    for (size_t k = 0; k < f->parts && k < FLAME_PARTS; k++) { V3 to = sub(f->part[k].at, p); o.c[k] = f->part[k].gives / (dot(to, to) + f->part[k].r2); }
    float all = 0.f;
    for (int k = 0; k < FLAME_PARTS; k++) all += o.c[k];
    all = mostf(all, 1e-30f);
    for (int k = 0; k < FLAME_PARTS; k++) o.c[k] /= all;
    return o;
}
float flame_chance(const Flame *f, const FlamePicks *picks, V3 q) {
    size_t i[3];
    for (int k = 0; k < 3; k++) {
        float x = (q.c[k] - f->lo.c[k]) / f->wide;
        if (!(x >= 0.f && x < (float)f->n[k])) return 0.f;
        i[k] = (size_t)x;
    }
    FlameOdds o = AT(f->odds, i[0] + f->n[0] * (i[1] + f->n[1] * i[2]));
    return SPOT(picks->c, o.part) * o.odds;
}
float flame_counts(const Flame *f, float far) { return f->soft > 0.f ? far * far / (far * far + f->soft) : 1.f; }
bool flame_aim(const Flame *f, V3 p, const float u[2], Aim *out) {
    FlamePicks picks = flame_picks(f, p);
    float x = u[0];
    size_t k = 0;
    while (k + 1 < f->parts && x >= SPOT(picks.c, k)) x -= picks.c[k++];
    const FlamePart *part = &SPOT(f->part, k);
    // The part, the place in it and one way across that from the first number, by what is left of it each time.
    x = withinf(x / mostf(SPOT(picks.c, k), 1e-30f), 0.f, 0.999999f);
    const FlamePlace *some = SPAN(f->places, part->from, part->to - part->from);
    size_t n = part->to - part->from, lo = 0, hi = n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (some[mid].sum <= x) lo = mid + 1; else hi = mid; }
    size_t i = lo < n - 1 ? lo : n - 1;
    float low = i ? some[i - 1].sum : 0.f, a = withinf((x - low) / mostf(some[i].sum - low, 1e-12f), 0.f, 1.f), y = u[1] * 256.f;
    V3 q = add(some[i].lo, mul(v3(a, y - truncf(y), (floorf(y) + 0.5f) / 256.f), f->wide)), to = sub(q, p);
    float far = len(to), odds = lum(some[i].glow) / mostf(part->gives, 1e-30f);
    if (!(far > 1e-9f)) return false;
    *out = (Aim){mul(to, 1.f / far), far, mul(some[i].glow, flame_counts(f, far)), picks.c[k] * odds * far * far, false, f->deep};
    return true;
}

Ids flame_words(Mem *mem, const Flame *f) {
    Ids o = {0};
    size_t odds = 12 + 8 * f->parts, places = odds + 2 * f->odds.n, all = places + 7 * f->places.n, at = 0;
    if (all > UINT32_MAX) give_up("a fire of more numbers than the card counts");
    SIZED(mem, o, all);
#define N(x) (AT(o, at) = (uint32_t)(x), at++)
#define F(x) do { float f_ = (x); uint32_t u_; memcpy(&u_, &f_, 4); N(u_); } while (0)
    for (int k = 0; k < 3; k++) F(f->lo.c[k]);
    F(f->wide);
    for (int k = 0; k < 3; k++) N(f->n[k]);
    F(f->deep); N(f->parts); N(odds); N(places); F(f->soft);
    for (size_t i = 0; i < f->parts; i++) {
        const FlamePart *p = &f->part[i];
        for (int k = 0; k < 3; k++) F(p->at.c[k]);
        F(p->r2); F(p->gives); N(p->from); N(p->to); N(0);
    }
    for (size_t i = 0; i < f->odds.n; i++) { F(f->odds.p[i].odds); N(f->odds.p[i].part); }
    for (size_t i = 0; i < f->places.n; i++) {
        const FlamePlace *p = &f->places.p[i];
        for (int k = 0; k < 3; k++) F(p->lo.c[k]);
        for (int k = 0; k < 3; k++) F(p->glow.c[k]);
        F(p->sum);
    }
#undef F
#undef N
    return o;
}
