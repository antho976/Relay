// See in.h. The ways a part can be changed, where every place goes when it is, and how that is said.
#include "beside/in.h"

static float along(const BesidePiece *p, V3 at) { return withinf(dot(sub(at, p->mid), p->ax[0]) / (2.f * p->half[0]) + 0.5f, 0.f, 1.f); }
static bool slim(const BesidePiece *p) { return p->half[0] > 3.f * mostf(p->half[1], p->half[2]); }
/// One where it is, none at the ones beside it. An end, or where it is widest, takes with it all up to the next such; a place between goes by itself.
static float hat(const BesideRun *r, size_t k, float t) {
    const float at = SPOT(r->knot, k);
#define PLAIN_(i) ((i) == 0 || (i) + 1 == r->knots || SPOT(r->turn, i))
    size_t a = k, b = k;
    if (a) do a--; while (PLAIN_(k) && !PLAIN_(a));
    if (b + 1 < r->knots) do b++; while (PLAIN_(k) && !PLAIN_(b));
#undef PLAIN_
    if (t <= at) return k ? withinf((t - SPOT(r->knot, a)) / mostf(at - r->knot[a], 1e-6f), 0.f, 1.f) : 1.f;
    return b > k ? withinf((SPOT(r->knot, b) - t) / mostf(r->knot[b] - at, 1e-6f), 0.f, 1.f) : 1.f;
}
static V3 middle(const BesidePiece *p, const BesideRun *r, float t) {
    const float s = t * (float)(BESIDE_SLICES - 1);
    const size_t a = place((double)s), b = a + 1 < BESIDE_SLICES ? a + 1 : a;
    const V3 q = lerp(SPOT(r->mid, a), SPOT(r->mid, b), s - (float)a);
    return add(p->mid, add(mul(p->ax[1], q.c[1]), mul(p->ax[2], q.c[2])));
}
/// How far along a bend a place is: `knot` 0 its middle goes most, 1 its high end, 2 its low one.
static float bow(uint8_t how, float t) { return how == 1 ? t * t : how == 2 ? (1.f - t) * (1.f - t) : 4.f * t * (1.f - t); }

V3 differ_goes(const BesideModel *o, const BesideChange *c, const BesideRide *r, uint32_t piece, V3 at, V3 way) {
    const uint8_t rides = AT(r->rides, piece);
    if (rides == 2) return v3(0.f, 0.f, 0.f);
    if (c->kind == SIDE_MOVED) return c->way;
    if (c->kind == SIDE_TURNED) return cross(c->way, sub(at, r->pivot));
    if (c->kind == SIDE_WHOLE) {
        // What is thin that way, a leg, goes along as it is.
        const BesidePiece *p = &AT(o->pieces, piece);
        float half = 0.f;
        for (int k = 0; k < 3; k++) half += fabsf(dot(p->ax[k], c->way)) * p->half[k];
        return mul(c->way, dot(sub(half < 0.15f * o->reach ? p->mid : at, r->pivot), c->way) - (p->rod ? dot(way, c->way) * p->thick : 0.f));
    }
    if (rides == 1) return AT(r->carried, piece);
    const BesidePiece *p = &AT(o->pieces, piece);
    const BesideRun *run = &AT(o->runs, piece);
    const V3 d = sub(at, p->mid);
    V3 to = v3(0.f, 0.f, 0.f);
    switch (c->kind) {
    case SIDE_SIZED: {
        // A rod that is longer or goes out further is as thick as before.
        const V3 q = p->rod && c->axes != 7 ? sub(d, mul(way, p->thick)) : d;
        for (int k = 0; k < 3; k++) if (c->axes >> k & 1) to = add(to, mul(p->ax[k], dot(q, p->ax[k])));
        break;
    }
    case SIDE_THICK: to = mul(way, p->thick); break;
    case SIDE_KNOT: { const float t = along(p, at); const V3 q = sub(at, middle(p, run, t)); to = mul(add(mul(p->ax[1], dot(q, p->ax[1])), mul(p->ax[2], dot(q, p->ax[2]))), hat(run, c->knot, t)); break; }
    case SIDE_SLID: { const float t = along(p, at); to = mul(p->ax[0], 2.f * p->half[0] * (t < c->at ? t / c->at : (1.f - t) / (1.f - c->at))); break; }
    case SIDE_BENT: to = mul(c->way, 2.f * p->half[0] * bow(c->knot, along(p, at))); break;
    case SIDE_MOVED: case SIDE_TURNED: case SIDE_WHOLE: case SIDE_APART: break;
    }
    return to;
}
V3 differ_gone(const BesideModel *o, const BesideChange *c, const BesideRide *r, uint32_t piece, V3 at, V3 way, float by) {
    if (c->kind != SIDE_TURNED || AT(r->rides, piece) == 2) return mul(differ_goes(o, c, r, piece, at, way), by);
    const V3 d = sub(at, r->pivot), up = mul(c->way, dot(d, c->way)), out = sub(d, up);
    return sub(add(up, add(mul(out, cosf(by)), mul(cross(c->way, d), sinf(by)))), d);
}
static uint32_t root(uint32_t *of, uint32_t i) { while (of[i] != i) { of[i] = of[of[i]]; i = of[i]; } return i; }
/// What touches goes together: how many such lots there are that are large enough to count, and of each piece the box of its lot.
static size_t lots_of(Mem *m, const BesideModel *o, Ids *of, V3s *lo, V3s *hi) {
    const size_t n = o->pieces.n;
    Floats area = {0};
    float all = 0.f;
    size_t many = 0;
    SIZED(m, *of, n); SIZED(m, *lo, n); SIZED(m, *hi, n); SIZED(m, area, n);
    for (size_t i = 0; i < n; i++) { of->p[i] = (uint32_t)i; lo->p[i] = v3(FLT_MAX, FLT_MAX, FLT_MAX); hi->p[i] = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX); area.p[i] = 0.f; }
    for (size_t i = 0; i < o->touch.n; i++) { const uint32_t a = root(of->p, AT(o->touch, i).a), b = root(of->p, o->touch.p[i].b); if (a != b) AT(*of, b) = a; }
    for (size_t i = 0; i < n; i++) {
        const BesidePiece *p = &o->pieces.p[i];
        const uint32_t a = root(of->p, (uint32_t)i);
        all += p->area;
        AT(area, a) += p->area;
        for (int k = 0; k < 3; k++) { float half = 0.f; for (int q = 0; q < 3; q++) half += fabsf(p->ax[q].c[k]) * p->half[q]; lo->p[a].c[k] = leastf(lo->p[a].c[k], p->mid.c[k] - half); hi->p[a].c[k] = mostf(hi->p[a].c[k], p->mid.c[k] + half); }
    }
    for (size_t i = 0; i < n; i++) { of->p[i] = root(of->p, (uint32_t)i); many += of->p[i] == i && area.p[i] > 0.08f * all; }
    return many;
}
size_t differ_lots(Mem *m, const BesideModel *o) { Ids lot = {0}; V3s lo = {0}, hi = {0}; return lots_of(m, o, &lot, &lo, &hi); }
Mesh differ_tipped(Mem *m, const BesideModel *o, Mesh k, V3 about, V3 back, float by) {
    Ids lot = {0};
    V3s lo = {0}, hi = {0};
    V2s was = {0}, is = {0};
    const V3s from = k.at;
    lots_of(m, o, &lot, &lo, &hi);
    for (size_t i = 0; i < lot.n; i++) { lo.p[i] = v3(FLT_MAX, FLT_MAX, FLT_MAX); hi.p[i] = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX); }
    for (size_t i = 0; i < from.n; i++) { const uint32_t l = AT(lot, AT(o->piece, i)); lo.p[l] = lower(lo.p[l], from.p[i]); hi.p[l] = upper(hi.p[l], from.p[i]); }
    k.at = (V3s){0};
    SIZED(m, k.at, from.n); SIZED(m, was, lot.n); SIZED(m, is, lot.n);
    for (size_t i = 0; i < lot.n; i++) was.p[i] = is.p[i] = (V2){{1e-6f, 1e-6f}};
    const float c = cosf(by), s = sinf(by);
    const V3 up = cross(back, about);
    for (int turn = 0; turn < 2; turn++) for (size_t i = 0; i < k.at.n; i++) {
        const uint32_t l = AT(lot, AT(o->piece, i));
        const V3 mid = lerp(AT(lo, l), AT(hi, l), 0.5f), p = sub(from.p[i], mid);
        V3 q = add(add(mul(p, c), mul(cross(about, p), s)), mul(about, dot(about, p) * (1.f - c)));
        if (!turn) {
            was.p[l] = (V2){{mostf(was.p[l].c[0], fabsf(dot(p, about))), mostf(was.p[l].c[1], fabsf(dot(p, up)))}};
            is.p[l] = (V2){{mostf(is.p[l].c[0], fabsf(dot(q, about))), mostf(is.p[l].c[1], fabsf(dot(q, up)))}};
            continue;
        }
        q = add(q, add(mul(about, dot(q, about) * (was.p[l].c[0] / is.p[l].c[0] - 1.f)), mul(up, dot(q, up) * (was.p[l].c[1] / is.p[l].c[1] - 1.f))));
        k.at.p[i] = add(mid, q);
    }
    return k;
}
BesideRide differ_ride(Mem *m, const BesideModel *o, const BesideChange *c) {
    const size_t n = o->pieces.n;
    const BesideThing *t = &AT(o->things, c->thing);
    BesideRide r = {.first = AT(t->of, 0)};
    Ids of = {0};
    Floats area = {0}, many = {0};
    SIZED(m, r.rides, n);
    SIZED(m, r.carried, n);
    SIZED(m, of, n);
    SIZED(m, area, n);
    SIZED(m, many, n);
    for (size_t i = 0; i < n; i++) { r.rides.p[i] = 1; r.carried.p[i] = v3(0.f, 0.f, 0.f); of.p[i] = (uint32_t)i; area.p[i] = many.p[i] = 0.f; }
    if (c->kind == SIDE_APART) {
        Ids lot = {0};
        V3s lo = {0}, hi = {0};
        V3 a = v3(FLT_MAX, FLT_MAX, FLT_MAX), b = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        lots_of(m, o, &lot, &lo, &hi);
        for (size_t i = 0; i < n; i++) if (lot.p[i] == i) { a = lower(a, lo.p[i]); b = upper(b, hi.p[i]); }
        r.pivot = lerp(a, b, 0.5f);
        for (size_t i = 0; i < n; i++) { const uint32_t l = lot.p[i]; r.carried.p[i] = mul(c->way, dot(sub(lerp(AT(lo, l), AT(hi, l), 0.5f), r.pivot), c->way)); }
        return r;
    }
    if (c->kind == SIDE_WHOLE) {
        r.pivot = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < n; i++) { r.rides.p[i] = 0; r.pivot = add(r.pivot, mul(o->pieces.p[i].mid, 1.f / (float)n)); }
        return r;
    }
    for (size_t i = 0; i < t->of.n; i++) AT(r.rides, t->of.p[i]) = 0;
    for (size_t i = 0; i < o->touch.n; i++) { const BesideTouch *q = &o->touch.p[i]; if (AT(r.rides, q->a) && AT(r.rides, q->b)) { const uint32_t a = root(of.p, q->a), b = root(of.p, q->b); if (a != b) of.p[b] = a; } }
    uint32_t main_ = UINT32_MAX;
    for (size_t i = 0; i < n; i++) if (r.rides.p[i]) { const uint32_t a = root(of.p, (uint32_t)i); area.p[a] += o->pieces.p[i].area; if (main_ == UINT32_MAX || area.p[a] > area.p[main_]) main_ = a; }
    // Where the thing is held: it turns about that.
    r.pivot = AT(o->pieces, r.first).mid;
    float held = 0.f;
    V3 sum = v3(0.f, 0.f, 0.f);
    V3s by = {0};
    SIZED(m, by, n);
    FILL(by, ((V3){{0.f, 0.f, 0.f}}));
    for (size_t i = 0; i < o->touch.n; i++) {
        const BesideTouch *q = &o->touch.p[i];
        if (!r.rides.p[q->a] == !r.rides.p[q->b]) continue;
        const uint32_t its = r.rides.p[q->a] ? q->b : q->a, other = root(of.p, r.rides.p[q->a] ? q->a : q->b);
        if (other == main_) { sum = add(sum, q->at); held += 1.f; }
        by.p[other] = add(by.p[other], differ_goes(o, c, &r, its, q->at, v3(0.f, 0.f, 0.f)));
        many.p[other] += 1.f;
    }
    if (held > 0.f) r.pivot = mul(sum, 1.f / held);
    const bool whole_ = c->kind == SIDE_MOVED || c->kind == SIDE_TURNED;
    for (size_t i = 0; i < n; i++) {
        if (!r.rides.p[i]) continue;
        const uint32_t a = root(of.p, (uint32_t)i);
        if (whole_ ? a == main_ || !(many.p[a] > 0.f) : !(many.p[a] > 0.f)) r.rides.p[i] = 2;
        else r.carried.p[i] = mul(by.p[a], 1.f / many.p[a]);
    }
    return r;
}

BesideChanges differ_ways(Mem *m, const BesideModel *o, const V3 *back, size_t n) {
    static const V3 WORLD[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
    BesideChanges all = {0};
    size_t main_ = 0, whole_things = 0;
    float most_ = 0.f;
    for (size_t i = 0; i < o->things.n; i++) { const BesideThing *t = &o->things.p[i]; if (t->area > most_) { most_ = t->area; main_ = i; } }
    for (size_t i = 0; i < o->things.n; i++) whole_things += o->things.p[i].of.n > 0;
    // Whether anybody could see something go that way: not when all look along it.
    #define SEEN(d) ({ bool is_ = false; for (size_t q_ = 0; q_ < n; q_++) is_ |= fabsf(dot(back[q_], d)) < 0.94f; is_; })
    #define ADD_(price_, ...) PUSH(m, all, ((BesideChange){.thing = (uint32_t)i, .price = (price_) * by, __VA_ARGS__}))
    for (size_t i = 0; i < o->things.n && all.n < 600; i++) {
        const BesideThing *t = &o->things.p[i];
        const uint32_t first = AT(t->of, 0);
        if (AT(o->soft, first)) continue;
        const BesidePiece *p = &AT(o->pieces, first);
        const BesideRun *r = &AT(o->runs, first);
        // One of several alike by itself is less likely than all of them.
        bool lone = false;
        for (size_t q = 0; q < i; q++) if (o->things.p[q].many) for (size_t k = 0; k < o->things.p[q].of.n; k++) lone |= o->things.p[q].of.p[k] == first;
        const float by = lone ? 1.15f : 1.f;
        const bool it = i == main_ || whole_things == 1, z[3] = {SEEN(p->ax[0]), SEEN(p->ax[1]), SEEN(p->ax[2])};
        if (z[0]) ADD_(1.f, .kind = SIDE_SIZED, .axes = 1);
        if (p->rod) {
            ADD_(1.f, .kind = SIDE_THICK);
            for (int k = 1; k < 3; k++) if (z[k] && p->half[k] > 2.f * p->thick) ADD_(1.f, .kind = SIDE_SIZED, .axes = (uint8_t)(1 << k));
        } else {
            if (p->round) ADD_(1.f, .kind = SIDE_SIZED, .axes = 6);
            else for (int k = 1; k < 3; k++) if (z[k]) ADD_(1.f, .kind = SIDE_SIZED, .axes = (uint8_t)(1 << k));
            if (!p->round && slim(p)) ADD_(1.04f, .kind = SIDE_SIZED, .axes = 6);
        }
        if (!it) ADD_(1.03f, .kind = SIDE_SIZED, .axes = 7);
        if (lone) continue;
        if (!p->rod && r->knots >= 2 && !t->many) for (size_t k = 0; k < r->knots; k++) ADD_(r->knots > 2 ? 1.05f : 1.12f, .kind = SIDE_KNOT, .knot = (uint8_t)k);
        if (z[0] && !t->many) {
            for (size_t k = 1; k + 1 < r->knots; k++) if (SPOT(r->turn, k)) ADD_(1.04f, .kind = SIDE_SLID, .at = SPOT(r->knot, k), .knot = (uint8_t)k);
            if (r->bend > 0.f) ADD_(1.f, .kind = SIDE_SLID, .at = r->bend, .knot = BESIDE_KNOTS);
        }
        if (!it) for (int k = 0; k < 3; k++) if (SEEN(WORLD[k])) ADD_(k == 2 ? 1.02f : 1.1f, .kind = SIDE_MOVED, .way = WORLD[k]);
        if (t->many) continue;
        for (size_t q = 0; q < n && !it; q++) {
            // About the way it is looked at, or the maker's own way nearest to that.
            V3 w = back[q];
            for (int k = 0; k < 3; k++) if (fabsf(dot(w, WORLD[k])) > 0.8f) w = WORLD[k];
            bool was = false;
            for (size_t k = 0; k < all.n; k++) was |= all.p[k].thing == i && all.p[k].kind == SIDE_TURNED && dot(all.p[k].way, w) > 0.95f;
            if (!was) ADD_(1.06f, .kind = SIDE_TURNED, .way = w);
        }
        if (slim(p) || p->bent > 0.08f) for (int k = 1; k < 3; k++) if (z[k]) {
            ADD_(1.08f, .kind = SIDE_BENT, .way = p->ax[k]);
            if (p->low != p->high || !p->low) { if (!p->high) ADD_(1.08f, .kind = SIDE_BENT, .way = p->ax[k], .knot = 1); if (!p->low) ADD_(1.08f, .kind = SIDE_BENT, .way = p->ax[k], .knot = 2); }
        }
    }
    // Everything narrower than it is high: several parts at once, that nobody would change one by one.
    for (int k = 0; k < 2 && o->things.n > 2; k++) { const size_t i = main_; const float by = 1.f; if (SEEN(WORLD[k])) ADD_(1.04f, .kind = SIDE_WHOLE, .way = WORLD[k]); }
    // Four barrels in a row, further from each other than there.
    Ids lot = {0};
    V3s lo = {0}, hi = {0};
    if (o->things.n > 2 && lots_of(m, o, &lot, &lo, &hi) > 2) for (int k = 0; k < 2; k++) {
        const size_t i = main_;
        const float by = 1.f;
        float a = FLT_MAX, b = -FLT_MAX;
        for (size_t q = 0; q < lot.n; q++) if (lot.p[q] == q) { const float x = 0.5f * (lo.p[q].c[k] + hi.p[q].c[k]); a = leastf(a, x); b = mostf(b, x); }
        if (SEEN(WORLD[k]) && b - a > 0.3f * o->reach) ADD_(1.f, .kind = SIDE_APART, .way = WORLD[k], .at = b - a);
    }
    #undef ADD_
    #undef SEEN
    return all;
}

// ---- said
const char *differ_length(Mem *m, float side, float x) {
    const float a = fabsf(x);
    if (side < 3.f) return a < 0.02f ? ask_say(m, "%.1f mm", (double)(a * 1e3f)) : ask_say(m, "%.0f mm", (double)(a * 1e3f));
    if (side < 60.f) return ask_say(m, "%.0f cm", (double)(a * 100.f));
    return ask_say(m, "%.1f m", (double)a);
}
/// Which way on the picture, or up and down: `d` is where it has to go, so it is too far the other way.
static const char *too(V3 d, V3 right) { return fabsf(d.c[2]) > 0.7f * len(d) ? (d.c[2] > 0.f ? "low" : "high") : dot(d, right) > 0.f ? "far left in the photo" : "far right in the photo"; }
void differ_say(Mem *m, const BesideModel *o, const BesideChange *c, float by, const V3 *right, float side, BesideFault *out) {
    const BesideThing *t = &AT(o->things, c->thing);
    const BesidePiece *p = &AT(o->pieces, AT(t->of, 0));
    const BesideRun *r = &AT(o->runs, t->of.p[0]);
    const bool much = by < 0.f, up = fabsf(p->ax[0].c[2]) > 0.8f;
    const char *is = t->many ? "are" : "is", *its = t->many ? "their" : "its", *word = "", *name = t->name;
    // What it has too much of is told as a share of what the photograph has.
    const float over = 1.f / mostf(1.f + by, 0.05f) - 1.f;
    const int pct = (int)whole(round((double)fabsf(over) * 100.));
    float long_ = 0.f;
    static const char *const LONG[2] = {"short", "long"}, *const TALL[2] = {"short", "tall"}, *const WIDE[2] = {"narrow", "wide"}, *const DEEP[2] = {"shallow", "deep"}, *const THICK[2] = {"thin", "thick"}, *const LARGE[2] = {"small", "large"};
#define KEY(w) (out->key = ask_say(m, "%s %s", name, w))
#define TEXT(...) (out->text = ask_say(m, __VA_ARGS__))
#define THERE differ_length(m, side, long_), differ_length(m, side, long_ * (1.f + by))
    const bool whole_ = o->things.n == 1;
    out->by = over;
    switch (c->kind) {
    case SIDE_SIZED: {
        const int k = c->axes == 1 ? 0 : c->axes == 2 ? 1 : c->axes == 4 ? 2 : -1;
        if (c->axes == 7) { long_ = 2.f * mostf(p->half[0], p->half[1]); word = LARGE[much]; KEY("size"); }
        else if (c->axes == 6) { long_ = 2.f * p->half[1]; word = slim(p) ? THICK[much] : WIDE[much]; KEY("width"); }
        else {
            long_ = 2.f * p->half[k];
            const V3 w = p->ax[k];
            const float other = mostf(p->half[(k + 1) % 3], p->half[(k + 2) % 3]);
            if (p->rod && k && !whole_) {
                KEY("reach");
                TEXT("%s %s %d%% too %s: %s across, the photo %s", name, t->many ? "stick out" : "sticks out", pct, much ? "far" : "little", THERE);
                return;
            }
            word = !k && p->half[0] > 1.8f * other ? LONG[much] : p->half[k] < 0.2f * other ? THICK[much] : fabsf(w.c[2]) > 0.7f ? TALL[much] : fabsf(w.c[0]) > 0.7f ? WIDE[much] : fabsf(w.c[1]) > 0.7f ? DEEP[much] : k ? WIDE[much] : LONG[much];
            KEY(k ? k > 1 ? "third" : "second" : "length");
        }
        break;
    }
    case SIDE_THICK: long_ = 2.f * p->thick; word = THICK[much]; KEY("thickness"); break;
    case SIDE_KNOT: {
        const float at = SPOT(r->knot, c->knot);
        const int8_t turn = SPOT(r->turn, c->knot);
        const size_t s = place((double)(at * (float)(BESIDE_SLICES - 1) + 0.5f));
        long_ = 2.f * SPOT(r->out, s);
        const bool end = c->knot == 0 || c->knot + 1u == r->knots;
        const char *where = !turn && !end ? ask_say(m, "%.0f%% %s", (double)(at * 100.f), up ? "up" : "along it") : turn > 0 ? "at its widest" : turn < 0 ? "at its narrowest" : up ? (at < 0.5f ? "at its foot" : "at its top") : ask_say(m, "at its end [%.3g, %.3g, %.3g]", (double)middle(p, r, at).c[0], (double)middle(p, r, at).c[1], (double)middle(p, r, at).c[2]);
        KEY(ask_say(m, "at %zu", s));
        TEXT("%s is %d%% too %s %s%s: %s, the photo %s", name, pct, WIDE[much], where, turn ? ask_say(m, " (%.0f%% %s)", (double)(at * 100.f), up ? "up" : "along") : "", THERE);
        return;
    }
    case SIDE_SLID: {
        const V3 d = mul(p->ax[0], by);
        const char *what = c->knot >= BESIDE_KNOTS ? "its bend begins" : SPOT(r->turn, c->knot) > 0 ? "its widest place is" : "its narrowest place is";
        KEY(c->knot >= BESIDE_KNOTS ? "bend" : "place");
        out->by = -by;
        TEXT("%s: %s %s too %s: at %.0f%% of its length, the photo at %.0f%%", name, what, differ_length(m, side, by * 2.f * p->half[0]), too(d, *right), (double)(c->at * 100.f), (double)((c->at + by) * 100.f));
        return;
    }
    case SIDE_MOVED: KEY(ask_say(m, "place %c", c->way.c[2] > 0.5f ? 'z' : c->way.c[1] > 0.5f ? 'y' : 'x')); out->by = -by / side; TEXT("%s %s %s too %s", name, t->many ? "sit" : "sits", differ_length(m, side, by), too(mul(c->way, by), *right)); return;
    case SIDE_WHOLE: {
        const bool x = c->way.c[0] > 0.5f;
        out->key = x ? "whole x" : "whole y";
        TEXT("all of it is %d%% too %s for its height, along %c", pct, x ? WIDE[much] : DEEP[much], x ? 'x' : 'y');
        return;
    }
    case SIDE_APART:
        out->key = c->way.c[0] > 0.5f ? "apart x" : "apart y";
        TEXT("its things stand %d%% too %s along %c: from the middle of the first to that of the last %s, the photo %s", pct, much ? "far apart" : "close together", c->way.c[0] > 0.5f ? 'x' : 'y', differ_length(m, side, c->at), differ_length(m, side, c->at * (1.f + by)));
        return;
    case SIDE_TURNED: {
        const V3 back = cross(*right, v3(0.f, 0.f, 1.f));
        KEY("turn");
        out->by = by;
        TEXT("%s %s turned %.0f\u00b0 too far %s in the photo", name, is, (double)fabsf(by) * 57.29578, dot(c->way, back) * by < 0.f ? "anticlockwise" : "clockwise");
        return;
    }
    case SIDE_BENT: {
        KEY("bow");
        out->by = by;
        TEXT("%s: %s is %s too %s; bend it", name, c->knot ? ask_say(m, "%s %s", its, c->knot == 1 ? (up ? "top" : "far end") : up ? "foot" : "near end") : ask_say(m, "%s middle", its), differ_length(m, side, by * 2.f * p->half[0]), too(mul(c->way, by), *right));
        return;
    }
    }
    TEXT("%s %s %d%% too %s: %s, the photo %s", name, is, pct, word, THERE);
#undef THERE
#undef TEXT
#undef KEY
}
