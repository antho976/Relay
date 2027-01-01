// See fleece.h. First the locks: places over the skin, none too near the next, and from each a line that lies, hangs, waves or turns in rings. Then the hairs:
// each has its own root, goes with the nearest lock, and keeps so much of its own place in it as the numbers leave it.
#include "groom/fleece.h"
#include "groom/in.h"
#include "mesh/bvh.h"
#include "tex/noise.h"

enum { FEW = 10, USUAL = 14, ENDS = 12, MOST_K = 44, MOST_LOCKS = 160000, TRIES = 5 };
/// ring: how much it turns in rings rather than waves; apart: metres to the next lock; thick: how far from its line its hairs lie once they are together.
/// ends: into how much finer ones it splits towards its tip, 0 not at all to 1.
typedef struct { V3 at, up, root, tip; float long_, apart, ring, clump, curl, thick, ends; uint32_t id; } Lock;
LIST(Lock, Locks);
typedef struct { V3 at, ground; float high; } Row;               // high: how far it is out of what lies under it, and ground the way out there
LIST(Row, Rows);
typedef struct { double u; float a, b; } From;                    // where on all of the skin a lock stands, as spot_at takes it
LIST(From, Froms);
typedef struct {
    const GroomOwn *o; const GroomFleeceWith *with;
    const Bvh *skin; const V3s *face; const Reals *sum; const Tris *tris;
    const Floats *much; float strips;
    size_t k; float usual, wide_, thickest;             // thickest: the most `density` anywhere
    Locks locks; Froms from; Rows rows; GroomNear near;
    GroomHairs *out;
} Work;

/// About as far from 0 as 1.
static float bell(uint32_t seed, uint32_t i, uint32_t k) { return 2.f * chance(seed, i, k); }
static V3 spun(V3 v, V3 a, float by) { const float c = cosf(by), s = sinf(by); return add(add(mul(v, c), mul(cross(a, v), s)), mul(a, dot(a, v) * (1.f - c))); }

// ---- places on the skin
typedef struct { Tri t; float on[3]; V3 at, up; } Spot;
/// The place a share `u` of all that grows lies before.
static Spot spot_at(const Work *w, double u, float a, float b) {
    const Reals *sum = w->sum;
    const double want = u * AT(*sum, sum->n - 1);
    size_t lo = 0, hi = sum->n - 1;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (AT(*sum, mid) > want) hi = mid; else lo = mid + 1; }
    Spot s = {.t = AT(*w->tris, lo)};
    if (a + b > 1.f) { a = 1.f - a; b = 1.f - b; }
    s.on[0] = 1.f - a - b; s.on[1] = a; s.on[2] = b;
    s.at = groom_own_way(&w->o->at, &s.t, s.on);
    s.up = AT(*w->face, lo);
    return s;
}
static float ground_at(const Work *w, V3 p, V3 was, V3 *up) {
    Near n;
    if (!bvh_nearest(w->skin, p, FLT_MAX, &n)) { *up = was; return FLT_MAX; }
    const V3 face = AT(*w->face, n.tri), off = sub(p, n.at);
    const float d = len(off);
    const bool out = dot(off, face) >= 0.f;
    *up = d > 0.002f && out ? mul(off, 1.f / d) : face;
    return out ? d : -d;
}
float groom_strips_for(float usual, float long_) { return withinf(usual / mostf(long_, 1e-4f), 0.8f, 5.f) * mix(1.f, 2.2f, ease((long_ - 0.03f) / 0.05f)); }
/// How long hair is at a place. Between a bare point and one with hair it is as long as at that, where a coat runs out by number: it would be dust on the skin there.
static float long_at(const GroomOwn *o, const Spot *s) {
    const float is = groom_own_at(&o->length, &s->t, s->on, 0.f);
    float some = 0.f;
    for (int k = 0; k < 3; k++) if (AT(o->length, s->t.v[k]) > 0.f) some += s->on[k];
    return o->fade.n && some > 0.f ? is / some : is;
}
/// How many strips there may be on a m2 where hair is so long: all of them by how close it stands, as crop.c shares them out.
static float strips_at(const Work *w, const Spot *s, float long_) { return w->strips * groom_own_at(w->much, &s->t, s->on, 0.f) * groom_strips_for(w->usual, long_); }
static float apart_at(const Work *w, const Spot *s, float long_) {
    const float own = w->o->lock.n ? groom_own_at(&w->o->lock, &s->t, s->on, 0.f) : 0.f;
    const float usual = withinf(0.0009f + 0.12f * long_, 0.0006f, 0.02f);
    // Hair is drawn into a lock from no further than it reaches: of hair shorter than its lock is wide all roots lean to the middle, and each lock is a star with skin round it.
    // Where none grows the width stays as said: bare skin is no place for a crowd of little locks, which the others would be spread thinner for.
    const float is = !(own > 0.f) ? usual : long_ > 0.f ? withinf(own, 3e-4f, mostf(long_ * mix(0.25f, 0.5f, ease((long_ - 0.015f) / 0.045f)), usual)) : mostf(own, 3e-4f);
    // Where nobody said how wide, those there are strips enough for stay locks, and the hair of the others lies side by side as soft hair does.
    if (!(own > 0.f)) return is;
    // Of a long lock its strips are to be seen side by side, or its hairs go with those of the next one and bend as neither does.
    return mostf(is, sqrtf(1.8f / mostf(strips_at(w, s, long_), 1e-9f)) * ease((long_ - 0.045f) / 0.03f));
}

/// Long hair flows, and breaks here and there: what lies by a hand's breadth goes one way and the next a little another.
static float drift(V3 p, float wide_, uint32_t seed) { return noise_smooth(mul(p, 1.f / wide_), seed, (Wrap){{0, 0, 0}}); }
/// Long hair falls into broad locks and slim ones: of one width they are the slats of a blind.
static float size_of(const Work *w, uint32_t id, float long_, V3 at) {
    const float broad = ease((long_ - 0.025f) / 0.04f), is = mix(0.5f, 1.35f, sq(luck_of(id, 0, 30)));
    if (w->with->head) return mix(1.f, is, broad);
    // So do the small ones of a short coat, and here they are all larger than there, or it is a pine cone.
    return mix(mix(0.6f, 1.9f, sq(luck_of(id, 0, 30))) * (1.f + 0.5f * drift(at, mostf(2.5f * long_, 0.012f), 84)), is, broad);
}

// ---- a lock's line
static void lock_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomOwn *o = w->o;
    const size_t k = w->k;
    for (size_t i = from; i < to; i++) {
        Lock *l = &AT(w->locks, i);
        const uint32_t id = l->id;
        const From *is = &AT(w->from, i);
        const Spot s = spot_at(w, is->u, is->a, is->b);
        const float usual = mostf(long_at(o, &s), 2e-4f), curl = groom_own_at(&o->curl, &s.t, s.on, 0.f), ring = ease((curl - 0.45f) / 0.30f), some = leastf(curl / 0.45f, 1.f) * (1.f - ring);
        const float clump = groom_own_at(&o->clump, &s.t, s.on, w->with->head ? 0.25f : 0.5f), soft = 1.f - groom_own_at(&o->stiff, &s.t, s.on, 0.5f), long_ = usual * leastf(expf(bell(id, 0, 1) * (0.12f + 0.14f * ring)), 1.3f);
        const float wave = o->wave.n ? groom_own_at(&o->wave, &s.t, s.on, 0.03f) : usual / 1.25f, waves = withinf(long_ / wave, 0.f, (float)(k - 4) / 8.f);
        const V3 up = s.up;
        l->long_ = long_; l->ring = ring; l->curl = curl;
        // One lock is drawn together more than the next, or a short coat is all points in rows.
        l->clump = leastf(clump * mix(mix(0.25f, 1.05f, luck_of(id, 0, 18)), 1.f, mostf(ring, ease((clump - 0.6f) / 0.35f))), 1.f);
        l->ends = (1.f - ring) * ease((usual - 0.025f) / 0.04f);
        l->clump = withinf(l->clump * (1.f + (w->with->head ? 0.7f * l->ends : mix(0.6f, 0.7f, l->ends)) * drift(l->at, 0.04f, 82)), 0.f, 1.f);
        l->thick = 0.26f * l->apart * mix(0.6f, 1.4f, luck_of(id, 0, 2));
        l->root = o->root.n ? groom_own_way(&o->root, &s.t, s.on) : o->tip.n ? mul(groom_own_way(&o->tip, &s.t, s.on), 0.6f) : mul(w->with->color, 0.6f);
        l->tip = o->tip.n ? groom_own_way(&o->tip, &s.t, s.on) : o->root.n ? groom_own_way(&o->root, &s.t, s.on) : w->with->color;
        V3 way = o->lie.n ? groom_own_way(&o->lie, &s.t, s.on) : v3(0.f, 0.f, 0.f);
        if (len(way) < 0.05f) way = add(v3(0.f, 0.f, -1.f), mul(up, 0.45f));    // what no way was said for falls, a little off the skin
        way = unit(way);
        V3 along = flat_on(way, up);
        if (len(along) < 1e-3f) along = flat_on(fabsf(up.c[2]) < 0.8f ? v3(0.f, 0.f, -1.f) : v3(0.f, -1.f, 0.f), up);
        along = unit(along);
        along = unit(add(along, mul(cross(up, along), bell(id, 0, 3) * (0.12f + 0.05f * clump + 0.55f * curl + 0.10f * l->ends) + 0.32f * l->ends * drift(l->at, 0.055f, 81))));
        const V3 side = cross(up, along);
        // Rings begin by going out, or they would turn in the skin.
        float lift = asinf(withinf(dot(way, up), 0.06f, 1.f));
        lift = withinf(mix(lift, mostf(lift, 0.70f), ring) * (1.f + 0.20f * bell(id, 0, 4)), 0.04f, 1.55f);
        // What it turns about: mostly the way out or the way across, so that a ring lies open or stands on edge; many rings one after another turn about the way it goes.
        const float coil = ease((waves - 1.8f) / 1.2f) * ring, hand = luck_of(id, 0, 5) < 0.5f ? -1.f : 1.f;
        V3 axis = add(add(mul(side, 0.75f + 0.35f * bell(id, 0, 6)), mul(up, hand * 1.15f * luck_of(id, 0, 7))), mul(along, 0.3f * bell(id, 0, 8)));
        axis = unit(axis);
        const float turns = TAU_ * waves * mix(0.70f, 1.35f, luck_of(id, 0, 9)), pitch = 0.15f * bell(id, 0, 10), pick = luck_of(id, 0, 11);
        const float hook = TAU_ * some * (pick < 0.42f ? 0.06f : pick < 0.76f ? 0.24f : 0.65f) * mix(0.6f, 1.25f, luck_of(id, 0, 12)) * (luck_of(id, 0, 13) < 0.5f ? -1.f : 1.f);
        const float sways = (some + 0.16f * l->ends * (1.f - some)) * mix(0.35f, 1.f, luck_of(id, 0, 14)) * 0.8f, phase = TAU_ * luck_of(id, 0, 15), odd = TAU_ * luck_of(id, 0, 16), odder = mix(3.f, 9.f, luck_of(id, 0, 17)), dx = 1.f / (float)(k - 1), step = long_ * dx;
        const float out = sinf(lift), flat = cosf(lift);
        V3 p = l->at, t = add(mul(along, flat), mul(up, out)), ground = up;
        Row *r = SPAN(w->rows, i * k, k);
        r[0] = (Row){p, up, 0.f};
        float bent = 0.f, least_high = 0.f;
        for (size_t j = 1; j < k; j++) {
            const float x = ((float)j - 0.5f) * dx;
            // Soft hair bends over as it goes and comes to lie; long hair hangs by its weight.
            const float rises = out * mix(1.f, 1.f - 1.05f * ease(1.15f * x), soft), hangs = soft * ease(long_ / 0.12f) * x * 1.3f;
            V3 on = flat_on(along, ground);
            on = len(on) > 1e-4f ? unit(on) : along;
            V3 d = add(add(mul(on, mostf(flat, 0.35f * soft * x)), mul(ground, rises)), v3(0.f, 0.f, -hangs));
            d = len(d) > 1e-4f ? unit(d) : up;
            const V3 across = unit(cross(ground, d));
            bent += hook * ease((x - 0.38f) / 0.42f) * 2.05f * dx;
            V3 q = add(spun(d, axis, bent), mul(across, sways * cosf(phase + TAU_ * x * waves)));
            if (ring > 0.f) {
                const float much = turns * 1.18f * ease((x - 0.10f) / 0.22f) * (1.f + 0.35f * x) * dx * (1.f + 0.70f * sinf(odd + odder * x));
                if (x > 0.13f) t = sub(t, mul(axis, dot(t, axis) * 0.34f));
                t = unit(spun(t, axis, much));
                V3 own = add(t, mul(axis, pitch));
                if (coil > 0.f) {
                    const V3 high = cross(d, across);
                    const float a = phase + hand * TAU_ * waves * x, far = 1.5f * ease(x / 0.15f);
                    own = lerp(unit(own), unit(add(d, add(mul(across, far * cosf(a)), mul(high, far * sinf(a))))), coil);
                }
                q = lerp(unit(q), unit(own), ring);
            }
            q = len(q) > 1e-4f ? unit(q) : d;
            p = add(p, mul(q, step));
            // Never into the skin, and each hair on those under it: the longer the higher.
            least_high = mostf(least_high, leastf(mostf(0.05f * long_ * sqrtf(x), 0.34f * long_ * x * out * ring), 0.004f + 0.004f * ring));
            float high = ground_at(w, p, ground, &ground);
            if (high < least_high) { const float by = leastf(least_high - high, 1.4f * step); p = add(p, mul(ground, by)); high += by; }
            r[j] = (Row){p, ground, leastf(high, 1e3f)};
        }
    }
}
/// Places for the locks, by darts: one that would lie nearer to another than it may is no place.
static void locks(Mem *own, Work *w, double area) {
    // How far apart they are in the mean says how many there may be.
    double many = 0., said = 0., got = 0., some = 0.;
    enum { LOOK = 4096 };
    for (uint32_t i = 0; i < LOOK; i++) {
        const Spot s = spot_at(w, ((double)i + 0.5) / (double)LOOK, luck_of(w->with->seed, i, 301), luck_of(w->with->seed, i, 302));
        const float long_ = long_at(w->o, &s), is = apart_at(w, &s, long_), own_ = w->o->lock.n ? groom_own_at(&w->o->lock, &s.t, s.on, 0.f) : 0.f;
        many += 1. / (double)sq(is);
        if (long_ > 0.075f && own_ > 0.f) { said += (double)own_; got += (double)is; some += 1.; }
    }
    many = many / (double)LOOK * area;
    if (some > 0.05 * (double)LOOK && got > 1.5 * said) { w->out->said = (float)(said / some); w->out->got = (float)(got / some); }
    const float wider = (float)sqrt(most(1., many / (double)MOST_LOCKS));
    const size_t tries = (size_t)within(many * (double)TRIES, 400., (double)MOST_LOCKS * (double)TRIES);
    const float cell = (float)sqrt(area / most(least(many, MOST_LOCKS), 1.));
    w->near = near_new(cell);
    // Not one triangle after another: far from each other first, then between.
    size_t stride = (size_t)((double)tries * 0.6180339887) | 1;
    while (tries % stride == 0 || (stride % 3 == 0 && tries % 3 == 0) || (stride % 5 == 0 && tries % 5 == 0) || (stride % 7 == 0 && tries % 7 == 0)) stride += 2;
    for (size_t n = 0, i = 0; n < tries; n++, i = (i + stride) % tries) {
        const uint32_t id = (uint32_t)i;
        const float a = luck_of(w->with->seed, id, 304), b = luck_of(w->with->seed, id, 305);
        const double u = ((double)i + (double)luck_of(w->with->seed, id, 303)) / (double)tries;
        const Spot s = spot_at(w, u, a, b);
        const float long_ = long_at(w->o, &s), apart = apart_at(w, &s, long_) * wider * size_of(w, id * 2654435761u ^ w->with->seed, long_, s.at);
        if (!(long_ > 0.f) || groom_near_any(&w->near, s.at, 0.86f * apart)) continue;
        groom_near_put(own, &w->near, s.at, (uint32_t)w->locks.n);
        PUSH(own, w->locks, ((Lock){.at = s.at, .up = s.up, .apart = apart, .id = id * 2654435761u ^ w->with->seed}));
        PUSH(own, w->from, ((From){u, a, b}));
    }
}

// ---- the hairs
/// How close hair stands: short hair closer than long, or the skin is seen through it where it is shortest.
static float stands_at(const GroomOwn *o, size_t v, float usual) {
    const float long_ = AT(o->length, v);
    return long_ > 0.f ? leastf(o->density.n ? AT(o->density, v) : 1.f, 100.f) * withinf(sqrtf(usual / long_), 0.5f, 2.5f) : 0.f;
}
typedef struct { const Work *w; V3 up; } Facing;
static bool faces(const void *of, uint32_t i, uint32_t with) { (void)with; const Facing *f = of; return dot(AT(f->w->locks, i).up, f->up) > 0.2f; }
static V3 ball_of(uint32_t seed, uint32_t i, uint32_t k) { return unit(v3(chance(seed, i, k), chance(seed, i, k + 1), chance(seed, i, k + 2))); }
static void hair_some(void *of, size_t from, size_t to) {
    Work *w = of;
    const GroomOwn *o = w->o;
    const uint32_t seed = w->with->seed + 17;
    const size_t k = w->k, all = w->out->wide.n;
    const float vary = w->with->vary;
    for (size_t i = from; i < to; i++) {
        const uint32_t id = (uint32_t)i;
        const Spot s = spot_at(w, ((double)i + (double)luck_of(seed, id, 1)) / (double)all, luck_of(seed, id, 2), luck_of(seed, id, 3));
        GroomFound one[1];
        const Facing f = {w, s.up};
        if (!groom_near_few(&w->near, s.at, 1, faces, &f, 0, one) && !groom_near_few(&w->near, s.at, 1, NULL, NULL, 0, one)) one[0].i = 0;
        const Lock *l = &AT(w->locks, one[0].i);
        const Row *r = SPAN(w->rows, (size_t)one[0].i * k, k);
        const float ring = l->ring, long_ = mostf(long_at(o, &s), 1e-4f);
        // Some are short wool under the rest, some go their own way.
        const bool under = luck_of(seed, id, 4) < (o->under.n ? groom_own_at(&o->under, &s.t, s.on, 0.f) : 0.10f + 0.18f * ring + 0.22f * l->ends), stray = luck_of(seed, id, 5) < groom_own_at(&o->fly, &s.t, s.on, 0.07f);
        float share_ = expf(0.12f * bell(seed, id, 6)) * withinf(long_ / l->long_, 0.35f, 1.f);
        if (under) share_ *= mix(0.30f, 0.65f, luck_of(seed, id, 7));
        // A short coat is of stiff thick hairs and of fine ones between them that stop short of those. In long hair that is not seen, and a strip of thick ones is a paddle.
        const float two = w->with->head || o->wide.n || under ? 0.f : (1.f - ring) * (1.f - ease((long_ - 0.02f) / 0.015f));
        const bool guard = luck_of(seed, id, 31) < 0.2f;
        share_ *= mix(1.f, guard ? 1.1f : mix(0.7f, 1.f, luck_of(seed, id, 32)), two);
        // Where hair begins it is fine and short, and grows to the rest hair by hair.
        const float fade = 1.f - groom_own_at(&o->fade, &s.t, s.on, 1.f), thin = w->with->head ? mostf(fade, 1.f - leastf(groom_own_at(&o->density, &s.t, s.on, 1.f) / w->thickest, 1.f)) : fade;
        share_ *= 1.f - 0.6f * thin * luck_of(seed, id, 24);
        share_ = withinf(share_, 0.12f, 1.f);
        const float close = (1.f - fade) * (under ? 0.3f * l->clump : (l->clump + (1.f - l->clump) * 0.55f * ring) * (stray ? 0.75f : 1.f)), soon = mix(0.55f, 0.26f, ring);
        const float far = mix(long_, leastf(long_, 0.03f + 0.35f * mostf(long_ - 0.03f, 0.f)), l->ends) * mix(0.034f, 0.016f, ring) * (under ? 3.f : stray ? 3.2f : 1.f), sink = leastf(0.0003f, 0.03f * long_);
        const V3 off = sub(s.at, l->at), ball = mul(ball_of(seed, id, 10), l->thick * powf(luck_of(seed, id, 13), 0.4f)), own = v3(bell(seed, id, 14), bell(seed, id, 15), bell(seed, id, 16)), swing = v3(bell(seed, id, 17), bell(seed, id, 18), bell(seed, id, 19));
        const float phase = TAU_ * luck_of(seed, id, 20);
        // Which of its lock's ends it goes with: that on its side of it. Each has a length and a way of its own.
        V3 to = v3(0.f, 0.f, 0.f);
        float tone = 0.f;
        if (l->ends > 0.f) {
            float best = -FLT_MAX;
            uint32_t end = 0;
            // Each some 7 mm of the lock, as hair parts.
            const uint32_t ends = (uint32_t)between(place((double)(sq(l->apart / 0.007f))), 4, ENDS);
            for (uint32_t e = 0; e < ends; e++) { const V3 is = ball_of(l->id, e, 40); const float x = dot(is, off) / mostf(l->apart, 1e-6f) + 0.5f * luck_of(l->id, e, 44) + 0.25f * luck_of(seed, id, 26); if (x > best) { best = x; to = is; end = e; } }
            to = mul(to, l->ends * l->thick * mix(1.f, 3.2f, luck_of(l->id, end, 45)) + 0.035f * l->ends * long_ * luck_of(l->id, end, 46));
            // What is at the side of a lock ends sooner, and some hairs wherever they are: so it runs out to a point and not to a row.
            share_ = withinf(share_ * mix(1.f, mix(0.68f, 1.12f, luck_of(l->id, end, 47)) * (1.f - 0.30f * leastf(sq(dot(off, off) > 0.f ? len(off) / mostf(l->apart, 1e-6f) : 0.f) * 1.8f, 1.f)) * (1.f - 0.45f * powf(luck_of(seed, id, 27), 1.4f)), l->ends), 0.12f, 1.f);
            tone = 0.25f * l->ends * bell(l->id, end, 48);
        }
        // Wool lies every way: where the locks over it part, it is what hides the skin.
        const V3 astray = under ? mul(flat_on(own, s.up), 0.26f * l->ends * leastf(long_, 0.09f) * share_) : v3(0.f, 0.f, 0.f);
        V3 *at = SPAN(w->out->at, i * k, k);
        for (size_t j = 0; j < k; j++) {
            const float t = (float)j / (float)(k - 1), x = t * share_ * (float)(k - 1);
            const size_t a = least_of(place((double)x), k - 2);
            const float part = x - (float)a;
            const V3 p0 = r[a ? a - 1 : 0].at, p1 = r[a].at, p2 = r[a + 1].at, p3 = r[least_of(a + 2, k - 1)].at;
            V3 mid;
            for (int c = 0; c < 3; c++) mid.c[c] = p1.c[c] + 0.5f * part * (p2.c[c] - p0.c[c] + part * (2.f * p0.c[c] - 5.f * p1.c[c] + 4.f * p2.c[c] - p3.c[c] + part * (3.f * (p1.c[c] - p2.c[c]) + p3.c[c] - p0.c[c])));
            const float in = close * ease(t / soon), wild = far * (powf(t, 1.4f)), sways = 0.35f * far * powf(t, 0.7f) * (sinf(phase + 7.f * t) - sinf(phase));
            V3 q = add(add(mid, mul(off, 1.f - in)), add(mul(ball, in * (1.f - 0.86f * ease((t - 0.45f) / 0.55f))), add(mul(own, wild), mul(swing, sways))));
            q = add(q, mul(to, in * ease((t - 0.25f) / 0.75f)));
            q = add(q, mul(astray, t * (1.6f - t)));
            const V3 out = unit(lerp(r[a].ground, r[a + 1].ground, part));
            const float high = mix(r[a].high, r[a + 1].high, part) + dot(sub(q, mid), out), clear = leastf(1.2e-4f + 0.2f * t * long_, 0.0014f);
            if (!j) q = sub(s.at, mul(s.up, sink));
            else if (high < clear) q = add(q, mul(out, clear - high));
            at[j] = q;
        }
        // Its colour is its own and its lock's.
        V3 root = o->root.n ? groom_own_way(&o->root, &s.t, s.on) : l->root, tip = o->tip.n ? groom_own_way(&o->tip, &s.t, s.on) : l->tip;
        const float light = expf(vary * (0.52f * bell(seed, id, 21) + (0.32f + 0.40f * ring - 0.14f * l->ends) * bell(l->id, 0, 22) + tone + 0.7f * l->ends * drift(l->at, 0.05f, 83)));
        root = mul(lerp(l->root, root, 0.55f), light);
        tip = mul(lerp(l->tip, tip, 0.55f), light);
        if (under) { tip = mul(lerp(root, tip, 1.f - 0.3f * l->ends), 1.f - 0.1f * l->ends); root = mul(root, 1.f - 0.1f * l->ends); }
        if (o->other.n && luck_of(seed, id, 25) * (under ? 1.f + 1.5f * l->ends : 1.f) < groom_own_at(&o->often, &s.t, s.on, 0.3f)) root = tip = mul(groom_own_way(&o->other, &s.t, s.on), expf(0.5f * vary * bell(seed, id, 21)));
        // By itself on the skin one is seen from its root on, and there it is the finest and palest of its coat.
        root = lerp(root, tip, 0.9f * fade);
        for (int c = 0; c < 3; c++) { root.c[c] = withinf(root.c[c], 0.f, 1.f); tip.c[c] = withinf(tip.c[c], 0.f, 1.f); }
        AT(w->out->root, i) = root;
        AT(w->out->tip, i) = tip;
        AT(w->out->up, i) = s.up;
        AT(w->out->lock, i) = l->ends > 0.4f && !under ? one[0].i : UINT32_MAX;
        AT(w->out->ask, i) = under ? 1.f + 1.2f * l->ends : 1.f;
        if (w->out->fade.n) AT(w->out->fade, i) = 1.f - fade;
        AT(w->out->wide, i) = groom_own_at(&o->wide, &s.t, s.on, w->wide_) * withinf(expf(0.18f * bell(seed, id, 23)), 0.6f, 1.6f) * (under ? 0.8f : 1.f) * (1.f - 0.45f * thin) * mix(1.f, guard ? 1.7f : 0.8f, two);
    }
}

/// Whether skin is seen between its hairs. Side by side they would hide it so many times over; as they lie by chance, and in rings one on the other, less.
static void seen_through(const Work *w, const Floats *much, double grows, size_t many, double area) {
    const GroomOwn *o = w->o;
    double bare = 0., sum = 0., worst = 1e9;
    // Strips of long hair, four to one and more, have others drawn between these until they are shut (`beside` in crop.c): there nothing is seen through.
    const float least_ = w->with->tris && !w->with->real && !w->with->head ? 1.1e-4f : 0.f;      // a pixel of a strip's picture: no hair on it is thinner
    float rings = 0.f;
    for (size_t v = 0; v < o->curl.n; v++) rings = mostf(rings, AT(o->curl, v));
    const bool filled_ = w->with->tris && !w->with->real && !w->with->head && rings < 0.45f && (double)many * 9. > 4. * (double)w->with->tris;
    for (size_t i = 0; i < o->tris.n; i++) {
        const Tri t = AT(o->tris, i);
        const float on[3] = {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, long_ = groom_own_at(&o->length, &t, on, 0.f), said = groom_own_at(&o->density, &t, on, 1.f);
        // Where a maker lets it run out in length or number the skin is to be seen.
        if (!(long_ > 0.002f) || said < 0.95f || (long_ < 0.025f && long_ < 0.75f * w->usual) || (filled_ && long_ > 0.05f)) continue;
        const float ring = ease((groom_own_at(&o->curl, &t, on, 0.f) - 0.45f) / 0.30f);
        const double hides = (double)many * (double)groom_own_at(much, &t, on, 0.f) / grows * (double)(long_ * mostf(groom_own_at(&o->wide, &t, on, w->wide_), least_) * mix(0.75f, 0.33f, ring));
        if (hides > 0.45) continue;                              // from there on it is a thin coat and no bare skin
        const Tri3 x = {{AT(o->at, t.v[0]), AT(o->at, t.v[1]), AT(o->at, t.v[2])}};
        bare += (double)len(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))) / 2.;
        sum += hides * (double)len(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))) / 2.;
        if (hides < worst) { worst = hides; w->out->where = mul(add(x.p[0], add(x.p[1], x.p[2])), 1.f / 3.f); }
    }
    w->out->bare = (float)(bare / area);
    if (bare > 0.) w->out->wants = place((double)many * 0.9 / most(sum / bare, 0.05));
}
GroomHairs groom_fleece(Mem *m, const GroomOwn *o, const GroomFleeceWith *with) {
    GroomHairs out = {.n = USUAL};
    Mem own;
    mem_open(&own);
    double area = 0., long_ = 0., grows = 0.;
    Reals sum = {0};
    V3s face = {0};
    Tri3s tris = {0};
    Floats much = {0};
    for (size_t i = 0; i < o->tris.n; i++) {
        const Tri t = AT(o->tris, i);
        const Tri3 x = {{AT(o->at, t.v[0]), AT(o->at, t.v[1]), AT(o->at, t.v[2])}};
        const V3 n = cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]));
        const double a = (double)len(n) / 2.;
        float l = 0.f;
        for (int k = 0; k < 3; k++) l += AT(o->length, t.v[k]) / 3.f;
        PUSH(&own, tris, x);
        PUSH(&own, face, unit(n));
        if (l > 0.f) { area += a; long_ += a * (double)l; }
    }
    const float usual = (float)(long_ / most(area, 1e-12));
    for (size_t v = 0; v < o->at.n; v++) PUSH(&own, much, with->head ? AT(o->length, v) > 0.f ? o->density.n ? AT(o->density, v) : 1.f : 0.f : stands_at(o, v, usual));
    for (size_t i = 0; i < o->tris.n; i++) {
        const Tri t = AT(o->tris, i);
        const double a = (double)len(cross(sub(AT(tris, i).p[1], AT(tris, i).p[0]), sub(AT(tris, i).p[2], AT(tris, i).p[0]))) / 2.;
        grows += a * (double)(AT(much, t.v[0]) + AT(much, t.v[1]) + AT(much, t.v[2])) / 3.;
        PUSH(&own, sum, grows);
    }
    if (!(grows > 0.) || !(area > 0.)) { mem_close(&own); return out; }
    const size_t many = with->strands ? with->strands : with->head ? between(place(grows * 2e6), 50, 1000000) : between(place(area * 8e6), 20000, 600000);
    // Enough points for its rings, wherever it has most of them.
    float turns = 0.f;
    bool bends = false;
    for (size_t v = 0; v < o->curl.n; v++) if (AT(o->curl, v) > 0.02f && AT(o->length, v) > 0.f) { bends = true; turns = mostf(turns, o->wave.n ? 1.2f * AT(o->length, v) / AT(o->wave, v) : 1.5f); }
    const Bvh skin = bvh_on(&own, tris, with->threads);
    Work w = {.o = o, .with = with, .skin = &skin, .face = &face, .sum = &sum, .tris = &o->tris, .usual = usual, .out = &out};
    w.k = out.n = bends ? between(place((double)(turns * 8.f)) + 5, USUAL, MOST_K) : FEW;
    // As thick as a guard hair is; where there are too few to cover the skin, as thick as does.
    w.wide_ = withinf((float)(4.5 * area / ((double)many * (double)usual)), 0.07e-3f, 0.05f * usual);
    if (with->head) w.wide_ = 0.075e-3f;
    for (size_t i = 0; i < o->density.n; i++) w.thickest = mostf(w.thickest, AT(o->density, i));
    w.thickest = w.thickest > 0.f ? w.thickest : 1.f;
    double asks = 0.;
    for (size_t i = 0; i < o->tris.n; i++) { double x = 0.; for (int k = 0; k < 3; k++) { const float l_ = AT(o->length, AT(o->tris, i).v[k]); if (l_ > 0.f) x += (double)(AT(much, AT(o->tris, i).v[k]) * groom_strips_for(usual, l_)) / 3.; } asks += x * (double)len(cross(sub(AT(tris, i).p[1], AT(tris, i).p[0]), sub(AT(tris, i).p[2], AT(tris, i).p[0]))) / 2.; }
    w.much = &much;
    w.strips = with->tris ? (float)((double)with->tris / 9. / most(asks, 1e-12)) : 1e12f;
    locks(&own, &w, area);
    // Hairs as thick as it takes hide it by themselves.
    if (!with->head && (o->wide.n || 4.5 * area / ((double)many * (double)usual) > 0.05 * (double)usual)) seen_through(&w, &much, grows, many, area);
    if (w.locks.n) {
        SIZED(&own, w.rows, w.locks.n * w.k);
        share(w.locks.n, 64, with->threads, lock_some, &w);
        SIZED(m, out.at, many * w.k);
        SIZED(m, out.root, many);
        SIZED(m, out.tip, many);
        SIZED(m, out.up, many);
        SIZED(m, out.wide, many);
        SIZED(m, out.lock, many);
        SIZED(m, out.ask, many);
        if (o->fade.n) SIZED(m, out.fade, many);
        share(many, 512, with->threads, hair_some, &w);
    }
    mem_close(&own);
    return out;
}
