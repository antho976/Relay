// src/rig/graft/maw.rs in C: a mouth cut into a body: a lip that rolls in, gums, teeth in rows round it, and a throat that goes down into the
// dark, no deeper and no wider than the body it is in.
#include "graft/work.h"

static const V3 NONE = {{0.f, 0.f, 0.f}};
static float turns_left(float x) { return frest(x, TAU_F); }         // rem_euclid of a whole turn

/// What a place on the skin is to the hole.
typedef struct { Here f; uint32_t seed; float a, b, small, cell, band, size, lip, folds; } Hole;
static float turn_of(const Hole *h, V3 l) { return turns_left(atan2f(l.c[1] / h->b, l.c[0] / h->a)) / TAU_F; }
static float edge_at(const Hole *h, float t) { return 1.f + 0.030f * ring_noise(h->seed, 1, 5.f, t) + 0.012f * ring_noise(h->seed, 2, 13.f, t); }
/// How far off its edge, in metres; inside, less than 0.
static float off(const Hole *h, V3 l) { return (hypotf(l.c[0] / h->a, l.c[1] / h->b) - edge_at(h, turn_of(h, l))) * h->small; }
static float near(const Hole *h, V3 p) {
    V3 l = site_of(&h->f, p);
    return l.c[2] < -1.2f * mostf(h->a, h->b) ? FLT_MAX : fabsf(off(h, l));
}
static float size_at(void *of, V3 p) {
    const Hole *h = of;
    float d = near(h, p);
    return d > h->small * 2.5f + 0.1f * h->size ? FLT_MAX : h->cell + 0.45f * mostf(d - h->band, 0.f);
}
static bool near_it(void *of, V3 p) { const Hole *h = of; return near(h, p) < h->band * 1.5f; }
static float inside(void *of, const Point *p) {
    const Hole *h = of;
    V3 l = site_of(&h->f, p->at);
    return leastf(leastf(-off(h, l), (dot(p->up, h->f.z) - 0.02f) * h->small * 2.f), l.c[2] + 1.3f * mostf(h->a, h->b));
}
/// Before the opening, and no farther off than fur stands: what lies there would lie over the mouth.
static float before_it(void *of, const Point *p) {
    const Hole *h = of;
    const V3 l = site_of(&h->f, p->at);
    const float far_ = mostf(h->a, h->b);
    return leastf(-off(h, l), leastf(0.6f * far_ - l.c[2], l.c[2] + 1.2f * far_));
}
static float wave_at(const Hole *h, float t, uint32_t k, float n) { return cosf((t * n + 0.35f * ring_noise(h->seed, 20 + k, 7.f, t)) * TAU_F); }
/// Sharp furrows between round folds; they part again farther out.
static float fold(float w) { return 1.f - powf(1.f - (w * 0.5f + 0.5f), 2.6f) * 1.35f; }
/// How far the lip and the folds round it stand out.
static float swell(const Hole *h, V3 l) {
    float d = off(h, l);
    if (d > h->small * 1.1f) return 0.f;
    float t = turn_of(h, l), u = withinf(d / (h->small * 0.85f), 0.f, 1.f), lip = h->lip;
    float bump = lip * 1.1f * sq(mostf(1.f - sq((d - lip * 0.9f) / (lip * 2.6f)), 0.f));
    float own = 0.7f + 0.5f * ring_noise(h->seed, 31, 9.f, t);
    float folds = lip * 0.62f * own * (fold(wave_at(h, t, 0, h->folds)) * (1.f - ease((u - 0.15f) / 0.5f))
        + 0.7f * fold(wave_at(h, t, 1, roundf(h->folds * 0.5f))) * ease(u / 0.25f) * (1.f - ease((u - 0.35f) / 0.65f)));
    return bump + folds;
}

/// How far the skin goes on facing out, one way from the middle.
static float reaches(const Bvh *tree, const Here *f, float size, V3 way) {
    float step = 0.01f * size, last = 0.f;
    int lost = 0;
    // Beside the middle a little: a ray right down a seam can slip between its triangles.
    V3 by = mul(add(f->x, f->y), 7e-4f * size);
    for (int k = 1; k < 90; k++) {
        float r = (float)k * step;
        V3 from = add(add(add(f->at, by), mul(way, r)), mul(f->z, 0.25f * size));
        Hit h;
        if (!bvh_ray(tree, from, mul(f->z, -1.f), 0.7f * size, &h)) { if (++lost > 1) break; continue; }
        const Tri3 *t = &AT(tree->tris, h.tri);
        // No farther than where it turns away or something else begins.
        V3 up = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])));
        if (dot(up, f->z) < 0.34f || fabsf(h.t - 0.25f * size) > 0.05f * size + 1.1f * r) break;
        last = r;
    }
    return last;
}
typedef struct { float right, left, up, down; } Reach;
static Reach room_round(const Bvh *tree, const Here *f, float size) {
    return (Reach){reaches(tree, f, size, f->x), reaches(tree, f, size, mul(f->x, -1.f)), reaches(tree, f, size, f->y), reaches(tree, f, size, mul(f->y, -1.f))};
}

/// What a whole ring hangs on, taken together: the four bones that hold most of it.
static Point mean(Mem *m, Points all) {
    float k = 1.f / (float)(all.n ? all.n : 1);
    Shares hang = {0};
    LIST(Shift, Shifts);
    Shifts moves = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Point *q = &AT(all, i);
        for (size_t j = 0; j < q->hang.n; j++) {
            Share s = {q->hang.p[j].bone, q->hang.p[j].by * k};
            size_t at = 0;
            while (at < hang.n && AT(hang, at).bone != s.bone) at++;
            if (at < hang.n) AT(hang, at).by += s.by; else PUSH(m, hang, s);
        }
        for (size_t j = 0; j < q->moves.n; j++) {
            Shift s = {q->moves.p[j].shape, mul(q->moves.p[j].by, k)};
            size_t at = 0;
            while (at < moves.n && AT(moves, at).shape != s.shape) at++;
            if (at < moves.n) AT(moves, at).by = add(AT(moves, at).by, s.by); else PUSH(m, moves, s);
        }
    }
    for (size_t i = 1; i < hang.n; i++) {
        Share x = AT(hang, i);
        size_t at = i;
        for (; at && rank(AT(hang, at - 1).by) < rank(x.by); at--) AT(hang, at) = AT(hang, at - 1);
        AT(hang, at) = x;
    }
    return (Point){.hang = {hang.p, hang.n < 4 ? hang.n : 4}, .moves = {moves.p, moves.n}};
}

/// A place on the gums a tooth may stand on: into the mouth, out of the body, and along the gum.
typedef struct { V3 at, into, out, way; Point hold; } Root;
LIST(Root, Roots);
static float apart(float x) { return frest(x + 0.5f, 1.f) - 0.5f; }
/// The gum at a share of the way round.
static Root stand(Soup *s, const Roots *ring, const Floats *turns, float t) {
    size_t n = ring->n, i = 0;
    for (size_t k = 1; k < n; k++) if (rank(fabsf(apart(AT(*turns, k) - t))) < rank(fabsf(apart(AT(*turns, i) - t)))) i = k;
    size_t next = (i + 1) % n, back = (i + n - 1) % n, j = i;
    float here = apart(AT(*turns, i) - t);
    if (apart(AT(*turns, next) - t) * here <= 0.f) j = next; else if (apart(AT(*turns, back) - t) * here <= 0.f) j = back;
    float a = fabsf(here), b = fabsf(apart(AT(*turns, j) - t)), k = a + b > 1e-9f ? a / (a + b) : 0.f;
    const Root *p = &AT(*ring, i), *q = &AT(*ring, j);
    return (Root){lerp(p->at, q->at, k), unit(lerp(p->into, q->into, k)), unit(lerp(p->out, q->out, k)), unit(lerp(p->way, q->way, k)), soup_between(s, &p->hold, &q->hold, k)};
}

/// A point that hangs as `hold` does.
static Point at_mark(const Point *hold, V3 at, float down, float round_) {
    Point p = *hold;
    p.at = at;
    p.up = NONE;
    p.mark[0] = down;
    p.mark[1] = round_;
    return p;
}

enum { STEPS = 48 };
typedef struct { V3 at, way; } Along;
static Along along(const Along path[STEPS + 1], float s) {
    float x = s * (float)STEPS;
    size_t i = place((double)x);
    if (i > STEPS - 1) i = STEPS - 1;
    float k = x - (float)i;
    return (Along){lerp(path[i].at, path[i + 1].at, k), unit(lerp(path[i].way, path[i + 1].way, k))};
}

static void tooth(Site *w, const RMaw *q, const Root *r, float long_, float thick, uint32_t id, uint32_t fang, uint32_t flesh) {
    Mem *m = w->s->m;
#define C(k) chance(w->seed, 9000 + id * 16 + (k))
    float un = (float)q->uneven;
    long_ = long_ * (1.f - 0.62f * un * powf(C(0), 1.4f)) * (1.f + 0.12f * un * C(1));
    thick = thick * (1.f - 0.3f * un * C(2)) * (0.75f + 0.25f * leastf(long_ / thick / 6.f, 1.f));
    bool broken = C(3) < 0.09f * un;
    float bend = to_radians((float)q->bend) * (1.f + 0.5f * un * (C(4) - 0.5f));
    // Out and a little in at the root, then over toward the middle.
    V3 lean = add(mul(r->way, (C(5) - 0.5f) * 0.9f * un), mul(r->into, 0.42f + (C(6) - 0.5f) * 0.6f * un));
    V3 first = unit(add(r->out, lean)), side = unit(cross(first, r->into)), toward = cross(side, first);
    if (dot(toward, r->into) < 0.f) toward = mul(toward, -1.f);
    size_t rings = w->fine ? 18 : 6, sides = w->fine ? 18 : 8;
    float end = broken ? 0.52f : 1.f, whole_ = long_ + thick * 1.1f, phase = C(7) * TAU_F;
#undef C
    Along path[STEPS + 1];
    V3 at = sub(r->at, mul(first, thick * 1.1f));
    for (size_t k = 0; k <= STEPS; k++) {
        float a = bend * powf((float)k / (float)STEPS, 0.9f);
        V3 d = add(mul(first, cosf(a)), mul(toward, sinf(a)));
        path[k] = (Along){at, d};
        at = add(at, mul(d, whole_ / (float)STEPS));
    }
    PointRows shape = {0}, collar = {0};
    for (size_t k = 0; k <= rings; k++) {
        float s = powf((float)k / (float)rings, 0.9f) * end * 0.985f;
        Along p = along(path, s);
        V3 front = unit(cross(side, p.way));
        // Fullest a little over the gum, then to a point.
        float r0 = thick * (powf(mostf(1.f - powf(s, 1.55f), 0.f), 0.8f) * (0.86f + 0.22f * leastf(s * 9.f, 1.f)) + 0.02f);
        Points row = {0};
        for (size_t j = 0; j < sides; j++) {
            float t = (float)j / (float)sides, sn = sinf(t * TAU_F), cs = cosf(t * TAU_F);
            // An edge down its inner side, and shallow flutes.
            float r1 = r0 * (1.f + 0.035f * sinf(cs * 5.f + phase) * (1.f - s) + (w->fine ? 0.02f * sinf(t * TAU_F * 7.f + phase) * (1.f - s) : 0.f));
            float jag = broken && k == rings ? (chance(w->seed, 40000 + id * 40 + (uint32_t)j) - 0.6f) * thick * 0.7f : 0.f;
            PUSH(m, row, at_mark(&r->hold, add(add(p.at, mul(p.way, jag)), add(mul(side, cs * r1 * 1.06f), mul(front, sn * r1 * 0.80f))), s, t));
        }
        PUSH(m, shape, row);
    }
    Along last = along(path, end);
    Point tip = at_mark(&r->hold, broken ? sub(last.at, mul(last.way, thick * 0.25f)) : last.at, end, 0.f);
    site_tube(w, shape, fang, w->part + 1, &tip);
    // The gum stands up round it, torn.
    rings = w->fine ? 6 : 2;
    sides = w->fine ? 20 : 8;
    for (size_t k = 0; k <= rings; k++) {
        float x = (float)k / (float)rings;
        Points row = {0};
        for (size_t j = 0; j < sides; j++) {
            float t = (float)j / (float)sides, sn = sinf(t * TAU_F), cs = cosf(t * TAU_F);
            float tall = thick * (0.55f + 0.75f * chance(w->seed, 50000 + id * 64 + (uint32_t)(j * 20 / sides)) + 0.4f * mostf(sn, 0.f)) * (0.7f + 0.6f * un);
            Along p = along(path, leastf((x * tall + thick * 0.75f) / whole_, 0.6f));
            V3 front = unit(cross(side, p.way));
            float r1 = thick * (1.75f - 0.70f * ease(x * 1.15f)) * (k == rings ? 0.93f : 1.f);
            PUSH(m, row, at_mark(&r->hold, add(p.at, add(mul(side, cs * r1), mul(front, sn * r1 * 0.86f))), 0.02f, t));
        }
        PUSH(m, collar, row);
    }
    site_tube(w, collar, flesh, w->part, NULL);
}

/// Up from the throat's floor, over the lower lip and down at its end.
typedef struct { const Here *f; V3 mid; float long_, a, low, start; } Tongue;
static V3 lies(const Tongue *t, float s) {
    float y = s * t->long_ - t->start;
    return add(add(t->mid, mul(t->f->z, y)), mul(t->f->y, t->low * 0.75f + t->a * 0.10f * sinf(s * PI_F) - 0.30f * t->long_ * powf(mostf(s - 0.62f, 0.f), 1.5f)));
}
static void tongue(Site *w, const Here *f, V3 mid, float long_, float a, float deep, float low, const Point *hold, uint32_t mat, uint32_t part) {
    Mem *m = w->s->m;
    size_t rings = w->fine ? 40 : 14, sides = w->fine ? 32 : 12;
    float wide_ = a * 0.42f, thick = a * 0.15f;
    Tongue on_ = {f, mid, long_, a, low, leastf(deep * 0.55f, long_ * 0.6f)};
    PointRows rows = {0};
    for (size_t k = 0; k < rings; k++) {
        float s = (float)k / (float)rings;
        V3 p = lies(&on_, s), d = unit(sub(lies(&on_, s + 0.02f), lies(&on_, s - 0.02f))), up = unit(cross(d, f->x));
        if (dot(up, f->y) < 0.f) up = mul(up, -1.f);
        float taper = powf(mostf(1.f - powf(mostf(s - 0.12f, 0.f), 2.6f) * 1.35f, 0.f), 0.55f);
        float sway = 0.10f * a * sinf(s * 4.f + chance(w->seed, 77) * 6.f) * s;
        Points row = {0};
        for (size_t i = sides; i-- > 0;) {
            float t = (float)i / (float)sides, sn = sinf(t * TAU_F), cs = cosf(t * TAU_F);
            float groove = 0.35f * mostf(1.f - sq(cs / 0.35f), 0.f) * mostf(sn, 0.f);
            PUSH(m, row, at_mark(hold, add(p, add(mul(f->x, cs * wide_ * taper + sway), mul(up, (sn - groove) * thick * (0.4f + 0.6f * taper)))), 0.10f * (1.f - s), t));
        }
        PUSH(m, rows, row);
    }
    Point tip = at_mark(hold, lies(&on_, 1.f), 0.f, 0.f);
    site_tube(w, rows, mat, part, &tip);
}

/// A ring closed over: a fan about its middle. Its points go as `soup_carve` gives them.
static void fill(Soup *s, Ids ring) {
    float k = 1.f / (float)ring.n;
    V3 at = NONE;
    for (size_t i = 0; i < ring.n; i++) at = add(at, mul(AT(s->p, AT(ring, i)).at, k));
    uint32_t mat = 0, part = 0, first = AT(ring, 0);
    for (size_t i = s->t.n; i-- > 0;) {
        const Bit *t = &AT(s->t, i);
        if (t->c[0].v == first || t->c[1].v == first || t->c[2].v == first) { mat = t->mat; part = t->part; break; }
    }
    Point p = AT(s->p, first);
    p.at = at;
    p.up = NONE;
    uint32_t mid = soup_push(s, p);
    for (size_t i = 0; i < ring.n; i++) soup_face(s, AT(ring, i), mid, AT(ring, (i + 1) % ring.n), mat, part);
}

/// Ring after ring on as many points: where, of what, and how far down.
typedef struct { V3s at; uint32_t mat; float down; } Row;
LIST(Row, Rows);
typedef struct { float at; uint32_t id; } Stands;
LIST(Stands, Standing);
LIST(Standing, Standings);
LIST(Roots, RootRows);
typedef struct { V3 into, up; } LipWay;
LIST(LipWay, LipWays);

/// The gum is high round a root and low between two.
static float gummed(const Standings *places, size_t r, float t, float about, float space) {
    if (r >= places->n) return 0.35f;
    float high = 0.f;
    Standing p = AT(*places, r);
    for (size_t i = 0; i < p.n; i++) {
        float d = fabsf(frest(t - AT(p, i).at + 0.5f, 1.f) - 0.5f) * about;
        high = mostf(high, mostf(1.f - sq(d / (space * 0.55f)), 0.f));
    }
    return high;
}

/// The ways from the throat's middle to a ring's points. Two points close together have rolled past each other in the lip here and there: in
/// order again, or all the throat below them is a strip with its back out.
static V3s in_order(Mem *m, const Here *f, V3s round_) {
    size_t n = round_.n;
    Floats a = {0}, b = {0};
    SIZED(m, a, n);
    SIZED(m, b, n);
    for (size_t i = 0; i < n; i++) AT(a, i) = atan2f(dot(AT(round_, i), f->y), dot(AT(round_, i), f->x));
    for (size_t i = 1; i < n; i++) AT(a, i) = AT(a, i - 1) + frest(AT(a, i) - AT(a, i - 1) + PI_F, 2.f * PI_F) - PI_F;
    float whole_ = 2.f * PI_F * copysignf(1.f, AT(a, n - 1) - AT(a, 0));
#define STEP(i) ((i) + 1 < n ? AT(a, (i) + 1) - AT(a, i) : AT(a, 0) + whole_ - AT(a, i))
    for (int round = 0; round < 400; round++) {
        bool good = true;
        for (size_t i = 0; i < n && good; i++) good = STEP(i) / whole_ * (float)n > 0.3f;
        if (good) break;
        for (size_t i = 0; i < n; i++) { size_t back = (i + n - 1) % n; AT(b, i) = AT(a, i) + 0.25f * (STEP(i) - STEP(back)); }
        Floats was = a;
        a = b;
        b = was;
    }
#undef STEP
    V3s out = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, out, add(mul(f->x, cosf(AT(a, i))), mul(f->y, sinf(AT(a, i)))));
    return out;
}

bool maw_cut(Site *w, const RMaw *q, RTexts *made, const char **why) {
    Soup *s = w->s;
    Mem *m = s->m;
    const Bvh tree = soup_tree(s);
    float size = w->size;
    Here f0 = w->frame;
    // Which way the skin faces there on the whole, not at one point of it.
    float reach = q->wide > 0. ? (float)q->wide * 0.5f : 0.12f * size;
    V3 all_ways = NONE;
    for (size_t i = 0; i < s->p.n; i++) {
        const Point *p = &s->p.p[i];
        if (len(sub(p->at, f0.at)) < reach && dot(p->up, f0.z) > 0.2f) all_ways = add(all_ways, p->up);
    }
    Here f = site_new(f0.at, len(all_ways) > 0.f ? unit(add(unit(all_ways), f0.z)) : f0.z, (float)q->turn);
    Hit hit;
    // As large as it can be, its middle is the middle of the room there is.
    for (int k = 0; k < 2; k++) {
        Reach o = room_round(&tree, &f, size);
        V3 to = add(mul(f.x, q->wide > 0. ? 0.f : (o.right - o.left) / 2.f), mul(f.y, q->high > 0. ? 0.f : (o.up - o.down) / 2.f));
        if (len(to) < 0.01f * size) break;
        V3 from = add(add(f.at, to), mul(f.z, 0.25f * size));
        if (!bvh_ray(&tree, from, mul(f.z, -1.f), 0.7f * size, &hit)) break;
        f.at = add(from, mul(f.z, -hit.t));
    }
    Reach o = room_round(&tree, &f, size);
    float fits_w = leastf(o.right, o.left) * 2.f, fits_h = leastf(o.up, o.down) * 2.f;
    float wide_ = q->wide > 0. ? (float)q->wide : fits_w * 0.92f;
    float high = q->high > 0. ? (float)q->high : leastf(q->wide > 0. ? wide_ : mostf(wide_, fits_h * 0.7f), fits_h * 0.96f);
    if (wide_ < 0.012f * size || high < 0.004f * size) {
        *why = rig_words(m, "there is no room for a maw here: the skin round this place faces out for %.2f m by %.2f m", (double)fits_w, (double)fits_h);
        return false;
    }
    if (wide_ > fits_w * 1.02f || high > fits_h * 1.02f) {
        *why = rig_words(m, "a maw %.2f m wide and %.2f m high does not fit here: the body faces out for %.2f m by %.2f m round this place. Leave wide= and high= out for as large as fits",
            (double)wide_, (double)high, (double)(fits_w * 0.95f), (double)(fits_h * 0.95f));
        return false;
    }
    float a = wide_ / 2.f, b = high / 2.f, small = leastf(a, b);
    float about = PI_F * (3.f * (a + b) - sqrtf((3.f * a + b) * (a + 3.f * b)));
    float cell = about / (w->fine ? 420.f : 110.f), lip = q->lip > 0. ? (float)q->lip : withinf(small * 0.075f, 0.002f, 0.03f);
    // ---- the skin made fine near it, and cut
    uint32_t seed = w->seed;
    Hole hole = {f, seed, a, b, small, cell, 0.35f * small + 2.f * cell, size, lip, withinf(roundf(about / mostf(0.085f * mostf(a, b), 1e-4f)), 9.f, 60.f)};
    soup_finer(s, (SizeAsk){&hole, size_at});
    soup_flip(s, (NearAt){&hole, near_it});
    IdsList loops = soup_carve(s, (InsideAsk){&hole, inside});
    if (!loops.n) { *why = "the skin could not be cut here"; return false; }
    Ids ring = AT(loops, 0);
    size_t n = ring.n;
    if ((loops.n > 1 && AT(loops, 1).n > 9) || n < 12) {
        *why = "something else of the body is before this place, an arm or a leg: make the maw smaller, or move it";
        return false;
    }
    for (size_t i = 1; i < loops.n; i++) fill(s, AT(loops, i));
    // ---- the lip swells and the skin behind it is drawn toward it in folds
    for (size_t v = 0; v < s->p.n; v++) {
        Point *p = &AT(s->p, v);
        V3 l = site_of(&f, p->at);
        if (l.c[2] < -1.2f * mostf(a, b) || dot(p->up, f.z) < -0.1f) continue;
        float h = swell(&hole, l) * ease(0.3f + 2.f * dot(p->up, f.z));
        if (h == 0.f) continue;
        p->at = add(p->at, mul(p->up, h));
        AT(s->touched, v) = 1;
    }
    // ---- the way round it, smoothed
#define ON(i) AT(s->p, AT(ring, (i) % n))
    LipWays ways = {0}, smooth = {0};
    for (size_t i = 0; i < n; i++) {
        V3 t = unit(sub(ON(i + 2).at, ON(i + n - 2).at)), up = ON(i).up, c = unit(cross(up, t));
        if (dot(c, sub(f.at, ON(i).at)) < 0.f) c = mul(c, -1.f);
        PUSH(m, ways, (LipWay){c, up});
    }
    for (int round = 0; round < 4; round++) {
        smooth.n = 0;
        for (size_t i = 0; i < n; i++) {
            LipWay at = AT(ways, i), next = AT(ways, (i + 1) % n), back = AT(ways, (i + n - 1) % n);
            PUSH(m, smooth, (LipWay){unit(add(at.into, mul(add(next.into, back.into), 0.5f))), unit(add(at.up, mul(add(next.up, back.up), 0.5f)))});
        }
        LipWays was = ways;
        ways = smooth;
        smooth = was;
    }
    Floats turns = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, turns, turn_of(&hole, site_of(&f, ON(i).at)));
    // ---- where teeth stand
    float long_ = q->long_ > 0. ? (float)q->long_ : small * 0.42f;
    uint32_t teeth = q->teeth ? q->teeth : 1;
    float space = about / (float)teeth, thick = leastf(long_ * 0.16f, space * 0.44f);
    Standings places = {0};
    for (uint32_t r = 0; r < q->rows; r++) {
        Standing row = {0};
        for (uint32_t k = 0; k < q->teeth; k++) {
            uint32_t id = r * 1000 + k;
            if (!(chance(seed, 5000 + id) >= (float)q->missing)) continue;
            PUSH(m, row, (Stands){frest(((float)k + 0.5f * (float)r + (chance(seed, 6000 + id) - 0.5f) * 0.7f * (float)q->uneven) / (float)teeth, 1.f), id});
        }
        PUSH(m, places, row);
    }
    // ---- lip, gums, throat: ring after ring on as many points
    uint32_t flesh = slot_of(w->mats, q->flesh), fang = slot_of(w->mats, q->fang), skin = 0;
    Points own = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, own, ON(i));
    Point all = mean(m, own);
    Flags of_ring = {0};
    SIZED(m, of_ring, s->p.n);
    FILL(of_ring, 0);
    for (size_t i = 0; i < n; i++) AT(of_ring, AT(ring, i)) = 1;
    for (size_t i = s->t.n; i-- > 0;) {
        const Bit *t = &AT(s->t, i);
        if (AT(of_ring, t->c[0].v) || AT(of_ring, t->c[1].v) || AT(of_ring, t->c[2].v)) { skin = t->mat; break; }
    }
    float gum = mostf(lip * 1.25f, thick * 1.15f);
    Rows rows = {0};
    V3s at0 = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, at0, AT(own, i).at);
    int arc = w->fine ? 7 : 3;
    for (int k = 1; k <= arc; k++) {
        float by = (float)k / (float)arc, x = by * 2.45f, si = sinf(x), c = cosf(x);
        Row row = {.mat = (float)k < (float)arc * 0.45f ? skin : flesh};
        for (size_t i = 0; i < n; i++) {
            // Torn along its inner edge.
            float rag = 1.f + 0.18f * ring_noise(seed, 41, 23.f, AT(turns, i)) * by;
            PUSH(m, row.at, add(AT(at0, i), add(mul(AT(ways, i).into, lip * si * rag), mul(AT(ways, i).up, lip * (c - 1.f) * rag))));
        }
        PUSH(m, rows, row);
    }
    at0 = AT(rows, rows.n - 1).at;
    RootRows roots = {0};
    for (size_t r = 0; r < (q->rows ? q->rows : 1); r++) {
        int steps = w->fine ? 9 : 4;
        float g = gum * (1.f - 0.18f * (float)r);
        for (int k = 1; k <= steps; k++) {
            float x = (float)k / (float)steps * PI_F, c = cosf(x), si = sinf(x);
            Row row = {.mat = flesh, .down = 0.02f};
            for (size_t i = 0; i < n; i++) {
                float t = AT(turns, i), up = g * (0.55f + 0.75f * gummed(&places, r, t, about, space)) * (1.f + 0.12f * ring_noise(seed, 42 + (uint32_t)r, 31.f, t));
                PUSH(m, row.at, add(AT(at0, i), add(mul(AT(ways, i).into, g * (1.f - c)), add(mul(AT(ways, i).up, up * si), mul(f.z, -0.35f * g * (1.f - c) * (float)r)))));
            }
            PUSH(m, rows, row);
            if (k != steps / 2) continue;
            Roots of = {0};
            for (size_t i = 0; i < n; i++)
                PUSH(m, of, (Root){AT(row.at, i), AT(ways, i).into, AT(ways, i).up, unit(sub(AT(row.at, (i + 1) % n), AT(row.at, (i + n - 1) % n))), AT(own, i)});
            PUSH(m, roots, of);
        }
        at0 = AT(rows, rows.n - 1).at;
    }
    // The throat, inside the body all the way: rays from its middle say how much room there is.
    V3 mid = NONE;
    for (size_t i = 0; i < n; i++) mid = add(mid, mul(AT(at0, i), 1.f / (float)n));
    float back = bvh_ray(&tree, add(mid, mul(f.z, -1e-3f)), mul(f.z, -1.f), 3.f * size, &hit) ? hit.t : 0.5f * a;
    float deep = back * 0.80f;
    if (q->deep > 0.) {
        deep = (float)q->deep;
        if (deep > back * 0.96f) {
            *why = rig_words(m, "a throat %.2f m deep would come out at the back: the body is %.2f m thick behind this maw", q->deep, (double)back);
            return false;
        }
    }
    int many = w->fine ? 54 : 13;
    float ribs = withinf(roundf(deep / (0.16f * mostf(mostf(a, b), deep * 0.4f))), 4.f, 11.f);
    V3s round_ = {0};
    Floats fall = {0};
    for (size_t i = 0; i < n; i++) {
        V3 d = sub(AT(at0, i), mid);
        PUSH(m, round_, sub(d, mul(f.z, dot(d, f.z))));
        PUSH(m, fall, dot(d, f.z));
    }
    V3s round_in = in_order(m, &f, round_);
    for (int k = 1; k <= many; k++) {
        float t1 = (float)k / (float)many;
        // Steep at first and then on in, narrowing.
        float down = deep * (0.18f * t1 + 0.82f * powf(t1, 1.35f));
        V3 hub = add(mid, mul(f.z, -down));
        float shut = powf(mostf(1.f - powf(t1, 1.9f), 0.f), 0.62f) * 0.94f + 0.05f;
        Row row = {.mat = flesh, .down = 0.05f + 0.95f * t1};
        for (size_t i = 0; i < n; i++) {
            float t = AT(turns, i), l = len(AT(round_, i)), rib;
            V3 way = AT(round_in, i);
            float wob = 1.f + 0.06f * ring_noise(seed, 60, 4.f, t) * t1 + 0.05f * ring_noise(seed, 61, 9.f, t) * sinf(t1 * PI_F);
            if (w->fine) {
                float x = powf(t1, 0.8f) * ribs + 0.22f * ring_noise(seed, 62, 5.f, t) + 0.1f * ring_noise(seed, 63, 17.f, t);
                x -= truncf(x);
                // Round ridges with tight creases between them.
                rib = sqrtf(mostf(1.f - sq(2.f * x - 1.f), 0.f)) * 0.085f * ease(t1 * 5.f) * (1.f - 0.6f * t1) + 0.02f * ring_noise(seed, 64 + (uint32_t)(t1 * 9.f), 29.f, t);
            } else rib = 0.045f * ease(t1 * 5.f) * (1.f - 0.6f * t1);
            float r = l * shut * wob * (1.f - rib);
            float room = bvh_ray(&tree, hub, way, 4.f * size, &hit) ? hit.t * 0.93f - 0.004f * size : r;
            PUSH(m, row.at, add(add(hub, mul(way, leastf(r, mostf(room, 0.02f * a)))), mul(f.z, AT(fall, i) * cube(1.f - t1))));
        }
        PUSH(m, rows, row);
    }
    Ids before = ring;
    for (size_t j = 0; j < rows.n; j++) {
        Row row = AT(rows, j);
        float in = ease(mostf(row.down, 0.f) * 1.6f);
        Ids ids = {0};
        for (size_t i = 0; i < n; i++) {
            Point p = AT(own, i), q1 = all;
            p.at = NONE;
            q1.at = NONE;
            q1.up = p.up;
            Point hold = soup_between(s, &p, &q1, in);
            hold.at = AT(row.at, i);
            hold.up = NONE;
            hold.mark[0] = row.down;
            hold.mark[1] = AT(turns, i);
            hold.crust[0] = 0.f;
            hold.crust[1] = 0.f;
            PUSH(m, ids, soup_push(s, hold));
        }
        soup_band(s, before, ids, row.mat, row.mat == flesh ? w->part : 0);
        if (j + 1 == rows.n) fill(s, ids);
        before = ids;
    }
    // ---- teeth, each with its torn collar of gum
    for (size_t r = 0; r < places.n; r++) for (size_t i = 0; i < AT(places, r).n; i++) {
        Stands t = AT(AT(places, r), i);
        Root root = stand(s, &AT(roots, r), &turns, t.at);
        tooth(w, q, &root, long_ * (1.f - 0.28f * (float)r), thick * (1.f - 0.2f * (float)r), t.id, fang, flesh);
    }
    if (w->rest) soup_shorn(s, w->rest, (InsideAsk){&hole, before_it});
    PUSH(m, *made, q->flesh);
    PUSH(m, *made, q->fang);
    if (q->tongue > 0.) {
        tongue(w, &f, mid, (float)q->tongue, a, deep, -b * 0.45f, &all, flesh, w->part + 2);
        PUSH(m, *made, q->flesh);
    }
    return true;
}
